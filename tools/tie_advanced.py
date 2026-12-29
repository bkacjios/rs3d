# The TIE Advanced x1 of src/craft/tie_advanced.c: made from nothing here, no data of the game in it.
#   blender -b --factory-startup -P tools/tie_advanced.py -- <out folder>
# Writes tie_advanced_model.h for src/craft (the package's two files, as main/object.c loads them), and for a look tie_advanced.blend, the
# texture and the two files on their own. The right half is modelled; the left is its mirror image and shares the texture.
# Measured from plan views; the unit is the game's (the cockpit's radius is 2.9). Blender: x right, y forward, z up. Game: y down, z forward.
import bpy, bmesh, math, os, struct, sys
import numpy as np
from mathutils import Vector

OUT = sys.argv[sys.argv.index('--') + 1]
SIZE, OVER = 256, 4         # of the texture; it is baked so many times larger
NAME = 'tie_advanced'

bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene

# ---- colours ----
# As the game's TIEs have it: the texture is grey, with worn plates and small parts, and the light is in the corners' colours (tint).
class Nodes:
    def __init__(self, m):
        self.t = m.node_tree
    def new(self, kind): return self.t.nodes.new(kind)
    def math(self, op, *args):
        n = self.new('ShaderNodeMath')
        n.operation = op
        for i, a in enumerate(args):
            if isinstance(a, (int, float)):
                n.inputs[i].default_value = a
            else:
                self.t.links.new(a, n.inputs[i])
        return n.outputs[0]
    def noise(self, x, y, z):
        c, n = self.new('ShaderNodeCombineXYZ'), self.new('ShaderNodeTexWhiteNoise')
        for i, a in enumerate((x, y, z)):
            self.t.links.new(a, c.inputs[i])
        self.t.links.new(c.outputs[0], n.inputs['Vector'])
        return n.outputs['Value']
    def xyz(self, out):
        s = self.new('ShaderNodeSeparateXYZ')
        self.t.links.new(out, s.inputs[0])
        return s.outputs
    def cell(self, a, size, shift=0.0): return self.math('FLOOR', self.math('ADD', self.math('DIVIDE', a, size), shift))
    def inside(self, a, size, shift=0.0): return self.math('FRACT', self.math('ADD', self.math('DIVIDE', a, size), shift))

def worn(n, grey, plates, parts, seams):
    x, y, z = n.xyz(n.new('ShaderNodeTexCoord').outputs['Object'])
    nx, ny, nz = n.xyz(n.new('ShaderNodeNewGeometry').outputs['Normal'])
    row = n.cell(y, 2.3)
    half = n.math('MULTIPLY', row, .37)
    v = n.math('ADD', 1 - plates, n.math('MULTIPLY', n.noise(n.cell(x, 1.9, half), row, n.cell(z, 1.5)), 2 * plates))
    for a, normal in ((n.inside(x, 1.9, half), nx), (n.inside(y, 2.3), ny), (n.inside(z, 1.5), nz)):       # the gaps between plates
        on = n.math('MULTIPLY', n.math('LESS_THAN', a, .05), n.math('LESS_THAN', n.math('ABSOLUTE', normal), .45))
        v = n.math('MULTIPLY', v, n.math('SUBTRACT', 1, n.math('MULTIPLY', on, seams)))
    small = n.noise(n.cell(x, .36, .3), n.cell(y, .46, .1), n.cell(z, .34, .2))
    v = n.math('MULTIPLY', v, n.math('SUBTRACT', 1, n.math('MULTIPLY', n.math('GREATER_THAN', small, 1 - parts), .55)))
    v = n.math('MULTIPLY', v, n.math('ADD', 1, n.math('MULTIPLY', n.math('LESS_THAN', small, parts), .45)))
    grit = n.noise(n.cell(x, .13), n.cell(y, .13), n.cell(z, .13))
    v = n.math('MULTIPLY', v, n.math('ADD', .89, n.math('MULTIPLY', grit, .22)))
    return n.math('MULTIPLY', v, grey)

def cells(n):                           # the solar panels: a grid of small dull squares
    x, y, z = n.xyz(n.new('ShaderNodeTexCoord').outputs['Object'])
    slant = n.math('ADD', 1, n.math('MULTIPLY', n.math('GREATER_THAN', n.math('ABSOLUTE', z), 1.87), .42))
    a = n.math('GREATER_THAN', n.inside(y, .42), .42)
    b = n.math('GREATER_THAN', n.inside(n.math('MULTIPLY', z, slant), .42), .42)
    return n.math('ADD', .006, n.math('MULTIPLY', n.math('MULTIPLY', a, b), .050))

