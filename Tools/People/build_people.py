"""Step 2 of the people pipeline: heads, hair, hats, clothes and skin paint for the cast (numpy + scipy).

  py build_people.py <work folder> [Name ...]   (after export_base.py, before import_people.py)
  With names: only those heads, nothing else (then import_people.py <work folder> <Name> adds one head).

Everything here is made from Epic's neutral base face and mannequin bodies. The cast are fictional
archetypes, not anyone real. Units are cm; +Z up, +Y is the way the face looks, +X is the left hand.
"""
import json, struct, sys, zlib
import numpy as np
from scipy import ndimage
from scipy.interpolate import LinearNDInterpolator, NearestNDInterpolator
import face_rig

W = sys.argv[1].replace("\\", "/").rstrip("/") + "/"
RNG = np.random.default_rng(7)

# ---------------------------------------------------------------- helpers

MOVE = list(face_rig.MOTIONS)  # the face motions every head gets as morph targets


def load(name):
    d = json.load(open(W + name + ".json"))
    return {k: (np.array(x) if k != "bones" else x) for k, x in d.items()}


def normals(v, t):
    n = np.zeros_like(v)
    f = np.cross(v[t[:, 2]] - v[t[:, 0]], v[t[:, 1]] - v[t[:, 0]])  # Unreal winds clockwise
    for i in range(3):
        np.add.at(n, t[:, i], f)
    return n / np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-9)


def bump(x, c, s):
    return np.exp(-(((x - c) / s) ** 2))


def smooth(x, a, b):
    k = np.clip((x - a) / (b - a), 0, 1)
    return k * k * (3 - 2 * k)


def png(path, rgba):
    h, w, c = rgba.shape
    raw = b"".join(b"\0" + rgba[y].tobytes() for y in range(h))
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6 if c == 4 else 2, 0, 0, 0))
                           + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))


def clip(v, t, s, *extra):
    """Keeps the part of the surface where s > 0, cutting triangles so the edge is clean. extra: more per-vertex data."""
    data = [np.asarray(v, float)] + [np.asarray(e, float) for e in extra]
    side = s[t] > 0
    out, cut, count, made = [t[side.all(1)]], [], len(v), {}
    new = [[] for _ in data]
    def edge(a, b):
        nonlocal count
        key = (min(a, b), max(a, b))
        if key not in made:
            k = s[a] / (s[a] - s[b])
            for d, n in zip(data, new):
                n.append(d[a] + (d[b] - d[a]) * k)
            made[key] = count
            count += 1
        return made[key]
    for tri, on in zip(t, side):
        if on.sum() in (1, 2):
            i = int(np.argmax(on)) if on.sum() == 1 else int(np.argmin(on))
            a, b, c = tri[i], tri[(i + 1) % 3], tri[(i + 2) % 3]
            ab, ac = edge(a, b), edge(a, c)
            cut += [[a, ab, ac]] if on.sum() == 1 else [[ab, b, c], [ab, c, ac]]
    out.append(np.array(cut, int).reshape(-1, 3))
    return [np.vstack([d, np.array(n)]) if n else d for d, n in zip(data, new)] + [np.vstack(out)]


class Mesh:
    """Triangles with a material slot each; pieces are added one at a time."""
    def __init__(self):
        self.v, self.n, self.uv, self.t, self.m, self.d, self.count = [], [], [], [], [], [], 0

    def add(self, v, t, mat, uv=None, n=None, d=None):
        v, t = np.asarray(v, float), np.asarray(t, int)
        used, inv = np.unique(t, return_inverse=True)
        n = normals(v, t) if n is None else n
        uv = np.zeros((len(v), 2)) if uv is None else np.asarray(uv, float)
        self.v.append(v[used]); self.n.append(n[used]); self.uv.append(uv[used])
        self.d.append(np.zeros((len(used), 3 * len(MOVE))) if d is None else d[used])
        self.t.append(inv.reshape(-1, 3) + self.count)
        self.m.append(np.full(len(t), mat) if np.isscalar(mat) else np.asarray(mat))
        self.count += len(used)

    def save(self, name, to_bone=None):
        v, n = np.vstack(self.v), np.vstack(self.n)
        if to_bone is not None:
            at, axes = np.array(to_bone[0]), np.array(to_bone[1])
            v, n = (v - at) @ axes.T, n @ axes.T
            d = np.vstack(self.d).reshape(len(v), -1, 3) @ axes.T
            json.dump({k: d[:, i].round(4).tolist() for i, k in enumerate(MOVE)}, open(W + "morph_" + name + ".json", "w"))
        json.dump({"v": v.round(4).tolist(), "n": n.round(4).tolist(), "uv": np.vstack(self.uv).round(5).tolist(),
                   "t": np.vstack(self.t).tolist(), "m": np.concatenate(self.m).tolist()}, open(W + "out_" + name + ".json", "w"))
        print(name, len(v), "verts", sum(len(t) for t in self.t), "tris")


def grid(rows, closed=False):
    """rows: list of equal-length point lists -> vertices and triangles of the sheet between them."""
    a = np.asarray(rows, float)
    r, c = a.shape[:2]
    idx = np.arange(r * c).reshape(r, c)
    if closed:
        idx = np.hstack([idx, idx[:, :1]])
    q0, q1, q2, q3 = idx[:-1, :-1], idx[:-1, 1:], idx[1:, 1:], idx[1:, :-1]
    t = np.vstack([np.stack([q0, q1, q2], -1).reshape(-1, 3), np.stack([q0, q2, q3], -1).reshape(-1, 3)])
    u, w = np.meshgrid(np.linspace(0, 1, c), np.linspace(0, 1, r))
    return a.reshape(-1, 3), t, np.stack([u, w], -1).reshape(-1, 2)


def outward(v, t, centre):
    """Flip a sheet so its faces look away from centre."""
    f = v[t].mean(1) - np.asarray(centre)
    n = np.cross(v[t[:, 2]] - v[t[:, 0]], v[t[:, 1]] - v[t[:, 0]])
    return t if (np.einsum("ij,ij->i", f, n)).sum() > 0 else t[:, ::-1]


def ring(rx, ry, z, cy=0.0, count=48, a0=0.0, a1=360.0):
    """Ellipse points; angle 0 is the front (+Y), growing towards the left hand."""
    a = np.radians(np.linspace(a0, a1, count, endpoint=(a1 - a0) < 360))
    z = np.broadcast_to(z, a.shape)
    return np.stack([np.sin(a) * rx, np.cos(a) * ry + cy, z], -1)


