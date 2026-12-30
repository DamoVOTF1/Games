"""Looks at the ships and the sky without Unreal, using the same files. Needs: pip install bpy

    python Tools/preview/look.py out.png Warthog 700,-900,250 0,0,0 40
    fifthpoint_scene 90 120 > scene.json && python Tools/preview/look.py scene.json          the mission at those seconds, from the cockpit
"""
import math
import os
import struct
import sys

import bpy
import numpy as np
from mathutils import Matrix, Vector

CONTENT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Content")
SUN_WAY = (-0.25, -0.85, 0.40)     # towards it; the same as in World.ini
SUN_COLOUR = (1.0, 0.86, 0.68)


def flip(p):
    """Blender is right-handed and Unreal is not."""
    return (p[0], -p[1], p[2])


def read(name):
    with open(os.path.join(CONTENT, "Models", name + ".ship"), "rb") as f:
        assert f.read(4) == b"FPS2"
        nv, nf = struct.unpack("<II", f.read(8))
        kind = [("p", "<f4", 3), ("uv", "<f4", 2), ("big", "<f4", 2), ("n", "i1", 4), ("t", "i1", 4), ("c", "u1", 4), ("s", "u1", 4)]
        v = np.frombuffer(f.read(nv * 44), dtype=kind)
        return v, np.frombuffer(f.read(nf * 12), "<u4").reshape(-1, 3)


def picture(nodes, name, colour=False, place=None, links=None):
    n = nodes.new("ShaderNodeTexImage")
    path = os.path.join(CONTENT, "Textures", name + ".png")
    n.image = bpy.data.images.load(path, check_existing=True)
    n.image.colorspace_settings.name = "sRGB" if colour else "Non-Color"
    if place is not None:
        links.new(place, n.inputs["Vector"])
    return n


def hull_material(glow=9.0):
    m = bpy.data.materials.get("Hull")
    if m:
        return m
    m = bpy.data.materials.new("Hull")
    m.use_nodes = True
    t, l = m.node_tree.nodes, m.node_tree.links
    b = t["Principled BSDF"]

    def maths(kind, a, c=None, clamp=False):
        n = t.new("ShaderNodeMath")
        n.operation, n.use_clamp = kind, clamp
        for i, x in enumerate((a, c)):
            if x is not None:
                if isinstance(x, (int, float)):
                    n.inputs[i].default_value = x
                else:
                    l.new(x, n.inputs[i])
        return n.outputs[0]
    uv = t.new("ShaderNodeUVMap")
    uv.uv_map = "place"
    big = t.new("ShaderNodeUVMap")
    big.uv_map = "big"
    paint = t.new("ShaderNodeAttribute")
    paint.attribute_name = "paint"
    made = t.new("ShaderNodeAttribute")
    made.attribute_name = "made"
    parts = t.new("ShaderNodeSeparateXYZ")
    l.new(made.outputs["Vector"], parts.inputs[0])
    shine = t.new("ShaderNodeAttribute")
    shine.attribute_name = "shine"
    d = t.new("ShaderNodeSeparateColor")
    l.new(picture(t, "Hull_D", False, uv.outputs[0], l).outputs[0], d.inputs[0])
    g = t.new("ShaderNodeSeparateColor")
    l.new(picture(t, "Grime_D", False, big.outputs[0], l).outputs[0], g.inputs[0])
    k = maths("MULTIPLY", maths("MULTIPLY", d.outputs[0], 2.0), maths("MULTIPLY", g.outputs[0], 2.0))
    ao = maths("ADD", maths("MULTIPLY", parts.outputs[2], 0.65), 0.35)
    k = maths("MULTIPLY", k, ao)
    mul = t.new("ShaderNodeVectorMath")
    mul.operation = "SCALE"
    l.new(paint.outputs["Color"], mul.inputs[0])
    l.new(k, mul.inputs["Scale"])
    l.new(mul.outputs[0], b.inputs["Base Color"])
    l.new(parts.outputs[0], b.inputs["Metallic"])
    l.new(maths("ADD", parts.outputs[1], maths("MULTIPLY", maths("SUBTRACT", d.outputs[2], 0.5), 0.9), True), b.inputs["Roughness"])
    nm = t.new("ShaderNodeNormalMap")
    nm.uv_map = "place"
    nm.inputs["Strength"].default_value = 0.8
    l.new(picture(t, "Hull_N", False, uv.outputs[0], l).outputs[0], nm.inputs["Color"])
    l.new(nm.outputs[0], b.inputs["Normal"])
    l.new(paint.outputs["Color"], b.inputs["Emission Color"])
    l.new(maths("MULTIPLY", shine.outputs["Fac"], glow), b.inputs["Emission Strength"])
    return m


