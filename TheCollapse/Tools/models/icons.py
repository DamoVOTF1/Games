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


def mend():
    s = Sculpt()
    leaf = Finish("5FE08A", 0.4, glow=0.5, second="1E8A48", grain=6)
    for x in (-1, 1):
        s.add(ball((x * 7.5, 0, 6), (10, 6, 10)), leaf, 2)
    s.add(rod((0, 0, 2), (0, 0, -19), 12, 1.0), leaf, 4)
    s.add(box((0, 6, 3), (2.6, 2, 8), soft=1), Finish("F4FFF4", 0.4, glow=0.9, amount=0))
    s.add(box((0, 6, 3), (8, 2, 2.6), soft=1), Finish("F4FFF4", 0.4, glow=0.9, amount=0))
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


SPELLS = {"Spark": spark, "Flare": flare, "Mend": mend, "Fireball": fireball, "Shatter": shatter, "Meteor": meteor}


def draw_all(size=160):
    for name in WEAPONS:
        # Leaning, so that long things fill the square.
        import weapons
        draw(weapons.make(name), size, 12, 8, 38).save(os.path.join(PICTURES, "Icon_" + name + ".png"))
    for name in THINGS:
        import things
        draw(things.make(name), size, 22, 24).save(os.path.join(PICTURES, "Icon_" + name + ".png"))
    for name, make in SPELLS.items():
        draw(make().mesh((-30, -16, -30), (32, 16, 32), 0.6, 2600), size, 8, 6).save(os.path.join(PICTURES, "Icon_" + name + ".png"))
