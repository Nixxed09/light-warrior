# Light Warrior: Levels, Runs and Encounters

Level design document for Light Warrior under the studio's Level Design Codex
(`D:\TE-Code\ProductOS\GamesOS\docs\LEVEL_DESIGN_CODEX.md`, modules 3.1 action and
3.9 roguelite) and the working loop in `D:\Phoenix\nix-code\games\LEVEL_DESIGN_CONTRACT.md`.

Written 2026-09-28. Design only: this pass did not change any code, maps or data.
Every change below is a **proposal** with candidate numbers. The loop decides the
final values: [auto] checks, then ≥ 20 bot runs per setting, then a human playtest.

**Evidence status:** checked 0 / bot-played 3 arenas / human-played 0.
Bot wins come from the `dodge` probe, which reads exact attack timing
(`docs/SANCTUARY_MISSION.md`). They show that each arena can be finished. They
say nothing about whether a novice can finish it or enjoys it.

**Scope:** the production build is UE5 (`engine/`). The Vite/Three.js prototype
(`game.js`, `src/main.ts`, with its 90-second survival wave) is legacy and isn't
audited here. `light-warrior-github-sync` is out of scope.

---

## 1. Inventory: what exists now

### 1.1 Files that define levels, encounters and runs

| What | File | Notes |
|---|---|---|
| Arena list, well positions, heal tiers | `engine/Source/LightWarrior/Public/LightWarriorCampaign.h` | 3 arenas; `WellPosition(level, well)`; `HealingAmount(tier)` = 25/60/120 |
| Run state, wave and boss spawning, scaling | `engine/Source/LightWarrior/Private/LightWarriorGameMode.cpp`, `Public/LightWarriorGameMode.h` | All encounter numbers live here as code, with `CampaignLevel` added to counts |
| Enemy archetypes, tells, boss phases | `Private/ShadowEnemy.cpp` (`ConfigureArchetype` lines 169-216, `EnterSovereignPhaseTwo` 369-408), `Public/ShadowEnemy.h` | Imp, Berserker, Corruption Sovereign |
| Shared combat rules | `Public/LightWarriorCombatRules.h` | Boss damage multipliers, attack disc, dodge window |
| Objective wells | `Private/LightWell.cpp`, `Public/LightWell.h` | Purify by standing in them; contest; restoration burst |
| Sacred circle | `Private/SacredCircle.cpp`, `Public/SacredCircle.h` | Radius, expansion, darkness pressure |
| Temple / hammer | `Private/ThunderHammerTemple.cpp`, `Public/ThunderHammerTemple.h` | Unlock after 3 wells; 30 s hammer |
| Hero tuning, circle drain, healing | `Private/LightWarriorCharacter.cpp`, `Public/LightWarriorCharacter.h` | 200 HP, 10 HP/s outside the light, strike expands the circle |
| Pickups | `Private/HealingPickup.cpp`, `Private/LightShardPickup.cpp`, `Private/LightWarriorFieldDressing.cpp` | 6 heals per arena; shards on routes and at temple unlock |
| Result, retry, next arena, arena picker | `Private/LightWarriorShellSubsystem.cpp`, `Private/LightWarriorShellWidget.cpp` | Retry reloads the arena from the start |
| HUD objective and boss bar | `Private/LightWarriorHUD.cpp` | Objective card, locator, boss tell text |
| Persistence | `Private/LightWarriorPersistenceSubsystem.cpp` | Saves Light/Courage/Shards at every run end; seeds the next run |
| Sanctuary map (authored) | `engine/Content/LightWarrior/Maps/L_LightWarrior_Arena.umap`, built by `tools/ue-build-arena-map.py` | Wells, temple, tutorial runes, pillars, spawn |
| Ashen / Crown maps | `L_LightWarrior_AshenCauseway.umap`, `L_LightWarrior_CrownBastion.umap`, built by `tools/ue-build-campaign.py` | Sanctuary copies with moved wells and added cover |
| Native tests | `Private/Tests/LightWarriorCombatTests.cpp` | 9 tests; no level-contract test yet |
| Bot loop | `tools/ue-loop.ps1` (`-Arena`, `-CombatProbe route|passive|dodge|straight|hold`), `Private/LightWarriorNormalInputProof.cpp` | Logs `LW_NORMAL_INPUT_SAMPLE`, `LW_PLAYER_DAMAGE`, `LW_ENEMY_WINDUP`, `LW_SANCTUARY_ENCOUNTER` |
| Design intent | `FIRST_FIVE_MINUTES.md`, `GAME_DESIGN.md`, `LILA_ALIGNMENT.md`, `GAME_SYSTEMS_LILA_PROGRESSION.md`, `docs/CAMPAIGN_AND_HEALING.md`, `docs/SANCTUARY_MISSION.md` | |

### 1.2 Run structure today

```
Title -> BEGIN THE RUN (Sanctuary) or CHOOSE ARENA (any of 3, all unlocked)
  -> opening enemies spawn and ALL pursue the player at once
  -> 3 wells, any order; defenders spawn when you step in (the count rises with visit order)
  -> 3rd well purified: temple unlocks, a gold route and 5 shards appear
  -> touch temple: Thunder Hammer for 30 s
  -> the same frame: final wave (guards + Corruption Sovereign)
  -> victory: field payoff, result after 2.2 s: NEXT ARENA / REPLAY / TITLE
  -> failure (0 HP, or run clock, or the 100 s final-wave clock): "THE FIELD COLLAPSED",
     TRY AGAIN reloads the same arena from the start
Between runs: Light, Courage and Resonance Shards are saved and re-seeded.
```

A "run" is one arena. Nothing is randomized, and there are no rewards to choose
between. The only roguelite parts are that resources carry over and the player
picks the well order.

### 1.3 Shared layout (all three maps are copies of Sanctuary)

- Player start `(-420, 0)` facing +Y. The temple at `(0, 2200)` is ahead: the weenie is visible from the spawn.
- Tutorial rune pads MOVE `(-210,-105)`, DASH `(130,70)` and STRIKE `(510,-75)` lead toward +X (`ue-build-arena-map.py` lines 251-253).
- Sacred circle centred at `(0,0)`: start radius 1400, min 800, max 3000 (`SacredCircle.h` 65-74).
- Gold seams run from the centre to each well. There are 2 route shards per well, 2 on the temple route, and 5 more at temple unlock.
- Final forecourt centre = temple − (0, 660) = `(0, 1540)`.
- Boundary spikes sit at a radius of 2850-3140.

