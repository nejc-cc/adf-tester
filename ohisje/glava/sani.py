"""Sled: tray that carries the board on five standoffs (H1..H5, M3 x 10 from the top into M3 nuts in pockets on the
underside of the floor) and slides on the shelf between the rails, up to `travel` out of the face. The side edges of
the floor are dovetails (vertical rail_land, then 45 deg in) under the rails, so the sled is slid in from the front
of the shelf and stays level when it sticks out of the face. The front corners of the floor are cut off beside the
nose (2 mm clear of the front standoffs), so only the nose reaches towards the inner lens. In front of the
board edge the lower half of the nose: a chamber around the BPW21 can with grooves for its two leads, an aperture
in front of the window and two M3 nuts for the nose cap, pushed into slots from the sides of the nose. A slot with
a channel along the middle of the floor takes the head of the M3 x 10 that screws the sled onto the tower of the
lead screw carriage under the shelf. All nut slots and pockets take hex or square M3 nuts. Printed flat, bottom
down."""

Z_PART = '(eye_z - bpw_z + 0.45 mm)'                     # top of the leads lying on the board = nose parting plane
NOSE_MID = '(%s - (%s + 0.5 mm)/2)' % (Y_EDGE, NOSE_L)   # Y of the nose cap screws
Y_CHAMBER = '(%s - bpw_gap + 1 mm)' % Y_EDGE             # back of the BPW21 chamber
Y_WINDOW = '(%s - bpw_gap - bpw_len - 0.8 mm)' % Y_EDGE  # front of the chamber (0.8 mm in front of the window)
SO_D = 7.0       # standoff diameter
CORNER_CL = 2.0  # floor kept around the front standoffs where the front corners are cut off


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

    s = Sketch(comp, z_part, 'Luknji pokrovcka')
    for sx in ('-', ''):
        s.circle({'x': sx + '(nose_w/2 - 3.5 mm)', 'y': NOSE_MID}, 'm3_d')
    extrude(comp, s.profiles(), CUT, '8 mm', NEG, 'Luknji pokrovcka', body)
    # nut slots 2 mm under the parting plane, open to the side faces of the nose
    s = Sketch(comp, plane(comp, 'xy', Z_PART + ' - 2 mm - nut_h', 'Utora pokrovcka'), 'Utora pokrovcka')
    for sx in ('-', ''):
        s.rect({'x': sx + '(nose_w/2 - 3.5 mm - nut_s/2)', 'y': NOSE_MID + ' - nut_s/2'},
               {'x': sx + '(nose_w/2 + 1 mm)', 'y': NOSE_MID + ' + nut_s/2'})
    extrude(comp, s.profiles(), CUT, 'nut_h', POS, 'Utora pokrovcka', body)

    s = Sketch(comp, z_floor, 'Distancniki')
    for h in ('H1', 'H2', 'H3', 'H4', 'H5'):
        x, y = HOLES[h]
        s.circle({'x': x, 'y': '%s + %s' % (Y_EDGE, y)}, mm(SO_D))
    extrude(comp, s.profiles(), JOIN, 'so_h', POS, 'Distancniki', body)
    s = Sketch(comp, z_pcb, 'Luknje distancnikov')
    for h in ('H1', 'H2', 'H3', 'H4', 'H5'):
        x, y = HOLES[h]
        s.circle({'x': x, 'y': '%s + %s' % (Y_EDGE, y)}, 'm3_d')
    extrude(comp, s.profiles(), CUT, 'so_h + tray_t', NEG, 'Luknje distancnikov', body)
    # nut pockets on the underside (square, so hex nuts fit and cannot turn either); M3 x 10 ends inside the floor
    s = Sketch(comp, z_tray, 'Zepi za matice')
    for h in ('H1', 'H2', 'H3', 'H4', 'H5'):
        x, y = HOLES[h]
        s.rect({'x': '%s - nut_s/2' % x, 'y': '%s + %s - nut_s/2' % (Y_EDGE, y)},
               {'x': '%s + nut_s/2' % x, 'y': '%s + %s + nut_s/2' % (Y_EDGE, y)})
    extrude(comp, s.profiles(), CUT, 'nut_h', POS, 'Zepi za matice', body)

    # link to the carriage: slot through the floor and a channel for the screw head (any place along the channel)
    y0 = '-clamp_y - sled_pos'
    s = Sketch(comp, z_floor, 'Kanal za matico')
    s.rect({'x': '-nut_s/2', 'y': y0 + ' - nut_s/2'}, {'x': 'nut_s/2', 'y': y0 + ' + travel + nut_s/2'})
    extrude(comp, s.profiles(), CUT, 'nut_h - 0.2 mm', NEG, 'Kanal za matico', body)
    s = Sketch(comp, z_floor, 'Reza za vijak')
    s.rect({'x': '-m3_d/2', 'y': y0 + ' - m3_d/2'}, {'x': 'm3_d/2', 'y': y0 + ' + travel + m3_d/2'})
    extrude(comp, s.profiles(), CUT, 'tray_t + 1 mm', NEG, 'Reza za vijak', body)

    # dovetail edges along both sides of the floor (the shelf rails reach over them, lib.dovetail_rail_uz)
    s = Sketch(comp, plane(comp, 'xz', '%s - %s - 1 mm' % (Y_EDGE, NOSE_L), 'Sani spredaj'), 'Lastovicji rep')
    s.dims = False
    z0 = ev(Z_SHELF_TOP)
    dovetail_poly(s, dovetail_sled_cut_uz(), ev(X_TRAY_L), 1, z0)
    dovetail_poly(s, dovetail_sled_cut_uz(), ev(X_TRAY_R), -1, z0)
    extrude(comp, s.profiles(), CUT, '%s + %s + 2 mm' % (NOSE_L, TRAY_BACK), POS, 'Lastovicji rep', body)

    # front corners cut off beside the nose, so only the nose reaches towards the inner lens: a straight cut from the
    # front corner of the nose to the side edge, CORNER_CL clear of the front standoffs (H1 left, H2 right)
    front = ev(Y_EDGE) - ev(NOSE_L)
    s = Sketch(comp, z_tray, 'Prirezana vogala')
    s.dims = False
    for x_side, hole, sg in ((ev(X_TRAY_L), 'H1', -1), (ev(X_TRAY_R), 'H2', 1)):
        ax = sg * ev('nose_w') / 2
        px, py = ev(HOLES[hole][0]) - ax, ev(Y_EDGE) + ev(HOLES[hole][1]) - front
        dx = x_side - ax

        def clear(ly):  # distance of the standoff centre behind the cut line (A -> B at ly behind the front)
            return sg * (dx * py - ly * px) / math.hypot(dx, ly)

        lo, hi = 0.5, 60.0
        for _ in range(60):
            mid = (lo + hi) / 2
            lo, hi = (mid, hi) if clear(mid) > SO_D / 2 + CORNER_CL else (lo, mid)
        ly = lo
        n = math.hypot(dx, ly)
        ux, uy = dx / n, ly / n
        s.poly([{'x': ax - ux, 'y': front - uy}, {'x': x_side + ux, 'y': front + ly + uy},
                {'x': x_side + sg * 1.0, 'y': front - 1.0}])
        print('  front corner %s: cut to the side edge %.1f mm behind the nose front' % (hole, ly))
    extrude(comp, s.profiles(), CUT, 'tray_t + 0.5 mm', POS, 'Prirezana vogala', body)

    # clearance of the retracted sled to the dome wall (warning only)
    ye0 = ev(Y_EDGE0)
    for x in (ev(X_TRAY_L), ev(X_TRAY_R)):
        k = inside_head(Z_SHELF_TOP, x, ye0 + ev(TRAY_BACK), ev('wall'))
        if k > 0.97:
            print('  WARNING: retracted sled corner x %.1f near the dome wall (%.3f)' % (x, k))

    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('sani', body)
