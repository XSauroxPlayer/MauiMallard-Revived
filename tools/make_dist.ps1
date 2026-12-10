# Builds the release: the port only (our DLLs, settings, readme and the script that copies the game from the user's
# GOG installation). The game is sold on GOG: none of its files go into the release.
# Usage: powershell -ExecutionPolicy Bypass -File tools/make_dist.ps1
# Writes dist\MauiMallard-Revived\ and dist\MauiMallard-Revived.zip. Needs 7-Zip and Visual Studio 2022 (C++).
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$dist = Join-Path $root "dist"
$out = Join-Path $dist "MauiMallard-Revived"
$zip = Join-Path $dist "MauiMallard-Revived.zip"
$sevenZip = "$env:ProgramFiles\7-Zip\7z.exe"
if (-not (Test-Path $sevenZip)) { throw "7-Zip not found: $sevenZip" }

& (Join-Path $root "build.bat")
if ($LASTEXITCODE) { throw "build failed" }

Remove-Item $dist -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory $out | Out-Null
$bin = Join-Path $root "wrapper\build\out\Release"
Copy-Item (Join-Path $bin "WDIR62F.dll"), (Join-Path $bin "PMPRO62F.dll") $out
Copy-Item (Join-Path $root "wrapper\MauiMallardRevived.ini") $out
Copy-Item (Join-Path $root "docs\README-Revived.txt") $out
Copy-Item (Join-Path $root "tools\Setup-from-GOG.bat") $out
$expected = "WDIR62F.dll", "PMPRO62F.dll", "MauiMallardRevived.ini", "README-Revived.txt", "Setup-from-GOG.bat"
$names = (Get-ChildItem $out -Recurse -File).Name
foreach ($f in $expected) { if ($names -notcontains $f) { throw "$f missing from $out" } }
$extra = $names | Where-Object { $expected -notcontains $_ }
if ($extra) { throw "not for the release: $($extra -join ', ')" }

& $sevenZip a -tzip -mx=9 $zip $out | Out-Null
if ($LASTEXITCODE) { throw "zip failed" }
Write-Output "$zip ($([math]::Round((Get-Item $zip).Length / 1KB)) KB)"
