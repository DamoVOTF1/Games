"""Draws a moment of a race the way the camera in the game sees it. Usage: python Tools/preview/scene.py AlderPark 8 out.png [wide] [samples] [share] [hurt]

share is how far through the camera's arrival it is, from 0 to 1, less than 0 for the close view and more than 1 for standing in the pits. Hurt is how broken everybody is, from 0 to 1."""
import json
import math
import os
import subprocess
import sys

import bpy

import look
from mathutils import Matrix

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..", "..")


LAND = None


def high(x, y):
    """How high the ground is, between the places that were written down."""
    fx, fy = min(max((x + 220) / 2, 0), 219.999), min(max((y + 160) / 2, 0), 159.999)
    i, j = int(fx), int(fy)
    a, b, c, d = LAND[j][i], LAND[j][i + 1], LAND[j + 1][i], LAND[j + 1][i + 1]
    return (a * (1 - fx + i) + b * (fx - i)) * (1 - fy + j) + (c * (1 - fx + i) + d * (fx - i)) * (fy - j)


def ground(area, pools, water, beyond):
    mats = {}
    m = bpy.data.materials.new("Ground")
    m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links
    tex = n.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(os.path.abspath(os.path.join(ROOT, "Content", "Textures", "Ground_%s.png" % area)))
    tex.image.alpha_mode = "CHANNEL_PACKED"
    tex.extension = "EXTEND"
    l.new(tex.outputs["Color"], n["Principled BSDF"].inputs["Base Color"])
    l.new(tex.outputs["Alpha"], n["Principled BSDF"].inputs["Roughness"])
    # One square metre at a time, leaving out the water
    verts, faces, known, uvs = [], [], {}, []
    def v(x, y, z=0.0):
        k = (x, y, z)
        if k not in known:
            known[k] = len(verts)
            verts.append((x, -y, high(x, y)))
        return known[k]
    wet = lambda x, y: any(p[0] <= x + 0.5 <= p[2] and p[1] <= y + 0.5 <= p[3] for p in pools)
    for x in range(-210, 210, 1):
        for y in range(-150, 130, 1):
            if not wet(x, y):
                faces.append((v(x, y), v(x, y + 1), v(x + 1, y + 1), v(x + 1, y)))
    mesh = bpy.data.meshes.new("Ground")
    mesh.from_pydata(verts, [], faces)
    uv = mesh.uv_layers.new()
    for loop in mesh.loops:
        p = mesh.vertices[loop.vertex_index].co
        uv.data[loop.index].uv = ((p.x + 132) / 264, (p.y + 66) / 132)
    mesh.materials.append(m)
    far = bpy.data.materials.new("Beyond")
    far.use_nodes = True
    far.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*look.linear(beyond), 1)
    far.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = 0.92
    mesh.materials.append(far)
    for f in mesh.polygons:
        c = f.center
        f.material_index = 0 if abs(c.x) < 131.5 and abs(c.y) < 65.5 else 1
        f.use_smooth = True
    bpy.context.scene.collection.objects.link(bpy.data.objects.new("Ground", mesh))
    stone = bpy.data.materials.new("Stone")
    stone.use_nodes = True
    stone.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (0.22, 0.20, 0.17, 1)
    for x0, y0, x1, y1 in pools:
        for a, b in (((x0, y0), (x1, y0)), ((x1, y0), (x1, y1)), ((x1, y1), (x0, y1)), ((x0, y1), (x0, y0))):
            w = bpy.data.meshes.new("Quay")
            w.from_pydata([(a[0], -a[1], 0), (b[0], -b[1], 0), (b[0], -b[1], -3), (a[0], -a[1], -3)], [], [(0, 1, 2, 3)])
            w.materials.append(stone)
            bpy.context.scene.collection.objects.link(bpy.data.objects.new("Quay", w))
    if pools:
        bpy.ops.mesh.primitive_plane_add(size=600, location=(0, 0, water))
        s = bpy.data.materials.new("Sea")
        s.use_nodes = True
        n, l = s.node_tree.nodes, s.node_tree.links
        b = n["Principled BSDF"]
        b.inputs["Base Color"].default_value = (0.012, 0.115, 0.150, 1)
        b.inputs["Roughness"].default_value = 0.12
        waves = n.new("ShaderNodeTexNoise")
        waves.inputs["Scale"].default_value = 0.9
        waves.inputs["Detail"].default_value = 4
        where = n.new("ShaderNodeTexCoord")
        l.new(where.outputs["Object"], waves.inputs["Vector"])
        bump = n.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value = 0.35
        l.new(waves.outputs[0], bump.inputs["Height"])
        l.new(bump.outputs[0], b.inputs["Normal"])
        bpy.context.object.data.materials.append(s)


