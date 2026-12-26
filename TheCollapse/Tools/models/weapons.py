"""Weapons, held at the origin with the business end up Z and the edge facing X."""
from kit import *

WOOD = Finish("6B4526", 0.85, second="2E1B0E", grain=5)
DARKWOOD = Finish("3A2517", 0.8, second="160D07", grain=5)
LEATHER = Finish("5A3A24", 0.75, second="2A180D", grain=3)
IRON = Finish("8D9299", 0.42, 0.85, second="4A4038", grain=7, amount=0.6)
STEEL = Finish("C3CAD3", 0.28, 0.95, second="7C848E", grain=9)
BLACK = Finish("33343C", 0.38, 0.9, second="15151A", grain=8)
GOLD = Finish("E2A83A", 0.3, 0.95, second="8A5A14", grain=6)
BONE = Finish("CFC3A2", 0.7, second="857450", grain=5)
STRING = Finish("D8CDB0", 0.9, amount=0.1)


def grip(s, low, high, r, wrap=LEATHER):
    """Leather wound round a handle."""
    n = int((high - low) / 3.4)
    for i in range(n):
        z = low + (i + 0.5) * (high - low) / n
        s.add(ring((0, 0, z), r, 1.5, axis=2), wrap)


def blade(points, half, edge_soft=0.0):
    """A flat blade in the XZ plane. points is its outline as (x, z), going round."""
    pts = np.array(points, float)

    def flat(p):
        q = p[:, [0, 2]]
        d = np.full(len(p), 1e9)
        inside = np.zeros(len(p), bool)
        for i in range(len(pts)):
            a, b = pts[i], pts[(i + 1) % len(pts)]
            e = b - a
            w = q - a
            t = np.clip((w @ e) / (e @ e), 0, 1)
            d = np.minimum(d, np.linalg.norm(w - t[:, None] * e, axis=-1))
            hit = ((a[1] > q[:, 1]) != (b[1] > q[:, 1])) & (q[:, 0] < (b[0] - a[0]) * (q[:, 1] - a[1]) / (b[1] - a[1] + 1e-12) + a[0])
            inside ^= hit
        return np.where(inside, -d, d)

    def f(p):
        edge = flat(p)
        # Thick in the middle, thin at the edge.
        thick = np.minimum(half, 0.35 + 0.42 * np.maximum(-edge, 0))
        return np.maximum(edge, np.abs(p[:, 1]) - thick) * 0.8
    return f


def pickaxe():
    """Not altogether there: pale, and shining from inside."""
    haft = Finish("4E8ED8", 0.4, glow=0.45, second="1E3C8A", grain=6, amount=0.8)
    head_ = Finish("BFE8FF", 0.2, glow=0.8, second="5AA8F0", grain=9, amount=0.8)
    s = Sculpt()
    s.add(rough(path([(0, 0, -34), (0.8, 0, 5), (-0.6, 0, 40), (0, 0, 74)], [3.1, 2.5, 2.4, 2.9]), 9, 0.5, 1), haft)
    grip(s, -18, 8, 2.4, haft)
    head = [(-40, 0, 53), (-31, 0, 62), (-16, 0, 69), (0, 0, 71), (16, 0, 69), (31, 0, 62), (40, 0, 53)]
    s.add(chiselled(path(head, [0.6, 2.9, 4.4, 5.6, 4.4, 3.2, 2.0]), 7, 1.4, 2), head_)
    s.add(box((0, 0, 70), (6.4, 5.6, 6.2), soft=1.2), head_)
    s.add(ring((0, 0, 62), 3.2, 1.4), head_)
    return s, (-46, -10, -40), (46, 10, 82)


WEAPONS = {"Pickaxe": pickaxe}


def make(name, step=0.9, triangles=2600):
    s, low, high = WEAPONS[name]()
    return s.mesh(low, high, step, triangles)
