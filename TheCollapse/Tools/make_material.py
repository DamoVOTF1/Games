"""Creates the game's materials in /Game/Materials.

M_Cave   a plain colour, with a Glow that makes it shine in the dark. Used on the animated bodies.
M_Model  colours painted on the model itself, with its own metal, roughness and glow. Used by everything sculpted.
M_Tile   a texture laid over the world with bumps, darkened where the model says. Used by rock and floors.
M_Flow   a texture that crawls along and shines. Used by lava.
M_Haze   a picture added on top of what is behind it, with a colour and strength for each copy. Used by glows,
         sparks, smoke, the way out and warnings on the ground.
M_Fx     what spells are made of: one of several pictures in a file, each copy with its own, laid over what is behind it as
         solidly as the picture says. Fades out softly where it meets the ground or a wall.

Run by PackageWindows.bat inside the Unreal editor. It has no renderer there, so nothing in
here may call recompile_material. Setting the usage at the end applies the graph instead, and
packaging compiles the shaders. The game can start with only M_Cave, so trouble with one of the
others is reported but does not stop the build.
"""
import unreal

FOLDER = "/Game/Materials"
edit = unreal.MaterialEditingLibrary
prop = unreal.MaterialProperty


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
        return self.node("ComponentMask", {"": source}, r="r" in channels, g="g" in channels, b="b" in channels, a=False)

    def times(self, first, *others):
        for other in others:
            first = self.node("Multiply", {"A": first, "B": other})
        return first

    def plus(self, first, second):
        return self.node("Add", {"A": first, "B": second})

    def scalar(self, name, value):
        return self.node("ScalarParameter", parameter_name=name, default_value=value)

    def colour(self, name, r=1.0, g=1.0, b=1.0):
        return self.node("VectorParameter", parameter_name=name, default_value=unreal.LinearColor(r, g, b, 1.0))

    def painted(self):
        """The colour stored on the model. It arrives with the sRGB curve still on it."""
        return self.node("Power", {"Base": (self.node("VertexColor"), "RGB")}, const_exponent=2.2)

    def output(self, source, where, what):
        self.check(edit.connect_material_property(source, "", where), "connect the " + what)

    def finish(self, usages):
        for usage in usages:
            edit.set_base_material_usage(self.material, usage, True)
            self.check(edit.has_material_usage(self.material, usage), "turn on " + str(usage))
        path = FOLDER + "/" + self.name
        self.check(unreal.EditorAssetLibrary.save_asset(path), "save")
        unreal.log("Created " + path)


