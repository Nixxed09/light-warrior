"""
Build the production arena map L_LightWarrior_Arena as authored level actors.

Mirrors the geometry previously spawned procedurally by
ALightWarriorGameMode::BootstrapPlayableArenaIfNeeded / SpawnFinalForecourtDressing,
keeping the exact world coordinates the automation routes depend on:
  Light Wells: (1450, 0), (-780, 1320), (-780, -1320)
  Thunder Hammer Temple: (0, 2200)
  Player start: (-420, 0, 140) facing +Y

Run via:
  UnrealEditor-Cmd.exe <project.uproject> -ExecutePythonScript=<this_file> -unattended -nopause
"""

import math
import unreal

LEVEL_PATH = "/Game/LightWarrior/Maps/L_LightWarrior_Arena"
MESH_ROOT = "/Game/LightWarrior/Meshes"

WELL_LOCATIONS = [
    (1450.0, 0.0, 0.0),
    (-780.0, 1320.0, 0.0),
    (-780.0, -1320.0, 0.0),
]
TEMPLE_LOCATION = (0.0, 2200.0, 0.0)


def vec(x, y, z):
    return unreal.Vector(x, y, z)


def rot(pitch=0.0, yaw=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


def load_mesh(path):
    mesh = unreal.EditorAssetLibrary.load_asset(path)
    if mesh is None:
        unreal.log_warning(f"Missing mesh: {path}")
    return mesh


def ensure_dark_floor_material():
    """Author M_LW_ArenaFloorDark so the arena base reads dark under the warm sun."""
    package_path = "/Game/LightWarrior/Materials"
    asset_path = f"{package_path}/M_LW_ArenaFloorDark"
    existing = unreal.EditorAssetLibrary.load_asset(asset_path)
    if existing:
        return existing

    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    material = asset_tools.create_asset(
        "M_LW_ArenaFloorDark", package_path, unreal.Material, unreal.MaterialFactoryNew()
    )
    if material is None:
        unreal.log_warning("Could not create M_LW_ArenaFloorDark")
        return None

    base_color = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionConstant3Vector, -400, 0
    )
    base_color.set_editor_property("constant", unreal.LinearColor(0.020, 0.024, 0.030, 1.0))
    unreal.MaterialEditingLibrary.connect_material_property(
        base_color, "", unreal.MaterialProperty.MP_BASE_COLOR
    )

    roughness = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionConstant, -400, 220
    )
    roughness.set_editor_property("r", 0.85)
    unreal.MaterialEditingLibrary.connect_material_property(
        roughness, "", unreal.MaterialProperty.MP_ROUGHNESS
    )

    unreal.MaterialEditingLibrary.recompile_material(material)
    unreal.EditorAssetLibrary.save_asset(asset_path)
    return material


def ensure_rune_pad_material():
    """Author M_LW_RunePadGlow: a calm cyan glow for the oversized rune pads."""
    package_path = "/Game/LightWarrior/Materials"
    asset_path = f"{package_path}/M_LW_RunePadGlow"
    existing = unreal.EditorAssetLibrary.load_asset(asset_path)
    if existing:
        return existing

    asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
    material = asset_tools.create_asset(
        "M_LW_RunePadGlow", package_path, unreal.Material, unreal.MaterialFactoryNew()
    )
    if material is None:
        unreal.log_warning("Could not create M_LW_RunePadGlow")
        return None

    base_color = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionConstant3Vector, -400, 0
    )
    base_color.set_editor_property("constant", unreal.LinearColor(0.005, 0.03, 0.04, 1.0))
    unreal.MaterialEditingLibrary.connect_material_property(
        base_color, "", unreal.MaterialProperty.MP_BASE_COLOR
    )

    emissive = unreal.MaterialEditingLibrary.create_material_expression(
        material, unreal.MaterialExpressionConstant3Vector, -400, 220
    )
    emissive.set_editor_property("constant", unreal.LinearColor(0.04, 0.28, 0.38, 1.0))
    unreal.MaterialEditingLibrary.connect_material_property(
        emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR
    )

    unreal.MaterialEditingLibrary.recompile_material(material)
    unreal.EditorAssetLibrary.save_asset(asset_path)
    return material


