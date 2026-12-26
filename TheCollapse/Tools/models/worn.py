"""The same rubbish as in stuff.py, put on. Each thing is sculpted round the bodies at rest, like the clothes in
outfits.py, one piece for each bone it hangs from. Hats, shoes and what hangs round a neck are the models out of
stuff.py, made to fit; cloth is cut again to go round a person.

Files are called Worn_<thing>_<Male or Female>_<bone>, or Worn_<thing>_<bone> where both wear the same one.
"""
from outfits import *
import outfits
import stuff
from stuff import BLUE, CARD, GREEN, GREY, INK, ORANGE, PAPER, PINK, RED, WHITE, YELLOW, lit

SEXES = ("Male", "Female")
# First and last joint of each finger, thumb last, measured like the others.
FINGERS = {
    "Male": [((50.5, 23.7, 99.7), (50.8, 26.9, 93.9)), ((52.6, 22.0, 99.2), (52.4, 24.9, 92.3)), ((53.7, 19.8, 98.7), (54.2, 22.2, 92.0)),
             ((53.5, 17.6, 98.0), (54.4, 19.2, 92.5)), ((46.2, 18.5, 103.0), (45.0, 24.2, 98.6))],
    "Female": [((47.5, 21.4, 99.9), (48.7, 24.1, 93.6)), ((49.1, 19.6, 99.6), (49.8, 22.1, 92.3)), ((49.6, 17.4, 99.1), (50.1, 19.6, 92.1)),
               ((49.5, 15.4, 98.3), (50.0, 16.4, 93.9)), ((43.8, 17.2, 103.7), (42.8, 22.5, 98.9))]}


def fitted(f, at, size, rot=None):
    """Like moved, but stretched by a different amount each way."""
    at, size, rot = V(*at), V(*size), np.eye(3) if rot is None else rot
    return lambda p: f(((p - at) @ rot) / size) * size.min()


def borrow(name, skip=()):
    s = Sculpt()
    stuff.STUFF[name](s)
    return [part for k, part in enumerate(s.parts) if k not in skip and k - len(s.parts) not in skip]


def box_of(field, near, reach):
    """The box a shape fits in, from a coarse look around a spot."""
    axes = [np.arange(near[i] - reach[i], near[i] + reach[i] + 1, 2.0) for i in range(3)]
    g = np.stack(np.meshgrid(*axes, indexing="ij"), -1).reshape(-1, 3)
    q = g[field(g) < 2.6]
    return q.min(0) - 1.5, q.max(0) + 1.5


# ---- Heads -----------------------------------------------------------------------------------------

# How big, how high the line of its rim is as sculpted, and how high that goes on the head.
HATS = {
    "HatOfNotDyingOnce": ((0.84, 0.95, 0.88), -8, 172.5), "HatOfFiveMoreMinutes": ((0.92, 1.05, 0.95), -13, 172.5),
    "ThinkingCapSomeAssemblyRequired": ((0.87, 1.0, 0.92), -8, 172.5), "HelmetOfWalkingIntoThings": ((0.86, 0.98, 0.95), -10, 167.0),
    "BucketWithEyeHoles": ((1.14, 1.42, 1.35), 1, 168.0), "BobbleHatOfBasicSums": ((0.85, 0.97, 0.92), -10, 172.5),
    "CyclingHelmetOfSmugness": ((0.95, 0.80, 0.95), -6, 173.0), "PaperHat": ((1.1, 1.1, 0.95), -15, 174.0),
    "TrafficCone": ((0.85, 0.85, 0.95), -16, 180.5), "TeaCosy": ((0.86, 0.97, 0.92), -15, 172.0)}


def hat(name):
    size, rim, high = HATS[name]
    rot = turn((0, 0, 1), 90) if name == "PaperHat" else None  # worn like a boat, not like a wing
    size = V(*size)
    s = Sculpt()
    # The bottom of the teapot would be in the way of the face.
    for f, m, blend in borrow(name, (-1,) if name == "TeaCosy" else ()):
        s.add(fitted(f, (0, 1.6, high - rim * size[2]), size, rot), m, blend)
    low, high = box_of(s.field, (0, 0, 180), (44, 44, 40))
    return s.carve(low, high, 0.7, 1700)


def bare(sex, job):
    """The head of an outfit with nothing on it, to go under a hat."""
    s = Sculpt()
    face(s, sex, SKINS[sex])
    grey = Finish("C8C2B4", 0.8, second="7A7468", grain=3, amount=0.8)
    hair = grey if job == "Mage" and sex == "Male" else HAIRS[sex]
    if sex == "Male":
        beard(s, hair, {"None": 9, "Miner": 17, "Archer": 4, "Mage": 24}[job])
        if job == "Miner":
            for x in (-1, 1):
                s.add(rough(path([(x * 5, 13, 155), (x * 6.4, 16, 145), (x * 5.6, 16, 137)], [3.0, 2.6, 1.4]), 2.4, 0.6, 9), hair)
                s.add(ring((x * 6.3, 16, 142), 2.6, 1.0), GOLD)
        s.add(rough(ball((0, -5, 164), (10.4, 8.4, 9.6)), 2.6, 0.7, 2), hair)
        s.add(rough(cut(ball((0, 0.8, 169.6), (10.6, 12.6, 13.2)), box((0, 14, 164), (12, 9, 11.5))), 2.6, 0.6, 5), hair)
    else:
        long_hair(s, hair, tail=job in ("None", "Miner"))
        if job == "Mage":
            s.add(rough(path([(0, -10, 166), (0, -16, 152), (0, -17, 134)], [9, 8, 2.0]), 3, 0.8, 7), hair)
    low, high = bounds(s, "head", None)
    return s.mesh(low, high, 0.95, 2200, weather=0.45)


# ---- Cloth -----------------------------------------------------------------------------------------

