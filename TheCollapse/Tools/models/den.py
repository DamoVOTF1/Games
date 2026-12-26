"""The Undead King, his children, and the room he has not left for some time."""
from monsters import *

DEADSKIN = Finish("8FA08A", 0.6, second="4E5E4C", grain=8, amount=0.6)
GOWN = Finish("7A1F2E", 0.95, second="3A0C18", grain=9)
GOWNSTRIPE = Finish("C08A3A", 0.9, second="7A5018", grain=5)
ERMINE = Finish("E8E0CC", 0.95, second="B8A888", grain=4, amount=0.6)
VEST = Finish("C9C1A2", 0.95, second="8A7A4C", grain=11, amount=0.8)
SHORTS = Finish("7E98B8", 0.95, second="4A5E7A", grain=4)
FLUFF = Finish("D88AA0", 1.0, second="8E4C62", grain=3, amount=0.8)
STUBBLE = Finish("3C4438", 0.9, second="1C221A", grain=2)
GRAVEEYE = Finish("B8FF9A", 0.3, glow=1.0, amount=0)
TIN = Finish("B8322A", 0.35, 0.7, second="D8D2C4", grain=5, amount=0.9)
CARDBOARD = Finish("A8804E", 0.95, second="6E4E2A", grain=9)


def king_head(h, sex):
    face(h, sex, DEADSKIN, eyes=GRAVEEYE)
    # Bags under the eyes, a jaw he has stopped shaving, and hair that has given up on top.
    for x in (-1, 1):
        h.add(ball((x * 4.2, 13.4, 165.4), (2.9, 1.7, 1.5)), Finish("5A5468", 0.8, amount=0.3), 0.6)
        h.add(path([(x * 1.6, 15.2, 171.8), (x * 7.6, 12.4, 173.0)], [1.5, 1.0]), STUBBLE)
        h.add(rough(path([(x * 10, 0, 173), (x * 12.6, -3, 166), (x * 11.5, -4, 157)], [3.6, 4.2, 2.0]), 2.4, 1.0, 3), STUBBLE)
    h.add(cut(rough(ball((0, 8.6, 157.2), (8.6, 8.2, 7.4)), 1.6, 0.6, 3), ball((0, 16.4, 160.6), (3.8, 4, 1.2))), STUBBLE, 0.6)
    h.add(rough(ball((0, -7, 164), (10.4, 7.6, 10)), 2.6, 0.9, 2), STUBBLE)
    # A real crown, on crooked.
    tilt = turn((0, 1, 0), 10) @ turn((1, 0, 0), -7)

    def band(p):
        r = np.hypot(p[:, 0], p[:, 1] / 1.12)
        a = np.arctan2(p[:, 1], p[:, 0])
        top = 5 + 13 * np.abs(((a / (2 * np.pi) * 7 + 0.25) % 1) - 0.5) * 2
        return np.maximum(np.maximum(np.abs(r - 12.4 - p[:, 2] * 0.14) - 1.3, p[:, 2] - top), -3 - p[:, 2]) * 0.7
    h.add(moved(band, (1, 0.8, 178), tilt), GOLD)
    h.add(moved(ring((0, 0, -1.5), 12.2, 2.4, squash=(1, 1.12)), (1, 0.8, 178), tilt), ERMINE)
    for k in range(7):
        a = 2 * np.pi * (k + 0.25) / 7
        h.add(moved(ball((14.6 * np.cos(a), 16.2 * np.sin(a), 18), 2.1), (1, 0.8, 178), tilt), GOLD)
        b = 2 * np.pi * (k + 0.75) / 7
        h.add(moved(ball((13.6 * np.cos(b), 15.0 * np.sin(b), 5), 2.2), (1, 0.8, 178), tilt), Finish("FF2040", 0.15, glow=0.4, amount=0))


