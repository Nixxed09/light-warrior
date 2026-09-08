# Sanctuary reclamation mission

Owner requested better levels, escalating enemies, bosses, purpose and textures.
This explicitly authorizes a focused content pass beyond the earlier feel-only
restriction. Preserve straight movement, mouse look, saves and original assets.

Implementation order:

1. Three well encounters escalate in defenders and restoration commitment.
2. Claim the hammer, defeat the Corruption Sovereign and its guard to reclaim the
   sanctuary. Waiting out a timer must never award victory with enemies alive.
3. Give the boss a readable health/phase bar, fully telegraphed second-phase slam,
   recovery openings and resistance to trivial knockback stun-lock.
4. Apply world-scale worn stone and a coherent route/forecourt material treatment
   to the existing level; preserve layouts and a real on-disk checkpoint.
5. Compile, native regressions, normal-input route/dodge runs and actual screenshots.
   Record failures and remaining art/feel gaps honestly, then sync to GamesOS.

## Original texture prompt

Built-in imagegen, use case stylized-concept, project-bound tileable game texture:
Square seamless base-colour texture of worn blue-grey slate sanctuary paving.
Orthographic top-down, fills entire image, large irregular rectangular fitted
flagstones, narrow recessed joints, subtly chipped edges, fine mineral grain and
sparse hairline cracks. Restrained cool slate with slight warm grey variation.
High-quality realistic material detail but quiet low-contrast gameplay ground.
Flat diffuse illumination; no directional lighting, cast shadows, perspective,
vignette, wet reflections, moss, objects, text, symbols, borders or watermark.
Edges must tile seamlessly in both directions. One colour texture, not a collage
or material preview sphere. Desired square 2048px.

Saved source: `assets/generated/textures/sanctuary-slate-v1.png`.
Built-in imagegen output copied into the repository. Imported as
`Materials/Sanctuary/T_SanctuarySlate`; world-space triplanar colour on floor and
architecture, 6m paving tile / 4.5m architectural tile, roughness 0.88. This is a
colour-texture pass, not a complete scanned normal/height/roughness material set.

## Implemented candidate

- Dawn Court, Ash Court and Spire Court are named on the compass. Their far-side
  pillar pairs frame the three existing wells without blocking the inner routes.
- In order of first engagement, encounters draw 3 / 4 / 5 defenders; the third
  includes two heavy berserkers. Restoration takes 5.5 / 7 / 8.5 seconds of clear
  occupation. Living enemies inside the well halt progress; dying enemies do not.
- Hammer power lasts 30 seconds. The finale begins with the Sovereign, two imps
  and a berserker; two additional imps arrive once at phase two.
- Sovereign has 1100 health, knockback/flinch resistance, 65% incoming damage
  during windup, and 125% incoming damage during recovery. Phase one: 3.15m slam,
  1.22s tell, 2s recovery. Phase two: 4.3m slam, 1.05s tell, 1.65s recovery.
  One occlusion-tested damage event owns both phases; removed hidden extra hit.
- Boss HUD shows health, phase, incoming slam and exposed window. Mission brief
  and victory copy explain what reclaiming the sanctuary accomplishes.
- Final-wave timeout is defeat, never automatic victory with defenders alive;
  failed boss spawning also cannot award victory. Overall run limit is 4 minutes.
- Repeated defeat no longer restarts the hero's death animation every tick.

## Verification and corrections

Initial non-dodging route failed naturally at the second well (one restored,
health 0, 32.75m travelled). It also exposed the old input bot standing facing
away from defenders. The bot now approaches a contested well's nearest defender
through real WASD input; no actor rotation/teleport/damage/objective bypasses.

Initial texture import saved a broken ComponentMask graph. Actual screenshot
inspection rejected it. Fixed native pin names and added checked connections;
fresh `sanctuary-texture-combat-20260907-213406` shows the actual paving/ruins and
readable HUD. No material compile failures in that fresh game log.

`sanctuary-dodge-20260907-212942` was canceled after its console entered Windows
selection mode and suspended startup. It correctly records failed capture, not
success. Captures now launch the real editor without an interactive log console;
the renamed launcher was relaunching the real editor anyway.

`sanctuary-full-dodge-20260907-213514` reached natural victory after roughly
59 seconds, all three wells, 142.53m travelled, 5109 movement samples and 170 health.
Phase two and its reinforcements occurred in the actual fight. This automated
player reads exact attack timing; its success is not a novice-difficulty verdict.

## Remaining quality gates / next order

1. Owner playtest: can you identify a contested well, read a slam, dodge, and find
   the recovery opening without coaching? Tune crowd pressure from that feedback.
2. Production-quality enemy/hero animation and modelling. Boss-frame inspection
   rejected the old floating-part Sovereign assembly. Runtime now reuses the
   repaired Berserker rig/animations at 1.45x visual scale; original parts remain.
   These are still procedural character candidates, not final bespoke boss art.
3. Replace oversized beacon geometry and further differentiate the three courts
   with qualified architecture/terrain, then a genuinely different second mission.
4. Matched busy-fight profiling and a fresh packaged build. Neither is established
   by this editor gameplay pass; no new FPS claim or commercial-art approval.

Input-driven checks disable persistence and bypass title entry/automatic retry.
Real title, failure/retry, settings/save flow and fresh-human fun remain separate.

Open-loop straight probe `sanctuary-straight-final-20260907-213928` passed with
0.000 camera drift and 917.7cm travel. Final boss captures are triggered by an
observed phase-two windup (`*-boss-tell.png`), not by staging its health or pose.
Final six-test result: `logs/sanctuary-boss-rig-native-tests.log`, after the boss
rig change. `sanctuary-boss-rig-final-20260907-214356` built current source and
reached victory with 200 health, 131.91m travel and 5127 movement samples. Its
`-boss-tell.png` is an observed phase-two windup at 40.7% boss health, 4.3m radius.
Builder inspection confirms a coherent animated body instead of disconnected
parts and readable boss HUD; overlapping pink tells / hammer emission still
need art-direction restraint. No independent visual approval is inferred.
