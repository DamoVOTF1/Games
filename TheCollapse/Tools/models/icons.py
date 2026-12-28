"""Draws the pictures used on the screen: one of each weapon, item and spell, on a clear background."""
from PIL import Image

from world import *

PICTURES = os.path.join(OUT, "..", "Textures")


def draw(mesh, size, yaw, tilt, roll=0.0, fill=0.92, glow=1.2):
    """A small ray tracer. The first axis is flipped because Unreal is left-handed."""
    v, n, f = mesh.v * V(-1, 1, 1), mesh.n * V(-1, 1, 1), mesh.f
    y, t, r = np.radians([yaw, tilt, roll])
    fwd = -V(np.sin(y) * np.cos(t), np.cos(y) * np.cos(t), np.sin(t))
    right = np.cross(fwd, (0, 0, 1.0))
    right /= np.linalg.norm(right)
    up = np.cross(right, fwd)
    right, up = right * np.cos(r) + up * np.sin(r), up * np.cos(r) - right * np.sin(r)
    x, z = v @ right, v @ up
    middle = right * (x.max() + x.min()) / 2 + up * (z.max() + z.min()) / 2
    span = max(np.ptp(x), np.ptp(z)) / fill
    big = size * 3
    a = (np.arange(big) + 0.5) / big - 0.5
    gx, gz = np.meshgrid(a * span, -a * span)
    start = middle + gx.reshape(-1, 1) * right + gz.reshape(-1, 1) * up - fwd * 2000
    way = np.broadcast_to(fwd, start.shape).astype(np.float32)
    scene = rtcs.EmbreeScene()
    TriangleMesh(scene, v[f].astype(np.float32))
    got = scene.run(start.astype(np.float32), way, output=1)
    hit = got["primID"] >= 0
    tri = f[got["primID"][hit]]
    u, w = got["u"][hit][:, None], got["v"][hit][:, None]

    def at(values):
        return values[tri[:, 0]] * (1 - u - w) + values[tri[:, 1]] * u + values[tri[:, 2]] * w
    p, look = at(v), at(mesh.look)
    nor = at(n)
    nor /= np.linalg.norm(nor, axis=-1, keepdims=True)
    colour, metal, rough_ = look[:, :3], look[:, 4:5], np.clip(look[:, 5:6], 0.12, 1)
    out = colour * (0.30 + 0.16 * nor[:, 2:3])
    for spot, light in ((right * -0.6 + up * 0.9 - fwd * 0.9, (3.0, 2.6, 2.1)), (right * 1.0 + up * 0.3 + fwd * 0.3, (0.8, 1.1, 1.9))):
        spot = spot / np.linalg.norm(spot)
        lit = np.clip(nor @ spot, 0, 1)[:, None]
        half = spot - fwd
        half /= np.linalg.norm(half)
        a2 = rough_ ** 4
        near = np.clip(nor @ half, 0, 1)[:, None] ** 2
        shine = a2 / (np.pi * (near * (a2 - 1) + 1) ** 2) * 0.25
        out = out + (colour * (1 - 0.5 * metal) * 0.75 + (0.04 + colour * metal) * shine * 1.6) * lit * np.array(light)
    out = out + look[:, 3:4] * colour * glow
    picture = np.zeros((big * big, 4))
    picture[hit, :3] = np.clip(out / (1 + out * 0.28), 0, 1) ** (1 / 2.2)
    picture[hit, 3] = 1
    picture[:, :3] *= picture[:, 3:4]
    picture = picture.reshape(size, 3, size, 3, 4).mean((1, 3))
    alpha = picture[..., 3:4]
    picture[..., :3] = np.where(alpha > 0, picture[..., :3] / np.maximum(alpha, 1e-6), 0)
    return Image.fromarray((picture * 255).round().astype("uint8"))


# ---- What each spell looks like -------------------------------------------------------------------

