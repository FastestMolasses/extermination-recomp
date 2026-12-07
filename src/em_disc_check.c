/* em_disc_check.c — the disc image check (em_disc_check.h).
 *
 * ISO9660 (ECMA-119): the primary volume descriptor is logical sector 16
 * (2048-byte sectors), type 1, "CD001", version 1; its root directory record
 * sits at byte 156. A directory record: length (byte 0), extent LBA (2,
 * little-endian), data length (10), flags (25, bit 1 = directory), name
 * length (32), name (33). Records never cross a sector; a zero length byte
 * ends the sector's records. File names carry ";1".
 */
#include "em_disc_check.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SECTOR 2048u

/* ---- SHA-1 (FIPS 180-4) ------------------------------------------------ */
typedef struct {
    uint32_t h[5];
    uint64_t len;
    uint8_t  buf[64];
    size_t   fill;
} Sha1;

static uint32_t rol(uint32_t x, int n) { return (x << n) | (x >> (32 - n)); }

static void sha1_block(Sha1 *s, const uint8_t *p)
{
    uint32_t w[80];
    for (int i = 0; i < 16; ++i)
        w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 |
               (uint32_t)p[4 * i + 3];
    for (int i = 16; i < 80; ++i) w[i] = rol(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    uint32_t a = s->h[0], b = s->h[1], c = s->h[2], d = s->h[3], e = s->h[4];
    for (int i = 0; i < 80; ++i) {
        uint32_t f, k;
        if (i < 20)      { f = (b & c) | (~b & d);           k = 0x5A827999u; }
        else if (i < 40) { f = b ^ c ^ d;                    k = 0x6ED9EBA1u; }
        else if (i < 60) { f = (b & c) | (b & d) | (c & d);  k = 0x8F1BBCDCu; }
        else             { f = b ^ c ^ d;                    k = 0xCA62C1D6u; }
        uint32_t t = rol(a, 5) + f + e + k + w[i];
        e = d; d = c; c = rol(b, 30); b = a; a = t;
    }
    s->h[0] += a; s->h[1] += b; s->h[2] += c; s->h[3] += d; s->h[4] += e;
}

static void sha1_init(Sha1 *s)
{
    static const uint32_t h0[5] = {0x67452301u, 0xEFCDAB89u, 0x98BADCFEu, 0x10325476u, 0xC3D2E1F0u};
    memcpy(s->h, h0, sizeof h0);
    s->len = 0;
    s->fill = 0;
}

static void sha1_update(Sha1 *s, const uint8_t *p, size_t n)
{
    s->len += n;
    while (n) {
        size_t take = 64 - s->fill < n ? 64 - s->fill : n;
        memcpy(s->buf + s->fill, p, take);
        s->fill += take;
        p += take;
        n -= take;
        if (s->fill == 64) {
            sha1_block(s, s->buf);
            s->fill = 0;
        }
    }
}

static void sha1_hex(Sha1 *s, char out[41])
{
    const uint64_t bits = s->len * 8u;
    static const uint8_t pad = 0x80, zero = 0;
    sha1_update(s, &pad, 1);
    while (s->fill != 56) sha1_update(s, &zero, 1);
    uint8_t lenb[8];
    for (int i = 0; i < 8; ++i) lenb[i] = (uint8_t)(bits >> (56 - 8 * i));
    sha1_update(s, lenb, 8);
    for (int i = 0; i < 5; ++i) snprintf(out + 8 * i, 9, "%08x", s->h[i]);
}

void em_disc_sha1_hex(const uint8_t *data, size_t len, char out[41])
{
    Sha1 s;
    sha1_init(&s);
    sha1_update(&s, data, len);
    sha1_hex(&s, out);
}

/* ---- the image ---------------------------------------------------------- */
static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int read_at(FILE *f, uint64_t off, void *dst, size_t n)
{
    if (fseeko(f, (off_t)off, SEEK_SET) != 0) return -1;
    return fread(dst, 1, n, f) == n ? 0 : -1;
}

/* Find `name` (no ";1") in the root directory; its extent and size. */
static int find_root_file(FILE *f, const uint8_t *root_rec, const char *name, uint32_t *lba, uint32_t *size)
{
    const uint32_t dir_lba = le32(root_rec + 2), dir_len = le32(root_rec + 10);
    if (dir_len == 0 || dir_len > 64u * SECTOR) return -1;
    uint8_t *dir = malloc(dir_len);
    if (!dir || read_at(f, (uint64_t)dir_lba * SECTOR, dir, dir_len) != 0) {
        free(dir);
        return -1;
    }
    const size_t want = strlen(name);
    int found = -1;
    for (uint32_t off = 0; off < dir_len && found < 0;) {
        const uint8_t len = dir[off];
        if (len == 0) {
            off = (off / SECTOR + 1) * SECTOR;
            continue;
        }
        if (len < 34 || off + len > dir_len) break;
        const uint8_t nlen = dir[off + 32];
        const char *n = (const char *)dir + off + 33;
        size_t base = nlen;
        for (size_t i = 0; i < nlen; ++i)
            if (n[i] == ';') { base = i; break; }
        if (!(dir[off + 25] & 2) && base == want && 33u + nlen <= len) {
            int same = 1;
            for (size_t i = 0; i < want; ++i) {
                char a = n[i], b = name[i];
                if (a >= 'a' && a <= 'z') a = (char)(a - 32);
                if (b >= 'a' && b <= 'z') b = (char)(b - 32);
                if (a != b) { same = 0; break; }
            }
            if (same) {
                *lba = le32(dir + off + 2);
                *size = le32(dir + off + 10);
                found = 0;
            }
        }
        off += len;
    }
    free(dir);
    return found;
}

static const char *region_of(const char *product)
{
    static const struct { const char *prefix, *region; } k[] = {
        {"SCUS", "USA (NTSC-U/C)"}, {"SLUS", "USA (NTSC-U/C)"}, {"PBPX", "demo / bundle disc"},
        {"SCES", "Europe (PAL)"},  {"SLES", "Europe (PAL)"},  {"SCED", "Europe (PAL) demo"},
        {"SCPS", "Japan (NTSC-J)"}, {"SLPS", "Japan (NTSC-J)"}, {"SLPM", "Japan (NTSC-J)"},
        {"SCAJ", "Asia (NTSC-J)"},  {"SLAJ", "Asia (NTSC-J)"},  {"SCKA", "Korea (NTSC-K)"},
        {"SLKA", "Korea (NTSC-K)"},
    };
    for (size_t i = 0; i < sizeof k / sizeof k[0]; ++i)
        if (!strncmp(product, k[i].prefix, 4)) return k[i].region;
    return "";
}

static EmDiscStatus finish(EmDiscInfo *info, EmDiscStatus st, const char *msg)
{
    info->status = st;
    snprintf(info->message, sizeof info->message, "%s", msg);
    return st;
}

EmDiscStatus em_disc_check(const char *path, const char *elf_override, EmDiscInfo *info)
{
    EmDiscInfo local;
    if (!info) info = &local;
    memset(info, 0, sizeof *info);
    FILE *f = path ? fopen(path, "rb") : NULL;
    if (!f) return finish(info, EM_DISC_UNREADABLE, "The file cannot be opened. Check that it still exists "
                                                     "and that you may read it.");
    uint8_t pvd[SECTOR];
    if (read_at(f, 16u * SECTOR, pvd, SECTOR) != 0 || memcmp(pvd, "\001CD001\001", 7) != 0) {
        /* A raw image: 2352-byte sectors starting with the CD sync pattern. */
        static const uint8_t sync[12] = {0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0};
        uint8_t head[12], raw_pvd[8];
        const int raw = read_at(f, 0, head, sizeof head) == 0 && !memcmp(head, sync, sizeof sync);
        const int raw_iso = raw && (read_at(f, 16u * 2352u + 24u, raw_pvd, 7) == 0 ||
                                    read_at(f, 16u * 2352u + 16u, raw_pvd, 7) == 0) &&
                            !memcmp(raw_pvd, "\001CD001\001", 7);
        fclose(f);
        if (raw || raw_iso)
            return finish(info, EM_DISC_RAW_IMAGE,
                          "This is a raw disc image (2352-byte sectors, usually a .bin with a .cue). "
                          "Extermination needs a plain .iso (2048-byte sectors) of the DVD: make one "
                          "with your dumping tool, or convert this image to .iso.");
        return finish(info, EM_DISC_NOT_ISO,
                      "This file is not a disc image: it has no ISO 9660 volume. Choose the .iso of "
                      "your Extermination disc.");
    }
    uint32_t cnf_lba, cnf_size;
    char cnf[1024] = {0};
    if (find_root_file(f, pvd + 156, "SYSTEM.CNF", &cnf_lba, &cnf_size) != 0 || cnf_size == 0 ||
        read_at(f, (uint64_t)cnf_lba * SECTOR, cnf, cnf_size < sizeof cnf - 1 ? cnf_size : sizeof cnf - 1) != 0) {
        fclose(f);
        return finish(info, EM_DISC_NOT_PS2,
                      "This disc image is not a PlayStation 2 game (it has no SYSTEM.CNF). Choose the "
                      ".iso of your Extermination disc.");
    }
    /* BOOT2 = cdrom0:\SCUS_971.12;1 */
    char boot[64] = {0};
    const char *b2 = strstr(cnf, "BOOT2");
    if (b2) {
        const char *s = strchr(b2, '\\');
        const char *colon = strchr(b2, ':');
        if (!s || (colon && colon > s)) s = colon;
        if (s) {
            ++s;
            size_t n = 0;
            while (s[n] && s[n] != ';' && s[n] != '\r' && s[n] != '\n' && n < sizeof boot - 1) {
                boot[n] = s[n];
                n++;
            }
        }
    }
    const char *vm = strstr(cnf, "VMODE");
    if (vm) {
        const char *eq = strchr(vm, '=');
        if (eq) {
            while (*++eq == ' ') {}
            size_t n = 0;
            while (eq[n] && eq[n] != '\r' && eq[n] != '\n' && n < sizeof info->video - 1) {
                info->video[n] = eq[n];
                n++;
            }
        }
    }
    if (!boot[0]) {
        fclose(f);
        return finish(info, EM_DISC_NOT_PS2,
                      "This disc image is not a PlayStation 2 game (its SYSTEM.CNF names no boot "
                      "program; a PlayStation 1 disc looks like this). Choose the .iso of your "
                      "Extermination disc.");
    }
    /* "SCUS_971.12" -> "SCUS-97112" */
    {
        size_t n = 0;
        for (const char *p = boot; *p && n < sizeof info->product - 1; ++p) {
            if (*p == '.') continue;
            info->product[n++] = *p == '_' ? '-' : *p;
        }
    }
    snprintf(info->region, sizeof info->region, "%s", region_of(boot));
    if (strcmp(boot, EM_DISC_BOOT_NAME) != 0) {
        fclose(f);
        char msg[512];
        snprintf(msg, sizeof msg,
                 "This is the PlayStation 2 disc %s%s%s%s, not the one this port is made for. It needs "
                 "Extermination for the USA (SCUS-97112); other regions' discs are not supported yet.",
                 info->product, info->region[0] ? " (" : "", info->region, info->region[0] ? ")" : "");
        return finish(info, EM_DISC_OTHER_GAME, msg);
    }
    uint8_t *elf = NULL;
    size_t elf_len = 0;
    if (elf_override && elf_override[0]) {
        FILE *e = fopen(elf_override, "rb");
        if (e && fseeko(e, 0, SEEK_END) == 0) {
            const off_t n = ftello(e);
            if (n > 0 && n < (64 << 20) && fseeko(e, 0, SEEK_SET) == 0 && (elf = malloc((size_t)n)) &&
                fread(elf, 1, (size_t)n, e) == (size_t)n)
                elf_len = (size_t)n;
        }
        if (e) fclose(e);
    } else {
        uint32_t lba, size;
        if (find_root_file(f, pvd + 156, EM_DISC_BOOT_NAME, &lba, &size) == 0 && size > 0 &&
            size < (64u << 20) && (elf = malloc(size)) && read_at(f, (uint64_t)lba * SECTOR, elf, size) == 0)
            elf_len = size;
    }
    fclose(f);
    if (!elf_len) {
        free(elf);
        return finish(info, EM_DISC_MODIFIED,
                      "This disc image's boot program SCUS_971.12 cannot be read: the image is cut "
                      "short or damaged. Dump the disc again.");
    }
    em_disc_sha1_hex(elf, elf_len, info->sha1);
    free(elf);
    if (strcmp(info->sha1, EM_DISC_BOOT_SHA1) != 0)
        return finish(info, EM_DISC_MODIFIED,
                      "This is Extermination (SCUS-97112), but its boot program differs from the "
                      "original release (a modified, patched or rebuilt image). Use an unmodified "
                      "dump of your disc.");
    return finish(info, EM_DISC_OK, "Extermination (USA, SCUS-97112): this disc image is the right one.");
}
