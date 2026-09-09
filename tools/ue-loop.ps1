param(
  [string]$Name = "iteration",
  [string]$Scenario = "first-playable",
  [ValidateSet('Sanctuary', 'AshenCauseway', 'CrownBastion')][string]$Arena = 'Sanctuary',
  [ValidateSet('route', 'passive', 'dodge', 'straight', 'hold')][string]$CombatProbe = 'route',
  [int]$ShotDelaySeconds = 6,
  [int]$QuitDelaySeconds = 2,
  [ValidateRange(0, 100000)][int]$ProfileFrames = 0,
  [switch]$SkipBuild
)

$ErrorActionPreference = "Stop"

$projectRoot = Split-Path -Parent $PSScriptRoot
. (Join-Path $PSScriptRoot 'ue-evidence.ps1')
$sourceBefore = Get-LWSourceIdentity $projectRoot
$captureRoot = Join-Path $projectRoot "captures\ue-loop"
$reviewPath = Join-Path $captureRoot "latest-review.md"
$latestEvidencePath = Join-Path $captureRoot "latest-evidence.json"

New-Item -ItemType Directory -Force -Path $captureRoot | Out-Null

$captureOutput = & (Join-Path $PSScriptRoot "ue-capture.ps1") -Name $Name -Scenario $Scenario -Arena $Arena -CombatProbe $CombatProbe -ShotDelaySeconds $ShotDelaySeconds -QuitDelaySeconds $QuitDelaySeconds -ProfileFrames $ProfileFrames -SkipBuild:$SkipBuild
$capture = @($captureOutput | Where-Object { $_ -is [pscustomobject] -and $_.PSObject.Properties["screenshot"] } | Select-Object -Last 1)[0]
if (!$capture -and $captureOutput) {
  $capture = $captureOutput | Select-Object -Last 1
}

$logText = if ($capture.log -and (Test-Path $capture.log)) { Get-Content -LiteralPath $capture.log -Raw } else { "" }
$logLines = if ($logText) { $logText -split "`r?`n" } else { @() }
$rawWarningLines = @($logLines | Where-Object { $_ -match ":\s*Warning:" })
$rawErrorLines = @($logLines | Where-Object { $_ -match ":\s*Error:" -or $_ -match "LogTemp: Error " })
$ignoredPatterns = @(
  "LogEditorDataStorageUI: Warning:",
  "LogEnhancedInput: Warning:",
  "LogConsoleManager: Warning: Console variable 'r.MotionVectorSimulation'",
  "UE::UnifiedErrorTest",
  "LogTemp: FError that has been",
  "LogCore: Warning: UTS: Unreal Trace Server process returned",
  "LogWindows: Failed to load 'aqProf.dll'",
  "LogWindows: Failed to load 'VtuneApi.dll'",
  "LogWindows: Failed to load 'VtuneApi32e.dll'",
  "LogWindows: Failed to load 'WinPixGpuCapturer.dll'"
)

function Test-IgnoredLogLine {
  param([string]$Line)
  foreach ($pattern in $ignoredPatterns) {
    if ($Line -like "*$pattern*") {
      return $true
    }
  }
  return $false
}

