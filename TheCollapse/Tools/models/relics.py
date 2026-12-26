"""What each boss leaves lying about, and what is in the rooms behind the brick walls. Three things apiece, called Relic_ and the
boss or the room and a number: 0 is the biggest and stands against the wall. Nothing here may give away how to beat anybody."""
from den import *

PAPER = Finish("E6E0D0", 0.95, second="A8A08C", grain=6, amount=0.6)
REDINK = Finish("C8281E", 0.8, second="7A120C", grain=6)
STEEL = Finish("8C949A", 0.45, 0.6, second="4C5256", grain=12, amount=0.7)
GREYPAINT = Finish("6E7A78", 0.6, 0.3, second="3C4644", grain=16, amount=0.8)
PLASTIC = Finish("26282C", 0.5, second="121316", grain=14)
FROST = Finish("D4F0FF", 0.25, glow=0.12, second="7CB8DC", grain=8, amount=0.7)
WEB = Finish("DCDCE4", 0.9, second="9A9AA8", grain=5, amount=0.6)
COALS = Finish("FF6A1A", 0.6, glow=1.0, second="8A1E04", grain=5, amount=1.0)
BLACKPOT = Finish("1E1C1C", 0.4, 0.3, second="0C0B0B", grain=10)


def lying(f, at, degrees=0.0, tip=0.0):
    return moved(f, at, turn((0, 0, 1), degrees) @ turn((1, 0, 0), tip))


def stack(s, at, sheets, finish, half=(15, 10, 1.3), seed=0):
    """Things piled up, none of them quite straight."""
    rng = np.random.default_rng(seed)
    for k in range(sheets):
        s.add(box((at[0] + rng.uniform(-2, 2), at[1] + rng.uniform(-2, 2), at[2] + half[2] * (2 * k + 1)), half, turn((0, 0, 1), rng.uniform(-14, 14)), soft=0.3), finish)


def loose(s, finish, count, reach, half=(9, 6.5, 0.5), seed=1):
    rng = np.random.default_rng(seed)
    for k in range(count):
        a, r = rng.uniform(0, 6.28), reach * np.sqrt(rng.uniform(0.15, 1))
        s.add(box((r * np.cos(a), r * np.sin(a), 0.7 + 0.35 * k), half, turn((0, 0, 1), rng.uniform(0, 180)) @ turn((1, 0, 0), rng.uniform(-5, 5)), soft=0.2), finish)


# ---- The Stone Golem: middle management --------------------------------------------------------------

def cabinet(s):
    s.add(cut(box((0, 0, 52), (24, 28, 52), soft=1.5), box((0, 30, 52), (21, 8, 48))), GREYPAINT)
    for k, out in enumerate((2, 20, 0, 7)):
        z = 13 + 26 * k
        s.add(cut(box((0, 8 + out, z), (20.5, 20, 11)), box((0, 6 + out, z + 6), (18.5, 17, 12))), GREYPAINT)
        s.add(box((0, 29 + out, z), (21.5, 1.4, 12), soft=0.6), STEEL)
        s.add(path([(-7, 31.5 + out, z + 2), (-7, 34 + out, z + 2), (7, 34 + out, z + 2), (7, 31.5 + out, z + 2)], [1.1] * 4), IRON)
        s.add(box((0, 30.8 + out, z + 7.4), (6, 0.8, 2.2)), PAPER)
        for i in range(6 if out > 4 else 0):
            s.add(box((0, -4 + 5 * i + out, z + 6 + i % 3), (17, 0.7, 9), turn((1, 0, 0), 8 - 4 * (i % 4))), PAPER)
    stack(s, (2, -4, 104), 5, PAPER)
    loose(s, PAPER, 5, 46, seed=3)


def swivel_chair(s):
    lean = turn((0, 1, 0), 78)
    def put(f, m, blend=0.0): s.add(moved(f, (-30, 0, 26), turn((0, 0, 1), 25) @ lean), m, blend)
    for k in range(5):
        a = np.radians(72 * k)
        put(rod((0, 0, 6), (24 * np.cos(a), 24 * np.sin(a), 3), 2.6, 1.8), PLASTIC)
        put(ball((24 * np.cos(a), 24 * np.sin(a), 0), 3.4), BLACK)
    put(rod((0, 0, 4), (0, 0, 34), 2.6), STEEL)
    put(box((0, 0, 39), (21, 21, 5), soft=4.5), Finish("3E5068", 0.95, second="1E2838", grain=7))
    put(rod((0, -19, 38), (0, -26, 62), 2.2), PLASTIC)
    put(box((0, -25, 76), (18, 4, 18), turn((1, 0, 0), 8), soft=4), Finish("3E5068", 0.95, second="1E2838", grain=7))
    loose(s, PAPER, 3, 40, seed=9)


def in_tray(s):
    stack(s, (0, 0, 0), 15, PAPER, (17, 12, 1.5), 4)
    s.add(cut(box((36, 8, 7), (15, 20, 7), turn((0, 0, 1), 20), soft=1), box((36, 8, 10), (13, 18, 8), turn((0, 0, 1), 20))), PLASTIC)
    stack(s, (36, 8, 3), 5, PAPER, (11, 15, 1.2), 7)
    s.add(cut(disc((-32, 14, 7), 6.4, 7, soft=1), disc((-32, 14, 10), 5.2, 7)), PAPER)
    s.add(ring((-39, 14, 7), 4, 1.2, axis=1), PAPER)
    s.add(disc((-32, 14, 10.5), 5.2, 0.6), Finish("3A2010", 0.3, amount=0.3))
    loose(s, PAPER, 9, 58, seed=5)


# ---- The Broodmother: the school parents' group chat --------------------------------------------------

def bake_sale(s):
    s.add(box((0, 0, 42), (46, 24, 2)), WOOD)
    cloth = Finish("D85A78", 0.95, second="F0D8DC", grain=6, amount=1.0)
    s.add(rough(cut(box((0, 0, 32), (48, 26, 12.4), soft=1), box((0, 0, 26), (46, 24, 14))), 9, 1.0, 2), cloth)
    for x in (-1, 1):
        for y in (-1, 1):
            s.add(rod((x * 40, y * 18, 0), (x * 40, y * 18, 40), 2.4), DARKWOOD)
    rng = np.random.default_rng(3)
    for k in range(9):
        x, y = -34 + 8.6 * k, rng.uniform(-14, 14)
        s.add(rod((x, y, 45), (x, y, 50), 3.0, 4.2), CARDBOARD)
        s.add(ball((x, y, 53), (4.8, 4.8, 3.8)), Finish(("F0A0C0", "A8E0A0", "F4E08A")[k % 3], 0.6, amount=0.3), 0.5)
        s.add(ball((x, y, 57), 1.3), REDINK)
    # Nobody has bought any for a while.
    for a, b in (((-46, -24, 44), (-14, 6, 60)), ((-14, 6, 60), (18, -10, 57)), ((18, -10, 57), (47, 24, 44)), ((-14, 6, 60), (-46, 26, 30)), ((18, -10, 57), (46, -26, 28))):
        s.add(rod(a, b, 0.7), WEB)


