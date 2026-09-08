# Playability and HUD pass

Owner asked to play, optimize and improve gameplay/HUD. Preserve the corrected
camera-relative movement and mouse sensitivity. This batch is a focused polish
candidate, not commercial-quality completion or a substitute for human play.

## Findings and order

1. Objective bearing still used character facing after camera/body separation.
   Make the navigation arrow camera-relative and test cardinal bearings.
2. Restoration HUD used the highest progress anywhere, not the occupied well.
   Cache weak objective references, display the active well and show readable
   percentages, health numbers, safe/shadow state and quickstep readiness.
3. Repeated clicking adds friction. Add hold-to-chain using the existing strike
   recovery (no faster attacks); release/pause/death stop repetition, dash remains
   a cancel, and taps/buffering remain supported.
4. Remove redundant per-frame work: repeated well visual refresh, frame-dependent
   beacon spin, hidden legacy-mesh transforms/text, repeated objective/circle scans.
   Do not lower rendering quality to claim an optimization.
5. Capture baseline/after actual gameplay and engine CSV frame timing. Another
   Phoenix Warden game is running on this GPU; preserve it and disclose contention.
   A single local editor run cannot establish packaged or low-end performance.

## Verification

- Native regression: existing movement/combat checks plus camera-relative bearing
  and release/hold timing as applicable.
- Open-loop straight movement remains independent of the goal-steering bot.
- Actual input baseline/after route and combat/HUD frames; no direct damage,
  objective activation or teleporting to force success.
- Engine CSV profile, raw samples retained, warmup excluded explicitly. Do not
  equate average FPS, a screenshot or a passing bot with human comfort or fun.
- Reopen the normal game after verification, commit/push source and handoff.

## Observed results

- Baseline route reached victory (13813.4cm, health 189.8). Its first profiler
  attempt raised an engine NavInvokers numbered-stat ensure. A subsequent attempt
  requested a GPU category unavailable at early registration. Both technical
  failures are retained; neither is labelled a clean capture. Profiling now uses
  supported Global/Basic counters (including GPUTime), without suppressing errors.
- Clean baseline: `hud-timing-baseline-20260907-204547` with the previously built
  movement-fix module (`built_this_run=false`). New tools were included in its
  source fingerprint. It is not a fresh-build claim.
- Fresh-build candidate `hud-polish-play-20260907-205107` won: three wells,
  14521.5cm travel, 2950 input samples, health 189.8.
- `hold-strike-proof-20260907-205222` sent one held attack from 1s to 3s, then
  released. Five strikes started at 1.00, 1.50, 1.87, 2.43 and 2.75 game seconds;
  none started after release through the end of the 5s capture. No damage injection.
- `hud-polish-entry-20260907-204940` inspected at 720p: legible health, objective,
  light state and quickstep card, with the combat centre clear. The capture named
  `hud-restoring` happened during travel; it is not proof of active restoration.

## Timing, not a speed-up claim

Hardware: i9-10850K, RTX 4070 SUPER, driver 32.0.15.9186; UE 5.8 editor-game,
1280x720, default rendering settings unchanged. Phoenix Warden was concurrently
using the same GPU. Each CSV contains 1800 frames; discard the first 300 and retain
1500 measured frames. These sample early play, not a phase-matched whole encounter.

| Metric | Baseline | Candidate |
|---|---:|---:|
| Mean total frame | 8.26ms | 8.29ms |
| p95 total frame | 9.69ms | 9.56ms |
| Mean game thread | 4.57ms | 4.00ms |
| Mean GPU | 6.97ms | 7.11ms |

Game-thread time is lower in these samples, but total-frame time is essentially
unchanged. Contention and different progression prevent a causal speed-up claim.
The final hidden-label guard is a later tiny CPU cleanup, not part of this recorded
comparison; original source hashes remain in each capture's assessment.

Raw data and exact sample statistics: `captures/performance/hud-{baseline,after}.csv`
and their `*-summary.json` reports. Recompute with
`node tools/summarize-ue-csv.mjs captures/performance/hud-after.csv`.
No packaged, low-end, full-run performance, final-art or human-fun approval.

## Final checks

- Five native tests passed in `logs/hud-playability-native-tests.log`, including
  production-character camera independence, cardinal HUD bearings and held-strike
  timing. The only later C++ edit hides the obsolete world-space strike label;
  its upside-down text was visible in the active-well capture. Fresh build/capture
  checks that visual-only cleanup.
- `hud-straight-final-20260907-205553`: 920.2cm travel, 165 input samples,
  0.000-degree camera drift. Mouse sensitivity/straight movement preserved.
- `hud-active-well-final-20260907-205456`: inspected 58% restoration panel during
  real well occupancy, no overlapping cards. `hud-1080-final-20260907-205531`:
  actual 1920x1080 capture inspected; proportional HUD scale/layout remains legible.
- The earlier `hud-restoring` wrapper stalled after Unreal had exited. Stopped
  only that identified PowerShell capture process; retained its PNG/log as partial
  evidence, no completed assessment. Subsequent captures completed normally.
- Game evidence-regression script passed. Human comfort, enemy spacing, improved
  attack animation, polished environment art, shell retry and packaged performance
  still need further work. This pass does not close those quality gates.
