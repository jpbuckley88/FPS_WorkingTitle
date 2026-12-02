"""Builds the content the projectiles and explosions use. Run inside the Unreal editor.

Headless (editor closed):
    UnrealEditor-Cmd.exe <project> -ExecCmds="py C:/Dev/FPS_WorkingTitle/Art/Effects/build_effects.py" -unattended -nullrhi -nosplash -nosound -stdout

It makes, from nothing each time:
  /Game/Effects/M_Effect_Glow     unlit, translucent: tracers, fireballs, sparks, shock waves
  /Game/Effects/M_Effect_Smoke    lit, translucent: smoke
  /Game/Effects/Ordnance/         the shell and bomb models exported by Ordnance/build_ordnance.py,
                                  and the materials on them

The code finds these by path (FFPSEffectAssets, AFPSShell), so keep the names.
"""

import os

import unreal

EFFECTS_DIR = "/Game/Effects"
ORDNANCE_DIR = "/Game/Effects/Ordnance"
PROJECT_DIR = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
FBX_DIR = os.path.join(PROJECT_DIR, "Content", "Effects", "Ordnance")
MESHES = ("SM_MortarShell", "SM_ArtilleryShell", "SM_Bomb")

# Slot name: (linear colour, roughness, metallic). Dark steel with a pale marking stripe.
ORDNANCE_MATERIALS = {
    "Body": ((0.045, 0.05, 0.055), 0.45, 0.9),
    "Band": ((0.85, 0.62, 0.08), 0.55, 0.0),
}

assets = unreal.EditorAssetLibrary
materials = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()


def log(message):
    unreal.log(f"[Effects] {message}")


def fresh(name, directory, asset_class, factory):
    path = f"{directory}/{name}"
    if assets.does_asset_exist(path):
        assets.delete_asset(path)
    return asset_tools.create_asset(name, directory, asset_class, factory)


def node(material, expression_class, x, y, **properties):
    expression = materials.create_material_expression(material, expression_class, x, y)
    for key, value in properties.items():
        expression.set_editor_property(key, value)
    return expression


def link(source, target, target_input):
    if not materials.connect_material_expressions(source, "", target, target_input):
        raise RuntimeError(f"Could not connect {source.get_name()} to {target.get_name()}.{target_input}")


def scalar(material, name, default, x, y):
    return node(material, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=default)


