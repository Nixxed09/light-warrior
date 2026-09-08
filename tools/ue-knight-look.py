"""Non-regenerating look candidate. Persist current map before any material edits.
New material packages; original meshes, placements, collision and materials retained.
"""
import os
import unreal

LEVEL = '/Game/LightWarrior/Maps/L_LightWarrior_Arena'
BACKUP = LEVEL + '_BeforeKnightLook'
ROOT = '/Game/LightWarrior/Materials/KnightLook'
lib = unreal.MaterialEditingLibrary
assets = unreal.EditorAssetLibrary
if not assets.does_asset_exist(BACKUP):
    if not assets.duplicate_asset(LEVEL, BACKUP):
        raise RuntimeError('Cannot create look checkpoint')
if not assets.save_asset(BACKUP, only_if_is_dirty=False):
    raise RuntimeError('Cannot save look checkpoint')
backup_path = os.path.join(unreal.Paths.project_content_dir(), BACKUP.removeprefix('/Game/') + '.umap')
if not os.path.isfile(backup_path) or os.path.getsize(backup_path) == 0:
    raise RuntimeError('Look checkpoint absent on disk')


def material(name, color, roughness=0.8, metallic=0.0, glow=0.0, stone=False):
    path = ROOT + '/' + name
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew())
    base = lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -600, 0)
    base.set_editor_property('constant', unreal.LinearColor(*color, 1.0))
    output = base
    if stone:
        noise = lib.create_material_expression(mat, unreal.MaterialExpressionNoise, -600, 150)
        noise.set_editor_property('scale', 0.002)
        noise.set_editor_property('levels', 2)
        noise.set_editor_property('output_min', 0.92)
        noise.set_editor_property('output_max', 1.0)
        output = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -300, 0)
        lib.connect_material_expressions(base, '', output, 'A')
        lib.connect_material_expressions(noise, '', output, 'B')
    lib.connect_material_property(output, '', unreal.MaterialProperty.MP_BASE_COLOR)
    for value, prop in [(roughness, unreal.MaterialProperty.MP_ROUGHNESS), (metallic, unreal.MaterialProperty.MP_METALLIC)]:
        node = lib.create_material_expression(mat, unreal.MaterialExpressionConstant)
        node.set_editor_property('r', value)
        lib.connect_material_property(node, '', prop)
    if glow:
        mult = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply)
        mult.set_editor_property('const_b', glow)
        lib.connect_material_expressions(base, '', mult, 'A')
        lib.connect_material_property(mult, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    lib.recompile_material(mat)
    assets.save_asset(path)
    return mat


slate = material('M_KnightSlateCalm', (0.115, 0.145, 0.16), stone=True)
ruin = material('M_KnightRuin', (0.18, 0.205, 0.20), stone=True)
brass = material('M_KnightBrass', (0.38, 0.235, 0.065), 0.46, 0.72)
# A restrained material fill keeps the player legible in unlit-facing planes;
# unlike a point-light boost it does not wash the surrounding encounter in cyan.
ivory = material('M_KnightIvoryReadable', (0.68, 0.72, 0.67), 0.60, 0.15, 0.25)
cloth = material('M_KnightClothReadable', (0.035, 0.10, 0.12), 0.95, 0.0, 0.30)
visor = material('M_KnightVisor', (0.012, 0.023, 0.027), 0.55, 0.25)
eyes = material('M_KnightEyes', (0.95, 0.66, 0.20), 0.5, 0.0, 2.0)
# Headless import does not auto-enable skeletal usage as the interactive editor
# does. Without this flag packaged/game rendering silently substitutes default grey.
for hero_material in (ivory, cloth, visor, eyes, brass):
    lib.set_material_usage(hero_material, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    lib.recompile_material(hero_material)
    if not assets.save_asset(hero_material.get_path_name(), only_if_is_dirty=False):
        raise RuntimeError('Could not save skeletal material usage')
unreal.EditorLevelLibrary.load_level(LEVEL)
actors = unreal.EditorLevelLibrary.get_all_level_actors()
fill = next((a for a in actors if a.get_actor_label() == 'LW_KnightFill'), None)
if not fill:
    fill = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 1500), unreal.Rotator(-35, 145, 0))
    fill.set_actor_label('LW_KnightFill')
