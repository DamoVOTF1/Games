"""More two-legged monsters: a thief, a doorman, a yeti, an imp who has made it, a vicar, a traffic warden and a rival."""
from monsters import *
import monsters

# ---- Helpers ------------------------------------------------------------------------------------------------

# Letters as strokes, on paper one wide and 1.5 tall.
STROKES = {
    "A": [((0, 0), (0.5, 1.5)), ((0.5, 1.5), (1, 0)), ((0.2, 0.5), (0.8, 0.5))],
    "C": [((1, 1.5), (0, 1.5)), ((0, 1.5), (0, 0)), ((0, 0), (1, 0))],
    "E": [((0, 0), (0, 1.5)), ((0, 1.5), (0.9, 1.5)), ((0, 0.78), (0.75, 0.78)), ((0, 0), (0.9, 0))],
    "F": [((0, 0), (0, 1.5)), ((0, 1.5), (0.95, 1.5)), ((0, 0.78), (0.75, 0.78))],
    "G": [((1, 1.5), (0, 1.5)), ((0, 1.5), (0, 0)), ((0, 0), (1, 0)), ((1, 0), (1, 0.7)), ((1, 0.7), (0.55, 0.7))],
    "H": [((0, 0), (0, 1.5)), ((1, 0), (1, 1.5)), ((0, 0.75), (1, 0.75))],
    "I": [((0.5, 0), (0.5, 1.5))],
    "K": [((0, 0), (0, 1.5)), ((0.95, 1.5), (0.05, 0.65)), ((0.3, 0.9), (1, 0))],
    "N": [((0, 0), (0, 1.5)), ((0, 1.5), (1, 0)), ((1, 0), (1, 1.5))],
    "O": [((0, 0), (0, 1.5)), ((0, 1.5), (1, 1.5)), ((1, 1.5), (1, 0)), ((1, 0), (0, 0))],
    "P": [((0, 0), (0, 1.5)), ((0, 1.5), (1, 1.5)), ((1, 1.5), (1, 0.7)), ((1, 0.7), (0, 0.7))],
    "R": [((0, 0), (0, 1.5)), ((0, 1.5), (1, 1.5)), ((1, 1.5), (1, 0.75)), ((1, 0.75), (0, 0.75)), ((0.4, 0.75), (1, 0))],
    "S": [((1, 1.5), (0, 1.5)), ((0, 1.5), (0, 0.78)), ((0, 0.78), (1, 0.78)), ((1, 0.78), (1, 0)), ((1, 0), (0, 0))],
    "T": [((0, 1.5), (1, 1.5)), ((0.5, 1.5), (0.5, 0))],
    "W": [((0, 1.5), (0.22, 0)), ((0.22, 0), (0.5, 1.1)), ((0.5, 1.1), (0.78, 0)), ((0.78, 0), (1, 1.5))],
    "£": [((1, 1.3), (0.8, 1.5)), ((0.8, 1.5), (0.35, 1.5)), ((0.35, 1.5), (0.3, 0)), ((0, 0), (1, 0)), ((0.05, 0.75), (0.75, 0.75))],
    "2": [((0, 1.5), (1, 1.5)), ((1, 1.5), (1, 0.78)), ((1, 0.78), (0, 0.78)), ((0, 0.78), (0, 0)), ((0, 0), (1, 0))],
}


def lettering(text, at, right, up, size, finish, onto=None, thick=0.24, gap=0.5, proud=0.45, bend=1):
    """Flat letters laid on something. size is the width of one, at the middle of the line of them. onto is the shape they
    lie on, if it is not flat, and then bend is how many pieces each stroke is folded into."""
    at, right, up = V(*at), V(*right) / np.linalg.norm(right), V(*up) / np.linalg.norm(up)
    out = np.cross(right, up)
    # Seen in a left-handed world, so what faces you is the other way about.
    out = -out
    wide = lambda c: 0.0 if c in "I" else 1.0 if c != " " else 0.4
    whole = sum(wide(c) + gap for c in text) - gap
    v, f = [], []
    x = -whole / 2
    for c in text:
        for a, b in STROKES.get(c, []):
            a, b = V(*a) - V(0.5 * (c == "I"), 0.75), V(*b) - V(0.5 * (c == "I"), 0.75)
            way = (b - a) / np.linalg.norm(b - a)
            side = V(-way[1], way[0]) * thick / 2
            a, b = a - way * thick / 2, b + way * thick / 2
            for k in range(bend):
                p, q = a + (b - a) * k / bend, a + (b - a) * (k + 1) / bend
                base = len(v)
                v += [p - side + V(x, 0), q - side + V(x, 0), q + side + V(x, 0), p + side + V(x, 0)]
                f += [(base, base + 2, base + 1), (base, base + 3, base + 2)]
        x += wide(c) + gap
    v = np.array(v) * size
    v = at + v[:, :1] * right + v[:, 1:] * up
    n = np.broadcast_to(out, v.shape).copy()
    if onto:
        for _ in range(40):
            v = v - out * np.clip(onto(v), -4, 4)[:, None] * 0.8
        n = np.stack([onto(v + 0.2 * e) - onto(v - 0.2 * e) for e in np.eye(3)], -1)
        n /= np.maximum(np.linalg.norm(n, axis=-1, keepdims=True), 1e-9)
    look = np.zeros((len(v), 6))
    look[:, :3], look[:, 3], look[:, 4], look[:, 5] = finish.colour, finish.glow, finish.metal, finish.rough
    return Mesh(v + n * proud, n, look, np.array(f))


def ribbon(points, wide, finish, out, onto=None, proud=0.5):
    """A flat strip through points, laid on something. out is which way it faces, or None for away from the middle."""
    pts = np.array(points, float)
    if onto:
        for _ in range(40):
            way = V(1, 1, 0) * pts if out is None else np.broadcast_to(V(*out), pts.shape)
            way = way / np.linalg.norm(way, axis=-1, keepdims=True)
            pts = pts - way * np.clip(onto(pts), -4, 4)[:, None] * 0.8
        n = np.stack([onto(pts + 0.4 * e) - onto(pts - 0.4 * e) for e in np.eye(3)], -1)
    else:
        n = np.broadcast_to(V(*out), pts.shape).copy()
    n = n / np.linalg.norm(n, axis=-1, keepdims=True)
    side = np.cross(np.gradient(pts, axis=0), n)
    side = side / np.linalg.norm(side, axis=-1, keepdims=True) * wide / 2
    v = np.concatenate([pts - side, pts + side]) + np.concatenate([n, n]) * proud
    k, m = np.arange(len(pts) - 1), len(pts)
    f = np.concatenate([np.stack([k, k + m, k + m + 1], -1), np.stack([k, k + m + 1, k + 1], -1)])
    a, b, c = v[f[0]]
    f = f if np.cross(b - a, c - a) @ n[0] > 0 else f[:, ::-1]
    look = np.zeros((len(v), 6))
    look[:, :3], look[:, 3], look[:, 4], look[:, 5] = finish.colour, finish.glow, finish.metal, finish.rough
    return Mesh(v, np.concatenate([n, n]), look, f)


