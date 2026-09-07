"""
Author Enhanced Input assets for Light Warrior:
  /Game/LightWarrior/Input/IA_Move        (Axis2D: X=right, Y=forward)
  /Game/LightWarrior/Input/IA_Look        (Axis2D: X=yaw, Y=pitch)
  /Game/LightWarrior/Input/IA_Dash        (bool)
  /Game/LightWarrior/Input/IA_LightStrike (bool)
  /Game/LightWarrior/Input/IA_Pause       (bool)
  /Game/LightWarrior/Input/IMC_LightWarrior (keyboard+mouse and gamepad mappings)

Mappings mirror the legacy DefaultInput.ini bindings exactly.

Run via:
  UnrealEditor-Cmd.exe <project.uproject> -ExecutePythonScript=<this_file> -unattended -nopause
"""

import unreal

PACKAGE_PATH = "/Game/LightWarrior/Input"


def ensure_asset(name, asset_class):
    path = f"{PACKAGE_PATH}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return unreal.EditorAssetLibrary.load_asset(path)
    # The InputEditor factories are not script-exposed, but both UInputAction
    # and UInputMappingContext are data assets.
    factory = unreal.DataAssetFactory()
    factory.set_editor_property("data_asset_class", asset_class.static_class())
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    asset = tools.create_asset(name, PACKAGE_PATH, None, factory)
    if asset is None:
        raise RuntimeError(f"Could not create {path}")
    return asset


def make_action(name, value_type):
    action = ensure_asset(name, unreal.InputAction)
    action.set_editor_property("value_type", value_type)
    unreal.EditorAssetLibrary.save_asset(f"{PACKAGE_PATH}/{name}")
    return action


def make_modifier(imc, modifier_class, **props):
    modifier = unreal.new_object(modifier_class, outer=imc)
    for key, value in props.items():
        modifier.set_editor_property(key, value)
    return modifier


def make_mapping(action, key_name, modifiers):
    key = unreal.Key()
    key.set_editor_property("key_name", key_name)
    mapping = unreal.EnhancedActionKeyMapping()
    mapping.set_editor_property("action", action)
    mapping.set_editor_property("key", key)
    mapping.set_editor_property("modifiers", modifiers)
    return mapping


def main():
    unreal.log("=== Building Enhanced Input assets ===")

    ia_move = make_action("IA_Move", unreal.InputActionValueType.AXIS2D)
    ia_look = make_action("IA_Look", unreal.InputActionValueType.AXIS2D)
    ia_dash = make_action("IA_Dash", unreal.InputActionValueType.BOOLEAN)
    ia_strike = make_action("IA_LightStrike", unreal.InputActionValueType.BOOLEAN)
    ia_pause = make_action("IA_Pause", unreal.InputActionValueType.BOOLEAN)
    # The pause key must also fire while the game is paused so it can unpause.
    ia_pause.set_editor_property("trigger_when_paused", True)
    unreal.EditorAssetLibrary.save_asset(f"{PACKAGE_PATH}/IA_Pause")

    imc = ensure_asset("IMC_LightWarrior", unreal.InputMappingContext)

    def swizzle():
        return make_modifier(imc, unreal.InputModifierSwizzleAxis)

    def negate(x=True, y=False, z=False):
        return make_modifier(imc, unreal.InputModifierNegate, x=x, y=y, z=z)

    def scalar(value):
        return make_modifier(imc, unreal.InputModifierScalar, scalar=unreal.Vector(value, value, value))

    def dead_zone():
        return make_modifier(imc, unreal.InputModifierDeadZone, lower_threshold=0.25)

    mappings = [
        # Move: WASD swizzled/negated onto the 2D axis, left stick direct.
        make_mapping(ia_move, "W", [swizzle()]),
        make_mapping(ia_move, "S", [negate(), swizzle()]),
        make_mapping(ia_move, "D", []),
        make_mapping(ia_move, "A", [negate()]),
        make_mapping(ia_move, "Gamepad_Left2D", [dead_zone()]),
        # Look: mouse Y inverted plus the legacy 0.07 sensitivity that the old
        # AxisConfig applied; right stick keeps its legacy dead zone.
        make_mapping(ia_look, "Mouse2D", [negate(x=False, y=True), scalar(0.07)]),
        make_mapping(ia_look, "Gamepad_RightX", [dead_zone()]),
        make_mapping(ia_look, "Gamepad_RightY", [dead_zone(), swizzle()]),
        # Dash
        make_mapping(ia_dash, "LeftShift", []),
        make_mapping(ia_dash, "Gamepad_FaceButton_Right", []),
        # Light Strike
        make_mapping(ia_strike, "SpaceBar", []),
        make_mapping(ia_strike, "LeftMouseButton", []),
        make_mapping(ia_strike, "Gamepad_FaceButton_Bottom", []),
        # Pause
        make_mapping(ia_pause, "Escape", []),
        make_mapping(ia_pause, "P", []),
        make_mapping(ia_pause, "Gamepad_Special_Right", []),
    ]

    # UE 5.7+ reads DefaultKeyMappings.Mappings at runtime; the top-level
    # "mappings" array is deprecated and ignored.
    mapping_data = unreal.InputMappingContextMappingData()
    mapping_data.set_editor_property("mappings", mappings)
    imc.set_editor_property("default_key_mappings", mapping_data)
    unreal.EditorAssetLibrary.save_asset(f"{PACKAGE_PATH}/IMC_LightWarrior")

    saved = unreal.EditorAssetLibrary.list_assets(PACKAGE_PATH)
    unreal.log(f"=== Enhanced Input assets saved: {len(saved)} in {PACKAGE_PATH} ===")
    for asset_path in saved:
        unreal.log(f"INPUT_ASSET {asset_path}")


main()
