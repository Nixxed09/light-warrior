"""
Add simple collision to imported arena obstacle meshes so they block pawns and
carve the navmesh. Run via:
  UnrealEditor-Cmd.exe <project.uproject> -ExecutePythonScript=<this_file> -unattended -nopause
"""

import unreal

MESHES = [
    "/Game/LightWarrior/Meshes/Arena/SM_LW_TemplePillar",
    "/Game/LightWarrior/Meshes/Arena/SM_LW_CorruptionCrystals",
    "/Game/LightWarrior/Meshes/Arena/SM_LW_TemplePedestal",
] + [f"/Game/LightWarrior/Meshes/Arena/SM_LW_ShadowSpike_{i:02d}" for i in range(24)] + [
    f"/Game/LightWarrior/Meshes/Arena/SM_LW_TempleColumn_{side}_{n}"
    for side in ("North", "South", "East", "West")
    for n in ("-1", "1")
]

subsystem = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
added = 0
for path in MESHES:
    if not unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.log_warning(f"COLLISION missing {path}")
        continue
    mesh = unreal.EditorAssetLibrary.load_asset(path)
    existing = subsystem.get_simple_collision_count(mesh)
    if existing > 0:
        unreal.log(f"COLLISION ok {path} shapes={existing}")
        continue
    count = subsystem.add_simple_collisions(mesh, unreal.ScriptCollisionShapeType.NDOP10_X)
    unreal.EditorAssetLibrary.save_asset(path)
    added += 1
    unreal.log(f"COLLISION added {path} shapes={count}")

unreal.log(f"COLLISION_DONE added={added}")
