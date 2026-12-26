"""Clothes, armour and faces for the two animated bodies, one piece for each bone they hang from.

Everything is sculpted round the body as it stands at rest: 180 tall, facing +Y, arms half raised,
its left side towards +X. The game hangs each piece on its bone, so it moves with the animation.
"""
from things import *

# Where the joints are at rest, measured from the bodies that come with Unreal.
JOINTS = {
    "Male": dict(upperarm=(19.0, -2.6, 143.6), lowerarm=(35.0, -1.9, 120.9), hand=(47.8, 15.7, 104.5),
                 thigh=(10.0, 2.5, 93.5), calf=(12.3, 2.6, 50.3), foot=(14.1, -1.0, 8.2), ball=(15.8, 13.9, 0.8)),
    "Female": dict(upperarm=(16.1, -2.5, 142.8), lowerarm=(32.4, -1.8, 121.2), hand=(45.5, 14.4, 105.4),
                   thigh=(11.2, 2.7, 95.5), calf=(13.1, 1.7, 49.8), foot=(14.7, 0.0, 8.1), ball=(16.6, 13.3, 1.2))}
# Height, half width, back and front of the trunk.
TRUNK = {
    "Male": [(80, 15, -10, 12), (94, 17, -11, 12.8), (100, 16.3, -10.7, 13.6), (106, 15.6, -8.4, 13.9), (114, 14.1, -7, 14.6), (122, 15.6, -9.7, 15.6),
             (130, 17.8, -13.1, 16.4), (138, 18, -14.4, 15.7), (145, 17, -12.9, 13.6), (150, 14, -11.6, 9.5), (156, 8, -8, 7)],
    "Female": [(80, 15, -9, 11.5), (94, 17, -10, 13.7), (100, 16.9, -10, 14), (106, 16.5, -8.5, 14), (114, 12.9, -5.6, 13.6), (122, 12.4, -5.5, 14),
               (130, 14.1, -9.7, 15), (138, 15.9, -11.1, 14.3), (145, 15, -10.9, 10.4), (150, 11.5, -9.7, 7), (156, 7, -7, 5)]}
RADII = {"Male": dict(upperarm=(9.2, 7.2, 5.9), lowerarm=(6.2, 5.6, 4.0), thigh=(11, 10.8, 7.2), calf=(7.6, 8.4, 5.4)),
         "Female": dict(upperarm=(6.6, 5.5, 4.6), lowerarm=(5.3, 4.9, 4.1), thigh=(12, 11.4, 6.6), calf=(6.8, 7.4, 5.0))}


def trunk(sex, grow, low, high, flare=0.0, grain=0.0):
    """A band of the trunk, grown outwards, that can flare towards the bottom."""
    t = np.array(TRUNK[sex], float)

    def f(p):
        z = np.clip(p[:, 2], t[0, 0], t[-1, 0])
        wide = np.interp(z, t[:, 0], t[:, 1])
        back, front = np.interp(z, t[:, 0], t[:, 2]), np.interp(z, t[:, 0], t[:, 3])
        extra = grow + flare * np.clip((high - p[:, 2]) / max(high - low, 1), 0, 1) ** 1.3
        rx, ry, cy = wide + extra, (front - back) / 2 + extra, (front + back) / 2
        x, y = p[:, 0], p[:, 1] - cy
        # Squarer than an ellipse, as a chest is.
        r = (np.abs(x / rx) ** 2.4 + np.abs(y / ry) ** 2.4) ** (1 / 2.4)
        d = (r - 1) * np.minimum(rx, ry)
        if grain:
            d = d + grain * noise(p * np.array([1, 1, 0.25]), 5, 3)
        return np.maximum(d, np.maximum(low - p[:, 2], p[:, 2] - high)) * 0.85
    return f