def bosom(o, grow):
    return [ball((x * 6.6, 10.5, 131.5), V(5.0, 4.8, 4.6) + grow) for x in (-1, 1)] if o.sex == "Female" and o.curves else []


def patch(o, grow, flat, back=False):
    """Something printed or sewn on the trunk. flat is its shape seen from in front."""
    side = 1 if back else -1
    whole = trunk(o.sex, grow, 60, 153)
    for b in bosom(o, grow):
        whole = melt(whole, b, 2.5)
    return lambda p: np.maximum(whole(p), np.maximum(flat(p[:, [0, 2]]), side * p[:, 1]))


def square(x, z, wide, high):
    return lambda q: np.maximum(np.abs(q[:, 0] - x) - wide, np.abs(q[:, 1] - z) - high)


def spot(x, z, r):
    return lambda q: np.hypot(q[:, 0] - x, q[:, 1] - z) - r


def top(o, cloth, grow, sleeves=0.0, cuff=None, grain=0.5):
    """Body and sleeves. sleeves is how far down the arm they go: 1 is the elbow and 2 the wrist."""
    # A neck, because gloves dye the body's own.
    o.on("spine_05").add(rod((0, -2.2, 146), (0, 0.6, 160), 7.4 if o.sex == "Male" else 6.0), SKINS[o.sex])
    o.on("spine_05").add(trunk(o.sex, grow, 119, 153, grain=grain), cloth)
    for b in bosom(o, grow):
        o.on("spine_05").add(b, cloth, 2.5)
    o.on("spine_03").add(trunk(o.sex, grow - 0.4, 101, 123, grain=0.4), cloth)
    if sleeves:
        u = o.on("upperarm_l")
        end = min(sleeves, 1.0)
        u.add(ball(o.j["upperarm"], o.r["upperarm"][0] + grow * 0.8 + 0.6), cloth)
        u.add(rough(o.limb("upperarm", "lowerarm", grow * 0.9, 0.0, end, (0.6, 1.4 if end < 1 else 0.4)), 5, 0.5, 2), cloth, 2.0)
        if sleeves <= 1 and cuff:
            u.add(o.limb("upperarm", "lowerarm", grow * 0.9 + 1.6, end - 0.07, end + 0.01), cuff)
    if sleeves > 1:
        w = o.on("lowerarm_l")
        w.add(ball(o.j["lowerarm"], o.r["lowerarm"][0] + grow * 0.8 + 0.4), cloth)
        w.add(rough(o.limb("lowerarm", "hand", grow * 0.8, 0.0, sleeves - 1, (0.4, 0.6)), 5, 0.4, 3), cloth, 1.5)
        if cuff:
            w.add(o.limb("lowerarm", "hand", grow * 0.8 + 1.5, sleeves - 1.13, sleeves - 0.99), cuff)


def skirt(o, cloth, grow, long, flare, slit=None):
    f = trunk(o.sex, grow, long, 106, flare=flare, grain=0.8)
    if slit is not None:
        f = cut(f, lambda q: np.maximum(np.maximum(np.abs(q[:, 0]) - slit * (0.4 + 0.02 * (106 - q[:, 2])), -q[:, 1]), q[:, 2] - 101))
    o.on("pelvis").add(f, cloth)
    return f


def shirt(o):
    """What is underneath, for things that do not cover much."""
    top(o, TUNIC[o.sex], 1.6)


def coat(o):
    fur = Finish("D8C8A8", 1.0, second="9A8662", grain=3, amount=0.8)
    hide = Finish("5A4430", 0.95, second="33251A", grain=5)
    top(o, hide, 4.6, 1.86)
    tail = skirt(o, hide, 5.0, 56, 9.0, slit=2.4)
    o.on("pelvis").add(rough(both(lambda p: tail(p) - 1.3, lambda p: p[:, 2] - 61), 3, 0.9), fur)
    o.on("lowerarm_l").add(rough(o.limb("lowerarm", "hand", 6.0, 0.70, 0.90), 3, 0.9, 4), fur)
    c = o.on("spine_05")
    y = 0.8 if o.sex == "Male" else -1.0
    c.add(rough(ring((0, y, 151.5), 13.0 if o.sex == "Male" else 11.4, 5.4, squash=(1.12, 1)), 3, 1.4, 3), fur)
    c.add(patch(o, 5.1, square(0, 130, 0.7, 17)), INK)
    o.on("spine_03").add(patch(o, 4.9, lambda q: np.maximum(square(0, 111, 0.7, 11)(q), 101 - q[:, 1])), INK)
    front = np.interp(136, [q[0] for q in TRUNK[o.sex]], [q[3] for q in TRUNK[o.sex]]) + 6.0
    for z in (124, 137):
        c.add(rod((-4.4, front, z), (4.4, front, z), 1.9), WOOD)
    for x in (-1, 1):
        o.on("pelvis").add(patch(o, 8.2, square(x * 12, 90, 5.0, 5.4)), Finish("6E563E", 0.95, second="48362A"))


def cardigan(o):
    wool = Finish("7A8E4E", 1.0, second="4A5828", grain=2, amount=0.8)
    top(o, wool, 3.2, 1.9, Finish("5E7038", 1.0, second="38441C", grain=2))
    skirt(o, wool, 3.4, 90, 2.0)
    c = o.on("spine_05")
    c.add(patch(o, 3.7, square(0, 130, 0.8, 17)), INK)
    for z in (124, 132, 140):
        c.add(patch(o, 4.8, spot(3.4, z, 1.6)), GOLD)
    # It keeps people at a distance.
    for x, y, z, a, b, e in ((9, -12, 144, 0.5, -1, 0.7), (-9, -12, 144, -0.5, -1, 0.7), (0, -14, 134, 0, -1, 0.3), (10, -12, 126, 0.6, -1, 0), (-10, -12, 126, -0.6, -1, 0),
                             (17, 2, 132, 1, 0.1, 0.1), (-17, 2, 132, -1, 0.1, 0.1), (12, 15, 140, 0.6, 1, 0.3), (-12, 15, 140, -0.6, 1, 0.3), (11, 14, 126, 0.5, 1, 0), (-11, 14, 126, -0.5, 1, 0)):
        way = V(a, b, e) / np.linalg.norm((a, b, e))
        c.add(rod(V(x, y, z), V(x, y, z) + way * 15, 2.2, 0.3), STEEL)
    at = o.j["upperarm"]
    for a, b, e in ((0.5, 0.0, 1.0), (0.4, -0.8, 0.6), (0.4, 0.8, 0.6)):
        way = V(a, b, e) / np.linalg.norm((a, b, e))
        o.on("upperarm_l").add(rod(at + way * 6, at + way * 24, 2.3, 0.3), STEEL)


