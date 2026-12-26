"""A small sculpting kit: shapes are blended as distance fields, then turned into meshes.

Every shape is a function from points (N, 3) to a distance, plus a finish: colour, how much it
glows, how metallic and how rough it is. Units are Unreal's: 100 to a block. Z is up.
"""
import os
import struct

import numpy as np
from skimage import measure
import fast_simplification
from embreex import rtcore_scene as rtcs
from embreex.mesh_construction import TriangleMesh

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Content", "Models")


def hexcol(text):
    """RRGGBB as linear light."""
    c = np.array([int(text[i:i + 2], 16) for i in (0, 2, 4)]) / 255.0
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


class Finish:
    def __init__(self, colour, rough=0.8, metal=0.0, glow=0.0, second=None, grain=8.0, amount=0.5):
        self.colour = hexcol(colour)
        self.second = hexcol(second) if second else self.colour * 0.55
        # There is no sky to reflect down here, so full metal would come out black.
        self.rough, self.metal, self.glow, self.grain, self.amount = rough, metal * 0.6, glow, grain, amount


# ---- Noise --------------------------------------------------------------------------

def _hash(i, seed):
    h = (i[..., 0] * 374761393 + i[..., 1] * 668265263 + i[..., 2] * 2147483647 + seed * 1274126177) & 0xFFFFFFFF
    h = ((h ^ (h >> 13)) * 1274126177) & 0xFFFFFFFF
    return ((h ^ (h >> 16)) & 0xFFFF) / 65535.0


def noise(p, size, seed=0):
    """Smooth noise from -1 to 1 with lumps about size across."""
    q = p / size
    i = np.floor(q).astype(np.int64)
    f = q - i
    f = f * f * (3 - 2 * f)
    total = 0.0
    for dx in (0, 1):
        for dy in (0, 1):
            for dz in (0, 1):
                w = np.abs(1 - dx - f[..., 0]) * np.abs(1 - dy - f[..., 1]) * np.abs(1 - dz - f[..., 2])
                total = total + w * _hash(i + np.array([dx, dy, dz]), seed)
    return total * 2 - 1


def cells(p, size, seed=0):
    """Distance to the nearest and second nearest of scattered points: for cracks and facets."""
    q = p / size
    i = np.floor(q).astype(np.int64)
    first = np.full(p.shape[0], 9.0)
    second = np.full(p.shape[0], 9.0)
    owner = np.zeros(p.shape[0])
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for dz in (-1, 0, 1):
                c = i + np.array([dx, dy, dz])
                at = c + np.stack([_hash(c, seed + k) for k in range(3)], -1)
                d = np.linalg.norm(at - q, axis=-1)
                near = d < first
                second = np.where(near, first, np.minimum(second, d))
                owner = np.where(near, _hash(c, seed + 9), owner)
                first = np.where(near, d, first)
    return first * size, second * size, owner


# ---- Shapes: each returns a function of points ----------------------------------------

def V(*a):
    return np.array(a, float)


def ball(at, r):
    at, r = V(*at), np.broadcast_to(np.array(r, float), 3)

    def f(p):
        q = (p - at)
        k0 = np.linalg.norm(q / r, axis=-1)
        k1 = np.linalg.norm(q / (r * r), axis=-1)
        return np.where(k0 < 1e-6, -r.min(), k0 * (k0 - 1) / np.maximum(k1, 1e-9))
    return f


def rod(a, b, ra, rb=None):
    """A round bar from a to b that can taper."""
    a, b = V(*a), V(*b)
    rb = ra if rb is None else rb

    def f(p):
        ab = b - a
        t = np.clip(((p - a) @ ab) / (ab @ ab), 0, 1)
        return np.linalg.norm(p - a - t[:, None] * ab, axis=-1) - (ra + (rb - ra) * t)
    return f


def path(points, radii):
    """Bars joined end to end."""
    parts = [rod(points[i], points[i + 1], radii[i], radii[i + 1]) for i in range(len(points) - 1)]
    return lambda p: np.min([f(p) for f in parts], axis=0)


def box(at, half, turn=None, soft=0.0):
    at, half = V(*at), V(*half)
    turn = np.eye(3) if turn is None else turn

    def f(p):
        q = np.abs((p - at) @ turn) - (half - soft)
        return np.linalg.norm(np.maximum(q, 0), axis=-1) + np.minimum(q.max(-1), 0) - soft
    return f


