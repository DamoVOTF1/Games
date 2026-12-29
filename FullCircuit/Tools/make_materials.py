"""Makes the game's materials in /Game/Materials. Run by PackageWindows.bat inside the Unreal editor.

M_Car     painted, and takes a car's two colours, Main and Second
M_Prop    the same for scenery, where every copy brings its own two colours
M_Plant   painted, moving in the breeze, and no two quite the same shade
M_Ground  the picture of the circuit, laid out by where things are in the world
M_Sea
M_Stone   the sides of the quay
M_Glow    brake lights
M_Smoke   soft and see-through, with a colour and strength for each copy
M_Flash   light added to what is behind it: sparks and flames
M_Mark    rubber on the road
M_Ring    the mark under your car

The editor has no renderer when it runs this, so nothing in here may call recompile_material. Saying what each is used
for at the end puts the graph to use instead, and packaging compiles the shaders. Trouble with one does not stop the rest.
"""
import unreal

HOME = "/Game/Materials"
lib = unreal.MaterialEditingLibrary
to = unreal.MaterialProperty


class Recipe:
    def __init__(self, name, **settings):
        self.name, self.count = name, 0
        self.material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, HOME, unreal.Material, unreal.MaterialFactoryNew())
        for key, value in settings.items():
            self.material.set_editor_property(key, value)

    def must(self, done, what):
        if not done:
            raise RuntimeError("could not " + what)

    def make(self, kind, wires=None, **settings):
        """Adds one step. wires maps the name of an input to a step, or to a step and the name of one of its outputs."""
        self.count += 1
        step = lib.create_material_expression(self.material, getattr(unreal, "MaterialExpression" + kind), -1800 + 200 * (self.count % 8), 150 * self.count)
        self.must(step, "add " + kind)
        for key, value in settings.items():
            step.set_editor_property(key, value)
        for pin, source in (wires or {}).items():
            source, out = source if isinstance(source, tuple) else (source, "")
            self.must(lib.connect_material_expressions(source, out, step, pin), "wire up %s %s" % (kind, pin))
        return step

    def num(self, value):
        return self.make("Constant", r=value) if isinstance(value, (int, float)) else value

    def rgb(self, r, g, b):
        return self.make("Constant3Vector", constant=unreal.LinearColor(r, g, b, 1.0))

    def mul(self, first, *rest):
        for one in rest:
            first = self.make("Multiply", {"A": self.num(first), "B": self.num(one)})
        return first

    def add(self, first, *rest):
        for one in rest:
            first = self.make("Add", {"A": self.num(first), "B": self.num(one)})
        return first

    def blend(self, a, b, share):
        return self.make("LinearInterpolate", {"A": self.num(a), "B": self.num(b), "Alpha": self.num(share)})

    def clamp(self, source):
        return self.make("Clamp", {"": source})

    def abs(self, source):
        return self.make("Abs", {"": source})

    def only(self, source, channels):
        return self.make("ComponentMask", {"": source}, r="r" in channels, g="g" in channels, b="b" in channels, a="a" in channels)

    def pair(self, a, b):
        return self.make("AppendVector", {"A": self.num(a), "B": self.num(b)})

    def knob(self, name, value):
        return self.make("ScalarParameter", parameter_name=name, default_value=value)

    def tint(self, name, r=1.0, g=1.0, b=1.0):
        return self.make("VectorParameter", parameter_name=name, default_value=unreal.LinearColor(r, g, b, 1.0))

    def picture(self, name, where):
        return self.make("TextureSampleParameter2D", {"Coordinates": where}, parameter_name=name)

    def paint(self):
        """The model's own colours, which arrive with the screen's curve still on them."""
        return self.make("Power", {"Base": (self.make("VertexColor"), "RGB")}, const_exponent=2.2)

    def own3(self, index):
        white = unreal.LinearColor(1.0, 1.0, 1.0, 1.0)
        return self.make("VertexInterpolator", {"": self.make("PerInstanceCustomData3Vector", const_default_value=white, data_index=index)})

    def own(self, index, usual):
        return self.make("VertexInterpolator", {"": self.make("PerInstanceCustomData", const_default_value=usual, data_index=index)})

    def two_colours(self, main, second):
        """Where the model's paint is half there it gets the second colour, and where it is all there the main one."""
        ask = self.make("Multiply", {"A": (self.make("VertexColor"), "A"), "B": self.num(2.0)})
        part = self.blend(self.rgb(1, 1, 1), second, self.clamp(ask))
        return self.mul(self.paint(), self.blend(part, main, self.clamp(self.add(ask, -1.0))))

    def shine(self):
        """Models keep how metal and how rough they are where a texture's place would be."""
        where = self.make("TextureCoordinate")
        self.out(self.only(where, "r"), to.MP_METALLIC)
        self.out(self.only(where, "g"), to.MP_ROUGHNESS)

    def out(self, source, prop, pin=""):
        self.must(lib.connect_material_property(self.num(source), pin, prop), "connect " + str(prop))

    def done(self, copies=True):
        for usage in [unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES] if copies else []:
            lib.set_base_material_usage(self.material, usage, True)
            self.must(lib.has_material_usage(self.material, usage), "say what it is used for")
        self.must(unreal.EditorAssetLibrary.save_asset(HOME + "/" + self.name), "save")
        unreal.log("Made " + self.name)


