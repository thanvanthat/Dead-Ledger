"""The plan of Saltreach: coast, streets, blocks, buildings, props, and the drawn map. One source for all of it.

  py layout.py <work folder>

Writes <work>/layout.json (read by dress_district.py), Source/DeadLedger/Private/CityLayout.inl (streets for the
map's route line) and SourceArt/Map/T_CityMap.png (the map and minimap picture). Units are cm, +y is north.
The hand-made Pier District (|x| < 6500, y < 5000) is left alone; everything else is planned here.
"""
import json, os, struct, sys, zlib
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
PROJ = os.path.abspath(os.path.join(HERE, "../.."))
R = np.random.default_rng(1947)

MAP_MIN, MAP_SIZE = (-48000.0, -25000.0), 96000.0   # keep in sync with DLUI::MapMin and MapSize in DLHUD.h

# ---------------------------------------------------------------- coast

SHORE = [(-30000, -4000), (30000, -4000), (36000, -2600), (40500, 2500), (41500, 10000), (39800, 20000), (42800, 31000), (40500, 42000), (34500, 50500), (33500, 57000), (25000, 63000),
         (13000, 62800), (4000, 66800), (-9000, 66000), (-19000, 60500), (-28000, 59500), (-35500, 51500), (-37000, 41000), (-41500, 32000), (-42500, 20000), (-39500, 11000), (-41500, 4000), (-36500, -2600)]
ISLE_C, ISLE_R = (24000, -17500), 2700


def smooth(points, straight_first=True, n=8):
    """Catmull-Rom through the points; the first side (the quay) stays straight."""
    P, out = [np.array(p, float) for p in points], []
    k = len(P)
    for i in range(k):
        a, b, c, d = P[i - 1], P[i], P[(i + 1) % k], P[(i + 2) % k]
        if straight_first and i == 0:
            out += [b + (c - b) * t for t in np.linspace(0, 1, 30, endpoint=False)]
            continue
        for t in np.linspace(0, 1, n, endpoint=False):
            out.append(0.5 * ((2 * b) + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (-a + 3 * b - 3 * c + d) * t ** 3))
    return np.array(out)


LAND = smooth(SHORE)
LAND[:, 1] = np.maximum(LAND[:, 1], -4000)
_a = np.linspace(0, 2 * np.pi, 28, endpoint=False)
ISLE = np.column_stack([ISLE_C[0] + np.cos(_a) * ISLE_R * (1 + .10 * np.sin(3 * _a)), ISLE_C[1] + np.sin(_a) * ISLE_R * (1 + .08 * np.cos(2 * _a))])
CAUSEWAY = (23600, -15200, 24400, -3900)
PIER = (-600, -8000, 600, -4000)


def sdf(poly, x, y):
    """Signed distance to a polygon (negative inside), for arrays x, y."""
    x, y = np.asarray(x, float), np.asarray(y, float)
    best, inside = np.full(x.shape, 1e18), np.zeros(x.shape, bool)
    for a, b in zip(poly, np.roll(poly, -1, axis=0)):
        e = b - a
        t = np.clip(((x - a[0]) * e[0] + (y - a[1]) * e[1]) / (e @ e), 0, 1)
        best = np.minimum(best, (x - a[0] - t * e[0]) ** 2 + (y - a[1] - t * e[1]) ** 2)
        if a[1] != b[1]:
            inside ^= ((a[1] > y) != (b[1] > y)) & (x < (b[0] - a[0]) * (y - a[1]) / (b[1] - a[1]) + a[0])
    return np.sqrt(best) * np.where(inside, -1, 1)


def triangulate(poly):
    """Ear clipping; a few hundred points."""
    idx = list(range(len(poly)))
    area = sum(poly[i][0] * poly[i - 1][1] - poly[i - 1][0] * poly[i][1] for i in idx)
    if area > 0:
        idx.reverse()   # now counter-clockwise seen with y up
    tris = []
    cross = lambda o, a, b: (a[0] - o[0]) * (b[1] - o[1]) - (a[1] - o[1]) * (b[0] - o[0])
    while len(idx) > 3:
        for k in range(len(idx)):
            i, j, l = idx[k - 1], idx[k], idx[(k + 1) % len(idx)]
            a, b, c = poly[i], poly[j], poly[l]
            if cross(a, b, c) <= 1e-6:
                continue
            P = poly[[m for m in idx if m not in (i, j, l)]]
            s = [(q[0] - p[0]) * (P[:, 1] - p[1]) - (q[1] - p[1]) * (P[:, 0] - p[0]) for p, q in ((a, b), (b, c), (c, a))]
            if ((s[0] >= -1e-6) & (s[1] >= -1e-6) & (s[2] >= -1e-6)).any():
                continue
            tris.append((i, j, l)); idx.pop(k)
            break
        else:
            idx.pop(0)   # straight run of points: nothing to clip
    tris.append(tuple(idx))
    return tris


