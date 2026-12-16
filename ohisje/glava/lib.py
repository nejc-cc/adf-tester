"""Helpers for the ADF tester head enclosure in Fusion, built from User Parameters.

World millimetres, Z up: Z = 0 is the top of the base plate, X to the right as seen from in front of the head, Y
backwards (the face and the BPW21 look towards -Y), the head axis is X = Y = 0. The tester board lies flat in the head at eye level, top side up,
the BPW21 axis on the head axis at Z = eye_z.
Each part script defines build(); run_part.py exec()s this file and the part file and calls it.
"""
import math
import adsk.core
import adsk.fusion

app = adsk.core.Application.get()
design = adsk.fusion.Design.cast(app.activeProduct)
root = design.rootComponent
units = design.unitsManager
VI = adsk.core.ValueInput.createByString
H = adsk.fusion.DimensionOrientations.HorizontalDimensionOrientation
V = adsk.fusion.DimensionOrientations.VerticalDimensionOrientation
NEW = adsk.fusion.FeatureOperations.NewBodyFeatureOperation
JOIN = adsk.fusion.FeatureOperations.JoinFeatureOperation
CUT = adsk.fusion.FeatureOperations.CutFeatureOperation
INTERSECT = adsk.fusion.FeatureOperations.IntersectFeatureOperation
POS = adsk.fusion.ExtentDirections.PositiveExtentDirection
NEG = adsk.fusion.ExtentDirections.NegativeExtentDirection