def king_top(c, sex):
    c.add(trunk(sex, 1.6, 118, 149, grain=0.3), VEST)
    # The dressing gown, open down the front, with a collar fit for a coronation.
    gap = lambda p: np.maximum(np.abs(p[:, 0]) - 6.5 - 0.10 * (150 - p[:, 2]), -p[:, 1])
    c.add(cut(trunk(sex, 3.6, 116, 153, grain=0.6), gap), GOWN)
    collar = lambda p: np.abs(np.hypot(p[:, 0], (p[:, 1] + 1.0) * 0.96) - 13.8 - 0.16 * (152 - p[:, 2])) - 3.4
    c.add(rough(cut(lambda p: np.maximum(collar(p), np.maximum(144 - p[:, 2], p[:, 2] - 156)) * 0.8, lambda p: np.maximum(np.abs(p[:, 0]) - 4.5, -p[:, 1])), 3, 1.0, 5), ERMINE)
    for x in (-1, 1):
        c.add(rough(path([(x * 8, 14, 146), (x * 9.5, 18.6, 133), (x * 10.5, 18, 119)], [3.4, 3.2, 3.2]), 3, 0.8, 6), ERMINE)
    for k in range(9):
        a = np.radians(-60 + k * 37.5)
        c.add(ball((17.0 * np.sin(a), -1 - 16.8 * np.cos(a), 149.5 + (k % 2) * 2), (1.3, 1.3, 2.0)), DARK)
    c.add(ball((2.5, 17.2, 131), (3.4, 1.0, 2.6)), Finish("8E3A14", 0.7, amount=0.4))  # curry


def king_arm(o):
    u = o.on("upperarm_l")
    u.add(rough(o.limb("upperarm", "lowerarm", 3.0, 0.0, 1.0, (1.0, 0.6)), 6, 0.7, 2), GOWN)
    u.add(ball(o.j["upperarm"], o.r["upperarm"][0] + 3.4), GOWN, 2.0)
    w = o.on("lowerarm_l")
    w.add(ball(o.j["lowerarm"], o.r["lowerarm"][0] + 2.8), GOWN)
    w.add(rough(o.limb("lowerarm", "hand", 2.8, 0.0, 0.84, (0, 4.0)), 6, 0.7, 4), GOWN, 1.5)
    w.add(rough(o.limb("lowerarm", "hand", 6.2, 0.80, 0.93), 3, 0.8, 4), ERMINE)


def slipper(f, a, b):
    f.add(rough(ball((b[0], b[1] - 4, 5.4), (9.6, 16.5, 7.6)), 2.4, 1.1, 3), FLUFF)
    f.add(ball((a[0], a[1] - 1, 8), (7.4, 8.4, 7)), DEADSKIN)
    for x in (-1, 1):
        f.add(path([(b[0] + x * 3.8, b[1] + 4, 11), (b[0] + x * 5.2, b[1] + 1, 21)], [2.6, 1.5]), FLUFF)  # ears
        f.add(ball((b[0] + x * 3.4, b[1] + 10.4, 8.4), 1.3), DARK)
    f.add(ball((b[0], b[1] + 12.8, 5.8), 1.6), Finish("F0D0D8", 0.9, amount=0))


