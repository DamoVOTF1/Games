"""Makes the faces that come up on the display when somebody is on the radio, into Content/Textures/Face_*.png. None of them is anybody: each is a few
dozen round shapes melted together by the numbers in PEOPLE. Needs: pip install bpy scikit-image numpy Pillow

    python Tools/make_faces.py                 all of them
    python Tools/make_faces.py AlphaOne        only the ones whose names start like that

Each picture is four side by side: mouth shut, half open, open, and eyes shut. UI/PilotHUD.cpp picks one by how loud the voice is.
"""
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector
from PIL import Image, ImageFilter
from skimage import measure

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Content", "Textures")
SIZE = 256

# X is to their left as we see it, Y towards us, and Z up. A head is a little over two high, with its middle between the ears.
PEOPLE = {
    "SectorControl": dict(skin="b98a6c", hair="2a1a12", eyes="4a3524", jaw=0.90, chin=0.90, nose=0.90, lips=1.15, brow=0.80, style="bun", wears="headset", suit="39536a", age=0.2, woman=True),
    "AlphaOne": dict(skin="c99578", hair="5b3220", eyes="5a7c8c", jaw=1.10, chin=1.12, nose=1.08, lips=0.85, brow=1.20, style="short", wears="helmet", suit="4a5258", mark="d9661b", beard=0.55, age=0.7),
    "AlphaTwo": dict(skin="7a4c34", hair="120d0a", eyes="2c1c12", jaw=1.02, chin=1.0, nose=1.05, lips=1.20, brow=0.95, style="short", wears="helmet", suit="4a5258", mark="2f8fd0", age=0.2),
    "AlphaThree": dict(skin="d8ab90", hair="a8763a", eyes="4f7a56", jaw=0.90, chin=0.92, nose=0.88, lips=1.10, brow=0.78, style="short", wears="helmet", suit="4a5258", mark="e4c04a", age=0.1, woman=True),
    "Warthog": dict(skin="8f5f42", hair="17100c", eyes="2e1d12", jaw=0.93, chin=0.95, nose=0.95, lips=1.20, brow=0.82, style="crop", wears="headset", suit="c05a1e", age=0.3, woman=True),
    "DeckControl": dict(skin="c2927a", hair="6d6a66", eyes="5d6a70", jaw=1.16, chin=1.05, nose=1.16, lips=0.80, brow=1.15, style="short", wears="muffs", suit="c79a22", beard=0.9, age=0.9),
    "CaptainMarsh": dict(skin="caa08a", hair="8d8a88", eyes="52707e", jaw=0.94, chin=0.98, nose=0.96, lips=0.92, brow=0.88, style="bun", wears="collar", suit="1d2b3c", age=0.8, woman=True),
    "LtCommanderOskker": dict(skin="b5836a", hair="221a16", eyes="3c2f26", jaw=1.08, chin=1.10, nose=1.10, lips=0.85, brow=1.15, style="swept", wears="collar", suit="3a4a3c", beard=0.25, age=0.6),
}
# How far open the mouth is, how wide, and how far shut the eyes are
LOOKS = [(0.0, 1.0, 0.0), (0.45, 0.97, 0.0), (1.0, 0.92, 0.05), (0.0, 1.0, 1.0)]


