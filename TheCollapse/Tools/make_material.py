"""Creates /Game/Materials/M_Block, the coloured material every block and character uses.

Run by PackageWindows.bat inside the Unreal editor. Unreal's own basic material may lack
the instancing support that a packaged game needs, and then the blocks would be grey.
"""
import unreal

FOLDER = "/Game/Materials"
NAME = "M_Block"
PATH = FOLDER + "/" + NAME

if unreal.EditorAssetLibrary.does_asset_exist(PATH):
    unreal.log("M_Block already exists")
else:
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    material = tools.create_asset(NAME, FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    edit = unreal.MaterialEditingLibrary

    colour = edit.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -350, 0)
    colour.set_editor_property("parameter_name", "Color")
    colour.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
    if not edit.connect_material_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR):
        raise RuntimeError("Could not connect the colour to M_Block")

    rough = edit.create_material_expression(material, unreal.MaterialExpressionConstant, -350, 250)
    rough.set_editor_property("r", 0.85)
    edit.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    # This also applies the graph changes above. Do not call recompile_material here: it needs
    # a renderer, which this command-line run does not have. Packaging compiles the shaders.
    instanced = unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES
    edit.set_base_material_usage(material, instanced, True)
    if not edit.has_material_usage(material, instanced):
        raise RuntimeError("Could not turn on instancing for M_Block")
    if not unreal.EditorAssetLibrary.save_asset(PATH):
        raise RuntimeError("Could not save " + PATH)
    unreal.log("Created " + PATH)
