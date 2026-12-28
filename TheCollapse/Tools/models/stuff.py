"""Everything there is to find: weapons, things to wear, potions, books and scrolls. All of it is somebody's rubbish.

Weapons are held at the origin with the business end up Z and the edge facing X, like the pickaxe. The rest stand about 40
tall, centred on the origin, and are seen lying about, in shops and as pictures.
"""
from weapons import *

RED, BLUE, GREEN = Finish("B8302A", 0.8, second="6E1512"), Finish("2F5FA8", 0.8, second="16305C"), Finish("3E8E4A", 0.8, second="1C4A24")
YELLOW, ORANGE, PINK = Finish("E8C030", 0.7, second="A07A10"), Finish("E8701E", 0.7, second="A8420A"), Finish("E07AA8", 0.8, second="A04870")
WHITE, GREY, INK = Finish("E8E4DA", 0.8, second="B0AA9C"), Finish("8A8C90", 0.85, second="55575C"), Finish("1E1C20", 0.7, second="0C0B0E")
CARD = Finish("B08A56", 0.95, second="7C5C34", grain=10)
DENIM = Finish("3A5688", 0.95, second="22365C", grain=3)
PAPER = Finish("E4D9B8", 0.9, second="B8A67C", grain=7)
PLASTIC = Finish("D8D8E0", 0.35, second="B0B0BA", grain=12, amount=0.3)
WOOL = Finish("8E3A5A", 1.0, second="5A1E36", grain=2, amount=0.8)
BREAD = Finish("C8883A", 0.8, second="7E4A16", grain=5, amount=0.8)
GLASS = Finish("BCD6DE", 0.1, 0.1, amount=0.2)


def lit(colour, glow=0.9):
    return Finish(colour, 0.3, glow=glow, amount=0.0)


def many(s, count, make):
    """Something repeated round in a circle. make gets the cosine, the sine and the number."""
    for k in range(count):
        a = 2 * np.pi * k / count
        make(np.cos(a), np.sin(a), k)


def stick(s, seed, low=-24, high=64, r=2.6, finish=WOOD, bend=3.0):
    s.add(rough(path([(0, 0, low), (bend * 0.3, 0.5, 0), (-bend * 0.5, -0.4, high * 0.5), (bend * 0.4, 0, high)], [r, r * 0.95, r * 1.05, r * 0.8]), 7, 0.7, seed), finish)


def shaft(s, low, high, r, finish=WOOD):
    s.add(rod((0, 0, low), (0, 0, high), r), finish)


# ---- Up close ------------------------------------------------------------------------------------

def planning_permission(s):
    """A sledgehammer with the paperwork nailed to it."""
    shaft(s, -24, 66, 2.5, DARKWOOD)
    grip(s, -18, 12, 3.0, RED)
    s.add(chiselled(box((0, 0, 68), (17, 9, 9), soft=2), 9, 0.9, 4), IRON)
    for x in (-1, 1):
        s.add(box((x * 17, 0, 68), (2.2, 10, 10), soft=1), GOLD)
    s.add(box((3, 10.2, 66), (9, 0.7, 12), turn((0, 1, 0), 8), soft=0.3), PAPER)
    for z in (60, 64, 68):
        s.add(box((3, 11, z), (6, 0.4, 0.7)), INK)
    s.add(disc((7, 11.2, 74), 2.6, 0.8, axis=1), lit("FF7A20"))


def rude_awakening(s):
    """An alarm clock on a stick, both bells ready."""
    stick(s, 3, -24, 48, 2.6, DARKWOOD, 1)
    grip(s, -16, 8, 2.8)
    s.add(disc((0, 0, 62), 15, 6, axis=1, soft=1.5), RED)
    for y in (-1, 1):
        s.add(disc((0, y * 6.2, 62), 12.4, 0.8, axis=1), WHITE)
        s.add(rod((0, y * 7.2, 62), (0, y * 7.2, 71), 1.0), INK)
        s.add(rod((0, y * 7.2, 62), (6, y * 7.2, 58), 1.0), INK)
    for x in (-1, 1):
        s.add(cut(ball((x * 10, 0, 79), (7, 7, 6)), box((x * 10, 0, 72), (9, 9, 5))), GOLD)
    s.add(rod((0, 0, 74), (0, 0, 84), 1.2), IRON)
    s.add(ball((0, 0, 85), 2.6), IRON)


def cutlass_revenue(s):
    """A cutlass with a till receipt still on it."""
    shaft(s, -14, 6, 2.4, DARKWOOD)
    grip(s, -12, 4, 2.6)
    s.add(blade([(-3, 8), (4, 8), (6, 30), (9, 52), (7, 70), (0, 84), (0, 62), (-2, 34)], 1.7), STEEL)
    s.add(both(ring((3, 0, -2), 11, 1.8, axis=1, squash=(0.9, 1.0)), box((8, 0, -2), (8, 9, 14))), GOLD)
    s.add(disc((0, 0, 8), 7, 1.6, soft=0.6), GOLD)
    wave = lambda p: p[:, 1] - 2.8 - 1.4 * np.sin(p[:, 2] * 0.2)
    slip = lambda p: np.maximum(np.abs(p[:, 0] - 3) - 5.2, np.abs(p[:, 2] - 36) - 17)
    s.add(lambda p: np.maximum(np.abs(wave(p)) - 0.6, slip(p)) * 0.8, PAPER)
    for z in range(23, 47, 4):  # what is owed
        s.add(lambda p, z=z: np.maximum(np.abs(wave(p) - 0.7) - 0.5, np.maximum(np.abs(p[:, 0] - 3) - 3.6, np.abs(p[:, 2] - z) - 0.8)) * 0.8, INK)
    s.add(box((3, 3.4, 50), (3.6, 1.0, 1.4)), RED)
    s.add(ball((0, 0, -16), 3.4), GOLD)


def baguette(s):
    crust = rough(path([(0, 0, -22), (0, 0, 4), (1.5, 0, 40), (0, 0, 74)], [3.6, 5.6, 6.2, 3.2]), 5, 0.7, 2)
    s.add(crust, BREAD)
    for k in range(6):
        z = 4 + 11 * k
        s.add(rod((-5.6, 3.4, z), (4.6, 3.6, z + 7), 1.5), Finish("F0D8A0", 0.9, second="D8B070"))


def cricket_bat(s):
    shaft(s, -24, 12, 2.4, RED)
    grip(s, -22, 8, 2.4, RED)
    willow = Finish("D8B87C", 0.7, second="B08A4E", grain=9)
    s.add(cut(box((0, 0, 46), (3.2, 8.5, 32), soft=2.4), box((-6, 0, 46), (4, 9, 40), turn((0, 1, 0), -3))), willow)
    s.add(box((1.2, 0, 46), (2.6, 3.5, 30), soft=2), willow)
    s.add(ball((3.8, 2, 52), 3.0), Finish("9E1C1C", 0.5, second="5E0C0C"))


def better_stick(s):
    stick(s, 11, -24, 70, 2.9, Finish("7E5430", 0.7, second="3E2612", grain=5), 2)
    grip(s, -14, 10, 2.8, BLUE)
    s.add(rod((0, 0, 40), (10, 2, 54), 1.7, 0.9), WOOD)
    s.add(ball((11, 2, 56), (3.4, 1.0, 4.4)), GREEN)


def frying_pan(s):
    shaft(s, -22, 37, 2.3, BLACK)
    s.add(cut(disc((0, 0, 57), 21, 3.4, axis=0, soft=1.0), disc((-4, 0, 57), 18.8, 5.4, axis=0, soft=1.4)), BLACK)
    s.add(disc((1.0, 0, 57), 18.9, 0.8, axis=0), Finish("55585F", 0.35, 0.7, second="33343C"))
    # Breakfast is on the side with the rim round it.
    s.add(rough(disc((-0.8, 5, 60), 9.5, 1.5, axis=0, soft=0.8), 7, 1.2, 3), Finish("F8F6EE", 0.5, second="DAD6C6"))
    s.add(ball((-2.4, 5, 61), (2.4, 4.0, 4.0)), Finish("FFB018", 0.3, second="F09008"))
    for y in (-5.5, -10.5):
        for k in range(3):
            s.add(box((-0.8, y + (k - 1) * 1.45, 55 - 0.4 * y), (1.0, 0.75, 9.5), turn((1, 0, 0), 10), soft=0.3), Finish("B0402E", 0.6, second="8A2A1C") if k != 1 else Finish("F0C0A0", 0.6, second="D89878"))


def stabby_thing(s):
    shaft(s, -14, 6, 2.5, DARKWOOD)
    s.add(box((0, 0, 7), (7, 2.2, 1.6), soft=0.8), IRON)
    s.add(blade([(-4, 8), (4, 8), (3, 28), (0, 46), (-3, 28)], 1.8), STEEL)
    s.add(rough(ring((0, 0, -4), 3.0, 1.4), 3, 0.6), WHITE)
    s.add(rough(ring((0, 0, 0), 3.0, 1.4), 3, 0.6, 5), WHITE)


def a_stick(s):
    stick(s, 21, -26, 62, 2.6, WOOD, 6)


def another_stick(s):
    stick(s, 34, -24, 66, 2.4, Finish("8A6A48", 0.9, second="4E3820", grain=4), -7)
    s.add(rod((0.5, 0, 30), (-9, 1, 42), 1.6, 0.7), WOOD)


def table_leg(s):
    varnish = Finish("7A3E1C", 0.35, second="42200C", grain=8)
    s.add(path([(0, 0, -24), (0, 0, -8), (0, 0, 8), (0, 0, 24), (0, 0, 46)], [2.4, 2.8, 3.6, 5.4, 4.0]), varnish)
    for z, r in ((-6, 3.8), (12, 5.6), (28, 6.4), (44, 6.0)):
        s.add(ring((0, 0, z), r - 1.6, 2.0), varnish, 1.0)
    s.add(box((0, 0, 58), (6.4, 6.4, 11), soft=1), varnish)
    for x, y in ((-3, 2), (3, -2)):
        s.add(rod((x, y, 66), (x * 1.3, y * 1.3, 76), 0.8), IRON)


# ---- Bows ----------------------------------------------------------------------------------------

def strung(s, limb, tall, curve, thick, seed=0, string=STRING):
    """A bow standing up Z, bending away along X, with its string behind."""
    pts = [(curve * (1 - (z / tall) ** 2) - curve * 0.35, 0, z) for z in np.linspace(-tall, tall, 13)]
    s.add(rough(path(pts, [thick * (1 - 0.55 * abs(z) / tall) for z in np.linspace(-tall, tall, 13)]), 7, 0.5, seed), limb)
    s.add(rod(pts[0], pts[-1], 0.55), string)
    return pts


def reply_all(s):
    """Five envelopes on one bow."""
    strung(s, Finish("D84A2A", 0.4, second="8A1E10", grain=9), 58, 22, 3.6)
    grip(s, -9, 9, 3.0, INK)
    for k, z in enumerate((-44, -24, 24, 44)):
        x = 22 * (1 - (z / 58) ** 2) - 7.7
        s.add(box((x + 2, 0, z), (1.2, 8, 5.6), turn((1, 0, 0), 12 * (-1) ** k), soft=0.4), WHITE)
        s.add(box((x + 3.4, 0, z + 1), (0.5, 5, 0.8), turn((1, 0, 0), 12 * (-1) ** k)), RED)
    for z in (-58, 58):
        s.add(ball((-7.7, 0, z), 3.4), lit("FF9A30"))


