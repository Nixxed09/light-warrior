# Combat recovery: make the first fight worth replaying

## Follow-up: straight movement, not spiraling

Owner playtest found that holding a direction could rotate the character/camera
into circles. The camera boom inherited actor yaw while movement used the boom's
world yaw, creating positive feedback when the body turned (including strike
assist). The goal-steering route bot could compensate, so a win did not expose it.

The boom now uses absolute rotation. It follows the character's position, takes
the authored spawn heading once, and then only mouse orbit changes its heading.
Mouse sensitivity, pitch limits, mappings, camera distance and position lag are
unchanged. W/S stay camera-forward/back; A/D stay camera-left/right even as the
body turns to travel. Combat facing no longer steers the camera.

Regression: `LightWarrior.Combat.CameraRelativeMovementDoesNotSpiral` spawns the
production character and checks held-forward direction across body headings and
after an orbit change. `-CombatProbe straight` sends diagonal then W-only device
events without camera correction/navigation steering, measuring camera drift and
actual travel. This is a focused movement check, not a full-run or human approval.

Live check `straight-movement-recheck-20260907-201345` passed with 921.9cm travel,
228 input samples and 0.000-degree camera drift. The preceding attempt recorded
mouse-look events and failed at 0.781 degrees; retained as a rejected test attempt.
Final capture after the native test-world setup correction:
`straight-movement-final-20260907-201550`, 911.1cm, 230 samples, 0.000-degree drift.
All four native combat/movement tests pass in `straight-movement-native-tests-fixed.log`.

Owner direction (2026-09-07): prioritize gameplay now. This supersedes the prior
read-only hero-qualification packet; final art qualification remains open.

## This batch

1. Repair pursuit stopping outside attack range and missed windups never ending.
2. Make telegraph footprint match the attack, resolve misses into recovery, and
   prevent ordinary strikes through solid architecture.
3. Give light strike a real rhythm: 100/120/200ms contact delays and
   320/360/560ms recovery; one 180ms buffered input, not unlimited click-speed DPS.
4. Let quickstep cancel an uncommitted strike and evade enemy attacks for its first
   160ms (200ms travel, vulnerable final 40ms). Keep darkness/fall damage separate. Enemy hits get 450ms grace
   so a crowd cannot stack a health bar's worth of damage in one frame.
5. Reward a dash that actually avoids an incoming enemy hit with a two-second
   counter opportunity: next strike deals 1.5x damage; a successful counter heals
   6 health and expands light more. No reward for merely pressing dash.
6. Expose dash readiness and the counter window in the existing sparse HUD.

Keep the existing arena layout, input mappings, save format and enemy
roster. Preserve old character assets beside the new knight candidate. No new bosses, temples, currencies or progression. Tuning is a candidate,
not proof of fun. Use actual hits/misses and player feedback to adjust it.

## Owner's movement and look rethink

Mouse look was explicitly called good: `Turn`, `LookUp`, sensitivity, camera input
bindings and saved settings stay unchanged. Locomotion now runs at 600cm/s with
4200cm/s² acceleration/braking. The directional quickstep uses ordinary character
movement/collision and a 1800→1000cm/s speed curve over 200ms, roughly 2.8m in clear
space, then clamps back to running speed. It no longer launches the character into
a low-friction slide. Cooldown is 700ms. The first contact window of a strike slows
translation and holds facing; run animation rate follows actual travel speed.

Visual candidate: rounded ivory armour, tapered limbs, dark teal cloth, closed
helmet/visor, quiet brass details. Generated with the same shared rig tool and
existing skeleton into `CharactersKnight`, old assets retained. Import height
171.3cm, five animation sequences, no import errors. Geometry bevels were previously
lost at the object-join stage; the shared tool now bakes each part's bevel before
skinning/joining and tests that every new vertex is weighted.

`tools/ue-knight-look.py` creates separate stone/metal/cloth materials, persists a
real `BeforeKnightLook` arena checkpoint, and changes materials/light only, not
layout/collision. The first noisy-floor/dark-hero candidate was rejected. Refinement
uses low-contrast ground, a shadowless fill light and less local light spill; well
pedestals stay stone while rings/beacons communicate state.

The later dark-hero captures exposed an import integration failure, not just a
lighting choice: new materials lacked Unreal's skeletal-mesh usage flag, so game
rendering substituted the default material. The look script now explicitly enables
skeletal usage, recompiles and persists each hero material, and forces the mesh's
material assignments to disk. Inspect actual runtime warnings as well as previews.

The normal-input probe now suppresses automatic failure reload so it captures the
first outcome, rather than resetting its clock and accidentally reporting a later
retry. This lifecycle override is limited to automation; normal player result/retry
flow is unchanged and still needs a dedicated real-shell regression.

## Verification contract

- Native UE tests exercise the same range/attack-timing helpers used by live combat.
- `normal-input -CombatProbe passive`: no controls, natural pressure only. Must
  observe enemy approaches and actual damage; it is not a human session.
- `normal-input -CombatProbe route`: unchanged route strategy provides a regression
  comparison. It may now fail legitimately; do not bypass fights to force a win.
- `normal-input -CombatProbe dodge`: same objectives plus observed-tell dash events.
  No teleport, health adjustment, direct damage, forced activation or enemy kills.
- Inspect gameplay screenshots, native test logs and capture source hashes.
- Human readability, feel and desire to replay remain unverified until playtested.

Run capture probes from the game root with `tools/ue-loop.ps1`; the `CombatProbe`
option defaults to `route` and only affects the separate normal-input observer.
Production gameplay does not read that option. Automation persistence stays disabled.

## Still next

Verify failure/retry through the real shell, tune encounter pressure without unfair
hits, review attack/dash motion from the player camera, then test with a fresh player.
Detailed hero art, architecture lighting and full performance/package qualification
remain separate open tasks. One enjoyable, legible arena comes before more content.

## Verified candidate checkpoint

![Actual gameplay entry with corrected skeletal materials](../captures/ue-loop/knight-materials-corrected-20260907-195409.png)

- Fresh-build `knight-verified-dodge-20260907-195528`: victory, three wells,
  15845.0cm travel, 5231 input samples, health 189.1. Nine quicksteps, three
  earned dodge windows, two landed counters. Clear-space steps were about 2.8m;
  two obstructed/combat steps were shorter. No injected damage/kills/objectives.
- [Run log](../captures/ue-loop/knight-verified-dodge-20260907-195528.log) and
  [classified evidence](../captures/ue-loop/knight-verified-dodge-20260907-195528-evidence.json).
  Zero actionable errors; three remaining engine/navigation warnings. Missing
  skeletal-usage/default-material warnings are gone. Boot is the only passed
  quality gate; art/feel/performance/full normal play/human validation stay unknown.
- Current runtime-input SHA-256:
  `46e7a4f3c696f541fa2ae11097630c6b16e17e738521876382781ba1d3c8c7f5`.
  Captures name base revision `d231583` because they preceded this commit; their
  input hashes include the new source/config/content/tools. Preserve that history.
- Earlier `knight-passive-failure-20260907-194022` demonstrates natural defeat:
  21 enemy damage events, health zero, no input. It predates material refinements,
  so its distinct source hash must not be presented as the final visual build.
- Three native combat/movement tests and three Blender geometry tests passed.
  Evidence classification regression passed. Fresh packaging/performance and a
  human movement/art review remain outstanding.
