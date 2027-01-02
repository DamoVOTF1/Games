"""Builds ships out of hull sections, armour plates and small machinery, and writes them for the game.

Metres. X is forwards, Y is right and Z is up, the way Unreal has it (left-handed).

A hull is a loft: a row of cross-sections along X. plated() covers each face of one in separate armour plates with gaps between
them, at sizes a person could make sense of, which is most of what makes something look 800 metres long. The corners of the cross-sections are
rounded off first, and the hull runs smoothly from one to the next, so the plates are curved where it is (see Skin).
"""
import os
import struct

import numpy as np
from PIL import Image, ImageDraw, ImageFont

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Content", "Models")


def V(*a):
    return np.array(a, float)


def linear(text):
    """RRGGBB as linear light."""
    c = np.array([int(text[i:i + 2], 16) for i in (0, 2, 4)]) / 255.0
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def packed(rows, faces):
    """A model as the game reads it. The bytes of the corners are sorted by which byte they are, and each index is how much further on it is
    than the last one, because that zips to half the size."""
    faces = np.asarray(faces, np.int64).ravel()
    return b"FPS3" + struct.pack("<II", len(rows), len(faces) // 3) + np.frombuffer(rows.tobytes(), "u1").reshape(len(rows), -1).T.tobytes() + np.diff(faces, prepend=0).astype("<i4").tobytes()


class Paint:
    """What something is made of. glow above 0 makes it shine by that much of its own colour."""

    def __init__(self, colour, metal=0.0, rough=0.55, glow=0.0, vary=0.10, detail=1.0):
        self.colour, self.metal, self.rough, self.glow, self.vary, self.detail = linear(colour), metal, rough, glow, vary, detail

    def dyed(self, by):
        p = Paint("000000", self.metal, self.rough, self.glow, self.vary, self.detail)
        p.colour = np.clip(self.colour * by, 0, 1)
        return p


def unit(v):
    return v / max(np.linalg.norm(v), 1e-12)


def spin(axis, degrees):
    a = np.radians(degrees)
    c, s = np.cos(a), np.sin(a)
    x, y, z = unit(np.array(axis, float))
    return np.array([[c + x * x * (1 - c), x * y * (1 - c) - z * s, x * z * (1 - c) + y * s],
                     [y * x * (1 - c) + z * s, c + y * y * (1 - c), y * z * (1 - c) - x * s],
                     [z * x * (1 - c) - y * s, z * y * (1 - c) + x * s, c + z * z * (1 - c)]])


class Skin:
    """The smooth surface that goes through a row of cross-sections, with their corners taken off. Each face of it starts with the bend at its
    first corner and then runs flat to where the next bend starts. u goes round the ship across one face, and v along it from one section to the next."""
    ARC = 4

    def __init__(self, sections, share, most):
        s = np.array(sections, float)
        count, m = s.shape[:2]
        before, after = np.roll(s, 1, 1), np.roll(s, -1, 1)
        into, away = s - before, after - s
        li, la = np.linalg.norm(into, axis=-1), np.linalg.norm(away, axis=-1)
        into, away = into / np.maximum(li, 1e-9)[..., None], away / np.maximum(la, 1e-9)[..., None]
        off = np.minimum(np.minimum(li, la) * share, most)[..., None]
        start, end = s - into * off, s + away * off
        t = np.linspace(0, 1, self.ARC + 1)[None, None, :, None]
        bend = start[:, :, None] * (1 - t) ** 2 + 2 * s[:, :, None] * t * (1 - t) + end[:, :, None] * t ** 2
        lean = into[:, :, None] * (1 - t) + away[:, :, None] * t
        # The last node of a face is the first one of the next
        self.nodes = np.concatenate([bend, np.roll(start, -1, 1)[:, :, None]], 2)
        self.leans = np.concatenate([lean, away[:, :, None]], 2)
        self.outline = [np.concatenate(list(ring[:, :-1])) for ring in self.nodes]
        self.middles = bend[:, :, self.ARC // 2]
        # Smooth along the ship, and never past what is on either side
        gone = np.concatenate([[0], np.cumsum(np.maximum(np.linalg.norm(np.diff(s.mean(1), axis=0), axis=-1), 1e-6))])
        self.gone, self.count = gone, count
        h = np.diff(gone)[:, None, None, None]
        d = np.diff(self.nodes, axis=0) / h
        g = np.zeros_like(self.nodes)
        g[0], g[-1] = d[0], d[-1]
        if count > 2:
            a, b = d[:-1], d[1:]
            w1, w2 = 2 * h[1:] + h[:-1], h[1:] + 2 * h[:-1]
            with np.errstate(divide="ignore", invalid="ignore"):
                mean = (w1 + w2) / (w1 / a + w2 / b)
            g[1:-1] = np.where(a * b > 0, np.nan_to_num(mean), 0.0)
        self.slopes = g
        length = np.linalg.norm(np.diff(self.nodes, axis=2), axis=-1)
        length = (length[:-1] + length[1:]) / 2
        far = np.concatenate([np.zeros(length.shape[:2] + (1,)), np.cumsum(length, -1)], -1)
        self.us = far / np.maximum(far[..., -1:], 1e-9)
        self.wide = far[..., -1]

    def line(self, i, k, v):
        """All the nodes of one face at one v, and which way they go along the ship."""
        h = self.gone[i + 1] - self.gone[i]
        a, b, ga, gb = self.nodes[i, k], self.nodes[i + 1, k], self.slopes[i, k] * h, self.slopes[i + 1, k] * h
        v2, v3 = v * v, v * v * v
        at = a * (2 * v3 - 3 * v2 + 1) + ga * (v3 - 2 * v2 + v) + b * (3 * v2 - 2 * v3) + gb * (v3 - v2)
        go = a * (6 * v2 - 6 * v) + ga * (3 * v2 - 4 * v + 1) + b * (6 * v - 6 * v2) + gb * (3 * v2 - 2 * v)
        return at, go, self.leans[i, k] * (1 - v) + self.leans[i + 1, k] * v

    def at(self, i, k, u, v, out):
        """A place on it, and which way is out there."""
        us = self.us[i, k]
        j = int(np.clip(np.searchsorted(us, u, "right") - 1, 0, len(us) - 2))
        f = (u - us[j]) / max(us[j + 1] - us[j], 1e-9)
        p, go, lean = self.line(i, k, v)
        mix = lambda q: q[j] * (1 - f) + q[j + 1] * f
        n = np.cross(mix(lean), mix(go))
        size = np.linalg.norm(n)
        n = n / size if size > 1e-9 else unit(out)
        return mix(p), n if n @ out > 0 else -n


class Ship:
    def __init__(self, seed=1, tile=16.0, round=0.42, bend=9.0):
        self.round, self.bend = round, bend      # how much of each edge a bend may take, and how many metres at most
        self.rng = np.random.default_rng(seed)
        self.open = False         # left without its canopy, for a look at it from the pilot's seat
        self.tile = tile          # metres that the fine hull texture covers
        self.quads, self.norms, self.look = [], [], []
        self.solid = []           # triangles to bump into
        self.jets = []            # (which quad it came before, where, which way it blows, how big)
        self.burns = []           # (where, to where if it is a line, how far, how black, which pattern): see wear.py
        self.names = []           # (where, how far round it): nothing is mended or painted there
        self.masks = []           # boxes that plates must stay out of
        self.most_rows = 3        # of windows on one plate
        self.most_bits = 11       # of machinery in one gap

    # ---- The smallest pieces ------------------------------------------------------------

    def quad(self, a, b, c, d, paint, normals=None, out=None):
        """Four corners going round. out is any direction the front should face."""
        n = np.cross(c - a, d - b)
        size = np.linalg.norm(n)
        if size < 1e-9:
            return
        n = n / size
        if out is not None and n @ out < 0:
            n = -n
        self.quads.append((a, b, c, d))
        self.norms.append((n, n, n, n) if normals is None else normals)
        self.look.append((*paint.colour, paint.glow, paint.metal, paint.rough, paint.detail))

    def tri(self, a, b, c, paint, out=None):
        n = np.cross(b - a, c - a)
        size = np.linalg.norm(n)
        if size < 1e-9:
            return
        n = n / size
        if out is not None and n @ out < 0:
            n = -n
        self.quads.append((a, b, c, c))
        self.norms.append((n, n, n, n))
        self.look.append((*paint.colour, paint.glow, paint.metal, paint.rough, paint.detail))

    def block(self, at, half, paint, rot=None, taper=(1.0, 1.0), shift=(0.0, 0.0), skip=()):
        """A box. taper narrows its top in x and y; shift moves the top across. skip leaves out faces, such as '-z'."""
        rot = np.eye(3) if rot is None else rot
        at, half = V(*at), V(*half)
        c = {}
        for x in (-1, 1):
            for y in (-1, 1):
                for z in (-1, 1):
                    p = V(x, y, z) * half
                    if z > 0:
                        p[0] = p[0] * taper[0] + shift[0]
                        p[1] = p[1] * taper[1] + shift[1]
                    c[x, y, z] = at + rot @ p
        faces = {"-x": ((-1, -1, -1), (-1, 1, -1), (-1, 1, 1), (-1, -1, 1)), "+x": ((1, -1, -1), (1, 1, -1), (1, 1, 1), (1, -1, 1)),
                 "-y": ((-1, -1, -1), (1, -1, -1), (1, -1, 1), (-1, -1, 1)), "+y": ((-1, 1, -1), (1, 1, -1), (1, 1, 1), (-1, 1, 1)),
                 "-z": ((-1, -1, -1), (1, -1, -1), (1, 1, -1), (-1, 1, -1)), "+z": ((-1, -1, 1), (1, -1, 1), (1, 1, 1), (-1, 1, 1))}
        for name, f in faces.items():
            if name not in skip:
                p = [c[k] for k in f]
                self.quad(*p, paint, out=sum(p) / 4 - at)

    def tube(self, points, radii, paint, sides=12, caps=True, smooth=True, squash=None, up=None):
        """A pipe through points, with one radius or one each."""
        p = np.array(points, float)
        n = len(p)
        r = np.broadcast_to(np.array(radii, float), n)
        rings, outs = [], []
        side = None
        for i in range(n):
            way = unit(p[min(i + 1, n - 1)] - p[max(i - 1, 0)])
            if side is None:
                hint = V(*up) if up is not None else (V(0, 0, 1) if abs(way[2]) < 0.9 else V(1, 0, 0))
                side = unit(np.cross(way, hint))
            side = unit(side - way * (side @ way))
            top = np.cross(side, way)
            a = (np.arange(sides) + 0.5) / sides * 2 * np.pi
            wide, tall = squash or (1.0, 1.0)
            o = np.cos(a)[:, None] * side * wide + np.sin(a)[:, None] * top * tall
            rings.append(p[i] + o * r[i])
            outs.append(np.array([unit(x) for x in np.cos(a)[:, None] * side / wide + np.sin(a)[:, None] * top / tall]))
        for i in range(n - 1):
            along = p[i + 1] - p[i]
            lean = (r[i] - r[i + 1]) / max(np.linalg.norm(along), 1e-9)
            for k in range(sides):
                j = (k + 1) % sides
                normals = None
                if smooth:
                    w = unit(along) * lean
                    normals = (unit(outs[i][k] + w), unit(outs[i][j] + w), unit(outs[i + 1][j] + w), unit(outs[i + 1][k] + w))
                self.quad(rings[i][k], rings[i][j], rings[i + 1][j], rings[i + 1][k], paint, normals, outs[i][k] + outs[i][j])
        if caps:
            for i, way in ((0, p[0] - p[1]), (n - 1, p[-1] - p[-2])):
                if r[i] > 1e-6:
                    for k in range(sides):
                        self.tri(p[i], rings[i][k], rings[i][(k + 1) % sides], paint, out=way)

    def turned(self, at, way, profile, paint, sides=24, smooth=True, up=None):
        """Turned on a lathe about way. profile is (how far along, how far out); paint may be a list with one for each step."""
        at, way = V(*at), unit(V(*way))
        hint = V(*up) if up is not None else (V(0, 0, 1) if abs(way[2]) < 0.9 else V(1, 0, 0))
        side = unit(np.cross(way, hint))
        top = np.cross(side, way)
        a = (np.arange(sides) + 0.5) / sides * 2 * np.pi
        o = np.cos(a)[:, None] * side + np.sin(a)[:, None] * top
        for i in range(len(profile) - 1):
            (x0, r0), (x1, r1) = profile[i], profile[i + 1]
            use = paint[i] if isinstance(paint, (list, tuple)) else paint
            # Outside is on the left of the way the profile goes.
            lean = V(-(r1 - r0), x1 - x0)
            lean = lean / max(np.linalg.norm(lean), 1e-9)
            for k in range(sides):
                j = (k + 1) % sides
                n0, n1 = way * lean[0] + o[k] * lean[1], way * lean[0] + o[j] * lean[1]
                ps = (at + way * x0 + o[k] * r0, at + way * x0 + o[j] * r0, at + way * x1 + o[j] * r1, at + way * x1 + o[k] * r1)
                if r0 < 1e-6:
                    self.tri(ps[0], ps[2], ps[3], use, out=n0 + n1)
                elif r1 < 1e-6:
                    self.tri(ps[0], ps[1], ps[2], use, out=n0 + n1)
                else:
                    self.quad(*ps, use, (n0, n1, n1, n0) if smooth else None, n0 + n1)

    # ---- Hulls ----------------------------------------------------------------------------

    @staticmethod
    def section(x, half):
        """A cross-section from its right half, listed from the top down. Points on the middle line are not doubled."""
        right = [V(x, y, z) for y, z in half]
        left = [V(x, -y, z) for y, z in reversed(half) if y > 1e-6]
        return right + left

    def faces(self, sections, first=True, last=True):
        """The four-cornered faces of a loft, and its two ends as lists of points."""
        out, sign = [], 0.0
        for a, b in zip(sections, sections[1:]):
            ca, cb = sum(a) / len(a), sum(b) / len(b)
            for k in range(len(a)):
                j = (k + 1) % len(a)
                n = np.cross(b[j] - a[k], b[k] - a[j])
                sign += n @ ((a[k] + a[j] + b[k] + b[j]) / 4 - (ca + cb) / 2)
                out.append((a[k], a[j], b[j], b[k], n))
        # They all go round the same way, so what is outside for most is outside for those in a trench too.
        out = [(*f[:4], f[4] * np.sign(sign)) for f in out]
        ends = []
        if first:
            ends.append((sections[0], sum(sections[0]) / len(sections[0]) - sum(sections[1]) / len(sections[1])))
        if last:
            ends.append((sections[-1], sum(sections[-1]) / len(sections[-1]) - sum(sections[-2]) / len(sections[-2])))
        return out, ends

    def loft(self, sections, paint, smooth=False, first=True, last=True, solid=True):
        """A plain skin over a row of sections."""
        faces, ends = self.faces(sections, first, last)
        n = len(sections[0])
        normals = None
        if smooth:
            grid = np.array(sections)
            normals = np.zeros_like(grid)
            for f, (a, b, c, d, out) in enumerate(faces):
                i, k = f // n, f % n
                w = np.cross(c - a, d - b)
                w = w if w @ out > 0 else -w
                for at in ((i, k), (i, (k + 1) % n), (i + 1, (k + 1) % n), (i + 1, k)):
                    normals[at] += w
            normals /= np.maximum(np.linalg.norm(normals, axis=-1, keepdims=True), 1e-9)
        for f, (a, b, c, d, out) in enumerate(faces):
            use = None
            if smooth:
                i, k = f // n, f % n
                use = [normals[i, k], normals[i, (k + 1) % n], normals[i + 1, (k + 1) % n], normals[i + 1, k]]
                flat = np.cross(c - a, d - b)
                if np.linalg.norm(flat) > 1e-9:
                    flat = unit(flat if flat @ out > 0 else -flat)
                    use = [u if u @ flat > smooth else flat for u in use]
            self.quad(a, b, c, d, paint, use, out)
        for points, way in ends:
            middle = sum(points) / len(points)
            for k in range(len(points)):
                self.tri(middle, points[k], points[(k + 1) % len(points)], paint, out=way)
        if solid:
            self.bump(sections, first, last)

    def bump(self, sections, first=True, last=True):
        """Makes a loft something that can be flown into."""
        faces, ends = self.faces(sections, first, last)
        for a, b, c, d, out in faces:
            self.wall(a, b, c, d, out)
        for points, way in ends:
            middle = sum(points) / len(points)
            for k in range(len(points)):
                self.wall(middle, points[k], points[(k + 1) % len(points)], None, way)

    def wall(self, a, b, c, d, out):
        for t in ((a, b, c), (a, c, d)) if d is not None else ((a, b, c),):
            n = np.cross(t[1] - t[0], t[2] - t[0])
            if np.linalg.norm(n) > 1e-6:
                self.solid.append(t if n @ out > 0 else (t[0], t[2], t[1]))

    def wallbox(self, at, half, rot=None):
        rot = np.eye(3) if rot is None else rot
        at, half = V(*at), V(*half)
        for i in range(3):
            for s in (-1, 1):
                j, k = (i + 1) % 3, (i + 2) % 3
                e = np.eye(3)
                m = e[i] * s * half[i]
                p = [at + rot @ (m + e[j] * a * half[j] + e[k] * b * half[k]) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
                self.wall(*p, rot @ e[i] * s)

    # ---- Armour -----------------------------------------------------------------------------

    def keepout(self, low, high):
        self.masks.append((V(*low), V(*high)))

    def masked(self, p, room=0.0):
        return any(np.all(p > low - room) and np.all(p < high + room) for low, high in self.masks)

    def plated(self, sections, paints, under, size=(14.0, 9.0), gap=0.35, height=(0.15, 0.9), first=True, last=True, greeble=0.10, dressing=None,
               window=0.0, solid=True, lamp=None, skipface=None, stripe=None, bands=None, round=None, trim=()):
        """A loft with armour on it. paints is a list of (share, Paint). dressing gives the paint of small machinery, and
        bands how much of it there is on particular faces, counted down from the top. trim is strips of light: (which face, where across it,
        how wide, Paint), and from which x to which x if there are two more."""
        share = self.round if round is None else round
        if share > 0 and skipface is None:
            self.curved(sections, paints, under, size, gap, height, first, last, greeble, dressing, window, solid, lamp, stripe, bands, share, trim)
            return
        self.loft(sections, under, first=first, last=last, solid=solid)
        faces, ends = self.faces(sections, first, last)
        n = len(sections[0])
        for f, face in enumerate(faces):
            if skipface and skipface(f // n, f % n, face):
                continue
            k = min(f % n, (n - 2 - f % n) % n)
            self.armour(face[:4], face[4], paints, size, gap, height, bands.get(k, greeble) if bands else greeble, dressing, window, lamp, stripe)
        for points, way in ends:
            # Ends are covered strip by strip, from one side of the shape to the other.
            m = len(points)
            for k in range(m // 2 - 1 + m % 2):
                a, b, c, d = points[k], points[k + 1], points[m - 2 - k], points[m - 1 - k]
                self.armour((a, b, c, d), way, paints, size, gap, height, greeble, dressing, window, lamp, stripe)

    def curved(self, sections, paints, under, size, gap, height, first, last, greeble, dressing, window, solid, lamp, stripe, bands, share, trim):
        skin = Skin(sections, share, self.bend)
        faces, ends = self.faces(sections, first, last)
        n = len(sections[0])
        if solid:
            self.bump(sections, first, last)
        for f, face in enumerate(faces):
            i, k = f // n, f % n
            if np.linalg.norm(face[4]) < 1e-9:
                continue
            down = min(k, (n - 2 - k) % n)
            much = bands.get(down, greeble) if bands else greeble
            self.patch(skin, i, k, face[4], 0, 1, 0, 1, 0, under)
            self.panels(skin, i, k, face[4], paints, size, gap, height, much, dressing, window, lamp, stripe)
            for one in trim:
                if one[0] == down:
                    self.strip(skin, i, k, face[4], one[1] if k == down else 1 - one[1], one[2], one[3], height[1], *one[4:])
        for (points, way), ring in zip(ends, ([0] if first else []) + ([-1] if last else [])):
            outline = skin.outline[ring]
            middle = sum(outline) / len(outline)
            for k in range(len(outline)):
                self.tri(middle, outline[k], outline[(k + 1) % len(outline)], under, out=way)
            # Ends are covered strip by strip, from one side of the shape to the other.
            points = list(skin.middles[ring])
            m = len(points)
            for k in range(m // 2 - 1 + m % 2):
                self.armour((points[k], points[k + 1], points[m - 2 - k], points[m - 1 - k]), way, paints, size, gap, height, greeble, dressing, window, lamp, stripe)

    def patch(self, skin, i, k, out, u0, u1, v0, v1, lift, paint, edge=0.0, bevel=0.0):
        """A piece of the surface, lifted off it. With an edge its sides slope down to the surface, inwards by bevel (a share of u and of v)."""
        us = [u0] + [u for u in skin.us[i, k] if u0 + 1e-4 < u < u1 - 1e-4] + [u1]
        # Only as many pieces as it takes to look round
        lean = [skin.at(i, k, u, v, out)[1] for u in (u0, (u0 + u1) / 2, u1) for v in (v0, (v0 + v1) / 2, v1)]
        turn = max(np.degrees(np.arccos(np.clip(lean[a * 3] @ lean[a * 3 + 2], -1, 1))) for a in range(3))
        vs = np.linspace(v0, v1, 1 + int(np.clip(np.ceil(turn / 9.0), 1, 8)))
        # Nodes in a row that hardly bend are left out
        keep = [us[0]]
        for a, u in enumerate(us[1:-1], 1):
            n0, n1, n2 = (skin.at(i, k, q, (v0 + v1) / 2, out)[1] for q in (keep[-1], u, us[a + 1]))
            if n0 @ n2 < 0.9985:
                keep.append(u)
        us = keep + [us[-1]]
        inner = lambda list_, by: [min(max(q, list_[0] + by), list_[-1] - by) for q in list_]
        iu, iv = (inner(us, bevel[0]), inner(vs, bevel[1])) if edge else (us, vs)
        top = [[skin.at(i, k, u, v, out) for v in iv] for u in iu]
        at = [[p + n * lift for p, n in row] for row in top]
        for a in range(len(us) - 1):
            for b in range(len(vs) - 1):
                c = ((a, b), (a + 1, b), (a + 1, b + 1), (a, b + 1))
                ps = [at[x][y] for x, y in c]
                flat = np.cross(ps[2] - ps[0], ps[3] - ps[1])
                if np.linalg.norm(flat) < 1e-9:
                    continue
                self.quad(*ps, paint, [top[x][y][1] for x, y in c], out=top[a][b][1])
        if edge:
            low = [[skin.at(i, k, u, v, out)[0] for v in vs] for u in us]
            na, nb = len(us) - 1, len(vs) - 1
            mid = at[na // 2][nb // 2]
            ring = [(a, 0) for a in range(na)] + [(na, b) for b in range(nb)] + [(a, nb) for a in range(na, 0, -1)] + [(0, b) for b in range(nb, 0, -1)]
            for r in range(len(ring)):
                (a, b), (c, d) = ring[r], ring[(r + 1) % len(ring)]
                self.quad(low[a][b], low[c][d], at[c][d], at[a][b], paint, out=(low[a][b] + low[c][d]) / 2 - mid + top[a][b][1] * lift)

    def panels(self, skin, i, k, out, paints, size, gap, height, greeble, dressing, window, lamp, stripe):
        rng = self.rng
        wide, long = skin.wide[i, k], skin.gone[i + 1] - skin.gone[i]
        if min(wide, long) < gap * 4:
            return
        shares = np.array([s for s, _ in paints], float)
        shares /= shares.sum()
        todo = [(0.0, 1.0, 0.0, 1.0)]
        while todo:
            u0, u1, v0, v1 = todo.pop()
            w, l = (u1 - u0) * wide, (v1 - v0) * long
            limit_l, limit_w = size[0] * rng.uniform(0.8, 2.8), size[1] * rng.uniform(0.8, 2.4)
            if l > limit_l and l / size[0] >= w / size[1]:
                cut = rng.choice([0.5, 0.5, 1 / 3, 2 / 3, 0.25, 0.75])
                todo += [(u0, u1, v0, v0 + (v1 - v0) * cut), (u0, u1, v0 + (v1 - v0) * cut, v1)]
                continue
            if w > limit_w:
                cut = rng.choice([0.5, 0.5, 1 / 3, 2 / 3])
                todo += [(u0, u0 + (u1 - u0) * cut, v0, v1), (u0 + (u1 - u0) * cut, u1, v0, v1)]
                continue
            gu, gv = min(gap / 2 / wide, (u1 - u0) * 0.3), min(gap / 2 / long, (v1 - v0) * 0.3)
            a, b, c, d = u0 + gu, u1 - gu, v0 + gv, v1 - gv
            spots = [skin.at(i, k, u, v, out) for u, v in ((a, c), (b, c), (b, d), (a, d))]
            p = [q for q, _ in spots]
            mid, n = skin.at(i, k, (a + b) / 2, (c + d) / 2, out)
            if self.masks and any(self.masked(skin.at(i, k, u, v, out)[0]) for u in (u0, (u0 + u1) / 2, u1) for v in (v0, (v0 + v1) / 2, v1)):
                continue
            if min(np.linalg.norm(p[1] - p[0]), np.linalg.norm(p[3] - p[0])) < gap * 0.8 and min(np.linalg.norm(p[2] - p[3]), np.linalg.norm(p[2] - p[1])) < gap * 0.8:
                continue
            flat = min(m @ n for _, m in spots)
            if dressing is not None and flat > 0.985 and w > 3.5 * min(1, self.tile / 10) and l > 3.5 * min(1, self.tile / 10) and rng.random() < greeble:
                self.machinery(p, n, dressing)
                continue
            near = 0.5 + 0.28 * (np.sin(mid[0] * 0.041 + mid[2] * 0.055 + 1.3) + np.sin(mid[1] * 0.049 - mid[0] * 0.023 + mid[2] * 0.09))
            pick = near if rng.random() < 0.80 else rng.random()
            paint = paints[min(int(np.searchsorted(np.cumsum(shares), np.clip(pick, 0, 0.999))), len(paints) - 1)][1]
            if stripe is not None:
                paint = stripe(mid, n) or paint
            paint = paint.dyed(1 + paint.vary * rng.uniform(-1, 1))
            tall = rng.uniform(*height) if rng.random() > 0.06 else height[1] * rng.uniform(1.1, 1.6)
            slope = min(tall * 0.6 + 0.02, w * 0.2, l * 0.2)
            self.patch(skin, i, k, out, a, b, c, d, tall, paint, True, (slope / wide, slope / long))
            if window and rng.random() < window and lamp is not None and flat > 0.992:
                self.portholes([q + n * tall for q in p], n, lamp)

    def strip(self, skin, i, k, out, u, wide, paint, lift, x0=-1e9, x1=1e9):
        """A line of light along the ship, in a dark channel that stands a little proud of the plates."""
        half = wide / 2 / skin.wide[i, k]
        xs = [skin.at(i, k, u, v, out)[0][0] for v in (0, 1)]
        t = [np.clip((x - xs[0]) / (xs[1] - xs[0]) if abs(xs[1] - xs[0]) > 1e-6 else 0, 0, 1) for x in (x0, x1)]
        v0, v1 = min(t), max(t)
        if v1 - v0 < 0.02 or half > 0.45:
            return
        u = float(np.clip(u, half * 2.6, 1 - half * 2.6)) if half * 2.6 < 0.5 else 0.5
        long = skin.gone[i + 1] - skin.gone[i]
        lift = lift * 1.15 + 0.01
        self.patch(skin, i, k, out, max(0, u - half * 2.2), min(1, u + half * 2.2), v0, v1, lift, Paint("15181a", 0.6, 0.35), True, (half * 0.5, min(0.02, wide * 0.3 / long)))
        self.patch(skin, i, k, out, u - half, u + half, min(v0 + wide / long, v1), max(v1 - wide / long, v0), lift + wide * 0.10, paint)

    def armour(self, corners, out, paints, size, gap, height, greeble=0.1, dressing=None, window=0.0, lamp=None, stripe=None):
        a, b, c, d = (np.array(p, float) for p in corners)
        n = np.cross(c - a, d - b)
        if np.linalg.norm(n) < 1e-6:
            return
        n = unit(n)
        n = n if n @ out > 0 else -n
        rng = self.rng
        at = lambda u, v: (a * (1 - u) + b * u) * (1 - v) + (d * (1 - u) + c * u) * v
        wide = (np.linalg.norm(b - a) + np.linalg.norm(c - d)) / 2      # along u, round the hull
        long = (np.linalg.norm(d - a) + np.linalg.norm(c - b)) / 2      # along v, down the hull
        if min(wide, long) < gap * 4:
            return
        shares = np.array([s for s, _ in paints], float)
        shares /= shares.sum()
        todo = [(0.0, 1.0, 0.0, 1.0, 0)]
        while todo:
            u0, u1, v0, v1, deep = todo.pop()
            w, l = (u1 - u0) * wide, (v1 - v0) * long
            limit_l, limit_w = size[0] * rng.uniform(0.7, 2.6), size[1] * rng.uniform(0.7, 2.4)
            if l > limit_l and l / size[0] >= w / size[1]:
                cut = rng.choice([0.5, 0.5, 1 / 3, 2 / 3, 0.25, 0.75])
                todo += [(u0, u1, v0, v0 + (v1 - v0) * cut, deep + 1), (u0, u1, v0 + (v1 - v0) * cut, v1, deep + 1)]
                continue
            if w > limit_w:
                cut = rng.choice([0.5, 0.5, 1 / 3, 2 / 3])
                todo += [(u0, u0 + (u1 - u0) * cut, v0, v1, deep + 1), (u0 + (u1 - u0) * cut, u1, v0, v1, deep + 1)]
                continue
            mid = at((u0 + u1) / 2, (v0 + v1) / 2)
            if self.masks and any(self.masked(at(u, v)) for u in (u0, (u0 + u1) / 2, u1) for v in (v0, (v0 + v1) / 2, v1)):
                continue
            gu, gv = min(gap / 2 / wide, (u1 - u0) * 0.3), min(gap / 2 / long, (v1 - v0) * 0.3)
            p = [at(u0 + gu, v0 + gv), at(u1 - gu, v0 + gv), at(u1 - gu, v1 - gv), at(u0 + gu, v1 - gv)]
            if min(np.linalg.norm(p[1] - p[0]), np.linalg.norm(p[3] - p[0])) < gap * 0.8 and min(np.linalg.norm(p[2] - p[3]), np.linalg.norm(p[2] - p[1])) < gap * 0.8:
                continue
            if dressing is not None and w > 3.5 and l > 3.5 and rng.random() < greeble:
                self.machinery(p, n, dressing)
                continue
            # Neighbours are mostly alike, as if whole stretches were painted together.
            near = 0.5 + 0.28 * (np.sin(mid[0] * 0.041 + mid[2] * 0.055 + 1.3) + np.sin(mid[1] * 0.049 - mid[0] * 0.023 + mid[2] * 0.09))
            pick = near if rng.random() < 0.72 else rng.random()
            paint = paints[min(int(np.searchsorted(np.cumsum(shares), np.clip(pick, 0, 0.999))), len(paints) - 1)][1]
            if stripe is not None:
                paint = stripe(mid, n) or paint
            paint = paint.dyed(1 + paint.vary * rng.uniform(-1, 1))
            tall = rng.uniform(*height) if rng.random() > 0.12 else height[1] * rng.uniform(1.1, 2.0)
            self.plate(p, n, tall, paint)
            if window and rng.random() < window and lamp is not None:
                self.portholes([q + n * tall for q in p], n, lamp)

    def plate(self, p, n, tall, paint, bevel=0.35):
        """One plate, with sloping edges that catch the light."""
        mid = sum(p) / 4
        small = min(np.linalg.norm(p[1] - p[0]), np.linalg.norm(p[3] - p[0]))
        inset = min(tall * bevel + 0.02, small * 0.2)
        top = []
        for k in range(4):
            e, g = p[(k + 1) % 4] - p[k], p[k - 1] - p[k]
            top.append(p[k] + (unit(e) if np.linalg.norm(e) > 1e-6 else 0) * inset + (unit(g) if np.linalg.norm(g) > 1e-6 else 0) * inset + n * tall)
        self.quad(*top, paint, out=n)
        for k in range(4):
            j = (k + 1) % 4
            self.quad(p[k], p[j], top[j], top[k], paint, out=(p[k] + p[j]) / 2 - mid + n * 0.2)

    def portholes(self, p, n, lamps, deck=3.6, step=2.4, lit=0.62):
        """Rows of lit windows, one row for each deck. They run along the hull, whichever way the plate was cut."""
        rng = self.rng
        a, b, c, d = p
        along = unit((d - a) + (c - b))
        across = unit(np.cross(n, along))
        if across @ ((b - a) + (c - d)) < 0:
            across = -across
        long = min(np.linalg.norm(d - a), np.linalg.norm(c - b)) - 2.4
        wide = min(np.linalg.norm(b - a), np.linalg.norm(c - d)) - 1.8
        rows = int(wide // deck)
        if rows < 1 and wide > 1.2:
            rows = 1
        count = int(long // step)
        if rows < 1 or count < 2:
            return
        mid = sum(p) / 4
        rows = min(rows, rng.integers(1, self.most_rows + 1))
        warm = lamps[rng.integers(len(lamps))]
        for r in range(rows):
            for i in range(count):
                if rng.random() > lit:
                    continue
                at = mid + across * (r - (rows - 1) / 2) * deck + along * (i - (count - 1) / 2) * step + n * 0.05
                w, h = along * step * 0.31, across * 0.55
                lamp = warm if rng.random() < 0.85 else lamps[rng.integers(len(lamps))]
                self.quad(at - w - h, at + w - h, at + w + h, at - w + h, lamp.dyed(rng.uniform(0.55, 1.0)), out=n)

    def machinery(self, p, n, paints):
        """Small boxes, pipes and domes filling the space where a plate would have been."""
        rng = self.rng
        a, b, c, d = p
        u, v = (b - a + c - d) / 2, (d - a + c - b) / 2
        wide, long = np.linalg.norm(u), np.linalg.norm(v)
        eu, ev = unit(u), unit(v)
        ev = unit(ev - eu * (eu @ ev))
        rot = np.stack([ev, eu, n], 1)
        mid = sum(p) / 4
        kind = rng.random()
        pick = lambda: paints[rng.integers(len(paints))].dyed(rng.uniform(0.7, 1.25))
        deep = min(1.6, 0.18 * min(wide, long))
        if kind < 0.22:
            # A row of cooling slats
            count = max(3, int(long / 0.9))
            for i in range(count):
                self.block(mid + ev * long * ((i + 0.5) / count - 0.5) * 0.94, (long / count * 0.28, wide * 0.44, deep * 0.6), pick(), rot @ spin((0, 1, 0), 24), skip=("-z",))
        elif kind < 0.40:
            count = rng.integers(2, 5)
            for i in range(count):
                r = min(0.55, wide / count * 0.3)
                o = eu * wide * ((i + 0.5) / count - 0.5) * 0.85 + n * r
                self.tube([mid + o - ev * long * 0.47, mid + o + ev * long * 0.47], r, pick(), sides=6, caps=False)
                for k in (-0.3, 0.1, 0.36):
                    self.block(mid + o + ev * long * k, (0.35, r * 1.35, r * 1.25), pick(), rot, skip=("-z",))
        else:
            count = int(np.clip(wide * long / 9, 3, self.most_bits))
            for _ in range(count):
                hl, hw = rng.uniform(0.08, 0.26) * long, rng.uniform(0.08, 0.24) * wide
                x, y = rng.uniform(-0.47, 0.47) * long, rng.uniform(-0.47, 0.47) * wide
                x, y = np.clip(x, -long * 0.48 + hl, long * 0.48 - hl), np.clip(y, -wide * 0.48 + hw, wide * 0.48 - hw)
                tall = deep * rng.uniform(0.25, 1.15)
                self.block(mid + ev * x + eu * y + n * tall / 2, (hl, hw, tall / 2), pick(), rot, taper=(rng.uniform(0.7, 1), rng.uniform(0.7, 1)), skip=("-z",))
            if rng.random() < 0.25:
                self.turned(mid + n * deep * 0.3, n, [(0, 0.2 * min(wide, long)), (deep * 0.5, 0.17 * min(wide, long)), (deep * 0.8, 0.09 * min(wide, long)), (deep * 0.9, 0)], pick(), sides=10)

    # ---- Lettering --------------------------------------------------------------------------

    def lettering(self, text, at, along, up, tall, paint, lift=0.08, rows=36):
        """Stencilled capitals laid on a surface, reading along one way. rows is how finely the curves are cut."""
        at, along, up = V(*at), unit(V(*along)), unit(V(*up))
        n = unit(np.cross(up, along))
        self.names.append((at, tall * (0.3 * len(text) + 0.5)))
        font = ImageFont.truetype(os.path.join(OUT, "..", "Fonts", "BigShoulders-Bold.ttf"), 200)
        left, top, right, low = font.getbbox(text)
        fine = Image.new("L", (right - left, low - top))
        ImageDraw.Draw(fine).text((-left, -top), text, 255, font)
        drawn = np.array(fine)
        cell = tall / rows
        size = tall / drawn.shape[0]
        width = drawn.shape[1] * size
        o = at + n * lift
        before, begun = None, 0
        for r in range(rows + 1):
            now = None
            if r < rows:
                line = np.concatenate([[0], drawn[int((r + 0.5) / rows * drawn.shape[0])] > 127, [0]]).astype(int)
                edge = np.diff(line)
                now = list(zip(np.where(edge == 1)[0], np.where(edge == -1)[0]))
            # Rows that are the same are drawn as one.
            if before is not None and now != before:
                high, under = tall / 2 - begun * cell, tall / 2 - r * cell
                for x0, x1 in before:
                    x0, x1 = x0 * size - width / 2, x1 * size - width / 2
                    self.quad(o + along * x0 + up * under, o + along * x1 + up * under, o + along * x1 + up * high, o + along * x0 + up * high, paint, out=n)
            if now != before:
                before, begun = now, r

    def jet(self, at, way, size=1.0):
        """One nozzle for turning and pushing with. The game fires it when that is what it takes to move the ship the way it is moving."""
        at, way = V(*at), unit(V(*way))
        self.jets.append((len(self.quads), at + way * 0.18 * size, way, size))
        steel, black = Paint("8a9093", 0.9, 0.30), Paint("0c0e10", 0.3, 0.55)
        self.turned(at, way, [(0, 0.075 * size), (0.09 * size, 0.105 * size), (0.09 * size, 0.080 * size), (0.0, 0.04 * size)], [steel, steel, black], sides=14)

    # ---- Finishing --------------------------------------------------------------------------

    def hole(self, low, high, facing=(0, 0, -1)):
        """Cuts everything out of a box that faces more or less that way, and gives back what was in it as a ship of its own, so that it can be a door."""
        low, high, facing = V(*low), V(*high), V(*facing)
        piece = Ship(1, tile=self.tile)
        quads, norms, looks = self.quads, self.norms, self.look
        self.quads, self.norms, self.look = [], [], []

        def add(to, points, look):
            for k in range(1, len(points) - 1):
                three = (points[0], points[k], points[k + 1])
                a, b, c = (p for p, _ in three)
                if np.linalg.norm(np.cross(b - a, c - a)) > 1e-7:
                    to.quads.append((a, b, c, c))
                    to.norms.append((three[0][1], three[1][1], three[2][1], three[2][1]))
                    to.look.append(look)

        for q, n, look in zip(quads, norms, looks):
            p = np.array(q)
            if np.any(p.max(0) < low) or np.any(p.min(0) > high) or sum(n) @ facing < 0.4:
                self.quads.append(q)
                self.norms.append(n)
                self.look.append(look)
                continue
            left = list(zip(q, n))[:3 if np.array_equal(q[2], q[3]) else 4]
            for axis in range(3):
                for edge, side in ((low[axis], 1), (high[axis], -1)):
                    far = [(a[axis] - edge) * side for a, _ in left]
                    inside, outside = [], []
                    for k in range(len(left)):
                        j = (k + 1) % len(left)
                        (inside if far[k] >= 0 else outside).append(left[k])
                        if (far[k] >= 0) != (far[j] >= 0):
                            t = far[k] / (far[k] - far[j])
                            new = (left[k][0] + (left[j][0] - left[k][0]) * t, unit(left[k][1] + (left[j][1] - left[k][1]) * t))
                            inside.append(new)
                            outside.append(new)
                    add(self, outside, look)
                    left = inside
                    if len(left) < 3:
                        break
                if len(left) < 3:
                    break
            add(piece, left, look)
        return piece

    def breach(self, low, high):
        """An opening right through whatever is in a box, whichever way it faces, and through what can be bumped into as well."""
        for way in np.concatenate([np.eye(3), -np.eye(3)]):
            self.hole(low, high, way)
        spare = Ship(1)
        for a, b, c in self.solid:
            out = unit(np.cross(b - a, c - a))
            spare.quads.append((a, b, c, c))
            spare.norms.append((out,) * 4)
            spare.look.append((0,) * 7)
        for way in np.concatenate([np.eye(3), -np.eye(3)]):
            spare.hole(low, high, way)
        self.solid = []
        for q, n in zip(spare.quads, spare.norms):
            self.wall(q[0], q[1], q[2], None if np.array_equal(q[2], q[3]) else q[3], n[0])

    def backed(self, paint, thick):
        """What can be seen of a thin piece from behind: the same again, a little further in, facing the other way."""
        for k in range(len(self.quads)):
            q, n = self.quads[k], self.norms[k]
            self.quads.append(tuple(p - unit(sum(n)) * thick for p in q))
            self.norms.append(tuple(-m for m in n))
            self.look.append((*paint.colour, paint.glow, paint.metal, paint.rough, paint.detail))

    def include(self, other, at=(0, 0, 0), rot=None, scale=1.0):
        rot = np.eye(3) if rot is None else rot
        at = V(*at)
        for q, ns in zip(other.quads, other.norms):
            self.quads.append(tuple(at + rot @ p * scale for p in q))
            self.norms.append(tuple(rot @ n for n in ns))
        self.look += other.look

    def mirrored(self, start=0, solid=0):
        """Everything added since start again on the other side of the middle."""
        flip = V(1, -1, 1)
        for i in range(start, len(self.quads)):
            q, n = self.quads[i], self.norms[i]
            self.quads.append((q[1] * flip, q[0] * flip, q[3] * flip, q[2] * flip) if not np.array_equal(q[2], q[3]) else (q[1] * flip, q[0] * flip, q[2] * flip, q[2] * flip))
            self.norms.append((n[1] * flip, n[0] * flip, n[3] * flip, n[2] * flip) if not np.array_equal(q[2], q[3]) else (n[1] * flip, n[0] * flip, n[2] * flip, n[2] * flip))
            self.look.append(self.look[i])
        self.jets += [(k, at * flip, way * flip, size) for k, at, way, size in self.jets if k >= start]
        for a, b, c in self.solid[solid:]:
            self.solid.append((a * flip, c * flip, b * flip))

    def arrays(self, shade_reach=None, rays=40):
        q, n = np.array(self.quads, float), np.array(self.norms, float)
        look = np.array(self.look, float)
        # Texture places: metres along the face, squared up to the hull so that panel lines run fore and aft.
        flat = np.cross(q[:, 2] - q[:, 0], q[:, 3] - q[:, 1])
        three = np.linalg.norm(q[:, 2] - q[:, 3], axis=-1) < 1e-9
        flat[three] = np.cross(q[three, 1] - q[three, 0], q[three, 2] - q[three, 0])
        flat /= np.maximum(np.linalg.norm(flat, axis=-1, keepdims=True), 1e-12)
        face = np.where((flat * n[:, 0]).sum(-1, keepdims=True) < 0, -flat, flat)
        fore = np.tile(V(1, 0, 0), (len(q), 1))
        fore[np.abs(face[:, 0]) > 0.8] = V(0, 1, 0)
        across = np.cross(face, fore)
        across /= np.maximum(np.linalg.norm(across, axis=-1, keepdims=True), 1e-9)
        tangent = np.cross(across, face)
        place = np.stack([(q * tangent[:, None]).sum(-1), (q * across[:, None]).sum(-1)], -1) / (self.tile * look[:, None, 6:7])
        # Unreal keeps these with few decimals, so every face starts as near to nothing as it can. The big stains need a set of their own.
        broad = place * 0.1
        place = place - np.floor(place.min(1, keepdims=True))
        broad = broad - np.floor(broad.min(1, keepdims=True))
        # Wind every face the same way round, seen from its front.
        turned = (flat * face).sum(-1) < 0
        for part in (q, n, place, broad):
            swap = part[turned]
            part[turned] = np.where(three[turned][:, None, None], swap[:, [1, 0, 2, 2]], swap[:, [3, 2, 1, 0]])
        v = q.reshape(-1, 3)
        base = np.arange(len(q))[:, None] * 4
        tris = np.concatenate([base + [[0, 1, 2]], (base + [[0, 2, 3]])[~three]])
        data = {"v": v, "n": n.reshape(-1, 3), "t": np.repeat(tangent, 4, 0), "uv": place.reshape(-1, 2), "big": broad.reshape(-1, 2), "look": np.repeat(look, 4, 0), "f": tris}
        if self.burns:
            from wear import weather
            data["look"] = weather(data["v"], data["n"], data["look"], self.burns)
        data["ao"] = shade(data, shade_reach, rays)
        return data

    def save(self, name, reach=None, rays=40):
        d = self.arrays(reach, rays)
        used = np.unique(d["f"])
        to = np.zeros(len(d["v"]), int)
        to[used] = np.arange(len(used))
        for k in ("v", "n", "t", "uv", "big", "look", "ao"):
            d[k] = d[k][used]
        f = to[d["f"]]
        rows = np.zeros(len(used), dtype=[("p", "<f4", 3), ("uv", "<f4", 2), ("big", "<f4", 2), ("n", "i1", 4), ("t", "i1", 4), ("c", "u1", 4), ("s", "u1", 4)])
        c = np.clip(d["look"][:, :3], 0, 1)
        c = np.where(c <= 0.0031308, c * 12.92, 1.055 * c ** (1 / 2.4) - 0.055)
        # Rounded to what the eye could never tell, because round numbers squeeze into a much smaller download
        size = np.linalg.norm(d["v"].max(0) - d["v"].min(0))
        fine = 2.0 ** np.clip(np.floor(np.log2(90000 / size)), 4, 13)
        rows["p"], rows["uv"], rows["big"] = np.round(d["v"] * fine) / fine, np.round(d["uv"] * (256 if size < 150 else 128)) / (256 if size < 150 else 128), np.round(d["big"] * (512 if size < 150 else 128)) / (512 if size < 150 else 128)
        rows["n"][:, :3], rows["t"][:, :3] = np.round(d["n"] * 127), np.round(d["t"] * 127)
        rows["c"][:, :3], rows["c"][:, 3] = np.round(c * 255), np.round(np.clip(d["look"][:, 3], 0, 1) * 255)
        rows["s"][:, 0], rows["s"][:, 1], rows["s"][:, 2] = np.round(d["look"][:, 4] * 255), np.round(d["look"][:, 5] * 255), np.round(d["ao"] * 255)
        if size >= 150:
            rows["c"][:, :3], rows["s"][:, 2] = np.clip(np.round(rows["c"][:, :3] / 3.0) * 3, 0, 255), np.clip(np.round(rows["s"][:, 2] / 4.0) * 4, 0, 255)
        os.makedirs(OUT, exist_ok=True)
        with open(os.path.join(OUT, name + ".ship"), "wb") as out:
            out.write(packed(rows, f))
        if self.solid:
            s = np.array(self.solid, "<f4")
            with open(os.path.join(OUT, name + ".wall"), "wb") as out:
                out.write(b"FPW1" + struct.pack("<I", len(s)) + s.tobytes())
        path = os.path.join(OUT, name + ".jets")
        if self.jets:
            with open(path, "w") as out:
                out.write("; Where the small jets are, which way each blows, and how big it is. Made by Tools/make_models.py\n")
                out.writelines("%.3f,%.3f,%.3f,%.4f,%.4f,%.4f,%.2f\n" % (*at, *way, big) for _, at, way, big in self.jets)
        elif os.path.exists(path):
            os.remove(path)
        size = d["v"].max(0) - d["v"].min(0)
        return "%-18s %7d triangles, %6d walls, %s m" % (name, len(f), len(self.solid), " x ".join("%.1f" % s for s in size))


def shade(d, reach, rays):
    """How open to the sky each corner is, from 0 to 1."""
    from embreex import rtcore_scene as rtcs
    from embreex.mesh_construction import TriangleMesh
    v, n = d["v"], d["n"]
    reach = reach or 0.12 * np.linalg.norm(v.max(0) - v.min(0))
    scene = rtcs.EmbreeScene()
    TriangleMesh(scene, v[d["f"]].astype(np.float32))
    rng = np.random.default_rng(3)
    way = rng.normal(size=(rays, 3))
    way /= np.linalg.norm(way, axis=-1, keepdims=True)
    # A little in from the corner, because the corner itself is often inside something.
    middle = np.repeat(v.reshape(-1, 4, 3).mean(1), 4, 0)
    start = (v * 0.92 + middle * 0.08 + n * reach * 0.002).astype(np.float32)
    clear = np.zeros(len(v))
    for k in range(rays):
        w = way[k] + n * 1.01
        w /= np.linalg.norm(w, axis=-1, keepdims=True)
        hit = scene.run(start, w.astype(np.float32), dists=np.full(len(v), reach, np.float32), query="OCCLUDED")
        clear += (hit < 0) if hit.min() < 0 else (hit == 0)
    return clear / rays