def spark():
    s = Sculpt()
    bolt = Finish("A8D8FF", 0.3, glow=1.0, amount=0)
    s.add(path([(-8, 0, 20), (4, 0, 6), (-5, 0, 3), (8, 0, -20)], [2.0, 4.4, 4.0, 0.5]), bolt)
    for a in range(0, 360, 72):
        c, d = np.cos(np.radians(a + 20)), np.sin(np.radians(a + 20))
        s.add(path([(11 * c, 0, 11 * d), (16 * c - 2 * d, 0, 16 * d + 2 * c), (21 * c, 0, 21 * d)], [1.5, 1.2, 0.3]), Finish("5AA0FF", 0.3, glow=0.9, amount=0))
    return s


def flare():
    s = Sculpt()
    s.add(ball((0, 0, 0), 9), Finish("FFF6D8", 0.3, glow=1.0, amount=0))
    for k in range(12):
        a = k * np.pi / 6
        far = 23 if k % 2 == 0 else 16
        s.add(rod((11 * np.cos(a), 0, 11 * np.sin(a)), (far * np.cos(a), 0, far * np.sin(a)), 2.4, 0.4), Finish("FFD070", 0.3, glow=0.9, amount=0))
    return s


def heal():
    s = Sculpt()
    leaf = Finish("5FE08A", 0.4, glow=0.5, second="1E8A48", grain=6)
    for x in (-1, 1):
        s.add(ball((x * 7.5, 0, 6), (10, 6, 10)), leaf, 2)
    s.add(rod((0, 0, 2), (0, 0, -19), 12, 1.0), leaf, 4)
    for half in ((2.4, 2, 7), (7, 2, 2.4)):
        s.add(box((0, 11, 4), half, soft=1), Finish("F4FFF4", 0.4, glow=0.9, amount=0))
    return s


def fireball():
    s = Sculpt()
    s.add(rough(ball((-5, 0, -5), 11), 6, 1.4, 2), Finish("FFE08A", 0.4, glow=1.0, second="FF8A20", grain=7, amount=0.9))
    for a, l in ((45, 30), (22, 22), (68, 22), (0, 14), (90, 14)):
        c, d = np.cos(np.radians(a)), np.sin(np.radians(a))
        s.add(rough(path([(-5 + 6 * c, 0, -5 + 6 * d), (-5 + l * 0.6 * c, 1, -5 + l * 0.6 * d), (-5 + l * c, 0, -5 + l * d)], [8, 5, 0.6]), 5, 1.0, a), Finish("FF6A18", 0.4, glow=1.0, second="D82A06", grain=6, amount=0.8))
    return s


def shatter():
    s = Sculpt()
    rng = np.random.default_rng(6)
    for k in range(16):
        a = k * np.pi / 8 + rng.uniform(-0.15, 0.15)
        s.add(crystal((5 * np.cos(a), rng.uniform(-3, 3), 5 * np.sin(a)), (np.cos(a), rng.uniform(-0.2, 0.5), np.sin(a)), rng.uniform(13, 23), rng.uniform(2.2, 4.2)), ICE if k % 3 else ICEGLOW)
    s.add(ball((0, 0, 0), 6), ICEGLOW)
    return s


def meteor():
    s = Sculpt()
    molten(s, ball((-7, 0, -7), 12.5), 9, 1.7, 5)
    for a, l in ((45, 38), (30, 30), (60, 30)):
        c, d = np.cos(np.radians(a)), np.sin(np.radians(a))
        s.add(rough(path([(-7 + 9 * c, 0, -7 + 9 * d), (-7 + l * 0.6 * c, 0, -7 + l * 0.6 * d), (-7 + l * c, 0, -7 + l * d)], [9, 5, 0.6]), 6, 1.2, a), MAGMA)
    return s


def shine(colour, glow=1.0):
    return Finish(colour, 0.3, glow=glow, amount=0)


def zigzag(s, x, colour, size=1.0, thick=3.4):
    s.add(path([(x - 6 * size, 0, 22 * size), (x + 3 * size, 0, 5 * size), (x - 4 * size, 0, 3 * size), (x + 6 * size, 0, -21 * size)], [thick * 0.5, thick, thick * 0.9, 0.5]), shine(colour))


def cloud(s, colour, at=12):
    for x, z, r in ((-13, 0, 8), (-3, 5, 10.5), (9, 3, 9), (16, -2, 6), (2, -2, 9)):
        s.add(rough(ball((x, 0, at + z), (r, r * 0.8, r * 0.8)), 6, 0.8, int(r)), Finish(colour, 1.0, glow=0.12, second="5A6478", grain=9), 2)