def heart(q, x, z, size):
    q = (q - V(x, z)) / size
    a = np.abs(q[:, 0])
    return np.minimum(np.hypot(a - 2.2, q[:, 1] - 2.0) - 2.7, np.maximum(0.72 * a - 0.70 * q[:, 1] - 3.4, q[:, 1] - 2.4)) * size


def jumper(o):
    wool, cream = Finish("A83A4A", 1.0, second="6E1E2C", grain=2, amount=0.8), Finish("EFE4CC", 1.0, second="C8B894", grain=2)
    top(o, wool, 3.4, 1.9, cream)
    skirt(o, wool, 3.6, 91, 1.6)
    o.on("pelvis").add(trunk(o.sex, 5.2, 89, 93.5), cream)
    c = o.on("spine_05")
    c.add(patch(o, 4.6, lambda q: heart(q, 0, 135, 1.5)), PINK)
    c.add(ring((0, 0.6, 152.4), 10.2, 2.6, squash=(1.1, 1)), cream)
    zig = lambda p, z: np.abs(p[:, 2] - z - 1.8 * (np.abs((np.arctan2(p[:, 1], p[:, 0]) * 9 / np.pi) % 1 - 0.5) * 4 - 1)) - 1.0
    for bone, z in (("spine_05", 123.5), ("spine_03", 112), ("pelvis", 98.5)):
        low, high = (119, 153) if bone == "spine_05" else (103, 119) if bone == "spine_03" else (92, 105)
        o.on(bone).add(both(trunk(o.sex, 4.1, low, high), lambda p, z=z: zig(p, z)), cream)


def gym(o):
    top(o, Finish("30343C", 0.9, second="1A1C22"), 2.2, 0.55)
    skirt(o, Finish("30343C", 0.9, second="1A1C22"), 2.4, 88, 2.0)
    c = o.on("spine_05")
    c.add(patch(o, 3.1, square(0, 135, 9, 1.1)), WHITE)
    for x in (-8, 8):
        c.add(patch(o, 3.1, square(x, 135, 1.6, 4.6)), WHITE)
    c.add(box((9.5, -12.5 if o.sex == "Male" else -10.5, 151), (3.0, 0.5, 4.6), turn((0, 1, 0), 24)), PAPER)


def cardboard(o):
    shirt(o)
    c = o.on("spine_05")
    mid = 1.5
    c.add(cut(box((0, mid, 128), (22, 20.5, 17), soft=0.7), box((0, mid, 128), (20.8, 19.3, 21))), CARD)
    for x, a in ((-1, 42), (1, -42)):
        c.add(box((x * 26.5, mid, 141), (6.5, 20, 0.8), turn((0, 1, 0), a)), CARD)
    for x in (-7, 7):
        c.add(rod((x, mid + 20.6, 117), (x, mid + 20.6, 132), 1.4), INK)
        c.add(stuff.blade_at([(x - 5, 130), (x + 5, 130), (x, 139)], mid + 20.6), INK)
    c.add(box((0, mid - 20.8, 128), (2.6, 0.6, 17)), Finish("D8C49A", 0.5, second="B8A070"))


def hi_vis(o):
    cloth, tape = Finish("D8E028", 0.7, second="98A010"), Finish("E8E8F0", 0.25, glow=0.3, amount=0.1)
    top(o, TUNIC[o.sex], 1.4)
    c, low = o.on("spine_05"), o.on("spine_03")
    c.add(cut(trunk(o.sex, 3.2, 119, 152, grain=0.4), lambda p: np.maximum(np.hypot(p[:, 0], p[:, 2] - 153) - 8, -p[:, 1])), cloth)
    low.add(trunk(o.sex, 2.9, 101, 123, grain=0.4), cloth)
    skirt(o, cloth, 3.6, 89, 2.4)
    c.add(trunk(o.sex, 3.9, 124, 128.5), tape)
    low.add(trunk(o.sex, 3.6, 108, 112.5), tape)
    for back in (False, True):
        for x in (-1, 1):
            c.add(patch(o, 3.9, lambda q, x=x: np.maximum(square(x * 9.5, 140, 2.1, 13)(q), 126 - q[:, 1]), back), tape)


def vest(o):
    cotton, skin = Finish("EDEAE2", 0.95, second="C6C1B4", grain=9), SKINS[o.sex]
    top(o, skin, 0.6, grain=0.0)
    c = o.on("spine_05")
    neck = lambda q: np.hypot(q[:, 0] / 8.0, (q[:, 1] - 153) / 14.0) * 8.0 - 8.0
    arms_ = lambda q: 8.0 - np.hypot((np.abs(q[:, 0]) - 20.5) / 8.0, (q[:, 1] - 146) / 15.0) * 8.0
    for back in (False, True):
        c.add(patch(o, 2.0, lambda q: np.maximum(np.maximum(np.maximum(-neck(q), arms_(q)), 119 - q[:, 1]), np.abs(q[:, 0]) - 60), back), cotton)
    o.on("spine_03").add(trunk(o.sex, 1.8, 101, 123, grain=0.4), cotton)
    skirt(o, cotton, 2.2, 88, 1.6)
    c.add(patch(o, 2.6, spot(4, 124, 2.8)), Finish("B88A4A", 0.9, second="8E6630"))
    u = o.on("upperarm_l")
    u.add(ball(o.j["upperarm"], o.r["upperarm"][0] + 1.0), skin)
    u.add(o.limb("upperarm", "lowerarm", 0.8, 0.0, 1.0), skin, 2.0)