def long_distance(s):
    """Two hearts with a very long way between them."""
    strung(s, Finish("5E2A4E", 0.5, second="2C1024", grain=8), 66, 26, 3.2)
    grip(s, -9, 9, 2.8, PINK)
    for z in (-1, 1):
        at = z * 62
        for y in (-1, 1):
            s.add(ball((-5, y * 3.4, at + 2.4), (3, 4.6, 4.6)), lit("FF4A78", 0.6), 1)
        s.add(rod((-5, 0, at), (-5, 0, at - 9), 5.0, 0.6), lit("FF4A78", 0.6), 1)


def elastic_band(s):
    """A very big rubber band round a hole punch."""
    s.add(path([(4, 0, -40), (12, 0, -26), (13, 0, 0), (12, 0, 26), (4, 0, 40)], [2.4, 3.0, 3.4, 3.0, 2.4]), GREY)
    for z in (-40, 40):
        s.add(ring((3, 0, z), 3.4, 1.4, axis=1), STEEL)
    s.add(both(shell(lambda p: np.hypot(p[:, 0] * 2.2, p[:, 2]) - 43, 1.6), lambda p: np.abs(p[:, 1]) - 2.2), Finish("C8703A", 0.6, second="8E4218"))
    s.add(box((13, 0, 0), (4, 4, 9), soft=1.4), BLACK)


def stretching_truth(s):
    s.add(path([(-6, 0, -56), (4, 0, -40), (16, 0, -14), (12, 0, 14), (2, 0, 44), (-8, 0, 70)], [1.4, 2.4, 3.4, 3.2, 2.2, 1.0]), Finish("6A4A8E", 0.6, second="34204E", grain=8))
    s.add(path([(-6, 0, -56), (-16, 3, -10), (-8, 0, 70)], [0.6, 0.6, 0.6]), STRING)
    grip(s, -8, 10, 3.6)
    s.add(rod((14, 0, 2), (31, 0, 6), 3.4, 1.6), Finish("E0A080", 0.7, second="B87050"))  # a nose, and getting longer


def bendy_stick(s):
    strung(s, GREEN, 46, 24, 2.6, 4)
    for z in (-26, 0, 30):
        x = 24 * (1 - (z / 46) ** 2) - 8.4
        s.add(ball((x + 4, 2, z), (4.6, 1.0, 2.6)), Finish("6FC04E", 0.8, second="2E7022"))


def catapult(s):
    s.add(rough(rod((0, 0, -24), (0, 0, 12), 3.4), 6, 0.6, 2), WOOD)
    for y in (-1, 1):
        s.add(path([(0, 0, 10), (0, y * 12, 24), (0, y * 13, 42)], [3.4, 2.8, 2.2]), WOOD, 1)
        s.add(rod((0, y * 13, 38), (-16, y * 3, 32), 1.0), RED)
        s.add(ring((0, y * 13, 38), 2.2, 1.2), RED)
    s.add(box((-17, 0, 32), (1.2, 4.6, 4), soft=0.8), LEATHER)
    s.add(blade([(3, 12), (12, 16), (9, 24)], 0.8), GLASS)


def stick_with_string(s):
    strung(s, WOOD, 40, 15, 2.4, 7)


def ruler_band(s):
    s.add(lambda p: np.maximum(np.abs(p[:, 0] - 10 + (p[:, 2] / 36) ** 2 * 6) - 1.1, np.maximum(np.abs(p[:, 1]) - 4.6, np.abs(p[:, 2]) - 38)) * 0.8, YELLOW)
    for z in range(-32, 33, 8):
        for side in (-1.1, 1.1):
            s.add(box((10 + side - (z / 36) ** 2 * 6, 2.6 if z % 16 else 1.8, z), (0.6, 1.9 if z % 16 else 2.8, 0.7)), INK)
    s.add(path([(4, 0, -36), (-8, 0, 0), (4, 0, 36)], [0.9, 0.9, 0.9]), RED)


# ---- Staves --------------------------------------------------------------------------------------

def bagging_area(s):
    """A self-service till's light, still flashing, with a bag for life on it."""
    shaft(s, -62, 60, 2.6, GREY)
    s.add(disc((0, 0, 62), 6, 2, soft=0.6), INK)
    for z, c in ((70, "FF3020"), (81, "FF3020"), (92, "30FF60")):
        s.add(disc((0, 0, z), 6.4, 4.6, soft=1), lit(c, 1.0 if z < 90 else 0.25))
        s.add(disc((0, 0, z + 5.4), 6.8, 0.9), INK)
    s.add(cut(rough(box((11, 0, 40), (8, 6, 11), soft=3), 8, 1.4, 3), box((11, 0, 52), (6.4, 4.4, 9))), ORANGE)
    for y in (-3, 3):
        s.add(both(ring((9, y, 50), 7, 0.9, axis=1), box((9, y, 56), (10, 3, 7))), ORANGE)
    s.add(ball((12, 0, 52), 4), GREEN)


def shocking_stick(s):
    """A fork, and a plug socket that did not see it coming."""
    shaft(s, -62, 44, 2.6, Finish("7A2E1E", 0.6, second="3E120A"))
    s.add(box((0, 0, 50), (12, 4, 12), soft=2), WHITE)
    for x, z in ((0, 56), (-5, 46), (5, 46)):
        s.add(box((x, 4.4, z), (1.5, 1.0, 2.6)), INK)
    for x in (-6, 0, 6):
        s.add(rod((x, 0, 62), (x, 0, 82), 1.2, 0.8), STEEL)
    s.add(box((0, 0, 63), (7.4, 1.3, 1.6), soft=0.6), STEEL)
    for x, d in ((-6, 1), (6, -1)):
        s.add(path([(x, 0, 82), (x + d * 4, 0, 89), (x - d * 2, 0, 93), (x + d * 5, 0, 101)], [1.3, 1.5, 1.4, 0.4]), lit("9CC8FF", 1.0))


def clever_stick(s):
    stick(s, 41, -62, 62, 2.6, WOOD, 3)
    s.add(rough(ball((0, 0, 66), (8, 7.4, 9)), 5, 0.8, 5), WOOD, 3)
    for x in (-1, 1):
        s.add(ring((x * 4.6, 7.2, 68), 3.8, 0.7, axis=1), BLACK)
        s.add(ball((x * 4.4, 6.4, 68), 1.9), WHITE)
        s.add(ball((x * 4.4, 8.2, 68), 0.9), INK)
    s.add(rod((-1, 7.6, 68), (1, 7.6, 68), 0.7), BLACK)
    s.add(box((0, 0, 77), (10, 9, 1.0), soft=0.4), INK)
    s.add(disc((0, 0, 75), 6, 2), INK)
    s.add(path([(0, 0, 78), (9, 3, 78), (10, 3, 70)], [0.6, 0.6, 1.4]), GOLD)


def umbrella(s):
    shaft(s, -58, 60, 1.8, BLACK)
    s.add(path([(0, 0, -58), (0, 0, -66), (5, 0, -71), (10, 0, -67)], [2.4, 2.4, 2.4, 2.2]), WOOD)
    top = lambda p: np.abs(np.linalg.norm(p - V(0, 0, 44), axis=-1) - 30 + 1.2 * np.cos(8 * np.arctan2(p[:, 1], p[:, 0]))) - 1.1
    s.add(both(top, lambda p: 54 - p[:, 2]), Finish("2E4E8E", 0.6, second="C8D4E8", grain=14, amount=0.5))
    s.add(rod((0, 0, 72), (0, 0, 84), 1.4, 0.5), STEEL)
    s.add(rough(ball((3, 0, 90), (12, 8, 5)), 6, 1.6, 2), Finish("7A8494", 1.0, second="4A5260", grain=6), 2)
    for x, y in ((-4, 2), (6, -3), (12, 3)):
        s.add(rod((x, y, 80), (x - 1, y, 85), 0.9, 0.3), lit("7FC0FF", 0.7))


def glowstick(s):
    shaft(s, -62, 34, 2.4, INK)
    s.add(rod((0, 0, 36), (0, 0, 84), 4.4), lit("58FF6A", 1.0))
    s.add(disc((0, 0, 34), 5.2, 2.4, soft=0.6), WHITE)
    s.add(disc((0, 0, 88), 4.4, 2, soft=0.8), WHITE)
    for k, c in enumerate((RED, YELLOW, PINK)):
        s.add(ring((0, 0, 14 + 6 * k), 3.4, 1.5), c)  # wristbands


def battery_wand(s):
    shaft(s, -50, 20, 2.8, PINK)
    s.add(disc((0, 0, 4), 5, 9, soft=1), WHITE)
    s.add(disc((0, 0, -1), 5.2, 3.4), INK)
    star = [(np.sin(k * np.pi / 5) * (17 if k % 2 == 0 else 7.4), 40 + np.cos(k * np.pi / 5) * (17 if k % 2 == 0 else 7.4)) for k in range(10)]
    s.add(lambda p: np.maximum(blade(star, 4)(p), np.abs(p[:, 1]) - 3.4), YELLOW)
    s.add(ball((0, 3.6, 40), 4.4), lit("FFE880", 1.0))
    s.add(path([(3, 0, 22), (9, 2, 14), (6, 3, 4), (12, 3, -8)], [1.1, 1.3, 1.1, 0.6]), PINK)


def long_stick(s):
    stick(s, 51, -64, 74, 2.6, WOOD, 5)


def damp_sparkler(s):
    shaft(s, -56, 40, 1.4, IRON)
    s.add(rough(rod((0, 0, 40), (0, 0, 74), 2.6), 4, 0.7, 3), GREY)
    s.add(ball((0, 0, 76), 3.0), lit("FFB050", 0.8))
    many(s, 5, lambda c, d, k: s.add(rod((3 * c, 0, 77 + 3 * d), (8 * c, 0, 77 + 8 * d), 0.7, 0.2), lit("FFE0A0", 0.7)))
    s.add(ball((4, 0, 52), (1.8, 1.8, 2.6)), lit("7FC0FF", 0.3))


# ---- Heads ---------------------------------------------------------------------------------------

def dome(r, squash=1.0, at=0.0, thick=1.4):
    """The top half of a hollow ball, sitting on z = at."""
    return both(cut(ball((0, 0, at), (r, r, r * squash)), ball((0, 0, at - 1), (r - thick * 1.6, r - thick * 1.6, r * squash - thick * 1.6))), lambda p: at - p[:, 2])


def not_dying(s):
    """A hard hat with a halo, and a dent."""
    s.add(cut(dome(17, 0.95, -8), ball((13, 9, 9), 7)), Finish("F0B018", 0.45, second="B87A08"))
    s.add(disc((0, 3, -8), 21, 1.3, soft=0.6), Finish("F0B018", 0.45, second="B87A08"))
    s.add(box((0, 0, 3), (2.4, 17, 6), soft=1.4), Finish("F0B018", 0.45, second="B87A08"), 1)
    s.add(ring((0, 0, 18), 12, 1.6), lit("FFF0A8", 1.0))
    s.add(box((0, 17.5, -1), (4.4, 0.8, 4.4), turn((1, 0, 0), 14)), WHITE)
    s.add(box((0, 18.6, -1), (3, 0.6, 1)), RED)
    s.add(box((0, 18.6, -1), (1, 0.6, 3)), RED)


