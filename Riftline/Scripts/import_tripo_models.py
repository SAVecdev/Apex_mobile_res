"""
Importa los modelos generados en Tripo (RawAssets/Tripo/*.fbx|*.glb) a /Game/Models.
Cada archivo se importa como malla estatica en /Game/Models/<NombreDelArchivo>/.
Uso:
  UnrealEditor-Cmd.exe Riftline/Riftline.uproject -run=pythonscript -script="<ruta>/import_tripo_models.py" -unattended -nosplash
"""
import os
import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
RAW_DIR = os.path.join(PROJECT_DIR, "RawAssets", "Tripo")
DEST_ROOT = "/Game/Models"

if not os.path.isdir(RAW_DIR):
    raise RuntimeError("No existe " + RAW_DIR)

tasks = []
model_files = []
for root, _dirs, files in os.walk(RAW_DIR):
    for file_name in files:
        if os.path.splitext(file_name)[1].lower() in (".fbx", ".glb", ".gltf"):
            model_files.append(os.path.join(root, file_name))

for model_path in sorted(model_files):
    base = os.path.splitext(os.path.basename(model_path))[0]
    task = unreal.AssetImportTask()
    task.filename = model_path
    task.destination_path = DEST_ROOT + "/" + base
    task.automated = True
    task.replace_existing = True
    task.save = True
    tasks.append(task)

if not tasks:
    raise RuntimeError("No hay modelos .fbx/.glb en " + RAW_DIR)

unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

for task in tasks:
    for path in task.imported_object_paths:
        asset = unreal.EditorAssetLibrary.load_asset(path)
        info = type(asset).__name__
        if isinstance(asset, unreal.StaticMesh):
            box = asset.get_bounding_box()
            size = box.max - box.min
            info += " size=(%.1f, %.1f, %.1f)" % (size.x, size.y, size.z)
        unreal.log("RIFTLINE_IMPORTED %s %s" % (path, info))

unreal.log("RIFTLINE_IMPORT_DONE %d" % len(tasks))
