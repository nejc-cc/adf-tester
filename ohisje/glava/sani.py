"""Sled: tray that carries the board on five standoffs with inserts (H1..H5, M3 x 10 from the top) and slides on the
shelf between the rails, up to `travel` out of the face. In front of the board edge the lower half of the nose:
a chamber around the BPW21 can with grooves for its two leads, an aperture in front of the window and two inserts
for the nose cap. A slot with a square-nut channel along the middle of the floor takes the clamp screw (knob
under the shelf, M3 x 12 into a square nut). Printed flat, bottom down."""

Z_PART = '(eye_z - bpw_z + 0.45 mm)'                     # top of the leads lying on the board = nose parting plane
NOSE_MID = '(%s - (%s + 0.5 mm)/2)' % (Y_EDGE, NOSE_L)   # Y of the nose cap screws
Y_CHAMBER = '(%s - bpw_gap + 1 mm)' % Y_EDGE             # back of the BPW21 chamber
Y_WINDOW = '(%s - bpw_gap - bpw_len - 0.8 mm)' % Y_EDGE  # front of the chamber (0.8 mm in front of the window)


def build():
    comp, occ = component('Sani')
    z_tray = plane(comp, 'xy', Z_SHELF_TOP, 'Dno sani')
    z_floor = plane(comp, 'xy', Z_TRAY_TOP, 'Dno sani zgoraj')
    z_part = plane(comp, 'xy', Z_PART, 'Delilna ravnina nosu')
    z_pcb = plane(comp, 'xy', Z_PCB_BOT, 'Tiskanina spodaj')

    s = Sketch(comp, z_tray, 'Dno')
    s.rect({'x': X_TRAY_L, 'y': '%s - %s' % (Y_EDGE, NOSE_L)}, {'x': X_TRAY_R, 'y': '%s + %s' % (Y_EDGE, TRAY_BACK)})
    body = extrude(comp, s.profiles(), NEW, 'tray_t', POS, 'Dno').bodies.item(0)
    body.name = 'Sani'

    s = Sketch(comp, z_tray, 'Nos spodaj')
    s.rect({'x': '-nose_w/2', 'y': '%s - %s' % (Y_EDGE, NOSE_L)}, {'x': 'nose_w/2', 'y': '%s - 0.5 mm' % Y_EDGE})
    extrude(comp, s.profiles(), JOIN, '(%s) - (%s)' % (Z_PART, Z_SHELF_TOP), POS, 'Nos spodaj', body)

    s = Sketch(comp, z_part, 'Utora za nozici')
    for sx in ('-', ''):
        s.rect({'x': '%slead_dx/2 - lead_w/2' % sx, 'y': '%s - bpw_gap + 0.5 mm' % Y_EDGE},
               {'x': '%slead_dx/2 + lead_w/2' % sx, 'y': '%s + 0.1 mm' % Y_EDGE})
    extrude(comp, s.profiles(), CUT, 'lead_g', NEG, 'Utora za nozici', body)

    pl = plane(comp, 'xz', Y_CHAMBER, 'Komora zadaj')
    s = Sketch(comp, pl, 'Komora BPW21')
    s.circle({'x': '0 mm', 'z': 'eye_z'}, 'nose_ch')
    extrude(comp, s.profiles(), CUT, 'bpw_len + 1.8 mm', NEG, 'Komora BPW21', body)
    pl = plane(comp, 'xz', Y_WINDOW, 'Pred oknom')
    s = Sketch(comp, pl, 'Odprtina pred oknom')
    s.circle({'x': '0 mm', 'z': 'eye_z'}, 'nose_ap')
    extrude(comp, s.profiles(), CUT, 'nose_front + 1 mm', NEG, 'Odprtina pred oknom', body)

    s = Sketch(comp, z_part, 'Vlozka pokrovcka')
    for sx in ('-', ''):
        s.circle({'x': sx + '(nose_w/2 - 3.5 mm)', 'y': NOSE_MID}, 'ins_d')
    extrude(comp, s.profiles(), CUT, 'ins_l + 1 mm', NEG, 'Vlozka pokrovcka', body)

    s = Sketch(comp, z_floor, 'Distancniki')
    for h in ('H1', 'H2', 'H3', 'H4', 'H5'):
        x, y = HOLES[h]
        s.circle({'x': x, 'y': '%s + %s' % (Y_EDGE, y)}, '7 mm')
    extrude(comp, s.profiles(), JOIN, 'so_h', POS, 'Distancniki', body)
    s = Sketch(comp, z_pcb, 'Vlozki distancnikov')
    for h in ('H1', 'H2', 'H3', 'H4', 'H5'):
        x, y = HOLES[h]
        s.circle({'x': x, 'y': '%s + %s' % (Y_EDGE, y)}, 'ins_d')
    extrude(comp, s.profiles(), CUT, 'so_h + tray_t', NEG, 'Vlozki distancnikov', body)

    # clamp: slot through the floor and a channel for the square nut, over the whole travel
    y0 = '-clamp_y - sled_pos'
    s = Sketch(comp, z_floor, 'Kanal za matico')
    s.rect({'x': '-nut_s/2', 'y': y0 + ' - nut_s/2'}, {'x': 'nut_s/2', 'y': y0 + ' + travel + nut_s/2'})
    extrude(comp, s.profiles(), CUT, 'nut_h - 0.2 mm', NEG, 'Kanal za matico', body)
    s = Sketch(comp, z_floor, 'Reza za vijak')
    s.rect({'x': '-m3_d/2', 'y': y0 + ' - m3_d/2'}, {'x': 'm3_d/2', 'y': y0 + ' + travel + m3_d/2'})
    extrude(comp, s.profiles(), CUT, 'tray_t + 1 mm', NEG, 'Reza za vijak', body)

    # clearance of the retracted sled to the dome wall (warning only)
    ye0 = ev(Y_EDGE0)
    for x in (ev(X_TRAY_L), ev(X_TRAY_R)):
        k = inside_head(Z_SHELF_TOP, x, ye0 + ev(TRAY_BACK), ev('wall'))
        if k > 0.97:
            print('  WARNING: retracted sled corner x %.1f near the dome wall (%.3f)' % (x, k))

    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('sani', body)
