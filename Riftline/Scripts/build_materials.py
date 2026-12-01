"""
Crea los materiales base de Riftline en /Game/Materials:
  M_RLSolid    - opaco iluminado, parametro vectorial "Color"
  M_RLEmissive - sin iluminacion y brillante, parametro vectorial "Color" (trazadores, destellos)
Uso:
  UnrealEditor-Cmd.exe Riftline/Riftline.uproject -run=pythonscript -script="<ruta>/build_materials.py" -unattended -nosplash
"""
import unreal

FOLDER = "/Game/Materials"
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()


def recreate(name):
    path = FOLDER + "/" + name
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    return tools.create_asset(name, FOLDER, unreal.Material, unreal.MaterialFactoryNew())


def color_param(mat, default):
    p = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -500, 0)
    p.set_editor_property("parameter_name", "Color")
    p.set_editor_property("default_value", default)
    return p


def constant(mat, value, y):
    c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, -500, y)
    c.set_editor_property("r", value)
    return c


# Opaco iluminado
solid = recreate("M_RLSolid")
mel.connect_material_property(color_param(solid, unreal.LinearColor(0.8, 0.8, 0.8, 1.0)), "", unreal.MaterialProperty.MP_BASE_COLOR)
mel.connect_material_property(constant(solid, 0.6, 200), "", unreal.MaterialProperty.MP_ROUGHNESS)
mel.connect_material_property(constant(solid, 0.0, 300), "", unreal.MaterialProperty.MP_METALLIC)
mel.recompile_material(solid)

# Emisivo sin iluminacion
emissive = recreate("M_RLEmissive")
emissive.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
param = color_param(emissive, unreal.LinearColor(1.0, 0.6, 0.2, 1.0))
mul = mel.create_material_expression(emissive, unreal.MaterialExpressionMultiply, -250, 0)
mel.connect_material_expressions(param, "", mul, "A")
mel.connect_material_expressions(constant(emissive, 6.0, 150), "", mul, "B")
mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
mel.recompile_material(emissive)

for asset in (solid, emissive):
    unreal.EditorAssetLibrary.save_loaded_asset(asset)

unreal.log("RIFTLINE_MATERIALS_OK")
