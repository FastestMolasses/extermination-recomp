/* ab_anim.c - see ab_anim.h. */
#include "ab_anim.h"
#include "ee/ee_float.h"
#include <math.h>
#include <string.h>

/* ==== export_native: parse_id74_prefix keys, sample_bone, bake_id74_palettes ==== */

typedef struct { uint16_t t; double v[4]; } akey;
typedef struct { akey *k; int n; } akeys;

static uint32_t bits_le(const uint8_t *buf, int bit, int width)
{
    uint32_t v = 0;
    int out = 0;
    while (out < width) {
        int in = bit & 7, take = 8 - in < width - out ? 8 - in : width - out;
        v |= (uint32_t)((buf[bit >> 3] >> in) & ((1 << take) - 1)) << out;
        bit += take;
        out += take;
    }
    return v;
}

static double truncfloat(uint32_t raw, int width)
{
    union { uint32_t u; float f; } x = {(raw & ((1u << width) - 1)) << (32 - width)};
    return (double)x.f;
}

/* extract_models.parse_id74_prefix's read_map: per node, keys until the 0xFFFF frame (or the end
   of the file) */
static akeys *read_map(ab_ctx *c, ab_view d, size_t tbl, int n, int nv)
{
    akeys *out = ab_alloc(c, sizeof(akeys) * (size_t)n);
    int width = nv == 4 ? 20 : 26;
    for (int b = 0; b < n; b++) {
        size_t off = tbl + ab_u32(c, d, tbl + 4 * (size_t)b);
        int cap = 16;
        out[b].k = ab_alloc(c, sizeof(akey) * (size_t)cap);
        while (off + 12 <= d.n) {
            uint16_t frame = ab_rd_u16(d.p + off + 10);
            if (frame == 0xFFFF)
                break;
            if (out[b].n == cap) {
                cap *= 2;
                out[b].k = ab_realloc(c, out[b].k, sizeof(akey) * (size_t)cap);
            }
            akey *k = &out[b].k[out[b].n++];
            memset(k, 0, sizeof *k);
            k->t = frame;
            for (int i = 0; i < nv; i++)
                k->v[i] = truncfloat(bits_le(d.p + off, i * width, width), width);
            off += 12;
        }
    }
    return out;
}

/* Python's sum() of floats from its int start (CPython 3.12+ builtin_sum: the first term is
   0 + x0, then Neumaier's compensated summation; the compensation is added at the end when it is
   nonzero and finite) */
double ab_py_sum(const double *x, int n)
{
    if (n <= 0)
        return 0.0;
    double r = 0.0 + x[0], c = 0.0;
    for (int i = 1; i < n; i++) {
        double t = r + x[i];
        if (fabs(r) >= fabs(x[i]))
            c += (r - t) + x[i];
        else
            c += (x[i] - t) + r;
        r = t;
    }
    if (c != 0.0 && isfinite(c))
        r += c;
    return r;
}

static void normalize_quat(double q[4])
{
    double sq[4];
    for (int i = 0; i < 4; i++)
        sq[i] = q[i] * q[i];
    double s = ab_py_sum(sq, 4);
    /* Python's float ** 0.5 calls the C library's pow() (0.0 ** 0.5 is 0.0). Through a volatile
       pointer: the compiler would otherwise turn pow(s, 0.5) into sqrt(s), and libm's pow differs
       from the correctly rounded sqrt in about 0.3% of the bank's keys */
    static double (*volatile libm_pow)(double, double) = pow;
    double n = s == 0.0 ? 0.0 : libm_pow(s, 0.5);
    if (n == 0.0) {
        q[0] = q[1] = q[2] = 0.0;
        q[3] = 1.0;
        return;
    }
    for (int i = 0; i < 4; i++)
        q[i] = q[i] / n;
}

/* anim_decoder.sample_bone: hold the first key, lerp (hemisphere-corrected for quaternions)
   between the keys around `time`, clamp past the end */
static void sample_bone(const akeys *ks, double time, int nv, int normalize, double out[4])
{
    for (int i = 0; i < ks->n; i++) {
        int t_prev = i == 0 ? 0 : ks->k[i - 1].t, t_next = ks->k[i].t;
        if ((double)t_prev <= time && time < (double)t_next) {
            if (i == 0) {
                memcpy(out, ks->k[0].v, sizeof(double) * 4);
            } else {
                int span = t_next - t_prev;
                double den = (double)span > 1.0 ? (double)span : 1.0;
                double t = (time - (double)t_prev) / den;
                double prev[4], next[4];
                memcpy(prev, ks->k[i - 1].v, sizeof prev);
                memcpy(next, ks->k[i].v, sizeof next);
                if (nv == 4) {
                    double pr[4];
                    for (int k = 0; k < 4; k++)
                        pr[k] = prev[k] * next[k];
                    double dot = ab_py_sum(pr, 4);
                    if (dot < 0.0)
                        for (int k = 0; k < 4; k++)
                            prev[k] = -prev[k];
                }
                for (int k = 0; k < nv; k++)
                    out[k] = prev[k] + (next[k] - prev[k]) * t;
            }
            if (normalize && nv == 4)
                normalize_quat(out);
            return;
        }
    }
    memcpy(out, ks->k[ks->n - 1].v, sizeof(double) * 4);
    if (normalize && nv == 4)
        normalize_quat(out);
}

