"""Configura los materiales PBR de Tripo desde el editor de Unreal."""

import unreal


MATERIAL_FOLDER = "/Game/Materials"
MODEL_ROOT = "/Game/Models"
COVER_MODELS = ("SM_CargoContainer", "SM_HazardBarrier", "SM_SupplyPod")
MODELS = (
    "SM_KestrelAR",
    "SM_AnvilSG",
    "SM_WaspSMG",
    "SK_Recruit",
    "SK_RecruitAnimated",
    "SM_VoltPistol",
) + COVER_MODELS

assets = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

# Textura lineal por defecto para los dos canales escalares: una mascara de Tripo ya importada
# (main() la configura como lineal antes de crear el material).
LINEAR_DEFAULT = "/Game/Models/SM_KestrelAR/SM_KestrelAR_roughness"
PARAMETERS = {
    "BaseColor": (
        unreal.MaterialProperty.MP_BASE_COLOR,
        unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
        "/Engine/EngineResources/DefaultTexture",
        "RGB",
    ),
    "Normal": (
        unreal.MaterialProperty.MP_NORMAL,
        unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
        "/Engine/EngineMaterials/DefaultNormal",
        "RGB",
    ),
    "Roughness": (
        unreal.MaterialProperty.MP_ROUGHNESS,
        unreal.MaterialSamplerType.SAMPLERTYPE_MASKS,
        LINEAR_DEFAULT,
        "G",  # Tripo exporta mapas metallicRoughness de glTF: rugosidad en G
    ),
    "Metallic": (
        unreal.MaterialProperty.MP_METALLIC,
        unreal.MaterialSamplerType.SAMPLERTYPE_MASKS,
        LINEAR_DEFAULT,
        "B",  # y metalico en B
    ),
}
COMPRESSION_SETTINGS = {
    "Normal": unreal.TextureCompressionSettings.TC_NORMALMAP,
    "Roughness": unreal.TextureCompressionSettings.TC_MASKS,
    "Metallic": unreal.TextureCompressionSettings.TC_MASKS,
}


def recreate_asset(folder, name, asset_class, factory):
    path = f"{folder}/{name}"
    if assets.does_asset_exist(path) and not assets.delete_asset(path):
        raise RuntimeError(f"No se pudo borrar {path}")
    asset = tools.create_asset(name, folder, asset_class, factory)
    if asset is None:
        raise RuntimeError(f"No se pudo crear {path}")
    return asset


def save(asset):
    if not assets.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f"No se pudo guardar {asset.get_path_name()}")