land_at = lambda x, y: float(sdf(LAND, np.array(x), np.array(y)))

# ---------------------------------------------------------------- streets

AVENUES = [-37000, -31000, -25000, -19000, -13000, -7000, 7000, 13000, 19000, 25000, 31000, 37000]
STREETS = [-3200, 0] + [5500 + 6000 * k for k in range(10)]
MAJOR_X, MAJOR_Y = {-19000, -7000, 7000, 19000, 0}, {0, 17500, 35500, 53500}
PARK = (-13000, 41500, 13000, 53500)   # no streets inside

nodes, edges = {}, []


def node(x, y):
    return nodes.setdefault((x, y), len(nodes))


def road(a, b, major=False):
    edges.append((node(*a), node(*b), major))


def on_land(x, y):
    return land_at(x, y) < -2300 or y in (-3200, 0) and abs(x) < 30000


def link(points, fixed, vertical, major):
    for a, b in zip(points[:-1], points[1:]):
        pa, pb = ((fixed, a), (fixed, b)) if vertical else ((a, fixed), (b, fixed))
        mid = ((pa[0] + pb[0]) / 2, (pa[1] + pb[1]) / 2)
        if PARK[0] < mid[0] < PARK[2] and PARK[1] < mid[1] < PARK[3]:
            continue
        if on_land(*pa) and on_land(*pb) and on_land(*mid):
            road(pa, pb, major)


OLD = [-4000, 0, 4000]   # the Pier District's own cross streets
for y in STREETS:
    cols = sorted(AVENUES + (OLD if y in (-3200, 0, 5500) else [0] if y >= 5500 else []))
    link(cols, y, False, y in MAJOR_Y)
for x in AVENUES:
    link(STREETS, x, True, x in MAJOR_X)
link(STREETS[2:], 0, True, True)
for x in OLD:
    if x != 0:
        road((x, 0), (x, 5500)); road((x, -3200), (x, 0))
road((0, 0), (0, 5500), True); road((0, -3200), (0, 0), True)
road((0, -3200), (0, -7800))                       # Pier 9
road((25000, -3200), (24000, -4000), True); road((24000, -4000), (24000, -15000), True); road((24000, -15000), (24000, -17000), True)   # the causeway

# Shore Drive: a road that follows the coast, 17 m in, from one end of Harbour Road to the other.
_e = np.roll(LAND, -1, axis=0) - np.roll(LAND, 1, axis=0)
_in = np.column_stack([-_e[:, 1], _e[:, 0]]) / np.hypot(*_e.T)[:, None]
if land_at(*(LAND[60] + _in[60] * 500)) > 0:
    _in = -_in
RING = [tuple(q.round()) for q in (LAND + _in * 1700)[32::3] if q[1] > -2400]
RING = [(31000, -3200)] + RING + [(-31000, -3200)]
grid_nodes = dict(nodes)
for a, b in zip(RING[:-1], RING[1:]):
    road(a, b, False)
for x in (-31000, 31000):
    road((np.sign(x) * 25000, -3200), (x, -3200))
used = {}
for a, b, _ in edges:
    used[a] = used.get(a, 0) + 1; used[b] = used.get(b, 0) + 1
for (x, y), i in grid_nodes.items():                 # street ends that stop short of it
    if used.get(i, 0) and abs(x) > 6600 and not (abs(x) <= 25000 and y < -3000):
        near = min(RING, key=lambda r: (r[0] - x) ** 2 + (r[1] - y) ** 2)
        gap = np.hypot(near[0] - x, near[1] - y)
        if 300 < gap < 5200 and sum((near[0] - x) * (nx - x) + (near[1] - y) * (ny - y) > 0.8 * gap * np.hypot(nx - x, ny - y) for (nx, ny), j in grid_nodes.items() if any({i, j} == {a, b} for a, b, _ in edges)) == 0:
            road((x, y), near, False)

# ---------------------------------------------------------------- districts and blocks

PLACES = [  # name, x, y (courtyard or door), kind for the map icon; the story uses these names
    ("Pier 9 Warehouse", 2000, -1600, "case"), ("Velvet Room", 2000, 400, "bar"), ("Precinct 9", -2000, -400, "police"), ("Harbor Diner", -5250, -400, "food"),
    ("Crane House", 10000, 8500, "home"), ("Finch & Co. Pawn", -10000, 8500, "shop"), ("Saltreach Courthouse", 3500, 24400, "law"), ("The Courier", -3500, 24400, "press"),
    ("Saltreach Infirmary", 10000, 26500, "medic"), ("St. Brannoc's", 28000, 37000, "church"), ("Vance Ironworks", -28000, 32500, "works"),
    ("Lighthouse Point", 24000, -17000, "light"), ("Marlowe Park", 0, 47500, "park"), ("Lantern Row", 16000, 14500, "home"), ("Northgate Station", -16000, 56500, "rail"),
]
CABS = [("Pier District", -1500, 300), ("Old Town", 10000, 5250), ("Gaslight Row", -10000, 5250), ("Midtown", 1500, 17250), ("Downtown", 3500, 23250), ("Infirmary", 10000, 23250),
        ("Cathedral Hill", 28000, 35250), ("Ironworks", -28000, 29250), ("Marlowe Park", 3000, 41250), ("Northgate", -16000, 53250), ("Lighthouse Causeway", 24000, -3600)]


