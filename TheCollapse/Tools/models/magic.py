"""The solid parts of spells: ice, and what comes down out of the sky. Everything else they are made of is light (see make_effects.py)."""
from monsters import molten
from world import *


def crystal(foot, way, long, wide, sides=6, seed=0, both_ends=False, cold=0.0):
    """One splinter of ice with flat faces: thickest a third of the way up, and a point that is not quite in the middle."""
    g = np.random.default_rng(seed)
    way = np.asarray(way, float) / np.linalg.norm(way)
    aside = np.cross(way, (0.3, 0.9, 0.2)); aside /= np.linalg.norm(aside)
    other = np.cross(way, aside)
    foot = np.asarray(foot, float)
    turns = 2 * np.pi * (np.arange(sides) + g.uniform(-0.22, 0.22, sides)) / sides

    def round_at(up, r, jitter=0.10):
        return [foot + way * long * (up + g.uniform(-jitter, jitter) * 0.6) + (aside * np.cos(a) + other * np.sin(a)) * r * g.uniform(0.86, 1.12) for a in turns]

    tip = foot + way * long + (aside * g.uniform(-1, 1) + other * g.uniform(-1, 1)) * wide * 0.22
    rings = [round_at(0.0, wide * 0.62, 0), round_at(0.30, wide), round_at(0.72, wide * 0.66)]
    tail = foot - way * long * 0.42
    faces = []
    if both_ends:
        faces += [(tail, rings[0][(i + 1) % sides], rings[0][i]) for i in range(sides)]
    for a, b in zip(rings, rings[1:]):
        for i in range(sides):
            j = (i + 1) % sides
            faces += [(a[i], a[j], b[j]), (a[i], b[j], b[i])]
    faces += [(rings[-1][i], rings[-1][(i + 1) % sides], tip) for i in range(sides)]
    v, n, look, f = [], [], [], []
    deep, pale = hexcol("0F4FA8"), hexcol("A8E6FF")
    middle = foot + way * long * 0.4
    for t in faces:
        a, b, c = [np.asarray(p, float) for p in t]
        face = np.cross(b - a, c - a); size = np.linalg.norm(face)
        if size < 1e-6:
            continue
        face /= size
        if np.dot(face, (a + b + c) / 3 - middle) < 0:
            b, c, face = c, b, -face
        shade = g.uniform(0.0, 0.30)
        f.append((len(v), len(v) + 1, len(v) + 2))
        for p in (a, b, c):
            up = np.clip(np.dot(p - foot, way) / long, 0, 1)
            m = np.clip(0.05 + 0.80 * up ** 1.6 + shade - cold, 0, 1)
            colour = deep * (1 - m) + pale * m
            v.append(p); n.append(face); look.append((*colour, 0.05 + 0.16 * m, 0.0, 0.12))
    return Mesh(np.array(v), np.array(n), np.array(look, float), np.array(f))


def spear():
    """Flies along +X, point first."""
    parts = [crystal((-14, 0, 0), (1, 0, 0), 64, 9.5, 6, 3, True)]
    for k in range(4):
        a = 2 * np.pi * k / 4 + 0.5
        parts.append(crystal((-16 + 4 * k, 5 * np.cos(a), 5 * np.sin(a)), (1, 0.42 * np.cos(a), 0.42 * np.sin(a)), 30 - 3 * k, 4.6, 5, 10 + k, True))
    return Mesh.join(parts)


def crystals(seed):
    """Growing out of the floor."""
    g = np.random.default_rng(seed)
    parts = [crystal((0, 0, -8), (g.uniform(-0.16, 0.16), g.uniform(-0.16, 0.16), 1), 96, 13, 6, seed)]
    many = 6
    for k in range(many):
        a = 2 * np.pi * (k + g.uniform(-0.2, 0.2)) / many
        out = g.uniform(10, 17)
        lean = g.uniform(0.35, 0.75)
        parts.append(crystal((out * np.cos(a), out * np.sin(a), -7), (lean * np.cos(a), lean * np.sin(a), 1), g.uniform(38, 68), g.uniform(7, 10), 5 + k % 2, seed + 50 + k))
    return Mesh.join(parts)


def splinter():
    return crystal((-10, 0, 0), (1, 0, 0), 28, 6, 5, 77, True)


def meteor():
    s = Sculpt()
    molten(s, chiselled(ball((0, 0, 0), 46), 26, 9, 4), 30, 2.4, 9)
    return s


MADE = {"Fx_Spear": spear, "Fx_Crystals_0": lambda: crystals(5), "Fx_Crystals_1": lambda: crystals(23), "Fx_Splinter": splinter, "Fx_Meteor": meteor}


def make(name):
    made = MADE[name]()
    if isinstance(made, Sculpt):
        made = made.carve((-60, -60, -60), (60, 60, 60), 2.4, 2200)
    made.save(name)
    return name
