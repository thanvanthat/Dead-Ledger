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