static ab_dmat mat_quat_trn(double x, double y, double z, double w, const double t[3])
{
    double xx = x * x, yy = y * y, zz = z * z;
    double xy = x * y, xz = x * z, yz = y * z;
    double wx = w * x, wy = w * y, wz = w * z;
    ab_dmat m = {{
        {1.0 - 2.0 * (yy + zz), 2.0 * (xy + wz), 2.0 * (xz - wy), 0.0},
        {2.0 * (xy - wz), 1.0 - 2.0 * (xx + zz), 2.0 * (yz + wx), 0.0},
        {2.0 * (xz + wy), 2.0 * (yz - wx), 1.0 - 2.0 * (xx + yy), 0.0},
        {t[0], t[1], t[2], 1.0},
    }};
    return m;
}

/* export_native.mat_mul: a * b, each element Python's sum() of the four products */
static ab_dmat dmat_mul(const ab_dmat *a, const ab_dmat *b)
{
    ab_dmat o;
    for (int col = 0; col < 4; col++)
        for (int r = 0; r < 4; r++) {
            double pr[4];
            for (int k = 0; k < 4; k++)
                pr[k] = a->m[k][r] * b->m[col][k];
            o.m[col][r] = ab_py_sum(pr, 4);
        }
    return o;
}

/* anim_directory + _is_anim_container: the directory-resolved container of `clip` */
static size_t directory_clip(ab_ctx *c, ab_view d, int clip)
{
    if (d.n < 8)
        ab_fail(c, "clip library: no directory");
    uint32_t cnt = ab_rd_u32(d.p);
    if (cnt < 1 || cnt > 0x1000 || 4 + 4 * (size_t)cnt > d.n)
        ab_fail(c, "clip library: no directory (the enumeration fallback is not ported)");
    size_t prev = 4 + 4 * (size_t)cnt - 4;
    for (uint32_t i = 0; i < cnt; i++) {
        size_t o = ab_rd_u32(d.p + 4 + 4 * i) & ~3u;
        if (o < prev || o + 0x28 > d.n)
            ab_fail(c, "clip library: no directory (the enumeration fallback is not ported)");
        prev = o;
    }
    if (clip < 0 || (uint32_t)clip >= cnt)
        ab_fail(c, "clip %d out of range (directory has %u containers)", clip, cnt);
    size_t hdr = ab_rd_u32(d.p + 4 + 4 * (size_t)clip) & ~3u;
    int ok = hdr + 0x18 <= d.n;
    if (ok) {
        uint16_t bc = ab_rd_u16(d.p + hdr), clen = ab_rd_u16(d.p + hdr + 2);
        uint32_t s1 = ab_rd_u32(d.p + hdr + 8), s2 = ab_rd_u32(d.p + hdr + 12), s3 = ab_rd_u32(d.p + hdr + 16);
        ok = bc >= 1 && bc <= 0x80 && clen >= 1 && clen <= 0x400 && 0x14 <= s1 && s1 < s2 && s2 < s3 &&
             hdr + s3 <= d.n && hdr + s1 + 4 * (size_t)bc <= d.n;
        for (uint32_t i = 0; ok && i < bc; i++)
            ok = ab_rd_u32(d.p + hdr + s1 + 4 * i) < s2 - s1;
    }
    if (!ok)
        ab_fail(c, "clip %d: directory offset %#zx is not a parseable animation container", clip, hdr);
    return hdr;
}