def ball(c, r, squash=(1, 1, 1), n=8):
    rows = [ring(np.sin(p) * r * squash[0], np.sin(p) * r * squash[1], np.cos(p) * r * squash[2], count=n * 2) + c for p in np.linspace(0.01, np.pi - 0.01, n)]
    v, t, uv = grid(rows, True)
    return v, outward(v, t, c), uv


def slab(c, half):
    c, h = np.asarray(c, float), np.asarray(half, float)
    v = np.array([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)]) * h + c
    t = np.array([[0, 1, 3], [0, 3, 2], [4, 6, 7], [4, 7, 5], [0, 4, 5], [0, 5, 1], [2, 3, 7], [2, 7, 6], [0, 2, 6], [0, 6, 4], [1, 5, 7], [1, 7, 3]])
    v2, t2 = v[t].reshape(-1, 3), np.arange(36).reshape(-1, 3)  # hard edges
    f = np.cross(v2[t2[:, 2]] - v2[t2[:, 0]], v2[t2[:, 1]] - v2[t2[:, 0]])
    flip = np.einsum("ij,ij->i", f, v2[t2].mean(1) - c) < 0
    t2[flip] = t2[flip][:, ::-1]
    return v2, t2


_noise = [ndimage.zoom(RNG.random((s, s, s)), 64 / s, order=1) for s in (8, 16, 32)]


def noise3(p, scale):
    q = (p * scale) % 1.0 * 63
    return sum(w * ndimage.map_coordinates(n, q.reshape(-1, 3).T, order=1, mode="wrap").reshape(p.shape[:-1])
               for w, n in zip((0.5, 0.3, 0.2), _noise)) - 0.5


# ---------------------------------------------------------------- the base face

F = load("face")
FV, FT, FM, FUV = F["v"], F["t"], F["m"], F["uv"]
HEAD_BONE = F["bones"]["head"]
MOVES = np.hstack([x for x in face_rig.on_face(F)[0].values()])  # points x (motions * 3)
KEEP = np.isin(FM, (0, 1, 3, 4))  # skin, teeth and eyeballs; tear lines never show
cen = FV[FT].mean(1)
# How far inside the collar a point of the neck is: the shoulders and chest of the base face are cut away.
NECK = np.where(FV[:, 2] > 147, 9.0, np.minimum(FV[:, 2] - 138.5, 8.0 - np.hypot(FV[:, 0], (FV[:, 1] + 0.5) * 0.85)))


def shape(v, k):
    """Push the neutral face into somebody. k: dict of small numbers, 0 = leave it alone."""
    g = k.get
    x, y, z = v[:, 0].copy(), v[:, 1].copy(), v[:, 2].copy()
    front = smooth(y, 0, 6)
    below = smooth(-z, -154.5, -150.0)           # jaw line and under
    mid = bump(z, 155.5, 3.0)                    # cheeks
    eyes = (bump(z, 160.4, 2.4) * bump(np.abs(x), 3.1, 2.4) * smooth(y, 6, 9))  # leave eyelids alone
    neck = smooth(-z, -149.0, -145.0)
    out = v.copy()
    out[:, 0] *= 1 + g("jaw", 0) * below * (1 - neck) + g("cheek", 0) * mid * (1 - eyes) + g("neck", 0) * neck
    out[:, 1] += g("chin", 0) * bump(z, 149.5, 2.2) * bump(x, 0, 3.0) * front
    nose = bump(x, 0, 2.0) * smooth(y, 10, 12.2) * smooth(z, 154.6, 156.2) * smooth(-z, -162.5, -160)
    out[:, 1] += g("nose", 0) * nose * bump(z, 157.4, 2.2)
    out[:, 0] *= 1 + g("nose_w", 0) * smooth(y, 10, 12) * bump(z, 156.6, 1.8) * bump(x, 0, 3.0)
    out[:, 1] += g("bridge", 0) * bump(x, 0, 1.3) * bump(z, 159.6, 1.6) * smooth(y, 9, 11.5)
    out[:, 1] += g("brow", 0) * bump(z, 162.4, 1.1) * bump(np.abs(x), 3.2, 2.8) * smooth(y, 7, 10)
    lips = bump(z, 153.4, 1.2) * bump(x, 0, 2.4) * smooth(y, 9.5, 11.5)
    out[:, 1] += g("lips", 0) * lips
    out[:, 2] += g("lips_w", 0) * lips * np.sign(z - 153.4) * bump(np.abs(z - 153.4), 0.9, 0.7)
    out[:, 1] += g("gaunt", 0) * -bump(z, 154.6, 2.2) * bump(np.abs(x), 5.6, 1.8) * front
    out[:, 2] += g("long", 0) * smooth(-z, -156, -148) * -(1 - neck)
    out[:, 1] += g("belly", 0) * bump(z, 148.0, 2.4) * bump(x, 0, 5) * smooth(y, 2, 7)  # double chin
    return out


# ---------------------------------------------------------------- paint: where each texel sits on the face

SIZE = 1024


def position_map(sel, size):
    uv, p = FUV[sel] * [size, size], FV[FT[sel]]
    out, done = np.zeros((size, size, 3)), np.zeros((size, size), bool)
    for tri, q in zip(uv, p):
        lo = np.maximum(np.floor(tri.min(0)).astype(int) - 1, 0)
        hi = np.minimum(np.ceil(tri.max(0)).astype(int) + 1, size - 1)
        if (hi < lo).any():
            continue
        xs, ys = np.meshgrid(np.arange(lo[0], hi[0] + 1), np.arange(lo[1], hi[1] + 1))
        a, b, c = tri
        det = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
        if abs(det) < 1e-9:
            continue
        w0 = ((b[1] - c[1]) * (xs + .5 - c[0]) + (c[0] - b[0]) * (ys + .5 - c[1])) / det
        w1 = ((c[1] - a[1]) * (xs + .5 - c[0]) + (a[0] - c[0]) * (ys + .5 - c[1])) / det
        w2 = 1 - w0 - w1
        inside = (w0 > -.05) & (w1 > -.05) & (w2 > -.05)
        out[ys[inside], xs[inside]] = w0[inside][:, None] * q[0] + w1[inside][:, None] * q[1] + w2[inside][:, None] * q[2]
        done[ys[inside], xs[inside]] = True
    i = ndimage.distance_transform_edt(~done, return_distances=False, return_indices=True)
    return out[tuple(i)]


POS = position_map(FM == 0, SIZE)
EYE = position_map(FM == 3, 512)


