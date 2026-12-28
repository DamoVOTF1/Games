"""The map a boss carries, and what the dead leave behind. Everything else there is to find is in stuff.py."""
from weapons import *

PARCHMENT = Finish("D9C08A", 0.85, second="8E6C3A", grain=6, amount=0.7)
COIN = Finish("FFC234", 0.3, 0.7, glow=0.3, second="E09A1E", grain=5, amount=0.4)
STRUCK = Finish("D8860F", 0.35, 0.7, glow=0.3, second="B8680A", grain=5, amount=0.4)


def floor_map():
    ink = Finish("5A2A14", 0.9, amount=0.0)
    mark = Finish("35F0A0", 0.6, glow=0.7, amount=0.0)
    s = Sculpt()

    def sheet(p):
        return np.maximum(np.abs(p[:, 1] - 1.6 * np.sin(p[:, 2] * 0.16)) - 0.8, np.maximum(np.abs(p[:, 0]) - 14 + 0.7 * noise(p, 4, 3), np.abs(p[:, 2]) - 14)) * 0.8
    s.add(sheet, PARCHMENT)
    for z in (-15, 15):
        s.add(rod((-14.5, 0, z), (14.5, 0, z), 3.0), PARCHMENT)
        for x in (-1, 1):
            s.add(rod((x * 14, 0, z), (x * 18, 0, z), 1.6), DARKWOOD)
            s.add(ball((x * 18.5, 0, z), 2.2), GOLD)
    line = [(-10, -8), (-4, -5), (-5, 2), (3, 4), (6, 9)]
    for i in range(4):
        a, b = line[i], line[i + 1]
        s.add(rod((a[0], 1.6 * np.sin(a[1] * 0.16) + 0.5, a[1]), (b[0], 1.6 * np.sin(b[1] * 0.16) + 0.5, b[1]), 0.8), ink)
    for x, z in ((6, 9),):
        for k in (-1, 1):
            s.add(rod((x - 2.6, 2.1, z - 2.6 * k), (x + 2.6, 2.1, z + 2.6 * k), 0.9), mark)
    return s, (-22, -7, -20), (22, 7, 20)


def coin(at, lean=0, way=0, r=4.3, half=0.75, sides=10):
    """A coin with a raised rim, leaning over by some degrees one way. The side nobody looks at is flat."""
    round_ = 2 * np.pi * np.arange(sides) / sides
    hoop = lambda far, z: np.stack([far * np.cos(round_), far * np.sin(round_), np.full(sides, z)], -1)
    v = np.concatenate([hoop(r * 0.74, half * 0.35), hoop(r, half), hoop(r, -half)])
    n, f, face = sides, [], [(0, k, k + 1) for k in range(1, sides - 1)]
    for k in range(sides):
        o = (k + 1) % sides
        for a in (0, n):
            f += [(k + a, k + a + n, o + a + n), (k + a, o + a + n, o + a)]
    for k in range(1, sides - 1):
        f.append((2 * n, 2 * n + k + 1, 2 * n + k))
    a = np.radians(way)
    v = v @ turn((-np.sin(a), np.cos(a), 0), lean).T + V(*at)
    return Mesh.join([Mesh.build(v, np.array(part), Sculpt().add(ball((0, 0, 0), 1), finish).finish, 25, ao=False) for part, finish in ((f, COIN), (face, STRUCK))])


def jewel(at, finish, rot, r=4.6, sides=6):
    """Cut like the one in a ring: flat on top, coming to a point underneath."""
    round_ = 2 * np.pi * np.arange(sides) / sides
    hoop = lambda far, z, by=0.0: np.stack([far * np.cos(round_ + by), far * np.sin(round_ + by), np.full(sides, z)], -1)
    v = np.concatenate([hoop(r * 0.62, r * 0.45, np.pi / sides), hoop(r, 0), [(0, 0, -r * 0.85)]])
    f = [(0, k, k + 1) for k in range(1, sides - 1)]
    for k in range(sides):
        o = (k + 1) % sides
        f += [(k, k + sides, o + sides), (k, o + sides, o), (k + sides, 2 * sides, o + sides)]
    return Mesh.build(v @ rot.T + V(*at), np.array(f), Sculpt().add(ball((0, 0, 0), 1), finish).finish, 4, ao=False)