/* bake_id74_palettes: frames[f * n + b] (world = parent_world * R(conj q) T S) */
static int bake_one(ab_ctx *c, ab_view d, int clip, int32_t **parents, int *nodes, ab_dmat **frames)
{
    size_t hdr = directory_clip(c, d, clip);
    int n = ab_u16(c, d, hdr), len = ab_u16(c, d, hdr + 2);
    uint32_t trn_off = ab_u32(c, d, hdr + 0xC), scl_off = ab_u32(c, d, hdr + 0x10);
    int32_t *par = ab_alloc(c, sizeof(int32_t) * (size_t)n);
    for (int b = 0; b < n; b++)
        par[b] = (int32_t)ab_u32(c, d, hdr + 0x20 + 4 * (size_t)b);
    akeys *rot = read_map(c, d, hdr + 0x20 + 4 * (size_t)n, n, 4);
    akeys *trn = read_map(c, d, hdr + trn_off, n, 3);
    akeys *scl = read_map(c, d, hdr + scl_off, n, 3);
    ab_dmat *out = ab_alloc(c, sizeof(ab_dmat) * (size_t)len * (size_t)n);
    for (int f = 0; f < len; f++) {
        ab_dmat *world = out + (size_t)f * (size_t)n;
        for (int b = 0; b < n; b++) {
            double q[4] = {0, 0, 0, 1}, t[4] = {0, 0, 0, 0}, s[4] = {1.0, 1.0, 1.0, 0};
            int have_q = rot[b].n > 0;
            if (have_q)
                sample_bone(&rot[b], (double)f, 4, 1, q);
            if (trn[b].n)
                sample_bone(&trn[b], (double)f, 3, 0, t);
            if (scl[b].n)
                sample_bone(&scl[b], (double)f, 3, 0, s);
            /* conj(q); the default (0, 0, 0, 1) is Python ints, whose negation stays +0 */
            ab_dmat local = have_q ? mat_quat_trn(-q[0], -q[1], -q[2], q[3], t) : mat_quat_trn(0.0, 0.0, 0.0, 1.0, t);
            if (fabs(s[0] - 1.0) > 1e-4 || fabs(s[1] - 1.0) > 1e-4 || fabs(s[2] - 1.0) > 1e-4)
                for (int col = 0; col < 3; col++)
                    for (int r = 0; r < 4; r++)
                        local.m[col][r] = local.m[col][r] * s[col];
            int p = par[b];
            if (p < 0)
                world[b] = local;
            else if (p < b)
                world[b] = dmat_mul(&world[p], &local);
            else
                ab_fail(c, "clip %d: node %d's parent %d is not composed yet", clip, b, p);
        }
    }
    *parents = par;
    *nodes = n;
    *frames = out;
    return len;
}

void ab_bake_clips(ab_ctx *c, ab_view lib, const int *ids, int n, ab_bake *out)
{
    memset(out, 0, sizeof *out);
    out->fps = 60.0;
    out->clips = ab_alloc(c, sizeof *out->clips * (size_t)n);
    int cap = 0;
    double origin[3] = {0, 0, 0};
    for (int i = 0; i < n; i++) {
        int32_t *par;
        int nodes;
        ab_dmat *fr;
        int len = bake_one(c, lib, ids[i], &par, &nodes, &fr);
        if (!out->parents) {
            out->parents = par;
            out->nodes = nodes;
        } else if (nodes != out->nodes || memcmp(par, out->parents, sizeof(int32_t) * (size_t)nodes)) {
            ab_fail(c, "clip %d: parent table differs from clip %d - not the same rig", ids[i], ids[0]);
        }
        if (i == 0)
            memcpy(origin, fr[0].m[3], sizeof origin);
        for (int f = 0; f < len; f++)
            for (int b = 0; b < nodes; b++)
                for (int k = 0; k < 3; k++)
                    fr[(size_t)f * nodes + b].m[3][k] -= origin[k];
        double dx = fr[(size_t)(len - 1) * nodes].m[3][0] - fr[0].m[3][0];
        double dz = fr[(size_t)(len - 1) * nodes].m[3][2] - fr[0].m[3][2];
        if (hypot(dx, dz) > 3.0)         /* LOCO_TRAVEL_MIN: strip_root_motion */
            for (int f = 0; f < len; f++) {
                ab_dmat *w = fr + (size_t)f * nodes;
                double rx = w[0].m[3][0], rz = w[0].m[3][2];
                for (int b = 0; b < nodes; b++) {
                    w[b].m[3][0] -= rx;
                    w[b].m[3][2] -= rz;
                }
            }
        if (out->nframes + len > cap) {
            cap = (out->nframes + len) * 2;
            out->frames = ab_realloc(c, out->frames, sizeof(ab_dmat) * (size_t)cap * (size_t)nodes);
        }
        memcpy(out->frames + (size_t)out->nframes * nodes, fr, sizeof(ab_dmat) * (size_t)len * (size_t)nodes);
        out->clips[i].id = (uint32_t)ids[i];
        out->clips[i].first = (uint32_t)out->nframes;
        out->clips[i].count = (uint32_t)len;
        out->clips[i].fps = 60.0;
        out->nframes += len;
        out->nclips++;
    }
}

/* ==== export_opening_actors: f32 / add / mul and the stateful cursors ==== */

static float f32(ab_ctx *c, double x)
{
    float r = (float)x;
    if (isinf(r) && !isinf(x))
        ab_fail(c, "float too large to pack with f format");
    return r;
}
#define ADD(a, b) f32(c, (double)(a) + (double)(b))
#define MUL(a, b) f32(c, (double)(a) * (double)(b))

