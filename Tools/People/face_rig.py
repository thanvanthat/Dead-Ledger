"""Reads Epic's MetaHuman base face rig (SKM_Face.dna, shipped with the engine) and works out how every point of
the face moves for a blink, a look, an open mouth and so on. build_people.py turns those into morph targets.

  py face_rig.py <SKM_Face.dna> <work folder>      (self-check: compares with the base face from export_base.py)

The layout follows Engine/Plugins/Animation/RigLogic/.../dna/DNA.h. Big-endian. Joints only: the rig's
blend shapes are fine wrinkles that a game head at this size doesn't need.
"""
import json, struct, sys
import numpy as np
from scipy.spatial import cKDTree

DNA = "C:/Users/thanv/Desktop/UE_5.8/Engine/Plugins/MetaHuman/MetaHumanCoreTechLib/Content/ArchetypeDNA/SKM_Face.dna"

# Each motion is a mix of the rig's own controls (CTRL_expressions_<name>); "LR" means both sides.
MOTIONS = {
    "Blink": {"eyeBlinkLR": 1},
    "LookL": {"eyeLookLeftLR": 1},
    "LookR": {"eyeLookRightLR": 1},
    "LookU": {"eyeLookUpLR": 1},
    "LookD": {"eyeLookDownLR": 1},
    "Open": {"jawOpen": .55, "mouthLowerLipRollInLR": .3},
    "Wide": {"mouthStretchLR": .5, "mouthUpperLipRaiseLR": .3, "mouthLowerLipDepressLR": .4, "jawOpen": .12},
    "Round": {"mouthFunnelULR": .7, "mouthFunnelDLR": .7, "jawOpen": .25},
    "Angry": {"browDownLR": 1, "browLateralLR": .8, "eyeSquintInnerLR": .6, "noseWrinkleLR": .3, "mouthLipsTogetherULR": .2, "mouthCornerDepressLR": .35},
    "Worry": {"browRaiseInLR": .9, "browLateralLR": .5, "eyeWidenLR": .25, "mouthCornerDepressLR": .4},
    "Smile": {"mouthCornerPullLR": .55, "eyeCheekRaiseLR": .3, "mouthDimpleLR": .2},
    "Pain": {"eyeFaceScrunchLR": .5, "eyeBlinkLR": .7, "browDownLR": .9, "browLateralLR": .6, "noseWrinkleLR": .6, "mouthStretchLR": .5, "jawOpen": .25},
}


class Reader:
    def __init__(self, data):
        self.d, self.p = data, 0

    def n(self, code):
        v = struct.unpack_from(">" + code, self.d, self.p)[0]
        self.p += struct.calcsize(code)
        return v

    def arr(self, code):
        c = self.n("I")
        a = np.frombuffer(self.d, ">" + code, c, self.p)
        self.p += a.nbytes
        return a.astype(code)

    def text(self):
        c = self.n("I")
        self.p += c
        return self.d[self.p - c:self.p].decode("utf-8", "replace")

    def many(self, f):
        return [f() for _ in range(self.n("I"))]

    def lods(self):
        return self.arr("u2"), self.many(lambda: self.arr("u2"))

    def vec3(self):
        return np.stack([self.arr("f4") for _ in range(3)], -1).astype(float)


