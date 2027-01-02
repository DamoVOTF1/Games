"""Paints everything behind the ships into Content/Textures: the Milky Way all the way round, Saturn with its rings, Titan, and Deianira.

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
# The one that people live on, in the fourth mission, and the sun there. They are in [Light Mu] and [Sky Mu]
HOME, HOME_SUN = unit((0.70, 0.54, -0.46)), unit((0.45, -0.80, 0.40))
# The middle of the galaxy, and its north. The stars in World/SpaceWorld.cpp are turned by the same two, so the band runs through them
CORE = unit((0.90, -0.10, 0.34))
NORTH = unit(np.array((-0.10, 0.62, 0.70)) - CORE * (CORE @ np.array((-0.10, 0.62, 0.70))))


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
    path = os.path.join(OUT, name + ".jpg")
    a = np.clip(a + 0.5, 0, 255).astype(np.uint8)
    Image.fromarray(a[..., :3], "RGB").save(path, quality=94, subsampling=0, optimize=True)
    if a.shape[2] == 4:
        # How much of it is there. The game puts the two together again
        Image.fromarray(a[..., 3], "L").save(os.path.join(OUT, name + "_A.png"), optimize=True)
    print(name, a.shape, os.path.getsize(path) // 1024, "KB", flush=True)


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
    """The Milky Way, as it is from anywhere near the Sun: the bright bulge in the middle, and dust all along it."""
    high = 2048
    lat = (0.5 - (np.arange(high) + 0.5) / high) * np.pi
    lon = ((np.arange(high * 2) + 0.5) / high - 1) * np.pi
    lon, lat = np.meshgrid(lon.astype(np.float32), lat.astype(np.float32))
    here = np.stack([np.cos(lat) * np.cos(lon), np.cos(lat) * np.sin(lon), np.sin(lat)], -1).astype(np.float32)
    # Seen from inside, the galaxy's longitude grows to the left
    left = -np.cross(NORTH, CORE)
    p = [here @ CORE.astype(np.float32), here @ left.astype(np.float32), here @ NORTH.astype(np.float32)]
    b = np.arcsin(np.clip(p[2], -1, 1))
    l = np.arctan2(p[1], p[0])
    n1, n2, n3 = Noise3(1), Noise3(2), Noise3(3)
    warp = [n1.fractal(p, 0.5, 5), n2.fractal(p, 0.5, 5), n3.fractal(p, 0.5, 5)]
    q = [i + 0.10 * w for i, w in zip(p, warp)]
    b2 = b + 0.035 * warp[0]
    # Dim away from the middle, and thinner
    toward = np.cos(l / 2) ** 2
    thin = np.exp(-np.abs(b2) / (0.075 + 0.075 * toward)) * (0.20 + 0.80 * toward ** 2.2)
    wide = np.exp(-np.abs(b2) / 0.33) * (0.35 + 0.65 * toward)
    bulge = np.exp(-(np.abs(l / 0.36) ** 2 + np.abs(b2 / 0.17) ** 2) ** 0.75)
    cloud = np.clip(1.0 + 1.9 * n1.fractal(q, 0.26, 7, 0.58), 0.12, 3.0)
    # The great rift, which splits it down the middle from the core to a third of the way round
    long = [q[0], q[1], q[2] * 2.3]
    dust = 0.62 * n2.fractal(long, 0.34, 8, 0.60) + 0.38 * n3.fractal(long, 0.12, 7, 0.62, True) - 0.10
    rift = np.exp(-((b2 + 0.05 * warp[2] - 0.030 * np.sin(l * 3.0 + 0.6)) / (0.045 + 0.030 * toward)) ** 2)
    deep = np.clip(dust * 5.5 + 0.55, 0, 1) * rift + np.clip(dust * 4.5 - 0.30, 0, 1) * np.exp(-np.abs(b2) / 0.13) * 0.9
    lane = np.clip(deep, 0, 1) * (0.55 + 0.45 * toward)
    out = np.zeros((*b.shape, 3), np.float32)
    add = lambda colour, much: out.__iadd__(np.asarray(colour, np.float32) * much[..., None])
    add((0.0013, 0.0015, 0.0020), np.ones_like(b))
    add((0.0075, 0.0080, 0.0098), wide)
    add((0.170, 0.150, 0.136), thin * cloud ** 1.3)
    add((0.360, 0.262, 0.165), bulge * (0.55 + 0.45 * cloud))
    out *= np.exp(-lane[..., None] * np.array([1.9, 2.4, 3.1], np.float32))
    # A few places where new stars light up the gas round them: longitude, latitude, how wide, how bright
    for a, c, w, k in ((6, -1.2, 1.1, 1.0), (15, -0.7, 0.8, 0.8), (17, 0.8, 0.9, 0.6), (-8, 0.6, 1.0, 0.5), (-72, -0.6, 1.9, 0.9), (85, 0.5, 2.2, 0.55), (-151, -19.4, 1.0, 0.9), (-154, -16, 1.4, 0.3), (134, 1, 1.8, 0.45), (-25, 1.0, 0.9, 0.5), (110, 4, 1.6, 0.4)):
        a, c, w = np.radians([a, c, w])
        d = np.sqrt((np.mod(l - a + np.pi, 2 * np.pi) - np.pi) ** 2 * np.cos(c) ** 2 + (b - c) ** 2) / w
        patch = np.exp(-(d * (1 + 0.8 * warp[1])) ** 2 * 1.1) * np.clip(0.7 + 2.2 * n3.fractal(q, 0.03, 4, 0.6), 0, 2)
        add((0.140, 0.036, 0.048), patch * k * 0.45)
    # The two small galaxies that go round ours
    for a, c, w, k in ((-79.5, -32.9, 2.6, 1.0), (-57.2, -44.3, 1.4, 0.7)):
        a, c, w = np.radians([a, c, w])
        d = ((np.mod(l - a + np.pi, 2 * np.pi) - np.pi) * np.cos(c) * 0.75) ** 2 + (b - c) ** 2
        add((0.036, 0.038, 0.044), np.exp(-d / w ** 2) * np.clip(1 + 2.0 * n1.fractal(q, 0.05, 5, 0.6), 0.1, 3) * k)
    # Stars too small to be drawn one by one. The brighter ones are real, and SpaceWorld puts them there
    rng = np.random.default_rng(4)
    for count, power in ((900000, 0.045), (120000, 0.11)):
        u, v = rng.uniform(-1, 1, count), rng.uniform(-np.pi, np.pi, count)
        i = np.clip(((0.5 - np.arcsin(u) / np.pi) * high).astype(int), 0, high - 1)
        j = ((v / np.pi + 1) * high).astype(int) % (high * 2)
        keep = rng.random(count) < 0.08 + 0.35 * wide[i, j] + 0.7 * thin[i, j]
        i, j = i[keep], j[keep]
        warm = rng.random(keep.sum())[:, None]
        out[i, j] += (np.array([1.0, 0.80, 0.58]) * warm + np.array([0.66, 0.80, 1.0]) * (1 - warm)) * (power * rng.uniform(0.15, 1.0, keep.sum()) * (1 - 0.85 * lane[i, j]))[:, None]
    # Stored half as bright again, because the darkest shades are the ones a picture is worst at. World.ini undoes it.
    save("Sky", srgb(out * 1.5))


def bands():
    """Saturn's clouds, spread out flat: soft bands under a haze, and hardly a storm to be seen."""
    high = 1536
    wide = high * 2
    rng = np.random.default_rng(12)
    lat = (0.5 - (np.arange(high) + 0.5) / high) * np.pi
    s = np.sin(lat)
    stops = [(-1.0, "8f8468"), (-0.92, "a5946f"), (-0.82, "b9a57c"), (-0.70, "cdb488"), (-0.60, "c0a274"), (-0.50, "d9c092"), (-0.40, "cba974"), (-0.30, "dfc493"), (-0.20, "d2ae78"), (-0.12, "e6cd9c"), (0.0, "efdcb0"),
             (0.10, "ead09e"), (0.18, "d3ad76"), (0.27, "dcbf8c"), (0.38, "c9a673"), (0.48, "d8bd8c"), (0.58, "bd9f73"), (0.70, "c4ab80"), (0.80, "a99a78"), (0.90, "8e8f80"), (1.0, "6f7f82")]
    colour = np.stack([np.interp(s, [a for a, _ in stops], [linear(c)[k] for _, c in stops]) for k in range(3)], -1)
    fine = ndimage.gaussian_filter1d(rng.normal(size=high), 9) * 3.2 + ndimage.gaussian_filter1d(rng.normal(size=high), 3) * 0.8 + ndimage.gaussian_filter1d(rng.normal(size=high), 30) * 4
    colour = colour * (1 + 0.055 * fine)[:, None] ** np.array([0.8, 1.0, 1.35])
    lon2, lat2 = np.meshgrid(np.arange(wide) / wide * 2 * np.pi, lat)
    ball = [np.cos(lat2) * np.cos(lon2), np.cos(lat2) * np.sin(lon2), np.sin(lat2) * 9.0]
    n1, n2 = Noise3(21), Noise3(22)
    streak = n1.fractal(ball, 0.42, 5, 0.55)
    curl = n2.fractal([ball[0], ball[1], ball[2] / 3], 0.09, 4, 0.55)
    at = np.arange(high)[:, None] + 7.0 * curl * np.cos(lat)[:, None]
    out = np.stack([np.interp(at, np.arange(high), colour[:, k]) for k in range(3)], -1)
    out *= (1 + 0.045 * streak + 0.02 * curl)[..., None]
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
    pole = unit(up * 0.88 + right * 0.34 - GIANT * 0.33)
    flat = 1 / 0.902                         # it is wider than it is tall
    e1 = unit(np.cross(pole, GIANT))
    e2 = np.cross(pole, e1)
    rng = np.random.default_rng(31)
    # The rings, from the inside out, where they really are: D, C, B, the Cassini division, A with its two gaps, and F
    n = 8192
    r = np.linspace(1.10, 2.36, n)
    ripple = sum(ndimage.gaussian_filter1d(rng.normal(size=n), w) * np.sqrt(w) * k for w, k in ((3, 0.30), (9, 0.50), (30, 0.6), (110, 0.7)))
    thick = np.interp(r, [1.11, 1.236, 1.239, 1.40, 1.522, 1.527, 1.60, 1.66, 1.80, 1.945, 1.951, 1.957, 2.020, 2.027, 2.05, 2.16, 2.266, 2.270, 2.36], [0.0, 0.025, 0.09, 0.15, 0.24, 0.74, 0.80, 0.90, 0.96, 0.93, 0.10, 0.07, 0.13, 0.62, 0.60, 0.52, 0.56, 0.0, 0.0])
    thick = np.clip(thick * (1 + np.interp(r, [1.2, 1.5, 1.55, 1.95, 2.0, 2.27], [0.55, 0.45, 0.13, 0.10, 0.6, 0.10]) * ripple), 0, 0.98)
    thick *= 1 - 0.95 * np.exp(-((r - 2.214) / 0.0032) ** 2) - 0.8 * np.exp(-((r - 2.2645) / 0.0014) ** 2) - 0.9 * np.exp(-((r - 1.290) / 0.003) ** 2) - 0.8 * np.exp(-((r - 1.4525) / 0.003) ** 2)
    thick += 0.30 * np.exp(-((r - 2.326) / 0.0022) ** 2)
    tint = np.stack([np.interp(r, [1.1, 1.24, 1.5, 1.54, 1.72, 1.94, 1.99, 2.04, 2.2, 2.34], [linear(c)[k] for c in ("6a655e", "77706a", "8d8274", "c9b38f", "e6d5b4", "dfcba6", "8f877c", "c2b49c", "b5aa98", "a9a6a0")]) for k in range(3)], -1) * (1 + 0.10 * ripple)[:, None]
    look = lambda table, at: np.interp(at, r, table, left=0, right=0)
    out = np.zeros((size, size, 4), np.float32)
    for top in range(0, size, 256):
        rows = np.arange(top, min(size, top + 256))
        py, px = np.meshgrid((0.5 - (rows + 0.5) / size) * 2 * reach, ((np.arange(size) + 0.5) / size - 0.5) * 2 * reach, indexing="ij")
        ray = GIANT + right * px[..., None] + up * py[..., None]
        ray /= np.linalg.norm(ray, axis=-1, keepdims=True)
        # In a space that is stretched along its axis it is round
        tall = lambda v: v + (v @ pole)[..., None] * pole * (flat - 1)
        ray2 = tall(ray)
        size2 = np.linalg.norm(ray2, axis=-1)
        ray2 /= size2[..., None]
        middle = tall(centre)
        b = ray2 @ middle
        near2 = np.maximum(middle @ middle - b * b, 0)      # how close the ray goes to its middle, squared
        # Its edge is spread over a pixel, so that it is smooth
        miss = (ball - np.sqrt(near2)) / (2 * reach / size)
        cover = np.clip(miss + 0.5, 0, 1)
        t = (b - np.sqrt(np.maximum(ball * ball - near2, 0))) / size2
        hit = ray * t[..., None]
        on = (hit - centre) / ball
        nor = tall(tall(on))
        nor /= np.maximum(np.linalg.norm(nor, axis=-1, keepdims=True), 1e-9)
        la = np.arcsin(np.clip(nor @ pole, -1, 1))
        lo = np.mod(np.arctan2(nor @ e2, nor @ e1) + 2.75, 2 * np.pi)
        at = [np.clip((0.5 - la / np.pi) * cloud.shape[0] - 0.5, 0, cloud.shape[0] - 1), lo / (2 * np.pi) * cloud.shape[1] - 0.5]
        skin = np.stack([ndimage.map_coordinates(cloud[..., k], at, order=1, mode="grid-wrap") for k in range(3)], -1)
        sun = nor @ SUN
        # Shadow of the rings on it
        s = -(on @ pole) / (SUN @ pole)
        where = np.linalg.norm(on + SUN * s[..., None], axis=-1)
        shadow = np.where(s > 0, 1 - 0.93 * look(ndimage.gaussian_filter1d(thick, 10), where), 1.0)
        day = np.clip((sun + 0.05) / 1.05, 0, 1) ** 0.85
        warm = np.exp(-((sun - 0.03) / 0.10) ** 2)[..., None] * np.array([0.22, 0.10, 0.03])
        face = np.clip(-(nor * ray).sum(-1), 0, 1)
        rim = (1 - face) ** 3.2
        body = skin * (day * shadow * (0.62 + 0.38 * face ** 0.55))[..., None] * 1.05 + skin * warm * (0.8 * shadow)[..., None]
        body += np.array([0.62, 0.54, 0.40]) * (rim * np.clip(sun + 0.12, 0, 1) * 0.30)[..., None]
        # The night side is lit by the rings
        body += skin * np.array([0.020, 0.018, 0.014]) * (1 - np.clip(sun * 4, 0, 1))[..., None]
        # Air just past the edge
        over = np.clip(-miss * (2 * reach / size) / ball, 0, 1)
        side = np.clip(((ray2 * b[..., None] - middle) / np.maximum(np.sqrt(near2), 1e-9)[..., None]) @ SUN + 0.16, 0, 1)
        haze = np.exp(-over / 0.006) * side * 0.45
        # The rings
        d = ray @ pole
        tr = (centre @ pole) / np.where(np.abs(d) < 1e-9, 1e-9, d)
        spot = (ray * tr[..., None] - centre) / ball
        far = np.linalg.norm(spot, axis=-1)
        ice = np.where(tr > 0, look(thick, far), 0)
        along = spot @ SUN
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
        glow = np.array([0.50, 0.42, 0.30]) * (haze * (1 - cover))[..., None]
        c1, a1 = c1 + glow, np.maximum(a1, haze * (1 - cover))
        front = alpha * (1 - behind)
        c1, a1 = c1 * (1 - front)[..., None] + col * (1 - behind)[..., None], a1 * (1 - front) + front
        out[rows, :, :3] = c1 / np.maximum(a1, 1e-4)[..., None]
        out[rows, :, 3] = np.clip(a1, 0, 1)
    out[..., :3] = srgb(out[..., :3])
    # Colour carries on past the edge, so that smaller copies have no dark line there
    save("Giant", out)


