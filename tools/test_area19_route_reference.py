#!/usr/bin/env python3
"""AREA19 route gaps: original code identity, ordered memory and worker replay.

Standalone and UNWIRED. Uses the existing level-14 comparator unchanged.
AREA14's 0x823FC0 is 0x827DD0's code but its two overlay callees (0x825530,
0x825A10) and the missed-probe effect: em_area19_route_00823FC0 runs every
0x827DD0 case again on AREA14's overlay header and text loaded over the same
images, plus the miss kinds AREA14 tests and every 0x823FC0 node of the k01
captures (AREA14 resident, levels-recordings-20261102-1).
AREA20's 0x824440 (lane PORT-A20) is AREA14's code but its callees
(0x8259B0, 0x825E90) and the missed-probe effect (kind 8: 0x80000067):
em_area19_route_00824440 runs the same designed cases on AREA20's overlay
header and text, plus the miss kinds AREA20 tests.
EM_TEST_FULL=1 sweeps every failure site; the default still covers every
reachable word. EM_AREA19_ROUTE_ONLY is diagnostic, never certification.
"""
import ctypes as C
import os
import re
import struct
import test_area01_overlay_reference as A1
from pathlib import Path
import test_level14_port_reference as O
import reference_root as refs
ROOT = Path(__file__).resolve().parents[1]
U, I, F, S = O.U, O.I, O.F, O.S
FUNCS = {
    0x824690: ('em_area19_route_00824690', 0x3F4, [U,S], None),
    0x827DD0: ('em_area19_route_00827DD0', 0x15A0, [U], None),
    0x823FC0: ('em_area19_route_00823FC0', 0x1568, [U], None),
    0x824440: ('em_area19_route_00824440', 0x1568, [U], None),
}
OVERLAY_OF = {entry:(0x0B if entry==0x823FC0 else 0x11 if entry==0x824440 else 16) for entry in FUNCS}
OVERLAY_FILES = {16:ROOT.parent/'extermination-decomp/extract/OVERLAY/AREA19.BIN',
                 0x0B:ROOT.parent/'extermination-decomp/extract/OVERLAY/AREA14.BIN',
                 0x11:ROOT.parent/'extermination-decomp/extract/OVERLAY/AREA20.BIN'}
HOOKS = [
    ('w_001026A0',0x001026A0,[('u', 4), ('u', 5), ('u', 6)],None),
    ('w_00102760',0x00102760,[('u', 4), ('u', 5)],None),
    ('w_001028D0',0x001028D0,[('u', 4), ('u', 5), ('u', 6)],None),
    ('w_00102918',0x00102918,[('u', 4), ('u', 5), ('u', 6)],None),
    ('w_00102948',0x00102948,[('u', 4), ('u', 5)],None),
    ('w_00102958',0x00102958,[('u', 4), ('u', 5)],None),
    ('w_001029C0',0x001029C0,[('u', 4)],None),
    ('w_00102C58',0x00102C58,[('u', 4), ('u', 5), ('u', 6)],None),
    ('w_0011DBB8',0x0011DBB8,[('f', 12)],'f'),
    ('w_0011DF78',0x0011DF78,[('f', 12)],'f'),
    ('w_0011E2A8',0x0011E2A8,[('f', 12)],'f'),
    ('w_0011E520',0x0011E520,[('f', 12)],'f'),
    ('w_0011E748',0x0011E748,[('f', 12)],'f'),
    ('w_00122BB8',0x00122BB8,[],'i'),
    ('w_0019B6C0',0x0019B6C0,[('u', 4), ('u', 5), ('u', 6)],'i'),
    ('w_001A2370',0x001A2370,[('u', 4), ('u', 5)],None),
    ('w_001AFA90',0x001AFA90,[('i', 4)],'u'),
    ('w_001AFC10',0x001AFC10,[('u', 4)],None),
    ('w_001B0FD0',0x001B0FD0,[('u', 4)],'i'),
    ('w_001B1470',0x001B1470,[('f', 12)],'f'),
    ('w_001B17A0',0x001B17A0,[('u', 4)],'i'),
    ('w_001C6380',0x001C6380,[('u', 4)],None),
    ('w_001CCF70',0x001CCF70,[('u', 4)],'i'),
    ('w_001CFA60',0x001CFA60,[('u', 4), ('u', 5), ('f', 12), ('f', 13)],None),
    ('w_001CFBE0',0x001CFBE0,[('i', 4), ('i', 5), ('u', 6), ('u', 7), ('i', 8)],None),
    ('w_001E8B90',0x001E8B90,[('u', 4), ('f', 12)],None),
    ('w_001EFD90',0x001EFD90,[('i', 4), ('u', 5), ('u', 6)],'i'),
    ('w_001FBD50',0x001FBD50,[('u', 4), ('i', 5), ('i', 6), ('f', 12)],'i'),
    ('w_001FC3C0',0x001FC3C0,[('u', 4), ('u', 5), ('i', 6), ('f', 12), ('f', 13)],None),
    ('w_001FC520',0x001FC520,[('u', 4)],None),
    ('w_00829370',0x00829370,[('u', 4), ('u', 5)],'i'),
    ('w_00829840',0x00829840,[('u', 4)],None),
    ('w_00825530',0x00825530,[('u', 4), ('u', 5)],'i'),
    ('w_00825A10',0x00825A10,[('u', 4)],None),
    ('w_008259B0',0x008259B0,[('u', 4), ('u', 5)],'i'),
    ('w_00825E90',0x00825E90,[('u', 4)],None),
 ]
