"""LED plate in front of the helmet. The white LED board (13 x 14 mm) sits in a pocket at the back, its lens looks
through a tube (Ø16, 45 mm) that ends with a foam ring on the outer ADF lens, so the white light reaches only the
viewing window, not the arc sensors. The tube is long so that the plate stays in front of the shell even on helmets
whose lens sits deep in the shell (the Optrel Panoramaxx needed 15 mm more than the first 25 mm tube). The two IR
LEDs (5 mm, 32.5 mm apart) go in from the back (flange in a counterbore) and point straight at the cassette, past
the tube; their holes open in a 3.5 mm chamfer at the front for a wider beam. The white LED cover is held by
2 x M3 x 10 on a diagonal into heat-set inserts in the back of the plate. The two free corners are rounded R20.
A tab on the left side takes the M3 x 20 through the slot of the stand post (height) into a horizontal insert; a rib
on the tab above and below the insert rides in the same slot and keeps the plate vertical (parallel to the post,
square to the BPW21 axis).
Printed with the back face on the bed and no supports: the ceiling of the LED pocket is a 45 deg cone into the
tube bore (only its corners are short bridges), the cable channel has a 45 deg roof, the IR counterbores a 45 deg
step and the tab insert hole is a teardrop."""
import math

RIB_H = 2.0    # key rib: how far it reaches into the post slot
RIB_CL = 0.15  # key rib: play to each slot wall
RIB_Z0 = 3.5   # key rib: starts this far above and below the insert axis (room for the insert)


