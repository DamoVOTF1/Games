"""Makes the pictures in Content/Textures. Needs numpy, scipy and Pillow.

    python Tools/make_textures.py            everything
    python Tools/make_textures.py Hull       only the ones whose names start with Hull
"""
import os
import sys

import numpy as np
from PIL import Image
from scipy import ndimage

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Content", "Textures")


def save(name, a, kind="RGB"):
    os.makedirs(OUT, exist_ok=True)
    Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8), kind).save(os.path.join(OUT, name + ".png"), optimize=True)
    print(name, a.shape)


def fractal(size, first, octaves, rng, gain=0.5):
    """Noise that repeats at the edges, from about -1 to 1."""
    out, strong = np.zeros((size, size)), 1.0
    for k in range(octaves):
        n = first * 2 ** k
        if n > size // 2:
            break
        grid = rng.uniform(-1, 1, (n, n))
        grid = np.pad(grid, 3, mode="wrap")
        at = np.arange(size) / size * n + 3
        out += strong * ndimage.map_coordinates(grid, np.meshgrid(at, at, indexing="ij"), order=3, mode="wrap")
        strong *= gain
    return out


def bumps(height, deep):
    gx = (np.roll(height, -1, 1) - np.roll(height, 1, 1)) * deep
    gy = (np.roll(height, -1, 0) - np.roll(height, 1, 0)) * deep
    n = np.stack([-gx, -gy, np.ones_like(gx)], -1)
    n /= np.linalg.norm(n, axis=-1, keepdims=True)
    return n * 0.5 + 0.5