def disc(at, r, half, axis=2, soft=0.0):
    """A cylinder lying along one axis."""
    at = V(*at)
    others = [i for i in range(3) if i != axis]

    def f(p):
        q = p - at
        d = np.stack([np.linalg.norm(q[:, others], axis=-1) - r + soft, np.abs(q[:, axis]) - half + soft], -1)
        return np.minimum(d.max(-1), 0) + np.linalg.norm(np.maximum(d, 0), axis=-1) - soft
    return f


def ring(at, r, thick, axis=2, squash=(1, 1)):
    at = V(*at)
    others = [i for i in range(3) if i != axis]

    def f(p):
        q = p - at
        flat = np.linalg.norm(q[:, others] / np.array(squash), axis=-1) - r
        return np.hypot(flat, q[:, axis]) - thick
    return f


def turn(axis, degrees):
    a = np.radians(degrees)
    c, s = np.cos(a), np.sin(a)
    x, y, z = np.array(axis, float) / np.linalg.norm(axis)
    return np.array([[c + x * x * (1 - c), x * y * (1 - c) - z * s, x * z * (1 - c) + y * s],
                     [y * x * (1 - c) + z * s, c + y * y * (1 - c), y * z * (1 - c) - x * s],
                     [z * x * (1 - c) - y * s, z * y * (1 - c) + x * s, c + z * z * (1 - c)]])


def moved(f, at=(0, 0, 0), rot=None, scale=1.0):
    at = V(*at)
    rot = np.eye(3) if rot is None else rot
    return lambda p: f(((p - at) @ rot) / scale) * scale


def cut(f, g, soft=0.0):
    """f with g taken out."""
    return lambda p: smax(f(p), -g(p), soft)


def both(f, g, soft=0.0):
    return lambda p: smax(f(p), g(p), soft)


def melt(f, g, soft):
    """Two shapes run together."""
    def h(p):
        a, b = f(p), g(p)
        t = np.clip(0.5 + 0.5 * (b - a) / soft, 0, 1)
        return b + (a - b) * t - soft * t * (1 - t)
    return h


def outline(points):
    """Distance to a shape drawn on paper. points go round it."""
    pts = np.array(points, float)

    def f(q):
        d = np.full(len(q), 1e9)
        inside = np.zeros(len(q), bool)
        for a, b in zip(pts, np.roll(pts, -1, 0)):
            e, w = b - a, q - a
            t = np.clip((w @ e) / (e @ e), 0, 1)
            d = np.minimum(d, np.linalg.norm(w - t[:, None] * e, axis=-1))
            hit = ((a[1] > q[:, 1]) != (b[1] > q[:, 1])) & (q[:, 0] < (b[0] - a[0]) * (q[:, 1] - a[1]) / (b[1] - a[1] + 1e-12) + a[0])
            inside ^= hit
        return np.where(inside, -d, d)
    return f


def spun(points, at=(0, 0, 0), soft=0.0):
    """Turned on a lathe: points are (how far out, how high), going round what is solid."""
    at, flat = V(*at), outline(points)
    return lambda p: flat(np.stack([np.linalg.norm((p - at)[:, :2], axis=-1), (p - at)[:, 2]], -1)) - soft


def vessel(points, thick, floor=2.0):
    """The profile for spun of something you can pour into. points are its outside from the bottom up."""
    pts = np.array(points, float)
    way = np.gradient(pts, axis=0)
    way /= np.linalg.norm(way, axis=-1, keepdims=True)
    inner = pts + np.stack([-way[:, 1], way[:, 0]], -1) * thick
    inner = inner[inner[:, 1] > pts[0, 1] + floor]
    inner[-1, 1] = pts[-1, 1]
    low = pts[0, 1] + floor
    return [(0, pts[0, 1]), *map(tuple, pts), *map(tuple, inner[::-1]), (max(inner[0, 0] - 0.4, 0.5), low), (0, low)]


def curve(points, count=24, closed=False):
    """A smooth line through points."""
    pts = np.array(points, float)
    n = len(pts)
    get = (lambda i: pts[i % n]) if closed else (lambda i: pts[min(max(i, 0), n - 1)])
    out = []
    for at in np.linspace(0, n if closed else n - 1, count):
        i = min(int(at), n - (1 if closed else 2))
        u = at - i
        a, b, c, d = (get(i + k) for k in (-1, 0, 1, 2))
        out.append(0.5 * (2 * b + (c - a) * u + (2 * a - 5 * b + 4 * c - d) * u * u + (3 * b - a - 3 * c + d) * u ** 3))
    return out