def material(name, colour, glow=0.0, wear=None):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    s = next(n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    s.inputs['Base Color'].default_value = (*colour, 1)
    s.inputs['Roughness'].default_value = 1
    s.inputs['Specular IOR Level'].default_value = 0
    if glow:
        s.inputs['Emission Color'].default_value = (*colour, 1)
        s.inputs['Emission Strength'].default_value = glow
    if wear is not None:
        n = Nodes(m)
        c = n.new('ShaderNodeCombineColor')
        v = cells(n) if wear == 'cells' else worn(n, colour[0], *wear)
        for i in range(3):
            m.node_tree.links.new(v, c.inputs[i])
        m.node_tree.links.new(c.outputs[0], s.inputs['Base Color'])
    return m

M = {n: material(n, *a) for n, a in {
    'hull': ((.44,) * 3, 0, (.10, .055, .42)), 'light': ((.60,) * 3, 0, (.07, .04, .30)), 'frame': ((.50,) * 3, 0, (.07, .02, .25)),
    'dark': ((.10,) * 3, 0, (.3, .2, .3)), 'bezel': ((.085,) * 3, 0, (.25, .10, .2)), 'bar': ((.33,) * 3, 0, (.2, .1, .2)), 'line': ((.045,) * 3,), 'panel': ((.02,) * 3, 0, 'cells'), 'slit': ((.004,) * 3,), 'glass': ((.006,) * 3,),
    'red': ((1.0, .05, .025), .9)}.items()}

BODY, WINGS = 0, 1                      # which of the two pictures
atlas = BODY
class Mesh:
    def __init__(self):
        self.v, self.f, self.m, self.a = [], [], [], []
    def face(self, pts, mat='hull', out=None):      # out: a direction it has to face
        pts = [Vector(p) for p in pts]
        if out is not None:
            n = (pts[1] - pts[0]).cross(pts[2] - pts[0])
            if len(pts) == 4:
                n += (pts[2] - pts[0]).cross(pts[3] - pts[0])
            if n.dot(Vector(out)) < 0:
                pts.reverse()
        i = len(self.v)
        self.v += pts
        self.f.append(list(range(i, i + len(pts))))
        self.m.append(mat)
        self.a.append(atlas)
    def hull(self, a, b, mat='hull', ends=(1, 1)):  # between two outlines with the same number of points
        mid = sum((Vector(p) for p in [*a, *b]), Vector()) / (2 * len(a))
        n = len(a)
        for i in range(n):
            q = [a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]]
            self.face(q, mat, sum((Vector(p) for p in q), Vector()) / 4 - mid)
        for o, on in ((a, ends[0]), (b, ends[1])):
            if on:
                c = sum((Vector(p) for p in o), Vector()) / n
                for k in range(0, n - 2, 2):
                    self.face([o[0], *o[k + 1:k + 4]] if k + 3 < n else [o[0], o[k + 1], o[k + 2]], mat, c - mid)
    def make(self, name):
        me = bpy.data.meshes.new(name)
        me.from_pydata(self.v, [], self.f)
        used = sorted(set(self.m))
        for u in used:
            me.materials.append(M[u])
        for p, m in zip(me.polygons, self.m):
            p.material_index = used.index(m)
        o = bpy.data.objects.new(name, me)
        scene.collection.objects.link(o)
        return o

def lerp(a, b, t): return a + (b - a) * t

low, high = Mesh(), Mesh()              # the model; what its texture shows
def both(f):
    f(low), f(high)

# ---- the cockpit ----
BALL = [(2.95, 0.0), (2.88, 1.15), (2.62, 2.12), (1.78, 2.84), (.65, 3.29), (-.65, 3.29), (-1.9, 2.76), (-2.85, 1.76), (-3.25, .8)]   # radius 3.35
SEG = 8                                 # of the half
def ball(m, y, r, k, n=SEG):
    a = math.pi * k / n
    return Vector((r * math.sin(a), y, r * math.cos(a)))
def cockpit(m):
    for (y0, r0), (y1, r1) in zip(BALL, BALL[1:]):
        for k in range(SEG):
            q = [ball(m, y0, r0, k), ball(m, y0, r0, k + 1), ball(m, y1, r1, k + 1), ball(m, y1, r1, k)]
            if r0 == 0:
                q = [q[0], q[2], q[3]]
            m.face(q, 'bezel' if m is high and y1 >= 1.9 else 'hull', sum(q, Vector()) / len(q) - Vector((0, -1, 0)))
both(cockpit)

def strip(pts, width, mat, lift, up):   # a band along a line, for the texture only
    for a, b in zip(pts, pts[1:]):
        a, b = Vector(a), Vector(b)
        n = Vector(up(a + (b - a) / 2) if callable(up) else up).normalized()
        s = (b - a).cross(n).normalized() * width / 2
        high.face([a - s + n * lift, a + s + n * lift, b + s + n * lift, b - s + n * lift], mat, n)

def window(r, a):                       # a point on the glass, a from the top
    y = np.interp(r, [0, 1.15, 2.12], [2.95, 2.88, 2.62])
    return Vector((r * math.sin(a), y, r * math.cos(a)))
FWD = (0, 1, 0)
arc = [math.pi * k / 24 for k in range(25)]
# As the window of the game's Interceptor: a dark ring of machinery, the panes in its upper half, a round one in the middle.
def pane(r0, r1, a0, a1, mat='glass', lift=.05, n=6):
    for k in range(n):
        a, b = lerp(a0, a1, k / n), lerp(a0, a1, (k + 1) / n)
        high.face([window(*p) + Vector((0, lift, 0)) for p in ((r0, a), (r1, a), (r1, b), (r0, b))], mat, FWD)
strip([window(2.14, a) for a in arc], .16, 'light', .05, FWD)          # around it
strip([window(1.98, a) for a in arc], .12, 'line', .06, FWD)
pane(.02, .88, 0, math.pi, n=16)
strip([window(.93, a) for a in arc], .12, 'light', .08, FWD)
D = math.radians
pane(1.03, 1.68, D(8), D(42))
pane(1.03, 1.68, D(51), D(88))
for a in (0, 46.5, 92):                 # what holds the round one
    strip([window(.96, D(a)), window(1.80, D(a))], .11, 'bar', .08, FWD)
for a in (118, 146, 180):
    strip([window(.96, D(a)), window(1.90, D(a))], .15, 'dark', .08, FWD)
for a, r0, r1 in ((104, 1.12, 1.62), (131, 1.2, 1.75), (162, 1.15, 1.6)):
    pane(r0, r1, D(a - 8), D(a + 8), 'line')
    strip([window((r0 + r1) / 2, D(a - 5)), window((r0 + r1) / 2, D(a + 5))], .10, 'bar', .08, FWD)
