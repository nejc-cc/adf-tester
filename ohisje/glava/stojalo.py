"""Stand for the LED plate: foot with two long slots (M3 into the base plate, the stand slides +/- sfoot_slot/2
towards the helmet) and a post left of the plate with a vertical slot: one M3 x 20 with a washer into the insert
in the plate tab sets the height (eye level +/- post_adj). The rib on the tab rides in the same slot and keeps the
plate vertical; the slot runs TAB_HZ further at both ends for it. A gusset behind the post (away from the helmet).
Printed upright, foot on the bed, with a brim."""


def build():
    comp, occ = component('Stojalo LED')
    s = Sketch(comp, comp.xYConstructionPlane, 'Noga')
    s.rect({'x': X_POST + ' - sfoot_w/2', 'y': Y_POST + ' - sfoot_l/2'}, {'x': X_POST + ' + sfoot_w/2', 'y': Y_POST + ' + sfoot_l/2'})
    body = extrude(comp, s.profiles(), NEW, 'sfoot_t', POS, 'Noga').bodies.item(0)
    body.name = 'Stojalo LED'
    s = Sketch(comp, comp.xYConstructionPlane, 'Steber')
    s.rect({'x': X_POST + ' - post_w/2', 'y': Y_POST + ' - post_d/2'}, {'x': X_POST + ' + post_w/2', 'y': Y_POST + ' + post_d/2'})
    extrude(comp, s.profiles(), JOIN, 'eye_z + post_adj + %s + 12 mm' % TAB_HZ, POS, 'Steber', body)

    # gusset behind the post (away from the helmet)
    pl = plane(comp, 'yz', X_POST, 'Sredina stebra')
    s = Sketch(comp, pl, 'Opornik')
    s.poly([{'y': Y_POST + ' - post_d/2 + 1 mm', 'z': 'sfoot_t - 1 mm'},
            {'y': Y_POST + ' - sfoot_l/2 + 2 mm', 'z': 'sfoot_t - 1 mm'},
            {'y': Y_POST + ' - post_d/2 + 1 mm', 'z': 'sfoot_t + 90 mm'}])
    sym_extrude(comp, s.profiles(), JOIN, '6 mm', 'Opornik', body)

    s = Sketch(comp, comp.xYConstructionPlane, 'Reze v nogi')
    for sx in ('-', '+'):
        x = '%s %s 15 mm' % (X_POST, sx)
        s.rect({'x': x + ' - m3_d/2', 'y': Y_POST + ' - sfoot_slot/2'}, {'x': x + ' + m3_d/2', 'y': Y_POST + ' + sfoot_slot/2'})
    extrude(comp, s.profiles(), CUT, 'sfoot_t + 1 mm', POS, 'Reze v nogi', body)

    s = Sketch(comp, pl, 'Reza v stebru')
    s.rect({'y': Y_POST + ' - m3_d/2', 'z': 'eye_z - post_adj - %s - m3_d/2' % TAB_HZ},
           {'y': Y_POST + ' + m3_d/2', 'z': 'eye_z + post_adj + %s + m3_d/2' % TAB_HZ})
    sym_extrude(comp, s.profiles(), CUT, 'post_w + 2 mm', 'Reza v stebru', body)

    xp, yp = ev(X_POST), ev(Y_POST)
    fw, fl = ev('sfoot_w/2'), ev('sfoot_l/2')
    fillet_edges(comp, vertical_edges_at(body, [(xp - fw, yp - fl), (xp + fw, yp - fl), (xp - fw, yp + fl), (xp + fw, yp + fl)]),
                 '8 mm', 'Zaobljena noga')
    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('stojalo LED', body)