K01 = ('k01_02_item26','k01_03_item19','k01_04_face','k01_05_plateau')
BEATS = ('a19_00_duct',)+K01
BEAT = BEATS[0]
# This 256 KiB window is zero in every input (the k01 captures use
# O.FREE's default window)
FREE = 0x1E61000
A = FREE+0x1000


def configure():
    O.FREE = FREE
    O.FUNCS, O.HOOKS = FUNCS, HOOKS
    O.OVERLAY_OF, O.OVERLAY_FILES = OVERLAY_OF, OVERLAY_FILES
    O.OUT = ROOT/'build/levels/area19_route'
    O.SOURCES = ('em_area19_route_flame.c','em_area19_route_turret.c')
    O.BEATS = BEATS
    O.BEAT_DIRS = {b:refs.v263('s87/route_a19/'+b,
        'fork route is not recorded from a04b_00; retained original captures explicitly selected') for b in BEATS[:1]}
    O.BEAT_DIRS.update({b:refs.capture('levels-recordings-20261102-1/s87/route_k01')/b for b in K01})
    O.RESIDENT = {b:(0x0B if b in K01 else 16) for b in BEATS}
    O.BY_ADDRESS = {a:(n,args,res) for n,a,args,res in HOOKS}
    O.BY_NAME = {n:a for n,a,_,_ in HOOKS}
    O.HOOK_NAMES = [h[0] for h in HOOKS]+['w_callback']
    O.Hooks = type('Hooks',(C.Structure,),{'_fields_':
        [('ctx',C.c_void_p),('bytes',O.BYTES_FN)] +
        [(name,O.hook_proto(args,res)) for name,_,args,res in HOOKS] +
        [('w_callback',O.CALLBACK_FN)]})
    O.SELF_ENTRIES, O.HEAVY = {0x827DD0,0x823FC0,0x824440}, set()
    O.RETURN_SITES = O.RETURN_SITES_FULL = ()
    O.CONTRACT_UNREACHABLE = {}
    O.LOCAL_STORES = set()
    O.DEFAULT_ARGS = {0x824690:[A,O.STACK_TOP],0x827DD0:[A],0x823FC0:[A],0x824440:[A]}
    O.image_for = lambda e:O.CAPTURES[K01[0] if e==0x823FC0 else 'a20/'+BEAT if e==0x824440 else BEAT][0]
    O.CAPTURES.clear()
    O.CAPTURES.update(O.load_captures(O.read_elf()))
    O.JUMP_TABLES = {}
    O.TABLE_BYTES = frozenset()
    # Reuse the existing adversarial AREA01 turret fixtures as DESIGNED
    # inputs to the AREA19 twin. Only original AREA19 text/header is loaded
    # into these private images; no fixture is claimed to be an AREA19 capture.
    A1.CAPTURES.clear()
    A1.CAPTURES.update(A1.load_captures(O.read_elf()))
    A1.Scribble = O.Scribble
    data=OVERLAY_FILES[16].read_bytes()
    length=0x40+struct.unpack_from('<I',data,12)[0]
    for beat,(ram,spad) in A1.CAPTURES.items():
        designed=bytearray(ram)
        designed[O.ARENA:O.ARENA+length]=data[:length]
        assert designed[O.ARENA:O.ARENA+length]==data[:length]
        O.CAPTURES['designed/'+beat]=(bytes(designed),spad)
    # AREA14's header and text over the AREA19 images above, so the same
    # designed nodes run AREA14's words
    data=OVERLAY_FILES[0x0B].read_bytes()
    length=0x40+struct.unpack_from('<I',data,12)[0]
    assert data[4]==0x0B
    plain=[k for k in O.CAPTURES if k not in K01]
    for key,(ram,spad) in list(O.CAPTURES.items()):
        if key in K01: continue
        designed=bytearray(ram)
        designed[O.ARENA:O.ARENA+length]=data[:length]
        O.CAPTURES['a14/'+key]=(bytes(designed),spad)
    # AREA20's header and text the same way (lane PORT-A20; no capture)
    data=OVERLAY_FILES[0x11].read_bytes()
    length=0x40+struct.unpack_from('<I',data,12)[0]
    assert data[4]==0x11
    for key in plain:
        ram,spad=O.CAPTURES[key]
        designed=bytearray(ram)
        designed[O.ARENA:O.ARENA+length]=data[:length]
        O.CAPTURES['a20/'+key]=(bytes(designed),spad)


