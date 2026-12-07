#!/usr/bin/env python3
"""Re-measure the recorded EE float vectors on the debugging fork
(EE_FLOAT_MODEL.md section 1; FINISH_LINE.md section 32).

Every record of build/startup-reference/ee_float/vectors/*.jsonl (recorded on
PCSX2 v2.6.3) is re-executed on the fork from its own recorded inputs, through
the same harness (tools/ee_float/harness.py, slot 04: write the operands, set
pc to the original instance, single-step, read back), and the outputs are
compared. Output: <out>/<phase>.jsonl (the fork's records) + summary.json;
the recorded vectors are only read. Starts one hidden fork session through the
decomp's pcsx2_session (its run lock; it stops the session it started).
  python3 tools/ee_float_fork_replay.py <out dir>
A masked-off lane (dest mask) holds the register's earlier value, which the
replay does not restore when the destination aliases an operand, so compare
written lanes only for those (16 vftoi0 records with dest mask 3, 2026-12-07).
"""
import json, sys, time
from pathlib import Path
DECOMP = Path(__file__).resolve().parents[2] / 'extermination-decomp'
sys.path.insert(0, str(DECOMP / 'tools/ee_float'))
from harness import *          # noqa: F401,F403  (session, Rig, W, STEP, READ, word, DATA)

OUT = Path(sys.argv[1])
OUT.mkdir(parents=True, exist_ok=True)
VEC = DATA / 'vectors'


def fields(va):
    w = word(va)
    return {'fd': (w >> 6) & 31, 'fs': (w >> 11) & 31, 'ft': (w >> 16) & 31, 'dest': (w >> 21) & 15,
            'bc': w & 3, 'fsf': (w >> 21) & 3, 'ftf': (w >> 23) & 3}


MULA, MSUB = 0x154650, 0x169524
UNARY = ('vabs', 'vftoi0', 'vftoi4', 'vitof0', 'vitof4')
ACCW = ('vmulabc', 'vmaddabc', 'vopmula')


def fpu(rig, r):
    op, va = r['op'], r['va']
    f = fields(va)
    if r.get('chain') == 'mula1':
        ma = fields(MULA)
        (fpr,) = rig.do([W('FPR', ma['fs'], r['acc']), W('FPR', ma['ft'], 0x3f800000), *STEP(MULA),
                         W('FPR', f['fs'], r['fs']), W('FPR', f['ft'], r['ft']), *STEP(va), READ('FPR')])
        return {'fd': fpr[f['fd']][0]}
    if r.get('chain') == 'msub0':
        ms = fields(MSUB)
        (fpr,) = rig.do([W('FPR', f['fs'], r['fs']), W('FPR', f['ft'], r['ft']), *STEP(va),
                         W('FPR', ms['fs'], 0), W('FPR', ms['ft'], 0), *STEP(MSUB), READ('FPR')])
        return {'fd': fpr[ms['fd']][0]}
    if op.startswith('c.'):
        fpr, fcr = rig.do([W('FCR', 31, 0x01000001), W('FPR', f['fs'], r['fs']), W('FPR', f['ft'], r['ft']),
                           *STEP(va), READ('FPR'), READ('FCR')])
        return {'c': (fcr[31][0] >> 23) & 1}
    cmds = [W('FPR', f['fs'], r['fs'])]
    if 'ft' in r:
        cmds.append(W('FPR', f['ft'], r['ft']))
    (fpr,) = rig.do(cmds + [*STEP(va), READ('FPR')])
    return {'fd': fpr[f['fd']][0]}


def vu(rig, r):
    op, va = r['op'], r['va']
    f = fields(va)
    dst = f['ft'] if op in UNARY else f['fd']
    cmds = []
    if r.get('vs') is not None and f['fs']:
        cmds.append(W('VU0F', f['fs'], r['vs']))
    if r.get('vt') is not None and f['ft'] and f['ft'] != f['fs']:
        cmds.append(W('VU0F', f['ft'], r['vt']))
    if r.get('acc_in') is not None:
        cmds.append(W('VU0F', 32, r['acc_in']))
    if r.get('q_in') is not None:
        cmds.append(W('VU0I', 22, r['q_in']))
    elif op in ('vdiv', 'vsqrt'):
        cmds.append(W('VU0I', 22, 0x12345678))
    if r.get('prior') is not None and dst and dst not in (f['fs'], f['ft']):
        cmds.append(W('VU0F', dst, r['prior']))
    want_q = 'q' in r
    cmds += [*STEP(va), READ('VU0F')] + ([READ('VU0I')] if want_q else [])
    reads = rig.do(cmds)
    vf = reads[0]
    out = {}
    if r.get('vd') is not None:
        out['vd'] = vf[dst]
    if op in ACCW:
        out['acc'] = vf[32]
    if want_q:
        out['q'] = reads[1][22][0]
    return out


def main():
    phases = ['fpu_arith', 'fpu_acc', 'fpu_misc', 'vu', 'vu_signatures']
    summary = {'source': 'PCSX2 v2.6.3 vectors (build/startup-reference/ee_float/vectors)',
               'remeasured_on': 'pcsx2-agent fork, slot 04 (harness.session())', 'phases': {}}
    t0 = time.time()
    with session() as s:
        rig = Rig(s)
        for ph in phases:
            recs = [json.loads(l) for l in open(VEC / f'{ph}.jsonl')]
            same = diff = 0
            per_op = {}
            examples = []
            with open(OUT / f'{ph}.jsonl', 'w') as fh:
                for r in recs:
                    got = fpu(rig, r) if not r['op'].startswith('v') else vu(rig, r)
                    keys = [k for k in got]
                    ok = all(got[k] == r.get(k) for k in keys)
                    o = per_op.setdefault(r['op'], [0, 0])
                    o[0 if ok else 1] += 1
                    if ok:
                        same += 1
                    else:
                        diff += 1
                        if len(examples) < 20:
                            examples.append({'record': r, 'fork': got})
                    fh.write(json.dumps(dict(r, fork=got, same=ok)) + '\n')
            summary['phases'][ph] = {'records': len(recs), 'same': same, 'different': diff,
                                     'per_op': per_op, 'examples': examples}
            print(ph, len(recs), 'same', same, 'diff', diff, '%.0fs' % (time.time() - t0), flush=True)
        rig.link.close()
    summary['steps'] = rig.steps
    (OUT / 'summary.json').write_text(json.dumps(summary, indent=1))


if __name__ == '__main__':
    main()
