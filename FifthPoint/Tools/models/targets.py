"""What is on the far side of the jump in the second mission: rocks to fly round, drones to shoot at, and the missile they are shot with."""
import numpy as np

import parts as P
from shipkit import Paint, Ship, V, spin, unit

AMBER = Paint("ffa030", 0, 0.5, 1.0)
WHITE = Paint("f0ede2", 0.05, 0.6, vary=0.02)
HOT = Paint("e8481c", 0.05, 0.45, vary=0.03)
COAL = Paint("23272a", 0.45, 0.5, vary=0.05)
STEEL = Paint("8a9093", 0.9, 0.30)


def ball(times):
    """A twenty-sided solid with every face cut in four, so many times."""
    g = (1 + 5 ** 0.5) / 2
    v = [V(*p) for p in ((-1, g, 0), (1, g, 0), (-1, -g, 0), (1, -g, 0), (0, -1, g), (0, 1, g), (0, -1, -g), (0, 1, -g), (g, 0, -1), (g, 0, 1), (-g, 0, -1), (-g, 0, 1))]
    f = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2), (10, 7, 6), (7, 1, 8), (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11), (6, 2, 10), (8, 6, 7), (9, 8, 1)]
    v = [unit(p) for p in v]
    for _ in range(times):
        mid, out = {}, []

        def half(a, b):
            k = (min(a, b), max(a, b))
            if k not in mid:
                mid[k] = len(v)
                v.append(unit(v[a] + v[b]))
            return mid[k]
        for a, b, c in f:
            x, y, z = half(a, b), half(b, c), half(c, a)
            out += [(a, x, z), (b, y, x), (c, z, y), (x, y, z)]
        f = out
    return np.array(v), np.array(f)


class Lumps:
    """Smooth noise in three dimensions."""

    def __init__(self, rng):
        self.waves = [(rng.normal(size=3), rng.uniform(0, 2 * np.pi)) for _ in range(22)]

    def at(self, p, size):
        return sum(np.sin(p @ w * size + a) for w, a in self.waves) / 22 ** 0.5


def rock(seed, long, fine):
    """A lump of something that broke off something else: flat where it broke, and pitted ever since."""
    s = Ship(seed, tile=30.0)
    rng = np.random.default_rng(seed)
    v, f = ball(fine)
    noise = Lumps(rng)
    r = 1 + 0.16 * noise.at(v, 1.3) + 0.07 * noise.at(v, 3.4) + 0.028 * (1 - 2 * np.abs(noise.at(v, 7.0))) + 0.012 * noise.at(v, 19.0)
    for _ in range(7):       # where it broke
        way, deep = unit(rng.normal(size=3)), rng.uniform(0.62, 0.92)
        over = np.clip((v * r[:, None]) @ way - deep, 0, None)
        r = r - over * 0.86
    for _ in range(26):      # and what has hit it since
        way, wide = unit(rng.normal(size=3)), 0.07 + 0.20 * rng.random() ** 2.4
        d = np.arccos(np.clip(v @ way, -1, 1)) / wide
        r = r + wide * (np.where(d < 1, 0.42 * (d ** 2 - 1), 0) + 0.16 * np.exp(-((d - 1.05) / 0.22) ** 2))
    p = v * r[:, None] * rng.uniform(0.72, 1.28, 3)
    p = p * (long / np.ptp(p, axis=0).max())
    # Colour goes by height as well: dust lies in the hollows
    n = np.zeros_like(p)
    fn = np.cross(p[f[:, 1]] - p[f[:, 0]], p[f[:, 2]] - p[f[:, 0]])
    fn *= np.sign((fn * p[f].mean(1)).sum(1))[:, None]
    for k in range(3):
        np.add.at(n, f[:, k], fn)
    n /= np.linalg.norm(n, axis=1, keepdims=True)
    shades = [Paint(c, 0.03, 0.95, vary=0.0) for c in ("57524c", "4a4643", "3d3b3a", "6a6157")]
    low = noise.at(v, 2.1) + 0.6 * noise.at(v, 9.0)
    for a, b, c in f:
        q = low[[a, b, c]].mean() + rng.normal() * 0.12
        paint = shades[2 if q < -0.7 else 1 if q < 0.1 else 0 if q < 0.9 else 3]
        s.quad(p[a], p[b], p[c], p[c], paint, (n[a], n[b], n[c], n[c]))
    # Something simpler to bump into
    cv, cf = ball(min(fine, 3))
    from scipy.spatial import cKDTree
    near = cKDTree(v).query(cv)[1]
    for a, b, c in cf:
        s.solid.append((p[near[a]], p[near[b]], p[near[c]]))
    return s