# (name, expression, comment). Created when missing; existing values (the user's edits) are kept.
PARAMS = [
    # head
    ('wall', '3 mm', 'Head: wall thickness'),
    ('head_l', '200 mm', 'Head: length (front-back) at the height of the headgear band'),
    ('head_w', '160 mm', 'Head: width at the height of the headgear band'),
    ('eye_z', '190 mm', 'Head: eye height (BPW21 axis) above the base plate'),
    ('band_dz', '35 mm', 'Head: largest girth (headgear band) above the eyes'),
    ('crown_h', '85 mm', 'Head: crown above the band'),
    ('chin_dz', '110 mm', 'Head: start of the neck below the eyes'),
    ('neck_l', '115 mm', 'Neck: length (front-back)'),
    ('neck_w', '105 mm', 'Neck: width'),
    ('foot_l', '150 mm', 'Neck foot: length'),
    ('foot_w', '130 mm', 'Neck foot: width'),
    ('foot_t', '6 mm', 'Neck foot: thickness'),
    ('foot_dx', '110 mm', 'Neck foot: hole spacing left-right'),
    ('foot_dy', '130 mm', 'Neck foot: hole spacing front-back'),
    ('notch_up', '28 mm', 'Dome: the face notch reaches this far above the eyes (cables on the connectors)'),
    ('notch_ch', '10 mm', 'Dome: chamfered top corners of the notch (shorter bridge in print, fewer sharp corners)'),
    ('ring_t', '3 mm', 'Dome: ring in the band zone, wall thickened inwards'),
    ('ring_up', '18 mm', 'Dome: the ring reaches this far above the band'),
    ('crown_z0', '20 mm', 'Dome: the ceiling under the crown starts this far above the band'),
    ('crown_slope', '35 deg', 'Dome: ceiling slope under the crown, from the horizontal (printed without supports)'),
    # board and sled
    ('pcb_l', '170 mm', 'PCB: length'),
    ('pcb_w', '50 mm', 'PCB: width'),
    ('pcb_t', '1.6 mm', 'PCB: thickness'),
    ('bpw_off', '1.9 mm', 'BPW21: offset from the PCB centre (from KiCad)'),
    ('bpw_z', '0.25 mm', 'BPW21: axis above the PCB top side (the leads lie on the board)'),
    ('bpw_gap', '5 mm', 'BPW21: from the PCB edge to the back of its case'),
    ('bpw_len', '3.7 mm', 'BPW21: back of the flange to the front of the window (datasheet: 3.0-3.4 + glass 0.3)'),
    ('bpw_d', '9.5 mm', 'BPW21: flange diameter (datasheet: 9.0-9.5, the tab sticks out 0.85)'),
    ('so_h', '6 mm', 'Sled: height of the standoffs under the PCB (THT leads up to 4.8 mm)'),
    ('tray_t', '3 mm', 'Sled: floor thickness'),
    ('tray_m', '3 mm', 'Sled: margin beside the PCB, left and right'),
    ('shelf_t', '4 mm', 'Shelf: thickness'),
    ('dome_lip', '3 mm', 'Shelf: height of the lips that key the dome'),
    ('rail_w', '5 mm', 'Shelf: rail width'),
    ('rail_h', '5 mm', 'Shelf: rail height'),
    ('rail_cl', '0.15 mm', 'Rails: dovetail clearance (normal to the faces; test_vodila: 0.15 ok)'),
    ('rail_land', '1 mm', 'Rails: vertical part at the bottom, above it 45 deg up to the top of the sled floor'),
    ('travel', '100 mm', 'Sled: travel forward out of the face'),
    ('sled_pos', '0 mm', 'Sled: displayed position (0 = nose flush with the face, up to travel)'),
    ('clamp_y', '72 mm', 'Sled: start of the channel for the carriage screw, in front of the head axis'),
    ('screw_dz', '16 mm', 'Lead screw: axis below the underside of the shelf'),
    ('knob_d', '30 mm', 'Lead screw: diameter of the knob at the back'),
    ('thread_cl', '0.25 mm', 'Lead screw: carriage nut thread clearance (print; test 0.15 ok, 18 mm carriage binds at 0.15)'),
    ('slide', '0.4 mm', 'Clearance of the sliding parts'),
    ('nose_w', '28 mm', 'Nose: width'),
    ('nose_up', '11 mm', 'Nose: height of the cap above the axis'),
    ('nose_ch', '12 mm', 'Nose: diameter of the BPW21 chamber (the flange with its tab reaches radius 5.6)'),
    ('nose_ap', '7 mm', 'Nose: aperture in front of the BPW21 window'),
    ('nose_front', '2 mm', 'Nose: wall in front of the window'),
    ('lead_w', '1.2 mm', 'Nose: groove for a BPW21 lead (width)'),
    ('lead_g', '0.8 mm', 'Nose: groove for a BPW21 lead (depth)'),
    ('lead_dx', '5.08 mm', 'BPW21: lead spacing'),
    # fasteners
    ('m3_d', '3.4 mm', 'Hole for an M3 screw'),
    ('cb_d', '6.5 mm', 'Counterbore for an M3 screw head'),
    ('ins_d', '4.0 mm', 'Hole for an M3 heat-set insert (CNC Kitchen)'),
    ('ins_l', '6 mm', 'Standard M3 heat-set insert (5.7 mm): the hole is ins_l + 1 mm deep'),
    ('ins_ls', '3 mm', 'Short M3 heat-set insert (3 mm): Nextion front'),
    ('nut_s', '5.8 mm', 'M3 nut (hex or square, 5.5 mm): slot width'),
    ('nut_h', '2.6 mm', 'M3 nut: slot thickness (hex 2.4 mm, square 1.8 mm)'),
    ('boss_d', '9 mm', 'Diameter of the bosses for nuts'),
    # LED plate and stand
    ('led_y', '235 mm', 'Stand: front face of the LED plate in front of the head axis (as displayed)'),
    ('led_dz', '0 mm', 'Stand: LED plate above the eyes (as displayed)'),
    ('lp_w', '60 mm', 'LED plate: width'),
    ('lp_h', '44 mm', 'LED plate: height'),
    ('lp_t', '8 mm', 'LED plate: thickness'),
    ('wl_a', '13 mm', 'White LED: board (width)'),
    ('wl_b', '14 mm', 'White LED: board (height)'),
    ('wl_t', '1.6 mm', 'White LED: board thickness'),
    ('wl_body', '9 mm', 'White LED: lens diameter'),
    ('tube_l', '45 mm', 'White LED: length of the tube in front of the plate (deep helmets, e.g. Optrel Panoramaxx)'),
    ('tube_od', '16 mm', 'White LED: outer diameter of the tube'),
    ('tube_id', '10.5 mm', 'White LED: inner diameter of the tube'),
    ('ir_dx', '32.5 mm', 'IR LED: spacing'),
    ('ir_d', '5.2 mm', 'IR LED: hole (5 mm LED)'),
    ('ir_fl', '6.3 mm', 'IR LED: counterbore for the flange'),
    ('post_w', '12 mm', 'Stand: post (left-right)'),
    ('post_d', '20 mm', 'Stand: post (front-back)'),
    ('post_adj', '25 mm', 'Stand: height adjustment +/- around eye level'),
    ('sfoot_l', '130 mm', 'Stand: foot (front-back)'),
    ('sfoot_w', '50 mm', 'Stand: foot (left-right)'),
    ('sfoot_t', '6 mm', 'Stand: foot thickness'),
    ('sfoot_slot', '80 mm', 'Stand: length of the slots in the foot (forward-back adjustment)'),
    # Nextion
    ('nx_l', '100.5 mm', 'Nextion: PCB length'),
    ('nx_w', '54.94 mm', 'Nextion: PCB height'),
    ('nx_hdx', '94.1 mm', 'Nextion: hole spacing (length)'),
    ('nx_hdy', '48.54 mm', 'Nextion: hole spacing (height)'),
    ('nx_aa_l', '73.44 mm', 'Nextion: active area (length)'),
    ('nx_aa_w', '48.96 mm', 'Nextion: active area (height)'),
    ('nx_aa_off', '2.42 mm', 'Nextion: centre of the active area off the PCB centre, towards the connector'),
    ('nx_stack', '3.9 mm', 'Nextion: LCD with touch panel above the PCB'),
    ('nx_back', '16 mm', 'Nextion: room behind the PCB (connector, cable)'),
    ('nx_wall', '2.4 mm', 'Nextion: case walls'),
    ('nx_tilt', '65 deg', 'Nextion: tilt of the display on the stand (from the horizontal)'),
]


