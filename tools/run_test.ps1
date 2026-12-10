# Runs coldshdw.exe from game\ on a hidden desktop of its own (tools/deskrun.c): nothing appears on the user's
# screen and the real mouse and keyboard are untouched (the game sees only the scripted keys of -Keys).
# Our DLL saves the frames it shows to game\shots every -ShotsEvery seconds (MMR_SHOTS); the log is
# game\MauiMallardRevived_log.txt, printed at the end.
# Usage: powershell -File tools/run_test.ps1 [-Seconds 30] [-ShotsEvery 2] [-LogLevel 2]
#        [-Keys "8:Return;12:Right/2000;14:cmd 20"]   (<s>:<key>[/<ms held>], or <s>:cmd <menu id>)
#        [-Ini "display.fullscreen=0;display.filter=nearest"]   (changes for this run only)
#        [-WinShots 5]   (PrintWindow captures of the game's windows every 5 s, in scratch\test)
param([int]$Seconds = 30, [int]$ShotsEvery = 2, [int]$LogLevel = 2, [string]$Keys = "", [string]$Ini = "",
      [int]$WinShots = 0)

$root = Split-Path -Parent $PSScriptRoot
$game = Join-Path $root "game"
$deskrun = Join-Path $root "wrapper\build\out\Release\deskrun.exe"
$out = Join-Path $root "scratch\test"
New-Item -ItemType Directory -Force $out | Out-Null
# never while the user plays (a game window is open); a test game stuck in its exit has no window
if (Get-Process coldshdw -ErrorAction SilentlyContinue | Where-Object { $_.MainWindowHandle -ne 0 }) {
    Write-Error "coldshdw.exe is already running"; exit 1
}

Remove-Item (Join-Path $game "shots\*") -ErrorAction SilentlyContinue
$env:MMR_LOG_LEVEL = $LogLevel
$env:MMR_SHOTS = $ShotsEvery
$env:MMR_MUTE = 1
# a test with no keys must not read the real keyboard either: a key nobody presses
$env:MMR_TEST_KEYS = if ($Keys) { $Keys } else { "9999:F12" }

$iniPath = Join-Path $game "MauiMallardRevived.ini"
$iniBackup = Get-Content $iniPath -Raw
foreach ($set in ($Ini -split ';' | Where-Object { $_ })) {
    # "section.key=value"
    $sk, $value = $set -split '=', 2
    $section, $key = $sk -split '\.', 2
    $lines = Get-Content $iniPath
    $in = $false; $done = $false
    $lines = foreach ($l in $lines) {
        if ($l -match '^\[(.+)\]') { $in = $matches[1] -eq $section }
        if ($in -and -not $done -and $l -match "^$key=") { "$key=$value"; $done = $true } else { $l }
    }
    Set-Content $iniPath $lines
}

Remove-Item (Join-Path $out "win_*.bmp") -ErrorAction SilentlyContinue
& $deskrun $Seconds $WinShots $out (Join-Path $game "coldshdw.exe")
"exit code $LASTEXITCODE"
Set-Content $iniPath $iniBackup -NoNewline
Remove-Item env:MMR_LOG_LEVEL, env:MMR_SHOTS, env:MMR_TEST_KEYS, env:MMR_MUTE
"--- MauiMallardRevived_log.txt"
Get-Content (Join-Path $game "MauiMallardRevived_log.txt") -Tail 80
"--- shots"
Get-ChildItem (Join-Path $game "shots") -ErrorAction SilentlyContinue | Select-Object -ExpandProperty Name
