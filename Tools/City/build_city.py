"""Step 1 of the city dressing: windows, doors, cornices, fire escapes, pavements, cars and street furniture.

  py build_city.py <work folder>      (then dress_district.py in Unreal)

Sits on top of the blockout in Tools/build_pier_district.py and keeps clear of the case: nothing solid is
placed on a clue, suspect, cop, receiver or doorway. Units are cm, same axes as the map.
"""
import json, os, sys
import numpy as np

W = sys.argv[1].replace("\\", "/").rstrip("/") + "/"
R = np.random.default_rng(1947)

# Material slots. dress_district.py lists the same names in the same order.
STONE, IRON, GLASS, WARM, COOL, DOOR, CANVAS_RED, CANVAS_GREEN, PAINT, PAVE, BRASS, TAR, CAR_A, CAR_B, RUBBER, CHROME, GLOW, PAPER, TARP, RED, LEAF, WHITE, MOSS = range(23)


class Mesh:
    def __init__(self):
        self.v, self.n, self.uv, self.t, self.m, self.c = [], [], [], [], [], 0

    def add(self, v, t, mat, n=None, uv=None):
        v, t = np.asarray(v, float), np.asarray(t, int)
        if n is None:  # flat shaded
            v, t = v[t].reshape(-1, 3), np.arange(len(t) * 3).reshape(-1, 3)
            f = np.cross(v[t[:, 2]] - v[t[:, 0]], v[t[:, 1]] - v[t[:, 0]])
            n = np.repeat(f / np.maximum(np.linalg.norm(f, axis=1, keepdims=True), 1e-9), 3, axis=0)
            uv = None
        self.v.append(v); self.n.append(n); self.t.append(t + self.c); self.m.append(np.full(len(t), mat))
        self.uv.append(np.zeros((len(v), 2)) if uv is None else np.asarray(uv, float)); self.c += len(v)

    BOX_T = np.array([[0, 1, 3], [0, 3, 2], [4, 6, 7], [4, 7, 5], [0, 4, 5], [0, 5, 1], [2, 3, 7], [2, 7, 6], [0, 2, 6], [0, 6, 4], [1, 5, 7], [1, 7, 3]])

    def hull(self, corners, mat):
        """8 corners in x,y,z binary order; faces turned outward."""
        v = np.asarray(corners, float)
        t = self.BOX_T.copy()
        f = np.cross(v[t[:, 2]] - v[t[:, 0]], v[t[:, 1]] - v[t[:, 0]])
        flip = np.einsum("ij,ij->i", f, v[t].mean(1) - v.mean(0)) < 0
        t[flip] = t[flip][:, ::-1]
        self.add(v, t, mat)

    def box(self, x0, y0, z0, x1, y1, z1, mat):
        (x0, x1), (y0, y1), (z0, z1) = sorted((x0, x1)), sorted((y0, y1)), sorted((z0, z1))
        self.hull([[x, y, z] for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)], mat)

    def tube(self, a, b, r0, r1, mat, sides=10, cap=True):
        a, b = np.asarray(a, float), np.asarray(b, float)
        d = (b - a) / np.linalg.norm(b - a)
        u = np.cross(d, [0, 0, 1] if abs(d[2]) < 0.9 else [1, 0, 0]); u /= np.linalg.norm(u); w = np.cross(d, u)
        ang = np.linspace(0, 2 * np.pi, sides, endpoint=False)
        o = np.outer(np.cos(ang), u) + np.outer(np.sin(ang), w)
        v = np.vstack([a + o * r0, b + o * r1])
        i, j = np.arange(sides), (np.arange(sides) + 1) % sides
        t = np.vstack([np.column_stack([i, j, j + sides]), np.column_stack([i, j + sides, i + sides])])
        f = np.cross(v[t[:, 2]] - v[t[:, 0]], v[t[:, 1]] - v[t[:, 0]])
        out = v[t].mean(1) - (a + b) / 2; out -= np.outer(out @ d, d)
        t = t if np.einsum("ij,ij->i", f, out).sum() > 0 else t[:, ::-1]
        self.add(v, t, mat, n=np.vstack([o, o]))
        if cap:
            for c, r, s in ((a, r0, -1), (b, r1, 1)):
                if r > 0.5:
                    vv = np.vstack([c + o * r, c])
                    tt = np.column_stack([i, j, np.full(sides, sides)])
                    f = np.cross(vv[tt[:, 2]] - vv[tt[:, 0]], vv[tt[:, 1]] - vv[tt[:, 0]]).sum(0) @ d * s
                    self.add(vv, tt if f > 0 else tt[:, ::-1], mat)

    def ball(self, c, r, mat, squash=(1, 1, 1), n=8):
        c, s = np.asarray(c, float), np.asarray(squash, float)
        p = np.linspace(0.02, np.pi - 0.02, n); a = np.linspace(0, 2 * np.pi, n * 2, endpoint=False)
        d = np.stack([np.outer(np.sin(p), np.cos(a)), np.outer(np.sin(p), np.sin(a)), np.outer(np.cos(p), np.ones_like(a))], -1).reshape(-1, 3)
        k = np.arange(n * n * 2).reshape(n, n * 2); k = np.hstack([k, k[:, :1]])
        q0, q1, q2, q3 = k[:-1, :-1].ravel(), k[:-1, 1:].ravel(), k[1:, 1:].ravel(), k[1:, :-1].ravel()
        t = np.vstack([np.column_stack([q0, q1, q2]), np.column_stack([q0, q2, q3])])
        v = c + d * r * s
        f = np.cross(v[t[:, 2]] - v[t[:, 0]], v[t[:, 1]] - v[t[:, 0]])
        t = t if np.einsum("ij,ij->i", f, v[t].mean(1) - c).sum() > 0 else t[:, ::-1]
        self.add(v, t, mat, n=d)

    def save(self, name, pivot=None):
        v = np.vstack(self.v) - (0 if pivot is None else np.asarray(pivot, float))
        used = sorted(set(np.concatenate(self.m).tolist()))
        m = np.searchsorted(used, np.concatenate(self.m))
        json.dump({"v": v.round(2).tolist(), "n": np.vstack(self.n).round(3).tolist(), "uv": np.vstack(self.uv).round(3).tolist(),
                   "t": np.vstack(self.t).tolist(), "m": m.tolist(), "slots": used}, open(W + "city_" + name + ".json", "w"))
        print(name, len(v), "verts", len(m), "tris")


