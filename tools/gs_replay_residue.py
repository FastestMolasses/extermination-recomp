#!/usr/bin/env python3
"""The CPU GS model's in-game residue: the original's own GS stream through the model.

For each kept GS dump of the original (decomp build/gspics/{orig,gsdump}/<take>/r<R>/,
made by tools/capture_gs_original.py --gs-dump under the PCSX2 fork's SOFTWARE
renderer), this replays the original's field-0 GIF transfers (every transfer
before the dump's first vsync, every path, in order) through the CPU model
(src/gs/em_gs_raster.c), starting from the GS memory at stop 1 (s1.vram) and
the model's reset registers, as ONE em_gs_gif call and ONE em_gs_flush: a flush
per transfer would end a span at every transfer boundary, which the original's
stream does not do (docs/GS_EXACT.md 3.7; on g40_costume_close row 2700 it
gives 532 pixels instead of 14). It compares the drawn field (the buffer the
CRTC shows at stop 3, DISPFB2: FBP 0 in most scenes, 0x38 in AREA04's a04c;
FBW 8, 512 x 224, PSMCT32) with the fork's FINISHED buffer at stop 3 (s3.vram), and
reports the pixels whose R, G or B differ, the largest channel difference, the
words of the field's Z buffer (ZBUF_1 as the stream left it, the field's width;
since lane GS-MODEL round 7) that differ, and
for each such pixel the last four primitives that changed its word (a second
replay with the model's draw hook, EmGs.draw_hook, watching the off pixels):
their numbers among the field's drawn primitives, PRIM (the attribute bits and
the primitive type), kind, vertices in window pixels, TEX0, ALPHA, TEST. The
summary names, per pixel, the last writer that is not a field-wide overlay
(a primitive whose box covers half the field blends every pixel, so it carries
an earlier writer's difference rather than making one).

A stop whose json says `renderer` 17 (the hardware renderer) is refused: only
software stops (13) are the pixel reference (FINISH_LINE.md section 54).

The pinned counts (PINS) are the model's residue at the last measurement; the
`make test-gs-replay-residue` target fails when a count changes, so a model
change that moves the in-game residue states its new numbers. Default: three
dumps; EM_TEST_FULL=1 every pinned dump. Dumps missing on this machine are
skipped (they are local captures).

The dumps hold disc-derived data (texels, the game's packets); this tool reads
them at run time and prints coordinates, register values and colours only.

Usage (port root; native arm64 macOS; numpy, zstd on PATH):
  python3 tools/gs_replay_residue.py                     # the pinned dumps (quick / EM_TEST_FULL=1)
  python3 tools/gs_replay_residue.py g42_l10:1500 -v     # one dump, every off pixel and its writer
  python3 tools/gs_replay_residue.py --list              # the pins
"""
import argparse
import ctypes as C
import hashlib
import json
import os
import subprocess
import sys
from collections import Counter
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
from compare_gs_frame import ct32_words  # noqa: E402
from gs_dump_prims import read_dump  # noqa: E402

DECOMP = ROOT.parent / 'extermination-decomp'
GSPICS = DECOMP / 'build/gspics'
OUT = ROOT / 'build/gs_replay_residue'
W, H = 512, 224

