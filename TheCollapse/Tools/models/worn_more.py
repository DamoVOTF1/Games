"""The things in stuff_worn.py, put on. The same rules as in worn.py."""
from worn import *
import worn
import stuff_god as sg
import stuff_worn as sw
from stuff_worn import BARE, INK, any_of, dot, shifted, sq, splat, stroke


# ---- What they have in common --------------------------------------------------------------------

def odd(name):
    """This one is not the same on both sides. (worn.py is not finished when it reads this file, so it is said later.)"""
    if name not in worn.ONE_SIDED:
        worn.ONE_SIDED += (name,)


class Crisp(Sculpt):
    """Printed and sewn things need clean lines, so these are all carved, and each piece can have a budget of its own."""
    room = None

    def mesh(self, low, high, step, triangles, crease=38.0, ao=True, weather=0.35):
        return self.carve(low, high, step, self.room or triangles, crease, weather)

    def carve(self, low, high, step, triangles, crease=38.0, weather=0.35):
        return Sculpt.carve(self, low, high, step, self.room or triangles, crease, weather)


ROOM = {"spine_05": 1900, "spine_03": 650, "pelvis": 1500, "hand_l": 800, "hand_r": 800, "lowerarm_l": 850, "foot_l": 1150, "foot_r": 1150}


MORE_ROOM = {"OvenGlovesOfTheAlmighty": dict(hand_l=1100), "SleevesNoShirt": dict(upperarm_l=1500, lowerarm_l=1500)}


def crisp(name, make):
    def made(o):
        make(o)
        for bone, s in list(o.pieces.items()):
            c = Crisp()
            c.parts, c.room = s.parts, MORE_ROOM.get(name, ROOM).get(bone, 700)
            o.pieces[bone] = c
    return made


def right(o, make, *more):
    """What make puts on the left, put on the right."""
    other = Outfit(o.sex)
    other.curves = o.curves
    make(other, *more)
    for bone, s in other.pieces.items():
        for f, m, blend in s.parts:
            o.on(bone[:-2] + "_r" if bone.endswith("_l") else bone).add(lambda p, f=f: f(p * V(-1, 1, 1)), m, blend)


def front(o, z, grow):
    """How far forward the chest comes at a height."""
    return np.interp(z, [q[0] for q in TRUNK[o.sex]], [q[3] for q in TRUNK[o.sex]]) + grow


def sleeves(o, cloth, grow, down, cuff=None, trim=0.10):
    """Sleeves by themselves. down is as for top in worn.py."""
    u = o.on("upperarm_l")
    end = min(down, 1.0)
    u.add(ball(o.j["upperarm"], o.r["upperarm"][0] + grow * 0.8 + 0.6), cloth)
    u.add(rough(o.limb("upperarm", "lowerarm", grow * 0.9, 0.0, end, (0.6, 1.4 if end < 1 else 0.4)), 5, 0.4, 2), cloth, 2.0)
    if down <= 1 and cuff:
        u.add(o.limb("upperarm", "lowerarm", grow * 0.9 + 1.9, end - trim, end + 0.01), cuff)
    if down > 1:
        w = o.on("lowerarm_l")
        w.add(ball(o.j["lowerarm"], o.r["lowerarm"][0] + grow * 0.8 + 0.4), cloth)
        w.add(rough(o.limb("lowerarm", "hand", grow * 0.8, 0.0, down - 1, (0.4, 0.6)), 5, 0.4, 3), cloth, 1.5)
        if cuff:
            w.add(o.limb("lowerarm", "hand", grow * 0.8 + 1.4, down - 1 - trim, down - 0.99), cuff)


def around(o, a, b, out=(1, 0.1, 0.9)):
    """Turns points near a limb into how far round it they are and how far along it, from the side that out looks at."""
    A, B = o.j[a], o.j[b]
    long = np.linalg.norm(B - A)
    way = (B - A) / long
    u = V(*out) - way * (V(*out) @ way)
    u /= np.linalg.norm(u)
    v = np.cross(u, way)

    def f(p):
        q = p - A
        along = q @ way
        r = np.interp(np.clip(along / long, 0, 1), [0, 0.45, 1], o.r[a]) + 3
        return np.stack([np.arctan2(q @ v, q @ u) * r, along], -1)
    return f


def on_limb(o, a, b, grow, flat, finish, start=0.0, end=1.0, out=(1, 0.1, 0.9), flare=(0, 0)):
    """Something printed on a sleeve. flat is given how far round and how far along."""
    where, tube = around(o, a, b, out), o.limb(a, b, grow, start, end, flare)
    o.on(a + "_l").add(both(tube, lambda p: flat(where(p)) * 0.8), finish)


def stuck_on(o, a, b, t, out, lift):
    """A place on a limb: where it is, and a turn with X round the limb, Y along it and Z outwards."""
    A, B = o.j[a], o.j[b]
    way = (B - A) / np.linalg.norm(B - A)
    out = V(*out) - way * (V(*out) @ way)
    out /= np.linalg.norm(out)
    return A + (B - A) * t + out * (np.interp(t, [0, 0.45, 1], o.r[a]) + lift), np.stack([np.cross(way, out), way, out], -1)


def grasp(o):
    """The middle of the fingers, and a turn with X across the hand, Y along the fingers and Z out of its back."""
    k = np.mean(knuckles(o), axis=0)
    tips = np.mean([V(*b) for _, b in FINGERS[o.sex][:4]], axis=0)
    n = out_of_hand(o)
    way = tips - o.j["hand"]
    way -= n * (way @ n)
    way /= np.linalg.norm(way)
    return k, tips, np.stack([np.cross(way, n), way, n], -1)


def on_foot(o, one, thick, size=1.17, low=None, turned=8.0, bone="foot_l", back=7.6):
    """One of the shoes in stuff_worn.py, on the foot. Anything above low is left to the calf."""
    a, b = o.j["foot"], o.j["ball"]
    at = V((a[0] + b[0]) / 2 + 0.3, a[1] + back, (12.6 + thick) * size)
    t = Sculpt()
    one(t)
    for f, m, blend in t.parts:
        g = moved(f, at, turn((0, 0, 1), -turned), size)
        o.on(bone).add(both(g, lambda p: p[:, 2] - low) if low is not None else g, m, blend)


def wrist(o, near, far, grow, finish, bone="hand_l"):
    """A band round the wrist, so many units up from the hand."""
    long = np.linalg.norm(o.j["hand"] - o.j["lowerarm"])
    o.on(bone).add(o.limb("lowerarm", "hand", grow, 1 - far / long, 1 - near / long), finish)


def skin_calf(o, finish, grow, end=1.0):
    """The body's calf sticks out more behind than a straight sleeve does."""
    a, b, c = o.j["calf"], o.j["foot"], o.on("calf_l")
    c.add(ball(a, o.r["calf"][0] + grow), finish)
    c.add(o.limb("calf", "foot", grow, 0.0, end), finish, 2.0)
    r = o.r["calf"][1]
    c.add(ball(a + (b - a) * 0.27 + V(0, -2.6, 0), (r + grow - 0.4, r + grow - 0.2, 14)), finish, 4.0)


def tied(o, points, r, finish, bone="pelvis"):
    o.on(bone).add(path(points, [r] * len(points)), finish)


# ---- Chests --------------------------------------------------------------------------------------

def dressing_gown(o):
    o.curves = False
    top(o, sw.PLUSH, 4.2, 1.88, sw.SATIN)
    tail = skirt(o, sw.PLUSH, 5.0, 50, 9.0, slit=2.2)
    p = o.on("pelvis")
    p.add(both(lambda q: tail(q) - 0.9, lambda q: q[:, 2] - 54), sw.SATIN)
    for bone, flat in (("spine_05", outline([(-9, 156), (9, 156), (0, 121)])),):
        o.on(bone).add(patch(o, 4.5, flat), WHITE)
        o.on(bone).add(patch(o, 5.3, outline([(-2.2, 151), (2.2, 151), (1.6, 147), (3.2, 131), (0, 125), (-3.2, 131), (-1.6, 147)])), BLUE)
    for x in (-1, 1):
        o.on("spine_05").add(patch(o, 6.2, stroke([(x * 10, 155), (x * 9.4, 144), (x * 1.0, 119)], 2.9)), sw.SATIN)
        o.on("spine_05").add(box((x * 4.4, front(o, 149, 5.4), 149.6), (3.2, 1.6, 2.0), turn((0, 1, 0), x * 30), soft=0.5), WHITE)
        p.add(patch(o, 8.8, square(x * 11.5, 86, 4.8, 5.2)), sw.PLUSH)
        p.add(patch(o, 9.4, square(x * 11.5, 90.6, 5.0, 1.3)), sw.SATIN)
    o.on("spine_03").add(patch(o, 5.0, square(0.6, 111, 0.9, 12)), sw.SATIN)
    p.add(trunk(o.sex, 6.8, 100.6, 105.4), sw.SATIN)
    y = front(o, 103, 7.4)
    p.add(ball((0, y, 103), (3.4, 2.4, 3.0)), sw.SATIN)
    for x, z in ((-4, 80), (4.6, 84)):
        tied(o, [(0, y + 0.6, 103), (x * 0.7, y + 2.4, 94), (x, y + 3.6, z)], 1.5, sw.SATIN)


