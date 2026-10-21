"""Fusion script entry: builds one enclosure part. Set PART to front / rear / base / plate."""
import os

PART = 'front'
HERE = os.path.dirname(os.path.abspath(__file__)) if '__file__' in globals() else r'B:\Claude\ADF_tester\ohisje\fusion'


def run(_context: str):
    ns = {}
    for f in ('lib.py', PART + '.py'):
        path = os.path.join(HERE, f)
        exec(compile(open(path, encoding='utf-8').read(), path, 'exec'), ns)
    ns['build']()
