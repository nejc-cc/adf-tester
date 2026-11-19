"""Cover for the white LED: the LED board is stuck to it with double-sided (thermal) tape, back side down, and the
cover is screwed onto the back of the LED plate with two M3 x 10 into nuts in the plate; the board then sits centred in the
pocket and the lens looks into the tube. The cable leaves through the channel below. Printed flat."""


def build():
    comp, occ = component('Pokrovcek LED')
    y_back = plane(comp, 'xz', LED_Y + ' - lp_t', 'Ploscica zadaj')
    s = Sketch(comp, y_back, 'Pokrovcek')
    s.rect({'x': '-12.5 mm', 'z': LED_Z + ' - 10 mm'}, {'x': '12.5 mm', 'z': LED_Z + ' + 10 mm'})
    body = extrude(comp, s.profiles(), NEW, '3 mm', NEG, 'Pokrovcek').bodies.item(0)
    body.name = 'Pokrovcek LED'
    s = Sketch(comp, y_back, 'Vijaka')
    for sx in ('-', ''):
        s.circle({'x': sx + '10 mm', 'z': LED_Z}, 'm3_d')
    extrude(comp, s.profiles(), CUT, '4 mm', NEG, 'Vijaka', body)
    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('pokrovcek LED', body)