def greater_heal():
    s = heal()
    for k in range(8):
        a = k * np.pi / 4 + np.pi / 8
        s.add(rod((21 * np.cos(a), 0, 21 * np.sin(a)), (26 * np.cos(a), 0, 26 * np.sin(a)), 1.8, 0.6), shine("B8FFC8", 0.9))
    return s


def ice_bolt():
    s = Sculpt()
    s.add(crystal((-14, 0, -14), (1, 0, 1), 46, 6.4), ICE)
    s.add(crystal((-9, 3, -3), (1, 0.1, 0.8), 20, 3), ICEGLOW)
    s.add(crystal((-3, -3, -9), (0.8, -0.1, 1), 20, 3), ICEGLOW)
    for a, l in ((-14, 5), (-20, -4), (-5, -20)):
        s.add(rod((a, 0, l), (a - 5, 0, l - 5), 1.2, 0.3), shine("BFF4FF", 0.9))
    return s


def ice_rain():
    s = Sculpt()
    cloud(s, "9AA8C0")
    for x, z in ((-14, -4), (-5, -10), (4, -4), (13, -9)):
        s.add(crystal((x + 3, 0, z + 3), (-0.35, 0, -1), 15, 2.8), ICEGLOW)
    return s


def lightning_hands():
    s = Sculpt()
    skin = Finish("E8B890", 0.6, second="B0785A")
    for x in (-1, 1):
        s.add(box((x * 15, 0, -11), (6, 4, 7), soft=3), skin)
        for k in range(4):
            s.add(rod((x * (11 + 3 * k), 0, -6), (x * (8 + 3.6 * k), 0, 6 - abs(k - 1) * 1.6), 1.9, 1.5), skin, 0.6)
        s.add(rod((x * 10, 0, -10), (x * 5, 0, -4), 2.0, 1.6), skin, 0.6)
    s.add(path([(-8, 2, 8), (-3, 2, 14), (0, 2, 7), (4, 2, 15), (8, 2, 8)], [1.2, 2.2, 2.0, 2.2, 1.2]), shine("9FC4FF"))
    zigzag(s, 1, "CFE0FF", 0.6, 2.4)
    return s


def lightning_storm():
    s = Sculpt()
    cloud(s, "6A7088", 14)
    for x, z in ((-11, 0.62), (4, 0.95), (15, 0.55)):
        t = Sculpt()
        zigzag(t, x, "CFE0FF", z * 0.75, 3.0)
        for f, m, b in t.parts:
            s.add(moved(f, (0, 3, -11)), m)
    return s


def blink():
    s = Sculpt()
    for x, g in ((-16, 0.25), (-5, 0.5), (9, 1.0)):
        s.add(ball((x, 0, 13), 5), shine("B884FF", g))
        s.add(rod((x, 0, 5), (x, 0, -5), 5.4, 3.8), shine("B884FF", g), 2)
        for d in (-1, 1):
            s.add(rod((x + d * 2, 0, -6), (x + d * 4, 0, -19), 2.4, 1.8), shine("B884FF", g), 1)
    return s


def arrow(head, glow, seed):
    """One arrow, going up to the right, with something on the end of it."""
    s = Sculpt()
    s.add(rod((-20, 0, -20), (9, 0, 9), 1.7), Finish("9A6A3C", 0.7, second="6A4424", grain=8))
    for d in (-1, 1):
        for k in range(3):
            x = -20 + 3.6 * k
            s.add(rod((x, d * 0.6, x), (x - 6 * (d > 0) - 1.5, d, x - 6 * (d < 0) - 1.5), 1.7, 1.1), Finish("E8E4DC" if k != 1 else glow, 0.8, glow=0.1), 0.4)
    head(s)
    return s


