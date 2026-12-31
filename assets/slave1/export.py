"""Writes the model of mods/slave1, slave_i_HOB and slave_i_HMT (the game's model package format), from slave1_lowpoly.blend.
usage: blender -b --factory-startup assets/slave1/slave1_lowpoly.blend -P assets/slave1/export.py

The format is the one tools/extract/models.py reads. Blender: the nose is +Z, the cockpit looks to -Y, the engines to +Y.
Game: x right, y down, z forward."""
import math
import struct
from pathlib import Path

import bpy
import numpy as np
from mathutils.bvhtree import BVHTree

HERE = Path(__file__).resolve().parent
SCALE = 2.5                         # Blender units -> model units (the X-wing is 38 long)
SHADE = 128                         # mean vertex colour, 0..255. The game's own ships average 100 to 190; white looks far too bright
SHADE_RANGE = 22, 255               # darkest and brightest corner
EDGE = 4.5                          # longest edge, model units: see split()
BACK = -5.525                       # z of the plate with the engines
ENGINES = (0, -6.36, 2.99, .74), (-2.25, -1.61, .93, .93), (2.25, -1.61, .93, .93)   # x, y, half width, half height
GLASS = 190, 198, 205, 110         # the canopy: colour and opacity of the reflection
FLAME = 7.0                         # length of the flames at full thrust
AXIS_Y, AXIS_Z = 1.81, 1.8435       # the wings turn about this line along x
WING_LEVEL = math.radians(-45)      # modelled halfway between landed and flight; the game's rest pose is flight
CREASE = math.cos(math.radians(32))  # faces that meet at a smaller angle are shaded smoothly
GUN = (0.76, -2.45, -4.457)         # the muzzle on the left side of the tail


def game(p, s=SCALE):
    return np.array([-p[0], -p[2], -p[1]]) * s


def level(p):
    """a wing point from the modelled pose to the flight pose"""
    c, s = math.cos(WING_LEVEL), math.sin(WING_LEVEL)
    y, z = p[1] - AXIS_Y, p[2] - AXIS_Z
    return (p[0], c * y - s * z + AXIS_Y, s * y + c * z + AXIS_Z)


class Blob:
    def __init__(self):
        self.b = bytearray()

    def here(self):
        return len(self.b)

    def align(self, n=4):
        self.b += bytes(-len(self.b) % n)

    def add(self, fmt, *v):
        o = len(self.b)
        self.b += struct.pack('<' + fmt, *v)
        return o

    def put(self, o, fmt, *v):
        struct.pack_into('<' + fmt, self.b, o, *v)


def export_textures(ob):
    """-> .hmt: header, materials (0x24), texture table (0x34 each), then palettes, names and 4 bit pixels"""
    mats = [s.material for s in ob.material_slots]
    f = Blob()
    glows = [('s1_halo', glow_texture(True)), ('s1_flame', glow_texture(False))]
    f.add('HHI', len(mats) + 2, 0, 0)
    for i, name in enumerate([m.name for m in mats] + [g[0] for g in glows]):   # share of the ambient light, of the other lights
        f.add('HHffI4B16s', 1, i, .8 if i < len(mats) else 0, 1.0, 0, 10, 0, 0, 0, name.encode()[:15])
    f.put(4, 'I', f.here())
    f.add('HH', len(mats) + 2, 0)
    table = f.here()
    f.b += bytes(0x34 * (len(mats) + 2))
    for i, m in enumerate(mats):
        img = next(n.image for n in m.node_tree.nodes if n.type == 'TEX_IMAGE')
        w, h = img.size
        px = np.rint(np.array(img.pixels[:], np.float32).reshape(h, w, 4)[::-1] * 255).astype(np.uint8)
        cutout = px[:, :, 3].min() < 128                    # a sprite: black is transparent
        px = np.where(px[:, :, 3:] < 128, 0, np.maximum(px[:, :, :3], 1 if cutout else 0)).astype(np.uint8)
        pal, idx = np.unique(px.reshape(-1, 3), axis=0, return_inverse=True)
        assert len(pal) <= 16, (m.name, len(pal), 'colours')
        assert w % 2 == 0
        idx = idx.reshape(h, w).astype(np.uint8)
        pal = np.vstack([pal, np.zeros((16 - len(pal), 3), np.uint8)])
        name = f.add('16s', m.name.encode()[:15])
        palette = f.here(); f.b += pal.tobytes()
        pixels = f.here(); f.b += (idx[:, ::2] << 4 | idx[:, 1::2]).tobytes()
        f.align()
        f.put(table + 0x34 * i, '8IIIHHBBHI', pixels, *[0] * 7, palette, name, w, h, 1, 1 if cutout else 0, 0x4300 if cutout else 0,
              0xff000000 if cutout else 0)
    for i, (name, px) in enumerate(glows, len(mats)):       # 0x8003: 8 bit RGBA, not repeated
        label = f.add('16s', name.encode())
        pixels = f.here(); f.b += px.tobytes()
        f.put(table + 0x34 * i, '8IIIHHBBHI', pixels, *[0] * 7, 0, label, px.shape[1], px.shape[0], 1, 1, 0x8003, 0)
    return bytes(f.b)


