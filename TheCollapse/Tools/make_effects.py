"""Draws the pictures that spells are made of into Content/Textures/Fx_*.png, all of them or the ones named.

    python3 Tools/make_effects.py [Blast Flame ...]

Every picture is its colours already multiplied by how solid they are, with how solid in the alpha: light has next to none, so it is
added to what is behind it, and smoke has plenty, so it hides it. Several in one file are laid out in a square, left to right and down.
Fire, explosions and smoke are baked as real clouds by effects/bake.c, which needs gcc.
"""
import os
import subprocess
import sys
import tempfile

import cv2
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "Content", "Textures")
rng = np.random.default_rng(5)


def save(name, rgb, alpha):
    rgb = np.clip(rgb, 0, 1)
    rgb = np.where(rgb <= 0.0031308, rgb * 12.92, 1.055 * np.maximum(rgb, 1e-9) ** (1 / 2.4) - 0.055)
    out = np.dstack([rgb[..., ::-1], np.clip(alpha, 0, 1)])
    cv2.imwrite(os.path.join(OUT, "Fx_" + name + ".png"), (out * 255 + 0.5).astype(np.uint8), [cv2.IMWRITE_PNG_COMPRESSION, 9])
    print("Fx_" + name, out.shape[1], "x", out.shape[0])


def baked(kind, cells, pixels, wide):
    with tempfile.TemporaryDirectory() as where:
        tool, raw = os.path.join(where, "bake"), os.path.join(where, "out.raw")
        subprocess.check_call(["gcc", "-O3", "-march=native", "-ffast-math", "-fopenmp", os.path.join(HERE, "effects", "bake.c"), "-o", tool, "-lm"])
        subprocess.check_call([tool, kind, str(cells), str(pixels), raw])
        a = np.fromfile(raw, np.float32).reshape(cells * pixels, cells * pixels, 4)
    return cv2.resize(a, (wide, wide), interpolation=cv2.INTER_AREA) if wide != cells * pixels else a


def grid(size):
    """x and y from -1 to 1, y upwards, with how far out and which way round."""
    c = (np.arange(size) + 0.5) / size * 2 - 1
    x, y = np.meshgrid(c, -c)
    return x, y, np.hypot(x, y), np.arctan2(y, x)


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def line(x, y, ax, ay, bx, by):
    """How far every spot is from a line, and how far along it."""
    dx, dy = bx - ax, by - ay
    t = np.clip(((x - ax) * dx + (y - ay) * dy) / max(dx * dx + dy * dy, 1e-9), 0, 1)
    return np.hypot(x - ax - t * dx, y - ay - t * dy), t


def lit(d, core, glow):
    """A thread of light: solid in the middle, and shining into what is beside it."""
    return np.exp(-(d / core) ** 2) + 0.35 * np.exp(-d / glow)


