"""Repair the existing arena, not regenerate it. Imported meshes are centimetres.

Legacy placements scaled metre-authored values by another 100; generic collision
was also enabled on non-solid floor glyphs. Keep real obstacles collidable.
A persisted checkpoint and actor tags protect future edits and make repair idempotent.
The checkpoint records the level at first execution of this version, not necessarily
the original pre-repair level (the earlier backup was never saved to disk).
"""
import os
import unreal

LEVEL = '/Game/LightWarrior/Maps/L_LightWarrior_Arena'
BACKUP = LEVEL + '_BeforeUnitRepairCheckpoint'
TAG = 'GamesOS_CentimetrePlacement_v1'
if not unreal.EditorAssetLibrary.does_asset_exist(BACKUP):
    if not unreal.EditorAssetLibrary.duplicate_asset(LEVEL, BACKUP):
        raise RuntimeError('Could not back up arena; no edits made')
if not unreal.EditorAssetLibrary.save_asset(BACKUP, only_if_is_dirty=False):
    raise RuntimeError('Could not persist arena checkpoint; no edits made')
backup_file = os.path.join(unreal.Paths.project_content_dir(), BACKUP.removeprefix('/Game/') + '.umap')
if not os.path.isfile(backup_file) or os.path.getsize(backup_file) == 0:
    raise RuntimeError(f'Arena checkpoint missing on disk; no edits made: {backup_file}')
unreal.log(f'LW_UNITS_CHECKPOINT_SAVED path={backup_file} bytes={os.path.getsize(backup_file)}')
unreal.EditorLevelLibrary.load_level(LEVEL)
changed = 0
for actor in unreal.EditorLevelLibrary.get_all_level_actors():
    native_scales = {
        'LightWell': {'WellMesh': 0.34, 'RestorationRingMesh': 0.42},
        'ThunderHammerTemple': {'TempleMesh': 0.54, 'TemplePillarMesh': 0.50, 'TempleRingMesh': 0.50},
    }.get(actor.get_class().get_name(), {})
    for comp in actor.get_components_by_class(unreal.StaticMeshComponent) if native_scales else []:
        name = comp.get_name()
        size = native_scales.get(name)
        if name.startswith('TempleColumn_'):
            size = 0.38
        elif name.startswith('TempleRingSegment_'):
            size = 0.48
        if size is not None:
            old = comp.get_relative_transform().scale3d
            comp.set_relative_scale3d(unreal.Vector(size, size, size))
            unreal.log(f'LW_NATIVE_UNITS {actor.get_actor_label()} {name} old={old} size={size}')
    if not isinstance(actor, unreal.StaticMeshActor):
        continue
    label = actor.get_actor_label()
    comp = actor.static_mesh_component
    mesh = comp.static_mesh
    if not label.startswith('LW_') or not mesh or not mesh.get_path_name().startswith('/Game/LightWarrior/Meshes/'):
        continue
    tags = list(actor.tags)
    decorative = any(token in label for token in ('Rune', 'Tutorial', 'FinalForecourt'))
    if decorative:
        # Persist the profile as well as the flag; BlockAll can restore the flag
        # when a saved level reconstructs its component on the next launch.
        comp.set_collision_profile_name('NoCollision')
        comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    if TAG in [str(tag) for tag in tags]:
        continue
    old = actor.get_actor_scale3d()
    new = unreal.Vector(old.x / 100.0, old.y / 100.0, old.z / 100.0)
    if label == 'LW_ArenaFloor':
        new = unreal.Vector(8.0, 8.0, 1.0)  # 192m ground; keep world edge outside this node.
    actor.set_actor_scale3d(new)
    if decorative:
        comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    tags.append(unreal.Name(TAG))
    actor.set_editor_property('tags', tags)
    unreal.log(f'LW_UNITS_FIXED {label} old={old} new={new} decorative={decorative}')
    changed += 1
unreal.EditorLevelLibrary.save_current_level()
unreal.log(f'LW_UNITS_DONE changed={changed} backup={BACKUP}')
