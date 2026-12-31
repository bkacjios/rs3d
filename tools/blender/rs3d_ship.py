# Blender add-on: writes a ship for the game as a mod (docs/ship_modelling.md). Nothing in it is from the game.
#   Edit > Preferences > Add-ons > Install from Disk, then File > Export > Rogue Squadron 3D ship
#   blender -b my_ship.blend -P tools/blender/rs3d_ship.py -- --mods <mods folder> --mod my_ship [--scale 1] [--name "MY SHIP"]
# Blender: x right, y forward, z up. The game: x right, y down, z forward. The files are read by src/main/object.c.
bl_info = {
    'name': 'Rogue Squadron 3D ship',
    'author': 'rs3d',
    'version': (1, 0, 0),
    'blender': (4, 2, 0),
    'location': 'File > Export > Rogue Squadron 3D ship; Add > Rogue Squadron 3D ship points',
    'description': 'Writes a ship to fly as a mod for Rogue Squadron 3D RE',
    'category': 'Import-Export',
}

import math
import os
import re
import struct
import sys

import bpy
import numpy as np
from bpy.props import BoolProperty, FloatProperty, StringProperty
from bpy_extras.io_utils import ExportHelper
from mathutils import Vector
from mathutils.bvhtree import BVHTree

MAX_POINTS = 4000           # of one part, and its faces: what the renderers have room for. A larger ship is written in parts
MAX_FACES = 2900
MAX_PARTS = 8
MAX_REACH = 127.0           # the coordinates are 16 bits, 1/256 each
MIN_PICTURE, MAX_PICTURE = 16, 256
MAX_UV = 7.99               # 16 bits, 1/4096 each
MAX_MATERIALS = 32
MAX_BOXES = 16

# An empty's name (without .001 or .L) and the game's name for the point; whether there are two.
POINTS = {'gun': ('a_b', True), 'missile': ('scnd', False), 'bomb': ('zb', False), 'streak': ('trl', True), 'engine': ('glwa', True)}


class ShipError(Exception):
    pass


def name16(s):
    return s.encode('ascii', 'replace')[:15].ljust(16, b'\0')


# ---- what is in the scene ----

def base_name(name):
    return re.split(r'[.\s_-]', name.strip().lower())[0]


def srgb(c):
    c = np.clip(np.asarray(c, float), 0, 1)
    return np.where(c <= .0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - .055)


