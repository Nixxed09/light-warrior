"""Small authored readability pass: matte stone floor and restrained bloom.
No scene regeneration or asset replacement. Original level is backed up by the
preceding ue-fix-scene-units.py pass; the old floor material is preserved.
"""
import unreal

LEVEL = '/Game/LightWarrior/Maps/L_LightWarrior_Arena'
PACKAGE = '/Game/LightWarrior/Materials'
ASSET = PACKAGE + '/M_LW_QualityStoneCalm'
lib = unreal.MaterialEditingLibrary
material = unreal.EditorAssetLibrary.load_asset(ASSET) if unreal.EditorAssetLibrary.does_asset_exist(ASSET) else None
if not material:
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset('M_LW_QualityStoneCalm', PACKAGE, unreal.Material, unreal.MaterialFactoryNew())
    if not material:
        raise RuntimeError('Could not create stone material')
    dark = lib.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -600, 0)
    dark.set_editor_property('constant', unreal.LinearColor(0.075, 0.09, 0.105, 1))
    light = lib.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -600, 150)
    light.set_editor_property('constant', unreal.LinearColor(0.10, 0.115, 0.13, 1))
    noise = lib.create_material_expression(material, unreal.MaterialExpressionNoise, -600, 300)
    noise.set_editor_property('scale', 0.0012)
    noise.set_editor_property('levels', 2)
    noise.set_editor_property('output_min', 0.0)
    noise.set_editor_property('output_max', 1.0)
    blend = lib.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -300, 0)
    lib.connect_material_expressions(dark, '', blend, 'A')
    lib.connect_material_expressions(light, '', blend, 'B')
    lib.connect_material_expressions(noise, '', blend, 'Alpha')
    lib.connect_material_property(blend, '', unreal.MaterialProperty.MP_BASE_COLOR)
    rough = lib.create_material_expression(material, unreal.MaterialExpressionConstant, -300, 250)
    rough.set_editor_property('r', 0.85)
    lib.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(material)
    unreal.EditorAssetLibrary.save_asset(ASSET)
unreal.EditorLevelLibrary.load_level(LEVEL)
for actor in unreal.EditorLevelLibrary.get_all_level_actors():
    if actor.get_actor_label() == 'LW_ArenaFloor':
        comp = actor.static_mesh_component
        for slot in range(comp.get_num_materials()):
            comp.set_material(slot, material)
    if isinstance(actor, unreal.PostProcessVolume):
        settings = actor.settings
        settings.set_editor_property('override_bloom_intensity', True)
        settings.set_editor_property('bloom_intensity', 0.15)
        settings.set_editor_property('override_bloom_threshold', True)
        settings.set_editor_property('bloom_threshold', 2.0)
        actor.set_editor_property('settings', settings)
unreal.EditorLevelLibrary.save_current_level()
unreal.log('LW_QUALITY_STONE_DONE floor=matte_stone bloom=0.15')
