"""Landing gear for the small ships. A piece of the hull slides away in two halves, there is a proper hole behind it, and a leg comes down out of that.

Each ship with legs is made twice: whole, for when they are up, and with the holes in it, for when they are not. The halves that slide are cut out of the hull
itself, so nothing shows when they are shut. Each leg is a model of its own, with its hinge in the middle, pointing straight down. The game moves them all:
the list is in World/SpaceWorld.cpp.

There is no runway out here, so there are no wheels. A flat foot, with a magnet in it to hold on to a deck that is moving.
"""
import parts as P
from shipkit import Paint, Ship, V

STEEL = Paint("a4a9ab", 0.9, 0.26)
BRIGHT = Paint("dfe3e4", 0.95, 0.12)
NIGHT = Paint("2b3237", 0.42, 0.40, vary=0.04)
CARBON = Paint("15191c", 0.45, 0.42)
LINING = Paint("5d6466", 0.35, 0.5, vary=0.05)
RED = Paint("b8321f", 0.05, 0.5)
LAMP = Paint("ffd9a0", 0, 0.5, 0.9)


def leg(long, thick, foot):
    """long is from the hinge to the deck."""
    s = Ship(8, tile=3.0)
    for y in (-1, 1):
        s.turned((0, y * thick * 2.1, 0), (0, y, 0), [(0, 0), (0, thick * 1.5), (thick * 0.8, thick * 1.5), (thick * 0.8, 0)], STEEL, sides=16)
    s.tube([(0, -thick * 2.2, 0), (0, thick * 2.2, 0)], thick * 0.9, CARBON, sides=12)
    knee = -long * 0.56
    # The outer half, the bright half that slides in it, and a brace behind
    s.turned((0, 0, 0), (0, 0, -1), [(0, thick * 0.9), (-knee * 0.15, thick * 1.35), (-knee * 0.92, thick * 1.25), (-knee, thick * 1.45), (-knee * 1.05, thick * 1.45), (-knee * 1.05, thick * 0.7)], NIGHT, sides=18)
    s.tube([(0, 0, knee), (0, 0, -long + 0.16)], thick * 0.72, BRIGHT, sides=14)
    s.tube([(-thick * 2.4, 0, -0.06), (-thick * 0.8, 0, knee * 0.92)], thick * 0.42, STEEL, sides=10)
    # Two links at the back that stop the foot turning
    s.tube([(-thick * 1.3, 0, knee), (-thick * 3.0, 0, (knee - long + 0.2) / 2), (-thick * 0.9, 0, -long + 0.2)], thick * 0.34, STEEL, sides=8)
    s.tube([(thick * 1.3, thick * 0.8, -0.1), (thick * 1.35, thick * 0.9, knee), (thick * 0.8, thick * 0.5, -long + 0.22)], thick * 0.16, RED, sides=6)
    # The foot, with a joint over it
    s.turned((0, 0, -long + 0.22), (0, 0, -1), [(-0.06, thick * 0.7), (-0.02, thick * 1.2), (0.08, thick * 1.2), (0.10, thick * 0.8)], STEEL, sides=16)
    s.turned((0, 0, -long), (0, 0, 1), [(0, 0), (0, foot), (0.035, foot * 1.04), (0.075, foot * 0.92), (0.12, foot * 0.42), (0.14, 0)], [CARBON, CARBON, STEEL, NIGHT, NIGHT], sides=24)
    return s