$actionableWarningLines = @($rawWarningLines | Where-Object { !(Test-IgnoredLogLine $_) })
$actionableErrorLines = @($rawErrorLines | Where-Object { !(Test-IgnoredLogLine $_) })
# The renamed LWCap.exe capture binary returns exit code 1 even after an orderly
# engine shutdown. Treat a run as cleanly exited when the engine logged its
# shutdown marker; an external kill or crash never writes "LogExit: Exiting.".
$cleanExit = ($capture.exit_code -eq 0) -or (($capture.exit_code -eq 1) -and ($logText -match "LogExit: Exiting\."))
$warningCount = $rawWarningLines.Count
$errorCount = $rawErrorLines.Count
$actionableWarningCount = $actionableWarningLines.Count
$actionableErrorCount = $actionableErrorLines.Count
$pressurePreviewVisible = $null
$combatReadabilityScenario = $Scenario -eq "combat-readability"
$thunderHammerScenario = $Scenario -eq "thunder-hammer"
$firstTempleRunScenario = $Scenario -eq "first-temple-run"
$firstTempleRunProofScenario = $Scenario -eq "first-temple-run-proof"
$firstTempleRunRouteProofScenario = $Scenario -eq "first-temple-run-route-proof"
$firstTempleRunPacedProofScenario = $Scenario -eq "first-temple-run-paced-proof"
$failureStateScenario = $Scenario -eq "failure-state"
$routeProofCompleted = $logText -match "LW_ROUTE_PROOF_COMPLETE"
$failureProofTriggered = $logText -match "LW_FAILURE_PROOF_TRIGGERED"
$failureProofCompleted = $logText -match "LW_FAILURE_PROOF_COMPLETE"
$failureHealth = $null
$failureDamageTaken = $null
$failureDamageEvents = 0
if ($logText -match "LW_FAILURE_PROOF_COMPLETE health=([0-9]+(?:\.[0-9]+)?) max=([0-9]+(?:\.[0-9]+)?) damage=([0-9]+(?:\.[0-9]+)?) damage_events=([0-9]+)") {
  $failureHealth = [double]$Matches[1]
  $failureDamageTaken = [double]$Matches[3]
  $failureDamageEvents = [int]$Matches[4]
}
$failureRequirementMet = !$failureStateScenario -or ($failureProofTriggered -and $failureProofCompleted -and $failureHealth -ne $null -and $failureHealth -le 0.0 -and $failureDamageEvents -ge 1)
$routeClearSeconds = $null
if ($logText -match "LW_ROUTE_PROOF_COMPLETE elapsed=([0-9]+(?:\.[0-9]+)?)") {
  $routeClearSeconds = [double]$Matches[1]
}
$combatGateStartedCount = ([regex]::Matches($logText, "LW_COMBAT_GATE_STARTED")).Count
$combatGateCompletedCount = ([regex]::Matches($logText, "LW_COMBAT_GATE_COMPLETE")).Count
$shardPickupCount = ([regex]::Matches($logText, "LW_SHARD_PICKUP")).Count
$templeOfferingSpent = $logText -match "LW_TEMPLE_OFFERING_SPENT"
$finalWaveSovereignSpawnCount = ([regex]::Matches($logText, "LW_FINAL_WAVE_SOVEREIGN spawned=1")).Count
$startTutorialDressingSpawned = $logText -match "LW_START_TUTORIAL_DRESSING steps=3"
$victoryFieldPayoffSpawned = $logText -match "LW_VICTORY_FIELD_PAYOFF spawned=1"
$locatorTargets = @([regex]::Matches($logText, "LW_HUD_OBJECTIVE_LOCATOR target=([A-Z]+)") | ForEach-Object { $_.Groups[1].Value } | Select-Object -Unique)
$locatorRequirementMet = !$firstTempleRunPacedProofScenario -or ($locatorTargets -contains "WELL" -and $locatorTargets -contains "TEMPLE")
$finalLight = $null
$finalCourage = $null
$finalShards = $null
$finalAether = $null
$finalHealth = $null
$finalMaxHealth = $null
$finalDamageTaken = $null
$damageEventCount = 0
$inputMoveSamples = 0
$inputHoldSeconds = $null
$inputCombatActions = 0
$inputOfferingActions = 0
$inputSurvivalActions = 0
$survivalPressureApplied = $logText -match "LW_SURVIVAL_PRESSURE_APPLIED"
if ($logText -match "LW_ROUTE_RESOURCES light=([0-9]+(?:\.[0-9]+)?) courage=([0-9]+(?:\.[0-9]+)?) shards=([0-9]+(?:\.[0-9]+)?) aether=([0-9]+(?:\.[0-9]+)?)") {
  $finalLight = [double]$Matches[1]
  $finalCourage = [double]$Matches[2]
  $finalShards = [double]$Matches[3]
  $finalAether = [double]$Matches[4]
}
if ($logText -match "LW_ROUTE_SURVIVAL health=([0-9]+(?:\.[0-9]+)?) max=([0-9]+(?:\.[0-9]+)?) damage=([0-9]+(?:\.[0-9]+)?) damage_events=([0-9]+)") {
  $finalHealth = [double]$Matches[1]
  $finalMaxHealth = [double]$Matches[2]
  $finalDamageTaken = [double]$Matches[3]
  $damageEventCount = [int]$Matches[4]
}
if ($logText -match "LW_ROUTE_INPUT move_samples=([0-9]+) hold_seconds=([0-9]+(?:\.[0-9]+)?) combat_actions=([0-9]+) offering_actions=([0-9]+) survival_actions=([0-9]+)") {
  $inputMoveSamples = [int]$Matches[1]
  $inputHoldSeconds = [double]$Matches[2]
  $inputCombatActions = [int]$Matches[3]
  $inputOfferingActions = [int]$Matches[4]
  $inputSurvivalActions = [int]$Matches[5]
}
$evidencePath = Join-Path $captureRoot "$Name-$($capture.timestamp)-evidence.json"
$inputTranscriptPath = Join-Path $captureRoot "$Name-$($capture.timestamp)-input-transcript.json"
$inputTranscript = @()
foreach ($line in $logLines) {
  if ($line -notmatch "LW_(?:INPUT_ACTION|PLAYER_INPUT_ACTION)\s+([a-z_]+)\s*(.*)$") {
    continue
  }

  $action = $Matches[1]
  $detailText = $Matches[2]
  $details = [ordered]@{}
  foreach ($vectorMatch in [regex]::Matches($detailText, "(target|location)=(V\([^)]+\))")) {
    $details[$vectorMatch.Groups[1].Value] = $vectorMatch.Groups[2].Value
  }
  foreach ($pairMatch in [regex]::Matches($detailText, "([a-z_]+)=([^ ]+)")) {
    $key = $pairMatch.Groups[1].Value
    if ($key -eq "target" -or $key -eq "location") {
      continue
    }
    $valueText = $pairMatch.Groups[2].Value
    $numericValue = 0.0
    if ([double]::TryParse($valueText, [System.Globalization.NumberStyles]::Float, [System.Globalization.CultureInfo]::InvariantCulture, [ref]$numericValue)) {
      $details[$key] = $numericValue
    } else {
      $details[$key] = $valueText
    }
  }

  $inputTranscript += [pscustomobject]@{
    action = $action
    details = [pscustomobject]$details
    source = ($line -replace "^.*LogTemp:\s*Display:\s*", "")
  }
}
$inputTranscriptWritten = $false
if ($inputTranscript.Count -gt 0) {
  $inputTranscript | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $inputTranscriptPath
  $inputTranscriptWritten = Test-Path $inputTranscriptPath
}
$inputTranscriptRequirementMet = !$firstTempleRunPacedProofScenario -or ($inputTranscriptWritten -and $inputTranscript.Count -ge 10)
$routePacingWindowMet = $routeClearSeconds -ne $null -and $routeClearSeconds -ge 150.0 -and $routeClearSeconds -le 190.0
$combatGateRequirementMet = !$firstTempleRunPacedProofScenario -or ($combatGateStartedCount -ge 3 -and $combatGateCompletedCount -eq $combatGateStartedCount)
$resourceRequirementMet = !$firstTempleRunPacedProofScenario -or ($shardPickupCount -ge 3 -and $templeOfferingSpent -and $finalAether -ne $null -and $finalAether -ge 1.0)
$survivalRequirementMet = !$firstTempleRunPacedProofScenario -or ($survivalPressureApplied -and $damageEventCount -ge 1 -and $finalHealth -ne $null -and $finalHealth -ge 120.0)
$inputRequirementMet = !$firstTempleRunPacedProofScenario -or ($inputMoveSamples -ge 100 -and $inputHoldSeconds -ne $null -and $inputHoldSeconds -ge 120.0 -and $inputCombatActions -ge 6 -and $inputOfferingActions -ge 1 -and $inputSurvivalActions -ge 1)
$routeScenarioNeedsCompletion = $firstTempleRunRouteProofScenario -or $firstTempleRunPacedProofScenario
$result = if ($capture.screenshot_exists -and $cleanExit -and $actionableErrorCount -eq 0 -and (!$routeScenarioNeedsCompletion -or $routeProofCompleted) -and (!$firstTempleRunPacedProofScenario -or ($routePacingWindowMet -and $combatGateRequirementMet -and $resourceRequirementMet -and $survivalRequirementMet -and $inputRequirementMet -and $inputTranscriptRequirementMet -and $locatorRequirementMet)) -and $failureRequirementMet) { "captured" } else { "needs_rework" }
$firstLoopVisible = $null
$objectiveCompleted = if ($routeProofCompleted) { $true } else { $null }
$attackTellVisible = $null
$hitFeedbackVisible = $null
$templeRouteVisible = $null
$highestImpactNextFix = if ($firstTempleRunScenario) {
  "Tune final-wave feel through play: adjust enemy timing, hammer duration, pickup rewards, and victory timing after a full manual run."
} elseif ($firstTempleRunProofScenario) {
  "Replace teleport-driven proof movement with route-playback evidence, then tune real traversal time, pressure, and resource pickups against a 3-minute target."
} elseif ($firstTempleRunRouteProofScenario) {
  "Tune the real 3-minute route: reduce dead travel, balance outside-circle pressure, add input-recorded combat beats, and measure clear time against target."
} elseif ($firstTempleRunPacedProofScenario) {
  "Run a visible recorded manual playtest, compare its transcript against this paced baseline, then tune hesitation points, route readability, pickups, pressure, and hammer timing."
} elseif ($thunderHammerScenario) {
  "Wire production SFX for temple activation, hammer slam, and field surge so the bold beat is felt as well as seen."
} elseif ($combatReadabilityScenario) {
  "Move from primitive combat actors to generated/approved hero and shadow silhouettes while keeping attack tells and hit feedback readable."
} elseif ($failureStateScenario) {
  "Playtest failure recovery manually: confirm the collapsed-field screen is readable, then tune restart timing for human players."
} else {
  "Make combat readable under pressure: enemies need attack tells, hit feedback, and a clearer damage/death reaction when Light Strike lands."
}
$assessment = New-LWEvidenceAssessment -Scenario $Scenario -Result $result -Capture $capture -SourceBefore $sourceBefore -SourceAfter (Get-LWSourceIdentity $projectRoot) -BuiltThisRun (!$SkipBuild) -LogText $logText
if ($assessment.quality.boots -eq 'fail') { $result = 'needs_rework' }
$evidence = [pscustomobject]@{
  assessment = $assessment
  game_id = "light-warrior"
  scenario = $Scenario
  arena = $Arena
  build = "ue5-development-editor"
  result = $result
  capture = @{
    screenshot = $capture.screenshot
    screenshot_exists = $capture.screenshot_exists
    log = $capture.log
    summary = $capture.summary
    input_transcript = if ($inputTranscriptWritten) { $inputTranscriptPath } else { $null }
    exit_code = $capture.exit_code
    clean_exit = $cleanExit
  }
  metrics = @{
    raw_warnings = $warningCount
    raw_errors = $errorCount
    actionable_warnings = $actionableWarningCount
    actionable_errors = $actionableErrorCount
    objective_completed = $objectiveCompleted
    first_loop_visible = $firstLoopVisible
    pressure_preview_visible = $pressurePreviewVisible
    attack_tell_visible = $attackTellVisible
    hit_feedback_visible = $hitFeedbackVisible
    temple_route_visible = $templeRouteVisible
    route_clear_seconds = $routeClearSeconds
    target_clear_seconds = 180.0
    route_pacing_window_met = $routePacingWindowMet
    combat_gates_started = $combatGateStartedCount
    combat_gates_completed = $combatGateCompletedCount
    combat_gate_requirement_met = $combatGateRequirementMet
    shard_pickups = $shardPickupCount
    temple_offering_spent = $templeOfferingSpent
    final_wave_sovereign_spawns = $finalWaveSovereignSpawnCount
    start_tutorial_dressing_spawned = $startTutorialDressingSpawned
    victory_field_payoff_spawned = $victoryFieldPayoffSpawned
    resource_requirement_met = $resourceRequirementMet
    final_light = $finalLight
    final_courage = $finalCourage
    final_shards = $finalShards
    final_aether = $finalAether
    survival_pressure_applied = $survivalPressureApplied
    damage_events = $damageEventCount
    final_health = $finalHealth
    final_max_health = $finalMaxHealth
    total_damage_taken = $finalDamageTaken
    survival_requirement_met = $survivalRequirementMet
    input_move_samples = $inputMoveSamples
    input_hold_seconds = $inputHoldSeconds
    input_combat_actions = $inputCombatActions
    input_offering_actions = $inputOfferingActions
    input_survival_actions = $inputSurvivalActions
    input_requirement_met = $inputRequirementMet
    input_transcript_actions = $inputTranscript.Count
    input_transcript_written = $inputTranscriptWritten
    input_transcript_requirement_met = $inputTranscriptRequirementMet
    locator_targets = $locatorTargets
    locator_requirement_met = $locatorRequirementMet
    failure_proof_triggered = $failureProofTriggered
    failure_proof_completed = $failureProofCompleted
    failure_health = $failureHealth
    failure_damage_taken = $failureDamageTaken
    failure_damage_events = $failureDamageEvents
    failure_requirement_met = $failureRequirementMet
    hud_blocks_action = $null
    world_edge_visible = $null
  }
  observations = @(
    "No visual inspection was performed by this script. Visual observations are unknown until a review references these artifacts.",
    "Log metrics describe the selected scenario. Staged route duration and injected survival events do not measure normal-play pacing or difficulty."
  )
  highest_impact_next_fix = $highestImpactNextFix
}

