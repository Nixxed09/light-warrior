# Playtest Notes

## Three-arena/healing candidate - September 8

See `docs/CAMPAIGN_AND_HEALING.md`. Ashen Causeway and Crown Bastion both complete
through real movement/attacks/dodges, without forced objectives or damage results.
Heals collect through actual overlap and clamp to missing health. Full/dead health,
three strengths, invalid amounts and double collection pass native regressions.
720p arena picker and next/final result screens are readable; 1080p Ashen movement
shows the sword and teal supply clearly. New walls/pillars change routes; close
architecture can still occupy the foreground. Existing oversize enemy labels,
primitive character art and busy boss effects remain visual issues, not approved.
Shell travel is separately tested with staged win/fail states, not passed off as
a player-earned result. Owner should try both new maps and judge whether additional
defenders plus finite supplies feel tense, fair and worth replaying.

## Sanctuary encounters and boss candidate

See `docs/SANCTUARY_MISSION.md`. Initial static non-dodging bot lost at well two;
updated defender-approach/dodge bot completed all three encounters and the two-phase
boss in about 59 seconds with 170 health. Real input events, not forced kills.
Paving and worn architecture inspected in actual gameplay after rejecting/fixing
a failed material graph. This remains one improved arena mission, not a campaign;
human challenge/fun and final character art are not approved by these bot checks.

## Playability/HUD follow-up

Owner requested play, optimization and overall gameplay/HUD improvement.
Baseline input-driven run reached victory but exposed tiny HUD type and redundant
result text. Inspection found body-relative objective arrows and global-max rather
than occupied-well progress. Replaced with scalable native HUD corner cards,
contextual feedback and camera-relative bearings; added hold-to-chain strikes.
`hud-polish-play-20260907-205107` reached victory, 14521.5cm travel, 2950 input
samples, health 189.8. These are bot observations, not a human feel verdict.
See `docs/PLAYABILITY_HUD_PASS.md` for measurements and remaining limits.

## Owner follow-up: cannot move straight

Owner reported spinning while trying to move forward in the launched build.
Root cause: camera yaw inherited character turning, feeding back into camera-relative
movement. Camera rotation is now independent; mouse look tuning is unchanged.
Added an open-loop diagonal-then-forward probe because the objective route bot can
compensate for steering defects that are immediately frustrating to a human.
Owner recheck of the rebuilt game remains needed.

`straight-movement-recheck-20260907-201345`: passed, 921.9cm travel over 228
device-input samples, zero camera yaw drift. Initial `straight-movement-fix`
capture correctly failed its 0.1-degree limit: the log contained mouse-look events
and 0.781-degree camera movement; it is not a no-mouse regression pass.

## 2026-09-07 evening: movement, combat and knight-look candidate

Owner likes mouse look and requested a movement/look rethink. Mouse sensitivity,
look functions and bindings are unchanged. See `docs/COMBAT_RECOVERY.md`.

Latest corrected-material checkpoint: `knight-verified-dodge-20260907-195528`
won with three wells, 15845.0cm travel, 5231 input samples and health 189.1.
Nine quicksteps, three perfect-dodge windows, two landed counters. Zero actionable
errors, three engine/navigation warnings, no missing skeletal-material usage warnings.
Actual entry image: `knight-materials-corrected-20260907-195409.png`.

- Native engine tests: strike buffering/contact/recovery, pursuit/miss resolution,
  quickstep distance/evade window. Three passed (`logs/combat-movement-native-tests.log`).
- `combat-pressure-passive-20260907-192229`: enemies approach and deal real damage.
- `combat-rhythm-route-20260907-192358` was **rejected**: bot stalled on its first
  attempt; failure auto-reloaded and a later attempt won. That later win does not
  erase the failed first attempt. Normal-input capture now holds the first outcome;
  real player retry is unchanged and remains separately unverified.
- `knight-refined-dodge-20260907-193904`: victory, 15643.2cm travel, health 189.9,
  nine quicksteps, two avoided enemy hits and two landed counters. This is an
  observed-state bot using device events, not a human skill/comfort review.
- `knight-passive-failure-20260907-194022`: no control events; 21 actual enemy damage
  events ended in defeat, health 0, no helper damage/forced death. Its 799.8cm
  displacement came from enemy knockback, not scripted movement. Capture held the
  first failure instead of silently restarting.
- First look attempt had a noisy floor and dark hero; rejected. Further passes
  simplified the floor, reduced point-light spill, added ambient environment/fill,
  kept stone pedestals non-emissive and added restrained hero material fill.
