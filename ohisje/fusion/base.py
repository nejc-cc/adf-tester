"""Base: box open at the bottom, centred under the tower. Top plate with the cable opening into the tower and
four holes for M3 x 10 into the tower bosses (from inside). Corner columns with through holes for M3 x 35 from
the top, through the bottom plate into square nuts (or into a steel plate). Two M20 x 1.5 cable glands screw into
modelled threads in the rear wall, lengthened by blocks inside that hang from the top plate (no overhang when the
base is printed upside down). Vent slots in the right wall for the ambient sensor."""

GLAND_THREAD = 'M20x1.5'

EXTRA = [
    ('corner_screw', '35 mm', 'Base: length of the M3 corner screws (from the top to the nut in the bottom plate)'),
    ('nut_s', '5.8 mm', 'Bottom plate: pocket for an M3 square nut (side)'),
    ('nut_h', '2.6 mm', 'Bottom plate: pocket for an M3 square nut (depth)'),
    ('gland_dx', '50 mm', 'Base: spacing between the two cable glands'),
    ('gland_thread_l', '8 mm', 'Base: cable gland thread length (wall + block inside)'),
    ('gland_boss_w', '28 mm', 'Base: width of the block with the cable gland thread'),
    ('gland_clear', '0.15 mm', 'Base: radial clearance of the cable gland thread for printing'),
]


def params():
    up = design.userParameters
    for name, expr, comment in EXTRA:
        if not up.itemByName(name):
            up.add(name, VI(expr), 'mm', comment)
    up.itemByName('gland_d').comment = 'Hole for the M20 x 1.5 cable gland thread (the modelled thread reshapes it)'


def thread_glands(comp, body):
    """Modelled internal thread in both gland holes, then the thread faces moved into the wall by gland_clear so the
    printed thread is not too tight. Faces are looked up again after each thread, because the first one changes the
    body."""
    r = ev('gland_d') / 20.0  # cm
    tf = comp.features.threadFeatures
    for i in (1, 2):
        faces = [f for f in body.faces if f.geometry.surfaceType == adsk.core.SurfaceTypes.CylinderSurfaceType
                 and abs(f.geometry.radius - r) < 1e-4 and abs(abs(f.geometry.axis.y) - 1) < 1e-6]
        if not faces:
            raise RuntimeError('gland thread %d: hole face (r = %.2f mm) not found' % (i, r * 10))
        ti = tf.createInput(faces[0], tf.createThreadInfo(True, 'ISO Metric profile', GLAND_THREAD, '6H'))
        ti.isModeled = True
        ti.isFullLength = True
        th = tf.add(ti)
        th.name = 'Navoj uvodnice %d' % i
        ofs = comp.features.offsetFacesFeatures
        of = ofs.add(ofs.createInput([f for f in th.faces], VI('-gland_clear')))
        of.name = 'Zracnost navoja %d' % i


YF = BASE_YC + ' - base_d/2'   # front outer face of the base (Y)
YR = BASE_YC + ' + base_d/2'   # rear outer face
CX = 'base_w/2 - base_wall - so_d/2'                    # corner columns, |X|
CYF = BASE_YC + ' - (base_d/2 - base_wall - so_d/2)'    # corner columns, Y front
CYR = BASE_YC + ' + (base_d/2 - base_wall - so_d/2)'    # corner columns, Y rear
Z_BASE_BOT = '-(bot_clear + base_h)'
Z_GLAND = '-(bot_clear + base_h/2)'                     # gland axis


