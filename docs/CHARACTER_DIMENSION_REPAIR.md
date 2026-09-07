# Character dimension repair — 2026-09-07

Status: geometry defect repaired and input-driven win regression verified.
**Not final-art, animation-feel or human-playtest approval.**

## What was wrong

GamesOS `rig_lib.build_part` created `primitive_cube_add(size=1.0)`, then scaled
by `(sx/2, sy/2, sz/2)`. Specs describe full dimensions, not half-extents. Thus the
hero's 38cm torso was 19cm wide while the skeleton/joint spacing stayed full-size.
The whole-character height gate passed despite the visibly separated body parts.

The shared generator now uses `(sx, sy, sz)`. Blender regressions cover three box
sizes and mirrored placement/bone assignment; both tests pass. The wrapper runs
these before its rig stage. Export unit settings have not changed.

## Active assets and evidence

| Character | New runtime directory | Imported height |
|---|---|---|
| Hero | `/Game/LightWarrior/CharactersDimensionRepair/Hero` | 173.0cm |
| Shadow imp | `/Game/LightWarrior/CharactersDimensionRepair/ShadowImp` | 102.6cm |
| Berserker | `/Game/LightWarrior/CharactersDimensionRepair/Berserker` | 172.4cm |

All three imported with zero errors/warnings in `logs/anim-import-report.json`.
Source FBX/Blender/previews/metadata: `assets/generated/animations-dimension-repair/`.
C++ runtime references and `DirectoriesToAlwaysCook` now include the new content.
The original `Characters` and `assets/generated/animations` remain available.
Old manifest capture arrays describe those historical assets; this document is the
current dimension-repair review, not a retroactive approval of the old captures.

Actual gameplay entry, builder-inspected:

![Connected body parts in gameplay](../captures/ue-loop/character-dimensions-fixed-20260907-145847.png)

Normal-input regression `character-dimensions-normal-20260907-145932` ended in
victory with three wells, distance 13871.7cm and health 200. The report has stable
source hashes and a fresh build; movement/attack use ordinary device events.
This verifies the win route, not failure/retry, menu, persistence or fun.

Read-only `tools/blender/audit-animation-motion.py` sampled separate NLA takes:
idle, run, strike and dash have differing keyed bone rotations. That is only a
motion sanity check. Gameplay-distance attack/dash silhouettes, weapon contact,
foot sliding and detailed-concept comparison still need explicit visual review.
The coherent blockout is visibly better connected but still primitive; bright
architecture and material/lighting balance remain below the target.

## Reproduce on another computer

Pull both `Nixxed09/light-warrior` main and the GamesOS recovery changes from
`Traviseric/ProductOS`. Update machine-specific tool/project paths in
`tools/anim-dimension-repair.config.json`; the checked-in UAssets can be built
without regeneration. Do not use an old GamesOS generator.

For regeneration, choose fresh output/content directories, run the shared
`run-anim-pipeline.ps1 -Config <config> -Stage rig`, inspect previews, then import
with shared `ue_import_skeletal.py` using `ANIM_PIPELINE_CONFIG=<absolute config>`.
The wrapper's import stage purges configured character folders; avoid it against
existing authored content. Switch explicit runtime paths only after inspection.

Build and verify from the game root:

```powershell
.\tools\test-ue-evidence.ps1
.\tools\ue-loop.ps1 -Name character-entry -Scenario first-playable -ShotDelaySeconds 6
.\tools\ue-loop.ps1 -Name character-normal -Scenario normal-input -ShotDelaySeconds 40
```

## Level checkpoint correction

The earlier `BeforeQualityUnits` asset was duplicated in memory but never saved.
It is **not** a recoverable exact pre-repair level. The repaired level was committed
in `bf810d6`; the updated repair script now explicitly saves and verifies a nonempty
`L_LightWarrior_Arena_BeforeUnitRepairCheckpoint.umap` before mutation. Its first
245600-byte checkpoint is the already-repaired level. The rerun changed zero tagged
placements. Do not label this checkpoint as the original arena.