def make_cave():
    g = Graph("M_Cave")
    colour = g.node("VectorParameter", parameter_name="Color", default_value=unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
    glow = g.node("ScalarParameter", parameter_name="Glow", default_value=0.0)
    g.output(colour, prop.MP_BASE_COLOR, "colour")
    g.output(g.node("Multiply", {"A": colour, "B": glow}), prop.MP_EMISSIVE_COLOR, "glow")
    g.output(g.number(0.85), prop.MP_ROUGHNESS, "roughness")
    g.finish([unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH])


def make_model():
    g = Graph("M_Model")
    paint = g.times(g.painted(), g.colour("Color"))
    # Metal and roughness are stored where texture coordinates would be.
    surface = g.node("TextureCoordinate")
    g.output(paint, prop.MP_BASE_COLOR, "colour")
    g.output(g.mask(surface, "r"), prop.MP_METALLIC, "metal")
    g.output(g.mask(surface, "g"), prop.MP_ROUGHNESS, "roughness")
    glow = g.times(paint, (g.node("VertexColor"), "A"), g.scalar("Glow", 1.0))
    g.output(g.plus(glow, g.times(g.colour("FlashColor"), g.scalar("Flash", 0.0))), prop.MP_EMISSIVE_COLOR, "glow")
    g.finish([unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES])


def make_tile():
    g = Graph("M_Tile")
    g.material.set_editor_property("tangent_space_normal", False)

    # Lay the picture over the world: from above on flat tops, from the side on walls.
    place = g.node("Divide", {"A": g.node("WorldPosition"), "B": g.node("ScalarParameter", parameter_name="TextureSize", default_value=300.0)})
    facing = g.node("VertexNormalWS")
    slant = g.node("Add", {"A": g.mask(place, "r"), "B": g.node("Multiply", {"A": g.mask(place, "g"), "B": g.number(0.7)})})
    # Every tile takes its own piece of the picture and its own shade, so no pattern shows.
    chance = g.node("PerInstanceRandom")
    shift = g.node("AppendVector", {"A": g.node("Multiply", {"A": chance, "B": g.number(7.31)}), "B": g.node("Multiply", {"A": chance, "B": g.number(3.97)})})
    above = g.node("Add", {"A": g.mask(place, "rg"), "B": shift})
    beside = g.node("Add", {"A": g.node("AppendVector", {"A": slant, "B": g.mask(place, "b")}), "B": shift})
    flat = g.node("Power", {"Base": g.node("Abs", {"": g.mask(facing, "b")})}, const_exponent=4.0)

    def picture(name):
        return g.node("LinearInterpolate", {
            "A": g.node("TextureSampleParameter2D", {"Coordinates": beside}, parameter_name=name),
            "B": g.node("TextureSampleParameter2D", {"Coordinates": above}, parameter_name=name),
            "Alpha": flat})

    shade = g.node("LinearInterpolate", {"Alpha": chance}, const_a=0.65, const_b=1.1)
    paint = g.painted()
    g.output(g.times(picture("Surface"), g.colour("Color"), shade, paint, g.scalar("Brightness", 1.0)), prop.MP_BASE_COLOR, "colour")
    g.output(g.times(paint, (g.node("VertexColor"), "A"), g.scalar("Glow", 0.0)), prop.MP_EMISSIVE_COLOR, "glow")

    # The bumps lean the surface a little this way and that.
    lean = g.node("Subtract", {"A": g.node("Multiply", {"A": g.mask(picture("Bumps"), "rg"), "B": g.number(2.0)}), "B": g.number(1.0)})
    lean = g.node("Multiply", {"A": lean, "B": g.node("ScalarParameter", parameter_name="Bumpiness", default_value=1.0)})
    normal = g.node("Normalize", {"": g.node("Add", {"A": facing, "B": g.node("AppendVector", {"A": lean, "B": g.number(0.0)})})})
    g.output(normal, prop.MP_NORMAL, "bumps")
    g.output(g.node("ScalarParameter", parameter_name="Roughness", default_value=0.9), prop.MP_ROUGHNESS, "roughness")
    g.finish([unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES])


def make_flow():
    g = Graph("M_Flow")
    place = g.node("Divide", {"A": g.node("WorldPosition"), "B": g.scalar("TextureSize", 400.0)})
    flat = g.mask(place, "rg")
    # Two copies sliding over each other at different speeds.
    one = g.node("Panner", {"Coordinate": flat}, speed_x=0.012, speed_y=0.007)
    two = g.node("Panner", {"Coordinate": g.node("Multiply", {"A": flat, "B": g.number(0.63)})}, speed_x=-0.009, speed_y=0.011)
    first = g.node("TextureSampleParameter2D", {"Coordinates": one}, parameter_name="Surface")
    second = g.node("TextureSampleParameter2D", {"Coordinates": two}, parameter_name="Surface")
    g.output(g.number(0.0), prop.MP_BASE_COLOR, "colour")
    g.output(g.number(0.6), prop.MP_ROUGHNESS, "roughness")
    g.output(g.times(g.node("Multiply", {"A": first, "B": second}), g.colour("Color"), g.scalar("Glow", 1.0)), prop.MP_EMISSIVE_COLOR, "glow")
    g.finish([unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES])


def make_haze():
    g = Graph("M_Haze")
    g.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    g.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    g.material.set_editor_property("two_sided", True)
    spin = g.times(g.node("Time"), g.scalar("Spin", 0.0))
    picture = g.node("TextureSampleParameter2D", {"Coordinates": g.node("Rotator", {"Coordinate": g.node("TextureCoordinate"), "Time": spin}, speed=1.0)}, parameter_name="Surface")
    # Each copy brings its own colour, already multiplied by how strong it is.
    own = g.node("VertexInterpolator", {"": g.node("PerInstanceCustomData3Vector", const_default_value=unreal.LinearColor(1.0, 1.0, 1.0, 1.0), data_index=0)})
    g.output(g.times(picture, own, g.colour("Color")), prop.MP_EMISSIVE_COLOR, "glow")
    g.finish([unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES])


def make_fx():
    g = Graph("M_Fx")
    g.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ALPHA_COMPOSITE)
    g.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    g.material.set_editor_property("two_sided", True)
    # Each copy brings its colour, how solid it is and which of the pictures it shows. Half is added so that none falls between two.
    own = g.node("VertexInterpolator", {"": g.node("PerInstanceCustomData3Vector", const_default_value=unreal.LinearColor(1.0, 1.0, 1.0, 1.0), data_index=0)})
    solid = g.node("VertexInterpolator", {"": g.node("PerInstanceCustomData", const_default_value=1.0, data_index=3)})
    frame = g.plus(g.node("VertexInterpolator", {"": g.node("PerInstanceCustomData", const_default_value=0.0, data_index=4)}), g.number(0.5))
    across = g.scalar("Across", 1.0)
    column = g.node("Floor", {"": g.node("Fmod", {"A": frame, "B": across})})
    row = g.node("Floor", {"": g.node("Divide", {"A": frame, "B": across})})
    corner = g.node("AppendVector", {"A": column, "B": row})
    place = g.node("Divide", {"A": g.plus(g.node("TextureCoordinate"), corner), "B": across})
    picture = g.node("TextureSampleParameter2D", {"Coordinates": place}, parameter_name="Surface")
    soft = g.node("DepthFade", {"FadeDistance": g.scalar("Fade", 30.0)}, opacity_default=1.0)
    g.output(g.times((picture, "RGB"), own, soft), prop.MP_EMISSIVE_COLOR, "glow")
    g.output(g.times((picture, "A"), solid, soft), prop.MP_OPACITY, "solidness")
    g.finish([unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES])


ALL = (("M_Cave", make_cave), ("M_Model", make_model), ("M_Tile", make_tile), ("M_Flow", make_flow), ("M_Haze", make_haze), ("M_Fx", make_fx))
for name, make in ALL:
    if unreal.EditorAssetLibrary.does_asset_exist(FOLDER + "/" + name):
        unreal.log(name + " already exists")
        continue
    try:
        make()
    except Exception as problem:
        if name == "M_Cave":
            raise
        unreal.log_warning("Could not make " + name + ": " + str(problem))