def team_shirt(o):
    top(o, sw.TEAM, 2.4)
    sleeves(o, sw.RIVAL, 2.4, 0.62, sw.TEAM)
    skirt(o, sw.TEAM, 2.6, 87, 2.2)
    o.on("pelvis").add(trunk(o.sex, 5.0, 87, 90.4), sw.RIVAL)
    c = o.on("spine_05")
    c.add(patch(o, 3.2, any_of(stroke([(-9, 154), (0, 143)], 1.5), stroke([(9, 154), (0, 143)], 1.5))), sw.RIVAL)
    c.add(patch(o, 3.2, shifted(sw.SEVEN, 0, 130.5, 1.35)), sw.RIVAL)
    seven = shifted(sw.SEVEN, 0, 135, 1.9)
    c.add(patch(o, 3.2, lambda q: seven(q * V(-1, 1)), True), sw.RIVAL)
    c.add(patch(o, 3.2, outline([(7.6, 146), (13, 146), (13, 141.4), (10.3, 138.4), (7.6, 141.4)])), WHITE)
    c.add(rough(patch(o, 4.2, splat(-10, 140, 4.8, 1)), 3, 0.4), sw.TOMATO)
    c.add(patch(o, 4.0, any_of(stroke([(-11, 138), (-11, 129)], 1.2), stroke([(-8, 138), (-8, 132)], 1.0))), sw.TOMATO)
    c.add(patch(o, 4.9, any_of(dot(-11.6, 141.6, 0.9), dot(-8.6, 138.6, 0.9), dot(-8.4, 142, 0.9))), YELLOW)


def life_jacket(o):
    o.curves = False
    shirt(o)
    c, m = o.on("spine_05"), o.on("spine_03")
    arms_ = lambda q: 8.0 - np.hypot((np.abs(q[:, 0]) - 23) / 8.0, (q[:, 1] - 146) / 16.0) * 8.0
    neck = lambda q: 8.0 - np.hypot(q[:, 0] / 8.0, (q[:, 1] - 155) / 14.0) * 8.0
    for back in (False, True):
        c.add(patch(o, 5.0, any_of_none(arms_, neck, lambda q: 120 - q[:, 1]), back), sw.LIFE)
        side = -1 if back else 1
        for x in (-1, 1):
            for z, high in ((142, 5.4), (128.6, 6.0)):
                y = front(o, z, 4.4) if not back else -front_of_back(o, z) - 4.0
                c.add(box((x * 8.0, y, z), (6.6 if z > 135 else 7.4, 4.4, high), soft=2.8), sw.LIFE)
            y = front(o, 111, 4.0) if not back else -front_of_back(o, 111) - 4.0
            m.add(box((x * 8.0, y, 112), (7.6, 4.2, 6.6), soft=2.8), sw.LIFE)
    m.add(trunk(o.sex, 5.0, 104, 121), sw.LIFE)
    c.add(ring((0, -1.0, 152), 11.4, 4.2, squash=(1.05, 0.95)), sw.LIFE)
    for bone, z in (("spine_05", 121.6), ("spine_03", 105.4)):
        o.on(bone).add(trunk(o.sex, 7.4, z - 1.6, z + 1.6), INK)
        o.on(bone).add(box((0, front(o, z, 8.4), z), (3.8, 1.6, 2.8), soft=0.5), YELLOW)
    y = front(o, 142, 9.4)
    for x in (-1, 1):
        c.add(box((x * 8, y, 142), (4.8, 0.7, 1.7)), Finish("F4F6F8", 0.25, glow=0.2, amount=0.1))
    c.add(rod((11, y - 3, 148), (11, y - 3, 153), 2.2), stuff.lit("FF3A2A", 0.9))
    c.add(disc((-6, y + 0.6, 133), 2.4, 1.5, axis=1, soft=0.4), YELLOW)


def front_of_back(o, z):
    return -np.interp(z, [q[0] for q in TRUNK[o.sex]], [q[2] for q in TRUNK[o.sex]])


def any_of_none(*flats):
    """Inside all of them."""
    return lambda q: np.max([f(q) for f in flats], axis=0)


def waistcoat(o):
    top(o, WHITE, 1.4, 1.92, WHITE)
    c, m = o.on("spine_05"), o.on("spine_03")
    arms_ = lambda q: 8.0 - np.hypot((np.abs(q[:, 0]) - 23.5) / 8.0, (q[:, 1] - 146) / 15.0) * 8.0
    vee = outline([(-9.5, 158), (9.5, 158), (0, 121)])
    c.add(patch(o, 2.8, any_of_none(arms_, lambda q: -vee(q), lambda q: 119 - q[:, 1])), sw.BAIZE)
    c.add(patch(o, 2.8, any_of_none(arms_, lambda q: 119 - q[:, 1]), True), sw.BAIZE)
    m.add(trunk(o.sex, 2.6, 101, 123), sw.BAIZE)
    skirt(o, sw.BAIZE, 3.0, 93, 1.0)
    smart = Finish("4E4232", 0.9, second="322A20")
    o.on("pelvis").add(trunk(o.sex, 1.4, 82, 98), smart)
    o.on("pelvis").add(ball((0, 1.5, 85), (12, 10, 9)), smart, 3.0)
    for x in (-1, 1):
        c.add(patch(o, 3.4, stroke([(x * 9.7, 156), (x * 0.6, 121)], 1.0)), GOLD)
        m.add(patch(o, 3.2, stroke([(x * 6, 108.4), (x * 13, 109.6)], 1.0)), GOLD)
        c.add(moved(stuff.blade([(0, 0), (7.4, 4.0), (7.4, -4.0)], 1.9), (0, front(o, 147, 3.0), 147.4), turn((0, 1, 0), 0 if x > 0 else 180)), INK)
    c.add(ball((0, front(o, 147, 3.4), 147.4), (2.0, 1.8, 2.2)), INK)
    for z in (118, 111, 104.6):
        m.add(ball((1.6, front(o, z, 3.4), z), 1.4), GOLD)
    m.add(ball((9.5, front(o, 110, 1.8), 111.4), 3.6), Finish("D01C18", 0.1, second="A01010"))
    m.add(box((-9.5, front(o, 110, 1.8), 111), (2.4, 2.2, 2.4), soft=0.3), Finish("2A78E0", 0.9, second="1A56A8"))


def lab_coat(o):
    o.curves = False
    top(o, sw.LAB, 3.6, 1.9)
    skirt(o, sw.LAB, 4.2, 58, 8.0, slit=1.6)
    dim = Finish("B8C0CA", 0.85, second="98A2AE")
    c = o.on("spine_05")
    c.add(patch(o, 3.9, outline([(-8.6, 158), (8.6, 158), (0, 126)])), Finish("34506E", 0.9, second="1E3248"))
    for x in (-1, 1):
        c.add(patch(o, 4.9, outline([(x * 8, 155), (x * 13, 142), (x * 9, 139.6), (x * 0.4, 124), (x * 0.4, 129)])), dim)
        o.on("pelvis").add(patch(o, 7.0, square(x * 12.5, 86, 5.0, 6.0)), dim)
    for bone, z, half in (("spine_05", 122, 4), ("spine_03", 111, 11)):
        o.on(bone).add(patch(o, 4.0, square(0, z, 0.7, half)), INK)
    for bone, z in (("spine_05", 121.6), ("spine_03", 113), ("spine_03", 105)):
        o.on(bone).add(ball((2.8, front(o, z, 4.4), z), 1.4), INK)
    c.add(patch(o, 4.8, square(10.6, 131, 4.0, 4.4)), dim)
    y = front(o, 134, 4.8)
    for x, m in ((8.4, RED), (10.4, BLUE)):
        c.add(rod((x, y, 132), (x, y, 138.4), 0.95), m)
    c.add(rod((12.8, y - 0.8, 132), (12.8, y - 0.8, 141), 1.3), sw.GOO)
    o.on("spine_03").add(rough(patch(o, 4.8, any_of(splat(-7.5, 112, 5.4, 2), stroke([(-9.6, 110), (-9.6, 102)], 1.5))), 3, 0.3), sw.GOO)
    o.on("pelvis").add(patch(o, 5.6, any_of(stroke([(-9.6, 106), (-9.6, 95)], 1.6), stroke([(-6, 106), (-6, 100)], 1.4))), sw.GOO)
    c.add(patch(o, 4.1, splat(-10.4, 131, 3.0, 4, 6)), Finish("6A4A2A", 1.0, second="2E1E10", grain=2))
    c.add(patch(o, 4.4, splat(-10.4, 131, 1.8, 4, 6)), INK)


