"""The map a boss carries. Everything else there is to find is in stuff.py."""
from weapons import *

PARCHMENT = Finish("D9C08A", 0.85, second="8E6C3A", grain=6, amount=0.7)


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


THINGS = {"Map": floor_map}


def make(name):
    s, low, high = THINGS[name]()
    return s.mesh(low, high, 0.55, 2200)