strip([window(1.80, a) for a in arc[13:]], .08, 'bar', .06, FWD)
for a in (24, 156):                     # fittings on the ring around
    p = [ball(high, y, q, 0) for y, q in ((2.62, 2.12), (1.78, 2.84))]
    turn = lambda v, w: Vector((v.z * math.sin(w), v.y, v.z * math.cos(w)))
    strip([turn(p[0].lerp(p[1], .15), D(a)), turn(p[0].lerp(p[1], .8), D(a))], .42, 'line', .05, lambda v: v)
    strip([turn(p[0].lerp(p[1], .25), D(a)), turn(p[0].lerp(p[1], .7), D(a))], .26, 'light', .08, lambda v: v)
def skin(a, b):                         # on the ball: a round the axis from the top, b from the front
    r = 3.35
    return Vector((r * math.sin(b) * math.sin(a), r * math.cos(b), r * math.sin(b) * math.cos(a)))
for b in (.98, 1.32, 1.95):
    strip([skin(a, b) * .985 for a in arc], .07, 'line', .05, lambda p: p)
for a in (.55, 1.0, 2.1, 2.6):
    strip([skin(a, b) * .985 for b in np.linspace(.85, 1.95, 7)], .07, 'line', .05, lambda p: p)
# the hatch on top, with its slits
UP = (0, 0, 1)
def dome(x, y): return 3.5 - .40 * math.hypot(x, y) / 1.6
def hatch(m):
    o = lambda r, z: [(r * math.sin(math.pi * k / 8), r * math.cos(math.pi * k / 8), z) for k in range(9)]
    a, b = o(1.78, 2.72), o(1.6, 3.10)
    for k in range(8):
        c = math.pi * (k + .5) / 8
        m.face([a[k], a[k + 1], b[k + 1], b[k]], 'light', (math.sin(c), math.cos(c), .4))
    for k in range(0, 8, 2):
        m.face([(0, 0, 3.5), *b[k:k + 3]], 'hull', UP)
both(hatch)
strip([(1.4 * math.sin(a), 1.4 * math.cos(a), dome(0, 1.4)) for a in arc], .10, 'line', .03, UP)
for x, y in ((.38, 1.0), (.88, .72)):
    strip([(x, y * k / 3, dome(x, y * k / 3)) for k in range(-3, 4)], .27, 'slit', .05, UP)
# the guns
def gun(m):
    o = lambda y, s: [(1.02 + sx * s, y, -2.34 + sz * s) for sx, sz in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    m.hull(o(1.6, .17), o(2.8, .11), 'bar', (0, 1))
both(gun)

# ---- the arms ----
REACH = 6.86                            # from the cockpit to the wing
def arm(x):
    t = (x - 2.0) / REACH
    h, f = lerp(2.05, 1.05, t), lerp(1.5, 1.15, t)
    b = lerp(1.1, .4, t)                # its back slopes down into the hull
    return [(x, f, -h * .5), (x, f, h * .5), (x, f - .5, h), (x, -.2, h), (x, -2.2, b), (x, -2.2, -b), (x, -.2, -h), (x, f - .5, -h)]
def on_arm(x, s, y=0): return Vector((x, lerp(1.5, 1.15, (x - 2) / REACH) + y, s))      # its front
HOLE = [(4.0, .56), (6.3, .27), (6.3, -.27), (4.0, -.56)]           # the opening in its front, and how deep
def opening(m, out, rim, deep, face):   # a side with a hole in it
    out, rim, deep = ([Vector(p) for p in l] for l in (out, rim, deep))
    c = sum(deep, Vector()) / 4
    f = Vector(face)
    for i in range(4):
        k = (i + 1) % 4
        m.face([out[i], out[k], rim[k], rim[i]], 'hull', f)
        q = [rim[i], rim[k], deep[k], deep[i]]
        n = c - sum(q, Vector()) / 4
        m.face(q, 'dark', n - f * n.dot(f) / f.dot(f))
    m.face(deep, 'line', f)
def on_slope(x, t, s, y=0):             # on the back of the arm: t 0 at the crest, 1 at the hull; y how deep
    a, b = Vector(arm(x)[3]), Vector(arm(x)[4])
    p = a.lerp(b, t) + Vector((0, -.38, .92)) * y
    return Vector((p.x, p.y, p.z * s))
REAR = [(3.5, .13), (6.1, .13), (5.8, .74), (3.7, .74)]             # the opening in it, above and below
def arms(m):
    a, b = arm(2.0), arm(8.86)
    n = len(a)
    mid = sum((Vector(p) for p in a + b), Vector()) / (2 * n)
    for i in (1, 2, 4, 6, 7):
        q = [a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]]
        m.face(q, 'hull', sum((Vector(p) for p in q), Vector()) / 4 - mid)
    opening(m, [a[1], b[1], b[0], a[0]], [on_arm(*p) for p in HOLE], [on_arm(lerp(5.1, p[0], .93), p[1] * .9, -.75) for p in HOLE], FWD)
    for s in (1, -1):
        opening(m, [on_slope(x, t, s) for x, t in ((2.0, 0), (8.86, 0), (8.86, 1), (2.0, 1))], [on_slope(*p, s) for p in REAR],
                [on_slope(lerp(4.8, x, .94), lerp(.43, t, .88), s, -.5) for x, t in REAR], (0, -.38, .92 * s))
both(arms)
strip([on_arm(4.2, .24, -.75), on_arm(6.1, .11, -.75)], .11, 'hull', .10, FWD)      # pipes in it
strip([on_arm(4.2, -.26, -.75), on_arm(6.1, -.10, -.75)], .09, 'hull', .10, FWD)
for x in (4.5, 5.1, 5.7):
    strip([on_arm(x, -.5, -.75), on_arm(x, .5, -.75)], .16, 'dark', .14, FWD)
