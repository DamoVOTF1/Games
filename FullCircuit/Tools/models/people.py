"""People: the driver, his helmet and his head without it, and the two in the pits. Each is one smooth shape grown round a skeleton, with
folds in the cloth where it bends, and not a stack of tubes and balls. Needs pip install scikit-image as well."""
import math

import bpy  # noqa: F401  has to come before the rest of Blender
import bmesh
import numpy as np
from skimage import measure

from kit import MAIN, SECOND, Model, paint

BLACK = (0.055, 0.058, 0.065)
SOLE = (0.12, 0.12, 0.13)
SKIN = (0.80, 0.58, 0.45)
LIPS = (0.76, 0.49, 0.42)


def v(*p):
    return np.array(p, dtype=np.float32)


# ---- Shapes, as how far every place in P is from the surface, less than nothing inside

def ball(P, at, size, turn=0.0):
    q = P - v(*at)
    if turn:
        c, s = math.cos(turn), math.sin(turn)
        q = np.stack([q[..., 0] * c + q[..., 2] * s, q[..., 1], -q[..., 0] * s + q[..., 2] * c], -1)
    r = v(*size)
    k0 = np.linalg.norm(q / r, axis=-1)
    k1 = np.linalg.norm(q / (r * r), axis=-1)
    return k0 * (k0 - 1.0) / np.maximum(k1, 1e-6)


def limb(P, a, b, ra, rb, bulge=0.0, where=0.35):
    """From a to b, getting thinner or thicker, with a muscle part of the way along. Also says how far along each place is."""
    a, b = v(*a), v(*b)
    d = b - a
    t = np.clip(((P - a) @ d) / float(d @ d), 0, 1)
    r = ra + (rb - ra) * t + bulge * np.exp(-((t - where) / 0.22) ** 2)
    return np.linalg.norm(P - a - t[..., None] * d, axis=-1) - r, t


def join(a, b, k):
    """Runs one into the other over k metres."""
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b * (1 - h) + a * h - k * h * (1 - h)


def carve(a, b, k):
    return -join(-a, b, k)


def noise(P, size, seed=0.0):
    q = P / size + seed
    return (np.sin(q[..., 0] * 1.7 + 1.3 * np.sin(q[..., 1] * 1.1 + 0.5)) * np.sin(q[..., 1] * 1.9 + 1.1 * np.sin(q[..., 2] * 1.3 + 2.1)) + np.sin(q[..., 2] * 2.1 + 1.2 * np.sin(q[..., 0] * 1.5 + 0.9))) * 0.5


def grow(shape, low, high, step, faces):
    """Turns a shape into corners, the way each faces, and triangles, with about so many of them."""
    axes = [np.arange(a, b, step, dtype=np.float32) for a, b in zip(low, high)]
    field = np.concatenate([shape(np.stack(np.meshgrid(axes[0][i:i + 24], axes[1], axes[2], indexing="ij"), -1)) for i in range(0, len(axes[0]), 24)])
    places, triangles, _, _ = measure.marching_cubes(field, 0.0, spacing=(step,) * 3)
    places = places + np.array(low, dtype=np.float32)
    # Fewer where it is flat
    bm = bmesh.new()
    corners = [bm.verts.new(p) for p in places]
    for t in triangles:
        try:
            bm.faces.new([corners[i] for i in t])
        except ValueError:
            pass
    mesh = bpy.data.meshes.new("Grown")
    bm.to_mesh(mesh)
    bm.free()
    thing = bpy.data.objects.new("Grown", mesh)
    bpy.context.scene.collection.objects.link(thing)
    fewer = thing.modifiers.new("Fewer", "DECIMATE")
    fewer.ratio = min(1.0, faces / max(1, len(mesh.polygons)))
    done = thing.evaluated_get(bpy.context.evaluated_depsgraph_get()).to_mesh()
    places = np.array([p.co[:] for p in done.vertices], dtype=np.float32)
    triangles = np.array([list(f.vertices) for f in done.polygons if len(f.vertices) == 3])
    bpy.data.objects.remove(thing)
    e = step * 0.8
    normals = np.stack([shape(places + v(*(e if i == k else 0 for i in range(3)))) - shape(places - v(*(e if i == k else 0 for i in range(3)))) for k in range(3)], -1)
    normals /= np.maximum(np.linalg.norm(normals, axis=-1, keepdims=True), 1e-6)
    # All the triangles the right way round
    a, b, c = (places[triangles[:, i]] for i in range(3))
    wrong = np.einsum("ij,ij->i", np.cross(b - a, c - a), normals[triangles].mean(1)) < 0
    triangles[wrong] = triangles[wrong][:, ::-1]
    return places, normals, triangles