def egg_sacs(s):
    shell_ = Finish("CDE0A8", 0.45, glow=0.35, second="6E8A3E", grain=7, amount=0.8)
    for x, y, r, h in ((0, 0, 20, 1.5), (30, 10, 14, 1.35), (-28, 14, 15, 1.3), (8, -28, 13, 1.2), (-20, -20, 11, 1.4), (34, -20, 9, 1.2)):
        s.add(rough(ball((x, y, r * h * 0.8), (r, r, r * h)), 5, 1.0, int(r)), shell_, 3)
    rng = np.random.default_rng(8)
    for k in range(16):
        a = rng.uniform(0, 6.28)
        s.add(rod((14 * np.cos(a), 14 * np.sin(a), rng.uniform(16, 40)), (58 * np.cos(a + 0.2), 58 * np.sin(a + 0.2), 0), 0.9, 0.5), WEB)
    s.add(rough(lambda p: np.maximum(np.hypot(p[:, 0], p[:, 1]) - 54, np.abs(p[:, 2]) - 1.2), 8, 1.2, 3), WEB)


def school_bags(s):
    for at, spin, colour in (((0, 0, 0), 10, "3E78C8"), ((30, 14, 0), 70, "C84848"), ((-28, 18, 0), -40, "4EA860")):
        cloth = Finish(colour, 0.9, second="1E2430", grain=8, amount=0.5)
        def put(f, m, blend=0.0): s.add(lying(f, at, spin, -14), m, blend)
        put(box((0, 0, 17), (13, 7, 17), soft=5), cloth)
        put(box((0, 8, 11), (10, 3.4, 9), soft=3), cloth, 1)
        put(path([(-5, 0, 33), (-3, 0, 39), (3, 0, 39), (5, 0, 33)], [1.2] * 4), DARK)
        put(box((0, 11.4, 17), (8, 0.6, 0.7)), IRON)
    for k in range(5):
        a = 1.3 * k
        s.add(rod((6 * np.cos(a), 6 * np.sin(a), 34), (50 * np.cos(a), 50 * np.sin(a), 1), 0.8), WEB)
    s.add(box((-4, 38, 8), (10, 6, 7), turn((0, 0, 1), 25), soft=2), Finish("F0B830", 0.5, amount=0.3))
    s.add(path([(-11, 35, 15), (-4, 38, 21), (3, 41, 15)], [1] * 3), IRON)


# ---- The Frost Warden: a traffic warden ---------------------------------------------------------------

def parking_meter(s):
    lean = lambda f: moved(f, (0, 0, 0), turn((0, 1, 0), 9))
    s.add(lean(rod((0, 0, -4), (0, 0, 92), 3.4)), STEEL)
    s.add(lean(box((0, 0, 104), (11, 8, 15), soft=5)), GREYPAINT)
    s.add(lean(ball((0, 0, 118), (11, 8, 8))), GREYPAINT, 2)
    s.add(lean(box((0, 7, 113), (7.4, 2, 5), soft=1)), Finish("FFB23A", 0.3, glow=0.8, amount=0.2))
    s.add(lean(box((0, 8.2, 102), (1, 0.8, 4))), BLACK)
    for x, z, long in ((-8, 90, 16), (-3, 89, 24), (4, 89, 13), (9, 91, 20)):
        s.add(lean(rod((x, 4, z), (x, 4, z - long), 2.2, 0.3)), FROST)
    s.add(rough(ball((0, 0, 0), (22, 20, 7)), 7, 1.6, 2), FROST, 1)
    loose(s, Finish("F2D23A", 0.9, amount=0.3), 7, 44, (6, 4, 0.5), 6)


def cones(s):
    orange, white = Finish("E8581E", 0.7, second="9A300A", grain=9), Finish("E8E8E4", 0.6, amount=0.3)
    def cone(at, spin, tip):
        def put(f, m): s.add(lying(f, at, spin, tip), m)
        put(box((0, 0, 1.8), (15, 15, 1.8), soft=1), orange)
        put(rod((0, 0, 3), (0, 0, 44), 10.5, 3), orange)
        put(both(rod((0, 0, 3), (0, 0, 44), 11.1, 3.6), box((0, 0, 24), (20, 20, 5))), white)
    cone((0, 0, 0), 12, 0)
    cone((34, 14, 0), 40, 0)
    cone((-30, 6, 12), 100, 84)
    s.add(rough(ball((8, 4, -1), (46, 32, 6)), 8, 1.4, 5), FROST, 1)
    s.add(rough(ball((36, 14, 36), (8, 8, 7)), 4, 1.0, 2), FROST)


def wheel_clamp(s):
    yellow = Finish("E8B820", 0.5, 0.3, second="8A6408", grain=9, amount=0.8)
    tyre = Finish("201F20", 0.9, second="101010", grain=6)
    s.add(ring((0, 0, 11), 25, 11, squash=(1, 1)), tyre)
    s.add(disc((0, 0, 11), 17, 6, soft=2), STEEL)
    s.add(path([(-38, -8, 22), (0, 0, 25), (38, 6, 22)], [4.2, 5.5, 4.2]), yellow)
    s.add(path([(0, 0, 25), (6, 38, 22), (8, 41, 4)], [4.6, 4.2, 4.2]), yellow)
    s.add(disc((0, 0, 27), 12, 3.5, soft=1), yellow)
    s.add(box((0, 0, 32), (4, 3, 3), soft=1), STEEL)
    for k in range(5):
        a = 0.9 * k
        s.add(crystal((36 * np.cos(a), 36 * np.sin(a), 0), (0.4 * np.cos(a), 0.4 * np.sin(a), 1), 15 + 4 * (k % 3), 4.4), FROST)


# ---- The Hollow Queen: four million followers -----------------------------------------------------------

def ring_light(s):
    for k in range(3):
        a = np.radians(120 * k + 30)
        s.add(rod((0, 0, 34), (25 * np.cos(a), 25 * np.sin(a), 0), 1.5), PLASTIC)
    s.add(rod((0, 0, 20), (0, 0, 98), 1.7), PLASTIC)
    s.add(ring((0, 0, 122), 24, 4.4, axis=1), PLASTIC)
    s.add(ring((0, 2.6, 122), 24, 3.4, axis=1), Finish("F4F0FF", 0.3, glow=1.5, second="C8D8FF", grain=20, amount=0.3))
    s.add(box((0, 1, 122), (4.6, 1.0, 9), soft=1), BLACK)
    s.add(box((0, 2.2, 122), (3.8, 0.4, 7.8)), Finish("8AD0FF", 0.2, glow=0.8, amount=0.4))


