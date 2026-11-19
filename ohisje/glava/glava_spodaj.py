"""Lower head: the head shell from the foot up to the shelf, with the neck and the foot. Four bosses under the rim
hold the shelf (M3 x 10 from the top into M3 nuts that slide into slots from the inside of the head, 2 mm under the
rim; hex or square nuts). Opening in the face (mouth) to reach the sled clamp knob, cable exit at the back of the
neck. Printed upright (foot on the bed): the walls lean out by at most ~35 deg, the bosses end in 45 deg cones,
the nut slots are short bridges."""
import math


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

    s = Sketch(comp, z_rim, 'Luknje police')
    for x, y in shelf_screws():
        s.circle({'x': mm(x), 'y': mm(y)}, 'm3_d')
    extrude(comp, s.profiles(), CUT, '8 mm', NEG, 'Luknje police', body)
    # nut slots 2 mm under the rim, open towards the head axis (closed end centres the nut on the screw)
    s = Sketch(comp, plane(comp, 'xy', Z_SHELF_BOT + ' - 2 mm - nut_h', 'Utori za matice'), 'Utori za matice')
    hw = ev('nut_s') / 2
    for x, y in shelf_screws():
        r = math.hypot(x, y)
        ux, uy = -x / r, -y / r          # towards the axis
        vx, vy = -uy, ux
        x0, y0 = x - ux * hw, y - uy * hw  # closed end, wall side
        x1, y1 = x + ux * 9.0, y + uy * 9.0  # open end, past the boss
        s.poly([{'x': x0 + vx * hw, 'y': y0 + vy * hw}, {'x': x1 + vx * hw, 'y': y1 + vy * hw},
                {'x': x1 - vx * hw, 'y': y1 - vy * hw}, {'x': x0 - vx * hw, 'y': y0 - vy * hw}])
    extrude(comp, s.profiles(), CUT, 'nut_h', POS, 'Utori za matice', body)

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