def build_effect_material(name, lit, with_rim):
    """Colour straight out; opacity fades towards the outline, so a sphere reads as a soft ball."""
    material = fresh(name, EFFECTS_DIR, unreal.Material, unreal.MaterialFactoryNew())
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    # Tracers, sparks and smoke are drawn as instances. Without this a packaged game shows the default material.
    material.set_editor_property("used_with_instanced_static_meshes", True)
    material.set_editor_property("shading_model",
                                 unreal.MaterialShadingModel.MSM_DEFAULT_LIT if lit else unreal.MaterialShadingModel.MSM_UNLIT)

    colour = node(material, unreal.MaterialExpressionVectorParameter, -900, -200, parameter_name="Color",
                  default_value=unreal.LinearColor(1.0, 1.0, 1.0, 1.0))
    if lit:
        materials.connect_material_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR)
        rough = node(material, unreal.MaterialExpressionConstant, -900, -50, r=1.0)
        materials.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    else:
        materials.connect_material_property(colour, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    opacity = scalar(material, "Opacity", 1.0, -900, 500)
    edge_power = scalar(material, "EdgePower", 1.5, -900, 350)

    # 0 where the surface faces the camera, 1 at the outline.
    outline = node(material, unreal.MaterialExpressionFresnel, -900, 150, exponent=1.0, base_reflect_fraction=0.0)
    facing = node(material, unreal.MaterialExpressionOneMinus, -700, 100)
    link(outline, facing, "")
    soft = node(material, unreal.MaterialExpressionPower, -500, 100)
    link(facing, soft, "Base")
    link(edge_power, soft, "Exp")
    mask = soft

    if with_rim:
        # Rim = 1 shows only the outline instead: a hollow shell, for shock waves.
        rim = scalar(material, "Rim", 0.0, -500, 450)
        hollow = node(material, unreal.MaterialExpressionPower, -500, 250)
        link(outline, hollow, "Base")
        link(edge_power, hollow, "Exp")
        mask = node(material, unreal.MaterialExpressionLinearInterpolate, -300, 150)
        link(soft, mask, "A")
        link(hollow, mask, "B")
        link(rim, mask, "Alpha")

    result = node(material, unreal.MaterialExpressionMultiply, -150, 300)
    link(mask, result, "A")
    link(opacity, result, "B")
    materials.connect_material_property(result, "", unreal.MaterialProperty.MP_OPACITY)

    materials.recompile_material(material)
    assets.save_loaded_asset(material)
    log(f"Built {EFFECTS_DIR}/{name}")
    return material


def build_ordnance_materials():
    parent = fresh("M_Ordnance", ORDNANCE_DIR, unreal.Material, unreal.MaterialFactoryNew())
    colour = node(parent, unreal.MaterialExpressionVectorParameter, -400, 0, parameter_name="Color",
                  default_value=unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
    materials.connect_material_property(colour, "", unreal.MaterialProperty.MP_BASE_COLOR)
    for name, default, target, y in (("Roughness", 0.5, unreal.MaterialProperty.MP_ROUGHNESS, 250),
                                     ("Metallic", 0.0, unreal.MaterialProperty.MP_METALLIC, 400)):
        materials.connect_material_property(scalar(parent, name, default, -400, y), "", target)
    materials.recompile_material(parent)
    assets.save_loaded_asset(parent)

    instances = {}
    for slot, (rgb, roughness, metallic) in ORDNANCE_MATERIALS.items():
        instance = fresh(f"MI_Ordnance_{slot}", ORDNANCE_DIR, unreal.MaterialInstanceConstant,
                         unreal.MaterialInstanceConstantFactoryNew())
        materials.set_material_instance_parent(instance, parent)
        materials.set_material_instance_vector_parameter_value(instance, "Color", unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))
        materials.set_material_instance_scalar_parameter_value(instance, "Roughness", roughness)
        materials.set_material_instance_scalar_parameter_value(instance, "Metallic", metallic)
        materials.update_material_instance(instance)
        assets.save_loaded_asset(instance)
        instances[slot] = instance
    return instances


def import_meshes(instances):
    for name in MESHES:
        source = os.path.join(FBX_DIR, name + ".fbx")
        if not os.path.exists(source):
            raise RuntimeError(f"{source} is missing. Run Ordnance/build_ordnance.py in Blender first.")

        before = set(assets.list_assets(ORDNANCE_DIR, recursive=True))
        task = unreal.AssetImportTask()
        task.set_editor_property("filename", source)
        task.set_editor_property("destination_path", ORDNANCE_DIR)
        task.set_editor_property("destination_name", name)
        task.set_editor_property("automated", True)
        task.set_editor_property("replace_existing", True)
        task.set_editor_property("save", False)
        asset_tools.import_asset_tasks([task])

        mesh = unreal.load_asset(f"{ORDNANCE_DIR}/{name}")
        if not isinstance(mesh, unreal.StaticMesh):
            raise RuntimeError(f"{name} did not import as a static mesh")

        # Our own materials, by slot name; whatever the importer made for the slots is thrown away.
        slots = mesh.get_editor_property("static_materials")
        for index, slot in enumerate(slots):
            slot_name = str(slot.get_editor_property("material_slot_name"))
            match = next((key for key in instances if key.lower() in slot_name.lower()), None)
            if match is None:
                raise RuntimeError(f"{name}: unexpected material slot {slot_name}")
            mesh.set_material(index, instances[match])
        # Far too small and simple to be worth Nanite, which would also swap in a reduced fallback mesh.
        nanite = mesh.get_editor_property("nanite_settings")
        nanite.set_editor_property("enabled", False)
        mesh.set_editor_property("nanite_settings", nanite)
        assets.save_loaded_asset(mesh)
        for path in set(assets.list_assets(ORDNANCE_DIR, recursive=True)) - before:
            if not path.split(".")[0].endswith("/" + name):
                assets.delete_asset(path.split(".")[0])

        size = mesh.get_bounding_box()
        extent = size.max - size.min
        log(f"Imported {name}: {extent.x:.1f} x {extent.y:.1f} x {extent.z:.1f} cm, "
            f"{mesh.get_num_triangles(0)} triangles, slots {[str(s.get_editor_property('material_slot_name')) for s in slots]}")


def main():
    try:
        build_effect_material("M_Effect_Glow", lit=False, with_rim=True)
        build_effect_material("M_Effect_Smoke", lit=True, with_rim=False)
        import_meshes(build_ordnance_materials())
        log("Done.")
    finally:
        # A "Quit" in -ExecCmds is ignored this early in start-up, so a headless run ends itself,
        # failed or not.
        if unreal.SystemLibrary.is_unattended():
            unreal.SystemLibrary.quit_editor()


main()
