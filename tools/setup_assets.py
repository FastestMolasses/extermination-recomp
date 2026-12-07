#!/usr/bin/env python3
"""setup_assets.py - make every file the port needs from your own disc image, in one command.

    python3 tools/setup_assets.py --disc /path/to/Extermination.iso

Reads only the disc image you give it (the USA release, SCUS-97112) and writes only into
this checkout's ignored `assets/` and the sibling decomp's ignored files (`config/SCUS_971.12`,
`extract/`, `.venv/`, a link named `Extermination-rebuilt.iso`). Nothing here needs an
emulator or a recording of the game (docs/DISC_ONLY.md).

What it does, in order:
  1. checks the image: an ISO9660 PS2 disc whose boot ELF is the pinned SCUS_971.12;
  2. sets up the decomp beside this checkout: the boot ELF, a link to the image under the
     name the exporters expect, the disc's archives unpacked into `extract/` (the decomp's
     tools/extract_data.py) and `extract/OVERLAY/`, and a Python environment (`.venv`) with
     numpy, pygltflib and splat;
  3. runs every export step of tools/asset_recipe.json in its order (some run in the decomp,
     most here), each one logged in build/setup_assets/;
  4. checks that every file in tools/asset_required.txt (the files a whole playthrough opens)
     exists, and stamps the asset freshness record (tools/asset_freshness.py).

Options:
  --list             print the steps and exit
  --from NAME        start at step NAME (after a failure; the earlier steps' files are kept)
  --only NAME        run one step
  --skip-setup       do not touch the decomp (step 2)
  --keep-going       run every step even after a failure, and list the failures at the end
  --elf FILE         use this boot ELF instead of the disc's (a disc image whose SCUS_971.12 was
                     rebuilt, e.g. by the decomp's repack tools); it must be the pinned original

Runs on macOS (tested, arm64). Pure Python 3.10+, no mounting; the paths are pathlib, so
Linux and Windows should work but are untested.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DECOMP = ROOT.parent / 'extermination-decomp'
RECIPE = ROOT / 'tools' / 'asset_recipe.json'
REQUIRED = ROOT / 'tools' / 'asset_required.txt'
LOGS = ROOT / 'build' / 'setup_assets'
ELF_SHA1 = '2cca045edce7db2af2c865bd80b46f79661608f0'
SECTOR = 2048
PACKAGES = ['numpy', 'pygltflib', 'splat64[mips]==0.40.1']


# ---------------------------------------------------------------------------
# The disc image (ISO9660, read-only, no mounting)

class Iso:
    def __init__(self, path: Path):
        self.path = path
        with path.open('rb') as f:
            f.seek(16 * SECTOR)
            pvd = f.read(SECTOR)
        if pvd[:7] != b'\x01CD001\x01':
            raise SystemExit(f'{path}: not an ISO9660 disc image (no primary volume descriptor). '
                             'Give the .iso of your Extermination disc.')
        self.root = self._record(pvd[156:156 + 34])

    @staticmethod
    def _record(item: bytes):
        extent, length = struct.unpack_from('<I', item, 2)[0], struct.unpack_from('<I', item, 10)[0]
        name = item[33:33 + item[32]].decode('ascii', 'replace').split(';')[0]
        return dict(name=name, extent=extent, length=length, dir=bool(item[25] & 2))

    def _read(self, sector: int, size: int) -> bytes:
        with self.path.open('rb') as f:
            f.seek(sector * SECTOR)
            data = f.read(size)
        if len(data) != size:
            raise SystemExit(f'{self.path}: truncated (a file runs past the end of the image)')
        return data

    def listdir(self, entry) -> list:
        data, out, pos = self._read(entry['extent'], entry['length']), [], 0
        while pos < len(data):
            size = data[pos]
            if not size:
                pos = (pos // SECTOR + 1) * SECTOR
                continue
            item = data[pos:pos + size]
            if item[32] == 1 and item[33] in (0, 1):      # '.' and '..'
                pos += size
                continue
            out.append(self._record(item))
            pos += size
        return out

    def entry(self, path: str):
        node = self.root
        for part in path.strip('/').split('/'):
            hits = [e for e in self.listdir(node) if e['name'].upper() == part.upper()]
            if not hits:
                raise SystemExit(f'{self.path}: /{path} is not on this disc; is it Extermination (SCUS-97112)?')
            node = hits[0]
        return node

    def read(self, path: str) -> bytes:
        e = self.entry(path)
        return self._read(e['extent'], e['length'])

    def copy(self, path: str, dest: Path):
        e = self.entry(path)
        dest.parent.mkdir(parents=True, exist_ok=True)
        with self.path.open('rb') as src, dest.open('wb') as out:
            src.seek(e['extent'] * SECTOR)
            left = e['length']
            while left:
                block = src.read(min(left, 1 << 22))
                if not block:
                    raise SystemExit(f'{self.path}: truncated at /{path}')
                out.write(block)
                left -= len(block)


# ---------------------------------------------------------------------------
# Step 2: the decomp beside this checkout

def say(msg: str):
    print(msg, flush=True)


def venv_python() -> Path:
    bindir = 'Scripts' if os.name == 'nt' else 'bin'
    exe = 'python.exe' if os.name == 'nt' else 'python'
    return DECOMP / '.venv' / bindir / exe


def setup_decomp(iso: Iso, elf_bytes: bytes):
    if not (DECOMP / 'tools' / 'extract_data.py').is_file():
        raise SystemExit(f'{DECOMP}: the decomp checkout is missing. Clone it beside this one:\n'
                         '  git clone https://github.com/FastestMolasses/extermination-decomp.git')
    elf = DECOMP / 'config' / 'SCUS_971.12'
    if not elf.is_file() or hashlib.sha1(elf.read_bytes()).hexdigest() != ELF_SHA1:
        say('decomp: writing config/SCUS_971.12')
        elf.write_bytes(elf_bytes)
    link = DECOMP / 'Extermination-rebuilt.iso'
    if not link.exists():
        say(f'decomp: linking {link.name} -> {iso.path}')
        try:
            link.symlink_to(iso.path)
        except OSError:
            try:
                os.link(iso.path, link)
            except OSError:
                raise SystemExit(f'could not link {link} to {iso.path}; copy the image there by hand and rerun')
    extract = DECOMP / 'extract'
    if not (extract / 'manifest.txt').is_file():
        say('decomp: unpacking the disc archives into extract/ (about 1 minute)')
        with tempfile.TemporaryDirectory(dir=DECOMP) as tmp:
            index, data = Path(tmp) / 'INDEX.IDX', Path(tmp) / 'DATA.DAT'
            iso.copy('DATA/INDEX.IDX', index)
            iso.copy('DATA/DATA.DAT', data)
            run([sys.executable, 'tools/extract_data.py', 'extract', '--index', str(index), '--data', str(data),
                 '--out', 'extract'], DECOMP, LOGS / 'extract.log')
    overlay = extract / 'OVERLAY'
    entries = [e for e in iso.listdir(iso.entry('OVERLAY')) if not e['dir']]
    if not overlay.is_dir() or len(list(overlay.iterdir())) < len(entries):
        say(f'decomp: copying {len(entries)} overlays into extract/OVERLAY/')
        for e in entries:
            iso.copy(f'OVERLAY/{e["name"]}', overlay / e['name'])
    if not venv_python().is_file():
        say('decomp: making the Python environment .venv (numpy, pygltflib, splat; needs the internet once)')
        run([sys.executable, '-m', 'venv', '.venv'], DECOMP, LOGS / 'venv.log')
        run([str(venv_python()), '-m', 'pip', 'install', '-q', *PACKAGES], DECOMP, LOGS / 'venv.log')


# ---------------------------------------------------------------------------
# Step 3: the recipe

def run(cmd, cwd: Path, log: Path) -> None:
    log.parent.mkdir(parents=True, exist_ok=True)
    with log.open('a') as out:
        out.write(f'$ {" ".join(map(str, cmd))}  (in {cwd})\n')
        out.flush()
        rc = subprocess.run(cmd, cwd=cwd, stdout=out, stderr=subprocess.STDOUT).returncode
    if rc:
        tail = log.read_text(errors='replace').splitlines()[-15:]
        raise StepFailed('\n'.join(tail))


class StepFailed(Exception):
    pass


def step_command(step: dict) -> tuple[list, Path]:
    cwd = DECOMP if step.get('cwd') == 'decomp' else ROOT
    py = str(venv_python())
    cmd = [py if c in ('python3', '.venv/bin/python', '../extermination-decomp/.venv/bin/python') else c
           for c in step['cmd']]
    return cmd, cwd


def load_recipe() -> list:
    if not RECIPE.is_file():
        raise SystemExit(f'{RECIPE} is missing')
    return json.loads(RECIPE.read_text())['steps']


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--disc', type=Path, help='your Extermination (USA, SCUS-97112) disc image (.iso)')
    ap.add_argument('--list', action='store_true')
    ap.add_argument('--from', dest='start')
    ap.add_argument('--only')
    ap.add_argument('--skip-setup', action='store_true')
    ap.add_argument('--keep-going', action='store_true')
    ap.add_argument('--elf', type=Path, help=argparse.SUPPRESS)
    a = ap.parse_args(argv)
    steps = load_recipe()
    if a.list:
        for i, s in enumerate(steps, 1):
            print(f'{i:3d} {s["name"]:40} ({s.get("cwd", "port")})')
        return 0
    if sys.version_info < (3, 10):
        raise SystemExit('Python 3.10 or newer is needed')
    if not a.skip_setup:
        if not a.disc:
            raise SystemExit('give your disc image: python3 tools/setup_assets.py --disc /path/to/Extermination.iso')
        iso = Iso(a.disc.expanduser().resolve())
        elf = a.elf.expanduser().read_bytes() if a.elf else iso.read('SCUS_971.12')
        if hashlib.sha1(elf).hexdigest() != ELF_SHA1:
            raise SystemExit('This disc\'s SCUS_971.12 is not the one this port is built for: it needs the USA '
                             'release of Extermination (SCUS-97112), unmodified.')
        LOGS.mkdir(parents=True, exist_ok=True)
        setup_decomp(iso, elf)
    names = [s['name'] for s in steps]
    for want in (a.start, a.only):
        if want and want not in names:
            raise SystemExit(f'no step named {want}; --list shows them')
    if a.only:
        steps = [s for s in steps if s['name'] == a.only]
    elif a.start:
        steps = steps[names.index(a.start):]
    (ROOT / 'assets').mkdir(exist_ok=True)
    t0 = time.time()
    failed = []
    for i, s in enumerate(steps, 1):
        cmd, cwd = step_command(s)
        say(f'[{i}/{len(steps)}] {s["name"]}')
        log = LOGS / f'{s["name"]}.log'
        if log.exists():
            log.unlink()
        try:
            run(cmd, cwd, log)
        except StepFailed as e:
            say(f'\nStep {s["name"]} failed. The end of its log ({log}):\n{e}\n')
            if not a.keep_going:
                say(f'After fixing the cause, continue with: python3 tools/setup_assets.py --skip-setup --from {s["name"]}')
                return 1
            failed.append(s['name'])
    if failed:
        say(f'\n{len(failed)} steps failed: {" ".join(failed)}')
    missing = []
    if REQUIRED.is_file():
        for line in REQUIRED.read_text().splitlines():
            rel = line.strip()
            if rel and not rel.startswith('#') and not (ROOT / rel).exists():
                missing.append(rel)
    if missing:
        say(f'\n{len(missing)} files the game opens were not made, e.g. {missing[0]}')
        (LOGS / 'missing.txt').write_text('\n'.join(missing) + '\n')
        return 1
    if failed:
        return 1
    if not a.only:
        subprocess.run([sys.executable, 'tools/asset_freshness.py', 'stamp'], cwd=ROOT,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    say(f'\nDone in {int(time.time() - t0) // 60} min. Build and play: make run')
    return 0


if __name__ == '__main__':
    sys.exit(main())