def cut(places, normals, triangles, look):
    """Cuts triangles along the lines where one colour meets the next, so that the edges are clean. look says what is at a place that faces a certain
    way. Gives back the lot, with what each triangle is."""
    places, normals = [np.array(p) for p in places], [np.array(n) for n in normals]
    kinds = [look(p, n) for p, n in zip(places, normals)]
    crossed = {}

    def between(i, j):
        key = (min(i, j), max(i, j))
        if key not in crossed:
            i, j = key
            low, high = 0.0, 1.0
            for _ in range(9):
                t = (low + high) / 2
                if look(places[i] + (places[j] - places[i]) * t, normals[i] + (normals[j] - normals[i]) * t) == kinds[i]:
                    low = t
                else:
                    high = t
            t = min(0.98, max(0.02, (low + high) / 2))
            n = normals[i] + (normals[j] - normals[i]) * t
            places.append(places[i] + (places[j] - places[i]) * t)
            normals.append(n / max(1e-6, np.linalg.norm(n)))
            kinds.append(None)
            crossed[key] = len(places) - 1
        return crossed[key]

    out, which = [], []

    def add(kind, *corners):
        out.append(corners)
        which.append(kind)

    for a, b, c in triangles:
        ka, kb, kc = kinds[a], kinds[b], kinds[c]
        if ka == kb == kc:
            add(ka, a, b, c)
            continue
        if ka != kb and kb != kc and kc != ka:
            ab, bc, ca = between(a, b), between(b, c), between(c, a)
            add(ka, a, ab, ca)
            add(kb, b, bc, ab)
            add(kc, c, ca, bc)
            add(ka, ab, bc, ca)
            continue
        # One corner by itself
        while not (kinds[b] == kinds[c]):
            a, b, c = b, c, a
        ab, ca = between(a, b), between(c, a)
        add(kinds[a], a, ab, ca)
        add(kinds[b], ab, b, c)
        add(kinds[b], ab, c, ca)
    return np.array(places), np.array(normals), out, which


def dress(m, grown, look, move=lambda q, turn: q):
    """Puts a finished shape in a model, coloured by what look says: a colour and how rough it is."""
    c, n, f, which = cut(*grown, look)
    m.skin(move(c, False), move(n, True), f, [w[0] for w in which], [w[1] for w in which])


# ---- The driver

HIP, KNEE, ANKLE, TOE = (-0.17, 0.095, 0.275), (0.42, 0.225, 0.445), (0.865, 0.170, 0.225), (0.985, 0.168, 0.335)
SHOULDER, ELBOW, WRIST, HAND = (-0.375, 0.205, 0.775), (-0.105, 0.335, 0.570), (0.155, 0.195, 0.628), (0.225, 0.170, 0.650)


def folds(P, t, along, strength, at, wide):
    """Rings of creases in cloth, gathered round one part of a limb."""
    return strength * np.exp(-((t - at) / wide) ** 2) * np.sin(along * t * 60 + 3.0 * noise(P, 0.07))


