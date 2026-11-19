"""Foot for the Nextion case (print two): a block with a slanted slot that holds the lower edge of the closed case at
nx_tilt from the horizontal; the low front lip covers only 4 mm of the case front. Printed on its side (the flat
X face on the bed), then no overhangs."""


def build():
    comp, occ = component('Nextion nogica')
    th = units.evaluateExpression('nx_tilt', 'deg')  # radians
    t = ev(NX_ZT) + 0.0                               # case thickness
    w = t + 0.6
    c, s_ = math.cos(th), math.sin(th)
    ay, az = 8.0, 3.0 + w * c                        # front-bottom corner of the slot
    by, bz = ay + w * s_, az - w * c                 # back-bottom corner
    h_lip = az + 4.0 * s_
    h_top = az + 20.0
    y_end = by + (h_top - bz) * c / s_ + 9.0
    y_mid = (ay + (h_top - az) * c / s_ + by + (h_lip - bz) * c / s_) / 2
    y0 = -40.0                                       # placement next to the case (world Y)

    pl = plane(comp, 'yz', '330 mm', 'Nogica')
    sk = Sketch(comp, pl, 'Profil')
    sk.dims = False
    sk.poly([{'y': y0, 'z': 0.0}, {'y': y0 + y_end, 'z': 0.0}, {'y': y0 + y_end, 'z': h_top},
             {'y': y0 + y_mid, 'z': h_top}, {'y': y0 + y_mid, 'z': h_lip}, {'y': y0, 'z': h_lip}])
    body = extrude(comp, sk.profiles(), NEW, '20 mm', POS, 'Nogica').bodies.item(0)
    body.name = 'Nextion nogica'
    sk = Sketch(comp, pl, 'Reza')
    sk.dims = False
    d = 60.0
    sk.poly([{'y': y0 + ay, 'z': az}, {'y': y0 + by, 'z': bz}, {'y': y0 + by + d * c, 'z': bz + d * s_},
             {'y': y0 + ay + d * c, 'z': az + d * s_}])
    extrude(comp, sk.profiles(), CUT, '20 mm', POS, 'Reza', body)
    for k in comp.sketches:
        k.isLightBulbOn = False
    print('nogica: case %.1f mm thick, tilt %.0f deg, slot bottom %.1f..%.1f mm' % (t, math.degrees(th), bz, az))
    report('nextion nogica', body)