def ensure_params():
    up = design.userParameters
    for name, expr, comment in PARAMS:
        if not up.itemByName(name):
            if expr.endswith('deg'):
                up.add(name, VI(expr), 'deg', comment)
            else:
                up.add(name, VI(expr), 'mm', comment)


def ev(expr):
    """Expression -> mm."""
    return units.evaluateExpression(expr, 'mm') * 10.0


def wpt(x, y, z):
    return adsk.core.Point3D.create(x / 10.0, y / 10.0, z / 10.0)


def component(name):
    """Fresh component under the root (identity transform: component space = world); an earlier build of the
    same part is deleted first."""
    for o in list(root.occurrences):
        if o.component.name == name:
            o.deleteMe()
    occ = root.occurrences.addNewComponent(adsk.core.Matrix3D.create())
    occ.component.name = name
    return occ.component, occ


def plane(comp, base, expr, name):
    """Offset construction plane: base 'xy' (Z = expr), 'xz' (Y = expr) or 'yz' (X = expr)."""
    b = {'xy': comp.xYConstructionPlane, 'xz': comp.xZConstructionPlane, 'yz': comp.yZConstructionPlane}[base]
    if abs(ev(expr)) < 1e-6:
        return b
    pi = comp.constructionPlanes.createInput()
    pi.setByOffset(b, VI(expr))
    p = comp.constructionPlanes.add(pi)
    p.name = name
    p.isLightBulbOn = False
    return p