def five_minutes(s):
    """A nightcap with a clock for a bobble."""
    line = curve([(0, 0, -12), (0, 0, 4), (6, 0, 14), (16, 0, 13), (22, 0, 1)], 15)
    wool = path(line, np.interp(np.linspace(0, 4, 15), range(5), [14.4, 11, 7, 4, 2]))
    s.add(both(cut(wool, ball((0, 0, -16), 12)), lambda p: -13 - p[:, 2]), Finish("4E6AA8", 1.0, second="C8D0E8", grain=6, amount=0.7))
    s.add(ring((0, 0, -13), 13.5, 3.6), WHITE)
    s.add(disc((23, 0, -6), 7.4, 2.6, axis=1, soft=0.8), GOLD)
    s.add(disc((23, 2.6, -6), 6, 0.6, axis=1), WHITE)
    s.add(rod((23, 3.4, -6), (23, 3.4, -2), 0.6), INK)
    s.add(rod((23, 3.4, -6), (26, 3.4, -6), 0.6), INK)


def thinking_cap(s):
    s.add(dome(16, 0.95, -8), Finish("6E4A9E", 0.8, second="38205C"))
    s.add(ring((0, 0, -8), 16, 1.6), GREY)
    for x, z in ((-9, 10), (0, 15), (9, 10)):
        s.add(rod((x, 0, z - 6), (x * 1.3, 0, z + 5), 1.0), STEEL)
        s.add(ball((x * 1.3, 0, z + 7), 2.6), lit("FFE070", 0.9))
    s.add(cut(disc((10, 13, 0), 6, 1.5, axis=1), disc((10, 13, 0), 2, 3, axis=1)), IRON)
    s.add(box((-10, 13.4, -3), (4, 0.6, 5), turn((0, 1, 0), 15)), PAPER)


def walking_into_things(s):
    s.add(cut(dome(17, 1.05, -10, 1.8), box((0, 17, -8), (9, 9, 6.5), soft=2)), IRON)
    s.add(cut(ring((0, 0, -9), 16.6, 1.5), box((0, 17, -8), (9, 9, 6.5))), STEEL)
    s.add(ball((7, 9, 7), 5.4), Finish("D8606A", 0.6, second="A83040", grain=6), 2)  # it has come up nicely
    # Sticking plasters, flat against it, one across another.
    for a, up, tilt in ((112, 38, 35), (112, 38, -40), (20, 30, 0), (200, 35, 20)):
        c, d, e, g = np.cos(np.radians(a)), np.sin(np.radians(a)), np.cos(np.radians(up)), np.sin(np.radians(up))
        out = V(c * e, d * e, g)
        across = V(-d, c, 0)
        rot = np.stack([across, np.cross(out, across), out], -1) @ turn((0, 0, 1), tilt)
        at = V(0, 0, -10) + out * 17.6
        s.add(box(at, (6.4, 2.2, 0.8), rot, soft=0.7), Finish("E8B890", 0.9, second="CC9670"))
        s.add(box(at + out * 0.5, (2.0, 2.0, 0.7), rot, soft=0.3), Finish("F2DCC4", 0.9, second="DCBFA0"))
    star = [(np.sin(k * np.pi / 5) * (4.2 if k % 2 == 0 else 1.8), np.cos(k * np.pi / 5) * (4.2 if k % 2 == 0 else 1.8)) for k in range(10)]
    for a in (75, 165, 255, 345):
        s.add(moved(blade(star, 1.6), (17 * np.cos(np.radians(a)), 17 * np.sin(np.radians(a)), 14 + 2 * np.cos(np.radians(2 * a)))), lit("FFE070", 0.8))


def bucket(s):
    tin = Finish("9CA4AC", 0.4, 0.8, second="6A7078")
    # Upside down, with holes cut to see out of.
    pail = spun([(0, 13), (12, 13), (16.4, -14), (15.2, -14), (11, 11.6), (0, 11.6)])
    for x in (-5.4, 5.4):
        pail = cut(pail, both(ball((x, 14, 1), (3.2, 12, 4.2)), lambda p: -p[:, 1]))
    s.add(pail, tin)
    s.add(ring((0, 0, -14), 16.2, 1.2), tin)
    s.add(ring((0, 0, 12.6), 11.8, 0.9), tin)
    for z, r in ((-7, 15.4), (8.4, 12.8)):
        s.add(ring((0, 0, z), r, 0.7), tin)
    s.add(spun([(0, 11.4), (10.6, 11.4), (14.2, -10), (13.4, -10), (10, 10.6), (0, 10.6)]), INK)
    s.add(both(ring((0, 0, -12), 17.6, 1.0, axis=1), lambda p: p[:, 2] + 12), STEEL)
    for x in (-1, 1):
        s.add(ball((x * 16.8, 0, -12), 2.0), STEEL)


def bobble_hat(s):
    s.add(rough(dome(16, 1.1, -10, 3), 3, 0.9, 4), RED)
    s.add(rough(ring((0, 0, -9), 15, 4), 3, 0.9), WHITE)
    s.add(rough(ball((0, 0, 14), 7.4), 3, 1.8, 7), WHITE)
    for x in (-4, 4):
        s.add(rod((x - 2, 15.4, 0), (x + 2, 15.4, 0), 1.2), YELLOW)
    s.add(rod((-4, 15.4, -2.4), (-4, 15.4, 2.4), 1.2), YELLOW)


def cycling_helmet(s):
    shell_ = both(ball((0, 0, -6), (14, 20, 16)), lambda p: -6 - p[:, 2])
    s.add(cut(cut(shell_, ball((0, 0, -9), (12, 18, 14))), lambda p: np.maximum(np.abs(np.abs(p[:, 0]) - 5) - 1.6, np.maximum(-2 - p[:, 2], np.abs(p[:, 1]) - 15))), GREEN)
    s.add(path([(-13, 2, -6), (-8, 2, -18), (8, 2, -18), (13, 2, -6)], [1, 1, 1, 1]), INK)
    s.add(ball((0, 19, -1), 2.4), lit("FFFFFF", 0.9))


def paper_hat(s):
    """Yesterday's news, folded into a point."""
    def fold(long, wide, tall, low):
        size = np.linalg.norm([1 / long, 1 / wide, 1 / tall])
        return lambda p: (np.abs(p[:, 0]) / long + np.abs(p[:, 1]) / wide + (p[:, 2] - low) / tall - 1) / size
    under = lambda z: (lambda p: z - p[:, 2])
    hat = fold(25, 15, 33, -15)
    s.add(both(cut(hat, fold(20, 10, 24, -15.6)), under(-15)), PAPER)
    # The brim, turned up all the way round, comes to a point at each end.
    s.add(cut(both(fold(27, 17, 160, -15), lambda p: np.maximum(-15 - p[:, 2], p[:, 2] + 6)), both(fold(25, 15, 160, -15), lambda p: np.maximum(-18 - p[:, 2], p[:, 2] + 0))), Finish("D2C69E", 0.9, second="A8976C", grain=7))
    ink = Finish("3A3834", 0.9, second="24221E")
    print_ = lambda grown, keep: both(both(lambda p: grown(p) - 0.4, keep), lambda p: -1.6 - grown(p))
    # A headline, a picture and columns nobody read.
    s.add(print_(hat, lambda p: np.maximum(np.abs(p[:, 0]) - 7, np.abs(p[:, 2] - 2.6) - 1.1)), ink)
    s.add(print_(hat, lambda p: np.maximum(np.abs(p[:, 0] + 4) - 2.6, np.abs(p[:, 2] + 2.6) - 2.2)), ink)
    for z in (-0.9, -2.7, -4.5):
        s.add(print_(hat, lambda p, z=z: np.maximum(np.abs(p[:, 0] - 5) - 4, np.abs(p[:, 2] - z) - 0.45)), ink)
    for z, w in ((-8.6, 15), (-10.8, 18), (-13, 16)):
        s.add(print_(fold(27, 17, 160, -15), lambda p, z=z, w=w: np.maximum(np.maximum(np.abs(p[:, 0]) - w, 1.4 - np.abs(p[:, 0])), np.abs(p[:, 2] - z) - 0.5)), ink)


def traffic_cone(s):
    s.add(spun([(0, -16), (14, -16), (12.4, -12), (3.4, 20), (2.2, 21), (2.2, 18), (0, 18)]), ORANGE)
    s.add(box((0, 0, -16), (19, 19, 1.8), soft=0.8), ORANGE)
    s.add(spun([(0, -8), (11.9, -8), (8.0, 6), (0, 6)]), Finish("F4F4F4", 0.3, glow=0.15, amount=0.1))
    s.add(spun([(0, 10), (6.9, 10), (5.2, 15.8), (0, 15.8)]), Finish("F4F4F4", 0.3, glow=0.15, amount=0.1))


def tea_cosy(s):
    """Still on the teapot. Somebody will want that back."""
    china = Finish("F0ECE0", 0.2, second="C8C4B8")
    ribs = lambda p: 0.7 * np.cos(20 * np.arctan2(p[:, 1], p[:, 0]))
    body = lambda p: ball((0, 0, -10), (16, 16, 20))(p) + ribs(p) * np.clip(np.hypot(p[:, 0], p[:, 1]) / 12, 0, 1)
    s.add(both(body, lambda p: np.maximum(-15 - p[:, 2], np.abs((p[:, 2] + 19) % 8 - 4) * -1.0)), Finish("D8602A", 1.0, second="A83E14", grain=2))
    s.add(both(lambda p: body(p) - 0.25, lambda p: np.maximum(-15 - p[:, 2], np.abs((p[:, 2] + 15) % 8 - 4) - 1.5)), Finish("3E9A84", 1.0, second="1E6050", grain=2))
    s.add(ring((0, 0, -14.6), 14.6, 2.0), Finish("E8D8B0", 1.0, second="B8A070", grain=2))
    s.add(rough(ball((0, 0, 12.4), 5.4), 2.4, 1.4, 4), Finish("E8D8B0", 1.0, second="B8A070", grain=2))
    s.add(path(curve([(-13, 0, -8), (-20, 0, -7), (-23, 0, 0), (-27, 0, 3)], 9), [3.6, 3.4, 3.1, 2.8, 2.5, 2.3, 2.1, 2.0, 2.0]), china)
    s.add(ring((17, 0, -4), 6.4, 1.8, axis=1), china)
    s.add(spun([(0, -19), (11, -19), (12, -14), (0, -14)]), china)


# ---- Chests --------------------------------------------------------------------------------------

def torso(s, finish, sleeves=0.0, long=20.0, wide=14.0, neck=5.0, cuff=None, strap=4.4):
    """Something with holes for a head and two arms, as if there were somebody in it. Gives back its shape."""
    if sleeves:
        half = [(neck, long + 1), (wide - 1, long - 2.5), (wide + 0.5, long - 8), (wide - 1.6, long - 15), (wide - 1.6, -long)]
    else:
        half = [(neck - 0.4, long + 1), (neck + strap, long), (neck + strap - 0.4, long - 9), (wide - 0.4, long - 14), (wide - 1.2, -4), (wide - 0.6, -long)]
    flat = outline(half + [(-x, z) for x, z in half[::-1]])

    def cloth(p):
        folds = 0.35 * np.sin(p[:, 0] * 0.55 + 1.5 * np.sin(p[:, 2] * 0.12)) * np.clip((4 - p[:, 2]) / 20, 0, 1)
        deep = 6.6 - 2.4 * np.clip((p[:, 2] - long + 9) / 10, 0, 1) ** 2
        return smax(flat(p[:, [0, 2]]) - 1.2, np.abs(p[:, 1]) - deep + folds, 5) * 0.9
    shape = cloth
    for x in (-1, 1) if sleeves else ():
        a, b = V(x * (wide - 3), 0, long - 7), V(x * (wide + sleeves), 0, long - 9 - sleeves * 1.1)
        way = (b - a) / np.linalg.norm(b - a)
        arm = both(rod(a, b + way * 6, 5.6, 4.4), lambda p, b=b, way=way: (p - b) @ way - 3)
        shape = melt(shape, arm, 2.5)
        shape = cut(shape, rod(b, b + way * 9, 3.5))
        if cuff:
            s.add(cut(both(rod(a, b + way * 6, 6.0, 4.9), lambda p, b=b, way=way: np.abs((p - b) @ way - 1.6) - 1.7), rod(b - way * 9, b + way * 9, 3.6)), cuff)
    shape = cut(shape, ball((0, 1.5, long + 2.5), (neck, 8, 7.5 if strap > 3 else 12)))
    shape = cut(shape, both(box((0, 0, -long), (wide - 2.6, 4.6, 9), soft=3), lambda p: flat(p[:, [0, 2]]) + 1.0))
    s.add(shape, finish)
    return shape