def hairline(p):
    """> 0 where hair grows: above the hairline, in front of and behind the ears."""
    x, y, z = np.abs(p[..., 0]), p[..., 1], p[..., 2]
    line = np.interp(y, [-11, -4, -0.5, 1.0, 3.0, 4.2, 6.0, 8.0, 10.5, 13], [149.5, 150.5, 157.5, 157.6, 157.8, 162.5, 165.2, 166.6, 167.3, 168])
    ear = (x > 7.55) & (z < 163.2) & (y > -3.5) & (y < 2.4)
    return np.where(ear, -2.0, z - line)


def mix(a, b, k):
    return a + (np.asarray(b, float) - a) * np.asarray(k)[..., None]


def paint_skin(name, k):
    p = POS
    x, y, z, ax = p[..., 0], p[..., 1], p[..., 2], np.abs(p[..., 0])
    c = np.broadcast_to(np.array(k["skin"], float), p.shape).copy()
    c *= (1 + 0.16 * noise3(p, 0.06) + 0.12 * noise3(p, 0.4) + 0.10 * noise3(p, 1.9))[..., None]
    red = np.array(k["skin"], float) * [1.05, 0.74, 0.70]
    blush = 0.55 * bump(ax, 4.8, 2.2) * bump(z, 156.4, 2.2) * smooth(y, 6, 9) + 0.6 * bump(x, 0, 1.5) * bump(z, 157, 1.5) * smooth(y, 11, 13)
    blush += 0.45 * ((ax > 7.6) & (z > 154) & (z < 163.5)) * bump(y, 0, 3)
    c = mix(c, red, np.clip(blush * k.get("blush", 1), 0, 0.9))
    shade = np.array(k["skin"], float) * [0.62, 0.50, 0.46]
    sockets = 0.40 * bump(ax, 3.1, 2.2) * bump(z, 161.0, 1.0) + k.get("bags", 0.25) * bump(ax, 2.9, 1.5) * bump(z, 158.8, 0.6)
    c = mix(c, shade, np.clip(sockets * smooth(y, 8, 9.5), 0, 1))
    folds = k.get("lines", 0.2) * bump(ax - 2.0 - (157 - z) * 0.35, 0, 0.22) * smooth(z, 152.6, 153.6) * smooth(-z, -157, -156) * smooth(y, 9, 10.5)
    folds += k.get("lines", 0.2) * sum(bump(z - 0.02 * ax, h, 0.12) for h in (163.9, 164.9, 165.8)) * smooth(-ax, -4.5, -3) * smooth(y, 8, 10) * 0.8
    c = mix(c, shade, np.clip(folds, 0, 1))
    # eyes: lash line and shadow
    lid = bump(np.hypot(ax - 3.1, (z - 160.5) * 1.9), 1.75, 0.22) * smooth(y, 9.0, 9.8)
    c = mix(c, (22, 14, 12), np.clip(lid * k.get("liner", 0.6), 0, 1))
    if "shadow" in k:
        c = mix(c, k["shadow"], np.clip(0.7 * bump(ax, 3.2, 1.9) * bump(z, 161.4, 0.65) * smooth(y, 9, 10), 0, 1))
    # lips
    top = 153.45 + (0.95 - 0.22 * bump(x, 0, 0.35)) * np.clip(1 - (x / 2.65) ** 2, 0, 1)
    low = 153.4 - 1.15 * np.clip(1 - (x / 2.45) ** 2, 0, 1)
    lip = smooth(z, low - 0.12, low + 0.12) * smooth(-z, -top - 0.12, -top + 0.12) * (ax < 2.65) * smooth(y, 9.5, 10.5)
    lip = np.clip(lip + (y < 10.8) * (ax < 2.6) * (z > 151.5) * (z < 155) * (y > 4), 0, 1)
    c = mix(c, k["lips"], lip * k.get("lip_k", 0.6))
    c = mix(c, np.array(k["lips"]) * 0.35, lip * bump(z - 0.03 * x * x, 153.42, 0.10) * 0.9)  # mouth line
    # brows
    s = np.clip((ax - 1.5) / 4.6, 0, 1)
    mid = 161.95 + k.get("arch", 0.55) * np.sin(np.pi * np.clip(s * 0.85, 0, 1)) + k.get("brow_z", 0)
    thick = k.get("brow_t", 0.5) * (1 - 0.65 * s)
    strand = np.clip(0.72 + 1.6 * noise3(np.stack([x * 2 + z * 1.6, z * 0.2, y * 0.2], -1), 0.9), 0, 1)
    brow = smooth(thick - np.abs(z - mid), -0.10, 0.16) * smooth(ax, 1.25, 1.75) * smooth(-ax, -6.3, -5.4) * smooth(y, 7, 8.5) * strand
    c = mix(c, k["hair"], np.clip(brow * k.get("brow_k", 0.9), 0, 1))
    # stubble, beard, moustache
    dots = np.clip(0.55 + 2.4 * noise3(p, 3.3), 0, 1)
    jaw = smooth(-z + np.interp(ax, [0, 2.7, 4.5, 7.5], [152.0, 152.8, 154.4, 158.0]), -0.3, 0.8) * smooth(y, -0.5, 2) * smooth(z, 146.2, 148.5)
    tash = bump(z, 154.95, 0.55) * smooth(-ax, -3.0, -2.2) * smooth(y, 10, 11.5)
    fuzz = (np.clip(jaw, 0, 1) * k.get("beard", 0) + tash * k.get("tash", 0)) * (1 - lip)
    c = mix(c, k["hair"], np.clip(fuzz * dots, 0, 0.95))
    # scalp under the hair
    c = mix(c, np.array(k["hair"]) * 0.9, smooth(hairline(p), -0.4, 0.9) * k.get("scalp", 0.95))
    rough = 0.52 + 0.08 * noise3(p, 0.8) - 0.10 * bump(x, 0, 2.2) * smooth(y, 9, 12) - 0.16 * lip * k.get("gloss", 0.4) + 0.2 * np.clip(fuzz, 0, 1)
    png(W + f"T_Skin_{name}.png", np.dstack([np.clip(c, 0, 255), np.clip(rough, 0.05, 1) * 255]).astype(np.uint8))


