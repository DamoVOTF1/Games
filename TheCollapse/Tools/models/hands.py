"""The two big pictures of what the mouse buttons do: the ethereal pickaxe and an empty hand. Drawn with shade in the corners, a
shadow and a bright edge, which the small pictures in icons.py do without."""
from PIL import Image, ImageFilter

from world import *


def pickaxe():
    """The same pickaxe, made heavy enough to look at from close by."""
    wood = Finish("3F78C8", 0.5, glow=0.10, second="16306E", grain=5, amount=0.9)
    wrap = Finish("A9D4F2", 0.8, glow=0.05, second="4C7EB4", grain=4, amount=0.6)
    steel = Finish("CFEBFF", 0.25, metal=0.5, glow=0.12, second="5E9FDC", grain=12, amount=0.7)
    edge = Finish("F4FCFF", 0.15, glow=0.75)
    s = Sculpt()
    s.add(rough(path([(0, 0, -52), (1.2, 0, -14), (-0.8, 0, 30), (0, 0, 62)], [5.6, 4.3, 4.2, 5.0]), 9, 0.7, 1), wood)
    s.add(ball((0, 0, -53), (7, 7, 5)), steel, 1)
    for k in range(7):
        s.add(ring((0, 0, -43 + 5.2 * k), 5.0, 2.3), wrap, 0.6)
    # The head is four sided: a thick back, tapering to a point one way and to a blade the other.
    curve = [(-52, 0, 30), (-43, 0, 41), (-30, 0, 50), (-15, 0, 55), (0, 0, 57), (15, 0, 55), (30, 0, 50), (42, 0, 42), (49, 0, 33)]
    thick = [(0.7, 0.7), (3.6, 3.4), (5.6, 5.4), (7.4, 7.0), (8.6, 8.0), (7.4, 7.2), (6.0, 7.0), (4.0, 7.6), (1.0, 8.6)]
    # Bent smoothly, not in pieces.
    from scipy.interpolate import CubicSpline
    t = np.linspace(0, len(curve) - 1, 41)
    curve, thick = CubicSpline(range(len(curve)), curve)(t), np.stack([np.interp(t, range(len(thick)), [c[k] for c in thick]) for k in (0, 1)], -1)
    for i in range(len(t) - 1):
        s.add(beam(curve[i], curve[i + 1], thick[i], thick[i + 1]), steel)
    s.add(box((0, 0, 57), (10.5, 10.5, 10), soft=2.0), steel)
    s.add(box((0, 0, 69), (6, 6, 3.4), soft=1.2), wood)
    for side in (-1, 1):
        s.add(box((side * 11.4, 0, 57), (1.6, 11.6, 11.2), soft=0.8), edge)
        s.add(ball((0, side * 10.6, 57), (4.2, 1.8, 4.2)), edge)
    return s.carve((-62, -16, -64), (60, 16, 80), 0.7, 9000)


def beam(a, b, one, two):
    """Four sided, with sharp corners, from size one at a to size two at b. Sizes are half the height and half the depth."""
    a, b = V(*a), V(*b)
    long = np.linalg.norm(b - a)
    x = (b - a) / long
    y = V(0, 1, 0)
    z = np.cross(x, y)
    one, two = V(*one), V(*two)

    def f(p):
        q = p - a
        t = q @ x
        half = one + (two - one) * np.clip(t / long, 0, 1)[:, None]
        # A diamond with flats, so that it catches the light on every side.
        up, deep = np.abs(q @ z) / half[:, 0], np.abs(q @ y) / half[:, 1]
        around = (np.maximum(np.maximum(up, deep), (up + deep) * 0.68) - 1) * half.min(-1)
        return np.maximum(around, np.maximum(-t - 0.6, t - long - 0.6))
    return f