def fire_arrows():
    def head(s):
        s.add(crystal((8, 0, 8), (1, 0, 1), 17, 4.6), shine("FFF0B0"))
        # Blown back along the shaft, and upwards.
        for k, (x, z, w) in enumerate(((-17, 13, 5), (-9, 23, 5.5), (-14, 3, 4), (3, 27, 5), (-2, -8, 3.6), (8, -9, 3.4))):
            s.add(rough(path([(10, 2, 10), (10 + 0.5 * (x - 10) - 2, 3, 10 + 0.5 * (z - 10) - 3), (x, 2, z)], [w, w * 0.8, 0.3]), 4, 0.7, k + 30), Finish("FF7A18", 0.4, glow=1.0, second="E03A06", grain=5, amount=0.8))
        s.add(ball((11, 4, 11), 5.5), shine("FFD860"))
    return arrow(head, "E05A28", 1)


def frost_arrows():
    def head(s):
        s.add(crystal((5, 0, 5), (1, 0, 1), 24, 6), ICE)
        s.add(crystal((9, 3, 6), (1, 0.2, 0.25), 13, 2.8), ICEGLOW)
        s.add(crystal((6, 3, 9), (0.25, 0.2, 1), 13, 2.8), ICEGLOW)
        for x, z in ((21, -4), (-4, 21), (-2, 4), (3, -7)):
            for a in range(0, 180, 60):
                c, d = 3.6 * np.cos(np.radians(a)), 3.6 * np.sin(np.radians(a))
                s.add(rod((x - c, 2, z - d), (x + c, 2, z + d), 0.7), shine("D8F8FF", 0.9))
    return arrow(head, "7CC8E8", 2)


def haste():
    s = Sculpt()
    s.add(path([(-2, 0, 14), (-2, 0, -3), (10, 0, -10), (17, 0, -10)], [6.4, 6, 5.6, 4.4]), Finish("C8E858", 0.6, glow=0.25, second="7A9A1E"))
    s.add(box((6, 0, -16.5), (14, 5, 1.6), soft=1.2), Finish("F4F4E8", 0.6))
    for k in range(3):
        s.add(path([(-6, 0, 10 - 7 * k), (-17, 0, 14 - 6 * k), (-25 + 3 * k, 0, 12 - 6 * k)], [2.6, 2.2, 0.5]), shine("F0FFD0", 0.7))
    return s


def shield():
    s = Sculpt()
    def plate(grow):
        pts = [(-17, 16), (0, 21), (17, 16), (16, -2), (9, -14), (0, -22), (-9, -14), (-16, -2)]
        return blade([(x * grow, z * grow) for x, z in pts], 4)
    s.add(plate(1.0), Finish("BCD8FF", 0.3, 0.5, glow=0.2))
    s.add(moved(plate(0.8), (0, 1.8, 0)), shine("3E7CF0", 0.55))
    s.add(ball((0, 5, 1), (5, 2.6, 5)), shine("DCEBFF", 0.9))
    return s


def invulnerability():
    s = Sculpt()
    s.add(ball((0, 0, 12), 5.4), shine("FFF4C8", 0.9))
    s.add(rod((0, 0, 4), (0, 0, -6), 6.4, 4.4), shine("FFE890", 0.8), 2)
    for d in (-1, 1):
        s.add(rod((d * 5, 0, 3), (d * 13, 0, -2), 2.2, 1.8), shine("FFE890", 0.8), 1)
        s.add(rod((d * 2, 0, -7), (d * 4, 0, -19), 2.6, 1.9), shine("FFE890", 0.8), 1)
    s.add(ring((0, 0, 0), 25, 1.9, axis=1), shine("FFB830", 0.9))
    s.add(ring((0, 0, 0), 21, 0.8, axis=1), shine("FFD880", 0.6))
    return s


def leech():
    s = Sculpt()
    for x in (-1, 1):
        s.add(ball((x * 6 - 4, 0, 6), (8, 5, 8)), shine("E8264A", 0.5), 2)
    s.add(rod((-4, 0, 3), (-4, 0, -13), 10, 1.0), shine("E8264A", 0.5), 3)
    s.add(path([(8, 0, -4), (18, 0, -2), (21, 0, 8), (13, 0, 14)], [2.4, 2.4, 2.4, 2.4]), shine("FFB0C0", 0.8))
    s.add(blade([(8, 14), (15, 8), (16, 20)], 2.4), shine("FFB0C0", 0.8))
    return s


