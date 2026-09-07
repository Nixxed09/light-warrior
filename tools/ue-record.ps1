param(
  [string]$Name = "recording",
  [string]$Scenario = "first-playable",
  [int]$DurationSeconds = 14,
  [int]$StartDelaySeconds = 0,
  [int]$QuitDelaySeconds = 4,
  [string]$OutFile = ""
)

# Records gameplay video: launches the game visibly, waits for the window,
# then screen-records it with ffmpeg (gdigrab). The game quits itself via the
# automation quit timer.

$ErrorActionPreference = "Stop"

$projectRoot = Split-Path -Parent $PSScriptRoot
$uproject = Join-Path $projectRoot "engine\LightWarrior.uproject"
$captureRoot = Join-Path $projectRoot "captures"
if (!$OutFile) { $OutFile = Join-Path $captureRoot "$Name.mp4" }
$timestamp = Get-Date -Format "yyyyMMdd-HHmmss"
$logPath = Join-Path $captureRoot "ue-loop\$Name-record-$timestamp.log"
$shotPath = Join-Path $captureRoot "ue-loop\$Name-record-$timestamp.png"

$unrealEditor = & (Join-Path $PSScriptRoot "find-unreal.ps1")

$totalRunSeconds = $StartDelaySeconds + $DurationSeconds + $QuitDelaySeconds
$arguments = @(
  "`"$uproject`"",
  "-game",
  "-windowed",
  "-ResX=1280",
  "-ResY=720",
  "-WinX=0",
  "-WinY=0",
  "-log",
  "-abslog=`"$logPath`"",
  "-NoSplash",
  "-LWAutoCapture",
  "-LWShot=`"$shotPath`"",
  "-LWShotDelay=$($StartDelaySeconds + $DurationSeconds)",
  "-LWQuitDelay=$QuitDelaySeconds",
  "-LWScenario=$Scenario"
)

$process = Start-Process -FilePath $unrealEditor -ArgumentList $arguments -PassThru -WindowStyle Normal

# Boot takes ~12-15s on a warm shader cache. Note: the launcher binary may
# re-exec the canonical UnrealEditor.exe and exit, so do not gate on
# $process.HasExited here.
Start-Sleep -Seconds (14 + $StartDelaySeconds)
Write-Host "Recording desktop region for $DurationSeconds seconds..."

# Window pinned at 0,0; capture the client-sized region (skip the frame).
# ffmpeg writes its banner to stderr, which PowerShell 5.1 would turn into a
# terminating error; run through cmd instead.
cmd /c "ffmpeg -y -f gdigrab -framerate 30 -offset_x 0 -offset_y 0 -video_size 1280x720 -i desktop -t $DurationSeconds -c:v libx264 -pix_fmt yuv420p -preset veryfast `"$OutFile`" 2>nul"

# Let the game close itself (it may be a re-exec'd child process, so wait on
# the log going quiet rather than the launcher handle).
Start-Sleep -Seconds ($QuitDelaySeconds + 8)

if (Test-Path $OutFile) {
  $size = (Get-Item $OutFile).Length
  Write-Host "Recorded: $OutFile ($([math]::Round($size/1MB,2)) MB)"
} else {
  Write-Warning "Recording missing at $OutFile"
  exit 1
}
