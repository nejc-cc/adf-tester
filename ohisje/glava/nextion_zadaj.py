"""Nextion case, back: box with four bosses; 4 x M3 x 20 from the back (counterbored) through the bosses and the
board into the short heat-set inserts in the front. U-notch in the connector end wall for the cable (lay the cable in, then close
the case). Printed back face down."""


def build():
    comp, occ = component('Nextion zadaj')
    z_2 = plane(comp, 'xy', '2 mm', 'Dno znotraj')
    s = Sketch(comp, comp.xYConstructionPlane, 'Obris')
    case_outline(s, '0 mm')
    body = extrude(comp, s.profiles(), NEW, NX_ZB, POS, 'Skatla').bodies.item(0)
    body.name = 'Nextion zadaj'
    fillet_edges(comp, vertical_edges_at(body, case_corners()), '4 mm', 'Zaobljeni robovi')
    s = Sketch(comp, z_2, 'Notranjost')
    case_outline(s, 'nx_wall')
    extrude(comp, s.profiles(), CUT, 'nx_back', POS, 'Notranjost', body)

    s = Sketch(comp, z_2, 'Stebricki')
    for x, y in nx_holes():
        s.circle({'x': '%s + %s' % (NX_CX, x), 'y': y}, '8 mm')
    extrude(comp, s.profiles(), JOIN, 'nx_back', POS, 'Stebricki', body)
    s = Sketch(comp, comp.xYConstructionPlane, 'Luknje')
    for x, y in nx_holes():
        s.circle({'x': '%s + %s' % (NX_CX, x), 'y': y}, 'm3_d')
    extrude(comp, s.profiles(), CUT, NX_ZB, POS, 'Luknje', body)
    s = Sketch(comp, comp.xYConstructionPlane, 'Ugrezi')
    for x, y in nx_holes():
        s.circle({'x': '%s + %s' % (NX_CX, x), 'y': y}, 'cb_d')
    # M3 x 20: under the head 2 + nx_back + 1.6 - depth, 5 mm into the front (through the 3 mm insert)
    extrude(comp, s.profiles(), CUT, '2 mm + nx_back + 1.6 mm + 5 mm - 20 mm', POS, 'Ugrezi', body)

    pl = plane(comp, 'yz', CASE_X0, 'Konec s konektorjem')
    s = Sketch(comp, pl, 'Izrez za kabel')
    s.rect({'y': '-3.5 mm', 'z': NX_ZB + ' - 7 mm'}, {'y': '3.5 mm', 'z': NX_ZB + ' + 1 mm'})
    extrude(comp, s.profiles(), CUT, 'nx_wall + 1 mm', POS, 'Izrez za kabel', body)

    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('nextion zadaj', body)
