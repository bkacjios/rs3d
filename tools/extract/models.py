#!/usr/bin/env python3
"""Rogue Squadron 3D model packages (*_HOB + *_HMT) -> .glb, and their textures -> .png.
usage: models.py EXTRACTED_FILES_DIR OUT_DIR"""
import io, json, os, re, struct, sys
from pathlib import Path
import numpy as np
from PIL import Image

AXES = np.array([-1., -1., 1.])      # game: x right, y down, z forward; glTF: y up, z forward. A half turn, not a mirror


def u16(b, o): return struct.unpack_from('<H', b, o)[0]
def u32(b, o): return struct.unpack_from('<I', b, o)[0]
def cstr(b, o, n=64): return b[o:o + n].split(b'\0')[0].decode('latin1')


def texture(b, o):
    mip = struct.unpack_from('<8I', b, o)
    pal, name, w, h = struct.unpack_from('<IIHH', b, o + 0x20)
    shift, flags, key = b[o + 0x2d], u16(b, o + 0x2e), b[o + 0x30:o + 0x33]
    kind, keyed = flags & 15, bool(flags & 0x4000)
    plane = None
    if flags & 0xc00 and mip[1]:
        pw, ph = w >> shift, h >> shift
        if flags & 0x800:
            raw = np.frombuffer(b, np.uint8, (pw + 1) // 2 * ph, mip[1])
            p = np.stack([raw >> 4, raw & 15], 1).reshape(ph, -1)[:, :pw] * 17
        else:
            p = np.frombuffer(b, np.uint8, pw * ph, mip[1]).reshape(ph, pw)
        plane = p.repeat(1 << shift, 0).repeat(1 << shift, 1)[:h, :w]

    def nibbles():
        raw = np.frombuffer(b, np.uint8, (w + 1) // 2 * h, mip[0])
        return np.stack([raw >> 4, raw & 15], 1).reshape(h, -1)[:, :w]
    def bytes_(n):
        return np.frombuffer(b, np.uint8, w * h * n, mip[0]).reshape(h, w, n)
    out = np.full((h, w, 4), 255, np.uint8)
    usekey = keyed
    if kind in (0, 1):
        idx = nibbles() if kind == 0 else bytes_(1)[..., 0]
        n = 4 if flags & 0x8000 else 3
        p = np.frombuffer(b, np.uint8, (16 if kind == 0 else 256) * n, pal).reshape(-1, n)
        out[..., :n] = p[idx]
    elif kind == 2:
        v = np.frombuffer(b, '<u2', w * h, mip[0]).reshape(h, w)
        for c, s in enumerate((10, 5, 0)):
            x = (v >> s) & 31
            out[..., c] = (x << 3) | (x >> 2)
        out[..., 3] = plane if plane is not None else 255 if not flags & 0x8000 else (v >> 15) * 255
        if plane is not None: usekey = False
    elif kind == 3:
        n = 4 if flags & 0x8000 else 3
        out[..., :n] = bytes_(n)
        if n == 4: usekey = False
    else:
        if flags & 0x8000:
            if kind == 4:
                v = bytes_(1)[..., 0]; i, a = (v >> 4) * 17, (v & 15) * 17
            else:
                v = bytes_(2); i, a = v[..., 0], v[..., 1]
            usekey = False
        else:
            i = nibbles() * 17 if kind == 4 else bytes_(1)[..., 0]
            a = np.full((h, w), 255, np.uint8)
            if not flags & 0x2000 and plane is not None: a = plane; usekey = False
            elif flags & 0x2000: a = i; usekey = False
        out[..., 0] = out[..., 1] = out[..., 2] = i
        out[..., 3] = a
    if usekey:
        k = np.frombuffer(key, np.uint8)
        out[..., 3] = np.where((out[..., :3] == k).all(-1), 0, 255)
    return cstr(b, name, 16) if name else '', out, flags


def materials(b):
    n, tab = u16(b, 0), u32(b, 4)
    tex = [texture(b, tab + 4 + i * 0x34) for i in range(u16(b, tab))] if tab else []
    mats = []
    for i in range(n):
        o = 8 + i * 0x24
        mats.append((cstr(b, o + 0x14, 16), u16(b, o + 2) if b[o] & 1 else None))
    return mats, tex


def node_matrix(b, o):
    fl = u32(b, o + 0x4c)
    f = struct.unpack_from('<13f', b, o + 0x50)
    piv, scl, q, tr = np.array(f[0:3]), np.array(f[3:6]), f[6:10], np.array(f[10:13])
    R, t = np.eye(3), np.zeros(3)
    if fl & 1: t = t - piv
    if fl & 2: S = np.diag(scl); R, t = S @ R, S @ t
    if fl & 4:
        w, x, y, z = q
        s = 2 / (w*w + x*x + y*y + z*z)
        Q = np.array([[1 - s*(y*y + z*z), s*(x*y - z*w), s*(x*z + y*w)],
                      [s*(x*y + z*w), 1 - s*(x*x + z*z), s*(y*z - x*w)],
                      [s*(x*z - y*w), s*(y*z + x*w), 1 - s*(x*x + y*y)]])
        R, t = Q @ R, Q @ t
    if fl & 8: t = t + tr
    if fl & 1: t = t + piv
    M = np.eye(4); M[:3, :3] = R; M[:3, 3] = t
    F = np.diag([*AXES, 1.]); M = F @ M @ F
    return M


def object_mesh(b, o, stats):
    """-> {(material, textured, cull, translucent): [(pos, normal, colour, uv), ...] triangles}"""
    flags, nv, nn = struct.unpack_from('<I4xII', b, o + 0xc)
    mesh, vo, no = struct.unpack_from('<III', b, o + 0x20)
    if flags & 0xc0000000 or not mesh or not vo:
        return {}
    if flags & 1: V = np.frombuffer(b, '<f4', nv * 3, vo).reshape(-1, 3).astype(float)
    else: V = np.frombuffer(b, '<i2', nv * 4, vo).reshape(-1, 4)[:, :3] / 256.0
    N = None
    if no and nn:
        N = np.frombuffer(b, '<f4', nn * 3, no).reshape(-1, 3).astype(float) if flags & 2 else \
            np.frombuffer(b, '<i2', nn * 4, no).reshape(-1, 4)[:, :3].astype(float)
        stats['normal_lengths'].append(float(np.median(np.linalg.norm(N, axis=1))))
        N = N / np.maximum(np.linalg.norm(N, axis=1, keepdims=True), 1e-9)
    V = V * AXES
    if N is not None: N = N * -AXES      # stored pointing inwards
    groups = {}
    while mesh:
        nxt, _, p, cnt = struct.unpack_from('<4I', b, mesh)
        for _ in range(cnt):
            f, w1, w2 = struct.unpack_from('<3I', b, p)
            if not f & 0x100:
                k = 4 if f & 8 else 3
                vi = struct.unpack_from('<%dH' % k, b, p + 4 * (w1 >> 18 & 63))
                mode, lit = f & 0x30, f & 0x40
                cls = 1 if mode == 0x10 else (2 if lit else 0) if mode == 0x20 else 3 if mode == 0x30 else 0
                co, n0 = p + 4 * (w1 >> 12 & 63), p + 4 * (w1 >> 6 & 63)
                col = [b[co + 4 * i:co + 4 * i + 4] for i in range(k)] if cls in (1, 3) else [b[co:co + 4]] * k
                ni = struct.unpack_from('<%dH' % k, b, n0) if cls in (2, 3) else (u16(b, n0),) * k
                uv = struct.unpack_from('<%dh' % (2 * k), b, p + 4 * (w1 & 63)) if f & 4 else (0,) * (2 * k)
                fn = np.cross(V[vi[1]] - V[vi[0]], V[vi[2]] - V[vi[0]])
                ok = N is not None and all(i < len(N) for i in ni)
                if ok:
                    d = float(fn @ sum(N[i] for i in ni))
                    stats['front' if d > 0 else 'back'] += d != 0
                L = np.linalg.norm(fn)
                cs = [(V[vi[i]], N[ni[i]] if ok else None, col[i], (uv[2 * i] / 4096, uv[2 * i + 1] / 4096)) for i in range(k)]
                key = (w2 >> 16, bool(f & 4), not f & 0x80, bool(f & 2))
                tri = groups.setdefault(key, [])
                for a, c in ((1, 2), (2, 3))[:k - 2]:
                    t = [cs[0], cs[a], cs[c]]
                    g = np.cross(t[1][0] - t[0][0], t[2][0] - t[0][0]); m = np.linalg.norm(g)
                    g = g / m if m > 1e-12 else np.array([0., 1, 0])
                    tri.append([(x[0], x[1] if x[1] is not None else g, x[2], x[3]) for x in t])
            p += (w1 >> 24 & 63) * 4
        mesh = nxt
    return groups


FPS = 30      # the game stretches a clip to the walking speed; here one original key step is one frame
CLIPS = {'atat': 'walk start stop die', 'atst': 'walk start stop', 'atpt': 'walk start stop'}


def quat_matrix(x, y, z, w):
    s = 2 / (w*w + x*x + y*y + z*z)
    return np.array([[1 - s*(y*y + z*z), s*(x*y - z*w), s*(x*z + y*w)], [s*(x*y + z*w), 1 - s*(x*x + z*z), s*(y*z - x*w)],
                     [s*(x*z - y*w), s*(y*z + x*w), 1 - s*(x*x + y*y)]])


def clip_frames(a):
    """-> per frame the local matrices of all nodes but the model's root (as asys_Sample and asys_Apply)"""
    nodes, _, _, _, cnt = struct.unpack_from('<IIIHH', a, u32(a, 4)); recs = []
    for i in range(cnt):
        k, fl, kt, *off = struct.unpack_from('<IB3xIIIII', a, nodes + i * 28)
        arr = [np.frombuffer(a, '<i2', n * (k if fl & bit else 1), o).reshape(-1, n) / d
               for o, bit, n, d in zip(off, (1, 2, 4, 8), (3, 3, 4, 3), (256, 4096, 4096, 256))]
        recs.append((np.frombuffer(a, '<i2', k, kt) if k else np.zeros(1), arr))
    n = max(len(r[0]) for r in recs) - 1; out = []; F = np.diag([*AXES, 1.])
    for f in range(n + 1):
        t = f / n * 4096; ms = []
        for kt, arr in recs:
            k = max(int(np.searchsorted(kt, t, 'right')) - 1, 0); k1 = min(k + 1, len(kt) - 1)
            x = 0 if k == k1 else min(max((t - kt[k]) / (kt[k1] - kt[k]), 0), 1)
            def at(v): return v[0] if len(v) == 1 else v[k] * (1 - x) + v[k1] * x
            p, sc, off = at(arr[0]), at(arr[1]), at(arr[3]); q = arr[2]
            if len(q) > 1:
                qa, qb = q[k], q[k1]; q = qa * (1 - x) + (qb if qa @ qb >= 0 else -qb) * x
            else: q = q[0]
            M = np.eye(4); M[:3, :3] = quat_matrix(*q) * sc; M[:3, 3] = off + p - M[:3, :3] @ p
            ms.append(F @ M @ F)
        out.append(ms)
    return out


def matrix_quat(R):
    w, v = np.linalg.eigh(np.array([[R[0,0]-R[1,1]-R[2,2], R[0,1]+R[1,0], R[0,2]+R[2,0], R[2,1]-R[1,2]],
        [R[0,1]+R[1,0], R[1,1]-R[0,0]-R[2,2], R[1,2]+R[2,1], R[0,2]-R[2,0]], [R[0,2]+R[2,0], R[1,2]+R[2,1], R[2,2]-R[0,0]-R[1,1], R[1,0]-R[0,1]],
        [R[2,1]-R[1,2], R[0,2]-R[2,0], R[1,0]-R[0,1], R[0,0]+R[1,1]+R[2,2]]]))
    return v[:, 3]


class Glb:
    def __init__(s):
        s.bin = bytearray(); s.j = dict(asset=dict(version='2.0', generator='rogue squadron export'), scene=0,
            scenes=[dict(nodes=[])], nodes=[], meshes=[], materials=[], accessors=[], bufferViews=[], samplers=[{}],
            textures=[], images=[])
        s.tex, s.mat = {}, {}
    def view(s, data):
        while len(s.bin) % 4: s.bin.append(0)
        s.j['bufferViews'].append(dict(buffer=0, byteOffset=len(s.bin), byteLength=len(data))); s.bin += data
        return len(s.j['bufferViews']) - 1
    def acc(s, a, comp, typ, **k):
        s.j['accessors'].append(dict(bufferView=s.view(a.tobytes()), componentType=comp, count=len(a), type=typ, **k))
        return len(s.j['accessors']) - 1
    def material(s, key, mats, tex):
        if key in s.mat: return s.mat[key]
        m, textured, cull, trans = key
        name, t = mats[m] if m < len(mats) else ('mat_%d' % m, None)
        pbr = dict(metallicFactor=0, roughnessFactor=1); mode = 'OPAQUE'
        if textured and t is not None and t < len(tex):
            if t not in s.tex:
                f = io.BytesIO(); Image.fromarray(tex[t][1]).save(f, 'PNG')
                s.j['images'].append(dict(bufferView=s.view(f.getvalue()), mimeType='image/png', name=tex[t][0] or 'tex_%d' % t))
                s.j['textures'].append(dict(sampler=0, source=len(s.j['images']) - 1)); s.tex[t] = len(s.j['textures']) - 1
            pbr['baseColorTexture'] = dict(index=s.tex[t])
            a = tex[t][1][..., 3]
            if a.min() < 255 and tex[t][2] & 0x4000: mode = 'MASK'
        if trans: mode = 'BLEND'
        d = dict(name=name, pbrMetallicRoughness=pbr, alphaMode=mode)
        if not cull: d['doubleSided'] = True
        s.j['materials'].append(d); s.mat[key] = len(s.j['materials']) - 1
        return s.mat[key]
    def mesh(s, name, groups, mats, tex, bone=None):
        prims = []
        for key, tris in groups.items():
            if not tris: continue
            uniq, idx, rows = {}, [], []
            for t in tris:
                for v in t:
                    k = (*map(float, v[0]), *map(float, v[1]), bytes(v[2]), v[3])
                    if k not in uniq: uniq[k] = len(rows); rows.append(v)
                    idx.append(uniq[k])
            P = np.array([r[0] for r in rows], '<f4'); Nn = np.array([r[1] for r in rows], float)
            Nn = (Nn / np.maximum(np.linalg.norm(Nn, axis=1, keepdims=True), 1e-9)).astype('<f4')
            C = np.array([list(r[2]) for r in rows], float) / 255
            C[:, :3] = np.where(C[:, :3] <= .04045, C[:, :3] / 12.92, ((C[:, :3] + .055) / 1.055) ** 2.4)
            if not key[3]: C[:, 3] = 1
            at = dict(POSITION=s.acc(P, 5126, 'VEC3', min=P.min(0).tolist(), max=P.max(0).tolist()), NORMAL=s.acc(Nn, 5126, 'VEC3'),
                      COLOR_0=s.acc(C.astype('<f4'), 5126, 'VEC4'))
            if key[1]: at['TEXCOORD_0'] = s.acc(np.array([r[3] for r in rows], '<f4'), 5126, 'VEC2')
            if bone is not None:
                at['JOINTS_0'] = s.acc(np.full((len(P), 4), [bone, 0, 0, 0], '<u2'), 5123, 'VEC4')
                at['WEIGHTS_0'] = s.acc(np.full((len(P), 4), [1, 0, 0, 0], '<f4'), 5126, 'VEC4')
            prims.append(dict(attributes=at, indices=s.acc(np.array(idx, '<u4'), 5125, 'SCALAR'), material=s.material(key, mats, tex)))
        if not prims: return None
        s.j['meshes'].append(dict(name=name, primitives=prims)); return len(s.j['meshes']) - 1
    def save(s, path):
        j = {k: v for k, v in s.j.items() if v != []}
        j['buffers'] = [dict(byteLength=len(s.bin))]
        t = json.dumps(j, separators=(',', ':')).encode(); t += b' ' * (-len(t) % 4); b = bytes(s.bin) + b'\0' * (-len(s.bin) % 4)
        path.write_bytes(struct.pack('<III', 0x46546C67, 2, 28 + len(t) + len(b)) + struct.pack('<II', len(t), 0x4E4F534A) + t +
                         struct.pack('<II', len(b), 0x004E4942) + b)


def model(b, d, mats, tex, stats, clips={}):
    """One node: a plain mesh. More: one bone per node, standing on the node's pivot, and each part a mesh that
    follows its bone alone. The meshes are stored in the rest pose."""
    name = cstr(b, d, 16); g = Glb(); names = {}; nodes = []; locals_ = []
    p = u32(b, d + 0x28)
    while p and b[p]:
        names[b[p + 9]] = cstr(b, p, 9); p += 10
    skel = u32(b, d + 0x14)
    order = {u32(b, skel + 8 + i * 8): i for i in range(u16(b, skel))} if skel else {}
    used = set()
    def walk(o, parent, world):
        while o:
            i = order.get(o); nm = base = names.get(i) or (name if parent is None else 'node_%s' % i); k = 2
            while nm in used: nm = '%s_%d' % (base, k); k += 1
            used.add(nm)
            W = world @ node_matrix(b, o); groups = {}; ob = u32(b, o + 0x10)
            piv = np.array(struct.unpack_from('<3f', b, o + 0x50)) * AXES if u32(b, o + 0x4c) & 1 else np.zeros(3)
            while ob:
                for key, v in object_mesh(b, ob, stats).items(): groups.setdefault(key, []).extend(v)
                ob = u32(b, ob)
            J = np.eye(4); u, _, vt = np.linalg.svd(W[:3, :3]); R = u @ vt       # the bone: rotation and pivot, no scale
            J[:3, :3] = R if np.linalg.det(R) > 0 else -R; J[:3, 3] = (W @ [*piv, 1])[:3]
            locals_.append(node_matrix(b, o)); nodes.append((nm, parent, W, J, groups)); me = len(nodes) - 1
            c = u32(b, o + 0xc)
            if c: walk(c, me, W)
            o = u32(b, o)
    walk(u32(b, d + 0x10), None, np.eye(4))
    tris = sum(len(t) for n in nodes for t in n[4].values()); N = g.j['nodes']; roots = g.j['scenes'][0]['nodes']
    def placed(groups, W):
        A = W[:3, :3]; flip = np.linalg.det(A) < 0; nt = np.linalg.inv(A).T if abs(np.linalg.det(A)) > 1e-9 else A
        return {k: [[(A @ v[0] + W[:3, 3], nt @ v[1], v[2], v[3]) for v in (t[::-1] if flip else t)] for t in ts] for k, ts in groups.items()}
    skinned = len(nodes) > 1
    if skinned:
        for nm, parent, W, J, _ in nodes:
            L = np.linalg.inv(nodes[parent][3]) @ J if parent is not None else J
            me = len(N); N.append(dict(name=nm, matrix=L.T.flatten().tolist()))
            if parent is None: roots.append(me)
            else: N[parent].setdefault('children', []).append(me)
        ibm = np.array([np.linalg.inv(n[3]).T.flatten() for n in nodes], '<f4')
        ibm[:, [3, 7, 11]] = 0; ibm[:, 15] = 1
        g.j['skins'] = [dict(name=name, joints=list(range(len(nodes))), inverseBindMatrices=g.acc(ibm, 5126, 'MAT4'))]
    for i, (nm, parent, W, J, groups) in enumerate(nodes):
        m = g.mesh(nm, placed(groups, W), mats, tex, i if skinned else None) if groups else None
        if m is not None:
            roots.append(len(N)); N.append(dict(name=nm + '_mesh' if skinned else nm, mesh=m, **(dict(skin=0) if skinned else {})))
    for cname, a in clips.items():
        frames = clip_frames(a)
        if len(frames[0]) != len(nodes) - 1: continue      # another model in the same package
        T, Q = np.zeros((len(nodes), len(frames), 3)), np.zeros((len(nodes), len(frames), 4))
        for f, ms in enumerate(frames):
            W, J = [], []
            for i, (_, parent, Wr, Jr, _) in enumerate(nodes):
                L = locals_[0] if i == 0 else ms[i - 1]
                W.append(L if parent is None else W[parent] @ L)
                X = W[i] @ np.linalg.inv(Wr)            # movement against the rest pose
                stats['scaled'] = max(stats.get('scaled', 0), float(np.abs(X[:3, :3] @ X[:3, :3].T - np.eye(3)).max()))
                J.append(X @ Jr); B = J[i] if parent is None else np.linalg.inv(J[parent]) @ J[i]
                q = matrix_quat(B[:3, :3]); T[i, f] = B[:3, 3]; Q[i, f] = q if f == 0 or q @ Q[i, f - 1] >= 0 else -q
        tm = (np.arange(len(frames)) / FPS).astype('<f4'); ti = g.acc(tm, 5126, 'SCALAR', min=[0.0], max=[float(tm[-1])]); ch, sa = [], []
        for i in range(len(nodes)):
            for path, v, ty in (('translation', T[i], 'VEC3'), ('rotation', Q[i], 'VEC4')):
                ch.append(dict(sampler=len(sa), target=dict(node=i, path=path))); sa.append(dict(input=ti, output=g.acc(v.astype('<f4'), 5126, ty)))
            if 'matrix' in N[i]:                        # an animated node must not have a matrix
                L = np.array(N[i].pop('matrix')).reshape(4, 4).T; N[i]['translation'] = L[:3, 3].tolist(); N[i]['rotation'] = matrix_quat(L[:3, :3]).tolist()
        g.j.setdefault('animations', []).append(dict(name=cname, channels=ch, samplers=sa)); stats['clips'] = stats.get('clips', 0) + 1
    stats['rigged'] = stats.get('rigged', 0) + (skinned and tris > 0)
    return name, g, tris


def main():
    src, out = Path(sys.argv[1]), Path(sys.argv[2]); stats = dict(front=0, back=0, normal_lengths=[]); n = tn = 0; bad = []; written = set()
    for hob in sorted(src.rglob('*_HOB')):
        rel = hob.relative_to(src); pkg = Path(*rel.parts[1:-1]) / rel.name[:-4] if rel.parts[0] == 'data' else Path(rel.parts[0]) / rel.name[:-4]
        if len(pkg.parts) > 1 and pkg.parts[-1] == pkg.parts[-2]: pkg = pkg.parent      # frontend/bridge/bridge
        try:
            mats, tex = materials(hob.with_name(rel.name[:-4] + '_HMT').read_bytes()); b = hob.read_bytes()
            w = rel.name[:4]; clips = {c: hob.with_name(w + '_' + c).read_bytes() for c in CLIPS.get(w, '').split()}
            td = out / 'textures' / pkg
            for i, (name, im, _) in enumerate(tex):
                td.mkdir(parents=True, exist_ok=True); tn += 1
                Image.fromarray(im).save(td / ('%02d_%s.png' % (i, re.sub(r'[^\w.-]', '_', name) or 'tex')))
            ms = [model(b, 8 + i * 0x74, mats, tex, stats, clips) for i in range(u16(b, 0))]
            ms = [(name, g) for name, g, tris in ms if tris]
            for name, g in ms:              # a package with one model: just a file, named after the package
                f = out / 'models_glb' / (pkg if len(ms) == 1 else pkg / re.sub(r'[^\w.-]', '_', name))
                f = f.with_name(f.name + '.glb'); f.parent.mkdir(parents=True, exist_ok=True); n += 1
                assert f not in written, f
                written.add(f); g.save(f)
        except Exception as e:
            bad.append((str(rel), repr(e)))
    for f in sorted(src.rglob('*')):                # lists of pictures: u32 size, then one texture
        if not f.is_file() or re.search('_(HOB|HMT|SNG|SND|TXT|TM|TEX|TEXT)$', f.name): continue
        b = f.read_bytes(); o = 0; fr = []
        try:
            while o < len(b):
                z = u32(b, o); assert 0x38 <= z <= len(b) - o - 4
                t = texture(b[o + 4:o + 4 + z], 0); assert 0 < t[1].shape[0] <= 512 and 0 < t[1].shape[1] <= 512; fr.append(t[1]); o = (o + z + 7) & ~3
            assert fr
        except Exception: continue
        rel = f.relative_to(src); d = out / 'texture_animations' / Path(*rel.parts[1:]); d.mkdir(parents=True, exist_ok=True)
        ims = [Image.fromarray(x) for x in fr]; print('texture animation', rel, len(fr), ims[0].size)
        for i, im in enumerate(ims): im.save(d / ('%02d.png' % i))
        ims = [im.resize((im.width * 4, im.height * 4), 0) for im in ims]
        ims[0].save(d / (f.name + '.gif'), save_all=True, append_images=ims[1:], duration=83, loop=0, disposal=2)
    stats['normal_lengths'] = sorted({round(x) for x in stats['normal_lengths']})[:8]; print(n, 'models', tn, 'textures', stats, 'failed', len(bad)); print(*bad[:20], sep='\n')


main()
