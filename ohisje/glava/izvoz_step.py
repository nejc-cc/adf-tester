"""Exports every printed part as STEP into ohisje/glava/step/ (one file per component, world position as modelled;
orient it in the slicer as in the README). Run through run_part.py with PART = 'izvoz_step'."""
import os

EXPORT = [
    ('Glava spodaj', 'glava_spodaj'),
    ('Polica', 'polica'),
    ('Kupola', 'kupola'),
    ('Sani', 'sani'),
    ('Nos', 'nos'),
    ('Vreteno', 'vreteno'),
    ('Zatic', 'zatic'),
    ('Vozicek', 'vozicek'),
    ('Ploscica LED', 'ploscica_led'),
    ('Pokrovcek LED', 'pokrovcek_led'),
    ('Stojalo LED', 'stojalo_led'),
    ('Nextion spredaj', 'nextion_spredaj'),
    ('Nextion zadaj', 'nextion_zadaj'),
    ('Nextion nogica', 'nextion_nogica'),
    ('Test vodil', 'test_vodila'),
    ('Test navoja', 'test_navoja'),
]


def build():
    out = os.path.join(HERE_DIR, 'step')
    os.makedirs(out, exist_ok=True)
    em = design.exportManager
    for cname, fname in EXPORT:
        occ = next((o for o in root.occurrences if o.component.name == cname), None)
        if occ is None:
            print('  missing component %s, not exported' % cname)
            continue
        occ.isLightBulbOn = True  # hidden occurrences and bodies are exported empty
        for b in occ.component.bRepBodies:
            b.isLightBulbOn = True
        path = os.path.join(out, fname + '.step')
        ok = em.execute(em.createSTEPExportOptions(path, occ.component))
        print('%s -> %s (%s, %d B)' % (cname, path, 'ok' if ok else 'FAILED', os.path.getsize(path) if os.path.exists(path) else 0))
