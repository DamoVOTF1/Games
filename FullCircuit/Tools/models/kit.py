"""A few tools for making models in Blender and saving them the way the game reads them.

Metres. X is forwards, Y is to the left, Z is up; the game has Y to the right, so save() turns it over.

A colour is (r, g, b) from 0 to 1 as it looks on a screen. MAIN and SECOND are filled in by the game, so that every car
and every flag can bring its own two.
"""
import math
import os
import struct

import bpy  # has to come first, because it brings the other two with it
import bmesh
from mathutils import Matrix, Vector

MAIN = (1.0, 1.0, 1.0, 1.0)
SECOND = (1.0, 1.0, 1.0, 0.5)
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Content", "Models")


def paint(colour, shade=1.0):
    """A shade of MAIN or SECOND, or of anything else."""
    c = tuple(colour) + ((0.0,) if len(colour) == 3 else ())
    return (c[0] * shade, c[1] * shade, c[2] * shade, c[3])


class Model:
    def __init__(self, name):
        self.name = name
        self.parts = []
        self.skins = []

    def add(self, bm, colour, rough=0.5, metal=0.0, sharp=35.0):
        """Takes a finished piece. Edges that turn by more than sharp degrees stay edges."""
        mesh = bpy.data.meshes.new(self.name)
        bm.normal_update()
        bmesh.ops.triangulate(bm, faces=bm.faces[:])
        bm.to_mesh(mesh)
        bm.free()
        mesh.polygons.foreach_set("use_smooth", [True] * len(mesh.polygons))
        mesh.set_sharp_from_angle(angle=math.radians(sharp))
        self.parts.append((mesh, paint(colour), rough, metal))

    def skin(self, corners, normals, faces, colours, rough=0.8):
        """A finished surface that knows which way it faces everywhere, with a colour for each face. rough is one number, or one for each face."""
        self.skins.append((corners, normals, faces, colours, rough))

    # ---- Shapes

    def box(self, at, size, colour, bevel=0.0, turn=0.0, tip=0.0, lean=0.0, taper=(1.0, 1.0), **look):
        """The middle of the box is at `at`. taper makes the top smaller, along and across."""
        bm = bmesh.new()
        bmesh.ops.create_cube(bm, size=1.0)
        for v in bm.verts:
            if v.co.z > 0:
                v.co.x *= taper[0]
                v.co.y *= taper[1]
            v.co = Vector((v.co.x * size[0], v.co.y * size[1], v.co.z * size[2]))
        if bevel > 0:
            bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bevel, segments=2, affect="EDGES", profile=0.5)
        self.place(bm, at, turn, tip, lean)
        self.add(bm, colour, **look)

    def place(self, bm, at, turn=0.0, tip=0.0, lean=0.0):
        m = Matrix.Translation(Vector(at)) @ Matrix.Rotation(turn, 4, "Z") @ Matrix.Rotation(tip, 4, "Y") @ Matrix.Rotation(lean, 4, "X")
        bmesh.ops.transform(bm, matrix=m, verts=bm.verts[:])

    def tube(self, a, b, radius, colour, end=None, sides=8, **look):
        a, b = Vector(a), Vector(b)
        bm = bmesh.new()
        bmesh.ops.create_cone(bm, cap_ends=True, segments=sides, radius1=radius, radius2=radius if end is None else end, depth=(b - a).length)
        m = Matrix.Translation((a + b) / 2) @ (b - a).to_track_quat("Z", "Y").to_matrix().to_4x4()
        bmesh.ops.transform(bm, matrix=m, verts=bm.verts[:])
        self.add(bm, colour, **look)

    def ball(self, at, size, colour, detail=2, rough_up=0.0, seed=0, turn=0.0, tip=0.0, **look):
        import random
        dice = random.Random(seed)
        bm = bmesh.new()
        bmesh.ops.create_icosphere(bm, subdivisions=detail, radius=1.0)
        for v in bm.verts:
            v.co *= 1.0 + dice.uniform(-rough_up, rough_up)
            v.co = Vector((v.co.x * size[0], v.co.y * size[1], v.co.z * size[2]))
        self.place(bm, at, turn, tip)
        self.add(bm, colour, **look)

    def loft(self, rings, colour, closed=True, caps=True, **look):
        """Skin over a row of rings, each a list of points in the same order."""
        bm = bmesh.new()
        rows = [[bm.verts.new(p) for p in ring] for ring in rings]
        n = len(rows[0])
        for a, b in zip(rows, rows[1:]):
            for i in range(n if closed else n - 1):
                j = (i + 1) % n
                bm.faces.new((a[i], a[j], b[j], b[i]))
        if caps and closed:
            bm.faces.new(list(reversed(rows[0])))
            bm.faces.new(rows[-1])
        bmesh.ops.remove_doubles(bm, verts=bm.verts[:], dist=1e-5)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        self.add(bm, colour, **look)

    def spun(self, outline, colour, sides=24, axis="Y", at=(0, 0, 0), **look):
        """Turns an outline of (radius, along) pairs round an axis, like a potter's wheel."""
        rings = []
        for k in range(sides):
            a = 2 * math.pi * k / sides
            ring = []
            for r, along in outline:
                p = {"Y": (r * math.cos(a), along, r * math.sin(a)), "Z": (r * math.cos(a), r * math.sin(a), along), "X": (along, r * math.cos(a), r * math.sin(a))}[axis]
                ring.append(tuple(p[i] + at[i] for i in range(3)))
            rings.append(ring)
        rings.append(rings[0])
        self.loft(rings, colour, closed=False, caps=False, **look)

    def plate(self, points, thick, colour, bevel=0.0, **look):
        """A flat shape seen from above, points being (x, y) at height z of the third number."""
        bm = bmesh.new()
        low = [bm.verts.new((p[0], p[1], p[2] - thick / 2)) for p in points]
        high = [bm.verts.new((p[0], p[1], p[2] + thick / 2)) for p in points]
        n = len(points)
        bm.faces.new(low)
        bm.faces.new(high)
        for i in range(n):
            j = (i + 1) % n
            bm.faces.new((low[i], low[j], high[j], high[i]))
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
        if bevel > 0:
            bmesh.ops.bevel(bm, geom=bm.edges[:], offset=bevel, segments=1, affect="EDGES")
        self.add(bm, colour, **look)

    # ---- Saving

    def save(self):
        """Each corner is a place, a direction, a colour, and how shiny and metal it is."""
        known, corners, indexes = {}, [], []
        for mesh, colour, rough, metal in self.parts:
            normals = mesh.corner_normals
            for poly in mesh.polygons:
                three = []
                for loop in poly.loop_indices:
                    p = mesh.vertices[mesh.loops[loop].vertex_index].co
                    n = normals[loop].vector
                    key = (round(p.x, 5), round(-p.y, 5), round(p.z, 5), round(n.x, 3), round(-n.y, 3), round(n.z, 3)) + tuple(int(round(max(0, min(1, c)) * 255)) for c in colour) + (metal, rough)
                    if key not in known:
                        known[key] = len(corners)
                        corners.append(key)
                    three.append(known[key])
                indexes += [three[0], three[2], three[1]]
        for places, normals, faces, colours, rough in self.skins:
            for i, face in enumerate(faces):
                c, r = paint(colours[i]), rough if isinstance(rough, float) else float(rough[i])
                three = []
                for v in face:
                    p, n = places[v], normals[v]
                    key = (round(float(p[0]), 5), round(-float(p[1]), 5), round(float(p[2]), 5), round(float(n[0]), 3), round(-float(n[1]), 3), round(float(n[2]), 3)) + tuple(int(round(max(0, min(1, x)) * 255)) for x in c) + (0.0, r)
                    if key not in known:
                        known[key] = len(corners)
                        corners.append(key)
                    three.append(known[key])
                # Some are too thin to be anything once they are written down.
                if len({corners[k][:3] for k in three}) == 3:
                    indexes += [three[0], three[2], three[1]]
        os.makedirs(OUT, exist_ok=True)
        with open(os.path.join(OUT, self.name + ".mesh"), "wb") as f:
            f.write(b"FCM1" + struct.pack("<II", len(corners), len(indexes) // 3))
            for c in corners:
                f.write(struct.pack("<6f4B2f", *c))
            f.write(struct.pack("<%dI" % len(indexes), *indexes))
        xs = [c[0] for c in corners], [c[1] for c in corners], [c[2] for c in corners]
        print("%-14s %6d triangles  %s" % (self.name, len(indexes) // 3, "  ".join("%.2f..%.2f" % (min(v), max(v)) for v in xs)))


def egg(x, wide, high, z, square=2.6, sides=20, flat=None):
    """A ring round X: between a circle (2) and a box (big). flat cuts off everything below that height."""
    ring = []
    for k in range(sides):
        a = 2 * math.pi * k / sides
        c, s = math.cos(a), math.sin(a)
        y = wide * math.copysign(abs(c) ** (2 / square), c)
        h = z + high * math.copysign(abs(s) ** (2 / square), s)
        ring.append((x, y, h if flat is None else max(h, flat)))
    return ring


def pan(at, wide, across, z, square=2.6, sides=24):
    """A ring lying flat."""
    return [(at + p[2], p[1], z) for p in egg(0, across, wide, 0, square, sides)]


def shifted(ring, y=0.0, z=0.0):
    return [(p[0], p[1] + y, p[2] + z) for p in ring]
