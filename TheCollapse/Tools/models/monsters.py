"""The two-legged monsters and bosses, dressed over the same bodies as the heroes."""
from outfits import *

ICE = Finish("BFE8FF", 0.12, 0.15, second="4E9CD8", grain=9, amount=0.8)
ICEGLOW = Finish("8FE8FF", 0.2, glow=0.8, amount=0)
ROCK = Finish("6E675E", 0.9, second="35302B", grain=9, amount=0.8)
MOSS = Finish("55682E", 0.95, second="28340F", grain=4)
BASALT = Finish("3A2E2C", 0.85, second="120C0C", grain=8, amount=0.8)
MAGMA = Finish("FF5A14", 0.5, glow=1.0, second="FFB430", grain=5, amount=0.8)
RAG = Finish("5A4632", 0.95, second="2A1E12", grain=4, amount=0.9)
VOID = Finish("050507", 1.0, amount=0)


def crystal(at, way, long, r, sides=6):
    """A pointed crystal growing from at along way."""
    at, way = V(*at), V(*way) / np.linalg.norm(way)
    side = np.cross(way, (0.3, 0.9, 0.2))
    side /= np.linalg.norm(side)
    other = np.cross(way, side)
    n = [np.cos(k * 2 * np.pi / sides) * side + np.sin(k * 2 * np.pi / sides) * other for k in range(sides)]

    def f(p):
        q = p - at
        t = q @ way / long
        flat = np.max([q @ k for k in n], axis=0)
        wide = r * np.where(t < 0.62, 0.8 + 0.32 * np.clip(t, 0, 1), 1.0 * np.clip((1 - t) / 0.38, 0, 1))
        return np.maximum(flat - wide, -q @ way - r * 0.5) * 0.75
    return f


def cracked(f, size, wide, seed=0, deep=3.2):
    """f with cracks cut a little way into it."""
    def g(p):
        inside = np.array(f(p), float)
        near = np.abs(inside) < deep + 8
        if near.any():
            a, b, _ = cells(p[near], size, seed)
            inside[near] = np.maximum(inside[near], np.minimum(wide - (b - a), inside[near] + deep))
        return inside
    return g


def molten(s, f, size, wide, seed=0, crust=BASALT, deep=1.2):
    """Rock with fire showing through its cracks."""
    s.add(cracked(chiselled(f, size, 1.5, seed + 3), size, wide, seed), crust)
    s.add(lambda p: f(p) + deep, MAGMA)


def eyes(s, finish, at, r, squash=1.0, wide=4.4):
    for x in (-1, 1):
        s.add(ball((x * wide, at[1], at[2]), (r, r * 0.8, r * squash)), finish)


def ragged_skirt(o, cloth, low, flare, points=9, deep=9, grow=2.0, top=106):
    base = trunk(o.sex, grow, low - deep, top, flare=flare, grain=0.8)

    def f(p):
        a = np.arctan2(p[:, 1], p[:, 0]) / (2 * np.pi)
        hem = low - deep * (np.abs((a * points) % 1 - 0.5) * 2) * (0.6 + 0.4 * np.sin(a * 23))
        return np.maximum(base(p), (hem - p[:, 2]) * 0.8)
    slit = lambda q: np.maximum(np.abs(np.abs(q[:, 0]) - 17) - 0.7 - 0.09 * (100 - q[:, 2]), q[:, 2] - 95)
    o.on("pelvis").add(cut(f, slit), cloth)