def district(x, y):
    if PARK[0] < x < PARK[2] and PARK[1] < y < PARK[3]: return "Marlowe Park"
    if abs(x) < 6700 and y < 5200: return "Pier District"
    if y < -300: return "Harbourside"
    if abs(x) <= 19000 and 17500 < y < 36000: return "Downtown"
    if x < -19000 and 17500 < y < 48000: return "Ironworks"
    if x > 13000 and y > 30000: return "Cathedral Hill"
    if x > 6700 and y < 30000: return "Old Town"
    if x < -6700 and y < 20000: return "Gaslight Row"
    if y < 17500: return "Midtown"
    return "Northgate"


LABELS = [("PIER DISTRICT", 0, 1500), ("HARBOURSIDE", -18000, -1500), ("OLD TOWN", 22000, 11000), ("GASLIGHT ROW", -22000, 10000), ("MIDTOWN", 0, 13000), ("DOWNTOWN", 0, 30500),
          ("IRONWORKS", -30000, 34000), ("CATHEDRAL HILL", 27000, 44000), ("MARLOWE PARK", 0, 47500), ("NORTHGATE", -17000, 58000), ("SALTREACH HARBOUR", -2000, -15500), ("LIGHTHOUSE POINT", 24000, -20900)]

# Archetype buildings made in build_city.py: front width, depth, height, which wall materials suit it.
KIND = {"Tenement": (1200, 1500, 1700), "Walkup": (1500, 1500, 2100), "GrandHotel": (1800, 1500, 2700), "OfficeBlock": (2000, 2000, 4400), "Tower": (2000, 2000, 7200),
        "ShopRow": (2200, 1200, 760), "Shed": (2500, 1800, 950), "House": (900, 1000, 780)}
MIX = {"Old Town": (["Tenement", "Walkup", "ShopRow", "Tenement"], ["BodyRed", "BodyBrown", "BodySoot"]), "Gaslight Row": (["GrandHotel", "ShopRow", "Walkup", "GrandHotel"], ["BodyBrown", "BodyStone", "BodyRed"]),
       "Midtown": (["Walkup", "GrandHotel", "Walkup", "OfficeBlock"], ["BodyStone", "BodyBrown", "BodySoot"]), "Downtown": (["OfficeBlock", "Tower", "OfficeBlock"], ["BodyStone", "BodyGrey", "BodySoot"]),
       "Ironworks": (["Shed"], ["BodySoot", "BodyRed"]), "Harbourside": (["Shed", "ShopRow", "Shed"], ["BodySoot", "BodyRed"]), "Cathedral Hill": (["House", "House", "Tenement"], ["BodyStone", "BodyBrown"]),
       "Northgate": (["Walkup", "House", "ShopRow", "Tenement"], ["BodyRed", "BodyBrown", "BodyStone"])}

inst = {}      # mesh -> list of [x, y, z, yaw, sx, sy, sz]
foot = []      # building footprints for the map: x0, y0, x1, y1, height
blocks = []    # x0, y0, x1, y1, district
lamps = []


def put(mesh, x, y, z=0.0, yaw=0.0, sx=1.0, sy=1.0, sz=1.0):
    inst.setdefault(mesh, []).append([round(float(v), 3) for v in (x, y, z, yaw, sx, sy, sz)])


def building(kind, cx, cy, yaw, sx, sz, wall):
    w, d, h = KIND[kind]
    w, h = w * sx, h * sz
    put(kind, cx, cy, 12, yaw, sx, 1, sz)
    put(wall if kind != "Shed" else "BodySoot" if wall == "BodySoot" else "BodyRed", cx, cy, 12 + h / 2, yaw, w / 100, d / 100, h / 100)
    put("RoofCap", cx, cy, 12 + h, yaw, (w - 20) / 100, (d - 20) / 100, 0.06)
    a, b = (w, d) if yaw % 180 == 0 else (d, w)
    foot.append((cx - a / 2, cy - b / 2, cx + a / 2, cy + b / 2, h))