def fist():
    """A right hand, shut and coming towards you, with the wrist wrapped up."""
    skin = Finish("D6966C", 0.6, second="B06A46", grain=15, amount=0.55)
    nail = Finish("F2D2BC", 0.3, second="DCAE92", grain=5, amount=0.3)
    cloth = Finish("DDD2BE", 0.95, second="94846C", grain=5, amount=0.8)
    s = Sculpt()
    # Across the knuckles, the first finger is on the right as you look at it. Each has its own height, reach and thickness.
    fingers = [(10.6, 5.2, 5.6, 4.9), (3.2, 6.6, 6.8, 5.1), (-4.2, 5.9, 6.0, 4.9), (-10.8, 3.8, 4.2, 4.3)]
    s.add(box((-0.2, -6, -2.5), (13.5, 11, 8), soft=7), skin)
    for x, y, z, r in fingers:
        s.add(rod((x * 0.55, -19, 0.5), (x, y - 3, z - 1.4), r * 0.75, r * 0.95), skin, 4.0)  # the bones in the back of the hand
        s.add(ball((x, y - 1.2, z - 0.4), (r * 0.98, r * 1.05, r * 0.95)), skin, 2.2)  # knuckle
    for x, y, z, r in fingers:
        low = (x * 0.96, y + 3.0, z - 13.0)
        s.add(rod((x, y, z - 1.0), low, r * 0.97, r * 0.92), skin, 0.9)
        s.add(rod(low, (x * 0.93, y - 6.5, z - 15.6), r * 0.93, r * 0.84), skin, 0.9)
    # The thumb comes round underneath and lies across the first two.
    s.add(path([(9, -14, -6), (16.4, -4, -10), (15.2, 6.4, -14.6), (8.4, 11.0, -16.4), (1.4, 11.4, -16.6)], [6.6, 5.8, 4.9, 4.5, 3.9]), skin, 1.6)
    s.add(ball((1.6, 14.7, -16.0), (3.5, 1.3, 2.7)), nail, 0.2)
    s.add(path([(0, -14, -2.5), (0, -30, -3), (0, -54, -4)], [11, 10.6, 13.5]), skin, 4)
    s.add(wrapped, cloth, 0.2)
    return s.carve((-28, -46, -30), (28, 24, 18), 0.55, 14000)


def wrapped(p):
    """Cloth wound round and round the wrist, not very neatly."""
    y = p[:, 1]
    middle = -2.4 + 0.03 * (y + 14)
    turn = np.arctan2(p[:, 2] - middle, p[:, 0])
    far = np.hypot(p[:, 0], (p[:, 2] - middle) * 1.04)
    arm = np.interp(-y, [12, 18, 30, 54], [14.2, 12.4, 11.6, 15.0])
    along = (y + 1.5 * np.sin(turn * 2 + 0.4)) / 6.2 + turn / (2 * np.pi)
    fold = along - np.floor(along)
    skin = far - arm - 0.9 - 0.45 * fold  # each turn lies over the edge of the last
    ends = np.maximum(y + 14.5 + 1.3 * np.sin(turn + 0.6), -44 - y)
    return np.maximum(np.maximum(skin, arm - 1.5 - far), ends) * 0.7