static void chan_init(ab_ctx *c, ab_ochan *ch, ab_view bank, size_t table, int bone, int quat)
{
    memset(ch, 0, sizeof *ch);
    ch->nk = ab_channel_keys(c, bank, table, bone, quat, &ch->keys);
    ch->quat = quat;
    ch->nv = quat ? 4 : 3;
    if (ch->keys[0].time != 0 || ch->nk < 2)
        ab_fail(c, "opening channels must start at zero");
    if (ch->keys[1].time == 0)
        ab_fail(c, "float division by zero (a channel's second key at time 0)");
    ch->index = 1;
    ch->remaining = (float)ch->keys[1].time;
    memcpy(ch->left, ch->keys[0].v, sizeof ch->left);
    memcpy(ch->right, ch->keys[1].v, sizeof ch->right);
    ch->blend = 0.0f;
    ch->reciprocal = f32(c, 1.0 / (double)ch->remaining);
    memcpy(ch->value, ch->left, sizeof ch->value);
    for (int k = 0; k < ch->nv; k++)
        ch->velocity[k] = MUL(ADD(ch->right[k], -ch->left[k]), ch->reciprocal);
}

void ab_oclip_open(ab_ctx *c, ab_oclip *o, ab_view bank, size_t header)
{
    memset(o, 0, sizeof *o);
    o->bones = ab_u16(c, bank, header);
    o->length = ab_u16(c, bank, header + 2);
    o->parents = ab_alloc(c, sizeof(int32_t) * ((size_t)o->bones + 1));
    for (int i = 0; i < o->bones; i++)
        o->parents[i] = (int32_t)ab_u32(c, bank, header + 0x20 + 4 * (size_t)i);
    size_t tables[3];
    for (int k = 0; k < 3; k++)
        tables[k] = header + ab_u32(c, bank, header + 8 + 4 * (size_t)k);
    o->rot = ab_alloc(c, sizeof(ab_ochan) * ((size_t)o->bones + 1));
    o->trn = ab_alloc(c, sizeof(ab_ochan) * ((size_t)o->bones + 1));
    o->scl = ab_alloc(c, sizeof(ab_ochan) * ((size_t)o->bones + 1));
    for (int i = 0; i < o->bones; i++) {
        if (o->parents[i] >= i)
            ab_fail(c, "opening hierarchy is not parent-first");
        chan_init(c, &o->rot[i], bank, tables[0], i, 1);
        chan_init(c, &o->trn[i], bank, tables[1], i, 0);
        chan_init(c, &o->scl[i], bank, tables[2], i, 0);
    }
}

/* Channel.advance; returns the new left key's hold flag, or -1 */
static int chan_advance(ab_ctx *c, ab_ochan *ch, double dt)
{
    ch->remaining = ADD(ch->remaining, -dt);
    int hold = -1;
    if (ch->remaining <= 0) {
        if (ch->index + 1 >= ch->nk)
            ab_fail(c, "list index out of range (a channel ran past its terminal key)");
        const ab_ckey *a = &ch->keys[ch->index], *b = &ch->keys[ch->index + 1];
        memcpy(ch->left, a->v, sizeof ch->left);
        hold = a->hold;
        memcpy(ch->right, b->v, sizeof ch->right);
        double duration = (double)((int)b->time - (int)a->time);
        if (duration == 0)
            ab_fail(c, "float division by zero (two keys at one time)");
        ch->reciprocal = f32(c, 1.0 / duration);
        float overshoot = -ch->remaining;
        ch->remaining = ADD(ch->remaining, duration);
        if (ch->quat) {
            ch->blend = MUL(overshoot, ch->reciprocal);
        } else {
            for (int k = 0; k < ch->nv; k++)
                ch->velocity[k] = MUL(ADD(ch->right[k], -ch->left[k]), ch->reciprocal);
            for (int k = 0; k < ch->nv; k++)
                ch->value[k] = ADD(ch->left[k], MUL(overshoot, ch->velocity[k]));
        }
        ch->index++;
    } else if (ch->quat) {
        ch->blend = ADD(ch->blend, MUL(dt, ch->reciprocal));
    } else {
        for (int k = 0; k < ch->nv; k++)
            ch->value[k] = ADD(ch->value[k], MUL(dt, ch->velocity[k]));
    }
    return hold;
}

void ab_oclip_step(ab_ctx *c, ab_oclip *o, double dt)
{
    int hold = 0;
    for (int i = 0; i < o->bones; i++) {
        chan_advance(c, &o->rot[i], dt);
        chan_advance(c, &o->trn[i], dt);
        int flag = chan_advance(c, &o->scl[i], dt);
        if (flag >= 0)
            hold = flag;
    }
    if (hold)
        for (int i = 0; i < o->bones; i++) {
            o->rot[i].reciprocal = 0.0f;
            memset(o->trn[i].velocity, 0, sizeof o->trn[i].velocity);
            memset(o->scl[i].velocity, 0, sizeof o->scl[i].velocity);
        }
}

