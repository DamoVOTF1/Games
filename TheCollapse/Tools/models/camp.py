"""The rest area: a fire, bedrolls, a table of things that fell off the back of a minecart, and who is selling them."""
from den import *

STONE = Finish("7C746A", 0.9, second="3E3830", grain=9, amount=0.8)
EMBER = Finish("FF7A1E", 0.5, glow=1.0, second="FFC040", grain=5, amount=0.9)
CHAR = Finish("1E1612", 0.95, second="0A0706", grain=4)
CLOTH_RED = Finish("A8362A", 0.95, second="6E1C16", grain=10)
CLOTH_CREAM = Finish("E2D6B8", 0.95, second="A89A78", grain=10)
BULB = Finish("FFD890", 0.3, glow=1.0, amount=0)


def fire():
    s = Sculpt()
    rng = np.random.default_rng(4)
    for k in range(11):
        a = k * 2 * np.pi / 11
        r = rng.uniform(8, 11)
        s.add(chiselled(ball((44 * np.cos(a), 44 * np.sin(a), 6), (r, r * 0.9, r * 0.8)), 8, 1.6, k), STONE)
    s.add(rough(ball((0, 0, 0), (34, 34, 7)), 7, 2.0, 2), CHAR)
    s.add(rough(ball((0, 0, 3), (22, 22, 8)), 5, 2.4, 3), EMBER)
    for k in range(5):
        a = k * 2 * np.pi / 5 + 0.3
        s.add(rough(path([(33 * np.cos(a), 33 * np.sin(a), 5), (5 * np.cos(a), 5 * np.sin(a), 27)], [6.0, 4.6]), 6, 1.0, k), WOOD if k % 2 else DARKWOOD)
        s.add(ball((6 * np.cos(a), 6 * np.sin(a), 27), 5.2), CHAR)
    # Somebody has the kettle on.
    for a in (0.6, 2.7, 4.8):
        s.add(rod((40 * np.cos(a), 40 * np.sin(a), 0), (0, 0, 92), 1.6, 1.2), BLACK)
    s.add(rod((0, 0, 90), (0, 0, 66), 0.7), IRON)
    s.add(ball((0, 0, 54), (11.5, 11.5, 9.5)), BLACK)
    s.add(disc((0, 0, 46), 10.5, 2, soft=1), BLACK)
    s.add(path([(9, 0, 54), (17, 0, 58), (20, 0, 63)], [2.8, 2.0, 1.6]), BLACK)
    s.add(ring((0, 0, 62), 9.0, 1.0, axis=1), IRON)
    s.add(ball((0, 0, 64), 2.0), GOLD)
    return s.mesh((-58, -58, -4), (58, 58, 96), 1.25, 7000)


