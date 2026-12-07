#!/usr/bin/env python3
"""The disc rule behind every sound-bank binding (docs/DISC_ONLY.md, "disc-sfx").

The area exporters used to read which banks an area registers from the sound
driver's tables in recorded RAM (D_00281D50 handle table, D_0027C6C0 handle
records). Across every recorded scope one rule holds, and it needs only the
disc:

  * group 1 = the global container's type-1 rows (extract/chunk00/f05_id05.bin,
    rows 0..2), in order;
  * group 2 and group 4 = the area container's type-2 and type-4 rows, in
    order (the streaming loader 001FB3E0 appends each container entry to the
    group named by the bank's type);
  * group 3 slot 0 is never registered (its header has no SShd magic, so
    00119EA0 refuses it), and a few scopes keep group-4 handles of the
    previous area whose headers lie in other data: those slots are refused.

The area container is upload section 0 of the sub's descriptor (the nested
one, or the flat top one) read from the disc image's INDEX.IDX sector and the
extracted block files. The run-time facts the rule cannot derive from the
disc (which slots were refused, with which handle and header, and the reason
wording) are the small table tools/sfx_disc_facts.json: numbers and strings
only. With captures present the exporters still read the driver tables and
`check` asserts that the rule and the table equal what the captures show.
"""
from __future__ import annotations

import json
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_area01_common as C  # noqa: E402
import export_sfx_registry as X  # noqa: E402

FACTS_PATH = Path(__file__).resolve().parent / 'sfx_disc_facts.json'
_FACTS = []


def facts():
    if not _FACTS:
        _FACTS.append(json.loads(FACTS_PATH.read_text()))
    return _FACTS[0]


def scope_facts(scope):
    try:
        return facts()['scopes'][f'{scope[0]}.{scope[1]}']
    except KeyError:
        raise SystemExit(f'sfx_disc_facts.json has no scope {scope}: record it from a capture run '
                         f'(the capture-checked run prints what to record) before it can run from the disc alone')


def refused_facts(scope):
    """{(group, slot): (handle, reason text)} the table records for `scope`."""
    out = {}
    for key, (handle, why) in scope_facts(scope)['refused'].items():
        g, i = map(int, key.split('.'))
        out[(g, i)] = (handle, why)
    return out


def missing_captures(err):
    """Is the SystemExit `err` an exporter's "no captures found" refusal?"""
    text = str(err)
    return 'capture' in text and ('no ' in text or 'missing' in text)


def captures_or_none(get):
    """`get()` (a captures() call) or None when the recordings are absent
    (or it returns only the disc-built DiscCapture): the exporters then take
    the disc rule."""
    try:
        caps = get()
    except SystemExit as err:
        if missing_captures(err):
            return None
        raise
    # a captures() that falls back to the disc-built load image
    # (tools/disc_capture.DiscCapture) has no recorded sound-driver state
    if caps and all(getattr(c, 'disc', False) for c in caps):
        return None
    return caps


def captures_present():
    """Does the decomp tree hold any recorded RAM capture (build/*/*/*/eeMemory.bin)?"""
    build = C.DECOMP / 'build'
    return build.is_dir() and next(build.glob('*/*/*/eeMemory.bin'), None) is not None


# ---------------------------------------------------------------------------
# The container, from the disc

def block(area, sub):
    """(chunk, [(path, block offset, span)], sections) of the descriptor that
    carries the area's upload sections: the nested block of `sub` when the
    top descriptor has nested blocks (+0x18), else the flat top descriptor."""
    sector = C.iso_descriptor(area + 4)
    if sector is None:
        raise SystemExit('the disc image is needed for the area descriptor')
    top = sector[:C.DESCRIPTOR_SIZE]
    if C.u32(top, 0) != area + 4:
        raise SystemExit(f'INDEX.IDX sector word {C.u32(top, 0)} is not the area descriptor {area + 4}')
    chunk = f'chunk{area + 4:02d}'
    if C.u32(top, 0x18) == 0:
        desc = top
    else:
        if C.u32(top, 0x18) <= sub:
            raise SystemExit(f'sub {sub} outside the nested count {C.u32(top, 0x18)}')
        desc = sector[C.NESTED_BASE + C.NESTED_SIZE * sub:C.NESTED_BASE + C.NESTED_SIZE * (sub + 1)]
        chunk += f'.n{sub}'
    first, count = C.u16(desc, 0x0C), C.u16(desc, 0x0E)
    sections = [(C.u32(desc, 0x20 + 8 * k), C.u32(desc, 0x24 + 8 * k)) for k in range(first + count)]
    files = C._extract_files(chunk, C._files(desc, 0x20 + 8 * (first + count), C.u32(desc, 0x1C)),
                             C.u32(desc, 8))
    return chunk, files, sections


def block_bytes(files, lo, hi):
    """Block bytes [lo, hi) assembled from the file list."""
    out = bytearray()
    for path, off, span in files:
        a, b = max(lo, off), min(hi, off + span)
        if a < b:
            if len(out) != a - lo:
                raise SystemExit(f'block bytes {lo:#x}..{hi:#x} have a gap before {path.name}')
            out += path.read_bytes()[a - off:b - off]
    if len(out) != hi - lo:
        raise SystemExit(f'block bytes {lo:#x}..{hi:#x} not covered by the file list')
    return bytes(out)


