"""Import Blender kit into the arcade folder. Re-run to refresh generated meshes."""
import json
from pathlib import Path
import unreal as ue

folder = "/Game/Arcade"
exports = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir())) / "ArtSource" / "Exports"
tools = ue.AssetToolsHelpers.get_asset_tools()
assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
palette = json.loads((exports / "palette.json").read_text())
materials = {}
for slot, rgb in palette.items():
    name = "MI_" + slot
    path = folder + "/" + name
    instance = assets.load_asset(path) if assets.does_asset_exist(path) else tools.create_asset(
        name, folder, ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew())
    parent = "Glow" if slot in ("Lamp", "Signal") else "Plastic"
    ue.MaterialEditingLibrary.set_material_instance_parent(instance, assets.load_asset(folder + "/" + parent))
    ue.MaterialEditingLibrary.set_material_instance_vector_parameter_value(
        instance, "Paint", ue.LinearColor(*rgb, 1))
    ue.MaterialEditingLibrary.update_material_instance(instance)
    value = ue.MaterialEditingLibrary.get_material_instance_vector_parameter_value(instance, "Paint")
    ue.log(f"BAY {name} {value}")
    assert abs(value.r - rgb[0]) < .001 and abs(value.g - rgb[1]) < .001 and abs(value.b - rgb[2]) < .001
    assets.save_loaded_asset(instance)
    materials[slot] = instance

for fbx in sorted(exports.glob("*.fbx")):
    task = ue.AssetImportTask()
    ui = ue.FbxImportUI()
    for key, value in dict(import_mesh=True, import_as_skeletal=False, import_textures=False,
                           import_materials=False, import_animations=False,
                           automated_import_should_detect_type=False,
                           mesh_type_to_import=ue.FBXImportType.FBXIT_STATIC_MESH).items():
        ui.set_editor_property(key, value)
    settings = ui.get_editor_property("static_mesh_import_data")
    for key, value in dict(combine_meshes=True, auto_generate_collision=False, import_uniform_scale=1.0,
                           generate_lightmap_u_vs=False,
                           normal_import_method=ue.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS).items():
        settings.set_editor_property(key, value)
    for key, value in dict(filename=str(fbx), destination_path=folder, automated=True,
                           replace_existing=True, replace_existing_settings=True, save=False, options=ui).items():
        task.set_editor_property(key, value)
    tools.import_asset_tasks([task])
    mesh, = task.get_objects()
    slots = [str(s.get_editor_property("material_slot_name")) for s in mesh.get_editor_property("static_materials")]
    ue.log(f"BAY {fbx.stem} {mesh.get_bounding_box()} {slots}")
    if fbx.stem == "Comet":
        box = mesh.get_bounding_box()
        assert 435 < box.max.x - box.min.x < 440, "Expected dimensions in cm"
    for i, name in enumerate(slots):
        mesh.set_material(i, materials[name])
    assert assets.save_loaded_asset(mesh, only_if_is_dirty=False)
