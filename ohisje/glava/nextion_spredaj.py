"""Nextion NX4832K035 case, front: 2 mm plate with a window over the active area (chamfered outside) and four
bosses that press the board from the front. The bosses run out to the side walls; an M3 nut (hex or square) is
pushed into each from outside through a slot in the side wall, 0.7 mm under the front face, and takes the
M3 x 20 from the back. The LCD starts 7.5 mm from the board ends, so the bosses stay 0.5 mm clear of it.
Mechanical data: Nextion NX4832K035_dimension.pdf. Printed front face down (the slots are short bridges)."""


def build():
    comp, occ = component('Nextion spredaj')
    z_b = plane(comp, 'xy', NX_ZB, 'Tiskanina zadaj')
    z_f = plane(comp, 'xy', NX_ZF, 'Tiskanina spredaj')
    z_i = plane(comp, 'xy', NX_ZI, 'Plosca znotraj')
    z_t = plane(comp, 'xy', NX_ZT, 'Celo')

    s = Sketch(comp, z_b, 'Obris')
    case_outline(s, '0 mm')
    body = extrude(comp, s.profiles(), NEW, '%s - %s' % (NX_ZT, NX_ZB), POS, 'Okvir').bodies.item(0)
    body.name = 'Nextion spredaj'
    fillet_edges(comp, vertical_edges_at(body, case_corners()), '4 mm', 'Zaobljeni robovi')
    s = Sketch(comp, z_b, 'Notranjost')
    case_outline(s, 'nx_wall')
    extrude(comp, s.profiles(), CUT, '%s - %s' % (NX_ZI, NX_ZB), POS, 'Notranjost', body)

    s = Sketch(comp, z_t, 'Okno')
    s.rect({'x': '%s - nx_aa_off - nx_aa_l/2 - 0.3 mm' % NX_CX, 'y': '-(nx_aa_w/2 + 0.3 mm)'},
           {'x': '%s - nx_aa_off + nx_aa_l/2 + 0.3 mm' % NX_CX, 'y': 'nx_aa_w/2 + 0.3 mm'})
    extrude(comp, s.profiles(), CUT, '3 mm', NEG, 'Okno', body)
    zt = ev(NX_ZT)
    xa0 = ev('%s - nx_aa_off - nx_aa_l/2 - 0.3 mm' % NX_CX)
    xa1 = ev('%s - nx_aa_off + nx_aa_l/2 + 0.3 mm' % NX_CX)
    ya = ev('nx_aa_w/2 + 0.3 mm')
    edges = []
    for e in body.edges:
        g = e.geometry
        if g is None or g.curveType != adsk.core.Curve3DTypes.Line3DCurveType:
            continue
        p, q = e.startVertex.geometry, e.endVertex.geometry
        if abs(p.z * 10 - zt) < 0.01 and abs(q.z * 10 - zt) < 0.01:
            if xa0 - 0.01 <= min(p.x, q.x) * 10 and max(p.x, q.x) * 10 <= xa1 + 0.01 and max(abs(p.y), abs(q.y)) * 10 <= ya + 0.01:
                edges.append(e)
    coll = adsk.core.ObjectCollection.create()
    for e in edges:
        coll.add(e)
    ci = comp.features.chamferFeatures.createInput2()
    ci.chamferEdgeSets.addEqualDistanceChamferEdgeSet(coll, VI('1.2 mm'), True)
    comp.features.chamferFeatures.add(ci).name = 'Posneto okno'

    # bosses: from the hole out to the side wall, 3.8 mm towards the LCD and 4 mm towards the board end
    hw = ev('nx_wall')
    y_wall = ev(CASE_Y) - hw + 0.5
    holes = []
    for x, y in nx_holes():
        hx, hy = ev('%s + %s' % (NX_CX, x)), ev(y)
        sx, sy = (1 if ev(x) > 0 else -1), (1 if hy > 0 else -1)
        holes.append((hx, hy, sx, sy))
    s = Sketch(comp, z_i, 'Stebricki')
    for hx, hy, sx, sy in holes:
        xa, xb = hx - sx * 3.8, hx + sx * 4.0
        ya, yb = hy - sy * 4.0, sy * y_wall
        s.rect({'x': mm(min(xa, xb)), 'y': mm(min(ya, yb))}, {'x': mm(max(xa, xb)), 'y': mm(max(ya, yb))})
    extrude(comp, s.profiles(), JOIN, '%s - %s' % (NX_ZI, NX_ZF), NEG, 'Stebricki', body)
    s = Sketch(comp, z_f, 'Luknje')
    for x, y in nx_holes():
        s.circle({'x': '%s + %s' % (NX_CX, x), 'y': y}, 'm3_d')
    extrude(comp, s.profiles(), CUT, '%s - %s + 1.3 mm' % (NX_ZI, NX_ZF), POS, 'Luknje', body)
    # nut slots: 2.8 mm of boss between the board and the nut, slot open through the side wall
    s = Sketch(comp, plane(comp, 'xy', NX_ZI + ' - 1.3 mm', 'Utori za matice'), 'Utori za matice')
    hn = ev('nut_s') / 2
    yo = ev(CASE_Y) + 1.0
    for hx, hy, sx, sy in holes:
        ya, yb = hy - sy * hn, sy * yo
        s.rect({'x': mm(hx - hn), 'y': mm(min(ya, yb))}, {'x': mm(hx + hn), 'y': mm(max(ya, yb))})
    extrude(comp, s.profiles(), CUT, 'nut_h', POS, 'Utori za matice', body)

    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('nextion spredaj', body)
