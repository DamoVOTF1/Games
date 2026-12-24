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
    edit.connect_material_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR)

    rough = edit.create_material_expression(material, unreal.MaterialExpressionConstant, -350, 250)
    rough.set_editor_property("r", 0.85)
    edit.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    material.set_editor_property("used_with_instanced_static_meshes", True)
    edit.recompile_material(material)
    if not unreal.EditorAssetLibrary.save_asset(PATH):
        raise RuntimeError("Could not save " + PATH)
    unreal.log("Created " + PATH)
