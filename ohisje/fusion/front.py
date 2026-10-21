"""Front shell: covers the component side, top wall with the BPW21 opening, front standoffs (inserts) at
H1..H4, bosses for the base screws, hole to the trimmer RV1."""


def build():
    comp, occ = component('Sprednja lupina')
    z0 = plane(comp, 'xy', Z_BOT, 'Dno stolpa')
    ztop = plane(comp, 'xy', Z_TOP_IN, 'Pod zgornjo steno')
    ysplit = plane(comp, 'xz', SPLIT, 'Delilna ravnina')

    s = Sketch(comp, z0, 'Zunanji obris', 'xy')
    s.rect({'x': '-(%s)' % OUT_X, 'y': FRONT_OUT}, {'x': OUT_X, 'y': SPLIT})
    body = extrude(comp, s.profiles(), NEW, TOWER_H, POS, 'Telo').bodies.item(0)
    body.name = 'Sprednja lupina'

    s = Sketch(comp, z0, 'Notranjost', 'xy')
    s.rect({'x': '-(%s)' % IN_X, 'y': FRONT_IN}, {'x': IN_X, 'y': SPLIT})
    extrude(comp, s.profiles(), CUT, CAVITY_H, POS, 'Notranjost', body)

    s = Sketch(comp, ztop, 'Odprtina BPW21', 'xy')
    s.circle({'x': 'bpw_x', 'y': 'bpw_y'}, 'bpw_d')
    # slot from the hole to the split face, so the shell can be put on over the sensor; starts 1 mm past the
    # hole centre so its corners do not land on the circle
    s.rect({'x': 'bpw_x - bpw_d/2', 'y': 'bpw_y + 1 mm'}, {'x': 'bpw_x + bpw_d/2', 'y': '-pcb_t + 1 mm'})
    extrude(comp, s.profiles(), CUT, 'top_t + 1 mm', POS, 'Odprtina BPW21', body)

    s = Sketch(comp, ysplit, 'Sprednji distancniki', 'xz')
    for h in ('H1', 'H2', 'H3', 'H4'):
        x, z = HOLES[h]
        s.circle({'x': x, 'z': z}, 'so_d')
    extrude(comp, s.profiles(), JOIN, 'front_h', NEG, 'Sprednji distancniki', body)

    s = Sketch(comp, ysplit, 'Vlozki distancnikov', 'xz')
    for h in ('H1', 'H2', 'H3', 'H4'):
        x, z = HOLES[h]
        s.circle({'x': x, 'z': z}, 'ins_d')
    extrude(comp, s.profiles(), CUT, 'ins_l', NEG, 'Vlozki distancnikov', body)

    s = Sketch(comp, z0, 'Stebricki za podstavek', 'xy')
    for sx in ('-', ''):
        s.circle({'x': sx + '(' + BOSS_X + ')', 'y': BOSS_Y_FRONT}, 'so_d')
    extrude(comp, s.profiles(), JOIN, 'bot_clear - 2 mm', POS, 'Stebricki za podstavek', body)

    s = Sketch(comp, z0, 'Vlozki stebrickov', 'xy')
    for sx in ('-', ''):
        s.circle({'x': sx + '(' + BOSS_X + ')', 'y': BOSS_Y_FRONT}, 'ins_d')
    extrude(comp, s.profiles(), CUT, 'ins_l + 2 mm', POS, 'Vlozki stebrickov', body)  # M3 x 10 from inside the base

    s = Sketch(comp, ysplit, 'Trimer RV1', 'xz')
    s.circle({'x': TRIM[0], 'z': TRIM[1]}, 'trim_d')
    extrude(comp, s.profiles(), CUT, 'all', NEG, 'Luknja za trimer', body)

    ox, fy = ev(OUT_X), ev(FRONT_OUT)
    n = fillet_vertical(comp, body, [(-ox, fy), (ox, fy)], 'r_tower', 'Zaobljeni robovi')
    bb = body.boundingBox
    print('front shell: x %.1f..%.1f y %.1f..%.1f z %.1f..%.1f, %d edges rounded, volume %.1f cm3' % (
        bb.minPoint.x * 10, bb.maxPoint.x * 10, bb.minPoint.y * 10, bb.maxPoint.y * 10,
        bb.minPoint.z * 10, bb.maxPoint.z * 10, n, body.volume))