class Sketch:
    """Sketch whose points are placed and dimensioned from world-coordinate expressions."""

    def __init__(self, comp, pl, name):
        self.sk = comp.sketches.add(pl)
        self.sk.name = name
        xd, yd = self.sk.xDirection, self.sk.yDirection
        self.h = max(range(3), key=lambda i: abs((xd.x, xd.y, xd.z)[i]))  # world axis of sketch horizontal
        self.v = max(range(3), key=lambda i: abs((yd.x, yd.y, yd.z)[i]))
        o = self.sk.sketchToModelSpace(adsk.core.Point3D.create(0, 0, 0))
        self.origin_world = (o.x * 10, o.y * 10, o.z * 10)
        self.dims = True

    def _world(self, c):
        w = list(self.origin_world)
        for a, e in c.items():
            w['xyz'.index(a)] = ev(e) if isinstance(e, str) else e
        return w

    def sp(self, c):
        return self.sk.modelToSketchSpace(wpt(*self._world(c)))

    def _dim(self, point, c):
        if not self.dims:
            return
        g = point.geometry
        for orient, idx in ((H, self.h), (V, self.v)):
            a = 'xyz'[idx]
            if a not in c or not isinstance(c[a], str):
                continue
            val = ev(c[a])
            if abs(val) < 1e-4:
                continue  # on the origin axis: leave free
            expr = c[a] if val > 0 else '-(%s)' % c[a]
            tp = adsk.core.Point3D.create(g.x + 0.3, g.y + 0.3, 0)
            try:
                d = self.sk.sketchDimensions.addDistanceDimension(self.sk.originPoint, point, orient, tp)
            except RuntimeError as err:
                if 'OVER_CONSTRAINTS' not in str(err):
                    raise
                continue
            d.parameter.expression = expr

    def rect(self, a, b):
        pa, pb = self.sp(a), self.sp(b)
        lines = self.sk.sketchCurves.sketchLines.addTwoPointRectangle(pa, pb)
        pts = [lines.item(i).startSketchPoint for i in range(lines.count)]
        ka = min(pts, key=lambda p: p.geometry.distanceTo(pa))
        kb = min(pts, key=lambda p: p.geometry.distanceTo(pb))
        self._dim(ka, a)
        self._dim(kb, b)
        return lines

    def poly(self, pts):
        """Closed polyline through world points (dicts); not dimensioned."""
        ls = self.sk.sketchCurves.sketchLines
        sp = [self.sp(p) for p in pts]
        first = prev = None
        for i in range(len(sp)):
            a = prev.endSketchPoint if prev else sp[i]
            b = sp[(i + 1) % len(sp)] if i < len(sp) - 1 else first.startSketchPoint
            ln = ls.addByTwoPoints(a, b)
            if first is None:
                first = ln
            prev = ln

    def circle(self, c, d_expr):
        cc = self.sk.sketchCurves.sketchCircles.addByCenterRadius(self.sp(c), ev(d_expr) / 20.0)
        g = cc.centerSketchPoint.geometry
        if self.dims:
            dd = self.sk.sketchDimensions.addDiameterDimension(cc, adsk.core.Point3D.create(g.x + 0.5, g.y + 0.5, 0))
            dd.parameter.expression = d_expr
        self._dim(cc.centerSketchPoint, c)
        return cc

    def ellipse(self, c, ra, rb, ax_a):
        """Ellipse centred at c with radius ra (expression) along world axis ax_a and rb across; ra >= rb."""
        cw = self._world(c)
        pa = list(cw)
        pa['xyz'.index(ax_a)] += ev(ra)
        # the in-plane axis that is not ax_a
        inplane = 'xyz'[self.h] if 'xyz'[self.h] != ax_a else 'xyz'[self.v]
        pb = list(cw)
        pb['xyz'.index(inplane)] += ev(rb)
        el = self.sk.sketchCurves.sketchEllipses.add(self.sk.modelToSketchSpace(wpt(*cw)),
                                                     self.sk.modelToSketchSpace(wpt(*pa)),
                                                     self.sk.modelToSketchSpace(wpt(*pb)))
        if self.dims:
            g = el.centerSketchPoint.geometry
            d1 = self.sk.sketchDimensions.addEllipseMajorRadiusDimension(el, adsk.core.Point3D.create(g.x + 1, g.y + 2, 0))
            d1.parameter.expression = ra
            d2 = self.sk.sketchDimensions.addEllipseMinorRadiusDimension(el, adsk.core.Point3D.create(g.x + 2, g.y + 1, 0))
            d2.parameter.expression = rb
            gc = self.sk.geometricConstraints
            ml = el.majorAxisLine
            if ml:
                if ax_a == 'xyz'[self.v]:
                    gc.addVertical(ml)
                else:
                    gc.addHorizontal(ml)
            if all(abs(ev(c[a]) if isinstance(c[a], str) else c[a]) < 1e-6 for a in c):
                gc.addCoincident(el.centerSketchPoint, self.sk.originPoint)
            else:
                self._dim(el.centerSketchPoint, c)
        return el

    def point(self, c):
        p = self.sk.sketchPoints.add(self.sp(c))
        if all(abs(ev(c[a]) if isinstance(c[a], str) else c[a]) < 1e-6 for a in c):
            self.sk.geometricConstraints.addCoincident(p, self.sk.originPoint)
        return p

    def profiles(self):
        return [self.sk.profiles.item(i) for i in range(self.sk.profiles.count)]

    def profile_at(self, c):
        """The smallest profile that contains world point c (in-plane coordinates)."""
        p = self.sp(c)
        best = None
        for pr in self.profiles():
            bb = pr.boundingBox
            if bb.minPoint.x - 1e-6 <= p.x <= bb.maxPoint.x + 1e-6 and bb.minPoint.y - 1e-6 <= p.y <= bb.maxPoint.y + 1e-6:
                area = pr.areaProperties().area
                if best is None or area < best[0]:
                    best = (area, pr)
        if best is None:
            raise RuntimeError('%s: no profile at %s' % (self.sk.name, c))
        return best[1]


