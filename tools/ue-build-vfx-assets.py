"""
Create the game's Niagara systems by duplicating the Niagara plugin's system
templates. Gameplay code spawns these instead of scaling static meshes.

Run via:
  UnrealEditor-Cmd.exe <project.uproject> -ExecutePythonScript=<this_file> -unattended -nopause
"""

import unreal

VFX = [
    ("/Niagara/DefaultAssets/Templates/Systems/RadialBurst", "/Game/LightWarrior/VFX/NS_LW_Strike"),
    ("/Niagara/DefaultAssets/Templates/Systems/DirectionalBurst", "/Game/LightWarrior/VFX/NS_LW_DeathBurst"),
    ("/Niagara/DefaultAssets/Templates/Systems/RadialBurst", "/Game/LightWarrior/VFX/NS_LW_CircleExpansion"),
    ("/Niagara/DefaultAssets/Templates/Systems/FountainLightweight", "/Game/LightWarrior/VFX/NS_LW_WellBeacon"),
    ("/Niagara/DefaultAssets/Templates/Systems/DirectionalBurst", "/Game/LightWarrior/VFX/NS_LW_TempleActivation"),
    ("/Niagara/DefaultAssets/Templates/Systems/RadialBurst", "/Game/LightWarrior/VFX/NS_LW_WellBurst"),
]

created = 0
for source, dest in VFX:
    if unreal.EditorAssetLibrary.does_asset_exist(dest):
        unreal.log(f"VFX ok {dest}")
        continue
    if not unreal.EditorAssetLibrary.does_asset_exist(source):
        unreal.log_warning(f"VFX missing-template {source}")
        continue
    result = unreal.EditorAssetLibrary.duplicate_asset(source, dest)
    if result:
        unreal.EditorAssetLibrary.save_asset(dest)
        created += 1
        unreal.log(f"VFX created {dest}")
    else:
        unreal.log_warning(f"VFX failed {dest}")

unreal.log(f"VFX_DONE created={created}")
