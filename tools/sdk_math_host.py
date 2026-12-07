"""The SDK float math for oracle tests: em_sdk_math_original's adapters
(sinf 0011E2A8, cosf 0011DE90, tanf 0011E398, atanf 0011DBB8, atan2f
0011E620, sqrtf 0011E748) over the tables of the user's ELF, with the
wrappers' error-path workers bound as em_collision_world binds them live
(em_sdk_soft_float_bind).

Why: an oracle that answers these routines with the host libm on both sides
proves only the code around them, and the host values differ from the
original's in the last place on real cases (FINISH_LINE.md section 32).
Oracles that can run the SDK's own instructions should (the slide and climb
oracles do); bounded oracles that cannot answer their hooks with
`value(...)`, which test_sdk_math_original_reference proves against the
original instructions. Native sides bind `SdkMath().worker(name)`.

The library is built once per source change into build/sdk_math_host/
(the two translation files alone); the ELF supplies every table.
"""
import ctypes as C
import hashlib
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
DECOMP = ROOT.parent / 'extermination-decomp'
ELF_SHA256 = 'ee052236783e7d3e865754d3ff9fee71290addeb7d146c86caa7ff2724d1e17a'
SOURCES = ['src/game/em_sdk_math_original.c', 'src/game/em_sdk_soft_float.c']

MATH1_FN = C.CFUNCTYPE(C.c_float, C.c_void_p, C.c_float)
MATH2_FN = C.CFUNCTYPE(C.c_float, C.c_void_p, C.c_float, C.c_float)
SDK_ADAPTERS = {'sine': ('0011E2A8', 1), 'cosine': ('0011DE90', 1), 'tan': ('0011E398', 1),
                'atan': ('0011DBB8', 1), 'atan2': ('0011E620', 2), 'sqrt': ('0011E748', 1)}


class SdkMathTables(C.Structure):
    """EmSdkMathTables (em_sdk_math_original.h)."""
    _fields_ = [('d26C170', C.c_uint32), ('two_over_pi', C.c_int32 * 198), ('npio2_hw', C.c_uint32 * 32),
                ('init_jk', C.c_int32 * 4), ('pio2', C.c_uint32 * 11), ('tan_t', C.c_uint32 * 13),
                ('atan_hi', C.c_uint32 * 4), ('atan_lo', C.c_uint32 * 4), ('atan_t', C.c_uint32 * 11),
                ('d26C650', C.c_uint64)]


class SdkMathContext(C.Structure):
    """EmSdkMathContext: tables, world (D_0026C5D0), workers, fault."""
    _fields_ = [('tables', C.POINTER(SdkMathTables)), ('d26C5D0', C.POINTER(C.c_int32)),
                ('w_context', C.c_void_p), ('w_00128350', C.c_void_p), ('w_0011DB90', C.c_void_p),
                ('w_0011FD78', C.c_void_p), ('w_00127758', C.c_void_p), ('fault', C.c_uint32)]


class SoftFloatContext(C.Structure):
    """EmSdkSoftFloatContext: the wrappers' error-path workers' state."""
    _fields_ = [('d24295C', C.POINTER(C.c_uint32)), ('errno_address', C.c_uint32),
                ('errno_cell', C.POINTER(C.c_int32)), ('fault', C.c_uint32)]


SDK_TABLES, SDK_MODE = SdkMathTables(), C.c_int32(1)   # D_0026C5D0: 1 in the ELF image
SDK_D24295C = C.c_uint32(0)
_LIB = [None]


def load_sdk_tables(native, elf):
    """Bind `native`'s adapter types and read the tables from the ELF (both
    SDK translation files must be linked into it)."""
    for address, arity in SDK_ADAPTERS.values():
        f = getattr(native, 'em_sdk_math_original_float_' + address)
        f.argtypes = [C.c_void_p] + [C.c_float] * arity
        f.restype = C.c_float
    native.em_sdk_math_original_load_tables.argtypes = [C.c_char_p, C.c_size_t, C.POINTER(SdkMathTables)]
    assert native.em_sdk_math_original_load_tables(elf, len(elf), C.byref(SDK_TABLES)) == 0, 'SDK math tables'
    native.em_sdk_soft_float_load_d24295C.argtypes = [C.c_char_p, C.c_size_t, C.POINTER(C.c_uint32)]
    assert native.em_sdk_soft_float_load_d24295C(elf, len(elf), C.byref(SDK_D24295C)) == 0, 'D_0024295C'
    native.em_sdk_soft_float_bind.argtypes = [C.c_void_p, C.POINTER(SoftFloatContext)]


def library():
    """The standalone SDK math library, built when its sources changed, with
    its tables loaded from the pinned ELF."""
    if _LIB[0] is not None:
        return _LIB[0]
    out = ROOT / 'build/sdk_math_host'
    out.mkdir(parents=True, exist_ok=True)
    lib = out / ('sdk_math.dylib' if sys.platform == 'darwin' else 'sdk_math.so')
    command = ['cc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', '-ffp-contract=off', '-shared', '-fPIC',
               '-Isrc'] + SOURCES + ['-lm', '-o', str(lib)]
    digest = hashlib.sha256(' '.join(command).encode())
    for path in [ROOT / s for s in SOURCES] + sorted((ROOT / 'src').rglob('*.h')):
        digest.update(path.read_bytes())
    stamp = Path(str(lib) + '.sha256')
    if not (lib.exists() and stamp.exists() and stamp.read_text() == digest.hexdigest()):
        subprocess.run(command, cwd=ROOT, check=True)
        stamp.write_text(digest.hexdigest())
    native = C.CDLL(str(lib))
    elf = (DECOMP / 'config/SCUS_971.12').read_bytes()
    assert hashlib.sha256(elf).hexdigest() == ELF_SHA256, 'wrong original executable'
    load_sdk_tables(native, elf)
    _LIB[0] = native
    return native


class SdkMath:
    """One SDK context (its own errno cell and fault). worker(name) is a
    float worker for a native workers struct; value(name, *args) a direct
    call for an oracle hook. `calls` counts calls; `fault` keeps the first
    fault address (a test asserts it stays 0: no value is substituted)."""

    def __init__(self, native=None):
        self.native = native if native is not None else library()
        self.ctx = SdkMathContext(C.pointer(SDK_TABLES), C.pointer(SDK_MODE))
        self.errno = C.c_int32(0)
        self.soft = SoftFloatContext(C.pointer(SDK_D24295C), SDK_D24295C.value, C.pointer(self.errno))
        assert self.native.em_sdk_soft_float_bind(C.addressof(self.ctx) + SdkMathContext.w_context.offset,
                                                  C.byref(self.soft)) == 0
        self.fault = self.calls = 0
        self.keep = []

    def checked(self, value):
        self.calls += 1
        fault = self.ctx.fault or self.soft.fault
        if fault and not self.fault:
            self.fault = fault
        return value

    def value(self, name, *args):
        address, _ = SDK_ADAPTERS[name]
        return self.checked(getattr(self.native, 'em_sdk_math_original_float_' + address)(C.byref(self.ctx), *args))

    def worker(self, name):
        address, arity = SDK_ADAPTERS[name]
        fn = getattr(self.native, 'em_sdk_math_original_float_' + address)
        kind = MATH2_FN if arity == 2 else MATH1_FN
        f = kind(lambda _, *args: self.checked(fn(C.byref(self.ctx), *args)))
        self.keep.append(f)
        return f

    def sine(self): return self.worker('sine')
    def cosine(self): return self.worker('cosine')
    def atan2(self): return self.worker('atan2')