class Outfit:
    def __init__(self, sex):
        self.sex, self.pieces = sex, {}
        self.j = {k: V(*v) for k, v in JOINTS[sex].items()}
        self.r = RADII[sex]

    def on(self, bone):
        return self.pieces.setdefault(bone, Sculpt())

    def limb(self, a, b, grow, start=0.0, end=1.0, flare=(0, 0)):
        """A sleeve round part of a limb, from one joint towards the next."""
        A, B = self.j[a], self.j[b]
        way = B - A
        long = np.linalg.norm(way)
        way = way / long
        ra = self.r[a]

        def f(p):
            t = (p - A) @ way / long
            c = np.clip(t, 0, 1)
            r = np.interp(c, [0, 0.45, 1], ra) + grow
            u = np.clip((c - start) / max(end - start, 1e-6), 0, 1)
            r = r + flare[0] * (1 - u) ** 2 + flare[1] * u ** 2
            d = np.linalg.norm(p - A - (t * long)[:, None] * way, axis=-1) - r
            return np.maximum(d, np.maximum(start - t, t - end) * long) * 0.9
        return f

    def along(self, a, b, t, off=(0, 0, 0)):
        return tuple(self.j[a] + (self.j[b] - self.j[a]) * t + V(*off))

    def build(self, budget=1.0):
        """Meshes for every bone. Pieces on left limbs are copied to the right."""
        sizes = {"head": 2400, "spine_05": 2400, "spine_03": 900, "pelvis": 1800}
        out = {}
        for bone, s in self.pieces.items():
            low, high = bounds(s, bone, self.j)
            m = s.mesh(low, high, 0.95 if bone in sizes else 0.85, int(sizes.get(bone, 800) * budget), weather=0.45)
            out[bone] = m
            if bone.endswith("_l"):
                v, n = m.v.copy(), m.n.copy()
                v[:, 0] *= -1
                n[:, 0] *= -1
                out[bone[:-2] + "_r"] = Mesh(v, n, m.look.copy(), m.f[:, ::-1].copy())
        return out


def bounds(s, bone, j):
    """Finds the box a piece fits in with a coarse look around."""
    step = 3.0
    axes = [np.arange(-84, 85, step), np.arange(-72, 73, step), np.arange(-60, 262, step)]
    if bone.endswith("_l"):
        axes[0] = np.arange(-6, 85, step)
    g = np.stack(np.meshgrid(*axes, indexing="ij"), -1).reshape(-1, 3)
    d = np.concatenate([s.field(q) for q in np.array_split(g, 6)])
    q = g[d < step * 1.2]
    return q.min(0) - 2, q.max(0) + 2


# ---- Faces and hair --------------------------------------------------------------------

SKIN = Finish("C98F68", 0.6, second="8E5236", grain=9, amount=0.45)
PALE = Finish("D8A688", 0.6, second="A8684C", grain=9, amount=0.4)
WHITE = Finish("F4EEE2", 0.4, amount=0)
DARK = Finish("140E0C", 0.4, amount=0)
LAMP = Finish("FFE2A0", 0.3, glow=1.0, amount=0)
HAIR = Finish("5E3216", 0.8, second="24100A", grain=3, amount=0.9)
RED = Finish("9E2A1E", 0.9, second="4A100C", grain=6)


def face(s, sex, skin, eyes=None, scale=1.0):
    s.add(ball((0, 2.6, 167.4), (9.9, 12.6, 14.2)), skin)
    s.add(ball((0, 7.5, 158.5), (7.4 if sex == "Male" else 6.4, 7.6, 6.4)), skin, 2.0)
    s.add(path([(0, 14.2, 169.5), (0, 17.6 if sex == "Male" else 16.6, 163.8)], [1.5, 2.3 if sex == "Male" else 1.7]), skin, 1.2)
    for x in (-1, 1):
        s.add(ball((x * 10, 1.5, 165.5), (1.6, 3.0, 4.0)), skin, 0.8)
        s.add(ball((x * 4.1, 13.6, 168.2), (2.3, 1.9, 1.7)), eyes or WHITE)
        if not eyes:
            s.add(ball((x * 4.0, 15.0, 168.1), (1.2, 1.0, 1.3)), DARK)
            s.add(rod((x * 1.9, 14.9, 171.3), (x * 7.0, 12.8, 171.9), 1.05, 0.7), HAIR)
    if sex == "Female":
        s.add(ball((0, 14.0, 159.9), (2.8, 1.8, 1.0)), Finish("A84438", 0.5, amount=0))


