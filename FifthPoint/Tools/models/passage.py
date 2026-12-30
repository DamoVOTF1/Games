"""The place in between: what a ship flies down during the crossing, and the shape of the way out seen from outside.

Passage   the walls, along x from the start to the way out. Its middle wanders, the same as fp::Gate::Middle
Debris    what never came out: rocks, and pieces of things that were not rocks
Funnel    a trumpet one long and one wide each way, with its rim at 0 and its throat at -1, for things made of light
"""
import os
import struct

import numpy as np

from shipkit import OUT, Paint, Ship, V, spin, unit

LENGTH, RADIUS = 5200.0, 110.0
smooth = lambda a, b, x: (lambda t: t * t * (3 - 2 * t))(np.clip((x - a) / (b - a), 0, 1))


def middle(s):
    s = np.asarray(s, float)
    still = 1 - smooth(3300, 4500, s)
    return np.stack([s, 150 * still * np.sin(s / 560), 95 * still * np.sin(s / 730 + 0.9)], -1)


def lumps(seed, count, big):
    """Something bumpy that goes all the way round, for the walls: gives a height for an angle and a distance along."""
    rng = np.random.default_rng(seed)
    round_ = rng.integers(1, 9, count)
    along = rng.uniform(1 / 900, 1 / big, count)
    a, b = rng.uniform(0, 6.283, count), rng.normal(size=count) / np.sqrt(count) * 1.4
    return lambda t, s: sum(k * np.sin(n * t + 6.283 * w * s + p) for n, w, p, k in zip(round_, along, a, b))


def write(name, p, n, t, uv, big, c, made, faces):
    rows = np.zeros(len(p), dtype=[("p", "<f4", 3), ("uv", "<f4", 2), ("big", "<f4", 2), ("n", "i1", 4), ("t", "i1", 4), ("c", "u1", 4), ("s", "u1", 4)])
    rows["p"], rows["uv"], rows["big"] = np.round(p * 1024) / 1024, uv, big
    rows["n"][:, :3], rows["t"][:, :3] = np.round(n * 127), np.round(t * 127)
    rows["c"], rows["s"] = np.round(np.clip(c, 0, 1) * 255), np.round(np.clip(made, 0, 1) * 255)
    with open(os.path.join(OUT, name + ".ship"), "wb") as f:
        f.write(b"FPS2" + struct.pack("<II", len(rows), len(faces)) + rows.tobytes() + np.asarray(faces, "<u4").tobytes())
    return "%-18s %7d triangles" % (name, len(faces))


def grid(rows, cols):
    """Triangles for a sheet of separate strips, where each strip has its own two rows of corners."""
    a = (np.arange(rows)[:, None] * 2 * (cols + 1) + np.arange(cols)[None]).ravel()
    b = a + cols + 1
    return np.concatenate([np.stack([a, a + 1, b + 1], 1), np.stack([a, b + 1, b], 1)])


def tube(name, xs, radius, centre, uv, big, colour, cols=72):
    """Strips with corners of their own, so that the picture can start again on each: Unreal keeps places with few decimals."""
    t = np.linspace(0, 2 * np.pi, cols + 1)
    ring = lambda x: centre(x) + np.stack([np.zeros_like(t), np.cos(t) * radius(t, x), np.sin(t) * radius(t, x)], -1)
    p, n, tan, places, broad, c = [], [], [], [], [], []
    for x0, x1 in zip(xs, xs[1:]):
        base, base2 = np.floor(uv(t, x0).min(0)), np.floor(big(t, x0).min(0))
        for x in (x0, x1):
            here = ring(x)
            e = 0.5 * (xs[1] - xs[0])
            along = ring(x + e) - ring(x - e)
            around = np.gradient(here, axis=0)
            around[0] = around[-1] = here[1] - here[-2]
            out = np.cross(around, along)
            out /= np.linalg.norm(out, axis=-1, keepdims=True)
            inward = centre(x) - here
            out *= np.sign((out * inward).sum(-1, keepdims=True) + 1e-9)
            p.append(here), n.append(out), tan.append(around / np.linalg.norm(around, axis=-1, keepdims=True))
            places.append(uv(t, x) - base), broad.append(big(t, x) - base2), c.append(np.tile(colour(x), (cols + 1, 1)))
    j = lambda a: np.concatenate(a)
    return write(name, j(p), j(n), j(tan), j(places), j(broad), j(c), np.full((len(j(p)), 4), 0.5), grid(len(xs) - 1, cols))