class Face:
    """One wall of a building. u runs along it, w out of it, z up."""
    def __init__(self, mesh, box, side):
        self.m, (x0, y0, x1, y1), self.side = mesh, box, side
        self.o, self.du, self.dw, self.width = {
            "S": ((x0, y0), (1, 0), (0, -1), x1 - x0), "N": ((x1, y1), (-1, 0), (0, 1), x1 - x0),
            "W": ((x0, y1), (0, -1), (-1, 0), y1 - y0), "E": ((x1, y0), (0, 1), (1, 0), y1 - y0)}[side]

    def p(self, u, w, z):
        return (self.o[0] + self.du[0] * u + self.dw[0] * w, self.o[1] + self.du[1] * u + self.dw[1] * w, z)

    def box(self, u0, u1, w0, w1, z0, z1, mat):
        a, b = self.p(u0, w0, z0), self.p(u1, w1, z1)
        self.m.box(*a, *b, mat)

    def hull(self, pts, mat):
        self.m.hull([self.p(*q) for q in pts], mat)

    def pane(self, u0, u1, z0, z1, mat, w=3.0):
        v = np.array([self.p(u0, w, z0), self.p(u1, w, z0), self.p(u1, w, z1), self.p(u0, w, z1)], float)
        n = np.array([self.dw[0], self.dw[1], 0.0])
        t = np.array([[0, 1, 2], [0, 2, 3]])
        if np.cross(v[t[0, 2]] - v[t[0, 0]], v[t[0, 1]] - v[t[0, 0]]) @ n < 0:
            t = t[:, ::-1]
        self.m.add(v, t, mat, n=np.tile(n, (4, 1)), uv=[(0, 1), (1, 1), (1, 0), (0, 0)])

    def lit(self, share):
        k = R.random()
        return WARM if k < share * 0.75 else COOL if k < share else GLASS

    def window(self, u, z, w, h, mat, frame=IRON, sill=STONE, bars=True):
        self.pane(u, u + w, z, z + h, mat)
        self.box(u - 9, u + w + 9, 0, 13, z - 11, z, sill)
        self.box(u - 9, u + w + 9, 0, 8, z + h, z + h + 13, sill)
        for a, b in ((u - 5, u + 1), (u + w - 1, u + w + 5)):
            self.box(a, b, 0, 7, z, z + h, frame)
        if bars:
            self.box(u, u + w, 2, 6, z + h * 0.5 - 2, z + h * 0.5 + 3, frame)
            self.box(u + w / 2 - 1.5, u + w / 2 + 1.5, 2, 5, z, z + h, frame)

    def windows(self, z0, z1, storey=320, bay=270, w=118, h=176, share=0.16, margin=110):
        n = max(1, int((self.width - 2 * margin) // bay))
        pad = (self.width - n * bay) / 2
        z = z0
        while z + storey <= z1 + 1:
            for i in range(n):
                self.window(pad + i * bay + (bay - w) / 2, z + 78, w, h, self.lit(share))
            z += storey

    def course(self, z, out=10, tall=18, mat=STONE):
        self.box(-out if out > 12 else 0, self.width + (out if out > 12 else 0), 0, out, z, z + tall, mat)

    def cornice(self, top):
        for out, lo, hi in ((10, 62, 44), (22, 44, 24), (38, 24, 8), (46, 8, 0)):
            self.box(-out, self.width + out, 0, out, top - lo, top - hi, STONE)
        for u in np.arange(40, self.width - 20, 90):  # brackets
            self.box(u, u + 16, 0, 30, top - 100, top - 60, STONE)

    def plinth(self, tall=55):
        self.box(0, self.width, 0, 7, 0, tall, STONE)

    def door(self, u, w=120, h=240, mat=DOOR, steps=0, lit=True):
        self.box(u - 22, u, 0, 18, 0, h + 30, STONE); self.box(u + w, u + w + 22, 0, 18, 0, h + 30, STONE)
        self.box(u - 30, u + w + 30, 0, 24, h + 22, h + 52, STONE)
        self.box(u, u + w, 0, 6, 0, h, mat)
        for a in (0.12, 0.56):
            for lo, hi in ((0.08, 0.40), (0.47, 0.62)):
                self.box(u + w * a, u + w * (a + 0.32), 5, 9, h * lo, h * hi, mat)
        self.pane(u + w * 0.12, u + w * 0.88, h * 0.67, h * 0.94, WARM if lit else GLASS, 7)
        self.m.ball(self.p(u + w * 0.86, 11, h * 0.45), 4, BRASS, n=5)

    def shop(self, u0, u1, canvas=None, lit=WARM, top=300):
        """Shop front: stall riser, big panes, sign board, awning."""
        self.box(u0, u1, 0, 12, 0, 62, IRON)
        n = max(1, int((u1 - u0) // 170)); w = (u1 - u0) / n
        for i in range(n):
            self.pane(u0 + i * w + 5, u0 + (i + 1) * w - 5, 62, top - 45, lit, 5)
            self.box(u0 + i * w - 4, u0 + i * w + 4, 0, 12, 0, top - 40, IRON)
        self.box(u1 - 4, u1 + 4, 0, 12, 0, top - 40, IRON)
        self.box(u0 - 12, u1 + 12, 0, 20, top - 42, top + 14, DOOR)
        if canvas is not None:
            for a, b in ((u0 - 10, u1 + 10),):
                self.hull([(x, w2, z) for x in (a, b) for w2, z in ((8, top - 4), (8, top), (122, top - 62), (122, top - 58))], canvas)
                for s in np.arange(a, b - 10, 26):
                    self.box(s, s + 22, 121, 123, top - 76, top - 60, canvas)

    def fire_escape(self, u, z0, floors, storey=320, w=290):
        for k in range(floors):
            z = z0 + k * storey
            self.box(u, u + w, 4, 108, z, z + 5, IRON)
            for rail in (48, 95):
                self.box(u, u + w, 104, 108, z + rail, z + rail + 4, IRON)
                for a in (u, u + w - 4):
                    self.box(a, a + 4, 4, 108, z + rail, z + rail + 4, IRON)
            for a in np.linspace(u, u + w - 4, 8):
                self.box(a, a + 3, 104, 107, z, z + 98, IRON)
            for a in (u + 10, u + w - 14):
                self.hull([(a + dx, w2, zz) for dx in (0, 4) for w2, zz in ((4, z - 70), (4, z - 64), (100, z - 6), (100, z))], IRON)
            if k < floors - 1:  # flight to the next landing
                a0, a1 = (u + 50, u + w - 60) if k % 2 == 0 else (u + w - 60, u + 50)
                for w2 in (30, 82):
                    d = 4 if a1 > a0 else -4
                    self.hull([(x + dx, w2 + dy, zz + dz) for x, zz in ((a0, z + 4), (a1, z + storey)) for dy in (0, 4) for dz, dx in ((0, 0), (14, 0))], IRON)
                for s in np.linspace(0.06, 0.96, 13):
                    x = a0 + (a1 - a0) * s
                    self.box(x - 9, x + 9, 30, 86, z + storey * s, z + storey * s + 3, IRON)
        self.box(u + 30, u + 34, 70, 74, z0 - 190, z0, IRON); self.box(u + 70, u + 74, 70, 74, z0 - 190, z0, IRON)
        for z in np.arange(z0 - 180, z0, 30):
            self.box(u + 30, u + 74, 70, 73, z, z + 3, IRON)

    def pipe(self, u, top):
        self.m.tube(self.p(u, 9, 0), self.p(u, 9, top), 6, 6, IRON, 8, False)
        for z in np.arange(150, top, 300):
            self.box(u - 9, u + 9, 0, 16, z, z + 6, IRON)

    def posters(self, u, z, count=3):
        for i in range(count):
            h = R.uniform(70, 95)
            self.pane(u + i * 78, u + i * 78 + 62, z + R.uniform(-6, 6), z + h, PAPER, 1.6)


def water_tank(m, x, y, z):
    for dx in (-70, 70):
        for dy in (-70, 70):
            m.box(x + dx - 6, y + dy - 6, z, x + dx + 6, y + dy + 6, z + 190, IRON)
    m.tube((x, y, z + 190), (x, y, z + 430), 130, 126, DOOR, 16)
    m.tube((x, y, z + 430), (x, y, z + 520), 138, 4, TAR, 16)
    for k in (230, 300, 370):
        m.tube((x, y, z + k), (x, y, z + k + 6), 132, 132, IRON, 16, False)


def roof(m, box, top):
    x0, y0, x1, y1 = box
    m.box(x0 + 10, y0 + 10, top, x1 - 10, y1 - 10, top + 4, TAR)
    for a in ((x0, y0, x1, y0 + 22), (x0, y1 - 22, x1, y1), (x0, y0, x0 + 22, y1), (x1 - 22, y0, x1, y1)):
        m.box(a[0], a[1], top, a[2], a[3], top + 62, STONE)
    for _ in range(3):
        x, y = R.uniform(x0 + 200, x1 - 200), R.uniform(y0 + 200, y1 - 200)
        m.box(x - 60, y - 40, top, x + 60, y + 40, top + R.uniform(70, 140), IRON)
        m.tube((x + 110, y, top), (x + 110, y, top + 160), 14, 14, IRON, 8)


# ---------------------------------------------------------------- buildings

def building(name, box, top, sides, body):
    m = Mesh()
    for s in sides:
        body(Face(m, box, s), s)
    roof(m, box, top)
    return m


def brownstone(top, share=0.16, shop_sides=(), escape_sides=(), canvas=CANVAS_GREEN):
    def body(f, s):
        f.plinth()
        f.course(372, 12, 22)
        if s in shop_sides:
            u, i = 120, 0
            while u + 620 < f.width - 60:
                f.shop(u, u + 380, canvas if i % 2 == 0 else None, WARM if R.random() < 0.45 else GLASS)
                f.door(u + 440, steps=1, lit=R.random() < 0.5)
                u += 680; i += 1
        else:
            n = int((f.width - 220) // 330); pad = (f.width - n * 330) / 2
            for i in range(n):
                if i % 4 == 1:
                    f.door(pad + i * 330 + 90, lit=R.random() < 0.4)
                else:
                    f.window(pad + i * 330 + 100, 110, 125, 170, f.lit(share * 0.6))
                    for b in np.linspace(pad + i * 330 + 106, pad + i * 330 + 219, 7):
                        f.box(b, b + 2.5, 6, 9, 110, 280, IRON)
            f.posters(f.width * 0.55, 70)
        f.windows(400, top - 110, share=share)
        f.cornice(top)
        for u in (30, f.width - 30):
            f.pipe(u, top - 70)
        if s in escape_sides:
            for u in np.arange(500, f.width - 700, 1300):
                f.fire_escape(u, 470, max(2, int((top - 700) // 320)))
    return body


def office(top):
    def body(f, s):
        f.plinth(110)
        n = int((f.width - 160) // 300); pad = (f.width - n * 300) / 2
        for i in range(n):
            if i == n // 2:
                f.door(pad + i * 300 + 60, 180, 290)
            else:
                f.window(pad + i * 300 + 55, 130, 190, 230, f.lit(0.2))
        f.course(400, 16, 30)
        for i in range(n + 1):  # piers run the full height
            f.box(pad + i * 300 - 26, pad + i * 300 + 26, 0, 20, 110, top - 60, STONE)
        z = 440
        while z + 330 < top - 60:
            for i in range(n):
                f.window(pad + i * 300 + 60, z + 60, 180, 200, f.lit(0.2))
                f.box(pad + i * 300 + 30, pad + i * 300 + 270, 0, 9, z + 285, z + 318, IRON)
            z += 330
        f.cornice(top)
    return body


def precinct(top):
    def body(f, s):
        f.plinth(120)
        if s == "N":
            f.door(f.width / 2 - 110, 220, 300)
            for u in (f.width / 2 - 190, f.width / 2 + 190):  # globe lamps by the door
                f.m.tube(f.p(u, 60, 0), f.p(u, 60, 210), 7, 5, IRON)
                f.m.ball(f.p(u, 60, 236), 26, GLOW)
            for u in (f.width / 2 - 300, f.width / 2 - 260, f.width / 2 + 260, f.width / 2 + 300):
                f.m.tube(f.p(u, 34, 0), f.p(u, 34, 420), 20, 17, STONE, 14)
            f.box(f.width / 2 - 350, f.width / 2 + 350, 0, 64, 420, 475, STONE)
        n = int((f.width - 160) // 300); pad = (f.width - n * 300) / 2
        for i in range(n):
            c = pad + i * 300 + 150
            if s == "N" and abs(c - f.width / 2) < 380:
                continue
            f.window(c - 60, 160, 120, 190, f.lit(0.35))
        f.course(500, 16, 30)
        f.windows(520, top - 130, share=0.3)
        f.cornice(top)
        for u in (30, f.width - 30):
            f.pipe(u, top - 60)
    return body


def club(top):
    def body(f, s):
        f.plinth(70)
        if s == "S":
            f.door(f.width / 2 - 130, 260, 270)
            f.box(f.width / 2 - 260, f.width / 2 + 260, 0, 150, 330, 372, CANVAS_RED)  # marquee
            f.box(f.width / 2 - 262, f.width / 2 + 262, 0, 153, 338, 346, BRASS)
            for u in np.linspace(f.width / 2 - 245, f.width / 2 + 245, 15):
                f.m.ball(f.p(u, 152, 358), 5, GLOW, n=5)
            for u in (500, 820, f.width - 1060, f.width - 740):
                f.shop(u, u + 240, None, WARM if u < 900 else COOL, 280)
        else:
            f.posters(300, 80, 4); f.door(f.width * 0.7, lit=False)
            for u in np.arange(260, f.width - 300, 520):
                f.window(u, 470, 130, 150, f.lit(0.1))
        for u in np.arange(0, f.width + 1, f.width / 8):  # deco fins
            f.box(max(0, u - 14), min(f.width, u + 14), 0, 24, 70, top + 40, STONE)
        f.course(top - 90, 14, 20, BRASS); f.course(top - 50, 18, 26)
    return body


def diner(top):
    def body(f, s):
        f.plinth(60)
        if s in ("N", "E"):
            f.shop(140, f.width - 420, CANVAS_GREEN if s == "N" else None, WARM, 310)
            f.door(f.width - 330, 120, 240)
            f.windows(380, top - 40, storey=300, share=0.2)
        else:
            f.door(400, lit=False)
            f.windows(380, top - 40, storey=300, share=0.1)
        f.course(350, 14, 18, CHROME); f.cornice(top)
    return body


ALL = {
    "Tenement_NW": ((-6000, 500, -4500, 4500), 2400, "SEWN", brownstone(2400, .18, "S", "E", CANVAS_GREEN)),
    "Hotel_A": ((-3500, 500, -2200, 4500), 1800, "SWEN", brownstone(1800, .22, "S", "WE", CANVAS_RED)),
    "Hotel_B": ((-1800, 500, -500, 4500), 2600, "SWEN", brownstone(2600, .16, "S", "WE", CANVAS_GREEN)),
    "VelvetRoom": ((500, 500, 3500, 2800), 900, "SWEN", club(900)),
    "Apartments_N": ((500, 3300, 3500, 4500), 2000, "SWEN", brownstone(2000, .2, "", "S")),
    "Office_NE": ((4500, 500, 6000, 4500), 3000, "SWEN", office(3000)),
    "HarborDiner": ((-6000, -2700, -4500, -500), 700, "NESW", diner(700)),
    "Precinct9": ((-3500, -2700, -500, -500), 1500, "NSWE", precinct(1500)),
}
for name, spec in ALL.items():
    building(name, *spec).save(name)

# Warehouse: high grimy windows, buttresses, a crane beam. The doorways (S 1800..2200, E -1800..-1400) stay open.
m = Mesh()
for side, gap in (("N", None), ("W", None), ("S", (1300, 1700)), ("E", (850, 1350))):
    f = Face(m, (500, -2700, 3500, -500), side)
    f.plinth(50)
    if gap:  # no plinth across the doorway: overwrite by rebuilding in two parts
        m.v.pop(); m.n.pop(); m.uv.pop(); m.t.pop(); m.m.pop(); m.c -= 36
        f.box(0, gap[0], 0, 7, 0, 50, STONE); f.box(gap[1], f.width, 0, 7, 0, 50, STONE)
        for u in gap:
            f.box(u - 14, u + 14, 0, 16, 0, 480, IRON)
        f.box(gap[0] - 30, gap[1] + 30, 0, 22, 470, 520, IRON)
    for u in np.arange(0, f.width + 1, 500):
        if not gap or not gap[0] - 40 < u < gap[1] + 40:
            f.box(max(0, u - 22), min(f.width, u + 22), 0, 26, 0, 660, STONE)
    for u in np.arange(90, f.width - 360, 500):
        f.window(u, 520, 320, 110, f.lit(0.12))
        if not gap or u + 320 < gap[0] or u > gap[1]:
            f.posters(u + 60, 90, 2) if R.random() < 0.3 else None
    f.course(690, 14, 24)
m.box(2000 - 12, -2700, 560, 2000 + 12, -2960, 600, IRON)
m.tube((2000, -2930, 560), (2000, -2930, 440), 3, 3, IRON, 6)
m.save("Warehouse")

# ---------------------------------------------------------------- pavements and paint (solid, so people step up onto them)
KERB, WIDE = 12.0, 180.0
m = Mesh()
for name, ((x0, y0, x1, y1), *_rest) in ALL.items():
    lo_x, hi_x = (-6500 if x0 <= -6000 else x0 - WIDE), (6500 if x1 >= 6000 else x1 + WIDE)
    if name in ("Hotel_A",):
        hi_x = x1 + 40      # the alley keeps its roadway
    if name in ("Hotel_B",):
        lo_x = x0 - 40
    lo_y, hi_y = y0 - WIDE, (y1 if y1 >= 4400 else y1 + WIDE)
    if name == "VelvetRoom":
        hi_y = y1 + 40
    if name == "Apartments_N":
        lo_y = y0 - 40
    m.box(lo_x, lo_y, 0, hi_x, y0, KERB, PAVE); m.box(lo_x, y0, 0, x0, hi_y, KERB, PAVE)
    m.box(x1, y0, 0, hi_x, hi_y, KERB, PAVE)
    if hi_y > y1:
        m.box(x0, y1, 0, x1, hi_y, KERB, PAVE)
m.box(500 - WIDE, -500, 0, 3500 + WIDE, -500 + WIDE, KERB, PAVE)   # warehouse, street side only
m.box(-6000, -4000, 0, -600, -3860, 8, STONE); m.box(600, -4000, 0, 6500, -3860, 8, STONE)
m.save("Pavement")

m = Mesh()
def line(x0, y0, x1, y1):
    m.box(x0, y0, -1, x1, y1, 0.6, PAINT)
for x in np.arange(-5900, 5900, 420):
    if not any(abs(x + 90 - c) < 560 for c in (-4000, 0, 4000)):
        line(x, -6, x + 180, 6); line(x, -3206, x + 180, -3194)
for c in (-4000, 0, 4000):
    for s in (-1, 1):
        for k in range(8):   # zebra crossings over the side streets
            line(c - 290 + k * 78, s * 520 - 60, c - 250 + k * 78, s * 520 + 60) if s > 0 else line(c - 290 + k * 78, -520 - 60, c - 250 + k * 78, -520 + 60)
for x, y in ((-900, 120), (2400, -140), (-5200, 90), (4100, 1200), (-3900, -1700), (1200, -3300), (-2900, -3080)):
    m.tube((x, y, -2), (x, y, 0.9), 34, 34, IRON, 18)   # manholes
m.save("RoadPaint")

# ---------------------------------------------------------------- street lamps: heads for the posts already in the map
m = Mesh()
LAMPS = [(-5200, 420), (-2600, -420), (-1000, 420), (1000, -420), (2600, 420), (5200, -420), (-5200, -3650), (-2000, -3650), (2000, -3650), (5200, -3650),
         (-3550, 2500), (450, 2000), (3550, 2500), (-3550, -1600), (450, -1600), (4450, -1600), (-550, -5500), (550, -7000)]
for x, y in LAMPS:
    m.tube((x, y, 0), (x, y, 40), 24, 18, IRON, 10); m.tube((x, y, 40), (x, y, 60), 18, 12, IRON, 10)
    m.tube((x, y, 498), (x, y, 516), 15, 34, IRON, 12); m.ball((x, y, 545), 30, GLOW, (1, 1, 1.15)); m.tube((x, y, 572), (x, y, 600), 34, 3, IRON, 12)
m.save("LampHeads")

# ---------------------------------------------------------------- parked cars (late-forties sedans) and props, one mesh each


def car(paint):
    """Built around its centre, nose towards +X."""
    m = Mesh()
    def loft(sections, mat):
        s = np.array(sections, float)  # each: x, half width, z low, z high, roundness
        rows = []
        for x, hw, lo, hi, rd in s:
            a = np.linspace(0, 2 * np.pi, 24, endpoint=False)
            c, si = np.cos(a), np.sin(a)
            k = 2 / rd
            rows.append(np.stack([np.full(24, x), hw * np.sign(c) * np.abs(c) ** k, (lo + hi) / 2 + (hi - lo) / 2 * np.sign(si) * np.abs(si) ** k], -1))
        a = np.array(rows); r, n = a.shape[:2]
        idx = np.arange(r * n).reshape(r, n); idx = np.hstack([idx, idx[:, :1]])
        q0, q1, q2, q3 = idx[:-1, :-1].ravel(), idx[:-1, 1:].ravel(), idx[1:, 1:].ravel(), idx[1:, :-1].ravel()
        t = np.vstack([np.column_stack([q0, q1, q2]), np.column_stack([q0, q2, q3])])
        v = a.reshape(-1, 3)
        cen = np.repeat(a.mean(1), n, axis=0)
        f = np.cross(v[t[:, 2]] - v[t[:, 0]], v[t[:, 1]] - v[t[:, 0]])
        t = t if np.einsum("ij,ij->i", f, v[t].mean(1) - cen[t].mean(1)).sum() > 0 else t[:, ::-1]
        nrm = np.zeros_like(v); f = np.cross(v[t[:, 2]] - v[t[:, 0]], v[t[:, 1]] - v[t[:, 0]])
        for i in range(3):
            np.add.at(nrm, t[:, i], f)
        m.add(v, t, mat, n=nrm / np.maximum(np.linalg.norm(nrm, axis=1, keepdims=True), 1e-9))
    loft([(-250, 4, 55, 70, 3), (-246, 70, 40, 92, 3.5), (-215, 88, 34, 108, 4), (-120, 92, 30, 118, 4), (40, 92, 30, 118, 4), (120, 84, 32, 114, 4), (215, 70, 36, 104, 3.5), (236, 56, 44, 92, 3), (240, 4, 60, 72, 3)], paint)
    loft([(-190, 10, 104, 110, 3), (-172, 66, 100, 128, 3.2), (-120, 76, 100, 160, 3.2), (-60, 78, 100, 170, 3.2), (10, 77, 100, 168, 3.2), (60, 70, 100, 140, 3.2), (84, 52, 104, 116, 3), (88, 6, 106, 110, 3)], paint)
    for s in (-1, 1):   # fenders, glass, trim
        for x in (-150, 150):
            m.ball((x, s * 80, 62), 62, paint, (1.15, 0.38, 0.75), 9)
            m.tube((x, s * 72, 36), (x, s * 98, 36), 37, 37, RUBBER, 18); m.tube((x, s * 95, 36), (x, s * 101, 36), 19, 15, CHROME, 14)
        for x0, x1, top0, top1 in ((-118, -50, 154, 160), (-44, 26, 160, 156)):
            v = np.array([[x0, s * 80.5, 121], [x1, s * 80.5, 121], [x1 - 4, s * 72.5, top1], [x0 + 8, s * 72.5, top0]], float)
            t = np.array([[0, 1, 2], [0, 2, 3]]); f = np.cross(v[2] - v[0], v[1] - v[0])
            m.add(v, t if f[1] * s > 0 else t[:, ::-1], GLASS, n=np.tile([0, s, 0.1], (4, 1)), uv=np.zeros((4, 2)))
        m.ball((224, s * 62, 84), 14, CHROME, (1.1, 1, 1)); m.ball((234, s * 62, 84), 11, PAINT, (0.5, 1, 1)); m.ball((-240, s * 68, 84), 8, RED, (0.6, 1, 1.4))
        m.box(-120, s * 93 - 1, 88, 110, s * 93 + 1, 92, CHROME)
    for v in ([[34, -62, 166], [34, 62, 166], [84, 66, 119], [84, -66, 119]], [[-128, -60, 163], [-128, 60, 163], [-178, 62, 122], [-178, -62, 122]]):
        v = np.array(v, float) + [2 if v[0][0] > 0 else -3, 0, 2]
        t = np.array([[0, 1, 2], [0, 2, 3]]); f = np.cross(v[2] - v[0], v[1] - v[0])
        m.add(v, t if f[2] > 0 else t[:, ::-1], GLASS, n=np.tile([0.6 * np.sign(v[0][0]), 0, 0.8], (4, 1)), uv=np.zeros((4, 2)))
    m.box(240, -78, 44, 254, 78, 58, CHROME); m.box(-262, -78, 46, -248, 78, 60, CHROME)
    for y in np.linspace(-34, 34, 9):
        m.box(234, y - 2, 56, 243, y + 2, 92, CHROME)
    return m


car(CAR_A).save("CarA")
car(CAR_B).save("CarB")

m = Mesh()   # fire hydrant
m.tube((0, 0, 0), (0, 0, 8), 18, 18, RED, 12); m.tube((0, 0, 8), (0, 0, 60), 12, 11, RED, 12); m.ball((0, 0, 60), 13, RED); m.tube((0, 0, 70), (0, 0, 78), 4, 4, RED, 8)
for d in ((1, 0), (-1, 0), (0, 1)):
    m.tube((0, 0, 44), (d[0] * 20, d[1] * 20, 44), 6, 7, RED, 8)
m.save("Hydrant")

m = Mesh()   # bin
m.tube((0, 0, 0), (0, 0, 88), 26, 31, IRON, 14)
for k in (12, 44, 76):
    m.tube((0, 0, k), (0, 0, k + 5), 31, 32, IRON, 14, False)
m.ball((6, -4, 88), 22, PAPER, (1, 1, 0.5), 6)
m.save("Bin")

m = Mesh()   # letter box
m.tube((0, 0, 14), (0, 0, 100), 26, 26, CAR_B, 16); m.ball((0, 0, 100), 27, CAR_B, (1, 1, 0.5)); m.box(-28, -12, 84, -24, 12, 92, IRON)
for x in (-16, 16):
    for y in (-16, 16):
        m.box(x - 3, y - 3, 0, x + 3, y + 3, 16, IRON)
m.save("LetterBox")

m = Mesh()   # phone booth
for x in (-46, 42):
    for y in (-46, 42):
        m.box(x, y, 0, x + 4, y + 4, 225, RED)
m.box(-50, -50, 225, 50, 50, 246, RED); m.box(-48, -48, 0, 48, 48, 6, IRON); m.box(-36, -51, 229, 36, -49, 242, GLOW)
for s in (-1, 1):
    m.box(s * 44 - 1, -42, 40, s * 44 + 1, 42, 222, GLASS); m.box(s * 44 - 2, -44, 6, s * 44 + 2, 44, 40, RED)
m.box(-42, 43, 40, 42, 45, 222, GLASS); m.box(-44, 42, 6, 44, 46, 40, RED)
m.box(-16, 32, 110, 16, 42, 165, IRON); m.tube((-10, 28, 120), (-10, 28, 150), 4, 4, RUBBER, 8)
m.save("PhoneBooth")

m = Mesh()   # bench
for y in np.linspace(-22, 18, 5):
    m.box(-85, y, 44, 85, y + 7, 48, DOOR)
for z in (58, 70, 82):
    m.box(-85, 24, z, 85, 28, z + 8, DOOR)
for x in (-70, 66):
    m.box(x, -22, 0, x + 5, -16, 46, IRON); m.box(x, 20, 0, x + 5, 28, 92, IRON); m.box(x, -22, 40, x + 5, 28, 44, IRON)
m.save("Bench")

m = Mesh()   # barrels and crates for the quay
for x, y in ((0, 0), (66, 10), (30, 62)):
    m.tube((x, y, 0), (x, y, 44), 26, 31, DOOR, 14, False); m.tube((x, y, 44), (x, y, 88), 31, 26, DOOR, 14)
    for k in (14, 72):
        m.tube((x, y, k), (x, y, k + 5), 30, 30, IRON, 14, False)
m.box(-90, -30, 0, -40, 20, 50, DOOR)
m.save("Barrels")

# The sheet over Victor Hale, draped on the pose by Tools/import_poses.py. Nothing graphic is under it.
B = {k: np.array(p) for k, p in json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../SourceArt/victim_pose.json"))).items()}
xs, ys = np.linspace(-62, 58, 72), np.linspace(-100, 52, 90)
X, Y = np.meshgrid(xs, ys, indexing="ij")
Z = np.full(X.shape, 0.8)
def under(a, b, r):
    """Lays the sheet over a limb from a to b, r thick; the cloth hangs away from it at a slope."""
    global Z
    d = b - a; k = np.clip(((X - a[0]) * d[0] + (Y - a[1]) * d[1]) / max(d[0] ** 2 + d[1] ** 2, 1e-6), 0, 1)
    h = np.hypot(X - a[0] - k * d[0], Y - a[1] - k * d[1])
    top = a[2] + k * d[2]
    Z = np.maximum(Z, np.where(h < r * 0.75, top + np.sqrt(np.maximum(r * r - h * h, 0)), top + 0.66 * r - (h - r * 0.75) * 1.25))
up = np.array([0, 0, 1.0])
under(B["head"] + (B["head"] - B["neck_01"]) * 0.8, B["neck_01"], 12); under(B["neck_01"], B["spine_05"], 15); under(B["spine_05"], B["pelvis"], 19)
for s_ in ("_l", "_r"):
    under(B["spine_05"], B["upperarm" + s_], 13); under(B["upperarm" + s_], B["lowerarm" + s_], 9); under(B["lowerarm" + s_], B["hand" + s_] + (B["hand" + s_] - B["lowerarm" + s_]) * 0.75, 11)
    under(B["pelvis"], B["thigh" + s_], 25); under(B["thigh" + s_], B["calf" + s_], 24); under(B["calf" + s_], B["foot" + s_], 15)
under((B["thigh_l"] + B["calf_l"]) / 2, (B["thigh_r"] + B["calf_r"]) / 2, 17)  # the coat skirt between the legs
for _ in range(3):  # soften, never sinking into the body
    P = np.pad(Z, 1, mode="edge"); Z = np.maximum(Z - 0.4, (P[:-2, 1:-1] + P[2:, 1:-1] + P[1:-1, :-2] + P[1:-1, 2:] + 4 * Z) / 8)
wob = 0.5 * np.sin(X * 0.31 + 2 * np.sin(Y * 0.09)) + 0.4 * np.sin(Y * 0.27 + X * 0.12)   # creases
Z = Z + wob * np.clip((Z - 1) / 6, 0.15, 1)
X, Y = X + 2.5 * np.sin(Y * 0.11) * (np.abs(X) / 60) ** 4, Y + 2.5 * np.sin(X * 0.13) * (np.abs(Y + 24) / 76) ** 4
v = np.stack([X, Y, np.maximum(Z, 0.6)], -1).reshape(-1, 3); k = np.arange(X.size).reshape(X.shape)
t = np.vstack([np.column_stack([k[:-1, :-1].ravel(), k[1:, :-1].ravel(), k[1:, 1:].ravel()]), np.column_stack([k[:-1, :-1].ravel(), k[1:, 1:].ravel(), k[:-1, 1:].ravel()])])
if np.cross(v[t[0, 2]] - v[t[0, 0]], v[t[0, 1]] - v[t[0, 0]])[2] < 0:
    t = t[:, ::-1]
nn = np.zeros_like(v); ff = np.cross(v[t[:, 2]] - v[t[:, 0]], v[t[:, 1]] - v[t[:, 0]])
for i in range(3):
    np.add.at(nn, t[:, i], ff)
m = Mesh()
m.add(v, t, TARP, n=nn / np.linalg.norm(nn, axis=1, keepdims=True))
m.save("Sheet")

# ---------------------------------------------------------------- skyline across the harbour, and tanks on the roofs
m = Mesh()
for x, y, z in ((-5300, 1500, 2400), (-2900, 2600, 1800), (-1100, 1400, 2600), (2600, 3900, 2000), (-2800, -1200, 1500)):
    water_tank(m, x, y, z)
# Wires over the streets.
for x in (-3300, -700, 1500, 3000):
    p = [np.array([x + 60 * k, -500 + 1000 * k / 8, 620 - 60 * np.sin(np.pi * k / 8)]) for k in range(9)]
    for a, b in zip(p[:-1], p[1:]):
        m.tube(a, b, 1.2, 1.2, RUBBER, 5, False)
m.save("RoofTanks")

# ---------------------------------------------------------------- the rest of Saltreach: building types, placed by layout.py
# Each is centred on its plot with the front facing -y. layout.py's KIND holds the same sizes.
def kind(name, w, d, top, body):
    building(name, (-w / 2, -d / 2, w / 2, d / 2), top, "SNWE", body).save(name)


def terrace(top, share, canvas, shop=True):
    def body(f, s):
        f.plinth()
        if s == "S":
            if shop:
                f.shop(60, f.width - 260, canvas, WARM if R.random() < .6 else GLASS); f.door(f.width - 210, lit=True)
            else:
                f.door(f.width / 2 - 60); [f.window(u, 110, 125, 170, f.lit(share)) for u in (90, f.width - 215)]
            f.course(372, 12, 22)
        f.windows(400, top - 110, share=share)
        if s in "SN":
            f.cornice(top)
        if s == "N":
            f.door(f.width / 2 - 60, lit=False)
            if f.width > 1100:
                f.fire_escape(f.width / 2 + 120, 470, 3)
    return body


def tower(top, plain_above):
    def body(f, s):
        f.plinth(110)
        n = int((f.width - 160) // 300); pad = (f.width - n * 300) / 2
        for i in range(n):
            if i == n // 2 and s == "S":
                f.door(pad + i * 300 + 60, 180, 290)
            else:
                f.window(pad + i * 300 + 55, 130, 190, 230, f.lit(.3), bars=False)
        f.course(400, 16, 30)
        for i in range(n + 1):
            f.box(pad + i * 300 - 26, pad + i * 300 + 26, 0, 20, 110, top - 60, STONE)
        z = 440
        while z + 330 < top - 60:
            for i in range(n):
                if z < plain_above:
                    f.window(pad + i * 300 + 60, z + 60, 180, 200, f.lit(.22), bars=False)
                else:
                    f.pane(pad + i * 300 + 60, pad + i * 300 + 240, z + 60, z + 260, f.lit(.22))
            f.box(0, f.width, 0, 9, z + 290, z + 318, STONE)
            z += 330
        f.cornice(top)
    return body


def shoprow(top):
    def body(f, s):
        f.plinth()
        if s == "S":
            for i in range(3):
                f.shop(40 + i * 720, 560 + i * 720, (CANVAS_RED, CANVAS_GREEN, None)[i], WARM if i != 1 else COOL); f.door(590 + i * 720, 100, 235)
        elif s == "N":
            f.door(300, lit=False); f.door(1500, lit=False)
        f.windows(370, top - 40, storey=300, share=.2); f.cornice(top)
    return body


def shed(top):
    def body(f, s):
        f.plinth(50)
        if s in "SN":
            f.box(f.width / 2 - 260, f.width / 2 + 260, 0, 10, 0, 420, IRON); f.box(f.width / 2 - 300, f.width / 2 + 300, 0, 24, 420, 470, IRON)
            for u in np.arange(f.width / 2 - 250, f.width / 2 + 250, 50):
                f.box(u, u + 6, 9, 14, 0, 420, IRON)
        for u in np.arange(120, f.width - 330, 450):
            f.window(u, 560, 300, 160, f.lit(.18))
        for u in np.arange(0, f.width + 1, 450):
            f.box(max(0, u - 20), min(f.width, u + 20), 0, 24, 0, top - 60, STONE)
        f.course(top - 60, 14, 24)
    return body


def house(top):
    def body(f, s):
        f.plinth()
        if s == "S":
            f.door(f.width / 2 - 60); f.box(f.width / 2 - 150, f.width / 2 + 150, 0, 160, 0, 24, STONE)
        for z in (110, 440):
            for u in (90, f.width - 215) if f.width < 950 else (90, f.width / 2 - 60, f.width - 215):
                if not (s == "S" and z == 110 and abs(u + 60 - f.width / 2) < 150):
                    f.window(u, z, 125, 170, f.lit(.35))
        f.course(390, 10, 16)
    return body


kind("Tenement", 1200, 1500, 1700, terrace(1700, .2, CANVAS_GREEN, False))
kind("Walkup", 1500, 1500, 2100, terrace(2100, .22, CANVAS_RED))
kind("GrandHotel", 1800, 1500, 2700, terrace(2700, .3, CANVAS_RED))
kind("OfficeBlock", 2000, 2000, 4400, tower(4400, 2400))
kind("Tower", 2000, 2000, 7200, tower(7200, 2000))
kind("ShopRow", 2200, 1200, 760, shoprow(760))
kind("Shed", 2500, 1800, 950, shed(950))
m = Mesh()   # a house with a pitched roof
for s_ in "SNWE":
    house(780)(Face(m, (-450, -500, 450, 500), s_), s_)
m.hull([(x, y, z) for x in (-490, 490) for y, z in ((-545, 770), (0, 1090), (545, 770), (0, 1075))], TAR)
m.box(260, 120, 800, 340, 240, 1200, STONE)
m.save("House")

m = Mesh()   # the courthouse: steps, eight columns, a pediment
for k in range(7):
    m.box(-2300 + k * 30, -1700 + k * 45, 0, 2300 - k * 30, 1400, 20 + k * 20, STONE)
m.box(-2100, -1000, 140, 2100, 1350, 1800, WHITE)
for x in np.linspace(-1900, 1900, 8):
    m.box(x - 85, -1385, 140, x + 85, -1215, 190, WHITE); m.tube((x, -1300, 190), (x, -1300, 1330), 66, 56, WHITE, 18); m.box(x - 80, -1380, 1330, x + 80, -1220, 1390, WHITE)
m.box(-2080, -1400, 1390, 2080, -950, 1560, WHITE)
m.hull([(x, y, z) for x, z in ((-2130, 1560), (2130, 1560), (-40, 2080), (40, 2080)) for y in (-1410, -950)], WHITE)
for s_ in "SNWE":
    f = Face(m, (-2100, -1000, 2100, 1350), s_)
    for u in np.arange(260, f.width - 300, 460):
        f.window(u, 360, 190, 420, f.lit(.4), bars=True); f.window(u, 1010, 190, 300, f.lit(.3), bars=True)
Face(m, (-2100, -1000, 2100, 1350), "S").door(2000, 200, 380)
m.tube((0, 200, 1800), (0, 200, 2150), 700, 680, WHITE, 24); m.ball((0, 200, 2150), 690, TAR, (1, 1, .8), 12)
m.save("Courthouse")

m = Mesh()   # St. Brannoc's: nave, tower, spire, buttresses, lit windows
m.box(-600, -1100, 0, 600, 1550, 900, STONE)
m.hull([(x, y, z) for y in (-1100, 1550) for x, z in ((-660, 890), (660, 890), (-12, 1500), (12, 1500))], TAR)
m.box(-330, -1600, 0, 330, -1000, 1900, STONE)
m.hull([(x, y, z) for x, y, z in [(a, b, 1900) for a in (-360, 360) for b in (-1650, -950)] + [(a, b, 3300) for a in (-6, 6) for b in (-1306, -1294)]], TAR)
m.box(-4, -1304, 3300, 4, -1296, 3420, BRASS); m.box(-34, -1304, 3370, 34, -1296, 3378, BRASS)
for side_ in "WE":
    f = Face(m, (-600, -1100, 600, 1550), side_)
    for u in np.arange(180, f.width - 200, 420):
        f.window(u, 220, 150, 460, WARM if R.random() < .7 else COOL, bars=True); f.box(u + 215, u + 265, 0, 130, 0, 640, STONE)
f = Face(m, (-330, -1600, 330, -1000), "S"); f.door(230, 200, 340); f.window(255, 900, 150, 420, WARM)
for side_ in "SWE":
    Face(m, (-330, -1600, 330, -1000), side_).window(240, 1500, 130, 260, GLASS)
m.save("Church")

m = Mesh()
m.box(-28, -7, 0, 28, 7, 78, STONE); m.tube((0, -7, 78), (0, 7, 78), 28, 28, STONE, 16); m.box(-38, -14, 0, 38, 14, 12, MOSS)
m.save("Headstone")

m = Mesh()
m.box(-260, -260, 0, 260, 260, 320, STONE); m.tube((0, 0, 320), (0, 0, 3600), 210, 130, RED, 18); m.tube((0, 0, 3600), (0, 0, 3700), 165, 165, TAR, 18)
for k in range(700, 3500, 560):
    r_ = 210 - 80 * (k - 320) / 3280; m.tube((0, 0, k), (0, 0, k + 26), r_ + 7, r_ + 7, IRON, 18, False)
m.ball((0, 0, 3715), 16, RED)
m.save("Chimney")

m = Mesh()   # the lighthouse, 24 m to the lamp
m.tube((0, 0, 0), (0, 0, 120), 420, 400, STONE, 24)
for k in range(6):
    r0, r1 = 340 - 22 * k, 340 - 22 * (k + 1); m.tube((0, 0, 120 + k * 350), (0, 0, 120 + (k + 1) * 350), r0, r1, WHITE if k % 2 == 0 else RED, 24, False)
m.tube((0, 0, 2220), (0, 0, 2260), 300, 300, IRON, 24)
for a in np.linspace(0, 2 * np.pi, 16, endpoint=False):
    m.tube((285 * np.cos(a), 285 * np.sin(a), 2260), (285 * np.cos(a), 285 * np.sin(a), 2360), 4, 4, IRON, 6, False)
m.tube((0, 0, 2355), (0, 0, 2363), 288, 288, IRON, 24, False)
m.tube((0, 0, 2260), (0, 0, 2480), 150, 150, GLASS, 16); m.ball((0, 0, 2370), 90, GLOW); m.tube((0, 0, 2480), (0, 0, 2640), 190, 6, RED, 20)
f = Face(m, (-345, -345, 345, 345), "N"); f.door(285, 120, 240)
m.save("Lighthouse")

m = Mesh()   # a street tree
m.tube((0, 0, 0), (6, 4, 260), 22, 14, DOOR, 8, False)
for a, z, l in ((0.3, 220, 150), (2.2, 240, 140), (4.1, 210, 160), (5.4, 250, 120)):
    m.tube((6, 4, z), (6 + np.cos(a) * l, 4 + np.sin(a) * l, z + 120), 9, 4, DOOR, 6, False)
for _ in range(15):
    a, r_, z = R.uniform(0, 6.28), R.uniform(20, 170), R.uniform(300, 520)
    m.ball((np.cos(a) * r_, np.sin(a) * r_, z), R.uniform(75, 115), LEAF, (1, 1, .75), 5)
m.save("Tree")

m = Mesh()   # one street lamp
m.box(-8, -8, 0, 8, 8, 500, IRON); m.tube((0, 0, 0), (0, 0, 40), 24, 18, IRON, 10); m.tube((0, 0, 40), (0, 0, 60), 18, 12, IRON, 10)
m.tube((0, 0, 498), (0, 0, 516), 15, 34, IRON, 12); m.ball((0, 0, 545), 30, GLOW, (1, 1, 1.15)); m.tube((0, 0, 572), (0, 0, 600), 34, 3, IRON, 12)
m.save("Lamp")