def hull():
    """Sixteen metres of hull. Hull_D is brightness, dirt and roughness; Hull_N is the bumps."""
    size, rng = 2048, np.random.default_rng(5)
    height = np.zeros((size, size))
    tone = np.ones((size, size))
    shine = np.zeros((size, size))
    line = np.zeros((size, size))
    # Panels inside panels, all on a grid so that the edges meet when it repeats
    todo = [(x, y, size // 4, size // 4, 0) for x in range(0, size, size // 4) for y in range(0, size, size // 4)]
    while todo:
        x, y, w, h, deep = todo.pop()
        if deep < 3 and min(w, h) > 90 and rng.random() < (0.92, 0.62, 0.35)[deep]:
            cut = rng.choice([0.5, 0.5, 0.25, 0.75])
            if w >= h if w != h else rng.random() < 0.5:
                a = int(w * cut)
                todo += [(x, y, a, h, deep + 1), (x + a, y, w - a, h, deep + 1)]
            else:
                a = int(h * cut)
                todo += [(x, y, w, a, deep + 1), (x, y + a, w, h - a, deep + 1)]
            continue
        part = np.s_[y:y + h, x:x + w]
        tone[part] = 1 + rng.uniform(-0.13, 0.11) - (0.18 if rng.random() < 0.08 else 0)
        shine[part] = rng.uniform(-0.10, 0.10)
        up = rng.uniform(-0.5, 0.5)
        height[part] = up
        g = 2 if deep else 3
        for s in (np.s_[y:y + g, x:x + w], np.s_[y + h - g:y + h, x:x + w], np.s_[y:y + h, x:x + g], np.s_[y:y + h, x + w - g:x + w]):
            height[s] = -2.4
            line[s] = 1
        kind = rng.random()
        if kind < 0.42 and min(w, h) > 40:
            # Bolts round the edge
            yy, xx = np.mgrid[-4:5, -4:5]
            dot = np.clip(1.2 - np.hypot(xx, yy) / 3.0, 0, 1)
            for bx in range(x + 14, x + w - 12, 32):
                for by in (y + 12, y + h - 13):
                    height[by - 4:by + 5, bx - 4:bx + 5] += dot * 1.3
            for by in range(y + 44, y + h - 40, 32):
                for bx in (x + 12, x + w - 13):
                    height[by - 4:by + 5, bx - 4:bx + 5] += dot * 1.3
        elif kind < 0.52 and min(w, h) > 70:
            # A hatch
            a, b = int(w * 0.24), int(h * 0.24)
            q = np.s_[y + b:y + h - b, x + a:x + w - a]
            height[q] = up + 1.6
            tone[q] *= rng.uniform(0.84, 1.1)
            q = np.s_[y + b + 5:y + h - b - 5, x + a + 5:x + w - a - 5]
            height[q] = up + 0.7
            line[y + b:y + b + 2, x + a:x + w - a] = 0.7
        elif kind < 0.60 and min(w, h) > 60:
            # Slots
            for by in range(y + 16, y + h - 20, 14):
                height[by:by + 6, x + 14:x + w - 14] = -2.0
                line[by:by + 6, x + 14:x + w - 14] = 0.8
        elif kind < 0.66 and min(w, h) > 50:
            for k in range(3):
                by = y + int(h * (k + 1) / 4)
                height[by - 3:by + 3, x + 6:x + w - 6] += np.array([0.6, 1.4, 1.9, 1.9, 1.4, 0.6])[:, None]
    soft = ndimage.gaussian_filter(height, 0.9, mode="wrap")
    stain = fractal(size, 4, 6, rng, 0.62)
    # Streaks run aft
    drift = ndimage.gaussian_filter1d(rng.normal(size=(size, size)), 130, axis=1, mode="wrap")
    drift = ndimage.gaussian_filter1d(drift, 2.0, axis=0, mode="wrap")
    drift /= np.abs(drift).max()
    seam = ndimage.gaussian_filter(line, 7, mode="wrap")
    chips = np.clip((fractal(size, 64, 4, rng, 0.7) - 1.15) * 4, 0, 1) * np.clip(ndimage.gaussian_filter(line, 5, mode="wrap") * 4, 0, 1)
    bright = tone * (1 + 0.07 * stain + 0.16 * drift) - 0.55 * line - 0.30 * seam + 0.45 * chips
    rough = 0.5 + shine + 0.10 * stain - 0.10 * drift + 0.22 * line - 0.25 * chips
    save("Hull_D", np.stack([bright * 0.5, np.clip(0.5 + 0.3 * stain + 0.3 * drift, 0, 1), rough], -1))
    save("Hull_N", bumps(soft + 0.10 * fractal(size, 128, 3, rng), 0.62))


def grime():
    """The same idea for a hundred and sixty metres, so that nobody notices the small one repeating."""
    size, rng = 1024, np.random.default_rng(9)
    a = fractal(size, 3, 7, rng, 0.6)
    streak = ndimage.gaussian_filter1d(rng.normal(size=(size, size)), 60, axis=1, mode="wrap")
    streak = ndimage.gaussian_filter1d(streak, 1.4, axis=0, mode="wrap")
    streak /= np.abs(streak).max()
    save("Grime_D", np.stack([0.5 + 0.16 * a + 0.20 * streak, 0.5 + 0.22 * a, 0.5 + 0.35 * streak], -1))


def rock():
    """Thirty metres of stone: pitted, cracked and dusty. The same three things in the same places as the hull."""
    size, rng = 1024, np.random.default_rng(14)
    height = 1.5 * fractal(size, 4, 7, rng, 0.62)
    for _ in range(260):
        x, y, r = rng.integers(size), rng.integers(size), 5 + 62 * rng.random() ** 5
        n = int(r * 1.6)
        yy, xx = np.mgrid[-n:n + 1, -n:n + 1]
        d = np.hypot(xx, yy) / r
        dent = np.where(d < 1, 0.9 * (d ** 2 - 1), 0) + 0.35 * np.exp(-((d - 1.05) / 0.18) ** 2)
        height[np.ix_((np.arange(y - n, y + n + 1)) % size, (np.arange(x - n, x + n + 1)) % size)] += dent * r * 0.09
    crack = np.abs(fractal(size, 5, 5, rng, 0.55))
    line = np.clip(1 - crack * 14, 0, 1)
    height -= 2.4 * line
    soft = ndimage.gaussian_filter(height, 0.8, mode="wrap")
    low = soft - ndimage.gaussian_filter(soft, 26, mode="wrap")
    bright = 1.0 + 0.10 * low + 0.12 * fractal(size, 3, 5, rng, 0.6) - 0.4 * line
    save("Rock_D", np.stack([np.clip(bright, 0.3, 1.7) * 0.5, np.full((size, size), 0.5), np.clip(0.52 + 0.06 * low, 0, 1)], -1))
    save("Rock_N", bumps(soft, 0.75))


def glow():
    # Some of these fill the screen, where the steps between one shade and the next would show as rings. A little grain hides them
    y, x = np.mgrid[0:512, 0:512] / 255.5 - 1
    r = np.hypot(x, y)
    a = np.clip(1 - r, 0, 1)
    soft = (0.75 * np.exp(-(r * 9) ** 2) + 0.35 * a ** 3 + 0.08 * a) * np.clip(a * 6, 0, 1)
    grain = np.random.default_rng(3).uniform(-0.5, 0.5, soft.shape) / 255 * (soft > 0.5 / 255)
    save("Glow", np.repeat((soft + grain)[..., None], 3, -1))
    y, x = np.mgrid[0:256, 0:256] / 127.5 - 1
    r = np.hypot(x, y)
    a = np.clip(1 - r, 0, 1)
    # The sun's: long thin spikes, off the level
    q = np.radians(17)
    u, v = x * np.cos(q) + y * np.sin(q), -x * np.sin(q) + y * np.cos(q)
    ray = np.exp(-np.abs(v) * 70) * np.clip(1 - np.abs(u), 0, 1) ** 2 + 0.6 * np.exp(-np.abs(u) * 80) * np.clip(1 - np.abs(v) * 1.4, 0, 1) ** 2
    save("Flare", np.repeat(np.clip(0.9 * ray + 1.0 * np.exp(-(r * 11) ** 2) + 0.35 * a ** 4, 0, 1)[..., None] * np.clip(a * 8, 0, 1)[..., None], 3, -1))
    # The edge of a crossing: a bright rim round nothing
    rim = np.exp(-((r - 0.62) / 0.022) ** 2) + 0.5 * np.exp(-((r - 0.62) / 0.09) ** 2) * (r > 0.62) + 0.10 * np.exp(-((r - 0.62) / 0.2) ** 2)
    turn = 0.75 + 0.25 * np.sin(np.arctan2(y, x) * 9 + r * 14) * np.sin(np.arctan2(y, x) * 4 - r * 5)
    save("Rim", np.repeat((np.clip(rim * turn, 0, 1) * np.clip(a * 8, 0, 1))[..., None], 3, -1))
    # What comes out of an engine
    v, u = np.mgrid[0:256, 0:64] / np.array([255.0, 63.0]).reshape(2, 1, 1)
    u = np.abs(u * 2 - 1)
    wide = 0.85 * (1 - v) ** 0.55 + 0.06
    core = np.clip(1 - (u / wide) ** 2, 0, 1) ** 1.6 * (1 - v) ** 1.5 * np.clip(v * 14, 0, 1)
    save("Plume", np.repeat(core[..., None], 3, -1))


def drawn_out(size, across, along, octaves, rng, gain=0.55):
    """Noise that repeats at the edges, stretched one way: across is how many times it changes one way, along the other."""
    out, strong, total = np.zeros((size, size)), 1.0, 0.0
    for k in range(octaves):
        a, b = min(across * 2 ** k, size // 3), min(along * 2 ** k, size // 3)
        grid = np.pad(rng.uniform(-1, 1, (b, a)), 3, mode="wrap")
        i, j = np.meshgrid(np.arange(size) / size * b + 3, np.arange(size) / size * a + 3, indexing="ij")
        out += strong * ndimage.map_coordinates(grid, [i, j], order=3, mode="wrap")
        total += strong
        strong *= gain
    return out / total


def pushed(a, dx, dy):
    """The same picture with every point moved, still repeating."""
    size = len(a)
    i, j = np.meshgrid(np.arange(size), np.arange(size), indexing="ij")
    return ndimage.map_coordinates(a, [i + dy, j + dx], order=1, mode="grid-wrap")


def crossing():
    """What the way out of subspace is made of."""
    size = 1024
    # Threads of light, drawn out along the way they are being pulled
    rng = np.random.default_rng(71)
    bend = drawn_out(size, 4, 3, 4, rng) * 60
    fine = pushed(drawn_out(size, 26, 3, 5, rng, 0.62), bend, 0)
    broad = pushed(drawn_out(size, 7, 2, 5, rng, 0.55), bend * 1.6, 0)
    thread = np.exp(-np.abs(pushed(drawn_out(size, 12, 2, 4, rng, 0.5), bend * 1.3, 0)) / 0.045)
    a = np.clip(0.10 + 0.9 * broad + 0.55 * fine, 0, 1) ** 1.6 + 0.85 * thread * np.clip(0.35 + 1.2 * broad, 0, 1)
    save("Swirl", np.repeat(np.clip(a, 0, 1)[..., None], 3, -1))
    # The same from in front: arms that wind out from a dark middle and fray away
    y, x = np.mgrid[0:size, 0:size] / ((size - 1) / 2) - 1
    r, t = np.hypot(x, y), np.arctan2(y, x)
    wound = np.mod(t / (2 * np.pi) + 0.62 * np.log(np.maximum(r, 0.02)), 1.0)
    look = lambda b, n, m: ndimage.map_coordinates(b, [np.mod(r * m, 1.0) * size, np.mod(wound * n, 1.0) * size], order=1, mode="grid-wrap")
    base = drawn_out(size, 9, 2, 6, rng, 0.60)
    thin = np.exp(-np.abs(drawn_out(size, 14, 2, 4, rng, 0.5)) / 0.05)
    arms = 0.55 + 0.45 * np.cos(2 * np.pi * 3 * wound + 1.5 * look(base, 1, 0.7))
    a = arms * np.clip(0.22 + 1.1 * look(base, 2, 0.8), 0, 1) + 0.75 * look(thin, 2, 0.6) * (0.3 + 0.7 * arms) * np.clip(0.4 + look(base, 1, 1.1), 0, 1)
    shape = np.clip((r - 0.30) / 0.14, 0, 1) ** 1.5 * np.clip((1 - r) / 0.55, 0, 1) ** 1.9
    # The dark in the middle of it. Only how solid it is matters
    y, x = np.mgrid[0:256, 0:256] / 127.5 - 1
    r2 = np.hypot(x, y)
    solid = 1 - np.clip((r2 - 0.30) / 0.66, 0, 1)
    save("Dark", np.stack([np.zeros_like(x)] * 3 + [solid * solid * (3 - 2 * solid)], -1), "RGBA")
    save("Spiral", np.repeat(np.clip(a * shape * 1.5, 0, 1)[..., None], 3, -1))


ALL = {"Hull": hull, "Grime": grime, "Rock": rock, "Glow": glow, "Passage": crossing}

if __name__ == "__main__":
    for name, make in ALL.items():
        if len(sys.argv) < 2 or name.startswith(tuple(sys.argv[1:])):
            make()