def sack(o):
    jute, spud = Finish("9A7A4A", 1.0, second="5E4624", grain=2, amount=0.9), Finish("D0A860", 0.9, second="8E6A34", grain=4)
    top(o, jute, 3.8, grain=1.0)
    skirt(o, jute, 4.2, 76, 5.0)
    p = o.on("pelvis")
    p.add(rough(trunk(o.sex, 5.0, 101, 104.5), 2, 0.4), STRING)
    front = (13.6 if o.sex == "Male" else 14.0) + 5.6
    p.add(ball((3, front, 102.6), 2.4), STRING)
    for x in (1, 6):
        p.add(rod((3, front, 102), (x, front + 2, 90), 1.0), STRING)
    o.on("spine_03").add(patch(o, 4.4, lambda q: np.hypot(q[:, 0] / 7.5, (q[:, 1] - 112) / 5.2) * 5.2 - 5.2), Finish("5A3E1E", 0.9, second="3E2810"))
    for x, y, z, r in ((13, 13, 80, 4.4), (-14, 12, 82, 3.8), (4, -14, 80, 4.0)):
        p.add(rough(ball((x, y, z), (r * 1.25, r, r)), 3, 0.5, int(r)), spud)


def pinny(o):
    cloth, tie = Finish("E4DCC8", 0.95, second="B8AE94", grain=8), Finish("3A6AB0", 0.8, second="24467A")
    shirt(o)
    c, m, p = o.on("spine_05"), o.on("spine_03"), o.on("pelvis")
    c.add(patch(o, 2.8, square(0, 131, 9.5, 13)), cloth)
    m.add(patch(o, 2.6, square(0, 111, 14, 13)), cloth)
    f = trunk(o.sex, 4.4, 66, 106, flare=5.0, grain=0.6)
    skirt(o, TUNIC[o.sex], 1.9, 80, 5.0)
    p.add(lambda q: np.maximum(f(q), np.maximum(np.abs(q[:, 0]) - 17, 2 - q[:, 1])), cloth)
    p.add(trunk(o.sex, 4.8, 102.5, 105.5), tie)
    for x in (-1, 1):
        c.add(patch(o, 2.9, lambda q, x=x: np.maximum(square(x * 8.4, 148, 1.2, 6)(q), 0 * q[:, 0] - 1)), tie)
    for bone, x, z, r, kind in (("spine_05", -4, 133, 3.2, RED), ("spine_05", 4, 125, 2.4, YELLOW), ("spine_03", -6, 112, 3.4, Finish("6E4A1E", 0.6))):
        o.on(bone).add(patch(o, 3.2, spot(x, z, r)), kind)
    for x, z, r, kind in ((7, 92, 3.6, RED), (-8, 84, 3.8, YELLOW), (3, 76, 2.8, GREEN), (-3, 96, 2.4, Finish("6E4A1E", 0.6))):
        p.add(lambda q, x=x, z=z, r=r: np.maximum(np.maximum(f(q) - 0.5, np.hypot(q[:, 0] - x, q[:, 2] - z) - r), -q[:, 1]), kind)


# ---- Hands -----------------------------------------------------------------------------------------

def glove(o, finish, grow=1.0, fingers=0.6, cuff=None, wide=1.0):
    """Covers the hand and the start of the fingers. The rest of each finger is the body's own, dyed to match by the
    colour called Hands in Models.ini, because fingers bend and these do not."""
    s, lines = o.on("hand_l"), [(V(*a), V(*b)) for a, b in FINGERS[o.sex]]
    wrist, thick = o.j["hand"], 2.5 if o.sex == "Male" else 2.1
    for a, b in lines[:4]:
        s.add(rod(wrist + (a - wrist) * 0.25, a, thick + grow + 0.3, thick * 0.8 + grow), finish, 1.5)
        if fingers:
            s.add(rod(a, a + (b - a) * fingers, thick * 0.8 + grow, thick * 0.66 + grow), finish, 0.8)
    a, b = lines[4]
    s.add(rod(wrist + (a - wrist) * 0.4, a + (b - a) * max(fingers, 0.3), thick + grow, thick * 0.7 + grow), finish, 1.0)
    way = o.j["lowerarm"] - wrist
    way /= np.linalg.norm(way)
    s.add(rod(wrist, wrist + way * 6 * wide, o.r["lowerarm"][2] + grow, o.r["lowerarm"][2] + grow + 1.2), finish, 1.5)
    if cuff:
        s.add(rod(wrist + way * 5 * wide, wrist + way * (5 * wide + 3), o.r["lowerarm"][2] + grow + 2.0), cuff)
    return s


def knuckles(o):
    return [V(*a) for a, _ in FINGERS[o.sex][:4]]


def out_of_hand(o):
    """The way the back of the hand faces."""
    k, w = knuckles(o), o.j["hand"]
    n = np.cross(k[0] - w, k[3] - w)
    n /= np.linalg.norm(n)
    return n if n[0] > 0 else -n


def diggers(o):
    s = glove(o, LEATHER, 1.4, 0.7, GOLD)
    for a, b in FINGERS[o.sex][:4]:
        a, b = V(*a), V(*b)
        s.add(rod(a + (b - a) * 0.6, b + (b - a) * 0.9, 2.2, 0.4), lit("FFB040", 0.5))


def handshake(o):
    glove(o, Finish("5A1E16", 0.45, second="30100A"), 0.8, 0.8, WHITE)