for s in (1, -1):                       # and in those behind
    back_of = (0, -.38, .92 * s)
    for t0, w in ((.30, .15), (.56, .12)):
        strip([on_slope(3.8, t0, s, -.5), on_slope(5.7, t0, s, -.5)], w, 'hull', .10, back_of)
    for x in (4.1, 4.6, 5.1, 5.6):
        strip([on_slope(x, .17, s, -.5), on_slope(x, .70, s, -.5)], .14, 'dark', .14, back_of)
    for t0 in (.07, .82):               # its rim
        strip([on_slope(3.4, t0, s), on_slope(6.2, t0, s)], .12, 'light', .03, back_of)
for x in (3.05, 6.9):
    for i in (0, 1, 2, 3, 5, 6, 7):
        a, b = Vector(arm(x)[i]), Vector(arm(x)[(i + 1) % 8])
        mid = (a + b) / 2
        strip([a, b], .08, 'line', .03, (0, mid.y + .3, mid.z))

# ---- the hull behind: broad and flat, its back edge round ----
EDGE, R = 8.86, 10.2
def back(x): return -(10.0 - (R - math.sqrt(R * R - x * x)))
def deck(x, t):                         # t 0 at the arms, 1 at the back edge
    u = x / EDGE
    h = lerp(1.6 * (1 - .72 * u ** .9), lerp(.92, .16, u), t ** 1.3)
    return Vector((x, lerp(-1.0, back(x), t), h))
def flip(p): return Vector((p[0], p[1], -p[2]))
def hull(m, xs, ts):
    for x0, x1 in zip(xs, xs[1:]):
        for t0, t1 in zip(ts, ts[1:]):
            q = [deck(x0, t0), deck(x1, t0), deck(x1, t1), deck(x0, t1)]
            m.face(q, 'hull', (0, 0, 1))
            m.face([flip(p) for p in q], 'hull', (0, 0, -1))
        a, b = deck(x0, 1), deck(x1, 1)
        m.face([a, b, flip(b), flip(a)], 'frame', (0, -1, 0))
XS, TS = (1.2, 3.3, 5.3, 7.0, EDGE), (0, .33, .68, 1)
both(lambda m: hull(m, XS, TS))
def low_deck(x, t):                     # on the model's flat faces, not the curve
    g = lambda u, us: next(i for i in range(len(us) - 1) if u <= us[i + 1] + 1e-6)
    i, j = g(x, XS), g(t, TS)
    a, b = (x - XS[i]) / (XS[i + 1] - XS[i]), (t - TS[j]) / (TS[j + 1] - TS[j])
    return deck(XS[i], TS[j]).lerp(deck(XS[i + 1], TS[j]), a).lerp(deck(XS[i], TS[j + 1]).lerp(deck(XS[i + 1], TS[j + 1]), a), b)
def on_deck(pts, width, mat='line', lift=.04):
    fine = [low_deck(*(lerp(a[k], b[k], i / 6) for k in (0, 1))) for a, b in zip(pts, pts[1:]) for i in range(7)]
    strip(fine, width, mat, lift, UP)
    n = len(high.v)
    strip([flip(p) for p in fine], width, mat, lift, (0, 0, -1))
for x in (2.6, 4.1, 5.6, 7.1):
    on_deck([(x, .22), (x, .97)], .09)
on_deck([(1.3, .22), (8.3, .22)], .09)
on_deck([(2.6, .62), (4.1, .62)], .08)
on_deck([(4.1, .5), (5.6, .5)], .08)
on_deck([(5.6, .66), (7.1, .66)], .08)
on_deck([(1.4, .965), (8.3, .95)], .14, 'light')
for x, t, w, l in ((2.2, .88, .85, .05), (3.5, .31, .8, .035), (5.4, .30, .55, .04), (5.4, .8, .5, .05), (6.3, .45, .5, .07), (7.4, .4, .4, .05)):
    on_deck([(x - w / 2, t), (x + w / 2, t)], l * 10, 'dark' if x < 4 else 'light', .06)

# ---- the spine, with the engines in its end ----
def spine(y, x0, x1, h): return [(0, y, h), (x0, y, h), (x1, y, h * .45), (x1, y, -h * .45), (x0, y, -h), (0, y, -h)]
END = -11.0
S0, S1, S2 = spine(-1.8, 1.25, 1.75, 2.35), spine(-3.2, 1.2, 1.7, 2.2), spine(END, 1.15, 1.6, 1.45)
IN, DEEP = spine(END, .98, 1.4, 1.24), spine(END + .55, .94, 1.35, 1.18)
def open_hull(m, a, b, mat, inward=False):
    for i in range(5):                  # the sixth side is the middle of the ship
        q = [Vector(p) for p in (a[i], a[i + 1], b[i + 1], b[i])]
        c = sum(q, Vector()) / 4
        m.face(q, mat, Vector((c.x, 0, c.z)) * (-1 if inward else 1))
def ring(m, a, b, mat):
    for i in range(5):
        m.face([a[i], a[i + 1], b[i + 1], b[i]], mat, (0, -1, 0))
def tail(m):
    open_hull(m, S0, S1, 'light')
    open_hull(m, S1, S2, 'light')
    ring(m, S2, IN, 'light')
    open_hull(m, IN, DEEP, 'dark', True)
    m.face([DEEP[0], DEEP[1], DEEP[4], DEEP[5]], 'dark', (0, -1, 0))
    m.face(DEEP[1:5], 'dark', (0, -1, 0))
both(tail)
def disc(c, r, mat, y, n=16):
    p = [(c[0] + r * math.cos(2 * math.pi * k / n), y, c[1] + r * math.sin(2 * math.pi * k / n)) for k in range(n)]
    for k in range(1, n - 1):
        high.face([p[0], p[k], p[k + 1]], mat, (0, -1, 0))
disc((.70, 0), .60, 'light', END + .52)
disc((.70, 0), .49, 'line', END + .50)
disc((.70, 0), .40, 'red', END + .48)
for z in (.88, -.88):
    strip([(.1, END + .55, z), (1.0, END + .55, z)], .16, 'hull', .04, (0, -1, 0))
