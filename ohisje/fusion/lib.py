"""Helpers for building the ADF tester enclosure in Fusion from User Parameters.

All coordinates are world millimetres in the upright layout: X across the board, Y depth (board rear face at
Y = 0, components toward -Y), Z up (board bottom end at Z = 0, BPW21 on top). Every position is given as an
expression string, so sketches carry dimensions that follow the User Parameters.
Run through run_part.py from the Fusion MCP / Scripts dialog.
"""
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
POS = adsk.fusion.ExtentDirections.PositiveExtentDirection
NEG = adsk.fusion.ExtentDirections.NegativeExtentDirection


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
    if expr in ('0', '0 mm'):
        return b
    pi = comp.constructionPlanes.createInput()
    pi.setByOffset(b, VI(expr))
    p = comp.constructionPlanes.add(pi)
    p.name = name
    p.isLightBulbOn = False
    return p


class Sketch:
    """Sketch whose points are placed and dimensioned from world-coordinate expressions."""

    def __init__(self, comp, pl, name, axes):
        # axes: the two world axes in the plane, e.g. 'xy', 'xz', 'yz'; the third coordinate is the plane's
        self.sk = comp.sketches.add(pl)
        self.sk.name = name
        self.axes = axes
        xd, yd = self.sk.xDirection, self.sk.yDirection
        self.h = max(range(3), key=lambda i: abs((xd.x, xd.y, xd.z)[i]))  # world axis of sketch horizontal
        self.v = max(range(3), key=lambda i: abs((yd.x, yd.y, yd.z)[i]))
        o = self.sk.sketchToModelSpace(adsk.core.Point3D.create(0, 0, 0))
        self.origin_world = (o.x * 10, o.y * 10, o.z * 10)

    def _world(self, c):
        """c: dict axis-letter -> expression for the two in-plane axes."""
        w = list(self.origin_world)
        for a, e in c.items():
            w['xyz'.index(a)] = ev(e)
        return w

    def sp(self, c):
        return self.sk.modelToSketchSpace(wpt(*self._world(c)))

    def _dim(self, point, c):
        g = point.geometry
        for orient, idx in ((H, self.h), (V, self.v)):
            a = 'xyz'[idx]
            if a not in c:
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
                # Fusion already tied this point (inferred alignment with an earlier point); keep that
                print('  %s: %s = %s already constrained' % (self.sk.name, a, c[a]))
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

    def circle(self, c, d_expr):
        cc = self.sk.sketchCurves.sketchCircles.addByCenterRadius(self.sp(c), ev(d_expr) / 20.0)
        g = cc.centerSketchPoint.geometry
        dd = self.sk.sketchDimensions.addDiameterDimension(cc, adsk.core.Point3D.create(g.x + 0.5, g.y + 0.5, 0))
        dd.parameter.expression = d_expr
        self._dim(cc.centerSketchPoint, c)
        return cc

    def profiles(self):
        return [self.sk.profiles.item(i) for i in range(self.sk.profiles.count)]


def extrude(comp, profiles, op, dist, direction, name, body=None):
    coll = adsk.core.ObjectCollection.create()
    for p in profiles:
        coll.add(p)
    ext = comp.features.extrudeFeatures
    inp = ext.createInput(coll, op)
    if dist == 'all':
        inp.setOneSideExtent(adsk.fusion.ThroughAllExtentDefinition.create(), direction)
    else:
        inp.setOneSideExtent(adsk.fusion.DistanceExtentDefinition.create(VI(dist)), direction)
    if body is not None and op != NEW:
        inp.participantBodies = [body]
    f = ext.add(inp)
    f.name = name
    return f


def fillet_vertical(comp, body, corners, r_expr, name):
    """Round the vertical edges of `body` that run through the given (x, y) corner points (mm)."""
    edges = adsk.core.ObjectCollection.create()
    for e in body.edges:
        if e.geometry.curveType != adsk.core.Curve3DTypes.Line3DCurveType:
            continue
        s, t = e.startVertex.geometry, e.endVertex.geometry
        if abs(s.x - t.x) > 1e-5 or abs(s.y - t.y) > 1e-5:
            continue
        for cx, cy in corners:
            if abs(s.x * 10 - cx) < 0.01 and abs(s.y * 10 - cy) < 0.01:
                edges.add(e)
    if edges.count == 0:
        raise RuntimeError('fillet %s: no vertical edges found at %s' % (name, corners))
    fi = comp.features.filletFeatures.createInput()
    fi.edgeSetInputs.addConstantRadiusEdgeSet(edges, VI(r_expr), True)
    f = comp.features.filletFeatures.add(fi)
    f.name = name
    return edges.count


# Board mounting holes (KiCad H1..H5) in world X/Z, mm: X = STEP_y - 25, Z = 170 - STEP_x.
HOLES = {
    'H1': ('21 mm', '166 mm'),
    'H2': ('-21 mm', '166 mm'),
    'H3': ('21 mm', '84 mm'),
    'H4': ('-21 mm', '46 mm'),
    'H5': ('-6.32 mm', '4.19 mm'),
}
# RV1 (Bourns 3296W) adjusting screw, world X/Z
TRIM = ('-21.63 mm', '78.5 mm')

# frequently used expressions
OUT_X = 'pcb_w/2 + gap + wall'          # outer half width of the tower
IN_X = 'pcb_w/2 + gap'                  # inner half width
FRONT_OUT = '-(pcb_t + front_h + wall)'  # front outer face (Y)
FRONT_IN = '-(pcb_t + front_h)'          # front inner face (Y)
SPLIT = '-pcb_t'                         # front / rear shell split = board front face
REAR_IN = 'back_h'                       # rear inner face (Y)
REAR_OUT = 'back_h + wall'               # rear outer face (Y)
Z_BOT = '-bot_clear'                     # tower bottom = base top
TOWER_H = 'bot_clear + pcb_l + top_gap + top_t'
CAVITY_H = 'bot_clear + pcb_l + top_gap'
Z_TOP_IN = 'pcb_l + top_gap'             # underside of the top wall
BOSS_X = 'pcb_w/2 + gap - so_d/2 + 0.5 mm'           # tower-to-base bosses, |X|
BOSS_Y_FRONT = '-(pcb_t + front_h - so_d/2 + 0.5 mm)'
BOSS_Y_REAR = 'back_h - so_d/2 + 0.5 mm'
BASE_YC = '((back_h - pcb_t - front_h)/2)'           # base centred under the tower
