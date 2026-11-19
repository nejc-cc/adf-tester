"""Shelf: a slice of the head between the lower head and the dome. Carries the sled between two dovetail rails (the
45 deg undersides hold the sled floor down, so the sled stays level when it sticks out of the face), a long slot
for the tower of the lead screw carriage, a slot at the back through which the lock plate of the lead screw drops
into the back boss, two cable holes, and two blocks that hold the dome (one M3 x 10 at each temple through the dome
into an M3 nut dropped into a slot from the top of the block) and four short lips on the diagonals that key the
dome rim. Screwed onto the four bosses of the lower head. Printed flat."""
import math


def rails_y(x_abs):
    """Front and back end (Y) of a rail at |X| = x_abs: 1 mm inside the dome cavity at the shelf top."""
    y = head_half_y(Z_SHELF_TOP, x_abs, ev('wall')) - 1.0
    return -y, y


def dome_block_x():
    """|X| of the outer face of the dome screw blocks: 0.5 mm inside the dome cavity at Y = 0."""
    a, b = head_axes(Z_SHELF_TOP, ev('wall'))
    return b - 0.5


CABLE_HOLES = [(-62.0, -50.0, 8.0, 38.0), (50.0, 62.0, 8.0, 38.0)]  # x0, x1, y0, y1
LIP_T = (50.0, 60.0)  # ellipse angle of the dome lips (deg from the X axis): clear of the screw heads (40 deg) and of
                      # the sled and rails (|x| < 37 mm)


def dome_lips(comp, body, z_top):
    """Four short lips (2 mm thick, dome_lip high) on the diagonals of the shelf, just inside the dome rim: the dome
    sits over them and cannot shift or rock. The linear section interpolation of head_axes is ~0.5 mm inside the
    lofted wall here, so 'wall - 0.1 mm' leaves ~0.35 mm at the rim (measured in Fusion)."""
    a1, b1 = head_axes(Z_SHELF_TOP, ev('wall') - 0.1)
    a2, b2 = a1 - 2.0, b1 - 2.0
    ts = [math.radians(LIP_T[0] + (LIP_T[1] - LIP_T[0]) * i / 5.0) for i in range(6)]
    s = Sketch(comp, z_top, 'Robovi za kupolo')
    for qx in (1, -1):
        for qy in (1, -1):
            outer = [{'x': qx * b1 * math.cos(t), 'y': qy * a1 * math.sin(t)} for t in ts]
            inner = [{'x': qx * b2 * math.cos(t), 'y': qy * a2 * math.sin(t)} for t in reversed(ts)]
            s.poly(outer + inner)
    extrude(comp, s.profiles(), JOIN, 'dome_lip', POS, 'Robovi za kupolo', body)


