"""Draws the white icons for the satchel, the wheel and the map.   py make_icons.py   then import_ui.py in Unreal.

A sheet of 8 x 4 cells, 128 px each, as SourceArt/Map/T_Icons.png. Order: see ICONS at the bottom; the numbers are
used in DLStory.cpp (items and evidence) and DLMap.cpp (places).
"""
import os, struct, zlib
import numpy as np

C = 128
Y, X = np.mgrid[0:C, 0:C].astype(float)
X, Y = X + .5 - 64, Y + .5 - 64
INF = np.full((C, C), 1e9)


def circ(x, y, r): return np.hypot(X - x, Y - y) - r
def ring(x, y, r, w): return np.abs(np.hypot(X - x, Y - y) - r) - w / 2
def box(x0, y0, x1, y1, r=3):
    qx, qy = np.abs(X - (x0 + x1) / 2) - (x1 - x0) / 2 + r, np.abs(Y - (y0 + y1) / 2) - (y1 - y0) / 2 + r
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r
def line(x0, y0, x1, y1, w):
    dx, dy = x1 - x0, y1 - y0
    t = np.clip(((X - x0) * dx + (Y - y0) * dy) / (dx * dx + dy * dy), 0, 1)
    return np.hypot(X - x0 - t * dx, Y - y0 - t * dy) - w / 2
def poly(*p):
    d, s = INF.copy(), np.zeros((C, C), bool)
    for (ax, ay), (bx, by) in zip(p, p[1:] + p[:1]):
        d = np.minimum(d, line(ax, ay, bx, by, 0))
        if ay != by:
            s ^= ((ay > Y) != (by > Y)) & (X < (bx - ax) * (Y - ay) / (by - ay) + ax)
    return np.where(s, -d, d)
def U(*s): return np.minimum.reduce(s)
def cut(a, *b): return np.maximum.reduce([a] + [-q for q in b])


