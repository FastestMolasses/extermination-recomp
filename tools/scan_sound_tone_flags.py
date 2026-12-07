#!/usr/bin/env python3
"""Scan every sound bank of the local extraction for tone-flag bits (R04).

00115850 sets a voice's NON bit (and sends command 0x33) when the tone's
flags byte (+0x0F) has bit 0x02; the port's SPU2 voice-output path refuses a
nonzero NON, and the SFX exporter refuses the tone (reason 5).  This reads
every SShd container under ../extermination-decomp/extract, walks every program of
every bank (music and SFX regions) and counts tones per flag bit, and counts
SShd magics found anywhere in the extraction that no container walk covers.
Disc data is read locally; the output names locations and counts only.
"""
import importlib.util, sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DECOMP = ROOT.parent / 'extermination-decomp'
spec = importlib.util.spec_from_file_location('audio_export', DECOMP / 'tools/audio_export.py')
A = importlib.util.module_from_spec(spec)
sys.modules['audio_export'] = A
spec.loader.exec_module(A)


def main():
    containers = A.find_containers(DECOMP / 'extract')
    bits, noise, tones_total, banks_total = Counter(), [], 0, 0
    magic_seen = 0
    for name, data in containers:
        c = A.parse_container(data)
        magic_seen += data.count(b'SShd')
        for row, bank in enumerate(c['banks']):
            banks_total += 1
            for p in A.parse_programs(data, bank['hd']):
                for ti, t in enumerate(p['tones']):
                    tones_total += 1
                    for b in range(8):
                        if t['flags'] >> b & 1:
                            bits[1 << b] += 1
                    if t['flags'] & 2:
                        noise.append((name, row, p['region'], p['index'], ti, t['flags']))
    print(f'containers {len(containers)} banks {banks_total} tones {tones_total}')
    print('tones per flag bit:', {hex(k): v for k, v in sorted(bits.items())})
    print('tones with flag 0x02:', len(noise))
    for n in noise[:40]:
        print('  ', n)
    # A bank header outside every container (a loose single bank): every
    # SShd magic of a file the container walk did not cover is parsed as a
    # bank header (hd = magic - 0xC).  RAM state dumps and text are skipped.
    covered_files = {n.split('/')[0] for n, _ in containers} | {n for n, _ in containers if '/' in n}
    loose = 0
    for f in sorted((DECOMP / 'extract').rglob('f*_id*.bin')):
        rel = f.relative_to(DECOMP / 'extract')
        if rel.parts[0] in covered_files or str(rel) in covered_files:
            continue
        data = f.read_bytes()
        pos = data.find(b'SShd')
        while pos >= 0:
            hd = pos - 0xC
            try:
                progs = A.parse_programs(data, hd)
            except Exception as e:  # not a bank header
                print(f'  {rel} @{hd:#x}: not a bank ({type(e).__name__})')
                progs = []
            for p in progs:
                for ti, t in enumerate(p['tones']):
                    tones_total += 1
                    loose += 1
                    if t['flags'] & 2:
                        noise.append((str(rel), -1, p['region'], p['index'], ti, t['flags']))
            pos = data.find(b'SShd', pos + 4)
    print(f'loose-bank tones scanned {loose}; tones with flag 0x02 in all: {len(noise)}')


main()
