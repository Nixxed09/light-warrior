"""Read-only motion audit. Open a generated source_rig.blend before running."""
import bpy
import json

arm = next(obj for obj in bpy.data.objects if obj.type == 'ARMATURE')
rows = []
for track in arm.animation_data.nla_tracks:
    track.is_solo = True
    samples = []
    for fraction in (0.0, 0.45, 0.55, 0.9):
        strip = track.strips[0]
        frame = round(strip.frame_start + fraction * (strip.frame_end - strip.frame_start))
        bpy.context.scene.frame_set(frame)
        samples.append({'frame': frame, 'upperarm_r_x': round(arm.pose.bones['upperarm_r'].rotation_euler.x, 4),
            'thigh_l_x': round(arm.pose.bones['thigh_l'].rotation_euler.x, 4)})
    rows.append({'take': track.name, 'samples': samples})
    track.is_solo = False
print('ANIMATION_MOTION_AUDIT=' + json.dumps(rows))