def strip(s, shape, low, high, finish, out=0.4):
    """A band of another cloth, sewn on round it."""
    s.add(both(lambda p: shape(p) - out, lambda p: np.maximum(low - p[:, 2], p[:, 2] - high)), finish)


def big_coat(s):
    fur = Finish("D8C8A8", 1.0, second="9A8662", grain=3, amount=0.8)
    torso(s, Finish("4A3A2A", 0.95, second="2A1E12", grain=5), 11, 22, 17, 6, cuff=fur)
    s.add(rough(ring((0, 0, 20), 9, 4.4, squash=(1.1, 0.75)), 3, 1.4, 3), fur)
    s.add(rough(box((0, 0, -23), (18, 8.0, 2.6), soft=2), 3, 1.0), fur)
    s.add(box((0, 6.6, -3), (0.6, 0.8, 19)), INK)
    for z in (8, -1, -10):
        s.add(rod((-3, 7.4, z), (3, 7.4, z), 1.5), WOOD)
    for x in (-1, 1):
        s.add(box((x * 9.5, 6.8, -9), (4.4, 1.2, 5), soft=1), Finish("5E4A34", 0.95, second="3A2C1C"))


def personal_space(s):
    torso(s, Finish("7A8E4E", 1.0, second="4A5828", grain=2, amount=0.8), 10, 20, 15)
    s.add(box((0, 7, -2), (0.7, 0.8, 20)), INK)
    for k, z in enumerate((10, 2, -6, -14)):
        s.add(ball((2.6, 7, z), 1.5), GOLD)
    many(s, 11, lambda c, d, k: s.add(rod((15 * c, 5.6 * abs(d) + 1, 18 * d - 2), (22 * c, 11 * abs(d) + 2, 25 * d - 2), 1.6, 0.2), STEEL))


def nans_jumper(s):
    wool = Finish("A83A4A", 1.0, second="6E1E2C", grain=2, amount=0.8)
    cream = Finish("EFE4CC", 1.0, second="C8B894", grain=2)
    shape = torso(s, wool, 11, 20, 15, cuff=cream)
    strip(s, shape, -21.4, -18, cream)
    for z in (-14, -9):
        for x in range(-12, 13, 4):
            s.add(box((x, 6.4, z), (1.3, 0.9, 1.3), turn((0, 1, 0), 45)), cream)
    heart(s, 6.6, 3.5, 1.35, PINK)


def heart(s, y, z, size, finish, x=0.0):
    pts = [(0, -5), (4, -0.8), (4.9, 1.8), (4.2, 3.9), (2.4, 4.6), (0.7, 3.8), (0, 2.6)]
    pts += [(-a, b) for a, b in pts[1:-1][::-1]]
    flat = outline([(a * size, b * size) for a, b in pts])
    s.add(lambda p: smax(flat(p[:, [0, 2]] - V(x, z)) - 0.3, np.abs(p[:, 1] - y) - 1.2, 0.8), finish)


def gym_shirt(s):
    torso(s, Finish("30343C", 0.9, second="1A1C22"), 6, 19, 15, 6)
    s.add(rod((-7, 7, 4), (7, 7, 4), 1.1), WHITE)
    for x in (-8, 8):
        s.add(disc((x, 7, 4), 4, 1.1, axis=0), WHITE)
    s.add(box((9, 7.4, 15), (3, 0.4, 4), turn((0, 1, 0), 20)), PAPER)  # still has the tag on


def cardboard_box(s):
    s.add(cut(box((0, 0, -2), (18, 14, 17), soft=0.6), box((0, 0, 0), (16.8, 12.8, 20))), CARD)
    for x, a in ((-1, 32), (1, -32)):
        s.add(box((x * 23, 0, 19), (7, 14, 0.7), turn((0, 1, 0), a)), CARD)
    for x in (-6, 6):
        s.add(rod((x, 14.4, -8), (x, 14.4, 4), 1.2), INK)
        s.add(blade_at([(x - 4, 3), (x + 4, 3), (x, 9)], 14.4), INK)


def blade_at(points, y):
    f = blade(points, 0.8)
    return lambda p: f(p - V(0, y, 0))


def visible_effort(s):
    shape = torso(s, Finish("D8E028", 0.7, second="98A010"), 0, 20, 14, 6)
    tape = Finish("E8E8F0", 0.25, glow=0.3, amount=0.1)
    for z in (-12, -3):
        strip(s, shape, z - 1.8, z + 1.8, tape)
    for x in (-1, 1):
        s.add(both(lambda p: shape(p) - 0.4, lambda p, x=x: np.maximum(np.abs(p[:, 0] - x * 8.4) - 1.6, -1.6 - p[:, 2])), tape)
    s.add(box((0, 6.6, -6), (0.5, 0.8, 15)), INK)
    for x, z, r in ((-4, 7, 1.6), (4.4, 9, 1.3), (3.6, 3.4, 1.8), (-4.6, 1.4, 1.2)):  # that is sweat
        s.add(ball((x, 6.8, z), (r, 1.2, r)), lit("8FD0FF", 0.35), 0)
        s.add(rod((x, 6.8, z), (x, 6.8, z + r * 2.3), r * 0.75, 0.2), lit("8FD0FF", 0.35))


def just_a_vest(s):
    cotton = Finish("EDEAE2", 0.95, second="C6C1B4", grain=9)
    shape = torso(s, cotton, 0, 21, 14, 6.4, strap=2.4)
    strip(s, shape, -22, -20, Finish("CFCABC", 0.95, second="A8A294"), 0.25)
    s.add(ball((3, 6.8, -9), (2.2, 0.6, 1.7)), Finish("B88A4A", 0.9, second="8E6630"))  # tea
    s.add(ball((5.4, 6.6, -12.4), (1.0, 0.6, 0.9)), Finish("B88A4A", 0.9, second="8E6630"))


def potato_sack(s):
    jute = Finish("9A7A4A", 1.0, second="5E4624", grain=2, amount=0.9)
    spud = Finish("D0A860", 0.9, second="8E6A34", grain=4)
    # A sack with holes cut in it, tied at the waist with string, and not quite empty.
    shape = torso(s, jute, 0, 21, 16, 5)
    s.add(both(lambda p: shape(p) - 0.9 + 0.5 * np.sin(p[:, 0] * 1.3), lambda p: np.abs(p[:, 2] + 21) - 1.4), jute)
    strip(s, shape, -9, -7.4, STRING, 0.9)
    s.add(rod((2, 7.4, -8), (4, 9, -15), 0.8), STRING)
    s.add(rod((2, 7.4, -8), (-1, 9, -14), 0.8), STRING)
    s.add(ball((2, 7.6, -8), 1.6), STRING)
    s.add(rough(ball((0, 6.4, 3), (5.6, 1.2, 4.0)), 4, 0.5, 3), Finish("5A3E1E", 0.9, second="3E2810"))  # stamped on the front
    for x, z, r in ((9, -17, 3.6), (-10, -15.6, 3.0)):
        s.add(rough(ball((x, 6.8, z), (r * 1.25, r * 0.8, r)), 3, 0.5, int(r)), spud)


def apron(s):
    half = [(5.4, 18), (7, 17), (8, 8), (14.6, 3), (15, -20), (13, -22)]
    flat = outline(half + [(-x, z) for x, z in half[::-1]])
    bend = lambda p: p[:, 1] + 0.012 * p[:, 0] ** 2 - 0.5 * np.sin(p[:, 0] * 0.5) * np.clip(-p[:, 2] / 20, 0, 1)
    s.add(lambda p: np.maximum(flat(p[:, [0, 2]]) - 0.4, np.abs(bend(p)) - 1.0) * 0.9, WHITE)
    s.add(lambda p: np.maximum(np.maximum(np.abs(p[:, 0]) - 6, np.abs(p[:, 2] + 15) - 4), np.abs(bend(p) - 0.7) - 1.0) * 0.9, Finish("D4CEBE", 0.8, second="AAA492"))
    s.add(path(curve([(-6, 0, 17), (-6.6, -1, 23), (0, -2, 27), (6.6, -1, 23), (6, 0, 17)], 15), [0.9] * 15), Finish("3A6AB0", 0.8, second="24467A"))
    for x in (-1, 1):
        s.add(path(curve([(x * 14, -2, 2), (x * 19, -2, 3), (x * 22, -1, -3), (x * 21, 0, -11)], 10), [0.9] * 10), Finish("3A6AB0", 0.8, second="24467A"))
    for x, z, r, m in ((-5, 6, 3, RED), (7, -5, 4, Finish("6E4A1E", 0.6)), (-8, -8, 3.4, YELLOW), (2, 13, 2.2, GREEN), (10, -18, 2.4, RED)):
        s.add(rough(ball((x, 0.9 - 0.012 * x * x, z), (r, 0.9, r * 1.2)), 2, 0.5, int(r * 10)), m)


# ---- Hands and arms ------------------------------------------------------------------------------

def hand(s, x, finish, fingers=11.0, side=1, cuff=None, r=2.1, bare=None):
    """One glove, palm away from you. side is which way the thumb goes."""
    s.add(box((x, 0, -7), (6.2, 3.4, 8), soft=3), finish)
    s.add(ball((x, 0, 1), (7.0, 3.8, 6.5)), finish, 2)
    for k in range(4):
        at = x + (k - 1.5) * 3.6
        top = 3 + fingers - abs(k - 1.4) * 1.5
        s.add(rod((at, 0, 3), (at, 0, top), r, r * 0.85), finish, 0.7)
        if bare is not None:
            s.add(rod((at, 0, top), (at, 0, top + 6), r * 0.8, r * 0.7), bare)
    s.add(path([(x - side * 5, 0, -5), (x - side * 10, 1, 1), (x - side * 11, 1, 6)], [2.6, 2.2, 1.8]), finish, 1)
    s.add(ring((x, 0, -14), 5.4, 1.8, squash=(1, 0.65)), cuff or finish)


def pair(s, finish, **more):
    hand(s, -10, finish, side=1, **more)
    hand(s, 10, finish, side=-1, **more)


def digging_deeper(s):
    pair(s, LEATHER, cuff=GOLD)
    for x in (-10, 10):
        for k in range(4):
            at = x + (k - 1.5) * 3.6
            s.add(rod((at, 0, 12), (at, 2.6, 21), 1.9, 0.3), lit("FFB040", 0.5))
        s.add(rough(ball((x, 3, -2), (4.4, 1.8, 4)), 3, 0.8, 5), Finish("4A3220", 1.0, second="2A1A0E"))


def handshakes(s):
    pair(s, Finish("5A1E16", 0.45, second="30100A"), cuff=WHITE)
    for x in (-10, 10):
        s.add(disc((x + 5.8, 1, -14), 2, 0.9, axis=0), GOLD)