- Still needs hands-on review: quickstep commitment/distance, strike buffering,
  camera-distance animation, enemy spacing, failure/retry UI and desire to replay.
  Hero/enemy art remains procedural and is not commercially approved.
- Material integration correction: dark frames through `knight-persisted-look`
  used Unreal fallback materials (missing skeletal usage). The script now sets
  and persists skeletal usage explicitly. Those earlier screenshots are rejected
  visual iterations, not evidence of the intended final material palette.

## 2026-09-07 character dimension checkpoint

- Shared rig bug reproduced: a requested 38cm torso imported from a 19cm box.
  Corrected full-size geometry and regenerated hero, imp and berserker separately.
- `character-dimensions-fixed-20260907-145847.png`: actual entry frame shows
  connected torso/limbs. Animation samples confirm keyed idle/run/strike/dash
  motion, but do not establish attractive motion, weight or foot contact.
- `character-dimensions-normal-20260907-145932`: ordinary-input victory,
  three wells, distance 13871.7cm, health 200. No damage remains a tuning concern.
- Detailed hero comparison, attack/dash gameplay-frame review, failure/retry,
  human preference and performance are still open. See `docs/CHARACTER_DIMENSION_REPAIR.md`.

## 2026-09-07 normal-input and readability checkpoint

- Final `normal-input-vfx-regression-20260907-143939`: three wells and victory
  around 34 seconds, distance 13713.2cm, health 200. Movement/attack came through
  normal device events; no forced damage, kills, objective activation or teleports.
- This is a bot run. Failure/retry, menu flow, persistence, human enjoyment and
  representative performance remain unknown. No-damage completion calls for
  pressure/decision investigation, not artificial test damage.
- `quality-readable-vfx-20260907-143903.png`: builder inspection confirms smaller
  HUD and localized VFX leave the hero/action area clearer. The hero/enemies remain
  primitive blockouts; architecture is still overly bright and materials/animation
  are not production-qualified. This is not independent visual approval.
- The first busy-stone/cropped-camera attempt was rejected and corrected before
  the final checkpoint. Earlier captures remain available; do not substitute them
  for current evidence. Next bounded task is in `QUALITY_CONTRACT.json`.

## Evidence correction — 2026-09-07

The July first-ten-seconds review below describes a staged recording. It is not a fresh-player session. Player signal remains unknown. The paced route also prescribes waits, injects damage and can finish enemies directly, so it cannot establish normal-play pacing or difficulty. Those historical artifacts are retained as component/showcase evidence. New capture reports keep visual/feel/player judgments unknown until separately reviewed.

## Session Template

### YYYY-MM-DD

- Build/version:
- Player:
- Session length:
- First action without prompting:
- First confusion:
- First voluntary risk outside the circle:
- Did the player understand "bravery expands the light"?:
- Did the player think circle expansion was earned or automatic?:
- First smile/laugh/surprise:
- First replay or voluntary retry:
- What the player asked for:
- What the player ignored:
- Controls/feel notes:
- Readability notes:
- Bugs/friction:
- Keep:
- Change next:
- Park:
- Signal rating: `strong` / `mixed` / `weak`

## Signal History

| Date | Build | Player | Signal | Main Finding | Next Action |
|---|---|---|---|---|---|
|  |  |  |  |  |  |

## 2026-07-02 First 10 Seconds Review (captures/first-10-seconds.mp4)

Watched the recorded opening of a live run on the authored arena map (playable-game goal, Phase 2.6).

- Where am I? The hero spawns on a glowing cyan rune pad inside the gold sacred-circle rings; the dark violet field beyond reads immediately as "not safe".
- What do I do? The RESTORE WELLS panel plus the NEXT WELL locator and the gold guide seam running east answer the first-action question without any text tutorial.
- What happens when I act? Leaving the pad, the hero runs (skeletal run cycle reads well), passes the shadow sentinels (risk is visible before the well), and holding the well fills the Active Well bar until the beacon flares gold, particles burst, and Wells ticks 1/3 - the light visibly expanded because of the excursion.
- Verdict: safety / temptation / risk / payoff all land inside the first restore loop. Bravery-expands-the-light is observable, not narrated.
- Gaps to carry forward: character art is still low-poly placeholder from the animation pipeline; the strike needs a stronger silhouette read at combo step 3; music/ambience absent (Phase 3).