def vanity(s):
    white, glass = Finish("D8D4DC", 0.5, second="9490A0", grain=12), Finish("B8E0F4", 0.12, 0.6, glow=0.15, second="6CA0C0", grain=20)
    s.add(cut(box((0, 0, 26), (36, 16, 26), soft=1.5), box((0, 0, 18), (18, 18, 20))), white)
    s.add(box((0, -13, 80), (31, 2.4, 28), soft=1.5), white)
    cracked = lambda p: np.maximum(box((0, -10.4, 80), (27, 0.9, 24))(p), 0.7 - np.abs((p[:, 0] - 4) * 0.8 - (p[:, 2] - 84) * 0.6 + 2.2 * np.sin(p[:, 2] * 0.4)))
    s.add(cracked, glass)
    for k in range(5):
        for x in (-1, 1):
            s.add(ball((x * 29, -9.6, 58 + 11 * k), 2.4), Finish("FFE8C0", 0.3, glow=1.3 if (k + (x > 0)) % 3 else 0.0, amount=0))
    for x, h, c in ((-26, 9, "E87AA8"), (-17, 6, "C8A0F0"), (12, 11, "F0C060"), (24, 7, "80D0D8")):
        s.add(disc((x, 4, 52 + h / 2), 3.4, h / 2, soft=0.8), Finish(c, 0.2, amount=0.3))
        s.add(ball((x, 4, 54 + h), 2), GOLD)


def gifts(s):
    for at, spin, half, c, r in (((0, 0, 0), 12, (20, 16, 13), "F0B0D0", "F8F4F8"), ((31, 12, 0), -25, (12, 12, 9), "B8D8F8", "F0C850"), ((-4, 2, 26), 40, (11, 11, 8), "D0B0F0", "F8F4F8"), ((-30, 20, 0), 60, (9, 13, 6), "F8F0E0", "E07AA0")):
        def put(f, m): s.add(lying(f, at, spin), m)
        x, y, z = half
        ribbon = Finish(r, 0.5, amount=0.3)
        put(box((0, 0, z), half, soft=1), Finish(c, 0.7, second="8E7E9A", grain=9, amount=0.4))
        put(box((0, 0, z), (2.2, y + 0.6, z + 0.6)), ribbon)
        put(box((0, 0, z), (x + 0.6, 2.2, z + 0.6)), ribbon)
        for side in (-1, 1):
            put(moved(ring((0, 0, 0), 4.2, 1.3, axis=1), (side * 4.4, 0, 2 * z + 3.4), turn((0, 1, 0), side * 40)), ribbon)
    for k in range(4):
        a = 1.7 * k
        s.add(crystal((40 * np.cos(a), 40 * np.sin(a), 0), (0.5 * np.cos(a), 0.5 * np.sin(a), 1), 13, 3.6), FROST)


# ---- The Magma Tyrant: a barbecue contest in 1987 ---------------------------------------------------------

def barbecue(s):
    for k in range(3):
        a = np.radians(120 * k + 90)
        s.add(rod((13 * np.cos(a), 13 * np.sin(a), 44), (27 * np.cos(a), 27 * np.sin(a), 0), 1.8), STEEL)
    s.add(cut(ball((0, 0, 60), (31, 31, 24)), box((0, 0, 90), (50, 50, 30))), BLACKPOT)
    s.add(ring((0, 0, 60), 30, 2.0), STEEL)
    s.add(rough(disc((0, 0, 55), 27, 3), 7, 2.6, 4), COALS)
    for k in range(-4, 5):
        s.add(rod((6 * k, -np.sqrt(max(1, 780 - 36 * k * k)), 62), (6 * k, np.sqrt(max(1, 780 - 36 * k * k)), 62), 0.9), IRON)
    for x, y, a in ((-10, 4, 20), (6, -8, 70), (12, 10, 130)):
        s.add(lying(path([(-9, 0, 0), (0, 0, 1.4), (9, 0, 0)], [3.2, 3.6, 3.2]), (x, y, 66), a), Finish("4A1E10", 0.5, second="160806", grain=4))
    # The lid is where he threw it.
    s.add(moved(cut(ball((0, 0, 0), (31, 31, 21)), box((0, 0, -30), (50, 50, 30))), (48, 26, 14), turn((1, 0, 0), 62)), BLACKPOT)


def second_place(s):
    s.add(box((0, 0, 8), (16, 16, 8), soft=1), DARKWOOD)
    s.add(box((0, 16.4, 8), (10, 0.8, 4.4)), GOLD)
    dull = Finish("A87A34", 0.5, 0.7, second="3E2A10", grain=7, amount=0.9)
    s.add(rod((0, 0, 14), (0, 0, 30), 6, 2.6), dull)
    s.add(cut(ball((0, 0, 44), (14, 14, 17)), box((0, 0, 66), (30, 30, 14))), dull)
    s.add(cut(ball((0, 0, 44), (12, 12, 15)), box((0, 0, 60), (30, 30, 10))), BLACK)
    for x in (-1, 1):
        s.add(ring((x * 16, 0, 43), 6, 1.6, axis=1), dull)
    # Somebody has bent it round, and been at it with a branding iron.
    s.add(box((30, 14, 3), (13, 9, 2), turn((0, 0, 1), 30)), Finish("3A1C10", 0.9, second="100806", grain=5))
    loose(s, Finish("2A2020", 0.95, amount=0.5), 6, 46, (5, 4, 3), 5)


def ribs(s):
    char = Finish("3A160C", 0.6, second="0E0604", grain=5, amount=1.0)
    bone_ = Finish("E0D0B0", 0.7, second="8A7450", grain=6)
    for k in range(7):
        x = -30 + 10 * k
        s.add(path([(x, -18, 3), (x, -10, 20), (x, 6, 27), (x, 20, 22)], [2.6, 2.8, 2.8, 2.4]), bone_)
    s.add(rough(moved(box((0, 0, 0), (35, 13, 4.5), soft=4), (0, 0, 22), turn((1, 0, 0), 8)), 6, 1.6, 3), char, 1)
    s.add(cut(rough(box((44, 26, 14), (11, 8, 15), turn((0, 0, 1), 20), soft=4), 6, 1.2, 1), ball((44, 26, 31), 8)), CARDBOARD)
    for k in range(9):
        a = 0.7 * k
        s.add(chiselled(ball((44 + 15 * np.cos(a), 30 + 12 * np.sin(a), 3 + 12 * (k % 4 == 0)), 4.6), 4, 1.2, k), COALS if k % 3 == 0 else BLACKPOT)


# ---- The Shade: he will see you right on Friday --------------------------------------------------------------