/* Channel.quaternion_value: 001CA0A0's unnormalized shortest-arc blend */
static void quat_value(ab_ctx *c, const ab_ochan *ch, float q[4])
{
    float t = 1.0f < ch->blend ? 1.0f : ch->blend;
    float inv = ADD(1.0, -t);
    const float *a = ch->left, *b = ch->right;
    float dot = ADD(ADD(MUL(a[0], b[0]), MUL(a[1], b[1])), MUL(a[2], b[2]));
    dot = ADD(dot, MUL(a[3], b[3]));
    double sign = dot < 0 ? -1.0 : 1.0;
    for (int k = 0; k < 4; k++)
        q[k] = ADD(MUL(sign * a[k], inv), MUL(b[k], t));
}

/* quaternion_matrix (001CA1C0's storage convention, then the evaluator's column scale) */
static ab_fmat quat_matrix(ab_ctx *c, const float q[4], const float *tr, const float *sc)
{
    float x = q[0], y = q[1], z = q[2], w = q[3];
    float xx = MUL(x, x), yy = MUL(y, y), zz = MUL(z, z);
    float xy = MUL(x, y), xz = MUL(x, z), yz = MUL(y, z);
    float wx = MUL(w, x), wy = MUL(w, y), wz = MUL(w, z);
    ab_fmat m = {{
        {ADD(1, -MUL(2, ADD(yy, zz))), MUL(2, ADD(xy, -wz)), MUL(2, ADD(xz, wy)), 0},
        {MUL(2, ADD(xy, wz)), ADD(1, -MUL(2, ADD(xx, zz))), MUL(2, ADD(yz, -wx)), 0},
        {MUL(2, ADD(xz, -wy)), MUL(2, ADD(yz, wx)), ADD(1, -MUL(2, ADD(xx, yy))), 0},
        {tr[0], tr[1], tr[2], 1},
    }};
    for (int col = 0; col < 3; col++)
        for (int r = 0; r < 3; r++)
            m.m[col][r] = MUL(m.m[col][r], sc[col]);
    return m;
}

static ab_fmat fmat_mul(ab_ctx *c, const ab_fmat *a, const ab_fmat *b)
{
    ab_fmat o;
    for (int col = 0; col < 4; col++)
        for (int r = 0; r < 4; r++) {
            float v = MUL(a->m[0][r], b->m[col][0]);
            for (int k = 1; k < 4; k++)
                v = ADD(v, MUL(a->m[k][r], b->m[col][k]));
            o.m[col][r] = v;
        }
    return o;
}

void ab_oclip_palette(ab_ctx *c, const ab_oclip *o, ab_fmat *out)
{
    for (int i = 0; i < o->bones; i++) {
        ab_fmat local;
        if (i == 0) {
            memset(&local, 0, sizeof local);
            for (int k = 0; k < 4; k++)
                local.m[k][k] = 1.0f;
        } else {
            float q[4];
            quat_value(c, &o->rot[i], q);
            local = quat_matrix(c, q, o->trn[i].value, o->scl[i].value);
        }
        int p = o->parents[i];
        out[i] = p < 0 ? local : fmat_mul(c, &out[p], &local);
    }
}

/* the per-bone, per-channel key payload (rotation, translation, scale): u32 count, then
   (u16 time, u16 hold, f32 x4) per key */
void ab_oclip_tracks(ab_ctx *c, ab_buf *b, const ab_oclip *o, int checked, uint32_t clip)
{
    for (int bone = 0; bone < o->bones; bone++) {
        const ab_ochan *chans[3] = {&o->rot[bone], &o->trn[bone], &o->scl[bone]};
        for (int k = 0; k < 3; k++) {
            const ab_ochan *ch = chans[k];
            if (checked && (ch->keys[0].time != 0 || ch->keys[ch->nk - 1].time != 0xFFFF || ch->nk < 2 || ch->nk > 4096))
                ab_fail(c, "clip %#x: key stream shape", clip);
            ab_put_u32(b, (uint32_t)ch->nk);
            for (int i = 0; i < ch->nk; i++) {
                ab_put_u16(b, ch->keys[i].time);
                ab_put_u16(b, (unsigned)ch->keys[i].hold);
                for (int v = 0; v < 4; v++)
                    ab_put_f32(b, v < ch->nv ? ch->keys[i].v[v] : 0.0f);
            }
        }
    }
}