def extrude(comp, profiles, op, dist, direction, name, body=None, start=None):
    """dist: expression, 'all', or ('to', entity). start: optional offset expression for the start plane."""
    coll = adsk.core.ObjectCollection.create()
    for p in (profiles if isinstance(profiles, (list, tuple)) else [profiles]):
        coll.add(p)
    ext = comp.features.extrudeFeatures
    inp = ext.createInput(coll, op)
    if dist == 'all':
        # 'through all' ignored the requested direction on side-plane sketches; a long distance cut is reliable
        inp.setOneSideExtent(adsk.fusion.DistanceExtentDefinition.create(VI('600 mm')), direction)
    else:
        inp.setOneSideExtent(adsk.fusion.DistanceExtentDefinition.create(VI(dist)), direction)
    if start is not None:
        inp.startExtent = adsk.fusion.OffsetStartDefinition.create(VI(start))
    if body is not None and op != NEW:
        inp.participantBodies = body if isinstance(body, list) else [body]
    f = ext.add(inp)
    f.name = name
    return f


def sym_extrude(comp, profiles, op, total, name, body=None):
    coll = adsk.core.ObjectCollection.create()
    for p in (profiles if isinstance(profiles, (list, tuple)) else [profiles]):
        coll.add(p)
    ext = comp.features.extrudeFeatures
    inp = ext.createInput(coll, op)
    inp.setSymmetricExtent(VI(total), True)
    if body is not None and op != NEW:
        inp.participantBodies = body if isinstance(body, list) else [body]
    f = ext.add(inp)
    f.name = name
    return f


def combine(comp, target, tools, op, name, keep=False):
    coll = adsk.core.ObjectCollection.create()
    for t in tools:
        coll.add(t)
    ci = comp.features.combineFeatures.createInput(target, coll)
    ci.operation = op
    ci.isKeepToolBodies = keep
    f = comp.features.combineFeatures.add(ci)
    f.name = name
    return f


def split_keep(comp, body, pl, keep_above, name):
    """Split body with a horizontal plane and delete the piece on the other side; returns the kept body."""
    si = comp.features.splitBodyFeatures.createInput(body, pl, True)
    f = comp.features.splitBodyFeatures.add(si)
    f.name = name
    keep = None
    for b in f.bodies:
        zc = (b.boundingBox.minPoint.z + b.boundingBox.maxPoint.z) / 2
        zp = pl.geometry.origin.z if hasattr(pl, 'geometry') else 0
        if (zc > zp) == keep_above:
            keep = b
    for b in list(f.bodies):
        if b != keep:
            comp.features.removeFeatures.add(b)
    return keep


def fillet_edges(comp, edges, r_expr, name):
    coll = adsk.core.ObjectCollection.create()
    for e in edges:
        coll.add(e)
    if coll.count == 0:
        raise RuntimeError('fillet %s: no edges' % name)
    fi = comp.features.filletFeatures.createInput()
    fi.edgeSetInputs.addConstantRadiusEdgeSet(coll, VI(r_expr), True)
    f = comp.features.filletFeatures.add(fi)
    f.name = name
    return f


def vertical_edges_at(body, corners, tol=0.05):
    out = []
    for e in body.edges:
        g = e.geometry
        if g is None or g.curveType != adsk.core.Curve3DTypes.Line3DCurveType or e.startVertex is None:
            continue
        s, t = e.startVertex.geometry, e.endVertex.geometry
        if abs(s.x - t.x) > 1e-5 or abs(s.y - t.y) > 1e-5:
            continue
        for cx, cy in corners:
            if abs(s.x * 10 - cx) < tol and abs(s.y * 10 - cy) < tol:
                out.append(e)
    return out