MESHES = {}


def ship(name, at=(0, 0, 0), x=(1, 0, 0), z=(0, 0, 1), scale=1.0):
    if name not in MESHES:
        v, f = read(name)
        me = bpy.data.meshes.new(name)
        p = v["p"].copy()
        p[:, 1] *= -1
        f = f[:, ::-1]
        me.from_pydata(p.tolist(), [], f.tolist())
        c = v["c"][:, :3] / 255.0
        c = np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
        a = me.color_attributes.new("paint", "FLOAT_COLOR", "POINT")
        a.data.foreach_set("color", np.concatenate([c, np.ones((len(c), 1))], 1).astype(np.float32).ravel())
        a = me.attributes.new("made", "FLOAT_VECTOR", "POINT")
        a.data.foreach_set("vector", (v["s"][:, :3] / 255.0).astype(np.float32).ravel())
        a = me.attributes.new("shine", "FLOAT", "POINT")
        a.data.foreach_set("value", (v["c"][:, 3] / 255.0).astype(np.float32))
        uv = me.uv_layers.new(name="place")
        uv.data.foreach_set("uv", v["uv"][f.ravel()].astype(np.float32).ravel())
        uv = me.uv_layers.new(name="big")
        uv.data.foreach_set("uv", v["big"][f.ravel()].astype(np.float32).ravel())
        n = v["n"][:, :3] / 127.0
        n[:, 1] *= -1
        me.normals_split_custom_set_from_vertices(n.tolist())
        me.materials.append(hull_material())
        MESHES[name] = me
    o = bpy.data.objects.new(name, MESHES[name])
    x, z = Vector(x).normalized(), Vector(z)
    y = Vector((-1, -1, -1))
    y = x.cross(z).normalized() * -1          # right, as Unreal has it
    z = x.cross(y).normalized()
    # Its own axes, each turned over the same way as the place is
    ax, ay, az = Vector(flip(x)), -Vector(flip(y)), Vector(flip(z))
    m = Matrix((ax, ay, az)).transposed().to_4x4()
    m.translation = Vector(flip(at))
    o.matrix_world = m @ Matrix.Scale(scale, 4)
    bpy.context.collection.objects.link(o)
    return o


def painted(name, strength, cut=False):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    t, l = m.node_tree.nodes, m.node_tree.links
    t.remove(t["Principled BSDF"])
    p = picture(t, name, True)
    e = t.new("ShaderNodeEmission")
    e.inputs[1].default_value = strength
    l.new(p.outputs[0], e.inputs[0])
    last = e
    if cut:
        last = t.new("ShaderNodeMixShader")
        l.new(p.outputs[1], last.inputs[0])
        l.new(t.new("ShaderNodeBsdfTransparent").outputs[0], last.inputs[1])
        l.new(e.outputs[0], last.inputs[2])
    l.new(last.outputs[0], t["Material Output"].inputs[0])
    return m


