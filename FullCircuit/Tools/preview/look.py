"""Draws the game's own models in Blender, for checking how they look without Unreal."""
import math
import os
import struct

import bpy
import numpy as np
from mathutils import Matrix, Vector

HERE = os.path.dirname(os.path.abspath(__file__))
CONTENT = os.path.join(HERE, "..", "..", "Content")
FLIP = Matrix.Diagonal((1, -1, 1, 1))
_meshes, _skins = {}, {}


def linear(c):
    return tuple((x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4) for x in c)


def fresh(sun=(-46, 35), strength=3.2, sky=0.9, lens_shadow=0.6):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    _meshes.clear()
    _skins.clear()
    scene = bpy.context.scene
    world = bpy.data.worlds.new("Sky")
    scene.world = world
    world.use_nodes = True
    world.node_tree.nodes["Background"].inputs[0].default_value = (0.42, 0.60, 0.95, 1)
    world.node_tree.nodes["Background"].inputs[1].default_value = sky
    light = bpy.data.lights.new("Sun", "SUN")
    light.energy = strength
    light.angle = math.radians(lens_shadow)
    light.color = (1.0, 0.93, 0.82)
    lamp = bpy.data.objects.new("Sun", light)
    scene.collection.objects.link(lamp)
    # Comes from this compass direction, at this height
    away, high = math.radians(sun[0]), math.radians(sun[1])
    to_sun = Vector((math.sin(away) * math.cos(high), math.cos(away) * math.cos(high), math.sin(high)))
    lamp.rotation_euler = (to_sun).to_track_quat("Z", "Y").to_euler()
    return scene


def mesh(name):
    if name in _meshes:
        return _meshes[name]
    raw = open(os.path.join(CONTENT, "Models", name + ".mesh"), "rb").read()
    assert raw[:4] == b"FCM1", name
    many, tris = struct.unpack("<II", raw[4:12])
    v = np.frombuffer(raw, dtype=np.dtype([("p", "<3f4"), ("n", "<3f4"), ("c", "4u1"), ("s", "<2f4")]), count=many, offset=12)
    i = np.frombuffer(raw, dtype="<u4", offset=12 + many * 36, count=tris * 3).reshape(-1, 3)
    assert len(raw) == 12 + many * 36 + tris * 12, name
    m = bpy.data.meshes.new(name)
    m.from_pydata((v["p"] * [1, -1, 1]).tolist(), [], i[:, ::-1].tolist())
    colours = m.color_attributes.new("Paint", "BYTE_COLOR", "POINT")
    colours.data.foreach_set("color_srgb", (v["c"] / 255.0).astype(np.float32).ravel())
    shine = m.attributes.new("Shine", "FLOAT_VECTOR", "POINT")
    shine.data.foreach_set("vector", np.column_stack([v["s"], np.zeros(many)]).astype(np.float32).ravel())
    m.polygons.foreach_set("use_smooth", [True] * len(m.polygons))
    m.normals_split_custom_set_from_vertices((v["n"] * [1, -1, 1]).tolist())
    _meshes[name] = m
    return m


