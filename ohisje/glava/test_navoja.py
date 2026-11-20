"""Test print for the lead screw thread (one component, six bodies): a 30 mm piece of the TR16x4 left hand screw on a
hex base and five 12 mm nuts with the carriage thread, thread_cl 0.15 / 0.20 / 0.25 / 0.30 / 0.35 mm (engraved on
top). Same thread features as the real parts (vreteno.py: 7e on a 16 mm shaft; vozicek.py: 7H, every thread face
offset into the material by the clearance), printed as the real ones: thread axis upright, the screw piece base down.
Above the nuts only the screw piece prints, with short layers like the top of the real screw. Pick the tightest nut
that runs by hand over the whole thread without binding, add 0.05 mm for the long real screw and set thread_cl to it
before printing the carriage. Modelled beside the head (X around -200 mm, behind the rail test), bottoms on Z = -3 mm
like the rail test."""
import math

CLS = (0.15, 0.20, 0.25, 0.30, 0.35)  # thread_cl of the nuts
AF = 26.0          # nut across flats: the thinnest wall as in the 26 mm carriage
NUT_L = 12.0       # nut length (3 turns; the carriage is 18 mm)
BASE_T = 6.0       # hex base of the screw piece
THR_L = 30.0       # thread on the screw piece
X0, Y0 = -200.0, 55.0
Z_BED = -3.0
PITCH = 34.0       # between the parts (hex 30 mm across corners)
H_TXT = 3.2        # engraved clearance on the nut top, between the thread and the front flat


def hexagon(s, cx, cy):
    """Hex with flats facing +-Y."""
    r = AF / math.sqrt(3)
    s.poly([{'x': cx + r * math.cos(math.pi / 3 * k), 'y': cy + r * math.sin(math.pi / 3 * k)} for k in range(6)])


def cyl_face(body, r_mm, cx, cy):
    return next(f for f in body.faces if f.geometry.surfaceType == adsk.core.SurfaceTypes.CylinderSurfaceType
                and abs(f.geometry.radius * 10 - r_mm) < 1e-3
                and abs(f.geometry.origin.x * 10 - cx) < 1e-3 and abs(f.geometry.origin.y * 10 - cy) < 1e-3)


def thread(comp, face, internal, name):
    tf = comp.features.threadFeatures
    info = tf.createThreadInfo(internal, 'ISO Metric Trapezoidal Threads', 'TR16x4', '7H' if internal else '7e')
    coll = adsk.core.ObjectCollection.create()
    coll.add(face)
    ti = tf.createInput(coll, info)
    ti.isFullLength = True
    ti.isModeled = True
    ti.isRightHanded = False
    tf.add(ti).name = name


def build():
    comp, occ = component('Test navoja')
    xs = [X0 + (i - len(CLS) / 2) * PITCH for i in range(len(CLS) + 1)]  # screw piece, then the nuts
    bed = plane(comp, 'xy', mm(Z_BED), 'Test navoja spodaj')

    # screw piece
    sx = xs[0]
    s = Sketch(comp, bed, 'Podstavek vretena')
    s.dims = False
    hexagon(s, sx, Y0)
    screw = extrude(comp, s.profiles(), NEW, mm(BASE_T), POS, 'Podstavek vretena').bodies.item(0)
    screw.name = 'Test vreteno'
    s = Sketch(comp, plane(comp, 'xy', mm(Z_BED + BASE_T), 'Test vreteno podstavek'), 'Vreteno')
    s.dims = False
    s.circle({'x': sx, 'y': Y0}, '16 mm')
    extrude(comp, s.profiles(), JOIN, mm(THR_L), POS, 'Vreteno', screw)
    thread(comp, cyl_face(screw, 8.0, sx, Y0), False, 'Navoj vretena')
    report('test vreteno', screw)

    # nuts
    top = plane(comp, 'xy', mm(Z_BED + NUT_L), 'Test matice zgoraj')
    txt = comp.sketches.add(top)
    txt.name = 'Napisi'
    for cx, cl in zip(xs[1:], CLS):
        s = Sketch(comp, bed, 'Matica %.2f' % cl)
        s.dims = False
        hexagon(s, cx, Y0)
        s.circle({'x': cx, 'y': Y0}, '12 mm')  # TR16x4 nut minor diameter D1
        prof = max(s.profiles(), key=lambda p: p.areaProperties().area)
        nut = extrude(comp, prof, NEW, mm(NUT_L), POS, 'Matica %.2f' % cl).bodies.item(0)
        nut.name = 'Test matica %.2f' % cl
        thread(comp, cyl_face(nut, 6.0, cx, Y0), True, 'Navoj %.2f' % cl)
        faces = []
        for fc in nut.faces:
            bb = fc.boundingBox
            if (max(abs(bb.minPoint.x * 10 - cx), abs(bb.maxPoint.x * 10 - cx)) < 8.7
                    and max(abs(bb.minPoint.y * 10 - Y0), abs(bb.maxPoint.y * 10 - Y0)) < 8.7):
                faces.append(fc)
        v0 = nut.volume
        oi = comp.features.offsetFacesFeatures.createInput(faces, VI(mm(-cl)))
        comp.features.offsetFacesFeatures.add(oi).name = 'Zracnost %.2f' % cl
        print('  nut %.2f: %d thread faces, volume %.3f -> %.3f cm3' % (cl, len(faces), v0, nut.volume))

        yc = Y0 - (8.6 + AF / 2) / 2
        p1 = txt.modelToSketchSpace(wpt(cx - 6.0, yc - H_TXT / 2 - 0.3, Z_BED + NUT_L))
        p2 = txt.modelToSketchSpace(wpt(cx + 6.0, yc + H_TXT / 2 + 0.3, Z_BED + NUT_L))
        p1.z = p2.z = 0
        ti = txt.sketchTexts.createInput2('%.2f' % cl, H_TXT / 10.0)
        ti.setAsMultiLine(p1, p2, adsk.core.HorizontalAlignments.CenterHorizontalAlignment,
                          adsk.core.VerticalAlignments.MiddleVerticalAlignment, 0)
        ti.fontName = 'Arial'
        t = txt.sketchTexts.add(ti)
        ei = comp.features.extrudeFeatures.createInput(t, CUT)
        ei.setOneSideExtent(adsk.fusion.DistanceExtentDefinition.create(VI('0.4 mm')), NEG)
        ei.participantBodies = [nut]
        comp.features.extrudeFeatures.add(ei).name = 'Napis %.2f' % cl
        report('test matica %.2f' % cl, nut)
    for sk in comp.sketches:
        sk.isLightBulbOn = False
