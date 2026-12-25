"""Creates /Game/Materials/M_Cave, the coloured material used by blocks and characters.

Run by PackageWindows.bat inside the Unreal editor. It has a Color, and a Glow that makes
the colour shine in the dark.
"""
import unreal

FOLDER = "/Game/Materials"
NAME = "M_Cave"
PATH = FOLDER + "/" + NAME


def check(worked, what):
    if not worked:
        raise RuntimeError("M_Cave: could not " + what)


if unreal.EditorAssetLibrary.does_asset_exist(PATH):
    unreal.log("M_Cave already exists")
else:
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    material = tools.create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    edit = unreal.MaterialEditingLibrary

    colour = edit.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -600, 0)
    colour.set_editor_property("parameter_name", "Color")
    colour.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
    check(edit.connect_material_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR), "connect the colour")

    glow = edit.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -600, 250)
    glow.set_editor_property("parameter_name", "Glow")
    glow.set_editor_property("default_value", 0.0)

    shine = edit.create_material_expression(material, unreal.MaterialExpressionMultiply, -300, 200)
    check(edit.connect_material_expressions(colour, "", shine, "A"), "connect the glow colour")
    check(edit.connect_material_expressions(glow, "", shine, "B"), "connect the glow strength")
    check(edit.connect_material_property(shine, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR), "connect the glow")

    rough = edit.create_material_expression(material, unreal.MaterialExpressionConstant, -300, 400)
    rough.set_editor_property("r", 0.85)
    check(edit.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS), "connect the roughness")

    # This also applies the graph above. Do not call recompile_material here: it needs a
    # renderer, which this command-line run does not have. Packaging compiles the shaders.
    for usage in (unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH):
        edit.set_base_material_usage(material, usage, True)
        check(edit.has_material_usage(material, usage), "turn on " + str(usage))

    check(unreal.EditorAssetLibrary.save_asset(PATH), "save")
    unreal.log("Created " + PATH)
