"""Build two owned arena variants, preserving the original Sanctuary byte-for-byte.

Run with UnrealEditor-Cmd <uproject> -ExecutePythonScript=<this file> -unattended.
Reruns update only these two candidate maps and their LW_Campaign_* dressing.
Well positions match LightWarriorCampaign.h; no new shared materials or imports.
"""
import hashlib
import math
import os
import unreal

ROOT = '/Game/LightWarrior/Maps/L_LightWarrior_'
SOURCE = ROOT + 'Arena'
OLD_WELLS = [(1450, 0), (-780, 1320), (-780, -1320)]
ARENAS = {
    'AshenCauseway': [(1800, -350), (-1600, 950), (-1000, -1600)],
    'CrownBastion': [(1850, 850), (-1750, 950), (0, -2000)],
}
assets = unreal.EditorAssetLibrary
levels = unreal.EditorLevelLibrary


def source_hash():
    filename = os.path.join(unreal.Paths.project_content_dir(), 'LightWarrior/Maps/L_LightWarrior_Arena.umap')
    with open(filename, 'rb') as stream:
        return hashlib.sha256(stream.read()).hexdigest()


def move_xy(actor, x, y):
    old = actor.get_actor_location()
    actor.set_actor_location(unreal.Vector(x, y, old.z), False, False)


def architecture(label, mesh, material, x, y, width, depth, height, yaw=0):
    bounds = mesh.get_bounds()
    extent = bounds.box_extent
    scale = unreal.Vector(width / (2 * extent.x), depth / (2 * extent.y), height / (2 * extent.z))
    # Set the bottom on the existing floor, regardless of the asset's pivot.
    z = -48 - (bounds.origin.z - extent.z) * scale.z
    actor = levels.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x, y, z), unreal.Rotator(yaw=yaw))
    actor.set_actor_label('LW_Campaign_' + label)
    comp = actor.static_mesh_component
    comp.set_static_mesh(mesh)
    actor.set_actor_scale3d(scale)
    comp.set_collision_profile_name('BlockAll')
    for slot in range(comp.get_num_materials()):
        comp.set_material(slot, material)


def build(name, wells):
    target = ROOT + name
    if not assets.does_asset_exist(target):
        if not assets.duplicate_asset(SOURCE, target):
            raise RuntimeError('Cannot duplicate arena: ' + target)
        if not assets.save_asset(target, only_if_is_dirty=False):
            raise RuntimeError('Cannot save new arena: ' + target)
    if not levels.load_level(target):
        raise RuntimeError('Cannot load ' + target)
    actors = {a.get_actor_label(): a for a in levels.get_all_level_actors()}
    for label, actor in actors.items():
        if label.startswith('LW_Campaign_'):
            levels.destroy_actor(actor)
    # Absolute positions (not accumulated offsets) make the build idempotent.
    for i, (x, y) in enumerate(wells, 1):
        for prefix in ('LW_LightWell_', 'LW_LightWellRunePad_'):
            actor = actors.get(f'{prefix}{i:02d}')
            if not actor:
                raise RuntimeError(f'Missing objective actor {prefix}{i:02d}')
            move_xy(actor, x, y)
        length = math.hypot(x, y)
        nx, ny = x / length, y / length
        for prefix, distance in (('LW_LightWellRouteRune_', 785),):
            actor = actors.get(f'{prefix}{i:02d}')
            if actor:
                move_xy(actor, x - nx * distance, y - ny * distance)
        seam = actors.get(f'LW_LightPath_{i:02d}')
        if seam:
            move_xy(seam, x * .5, y * .5)
            seam.set_actor_rotation(unreal.Rotator(yaw=math.degrees(math.atan2(y, x))), False)
            scale = seam.get_actor_scale3d()
            # Original authored seam used length/7400 along local X.
            scale.x = max(8, length / 74) / 100
            seam.set_actor_scale3d(scale)
        lamp = actors.get(f'LW_AetherPathLight_{i:02d}')
        if lamp:
            move_xy(lamp, x * .5, y * .5)
        for j, (distance, side) in enumerate(((360, 160), (640, -180)), (i - 1) * 2 + 1):
            shard = actors.get(f'LW_WellRouteShard_{j:02d}')
            if shard:
                move_xy(shard, x - nx * distance + ny * side, y - ny * distance - nx * side)
        for side in (-1, 1):
            gate = actors.get(f'LW_SanctuaryGate_{i}_{side}')
            if gate:
                move_xy(gate, x + nx * 600 - ny * side * 380, y + ny * 600 + nx * side * 380)
    cube = assets.load_asset('/Engine/BasicShapes/Cube')
    pillar = assets.load_asset('/Game/LightWarrior/Meshes/Arena/SM_LW_TemplePillar')
    stone = assets.load_asset('/Game/LightWarrior/Materials/Sanctuary/M_SanctuaryLimestone')
    if not all((cube, pillar, stone)):
        raise RuntimeError('Missing existing architectural assets')
    if name == 'AshenCauseway':
        # Broken corridor cover: 9m-wide center, 7m breaks for dodging/flanking.
        for side in (-1, 1):
            for index, y in enumerate((-1150, 150)):
                architecture(f'CausewayWall_{side}_{index}', cube, stone, side * 650, y, 90, 600, 180)
                for end in (-1, 1):
                    architecture(f'CausewayPier_{side}_{index}_{end}', pillar, stone, side * 650, y + end * 320, 115, 115, 310)
        # Side routes stay open to the relocated shrines; no dead-end room.
    else:
        # Broad central boss approach with defensive cover on both flanks.
        for side in (-1, 1):
            for index, y in enumerate((-1100, 0, 1250)):
                architecture(f'BastionPillar_{side}_{index}', pillar, stone, side * 1150, y, 160, 160, 420)
            architecture(f'BastionWing_{side}', cube, stone, side * 1600, -900, 550, 95, 200, side * 20)
        architecture('SouthernThresholdLeft', pillar, stone, -470, -2450, 120, 120, 500)
        architecture('SouthernThresholdRight', pillar, stone, 470, -2450, 120, 120, 500)
    sun = actors.get('LW_Sun')
    if sun:
        sun.light_component.set_editor_property('light_color', unreal.Color(255, 208, 166, 255) if name == 'AshenCauseway' else unreal.Color(235, 226, 205, 255))
    if not levels.save_current_level():
        raise RuntimeError('Save failed: ' + target)
    actual_wells = [a for a in levels.get_all_level_actors() if isinstance(a, unreal.LightWell)]
    if len(actual_wells) != 3:
        raise RuntimeError('Arena must have exactly three objectives')
    for actor in actual_wells:
        unreal.log(f'LW_CAMPAIGN_OBJECTIVE map={name} actor={actor.get_actor_label()} position={actor.get_actor_location()}')
    unreal.log(f'LW_CAMPAIGN_MAP_SAVED map={target} wells=3')


before = source_hash()
for arena, well_positions in ARENAS.items():
    build(arena, well_positions)
if source_hash() != before:
    raise RuntimeError('Original arena unexpectedly changed')
unreal.log(f'LW_CAMPAIGN_BUILD_DONE maps=2 original_sha256={before}')