def passage():
    bump = lumps(5, 34, 90)
    flare = lambda x: 1 + 0.55 * smooth(LENGTH - 260, LENGTH, x) ** 2
    radius = lambda t, x: RADIUS * (1.06 + 0.20 * bump(t, x) * (1 - 0.6 * smooth(LENGTH - 500, LENGTH, x))) * flare(x)
    # Whole turns round it, so that the picture meets itself, and wound like a rifle's barrel
    uv = lambda t, x: np.stack([t / (2 * np.pi) * 3 + x / 900, np.full_like(t, x / 300)], -1)
    big = lambda t, x: np.stack([t / (2 * np.pi) * 1 - x / 1500, np.full_like(t, x / 760)], -1)

    def colour(x):
        near = np.exp(-(LENGTH - x) / 620)
        warm = np.array([1.0, 0.62, 0.28]) * near ** 0.8 + np.array([0.5, 0.75, 1.0]) * np.exp(-(LENGTH - x) / 170)
        return np.append(np.clip(warm, 0, 1) ** (1 / 2.2), 0)
    return tube("Passage", np.arange(-96, LENGTH + 1, 16.0), radius, middle, uv, big, colour)


def funnel():
    radius = lambda t, x: np.full_like(t, 0.10 + 0.90 * np.clip(1 + x, 0, None) ** 2.8)
    centre = lambda x: np.array([x, 0.0, 0.0])
    uv = lambda t, x: np.stack([t / (2 * np.pi) * 2 + 0.55 * x, np.full_like(t, x * 0.9)], -1)
    big = lambda t, x: np.stack([t / (2 * np.pi) * 3 + 0.9 * x, np.full_like(t, x * 1.7)], -1)
    # It starts out of nothing in the throat, and frays away at the rim
    colour = lambda x: np.append(np.full(3, float(smooth(-1.0, -0.55, x) * (0.25 + 0.75 * smooth(-0.75, -0.12, x)) * (1 - smooth(-0.07, 0.10, x)))), 0)
    return tube("Funnel", np.linspace(-1, 0.10, 45), radius, centre, uv, big, colour, 96)


def rock(s, at, size, rng, paint):
    """A lump with flat faces."""
    turn = spin(rng.normal(size=3), rng.uniform(0, 360))
    pull = rng.uniform(0.55, 1.35, 3)
    knocks = [(unit(rng.normal(size=3)), rng.uniform(0.62, 0.95)) for _ in range(9)]
    n = 6

    def corner(i, j):
        a, b = (0.5 - i / n) * np.pi, j / (n * 2) * 2 * np.pi
        p = V(np.cos(a) * np.cos(b), np.cos(a) * np.sin(b), np.sin(a))
        for way, deep in knocks:
            p = p - way * max(0.0, p @ way - deep)
        return V(*at) + turn @ (p * pull) * size
    for i in range(n):
        for j in range(n * 2):
            q = [corner(i, j), corner(i, j + 1), corner(i + 1, j + 1), corner(i + 1, j)]
            m = sum(q) / 4
            if i == 0:
                s.tri(q[0], q[2], q[3], paint, out=m - V(*at))
            elif i == n - 1:
                s.tri(q[0], q[1], q[2], paint, out=m - V(*at))
            else:
                s.quad(*q, paint, out=m - V(*at))


def debris():
    s = Ship(83)
    rng = np.random.default_rng(8)
    stone = [Paint(c, 0.05, 0.9, vary=0.05) for c in ("4a4846", "3a3b3d", "57524c")]
    iron = [Paint(c, 0.6, 0.6, vary=0.08) for c in ("4b5054", "5c5a55", "33373a")]

    def spot(x, near, far):
        a = rng.uniform(0, 2 * np.pi)
        r = rng.uniform(near, far) * RADIUS
        return middle(x) + V(0, np.cos(a) * r, np.sin(a) * r)
    for x in np.sort(rng.uniform(150, 4950, 250)):
        size = min(26.0, 1.4 + 2.4 * rng.pareto(1.5))
        rock(s, spot(x, min(0.24 + size / 60, 0.75), 0.92), size, rng, stone[rng.integers(3)])
    # Plate, ribs and pipe, off ships nobody has heard of
    for x in np.sort(rng.uniform(300, 4700, 130)):
        at, turn = spot(x, 0.22, 0.86), spin(rng.normal(size=3), rng.uniform(0, 360))
        kind = rng.random()
        paint = iron[rng.integers(3)]
        if kind < 0.5:
            s.block(at, (rng.uniform(1, 7), rng.uniform(0.8, 4), 0.18), paint, turn, taper=(rng.uniform(0.4, 1), rng.uniform(0.4, 1)))
        elif kind < 0.8:
            s.tube([at - turn[:, 0] * rng.uniform(2, 11), at + turn[:, 1] * rng.uniform(0, 3), at + turn[:, 0] * rng.uniform(2, 11)], 0.35, paint, sides=6)
        else:
            for k in range(7):
                a = k * 0.42
                s.block(at + turn @ V(0, np.cos(a) * 9, np.sin(a) * 9), (0.7, 2.1, 0.5), paint, turn @ spin((1, 0, 0), np.degrees(a) + 90))
    return s


ALL = {"Passage": passage, "Funnel": funnel, "Debris": lambda: debris().save("Debris", reach=6, rays=32)}