def oven(o):
    mitt = Finish("4E8EC8", 0.95, second="E8E4DA", grain=4, amount=0.7)
    s = glove(o, mitt, 3.6, 1.2, RED, 1.6)
    s.add(rod(*[V(*q) for q in FINGERS[o.sex][1]], 6.0, 6.0), mitt, 2.0)


def rubber_gloves(o):
    s = glove(o, Finish("F0C82A", 0.35, second="C89A10"), 0.9, 0.8, Finish("D8AC18", 0.35, second="B08808"), 2.0)
    n = out_of_hand(o)
    for k, r in ((0, 1.8), (2, 2.4), (3, 1.4)):
        s.add(ball(knuckles(o)[k] + n * 3.4, r), Finish("DCEEF4", 0.1, glow=0.12, amount=0.1))


def fingerless(o):
    glove(o, Finish("4A4E56", 1.0, second="2A2C32", grain=2), 1.0, 0.25, Finish("363A42", 1.0, second="22242A", grain=2))


def single(o):
    glove(o, Finish("8E4A2E", 0.9, second="522612"), 1.2, 0.8, WHITE)


def socks(o):
    s = glove(o, WHITE, 2.6, 1.1, None, 1.8)
    a, b = (V(*q) for q in FINGERS[o.sex][1])
    s.add(rod(a, b, 5.4, 5.0), WHITE, 2.0)
    s.add(rod(b - (b - a) * 0.1, b + (b - a) * 0.15, 6.0, 5.4), RED)
    way = o.j["lowerarm"] - o.j["hand"]
    way /= np.linalg.norm(way)
    for k in (3, 7, 11):
        s.add(rod(o.j["hand"] + way * k, o.j["hand"] + way * (k + 1.4), o.r["lowerarm"][2] + 4.0), RED)


# ---- Arms ------------------------------------------------------------------------------------------

def trouser_braces(o):
    """Over whatever else there is."""
    for bone, low, high, grow in (("spine_05", 120, 154, 7.0), ("spine_03", 103, 121, 5.4)):
        lean = lambda q, low=low, high=high: np.maximum(np.abs(np.abs(q[:, 0]) - 10.5 + 0.09 * (q[:, 1] - 104)) - 1.9, np.maximum(low - q[:, 1], q[:, 1] - high))
        for back in (False, True):
            o.on(bone).add(patch(o, grow, lean, back), RED)
        o.on(bone).add(patch(o, grow + 0.8, lambda q, low=low: np.maximum(np.abs(np.abs(q[:, 0]) - 10.5 + 0.09 * (q[:, 1] - 104)) - 2.6, np.abs(q[:, 1] - low - 5) - 1.6)), GOLD)


def towelling(o):
    w = o.on("lowerarm_l")
    w.add(rough(o.limb("lowerarm", "hand", 4.4, 0.56, 0.90, (-1, -1)), 2, 0.4), Finish("C8302A", 1.0, second="8A1A16", grain=2))
    for t in (0.66, 0.79):
        w.add(o.limb("lowerarm", "hand", 5.0, t - 0.025, t + 0.025), WHITE)


def watches(o):
    w = o.on("lowerarm_l")
    a, b = o.j["lowerarm"], o.j["hand"]
    way = (b - a) / np.linalg.norm(b - a)
    out = V(1, 0.1, 0.9)
    out -= way * (out @ way)
    out /= np.linalg.norm(out)
    rot = np.stack([np.cross(out, way), way, out], -1)
    for t, strap, rim, light in ((0.60, LEATHER, GOLD, "FFFFFF"), (0.86, BLACK, STEEL, "9CFFB0")):
        w.add(o.limb("lowerarm", "hand", 3.4, t - 0.07, t + 0.07), strap)
        at = a + (b - a) * t + out * (np.interp(t, [0, 0.45, 1], o.r["lowerarm"]) + 3.6)
        w.add(moved(disc((0, 0, 0), 5.4, 1.5, soft=0.5), at, rot), rim)
        w.add(moved(disc((0, 0, 1.5), 4.4, 0.5), at, rot), lit(light, 0.25))
        w.add(moved(rod((0, 0, 2.1), (0, 3.2, 2.1), 0.5), at, rot), INK)
        w.add(moved(rod((0, 0, 2.1), (2.2, -0.6, 2.1), 0.5), at, rot), INK)


def floats(o):
    u = o.on("upperarm_l")
    a, b = o.j["upperarm"], o.j["lowerarm"]
    way = (b - a) / np.linalg.norm(b - a)
    side = np.cross(way, (0, 1, 0))
    side /= np.linalg.norm(side)
    rot = np.stack([side, np.cross(way, side), way], -1)
    r = o.r["upperarm"][1] + 3.6
    for t in (0.42, 0.70):
        u.add(moved(ring((0, 0, 0), r, 4.8), a + (b - a) * t, rot), ORANGE, 0.5)
    u.add(moved(ring((0, 0, 0), r + 4.0, 0.9), a + (b - a) * 0.56, rot), Finish("FFD070", 0.4))
    u.add(moved(rod((0, r + 3.5, 3), (0, r + 8, 4), 1.4, 1.2), a + (b - a) * 0.56, rot), WHITE)


def tubes(o):
    w = o.on("lowerarm_l")
    w.add(o.limb("lowerarm", "hand", 3.8, 0.16, 0.90), CARD)
    inside = Finish("8E6A3E", 0.95, second="6A4C28", grain=10)
    for t in (0.17, 0.89):
        w.add(o.limb("lowerarm", "hand", 3.0, t - 0.02, t + 0.02), inside)
    a, b = o.j["lowerarm"], o.j["hand"]
    long = np.linalg.norm(b - a)
    way = (b - a) / long
    side = np.cross(way, (0, 0, 1))
    side /= np.linalg.norm(side)
    up = np.cross(side, way)
    tube = o.limb("lowerarm", "hand", 4.1, 0.16, 0.90)
    # The seam goes round and round.
    w.add(lambda p: np.maximum(tube(p), np.abs(((p - a) @ way + np.arctan2((p - a) @ up, (p - a) @ side) * 9 / (2 * np.pi)) % 9 - 4.5) - 0.6), inside)