def build():
    comp, occ = component('Ploscica LED')
    y_front = plane(comp, 'xz', LED_Y, 'Ploscica spredaj')
    y_back = plane(comp, 'xz', LED_Y + ' - lp_t', 'Ploscica zadaj')
    y_tube = plane(comp, 'xz', LED_Y + ' + tube_l', 'Konec cevke')

    s = Sketch(comp, y_front, 'Ploscica')
    s.rect({'x': '-lp_w/2', 'z': LED_Z + ' - lp_h/2'}, {'x': 'lp_w/2', 'z': LED_Z + ' + lp_h/2'})
    body = extrude(comp, s.profiles(), NEW, 'lp_t', NEG, 'Ploscica').bodies.item(0)
    body.name = 'Ploscica LED'
    s = Sketch(comp, y_front, 'Jezicek')
    s.rect({'x': X_TAB, 'z': '%s - %s' % (LED_Z, TAB_HZ)}, {'x': '-lp_w/2 + 1 mm', 'z': '%s + %s' % (LED_Z, TAB_HZ)})
    extrude(comp, s.profiles(), JOIN, 'lp_t', NEG, 'Jezicek', body)
    s = Sketch(comp, y_front, 'Cevka')
    s.circle({'x': '0 mm', 'z': LED_Z}, 'tube_od')
    extrude(comp, s.profiles(), JOIN, 'tube_l', POS, 'Cevka', body)

    s = Sketch(comp, y_tube, 'Odprtina cevke')
    s.circle({'x': '0 mm', 'z': LED_Z}, 'tube_id')
    extrude(comp, s.profiles(), CUT, 'tube_l + lp_t + 1 mm', NEG, 'Odprtina cevke', body)

    s = Sketch(comp, y_back, 'Zep za belo LED')
    s.rect({'x': '-(wl_a/2 + 0.2 mm)', 'z': LED_Z + ' - (wl_b/2 + 0.2 mm)'},
           {'x': 'wl_a/2 + 0.2 mm', 'z': LED_Z + ' + (wl_b/2 + 0.2 mm)'})
    extrude(comp, s.profiles(), CUT, 'wl_t + 3 mm', POS, 'Zep za belo LED', body)
    # cable channel from the pocket down through the bottom edge: 6 mm wide, 1.5 mm straight then a 45 deg roof
    # (4.5 mm deep at the middle), so it prints without a bridge
    yb, z0 = ev(LED_Y) - ev('lp_t'), ev(LED_Z)
    zc0 = z0 - ev('lp_h') / 2 - 1.0
    s = Sketch(comp, plane(comp, 'xy', mm(zc0), 'Kanal spodaj'), 'Kanal za kabel')
    s.dims = False
    s.poly([{'x': -3.0, 'y': yb - 1.0}, {'x': 3.0, 'y': yb - 1.0}, {'x': 3.0, 'y': yb + 1.5}, {'x': 0.0, 'y': yb + 4.5},
            {'x': -3.0, 'y': yb + 1.5}])
    extrude(comp, s.profiles(), CUT, mm(z0 - ev('wl_b') / 2 - zc0), POS, 'Kanal za kabel', body)
    # cover screws (M3 x 10 through the cover reach 6 mm into the plate): inserts from the back face
    s = Sketch(comp, y_back, 'Vlozka pokrovcka')
    for x, dz in COVER_SCREWS:
        s.circle({'x': mm(x), 'z': mm(z0 + dz)}, 'ins_d')
    extrude(comp, s.profiles(), CUT, 'ins_l + 0.5 mm', POS, 'Vlozka pokrovcka', body)
    for x, dz in COVER_SCREWS:
        if abs(x) - ev('ins_d') / 2 < ev('wl_a') / 2 + 0.2 + 1.5 and abs(dz) - ev('ins_d') / 2 < ev('wl_b') / 2 + 0.2 + 1.5:
            print('  WARNING: cover insert (%.1f, %.1f) closer than 1.5 mm to the LED pocket' % (x, dz))

    s = Sketch(comp, y_back, 'IR LED')
    for sx in ('-', ''):
        s.circle({'x': sx + 'ir_dx/2', 'z': LED_Z}, 'ir_d')
    extrude(comp, s.profiles(), CUT, 'lp_t + 1 mm', POS, 'IR LED', body)
    s = Sketch(comp, y_back, 'Prirobnici IR')
    for sx in ('-', ''):
        s.circle({'x': sx + 'ir_dx/2', 'z': LED_Z}, 'ir_fl')
    extrude(comp, s.profiles(), CUT, '1.5 mm', POS, 'Prirobnici IR', body)
    # 45 deg step from the counterbore to the hole (no flat overhang when printed back face down)
    s = Sketch(comp, plane(comp, 'xz', LED_Y + ' - lp_t + 1.5 mm', 'Konec prirobnic IR'), 'Stopnica IR')
    for sx in ('-', ''):
        s.circle({'x': sx + 'ir_dx/2', 'z': LED_Z}, 'ir_fl')
    ext = comp.features.extrudeFeatures
    coll = adsk.core.ObjectCollection.create()
    for p in s.profiles():
        coll.add(p)
    ci = ext.createInput(coll, CUT)
    ci.setOneSideExtent(adsk.fusion.DistanceExtentDefinition.create(VI('(ir_fl - ir_d)/2')), POS, VI('-45 deg'))
    ci.participantBodies = [body]
    ext.add(ci).name = 'Stopnica IR'

    # stand screw (M3 x 20 + washer through the 12 mm post, ~7.5 mm into the tab): horizontal insert, teardrop hole
    # pointing to the front face (up when printed)
    x_tab = plane(comp, 'yz', X_TAB, 'Jezicek zunaj')
    s = Sketch(comp, x_tab, 'Vlozek za steber')
    s.dims = False
    yp, r = ev(Y_POST), ev('ins_d') / 2
    s.circle({'y': yp, 'z': z0}, 'ins_d')
    c = r / math.sqrt(2)
    s.poly([{'y': yp + c, 'z': z0 - c}, {'y': yp + r * math.sqrt(2), 'z': z0}, {'y': yp + c, 'z': z0 + c}])
    extrude(comp, s.profiles(), CUT, 'ins_l + 3 mm', POS, 'Vlozek za steber', body)

    # key: a rib above and below the insert rides in the post slot, so the plate slides up and down but stays
    # vertical (RIB_CL each side, about +-0.9 deg); its underside (towards the bed in print) is 1 mm flat, then 45 deg
    xt, w = ev(X_TAB), ev('m3_d') / 2 - RIB_CL
    sec = [(xt + 0.5, yp - w), (xt - RIB_H / 2, yp - w), (xt - RIB_H, yp - w + RIB_H / 2), (xt - RIB_H, yp + w),
           (xt + 0.5, yp + w)]
    zl = ev(TAB_HZ) - RIB_Z0
    for sz, d in ((1, POS), (-1, NEG)):
        s = Sketch(comp, plane(comp, 'xy', mm(z0 + sz * RIB_Z0), 'Rebro %s' % ('zgoraj' if sz > 0 else 'spodaj')),
                   'Rebro %s' % ('zgoraj' if sz > 0 else 'spodaj'))
        s.dims = False
        s.poly([{'x': x, 'y': y} for x, y in sec])
        extrude(comp, s.profiles(), JOIN, mm(zl), d, 'Rebro %s' % ('zgoraj' if sz > 0 else 'spodaj'), body)

    # 2.5 mm chamfer where the tube bore meets the ceiling of the LED pocket: the ceiling becomes a 45 deg cone up
    # to the pocket walls, so the pocket needs no bridge (the user's change, 2026-11-19)
    yc = ev(LED_Y) - ev('lp_t') + ev('wl_t') + 3.0
    edges = [e for e in body.edges if e.geometry.curveType == adsk.core.Curve3DTypes.Circle3DCurveType
             and abs(e.geometry.radius * 10 - ev('tube_id') / 2) < 1e-3 and abs(e.geometry.center.y * 10 - yc) < 1e-3]
    if len(edges) != 1:
        raise RuntimeError('pocket ceiling edge: found %d' % len(edges))
    coll = adsk.core.ObjectCollection.create()
    coll.add(edges[0])
    ci = comp.features.chamferFeatures.createInput2()
    ci.chamferEdgeSets.addEqualDistanceChamferEdgeSet(coll, VI('2.5 mm'), True)
    comp.features.chamferFeatures.add(ci).name = 'Posnet strop zepa'

    # 3.5 mm chamfer on the IR LED holes at the front face: a wider beam angle (the user's change, 2026-11-20)
    yf = ev(LED_Y)
    edges = [e for e in body.edges if e.geometry.curveType == adsk.core.Curve3DTypes.Circle3DCurveType
             and abs(e.geometry.radius * 10 - ev('ir_d') / 2) < 1e-3 and abs(e.geometry.center.y * 10 - yf) < 1e-3
             and abs(abs(e.geometry.center.x * 10) - ev('ir_dx') / 2) < 1e-3]
    if len(edges) != 2:
        raise RuntimeError('IR LED front edges: found %d' % len(edges))
    coll = adsk.core.ObjectCollection.create()
    for e in edges:
        coll.add(e)
    ci = comp.features.chamferFeatures.createInput2()
    ci.chamferEdgeSets.addEqualDistanceChamferEdgeSet(coll, VI('3.5 mm'), True)
    comp.features.chamferFeatures.add(ci).name = 'Posneti IR LED'

    # R20 on the two free corners of the plate (right, away from the post), so they are not sharp (the user's change,
    # 2026-11-22); clear of the cover inserts, the cover and the IR LED flange
    xr, zt, zb = ev('lp_w') / 2, z0 + ev('lp_h') / 2, z0 - ev('lp_h') / 2
    edges = [e for e in body.edges if e.geometry.curveType == adsk.core.Curve3DTypes.Line3DCurveType
             and abs(e.startVertex.geometry.x - e.endVertex.geometry.x) < 1e-6
             and abs(e.startVertex.geometry.z - e.endVertex.geometry.z) < 1e-6
             and abs(e.startVertex.geometry.x * 10 - xr) < 1e-3
             and min(abs(e.startVertex.geometry.z * 10 - zt), abs(e.startVertex.geometry.z * 10 - zb)) < 1e-3]
    if len(edges) != 2:
        raise RuntimeError('plate corner edges: found %d' % len(edges))
    fillet_edges(comp, edges, '20 mm', 'Zaobljena vogala')

    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('ploscica LED', body)