def table():
    s = Sculpt()
    top = 60
    s.add(box((0, 0, top - 2), (142, 34, 2.4), soft=1), WOOD)
    for x in (-126, -42, 42, 126):
        for y in (-1, 1):
            s.add(rod((x + 12, y * 27, 0), (x - 12, y * 27, top - 4), 2.0), DARKWOOD)
            s.add(rod((x - 12, y * 27, 0), (x + 12, y * 27, top - 4), 2.0), DARKWOOD)
    # A checked cloth hanging down the front.
    drape = lambda p: np.maximum(np.maximum(np.abs(p[:, 0]) - 134, np.abs(p[:, 1] - 2) - 35.6), np.maximum(p[:, 2] - top - 1.6, top - 1.0 - 17 - 2.2 * np.sin(p[:, 0] * 0.11) - p[:, 2])) * 0.9
    hollow = box((0, 0, top - 20), (150, 33.6, 18))
    s.add(cut(drape, hollow), CLOTH_CREAM)
    check = lambda p: 5.6 - np.abs((p[:, 0] / 11) % 2 - 1) * 11 + 0 * p[:, 0]
    s.add(both(cut(lambda p: drape(p) - 0.5, lambda p: hollow(p) + 0.6), check), CLOTH_RED)
    # Boxes underneath, and a cash tin on the end.
    s.add(box((-92, -4, 14), (24, 20, 14), turn((0, 0, 1), 8), soft=0.8), CARDBOARD)
    s.add(box((-30, 2, 12), (20, 17, 12), turn((0, 0, 1), -12), soft=0.8), CARDBOARD)
    s.add(box((34, -2, 15), (26, 19, 15), turn((0, 0, 1), 4), soft=0.8), WOOD)
    s.add(box((90, 0, 13), (22, 20, 13), turn((0, 0, 1), -7), soft=0.8), CARDBOARD)
    s.add(box((128, 6, top + 6), (11, 8, 5.4), soft=1.2), Finish("3A6E4A", 0.4, 0.6, second="1C3A26", grain=6))
    s.add(ring((128, 6, top + 12), 4, 0.9, axis=1), IRON)
    # Two poles with a string of lights between them.
    for x in (-1, 1):
        s.add(rough(rod((x * 146, -24, 0), (x * 146, -24, 176), 3.2, 2.6), 9, 0.6, 3), WOOD)
        s.add(ball((x * 146, -24, 178), 4.2), GOLD)
    dip = lambda x: 142 + 30 * (x / 146) ** 2
    xs = np.linspace(-146, 146, 15)
    for i in range(14):
        s.add(rod((xs[i], -24, dip(xs[i])), (xs[i + 1], -24, dip(xs[i + 1])), 0.9), BLACK)
    for i in range(1, 14, 2):
        s.add(ball((xs[i], -24, dip(xs[i]) - 6), (3.8, 3.8, 5.0)), BULB)
        s.add(rod((xs[i], -24, dip(xs[i])), (xs[i], -24, dip(xs[i]) - 3), 2.0), GOLD)
    return s.mesh((-154, -42, -2), (154, 42, 186), 1.9, 11000)


def bedroll():
    s = Sculpt()
    s.add(rough(box((0, 0, 4), (34, 82, 4), soft=3.5), 14, 1.4, 2), Finish("5C6A48", 1.0, second="2E3822", grain=9))
    s.add(rough(box((3, -22, 9), (33, 54, 4.5), soft=4), 16, 2.2, 5), Finish("8A4A2A", 1.0, second="4A2412", grain=9))
    s.add(rough(box((3, 26, 11.5), (33, 8, 4.0), soft=3.5), 10, 1.2, 6), Finish("C8B48A", 1.0, second="8A7650", grain=6))
    s.add(rough(box((0, 60, 11), (24, 14, 7), soft=6), 12, 1.4, 7), Finish("D8D0BC", 1.0, second="9A9078", grain=7))
    return s.mesh((-42, -90, -2), (42, 90, 24), 1.5, 2600)


def keeper(sex):
    """Up at five every Sunday."""
    o = Outfit(sex)
    ginger = Finish("A85A28", 0.85, second="5E2A0E", grain=3, amount=0.9)
    knit = Finish("2E5A66", 1.0, second="16303A", grain=3)
    gilet = Finish("5E6A2C", 0.85, second="343C16", grain=9)
    jumper = Finish("B89468", 1.0, second="7A5C38", grain=3)
    h = o.on("head")
    face(h, sex, Finish("D8967A", 0.6, second="A85C46", grain=6, amount=0.6))
    beard(h, ginger, 13)
    h.add(both(ball((0, 0.4, 170.5), (12.4, 14.4, 15.4)), lambda p: 171.5 - p[:, 2]), knit)
    for z in (172.5, 175.5):
        h.add(ring((0, 0.4, z), 12.4, 2.0, squash=(1, 1.16)), knit)
    h.add(rough(ball((0, 0, 188), 5.4), 2, 1.0, 3), CLOTH_CREAM)
    c = o.on("spine_05")
    c.add(trunk(sex, 1.8, 118, 153, grain=0.4), jumper)
    front = lambda p: np.maximum(np.abs(p[:, 0]) - 4.5, -p[:, 1])
    puffy = lambda p: trunk(sex, 4.8, 110, 151)(p) + 1.5 * (np.abs(((p[:, 2] - 110) / 7.5) % 1 - 0.5) * 2) ** 3
    c.add(cut(puffy, front), gilet)
    c.add(ring((0, 0.5, 152), 10.8, 3.2, squash=(1.05, 1)), gilet)
    s = o.on("spine_03")
    s.add(trunk(sex, 1.6, 100, 122, grain=0.4), jumper)
    s.add(ball((0, 7.0, 110), (15.5, 14.0, 12)), jumper, 4)
    p = o.on("pelvis")
    p.add(trunk(sex, 1.8, 84, 104), Finish("3A4456", 0.95, second="1E2634", grain=7))
    p.add(trunk(sex, 3.4, 99, 104), LEATHER)
    p.add(box((0, 20, 97), (13, 4.0, 7), soft=2.5), LEATHER)  # the money belt
    for x in (-6, 0, 6):
        p.add(ball((x, 24, 98), 1.5), GOLD)
    arms(o, jumper, Finish("4A3A2C", 0.95, second="2A1E16", grain=3), LEATHER, 2.4)
    for bone, a, b in (("thigh_l", "thigh", "calf"), ("calf_l", "calf", "foot")):
        o.on(bone).add(rough(o.limb(a, b, 2.0, 0.0, 1.0), 7, 0.6, 3), Finish("3A4456", 0.95, second="1E2634", grain=7))
    boots(o, Finish("5E4226", 0.8, second="2C1C0E", grain=5), LEATHER)
    return o