def final_demands(s):
    stack(s, (0, 0, 0), 9, PAPER, (14, 9, 1.2), 2)
    stack(s, (28, 12, 0), 14, PAPER, (13, 9, 1.2), 3)
    stack(s, (-26, 16, 0), 5, PAPER, (13, 9, 1.2), 5)
    for x, y, z in ((0, 0, 22), (28, 12, 34.4), (-26, 16, 12.4)):
        s.add(box((x, y, z), (8, 2, 0.5), turn((0, 0, 1), 8)), REDINK)
        s.add(box((x, y - 4, z), (5, 0.7, 0.5), turn((0, 0, 1), 8)), REDINK)
    loose(s, PAPER, 14, 60, seed=11)
    loose(s, REDINK, 4, 54, (6, 1.4, 0.7), 14)


def street_lamp(s):
    iron = Finish("2A2E36", 0.5, 0.5, second="121419", grain=10)
    s.add(rod((0, 0, 0), (0, 0, 12), 9, 6), iron)
    s.add(path([(0, 0, 10), (0, 0, 84), (9, 0, 104), (30, 0, 116)], [3.6, 3.0, 2.8, 2.4]), iron)
    s.add(ring((0, 0, 52), 3.8, 1.4), iron)
    s.add(cut(ball((38, 0, 112), (13, 11, 9)), box((38, 0, 100), (20, 20, 10))), iron)
    s.add(chiselled(cut(ball((38, 0, 109), (9, 8, 7)), box((44, 0, 104), (6, 12, 8))), 4, 0.9, 3), Finish("7A68C8", 0.2, glow=0.5, second="2E2258", grain=6))
    rng = np.random.default_rng(6)
    for k in range(8):
        s.add(crystal((38 + rng.uniform(-14, 14), rng.uniform(-14, 14), 0), tuple(rng.uniform(-1, 1, 3)), 5, 1.4), Finish("B8C8E0", 0.1, amount=0.3))


def piggy_bank(s):
    pink = Finish("E08CA0", 0.35, second="A85068", grain=10)
    body = ball((0, 0, 17), (20, 14, 14))
    s.add(cut(cut(body, ball((0, 0, 17), (18, 12, 12))), chiselled(ball((6, 6, 30), 13), 6, 2.4, 2)), pink)
    s.add(disc((-20, 0, 18), 5, 3, axis=0, soft=1), pink)
    for y in (-1, 1):
        s.add(ball((-20.4 - 2.6, y * 2, 18), 1), BLACK)
        s.add(ball((-14, y * 7, 24), 1.5), BLACK)
        s.add(rod((-10, y * 7, 28), (-13, y * 9, 34), 3.4, 0.8), pink)
        for x in (-10, 10):
            s.add(rod((x, y * 7, 0), (x, y * 7, 8), 3.4), pink)
    rng = np.random.default_rng(2)
    for k in range(7):
        a, r = rng.uniform(0, 6.28), rng.uniform(22, 44)
        s.add(moved(cut(ball((0, 0, 0), (9, 7, 6)), ball((0, 0, -1.4), (8.6, 6.6, 5.6))), (r * np.cos(a), r * np.sin(a), 2), turn((0, 0, 1), 50 * k)), pink)
    s.add(disc((30, -18, 0.8), 3.4, 0.8), GOLD)  # that is all there was
    loose(s, PAPER, 5, 50, (10, 4, 0.5), 21)


# ---- The Undead King: some time on the sofa ------------------------------------------------------------------

def pizza_boxes(s):
    stack(s, (0, 0, 0), 9, CARDBOARD, (21, 21, 2.4), 6)
    s.add(moved(box((0, 0, 0), (21, 1.0, 21)), (0, -22, 62), turn((1, 0, 0), 24)), CARDBOARD)
    s.add(disc((0, 0, 44.4), 16, 0.9), Finish("E0A040", 0.6, second="B03818", grain=6, amount=1.0))
    s.add(box((38, 22, 2.6), (21, 21, 2.4), turn((0, 0, 1), 35)), CARDBOARD)
    s.add(ball((40, 22, 5), (4, 3, 1.6)), REDINK)


def can_pyramid(s):
    for row in range(4):
        for k in range(4 - row):
            s.add(disc((-19.5 + 13 * k + 6.5 * row, 0, 9 + 18 * row), 5.6, 9, soft=1), TIN)
            s.add(disc((-19.5 + 13 * k + 6.5 * row, 0, 18 + 18 * row), 4.4, 0.6), STEEL)
    rng = np.random.default_rng(12)
    for k in range(6):
        s.add(moved(disc((0, 0, 0), 5.4, 8.6, axis=0, soft=1), (rng.uniform(-46, 46), rng.uniform(16, 44), 5.4), turn((0, 0, 1), rng.uniform(0, 180))), TIN)


def laundry(s):
    rng = np.random.default_rng(9)
    for k, c in enumerate(("C9C1A2", "7E98B8", "7A1F2E", "8A8E98", "C9C1A2", "5E6A3C", "B8A070")):
        a, r = rng.uniform(0, 6.28), rng.uniform(0, 24)
        s.add(rough(ball((r * np.cos(a), r * np.sin(a), 5 + 3.4 * k * (r < 14)), (rng.uniform(15, 22), rng.uniform(11, 17), rng.uniform(6, 9))), 7, 2.6, k), Finish(c, 1.0, second="3A3630", grain=8, amount=0.6))
    # On top, a pair of pants.
    pants = cut(cut(box((0, 0, 0), (13, 9, 3), soft=2.4), ball((-9, 10, 0), 6)), ball((9, 10, 0), 6))
    s.add(moved(pants, (2, 0, 31), turn((1, 0, 0), 14)), Finish("ECE8DC", 0.95, second="B8A060", grain=9, amount=0.5))
    for x in (40, -36):
        s.add(rough(path([(x, 24, 3), (x + 9, 28, 3), (x + 13, 36, 3)], [3.6, 3.8, 3.0]), 4, 0.6, 2), VEST)


# ---- Rooms: sheep ---------------------------------------------------------------------------------------------

STRAW = Finish("E8C25A", 1.0, second="A87C28", grain=4, amount=0.8)
TWINE = Finish("4A7AC8", 0.8, amount=0.2)


def hay_bale(s):
    rng = np.random.default_rng(4)

    def bale(at, spin, tip, half, seed):
        r = turn((0, 0, 1), spin) @ turn((1, 0, 0), tip)
        # Pressed flat in layers, and never quite square.
        layers = lambda p: 1.1 * noise(p * np.array([0.35, 1.6, 1.0]), 5, seed) + 0.8 * np.sin(p[:, 0] * 0.55)
        s.add(moved(roughened(box((0, 0, 0), half, soft=3), layers, 2.0), at, r), STRAW)
        for x in (-0.42, 0.42):
            s.add(moved(cut(box((x * half[0], 0, 0), (1.3, half[1] + 1.4, half[2] + 1.4), soft=1), box((0, 0, 0), (99, half[1] - 2, half[2] - 2))), at, r), TWINE)
        for _ in range(16):
            q = rng.uniform(-1, 1, 3) * half
            k = rng.integers(0, 3)
            q[k] = half[k] * np.sign(q[k])
            out = q + np.eye(3)[k] * np.sign(q[k]) * 7 + rng.uniform(-6, 6, 3)
            s.add(rod(V(*at) + r @ q, V(*at) + r @ out, 0.8), STRAW)
    bale((-8, 0, 21), 5, 0, (42, 24, 21), 1)
    bale((-2, -4, 58), -14, 0, (36, 21, 17), 2)
    bale((50, 20, 17), 62, 18, (28, 18, 15), 3)
    s.add(rough(ball((-6, 28, 0), (52, 22, 5)), 5, 2.2, 3), STRAW, 1)


