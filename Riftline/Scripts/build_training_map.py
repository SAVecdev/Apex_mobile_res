"""
Genera /Game/Maps/Training: campo de practica de la etapa 1.
Uso (desde la raiz del repo):
  UnrealEditor-Cmd.exe Riftline/Riftline.uproject -run=pythonscript -script="<ruta>/build_training_map.py" -unattended -nosplash
"""
import unreal

MAP_PATH = "/Game/Maps/Training"

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
    # Reutilizar el nivel existente: borrar y volver a crear el paquete falla mientras sigue en memoria.
    if not les.load_level(MAP_PATH):
        raise RuntimeError("No se pudo abrir el nivel " + MAP_PATH)
    eas.destroy_actors(eas.get_all_level_actors())
elif not les.new_level(MAP_PATH):
    raise RuntimeError("No se pudo crear el nivel " + MAP_PATH)

CUBE = unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/Cube.Cube")
GRID = unreal.EditorAssetLibrary.load_asset("/Engine/EngineMaterials/WorldGridMaterial.WorldGridMaterial")
DUMMY = unreal.load_class(None, "/Script/Riftline.RLTargetDummy")


def rot(pitch=0.0, yaw=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


def box(label, center, size, rotation=None, folder="Geometria"):
    """Caja de size (cm) centrada en center."""
    actor = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*center), rotation or rot())
    actor.set_actor_label(label)
    actor.set_folder_path(folder)
    comp = actor.static_mesh_component
    comp.set_static_mesh(CUBE)
    comp.set_material(0, GRID)
    actor.set_actor_scale3d(unreal.Vector(size[0] / 100.0, size[1] / 100.0, size[2] / 100.0))
    return actor


def prop(label, mesh_name, location, yaw, scale, folder):
    path = f"/Game/Models/{mesh_name}/{mesh_name}"
    assets = unreal.EditorAssetLibrary
    mesh = assets.load_asset(path) if assets.does_asset_exist(path) else None
    if not isinstance(mesh, unreal.StaticMesh):
        unreal.log_warning(f"RIFTLINE_MAP {label}: falta la malla estatica {path}")
        return None

    actor = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*location), rot(yaw=yaw))
    actor.set_actor_label(label)
    actor.set_folder_path(folder)
    actor.static_mesh_component.set_static_mesh(mesh)
    actor.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    return actor


def dummy(label, x, y, strafe=0.0):
    actor = eas.spawn_actor_from_class(DUMMY, unreal.Vector(x, y, 92.0), rot(yaw=180.0))
    actor.set_actor_label(label)
    actor.set_folder_path("Munecos")
    if strafe > 0.0:
        actor.set_editor_property("strafe_distance", strafe)
    return actor


# --- Iluminacion (todo movible: el proyecto no usa luz precalculada) ---
sun = eas.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1000), rot(pitch=-48.0, yaw=35.0))
sun.set_actor_label("Sol")
sun_comp = sun.get_component_by_class(unreal.DirectionalLightComponent)
sun_comp.set_mobility(unreal.ComponentMobility.MOVABLE)
sun_comp.set_editor_property("atmosphere_sun_light", True)
sun_comp.set_editor_property("intensity", 8.0)

sky = eas.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 900))
sky.set_actor_label("LuzCielo")
sky_comp = sky.get_component_by_class(unreal.SkyLightComponent)
sky_comp.set_mobility(unreal.ComponentMobility.MOVABLE)
sky_comp.set_editor_property("real_time_capture", True)

eas.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0)).set_actor_label("Atmosfera")
fog = eas.spawn_actor_from_class(unreal.ExponentialHeightFog, unreal.Vector(0, 0, -200))
fog.set_actor_label("Niebla")

start = eas.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-400, 0, 120), rot())
start.set_actor_label("Inicio")

# --- Suelo y perimetro (80 x 80 m) ---
box("Suelo", (0, 0, -10), (8000, 8000, 20))
for label, c, s in [
    ("Muro_N", (4000, 0, 300), (40, 8000, 600)),
    ("Muro_S", (-4000, 0, 300), (40, 8000, 600)),
    ("Muro_E", (0, 4000, 300), (8000, 40, 600)),
    ("Muro_O", (0, -4000, 300), (8000, 40, 600)),
]:
    box(label, c, s, folder="Perimetro")