def bin_bag(o):
    o.curves = False
    top(o, sw.BIN, 3.4, grain=0.6)
    c, m, p = o.on("spine_05"), o.on("spine_03"), o.on("pelvis")
    # Not low at the back of the arms: those are holes.
    c.add(chiselled(trunk(o.sex, 4.4, 119, 151), 7, 2.0, 3), sw.BIN)
    m.add(chiselled(trunk(o.sex, 4.4, 101, 123), 7, 2.0, 4), sw.BIN)
    p.add(chiselled(trunk(o.sex, 5.0, 72, 106, flare=5.0), 7, 2.2, 5), sw.BIN)
    p.add(trunk(o.sex, 10.6, 74, 77.4), sw.TIES)
    y = front(o, 80, 11.0)
    for x in (-1, 1):
        tied(o, curve([(3, y, 76), (3 + x * 5, y + 1.6, 81), (3 + x * 9, y + 1, 77.6), (3 + x * 5, y + 1, 74), (3, y, 76)], 13), 1.4, sw.TIES)
        tied(o, [(3, y + 0.6, 76), (3 + x * 3.4, y + 1.4, 66)], 1.4, sw.TIES)
    u = o.on("upperarm_l")
    u.add(ball(o.j["upperarm"], o.r["upperarm"][0] + 1.0), SKINS[o.sex])
    u.add(o.limb("upperarm", "lowerarm", 0.8, 0.0, 1.0), SKINS[o.sex], 2.0)
    u.add(chiselled(o.limb("upperarm", "lowerarm", 3.2, 0.0, 0.16, (0, 1.6)), 4, 1.2, 6), sw.BIN)


def towel_cape(o):
    shirt(o)
    c = o.on("spine_05")
    y0 = -12.5 if o.sex == "Male" else -10.5

    def cloth(p, thick=1.2):
        t = np.clip((150 - p[:, 2]) / 92, 0, 1)
        wide = 12.5 + 15 * t ** 0.7
        level = p[:, 1] - y0 + 3.6 + 12 * t - 0.012 * p[:, 0] ** 2 * (1 - 0.4 * t) - (0.5 + 2.2 * t) * np.sin(p[:, 0] * 0.42)
        return smax(np.abs(level) - thick, np.maximum(np.abs(p[:, 0]) - wide, np.maximum(p[:, 2] - 151, 58 - p[:, 2])), 1.0) * 0.72
    c.add(cloth, sw.TOWEL)
    for z, half in ((82, 5.0), (70.5, 2.4), (110, 2.4)):
        c.add(both(lambda p: cloth(p, 1.8), lambda p, z=z, half=half: np.abs(p[:, 2] - z) - half), sw.BAND)
    # Round the neck, and tied in front.
    y = 0.8 if o.sex == "Male" else -1.0
    c.add(rough(ring((0, y - 1.0, 151), 12.4 if o.sex == "Male" else 11.0, 3.8, squash=(1.08, 1)), 4, 0.8, 2), sw.TOWEL)
    f = front(o, 146, 2.6)
    c.add(rough(ball((0, f, 146.4), (4.2, 3.2, 3.8)), 3, 0.5, 4), sw.TOWEL)
    for x in (-1, 1):
        c.add(rough(path([(0, f + 0.4, 146), (x * 5, f + 2.4, 140), (x * 6.4, f + 2.6, 131)], [2.4, 3.0, 3.6]), 3, 0.5, 5), sw.TOWEL)
        c.add(rod((x * 6.1, f + 2.6, 134), (x * 6.3, f + 2.6, 132), 3.8), sw.BAND)


def stained_shirt(o):
    top(o, sw.SHIRTING, 2.4, 1.9, WHITE)
    skirt(o, sw.SHIRTING, 2.8, 86, 3.0)
    c, m, p = o.on("spine_05"), o.on("spine_03"), o.on("pelvis")
    for x in (-1, 1):
        c.add(box((x * 5.0, front(o, 148.5, 3.0), 148.8), (4.4, 1.4, 2.6), turn((0, 1, 0), x * 28), soft=0.5), WHITE)
    for bone, z, half, grow in (("spine_05", 134, 15, 3.0), ("spine_03", 111, 12, 2.8), ("pelvis", 95, 9, 5.4)):
        if bone != "pelvis":
            o.on(bone).add(patch(o, grow, square(0, z, 1.7, half)), WHITE)
    c.add(patch(o, 3.2, square(-9.5, 134, 4.0, 4.6)), WHITE)
    stain = any_of(splat(5.0, 122, 8.6, 3, 4), dot(12, 136, 1.9), dot(9, 139, 1.2), dot(-6, 112, 1.8))
    for s in (c, m):
        s.add(patch(o, 3.4, stain), sw.STAIN_EDGE)
        s.add(patch(o, 3.8, lambda q: stain(q) + 1.4), sw.STAIN)
    m.add(patch(o, 3.8, stroke([(3, 116), (3, 105)], 1.5)), sw.STAIN)
    for bone, z in (("spine_05", 141), ("spine_05", 132), ("spine_03", 106)):
        o.on(bone).add(ball((0, front(o, z, 3.4), z), 1.2), INK)


def sandwich_board(o):
    o.curves = False
    shirt(o)
    c = o.on("spine_05")
    wood = Finish("A8743C", 0.8, second="744A20", grain=5)
    for y, a in ((22.5, 5), (-19.5, -5)):
        rot = turn((1, 0, 0), a)
        c.add(moved(box((0, 0, 0), (15.6, 0.9, 25)), (0, y, 119), rot), sw.CLEAN)
        for x in (-1, 1):
            c.add(moved(box((x * 16.2, 0, 0), (1.7, 1.7, 27.4), soft=0.3), (0, y, 119), rot), wood)
            c.add(moved(box((0, 0, x * 25), (16.2, 1.5, 1.7), soft=0.3), (0, y, 119), rot), wood)
    for x in (-1, 1):
        c.add(path(curve([(x * 9, 20, 144), (x * 9.4, 15, 151), (x * 9.8, 1, 154.6), (x * 9.4, -13, 151), (x * 9, -17.4, 144)], 11), [1.8] * 11), LEATHER)
        c.add(ball((x * 9, 21.4, 144), 1.6), GOLD)


def bib(o):
    o.curves = False
    shirt(o)
    c = o.on("spine_05")
    whole = lambda q: np.maximum(melt(lambda q: np.hypot(q[:, 0], q[:, 1] - 127) - 14.5, lambda q: np.maximum(np.abs(q[:, 0]) - 10, np.abs(q[:, 1] - 141) - 9), 5)(q), 6.4 - np.hypot(q[:, 0], q[:, 1] - 152))
    c.add(patch(o, 4.0, whole), sw.BIB)
    c.add(patch(o, 4.6, lambda q: np.abs(whole(q) + 0.7) - 1.3), sw.PIPING)
    c.add(ring((0, 0.4 if o.sex == "Male" else -1.2, 151.4), 10.8 if o.sex == "Male" else 9.6, 1.5, squash=(1.06, 1)), sw.PIPING)
    pocket = lambda q: np.maximum(whole(q) + 0.4, q[:, 1] - 122 + 0.03 * q[:, 0] ** 2)
    c.add(patch(o, 7.0, pocket), sw.PIPING)
    y = front(o, 122, 5.4)
    for x, z in ((-6.4, 121.4), (-3.4, 123), (-0.4, 122.4), (5.6, 122)):
        c.add(ball((x, y, z), 1.9), sw.PEA)
    c.add(box((2.8, y, 125), (1.3, 1.2, 4.6), turn((0, 1, 0), 20), soft=0.2), Finish("F0C048", 0.7, second="C08A20"))
    c.add(patch(o, 4.8, any_of(splat(-5, 135, 4.0, 2), dot(2, 139, 1.2), dot(-10, 129, 1.3), stroke([(-4.6, 133), (-5, 127)], 1.1))), sw.SAUCE)
    c.add(patch(o, 4.9, any_of(splat(6, 131, 3.0, 1, 4), dot(9, 137, 1.0))), Finish("6E4A1E", 0.5, second="462C0E"))


# ---- Hands ------------------------------------------------------------------------------------------