def tiled(cells, size, draw):
    out = np.zeros((cells * size, cells * size))
    for k in range(cells * cells):
        out[k // cells * size:(k // cells + 1) * size, k % cells * size:(k % cells + 1) * size] = draw(k, *grid(size))
    return out


def edge(r, at=0.93):
    return 1 - smooth(at - 0.12, at, r)


def fog(size, seed, first=4, octaves=5):
    r = np.random.default_rng(seed)
    out, strong = np.zeros((size, size)), 0.5
    for o in range(octaves):
        n = first * 2 ** o
        g = r.random((n + 1, n + 1)).astype(np.float32)
        out += strong * cv2.resize(g, (size, size), interpolation=cv2.INTER_CUBIC)
        strong *= 0.5
    return out


white = lambda a: np.dstack([a] * 3)


# ---- Fire and smoke ------------------------------------------------------------------------------

def blast():
    """Thirty-six moments of an explosion."""
    a = baked("blast", 6, 342, 2048)
    save("Blast", a[..., :3], a[..., 3])


def flame():
    """Sixteen moments of a flame, that go round and round."""
    a = baked("flame", 4, 256, 1024)
    save("Flame", a[..., :3], a[..., 3] * 0.55)


def smoke():
    a = baked("smoke", 2, 256, 512)
    save("Smoke", a[..., :3], a[..., 3])


# ---- Light ---------------------------------------------------------------------------------------

def glow():
    x, y, r, t = grid(128)
    a = np.clip(1 - r, 0, 1) ** 2.4
    save("Glow", white(a), a * 0)


def streak():
    """A line from one end to the other: one bit of lightning, or something going past fast."""
    x, y, r, t = grid(256)
    d, along = line(x, y * 0.5, -0.82, 0, 0.82, 0)
    a = np.exp(-(d / 0.045) ** 2) + 0.22 * np.exp(-d / 0.075)
    a *= edge(np.maximum(np.abs(x), np.abs(y)), 1.0)
    save("Streak", white(a), a * 0)


def star():
    """A glint with four points."""
    x, y, r, t = grid(256)
    a = np.exp(-np.abs(x) * 26) * np.clip(1 - np.abs(y), 0, 1) ** 2 + np.exp(-np.abs(y) * 26) * np.clip(1 - np.abs(x), 0, 1) ** 2
    a += 0.9 * np.exp(-(r / 0.10) ** 2) + 0.18 * np.exp(-r * 5)
    save("Star", white(np.clip(a * edge(r, 1.0), 0, 1)), a * 0)


def crackle():
    """Where lightning lands: arms going off in every direction, four times over."""
    def draw(k, x, y, r, t):
        g = np.random.default_rng(40 + k)
        out = np.zeros_like(x)

        def arm(px, py, way, left, width, deep):
            while left > 0:
                step = g.uniform(0.07, 0.15)
                way += g.normal(0, 0.62)
                qx, qy = px + step * np.cos(way), py + step * np.sin(way)
                d, _ = line(x, y, px, py, qx, qy)
                np.maximum(out, lit(d, width, width * 2.6) * min(1, 0.35 + left), out=out)
                if deep and g.random() < 0.38:
                    arm(qx, qy, way + g.choice([-1, 1]) * g.uniform(0.5, 1.1), left * 0.5, width * 0.65, deep - 1)
                px, py, left = qx, qy, left - step

        many = 7 + k % 3
        for i in range(many):
            arm(0, 0, 2 * np.pi * (i + g.uniform(-0.3, 0.3)) / many, g.uniform(0.55, 0.92), 0.017, 2)
        out += 0.9 * np.exp(-(r / 0.09) ** 2) + 0.25 * np.exp(-r * 6)
        return out * edge(r, 0.98)

    a = tiled(2, 512, draw)
    save("Crackle", white(a), a * 0)


def wave():
    """The front of a blast going out over the floor."""
    x, y, r, t = grid(512)
    n = fog(512, 3, 6)
    f = 0.90 + 0.05 * (n - 0.5)
    a = np.exp(-(np.clip(r - f, 0, 9) / 0.012) ** 2) * np.exp(-np.clip(f - r, 0, 9) / 0.045) * (0.55 + 0.9 * (n - 0.4))
    a += 0.6 * np.exp(-((r - f) / 0.010) ** 2)
    save("Wave", white(np.clip(a * edge(r, 1.0), 0, 1)), a * 0)


# ---- Writing on the floor ------------------------------------------------------------------------

def rune():
    """Circles with writing round them. 0: anybody's. 1: healing. 2: a target for something large. 3: time."""
    def ring(r, at, w=0.007):
        return np.exp(-((r - at) / w) ** 2)

    def poly(x, y, sides, at, turned=0.0, skip=1, w=0.0075):
        out = np.zeros_like(x)
        for i in range(sides):
            a, b = [turned + 2 * np.pi * (i + s * skip) / sides for s in (0, 1)]
            d, _ = line(x, y, at * np.cos(a), at * np.sin(a), at * np.cos(b), at * np.sin(b))
            out = np.maximum(out, np.exp(-(d / w) ** 2))
        return out

    def letters(x, y, at, tall, many, seed):
        g = np.random.default_rng(seed)
        out = np.zeros_like(x)
        spots = [(-0.5, -1), (0.5, -1), (-0.5, 0), (0.5, 0), (-0.5, 1), (0.5, 1), (0, 0), (0, 1), (0, -1)]
        for i in range(many):
            a = 2 * np.pi * i / many
            u, v = x * np.sin(a) - y * np.cos(a), x * np.cos(a) + y * np.sin(a) - at
            for _ in range(3):
                p, q = [spots[j] for j in g.choice(len(spots), 2, replace=False)]
                d, _t = line(u, v, p[0] * tall * 0.6, p[1] * tall * 0.5, q[0] * tall * 0.6, q[1] * tall * 0.5)
                out = np.maximum(out, np.exp(-(d / 0.0065) ** 2))
        return out

    def draw(k, x, y, r, t):
        soft = 0.10 * np.clip(1 - r, 0, 1)
        if k == 0:
            a = ring(r, 0.94, 0.010) + ring(r, 0.74) + letters(x, y, 0.84, 0.12, 18, 8) + poly(x, y, 7, 0.74, 0, 3) + ring(r, 0.30)
        elif k == 1:
            petals = np.abs(np.cos(2 * t)) * 0.66
            a = ring(r, 0.94, 0.010) + ring(r, 0.72) + np.exp(-((r - petals) / 0.012) ** 2) * (r > 0.08) + ring(r, 0.20)
            for i in range(8):
                b = 2 * np.pi * i / 8
                cx, cy = 0.83 * np.cos(b), 0.83 * np.sin(b)
                a = np.maximum(a, np.maximum(np.exp(-(line(x, y, cx - 0.045, cy, cx + 0.045, cy)[0] / 0.012) ** 2), np.exp(-(line(x, y, cx, cy - 0.045, cx, cy + 0.045)[0] / 0.012) ** 2)))
        elif k == 2:
            teeth = (np.cos(24 * t) > 0.2) * np.exp(-((r - 0.88) / 0.025) ** 4)
            a = ring(r, 0.95, 0.012) + 0.8 * teeth + ring(r, 0.80) + poly(x, y, 4, 0.80, 0, 1, 0.010) + poly(x, y, 4, 0.80, np.pi / 4, 1, 0.010) + ring(r, 0.40) + letters(x, y, 0.49, 0.11, 10, 30) * 0.8
        else:
            hours = (np.abs(((t / (2 * np.pi) * 12 + 0.5) % 1) - 0.5) < 0.05) * np.exp(-((r - 0.80) / 0.06) ** 8)
            minutes = (np.abs(((t / (2 * np.pi) * 60 + 0.5) % 1) - 0.5) < 0.09) * np.exp(-((r - 0.87) / 0.018) ** 8)
            a = ring(r, 0.95, 0.012) + hours + minutes + ring(r, 0.58) + ring(r, 0.07, 0.02)
        return (np.clip(a, 0, 1) + soft) * edge(r, 1.0)

    a = tiled(2, 512, draw)
    save("Rune", white(a), a * 0)


def face():
    """What spells drift about: a plus, a drop, a snowflake, another, a leaf of ash, and so on. Four by four."""
    def flake(x, y, r, t, arms):
        out = np.zeros_like(x)
        for i in range(6):
            a = np.pi / 3 * i + np.pi / 6
            u, v = x * np.cos(a) + y * np.sin(a), -x * np.sin(a) + y * np.cos(a)
            out = np.maximum(out, np.exp(-(line(u, v, 0, 0, 0.84, 0)[0] / 0.042) ** 2))
            for at, long in arms:
                for s in (1, -1):
                    out = np.maximum(out, np.exp(-(line(u, v, at, 0, at + long * 0.5, s * long * 0.86)[0] / 0.036) ** 2))
        return out + 0.16 * np.exp(-r * 3)

    def draw(k, x, y, r, t):
        if k == 0:  # a plus
            d = np.minimum(np.maximum(np.abs(x) - 0.62, np.abs(y) - 0.20), np.maximum(np.abs(y) - 0.62, np.abs(x) - 0.20))
            a = 1 - smooth(-0.05, 0.05, d) + 0.30 * np.exp(-np.clip(d, 0, 9) * 7)
        elif k == 1:  # a drop
            h = np.clip((y + 0.65) / 1.4, 0, 1)
            wide = 0.42 * np.sqrt(np.clip(h * 3.2, 0, 1)) * (1 - h) ** 0.75 * 1.2
            d = np.abs(x) - wide
            a = (1 - smooth(-0.05, 0.05, d)) * (h > 0) * (h < 1) * (0.55 + 0.45 * smooth(0.35, 0.0, np.hypot(x + 0.12, y + 0.18)))
        elif k == 2:
            a = flake(x, y, r, t, [(0.30, 0.26), (0.55, 0.22)])
        elif k == 3:
            a = flake(x, y, r, t, [(0.22, 0.34), (0.45, 0.18), (0.64, 0.14)])
        elif k == 4:  # a coin's worth of ring, for finding things
            a = np.exp(-((r - 0.62) / 0.06) ** 2) + 0.5 * np.exp(-((r - 0.30) / 0.05) ** 2) + np.exp(-(r / 0.10) ** 2)
        elif k == 5:  # a feather of light
            a = np.exp(-(x / (0.10 * np.clip(1 - y * y, 0.02, 1))) ** 2) * np.clip(1 - np.abs(y), 0, 1)
        elif k == 6:  # a splinter
            w = 0.20 * np.clip(1 - np.abs(y) / 0.85, 0, 1)
            a = (np.abs(x) < w) * np.where(x < 0, 1.0, 0.55) * (np.abs(y) < 0.85)
            a = cv2.GaussianBlur(a.astype(np.float32), (0, 0), 1.2)
        elif k == 7:  # an arrowhead, for going faster
            d = np.minimum(line(x, y, -0.55, -0.35, 0, 0.35)[0], line(x, y, 0.55, -0.35, 0, 0.35)[0])
            a = np.exp(-(d / 0.09) ** 4) + 0.25 * np.exp(-d * 8)
        else:
            a = np.zeros_like(x)
        return a * edge(np.maximum(np.abs(x), np.abs(y)), 1.0)

    a = tiled(4, 128, draw)
    save("Bits", white(a), a * 0.25)


# ---- What is left behind -------------------------------------------------------------------------

def frost():
    """Ice growing over the floor, four times over."""
    def draw(k, x, y, r, t):
        g = np.random.default_rng(70 + k)
        out = np.zeros_like(x)

        def fern(px, py, way, left, width, deep):
            n = max(2, int(left / 0.085))
            for i in range(n):
                qx, qy = px + left / n * np.cos(way), py + left / n * np.sin(way)
                d, _ = line(x, y, px, py, qx, qy)
                np.maximum(out, np.exp(-(d / width) ** 2) * (0.95 - 0.5 * i / n), out=out)
                if deep:
                    for s in (1, -1):
                        fern(qx, qy, way + s * 1.05, left * 0.42 * (1 - i / n) + 0.02, width * 0.7, deep - 1 if i % 2 else 0)
                px, py = qx, qy
                way += g.normal(0, 0.06)

        for i in range(7):
            fern(0, 0, 2 * np.pi * (i + g.uniform(-0.3, 0.3)) / 7, g.uniform(0.60, 0.92), 0.013, 2)
        n = fog(512, 90 + k, 5)
        rim = 0.80 + 0.45 * (n - 0.5)
        base = (1 - smooth(rim - 0.35, rim, r)) * (0.10 + 0.34 * n)
        return np.clip(out * 0.62 + base, 0, 1) * edge(r, 0.99)

    a = tiled(2, 512, draw)
    ink = np.dstack([a ** 1.5 * 0.42, a ** 1.15 * 0.70, a * 0.95])
    save("Frost", ink, a * 0.55)


def scorch():
    """Where something burnt: 0 and 1 black, 2 and 3 what still glows in the cracks of it."""
    size = 512
    x, y, r, t = grid(size)
    out, dark = np.zeros((2 * size, 2 * size, 3)), np.zeros((2 * size, 2 * size))
    for k in range(4):
        n, m = fog(size, 20 + k % 2, 5), fog(size, 60 + k % 2, 9)
        rays = fog(size, 33 + k % 2, 3)
        rim = 0.72 + 0.55 * (n - 0.5) + 0.12 * np.cos(9 * t + 9 * rays)
        soot = 1 - smooth(rim - 0.42, rim + 0.06, r)
        cracks = np.exp(-(np.abs(m - 0.485) / 0.013) ** 1.3) * (1 - smooth(0.25, 0.68, r + 0.4 * (n - 0.5)))
        s = np.s_[k // 2 * size:(k // 2 + 1) * size, k % 2 * size:(k % 2 + 1) * size]
        if k < 2:
            dark[s] = soot * 0.88 * edge(r, 0.99)
            out[s] = white(soot * 0.010)
        else:
            c = cracks * edge(r, 0.99)
            out[s] = np.dstack([c, c * 0.30, c * 0.04])
    save("Scorch", out, dark)


def bubble():
    """Seen from in front. 0: plates of six sides. 1: gold, with rays in it."""
    def draw(k, x, y, r, t):
        inside = np.clip(1 - r * r / 0.86, 0, 1)
        deep = np.sqrt(inside)
        rim = np.where(r < 0.927, (1 - deep) ** 2.2, np.exp(-(r - 0.927) * 34))
        if k == 0:
            # Hexagons, bent round the ball.
            bend = np.arcsin(np.clip(r / 0.93, 0, 1)) / np.maximum(r, 1e-4) * 0.93
            u, v = x * bend * 4.2, y * bend * 4.2
            best = np.full_like(x, 9.0); second = np.full_like(x, 9.0)
            for i in range(-9, 10):
                for j in range(-9, 10):
                    cx, cy = i + 0.5 * (j % 2), j * 0.866
                    d = np.hypot(u - cx, v - cy)
                    second = np.where(d < best, best, np.minimum(second, d)); best = np.minimum(best, d)
            seams = np.exp(-((second - best) / 0.07) ** 2)
            a = rim * 0.95 + (r < 0.93) * (seams * (0.10 + 0.75 * rim) + 0.035)
        else:
            rays = 0.5 + 0.5 * np.cos(14 * t)
            a = rim * 1.0 + (r < 0.93) * (0.05 + 0.25 * rays ** 4 * r * r + 0.20 * np.exp(-((r - 0.62) / 0.012) ** 2))
        shine = np.exp(-(np.hypot(x + 0.42, y - 0.48) / 0.16) ** 2) * 0.5
        return np.clip(a + shine, 0, 1) * edge(r, 1.0)

    a = np.hstack([draw(k, *grid(512)) for k in (0, 1)])
    a = np.vstack([a, a])
    save("Bubble", white(a), a * 0.10)


def swirl():
    """Something going down a hole, or coming out of one."""
    x, y, r, t = grid(512)
    turned = t + 5.2 * np.log(np.maximum(r, 0.02))
    n = fog(512, 12, 5)
    a = (0.5 + 0.5 * np.cos(3 * turned + 3 * n)) ** 3 * smooth(0.05, 0.30, r) * (1 - smooth(0.55, 0.96, r))
    a += 0.55 * (0.5 + 0.5 * np.cos(7 * turned)) ** 10 * smooth(0.1, 0.35, r) * (1 - smooth(0.6, 0.98, r))
    a += 0.5 * np.exp(-((r - 0.30) / 0.03) ** 2)
    save("Swirl", white(np.clip(a, 0, 1)), a * 0)


ALL = {"Blast": blast, "Flame": flame, "Smoke": smoke, "Glow": glow, "Streak": streak, "Star": star, "Crackle": crackle, "Wave": wave,
       "Rune": rune, "Bits": face, "Frost": frost, "Scorch": scorch, "Bubble": bubble, "Swirl": swirl}

if __name__ == "__main__":
    for name in sys.argv[1:] or ALL:
        ALL[name]()