void ab_empc_build(ab_ctx *c, ab_view bank, const uint16_t *ids, size_t n, ab_buf *out)
{
    ab_buf body;
    ab_buf_init(&body, c);
    int32_t parents[21];
    for (size_t i = 0; i < n; i++) {
        uint32_t cid = ids[i];
        size_t at = ab_u32(c, bank, 4 + 4 * (size_t)cid);
        ab_oclip o;
        ab_oclip_open(c, &o, bank, at);
        int bones = ab_u16(c, bank, at), length = ab_u16(c, bank, at + 2);
        int next = (int16_t)ab_u16(c, bank, at + 4), blend = (int16_t)ab_u16(c, bank, at + 6);
        if (bones != 21 || (next != -1 && next != -2) || blend != 0)
            ab_fail(c, "clip %#x: header (%d nodes, next %d, blend %d)", cid, bones, next, blend);
        if (ab_u32(c, bank, at + 20))
            ab_fail(c, "event-bearing clips need a separate event binding");
        if (i == 0)
            memcpy(parents, o.parents, sizeof parents);
        else if (memcmp(parents, o.parents, sizeof parents))
            ab_fail(c, "clip %#x: hierarchy differs", cid);
        ab_put_u16(&body, cid);
        ab_put_u16(&body, (unsigned)length);
        ab_put_i16(&body, next);
        ab_put_u16(&body, (unsigned)blend);
        ab_oclip_tracks(c, &body, &o, 0, cid);
    }
    ab_put(out, "EMPC", 4);
    ab_put_u32(out, 1);
    ab_put_u32(out, 21);
    ab_put_u32(out, (uint32_t)n);
    for (int b = 0; b < 21; b++)
        ab_put_i32(out, parents[b]);
    ab_put(out, body.p, body.n);
}

/* ==== EMPC playback under the EE float model ==== */

static uint32_t fb(float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    return u;
}
static float bf(uint32_t u)
{
    float f;
    memcpy(&f, &u, 4);
    return f;
}
static float e_add(float a, float b) { return bf(eef_add(fb(a), fb(b))); }
static float e_sub(float a, float b) { return bf(eef_sub(fb(a), fb(b))); }
static float e_mul(float a, float b) { return bf(eef_mul(fb(a), fb(b))); }
static float e_div(float a, float b) { return bf(eef_div(fb(a), fb(b))); }
static float e_madd(float acc, float a, float b) { return e_add(acc, e_mul(a, b)); }
static float e_msub(float acc, float a, float b) { return e_sub(acc, e_mul(a, b)); }

void ab_pbank_parse(ab_ctx *c, ab_view d, ab_pbank *b)
{
    memset(b, 0, sizeof *b);
    if (d.n < 16 || memcmp(d.p, "EMPC", 4) || ab_rd_u32(d.p + 4) != 1 || ab_rd_u32(d.p + 8) != 21 ||
        !ab_rd_u32(d.p + 12) || ab_rd_u32(d.p + 12) > 64)
        ab_fail(c, "player_channels.empc: not a 21-node EMPC v1 bank");
    b->bones = 21;
    b->nclips = (int)ab_rd_u32(d.p + 12);
    size_t at = 16;
    for (int i = 0; i < 21; i++, at += 4) {
        b->parents[i] = (int32_t)ab_u32(c, d, at);
        if (b->parents[i] < -1 || b->parents[i] >= i)
            ab_fail(c, "player_channels.empc: node %d's parent %d", i, b->parents[i]);
    }
    b->clips = ab_alloc(c, sizeof(ab_pclip) * (size_t)b->nclips);
    for (int ci = 0; ci < b->nclips; ci++) {
        ab_pclip *cl = &b->clips[ci];
        ab_view h = ab_sub(c, d, at, 8);
        cl->id = ab_rd_u16(h.p);
        cl->duration = ab_rd_u16(h.p + 2);
        cl->next = (int16_t)ab_rd_u16(h.p + 4);
        cl->blend = ab_rd_u16(h.p + 6);
        at += 8;
        if (!cl->duration || cl->blend || (cl->next != -1 && cl->next != -2))
            ab_fail(c, "player_channels.empc: clip %#x header", cl->id);
        for (int p = 0; p < ci; p++)
            if (b->clips[p].id == cl->id)
                ab_fail(c, "player_channels.empc: clip %#x twice", cl->id);
        for (int bone = 0; bone < 21; bone++)
            for (int k = 0; k < 3; k++) {
                uint32_t n = ab_u32(c, d, at);
                at += 4;
                if (n < 2 || n > 4096)
                    ab_fail(c, "player_channels.empc: clip %#x track of %u keys", cl->id, n);
                ab_view kv = ab_sub(c, d, at, (size_t)n * 20);
                at += (size_t)n * 20;
                ab_pkey *keys = ab_alloc(c, sizeof(ab_pkey) * n);
                for (uint32_t i = 0; i < n; i++) {
                    const uint8_t *r = kv.p + 20 * (size_t)i;
                    keys[i].time = ab_rd_u16(r);
                    keys[i].hold = ab_rd_u16(r + 2);
                    for (int v = 0; v < 4; v++) {
                        keys[i].v[v] = ab_rd_f32(r + 4 + 4 * v);
                        if (!isfinite(keys[i].v[v]))
                            ab_fail(c, "player_channels.empc: clip %#x a key value is not finite", cl->id);
                    }
                    if (keys[i].hold > 1 || (i && keys[i].time <= keys[i - 1].time))
                        ab_fail(c, "player_channels.empc: clip %#x key order", cl->id);
                }
                if (keys[0].time || keys[n - 1].time != 65535)
                    ab_fail(c, "player_channels.empc: clip %#x track ends", cl->id);
                cl->keys[bone][k] = keys;
                cl->nkeys[bone][k] = n;
            }
    }
    if (at != d.n)
        ab_fail(c, "player_channels.empc: %zu bytes after the last clip", d.n - at);
}