def beard(s, hair, long=10.0):
    full = lambda p: ball((0, 9.0, 157.5), (8.8, 8.0, 7.6))(p)
    s.add(cut(rough(full, 2.6, 0.9, 3), ball((0, 16.5, 161.2), (3.4, 4, 1.2))), hair, 0.6)
    s.add(rough(path([(0, 11, 154), (0, 14, 154 - long)], [6.6, 1.6]), 2.4, 0.8, 5), hair, 2.0)
    for x in (-1, 1):
        s.add(path([(x * 0.8, 17.4, 162.0), (x * 6.4, 14.6, 160.4), (x * 8.4, 12.4, 157.5)], [1.7, 1.6, 0.5]), hair)


def long_hair(s, hair, tail=True):
    cap = cut(ball((0, 0.6, 169.2), (11.3, 13.4, 14.3)), lambda p: -np.minimum(p[:, 1] - 7.5 + 0.35 * (p[:, 2] - 176), 178.5 - p[:, 2]) * 1.0)
    s.add(cut(rough(cap, 3.0, 0.7, 4), box((0, 16, 163), (8.4, 9, 13))), hair)
    for x in (-1, 1):
        s.add(rough(path([(x * 9, 7, 176), (x * 11, 5, 166), (x * 10, 5, 155)], [2.6, 2.4, 0.8]), 2.6, 0.5, 6), hair)
    if tail:
        s.add(ring((0, -14.5, 172), 2.6, 1.3, axis=1), RED)
        s.add(rough(path([(0, -13, 172), (0, -20, 170), (0, -22, 160), (1, -19, 148)], [3.0, 4.2, 3.8, 0.8]), 2.6, 0.7, 7), hair)


# ---- The heroes ---------------------------------------------------------------------------

def boots(o, leather, cuff, trim=None):
    c = o.on("calf_l")
    c.add(o.limb("calf", "foot", 1.7, 0.36, 1.0), leather)
    c.add(o.limb("calf", "foot", 2.9, 0.33, 0.45, (0.8, 0)), cuff)
    if trim:
        c.add(both(o.limb("calf", "foot", 3.0, 0.42, 0.98), lambda p: 6 - p[:, 1]), trim)
    f = o.on("foot_l")
    a, b = o.j["foot"], o.j["ball"]
    f.add(ball((a[0], a[1] - 0.5, 7), (7.0, 8.0, 7.6)), leather)
    f.add(ball((b[0] - 0.4, b[1] - 1, 4.6), (7.6, 11.4, 5.6)), leather, 3.0)
    f.add(box((b[0] - 0.8, b[1] - 6.5, 0.9), (7.2, 17.0, 1.7), soft=1.5), DARK)
    f.add(ring((a[0], a[1] + 4.5, 7.6), 7.2, 1.0, squash=(1, 1.1)), cuff)


def arms(o, sleeve, brace, metal, bulge=2.0):
    u = o.on("upperarm_l")
    u.add(rough(o.limb("upperarm", "lowerarm", bulge, 0.0, 0.80, (0.6, 0.6)), 5, 0.5, 2), sleeve)
    u.add(ball(o.j["upperarm"], o.r["upperarm"][0] + bulge + 0.4), sleeve, 2.0)
    u.add(o.limb("upperarm", "lowerarm", bulge + 1.3, 0.74, 0.84), brace)
    w = o.on("lowerarm_l")
    w.add(o.limb("lowerarm", "hand", 1.5, 0.30, 0.96, (0.8, 0.9)), brace)
    for t in (0.42, 0.62, 0.82):
        w.add(o.limb("lowerarm", "hand", 2.7, t - 0.028, t + 0.028), metal)


def pack(s, y, cloth, roll, big=1.0):
    """A rucksack with a bedroll on top."""
    s.add(box((0, y - 7, 131), (11.5 * big, 7.5 * big, 12.5 * big), soft=3.5), cloth)
    s.add(box((0, y - 15, 126), (7.5 * big, 3.0, 6.5 * big), soft=2), cloth)
    s.add(box((0, y - 8, 141.5), (12.2 * big, 8.4 * big, 2.4), soft=1.5), LEATHER)
    for x in (-5, 5):
        s.add(box((x, y - 15.8, 135), (1.2, 1.0, 9), soft=0.6), LEATHER)
        s.add(box((x, y - 18.2, 128), (1.9, 0.8, 1.7), soft=0.4), GOLD)
    s.add(disc((0, y - 7.5, 148.5), 5.6, 15.5, axis=0, soft=1.5), roll)
    for x in (-8.5, 8.5):
        s.add(ring((x, y - 7.5, 148.5), 5.8, 1.0, axis=0), LEATHER)
    for x in (-15.5, 15.5):
        s.add(ring((x, y - 7.5, 148.5), 2.4, 0.8, axis=0), DARK)