def trough(s):
    outside, inside = box((0, 0, 17), (46, 19, 15)), box((0, 0, 24), (42, 15, 15))
    s.add(cut(outside, inside), STEEL)
    s.add(cut(box((0, 0, 32), (48, 21, 2.2), soft=1), box((0, 0, 32), (42.5, 15.5, 9))), STEEL)
    for x in (-30, 30):
        s.add(box((x, 0, 4), (4, 23, 4), soft=0.8), DARKWOOD)
    s.add(rough(box((0, 0, 20), (42, 15, 7)), 6, 1.8, 2), Finish("9CB84A", 0.9, second="5E7A28", grain=4, amount=0.8))
    # Somebody has been sick of turnips for a while.
    for x, y, r in ((-20, 4, 8), (2, -4, 7), (18, 5, 9)):
        s.add(ball((x, y, 29), (r, r, r * 0.85)), Finish("E8D8E4", 0.6, second="9A4A86", grain=9, amount=0.8))
        s.add(rod((x, y, 34), (x + 4, y, 45), 1.6, 0.5), Finish("5A8A38", 0.8, amount=0.4))


def one_sleeve(s):
    """Somebody lost interest. It is on a stand, for the fitting."""
    red, cream, teal = Finish("C8404A", 1.0, second="8A2430", grain=5, amount=0.4), Finish("F4ECDC", 1.0, second="C4B8A0", grain=5, amount=0.3), Finish("4AA898", 0.5, amount=0.2)
    s.add(rod((0, -2, 4), (0, -2, 100), 2.4), WOOD)
    for a in (0.5, 2.1, 3.7, 5.3):
        s.add(rod((0, -2, 8), (20 * np.cos(a), -2 + 20 * np.sin(a), 1.6), 2.4, 1.8), WOOD)
    s.add(ball((0, -2, 101), 4.2), WOOD)
    trunk_ = melt(box((0, 0, 52), (20, 8.5, 25), soft=8), box((0, 0, 76), (23, 8, 9), soft=7), 6)
    arm = path([(20, 0, 78), (35, 2, 66), (43, 5, 46), (44, 7, 34)], [8.6, 7.8, 7.0, 6.4])
    shape = cut(cut(melt(trunk_, arm, 4), ball((0, 2, 93), (10, 10, 9))), box((0, 0, 24), (17, 5.5, 9)))
    s.add(shape, red)
    for z in (46, 61, 76):
        s.add(both(lambda p: trunk_(p) - 0.6, lambda p, z=z: np.abs(p[:, 2] - z + 1.8 * np.abs((p[:, 0] / 6) % 2 - 1) - 1) - 2.2), cream)
    s.add(both(lambda p: arm(p) - 0.6, lambda p: np.abs((p[:, 2] - 52) % 15 - 7.5) - 5.2), red)
    s.add(both(lambda p: arm(p) - 0.8, lambda p: np.abs(p[:, 2] - 54) - 2.4), cream)
    s.add(both(lambda p: arm(p) - 0.9, lambda p: p[:, 2] - 37), cream)
    s.add(cut(both(lambda p: trunk_(p) - 0.9, lambda p: p[:, 2] - 34), box((0, 0, 24), (17, 5.5, 14))), cream)
    s.add(ring((0, 0.5, 85.5), 9.0, 2.6), cream)
    # A hole where the other arm was going to go, and the wool it was going to be made of.
    s.add(ring((-22.6, 0, 73), 6.4, 1.9, axis=0), cream)
    s.add(ball((-20.5, 0, 73), (3.0, 5.8, 5.8)), VOID)
    s.add(path(curve([(-23, 1, 66), (-27, 4, 45), (-25, 10, 22), (-32, 16, 14)], 12), [1.3] * 12), cream)
    s.add(ball((-35, 17, 11), 12), cream)
    for axis in ((0.6, 0.5, 0.62), (-0.7, 0.2, 0.68)):
        for d in (-6, 0, 6):
            n = V(*axis) / np.linalg.norm(axis)
            ring_ = lambda p, n=n, d=d: np.hypot(np.linalg.norm(np.cross(p - V(-35, 17, 11), n), axis=-1) - np.sqrt(148 - d * d), (p - V(-35, 17, 11)) @ n - d) - 0.9
            s.add(ring_, red)
    for a, b in (((-46, 22, 6), (-20, 14, 34)), ((-28, 28, 5), (-46, 6, 32))):
        s.add(rod(a, b, 1.4), teal)
        s.add(ball(b, 3.0), teal)


# ---- Rooms: puppies --------------------------------------------------------------------------------------------

def dog_basket(s):
    wicker = Finish("B8854A", 0.85, second="6E4820", grain=5, amount=0.7)
    oval = lambda p: np.hypot(p[:, 0] / 1.42, p[:, 1])

    def side(p):
        r, a = oval(p), np.arctan2(p[:, 1], p[:, 0] / 1.42)
        dip = 27 - 11 * np.clip(np.cos(a - np.pi / 2), 0, 1) ** 6  # the way in
        weave = 0.7 * np.sin(a * 34 + np.pi * np.floor(p[:, 2] / 5.2)) * np.sin(p[:, 2] / 5.2 * np.pi) ** 2
        return np.maximum(np.maximum(np.abs(r - 34 - p[:, 2] * 0.12) - 2.8 - weave, p[:, 2] - dip), -p[:, 2]) * 0.75
    s.add(side, wicker)
    rim = [((37.6 * 1.42) * np.cos(a), 37.6 * np.sin(a), 27.5 - 11 * max(np.cos(a - np.pi / 2), 0) ** 6) for a in np.linspace(0, 2 * np.pi, 40)]
    s.add(path(rim, [3.4] * 40), wicker)
    s.add(both(lambda p: oval(p) - 33, lambda p: np.abs(p[:, 2] - 2) - 2), wicker)
    # A tartan blanket, slept in, and half out over the front.
    blanket = rough(melt(ball((0, 0, 8), (46, 31, 9)), melt(ball((14, 34, 14), (18, 13, 5)), ball((17, 47, 5), (17, 12, 6)), 6), 7), 11, 2.4, 5)
    s.add(blanket, Finish("3E7A8A", 1.0, second="285460", grain=9, amount=0.4))
    for axis, turn_ in ((0, 13.0), (1, 13.0)):
        s.add(both(lambda p: blanket(p) - 0.4, lambda p, axis=axis: np.abs(p[:, axis] % 13.0 - 6.5) - 1.5), Finish("F0D8A0" if axis else "D8503E", 1.0, amount=0.2))
    # The dent where somebody was, and what they were looking after.
    rabbit = Finish("F0A8B8", 0.95, second="D08898", grain=8, amount=0.3)
    s.add(ball((-20, -6, 18), (11, 9, 7.5)), rabbit)
    s.add(ball((-7, -1, 22), (8.6, 8.6, 8)), rabbit, 2)
    for x, y in ((-13, -12), (-17, 1)):
        s.add(path([(-9, y * 0.5 - 1, 28), (x - 1, y * 0.9, 38), (x - 6, y, 44)], [2.8, 3.8, 2.6]), rabbit)
    for y in (-4.6, 2.6):
        s.add(ball((-0.4, y + 1.6, 24), 1.6), DARK)
    s.add(ball((1.6, 0, 21), 1.8), Finish("D8506A", 0.8, amount=0))