def build():
    comp, occ = component('Polica')
    outer = head_solid(comp, '0 mm', 'Zunaj')
    z_bot = plane(comp, 'xy', Z_SHELF_BOT, 'Polica spodaj')
    z_top = plane(comp, 'xy', Z_SHELF_TOP, 'Polica zgoraj')
    body = split_keep(comp, outer, z_bot, True, 'Odrez spodaj')
    body = split_keep(comp, body, z_top, False, 'Odrez zgoraj')
    body.name = 'Polica'

    s = Sketch(comp, z_top, 'Luknje za vijake')
    for x, y in shelf_screws():
        s.circle({'x': mm(x), 'y': mm(y)}, 'm3_d')
    extrude(comp, s.profiles(), CUT, 'shelf_t + 1 mm', NEG, 'Luknje za vijake', body)

    # slot for the carriage tower over the whole travel, slot for the lock plate behind the retracted sled
    s = Sketch(comp, z_top, 'Reze za vreteno')
    s.rect({'x': '-(5 mm + slide)', 'y': '%s - travel - %s/2 - 0.5 mm' % (Y_LINK0, CAR_L)},
           {'x': '5 mm + slide', 'y': '%s + %s/2 + 0.5 mm' % (Y_LINK0, CAR_L)})
    s.rect({'x': '-(10 mm + slide)', 'y': Y_LOCK + ' - (1 mm + slide)'},
           {'x': '10 mm + slide', 'y': Y_LOCK + ' + (1 mm + slide)'})
    extrude(comp, s.profiles(), CUT, 'shelf_t + 1 mm', NEG, 'Reze za vreteno', body)
    if ev(Y_LOCK) - 1 - ev('slide') < ev(Y_EDGE0) + ev(TRAY_BACK) + 0.5:
        print('  WARNING: the lock plate slot lies under the retracted sled')

    s = Sketch(comp, z_top, 'Luknje za kable')
    for x0, x1, y0, y1 in CABLE_HOLES:
        for x, y in ((x0, y0), (x1, y0), (x0, y1), (x1, y1)):
            if inside_head(Z_SHELF_TOP, x, y, ev('wall') + 3) > 1:
                print('  WARNING: cable hole corner (%.0f, %.0f) closer than 3 mm to the dome wall' % (x, y))
        s.rect({'x': mm(x0), 'y': mm(y0)}, {'x': mm(x1), 'y': mm(y1)})
    extrude(comp, s.profiles(), CUT, 'shelf_t + 1 mm', NEG, 'Luknje za kable', body)

    # rails: dovetail over the sled floor edges (section in lib.dovetail_rail_uz), the whole cavity length; the sled
    # is slid in from the front end
    z0 = ev(Z_SHELF_TOP)
    for x_edge, inward, tag in ((ev(X_TRAY_L), 1, 'levo'), (ev(X_TRAY_R), -1, 'desno')):
        yf, yb = rails_y(abs(x_edge) + ev('rail_cl') + ev('rail_w'))
        s = Sketch(comp, plane(comp, 'xz', mm(yf), 'Vodilo %s spredaj' % tag), 'Vodilo %s' % tag)
        s.dims = False
        dovetail_poly(s, dovetail_rail_uz(), x_edge, inward, z0)
        extrude(comp, s.profiles(), JOIN, mm(yb - yf), POS, 'Vodilo %s' % tag, body)

    # dome screw blocks: horizontal hole (the dome is held by M3 x 10 through its wall) and a nut slot from the top,
    # 3 mm inside the outer face of the block
    xb = dome_block_x()
    s = Sketch(comp, z_top, 'Bloka za kupolo')
    s.rect({'x': mm(-xb), 'y': '-5 mm'}, {'x': mm(-xb + 11), 'y': '5 mm'})
    s.rect({'x': mm(xb - 11), 'y': '-5 mm'}, {'x': mm(xb), 'y': '5 mm'})
    extrude(comp, s.profiles(), JOIN, '10 mm', POS, 'Bloka za kupolo', body)
    for sx, d in ((1, NEG), (-1, POS)):
        pl = plane(comp, 'yz', mm(sx * xb), 'Blok %s' % ('desno' if sx > 0 else 'levo'))
        s = Sketch(comp, pl, 'Luknja kupole %s' % ('desno' if sx > 0 else 'levo'))
        s.circle({'y': '0 mm', 'z': Z_SHELF_TOP + ' + 5 mm'}, 'm3_d')
        extrude(comp, s.profiles(), CUT, '9 mm', d, 'Luknja kupole', body)
    s = Sketch(comp, z_top, 'Utora za matici kupole')
    for sx in (1, -1):
        xa, xc = sx * (xb - 3.0), sx * (xb - 3.0 - ev('nut_h'))
        s.rect({'x': mm(min(xa, xc)), 'y': '-nut_s/2'}, {'x': mm(max(xa, xc)), 'y': 'nut_s/2'})
    extrude(comp, s.profiles(), CUT, '6 mm + nut_s/2', POS, 'Utora za matici kupole', body, start='5 mm - nut_s/2')
    dome_lips(comp, body, z_top)

    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('polica', body)