def smith(sex):
    """Dave. He will be with you in a minute. He was out last night."""
    o = Outfit(sex)
    j = o.j
    skin = Finish("DE9474", 0.55, second="B8604A", grain=7, amount=0.6)
    dark = Finish("3A2C26", 0.9, second="1A1210", grain=2.4, amount=0.8)
    shirt = Finish("9A4434", 0.95, second="5E241C", grain=8)
    vest_ = Finish("E6DFCC", 0.95, second="A89C80", grain=10, amount=0.7)
    hide = Finish("7A4A28", 0.7, second="3A2010", grain=9, amount=0.8)
    edge = Finish("B07840", 0.7, second="6E4420", grain=5)
    soot = Finish("17110E", 0.95, second="2E211A", grain=3)
    jeans = Finish("3E424C", 0.95, second="22252C", grain=7)
    h = o.on("head")
    face(h, sex, skin)
    h.add(ball((0, 5, 156.5), (10.6, 9.6, 7.6)), skin, 3)
    h.add(ball((0, -3, 154), (11.5, 10.5, 8)), skin, 4)
    h.add(ball((0, 1.0, 172.5), (10.8, 13.0, 11.8)), skin, 2)
    h.add(ball((0, 17.6, 163.8), (3.3, 2.7, 2.9)), Finish("E0604C", 0.5, second="C04438", grain=3), 0.8)
    # Eyes at half past three, and what is under them.
    for x, low in ((-1, 0.2), (1, -0.9)):
        h.add(both(ball((x * 4.1, 13.9, 168.4), (3.3, 2.7, 2.9)), lambda p, low=low: 168.6 + low - p[:, 2]), Finish("C87860", 0.6, amount=0))
        h.add(ball((x * 4.4, 13.6, 164.8), (3.2, 1.9, 1.6)), Finish("8A5468", 0.7, amount=0.2), 0.4)
        h.add(path([(x * 1.8, 15.4, 172.4), (x * 7.6, 13.0, 171.6 + x * 0.8)], [1.6, 1.1]), dark)
        h.add(rough(path([(x * 0.6, 18.2, 160.6), (x * 5.6, 16.6, 158.6), (x * 8.0, 14.0, 153)], [2.3, 2.3, 1.2]), 2, 0.5, 4), dark)
        # What hair there is goes round the sides.
        h.add(rough(ball((x * 9.4, -4.5, 167.5), (2.8, 7.4, 5.6)), 2.4, 0.7, 5), dark)
    h.add(rough(both(ball((0, -8.6, 166), (10.2, 5.6, 8)), lambda p: p[:, 2] - 172.5), 2.4, 0.7, 6), dark)
    # Goggles, where they are no use to anybody.
    up = turn((1, 0, 0), 38)
    h.add(moved(ring((0, 0, 0), 11.7, 1.5, squash=(1, 1.18)), (0, 0.6, 175.4), turn((1, 0, 0), 12)), LEATHER)
    for x in (-1, 1):
        at = (x * 5.5, 12.4, 179.0)
        h.add(moved(disc((0, 0, 0), 5.4, 2.8, axis=1, soft=0.7), at, up), GOLD)
        h.add(moved(disc((0, 2.6, 0), 4.0, 0.9, axis=1, soft=0.4), at, up), Finish("2EA06A", 0.12, glow=0.25, second="0E4A34", grain=5))
    h.add(moved(rod((-2, 0.6, 0), (2, 0.6, 0), 1.4), (0, 12.6, 179.0), up), LEATHER)
    # A pencil, for the quote.
    a, b = V(13.2, -9.5, 171.5), V(12.6, 13.5, 174.8)
    way = (b - a) / np.linalg.norm(b - a)
    h.add(rod(a, b, 1.35), Finish("FFC420", 0.5, glow=0.08, amount=0))
    h.add(rod(a - way * 3.2, a, 1.5), Finish("F07A8A", 0.8, amount=0))
    h.add(rod(b, b + way * 3.6, 1.35, 0.3), Finish("E8C898", 0.8, amount=0))
    h.add(ball(b + way * 3.6, 0.7), DARK)

    c, m, p = o.on("spine_05"), o.on("spine_03"), o.on("pelvis")
    c.add(rod((0, -2, 144), (0, 1, 158), 10.4, 9.4), skin)
    chest = melt(trunk(sex, 4.6, 118, 152), ball((0, -2, 140), (26, 17, 12)), 4)
    c.add(rough(chest, 7, 0.6, 2), shirt)
    c.add(both(lambda q: chest(q) - 0.7, lambda q: np.maximum(np.abs(q[:, 0]) - 0.52 * (q[:, 2] - 126), -q[:, 1])), vest_)
    belly = melt(trunk(sex, 4.6, 99, 122), ball((0, 8.0, 109), (18.5, 16.5, 14)), 5)
    m.add(rough(both(belly, lambda q: np.maximum(98 - q[:, 2], q[:, 2] - 123)), 7, 0.6, 3), shirt)
    # The apron, and a few things that landed on it.
    bib = lambda q: np.maximum(np.abs(q[:, 0]) - np.interp(q[:, 2], [100, 128, 143], [19, 15, 9.5]), np.maximum(q[:, 2] - 143, 2 - q[:, 1]))
    c.add(both(lambda q: chest(q) - 2.2, bib), hide)
    c.add(both(lambda q: chest(q) - 2.7, lambda q: np.maximum(bib(q), 140.4 - q[:, 2])), edge)
    m.add(both(both(lambda q: belly(q) - 2.2, lambda q: np.maximum(98 - q[:, 2], q[:, 2] - 123)), bib), hide)
    for x in (-1, 1):
        c.add(path(curve([(x * 8.4, 18.6, 141), (x * 9.6, 14.5, 150), (x * 10, 2, 156), (x * 8, -13, 151), (0, -21.5, 134), (-x * 6, -20.5, 124)], 16), [1.9] * 16), hide)
        c.add(ball((x * 8.4, 20.4, 140), 1.9), GOLD)
    # It is split to the belt, and each half goes with its own leg.
    top_ = both(trunk(sex, 7.0, 82, 104, flare=2.0), lambda q: np.maximum(np.abs(q[:, 0]) - 20, 1 - q[:, 1]))
    p.add(trunk(sex, 3.0, 82, 104), jeans)
    p.add(top_, hide)
    l = o.on("thigh_l")
    l.add(rough(o.limb("thigh", "calf", 2.6, 0.0, 1.0), 7, 0.6, 3), jeans)
    half = both(o.limb("thigh", "calf", 6.6, 0.0, 0.86, (0, 1.6)), lambda q: np.maximum(j["thigh"][1] + 1.5 - q[:, 1], 1.0 - q[:, 0]))
    l.add(half, hide)
    l.add(both(lambda q: half(q) - 0.5, lambda q: q[:, 2] - 60 - 1.4 * np.sin(q[:, 0])), soot)
    for x, z, r in ((15, 70, 4.2), (7, 80, 3.0)):
        l.add(both(lambda q: half(q) - 0.6, lambda q, x=x, z=z, r=r: rough(lambda w: np.hypot(w[:, 0] - x, w[:, 2] - z) - r, 3, 1.2, 5)(q)), soot)
    for s_, f_, x, z, r in ((c, chest, 6, 129, 3.6), (m, belly, -8, 114, 4.4)):
        s_.add(both(lambda q, f_=f_: f_(q) - 2.8, lambda q, x=x, z=z, r=r: np.maximum(rough(lambda w: np.hypot(w[:, 0] - x, w[:, 2] - z) - r, 3, 1.2, 7)(q), -q[:, 1])), soot)
    p.add(trunk(sex, 8.2, 99, 103.5), LEATHER)
    p.add(ring((0, -19.5, 101), 3.4, 1.1, axis=1), IRON)
    # A rag that used to be a different colour, and a pair of tongs.
    p.add(rough(path([(-22, 9, 101), (-24.5, 10.5, 92), (-23.5, 11, 80)], [3.4, 4.2, 2.6]), 4, 1.0, 6), Finish("4E6E86", 0.95, second="1E2226", grain=5, amount=0.9))
    for k in (-1, 1):
        p.add(path([(23.6, 3 + 2.6 * k, 106), (24.6, 3 + 1.0 * k, 92), (24.6, 3 - 2.4 * k, 80), (24.6, 3 - 0.8 * k, 72)], [1.3, 1.5, 1.4, 1.1]), IRON)

    u = o.on("upperarm_l")
    u.add(rough(melt(ball(j["upperarm"] + V(1, 0, 0), (13.4, 12.6, 12)), o.limb("upperarm", "lowerarm", 4.4, 0.0, 0.72), 4), 6, 0.6, 2), shirt)
    u.add(rough(o.limb("upperarm", "lowerarm", 6.2, 0.58, 0.80), 3, 0.7, 5), Finish("B85A46", 0.95, second="7A3226", grain=4))
    u.add(o.limb("upperarm", "lowerarm", 3.0, 0.7, 1.0), skin)
    w = o.on("lowerarm_l")
    w.add(melt(o.limb("lowerarm", "hand", 3.6, 0.0, 0.98), ball(j["lowerarm"], 9.4), 3), skin)
    w.add(o.limb("lowerarm", "hand", 5.0, 0.68, 0.95), LEATHER)
    w.add(o.limb("lowerarm", "hand", 5.6, 0.79, 0.84), GOLD)
    o.on("calf_l").add(rough(o.limb("calf", "foot", 2.4, 0.0, 1.0), 7, 0.6, 3), jeans)
    boots(o, Finish("4A3020", 0.7, second="20120A", grain=5), LEATHER)
    f, b = o.on("foot_l"), j["ball"]
    f.add(ball((b[0] - 0.4, b[1] + 3.5, 5.0), (8.0, 8.0, 6.0)), IRON)  # his toes have had enough
    # Lenses, scorch marks and straps want clean edges.
    for bone in ("head", "spine_05", "spine_03", "pelvis", "thigh_l", "lowerarm_l"):
        s = o.pieces[bone]
        s.mesh = lambda low, high, step, triangles, crease=38.0, weather=0.35, s=s: s.carve(low, high, step * 0.9, triangles, crease, weather)
    return o


