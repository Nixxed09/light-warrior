# Renewal map: Light Warrior

How this map works: `D:\TE-Code\.claude\skills\codebase-renewal\SKILL.md`.

## Meant to be

A guardian of light holds a sacred circle against endless waves of shadow demons (`db46476`,
2025-07-19). Bright and heroic, for all ages, in a browser. By the end of that first day it had six
weapons to find, a bigger map, high scores, sound and touch controls (`baa033a`).

In 2026 it was rebuilt in Unreal around one sharper idea from `GAME_SPEC.md`: bravery expands the
light. The circle "expands when the player fights well and shrinks when darkness wins".

## What carried through

| Founding idea | Today | Evidence |
|---|---|---|
| Sacred circle to defend | Drifted. It grows, and nothing shrinks it. | `PassiveDarknessPressurePerSecond = 0` in `SacredCircle.h`; `ApplyDarknessPressure` has no other caller. A value saved in a map file was not ruled out. |
| Leaving the light takes courage | Kept | `ApplyCirclePressure` drains health and awards Courage |
| Endless waves | Changed on purpose to three arenas, wells and a boss | `docs/SANCTUARY_MISSION.md`, `docs/CAMPAIGN_AND_HEALING.md` |
| Light projectiles | Changed on purpose to timed melee strikes and dodges | `docs/COMBAT_RECOVERY.md` |
| Six weapons to find | Two remain: sword and Thunder Hammer | `LightWarriorCharacter.cpp` |
| High scores | Lost. Runs and victories are counted, no score. | No score in `engine/Source` |
| Bright, heroic look | Open. The arena is dark; art review is still pending in `PIN.md`. | `captures/ue-loop` |

## Job today

A short, fair action game: leave the light, restore three wells, earn the hammer, beat the boss, across
three arenas. It should feel good to play and be easy for a family to change.

## Parts

Paths are repo-relative, in backticks, separated by commas. Model and Commit describe the last review.

| Part | Paths | Verdict | Evidence | Model | Commit |
|---|---|---|---|---|---|
| Combat rules | `engine/Source/LightWarrior/Public/LightWarriorCombatRules.h` | solid | Small pure functions shared by the live game and the native tests | claude-opus-5-6 | b8ab2bd |
| Save and settings | `engine/Source/LightWarrior/Private/LightWarriorPersistenceSubsystem.cpp` | solid | Clear, clamps settings, keeps automation out of the player's save | claude-opus-5-6 | b8ab2bd |
| Progression | `engine/Source/LightWarrior/Private/LightWarriorProgressionComponent.cpp` | solid | Clear. Three of its six resources are never used by play: see Proposals. | claude-opus-5-6 | b8ab2bd |
| Game rules and waves | `engine/Source/LightWarrior/Private/LightWarriorGameMode.cpp` | solid | Readable state flow. Enemy spawn order fixed with the enemy work. | claude-opus-5-6 | b8ab2bd |
| Hero | `engine/Source/LightWarrior/Private/LightWarriorCharacter.cpp`, `engine/Source/LightWarrior/Public/LightWarriorCharacter.h` | refactor | Builds two earlier hero bodies, then hides them in `HideLegacyHeroParts` | claude-opus-5-6 | b8ab2bd |
| Enemies | `engine/Source/LightWarrior/Private/ShadowEnemy.cpp`, `engine/Source/LightWarrior/Public/ShadowEnemy.h` | refactor | Dresses every enemy in 19 old parts, first as an imp and again as itself, then hides them. Per-type numbers are scattered through nested conditions. | claude-opus-5-6 | b8ab2bd |
| Sacred circle | `engine/Source/LightWarrior/Private/SacredCircle.cpp`, `engine/Source/LightWarrior/Public/SacredCircle.h` | refactor | Four meshes stay hidden whenever the generated art loads; 40 separate pieces draw the ring | claude-opus-5-6 | b8ab2bd |
| Light wells | `engine/Source/LightWarrior/Private/LightWell.cpp` | refactor | Rules are good. Old well art and fallbacks sit beside the forged art that replaces them. | claude-opus-5-6 | b8ab2bd |
| Temple | `engine/Source/LightWarrior/Private/ThunderHammerTemple.cpp` | refactor | Rules are short and clear. The north ring piece is drawn twice, the same show and hide steps are repeated in three places, and grey-box fallbacks remain. | claude-opus-5-6 | b8ab2bd |
| Healing pickup | `engine/Source/LightWarrior/Private/HealingPickup.cpp` | solid | Short, sets its look once, never wastes healing on a full-health player | claude-opus-5-6 | b8ab2bd |
| Shards and field dressing | `engine/Source/LightWarrior/Private/LightShardPickup.cpp`, `engine/Source/LightWarrior/Private/LightWarriorFieldDressing.cpp` | refactor | Work, but each carries its own copy of the tint function and old-art fallbacks | claude-opus-5-6 | b8ab2bd |
| Menus and HUD | `engine/Source/LightWarrior/Private/LightWarriorShellSubsystem.cpp`, `engine/Source/LightWarrior/Private/LightWarriorShellWidget.cpp`, `engine/Source/LightWarrior/Private/LightWarriorHUD.cpp` | solid | Clear screen flow; one path each for pause, retry, travel and settings. Shows a temple price nobody pays: see bug 5. | claude-opus-5-6 | b8ab2bd |
| Automation inside the game | `engine/Source/LightWarrior/Private/LightWarriorAutomationDriver.cpp`, `engine/Source/LightWarrior/Private/LightWarriorNormalInputProof.cpp` | unknown | Partly read. The game itself needs it for one thing, `ShouldSuppressFailureRestart` in the game mode. It is the only caller of `InvestTempleOffering`. | - | - |
| Build and asset tools | `tools` | unknown | Not read | - | - |
| Browser prototype | `src` | unknown | `PIN.md` calls it a legacy reference. Check for users before archiving. | - | - |

