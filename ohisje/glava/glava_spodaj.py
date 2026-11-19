"""Lower head: the head shell from the foot up to the shelf, with the neck and the foot. Four bosses under the rim
hold the shelf (M3 x 10 from the top into heat-set inserts); the bosses are filleted into the wall. The lead screw of the sled runs in a boss at the back
(with the slot for the lock plate) and in a bearing block inside the face. Cable exit at the back of the neck, the
neck rounded into the foot. Printed upright (foot on the bed): the walls lean out by at most ~35 deg, the bosses
end in 45 deg cones or undersides, the horizontal screw holes are teardrops."""
import math

BOSS_FILLET = '3 mm'  # fillet between the shelf bosses and the wall


def build():
    comp, occ = component('Glava spodaj')
    outer = head_solid(comp, '0 mm', 'Zunaj')
    outer.name = 'Glava spodaj'
    inner = head_solid(comp, 'wall', 'Znotraj')
    z_rim = plane(comp, 'xy', Z_SHELF_BOT, 'Rob (polica spodaj)')
    z_cone = plane(comp, 'xy', Z_SHELF_BOT + ' - 10 mm', 'Konec stebrickov')

    # bosses under the rim: cylinders 10 mm, then 45 deg cones, trimmed to the outside of the head
    s = Sketch(comp, z_rim, 'Stebricki')
    for x, y in shelf_screws():
        s.circle({'x': mm(x), 'y': mm(y)}, 'boss_d')
    cyl = extrude(comp, s.profiles(), NEW, '10 mm', NEG, 'Stebricki')
    s = Sketch(comp, z_cone, 'Stozci stebrickov')
    for x, y in shelf_screws():
        s.circle({'x': mm(x), 'y': mm(y)}, 'boss_d')
    ext = comp.features.extrudeFeatures
    coll = adsk.core.ObjectCollection.create()
    for p in s.profiles():
        coll.add(p)
    ci = ext.createInput(coll, NEW)
    ci.setOneSideExtent(adsk.fusion.DistanceExtentDefinition.create(VI('boss_d/2')), NEG, VI('-45 deg'))
    cone = ext.add(ci)
    cone.name = 'Stozci stebrickov'
    bosses = [f.bodies.item(i) for f in (cyl, cone) for i in range(f.bodies.count)]
    # lead screw: back boss (26 mm wide) and front bearing block (18 mm), both with a 45 deg underside to the wall
    za = ev(Z_AX)
    s = Sketch(comp, comp.yZConstructionPlane, 'Blok vretena zadaj')
    s.dims = False
    yb, yo = ev(Y_BOSS), ev(Y_FACE) + 10
    s.poly([{'y': yb, 'z': za + 13}, {'y': yb, 'z': za - 13}, {'y': yo, 'z': za - 13 - (yo - yb)},
            {'y': yo, 'z': za + 13}])
    bosses.append(sym_extrude(comp, s.profiles(), NEW, '26 mm', 'Blok vretena zadaj').bodies.item(0))
    s = Sketch(comp, comp.yZConstructionPlane, 'Lezaj vretena spredaj')
    s.dims = False
    yf, yo = ev(Y_FB), -(ev(Y_FACE) + 10)
    s.poly([{'y': yf, 'z': za + 9}, {'y': yf, 'z': za - 9}, {'y': yo, 'z': za - 9 - (yf - yo)},
            {'y': yo, 'z': za + 9}])
    bosses.append(sym_extrude(comp, s.profiles(), NEW, '18 mm', 'Lezaj vretena spredaj').bodies.item(0))
    for b in bosses:
        combine(comp, b, [outer], INTERSECT, 'Obrez stebrickov', keep=True)

    combine(comp, outer, [inner], CUT, 'Votla glava')
    combine(comp, outer, bosses, JOIN, 'Stebricki k steni')
    body = split_keep(comp, outer, z_rim, False, 'Odrez nad robom')

    # heat-set inserts (M3 x 10 through the 4 mm shelf reaches 6 mm into the boss)
    s = Sketch(comp, z_rim, 'Vlozki police')
    for x, y in shelf_screws():
        s.circle({'x': mm(x), 'y': mm(y)}, 'ins_d')
    extrude(comp, s.profiles(), CUT, 'ins_l + 1 mm', NEG, 'Vlozki police', body)
    # fill the sharp notches where the shelf bosses meet the wall: both sides of each boss cylinder (8 edges; the
    # fillet runs out on the 45 deg cones, a fillet along the cone-wall edges does not compute)
    ST = adsk.core.SurfaceTypes
    rb = ev('boss_d') / 20.0
    centres = [(x / 10.0, y / 10.0) for x, y in shelf_screws()]
    edges = []
    for e in body.edges:
        if e.faces.count != 2:
            continue
        kinds = [f.geometry.surfaceType for f in e.faces]
        on_boss = [k for k, f in zip(kinds, e.faces)
                   if k == ST.CylinderSurfaceType and abs(f.geometry.radius - rb) < 1e-4]
        if len(on_boss) == 1 and ST.NurbsSurfaceType in kinds:
            p = e.pointOnEdge
            if min(math.hypot(p.x - cx, p.y - cy) for cx, cy in centres) < 1.5 * rb:
                edges.append(e)
    print('  boss-wall edges filleted: %d' % len(edges))
    fillet_edges(comp, edges, BOSS_FILLET, 'Zapolnjeni stebricki')

    # foot
    s = Sketch(comp, comp.xYConstructionPlane, 'Noga')
    s.rect({'x': '-foot_w/2', 'y': '-foot_l/2'}, {'x': 'foot_w/2', 'y': 'foot_l/2'})
    extrude(comp, s.profiles(), JOIN, 'foot_t', POS, 'Noga', body)
    fw, fl = ev('foot_w/2'), ev('foot_l/2')
    fillet_edges(comp, vertical_edges_at(body, [(-fw, -fl), (fw, -fl), (-fw, fl), (fw, fl)]), '12 mm', 'Zaobljena noga')
    s = Sketch(comp, comp.xYConstructionPlane, 'Luknje noge')
    for sx in ('-', ''):
        for sy in ('-', ''):
            s.circle({'x': sx + 'foot_dx/2', 'y': sy + 'foot_dy/2'}, 'm3_d')
    extrude(comp, s.profiles(), CUT, 'foot_t + 1 mm', POS, 'Luknje noge', body)

    # neck rounded into the foot (the neck takes the bending when the helmet goes on and off)
    a, b, zf = ev('neck_l/2'), ev('neck_w/2'), ev('foot_t')
    edges = []
    for e in body.edges:
        bb = e.boundingBox
        if abs(bb.minPoint.z * 10 - zf) > 0.01 or abs(bb.maxPoint.z * 10 - zf) > 0.01:
            continue
        p = e.pointOnEdge
        if abs((p.x * 10 / b) ** 2 + (p.y * 10 / a) ** 2 - 1) < 0.01:
            edges.append(e)
    fillet_edges(comp, edges, '8 mm', 'Zaobljen vrat')

    # lead screw: bore through the back boss and the wall, slot for the lock plate, front bearing hole
    def teardrop(s, z, d):
        r = d / 2
        c = r / math.sqrt(2)
        s.circle({'x': 0.0, 'z': z}, mm(d))
        s.poly([{'x': -c, 'z': z + c}, {'x': 0.0, 'z': z + r * math.sqrt(2)}, {'x': c, 'z': z + c}])

    s = Sketch(comp, plane(comp, 'xz', Y_BOSS + ' - 1 mm', 'Vreteno zadaj'), 'Luknja vretena zadaj')
    s.dims = False
    teardrop(s, za, 16.6)
    extrude(comp, s.profiles(), CUT, '(%s + 6 mm) - (%s - 1 mm)' % (Y_FACE, Y_BOSS), POS, 'Luknja vretena zadaj',
            body)
    s = Sketch(comp, plane(comp, 'xy', Z_AX + ' - 10.5 mm', 'Utor zatica'), 'Utor zatica')
    s.rect({'x': '-(10 mm + slide/2)', 'y': Y_LOCK + ' - (1 mm + slide/2)'},
           {'x': '10 mm + slide/2', 'y': Y_LOCK + ' + (1 mm + slide/2)'})
    extrude(comp, s.profiles(), CUT, '26 mm', POS, 'Utor zatica', body)
    s = Sketch(comp, plane(comp, 'xz', Y_FB, 'Vreteno spredaj'), 'Lezaj vretena')
    s.dims = False
    teardrop(s, za, 10.8)
    extrude(comp, s.profiles(), CUT, '5 mm', NEG, 'Lezaj vretena', body)

    # cable exit at the back of the neck
    s = Sketch(comp, comp.xZConstructionPlane, 'Izhod kablov')
    s.poly([{'x': '-16 mm', 'z': 'foot_t'}, {'x': '16 mm', 'z': 'foot_t'}, {'x': '16 mm', 'z': 'foot_t + 14 mm'},
            {'x': '0 mm', 'z': 'foot_t + 30 mm'}, {'x': '-16 mm', 'z': 'foot_t + 14 mm'}])
    extrude(comp, s.profiles(), CUT, 'all', POS, 'Izhod kablov', body)

    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('glava spodaj', body)