def build():
    params()
    comp, occ = component('Podstavek')
    ztop = plane(comp, 'xy', Z_BOT, 'Vrh podstavka')
    zbot = plane(comp, 'xy', Z_BASE_BOT, 'Spodaj podstavka')
    yrear = plane(comp, 'xz', YR, 'Zadnja stena')
    yrear_in = plane(comp, 'xz', YR + ' - base_wall', 'Zadnja stena znotraj')
    xright = plane(comp, 'yz', 'base_w/2', 'Desna stena')

    s = Sketch(comp, ztop, 'Obris', 'xy')
    s.rect({'x': '-base_w/2', 'y': YF}, {'x': 'base_w/2', 'y': YR})
    body = extrude(comp, s.profiles(), NEW, 'base_h', NEG, 'Telo').bodies.item(0)
    body.name = 'Podstavek'

    s = Sketch(comp, zbot, 'Notranjost', 'xy')
    s.rect({'x': '-(base_w/2 - base_wall)', 'y': YF + ' + base_wall'}, {'x': 'base_w/2 - base_wall', 'y': YR + ' - base_wall'})
    extrude(comp, s.profiles(), CUT, 'base_h - base_top', POS, 'Notranjost', body)

    s = Sketch(comp, zbot, 'Vogalni stebri', 'xy')
    for sx in ('-', ''):
        for y in (CYF, CYR):
            s.circle({'x': sx + '(' + CX + ')', 'y': y}, 'so_d + 1 mm')
    extrude(comp, s.profiles(), JOIN, 'base_h - base_top', POS, 'Vogalni stebri', body)

    s = Sketch(comp, ztop, 'Vogalne luknje', 'xy')
    for sx in ('-', ''):
        for y in (CYF, CYR):
            s.circle({'x': sx + '(' + CX + ')', 'y': y}, 'm3_d')
    extrude(comp, s.profiles(), CUT, 'all', NEG, 'Vogalne luknje M3', body)

    s = Sketch(comp, ztop, 'Vogalni ugrezi', 'xy')
    for sx in ('-', ''):
        for y in (CYF, CYR):
            s.circle({'x': sx + '(' + CX + ')', 'y': y}, 'cb_d')
    extrude(comp, s.profiles(), CUT, 'base_h + plate_t - corner_screw', NEG, 'Vogalni ugrezi', body)

    s = Sketch(comp, ztop, 'Odprtina za kable', 'xy')
    s.rect({'x': '-(pcb_w/2 + gap - so_d - 1 mm)', 'y': '-(pcb_t + front_h - 1 mm)'},
           {'x': 'pcb_w/2 + gap - so_d - 1 mm', 'y': '-(pcb_t + 1 mm)'})
    extrude(comp, s.profiles(), CUT, 'base_top + 1 mm', NEG, 'Odprtina za kable', body)

    s = Sketch(comp, ztop, 'Vijaki stolpa', 'xy')
    for sx in ('-', ''):
        for y in (BOSS_Y_FRONT, BOSS_Y_REAR):
            s.circle({'x': sx + '(' + BOSS_X + ')', 'y': y}, 'm3_d')
    extrude(comp, s.profiles(), CUT, 'base_top + 1 mm', NEG, 'Vijaki stolpa', body)

    s = Sketch(comp, yrear_in, 'Bloka za navoja', 'xz')
    for sx in ('-', ''):
        s.rect({'x': sx + 'gland_dx/2 - gland_boss_w/2', 'z': '-(bot_clear + base_top)'},
               {'x': sx + 'gland_dx/2 + gland_boss_w/2', 'z': Z_GLAND + ' - gland_boss_w/2'})
    extrude(comp, s.profiles(), JOIN, 'gland_thread_l - base_wall', NEG, 'Bloka za navoja', body)

    s = Sketch(comp, yrear, 'Uvodnici', 'xz')
    for sx in ('-', ''):
        s.circle({'x': sx + 'gland_dx/2', 'z': Z_GLAND}, 'gland_d')
    extrude(comp, s.profiles(), CUT, 'gland_thread_l + 1 mm', NEG, 'Uvodnici', body)
    thread_glands(comp, body)

    s = Sketch(comp, xright, 'Reze za senzor okolice', 'yz')
    for k in range(5):
        z1 = '-(bot_clear + %g mm)' % (8 + 5 * k)
        z2 = '-(bot_clear + %g mm)' % (10.5 + 5 * k)
        s.rect({'y': BASE_YC + ' - 15 mm', 'z': z1}, {'y': BASE_YC + ' + 15 mm', 'z': z2})
    extrude(comp, s.profiles(), CUT, 'base_wall + 1 mm', NEG, 'Reze za senzor okolice', body)

    bx, yf, yr = ev('base_w/2'), ev(YF), ev(YR)
    n = fillet_vertical(comp, body, [(-bx, yf), (bx, yf), (-bx, yr), (bx, yr)], 'r_base', 'Zaobljeni robovi')
    bb = body.boundingBox
    print('base: x %.1f..%.1f y %.1f..%.1f z %.1f..%.1f, %d edges rounded, volume %.1f cm3' % (
        bb.minPoint.x * 10, bb.maxPoint.x * 10, bb.minPoint.y * 10, bb.maxPoint.y * 10,
        bb.minPoint.z * 10, bb.maxPoint.z * 10, n, body.volume))