def straps(s, sex, finish):
    for x in (-1, 1):
        s.add(both(trunk(sex, 3.4, 118, 153), box((x * 9.5, 0, 136), (2.0, 40, 30))), finish)


def tunic(o, cloth, trim, long=80, flare=6.5, grow=2.0):
    o.on("spine_05").add(trunk(o.sex, grow, 119, 153, grain=0.5), cloth)
    if o.sex == "Female":
        for x in (-1, 1):
            o.on("spine_05").add(ball((x * 6.6, 10.5, 131.5), (7.0, 6.8, 6.6)), cloth, 2.5)
    o.on("spine_03").add(trunk(o.sex, grow - 0.5, 103, 123, grain=0.4), cloth)
    p = o.on("pelvis")
    skirt = trunk(o.sex, grow + 0.3, long, 106, flare=flare, grain=0.9)
    slit = lambda q: np.maximum(np.abs(np.abs(q[:, 0]) - 16.5) - 0.5 - 0.08 * (100 - q[:, 2]), q[:, 2] - 96)
    p.add(cut(skirt, slit), cloth)
    p.add(cut(trunk(o.sex, grow + flare * 0.94 + 0.9, long, long + 4), slit), trim)


def belted(o, leather, buckle, grow=3.6):
    p = o.on("pelvis")
    p.add(trunk(o.sex, grow, 100.5, 107), leather)
    front = 17.2 if o.sex == "Male" else 17.6
    p.add(cut(box((0, front, 103.8), (5.4, 1.6, 4.6), soft=1), box((0, front + 1, 103.8), (3, 3, 2.2))), buckle)
    p.add(box((17.5, 7, 97), (5.0, 5.6, 6.0), turn((0, 0, 1), -38), soft=2), leather)
    p.add(box((18.6, 8.0, 100.4), (5.4, 6.0, 1.9), turn((0, 0, 1), -38), soft=1), DARKWOOD)
    p.add(box((-18.5, -1, 98), (3.4, 5.0, 5.2), soft=2), leather)


def cap_with_lamp(s, leather):
    s.add(both(ball((0, 0.8, 171.0), (11.9, 14.3, 13.6)), lambda p: 172.2 - p[:, 2]), leather)
    s.add(ring((0, 0.8, 172.4), 12.3, 1.7, squash=(1, 1.17)), LEATHER)
    s.add(box((0, 14.8, 172.2), (7.5, 4.4, 1.0), turn((1, 0, 0), -14), soft=0.8), LEATHER)
    s.add(disc((0, 14.4, 178.6), 4.6, 2.6, axis=1, soft=0.8), GOLD)
    s.add(disc((0, 16.6, 178.6), 3.5, 1.3, axis=1, soft=0.6), LAMP)


def scarf(s, sex, cloth):
    y = 0.8 if sex == "Male" else -1.0
    s.add(rough(ring((0, y, 152.6), 10.6 if sex == "Male" else 9.0, 3.6, squash=(1.05, 1)), 5, 0.8, 4), cloth)
    s.add(rough(ring((0.5, y + 0.6, 149.4), 12.0 if sex == "Male" else 10.2, 3.0, squash=(1.1, 1.02)), 5, 0.8, 8), cloth)
    s.add(rough(path([(-5, 12.5, 149), (-7, 17.5, 141), (-6, 18, 131)], [3.0, 2.8, 2.2]), 4, 0.6, 9), cloth)


TUNIC = {"Male": Finish("7A5230", 0.92, second="3E2614", grain=8), "Female": Finish("3E6660", 0.92, second="1A302E", grain=8)}
HAIRS = {"Male": HAIR, "Female": Finish("B4531C", 0.7, second="5A1E0A", grain=3, amount=0.9)}
SKINS = {"Male": SKIN, "Female": PALE}


