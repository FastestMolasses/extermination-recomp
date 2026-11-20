#!/usr/bin/env python3
"""The GPU GS model against the CPU model, byte for byte (docs/GS_GPU_DESIGN.md section 18).

`make test-gs-gpu`. Replays every frame stream dumped on this machine
(EM_GS_STREAM_DIR; build/gpugs/streams/**/*.gsstream, disc-derived, never
committed) through build/gs_gpu_replay: each frame's 4 MiB of GS local memory
drawn by the Metal tile kernel must equal the CPU model's, and the CPU
model's replay must equal the memory the live game had. Skips (exit 0) when
no stream is on this machine. Headless.
"""
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def main():
    streams = sorted(str(p) for p in (ROOT / 'build/gpugs/streams').glob('**/*.gsstream'))
    if not streams:
        print('test-gs-gpu: SKIP (no dumped frame streams under build/gpugs/streams)')
        return 0
    cmd = [str(ROOT / 'build/gs_gpu_replay'), '--loops', '1', str(ROOT / 'build/gs_gpu/em_gs_gpu.metallib'), *streams]
    p = subprocess.run(cmd, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
    print('\n'.join(p.stdout.splitlines()[-3:]))
    return p.returncode


if __name__ == '__main__':
    sys.exit(main())