for s in (1, -1):                       # the trench along it
    top = lambda y: lerp(2.2, 1.45, (y + 3.2) / (END + 3.2))
    strip([(.42, -3.6, s * top(-3.6)), (.42, -10.6, s * top(-10.6))], .5, 'dark', .02, (0, 0, s))
    for i, y in enumerate(np.linspace(-3.9, -10.3, 11)):
        strip([(.2 + .1 * (i % 3), y, s * top(y)), (.66, y, s * top(y))], .16 + .1 * (i % 2), 'hull' if i % 2 else 'light', .05, (0, 0, s))
    strip([(1.15, -3.35, s * top(-3.35)), (0, -3.35, s * top(-3.35))], .1, 'line', .03, (0, 0, s))

# ---- the wing: a slab bent in at the top and the bottom ----
atlas = WINGS
F, B, TF, TB = 5.05, -11.1, 3.4, -9.0    # front and back, at the bends and at the ends
OUTER, INNER = [(5.85, 5.56), (9.2, 1.78), (9.2, -1.78), (5.85, -5.56)], [(5.57, 5.31), (8.84, 1.62), (8.84, -1.62), (5.57, -5.31)]
YS = [(TF, TB), (F, B), (F, B), (TF, TB)]
def corner(line, i, k): return Vector((line[i][0], YS[i][k], line[i][1]))
def wing(m):
    for i in range(3):
        for line, s in ((OUTER, 1), (INNER, -1)):
            q = [corner(line, i, 0), corner(line, i + 1, 0), corner(line, i + 1, 1), corner(line, i, 1)]
            d = Vector((line[i][1] - line[i + 1][1], 0, line[i + 1][0] - line[i][0])) * s
            inside = i == 1 and s < 0       # plates, no cells
            m.face(q, 'hull' if inside else 'frame', d)
            if m is high and not inside:
                panels(q, d.normalized(), i, s)
        for k, d in ((0, 1), (1, -1)):
            m.face([corner(OUTER, i, k), corner(OUTER, i + 1, k), corner(INNER, i + 1, k), corner(INNER, i, k)], 'light', (0, d, 0))
    for i in (0, 3):
        m.face([corner(OUTER, i, 0), corner(OUTER, i, 1), corner(INNER, i, 1), corner(INNER, i, 0)], 'light', (0, 0, 1 if i == 0 else -1))
RIB = .42
def panels(q, n, i, s):                 # the black cells, before and behind the rib, and their fine ribs
    a, b, c, d = q                      # a, b at the front; a, d at one bend or end
    ln = lambda p, r, t: p.lerp(r, t)
    def at(y, t):
        e0, e1 = ln(a, b, t), ln(d, c, t)
        return Vector((e0.x, y, e0.z)), e0.y, e1.y
    h = (b - a - Vector((0, (b - a).y, 0))).length
    m0, m1 = (.42 / h if i != 1 else .26 / h), (.42 / h if i != 1 else .26 / h)
    if i == 0: m1 = .26 / h
    if i == 2: m0 = .26 / h
    for cell in (0, 1):
        def edge(t):
            _, f, bk = at(0, t)
            return (f - .5, RIB + .02) if cell == 0 else (-RIB - .02, bk + .5)
        t0, t1 = m0, 1 - m1
        p = []
        for t, k in ((t0, 0), (t1, 0), (t1, 1), (t0, 1)):
            p.append(at(edge(t)[k], t)[0] + n * .02)
        high.face(p, 'panel', n)
both(wing)
def rib(m, line, s, out, w):            # the bar across it, on the outside and thinner on the inside
    d = [Vector((0, 0, 0))] * 4
    for i in range(4):
        x, z = line[i]
        n = {0: (1, 1), 1: (1.0, .42), 2: (1.0, -.42), 3: (1, -1)}[i]
        n = Vector((n[0], 0, n[1])).normalized()
        d[i] = Vector((x, 0, z)) + n * out * s
    for i in range(3):
        a, b = Vector((line[i][0], 0, line[i][1])), Vector((line[i + 1][0], 0, line[i + 1][1]))
        W = Vector((0, w, 0))
        nrm = (d[i] + d[i + 1] - a - b)
        m.face([d[i] + W, d[i + 1] + W, d[i + 1] - W, d[i] - W], 'light', nrm)
        for k in (1, -1):
            m.face([a + W * k, b + W * k, d[i + 1] + W * k, d[i] + W * k], 'frame', (0, k, 0))
    for i in (0, 3):
        a = Vector((line[i][0], 0, line[i][1]))
        W = Vector((0, w, 0))
        m.face([a + W, a - W, d[i] - W, d[i] + W], 'frame', (0, 0, line[i][1]))
both(lambda m: rib(m, OUTER, 1, .2, RIB))
high_only = lambda i: strip([Vector((OUTER[i][0], 0, OUTER[i][1])), Vector((OUTER[i + 1][0], 0, OUTER[i + 1][1]))], .16, 'line', .225,
                            (OUTER[i][1] - OUTER[i + 1][1], 0, OUTER[i + 1][0] - OUTER[i][0]))
for i in range(3):
    high_only(i)
    n = (-(OUTER[i][1] - OUTER[i + 1][1]), 0, -(OUTER[i + 1][0] - OUTER[i][0]))
    strip([Vector((INNER[i][0], 0, INNER[i][1])), Vector((INNER[i + 1][0], 0, INNER[i + 1][1]))], .84, 'frame', .04, n)
