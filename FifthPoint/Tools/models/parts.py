"""Things that more than one ship is made of. Metres, and the same way round as shipkit.py.

The small ships are made the way the Atlas is: armoured boxes on an open frame, with tanks, clamps and flat windows. Nothing here ever
meets any air, so nothing is pointed, nothing has wings, and nothing breathes in.
"""
import numpy as np

from shipkit import Paint, Ship, Skin, V, spin, unit

ORANGE = Paint("d9661b", 0.05, 0.45, vary=0.04)
CREAM = Paint("ddd7c8", 0.05, 0.48, vary=0.05)
GREY = Paint("8b9194", 0.22, 0.48, vary=0.07)
SLATE = Paint("4d555b", 0.30, 0.48, vary=0.07)
OLIVE = Paint("737868", 0.18, 0.52, vary=0.07)
COAL = Paint("23272a", 0.45, 0.5, vary=0.05)
BLACK = Paint("0c0e10", 0.3, 0.55)
STEEL = Paint("8a9093", 0.9, 0.30)
YELLOW = Paint("c99a22", 0.05, 0.5, vary=0.04)
RED = Paint("a83020", 0.05, 0.5, vary=0.04)
GLASS = Paint("0a161d", 0.9, 0.07)
WHITE = Paint("f0ede2", 0.05, 0.6)
EMBER = Paint("ff7a2a", 0, 0.5, 0.6)
SHINE = Paint("ffcf8a", 0, 0.5, 1.0)
WARM = Paint("ffd9a0", 0, 0.4, 1.0)
COOL = Paint("d4e8ff", 0, 0.4, 1.0)
AMBER = Paint("ffa030", 0, 0.5, 1.0)
PORT = Paint("ff2a18", 0, 0.5, 1.0)
STARBOARD = Paint("30ff70", 0, 0.5, 1.0)
BEAM = Paint("7fe8ff", 0, 0.4, 1.0)
BEAMDIM = Paint("2f9fc0", 0, 0.4, 0.35)
GUTS = [Paint("33383a", 0.6, 0.5), Paint("50544f", 0.6, 0.45), Paint("6d6656", 0.55, 0.5), Paint("2a2c2e", 0.7, 0.4)]
LAMPS = [WARM, Paint("fff0d8", 0, 0.4, 1.0), COOL]


def around(way, up=(0, 0, 1)):
    """Axes for something that points one way: forwards, sideways and up."""
    way = unit(V(*way))
    up = V(*up)
    if abs(way @ unit(up)) > 0.98:
        up = V(1, 0, 0)
    side = unit(np.cross(up, way))
    return np.stack([way, side, np.cross(way, side)], 1)


# ---- For the small ships ---------------------------------------------------------------------------------------------

def cham(x, wide, tall, cut, y=0.0, z=0.0):
    """A box section with its corners taken off."""
    return [V(x, y + a, z + b) for a, b in ((wide - cut, tall), (wide, tall - cut), (wide, -tall + cut), (wide - cut, -tall), (-wide + cut, -tall), (-wide, -tall + cut), (-wide, tall - cut), (-wide + cut, tall))]


def armoured(s, sections, paints, size=(1.6, 1.0), gap=0.035, height=(0.012, 0.06), greeble=0.05, stripe=None, first=True, last=True):
    s.plated(sections, paints, COAL, size=size, gap=gap, height=height, greeble=greeble, dressing=GUTS, solid=False, stripe=stripe, first=first, last=last)