def portrait(mesh, yaw, tilt, roll, size=320, fill=0.94, aura=None, rays=40):
    """A bigger, slower version of icons.draw, with light that knows what is in the way of it."""
    v, n, f = (mesh.v * V(-1, 1, 1)).astype(np.float64), mesh.n * V(-1, 1, 1), mesh.f
    y, t, r = np.radians([yaw, tilt, roll])
    fwd = -V(np.sin(y) * np.cos(t), np.cos(y) * np.cos(t), np.sin(t))
    right = np.cross(fwd, (0, 0, 1.0))
    right /= np.linalg.norm(right)
    up = np.cross(right, fwd)
    right, up = right * np.cos(r) + up * np.sin(r), up * np.cos(r) - right * np.sin(r)
    middle = (v.max(0) + v.min(0)) / 2
    away = 190.0  # close enough for what is nearer to be bigger
    q = v - middle
    deep = q @ fwd + away
    x, z = (q @ right) / deep, (q @ up) / deep
    cx, cz, span = (x.max() + x.min()) / 2, (z.max() + z.min()) / 2, max(np.ptp(x), np.ptp(z)) / fill
    big = size * 3
    a = ((np.arange(big) + 0.5) / big - 0.5) * span
    gx, gz = np.meshgrid(a + cx, -a + cz)
    way = fwd + gx.reshape(-1, 1) * right + gz.reshape(-1, 1) * up
    way /= np.linalg.norm(way, axis=-1, keepdims=True)
    start = np.broadcast_to(middle - fwd * away, way.shape)
    scene = rtcs.EmbreeScene()
    TriangleMesh(scene, v[f].astype(np.float32))
    got = scene.run(start.astype(np.float32), way.astype(np.float32), output=1)
    hit = got["primID"] >= 0
    tri = f[got["primID"][hit]]
    u, w = got["u"][hit][:, None], got["v"][hit][:, None]

    def at(values):
        return values[tri[:, 0]] * (1 - u - w) + values[tri[:, 1]] * u + values[tri[:, 2]] * w
    p, look, nor = at(v), at(mesh.look), at(n)
    nor /= np.linalg.norm(nor, axis=-1, keepdims=True)
    from_ = (p + nor * 0.25).astype(np.float32)

    def clear(towards, far=1e4):
        d = np.broadcast_to(towards, from_.shape).astype(np.float32)
        return scene.run(from_, d, dists=np.full(len(from_), far, np.float32), query="OCCLUDED") < 0
    rng = np.random.default_rng(4)
    open_ = np.zeros(len(p))
    for _ in range(rays):
        d = rng.normal(size=3)
        d = d / np.linalg.norm(d) + nor
        d /= np.linalg.norm(d, axis=-1, keepdims=True) + 1e-9
        open_ += clear(d, 26.0)
    open_ = (open_ / rays)[:, None]
    colour, metal, rough_ = look[:, :3], look[:, 4:5], np.clip(look[:, 5:6], 0.12, 1)
    eye = -way[hit]
    out = colour * (0.26 + 0.20 * (nor @ up)[:, None]) * open_ ** 1.4 * V(0.9, 0.95, 1.1)
    for spot, light, shade in ((right * -0.7 + up * 0.95 - fwd * 0.75, V(3.6, 3.1, 2.5), True), (right * 0.9 - up * 0.1 + fwd * 0.55, V(1.0, 1.5, 2.8), False)):
        spot = spot / np.linalg.norm(spot)
        lit = np.clip(nor @ spot, 0, 1)[:, None] * (clear(spot)[:, None] if shade else 1.0)
        half = eye + spot
        half /= np.linalg.norm(half, axis=-1, keepdims=True)
        a2 = rough_ ** 4
        near = np.clip((nor * half).sum(-1), 0, 1)[:, None] ** 2
        shine = np.minimum(a2 / (np.pi * (near * (a2 - 1) + 1) ** 2) * 0.25, 4)
        out = out + (colour * (1 - 0.5 * metal) * 0.75 + (0.04 + colour * metal) * shine * 1.6) * lit * light * (0.45 + 0.55 * open_)
    if aura is not None:
        rim = np.clip(1 - (nor * eye).sum(-1), 0, 1)[:, None] ** 2.5
        out = out + rim * hexcol(aura) * 1.6
    out = out + look[:, 3:4] * colour * 1.3
    picture = np.zeros((big * big, 4))
    picture[hit, :3] = np.clip(out / (1 + out * 0.28), 0, 1) ** (1 / 2.2)
    picture[hit, 3] = 1
    picture = picture.reshape(size, 3, size, 3, 4).mean((1, 3))
    alpha = picture[..., 3:4]
    flat = picture[..., :3] / np.maximum(alpha, 1e-6)
    if aura is not None:
        # It lights up the air round it.
        halo = Image.fromarray((alpha[..., 0] * 255).astype("uint8")).filter(ImageFilter.GaussianBlur(size * 0.035))
        halo = np.asarray(halo)[..., None] / 255.0 * 0.75
        tint = hexcol(aura) ** (1 / 2.2)
        whole = alpha + halo * (1 - alpha)
        flat = np.where(whole > 0, (picture[..., :3] + tint * halo * (1 - alpha)) / np.maximum(whole, 1e-6), 0)
        alpha = whole
    return Image.fromarray((np.concatenate([np.clip(flat, 0, 1), np.clip(alpha, 0, 1)], -1) * 255).round().astype("uint8"))


HANDS = {"EtherealPickaxe": lambda: portrait(pickaxe(), 38, 16, 30, aura="58B4FF", fill=0.86),
         "Fist": lambda: portrait(fist(), 24, 20, -6, fill=0.96)}
