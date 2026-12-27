param(
    [string]$MesenPath = "",
    [int]$TimeoutSeconds = 35
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
Set-Location $Root
. (Join-Path $PSScriptRoot "mesen_runner_common.ps1")

$env:SNES_CELESTE_ROOT = ((Resolve-Path $Root).Path -replace '\\', '/')

$rom = Join-Path $Root "build-nes\celeste-nes.nes"
if (!(Test-Path $rom)) { throw "ROM not found: $rom" }

Write-Host "[1/2] Resolve Mesen executable" -ForegroundColor Cyan
$MesenPath = Resolve-MesenExecutable -MesenPath $MesenPath

$lua = Join-Path $Root "scripts\mesen_nes_hair_smoke.lua"
$result = Join-Path $Root "build-nes\mesen_nes_hair_result.txt"
if (Test-Path $result) { Remove-Item -LiteralPath $result -Force }

Write-Host "[2/2] Run NES hair smoke test" -ForegroundColor Cyan
$args = @("--testRunner", "--doNotSaveSettings", "--timeout=$TimeoutSeconds", "--debug.scriptWindow.allowIoOsAccess=true", "$lua", "$rom")
$txt = Invoke-MesenProcess -MesenPath $MesenPath -ArgumentList $args -ResultPath $result -TimeoutSeconds $TimeoutSeconds -IsFinal { param($text) ($text -like "PASS*" -or $text -like "FAIL*") -and $text.Length -gt 0 }

if (!(Test-Path $result)) {
    throw "NES hair smoke result file not generated: $result"
}

$txt = (Get-Content -Raw $result).Trim()
Write-Host "NES hair smoke result: $txt"
if ($txt -notlike "PASS*") {
    throw "NES hair smoke failed: $txt"
}

exit 0