def food_bowl(s):
    red = Finish("D8302A", 0.35, second="A01C18", grain=12, amount=0.4)
    s.add(spun(vessel([(32, 0), (30, 6), (26.5, 20)], 3.4, 4)), red)
    s.add(ring((0, 0, 20.4), 24.6, 2.2), red)
    # A bone, so that there is no arguing about whose it is.
    for spin in (0, 120, 240):
        def put(f): s.add(moved(f, (0, 0, 0), turn((0, 0, 1), spin)), Finish("FFF8EA", 0.5, amount=0.05))
        put(both(rod((-6, 28.6, 10.5), (6, 28.6, 10.5), 2.3), lambda p: 26.0 - p[:, 1]))
        for x in (-7, 7):
            for z in (8.6, 12.6):
                put(ball((x, 28.4, z), 2.6))
    rng = np.random.default_rng(3)
    brown = [Finish(c, 0.9, amount=0.3) for c in ("8A5428", "B07838", "6A3C1E")]
    s.add(ball((0, 0, 13), (23.5, 23.5, 7)), brown[0])
    for k in range(34):
        a, r = rng.uniform(0, 6.28), 21 * np.sqrt(rng.uniform(0, 1))
        s.add(moved(disc((0, 0, 0), 4.0, 2.0, soft=1), (r * np.cos(a), r * np.sin(a), 20.4 - r * r * 0.009), turn(rng.normal(size=3), rng.uniform(0, 50))), brown[k % 3])
    for k in range(6):
        a = 0.4 + 0.5 * k
        s.add(disc((41 * np.cos(a) + 3 * (k % 2), 37 * np.sin(a) + 7 * (k % 3), 2.0), 4.0, 2.0, soft=1), brown[k % 3])


def chewed(s):
    """One ball, one bone, and the marks of a lot of very small teeth."""
    felt, line = Finish("C8E03A", 1.0, second="8EA41C", grain=3, amount=0.6), Finish("F4F4EA", 0.9, amount=0.1)
    at = V(17, 4, 17)
    sphere = rough(ball(at, 17), 2.4, 0.7, 3)
    bites = lambda p: np.minimum.reduce([ball(at + V(*q), r)(p) for q, r in (((-9, 12, 11), 5.6), ((-3, 14, 13), 4.2), ((12, 8, 12), 4.4))])
    s.add(cut(sphere, bites), felt)
    s.add(cut(ball(at, 15.4), bites), Finish("6A4A3A", 0.9, amount=0.4))
    seam = lambda p: np.abs(np.linalg.norm((p - at) - ((p - at) @ V(0.5, 0.2, 0.84))[:, None] * V(0.5, 0.2, 0.84) * 0 - 12 * V(0.5, 0.2, 0.84), axis=-1) - 13.5) - 1.0
    s.add(cut(both(lambda p: sphere(p) - 0.5, seam), bites), line)
    chew = Finish("F0E2C4", 0.7, second="C0A070", grain=5, amount=0.6)
    a, b = V(-46, 14, 7), V(-8, -26, 7)
    way = (b - a) / np.linalg.norm(b - a)
    side = V(-way[1], way[0], 0)
    shaft = rough(rod(a, b, 6.0), 4, 1.0, 5)
    for k in (0.25, 0.42, 0.7):
        shaft = cut(shaft, ball(a + (b - a) * k + V(0, 0, 8.0), 4.2), 1)
    s.add(shaft, chew)
    for end, w in ((a, -1), (b, 1)):
        for x in (-1, 1):
            s.add(ball(end + way * w * 3 + side * 6.4 * x, (8.2, 8.2, 7.4)), chew, 2)


# ---- Rooms: goblins, who are out ----------------------------------------------------------------------------------

def picket_table(s):
    for x in (-36, 36):
        for y in (-1, 1):
            s.add(rod((x, y * 20, 0), (x, y * 3, 44), 2.4), WOOD)
        s.add(rod((x, -14, 13), (x, 14, 13), 1.8), WOOD)
    s.add(box((0, 0, 47), (54, 23, 2.6), soft=0.6), WOOD)
    s.add(cut(box((0, 0, 41), (55, 24, 9.4), soft=1), box((0, 0, 36), (52.6, 21.6, 13))), HIVIS)
    s.add(cut(box((0, 0, 40), (55.6, 24.6, 2.0)), box((0, 0, 40), (52, 21, 13))), TAPE)
    # The urn, without which there would be no industrial action at all.
    tin = Finish("D4D8DC", 0.25, 0.85, second="8E969E", grain=14, amount=0.5)
    s.add(disc((-22, -4, 53), 14, 3.4, soft=1), BLACK)
    s.add(disc((-22, -4, 72), 13, 17, soft=2), tin)
    s.add(both(ball((-22, -4, 88), (13.6, 13.6, 8)), lambda p: 88 - p[:, 2]), tin)
    s.add(rod((-22, -4, 95), (-22, -4, 100), 2.4, 3.2), BLACK)
    for x in (-1, 1):
        s.add(path([(-22 + x * 12, -4, 82), (-22 + x * 18, -4, 80), (-22 + x * 18, -4, 72), (-22 + x * 12, -4, 70)], [1.8] * 4), BLACK)
    s.add(rod((-22, 8, 61), (-22, 15, 61), 2.4), BRASSY)
    s.add(path([(-22, 14, 61), (-22, 16, 57)], [2.0, 1.6]), BRASSY)
    s.add(rod((-22, 13, 62), (-22, 13, 68), 1.6, 2.4), BLACK)
    s.add(ball((-14, 7.4, 60), 1.8), Finish("FF4A2A", 0.3, glow=1.0, amount=0))
    for x, y, c in ((-2, 9, "E8E4D8"), (5, -8, "6AA0D0"), (-38, 14, "D85048")):
        s.add(disc((x, y, 54), 4.6, 4.8, soft=0.6), Finish(c, 0.4, amount=0.1))
        s.add(disc((x, y, 58.4), 3.6, 0.7), Finish("6A3A1C", 0.3, amount=0.1))
        s.add(ring((x + 5.4, y, 54), 2.6, 1.0, axis=1), Finish(c, 0.4, amount=0.1))
    # Leaflets. Nobody has ever taken one.
    for x, y, n, c in ((20, 4, 7, "F2EEE0"), (38, -6, 11, "F4D84A"), (39, 11, 4, "F0A0B8")):
        paper = Finish(c, 0.95, amount=0.15)
        s.add(box((x, y, 49.6 + n * 0.7), (7.6, 9.6, n * 0.7), turn((0, 0, 1), 5 * n), soft=0.2), paper)
        r = turn((0, 0, 1), 5 * n)
        s.add(box(V(x, y, 49.8 + n * 1.4) + r @ V(0, -5, 0), (5, 2.2, 0.4), r), BLACK)
        for k in range(2):
            s.add(box(V(x, y, 49.8 + n * 1.4) + r @ V(0, 1 + 4 * k, 0), (5, 0.8, 0.4), r), BLACK)