def driver_shape(P):
    Q = P.copy()
    Q[..., 1] = np.abs(Q[..., 1])
    chest = ball(P, (-0.350, 0, 0.655), (0.128, 0.185, 0.185), 0.22)
    d = join(chest, ball(P, (-0.290, 0, 0.470), (0.122, 0.152, 0.165), 0.25), 0.07)
    d = join(d, ball(P, (-0.220, 0, 0.310), (0.165, 0.178, 0.125)), 0.07)
    # Creases across the stomach, where he is sitting
    d = d + 0.0045 * np.exp(-((P[..., 2] - 0.44) / 0.09) ** 2) * np.sin(P[..., 2] * 120 + 2.5 * noise(P, 0.08))
    yoke, _ = limb(Q, (-0.385, 0.02, 0.815), (-0.380, 0.185, 0.785), 0.062, 0.062)
    d = join(d, yoke, 0.06)
    upper, t = limb(Q, SHOULDER, ELBOW, 0.066, 0.050, 0.008, 0.35)
    d = join(d, upper + folds(P, t, 1.0, 0.0035, 0.95, 0.35), 0.045)
    lower, t = limb(Q, ELBOW, WRIST, 0.050, 0.035, 0.007, 0.25)
    d = join(d, lower + folds(P, t, 1.0, 0.0035, 0.05, 0.3), 0.025)
    thigh, t = limb(Q, HIP, KNEE, 0.092, 0.062, 0.010, 0.35)
    d = join(d, thigh + folds(P, t, 1.0, 0.004, 0.08, 0.28) + folds(P, t, 1.0, 0.003, 1.0, 0.2), 0.05)
    shin, t = limb(Q, KNEE, ANKLE, 0.060, 0.040, 0.014, 0.30)
    d = join(d, shin + folds(P, t, 1.0, 0.003, 0.0, 0.2) + folds(P, t, 1.0, 0.003, 0.95, 0.2), 0.03)
    collar = np.sqrt((np.hypot(P[..., 0] + 0.372, P[..., 1]) - 0.066) ** 2 + (np.abs(P[..., 2] - 0.872) - 0.012).clip(0) ** 2) - 0.012
    d = join(d, collar, 0.02)
    neck, _ = limb(P, (-0.395, 0, 0.82), (-0.415, 0, 0.895), 0.056, 0.050)
    d = np.minimum(d, neck)
    # Boots, with a heel and a sole
    foot, _ = limb(Q, (0.880, 0.170, 0.175), TOE, 0.040, 0.034)
    d = join(d, foot, 0.03)
    # Hands round the wheel: a palm, four fingers and a thumb
    palm = ball(Q, HAND, (0.036, 0.024, 0.046), -0.5)
    d = join(d, palm, 0.022)
    for i in range(4):
        up = 0.028 - 0.019 * i
        a = (HAND[0] + 0.018, HAND[1] - 0.004, HAND[2] + up)
        b = (HAND[0] + 0.050, HAND[1] - 0.012, HAND[2] + up - 0.004)
        c = (HAND[0] + 0.044, HAND[1] - 0.036, HAND[2] + up - 0.008)
        one, _ = limb(Q, a, b, 0.0115, 0.0105)
        two, _ = limb(Q, b, c, 0.0105, 0.0095)
        d = join(d, np.minimum(one, two), 0.006)
    thumb, _ = limb(Q, (HAND[0] - 0.004, HAND[1] - 0.014, HAND[2] + 0.030), (HAND[0] + 0.022, HAND[1] - 0.040, HAND[2] + 0.034), 0.0125, 0.0105)
    return join(d, thumb, 0.008)


def driver_look(p, w):
    x, y, z = p[0], abs(p[1]), p[2]
    A, B = v(*ELBOW), v(*WRIST)
    out = w[1] * (1 if p[1] > 0 else -1)
    if z > 0.888 and x < -0.2:
        return SKIN, 0.62
    if z > 0.852 and x < -0.2:
        return MAIN, 0.82
    if x > 0.150 and z > 0.55:
        return (BLACK, 0.7) if x > 0.178 else (MAIN, 0.7)
    if x > 0.835 or (x > 0.80 and z < 0.30):
        return (SOLE, 0.9) if w[0] * 0.62 - w[2] * 0.45 > 0.45 else (BLACK, 0.6)
    if x > -0.05 and z < 0.56:
        # A stripe down the outside of each leg
        return (MAIN if out > 0.70 else SECOND), 0.82
    q = v(x, y, z)
    t = float((q - A) @ (B - A) / ((B - A) @ (B - A)))
    if y > 0.255 or (y > 0.20 and t > 0.05):
        # The bottom half of each sleeve
        return (MAIN if t > 0.30 else SECOND), 0.82
    if z > 0.40:
        # The sides, from the armpit down, and across the shoulders
        if (y > 0.118 + 0.05 * max(0.0, z - 0.62) and z < 0.735) or z > 0.790 + 0.10 * y:
            return MAIN, 0.82
    return SECOND, 0.82


def driver():
    m = Model("Kart_Driver")
    dress(m, grow(driver_shape, (-0.60, -0.46, 0.08), (1.10, 0.46, 1.0), 0.0085, 11000), driver_look)
    m.save()


# ---- The helmet. It sits on the end of the neck, and looks along X.

