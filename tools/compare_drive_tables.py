#!/usr/bin/env python3
"""Compare two drive-replay table trees take by take (tools/record_drive_replay_guided.py).

One line per take: identical, or differs with the first difference; then a total.
Compared: <take>.reads, <take>.loader, <take>.bank (their data lines; the "# ..."
header is the take's name and a description), and drv.tbl's rows (the pxtbl
payload after its header: every row's header (seq, vsync, tick, flags, EE cycle)
and its words). A take that the old tree has no file for is compared on what both
hold; a table only one side holds is named. The raw probe logs (loader_calls.bin,
bank_calls.bin) are compared byte for byte as information (their records carry the
emulator's own sequence numbers and cycles), not part of the verdict.

  python3 tools/compare_drive_tables.py ../extermination-decomp/build/drive_replay_guided \\
      ../extermination-decomp/build/drive_replay_guided_agent [takes...]

Reads disc-derived timing data under the decomp's ignored build/; prints only
counters, file names and verdicts.
"""
import argparse
import json
import struct
import sys
from pathlib import Path

TEXT = ('reads', 'loader', 'bank')


def data_lines(path):
    return [ln for ln in path.read_text().splitlines() if not ln.startswith('#')]


def text_diff(old, new):
    a, b = data_lines(old), data_lines(new)
    if a == b:
        return None
    i = next((k for k, (x, y) in enumerate(zip(a, b)) if x != y), min(len(a), len(b)))
    return f'line {i + 1}: old {a[i] if i < len(a) else "<end>"!r} new {b[i] if i < len(b) else "<end>"!r} ' \
        f'({len(a)} vs {len(b)} lines)'


def tbl_diff(old, new):
    ma, mb = (json.loads(Path(f'{p}.json').read_text()) for p in (old, new))
    if ma['row_size'] != mb['row_size'] or ma['spans'] != mb['spans']:
        return 'different columns'
    a, b = old.read_bytes()[ma['header_size']:], new.read_bytes()[mb['header_size']:]
    if a == b:
        return None
    rs = ma['row_size']
    na, nb = len(a) // rs, len(b) // rs
    for i in range(min(na, nb)):
        x, y = a[i * rs:(i + 1) * rs], b[i * rs:(i + 1) * rs]
        if x == y:
            continue
        hx, hy = struct.unpack_from('<IIIIQ', x), struct.unpack_from('<IIIIQ', y)
        fields = [h['name'] for k, h in enumerate(ma['row_header']) if hx[k] != hy[k]]
        fields += [s['name'] for s in ma['spans'] if x[s['offset']:s['offset'] + s['len']] != y[s['offset']:s['offset'] + s['len']]]
        cnt = struct.unpack_from('<I', x, ma['spans'][0]['offset'])[0]
        return f'drv.tbl row {i} (counter {cnt}, vsync {hx[1]}): {", ".join(fields)} ' \
            f'(EE cycle {hx[4]} vs {hy[4]})'
    return f'drv.tbl rows {na} vs {nb}'


def compare(old, new, take):
    o, n = old / take, new / take
    diffs, only, info = [], [], []
    for kind in TEXT:
        fo, fn = o / f'{take}.{kind}', n / f'{take}.{kind}'
        if fo.exists() and fn.exists():
            d = text_diff(fo, fn)
            if d:
                diffs.append(f'{kind} {d}')
        elif fo.exists() or fn.exists():
            only.append(f'{kind} only {"old" if fo.exists() else "new"}')
        if (n / f'{take}.{kind}.diverged').exists():
            diffs.append(f'{kind}: the new replay diverged')
    if (o / 'drv.tbl').exists() and (n / 'drv.tbl').exists():
        d = tbl_diff(o / 'drv.tbl', n / 'drv.tbl')
        if d:
            diffs.append(d)
    for f in ('loader_calls.bin', 'bank_calls.bin'):
        if (o / f).exists() and (n / f).exists() and (o / f).read_bytes() != (n / f).read_bytes():
            info.append(f'{f} bytes differ')
    return diffs, only, info


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('old', type=Path)
    ap.add_argument('new', type=Path)
    ap.add_argument('takes', nargs='*')
    a = ap.parse_args()
    takes = a.takes or sorted(p.name for p in a.new.iterdir() if p.is_dir())
    same = 0
    for take in takes:
        if not (a.new / take).is_dir():
            print(f'{take}: not in the new tree')
            continue
        diffs, only, info = compare(a.old, a.new, take)
        extra = ''.join(f'; {x}' for x in only + info)
        if diffs:
            print(f'{take}: differs: {diffs[0]}{"" if len(diffs) == 1 else f" (+{len(diffs) - 1} more)"}{extra}')
        else:
            same += 1
            print(f'{take}: identical{extra}')
    print(f'total: {same}/{len(takes)} identical')
    return 0 if same == len(takes) else 1


if __name__ == '__main__':
    sys.exit(main())