def goblin(sex):
    o = Outfit(sex)
    skin = Finish("6F8A34", 0.65, second="38491A", grain=7, amount=0.6)
    glow = Finish("FFD23A", 0.3, glow=1.0, amount=0)
    h = o.on("head")
    # A head too big for the body, all nose and ears.
    h.add(ball((0, 2, 169), (14.5, 14.5, 14.0)), skin)
    h.add(ball((0, 9, 160), (11, 10, 8)), skin, 3)
    h.add(rough(path([(0, 14, 169), (0, 25, 165), (0, 30, 159)], [3.6, 3.8, 2.4]), 4, 0.5, 2), skin, 2)
    for x in (-1, 1):
        ear = lambda p, x=x: np.maximum(path([(x * 12, 0, 170), (x * 25, -4, 176), (x * 38, -8, 183)], [6.5, 6.0, 0.6])(p), np.abs(p[:, 1] + 0.3 * np.abs(p[:, 0]) - 3.0) - 2.0)
        h.add(ear, skin, 1.5)
        h.add(path([(x * 3, 15.0, 176.5), (x * 11, 11.0, 178)], [2.4, 1.6]), skin, 1.0)
        h.add(path([(x * 4, 17.5, 157.5), (x * 4.6, 18.5, 162.5)], [1.5, 0.3]), BONE)
    eyes(h, glow, (0, 13.2, 172.2), 3.0, 0.85, 6.0)
    h.add(cut(ball((0, 17, 158), (8.5, 4, 2.4)), ball((0, 17, 161), (9, 6, 2.6))), DARK)
    # A leather cap with a bent nail in it.
    h.add(both(rough(ball((0, 0, 172), (15.6, 15.8, 13.6)), 5, 0.8, 4), lambda p: 177.5 - p[:, 2] + 0.25 * p[:, 1]), RAG)
    h.add(path([(4, 1, 184), (7, 0, 192), (12, -1, 194)], [1.5, 1.2, 0.8]), IRON)
    c = o.on("spine_05")
    c.add(trunk(sex, 1.2, 121, 150, grain=0.6), RAG)
    c.add(both(trunk(sex, 3.2, 114, 152), moved(box((0, 0, 0), (2.4, 60, 60)), (0, 0, 134), turn((0, 1, 0), -34))), LEATHER)
    for k in range(9):
        a = np.radians(20 + k * 17.5)
        c.add(path([(13 * np.cos(a), 2 + 13 * np.sin(a), 148 - 6 * np.sin(a)), (13.5 * np.cos(a), 2 + 14.5 * np.sin(a), 142.5 - 6 * np.sin(a))], [1.5, 0.4]), BONE)
    u = o.on("upperarm_l")
    at = o.j["upperarm"]
    u.add(both(shell(ball((at[0] + 2, at[1], at[2]), (12, 12, 10.5)), 1.4), lambda p: at[2] - 1 - p[:, 2]), IRON)
    u.add(path([(at[0] + 3, at[1], at[2] + 9), (at[0] + 9, at[1], at[2] + 20)], [2.6, 0.3]), BONE)
    o.on("lowerarm_l").add(o.limb("lowerarm", "hand", 1.3, 0.35, 0.95), RAG)
    ragged_skirt(o, RAG, 84, 5, 7, 10)
    o.on("pelvis").add(trunk(sex, 3.4, 100, 105), LEATHER)
    o.on("pelvis").add(box((17.5, 6, 96), (5.5, 6, 6.5), soft=2.5), LEATHER)
    for k in range(3):
        o.on("pelvis").add(ball((15 + 2.5 * k, 5 + k, 102.5), 2.8), ROCK)
    o.on("calf_l").add(o.limb("calf", "foot", 1.4, 0.45, 0.98), RAG)
    f = o.on("foot_l")
    b = o.j["ball"]
    f.add(ball((b[0], b[1] - 3, 4.6), (8.5, 14, 5.4)), skin)
    for k in (-1, 0, 1):
        f.add(path([(b[0] + k * 5, b[1] + 8, 3.6), (b[0] + k * 6, b[1] + 15, 2.0)], [2.6, 0.4]), BONE)
    return o


def shardcaster(sex):
    o = Outfit(sex)
    robe = Finish("2C5080", 0.85, second="0E1E3A", grain=8)
    trim = Finish("A8C8E0", 0.4, 0.6, second="4A6A88", grain=4)
    h = o.on("head")
    cowl = lambda p: np.minimum(ball((0, 0, 168), (13.6, 15.4, 16.6))(p), path([(0, -2, 180), (0, -6, 192), (0, -12, 200)], [8, 4.2, 0.8])(p))
    mouth = lambda p: ball((0, 17, 165), (9.4, 15, 13))(p)
    h.add(cut(rough(cowl, 6, 0.6, 3), mouth), robe)
    h.add(cut(both(lambda p: cowl(p) - 1.1, lambda p: mouth(p) - 2.4), mouth), trim)
    h.add(ball((0, 4, 166), (9.6, 9.5, 12.5)), VOID)
    eyes(h, ICEGLOW, (0, 12.4, 167.5), 2.3, 0.7, 4.0)
    for x, z, t in ((0, 186, 0), (-1, 183, -30), (1, 183, 30)):
        h.add(crystal((x * 7, 4, z - 4), (np.sin(np.radians(t)), 0.15, np.cos(np.radians(t))), 21 - abs(x) * 5, 3.0), ICE)
    tunic(o, robe, trim, long=58, flare=11.0)
    o.pieces.pop("pelvis")
    ragged_skirt(o, robe, 56, 12, 9, 9, 2.2)
    p = o.on("pelvis")
    p.add(trunk(sex, 3.6, 100, 106), trim)
    p.add(crystal((0, 17, 103), (0, 1, 0), 6, 3.6), ICEGLOW)
    c = o.on("spine_05")
    rng = np.random.default_rng(4)
    for x in (-1, 1):
        for k in range(5):
            at = (x * (8 + 3.2 * k), -6 - rng.random() * 5, 148 - 2.0 * k)
            c.add(crystal(at, (x * (0.25 + 0.22 * k), -0.35, 1), 28 - 4 * k + 6 * rng.random(), 3.8), ICE if k % 3 else ICEGLOW)
    arms(o, robe, trim, trim)
    w = o.on("lowerarm_l")
    w.parts = []
    w.add(rough(o.limb("lowerarm", "hand", 1.8, 0.0, 0.96, (0, 6)), 6, 0.5, 4), robe)
    a = o.along("lowerarm", "hand", 0.6)
    w.add(crystal((a[0] + 3, a[1] - 4, a[2] + 2), (0.7, -0.5, 0.5), 15, 2.6), ICE)
    boots(o, Finish("203A5C", 0.8, second="0A1424"), trim)
    return o