def cabin(s, sections, frame, r=0.045, glass=GLASS):
    """One piece of smooth glass, or as good as, with a thin hoop where each section is and a rail along the bottom."""
    if s.open:
        return
    skin = Skin(sections, 0.46, 9.0)
    faces, _ = s.faces(sections)
    n = len(sections[0])
    for f, face in enumerate(faces):
        i, k = f // n, f % n
        # Not the floor
        if k != n // 2 - 1:
            s.patch(skin, i, k, face[4], 0, 1, 0, 1, 0, glass)
    for i in range(len(sections)):
        ring = skin.outline[i]
        low = min(q[2] for q in ring)
        # Round from the bottom of one side to the bottom of the other
        start = int(np.argmin([q[2] - 0.001 * q[1] for q in ring]))
        around_ = [ring[(start + q) % len(ring)] for q in range(len(ring))]
        over = [q for q in around_ if q[2] > low + 0.02]
        if len(over) > 2:
            s.tube(over, r * 0.8, frame, sides=6)
    for k in (n // 2 - 1, n // 2):
        s.tube([q[k] for q in sections], r, frame, sides=6)


def fairing(s, a, b, wide, paint, thick=0.30, along=(1, 0, 0), light=None):
    """A strut with a smooth skin: long the way the ship goes, and thin the other way. wide is at each end of it."""
    a, b = V(*a), V(*b)
    way, fore = unit(b - a), unit(V(*along))
    fore = unit(fore - way * (fore @ way))
    side = np.cross(way, fore)
    rings, outs = [], []
    ts = np.linspace(0, 2 * np.pi, 15)[:-1]
    for p, w in ((a, wide[0]), (b, wide[1])):
        rings.append([p + fore * np.cos(t) * w + side * np.sin(t) * w * thick for t in ts])
        outs.append([unit(fore * np.cos(t) * thick + side * np.sin(t)) for t in ts])
    for k in range(len(ts)):
        j = (k + 1) % len(ts)
        s.quad(rings[0][k], rings[0][j], rings[1][j], rings[1][k], paint, (outs[0][k], outs[0][j], outs[1][j], outs[1][k]), outs[0][k] + outs[0][j])
    if light is not None:
        for q in (1, -1):
            c0, c1 = a + (b - a) * 0.25 + side * q * (wide[0] * 0.75 + wide[1] * 0.25) * thick * 1.01, a + (b - a) * 0.8 + side * q * (wide[0] * 0.2 + wide[1] * 0.8) * thick * 1.01
            s.quad(c0 - fore * 0.035, c1 - fore * 0.03, c1 + fore * 0.03, c0 + fore * 0.035, light, out=side * q)


def capsule(s, at, way, r, long, paint, sides=20, band=None):
    """A smooth pod with round ends."""
    at, way = V(*at), unit(V(*way))
    h = long / 2
    dome = [(np.cos(t) * r * 1.25, np.sin(t) * r) for t in np.linspace(np.pi / 2, 0, 6)]
    nose = [(h - r * 1.25 + x, y) for x, y in dome]
    tail = [(-(h - r * 1.25) - x, y) for x, y in reversed(dome)]
    profile = tail + nose
    paints = [paint] * (len(profile) - 1)
    if band is not None:
        paints[len(tail) - 1] = band
    s.turned(at, way, profile, paints, sides=sides)


def truss(s, x0, x1, wide, tall, bays, r, y=0.0, z=0.0, paint=STEEL, brace=None):
    for a in (-1, 1):
        for b in (-1, 1):
            s.tube([(x0, y + a * wide, z + b * tall), (x1, y + a * wide, z + b * tall)], r, paint, sides=8)
    step = (x1 - x0) / bays
    for k in range(bays + 1):
        x = x0 + k * step
        c = [V(x, y + a * wide, z + b * tall) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
        for i in range(4):
            s.tube([c[i], c[(i + 1) % 4]], r * 0.7, brace or GUTS[1], sides=6)
            if k < bays:
                j = (i + 1) % 4
                a, b = (i, j) if k % 2 else (j, i)
                s.tube([c[a], c[b] + V(step, 0, 0)], r * 0.55, brace or GUTS[1], sides=6)


def bell(s, at, r, long, way=(-1, 0, 0)):
    """A rocket's bell, with its throat glowing."""
    at, way = V(*at), unit(V(*way))
    out = [(0, 0.52), (0.10, 0.50), (0.18, 0.42), (0.34, 0.58), (0.60, 0.80), (0.82, 0.93), (1.0, 1.0)]
    inn = [(1.0, 0.94), (0.80, 0.86), (0.58, 0.72), (0.36, 0.50), (0.24, 0.34)]
    s.turned(at, way, [(a * long, b * r) for a, b in out] + [(a * long, b * r) for a, b in inn], [STEEL, STEEL, COAL, COAL, STEEL, STEEL, BLACK, BLACK, BLACK, EMBER, EMBER], sides=28)
    s.turned(at + way * long * 0.24, way, [(0, r * 0.34), (long * 0.03, r * 0.2), (long * 0.05, 0)], SHINE, sides=20)
    for a in (0.42, 0.66):
        s.turned(at + way * long * a, way, [(-0.02 * long, r * (0.60 + 0.36 * a)), (-0.02 * long, r * (0.66 + 0.40 * a)), (0.02 * long, r * (0.68 + 0.40 * a)), (0.02 * long, r * (0.62 + 0.36 * a))], GUTS[1], sides=28)
    rot = around(way)
    for k in range(4):
        a = k * np.pi / 2 + np.pi / 4
        o = rot[:, 1] * np.cos(a) + rot[:, 2] * np.sin(a)
        s.tube([at + o * r * 0.62, at + way * long * 0.38 + o * r * 0.66], r * 0.045, STEEL, sides=6)


def tank(s, a, b, r, paint, band=None):
    """A pressure vessel, with straps round it."""
    a, b = V(*a), V(*b)
    way, long = unit(b - a), np.linalg.norm(b - a)
    dome = [(0, 0), (r * 0.10, r * 0.45), (r * 0.32, r * 0.80), (r * 0.62, r)]
    s.turned(a, way, dome + [(long - x, y) for x, y in reversed(dome)], paint, sides=28)
    for k in (0.24, 0.5, 0.76):
        s.turned(a + way * long * k, way, [(-r * 0.10, r), (-r * 0.10, r * 1.05), (r * 0.10, r * 1.05), (r * 0.10, r)], band if band and k != 0.5 else STEEL, sides=28)
    for end, w in ((a, -way), (b, way)):
        s.tube([end - w * r * 0.05, end + w * r * 0.16], r * 0.16, STEEL, sides=8)


def jets(s, at, out, size=1.0, paint=GREY):
    """A smooth pod with five small jets in it: one straight out, and one each way along the hull. Four of these at the corners of a ship can push it
    and turn it any way at all, which is what the game makes them do."""
    at, rot = V(*at), around(out, (1, 0, 0))
    capsule(s, at, (1, 0, 0), 0.23 * size, 1.05 * size, paint)
    s.turned(at, (1, 0, 0), [(-0.16 * size, 0.222 * size), (-0.16 * size, 0.240 * size), (0.16 * size, 0.240 * size), (0.16 * size, 0.222 * size)], COAL, sides=20)
    for w in (rot[:, 1], -rot[:, 1], rot[:, 2], -rot[:, 2]):
        # The ones that blow along it are at its ends
        far = 0.44 if abs(w[0]) > 0.8 else 0.19
        s.jet(at + w * far * size, w, size)
    s.jet(at + unit(V(*out)) * 0.19 * size, out, size)


def outrigger(s, root, tip, size=1.0, brace=(0.9, 0.0, 0.0), paint=GREY):
    """An arm with a pod of jets on the end of it. The further out they are, the less gas it takes to turn."""
    root, tip = V(*root), V(*tip)
    # A slim arm and a thinner one behind it, and not a fin: there is nothing out here for one to push on
    way = unit(tip - root)
    fairing(s, root, tip - way * 0.12 * size, (0.17 * size, 0.105 * size), SLATE, 0.62)
    s.tube([root - V(abs(brace[0]) * 0.75, 0, 0), root + (tip - root) * 0.80], [0.055 * size, 0.035 * size], STEEL, sides=10)
    s.turned(root + (tip - root) * 0.55, way, [(-0.05 * size, 0.10 * size), (-0.05 * size, 0.165 * size), (0.02 * size, 0.160 * size), (0.02 * size, 0.10 * size)], Paint("6fc7ff", 0, 0.4, 0.5), sides=16)
    jets(s, tip, way, size, paint)


def gun(s, at, long, r=0.1, twin=0.0):
    """Points forwards."""
    x, y, z = at
    for o in ((-twin, twin) if twin else (0,)):
        s.tube([(x, y, z + o), (x + long * 0.45, y, z + o), (x + long * 0.46, y, z + o), (x + long, y, z + o)], [r * 1.5, r * 1.35, r, r * 0.9], STEEL, sides=12)
        s.turned((x + long * 0.93, y, z + o), (1, 0, 0), [(0, r * 0.9), (0.02, r * 1.6), (long * 0.10, r * 1.6), (long * 0.10, r), (0, r * 0.7)], [COAL, COAL, STEEL, BLACK], sides=14)


def torpedo(s, at, long, r, band=RED):
    """A big one, nose forwards, with an engine of its own."""
    x, y, z = at
    h = long / 2
    s.turned((x - h, y, z), (1, 0, 0), [(0, r * 0.7), (0.04 * long, r * 0.92), (0.10 * long, r), (0.62 * long, r), (0.62 * long, r * 1.04), (0.66 * long, r * 1.04), (0.66 * long, r), (0.84 * long, r), (0.93 * long, r * 0.82), (long, r * 0.42), (long, 0)],
             [COAL, STEEL, CREAM, band, band, band, CREAM, SLATE, SLATE, STEEL], sides=20)
    s.turned((x - h, y, z), (-1, 0, 0), [(0, r * 0.4), (r * 0.7, r * 0.62), (r * 0.7, r * 0.55), (0, r * 0.2)], [STEEL, STEEL, BLACK], sides=16)
    for k in range(4):
        a = k * np.pi / 2 + np.pi / 4
        s.block((x + h * 0.55, y + np.cos(a) * r * 1.02, z + np.sin(a) * r * 1.02), (0.03 * long, r * 0.12, r * 0.12), COAL)


def ladder(s, at, up, along, steps, wide=0.36, gap=0.32):
    at, up, along = V(*at), unit(V(*up)), unit(V(*along))
    for side in (-1, 1):
        s.tube([at + along * side * wide / 2, at + along * side * wide / 2 + up * steps * gap], 0.022, STEEL, sides=6)
    for k in range(steps):
        s.tube([at - along * wide / 2 + up * (k + 0.5) * gap, at + along * wide / 2 + up * (k + 0.5) * gap], 0.018, STEEL, sides=6)


def rail(s, points, off, r=0.022, paint=YELLOW):
    """Something to hold on to outside."""
    p = [V(*a) for a in points]
    o = V(*off)
    s.tube([p[0], p[0] + o, p[-1] + o, p[-1]], r, paint, sides=6)


# ---- For the big ships -----------------------------------------------------------------------------------------------

def body(x, top, shoulder, side, belly, keel, trench=6.0, deep=8.0, y=0.0):
    """Half a cross-section, from the top down, as (y, z), but side is (y, top, bottom). y moves all of it across."""
    w, a, b = side
    out = Ship.section(x, [top, shoulder, (w, a), (w, trench), (w - deep, trench * 0.75), (w - deep, -trench * 0.8), (w, -trench), (w - 1, b), belly, keel])
    return [p + V(0, y, 0) for p in out]


def cut(sections, places):
    """The same hull with more cross-sections in it, for paint to stop at."""
    out = list(sections)
    for x in places:
        for k in range(len(out) - 1):
            a, b = out[k][0][0], out[k + 1][0][0]
            if min(a, b) < x < max(a, b):
                t = (x - a) / (b - a)
                out.insert(k + 1, [p + (q - p) * t for p, q in zip(out[k], out[k + 1])])
                break
    return out


def emitter(s, at, way, size=1.0, hull=GREY):
    """A beam cannon: a round source at the bottom of an armoured collar. It swings a little either way, and no further."""
    at, rot = V(*at), around(way)
    way = rot[:, 0]
    m = lambda rows: [(a * size, b * size) for a, b in rows]
    s.turned(at, way, m([(-26, 27), (0, 25.5), (5, 23.5), (7.5, 23.5), (7.5, 20.5), (3.0, 18.5)]), [hull, hull, STEEL, ORANGE, BLACK], sides=48)
    s.turned(at, way, m([(3.0, 18.5), (3.0, 16.0), (0.5, 15.4), (0.5, 12.8), (-2.0, 12.2), (-2.0, 9.0)]), [STEEL, BLACK, STEEL, BLACK, SLATE], sides=48)
    for x, r in ((3.1, 17.2), (0.6, 14.1), (-1.9, 10.6)):
        s.turned(at, way, m([(x, r + 0.35), (x + 0.05, r - 0.35)]), BEAMDIM, sides=48)
    s.turned(at, way, m([(-3.5, 9.4), (-0.6, 8.9), (0.2, 7.6)]), STEEL, sides=40)
    s.turned(at, way, m([(0.2, 7.6), (1.8, 5.6), (2.7, 3.0), (3.0, 0)]), BEAMDIM, sides=40)
    s.turned(at, way, m([(2.2, 3.4), (3.1, 2.0), (3.4, 0)]), BEAM, sides=32)
    for k in range(12):
        a = (k + 0.5) / 12 * 2 * np.pi
        o = rot[:, 1] * np.cos(a) + rot[:, 2] * np.sin(a)
        turn = np.stack([way, np.cross(o, way), o], 1)
        s.block(at + (o * 21.8 + way * 7.6) * size, (0.9 * size, 3.2 * size, 1.0 * size), SLATE if k % 3 else ORANGE, turn)
        s.block(at + (o * 25.6 - way * 5) * size, (4.2 * size, 1.6 * size, 1.4 * size), GUTS[k % 4], turn)
        s.tube([at + (o * 12.4 - way * 1.4) * size, at + (o * 17.6 + way * 2.4) * size], 0.45 * size, STEEL, sides=6)
    ring = np.arange(10) / 10 * 2 * np.pi
    s.bump([[at + (way * x + (rot[:, 1] * np.cos(a) + rot[:, 2] * np.sin(a)) * q) * size for a in ring] for x, q in ((-26, 27), (7, 24))])


def tubes(s, at, way, across, down, size=1.0):
    """A block of torpedo tubes, some with a warhead waiting."""
    at, rot = V(*at), around(way)
    p = lambda x, y, z: at + rot @ (V(x, y, z) * size)
    wide, tall = across * 6.3 + 1.6, down * 7.0
    s.block(p(0, 0, 0), V(4.5, wide, tall) * size, SLATE, rot)
    s.wallbox(p(0, 0, 0), V(4.5, wide, tall) * size, rot)
    for r in range(down):
        for k in range(across):
            y, z = (k - (across - 1) / 2) * 12.6, ((down - 1) / 2 - r) * 14 - 0.8
            s.turned(p(3.6, y, z), rot[:, 0], [(a * size, b * size) for a, b in ((0, 5.4), (2.2, 5.4), (3.0, 4.8), (3.0, 4.1), (-6, 3.8))], [STEEL, ORANGE, STEEL, BLACK], sides=28)
            if (r + k) % 2:
                s.turned(p(-3.5, y, z), rot[:, 0], [(a * size, b * size) for a, b in ((-1, 2.9), (5, 2.9), (7.6, 1.9), (8.8, 0))], [CREAM, RED, STEEL], sides=20)
            else:
                s.turned(p(5.4, y, z), rot[:, 0], [(a * size, b * size) for a, b in ((0, 4.2), (0.6, 4.0), (0.9, 0))], GREY, sides=20)
            s.block(p(4.6, y, z + 6.3), V(0.5, 1.2, 0.3) * size, AMBER, rot)


def hangar(s, at, way, wide, tall, deep, up=(0, 0, 1), hull=GREY):
    """A launch bay in a housing that stands out from the hull, open at the front, with its lights on."""
    at, rot = V(*at), around(way, up)
    p = lambda x, y, z: at + rot @ V(x, y, z)
    out = lambda x, y, z: rot @ V(x, y, z)
    skin = 0.10 * tall + 2
    for side in (-1, 1):
        s.block(p(-deep / 2, side * (wide / 2 + skin / 2), 0), (deep / 2, skin / 2, tall / 2 + skin), hull, rot)
        s.block(p(-deep / 2, 0, side * (tall / 2 + skin / 2)), (deep / 2, wide / 2 + skin, skin / 2), hull, rot)
        s.wallbox(p(-deep / 2, side * (wide / 2 + skin / 2), 0), (deep / 2, skin / 2, tall / 2 + skin), rot)
        s.wallbox(p(-deep / 2, 0, side * (tall / 2 + skin / 2)), (deep / 2, wide / 2 + skin, skin / 2), rot)
        s.block(p(0.6, side * (wide / 2 + skin * 0.35), 0), (0.8, skin * 0.35, tall / 2 + skin * 0.6), ORANGE, rot)
        s.block(p(0.6, 0, side * (tall / 2 + skin * 0.35)), (0.8, wide / 2 + skin * 0.6, skin * 0.35), ORANGE, rot)
        for k in range(int(tall / 5)):
            s.block(p(1.6, side * (wide / 2 + 0.8), (k + 0.5) * 5 - tall / 2), (0.4, 0.5, 1.1), AMBER, rot)
        for k in range(int(wide / 6)):
            s.block(p(1.6, (k + 0.5) * 6 - wide / 2, side * (tall / 2 + 0.8)), (0.4, 1.2, 0.5), AMBER if side < 0 else COOL, rot)
    s.quad(p(-deep, -wide / 2, -tall / 2), p(-deep, wide / 2, -tall / 2), p(-deep, wide / 2, tall / 2), p(-deep, -wide / 2, tall / 2), SLATE, out=out(1, 0, 0))
    s.wallbox(p(-deep - 1, 0, 0), (1, wide / 2, tall / 2), rot)
    s.quad(p(-deep, -wide / 2, -tall / 2 + 0.1), p(0, -wide / 2, -tall / 2 + 0.1), p(0, wide / 2, -tall / 2 + 0.1), p(-deep, wide / 2, -tall / 2 + 0.1), COAL, out=out(0, 0, 1))
    # Lit by its own ceiling, because there is only room for so many real lamps in the game
    for i in range(max(2, int(deep / 14))):
        for k in range(max(2, int(wide / 16))):
            s.block(p(-(i + 0.5) * deep / max(2, int(deep / 14)), ((k + 0.5) / max(2, int(wide / 16)) - 0.5) * wide, tall / 2 - 0.3), (4.2, 1.0, 0.25), COOL, rot)
    for k in range(int(wide / 5)):
        s.block(p(-deep + 0.4, (k + 0.5) * 5 - wide / 2, tall * 0.22), (0.3, 1.7, 1.3), WARM, rot)
    for side in (-1, 1):
        for i in range(int(deep / 12)):
            s.block(p(-(i + 0.5) * 12, side * (wide / 2 - 0.3), 0.1 * tall), (3.6, 0.25, 0.7), WARM, rot)
            s.block(p(-(i + 0.5) * 12, side * wide * 0.10, -tall / 2 + 0.25), (1.6, 0.25, 0.1), AMBER, rot)


def tower(s, tiers, paints, kit, size):
    """Decks stacked up. Each is (back, front, how wide, bottom, top, how much the sides lean in)."""
    for back, front, wide, low, high, lean in tiers:
        c = (high - low) * 0.18
        sec = lambda x, w, h: Ship.section(x, [(w - lean - c, h), (w - lean, h - c), (w, low)])
        s.plated([sec(back - lean, wide - lean, low + (high - low) * 0.7), sec(back, wide, high), sec(front, wide, high), sec(front + lean * 1.6, wide - lean, low + (high - low) * 0.55)], paints, size=size, **kit)


def windows(s, path, z, paint, wide=1.9, tall=2.3, gap=2.6, depth=0.5):
    """One long row of glass round a bridge. path is the corners, seen from above."""
    for a, b in zip(path, path[1:]):
        a, b = V(*a, z), V(*b, z)
        way = unit(b - a)
        out = unit(np.cross(way, V(0, 0, 1)))
        count = max(1, int(np.linalg.norm(b - a) / gap))
        rot = np.stack([way, -out, V(0, 0, 1)], 1)
        for k in range(count):
            s.block(a + (b - a) * (k + 0.5) / count + out * depth * 0.6, (wide / 2, depth, tall / 2), paint, rot)
        for q in (-1, 1):
            s.block((a + b) / 2 + V(0, 0, q * tall * 0.8), (np.linalg.norm(b - a) / 2 + depth, depth * 2.4, tall * 0.16), SLATE, rot)