doc = cut(box(-30, -44, 30, 44), line(-18, -22, 18, -22, 5), line(-18, -6, 18, -6, 5), line(-18, 10, 18, 10, 5), line(-18, 26, 6, 26, 5))
ICONS = [
    # 0-7: satchel
    U(poly((-50, -26), (46, -26), (46, -6), (-6, -6), (-16, 36), (-42, 36), (-32, -6), (-50, -6)), ring(4, 2, 12, 5)),                                # pistol
    U(*[U(box(x - 8, -8, x + 8, 38, 2), poly((x - 8, -10), (x, -38), (x + 8, -10))) for x in (-24, 0, 24)]),                                       # rounds
    cut(circ(0, 0, 46), U(box(-9, -28, 9, 28), box(-28, -9, 28, 9))),                                                                              # dressing
    U(box(-32, -14, 18, 38, 8), ring(24, 8, 14, 8), line(-18, -26, -12, -44, 5), line(0, -26, 6, -44, 5)),                                         # coffee
    U(cut(box(-46, -22, 34, 22), circ(-6, 0, 13)), cut(box(-34, -34, 46, 10), box(-48, -26, 38, 24))),                                             # banknotes
    U(poly((-44, -16), (4, -16), (22, -30), (22, 30), (4, 16), (-44, 16)), line(32, -18, 48, -28, 5), line(34, 0, 52, 0, 5), line(32, 18, 48, 28, 5)),  # torch
    U(ring(-8, -8, 28, 9), line(14, 14, 42, 42, 14)),                                                                                              # lens
    U(box(-26, -8, 26, 36, 10), *[box(x - 6, -38, x + 6, 6, 6) for x in (-19, -6, 7, 20)], line(-28, 12, -42, -6, 11)),                             # hand
    # 8-15: evidence
    cut(U(poly((-26, -42), (26, -42), (18, 4), (-18, 4)), line(0, 4, 0, 36, 7), line(-20, 38, 20, 38, 7)), box(-17, -34, 17, -20, 1)),             # glass
    cut(box(-46, -30, 46, 30), line(-32, 8, 32, 8, 5), line(-32, 18, 32, 18, 5), line(-32, -12, 10, -12, 6)),                                      # card, ruled twice
    cut(box(-46, -30, 46, 30, 6), circ(-18, -4, 11), circ(18, -4, 11), box(-24, 16, 24, 24, 2)),                                                   # tape
    doc,
    cut(box(-40, -34, 40, 34), circ(-8, -4, 14), poly((-34, 28), (-8, 6), (34, 28))),                                                              # photo
    U(ring(-22, 0, 18, 9), line(-4, 0, 44, 0, 8), line(30, 0, 30, 16, 8), line(42, 0, 42, 14, 8)),                                                 # key
    cut(poly((0, -46), (36, -30), (30, 18), (0, 46), (-30, 18), (-36, -30)), circ(0, -4, 12)),                                                     # badge
    U(line(-34, 34, 22, -22, 9), line(22, -22, 40, -22, 9), line(22, -22, 22, -40, 9)),                                                            # tool
    # 16-31: places on the map
    U(poly((-46, 2), (0, -42), (46, 2)), cut(box(-32, 0, 32, 42), box(-9, 14, 9, 44))),                                                            # home
    U(cut(poly((-38, -12), (38, -12), (44, 42), (-44, 42)), INF), ring(0, -14, 18, 7)),                                                            # shop
    U(poly((-46, -18), (0, -46), (46, -18)), *[box(x - 7, -12, x + 7, 28, 1) for x in (-30, 0, 30)], box(-46, 32, 46, 44, 2)),                     # law
    cut(box(-42, -42, 42, 42), box(-32, -32, 32, -14, 1), box(-32, -6, -4, 30, 1), line(6, 0, 32, 0, 5), line(6, 14, 32, 14, 5), line(6, 28, 32, 28, 5)),  # press
    U(box(-14, -44, 14, 44), box(-44, -14, 44, 14)),                                                                                               # medic
    U(box(-5, -50, 5, 0, 1), box(-18, -38, 18, -29, 1), cut(poly((-30, 44), (-30, 8), (0, -18), (30, 8), (30, 44)), box(-8, 20, 8, 46))),          # church
    U(poly((-46, 42), (-46, -4), (-18, 12), (-18, -4), (10, 12), (10, -4), (46, 12), (46, 42)), box(22, -46, 38, 10, 1)),                          # works
    U(poly((-16, 44), (-10, -20), (10, -20), (16, 44)), box(-16, -40, 16, -24), line(26, -34, 48, -44, 6), line(26, -28, 50, -24, 6), line(-26, -34, -48, -44, 6), line(-26, -28, -50, -24, 6)),  # lighthouse
    U(circ(0, -16, 28), circ(-20, 2, 20), circ(20, 2, 20), box(-5, 8, 5, 46, 1)),                                                                  # park
    cut(U(box(-28, -44, 28, 26, 12), line(-22, 30, -34, 46, 7), line(22, 30, 34, 46, 7)), box(-18, -30, 18, -4), circ(-14, 12, 6), circ(14, 12, 6)),  # rail
    U(poly((-40, -38), (40, -38), (0, 4)), line(0, 0, 0, 36, 7), line(-22, 38, 22, 38, 7)),                                                         # bar
    cut(poly((-38, -36), (0, -48), (38, -36), (38, 4), (0, 48), (-38, 4)), box(-20, -16, 20, -8, 1), box(-20, 0, 20, 8, 1)),                           # police badge (a shield)
    U(line(-20, -42, -20, 42, 8), line(-32, -42, -32, -20, 6), line(-8, -42, -8, -20, 6), line(-32, -18, -8, -18, 6), line(22, -42, 22, 42, 8), poly((22, -44), (38, -28), (36, 2), (22, 2))),  # food
    U(ring(0, 0, 38, 7), line(-50, 0, -16, 0, 6), line(16, 0, 50, 0, 6), line(0, -50, 0, -16, 6), line(0, 16, 0, 50, 6), circ(0, 0, 6)),           # case
    cut(U(box(-46, -8, 46, 22, 8), poly((-28, -8), (-16, -30), (16, -30), (30, -8)), circ(-26, 24, 12), circ(26, 24, 12), box(-10, -42, 10, -30, 2)), circ(-26, 24, 5), circ(26, 24, 5), poly((-18, -10), (-12, -24), (-3, -24), (-3, -10)), poly((3, -10), (3, -24), (12, -24), (20, -10))),  # cab
    U(poly((0, 46), (-28, -4), (28, -4)), cut(circ(0, -14, 31), circ(0, -14, 12))),                                                                 # waypoint
]
assert len(ICONS) == 32
sheet = np.zeros((C * 4, C * 8, 4), np.uint8)
sheet[..., :3] = 255
for i, d in enumerate(ICONS):
    sheet[(i // 8) * C:(i // 8 + 1) * C, (i % 8) * C:(i % 8 + 1) * C, 3] = np.clip(0.5 - d, 0, 1) * 255
raw = b"".join(b"\0" + r.tobytes() for r in sheet)
chunk = lambda t, d: struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d))
out = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../SourceArt/Map/T_Icons.png")
open(out, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", C * 8, C * 4, 8, 6, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))
print("icons drawn")