void ab_pplay_begin(ab_ctx *c, ab_pplay *p, const ab_pbank *b, unsigned id)
{
    memset(p, 0, sizeof *p);
    for (int i = 0; i < b->nclips; i++)
        if (b->clips[i].id == id) {
            p->clip = &b->clips[i];
            break;
        }
    if (!p->clip)
        ab_fail(c, "player_channels.empc has no clip %#x", id);
    p->bank = b;
    const float frame = 0;
    p->remaining = e_sub((float)p->clip->duration, frame);
    for (int bone = 0; bone < 21; bone++)
        for (int k = 0; k < 3; k++) {
            const ab_pkey *keys = p->clip->keys[bone][k];
            uint32_t index = 1;
            while ((float)keys[index].time <= frame)
                index++;
            const ab_pkey *a = keys + index - 1, *bk = keys + index;
            p->cur[bone][k].index = index;
            p->cur[bone][k].remaining = e_sub((float)bk->time, frame);
            p->cur[bone][k].reciprocal = e_div(1, e_sub((float)bk->time, (float)a->time));
            float elapsed = e_sub(frame, (float)a->time);
            p->cur[bone][k].fraction = e_mul(p->cur[bone][k].reciprocal, elapsed);
            if (k)
                for (int v = 0; v < 3; v++) {
                    p->cur[bone][k].velocity[v] = e_mul(p->cur[bone][k].reciprocal, e_sub(bk->v[v], a->v[v]));
                    p->cur[bone][k].value[v] = e_madd(a->v[v], p->cur[bone][k].velocity[v], elapsed);
                }
        }
}

static int cursor_advance(ab_pplay *p, int bone, int k, float dt)
{
    const ab_pkey *keys = p->clip->keys[bone][k];
    uint32_t count = p->clip->nkeys[bone][k];
    __typeof__(p->cur[0][0]) *cu = &p->cur[bone][k];
    cu->remaining = e_sub(cu->remaining, dt);
    int hold = -1;
    if (cu->remaining <= 0) {
        if (cu->index + 1 >= count)
            return -2;
        const ab_pkey *a = keys + cu->index, *b = a + 1;
        float duration = e_sub((float)b->time, (float)a->time), elapsed = -cu->remaining;
        cu->remaining = e_add(cu->remaining, duration);
        cu->reciprocal = e_div(1, duration);
        cu->fraction = e_mul(elapsed, cu->reciprocal);
        if (k)
            for (int v = 0; v < 3; v++) {
                cu->velocity[v] = e_mul(cu->reciprocal, e_sub(b->v[v], a->v[v]));
                cu->value[v] = e_madd(a->v[v], elapsed, cu->velocity[v]);
            }
        cu->index++;
        hold = a->hold;
    } else if (k) {
        for (int v = 0; v < 3; v++)
            cu->value[v] = e_madd(cu->value[v], dt, cu->velocity[v]);
    } else {
        cu->fraction = e_madd(cu->fraction, dt, cu->reciprocal);
    }
    return hold;
}

void ab_pplay_advance(ab_ctx *c, ab_pplay *p)
{
    float rate = 1;
    while (rate > 0) {
        float step = rate <= 1 ? rate : 1;
        rate = e_sub(rate, step);
        float dt = step;
        while (dt > 0) {
            float st = dt <= 1 ? dt : 1;
            dt = e_sub(dt, st);
            if (p->remaining <= 1) {
                if (p->clip->next != -2)
                    ab_fail(c, "clip %#x loops (the restart path is not ported)", p->clip->id);
                continue;
            }
            p->remaining = e_sub(p->remaining, st);
            int hold = 0;
            for (int bone = 0; bone < 21; bone++)
                for (int k = 0; k < 3; k++) {
                    int r = cursor_advance(p, bone, k, st);
                    if (r == -2)
                        ab_fail(c, "clip %#x: a cursor ran past its last key", p->clip->id);
                    if (k == 2 && r >= 0)
                        hold = r;
                }
            if (hold)
                for (int bone = 0; bone < 21; bone++) {
                    p->cur[bone][0].reciprocal = 0;
                    memset(p->cur[bone][1].velocity, 0, sizeof p->cur[bone][1].velocity);
                    memset(p->cur[bone][2].velocity, 0, sizeof p->cur[bone][2].velocity);
                }
        }
    }
}