def boxing(o):
    s = glove(o, sw.PUNCH, 2.4, 0.9, None, 1.4)
    k, tips, rot = grasp(o)
    mid = k + (tips - k) * 0.5
    s.add(moved(ball((0, 0, 0), (8.8, 10.0, 8.0)), mid, rot), sw.PUNCH, 3.0)
    wrist(o, 0, 12, 4.4, sw.CANVAS)
    wrist(o, 0, 2.2, 5.4, GOLD)
    face = ball((0, 0, 0), (5.0, 5.0, 1.6))
    s.add(moved(face, mid + rot[:, 2] * 7.4, rot), Finish("FFD22A", 0.4, second="E0A010"))
    smile = shifted(sw.SMILE, 0, 0.2, 1.1)
    s.add(moved(lambda p: np.maximum(face(p) - 0.5, np.maximum(smile(p[:, :2] * V(1, -1)), -p[:, 2])), mid + rot[:, 2] * 7.4, rot), INK)


def magician(o):
    s = glove(o, sw.CANVAS, 0.8, 0.8, None)
    k, tips, rot = grasp(o)
    w = o.j["hand"]
    for a in (0, 1, 3):
        q = knuckles(o)[a]
        s.add(rod(w + (q - w) * 0.45 + rot[:, 2] * 3.2, q + rot[:, 2] * 3.0, 0.7), INK)
    way = o.j["lowerarm"] - w
    way /= np.linalg.norm(way)
    r = o.r["lowerarm"][2]
    wrist(o, 4, 11, 3.4, INK)
    s.add(ball(w + way * 7 + rot[:, 2] * (r + 3), 1.4), GOLD)
    # Up its sleeve, as far as he knows.
    thumb = np.sign((V(*FINGERS[o.sex][4][1]) - k) @ rot[:, 0])
    at, turned = k - rot[:, 2] * 4.4 - rot[:, 0] * thumb * 4.6 + rot[:, 1] * 1.0, rot @ turn((0, 0, 1), thumb * 28)
    s.add(moved(box((0, 0, 0.5), (6.0, 9.4, 0.5), soft=0.3), at, turned), Finish("2A56B8", 0.5, second="1A3A80"))
    s.add(moved(box((0, 0, -0.4), (5.5, 8.9, 0.6)), at, turned), Finish("FBFAF4", 0.4, amount=0))
    s.add(moved(lambda p: np.maximum(shifted(sw.HEART, 0, 0, 0.7)(p[:, :2]), np.abs(p[:, 2] + 0.9) - 0.6), at, turned), stuff.lit("E02020", 0.15))


def goalie(o):
    s = glove(o, sw.CANVAS, 2.4, 1.05, None, 1.4)
    n = out_of_hand(o)
    for a, b in FINGERS[o.sex][:4]:
        a, b = V(*a), V(*b)
        s.add(rod(a, b + (b - a) * 0.1, 4.9, 4.5), sw.KEEPER)
        s.add(rod(a + n * 3.2, b - (b - a) * 0.1 + n * 3.0, 2.2, 2.0), INK)
    a, b = (V(*q) for q in FINGERS[o.sex][4])
    s.add(rod(a, b + (b - a) * 0.1, 4.9, 4.5), sw.KEEPER)
    k, tips, rot = grasp(o)
    s.add(moved(box((0, 0, 0), (4.6, 4.0, 1.4), soft=0.8), (o.j["hand"] + k * 2) / 3 + n * 4.6, rot), sw.KEEPER)
    wrist(o, 0.5, 9.5, 4.4, INK)
    wrist(o, 3.4, 6.4, 5.0, sw.KEEPER)


def almighty(o):
    """Oven gloves with the oven still in them."""
    s = glove(o, sg.QUILT, 3.3, 1.1, None, 1.4)
    a, b = (V(*q) for q in FINGERS[o.sex][1])
    s.add(rod(a, b, 6.0, 5.8), sg.QUILT, 2.0)
    k, tips, rot = grasp(o)
    w = o.j["hand"]
    s.add(moved(ball((0, 0, 0), (7.6, 9.4, 6.0)), (w + k * 1.6) / 2.6, rot), sg.QUILT, 3.0)
    # Stitched across the back, with the sun over the knuckles.
    whole = Sculpt()
    whole.parts = list(s.parts)
    at = (w + k * 1.8) / 2.8
    flat = lambda p: ((p - at) @ rot)[:, :2]

    def seams(p):
        q = flat(p)
        a, b = (q[:, 0] + q[:, 1]) / 1.414 / 5.6, (q[:, 0] - q[:, 1]) / 1.414 / 5.6
        return np.minimum(np.abs(a - np.round(a)), np.abs(b - np.round(b))) * 5.6 - 0.45
    s.add(both(lambda p: whole.field(p) - 0.25, seams), sg.SEAM)
    back = lambda p: -((p - at) @ rot)[:, 2]
    s.add(both(lambda p: whole.field(p) - 0.8, lambda p: np.maximum(sg.sunburst(0, 0, 6.4)(flat(p)), back(p))), sg.RAY)
    s.add(both(lambda p: whole.field(p) - 1.3, lambda p: np.maximum(dot(0, 0, 2.0)(flat(p)), back(p))), sg.HALO)
    wrist(o, 5.6, 9.0, 5.0, sg.TRIM)
    way = o.j["lowerarm"] - w
    way /= np.linalg.norm(way)
    one = np.cross(way, (0, 1, 0))
    one /= np.linalg.norm(one)
    two = np.cross(way, one)
    r = o.r["lowerarm"][2] + 5.0
    for j in range(7):
        c, d = np.cos(2 * np.pi * j / 7), np.sin(2 * np.pi * j / 7)
        out = one * c + two * d
        foot, long = w + way * 8 + out * (r - 0.6), 9.0 if j % 2 == 0 else 6.5
        s.add(path([foot, foot + out * 2.0 + way * 1.5, foot + out * 2.6 + way * long * 0.6, foot + out * 1.4 + way * long], [1.5, 2.1, 1.5, 0.3]), sg.FLAMES)


def nitrile(o):
    pale = Finish("8CC8EE", 0.3, second="6CA8D0")
    s = glove(o, sw.NITRILE, 0.7, 0.85, None, 1.5)
    wrist(o, 0, 12.5, 1.5, sw.NITRILE)
    wrist(o, 11.4, 13.4, 2.4, pale)


def foam(o):
    odd("FoamFingerOfBlindSupport")
    s = o.on("hand_l")
    k, tips, rot = grasp(o)
    at = o.j["hand"] + (k - o.j["hand"]) * 0.9
    # The thumb of the model is on its left, and so is this one's.
    side = 1 if (V(*FINGERS[o.sex][4][1]) - k) @ rot[:, 0] < 0 else -1
    turned = np.stack([rot[:, 0] * side, np.cross(rot[:, 1], rot[:, 0] * side), rot[:, 1]], -1)
    flip = 1 if turned[:, 1] @ rot[:, 2] > 0 else -1
    # Turned a little to the front, for the cameras.
    turned = max((turned @ turn((0, 0, 1), a) for a in (-48, 48)), key=lambda t: abs(t[1, 1]))
    shape = sw.foam_shape(1.25)
    s.add(moved(shape, at, turned), sw.RIVAL)
    s.add(moved(both(lambda p: shape(p) - 0.6, lambda p: np.abs(p[:, 2] + 18) - 2.1), at, turned), sw.TEAM)
    for back in (-1, 1):  # the same on both sides, so that everybody can see
        one = shifted(sw.ONE, 0.4, -2.6, 1.5)
        s.add(moved(both(lambda p: shape(p) - 0.9, lambda p, back=back: np.maximum(one(p[:, [0, 2]] * V(back * 1.0, 1)), -p[:, 1] * back)), at, turned), sw.TEAM)


def bags(o):
    s = o.on("hand_l")
    k, tips, rot = grasp(o)
    w = o.j["hand"]
    way = o.j["lowerarm"] - w
    way /= np.linalg.norm(way)
    r = o.r["lowerarm"][2]
    s.add(chiselled(melt(rod(w, k, 6.0, 7.2), rod(k, tips, 7.4, 6.4), 3), 5, 1.4, 4), sw.CLEAR)
    a, b = (V(*q) for q in FINGERS[o.sex][4])
    s.add(chiselled(rod(a, b, 4.4, 3.8), 4, 0.8, 5), sw.CLEAR, 2.0)
    s.add(chiselled(rod(w, w + way * 9, r + 2.0, r + 4.0), 5, 1.0, 7), sw.CLEAR, 1.0)
    zipper = Finish("2A6AE0", 0.4, second="1A48A8")
    wrist(o, 0, 16, 4.0, sw.CLEAR)
    for t in (10.0, 13.0):
        wrist(o, t, t + 1.6, 5.0, zipper)
    for t, u in ((0.2, 2.4), (0.55, -2.0), (0.8, 1.4)):  # crumbs
        s.add(ball(k + (tips - k) * t + rot[:, 2] * 6.6 + rot[:, 0] * u, 1.2), stuff.BREAD)