def drone():
    """A target. Three panels round a frame, loud enough to see, with a lamp that goes green when it has had enough."""
    s = Ship(31, tile=4.0)
    P.armoured(s, [P.cham(-3.2, 0.9, 0.9, 0.34), P.cham(-2.4, 1.25, 1.25, 0.44), P.cham(1.6, 1.25, 1.25, 0.44), P.cham(3.0, 0.7, 0.7, 0.26)], [(3, HOT), (2, WHITE)], greeble=0.06)
    for k in range(4):
        a = k * np.pi / 2 + np.pi / 4
        o, w = V(0, np.cos(a), np.sin(a)), V(0, -np.sin(a), np.cos(a))
        rot = np.stack([V(1, 0, 0), w, o], 1)
        s.tube([V(-0.6, 0, 0) + o * 1.1, V(-0.6, 0, 0) + o * 4.0], 0.10, STEEL, sides=6)
        for q, paint in ((-1.2, WHITE), (0.0, HOT), (1.2, WHITE)):
            s.block(V(-0.6, 0, 0) + o * 4.2 + V(q, 0, 0), (0.58, 1.5, 0.07), paint, rot)
        s.block(V(-0.6, 0, 0) + o * 4.1, (1.9, 0.10, 0.10), STEEL, rot)
        P.jets(s, V(1.7, 0, 0) + o * 1.32, o, 0.7, COAL)
        P.jets(s, V(-2.5, 0, 0) + o * 1.40, o, 0.7, COAL)
    P.bell(s, (-3.2, 0, 0), 0.62, 1.3)
    s.block((3.05, 0, 0), (0.10, 0.34, 0.34), COAL)
    s.turned((3.1, 0, 0), (1, 0, 0), [(0.0, 0.30), (0.2, 0.26), (0.32, 0.0)], AMBER, sides=14)
    return s


def missile():
    """Three metres, one engine, and jets at the front to turn it, because there is nothing out here for a fin to push on."""
    s = Ship(33, tile=2.0)
    s.turned((-1.5, 0, 0), (1, 0, 0), [(0, 0.13), (0.05, 0.17), (2.1, 0.17), (2.2, 0.15), (2.6, 0.15), (2.9, 0.09), (3.0, 0.0)], [COAL, WHITE, STEEL, Paint("2f8fd0", 0.1, 0.4), COAL, COAL], sides=16)
    s.turned((-1.5, 0, 0), (-1, 0, 0), [(0, 0.10), (0.22, 0.14), (0.22, 0.12), (0.02, 0.05)], [STEEL, STEEL, COAL], sides=16)
    for x in (-0.9, 0.35):
        s.turned((x, 0, 0), (1, 0, 0), [(0, 0.172), (0.0, 0.178), (0.07, 0.178), (0.07, 0.172)], Paint("e8a01c", 0.1, 0.5), sides=16)
    for k in range(4):
        a = k * np.pi / 2
        s.block((0.9, np.cos(a) * 0.18, np.sin(a) * 0.18), (0.07, 0.035, 0.035), COAL)
    return s


def rail():
    """What a fighter is thrown out along. X is the way out, and it starts under the middle of the ship. The cradle has already let go."""
    s = Ship(37, tile=4.0)
    for side in (-1, 1):
        s.block((18, side * 1.15, -0.55), (31, 0.16, 0.30), STEEL)
        s.block((18, side * 1.15, -0.20), (31, 0.26, 0.06), WHITE)
        for k in range(16):
            s.block((-11 + k * 3.9, side * 1.15, -1.9), (0.22, 0.20, 1.1), COAL)
            s.block((-11 + k * 3.9, side * 1.62, -0.42), (0.55, 0.12, 0.10), AMBER)
    for k in range(16):
        s.block((-11 + k * 3.9, 0, -0.75), (0.16, 1.15, 0.12), COAL)
    # The coils that do the pushing, and the block it stops against
    s.block((18, 0, -0.95), (31, 0.42, 0.16), HOT)
    s.block((-13.5, 0, -0.2), (0.9, 1.7, 1.1), HOT)
    s.block((49.4, 0, -0.55), (0.5, 1.6, 0.5), HOT)
    return s


ALL = {"RockA": lambda: rock(101, 430, 5).save("RockA", reach=40, rays=48), "RockB": lambda: rock(107, 210, 5).save("RockB", reach=22, rays=48), "RockC": lambda: rock(113, 120, 5).save("RockC", reach=14, rays=48),
       "Drone": lambda: drone().save("Drone", reach=1.6, rays=48), "Missile": lambda: missile().save("Missile", reach=0.5, rays=32), "Rail": lambda: rail().save("Rail", reach=2, rays=48)}
