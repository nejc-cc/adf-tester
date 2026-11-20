"""Fusion script entry for the head enclosure. Set PART to one part file name without .py, to 'vse' (all printed
parts), 'tiskanina' (board model for checking, needs hardware/ADF_tester.step) or 'izvoz_step' (STEP export).
Each part is rebuilt from scratch (its old component is deleted)."""
import os

PART = 'vse'
HERE = os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else r'B:\Claude\ADF_tester\ohisje\glava'
ALL = ['glava_spodaj', 'polica', 'kupola', 'sani', 'nos', 'vreteno', 'vozicek', 'ploscica', 'pokrovcek', 'stojalo',
       'nextion_spredaj', 'nextion_zadaj', 'nextion_stojalo', 'test_vodila', 'test_navoja']


def run(_context: str):
    for part in (ALL if PART == 'vse' else [PART]):
        ns = {'HERE_DIR': HERE}
        for f in ('lib.py', part + '.py'):
            path = os.path.join(HERE, f)
            exec(compile(open(path, encoding='utf-8').read(), path, 'exec'), ns)
        ns['ensure_params']()
        ns['build']()