def king(sex):
    o = Outfit(sex)
    king_head(o.on("head"), sex)
    king_top(o.on("spine_05"), sex)
    s = o.on("spine_03")
    s.add(trunk(sex, 1.4, 102, 122, grain=0.3), VEST)
    s.add(ball((0, 8.0, 111.5), (16.5, 16.5, 13.5)), VEST, 4)
    s.add(ball((0, 23.4, 104.5), (6, 2.2, 2.4)), DEADSKIN)  # the vest does not quite reach
    back = lambda p: np.maximum(np.abs(p[:, 0]) - 11, -p[:, 1])
    s.add(cut(trunk(sex, 4.2, 100, 122, grain=0.6), back), GOWN)
    king_arm(o)
    p = o.on("pelvis")
    p.add(trunk(sex, 2.0, 80, 104, flare=3.5), SHORTS)
    for k in range(-3, 4):
        p.add(both(trunk(sex, 2.4, 80, 104, flare=3.5), lambda q, k=k: np.abs(q[:, 0] - k * 5.6) - 0.8), ERMINE)
    skirt = trunk(sex, 4.4, 34, 108, flare=13, grain=1.0)
    front = lambda q: np.maximum(np.abs(q[:, 0]) - 12.5 - 0.16 * (106 - q[:, 2]), -q[:, 1])
    p.add(cut(skirt, front), GOWN)
    p.add(rough(both(cut(lambda q: skirt(q) - 1.6, front), lambda q: q[:, 2] - 40), 3, 0.9, 7), ERMINE)
    for x in (-1, 1):
        p.add(path([(x * 15.4, 16.5, 103), (x * 17, 21, 88), (x * 16.4, 21, 66)], [1.7, 1.5, 1.7]), GOWNSTRIPE)  # the cord, undone
    a, b = o.j["foot"], o.j["ball"]
    slipper(o.on("foot_l"), a, b)
    c = o.on("calf_l")
    c.add(o.limb("calf", "foot", 0.8, 0.0, 1.0), DEADSKIN)
    c.add(rough(o.limb("calf", "foot", 1.8, 0.62, 0.98), 3, 0.5, 4), VEST)  # one sock up, one sock up
    return o


def king_seated():
    """The same man on the sofa: his own top half, let down, with legs to sit on."""
    drop = V(0, -6, -44)
    o = Outfit("Male")
    j = o.j
    s = Sculpt()
    whole = king("Male")
    for bone in ("spine_05", "spine_03", "head"):
        for f, finish, blend in whole.pieces[bone].parts:
            s.add(moved(f, drop), finish, blend)
    s.add(rod((0, -5, 100), (0, -4, 112), 6.4), DEADSKIN)
    for x in (-1, 1):
        # Arms along the arms of the sofa, one with the remote in it.
        shoulder, elbow, wrist = (x * 20, -9, 99), (x * 37, -6, 76), (x * 40, 21, 72)
        s.add(rough(path([shoulder, elbow, wrist], [12, 9.5, 9.5]), 6, 0.8, 2), GOWN, 2)
        s.add(rough(moved(ring((0, 0, 0), 8.6, 3.2), wrist, turn((1, 0, 0), 84)), 3, 0.8, 3), ERMINE)
        s.add(ball((x * 40.6, 29, 72.5), (5.6, 8.0, 4.4)), DEADSKIN)
        # Knees apart.
        hip, knee, ankle = (x * 10, -4, 53), (x * 20, 38, 55), (x * 19, 41, 9)
        s.add(path([hip, knee], [12, 9]), SHORTS)
        s.add(path([(x * 17.4, 27, 54.6), knee, ankle], [8.4, 8.6, 6.0]), DEADSKIN)
        s.add(rough(path([(x * 19.2, 40.4, 22), ankle], [7.6, 7.2]), 3, 0.5, 4), VEST)
        slipper(s, V(*ankle), V(x * 20, 53, 0))
        s.add(rough(moved(box((0, 0, 0), (9, 21, 2.2), soft=2), (x * 27, 14, 48), turn((0, 1, 0), x * 34)), 7, 1.2, 5), GOWN)
    s.add(moved(box((0, 0, 0), (2.9, 9.0, 1.7), soft=1), (40.6, 34, 78), turn((1, 0, 0), 12)), BLACK)
    for k in range(3):
        s.add(ball((40.6, 30 + 3.4 * k, 79.2 + 0.7 * k), 1.0), Finish("FF5040" if k == 2 else "D8D2C4", 0.4, glow=0.5 if k == 2 else 0, amount=0))
    return s.mesh((-62, -40, -3), (62, 82, 158), 1.25, 9000, weather=0.45)