def paint_eye(name, iris):
    p = EYE
    c0 = FV[np.unique(FT[FM == 3])]
    front = c0[np.argmax(c0[:, 1])]
    r = np.hypot(p[..., 0] - front[0], p[..., 2] - front[2])
    r = np.where(p[..., 1] < front[1] - 1.1, 9.0, r)
    c = np.broadcast_to(np.array([214., 205., 196.]), p.shape).copy()
    c = mix(c, (176, 120, 108), smooth(r, 0.8, 1.3) * 0.5)
    ang = np.arctan2(p[..., 2] - front[2], p[..., 0] - front[0])
    fibre = 0.75 + 0.25 * np.sin(ang * 38 + 3 * np.sin(ang * 7)) * smooth(r, 0.2, 0.4)
    c = mix(c, np.array(iris)[None, None] * fibre[..., None], smooth(-r, -0.60, -0.55))
    c = mix(c, np.array(iris) * 0.25, bump(r, 0.57, 0.07))
    c = mix(c, (4, 4, 5), smooth(-r, -0.25, -0.21))
    png(W + f"T_Eye_{name}.png", np.dstack([np.clip(c, 0, 255), np.full(r.shape, 30.)]).astype(np.uint8))


# ---------------------------------------------------------------- hair and hats (face space)
# Material slots on a head: 0 skin, 1 eyes, 2 hair, 3 hat cloth, 4 hat leather/ribbon, 5 metal, 6 teeth.

SKIN_T = FT[(FM == 0) & KEEP]


def hair_shell(mesh, v, thick, floor=-99.0, low=0.0, recede=0.0):
    n = normals(v, FT[FM == 0])
    _, same = np.unique(FV.round(3), axis=0, return_inverse=True)   # points that share a place move together: no crack
    same = same.reshape(-1); total = np.zeros((same.max() + 1, 3)); np.add.at(total, same, n)
    n = total[same] / np.maximum(np.linalg.norm(total[same], axis=1, keepdims=True), 1e-9)
    h = hairline(FV) - recede * bump(np.abs(FV[:, 0]), 4.8, 1.7) * smooth(FV[:, 1], 2, 7) + 0.35 * recede * noise3(FV, 1.3)
    body = smooth(h, low, low + 3.2)  # thin at the hairline
    lumps = 0.9 * noise3(np.stack([FV[:, 0] * 2.6, FV[:, 1] * 0.30, FV[:, 2] * 0.30], -1), 0.42)  # combed back
    grow = thick(FV) * body * (1 + lumps) + 0.04
    uv = np.stack([FV[:, 0] * 0.12, (FV[:, 1] - FV[:, 2]) * 0.05], -1)
    p, uvs, t = clip(v + n * grow[:, None], SKIN_T, np.minimum(h - low, FV[:, 2] - floor), uv)
    mesh.add(p, t, 2, uvs)


def lathe(mesh, rings, mat, centre=(0, 0, 160), closed=True):
    v, t, uv = grid(rings, closed)
    mesh.add(v, outward(v, t, centre), mat, uv * [6, 1])


def fedora(mesh):
    cy, z0 = 0.4, 166.2
    def warp(r):  # pinch the front, dent the crown
        r = r.copy()
        f = smooth(r[:, 1], 1, 8) * smooth(r[:, 2], z0 + 4, z0 + 9)
        r[:, 0] *= 1 - 0.30 * f
        return r
    prof = [(8.35, 10.3, 0), (8.35, 10.3, 1.5), (8.2, 10.15, 3.5), (7.9, 9.8, 6), (7.4, 9.2, 8.6), (6.6, 8.4, 10.6), (5.2, 6.9, 11.8), (3.4, 4.9, 11.4), (1.6, 2.8, 10.0), (0.05, 0.1, 9.4)]
    lathe(mesh, [warp(ring(a, b, z0 + h, cy)) for a, b, h in prof], 3)
    lathe(mesh, [ring(a, b, z0 + h, cy) for a, b, h in ((8.52, 10.48, 0.1), (8.55, 10.5, 1.5), (8.42, 10.38, 3.4), (8.1, 10.1, 3.5))], 4)
    a = np.radians(np.linspace(0, 360, 48, endpoint=False))
    def brim(out, lift):
        z = z0 + lift + (out / 6.2) * (1.5 * np.sin(a) ** 2 - 1.5 * smooth(np.cos(a), 0, 1) - 0.1)
        return np.stack([np.sin(a) * (8.3 + out * 0.95), np.cos(a) * (10.25 + out) + cy, z], -1)
    top = [brim(o, 0.1) for o in (0, 1.5, 3, 4.5, 6.2)]
    under = [brim(o, -0.2) for o in (6.2, 4.5, 3, 1.5, 0)]
    v, t, uv = grid(top + under, True)
    # faces up on top, down underneath
    t = outward(v, t, (0, cy, z0 - 0.2))
    mesh.add(v, t, 3, uv * [6, 1])


def police_cap(mesh):
    cy, z0 = 0.4, 165.2
    tilt = lambda r, k: np.column_stack([r[:, 0], r[:, 1], r[:, 2] + k * (r[:, 1] - cy) / 10])
    lathe(mesh, [ring(8.35, 10.2, z0 + h, cy) for h in (0, 1.3, 2.6, 3.8)], 4)
    prof = [(8.4, 10.25, 3.8, 0), (9.6, 11.4, 5.2, .5), (11.0, 12.6, 6.8, 1.2), (11.5, 13.0, 7.6, 1.5), (11.2, 12.6, 8.3, 1.5), (8.5, 9.6, 8.8, 1.5), (4, 5, 8.9, 1.5), (0.05, 0.1, 8.9, 1.5)]
    lathe(mesh, [tilt(ring(a, b, z0 + h, cy), k) for a, b, h, k in prof], 3)
    def visor(o, dz):
        a = np.radians(np.linspace(-68, 68, 25)); w = np.cos(a * 90 / 68)
        return np.stack([np.sin(a) * (8.4 + o * w * 0.4), np.cos(a) * (10.2 + o * w) + cy + 0.0, z0 + 0.6 - dz * w], -1)
    v, t, uv = grid([visor(0, 0), visor(1.6, .5), visor(3.2, 1.4), visor(4.6, 2.5), visor(4.5, 2.75), visor(3.1, 1.7), visor(0.1, .3)])
    mesh.add(v, outward(v, t, (0, 11, z0 - 1)), 4, uv)
    b, bt, buv = ball(np.array([0, cy + 11.9, z0 + 6.2]), 1.5, (1, 0.35, 1.25))
    mesh.add(b, bt, 5, buv)
    for s in (-1, 1):
        b, bt, buv = ball(np.array([s * 7.6, cy + 4.4, z0 + 1.0]), 0.55)
        mesh.add(b, bt, 5, buv)