def skin(glow=0.0):
    if glow in _skins:
        return _skins[glow]
    s = bpy.data.materials.new("Skin")
    s.use_nodes = True
    t = s.node_tree
    n, l = t.nodes, t.links
    b = n["Principled BSDF"]
    vc = n.new("ShaderNodeVertexColor")
    vc.layer_name = "Paint"
    main, second = n.new("ShaderNodeAttribute"), n.new("ShaderNodeAttribute")
    for a, name in ((main, "Main"), (second, "Second")):
        a.attribute_type = "OBJECT"
        a.attribute_name = name
    pick = lambda edge: (lambda c: (l.new(vc.outputs["Alpha"], c.inputs[0]), setattr(c, "operation", "GREATER_THAN"), c.inputs[1].__setattr__("default_value", edge), c)[-1])(n.new("ShaderNodeMath"))
    def mix(a, bb, f, kind="MIX"):
        x = n.new("ShaderNodeMix")
        x.data_type = "RGBA"
        x.blend_type = kind
        if f is None:
            x.inputs["Factor"].default_value = 1
        else:
            l.new(f.outputs[0], x.inputs["Factor"])
        for sock, src in ((6, a), (7, bb)):
            if isinstance(src, tuple):
                x.inputs[sock].default_value = src
            else:
                l.new(src, x.inputs[sock])
        return x.outputs[2]
    tint = mix(mix((1, 1, 1, 1), second.outputs["Color"], pick(0.25)), main.outputs["Color"], pick(0.75))
    colour = mix(vc.outputs["Color"], tint, None, "MULTIPLY")
    l.new(colour, b.inputs["Base Color"])
    shine = n.new("ShaderNodeAttribute")
    shine.attribute_name = "Shine"
    split = n.new("ShaderNodeSeparateXYZ")
    l.new(shine.outputs["Vector"], split.inputs[0])
    l.new(split.outputs[0], b.inputs["Metallic"])
    l.new(split.outputs[1], b.inputs["Roughness"])
    if glow:
        l.new(colour, b.inputs["Emission Color"])
        b.inputs["Emission Strength"].default_value = glow
    _skins[glow] = s
    return s


def put(name, matrix, main=(1, 1, 1), second=(1, 1, 1), glow=0.0):
    """matrix is in the game's directions."""
    m = mesh(name)
    if not m.materials:
        m.materials.append(skin(glow))
    o = bpy.data.objects.new(name, m)
    o.matrix_world = FLIP @ matrix @ FLIP
    o["Main"] = linear(main)
    o["Second"] = linear(second)
    bpy.context.scene.collection.objects.link(o)
    return o


def turn(x=0, y=0, z=0, yaw=0.0, size=1.0, stretch=1.0, climb=0.0):
    return Matrix.Translation((x, y, z)) @ Matrix.Rotation(yaw, 4, "Z") @ Matrix.Rotation(-climb, 4, "Y") @ Matrix.Diagonal((size * stretch, size, size, 1))


def car(at=(0, 0), yaw=0.0, main=(0.93, 0.15, 0.17), second=(0.98, 0.96, 0.92), steer=0.0, spin=0.3, roll=0.0, pitch=0.0, heave=0.0, travel=(0, 0, 0, 0), brake=False):
    base = turn(at[0], at[1], 0, yaw)
    lean = base @ Matrix.Translation((0, 0, heave)) @ Matrix.Rotation(-roll, 4, "X") @ Matrix.Rotation(-pitch, 4, "Y")
    for part in ("Car_Body", "Car_FrontWing", "Car_RearWing"):
        put(part, lean, main, second)
    put("Car_Helmet", lean @ Matrix.Translation((-0.06, 0, 0.60)) @ Matrix.Rotation(steer * 0.8, 4, "Z"), main, second)
    if brake:
        put("Car_Light", lean, (1, 0.05, 0.03), (1, 0.05, 0.03), glow=8.0)
    for i, (x, y) in enumerate(((1.662, -0.81), (1.662, 0.81), (-1.388, -0.81), (-1.388, 0.81))):
        put("Car_WheelFront" if i < 2 else "Car_WheelRear", base @ Matrix.Translation((x, y, 0.31 + travel[i])) @ Matrix.Rotation(steer if i < 2 else 0, 4, "Z") @ Matrix.Rotation(-spin, 4, "Y"), main, second)


