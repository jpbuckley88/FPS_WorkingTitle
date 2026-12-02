"""Builds /Game/Maps/Shipyard from shipyard_layout.py. Run inside the Unreal editor.

Headless (editor closed):
    UnrealEditor-Cmd.exe <project> -ExecCmds="py C:/Dev/FPS_WorkingTitle/Art/Levels/Shipyard/build_shipyard.py" -unattended -nullrhi -nosplash -nosound -stdout
or from the editor's Python console:  py "<path>/build_shipyard.py"

The level is rebuilt from nothing every time, so change the layout, not the map: anything
edited by hand in the level is lost on the next run.
"""

import importlib
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import shipyard_layout as L
importlib.reload(L)

MAP_PATH = "/Game/Maps/Shipyard"
MATERIAL_DIR = "/Game/Environment/Blockout"
EXPOSURE_EV100 = (-2.5, 1.5)  # darkest and brightest scene the camera adapts to

assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(message):
    unreal.log(f"[Shipyard] {message}")


# ---------------------------------------------------------------------------------------------
# Materials: one parent with colour, roughness and metallic, and an instance per surface.

def ensure_parent_material():
    path = f"{MATERIAL_DIR}/M_Blockout"
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    material = asset_tools.create_asset("M_Blockout", MATERIAL_DIR, unreal.Material, unreal.MaterialFactoryNew())
    colour = materials.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -400, 0)
    colour.set_editor_property("parameter_name", "Color")
    colour.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
    materials.connect_material_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR)
    for name, default, target, y in (("Roughness", 0.7, unreal.MaterialProperty.MP_ROUGHNESS, 250),
                                     ("Metallic", 0.0, unreal.MaterialProperty.MP_METALLIC, 400)):
        scalar = materials.create_material_expression(material, unreal.MaterialExpressionScalarParameter, -400, y)
        scalar.set_editor_property("parameter_name", name)
        scalar.set_editor_property("default_value", default)
        materials.connect_material_property(scalar, "", target)
    materials.recompile_material(material)
    assets.save_asset(path)
    return material


