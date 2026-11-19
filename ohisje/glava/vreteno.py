"""Lead screw that moves the sled from the back of the head, and its lock plate.

Screw: TR16x4 left hand (clockwise seen from behind moves the sled forward, 4 mm per turn, the whole travel in 25
turns), a 10 mm journal in the front bearing block of the lower head, a plain shaft in the back boss with a groove
for the lock plate, and a knurled knob outside the back of the head. It goes in from behind through the back boss,
through the carriage and into the front bearing. Printed upright, knob on the bed (~205 mm high, use a brim).
The front wall of the groove is a 45 deg cone (it faces down when the screw is printed knob down, a flat wall would
be a 2 mm overhang ring).
Lock plate (Zatic): drops through the slot at the back of the shelf into the slot of the back boss and holds the
screw in both directions. It is a fork with straight legs: they touch the groove only at the sides (on the screw
axis height), so the 45 deg wall pushes them sideways into the boss slot, never up out of it. Printed flat."""
import math

GROOVE_D = 12.0  # groove for the lock plate (diameter)
PLATE_T = 2.0    # lock plate thickness
KNOB_L = 14.0    # knob length
R_SHAFT = 7.975  # plain shaft radius (15.95 mm)


def build():
    comp, occ = component('Vreteno')
    z0 = ev(Z_AX)
    yt = ev(Y_FB) - 4.5                          # tip, 0.5 mm short of the bottom of the bearing hole
    yj = ev(Y_FB) + 1.0                          # journal -> thread
    yth = ev(Y_LINK0) + ev(CAR_L) / 2 + 4.0      # end of the thread (carriage with the sled retracted + 4 mm)
    # groove: flat bottom from the front face of the plate to 0.2 mm behind it, front wall 45 deg (starts at the plate
    # face, so the legs at radius GROOVE_D/2 + 0.2 keep 0.2 mm), back wall square
    yg0, yg1 = ev(Y_LOCK) - PLATE_T / 2, ev(Y_LOCK) + PLATE_T / 2 + 0.2
    ygc = yg0 - (R_SHAFT - GROOVE_D / 2)
    yk = ev(Y_KNOB)
    yk1 = yk + KNOB_L
    rk = ev('knob_d') / 2
    # half profile (y, radius); the plain shaft is 15.95 mm so the thread has a face of its own
    prof = [(yt, 0.0), (yt, 4.5), (yt + 0.5, 5.0), (yj, 5.0), (yj, 8.0), (yth, 8.0), (yth, R_SHAFT), (ygc, R_SHAFT),
            (yg0, GROOVE_D / 2), (yg1, GROOVE_D / 2), (yg1, R_SHAFT), (yk, R_SHAFT), (yk, rk), (yk1 - 1.0, rk),
            (yk1, rk - 1.0), (yk1, 0.0)]
    s = Sketch(comp, comp.yZConstructionPlane, 'Profil vretena')
    s.dims = False
    s.poly([{'y': y, 'z': z0 + r} for y, r in prof])
    lines = s.sk.sketchCurves.sketchLines
    axis = lines.item(lines.count - 1)  # closing line (yk1, 0) -> (yt, 0) lies on the axis
    rf = comp.features.revolveFeatures
    ri = rf.createInput(s.profiles()[0], axis, NEW)
    ri.setAngleExtent(False, VI('360 deg'))
    rev = rf.add(ri)
    rev.name = 'Vreteno'
    body = rev.bodies.item(0)
    body.name = 'Vreteno'

    face = next(f for f in body.faces if f.geometry.surfaceType == adsk.core.SurfaceTypes.CylinderSurfaceType
                and abs(f.geometry.radius - 0.8) < 1e-5)
    tf = comp.features.threadFeatures
    info = tf.createThreadInfo(False, 'ISO Metric Trapezoidal Threads', 'TR16x4', '7e')
    coll = adsk.core.ObjectCollection.create()
    coll.add(face)
    ti = tf.createInput(coll, info)
    ti.isFullLength = True
    ti.isModeled = True
    ti.isRightHanded = False
    th = tf.add(ti)
    th.name = 'Navoj TR16x4 levi'

    s = Sketch(comp, plane(comp, 'xz', Y_KNOB, 'Gumb'), 'Narebrenje')
    s.dims = False
    for k in range(12):
        t = 2 * math.pi * k / 12
        s.circle({'x': rk * math.cos(t), 'z': z0 + rk * math.sin(t)}, '4 mm')
    extrude(comp, s.profiles(), CUT, mm(KNOB_L), POS, 'Narebrenje', body)
    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('vreteno', body)

    # lock plate
    comp, occ = component('Zatic')
    pl = plane(comp, 'xz', '%s - %s' % (Y_LOCK, mm(PLATE_T / 2)), 'Zatic')
    s = Sketch(comp, pl, 'Zatic')
    s.rect({'x': '-10 mm', 'z': Z_AX + ' - 10 mm'}, {'x': '10 mm', 'z': Z_SHELF_TOP + ' - 0.3 mm'})
    body = extrude(comp, s.profiles(), NEW, mm(PLATE_T), POS, 'Zatic').bodies.item(0)
    body.name = 'Zatic'
    s = Sketch(comp, pl, 'Izrez za utor')
    s.dims = False
    rg = GROOVE_D / 2 + 0.2
    s.rect({'x': -rg, 'z': z0 - 11.0}, {'x': rg, 'z': z0 + R_SHAFT + 0.4})
    extrude(comp, s.profiles(), CUT, mm(PLATE_T), POS, 'Izrez za utor', body)
    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('zatic', body)