def read(path):
    r = Reader(open(path, "rb").read())
    assert r.d[:3] == b"DNA"
    r.p = 7
    layers = {}
    for _ in range(r.n("I")):
        name, _, off, _ = struct.unpack_from(">4sIII", r.d, r.p)
        layers[name] = off
        r.p += 16
    o = {}
    r.p = layers[b"defn"]
    for _ in range(4):
        r.lods()
    r.many(r.text)                                   # control-board names
    o["controls"] = r.many(r.text)
    o["joints"] = r.many(r.text)
    r.many(r.text), r.many(r.text)                   # blend shapes, wrinkle maps
    o["meshes"] = r.many(r.text)
    r.arr("u2"), r.arr("u2")
    o["parent"] = r.arr("u2")
    o["t"], o["r"] = r.vec3(), r.vec3()

    r.p = layers[b"bhvr"]
    o["psd_count"] = r.n("H")
    for code in ("u2", "u2", "f4", "f4", "f4", "f4"):
        r.arr(code)                                  # board controls to raw controls: we set raw ones
    o["psd"] = (r.arr("u2"), r.arr("u2"), r.arr("f4"))
    r.n("H"), r.n("H")
    o["groups"] = r.many(lambda: (r.arr("u2"), r.arr("u2"), r.arr("u2"), r.arr("f4"), r.arr("u2")))

    r.p = layers[b"geom"]
    o["geo"] = []
    for _ in range(r.n("I")):
        size = r.n("I")
        start = r.p
        pos = r.vec3()
        uv = np.stack([r.arr("f4"), r.arr("f4")], -1).astype(float)
        r.vec3()
        corner = np.stack([r.arr("u4"), r.arr("u4"), r.arr("u4")][:2], -1)
        corner = np.unique(corner, axis=0)
        r.many(lambda: r.arr("u4"))
        r.n("H")
        o["geo"].append((pos, r.many(lambda: (r.arr("f4"), r.arr("u2"))), corner[:, 0], uv[corner[:, 1]]))
        r.p = start + size
    return o


def euler(deg):
    """Rotation matrices for x-then-y-then-z angles."""
    c, s = np.cos(np.radians(deg)), np.sin(np.radians(deg))
    m = np.zeros((len(deg), 3, 3))
    cx, cy, cz, sx, sy, sz = c[:, 0], c[:, 1], c[:, 2], s[:, 0], s[:, 1], s[:, 2]
    m[:, 0] = np.stack([cy * cz, sx * sy * cz - cx * sz, cx * sy * cz + sx * sz], -1)
    m[:, 1] = np.stack([cy * sz, sx * sy * sz + cx * cz, cx * sy * sz - sx * cz], -1)
    m[:, 2] = np.stack([-sy, sx * cy, cx * cy], -1)
    return m


def world(o, dt=0.0, dr=None):
    local = euler(o["r"])
    if dr is not None:
        local = local @ euler(dr)
    t = o["t"] + dt
    R, T = np.zeros_like(local), np.zeros_like(t)
    for j, p in enumerate(o["parent"]):              # parents come first
        if p == j:
            R[j], T[j] = local[j], t[j]
        else:
            R[j], T[j] = R[p] @ local[j], T[p] + R[p] @ t[j]
    return R, T


def joint_motion(o, mix):
    raw = dict(zip(o["controls"], range(len(o["controls"]))))
    c = np.zeros(1 + max(int(max(o["psd"][0].max(), o["psd"][1].max())), max(int(g[1].max(initial=0)) for g in o["groups"])))
    for name, x in mix.items():
        for full in ([name[:-2] + "L", name[:-2] + "R"] if name.endswith("LR") else [name]):
            key = "CTRL_expressions." + full
            key = key if key in raw else "CTRL_expressions_" + full
            c[raw[key]] = x
    rows, cols, vals = o["psd"]
    prod = {}
    for i, j, x in zip(rows, cols, vals):            # corrective poses: products of other controls
        prod[i] = prod.get(i, 1.0) * c[j] * x
    for i, x in prod.items():
        c[i] = np.clip(x, 0, 1)
    out = np.zeros(9 * len(o["joints"]))
    for _, ins, outs, values, _ in o["groups"]:
        if len(outs):
            out[outs] += values.reshape(len(outs), len(ins)) @ c[ins]
    out = out.reshape(-1, 9)
    return out[:, :3], out[:, 3:6]


