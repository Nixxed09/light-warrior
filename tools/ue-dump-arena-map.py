"""Dump actor placement in L_LightWarrior_Arena for verification."""
import unreal

unreal.EditorLevelLibrary.load_level("/Game/LightWarrior/Maps/L_LightWarrior_Arena")
actors = unreal.EditorLevelLibrary.get_all_level_actors()
unreal.log(f"DUMP_TOTAL_ACTORS={len(actors)}")
for actor in actors:
    label = actor.get_actor_label()
    loc = actor.get_actor_location()
    scale = actor.get_actor_scale3d()
    cls = actor.get_class().get_name()
    unreal.log(f"DUMP {label} cls={cls} loc=({loc.x:.0f},{loc.y:.0f},{loc.z:.0f}) scale=({scale.x:.1f},{scale.y:.1f},{scale.z:.1f})")
    comp = actor.get_component_by_class(unreal.LightComponentBase)
    if comp:
        mobility = comp.get_editor_property("mobility")
        unreal.log(f"DUMP-LIGHT {label} mobility={mobility}")
    smc = actor.get_component_by_class(unreal.StaticMeshComponent)
    if smc:
        mesh = smc.get_editor_property("static_mesh")
        unreal.log(f"DUMP-MESH {label} mesh={mesh.get_name() if mesh else 'NONE'}")
        if mesh:
            bounds = mesh.get_bounding_box()
            unreal.log(f"DUMP-BOUNDS {label} actor={actor.get_name()} min={bounds.min} max={bounds.max} collision={smc.get_collision_enabled()}")
