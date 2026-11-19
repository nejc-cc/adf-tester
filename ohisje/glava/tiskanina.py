"""Board model for checking only (not printed, not exported): imports the KiCad STEP
(kicad-cli pcb export step --subst-models --user-origin 100x150mm ...) and places it on the sled at sled_pos.
The STEP is not in git (the WAGO model may not be shared); export it into hardware/ first."""
import os

STEP_PATHS = [
    os.path.join(os.path.dirname(os.path.dirname(HERE_DIR)), 'hardware', 'ADF_tester.step') if 'HERE_DIR' in globals() else '',
    r'B:\Claude\ADF_tester\hardware\ADF_tester.step',
]


def build():
    path = next((p for p in STEP_PATHS if p and os.path.exists(p)), None)
    if not path:
        print('tiskanina: ADF_tester.step not found, skipped')
        return
    comp, occ = component('Tiskanina (prikaz)')
    im = app.importManager
    im.importToTarget2(im.createSTEPImportOptions(path), comp)
    # board top in STEP coordinates: the body of the bare board
    ztop = None
    for o in comp.allOccurrences:
        for b in o.bRepBodies:
            bb = b.boundingBox
            if (bb.maxPoint.x - bb.minPoint.x) * 10 > 160 and (bb.maxPoint.y - bb.minPoint.y) * 10 > 45:
                ztop = bb.maxPoint.z * 10
    if ztop is None:
        raise RuntimeError('tiskanina: board body not found in the STEP')
    m = adsk.core.Matrix3D.create()
    m.setWithCoordinateSystem(wpt(ev(X_PCB_R), ev(Y_EDGE), ev(Z_PCB_TOP) - ztop),
                              adsk.core.Vector3D.create(0, 1, 0), adsk.core.Vector3D.create(-1, 0, 0),
                              adsk.core.Vector3D.create(0, 0, 1))
    occ.transform2 = m
    try:
        design.snapshots.add()
    except Exception:
        pass
    print('tiskanina: %s, board top in STEP z = %.2f mm' % (path, ztop))