def brute(sex):
    o = Outfit(sex)
    hide = Finish("6A2A1C", 0.75, second="2A0C08", grain=8, amount=0.7)
    h = o.on("head")
    h.add(ball((0, 3, 166), (12.5, 13.5, 13.5)), hide)
    h.add(ball((0, 11, 158), (10.5, 9.5, 8.0)), hide, 3)
    for x in (-1, 1):
        h.add(chiselled(path([(x * 9, 2, 175), (x * 21, 2, 180), (x * 28, 8, 192), (x * 25, 14, 203)], [5.4, 4.8, 3.2, 0.5]), 6, 0.8, 3), BONE)
        h.add(path([(x * 6.5, 19, 156), (x * 8, 21, 165)], [2.3, 0.4]), BONE)
        h.add(path([(x * 2, 16, 172.5), (x * 10, 12.5, 175)], [2.8, 2.0]), hide, 1)
    eyes(h, MAGMA, (0, 14.4, 169), 2.4, 0.7, 5.0)
    # An iron jaw bolted on.
    h.add(cut(shell(ball((0, 10, 157), (12.6, 12.4, 9.6)), 1.3), lambda p: 160.5 - p[:, 2] - 100 * (p[:, 1] < 6) + 100 * 0 if False else np.minimum(158.5 - p[:, 2], 0) + np.where(p[:, 2] > 158.5, -(p[:, 2] - 158.5), 1.0)), IRON)
    h.add(both(ball((0, 0, 172), (13.6, 14.6, 13)), lambda p: 178.0 - p[:, 2]), IRON)
    c = o.on("spine_05")
    c.add(trunk(sex, 3.0, 118, 152, grain=0.8), hide)
    plate = lambda p: np.maximum(trunk(sex, 6.0, 120, 150)(p), np.abs(p[:, 0]) - 21)
    molten(c, plate, 13, 1.3, 2)
    c.add(path([(-14, -8, 150), (0, -15, 156), (14, -8, 150)], [9, 11, 9]), hide, 4)
    o.on("spine_03").add(trunk(sex, 4.5, 104, 121, grain=0.6), hide)
    u = o.on("upperarm_l")
    at = o.j["upperarm"]
    u.add(o.limb("upperarm", "lowerarm", 4.0, 0, 0.95), hide)
    molten(u, ball((at[0] + 4, at[1], at[2] + 1), (16, 16, 13)), 10, 1.2, 5)
    for a, z in ((0.0, 14), (0.7, 11), (-0.7, 11)):
        u.add(crystal((at[0] + 7 + abs(a) * 3, at[1] + a * 12, at[2] + 7), (0.6, a * 0.6, 1), z + 7, 3.4, 5), BASALT)
    w = o.on("lowerarm_l")
    w.add(o.limb("lowerarm", "hand", 3.4, 0, 0.96), hide)
    w.add(o.limb("lowerarm", "hand", 5.0, 0.45, 0.92), IRON)
    for t in (0.52, 0.68, 0.84):
        q = V(*o.along("lowerarm", "hand", t))
        w.add(crystal(q + V(4, -4, 1), (0.8, -0.6, 0.4), 11, 2.0, 4), IRON)
    w.add(ball(o.j["hand"] + V(2, 4, -4), (8, 8, 8)), hide, 2)
    ragged_skirt(o, RAG, 78, 7, 8, 10, 3.5)
    p = o.on("pelvis")
    p.add(trunk(sex, 5.6, 98.5, 107), LEATHER)
    p.add(ball((0, 20, 103), (7, 5, 7)), BONE)
    p.add(ball((0, 21, 97), (4.6, 4, 4)), BONE)
    for x in (-1, 1):
        p.add(ball((x * 2.8, 24, 104), 1.9), VOID)
    o.on("thigh_l").add(o.limb("thigh", "calf", 2.0, 0.1, 1.0), hide)
    cl = o.on("calf_l")
    cl.add(o.limb("calf", "foot", 2.2, 0, 1), hide)
    cl.add(o.limb("calf", "foot", 4.4, 0.3, 0.8), IRON)
    f = o.on("foot_l")
    b = o.j["ball"]
    f.add(ball((b[0], b[1] - 5, 6), (10, 15, 7.5)), hide)
    for k in (-1, 0, 1):
        f.add(path([(b[0] + k * 6, b[1] + 6, 4.5), (b[0] + k * 7, b[1] + 13, 2.4)], [3.2, 0.6]), BASALT)
    return o