CLEAR = dict(blend_mode=unreal.BlendMode.BLEND_TRANSLUCENT, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)
LIGHT = dict(blend_mode=unreal.BlendMode.BLEND_ADDITIVE, shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True)


def car(m):
    m.out(m.two_colours(m.tint("Main"), m.tint("Second")), to.MP_BASE_COLOR)
    m.shine()


def prop(m):
    m.out(m.two_colours(m.own3(0), m.own3(3)), to.MP_BASE_COLOR)
    m.shine()


def plant(m):
    m.out(m.mul(m.paint(), m.add(m.mul(m.make("PerInstanceRandom"), 0.45), 0.80)), to.MP_BASE_COLOR)
    m.out(0.9, to.MP_ROUGHNESS)
    m.out(0.2, to.MP_SPECULAR)
    # The top moves and the bottom stays where it is.
    place = m.make("WorldPosition")
    beat = m.add(m.mul(m.make("Time"), 1.6), m.mul(m.only(place, "r"), 0.0035), m.mul(m.only(place, "g"), 0.0022))
    sway = m.make("Sine", {"": beat}, period=6.2831853)
    high = m.clamp(m.mul(m.only(place, "b"), 0.0022))
    push = m.mul(sway, high, m.knob("Wind", 10.0))
    m.out(m.pair(m.pair(push, m.mul(push, 0.5)), 0.0), to.MP_WORLD_POSITION_OFFSET)


def ground(m):
    flat = m.only(m.make("WorldPosition"), "rg")
    # The picture covers 264 by 132 metres.
    where = m.add(m.make("Multiply", {"A": flat, "B": m.pair(1.0 / 26400.0, 1.0 / 13200.0)}), 0.5)
    seen = m.picture("Surface", where)
    # Where the grid is there is a finer one, which fades into the other at its edges.
    near = m.add(m.make("Divide", {"A": m.add(flat, m.mul(m.only(m.tint("Spot", 0.0, 0.0, 0.0), "rg"), -1.0)), "B": m.only(m.tint("SpotSize", 1.0, 1.0, 1.0), "rg")}), 0.5)
    fine = m.picture("Fine", near)
    away = m.abs(m.add(m.mul(near, 2.0), -1.0))
    here = m.clamp(m.mul(m.add(1.0, m.mul(m.make("Max", {"A": m.only(away, "r"), "B": m.only(away, "g")}), -1.0)), 25.0))
    grain = m.add(m.mul(m.only(m.picture("Grain", m.mul(flat, 1.0 / 380.0)), "r"), 0.9), 0.55)
    # Past its edges there is only one colour.
    out = m.abs(m.add(m.mul(where, 2.0), -1.0))
    edge = m.clamp(m.mul(m.add(m.make("Max", {"A": m.only(out, "r"), "B": m.only(out, "g")}), -0.994), 300.0))
    m.out(m.mul(m.blend(m.blend(seen, fine, here), m.tint("Beyond", 0.14, 0.21, 0.04), edge), grain), to.MP_BASE_COLOR)
    m.out(m.make("LinearInterpolate", {"A": m.make("LinearInterpolate", {"A": (seen, "A"), "B": (fine, "A"), "Alpha": here}), "B": m.num(0.92), "Alpha": edge}), to.MP_ROUGHNESS)
    m.out(0.35, to.MP_SPECULAR)


