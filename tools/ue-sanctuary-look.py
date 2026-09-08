"""Targeted sanctuary pass. Never regenerates or relocates the authored level."""
import os
import math
import unreal

LEVEL = '/Game/LightWarrior/Maps/L_LightWarrior_Arena'
BACKUP = LEVEL + '_BeforeSanctuary'
ROOT = '/Game/LightWarrior/Materials/Sanctuary'
assets = unreal.EditorAssetLibrary
lib = unreal.MaterialEditingLibrary
asset_tools = unreal.AssetToolsHelpers.get_asset_tools()

def connect(source, output, target, input_name):
    if not lib.connect_material_expressions(source, output, target, input_name):
        raise RuntimeError(f'Material connection failed: {source.get_class().get_name()}.{output} -> {target.get_class().get_name()}.{input_name}')

if not assets.does_asset_exist(BACKUP):
    if not assets.duplicate_asset(LEVEL, BACKUP):
        raise RuntimeError('Cannot create sanctuary checkpoint')
    if not assets.save_asset(BACKUP, only_if_is_dirty=False):
        raise RuntimeError('Cannot persist checkpoint')
backup_file = os.path.join(unreal.Paths.project_content_dir(), BACKUP.removeprefix('/Game/') + '.umap')
if not os.path.isfile(backup_file) or os.path.getsize(backup_file) == 0:
    raise RuntimeError('Checkpoint missing on disk')

texture_path = ROOT + '/T_SanctuarySlate'
if not assets.does_asset_exist(texture_path):
    task = unreal.AssetImportTask()
    task.filename = os.path.abspath(os.path.join(unreal.Paths.project_dir(), '../assets/generated/textures/sanctuary-slate-v1.png'))
    task.destination_path = ROOT
    task.destination_name = 'T_SanctuarySlate'
    task.automated = True
    task.save = True
    asset_tools.import_asset_tasks([task])
texture = assets.load_asset(texture_path)
if not texture:
    raise RuntimeError('Texture import failed')


def stone(name, tint, tile_cm=600.0):
    path = ROOT + '/' + name
    mat = assets.load_asset(path) if assets.does_asset_exist(path) else asset_tools.create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew())
    # Only this pass's owned candidate graphs are rebuilt; older materials stay intact.
    lib.delete_all_material_expressions(mat)
    # World-space triplanar colour maintains stone size on scaled floor and walls.
    pos = lib.create_material_expression(mat, unreal.MaterialExpressionWorldPosition)
    scale = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply)
    scale.set_editor_property('const_b', 1.0 / tile_cm)
    connect(pos, '', scale, 'A')
    samples = []
    for axes in ('rg', 'rb', 'gb'):
        mask = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask)
        for axis in 'rgba': mask.set_editor_property(axis, axis in axes)
        connect(scale, '', mask, '')
        sample = lib.create_material_expression(mat, unreal.MaterialExpressionTextureSample)
        sample.texture = texture
        connect(mask, '', sample, 'UVs')
        samples.append(sample)
    normal = lib.create_material_expression(mat, unreal.MaterialExpressionVertexNormalWS)
    absolute = lib.create_material_expression(mat, unreal.MaterialExpressionAbs)
    connect(normal, '', absolute, '')
    # Axis-aligned architecture: blend XY/XZ with Y, then YZ with X.
    output = samples[0]
    for sample, axis in ((samples[1], 'g'), (samples[2], 'r')):
        mask = lib.create_material_expression(mat, unreal.MaterialExpressionComponentMask)
        for a in 'rgba': mask.set_editor_property(a, a == axis)
        connect(absolute, '', mask, '')
        blend = lib.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate)
        connect(output, 'RGB' if output == samples[0] else '', blend, 'A')
        connect(sample, 'RGB', blend, 'B')
        connect(mask, '', blend, 'Alpha')
        output = blend
    colour = lib.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector)
    colour.constant = unreal.LinearColor(*tint, 1)
    mult = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply)
    connect(output, '', mult, 'A')
    connect(colour, '', mult, 'B')
    lib.connect_material_property(mult, '', unreal.MaterialProperty.MP_BASE_COLOR)
    rough = lib.create_material_expression(mat, unreal.MaterialExpressionConstant)
    rough.r = 0.88
    lib.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    lib.recompile_material(mat)
    if not assets.save_asset(path, only_if_is_dirty=False): raise RuntimeError('Material save failed')
    return mat


floor = stone('M_SanctuarySlate', (0.82, 0.92, 1.0))
ruin = stone('M_SanctuaryLimestone', (1.75, 1.65, 1.35), 450)
unreal.EditorLevelLibrary.load_level(LEVEL)
actors = unreal.EditorLevelLibrary.get_all_level_actors()
changed = 0
for actor in actors:
    for comp in actor.get_components_by_class(unreal.StaticMeshComponent):
        mesh = comp.static_mesh
        if not mesh: continue
        name = mesh.get_name().lower()
        mat = floor if actor.get_actor_label() == 'LW_ArenaFloor' else None
        if any(t in name for t in ('pillar', 'column', 'stone', 'wall', 'pedestal')): mat = ruin
        if mat:
            for index in range(comp.get_num_materials()): comp.set_material(index, mat)
            changed += 1

# Three landmarks frame the wells from their far side, leaving the inner combat
# rings and original routes open. Reuse existing authored architectural meshes.
pillar = assets.load_asset('/Game/LightWarrior/Meshes/Arena/SM_LW_TemplePillar')
if not pillar: raise RuntimeError('Missing authored pillar')
labels = {a.get_actor_label() for a in actors}
for sector, (x, y) in enumerate(((1450, 0), (-780, 1320), (-780, -1320)), 1):
    length = math.hypot(x, y)
    nx, ny = x / length, y / length
    for side in (-1, 1):
        label = f'LW_SanctuaryGate_{sector}_{side}'
        if label in labels: continue
        location = unreal.Vector(x + nx * 720 - ny * side * 380, y + ny * 720 + nx * side * 380, 0)
        actor = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.StaticMeshActor, location)
        actor.set_actor_label(label)
        comp = actor.static_mesh_component
        comp.set_static_mesh(pillar)
        # Imported meshes already use centimetres. Normalise from actual bounds.
        extent = pillar.get_bounds().box_extent
        actor.set_actor_scale3d(unreal.Vector(100 / max(1, extent.x * 2), 100 / max(1, extent.y * 2), (480 + sector * 70) / max(1, extent.z * 2)))
        comp.set_collision_profile_name('BlockAll')
        for index in range(comp.get_num_materials()): comp.set_material(index, ruin)

if not unreal.EditorLevelLibrary.save_current_level(): raise RuntimeError('Map save failed')
unreal.log(f'LW_SANCTUARY_LOOK_DONE components={changed} checkpoint={backup_file}')