def motions(path=DNA):
    """{mesh name: (points, {motion: how far each point moves})}, in the engine's axes (+Z up, +Y the face)."""
    o = read(path)
    R0, T0 = world(o)
    moved = {}
    for name, mix in MOTIONS.items():
        R, T = world(o, *joint_motion(o, mix))
        M = R @ R0.transpose(0, 2, 1)
        moved[name] = (M, T - np.einsum("jab,jb->ja", M, T0))
    out = {}
    for mesh, (pos, skin, at, uv) in zip(o["meshes"], o["geo"]):
        if not mesh.endswith(("head_lod0_mesh", "teeth_lod0_mesh", "eyeLeft_lod0_mesh", "eyeRight_lod0_mesh")):
            continue
        v = np.repeat(np.arange(len(skin)), [len(w) for w, _ in skin])
        w = np.concatenate([w for w, _ in skin])
        j = np.concatenate([i for _, i in skin])
        d = {}
        for name, (M, T) in moved.items():
            q = np.zeros_like(pos)
            np.add.at(q, v, w[:, None] * (np.einsum("nab,nb->na", M[j], pos[v]) + T[j]))
            d[name] = (q - pos)[:, [0, 2, 1]]
        out[next(k for k in ("head", "teeth", "eyeLeft", "eyeRight") if mesh.startswith(k))] = (pos[:, [0, 2, 1]][at], {k: x[at] for k, x in d.items()}, uv)
    return out


PARTS = {0: "head", 1: "teeth", 3: "eyeLeft", 4: "eyeRight"}  # the base face's materials


def on_face(face, path=DNA):
    """{motion: how far each point of the base face moves}. The two heads stand in different places but share their
    texture layout, so points are matched by texture coordinate. face: the arrays export_base.py wrote."""
    v, t, ids, uv = (np.array(face[k]) for k in ("v", "t", "m", "uv"))
    rig = motions(path)
    out = {name: np.zeros_like(v) for name in MOTIONS}
    pairs, jobs = [], []
    for part, mesh in PARTS.items():
        pos, d, muv = rig[mesh]
        tri = ids == part
        idx, first = np.unique(t[tri].reshape(-1), return_index=True)
        here = uv[tri].reshape(-1, 2)[first]
        best = min(((cKDTree(q).query(here, k=3), flip) for flip, q in ((0, muv), (1, np.stack([muv[:, 0], 1 - muv[:, 1]], -1)))), key=lambda b: b[0][0][:, 0].mean())
        dist, near = best[0]
        w = 1 / (dist + 1e-5) ** 2
        w /= w.sum(1, keepdims=True)
        jobs.append((idx, near, w, d))
        pairs.append((v[idx], (pos[near] * w[..., None]).sum(1), dist[:, 0]))
    a = np.concatenate([p for _, p, _ in pairs]); b = np.concatenate([p for p, _, _ in pairs])
    keep = b[:, 2] > 150                             # the face itself, not the neck
    a0, b0 = a[keep].mean(0), b[keep].mean(0)
    u, _, w = np.linalg.svd((a[keep] - a0).T @ (b[keep] - b0))
    R = (u @ np.diag([1, 1, np.linalg.det(u @ w)]) @ w).T
    for idx, near, w, d in jobs:
        for name in MOTIONS:
            out[name][idx] = (d[name][near] * w[..., None]).sum(1) @ R.T
    off = np.linalg.norm((a[keep] - a0) @ R.T + b0 - b[keep], axis=1)
    return out, off, [p[2].max() for p in pairs]


if __name__ == "__main__":
    path = sys.argv[1] if len(sys.argv) > 1 else DNA
    face = json.load(open(sys.argv[2] + "/face.json"))
    d, off, uv_gap = on_face(face, path)
    print("after matching, the heads differ by %.3f cm (worst %.2f); texture gaps %s" % (off.mean(), off.max(), np.round(uv_gap, 4)))
    print({k: round(float(np.linalg.norm(x, axis=1).max()), 2) for k, x in d.items()})
    assert np.median(off) < 0.4, "the rig and the base face are not the same head"
    ids, t, v = np.array(face["m"]), np.array(face["t"]), np.array(face["v"])
    skin, eye = np.unique(t[ids == 0]), np.unique(t[np.isin(ids, (3, 4))])
    assert d["Blink"][skin, 2].min() < -0.4 and np.abs(d["Blink"][eye]).max() < 0.3, "a blink brings the eyelid down, not the eye"
    chin = skin[(np.abs(v[skin, 0]) < 1) & (v[skin, 1] > 6) & (v[skin, 2] < 151) & (v[skin, 2] > 148)]
    assert d["Open"][chin, 2].mean() < -0.5, "an open mouth drops the chin"
    assert np.abs(d["Blink"][v[:, 2] < 145]).max() < 0.1, "a blink leaves the neck alone"
    print("ok")