def moon():
    """Titan: nothing to see but haze, and a thin blue layer of it standing off the edge."""
    size = 1024
    right, up = frame(MOON)
    way = [right, up, -MOON]
    py, px = np.meshgrid((0.5 - (np.arange(size) + 0.5) / size) * 2, ((np.arange(size) + 0.5) / size - 0.5) * 2, indexing="ij")
    ball = 0.80
    r = np.hypot(px, py) / ball
    k = np.sqrt(np.clip(1 - r * r, 0, 1))
    q = np.stack([px / ball, py / ball, k], -1)
    q /= np.maximum(np.linalg.norm(q, axis=-1, keepdims=True), 1e-9)
    sun = np.array([SUN @ a for a in way])
    light = q @ sun
    n = Noise3(51)
    p = [q[..., 0], q[..., 1] * 3.5, q[..., 2]]
    tone = 1 + 0.05 * n.fractal(p, 0.55, 5, 0.5) - 0.16 * np.clip((q[..., 1] - 0.62) * 4, 0, 1)
    # Thick air carries the light a long way round into the night
    day = np.clip((light + 0.22) / 1.22, 0, 1) ** 1.25
    skin = linear("d9943f") * (1 - 0.35 * r[..., None] ** 3) + linear("b8682a") * 0.35 * np.clip(r, 0, 1)[..., None] ** 3
    col = skin * (tone * day * 1.05)[..., None]
    out = np.clip(r - 1, 0, 1)
    soft = np.exp(-out / 0.018)
    shell = np.exp(-((r - 1.045) / 0.010) ** 2) * 0.55
    ring = np.clip((np.stack([px, py], -1) @ sun[:2]) / np.maximum(np.hypot(px, py), 1e-9) * np.linalg.norm(sun[:2]) + 0.45, 0, 1)
    a = np.where(r < 1, 1.0, np.clip(soft * (0.15 + ring), 0, 1) * 0.8)
    blue = linear("6f8fd8")
    alpha = np.maximum(a, shell * ring * (r > 1))
    col = np.where((r > 1)[..., None], (col * a[..., None] + blue * (shell * ring)[..., None] * 0.6) / np.maximum(alpha, 1e-3)[..., None], col + blue * (np.clip(r - 0.97, 0, 1) * 6 * ring)[..., None] * 0.4)
    save("Moon", np.concatenate([srgb(col), alpha[..., None]], -1))