# Round 5 of lane
# GS-MODEL (2026-12-07, the STQ triangles' binary32 setup, GS_EXACT.md 4.5) took the total from 178 to 28; round 6
# (the colour / fog row start from the same setup, 3.2, and the binary32 edges, 3.1) from 28 to 13, and FIN-SWEEP
# round 9's four dumps (FINISH_LINE.md section 58: 35 pixels with round 4's model) are 0; round 7 (Z from the same
# setup, GS_EXACT.md 3.3) took g61_water 400's 10 to 0 and pins the field's Z buffer too: 3,191 Z words off in the 15
# dumps before (43 / 44 / 122 / 49 / 52 / 331 / 1,727 / 27 / 16 / 28 / 26 / 92 / 489 / 38 / 107 in PINS order), 0 since.
# key: (folder under build/gspics, row) -> pixels off (R, G or B), max channel difference, Z words off in the
# field's Z buffer.
PINS = {
    'g42_l10:1500': ('orig/g42_l10', 1500, 0, 0, 0),
    'g42_l10b:1498': ('orig/g42_l10b', 1498, 0, 0, 0),
    'g61_water:40': ('orig/g61_water', 40, 0, 0, 0),
    'g61_water:200': ('orig/g61_water', 200, 0, 0, 0),
    'g61_water:400': ('orig/g61_water', 400, 0, 0, 0),
    'g40_costume_close:2700': ('orig/g40_costume_close', 2700, 0, 0, 0),
    'g40_costume_close:3400': ('orig/g40_costume_close', 3400, 0, 0, 0),
    'gsdump_g73:2700': ('gsdump/g73_area04_area20', 2700, 0, 0, 0),
    'gsdump_g73:3500': ('gsdump/g73_area04_area20', 3500, 0, 0, 0),
    'haze_sw:6480': ('orig/fc_l15c_g47_haze_face_sw', 6480, 0, 0, 0),
    'haze_sw:6500': ('orig/fc_l15c_g47_haze_face_sw', 6500, 0, 0, 0),
    # FIN-SWEEP round 9's dumps (FINISH_LINE.md section 58): the streams of g16 rows 6148 / 6150, g15 row 3238 and
    # the AREA04 a04c field (FBP 0x38); 4 (max 27), 15, 12 and 4 pixels with round 4's model
    'g16_boxes6148:6148': ('orig/g16_boxes6148', 6148, 0, 0, 0),
    'g15_tendrils3238:3238': ('orig/g15_tendrils3238', 3238, 0, 0, 0),
    'g16_boxes6150:6150': ('orig/g16_boxes6150', 6150, 0, 0, 0),
    'h_a04c_gs:2250': ('orig/h_a04c_gs', 2250, 0, 0, 0),
}
QUICK = ('g42_l10b:1498', 'g61_water:400', 'h_a04c_gs:2250')

SHIM = r'''
#include <stdlib.h>
#include <string.h>
#include "gs/em_gs_raster.h"

typedef struct {
    uint32_t count, prim, kind, nv;
    int32_t x[3], y[3];
    uint64_t tex0, alpha, xyoffset, test;
} Writer;

#define HIST 4                         /* writers kept per pixel, the last first */
typedef struct {
    EmGs gs;
    uint32_t n, drawn;
    uint32_t *addr, *prev;
    Writer *last;                      /* n x HIST */
} Rr;

static void hook(void *ctx, uint64_t prim, unsigned kind, const EmGsVertex *v, const EmGsContext *c)
{
    Rr *r = ctx;
    const uint32_t *m = (const uint32_t *)r->gs.mem;
    r->drawn++;
    for (uint32_t i = 0; i < r->n; i++) {
        const uint32_t w = m[r->addr[i]];
        if (w == r->prev[i]) continue;
        r->prev[i] = w;
        memmove(&r->last[i * HIST + 1], &r->last[i * HIST], (HIST - 1) * sizeof(Writer));
        Writer *o = &r->last[i * HIST];
        o->count = r->drawn;
        o->prim = (uint32_t)prim;
        o->kind = kind;
        o->nv = kind == 0 ? 1 : kind == 3 ? 3 : 2;
        for (unsigned k = 0; k < 3; k++) {
            o->x[k] = k < o->nv ? v[k].x : 0;
            o->y[k] = k < o->nv ? v[k].y : 0;
        }
        o->tex0 = c->tex0;
        o->alpha = c->alpha;
        o->xyoffset = c->xyoffset;
        o->test = c->test;
    }
}

/* Replays the stream from mem (EM_GS_MEM_BYTES, changed in place) in one
 * em_gs_gif call and one flush; with n watched words, records each one's
 * last HIST changing primitives in last[] (n x HIST Writers, the last first). Returns the
 * refusal bits; *drawn the primitives drawn. */
unsigned rr_replay(uint8_t *mem, const uint8_t *gif, size_t bytes, uint32_t n, const uint32_t *addr,
                   void *last, uint32_t *drawn, uint32_t *refused, uint64_t *zbuf)
{
    Rr *r = calloc(1, sizeof *r);
    if (!r) return ~0u;
    em_gs_init(&r->gs, mem);
    r->n = n;
    r->addr = (uint32_t *)addr;
    r->last = last;
    if (n) {
        r->prev = malloc(n * sizeof *r->prev);
        for (uint32_t i = 0; i < n; i++) r->prev[i] = ((const uint32_t *)mem)[addr[i]];
    }
    r->gs.draw_hook = hook;
    r->gs.draw_hook_ctx = r;
    em_gs_gif(&r->gs, gif, bytes);
    em_gs_flush(&r->gs);
    const unsigned ref = r->gs.refusals;
    *drawn = r->drawn;
    *refused = r->gs.refused_prims;
    *zbuf = r->gs.ctx[0].zbuf;
    em_gs_release(&r->gs);
    free(r->prev);
    free(r);
    return ref;
}
unsigned rr_writer_size(void) { return sizeof(Writer); }
/* the w x h Z values of the buffer ZBUF_1 names (ZBP, PSM), fbw wide, through the model's addressing */
void rr_read_z(uint8_t *mem, uint64_t zbuf, uint32_t fbw, uint32_t w, uint32_t h, uint32_t *out)
{
    EmGs g;
    em_gs_init(&g, mem);
    const uint32_t zbp = (uint32_t)(zbuf & 0x1FF) * 32, psm = 0x30 | (uint32_t)((zbuf >> 24) & 0xF);
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++)
            out[y * w + x] = em_gs_read_pixel(&g, zbp, fbw, psm, x, y);
}
unsigned rr_hist(void) { return HIST; }
'''