def parts(ob):
    """-> per node (body, right wing, left wing) its triangles [(material, [(position, normal, uv) * 3])]"""
    me = ob.data
    groups = {g.index: g.name for g in ob.vertex_groups}
    part = []
    for v in me.vertices:
        n = groups[max(v.groups, key=lambda g: g.weight).group]
        part.append({'root': 0, 'wing_R': 1, 'wing_L': 2}[n])
    pos = [game(level(v.co) if part[v.index] else v.co) for v in me.vertices]
    out = [[], [], []]
    faces, at = [], {}
    for p in me.polygons:
        vi = list(p.vertices)
        assert len(vi) == 3 and len({part[v] for v in vi}) == 1
        n = np.cross(pos[vi[1]] - pos[vi[0]], pos[vi[2]] - pos[vi[0]])
        area = np.linalg.norm(n)
        if area < 1e-6:
            continue
        faces.append((p, vi, n / area, area))
        for v in vi:
            at.setdefault((part[v], *np.rint(pos[v] * 256).astype(int)), []).append(len(faces) - 1)
    uvs = me.uv_layers[0].data
    for p, vi, n, _ in faces:
        corners = []
        for v, li in zip(vi, p.loop_indices):
            near = at[(part[v], *np.rint(pos[v] * 256).astype(int))]
            s = sum(faces[k][2] * faces[k][3] for k in near if faces[k][2] @ n > CREASE)
            uv = uvs[li].uv
            corners.append((pos[v], s / np.linalg.norm(s), (uv[0], 1 - uv[1])))
        out[part[vi[0]]].append((p.material_index, corners))
    return out


def split(tris):
    """Cuts every edge longer than EDGE in halves, so that the shading has corners to vary between. The longest edge first
    and always in the middle: triangles that share an edge cut it at the same point."""
    def cut(t):
        e = [np.linalg.norm(t[i][0] - t[(i + 1) % 3][0]) for i in range(3)]
        i = max(range(3), key=lambda k: round(e[k], 3))
        if e[i] <= EDGE:
            return [t]
        a, b, c = t[i], t[(i + 1) % 3], t[(i + 2) % 3]
        n = a[1] + b[1]
        m = ((a[0] + b[0]) / 2, n / np.linalg.norm(n), tuple((x + y) / 2 for x, y in zip(a[2], b[2])))
        return cut([a, m, c]) + cut([m, b, c])
    return [[(m, u) for m, t in part for u in cut(t)] for part in tris]