def row(x0, x1, y, depth_dir, kinds, walls, yaw, gap=0.0):
    """A terrace from x0 to x1 whose front is on y. depth_dir +1: buildings stand north of y."""
    spans = [(x0, (x0 + x1) / 2 - gap / 2), ((x0 + x1) / 2 + gap / 2, x1)] if gap else [(x0, x1)]
    for a, b in spans:
        left, picks = b - a, []
        while True:
            k = kinds[R.integers(len(kinds))]
            if left < KIND[k][0] * 0.62:
                small = min(kinds, key=lambda q: KIND[q][0])
                if left > KIND[small][0] * 0.62 and left > 560:
                    picks.append(small); left -= KIND[small][0]
                break
            picks.append(k); left -= KIND[k][0]
        if not picks:
            continue
        s = (b - a) / sum(KIND[k][0] for k in picks)
        u = a
        for k in picks:
            w = KIND[k][0] * s
            building(k, u + w / 2, y + depth_dir * KIND[k][1] / 2, yaw, s, 1.0 if k in ("Shed", "House", "ShopRow") else float(R.choice([0.82, 0.9, 1.0, 1.0, 1.12])), walls[R.integers(len(walls))])
            u += w


def clear_of_places(x, y, r=700):
    return min((x - p[1]) ** 2 + (y - p[2]) ** 2 for p in PLACES) > r * r


def fill_block(x0, y0, x1, y1):
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    name = district(cx, cy)
    blocks.append((x0, y0, x1, y1, name))
    put("Slab", cx, cy, 6, 0, (x1 - x0 + 360) / 100, (y1 - y0 + 360) / 100, 0.12)
    kinds, walls = MIX[name]
    special = next((p for p in PLACES if x0 < p[1] < x1 and y0 - 500 < p[2] < y1 and p[0] in ("Saltreach Courthouse", "St. Brannoc's", "Vance Ironworks", "Northgate Station")), None)
    if special and special[0] == "Saltreach Courthouse":
        put("Courthouse", cx, y0 + 3000, 12); foot.append((cx - 2200, y0 + 1600, cx + 2200, y0 + 4400, 2200)); put("Solid", cx, y0 + 3000, 900, 0, 43, 27, 18)
        for s in (-1, 1):
            for k in range(3):
                put("Tree", cx + s * 2600, y0 + 400 + k * 900, 12, R.uniform(0, 360)); put("Bench", cx + s * 1500, y0 + 300 + k * 10, 12, 180) if k == 0 else None
        return
    if special and special[0] == "St. Brannoc's":
        put("Church", cx, y0 + 3200, 12); foot.append((cx - 700, y0 + 1500, cx + 700, y0 + 4700, 1500)); put("Solid", cx, y0 + 3200, 600, 0, 13.6, 31, 12)
        for k in range(120):
            x, y = R.uniform(x0 + 200, x1 - 200), R.uniform(y0 + 300, y1 - 200)
            if abs(x - cx) > 1100 and abs(x - cx) < 2400:
                put("Headstone", x, y, 12, R.uniform(-12, 12), 1, 1, R.uniform(.8, 1.2))
        for k in range(22):
            put("Tree", cx + R.choice([-1, 1]) * R.uniform(1200, 2400), R.uniform(y0 + 200, y1 - 200), 12, R.uniform(0, 360), 1, 1, R.uniform(.8, 1.2))
        return
    if special and special[0] == "Vance Ironworks":
        for x, y, yaw in ((x0 + 1300, y0 + 950, 0), (x1 - 1300, y0 + 950, 0), (x0 + 1300, y1 - 950, 180), (x1 - 1300, y1 - 950, 180)):
            building("Shed", x, y, yaw, 1, 1.2, "BodySoot")
        for k, (x, y) in enumerate(((cx - 1500, cy), (cx - 1500, cy + 700), (cx + 1700, cy + 200))):
            put("Chimney", x, y, 12, 0, 1, 1, 1 + .12 * k)
        for k in range(10):
            put("Container" + "RGB"[k % 3], cx + R.uniform(-900, 1300), y0 + 2250 + (k % 5) * 180, 142, R.choice([0, 90]), 6, 2.4, 2.6) if k % 5 in (0, 4) else None
        return
    if name in ("Ironworks", "Harbourside") and y1 - y0 < 3000:
        row(x0, x1, y0 + 100, 1, kinds, walls, 0, 500)
        return
    arch = 600.0
    row(x0, x1, y0, 1, kinds, walls, 0, arch)
    row(x0, x1, y1, -1, kinds, walls, 180, arch)
    depth = max(KIND[k][1] for k in kinds)
    if y1 - y0 - 2 * depth > 1700:     # close some sides, leaving alleys into the courtyard
        for side, x in ((90, x1), (-90, x0)):
            if R.random() < 0.65:
                k = min(kinds, key=lambda q: KIND[q][0])
                w = KIND[k][0]
                if y1 - y0 - 2 * depth - w > 350:
                    building(k, x - np.sign(side) * KIND[k][1] / 2, cy, side, 1, 1, walls[R.integers(len(walls))])
    lamps.append((cx, cy + 500))
    for _ in range(5):
        x, y = cx + R.uniform(-1300, 1300), cy + R.uniform(-500, 500)
        if clear_of_places(x, y, 650) and abs(x - cx) > 350:
            put(str(R.choice(["Barrels", "Bin", "Barrels", "Tree"])), x, y, 12, R.uniform(0, 360))


