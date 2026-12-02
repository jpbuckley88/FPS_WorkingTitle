"""Imports the characters built in Blender into Unreal. Run inside the Unreal editor.

Headless (editor closed), after the faction's build script has run in Blender:
    UnrealEditor-Cmd.exe <project> -ExecCmds="py C:/Dev/FPS_WorkingTitle/Art/Characters/import_characters.py" -unattended -nullrhi -nosplash -nosound -stdout

For each faction listed below it makes, from nothing each time, in /Game/Characters/<Faction>:
  M_<Faction>_Suit and its instances   the flat materials of the blockout body
  SK_<Faction>_Body, _Armour_*, _Arms  skinned to Epic's mannequin skeleton
  A_<Faction>_Arms_RifleHold           the first-person hold pose
Every mesh is checked against the mannequin's reference pose: a bone may have moved, but one that
has turned would play every animation wrong.

The code finds these by path (UFPSBuiltInFactions, UFPSStarterRifleDef), so keep the names.
"""

import json
import os

import unreal

SKELETON = "/Game/Characters/Mannequins/Meshes/SK_Mannequin"
PROJECT_DIR = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
REF_POSE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "mannequin_ref_pose.json")

# Faction: the suit's materials as slot name: (linear colour, roughness, metallic, glow), the
# material the gloves already have, the meshes and the animations.
FACTIONS = {
    "Cinder": dict(
        materials={
            "Undersuit": ((0.012, 0.012, 0.014), 0.85, 0.0, 0.0),
            "Plate": ((0.045, 0.048, 0.052), 0.42, 0.9, 0.0),
            "Accent": ((0.95, 0.45, 0.1), 0.5, 0.0, 0.6),
        },
        glove_material="M_Cinder_Gauntlet",
        meshes=("SK_Cinder_Body", "SK_Cinder_Armour_Light", "SK_Cinder_Armour_Medium", "SK_Cinder_Armour_Heavy", "SK_Cinder_Arms"),
        animations=("A_Cinder_Arms_RifleHold",),
        # Assets that moved here, or were replaced, when the arms joined the body on one skeleton.
        moved_from="/Game/Characters/Arms/Cinder",
        moved=("M_Cinder_Gauntlet", "T_Cinder_Gauntlet_BC", "T_Cinder_Gauntlet_N"),
        retired=("SK_Cinder_Arms", "A_Cinder_Arms_RifleHold", "SK_Cinder_Arms_Skeleton"),
    ),
}

assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(message):
    unreal.log(f"[Characters] {message}")


def fresh(name, directory, asset_class, factory):
    path = f"{directory}/{name}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    return asset_tools.create_asset(name, directory, asset_class, factory)


