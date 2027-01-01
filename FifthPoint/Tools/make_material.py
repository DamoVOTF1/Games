"""Creates the game's materials in /Game/Materials.

M_Hull   every ship: painted by the model, with panels, bolts and dirt from three pictures, and windows that shine
M_Half   the same, but only what is on the near side of a plane, with a bright edge: a ship on its way out of subspace
M_Holo   a ship drawn in light, for the small pictures of ships on the pilot's display
M_Sky    the nebula, on the inside of a ball
M_Far    the giant and the moon, with whatever is behind showing through the rings
M_Shine  the sun: light added to what is behind it
M_Veil   the way out from outside: threads of light that turn
M_Glow   the same for stars, engine fire, lamps and dust, where every copy brings its own colour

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

    def place(self, which=0):
        """One of the four sets of texture coordinates in World/Style.cpp."""
        return self.node("TextureCoordinate", coordinate_index=which)

    def output(self, source, where, what):
        self.check(edit.connect_material_property(source, "", where), "connect the " + what)

    def finish(self, usages=()):
        for usage in usages:
            edit.set_base_material_usage(self.material, usage, True)
            self.check(edit.has_material_usage(self.material, usage), "turn on " + str(usage))
        path = FOLDER + "/" + self.name
        self.check(unreal.EditorAssetLibrary.save_asset(path), "save")
        unreal.log("Created " + path)


def hull(g, cut=False):
    fine, broad = g.place(0), g.place(1)
    made = g.place(2)
    open_ = g.mask(g.place(3), "r")
    surface = g.picture("Surface", fine)
    grime = g.picture("Grime", broad)
    # Both are painted round a half, so twice each of them leaves the paint as it was.
    worn = g.mix(g.number(1.0), g.times(g.mask(surface, "r"), g.mask(grime, "r"), 4.0), g.number(0.72))
    corners = g.plus(g.times(open_, 0.65), 0.35)
    paint = g.painted()
    g.output(g.limit(g.times(paint, worn, corners)), prop.MP_BASE_COLOR, "colour")
    g.output(g.mask(made, "r"), prop.MP_METALLIC, "metal")
    rough = g.plus(g.mask(made, "g"), g.times(g.plus(g.mask(surface, "b"), -0.5), 0.9))
    g.output(g.limit(rough), prop.MP_ROUGHNESS, "roughness")
    lean = g.times(g.plus(g.times(g.mask(g.picture("Bumps", fine), "rg"), 2.0), -1.0), g.scalar("Bumpiness", 0.8))
    g.output(g.node("Normalize", {"": g.join(lean, g.number(1.0))}), prop.MP_NORMAL, "bumps")
    g.output(open_, prop.MP_AMBIENT_OCCLUSION, "corners")
    lit = g.times(paint, (g.node("VertexColor"), "A"), g.scalar("Glow", 7.0))
    # A little cold light round the edges of everything, so that a ship has a shape even where the sun does not reach
    lit = g.plus(lit, g.times(g.node("Constant3Vector", constant=unreal.LinearColor(0.20, 0.42, 0.70, 1.0)), g.node("Fresnel", exponent=5.0, base_reflect_fraction=0.0), open_, g.scalar("Edge", 0.045)))
    if cut:
        # How far this is out of the way in, in metres
        g.material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        off = g.node("Subtract", {"A": g.node("WorldPosition"), "B": g.colour("CutAt", 0.0, 0.0, 0.0)})
        out = g.times(g.node("DotProduct", {"A": off, "B": g.colour("CutWay", 1.0, 0.0, 0.0)}), 0.01)
        g.output(g.limit(g.plus(out, 0.5)), prop.MP_OPACITY_MASK, "what is through")
        edge = g.node("OneMinus", {"": g.limit(g.times(out, 0.05))})
        lit = g.plus(lit, g.times(g.node("Constant3Vector", constant=unreal.LinearColor(0.12, 0.42, 1.0, 1.0)), edge, edge, edge, 14.0))
    g.output(lit, prop.MP_EMISSIVE_COLOR, "windows")


def holo(g):
    light_only(g, unreal.BlendMode.BLEND_OPAQUE)
    g.material.set_editor_property("two_sided", False)
    # Brighter where it turns away, and with just enough of its own paint left to tell what is what
    edge = g.node("Fresnel", exponent=2.2, base_reflect_fraction=0.0)
    facing = g.node("OneMinus", {"": g.node("Fresnel", exponent=1.0, base_reflect_fraction=0.0)})
    shade = g.node("DotProduct", {"A": g.painted(), "B": g.node("Constant3Vector", constant=unreal.LinearColor(0.30, 0.55, 0.15, 1.0))})
    much = g.plus(g.times(shade, facing, 0.55), g.times(edge, 0.95), g.times((g.node("VertexColor"), "A"), 1.2), 0.03)
    g.output(g.times(g.colour("Tint", 0.3, 0.95, 0.52), much), prop.MP_EMISSIVE_COLOR, "light")


def half(g):
    hull(g, True)


def light_only(g, blend):
    g.material.set_editor_property("blend_mode", blend)
    g.material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    g.material.set_editor_property("two_sided", True)


def sky(g):
    light_only(g, unreal.BlendMode.BLEND_OPAQUE)
    g.output(g.times(g.picture("Surface", g.place()), g.scalar("Strength", 0.667)), prop.MP_EMISSIVE_COLOR, "nebula")


def far(g):
    light_only(g, unreal.BlendMode.BLEND_TRANSLUCENT)
    drawn = g.picture("Surface", g.place())
    g.output(g.times(drawn, g.scalar("Strength", 1.0)), prop.MP_EMISSIVE_COLOR, "picture")
    g.check(edit.connect_material_property(drawn, "A", prop.MP_OPACITY), "cut it out")


def shine(g):
    light_only(g, unreal.BlendMode.BLEND_ADDITIVE)
    g.output(g.times(g.picture("Surface", g.place()), g.colour("Color", 1.0, 0.84, 0.64), g.scalar("Strength", 1.0)), prop.MP_EMISSIVE_COLOR, "glare")


def veil(g):
    light_only(g, unreal.BlendMode.BLEND_ADDITIVE)
    place = g.plus(g.place(0), g.join(g.number(0.0), g.scalar("Slide", 0.0)))
    drawn = g.mask(g.picture("Surface", place), "r")
    g.output(g.times(g.painted(), drawn, g.colour("Color")), prop.MP_EMISSIVE_COLOR, "threads")


def glow(g):
    light_only(g, unreal.BlendMode.BLEND_ADDITIVE)
    g.output(g.times(g.picture("Surface", g.place()), g.own(0)), prop.MP_EMISSIVE_COLOR, "glow")


for name, make, usages in (("M_Hull", hull, ()), ("M_Half", half, ()), ("M_Holo", holo, ()), ("M_Sky", sky, ()), ("M_Far", far, ()), ("M_Shine", shine, ()), ("M_Veil", veil, ()), ("M_Glow", glow, (INSTANCED,))):
    if unreal.EditorAssetLibrary.does_asset_exist(FOLDER + "/" + name):
        unreal.log(name + " already exists")
        continue
    try:
        graph = Graph(name)
        make(graph)
        graph.finish(usages)
    except Exception as problem:
        unreal.log_warning("Could not make " + name + ": " + str(problem))