def ensure_materials():
    parent = ensure_parent_material()
    result = {}
    for name, (rgb, roughness, metallic) in L.MATERIALS.items():
        asset_name = f"MI_Blockout_{name}"
        path = f"{MATERIAL_DIR}/{asset_name}"
        instance = assets.load_asset(path) if assets.does_asset_exist(path) else asset_tools.create_asset(
            asset_name, MATERIAL_DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        materials.set_material_instance_parent(instance, parent)
        materials.set_material_instance_vector_parameter_value(instance, "Color", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
        materials.set_material_instance_scalar_parameter_value(instance, "Roughness", roughness)
        materials.set_material_instance_scalar_parameter_value(instance, "Metallic", metallic)
        materials.update_material_instance(instance)
        assets.save_asset(path)
        result[name] = instance
    return result


# ---------------------------------------------------------------------------------------------
# Level

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)


def spawn(actor_class, name, folder, loc, rot=(0.0, 0.0, 0.0)):
    actor = actors.spawn_actor_from_class(actor_class, unreal.Vector(*loc),
                                          unreal.Rotator(pitch=rot[0], yaw=rot[1], roll=rot[2]))
    actor.set_actor_label(name)
    actor.set_folder_path(folder)
    return actor


def open_empty_level():
    if assets.does_asset_exist(MAP_PATH):
        levels.load_level(MAP_PATH)
        for actor in actors.get_all_level_actors():
            if not isinstance(actor, (unreal.WorldSettings, unreal.Brush)):
                actors.destroy_actor(actor)
    else:
        levels.new_level(MAP_PATH)


def build_geometry(material_instances):
    meshes = {name: unreal.load_asset(f"/Engine/BasicShapes/{name}") for name in ("Cube", "Cylinder", "Sphere")}
    for piece in L.pieces:
        actor = spawn(unreal.StaticMeshActor, piece["name"], f"Shipyard/{piece['folder']}", piece["loc"], piece["rot"])
        actor.set_actor_scale3d(unreal.Vector(*piece["scale"]))
        component = actor.static_mesh_component
        component.set_static_mesh(meshes[piece["mesh"]])
        component.set_material(0, material_instances[piece["mat"]])
        if not piece["collide"]:
            component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
        if piece["name"] == "Water":
            component.set_cast_shadow(False)


def build_gameplay():
    for index, start in enumerate(L.spawns):
        actor = spawn(unreal.PlayerStart, f"PlayerStart_Team{start['team']}_{index // 2}", "Shipyard/Spawns",
                      start["loc"], (0.0, start["yaw"], 0.0))
        actor.set_editor_property("player_start_tag", f"Team{start['team']}")

    for structure in L.structures:
        actor = spawn(unreal.FPSInfrastructure, f"{structure['type']}_Team{structure['team']}", "Shipyard/Infrastructure",
                      structure["loc"])
        tag = unreal.GameplayTag()
        tag.import_text(f'(TagName="Infrastructure.{structure["type"]}")')
        if "Infrastructure." not in tag.export_text():
            raise RuntimeError(f"Unknown infrastructure type {structure['type']}")
        actor.set_editor_property("infrastructure_type", tag)
        actor.set_editor_property("team_id", structure["team"])

    for objective in L.objectives:
        actor = spawn(unreal.FPSObjective, f"Objective_{objective['name']}", "Shipyard/Objectives", objective["loc"])
        actor.set_editor_property("objective_name", objective["name"])


def build_lighting():
    folder = "Shipyard/Lighting"
    # Sun from due south, so it is in neither team's eyes as they face each other east-west.
    sun = spawn(unreal.DirectionalLight, "Sun", folder, (0, 0, 3000), (-48.0, 90.0, 0.0))
    sun.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.light_component.set_intensity(8.0)
    sun.light_component.set_editor_property("atmosphere_sun_light", True)

    sky_light = spawn(unreal.SkyLight, "SkyLight", folder, (0, 0, 3200))
    sky_light.root_component.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky_light.light_component.set_editor_property("real_time_capture", True)

    spawn(unreal.SkyAtmosphere, "SkyAtmosphere", folder, (0, 0, 0))
    spawn(unreal.VolumetricCloud, "VolumetricCloud", folder, (0, 0, 0))
    fog = spawn(unreal.ExponentialHeightFog, "HeightFog", folder, (0, 0, L.SEA_Z))
    fog.component.set_editor_property("fog_density", 0.004)

    # Bound the auto exposure: it still opens up inside the hall, but cannot swing far enough to
    # white out the quay or black out a doorway.
    volume = spawn(unreal.PostProcessVolume, "Exposure", folder, (0, 0, 0))
    volume.set_editor_property("unbound", True)
    settings = volume.get_editor_property("settings")
    for name, value in (("auto_exposure_min_brightness", EXPOSURE_EV100[0]),
                        ("auto_exposure_max_brightness", EXPOSURE_EV100[1])):
        settings.set_editor_property("override_" + name, True)
        settings.set_editor_property(name, value)
    volume.set_editor_property("settings", settings)


def main():
    material_instances = ensure_materials()
    open_empty_level()
    build_geometry(material_instances)
    build_gameplay()
    build_lighting()

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("kill_z", float(L.KILL_Z))

    if not levels.save_current_level():
        raise RuntimeError("Could not save " + MAP_PATH)
    log(f"Built {MAP_PATH}: {len(L.pieces)} pieces, {len(L.spawns)} spawns, "
        f"{len(L.structures)} structures, {len(L.objectives)} objectives.")
    # A "Quit" in -ExecCmds is ignored this early in start-up, so a headless run ends itself.
    if unreal.SystemLibrary.is_unattended():
        unreal.SystemLibrary.quit_editor()


main()
