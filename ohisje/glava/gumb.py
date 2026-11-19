"""Clamp knob under the shelf (reached through the mouth): holds the head of an M3 x 12 that goes up through the
shelf and the slot in the sled into a square nut in the sled's channel. Press or glue the screw head into the
pocket. Printed with the flat top (screw side) on the bed."""


def build():
    comp, occ = component('Gumb')
    z_top = plane(comp, 'xy', Z_SHELF_BOT, 'Polica spodaj')
    s = Sketch(comp, z_top, 'Gumb')
    s.circle({'x': '0 mm', 'y': '-clamp_y'}, '18 mm')
    body = extrude(comp, s.profiles(), NEW, '8 mm', NEG, 'Gumb').bodies.item(0)
    body.name = 'Gumb'

    s = Sketch(comp, z_top, 'Narebrenje')
    s.dims = False
    yc = -ev('clamp_y')
    for k in range(10):
        t = 2 * math.pi * k / 10
        s.circle({'x': 9.6 * math.cos(t), 'y': yc + 9.6 * math.sin(t)}, '4 mm')
    extrude(comp, s.profiles(), CUT, '8 mm', NEG, 'Narebrenje', body)

    s = Sketch(comp, z_top, 'Vijak')
    s.circle({'x': '0 mm', 'y': '-clamp_y'}, 'm3_d')
    extrude(comp, s.profiles(), CUT, '8 mm', NEG, 'Vijak', body)
    z_bot = plane(comp, 'xy', Z_SHELF_BOT + ' - 8 mm', 'Gumb spodaj')
    s = Sketch(comp, z_bot, 'Glava vijaka')
    s.circle({'x': '0 mm', 'y': '-clamp_y'}, '5.6 mm')
    extrude(comp, s.profiles(), CUT, '3.4 mm', POS, 'Glava vijaka', body)

    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('gumb', body)