def novice(sex):
    o = Outfit(sex)
    h = o.on("head")
    face(h, sex, SKINS[sex])
    if sex == "Male":
        beard(h, HAIRS[sex], 9)
        h.add(rough(ball((0, -6, 164), (10.2, 7.8, 9.0)), 2.6, 0.7, 2), HAIRS[sex])
    else:
        long_hair(h, HAIRS[sex])
    cap_with_lamp(h, Finish("6B4A2C", 0.8, second="33200F", grain=5))
    tunic(o, TUNIC[sex], Finish("C2A05A", 0.8, second="7A5E2C", grain=4))
    straps(o.on("spine_05"), sex, LEATHER)
    scarf(o.on("spine_05"), sex, RED)
    pack(o.on("spine_05"), -13 if sex == "Male" else -10.5, Finish("5C4A30", 0.95, second="2C2214", grain=6), Finish("8A7A56", 0.95, second="4A3F2A", grain=5))
    belted(o, LEATHER, GOLD)
    arms(o, Finish("CBB894", 0.95, second="8A7850", grain=5), LEATHER, IRON)
    boots(o, Finish("4A3020", 0.8, second="1E120A", grain=5), LEATHER)
    return o


def miner(sex):
    o = Outfit(sex)
    plate = Finish("B8763A", 0.35, 0.9, second="5A3216", grain=7)
    h = o.on("head")
    face(h, sex, SKINS[sex])
    if sex == "Male":
        beard(h, HAIRS[sex], 17)
        for x in (-1, 1):
            h.add(rough(path([(x * 5, 13, 155), (x * 6.4, 16, 145), (x * 5.6, 16, 137)], [3.0, 2.6, 1.4]), 2.4, 0.6, 9), HAIRS[sex])
            h.add(ring((x * 6.3, 16, 142), 2.6, 1.0), GOLD)
    else:
        long_hair(h, HAIRS[sex])
    # A steel pot of a helmet, with a ridge and a big lamp.
    h.add(both(ball((0, 0.6, 171.0), (13.4, 15.6, 14.4)), lambda p: 170.6 - p[:, 2]), IRON)
    h.add(lambda p: np.maximum(np.hypot(p[:, 0], (p[:, 1] - 0.6) / 1.12) - 18.4, np.abs(p[:, 2] - 171.2 + 0.012 * (p[:, 1] - 0.6) ** 2 * 0.6) - 1.1) * 0.9, IRON)
    h.add(both(ball((0, 0.6, 171.6), (3.0, 17.0, 15.6)), lambda p: 172 - p[:, 2]), plate)
    for a in range(0, 360, 45):
        h.add(ball((13.6 * np.cos(np.radians(a)), 0.6 + 15.6 * np.sin(np.radians(a)), 173.6), 1.3), GOLD)
    h.add(disc((0, 17.0, 179), 6.0, 3.0, axis=1, soft=0.8), GOLD)
    h.add(disc((0, 19.6, 179), 4.6, 1.3, axis=1, soft=0.6), LAMP)
    cloth = Finish("6A3A20", 0.92, second="2E160C", grain=8)
    tunic(o, cloth, plate, long=79)
    c = o.on("spine_05")
    c.add(cut(trunk(sex, 4.0, 121, 149), box((0, 0, 151), (9, 40, 7), soft=4)), plate)
    c.add(both(trunk(sex, 5.0, 121, 125.5), lambda p: p[:, 1] * 0 - 1), IRON)
    for x in (-1, 1):
        for z in (128, 140):
            c.add(ball((x * 12.5, 17.6 if sex == "Male" else 16.6, z), 1.6), GOLD)
    pack(c, -15 if sex == "Male" else -12.5, Finish("4E3B26", 0.95, second="241A0F", grain=6), Finish("7A2A1C", 0.95, second="3A100A", grain=5), 1.12)
    o.on("spine_03").add(trunk(sex, 2.6, 105, 121), IRON)
    belted(o, LEATHER, GOLD, 4.4)
    arms(o, cloth, Finish("55402C", 0.8, second="241810"), IRON)
    u = o.on("upperarm_l")
    at = o.j["upperarm"]
    for k, (dz, r) in enumerate(((3.5, 1.0), (-2.5, 0.96), (-8.0, 0.9))):
        u.add(both(shell(ball((at[0] + 2.0 + k * 1.9, at[1], at[2] + dz - 2), V(13.0, 13.5, 10.5) * r), 1.2), lambda p, z=dz: at[2] + z - 1.5 - p[:, 2]), plate if k % 2 == 0 else IRON)
    boots(o, Finish("3E2A1C", 0.8, second="180E08"), IRON, IRON)
    return o