def beanie(mesh):
    cy, z0 = 0.2, 163.8
    tilt = lambda r: np.column_stack([r[:, 0], r[:, 1], r[:, 2] + 0.14 * (r[:, 1] - cy)])
    rib = lambda r: np.column_stack([r[:, :2] * (1 + 0.012 * np.sin(np.arange(len(r)) * np.pi))[:, None], r[:, 2]])
    prof = [(8.5, 10.2, -0.3), (8.9, 10.6, 0.3), (9.0, 10.7, 2.5), (8.9, 10.6, 3.4), (8.4, 10.1, 3.8), (8.3, 10.0, 4.8), (7.6, 9.2, 7.2), (6.0, 7.4, 9.4), (3.4, 4.4, 10.8), (0.1, 0.1, 11.3)]
    lathe(mesh, [tilt(rib(ring(a, b, z0 + h, cy, 72))) for a, b, h in prof], 3)


def bob(mesh, v):
    """Chin-length waves round the sides and back, parted on one side."""
    hair_shell(mesh, v, lambda p: 1.1 + 0.7 * smooth(p[:, 2], 162, 169) + 0.5 * smooth(-p[:, 1], -2, 6), low=-0.2)
    a = np.linspace(48, 312, 64)
    rows = []
    for z, rx, ry, cy in ((169, 5.6, 7.0, -0.6), (167, 7.6, 8.8, -0.6), (164.5, 8.9, 10.0, -0.6), (161, 9.6, 10.6, -0.6), (157.5, 9.9, 10.8, -0.7), (154, 9.8, 10.4, -0.6), (151, 9.4, 9.6, -0.2), (149.2, 8.6, 8.6, 0.2)):
        r = ring(rx, ry, z, cy, 64, 48, 312)
        wave = 0.35 * np.sin(np.radians(a) * 9 + z * 0.8) + 0.18 * np.sin(np.radians(a) * 23 + z * 0.4)
        d = r - [0, cy, 0]; d[:, 2] = 0
        d /= np.linalg.norm(d, axis=1, keepdims=True)
        edge = smooth(np.minimum(a - 48, 312 - a), 0, 22)
        r += d * (wave * edge)[:, None]
        r[:, 1] += (1 - edge) * smooth(-z, -164, -156) * 1.6    # front locks sweep towards the cheeks
        r[:, 2] += 1.4 * (1 - edge) * smooth(-z, -153, -149)
        rows.append(r)
    v2, t, uv = grid(rows)
    mesh.add(v2, outward(v2, t, (0, 0, 160)), 2, uv * [5, 1])


CAST = {
    # tired private eye: fedora, stubble, long face
    "Detective": dict(shape=dict(jaw=.05, cheek=-.02, nose=.35, bridge=.15, brow=.25, gaunt=.45, chin=.35, long=.35, neck=.05),
                      skin=(196, 152, 126), lips=(158, 98, 88), hair=(38, 26, 20), beard=.62, tash=.55, bags=.5, lines=.35, brow_t=.55, arch=.35, iris=(84, 96, 96), hat="fedora"),
    "Marla": dict(shape=dict(jaw=-.10, cheek=.015, nose=-.35, nose_w=-.10, brow=-.15, lips=.28, lips_w=.18, chin=-.15, long=-.15, neck=-.17),
                  skin=(224, 184, 164), lips=(150, 18, 30), lip_k=.95, gloss=1.2, hair=(62, 22, 14), blush=.8, bags=.08, lines=.0, liner=1.0, shadow=(96, 62, 74), arch=.85, brow_z=.25, brow_t=.30, iris=(70, 108, 72), hat="bob"),
    # heavy-set lieutenant: grey, moustache, double chin
    "Cole": dict(shape=dict(jaw=.15, cheek=.09, nose=.25, nose_w=.14, brow=.3, belly=1.0, chin=.1, neck=.16),
                 skin=(206, 154, 134), lips=(160, 98, 90), hair=(112, 108, 104), beard=.12, tash=1.0, blush=1.6, bags=.55, lines=.5, brow_t=.6, arch=.25, iris=(96, 118, 132), hat="slick"),
    # dock worker: broad, beard, knit cap
    "Eddie": dict(shape=dict(jaw=.11, cheek=.04, nose=.05, nose_w=.22, brow=.35, lips=.2, chin=.25, neck=.15),
                  skin=(112, 74, 54), lips=(110, 64, 56), hair=(18, 14, 12), beard=1.0, tash=.9, bags=.2, lines=.2, brow_t=.6, arch=.3, iris=(58, 36, 22), hat="beanie"),
    # police surgeon: neat, handsome, a small moustache
    "Ashby": dict(shape=dict(jaw=.02, cheek=.0, nose=.12, nose_w=-.06, brow=.12, gaunt=.22, chin=.22, long=.18, neck=.0),
                  skin=(212, 168, 146), lips=(166, 104, 96), hair=(70, 46, 30), beard=.05, tash=.8, blush=.3, bags=.25, lines=.22, brow_t=.45, arch=.45, iris=(112, 134, 146), hat="slick"),
    # reporter: a different woman from Marla, not the same face twice
    "Inez": dict(shape=dict(jaw=-.04, cheek=.045, nose=-.15, nose_w=.04, brow=-.05, lips=.18, lips_w=.08, chin=-.05, long=-.05, neck=-.17),
                 skin=(172, 122, 96), lips=(138, 64, 58), lip_k=.6, gloss=.5, hair=(24, 17, 14), blush=.4, bags=.3, lines=.1, liner=.5, shadow=(96, 70, 66), arch=.6, brow_z=.15, brow_t=.4, iris=(62, 40, 26), hat="bob"),
    # a docker sleeping rough: nobody in the case
    "Docker": dict(shape=dict(jaw=.02, cheek=-.03, nose=.3, nose_w=.1, brow=.2, gaunt=.6, chin=.2, long=.1, neck=.0),
                   skin=(188, 142, 120), lips=(146, 96, 88), hair=(120, 114, 106), beard=.95, tash=.9, blush=1.2, bags=.6, lines=.6, brow_t=.5, arch=.3, iris=(90, 100, 104), hat="beanie"),
    # the city coroner: older, tired, clean-shaven, grey; a grey coat like the gentleman everyone describes
    "Pell": dict(shape=dict(jaw=-.02, cheek=-.04, nose=.28, nose_w=.02, brow=.22, gaunt=.4, chin=.05, long=.25, neck=.04),
                 skin=(204, 170, 152), lips=(150, 104, 98), hair=(150, 146, 140), beard=.08, tash=.0, blush=.9, bags=.7, lines=.7, brow_t=.5, arch=.3, iris=(110, 116, 112), hat="slick"),
    "CopA": dict(shape=dict(jaw=.08, cheek=.0, nose=.1, brow=.15, chin=.15, neck=.10),
                 skin=(202, 158, 134), lips=(164, 104, 94), hair=(52, 36, 24), beard=.22, tash=.2, bags=.15, iris=(72, 88, 104), hat="cap"),
    "CopB": dict(shape=dict(jaw=.02, cheek=.05, nose=.2, nose_w=.12, brow=.1, lips=.1, long=.2, neck=.06),
                 skin=(140, 98, 74), lips=(124, 74, 66), hair=(20, 15, 13), beard=.3, tash=.9, bags=.2, iris=(52, 34, 22), hat="cap"),
}