def imp(sex):
    o = Outfit(sex)
    skin = Finish("A02E18", 0.6, second="460C08", grain=6, amount=0.7)
    glow = Finish("FFC040", 0.3, glow=1.0, amount=0)
    h = o.on("head")
    h.add(ball((0, 2, 168), (12.5, 13, 13)), skin)
    h.add(path([(0, 9, 160), (0, 15, 153)], [8, 2.6]), skin, 3)
    h.add(path([(0, 14, 167), (0, 20, 163)], [2.4, 1.2]), skin, 1)
    for x in (-1, 1):
        h.add(path([(x * 7, 6, 177), (x * 14, 4, 190), (x * 13, -6, 203), (x * 6, -14, 208)], [4.0, 3.4, 2.4, 0.4]), DARKWOOD)
        h.add(lambda p, x=x: np.maximum(path([(x * 11, 0, 168), (x * 27, -7, 178)], [5, 0.6])(p), np.abs(p[:, 1] + 0.35 * np.abs(p[:, 0]) - 3.5) - 1.8), skin, 1)
        h.add(path([(x * 2, 15.0, 173.5), (x * 10, 10.5, 178)], [2.0, 1.4]), skin, 0.8)
    eyes(h, glow, (0, 12.8, 170), 2.8, 0.7, 5.2)
    grin = both(ball((0, 13.5, 158), (8.5, 6, 3.6)), lambda p: ball((0, 14, 162), (10, 9, 4.6))(p) * -1)
    h.add(grin, glow)
    c = o.on("spine_05")
    # Small ragged wings.
    for x in (-1, 1):
        root, wrist, tip = V(x * 6, -11, 143), V(x * 27, -25, 166), V(x * 55, -29, 150)
        c.add(path([root, wrist, tip], [2.6, 2.1, 0.5]), skin)
        fingers = [V(x * 44, -27, 126), V(x * 30, -23, 116)]
        for q in fingers:
            c.add(path([wrist, q], [1.7, 0.5]), skin)

        def membrane(p, x=x, root=root, wrist=wrist, tip=tip):
            u, w = p[:, 0] * x, p[:, 2]
            top = np.where(u < 27, np.interp(u, [6, 27], [143, 166]), np.interp(u, [27, 55], [166, 150]))
            low = np.interp(u, [6, 12, 21, 30, 37, 44, 50, 55], [126, 127, 124, 116, 125, 126, 139, 150])
            sheet = np.abs(p[:, 1] - np.interp(u, [6, 27, 55], [-11, -24, -28])) - 0.9
            return np.maximum(np.maximum(sheet, np.maximum(w - top, low - w)), np.maximum(5 - u, u - 55)) * 0.75
        c.add(membrane, Finish("5A1810", 0.8, second="1E0606", grain=5))
    ragged_skirt(o, RAG, 88, 4, 6, 8, 1.6)
    p = o.on("pelvis")
    p.add(trunk(sex, 2.6, 100, 104.5), LEATHER)
    p.add(path([(0, -10, 98), (3, -26, 88), (-3, -38, 92), (3, -46, 106)], [3.6, 2.8, 2.0, 1.3]), skin)
    p.add(crystal((3, -45, 104), (0.1, -0.2, 1), 13, 4.4, 4), BASALT)
    o.on("lowerarm_l").add(o.limb("lowerarm", "hand", 1.2, 0.4, 0.95), IRON)
    f = o.on("foot_l")
    b, a = o.j["ball"], o.j["foot"]
    f.add(ball((a[0], a[1], 6), (6.6, 8, 6.6)), DARKWOOD)
    f.add(ball((b[0], b[1] - 4, 4.4), (7.4, 10, 5.2)), DARKWOOD, 2)
    return o