def cases():
    out=[]
    b,h,w,f=O.b8,O.h16,O.w32,O.f32b
    def adapt(label,beat,entry,args,patches=(),spad=(),queues=None,default=None,run_set=A1.RUN):
        if entry!=0x826D40:return
        remap={0x8282F0:0x829370,0x8287C0:0x829840}
        queues={remap.get(a,a):v for a,v in (queues or {}).items()}
        default={remap.get(a,a):v for a,v in (default or {}).items()}
        out.append((f'twin/{len(out)}/{label}','designed/'+beat,0x827DD0,tuple(args),list(patches),list(spad),
                    O.Script(queues,default),set(run_set)))
    A1.targeted_cases(adapt)
    # AREA19's additional missed-probe effects depend on the kind BEFORE
    # the worker runs, even when the worker changes the hit-record bytes.
    template=next(c for c in out if 'kind 3 hit 0' in c[0])
    for kind in (6,8,0,255):
        label,beat,entry,args,patches,spad,script,run_set=template
        hit=O.FREE+0x4000
        out.append((f'miss-kind/{kind}',beat,entry,args,patches+[(hit,bytes(0x100)),(hit+0x1A,b(kind))],
                    spad+[(0x700031D0,w(hit)),(0x700031D8,w(0))],
                    O.Script({0x829370:[1],0x19B6C0:[O.Scribble(0,[(hit+0x1A,b(1))])]}),run_set))
    common=[(A,bytes(0x300))]
    def add(label,patches=(),queues=None,run_set=()):
        out.append((label,BEAT,0x824690,(A,O.STACK_TOP),common+list(patches),[],O.Script(queues),set(run_set)))
    for state in (0,1,2,3,4,255):
        for flag in (0,1,2,255):
            for rnd in (0,0x40000000,0x40000080,0x7FFFFFFF,0xFFFFFFFF,0x80000000):
                add(f'flame/state/{state}/{flag}/{rnd:x}',[(A+4,b(state)),(0x810775,b(flag))],
                    {0x122BB8:[rnd]*6})
    for raw in (0,0x80000000,0x3FFE0000,0x3FFFFFFF,0x40000000,0x7F800000,0xFF800000,0x7FC00000,0xFFFFFFFF):
        add(f'flame/phase/{raw:x}',[(A+4,b(1)),(A+0x1F0,w(raw)),(A+0x1F4,w(raw))])
    for fn,changes in (
        (0x1026A0,[(0x810775,b(1)),(A+0x1F0,f(1.999)),(A+0x1F8,f(0.25))]),
        (0x1CFA60,[(O.STACK_TOP-0x70,bytes(range(96)))]),
        (0x1CFBE0,[(A+0x1F0,f(1.999)),(A+0x1F4,f(1.999))]),
        (0x102948,[(O.STACK_TOP-0x10,O.fw(3.0,4.0,5.0,6.0))]),
    ):
        add(f'flame/scribble/{fn:x}',[(A+4,b(1))],
            {fn:[O.Scribble(None,changes)],0x122BB8:[0x7FFFFFFF]*6})
    for beat in BEATS:
        ram=O.CAPTURES[beat][0]
        for entry in FUNCS:
            for node in O.owners(ram,entry):
                args=(node,O.STACK_TOP) if entry==0x824690 else (node,)
                patches=[(0x275B40,w(node+0x110))] if entry in (0x827DD0,0x823FC0) else []
                out.append((f'capture/{beat}/{entry:x}/{node:x}',beat,entry,args,patches,[],O.Script(),set()))
    # AREA14's 0x823FC0: every designed 0x827DD0 case again on AREA14's
    # words (its callees renamed), and the miss kinds it tests (5 and others)
    remap={0x829370:0x825530,0x829840:0x825A10}
    def a14(script):
        return O.Script({remap.get(a,a):list(v) for a,v in script.queues.items()},
                        {remap.get(a,a):v for a,v in script.default.items()})
    for label,beat,entry,args,patches,spad,script,run_set in list(out):
        if entry!=0x827DD0 or label.startswith('capture/') or label.startswith('miss-kind/'): continue
        out.append(('a14/'+label,'a14/'+beat,0x823FC0,args,patches,spad,a14(script),run_set))
    label,beat,entry,args,patches,spad,script,run_set=template
    for kind in (5,6,4,0,255):
        hit=O.FREE+0x4000
        out.append((f'a14/miss-kind/{kind}','a14/'+beat,0x823FC0,args,patches+[(hit,bytes(0x100)),(hit+0x1A,b(kind))],
                    spad+[(0x700031D0,w(hit)),(0x700031D8,w(0))],
                    O.Script({0x825530:[1],0x19B6C0:[O.Scribble(0,[(hit+0x1A,b(1))])]}),run_set))
    # AREA20's 0x824440: the same designed cases on AREA20's words (its
    # callees renamed), and the miss kinds it tests (8 and others)
    remap20={0x829370:0x8259B0,0x829840:0x825E90}
    def a20(script):
        return O.Script({remap20.get(a,a):list(v) for a,v in script.queues.items()},
                        {remap20.get(a,a):v for a,v in script.default.items()})
    for label,beat,entry,args,patches,spad,script,run_set in list(out):
        if entry!=0x827DD0 or label.startswith('capture/') or label.startswith('miss-kind/'): continue
        out.append(('a20/'+label,'a20/'+beat,0x824440,args,patches,spad,a20(script),run_set))
    label,beat,entry,args,patches,spad,script,run_set=template
    for kind in (8,5,6,0,255):
        hit=O.FREE+0x4000
        out.append((f'a20/miss-kind/{kind}','a20/'+beat,0x824440,args,patches+[(hit,bytes(0x100)),(hit+0x1A,b(kind))],
                    spad+[(0x700031D0,w(hit)),(0x700031D8,w(0))],
                    O.Script({0x8259B0:[1],0x19B6C0:[O.Scribble(0,[(hit+0x1A,b(1))])]}),run_set))
    return out