def container(area, sub):
    """(chunk, files, sections, data, parsed): upload section 0 of the
    area's descriptor (block offset 0), an SShd container that ends inside
    it; `data` is cut at the container's total size."""
    chunk, files, sections = block(area, sub)
    first = sections[0]
    if first[0] != 0:
        raise SystemExit(f'{chunk}: section 0 at {first[0]:#x}, not the block start')
    data = block_bytes(files, 0, first[1])
    parsed = X.A.parse_container(data)
    if parsed is None or parsed['total'] > first[1]:
        raise SystemExit(f'{chunk}: section 0 is not an SShd container')
    return chunk, files, sections, data[:parsed['total']], parsed


# ---------------------------------------------------------------------------
# The rule

def global_container():
    gdata = (C.DECOMP / X.GLOBAL_CONTAINER).read_bytes()
    return gdata, X.A.parse_container(gdata)


def rule_slots(containers, global_name=None):
    """{(group, slot): (container name, row)} the rule binds over
    `containers` = {name: (data, parsed)} (the global container and the
    area's): group 1 from the global container's type-1 rows, groups 2 and 4
    from the area container's type-2 and type-4 rows, in row order."""
    global_name = global_name or X.GLOBAL_CONTAINER
    out = {}
    for name, (_data, parsed) in containers.items():
        wanted = (1,) if name == global_name else (2, 4)
        per_type = {}
        for row, bank in enumerate(parsed['banks']):
            if bank['type'] in wanted:
                per_type.setdefault(bank['type'], []).append(row)
        for g, rows in per_type.items():
            for i, row in enumerate(rows):
                out[(g, i)] = (name, row)
    return out


def bindings_from_rule(scope, containers):
    """(bound, refused, report) in bindings_from_captures' shape, from the
    rule and the facts table: bound {(g, i): (key, handle, header, spu)} with
    no run-time numbers, refused {(g, i): handle}, report []."""
    bound = {slot: (key, None, None, None) for slot, key in rule_slots(containers).items()}
    refused = {slot: handle for slot, (handle, _why) in refused_facts(scope).items()}
    return bound, refused, []


def check(scope, containers, bound, refused, whys=None):
    """With captures: the rule and the table must equal what the captures
    bound and refused (`bound` {(g, i): (key, ...)}, `refused` {(g, i):
    handle}); `whys` {(g, i): text}, when given, equal the table's wording."""
    rule = rule_slots(containers)
    seen = {slot: v[0] for slot, v in bound.items()}
    if rule != seen:
        raise SystemExit(f'scope {scope}: the disc rule binds {sorted(rule.items())} but the captures '
                         f'bound {sorted(seen.items())}')
    table = refused_facts(scope)
    if {s: h for s, (h, _w) in table.items()} != refused:
        raise SystemExit(f'scope {scope}: sfx_disc_facts.json refuses {sorted(table)} (handles '
                         f'{ {s: h for s, (h, _w) in table.items()} }) but the captures refused {refused}')
    if whys is not None:
        for slot, text in whys.items():
            if table[slot][1] != text:
                raise SystemExit(f'scope {scope}: refusal text of slot {slot} differs from the facts table: '
                                 f'{text!r} vs {table[slot][1]!r}')


def check_why(scope, why):
    """The refusal wording an exporter builds equals the facts table's."""
    table = {slot: text for slot, (_h, text) in refused_facts(scope).items()}
    if table != why:
        raise SystemExit(f'scope {scope}: refusal text {why} differs from sfx_disc_facts.json {table}')


def refusal_texts(scope):
    """{(group, slot): text} the exporters give the registry for the refused
    slots of `scope` (the facts table's wording)."""
    return {slot: text for slot, (_h, text) in refused_facts(scope).items()}


def groups_of(bound, containers):
    """{group: [Bank]} the resolver takes, from bound {(g, slot): ((name,
    row), ...)} over `containers` {name: (data, parsed)}."""
    by_name = {name: X.containers_by_type(name, data) for name, (data, _parsed) in containers.items()}
    groups = {}
    for (g, i), (key, *_rest) in sorted(bound.items()):
        bank = next(b for b in by_name[key[0]][g] if b.row == key[1])
        lst = groups.setdefault(g, [])
        if len(lst) != i:
            raise SystemExit(f'group {g}: slot {i} bound without slot {len(lst)}')
        lst.append(bank)
    return groups


def scope_binding(scope, name=None):
    """The resolver's binding for `scope` from the disc alone: the global
    rows and the area container's, the rule's groups, the table's refusals
    and provenance string. `name` is the container's name in the registry
    (default: the table's)."""
    f = scope_facts(scope)
    name = name or f['container']
    _chunk, _files, _sections, data, parsed = container(*scope)
    containers = {X.GLOBAL_CONTAINER: global_container(), name: (data, parsed)}
    bound, _refused, _report = bindings_from_rule(scope, containers)
    return dict(groups=groups_of(bound, containers), refused=refusal_texts(scope), binding=f['binding'])
