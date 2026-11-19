"""Carriage: the nut of the lead screw (TR16x4 left hand, faces offset by thread_cl for a printed fit) with a tower that
reaches up through the slot in the shelf (it keeps the carriage from turning) and is screwed to the sled: M3 x 10 from
the top, its head in the sled's channel, into an M3 nut (hex or square) pushed into the tower from the right side.
The tower top is 0.1 mm under the shelf top, so the screw only pulls the sled floor onto it. Printed with the front
face on the bed (thread axis upright)."""


def build():
    comp, occ = component('Vozicek')
    pl = plane(comp, 'xz', '%s - %s/2' % (Y_LINK, CAR_L), 'Vozicek spredaj')
    s = Sketch(comp, pl, 'Vozicek')
    s.circle({'x': '0 mm', 'z': Z_AX}, '26 mm')
    s.rect({'x': '-5 mm', 'z': Z_AX}, {'x': '5 mm', 'z': Z_SHELF_TOP + ' - 0.1 mm'})
    f = extrude(comp, s.profiles(), NEW, CAR_L, POS, 'Vozicek')
    body = f.bodies.item(0)
    body.name = 'Vozicek'
    if f.bodies.count != 1:
        print('  WARNING: carriage extruded as %d bodies' % f.bodies.count)

    s = Sketch(comp, pl, 'Luknja za vreteno')
    s.circle({'x': '0 mm', 'z': Z_AX}, '12 mm')  # TR16x4 nut minor diameter D1
    extrude(comp, s.profiles(), CUT, CAR_L, POS, 'Luknja za vreteno', body)
    z0 = ev(Z_AX)
    face = next(fc for fc in body.faces if fc.geometry.surfaceType == adsk.core.SurfaceTypes.CylinderSurfaceType
                and abs(fc.geometry.radius - 0.6) < 1e-5)
    tf = comp.features.threadFeatures
    info = tf.createThreadInfo(True, 'ISO Metric Trapezoidal Threads', 'TR16x4', '7H')
    coll = adsk.core.ObjectCollection.create()
    coll.add(face)
    ti = tf.createInput(coll, info)
    ti.isFullLength = True
    ti.isModeled = True
    ti.isRightHanded = False
    th = tf.add(ti)
    th.name = 'Navoj TR16x4 levi'
    # printing clearance: push every face of the thread into the material
    faces = []
    for fc in body.faces:
        bb = fc.boundingBox
        if (max(abs(bb.minPoint.x), abs(bb.maxPoint.x)) * 10 < 8.6
                and max(abs(bb.minPoint.z * 10 - z0), abs(bb.maxPoint.z * 10 - z0)) < 8.6):
            faces.append(fc)
    v0 = body.volume
    of = comp.features.offsetFacesFeatures
    oi = of.createInput(faces, VI('-thread_cl'))
    off = of.add(oi)
    off.name = 'Zracnost navoja'
    print('  thread clearance: %d faces, volume %.3f -> %.3f cm3' % (len(faces), v0, body.volume))

    zt = plane(comp, 'xy', Z_SHELF_TOP + ' - 0.1 mm', 'Vozicek zgoraj')
    s = Sketch(comp, zt, 'Luknja za vijak')
    s.circle({'x': '0 mm', 'y': Y_LINK}, 'm3_d')
    extrude(comp, s.profiles(), CUT, '(%s - 0.1 mm) - (%s + 9.5 mm)' % (Z_SHELF_TOP, Z_AX), NEG, 'Luknja za vijak',
            body)
    s = Sketch(comp, plane(comp, 'xy', Z_SHELF_TOP + ' - 2.1 mm - nut_h', 'Utor za matico'), 'Utor za matico')
    s.rect({'x': '-nut_s/2', 'y': Y_LINK + ' - nut_s/2'}, {'x': '6 mm', 'y': Y_LINK + ' + nut_s/2'})
    extrude(comp, s.profiles(), CUT, 'nut_h', POS, 'Utor za matico', body)

    front = ev(Y_LINK0) - ev('travel') - ev(CAR_L) / 2
    if front < ev(Y_FB) + 2:
        print('  WARNING: carriage at full travel (front %.1f) within 2 mm of the front bearing (%.1f)' % (front, ev(Y_FB)))
    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('vozicek', body)