def apply_material_all_slots(actor, material):
    if not actor or not material:
        return
    comp = actor.static_mesh_component
    for slot in range(comp.get_num_materials()):
        comp.set_material(slot, material)


def spawn_class(cls, location, rotation=None, label=None):
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(
        cls, vec(*location), rotation or rot()
    )
    if actor and label:
        actor.set_actor_label(label)
    return actor


def spawn_mesh(mesh, location, rotation=None, scale=(1.0, 1.0, 1.0), label=None,
               cast_shadow=True, collision=True):
    if mesh is None:
        return None
    actor = spawn_class(unreal.StaticMeshActor, location, rotation, label)
    if not actor:
        return None
    comp = actor.static_mesh_component
    comp.set_static_mesh(mesh)
    if not cast_shadow:
        comp.set_editor_property("cast_shadow", False)
    if not collision:
        comp.set_collision_profile_name('NoCollision')
        comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    # Generated FBX meshes are already centimetres on import. Legacy placement
    # constants were authored for metre-sized imports; do not multiply by 100 twice.
    if mesh.get_path_name().startswith('/Game/LightWarrior/Meshes/'):
        scale = tuple(value / 100.0 for value in scale)
    if label == 'LW_ArenaFloor':
        scale = (8.0, 8.0, 1.0)
    actor.set_actor_scale3d(vec(*scale))
    return actor


def spawn_point_light(location, color, intensity, radius, label):
    light = spawn_class(unreal.PointLight, location, None, label)
    if light:
        comp = light.point_light_component
        comp.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        comp.set_editor_property("intensity", intensity)
        comp.set_editor_property("light_color", color)
        comp.set_editor_property("attenuation_radius", radius)
    return light


def spawn_text(location, rotation, text, color, world_size, label):
    actor = spawn_class(unreal.TextRenderActor, location, rotation, label)
    if actor:
        comp = actor.get_component_by_class(unreal.TextRenderComponent)
        if comp:
            comp.set_editor_property("horizontal_alignment", unreal.HorizTextAligment.EHTA_CENTER)
            comp.set_text(text)
            comp.set_editor_property("text_render_color", color)
            comp.set_editor_property("world_size", world_size)
    return actor


def build_environment():
    # Warm key sun
    sun = spawn_class(unreal.DirectionalLight, (-1400.0, -900.0, 1800.0),
                      rot(pitch=-48.0, yaw=-35.0), "LW_Sun")
    if sun:
        light = sun.light_component
        light.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        light.set_editor_property("intensity", 9.5)
        light.set_editor_property("light_color", unreal.Color(255, 219, 158, 255))

    sky = spawn_class(unreal.SkyLight, (0.0, 0.0, 900.0), None, "LW_SkyLight")
    if sky:
        light = sky.light_component
        light.set_editor_property("mobility", unreal.ComponentMobility.MOVABLE)
        light.set_editor_property("intensity", 1.75)
        light.set_editor_property("light_color", unreal.Color(148, 184, 255, 255))

    fog = spawn_class(unreal.ExponentialHeightFog, (0.0, 0.0, 0.0), None, "LW_AetherFog")
    if fog:
        comp = fog.component
        comp.set_editor_property("fog_density", 0.012)
        comp.set_editor_property("fog_height_falloff", 0.18)
        comp.set_editor_property("fog_max_opacity", 0.62)
        # STYLE_GUIDE palette: deep violet / midnight blue ambience.
        comp.set_editor_property("fog_inscattering_luminance",
                                 unreal.LinearColor(0.11, 0.09, 0.24, 1.0))

    # Manual exposure locked to zero brightness renders black in -game here;
    # use the same bloom + fixed-bias grade the asset showcase level proved out.
    pp = spawn_class(unreal.PostProcessVolume, (0.0, 0.0, 0.0), None, "LW_Exposure")
    if pp:
        pp.set_editor_property("unbound", True)
        pp.set_editor_property("priority", 10.0)
        pp.set_editor_property("blend_weight", 1.0)
        settings = pp.settings
        settings.set_editor_property("override_bloom_intensity", True)
        settings.set_editor_property("bloom_intensity", 1.2)
        settings.set_editor_property("override_bloom_threshold", True)
        settings.set_editor_property("bloom_threshold", 0.8)
        settings.set_editor_property("override_auto_exposure_bias", True)
        settings.set_editor_property("auto_exposure_bias", -0.5)