def lump_hammer():
    s = Sculpt()
    s.add(rough(path([(0, 0, -22), (0, 0, 6), (0, 0, 40)], [3.3, 2.7, 2.9]), 8, 0.4, 2), WOOD)
    s.add(box((0, 0, 42), (15, 7.4, 7.4), soft=1.8), IRON)
    for x in (-1, 1):
        s.add(disc((x * 15, 0, 42), 8.4, 2.6, axis=0, soft=1.0), STEEL)
    s.add(box((0, 0, 50), (3.4, 2.4, 1.6), soft=0.5), WOOD)
    grip(s, -18, 4, 2.7, LEATHER)
    return s, (-22, -12, -28), (22, 12, 56)


# ---- What he works at --------------------------------------------------------------------------------------------

HOT = Finish("FF5A12", 0.4, glow=1.0, second="FFC050", grain=6, amount=0.9)
COAL = Finish("FF4208", 0.4, glow=0.9, second="FF9A28", grain=5, amount=0.8)


def anvil():
    """Sixty wide, seventy high, and nobody has ever got it up the stairs on their own."""
    s = Sculpt()
    bark, sawn = Finish("5A3A22", 0.95, second="24140A", grain=5, amount=0.9), Finish("C89A62", 0.9, second="8E6234", grain=4)
    steel = Finish("6E7680", 0.35, 0.8, second="3A3E46", grain=8, amount=0.7)
    bright = Finish("D8E0E8", 0.22, 0.85, second="98A2AE", grain=9, amount=0.5)

    def log(p):
        a = np.arctan2(p[:, 1], p[:, 0])
        r = 25.5 + 1.5 * np.cos(3 * a + 1) + 0.5 * np.cos(11 * a) + 5.5 * np.clip(1 - p[:, 2] / 14, 0, 1) ** 2 * (0.6 + 0.4 * np.cos(5 * a))
        return np.maximum(np.hypot(p[:, 0], p[:, 1]) - r, np.maximum(p[:, 2] - 40, -p[:, 2])) * 0.85
    s.add(log, bark)
    s.add(disc((0, 0, 40), 23.4, 0.9), sawn)
    for r in (20, 23):
        s.add(ring((0, 0, 40.8), r, 0.45), bark)
    for z in (11, 31):
        s.add(disc((0, 0, z), 27.6 if z > 20 else 28.6, 2.2, soft=0.6), IRON)
    # Foot, waist, body, and the horn off to one side.
    s.add(box((0, 0, 43.4), (19, 12, 3), soft=1), steel)
    s.add(lambda p: np.maximum(np.maximum(np.abs(p[:, 0]) - 10 - 0.09 * (p[:, 2] - 51) ** 2, np.abs(p[:, 1]) - 7.2 - 0.04 * (p[:, 2] - 51) ** 2), np.abs(p[:, 2] - 51) - 8) * 0.6, steel)
    s.add(box((3, 0, 63.4), (20, 9.4, 5.4), soft=0.8), steel)
    s.add(box((4, 0, 69.2), (19.6, 9.8, 1.4), soft=0.5), bright)
    s.add(path([(-15, 0, 64.6), (-25, 0, 65.6), (-35, 0, 68.6)], [7.0, 4.6, 1.2]), bright)
    s.add(box((19, 0, 70.5), (1.5, 1.5, 0.5)), BLACK)
    # Somebody's best spoon, straight out of the fire.
    s.add(path([(-6, -3, 71.8), (4, 0, 71.6), (12, 2.4, 71.6)], [1.7, 1.3, 1.4]), HOT)
    s.add(ball((-10, -4.2, 71.8), (6.0, 4.4, 1.9)), HOT)
    # The other hammer, leaning on the front.
    s.add(rod((14, 39, 2), (9.6, 24, 45), 2.3, 2.0), WOOD)
    lean = turn((1, 0, 0), 19)
    s.add(moved(box((0, 0, 0), (12.5, 5.6, 5.6), soft=1.4), (13.6, 37.6, 6.6), lean), IRON)
    for x in (-1, 1):
        s.add(moved(disc((x * 12, 0, 0), 6.4, 2.0, axis=0, soft=0.8), (13.6, 37.6, 6.6), lean), STEEL)
    return s.carve((-42, -36, -2), (36, 50, 78), 0.9, 2600)