def sofa():
    green = Finish("5E6A3C", 1.0, second="2E361C", grain=10, amount=0.8)
    worn = Finish("7E8450", 1.0, second="4E5630", grain=6, amount=0.7)
    s = Sculpt()
    s.add(box((0, 0, 22), (82, 40, 14), soft=5), green)
    s.add(box((0, -34, 62), (80, 11, 40), turn((1, 0, 0), 8), soft=9), green, 2)
    for x in (-1, 1):
        s.add(box((x * 82, 2, 38), (12, 42, 30), soft=8), green, 2)
        s.add(disc((x * 82, 2, 64), 14, 43, axis=1, soft=4), green, 3)
        s.add(box((x * 74, 38, 5), (5, 5, 7)), DARKWOOD)
        s.add(rough(box((x * 47, 6, 43), (23, 34, 10), soft=7), 14, 1.4, 3), worn)
        s.add(box((x * 47, -25, 72), (23, 9, 24), turn((1, 0, 0), 12), soft=8), worn)
    # The middle one has a shape to it now.
    s.add(cut(box((0, 6, 42), (23, 34, 9), soft=7), ball((0, 6, 62), (24, 30, 22)), 4), worn)
    s.add(cut(box((0, -25, 72), (23, 9, 24), turn((1, 0, 0), 12), soft=8), ball((0, -8, 76), (19, 14, 26)), 4), worn)
    s.add(box((52, 4, 53), (14, 11, 9), turn((0, 0, 1), 20), soft=7), Finish("B8622A", 0.95, second="6A3210", grain=5))
    # What has built up round it.
    s.add(box((-50, 12, 55.5), (17, 17, 2.6), turn((0, 0, 1), 14), soft=0.5), CARDBOARD)
    s.add(box((-60, -6, 70), (17, 1.4, 17), turn((0, 0, 1), 14) @ turn((1, 0, 0), 20), soft=0.5), CARDBOARD)
    rng = np.random.default_rng(5)
    for k in range(13):
        x, y = rng.uniform(-105, 105), rng.uniform(46, 100)
        lie = turn((0, 0, 1), rng.uniform(0, 180))
        up = k % 4 == 0
        s.add(moved(disc((0, 0, 0), 5.0, 9.0, axis=2 if up else 0, soft=0.8), (x, y, 9 if up else 5), lie), TIN)
    s.add(box((-96, 62, 3), (18, 18, 2.6), turn((0, 0, 1), 32), soft=0.5), CARDBOARD)
    s.add(box((-93, 65, 8), (18, 18, 2.6), turn((0, 0, 1), 8), soft=0.5), CARDBOARD)
    return s.mesh((-124, -56, -2), (124, 112, 112), 1.7, 9000)


def telly():
    case = Finish("5A3E26", 0.7, second="2A1A0E", grain=12)
    screen = Finish("9FD0FF", 0.2, glow=1.0, second="4E7CC8", grain=16, amount=0.9)
    s = Sculpt()
    s.add(box((0, -4, 18), (34, 24, 17), soft=1), WOOD)
    for z in (8, 28):
        s.add(box((0, -4, z), (36, 25, 1.6)), DARKWOOD)
    s.add(box((0, -6, 62), (40, 24, 27), soft=3), case)
    s.add(box((0, -32, 62), (26, 12, 18), soft=5), BLACK, 3)
    s.add(cut(box((-7, 18, 62), (31, 3, 24), soft=2), box((-7, 18, 62), (26, 8, 19), soft=5)), BLACK)
    s.add(both(ball((-7, -30, 62), (120, 50, 90)), box((-7, 12, 62), (25.4, 12, 18.6), soft=5)), screen)
    for z in (74, 63):
        s.add(disc((32, 19, z), 3.6, 2.4, axis=1, soft=0.6), IRON)
    for k in range(5):
        s.add(box((32, 18.4, 53 - 2.6 * k), (4.4, 0.8, 0.7)), DARK)
    for x in (-1, 1):
        s.add(path([(0, -6, 90), (x * 24, -9, 128)], [1.2, 0.7]), IRON)
        s.add(ball((x * 24, -9, 128), 1.8), IRON)
    s.add(ball((0, -6, 90), (7, 7, 4)), BLACK)
    return s.mesh((-46, -50, -1), (46, 26, 132), 1.1, 4200)


