#!/usr/bin/env python3
"""Lane FIN-A3: the save-terminal finder (docs/FINISH_LINE.md C03; a test aid, never evidence).

For every save terminal 00159B90 (the placements of decomp build/s87/areaNN/overview.json) the port
runs EM_START_AT=<card> on a read-write copy of the card (EM_START_AT_CARD_RW) with
EM_START_AT_SAVE=<x>,<y>,<z>,<rot>[,<charge>] (src/game/em_frontend.c save_tick): the walk to the
terminal's use place, CROSS, the prompts' closed-loop answers, the card screen's slot 0 and Yes,
control again; then EM_START_AT_MENU=quit (the options' Quit), the title, LOAD GAME of slot 0 and
120 ticks of play (`reload: PASS`). The tool checks, besides PASS:
  - the slot the save wrote (EX_DATA.00 of the copy) differs from the card's only in the load pose
    D_00810710..72F, the play clock D_00810750..753, the charge D_00810CB2 (4 half-units less), the
    check byte D_00810D3F and (reported, play before the save) the vitals D_00810850..85F, and its
    bytes sum to zero;
  - the loaded game is placed at the pose the save stored (the "placed at" line after the reload
    equals the "save: done" line's pose);
  - the other files of the card are unchanged.

Usage (port root, native arm64 macOS):
  python3 tools/fina3_save_finder.py [<terminal> ...]     # default: all; --list for the table
Scratch: build/fina3/finder/<terminal>/ (the card copy and the run's output).
"""
import os, re, shutil, struct, subprocess, sys, time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
BIN = ROOT / 'build/extermination'
OUT = ROOT / 'build/fina3/finder'
DIR = 'BASCUS-97112-DS00-00'
# name: (card, x, y, z, rot, charge or None). The terminals' places are the overview placements; the
# card is the nearest start save in the terminal's area and sub-area with charge, or (charge set, a
# test aid) the nearest one when every card of the area has none.
TERMINALS = {
    'a00s2_22': ('k01_01', -219.9, -49.0, -1476.4, 3.14159, None),
    'a01s0_20': ('a01_05', 167.0, 7.0, -626.7, 0.0, None),
    'a02s1_03': ('g51', 116.2, 8.0, -184.0, -1.5708, None),
    'a06s0_43': ('a06_02', -333.2, 68.0, -627.3, -2.46441, 8),
    'a07s0_19': ('a07_00', 465.0, 227.0, 668.5, -1.5708, None),
    'a08s0_33': ('a08_00', 466.0, 227.0, 668.5, -1.5708, None),
    'a13s0_21': ('g72', 1090.9, 160.1, 857.8, -0.71209, None),
    'a13s0_22': ('a13_01', 707.6, 171.0, 1202.4, -2.18166, 8),
    'a15s0_15': ('a15_00', 915.5, 247.0, 871.3, -2.18166, None),
    'a16s1_05': ('g67', 169.0, 130.5, 217.3, -3.14159, None),
    'a18s0_20': ('g44', 472.9, 100.0, 172.1, -0.72082, None),
    'a21s0_37': ('g79', 160.4, 43.0, 233.0, -3.14159, None),
}
POSE = re.compile(r'\(([-\d.]+),([-\d.]+),([-\d.]+)\)')


def run(name):
    card, x, y, z, rot, charge = TERMINALS[name]
    d = OUT / name
    d.mkdir(parents=True, exist_ok=True)
    cd = d / 'card'
    if cd.exists():
        shutil.rmtree(cd)
    shutil.copytree(ROOT / 'build/start_saves' / card, cd)
    arg = f'{x},{y},{z},{rot}' + (f',{charge}' if charge is not None else '')
    env = dict(os.environ, EM_START_AT=card, EM_START_AT_RELOAD='999999', EM_START_AT_MENU='quit',
               EM_START_AT_CARD_RW=str(cd), EM_START_AT_SAVE=arg, EM_HEADLESS='1', EM_NO_RENDER='1', EM_MUTE='1')
    t0 = time.time()
    p = subprocess.run([str(BIN)], env=env, capture_output=True, text=True, timeout=900)
    text = p.stdout + p.stderr
    (d / 'out.txt').write_text(text)
    problems = []
    if p.returncode != 0 or 'reload: PASS' not in text:
        problems.append(f'exit {p.returncode}: ' + ' | '.join(l for l in text.splitlines() if 'FAIL' in l or 'fault' in l)[:300])
    done = [l for l in text.splitlines() if l.startswith('save: done')]
    placed = [l for l in text.splitlines() if 'placed at engine frame' in l]
    if done and len(placed) >= 2:
        saved = POSE.findall(done[0].split('the pose saved')[1])[0]
        loaded = POSE.findall(placed[-1].split(' at ', 2)[2])[0]
        if [round(float(v), 3) for v in saved] != [round(float(v), 3) for v in loaded]:
            problems.append(f'placed at {loaded}, the save stored {saved}')
    elif not problems:
        problems.append('no save / no second placement')
    src = ROOT / 'build/start_saves' / card / 'slot1' / DIR
    for f in sorted(src.iterdir()):
        a, b = f.read_bytes(), (cd / 'slot1' / DIR / f.name).read_bytes()
        if f.name != 'EX_DATA.00':
            if a != b:
                problems.append(f'{f.name} changed')
            continue
        diff = {0x810700 + i for i in range(len(a)) if a[i] != b[i]}
        allowed = set(range(0x810710, 0x810730)) | set(range(0x810750, 0x810754)) | {0x810CB2, 0x810CB3, 0x810D3F}
        vitals = set(range(0x810850, 0x810860))     # health / infection: play before the save (a hit, a fall)
        if diff & vitals:
            ha, hb = struct.unpack_from('<f', a, 0x158)[0], struct.unpack_from('<f', b, 0x158)[0]
            print(f'    (play changed the vitals before the save: health {ha:.1f} -> {hb:.1f})')
        diff -= vitals
        if diff - allowed:
            problems.append('slot bytes outside the pose/clock/charge/check: ' + ' '.join(hex(v) for v in sorted(diff - allowed)))
        if sum(b) & 0xFF:
            problems.append('the slot does not sum to zero')
        ca, cb = struct.unpack_from('<h', a, 0x5B2)[0], struct.unpack_from('<h', b, 0x5B2)[0]
        start = charge if charge is not None else ca
        if cb != start - 4:
            problems.append(f'charge {start} -> {cb} (a save costs 4)')
    uses = [l for l in text.splitlines() if l.startswith('save: test aid')]
    status = 'PASS' if not problems else 'FAIL'
    print(f'{name}: {status} ({card}, {time.time() - t0:.1f} s){" [" + "; ".join(u[15:80] for u in uses) + "]" if uses else ""}')
    for pr in problems:
        print('   ', pr)
    return not problems


if __name__ == '__main__':
    args = sys.argv[1:]
    if args == ['--list']:
        for k, v in TERMINALS.items():
            print(k, v)
        sys.exit(0)
    names = args or list(TERMINALS)
    ok = [run(n) for n in names]
    print(f'{sum(ok)}/{len(ok)} terminals PASS')
    sys.exit(0 if all(ok) else 1)