def helmet_shape(P):
    d = join(ball(P, (-0.012, 0, 0.170), (0.180, 0.148, 0.165)), ball(P, (0.070, 0, 0.082), (0.138, 0.116, 0.092)), 0.075)
    # Where you see out, set back a little behind its edges
    around = np.arctan2(P[..., 1], P[..., 0] + 0.02)
    port = np.maximum(np.abs(P[..., 2] - 0.168 + 0.10 * P[..., 0]) - 0.050, np.abs(around) * 0.13 - 0.155)
    d = d + 0.0065 * (1 / (1 + np.exp(port / 0.0035)))
    # Open underneath
    d = np.maximum(d, 0.010 - P[..., 2])
    # A small wing at the back and vents in the chin
    wing = np.maximum(np.maximum(np.abs(P[..., 1]) - 0.085, np.abs(P[..., 0] + 0.165) - 0.040), np.abs(P[..., 2] - 0.262 - 0.35 * (P[..., 0] + 0.165)) - 0.007)
    d = join(d, wing, 0.012)
    Q = np.abs(P[..., 1])
    vent = np.maximum(np.maximum(np.abs(Q - 0.030) - 0.016, np.abs(P[..., 2] - 0.070) - 0.007), 0.16 - P[..., 0])
    return np.maximum(d, -vent)


def helmet_look(p, w):
    x, y, z = p
    port = max(abs(z - 0.168 + 0.10 * x) - 0.050, abs(math.atan2(y, x + 0.02)) * 0.13 - 0.155)
    if port < 0.001 and x > -0.02:
        return (0.020, 0.030, 0.050), 0.05
    if port < 0.009 and x > -0.05:
        return BLACK, 0.5
    if z < 0.028 or (x > 0.15 and abs(z - 0.070) < 0.008 and 0.012 < abs(y) < 0.048):
        return BLACK, 0.7
    if z > 0.225 and abs(y) < 0.026 + 0.10 * max(0.0, -x):
        return SECOND, 0.14
    if abs(z - (0.115 + 0.35 * abs(x + 0.05))) < 0.014 and x < 0.06:
        return SECOND, 0.14
    return MAIN, 0.14


def helmet():
    m = Model("Kart_Helmet")
    dress(m, grow(helmet_shape, (-0.24, -0.18, -0.02), (0.24, 0.18, 0.36), 0.0055, 6500), helmet_look)
    m.save()


# ---- A head, for when the helmet is off. The chin is at 0.02 and the top at about 0.26.

def face_shape(P, young=False):
    Q = P.copy()
    Q[..., 1] = np.abs(Q[..., 1])
    d = join(ball(P, (-0.022, 0, 0.170), (0.098, 0.076, 0.092)), ball(P, (0.012, 0, 0.115), (0.074, 0.062, 0.082)), 0.045)
    chin = 0.046 if young else 0.040
    d = join(d, ball(P, (0.044 if young else 0.046, 0, chin), (0.030, 0.024 if young else 0.030, 0.020)), 0.045)
    jaw, _ = limb(Q, (-0.018, 0.045 if young else 0.050, 0.078 if young else 0.072), (0.046, 0.016, chin), 0.015, 0.016)
    d = join(d, jaw, 0.034 if young else 0.030)
    d = join(d, ball(Q, (0.052, 0.036, 0.100), (0.025, 0.025, 0.024) if young else (0.024, 0.022, 0.020)), 0.026)
    # Eye sockets, and the brow over them
    d = carve(d, ball(Q, (0.092, 0.031, 0.142), (0.024, 0.022, 0.013)), 0.012)
    brow, _ = limb(Q, (0.073 if young else 0.076, 0.012, 0.160), (0.060, 0.050, 0.162), 0.006 if young else 0.007, 0.005)
    d = join(d, brow, 0.012)
    bridge, _ = limb(P, (0.082, 0, 0.146), (0.101 if young else 0.106, 0, 0.108), 0.006, 0.0085 if young else 0.010)
    d = join(d, bridge, 0.012)
    d = join(d, ball(Q, (0.096, 0.012, 0.103), (0.012, 0.008, 0.008)), 0.008)
    # Lips
    d = join(d, ball(P, (0.084, 0, 0.0765), (0.011, 0.024, 0.0055)), 0.006)
    d = join(d, ball(P, (0.082, 0, 0.0655), (0.011, 0.020, 0.0060)), 0.006)
    d = d + 0.0022 * np.exp(-((P[..., 2] - 0.0710) / 0.0022) ** 2) * (np.abs(P[..., 1]) < 0.026) * (P[..., 0] > 0.05)
    ear = np.maximum(ball(Q, (-0.018, 0.076, 0.128), (0.021, 0.012, 0.032), 0.2), -ball(Q, (-0.012, 0.090, 0.130), (0.012, 0.010, 0.020), 0.2))
    d = join(d, ear, 0.006)
    neck, _ = limb(P, (-0.030, 0, 0.09), (-0.020, 0, -0.06), 0.052, 0.056)
    return join(d, neck, 0.025)