def tunnel():
    s = Sculpt()
    s.add(cut(chiselled(ball((0, 0, 0), (23, 8, 21)), 8, 2.0, 3), disc((0, 0, -3), 11, 30, axis=1)), Finish("8A7050", 0.9, second="4A3824"))
    s.add(both(disc((0, -5, -3), 11.6, 1.5, axis=1), lambda p: p[:, 1] + 3), Finish("0C0806", 1.0, amount=0))
    s.add(ball((0, -2, -4), 3.4), shine("FFE0A0", 1.0))
    return s


def detector():
    s = Sculpt()
    s.add(rod((14, 0, 21), (-6, 0, -13), 1.8), Finish("B8C0C8", 0.3, 0.8))
    s.add(ring((-8, 0, -16), 9, 2.4, squash=(1, 0.45)), Finish("30343C", 0.4))
    s.add(box((10, 1, 13), (3.4, 3, 4), turn((0, 1, 0), 30), soft=1), Finish("30343C", 0.4))
    for r in (15, 20):
        s.add(both(ring((-8, 0, -16), r, 1.1, axis=1), lambda p: np.maximum(-10 - p[:, 2], p[:, 0] + 14)), shine("FFD24A", 0.9))
    s.add(disc((14, 0, -17), 5, 1.6, axis=1), shine("FFC020", 0.7))
    return s


def bullet_time():
    s = Sculpt()
    s.add(ring((0, 0, 0), 20, 1.8, axis=1), shine("5AE880", 0.7))
    s.add(rod((0, 0, 0), (0, 0, 14), 1.5), shine("B8FFC8", 0.9))
    s.add(rod((0, 0, 0), (8, 0, -4), 1.5), shine("B8FFC8", 0.9))
    s.add(path([(-25, 4, -7), (-7, 4, -7), (3, 4, -7)], [3.4, 3.4, 0.6]), Finish("E8B050", 0.3, 0.8, glow=0.25))
    for r, x in ((5.4, -12), (4.4, -4), (3.2, 4)):
        s.add(ring((x - 10, 4, -7), r + 1.4, 0.6, axis=0), shine("BFFFD0", 0.6))
    return s


def portal(mark):
    """The four that take you somewhere: a ring of light, and which way."""
    s = Sculpt()
    s.add(ring((0, 0, 0), 20, 3.0, axis=1), shine("A070FF", 0.9))
    s.add(ring((0, 0, 0), 15.5, 0.9, axis=1), shine("D8C0FF", 0.7))
    ink = shine("FFFFFF", 0.9)
    if mark == "over":
        s.add(rod((-9, 0, 0), (4, 0, 0), 2.2), ink)
        s.add(blade([(3, -8), (12, 0), (3, 8)], 3), ink)
    elif mark == "any":
        s.add(path([(-5, 0, 6), (-2, 0, 10), (4, 0, 9), (5, 0, 4), (0, 0, 0), (0, 0, -4)], [2.0] * 6), ink)
        s.add(ball((0, 0, -10), 2.4), ink)
    elif mark == "back":
        s.add(both(ring((0, 0, 0), 8.5, 2.0, axis=1), lambda p: np.minimum(p[:, 0], p[:, 2] - 3) * 1.0), ink)
        s.add(blade([(-13, 2), (-3, 2), (-8.5, 10)], 3), ink)
    else:
        s.add(box((-3, 0, 0), (6, 1.6, 10)), ink)
        s.add(rod((1, 2, 0), (10, 2, 0), 1.8), shine("35F0A0", 0.9))
        s.add(blade_out(), shine("35F0A0", 0.9))
    return s


def blade_out():
    return moved(blade([(8, -6), (15, 0), (8, 6)], 3), (0, 2, 0))


SPELLS = {"Spark": spark, "Flare": flare, "Detector": detector, "IceBolt": ice_bolt, "FireArrows": fire_arrows, "FrostArrows": frost_arrows, "Blink": blink, "Haste": haste, "Heal": heal,
          "Fireball": fireball, "LightningHands": lightning_hands, "Shield": shield, "Leech": leech, "Tunnel": tunnel, "Shatter": shatter,
          "IceRain": ice_rain, "LightningStorm": lightning_storm, "GreaterHeal": greater_heal, "Meteor": meteor, "BulletTime": bullet_time,
          "Invulnerability": invulnerability, "OverThere": lambda: portal("over"), "SomewhereElse": lambda: portal("any"),
          "NeverMind": lambda: portal("back"), "ImOff": lambda: portal("off")}