cols = [(a + 500, b - 500) for a, b in zip(AVENUES[:-1], AVENUES[1:]) if not (a == -7000)] + [(-6500, -500), (500, 6500)]
for (x0, x1) in cols:
    for a, b in zip(STREETS[:-1], STREETS[1:]):
        y0, y1 = a + 500, b - 500
        if abs(x0 + x1) / 2 < 6800 and y1 < 5600:
            continue                                   # the hand-made district
        if x0 > PARK[0] - 100 and x1 < PARK[2] + 100 and y0 > PARK[1] - 100 and y1 < PARK[3] + 100:
            continue
        pts = [(x, y) for x in np.linspace(x0, x1, 5) for y in np.linspace(y0, y1, 5)]
        if max(land_at(*p) for p in pts) < -2500 or y0 == -2700 and abs(x0) < 30000 and abs(x1) < 30000:
            fill_block(x0, y0, x1, y1)

# The strip north of the hand-made district up to Midtown Street is its own pavement.
put("Slab", 0, 4790, 5.5, 0, 130 + 3.6, 5.8, 0.11)

# Park: grass, lake, paths, trees.
px, py = (PARK[0] + PARK[2]) / 2, (PARK[1] + PARK[3]) / 2
put("Grass", px, py, 6, 0, (PARK[2] - PARK[0] - 640) / 100, (PARK[3] - PARK[1] - 640) / 100, 0.12)
put("Path", px, py - 3000, 13, 0, 250, 3.2, 0.02); put("Path", px, py + 3000, 13, 0, 250, 3.2, 0.02)
for x in (-9000, 0, 9000):
    put("Path", px + x, py, 13, 0, 3.2, 112, 0.02)
LAKE = (px - 4500, py, 3300, 2000)
put("Lake", LAKE[0], LAKE[1], 14, 0, LAKE[2] / 50, LAKE[3] / 50, 1)
trees = 0
while trees < 260:
    x, y = R.uniform(PARK[0] + 500, PARK[2] - 500), R.uniform(PARK[1] + 500, PARK[3] - 500)
    if ((x - LAKE[0]) / (LAKE[2] + 300)) ** 2 + ((y - LAKE[1]) / (LAKE[3] + 300)) ** 2 < 1 or abs(abs(y - py) - 3000) < 320 or min(abs(x - px - k) for k in (-9000, 0, 9000)) < 320:
        continue
    s = R.uniform(.8, 1.35)
    put("Tree", x, y, 12, R.uniform(0, 360), s, s, s); trees += 1
for x in np.arange(-11000, 11001, 2200):
    for s in (-1, 1):
        lamps.append((px + x, py + s * 3000 + 230)); put("Bench", px + x + 400, py + s * 3000 - 230, 12, 0)

# Street furniture, paint and lamps along every planned street. The ground is grass 6 cm lower; streets lie on it.
P = {i: xy for xy, i in nodes.items()}
put("Asphalt", 0, -3400, -10, 0, 720, 12, 0.2)
put("Asphalt", 0, 5250, -10, 0, 150, 5.2, 0.2)
for x in (-7000, 7000):
    put("Asphalt", x, 500, -10, 0, 10, 90, 0.2)
in_old = lambda x, y: abs(x) < 6600 and y < 5100
def sea(x, y): return land_at(x, y) > -500
for a, b, major in edges:
    (ax, ay), (bx, by) = P[a], P[b]
    L = np.hypot(bx - ax, by - ay); d = np.array([(bx - ax) / L, (by - ay) / L]); n = np.array([-d[1], d[0]]); yaw = np.degrees(np.arctan2(d[1], d[0]))
    if in_old((ax + bx) / 2, (ay + by) / 2) or ay < -3900 or by < -3900:
        continue
    for s in np.arange(800, L - 750, 420):
        put("Dash", *(np.array([ax, ay]) + d * s), 0.4, yaw, 1.8, 0.12, 0.01)
    for end in (560, L - 560) if abs(d[0]) in (0, 1) else ():
        for k in range(8):
            put("Dash", *(np.array([ax, ay]) + d * end + n * (-290 + k * 80)), 0.4, yaw, 1.2, 0.4, 0.01)
    put("Asphalt", (ax + bx) / 2, (ay + by) / 2, -10, yaw, (L + (760 if abs(d[0]) in (0, 1) else 400)) / 100, 7.6, 0.2)
    side = 1
    for s in np.arange(750, L - 600, 2300 if major else 2900):
        x, y = np.array([ax, ay]) + d * s + n * side * 390
        if not in_old(x, y) and not sea(x, y):
            lamps.append((x, y))
        side = -side
    for s in np.arange(1250, L - 1150, 950):
        sd = R.choice([-1, 1]); x, y = np.array([ax, ay]) + d * s + n * sd * 215
        if R.random() < 0.34 and not in_old(x, y) and not sea(x, y) and clear_of_places(x, y, 500) and min((x - c[1]) ** 2 + (y - c[2]) ** 2 for c in CABS) > 600 ** 2:
            put("CarA" if R.random() < .6 else "CarB", x, y, 0, yaw + (180 if R.random() < .5 else 0))
        if R.random() < 0.3:
            kind = str(R.choice(["Hydrant", "Bin", "LetterBox", "Bench", "PhoneBooth", "Bin", "Hydrant"])); x, y = np.array([ax, ay]) + d * (s + 450) + n * sd * 405
            if not in_old(x, y) and not sea(x, y) and clear_of_places(x, y, 400):
                put(kind, x, y, 12, yaw + (0 if sd > 0 else 180))