def oven_gloves(s):
    mitt = Finish("4E8EC8", 0.95, second="E8E4DA", grain=4, amount=0.7)
    for x, side in ((-11, 1), (11, -1)):
        s.add(box((x, 0, -2), (8.4, 4.4, 14), soft=4.2), mitt)
        s.add(ball((x, 0, 9), (8.4, 4.8, 8)), mitt, 2)
        s.add(path([(x - side * 6, 0, -4), (x - side * 11, 0, 3)], [4, 3.6]), mitt, 2)
        s.add(ring((x, 0, -15), 7.4, 1.6, squash=(1, 0.6)), RED)
        s.add(ring((x + side * 8, 0, -19), 2.4, 0.7, axis=1), RED)


def washing_up(s):
    pair(s, Finish("F0C82A", 0.35, second="C89A10"), fingers=12)
    for x, z in ((-13, 14), (-7, 8), (8, 16), (13, 5)):
        s.add(ball((x, 3.6, z), 2.3), Finish("DCEEF4", 0.1, glow=0.12, amount=0.1))


def fiddling(s):
    pair(s, Finish("4A4E56", 1.0, second="2A2C32", grain=2), fingers=3, bare=Finish("D8A07C", 0.6, second="A8704E"))


def one_glove(s):
    hand(s, 0, Finish("8E4A2E", 0.9, second="522612"), fingers=12, cuff=WHITE)


def socks_on_hands(s):
    for x, c, side in ((-9, RED, 1), (9, BLUE, -1)):
        sock = melt(path([(x, 0, -14), (x, 0, 0), (x, 0, 11)], [5.2, 6.4, 6.2]), rod((x - side * 4, 0, -3), (x - side * 9.4, 1, 4), 3.4, 2.8), 2.5)
        sock = cut(both(sock, lambda p: -17 - p[:, 2]), rod((x, 0, -24), (x, 0, -13), 4.2))
        toe = lambda p, x=x: 9.4 - p[:, 2] + 0.06 * (p[:, 0] - x) ** 2
        s.add(sock, WHITE)
        s.add(both(lambda p, sock=sock: sock(p) - 0.3, toe), c)
        s.add(both(lambda p, sock=sock: sock(p) - 0.3, lambda p, x=x, side=side: (p[:, 0] - x) * side + 7.6), c)
        for z in (-15.8, -12.6, -9.4):
            s.add(both(lambda p, sock=sock: sock(p) - 0.5, lambda p, z=z: np.abs(p[:, 2] - z) - 0.9), c)


def braces(s):
    """The trouser kind."""
    for x in (-1, 1):
        s.add(path([(x * 3, 0, 20), (x * 6, 1, 6), (x * 10, 0, -14)], [2.4, 2.4, 2.4]), RED)
        s.add(box((x * 10.4, 0, -17), (3, 1.4, 3.4), soft=0.6), GOLD)
        s.add(box((x * 7.4, 2.4, 0), (3, 0.9, 1.6), turn((0, 1, 0), -x * 12)), GOLD)
    s.add(box((0, 0, 19), (5, 1.6, 4), soft=1), LEATHER)


def sweatbands(s):
    towel = Finish("C8302A", 1.0, second="8A1A16", grain=2)
    for x in (-10, 10):
        s.add(spun([(6.8, -6), (8.4, -5.6), (9.0, 0), (8.4, 5.6), (6.8, 6), (6.4, 0)], (x, 0, 0), 0.6), towel)
        for z in (-2.4, 2.4):
            s.add(spun([(8.6, z - 0.9), (9.9, z - 0.8), (9.9, z + 0.8), (8.6, z + 0.9)], (x, 0, 0)), WHITE)
        star = [(np.sin(k * np.pi / 5) * (3.6 if k % 2 == 0 else 1.5), np.cos(k * np.pi / 5) * (3.6 if k % 2 == 0 else 1.5)) for k in range(10)]
        s.add(moved(blade(star, 1.2), (x, 9.9, 0)), YELLOW)  # awarded to himself


def two_watches(s):
    for x, m, f in ((-9, LEATHER, "FFFFFF"), (9, BLACK, "9CFFB0")):
        s.add(cut(disc((x, 0, 0), 8.2, 4, axis=2, soft=0.5), disc((x, 0, 0), 7.2, 6)), m)
        s.add(disc((x, 8.6, 0), 6.4, 1.8, axis=1, soft=0.6), GOLD if m is LEATHER else STEEL)
        s.add(disc((x, 10.4, 0), 5.2, 0.5, axis=1), lit(f, 0.25))
        s.add(rod((x, 11, 0), (x, 11, 3.6), 0.5), INK)
        s.add(rod((x, 11, 0), (x + (2.6 if x < 0 else -2.6), 11, -1), 0.5), INK)


def arm_bands(s):
    """Blown up as far as they will go."""
    for x in (-11, 11):
        for z in (-4.4, 4.4):
            s.add(ring((x, 0, z), 7.2, 4.5), ORANGE, 0.5)
        s.add(spun([(8, -0.7), (11.2, -0.7), (11.2, 0.7), (8, 0.7)], (x, 0, 0)), Finish("FFD070", 0.4))
        s.add(rod((x + 3, 10, 5), (x + 4, 14, 6), 1.3, 1.1), WHITE)
        s.add(ball((x + 4.2, 14.8, 6.2), 1.7), WHITE)
        s.add(ball((x - 3.6, 10.6, 4.4), (3.0, 1.2, 1.7)), YELLOW)  # a fish, or a duck
        s.add(ball((x - 6.4, 9.4, 4.4), (1.2, 1.0, 1.7)), YELLOW)
        s.add(ball((x - 2.0, 11.7, 4.8), 0.5), INK)


def roll_tubes(s):
    inside = Finish("8E6A3E", 0.95, second="6A4C28", grain=10)
    for x in (-9, 9):
        s.add(spun([(5.9, -14), (7, -14), (7, 14), (5.9, 14)], (x, 0, 0)), CARD)
        s.add(spun([(5.3, -13.8), (6.1, -13.8), (6.1, 13.8), (5.3, 13.8)], (x, 0, 0)), inside)
        # The seam goes round and round.
        s.add(lambda p, x=x: np.maximum(np.abs(np.hypot(p[:, 0] - x, p[:, 1]) - 7) - 0.3, np.maximum(np.abs((p[:, 2] + np.arctan2(p[:, 1], p[:, 0] - x) * 14 / (2 * np.pi)) % 14 - 7) - 0.45, np.abs(p[:, 2]) - 13.8)) * 0.6, inside)
    s.add(both(spun([(7, -12), (8, -12), (8, 2), (7, 2)], (9, 0, 0)), lambda p: -p[:, 1] - 3), WHITE)  # the last sheet
    s.add(lambda p: np.maximum(np.abs(p[:, 0] - 9 - 7.4 - 0.4 * np.sin(p[:, 2] * 0.5)) - 0.5, np.maximum(np.abs(p[:, 2] + 7) - 9 , np.abs(p[:, 1] + 0.5) - 5)) * 0.8, WHITE)


# ---- Legs and feet -------------------------------------------------------------------------------

def trousers(s, finish, long=36.0, r=6.0, end=5.0, belt=None):
    """Two legs you could put a foot through, and a waist to match."""
    hem = 18 - long - end
    legs = [path([(x * 5, 0, 13), (x * 7, 0, -2), (x * 8.5, 0, 17 - long), (x * 8.6, 0, hem - 8)], [r + 0.6, r, end, end]) for x in (-1, 1)]
    shape = melt(melt(legs[0], legs[1], 1.5), box((0, 0, 14), (11.4, 6.4, 5), soft=3.4), 2)
    shape = both(shape, lambda p: hem - p[:, 2])
    for x in (-1, 1):
        shape = cut(shape, rod((x * 8.6, 0, hem - 8), (x * 8.2, 0, hem + 6), end - 1.2))
        s.add(cut(disc((x * 8.6, 0, hem + 1.1), end + 0.5, 1.1, soft=0.4), disc((x * 8.6, 0, hem), end - 1.2, 4)), finish)
    waist = lambda p: np.maximum((np.hypot(p[:, 0] / 9.6, p[:, 1] / 5.0) - 1) * 5.0, 12 - p[:, 2])
    s.add(cut(shape, waist), finish)
    s.add(ring((0, 0, 19), 10, 1.7, squash=(1, 0.58)), belt or finish)


def leaving_early(s):
    trousers(s, Finish("2A2E3A", 0.8, second="14161E"), belt=LEATHER)
    for x in (-1, 1):
        for z in (-14, -7):
            s.add(path([(x * 14, -2, z), (x * 21, -4, z + 1)], [0.9, 0.2]), lit("BFD8FF", 0.6))
    s.add(box((5, 6.8, 11), (4, 0.6, 2.4), turn((0, 1, 0), 10)), PAPER)
    s.add(box((5, 7.4, 11), (2.6, 0.4, 0.5), turn((0, 1, 0), 10)), GREEN)


def leg_day(s):
    trousers(s, Finish("8E2AA8", 0.5, second="4A1060", grain=6), r=5.4, end=3.6)
    for x in (-1, 1):
        s.add(ball((x * 7.4, 0, 1), (7, 6.6, 9)), Finish("8E2AA8", 0.5, second="4A1060", grain=6), 3)
        s.add(path([(x * 12, 2, 12), (x * 13.6, 3, 0), (x * 10, 2, -17)], [1, 1, 1]), Finish("40FFC0", 0.4, glow=0.4))


def many_pockets(s):
    khaki = Finish("8A7E54", 0.95, second="5A5030")
    trousers(s, khaki, r=6.6, end=6)
    for x in (-1, 1):
        for z, y in ((8, 6), (0, 6.6), (-9, 6.4), (-16, 5.6)):
            s.add(box((x * 7.6, y, z), (3.4, 1.8, 3.2), soft=0.8), Finish("766A42", 0.95, second="4A4026"))
            s.add(box((x * 7.6, y + 1.8, z + 1.6), (3.6, 0.5, 1.2)), khaki)
        s.add(box((x * 14.4, 0, -4), (1.6, 3.4, 4), soft=0.8), khaki)
    s.add(rod((9, 8, 3), (10, 8, 10), 0.9), RED)
    s.add(rod((-6, 8, -6), (-6.6, 8, 0), 0.8), YELLOW)


def bus_joggers(s):
    trousers(s, GREY, r=6.4, end=4.4, belt=WHITE)
    for x in (-1, 1):
        s.add(path([(x * 11.8, 0, 12), (x * 13.4, 0, -2), (x * 13.2, 0, -18)], [1.0, 1.0, 1.0]), WHITE)
        s.add(ring((x * 8.5, 0, -20), 4.2, 1.6), GREY)
        s.add(rod((x * 1.4, 7, 17), (x * 2, 8, 8), 0.7), WHITE)


def corduroys(s):
    trousers(s, Finish("8E5A2A", 0.95, second="5E3614"), r=6.4, end=6)
    for x in (-1, 1):
        for k in range(-2, 3):
            s.add(path([(x * 6 + k * 2.3, 5.9 - abs(k) * 0.9, 12), (x * 7.2 + k * 2.3, 5.8 - abs(k) * 0.9, -2), (x * 8.5 + k * 2.2, 5.6 - abs(k) * 0.9, -19)], [0.8, 0.8, 0.8]), Finish("B87A3E", 0.95, second="8E5A2A"))


