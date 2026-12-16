"""Run with UnrealEditor-Cmd -run=pythonscript. Only create missing assets."""
import unreal as ue

assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
tools = ue.AssetToolsHelpers.get_asset_tools()
folder = "/Game/Arcade"
edit = ue.MaterialEditingLibrary


def material(name, vertex=False, unlit=False):
    if assets.does_asset_exist(folder + "/" + name):
        existing = assets.load_asset(folder + "/" + name)
        if not vertex and not existing.get_editor_property("used_with_instanced_static_meshes"):
            existing.set_editor_property("used_with_instanced_static_meshes", True)
            edit.recompile_material(existing)
            assert assets.save_loaded_asset(existing)
        return
    mat = tools.create_asset(name, folder, ue.Material, ue.MaterialFactoryNew())
    mat.set_editor_property("used_with_instanced_static_meshes", not vertex)
    mat.set_editor_property("two_sided", vertex or unlit)
    if unlit:
        mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    if vertex:
        color = edit.create_material_expression(mat, ue.MaterialExpressionVertexColor, -600, 0)
    else:
        color = edit.create_material_expression(mat, ue.MaterialExpressionVectorParameter, -600, 0)
        color.set_editor_property("parameter_name", "Paint")
        color.set_editor_property("default_value", ue.LinearColor(1, 1, 1, 1))
    prop = ue.MaterialProperty
    if unlit:
        assert edit.connect_material_property(color, "", prop.MP_EMISSIVE_COLOR)
    else:
        assert edit.connect_material_property(color, "", prop.MP_BASE_COLOR)
        light = edit.create_material_expression(mat, ue.MaterialExpressionMultiply, -300, 160)
        light.set_editor_property("const_b", 0.32)
        assert edit.connect_material_expressions(color, "", light, "A")
        assert edit.connect_material_property(light, "", prop.MP_EMISSIVE_COLOR)
        rough = edit.create_material_expression(mat, ue.MaterialExpressionConstant, -300, 340)
        rough.set_editor_property("r", 0.34)
        assert edit.connect_material_property(rough, "", prop.MP_ROUGHNESS)
    edit.recompile_material(mat)
    assert assets.save_loaded_asset(mat)


material("Plastic")
material("Ribbon", vertex=True)
material("Glow", unlit=True)
level = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
path = folder + "/SunburstBay"
if not assets.does_asset_exist(path):
    assert level.new_level(path)
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    actors.spawn_actor_from_class(ue.PlayerStart, ue.Vector(0, 0, 4500))
    sun = actors.spawn_actor_from_class(ue.DirectionalLight, ue.Vector(0, 0, 7500),
                                        ue.Rotator(roll=0, pitch=-52, yaw=36))
    lamp = sun.get_component_by_class(ue.DirectionalLightComponent)
    lamp.set_mobility(ue.ComponentMobility.MOVABLE)
    lamp.set_intensity(3.0)
    assert level.save_current_level()
ue.log("BAY READY")