def hub(x, ry, rz, n=8): return [(x, ry * math.cos(2 * math.pi * (k + .5) / n), rz * math.sin(2 * math.pi * (k + .5) / n)) for k in range(n)]
both(lambda m: m.hull(hub(9.17, 1.12, 1.5), hub(9.6, .72, 1.0), 'light', (0, 1)))
for r, mat, l in ((.60, 'dark', .02), (.44, 'light', .04), (.2, 'line', .06)):
    p = [(9.6 + l, r * math.cos(2 * math.pi * k / 16), r * math.sin(2 * math.pi * k / 16)) for k in range(16)]
    for k in range(1, 15):
        high.face([p[0], p[k], p[k + 1]], mat, (1, 0, 0))
both(lambda m: m.hull([(8.25, 1.35, -1.25), (8.25, -1.65, -1.25), (8.25, -1.65, 1.25), (8.25, 1.35, 1.25)],
                      [(8.88, 1.6, -1.55), (8.88, -1.9, -1.55), (8.88, -1.9, 1.55), (8.88, 1.6, 1.55)], 'light', (1, 0)))

lo, hi = low.make(NAME), high.make('detail')
mark = lo.data.attributes.new('atlas', 'INT', 'FACE')
mark.data.foreach_set('value', low.a)
# the left half stands there for the shadows
other = hi.copy()
scene.collection.objects.link(other)
other.scale.x = -1

# ---- unwrap ----
bpy.context.view_layer.objects.active = lo
lo.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.mesh.remove_doubles(threshold=.004)
bpy.ops.object.mode_set(mode='OBJECT')

# What is buried in another part is never seen: such polygons go, and such places in the pictures are filled below.
from mathutils.bvhtree import BVHTree
def whole():                            # this half and the other one
    v = [x.co.copy() for x in lo.data.vertices]
    f = [tuple(p.vertices) for p in lo.data.polygons]
    return BVHTree.FromPolygons(v + [Vector((-x.x, x.y, x.z)) for x in v], f + [tuple(i + len(v) for i in p) for p in f])
RAYS = []
for i in range(96):
    z = 1 - (2 * i + 1) / 96
    RAYS.append(Vector((math.cos(i * 2.39996) * math.sqrt(1 - z * z), math.sin(i * 2.39996) * math.sqrt(1 - z * z), z)))
def seen(tree, p, n):
    p = p + n * .02
    return any(d.dot(n) > .05 and tree.ray_cast(p, d)[0] is None for d in RAYS)
def spots(p):                           # over the polygon, near its corners and edges too
    q = [lo.data.vertices[i].co for i in p.vertices]
    for i in range(1, len(q) - 1):
        for a in range(13):
            for b in range(13 - a):
                u, v = .01 + .97 * a / 12, .01 + .97 * b / 12
                yield q[0] * (1 - u - v) + q[i] * u + q[i + 1] * v
tree = whole()
buried = [p.index for p in lo.data.polygons if not any(seen(tree, s, p.normal) for s in spots(p))]
print('MODEL buried', len(buried), 'of', len(lo.data.polygons))
import bmesh
bm = bmesh.new()
bm.from_mesh(lo.data)
bm.faces.ensure_lookup_table()
bmesh.ops.delete(bm, geom=[bm.faces[i] for i in buried], context='FACES')
bm.to_mesh(lo.data)
bm.free()
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
lo.data.uv_layers.new(name='uv') if not lo.data.uv_layers else None
bpy.ops.uv.smart_project(angle_limit=math.radians(50), island_margin=0.0, area_weight=0.0, correct_aspect=True, scale_to_bounds=False)
bpy.ops.uv.select_all(action='SELECT')
bpy.ops.uv.average_islands_scale()
bpy.ops.object.mode_set(mode='OBJECT')
uv = lo.data.uv_layers.active.data
for p in lo.data.polygons:              # the engines and the window get more of the picture
    c = p.center
    k = 1.7 if abs(p.normal.y) > .8 and c.x < 1.5 and c.y < -10 else 1.35 if c.y > 1.9 and c.x < 2.2 and abs(c.z) < 2.2 else 1
    if k != 1:
        for l in p.loop_indices:
            uv[l].uv = uv[l].uv * k
which = [d.value for d in lo.data.attributes['atlas'].data]
for a in (BODY, WINGS):
    for p in lo.data.polygons:
        p.hide = which[p.index] != a        # else they are packed too
        p.select = not p.hide
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.uv.select_all(action='SELECT')
    bpy.ops.uv.pack_islands(rotate=True, scale=True, margin_method='FRACTION', margin=0.006)
    bpy.ops.object.mode_set(mode='OBJECT')
for p in lo.data.polygons:
    p.hide = False

# ---- light and bake ----
scene.render.engine = 'CYCLES'
scene.cycles.samples = 48
scene.cycles.use_denoising = False
scene.view_settings.view_transform = 'Standard'
w = bpy.data.worlds.new('w')
scene.world = w
w.use_nodes = True
w.node_tree.nodes['Background'].inputs[0].default_value = (1, 1, 1, 1)
w.node_tree.nodes['Background'].inputs[1].default_value = 1.0
imgs = [bpy.data.images.new('tex%d' % a, SIZE * OVER, SIZE * OVER, alpha=True) for a in (BODY, WINGS)]
lo.data.materials.clear()
for a in (BODY, WINGS):
    m = material('baked%d' % a, (1, 1, 1))
    lo.data.materials.append(m)
    t = m.node_tree.nodes.new('ShaderNodeTexImage')
    t.image = imgs[a]
    m.node_tree.nodes.active = t
for p in lo.data.polygons:
    p.material_index = which[p.index]
lo.hide_render = False
for o in scene.objects:
    o.select_set(o in (lo, hi))
bpy.context.view_layer.objects.active = lo
lo.visible_shadow = lo.visible_diffuse = lo.visible_glossy = False
scene.render.bake.margin = OVER * 3
bpy.ops.object.bake(type='COMBINED', use_selected_to_active=True, cage_extrusion=.30, max_ray_distance=.9, margin=OVER * 3)