def report(name, body):
    bb = body.boundingBox
    print('%s: x %.1f..%.1f y %.1f..%.1f z %.1f..%.1f, volume %.1f cm3' % (
        name, bb.minPoint.x * 10, bb.maxPoint.x * 10, bb.minPoint.y * 10, bb.maxPoint.y * 10,
        bb.minPoint.z * 10, bb.maxPoint.z * 10, body.volume))


# ---------------------------------------------------------------------------------------------------------------
# Head shape: elliptical sections (Z, semi-axis along Y, semi-axis along X), lofted to a rounded crown.
HEAD_SECTIONS = [
    ('eye_z - chin_dz', 'neck_l/2', 'neck_w/2'),
    ('eye_z - 0.68*chin_dz', '0.80*head_l/2', '0.82*head_w/2'),
    ('eye_z - 0.36*chin_dz', '0.94*head_l/2', '0.94*head_w/2'),
    ('eye_z', '0.985*head_l/2', '0.985*head_w/2'),
    ('eye_z + band_dz', 'head_l/2', 'head_w/2'),
    ('eye_z + band_dz + 0.30*crown_h', '0.954*head_l/2', '0.954*head_w/2'),
    ('eye_z + band_dz + 0.55*crown_h', '0.835*head_l/2', '0.835*head_w/2'),
    ('eye_z + band_dz + 0.75*crown_h', '0.661*head_l/2', '0.661*head_w/2'),
    ('eye_z + band_dz + 0.90*crown_h', '0.436*head_l/2', '0.436*head_w/2'),
]
HEAD_TOP = 'eye_z + band_dz + crown_h'


def head_solid(comp, inset, tag):
    """Neck + lofted head as one body; inset = '0 mm' for the outside, 'wall' for the cavity (the cavity neck
    starts on top of the foot)."""
    sk_neck = Sketch(comp, plane(comp, 'xy', '0 mm' if inset == '0 mm' else 'foot_t', tag + ' vrat'), tag + ' vrat')
    sk_neck.ellipse({'x': '0 mm', 'y': '0 mm'}, 'neck_l/2 - %s' % inset, 'neck_w/2 - %s' % inset, 'y')
    z_neck_start = '0 mm' if inset == '0 mm' else 'foot_t'
    body = extrude(comp, sk_neck.profiles(), NEW, 'eye_z - chin_dz - %s' % z_neck_start, POS, tag + ' vrat').bodies.item(0)
    lf = comp.features.loftFeatures
    li = lf.createInput(JOIN)
    for i, (z, a, b) in enumerate(HEAD_SECTIONS):
        s = Sketch(comp, plane(comp, 'xy', z, '%s prerez %d' % (tag, i)), '%s prerez %d' % (tag, i))
        s.ellipse({'x': '0 mm', 'y': '0 mm'}, '%s - %s' % (a, inset), '%s - %s' % (b, inset), 'y')
        li.loftSections.add(s.profiles()[0])
    st = Sketch(comp, plane(comp, 'xy', '%s - %s' % (HEAD_TOP, inset), tag + ' teme'), tag + ' teme')
    tp = st.point({'x': '0 mm', 'y': '0 mm'})
    sec = li.loftSections.add(tp)
    sec.setPointTangentEndCondition(VI('1'))
    li.isSolid = True
    li.participantBodies = [body]
    f = lf.add(li)
    f.name = tag + ' glava'
    return f.bodies.item(0) if f.bodies.count else body


def head_axes(z_expr, inset_mm=0.0):
    """Approximate semi-axes (a along Y, b along X) of the head section at height z (linear between sections)."""
    z = ev(z_expr) if isinstance(z_expr, str) else z_expr
    secs = [(ev(zz), ev(a) - inset_mm, ev(b) - inset_mm) for zz, a, b in HEAD_SECTIONS]
    for (z0, a0, b0), (z1, a1, b1) in zip(secs, secs[1:]):
        if z0 <= z <= z1:
            t = (z - z0) / (z1 - z0)
            return a0 + t * (a1 - a0), b0 + t * (b1 - b0)
    raise ValueError('z %.1f outside the head sections' % z)


def head_half_y(z_expr, x, inset_mm=0.0):
    """Approximate |Y| of the head surface at height z and lateral x."""
    a, b = head_axes(z_expr, inset_mm)
    return a * math.sqrt(max(0.0, 1 - (x / b) ** 2))


