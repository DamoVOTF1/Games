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


MONSTERS["Keeper"] = ("Male", keeper, ("3A4456", "D8967A"))
SCENERY.update({"Prop_Fire": fire, "Prop_Table": table, "Prop_Bedroll": bedroll})
