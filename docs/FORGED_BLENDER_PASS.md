# Forged Blender art pass — September 8, 2026

Owner request: put real work into Blender and make the game look more realistic.

## Ordered implementation

1. Author a tapered, fullered sword and compact war hammer with proper grip pivots,
   steel striking surfaces, brass fittings and wrapped leather handles.
2. Author a limestone well reliquary: segmented, chipped masonry, carved mouldings,
   recessed basin and a restrained metal cradle around a smaller crystal.
3. Bake base colour, roughness and tangent-space normals from Blender materials;
   keep editable `.blend`, FBX, material maps, measurements and preview renders.
4. Import into a new UE folder. Attach weapons to the animated right hand and swap
   sword/hammer with the existing power state. Replace only well visuals, preserving
   actor locations, purification rules and collision.
5. Inspect source renders and actual gameplay. Build, run combat regressions and
   input-driven mission capture. Commit and push the evidence and reproducible tools.

## Acceptance and boundaries

Weapons must be physically present at rest and during attacks, with sensible scale
and no root-floating assemblies. The well must read as constructed stone and metal,
not an enormous glowing polyhedron. Textures must be present in UE, not only Blender.
No changes to mouse mappings, movement, damage rules, saves or authored arena layout.
Retain earlier assets. A source render does not establish game quality or human fun.

This is a focused art pass, not a photorealistic-game claim. Hero/enemy anatomy,
animation, weapon-to-hit timing, hit/hurt feedback, sound and camera/input complaints
remain separate work unless explicitly recorded as implemented and verified below.

## Results

Implemented as a builder-inspected candidate; not final human-approved art.

| Asset | Size | Triangles | Maps |
|---|---|---|---|
| Forged sword | 1.245m total length | 9,044 | 1K base colour, roughness, metallic, normal |
| Forged hammer | 0.988m total height | 13,092 | 1K, same four channels |
| Stone reliquary | 2.256m wide, 1.172m high | 29,056 | 2K, same four channels |
| Reliquary crystal | 0.45m high | 524 | 512px, same four channels |

Source: `assets/generated/forged-v1/<asset>/source.blend`, with packed textures,
editable mesh and retained procedural material node templates; FBX, maps, preview
and metadata alongside. Original project-authored geometry, not downloaded art.
Each game mesh uses one baked material. No LOD/performance approval is claimed.

### What the in-game review caught

- The first import was 100 times too small. The importer now checks centimetre
  bounds and updates persisted FBX settings on reimport, not just the new ImportUI.
- The existing hero skeleton carries a 100x hand-bone scale. Correctly sized meshes
  therefore became huge/off-screen when attached normally. The new component
  inherits animated position/rotation but uses absolute world scale; its 6cm palm
  offset is converted through the actual bone scale. Native tests check actual
  world scale and hand distance, not just FBX bounds.
- The initial screenshot with a missing sword is retained as rejected evidence:
  `forged-first-look-20260908-101103.png`. The next screenshot shows the sword held
  at the right hand: `forged-attachment-look-20260908-101601.png`.
- The sword is visible at rest and the earned hammer is visible during a real boss
  windup in `forged-mission-20260908-101652-boss-tell.png`. Metal remains quite dark
  in the arena's hard lighting; source-studio highlights are not game lighting.
- Close well inspection: `forged-well-detail-20260908-101908.png` (1920x1080).
  This is the existing **scripted well fixture**, with player relocation, not
  normal-input evidence. It shows the stepped stone base, recessed bowl, brass
  cradle and small state-coloured crystal. The actor/collision radius is unchanged.
- Source review repaired uncapped cradle ends and an intersecting bowl course.
  Triangulation now happens before baking; export includes the matching tangents.
  The sword still reports a near-zero tangent warning on 24 of 27,132 loops at tiny
  blade-bevel junctions. This is a known cleanup item, not a warning-free art claim.
- Reimport initially asserted when deleting material expressions rooted by native
  CDO references. The importer now updates its own existing nodes in place.

### Reproduce

Close this project's game/editor before rebuilding or importing (other projects
need not be closed). Run Blender 4.5 with `--background --python-exit-code 1
--python tools/blender/build_forged_assets.py`. Then run UE's editor commandlet
with this `.uproject`, `-ExecutePythonScript=<repo>/tools/ue-import-forged.py`,
`-unattended -nopause -nosplash`. Inspect `LW_FORGED_IMPORT_DONE assets=4 maps=16`.
The importer only writes `/Game/LightWarrior/ForgedV1`; it never saves the map.

Build with `tools/ue-build.ps1`. Native suite: `Automation RunTests
LightWarrior.Combat`; the new `ForgedWeaponAttachment` test joins six existing
combat/movement tests. The input mission uses `tools/ue-loop.ps1 -Name forged-check
-Scenario normal-input -CombatProbe dodge -ShotDelaySeconds 75`. The bot uses actual
WASD/strike/dodge events but isolates gameplay entry/persistence; it is not a human
playtest and does not establish menu/retry or difficulty acceptance.

### Still needed for the realistic-game target

Final verification: `forged-final-mission-20260908-102039` records a natural
victory after about 57.5 seconds of input, 170 health, 129.79m travel and 4,892
movement samples. The observed phase-two frame has the earned hammer in hand.
Runtime-input SHA-256 `f4d596ff59aef374b66730ce042a48f2df684efdc43646c36278ac3bd268328b`
matches before/after capture and the final working tree. Seven native tests passed
again in `logs/forged-native-release.log`; evidence regression tests pass.
Import evidence: `logs/forged-import-triangulated.log`. The final constructor-order
fix removes the introduced missing-skeleton attachment warning. Other engine
startup/shutdown warnings are retained, not suppressed or called warning-free.

Hero and enemies remain primitive rigged candidates. Their anatomy, articulated
armour, hand poses and attack/hurt animation need a dedicated character pass.
Metal readability, overlapping combat rings, broad wall/floor repetition, hit/hurt
sounds and camera/input complaints remain open. The new weapon is visual; the
existing attack traces/timing are preserved, not newly bound to blade-tip sweeps.
No new packaged executable, hardware performance result or human fun claim.