def golem(sex):
    o = Outfit(sex)
    glow = Finish("FFA030", 0.4, glow=1.0, second="FFD870", grain=5)
    seed = [0]

    def slab(bone, at, half, tilt=(0, 0, 1, 0), size=11, moss=False):
        seed[0] += 1
        shape = chiselled(box(at, half, turn(tilt[:3], tilt[3]) if tilt[3] else None, soft=min(half) * 0.35), size, 2.6, seed[0])
        o.on(bone).add(cracked(shape, size * 1.7, 0.7, seed[0] + 40), ROCK)
        if moss:
            top = V(at[0], at[1], at[2] + half[2] * 0.72)
            o.on(bone).add(rough(ball(top, (half[0] * 0.95, half[1] * 0.95, half[2] * 0.42)), 4.5, 2.2, seed[0]), MOSS)
    slab("head", (0, 3, 167), (13, 13.5, 12.5), (0, 0, 1, 6), 9, True)
    slab("head", (0, 13.5, 173.5), (12.5, 4.5, 3.6), size=7)
    slab("head", (0, 11, 157.5), (9.5, 8, 5.0), size=7)
    eyes(o.on("head"), glow, (0, 16.2, 168), 2.7, 0.6, 5.2)
    slab("spine_05", (0, 1, 137), (24, 19, 15.5), (0, 1, 0, 3), 13)
    slab("spine_05", (-9, -13, 147), (12, 10, 11), (0, 1, 0, -14), 10, True)
    slab("spine_05", (12, -11, 146), (10, 10, 9), (0, 1, 0, 18), 9, True)
    c = o.on("spine_05")
    c.add(crystal((0, 14, 137), (0, 1, 0), 10, 6.5, 6), glow)
    for a in range(0, 360, 60):
        q = V(11 * np.cos(np.radians(a)), 19.2, 137 + 11 * np.sin(np.radians(a)))
        c.add(box(q, (1.4, 2.2, 3.6), turn((0, 1, 0), 90 - a)), glow)
    slab("spine_03", (0, 2.5, 114), (16.5, 13.5, 9), size=9)
    slab("pelvis", (0, 1.5, 98), (19.5, 14, 9.5), size=10)
    slab("pelvis", (0, 13, 88), (7, 4.5, 9), size=8)
    at = o.j["upperarm"]
    slab("upperarm_l", (at[0] + 7, at[1], at[2] + 4), (14.5, 14.5, 12.5), (0, 1, 0, 20), 10, True)
    q = o.along("upperarm", "lowerarm", 0.7)
    slab("upperarm_l", q, (8.6, 8.6, 10), (0, 1, 0, -35), 8)
    q = o.along("lowerarm", "hand", 0.45)
    slab("lowerarm_l", q, (10.5, 13.5, 10.5), (1, 0, 0, -35), 8)
    q = o.j["hand"]
    slab("hand_l", q + V(3, 5, -5), (10, 9.5, 9.5), (1, 0.4, 0, -30), 7)
    slab("thigh_l", o.along("thigh", "calf", 0.45), (11.5, 11.5, 14), size=9)
    slab("calf_l", o.along("calf", "foot", 0.45), (12, 12.5, 15), size=9)
    slab("foot_l", (o.j["ball"][0], 5, 6), (12, 18, 7), size=8)
    return o


def warden(sex):
    o = Outfit(sex)
    steel = Finish("86A8CC", 0.3, 0.5, second="35506E", grain=8)
    dark = Finish("34507A", 0.45, 0.4, second="16233A", grain=8)
    fur = Finish("D8DCDC", 0.95, second="6E7C88", grain=3, amount=0.9)
    h = o.on("head")
    h.add(ball((0, 2, 168), (12.6, 14.4, 15.4)), steel)
    h.add(box((0, 15.5, 165), (1.8, 2.4, 13), soft=1), dark)
    h.add(both(shell(ball((0, 2, 168), (13.2, 15.2, 16)), 1.2), lambda p: np.abs(p[:, 2] - 177.5) - 2.4), dark)
    h.add(box((0, 15.6, 169), (8.6, 2.0, 2.2), soft=0.6), VOID)
    eyes(h, ICEGLOW, (0, 17.0, 169), 2.0, 0.8, 4.4)
    for x in (-1, 1):
        # Great branching horns of ice.
        h.add(chiselled(path([(x * 10, 0, 176), (x * 23, -3, 182), (x * 32, 0, 196), (x * 30, 5, 213)], [5.0, 4.6, 3.4, 0.5]), 7, 1.0, 3), ICE)
        h.add(path([(x * 24, -2, 184), (x * 37, 4, 188)], [3.0, 0.4]), ICE)
        h.add(path([(x * 32, 0, 196), (x * 43, 2, 206)], [2.6, 0.4]), ICE)
    c = o.on("spine_05")
    c.add(trunk(sex, 4.6, 119, 151), steel)
    c.add(both(trunk(sex, 5.8, 119, 151), lambda p: np.abs(p[:, 0]) - 2.6), dark)
    c.add(crystal((0, 17, 138), (0, 1, 0.1), 9, 5.5, 6), ICEGLOW)
    c.add(rough(path([(-20, -4, 151), (0, -12, 157), (20, -4, 151)], [7.5, 9, 7.5]), 3.2, 2.0, 5), fur)
    c.add(rough(path([(-18, 6, 151), (0, 13, 149), (18, 6, 151)], [5.5, 4.0, 5.5]), 3.2, 1.6, 6), fur)
    cape = lambda p: np.maximum(np.abs(p[:, 1] + 17 + 0.16 * (150 - p[:, 2]) + 1.6 * np.sin(p[:, 0] * 0.42)) - 1.4, np.maximum(np.abs(p[:, 0]) - 19 - 0.10 * (150 - p[:, 2]), np.maximum(p[:, 2] - 151, 84 + 6 * np.abs((p[:, 0] / 9) % 1 - 0.5) * 2 - p[:, 2]))) * 0.7
    c.add(cape, Finish("28446C", 0.9, second="0E1A30", grain=8))
    o.on("spine_03").add(trunk(sex, 2.8, 104, 121), dark)
    u = o.on("upperarm_l")
    at = o.j["upperarm"]
    u.add(o.limb("upperarm", "lowerarm", 3.0, 0, 0.92), dark)
    u.add(chiselled(ball((at[0] + 4, at[1], at[2] + 2), (15.5, 15, 12.5)), 10, 1.4, 6), steel)
    for a, l in ((-0.5, 20), (0.1, 27), (0.6, 19)):
        u.add(crystal((at[0] + 7, at[1] + a * 13, at[2] + 8), (0.55, a * 0.5, 1), l, 3.6), ICE)
    w = o.on("lowerarm_l")
    w.add(o.limb("lowerarm", "hand", 3.0, 0.05, 0.98, (0, 1.4)), steel)
    w.add(o.limb("lowerarm", "hand", 4.2, 0.82, 0.92), dark)
    w.add(crystal(V(*o.along("lowerarm", "hand", 0.35)) + V(3, -3, 2), (0.8, -0.5, 0.6), 15, 2.8), ICE)
    ragged_skirt(o, dark, 70, 9, 8, 7, 3.0)
    p = o.on("pelvis")
    p.add(trunk(sex, 5.0, 99, 106.5), LEATHER)
    for a in (-40, 0, 40):
        r = turn((0, 0, 1), a)
        p.add(moved(box((0, 21.5, 90), (6.4, 1.6, 12), turn((1, 0, 0), 10), soft=1), (0, 0, 0), r), steel)
    o.on("thigh_l").add(o.limb("thigh", "calf", 1.6, 0.2, 0.95), dark)
    cl = o.on("calf_l")
    cl.add(o.limb("calf", "foot", 3.0, 0.02, 1.0), steel)
    cl.add(crystal(o.j["calf"] + V(0, 8, 0), (0, 0.8, 0.9), 13, 4.0, 5), ICE)
    f = o.on("foot_l")
    b = o.j["ball"]
    f.add(ball((b[0] - 0.5, b[1] - 5, 5.6), (9.0, 16.5, 7.0)), steel)
    f.add(path([(b[0], b[1] + 8, 4), (b[0], b[1] + 18, 5)], [4, 0.6]), dark)
    return o