def hair_shape(P, short=False):
    d = ball(P, (-0.030, 0, 0.180), (0.106, 0.084, 0.092))
    # Combed: long low waves running back from the front
    d = d - 0.006 * np.sin(P[..., 1] * 150 + 3.0 * noise(P, 0.05) + P[..., 0] * 22) - 0.004 * noise(P, 0.022)
    if not short:
        # A fringe, swept over to one side, and longer round the ears
        d = join(d, ball(P, (0.050, 0.014, 0.222), (0.046, 0.060, 0.026), 0.45), 0.03)
        d = join(d, ball(np.abs(P) * v(0, 1, 0) + P * v(1, 0, 1), (-0.030, 0.070, 0.165), (0.052, 0.020, 0.042)), 0.02)
    # Off the face, the ears and the neck
    line = (0.196 if short else 0.186 - 0.10 * P[..., 1]) - 0.62 * np.clip(0.055 - P[..., 0], 0, 0.115) - (0.45 if short else 0.62) * np.clip(-0.060 - P[..., 0], 0, 0.1)
    return np.maximum(d, line - P[..., 2])


def head(name, skin, hair, at=(0, 0, 0), size=1.0, model=None, short=False, turn=0.0):
    m = model or Model(name)
    young = not short

    def move(q, only_turn):
        q = np.stack([q[:, 0] * math.cos(turn) - q[:, 1] * math.sin(turn), q[:, 0] * math.sin(turn) + q[:, 1] * math.cos(turn), q[:, 2]], -1)
        return q if only_turn else q * size + v(*at)

    def look(p, w):
        x, y, z = p[0], abs(p[1]), p[2]
        if x > 0.066 and y < 0.021 - 0.9 * abs(z - 0.071) and 0.0625 < z < 0.0800:
            return LIPS, 0.5
        if x > 0.045 and 0.011 < y < 0.050 and abs(z - 0.1625 + 0.12 * abs(y - 0.028)) < 0.0032:
            return tuple(h * 0.85 for h in hair), 0.8
        return skin, 0.62

    dress(m, grow(lambda P: face_shape(P, young), (-0.16, -0.12, -0.07), (0.14, 0.12, 0.29), 0.0042, 7000), look, move)
    c, n, f = grow(lambda P: hair_shape(P, short), (-0.17, -0.13, 0.03), (0.14, 0.13, 0.31), 0.0048, 5000)
    shade = 0.90 + 0.2 * (np.sin(c[f].mean(1)[:, 1] * 420) * 0.5 + 0.5)
    m.skin(move(c, False), move(n, True), f, [tuple(h * s for h in hair) for s in shade], 0.7)
    for s in (1, -1):
        y = 0.031 * s
        for x, r, eye, gloss in ((0.0665, 0.0130, (0.82, 0.80, 0.77), 0.2), (0.0750, 0.0070, (0.24, 0.17, 0.11), 0.08), (0.0790, 0.0036, (0.01, 0.01, 0.01), 0.05)):
            dress(m, grow(lambda P: ball(P, (x, y, 0.1415), (r, r, r)), (x - 0.02, y - 0.02, 0.12), (x + 0.02, y + 0.02, 0.163), 0.0022, 260), lambda p, w: (eye, gloss), move)
        # Eyelids, above and below
        for lid in (lambda P: np.maximum(ball(P, (0.0660, y, 0.1415), (0.0152, 0.0160, 0.0146)), 0.1434 - P[..., 2]), lambda P: np.maximum(ball(P, (0.0655, y, 0.1415), (0.0150, 0.0158, 0.0144)), P[..., 2] - 0.1355)):
            dress(m, grow(lid, (0.045, y - 0.02, 0.120), (0.09, y + 0.02, 0.163), 0.0020, 260), lambda p, w: (tuple(k * 0.95 for k in skin), 0.62), move)
    if model is None:
        m.save()


# ---- The two in the pits, standing up. They face +Y in here, which is the track.

