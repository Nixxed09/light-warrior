# Campaign arenas and healing

Owner requested more levels and healing items with different strengths.

1. Keep Sanctuary as level 1. Add Ashen Causeway (broken corridor routes) and Crown
   Bastion (paired cover and flanking lanes), each with relocated well objectives,
   original asset reuse and escalating defender counts. Retain the two-phase boss.
2. Offer arena selection from the title and next-arena continuation after victory.
   Retry stays on the current arena. No save-format changes or locked content.
3. Add finite, one-use +25, +60 and +120 healing crystals. Different size/colour and
   numeric labels. Walk into them to collect; never waste them at full health,
   overheal, resurrect the dead or collect during menus/results. Show actual healing
   received in the HUD. Place limited supplies near routes and contested objectives.
4. Build, test healing boundaries/collection, capture both new arenas with normal
   controls and verify level navigation. Human difficulty/art approval stays open.

New maps are separately saved packages. Do not regenerate or alter the original
arena. Controls, forged assets, attack rules and personal saves remain unchanged.

## Implemented behavior

| Arena | Opening enemies | Well defenders (in visit order) | Boss guards | Run time |
| --- | --- | --- | --- | --- |
| Sanctuary | 5 | 3 / 4 / 5 | 2 imps + 1 heavy | 240s |
| Ashen Causeway | 7 | 4 / 5 / 6 | 3 imps + 2 heavies | 270s |
| Crown Bastion | 9 | 5 / 6 / 7 | 4 imps + 3 heavies | 300s |

The boss retains the existing two phases and two phase-two reinforcements. These
are three variations of the well/hammer/boss mission, not three unique bosses.
Every arena has six finite supplies: two each of +25, +60 and +120. Collection is
physical overlap, not a button or magnet. Colours, crystal sizes and nearby labels
identify strength. A short HUD message reports actual health restored; a reused
restoration sound plays. No new audio recording or animation is claimed.

The original map SHA256 is
`af0c3bfdbd365fa72b368ecae21e7938ae51b414cc0c4094005aec1ad8aa9164`.
`tools/ue-build-campaign.py` checks it before/after writing only the new maps.
The maps reuse the existing stone textures, architecture and forged crystal.

## Verification and retained failures

Initial actual-input Ashen run: victory at about 67.8s, 178 health, 170.46m walked,
5,753 movement samples; +60/+120/+25 pickups collected through normal overlap.
Initial Crown run: victory at about 60.8s, 200 health, 174.15m walked,
5,048 movement samples. The arenas were briefly concurrent; these are functional
checks, not a performance comparison or evidence that Crown is easier.

The first native healing test failed: UE's APawn rejects damage in a transient
world without an authoritative GameMode. Fix the test environment, not the game's
damage rules. Preserve `logs/campaign-native.log` as the failed attempt.

A later Crown replay (`campaign-crown-final-20260908-203728`) did NOT finish:
the player and enemies kept missing beside an unused +25 supply. The first
diagnosis was the driver's near-target facing logic; that was improved using
directional input, but deeper inspection found the actual pickup collision bug.
UE's `OverlapOnlyPawn` profile blocks unspecified channels, including the
`WorldStatic` ray used for combat occlusion. Full-health supplies therefore acted
like invisible walls to strikes. Fixed with explicit QueryOnly/ignore-all/Pawn
overlap responses, and covered by response assertions plus an actual ray test.
The failed run is preserved; it must not be reported as a successful mission.

`campaign-shell-20260908-203633` verifies real map travel through shell callbacks:
Sanctuary picker -> Ashen -> staged victory -> Crown -> staged failure -> Crown
retry -> staged final victory. Running cannot advance early; final arena cannot
advance out of range. Retry starts running, full health, six fresh supplies.
This fixture stages results and disables persistence; it is not combat evidence.

Final native log: `logs/campaign-native-release.log` - nine tests passed, including
the combat-ray/pickup collision regression. 720p screenshots show real
`+4 HEALTH RESTORED` and `+31 HEALTH RESTORED` feedback during normal input, not
staged health changes. The earlier 1080p Ashen frame shows crystal readability and
the movement/weapon view. Menu screenshots cover picker, next, failure and final
arena states. Shell travel produces UE crowd-manager teardown warnings; subsequent
maps rebuild navigation and the input runs traverse them. No performance claim.

Release-build reruns after the collision fix both won through real controls:

- [Crown Bastion log](../captures/ue-loop/campaign-crown-release-20260908-204222.log):
  about 63.9s, 200 health, 169.37m, 3,283 movement samples.
- [Ashen Causeway log](../captures/ue-loop/campaign-ashen-release-20260908-204231.log):
  about 60.7s, 196 health, 168.03m, 2,693 movement samples; all three healing tiers
  physically collected. These runs briefly overlapped; do not compare frame rates.
- [Actual healing HUD](../captures/ue-loop/campaign-crown-release-20260908-204222-healing.png),
  [arena picker](../captures/ue-loop/campaign-shell-20260908-203633-picker.png),
  [next-arena screen](../captures/ue-loop/campaign-shell-20260908-203633-next-level.png),
  [native regressions](../logs/campaign-native-release.log).

Bot victory, captured pixels and test passes are technical evidence. The owner
has not yet approved the challenge, healing economy, art or camera comfort.

### Reproduce

Build with `tools/ue-build.ps1` after closing the current Light Warrior session.
The two `.umap` files are checked in; rebuilding them is not needed to play.

```powershell
.\tools\ue-loop.ps1 -Name campaign-crown -Arena CrownBastion -Scenario normal-input -CombatProbe dodge -ShotDelaySeconds 90
.\tools\ue-loop.ps1 -Name campaign-ashen -Arena AshenCauseway -Scenario normal-input -CombatProbe dodge -ShotDelaySeconds 90
.\tools\ue-loop.ps1 -Name campaign-shell -Scenario campaign-shell-proof -ShotDelaySeconds 8
```

Open `engine/LightWarrior.uproject` with UE 5.8 and play, or launch the project with
UnrealEditor `-game`. Use **CHOOSE ARENA** on the title screen. Any arena can be
selected immediately. Victory offers the next arena; retry stays on this one.
WASD move, mouse look, scroll zoom, LMB/Space strike, Shift quickstep, Esc pause.

Status: implemented candidate awaiting owner challenge/fun and final visual
approval. No new standalone packaged release, unique boss per arena, ally healing,
save-based campaign unlocks or final-realism claim is included in this pass.