def build_master_material():
    defaults = {}
    for parameter, (_, _, path, _) in PARAMETERS.items():
        texture = assets.load_asset(path)
        if not isinstance(texture, unreal.Texture2D):
            raise RuntimeError(f"Falta la Texture2D por defecto {path}")
        defaults[parameter] = texture

    material = recreate_asset(
        MATERIAL_FOLDER, "M_RLTripoPBR", unreal.Material, unreal.MaterialFactoryNew()
    )
    for index, (parameter, (property_, sampler, _, output)) in enumerate(PARAMETERS.items()):
        node = mel.create_material_expression(
            material, unreal.MaterialExpressionTextureSampleParameter2D, -500, index * 300
        )
        node.set_editor_property("parameter_name", parameter)
        node.set_editor_property("texture", defaults[parameter])
        node.set_editor_property("sampler_type", sampler)
        if parameter == "Metallic":
            # Tripo sobreestima el metalico en armas: se atenua con MetallicScale (por instancia).
            scale = mel.create_material_expression(
                material, unreal.MaterialExpressionScalarParameter, -500, index * 300 + 220
            )
            scale.set_editor_property("parameter_name", "MetallicScale")
            scale.set_editor_property("default_value", 1.0)
            mul = mel.create_material_expression(
                material, unreal.MaterialExpressionMultiply, -250, index * 300
            )
            mel.connect_material_expressions(node, output, mul, "A")
            mel.connect_material_expressions(scale, "", mul, "B")
            if not mel.connect_material_property(mul, "", property_):
                raise RuntimeError("No se pudo conectar Metallic en M_RLTripoPBR")
            continue
        if not mel.connect_material_property(node, output, property_):
            raise RuntimeError(f"No se pudo conectar {parameter} en M_RLTripoPBR")

    mel.set_base_material_usage(material, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    errors = mel.recompile_material(material)
    if errors:
        raise RuntimeError("No se pudo recompilar M_RLTripoPBR\n" + "\n".join(errors))
    save(material)
    return material


def texture_parameter(name):
    name = name.casefold()
    if name.endswith("_roughness"):
        return "Roughness"
    if name.endswith("_metallic"):
        return "Metallic"
    if "normal" in name:
        return "Normal"
    if name.startswith("tripo_image") or name == "color":
        return "BaseColor"
    return None


def find_textures(folder):
    textures = {}
    for path in sorted(assets.list_assets(folder, recursive=False)):
        name = path.rsplit("/", 1)[-1].split(".", 1)[0]
        parameter = texture_parameter(name)
        if parameter is None or parameter in textures:
            continue
        texture = assets.load_asset(path)
        if isinstance(texture, unreal.Texture2D):
            textures[parameter] = texture
    return textures


def configure_texture(parameter, texture):
    compression = COMPRESSION_SETTINGS.get(parameter)
    if compression is None:
        return
    if (
        texture.get_editor_property("compression_settings") != compression
        or texture.get_editor_property("srgb")
    ):
        texture.set_editor_properties({"compression_settings": compression, "srgb": False})
        save(texture)


def assign_material(mesh, instance):
    if isinstance(mesh, unreal.StaticMesh):
        mesh.set_material(0, instance)
        if mesh.get_material(0) != instance:
            raise RuntimeError(f"No se pudo asignar el slot 0 de {mesh.get_path_name()}")
    else:
        materials = list(mesh.get_editor_property("materials"))
        if not materials:
            raise RuntimeError(f"Falta el slot 0 de {mesh.get_path_name()}")
        materials[0].set_editor_property("material_interface", instance)
        mesh.set_editor_property("materials", materials)


def set_box_collision(mesh):
    # En modo commandlet el subsistema del editor no existe: usar la libreria clasica como respaldo.
    # Objetos fijos de ~10k poligonos: la colision usa la propia malla (complex as simple).
    # (add_simple_collisions no funciona en modo commandlet.)
    body = mesh.get_editor_property("body_setup")
    if body is None:
        raise RuntimeError(f"{mesh.get_path_name()} no tiene BodySetup")
    body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)


def setup_model(name, material):
    folder = f"{MODEL_ROOT}/{name}"
    mesh = assets.load_asset(f"{folder}/{name}")
    if not isinstance(mesh, (unreal.StaticMesh, unreal.SkeletalMesh)):
        raise RuntimeError(f"Falta la malla {folder}/{name}")

    textures = find_textures(folder)
    for parameter, texture in textures.items():
        configure_texture(parameter, texture)

    instance = recreate_asset(
        folder,
        f"MI_{name}",
        unreal.MaterialInstanceConstant,
        unreal.MaterialInstanceConstantFactoryNew(),
    )
    mel.set_material_instance_parent(instance, material)
    for parameter in PARAMETERS:
        texture = textures.get(parameter)
        if texture is None:
            unreal.log_warning(f"RIFTLINE_TRIPO_MAT {name} sin {parameter}, se usa el valor por defecto")
            continue
        # El setter de UE 5.8 devuelve False incluso al aplicar el valor.
        mel.set_material_instance_texture_parameter_value(instance, parameter, texture)
        if mel.get_material_instance_texture_parameter_value(instance, parameter) != texture:
            raise RuntimeError(f"No se pudo asignar {parameter} en MI_{name}")
    if name.startswith("SM_"):
        mel.set_material_instance_scalar_parameter_value(instance, "MetallicScale", 0.3)
    save(instance)

    assign_material(mesh, instance)
    if name in COVER_MODELS:
        set_box_collision(mesh)
    save(mesh)
    unreal.log(f"RIFTLINE_TRIPO_MAT {name} OK")


def main():
    # Configurar primero todas las texturas (sRGB/compresion) para que la textura lineal
    # por defecto del material maestro ya sea valida al compilarlo.
    for name in MODELS:
        for parameter, texture in find_textures(f"{MODEL_ROOT}/{name}").items():
            configure_texture(parameter, texture)
    material = build_master_material()
    for name in MODELS:
        setup_model(name, material)
    unreal.log("RIFTLINE_TRIPO_MAT_DONE")


if __name__ == "__main__":
    main()