def mittens(o):
    s = glove(o, sw.KNIT, 2.6, 1.0, None, 1.2)
    k, tips, rot = grasp(o)
    s.add(moved(ball((0, 0, 0), (7.2, 8.4, 5.6)), k + (tips - k) * 0.55, rot), sw.KNIT, 3.0)
    way = o.j["lowerarm"] - o.j["hand"]
    way /= np.linalg.norm(way)
    r = o.r["lowerarm"][2]
    wrist(o, 0.4, 10.5, 4.2, sw.KNIT_TRIM)
    at = k + (tips - k) * 0.2 + rot[:, 2] * 5.2
    s.add(moved(lambda p: np.maximum(shifted(sw.FLAKE, 0, 0, 0.95)(p[:, :2]), np.abs(p[:, 2]) - 1.4), at, rot), sw.KNIT_TRIM)
    string = Finish("4E9AD8", 0.9, second="2E6AA0")
    a = o.j["hand"] + way * 7 + rot[:, 2] * (r + 3)
    s.add(path(curve([a, a + V(1, 0, -5), a + V(1, -1, -14), a + V(-1.4, -1, -19), a + V(-2.4, -2, -13)], 15), [1.0] * 15), string)


def puppet(o, kind=0):
    s = o.on("hand_l")
    wool, trim = (sw.SOCK_A, RED) if kind == 0 else (sw.SOCK_B, YELLOW)
    k, tips, rot = grasp(o)
    w = o.j["hand"]
    way = o.j["lowerarm"] - w
    way /= np.linalg.norm(way)
    r = o.r["lowerarm"][2]
    s.add(path([w + way * 12, w, k], [r + 2.6, r + 2.4, 6.0]), wool)
    a, b = (V(*q) for q in FINGERS[o.sex][4])
    s.add(rod(a, b, 3.8, 3.4), wool, 2.0)
    for t in (8, 12.4):
        wrist(o, t, t + 2.4, 3.6, trim)
    t = Sculpt()
    sw.puppet_head(t, kind)
    for f, m, blend in t.parts:
        s.add(moved(f, k + (tips - k) * 0.35, rot, 1.05), m, blend)


def puppets(o):
    odd("SockPuppetsOfPoorCompany")
    puppet(o, 0)
    right(o, puppet, 1)


def gardener(o):
    cream = Finish("EADFC0", 0.95, second="C0B088", grain=5)
    s = glove(o, sw.GARDEN, 1.2, 0.8, cream, 1.5)
    n = out_of_hand(o)
    k, tips, rot = grasp(o)
    at = (o.j["hand"] + k * 2) / 3 + n * (3.4 if o.sex == "Male" else 3.0)
    s.add(moved(ring((0, 0, 0), 2.9, 0.9), at, rot), Finish("2C5A28", 1.0))
    s.add(moved(ball((0, 0, 0), (2.8, 2.8, 1.0)), at, rot), BARE)
    s.add(rough(ball(knuckles(o)[3] + n * 2, (2.6, 2.6, 2.2)), 2, 0.6, 4), sw.SOIL)
    s.add(rough(ball(knuckles(o)[0] + n * 2.2, (2.2, 2.0, 2.0)), 2, 0.6, 5), sw.SOIL)


# ---- Arms ------------------------------------------------------------------------------------------

def cast(o):
    odd("PlasterCastEverybodySigned")
    plaster, wool = Finish("F4F1E8", 0.95, second="CFCABC", grain=5), Finish("FFFFFF", 1.0, second="D8D8DC", grain=2)
    w = o.on("lowerarm_l")
    grow = 4.6
    w.add(rough(o.limb("lowerarm", "hand", grow, 0.06, 1.0, (0.4, 0.4)), 5, 0.4, 2), plaster)
    for t in (0.07, 0.99):
        w.add(o.limb("lowerarm", "hand", grow + 0.8, t - 0.035, t + 0.035), wool)
    pens = [Finish(c, 0.5, amount=0.1) for c in ("E0201C", "1E60D8", "18984A", "8A2AC0", "F07814")]
    long = np.linalg.norm(o.j["hand"] - o.j["lowerarm"])
    # Written so that whoever is looking at him can read it.
    up = lambda flat, x, t, size: lambda q: shifted(flat, x, t * long, size)(q * V(1, 1)) if size > 0 else 0
    for flat, x, t, size, pen in ((sw.HEART, 0, 0.26, 0.72, 0), (any_of(lambda q: np.abs(np.hypot(q[:, 0], q[:, 1]) - 4.0) - 0.7, sw.SMILE), 1, 0.60, 0.9, 2),
                                  (stroke([(-4, -1), (-2.6, 1.6), (-1.2, -1.2), (0.4, 1.4), (2, -1), (5, 0.4)], 0.75), 0, 0.84, 1.0, 1), (sw.STAR, 10, 0.32, 0.8, 4),
                                  (stroke([(-1, -4), (1.4, -2), (-1.2, -0.4), (1.2, 1.6), (-0.6, 4)], 0.75), 10, 0.68, 1.0, 3), (sw.HEART, -11, 0.7, 0.7, 0),
                                  (stroke([(-4, -1), (-2, 1.8), (0, -1), (2, 1.8), (4, -1)], 0.75), -10, 0.34, 1.0, 1)):
        on_limb(o, "lowerarm", "hand", grow + 0.9, up(flat, x, t, size), pens[pen], 0.08, 0.98, flare=(0.4, 0.4))


def elbow_way(o):
    a, b, c = o.j["upperarm"], o.j["lowerarm"], o.j["hand"]
    out = (b - a) / np.linalg.norm(b - a) - (c - b) / np.linalg.norm(c - b)
    return out / np.linalg.norm(out)


def pads_on_elbows(o):
    w = o.on("lowerarm_l")
    out = elbow_way(o)
    A, B = o.j["lowerarm"], o.j["hand"]
    way = (B - A) / np.linalg.norm(B - A)
    r = o.r["lowerarm"][0]
    w.add(ball(A, r + 3.2), sw.PAD)
    w.add(o.limb("lowerarm", "hand", 3.4, 0.0, 0.42), sw.PAD, 2.0)
    for t in (0.2, 0.36):
        w.add(o.limb("lowerarm", "hand", 4.2, t - 0.035, t + 0.035), sw.CANVAS)
    up = way - out * (way @ out)
    up /= np.linalg.norm(up)
    rot = np.stack([np.cross(up, out), up, out], -1)
    cap = lambda p: smax(ball((0, 1.5, 0), (7.4, 9.4, r + 6.6))(p), 2.0 - p[:, 2], 1.0)
    w.add(moved(cap, A, rot), sw.SHELL)
    for z, size, grow, m in ((0.6, 0.95, 0.5, Finish("FF9A18", 0.3, second="F07008")), (-1.0, 0.62, 1.0, Finish("FFE040", 0.3, second="FFC020"))):
        w.add(moved(lambda p, z=z, size=size, grow=grow: np.maximum(cap(p) - grow, shifted(sw.FLAMES, 0, z, size)(p[:, :2])), A, rot), m)


def tenure(o):
    w = o.on("lowerarm_l")
    A = o.j["lowerarm"]
    w.add(ball(A, o.r["lowerarm"][0] + 2.8), sw.TWEED)
    w.add(rough(o.limb("lowerarm", "hand", 2.8, 0.0, 0.95), 4, 0.4, 3), sw.TWEED, 1.5)
    w.add(o.limb("lowerarm", "hand", 3.9, 0.84, 0.96), Finish("6E6040", 1.0, second="3E3624", grain=2))
    out = elbow_way(o)
    way = (o.j["hand"] - A) / np.linalg.norm(o.j["hand"] - A)
    up = way - out * (way @ out)
    up /= np.linalg.norm(up)
    rot = np.stack([np.cross(up, out), up, out], -1)
    whole = melt(ball(A, o.r["lowerarm"][0] + 2.8), o.limb("lowerarm", "hand", 2.8, 0.0, 0.95), 1.5)
    local = lambda flat: lambda p: np.maximum(flat(((p - A) @ rot)[:, :2]), -((p - A) @ rot)[:, 2])
    w.add(both(lambda p: whole(p) - 0.9, local(lambda q: (np.hypot(q[:, 0] / 5.4, (q[:, 1] - 2.4) / 7.6) - 1) * 6)), sw.SUEDE)
    w.add(both(lambda p: whole(p) - 1.4, local(any_of(*[dot(4.4 * np.cos(a), 2.4 + 6.4 * np.sin(a), 0.7) for a in np.arange(12) * np.pi / 6]))), Finish("F0D8A0", 0.8))


