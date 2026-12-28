"""Straight-edged things, made from boxes, tubes and turned shapes instead of being sculpted. Good for scaffolding and signs."""
import numpy as np

from kit import Finish, Mesh, V, turn


def _made(v, f, m, crease=38.0):
    colour = np.concatenate([m.colour, [m.glow, m.metal, m.rough]])
    return Mesh.build(np.array(v, float), np.array(f, int), lambda p: np.tile(colour, (len(p), 1)), crease, ao=False)


def box(at, half, m, rot=None, taper=(1.0, 1.0)):
    c = np.array([[x, y, z] for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)], float) * V(*half)
    top = c[:, 2] > 0
    c[top, 0] *= taper[0]
    c[top, 1] *= taper[1]
    c = c @ (np.eye(3) if rot is None else rot).T + V(*at)
    f = [(0, 1, 3), (0, 3, 2), (4, 6, 7), (4, 7, 5), (0, 4, 5), (0, 5, 1), (2, 3, 7), (2, 7, 6), (0, 2, 6), (0, 6, 4), (1, 5, 7), (1, 7, 3)]
    return _made(c, f, m, 20)


def _ring(at, way, r, sides):
    way = way / np.linalg.norm(way)
    side = np.cross(way, V(0, 0, 1) if abs(way[2]) < 0.9 else V(1, 0, 0))
    side /= np.linalg.norm(side)
    up = np.cross(side, way)
    a = np.arange(sides) / sides * 2 * np.pi
    return at + r * (np.cos(a)[:, None] * side + np.sin(a)[:, None] * up)


def tube(points, radii, m, sides=8, closed=False, crease=50):
    """A pipe through points. radii is one number or one for each."""
    p = np.array(points, float)
    n = len(p)
    r = np.broadcast_to(np.array(radii, float), n)
    v, f = [], []
    for i in range(n):
        way = (p[(i + 1) % n] - p[i - 1]) if closed else p[min(i + 1, n - 1)] - p[max(i - 1, 0)]
        v.append(_ring(p[i], way, r[i], sides))
    v = np.concatenate(v)
    for i in range(n if closed else n - 1):
        for k in range(sides):
            a, b = i * sides + k, i * sides + (k + 1) % sides
            c, d = (a + sides) % (n * sides), (b + sides) % (n * sides)
            f += [(a, c, b), (b, c, d)]
    if not closed:
        v = np.concatenate([v, p[:1], p[-1:]])
        for k in range(sides):
            f += [(n * sides, k, (k + 1) % sides), (n * sides + 1, (n - 1) * sides + (k + 1) % sides, (n - 1) * sides + k)]
    return _made(v, f, m, crease)


def lathe(profile, m, sides=20, at=(0, 0, 0), rot=None, crease=40, paint=None):
    """Turned about Z. profile is (how far out, how high) from the bottom up. paint(k, i) can give another finish to a segment."""
    p = np.array(profile, float)
    a = np.arange(sides) / sides * 2 * np.pi
    v = np.stack([np.outer(p[:, 0], np.cos(a)), np.outer(p[:, 0], np.sin(a)), np.repeat(p[:, 1:], sides, 1)], -1).reshape(-1, 3)
    v = v @ (np.eye(3) if rot is None else rot).T + V(*at)
    groups = {}
    for i in range(len(p) - 1):
        for k in range(sides):
            a0, b0 = i * sides + k, i * sides + (k + 1) % sides
            use = paint(k, i) if paint else m
            groups.setdefault(id(use), (use, []))[1].extend([(a0, b0, b0 + sides), (a0, b0 + sides, a0 + sides)])
    return Mesh.join([_made(v, f, use, crease) for use, f in groups.values()])


def sheet(corners, m, both=True):
    """A flat piece, seen from both sides."""
    c = np.array(corners, float)
    f = [(0, i, i + 1) for i in range(1, len(c) - 1)]
    one = _made(c, f, m)
    return Mesh.join([one, _made(c, [t[::-1] for t in f], m)]) if both else one


def join(*parts):
    return Mesh.join([p for part in parts for p in (part if isinstance(part, (list, tuple)) else [part])])