def home():
    """Deianira: seas, weather, ice, and towns that can be seen from up here once it is dark."""
    size = 2048
    right, up = frame(HOME)
    way = [right, up, -HOME]
    py, px = np.meshgrid((0.5 - (np.arange(size) + 0.5) / size) * 2, ((np.arange(size) + 0.5) / size - 0.5) * 2, indexing="ij")
    ball = 0.90
    r = np.hypot(px, py) / ball
    k = np.sqrt(np.clip(1 - r * r, 0, 1))
    q = np.stack([px / ball, py / ball, k], -1)
    q /= np.maximum(np.linalg.norm(q, axis=-1, keepdims=True), 1e-9)
    sun = np.array([HOME_SUN @ a for a in way])
    light = q @ sun
    pole = unit((0.34, 0.90, 0.27))
    lat = q @ pole
    n, m = Noise3(204), Noise3(77)
    p = [q[..., 0] + 2.1, q[..., 1] + 0.4, q[..., 2] + 5.3]
    # Land: bent out of shape twice, so that the coasts look as if something had happened to them
    wx, wy = n.fractal(p, 0.55, 5), n.fractal([c + 11.3 for c in p], 0.55, 5)
    bent = [p[0] + 0.30 * wx, p[1] + 0.30 * wy, p[2] - 0.22 * wx]
    high = n.fractal(bent, 0.80, 10, 0.56) + 0.16 * m.fractal(bent, 0.20, 7, 0.55, ridged=True) - 0.02
    land = np.clip((high - 0.03) / 0.012, 0, 1)
    wet = m.fractal([c + 3.1 for c in bent], 0.42, 6) - 0.9 * np.exp(-((np.abs(lat) - 0.36) / 0.15) ** 2) * 0.28 + 0.06
    mix = lambda a, b, t: linear(a) * (1 - np.clip(t, 0, 1)[..., None]) + linear(b) * np.clip(t, 0, 1)[..., None]
    sea = mix("06203c", "0f4a66", np.clip((high + 0.10) / 0.12, 0, 1) ** 3)
    ground = mix("8c7348", "2f4a22", (wet + 0.05) / 0.16)
    hills = np.clip((high - 0.16) / 0.20, 0, 1)
    ground = ground * (1 - hills[..., None] * 0.55) + linear("7d6a55") * (hills * 0.55)[..., None]
    grain = n.fractal(bent, 0.045, 5, 0.6)
    rough = high + 0.05 * grain + 0.05 * m.fractal(bent, 0.10, 6, 0.6, ridged=True)
    gy, gx = np.gradient(ndimage.gaussian_filter(rough, 0.8))
    relief = np.clip(1 + 34 * (gy * sun[1] - gx * sun[0]) * np.clip(1.3 - 0.9 * r, 0.2, 1), 0.45, 1.6)
    ground = ground * ((1 + 0.75 * grain) * relief)[..., None]
    ice = np.clip((np.abs(lat) + 0.10 * wx + 0.05 * grain + 0.14 * np.clip(high, 0, 1) + 0.10 * m.fractal(bent, 0.10, 6, 0.6) - 0.91) / 0.030, 0, 1)
    ice = np.maximum(ice, np.clip((high - 0.34) / 0.05, 0, 1) * 0.9)
    skin = sea * (1 - land)[..., None] + ground * land[..., None]
    skin = skin * (1 - ice)[..., None] + linear("dfe8ee") * ice[..., None]
    # Weather: long fronts, drawn out along the winds, with a hole in the middle of anything that is turning
    swirl = np.zeros(r.shape)
    spun = [c.copy() for c in p]
    for a, b, wide, hard in ((0.30, -0.12, 0.17, 6.5), (-0.46, 0.42, 0.13, -6.0), (-0.12, -0.60, 0.15, 5.5), (0.62, 0.34, 0.10, -5.5)):
        eye = np.array([a, b, np.sqrt(1 - a * a - b * b)])
        d = np.arccos(np.clip(q @ eye, -1, 1))
        turn = hard * np.exp(-(d / wide) ** 1.5)
        c, s = np.cos(turn), np.sin(turn)
        cross = np.cross(np.broadcast_to(eye, q.shape), q)
        moved = q * c[..., None] + cross * s[..., None] + eye * ((q @ eye) * (1 - c))[..., None]
        for i in range(3):
            spun[i] += moved[..., i] - q[..., i]
        swirl += 0.30 * np.exp(-(d / (wide * 0.9)) ** 2) - 0.75 * np.exp(-(d / 0.014) ** 2)
    fx = m.fractal([c * 1.0 for c in spun], 0.6, 4)
    along = [spun[0] + 0.25 * fx, (spun[1] + 0.20 * fx) * 1.9, spun[2]]
    cloud = m.fractal(along, 0.50, 9, 0.60) + 0.30 * swirl + 0.10 * np.cos(lat * 9.0)
    cloud = np.clip((cloud + 0.075) / 0.34, 0, 1) ** 0.95
    cloud *= 0.55 + 0.45 * np.clip(0.6 + 1.6 * n.fractal(spun, 0.06, 5, 0.6), 0, 1)
    shade = ndimage.shift(cloud, (-5 * np.sign(sun[1]) * 0 + 4, -4 if sun[0] > 0 else 4), order=1, mode="nearest")
    # Day, dusk and night
    day = np.clip((light + 0.03) / 1.03, 0, 1) ** 0.8
    half = unit(sun + np.array([0, 0, 1.0]))
    glint = np.clip(q @ half, 0, 1) ** 700 * (1 - land) * (1 - cloud) * 0.9 + np.clip(q @ half, 0, 1) ** 40 * (1 - land) * (1 - cloud) * 0.07
    dusk = np.exp(-((light - 0.05) / 0.085) ** 2)[..., None]
    col = skin * (day * (1 - 0.55 * shade * (1 - cloud)))[..., None] * 1.35 + (linear("ffe9c8") * glint[..., None]) * day[..., None]
    col = col * (1 - 0.94 * cloud)[..., None] + linear("eef2f5") * (cloud * day)[..., None] * 1.05
    col += (skin * 0.5 + cloud[..., None] * 0.55) * dusk * np.array([0.30, 0.11, 0.035])
    # Towns: on land, near the water, not on the ice, and joined up by roads
    dark = np.clip((0.02 - light) / 0.10, 0, 1) * (1 - 0.72 * cloud)
    coast = np.exp(-((high - 0.065) / 0.05) ** 2)
    rng = np.random.default_rng(9)
    towns = np.zeros((size, size), np.float32)
    want = (land * (1 - ice) * (0.15 + coast) * (light < 0.10) * (r < 0.97)).astype(float)
    at = rng.choice(size * size, 250, p=(want / want.sum()).ravel())
    ys, xs = np.unravel_index(at, (size, size))
    big = rng.pareto(1.25, 250) + 0.10
    hubs = np.argsort(big)[::-1][:34]
    for i, (y, x, b) in enumerate(zip(ys, xs, big)):
        b = min(b, 9)
        count = int(3 + b * 22)
        wide = 0.8 + 1.9 * np.sqrt(b)
        yy = np.clip(np.round(y + rng.normal(0, wide, count)).astype(int), 0, size - 1)
        xx = np.clip(np.round(x + rng.normal(0, wide, count)).astype(int), 0, size - 1)
        np.add.at(towns, (yy, xx), rng.uniform(0.2, 0.9, count))
    for i in hubs:
        # To the two nearest others
        d = np.hypot(ys[hubs] - ys[i], xs[hubs] - xs[i])
        for j in hubs[np.argsort(d)[1:3]]:
            long = int(np.hypot(ys[j] - ys[i], xs[j] - xs[i]))
            if 8 < long < 260:
                t = np.linspace(0, 1, long)
                bow = np.sin(t * np.pi) * rng.normal(0, 0.10) * long
                yy = np.clip((ys[i] + (ys[j] - ys[i]) * t + bow).astype(int), 0, size - 1)
                xx = np.clip((xs[i] + (xs[j] - xs[i]) * t - bow).astype(int), 0, size - 1)
                np.add.at(towns, (yy, xx), rng.uniform(0.01, 0.10, long))
    towns *= land * (1 - ice)
    lamps = np.clip(towns, 0, 1.4) + 0.9 * ndimage.gaussian_filter(towns, 1.2) + 0.7 * ndimage.gaussian_filter(towns, 5)
    col += linear("ffbf73") * (lamps * dark * 1.5)[..., None]
    col += skin * (0.010 * (1 - day))[..., None] + np.array([0.0016, 0.0026, 0.0050])
    # The air: a blue veil that gets thicker towards the edge, and stands a little way off it
    thick = np.clip(1 - k, 0, 1) ** 3.0
    sunny = np.clip((light + 0.20) / 0.75, 0, 1)
    col = col * (1 - 0.72 * thick * sunny)[..., None] + linear("7fb8f2") * (thick * sunny * 1.05)[..., None] + linear("3f7fd0") * (0.07 * sunny * day)[..., None]
    out = np.clip(r - 1, 0, 1)
    edge = (np.stack([px, py], -1) @ sun[:2]) / np.maximum(np.hypot(px, py), 1e-9)
    lit = np.clip((edge + 0.22) / 0.8, 0, 1)
    halo = np.exp(-out / 0.013) * lit
    a = np.clip((1 - r) * ball * size / 2 + 0.5, 0, 1)
    alpha = np.maximum(a, np.clip(halo * 0.92, 0, 1))
    col = np.where((r > 1)[..., None], linear("6fb0ff") * (0.35 + 0.75 * lit)[..., None], col)
    alpha *= np.clip((1.0 - np.maximum(np.abs(px), np.abs(py))) / 0.02, 0, 1)
    save("Home", np.concatenate([srgb(col), alpha[..., None]], -1))


ALL = {"Sky": sky, "Giant": giant, "Moon": moon, "Home": home}

if __name__ == "__main__":
    for name, make in ALL.items():
        if len(sys.argv) < 2 or name.startswith(tuple(sys.argv[1:])):
            make()