def shin_pads(s):
    for x in (-9, 9):
        away = lambda p, x=x: np.hypot(p[:, 0] - x, p[:, 1] + 3)
        face = lambda p, x=x: outline([(-6.4, -17), (6.4, -17), (7.4, 8), (5, 17), (-5, 17), (-7.4, 8)])(p[:, [0, 2]] - V(x, 0))
        s.add(lambda p, away=away, face=face: smax(np.abs(away(p) - 8.6) - 1.3, np.maximum(face(p), -p[:, 1]), 0.8), WHITE)
        for k in (-3.4, 0, 3.4):
            s.add(lambda p, away=away, x=x, k=k: np.maximum(np.maximum(np.abs(away(p) - 9.8) - 0.8, np.abs(p[:, 0] - x - k) - 0.8), np.maximum(np.abs(p[:, 2] - 3) - 10, -p[:, 1])), Finish("CFCABC", 0.8, second="A8A294"))
        for z in (-12, 11.6):
            s.add(both(spun([(9.2, z - 1.5), (10.4, z - 1.5), (10.4, z + 1.5), (9.2, z + 1.5)], (x, -3, 0)), lambda p: -p[:, 1] - 12), GREEN)
    s.add(rough(ball((-7, 6.6, 1), (4.0, 1.4, 5)), 4, 0.4), Finish("5E4028", 1.0))  # somebody's boot
    s.add(rough(ball((11.4, 6.6, -6), (3.0, 1.4, 2.6)), 4, 0.4), Finish("5E4028", 1.0))


def yesterdays(s):
    trousers(s, Finish("5E6A5A", 1.0, second="38423A", grain=6, amount=0.8), r=6.4, end=5.6, belt=LEATHER)
    for x, z, r, m in ((-7, -4, 3, Finish("7E4A1E", 0.6)), (8, -12, 2.4, RED), (5, 6, 2, YELLOW)):
        s.add(rough(ball((x, 6, z), (r, 1, r)), 2, 0.5, int(r * 9)), m)


def shorts(s):
    trousers(s, Finish("F0843A", 0.8, second="38A0C8", grain=7, amount=0.8), long=18, r=7.4, end=8)
    for x in (-1, 1):
        s.add(rod((x * 1.4, 7, 17), (x * 2.4, 8, 9), 0.7), WHITE)
    for x, z in ((-13, -10), (0, -14), (13, -9), (6, -19), (-7, -20)):
        s.add(ball((x, 0, z), 1.3), lit("E8F4FF", 0.4))  # snow


def footprint(x, turned=0.0):
    """The outline of a foot seen from above, toes towards you."""
    rot = turn((0, 0, 1), turned)

    def f(p):
        q = (p - V(x, 0, 0)) @ rot
        q = q * V(1, 1, 0)
        return melt(rod((0, -8.5, 0), (0, -6, 0), 5.0), melt(rod((0, -6, 0), (0, 5, 0), 4.6, 6.0), rod((0, 5, 0), (0, 8.5, 0), 6.0, 5.2), 1.5), 1.5)(p=q)
    return f


def shoe(s, x, finish, sole=INK, top=0.0, toe=-5.6, high=None, turned=0, thick=3.0, heel=0.0, inside=None, r=5.2):
    """One shoe, pointing at you, hollow, on a sole its own shape. With high it is a boot up to there. Gives back its shape."""
    rot, foot = turn((0, 0, 1), turned), footprint(x, turned)
    spot = lambda p: (p - V(x, 0, 0)) @ rot

    def upper(p):
        y = spot(p)[:, 1]
        t = np.clip((5 - y) / 9, 0, 1)
        return smax(foot(p), p[:, 2] - toe - (top - toe) * t * t * (3 - 2 * t), 4.0) * 0.85
    shape = upper
    if high is not None:
        shape = melt(shape, both(moved(rod((0, -6.5, -10), (0, -7, high + 9), r, r * 1.08), (x, 0, 0), rot), lambda p: p[:, 2] - high), 3)
        shape = cut(shape, moved(rod((0, -6.7, -4), (0, -7, high + 9), r - 1.3, r * 1.08 - 1.3), (x, 0, 0), rot))
    else:
        shape = cut(shape, lambda p: np.maximum((np.hypot(spot(p)[:, 0] / 3.9, (spot(p)[:, 1] + 6.4) / 6.0) - 1) * 3.9, -9.5 - p[:, 2]))
    shape = both(shape, lambda p: -13 - p[:, 2])
    s.add(shape, finish)
    if inside:
        s.add(both(lambda p: foot(p) + 1.2, lambda p: np.abs(p[:, 2] + 10) - 1.2), inside)
    s.add(lambda p: smax(foot(p) - 0.9, np.abs(p[:, 2] + 12.6 + thick / 2) - thick / 2, 0.7), sole)
    if heel:
        s.add(lambda p: smax(np.maximum(foot(p) - 0.9, spot(p)[:, 1] + 3), np.abs(p[:, 2] + 12.4 + thick + heel / 2) - heel / 2 - 0.2, 0.5), sole)
    return shape


def laces(s, x, shape, spots, finish, r=0.7, wide=3.2):
    """Over the top of a shoe, wherever that is."""
    zs = np.linspace(-14, 30, 220)

    def rest(u, y):
        inside = shape(np.stack([np.full(220, x + u), np.full(220, y), zs], -1)) < 0
        return zs[inside].max() if inside.any() else -10.0
    for y in spots:
        line = [(x + u, y + 0.35 * abs(u), rest(u, y) + 0.2) for u in np.linspace(-wide, wide, 7)]
        s.add(path(line, [r] * 7), finish)


def wellies(s):
    rubber = Finish("2E8E3E", 0.3, second="145020")
    for x in (-9, 9):
        shape = shoe(s, x, rubber, high=17, sole=lit("FF7A28", 0.8), r=5.8, top=2, toe=-4)
        strip(s, shape, 13.6, 17, Finish("F0E040", 0.4), 0.35)
        s.add(both(lambda p, shape=shape: shape(p) - 0.35, lambda p: np.maximum(p[:, 2] + 9 + 1.3 * np.sin(p[:, 0] * 1.3 + p[:, 1]), -12.6 - p[:, 2])), lit("FFB040", 0.6))  # it only comes up to here


def trainers(s):
    canvas = Finish("F2F0EA", 0.8, second="C8C4B8")
    for x in (-9, 9):
        shape = shoe(s, x, canvas, sole=ORANGE, top=0.6, toe=-5.6, thick=3.4, inside=INK)
        laces(s, x, shape, (0.8, 3.2, 5.6), Finish("E8641E", 0.7, second="A8420A"))
        s.add(both(lambda p, shape=shape: shape(p) - 0.35, lambda p, x=x: np.abs(p[:, 1] + 1.5 + (p[:, 2] + 6) * 0.7) - 1.3), ORANGE)
        for z, y in ((-10, -22), (-6, -26), (-2, -22)):
            s.add(rod((x, -15, z), (x, y, z), 1.0, 0.2), lit("9CD8FF", 0.6))


def toe_slippers(s):
    felt = Finish("A8629C", 1.0, second="6E3862", grain=3)
    for x in (-9, 9):
        shape = shoe(s, x, felt, sole=LEATHER, top=-2.5, toe=-3.6, thick=2.0, inside=Finish("E8D8C8", 1.0, second="C0A890", grain=2))
        s.add(both(lambda p, shape=shape: shape(p) - 0.7, lambda p: 6.6 - p[:, 1]), STEEL)
        for k in (-1, 0, 1):
            s.add(ball((x + 3.4 * k, 8.0, -4.6 - 0.8 * abs(k)), 0.9), IRON)
        s.add(rough(ball((x, 2.6, -2.4), 3.0), 2, 0.8, 4), PINK)
        s.add(ring((x, -6.4, -3.0), 5.0, 1.4, squash=(0.9, 1.15)), WHITE)


def clogs(s):
    wood = Finish("D8A050", 0.6, second="A8702A", grain=8)
    for x in (-9, 9):
        shape = shoe(s, x, wood, sole=wood, top=-1.5, toe=-3.4, thick=2.2, heel=1.6, inside=Finish("8A5A24", 0.8, second="5E3A12"))
        s.add(path(curve([(x, 11, -8), (x, 15, -6), (x, 17.6, -1)], 6), [5.0, 4.2, 3.4, 2.6, 1.8, 0.9]), wood, 2)
        for a in range(5):
            c, d = np.cos(a * 1.2566 + 0.3), np.sin(a * 1.2566 + 0.3)
            s.add(ball((x + 2.0 * c, 7.4 + 2.0 * d, -2.9), (1.5, 1.5, 1.0)), RED)
        s.add(ball((x, 7.4, -2.5), (1.3, 1.3, 1.0)), YELLOW)


def flip_flops(s):
    """One of them has very nearly come off."""
    for x, c in ((-9, BLUE), (9, BLUE)):
        foot = footprint(x)
        s.add(lambda p, foot=foot: smax(foot(p) - 1.2, np.abs(p[:, 2] + 12) - 1.8, 0.6), c)
        s.add(lambda p, foot=foot: smax(foot(p) - 0.8, np.abs(p[:, 2] + 9.8) - 0.7, 0.4), YELLOW)
        for d in (-1, 1):
            s.add(path(curve([(x, 8.4, -9.4), (x, 7.4, -6.4), (x + d * 3.4, 2, -4.4), (x + d * 6.2, -4.4, -10)], 11), [1.0, 1.1, 1.2, 1.4, 1.5, 1.6, 1.6, 1.6, 1.5, 1.4, 1.3]), Finish("E84A2A", 0.5, second="A82A10"))


def stompy_boots(s):
    hide = Finish("3A3A42", 0.45, 0.2, second="1C1C22", grain=8)
    for x in (-10, 10):
        shape = shoe(s, x, hide, high=14, r=5.8, top=2, toe=-3.6, thick=3.6, heel=2.0)
        s.add(both(lambda p, shape=shape: shape(p) - 0.6, lambda p: 7.4 - p[:, 1]), IRON)
        strip(s, shape, 12, 15, LEATHER, 0.5)
        for z in (-1, 3.4, 7.8):
            s.add(both(lambda p, shape=shape: shape(p) - 0.7, lambda p, z=z: np.maximum(np.abs(p[:, 2] - z) - 0.9, -5 - p[:, 1])), STEEL)
        for y in range(-10, 13, 5):
            s.add(both(lambda p, foot=footprint(x): foot(p) - 1.5, lambda p, y=y: np.maximum(np.abs(p[:, 1] - y) - 1.3, np.abs(p[:, 2] + 14.4) - 1.4)), INK)


def left_shoes(s):
    leather = Finish("7A3E1E", 0.3, second="42200C")
    for x in (-9, 9):
        shape = shoe(s, x, leather, sole=INK, turned=16, top=0, toe=-5.2, thick=2.2, heel=2.0, inside=Finish("C8A070", 0.8, second="8E6A40"))
        laces(s, x, shape, (0.6, 2.8), STRING, 0.6, 2.8)
        s.add(both(lambda p, shape=shape: shape(p) - 0.3, lambda p, x=x: np.abs((p[:, 1] - 6.4) - 0.28 * (p[:, 0] - x)) - 0.5), Finish("4A240E", 0.3, second="2A1206"))


def carrier_bags(s):
    bag = Finish("F2F1EC", 0.35, second="CFCDC4", grain=9)
    for x, seed in ((-10, 1), (10, 8)):
        crumple = lambda f, seed=seed: chiselled(f, 6, 1.6, seed)
        shape = melt(path([(x, 6, -11), (x, -5, -9), (x, -6, 2)], [6.0, 6.4, 3.8]), rod((x, -6, 5), (x, -6, 13), 3.4, 7.0), 1.0)
        s.add(crumple(both(cut(shape, ball((x, -6, 17), (6, 6, 7))), lambda p: p[:, 2] - 13)), bag)
        for d in (-1, 1):  # the handles, tied
            s.add(path(curve([(x + d * 1.4, -1.6, 3.6), (x + d * 6, 0, 7.4), (x + d * 7.6, 0.6, 3.6), (x + d * 1.4, -1.0, 3.2)], 9), [1.1] * 9), bag)
        s.add(ball((x, -1.4, 3.6), 2.0), bag)
        s.add(both(lambda p, shape=shape: shape(p) - 0.9, lambda p, x=x: np.maximum(np.maximum(np.abs(p[:, 0] - x) - 3.6, np.abs(p[:, 2] + 6.4) - 1.5), 1 - p[:, 1])), BLUE)