$evidence | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $evidencePath
$evidence | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $latestEvidencePath

$review = @"
# Light Warrior UE Loop Review

Generated: $(Get-Date -Format "yyyy-MM-dd HH:mm:ss")
Scenario: $Scenario
Evidence class: $($assessment.evidence_class)
Quality: boots=$($assessment.quality.boots); normal play / visual / feel / performance / player validation = unknown.
Source unchanged during run: $($assessment.source_unchanged_during_run)
Fixture limits: $($assessment.overrides -join '; ')

## Evidence

- Screenshot: $($capture.screenshot)
- Screenshot exists: $($capture.screenshot_exists)
- Exit code: $($capture.exit_code)
- Log: $($capture.log)
- Summary: $($capture.summary)
- Evidence JSON: $evidencePath
- Input transcript: $(if ($inputTranscriptWritten) { $inputTranscriptPath } else { "not written" })

## Measurements

- UE log warnings: $warningCount
- UE log errors: $errorCount
- Actionable warnings: $actionableWarningCount
- Actionable errors: $actionableErrorCount
- Objective completion log observed: $(if ($objectiveCompleted) { 'True (scenario log)' } else { 'Unknown' })
- First loop / pressure / attack tell / hit feedback / temple route visibility: Unknown (review required)
- Route clear seconds: $routeClearSeconds
- Target clear seconds: 180
- Route pacing window met: $routePacingWindowMet
- Combat gates started: $combatGateStartedCount
- Combat gates completed: $combatGateCompletedCount
- Combat gate requirement met: $combatGateRequirementMet
- Shard pickups: $shardPickupCount
- Temple offering spent: $templeOfferingSpent
- Final-wave Sovereign spawns: $finalWaveSovereignSpawnCount
- Start tutorial dressing spawned: $startTutorialDressingSpawned
- Victory field payoff spawned: $victoryFieldPayoffSpawned
- Resource requirement met: $resourceRequirementMet
- Final Light: $finalLight
- Final Courage: $finalCourage
- Final Shards: $finalShards
- Final Aether: $finalAether
- Survival pressure applied: $survivalPressureApplied
- Damage events: $damageEventCount
- Final health: $finalHealth
- Total damage taken: $finalDamageTaken
- Survival requirement met: $survivalRequirementMet
- Input move samples: $inputMoveSamples
- Input hold seconds: $inputHoldSeconds
- Input combat actions: $inputCombatActions
- Input offering actions: $inputOfferingActions
- Input survival actions: $inputSurvivalActions
- Input requirement met: $inputRequirementMet
- Input transcript actions: $($inputTranscript.Count)
- Input transcript written: $inputTranscriptWritten
- Input transcript requirement met: $inputTranscriptRequirementMet
- Locator targets: $($locatorTargets -join ", ")
- Locator requirement met: $locatorRequirementMet
- Failure proof triggered: $failureProofTriggered
- Failure proof completed: $failureProofCompleted
- Failure health: $failureHealth
- Failure damage taken: $failureDamageTaken
- Failure damage events: $failureDamageEvents
- Failure requirement met: $failureRequirementMet
- HUD blocks action: Unknown (review required)
- World edge visible: Unknown (review required)

## Review Checklist

- Does the hero spawn where expected?
- Is the floor visible and readable?
- Is the sacred circle obvious as safety?
- Are Light Wells visible and tempting?
- Is Thunder Hammer visible beyond safety?
- Are enemies visible with readable pressure?
- Does the HUD clearly show objective, health, timer, wells, Light, and Courage?
- Does the scene support the Old Earth / Lila reality?

## Next Improvement

$highestImpactNextFix
"@

$review | Set-Content -LiteralPath $reviewPath

Write-Host "UE loop complete." -ForegroundColor Green
Write-Host "Review: $reviewPath"
Write-Host "Evidence: $evidencePath"
Write-Host "Screenshot: $($capture.screenshot)"
if ($result -eq 'needs_rework') { throw 'Technical capture failed; inspect the evidence and logs.' }