def linear(text):
    c = [int(text[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return tuple(a / 12.92 if a <= 0.04045 else ((a + 0.055) / 1.055) ** 2.4 for a in c)


class Clay:
    """A block of space, and how far everywhere in it is from the nearest surface."""

    def __init__(self, low, high, step):
        axes = [np.arange(a, b, step, dtype=np.float32) for a, b in zip(low, high)]
        self.p = np.stack(np.meshgrid(*axes, indexing="ij"), -1)
        self.low, self.step = np.array(low), step

    def ball(self, at, r):
        r = np.broadcast_to(np.array(r, np.float32), 3)
        q = self.p - np.array(at, np.float32)
        a = np.linalg.norm(q / r, axis=-1)
        b = np.linalg.norm(q / (r * r), axis=-1)
        return a * (a - 1) / np.maximum(b, 1e-6)

    def rod(self, a, b, ra, rb=None):
        rb = ra if rb is None else rb
        a, b = np.array(a, np.float32), np.array(b, np.float32)
        d = b - a
        t = np.clip(((self.p - a) @ d) / (d @ d), 0, 1)
        return np.linalg.norm(self.p - a - t[..., None] * d, axis=-1) - (ra + (rb - ra) * t)

    def line(self, points, r, k=0.03):
        out = None
        r = np.broadcast_to(np.array(r, float), len(points))
        for i in range(len(points) - 1):
            one = self.rod(points[i], points[i + 1], r[i], r[i + 1])
            out = one if out is None else melt(out, one, k)
        return out

    def skin(self, d, name, material, colour=None, smooth=2):
        """Turns it into something that can be seen."""
        if d.min() > 0 or d.max() < 0:
            return None
        v, f, n, _ = measure.marching_cubes(d, 0.0, spacing=(self.step,) * 3, gradient_direction="ascent")
        v += self.low
        me = bpy.data.meshes.new(name)
        me.from_pydata(v.tolist(), [], f.tolist())
        me.polygons.foreach_set("use_smooth", np.ones(len(f), bool))
        if colour is not None:
            c = colour(v)
            a = me.color_attributes.new("paint", "FLOAT_COLOR", "POINT")
            a.data.foreach_set("color", np.concatenate([c, np.ones((len(c), 1))], 1).astype(np.float32).ravel())
        me.materials.append(material)
        me.update()
        o = bpy.data.objects.new(name, me)
        bpy.context.collection.objects.link(o)
        if smooth:
            m = o.modifiers.new("Soft", "SMOOTH")
            m.factor, m.iterations = 0.5, smooth
        return o


def melt(a, b, k):
    h = np.clip(0.5 + 0.5 * (b - a) / k, 0, 1)
    return b + (a - b) * h - k * h * (1 - h)


def carve(a, b, k):
    return -melt(-a, b, k)


def material(name, colour=None, rough=0.5, metal=0.0, flesh=0.0, glow=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    b = m.node_tree.nodes["Principled BSDF"]
    if colour is None:
        a = m.node_tree.nodes.new("ShaderNodeVertexColor")
        a.layer_name = "paint"
        m.node_tree.links.new(a.outputs[0], b.inputs["Base Color"])
    else:
        b.inputs["Base Color"].default_value = (*colour, 1)
    b.inputs["Roughness"].default_value = rough
    b.inputs["Metallic"].default_value = metal
    if flesh:
        b.inputs["Subsurface Weight"].default_value = flesh
        b.inputs["Subsurface Radius"].default_value = (0.10, 0.035, 0.018)
        b.inputs["Subsurface Scale"].default_value = 0.6
        # A little of its own, as if the skin were never quite the same twice
        n, r = m.node_tree.nodes.new("ShaderNodeTexNoise"), m.node_tree.nodes.new("ShaderNodeBump")
        n.inputs["Scale"].default_value = 34
        r.inputs["Strength"].default_value = 0.07
        m.node_tree.links.new(n.outputs[0], r.inputs["Height"])
        m.node_tree.links.new(r.outputs[0], b.inputs["Normal"])
    if glow:
        b.inputs["Emission Color"].default_value = (*(colour or (1, 1, 1)), 1)
        b.inputs["Emission Strength"].default_value = glow
    return m


def build(who, look):
    open_, wide, shut = look
    is_ = PEOPLE[who]
    woman, age = is_.get("woman", False), is_["age"]
    j, c, no, li, br = is_["jaw"], is_["chin"], is_["nose"], is_["lips"], is_["brow"]
    k = Clay((-1.05, -1.25, -1.75), (1.05, 1.32, 1.38), 0.0185)
    drop = 0.10 * open_                                  # how far the jaw goes down
    # ---- The head
    d = k.ball((0, -0.12, 0.30), (0.78, 0.96, 0.92))
    d = melt(d, k.ball((0, 0.16, 0.34), (0.66, 0.66, 0.66)), 0.20)                       # forehead
    d = melt(d, k.ball((0, 0.17, -0.34 - drop * 0.5), (0.58 * j, 0.60, 0.50)), 0.22)     # lower face
    d = melt(d, k.ball((0, 0.06, -0.50 - drop), (0.63 * j, 0.52, 0.32)), 0.18)           # jaw
    d = melt(d, k.ball((0, 0.50, -0.70 - drop), (0.29 * c * j, 0.215, 0.165 * c)), 0.20)   # chin
    for s in (-1, 1):
        d = melt(d, k.ball((s * 0.42, 0.46, -0.08), (0.20, 0.22, 0.16)), 0.18)           # cheeks
    d = melt(d, k.rod((0, -0.30, -0.6), (0, -0.42, -1.9), 0.42 if woman else 0.53, 0.46 if woman else 0.60), 0.16)
    # Brow, and the hollows the eyes are in
    d = melt(d, k.line([(-0.50, 0.52, 0.27), (-0.28, 0.73, 0.315), (0, 0.765, 0.26), (0.28, 0.73, 0.315), (0.50, 0.52, 0.27)], [0.05, 0.085 * br, 0.06, 0.085 * br, 0.05], 0.05), 0.11)
    for s in (-1, 1):
        d = carve(d, k.ball((s * 0.285, 0.90, 0.12), (0.185, 0.20, 0.125)), 0.10)
    # Nose
    nose = k.rod((0, 0.735, 0.20), (0, 0.965 * (0.5 + 0.5 * no) + 0.03, -0.155), 0.060, 0.098 * no)
    d = melt(d, nose, 0.10)
    for s in (-1, 1):
        d = melt(d, k.ball((s * 0.098 * no, 0.845, -0.185), (0.072 * no, 0.088, 0.062)), 0.045)
        d = carve(d, k.ball((s * 0.055 * no, 0.915, -0.262), (0.030, 0.042, 0.032)), 0.025)
    # The fold from the nose to the mouth, deeper with the years
    for s in (-1, 1):
        d = carve(d, k.line([(s * 0.185, 0.840, -0.205), (s * 0.285, 0.800, -0.36), (s * 0.315, 0.735, -0.50)], 0.012 + 0.012 * age), 0.05 + 0.03 * age)
    # Lips, and what is between them
    up, low = -0.400, -0.400 - 0.150 * open_
    w = 0.235 * wide
    arc = lambda z, lift, y: [(-w, y - 0.115, z - 0.010), (-w * 0.5, y - 0.018, z + lift), (0, y + 0.012, z + lift * 0.55), (w * 0.5, y - 0.018, z + lift), (w, y - 0.115, z - 0.010)]
    d = melt(d, k.line(arc(up + 0.030 * li, 0.022, 0.752), [0.012, 0.030 * li, 0.036 * li, 0.030 * li, 0.012]), 0.045)
    d = melt(d, k.line(arc(low - 0.044 * li, -0.020, 0.738), [0.012, 0.038 * li, 0.046 * li, 0.038 * li, 0.012]), 0.045)
    gap = k.ball((0, 0.775, (up + low) / 2 - 0.004), (w * 0.93, 0.20, 0.0075 + 0.082 * open_))
    d = carve(d, gap, 0.012)
    # Eyelids: a cap over each eye with a slit in it
    eye = [(s * 0.285, 0.615, 0.118) for s in (-1, 1)]
    for s, e in zip((-1, 1), eye):
        x = (k.p[..., 0] - e[0]) * s
        z = k.p[..., 2] - e[2]
        cap = k.ball(e, (0.180, 0.176, 0.170))
        arch = np.clip(1 - (x / 0.148) ** 2, 0, None)
        top = (0.046 - 0.012 * age) * arch ** 0.62 + 0.010 * x / 0.15
        bottom = -0.040 * arch ** 0.7
        top = top * (1 - shut) + (bottom + 0.004) * shut
        slit = np.maximum(z - top, bottom - z)
        slit = np.maximum(slit, 0.52 - k.p[..., 1])
        d = melt(d, np.maximum(cap, -np.where(arch > 0, slit, 1.0) * 1.0), 0.018)
        d = carve(d, np.where(arch > 0, np.maximum(slit, k.ball(e, (0.20, 0.30, 0.18))), 1.0), 0.008)
    # Ears
    if is_["wears"] != "helmet":
        for s in (-1, 1):
            ear = k.ball((s * 0.80, -0.10, 0.06), (0.060, 0.125, 0.190))
            ear = carve(ear, k.ball((s * 0.868, -0.05, 0.08), (0.05, 0.075, 0.120)), 0.03)
            d = melt(d, ear, 0.04)
    flesh, hair = np.array(linear(is_["skin"])), np.array(linear(is_["hair"]))

    def face(v):
        """Redder at the lips, the nose and the cheeks, and darker where there is stubble."""
        out = np.tile(flesh, (len(v), 1))
        x, y, z = v.T
        near = lambda at, r: np.exp(-(((v - np.array(at)) / np.array(r)) ** 2).sum(1))
        red = flesh * np.array([1.12, 0.72, 0.68])
        for s in (-1, 1):
            out += (red - out) * (0.35 * near((s * 0.40, 0.6, -0.12), (0.20, 0.3, 0.16)))[:, None]
        out += (red - out) * (0.35 * near((0, 0.98, -0.16), (0.11, 0.12, 0.09)))[:, None]
        mouth = np.clip(1.15 - ((x / (w * 1.02)) ** 2 + ((z - (up + low) / 2 + 0.006) / (0.075 * li + 0.080 * open_)) ** 2), 0, 1) * (y > 0.60)
        lips = flesh * (np.array([1.02, 0.52, 0.50]) if woman else np.array([0.94, 0.64, 0.60]))
        out += (lips - out) * np.clip(mouth * 2.2, 0, 1)[:, None] * 0.85
        out[(y < 0.70) & (np.abs(x) < w * 0.95) & (z < up + 0.01) & (z > low - 0.02) & (y > 0.40)] *= 0.10
        if is_.get("beard"):
            low_ = np.clip((-0.14 - 0.42 * np.clip(y - 0.35, 0, 1) - z) / 0.26, 0, 1) * np.clip((y + 0.15) / 0.25, 0, 1) * (z > -1.05) * (1 - np.clip(mouth * 3, 0, 1))
            low_ = np.maximum(low_, np.exp(-((z + 0.315) / 0.045) ** 2 - (x / 0.26) ** 2) * (y > 0.7))
            out += (hair * 0.9 - out) * (low_ * is_["beard"] * 0.80)[:, None]
        for s in (-1, 1):
            out *= (1 - (0.16 + 0.16 * age) * near((s * 0.285, 0.72, 0.035), (0.16, 0.12, 0.06)))[:, None]
        return np.clip(out, 0, 1)
    k.skin(d, "Head", material("Flesh", None, 0.46 + 0.06 * age, flesh=0.22), face)
    # ---- Eyes, teeth, brows
    white, iris = linear("bdb8b0"), linear(is_["eyes"])
    for e in eye:
        bpy.ops.mesh.primitive_uv_sphere_add(radius=0.158, location=e, segments=48, ring_count=32, rotation=(-math.pi / 2, 0, 0))
        o = bpy.context.object
        for q in o.data.polygons:
            q.use_smooth = True
        a = o.data.color_attributes.new("paint", "FLOAT_COLOR", "POINT")
        for i, v in enumerate(o.data.vertices):
            t = math.degrees(math.acos(max(-1, min(1, v.co.z / 0.158))))
            a.data[i].color = (*((0.004, 0.004, 0.005) if t < 12 else tuple(q * (1.3 if t < 22 else 0.45) for q in iris) if t < 29 else white), 1)
        o.data.materials.append(material("Eye", None, 0.06))
    if open_ > 0:
        bpy.ops.mesh.primitive_uv_sphere_add(radius=1, location=(0, 0.47, up - 0.005), segments=40, ring_count=20)
        bpy.context.object.scale = (w * 0.80, 0.20, 0.040)
        bpy.context.object.data.materials.append(material("Teeth", linear("d9d2c4"), 0.25))
    hairy = material("Hair", tuple(hair * 0.9), 0.55)
    brow = np.minimum(*[k.line([(s * 0.105, 0.845, 0.232), (s * 0.20, 0.850, 0.262), (s * 0.32, 0.812, 0.288), (s * 0.46, 0.670, 0.262)], [0.020 * br, 0.027 * br, 0.024 * br, 0.009]) for s in (-1, 1)])
    k.skin(brow + 0.004 * np.sin(k.p[..., 0] * 90 + k.p[..., 2] * 40), "Brow", material("Brow", tuple(hair * 0.55), 0.7), smooth=0)
    # ---- Hair
    if is_["wears"] != "helmet":
        grow = {"short": 0.050, "crop": 0.040, "swept": 0.095, "bun": 0.070}[is_["style"]]
        x, y, z = k.p[..., 0], k.p[..., 1], k.p[..., 2]
        cap = k.ball((0, -0.14, 0.31), (0.78 + grow, 0.97 + grow, 0.93 + grow))
        line = 0.74 - 0.05 * np.cos(x * 3.2) if is_["style"] != "swept" else 0.72 - 0.05 * np.cos(x * 4)
        keep = np.minimum(np.maximum(z - 0.0, -(line - y * 0.0) + z + 0.0), 10)
        front = np.where(y > (0.24 if is_["style"] == "bun" else 0.10), line - 0.22 * np.clip(0.55 - y, 0, 1) * 1.6 - z, np.where(y > -0.16, (-0.30 if is_["style"] == "bun" else 0.18) - z, -0.62 - z))
        hair_ = np.maximum(cap, front * 0.8)
        hair_ = hair_ + 0.007 * np.sin(x * 62 + np.sin(y * 9) * 2.0) + 0.006 * np.sin(x * 31 + y * 17 + z * 9)
        if is_["style"] == "bun":
            hair_ = melt(hair_, k.ball((0, -1.02, 0.55), (0.26, 0.20, 0.26)), 0.06)
        k.skin(hair_, "Hair", hairy, smooth=3)
    # ---- What they wear
    suit, dark, steel = material("Suit", linear(is_["suit"]), 0.75), material("Dark", linear("16191b"), 0.45), material("Steel", linear("8a9093"), 0.3, 0.9)
    big = Clay((-2.3, -1.6, -2.4), (2.3, 1.1, -0.6), 0.035)
    body = melt(big.ball((0, -0.45, -2.38), (1.75 if not woman else 1.50, 0.72, 0.95)), big.ball((0, -0.25, -2.24), (1.05, 0.72, 1.0)), 0.25)
    for s in (-1, 1):
        body = melt(body, big.ball((s * (1.30 if not woman else 1.10), -0.5, -2.08), (0.55, 0.55, 0.52)), 0.25)
    big.skin(body, "Suit", suit)
    ring = lambda at, r, t, flat, m, tilt=0.0: (bpy.ops.mesh.primitive_torus_add(location=at, major_radius=r, minor_radius=t, major_segments=72, minor_segments=20, rotation=(tilt, 0, 0)), bpy.context.object.data.materials.append(m), setattr(bpy.context.object, "scale", flat), [setattr(q, "use_smooth", True) for q in bpy.context.object.data.polygons])
    if is_["wears"] == "helmet":
        k2 = Clay((-1.35, -1.55, -1.25), (1.35, 1.35, 1.65), 0.022)
        shell = k2.ball((0, -0.13, 0.27), (1.02, 1.17, 1.14))
        shell = melt(shell, k2.ball((0, 0.02, -0.55), (0.84, 0.86, 0.48)), 0.22)
        inside = np.maximum(k2.ball((0, -0.13, 0.27), (0.90, 1.05, 1.02)), -1)
        hole = k2.ball((0, 1.05, -0.10), (0.685, 1.05, 0.86))
        shell = carve(carve(shell, k2.ball((0, -0.08, 0.15), (0.89, 1.02, 1.08)), 0.03), hole, 0.05)
        shell = np.maximum(shell, -(k2.p[..., 2] + 1.02))
        mark = np.array(linear(is_["mark"]))
        pale = np.array(linear("c9cbc8"))

        def painted(v):
            out = np.tile(pale, (len(v), 1))
            out[(np.abs(v[:, 0]) < 0.20) & (v[:, 2] > 0.5)] = mark
            out[(np.abs(v[:, 0]) > 0.24) & (np.abs(v[:, 0]) < 0.28) & (v[:, 2] > 0.5)] = mark
            out[(v[:, 2] < -0.52)] = np.array(linear("3a4044"))
            return out
        k2.skin(shell, "Helmet", material("Shell", None, 0.28), painted)
        # The visor, up, and the rim it comes down to
        up_ = np.maximum(np.abs(k2.ball((0, -0.06, 0.38), (1.07, 1.20, 1.13))) - 0.022, np.maximum(0.80 - k2.p[..., 2] - 0.10 * k2.p[..., 1], k2.p[..., 2] - 1.30))
        up_ = np.maximum(up_, 0.05 - k2.p[..., 1])
        k2.skin(up_, "Visor", material("Visor", linear("1d3a46"), 0.05, 0.8))
        for s in (-1, 1):
            bpy.ops.mesh.primitive_cylinder_add(radius=0.19, depth=0.14, location=(s * 1.02, -0.02, 0.10), rotation=(0, math.pi / 2, 0), vertices=48)
            bpy.context.object.data.materials.append(dark)
        k.skin(k.line([(0.80, 0.35, -0.50), (0.62, 0.72, -0.62), (0.34, 0.92, -0.60)], [0.030, 0.026, 0.040]), "Boom", dark)
        ring((0, -0.26, -1.10), 0.72, 0.13, (1, 1, 0.9), steel)
    elif is_["wears"] in ("headset", "muffs"):
        fat = is_["wears"] == "muffs"
        band = k.line([(math.cos(t) * 0.905, -0.10, 0.20 + math.sin(t) * 1.085) for t in np.linspace(-0.12, math.pi + 0.12, 26)], 0.042 if fat else 0.026)
        k.skin(band, "Band", dark)
        cup = linear("c05a1e") if fat else linear("2a3034")
        for s in ((-1, 1) if fat else (1,)):
            bpy.ops.mesh.primitive_uv_sphere_add(radius=1, location=(s * 0.87, -0.10, 0.06), segments=40, ring_count=24)
            o = bpy.context.object
            o.scale = (0.16 if fat else 0.10, 0.25 if fat else 0.19, 0.30 if fat else 0.22)
            o.data.materials.append(material("Cup", cup, 0.35))
            for q in o.data.polygons:
                q.use_smooth = True
        k.skin(k.line([(0.90, 0.02, -0.10), (0.80, 0.50, -0.40), (0.52, 0.84, -0.53), (0.33, 0.915, -0.545)], [0.020, 0.018, 0.018, 0.044]), "Boom", dark)
        ring((0, -0.26, -1.20), 0.60, 0.10, (1, 1, 1.0), suit)
    else:
        # A high collar with the rank on it
        ring((0, -0.24, -1.17), 0.60, 0.10, (1, 1, 2.0), suit, 0.10)
        gold = material("Gold", linear("d8a840"), 0.25, 0.9)
        for s in (-1, 1):
            for n in range(3):
                bpy.ops.mesh.primitive_cube_add(size=1, location=(s * (0.30 + n * 0.10), 0.40 - n * 0.055, -1.17))
                o = bpy.context.object
                o.scale, o.rotation_euler = (0.06, 0.035, 0.15), (0, 0, -s * 0.5)
                o.data.materials.append(gold)


def shoot(path):
    s = bpy.context.scene
    s.render.engine = "CYCLES"
    s.cycles.samples, s.cycles.use_denoising, s.cycles.max_bounces = 40, True, 4
    s.render.resolution_x = s.render.resolution_y = SIZE
    s.render.film_transparent = True
    s.view_settings.view_transform = "AgX"
    s.view_settings.look = "AgX - Medium High Contrast"
    w = bpy.data.worlds.new("Room")
    s.world = w
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (0.10, 0.16, 0.20, 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = 0.32
    # A screen in front of them and to one side, a cold light behind, and a warm one low down
    for at, power, size, colour in (((2.6, 3.0, 2.0), 120, 1.3, (1.0, 0.93, 0.84)), ((-3.2, 2.4, 0.2), 26, 2.0, (0.50, 0.78, 1.0)), ((-2.4, -2.2, 2.4), 330, 0.8, (0.45, 0.80, 1.0)), ((2.6, -2.4, 1.2), 200, 0.8, (0.45, 0.80, 1.0)), ((0, 2.6, -2.2), 12, 1.4, (1.0, 0.75, 0.5))):
        l = bpy.data.lights.new("Lamp", "AREA")
        l.energy, l.size, l.color = power, size, colour
        o = bpy.data.objects.new("Lamp", l)
        o.location = at
        o.rotation_euler = (Vector((0, 0, 0)) - Vector(at)).to_track_quat("-Z", "Y").to_euler()
        bpy.context.collection.objects.link(o)
    c = bpy.data.cameras.new("Eye")
    c.lens = 92
    o = bpy.data.objects.new("Eye", c)
    at = Vector((0.95, 7.4, 0.22))
    o.location = at
    o.rotation_euler = (Vector((0, 0, -0.06)) - at).to_track_quat("-Z", "Y").to_euler()
    bpy.context.collection.objects.link(o)
    s.camera = o
    s.render.filepath = path
    bpy.ops.render.render(write_still=True)


def over_the_air(image):
    """What a picture looks like after a few thousand kilometres: a little blue, a little soft, and nothing where there is nothing."""
    a = np.array(image, float) / 255
    c, alpha = a[..., :3], a[..., 3:]
    grey = (c * [0.30, 0.59, 0.11]).sum(-1, keepdims=True)
    c = c * 0.80 + grey * np.array([0.55, 0.98, 1.10]) * 0.20
    edge = np.array(image.split()[3].filter(ImageFilter.GaussianBlur(5)), float)[..., None] / 255
    c = c * alpha * 1.06 + np.array([0.05, 0.20, 0.26]) * edge * (1 - alpha)
    return Image.fromarray((np.clip(c, 0, 1) * 255).astype(np.uint8))


if __name__ == "__main__":
    for who in PEOPLE:
        if len(sys.argv) > 1 and not who.startswith(tuple(sys.argv[1:])):
            continue
        strip = Image.new("RGB", (SIZE * 4, SIZE))
        for i, look in enumerate(LOOKS):
            bpy.ops.wm.read_factory_settings(use_empty=True)
            bpy.ops.preferences.addon_enable(module="cycles")
            build(who, look)
            shoot("/tmp/face.png")
            strip.paste(over_the_air(Image.open("/tmp/face.png").convert("RGBA")), (i * SIZE, 0))
        strip.save(os.path.join(OUT, "Face_%s.png" % who), optimize=True)
        print("Face_" + who, flush=True)