class Writer(C.Structure):
    _fields_ = [('count', C.c_uint32), ('prim', C.c_uint32), ('kind', C.c_uint32), ('nv', C.c_uint32),
                ('x', C.c_int32 * 3), ('y', C.c_int32 * 3),
                ('tex0', C.c_uint64), ('alpha', C.c_uint64), ('xyoffset', C.c_uint64), ('test', C.c_uint64)]


def build():
    OUT.mkdir(parents=True, exist_ok=True)
    shim = OUT / 'shim.c'
    shim.write_text(SHIM)
    lib = OUT / ('libgsreplay.dylib' if sys.platform == 'darwin' else 'libgsreplay.so')
    # the main build's flags (-O2 -ffp-contract=off), so the model is compiled as the game's
    cmd = ['cc', '-O2', '-ffp-contract=off', '-Wall', '-Wextra', '-Werror', '-fPIC',
           '-dynamiclib' if sys.platform == 'darwin' else '-shared', '-Isrc',
           'src/gs/em_gs_raster.c', str(shim.relative_to(ROOT)), '-lm', '-o', str(lib)]
    digest = hashlib.sha256(' '.join(cmd).encode())
    for p in ('src/gs/em_gs_raster.c', 'src/gs/em_gs_raster.h'):
        digest.update((ROOT / p).read_bytes())
    digest.update(SHIM.encode())
    stamp = lib.with_suffix('.sha256')
    if not lib.exists() or not stamp.exists() or stamp.read_text() != digest.hexdigest():
        subprocess.run(cmd, cwd=ROOT, check=True)
        stamp.write_text(digest.hexdigest())
    n = C.CDLL(str(lib))
    n.rr_replay.restype = C.c_uint
    n.rr_replay.argtypes = [C.c_void_p, C.c_char_p, C.c_size_t, C.c_uint32, C.c_void_p, C.c_void_p,
                            C.POINTER(C.c_uint32), C.POINTER(C.c_uint32), C.POINTER(C.c_uint64)]
    n.rr_read_z.argtypes = [C.c_void_p, C.c_uint64, C.c_uint32, C.c_uint32, C.c_uint32, C.c_void_p]
    n.rr_writer_size.restype = C.c_uint
    n.rr_hist.restype = C.c_uint
    if n.rr_writer_size() != C.sizeof(Writer):
        raise SystemExit('gs_replay_residue: the Writer layout differs between the shim and ctypes')
    return n


def field0_stream(dump):
    """The GIF bytes of every transfer before the dump's first vsync, in order."""
    parts = []
    for p in read_dump(str(dump)):
        if p[0] == 'vsync':
            break
        parts.append(p[2])
    return b''.join(parts)