def visible(a):                         # the places of picture a that show on the ship
    tree, out = whole(), np.zeros((SIZE, SIZE), bool)
    for p in lo.data.polygons:
        if which[p.index] != a:
            continue
        q = [np.array(uv[l].uv) * SIZE for l in p.loop_indices]
        c = [lo.data.vertices[i].co for i in p.vertices]
        for i in range(1, len(q) - 1):
            A, B, C = q[0], q[i], q[i + 1]
            area = (B[0] - A[0]) * (C[1] - A[1]) - (B[1] - A[1]) * (C[0] - A[0])
            if abs(area) < 1e-6:
                continue
            for y in range(max(int(min(A[1], B[1], C[1])), 0), min(int(max(A[1], B[1], C[1])) + 1, SIZE)):
                for x in range(max(int(min(A[0], B[0], C[0])), 0), min(int(max(A[0], B[0], C[0])) + 1, SIZE)):
                    u = ((x + .5 - A[0]) * (C[1] - A[1]) - (y + .5 - A[1]) * (C[0] - A[0])) / area
                    v = ((B[0] - A[0]) * (y + .5 - A[1]) - (B[1] - A[1]) * (x + .5 - A[0])) / area
                    if min(u, v, 1 - u - v) > -.02 and not out[SIZE - 1 - y, x]:
                        out[SIZE - 1 - y, x] = seen(tree, c[0] * (1 - u - v) + c[i] * u + c[i + 1] * v, p.normal)
    return out

def reduce(a, img):                        # to its size and 256 colours
    px = np.array(img.pixels[:], dtype=np.float32).reshape(SIZE * OVER, SIZE * OVER, 4)[::-1]      # from the top
    px = np.clip(px, 0, 1).reshape(SIZE, OVER, SIZE, OVER, 4)
    cover = px[..., 3:].sum((1, 3))
    px = (px[..., :3] * px[..., 3:]).sum((1, 3)) / np.maximum(cover, 1e-6)
    known = visible(a) & (cover[..., 0] > 0)
    print('MODEL picture %d shows %.2f' % (a, known.mean()))
    while known.any() and not known.all():  # the gaps between the parts get the colour beside them: black came into the edges
        total, n = np.zeros_like(px), np.zeros(known.shape)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            k = np.roll(known, (dy, dx), (0, 1))
            total += np.roll(px, (dy, dx), (0, 1)) * k[..., None]
            n += k
        new = ~known & (n > 0)
        px[new] = total[new] / n[new][:, None]
        known |= new
    rng = np.random.default_rng(1)
    flat = px.reshape(-1, 3)
    vivid = flat[np.ptp(flat, axis=1) > .1]     # few, and not to be lost
    pal = flat[rng.choice(len(flat), 256, replace=False)]
    if len(vivid) > 48:
        pal[:48] = vivid[rng.choice(len(vivid), 48, replace=False)]
    near = lambda: np.concatenate([((c[:, None] - pal[None]) ** 2).sum(2).argmin(1) for c in np.array_split(flat, 32)])
    for _ in range(12):
        idx = near()
        n = np.bincount(idx, minlength=256)
        for k in range(3):
            pal[:, k] = np.where(n > 0, np.bincount(idx, flat[:, k], 256) / np.maximum(n, 1), pal[:, k])
    return (pal * 255 + .5).astype(np.uint8), near().astype(np.uint8)
pictures = [reduce(a, i) for a, i in enumerate(imgs)]
for a, (pal, idx) in enumerate(pictures):
    show = bpy.data.images.new('small%d' % a, SIZE, SIZE)
    rgba = np.ones((SIZE, SIZE, 4), np.float32)
    rgba[..., :3] = (pal[idx] / 255.0).reshape(SIZE, SIZE, 3)[::-1]
    show.pixels = rgba.ravel().tolist()
    show.filepath_raw, show.file_format = os.path.join(OUT, 'tie_advanced_%d.png' % a), 'PNG'
    show.save()

# The light on a corner, blue-grey as on the game's ships. The game doubles it: 128 leaves the texture as it is.
def tint(n, glow):
    if glow:
        return (255, 255, 255, 255)
    d = n.dot(Vector((0, .62, .78)))
    side, lit, away = (.76, .84, 1.0), (.95, 1.01, 1.20), (.50, .58, .80)
    to = lit if d > 0 else away
    return tuple(int(127.5 * lerp(s, e, min(abs(d) * 1.15, 1))) for s, e in zip(side, to)) + (255,)
me = lo.data
for p in me.polygons:                   # round only where it is
    p.use_smooth = which[p.index] == BODY
me.set_sharp_from_angle(angle=math.radians(38))
shade = me.color_attributes.new('light', 'BYTE_COLOR', 'CORNER')
for p in me.polygons:
    glow = (p.center.y < END + .7 and p.center.x < 1.2 and p.normal.y < -.8)
    for l in p.loop_indices:
        shade.data[l].color_srgb = [c / 255 for c in tint(Vector(me.corner_normals[l].vector), glow)]

# ---- the package ----
def name16(s): return s.encode().ljust(16, b'\0')
TEX = 8 + 2 * 0x24
data = TEX + 4 + 2 * 0x34
hmt = struct.pack('<HHI', 2, 0, TEX)
for a in (BODY, WINGS):
    hmt += struct.pack('<HHffIB3x', 1, a, 1.0, 1.0, 0, 10) + name16(NAME + '_%d' % a)
hmt += struct.pack('<HH', 2, 0)
PICTURE = 16 + 768 + SIZE * SIZE        # name, palette, texels
for a in (BODY, WINGS):
    at = data + a * PICTURE
    hmt += struct.pack('<8I', at + 16 + 768, *[0] * 7) + struct.pack('<IIHHBBHI', at + 16, at, SIZE, SIZE, 1, 0, 1, 0)