def standing(P, holds):
    Q = P.copy()
    Q[..., 0] = np.abs(Q[..., 0])
    d = join(ball(P, (0, -0.010, 1.300), (0.180, 0.118, 0.215)), ball(P, (0, 0.012, 1.090), (0.160, 0.128, 0.170)), 0.08)
    d = join(d, ball(P, (0, 0.0, 0.960), (0.168, 0.120, 0.110)), 0.06)
    d = d + 0.004 * np.exp(-((P[..., 2] - 1.02) / 0.07) ** 2) * np.sin(P[..., 2] * 110 + 2.0 * noise(P, 0.09))
    yoke, _ = limb(Q, (0.02, -0.012, 1.450), (0.170, -0.012, 1.420), 0.055, 0.058)
    d = join(d, yoke, 0.06)
    leg, t = limb(Q, (0.088, 0.0, 0.900), (0.105, 0.022, 0.490), 0.090, 0.062)
    d = join(d, leg + folds(P, t, 0.9, 0.004, 0.05, 0.25), 0.04)
    shin, t = limb(Q, (0.105, 0.022, 0.490), (0.115, -0.010, 0.110), 0.060, 0.046, 0.008)
    d = join(d, shin + folds(P, t, 0.9, 0.004, 0.0, 0.2) + folds(P, t, 0.9, 0.005, 0.95, 0.25), 0.03)
    shoe, _ = limb(Q, (0.115, -0.020, 0.052), (0.135, 0.150, 0.042), 0.047, 0.040)
    d = join(d, np.maximum(shoe, 0.004 - P[..., 2]), 0.03)
    if holds:
        elbow, wrist = (0.262, 0.060, 1.140), (0.215, 0.270, 1.010)
    else:
        # One hand on his hip
        elbow, wrist = (0.335, -0.075, 1.170), (0.185, 0.045, 1.030)
    upper, t = limb(Q, (0.200, -0.010, 1.410), elbow, 0.060, 0.047, 0.006)
    d = join(d, upper + folds(P, t, 0.9, 0.0035, 0.95, 0.3), 0.04)
    lower, t = limb(Q, elbow, wrist, 0.046, 0.031, 0.006, 0.25)
    d = join(d, lower + folds(P, t, 0.9, 0.003, 0.05, 0.3), 0.02)
    a, b = v(*elbow), v(*wrist)
    way = (b - a) / np.linalg.norm(b - a)
    hand = b + way * 0.045
    d = join(d, ball(Q, tuple(hand), (0.034, 0.040, 0.036)), 0.018)
    neck, _ = limb(P, (0, -0.012, 1.45), (0, 0.004, 1.56), 0.054, 0.052)
    return join(d, neck, 0.02)


def standing_look(p, holds):
    x, y, z = abs(p[0]), p[1], p[2]
    if z > 1.500 or (holds and y > 0.262 and z < 1.06) or (not holds and 0.140 < x < 0.200 and y > 0.030 and 0.96 < z < 1.065):
        return SKIN, 0.65
    if z > 1.462:
        return SECOND, 0.85
    if z < 0.085:
        return BLACK, 0.6
    if z < 0.955:
        return (0.13, 0.145, 0.19), 0.85
    if z < 0.985 and x < 0.19:
        return BLACK, 0.7
    return MAIN, 0.85


def crew():
    """Two people and their tools, behind the wall of a pit box. They face the track, which is +Y in here."""
    m = Model("Crew")
    tyre = [(0.13, -0.10), (0.24, -0.11), (0.262, 0.0), (0.24, 0.11), (0.13, 0.10), (0.13, -0.10)]
    for x, holds, hair, short, turn in ((-0.75, True, (0.30, 0.19, 0.11), False, 0.10), (0.55, False, (0.50, 0.49, 0.48), True, -0.25)):
        dress(m, grow(lambda P: standing(P, holds), (-0.42, -0.20, -0.01), (0.42, 0.34, 1.60), 0.0095, 5200), lambda p, w: standing_look(p, holds), lambda q, only_turn: q if only_turn else q + v(x, 0, 0))
        head(None, SKIN, hair, at=(x, 0.012, 1.535), size=0.98, model=m, short=short, turn=math.pi / 2 + turn)
        if holds:
            m.spun(tyre, (0.05, 0.05, 0.055), sides=16, axis="Z", at=(x, 0.36, 1.00), rough=0.85)
    m.box((1.35, -0.05, 0.38), (0.42, 0.55, 0.76), MAIN, bevel=0.03, rough=0.35)
    m.box((1.35, -0.05, 0.78), (0.44, 0.57, 0.05), SECOND, bevel=0.01, rough=0.4)
    for k in range(2):
        for up in range(3):
            m.spun(tyre, (0.06, 0.06, 0.065), sides=14, axis="Z", at=(-1.55 - 0.02 * up, -0.22 + k * 0.46, 0.12 + up * 0.225), rough=0.85)
    m.save()


