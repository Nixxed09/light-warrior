# Style Guide

## Identity Sentence

September 2026 recovery constraint: imported centimetre-scale meshes must not be
scaled by another 100. Keep glyphs non-solid, real architecture collidable, the
hero readable against matte blue-grey stone, and bloom restrained. The revised
HUD reserves the centre for combat and shows purification only when active.
This is readability repair, not final art approval. The procedural skeletal hero
remains a blockout pending comparison with the existing detailed concept and
qualification of an animated production mesh. The September dimension repair fixes
half-size box parts at full-size bone spacing; active `CharactersDimensionRepair`
assets are connected blockouts, not approved final characters. See
`docs/CHARACTER_DIMENSION_REPAIR.md` for actual captures and remaining review work.

A heroic light-vs-dark arena where sacred gold light pushes back living violet shadow through brave movement and explosive weapon moments.

## Theme Pack Alignment

Primary GamesOS theme pack:

```text
D:\TE-Code\ProductOS\GamesOS\theme-packs\ai-schism-luminous-guardian
```

Light Warrior translates that pack's luminous guardian versus dark influence premise into physical arena combat. The hero is the human agency piece: bravery is not a line of lore, it is the player leaving safety, claiming sacred technology, and expanding reclaimed ground.

Secondary supports:

- `egyptian-resonance-temples` for sacred temple architecture, resonance, stone, gold, and ritual audio.
- `tartaria-unveiled` for restored nodes, functional geometry, and dormant structures lighting back up.

Use `THEME_ALIGNMENT.md` before adding characters, levels, weapons, enemies, or major mechanics.

## Hook Expression

```text
Bravery expands the light.
```

The style must make the hook readable before UI text explains it. The player should see a safe golden circle, a dangerous violet outside, a tempting temple beyond the boundary, and a visible burst of reclaimed ground after a brave success.

## Reference Mix

- Proven reference: Hades arena readability.
- Better direction: third-person heroic light territory with clearer safety/risk language.
- New signature: weapon temples outside the safe circle.

## Shape Language

- Primary silhouettes: strong warrior profile, circular sacred ground, angular shadow enemies, monumental temples.
- Repeated forms: rings, rays, fractured shadow spikes, temple arches.
- Forbidden forms: muddy realism, horror gore, noisy particle walls.
- Hook rule: safe space is round and warm; danger is jagged and violet; brave rewards radiate outward from the player.

## Color Language

- World palette: deep violets, midnight blue, warm gold, pale stone.
- Character palette: white/gold/blue hero accents.
- UI palette: clean dark panels with gold highlights.
- Reward/highlight color: radiant gold.
- Danger/error color: violet-black corruption with red edge only for damage.
- Hook contrast: temple rewards may share gold with the circle, but their glow must sit beyond the boundary so the risk reads instantly.

## Character Direction

September movement/look candidate (owner requested a rethink): luminous knight in
ancient ruins. Ivory armour with rounded/bevelled transitions, narrow warm-brass
trim, dark teal cloth and a closed helmet replace the exposed box-face/toy-blue
look. Gold emission is for readable eyes/relic power, not every armour plate.
Environment candidate: worn blue-grey stone, darker charcoal obstruction faces,
quiet metallic seams; restrained local lights, warm sanctuary and violet threat.
Generate the hero into a separate candidate folder, inspect before import, and
retain previous assets. This is a new visual candidate, not final art approval.

Movement candidate: grounded 600cm/s run, brisk acceleration and stops, 200ms
direction-committed quickstep with a 160ms enemy-hit evade window. Running animation
rate follows actual travel speed. Keep mouse-look sensitivity/mappings untouched.

- Player/avatar: readable heroic warrior with glowing weapon silhouette.
- Main creatures/NPCs: none in first playable.
- Enemy or obstacle language: shadow bodies with bright attack tells.
- Expression rules: enemies telegraph before attacks; hero glows stronger near power.
- Animation personality: brave, fast, snappy, weighty on impact.

## World Direction

Campaign/healing candidate: two new arena maps reuse the established slate,
limestone and forged assets. Ashen Causeway uses broken corridor walls; Crown
Bastion uses paired defensive pillars and wider flanking routes. Healing crystals
use small green +25, medium teal +60 and large gold +120 silhouettes plus numeric
labels so colour is not the only cue. Restrained glow, no blocking pickup collision.

September 8 forged-art candidate: replace missing hand weapons and oversized well
ornaments with purpose-built Blender meshes. Tapered diamond-section steel sword,
wrapped leather grips, restrained aged-brass fittings; a compact forged war hammer
and a segmented limestone reliquary with a recessed bowl and metal crystal cradle.
Use bevelled/chipped edges, distinct metal/leather/stone roughness and baked normal
detail, not emissive colour as a substitute for surface construction. Model in
metres, export checked centimetre bounds and grip-origin weapons. Preserve all
previous assets, gameplay collision, input mappings and mission rules. Blender
renders are source-art evidence only; inspect actual in-game attachments and scale.