def sea(m):
    m.material.set_editor_property("tangent_space_normal", False)
    flat = m.only(m.make("WorldPosition"), "rg")

    def ripples(metres, x, y):
        moved = m.make("Panner", {"Coordinate": m.mul(flat, 1.0 / (100.0 * metres))}, speed_x=x, speed_y=y)
        return m.add(m.mul(m.only(m.picture("Bumps", moved), "rg"), 2.0), -1.0)

    lean = m.mul(m.add(ripples(11.0, 0.020, 0.012), ripples(27.0, -0.008, 0.011)), m.knob("Waves", 0.28))
    m.out(m.make("Normalize", {"": m.pair(lean, 1.0)}), to.MP_NORMAL)
    m.out(m.tint("Color", 0.012, 0.115, 0.150), to.MP_BASE_COLOR)
    m.out(m.knob("Roughness", 0.14), to.MP_ROUGHNESS)


def stone(m):
    m.out(m.tint("Color", 0.24, 0.22, 0.18), to.MP_BASE_COLOR)
    m.out(0.9, to.MP_ROUGHNESS)


def glow(m):
    m.out(m.rgb(0.05, 0.0, 0.0), to.MP_BASE_COLOR)
    m.out(m.mul(m.tint("Color", 1.0, 0.03, 0.02), m.knob("Glow", 0.0)), to.MP_EMISSIVE_COLOR)


def smoke(m):
    seen = m.picture("Surface", m.make("TextureCoordinate"))
    m.out(m.mul(seen, m.own3(0), m.knob("Light", 1.9)), to.MP_EMISSIVE_COLOR)
    m.out(m.make("Multiply", {"A": (seen, "A"), "B": m.own(3, 1.0)}), to.MP_OPACITY)


def flash(m):
    seen = m.picture("Surface", m.make("TextureCoordinate"))
    m.out(m.make("Multiply", {"A": (seen, "A"), "B": m.mul(m.own3(0), m.own(3, 1.0), m.knob("Light", 14.0))}), to.MP_EMISSIVE_COLOR)


def mark(m):
    m.out(m.tint("Color", 0.012, 0.012, 0.014), to.MP_EMISSIVE_COLOR)
    across = m.only(m.make("TextureCoordinate"), "g")
    soft = m.clamp(m.mul(m.add(1.0, m.mul(m.abs(m.add(m.mul(across, 2.0), -1.0)), -1.0)), 3.0))
    m.out(m.mul(soft, m.own(3, 0.0)), to.MP_OPACITY)


def ring(m):
    seen = m.picture("Surface", m.make("TextureCoordinate"))
    m.out(m.mul(m.tint("Color"), m.knob("Light", 2.4)), to.MP_EMISSIVE_COLOR)
    m.out(m.make("Multiply", {"A": (seen, "A"), "B": m.knob("Strength", 0.85)}), to.MP_OPACITY)


ALL = [("M_Car", car, {}), ("M_Prop", prop, {}), ("M_Plant", plant, {}), ("M_Ground", ground, {}), ("M_Sea", sea, {}), ("M_Stone", stone, {}), ("M_Glow", glow, {}),
       ("M_Smoke", smoke, CLEAR), ("M_Flash", flash, LIGHT), ("M_Mark", mark, CLEAR), ("M_Ring", ring, CLEAR)]
for name, cook, settings in ALL:
    if unreal.EditorAssetLibrary.does_asset_exist(HOME + "/" + name):
        unreal.log(name + " is there already")
        continue
    try:
        recipe = Recipe(name, **settings)
        cook(recipe)
        recipe.done()
    except Exception as trouble:
        unreal.log_warning("Could not make %s: %s" % (name, trouble))
