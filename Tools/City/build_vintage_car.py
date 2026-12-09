"""Locke's car: "1930s vintage car" by NimZeWarhog (Fab, CC-BY), made ready for ADLCar.
  py build_vintage_car.py <work folder>     then import_vintage_car.py in Unreal

Reads SourceArt/VintageCar/1930s_vintage_car.glb and writes, in the city mesh format (see build_city.py):
  city_VintageBody.json   everything but the four road wheels (the side-mounted spares stay on the body)
  city_VintageWheel.json  one road wheel, centred on its hub, the axle along Y
  city_VintageParked.json the whole car in one piece, for the parked cars and the cabs
  vintage_car.json        where the wheels go, the wheel radius and the light positions
The car is turned to Unreal's axes (nose to +X, Z up), scaled to 4.7 m long and stood on the ground (z = 0).
"""
import json, os, struct, sys
import numpy as np

W = sys.argv[1].replace("\\", "/").rstrip("/") + "/"
ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
GLB = os.path.join(ROOT, "SourceArt", "VintageCar", "1930s_vintage_car.glb")
LENGTH = 470.0  # cm: a big late-thirties sedan, 1.9 m tall on 35-inch wheels

# Material slots, in the order import_vintage_car.py makes them.
SLOT = {"leaf": 0, "mudflaps": 1, "Material": 2, "cloth": 3, "Material.001": 4, "tyre": 5}
LIGHTS = 6  # the lamp glass gets its own slot, so it can glow


def load():
    b = open(GLB, "rb").read()
    n = struct.unpack("<I", b[12:16])[0]
    j = json.loads(b[20:20 + n]); data = b[20 + n + 8:]
    def acc(i):
        a = j["accessors"][i]; v = j["bufferViews"][a["bufferView"]]
        dt = {5126: np.float32, 5125: np.uint32, 5123: np.uint16}[a["componentType"]]
        k = {"SCALAR": 1, "VEC2": 2, "VEC3": 3}[a["type"]]
        off = v.get("byteOffset", 0) + a.get("byteOffset", 0)
        return np.frombuffer(data, dt, a["count"] * k, off).reshape(a["count"], k) if k > 1 else np.frombuffer(data, dt, a["count"], off)
    # Each part's group node places it; all share one turn, but the leaf springs sit 0.1 higher. Use each node relative to the body's.
    mat_of = lambda k: np.array(j["nodes"][k]["matrix"]).reshape(4, 4).T
    ref = np.linalg.inv(mat_of(next(k for k, nd in enumerate(j["nodes"]) if nd.get("name") == "body")))
    place = {c: ref @ mat_of(k) for k, nd in enumerate(j["nodes"]) if "matrix" in nd for c in nd.get("children", [])}
    parts = []
    for k, nd in enumerate(j["nodes"]):
        if "mesh" not in nd:
            continue
        m, R = j["meshes"][nd["mesh"]], place[k]
        for p in m["primitives"]:
            mat = j["materials"][p["material"]]["name"]
            at = p["attributes"]
            parts.append(dict(name=m["name"], slot=LIGHTS if m["name"].startswith("lights") else SLOT[mat],
                              v=acc(at["POSITION"]).astype(float) @ R[:3, :3].T + R[:3, 3], n=acc(at["NORMAL"]).astype(float) @ R[:3, :3].T,
                              uv=acc(at["TEXCOORD_0"]).astype(float), t=acc(p["indices"]).astype(int).reshape(-1, 3)))
    return parts


def islands(v, t):
    """Connected pieces of a mesh, joining vertices that sit on the same spot."""
    key = np.unique(np.round(v, 3), axis=0, return_inverse=True)[1].ravel()
    parent = np.arange(key.max() + 1)
    def find(a):
        while parent[a] != a:
            parent[a] = parent[parent[a]]; a = parent[a]
        return a
    for a, b, c in key[t]:
        ra, rb, rc = find(a), find(b), find(c)
        parent[rb] = ra; parent[find(rc)] = ra
    root = np.array([find(k) for k in key])
    return root  # per vertex


