"""Nose cap: upper half of the light-tight chamber around the BPW21, screwed onto the front of the sled with two
M3 x 10 into nuts in the sled; clamps the two leads in their grooves. A foam ring (EVA, ~28 x 22 mm, hole 8 mm) is glued
on the front face of the nose (cap + sled) and touches the inner ADF lens. Printed with the flat bottom on the bed."""

Z_PART = '(eye_z - bpw_z + 0.45 mm)'
NOSE_MID = '(%s - (%s + 0.5 mm)/2)' % (Y_EDGE, NOSE_L)
Y_CHAMBER = '(%s - bpw_gap + 1 mm)' % Y_EDGE
Y_WINDOW = '(%s - bpw_gap - bpw_len - 0.8 mm)' % Y_EDGE


def build():
    comp, occ = component('Nos')
    z_part = plane(comp, 'xy', Z_PART, 'Delilna ravnina nosu')
    z_top = plane(comp, 'xy', 'eye_z + nose_up', 'Nos zgoraj')

    s = Sketch(comp, z_part, 'Pokrovcek')
    s.rect({'x': '-nose_w/2', 'y': '%s - %s' % (Y_EDGE, NOSE_L)}, {'x': 'nose_w/2', 'y': '%s - 0.5 mm' % Y_EDGE})
    body = extrude(comp, s.profiles(), NEW, '(eye_z + nose_up) - (%s)' % Z_PART, POS, 'Pokrovcek').bodies.item(0)
    body.name = 'Nos'

    pl = plane(comp, 'xz', Y_CHAMBER, 'Komora zadaj')
    s = Sketch(comp, pl, 'Komora BPW21')
    s.circle({'x': '0 mm', 'z': 'eye_z'}, 'nose_ch')
    extrude(comp, s.profiles(), CUT, 'bpw_len + 1.8 mm', NEG, 'Komora BPW21', body)
    pl = plane(comp, 'xz', Y_WINDOW, 'Pred oknom')
    s = Sketch(comp, pl, 'Odprtina pred oknom')
    s.circle({'x': '0 mm', 'z': 'eye_z'}, 'nose_ap')
    extrude(comp, s.profiles(), CUT, 'nose_front + 1 mm', NEG, 'Odprtina pred oknom', body)

    s = Sketch(comp, z_top, 'Vijaka')
    for sx in ('-', ''):
        s.circle({'x': sx + '(nose_w/2 - 3.5 mm)', 'y': NOSE_MID}, 'm3_d')
    extrude(comp, s.profiles(), CUT, 'nose_up + 2 mm', NEG, 'Vijaka', body)
    s = Sketch(comp, z_top, 'Ugreza')
    for sx in ('-', ''):
        s.circle({'x': sx + '(nose_w/2 - 3.5 mm)', 'y': NOSE_MID}, 'cb_d')
    # 4 mm stays under the screw heads: M3 x 10 = 4 mm cap + 6 mm into the sled (nut 2..4.6 mm down)
    extrude(comp, s.profiles(), CUT, '(eye_z + nose_up) - (%s) - 4 mm' % Z_PART, NEG, 'Ugreza', body)

    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('nos', body)