BRASSY = Finish("E8B040", 0.3, 0.7, second="A8741C", grain=6, amount=0.4)


def picket_sign(s):
    """What do they want? They would have to look it up."""
    tilt = turn((0, 1, 0), 7)
    put = lambda f, m: s.add(moved(f, (0, 0, 0), tilt), m)
    # Stood in a tyre.
    s.add(ring((0, 0, 8), 20, 8), Finish("2A292A", 0.9, second="161616", grain=6))
    s.add(rough(disc((0, 0, 6), 15, 5), 5, 1.2, 3), Finish("8A7A62", 1.0, second="544834", grain=4))
    put(box((0, 0, 50), (2.8, 1.8, 50), soft=0.5), WOOD)
    put(box((0, 2.8, 92), (34, 1.4, 25), turn((0, 1, 0), -4), soft=0.6), Finish("F4EFE0", 0.95, second="C8C0AA", grain=12, amount=0.4))
    ink, red = Finish("1A1A22", 0.9, amount=0), Finish("D8281E", 0.8, amount=0.1)
    on = lambda points, r, m: put(both(path([(x, 4.2, 92 + z) for x, z in points], [r] * len(points)), lambda p: np.abs(p[:, 1] - 4.2) - 0.9), m)
    # A cross face, by somebody who has only ever had one described to them.
    face_ = [(13 * np.cos(a) - 13, 13 * np.sin(a) + 1) for a in np.linspace(0, 2 * np.pi, 18)]
    on(face_, 1.5, ink)
    on([(-22, 8), (-16, 4)], 1.5, ink)
    on([(-4, 8), (-10, 4)], 1.5, ink)
    on([(-19, -6), (-13, -3), (-7, -6)], 1.5, ink)
    for x in (-18, -8):
        on([(x, 1.2), (x, 0.8)], 1.8, ink)
    # And then a scribble, underlined three times.
    on([(6, 8), (10, 14), (12, 6), (16, 14), (19, 6), (23, 13), (27, 7)], 1.7, red)
    for k in range(3):
        on([(6 + k, -2 - 5 * k), (27 - 2 * k, -1 - 5 * k)], 1.5, red)


def tea_mug(s):
    white, tea = Finish("ECE6D6", 0.35, second="C8BC9E", grain=9, amount=0.4), Finish("9A5A28", 0.2, second="7A4218", amount=0.4)
    s.add(spun(vessel([(17, 0), (19, 2), (19, 40)], 2.6, 3)), white)
    s.add(ring((0, 0, 39.6), 17.8, 1.7), white)
    s.add(moved(ring((0, 0, 0), 9.5, 3.0, axis=1, squash=(1, 1.25)), (22, 0, 21)), white)
    s.add(disc((0, 0, 33), 17, 1.6), tea)
    # Goblin green round the middle, and what has run down it.
    for z, w in ((12, 2.0), (28, 2.0)):
        s.add(both(lambda p: np.abs(np.hypot(p[:, 0], p[:, 1]) - 18.4) - 1.2, lambda p, z=z, w=w: np.abs(p[:, 2] - z) - w), Finish("5E8A34", 0.4, amount=0.2))
    for a, low in ((1.2, 14), (1.5, 24), (2.4, 20)):
        s.add(rod((19 * np.cos(a), 19 * np.sin(a), 39), (19.2 * np.cos(a), 19.2 * np.sin(a), low), 1.1, 1.6), tea)
    s.add(cut(disc((-2, 4, 0.6), 25, 0.9), disc((-2, 4, 0.6), 21.5, 4)), tea)
    # Biscuits, one of them gone soft.
    for at, tip in (((-31, 12, 2.4), 0), ((-28, 17, 6.4), 9), ((9, 31, 2.4), 0)):
        r = turn((1, 0, 0), tip)
        bitten = cut(disc((0, 0, 0), 11, 2.2, soft=1), ball((9, 7, 0), 6.5)) if tip else disc((0, 0, 0), 11, 2.2, soft=1)
        s.add(moved(bitten, at, r), Finish("D8A058", 0.95, second="A06E30", grain=4))


# ---- Rooms: bears --------------------------------------------------------------------------------------------------

def bear_bed(s):
    """Somebody has been sleeping in it."""
    for x in (-1, 1):
        s.add(rod((x * 38, -56, 0), (x * 38, -56, 62), 4.6), WOOD)
        s.add(ball((x * 38, -56, 66), 6.6), WOOD)
        s.add(rod((x * 38, 56, 0), (x * 38, 56, 36), 4.6), WOOD)
        s.add(ball((x * 38, 56, 40), 6.2), WOOD)
        s.add(box((x * 38, 0, 17), (2.6, 54, 5), soft=0.8), WOOD)
    s.add(box((0, -56, 48), (36, 2.6, 9), soft=1), WOOD)
    s.add(both(disc((0, -56, 46), 28, 2.6, axis=1), lambda p: 50 - p[:, 2]), WOOD)
    s.add(box((0, -56, 26), (36, 2.2, 5), soft=1), WOOD)
    s.add(box((0, 56, 24), (36, 2.6, 8), soft=1), WOOD)
    sheet_ = Finish("EDE8DC", 0.95, second="B8B0A0", grain=9, amount=0.5)
    s.add(box((0, 0, 25), (35, 53, 7), soft=4), sheet_)
    s.add(cut(rough(ball((-5, -38, 37), (25, 13, 8)), 7, 1.4, 2), ball((-5, -36, 49), (13, 9, 9)), 3), sheet_)
    # A patchwork quilt, kicked off to one side.
    heap = lambda p: ball((0, 0, 0), 1)(p)
    quilt = melt(box((2, 20, 32), (37, 33, 4.5), turn((0, 0, 1), -5), soft=4), melt(ball((22, 6, 37), (19, 26, 9)), box((38, 20, 20), (4, 27, 15), soft=3.5), 8), 9)
    quilt = roughened(quilt, lambda p: 3.0 * noise(p, 15, 4) + 1.2 * noise(p, 6, 8), 4.2)
    cloths = [Finish(c, 1.0, second=d, grain=6, amount=0.4) for c, d in (("C84A3E", "8E2C24"), ("E8C060", "B0883A"), ("4A7EA8", "2E5476"), ("6E9A56", "466838"))]
    s.add(quilt, cloths[0])
    square_ = lambda p: (np.floor((p[:, 0] + 0.09 * p[:, 1] + 60 + 0.6 * np.minimum(p[:, 2] - 30, 0) * (p[:, 0] > 30)) / 13).astype(int), np.floor((p[:, 1] + 60) / 13).astype(int))
    for k in (1, 2, 3):
        def patch_(p, k=k):
            a, b = square_(p)
            return np.where((a + 2 * b) % 4 == k, quilt(p) - 0.15 * k, 2.0 + np.abs(quilt(p)))
        s.add(patch_, cloths[k])