# ---- The marshals. They face the track, which is +Y in here and +X once they are done.

ORANGE, SILVER, NAVY = (0.96, 0.36, 0.06), (0.86, 0.88, 0.88), (0.10, 0.13, 0.22)
HANGS = ((0.272, -0.030, 1.150), (0.262, 0.070, 0.905))
MARSHALS = {
    # Elbow and wrist on the right and then the left, and knee and ankle on the right and then the left
    "Marshal": (HANGS, HANGS, ((0.105, 0.022, 0.490), (0.115, -0.010, 0.110)), ((0.105, 0.022, 0.490), (0.115, -0.010, 0.110))),
    "Marshal_Waves": (((0.400, 0.060, 1.500), (0.460, 0.140, 1.745)), HANGS, ((0.120, 0.050, 0.490), (0.150, 0.030, 0.110)), ((0.120, -0.010, 0.490), (0.150, -0.070, 0.110))),
    "Marshal_Runs": (((0.250, -0.250, 1.190), (0.215, -0.060, 1.020)), ((0.250, 0.170, 1.190), (0.170, 0.330, 1.330)), ((0.100, 0.330, 0.640), (0.105, 0.250, 0.250)), ((0.100, -0.040, 0.480), (0.105, -0.400, 0.390))),
}


def marshal_shape(P, pose):
    right, left, leg_right, leg_left = pose
    Q = P.copy()
    Q[..., 0] = np.abs(Q[..., 0])
    d = join(ball(P, (0, -0.010, 1.300), (0.186, 0.124, 0.215)), ball(P, (0, 0.012, 1.090), (0.168, 0.134, 0.170)), 0.08)
    d = join(d, ball(P, (0, 0.0, 0.960), (0.172, 0.124, 0.110)), 0.06)
    d = d + 0.004 * np.exp(-((P[..., 2] - 1.02) / 0.07) ** 2) * np.sin(P[..., 2] * 110 + 2.0 * noise(P, 0.09))
    yoke, _ = limb(Q, (0.02, -0.012, 1.450), (0.170, -0.012, 1.420), 0.055, 0.060)
    d = join(d, yoke, 0.06)
    for side, (knee, ankle), (elbow, wrist) in ((1, leg_right, right), (-1, leg_left, left)):
        S = P * v(side, 1, 1)
        leg, t = limb(S, (0.088, 0.0, 0.900), knee, 0.094, 0.066)
        d = join(d, leg + folds(P, t, 0.9, 0.004, 0.05, 0.25), 0.04)
        shin, t = limb(S, knee, ankle, 0.064, 0.050, 0.008)
        d = join(d, shin + folds(P, t, 0.9, 0.005, 0.95, 0.25), 0.03)
        # The foot carries on square to the shin, or flat on the ground
        down = v(*ankle) - v(*knee)
        down /= np.linalg.norm(down)
        ahead = v(0, -down[2], down[1])
        heel = v(*ankle) + down * 0.055 - ahead * 0.010
        toe = heel + ahead * 0.165
        if ankle[2] < 0.15:
            toe[2] = heel[2] - 0.012
        shoe, _ = limb(S, tuple(heel), tuple(toe), 0.048, 0.040)
        d = join(d, np.maximum(shoe, 0.004 - P[..., 2]), 0.03)
        upper, t = limb(S, (0.200, -0.010, 1.410), elbow, 0.062, 0.050, 0.006)
        d = join(d, upper + folds(P, t, 0.9, 0.0035, 0.95, 0.3), 0.04)
        lower, t = limb(S, elbow, wrist, 0.049, 0.036, 0.006, 0.25)
        d = join(d, lower + folds(P, t, 0.9, 0.003, 0.05, 0.3), 0.02)
        way = v(*wrist) - v(*elbow)
        way /= np.linalg.norm(way)
        d = join(d, ball(S, tuple(v(*wrist) + way * 0.045), (0.036, 0.038, 0.040)), 0.018)
    neck, _ = limb(P, (0, -0.012, 1.45), (0, 0.004, 1.56), 0.054, 0.052)
    return join(d, neck, 0.02)