# ---- Rings and necklaces -------------------------------------------------------------------------

def band(s, metal=GOLD, r=12.0, thick=2.6):
    s.add(ring((0, 0, -6), r, thick, axis=1), metal)


def leeching(s):
    band(s, IRON)
    skin = Finish("5A2434", 0.15, second="2A0E18", grain=4)
    line = curve([(-10, 1, 0), (-9.4, 1, 8), (-3, 0, 14), (6, 0, 13.4), (11.6, 1, 7), (11.6, 2, 0.4)], 15)
    fat = [2.6, 2.7, 3.0, 3.4, 4.0, 4.6, 5.0, 5.2, 5.0, 4.6, 4.0, 3.3, 2.6, 1.9, 1.2]
    s.add(path(line, fat), skin)
    for k in range(1, 14):
        way = line[k + 1] - line[k - 1]
        way /= np.linalg.norm(way)
        s.add(moved(ring((0, 0, 0), fat[k] - 0.35, 0.8), line[k], np.stack([np.cross((0, 1, 0), way), (0, 1, 0), way], -1)), Finish("7E3848", 0.2, second="4A1826"))
    s.add(ball((-10, 1.4, -1.4), (3.0, 3.0, 2.2)), lit("FF3040", 0.6))
    for x in (-1, 1):
        s.add(ball((-9 + 1.8 * x, 3.4, 4.4), 1.2), WHITE)
        s.add(ball((-9 + 1.8 * x, 4.4, 4.4), 0.6), INK)


def top_shelf(s):
    band(s, STEEL)
    for x in (-6, 6):
        s.add(rod((x, 0, 6), (x * 0.7, 0, 26), 1.3), WOOD)
    for z in (10, 15, 20, 25):
        s.add(rod((-5.4, 0, z), (5.4, 0, z), 1.1), WOOD)


def right_all_along(s):
    band(s)
    s.add(path([(0, 0, 6), (0, 0, 15), (0, 0, 24)], [4.0, 3.4, 2.8]), Finish("E0A888", 0.6, second="B87858"))
    s.add(ball((-3.6, 0, 8), (3, 3.4, 3.4)), Finish("E0A888", 0.6, second="B87858"), 1)
    s.add(ball((3.6, 0, 8), (3, 3.4, 3.4)), Finish("E0A888", 0.6, second="B87858"), 1)


def press_up(s):
    band(s, IRON, thick=3.4)
    s.add(rod((-9, 0, 11), (9, 0, 11), 1.4), STEEL)
    for x in (-10, 10):
        s.add(disc((x, 0, 11), 5.4, 2, axis=0, soft=0.6), INK)


def vegetable(s):
    band(s)
    s.add(rod((0, 0, 6), (0, 0, 13), 2.6), Finish("9CC870", 0.7))
    for x, y, z in ((0, 0, 19), (-5, 1, 16), (5, -1, 16), (-2, 4, 17), (3, 3, 19)):
        s.add(rough(ball((x, y, z), 4.4), 2, 1.2, int(z + x)), GREEN, 0.6)


def one_fact(s):
    band(s, STEEL)
    s.add(box((-5, 0, 13), (6, 1.2, 7), turn((0, 0, 1), 18), soft=0.5), BLUE)
    s.add(box((5, 0, 13), (6, 1.2, 7), turn((0, 0, 1), -18), soft=0.5), BLUE)
    s.add(box((-4.6, 1.4, 13), (5, 0.8, 6), turn((0, 0, 1), 18)), PAPER)
    s.add(box((4.6, 1.4, 13), (5, 0.8, 6), turn((0, 0, 1), -18)), PAPER)
    s.add(rod((5, 3.6, 12), (5, 3.6, 16), 0.9), RED)
    s.add(ball((5, 3.6, 9.4), 1.0), RED)


def star_jump(s):
    band(s)
    star = [(np.sin(k * np.pi / 5) * (12 if k % 2 == 0 else 5), 15 + np.cos(k * np.pi / 5) * (12 if k % 2 == 0 else 5)) for k in range(10)]
    s.add(blade(star, 3), lit("FFD84A", 0.6))


def nothing_ring(s):
    band(s, GREY)
    s.add(cut(disc((0, 0, 9), 5, 2.4, axis=1, soft=0.8), disc((0, 1.6, 9), 3.6, 2.4, axis=1)), GREY)


def hung(s, cord=STRING, drop=0.0):
    """A string to go round a neck, meeting at z = 2."""
    line = curve([(0, 0, 2 - drop), (-7, 0, 7), (-12, 0, 14), (-11.6, 0, 21), (-6.4, 0, 25.4), (0, 0, 26.6), (6.4, 0, 25.4), (11.6, 0, 21), (12, 0, 14), (7, 0, 7), (0, 0, 2 - drop)], 41)
    s.add(path(line, [0.9] * 41), cord)