def puffed():
    """Out of breath."""
    s = Sculpt()
    air = Finish("DCE6EE", 0.9, second="9CB0C0", grain=8)
    for x, z, r in ((-10, 4, 7), (0, 9, 9), (11, 5, 7.6), (4, -1, 8), (-6, -2, 6)):
        s.add(ball((x, 0, z), (r, r * 0.8, r)), air, 1.5)
    for x, z, r in ((-13, -12, 3.0), (-17, -18, 1.8)):
        s.add(ball((x, 0, z), r), air)
    return s


def boots():
    """Half full of beach."""
    s = Sculpt()
    leather, sand = Finish("6A4426", 0.7, second="38220F", grain=8), Finish("E0BC78", 0.95, second="B08A4C", grain=5, amount=0.8)
    s.add(rod((-4, 0, -14), (-5, 0, 10), 8.5, 9.5), leather, 3)
    s.add(rod((-4, 0, -15), (13, 0, -17), 8, 6.6), leather, 4)
    s.add(box((4, 0, -23), (16, 8, 2), soft=1), Finish("241810", 0.8))
    s.add(ring((-5, 0, 11), 9.4, 1.8), leather)
    s.add(ball((-5, 0, 13), (9.4, 9.4, 6)), sand)
    s.add(ball((14, 0, -24), (13, 9, 4.4)), sand, 2)
    for x, z, r in ((6.4, 7, 2.0), (8.6, -1, 1.5), (7.6, -7, 1.2)):
        s.add(ball((x, 3, z), r), sand)
    return s


def door(what):
    """Over a front door: a padlock, a seal that glows, or a door standing open."""
    s = Sculpt()
    if what == "locked":
        steel, brass = Finish("B8C4D0", 0.3, 0.8), Finish("E8A828", 0.35, 0.7, glow=0.15, second="B87818", grain=6)
        s.add(both(ring((0, 0, 6), 11, 3.0, axis=1), lambda p: -p[:, 2] + 5), steel)
        for x in (-11, 11):
            s.add(rod((x, 0, 6), (x, 0, -2), 3.0), steel)
        s.add(box((0, 0, -10), (17, 6, 12), soft=3), brass)
        s.add(ball((0, 6, -7), (4, 2, 4)), Finish("20140A", 1.0, amount=0))
        s.add(rod((0, 6.4, -8), (0, 6.4, -16), 1.8, 2.8), Finish("20140A", 1.0, amount=0))
    elif what == "sealed":
        s.add(ring((0, 0, 0), 21, 2.2, axis=1), shine("5A8CFF", 0.9))
        s.add(ring((0, 0, 0), 16, 0.8, axis=1), shine("B8D0FF", 0.8))
        # A star with four points, and four small ones between them.
        for a, l, w in [(k * 90, 12.5, 3.6) for k in range(4)] + [(45 + k * 90, 8.0, 2.0) for k in range(4)]:
            c, d = np.cos(np.radians(a)), np.sin(np.radians(a))
            s.add(rod((0, 0, 0), (l * c, 0, l * d), w, 0.4), shine("DCE8FF", 1.0))
        for a in range(0, 360, 60):
            c, d = np.cos(np.radians(a)), np.sin(np.radians(a))
            s.add(ball((21 * c, 1, 21 * d), 2.8), shine("DCE8FF", 1.0))
    else:
        wood, frame = Finish("8A5A30", 0.7, second="5E3A1C", grain=8), Finish("A8A098", 0.9, second="78706A", grain=9)
        for x in (-15, 15):
            s.add(box((x, 0, -1), (3, 4, 20), soft=1), frame)
        s.add(box((0, 0, 20), (18, 4, 3), soft=1), frame)
        s.add(box((-1, -3, -2), (11, 1, 17)), shine("70E890", 0.55))
        s.add(moved(box((0, 0, 0), (8, 1.6, 17), turn((0, 0, 1), 48), soft=0.6), (-6, 9, -2)), wood)
        s.add(ball((-1, 14, -2), 1.8), Finish("E8B040", 0.3, 0.8))
    return s