def build_floors():
    floor = load_mesh(f"{MESH_ROOT}/Arena/SM_LW_ArenaStone_Base")
    floor_actor = spawn_mesh(floor, (0.0, 0.0, -60.0), scale=(185.0, 185.0, 185.0),
                             label="LW_ArenaFloor")
    dark = ensure_dark_floor_material()
    if floor_actor and dark:
        comp = floor_actor.static_mesh_component
        for slot in range(comp.get_num_materials()):
            comp.set_material(slot, dark)

    corruption = load_mesh(f"{MESH_ROOT}/Arena/SM_LW_CorruptionFloor")
    spawn_mesh(corruption, (0.0, 0.0, -54.0), scale=(150.0, 150.0, 150.0),
               label="LW_CorruptionOuterFloor")


def build_start_area():
    pad = load_mesh(f"{MESH_ROOT}/Arena/SM_LW_SacredCircle_Gold")
    pad_actor = spawn_mesh(pad, (-420.0, 0.0, -51.0), scale=(34.0, 34.0, 34.0),
                           label="LW_StartRunePad", cast_shadow=False, collision=False)
    apply_material_all_slots(pad_actor, ensure_rune_pad_material())

    ring = load_mesh(f"{MESH_ROOT}/Arena/SM_LW_InnerRing_4m")
    rune = load_mesh(f"{MESH_ROOT}/VFX/SM_SacredCircle_RuneNode_0")
    shard = load_mesh(f"{MESH_ROOT}/Pickups/SM_LW_LightShard")

    steps = [
        ((-210.0, -105.0, 0.0), "MOVE", unreal.Color(102, 245, 255, 255), 1),
        ((130.0, 70.0, 0.0), "DASH", unreal.Color(179, 235, 255, 255), 2),
        ((510.0, -75.0, 0.0), "STRIKE", unreal.Color(255, 199, 56, 255), 3),
    ]
    for (x, y, z), text, color, index in steps:
        spawn_mesh(ring, (x, y, z - 47.0), scale=(7.5, 7.5, 7.5),
                   label=f"LW_StartTutorialRing_{index:02d}", cast_shadow=False, collision=False)
        spawn_mesh(rune, (x, y, z - 18.0), rot(yaw=index * 36.0), scale=(3.0, 3.0, 3.0),
                   label=f"LW_StartTutorialRune_{index:02d}", cast_shadow=False, collision=False)
        spawn_mesh(shard, (x, y, z + 24.0), rot(yaw=index * 24.0), scale=(1.8, 1.8, 1.8),
                   label=f"LW_StartTutorialIcon_{index:02d}", cast_shadow=False, collision=False)
        spawn_text((x, y - 36.0, z + 68.0), rot(pitch=62.0), text, color, 26.0,
                   f"LW_StartTutorialLabel_{index:02d}")
        light_color = unreal.Color(color.r, color.g, color.b, 255)
        spawn_point_light((x, y, z + 160.0), light_color, 520.0, 260.0,
                          f"LW_StartTutorialLight_{index:02d}")