def archer(sex):
    o = Outfit(sex)
    green = Finish("3F5A2A", 0.95, second="1A2A10", grain=7)
    deep = Finish("27381C", 0.95, second="101A0A", grain=7)
    h = o.on("head")
    face(h, sex, SKINS[sex])
    if sex == "Male":
        beard(h, HAIRS[sex], 4)
    else:
        h.add(cut(ball((0, 1.2, 169.4), (10.9, 12.9, 14.6)), box((0, 16, 162), (7.6, 9, 12.5))), HAIRS[sex])
        h.add(rough(path([(8, 8, 160), (10, 13, 150), (8, 16, 138)], [2.8, 2.8, 0.8]), 2.4, 0.6, 7), HAIRS[sex])
    # A deep hood that comes to a point behind.
    outside = lambda p: np.minimum(ball((0, 0.0, 168.4), (13.6, 15.4, 17.0))(p), path([(0, -6, 176), (0, -18, 179), (0, -27, 172)], [10, 6, 0.8])(p) + 0.6)
    opening = lambda p: ball((0, 18, 165.0), (9.8, 17, 13.4))(p)
    h.add(cut(rough(outside, 7, 0.7, 3), opening), green)
    h.add(cut(both(lambda p: outside(p) - 1.0, lambda p: opening(p) - 2.2), opening), Finish("B99A58", 0.8, second="6E5A2C", grain=4))
    tunic(o, green, Finish("B99A58", 0.8, second="6E5A2C", grain=4), long=77, flare=7.5)
    c = o.on("spine_05")
    # A short cape over the shoulders with a ragged hem.
    ragged = lambda p: 128 + 3.0 * np.abs(((np.arctan2(p[:, 1], p[:, 0]) * 7 / np.pi) % 1) - 0.5) * 2 - p[:, 2]
    c.add(lambda p: np.maximum(trunk(sex, 4.4, 122, 156, flare=6.0)(p), ragged(p)), deep)
    c.add(ring((0, 0.6, 152.4), 10.4, 2.8, squash=(1.1, 1)), green)
    c.add(ball((0, 14.5, 148.5), (2.6, 1.8, 2.6)), GOLD)
    # The quiver, across the back.
    back = -16.5 if sex == "Male" else -13.5
    a, b = V(-13, back - 1.5, 116), V(11, back - 1.5, 151)
    c.add(rod(a, b, 5.0, 6.0), LEATHER)
    c.add(rod(b, b + (b - a) * 0.03, 6.9), GOLD)
    c.add(rod(a, a - (b - a) * 0.02, 5.6), GOLD)
    way = (b - a) / np.linalg.norm(b - a)
    for k in range(5):
        off = V(np.cos(k * 1.257) * 3.0, np.sin(k * 1.257) * 3.0, 0)
        c.add(rod(b + off, b + off + way * 14, 0.7), WOOD)
        c.add(rod(b + off + way * 8, b + off + way * 15.5, 2.1, 1.3), Finish("E8DEC4" if k % 2 else "B8301E", 0.9, amount=0.3))
    c.add(both(trunk(sex, 5.4, 112, 153), moved(box((0, 0, 0), (2.2, 60, 60)), (0, 0, 134), turn((0, 1, 0), 34))), LEATHER)
    belted(o, LEATHER, GOLD)
    arms(o, Finish("8A7A52", 0.95, second="4C4228", grain=5), LEATHER, Finish("B99A58", 0.5, 0.6))
    boots(o, Finish("4E3A22", 0.8, second="20160B"), green)
    return o