| Arena | Wells (x, y) | Cover | Doc idea |
|---|---|---|---|
| Sanctuary | (1450,0) Spire, (-780,1320) Dawn, (-780,-1320) Ash | 4 temple pillars at (700,±200), (-350,±700) | "Sanctuary reclamation" |
| Ashen Causeway | (1800,-350), (-1600,950), (-1000,-1600) | Broken walls at x=±650, y∈{-1150,150}, 600 long, with piers; every centre-to-well route meets a wall | "broken corridor routes" |
| Crown Bastion | (1850,850), (-1750,950), (0,-2000) | Pillars at x=±1150, y∈{-1100,0,1250}; wings at (±1600,-900); southern threshold pillars (±470,-2450) | "paired cover and flanking lanes" |

### 1.4 Enemies today (`ShadowEnemy.cpp` 169-216, 369-386)

| Archetype | HP | Hit | Reach | Windup (tell) | Cooldown | Speed | Role |
|---|---|---|---|---|---|---|---|
| Shadow Imp | 55 | 10 | 165 | **0.48 s** | 2.25 s | 360 | fast melee rusher |
| Berserker | 145 | 18 + knockback | 245 | 0.95 s | 3.45 s | 215 | heavy melee |
| Sovereign P1 | 1100 | 28 + knockback | 315 | 1.22 s | 2.0 s (exposed ×1.25) | 270 | boss slam |
| Sovereign P2 (≤50%) | same | 36 | 430 | 1.05 s | 1.65 s | 310 | bigger slam, 1.4 s transition |

All attacks show the same tell: a ring on the floor at the exact damage radius, a
light that brightens, and a wall check (`FinishAttack`, lines 529-553). Every enemy
is melee. There is no ranged enemy, support enemy or area-denial enemy. Enemies path to the player
from the moment the run starts: there's no aggro radius (`Tick`, lines 247-288).

### 1.5 Encounters today (computed from `LightWarriorGameMode.cpp`)

The scaling is `AutoSpawnEnemyCount += 2L`, `FinalWaveImpCount += L`,
`FinalWaveBerserkerCount += L`, `RunDuration += 30L` (lines 37-40), where L is the
arena index. Well defenders = `2 + Stage + L` (line 332). The last 1 defender is a
Berserker, or the last 2 if there are ≥ 5 defenders (line 384).

| Encounter | Sanctuary (L=0) | Ashen (L=1) | Crown (L=2) | Tell on spawn? |
|---|---|---|---|---|
| Opening: sentinels at (910,-260) imp + (1030,300) berserker (lines 236-237) | 1i + 1B | 1i + 1B | 1i + 1B | **No** |
| Opening: ring at r=2300, every 3rd a berserker (239-252) | 3i + 2B | 4i + 3B | 6i + 3B | **No** |
| **Opening total, all awake at t=0** | **7** (doc table says 5) | **9** | **11** | |
| Well, 1st visited | 2i + 1B, 5.5 s purify | 3i + 1B | 3i + 2B | **No** |
| Well, 2nd | 3i + 1B, 7 s | 3i + 2B | 4i + 2B | **No** |
| Well, 3rd | 3i + 2B, 8.5 s | 4i + 2B | 5i + 2B | **No** |
| Final wave | 2i + 1B + Sovereign | 3i + 2B + Sov | 4i + 3B + Sov | Yes: 0.8 s preview, Sovereign 2.2 s |
| Phase-two guards | +2i | +2i | +2i | Yes: 1.5 s |
| **Enemies per arena** | 24 + boss | 31 + boss | 38 + boss | |
| Run clock / final-wave clock | 240 s / 100 s | 270 / 100 | 300 / 100 | Timeout = defeat |

Well defenders spawn at `WellLocation + TowardOrigin * 660` (line 383). That's
between the well and the arena centre, which is where the player just walked in
from. A player standing 420 cm inside the well's edge has defenders appear about
240 cm **behind** them, with no preview.

### 1.6 Rewards and resources today

- **Healing** (`SpawnHealingSupplies`, lines 262-273): +25 next to the spawn (-420,220); one per well, placed 350 cm toward the centre, with tier = well index (+25, +60, +120); +120 at (500,1700) near the forecourt; +60 at (-850,450). That's 410 HP on the map against a 200 HP hero.
- **Circle growth:** +95 radius per strike that connects, whether it kills or not (+228 with the hammer, +171 on a counter); +360 per well; +400 at the temple; +24 per shard. `PassiveDarknessPressurePerSecond = 0`, and nothing calls `ApplyDarknessPressure`, so **the circle never shrinks**.
- **Push-forward:** a perfect dodge gives 2 s where the next strike does 1.5× and heals 6. The well burst does 120 damage in 980 cm. The temple burst does 120 in 1200 cm. The Sovereign takes 125% while recovering.
- **Carry-over:** Light, Courage and Shards are saved at every run end and re-seeded (`LightWarriorCharacter.cpp` 470-481). The HUD shows `LIGHT x/45 SHARDS x/3` once the temple unlocks (`LightWarriorHUD.cpp` 86-92). But `InvestTempleOffering()` is called only by the automation driver (`LightWarriorAutomationDriver.cpp` 1181). **A player has no way to spend anything.**

### 1.7 Evidence on record

- Dodge-bot victories: Sanctuary about 59 s at 170 HP; Ashen 60.7 s at 196 HP; Crown 63.9 s at 200 HP (`docs/CAMPAIGN_AND_HEALING.md`, `docs/SANCTUARY_MISSION.md`).
- The passive bot loses from 21 enemy hits (`PLAYTEST_NOTES.md`). A static non-dodging route bot lost at well 2.
- No human playtest has been recorded. The owner's review of difficulty and fun is still open (`PIN.md`).

---

## 2. Codex audit

Key: ✅ meets, ⚠ partial, ❌ fails, ? unknown (no data).

### 2.1 Run level (all three arenas share one script)