def child(sex):
    """Pyjamas, bed hair, and a head a size too big."""
    o = Outfit(sex)
    skin = Finish("B8C8D0", 0.6, second="7E94A4", grain=9)
    stripe = Finish("6E9AC8", 0.95, second="3E5E88", grain=6)
    cloth = Finish("E4E0D0", 0.95, second="A8A490", grain=7)
    grubby = Finish("6E5A3E", 0.95, second="3E3020", grain=5)
    raw = Sculpt()
    face(raw, "Male", skin, eyes=Finish("CFF0FF", 0.3, glow=0.7, amount=0))
    raw.add(ball((0, 8, 160), (8.6, 8.6, 7)), skin, 2)
    raw.add(cut(rough(ball((0, 0.4, 170.0), (11.8, 13.8, 14.6)), 3.0, 1.6, 4), box((0, 16, 162), (8.6, 9.5, 12.5))), grubby)
    for k in range(9):
        a = np.radians(k * 40)
        raw.add(path([(7 * np.cos(a), 7 * np.sin(a), 179), (13 * np.cos(a + 0.3), 13 * np.sin(a + 0.3), 187 + 3 * (k % 2))], [3.4, 0.5]), grubby)
    big = 1.95
    h = o.on("head")
    for f, finish, blend in raw.parts:
        h.add(moved(f, (0, 0, 153 * (1 - big)), scale=big), finish, blend * big)
    for bone, low, high in (("spine_05", 119, 152), ("spine_03", 102, 122), ("pelvis", 74, 106)):
        o.on(bone).add(trunk(sex, 3.0, low, high, flare=5 if bone == "pelvis" else 0, grain=0.4), cloth)
        for z in range(int(low), int(high), 9):
            o.on(bone).add(trunk(sex, 3.5, z, min(z + 3.6, high), flare=0) if bone != "pelvis" else both(trunk(sex, 3.6, 74, 106, flare=5), lambda p, z=z: np.abs(p[:, 2] - z - 1.8) - 1.8), stripe)
    for bone, a, b, end in (("upperarm_l", "upperarm", "lowerarm", 1.0), ("lowerarm_l", "lowerarm", "hand", 0.96), ("thigh_l", "thigh", "calf", 1.0), ("calf_l", "calf", "foot", 0.86)):
        o.on(bone).add(o.limb(a, b, 2.6, 0.0, end, (0, 1.4 if end < 1 else 0)), cloth)
        for t in np.arange(0.1, end - 0.05, 0.24):
            o.on(bone).add(o.limb(a, b, 3.2, t, t + 0.1), stripe)
    b = o.j["ball"]
    o.on("foot_l").add(ball((b[0], b[1] - 5, 5), (7.5, 14.5, 6)), skin)
    return o


def nine_iron():
    s = Sculpt()
    s.add(rod((0, 0, -40), (0, 0, -4), 2.8, 2.2), BLACK)
    grip(s, -38, -6, 2.4, LEATHER)
    s.add(rod((0, 0, -4), (0, 0, 82), 1.5, 1.4), STEEL)
    s.add(path([(0, 0, 80), (0, 0, 88), (5, 0, 92)], [2.4, 2.8, 3.0]), GOLD)
    s.add(blade([(-1, 84), (5, 86), (21, 86), (25, 93), (22, 101), (4, 95)], 3.0), GOLD)
    return s, (-8, -8, -46), (30, 8, 106)


MONSTERS["King"] = ("Male", king, ("8FA08A", "8FA08A"))
MONSTERS["Child"] = ("Female", child, ("E4E0D0", "B8C8D0"))
WEAPONS["NineIron"] = nine_iron
SCENERY = {"King_Seated": king_seated, "Prop_Sofa": sofa, "Prop_Telly": telly}
