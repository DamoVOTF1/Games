"""Creates the game's two materials in /Game/Materials.

M_Cave  a plain colour, with a Glow that makes it shine in the dark. Used by characters and small things.
M_Rock  a texture laid over the world with bumps, so rock and floors look rough. Used by the tiles.

Run by PackageWindows.bat inside the Unreal editor. It has no renderer there, so nothing in
here may call recompile_material. Setting the usage at the end applies the graph instead, and
packaging compiles the shaders.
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
            self.check(edit.connect_material_expressions(source, "", made, pin), "connect " + kind + " " + pin)
        return made

    def number(self, value):
        return self.node("Constant", r=value)

    def mask(self, source, channels):
        return self.node("ComponentMask", {"": source}, r="r" in channels, g="g" in channels, b="b" in channels, a=False)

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


def make_rock():
    g = Graph("M_Rock")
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

    colour = g.node("VectorParameter", parameter_name="Color", default_value=unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    shade = g.node("LinearInterpolate", {"Alpha": chance}, const_a=0.65, const_b=1.1)
    g.output(g.node("Multiply", {"A": g.node("Multiply", {"A": picture("Surface"), "B": colour}), "B": shade}), prop.MP_BASE_COLOR, "colour")

    # The bumps lean the surface a little this way and that.
    lean = g.node("Subtract", {"A": g.node("Multiply", {"A": g.mask(picture("Bumps"), "rg"), "B": g.number(2.0)}), "B": g.number(1.0)})
    lean = g.node("Multiply", {"A": lean, "B": g.node("ScalarParameter", parameter_name="Bumpiness", default_value=1.0)})
    normal = g.node("Normalize", {"": g.node("Add", {"A": facing, "B": g.node("AppendVector", {"A": lean, "B": g.number(0.0)})})})
    g.output(normal, prop.MP_NORMAL, "bumps")
    g.output(g.node("ScalarParameter", parameter_name="Roughness", default_value=0.9), prop.MP_ROUGHNESS, "roughness")
    g.finish([unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES])


for name, make in (("M_Cave", make_cave), ("M_Rock", make_rock)):
    if unreal.EditorAssetLibrary.does_asset_exist(FOLDER + "/" + name):
        unreal.log(name + " already exists")
    else:
        make()