def marshal(name):
    pose = MARSHALS[name]
    ankles = [(v(*a) * v(s, 1, 1), v(*k) * v(s, 1, 1)) for s, (k, a) in ((1, pose[2]), (-1, pose[3]))]
    hands = [(v(*w) * v(s, 1, 1), v(*e) * v(s, 1, 1)) for s, (e, w) in ((1, pose[0]), (-1, pose[1]))]

    def look(p, w):
        x, y, z = p
        for a, k in ankles:
            down = (a - k) / np.linalg.norm(a - k)
            along = float((v(*p) - a) @ down)
            if along > 0.010 and np.linalg.norm(v(*p) - a) < 0.26:
                return BLACK, 0.6
            # A reflective band round each shin
            if -0.20 < along < -0.155 and np.linalg.norm(v(*p) - a - down * along) < 0.09:
                return SILVER, 0.25
        for a, e in hands:
            way = (a - e) / np.linalg.norm(a - e)
            along = float((v(*p) - a) @ way)
            if along > 0.004 and np.linalg.norm(v(*p) - a - way * 0.045) < 0.052:
                return NAVY, 0.8
        if z > 1.500 and abs(x) < 0.12 and math.hypot(x, y) < 0.12:
            return SKIN, 0.65
        if abs(x) < 0.215 and (1.075 < z < 1.125 or (1.125 <= z < 1.44 and 0.085 < abs(x) < 0.125 and abs(y) > 0.05)):
            return SILVER, 0.25
        if 0.955 < z < 0.985 and abs(x) < 0.19:
            return NAVY, 0.8
        return ORANGE, 0.75

    turned = lambda q, only_turn: np.stack([q[:, 1], -q[:, 0], q[:, 2]], -1)
    m = Model(name)
    dress(m, grow(lambda P: marshal_shape(P, pose), (-0.62, -0.62, -0.01), (0.62, 0.50, 1.90), 0.0105, 5200), look, turned)
    head(None, SKIN, (0.24, 0.16, 0.10), at=(0.012, 0, 1.535), size=0.98, model=m, short=True)
    # A cap, with a peak
    m.ball((-0.012, 0, 1.722), (0.126, 0.106, 0.088), ORANGE, detail=3, rough=0.7)
    m.box((0.118, 0, 1.714), (0.095, 0.125, 0.010), NAVY, bevel=0.004, rough=0.7)
    m.save()


def flags():
    """Held at the bottom of the pole, which goes straight up. The cloth goes out along -X in here."""
    for name in ("Flag", "Flag_Chequered"):
        m = Model(name)
        m.tube((0, 0, -0.10), (0, 0, 1.10), 0.013, (0.80, 0.78, 0.70), sides=8, rough=0.5)
        nx, nz, wide, tall = 24, 16, 0.86, 0.62
        def at(i, k):
            a, b = i / nx, k / nz
            return v(-0.012 - wide * a, 0.075 * math.sin(a * 6.4 + b * 0.9) * a ** 0.6, 1.09 - tall * b - 0.07 * a * a)
        places = np.array([at(i, k) for i in range(nx + 1) for k in range(nz + 1)])
        normals = []
        for i in range(nx + 1):
            for k in range(nz + 1):
                n = np.cross(at(i + 0.5, k) - at(max(0, i - 0.5), k), at(i, k + 0.5) - at(i, k - 0.5))
                normals.append(n / np.linalg.norm(n))
        normals = np.array(normals)
        faces, colours = [], []
        for i in range(nx):
            for k in range(nz):
                a, b, c, d = i * (nz + 1) + k, (i + 1) * (nz + 1) + k, (i + 1) * (nz + 1) + k + 1, i * (nz + 1) + k + 1
                colour = MAIN if name == "Flag" else ((0.95, 0.95, 0.93) if (i // 4 + k // 4) % 2 else (0.03, 0.03, 0.035))
                faces += [(a, b, c), (a, c, d)]
                colours += [colour, colour]
        # Both sides of it, a hair apart
        for side in (1, -1):
            shifted = places + normals * 0.002 * side
            tris = []
            for t in faces:
                p, q, r = (shifted[j] for j in t)
                tris.append(t if np.dot(np.cross(q - p, r - p), normals[t[0]] * side) > 0 else t[::-1])
            m.skin(shifted, normals * side, tris, colours, 0.8)
        m.save()


def make():
    driver()
    helmet()
    head("Kart_Head", (0.86, 0.66, 0.54), (0.33, 0.21, 0.12))
    crew()
    for name in MARSHALS:
        marshal(name)
    flags()
