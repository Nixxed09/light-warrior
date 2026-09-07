"""
Author the two parameterized tint masters that runtime MIDs use instead of the
/Engine debug materials:
  /Game/LightWarrior/Materials/M_LW_EmissiveTint  (BaseColor + EmissiveColor params)
  /Game/LightWarrior/Materials/M_LW_SolidTint     (BaseColor param)

Run via:
  UnrealEditor-Cmd.exe <project.uproject> -ExecutePythonScript=<this_file> -unattended -nopause
"""

import unreal

PACKAGE_PATH = "/Game/LightWarrior/Materials"


def make_tint_material(name, emissive):
    path = f"{PACKAGE_PATH}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.log(f"TINT ok {path}")
        return

    tools = unreal.AssetToolsHelpers.get_asset_tools()
    material = tools.create_asset(name, PACKAGE_PATH, unreal.Material, unreal.MaterialFactoryNew())
    if material is None:
        raise RuntimeError(f"Could not create {path}")

    lib = unreal.MaterialEditingLibrary

    base = lib.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -420, 0)
    base.set_editor_property("parameter_name", "BaseColor")
    base.set_editor_property("default_value", unreal.LinearColor(0.5, 0.5, 0.5, 1.0))
    lib.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)

    rough = lib.create_material_expression(material, unreal.MaterialExpressionConstant, -420, 240)
    rough.set_editor_property("r", 0.55 if emissive else 0.8)
    lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    if emissive:
        emis = lib.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -420, 420)
        emis.set_editor_property("parameter_name", "EmissiveColor")
        emis.set_editor_property("default_value", unreal.LinearColor(0.4, 0.4, 0.4, 1.0))
        lib.connect_material_property(emis, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)

    lib.recompile_material(material)
    unreal.EditorAssetLibrary.save_asset(path)
    unreal.log(f"TINT created {path}")


make_tint_material("M_LW_EmissiveTint", emissive=True)
make_tint_material("M_LW_SolidTint", emissive=False)
unreal.log("TINT_DONE")
