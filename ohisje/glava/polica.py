"""Shelf: a slice of the head between the lower head and the dome. Carries the sled between two rails, the clamp
hole for the sled knob, two cable holes, and two blocks that hold the dome (one M3 x 10 at each temple through the
dome into an M3 nut dropped into a slot from the top of the block). Screwed onto the four bosses of the lower head.
Printed flat."""


def rails_y(x_abs):
    """Front and back end (Y) of a rail at |X| = x_abs: 1 mm inside the dome cavity at the shelf top."""
    y = head_half_y(Z_SHELF_TOP, x_abs, ev('wall')) - 1.0
    return -y, y


def dome_block_x():
    """|X| of the outer face of the dome screw blocks: 0.5 mm inside the dome cavity at Y = 0."""
    a, b = head_axes(Z_SHELF_TOP, ev('wall'))
    return b - 0.5


CABLE_HOLES = [(-62.0, -50.0, 8.0, 38.0), (50.0, 62.0, 8.0, 38.0)]  # x0, x1, y0, y1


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
    s.circle({'x': '0 mm', 'y': '-clamp_y'}, 'm3_d')
    extrude(comp, s.profiles(), CUT, 'shelf_t + 1 mm', NEG, 'Luknje za vijake', body)

    s = Sketch(comp, z_top, 'Luknje za kable')
    for x0, x1, y0, y1 in CABLE_HOLES:
        for x, y in ((x0, y0), (x1, y0), (x0, y1), (x1, y1)):
            if inside_head(Z_SHELF_TOP, x, y, ev('wall') + 3) > 1:
                print('  WARNING: cable hole corner (%.0f, %.0f) closer than 3 mm to the dome wall' % (x, y))
        s.rect({'x': mm(x0), 'y': mm(y0)}, {'x': mm(x1), 'y': mm(y1)})
    extrude(comp, s.profiles(), CUT, 'shelf_t + 1 mm', NEG, 'Luknje za kable', body)

    # rails
    xl0 = ev(X_TRAY_L) - ev('slide') - ev('rail_w')
    xr1 = ev(X_TRAY_R) + ev('slide') + ev('rail_w')
    s = Sketch(comp, z_top, 'Vodila')
    yf, yb = rails_y(abs(xl0))
    s.rect({'x': '%s - slide - rail_w' % X_TRAY_L, 'y': mm(yf)}, {'x': '%s - slide' % X_TRAY_L, 'y': mm(yb)})
    yf, yb = rails_y(abs(xr1))
    s.rect({'x': '%s + slide' % X_TRAY_R, 'y': mm(yf)}, {'x': '%s + slide + rail_w' % X_TRAY_R, 'y': mm(yb)})
    extrude(comp, s.profiles(), JOIN, 'rail_h', POS, 'Vodila', body)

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

    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('polica', body)