# --- Linea de tiro: munecos a distintas distancias, quietos y moviendose ---
dummy("Muneco_10m", 1000, -300)
dummy("Muneco_15m", 1500, 0)
dummy("Muneco_20m", 2000, 300)
dummy("Muneco_Movil_25m", 2500, -500, strafe=300.0)
dummy("Muneco_Movil_35m", 3500, 500, strafe=450.0)
box("Cobertura_1", (1200, 600, 60), (60, 300, 120), folder="Linea de tiro")
box("Cobertura_2", (1800, -700, 90), (60, 300, 180), folder="Linea de tiro")
box("Cobertura_3", (2800, 0, 60), (60, 400, 120), folder="Linea de tiro")

prop("Contenedor_1", "SM_CargoContainer", (2200, -1500, 0), 0, 5.5, "Linea de tiro")
prop("Contenedor_2", "SM_CargoContainer", (2200, 1400, 0), 90, 5.5, "Linea de tiro")
prop("Contenedor_Apilado", "SM_CargoContainer", (2200, -1500, 283), 0, 5.5, "Linea de tiro")
for i, (location, yaw) in enumerate([
    ((700, -900, 0), 15),
    ((1150, 875, 0), 75),
    ((1600, -425, 0), -30),
    ((2050, 825, 0), 105),
    ((2550, -850, 0), -60),
    ((3000, 900, 0), 35),
], start=1):
    prop(f"Barrera_{i}", "SM_HazardBarrier", location, yaw, 1.4, "Linea de tiro")

for i, location in enumerate([(-200, -600, 0), (-200, 600, 0), (900, 0, 0)], start=1):
    prop(f"Suministros_{i}", "SM_SupplyPod", location, 0, 1.5, "Suministros")

# --- Circuito de bordes (subir a salientes): alturas 100, 150, 200 cm y una de 300 para trepar ---
for i, h in enumerate([100, 150, 200, 300]):
    box("Borde_%dcm" % h, (-200 + i * 450, -1800, h / 2.0), (300, 300, h), folder="Circuito de bordes")

# --- Pared de escalada con plataforma arriba (4 m) ---
box("Pared_Escalada", (-1200, 1800, 200), (400, 1000, 400), folder="Escalada")
box("Torre_Alta", (-1200, 2800, 300), (400, 400, 600), folder="Escalada")

# --- Rampa larga para deslizarse cuesta abajo (15 grados) ---
ramp_len = 2400.0
box("Rampa_Deslizamiento", (-2600, -400, 300), (ramp_len, 700, 40), rotation=rot(pitch=-15.0), folder="Deslizamiento")
box("Plataforma_Rampa", (-3550, -400, 600), (500, 700, 40), folder="Deslizamiento")
box("Escalera_Rampa", (-3550, 150, 300), (500, 300, 600), folder="Deslizamiento")

# --- Escalones y una pasarela con salto entre bloques ---
for i in range(6):
    box("Escalon_%d" % (i + 1), (600 + i * 120, 1600, 20 + i * 20), (120, 400, 40 + i * 40), folder="Parkour")
for i in range(4):
    box("Pilar_%d" % (i + 1), (1500 + i * 380, 1600, 140), (220, 220, 280), folder="Parkour")

# --- Expositor de armas (modelos de Tripo) sobre una mesa ---
box("Mesa_Armas", (300, -200, 45), (120, 360, 90), folder="Expositor")
for i, name in enumerate(("SM_KestrelAR", "SM_AnvilSG", "SM_WaspSMG", "SM_VoltPistol")):
    prop(f"Expositor_{name}", name, (300, -350 + i * 100, 92), 90, 0.6, "Expositor")

# --- Maniqui: un personaje sin jugador para ver el modelo en tercera persona ---
CHARACTER = unreal.load_class(None, "/Script/Riftline.RLCharacter")
mannequin = eas.spawn_actor_from_class(CHARACTER, unreal.Vector(400, 250, 100), rot(yaw=200.0))
mannequin.set_actor_label("Maniqui_Personaje")
mannequin.set_folder_path("Munecos")

if not les.save_current_level():
    raise RuntimeError("No se pudo guardar el nivel")

mat_params = unreal.MaterialEditingLibrary.get_vector_parameter_names(
    unreal.EditorAssetLibrary.load_asset("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"))
unreal.log("RIFTLINE_MAP_OK " + MAP_PATH)
unreal.log("RIFTLINE_BASICSHAPE_PARAMS " + ",".join(str(p) for p in mat_params))
