"""Fabric for the clothes: a wool twill weave and soft wrinkles, as tiling normal maps (numpy only).

  py make_fabric.py <work folder>      writes T_Weave_N.png and T_Folds_N.png there

import_people.py (or refit_fabric.py, for the assets already in the project) brings them in and builds
M_Coat and M_Cloth on them. Both maps tile: every pattern here repeats exactly across the edge.
"""
import struct, sys, zlib
import numpy as np

N = 512
RNG = np.random.default_rng(11)


def png(path, rgb):
    """8-bit RGB PNG, no imaging library needed."""
    h, w, _ = rgb.shape
    raw = b"".join(b"\0" + rgb[y].tobytes() for y in range(h))
    chunk = lambda k, d: struct.pack(">I", len(d)) + k + d + struct.pack(">I", zlib.crc32(k + d))
    open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                           + chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def tiling_noise(cells_x, cells_y):
    """Smooth random field that tiles: white noise with its high frequencies cut, in Fourier space."""
    f = np.fft.fft2(RNG.standard_normal((N, N)))
    ky, kx = np.meshgrid(np.fft.fftfreq(N) * N, np.fft.fftfreq(N) * N, indexing="ij")
    f *= np.exp(-((kx / cells_x) ** 2 + (ky / cells_y) ** 2))
    n = np.real(np.fft.ifft2(f))
    return (n - n.mean()) / n.std()


def normal_map(h, strength):
    """Height (tiling) to a tangent-space normal map, +Y up as Unreal expects after import."""
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * strength
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5 * strength
    n = np.stack([-dx, dy, np.ones_like(h)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return np.round((n * 0.5 + 0.5) * 255).astype(np.uint8)


def weave():
    """2/2 twill, 32 threads each way: each warp thread passes over two weft threads and under two, one step
    further along on the next, which draws the diagonal rib of a wool coat."""
    p = N // 32
    y, x = np.mgrid[0:N, 0:N]
    i, j = x // p, y // p                       # warp and weft thread
    u, v = (x % p + 0.5) / p, (y % p + 0.5) / p  # where in the cell
    warp_up = (i + j) % 4 < 2
    across = np.sin(np.pi * u) ** 0.7          # a round thread, seen side on
    along = np.sin(np.pi * v) ** 0.7
    lift = np.where(warp_up, across * (0.75 + 0.25 * along), along * (0.75 + 0.25 * across))
    jitter = (RNG.random(32)[i] + RNG.random(32)[j]) * 0.15  # no two threads quite alike
    fuzz = tiling_noise(90, 90) * 0.12
    return lift + jitter + fuzz


def folds():
    """Soft wrinkles: rounded ridges along the lines where a smooth field crosses zero, long and running
    down the way cloth hangs (the map's v runs down the body)."""
    a = tiling_noise(7, 2.5)
    b = tiling_noise(14, 5)
    return np.exp(-((a + 0.3 * b) ** 2) / 0.3) + 0.25 * b


if __name__ == "__main__":
    out = sys.argv[1].replace("\\", "/").rstrip("/") + "/"
    w, f = weave(), folds()
    # tiling check: the step across the edge is no bigger than steps inside
    for h in (w, f):
        inside = np.abs(np.diff(h, axis=1)).max()
        assert np.abs(h[:, 0] - h[:, -1]).max() <= inside + 1e-6, "map does not tile"
    png(out + "T_Weave_N.png", normal_map(w, 3.0))
    png(out + "T_Folds_N.png", normal_map(f, 6.0))
    print("wrote", out + "T_Weave_N.png", out + "T_Folds_N.png")
