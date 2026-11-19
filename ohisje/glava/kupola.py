"""Dome: the head from the shelf up, with the band zone for the helmet headgear. Open at the bottom; a notch in the
face lets the sled with the board slide out towards the ADF. Held on the shelf by one M3 x 10 at each temple.

Reinforcement against the tightened headgear, shaped so the dome prints rim down without supports:
- a ring inside the band zone (wall thicker by ring_t, 45 deg chamfers), which also spans the face notch;
- cross ribs every rib_dy and one lengthwise rib under the crown. Their lower edges rise at 45 deg from the band
  level, so they print without supports, brace the band zone and carry the flat crown (the crown between them
  prints as short bridges);
- the face notch has 45 deg top corners, so only a ~42 mm bridge is left over it."""
import math

Z_BAND = '(eye_z + band_dz)'
Z_RING0 = '(eye_z + notch_up + 1 mm)'
Z_RING1 = '(eye_z + band_dz + ring_up)'


def rib(comp, base, offset, pts, name, h1):
    """Vertical rib of thickness rib_t from a closed polygon (world points), clipped to the head 1 mm inside the
    outer surface (so it reaches 2 mm into the wall). Returns the resulting bodies."""
    s = Sketch(comp, plane(comp, base, mm(offset), name), name)
    s.poly(pts)
    body = sym_extrude(comp, s.profiles(), NEW, 'rib_t', name).bodies.item(0)
    f = combine(comp, body, [h1], INTERSECT, name + ' v glavi', keep=True)
    # f.bodies also lists the kept tool h1, which the ring consumes later: leave it out
    return [b for b in (f.bodies.item(i) for i in range(f.bodies.count)) if b.entityToken != h1.entityToken]


def ring(comp, h1):
    """Ring in the band zone: the shell between 1 mm and (wall + ring_t) inside the outer surface, from Z_RING0 to
    Z_RING1, with 45 deg chamfers on the inner edges."""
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
    combine(comp, outer, [inner], CUT, 'Votla glava')
    z_top = plane(comp, 'xy', Z_SHELF_TOP, 'Polica zgoraj')
    body = split_keep(comp, outer, z_top, True, 'Odrez pod robom')

    # ribs under the crown: lower edges at 45 deg, meeting the cavity wall at the band level
    h1 = head_solid(comp, '1 mm', 'Opore')
    a_b, b_b = head_axes(Z_BAND, ev('wall'))
    zb = ev(Z_BAND)
    w = 130.0
    z_hi = max(ev(HEAD_TOP), zb + a_b) + 40.0
    parts = []
    k_max = int(0.65 * a_b // ev('rib_dy'))
    for k in range(-k_max, k_max + 1):
        y = k * ev('rib_dy')
        zr = zb + b_b * math.sqrt(1 - (y / a_b) ** 2)  # apex of the 45 deg edges
        parts += rib(comp, 'xz', y, [{'x': -w, 'z': zr - w}, {'x': 0.0, 'z': zr}, {'x': w, 'z': zr - w},
                                     {'x': w, 'z': z_hi}, {'x': -w, 'z': z_hi}], 'Precno rebro %+d' % k, h1)
    zr = zb + a_b
    parts += rib(comp, 'yz', 0.0, [{'y': -w, 'z': zr - w}, {'y': 0.0, 'z': zr}, {'y': w, 'z': zr - w},
                                   {'y': w, 'z': z_hi}, {'y': -w, 'z': z_hi}], 'Vzdolzno rebro', h1)
    parts.append(ring(comp, h1))
    combine(comp, body, parts, JOIN, 'Opore')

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
