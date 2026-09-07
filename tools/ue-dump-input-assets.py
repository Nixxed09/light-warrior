"""Dump the Enhanced Input assets for verification."""
import unreal

imc = unreal.EditorAssetLibrary.load_asset("/Game/LightWarrior/Input/IMC_LightWarrior")
if imc is None:
    unreal.log("DUMP imc=MISSING")
else:
    mappings = imc.get_editor_property("mappings")
    unreal.log(f"DUMP imc_mappings={len(mappings)}")
    for m in mappings:
        action = m.get_editor_property("action")
        key = m.get_editor_property("key")
        mods = m.get_editor_property("modifiers")
        mod_names = ",".join(type(x).__name__ if x else "None" for x in mods)
        unreal.log(f"DUMP map action={action.get_name() if action else 'NONE'} key={key} mods=[{mod_names}]")

for name in ["IA_Move", "IA_Look", "IA_Dash", "IA_LightStrike", "IA_Pause"]:
    ia = unreal.EditorAssetLibrary.load_asset(f"/Game/LightWarrior/Input/{name}")
    if ia is None:
        unreal.log(f"DUMP {name}=MISSING")
    else:
        vt = ia.get_editor_property("value_type")
        cls = ia.get_class().get_name()
        unreal.log(f"DUMP {name} class={cls} value_type={vt}")