LIFT = 5.4


def rolls(o):
    w = o.on("lowerarm_l")
    long = np.linalg.norm(o.j["hand"] - o.j["lowerarm"])
    at, rot = stuck_on(o, "lowerarm", "hand", 0.52, (1, 0.1, 0.9), LIFT)
    half = long * 0.40
    w.add(moved(rough(box((0, 0, 0), (5.8, half, 5.4), soft=4.6), 5, 0.5, 3), at, rot), sw.PASTRY)
    for y in (-1, 1):
        w.add(moved(rough(rod((0, y * half * 0.6, 0), (0, y * (half - 2.8), 0), 4.4, 4.1), 2, 0.5, 2), at, rot), sw.MEAT)
    for y in (-0.72, -0.24, 0.0, 0.24, 0.72):
        w.add(moved(rod((-3.0, y * half - 1.2, 5.2), (3.0, y * half + 1.2, 5.2), 0.95), at, rot), Finish("8A4E16", 0.7, second="6A380C"))
    # Round the roll and the arm.
    r = np.interp(0.5, [0, 0.45, 1], o.r["lowerarm"])
    high, low = 5.9, -(2 * r + LIFT + 1.6)
    middle, tall = (high + low) / 2, (high - low) / 2
    for y in (-0.48, 0.48):
        strap = lambda grow: lambda p, y=y: smax((np.hypot(p[:, 0] / 6.7, (p[:, 2] - middle) / tall) - 1) * 7.0 - grow, np.abs(p[:, 1] - y * half) - 1.6, 0.4) * 0.8
        w.add(moved(strap(0.0), at, rot), LEATHER)
        w.add(moved(box((2.6, y * half, 5.4), (2.2, 2.3, 0.9), turn((0, 1, 0), 24), soft=0.4), at, rot), GOLD)


def bobbles(o):
    w = o.on("lowerarm_l")
    for k, t in enumerate((0.50, 0.60, 0.70, 0.80, 0.90)):
        m = sw.BOBBLES[k]
        w.add(o.limb("lowerarm", "hand", 4.2 if k != 2 else 5.4, t - 0.028 - 0.01 * (k == 2), t + 0.028 + 0.01 * (k == 2)), m)
        out = [(1, 0.1, 0.9), (0.4, 1, 0.8), None, (1, -0.6, 0.5), (0.7, 0.5, 1.0)][k]
        if out:
            at, rot = stuck_on(o, "lowerarm", "hand", t, out, 5.0)
            for x in (-2.1, 2.1):
                w.add(ball(at + rot[:, 0] * x, 2.3), m)


def taped(o):
    w = o.on("lowerarm_l")
    A, B = o.j["lowerarm"], o.j["hand"]
    way = (B - A) / np.linalg.norm(B - A)
    pale = Finish("F2DC9C", 0.1, second="D0AC58", grain=5)
    w.add(chiselled(o.limb("lowerarm", "hand", 2.8, 0.04, 0.96), 6, 0.9, 3), sw.TAPE)
    side = np.cross(way, (0, 0, 1))
    side /= np.linalg.norm(side)
    for k, (t, lean, a) in enumerate(((0.16, 0.5, 0.0), (0.34, -0.6, 1.2), (0.50, 0.45, 2.4), (0.66, -0.4, 0.6), (0.84, 0.35, 1.9))):
        c = way + lean * (side * np.cos(a) + np.cross(side, way) * np.sin(a))
        c /= np.linalg.norm(c)
        tube = o.limb("lowerarm", "hand", 3.5 + 0.25 * k, 0.0, 1.0)
        w.add(both(tube, lambda p, t=t, c=c: np.abs((p - A - (B - A) * t) @ c) - 1.9), pale if k % 2 else sw.TAPE)
    # The end nobody can find, and the rest of the roll, still on it.
    at, rot = stuck_on(o, "lowerarm", "hand", 0.62, (1, -0.2, 0.7), 4.0)
    w.add(moved(box((5, 0, 2.0), (5.4, 2.0, 0.6), turn((0, 1, 0), -34), soft=0.3), at, rot), pale)
    hang = A + (B - A) * 0.34 + V(0, 0, -20)
    w.add(path([A + (B - A) * 0.34 + V(0, 0, -5), hang + V(0, 0, 6)], [1.4, 1.2]), pale)
    w.add(cut(disc(hang, 7.0, 2.6, axis=0, soft=0.3), disc(hang, 4.2, 5, axis=0)), sw.TAPE)
    w.add(cut(disc(hang, 4.6, 2.9, axis=0), disc(hang, 3.6, 5, axis=0)), CARD)


def park(o):
    w = o.on("lowerarm_l")
    for k, t in enumerate((0.50, 0.63, 0.76, 0.89)):
        w.add(o.limb("lowerarm", "hand", 3.9, t - 0.048, t + 0.048), sw.PARK[k])
        at, rot = stuck_on(o, "lowerarm", "hand", t, [(1, 0.1, 0.9), (0.5, 0.6, 1), (1, -0.4, 0.6), (0.8, 0.3, 1)][k], 4.4)
        w.add(moved(box((3.8, 0, 1.6), (4.4, 1.25, 0.5), turn((0, 1, 0), -24), soft=0.2), at, rot), sw.PARK[k])
        w.add(ball(at, 1.4), WHITE)


def just_sleeves(o):
    grow = 2.4
    sleeves(o, sw.CANVAS, grow, 1.94)
    u = o.on("upperarm_l")
    A = o.j["upperarm"]
    way = (o.j["lowerarm"] - A) / np.linalg.norm(o.j["lowerarm"] - A)
    # They stop at the shoulder, where they were pulled off.
    parts, u.parts = u.parts, []
    torn = lambda p: 0.5 - (p - A) @ way + 1.8 * np.abs(((p[:, 1] + 0.5 * p[:, 2]) * 0.3) % 2 - 1)
    for f, m, blend in parts:
        u.add(both(f, torn), m, blend)
    for a, b, g in (("upperarm", "lowerarm", grow * 0.9 + 1.0), ("lowerarm", "hand", grow * 0.8 + 0.9)):
        where = around(o, a, b)
        n = 9
        tube = o.limb(a, b, g, 0.0, 1.0 if a == "upperarm" else 0.86, (0.6, 0.4) if a == "upperarm" else (0.4, 0.6))
        r = np.mean(o.r[a]) + 3
        lines = lambda p, where=where, r=r: (np.abs((where(p)[:, 0] / r * n / (2 * np.pi)) % 1 - 0.5) - 0.22) * 2 * np.pi * r / n
        f = both(tube, lines)
        o.on(a + "_l").add(both(f, torn) if a == "upperarm" else f, sw.STRIPES)
    w = o.on("lowerarm_l")
    w.add(o.limb("lowerarm", "hand", 4.2, 0.80, 0.96), sw.STRIPES)
    at, rot = stuck_on(o, "lowerarm", "hand", 0.88, (1, 0.1, 0.9), 4.6)
    w.add(ball(at, 1.6), GOLD)


# ---- Legs ------------------------------------------------------------------------------------------

def stripes_down(o, finish, grow, n, share=0.2, last=0.95, flare=0.8):
    for bone, a, b, end in (("thigh_l", "thigh", "calf", 1.0), ("calf_l", "calf", "foot", last)):
        A = o.j[a]
        r = np.mean(o.r[a]) + grow
        lines = lambda p, A=A, r=r: (np.abs((np.arctan2(p[:, 1] - A[1], p[:, 0] - A[0]) * n / (2 * np.pi)) % 1 - 0.5) - share) * 2 * np.pi * r / n
        o.on(bone).add(both(o.limb(a, b, grow, 0.02, end, (0, flare if a == "calf" else 0)), lines), finish)
    f = trunk(o.sex, grow + 0.6, 84, 101)
    around_ = lambda p: (np.abs((np.arctan2(p[:, 1], p[:, 0]) * n * 1.6 / (2 * np.pi)) % 1 - 0.5) - share) * 2 * np.pi * 15 / (n * 1.6)
    o.on("pelvis").add(both(f, around_), finish)


def bare_legs(o, down=2.0):
    """From under something short."""
    skin = SKINS[o.sex]
    t = o.on("thigh_l")
    t.add(o.limb("thigh", "calf", 0.7, 0.4, 1.0), skin)
    skin_calf(o, skin, 1.0, down - 1)


