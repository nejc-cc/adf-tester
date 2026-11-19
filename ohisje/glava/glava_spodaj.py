"""Lower head: the head shell from the foot up to the shelf, with the neck and the foot. Four bosses with inserts
under the rim hold the shelf. Opening in the face (mouth) to reach the sled clamp knob, cable exit at the back of
the neck. Printed upright (foot on the bed): the walls lean out by at most ~35 deg, the bosses end in 45 deg cones."""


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
    for b in bosses:
        combine(comp, b, [outer], INTERSECT, 'Obrez stebrickov', keep=True)

    combine(comp, outer, [inner], CUT, 'Votla glava')
    combine(comp, outer, bosses, JOIN, 'Stebricki k steni')
    body = split_keep(comp, outer, z_rim, False, 'Odrez nad robom')

    s = Sketch(comp, z_rim, 'Vlozki police')
    for x, y in shelf_screws():
        s.circle({'x': mm(x), 'y': mm(y)}, 'ins_d')
    extrude(comp, s.profiles(), CUT, 'ins_l + 1 mm', NEG, 'Vlozki police', body)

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

    # mouth: reach the clamp knob under the shelf; 45 deg roof so it prints without support
    s = Sketch(comp, comp.xZConstructionPlane, 'Usta')
    top = Z_SHELF_BOT + ' - 8 mm'
    s.poly([{'x': '-30 mm', 'z': top + ' - 38 mm'}, {'x': '30 mm', 'z': top + ' - 38 mm'},
            {'x': '30 mm', 'z': top + ' - 30 mm'}, {'x': '0 mm', 'z': top},
            {'x': '-30 mm', 'z': top + ' - 30 mm'}])
    extrude(comp, s.profiles(), CUT, 'all', NEG, 'Usta', body)

    # cable exit at the back of the neck
    s = Sketch(comp, comp.xZConstructionPlane, 'Izhod kablov')
    s.poly([{'x': '-16 mm', 'z': 'foot_t'}, {'x': '16 mm', 'z': 'foot_t'}, {'x': '16 mm', 'z': 'foot_t + 14 mm'},
            {'x': '0 mm', 'z': 'foot_t + 30 mm'}, {'x': '-16 mm', 'z': 'foot_t + 14 mm'}])
    extrude(comp, s.profiles(), CUT, 'all', POS, 'Izhod kablov', body)

    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('glava spodaj', body)