seg = np.array([[*P[a], *P[b]] for a, b, _ in edges], float)
def road_gap(x, y):
    e = seg[:, 2:] - seg[:, :2]; t = np.clip(((x - seg[:, 0]) * e[:, 0] + (y - seg[:, 1]) * e[:, 1]) / (e ** 2).sum(1), 0, 1)
    return np.hypot(x - seg[:, 0] - t * e[:, 0], y - seg[:, 1] - t * e[:, 1]).min()
woods = 0
while woods < 900:
    x, y = R.uniform(-43000, 43000), R.uniform(-3000, 66500)
    if land_at(x, y) > -350 or any(x0 - 500 < x < x1 + 500 and y0 - 500 < y < y1 + 500 for x0, y0, x1, y1, _ in blocks) or in_old(x, y) or road_gap(x, y) < 560 or PARK[0] < x < PARK[2] and PARK[1] < y < PARK[3]:
        continue
    s_ = R.uniform(.8, 1.5); put("Tree", x, y, -6, R.uniform(0, 360), s_, s_, s_); woods += 1

# The causeway and Lighthouse Point.
cx, cy = (CAUSEWAY[0] + CAUSEWAY[2]) / 2, (CAUSEWAY[1] + CAUSEWAY[3]) / 2
put("Deck", cx, cy, -30, 0, 8, (CAUSEWAY[3] - CAUSEWAY[1]) / 100, 0.6)
for s in (-1, 1):
    put("Rail", cx + s * 390, cy, 50, 0, 0.3, (CAUSEWAY[3] - CAUSEWAY[1]) / 100, 1.0); put("Blocker", cx + s * 400, cy, 200, 0, 0.3, (CAUSEWAY[3] - CAUSEWAY[1]) / 100, 4)
    for y in np.arange(CAUSEWAY[1] + 900, CAUSEWAY[3], 2200):
        lamps.append((cx + s * 350, y + (500 if s > 0 else 0)))
put("Lighthouse", ISLE_C[0], ISLE_C[1] - 900, 0); put("SolidRound", ISLE_C[0], ISLE_C[1] - 900, 1000, 0, 7.2, 7.2, 20)
put("House", ISLE_C[0] + 1300, ISLE_C[1] - 300, 0, 90); put("BodyStone", ISLE_C[0] + 1300, ISLE_C[1] - 300, 390, 90, 9, 10, 7.8)
for x, y in ((-1500, 600), (-1100, -1100), (1500, 1100), (420, 300)):
    lamps.append((ISLE_C[0] + x, ISLE_C[1] + y))

for x, y in lamps:
    put("Lamp", x, y, 12 if y > -3000 else 0)

# The sea edge: a low wall you can see and a tall one you can't.
def fence(poly, skip):
    for a, b in zip(poly, np.roll(poly, -1, axis=0)):
        m, L = (a + b) / 2, np.hypot(*(b - a))
        if skip(m) or L < 1:
            continue
        yaw = np.degrees(np.arctan2(*(b - a)[::-1]))
        put("Rail", *m, 50, yaw, (L + 30) / 100, 0.3, 1.0); put("Blocker", *m, 250, yaw, (L + 60) / 100, 0.5, 5)