OTHERS = {"Winded": puffed, "Sandy": boots, "DoorLocked": lambda: door("locked"), "DoorSealed": lambda: door("sealed"), "DoorOpen": lambda: door("open")}

# How far round to look at the weapons that are flat the other way.
TURNS = {"FryingPanOfBreakfast": 66, "TennisRacketOfShoutingAtTheUmpire": 66, "SpadeOfCallingItASpade": 66, "GardenGnomeOfBluntOpinions": 14,
         "DartboardOfNearlyATrebleTwenty": -62, "DeskLampOfInterrogation": -40, "WaterPistolOfMildInconvenience": 14,
         "PeashooterPeasNotIncluded": 18, "CoatHangerAndAShoelace": 14, "PaperPlanesOfBoredom": 30, "ClothesPegsFiredInAnger": 20,
         "KaraokeMicrophoneOfMisplacedConfidence": 14, "RemoteForADifferentTelly": 14, "BoomerangOfUnresolvedIssues": 14,
         "StepladderOfGettingAboveYourself": 24, "BubbleWand": 14, "FishingRodOfTheOneThatGotAway": 10, "LeekOfModestThreat": 14,
         "TheRemoteControl": 14, "CupidsRestrainingOrder": 20, "NansRollingPin": 14}
# How far to lean the ones that point forwards instead of up.
LEANS = {"DartboardOfNearlyATrebleTwenty": 0, "WaterPistolOfMildInconvenience": -18, "PeashooterPeasNotIncluded": -32, "CoatHangerAndAShoelace": -62,
         "PaperPlanesOfBoredom": -20, "ClothesPegsFiredInAnger": -32, "FishingRodOfTheOneThatGotAway": 0, "GardenGnomeOfBluntOpinions": 24,
         "WetTowel": 10, "TheRemoteControl": 34, "StepladderOfGettingAboveYourself": 20}


def draw_one(name, size=160):
    import stuff
    import things
    import weapons
    if name in OTHERS:
        picture = draw(OTHERS[name]().carve((-34, -16, -34), (34, 22, 34), 0.6, 2600), size, 0, 14)
    elif name in SPELLS:
        picture = draw(SPELLS[name]().carve((-30, -16, -30), (32, 16, 32), 0.6, 2600), size, 8, 6)
    elif name in stuff.WEAPONS_FOUND or name in weapons.WEAPONS:
        # Leaning, so that long things fill the square.
        found = name in stuff.WEAPONS_FOUND
        picture = draw((stuff if found else weapons).make(name), size, TURNS.get(name, 35) if found else 12, 8, LEANS.get(name, 38))
    else:
        picture = draw((stuff if name in stuff.STUFF else things).make(name), size, 22, 24)
    picture.save(os.path.join(PICTURES, "Icon_" + name + ".png"))


def circle(size=256):
    """Drawn round whatever is in use, by somebody with a thick pen."""
    y, x = np.mgrid[0:size, 0:size] * 2.0 / size - 1 + 1.0 / size
    a = np.arctan2(y, x)
    far = np.hypot(x, y) - 0.86 - 0.02 * np.sin(a * 2 + 0.6) - 0.012 * np.sin(a * 5)
    thick = 0.05 + 0.018 * np.sin(a + 2.2)
    alpha = np.clip((thick - np.abs(far)) * size / 2.4, 0, 1)
    picture = np.full((size, size, 4), 255, np.uint8)
    picture[..., 3] = (alpha * 255).round()
    Image.fromarray(picture).save(os.path.join(PICTURES, "Icon_Circle.png"))


def draw_all():
    import hands
    import stuff
    circle()
    for name, make in hands.HANDS.items():
        make().save(os.path.join(PICTURES, "Icon_" + name + ".png"))
    for name in [*WEAPONS, *THINGS, *stuff.WEAPONS_FOUND, *stuff.STUFF, *SPELLS, *OTHERS]:
        if name not in ("NineIron", "LumpHammer"):
            draw_one(name)
