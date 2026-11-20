"""Test print for the dovetail between the shelf rails and the sled (one component, two bodies, ~30 min): a plate
with five 30 mm channels, rail_cl 0.10 / 0.15 / 0.20 / 0.25 / 0.30 mm (engraved in front of each), and a 30 mm piece of the sled
floor that is slid into each channel. Same sections as the real parts (lib.dovetail_rail_uz / dovetail_sled_cut_uz),
both printed as the real ones: plate flat with the rails up, the sled piece flat. Pick the channel that slides
freely without rocking and set rail_cl to it before printing the shelf and the sled. Modelled beside the head
(X around -200 mm), both bodies on Z = -3 mm."""

CLS = (0.10, 0.15, 0.20, 0.25, 0.30)  # rail_cl of the channels
W = 20.0                  # width of the sled piece at the bottom
L = 30.0                  # length of the rails and of the sled piece
PT = 3.0                  # plate thickness
X0 = -200.0               # middle channel
LABEL = 9.0               # plate in front of the rails, for the engraved clearance


def build():
    comp, occ = component('Test vodil')
    t, w = ev('tray_t'), ev('rail_w')
    pitch = W + 2 * (max(CLS) + w) + 4.0
    cxs = [X0 + (i - (len(CLS) - 1) / 2) * pitch for i in range(len(CLS))]
    xa = cxs[0] - W / 2 - max(CLS) - w - 2.0
    xb = cxs[-1] + W / 2 + max(CLS) + w + 2.0

    s = Sketch(comp, plane(comp, 'xy', mm(-PT), 'Test spodaj'), 'Plosca')
    s.dims = False
    s.rect({'x': xa, 'y': -LABEL}, {'x': xb, 'y': L})
    plate = extrude(comp, s.profiles(), NEW, mm(PT), POS, 'Plosca').bodies.item(0)
    plate.name = 'Test vodila'

    s = Sketch(comp, plane(comp, 'xz', '0 mm', 'Test'), 'Vodila')
    s.dims = False
    for cx, cl in zip(cxs, CLS):
        uz = dovetail_rail_uz(cl_mm=cl)
        dovetail_poly(s, uz, cx - W / 2, 1, 0.0)
        dovetail_poly(s, uz, cx + W / 2, -1, 0.0)
    f = extrude(comp, s.profiles(), JOIN, mm(L), POS, 'Vodila', plate)

    # clearance engraved in front of each channel; one sketch per label (with all texts in one sketch the extrude
    # of '0.25' lost its reference)
    top = plane(comp, 'xy', '0 mm', 'Test zgoraj')
    H_TXT = 5.0
    for cx, cl in zip(cxs, CLS):
        sk = comp.sketches.add(top)
        sk.name = 'Napis %.2f' % cl
        p1 = sk.modelToSketchSpace(wpt(cx - 9.0, -LABEL / 2 - H_TXT / 2 - 0.5, 0.0))
        p2 = sk.modelToSketchSpace(wpt(cx + 9.0, -LABEL / 2 + H_TXT / 2 + 0.5, 0.0))
        p1.z = p2.z = 0
        ti = sk.sketchTexts.createInput2('%.2f' % cl, H_TXT / 10.0)
        ti.setAsMultiLine(p1, p2, adsk.core.HorizontalAlignments.CenterHorizontalAlignment,
                          adsk.core.VerticalAlignments.MiddleVerticalAlignment, 0)
        ti.fontName = 'Arial'
        txt = sk.sketchTexts.add(ti)
        ei = comp.features.extrudeFeatures.createInput(txt, CUT)
        ei.setOneSideExtent(adsk.fusion.DistanceExtentDefinition.create(VI('0.6 mm')), NEG)
        ei.participantBodies = [plate]
        comp.features.extrudeFeatures.add(ei).name = 'Napis %.2f' % cl
    report('test vodila', plate)

    # sled piece in front of the plate, bottom on the same plane
    y1 = -LABEL - 6.0
    s = Sketch(comp, plane(comp, 'xy', mm(-PT), 'Test spodaj sani'), 'Kos sani')
    s.dims = False
    s.rect({'x': X0 - W / 2, 'y': y1 - L}, {'x': X0 + W / 2, 'y': y1})
    piece = extrude(comp, s.profiles(), NEW, mm(t), POS, 'Kos sani').bodies.item(0)
    piece.name = 'Test sani'
    s = Sketch(comp, plane(comp, 'xz', mm(y1 - L - 1), 'Test sani spredaj'), 'Lastovicji rep')
    s.dims = False
    dovetail_poly(s, dovetail_sled_cut_uz(), X0 - W / 2, 1, -PT)
    dovetail_poly(s, dovetail_sled_cut_uz(), X0 + W / 2, -1, -PT)
    extrude(comp, s.profiles(), CUT, mm(L + 2), POS, 'Lastovicji rep', piece)
    if abs(t - PT) > 1e-6:
        print('  NOTE: tray_t %.2f differs from the test plate thickness %.2f (fine, only the bottoms are aligned)'
              % (t, PT))
    for sk in comp.sketches:
        sk.isLightBulbOn = False
    report('test sani', piece)