## Checks

| Check | Result | Evidence, with its date | Model | Commit |
|---|---|---|---|---|
| Used and finishes its job | partly checked | Measured 2026-12-23: the last player save on this computer is from 2026-09-08. Other computers were not checked. | claude-opus-5-6 | b8ab2bd |
| Handoffs | not checked | No outside service was looked for | - | - |
| Built twice | partly checked | Measured 2026-12-23: `light-warrior-github-sync` is a separate clean clone at the same commit with nothing unpushed. The browser prototype in `src` is a second build of the same game; `PIN.md` calls it a legacy reference. | claude-opus-5-6 | b8ab2bd |
| Secure | partly checked | Measured 2026-12-23: no key-shaped text in tracked files for four common key types, and no secret-named files in history. History contents and packages were not scanned. | claude-opus-5-6 | b8ab2bd |

## Target

- One body per character. A missing model is a loud error, not a silent swap to older art.
- One table of settings per enemy type.
- One shared function for tinting materials. Six files each load the same two materials today.
- The ring drawn as instances of one mesh.
- Automation kept out of the shipped game, if nothing in play depends on it.

## Bugs found

1. **Hammer strike can mix weapons.** Damage uses the weapon held when the swing began; reach, sound
   and effects use the weapon held when it lands. If the hammer runs out mid-swing, the two disagree.
2. **Opening ring, likely.** `SetRadius` returns early when the size is unchanged, and the starting size
   equals the default size, so `BeginPlay` never lays out the ring. Needs an opening screenshot.
3. **Temple can ignore a waiting player.** It activates on entry only, so a player already standing there
   when it unlocks must step out and back in.
4. **Hits do not flash enemies.** The flash colours a hidden old part, so only the light changes.
5. **The temple shows a price nobody pays.** Once it unlocks, the screen reads LIGHT x/45 and SHARDS x/3
   (`LightWarriorHUD.cpp`), but stepping in gives the hammer free. Only the test robot spends the offering.
   Hiding the line or charging the price changes the game, so the owner chooses. `docs/LEVELS.md` has a plan.

## Proposals that would change behaviour

- Let darkness shrink the circle, as the spec says. This is the founding idea with the most to give back.
- Bring back a score, and more of the six weapons.
- Use or remove Shadow Debt, True Map Fragments and Aether Charge.

## Archived

| What | Last commit that held it | Why |
|---|---|---|