def kart(at=(0, 0), yaw=0.0, main=(0.93, 0.15, 0.17), second=(0.98, 0.96, 0.92), steer=0.0, spin=0.3, roll=0.0, pitch=0.0, heave=0.0, lean=0.0, brake=False, panels=None, slope=(0, 0), bare=False):
    """panels are what Look/Panels.cpp says about each one: where it has gone, how it has turned, how dark it is and whether it is there."""
    up = Vector((-slope[0], -slope[1], 1)).normalized()
    base = Matrix.Translation((at[0], at[1], at[2] if len(at) > 2 else 0)) @ Vector((0, 0, 1)).rotation_difference(up).to_matrix().to_4x4() @ Matrix.Rotation(yaw, 4, "Z")
    body = base @ Matrix.Translation((0, 0, heave)) @ Matrix.Rotation(-roll, 4, "X") @ Matrix.Rotation(-pitch, 4, "Y")
    put("Kart_Frame", body, main, second)
    put("Kart_Driver", body @ Matrix.Translation((-0.30, 0, 0.25)) @ Matrix.Rotation(-lean, 4, "X") @ Matrix.Translation((0.30, 0, -0.25)), main, second)
    put("Kart_Head" if bare else "Kart_Helmet", body @ Matrix.Translation((-0.30, 0, 0.25)) @ Matrix.Rotation(-lean, 4, "X") @ Matrix.Translation((-0.10, 0, 0.65)) @ Matrix.Rotation(steer * 0.9, 4, "Z"), main, second)
    put("Kart_Steering", body @ Matrix.Translation((0.25, 0, 0.62)) @ Matrix.Rotation(0.55, 4, "Y") @ Matrix.Rotation(-steer * 2.2, 4, "X"), main, second)
    if brake:
        put("Kart_Light", body, (1, 0.05, 0.03), (1, 0.05, 0.03), glow=9.0)
    names = ("Kart_Nose", "Kart_Rear", "Kart_PodLeft", "Kart_PodRight")
    for i, name in enumerate(names):
        p = panels[i] if panels else None
        if p and p["gone"]:
            continue
        m, k = Matrix.Identity(4), 1.0
        if p:
            m = Matrix.Translation(p["pivot"]) @ Matrix.Translation(p["move"]) @ Matrix.Rotation(p["yaw"], 4, "Z") @ Matrix.Rotation(-p["pitch"], 4, "Y") @ Matrix.Rotation(-p["roll"], 4, "X") @ Matrix.Translation([-v for v in p["pivot"]])
            k = p["shade"]
        put(name, body @ m, tuple(c * k for c in main), tuple(c * k for c in second))
    for i, (x, y) in enumerate(((0.946, -0.81), (0.946, 0.81), (-0.714, -0.81), (-0.714, 0.81))):
        put("Kart_WheelFront" if i < 2 else "Kart_WheelRear", base @ Matrix.Translation((x, y, 0.215)) @ Matrix.Rotation(steer if i < 2 else 0, 4, "Z") @ Matrix.Rotation(-spin, 4, "Y"), main, second)


def camera(eye, at, wide, up=(0, -1, 0)):
    """eye and at in the game's directions; wide is the field of view from side to side in degrees."""
    cam = bpy.data.cameras.new("Eye")
    cam.angle = math.radians(wide)
    cam.clip_end = 3000
    o = bpy.data.objects.new("Eye", cam)
    e, a = Vector((eye[0], -eye[1], eye[2])), Vector((at[0], -at[1], at[2]))
    z = (e - a).normalized()
    x = Vector((up[0], -up[1], up[2])).cross(z).normalized()
    y = z.cross(x)
    o.matrix_world = Matrix.Translation(e) @ Matrix((x, y, z)).transposed().to_4x4()
    bpy.context.scene.collection.objects.link(o)
    bpy.context.scene.camera = o
    return o


def render(path, size=(1280, 720), samples=24):
    s = bpy.context.scene
    s.render.engine = "CYCLES"
    s.cycles.device = "CPU"
    s.cycles.samples = samples
    s.cycles.use_denoising = True
    s.cycles.max_bounces = 3
    s.render.resolution_x, s.render.resolution_y = size
    s.render.filepath = os.path.abspath(path)
    s.view_settings.view_transform = "AgX"
    s.view_settings.look = "AgX - Medium High Contrast"
    bpy.ops.render.render(write_still=True)
