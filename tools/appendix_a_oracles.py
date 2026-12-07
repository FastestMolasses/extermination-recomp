#!/usr/bin/env python3
"""Which original-instruction reference tests execute the FINISH_LINE.md
section 8 (Appendix A) functions: ported, and never executed by a recording.

For every Appendix A row this finds the reference tests that name its
address (0x-prefixed, the runtime or the link address of an overlay row),
runs each of them (its make target when the Makefile has one, else the
script) with the instruction-fetch tracer tools/oracle_fetch_trace on
PYTHONPATH, and reports per row the passing tests whose interpreters fetched
the row's entry instruction. That is evidence the ORIGINAL instructions ran
in a test that passed; whether the test compares the port's translation of
that row (a lane entry) or only runs it as original code on both sides (a
callee) is read from the test, and section 8 records that reading. An
overlay row counts only for a test that names its address (another
overlay's code sits at the same addresses).

Native arm64 macOS, port root; starts no emulator. Quick mode by default
(EM_TEST_FULL=1 is passed through). Outputs in build/appendix_a/ (ignored):
one <test>.fetch and <test>.log per test, report.json.
  python3 tools/appendix_a_oracles.py [--only test_a,test_b] [--jobs N]
test_area01_render_reference's fault cases fail under the tracer: its row
evidence is read from its fetch file, its pass from an untraced run.
"""
import argparse
import collections
import json
import os
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build' / 'appendix_a'
TRACER = ROOT / 'tools' / 'oracle_fetch_trace'


def appendix_rows():
    text = (ROOT / 'docs' / 'FINISH_LINE.md').read_text()
    section = text.split('## 8. Appendix A')[1].split('\n## 9.')[0]
    rows = []
    for line in section.splitlines():
        m = re.match(r'- \*\*(.+?)\*\* \(\d+, [\d,]+ bytes\): (.*)', line)
        if not m:
            continue
        for a in m.group(2).split(','):
            a = a.strip()
            rows.append({'group': m.group(1), 'address': a.rstrip('*'), 'star': a.endswith('*')})
    return rows


def keys(row):
    v = int(row['address'], 16)
    return [v] + ([v - 0x40] if v >= 0x800000 else [])


def make_targets():
    mk = (ROOT / 'Makefile').read_text()
    found = {}
    for m in re.finditer(r'^([\w.-]+):[^\n=]*\n((?:\t[^\n]*\n)+)', mk, re.M):
        for t in re.findall(r'tools/(test_\w+\.py)', m.group(2)):
            found.setdefault(t, m.group(1))
    return found


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--only', default='')
    a = ap.parse_args()
    rows = appendix_rows()
    tests = {p.name: p.read_text(errors='ignore') for p in sorted((ROOT / 'tools').glob('test_*.py'))}
    for row in rows:
        pats = [re.compile(r'0x0*%x\b' % k, re.I) for k in keys(row)]
        row['named_in'] = sorted(t for t, s in tests.items() if any(p.search(s) for p in pats))
    run = sorted({t for r in rows for t in r['named_in']})
    if a.only:
        run = [t for t in run if t[:-3] in a.only.split(',')]
    OUT.mkdir(parents=True, exist_ok=True)
    targets = OUT / 'targets.txt'
    targets.write_text('\n'.join('%X' % k for r in rows for k in keys(r)) + '\n')
    mk = make_targets()
    status = {}
    for t in run:
        stem = t[:-3]
        fetch = OUT / (stem + '.fetch')
        if fetch.exists():
            fetch.unlink()
        env = dict(os.environ, PYTHONPATH=str(TRACER), EM_FETCH_TRACE=str(fetch), EM_FETCH_TARGETS=str(targets))
        cmd = ['make', '-s', mk[t]] if t in mk else [sys.executable, 'tools/' + t]
        t0 = time.time()
        with open(OUT / (stem + '.log'), 'w') as log:
            rc = subprocess.run(cmd, cwd=ROOT, env=env, stdout=log, stderr=subprocess.STDOUT).returncode
        status[stem] = rc
        print('%-60s rc=%d %4.0fs' % (stem, rc, time.time() - t0), flush=True)
    fetched = collections.defaultdict(set)
    for f in OUT.glob('*.fetch'):
        for line in f.read_text().splitlines():
            fetched[int(line.split()[0], 16)].add(f.stem)
    report = []
    for r in rows:
        by = set().union(*(fetched.get(k, set()) for k in keys(r)))
        if int(r['address'], 16) >= 0x800000:
            by &= {t[:-3] for t in r['named_in']}
        r['executed_by_passing'] = sorted(t for t in by if status.get(t, 0) == 0)
        report.append(r)
    (OUT / 'report.json').write_text(json.dumps({'status': status, 'rows': report}, indent=1))
    groups = collections.OrderedDict()
    for r in report:
        groups.setdefault(r['group'], []).append(r)
    total = 0
    for g, rs in groups.items():
        ok = [r for r in rs if r['executed_by_passing']]
        total += len(ok)
        rest = ' '.join(r['address'] + ('*' if r['star'] else '') for r in rs if not r['executed_by_passing'])
        print('%-28s %3d/%-3d executed by a passing oracle%s' % (g, len(ok), len(rs), ('; not: ' + rest) if rest else ''))
    print('%d of %d rows; %d tests run, %d failed' % (total, len(report), len(status),
                                                      sum(1 for v in status.values() if v)))
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