September sanctuary mission candidate: fine-grained worn slate paving, narrow
recessed joints and restrained limestone architecture. Use an original generated
base-colour stone tile at a consistent world scale, not a giant stretched image.
Keep combat ground low contrast; structural silhouettes and gold route seams
carry navigation. Preserve the authored map in a new pre-sanctuary checkpoint.
Boss tells must show the complete damage footprint; boss health belongs in HUD.
Boss readability repair: reuse the existing repaired Berserker skeleton/animations
at 1.45x visual scale for the Sovereign. Hide the disconnected legacy assembly,
retain it for reference, and label this rig reuse a candidate, not bespoke final art.

- Biomes/locations: sacred arena, corrupted temple, light wells.
- Prop language: ancient stone, gold inlays, shadow cracks.
- Scale rules: temples are landmarks visible across arena.
- Materials/textures: luminous magic, worn stone, smoky shadow.

## UI And HUD Skin

September playability pass: use legible 12-18px-equivalent text at 720p, consistent
dark/slate cards and ivory/gold/teal accents. Health and safe/shadow state top-left;
one short objective card top-right; camera-relative direction separate from body
facing. Quickstep readiness and hold-strike controls bottom-left; restoring the
occupied well and earned-counter window appear only when relevant. Leave the
middle clear and let the real title/pause/results UI own non-playing states.
Use native Canvas geometry/text, not new raster assets. Verify at 720p and 1080p.

- HUD tone: minimal heroic combat HUD.
- Icon style: gold glyphs on dark clean shapes.
- Button/panel treatment: readable, controller-friendly, low clutter.
- Feedback states: light charge, temple active, danger outside circle.
- Hook HUD rule: any prompt or meter must support the safety-risk-reward read; do not add UI that makes the circle feel like a generic health aura.
- Current UE HUD: dark translucent status panel, top-center node objective, Light/Courage resource pills, active well progress, hammer timer, sparse center reticle, and bottom control strip.
- HUD priority order: objective, health, well progress, run timer, active power, resources. Anything lower waits for UMG polish.

## Audio Identity

- Music mood: heroic percussion, choir, bright synth/magic layers.
- Primary interaction sounds: dash shimmer, light strike, shadow burst.
- Creature/character sounds: shadow snarls and dissolves.
- UI sounds: clean temple chimes.
- Ambient bed: sacred hum under shadow pressure.

## Motion And Feel

- Movement adjectives: brave, crisp, sweeping, powerful.
- Camera personality: cinematic but readable.
- Hit/collect/place feedback: strong hit stop, light burst, circle pulse.
- Particle/juice rules: readable arcs and bursts, no opaque clouds over enemies.
- Circle expansion rule: the expansion must be a visible radial event within one second of a brave combat or temple success.

## Asset Prompt Rules

- Prompt ingredients: heroic fantasy, sacred gold light, violet living darkness, readable silhouette, UE5 arena.
- Negative prompt rules: gore, grimdark mud, over-detailed armor, unreadable VFX.
- Resolution/import requirements: UE5-ready scale and materials.
- Naming convention: `category.object.variant_state`.

## Evidence

- Screenshot/video references: pending.
- Approved assets: none yet.
- Rejected directions: flat canvas shooter, generic medieval arena.

## 2026-07-02 Material & Lighting Pass (UE5, playable-game goal Phase 2.5)

- Runtime tinting parents to authored `M_LW_EmissiveTint` / `M_LW_SolidTint` (BaseColor + EmissiveColor parameters); no /Engine debug materials remain at runtime.
- Arena floor: authored `M_LW_ArenaFloorDark` (near-black blue-gray, roughness 0.85) so gold guide seams and character accents carry the readability.
- Oversized rune pads: `M_LW_RunePadGlow` (calm cyan emissive) instead of blinding imported gold.
- Skeletal hero/imp/berserker keep their imported `M_LW_*` character materials from the animation pipeline.
- Lumen GI + reflections enabled project-wide (`r.DynamicGlobalIlluminationMethod=1`, `r.ReflectionMethod=1`, mesh distance fields on); light bounce from gold seams and beacons now grounds the palette.
- Lighting: warm gold sun (255,219,158), midnight-blue skylight, deep-violet exponential fog (0.11,0.09,0.24) matching "deep violets, midnight blue, warm gold, pale stone".
- Evidence: `captures/material-quality-pass.png`.