def sky(eye):
    """The same dome and sheets as World/SpaceWorld.cpp."""
    def put(points, faces, places, material):
        me = bpy.data.meshes.new("Sky")
        me.from_pydata([flip(np.asarray(p, float) + eye) for p in points], [], faces)
        uv = me.uv_layers.new(name="place")
        for k, i in enumerate(i for f in faces for i in f):
            uv.data[k].uv = (places[i][0], 1 - places[i][1])
        me.materials.append(material)
        o = bpy.data.objects.new("Sky", me)
        o.visible_shadow = False
        bpy.context.collection.objects.link(o)
    round_, up = 96, 48
    points, places, faces = [], [], []
    for j in range(up + 1):
        for i in range(round_ + 1):
            u, v = i / round_, j / up
            lon, lat = (u * 2 - 1) * math.pi, (0.5 - v) * math.pi
            points.append(np.array([math.cos(lat) * math.cos(lon), math.cos(lat) * math.sin(lon), math.sin(lat)]) * 4e5)
            places.append((u, v))
    for j in range(up):
        for i in range(round_):
            a = j * (round_ + 1) + i
            faces.append((a, a + 1, a + round_ + 2, a + round_ + 1))
    put(points, faces, places, painted("Sky", 0.75))
    for name, way, wide, strength in (("Giant", (0.86, 0.44, -0.10), 50, 0.95), ("Moon", (0.90, -0.36, 0.20), 6, 1.1)):
        way = np.array(way) / np.linalg.norm(way)
        right = np.cross((0, 0, 1), way)
        right /= np.linalg.norm(right)
        top = np.cross(way, right)
        h = 2e5 * math.tan(math.radians(wide / 2))
        corners = [way * 2e5 + right * a * h + top * b * h for a, b in ((-1, 1), (1, 1), (1, -1), (-1, -1))]
        put(corners, [(0, 1, 2, 3)], [(0, 0), (1, 0), (1, 1), (0, 1)], painted(name, strength, True))


