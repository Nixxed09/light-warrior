# Light Warrior PIN

## Current Focus

Owner-authorized `gameplay.campaign_healing`: add two playable arena levels and
different-strength healing pickups. See `docs/CAMPAIGN_AND_HEALING.md`. This
supersedes the previous restriction on additional arenas; preserve controls,
the original authored map and personal save format.
Implemented candidate: three selectable arenas; +25/+60/+120 physical healing
supplies; nine native tests and shell travel checks pass; both new arenas reached
input-driven boss victories. Owner difficulty/fun review remains open.

September 8 owner packet: `asset.forged_blender`, see `docs/FORGED_BLENDER_PASS.md`.
Build actual Blender weapons and a stone reliquary, bake PBR textures, integrate
hand attachment/well visuals and inspect gameplay. Preserve mission and controls.
Implemented and builder-inspected: four models/16 maps, corrected inherited hand
scale, seven native tests and input-driven boss victory. Human art review pending;
character anatomy/animation, impact feedback and overall lighting remain open.

Latest owner-authorized packet: `gameplay.sanctuary_mission`, see
`docs/SANCTUARY_MISSION.md`. Improve the existing level's encounters, purpose,
boss fight and stone materials. This request supersedes the historical no-boss
restriction below; no engine migration or multi-temple campaign is authorized.
Preserve the fixed movement and mouse controls. Implemented candidate: six native
tests pass, textured gameplay inspected, full input-driven boss victory recorded.
Human fun/fairness, character art and new packaged build remain review gates.

Latest packet: `gameplay.playability_hud`, see `docs/PLAYABILITY_HUD_PASS.md`.
Owner requested play/optimization/HUD polish. Preserve straight movement and mouse
look; improve camera-relative navigation, readable contextual HUD, hold-to-chain
strikes and measured redundant-work cleanup. Human comfort remains a review gate.

Latest owner feedback: moving forward could spin/curve instead of going straight.
Camera/body rotation feedback is repaired with absolute camera-boom rotation;
mouse sensitivity and orbit input are preserved. See the straight-movement section
in `docs/COMBAT_RECOVERY.md` and the new open-loop input/native regressions.

Owner's latest direction: make gameplay rock, rethink movement and the overall look,
and preserve mouse-look controls. Active packet is now
`gameplay.combat_recovery`; see `docs/COMBAT_RECOVERY.md`. Repair actual enemy
pressure and establish buffered strikes, dodge and counterplay before more art
generation/content. Hero now uses the separate `CharactersKnight` candidate;
enemies retain `CharactersDimensionRepair`. The prior final-hero qualification
remains open, not cancelled. See `docs/COMBAT_RECOVERY.md` for the new quickstep,
combat timing and art-candidate rationale; old snapshots below are historical.

2026-09-07: execute the owner-approved GamesOS `QUALITY_RECOVERY_SPEC.md` (ProductOS master). First repair evidence integrity, then normal-input baseline, visual hierarchy, encounter feel, performance and reusable acceptance. Existing captures prove implemented systems; final visual quality and human comprehension remain unverified. `tools/test-ue-evidence.ps1` prevents scenario names/screenshots from manufacturing quality approvals.

Historical afternoon checkpoint (superseded by the evening packet above): spawn-blocking unit/collision defects fixed; repeated normal-control
victories now work in ~34 seconds. Initial camera/HUD/ground/VFX readability repairs
are captured in `quality-readable-vfx-20260907-143903.png`. The shared half-size-box
rig defect is now fixed and all three runtime characters use the separate
`CharactersDimensionRepair` assets; see `docs/CHARACTER_DIMENSION_REPAIR.md`.
Game source/assets are pushed to `Nixxed09/light-warrior` main. Next use
`QUALITY_CONTRACT.json` for animated-hero qualification. Failure/retry and human
quality gates remain open. Do not treat the historical completion prose below as
September acceptance, and do not rebuild the map to apply a targeted scene repair.

UE5 is the active production environment (Unreal Editor 5.8 at `D:\Games\UE_5.8`). The arena is now an authored map (`engine/Content/LightWarrior/Maps/L_LightWarrior_Arena.umap`, rebuildable via `tools/ue-build-arena-map.py`) set as GameDefaultMap/EditorStartupMap; the GameMode keeps only run-state and enemy/wave spawning. C++ compiles pass and the automated UE iteration loop (`tools/ue-loop.ps1`) passes all scenarios on the authored map, including the paced First Temple Run proof. The design hook is: `Bravery expands the light.`

Original SK_LW_* assets remain in `engine/Content/LightWarrior/Characters/` for comparison; runtime loads `CharactersKnight` for the hero and `CharactersDimensionRepair` for enemies. Long captures use the `LWCap.exe` binary copy to isolate them from unrelated editor cleanup.

The Vite/Three.js prototype remains in the repo as a legacy reference but is no longer the active build target.

## Asset Pipeline

Blender MCP → FBX → UE5 headless import is working. 6 asset packs (198 uassets) are imported. See `docs/BLENDER_TO_UE5_PIPELINE.md` for the repeatable process and `docs/ASSET_QUALITY_ROADMAP.md` for the quality improvement tiers.

## Next Task

All three phases delivered implementations and staged captures. The visual-slice and fresh-player tasks were reopened on 2026-09-07 because the historical evidence below does not establish their full acceptance criteria.

- Phase 1: authored arena map, automation subsystem, UMG title/pause/result shell, Enhanced Input, SaveGame persistence.
- Phase 2: skeletal hero/imp/berserker with animations, weapon-traced 3-hit combo with hit-stop, NavMesh AI pathfinding, Niagara VFX, `asset.material_quality_pass` with Lumen, `combat.light_strike`, `system.sacred_circle`, `playtest.first_10_seconds` (`captures/first-10-seconds.mp4`).
- Phase 3: music + ambience + SFX in session, Corruption Sovereign two-phase boss with enrage tell and shockwave (`captures/sovereign-phase2-proof.png`), settings menu with music/SFX/sensitivity sliders persisted to the save (`captures/settings-menu-proof.png`), `captures/vertical-slice.mp4` closing `quality.ue5_vertical_slice`, and a packaged Win64 build (`packaged/Windows/LightWarrior.exe`) completing a full run outside the editor (`captures/packaged-run-proof.png`). Packaging required `DirectoriesToAlwaysCook` in `DefaultGame.ini` because gameplay code loads audio/input/character/VFX assets by path.

Next: recorded manual playtests against the paced baseline to tune hesitation points, route readability, and pressure; then broader content (more temples/bosses) once playtests confirm the slice.

Both tasks should judge the build through the hook: safety, temptation, brave risk, power spike, and visible light expansion.

## Do Not Do Yet

- Do not add all four temples.
- Do not add bosses.
- Do not add progression before combat feel works.
- Do not mark UE5 tasks complete from the browser prototype.