/* em_pose_quaternion_blend / em_pose_channels_matrix's arithmetic, then the host-float hierarchy */
void ab_pplay_palette(ab_ctx *c, const ab_pplay *p, float out[22][16])
{
    for (int v = 0; v < 3; v++)
        if (p->cur[0][1].value[v] != 0)
            ab_fail(c, "clip %#x: node 0 carries a translation", p->clip->id);
    for (int bone = 0; bone < 21; bone++) {
        float m[16];
        if (bone == 0) {
            memset(m, 0, sizeof m);
            m[0] = m[5] = m[10] = m[15] = 1;
        } else {
            const ab_pkey *keys = p->clip->keys[bone][0];
            const float *a = keys[p->cur[bone][0].index - 1].v, *b = keys[p->cur[bone][0].index].v;
            float t = p->cur[bone][0].fraction, q[4];
            if (!(t <= 1))
                t = 1;
            float inverse = e_sub(1, t);
            float dot = e_madd(e_mul(a[0], b[0]), a[1], b[1]);
            dot = e_add(e_mul(a[2], b[2]), dot);
            dot = e_madd(dot, a[3], b[3]);
            for (int k = 0; k < 4; k++)
                q[k] = dot < 0 ? e_msub(e_mul(b[k], t), a[k], inverse) : e_madd(e_mul(a[k], inverse), b[k], t);
            const float *tr = p->cur[bone][1].value, *sc = p->cur[bone][2].value;
            float xx = e_mul(q[0], q[0]), yy = e_mul(q[1], q[1]), zz = e_mul(q[2], q[2]);
            float xy = e_mul(q[0], q[1]), xz = e_mul(q[0], q[2]), yz = e_mul(q[1], q[2]);
            float wx = e_mul(q[3], q[0]), wy = e_mul(q[3], q[1]), wz = e_mul(q[3], q[2]);
            m[0] = e_sub(1, e_mul(2, e_add(yy, zz)));
            m[1] = e_mul(2, e_sub(xy, wz));
            m[2] = e_mul(2, e_add(xz, wy));
            m[3] = 0;
            m[4] = e_mul(2, e_add(xy, wz));
            m[5] = e_sub(1, e_mul(2, e_add(xx, zz)));
            m[6] = e_mul(2, e_sub(yz, wx));
            m[7] = 0;
            m[8] = e_mul(2, e_sub(xz, wy));
            m[9] = e_mul(2, e_add(yz, wx));
            m[10] = e_sub(1, e_mul(2, e_add(xx, yy)));
            m[11] = 0;
            memcpy(m + 12, tr, 12);
            m[15] = 1;
            for (int col = 0; col < 3; col++)
                for (int r = 0; r < 3; r++)
                    m[col * 4 + r] = e_mul(m[col * 4 + r], sc[col]);
        }
        int parent = p->bank->parents[bone];
        if (parent < 0) {
            memcpy(out[bone], m, sizeof m);
        } else {
            const float *a = out[parent];
            for (int col = 0; col < 4; col++)
                for (int r = 0; r < 4; r++) {
                    float v = a[r] * m[col * 4];
                    for (int k = 1; k < 4; k++)
                        v += a[k * 4 + r] * m[col * 4 + k];
                    out[bone][col * 4 + r] = v;
                }
        }
    }
    memset(out[21], 0, sizeof out[21]);
    out[21][0] = out[21][5] = out[21][10] = out[21][15] = 1;
}

/* ==== EMD3 ==== */

ab_emdl_hdr ab_emdl_parse(ab_ctx *c, ab_view d)
{
    ab_emdl_hdr h;
    if (d.n < 36 || memcmp(d.p, "EMD3", 4))
        ab_fail(c, "not an EMD3 file");
    h.bones = ab_rd_u32(d.p + 4);
    h.verts = ab_rd_u32(d.p + 8);
    h.indices = ab_rd_u32(d.p + 12);
    h.frames = ab_rd_u32(d.p + 16);
    h.fps = ab_rd_f32(d.p + 20);
    h.textures = ab_rd_u32(d.p + 24);
    h.flags = ab_rd_u32(d.p + 28);
    h.nclips = ab_rd_u32(d.p + 32);
    h.clips_at = 36 + (size_t)h.bones * 4 + (size_t)h.textures * 16;
    h.mesh_at = h.clips_at + (size_t)h.nclips * 16;
    h.palette_at = h.mesh_at + (size_t)h.verts * 40 + (size_t)h.indices * 4;
    h.texture_at = h.palette_at + (size_t)h.frames * h.bones * 64;
    if (h.texture_at > d.n)
        ab_fail(c, "EMD3: the palette runs past the file");
    return h;
}

void ab_emdl_clip(ab_view d, const ab_emdl_hdr *h, uint32_t i, uint32_t *id, uint32_t *first, uint32_t *count,
                  float *fps)
{
    const uint8_t *e = d.p + h->clips_at + 16 * (size_t)i;
    *id = ab_rd_u32(e);
    *first = ab_rd_u32(e + 4);
    *count = ab_rd_u32(e + 8);
    *fps = ab_rd_f32(e + 12);
}
