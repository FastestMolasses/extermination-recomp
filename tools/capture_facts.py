#!/usr/bin/env python3
"""Capture-derived report fields for asset trees made without captures.

The area asset reference tests (tools/test_area*_assets_reference.py) compare
what they derive from the recorded original captures (the re-transformed
hulls, the 0019C6F0 flag calls, the run-time words of the scripts and overlay
data, ...) with the lists an exporter wrote into the asset reports
(cells.json, tables.json, level.json). Those lists exist only in a tree made
with the developers' captures present. The trees players get (the native
builder, `make assets`, the app's first launch; the Python recipe with
EM_DISC_ONLY=1) are made from the disc alone, so their reports list none
(docs/NATIVE_ASSETS.md "JSON reports: what may differ"), and nothing in src/
reads those fields.

So a test reads each report through its own loader: a capture-built report is
used as written; a disc-built one must carry exactly the empty capture fields
a disc build writes, and the test fills them with the facts it derived itself
from the captures it loaded (the record a capture-built export would have
written). Every comparison, canary and control then runs unchanged.

Comparing derived facts with derived facts alone would be circular, so the
facts are pinned: tests/capture_facts.json holds, per test and capture, a
digest of each capture's derived facts (counts and a SHA-256 prefix; no
captured or disc bytes), and every run checks the captures it derives against
it, whichever kind of tree is installed. A legitimate change of a derivation
(or of a capture) is re-pinned with EM_CAPTURE_FACTS=update over every
capture (EM_TEST_FULL=1), like re-exporting a capture-built tree.
"""
from __future__ import annotations

import copy
import hashlib
import json
import os
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
PINS = ROOT / 'tests' / 'capture_facts.json'
UPDATE = os.environ.get('EM_CAPTURE_FACTS', '') == 'update'


def digest(facts) -> str:
    """Counts of each fact list plus a SHA-256 prefix of the canonical JSON."""
    text = json.dumps(facts, sort_keys=True, separators=(',', ':'))
    counts = '/'.join(str(len(v)) if isinstance(v, (list, tuple, dict)) else str(v)
                      for _k, v in sorted(facts.items())) if isinstance(facts, dict) else ''
    return f'{counts} {hashlib.sha256(text.encode()).hexdigest()[:16]}'.strip()


def _load() -> dict:
    try:
        return json.loads(PINS.read_text())
    except (OSError, ValueError):
        return {}


def check(suite: str, facts_by_capture: dict, update: bool = UPDATE) -> list[str]:
    """Problems for every capture whose derived facts differ from the pin (or
    have none). EM_CAPTURE_FACTS=update records them instead (returns []);
    a test's controls pass update=False."""
    pins = _load()
    have = pins.setdefault(suite, {})
    if update:
        for name, facts in facts_by_capture.items():
            have[name] = digest(facts)
        PINS.write_text(json.dumps(dict(sorted(pins.items())), indent=1, sort_keys=True) + '\n')
        return []
    out = []
    for name, facts in facts_by_capture.items():
        got = digest(facts)
        if have.get(name) != got:
            out.append(f'{name}: derived capture facts {got} != pinned {have.get(name)} '
                       f'(tests/capture_facts.json "{suite}"; keys {sorted(facts)})')
    return out


def disc_built(captures) -> bool:
    """A report's capture list as a disc-built export writes it: empty."""
    return isinstance(captures, (list, dict)) and not captures


def empty_problems(label: str, fields: dict) -> list[str]:
    """A disc-built report must carry its capture fields empty (a non-empty
    one would be a capture field written without a capture list)."""
    return [f'{label}: disc-built report carries {k} = {str(v)[:80]}' for k, v in fields.items()
            if v not in ([], {}, None, 0)]


# The two report shapes the area exporters share (export_area0N_level's
# cells report, export_area0N_tables' run-time word windows).

def cells_fields(rows, calls=None) -> dict:
    """cells.json's capture fields from verify_directory's (rows, calls);
    no calls: an area whose report has no flag_calls."""
    out = dict(moved_uids=sorted({u for r in rows for u in r['moved_hulls']}), captures=rows)
    if calls is not None:
        out['flag_calls'] = {k: [list(c) for c in v] for k, v in calls.items()}
    return out


def fill_cells(rec: dict, fields: dict, label: str = 'cells.json') -> list[str]:
    """Fill a disc-built cells.json (in place) with `fields`; a capture-built
    one is left as written. Returns the empty-field problems."""
    if not disc_built(rec['cells'].get('captures')):
        return []
    out = empty_problems(label, {k: rec['cells'].get(k) for k in ('moved_uids', 'flag_calls')})
    rec['cells'].update(copy.deepcopy(fields))
    return out


def window_words(caps, windows: dict, run_time_words, *extra):
    """({window name: {capture: [hex words]}}, problems): every capture's
    run-time words of each window (name -> (disc bytes, base)), recorded as
    the exporters do (a capture with none is left out)."""
    words, problems = {name: {} for name in windows}, []
    for cap in caps:
        for name, (disc, base) in windows.items():
            got, p = run_time_words(disc, base, cap.ram, *extra)
            problems += [f'{cap.name}: {name}: {x}' for x in p]
            if got:
                words[name][cap.name] = [hex(a) for a in got]
    return words, problems


def fill_tables(rec: dict, captures: list, words: dict, label: str = 'tables.json') -> list[str]:
    """Fill a disc-built tables.json (in place): the capture list and each
    window's run_time_words. A capture-built one is left as written."""
    if not disc_built(rec.get('captures')):
        return []
    out = []
    for name, w in words.items():
        out += empty_problems(f'{label} {name}', {'run_time_words': rec[name].get('run_time_words')})
        rec[name]['run_time_words'] = copy.deepcopy(w)
    rec['captures'] = list(captures)
    return out
