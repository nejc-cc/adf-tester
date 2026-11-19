"""Dome: the head from the shelf up, with the band zone for the helmet headgear. Open at the bottom; a notch in the
face lets the sled with the board slide out towards the ADF. Held on the shelf by one M3 x 10 at each temple.
Printed rim down; the flat crown needs tree supports inside (removed through the open bottom)."""


def build():
    comp, occ = component('Kupola')
    outer = head_solid(comp, '0 mm', 'Zunaj')
    outer.name = 'Kupola'
    inner = head_solid(comp, 'wall', 'Znotraj')
    combine(comp, outer, [inner], CUT, 'Votla glava')
    z_top = plane(comp, 'xy', Z_SHELF_TOP, 'Polica zgoraj')
    body = split_keep(comp, outer, z_top, True, 'Odrez pod robom')

    s = Sketch(comp, comp.xZConstructionPlane, 'Izrez v obrazu')
    s.rect({'x': '%s - 2 mm' % X_TRAY_L, 'z': Z_SHELF_TOP + ' - 1 mm'}, {'x': '%s + 2 mm' % X_TRAY_R, 'z': 'eye_z + notch_up'})
    extrude(comp, s.profiles(), CUT, 'all', NEG, 'Izrez v obrazu', body)

    s = Sketch(comp, comp.yZConstructionPlane, 'Vijaka na sencih')
    s.circle({'y': '0 mm', 'z': Z_SHELF_TOP + ' + 5 mm'}, 'm3_d')
    sym_extrude(comp, s.profiles(), CUT, '400 mm', 'Vijaka na sencih', body)

    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('kupola', body)
