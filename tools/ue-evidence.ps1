# Evidence facts only. Capturing pixels does not review them.
function Get-LWArtifactIdentity {
  param([string]$Path)
  if (!$Path -or !(Test-Path -LiteralPath $Path -PathType Leaf)) { return $null }
  $file = Get-Item -LiteralPath $Path
  [pscustomobject]@{ path = $file.FullName; bytes = $file.Length; sha256 = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant() }
}

function Get-LWSourceIdentity {
  param([string]$ProjectRoot)
  $files = @()
  foreach ($relative in @('engine/Source', 'engine/Config', 'engine/Content', 'tools')) {
    $directory = Join-Path $ProjectRoot $relative
    if (Test-Path -LiteralPath $directory) { $files += Get-ChildItem -LiteralPath $directory -File -Recurse }
  }
  $project = Join-Path $ProjectRoot 'engine/LightWarrior.uproject'
  if (Test-Path -LiteralPath $project) { $files += Get-Item -LiteralPath $project }
  $entries = @($files | Sort-Object FullName | ForEach-Object {
    $relative = $_.FullName.Substring($ProjectRoot.TrimEnd('\', '/').Length).TrimStart('\', '/').Replace('\', '/')
    "$relative $((Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash)"
  })
  $sha = [System.Security.Cryptography.SHA256]::Create()
  try { $fingerprint = ([BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes(($entries -join "`n"))))).Replace('-', '').ToLowerInvariant() }
  finally { $sha.Dispose() }
  $revision = & git -C $ProjectRoot rev-parse HEAD 2>$null
  [pscustomobject]@{ revision = "$revision"; runtime_inputs_sha256 = $fingerprint; input_files = $entries.Count; scope = 'engine/Source, engine/Config, engine/Content, engine project, tools (includes untracked runtime inputs)' }
}

function New-LWEvidenceAssessment {
  param([string]$Scenario, [string]$Result, $Capture, $SourceBefore, $SourceAfter, [bool]$BuiltThisRun, [string]$LogText)
  $shot = Get-LWArtifactIdentity $Capture.screenshot
  $log = Get-LWArtifactIdentity $Capture.log
  $stable = $SourceBefore -and $SourceAfter -and $SourceBefore.runtime_inputs_sha256 -eq $SourceAfter.runtime_inputs_sha256
  $technicalPass = $Result -eq 'captured' -and $shot -and $shot.bytes -gt 0 -and $log -and $log.bytes -gt 0 -and $stable
  # All legacy driven scenarios can stage state; names never certify normal input.
  $classification = if ($Scenario -eq 'first-playable') { 'technical_capture' } else { 'scripted_fixture' }
  if ($Scenario -eq 'normal-input' -and $LogText -match 'LW_NORMAL_INPUT_START entry=gameplay persistence=disabled driver=device-events-only') { $classification = 'normal_input' }
  $overrides = if ($classification -eq 'scripted_fixture') {
    @('Legacy fixture may stage positions, use movement bypasses, directly activate objectives, inject damage, force enemy deaths and prescribe waits. Not normal-play or pacing evidence.')
  } else { @() }
  [pscustomobject]@{
    schema_version = '2.0'
    created_at = [DateTime]::UtcNow.ToString('o')
    evidence_class = $classification
    source_before = $SourceBefore
    source_after = $SourceAfter
    source_unchanged_during_run = [bool]$stable
    built_this_run = $BuiltThisRun
    artifacts = @($shot, $log | Where-Object { $_ })
    engine_binary = Get-LWArtifactIdentity $Capture.engine_binary
    game_module = Get-LWArtifactIdentity $Capture.game_module
    overrides = @($overrides | Where-Object { $_ })
    quality = [pscustomobject]@{
      boots = if ($technicalPass) { 'pass' } else { 'fail' }
      normal_play = 'unknown'
      visual = 'unknown'
      feel = 'unknown'
      performance = 'unknown'
      player_validation = 'unknown'
    }
    review = [pscustomobject]@{ status = 'unknown'; reviewer = $null; observations = @(); evidence = @() }
    limitations = @('Technical capture only; no visual or human review is implied.', 'Source and binary hashes identify this run but an old skipped build is not proof that current C++ was compiled.', 'Legacy records without this classification remain unreviewed.')
  }
}
