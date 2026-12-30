"""Paints everything behind the ships into Content/Textures: the sky all the way round, the gas giant with its rings, and the moon.

The giant and the moon are traced from the player's side with the same sun as the ships, so their shadows fall the right way. They are
so far off that they never look any different, which is why pictures will do. Needs numpy, scipy and Pillow, and takes a few minutes.

    python Tools/make_sky.py            everything
    python Tools/make_sky.py Giant      only the ones whose names start with Giant
"""
import os
import sys

import numpy as np
from PIL import Image
from scipy import ndimage

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Content", "Textures")
unit = lambda v: np.asarray(v, float) / np.linalg.norm(v)

# These four are in Content/Tuning/World.ini as well. Change both.
SUN = unit((-0.25, -0.85, 0.40))
GIANT, GIANT_WIDE = unit((0.86, 0.44, -0.10)), 50.0       # where it is, and how many degrees the picture covers
MOON, MOON_WIDE = unit((0.90, -0.36, 0.20)), 6.0


def srgb(a):
    a = np.clip(a, 0, 1)
    return np.where(a <= 0.0031308, a * 12.92, 1.055 * a ** (1 / 2.4) - 0.055)


def linear(text):
    c = np.array([int(text[i:i + 2], 16) for i in (0, 2, 4)]) / 255.0
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def save(name, a):
    rng = np.random.default_rng(1)
    # A little noise hides the steps between one dark shade and the next.
    a = a * 255 + rng.uniform(-0.5, 0.5, a.shape[:2])[..., None] * (a > 0)
    Image.fromarray(np.clip(a + 0.5, 0, 255).astype(np.uint8), "RGBA" if a.shape[2] == 4 else "RGB").save(os.path.join(OUT, name + ".png"))
    print(name, a.shape, os.path.getsize(os.path.join(OUT, name + ".png")) // 1024, "KB", flush=True)


class Noise3:
    def __init__(self, seed, n=48):
        self.n = n
        self.grid = np.pad(np.random.default_rng(seed).normal(0, 0.62, (n, n, n)).astype(np.float32), 3, mode="wrap")

    def at(self, p, size):
        q = [np.mod(c / size, self.n) + 3 for c in p]
        return ndimage.map_coordinates(self.grid, q, order=2, mode="nearest", prefilter=False, output=np.float32)

    def fractal(self, p, size, octaves, gain=0.5, ridged=False):
        out, strong, total = 0, 1.0, 0
        for k in range(octaves):
            a = self.at([c + 7.7 * k for c in p], size / 2 ** k)
            out = out + strong * ((1 - 2.2 * np.abs(a)) if ridged else a)
            total += strong
            strong *= gain
        return out / total


def sky():
    high = 2048
    lat = (0.5 - (np.arange(high) + 0.5) / high) * np.pi
    lon = ((np.arange(high * 2) + 0.5) / high - 1) * np.pi
    lon, lat = np.meshgrid(lon.astype(np.float32), lat.astype(np.float32))
    x, y, z = np.cos(lat) * np.cos(lon), np.cos(lat) * np.sin(lon), np.sin(lat)
    p = [x, y, z]
    a, b, c = Noise3(1), Noise3(2), Noise3(3)
    # Everything is pushed about by something bigger, which is what makes clouds look torn and not speckled.
    warp = [a.fractal(p, 0.9, 4), b.fractal(p, 0.9, 4), c.fractal(p, 0.9, 4)]
    q = [i + 0.42 * w for i, w in zip(p, warp)]
    warp = [b.fractal(q, 0.35, 4), c.fractal(q, 0.35, 4), a.fractal(q, 0.35, 4)]
    q = [i + 0.12 * w for i, w in zip(q, warp)]
    across = unit((0.30, -0.42, 0.86))         # the band lies square to this
    off = x * across[0] + y * across[1] + z * across[2] + 0.16 * warp[0]
    band = np.exp(-(off / 0.34) ** 2)
    core = np.exp(-(off / 0.15) ** 2)
    toward = x * 0.86 + y * 0.44 + z * 0.10    # brightest behind the giant
    here = np.clip(0.50 + 0.50 * toward, 0.16, 1)
    cloud = np.clip(a.fractal(q, 0.55, 8, 0.58) * 2.6 + 0.40, 0, 1.8) ** 1.3
    thread = np.clip(b.fractal(q, 0.42, 8, 0.60, True) * 1.25, 0, 1.3) ** 3.4
    dust = np.clip(c.fractal(q, 0.42, 8, 0.62) * 4.2 + 0.18, 0, 1)
    ember = np.clip(b.fractal([i + 3 for i in q], 0.8, 7, 0.55) * 3.0 + 0.42, 0, 1) ** 1.3
    out = np.zeros((*x.shape, 3), np.float32)
    add = lambda colour, much: out.__iadd__(np.asarray(colour, np.float32) * much[..., None])
    add((0.0010, 0.0017, 0.0038), np.ones_like(x))
    add((0.010, 0.040, 0.058), band * cloud * here * 1.0)
    add((0.050, 0.150, 0.165), band * thread * cloud * here * 1.35 * (1 - 0.55 * ember))
    add((0.300, 0.085, 0.024), core * ember * cloud * here ** 1.4 * 1.0)
    add((0.420, 0.230, 0.110), core * thread * ember * cloud * here ** 1.6 * 2.6)
    add((0.060, 0.016, 0.050), np.exp(-((off - 0.42) / 0.25) ** 2) * cloud * here * 0.42)
    # Dark lanes in front of the light
    lane = np.clip(dust * 1.3 - 0.15, 0, 1) * np.exp(-((off + 0.03) / 0.26) ** 2)
    out *= (1 - 0.90 * lane)[..., None] ** np.array([0.82, 1.0, 1.12], np.float32)
    # Stars too small to be drawn one by one
    rng = np.random.default_rng(4)
    for count, power in ((160000, 0.020), (30000, 0.055)):
        u, v = rng.uniform(-1, 1, count), rng.uniform(-np.pi, np.pi, count)
        d = [np.sqrt(1 - u * u) * np.cos(v), np.sqrt(1 - u * u) * np.sin(v), u]
        o = d[0] * across[0] + d[1] * across[1] + d[2] * across[2]
        keep = rng.random(count) < 0.18 + 0.82 * np.exp(-(o / 0.30) ** 2)
        i = np.clip(((0.5 - np.arcsin(u) / np.pi) * high).astype(int), 0, high - 1)[keep]
        j = ((v / np.pi + 1) * high).astype(int)[keep] % (high * 2)
        warm = rng.random(keep.sum())[:, None]
        out[i, j] += (np.array([1.0, 0.82, 0.62]) * warm + np.array([0.62, 0.80, 1.0]) * (1 - warm)) * (power * rng.uniform(0.2, 1.0, keep.sum()) * (1 - 0.8 * lane[i, j]))[:, None]
    # Stored half as bright again, because the darkest shades are the ones a picture is worst at. World.ini undoes it.
    save("Sky", srgb(out * 1.5))


def bands():
    """The giant's clouds, spread out flat: they are stirred by winds that blow opposite ways."""
    high = 1536
    wide = high * 2
    rng = np.random.default_rng(12)
    lat = (0.5 - (np.arange(high) + 0.5) / high) * np.pi
    s = np.sin(lat)
    stops = [(-1.0, "4d5a66"), (-0.86, "6d7478"), (-0.74, "a08c72"), (-0.62, "d8c39a"), (-0.52, "a9683c"), (-0.43, "e2cfa6"), (-0.33, "c98f58"), (-0.25, "8f4e2c"), (-0.16, "d9b583"), (-0.07, "f0e2c0"), (0.03, "e9d3a6"),
             (0.10, "b06a3a"), (0.17, "7c3f26"), (0.25, "c78f5e"), (0.34, "ead9b2"), (0.45, "d0a26c"), (0.53, "9a6a48"), (0.63, "c7b28e"), (0.75, "8a8578"), (0.87, "5e6a72"), (1.0, "46525e")]
    colour = np.stack([np.interp(s, [a for a, _ in stops], [linear(c)[k] for _, c in stops]) for k in range(3)], -1)
    fine = ndimage.gaussian_filter1d(rng.normal(size=high), 5) * 3.0 + ndimage.gaussian_filter1d(rng.normal(size=high), 1.6)
    colour = colour * (1 + 0.10 * fine)[:, None]
    # Follows each point back to where the wind brought it from
    lon2, lat2 = np.meshgrid(np.arange(wide) / wide * 2 * np.pi, lat)
    ball = [np.cos(lat2) * np.cos(lon2), np.cos(lat2) * np.sin(lon2), np.sin(lat2)]
    n1, n2 = Noise3(21), Noise3(22)
    stream = 0.62 * n1.fractal(ball, 0.16, 3, 0.55) + 0.38 * n2.fractal(ball, 0.05, 3, 0.6)
    edge = np.abs(np.gradient(ndimage.gaussian_filter1d(colour.sum(-1), 6)))
    edge = ndimage.gaussian_filter1d(edge / edge.max(), 14)
    stream *= (0.35 + 1.6 * edge)[:, None] * np.cos(lat)[:, None]
    storms = [(1.9, -0.36, 0.17, 0.085, 1.0), (2.45, -0.40, 0.05, 0.03, 0.6), (3.0, 0.40, 0.07, 0.04, -0.7), (0.9, 0.30, 0.05, 0.03, 0.6), (1.45, -0.62, 0.05, 0.035, 0.5), (4.2, 0.12, 0.09, 0.04, 0.6), (1.2, 0.02, 0.045, 0.02, -0.5)]
    for a, b, w, h, k in storms:
        d = ((np.mod(lon2 - a + np.pi, 2 * np.pi) - np.pi) / w) ** 2 + ((lat2 - b) / h) ** 2
        stream += k * 0.62 * np.exp(-d * 0.9)
    gy, gx = np.gradient(stream)
    u, v = -gy * 105, gx * 105
    jet = np.sin(s * 21) * 1.6
    i, j = np.meshgrid(np.arange(high, dtype=np.float32), np.arange(wide, dtype=np.float32), indexing="ij")
    at = np.stack([i, j])
    pad = lambda a: np.pad(a.astype(np.float32), ((0, 0), (0, 1)), mode="wrap")
    u, v = pad(u + jet[:, None]), pad(v)
    for _ in range(46):
        q = [np.clip(at[0], 0, high - 1), np.mod(at[1], wide)]
        du = ndimage.map_coordinates(u, q, order=1, mode="nearest")
        dv = ndimage.map_coordinates(v, q, order=1, mode="nearest")
        at = at - 0.9 * np.stack([dv, du])
    y, x = np.clip(at[0], 0, high - 1), np.mod(at[1], wide)
    out = np.stack([np.interp(y, np.arange(high), colour[:, k]) for k in range(3)], -1)
    # Streaky detail carried along with it
    lo, la = x / wide * 2 * np.pi, (0.5 - y / high) * np.pi
    there = [np.cos(la) * np.cos(lo), np.cos(la) * np.sin(lo), np.sin(la) * 5.0]
    streak = n1.fractal(there, 0.20, 5, 0.6)
    out *= (1 + 0.20 * streak)[..., None]
    a, b, w, h, _ = storms[0]
    d = ((np.mod(lon2 - a + np.pi, 2 * np.pi) - np.pi) / w) ** 2 + ((lat2 - b) / h) ** 2
    spot = np.exp(-(d * 0.75) ** 1.5)[..., None]
    out = out * (1 - 0.62 * spot) + linear("b5532c") * (1 + 0.25 * np.sin(np.sqrt(d) * 11 + streak * 3))[..., None] * 0.62 * spot
    return np.clip(out, 0, 1)


def frame(way):
    """Right and up, for somebody looking that way."""
    right = unit(np.cross((0, 0, 1), way))
    return right, np.cross(way, right)


def giant():
    size, twice = 3072, 1
    cloud = bands()
    right, up = frame(GIANT)
    reach = np.tan(np.radians(GIANT_WIDE / 2))
    ball = 0.375 * reach                     # how big it is, one away
    centre = GIANT
    pole = unit(up * 0.90 + right * 0.30 - GIANT * 0.26)
    e1 = unit(np.cross(pole, GIANT))
    e2 = np.cross(pole, e1)
    rng = np.random.default_rng(31)
    # The rings, from the inside out
    n = 4096
    r = np.linspace(1.28, 2.42, n)
    ripple = sum(ndimage.gaussian_filter1d(rng.normal(size=n), w) * np.sqrt(w) * k for w, k in ((2, 0.35), (7, 0.55), (24, 0.6), (80, 0.7)))
    thick = np.interp(r, [1.28, 1.32, 1.52, 1.56, 1.95, 1.985, 1.99, 2.045, 2.05, 2.28, 2.30, 2.31, 2.40, 2.42], [0, 0.10, 0.22, 0.75, 0.88, 0.85, 0.05, 0.05, 0.62, 0.50, 0.04, 0.22, 0.12, 0])
    thick = np.clip(thick * (1 + 0.30 * ripple), 0, 0.97)
    thick *= 1 - 0.9 * np.exp(-((r - 2.17) / 0.006) ** 2) - 0.6 * np.exp(-((r - 1.72) / 0.004) ** 2)
    tint = np.stack([np.interp(r, [1.28, 1.55, 1.8, 2.0, 2.2, 2.42], [linear(c)[k] for c in ("6f6a66", "b9a68a", "e0cfae", "c9b190", "a89a8c", "8a8a90")]) for k in range(3)], -1) * (1 + 0.16 * ripple)[:, None]
    look = lambda table, at: np.interp(at, r, table, left=0, right=0)
    out = np.zeros((size, size, 4), np.float32)
    for top in range(0, size, 256):
        rows = np.arange(top, min(size, top + 256))
        py, px = np.meshgrid((0.5 - (rows + 0.5) / size) * 2 * reach, ((np.arange(size) + 0.5) / size - 0.5) * 2 * reach, indexing="ij")
        ray = GIANT + right * px[..., None] + up * py[..., None]
        ray /= np.linalg.norm(ray, axis=-1, keepdims=True)
        b = ray @ centre
        near2 = 1 - b * b                    # how close the ray goes to its middle, squared
        # Its edge is spread over a pixel, so that it is smooth
        miss = (ball - np.sqrt(np.maximum(near2, 0))) / (2 * reach / size)
        cover = np.clip(miss + 0.5, 0, 1)
        t = b - np.sqrt(np.maximum(ball * ball - near2, 0))
        hit = ray * t[..., None]
        nor = (hit - centre) / ball
        nor /= np.maximum(np.linalg.norm(nor, axis=-1, keepdims=True), 1e-9)
        la = np.arcsin(np.clip(nor @ pole, -1, 1))
        lo = np.mod(np.arctan2(nor @ e2, nor @ e1) + 2.75, 2 * np.pi)
        at = [np.clip((0.5 - la / np.pi) * cloud.shape[0] - 0.5, 0, cloud.shape[0] - 1), lo / (2 * np.pi) * cloud.shape[1] - 0.5]
        skin = np.stack([ndimage.map_coordinates(cloud[..., k], at, order=1, mode="grid-wrap") for k in range(3)], -1)
        sun = nor @ SUN
        # Shadow of the rings on it
        s = -(nor @ pole) / (SUN @ pole)
        where = np.linalg.norm(nor + SUN * s[..., None], axis=-1)
        shadow = np.where(s > 0, 1 - 0.86 * look(ndimage.gaussian_filter1d(thick, 14), where), 1.0)
        day = np.clip((sun + 0.05) / 1.05, 0, 1) ** 0.85
        warm = np.exp(-((sun - 0.03) / 0.10) ** 2)[..., None] * np.array([0.40, 0.12, 0.03])
        face = np.clip(-(nor * ray).sum(-1), 0, 1)
        rim = (1 - face) ** 3.2
        body = skin * (day * shadow * (0.62 + 0.38 * face ** 0.55))[..., None] * 1.05 + skin * warm * (0.8 * shadow)[..., None]
        body += np.array([0.42, 0.52, 0.60]) * (rim * np.clip(sun + 0.18, 0, 1) * 0.55)[..., None]
        body += skin * np.array([0.006, 0.010, 0.013])
        # Air just past the edge
        over = np.clip(-miss * (2 * reach / size) / ball, 0, 1)
        side = np.clip(((ray * b[..., None] - centre) / np.maximum(np.sqrt(near2), 1e-9)[..., None]) @ SUN + 0.22, 0, 1)
        haze = np.exp(-over / 0.010) * side * 0.60 + np.exp(-over / 0.045) * side * 0.10
        # The rings
        d = ray @ pole
        tr = (centre @ pole) / np.where(np.abs(d) < 1e-9, 1e-9, d)
        spot = (ray * tr[..., None] - centre) / ball
        far = np.linalg.norm(spot, axis=-1)
        ice = np.where(tr > 0, look(thick, far), 0)
        along = spot @ SUN
        dark = (along < 0) & (np.linalg.norm(spot - SUN * along[..., None], axis=-1) < 1)
        soft = np.clip((np.linalg.norm(spot - SUN * along[..., None], axis=-1) - 0.985) / 0.03, 0, 1)
        lit = np.where(along < 0, soft, 1.0) * 0.985 + 0.015
        shine = np.stack([look(tint[:, k], far) for k in range(3)], -1) * (lit * 0.80)[..., None]
        ahead = tr < t
        # Put together from the back: rings behind, the planet, its air, then rings in front
        col = shine * ice[..., None]
        alpha = ice.copy()
        behind = np.where(ahead, 0.0, 1.0)
        c1, a1 = col * behind[..., None], alpha * behind
        c1, a1 = c1 * (1 - cover)[..., None] + body * cover[..., None], a1 * (1 - cover) + cover
        glow = np.array([0.36, 0.50, 0.60]) * (haze * (1 - cover))[..., None]
        c1, a1 = c1 + glow, np.maximum(a1, haze * (1 - cover))
        front = alpha * (1 - behind)
        c1, a1 = c1 * (1 - front)[..., None] + col * (1 - behind)[..., None], a1 * (1 - front) + front
        out[rows, :, :3] = c1 / np.maximum(a1, 1e-4)[..., None]
        out[rows, :, 3] = np.clip(a1, 0, 1)
    out[..., :3] = srgb(out[..., :3])
    # Colour carries on past the edge, so that smaller copies have no dark line there
    save("Giant", out)


def moon():
    size = 1024
    right, up = frame(MOON)
    way = [right, up, -MOON]
    py, px = np.meshgrid((0.5 - (np.arange(size) + 0.5) / size) * 2, ((np.arange(size) + 0.5) / size - 0.5) * 2, indexing="ij")
    ball = 0.80
    r = np.hypot(px, py) / ball
    cover = np.clip((1 - r) * ball * size / 2 + 0.5, 0, 1)
    k = np.sqrt(np.clip(1 - r * r, 0, 1))
    q = np.stack([px / ball, py / ball, k], -1)
    q /= np.maximum(np.linalg.norm(q, axis=-1, keepdims=True), 1e-9)
    p = [q[..., i] for i in range(3)]
    n = Noise3(51)
    height = 0.05 * n.fractal(p, 0.30, 7, 0.55)
    tone = np.ones_like(px)
    rng = np.random.default_rng(6)
    for _ in range(620):
        c = unit(rng.normal(size=3))
        c[2] = abs(c[2])
        w = 0.012 * rng.pareto(1.9) + 0.012
        w = min(w, 0.24)
        d = np.arccos(np.clip(q @ c, -1, 1)) / w
        bowl = np.where(d < 1, (d * d - 1) * 0.30, 0) + 0.13 * np.exp(-((d - 1.02) / 0.16) ** 2)
        height += bowl * w * 0.62
        if rng.random() < 0.05:
            tone += 0.30 * np.exp(-d / 1.6) * (d > 0.8)
    gy, gx = np.gradient(height, 2 / size / ball)
    bump = q - (np.stack([gx, -gy, np.zeros_like(gx)], -1)) * 1.0
    bump /= np.linalg.norm(bump, axis=-1, keepdims=True)
    sun = np.array([SUN @ a for a in way])
    day = np.clip(bump @ sun, 0, 1) * np.clip((q @ sun) * 9 + 0.35, 0, 1)
    sea = np.clip(n.fractal([a + 4 for a in p], 0.7, 6, 0.55) * 2.6 + 0.35, 0, 1)[..., None]
    skin = linear("a9a39a") * sea + linear("6d6a68") * (1 - sea)
    col = skin * (tone * (1 + 0.25 * n.fractal(p, 0.10, 5, 0.6)))[..., None] * (day * 1.15 + 0.012)[..., None]
    save("Moon", np.concatenate([srgb(col), cover[..., None]], -1))


ALL = {"Sky": sky, "Giant": giant, "Moon": moon}

if __name__ == "__main__":
    for name, make in ALL.items():
        if len(sys.argv) < 2 or name.startswith(tuple(sys.argv[1:])):
            make()