def bricks(f, long=17.0, high=8.4, gap=0.9):
    """f as brickwork: the joints cut in, every other row half a brick along. Works on walls that face along X or Y."""
    def g(p):
        row = np.floor(p[:, 2] / high)
        up = (0.5 - np.abs(p[:, 2] / high - row - 0.5)) * high
        shift = np.where(row % 2 == 0, 0, long / 2)
        side = lambda v: (0.5 - np.abs(((v + shift) / long) % 1 - 0.5)) * long
        e = 0.6
        d = f(p)
        faces_x = np.abs(f(p + V(e, 0, 0)) - f(p - V(e, 0, 0))) > np.abs(f(p + V(0, e, 0)) - f(p - V(0, e, 0)))
        joint = np.minimum(up, np.where(faces_x, side(p[:, 1]), side(p[:, 0])))
        return np.maximum(d, gap - joint)
    return g


def forge():
    """Low, wide, open at the front, and going since Tuesday."""
    s = Sculpt()
    brick, mortar = Finish("9A4630", 0.95, second="4E2016", grain=11, amount=0.9), Finish("6E665C", 1.0, second="3E3832", grain=6)
    slab, black = Finish("8E857A", 0.9, second="4A443C", grain=9), Finish("2A2624", 0.95, second="0E0C0B", grain=6)
    copper = Finish("C0703A", 0.32, 0.8, second="5E2E18", grain=12, amount=0.8)
    pit = box((0, 9, 52), (39, 25, 18), soft=3)
    # An arch at the front, for the ash.
    arch = lambda p: np.maximum(np.minimum(np.hypot(p[:, 0], p[:, 2] - 17) - 14, np.maximum(np.abs(p[:, 0]) - 14, np.abs(p[:, 2] - 8) - 9)), 22 - p[:, 1])
    base = cut(box((0, 0, 19), (52, 38, 19.5)), arch)
    s.add(moved(base, scale=0.985), mortar)
    s.add(bricks(base), brick)
    s.add(both(box((0, 0, 14), (15, 35, 14)), lambda p: p[:, 1] - 26), black)
    s.add(rough(ball((0, 30, 1), (12, 7, 6)), 4, 1.4, 3), Finish("FF7A1E", 0.5, glow=0.7, second="4A1408", grain=4, amount=1.0))
    s.add(cut(box((0, 0, 42), (55, 41, 4.4), soft=1.4), pit), slab)
    s.add(both(box((0, 9, 35), (40, 26, 4)), lambda p: p[:, 2] - 40), black)
    # The coals, heaped, hottest in the middle.
    rng = np.random.default_rng(12)
    s.add(rough(ball((0, 9, 38), (36, 23, 17)), 9, 2.0, 4), COAL)
    for k in range(52):
        a, r = rng.uniform(0, 2 * np.pi), np.sqrt(rng.uniform(0.05, 1))
        x, y = 36 * r * np.cos(a), 9 + 23 * r * np.sin(a)
        z = 38 + 17 * np.sqrt(max(1 - r * r, 0)) + 1.0
        size = rng.uniform(3.4, 5.6)
        hot = rng.uniform() > 0.42 + 0.5 * r
        s.add(chiselled(ball((x, y, z), (size, size * 0.9, size * 0.8)), 5, 1.2, k), COAL if hot else black)
    # The back wall, the hood and the chimney keep to the back, so that the fire shows from above.
    wall = box((0, -31, 66), (44, 7.5, 24))
    s.add(moved(wall, (0, -0.5, 1), scale=0.985), mortar)
    s.add(bricks(wall), brick)
    hood = lambda p: np.maximum(np.maximum(np.abs(p[:, 0]) - np.interp(p[:, 2], [86, 91, 118], [48, 48, 15]), np.maximum(-41 - p[:, 1], p[:, 1] - np.interp(p[:, 2], [86, 91, 118], [-4, -4, -20]))), np.abs(p[:, 2] - 102) - 16) * 0.72
    s.add(cut(hood, box((0, -20, 86), (42, 14, 6))), copper)
    s.add(both(lambda p: hood(p) - 0.9, lambda p: np.abs(p[:, 2] - 88.6) - 2.6), GOLD)
    s.add(box((0, -30, 131), (13, 10.5, 15), soft=0.6), copper)
    s.add(box((0, -30, 145), (15.5, 13, 2.6), soft=0.8), GOLD)
    s.add(box((0, -30, 147.4), (10, 7.5, 1.0)), black)
    # Tongs and a poker, on the end where he can find them.
    s.add(rod((-53, 24, 34), (-57, 24, 34), 1.4), IRON)
    s.add(rod((-53, 8, 34), (-57, 8, 34), 1.4), IRON)
    for y in (22.6, 25.4):
        s.add(path([(-57, y, 35), (-57, 48 - y, 20), (-57, 24 + (y - 24) * 0.6, 8)], [1.4, 1.4, 1.2]), IRON)
    s.add(rod((-57, 8, 36), (-57, 8, 6), 1.3), IRON)
    s.add(ring((-57, 8, 37), 2.6, 1.0, axis=0), IRON)
    return s.carve((-60, -48, -2), (60, 46, 152), 1.5, 5200)


MONSTERS["Keeper"] = ("Male", keeper, ("3A4456", "D8967A"))
MONSTERS["Smith"] = ("Male", smith, ("3E424C", "D48A6C"))
WEAPONS["LumpHammer"] = lump_hammer
SCENERY.update({"Prop_Fire": fire, "Prop_Table": table, "Prop_Bedroll": bedroll, "Prop_Anvil": anvil, "Prop_Forge": forge})
