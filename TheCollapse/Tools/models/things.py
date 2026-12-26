"""Things you find: charms, the map, a potion. Each stands about 40 tall, centred on the origin."""
from weapons import *

CLOTH = Finish("6A2E22", 0.9, second="34130E", grain=5)
PARCHMENT = Finish("D9C08A", 0.85, second="8E6C3A", grain=6, amount=0.7)


def gloves():
    s = Sculpt()
    for side in (-1, 1):
        at = side * 9
        s.add(box((at, 0, -9), (6.4, 5.0, 7), soft=3), LEATHER)
        s.add(ring((at, 0, -15), 6.2, 1.9, squash=(1, 0.8)), IRON)
        s.add(ball((at, 0, 1), (7.2, 5.0, 7.5)), LEATHER, 2.0)
        for k in range(4):
            x = at + (k - 1.5) * 3.7
            top = 13 - abs(k - 1.4) * 1.6
            s.add(rod((x, 0, 4), (x, 1.5, top), 2.1, 1.7), LEATHER, 0.8)
            s.add(ball((x, 3.0, 6), (2.0, 1.6, 2.0)), IRON)
        s.add(path([(at - side * 6, 1, -4), (at - side * 11, 2, 2), (at - side * 11.5, 2, 6)], [2.4, 2.1, 1.6]), LEATHER, 1.0)
    return s, (-26, -9, -20), (26, 9, 17)


def hares_foot():
    fur = Finish("B79A76", 0.95, second="6E5236", grain=3, amount=0.8)
    s = Sculpt()
    s.add(rough(path([(0, 0, 9), (0, 1, -2), (1, 5, -11), (1, 9, -16)], [5.0, 5.6, 5.4, 4.0]), 2.4, 0.7, 2), fur)
    for x in (-2.2, 0.8, 3.8):
        s.add(path([(x, 9, -17), (x, 13, -19)], [1.6, 0.4]), BLACK)
    s.add(disc((0, 0, 11), 5.9, 3.0, soft=1), GOLD)
    s.add(ring((0, 0, 17), 3.0, 1.0, axis=1), GOLD)
    return s, (-9, -9, -23), (10, 16, 23)


def belt():
    s = Sculpt()
    s.add(lambda p: np.maximum(np.abs(np.hypot(p[:, 0], p[:, 1] * 1.25) - 17) - 1.7, np.abs(p[:, 2]) - 5.4), Finish("6E4326", 0.75, second="2E1A0E", grain=5))
    s.add(cut(box((0, 14.6, 0), (8.5, 2.2, 8), soft=1), box((0, 14.6, 0), (4.6, 4, 4.4))), GOLD)
    s.add(box((0, 15, 0), (1.2, 2.6, 5.5), soft=0.6), GOLD)
    for a in range(0, 360, 30):
        c, d = np.cos(np.radians(a)), np.sin(np.radians(a))
        if not 60 < a < 120:
            s.add(ball((18.6 * c, 14.9 * d, 0), 1.6), IRON)
    return s, (-22, -19, -10), (22, 19, 10)


def owl_charm():
    jade = Finish("4E8E72", 0.35, 0.1, second="1C4234", grain=5)
    eye = Finish("FFD24A", 0.3, glow=0.9, amount=0.0)
    s = Sculpt()
    s.add(ball((0, 0, -3), (9.5, 7, 13)), jade)
    s.add(ball((0, 0, 9), (9, 7, 7.5)), jade, 2)
    for x in (-1, 1):
        s.add(ball((x * 3.9, 5.4, 9.6), (3.9, 2.4, 3.9)), GOLD)
        s.add(ball((x * 3.9, 7.0, 9.6), 2.3), eye)
        s.add(path([(x * 6, 0, 13), (x * 8.4, 0, 19)], [2.8, 0.4]), jade)
        s.add(ball((x * 8.8, 0, -4), (3.4, 5, 10)), Finish("2E6450", 0.4, second="123026"), 0.5)
    s.add(path([(0, 7, 8), (0, 9.4, 5)], [1.7, 0.3]), GOLD)
    s.add(ring((0, 0, 20), 3, 0.9, axis=1), GOLD)
    return s, (-14, -9, -18), (14, 12, 26)