def stop_json(d, k):
    j = json.loads((d / f's{k}.json').read_text())
    r = j.get('renderer')
    if r != 13:
        raise SystemExit(f'{d}/s{k}.json: renderer {r} is not the software renderer (13); '
                         'a hardware stop (17) is not the pixel reference (FINISH_LINE.md section 54)')
    return j


def replay(lib, d, watch=None):
    """(model memory as words, drawn, refusals, refused prims, writers, stream bytes, ZBUF_1 at the end)."""
    stop_json(d, 1)
    stop_json(d, 3)
    mem = np.frombuffer((d / 's1.vram').read_bytes(), dtype=np.uint8).copy()
    if mem.size != 4 << 20:
        raise SystemExit(f'{d}/s1.vram is not 4 MiB')
    gif = field0_stream(d / 's1.gs.zst')
    n = 0 if watch is None else len(watch)
    addr = np.ascontiguousarray(watch if n else np.zeros(1), dtype=np.uint32)
    hist = lib.rr_hist()
    last = (Writer * (max(1, n) * hist))()
    drawn, refused, zbuf = C.c_uint32(), C.c_uint32(), C.c_uint64()
    ref = lib.rr_replay(mem.ctypes.data, gif, len(gif), n, addr.ctypes.data, C.addressof(last),
                        C.byref(drawn), C.byref(refused), C.byref(zbuf))
    writers = [[w for w in last[i * hist:(i + 1) * hist] if w.count] for i in range(n)]
    return mem.view('<u4'), drawn.value, ref, refused.value, writers, len(gif), zbuf.value


def z_words(lib, mem, zbuf, fbw):
    """The field's Z buffer (ZBUF_1's ZBP and format, the field's width) as H x W values of the format's bits."""
    out = np.zeros(W * H, dtype=np.uint32)
    lib.rr_read_z(np.ascontiguousarray(mem).ctypes.data, zbuf, fbw, W, H, out.ctypes.data)
    fmt = (zbuf >> 24) & 0xF
    return out & (0xFFFFFFFF if fmt == 0 else 0xFFFFFF if fmt == 1 else 0xFFFF)


def fmt(w):
    w = int(w)
    return f'{w & 0xFF:3d} {(w >> 8) & 0xFF:3d} {(w >> 16) & 0xFF:3d}'


def verts(w):
    xo, yo = w.xyoffset & 0xFFFF, (w.xyoffset >> 32) & 0xFFFF
    return [((w.x[k] - xo) / 16, (w.y[k] - yo) / 16) for k in range(w.nv)]


def wide(w):
    v = verts(w)
    xs, ys = [p[0] for p in v], [p[1] for p in v]
    return (max(xs) - min(xs)) * (max(ys) - min(ys)) >= 0.5 * W * H * (0.5 if w.kind == 3 else 1)


def desc(w):
    v = ' '.join(f'({x:.2f},{y:.2f})' for x, y in verts(w))
    return f'#{w.count} PRIM {w.prim:#05x} kind {w.kind} {v} TEX0 {w.tex0:#x} ALPHA {w.alpha:#x} TEST {w.test:#x}'


def field_fb(d):
    """The field's FBP and FBW: the buffer the CRTC shows at stop 3 (DISPFB2; the game draws one field buffer
    and shows it, at FBP 0 in most scenes and 0x38 in AREA04's a04c, FINISH_LINE.md section 58)."""
    v = int(stop_json(d, 3)['regs']['DISPFB2'], 16)
    fbp, fbw, psm = v & 0x1FF, (v >> 9) & 0x3F, (v >> 15) & 0x1F
    if psm != 0 or fbw != W // 64:
        raise SystemExit(f'{d}/s3.json: DISPFB2 {v:#x} is not a {W}-wide PSMCT32 field')
    return fbp, fbw