def waders(o):
    legs(o, sw.WET, 3.4, 1.98, belt=sw.WET, hem=1.6)
    p = o.on("pelvis")
    whole = lambda grow, low, high: trunk(o.sex, grow, low, high)
    p.add(whole(5.2, 98, 121), sw.WET, 2.0)
    line = lambda q: 111 + 0.8 * np.sin(q[:, 0] * 0.6) - q[:, 2]
    p.add(both(whole(5.7, 98, 121.4), line), sw.RUBBER)
    p.add(both(whole(6.2, 98, 121), lambda q: np.abs(line(q)) - 0.9), Finish("DCEBF0", 0.3, second="A8C8D4"))
    p.add(whole(6.6, 119, 122), sw.RUBBER)
    y = front(o, 118, 5.2)
    for x in (-1, 1):
        p.add(path([(x * 8.4, y + 1.0, 116), (x * 8.8, y + 0.2, 124), (x * 9.2, y - 1.6, 129)], [1.6, 1.6, 1.5]), RED)
        p.add(box((x * 8.4, y + 1.6, 117), (2.6, 1.2, 2.4), soft=0.4), GOLD)
    scale = Finish("F08A2A", 0.3, second="C85A10", grain=3)
    p.add(rod((0, y - 0.6, 114), (0.6, y + 1.6, 126), 4.2, 2.0), scale)
    p.add(moved(stuff.blade([(0, -1), (6.6, 7.4), (5.2, 11), (0, 7.4), (-5.2, 11), (-6.6, 7.4)], 1.6), (0.8, y + 1.8, 126), turn((1, 0, 0), -14)), scale)
    c = o.on("calf_l")
    c.add(o.limb("calf", "foot", 4.6, 0.52, 1.0, (0.4, 1.4)), INK)
    c.add(o.limb("calf", "foot", 5.6, 0.50, 0.58), sw.RUBBER)


def kilt(o):
    f = trunk(o.sex, 4.8, 56, 106, flare=12.0)
    pleats = lambda p: f(p) - 0.6 * np.cos(np.arctan2(p[:, 1] - 1, p[:, 0]) * 18) * np.clip((104 - p[:, 2]) / 30, 0, 1)
    lift = lambda p: 56 + 13 * np.exp(-((np.angle(np.exp(1j * (np.arctan2(p[:, 1] - 1, p[:, 0]) - 0.8)))) / 0.4) ** 2)
    cloth = lambda grow: lambda p: np.maximum(pleats(p) - grow, (lift(p) - p[:, 2]) * 0.8)
    p = o.on("pelvis")
    p.add(cloth(0.0), sw.PLAID)
    turned = lambda p, n, wide: (np.abs((np.arctan2(p[:, 1] - 1, p[:, 0]) * n / (2 * np.pi)) % 1 - 0.5) - wide) * 2 * np.pi * 20 / n
    down = lambda p, wide: np.abs((p[:, 2] - lift(p)) % 15 - 7.5) - wide
    p.add(both(cloth(0.35), lambda q: np.minimum(turned(q, 9, 0.13), down(q, 2.0))), sw.PLAID_BAND)
    p.add(both(cloth(0.7), lambda q: np.minimum(turned(q, 9, 0.022), down(q, 0.45))), Finish("E0B83A", 0.8, second="B08A20"))
    p.add(trunk(o.sex, 6.0, 100.6, 106), INK)
    y = front(o, 102, 6.4)
    p.add(box((0, y, 103.2), (4.0, 1.4, 3.2), soft=0.5), STEEL)
    sw.sporran(p, (0, y + 3.2, 88), 1.35)
    bare_legs(o)


def cyclist(o):
    legs(o, sw.LYCRA, 1.2, 0.80, belt=sw.LYCRA, hem=0.4, grain=0.0)
    t, p = o.on("thigh_l"), o.on("pelvis")
    side = lambda q: np.maximum(np.abs(q[:, 1] - o.j["thigh"][1]) - 4.6, o.j["thigh"][0] - q[:, 0])
    t.add(both(o.limb("thigh", "calf", 1.9, 0.0, 0.80, (0, 0.4)), side), sw.HAZARD)
    t.add(o.limb("thigh", "calf", 2.4, 0.70, 0.81), sw.HAZARD)
    p.add(both(trunk(o.sex, 2.3, 86, 101), lambda q: np.maximum(np.abs(q[:, 1] - 1.6) - 4.6, 12 - np.abs(q[:, 0]))), sw.HAZARD)
    ink = lambda x, z, size: any_of(dot(x, z + 1.75 * size, 0.7 * size), stroke([(x, z + 0.3 * size), (x, z - 1.9 * size)], 0.62 * size))
    for back in (False, True):
        for x, z, size in ((-7, 95, 1.25), (7, 92, 1.25)):
            p.add(patch(o, 2.4, dot(x, z, 3.5 * size), back), sw.SIGN)
            p.add(patch(o, 2.9, ink(x, z, size), back), WHITE)
        s = -1 if back else 1
        x, z = o.j["thigh"][0] + 1, 75
        only = lambda flat, s=s: lambda q: np.maximum(flat(q[:, [0, 2]]), (o.j["thigh"][1] - q[:, 1]) * s)
        t.add(both(o.limb("thigh", "calf", 2.0, 0.0, 0.8), only(dot(x, z, 4.4))), sw.SIGN)
        t.add(both(o.limb("thigh", "calf", 2.5, 0.0, 0.8), only(ink(x, z, 1.25))), WHITE)
    # From under them.
    skin = SKINS[o.sex]
    t.add(o.limb("thigh", "calf", 0.7, 0.75, 1.0), skin)
    skin_calf(o, skin, 1.0)


def pyjamas(o):
    legs(o, sw.PJ, 3.0, 1.94, belt=sw.PJ_BAND, hem=2.0)
    stripes_down(o, sw.PJ_BAND, 3.8, 9, 0.17, 0.92, 1.8)
    c = o.on("calf_l")
    c.add(both(o.limb("calf", "foot", 4.6, 0.7, 0.95, (0, 1.4)), lambda p: p[:, 2] - 17 - 1.8 * np.sin(p[:, 0] * 0.8 + p[:, 1] * 0.7)), sw.MUD)
    y = front(o, 103, 5.0)
    for x in (-1, 1):
        tied(o, curve([(0, y, 103), (x * 6, y + 2, 105.4), (x * 7, y + 2, 99.6), (0, y + 0.4, 102.4)], 9), 1.1, RED)
        tied(o, [(0, y + 0.4, 102.4), (x * 2.6, y + 1.6, 93), (x * 3.4, y + 1.6, 87)], 1.1, RED)


def backwards(o):
    legs(o, sw.JEAN, 2.2, 1.95, belt=sw.JEAN, hem=0.8)
    p = o.on("pelvis")
    p.add(patch(o, 3.2, any_of(stroke([(-17, 99), (0, 95.4), (17, 99)], 0.55), stroke([(0, 100), (0, 82)], 0.55))), sw.THREAD)
    # The pockets go with the legs.
    t, A = o.on("thigh_l"), o.j["thigh"]
    ahead = lambda flat: lambda q: np.maximum(flat(q[:, [0, 2]] - V(A[0], 82)), A[1] - q[:, 1])
    pocket = shifted(sw.POCKET, 0, 0, 1.6)
    for grow, flat, m in ((3.3, pocket, sw.THREAD), (3.9, lambda q: pocket(q) + 1.1, Finish("5E8ACC", 0.95, second="3E60A0", grain=3)), (4.4, stroke([(-4, 0.6), (0, -2), (4, 0.6)], 0.55), sw.THREAD)):
        t.add(both(o.limb("thigh", "calf", grow, 0.02, 0.6), ahead(flat)), m)
    p.add(patch(o, 4.6, square(9, 103.4, 4.4, 2.2)), LEATHER)
    for x in (-10, 0):
        p.add(patch(o, 4.6, square(x, 103.4, 0.9, 2.6)), sw.THREAD)
    y = front(o, 92, 5.0)
    p.add(box((-9, y - 1.8, 91), (3.8, 1.0, 1.5), turn((0, 0, 1), 16), soft=0.2), RED)
    for k in range(4):
        p.add(box((-11.8 + k * 1.9, y - 2.6 + k * 0.54, 94), (0.6, 0.9, 2.6)), RED)
    # The flies are at the back.
    p.add(patch(o, 3.2, any_of(stroke([(0, 101), (0, 86)], 0.6), stroke([(3, 101), (3, 90), (0, 86)], 0.5)), True), sw.THREAD)
    p.add(ball((0, -front_of_back(o, 103.4) - 4.2, 103.4), 1.7), GOLD)
    down_the_side(o, sw.THREAD, 2.9, 0.5, 0.93)