def inside_head(z_expr, x, y, inset_mm=0.0):
    """< 1 when (x, y) lies inside the head section at height z."""
    a, b = head_axes(z_expr, inset_mm)
    return (x / b) ** 2 + (y / a) ** 2


def shelf_screws():
    """Shelf screw positions (X, Y in mm): on the cavity wall at the rim of the lower head, 40 deg off the X axis,
    moved in so the bosses reach 2 mm into the wall."""
    a, b = head_axes(Z_SHELF_BOT, ev('wall'))
    e = ev('boss_d') / 2 - 2.0
    t = math.radians(40)
    x, y = (b - e) * math.cos(t), (a - e) * math.sin(t)
    return [(sx * x, sy * y) for sx in (-1, 1) for sy in (-1, 1)]


def mm(v):
    return '%.3f mm' % v


# Dovetail between the shelf rails and the sled floor. Cross-section in (u, z): u from the sled side edge into the
# sled, z from the shelf top (= sled bottom). The sled edge is vertical for rail_land, then 45 deg inwards up to the
# top of the floor (tray_t); the rail follows it at rail_cl normal to the faces, so the sled lifts at most
# rail_cl * sqrt(2) and moves sideways rail_cl (on the vertical land). No knife edge on the sled, no acute corner
# at the root of the rail (first layer, stringing).
def dovetail_rail_uz(cl_mm=None, w_mm=None, h_mm=None):
    """Rail cross-section (u, z), u < 0 is outside the sled."""
    cl = ev('rail_cl') if cl_mm is None else cl_mm
    w = ev('rail_w') if w_mm is None else w_mm
    h = ev('rail_h') if h_mm is None else h_mm
    land, t = ev('rail_land'), ev('tray_t')
    k = cl * (math.sqrt(2) - 1)
    return [(-cl - w, 0.0), (-cl, 0.0), (-cl, land + k), (t - land - k, t + cl), (t - land - k, h), (-cl - w, h)]


def dovetail_sled_cut_uz():
    """Material removed from a sled side edge (u, z): the 45 deg face from rail_land up, run 0.2 mm past the top."""
    land, t = ev('rail_land'), ev('tray_t')
    return [(0.0, land), (t - land + 0.2, t + 0.2), (-1.0, t + 0.2), (-1.0, land)]


def dovetail_poly(s, uz, x_edge, inward, z0):
    """Draw a (u, z) section on an XZ sketch: X = x_edge + inward * u, Z = z0 + z."""
    s.poly([{'x': x_edge + inward * u, 'z': z0 + z} for u, z in uz])


# Board and sled (world). The board front edge (BPW21 end) is at Y = Y_EDGE, which moves with sled_pos.
Z_PCB_TOP = '(eye_z - bpw_z)'
Z_PCB_BOT = '(eye_z - bpw_z - pcb_t)'
Z_TRAY_TOP = '(eye_z - bpw_z - pcb_t - so_h)'          # top of the tray floor
Z_SHELF_TOP = '(eye_z - bpw_z - pcb_t - so_h - tray_t)'  # = tray bottom
Z_SHELF_BOT = '(eye_z - bpw_z - pcb_t - so_h - tray_t - shelf_t)'
NOSE_L = '(bpw_gap + bpw_len + 0.8 mm + nose_front)'  # board edge to nose front face
Y_FACE = '(0.985*head_l/2)'                            # |Y| of the face at eye level
Y_EDGE0 = '(-%s + %s)' % (Y_FACE, NOSE_L)              # board front edge, sled retracted
Y_EDGE = '(%s - sled_pos)' % Y_EDGE0
X_PCB_L = '(-(pcb_w/2 + bpw_off))'                     # board left edge (X), BPW21 on X = 0
X_PCB_R = '(pcb_w/2 - bpw_off)'
X_TRAY_L = '(-(pcb_w/2 + bpw_off + tray_m))'
X_TRAY_R = '(pcb_w/2 - bpw_off + tray_m + 1.5 mm)'     # +1.5: WAGO J1 sticks out past the right edge
TRAY_BACK = '(pcb_l + 2 mm)'                           # tray length behind the board edge