def shading(tris, names):
    """Adds a vertex colour to every corner, as the game's ships have them: dark in corners and under overhangs (the share
    of the surroundings that the corner sees), bright where it faces up and forward, and lit by the engines on the back.
    The engines and the pilot keep their full colour; the glass does not cover what is behind it. `names`: of the materials"""
    flat = [(m, t) for part in tris for m, t in part]
    solid = [t for m, t in flat if names[m] != 's1_glass' and 'pilot' not in names[m]]
    tree = BVHTree.FromPolygons([c[0] for t in solid for c in t], [(i, i + 1, i + 2) for i in range(0, 3 * len(solid), 3)])
    k = np.arange(256) + .5                     # even directions over the sphere
    z, a = 1 - 2 * k / 256, k * math.pi * (1 + 5 ** .5)
    rays = np.stack([np.sqrt(1 - z * z) * np.cos(a), np.sqrt(1 - z * z) * np.sin(a), z], 1)
    sun = np.array([0, -.95, .31])
    reach, seen = 14.0, {}
    def light(p, n, mid):
        key = (*np.rint(p * 64).astype(int), *np.rint(n * 64).astype(int))
        if key not in seen:
            o = p + (mid - p) * .06 + n * .05   # off the edge, so that the neighbours do not count as cover
            got = total = 0
            for r, w in zip(rays, rays @ n):
                if w > .05:
                    d = tree.ray_cast(o, r, reach)[3]
                    total += w
                    got += w * (1 if d is None else .5 * d / reach)
            seen[key] = (.08 + .92 * (got / total) ** 1.5) * (.22 + .78 * (.5 + .5 * n @ sun) ** 1.4) * (1 - .022 * p[1])     # and darker to the tail
        return seen[key]
    v = np.array([[light(c[0], c[1], sum(x[0] for x in t) / 3) for c in t] for _, t in flat])
    area = np.array([np.linalg.norm(np.cross(t[1][0] - t[0][0], t[2][0] - t[0][0])) for _, t in flat])
    for _ in range(30):                         # clamp, keeping the mean
        v = np.clip(v * SHADE / ((v.mean(1) * area).sum() / area.sum()), *SHADE_RANGE)
    out = []
    for (m, t), shade in zip(flat, v):
        col = []
        for c, s in zip(t, shade):
            rgb = np.array([s, s, s])
            if c[1][2] < -.5:                   # faces back: the glow on the plate
                d = min(math.hypot(max(abs(c[0][0] - x) - w, 0), c[0][1] - y) for x, y, w, _ in ENGINES)
                rgb = rgb + np.array([150, 70, 22]) * max(0, 1 - d / 6) ** 2
            if names[m] == 's1_inside':         # some light in the cockpit
                rgb = np.maximum(rgb, 95)
            own = {'s1_engine': 255, 's1_pilot_frnt': 225, 's1_pilot_sd': 165}.get(names[m])
            col.append((own,) * 3 if own else tuple(int(x) for x in np.clip(np.rint(rgb), 0, 255)))
        out.append((m, [(*c, x) for c, x in zip(t, col)]))
    out = iter(out)
    return [[next(out) for _ in part] for part in tris]


def glow_texture(star):
    """RGBA: the halo round an engine (a hot core, soft rays), or a flame (bright at the engine, v = 0, and fading out)"""
    n = 64
    y, x = np.mgrid[0:n, 0:n]
    if star:
        x, y = (x + .5) / n * 2 - 1, (y + .5) / n * 2 - 1
        r, a = np.hypot(x, y), np.arctan2(y, x)
        rays = np.abs(np.cos(a * 3)) ** 14 * .55 + np.abs(np.cos(a * 4 + .6)) ** 24 * .3
        v = np.clip(np.exp(-(r / .3) ** 2) + (.38 + rays) * np.clip(1 - r, 0, 1) ** 1.8, 0, 1)
    else:
        u, l = (x + .5) / n * 2 - 1, y / (n - 1)
        wide = .95 - .6 * l ** .8               # narrows towards the tip
        v = np.exp(-(u / wide * 1.7) ** 2) * np.clip((.97 - np.abs(u)) * 8, 0, 1) * (1 - l) ** 1.15
        v *= 1 - .16 * (.5 + .5 * np.sin(l * 26)) * (1 - np.abs(u))     # shock rings
    hot = np.clip((v - .35) / .5, 0, 1)[..., None]
    rgb = np.array([255, 96, 20]) * (1 - hot) + np.array([255, 240, 190]) * hot
    return np.rint(np.dstack([rgb, np.clip(v * 1.15, 0, 1) * 255])).astype(np.uint8)


def glow_quads():
    """-> the quads of eng_a (a halo per engine) and eng_b (flames: crossed sheets). Four corners each, (x, y, z), from the
    engine to the tip for flames. SetThrust in src/craft/scripted_ship.c moves them: keep the order and the numbers."""
    halos, flames = [], []
    for x, y, w, h in ENGINES:
        a, b, z = w * 1.45 + 1.1, h * 1.45 + 1.1, BACK - .12
        halos.append([(x - a, y - b, z), (x + a, y - b, z), (x + a, y + b, z), (x - a, y + b, z)])
        z, e = BACK + .05, BACK - FLAME
        flames.append([(x - w, y, z), (x + w, y, z), (x + w, y, e), (x - w, y, e)])
        for c in ((x - w * .55, x, x + w * .55) if w > h * 2 else (x,)):
            flames.append([(c, y - h, z), (c, y + h, z), (c, y + h, e), (c, y - h, e)])
    return halos, flames