# ---- Legs ------------------------------------------------------------------------------------------

def legs(o, cloth, grow=1.8, down=1.95, belt=None, hem=0.8, grain=0.5):
    """down is how far they go: 1 is the knee and 2 the ankle."""
    p = o.on("pelvis")
    p.add(trunk(o.sex, grow + 0.4, 84, 106, grain=grain), cloth)
    p.add(ball((0, 1.5, 85), (12, 10, 9)), cloth, 3.0)
    p.add(trunk(o.sex, grow + 1.4, 101.5, 105.5), belt or cloth)
    t = o.on("thigh_l")
    t.add(ball(o.j["thigh"], o.r["thigh"][0] + grow), cloth)
    t.add(rough(o.limb("thigh", "calf", grow, 0.0, min(down, 1.0), (0, hem if down < 1 else 0)), 6, grain, 2), cloth, 2.0)
    if down > 1:
        c = o.on("calf_l")
        c.add(ball(o.j["calf"], o.r["calf"][0] + grow), cloth)
        c.add(rough(o.limb("calf", "foot", grow, 0.0, down - 1, (0, hem)), 6, grain, 3), cloth, 2.0)


def down_the_side(o, finish, grow, wide=1.2, end=0.9):
    for bone, a, b, last in (("thigh_l", "thigh", "calf", 1.0), ("calf_l", "calf", "foot", end)):
        o.on(bone).add(both(o.limb(a, b, grow, 0.02, last), lambda p, a=a: np.maximum(np.abs(p[:, 1] - o.j[a][1]) - wide, o.j[a][0] - p[:, 0])), finish)


def early(o):
    legs(o, Finish("2A2E3A", 0.8, second="14161E"), 1.8, belt=LEATHER)
    x, y = o.j["calf"][0], o.j["calf"][1] - 9
    for z, long in ((40, 14), (30, 19), (20, 14)):
        o.on("calf_l").add(rod((x, y, z), (x, y - long, z + 1), 1.0, 0.2), lit("BFD8FF", 0.6))
    o.on("thigh_l").add(both(o.limb("thigh", "calf", 2.6, 0.18, 0.34), lambda p: np.maximum(np.abs(p[:, 0] - o.j["thigh"][0]) - 4, o.j["thigh"][1] - p[:, 1])), PAPER)


def leggings(o):
    shiny = Finish("8E2AA8", 0.5, second="4A1060", grain=6)
    legs(o, shiny, 1.2, 1.97, hem=0, grain=0.1)
    A, B = o.j["thigh"], o.j["calf"]
    o.on("thigh_l").add(ball(A + (B - A) * 0.42, (o.r["thigh"][1] + 3.4, o.r["thigh"][1] + 3.8, 17)), shiny, 4)
    A, B = o.j["calf"], o.j["foot"]
    o.on("calf_l").add(ball(A + (B - A) * 0.3 + V(0, -2.5, 0), (o.r["calf"][1] + 2.0, o.r["calf"][1] + 1.8, 10)), shiny, 4)
    down_the_side(o, Finish("40FFC0", 0.4, glow=0.4), 4.6)


def pockets(o):
    khaki, flap = Finish("8A7E54", 0.95, second="5A5030"), Finish("766A42", 0.95, second="4A4026")
    legs(o, khaki, 2.6, belt=LEATHER)
    for bone, a, b, spots in (("thigh_l", "thigh", "calf", (0.22, 0.5, 0.8)), ("calf_l", "calf", "foot", (0.2, 0.5))):
        A, B, s = o.j[a], o.j[b], o.on(bone)
        for t in spots:
            at, r = A + (B - A) * t, np.interp(t, [0, 0.45, 1], o.r[a]) + 2.6
            s.add(box(at + V(0, r, 0), (4.0, 2.2, 4.0), soft=0.9), flap)
            s.add(box(at + V(0, r + 2.2, 2.4), (4.3, 0.7, 1.4)), khaki)
            if a == "thigh":
                s.add(box(at + V(r, 0, 0), (2.2, 4.0, 4.0), soft=0.9), flap)
                s.add(box(at + V(r + 2.2, 0, 2.4), (0.7, 4.3, 1.4)), khaki)
    at = o.j["thigh"] + (o.j["calf"] - o.j["thigh"]) * 0.22 + V(1, o.r["thigh"][0] + 3.4, 4)
    o.on("thigh_l").add(rod(at, at + V(0.6, 0, 7), 1.0), RED)


def joggers(o):
    legs(o, GREY, 2.6, 1.9, belt=WHITE)
    o.on("calf_l").add(o.limb("calf", "foot", 3.8, 0.82, 0.92), GREY)
    down_the_side(o, WHITE, 3.5, 1.5, 0.8)
    for x in (-1, 1):
        o.on("pelvis").add(rod((x * 1.5, 16, 102), (x * 2.4, 18, 91), 0.8), WHITE)


def cords(o):
    legs(o, Finish("8E5A2A", 0.95, second="5E3614"), 2.4, belt=LEATHER, hem=1.6)
    pale = Finish("B87A3E", 0.95, second="8E5A2A")
    for bone, a, b, last in (("thigh_l", "thigh", "calf", 1.0), ("calf_l", "calf", "foot", 0.93)):
        A = o.j[a]
        lines = lambda p, A=A: (np.abs((np.arctan2(p[:, 1] - A[1], p[:, 0] - A[0]) * 7 / np.pi) % 1 - 0.5) - 0.25) * 4
        o.on(bone).add(both(o.limb(a, b, 3.1, 0.02, last, (0, 1.6 if a == "calf" else 0)), lines), pale)


