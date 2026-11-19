"""LED plate in front of the helmet. The white LED board (13 x 14 mm) sits in a pocket at the back, its lens looks
through a tube (Ø16, 25 mm) that ends with a foam ring on the outer ADF lens, so the white light reaches only the
viewing window, not the arc sensors. The two IR LEDs (5 mm, 32.5 mm apart) go in from the back (flange in a
counterbore) and point straight at the cassette, past the tube. A tab on the left side with a horizontal insert
takes the M3 x 20 through the slot of the stand post (height and tilt). Printed with the back face on the bed."""


def build():
    comp, occ = component('Ploscica LED')
    y_front = plane(comp, 'xz', LED_Y, 'Ploscica spredaj')
    y_back = plane(comp, 'xz', LED_Y + ' - lp_t', 'Ploscica zadaj')
    y_tube = plane(comp, 'xz', LED_Y + ' + tube_l', 'Konec cevke')

    s = Sketch(comp, y_front, 'Ploscica')
    s.rect({'x': '-lp_w/2', 'z': LED_Z + ' - lp_h/2'}, {'x': 'lp_w/2', 'z': LED_Z + ' + lp_h/2'})
    body = extrude(comp, s.profiles(), NEW, 'lp_t', NEG, 'Ploscica').bodies.item(0)
    body.name = 'Ploscica LED'
    s = Sketch(comp, y_front, 'Jezicek')
    s.rect({'x': X_TAB, 'z': LED_Z + ' - 10 mm'}, {'x': '-lp_w/2 + 1 mm', 'z': LED_Z + ' + 10 mm'})
    extrude(comp, s.profiles(), JOIN, 'lp_t', NEG, 'Jezicek', body)
    s = Sketch(comp, y_front, 'Cevka')
    s.circle({'x': '0 mm', 'z': LED_Z}, 'tube_od')
    extrude(comp, s.profiles(), JOIN, 'tube_l', POS, 'Cevka', body)

    s = Sketch(comp, y_tube, 'Odprtina cevke')
    s.circle({'x': '0 mm', 'z': LED_Z}, 'tube_id')
    extrude(comp, s.profiles(), CUT, 'tube_l + lp_t + 1 mm', NEG, 'Odprtina cevke', body)

    s = Sketch(comp, y_back, 'Zep za belo LED')
    s.rect({'x': '-(wl_a/2 + 0.2 mm)', 'z': LED_Z + ' - (wl_b/2 + 0.2 mm)'},
           {'x': 'wl_a/2 + 0.2 mm', 'z': LED_Z + ' + (wl_b/2 + 0.2 mm)'})
    extrude(comp, s.profiles(), CUT, 'wl_t + 3 mm', POS, 'Zep za belo LED', body)
    s = Sketch(comp, y_back, 'Kanal za kabel')
    s.rect({'x': '-3 mm', 'z': LED_Z + ' - lp_h/2 - 1 mm'}, {'x': '3 mm', 'z': LED_Z + ' - wl_b/2'})
    extrude(comp, s.profiles(), CUT, '3 mm', POS, 'Kanal za kabel', body)
    s = Sketch(comp, y_back, 'Vlozka pokrovcka')
    for sx in ('-', ''):
        s.circle({'x': sx + '10 mm', 'z': LED_Z}, 'ins_d')
    extrude(comp, s.profiles(), CUT, 'ins_l + 1 mm', POS, 'Vlozka pokrovcka', body)  # M3 x 10 through the 3 mm cover

    s = Sketch(comp, y_back, 'IR LED')
    for sx in ('-', ''):
        s.circle({'x': sx + 'ir_dx/2', 'z': LED_Z}, 'ir_d')
    extrude(comp, s.profiles(), CUT, 'lp_t + 1 mm', POS, 'IR LED', body)
    s = Sketch(comp, y_back, 'Prirobnici IR')
    for sx in ('-', ''):
        s.circle({'x': sx + 'ir_dx/2', 'z': LED_Z}, 'ir_fl')
    extrude(comp, s.profiles(), CUT, '1.5 mm', POS, 'Prirobnici IR', body)

    x_tab = plane(comp, 'yz', X_TAB, 'Jezicek zunaj')
    s = Sketch(comp, x_tab, 'Vlozek za steber')
    s.circle({'y': Y_POST, 'z': LED_Z}, 'ins_d')
    extrude(comp, s.profiles(), CUT, 'ins_l + 3 mm', POS, 'Vlozek za steber', body)  # M3 x 20 through post + washer

    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('ploscica LED', body)