def header_checks():
    header = (ROOT/'src/game/em_area19_route.h').read_text()
    block = header.split('/* BEGIN GENERATED HOOKS */')[1].split('/* END GENERATED HOOKS */')[0]
    found = re.findall(r'int \(\*(w_[0-9A-F]{8})\)\(void \*ctx((?:, [^,)]+)*)\);', block)
    assert [n for n,_ in found] == [h[0] for h in HOOKS]
    types = {U:'uint32_t',I:'int32_t',F:'float'}
    for (name,params),(expected,address,args,result) in zip(found,HOOKS):
        actual = [re.sub(r'\s*\b\w+$','',p.strip()).replace(' ','') for p in params.split(',')[1:]]
        assert actual == [types[k] for k,_ in args] + ([types[result]+'*'] if result else [])
    internal = (ROOT/'src/game/em_area19_route_internal.h').read_text()
    for name,address,_,_ in HOOKS:
        bodies = re.findall(r'static inline int a19r_c_%s\(.*?\n}\n' % name[2:],internal,re.S)
        assert len(bodies)==1 and f'o->h->{name}(' in bodies[0] and f'0x{address:08X}u' in bodies[0]


def entry_guards():
    touched=[]
    def refuse(*_): touched.append(1); return -1
    keep=[O.BYTES_FN(refuse), O.CALLBACK_FN(refuse)]
    fields={'ctx':None,'bytes':keep[0],'w_callback':keep[1]}
    for name,_,args,result in HOOKS:
        fields[name]=O.hook_proto(args,result)(refuse); keep.append(fields[name])
    hooks=O.Hooks(**fields)
    for entry,(symbol,_,_,kind) in FUNCS.items():
        for table,fault,with_result in ((C.byref(hooks),O.Fault(0x1234,7),True),
                                       (None,O.Fault(),True),(C.byref(hooks),None,True),
                                       (C.byref(hooks),O.Fault(),False)):
            if not with_result and kind is None: continue
            out=C.c_int32(0x5A5A5A5A); touched.clear()
            args=[table]+O.native_args(entry,O.DEFAULT_ARGS[entry])
            if kind is not None: args.append(C.byref(out) if with_result else None)
            rc=getattr(O.NATIVE,symbol)(*args,C.byref(fault) if fault is not None else None)
            assert rc==-1 and not touched and out.value==0x5A5A5A5A
            if fault is not None:
                assert (fault.address,fault.code)==((0x1234,7) if table is not None and with_result else (0,0))


