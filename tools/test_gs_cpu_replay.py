#!/usr/bin/env python3
"""The frame streams dumped on this machine (EM_GS_STREAM_DIR, under
build/gpugs/streams) replayed through the CPU GS model three ways: the
generic path, the specialized loops a pixel at a time and the loops' four
pixel blocks. Each must leave the memory the live frame left
(build/gs_cpu_replay/gs_cpu_replay, tests/gs_cpu_replay.c; `make
test-gs-cpu-replay` builds it). The streams are disc-derived and never
committed: with none, the test is skipped.

Arguments: stream files or folders (default build/gpugs/streams)."""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BIN = ROOT / 'build/gs_cpu_replay/gs_cpu_replay'


def main():
    roots = [Path(a) for a in sys.argv[1:]] or [ROOT / 'build/gpugs/streams']
    files = []
    for r in roots:
        files += sorted(r.rglob('*.gsstream')) if r.is_dir() else [r] if r.exists() else []
    if not files:
        print('gs_cpu_replay: SKIP (no frame streams under build/gpugs/streams; EM_GS_STREAM_DIR dumps them)')
        return 0
    r = subprocess.run([str(BIN)] + [str(f) for f in files], cwd=ROOT, capture_output=True, text=True)
    out = (r.stdout + r.stderr).strip().splitlines()
    for line in out[-12:]:
        print(line)
    return r.returncode


if __name__ == '__main__':
    sys.exit(main())