def crate(at, half, finish, shade=1.0):
    """A plain box, twelve triangles and no more."""
    at, half = V(*at), V(*half)
    v, n, f = [], [], []
    for axis in range(3):
        for side in (-1, 1):
            out = np.eye(3)[axis] * side
            a, b = np.eye(3)[(axis + 1) % 3], np.eye(3)[(axis + 2) % 3] * side
            k = len(v)
            v += [at + (out + s * a + w * b) * half for s, w in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
            n += [out] * 4
            f += [(k, k + 1, k + 2), (k, k + 2, k + 3)]
    look = np.zeros((len(v), 6))
    look[:, :3], look[:, 3], look[:, 4], look[:, 5] = finish.colour * shade, finish.glow, finish.metal, finish.rough
    return Mesh(np.array(v), np.array(n), look, np.array(f))


class Folk(Outfit):
    """An outfit that can also have things on one side only, and writing on it."""

    def __init__(self, sex):
        super().__init__(sex)
        self.single, self.flat, self.crease = {}, [], 38.0

    def only(self, bone, triangles=700):
        """Something that hangs from this one bone and is not copied to the other side."""
        return self.single.setdefault(bone, (Sculpt(), triangles))[0]

    def write(self, bone, *args, **more):
        self.flat.append((bone, lettering(*args, **more)))

    def strip(self, bone, *args, **more):
        self.flat.append((bone, ribbon(*args, **more)))

    def build(self, budget=1.0):
        plain = Sculpt.mesh
        if self.crease != 38.0:
            for s in self.pieces.values():
                s.mesh = lambda *a, s=s, **k: plain(s, *a, crease=self.crease, **k)
        out = super().build(budget)
        for bone, (s, count) in self.single.items():
            low, high = bounds(s, "either", self.j)
            m = s.mesh(low, high, 0.85, int(count * budget), weather=0.45)
            out[bone] = Mesh.join([out[bone], m]) if bone in out else m
        for bone, m in self.flat:
            out[bone] = Mesh.join([out[bone], m])
        return out


def banded(s, f, how, period, wide, finish, proud=0.9, start=0.0):
    """Stripes on f. how gives how far along each point is."""
    s.add(both(lambda p: f(p) - proud, lambda p: np.abs(((how(p) - start) / period + 0.5) % 1 - 0.5) * period - wide / 2), finish)


def lengthways(o, a, b):
    way = o.j[b] - o.j[a]
    way = way / np.linalg.norm(way)
    return lambda p: (p - o.j[a]) @ way


def flame(at, way, long, r, lean=0.0):
    """A tongue of fire: fat at the bottom, bent at the tip."""
    at, way = V(*at), V(*way) / np.linalg.norm(way)
    side = np.cross(way, (0.2, 1, 0.1))
    side /= np.linalg.norm(side)
    spots = [at, at + way * long * 0.3 + side * lean * 0.6 * r, at + way * long * 0.65 - side * lean * 0.5 * r, at + way * long + side * lean * r]
    return path(spots, [r * 0.75, r, r * 0.55, 0.2])


FIRE = Finish("FF7A1C", 0.4, glow=1.0, amount=0)
HOTTER = Finish("FFD050", 0.4, glow=1.0, amount=0)


# ---- The snatcher ---------------------------------------------------------------------------------------------

CREAM = Finish("EFE8D4", 0.95, second="B8AE94", grain=3, amount=0.5)
INKY = Finish("1E1E26", 0.95, second="0C0C12", grain=3, amount=0.6)
HESSIAN = Finish("B08A52", 0.98, second="75562C", grain=4, amount=0.7)


def snatcher(sex):
    """Everything about him says he is not a thief."""
    o = Folk(sex)
    h = o.on("head")
    goblin_face(h, 0.94)
    skull = lambda p: np.minimum(ball((0, 2, 169), (14.5, 15.3, 14.8))(p), 99)
    h.add(both(skull, lambda p: np.abs(p[:, 2] - 171.2 - 0.05 * np.abs(p[:, 0])) - 5.0), INKY)
    for x in (-1, 1):
        h.add(ball((x * 5.6, 15.0, 171.4), (3.9, 2.9, 3.6)), Finish("FFF2B0", 0.3, glow=0.45, amount=0))
        h.add(ball((x * 5.6 + 1.3, 17.5, 171.2), 1.5), DARK)  # both looking for the way out
        h.add(path([(x * 1.5, -13, 171), (x * 5, -20, 169), (x * 8, -24, 163)], [2.2, 2.0, 1.2]), INKY)
    h.add(both(rough(ball((0, 0.5, 173), (15.4, 16.0, 14.6)), 3, 0.5, 4), lambda p: 176.5 - p[:, 2] - 0.18 * p[:, 1]), INKY)
    h.add(rough(ring((0, 0.5, 177.2), 14.6, 2.3, squash=(1, 1.04)), 3, 0.5, 5), INKY)
    # The jumper.
    c, s, p = o.on("spine_05"), o.on("spine_03"), o.on("pelvis")
    up = lambda q: q[:, 2]
    chest = trunk(sex, 2.2, 118, 151, grain=0.3)
    c.add(chest, CREAM)
    banded(c, chest, up, 12, 6, INKY, start=124)
    c.add(ring((0, -1, 151), 8.6, 2.6), INKY)
    waist = trunk(sex, 1.8, 98, 121, grain=0.3)
    s.add(waist, CREAM)
    banded(s, waist, up, 12, 6, INKY, start=124)
    u = o.on("upperarm_l")
    far = lengthways(o, "upperarm", "lowerarm")
    arm = melt(o.limb("upperarm", "lowerarm", 2.4, 0.0, 1.0), ball(o.j["upperarm"], 9.4), 2)
    u.add(arm, CREAM)
    banded(u, arm, far, 11, 5.5, INKY, start=2)
    w = o.on("lowerarm_l")
    down = lengthways(o, "lowerarm", "hand")
    sleeve = o.limb("lowerarm", "hand", 2.2, 0.0, 0.9)
    w.add(melt(sleeve, ball(o.j["lowerarm"], 7.4), 1), CREAM)
    banded(w, sleeve, down, 11, 5.5, INKY, start=5)
    # Trousers that stop early, and feet that do not.
    cloth = Finish("3A3644", 0.95, second="1C1A24", grain=5)
    p.add(trunk(sex, 1.6, 82, 103), cloth)
    p.add(rough(ring((0, 1.5, 100.5), 17, 1.6, squash=(1, 0.74)), 3, 0.4), Finish("8A6A3A", 0.95, second="5A4020", grain=2))
    o.on("thigh_l").add(rough(o.limb("thigh", "calf", 1.4, 0.0, 1.0), 6, 0.6, 3), cloth)
    calf = o.limb("calf", "foot", 2.0, 0.0, 0.42, (0, 1.0))
    o.on("calf_l").add(rough(calf, 5, 0.6, 2), cloth)
    f, b, a = o.on("foot_l"), o.j["ball"], o.j["foot"]
    f.add(ball((a[0], a[1], 6), (6.2, 8, 6.4)), GREENSKIN)
    f.add(ball((b[0], b[1] - 2, 4.4), (9.4, 14, 4.8)), GREENSKIN, 3)
    for k in (-1, 0, 1):
        f.add(ball((b[0] + k * 6.2, b[1] + 11.5 - abs(k) * 2, 3.8), (3.4, 5, 3.4)), GREENSKIN, 1)
        f.add(ball((b[0] + k * 6.2, b[1] + 15.6 - abs(k) * 2, 4.2), (1.9, 1.4, 1.6)), BONE)
    # The sack, over his left shoulder, and what it says on it.
    bag = melt(melt(ball((3, -27, 124), (21, 16.5, 21)), ball((-6, -25, 112), (16, 14, 13)), 6), rod((6, -20, 140), (12, -7, 152), 10, 4.4), 8)
    lumpy = melt(melt(bag, ball((-13, -31, 130), 9), 6), ball((19, -28, 113), 8), 6)
    c.add(rough(lumpy, 9, 1.0, 5), HESSIAN)
    c.add(ring((11.3, -8.6, 151), 5.4, 1.4), Finish("D8C08A", 0.9, second="8A7040", grain=2))
    c.add(rough(path([(12, -7, 152), (14, 3, 155), (13, 13, 150), (11, 17, 141)], [4.2, 4.6, 4.0, 5.4]), 4, 0.8, 7), HESSIAN)
    # One careful owner.
    tag = turn((0, 0, 1), 10) @ turn((1, 0, 0), 122)
    spot = V(-10, -31, 146)
    c.add(moved(box((0, 0, 0), (13.5, 0.9, 8.5), soft=0.5), spot, tag), Finish("FFF6DC", 0.8, amount=0.1))
    c.add(path([(8, -13, 152), (-1, -23, 153), spot + tag @ V(11, 0, 0)], [0.8, 0.8, 0.8]), RED)
    o.write("spine_05", "£2", spot + tag @ V(-1.5, 0.9, 0), tag @ V(-1, 0, 0), tag @ V(0, 0, -1), 6.4, Finish("C81E1E", 0.8, amount=0), thick=0.3)
    return o


# ---- The doorman ----------------------------------------------------------------------------------------------

SATIN = Finish("34343F", 0.42, 0.15, second="17171E", grain=7, amount=0.7)
RIB = Finish("1A1A20", 0.95, second="0A0A0E", grain=2, amount=0.6)
PAINT = Finish("96281E", 0.45, second="5E1410", grain=9, amount=0.6)
BOARD = Finish("F4E8C4", 0.7, glow=0.08, second="CDB988", grain=9, amount=0.4)


def pub_door(s, y):
    """Off its hinges, and in front of him, because that is where trouble comes from."""
    mid, half, tall = 87.0, 31.0, 51.0
    sill = Finish("B8402E", 0.45, amount=0)
    parts = [crate((0, y, mid), (half, 2.2, tall), PAINT, 0.62)]
    for x in (-1, 1):
        parts.append(crate((x * (half - 3.2), y, mid), (3.2, 3.6, tall), PAINT))
        # Two windows with the lights still on.
        parts.append(crate((x * 14.6, y, mid + 34), (11.4, 3.0, 12.4), Finish("FFC860", 0.2, glow=0.35)))
        parts.append(crate((x * 14.6, y, mid - 33), (9.4, 3.1, 9.6), sill, 0.8))
        parts.append(crate((half + 1.6, y - 1.0, mid + x * 33), (2.4, 3.2, 5.4), GOLD))
    for z, high in ((tall - 2.4, 2.4), (18, 3.4), (-20, 3.4), (-tall + 4, 4)):
        parts.append(crate((0, y, mid + z), (half - 0.1, 3.7, high), PAINT, 1.0))
    parts.append(crate((0, y, mid), (3.0, 3.65, tall - 0.1), PAINT))
    parts.append(crate((0, y, mid + tall), (half + 0.8, 4.4, 1.2), sill))
    parts.append(crate((0, y + 0.6, mid - tall + 4.6), (half - 2, 3.9, 3.6), GOLD))
    parts.append(crate((0, y + 3.4, mid - 1), (28.6, 1.5, 15.6), BOARD))
    parts.append(crate((0, y + 3.4, mid - 1), (29.6, 1.1, 16.6), GOLD, 0.8))
    s.add(rod((-24.5, y + 2, mid - 23), (-24.5, y + 8, mid - 23), 2.4), GOLD)
    s.add(ball((-24.5, y + 9.5, mid - 23), 4.8), GOLD)
    return Mesh.join(parts).shade(0.0), y + 4.9, mid - 1


def doorman(sex):
    """Your name is not on the list. There is no list."""
    o = Folk(sex)
    j = o.j
    h = o.on("head")
    goblin_face(h, 1.14)
    h.add(ball((0, 6, 154), (14.5, 12, 7.5)), GREENSKIN, 3)
    h.add(ball((0, -2, 152), (14, 12.5, 10)), GREENSKIN, 4)
    shades = Finish("101014", 0.12, 0.3, second="24242C", amount=0.3)
    for x in (-1, 1):
        h.add(box((x * 6.6, 16.6, 171.6), (5.9, 2.2, 4.0), turn((0, 0, 1), -x * 14), soft=1.4), shades)
        h.add(rod((x * 12, 14, 173), (x * 17, 0, 173), 1.0), shades)
        h.add(path([(x * 2.5, 15.6, 176.2), (x * 12, 13.4, 179)], [2.6, 1.8]), GREENSKIN, 1)
    h.add(rod((-3, 18.0, 173), (3, 18.0, 173), 1.1), shades)
    # An earpiece. Nobody is on the other end.
    coil = [(16.5 + 1.8 * np.cos(k * 1.5), 4 - 0.35 * k + 1.8 * np.sin(k * 1.5), 167 - 0.85 * k) for k in range(19)]
    h.add(path(coil, [0.95] * 19), Finish("F2F2F6", 0.3, glow=0.12, amount=0))
    h.add(ball((16.8, 5.5, 168), (2.4, 2.8, 3.0)), Finish("F2F2F6", 0.3, glow=0.12, amount=0))
    c, s, p = o.on("spine_05"), o.on("spine_03"), o.on("pelvis")
    puff = melt(trunk(sex, 7.5, 118, 152), ball((0, 0, 136), (27, 23, 17)), 5)
    c.add(both(rough(puff, 9, 1.0, 3), lambda q: 117.5 - q[:, 2]), SATIN)
    c.add(both(lambda q: puff(q) - 0.5, lambda q: np.maximum(np.abs(q[:, 0]) - 0.36 * (q[:, 2] - 128), -q[:, 1])), Finish("F6F4EE", 0.9, second="C8C4B8", amount=0.3))
    c.add(rough(ring((0, -0.5, 151.5), 13.5, 3.2, squash=(1.08, 1.0)), 2, 0.4), RIB)
    for x in (-1, 1):
        c.add(moved(ball((x * 6.8, 0, 0), (6.6, 2.8, 4.8)), (0, 22.5, 148.5), turn((1, 0, 0), 25)), Finish("E0222E", 0.5, second="8E1018", grain=4, amount=0.4))
    c.add(ball((0, 23.6, 148.5), (2.6, 2.6, 2.8)), Finish("B0141E", 0.5, amount=0.2))
    low = melt(trunk(sex, 8.0, 99, 121), ball((0, 1.5, 112), (27, 24, 14)), 4)
    s.add(both(rough(low, 9, 1.0, 5), lambda q: np.maximum(98 - q[:, 2], q[:, 2] - 120)), SATIN)
    p.add(trunk(sex, 7.6, 93, 101, grain=0.4), RIB)
    slacks = Finish("26262E", 0.95, second="121218", grain=8)
    p.add(trunk(sex, 3.6, 80, 96), slacks)
    u = o.on("upperarm_l")
    u.add(rough(melt(ball(j["upperarm"] + V(3, 0, 0), (15.5, 15, 14)), o.limb("upperarm", "lowerarm", 6.4, 0.0, 1.0), 4), 7, 0.9, 2), SATIN)
    w = o.on("lowerarm_l")
    w.add(rough(melt(o.limb("lowerarm", "hand", 5.0, 0.0, 0.86), ball(j["lowerarm"], 12), 3), 7, 0.8, 4), SATIN)
    w.add(o.limb("lowerarm", "hand", 3.6, 0.82, 0.97), RIB)
    hand = o.on("hand_l")
    hand.add(ball(j["hand"] + V(3.4, 5.4, -6), (7.4, 8.4, 9)), GREENSKIN)
    picket_legs(o, slacks, Finish("17171C", 0.18, 0.2, second="0A0A0E", grain=5))
    # The door goes on his belt, with two big brackets, so that he has his hands free for pointing at the street.
    door = o.only("pelvis", 800)
    planks, face_, middle = pub_door(door, 43)
    o.flat.append(("pelvis", planks))
    for x in (-1, 1):
        door.add(path([(x * 20, 0, 97), (x * 24, 18, 95), (x * 20, 40, 95)], [2.8, 2.8, 2.8]), IRON)
        door.add(box((x * 20, 39.5, 95), (5, 1.6, 7), soft=0.6), IRON)
    ink = Finish("17120E", 0.9, amount=0)
    for x in (-14.6, 14.6):
        o.strip("pelvis", [(x, face_ - 1.9, 109), (x, face_ - 1.9, 133)], 1.8, ink, (0, 1, 0), proud=0.4)
        o.strip("pelvis", [(x - 11, face_ - 1.9, 121), (x + 11, face_ - 1.9, 121)], 1.8, ink, (0, 1, 0), proud=0.5)
    o.write("pelvis", "NOT", (0, face_, middle + 7.2), (1, 0, 0), (0, 0, 1), 7.6, ink, thick=0.3)
    o.write("pelvis", "TONIGHT", (0, face_, middle - 7.0), (1, 0, 0), (0, 0, 1), 5.6, ink, thick=0.32, gap=0.55)
    back = lambda q: np.minimum(puff(q), 99)
    o.write("spine_05", "STAFF", (0, -30, 138), (-1, 0, 0), (0, 0, 1), 5.4, Finish("F4F4F8", 0.7, glow=0.1, amount=0), onto=back, bend=3, proud=1.2, thick=0.28)
    return o


# ---- The yeti -------------------------------------------------------------------------------------------------

FUR = Finish("B4CEEC", 0.95, second="5F8ABF", grain=5, amount=0.75)
HIDE = Finish("6C93C4", 0.7, second="44659A", grain=7, amount=0.5)


def shaggy(f, foot, top, period=12.0, deep=5.0, locks=9, seed=0):
    """f in layers of locks that hang from top towards foot."""
    foot, top = V(*foot), V(*top)
    way = (top - foot) / np.linalg.norm(top - foot)
    one = np.cross(way, (0.31, 0.9, 0.17) if abs(way[1]) < 0.8 else (1, 0, 0))
    one /= np.linalg.norm(one)
    two = np.cross(way, one)

    def change(p):
        q = p - foot
        a = np.arctan2(q @ two, q @ one) / (2 * np.pi) + 0.035 * noise(p, 13, seed)
        z = q @ way / period + 0.25 * noise(p, 16, seed + 1)
        point = np.abs((a * locks) % 1 - 0.5) * 2
        u = (z + 0.62 * point) % 1
        return -deep * (1 - u) ** 0.8
    return roughened(f, change, deep)


def yeti(sex):
    """Would like to be your friend. Does not know his own strength, or anything else."""
    o = Folk(sex)
    o.crease = 62.0
    j = o.j
    h = o.on("head")
    h.add(shaggy(melt(ball((0, 0, 168), (15.5, 15.5, 16)), ball((0, 0, 156), (18, 15.5, 11)), 5), (0, 0, 140), (0, 0, 190), 11, 4.5, 10, 3), FUR)
    h.add(ball((0, 11.5, 168), (13.4, 10.0, 12.4)), HIDE)
    h.add(ball((0, 16.5, 160.5), (13.2, 9.6, 7.6)), HIDE, 3)
    h.add(ball((0, 24.6, 167), (5.2, 4.0, 3.8)), Finish("35506E", 0.35, second="1E3248", amount=0.4))
    for x in (-1, 1):
        # Two eyes, each with its own plans.
        h.add(ball((x * 6.2, 19.0, 174.2), (5.4, 4.2, 5.8)), Finish("FFFFFF", 0.25, glow=0.25, amount=0))
        h.add(ball((x * 6.2 + (0.4 if x > 0 else 2.2), 22.6, 174.2 + 1.2 * x), 2.3), DARK)
        h.add(rough(path([(x * 3.0, 18.5, 181.6), (x * 7.4, 17.4, 183.6), (x * 12.6, 13, 181.4)], [1.8, 2.6, 1.4]), 2, 0.5, 4), FUR)
        h.add(chiselled(path([(x * 12.5, 0, 179), (x * 21, 0, 183), (x * 24.5, 2, 192)], [4.8, 3.6, 0.6]), 5, 0.6, 2), Finish("6A5A4C", 0.7, second="33281F", grain=4))
    h.add(path([(-10, 21.6, 163.4), (-5.5, 24.8, 159.6), (0, 26.0, 158.4), (5.5, 24.8, 159.6), (10, 21.6, 163.4)], [1.0, 1.7, 2.0, 1.7, 1.0]), DARK)
    for x in (-3.0, 1.2):
        h.add(box((x * 1.2 + 1, 26.8, 156.6), (2.3, 1.4, 3.2), soft=0.5), Finish("FFFBEA", 0.4, amount=0.1))
    # Knitted for someone else.
    knit, tip = Finish("D8263A", 1.0, second="8A1020", grain=2, amount=0.7), turn((0, 1, 0), 14)
    yellow = Finish("FFC22E", 1.0, second="C07E10", grain=2, amount=0.6)
    put = lambda f, m: h.add(moved(f, (2, 1, 184.5), tip), m)
    cap = ball((0, 0, 0), (10.4, 10.4, 11.5))
    put(both(rough(cap, 2.5, 0.4, 4), lambda p: -p[:, 2]), knit)
    put(both(lambda p: cap(p) - 0.9, lambda p: np.abs(p[:, 2] - 6.4) - 1.6), yellow)
    put(rough(ring((0, 0, 1.4), 10.0, 2.8), 2.5, 0.5, 5), knit)
    put(rough(ball((0, 0, 15.5), 6.4), 2.5, 1.4, 6), yellow)
    c, s, p = o.on("spine_05"), o.on("spine_03"), o.on("pelvis")
    big = melt(trunk(sex, 9.0, 117, 153), ball((0, -2, 138), (30, 24, 18)), 6)
    c.add(shaggy(big, (0, 0, 100), (0, 0, 160), 14, 6.5, 15, 5), FUR)
    c.add(ball((0, 22, 136), (15.5, 6.5, 13)), Finish("A8C4E0", 0.9, second="6E90B4", grain=4, amount=0.6), 3)
    belly = melt(trunk(sex, 8.0, 97, 123), ball((0, 5, 108), (28, 25, 17)), 5)
    s.add(shaggy(both(belly, lambda q: q[:, 2] - 123), (0, 0, 86), (0, 0, 120), 13, 5.5, 15, 7), FUR)
    p.add(shaggy(trunk(sex, 6.5, 80, 104, flare=4), (0, 0, 70), (0, 0, 104), 13, 5.5, 13, 9), FUR)
    u = o.on("upperarm_l")
    u.add(shaggy(melt(ball(j["upperarm"] + V(3, 0, 1), (15, 15.5, 14.5)), o.limb("upperarm", "lowerarm", 6.6, 0.0, 1.0), 5), j["lowerarm"], j["upperarm"], 12, 5, 8, 11), FUR)
    w = o.on("lowerarm_l")
    w.add(shaggy(melt(ball(j["lowerarm"], 12), o.limb("lowerarm", "hand", 7.4, 0.0, 0.94, (0, 2)), 4), j["hand"], j["lowerarm"], 11, 5, 8, 13), FUR)
    m = o.on("hand_l")
    at = j["hand"]
    m.add(ball(at + V(3, 5.5, -5.5), (9.4, 9.8, 10)), HIDE)
    for k in range(4):
        root = at + V(1.5 + 2.6 * k, 13 - 3.6 * k, -9)
        m.add(path([root, root + V(1.2, 2.6, -8), root + V(-1.0, 3.0, -14)], [3.9, 3.7, 3.0]), HIDE, 1)
        m.add(ball(root + V(-1.0, 5.4, -15), (2.0, 1.8, 2.4)), DARKWOOD)
    m.add(path([at + V(-3, 9, -4), at + V(-6, 15, -9)], [4.0, 3.2]), HIDE, 1)
    o.on("thigh_l").add(shaggy(o.limb("thigh", "calf", 5.4, 0.0, 1.0), j["calf"], j["thigh"], 13, 5, 8, 15), FUR)
    o.on("calf_l").add(shaggy(o.limb("calf", "foot", 6.2, 0.0, 0.93, (0, 3)), j["foot"], j["calf"], 12, 5, 8, 17), FUR)
    f, b = o.on("foot_l"), j["ball"]
    f.add(ball((b[0], b[1] - 9, 7), (12.5, 20, 8.6)), FUR)
    f.add(ball((b[0], b[1] + 1, 5), (13.4, 15, 6.4)), HIDE, 3)
    for k in (-1.5, -0.5, 0.5, 1.5):
        f.add(ball((b[0] + k * 6.4, b[1] + 14.5 - abs(k) * 2.2, 4.6), (4.0, 5.2, 4.4)), HIDE, 1)
        f.add(ball((b[0] + k * 6.4, b[1] + 19 - abs(k) * 2.2, 5.0), (2.2, 1.6, 1.9)), DARKWOOD)
    return o


# ---- The moneyburner ------------------------------------------------------------------------------------------

SILK = Finish("23202E", 0.22, 0.3, second="100E18", grain=9, amount=0.5)
SUIT = Finish("2B3050", 0.85, second="171A30", grain=8, amount=0.5)
CHALK = Finish("E4E2F0", 0.9, amount=0.1)


def moneyburner(sex):
    """It is not about the money. That is why he is setting fire to it."""
    o = Folk(sex)
    j = o.j
    skin = Finish("CE3420", 0.55, second="7E140C", grain=7, amount=0.55)
    h = o.on("head")
    h.add(ball((0, 2, 167), (14, 13.5, 13)), skin)
    h.add(ball((0, 7, 158.5), (13.5, 10.5, 8)), skin, 4)
    h.add(path([(0, 14, 167), (0, 22, 164.5)], [2.6, 3.4]), skin, 1.5)
    for x in (-1, 1):
        h.add(lambda p, x=x: np.maximum(path([(x * 12, 0, 167), (x * 27, -6, 176)], [5.4, 0.6])(p), np.abs(p[:, 1] + 0.35 * np.abs(p[:, 0]) - 3.5) - 1.9), skin, 1)
        h.add(ball((x * 5.6, 13.6, 170.6), (3.5, 2.6, 2.6)), Finish("FFF0B8", 0.3, glow=0.5, amount=0))
        h.add(ball((x * 5.4, 15.9, 170.0), 1.3), DARK)
        # Half shut, because he can afford to.
        h.add(both(ball((x * 5.6, 13.7, 170.8), (4.2, 3.3, 3.3)), lambda p: 171.2 - p[:, 2]), skin)
        h.add(ball((x * 9.5, 13, 162.5), (4.4, 3.6, 3.6)), skin, 1.5)
    h.add(ring((5.6, 16.8, 170.4), 4.7, 0.85, axis=1), GOLD)
    grin = both(ball((0, 13.6, 158.4), (10.5, 6.4, 5.0)), lambda p: -ball((0, 14, 163.4), (12.5, 10, 5.4))(p))
    h.add(grin, Finish("FFF8E0", 0.3, glow=0.2, amount=0))
    h.add(both(grin, lambda p: np.abs(((p[:, 0]) / 3.6) % 1 - 0.5) * 3.6 - 0.4), DARK)
    cigar = [V(-6.5, 18.5, 157.5), V(-12, 28, 158.5), V(-16.5, 37, 160.5)]
    h.add(path(cigar, [2.6, 3.4, 2.9]), Finish("7A4A26", 0.9, second="4A2810", grain=3))
    h.add(rod(cigar[1] - V(1, 1.7, 0.1) * 1.0, cigar[1] + V(1, -1.7, -0.3) * 0.2, 3.8), GOLD)
    h.add(ball(cigar[2] + V(-0.6, 1.2, 0.3), 3.0), FIRE)
    # The hat. It is the hat that says it.
    tilt = turn((0, 1, 0), 9) @ turn((1, 0, 0), 11)
    on = lambda f, m: h.add(moved(f, (0, -1.5, 176.5), tilt), m)
    on(spun([(0, -1), (17.6, 0.2), (20.4, 2.0), (21.2, 4.4), (19.6, 4.4), (17, 2.8), (0, 2.8)]), SILK)
    on(spun([(0, 0), (14.4, 0), (14.0, 14), (16.4, 34), (15.6, 35.6), (0, 35.6)], soft=0.3), SILK)
    on(spun([(0, 2.6), (15.3, 2.6), (15.2, 10.5), (0, 10.5)], soft=0.2), GOLD)
    c, s, p = o.on("spine_05"), o.on("spine_03"), o.on("pelvis")
    shirt = Finish("F6F2EA", 0.85, second="C4BEB0", grain=9, amount=0.3)
    chest = trunk(sex, 1.8, 118, 151)
    c.add(chest, shirt)
    for x in (-1, 1):
        c.add(box((x * 4.6, 9.6, 152.5), (4.2, 2.0, 4.0), turn((0, 1, 0), x * 24) @ turn((1, 0, 0), 14), soft=0.8), shirt)
    c.add(ball((0, 12.6, 147), (4.6, 3.4, 4.0)), Finish("2FA04A", 0.5, second="145A24", grain=4))
    c.add(ball((0, 14.8, 141), (5.6, 3.0, 5.6)), Finish("2FA04A", 0.5, second="145A24", grain=4), 1.5)
    c.add(ball((0, 17.8, 142.5), 1.8), GOLD)
    vee = lambda q: np.maximum(np.abs(q[:, 0]) - 0.42 * (q[:, 2] - 126), -q[:, 1])
    vest = melt(trunk(sex, 3.6, 118, 149.5), ball((0, 5, 124), (18.5, 16.5, 12)), 4)
    c.add(cut(both(vest, lambda q: 117.6 - q[:, 2]), vee), SUIT)
    bodice = cut(both(vest, lambda q: 117.6 - q[:, 2]), vee)
    pins = [k * 15 + 7.5 for k in range(24)]

    def chalk(bone, shape, low, high, folds):
        for k in pins:
            way = V(np.sin(np.radians(k)), np.cos(np.radians(k)), 0)
            zs = np.linspace(low, high, folds)
            line = np.array([way * 18 + V(0, 0, z) for z in zs])
            # Not across the shirt.
            line = line[[not (vee(q[None])[0] < 1.0 and q[1] > 0 and bone == "spine_05") for q in line]]
            if len(line) > 1:
                o.strip(bone, line, 1.3, CHALK, None, onto=shape, proud=0.45)
    chalk("spine_05", vest, 118, 147, 6)
    belly = melt(trunk(sex, 3.4, 97, 121), ball((0, 6.5, 110), (22.5, 20.5, 15)), 4)
    round_ = both(belly, lambda q: np.maximum(97 - q[:, 2], q[:, 2] - 119.4))
    s.add(round_, SUIT)
    chalk("spine_03", belly, 98, 119.4, 5)
    s.add(laid(belly, [(-17, 18, 114), (-8, 26, 108), (0, 28, 111)], 1.7), GOLD)
    s.add(laid(belly, [(0, 28, 111), (8, 26, 108), (17, 18, 114)], 1.7), GOLD)
    for z in (113, 104):
        s.add(laid(belly, [(-1, 28, z), (0, 28, z), (1, 28, z)], 2.0), GOLD)
    trews = Finish("70707E", 0.95, second="484856", grain=8, amount=0.4)
    p.add(trunk(sex, 3.2, 80, 101), trews)
    p.add(path([(0, -10, 96), (3, -26, 86), (-3, -38, 90), (3, -46, 104)], [3.6, 2.8, 2.0, 1.3]), skin)
    p.add(crystal((3, -45, 102), (0.1, -0.2, 1), 13, 4.6, 4), DARKWOOD)
    u = o.on("upperarm_l")
    u.add(rough(melt(ball(j["upperarm"], 9.6), o.limb("upperarm", "lowerarm", 3.0, 0.0, 1.0, (0, 1.4)), 3), 6, 0.7, 2), shirt)
    u.add(o.limb("upperarm", "lowerarm", 4.0, 0.58, 0.70), GOLD)
    w = o.on("lowerarm_l")
    w.add(rough(melt(ball(j["lowerarm"], 8.6), o.limb("lowerarm", "hand", 2.8, 0.0, 0.84), 2), 6, 0.6, 3), shirt)
    w.add(o.limb("lowerarm", "hand", 3.4, 0.80, 0.97), shirt)
    w.add(ball(V(*o.along("lowerarm", "hand", 0.88)) + V(5.8, -3.5, 1), 1.8), GOLD)
    o.on("thigh_l").add(o.limb("thigh", "calf", 1.6, 0.0, 1.0), trews)
    o.on("calf_l").add(o.limb("calf", "foot", 2.0, 0.0, 0.9, (0, 1.4)), trews)
    f, b, a = o.on("foot_l"), j["ball"], j["foot"]
    f.add(ball((a[0], a[1], 7), (7.2, 8.6, 7.4)), CREAM)
    f.add(ball((b[0], b[1] - 1, 4.8), (8.0, 13.0, 6.0)), SILK, 2)
    # The money.
    hot = o.only("hand_r", 1000)
    hold = j["hand"] * V(-1, 1, 1) + V(-1.5, 6, -4)
    way = V(0.46, -0.02, 0.92)
    way /= np.linalg.norm(way)
    across = np.cross(way, (0.25, -0.95, 0.1))
    across /= np.linalg.norm(across)
    flat = np.cross(across, way)
    base = np.stack([across, flat, way], -1)
    note, dark = Finish("8CC884", 0.85, second="5E9A5A", grain=5, amount=0.5), Finish("EAF2DC", 0.9, amount=0.1)
    for k in range(5):
        tilt = base @ turn((0, 1, 0), -26 + 13 * k)
        lift = lambda f, k=k, tilt=tilt: moved(f, hold + flat * (k - 2) * 1.5, tilt)
        hot.add(lift(box((0, 0, 15), (6.2, 0.8, 15))), note if k % 2 == 0 else dark)
        hot.add(lift(box((0, 0, 13), (3.0, 1.2, 3.8))), dark if k % 2 == 0 else note)
        hot.add(flame(hold + tilt @ V(0, 0, 27) + flat * (k - 2) * 1.5, tilt @ V(0, 0, 0.6) + way, 32 - 8 * abs(k - 2), 5.4 - 0.9 * abs(k - 2), (-1) ** k * 0.8), FIRE)
        hot.add(flame(hold + tilt @ V(0, 0, 26) + flat * ((k - 2) * 1.5 + 2.8), tilt @ V(0, 0, 0.6) + way, 18 - 5 * abs(k - 2), 3.6 - 0.5 * abs(k - 2), (-1) ** k * 0.5), HOTTER)
    return o


# ---- The priest -----------------------------------------------------------------------------------------------

CASSOCK = Finish("3A2C46", 0.92, second="1A1224", grain=9, amount=0.7)
EMBER = Finish("FF6A1E", 0.5, glow=0.9, second="FFB040", grain=4, amount=0.6)
BRICK = Finish("A04A32", 0.95, second="6A2A1C", grain=6, amount=0.7)


def priest(sex):
    """All are welcome. It is warm in here."""
    o = Folk(sex)
    j = o.j
    skin = Finish("C9A08C", 0.6, second="8A5E50", grain=9, amount=0.45)
    h = o.on("head")
    face(h, sex, skin)
    grey = Finish("8E8890", 0.95, second="56505A", grain=3, amount=0.8)
    for x in (-1, 1):
        h.add(rough(path([(x * 10.4, 3, 171), (x * 11.5, -2, 164), (x * 10, -6, 158)], [3.0, 3.8, 2.4]), 2.6, 0.6, 3), grey)
        h.add(cut(ring((x * 4.4, 16.6, 168.4), 3.6, 0.7, axis=1), ball((0, 0, 0), 1)), GOLD)
    h.add(rod((-1, 17.2, 168.8), (1, 17.2, 168.8), 0.6), GOLD)
    h.add(path([(-4, 14.4, 160.4), (0, 15.8, 159), (4, 14.4, 160.4)], [0.8, 1.1, 0.8]), DARK)
    # A parson's hat, as far as the brim. After that it is a chimney.
    top = V(0, 0, 176)
    lean = turn((1, 0, 0), 7)
    on = lambda f, m: h.add(moved(f, top, lean), m)
    on(spun([(0, -1.5), (18.5, -0.6), (21, 1.2), (20, 2.8), (12, 2.4), (0, 2.4)]), INKY)
    stack = box((0, 0, 25), (11.4, 11.4, 25), soft=0.8)

    def courses(p):
        row = np.floor(p[:, 2] / 7.0)
        bed = np.abs(p[:, 2] / 7.0 - row - 0.5) * 7.0
        x = np.where(np.abs(p[:, 0]) > np.abs(p[:, 1]), p[:, 1], p[:, 0])
        end = np.abs(((x / 12.0 + 0.5 * (row % 2)) % 1) - 0.5) * 12.0
        return np.minimum(3.5 - bed, 6.0 - end) - 0.55
    on(lambda p: stack(p) + 1.0, Finish("4A3E3C", 0.98, second="2A2220", grain=5))
    on(both(stack, lambda p: -courses(p)), BRICK)
    on(box((0, 0, 4), (12.6, 12.6, 3.4), soft=0.8), EMBER)
    on(box((0, 0, 50), (13.8, 13.8, 2.8), soft=0.8), BRICK)
    on(spun(vessel([(8.4, 51), (9.6, 56), (8.4, 62), (10.6, 66)], 2.0, 3.0)), Finish("D8743A", 0.9, second="8E4420", grain=5))
    on(ball((0, 0, 61), (8.0, 8.0, 4.4)), HOTTER)
    for k in range(3):
        a = k * 2.1
        on(flame((3.4 * np.cos(a), 3.4 * np.sin(a), 61), (0.1 * np.cos(a), 0.1 * np.sin(a), 1), 15 - 2 * k, 3.6, 0.8), FIRE)
    c, s, p = o.on("spine_05"), o.on("spine_03"), o.on("pelvis")
    c.add(trunk(sex, 3.0, 118, 152, grain=0.4), CASSOCK)
    c.add(ring((0, 0.4, 153.4), 9.6, 3.2, squash=(1.05, 1.05)), Finish("FFFDF4", 0.7, glow=0.12, amount=0))
    for x in (-1, 1):
        c.add(box((x * 3.6, 17.6, 143.5), (2.9, 1.0, 7.5), turn((0, 1, 0), -x * 10) @ turn((1, 0, 0), 12), soft=0.5), Finish("FFFDF4", 0.7, glow=0.12, amount=0))
        # A stole, still smouldering at the edges.
        c.add(both(trunk(sex, 4.6, 118, 152), lambda q, x=x: np.abs(q[:, 0] - x * 11.5) - 3.4), Finish("8A2418", 0.85, second="4E100A", grain=6))
        c.add(both(trunk(sex, 5.6, 118, 152), lambda q, x=x: np.abs(np.abs(q[:, 0] - x * 11.5) - 3.4) - 0.8), EMBER)
    cape = lambda q: trunk(sex, 5.4, 131, 155, flare=9.0, grain=0.5)(q)
    c.add(cut(cape, lambda q: np.maximum(np.abs(q[:, 0]) - 8 - 0.5 * (155 - q[:, 2]), -q[:, 1])), CASSOCK)
    c.add(cut(both(lambda q: cape(q) - 1.0, lambda q: q[:, 2] - 134), lambda q: np.maximum(np.abs(q[:, 0]) - 8 - 0.5 * (155 - q[:, 2]), -q[:, 1])), EMBER)
    s.add(trunk(sex, 2.6, 101, 121, grain=0.4), CASSOCK)
    for z in (106, 113):
        s.add(ball((0, 18.6, z), 1.7), EMBER)
    skirt = trunk(sex, 3.2, 20, 105, flare=17.0, grain=0.9)
    folds = roughened(skirt, lambda q: 1.5 * np.sin(np.arctan2(q[:, 1], q[:, 0]) * 11) * np.clip((100 - q[:, 2]) / 60, 0, 1), 1.6)
    p.add(folds, CASSOCK)
    p.add(both(lambda q: folds(q) - 1.1, lambda q: q[:, 2] - 25), EMBER)
    p.add(trunk(sex, 4.6, 100, 106), Finish("8A2418", 0.85, second="4E100A", grain=6))
    for x in (-1, 1):
        flat_ = lambda q, x=x: np.maximum(np.abs(q[:, 0] - x * (11 + 0.05 * (100 - q[:, 2]))) - 3.8, -q[:, 1])
        p.add(both(both(lambda q: folds(q) - 1.4, lambda q: np.maximum(58 - q[:, 2], q[:, 2] - 101)), flat_), Finish("8A2418", 0.85, second="4E100A", grain=6))
        p.add(both(both(lambda q: folds(q) - 2.0, lambda q: np.abs(q[:, 2] - 60) - 2.0), flat_), EMBER)
    u = o.on("upperarm_l")
    u.add(rough(melt(ball(j["upperarm"], 12), o.limb("upperarm", "lowerarm", 3.4, 0.0, 1.0), 3), 6, 0.6, 2), CASSOCK)
    w = o.on("lowerarm_l")
    w.add(rough(melt(ball(j["lowerarm"], 10), o.limb("lowerarm", "hand", 3.0, 0.0, 0.96, (0, 7.5)), 3), 6, 0.5, 4), CASSOCK)
    w.add(o.limb("lowerarm", "hand", 10.6, 0.93, 0.985), EMBER)
    boot = Finish("1E1820", 0.4, second="0C080E", grain=5)
    o.on("calf_l").add(o.limb("calf", "foot", 2.4, 0.0, 1.0), CASSOCK)
    f, a, b = o.on("foot_l"), j["foot"], j["ball"]
    f.add(ball((a[0], a[1], 7), (7.2, 8.4, 7.6)), boot)
    f.add(ball((b[0], b[1] - 1, 4.8), (7.8, 13, 6.0)), boot, 3)
    # The good book. It has been in the fire, and quite liked it.
    book = o.only("lowerarm_l", 700)
    spot, put_ = j["hand"] + V(0, 9, 3), turn((0, 0, 1), -18) @ turn((1, 0, 0), 38)
    place = lambda f, m: book.add(moved(f, spot, put_), m)
    red = Finish("7A1E16", 0.7, second="3E0A08", grain=5)
    place(box((0.8, 0, 0), (13.6, 3.6, 18.6)), PARCHMENT)
    for y in (-4.4, 4.4):
        place(box((0, y, 0), (15, 1.2, 20), soft=0.5), red)
        for x in (-1, 1):
            for z in (-1, 1):
                place(box((x * 12, y * 1.12, z * 17), (3.2, 1.2, 3.2), soft=0.4), GOLD)
        place(flame((0, y * 1.28, -9), (0, 0, 1), 20, 5.2, 0.5), EMBER)
    place(rod((-15, 0, -19.6), (-15, 0, 19.6), 5.0), red)
    return o


# ---- The traffic warden ---------------------------------------------------------------------------------------

SAFETY = Finish("E6F01C", 0.7, second="B4C010", grain=9, amount=0.4)
SHINE = Finish("F0F2F8", 0.25, glow=0.28, amount=0.1)
NAVY = Finish("20284A", 0.85, second="10142A", grain=8, amount=0.5)


def meter(sex):
    """You have been standing there for more than two minutes."""
    o = Folk(sex)
    j = o.j
    h = o.on("head")
    face(h, sex, PALE)
    ginger = Finish("B4561E", 0.95, second="6A2A0A", grain=3, amount=0.8)
    for x in (-1, 1):
        h.add(rough(path([(x * 1.0, 18.0, 161.8), (x * 6.5, 17.6, 160.6), (x * 11.5, 14.5, 157.0), (x * 14.0, 12, 158.5)], [2.8, 3.6, 2.6, 0.8]), 2.2, 0.6, 3), ginger)
        h.add(rough(path([(x * 2, 15.4, 172.6), (x * 8, 13, 173.4)], [1.7, 1.3]), 2, 0.3, 3), ginger)
        h.add(rough(ball((x * 9.4, -2, 165), (2.8, 6.5, 7.5)), 2.6, 0.5, 2), ginger)
    h.add(rough(ball((0, -8, 164), (8.6, 6, 8)), 2.6, 0.5, 2), ginger)
    # The cap, with everything on it that a cap can have.
    tip = turn((1, 0, 0), 5)
    on = lambda f, m: h.add(moved(f, (0, 0.5, 174), tip), m)
    on(spun([(0, 0), (13.0, 0), (13.2, 8), (0, 8)], soft=0.4), NAVY)
    on(spun([(0, 1.4), (14.0, 1.4), (14.2, 6.8), (0, 6.8)], soft=0.2), Finish("FFE414", 0.6, amount=0.1))
    on(spun([(0, 7), (13.4, 7), (19.4, 12.0), (19.0, 14.6), (14, 16.4), (0, 17.2)], soft=0.4), NAVY)
    on(ring((0, 0, 13), 19.4, 1.7), Finish("FFE414", 0.6, amount=0.1))
    peak = lambda p: np.maximum(np.hypot(p[:, 0], p[:, 1] - 8) - 12.6, np.maximum(np.abs(p[:, 2] - 1.4 + 0.34 * (p[:, 1] - 12)) - 1.3, 8 - p[:, 1])) * 0.85
    on(peak, Finish("0E0E14", 0.12, 0.3, amount=0.2))
    on(ball((0, 15.6, 9.6), (4.0, 2.0, 5.0)), STEEL)
    on(ball((0, 17.0, 9.6), (2.0, 1.2, 2.6)), Finish("2A62D0", 0.3, amount=0.2))
    c, s, p = o.on("spine_05"), o.on("spine_03"), o.on("pelvis")
    c.add(ring((0, 0, 151.5), 11.4, 3.4, squash=(1.1, 1.0)), NAVY)
    chest = melt(trunk(sex, 5.0, 118, 152, grain=0.3), ball((0, 2, 122), (23, 20, 12)), 4)
    chest = both(chest, lambda q: 117.6 - q[:, 2])
    c.add(chest, SAFETY)
    for z in (124.5,):
        c.add(both(lambda q: chest(q) - 0.8, lambda q: np.abs(q[:, 2] - z) - 3.4), SHINE)
    for x in (-1, 1):
        c.add(both(lambda q: chest(q) - 0.8, lambda q, x=x: np.maximum(np.abs(q[:, 0] - x * 12) - 2.8, 127 - q[:, 2])), SHINE)
    c.add(both(lambda q: chest(q) - 0.6, lambda q: np.maximum(np.abs(q[:, 0]) - 0.9, -q[:, 1])), NAVY)
    paunch = melt(trunk(sex, 5.0, 96, 121), ball((0, 6, 109), (24, 21, 15)), 4)
    lower = both(paunch, lambda q: np.maximum(95 - q[:, 2], q[:, 2] - 119.6))
    s.add(lower, SAFETY)
    s.add(both(lambda q: paunch(q) - 0.8, lambda q: np.abs(q[:, 2] - 106) - 3.4), SHINE)
    s.add(both(lambda q: paunch(q) - 0.6, lambda q: np.maximum(np.maximum(np.abs(q[:, 0]) - 0.9, -q[:, 1]), np.abs(q[:, 2] - 107) - 12)), NAVY)
    p.add(trunk(sex, 6.0, 84, 101, flare=3), SAFETY)
    p.add(trunk(sex, 3.2, 78, 90), NAVY)
    u = o.on("upperarm_l")
    arm = melt(ball(j["upperarm"] + V(1, 0, 0), 13), o.limb("upperarm", "lowerarm", 4.6, 0.0, 1.0), 3)
    u.add(rough(arm, 7, 0.6, 2), SAFETY)
    u.add(both(lambda q: arm(q) - 1.0, o.limb("upperarm", "lowerarm", 20, 0.54, 0.78)), SHINE)
    w = o.on("lowerarm_l")
    fore = melt(ball(j["lowerarm"], 10.6), o.limb("lowerarm", "hand", 4.2, 0.0, 0.94), 3)
    w.add(rough(fore, 7, 0.6, 4), SAFETY)
    w.add(both(lambda q: fore(q) - 1.0, o.limb("lowerarm", "hand", 20, 0.46, 0.72)), SHINE)
    w.add(o.limb("lowerarm", "hand", 3.4, 0.9, 1.0), NAVY)
    picket_legs(o, NAVY, Finish("16161C", 0.3, 0.1, second="0A0A0E", grain=5))
    # The machine, on a strap, always loaded.
    strap = Finish("17171E", 0.7, amount=0.3)
    for x in (-1, 1):
        o.strip("spine_05", [(x * (9.5 - 0.1 * k), 20, 151 - 5.5 * k) for k in range(7)], 3.2, strap, (0, 0.95, 0.3), onto=chest, proud=1.2)
        o.strip("spine_03", [(x * 8.8, 25, 120 - 1.5 * k) for k in range(4)], 3.2, strap, (0, 1, 0), onto=paunch, proud=1.5)
    kit_ = o.only("spine_03", 800)
    at, way = V(0, 31, 108), turn((1, 0, 0), -24)
    put = lambda f, m: kit_.add(moved(f, at, way), m)
    put(box((0, 0, 0), (11.6, 6.4, 12), soft=1.8), Finish("3E4654", 0.5, 0.1, second="262C38", amount=0.4))
    put(box((0, 6.0, 5.0), (7.2, 1.2, 4.4), soft=0.4), Finish("7CFFB0", 0.3, glow=0.5, amount=0))
    for x in (-1, 0, 1):
        for z in (-2.5, -7):
            put(box((x * 4.6, 6.4, z), (1.8, 1.4, 1.5), soft=0.3), Finish("FFE414" if x or z < -4 else "E03028", 0.6, amount=0.1))
    paper = Finish("FFFFF6", 0.9, glow=0.08, amount=0.05)
    slip = path([(0, 0, 11), (0, 2, 18), (0, 7, 21), (0, 13, 17), (0, 14, 8), (0, 17, -1)], [6.0] * 6)
    ribbon = lambda p: np.maximum(np.hypot(np.min([rod((0, *a), (0, *b), 0)(p * V(0, 1, 1)) for a, b in zip([(0, 11), (2, 18), (7, 21), (13, 17), (14, 8)], [(2, 18), (7, 21), (13, 17), (14, 8), (18, -1)])], axis=0), 0) - 0.8, np.abs(p[:, 0]) - 6.4)
    put(ribbon, paper)
    # And one already made out to you.
    pad = o.only("lowerarm_l", 500)
    spot, face_ = j["hand"] + V(-1, 9, 4), turn((0, 0, 1), -18) @ turn((1, 0, 0), 38)
    lay = lambda f, m: pad.add(moved(f, spot, face_), m)
    lay(box((0, 0, 0), (12, 1.0, 16), soft=0.5), Finish("FFE414", 0.6, glow=0.12, amount=0.1))
    for side in (-1, 1):
        lay(box((0, side * 1.2, -3), (9.4, 0.6, 10.4)), paper)
        ink = Finish("14141A", 0.9, amount=0)
        o.write("lowerarm_l", "FINE", spot + face_ @ V(0, side * 1.8, 1.4), face_ @ V(side, 0, 0), face_ @ V(0, 0, 1), 2.9, Finish("D01E22", 0.9, amount=0), thick=0.3, proud=0.35)
        for k in range(5):
            o.strip("lowerarm_l", [spot + face_ @ V(-11.2 + 4.8 * k, side * 1.0, 9), spot + face_ @ V(-8.6 + 4.8 * k, side * 1.0, 15)], 2.4, ink, face_ @ V(0, side, 0), proud=0.3)
        for z in (-5.2, -8.6):
            o.strip("lowerarm_l", [spot + face_ @ V(-7, side * 1.8, z), spot + face_ @ V(7 + z * 0.4, side * 1.8, z)], 1.5, ink, face_ @ V(0, side, 0), proud=0.35)
    o.write("spine_05", "PARKING", (0, -30, 139), (-1, 0, 0), (0, 0, 1), 3.4, Finish("14183A", 0.9, amount=0), onto=chest, bend=3, proud=2.1, thick=0.32, gap=0.45)
    return o


# ---- The rival ------------------------------------------------------------------------------------------------

ORANGE = Finish("FF7A14", 0.28, 0.05, second="E05C08", grain=12, amount=0.3)
DUNGAREE = Finish("2F78D8", 0.85, second="1C4E9A", grain=4, amount=0.45)
WASHED = Finish("FAF8F2", 0.85, second="CEC8BC", grain=9, amount=0.3)


def rival(sex):
    """Has the same job as you, but better teeth."""
    o = Folk(sex)
    j = o.j
    h = o.on("head")
    tan = Finish("D88A50", 0.45, second="A05A2E", grain=9, amount=0.35)
    face(h, sex, tan)
    h.add(ball((0, 9, 155), (8.4, 7.6, 6.0)), tan, 2)  # a chin you could dig with
    slick = Finish("1C1218", 0.3, 0.1, second="0A060A", grain=3, amount=0.5)
    for x in (-1, 1):
        h.add(path([(x * 0.8, 18.2, 162.8), (x * 6.5, 18.0, 161.4), (x * 12.5, 15.5, 163.0), (x * 14.6, 14.6, 167.4), (x * 12.2, 15.6, 168.8)], [2.0, 2.5, 1.7, 1.2, 0.6]), slick)
        h.add(rough(ball((x * 9.6, 0, 164.5), (2.2, 5.0, 8.0)), 2.6, 0.3, 2), slick)
    h.add(rough(ball((0, -6, 164), (10, 8, 9)), 2.6, 0.4, 2), slick)
    grin = both(ball((0, 14.0, 158.4), (9.0, 5.0, 4.8)), lambda p: p[:, 2] - 160.6)
    h.add(grin, Finish("FFFFFF", 0.1, glow=0.45, amount=0))
    h.add(both(grin, lambda p: np.abs((p[:, 0] / 3.6) % 1 - 0.5) * 3.6 - 0.3), Finish("8A8A90", 0.5, amount=0))
    # The hat. Never been hit by anything.
    tip = turn((1, 0, 0), 9)
    on = lambda f, m: h.add(moved(f, V(0, 0, 174.5) - tip @ V(0, 0, 171.5), tip), m)
    crown = ball((0, 0.4, 172), (15.0, 17.0, 15.6))
    on(both(crown, lambda p: 171.4 - p[:, 2]), ORANGE)
    on(both(ball((0, 0.4, 173), (3.4, 18.0, 16.6)), lambda p: 173 - p[:, 2]), ORANGE)
    for x in (-1, 1):
        on(both(ball((x * 7.4, 0.4, 172), (2.0, 15.4, 15.0)), lambda p: 173 - p[:, 2]), ORANGE)
    on(lambda p: np.maximum(np.hypot(p[:, 0], (p[:, 1] - 3) / 1.16) - 20.0, np.abs(p[:, 2] - 171.6 + 0.0072 * (p[:, 0] ** 2 + (p[:, 1] - 1) ** 2) - 0.7) - 1.2) * 0.9, ORANGE)
    on(disc((0, 18.2, 180), 7.2, 3.6, axis=1, soft=0.8), STEEL)
    on(disc((0, 21.4, 180), 5.8, 1.6, axis=1, soft=0.6), Finish("F0FAFF", 0.2, glow=1.0, amount=0))
    c, s, p = o.on("spine_05"), o.on("spine_03"), o.on("pelvis")
    chest = trunk(sex, 2.4, 118, 152, grain=0.3)
    c.add(chest, WASHED)
    for x in (-1, 1):
        c.add(box((x * 5, 12.4, 151), (4.8, 2.0, 3.6), turn((0, 1, 0), x * 26) @ turn((1, 0, 0), 20), soft=0.8), WASHED)
        c.add(both(trunk(sex, 4.2, 118, 153), lambda q, x=x: np.abs(q[:, 0] - x * 11) - 2.9), DUNGAREE)
        c.add(ball((x * 11, 20.0, 136.5), 2.6), GOLD)
    c.add(both(trunk(sex, 4.4, 117.6, 137), lambda q: np.maximum(np.abs(q[:, 0]) - 13.5, -q[:, 1])), DUNGAREE)
    c.add(both(trunk(sex, 5.4, 121, 131), lambda q: np.maximum(np.abs(q[:, 0]) - 7, -q[:, 1])), Finish("2566BE", 0.85, second="1C4E9A", grain=4, amount=0.45))
    # A chain, and on it the first nugget he ever took credit for.
    front = trunk(sex, 5.4, 110, 156)
    for k in range(15):
        a = np.pi * k / 14
        q = V(13.5 * np.cos(a), 15 + 3 * np.sin(a), 152 - 18 * np.sin(a))
        for _ in range(8):
            q = q - V(0, 1, 0) * front(q[None])[0]
        c.add(ball(q, 2.3), GOLD)
    c.add(chiselled(ball((0, 22.0, 131), (5.0, 3.6, 5.0)), 4, 0.8, 2), Finish("FFC82E", 0.25, 0.8, glow=0.12, second="D8901A", amount=0.4))
    s.add(trunk(sex, 3.0, 98, 121, grain=0.3), DUNGAREE)
    p.add(trunk(sex, 3.6, 80, 104, flare=1.0), DUNGAREE)
    p.add(trunk(sex, 4.6, 98.5, 103.5), LEATHER)
    p.add(box((0, 18.6, 101), (6.4, 1.8, 4.6), soft=1), GOLD)
    u = o.on("upperarm_l")
    u.add(rough(melt(ball(j["upperarm"], 12.4), o.limb("upperarm", "lowerarm", 3.0, 0.0, 0.86), 3), 7, 0.5, 2), WASHED)
    u.add(o.limb("upperarm", "lowerarm", 4.2, 0.74, 0.92), WASHED)
    u.add(o.limb("upperarm", "lowerarm", 0.6, 0.86, 1.0), tan)
    w = o.on("lowerarm_l")
    w.add(o.limb("lowerarm", "hand", 0.8, 0.0, 0.96), tan)
    w.add(ball(j["lowerarm"], o.r["lowerarm"][0] + 0.8), tan)
    w.add(o.limb("lowerarm", "hand", 2.4, 0.76, 0.9), GOLD)
    o.on("thigh_l").add(rough(o.limb("thigh", "calf", 2.0, 0.0, 1.0), 7, 0.5, 3), DUNGAREE)
    o.on("calf_l").add(rough(o.limb("calf", "foot", 2.4, 0.0, 0.70), 6, 0.5, 4), DUNGAREE)
    o.on("calf_l").add(o.limb("calf", "foot", 3.8, 0.62, 0.74), WASHED)
    boot = Finish("C87828", 0.25, 0.1, second="8E4E14", grain=6, amount=0.4)
    o.on("calf_l").add(o.limb("calf", "foot", 2.6, 0.7, 1.0), boot)
    f, a, b = o.on("foot_l"), j["foot"], j["ball"]
    f.add(ball((a[0], a[1], 7.4), (7.4, 8.6, 8)), boot)
    f.add(ball((b[0], b[1] - 1, 5.4), (8.8, 13, 6.8)), boot, 3)
    f.add(both(ball((b[0] - 0.6, b[1] - 6, 2.0), (9.2, 19, 6)), lambda q: np.abs(q[:, 2] - 0.8) - 1.8), DARK)
    # Everything you were going to find.
    bag = melt(melt(ball((0, -31, 121), (23, 17, 21)), ball((0, -28, 139), (16, 13, 14)), 7), ball((13, -33, 111), 10), 6)
    c.add(both(rough(bag, 9, 1.0, 5), lambda q: q[:, 2] - 146), Finish("CFA86A", 0.95, second="8E6C38", grain=4, amount=0.6))
    c.add(rough(ring((0, -28, 146), 13.4, 2.8), 4, 0.8, 5), Finish("CFA86A", 0.95, second="8E6C38", grain=4, amount=0.6))
    gold_ = Finish("FFC82E", 0.25, 0.8, glow=0.16, second="D8901A", grain=6, amount=0.5)
    rng = np.random.default_rng(5)
    c.add(ball((0, -28, 146), (12.6, 12.6, 5)), gold_)
    for k in range(9):
        a, r = k * 2.4, 3.0 * np.sqrt(k)
        c.add(chiselled(ball((r * np.cos(a), -28 + r * np.sin(a), 152.5 - 0.35 * r), 4.6 + 1.6 * rng.random()), 5, 1.6, k), gold_)
    for x in (-1, 1):
        c.add(path([(x * 12, -21, 141), (x * 16, -8, 152), (x * 15, 6, 152), (x * 16.5, 12, 140), (x * 17, -6, 126), (x * 15, -21, 122)], [2.0] * 6), LEATHER)
    return o


FOLK = {
    "Snatcher": ("Female", snatcher, ("5E8A34", "5E8A34")),
    "Doorman": ("Male", doorman, ("26262E", "5E8A34")),
    "Yeti": ("Male", yeti, ("8FB0D8", "6C93C4")),
    "Moneyburner": ("Female", moneyburner, ("70707E", "CE3420")),
    "Priest": ("Male", priest, ("241A2E", "C9A08C")),
    "Meter": ("Male", meter, ("20284A", "D8A688")),
    "Rival": ("Male", rival, ("2F78D8", "D88A50"))}
MONSTERS.update(FOLK)