def pads(o):
    c = o.on("calf_l")
    j = o.j["calf"]
    front = lambda p: j[1] + 1 - p[:, 1]
    c.add(both(o.limb("calf", "foot", 5.0, 0.12, 0.82, (0.6, -0.6)), front, 1.0), WHITE)
    for k in (-4, 0, 4):
        c.add(both(o.limb("calf", "foot", 6.0, 0.24, 0.64), lambda p, k=k: np.maximum(front(p), np.abs(p[:, 0] - j[0] - 1 - k) - 1.0)), Finish("CFCABC", 0.8, second="A8A294"))
    for t in (0.2, 0.74):
        c.add(o.limb("calf", "foot", 5.6, t - 0.04, t + 0.04), GREEN)
    c.add(both(o.limb("calf", "foot", 5.7, 0.36, 0.6), lambda p: np.maximum(front(p), np.hypot(p[:, 0] - j[0] - 3, p[:, 2] - 30) - 4.4)), Finish("5E4028", 1.0))


def slept_in(o):
    legs(o, Finish("5E6A5A", 1.0, second="38423A", grain=6, amount=0.8), 2.4, belt=LEATHER, grain=1.0)
    for bone, a, b, t, r, m in (("thigh_l", "thigh", "calf", 0.4, 4.4, Finish("7E4A1E", 0.6)), ("calf_l", "calf", "foot", 0.3, 3.4, RED)):
        at = o.j[a] + (o.j[b] - o.j[a]) * t
        o.on(bone).add(both(o.limb(a, b, 3.2, 0.0, 1.0), lambda p, at=at, r=r: np.maximum(np.hypot(p[:, 0] - at[0], p[:, 2] - at[2]) - r, at[1] - p[:, 1])), m)


def beach_shorts(o):
    legs(o, Finish("F0843A", 0.8, second="38A0C8", grain=7, amount=0.8), 3.2, 0.72, belt=WHITE, hem=3.0)
    for x in (-1, 1):
        o.on("pelvis").add(rod((x * 1.5, 17, 102), (x * 2.8, 19, 92), 0.8), WHITE)
    at = o.j["thigh"] + (o.j["calf"] - o.j["thigh"]) * 0.55
    for x, y, z in ((3, 14, 4), (12, 5, -3), (11, -7, 6), (-4, 13, -5)):
        o.on("thigh_l").add(ball(at + V(x, y, z), 1.5), lit("E8F4FF", 0.4))


# ---- Feet ------------------------------------------------------------------------------------------

def shoes(o, name, thick, x=9.0, size=1.17, low=None, turned=8.0):
    """The left one of a pair out of stuff.py, on the foot. Anything above low is left off: that is the calf's job."""
    a, b = o.j["foot"], o.j["ball"]
    at = V((a[0] + b[0]) / 2 + 0.3, a[1] + 7.6, (12.6 + thick) * size)
    for f, m, blend in borrow(name):
        mine = lambda p, f=f: np.maximum(f(p), 0.5 - p[:, 0])
        g = moved(lambda p, mine=mine: mine(p + V(x, 0, 0)), at, turn((0, 0, 1), -turned), size)
        if low is not None:
            g = both(g, lambda p: p[:, 2] - low)
        o.on("foot_l").add(g, m, blend)


def shafts(o, finish, trim, start, grow=2.6):
    c = o.on("calf_l")
    c.add(o.limb("calf", "foot", grow, start, 1.0, (0.8, 0)), finish)
    c.add(o.limb("calf", "foot", grow + 1.4, start - 0.01, start + 0.09, (0.8, 0)), trim)


def welly(o):
    shoes(o, "WelliesOfNotMindingTheLava", 3.0, low=13)
    shafts(o, Finish("2E8E3E", 0.3, second="145020"), Finish("F0E040", 0.4), 0.14)


def trainer(o):
    shoes(o, "TrainersOfBeingLate", 3.4)


def slipper(o):
    shoes(o, "SteelToeSlippers", 2.0)


def clog(o):
    shoes(o, "ClogsOfStubbornness", 4.0)


def flip_flop(o):
    shoes(o, "FlipFlopsOfQuestionableSpeed", 1.4, size=1.15)
    # A foot to go in it.
    a, b, skin = o.j["foot"], o.j["ball"], SKINS[o.sex]
    f = o.on("foot_l")
    f.add(ball((a[0], a[1], 9), (4.9, 6.0, 6.4)), skin)
    f.add(ball((b[0] - 0.2, b[1] - 1.5, 6.4), (5.4, 9.4, 3.0)), skin, 3.0)
    for k in range(5):
        f.add(ball((b[0] - 4.4 + k * 2.1, b[1] + 8.4 - 0.9 * k - 0.35 * k * (k - 2), 5.2), (1.5 - 0.1 * k, 2.4, 1.6)), skin, 0.6)
    c = o.on("calf_l")
    c.add(o.limb("calf", "foot", 0.7, 0.0, 1.0), skin)


def stomper(o):
    hide = Finish("3A3A42", 0.45, 0.2, second="1C1C22", grain=8)
    shoes(o, "BigStompyBoots", 5.8, x=10.0, low=17)
    shafts(o, hide, LEATHER, 0.30, 3.0)
    for t in (0.5, 0.66, 0.82):
        o.on("calf_l").add(o.limb("calf", "foot", 3.9, t - 0.03, t + 0.03), STEEL)


def left_shoe(o):
    shoes(o, "TwoLeftShoes", 4.2, turned=-6.0)


def carrier(o):
    shoes(o, "CarrierBagsTiedAtTheAnkle", 4.6, x=10.0, size=1.25, low=22)
    bag = Finish("F2F1EC", 0.35, second="CFCDC4", grain=9)
    o.on("calf_l").add(chiselled(o.limb("calf", "foot", 2.6, 0.52, 0.86, (4.0, 0)), 6, 1.4, 5), bag)
    o.on("calf_l").add(o.limb("calf", "foot", 2.8, 0.76, 0.83), STRING)