def build_well_routes():
    shard = load_mesh(f"{MESH_ROOT}/Pickups/SM_LW_LightShard")
    well_pad = load_mesh(f"{MESH_ROOT}/Arena/SM_LW_InnerRing_8m")
    route_rune = load_mesh(f"{MESH_ROOT}/Arena/SM_LW_InnerRing_4m")

    shard_index = 1
    for path_index, (x, y, z) in enumerate(WELL_LOCATIONS):
        # Gold seam path from arena center toward the well
        seam = load_mesh(f"{MESH_ROOT}/Arena/SM_LW_GoldSeam_{path_index % 8:02d}")
        length = math.hypot(x, y)
        yaw = math.degrees(math.atan2(y, x))
        midpoint = (x * 0.5, y * 0.5, -52.0)
        spawn_mesh(seam, midpoint, rot(yaw=yaw),
                   scale=(max(8.0, length / 74.0), 4.2, 4.2),
                   label=f"LW_LightPath_{path_index + 1:02d}", cast_shadow=False, collision=False)
        spawn_point_light((midpoint[0], midpoint[1], 190.0),
                          unreal.Color(97, 240, 255, 255), 760.0, 520.0,
                          f"LW_AetherPathLight_{path_index + 1:02d}")

        # Well pad + the Light Well gameplay actor
        well_pad_actor = spawn_mesh(well_pad, (x, y, z - 49.0), scale=(34.0, 34.0, 34.0),
                                    label=f"LW_LightWellRunePad_{path_index + 1:02d}",
                                    cast_shadow=False, collision=False)
        apply_material_all_slots(well_pad_actor, ensure_rune_pad_material())
        spawn_class(unreal.LightWell, (x, y, z), None,
                    f"LW_LightWell_{path_index + 1:02d}")

        # Route rune ring and two shard pickups along the approach
        toward = unreal.Vector(-x, -y, 0.0)
        toward.normalize()
        tangent = unreal.Vector(-toward.y, toward.x, 0.0)
        rune_loc = (x + toward.x * 785.0, y + toward.y * 785.0, z - 48.0)
        spawn_mesh(route_rune, rune_loc,
                   rot(yaw=math.degrees(math.atan2(toward.y, toward.x))),
                   scale=(18.0, 18.0, 18.0),
                   label=f"LW_LightWellRouteRune_{path_index + 1:02d}", cast_shadow=False,
                   collision=False)
        for distance, side in ((360.0, 160.0), (640.0, -180.0)):
            loc = (
                x + toward.x * distance + tangent.x * side,
                y + toward.y * distance + tangent.y * side,
                z + 70.0,
            )
            spawn_class(unreal.LightShardPickup, loc, None,
                        f"LW_WellRouteShard_{shard_index:02d}")
            shard_index += 1