def purse():
    """What is left of somebody who was doing well: a fat money bag on its side, and the money coming out."""
    # Drawn standing up, mouth at the top, then tipped over so that it pours towards X.
    over = turn((0, 1, 0), 101)
    at, size = V(-10, 0, 0.5), 0.86
    here = lambda f: moved(f, at, over, size)
    there = lambda points: [at + size * (V(*q) - at) for q in points]
    hide = Finish("8A4F26", 0.7, second="4E2812", grain=5, amount=0.7)
    inside = Finish("2A160B", 0.95, amount=0.0)

    def gathered(f, deep):
        """Pleats, deepest at the neck and gone by the belly."""
        def g(p):
            a = np.arctan2(p[:, 1], p[:, 0])
            near = np.exp(-((p[:, 2] - 14) / 6.5) ** 2) + 0.7 * np.clip((p[:, 2] - 16) / 8, 0, 1)
            return (f(p) + deep * near * np.cos(9 * a + 0.8 * np.sin(2 * a))) * 0.8
        return g
    s = Sculpt()
    skin = [(0, -14.5), (8, -13.6), (13.4, -9), (15.4, -2), (13.6, 5), (9, 10.6), (6.6, 14), (7.2, 17), (10, 21), (12.6, 24)]
    belly = gathered(spun([*skin, (11.2, 24.8), (8.6, 21.8), (5.6, 17.4), (0, 16.4)], soft=0.5), 0.9)
    belly = roughened(belly, lambda p: 0.7 * noise(p, 9, 4), 0.7)
    flat = lambda p: -12.6 - p[:, 2]  # it has settled
    s.add(both(here(belly), flat, 2.5), hide)
    s.add(here(disc((0, 0, 17.2), 6.4, 0.7)), inside)
    s.add(here(rough(ring((0, 0, 14.4), 7.5, 1.5), 4, 0.3)), STRING)
    s.add(here(rough(ring((0, 0, 12.2), 8.3, 1.4), 4, 0.3, 2)), STRING)
    # The knot is where it can be seen from above, with its two ends hanging.
    s.add(path(curve(there([(4, 3, 8), (3, 8, 10), (-1, 11.5, 9), (-4, 13.6, 4)]), 9), [1.0] * 9), STRING)
    s.add(path(curve(there([(4, 3, 8), (-1, 5, 12.4), (-6, 8, 12.6), (-9, 9, 12)]), 9), [1.0] * 9), STRING)
    s.add(ball(there([(4, 3, 8.4)])[0], 2.2), STRING)
    bag = s.carve((-27, -18, -15), (20, 18, 18), 0.5, 1050)
    money = [coin(*c) for c in SPILT]
    money += [jewel(*j) for j in CUT]
    whole = Mesh.join([bag, *money])
    return whole.moved(-(whole.v.max(0) + whole.v.min(0)) / 2 * 0.92, scale=0.92).shade(0.2, rays=96)


# Where, how far each leans and which way.
SPILT = [((7, 0.5, -4), 60, 350), ((9, -4.5, -8), 42, 340), ((10, 4.5, -7), 46, 20), ((13.5, 0, -7.6), 28, 5),
         ((15, -8, -11.2), 9, 300), ((17, 6, -11), 10, 40), ((21, -2, -11.8), 0, 0), ((18.5, -2.5, -9.6), 16, 20), ((11, 13, -11.8), 0, 0),
         ((8, -14, -11.8), 0, 0), ((25, 5.5, -11.8), 0, 0), ((17.5, 13.5, -10.8), 14, 130), ((23, -10.5, -11.8), 0, 0),
         ((14.5, -16, -10.6), 16, 160), ((3.4, 14.2, -11.2), 9, 180), ((13, 7, -8.6), 26, 60), ((0.4, -14.6, -11.2), 9, 180)]
CUT = [((22, 2.4, -7.6), Finish("C04CFF", 0.12, 0.1, glow=0.4, second="8A2AE8", grain=8), turn((1, 0.4, 0), 24)),
       ((16.6, -8, -6.9), Finish("28E07A", 0.12, 0.1, glow=0.35, second="10A858", grain=8), turn((0.3, 1, 0), 38)),
       ((19, 10.6, -7.8), Finish("FF3048", 0.12, 0.1, glow=0.35, second="C01030", grain=8), turn((1, 0.2, 0), -40))]


THINGS = {"Map": floor_map, "Purse": purse}


def make(name):
    made = THINGS[name]()
    if isinstance(made, Mesh):
        return made
    s, low, high = made
    return s.mesh(low, high, 0.55, 2200)