def hula(o):
    p = o.on("pelvis")
    # Blades, and they do not all come down as far as each other.
    for finish, grow, low, flare, n, seed in ((sw.STRAW, 4.8, 57, 12.0, 26, 0), (sw.STRAW_DARK, 6.0, 73, 8.6, 17, 1)):
        f = trunk(o.sex, grow, low, 104, flare=flare)
        a = lambda p: np.arctan2(p[:, 1] - 1, p[:, 0])
        p.add(lambda q, f=f, n=n, low=low, seed=seed: np.maximum(f(q) - 1.4 * np.cos(a(q) * n) * np.clip((106 - q[:, 2]) / 24, 0.2, 1), low + 2.6 + 2.0 * np.sin(a(q) * 13 + seed) + 1.8 * np.sin(a(q) * 31 + seed) - q[:, 2]) * 0.8, finish)
    p.add(rough(trunk(o.sex, 6.8, 100, 105.5), 2, 0.6), Finish("A87A34", 0.9, second="6E4C1A", grain=2))
    for k, x in enumerate((-15, -7.6, 0, 7.6, 15)):
        y = front(o, 102, 7.2) - 0.013 * x * x
        sw.flower(p, (x, y, 102 - (k % 2) * 1.6), sw.PETALS[k % 3], 1.6, rot=turn((0, 0, 1), -x * 2.8))
    bare_legs(o)


def underwear(o):
    legs(o, sw.WOOLLY, 1.6, 1.97, belt=sw.WOOLLY_TRIM, hem=0.0)
    skin_calf(o, sw.WOOLLY, 1.8, 0.97)
    o.on("calf_l").add(o.limb("calf", "foot", 2.6, 0.84, 0.98), sw.WOOLLY_TRIM)
    p = o.on("pelvis")
    flap = outline([(-11.4, 99), (11.4, 99), (11, 87), (8, 81), (-8, 81), (-11, 87)])
    p.add(patch(o, 3.0, flap, True), sw.WOOLLY_TRIM)
    p.add(patch(o, 3.6, lambda q: flap(q) + 1.2, True), sw.WOOLLY)
    y = -front_of_back(o, 96.6) - 4.0
    for x in (-8.4, 0, 8.4):
        p.add(ball((x, y + 0.02 * x * x, 96.6), (1.9, 1.3, 1.9)), sw.WOOLLY_TRIM)
    # And two at the front, because it is cold.
    for z in (97, 91):
        p.add(ball((0, front(o, z, 2.6), z), (1.6, 1.2, 1.6)), sw.WOOLLY_TRIM)


# ---- Feet ------------------------------------------------------------------------------------------

def sloths(o):
    on_foot(o, sw.sloth_slipper, 2.2)


def fins(o):
    on_foot(o, sw.flipper, 1.8, 1.12, turned=12)


def skates(o):
    on_foot(o, lambda s: sw.roller_skate(s, squat=True), 5.6, 1.15, low=22)
    c = o.on("calf_l")
    c.add(o.limb("calf", "foot", 2.6, 0.46, 1.0, (0.8, 0)), sw.SKATE)
    c.add(o.limb("calf", "foot", 4.0, 0.44, 0.54, (0.8, 0)), sw.LANE_A)
    for t in (0.62, 0.72, 0.82):
        c.add(both(o.limb("calf", "foot", 3.6, t - 0.02, t + 0.02), lambda p: o.j["foot"][1] + 3 - p[:, 1]), sw.LANE_A)


def lane_shoes(o):
    on_foot(o, sw.bowling_shoe, 3.4)


def taps(o):
    on_foot(o, sw.tap_shoe, 5.0)


def sock_on(o, one, leg, start, grow=1.7, low=12):
    """A sock, on the foot by itself, and then leg does the rest of it on the calf."""
    on_foot(o, one, 1.5, 1.12, low=low)
    # There is a heel in it.
    j = o.j["foot"]
    o.on("foot_l").add(both(ball((j[0], j[1] - 1.8, 4.4), (5.8, 6.8, 5.6)), lambda p: -0.5 - p[:, 2]), leg)
    c = o.on("calf_l")
    c.add(o.limb("calf", "foot", grow, start, 1.0, (0.4, 0)), leg)
    return c


def news(o):
    c = sock_on(o, sw.news_sock, sw.GREY_SOCK, 0.44, 2.0)
    a, b = o.j["calf"], o.j["foot"]
    at = a + (b - a) * 0.44
    for k in range(5):
        a = k * 72 + 100
        out = V(np.cos(np.radians(a)), np.sin(np.radians(a)), 0)
        sw.news_page(c, at + out * 9.2 + V(0, 0, 2.6 + 1.6 * (k % 2)), turn((0, 0, 1), a - 90) @ turn((1, 0, 0), -16) @ turn((0, 1, 0), 9 * (-1) ** k), 1.15, k, k in (0, 3))
    c.add(o.limb("calf", "foot", 3.4, 0.45, 0.53), Finish("C8423A", 1.0, second="8E2420", grain=2))


def striped(o):
    c = sock_on(o, sw.striped_sock, sw.SOCK_RED, 0.18)
    for t in np.arange(0.22, 1.0, 0.155):
        c.add(o.limb("calf", "foot", 2.3, t, t + 0.075, (0.4, 0)), WHITE)


def spotty(o):
    c = sock_on(o, sw.spotted_sock, sw.SOCK_GREEN, 0.46)
    A, B = o.j["calf"], o.j["foot"]
    tube = o.limb("calf", "foot", 2.4, 0.46, 1.0, (0.4, 0))
    spots = []
    for k, t in enumerate((0.62, 0.74, 0.86)):
        r = np.interp(t, [0, 0.45, 1], o.r["calf"]) + 1.8
        spots += [A + (B - A) * t + r * V(np.cos(a + k * 0.63), np.sin(a + k * 0.63), 0) for a in np.arange(5) * 1.2566]
    c.add(both(tube, lambda p: np.min([np.linalg.norm(p - q, axis=-1) for q in spots], axis=0) - 2.3), sw.SPOTS)
    c.add(o.limb("calf", "foot", 2.9, 0.44, 0.52, (0.4, 0)), sw.SPOTS)


def odd_socks(o):
    odd("OddSocks")
    striped(o)
    right(o, spotty)


def boxes(o):
    on_foot(o, sw.shoebox, 2.4, 1.1, turned=5, back=6.0)


def sandals(o):
    white = Finish("F6F4EE", 1.0, second="D0CCC0", grain=2)
    c = sock_on(o, sw.sandal, white, 0.42, 2.0, low=16)
    c.add(o.limb("calf", "foot", 2.7, 0.46, 0.52, (0.4, 0)), sw.LANE_A)
    c.add(o.limb("calf", "foot", 2.7, 0.57, 0.63, (0.4, 0)), sw.LANE_B)


CLOTHES = {name: crisp(name, make) for name, make in {
    "DressingGownOfWorkingFromHome": dressing_gown, "ShirtOfATeamYouDontSupport": team_shirt, "LifeJacketOfOverreacting": life_jacket,
    "WaistcoatOfSnookerAmbitions": waistcoat, "LabCoatOfNoQualifications": lab_coat, "BinBagWithArmHoles": bin_bag,
    "BathTowelWornAsACape": towel_cape, "ShirtWithASuspiciousStain": stained_shirt, "SandwichBoardBothSidesBlank": sandwich_board,
    "BibForMessyEaters": bib,
    "BoxingGlovesOfConflictResolution": boxing, "MagiciansGlovesOfObviousPalming": magician, "GoalkeeperGlovesOfLettingOneIn": goalie,
    "GlovesOfAskingYouToCough": nitrile, "FoamFingerOfBlindSupport": foam, "SandwichBagsOnePerHand": bags, "MittensOnAString": mittens,
    "OvenGlovesOfTheAlmighty": almighty,
    "SockPuppetsOfPoorCompany": puppets, "GardeningGlovesWithAHole": gardener,
    "PlasterCastEverybodySigned": cast, "ElbowPadsOfAMidlifeCrisis": pads_on_elbows, "ElbowPatchesOfTenure": tenure,
    "SausageRollsStrappedOn": rolls, "HairBobblesSeveral": bobbles, "StickyTapeAppliedGenerously": taped,
    "WristbandsFromAHolidayPark": park, "SleevesNoShirt": just_sleeves,
    "WadersOfGettingInTooDeep": waders, "KiltOfUnexpectedBreezes": kilt, "CyclingShortsOfTooMuchInformation": cyclist,
    "PyjamaBottomsWornOutside": pyjamas, "TrousersWornBackwards": backwards, "GrassSkirt": hula, "LongJohnsOfNobodysBusiness": underwear,
    "SlippersOfDoingItTomorrow": sloths, "FlippersOfCommittingToTheBit": fins, "RollerSkatesOfNoBrakes": skates,
    "BowlingShoesYouForgotToGiveBack": lane_shoes, "TapShoesOfNotSneakingUp": taps, "NewspaperStuffedInSocks": news,
    "OddSocks": odd_socks, "ShoeboxesNotTheShoes": boxes, "SandalsWithSocks": sandals}.items()}