def build_head(name, k):
    v = shape(FV, k["shape"])
    mesh = Mesh()
    # One vertex per (position, uv) pair; normals come from the unsplit surface so seams stay smooth.
    n = np.zeros_like(v)
    for part in (0, 1, 3, 4):
        tn = normals(v, FT[FM == part])
        i = np.unique(FT[FM == part]); n[i] = tn[i]
    for part, slot in ((0, 0), (3, 1), (4, 1), (1, 6)):
        sel = (FM == part) & KEEP
        tri, uv = FT[sel].reshape(-1), FUV[sel].reshape(-1, 2).round(5)
        key, inv = np.unique(np.column_stack([tri, (uv * 1e5).round()]).astype(np.int64), axis=0, return_inverse=True)
        p, uvs, nn, dd, tt = clip(v[key[:, 0]], inv.reshape(-1, 3), NECK[key[:, 0]], key[:, 1:] / 1e5, n[key[:, 0]], MOVES[key[:, 0]])
        mesh.add(p, tt, slot, uvs, nn, dd)
    hat = k["hat"]
    if hat == "fedora":
        hair_shell(mesh, v, lambda p: 0.35 + 0 * p[:, 0]); fedora(mesh)
    elif hat == "cap":
        hair_shell(mesh, v, lambda p: 0.28 + 0 * p[:, 0]); police_cap(mesh)
    elif hat == "beanie":
        hair_shell(mesh, v, lambda p: 0.2 + 0 * p[:, 0]); beanie(mesh)
    elif hat == "slick":
        hair_shell(mesh, v, lambda p: 0.45 + 0.75 * smooth(p[:, 2], 162, 169) + 0.3 * smooth(-p[:, 1], 0, 8), recede=k.get("recede", 1.2))
    else:
        bob(mesh, v)
    mesh.save("Head_" + name, HEAD_BONE)
    paint_skin(name, k)
    paint_eye(name, k["iris"])


# ---------------------------------------------------------------- clothes (mannequin space)
# Material slots on a body: 0 coat, 1 trousers, 2 leather, 3 shirt, 4 tie, 5 metal.


def seg_dist(p, a, b):
    a, b = np.asarray(a, float), np.asarray(b, float)
    k = np.clip(((p - a) @ (b - a)) / ((b - a) @ (b - a)), 0, 1)
    return np.linalg.norm(p - (a + k[:, None] * (b - a)), axis=1)


def drape(v, t, group, free, iters=140):
    """Cloth over the body: hollows between muscles fill in, peaks stay, like fabric pulled over them.
    Each vertex only moves outwards, towards the average of its neighbours in the same group (so a
    sleeve never webs to the coat). free: 0..1 per vertex, how much it may move (0 at the neck and feet)."""
    from scipy import sparse
    e = np.vstack([t[:, [0, 1]], t[:, [1, 2]], t[:, [2, 0]]])
    e = e[group[e[:, 0]] == group[e[:, 1]]]
    A = sparse.coo_matrix((np.ones(len(e) * 2), (np.r_[e[:, 0], e[:, 1]], np.r_[e[:, 1], e[:, 0]])), shape=(len(v),) * 2).tocsr()
    A.data[:] = 1.0
    deg = np.maximum(np.asarray(A.sum(1)).ravel(), 1)
    v = v.copy()
    for i in range(iters):
        if i % 10 == 0:
            n = normals(v, t)
        out = ((A @ v / deg[:, None] - v) * n).sum(1)
        v += n * (np.clip(out, 0, None) * 0.6 * free)[:, None]
    return v


def hang_from_peaks(v, mask, cy=2.5, taper=0.12, step=2.0, bins=72):
    """A coat hangs from the chest and the shoulder blades. Below them it falls nearly straight (in by `taper` cm per
    cm), never back into the hollows over the stomach or the small of the back, so no muscle shows through.
    Works on the masked points' distance from the body's long axis, per angle and height."""
    p = v[mask].copy()
    a = np.arctan2(p[:, 0], p[:, 1] - cy)
    r = np.hypot(p[:, 0], p[:, 1] - cy)
    z0 = p[:, 2].min()
    fa = (a + np.pi) / (2 * np.pi) * bins
    fz = (p[:, 2] - z0) / step
    ai, zi = fa.astype(int) % bins, fz.astype(int)
    R = np.full((bins, zi.max() + 1), np.nan)
    for i, j, x in zip(ai, zi, r):
        R[i, j] = x if np.isnan(R[i, j]) else max(R[i, j], x)
    idx = np.arange(bins)
    for k in range(R.shape[1]):  # gaps round a band: fill from the neighbours either side
        ok = ~np.isnan(R[:, k])
        R[:, k] = np.interp(idx, idx[ok], R[ok, k], period=bins) if ok.any() else np.nan
    R = np.where(np.isnan(R), np.nanmax(R, axis=1, keepdims=True), R)
    for k in range(R.shape[1] - 2, -1, -1):  # from the shoulders down: hang from whatever stands out above
        R[:, k] = np.maximum(R[:, k], R[:, k + 1] - taper * step)
    R = ndimage.gaussian_filter(R, (1.2, 1.0), mode=("wrap", "nearest"))
    Rp = np.vstack([R[-1:], R, R[:1]])  # wrap round for the in-between lookup
    target = ndimage.map_coordinates(Rp, [fa - 0.5 + 1, np.clip(fz - 0.5, 0, R.shape[1] - 1)], order=1, mode="nearest")
    fade = smooth(p[:, 2].max() - p[:, 2], 0, 8)  # eases in under the collar: no step where it stops
    out = r + (np.maximum(r, target) - r) * fade
    p[:, 0], p[:, 1] = np.sin(a) * out, np.cos(a) * out + cy
    v = v.copy()
    v[mask] = p
    return v


