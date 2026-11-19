"""Dome: the head from the shelf up, with the band zone for the helmet headgear. Open at the bottom; a notch in the
face lets the sled with the board slide out towards the ADF. Held on the shelf by one M3 x 10 at each temple.

Printed rim down without supports inside (only the bridge over the face notch may want one):
- the crown is too flat to print as a ceiling, so the cavity ends in a hip roof that rises at crown_slope from the
  wall (crown_z0 above the band) to a short ridge; the crown above it is solid in the model and gets sparse infill
  in the slicer. The solid crown also stiffens the dome against the tightened headgear;
- a ring inside the band zone (wall thicker by ring_t, 45 deg chamfers) spreads the headgear pressure and spans the
  face notch like a lintel;
- the face notch has 45 deg top corners, so only a ~42 mm bridge is left over it."""
import math

Z_RING0 = '(eye_z + notch_up + 1 mm)'
Z_RING1 = '(eye_z + band_dz + ring_up)'
Z_ROOF0 = '(eye_z + band_dz + crown_z0)'


def roof(comp):
    """Solid that the cavity is intersected with: everything below Z_ROOF0, and above it a hip roof whose sections
    are the head section at Z_ROOF0 shrunk by d on both axes at height Z_ROOF0 + d*tan(crown_slope). A two-section
    loft is ruled, so the roof is exactly that; the slope is crown_slope or steeper everywhere."""
    z0 = ev(Z_ROOF0)
    a0, b0 = head_axes(z0)  # outer surface: the roof starts inside the wall
    s = math.tan(units.evaluateExpression('crown_slope', 'rad'))
    d1 = b0 - 0.4  # ridge 0.8 mm wide: two lines, nothing for the slicer to support
    pl0 = plane(comp, 'xy', mm(z0), 'Strop zacetek')
    sk = Sketch(comp, pl0, 'Strop spodaj')
    sk.rect({'x': '-150 mm', 'y': '-150 mm'}, {'x': '150 mm', 'y': '150 mm'})
    block = extrude(comp, sk.profiles(), NEW, '200 mm', NEG, 'Strop spodaj').bodies.item(0)
    s0 = Sketch(comp, pl0, 'Strop rob')
    s0.ellipse({'x': '0 mm', 'y': '0 mm'}, mm(a0), mm(b0), 'y')
    s1 = Sketch(comp, plane(comp, 'xy', mm(z0 + s * d1), 'Strop sleme'), 'Strop sleme')
    s1.ellipse({'x': '0 mm', 'y': '0 mm'}, mm(a0 - d1), mm(b0 - d1), 'y')
    lf = comp.features.loftFeatures
    li = lf.createInput(JOIN)
    li.loftSections.add(s0.profile_at({'x': '0 mm', 'y': '0 mm'}))
    li.loftSections.add(s1.profiles()[0])
    li.isSolid = True
    li.participantBodies = [block]
    lf.add(li).name = 'Strop'
    print('  roof: from z %.1f at %.0f deg, ridge z %.1f, |y| <= %.1f' % (
        z0, math.degrees(math.atan(s)), z0 + s * d1, a0 - d1))
    return block


def ring(comp):
    """Ring in the band zone: the shell between 1 mm and (wall + ring_t) inside the outer surface, from Z_RING0 to
    Z_RING1, with 45 deg chamfers on the inner edges."""
    h1 = head_solid(comp, '1 mm', 'Obroc zunaj')
    hr = head_solid(comp, '(wall + ring_t)', 'Obroc')
    combine(comp, h1, [hr], CUT, 'Obroc lupina')
    body = split_keep(comp, h1, plane(comp, 'xy', Z_RING0, 'Obroc spodaj'), True, 'Obroc odrez spodaj')
    body = split_keep(comp, body, plane(comp, 'xy', Z_RING1, 'Obroc zgoraj'), False, 'Obroc odrez zgoraj')
    edges = adsk.core.ObjectCollection.create()
    for z_expr in (Z_RING0, Z_RING1):
        z = ev(z_expr)
        for e in body.edges:
            bb = e.boundingBox
            if abs(bb.minPoint.z * 10 - z) > 0.01 or abs(bb.maxPoint.z * 10 - z) > 0.01:
                continue
            p = e.pointOnEdge
            if inside_head(z, p.x * 10, p.y * 10, ev('wall')) < 1:  # inner loop (the outer one is 1 mm inside)
                edges.add(e)
    if edges.count == 0:
        raise RuntimeError('ring: no inner edges to chamfer')
    ci = comp.features.chamferFeatures.createInput2()
    ci.chamferEdgeSets.addEqualDistanceChamferEdgeSet(edges, VI('ring_t'), True)
    comp.features.chamferFeatures.add(ci).name = 'Obroc posneto'
    return body


def build():
    comp, occ = component('Kupola')
    outer = head_solid(comp, '0 mm', 'Zunaj')
    outer.name = 'Kupola'
    inner = head_solid(comp, 'wall', 'Znotraj')
    combine(comp, inner, [roof(comp)], INTERSECT, 'Votlina do stropa')
    combine(comp, outer, [inner], CUT, 'Votla glava')
    z_top = plane(comp, 'xy', Z_SHELF_TOP, 'Polica zgoraj')
    body = split_keep(comp, outer, z_top, True, 'Odrez pod robom')
    combine(comp, body, [ring(comp)], JOIN, 'Obroc')

    # face notch with 45 deg top corners (no corner notches, short bridge when printing)
    xl, xr = ev(X_TRAY_L) - 2.0, ev(X_TRAY_R) + 2.0
    zt, c, z0 = ev('eye_z + notch_up'), ev('notch_ch'), ev(Z_SHELF_TOP) - 1.0
    s = Sketch(comp, comp.xZConstructionPlane, 'Izrez v obrazu')
    s.poly([{'x': xl, 'z': z0}, {'x': xr, 'z': z0}, {'x': xr, 'z': zt - c}, {'x': xr - c, 'z': zt},
            {'x': xl + c, 'z': zt}, {'x': xl, 'z': zt - c}])
    extrude(comp, s.profiles(), CUT, 'all', NEG, 'Izrez v obrazu', body)

    s = Sketch(comp, comp.yZConstructionPlane, 'Vijaka na sencih')
    s.circle({'y': '0 mm', 'z': Z_SHELF_TOP + ' + 5 mm'}, 'm3_d')
    sym_extrude(comp, s.profiles(), CUT, '400 mm', 'Vijaka na sencih', body)

    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('kupola', body)
