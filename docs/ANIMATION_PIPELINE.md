# Animation Pipeline (pointer)

Latest owner-directed movement/look candidate: hero uses `CharactersKnight` and
`tools/anim-knight.config.json`; enemies still use `CharactersDimensionRepair`.
See [combat and movement recovery](COMBAT_RECOVERY.md). Pull the shared bevel-bake
fix as well as the dimension fix before regeneration. All prior folders remain.

September correction: current runtime uses `CharactersDimensionRepair`, generated
with `tools/anim-dimension-repair.config.json`. The original folders listed below
are historical and retained. Read [dimension repair](CHARACTER_DIMENSION_REPAIR.md)
before regeneration; pull the GamesOS full-box-dimension fix first.

Light Warrior's skeletal characters and animations are produced by the **GamesOS
Asset & Animation Pipeline Kit** — the canonical doc lives in the toolkit:

> `D:\TE-Code\ProductOS\GamesOS\toolkit\asset-pipeline\ANIMATION_PIPELINE.md`

That doc covers every step (exact scripts + commands), the config/spec schemas, the
scale doctrine, troubleshooting, and ends with the **HANDOFF section** listing this
game's skeleton names, AnimSequence names, and retarget notes for gameplay wiring.
Its **§6.1 capture postmortem** records the seven stacked failures behind the first
legible evidence shot (white-emission FBX default, static editor lights, fixed-exposure
lux band, stale camera coordinates, backdrop traps) — read it before writing any new
UE capture/evidence tooling for this game.

Light Warrior's inputs to that pipeline (this repo):

- Job config: `tools\anim-pipeline.config.json`
- Character specs: `tools\blender\characters\{hero,shadow_imp,berserker}.json`
- Outputs: `assets\generated\animations\<character>\` (FBX + previews + metadata)
- UAssets: `engine\Content\LightWarrior\Characters\{Hero,ShadowImp,Berserker}\`
- Reports: `logs\anim-import-report.json`, `logs\anim-bone-report.json`
- Evidence: `captures\animations\`

Re-run everything:

```powershell
D:\TE-Code\ProductOS\GamesOS\toolkit\asset-pipeline\scripts\run-anim-pipeline.ps1 `
  -Config D:\Phoenix\nix-code\games\light-warrior\tools\anim-pipeline.config.json
```

Static meshes: `docs\BLENDER_TO_UE5_PIPELINE.md` (original proven flow) — generalized
toolkit version at `toolkit\asset-pipeline\MESH_PIPELINE.md`.
