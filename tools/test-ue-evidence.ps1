$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'ue-evidence.ps1')
function Assert($Condition, $Message) { if (!$Condition) { throw $Message } }
$identity = [pscustomobject]@{ runtime_inputs_sha256 = 'same' }
# Real existing files stand in only for artifact existence, never visual approval.
$capture = [pscustomobject]@{ screenshot = $PSCommandPath; log = $PSCommandPath; engine_binary = $null; game_module = $null }
foreach ($scenario in @('first-playable', 'combat-readability', 'first-temple-run-paced-proof', 'normal-input', 'unrecognized')) {
  $e = New-LWEvidenceAssessment $scenario 'captured' $capture $identity $identity $false ''
  Assert ($e.quality.boots -eq 'pass') 'Healthy technical capture should preserve boot evidence.'
  foreach ($dimension in @('normal_play', 'visual', 'feel', 'performance', 'player_validation')) { Assert ($e.quality.$dimension -eq 'unknown') "$scenario manufactured $dimension approval" }
  Assert ($e.review.observations.Count -eq 0) 'Unreviewed captures must have no visual observations.'
  if ($scenario -ne 'first-playable') { Assert ($e.evidence_class -eq 'scripted_fixture') 'Scenario name promoted an unverified driver.' }
}
$changed = [pscustomobject]@{ runtime_inputs_sha256 = 'changed' }
$normal = New-LWEvidenceAssessment 'normal-input' 'captured' $capture $identity $identity $true 'LW_NORMAL_INPUT_START entry=gameplay persistence=disabled driver=device-events-only'
Assert ($normal.evidence_class -eq 'normal_input' -and $normal.overrides.Count -eq 0) 'Isolated input driver classification missing.'
Assert ($normal.quality.normal_play -eq 'unknown') 'A partial route cannot certify failure and retry.'
$driver = Get-Content -LiteralPath (Join-Path (Split-Path $PSScriptRoot -Parent) 'engine/Source/LightWarrior/Private/LightWarriorNormalInputProof.cpp') -Raw
Assert ($driver -notmatch 'SetActorLocation|SetActorRotation|ApplyDamage|TriggerLightStrike|ActivateTemple|TeleportPhysics|MoveAutomationPlayer|BreakAutomation') 'Normal-input driver gained a gameplay bypass.'
Assert ((New-LWEvidenceAssessment 'first-playable' 'captured' $capture $identity $changed $true '').quality.boots -eq 'fail') 'Changed source accepted.'
$missing = [pscustomobject]@{ screenshot = 'missing-evidence.png'; log = $PSCommandPath }
Assert ((New-LWEvidenceAssessment 'first-playable' 'captured' $missing $identity $identity $true '').quality.boots -eq 'fail') 'Missing capture accepted.'
Assert ((New-LWEvidenceAssessment 'first-playable' 'needs_rework' $capture $identity $identity $true '').quality.boots -eq 'fail') 'Failed run accepted.'
$loop = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'ue-loop.ps1') -Raw
Assert ($loop -notmatch 'hud_blocks_action\s*=\s*\$false|world_edge_visible\s*=\s*\$false|pressurePreviewVisible\s*=\s*\$true') 'Legacy fabricated visual claims returned.'
Write-Output 'PASS: evidence classification, missing artifacts, source mismatch, failed run, and no synthetic quality approvals.'