def loyalty_card(s):
    hung(s)
    s.add(box((0, 0, -9), (15, 1.0, 9.6), soft=0.7), ORANGE)
    for k in range(10):
        x, z = -10.4 + 5.2 * (k % 5), -6 - 7 * (k // 5)
        s.add(disc((x, 1.3, z), 2.0, 0.5, axis=1), WHITE if k < 9 else lit("FFE860", 1.0))


def energy_drink(s):
    hung(s, STEEL)
    s.add(disc((0, 0, -10), 6.4, 10, soft=1), Finish("20E0A0", 0.25, 0.6, second="0A7050", grain=30))
    s.add(disc((0, 0, 0.6), 5.4, 0.9), STEEL)
    s.add(path([(2, 6.6, -3), (-2.4, 6.8, -9), (2.4, 6.8, -10), (-2, 6.6, -17)], [1.0, 1.6, 1.6, 0.4]), lit("FFF060", 1.0))


def breakfast(s):
    hung(s)
    s.add(disc((0, 0, -10), 13, 1.2, axis=1, soft=0.6), WHITE)
    s.add(rough(ball((-3, 1.8, -8), (6, 1.0, 5.4)), 4, 0.8, 3), Finish("F8F6EE", 0.5))
    s.add(ball((-3, 2.6, -8), 2.5), Finish("FFB81E", 0.4))
    s.add(path([(3, 2.4, -15), (8, 2.4, -11)], [2.2, 2.2]), Finish("9A4A28", 0.6, second="6A2A14"))
    s.add(ball((-6, 2.2, -16), (3, 1.4, 1.8)), Finish("E86A2A", 0.6))


def library_card(s):
    hung(s)
    s.add(box((0, 0, -9), (14, 0.9, 9), soft=0.6), PAPER)
    s.add(box((0, 1.0, -3), (14, 0.4, 2.4)), BLUE)
    for z in (-8, -11, -14):
        s.add(box((3, 1.0, z), (8, 0.3, 0.7)), INK)
    s.add(box((-9, 1.0, -11), (3, 0.4, 4)), Finish("C89A7A", 0.8))


def taking_part(s):
    for x in (-1, 1):
        s.add(box((x * 5, 0, 13), (3, 0.8, 13), turn((0, 1, 0), x * 22)), BLUE if x < 0 else RED)
    s.add(disc((0, 0, -9), 11, 1.8, axis=1, soft=0.8), Finish("B87A48", 0.4, 0.8, second="7A4A24"))
    for x in (-1, 1):
        s.add(ball((x * 3.6, 2, -7), 1.1), INK)
    s.add(rod((-4, 2, -13), (4, 2, -13), 0.8), INK)  # it is not smiling


def lanyard(s):
    hung(s, BLUE)
    s.add(box((0, 0, 0), (1.6, 1.2, 2.4), soft=0.5), STEEL)
    s.add(box((0, 0, -13), (9, 0.9, 11), soft=0.7), PLASTIC)
    s.add(ball((0, 1.0, -10), (3, 0.7, 3.6)), Finish("D8A07C", 0.6))
    s.add(both(ball((0, 1.0, -18), (6, 0.7, 5)), lambda p: p[:, 2] + 14.6), INK)
    s.add(box((0, 1.1, -4), (6, 0.4, 1.1)), RED)


# ---- Potions, books and scrolls ------------------------------------------------------------------

REDDISH, BLUISH = Finish("FF2A2A", 0.15, glow=0.55, second="A00010", grain=6), Finish("3A78FF", 0.15, glow=0.6, second="1028A0", grain=6)


def sip(s):
    """A tumbler with a mouthful left in it."""
    s.add(spun([(0, -14), (8.2, -14), (8.4, -11.4), (0, -11.4)], soft=0.4), GLASS)
    s.add(spun([(0, -11.4), (8.4, -11.4), (8.9, -4), (0, -4)], soft=0.4), REDDISH)
    s.add(spun([(8.0, -3.6), (9.0, -3.6), (10.4, 14), (9.4, 14)], soft=0.4), GLASS)
    s.add(path([(-3, -2, -5), (6.4, 4, 24)], [1.1, 1.1]), Finish("F4F4F4", 0.4, second="E0E0E0"))
    for z in (4, 9, 14, 19, 23):  # a straw, for something to do
        t = (z + 5) / 29
        s.add(ball((-3 + 9.4 * t, -2 + 6 * t, z), (1.35, 1.35, 1.0)), RED)


def mug(s, inside=REDDISH, outside=WHITE):
    s.add(spun(vessel([(10.4, -13), (11, -12), (11, 13)], 1.6), soft=0.2), outside)
    s.add(disc((0, 0, 7), 9.8, 1.4), inside)
    s.add(cut(ring((13, 0, 0), 6.6, 1.9, axis=1, squash=(0.9, 1.1)), disc((0, 0, 0), 10, 20)), outside)
    f = Sculpt()
    heart(f, 11, 0, 1.25, RED)
    s.add(both(f.parts[0][0], lambda p: np.hypot(p[:, 0], p[:, 1]) - 11.9), RED)


def jug(s):
    s.add(spun([(0, -16), (9.4, -16), (13, -9), (13.4, -3), (10.6, 4), (8.4, 7.4), (0, 7.4)], soft=0.3), REDDISH)
    s.add(spun([(0, -17.6), (9.4, -17.6), (9.8, -15.4), (0, -15.4)], soft=0.3), GLASS)
    # A neck that opens out, with a lip to pour from.
    lip = lambda p: p * V(1, 1, 1) - V(-1, 0, 0) * (np.clip((p[:, 2:] - 9) / 9, 0, 1) ** 2 * np.clip(-p[:, :1] / 8, 0, 1) * 4.5)
    s.add(lambda p: spun([(7.6, 6.8), (8.9, 6.8), (8.0, 11), (8.6, 14.4), (10.4, 18), (9.4, 18.4), (7.4, 14.6), (6.8, 11)], soft=0.3)(lip(p)) * 0.8, GLASS)
    s.add(path(curve([(8.4, 0, 14), (15, 0, 14.6), (18.6, 0, 8), (17, 0, 0), (11.6, 0, -4.4)], 15), [1.7] * 15), GLASS)


def big_bucket(s):
    tin = Finish("9CA4AC", 0.4, 0.8, second="6A7078")
    s.add(spun([(0, -14), (12, -14), (17, 13), (15.7, 13), (11, -11), (0, -11)], soft=0.2), tin)
    for z, r in ((13, 16.8), (4, 15.4), (-7, 13.4), (-13.6, 12.2)):
        s.add(ring((0, 0, z), r, 1.1 if z > 10 else 0.7), tin)
    s.add(roughened(disc((0, 0, 9), 15.4, 2), lambda p: 0.7 * noise(p, 5, 3) * (p[:, 2] > 9), 0.7), REDDISH)
    for x, y in ((-6, 3), (4, 5), (8, -3)):
        s.add(ball((x, y, 11), (2.4, 2.4, 1.7)), REDDISH)
    s.add(both(ring((0, 0, 11), 17.6, 1.0, axis=1), lambda p: 11 - p[:, 2]), STEEL)
    for x in (-1, 1):
        s.add(ball((x * 17, 0, 11), 2.2), STEEL)


def thimble(s):
    tin = Finish("C3CAD3", 0.3, 0.9, second="8C949E", grain=9)
    s.add(spun([(0, -15), (5.6, -15), (7.6, -12.4), (10, 8), (8.7, 8), (6.6, -11), (0, -11)], soft=0.2), tin)
    s.add(spun([(8.9, 6.6), (10.8, 6.6), (10.8, 9.4), (8.9, 9.4)], soft=0.4), STEEL)
    for z in (-9, -5, -1, 3):  # dimples, to stop the needle
        r = 8.0 + (z + 9) * 0.115
        many(s, 14, lambda c, d, k: s.add(ball((r * np.cos(k * 0.4488 + z), r * np.sin(k * 0.4488 + z), z), (0.95, 0.95, 0.95)), Finish("6E7680", 0.4, 0.8)))
    s.add(disc((0, 0, 5.4), 9.2, 1.0), BLUISH)


def cup(s):
    s.add(spun(vessel([(5, -8.4), (6, -6.8), (10.6, -3), (13.2, 2), (14.2, 8)], 1.3, 3), soft=0.3), WHITE)
    s.add(spun([(5, -8.4), (5.6, -8.4), (5.4, -6), (4.6, -6)], soft=0.4), WHITE)
    s.add(disc((0, 0, 4.4), 12.6, 0.9), BLUISH)
    s.add(cut(ring((15.4, 0, 1), 4.8, 1.5, axis=1), spun([(0, -7), (6, -7), (10, -3), (12.8, 2), (13.4, 9), (0, 9)])), WHITE)
    s.add(spun([(0, -10.4), (7, -10.4), (17, -7.4), (17, -6.6), (7, -8.8), (0, -8.8)], soft=0.3), WHITE)


def flask(s):
    s.add(spun([(0, -16), (13.6, -16), (15, -13.6), (14, -10), (4.6, 5.4), (0, 5.4)], soft=0.3), BLUISH)
    s.add(spun([(3.2, 5.4), (4.6, 5.4), (4.2, 8), (4.2, 17), (3.2, 17)], soft=0.2), GLASS)
    s.add(ring((0, 0, 17), 4.0, 1.3), GLASS)
    for x, z in ((2, 21), (-2, 25)):
        s.add(ball((x, 0, z), 2.2 if z < 24 else 1.5), BLUISH)
    s.add(box((0, 11.0, -6.6), (5.4, 1.6, 3.8), turn((1, 0, 0), 32), soft=0.3), PAPER)
    for z in (-8.2, -6):
        s.add(box((0, 12.2 - (z + 6.6) * 0.62, z + 0.6), (3.6, 0.7, 0.5), turn((1, 0, 0), 32)), INK)


def barrel(s):
    s.add(cut(ball((0, 0, 0), (17, 17, 26)), lambda p: 17 - np.abs(p[:, 2])), Finish("7A4A22", 0.7, second="3E220C", grain=7))
    for z in (-11, 11):
        s.add(ring((0, 0, z), 15.4, 1.3), IRON)
    s.add(disc((0, 0, 17), 11, 1.4), BLUISH)
    s.add(rod((0, 15, -6), (0, 21, -6), 1.8), GOLD)
    s.add(ball((0, 21, -10), (1.4, 1.4, 2)), BLUISH)


def book(s):
    s.add(box((0, 0, 0), (13.4, 4.4, 17), soft=0.6), PAPER)
    for y in (-1, 1):
        s.add(box((-0.6, y * 5, 0), (15, 1.1, 18.6), soft=0.6), Finish("5A2A6E", 0.6, second="2E1040", grain=6))
    s.add(both(disc((-14, 0, 0), 6, 18.6), lambda p: p[:, 0] + 13.6), Finish("5A2A6E", 0.6, second="2E1040", grain=6))
    for x in (-1, 1):
        for z in (-1, 1):
            s.add(box((x * 13 - 0.6, 6, z * 16.6), (2.4, 0.8, 2.4), soft=0.4), GOLD)
    s.add(ring((0, 6, 0), 7, 0.9, axis=1), GOLD)


def scroll(s):
    s.add(lambda p: np.maximum(np.abs(p[:, 1] - 1.6 * np.sin(p[:, 2] * 0.16)) - 0.8, np.maximum(np.abs(p[:, 0]) - 12 + 0.7 * noise(p, 4, 3), np.abs(p[:, 2]) - 15)) * 0.8, PAPER)
    for z in (-16, 16):
        s.add(rod((-12.5, 0, z), (12.5, 0, z), 3.4), PAPER)
        for x in (-1, 1):
            s.add(ball((x * 15, 0, z), 2.2), Finish("5A2A6E", 0.4))
    for z in (8, 4, 0):
        s.add(box((0, 1.6 * np.sin(z * 0.16) + 0.9, z), (8, 0.4, 0.6)), INK)


WEAPONS_FOUND = {
    "PlanningPermission": planning_permission, "RudeAwakening": rude_awakening, "CutlassOfRevenueAndCustoms": cutlass_revenue,
    "BaguetteThreeDaysOld": baguette, "CricketBatOfReasonableForce": cricket_bat, "SlightlyBetterStick": better_stick,
    "FryingPanOfBreakfast": frying_pan, "StabbyThing": stabby_thing, "AStick": a_stick, "AnotherStick": another_stick, "TableLeg": table_leg,
    "TheReplyAll": reply_all, "LongDistanceRelationship": long_distance, "OfficeElasticBandIndustrial": elastic_band,
    "BowOfStretchingTheTruth": stretching_truth, "BendyStickWithAmbitions": bendy_stick, "CatapultOfBrokenWindows": catapult,
    "StickWithString": stick_with_string, "RulerAndARubberBand": ruler_band,
    "UnexpectedItem": bagging_area, "StickOfShockingBehaviour": shocking_stick, "StickThatThinksItsClever": clever_stick,
    "UmbrellaOfSuddenWeather": umbrella, "GlowstickFromAFestival": glowstick, "WandBatteriesIncluded": battery_wand,
    "LongStick": long_stick, "DampSparkler": damp_sparkler}

STUFF = {
    "HatOfNotDyingOnce": not_dying, "HatOfFiveMoreMinutes": five_minutes, "ThinkingCapSomeAssemblyRequired": thinking_cap,
    "HelmetOfWalkingIntoThings": walking_into_things, "BucketWithEyeHoles": bucket, "BobbleHatOfBasicSums": bobble_hat,
    "CyclingHelmetOfSmugness": cycling_helmet, "PaperHat": paper_hat, "TrafficCone": traffic_cone, "TeaCosy": tea_cosy,
    "BigCoat": big_coat, "CardiganOfPersonalSpace": personal_space, "JumperOfNansApproval": nans_jumper,
    "TShirtFromAGymYouNeverWentTo": gym_shirt, "CardboardBoxThisWayUp": cardboard_box, "VestOfVisibleEffort": visible_effort,
    "JustAVest": just_a_vest, "PotatoSack": potato_sack, "ApronOfPreviousMeals": apron,
    "GlovesOfDiggingYourselfDeeper": digging_deeper, "GlovesOfFirmHandshakes": handshakes, "OvenGlovesOfHandlingIt": oven_gloves,
    "WashingUpGlovesOfGrip": washing_up, "FingerlessGlovesOfFiddling": fiddling, "OneGlove": one_glove, "SocksWornOnTheHands": socks_on_hands,
    "BracesButTheTrouserKind": braces, "SweatbandsOfUnearnedConfidence": sweatbands, "TwoWatchesOfBeingOnTime": two_watches,
    "ArmBandsOfStayingAfloat": arm_bands, "ToiletRollTubes": roll_tubes,
    "TrousersOfLeavingEarly": leaving_early, "LeggingsOfNeverSkippingLegDay": leg_day, "TrousersWithFarTooManyPockets": many_pockets,
    "JoggersOfRunningForTheBus": bus_joggers, "CorduroysOfSoundingClever": corduroys, "ShinPadsOfGettingKicked": shin_pads,
    "YesterdaysTrousers": yesterdays, "ShortsInThisWeather": shorts,
    "WelliesOfNotMindingTheLava": wellies, "TrainersOfBeingLate": trainers, "SteelToeSlippers": toe_slippers, "ClogsOfStubbornness": clogs,
    "FlipFlopsOfQuestionableSpeed": flip_flops, "BigStompyBoots": stompy_boots, "TwoLeftShoes": left_shoes, "CarrierBagsTiedAtTheAnkle": carrier_bags,
    "RingOfLeechingOffYourMates": leeching, "RingOfReachingTheTopShelf": top_shelf, "RingOfBeingRightAllAlong": right_all_along,
    "RingOfOnePressUp": press_up, "RingOfOneVegetable": vegetable, "RingOfOneFact": one_fact, "RingOfOneStarJump": star_jump,
    "RingOfAbsolutelyNothing": nothing_ring,
    "LoyaltyCardOnAString": loyalty_card, "ThirdEnergyDrinkOnAChain": energy_drink, "AmuletOfHavingEatenBreakfast": breakfast,
    "LibraryCardOnAString": library_card, "MedalForTakingPart": taking_part, "LanyardOfMildAuthority": lanyard,
    "SipOfFeelingSlightlyBetter": sip, "MugOfFeelingBetter": mug, "JugOfFeelingMuchBetter": jug, "BucketOfFeelingMarvellous": big_bucket,
    "ThimbleOfThinking": thimble, "CupOfThinking": cup, "FlaskOfThinkingHard": flask, "BarrelOfOverthinking": barrel,
    "Book": book, "Scroll": scroll}


# The second hundred. Each of these files takes what it needs from here, so they have to come last.
import stuff_held  # noqa: E402  weapons, hats, rings, and what hangs round a neck
import stuff_worn  # noqa: E402  everything made of cloth, and shoes
import stuff_god  # noqa: E402  the top tier

WEAPONS_FOUND.update(stuff_held.WEAPONS_FOUND)
WEAPONS_FOUND.update(stuff_god.WEAPONS_FOUND)
STUFF.update(stuff_held.STUFF)
STUFF.update(stuff_worn.STUFF)
STUFF.update(stuff_god.STUFF)


def make(name):
    s = Sculpt()
    weapon = name in WEAPONS_FOUND
    (WEAPONS_FOUND if weapon else STUFF)[name](s)
    # Find out how big it is first, on a coarse grid.
    side = np.arange(-108, 109, 4.0)
    grid = np.stack(np.meshgrid(side[abs(side) < 60], side[abs(side) < 60], side, indexing="ij"), -1).reshape(-1, 3)
    near = grid[s.field(grid) < 4.5]
    low, high = near.min(0) - 3, near.max(0) + 3
    return s.carve(low, high, 0.8 if weapon else 0.5, 2300)