def export_model(ob):
    """-> .hob with one model "slave_i": node 0 the body, f_trns_r and f_trns_l the wings (named as the Naboo fighter's flaps)"""
    materials = [m.material.name for m in ob.material_slots]
    tris = shading(split(parts(ob)), materials)
    glass = [t for m, t in tris[0] if materials[m] == 's1_glass']
    tris[0] = [(m, t) for m, t in tris[0] if materials[m] != 's1_glass']
    glows = glow_quads()
    allp = np.array([c[0] for part in tris for _, t in part for c in t])
    lo, hi = allp.min(0), allp.max(0)
    f = Blob()
    f.add('HHI', 1, 0, 0)
    d = f.here()
    f.b += bytes(0x74)
    centre = (lo + hi) / 2
    f.put(d, '16s', b'slave_i')
    f.put(d + 0x34, 'f', 1.125)
    f.put(d + 0x44, 'f', float(np.linalg.norm(allp, axis=1).max()))
    f.put(d + 0x48, '4f', float(((allp - centre) ** 2).sum(1).max()), *centre)
    f.put(d + 0x5c, '6f', *lo, *hi)

    f.put(d + 0x14, 'I', f.here())                          # skeleton: links are 1-based node numbers
    skel = f.here()
    f.b += bytes(4 + 3 * 8)
    f.put(d + 0x18, 'I', f.here())                          # LOD 0: a 0-terminated list of objects per node
    lod = f.add('10I', 6 << 16 | 3, *[0] * 9)
    f.put(d + 0x28, 'I', f.here())
    f.add('9sB9sBH', b'f_trns_r', 1, b'f_trns_l', 2, 0)
    f.align()
    named = f.add('I8sI8sI8s3I', 0, b'eng_a', 0, b'eng_b', 0, b'wnd_a', 0, 0, 0)     # objects with names
    f.put(d + 0x2c, 'I', named)

    fwd, back, up = (0, 0, 1), (0, 0, -1), (0, 1, 0)
    g = game(GUN)                                           # x < 0: left
    tip = game(level((4.9, 2.39, 2.35)))
    eng = np.array([ENGINES[1][0], ENGINES[1][1], BACK])
    def both(p):
        return [(-p[0], p[1], p[2]), (p[0], p[1], p[2])]
    f.put(d + 0x30, 'I', f.here())
    for name, where, way in (
            ('a_b', both(g), fwd), ('scnd', both((g[0], g[1] - 2.0, g[2])), fwd),
            ('zf', [(0, -2.0, hi[2])], fwd), ('zr', [(hi[0], 0, 0)], fwd), ('zl', [(lo[0], 0, 0)], fwd),
            ('zt', [(0, lo[1], 0)], fwd), ('zb', [(0, hi[1], 0)], fwd),
            ('trl', both(tip), back), ('glwa', both(eng), back)):
        f.add('6sBB', name.encode(), 0, len(where))
        for p in where:
            f.add('9f', *p, *way, *up)
    f.add('Q', 0)
    f.put(d + 0x58, 'I', f.add('BBH6f', 0, 0, 0, *lo, *hi))  # one box, then the end mark
    f.add('BBH6f', 0, 0xff, 0, *[0] * 6)

    nodes = [f.here() + i * 0x84 for i in range(3)]
    f.b += bytes(3 * 0x84)
    f.put(d + 0x10, 'I', nodes[0])
    f.put(skel, 'HH', 3, 6)
    for i, (nxt, prev, parent, child, low) in enumerate(((0, 0, 0, 2, 1), (3, 0, 1, 0, 2), (0, 2, 1, 0, 3))):
        f.put(skel + 4 + i * 8, 'II', nxt << 24 | prev << 18 | parent << 12 | child << 6 | low, nodes[i])
    pivot = game((0, AXIS_Y, AXIS_Z))
    objs = []
    for i in range(6):                                      # 3 and 4: the glows, 5: the canopy, with the body on node 0
        f.align(16)
        f.add('3I', 0, 0, 0)
        f.add('I', 0)                                       # end offset of the object's data, filled in below
        objs.append(f.here())
        f.b += bytes(0x44)
    for i in range(3):
        f.put(lod + 4 + (i * 8 + 12 if i else 0), 'I', objs[i])
        f.put(nodes[i], '5I', nodes[2] if i == 1 else 0, nodes[1] if i == 2 else 0, nodes[0] if i else 0,
              0 if i else nodes[1], objs[i])
        f.put(nodes[i] + 0x1c, '12f', 1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0)
        f.put(nodes[i] + 0x4c, 'I13f', 1 if i else 0, *(pivot if i else (0, 0, 0)), 1, 1, 1, 1, 0, 0, 0, 0, 0, 0)
    for i, o in enumerate(objs[3:]):
        f.put(named + i * 12, 'I', o)
    order = [objs[0], objs[5], objs[3], objs[4]]            # the node's list: the glass after what is behind it
    for i, o in enumerate(order):
        f.put(lod + 4 + i * 4, 'I', o)
    for a, b in zip(order, order[1:]):
        f.put(a, 'I', b)
        f.put(b + 4, 'I', a)
    f.align(16)
    f.put(4, 'I', f.here())
    for o, part in [*zip(objs, tris), (objs[5], [(materials.index('s1_glass'), t) for t in glass])]:
        verts, norms, polys = {}, {}, Blob()
        for mat, t in sorted(part, key=lambda x: x[0]):
            vi = [verts.setdefault(tuple(int(round(x * 256)) for x in c[0]), len(verts)) for c in t]
            ni = [norms.setdefault(tuple(int(round(-x * 255)) for x in c[1]), len(norms)) for c in t]   # stored pointing inwards
            # 0x474: textured, lit, shaded by a normal and a colour per corner. 13 words: header, vertices, normals, colours, uv
            # Glass (translucent; Glow_MapCanopy sets its uv) and pilot (seen from both sides) are not lit.
            kind = 0x436 if materials[mat] == 's1_glass' else 0x4b4 if 'pilot' in materials[mat] else 0x474
            polys.add('3I', kind, 13 << 24 | 3 << 18 | 7 << 12 | 5 << 6 | 10, mat << 16)
            polys.add('3HH3HH', *vi, vi[2], *ni, ni[2])
            polys.add('12B', *[x for c in t for x in (GLASS if kind == 0x436 else (*c[3], 255))])
            polys.add('6h', *[int(round(x * 4096)) for c in t for x in c[2]])
        mesh = f.add('4I', 0, 0, f.here() + 16, len(part))
        f.b += polys.b
        v = f.here()
        for p in verts:
            f.add('4h', *p, 0)
        n = f.here()
        for p in norms:
            f.add('4h', *p, 0)
        f.align(16)
        f.put(o - 4, 'I', f.here())
        f.put(o + 0x14, 'II', len(verts), len(norms))
        f.put(o + 0x20, '3I', mesh, v, n)
    for k, (o, quads) in enumerate(zip(objs[3:5], glows)):
        mesh = f.add('4I', 0, 0, f.here() + 16, len(quads))
        for i in range(len(quads)):     # 0x4be: textured, translucent, seen from both sides, not lit
            f.add('3I', 0x4be, 15 << 24 | 3 << 18 | 7 << 12 | 5 << 6 | 11, len(materials) + k << 16)
            f.add('8H', *range(i * 4, i * 4 + 4), 0, 0, 0, 0)
            f.add('4I', *[0xffffffff] * 4)
            f.add('8h', *[32, 32, 4064, 32, 4064, 4064, 32, 4064])
        v = f.here()
        for p in (p for q in quads for p in q):
            f.add('4h', *[int(round(x * 256)) for x in p], 0)
        n = f.add('4h', 0, 0, 255, 0)
        f.b += bytes(0x80)              # Glow_Setup copies 16 vertices
        f.align(16)
        f.put(o - 4, 'I', f.here())
        f.put(o + 0x14, 'II', len(quads) * 4, 1)
        f.put(o + 0x20, '3I', mesh, v, n)
    print('slave1: %d triangles, box %s .. %s' % (sum(map(len, tris)) + len(glass), np.round(lo, 2), np.round(hi, 2)))
    return bytes(f.b)


ship = bpy.data.objects['slave1_lowpoly']
OUT = HERE.parents[1] / 'mods' / 'slave1' / 'data' / 'pl_crafts'
(OUT / 'slave_i_HMT').write_bytes(export_textures(ship))
(OUT / 'slave_i_HOB').write_bytes(export_model(ship))