def tyrant(sex):
    o = Outfit(sex)
    black = Finish("2A2024", 0.4, 0.75, second="0C080A", grain=8)
    gold = Finish("C87A28", 0.35, 0.9, second="5A2A0C", grain=6)
    h = o.on("head")
    molten(h, ball((0, 3, 167), (13, 14, 15)), 9, 1.1, 3)
    h.add(cut(ball((0, 5, 163), (13.6, 14.4, 11)), lambda p: ball((0, 22, 164), (8, 9, 6))(p)), black)
    eyes(h, Finish("FFE070", 0.3, glow=1.0, amount=0), (0, 16.0, 169.5), 2.8, 0.7, 5.0)
    for k in range(7):
        a = np.radians(-10 + k * 200 / 6)
        way = V(np.cos(a) * 0.35, -0.2 + np.sin(a) * 0.35, 1)
        h.add(crystal((11.5 * np.cos(a), 2 + 12.5 * np.sin(a), 175), way, 18 + 10 * (k % 2), 3.2, 4), gold)
    h.add(ring((0, 2.4, 176), 12.6, 2.4, squash=(1, 1.08)), gold)
    for x in (-1, 1):
        h.add(chiselled(path([(x * 11, 0, 172), (x * 27, -2, 172), (x * 37, 8, 184), (x * 33, 16, 198)], [6.0, 5.4, 3.6, 0.5]), 7, 1.0, 5), BASALT)
        for t, z in ((20, 171.5), (30, 175)):
            h.add(ring((x * t, 1, z), 5.0, 1.0, axis=0), MAGMA)
    c = o.on("spine_05")
    molten(c, trunk(sex, 7.0, 119, 152), 13, 1.3, 7)
    c.add(both(trunk(sex, 9.0, 121, 146), lambda p: np.abs(np.abs(p[:, 0]) - 12) - 6.5 + 0.25 * np.maximum(0, 140 - p[:, 2])), black)
    c.add(crystal((0, 20, 137), (0, 1, 0), 8, 6.0, 6), MAGMA)
    for x in (-1, 1):
        for k in range(3):
            c.add(crystal((x * (7 + 6 * k), -15, 146 - 5 * k), (x * 0.35, -0.8, 0.75), 24 - 4 * k, 4.4, 5), BASALT)
    o.on("spine_03").add(trunk(sex, 5.0, 103, 121), black)
    u = o.on("upperarm_l")
    at = o.j["upperarm"]
    u.add(o.limb("upperarm", "lowerarm", 4.4, 0, 0.95), BASALT)
    molten(u, ball((at[0] + 6, at[1], at[2] + 2), (18, 17, 14)), 11, 1.2, 9)
    u.add(both(shell(ball((at[0] + 6, at[1], at[2] + 3), (19.4, 18.4, 15.4)), 1.3), lambda p: np.abs(p[:, 2] - at[2] - 4) - 2.2), gold)
    for a in (-0.7, 0, 0.7):
        u.add(crystal((at[0] + 11, at[1] + a * 13, at[2] + 9), (0.7, a * 0.6, 1), 22 - abs(a) * 7, 4.0, 4), black)
    w = o.on("lowerarm_l")
    molten(w, o.limb("lowerarm", "hand", 5.4, 0.0, 0.98), 9, 1.1, 11)
    w.add(o.limb("lowerarm", "hand", 7.2, 0.70, 0.90), gold)
    w.add(chiselled(ball(o.j["hand"] + V(2, 4, -4), (9, 9, 9)), 6, 1.2, 4), BASALT)
    ragged_skirt(o, Finish("4A120C", 0.9, second="180404", grain=6), 66, 10, 9, 10, 4.0)
    p = o.on("pelvis")
    p.add(trunk(sex, 6.6, 98, 107), gold)
    p.add(crystal((0, 20, 102.5), (0, 1, 0), 7, 6, 6), MAGMA)
    for a in (-45, 0, 45):
        p.add(moved(box((0, 23.5, 88), (7.2, 1.8, 13), turn((1, 0, 0), 9), soft=1), (0, 0, 0), turn((0, 0, 1), a)), black)
    o.on("thigh_l").add(o.limb("thigh", "calf", 2.6, 0.1, 1), black)
    cl = o.on("calf_l")
    molten(cl, o.limb("calf", "foot", 4.6, 0, 1), 9, 1.1, 13)
    cl.add(crystal(o.j["calf"] + V(0, 9, 0), (0, 0.7, 1), 16, 4.6, 4), gold)
    f = o.on("foot_l")
    b = o.j["ball"]
    f.add(chiselled(ball((b[0], b[1] - 5, 6), (11, 18, 8)), 8, 1.2, 3), BASALT)
    return o


