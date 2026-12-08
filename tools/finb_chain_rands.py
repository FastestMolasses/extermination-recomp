#!/usr/bin/env python3
"""A guided chain's EM_START_AT_RANDS with one take's rows taken from a FIN-B constructed capture.

tools/finb_constructed_capture.py's captures (decomp build/fork_refs/finb/<name>/t.tbl) replay a
kept take from its start state with memory writes (the constructed part), so from the first write
the original draws its own rand() stream, not the take's. A guided chain that makes the same write
in the port (tools/finb_poke.patch's FINB_POKES, a private build) must take that take's rows from
the capture (FIN-B2's rule, finb_constructed_capture.py's docstring), or the port's rand-driven
actors follow the unconstructed take and the run parts from the capture at the first draw after the
write (lane FIN-SWEEP round 10: g66 latched with the take's words turned the player at row 4 and
died at row 1312; with the capture's words all 3259 rows equal the capture).

The chain's own words file (build/guided_chain/<name>/chain.rands, lines "f state") is copied with
the rows f >= FIRST + FROM replaced by the capture's word at counter COUNTER0 + (f - FIRST): the take's
row r is the capture's tick whose counter is the take's first counter + r (guided_chain stitches the
takes on their counters).

Usage (port root; the decomp's venv for the fork's table reader):
  ../extermination-decomp/.venv/bin/python tools/finb_chain_rands.py <chain.rands> <out> <capture> \\
      <first chain frame of the take> <the take's first counter> [--from ROW]
  e.g. c04_cure_latched in chain g16: ... build/guided_chain/g16/chain.rands g66lat.rands \\
      c04_cure_latched 30547 552492 --from 4
Output: the words file for --set EM_START_AT_RANDS=<out> (disc-derived run data: never committed).
"""
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'extermination-decomp/tools'))
__import__('pcsx2_session').fork_python()   # the fork's table reader (decomp settings)
from pcsx2dbg.tables import Table  # noqa: E402


def main(argv):
    frm = 4
    if '--from' in argv:
        i = argv.index('--from')
        frm = int(argv[i + 1])
        argv = argv[:i] + argv[i + 2:]
    if len(argv) != 5:
        sys.exit(__doc__)
    src, out, name, first, counter0 = Path(argv[0]), Path(argv[1]), argv[2], int(argv[3]), int(argv[4])
    t = Table(ROOT / 'extermination-decomp/build/fork_refs/finb' / name / 't.tbl').numpy()
    cap = {}
    for r in t:
        c = struct.unpack('<I', r['counter'].tobytes())[0]
        cap.setdefault(c, struct.unpack('<I', r['rand'].tobytes())[0])
    lines, replaced, same = [], 0, 0
    for line in src.read_text().splitlines():
        if not line.strip():
            continue
        f, word = line.split()
        f = int(f)
        if f >= first + frm and counter0 + f - first in cap:
            new = f'{cap[counter0 + f - first]:08x}'
            replaced += 1
            same += new == word
            word = new
        elif first <= f < first + frm and counter0 + f - first in cap and \
                f'{cap[counter0 + f - first]:08x}' != word:
            # before the write the capture is the take: its words must agree
            sys.exit(f'finb_chain_rands: row {f - first} differs before the write ({word} vs '
                     f'{cap[counter0 + f - first]:08x}): the take and the capture are not aligned')
        lines.append(f'{f} {word}\n')
    out.write_text(''.join(lines))
    print(f'finb_chain_rands: {replaced} rows from {name} ({same} equal to the take\'s) -> {out}')


if __name__ == '__main__':
    main(sys.argv[1:])