def clothes(who, name, coat_hem, belt=True, tie=True, badge=False, snug=0.0):
    body, raw = load(who), load(who + "_raw")
    b = {k: np.array(x[0]) for k, x in body["bones"].items()}
    V, T = body["v"], body["t"]
    P = V * [np.where(True, 1, 1), 1, 1]
    A = np.column_stack([np.abs(P[:, 0]), P[:, 1], P[:, 2]])
    def arm_leg(A):
        tip = b["hand_l"] + (b["hand_l"] - b["lowerarm_l"]) * 0.7
        arm = np.minimum(seg_dist(A, b["upperarm_l"] + [2, 0, -2], b["lowerarm_l"]), np.minimum(seg_dist(A, b["lowerarm_l"], b["hand_l"]), seg_dist(A, b["hand_l"], tip)))
        leg = np.minimum(seg_dist(A, b["thigh_l"], b["calf_l"]), seg_dist(A, b["calf_l"], b["foot_l"]))
        trunk = np.minimum(seg_dist(A, b["pelvis"], b["spine_05"]), seg_dist(A, b["spine_05"], b["spine_05"] + [14, 0, 2]))
        wrist = (A - b["hand_l"]) @ ((b["hand_l"] - b["lowerarm_l"]) / np.linalg.norm(b["hand_l"] - b["lowerarm_l"]))
        return arm, leg, trunk, wrist
    arm, leg, trunk, wrist = arm_leg(A)
    isarm = (arm < leg) & (arm < trunk - 1.0) & (A[:, 0] > 17)
    z = V[:, 2]
    # Cloth, not skin: fill the hollows of the mannequin's muscles before anything is cut from it.
    isleg = ~isarm & (z < 92)
    group = np.where(isarm, np.where(V[:, 0] > 0, 1, 2), np.where(isleg & (z < 84), np.where(V[:, 0] > 0, 3, 4), 0))
    free = smooth(-z, -(b["neck_01"][2] - 4), -(b["neck_01"][2] - 12)) * smooth(z, 12.5, 18) * np.where(isarm, smooth(-wrist, 1, 5), 1.0)
    V = drape(V, T, group, free)
    V = hang_from_peaks(V, ~isarm & (z > 95) & (z < b["neck_01"][2] - 3))
    n = normals(V, T)
    mesh = Mesh()
    def piece(mask, grow, mat):
        t = T[mask[T].all(1) if False else mask[T].sum(1) >= 2]
        mesh.add(V + n * np.asarray(grow)[:, None] * np.ones((len(V), 1)), t, mat, np.column_stack([V[:, 0], V[:, 2]]) * 0.02)
    open_neck = np.hypot(V[:, 0], V[:, 1] - b["neck_01"][1] - 1.0) - 7.2 - 4.0 * smooth(-z, -b["neck_01"][2], -b["neck_01"][2] + 5) * (V[:, 1] > 1)
    neck_cut = (z > b["neck_01"][2] - 6) & (open_neck < 0) | (z > b["neck_01"][2] + 5)
    torso = ~isarm & (z > 97) & ~neck_cut
    waist = 1.5 + (2.4 - snug) * bump(z, 112, 13) + 0.8 * smooth(-z, -103, -97)
    cuff = 1.35 + 0.9 * smooth(wrist, -7, -1) + 1.1 * smooth(-wrist, 10, 30)  # ease: a sleeve is looser up the arm
    grow = np.where(isarm, cuff, waist)[:, None]
    above = np.where(z > b["neck_01"][2] - 6, np.minimum(open_neck, b["neck_01"][2] + 5 - z), 9.0)
    cp, cu, ct = clip(V + n * grow, T[(isarm | (z > 97))[T].sum(1) >= 2], np.where(isarm, 0.8 - wrist, above), np.column_stack([V[:, 0], V[:, 2]]) * 0.02)
    mesh.add(cp, ct, 0, cu)
    # Trousers. Where the coat hangs over them they are drawn 2.5 cm slimmer: never seen from outside, and a
    # long stride no longer pushes the thigh out through the front of the coat.
    under = smooth(z, coat_hem + 2, coat_hem + 9)
    piece(~isarm & (z <= 99) & (z > 8.5), 0.9 + 0.9 * smooth(-z, -40, -12) - 0.4 * smooth(z, 80, 95) - 2.5 * under, 1)
    feet = V + n * 0.5
    ft = T[(z[T] < 12.5).all(1) & ~isarm[T].any(1)]
    mesh.add(feet, ft, 2)
    for s in (-1, 1):  # soles and heels
        c = b["ball_l"] * [s, 1, 1]
    # gloves: the mannequin's own fingers
    RA = np.column_stack([np.abs(raw["v"][:, 0]), raw["v"][:, 1], raw["v"][:, 2]])
    rarm, rleg, rtrunk, rwrist = arm_leg(RA)
    rh = (rarm < rleg) & (rarm < rtrunk - 1) & (RA[:, 0] > 30) & (rwrist > -3.0)
    rn = normals(raw["v"], raw["t"])
    mesh.add(raw["v"] + rn * 0.12, raw["t"][rh[raw["t"]].all(1)], 2)

    # the coat's own surface, for things that sit on it
    skin = V + n * np.where(isarm, cuff, waist)[:, None]
    f = torso & (n[:, 1] > 0.15)
    front_l, front_n = LinearNDInterpolator(skin[f][:, [0, 2]], skin[f][:, 1]), NearestNDInterpolator(skin[f][:, [0, 2]], skin[f][:, 1])
    def yf(x, zz):
        q = np.column_stack([np.ravel(x), np.ravel(zz)])
        y = front_l(q); bad = np.isnan(y); y[bad] = front_n(q[bad]); return y
    def radius(z0, count=48, pad=0.5):
        m = torso & (np.abs(z - z0) < 4.0)
        ang = np.degrees(np.arctan2(skin[m][:, 0], skin[m][:, 1] - 2.5)) % 360
        r = np.hypot(skin[m][:, 0], skin[m][:, 1] - 2.5)
        out = np.array([r[np.abs((ang - a + 180) % 360 - 180) < 9].max() if (np.abs((ang - a + 180) % 360 - 180) < 9).any() else np.nan for a in np.linspace(0, 360, count, endpoint=False)])
        out = np.where(np.isnan(out), np.nanmean(out), out)
        return ndimage.gaussian_filter1d(out, 1.5, mode="wrap") + pad
    def band(r, zz):
        a = np.radians(np.linspace(0, 360, len(r), endpoint=False))
        return np.stack([np.sin(a) * r, np.cos(a) * r + 2.5, np.broadcast_to(zz, a.shape)], -1)

    # skirt of the coat: hangs from the hips, with folds. It starts up under the belt, outside the body panel, so the
    # body panel's cut edge is never seen.
    top = radius(106.5, 72, 0.35)
    rows, a = [], np.radians(np.linspace(0, 360, 72, endpoint=False))
    for k in np.linspace(0, 1, 10):
        zz = 107 + (coat_hem - 107) * k
        hang = np.sqrt(1 / ((np.sin(a) / (19.8 + 2.6 * k * (101 - coat_hem) / 50)) ** 2 + (np.cos(a) / (13.8 + 3.4 * k * (101 - coat_hem) / 50)) ** 2))  # room for the knee to come forward
        r = top + (np.maximum(hang, top) - top) * smooth(k, 0, 0.5) + 0.8 * k * np.sin(a * 13) * (101 - coat_hem) / 50
        rows.append(np.stack([np.sin(a) * r, np.cos(a) * r + 2.5 + 1.0 * k, np.full(a.shape, zz)], -1))
    sv, st, suv = grid(rows, True)
    st = outward(sv, st, (0, 2.5, 80))
    mesh.add(sv, st, 0, suv * [4, 1])

    if belt:
        r = radius(108, 48, 0.75)
        bv, bt, buv = grid([band(r - 0.5, 110.6), band(r, 110.2), band(r, 106.4), band(r - 0.5, 106.0)], True)
        mesh.add(bv, outward(bv, bt, (0, 2.5, 108)), 2, buv)
        y0 = float(yf([0], [108])[0])
        for c, h in (((0, y0 + 1.2, 110.1), (2.6, .35, .45)), ((0, y0 + 1.2, 106.5), (2.6, .35, .45)), ((-2.4, y0 + 1.2, 108.3), (.4, .35, 2.2)), ((2.4, y0 + 1.2, 108.3), (.4, .35, 2.2))):
            mesh.add(*slab(c, h), 5)
    def sheet(fn, nu, nv, mat, lift):
        u, w = np.meshgrid(np.linspace(0, 1, nu), np.linspace(0, 1, nv))
        x, zz = fn(u, w)
        y = yf(x, zz).reshape(x.shape) + lift
        v, t, uv = grid(np.stack([x, y, zz], -1))
        mesh.add(v, outward(v, t, (0, -40, 130)), mat, uv)
    zt, zb = b["neck_01"][2] - 1.0, 119.0
    width = lambda w: 0.2 + 6.3 * w
    sheet(lambda u, w: ((u * 2 - 1) * width(w), zb + (zt - zb) * w), 11, 14, 3, 0.6)
    if tie:
        sheet(lambda u, w: ((u * 2 - 1) * np.interp(w, [0, .05, .25, .9, .93, 1], [0.1, 2.0, 2.3, 1.1, 1.9, 2.1]), zb + 2 + (zt - zb - 3) * w), 5, 18, 4, 0.8)
    for s in (-1, 1):
        def lapel(u, w, s=s):
            edge = width(w) - 0.4
            return s * (edge + u * np.interp(w, [0, .1, .62, .70, .74, 1], [0.6, 2.2, 6.0, 6.4, 4.2, 5.0])), zb - 2 + (zt + 1 - zb + 2) * w + u * 0.8
        sheet(lapel, 5, 16, 0, 0.95)
        for zz in ((117, 100) if coat_hem > 70 else (116, 101, 92)):
            x0 = s * 6.0 if coat_hem < 70 else 0.0
            bb, bt, _ = ball(np.array([x0, float(yf([x0], [max(zz, 98)])[0]) + (0.4 if zz > 107 else 0.9 if zz > 97 else 1.6), zz]), 0.95, (1, .35, 1), 6)
            mesh.add(bb, bt, 2)
        # no pocket flaps: a stiff flap can't follow the skirt as it swings, so these are slash pockets
    # collar: turned up at the back, open at the front
    rows = []
    cz, cy0 = b["neck_01"][2], b["neck_01"][1]
    for k, (grow, up) in enumerate(((0.0, -2.2), (0.3, 1.0), (0.9, 3.6), (1.9, 5.2), (2.3, 4.6), (2.9, 1.2), (3.4, -1.2))):
        ang = np.linspace(34, 326, 41)
        back = smooth(np.minimum(ang - 34, 326 - ang), 0, 70)
        r = ring(7.7 + grow, 7.4 + grow, 0.0, cy0 + 0.6, 41, 34, 326)
        r[:, 2] = cz + 0.6 + up * (0.55 + 0.45 * back) + 2.0 * back - (1 - back) * 2.2
        rows.append(r)
    cv, ct, cuv = grid(rows)
    mesh.add(cv, outward(cv, ct, (0, cy0, cz)), 0, cuv * [4, 1])
    # the shirt's own collar
    rows = []
    for grow, up in ((0.0, -3.0), (0.1, 1.4), (0.5, 2.2), (1.1, 0.4), (1.5, -0.6)):
        r = ring(6.6 + grow, 6.7 + grow, 0.0, cy0 + 0.7, 41, 12, 348)
        ang = np.linspace(12, 348, 41)
        r[:, 2] = cz + 0.2 + up + 1.6 * smooth(np.minimum(ang - 12, 348 - ang), 0, 110)
        rows.append(r)
    cv, ct, cuv = grid(rows)
    mesh.add(cv, outward(cv, ct, (0, cy0, cz)), 3, cuv)
    if badge:
        bb, bt, _ = ball(np.array([8.5, float(yf([8.5], [131])[0]) + .3, 131]), 2.3, (.85, .28, 1.1), 8)
        mesh.add(bb, bt, 5)
        for s in (-1, 1):
            mesh.add(*slab((s * 16.5, -1.0, b["upperarm_l"][2] + 8.6), (4.2, 2.1, .45)), 2)
    mesh.save("Body_" + name)


ONLY = sys.argv[2:]
for name, k in CAST.items():
    if not ONLY or name in ONLY:
        build_head(name, k)
if ONLY:
    sys.exit(0)
clothes("manny", "CoatBroad", 56)
clothes("quinn", "CoatSlim", 54, snug=1.2, tie=False)
clothes("manny", "Uniform", 84, badge=True)
clothes("manny", "WorkJacket", 88, belt=False, tie=False)