def leech_tooth():
    blood = Finish("C01020", 0.2, glow=0.35, second="500008", grain=4)
    s = Sculpt()
    s.add(path([(0, 0, 11), (2, 0, 2), (1, 0, -8), (-5, 0, -19)], [6.0, 5.0, 3.4, 0.4]), BONE)
    s.add(path([(5, 3, 8), (6.2, 3.4, 0), (3.2, 2.6, -9), (-2, 1, -16)], [1.3, 1.6, 1.3, 0.8]), blood)
    s.add(disc((0, 0, 12), 7.0, 2.8, soft=1), BLACK)
    s.add(ring((0, 0, 18), 3.2, 1.0, axis=1), BLACK)
    return s, (-10, -9, -22), (11, 9, 24)


def lantern():
    flame = Finish("FFD27A", 0.5, glow=1.0, second="FF8A28", grain=6)
    s = Sculpt()
    s.add(disc((0, 0, -15), 10, 2.4, soft=1), BLACK)
    s.add(disc((0, 0, -11), 8, 2.0, soft=1), IRON)
    s.add(ball((0, 0, -1), (5.4, 5.4, 8)), flame)
    for a in range(0, 360, 60):
        c, d = np.cos(np.radians(a)), np.sin(np.radians(a))
        s.add(rod((8.2 * c, 8.2 * d, -12), (8.2 * c, 8.2 * d, 10), 1.0), BLACK)
    s.add(rod((0, 0, 10), (0, 0, 17), 10, 3.2), BLACK)
    s.add(ring((0, 0, 21), 5, 1.1, axis=1), IRON)
    return s, (-13, -13, -20), (13, 13, 29)


def feather():
    hot = Finish("FF7A1A", 0.5, glow=0.8, second="FFD650", grain=5, amount=0.9)
    s = Sculpt()
    pts = [(0, -22), (3, -12), (8, -4), (10, 6), (8, 16), (2, 24), (-5, 20), (-8, 10), (-7, 0), (-3, -11)]
    s.add(cut(blade(pts, 1.6), lambda p: np.abs((p[:, 2] + np.abs(p[:, 0]) * 1.1) % 7 - 3.5) - 0.5 - 0.0 * p[:, 0] + np.where(np.abs(p[:, 0]) < 4.5, 5, 0)), hot)
    s.add(path([(1, 0, -26), (0.6, 0, -6), (0, 0, 20)], [1.3, 1.1, 0.4]), Finish("FFF0B0", 0.4, glow=0.9, amount=0))
    return s, (-12, -5, -29), (13, 5, 28)


def crown():
    ruby = Finish("FF2040", 0.15, glow=0.6, amount=0.0)
    s = Sculpt()

    def band(p):
        r = np.hypot(p[:, 0], p[:, 1])
        a = np.arctan2(p[:, 1], p[:, 0])
        top = 2 + 11 * np.abs(((a / (2 * np.pi) * 7) % 1) - 0.5) * 2
        return np.maximum(np.maximum(np.abs(r - 14 - p[:, 2] * 0.12) - 1.4, p[:, 2] - top), -8 - p[:, 2]) * 0.7
    s.add(band, GOLD)
    s.add(ring((0, 0, -7), 13.4, 1.9), GOLD)
    for k in range(7):
        a = k * 2 * np.pi / 7
        s.add(ball((15.6 * np.cos(a), 15.6 * np.sin(a), 13.6), 2.0), GOLD)
        b = a + np.pi / 7
        s.add(ball((14.6 * np.cos(b), 14.6 * np.sin(b), -2), 2.5), ruby)
    return s, (-20, -20, -11), (20, 20, 18)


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


def potion():
    red = Finish("FF2A2A", 0.15, glow=0.55, second="A00010", grain=6)
    s = Sculpt()
    s.add(ball((0, 0, -6), (11, 11, 10.5)), red)
    s.add(rod((0, 0, 3), (0, 0, 11), 3.6, 3.4), Finish("B8D0D8", 0.1, 0.1), 1.5)
    s.add(ring((0, 0, 10), 3.8, 1.2), GOLD)
    s.add(rod((0, 0, 11), (0, 0, 16), 3.0, 2.6), WOOD)
    return s, (-14, -14, -20), (14, 14, 20)


THINGS = {"DiggersGloves": gloves, "HaresFoot": hares_foot, "OxhideBelt": belt, "OwlCharm": owl_charm, "LeechTooth": leech_tooth,
          "DeepLantern": lantern, "PhoenixFeather": feather, "BuriedCrown": crown, "Map": floor_map, "Potion": potion}


def make(name):
    s, low, high = THINGS[name]()
    return s.mesh(low, high, 0.55, 2200)
