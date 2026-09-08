param(
  [string]$Configuration = "Development",
  [int]$MaxParallelActions = 4
)

$ErrorActionPreference = "Stop"

$projectRoot = Split-Path -Parent $PSScriptRoot
$uproject = Join-Path $projectRoot "engine\LightWarrior.uproject"
$unrealEditor = & (Join-Path $PSScriptRoot "find-unreal.ps1")
$engineRoot = Split-Path -Parent (Split-Path -Parent (Split-Path -Parent $unrealEditor))
$buildBat = Join-Path $engineRoot "Build\BatchFiles\Build.bat"

if (!(Test-Path $buildBat)) {
  throw "Unreal Build.bat not found at $buildBat"
}

Push-Location $projectRoot
try {
  # UE's live-coding mutex is engine-wide, including unrelated game sessions.
  # Protect this project's loaded module explicitly; never stop another game.
  $loadedProject = @(Get-CimInstance Win32_Process | Where-Object {
    $_.Name -match '^(UnrealEditor|UnrealEditor-Cmd|LWCap)\.exe$' -and
    $_.CommandLine -and $_.CommandLine.IndexOf($uproject, [StringComparison]::OrdinalIgnoreCase) -ge 0
  })
  if ($loadedProject.Count -gt 0) { throw "Close this Light Warrior game/editor before rebuilding (PID $($loadedProject.ProcessId -join ', '))." }
  & $buildBat LightWarriorEditor Win64 $Configuration -Project="$uproject" -WaitMutex -NoHotReloadFromIDE "-MaxParallelActions=$MaxParallelActions"
  if ($LASTEXITCODE -ne 0) {
    $ubtLog = Join-Path $env:LOCALAPPDATA "UnrealBuildTool\Log.txt"
    $logTail = if (Test-Path $ubtLog) { (Get-Content -LiteralPath $ubtLog -Tail 40) -join "`n" } else { "" }
    if ($logTail -notmatch "Result:\s+Succeeded") {
      throw "UnrealBuildTool failed with exit code $LASTEXITCODE"
    }
    Write-Warning "Build.bat returned exit code $LASTEXITCODE, but UnrealBuildTool log reports success."
  }
} finally {
  Pop-Location
}