def patch(area):
    """The finer picture where the cars line up, laid just over the other one."""
    cx, cy, wide, high = (float(v) for v in open(os.path.join(ROOT, "Content", "Textures", "Grid_%s.ini" % area)).read().split("At=")[1].split(","))
    mesh = bpy.data.meshes.new("Grid")
    a, b, c, d = cx - wide / 2, cx + wide / 2, cy - high / 2, cy + high / 2
    mesh.from_pydata([(a, -d, 0.002), (b, -d, 0.002), (b, -c, 0.002), (a, -c, 0.002)], [], [(0, 1, 2, 3)])
    uv = mesh.uv_layers.new()
    for loop, at in zip(uv.data, ((0, 1), (1, 1), (1, 0), (0, 0))):
        # Pictures start at the top in the game and at the bottom in here
        loop.uv = (at[0], 1 - at[1])
    m = bpy.data.materials.new("Grid")
    m.use_nodes = True
    n, l = m.node_tree.nodes, m.node_tree.links
    tex = n.new("ShaderNodeTexImage")
    tex.image = bpy.data.images.load(os.path.abspath(os.path.join(ROOT, "Content", "Textures", "Grid_%s.png" % area)))
    tex.image.alpha_mode = "CHANNEL_PACKED"
    l.new(tex.outputs["Color"], n["Principled BSDF"].inputs["Base Color"])
    l.new(tex.outputs["Alpha"], n["Principled BSDF"].inputs["Roughness"])
    mesh.materials.append(m)
    bpy.context.scene.collection.objects.link(bpy.data.objects.new("Grid", mesh))


def slabs(all_):
    """The bridges, which the game makes for itself."""
    by = {}
    for a, b, c, e, colour, rough in all_:
        by.setdefault((tuple(colour), rough), []).append((a, b, c, e))
    for (colour, rough), quads in by.items():
        mat = bpy.data.materials.new("Slab")
        mat.use_nodes = True
        mat.node_tree.nodes["Principled BSDF"].inputs["Base Color"].default_value = (*look.linear(colour), 1)
        mat.node_tree.nodes["Principled BSDF"].inputs["Roughness"].default_value = rough
        mesh = bpy.data.meshes.new("Slabs")
        mesh.from_pydata([(p[0], -p[1], p[2]) for q in quads for p in q], [], [(4 * i, 4 * i + 1, 4 * i + 2, 4 * i + 3) for i in range(len(quads))])
        mesh.materials.append(mat)
        bpy.context.scene.collection.objects.link(bpy.data.objects.new("Slabs", mesh))


def build(area, seconds, share=1.0, hurt=0.0):
    tool = os.environ.get("DESCRIBE_SCENE", os.path.join(ROOT, "Tests", "build", "describe_scene"))
    d = json.loads(subprocess.run([tool, area, str(seconds), str(share), str(hurt)], capture_output=True, text=True, check=True).stdout)
    look.fresh(sun=(-50, 38), strength=4.3, sky=0.85)
    global LAND
    LAND = [d["land"][k * 221:(k + 1) * 221] for k in range(161)]
    beyond = [float(v) / 255 for v in open(os.path.join(ROOT, "Content", "Tuning", area + ".ini")).read().split("\nBeyond=")[1].split("\n")[0].split(",")]
    ground(area, d["pools"], d["water"], beyond)
    patch(area)
    for model, at, yaw, size, stretch, main, second, climb in d["things"]:
        look.put(model, look.turn(*at, yaw=yaw, size=size, stretch=stretch, climb=climb), main, second)
    slabs(d["slabs"])
    for i, c in enumerate(d["cars"]):
        if c["model"] == "Kart":
            look.kart(c["at"], c["yaw"], c["main"], c["second"], c["steer"], 0.3 + i, c["roll"] * 1.6, c["pitch"] * 1.6, c["heave"], brake=c["brake"] > 0.2, panels=c["panels"], slope=c["slope"], bare=share > 1 and i == 0)
        else:
            look.car(c["at"], c["yaw"], c["main"], c["second"], c["steer"], 0.3, c["roll"], c["pitch"], c["heave"], brake=c["brake"] > 0.2)
    for model, at, yaw, pitch, roll, size, mirror, main, second in d["figures"]:
        look.put(model, Matrix.Translation(at) @ Matrix.Rotation(yaw, 4, "Z") @ Matrix.Rotation(-pitch, 4, "Y") @ Matrix.Rotation(-roll, 4, "X") @ Matrix.Diagonal((size, -size if mirror else size, size, 1)), main, second)
    for kind, at, turned, size, colour in d["bits"]:
        look.put({2: "Clod", 3: "Shard", 4: "LooseTyre"}[kind], look.turn(*at, yaw=turned, size=size), colour, colour)
    return d


def arriving(d):
    s = d["shot"]
    o = look.camera(s["eye"], s["at"], s["fov"], s["up"])
    if s["stop"] > 0:
        o.data.dof.use_dof = True
        o.data.sensor_width = 24.576
        o.data.lens = 24.576 / 2 / math.tan(math.radians(s["fov"]) / 2)
        o.data.dof.focus_distance = math.dist(s["eye"], s["at"])
        o.data.dof.aperture_fstop = s["stop"]


def from_above(d):
    e, t = d["eye"], d["tilt"]
    look.camera(e, (e[0], e[1] - math.sin(t), e[2] - math.cos(t)), d["fov"])


if __name__ == "__main__":
    area, seconds, out = sys.argv[1], float(sys.argv[2]), sys.argv[3]
    wide = int(sys.argv[4]) if len(sys.argv) > 4 else 1600
    share = float(sys.argv[6]) if len(sys.argv) > 6 else 1.0
    d = build(area, seconds, share, float(sys.argv[7]) if len(sys.argv) > 7 else 0.0)
    from_above(d) if share == 1 else arriving(d)
    look.render(out, (wide, wide * 9 // 16), int(sys.argv[5]) if len(sys.argv) > 5 else 16)