def to_unreal(v):
    """Model: x right, y forward, z up. Unreal: X forward, Y right, Z up."""
    return np.stack([v[:, 1], v[:, 0], v[:, 2]], -1)


parts = load()
for p in parts:  # turn every part to Unreal axes now. The swap is also the right- to left-handed change, so the
    p["v"], p["n"] = to_unreal(p["v"]), to_unreal(p["n"])  # winding stays as it is: turning it round drew the car inside out

allv = np.vstack([p["v"] for p in parts])
lo, hi = allv.min(0), allv.max(0)
scale = LENGTH / (hi[0] - lo[0])
centre = np.array([(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, 0.0])

# The wheels: find each wheel's pieces (tyre, hub, cap), then tell the road wheels from the spares.
wheel_parts = [p for p in parts if p["name"].startswith("wheels")]
pieces = []
for p in wheel_parts:
    root = islands(p["v"], p["t"])
    for r in np.unique(root):
        sel = root == r
        pieces.append((p, sel, p["v"][sel].mean(0)))
tyre = [x for x in pieces if x[0]["name"].startswith("wheels_tyre")]
centres = np.array([c for _, _, c in tyre])
road = [i for i in np.argsort(centres[:, 2])[:4]]  # the four lowest are on the road
road_c = centres[road]
radius = float(np.mean([(tyre[i][0]["v"][tyre[i][1]][:, 2].max() - tyre[i][0]["v"][tyre[i][1]][:, 2].min()) / 2 for i in road]))
print("tyres", len(tyre), "road wheel centres", road_c.round(2).tolist(), "radius", round(radius, 3))

# Every wheel piece goes with the nearest road wheel, if it's close enough; otherwise it stays on the body (spares).
owner = []
for p, sel, c in pieces:
    d = np.linalg.norm(road_c - c, axis=1)
    owner.append(int(np.argmin(d)) if d.min() < radius * 0.8 else -1)

ground = min(tyre[i][0]["v"][tyre[i][1]][:, 2].min() for i in road)
centre[2] = ground


class Out:
    def __init__(self): self.v, self.n, self.uv, self.t, self.m, self.c = [], [], [], [], [], 0
    def add(self, p, vsel, origin):
        idx = np.nonzero(vsel)[0]; remap = -np.ones(len(p["v"]), int); remap[idx] = np.arange(len(idx))
        tri = p["t"][np.all(vsel[p["t"]], axis=1)]
        self.v.append((p["v"][idx] - origin) * scale); self.n.append(p["n"][idx]); self.uv.append(p["uv"][idx])
        self.t.append(remap[tri] + self.c); self.m.append(np.full(len(tri), p["slot"])); self.c += len(idx)
    def save(self, name):
        v, n, t = np.vstack(self.v), np.vstack(self.n), np.vstack(self.t)
        f = np.cross(v[t[:, 2]] - v[t[:, 0]], v[t[:, 1]] - v[t[:, 0]])  # outward in Unreal, as in build_city.py
        assert (np.einsum("ij,ij->i", f, n[t].sum(1)) > 0).mean() > 0.95, name + ": faces turned inward"
        used = sorted(set(np.concatenate(self.m).tolist())); m = np.searchsorted(used, np.concatenate(self.m))
        json.dump({"v": np.vstack(self.v).round(2).tolist(), "n": np.vstack(self.n).round(3).tolist(), "uv": np.vstack(self.uv).round(4).tolist(),
                   "t": np.vstack(self.t).tolist(), "m": m.tolist(), "slots": used}, open(W + "city_" + name + ".json", "w"))
        print(name, sum(len(v) for v in self.v), "verts", len(m), "tris")


body = Out()
for p in parts:
    if p["name"].startswith("wheels"):
        continue
    body.add(p, np.ones(len(p["v"]), bool), centre)
for (p, sel, c), o in zip(pieces, owner):
    if o < 0:
        body.add(p, sel, centre)
body.save("VintageBody")

# The parked cars along the kerbs: the whole car in one piece, wheels and all.
whole = Out()
for p in parts:
    whole.add(p, np.ones(len(p["v"]), bool), centre)
whole.save("VintageParked")

# One wheel, from the front left road wheel, centred on its hub. It turns about Y.
fl = min(range(4), key=lambda i: (-road_c[i][0], road_c[i][1]))
wheel = Out()
for (p, sel, c), o in zip(pieces, owner):
    if o == fl:
        wheel.add(p, sel, road_c[fl])
wheel.save("VintageWheel")

# Lamps: the light glass, split into its pieces; the front ones are headlamps, the back ones tail lamps.
lp = next(p for p in parts if p["name"].startswith("lights"))
root = islands(lp["v"], lp["t"])
lamps = [((lp["v"][root == r].mean(0) - centre) * scale).round(1).tolist() for r in np.unique(root)]
wheels = [((c - centre) * scale).round(1).tolist() for c in road_c]
json.dump({"wheels": wheels, "radius": round(radius * scale, 1), "lamps": lamps,
           "size": ((hi - lo) * scale).round(1).tolist()}, open(W + "vintage_car.json", "w"), indent=1)
print("wheels", wheels, "radius", round(radius * scale, 1)); print("lamps", lamps); print("size", ((hi - lo) * scale).round(1).tolist())

# ---------------------------------------------------------------- doors and cabin (ADLCar: Locke opens his door and gets in)
# The front doors are clean panels in the model: x -87..22.6 cm, z 50..174, at |y| 60..74, paint plus the chrome of the
# window frame and the handle. Each becomes its own mesh, pivoted on its hinge at the front edge. What you see of the
# car (VintageShell) is the body without them, with a plain cabin behind: dark walls facing in, a bench seat, a wheel.
# VintageBody stays whole: it is the car's collision.
DOOR = dict(x=(-89.0, 24.0), z=(48.0, 176.0))
HINGE_X = 22.6


def door_tris(v, t, slot_of, side):
    p = v[t]
    inside = np.all((p[:, :, 0] > DOOR["x"][0]) & (p[:, :, 0] < DOOR["x"][1]) & (p[:, :, 2] > DOOR["z"][0]) & (p[:, :, 2] < DOOR["z"][1])
                    & (p[:, :, 1] * side > 60), axis=1)
    return inside & np.isin(slot_of, [2, 4])  # paint and chrome; the roof's canvas stays


def box(lo, hi, inward):
    """Six quads; their faces point out of the box, or into it."""
    lo, hi = np.asarray(lo, float), np.asarray(hi, float)
    c = np.array([[x, y, z] for x in (lo[0], hi[0]) for y in (lo[1], hi[1]) for z in (lo[2], hi[2])])
    quads = [(0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)]  # -x +x -y +y -z +z
    tris = []
    for a, b, cc, d in quads:
        tris += [(a, b, cc), (a, cc, d)]
    tris = np.array(tris)
    centre = (lo + hi) / 2
    f = np.cross(c[tris[:, 2]] - c[tris[:, 0]], c[tris[:, 1]] - c[tris[:, 0]])  # outward in Unreal's winding
    out = np.einsum("ij,ij->i", f, c[tris].mean(1) - centre) > 0
    tris[out == inward] = tris[out == inward][:, ::-1]
    return c, tris


def part_json(v, t, slots_per_tri, name, origin=(0, 0, 0)):
    """Flat-shaded (each triangle its own corners): fine for the boxes, and the doors keep the body's normals below."""
    v = v - np.asarray(origin, float)
    used = sorted(set(slots_per_tri.tolist()))
    json.dump({"v": v.round(2).tolist(), "n": NRM[name].round(3).tolist(), "uv": UVS[name].round(4).tolist(), "t": t.tolist(),
               "m": np.searchsorted(used, slots_per_tri).tolist(), "slots": used}, open(W + "city_" + name + ".json", "w"))
    print(name, len(v), "verts", len(t), "tris")


NRM, UVS = {}, {}
bd = json.load(open(W + "city_VintageBody.json"))
bv, bn, buv, bt = np.array(bd["v"]), np.array(bd["n"]), np.array(bd["uv"]), np.array(bd["t"])
bslot = np.array(bd["slots"])[np.array(bd["m"])]
keep = np.ones(len(bt), bool)
hinges = {}
for side, name in ((-1, "VintageDoorL"), (1, "VintageDoorR")):
    sel = door_tris(bv, bt, bslot, side)
    keep &= ~sel
    used = np.unique(bt[sel]); remap = -np.ones(len(bv), int); remap[used] = np.arange(len(used))
    hinge = np.array([HINGE_X, side * float(np.abs(bv[used][bv[used][:, 0] > HINGE_X - 6][:, 1]).max()), 0.0])
    hinges[name] = hinge.round(1).tolist()
    NRM[name], UVS[name] = bn[used], buv[used]
    part_json(bv[used], remap[bt[sel]], bslot[sel], name, hinge)

# The cabin: walls just inside the doors, floor, roof lining, firewall and back; a bench seat and a wheel.
pieces = [(box((-115, -57, 47), (23.5, 57, 172), True), 1),       # the cabin, seen from inside
          (box((-100, -54, 47), (-55, 54, 84), False), 3),      # bench cushion: Locke's hips at 92 (DLCar.h Seat)
          (box((-112, -54, 47), (-100, 54, 132), False), 3),    # bench back
          (box((10, -56, 88), (23, 56, 116), False), 1)]         # dashboard
ring = []
for i in range(20):  # steering wheel: a 38 cm ring, tipped back toward the driver
    a0, a1 = 2 * np.pi * i / 20, 2 * np.pi * (i + 1) / 20
    rot = lambda a, r: np.array([-38 - np.sin(a) * r * 0.45, -30 + np.cos(a) * r, 126 + np.sin(a) * r * 0.9])  # where his hands are
    for (u0, u1) in ((19, 17), ):
        q = [rot(a0, u0), rot(a1, u0), rot(a1, u1), rot(a0, u1)]
        ring.append(np.array(q))
cv, ct, cs, cn = [], [], [], []
count = 0
for (c, tris), slot in pieces:
    pv = c[tris].reshape(-1, 3); f = np.cross(pv[2::3] - pv[0::3], pv[1::3] - pv[0::3])
    n = np.repeat(f / np.linalg.norm(f, axis=1, keepdims=True), 3, axis=0)
    cv.append(pv); cn.append(n); ct.append(np.arange(len(pv)).reshape(-1, 3) + count); cs.append(np.full(len(tris), slot)); count += len(pv)
for q in ring:  # both faces, so it reads from either side
    for tri in ((0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)):
        pv = q[list(tri)]; f = np.cross(pv[2] - pv[0], pv[1] - pv[0])
        cv.append(pv); cn.append(np.repeat([f / np.linalg.norm(f)], 3, axis=0)); ct.append(np.arange(3).reshape(1, 3) + count); cs.append([1]); count += 3
cv, cn, ct, cs = np.vstack(cv), np.vstack(cn), np.vstack(ct), np.concatenate(cs)

# The shell: the body without its doors, plus the cabin.
used = np.unique(bt[keep]); remap = -np.ones(len(bv), int); remap[used] = np.arange(len(used))
sv = np.vstack([bv[used], cv]); st = np.vstack([remap[bt[keep]], ct + len(used)]); ss = np.concatenate([bslot[keep], cs])
NRM["VintageShell"], UVS["VintageShell"] = np.vstack([bn[used], cn]), np.vstack([buv[used], np.full((len(cv), 2), 0.5)])
part_json(sv, st, ss, "VintageShell")
car = json.load(open(W + "vintage_car.json"))
car["door_hinges"] = hinges
json.dump(car, open(W + "vintage_car.json", "w"), indent=1)
print("door hinges", hinges)
