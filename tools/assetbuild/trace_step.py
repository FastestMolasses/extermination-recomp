#!/usr/bin/env python3
"""trace_step.py - run one Python recipe step under a line tracer and say which code it really runs.

    python3 tools/assetbuild/trace_step.py STEP [--json out.json]

The recipe's scripts import a large closure (reference tests, oracles) for a few helpers; the
native port only needs the lines a step executes. This runs the step the way tools/setup_assets.py
does, from THIS checkout (port steps write into this checkout's assets/, so give the worktree its
own copy first: `cp -cR ../extermination-recomp/assets assets` clones it copy-on-write on APFS;
decomp steps get their ../extermination-recomp/ paths rewritten to this checkout), records every
executed line under tools/ of both repositories, and prints the executed line count per file.
Subprocesses a step starts are not traced (they are listed).
"""
from __future__ import annotations

import argparse
import json
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
DECOMP = ROOT.parent / 'extermination-decomp'
PY = DECOMP / '.venv' / 'bin' / 'python'

WRAPPER = r'''
import json, runpy, sys, threading, atexit
out, script = sys.argv[1], sys.argv[2]
sys.argv = sys.argv[2:]
hits = {}
roots = tuple(sys.argv.pop(0) for _ in range(0))
def tracer(frame, event, arg):
    f = frame.f_code.co_filename
    if '/tools/' not in f:
        return None
    s = hits.setdefault(f, set())
    def local(frame, event, arg):
        if event == 'line':
            s.add(frame.f_lineno)
        return local
    s.add(frame.f_lineno)
    return local
def dump():
    json.dump({k: sorted(v) for k, v in hits.items()}, open(out, 'w'))
atexit.register(dump)
import subprocess as _sp
_orig = _sp.Popen.__init__
def _popen(self, args, *a, **k):
    with open(out + '.subprocs', 'a') as f:
        f.write(repr(args) + '\n')
    return _orig(self, args, *a, **k)
_sp.Popen.__init__ = _popen
sys.settrace(tracer)
threading.settrace(tracer)
sys.path.insert(0, __import__('os').path.dirname(__import__('os').path.abspath(script)))
runpy.run_path(script, run_name='__main__')
'''


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument('step')
    ap.add_argument('--json', type=Path)
    a = ap.parse_args()
    steps = {s['name']: s for s in json.loads((ROOT / 'tools/asset_recipe.json').read_text())['steps']}
    s = steps[a.step]
    cwd = DECOMP if s.get('cwd') == 'decomp' else ROOT
    cmd = list(s['cmd'])
    script_i = next(i for i, c in enumerate(cmd) if c.endswith('.py'))
    args = [c.replace('../extermination-recomp/', str(ROOT) + '/') if s.get('cwd') == 'decomp' else c
            for c in cmd[script_i + 1:]]
    script = str(cwd / cmd[script_i])
    with tempfile.TemporaryDirectory() as tmp:
        wrapper = Path(tmp) / 'wrap.py'
        wrapper.write_text(WRAPPER)
        hits_path = Path(tmp) / 'hits.json'
        rc = subprocess.run([str(PY), str(wrapper), str(hits_path), script, *args], cwd=cwd).returncode
        hits = json.loads(hits_path.read_text()) if hits_path.exists() else {}
        subs = Path(str(hits_path) + '.subprocs')
        subprocs = subs.read_text() if subs.exists() else ''
    total = 0
    for f, lines in sorted(hits.items(), key=lambda kv: -len(kv[1])):
        print(f'{len(lines):6d}  {f}')
        total += len(lines)
    print(f'{total} lines executed in {len(hits)} files; rc {rc}')
    if subprocs:
        print('subprocesses:\n' + subprocs)
    if a.json:
        a.json.write_text(json.dumps(hits))
    return rc


if __name__ == '__main__':
    sys.exit(main())
