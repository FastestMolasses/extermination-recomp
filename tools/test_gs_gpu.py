#!/usr/bin/env python3
"""The GPU GS model against the CPU model, byte for byte (docs/GS_GPU_DESIGN.md section 18).

`make test-gs-gpu`. Replays every frame stream dumped on this machine
(EM_GS_STREAM_DIR; build/gpugs/streams/**/*.gsstream, disc-derived, never
committed) through build/gs_gpu_replay: each frame's 4 MiB of GS local memory
drawn by the Metal tile kernel must equal the CPU model's, and the CPU
model's replay must equal the memory the live game had. Skips (exit 0) when
no stream is on this machine. Headless. `--mutants` also builds the kernel's seven
planted wrong rules (EM_GS_GPU_MUTANT) and requires the replay to report each.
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
    if p.returncode or '--mutants' not in sys.argv:
        return p.returncode
    # negative controls: each planted wrong rule must be reported on some frame
    out = ROOT / 'build/gs_gpu/mutants'
    out.mkdir(parents=True, exist_ok=True)
    missed = []
    for m in (1, 2, 3, 4, 5, 6, 7):
        air, lib = out / f'm{m}.air', out / f'm{m}.metallib'
        subprocess.run(['xcrun', 'metal', '-std=metal3.0', '-fno-fast-math', '-ffp-contract=off', '-O2',
                        f'-DEM_GS_GPU_MUTANT={m}', '-Isrc/gs/gpu', '-c', 'src/gs/gpu/em_gs_gpu_kern.metal', '-o',
                        str(air)], cwd=ROOT, check=True)
        subprocess.run(['xcrun', 'metallib', str(air), '-o', str(lib)], cwd=ROOT, check=True)
        q = subprocess.run([cmd[0], '--loops', '0', str(lib), *streams], cwd=ROOT, stdout=subprocess.PIPE,
                           stderr=subprocess.STDOUT, text=True)
        last = q.stdout.splitlines()[-1] if q.stdout else ''
        print(f'mutant {m}: {last}')
        if q.returncode == 0:
            missed.append(m)
    if missed:
        print(f'FAIL: mutants not caught: {missed}')
        return 1
    print('PASS: every mutant caught')
    return 0


if __name__ == '__main__':
    sys.exit(main())