def bay_lights(at, x, z):
    y = np.cross(z, x)
    for k in range(6):
        p = np.array(at) + np.array(x) * (26 if k % 2 else -36) + y * (-8 + 42 * (k // 2)) + np.array(z) * 11
        l = bpy.data.lights.new("Bay", "POINT")
        l.energy, l.shadow_soft_size = 1500 * 4 * math.pi / 1.0, 3
        o = bpy.data.objects.new("Bay", l)
        o.location = flip(p)
        bpy.context.collection.objects.link(o)


def scene(shot, path, eye=None, to=None, wide=78, cockpit=True, samples=48, size=(1280, 720), exposure=0.0):
    start(*size, samples)
    w = bpy.context.scene.world.node_tree.nodes["Background"]
    w.inputs[1].default_value = 0.0
    at, x, z = (np.array(a) for a in shot["me"])
    y = np.cross(z, x)
    for name, a, b, c in shot["things"]:
        ship(name, a, b, c)
        if name == "Warthog":
            bay_lights(a, b, c)
    if eye is None:
        eye = at + x * 3.0 + z * 1.18
        to, up = eye + x * 100, z
        if cockpit:
            ship("Cockpit", eye, x, z)
    else:
        ship("Chiron", at, x, z)
        up = (0, 0, 1)
    sky(np.array(eye, float))
    for way, energy, colour in (((0.35, 0.75, 0.55), 0.55, (0.36, 0.72, 0.88)), ((0.86, 0.44, -0.10), 0.75, (1.0, 0.72, 0.48))):
        fill = bpy.data.lights.new("Fill", "SUN")
        fill.energy, fill.color, fill.use_shadow = energy, colour, False
        o = bpy.data.objects.new("Fill", fill)
        o.rotation_euler = Vector(flip(way)).to_track_quat("Z", "Y").to_euler()
        bpy.context.collection.objects.link(o)
    bpy.data.lights["Sun"].energy = 9.0
    shoot(path, eye, to, wide, up, exposure)


def nodes(name):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    t, l = m.node_tree.nodes, m.node_tree.links
    t.remove(t["Principled BSDF"])

    def maths(kind, a, b=None):
        n = t.new("ShaderNodeMath")
        n.operation = kind
        for i, x in enumerate((a, b)):
            if isinstance(x, (int, float)):
                n.inputs[i].default_value = x
            elif x is not None:
                l.new(x, n.inputs[i])
        return n.outputs[0]

    def tinted(colour, much):
        n = t.new("ShaderNodeVectorMath")
        n.operation = "SCALE"
        if isinstance(colour, tuple):
            n.inputs[0].default_value = colour
        else:
            l.new(colour, n.inputs[0])
        l.new(much, n.inputs["Scale"])
        return n.outputs[0]

    def plus(a, b):
        n = t.new("ShaderNodeVectorMath")
        l.new(a, n.inputs[0]), l.new(b, n.inputs[1])
        return n.outputs[0]

    def moved(uv, u, v):
        a, b = t.new("ShaderNodeUVMap"), t.new("ShaderNodeVectorMath")
        a.uv_map = uv
        l.new(a.outputs[0], b.inputs[0])
        b.inputs[1].default_value = (u, v, 0)
        return b.outputs[0]

    def attribute(which):
        n = t.new("ShaderNodeAttribute")
        n.attribute_name = which
        return n

    def finish(colour, add):
        e = t.new("ShaderNodeEmission")
        l.new(colour, e.inputs[0])
        last = e
        if add:
            last = t.new("ShaderNodeAddShader")
            l.new(e.outputs[0], last.inputs[0]), l.new(t.new("ShaderNodeBsdfTransparent").outputs[0], last.inputs[1])
        l.new(last.outputs[0], t["Material Output"].inputs[0])
        return m
    return t, l, maths, tinted, plus, moved, attribute, finish


def hole_material(veins, flash, dawn, slide, reach):
    """M_Hole in Tools/make_material.py."""
    t, l, maths, tinted, plus, moved, attribute, finish = nodes("Hole")
    parts = []
    for uv, k in (("place", 1.0), ("big", -0.6)):
        n = t.new("ShaderNodeSeparateColor")
        l.new(picture(t, "Passage_D", False, moved(uv, 0, slide * k), l).outputs[0], n.inputs[0])
        parts.append(n)
    cloud = maths("ADD", maths("MULTIPLY", parts[0].outputs[0], 0.55), maths("MULTIPLY", parts[1].outputs[0], 0.6))
    square = maths("MULTIPLY", cloud, cloud)
    view = t.new("ShaderNodeCameraData")
    fog = maths("MAXIMUM", maths("SUBTRACT", 1.0, maths("DIVIDE", view.outputs["View Z Depth"], reach)), 0.0)
    fog = maths("MULTIPLY", fog, fog)
    cold = tinted((0.10, 0.16, 0.24), maths("MULTIPLY", square, 0.16))
    vein = tinted((0.20, 0.55, 0.80), maths("MULTIPLY", maths("ADD", parts[0].outputs[1], maths("MULTIPLY", parts[1].outputs[1], 0.7)), veins))
    strike = tinted((0.55, 0.78, 1.0), maths("MULTIPLY", maths("ADD", maths("MULTIPLY", parts[1].outputs[2], 4.0), maths("MULTIPLY", square, 0.55)), flash))
    dark = tinted(plus(plus(cold, vein), strike), fog)
    light = tinted(attribute("paint").outputs["Color"], maths("MULTIPLY", maths("ADD", maths("MULTIPLY", square, 1.6), 0.05), dawn))
    return finish(plus(dark, light), False)


def veil_material(name, colour, slide, coloured=True):
    """M_Veil in Tools/make_material.py."""
    t, l, maths, tinted, plus, moved, attribute, finish = nodes("Veil")
    n = t.new("ShaderNodeSeparateColor")
    l.new(picture(t, name, True, moved("place", 0, slide), l).outputs[0], n.inputs[0])
    much = n.outputs[0]
    if coloured:
        w = t.new("ShaderNodeSeparateColor")
        l.new(attribute("paint").outputs["Color"], w.inputs[0])
        much = maths("MULTIPLY", much, w.outputs[0])
    return finish(tinted(tuple(colour), much), True)


def sprites(sparks, eye):
    """The same as ASpaceWorld::Sprite, all in one go."""
    a = [(np.array(at), np.array(way), w, h, c) for at, way, w, h, c in sparks]
    points, colours = [], []
    for at, way, w, h, c in a:
        to = np.asarray(eye, float) - at
        to /= max(np.linalg.norm(to), 1e-9)
        if h <= 0:
            way, h = np.cross(to, (0.0, 1.0, 0.0)), w
        way = way / max(np.linalg.norm(way), 1e-9)
        side = np.cross(way, to)
        side /= max(np.linalg.norm(side), 1e-9)
        points += [flip(at + side * x * w / 2 + way * y * h / 2) for x, y in ((-1, 1), (1, 1), (1, -1), (-1, -1))]
        colours += [(*c, 1)] * 4
    me = bpy.data.meshes.new("Sparks")
    me.from_pydata(points, [], [(i, i + 1, i + 2, i + 3) for i in range(0, len(points), 4)])
    uv = me.uv_layers.new(name="place")
    uv.data.foreach_set("uv", np.tile(np.array([0, 1, 1, 1, 1, 0, 0, 0], np.float32), len(a)))
    k = me.color_attributes.new("paint", "FLOAT_COLOR", "POINT")
    k.data.foreach_set("color", np.array(colours, np.float32).ravel())
    t, l, maths, tinted, plus, moved, attribute, finish = nodes("Spark")
    n = t.new("ShaderNodeSeparateColor")
    l.new(picture(t, "Glow", True, moved("place", 0, 0), l).outputs[0], n.inputs[0])
    me.materials.append(finish(tinted(attribute("paint").outputs["Color"], n.outputs[0]), True))
    o = bpy.data.objects.new("Sparks", me)
    o.visible_shadow = o.visible_diffuse = o.visible_glossy = False
    bpy.context.collection.objects.link(o)


def crossing(shot, path, samples=24, size=(960, 540), me=None):
    """One moment of the arrival, from gate.cpp."""
    start(*size, samples)
    world = bpy.context.scene
    world.cycles.transparent_max_bounces = 64
    world.world.node_tree.nodes["Background"].inputs[1].default_value = 0.0
    lamp = bpy.data.lights.new("Lamp", "POINT")
    lamp.energy, lamp.color, lamp.shadow_soft_size = shot["lamp"] * 9e4, [min(1, c) for c in shot["lampcolour"]], 4
    o = bpy.data.objects.new("Lamp", lamp)
    o.location = flip(shot["lampat"])
    bpy.context.collection.objects.link(o)
    dead = shot["inside"]
    if dead:
        eye, to, wide = (3.0, 0, 1.18), (103.0, 0, 1.18), 82
        bpy.data.lights["Sun"].energy = 3.0 * shot["dawn"]
        at, x, y, z = shot["passage"]
        for name in ("Passage", "Debris"):
            o = ship(name, at, x, z)
            if name == "Passage":
                me_ = o.data.copy()
                me_.materials.clear()
                me_.materials.append(hole_material(0.30 + 0.5 * shot["dawn"], shot["flash"], 0.35 + 3.4 * shot["dawn"], 0, 760))
                o.data = me_
        ship("Cockpit", eye, (1, 0, 0), (0, 0, 1))
        sky(np.array(eye, float))
    else:
        eye, wide = (330.0, -44.0, 16.0), 66
        to = me if me and me[0] > 40 else (0, 0, 0)
        for d in shot["veils"]:
            c, k = math.cos(d["turn"]), math.sin(d["turn"])
            up = (0, -k, c)
            if d["disc"]:
                ms = bpy.data.meshes.new("Disc")
                r, u = np.array((0, c, k)), np.array(up)
                h = d["size"][1] / 2
                ms.from_pydata([flip(r * a * h + u * b * h + np.array((d["x"], 0, 0))) for a, b in ((-1, 1), (1, 1), (1, -1), (-1, -1))], [], [(0, 1, 2, 3)])
                uv = ms.uv_layers.new(name="place")
                uv.data.foreach_set("uv", np.array([0, 1, 1, 1, 1, 0, 0, 0], np.float32))
                ms.materials.append(veil_material("Spiral", d["colour"], 0, False))
                bpy.context.collection.objects.link(bpy.data.objects.new("Disc", ms))
                continue
            o = ship("Funnel", (d["x"], 0, 0), (1, 0, 0), up)
            o.matrix_world = o.matrix_world @ Matrix.Diagonal((*[max(a, 0.01) for a in d["size"]], 1))
            o.data = o.data.copy()
            o.data.materials.clear()
            o.data.materials.append(veil_material("Swirl", d["colour"], d["slide"]))
        ms = bpy.data.meshes.new("Dark")
        h = shot["dark"] / 2
        ms.from_pydata([flip((-60, a * h, b * h)) for a, b in ((-1, 1), (1, 1), (1, -1), (-1, -1))], [], [(0, 1, 2, 3)])
        uv = ms.uv_layers.new(name="place")
        uv.data.foreach_set("uv", np.array([0, 1, 1, 1, 1, 0, 0, 0], np.float32))
        ms.materials.append(painted("Dark", 1.0, True))
        bpy.context.collection.objects.link(bpy.data.objects.new("Dark", ms))
        if me:
            ship("Chiron", me)
        sky(np.array(eye, float))
        bpy.data.lights["Sun"].energy = 9.0
    sprites(shot["sparks"], eye)
    shoot(path, eye, to, wide)


def start(wide=1280, high=720, samples=48):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    MESHES.clear()
    bpy.ops.preferences.addon_enable(module="cycles")
    s = bpy.context.scene
    s.render.engine = "CYCLES"
    s.cycles.samples = samples
    s.cycles.use_denoising = True
    s.cycles.max_bounces = 3
    s.render.resolution_x, s.render.resolution_y = wide, high
    s.view_settings.view_transform = "AgX"
    s.view_settings.look = "AgX - Medium High Contrast"
    w = bpy.data.worlds.new("Sky")
    s.world = w
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs[0].default_value = (0.10, 0.14, 0.19, 1)
    w.node_tree.nodes["Background"].inputs[1].default_value = 0.35
    sun = bpy.data.lights.new("Sun", "SUN")
    sun.energy, sun.color, sun.angle = 5.0, SUN_COLOUR, 0.006
    o = bpy.data.objects.new("Sun", sun)
    o.rotation_euler = Vector(flip(SUN_WAY)).to_track_quat("Z", "Y").to_euler()
    bpy.context.collection.objects.link(o)


def shoot(path, eye, to, wide=50, up=(0, 0, 1), exposure=0.0):
    s = bpy.context.scene
    c = bpy.data.cameras.new("Eye")
    c.angle, c.clip_start, c.clip_end = math.radians(wide), 0.05, 1e7
    o = bpy.data.objects.new("Eye", c)
    e, t = Vector(flip(eye)), Vector(flip(to))
    f = (t - e).normalized()
    r = f.cross(Vector(flip(up))).normalized()
    u = r.cross(f)
    m = Matrix((r, u, -f)).transposed().to_4x4()
    m.translation = e
    o.matrix_world = m
    bpy.context.collection.objects.link(o)
    s.camera = o
    s.view_settings.exposure = exposure
    s.render.filepath = os.path.abspath(path)
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    if sys.argv[1].endswith(".json"):
        import json
        for shot in json.load(open(sys.argv[1])):
            scene(shot, "scene-%d.png" % shot["t"])
        sys.exit()
    numbers = lambda text: tuple(float(a) for a in text.split(","))
    start()
    ship(sys.argv[2])
    shoot(sys.argv[1], numbers(sys.argv[3]), numbers(sys.argv[4]), float(sys.argv[5]))