def find_surface(mat):
    if not mat or not mat.node_tree:
        return None
    return next((n for n in mat.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'), None)


def upstream_image(socket):
    seen, todo = set(), [l.from_node for l in socket.links]
    while todo:
        n = todo.pop(0)
        if n in seen:
            continue
        seen.add(n)
        if n.type == 'TEX_IMAGE' and n.image:
            return n.image
        todo += [l.from_node for i in n.inputs for l in i.links]
    return None


class Skin:
    """A material: its picture (rows from the top, RGBA 0..1) or one colour."""
    def __init__(self, mat, notes):
        self.label = mat.name if mat else 'no material'
        self.two_sided = 'two_sided' in self.label.lower()
        surface = find_surface(mat)
        self.glows = False
        image, colour = None, (.8, .8, .8)
        if surface:
            base = surface.inputs['Base Color']
            glow, strength = surface.inputs['Emission Color'], surface.inputs['Emission Strength']
            self.glows = strength.is_linked or (strength.default_value > 0 and (glow.is_linked or max(glow.default_value[:3]) > 0))
            image = upstream_image(base) or (upstream_image(glow) if self.glows else None)
            colour = base.default_value[:3]
            if self.glows and not image and not glow.is_linked:
                colour = glow.default_value[:3]
            if not image and base.is_linked:
                notes.append('Material "%s": only pictures and plain colours can be exported, bake its nodes into a picture. It gets '
                             'its plain colour' % self.label)
        elif mat:
            colour = mat.diffuse_color[:3]
            if mat.node_tree:
                image = next((n.image for n in mat.node_tree.nodes if n.type == 'TEX_IMAGE' and n.image), None)
        self.has_image = image is not None
        if image:
            w, h = image.size
            if w == 0 or h == 0:
                raise ShipError('The picture "%s" of the material "%s" cannot be read. Is the file still there?' % (image.name, self.label))
            px = np.empty(w * h * image.channels, np.float32)
            image.pixels.foreach_get(px)
            px = px.reshape(h, w, image.channels)[::-1]
            rgba = np.ones((h, w, 4), np.float32)
            if image.channels >= 3:
                rgba[..., :image.channels] = px
            else:
                rgba[..., :3] = px[..., :1]
            if image.is_float:                  # those are linear
                rgba[..., :3] = srgb(rgba[..., :3])
            self.px = fit(rgba)
            if self.px.shape[:2] != (h, w):
                notes.append('Picture "%s": made %d x %d from %d x %d' % (image.name, *self.px.shape[1::-1], w, h))
        else:
            self.px = np.ones((MIN_PICTURE, MIN_PICTURE, 4), np.float32)
            self.px[..., :3] = srgb(colour)
        self.repeats = False                    # set by write_hob
        self.cutout = bool(self.px[..., 3].min() < .5)


def fit(px):
    """to a width and height that are powers of two, MIN_PICTURE to MAX_PICTURE, one at most 8 times the other"""
    size = [min(max(MIN_PICTURE, 2 ** round(math.log2(n))), MAX_PICTURE) for n in px.shape[:2]]
    size = [max(n, max(size) // 8) for n in size]
    for axis in (0, 1):
        n, to = px.shape[axis], size[axis]
        if to == n:
            continue
        a = np.moveaxis(px, axis, 0)
        # the mean over each new texel
        total = np.concatenate([np.zeros((1,) + a.shape[1:], np.float64), np.cumsum(a, 0, dtype=np.float64)])
        edge = np.linspace(0, n, to + 1)
        i = np.minimum(edge.astype(int), n - 1)
        at = total[i] + (edge - i).reshape(-1, *[1] * (a.ndim - 1)) * a[i]
        px = np.moveaxis((np.diff(at, axis=0) * to / n).astype(np.float32), 0, axis)
    return px


def quantise(skin):
    """-> palette (256 x 3) and an index for each texel"""
    h, w = skin.px.shape[:2]
    rgb = np.clip(np.rint(skin.px[..., :3] * 255), 0, 255).astype(np.uint8)
    clear = skin.px[..., 3] < .5
    if skin.cutout:                             # black is clear, so nothing else may be
        rgb = np.where(clear[..., None], 0, np.maximum(rgb, 1)).astype(np.uint8)
    flat = rgb.reshape(-1, 3)
    pal, idx = np.unique(flat, axis=0, return_inverse=True)
    idx = idx.reshape(-1)
    if len(pal) > 256:
        count = np.bincount(idx).astype(float)
        c = pal.astype(np.float64)
        first = 1 if skin.cutout else 0         # the clear one stays as it is
        room = 256 - first
        # each start is the colour that is farthest from those there are, so that small bright parts keep theirs
        rng = np.random.default_rng(1)
        mean = np.repeat(np.arange(len(c))[first:], 1)
        weight = count[first:] ** .5
        chosen = [int(mean[np.argmax(weight)])]
        far = ((c[first:] - c[chosen[0]]) ** 2).sum(1)
        for _ in range(room - 1):
            p = far * weight
            if p.sum() <= 0:
                break
            k = int(mean[rng.choice(len(mean), p=p / p.sum())])
            chosen.append(k)
            far = np.minimum(far, ((c[first:] - c[k]) ** 2).sum(1))
        q = c[chosen]
        def near():
            return np.concatenate([((part[:, None] - q[None]) ** 2).sum(2).argmin(1) for part in np.array_split(c[first:], max(1, len(c) // 4096))])
        for _ in range(10):
            to = near()
            n = np.bincount(to, count[first:], len(q))
            for k in range(3):
                q[:, k] = np.where(n > 0, np.bincount(to, count[first:] * c[first:, k], len(q)) / np.maximum(n, 1e-9), q[:, k])
        to = near()
        small = np.clip(np.rint(q), 1 if skin.cutout else 0, 255).astype(np.uint8)
        if first:
            small = np.vstack([[[0, 0, 0]], small]).astype(np.uint8)
            to = np.concatenate([[0], to + 1])
        pal, idx = small, to[idx]
    out = np.zeros((256, 3), np.uint8)
    out[:len(pal)] = pal
    return out, idx.astype(np.uint8).reshape(h, w)


class Face:
    __slots__ = ('mat', 'pos', 'uv', 'normal', 'light')


def convex(p):
    """a quad that can stay one: flat enough, and no corner points inwards"""
    n = [(p[(i + 1) % 4] - p[i]).cross(p[(i + 2) % 4] - p[(i + 1) % 4]) for i in range(4)]
    return all(a.length > 1e-9 for a in n) and all(a.normalized().dot(b.normalized()) > .9 for a in n for b in n)


def collect(objects, depsgraph, scale, notes):
    """-> faces in Blender's axes, the skins, points {name: [Vector]}, boxes [(low, high)]"""
    faces, skins, slot = [], [], {}
    points, boxes, without_uv = {}, [], []
    for ob in objects:
        if ob.type == 'EMPTY':
            key = base_name(ob.name)
            if key in POINTS:
                points.setdefault(POINTS[key][0], []).append(ob.matrix_world.translation * scale)
            continue
        if ob.type not in {'MESH', 'CURVE', 'SURFACE', 'FONT', 'META'}:
            continue
        is_box = base_name(ob.name) == 'box'
        if ob.hide_render and not is_box:
            continue
        ev = ob.evaluated_get(depsgraph)
        me = ev.to_mesh()
        if me is None or not me.polygons:
            ev.to_mesh_clear()
            continue
        world = ev.matrix_world
        pos = [world @ v.co * scale for v in me.vertices]
        if is_box:
            boxes.append((Vector([min(p[k] for p in pos) for k in range(3)]), Vector([max(p[k] for p in pos) for k in range(3)])))
            ev.to_mesh_clear()
            continue
        turned = world.determinant() < 0        # mirrored: the faces would look inwards
        normals_to = world.to_3x3().inverted_safe().transposed()
        me.calc_loop_triangles()
        tris = {}
        for t in me.loop_triangles:
            tris.setdefault(t.polygon_index, []).append(tuple(t.loops))
        uv = me.uv_layers.active.data if me.uv_layers.active else None
        light = me.color_attributes.get('light')
        normals = me.corner_normals
        for p in me.polygons:
            mat = ob.material_slots[p.material_index].material if p.material_index < len(ob.material_slots) else None
            key = mat.name if mat else None
            if key not in slot:
                slot[key] = len(skins)
                skins.append(Skin(mat, notes))
            if uv is None and skins[slot[key]].has_image and ob.name not in without_uv:
                without_uv.append(ob.name)
            loops = tuple(p.loop_indices)
            whole = len(loops) == 3 or (len(loops) == 4 and convex([pos[me.loops[l].vertex_index] for l in loops]))
            for ls in ([loops] if whole else tris.get(p.index, [])):
                f = Face()
                f.mat = slot[key]
                if turned:
                    ls = ls[::-1]
                f.pos = [pos[me.loops[l].vertex_index] for l in ls]
                f.uv = [tuple(uv[l].uv) if uv else (.5, .5) for l in ls]
                f.normal = [(normals_to @ normals[l].vector).normalized() for l in ls]
                f.light = [tuple(light.data[l if light.domain == 'CORNER' else me.loops[l].vertex_index].color_srgb[:3]) for l in ls] if light else None
                faces.append(f)
        ev.to_mesh_clear()
    if without_uv:
        raise ShipError('No UV map on %s, but the material has a picture. Unwrap it: Edit mode, UV > Smart UV Project' % ', '.join(without_uv))
    return faces, skins, points, boxes


# ---- the light on the corners ----
# The game's ships have it in the corners' colours, and it doubles them: 128 leaves the picture as it is.

def shade(faces, skins, dark_corners):
    tree = rays = None
    if dark_corners:
        solid = [f for f in faces if not skins[f.mat].glows]
        v, polys = [], []
        for f in solid:
            polys.append(tuple(range(len(v), len(v) + len(f.pos))))
            v += f.pos
        if polys:
            tree = BVHTree.FromPolygons(v, polys)
        rays = []
        for i in range(64):
            z = 1 - (2 * i + 1) / 64
            r = math.sqrt(1 - z * z)
            rays.append(Vector((math.cos(i * 2.39996) * r, math.sin(i * 2.39996) * r, z)))
        size = max(max(abs(c) for c in p) for p in v) if v else 1
    side, lit, away = (.76, .84, 1.0), (.95, 1.01, 1.20), (.50, .58, .80)
    seen = {}
    for f in faces:
        if f.light:
            f.light = [tuple(int(round(min(max(c, 0), 1) * 255)) for c in l) for l in f.light]
            continue
        if skins[f.mat].glows:
            f.light = [(255, 255, 255)] * len(f.pos)
            continue
        mid = sum(f.pos, Vector()) / len(f.pos)
        out = []
        for p, n in zip(f.pos, f.normal):
            d = n.dot(Vector((0, .62, .78)))
            k = 1.0
            if tree:
                key = (*(round(c * 64) for c in p), *(round(c * 16) for c in n))
                if key not in seen:
                    o = p.lerp(mid, .06) + n * size * .003
                    got = total = 0.0
                    for r in rays:
                        w = r.dot(n)
                        if w > .05:
                            hit = tree.ray_cast(o, r, size * .6)[3]
                            total += w
                            got += w * (1 if hit is None else .5 * hit / (size * .6))
                    seen[key] = .35 + .65 * (got / total) if total else 1.0
                k = seen[key]
            out.append(tuple(int(127.5 * k * (s + (e - s) * min(abs(d) * 1.15, 1))) for s, e in zip(side, lit if d > 0 else away)))
        f.light = out


# ---- the package's two files ----

def write_hmt(model, skins):
    n = len(skins)
    table = 8 + n * 0x24
    data = table + 4 + n * 0x34
    labels = ['%s_%d' % (model[:12], i) for i in range(n)]
    out = struct.pack('<HHI', n, 0, table)
    for i in range(n):
        out += struct.pack('<HHffIB3x', 1, i, 1.0, 1.0, 0, 10) + name16(labels[i])
    out += struct.pack('<HH', n, 0)
    blobs = b''
    for i, s in enumerate(skins):
        pal, idx = quantise(s)
        h, w = idx.shape
        at = data + len(blobs)
        out += struct.pack('<8I', at + 16 + 768, *[0] * 7) + struct.pack('<IIHHBBHI', at + 16, at, w, h, 1, 0,
                                                                          1 | (0x300 if s.repeats else 0) | (0x4000 if s.cutout else 0),
                                                                          0xff000000 if s.cutout else 0)
        blobs += name16(labels[i]) + pal.tobytes() + idx.tobytes()
    return out + blobs


def to_game(p):
    return (p[0], -p[2], p[1])


class Part:
    def __init__(self):
        self.verts, self.where, self.body, self.faces = [], {}, [], 0


def write_hob(model, faces, skins, points, boxes):
    """-> the file, how many points and faces it has"""
    parts = [Part()]
    for f in sorted(faces, key=lambda f: f.mat):
        c = [(tuple(int(round(v * 256)) for v in to_game(p)), u, l) for p, u, l in zip(f.pos, f.uv, f.light)]
        c = [c[i] for i in range(len(c)) if c[i][0] != c[i - 1][0]]     # corners that fell together
        if len(c) < 3 or len({x[0] for x in c}) != len(c):
            continue
        P = np.array([x[0] for x in c], float) / 256
        n = np.cross(P[1] - P[0], P[2] - P[0])
        if len(c) == 4:
            n = n + np.cross(P[2] - P[0], P[3] - P[0])
        if np.abs(n).max() < 1e-4:
            continue
        # a picture that repeats: whole turns off, as near to 0 as can be
        shift = [math.floor(min(x[1][k] for x in c) + 1e-3) for k in range(2)]
        uv = [(x[1][0] - shift[0], 1 - (x[1][1] - shift[1])) for x in c]
        if max(abs(v) for q in uv for v in q) > MAX_UV:
            raise ShipError('The picture repeats more than %d times over one face (material "%s"). Cut the face up or scale its UV map'
                            % (int(MAX_UV), skins[f.mat].label))
        if max(abs(v - .5) for q in uv for v in q) > .502:
            skins[f.mat].repeats = True
        part = parts[-1]
        if part.faces >= MAX_FACES or len(part.verts) + len(c) > MAX_POINTS:
            part = Part()
            parts.append(part)
        k = int(np.abs(n).argmax())
        first = n[k] > 0 if k == 0 else n[k] < 0
        num = len(c)
        at = []
        for x in c:
            if x[0] not in part.where:
                part.where[x[0]] = len(part.verts)
                part.verts.append(x[0])
            at.append(part.where[x[0]])
        flags = 0xf034 | (8 if num == 4 else 0) | (0x400 if first else 0x200) | (0x80 if skins[f.mat].two_sided else 0)
        part.body.append(struct.pack('<III', flags, (5 + 2 * num) << 24 | 3 << 18 | 5 << 12 | 5 << 6 | (5 + num), f.mat << 16) +
                         struct.pack('<4H', *at, *[0] * (4 - num)) + b''.join(bytes((*x[2], 255)) for x in c) +
                         b''.join(struct.pack('<hh', *(int(round(v * 4096)) for v in q)) for q in uv))
        part.faces += 1
    if not parts[0].faces:
        raise ShipError('The model has no faces')
    if len(parts) > MAX_PARTS:
        raise ShipError('The model has %d faces, that is far more than the game can draw: its own ships have some hundreds. A Decimate '
                        'modifier takes some away' % sum(p.faces for p in parts))
    P = np.concatenate([np.array(p.verts) for p in parts]) / 256.0
    lo, hi = P.min(0), P.max(0)
    mid = (lo + hi) / 2

    spot = b''
    for name, places in points:
        spot += name.encode().ljust(7, b'\0') + bytes([len(places)]) + b''.join(struct.pack('<9f', *to_game(p), 0, 0, 1, 0, 1, 0) for p in places)
    spot += bytes(4)
    shapes, ends = b'', [P]
    for a, b in boxes:
        a, b = np.array(to_game(a)), np.array(to_game(b))
        a, b = np.minimum(a, b), np.maximum(a, b)
        shapes += bytes(4) + struct.pack('<6f', *a, *b)
        ends.append(np.array([[(a, b)[x >> k & 1][k] for k in range(3)] for x in range(8)]))
    shapes += b'\0\xff\0\0'
    # what is hit is looked for within this distance of the middle: the boxes have to be in it
    far2 = float(((np.concatenate(ends) - mid) ** 2).sum(1).max())

    count = len(parts)
    NODE = 8 + 0x74
    OBJ = NODE + 0x84 + 12              # each part has the dword before it for the game to write in
    MESH = OBJ + count * 0x54
    SKEL = MESH + count * 16
    LOD = SKEL + 12
    NONE = LOD + 4 + 4 * (count + 1)
    SHAPES = NONE + 12
    SPOTS = SHAPES + len(shapes)
    DATA = SPOTS + len(spot)
    obj_at = [OBJ + 0x10 + i * 0x54 for i in range(count)]
    d = bytearray(name16(model) + bytes(0x64))
    struct.pack_into('<9I', d, 0x10, NODE, SKEL, LOD, 0, 0, 0, NONE, NONE, SPOTS)
    struct.pack_into('<f', d, 0x34, 1.125)      # as the game's ships have it
    struct.pack_into('<2f', d, 0x44, float(np.linalg.norm(P, axis=1).max()), far2)
    struct.pack_into('<3f', d, 0x4c, *mid)
    struct.pack_into('<I6f', d, 0x58, SHAPES, *lo, *hi)
    node = bytearray(0x84 + 12)
    struct.pack_into('<I', node, 0x10, obj_at[0])
    for o in (0x1c, 0x2c, 0x3c, 0x5c, 0x60, 0x64):      # no turn, no scale
        struct.pack_into('<f', node, o, 1.0)
    objects = meshes = data = b''
    for i, p in enumerate(parts):
        verts = DATA + len(data)
        polys = verts + 8 * len(p.verts)
        data += b''.join(struct.pack('<4h', *v, 0) for v in p.verts) + b''.join(p.body)
        obj = bytearray(0x54)
        struct.pack_into('<I', obj, 0xc, DATA + len(data))
        struct.pack_into('<II', obj, 0x10, obj_at[i + 1] if i + 1 < count else 0, obj_at[i - 1] if i else 0)
        struct.pack_into('<I', obj, 0x10 + 0x14, len(p.verts))
        struct.pack_into('<II', obj, 0x10 + 0x20, MESH + i * 16, verts)
        objects += obj
        meshes += struct.pack('<4I', 0, 0, polys, p.faces)
    out = struct.pack('<HHI', 1, 0, DATA) + d + node + objects + meshes + struct.pack('<HHII', 1, count, 1, NODE)
    out += struct.pack('<HH', 1, count) + struct.pack('<%dI' % (count + 1), *obj_at, 0) + bytes(12) + shapes + spot
    assert len(out) == DATA
    return out + data, sum(len(p.verts) for p in parts), sum(p.faces for p in parts)


# ---- points and boxes that the scene does not have ----

def guess(lo, hi):
    """where the points go that nobody placed: {game's name: [Vector]}"""
    x, z = (hi.x - lo.x) / 2, (lo.z + hi.z) / 2
    c = (lo.x + hi.x) / 2
    pair = lambda dx, y, z: [Vector((c + dx, y, z)), Vector((c - dx, y, z))]
    return {'a_b': pair(x * .12, hi.y, z), 'scnd': [Vector((c, hi.y, z))], 'zb': [Vector((c, (lo.y + hi.y) / 2, lo.z))],
            'trl': pair(x * .95, lo.y, z), 'glwa': pair(x * .1, lo.y, z)}


def complete(points, lo, hi, notes):
    by_game = {v[0]: (k, v[1]) for k, v in POINTS.items()}
    made, spare, missing = {}, guess(lo, hi), []
    for game, (friendly, pair) in by_game.items():
        p = sorted(points.get(game, []), key=lambda v: -v.x)    # the right one first
        if not p:
            p = spare[game]
            if game != 'glwa':
                missing.append(friendly)
        elif pair and len(p) == 1:
            p = [p[0], Vector((-p[0].x, p[0].y, p[0].z))]
            p.sort(key=lambda v: -v.x)
        elif pair and len(p) > 2:
            raise ShipError('There are %d empties called "%s", there can be 2' % (len(p), friendly))
        elif not pair and len(p) > 2:
            raise ShipError('There are %d empties called "%s", there can be 1 or 2' % (len(p), friendly))
        made[game] = p
    if missing:
        notes.append('No empties called %s: placed by the size of the ship. Add > Rogue Squadron 3D ship points makes them' % ', '.join(missing))
    c, m = (lo + hi) / 2, Vector
    return [('a_b', made['a_b']), ('scnd', made['scnd']), ('zf', [m((c.x, hi.y, c.z))]), ('zt', [m((c.x, c.y, hi.z))]), ('zb', made['zb']),
            ('zr', [m((hi.x, c.y, c.z))]), ('zl', [m((lo.x, c.y, c.z))]), ('trl', made['trl']), ('glwa', made['glwa'])]


# ---- the mod ----

SHIP_INI = '''; What the settings mean and can be: docs/mods.md. The exporter writes this file only when there is none.

[ship]
name = {title}
package = {package}
model = {model}
; code = MY CODE
missions = tie

[flight]
shields = 100
turn = 1.45
speed_min = 2.25
speed_cruise = 3.0
speed_max = 4.125

[guns]
laser = green
damage = 1.0

[special]
weapon = none
ammo = 8

[sound]
engine = tie

[shadow]
shape = round
width = {sw:.2f}
length = {sl:.2f}

[hangar]
; spot = left_corner
shadow = {hw:.1f} {hl:.1f}
'''


def mods_folder(path):
    path = os.path.abspath(bpy.path.abspath(path))
    if not os.path.isdir(path):
        raise ShipError('There is no folder "%s"' % path)
    if any(n.lower() == 'data' and os.path.isdir(os.path.join(path, n)) for n in os.listdir(path)) and os.path.basename(path).lower() != 'mods' \
            and not os.path.exists(os.path.join(path, 'ship.ini')):
        path = os.path.join(path, 'mods')       # the game's own folder
    return path


def export_ship(context, folder, mod, title='', scale=1.0, selected=False, dark_corners=False):
    """-> what to tell: a summary and a list of notes. Nothing is written when something is wrong."""
    mod = mod.strip().lower().replace(' ', '_')
    if not re.fullmatch(r'[a-z][a-z0-9_]{0,14}', mod) or mod[-1].isdigit():
        raise ShipError('"%s" cannot be the name: up to 15 letters a-z, digits and _, a letter first and no digit at the end' % mod)
    if mod in ('editor', 'data', 'data2'):
        raise ShipError('"%s" is taken, choose another name' % mod)
    folder = mods_folder(folder)
    notes = []
    objects = context.selected_objects if selected else [o for o in context.scene.objects if o.visible_get()]
    faces, skins, points, boxes = collect(objects, context.evaluated_depsgraph_get(), scale, notes)
    if not faces:
        raise ShipError('Nothing to export: there is no %s mesh' % ('selected' if selected else 'visible'))
    if len(skins) > MAX_MATERIALS:
        raise ShipError('%d materials, there can be %d' % (len(skins), MAX_MATERIALS))
    if len(boxes) > MAX_BOXES:
        raise ShipError('%d meshes called "box", there can be %d' % (len(boxes), MAX_BOXES))
    corners = [p for f in faces for p in f.pos]
    lo, hi = Vector([min(p[k] for p in corners) for k in range(3)]), Vector([max(p[k] for p in corners) for k in range(3)])
    size = hi - lo
    if max(max(abs(c) for c in lo), max(abs(c) for c in hi)) > MAX_REACH:
        raise ShipError('The ship is %.0f x %.0f x %.0f, that is too large: an X-wing is about 38 long. Set the scale' % tuple(size))
    if max(size) < 8 or max(size) > 80:
        notes.append('The ship is %.1f wide and %.1f long; an X-wing is about 38 long. The scale may be wrong' % (size.x, size.y))
    if abs(lo.x + hi.x) > size.x * .1 or lo.y > 0 or hi.y < 0 or lo.z > 0 or hi.z < 0:
        notes.append('The ship turns about the origin of the scene, which is not in its middle')
    spots = complete(points, lo, hi, notes)
    shade(faces, skins, dark_corners)
    hob, verts, polygons = write_hob(mod, faces, skins, spots, boxes or [(lo, hi)])
    hmt = write_hmt(mod, skins)
    if polygons > 2000:
        notes.append('%d faces, the game\'s own ships have some hundreds. It may run slower' % polygons)

    out = os.path.join(folder, mod, 'data', mod)
    os.makedirs(out, exist_ok=True)
    for name, data in ((mod + '_HMT', hmt), (mod + '_HOB', hob)):   # hmt after hob: that finds which pictures repeat
        with open(os.path.join(out, name), 'wb') as f:
            f.write(data)
    ini = os.path.join(folder, mod, 'ship.ini')
    package = '%s/%s' % (mod, mod)
    if not os.path.exists(ini):
        title = re.sub(r'[^A-Z0-9 _\'/&,!?;:<>-]', '', (title or mod.replace('_', ' ')).upper())[:23]
        with open(ini, 'w', newline='\r\n') as f:
            f.write(SHIP_INI.format(title=title, package=package, model=mod, sw=min(max(size.x / 120, .01), 3), sl=min(max(size.y / 120, .01), 3),
                                    hw=min(max(size.x * .19, .1), 20), hl=min(max(size.y * .19, .1), 20)))
    else:
        with open(ini, errors='replace') as f:
            text = f.read().lower()
        for key, value in (('package', package), ('model', mod)):
            m = re.search(r'^\s*%s\s*=\s*([^;\r\n]*)' % key, text, re.M)
            if not m or m.group(1).strip().replace('\\', '/') != value:
                notes.append('ship.ini was there before and does not name this model: it needs "%s = %s"' % (key, value))
    done = '%s: %d points, %d faces, %d materials, %.1f x %.1f x %.1f, in %s' % (mod, verts, polygons, len(skins), *size, os.path.join(folder, mod))
    return done, notes


# ---- in Blender ----

class EXPORT_OT_rs3d_ship(bpy.types.Operator, ExportHelper):
    """Write the scene's ship as a mod for Rogue Squadron 3D RE"""
    bl_idname = 'export_scene.rs3d_ship'
    bl_label = 'Export ship'
    bl_options = {'PRESET'}
    filename_ext = ''
    check_extension = None
    use_filter_folder = True
    directory: StringProperty(subtype='DIR_PATH')
    filter_glob: StringProperty(default='', options={'HIDDEN'})
    title: StringProperty(name='Name in the game', description='Shown in the hangar. Only used when the mod has no ship.ini yet', maxlen=23)
    scale: FloatProperty(name='Scale', description='An X-wing is about 38 units long in the game', default=1.0, min=.001, max=1000)
    selected: BoolProperty(name='Selected only', description='Otherwise everything that is visible', default=False)
    dark_corners: BoolProperty(name='Darken corners', description='Less light where other parts of the ship are in the way. Looks best '
                               'where the faces are small', default=False)

    def invoke(self, context, event):
        blend = os.path.splitext(os.path.basename(bpy.data.filepath))[0] or 'my_ship'
        self.filepath = re.sub(r'[^a-z0-9_]', '_', blend.lower())[:15].rstrip('0123456789_') or 'my_ship'
        context.window_manager.fileselect_add(self)
        return {'RUNNING_MODAL'}

    def check(self, context):
        return False

    def draw(self, context):
        c = self.layout.column()
        c.label(text='Open the game\'s "mods" folder and')
        c.label(text='type the mod\'s name below, as my_ship')
        c.separator()
        for p in ('title', 'scale', 'selected', 'dark_corners'):
            c.prop(self, p)

    def execute(self, context):
        folder, mod = os.path.split(self.filepath)
        if context.mode != 'OBJECT' and context.active_object:
            context.active_object.update_from_editmode()
        try:
            done, notes = export_ship(context, folder or self.directory, mod, self.title, self.scale, self.selected, self.dark_corners)
        except ShipError as e:
            self.report({'ERROR'}, str(e))
            return {'CANCELLED'}
        except OSError as e:
            self.report({'ERROR'}, 'Cannot write: %s' % e)
            return {'CANCELLED'}
        for n in notes:
            self.report({'WARNING'}, n)
        self.report({'INFO'}, done)
        return {'FINISHED'}


class OBJECT_OT_rs3d_points(bpy.types.Operator):
    """Add empties for the guns, missiles, bombs and streaks, to be moved to their places"""
    bl_idname = 'object.rs3d_ship_points'
    bl_label = 'Rogue Squadron 3D ship points'
    bl_options = {'REGISTER', 'UNDO'}

    def execute(self, context):
        c = [o.matrix_world @ Vector(v) for o in context.scene.objects if o.type == 'MESH' and o.visible_get() and base_name(o.name) != 'box'
             for v in o.bound_box] or [Vector((-10, -10, -3)), Vector((10, 10, 3))]
        lo, hi = Vector([min(p[k] for p in c) for k in range(3)]), Vector([max(p[k] for p in c) for k in range(3)])
        have = {base_name(o.name) for o in context.scene.objects if o.type == 'EMPTY'}
        where = guess(lo, hi)
        n = 0
        for friendly, (game, pair) in POINTS.items():
            if friendly in have or friendly == 'engine':
                continue
            for p, side in zip(where[game], ('.R', '.L') if pair else ('',)):
                e = bpy.data.objects.new(friendly + side, None)
                e.empty_display_type = 'SPHERE' if friendly == 'bomb' else 'SINGLE_ARROW'
                if friendly != 'bomb':          # the arrow is along z
                    e.rotation_euler.x = math.radians(90 if friendly == 'streak' else -90)
                e.empty_display_size = max(hi - lo) * .06
                e.show_name = True
                e.location = p
                context.collection.objects.link(e)
                n += 1
        self.report({'INFO'}, '%d points added' % n if n else 'They are all there')
        return {'FINISHED'}


def menu_export(self, context):
    self.layout.operator(EXPORT_OT_rs3d_ship.bl_idname, text='Rogue Squadron 3D ship (mod)')


def menu_add(self, context):
    self.layout.operator(OBJECT_OT_rs3d_points.bl_idname, icon='EMPTY_ARROWS')


def register():
    for c in (EXPORT_OT_rs3d_ship, OBJECT_OT_rs3d_points):
        bpy.utils.register_class(c)
    bpy.types.TOPBAR_MT_file_export.append(menu_export)
    bpy.types.VIEW3D_MT_add.append(menu_add)


def unregister():
    bpy.types.VIEW3D_MT_add.remove(menu_add)
    bpy.types.TOPBAR_MT_file_export.remove(menu_export)
    for c in (OBJECT_OT_rs3d_points, EXPORT_OT_rs3d_ship):
        bpy.utils.unregister_class(c)


def main(args):
    import argparse
    p = argparse.ArgumentParser(prog='rs3d_ship.py')
    p.add_argument('--mods', required=True)
    p.add_argument('--mod', required=True)
    p.add_argument('--name', default='')
    p.add_argument('--scale', type=float, default=1.0)
    p.add_argument('--dark-corners', action='store_true')
    a = p.parse_args(args)
    try:
        done, notes = export_ship(bpy.context, a.mods, a.mod, a.name, a.scale, False, a.dark_corners)
    except ShipError as e:
        print('ERROR:', e)
        sys.exit(1)
    for n in notes:
        print('NOTE:', n)
    print('DONE:', done)


if __name__ == '__main__':
    if bpy.app.background and '--' in sys.argv:
        main(sys.argv[sys.argv.index('--') + 1:])
    else:
        register()
