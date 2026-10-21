"""Rear shell: holds the board on rear standoffs. H1..H4: M3 x 12 from the back (counterbored) through the
standoff and the board into the inserts of the front standoffs, which also closes the tower. H5 (near the WAGO
terminal at the bottom): insert in the rear standoff, M3 x 10 from the front, screwed before the front shell
goes on. Bosses for the base screws at the bottom."""


def build():
    comp, occ = component('Zadnja lupina')
    z0 = plane(comp, 'xy', Z_BOT, 'Dno stolpa')
    yrear = plane(comp, 'xz', REAR_OUT, 'Zadnja zunanja ploskev')
    yboard = comp.xZConstructionPlane  # Y = 0: rear face of the board

    s = Sketch(comp, z0, 'Zunanji obris', 'xy')
    s.rect({'x': '-(%s)' % OUT_X, 'y': SPLIT}, {'x': OUT_X, 'y': REAR_OUT})
    body = extrude(comp, s.profiles(), NEW, TOWER_H, POS, 'Telo').bodies.item(0)
    body.name = 'Zadnja lupina'

    s = Sketch(comp, z0, 'Notranjost', 'xy')
    s.rect({'x': '-(%s)' % IN_X, 'y': SPLIT}, {'x': IN_X, 'y': REAR_IN})
    extrude(comp, s.profiles(), CUT, CAVITY_H, POS, 'Notranjost', body)

    s = Sketch(comp, yboard, 'Zadnji distancniki', 'xz')
    for h in ('H1', 'H2', 'H3', 'H4', 'H5'):
        x, z = HOLES[h]
        s.circle({'x': x, 'z': z}, 'so_d')
    extrude(comp, s.profiles(), JOIN, 'back_h', POS, 'Zadnji distancniki', body)

    s = Sketch(comp, yboard, 'Skoznje luknje', 'xz')
    for h in ('H1', 'H2', 'H3', 'H4'):
        x, z = HOLES[h]
        s.circle({'x': x, 'z': z}, 'm3_d')
    extrude(comp, s.profiles(), CUT, 'all', POS, 'Skoznje luknje M3', body)

    s = Sketch(comp, yrear, 'Ugrezi', 'xz')
    for h in ('H1', 'H2', 'H3', 'H4'):
        x, z = HOLES[h]
        s.circle({'x': x, 'z': z}, 'cb_d')
    extrude(comp, s.profiles(), CUT, 'cb_h', NEG, 'Ugrezi za glave', body)

    s = Sketch(comp, yboard, 'Vlozek H5', 'xz')
    x, z = HOLES['H5']
    s.circle({'x': x, 'z': z}, 'ins_d')
    extrude(comp, s.profiles(), CUT, 'ins_l + 3 mm', POS, 'Vlozek H5', body)

    s = Sketch(comp, z0, 'Stebricki za podstavek', 'xy')
    for sx in ('-', ''):
        s.circle({'x': sx + '(' + BOSS_X + ')', 'y': BOSS_Y_REAR}, 'so_d')
    extrude(comp, s.profiles(), JOIN, 'bot_clear - 2 mm', POS, 'Stebricki za podstavek', body)

    s = Sketch(comp, z0, 'Vlozki stebrickov', 'xy')
    for sx in ('-', ''):
        s.circle({'x': sx + '(' + BOSS_X + ')', 'y': BOSS_Y_REAR}, 'ins_d')
    extrude(comp, s.profiles(), CUT, 'ins_l + 2 mm', POS, 'Vlozki stebrickov', body)  # M3 x 10 from inside the base

    ox, ry = ev(OUT_X), ev(REAR_OUT)
    n = fillet_vertical(comp, body, [(-ox, ry), (ox, ry)], 'r_tower', 'Zaobljeni robovi')
    bb = body.boundingBox
    print('rear shell: x %.1f..%.1f y %.1f..%.1f z %.1f..%.1f, %d edges rounded, volume %.1f cm3' % (
        bb.minPoint.x * 10, bb.maxPoint.x * 10, bb.minPoint.y * 10, bb.maxPoint.y * 10,
        bb.minPoint.z * 10, bb.maxPoint.z * 10, n, body.volume))