def mage(sex):
    o = Outfit(sex)
    robe = Finish("2E3A7A", 0.9, second="131638", grain=8) if sex == "Male" else Finish("4A2A72", 0.9, second="1C0E34", grain=8)
    trim = Finish("D8B050", 0.45, 0.6, second="8A6420", grain=4)
    rune = Finish("8FD8FF", 0.3, glow=0.9, amount=0)
    h = o.on("head")
    face(h, sex, SKINS[sex])
    grey = Finish("C8C2B4", 0.8, second="7A7468", grain=3, amount=0.8)
    if sex == "Male":
        beard(h, grey, 24)
    else:
        long_hair(h, HAIRS[sex], tail=False)
        h.add(rough(path([(0, -10, 166), (0, -16, 152), (0, -17, 134)], [9, 8, 2.0]), 3, 0.8, 7), HAIRS[sex])
    # The hat: a wide drooping brim and a bent point.
    h.add(lambda p: np.maximum(np.hypot(p[:, 0], (p[:, 1] - 1) / 1.06) - 24 - 1.5 * noise(p, 14, 2), np.abs(p[:, 2] - 174.5 + 0.010 * (p[:, 0] ** 2 + (p[:, 1] - 1) ** 2) - 2.2 * noise(p, 18, 5)) - 1.2) * 0.8, robe)
    h.add(rough(path([(0, 0.5, 175), (0, -1, 189), (2, -6, 202), (7, -15, 210), (12, -20, 206)], [13.2, 9.0, 5.6, 3.4, 0.8]), 8, 0.8, 4), robe)
    h.add(ring((0, 0.6, 177.6), 13.0, 2.0, squash=(1, 1.08)), trim)
    h.add(chiselled(ball((0, 15.0, 179.0), (3.2, 2.2, 3.8)), 3, 0.5, 2), rune)
    tunic(o, robe, trim, long=48, flare=13.0, grow=2.2)
    c = o.on("spine_05")
    for x in (-1, 1):
        c.add(both(trunk(sex, 3.4, 119, 153), box((x * 5.2, 20, 136), (1.7, 20, 30))), trim)
    collar = lambda p: np.maximum(np.abs(np.hypot(p[:, 0] / 1.1, p[:, 1] + 1.0) - 11.5 - 0.35 * (p[:, 2] - 148)) - 1.2, np.maximum(146 - p[:, 2], p[:, 2] - 159 - 0.0 * p[:, 0] + np.maximum(p[:, 1], 0) * 1.3)) * 0.8
    c.add(collar, trim)
    c.add(chiselled(ball((0, 17.0 if sex == "Male" else 16.0, 143.0), (3.4, 2.4, 4.4)), 3, 0.5, 6), rune)
    p = o.on("pelvis")
    p.add(trunk(sex, 3.8, 101, 106.5), LEATHER)
    p.add(box((0, 19.5, 90), (4.2, 1.2, 14), turn((1, 0, 0), 9), soft=0.8), trim)
    p.add(box((-19.5, 6, 92), (3.6, 7.5, 9.5), turn((0, 0, 1), 18), soft=1), Finish("6A1E1E", 0.7, second="2E0A0A"))
    p.add(box((-20.5, 6.4, 92), (2.4, 6.8, 9.9), turn((0, 0, 1), 18), soft=0.4), PARCHMENT)
    arms(o, robe, trim, trim, 2.6)
    w = o.on("lowerarm_l")
    w.parts = []
    w.add(ball(o.j["lowerarm"], o.r["lowerarm"][0] + 2.0), robe)
    w.add(rough(o.limb("lowerarm", "hand", 2.2, 0.0, 0.98, (0, 7.5)), 6, 0.6, 4), robe, 1.5)
    o.on("upperarm_l").add(o.limb("upperarm", "lowerarm", 2.4, 0.7, 1.0), robe)
    w.add(o.limb("lowerarm", "hand", 9.2, 0.92, 0.985), trim)
    boots(o, Finish("3A2A4A", 0.8, second="160E20"), trim)
    return o


HEROES = {}
for _sex in ("Male", "Female"):
    for _name, _make in (("None", novice), ("Miner", miner), ("Archer", archer), ("Mage", mage)):
        HEROES[_sex + "_" + _name] = (_sex, _make)