# Sled drive: a printed lead screw (TR16x4, left hand: clockwise seen from behind moves the sled forward) on the head
# axis under the shelf, knob outside the back of the head. The carriage on the screw reaches up through a slot in the
# shelf and is screwed to the sled (M3 x 10 from the top, head in the sled's channel).
Z_AX = '(%s - screw_dz)' % Z_SHELF_BOT                 # screw axis
CAR_L = '18 mm'                                        # carriage length along the screw
Y_LINK0 = '(travel - clamp_y - 2 mm)'                  # middle of the carriage (link screw), sled retracted
Y_LINK = '(%s - sled_pos)' % Y_LINK0
Y_LOCK = '(%s - 11 mm)' % Y_FACE                       # middle of the lock plate in the back boss
Y_BOSS = '(%s - 8.7 mm)' % Y_LOCK                      # inner face of the back boss
Y_FB = '(-%s + 12.5 mm)' % Y_FACE                      # face of the front bearing block
Y_KNOB = Y_FACE                                        # inner face of the knob

# Board mounting holes (KiCad H1..H5) relative to the board front edge: (X world, Y from edge)
# X = y_kicad - 126.9 (BPW21 at y 126.9), Y = x_kicad - 100.
HOLES = {
    'H1': ('-22.9 mm', '4 mm'),
    'H2': ('19.1 mm', '4 mm'),
    'H3': ('-22.9 mm', '86 mm'),
    'H4': ('19.1 mm', '124 mm'),
    'H5': ('4.42 mm', '165.81 mm'),
}

# LED plate in front of the helmet (world, as displayed): the plate faces +Y (towards the helmet).
LED_Y = '(-led_y)'                       # front face of the plate (Y)
LED_Z = '(eye_z + led_dz)'               # LED axis
X_TAB = '(-(lp_w/2 + 12 mm))'            # outer face of the mounting tab = inner face of the post
X_POST = '(-(lp_w/2 + 12 mm + post_w/2))'
Y_POST = '(-led_y - lp_t/2)'
TAB_HZ = '10 mm'                         # half height of the mounting tab and of its key; the post slot is this much
                                         # longer at both ends, so the key does not eat the +-post_adj range
# white LED cover: two M3 x 10 on a diagonal (x, z from LED_Z in mm), clear of the LED pocket, the IR LEDs and the
# cable channel; inserts in the back of the plate
COVER_T = '4 mm'
COVER_SCREWS = [(-9.5, 11.0), (9.5, -11.0)]
COVER_HZ = '14.5 mm'  # cover half height (half width 12.5 mm)

# Nextion case, modelled lying flat (screen up) right of the head. The connector end of the board is -X (14 mm room
# for the plug and the cable); the active area is nx_aa_off off the board centre towards the connector end (-X),
# as in all three views of NX4832K035_dimension.pdf.
NX_CX = '260 mm'
NX_X0 = '(260 mm - nx_l/2)'                          # board edge, connector side
NX_X1 = '(260 mm + nx_l/2)'
CASE_X0 = '(260 mm - nx_l/2 - 15 mm - nx_wall)'      # case outside, connector end
CASE_X1 = '(260 mm + nx_l/2 + 1 mm + nx_wall)'
CASE_Y = '(nx_w/2 + 1 mm + nx_wall)'
NX_ZB = '(2 mm + nx_back)'                           # board back face = split between back cover and bezel
NX_ZF = '(2 mm + nx_back + 1.6 mm)'                  # board front face
NX_ZI = '(2 mm + nx_back + 1.6 mm + nx_stack + 0.2 mm)'  # inside of the front plate
NX_ZT = '(2 mm + nx_back + 1.6 mm + nx_stack + 2.2 mm)'  # front face


def nx_holes():
    return [(sx + 'nx_hdx/2', sy + 'nx_hdy/2') for sx in ('-', '') for sy in ('-', '')]


def case_outline(s, inset):
    s.rect({'x': '%s + %s' % (CASE_X0, inset), 'y': '-%s + %s' % (CASE_Y, inset)},
           {'x': '%s - %s' % (CASE_X1, inset), 'y': '%s - %s' % (CASE_Y, inset)})


def case_corners():
    x0, x1, y = ev(CASE_X0), ev(CASE_X1), ev(CASE_Y)
    return [(x0, -y), (x1, -y), (x0, y), (x1, y)]
