"""Instruction-fetch tracer for the original-instruction reference tests
(tools/appendix_a_oracles.py puts this folder on PYTHONPATH).

With EM_FETCH_TRACE=<out file> and EM_FETCH_TARGETS=<file of hex addresses>,
every class built afterwards that defines an interpreter loop `run(self, pc)`
(binding `load` and `hooks`) or a `fetch(self, pc)` method records, once per
process, each target address it fetches an instruction from: one line
"<address> <class>" appended to the out file. Without EM_FETCH_TRACE nothing
is changed. It observes only, and the tests' own comparisons decide pass or
fail; test_area01_render_reference's fault cases (which inspect the fetch
path) fail under it, so that test's pass is taken from an untraced run.
"""
import builtins, os
_out = os.environ.get('EM_FETCH_TRACE')
if _out:
    _targets = {int(x, 16) for x in open(os.environ['EM_FETCH_TARGETS']).read().split()}
    _seen = set()
    _orig_build = builtins.__build_class__

    def _wrap_run(run):
        def run_traced(self, pc, *a, **k):
            load = self.load
            if not getattr(load, '_traced', False):
                def rec(addr, *x, **y):
                    if addr in _targets and addr not in _seen:
                        _seen.add(addr)
                        with open(_out, 'a') as fh:
                            fh.write('%08X %s\n' % (addr, type(self).__name__))
                    return load(addr, *x, **y)
                rec._traced = True
                self.load = rec
            return run(self, pc, *a, **k)
        run_traced._traced_run = True
        return run_traced

    def _wrap_fetch(fetch):
        def fetch_traced(self, pc, *a, **k):
            if pc in _targets and pc not in _seen:
                _seen.add(pc)
                with open(_out, 'a') as fh:
                    fh.write('%08X %s\n' % (pc, type(self).__name__))
            return fetch(self, pc, *a, **k)
        fetch_traced._traced_run = True
        return fetch_traced

    def build(func, name, *bases, **kw):
        cls = _orig_build(func, name, *bases, **kw)
        fetch = cls.__dict__.get('fetch')
        if callable(fetch) and not getattr(fetch, '_traced_run', False):
            cls.fetch = _wrap_fetch(fetch)
        run = cls.__dict__.get('run')
        if callable(run) and not getattr(run, '_traced_run', False):
            co = getattr(run, '__code__', None)
            if co and 'load' in co.co_varnames and 'hooks' in co.co_varnames:
                cls.run = _wrap_run(run)
        return cls
    builtins.__build_class__ = build