def main():
    configure()
    O.NATIVE = O.build(os.environ.get("EM_AREA19_ROUTE_SOURCE"))
    header_checks()
    entry_guards()
    selected = cases()
    only = os.environ.get('EM_AREA19_ROUTE_ONLY')
    if only: selected = [c for c in selected if c[0].startswith(only)]
    O.CASES[:] = selected
    assert len({c[0] for c in selected}) == len(selected)
    results = O.run_cases(selected)
    failures = [(label, errors) for label, _, errors, _, _, _ in results if errors]
    seen = set().union(*(r[3] for r in results))
    for entry, (_, size, _, _) in FUNCS.items():
        words = O.reachable_words(O.image_for(entry), entry, size)
        missing = words - seen
        print(f'{entry:08X}: {len(words & seen)}/{len(words)} reachable words')
        if missing and not only: failures.append(('coverage', [entry, sorted(missing)]))
    if not only:
        failures += [('callee inventory', p) for p in O.callee_checks()]
        if not failures:
            sites, missing = O.hook_sites(results)
            if missing: failures.append(('unreached hooks', missing))
            for problems, runs in O.reference_mode.parallel_map(O.hook_contract_site, sites):
                if problems: failures.append(('fail-stop contract', problems))
    for label, errors in failures[:int(os.environ.get('EM_AREA19_ROUTE_SHOW', '8'))]: print('FAIL', label, errors)
    assert not failures, f'{len(failures)} failures'
    print(f'PASS {len(selected)} cases: calls, ordered accesses, whole memory, poisoned starts and fail-stop')


if __name__ == '__main__': main()