def build_materials(faction, directory, spec):
    parent = fresh(f"M_{faction}_Suit", directory, unreal.Material, unreal.MaterialFactoryNew())
    parent.set_editor_property("used_with_skeletal_mesh", True)
    colour = materials.create_material_expression(parent, unreal.MaterialExpressionVectorParameter, -700, 0)
    colour.set_editor_property("parameter_name", "Color")
    colour.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
    materials.connect_material_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR)
    scalars = {}
    for name, default, y in (("Roughness", 0.5, 250), ("Metallic", 0.0, 400), ("Glow", 0.0, 550)):
        scalars[name] = materials.create_material_expression(parent, unreal.MaterialExpressionScalarParameter, -700, y)
        scalars[name].set_editor_property("parameter_name", name)
        scalars[name].set_editor_property("default_value", default)
    materials.connect_material_property(scalars["Roughness"], "", unreal.MaterialProperty.MP_ROUGHNESS)
    materials.connect_material_property(scalars["Metallic"], "", unreal.MaterialProperty.MP_METALLIC)
    glow = materials.create_material_expression(parent, unreal.MaterialExpressionMultiply, -400, 500)
    materials.connect_material_expressions(colour, "", glow, "A")
    materials.connect_material_expressions(scalars["Glow"], "", glow, "B")
    materials.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    materials.recompile_material(parent)
    assets.save_loaded_asset(parent)

    instances = {}
    for slot, (rgb, roughness, metallic, glow_amount) in spec["materials"].items():
        instance = fresh(f"MI_{faction}_{slot}", directory, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        materials.set_material_instance_parent(instance, parent)
        materials.set_material_instance_vector_parameter_value(instance, "Color", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
        materials.set_material_instance_scalar_parameter_value(instance, "Roughness", roughness)
        materials.set_material_instance_scalar_parameter_value(instance, "Metallic", metallic)
        materials.set_material_instance_scalar_parameter_value(instance, "Glow", glow_amount)
        materials.update_material_instance(instance)
        assets.save_loaded_asset(instance)
        instances[instance.get_name()] = instance
    glove = unreal.load_asset(f"{directory}/{spec['glove_material']}")
    if not glove:
        raise RuntimeError(f"{directory}/{spec['glove_material']} is missing")
    instances[spec["glove_material"]] = glove
    return instances


def relocate(directory, spec):
    """Moves the gloves' material and textures in beside the body, and removes what the body replaced."""
    old = spec.get("moved_from")
    if not old or not assets.does_directory_exist(old):
        return
    for name in spec["moved"]:
        if assets.does_asset_exist(f"{old}/{name}") and not assets.does_asset_exist(f"{directory}/{name}"):
            if not assets.rename_asset(f"{old}/{name}", f"{directory}/{name}"):
                raise RuntimeError(f"Could not move {old}/{name}")
    for name in spec["moved"]:
        assets.save_asset(f"{directory}/{name}", only_if_is_dirty=False)
    for name in spec["retired"]:
        if assets.does_asset_exist(f"{old}/{name}"):
            assets.delete_asset(f"{old}/{name}")
    assets.delete_directory(old)
    log(f"Moved {old} into {directory}")


def import_options(skeleton, animation):
    ui = unreal.FbxImportUI()
    ui.set_editor_property("skeleton", skeleton)
    ui.set_editor_property("import_as_skeletal", True)
    ui.set_editor_property("import_mesh", not animation)
    ui.set_editor_property("import_animations", animation)
    ui.set_editor_property("import_materials", False)
    ui.set_editor_property("import_textures", False)
    ui.set_editor_property("create_physics_asset", False)
    ui.set_editor_property("mesh_type_to_import", unreal.FBXImportType.FBXIT_ANIMATION if animation else unreal.FBXImportType.FBXIT_SKELETAL_MESH)
    if animation:
        data = ui.get_editor_property("anim_sequence_import_data")
        data.set_editor_property("animation_length", unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
        data.set_editor_property("remove_redundant_keys", False)
    else:
        data = ui.get_editor_property("skeletal_mesh_import_data")
        data.set_editor_property("normal_import_method", unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        data.set_editor_property("import_morph_targets", False)
    return ui


def import_fbx(directory, name, options, expected_class):
    source = os.path.join(PROJECT_DIR, "Content", *directory.split("/")[2:], name + ".fbx")
    if not os.path.exists(source):
        raise RuntimeError(f"{source} is missing. Run the faction's build script in Blender first.")
    if assets.does_asset_exist(f"{directory}/{name}"):
        assets.delete_asset(f"{directory}/{name}")
    task = unreal.AssetImportTask()
    task.set_editor_property("filename", source)
    task.set_editor_property("destination_path", directory)
    task.set_editor_property("destination_name", name)
    task.set_editor_property("automated", True)
    task.set_editor_property("replace_existing", True)
    task.set_editor_property("save", False)
    task.set_editor_property("options", options)
    asset_tools.import_asset_tasks([task])
    asset = unreal.load_asset(f"{directory}/{name}")
    if not isinstance(asset, expected_class):
        raise RuntimeError(f"{name} did not import as a {expected_class.__name__}")
    return asset


def check_pose(mesh, reference):
    """Every bone the mannequin has, turned exactly as the mannequin has it."""
    bones = unreal.SkeletonModifier()
    bones.set_skeletal_mesh(mesh)
    names = {str(name) for name in bones.get_all_bone_names()}
    if names != set(reference):
        raise RuntimeError(f"{mesh.get_name()}: bones differ from the mannequin's: {sorted(names ^ set(reference))}")
    moved = []
    for name, bone in reference.items():
        transform = bones.get_bone_transform(name, True)
        q = transform.rotation
        turned = 1.0 - abs(q.x * bone["quat"][0] + q.y * bone["quat"][1] + q.z * bone["quat"][2] + q.w * bone["quat"][3])
        if turned > 1e-5:
            raise RuntimeError(f"{mesh.get_name()}: {name} is not turned the way the mannequin's is")
        p = transform.translation
        if max(abs(p.x - bone["pos"][0]), abs(p.y - bone["pos"][1]), abs(p.z - bone["pos"][2])) > 0.01:
            moved.append(name)
    return moved


def import_faction(faction, spec, skeleton, reference):
    directory = f"/Game/Characters/{faction}"
    relocate(directory, spec)
    instances = build_materials(faction, directory, spec)

    for name in spec["meshes"]:
        mesh = import_fbx(directory, name, import_options(skeleton, False), unreal.SkeletalMesh)
        if mesh.get_editor_property("skeleton") != skeleton:
            raise RuntimeError(f"{name} did not join the mannequin skeleton")
        # Iterating an Unreal array hands out copies, so each changed slot is put back by index.
        slots = mesh.get_editor_property("materials")
        for index in range(len(slots)):
            slot = slots[index]
            slot_name = str(slot.get_editor_property("material_slot_name"))
            if slot_name not in instances:
                raise RuntimeError(f"{name}: unexpected material slot {slot_name}")
            slot.set_editor_property("material_interface", instances[slot_name])
            slots[index] = slot
        mesh.set_editor_property("materials", slots)
        for slot in mesh.get_editor_property("materials"):
            if slot.get_editor_property("material_interface") != instances[str(slot.get_editor_property("material_slot_name"))]:
                raise RuntimeError(f"{name}: material {slot.get_editor_property('material_slot_name')} was not assigned")
        moved = check_pose(mesh, reference)
        assets.save_loaded_asset(mesh)
        extent = mesh.get_bounds().box_extent
        log(f"Imported {name}: {extent.x * 2:.0f} x {extent.y * 2:.0f} x {extent.z * 2:.0f} cm, "
            f"slots {[str(s.get_editor_property('material_slot_name')) for s in slots]}, {len(moved)} bones moved")

    for name in spec["animations"]:
        animation = import_fbx(directory, name, import_options(skeleton, True), unreal.AnimSequence)
        assets.save_loaded_asset(animation)
        log(f"Imported {name}: {animation.get_play_length():.3f} s")


def main():
    try:
        skeleton = unreal.load_asset(SKELETON)
        if not skeleton:
            raise RuntimeError(f"{SKELETON} is missing")
        with open(REF_POSE) as f:
            reference = {bone["name"]: bone for bone in json.load(f)}
        for faction, spec in FACTIONS.items():
            import_faction(faction, spec, skeleton, reference)
        assets.save_loaded_asset(skeleton, only_if_is_dirty=True)
        log("Done.")
    except Exception as error:
        unreal.log_error(f"[Characters] FAILED: {error}")
        raise
    finally:
        # A "Quit" in -ExecCmds is ignored this early in start-up, so a headless run ends itself,
        # failed or not.
        if unreal.SystemLibrary.is_unattended():
            unreal.SystemLibrary.quit_editor()


main()