def measure(lib, folder, row):
    d = GSPICS / folder / f'r{row}'
    fbp, fbw = field_fb(d)
    words = ct32_words(fbp, fbw).ravel()
    ref = np.frombuffer((d / 's3.vram').read_bytes(), dtype='<u4')[words]
    model, drawn, refusals, refused, _, nbytes, zbuf = replay(lib, d)
    got = model[words]
    # the field's Z buffer, ZBUF_1 as the stream left it (GS_EXACT.md 3.3: every Z word, since lane GS-MODEL
    # round 7)
    refmem = np.frombuffer((d / 's3.vram').read_bytes(), dtype=np.uint8)
    zoff = int((z_words(lib, model.view(np.uint8), zbuf, fbw) != z_words(lib, refmem, zbuf, fbw)).sum())
    rgb = lambda w: np.stack([(w >> s) & 0xFF for s in (0, 8, 16)], axis=1).astype(np.int16)
    diff = np.abs(rgb(got) - rgb(ref)).max(axis=1)
    off = np.nonzero(diff)[0]
    res = dict(fbp=fbp, pixels=int(off.size), max=int(diff.max()), z=zoff, zbuf=zbuf, drawn=drawn, refusals=refusals, refused=refused,
               bytes=nbytes, writers=Counter(), rows=[])
    if off.size:
        _, _, _, _, hist, _, _ = replay(lib, d, words[off])
        for i, ws in zip(off, hist):
            y, x = divmod(int(i), W)
            # the field-wide overlays (a box of at least half the field) blend
            # every pixel; the summary names the last writer below them
            local = [w for w in ws if not wide(w)]
            src = (local or ws or [None])[0]
            res['writers'][f'{src.prim:#05x}/{src.kind}' if src else 'none'] += 1
            res['rows'].append(f'  {x:3d},{y:3d} model {fmt(got[i])} ref {fmt(ref[i])} d {int(diff[i])}' +
                               ''.join(f'\n      {desc(w)}' for w in ws) if ws else
                               f'  {x:3d},{y:3d} model {fmt(got[i])} ref {fmt(ref[i])} d {int(diff[i])}: '
                               'no primitive of the field wrote it')
    return res


def main(argv):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('keys', nargs='*', help='pinned keys (see --list) or FOLDER:ROW under build/gspics')
    ap.add_argument('-v', '--verbose', action='store_true', help='every off pixel with its last writer')
    ap.add_argument('--list', action='store_true')
    ap.add_argument('--no-pins', action='store_true', help='report only; never fail on a changed count')
    a = ap.parse_args(argv)
    if a.list:
        for k, (f, r, n, m, z) in PINS.items():
            print(f'{k:26s} {f}/r{r}: {n} pixels, max {m}, Z words {z}')
        return 0
    full = os.environ.get('EM_TEST_FULL') == '1'
    keys = a.keys or (list(PINS) if full else list(QUICK))
    lib = build()
    fails = []
    print(f'gs_replay_residue: mode {"full" if full or a.keys else "quick"}: {len(keys)} of {len(PINS)} pinned dumps')
    for k in keys:
        if k in PINS:
            folder, row, pin_n, pin_m, pin_z = PINS[k]
        else:
            folder, _, row = k.rpartition(':')
            row, pin_n, pin_m, pin_z = int(row), None, None, None
        if not (GSPICS / folder / f'r{row}' / 's1.gs.zst').exists():
            print(f'  SKIP {k}: no dump on this machine ({folder}/r{row})')
            continue
        r = measure(lib, folder, row)
        ws = ', '.join(f'{w} {n}' for w, n in r['writers'].most_common())
        ok = pin_n is None or a.no_pins or (r['pixels'], r['max'], r['z']) == (pin_n, pin_m, pin_z)
        tag = 'PASS' if ok else 'FAIL'
        pin = '' if pin_n is None else f' (pin {pin_n}, max {pin_m}, Z {pin_z})'
        print(f'  {tag} {k} (FBP {r["fbp"]:#x}): {r["pixels"]} pixels off, max {r["max"]}, Z words off {r["z"]} '
              f'(ZBUF {r["zbuf"]:#x}){pin}; {r["drawn"]} primitives drawn, '
              f'refusals {r["refusals"]:#x}; last writers below field-wide overlays (PRIM/kind): {ws or "-"}')
        if a.verbose:
            print('\n'.join(r['rows']))
        if not ok:
            fails.append(k)
    if fails:
        print(f'gs_replay_residue: FAIL: {", ".join(fails)} changed; if the model change is meant, '
              'update PINS and GS_EXACT.md 7 / 8.2 with the new counts')
        return 1
    print('gs_replay_residue: PASS')
    return 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
