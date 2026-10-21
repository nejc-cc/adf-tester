"""Bottom plate of the base: holes for the corner screws with square-nut pockets underneath. The same holes
fix the whole stand to a steel plate (nuts out, screws into the steel)."""

YF = BASE_YC + ' - base_d/2'
YR = BASE_YC + ' + base_d/2'
CX = 'base_w/2 - base_wall - so_d/2'
CYF = BASE_YC + ' - (base_d/2 - base_wall - so_d/2)'
CYR = BASE_YC + ' + (base_d/2 - base_wall - so_d/2)'


def build():
    comp, occ = component('Dno podstavka')
    ztop = plane(comp, 'xy', '-(bot_clear + base_h)', 'Vrh dna')
    zbot = plane(comp, 'xy', '-(bot_clear + base_h + plate_t)', 'Spodaj dna')

    s = Sketch(comp, ztop, 'Obris', 'xy')
    s.rect({'x': '-base_w/2', 'y': YF}, {'x': 'base_w/2', 'y': YR})
    body = extrude(comp, s.profiles(), NEW, 'plate_t', NEG, 'Telo').bodies.item(0)
    body.name = 'Dno podstavka'

    s = Sketch(comp, ztop, 'Luknje', 'xy')
    for sx in ('-', ''):
        for y in (CYF, CYR):
            s.circle({'x': sx + '(' + CX + ')', 'y': y}, 'm3_d')
    extrude(comp, s.profiles(), CUT, 'all', NEG, 'Luknje M3', body)

    s = Sketch(comp, zbot, 'Zepi za matice', 'xy')
    for sx in ('-', ''):
        for y in (CYF, CYR):
            cx = sx + '(' + CX + ')'
            s.rect({'x': cx + ' - nut_s/2', 'y': y + ' - nut_s/2'}, {'x': cx + ' + nut_s/2', 'y': y + ' + nut_s/2'})
    extrude(comp, s.profiles(), CUT, 'nut_h', POS, 'Zepi za matice', body)

    bx, yf, yr = ev('base_w/2'), ev(YF), ev(YR)
    n = fillet_vertical(comp, body, [(-bx, yf), (bx, yf), (-bx, yr), (bx, yr)], 'r_base', 'Zaobljeni robovi')
    bb = body.boundingBox
    print('plate: x %.1f..%.1f y %.1f..%.1f z %.1f..%.1f, %d edges rounded, volume %.1f cm3' % (
        bb.minPoint.x * 10, bb.maxPoint.x * 10, bb.minPoint.y * 10, bb.maxPoint.y * 10,
        bb.minPoint.z * 10, bb.maxPoint.z * 10, n, body.volume))