# ---- Necks -----------------------------------------------------------------------------------------

def round_neck(name, size=0.55, cord=STRING):
    def make(o):
        c = o.on("spine_05")
        # Far enough out to hang in front of a thick coat.
        y, z = (24.0, 136.0) if o.sex == "Male" else (24.5, 137.0)
        whole = name == "MedalForTakingPart"
        for f, m, blend in borrow(name, () if whole else (0,)):
            c.add(moved(f, (0, y, z), turn((1, 0, 0), 4), size), m, blend)
        if whole:
            for x, m in ((-1, BLUE), (1, RED)):
                c.add(path(curve([(x * 5, y - 0.6, z + 13), (x * 11, 14, 152), (x * 11, 2, 156), (0.0, -11, 157)], 9), [1.8] * 9), m)
        else:
            c.add(path(curve([(0, y, z + 1), (-6, y - 5, z + 9), (-11, 11, 152), (-11, 1, 156), (0, -11, 157), (11, 1, 156), (11, 11, 152), (6, y - 5, z + 9), (0, y, z + 1)], 27), [1.0] * 27), cord)
    return make


CLOTHES = {
    "BigCoat": coat, "CardiganOfPersonalSpace": cardigan, "JumperOfNansApproval": jumper, "TShirtFromAGymYouNeverWentTo": gym,
    "CardboardBoxThisWayUp": cardboard, "VestOfVisibleEffort": hi_vis, "JustAVest": vest, "PotatoSack": sack, "ApronOfPreviousMeals": pinny,
    "GlovesOfDiggingYourselfDeeper": diggers, "GlovesOfFirmHandshakes": handshake, "OvenGlovesOfHandlingIt": oven,
    "WashingUpGlovesOfGrip": rubber_gloves, "FingerlessGlovesOfFiddling": fingerless, "OneGlove": single, "SocksWornOnTheHands": socks,
    "BracesButTheTrouserKind": trouser_braces, "SweatbandsOfUnearnedConfidence": towelling, "TwoWatchesOfBeingOnTime": watches,
    "ArmBandsOfStayingAfloat": floats, "ToiletRollTubes": tubes,
    "TrousersOfLeavingEarly": early, "LeggingsOfNeverSkippingLegDay": leggings, "TrousersWithFarTooManyPockets": pockets,
    "JoggersOfRunningForTheBus": joggers, "CorduroysOfSoundingClever": cords, "ShinPadsOfGettingKicked": pads,
    "YesterdaysTrousers": slept_in, "ShortsInThisWeather": beach_shorts,
    "WelliesOfNotMindingTheLava": welly, "TrainersOfBeingLate": trainer, "SteelToeSlippers": slipper, "ClogsOfStubbornness": clog,
    "FlipFlopsOfQuestionableSpeed": flip_flop, "BigStompyBoots": stomper, "TwoLeftShoes": left_shoe, "CarrierBagsTiedAtTheAnkle": carrier,
    "LoyaltyCardOnAString": round_neck("LoyaltyCardOnAString"), "ThirdEnergyDrinkOnAChain": round_neck("ThirdEnergyDrinkOnAChain", 0.6, STEEL),
    "AmuletOfHavingEatenBreakfast": round_neck("AmuletOfHavingEatenBreakfast"), "LibraryCardOnAString": round_neck("LibraryCardOnAString"),
    "MedalForTakingPart": round_neck("MedalForTakingPart"), "LanyardOfMildAuthority": round_neck("LanyardOfMildAuthority", 0.55, BLUE)}

# The second hundred: see the end of stuff.py.
import worn_more  # noqa: E402

HATS.update(stuff.stuff_held.HATS)
CLOTHES.update({name: round_neck(name, *how) for name, how in stuff.stuff_held.NECKS.items()})
CLOTHES.update(worn_more.CLOTHES)

NAMES = [*HATS, *CLOTHES]
ONE_SIDED = ("OneGlove",)
BUDGET = {"spine_05": 1900, "spine_03": 600, "pelvis": 1200, "foot_l": 1200, "hand_l": 650}


def pieces(name, sex):
    o = Outfit(sex)
    o.curves = name not in ("VestOfVisibleEffort", "CardboardBoxThisWayUp", "ApronOfPreviousMeals")
    CLOTHES[name](o)
    out = {}
    for bone, s in o.pieces.items():
        low, high = bounds(s, bone, o.j)
        if bone == "foot_l":
            out[bone] = s.carve(low, high, 0.75, BUDGET[bone], weather=0.45)
        else:
            out[bone] = s.mesh(low, high, 0.9 if bone in ("spine_05", "spine_03", "pelvis") else 0.75, BUDGET.get(bone, 700), weather=0.45)
        if bone.endswith("_l") and name not in ONE_SIDED:
            m = out[bone]
            v, n = m.v.copy(), m.n.copy()
            if name == "TwoLeftShoes":
                v[:, 0] -= o.j["foot"][0] + o.j["ball"][0]  # not a mirror: two left ones
                out[bone[:-2] + "_r"] = Mesh(v, n, m.look.copy(), m.f.copy())
            else:
                v[:, 0] *= -1
                n[:, 0] *= -1
                out[bone[:-2] + "_r"] = Mesh(v, n, m.look.copy(), m.f[:, ::-1].copy())
    return out


def make(name):
    """Makes and saves every piece of one thing."""
    if name in HATS:
        hat(name).save("Worn_" + name + "_head")
        return
    for sex in SEXES:
        for bone, mesh in pieces(name, sex).items():
            mesh.save("Worn_" + name + "_" + sex + "_" + bone)


def make_bare(name):
    sex, job = name.split("_")
    bare(sex, job).save(name + "_Bare")