for a, (pal, idx) in enumerate(pictures):
    hmt += name16(NAME + '_%d' % a) + pal.tobytes() + idx.tobytes()

verts, where, polys = [], {}, []
def vert(p):
    k = tuple(int(round(c * 256)) for c in (p.x, -p.z, p.y))
    if k not in where:
        where[k] = len(verts)
        verts.append(k)
    return where[k]
uv = me.uv_layers.active.data            # the edit mode made it anew
for side in (1, -1):
    for p in me.polygons:
        ls = list(p.loop_indices)
        c = [(vert(Vector((side * me.vertices[me.loops[l].vertex_index].co.x, *me.vertices[me.loops[l].vertex_index].co[1:]))),
              *(int(round(v * 4096)) for v in (uv[l].uv.x, 1 - uv[l].uv.y)), bytes(int(round(v * 255)) for v in shade.data[l].color_srgb)) for l in ls]
        polys.append((p.material_index, c if side > 0 else c[::-1]))
P = np.array(verts) / 256.0
lo3, hi3 = P.min(0), P.max(0)
mid = (lo3 + hi3) / 2
far2 = ((P - mid) ** 2).sum(1).max()

body = b''
for mat, c in polys:
    a, b_, d = (P[c[i][0]] for i in range(3))
    n = np.cross(b_ - a, d - a)
    k = int(np.abs(n).argmax())
    first = n[k] > 0 if k == 0 else n[k] < 0
    num = len(c)
    u, size = 5 + num, 5 + 2 * num
    body += struct.pack('<III', 0xf034 | (8 if num == 4 else 0) | (0x400 if first else 0x200), size << 24 | 3 << 18 | 5 << 12 | 5 << 6 | u, mat << 16)
    body += struct.pack('<4H', *[v[0] for v in c], *[0] * (4 - num)) + b''.join(v[3] for v in c) + b''.join(struct.pack('<hh', *v[1:3]) for v in c)

spots = [(b'a_b', [(1.02, 2.34, 2.8), (-1.02, 2.34, 2.8)]), (b'zf', [(0, 0, 5.5)]), (b'zt', [(0, -5.75, -2)]), (b'zb', [(0, 5.75, -2)]),
         (b'zr', [(9.3, 0, -2)]), (b'zl', [(-9.3, 0, -2)]),
         (b'trl', [(9.2, 0, -11), (-9.2, 0, -11)]), (b'glwa', [(.7, 0, -11.1), (-.7, 0, -11.1)])]     # streaks of the boost, named as the V-wing's
spot = b''.join(n.ljust(7, b'\0') + bytes([len(p)]) + b''.join(struct.pack('<9f', *q, 0, 0, 1, 0, 1, 0) for q in p) for n, p in spots) + bytes(4)
boxes = [(-8.86, -3.45, -11, 8.86, 3.35, 2.95), (-9.6, -5.6, -11.1, -5.2, 5.6, 5.05), (5.2, -5.6, -11.1, 9.6, 5.6, 5.05)]
shapes = b''.join(bytes(4) + struct.pack('<6f', *b) for b in boxes) + b'\0\xff\0\0'
DEF = 8; NODE = DEF + 0x74; OBJ = NODE + 0x84; MESH = OBJ + 0x44; SKEL = MESH + 16; LOD = SKEL + 12; NONE = LOD + 12
SHAPES = NONE + 12; SPOTS = SHAPES + len(shapes); VERTS = SPOTS + len(spot); POLYS = VERTS + 8 * len(verts)
d = bytearray(name16(NAME) + bytes(0x64))
struct.pack_into('<9I', d, 0x10, NODE, SKEL, LOD, 0, 0, 0, NONE, NONE, SPOTS)
struct.pack_into('<f', d, 0x34, 1.125)         # as the game's ships have it
struct.pack_into('<2f', d, 0x44, math.sqrt(far2), far2)
struct.pack_into('<3f', d, 0x4c, *mid)
struct.pack_into('<I6f', d, 0x58, SHAPES, *lo3, *hi3)
node = bytearray(0x84)
struct.pack_into('<I', node, 0x10, OBJ)
for o in (0x1c, 0x2c, 0x3c, 0x5c, 0x60, 0x64):       # no turn, no scale
    struct.pack_into('<f', node, o, 1.0)
obj = bytearray(0x44)
struct.pack_into('<I', obj, 0x14, len(verts))
struct.pack_into('<II', obj, 0x20, MESH, VERTS)
hob = struct.pack('<HHI', 1, 0, VERTS) + d + node + obj + struct.pack('<4I', 0, 0, POLYS, len(polys)) + struct.pack('<HHII', 1, 1, 1, NODE)
hob += struct.pack('<HHII', 1, 1, OBJ, 0) + bytes(12) + shapes + spot + b''.join(struct.pack('<4h', *v, 0) for v in verts) + body
assert hob[POLYS:] == body
for n, b in (('adv_HMT', hmt), ('adv_HOB', hob)):
    open(os.path.join(OUT, n), 'wb').write(b)
with open(os.path.join(OUT, 'tie_advanced_model.h'), 'w', newline='\n') as f:
    f.write('// The TIE Advanced: made by tools/tie_advanced.py, do not edit. See tie_advanced.c.\n')
    for n, b in (('Hmt', hmt), ('Hob', hob)):
        f.write('const u8 g_tieAdvanced%s[%d] = {\n' % (n, len(b)))
        f.writelines(','.join(map(str, b[i:i + 40])) + ',\n' for i in range(0, len(b), 40))
        f.write('};\n')
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, 'tie_advanced.blend'))
print('MODEL', len(verts), 'vertices', len(polys), 'polygons', sum(len(c) - 2 for _, c in polys), 'triangles; size', hi3 - lo3, 'files', len(hmt), len(hob))