def queen(sex):
    o = Outfit(sex)
    gown = Finish("B8CCDC", 0.5, 0.15, second="5E7E9C", grain=9, amount=0.7)
    deep = Finish("3E5C86", 0.6, 0.2, second="16243E", grain=8)
    silver = Finish("DCE6F0", 0.2, 0.95, second="7E92A8", grain=5)
    hair = Finish("F0F6FA", 0.6, second="9CB4C8", grain=3, amount=0.8)
    skin = Finish("B4CCE0", 0.35, second="6E92B4", grain=9)
    h = o.on("head")
    face(h, sex, skin, eyes=ICEGLOW)
    long_hair(h, hair, tail=False)
    h.add(rough(path([(0, -9, 170), (0, -17, 154), (0, -20, 132), (3, -20, 112)], [10.5, 9.5, 7.5, 1.5]), 3.4, 1.0, 5), hair, 2)
    h.add(ring((0, 1, 177.4), 11.6, 1.6, squash=(1, 1.12)), silver)
    for k in range(9):
        a = np.radians(k * 180 / 8)
        up = 12 + 20 * np.sin(a) ** 2 * (1 if k % 2 == 0 else 0.62)
        h.add(crystal((11.4 * np.cos(a), 1 + 12.4 * np.sin(a), 176), (0.5 * np.cos(a), 0.22 * np.sin(a) - 0.05, 1), up, 2.3), ICE if k % 2 else ICEGLOW)
    c = o.on("spine_05")
    c.add(trunk(sex, 1.6, 119, 146, grain=0.3), gown)
    for x in (-1, 1):
        c.add(ball((x * 6.6, 10.5, 131.5), (7.0, 6.8, 6.6)), gown, 2.5)
        # A collar of ice behind the head.
        for k in range(5):
            c.add(crystal((x * (3 + 4 * k), -11 + 1.6 * k, 146 - 0.8 * k), (x * (0.10 + 0.22 * k), -0.42, 1), 38 - 5 * k, 3.6), ICE)
    c.add(both(trunk(sex, 2.6, 119, 146), lambda p: np.abs(np.abs(p[:, 0]) - 0.35 * (p[:, 2] - 116)) - 1.3), silver)
    c.add(crystal((0, 15, 141), (0, 1, -0.2), 5, 3.4), ICEGLOW)
    o.on("spine_03").add(trunk(sex, 1.0, 104, 121), deep)
    u = o.on("upperarm_l")
    u.add(o.limb("upperarm", "lowerarm", 1.2, 0.0, 0.98), deep)
    at = o.j["upperarm"]
    u.add(chiselled(ball((at[0] + 1.5, at[1], at[2] + 1), (9.5, 9.5, 7.5)), 6, 0.9, 3), silver)
    for a in (-0.5, 0.5):
        u.add(crystal((at[0] + 4, at[1] + a * 7, at[2] + 5), (0.8, a, 0.8), 13, 2.2), ICE)
    w = o.on("lowerarm_l")
    w.add(rough(o.limb("lowerarm", "hand", 1.6, 0.0, 0.94, (0, 9)), 6, 0.5, 4), gown)
    p = o.on("pelvis")
    base = trunk(sex, 1.8, 4, 107, flare=22.0, grain=1.0)
    front = lambda q: np.maximum(np.abs(q[:, 0]) - 0.17 * (96 - q[:, 2]), np.maximum(q[:, 2] - 92, -q[:, 1]))
    p.add(cut(base, front), gown)
    p.add(cut(both(lambda q: base(q) - 0.8, lambda q: 11 + 3 * np.sin(np.arctan2(q[:, 1], q[:, 0]) * 14) - q[:, 2] if False else q[:, 2] - 13 - 4 * np.abs(np.sin(np.arctan2(q[:, 1], q[:, 0]) * 9))), front), ICE)
    p.add(trunk(sex, 3.0, 101, 106), silver)
    boots(o, deep, silver)
    return o