| Rule | Verdict | Evidence |
|---|---|---|
| **U1** one idea per arena | ❌ | `CAMPAIGN_AND_HEALING.md`: "three variations of the well/hammer/boss mission, not three unique bosses." The arenas differ in counts (+2/+1 per level) and cover. A playtester couldn't name a separate idea for each. |
| **U2** four beats | ⚠ | I = the opening (not safe, see U3). D = the wells, +1 defender each. T = the hammer, but the final wave starts **in the same tick** the hammer is granted (`TryStartFinalWave`, lines 435-447), so T and C merge. C = the Sovereign. |
| **U3 / L3** safe first meeting | ❌ | The first Imp and the first Berserker spawn together (lines 236-237), about 1355 and 1480 cm from the spawn, and chase at once (imp arrives in about 3.8 s). The ring enemies arrive in about 5.5 s (imps) and 9 s (berserkers). `FIRST_FIVE_MINUTES.md` asks for "one shadow enemy" and says "the first enemy should not kill the player before they test controls." The Sovereign's first meeting has a 2.2 s preview ✅. |
| **U4** teach through space | ✅ | MOVE/DASH/STRIKE rune pads, gold seams to the wells, and the temple glow visible from the spawn. |
| **U5** warn ≥ 0.5 s | ❌ / ⚠ | The Imp windup is **0.48 s**, below the §4 floor of 0.5 s (and 1.0 s while it's being introduced). Opening and well spawns get **no preview** (only the final wave calls `BeginPressurePreview`). Well defenders appear about 240 cm behind the player. The Berserker (0.95 s) and Sovereign (1.22/1.05 s) meet the floor ✅. |
| **U6 / M8** failure is cheap and teaches | ❌ | The failure screen says "The shadows held the node - this time." It gives no cause and no tip (`ShellWidget.cpp` 174-175). The result shows after 2.2 s (`ShellSubsystem.cpp` 109), then Retry reloads the **whole arena**, so a death at the boss replays 3 wells (≥ 60 s even for the bot; codex: ≤ 10 s to the failed spot). |
| **U7** what next | ✅ | HUD objective card, camera-relative locator, gold seams, temple from the spawn, boss tell text. |
| **U10** density | ✅ | Enemies always pursue, so there's never a quiet 30 s. That is also why U12 fails. |
| **U11** vary the context | ❌ | Within an arena, consecutive wells differ only in **count** (2i+1B → 3i+1B → 3i+2B). They're the same space shape (pedestal + ring), with the same tools and rewards (a heal crystal). Across arenas, only cover changes. |
| **Combat chess (3.1, C3)** | ⚠ | Fodder (imp) and heavy (berserker) exist. There's no ranged enemy, no zone controller and no support. Melee rushers aren't capped: Crown's final wave has 8 at once (4i+3B+Sov), then +2. |
| **Push-forward (C2)** | ⚠ | The well and temple bursts, the counter heal and the boss's exposed window reward aggression ✅. Healing, though, is placed fixed and doesn't come from kills. Sanctuary has 410 HP on the map, and bots finish at 170-200/200, so supplies go mostly unused and don't create decisions. |
| **Circle hook** ("Bravery expands the light") | ❌ | Growth is per *hit*, at 95. From 1400 to max 3000 takes about 17 hits, roughly the first two encounters. After that, the whole arena (boundary about 2850) is inside the light: no drain anywhere, and no reason to be brave. The circle never shrinks, so "passivity shrinks it" (`FIRST_FIVE_MINUTES.md`, `GAME_DESIGN.md` non-negotiable test 1) isn't implemented. |
| **U12** end on the peak, then breathe | ? / ⚠ | The final wave is the largest crowd plus the boss, so it's *likely* the peak, but no per-run intensity data exists. The 30 s hammer can **expire mid-boss**, so power drops at the climax. The calm after is good ✅: all shadows are cleared, the victory field plays, and the result screen follows. There's **no relax window between wells**: the opening enemies keep hunting. |
| **Reward before the door (3.9)** | ⚠ | The well heal tier is fixed by well index and is visible (colour, size, label), so choosing a well order *is* choosing a reward. But it isn't signposted, it's always the same reward type (health), and there's no choice between arenas. |
| **Death moves something forward (3.9, M8)** | ❌ | Resources are saved at death, but nothing can spend them. The HUD's `LIGHT x/45 SHARDS x/3` is a goal the player can't act on. |
| **Boss as final exam (M4, A2)** | ✅ / ⚠ | The Sovereign reuses the ring-footprint tell every enemy teaches, and it has recovery windows (a rest every ~3 s, well inside the 12 s rule) and knockback resistance ✅. But the hammer first appears *at* the exam, with no safe try before the boss spawns. The 100 s final-wave clock is a second, hidden failure condition. |
| **Structured randomness (3.9)** | ❌ | Nothing varies between runs except the well order the player picks. |
| **K3 short sessions / §4 stage length** | ✅ | 4-5 min run clocks; bot clears in about 1 min. |

### 2.2 Per arena

| | Sanctuary | Ashen Causeway | Crown Bastion |
|---|---|---|---|
| One idea | ⚠ "reclaim the sanctuary" (the whole game's idea) | ❌ none of its own; the walls are cover, not an idea | ❌ none of its own |
| Four beats | ⚠ I is unsafe; T merges with C | same | same |
| Safe first meeting | ❌ imp + berserker together | n/a (repeats Sanctuary's opening at 9) | n/a (11 at once) |
| Telegraphs ≥ 0.5 s | ❌ imp 0.48 s; spawns untold | same | same |
| U11 variety | ❌ count only | ⚠ walls change routes (+) | ⚠ pillars allow circling (+) |
| Chess roles | ⚠ 2 roles | ⚠ 2 roles | ⚠ 2 roles, uncapped crowd |
| Push-forward | ⚠ | ⚠ | ⚠ |
| Ends on the peak | ? | ? | ? |
| Death moves forward | ❌ | ❌ | ❌ |
| Circle matters after 60 s | ❌ | ⚠ wells at about 1850 start further out | ⚠ wells at about 2000 start further out |

---

## 3. Redesigned run and arena arc

### 3.1 Principles for this pass

1. **Keep what's owned and working:** the 3 maps, wells, temple, hammer, Sovereign, heal tiers, controls, save format, and the ring-footprint tell language.
2. **Make the hook real:** the circle grows when you land hits, **recedes when you idle**, and must not fill the arena before the temple.
3. **One idea per arena**, each with a safe first meeting, one twist and an exam.
4. **Only telegraphed arrivals:** every spawn gets a preview of at least 0.8 s, from the dark side, in front of the player.
5. **Relax windows** after every well, and a calm after the boss.
6. **Roguelite skeleton:** a run is the three arenas in order. There's a reward choice before every door, and death moves something forward. The arenas still stay free to pick from CHOOSE ARENA (open question Q2).

### 3.2 The arc

| # | Arena | THE IDEA (≤ 5 words) | New thing (taught alone first) | Twist | Exam / peak |
|---|---|---|---|---|---|
| 1 | Sanctuary | **Strike, and the light grows** | Shadow Imp; circle; wells; hammer | After the 2nd well, **the light recedes when you idle** (darkness pressure switches on) | Hammer "kindling" (3 imps), then **Sovereign phase I only** (600 HP, no berserker guards) |
| 2 | Ashen Causeway | **Stone breaks the heavy slam** | Berserker (alone, 1.2 s intro tell) | Well 3 behind a wall: a berserker pair; a wall between you and the ring blocks the hit (existing wall check in `FinishAttack`) | Sovereign phases I+II (850 HP); phase II's larger ring is a twist on the known disc |
| 3 | Crown Bastion | **Bait the slam, then punish** | The perfect-dodge counter as the main verb (it exists but has never been taught) | Well 3 at the southern threshold: guards stand *in* the well; **lure them out** so restoration resumes (existing contest rule) | **Full Sovereign** 1100 HP, capped guards: the run's final exam; nothing new |

The Sovereign itself follows the four beats across the run: introduced (A1, phase
I), developed (A2, adds phase II), concluded (A3, full fight with guards).

### 3.3 Enemy introduction order

| Order | Enemy / hazard | Where | Why it's safe |
|---|---|---|---|
| 1 | Shadow Imp | A1, STRIKE rune, (910,-260), dormant until the player is within 900 cm or 8 s pass | Alone, inside the light, 1.0 s intro windup for its first 2 attacks, 55 HP (2 strikes) |
| 2 | Darkness drain | A1, any excursion past the circle | 10 HP/s against 200 HP means 20 s to die from drain alone; the HUD says "SHADOW DRAIN - return to the light" |
| 3 | Corruption Sovereign P1 | A1 finale | 2.2 s arrival preview, 1.4 s first-slam tell, no berserkers, 600 HP |
| 4 | Berserker | A2, first well approach | Alone, no imps, 1.2 s intro windup, visible across open ground before it wakes |
| 5 | Sovereign P2 ring | A2 finale | 1.4 s transition preview (existing); the ring language is already known from the berserker |
| 6 | Guard lure (contest) | A3, well 3 | Guards inside the well stop progress (existing rule); the HUD already says "Shadows inside a well stop restoration" on the title |

Proposed later families (not in this pass): Suppressor, which shrinks the circle
(`GAME_SYSTEMS_LILA_PROGRESSION.md`). It would be the natural first *ranged/zone*
chess piece for a 4th arena.

### 3.4 Encounter tables (proposed)

"Awake cap" = the most enemies pursuing at once. Extra spawns wait dormant at the
edge of the light.

**Arena 1, Sanctuary** (novice target 2.5-4 min; intensity 1 2 3 2 4 2 5 3 4 7 8 → calm)

| Beat | Enemies | Spawn / tell | Reward shown before entry | Awake cap |
|---|---|---|---|---|
| I: first strike | 1 imp (sentinel) | (910,-260), dormant 900 cm / 8 s, intro windup 1.0 s | none | 1 |
| Roamers | 3 imps (ring r=2300 at 60°, 180°, 300°) | dormant, wake radius 1400 cm, 0.8 s wake preview | none | 2 |
| Well, 1st visited | 2 imps | far side of the well, 560 cm out, 1.0 s preview | the well's crystal label | 3 |
| Well, 2nd | 3 imps | same | same | 3 |
| Twist on | darkness pressure 12 cm/s from the 2nd well's purify | the circle edge pulses (existing visual) | — | — |
| Well, 3rd | 4 imps | same | same | 4 |
| Kindling | 3 imps at the forecourt | 6 s after the hammer, 1.0 s preview | +60 and +120 forecourt crystals visible | 3 |
| Exam | Sovereign P1, 600 HP, 2 imp guards | existing 2.2 s / 0.8 s previews | — | 3 |

**Arena 2, Ashen Causeway** (novice target 3-4.5 min; intensity 2 3 5 3 5 3 7 3 5 8 9 → calm)

| Beat | Enemies | Spawn / tell | Reward shown | Awake cap |
|---|---|---|---|---|
| I: the berserker | 1 berserker | in the open between the spawn and the first well it meets, dormant 1100 cm; intro windup 1.2 s | none | 1 |
| Roamers | 2 imps | dormant 1400 cm | none | 2 |
| Well, 1st | 2 imps + 1 berserker | far side, 1.0 s preview | crystal / Light Surge label | 3 |
| Well, 2nd | 3 imps + 1 berserker | same | same | 4 |
| Well, 3rd (twist: behind a wall, e.g. (-1000,-1600) behind `CausewayWall_-1_0`) | 2 berserkers + 1 imp | far side, 1.0 s preview | same | 3 |
| Kindling | 3 imps | 1.0 s preview | forecourt crystals | 3 |
| Exam | Sovereign I+II, 850 HP; 2 imps at the start, 2 imps at P2 | existing | — | 4 |

**Arena 3, Crown Bastion** (novice target 3.5-5 min; intensity 2 4 5 3 6 3 7 3 6 9 10 → calm)

| Beat | Enemies | Spawn / tell | Reward shown | Awake cap |
|---|---|---|---|---|
| I: bait and punish | 1 berserker by the east pillars (1150,0) | dormant 1100 cm; normal windup 0.95 s; the HUD counter card already exists | none | 1 |
| Roamers | 3 imps + 1 berserker | dormant 1400 cm | none | 3 |
| Well, 1st | 2 berserkers (pillar circling) + 1 imp | far side, 1.0 s | label | 3 |
| Well, 2nd | 3 imps + 2 berserkers | same | label | 4 |
| Well, 3rd, (0,-2000), twist | 2 berserkers placed **inside** the 420 cm well radius + 2 imps | 1.0 s | label | 4 |
| Kindling | 2 imps + 1 berserker | 1.0 s | forecourt crystals | 3 |
| Exam | Full Sovereign 1100 HP; 2 imps + 1 berserker at the start; 2 imps at P2 | existing | — | 5 |

Totals: A1 16 + boss; A2 20 + boss; A3 24 + boss. That's down from 24/31/38,
because each crowd is traded for a clear question per beat. Difficulty climbs
through the mix, the space and the boss's health, not only the counts (M3).

### 3.5 Reward before the door

- **Inside an arena:** each well shows its reward on a label above the route rune, 785 cm out. The label is readable before you commit.
  - Well A: "+60 LIFE" (teal crystal).
  - Well B: "LIGHT SURGE" (circle +250 and 3 shards).
  - Well C: "+120 LIFE" plus one extra defender.

  Wells already take their stage from visit order, so the choice is real: take the big heal first and face the hardest well later, or the reverse.
- **Between arenas:** the victory screen offers **2 of 4 blessings**, which last for the rest of the run (kept in run memory, with no change to the save format):

| Blessing | Effect | Field |
|---|---|---|
| Wide Light | +250 start radius | `ASacredCircle::StartingRadius` |
| Swift Step | quickstep cooldown 0.70 → 0.55 s | `ALightWarriorCharacter::DashCooldown` |
| Long Thunder | hammer +10 s | `AThunderHammerTemple::HammerDuration` |
| Mender's Well | purifying a well heals 30 | new `ALightWell::HealOnPurified` |

- **Resonance Shards** (already saved) can **reroll** the blessing pair once per victory for 3 shards. That gives the orphaned `LIGHT x/45 SHARDS x/3` economy a purpose.

### 3.6 Relax windows

| After | Calm | How |
|---|---|---|
| Each well | ≥ 6 s with no windup within 600 cm | The existing restoration burst (120 damage, 980 cm) kills imps; roamers stay dormant (wake radius); no timed spawns |
| Temple | 6 s "kindling" delay before the Sovereign | The hammer is tried on 3 imps: a safe first use of the new tool (L5) |
| Boss | ≥ 30 s of calm | Existing: all shadows cleared, victory field, result screen; then the blessing choice |

The codex's 30-45 s relax (L4D) is meant for major peaks. Well peaks are minor, so
we use 6 s (a soft rule, broken with this written reason: a 3-4 minute arena can't
afford 30 s gaps between wells).

### 3.7 Death moves something forward

1. **The death screen says what happened and gives one tip** (M8, within 1 s). It records the last damage source:
   - Imp: "Imps flash violet before they bite. Quickstep through the ring."
   - Berserker: "A red ring means a slam. Step out, or put stone between you."
   - Sovereign: "Leave the ring, then strike while it's EXPOSED."
   - Darkness: "Violet ground drains you. Land hits to grow the light."
2. **Boss checkpoint:** if you die after the final wave starts, TRY AGAIN restarts at the forecourt. The wells are restored, the hammer is lit, you have 200 HP, and the forecourt crystals are fresh. Target: ≤ 10 s to the failed spot (U6).
3. **Shards collected before death are kept** (already true) and can buy a blessing reroll next victory.
4. **Mercy after 3 losses** in the same arena: an optional "Kindled start" (+250 start radius, one +60 crystal at the spawn). It's offered and never forced (M8, K2).

---

## 4. Codex briefs (§5 template)

### 4.1 Arena 1: Sanctuary

```
LEVEL:          A1 "Sanctuary", Light Warrior, modules 3.1 + 3.9
MOMENT:         M0 (first 60 s) + M1 (first session)
THE IDEA:       Strike, and the light grows.
FANTASY:        I step out of the light, strike a shadow, and watch safety spread from my blade.
BEATS:          I - one dormant imp at the STRIKE rune; a hit makes the circle pulse outward.
                D - wells: 2 then 3 imps, each well's restoration throws the light further.
                T - after the 2nd well the light recedes when you idle (12 cm/s); the 3rd well
                    and the temple sit at the edge, so you must keep hitting or step into dark.
                C - hammer kindling (3 imps), then Sovereign phase I (600 HP): read the ring,
                    step out, punish the recovery.
FIRST SAFE CASE: imp alone at (910,-260) inside the light, 1.0 s intro windup, wakes at
                900 cm or 8 s; darkness drain first felt as 10 HP/s against 200 HP (20 s margin);
                hammer first swung at 3 kindling imps, not the boss; Sovereign P1 gets a 2.2 s
                arrival and a 1.4 s first tell, with no berserkers.
WEENIE:         temple at (0,2200), straight ahead from the spawn facing +Y; wells glow
                blue along gold seams; the goal is in view from second 0.
LOOPS:          radial arena around the circle; every well route returns through the centre;
                pillars at (700,±200) and (-350,±700) allow circling (C1).
DENSITY:        longest quiet stretch ≤ 12 s (a walk between wells with shards on the route).
VARIETY:        imp solo -> imp pair at the Spire/Dawn/Ash courts -> receding light -> hammer
                crowd -> boss: each beat changes the mix, the tool or the circle rule.
PEAK:           the Sovereign's fall with the hammer lit, in the last quarter; then the victory
                field bloom and a ≥ 30 s calm (result + blessing choice).
FAILURE:        cause + tip on screen within 1 s; result delay 1.2 s; boss checkpoint;
                mercy offer after 3 losses.
REPLAY:         well order = reward order (+60 / Light Surge / +120); par time; no-heal line.
MULTIPLAYER:    single-player.
THEME:          Old Earth node: a damaged Tartarian-resonance sanctuary; wells are node
                valves, the temple is the civic weapon, and the circle is the covenant field.
LEARNING:       Law of Resonance/Mirrors: the field answers bravery; Consent: an idle field
                recedes. Felt in combat, named on the result screen only.
CHECKS:         [auto] A1-A11 (§5.2); [bot] B1-B11 with the A1 targets: novice win 70-90%,
                first hit ≤ 10 s, first kill ≤ 30 s, outside-light share 15-35%.
THREE MOMENTS:  reveal - spawn view of temple and circle; set piece - the temple discharge
                clearing the kindling imps; smile - the circle blooming gold as the Sovereign falls.
```

### 4.2 Arena 2: Ashen Causeway

```
LEVEL:          A2 "Ashen Causeway", modules 3.1 + 3.9
MOMENT:         M1 -> M3 (first session into the middle)
THE IDEA:       Stone breaks the heavy slam.
FANTASY:        I outthink a brute by putting old stone between us, then crack it open.
BEATS:          I - one berserker alone in open ground: a big red ring, 1.2 s tell, step out.
                D - wells 1 and 2: berserker + imps, so target choice matters (clear fodder,
                    dodge the heavy).
                T - the 3rd well behind CausewayWall_-1_0: a berserker pair; a wall between you
                    and the ring blocks the hit (the existing WorldStatic trace), so the causeway
                    breaks become the answer.
                C - Sovereign I+II at the forecourt; phase II's 4.3 m ring is the berserker
                    lesson made bigger.
FIRST SAFE CASE: berserker alone, no imps within 1500 cm, intro windup 1.2 s, 145 HP, and
                visible for ≥ 2 s before it wakes (1100 cm wake radius); walls shown on every
                route before the twist needs them.
WEENIE:         temple ahead from the spawn; warm ash-sun light (existing `LW_Sun` tint).
LOOPS:          the 9 m centre lane plus two 7 m breaks per side; well routes loop through
                breaks; no dead-end rooms (map builder comment).
DENSITY:        ≤ 12 s quiet; shards along the causeway.
VARIETY:        lone heavy (open) -> mixed crowd (open) -> heavy pair (walls) -> hammer crowd
                -> boss: space, mix and tool change each beat.
PEAK:           phase-II Sovereign with the hammer refreshed at the transition; calm after.
FAILURE:        as A1; a berserker death tip names the wall trick.
REPLAY:         well order; blessing chosen after A1 changes the approach (Swift Step vs Wide Light).
MULTIPLAYER:    single-player.
THEME:          a broken causeway of the node grid; the walls are old conduit stone.
LEARNING:       Law of Mind: "fear narrows movement; clarity creates openings"
                (GAME_SYSTEMS_LILA_PROGRESSION.md, Berserker row).
CHECKS:         [auto] A1-A11; [bot] novice win 55-80%; first-meeting damage from the berserker
                ≤ 20 HP median; ≥ 30% of berserker slams in the twist well resolve hit=0
                because of a wall.
THREE MOMENTS:  reveal - the causeway walls framing the temple; set piece - two berserkers
                slamming harmlessly into stone; smile - the first counter-crit on a berserker.
```

### 4.3 Arena 3: Crown Bastion

```
LEVEL:          A3 "Crown Bastion", modules 3.1 + 3.9, M4
MOMENT:         M3 -> M4 (the long middle into the final exam)
THE IDEA:       Bait the slam, then punish.
FANTASY:        I dance through the heavies' rings and hit harder every time I read them right.
BEATS:          I - one berserker at the east pillars: the HUD counter card appears the first
                    time a quickstep evades a hit (existing 2 s window, 1.5x, +6 HP).
                D - wells 1 and 2: berserker pairs around paired pillars; circle the pillar,
                    bait, dodge, counter.
                T - the 3rd well at the southern threshold (0,-2000): guards stand INSIDE the
                    well, so restoration halts (existing contest rule); bait them out past
                    420 cm and the ring resumes.
                C - full Sovereign 1100 HP with guards; nothing new; every skill of the run.
FIRST SAFE CASE: nothing new is dangerous here; the counter is taught on one berserker alone
                (0.95 s tell); the lure twist uses a rule shown in A1's title text and HUD.
WEENIE:         temple from the spawn; threshold pillars (±470,-2450) mark the far well.
LOOPS:          three pillar pairs per flank = circling blocks (C1, M3); wings at (±1600,-900)
                give cover with two exits.
DENSITY:        ≤ 12 s quiet.
VARIETY:        lone heavy (pillars) -> heavy pairs (pillars) -> guarded well (threshold lure)
                -> hammer crowd -> boss.
PEAK:           the run's highest intensity at the Sovereign's phase II, in the last quarter.
FAILURE:        boss checkpoint puts you back at the forecourt in ≤ 10 s.
REPLAY:         run par time; no-hit boss; blessing builds.
MULTIPLAYER:    single-player.
THEME:          the node's crown: the defensive ring of the old grid.
LEARNING:       Law of Mirrors: "what arrives can be reflected cleanly" - the counter turns the
                enemy's own commitment into light.
CHECKS:         [auto] A1-A11; [bot] novice win 40-70% first try, ≥ 85% within 3 tries;
                counters landed per run ≥ 2 median for the dodge probe.
THREE MOMENTS:  reveal - the bastion pillars around the far threshold well; set piece -
                luring two guards out of the well as it relights; smile - the final counter
                that drops the Sovereign.
```

### 4.4 Finale: Corruption Sovereign (Crown Bastion forecourt)

```
LEVEL:          A3-BOSS "Corruption Sovereign", forecourt (0,1540), M4 + M5
MOMENT:         M4 climax and boss, then M5 the end
THE IDEA:       Read the ring, punish the opening.
FANTASY:        With the hammer of the old world, I break the thing that held this node.
BEATS:          I - kindling: 6 s after the hammer, 2 imps + 1 berserker (1.0 s previews); try
                    the hammer.
                D - Sovereign P1 (2.2 s arrival): 3.15 m ring, 1.22 s tell, 2.0 s exposed x1.25;
                    2 imps + 1 berserker guards.
                T - at 50%: 1.4 s halt/flare (existing), 4.3 m ring, 1.05 s tell, 1.65 s exposed;
                    2 imp guards with 1.5 s previews; the hammer refreshes +15 s.
                C - last 25%: no new adds; the player's dance vs the ring.
FIRST SAFE CASE: met already in A1 (P1) and A2 (P2); nothing new at the exam (A2 rule).
WEENIE:         the temple crown behind the boss; the boss health/phase bar in the HUD.
LOOPS:          forecourt rings at (0,0), (±420,220) relative to the centre; open circling
                space; no walls in the ring's footprint.
DENSITY:        rest window every 2.7-3.2 s (windup + cooldown), well inside the 12 s rule.
VARIETY:        P1 alone-ish -> P2 enraged + guards -> duel.
PEAK:           the Sovereign's fall; sustain 3-5 s (death burst, 1.45 s light, then the field
                bloom); then ≥ 30 s of calm: victory field, result, stats, the run's law named.
FAILURE:        checkpoint at the forecourt, hammer lit, 200 HP, ≤ 10 s to action;
                cause + tip ("Leave the ring, then strike while it's EXPOSED").
REPLAY:         boss par; no-hit medal; blessing builds.
MULTIPLAYER:    single-player.
THEME:          the Sovereign as the control pressure made visible; its defeat relights the
                node circuit (Old Earth rule: restoration, not gore; it bursts into light).
LEARNING:       Remembering: the full field answers the warrior who learned every law this run.
CHECKS:         [auto] A5 cap ≤ 5 awake; A9 rest ≤ 12 s, tells ≥ 1.05 s; boss HP 600/850/1100
                monotonic. [bot] the final wave is the per-run intensity peak in ≥ 60%
                of runs; stand-still loses 100%; the hammer is active for ≥ 60% of boss time.
THREE MOMENTS:  reveal - the Sovereign rising behind the temple (2.2 s preview);
                set piece - the phase-II flare and ring; smile - the gold field
                bloom and "Light flows through the node again."
```

---

## 5. Change list

All paths are under `engine/Source/LightWarrior/` unless noted. "New" means a
field or function that doesn't exist yet. Every value is a candidate to be tuned
by §5.3.

### 5.1 Code and data changes

| # | File | Field / location | Now | Proposed | Rule |
|---|---|---|---|---|---|
| C1 | `Private/ShadowEnemy.cpp:205` | ShadowImp `AttackWindupSeconds` | 0.48 | **0.55** | U5, §4 floor 0.5 s |
| C2 | `Public/ShadowEnemy.h` | new `IntroWindupSeconds` (float, 0 = off) and `IntroAttacksRemaining` (int) | — | used as `max(windup, IntroWindupSeconds)` for the first N attacks; set by GameMode: Imp 1.0 ×2 (A1), Berserker 1.2 ×2 (A2), Sovereign 1.4 ×1 (A1) | U3, §4 "1 s while introducing" |
| C3 | `Public/ShadowEnemy.h`, `Private/ShadowEnemy.cpp` `Tick` | new `WakeRadius` (float, 0 = always awake); dormant enemies idle until the player is within the radius, the wake timer fires, or the GameMode wakes them; on waking, `BeginPressurePreview(0.8f)` | always pursue | sentinel 900 cm / 8 s; roamers 1400 cm; A2/A3 intro berserker 1100 cm | U3, L1, relax windows |
| C4 | `Private/LightWarriorGameMode.cpp:383` | well-defender spawn point | `Well + TowardOrigin*660` (behind the player) | `Well - TowardOrigin*560`, projected to navmesh (fall back to the tangent side if off-mesh) | U5, N4 |
| C5 | `Private/LightWarriorGameMode.cpp` after each `SpawnPressureEnemy` in `SpawnLightWellPressure` | spawn preview | none | `Enemy->BeginPressurePreview(1.0f)` | U5, C5 |
| C6 | `Public/LightWarriorCampaign.h` | new `struct FArenaSpec` table, one row per arena: opening imps/berserkers, wake radii, per-well imps/berserkers, purify seconds, reward tag, start/max radius, pressure-on-well index, boss HP, `bBossPhaseTwo`, guards P1/P2, awake cap, kindling mix | counts derived from `+= CampaignLevel` | the values in §3.4 | U1, U11, 3.9 caps |
| C7 | `Private/LightWarriorGameMode.cpp:37-40, 236-252, 330-332, 384` | remove the `CampaignLevel` scaling, the berserker sentinel (line 237) and the `Index % 3` berserker ring; read `FArenaSpec` | see §1.5 | see §3.4 | U3, U11 |
| C8 | `Public/LightWarriorGameMode.h` | new `MaxAwakeEnemies` (from the spec: 3/4/5 at wells, 3/4/5 in the finale); extras wait dormant at the circle edge and wake FIFO | uncapped | as spec | 3.1 "cap melee rushers", 3.9 budget |
| C9 | `Public/LightWarriorCharacter.h:225` | `StrikeExpansionAmount` | 95 | **30** | circle hook, U12 |
| C10 | `Public/LightWell.h:95` | `CircleExpansionOnPurified` | 360 | **220** | circle hook |
| C11 | `Public/SacredCircle.h:68-74` | `MinRadius` / `MaxRadius` / `PassiveDarknessPressurePerSecond` | 800 / 3000 / 0 | 1000 / per arena **2400 / 2700 / 2900** / 0 at start, set to **12 cm/s** by GameMode after the well named in the spec (A1: 2nd; A2/A3: 1st) | hook ("passivity shrinks it"), `GAME_DESIGN.md` test 1 |
| C12 | `Private/LightWarriorGameMode.cpp` `TryStartFinalWave` (line ~447) | new `FinalWaveDelayAfterHammerSeconds` | 0 | **6.0**; during the delay spawn the spec's kindling mix at the forecourt edge with a 1.0 s preview | L5, U2 twist ≠ conclude |
| C13 | `Private/ShadowEnemy.cpp:176` + new `bAllowPhaseTwo` | Sovereign `MaxHealth`, phase II | 1100, always | **600 / 850 / 1100**; phase II off in A1 | M4 across the run |
| C14 | `Public/LightWarriorGameMode.h:121-124` (`FinalWaveImpCount`, `FinalWaveBerserkerCount`) and the P2 guards at lines 536-548 | guards | 2+L imps, 1+L B; +2 imps at P2 | from the spec: A1 2i/0B, P2 none; A2 2i/0B, P2 2i; A3 2i/1B, P2 2i | 3.1 cap |
| C15 | `Private/LightWarriorGameMode.cpp` `UpdateFinalWave`, at the phase-2 branch | hammer refresh | none | `Character->GrantThunderHammer(15.0f)` on the phase-II transition | C2 push-forward; U12 (no power drop at the peak) |
| C16 | `Private/LightWarriorGameMode.cpp:262-273` `SpawnHealingSupplies` | supply layout | +25 spawn, well tiers by index, (500,1700)+120, (-850,450)+60 | keep +25 at the spawn (safe first case); per-well reward from the spec tag; move (-850,450)+60 to the forecourt (-600,1500); keep (500,1700)+120 | reward before door, 3.9 |
| C17 | `Private/LightWell.cpp` `CompletePurification` + `WellLabel` | reward preview and payout | label "FIELD EXPANDS" after | show the spec's reward tag ("+60 LIFE", "LIGHT SURGE", "+120 LIFE") on the label while unpurified; LIGHT SURGE = `ExpandFromCombat(250)` + 3 `SpawnLightShard` | 3.9 |
| C18 | `Public/LightWarriorCharacter.h` + `TakeDamage` | new `LastDamageSource` (enum: Imp/Berserker/Sovereign/Darkness/Fall) | — | set on every damage event | M8 |
| C19 | `Private/LightWarriorShellWidget.cpp:174-175` | failure copy | "The shadows held the node - this time." | keep the title; add the cause line + one tip from the table in §3.7 | U6, M8, K1 |
| C20 | `Private/LightWarriorShellSubsystem.cpp:109` | result delay | 2.2 s | **1.2 s** | §4 back in play ≤ 3 s |
| C21 | `Public/LightWarriorRunFlowSubsystem.h` + `ShellSubsystem::RetryRun` | new `bRetryAtBossCheckpoint`; on load call a new `ALightWarriorGameMode::RestoreBossCheckpoint()` (production twin of `ForceObjectivesCompleteForAutomation`) that also activates the temple and grants the hammer | full reload | checkpoint if `bFinalWaveStarted` at death | U6 ≤ 10 s |
| C22 | `Public/LightWarriorRunFlowSubsystem.h` | new `RunBlessings` (bitmask), `FailuresThisArena` (int) | — | blessing choice on the victory screen (2 of 4, reroll 3 Shards); mercy offer at 3 failures | 3.9, M8, K2 |
| C23 | `Private/LightWarriorHUD.cpp:86-92` | `LIGHT x/45 SHARDS x/3` panel | shown, with no player action | remove; show Shards on the victory/blessing screen only | K2, Lila teaching dial |
| C24 | `Public/LightWarriorGameMode.h:118` `FinalWaveDurationSeconds` | final-wave defeat clock | 100 s | **pending Q4**; if kept, show it in the boss bar | K2 |

Map changes: none are needed for arenas 1-3. The twist wells and cover already
exist. Don't regenerate `L_LightWarrior_Arena.umap`; its SHA-256 is pinned in
`tools/ue-build-campaign.py`.

### 5.2 [auto] checks to add

Add a new native test file: `engine/Source/LightWarrior/Private/Tests/LightWarriorLevelContractTests.cpp`,
`"LightWarrior.Level.*"`. It reads the `FArenaSpec` table and configures real
`AShadowEnemy` instances in a transient world, as the existing tests do.

| ID | Test | Target | Today |
|---|---|---|---|
| A1 | `TelegraphFloor`: every archetype/phase `AttackWindupSeconds` ≥ 0.50; every intro windup ≥ 1.0 | pass | **fails** (imp 0.48) |
| A2 | `SafeStart`: at t=0 no awake enemy; the nearest dormant enemy ≥ 1200 cm from `PlayerStart (-420,0)`; the intro enemy is the only one with wake radius ≥ its distance | pass | **fails** (7 awake) |
| A3 | `FirstMeetingSolo`: in the intro encounter of each archetype, no other archetype and ≤ 1 enemy total | pass | **fails** (imp + berserker) |
| A4 | `SpawnTell`: every spawn path sets preview ≥ 0.8 s (≥ 0.5 hard); well defenders spawn on the far side (`dot(spawn - well, well) > 0`) and ≥ 500 cm from the well centre | pass | **fails** |
| A5 | `MeleeCap`: per encounter awake ≤ spec cap; finale ≤ 5 including the boss | pass | **fails** (Crown 8 + 2) |
| A6 | `ContextVariety` (U11): consecutive encounters in an arena differ in ≥ 2 of {mix, space tag, reward/tool} | pass | **fails** |
| A7 | `RewardBeforeDoor`: the 3 wells carry ≥ 2 distinct reward tags; each tag is shown pre-commit | pass | **fails** (1 type) |
| A8 | `CircleBudget`: `(MaxRadius - StartingRadius) / StrikeExpansionAmount` ≥ 30 hits; temple distance (2200) > `StartingRadius + 3 × CircleExpansionOnPurified` | pass | **fails** (≈17 hits; 1400 + 1080 = 2480 > 2200) |
| A9 | `BossExam`: rest gap (windup + cooldown) ≤ 12 s in every phase; boss HP strictly rises A1 < A2 < A3; every archetype in a finale was met earlier in that arena or run | pass | partial |
| A10 | `RetryFast`: result delay ≤ 1.5 s; the checkpoint flag restores wells, temple and hammer | pass | **fails** |
| A11 | `SupplyPlacement`: each supply ≥ 250 cm from every defender spawn; exactly one reward per well | pass | n/a |

Also add a Python map lint, `tools/ue-lint-arena.py` (run through
UnrealEditor-Cmd like the builders). For each map it prints one line (the
contract §4 report): well distances from the centre vs `StartingRadius`, the
temple distance, route-to-well wall crossings, pillar circling blocks, and the
supply count. It exits non-zero if a well or spawn is off-navmesh (3.9: "guarantee
the path first").

### 5.3 [bot] checks to add

Add a new summarizer, `tools/level-report.mjs`. It reads `captures/ue-loop/*.log`:
`LW_NORMAL_INPUT_SAMPLE`, `LW_PLAYER_DAMAGE`, `LW_ENEMY_WINDUP`,
`LW_SANCTUARY_ENCOUNTER`, `LW_SOVEREIGN_PHASE`, plus new markers `LW_WELL_PURIFIED
t=`, `LW_ENEMY_WAKE`, `LW_DEATH cause=`. Add a new `-CombatProbe novice` to
`tools/ue-loop.ps1` / `LightWarriorNormalInputProof.cpp`: 350 ms reaction delay,
dodges 50% of observed tells, no counter timing. Run ≥ 20 runs per arena per probe
(contract evidence rule), and report checked / bot-played / human-played separately.

| ID | Measure | Target |
|---|---|---|
| B1 | Win rate, first attempt | novice: A1 70-90%, A2 55-80%, A3 40-70%; dodge ≥ 95%; passive 0% |
| B2 | Intensity per run (damage events + windups within 600 cm, 20 buckets); peak position | peak in the last quarter in ≥ 50% of runs (endsHigh); the finale is the highest bucket in ≥ 60% |
| B3 | Relax after each `LW_WELL_PURIFIED` | ≥ 6 s with no windup within 600 cm in ≥ 70% of runs |
| B4 | First-meeting damage (damage from an archetype during its first 10 s awake) | median ≤ 20 HP |
| B5 | M0 timing | first connecting strike ≤ 10 s, first kill ≤ 30 s after `StartRun` (median) |
| B6 | Share of run time outside the circle; circle at max before temple unlock | 15-35%; < 20% of runs |
| B7 | Death clustering (novice) | ≥ 80% of deaths within 900 cm of a well or the forecourt |
| B8 | Failure → control; boss death → back at the forecourt | ≤ 3 s; ≤ 10 s |
| B9 | Lost time (no progress, no combat, speed < 100 cm/s) | ≤ 5% |
| B10 | Novice run length | A1 2.5-4 min, A2 3-4.5, A3 3.5-5 |
| B11 | Stand-still / camper (strikes inside the light, never visits wells) | never wins; hammer active ≥ 60% of boss time |
| B12 | Twist uptake: A2 wall-blocked slams (`LW_ENEMY_RESOLVE hit=0` with a wall) in the twist well; A3 guards lured out (contest 1→0 without the guard dying) | ≥ 30% of slams; ≥ 1 per run median |

Then the **[human]** protocol from contract §5: can they name each arena's idea
(Q2)? Did they read the ring and find the exposed window without coaching? Where
were they confused? The Nix test (Q3).

---

## 6. Open questions for the owner

1. **A boss in every arena?** Today every arena ends with the same full Sovereign. This plan keeps a Sovereign everywhere but scales it: P1 only at 600 HP → P1+P2 at 850 → full 1100 with guards. The other option is a Sovereign only at the end of Crown, with arenas 1-2 ending on the hammer kindling.
2. **Is a run the three arenas in a row?** Blessings and the checkpoint assume it is. CHOOSE ARENA can stay fully open (your "no locked content" rule), and blessings would then apply only to runs started from arena 1.
3. **Berserker moves to arena 2.** `FIRST_FIVE_MINUTES.md` wants the imp/berserker contrast within 5 minutes. A novice reaches arena 2 at about 3-4 min. OK, or should it be introduced alone at Sanctuary's 3rd well instead?
4. **Clocks:** keep the 240/270/300 s run clock and the 100 s final-wave defeat? The plan uses the receding circle as the anti-stall force, which the design docs call for, and suggests dropping the final-wave clock or at least showing it (K2).
5. **Turning on circle recession** (12 cm/s once the twist starts) changes the feel of every arena. Confirm it's the "passivity shrinks the light" you want.
6. **Boss checkpoint:** does restarting at the forecourt take away too much of the stakes? Or should it only unlock after the first boss death?
7. **Healing economy:** move the (-850,450) +60 crystal to the forecourt and make each well's reward visible and different (Light Surge)? This touches your approved supply layout.
8. **Blessings and Shards:** keep blessings in memory only (no save change, as your campaign packet required)? Or let Shards persist as a meta currency (a save change)?
9. **Difficulty for Nix:** are the novice win-rate targets in B1 the right bar?
10. **Naming:** remove the `LIGHT/45 SHARDS/3` HUD panel so combat stays wordless (Lila teaching dial), and show resources only on the result/blessing screen?
11. **Next enemy family:** after this pass, should arena 4 bring the first non-melee piece (Suppressor, which shrinks the circle) to fix the all-melee chess board?