def shell(f, thick):
    return lambda p: np.abs(f(p)) - thick


def roughened(f, change, depth):
    """f moved in and out by up to depth. Only worked out close to the surface, where it matters."""
    def g(p):
        d = np.array(f(p), float)
        near = np.abs(d) < depth * 1.5 + 8
        if near.any():
            d[near] += change(p[near])
        return d
    return g


def rough(f, size, depth, seed=0):
    return roughened(f, lambda p: depth * noise(p, size, seed), depth)


def chiselled(f, size, depth, seed=0):
    """Broken into flat facets, like knapped stone."""
    return roughened(f, lambda p: depth * (cells(p, size, seed)[0] / size - 0.45), depth)


def smax(a, b, k):
    if k <= 0:
        return np.maximum(a, b)
    h = np.clip(0.5 - 0.5 * (b - a) / k, 0, 1)
    return b + (a - b) * h + k * h * (1 - h)


def mirror(f):
    """The same on both sides of X = 0."""
    return lambda p: f(p * np.array([1, 1, 1]) * np.where(p[:, :1] < 0, np.array([[-1, 1, 1]]), 1))


# ---- Sculptures -----------------------------------------------------------------------

class Sculpt:
    """Shapes with finishes. Later ones cover earlier ones where they meet."""

    def __init__(self):
        self.parts = []

    def add(self, f, finish, blend=0.0):
        self.parts.append((f, finish, blend))
        return self

    def field(self, p):
        total = None
        for f, _, blend in self.parts:
            d = f(p)
            if total is None:
                total = d
            elif blend > 0:
                h = np.clip(0.5 + 0.5 * (d - total) / blend, 0, 1)
                total = d + (total - d) * h - blend * h * (1 - h)
            else:
                total = np.minimum(total, d)
        return total

    def finish(self, p):
        """Colour, glow, metal and roughness at each point, from the nearest part."""
        dist = np.stack([f(p) for f, _, _ in self.parts], 0)
        # Ties go to the later part.
        dist = dist - np.arange(len(self.parts))[:, None] * 1e-3
        who = dist.argmin(0)
        out = np.zeros((len(p), 6))
        for k, (_, m, _) in enumerate(self.parts):
            w = who == k
            if not w.any():
                continue
            t = np.clip(0.5 + 0.5 * noise(p[w], m.grain, 7 + k) + 0.25 * noise(p[w], m.grain * 0.35, 70 + k), 0, 1)[:, None] * m.amount
            out[w, :3] = m.colour * (1 - t) + m.second * t
            out[w, 3], out[w, 4], out[w, 5] = m.glow, m.metal, m.rough
        return out

    def mesh(self, low, high, step, triangles, crease=38.0, ao=True, weather=0.35):
        low, high = V(*low), V(*high)
        n = np.ceil((high - low) / step).astype(int) + 1
        axes = [low[i] + step * np.arange(n[i]) for i in range(3)]
        grid = np.stack(np.meshgrid(*axes, indexing="ij"), -1).reshape(-1, 3)
        d = np.concatenate([self.field(part) for part in np.array_split(grid, max(1, len(grid) // 400000))]).reshape(n)
        d = np.pad(d, 1, constant_values=step)
        v, f, _, _ = measure.marching_cubes(d, 0.0)
        v = low + (v - 1) * step
        for hard in (4, 6, 8, 10):
            if len(f) > triangles * 1.25:
                v, f = fast_simplification.simplify(v.astype(np.float32), f.astype(np.int32), target_count=triangles, agg=hard)
                v = v.astype(float)
        # Outwards means away from the inside of the field.
        a, b, c = v[f[:, 0]], v[f[:, 1]], v[f[:, 2]]
        nor = np.cross(b - a, c - a)
        mid = (a + b + c) / 3
        unit = nor / np.maximum(np.linalg.norm(nor, axis=-1, keepdims=True), 1e-9)
        if np.mean(self.field(mid + unit * step * 0.5) - self.field(mid - unit * step * 0.5)) < 0:
            f = f[:, ::-1]
        return Mesh.build(v, f, self.finish, crease, ao, weather)

    def carve(self, low, high, step, triangles, crease=38.0, weather=0.35):
        """A sharper way to make a mesh, for things people made: rims, cuts and corners come out straight. Every finish
        gets a surface of its own, so where two meet the line between them is clean as well."""
        low, high = V(*low), V(*high)
        groups = {}
        for f, m, blend in self.parts:
            key = (*m.colour, *m.second, m.rough, m.metal, m.glow, m.grain, m.amount)
            groups.setdefault(key, Sculpt()).add(f, m, blend)
        groups = list(groups.values())
        # Where two would lie in the same place, the later one stands proud of the earlier.
        fields = [lambda p, s=s, k=k: s.field(p) - 0.03 * k for k, s in enumerate(groups)]
        # They are thinned out all in one go, set side by side, so the triangles go wherever they are needed most. Close to
        # the origin, because the sums lose their accuracy further out.
        room, centre = high - low + 4, (low + high) / 2
        places = sorted(np.ndindex(5, 5, 5), key=lambda c: np.linalg.norm((np.array(c) - 2) * room))
        places = np.array(places[:len(fields)]) - 2
        v, f, base = [], [], 0
        for k, field in enumerate(fields):
            points, faces = contour(field, low, high, step)
            v.append(points - centre + places[k] * room), f.append(faces + base)
            base += len(points)
        whole, all_ = np.concatenate(v).astype(np.float32), np.concatenate(f).astype(np.int32)

        def simpler(count):
            v, f = thinned(whole, all_, count)
            spot = np.round(v / room).astype(int)
            own = (spot[f[:, 0]][:, None] == places[None]).all(-1).argmax(1)
            v = v - spot * room + centre
            # Nobody will see what is buried in something else.
            seen = np.ones(len(f), bool)
            if len(fields) > 1:
                a, b, c = v[f[:, 0]], v[f[:, 1]], v[f[:, 2]]
                spots = np.concatenate([a, b, c, (a + b) / 2, (b + c) / 2, (c + a) / 2, (a + b + c) / 3])
                depth = np.stack([field(spots) for field in fields], 0)
                depth[np.tile(own, 7), np.arange(len(spots))] = 1e9
                seen = depth.min(0).reshape(7, -1).max(0) > -0.1
            return v, f[seen], own[seen]
        v, f, own = simpler(triangles)
        if len(f) < triangles * 0.9:
            v, f, own = simpler(int(triangles * min(triangles / len(f), 1.8)))
        parts = []
        for k, group in enumerate(groups):
            mine = f[own == k]
            if len(mine):
                parts.append(Mesh.build(v, mine, group.finish, crease, ao=False))
        return Mesh.join(parts).shade(weather, rays=96)


def thinned(v, f, count):
    """Down to about count triangles, gently at first so that thin things last."""
    v, f, hard = v.astype(np.float32), f.astype(np.int32), 4
    while len(f) > count * 1.05 and hard < 11:
        before = len(f)
        v, f = fast_simplification.simplify(v, f, target_count=count, agg=hard)
        hard += len(f) > before * 0.8
    return v.astype(float), f


def contour(field, low, high, step):
    """The surface of a field, with one point in every cell it passes through, put where the faces there meet."""
    # Off to one side a little: shapes that lie exactly along the grid come out full of slivers.
    low = low - V(0.137, 0.211, 0.173) * step
    n = np.ceil((high - low) / step).astype(int) + 1
    axes = [low[i] + step * np.arange(n[i]) for i in range(3)]
    grid = np.stack(np.meshgrid(*axes, indexing="ij"), -1).reshape(-1, 3)
    d = np.concatenate([field(part) for part in np.array_split(grid, max(1, len(grid) // 300000))]).reshape(n)
    inside = d < 0
    around = {0: ((0, 0, 0), (0, -1, 0), (0, -1, -1), (0, 0, -1)), 1: ((0, 0, 0), (0, 0, -1), (-1, 0, -1), (-1, 0, 0)), 2: ((0, 0, 0), (-1, 0, 0), (-1, -1, 0), (0, -1, 0))}
    points, quads = [], []
    for axis in range(3):
        side = np.eye(3, dtype=int)[axis]
        a = inside[tuple(slice(1, n[i] - 1) for i in range(3))]
        b = inside[tuple(slice(1 + side[i], n[i] - 1 + side[i]) for i in range(3))]
        at = np.argwhere(a != b) + 1
        if not len(at):
            continue
        into = inside[tuple(at.T)]
        lo, hi = low + at * step, low + (at + side) * step
        lo, hi = np.where(into[:, None], lo, hi), np.where(into[:, None], hi, lo)
        for _ in range(9):
            mid = (lo + hi) / 2
            within = (field(mid) < 0)[:, None]
            lo, hi = np.where(within, mid, lo), np.where(within, hi, mid)
        points.append((lo + hi) / 2)
        quad = np.stack([at + V(*o).astype(int) for o in around[axis]], 1)
        quads.append(np.where(into[:, None, None], quad, quad[:, ::-1]))
    if not points:
        return np.zeros((0, 3)), np.zeros((0, 3), int)
    points, quads = np.concatenate(points), np.concatenate(quads)
    small = step * 0.02
    normal = np.stack([field(points + small * e) - field(points - small * e) for e in np.eye(3)], -1)
    normal /= np.maximum(np.linalg.norm(normal, axis=-1, keepdims=True), 1e-9)
    # Each crossing pulls on the four cells round it.
    cell, which = np.unique(np.ravel_multi_index(quads.reshape(-1, 3).T, n), return_inverse=True)
    which = which.reshape(-1)
    pull, spot = np.repeat(normal, 4, 0), np.repeat(points, 4, 0)
    count = np.bincount(which)[:, None]
    total = lambda values: np.stack([np.bincount(which, values[:, i]) for i in range(values.shape[1])], -1)
    middle = total(spot) / count
    square = total((pull[:, :, None] * pull[:, None, :]).reshape(-1, 9)).reshape(-1, 3, 3)
    wanted = total(pull * ((spot - middle[which]) * pull).sum(-1, keepdims=True))
    size, way = np.linalg.eigh(square)
    size = np.where(size > 0.06 * size[:, -1:], 1 / np.maximum(size, 1e-9), 0)
    move = np.einsum("nij,nj,nkj,nk->ni", way, size, way, wanted)
    corner = low + np.stack(np.unravel_index(cell, n), -1) * step
    v = np.clip(middle + move, corner, corner + step)
    q = which.reshape(-1, 4)
    # Fold each square the way that leaves it flatter.
    a, b, c, e = (v[q[:, i]] for i in range(4))
    face = lambda x, y, z: np.cross(y - x, z - x)
    unit = lambda x: x / np.maximum(np.linalg.norm(x, axis=-1, keepdims=True), 1e-9)
    one = (unit(face(a, b, c)) * unit(face(a, c, e))).sum(-1)
    two = (unit(face(b, c, e)) * unit(face(b, e, a))).sum(-1)
    f = np.where((one >= two)[:, None, None], np.stack([q[:, [0, 1, 2]], q[:, [0, 2, 3]]], 1), np.stack([q[:, [1, 2, 3]], q[:, [1, 3, 0]]], 1)).reshape(-1, 3)
    f = f[(f[:, 0] != f[:, 1]) & (f[:, 1] != f[:, 2]) & (f[:, 0] != f[:, 2])]
    a, b, c = v[f[:, 0]], v[f[:, 1]], v[f[:, 2]]
    out = np.cross(b - a, c - a)
    mid = (a + b + c) / 3
    way = out / np.maximum(np.linalg.norm(out, axis=-1, keepdims=True), 1e-9) * step * 0.5
    return v, f if np.mean(field(mid + way) - field(mid - way)) > 0 else f[:, ::-1]


class Mesh:
    def __init__(self, v, n, look, f):
        self.v, self.n, self.look, self.f = v, n, look, f

    @staticmethod
    def build(v, f, finish, crease=38.0, ao=True, weather=0.35):
        a, b, c = v[f[:, 0]], v[f[:, 1]], v[f[:, 2]]
        area = np.cross(b - a, c - a)
        size = np.linalg.norm(area, axis=-1)
        keep = size > 1e-6
        f, area, size = f[keep], area[keep], size[keep]
        flat = area / size[:, None]
        # Smooth across gentle bends, hard at sharp ones.
        touching = [[] for _ in range(len(v))]
        for t, tri in enumerate(f):
            for i in tri:
                touching[i].append(t)
        limit = np.cos(np.radians(crease))
        nor = np.zeros((len(f), 3, 3))
        for t, tri in enumerate(f):
            for k, i in enumerate(tri):
                near = [o for o in touching[i] if flat[o] @ flat[t] > limit]
                s = area[near].sum(0)
                nor[t, k] = s / max(np.linalg.norm(s), 1e-9)
        pos = v[f].reshape(-1, 3)
        nor = nor.reshape(-1, 3)
        # Look a little inside each triangle, so two finishes meet at an edge instead of smearing into each other.
        middle = np.repeat(v[f].mean(1), 3, 0)
        look = finish(pos * 0.6 + middle * 0.4)
        kinds = look[:, 3:].reshape(-1, 3, 3)
        torn = np.repeat(np.ptp(kinds, axis=1).max(-1) > 0.02, 3)
        if torn.any():
            look[torn] = finish(middle[torn])
        own = look[:, 3:].round(2) @ V(1, 10, 100) + (look[:, :3] * V(4, 5, 6)).sum(-1).round(1)
        key = np.round(np.concatenate([pos * 100, nor * 60, own[:, None] * 100], -1)).astype(np.int64)
        _, first, back = np.unique(key, axis=0, return_index=True, return_inverse=True)
        pos, nor, look, idx = pos[first], nor[first], look[first], back.reshape(-1, 3)
        m = Mesh(pos, nor, look, idx)
        if ao:
            m.shade(weather)
        return m

    def shade(self, weather=0.35, reach=None, rays=48):
        """Darkens corners the light does not get into, and rubs the edges lighter."""
        reach = reach or 0.35 * np.linalg.norm(self.v.max(0) - self.v.min(0))
        rng = np.random.default_rng(3)
        d = rng.normal(size=(rays, 3))
        d /= np.linalg.norm(d, axis=-1, keepdims=True)
        scene = rtcs.EmbreeScene()
        TriangleMesh(scene, self.v[self.f].astype(np.float32))
        open_ = np.zeros(len(self.v))
        for k in range(rays):
            way = d[k] + self.n * 1.02
            way /= np.linalg.norm(way, axis=-1, keepdims=True)
            hit = scene.run((self.v + self.n * reach * 0.004).astype(np.float32), way.astype(np.float32), dists=np.full(len(self.v), reach, np.float32), query="OCCLUDED")
            open_ += (hit < 0) if hit.min() < 0 else (hit == 0)
        open_ /= rays
        self.look[:, :3] *= (0.30 + 0.70 * open_ ** 1.3)[:, None] * np.where(self.look[:, 3:4] > 0, 0, 1) + np.where(self.look[:, 3:4] > 0, 1, 0)
        self.open = open_
        # Worn edges: where neighbours fall away from the normal.
        if weather > 0:
            bend = np.zeros(len(self.v))
            count = np.zeros(len(self.v))
            for i, j in ((0, 1), (1, 2), (2, 0)):
                e = self.v[self.f[:, j]] - self.v[self.f[:, i]]
                e /= np.maximum(np.linalg.norm(e, axis=-1, keepdims=True), 1e-9)
                np.add.at(bend, self.f[:, i], -(e * self.n[self.f[:, i]]).sum(-1))
                np.add.at(count, self.f[:, i], 1)
            bend = np.clip(bend / np.maximum(count, 1), 0, 0.6) / 0.6
            lift = 1 + weather * 1.6 * bend * (self.look[:, 3] <= 0)
            self.look[:, :3] = np.clip(self.look[:, :3] * lift[:, None], 0, 1)
        return self

    def moved(self, at=(0, 0, 0), rot=None, scale=1.0):
        rot = np.eye(3) if rot is None else rot
        return Mesh(self.v * scale @ rot.T + V(*at), self.n @ rot.T, self.look.copy(), self.f.copy())

    @staticmethod
    def join(parts):
        v, n, l, f, base = [], [], [], [], 0
        for m in parts:
            v.append(m.v), n.append(m.n), l.append(m.look), f.append(m.f + base)
            base += len(m.v)
        return Mesh(np.concatenate(v), np.concatenate(n), np.concatenate(l), np.concatenate(f))

    def save(self, name):
        """Read by CollapseMesh.cpp. Colours are stored as sRGB bytes."""
        os.makedirs(OUT, exist_ok=True)
        c = np.clip(self.look[:, :3], 0, 1)
        c = np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)
        assert len(self.v) < 65536, name + " is too big"
        rows = np.zeros(len(self.v), dtype=[("p", "<f4", 3), ("n", "i1", 4), ("c", "u1", 4), ("s", "u1", 4)])
        rows["p"] = self.v
        rows["n"][:, :3] = np.round(self.n * 127)
        rows["c"][:, :3] = np.round(c * 255)
        rows["c"][:, 3] = np.round(np.clip(self.look[:, 3], 0, 1) * 255)
        rows["s"][:, 0] = np.round(np.clip(self.look[:, 4], 0, 1) * 255)
        rows["s"][:, 1] = np.round(np.clip(self.look[:, 5], 0, 1) * 255)
        with open(os.path.join(OUT, name + ".mesh"), "wb") as out:
            out.write(b"CMSH" + struct.pack("<II", len(self.v), len(self.f)))
            out.write(rows.tobytes())
            out.write(self.f.astype("<u2").tobytes())
        return self
