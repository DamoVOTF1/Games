"""Creates the game's materials in /Game/Materials.

M_Kit     bikes and riders: painted, and takes the rider's two colours, Main and Second
M_Prop    the same for scenery, where every copy brings its own two colours
M_People  the same again, jumping up and down
M_Cloth   one colour, flapping
M_Leaves  painted, moving in the wind, and no two quite the same shade
M_Sign    one of the pictures in Signs.png. Every copy says which
M_Number  a rider's number, cut out
M_Ground  the land and the track
M_Sea
M_Lamp    shines
M_Dust    soft, see-through, with a colour and strength for each copy
M_Haze    light, added to what is behind it: fire, sparks and the glow round lamps

Run by PackageWindows.bat inside the Unreal editor. It has no renderer there, so nothing in here may call
recompile_material. Setting the usage at the end applies the graph instead, and packaging compiles the shaders.
Trouble with one is reported, and does not stop the others.
"""
import unreal

FOLDER = "/Game/Materials"
edit = unreal.MaterialEditingLibrary
prop = unreal.MaterialProperty
INSTANCED = unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES


class Graph:
    """A small helper for wiring up one material."""

    def __init__(self, name):
        self.name = name
        self.row = 0
        tools = unreal.AssetToolsHelpers.get_asset_tools()
        self.material = tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())

    def check(self, worked, what):
        if not worked:
            raise RuntimeError(self.name + ": could not " + what)

    def node(self, kind, inputs=None, **settings):
        """Adds a node. inputs maps an input's name to a node; use "" for a node's only input."""
        self.row += 1
        made = edit.create_material_expression(self.material, getattr(unreal, "MaterialExpression" + kind), -2000 + 180 * (self.row % 10), 140 * self.row)
        self.check(made, "add a " + kind)
        for key, value in settings.items():
            made.set_editor_property(key, value)
        for pin, source in (inputs or {}).items():
            # A pair is a node and the name of one of its outputs.
            source, output = source if isinstance(source, tuple) else (source, "")
            self.check(edit.connect_material_expressions(source, output, made, pin), "connect " + kind + " " + pin)
        return made

    def number(self, value):
        return self.node("Constant", r=value)

    def mask(self, source, channels):
        return self.node("ComponentMask", {"": source}, r="r" in channels, g="g" in channels, b="b" in channels, a="a" in channels)

    def times(self, first, *others):
        for other in others:
            first = self.node("Multiply", {"A": first, "B": self.number(other) if isinstance(other, (int, float)) else other})
        return first

    def plus(self, first, *others):
        for other in others:
            first = self.node("Add", {"A": first, "B": self.number(other) if isinstance(other, (int, float)) else other})
        return first

    def mix(self, a, b, share):
        return self.node("LinearInterpolate", {"A": a, "B": b, "Alpha": share})

    def limit(self, source):
        return self.node("Clamp", {"": source})

    def sine(self, source):
        """period 1 would be a whole turn for every 1; this one is in radians."""
        return self.node("Sine", {"": source}, period=6.2831853)

    def join(self, a, b):
        return self.node("AppendVector", {"A": a, "B": b})

    def scalar(self, name, value):
        return self.node("ScalarParameter", parameter_name=name, default_value=value)

    def colour(self, name, r=1.0, g=1.0, b=1.0):
        return self.node("VectorParameter", parameter_name=name, default_value=unreal.LinearColor(r, g, b, 1.0))

    def picture(self, name, place):
        return self.node("TextureSampleParameter2D", {"Coordinates": place}, parameter_name=name)

    def painted(self):
        """The colour stored on the model. It arrives with the sRGB curve still on it."""
        return self.node("Power", {"Base": (self.node("VertexColor"), "RGB")}, const_exponent=2.2)

    def own(self, index):
        """Three numbers that each copy brings with it, as a colour."""
        white = unreal.LinearColor(1.0, 1.0, 1.0, 1.0)
        return self.node("VertexInterpolator", {"": self.node("PerInstanceCustomData3Vector", const_default_value=white, data_index=index)})

    def own_number(self, index, usual=0.0):
        return self.node("VertexInterpolator", {"": self.node("PerInstanceCustomData", const_default_value=usual, data_index=index)})

    def coloured(self, main, second):
        """The paint, with somebody's two colours laid over it where the model asks for them."""
        ask = self.times((self.node("VertexColor"), "A"), 2.0)
        white = self.node("Constant3Vector", constant=unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
        half = self.mix(white, second, self.limit(ask))
        return self.times(self.painted(), self.mix(half, main, self.limit(self.plus(ask, -1.0))))

    def surface(self):
        """Metal and roughness are stored where texture coordinates would be."""
        place = self.node("TextureCoordinate")
        self.output(self.mask(place, "r"), prop.MP_METALLIC, "metal")
        self.output(self.mask(place, "g"), prop.MP_ROUGHNESS, "roughness")

    def output(self, source, where, what):
        self.check(edit.connect_material_property(source, "", where), "connect the " + what)

    def finish(self, usages=(INSTANCED,)):
        for usage in usages:
            edit.set_base_material_usage(self.material, usage, True)
            self.check(edit.has_material_usage(self.material, usage), "turn on " + str(usage))
        path = FOLDER + "/" + self.name
        self.check(unreal.EditorAssetLibrary.save_asset(path), "save")
        unreal.log("Created " + path)


def kit(g):
    g.output(g.coloured(g.colour("Main"), g.colour("Second")), prop.MP_BASE_COLOR, "colour")
    g.surface()


def props(g):
    g.output(g.coloured(g.own(0), g.own(3)), prop.MP_BASE_COLOR, "colour")
    g.surface()


def people(g):
    g.output(g.coloured(g.own(0), g.own(3)), prop.MP_BASE_COLOR, "colour")
    g.output(g.number(0.8), prop.MP_ROUGHNESS, "roughness")
    # Everybody jumps in their own time, and not everybody jumps.
    chance = g.node("PerInstanceRandom")
    beat = g.node("Abs", {"": g.sine(g.plus(g.times(g.node("Time"), g.plus(g.times(chance, 2.2), 4.0)), g.times(chance, 61.0)))})
    keen = g.limit(g.times(g.plus(g.node("Frac", {"": g.times(chance, 17.3)}), -0.35), 1.6))
    up = g.times(beat, keen, g.scalar("Cheer", 14.0))
    g.output(g.join(g.node("Constant2Vector", r=0.0, g=0.0), up), prop.MP_WORLD_POSITION_OFFSET, "jumping")


def wave(g, speed, wide, strength):
    """Moves things about by how much the model says it can."""
    place = g.node("WorldPosition")
    along = g.times(g.plus(g.mask(place, "r"), g.times(g.mask(place, "g"), 0.6)), 1.0 / wide)
    first = g.sine(g.plus(g.times(g.node("Time"), speed), along))
    second = g.sine(g.plus(g.times(g.node("Time"), speed * 2.37), g.times(along, 2.9)))
    sway = g.times(g.plus(first, g.times(second, 0.45)), (g.node("VertexColor"), "A"), g.scalar("Wind", strength))
    g.output(g.join(g.join(sway, g.times(sway, 0.7)), g.times(sway, -0.15)), prop.MP_WORLD_POSITION_OFFSET, "wind")


def cloth(g):
    g.material.set_editor_property("two_sided", True)
    g.output(g.times(g.painted(), g.own(0)), prop.MP_BASE_COLOR, "colour")
    g.output(g.number(0.8), prop.MP_ROUGHNESS, "roughness")
    wave(g, 5.5, 60.0, 13.0)


def leaves(g):
    shade = g.plus(g.times(g.node("PerInstanceRandom"), 0.5), 0.75)
    g.output(g.times(g.painted(), shade), prop.MP_BASE_COLOR, "colour")
    g.output(g.number(0.9), prop.MP_ROUGHNESS, "roughness")
    g.output(g.number(0.2), prop.MP_SPECULAR, "shine")
    wave(g, 1.7, 420.0, 9.0)


def sign(g):
    g.material.set_editor_property("two_sided", True)
    place = g.node("TextureCoordinate")
    which = g.own_number(6)
    # Two across and five down
    row = g.node("Floor", {"": g.plus(g.times(which, 0.5), 0.01)})
    column = g.plus(which, g.times(row, -2.0))
    inside = lambda pin: g.plus(g.times(g.mask(place, pin), 0.99), 0.005)
    u = g.times(g.plus(inside("r"), column), 0.5)
    v = g.times(g.plus(inside("g"), row), 0.19970703)
    g.output(g.picture("Surface", g.join(u, v)), prop.MP_BASE_COLOR, "picture")
    g.output(g.number(0.55), prop.MP_ROUGHNESS, "roughness")


def number(g):
    g.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    g.material.set_editor_property("two_sided", True)
    place = g.node("TextureCoordinate")
    u = g.times(g.plus(g.mask(place, "r"), g.scalar("Light", 0.0)), 0.5)
    drawn = g.picture("Surface", g.join(u, g.mask(place, "g")))
    g.output(drawn, prop.MP_BASE_COLOR, "digits")
    g.check(edit.connect_material_property(drawn, "A", prop.MP_OPACITY_MASK), "cut out the digits")
    g.output(g.number(0.5), prop.MP_ROUGHNESS, "roughness")


def ground(g):
    g.material.set_editor_property("tangent_space_normal", False)
    place = g.node("WorldPosition")
    facing = g.node("VertexNormalWS")
    worn = (g.node("VertexColor"), "A")
    size = lambda source, metres: g.times(source, 1.0 / (100.0 * metres))
    above = g.mask(place, "rg")
    beside = g.join(g.times(g.plus(g.mask(place, "r"), g.mask(place, "g")), 0.7), g.mask(place, "b"))
    steep = g.node("Power", {"Base": g.node("OneMinus", {"": g.node("Abs", {"": g.mask(facing, "b")})})}, const_exponent=2.0)
    steep = g.limit(g.times(steep, 6.0))
    near = g.mix(g.picture("Surface", size(above, 4.0)), g.picture("Surface", size(beside, 6.0)), steep)
    # A second look at a much bigger size, so that nobody sees it repeat.
    broad = g.times(g.picture("Surface", size(above, 37.0)), 3.2)
    white = g.node("Constant3Vector", constant=unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    land = g.times(near, g.mix(white, broad, g.number(0.6)))
    ruts = g.times(g.picture("Ruts", g.node("TextureCoordinate")), g.mix(white, g.times(g.picture("Surface", size(above, 2.4)), 3.2), g.number(0.45)))
    g.output(g.times(g.painted(), g.mix(land, ruts, worn), g.scalar("Brightness", 3.1)), prop.MP_BASE_COLOR, "colour")
    g.output(g.number(0.95), prop.MP_ROUGHNESS, "roughness")
    g.output(g.number(0.25), prop.MP_SPECULAR, "shine")
    # The bumps lean the surface a little this way and that: across the track, and along it.
    lean = lambda source: g.plus(g.times(g.mask(source, "rg"), 2.0), -1.0)
    bumps = g.times(g.mix(lean(g.picture("SurfaceBumps", size(above, 4.0))), lean(g.picture("RutBumps", g.node("TextureCoordinate"))), worn), g.scalar("Bumpiness", 0.9))
    across = g.node("VertexTangentWS")
    along = g.node("CrossProduct", {"A": facing, "B": across})
    leaning = g.plus(facing, g.times(across, g.mask(bumps, "r")), g.times(along, g.mask(bumps, "g")))
    g.output(g.node("Normalize", {"": leaning}), prop.MP_NORMAL, "bumps")


def sea(g):
    g.material.set_editor_property("tangent_space_normal", False)
    flat = g.mask(g.node("WorldPosition"), "rg")

    def ripples(metres, x, y):
        moved = g.node("Panner", {"Coordinate": g.times(flat, 1.0 / (100.0 * metres))}, speed_x=x, speed_y=y)
        return g.plus(g.times(g.mask(g.picture("Bumps", moved), "rg"), 2.0), -1.0)
    lean = g.plus(ripples(9.0, 0.03, 0.02), ripples(23.0, -0.015, 0.02), ripples(71.0, 0.008, -0.006))
    # Far away the waves are too small to see one by one.
    far = g.node("Divide", {"A": g.number(5200.0), "B": g.plus(g.node("PixelDepth"), 5200.0)})
    normal = g.join(g.times(lean, g.scalar("Waves", 0.16), far), g.number(1.0))
    g.output(g.node("Normalize", {"": normal}), prop.MP_NORMAL, "waves")
    g.output(g.colour("Color", 0.006, 0.085, 0.105), prop.MP_BASE_COLOR, "colour")
    g.output(g.scalar("Roughness", 0.09), prop.MP_ROUGHNESS, "roughness")
    g.output(g.number(0.7), prop.MP_SPECULAR, "shine")


def lamp(g):
    g.output(g.number(0.6), prop.MP_BASE_COLOR, "colour")
    g.output(g.number(0.3), prop.MP_ROUGHNESS, "roughness")
    g.output(g.times(g.colour("Color"), g.own(0), g.scalar("Glow", 0.0)), prop.MP_EMISSIVE_COLOR, "glow")


def dust(g):
    g.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    g.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    g.material.set_editor_property("two_sided", True)
    drawn = g.picture("Surface", g.node("TextureCoordinate"))
    g.output(g.times(drawn, g.own(0), g.colour("Color")), prop.MP_EMISSIVE_COLOR, "colour")
    # Fades away where it meets the ground, so that there is no line there.
    soft = g.node("DepthFade", fade_distance_default=60.0)
    g.output(g.times((drawn, "A"), g.own_number(3, 1.0), soft), prop.MP_OPACITY, "strength")


def haze(g):
    g.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    g.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    g.material.set_editor_property("two_sided", True)
    g.output(g.times(g.picture("Surface", g.node("TextureCoordinate")), g.own(0), g.colour("Color")), prop.MP_EMISSIVE_COLOR, "glow")


ALL = (("M_Kit", kit), ("M_Prop", props), ("M_People", people), ("M_Cloth", cloth), ("M_Leaves", leaves), ("M_Sign", sign), ("M_Number", number),
       ("M_Ground", ground), ("M_Sea", sea), ("M_Lamp", lamp), ("M_Dust", dust), ("M_Haze", haze))
for name, make in ALL:
    if unreal.EditorAssetLibrary.does_asset_exist(FOLDER + "/" + name):
        unreal.log(name + " already exists")
        continue
    try:
        graph = Graph(name)
        make(graph)
        graph.finish()
    except Exception as problem:
        unreal.log_warning("Could not make " + name + ": " + str(problem))