fill.light_component.set_editor_property('mobility', unreal.ComponentMobility.MOVABLE)
fill.light_component.set_editor_property('cast_shadows', False)
fill.light_component.set_editor_property('light_color', unreal.Color(186, 209, 232, 255))
fill.light_component.set_editor_property('intensity', 3.0)
changed = 0
for actor in unreal.EditorLevelLibrary.get_all_level_actors():
    if isinstance(actor, unreal.StaticMeshActor):
        comp = actor.static_mesh_component
        name = comp.static_mesh.get_name().lower() if comp.static_mesh else ''
        label = actor.get_actor_label()
        mat = None
        if label == 'LW_ArenaFloor':
            mat = slate
        elif any(token in name for token in ('pillar', 'column', 'stone', 'wall', 'pedestal')):
            mat = ruin
        elif 'goldseam' in name:
            mat = brass
        if mat:
            for index in range(comp.get_num_materials()): comp.set_material(index, mat)
            changed += 1
    # Native temple/well architecture needs the same material vocabulary; do not
    # replace their separately named progress rings, glyphs or beacons.
    if not isinstance(actor, unreal.StaticMeshActor):
        for comp in actor.get_components_by_class(unreal.StaticMeshComponent):
            name = comp.static_mesh.get_name().lower() if comp.static_mesh else ''
            if any(token in name for token in ('templepillar', 'templepedestal', 'templecolumn')):
                for index in range(comp.get_num_materials()): comp.set_material(index, ruin)
    if isinstance(actor, unreal.PointLight):
        actor.light_component.set_editor_property('intensity', min(80.0, actor.light_component.get_editor_property('intensity')))
    if isinstance(actor, unreal.DirectionalLight) and actor.get_actor_label() != 'LW_KnightFill':
        actor.light_component.set_editor_property('light_color', unreal.Color(255, 238, 211, 255))
        actor.light_component.set_editor_property('intensity', 7.0)
        actor.light_component.set_editor_property('light_source_angle', 3.5)
    if isinstance(actor, unreal.SkyLight):
        # This arena has no sky dome/atmosphere to capture: captured-scene mode
        # was giving metallic armour almost black ambient/reflections. Use the
        # engine's daylight environment, not brighter coloured point-light blobs.
        environment = assets.load_asset('/Engine/MapTemplates/Sky/DaylightAmbientCubemap')
        if not environment: raise RuntimeError('Missing engine daylight cubemap')
        actor.light_component.set_editor_property('source_type', unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
        actor.light_component.set_editor_property('cubemap', environment)
        actor.light_component.set_editor_property('intensity', 1.0)
        actor.light_component.set_editor_property('light_color', unreal.Color(220, 233, 245, 255))
    if isinstance(actor, unreal.PostProcessVolume):
        settings = actor.settings
        for key, value in [('bloom_intensity', 0.10), ('bloom_threshold', 2.0), ('auto_exposure_bias', -0.8)]:
            settings.set_editor_property('override_' + key, True)
            settings.set_editor_property(key, value)
        actor.set_editor_property('settings', settings)

hero = assets.load_asset('/Game/LightWarrior/CharactersKnight/Hero/SK_LW_Hero')
if not hero:
    raise RuntimeError('Import knight hero before applying look; arena edits not saved')
slots = list(hero.get_editor_property('materials'))
for slot in slots:
    name = str(slot.material_slot_name)
    mat = eyes if 'Eyes' in name else brass if 'Gold' in name else cloth if 'Fabric' in name else visor if 'Skin' in name else ivory
    slot.set_editor_property('material_interface', mat)
hero.set_editor_property('materials', slots)
if not assets.save_asset('/Game/LightWarrior/CharactersKnight/Hero/SK_LW_Hero', only_if_is_dirty=False):
    raise RuntimeError('Could not persist knight material assignments')
for slot in hero.get_editor_property('materials'):
    unreal.log(f'LW_KNIGHT_MATERIAL slot={slot.material_slot_name} material={slot.material_interface.get_path_name()}')
if not unreal.EditorLevelLibrary.save_current_level():
    raise RuntimeError('Could not save look candidate map')
unreal.log(f'LW_KNIGHT_LOOK_DONE static_actors={changed} checkpoint={backup_path}')