def build_temple():
    spawn_class(unreal.ThunderHammerTemple, TEMPLE_LOCATION, None, "LW_ThunderHammerTemple")

    # Route shards toward the temple
    spawn_class(unreal.LightShardPickup, (-180.0, 1240.0, 70.0), None, "LW_TempleRouteShard_01")
    spawn_class(unreal.LightShardPickup, (180.0, 1640.0, 70.0), None, "LW_TempleRouteShard_02")

    # Final forecourt dressing centered temple + (0, -660)
    fx, fy, fz = TEMPLE_LOCATION[0], TEMPLE_LOCATION[1] - 660.0, TEMPLE_LOCATION[2]
    ring = load_mesh(f"{MESH_ROOT}/Arena/SM_LW_InnerRing_8m")
    ring_offsets = [
        ((0.0, 0.0, -47.0), (40.0, 40.0, 40.0)),
        ((-420.0, 220.0, -46.0), (24.0, 24.0, 24.0)),
        ((420.0, 220.0, -46.0), (24.0, 24.0, 24.0)),
        ((0.0, -420.0, -46.0), (24.0, 24.0, 24.0)),
    ]
    for index, ((ox, oy, oz), scale) in enumerate(ring_offsets):
        spawn_mesh(ring, (fx + ox, fy + oy, fz + oz), rot(yaw=index * 22.5), scale=scale,
                   label=f"LW_FinalForecourtRune_{index:02d}", cast_shadow=False, collision=False)

    crystal = load_mesh(f"{MESH_ROOT}/Arena/SM_LW_CorruptionCrystals")
    crystal_offsets = [
        (-780.0, -260.0, -34.0),
        (780.0, -260.0, -34.0),
        (-620.0, 460.0, -34.0),
        (620.0, 460.0, -34.0),
    ]
    for index, (ox, oy, oz) in enumerate(crystal_offsets):
        size = 82.0 + index * 8.0
        spawn_mesh(crystal, (fx + ox, fy + oy, fz + oz), rot(yaw=35.0 + index * 76.0),
                   scale=(size, size, size),
                   label=f"LW_FinalForecourtCrystal_{index:02d}", cast_shadow=False,
                   collision=False)

    for index in range(8):
        spike = load_mesh(f"{MESH_ROOT}/Arena/SM_LW_ShadowSpike_{12 + index:02d}")
        angle = (2.0 * math.pi * index) / 8.0
        loc = (fx + math.cos(angle) * 900.0, fy + math.sin(angle) * 620.0, fz - 22.0)
        spawn_mesh(spike, loc, rot(yaw=math.degrees(angle) + 90.0), scale=(58.0, 58.0, 58.0),
                   label=f"LW_FinalForecourtSpike_{index:02d}", cast_shadow=False, collision=False)

    spawn_point_light((fx, fy, fz + 220.0), unreal.Color(235, 56, 255, 255), 3100.0, 720.0,
                      "LW_FinalForecourtPressureBeacon")


def build_boundary():
    crystal = load_mesh(f"{MESH_ROOT}/Arena/SM_LW_CorruptionCrystals")
    if crystal:
        for index in range(8):
            angle = (2.0 * math.pi * index) / 8.0 + 0.4
            loc = (math.cos(angle) * 3200.0, math.sin(angle) * 3200.0, 0.0)
            size = 128.0 + index * 14.0
            spawn_mesh(crystal, loc, rot(yaw=math.degrees(angle)), scale=(size, size, size),
                       label=f"LW_CorruptionCrystal_{index:02d}")

    for index in range(24):
        spike = load_mesh(f"{MESH_ROOT}/Arena/SM_LW_ShadowSpike_{index:02d}")
        if spike is None:
            continue
        angle = (2.0 * math.pi * index) / 24.0
        radius = 2850.0 + ((index % 3) * 145.0)
        loc = (math.cos(angle) * radius, math.sin(angle) * radius, -18.0)
        spawn_mesh(spike, loc, rot(yaw=math.degrees(angle) + 90.0), scale=(96.0, 96.0, 96.0),
                   label=f"LW_ShadowBoundarySpike_{index:02d}")

    pillar = load_mesh(f"{MESH_ROOT}/Arena/SM_LW_TemplePillar")
    pillar_offsets = [
        (700.0, -200.0, 0.0),
        (700.0, 200.0, 0.0),
        (-350.0, 700.0, 0.0),
        (-350.0, -700.0, 0.0),
    ]
    for index, loc in enumerate(pillar_offsets):
        spawn_mesh(pillar, loc, scale=(70.0, 70.0, 70.0),
                   label=f"LW_TemplePillar_{index:02d}")


def main():
    unreal.log("=== Building L_LightWarrior_Arena ===")
    unreal.EditorLevelLibrary.new_level(LEVEL_PATH)

    build_environment()
    build_floors()

    spawn_class(unreal.SacredCircle, (0.0, 0.0, 0.0), None, "LW_SacredCircle")
    spawn_class(unreal.PlayerStart, (-420.0, 0.0, 140.0), rot(yaw=90.0), "LW_PlayerStart")

    build_start_area()
    build_well_routes()
    build_temple()
    build_boundary()

    unreal.EditorLevelLibrary.save_current_level()
    unreal.log("=== L_LightWarrior_Arena saved ===")


main()