LAND_FENCE = []
for a, b in zip(LAND, np.roll(LAND, -1, axis=0)):      # short pieces, so gaps can be exact
    k = max(1, int(np.hypot(*(b - a)) // 400))
    LAND_FENCE += [a + (b - a) * t for t in np.linspace(0, 1, k, endpoint=False)]
fence(np.array(LAND_FENCE), lambda m: m[1] < -3990 and (abs(m[0]) < 6700 or CAUSEWAY[0] - 150 < m[0] < CAUSEWAY[2] + 150))
fence(ISLE, lambda m: m[1] > -15400 and abs(m[0] - 24000) < 700)


def ground(poly):
    tris = triangulate(poly)
    v = [[float(x), float(y), -6.0] for x, y in poly]
    n = [[0, 0, 1]] * len(v); t = [[a, c, b] for a, b, c in tris]  # faces up
    for i in range(len(poly)):                          # the wall down to the water
        j = (i + 1) % len(poly); e = poly[j] - poly[i]
        nx, ny = e[1], -e[0]; L = np.hypot(nx, ny) or 1
        k = len(v)
        v += [[*map(float, poly[i]), -6.0], [*map(float, poly[j]), -6.0], [*map(float, poly[j]), -420.0], [*map(float, poly[i]), -420.0]]
        n += [[nx / L, ny / L, 0]] * 4; t += [[k, k + 1, k + 2], [k, k + 2, k + 3], [k, k + 2, k + 1], [k, k + 3, k + 2]]
    return v, n, t


work = sys.argv[1].replace("\\", "/").rstrip("/")
json.dump({"ground": [ground(LAND), ground(ISLE)], "inst": inst, "places": PLACES}, open(work + "/layout.json", "w"))
print({k: len(v) for k, v in inst.items()}, "blocks", len(blocks), "nodes", len(nodes), "edges", len(edges), "land m2", round(abs(sum(p[0] * q[1] - q[0] * p[1] for p, q in zip(LAND, np.roll(LAND, -1, axis=0))) / 2) / 1e4))

f = lambda v: f"{v:.0f}.f"
with open(os.path.join(PROJ, "Source/DeadLedger/Private/CityLayout.inl"), "w", newline="\n") as out:
    out.write("// Written by Tools/City/layout.py. Don't edit by hand.\n")
    out.write("static const FVector2f GRoadNodes[] = { " + ", ".join(f"{{{f(x)}, {f(y)}}}" for (x, y) in nodes) + " };\n")
    out.write("static const int32 GRoadEdges[][2] = { " + ", ".join(f"{{{a}, {b}}}" for a, b, _ in edges) + " };\n")
    for var, rows in (("GPlaces", PLACES), ("GCabs", [(*c, "cab") for c in CABS]), ("GDistricts", [(*l, "") for l in LABELS])):
        out.write(f"static const FDLPlace {var}[] = {{ " + ", ".join(f'{{ TEXT("{n}"), FVector2D({f(x)}, {f(y)}), TEXT("{k}") }}' for n, x, y, k in rows) + " };\n")

# ---------------------------------------------------------------- the drawn map

N = 4096
CM = MAP_SIZE / N
gx = MAP_MIN[0] + MAP_SIZE - (np.arange(N) + 0.5) * CM     # seen from above with north up, +x is on the left
gy = MAP_MIN[1] + MAP_SIZE - (np.arange(N) + 0.5) * CM


def up(a, k):
    """Bilinear enlarge by k."""
    n = a.shape[0]
    t = (np.arange(n * k) + 0.5) / k - 0.5
    i = np.clip(np.floor(t).astype(int), 0, n - 2); w = np.clip(t - i, 0, 1)
    a = a[:, i] * (1 - w) + a[:, i + 1] * w
    return a[i] * (1 - w)[:, None] + a[i + 1] * w[:, None]


def coarse(poly, k=8):
    X, Y = np.meshgrid(gx.reshape(-1, k).mean(1), gy.reshape(-1, k).mean(1))
    return up(sdf(poly, X, Y), k)


rgb = lambda h: np.array([int(h[i:i + 2], 16) for i in (0, 2, 4)], float)
shore = np.minimum(coarse(LAND), coarse(ISLE))
deep = np.clip(shore / 12000, 0, 1)[..., None] ** 0.6
img = rgb("1f6f86") * (1 - deep) + rgb("0c2f45") * deep
for d in (900, 2200, 4200):                                # depth lines, as on a sea chart
    img += (np.clip(1 - np.abs(shore - d) / 70, 0, 1) * 14)[..., None]


def paint(mask, color, a=1.0):
    global img
    m = np.clip(mask, 0, 1)[..., None] * a
    img = img * (1 - m) + (rgb(color) if isinstance(color, str) else color) * m


def rect(x0, y0, x1, y1, color, r=0.0, a=1.0, soft=1.0, dx=0.0, dy=0.0):
    """Rounded rectangle in world cm."""
    pad = 3 * CM * soft + r
    i0, i1 = np.searchsorted(-gx, (-(x1 + dx) - pad, -(x0 + dx) + pad)); j0, j1 = np.searchsorted(-gy, (-(y1 + dy) - pad, -(y0 + dy) + pad))
    if i1 <= i0 or j1 <= j0:
        return
    X, Y = gx[i0:i1][None, :] - dx, gy[j0:j1][:, None] - dy
    qx, qy = np.abs(X - (x0 + x1) / 2) - (x1 - x0) / 2 + r, np.abs(Y - (y0 + y1) / 2) - (y1 - y0) / 2 + r
    d = np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r
    m = (np.clip(0.5 - d / (CM * soft), 0, 1) * a)[..., None]
    img[j0:j1, i0:i1] = img[j0:j1, i0:i1] * (1 - m) + rgb(color) * m


def line(a, b, width, color):
    a, b = np.array(a, float), np.array(b, float)
    pad = width
    i0, i1 = np.searchsorted(-gx, (-max(a[0], b[0]) - pad, -min(a[0], b[0]) + pad)); j0, j1 = np.searchsorted(-gy, (-max(a[1], b[1]) - pad, -min(a[1], b[1]) + pad))
    X, Y = np.meshgrid(gx[i0:i1], gy[j0:j1]); e = b - a
    t = np.clip(((X - a[0]) * e[0] + (Y - a[1]) * e[1]) / (e @ e), 0, 1)
    d = np.hypot(X - a[0] - t * e[0], Y - a[1] - t * e[1]) - width / 2
    m = np.clip(0.5 - d / CM, 0, 1)[..., None]
    img[j0:j1, i0:i1] = img[j0:j1, i0:i1] * (1 - m) + rgb(color) * m


paint(0.5 - (shore - 260) / CM, "e7d3a1")                  # sand, then land
paint(0.5 - (shore + 120) / CM, "57735a")
rect(-29500, -4000, 29500, -2600, "4b5058"); rect(-7000, -4000, 7000, 6000, "4b5058")
paint(np.clip(1 - np.abs(shore + 60) / 160, 0, 1), "f4e6c0", 0.6)
for x0, y0, x1, y1 in (PIER, CAUSEWAY):
    rect(x0, y0, x1, y1, "a98a5f", 40)
rect(*PARK, "4f7f52", 500)
X, Y = np.meshgrid(gx, gy, sparse=True)
paint(0.5 - (np.hypot((X - LAKE[0]) / LAKE[2], (Y - LAKE[1]) / LAKE[3]) - 1) * LAKE[3] / CM, "2c7f96")
TINT = {"Old Town": "6a5a55", "Gaslight Row": "6a5568", "Midtown": "5c6069", "Downtown": "56616f", "Ironworks": "5b5950", "Harbourside": "5a5f60", "Cathedral Hill": "58685c", "Northgate": "62605a"}
for x0, y0, x1, y1, name in blocks + [(-6000, 500, -4500, 4500, "Midtown"), (-3500, 500, -500, 4500, "Midtown"), (500, 500, 3500, 4500, "Gaslight Row"), (4500, 500, 6000, 4500, "Midtown"),
                                       (-6000, -2700, -4500, -500, "Old Town"), (-3500, -2700, -500, -500, "Downtown"), (500, -2700, 3500, -500, "Ironworks"), (4500, -2700, 6000, -500, "Ironworks")]:
    rect(x0 - 180, y0 - 180, x1 + 180, y1 + 180, TINT[name], 160)
for a, b, major in sorted(edges, key=lambda e: e[2]):
    line(P[a], P[b], 820 if major else 560, "2f333a")
for a, b, major in sorted(edges, key=lambda e: e[2]):
    line(P[a], P[b], 600 if major else 360, "ffd98a" if major else "d3d6da")
for x in (-9000, 0, 9000):
    line((px + x, PARK[1] + 300), (px + x, PARK[3] - 300), 160, "c9c09a")
for s in (-3000, 3000):
    line((PARK[0] + 300, py + s), (PARK[2] - 300, py + s), 160, "c9c09a")
OLD_B = [(-6000, 500, -4500, 4500, 2400), (-3500, 500, -2200, 4500, 1800), (-1800, 500, -500, 4500, 2600), (500, 500, 3500, 2800, 900), (500, 3300, 3500, 4500, 2000), (4500, 500, 6000, 4500, 3000),
         (-6000, -2700, -4500, -500, 700), (-3500, -2700, -500, -500, 1500), (500, -2700, 3500, -500, 700)]
for x0, y0, x1, y1, h in foot + OLD_B:
    k = min(h * 0.07, 260)
    rect(x0, y0, x1, y1, "16181c", 20, 0.45, 3, -k, -k)     # shadow: light comes from the upper left
for x0, y0, x1, y1, h in foot + OLD_B:
    t = min(h / 5000, 1)
    base = rgb("8d8a86") * (1 - t) + rgb("c9ccd4") * t
    rect(x0, y0, x1, y1, "".join(f"{int(c):02x}" for c in base * 0.78), 15); rect(x0 + 40, y0 + 40, x1 - 40, y1 - 40, "".join(f"{int(c):02x}" for c in base), 10)
for x, y, *_rest in inst["Tree"]:
    rect(x - 190, y - 190, x + 190, y + 190, "3d6446", 190, 0.9)
rect(ISLE_C[0] - 350, ISLE_C[1] - 1250, ISLE_C[0] + 350, ISLE_C[1] - 550, "f3ece0", 350); rect(ISLE_C[0] - 180, ISLE_C[1] - 1080, ISLE_C[0] + 180, ISLE_C[1] - 720, "c43c3c", 180)

px8 = np.clip(img, 0, 255).astype(np.uint8)
raw = b"".join(b"\0" + r.tobytes() for r in px8)
chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
open(os.path.join(PROJ, "SourceArt/Map/T_CityMap.png"), "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", N, N, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b""))
print("map drawn")