def bay(s, at, long, foot, top):
    """Where a leg lives: cut out of the hull s, with a lining, pipes and a lamp. at is the hinge, and top is how far up it goes. Gives back the two halves of hull."""
    x0, x1 = at[0] - long - 0.10, at[0] + 0.24
    wide = foot + 0.03
    doors = []
    for side in (-1, 1):
        y = sorted((at[1], at[1] + side * wide))
        door = s.hole((x0, y[0], at[2] - 0.55), (x1, y[1], at[2] - 0.02))
        door.backed(LINING, 0.03)
        doors.append(door)
    mid, half = (x0 + x1) / 2, (x1 - x0) / 2
    # The lining goes down as far as the hull does, which is not the same everywhere, so it is in strips that each stop at the skin
    skin = lambda x, y: max([p[2] for d in doors for q in d.quads for p in q if abs(p[0] - x) < 0.22 and abs(p[1] - y) < 0.06] or [at[2] - 0.3])
    steps = 9
    for side in (-1, 1):
        y = at[1] + side * wide
        for k in range(steps):
            a, b = x0 + (x1 - x0) * k / steps, x0 + (x1 - x0) * (k + 1) / steps
            s.quad(V(a, y, skin(a, y)), V(b, y, skin(b, y)), V(b, y, top), V(a, y, top), LINING if k % 2 else NIGHT, out=V(0, -side, 0))
            if k % 2:
                s.block((a, y - side * 0.015, (top + skin(a, y)) / 2), (0.018, 0.015, (top - skin(a, y)) / 2 * 0.92), STEEL)
        s.tube([(x0 + 0.08, y - side * 0.035, top - 0.05), (x1 - 0.08, y - side * 0.035, top - 0.05)], 0.022, P.GUTS[side > 0], sides=6)
    for x, out in ((x0, 1), (x1, -1)):
        low = min(skin(x, at[1]), skin(x, at[1] + wide), skin(x, at[1] - wide))
        s.quad(V(x, at[1] - wide, low), V(x, at[1] + wide, low), V(x, at[1] + wide, top), V(x, at[1] - wide, top), NIGHT, out=V(out, 0, 0))
    s.quad(V(x0, at[1] - wide, top), V(x1, at[1] - wide, top), V(x1, at[1] + wide, top), V(x0, at[1] + wide, top), NIGHT, out=V(0, 0, -1))
    for k in range(5):
        s.block((x0 + (k + 0.5) * half * 0.4, at[1], top - 0.015), (0.03, wide * 0.94, 0.015), LINING)
    s.block((x1 - 0.06, at[1], top - 0.03), (0.02, wide * 0.55, 0.02), LAMP)
    s.block((mid, at[1] + wide * 0.5, top - 0.03), (half * 0.5, 0.012, 0.012), LAMP)
    return doors


def fitted(make, name, legs, reach):
    """The ship with its legs down: itself with the holes in it, six pieces of hull that slide, and the legs."""
    def go():
        s = make()
        said = []
        k = 0
        for at, long, thick, foot, top in legs:
            for door in bay(s, at, long, foot, top):
                said.append(door.save("%sDoor%d" % (name, k), reach=0.4, rays=32))
                k += 1
        for which, (at, long, thick, foot, top) in enumerate(legs[:2]):
            said.append(leg(long, thick, foot).save(name + ("LegNose", "LegMain")[which], reach=0.5, rays=48))
        s.jets, s.solid = [], []
        return "\n".join([s.save(name + "Open", reach=reach, rays=64)] + said)
    return go


# The hinge, how long the leg is, how thick, how big its foot is, and how high up the hole goes. The feet are 2.6 metres below the middle of the ship, which is
# the same number as the Floor in Mission/Stalls.h. The halves of the hull sink in a little and go round to the side: how high up the middle of that
# is, for each leg, is only in World/SpaceWorld.cpp, with everything else that moves
ULYSSES = [((3.60, 0, -0.52), 2.08, 0.075, 0.28, -0.18), ((-2.05, 1.68, -0.38), 2.22, 0.090, 0.28, -0.04), ((-2.05, -1.68, -0.38), 2.22, 0.090, 0.28, -0.04)]
CHIRON = [((4.20, 0, -0.68), 1.92, 0.085, 0.30, -0.32), ((-1.60, 1.62, -0.34), 2.26, 0.090, 0.28, 0.0), ((-1.60, -1.62, -0.34), 2.26, 0.090, 0.28, 0.0)]


def every():
    import fighters
    import ships
    return {"UlyssesOpen": fitted(fighters.ulysses, "Ulysses", ULYSSES, 1.8), "ChironOpen": fitted(ships.chiron, "Chiron", CHIRON, 1.6)}


ALL = every()