def shade(sex):
    o = Outfit(sex)
    cloak = Finish("16141E", 0.95, second="050508", grain=6, amount=0.8)
    glow = Finish("E8D8FF", 0.3, glow=1.0, amount=0)
    violet = Finish("7A48FF", 0.4, glow=0.6, amount=0)
    h = o.on("head")
    outside = lambda p: np.minimum(ball((0, 0, 168), (15, 17.5, 18.5))(p), path([(0, -4, 180), (0, -16, 190), (0, -28, 186)], [11, 6.5, 0.8])(p))
    opening = lambda p: ball((0, 20, 164), (10.5, 19, 15))(p)
    h.add(cut(rough(outside, 7, 0.9, 3), opening), cloak)
    h.add(ball((0, 3, 165), (10.4, 10, 13)), VOID)
    for x in (-1, 1):
        h.add(path([(x * 2.4, 13.2, 166.4), (x * 7.6, 11.0, 169.4)], [1.7, 0.9]), glow)
    c = o.on("spine_05")
    c.add(trunk(sex, 2.4, 119, 152, grain=0.8), cloak)
    hem = lambda p: 112 + 13 * np.abs(((np.arctan2(p[:, 1], p[:, 0]) * 5.5 / np.pi) % 1) - 0.5) * 2 - p[:, 2]
    c.add(lambda p: np.maximum(trunk(sex, 5.2, 104, 156, flare=11.0, grain=0.8)(p), hem(p) * 0.7), cloak)
    tail = lambda p: np.maximum(np.abs(p[:, 1] + 20 + 0.20 * (150 - p[:, 2]) + 2.2 * np.sin(p[:, 0] * 0.35)) - 1.2, np.maximum(np.abs(p[:, 0]) - 18 - 0.12 * (150 - p[:, 2]), np.maximum(p[:, 2] - 150, 36 + 34 * np.abs((p[:, 0] / 11 + 0.3) % 1 - 0.5) * 2 - p[:, 2]))) * 0.6
    c.add(tail, cloak)
    for x in (-1, 1):
        c.add(path([(x * 14, 2, 150), (x * 24, -2, 155), (x * 31, -8, 166)], [5.5, 3.6, 0.5]), BLACK)
    c.add(crystal((0, 17, 143), (0, 1, 0), 6, 4.2, 4), violet)
    u = o.on("upperarm_l")
    u.add(rough(o.limb("upperarm", "lowerarm", 2.2, 0, 1.0, (1.5, 1)), 5, 0.8, 4), cloak)
    w = o.on("lowerarm_l")
    w.add(rough(o.limb("lowerarm", "hand", 2.0, 0.0, 0.95, (0, 6)), 5, 1.0, 5), cloak)
    ragged_skirt(o, cloak, 34, 12, 11, 24, 2.6)
    o.on("pelvis").add(trunk(sex, 3.8, 101, 105), violet)
    return o


# Name: body, sculpture, and the colours of its bare limbs and trunk.
MONSTERS = {
    "Slinger": ("Female", goblin, ("55692A", "6F8A34")),
    "Shard": ("Female", shardcaster, ("1C3558", "9CC4E4")),
    "Brute": ("Male", brute, ("5A2418", "6A2A1C")),
    "Imp": ("Female", imp, ("8A2614", "A02E18")),
    "Golem": ("Male", golem, ("4A443C", "4A443C")),
    "Warden": ("Male", warden, ("1C2A40", "3E5674")),
    "Tyrant": ("Male", tyrant, ("241A1A", "3A2422")),
    "Queen": ("Female", queen, ("2A4064", "B4CCE0")),
    "Shade": ("Male", shade, ("0C0B12", "16141E"))}