def porridge(s):
    wood = Finish("B07840", 0.7, second="6E4420", grain=5, amount=0.7)
    s.add(spun(vessel([(16, 0), (17, 4), (27, 13), (32, 27)], 3.2, 4)), wood)
    s.add(ring((0, 0, 27.4), 30.8, 2.0), wood)
    s.add(rough(ball((0, 0, 21), (28.4, 28.4, 6)), 6, 1.5, 4), Finish("EADDBE", 0.6, second="C8B48A", grain=4, amount=0.6))
    # Honey, and rather a lot of it.
    honey = Finish("F0A01E", 0.15, glow=0.08, second="C86E0A", grain=6, amount=0.5)
    swirl = [((3 + 1.9 * a) * np.cos(a), (3 + 1.9 * a) * np.sin(a), 27.6 - 0.022 * (3 + 1.9 * a) ** 2 * 0.5) for a in np.linspace(0, 9.0, 34)]
    s.add(path(swirl, [2.4] * 34), honey)
    s.add(path([(-23, 18, 26), (-25, 21, 28), (-25, 21.6, 20), (-22, 20, 12)], [2.6, 2.4, 2.2, 3.0]), honey)
    spoon = Finish("D0A060", 0.7, second="8A5E2C", grain=5)
    s.add(path([(10, -8, 25), (26, -20, 36), (44, -33, 47)], [2.0, 2.2, 3.0]), spoon)
    s.add(ball((8, -6, 24), (8, 6, 3.4)), spoon, 1)
    for x, y, r in ((36, 24, 6), (44, 14, 3.4), (-6, 40, 4.4)):
        s.add(ball((x, y, 0.4), (r, r, 2)), Finish("EADDBE", 0.6, second="C8B48A", grain=4, amount=0.6))


def small_chair(s):
    """It was just right."""
    paint, raw = Finish("6AA8C8", 0.7, second="3E708E", grain=7, amount=0.5), Finish("D8B078", 0.9, second="9A7040", grain=4)
    tip = turn((1, 0, 0), -9) @ turn((0, 1, 0), 15)
    put = lambda f, m, blend=0.0: s.add(moved(f, (0, 0, -3), tip), m, blend)
    put(box((0, 0, 34), (19, 18, 3), soft=1.5), paint)
    for x, y in ((-1, -1), (1, -1), (-1, 1)):
        put(rod((x * 15, y * 14, 33), (x * 17, y * 16, 1 if x < 0 else 11), 3.0, 2.6), paint)
    put(chiselled(rod((15, 14, 33), (15.6, 14.6, 23), 3.0, 3.0), 4, 1.4, 2), raw)
    put(rod((15, 14, 34), (15.3, 14.3, 27), 3.2), paint)
    for x in (-1, 1):
        put(rod((x * 16, -15, 34), (x * 16.5, -20, 80), 3.0, 2.8), paint)
        put(ball((x * 16.6, -20.4, 82), 4.2), paint)
    for z in (52, 72):
        put(box((0, -17.6 - (z - 52) * 0.09, z), (16, 1.6, 4.6), soft=1), paint)
    # A heart cut out of the back, in case it was not sad enough.
    put(both(lambda p: np.minimum(np.minimum(np.hypot(p[:, 0] - 2.6, p[:, 2] - 63), np.hypot(p[:, 0] + 2.6, p[:, 2] - 63)) - 3.4, box((0, -18.6, 60.6), (3.6, 9, 3.6), turn((0, 1, 0), 45))(p)), lambda p: np.abs(p[:, 1] + 18.7) - 1.6), Finish("E06A6A", 0.7, amount=0.2))
    put(rod((0, -18.6, 53), (0, -18.7, 60), 1.4), paint)
    # The leg.
    s.add(rod((26, 26, 3), (42, 8, 3), 2.7, 3.0), paint)
    s.add(chiselled(rod((42, 8, 3), (46.5, 3, 3.6), 3.0, 1.2), 4, 1.4, 5), raw)
    for x, y, a in ((30, 6, 20), (20, 34, 70), (44, 24, 130)):
        s.add(box((x, y, 1.2), (4.4, 1.2, 0.9), turn((0, 0, 1), a)), raw)


RELICS = {"Golem": (cabinet, swivel_chair, in_tray), "Broodmother": (bake_sale, egg_sacs, school_bags),
          "Warden": (parking_meter, cones, wheel_clamp), "Queen": (ring_light, vanity, gifts),
          "Tyrant": (barbecue, second_place, ribs), "Shade": (street_lamp, final_demands, piggy_bank),
          "King": (pizza_boxes, can_pyramid, laundry)}
# The rooms, by their names in the rules.
ROOMS = {"Sheep": (hay_bale, trough, one_sleeve), "Puppies": (dog_basket, food_bowl, chewed),
         "Goblins": (picket_table, picket_sign, tea_mug), "Bears": (bear_bed, porridge, small_chair)}


def build_all(go=lambda name, mesh: mesh.save(name)):
    for boss, makers in RELICS.items():
        for k, make in enumerate(makers):
            s = Sculpt()
            make(s)
            go(f"Relic_{boss}_{k}", s.mesh((-68, -68, -2), (84, 68, 150), 1.15, 2600, weather=0.45))


def build_rooms(go=lambda name, mesh: mesh.save(name)):
    for room, makers in ROOMS.items():
        for k, make in enumerate(makers):
            s = Sculpt()
            make(s)
            low, high = bounds(s, "", None)
            low[2] = max(low[2], -2)
            go(f"Relic_{room}_{k}", s.carve(low, high, 0.9 if k else 1.1, 2500, weather=0.45))


if __name__ == "__main__":
    build_all()
    build_rooms()
