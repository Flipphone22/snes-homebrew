# Prepare one portable Mesen worker folder for tools/native/gfx_sweep.py.
# Prints the .NET bundle-extraction directory the worker must use.
param([Parameter(Mandatory=$true)][string]$Out,[Parameter(Mandatory=$true)][string]$Mesen)
$ErrorActionPreference='Stop'
$battery=Join-Path $Out 'battery';New-Item -ItemType Directory -Force -Path $Out,$battery|Out-Null
$copy=Join-Path $Out 'Mesen.exe'
$runtime=& (Join-Path $PSScriptRoot 'install_emulator.ps1') -Mesen $Mesen -Destination $copy
$settings=Get-Content -LiteralPath (Join-Path ([Environment]::GetFolderPath('MyDocuments')) 'Mesen2/settings.json') -Raw|ConvertFrom-Json
$settings.Preferences.SingleInstance=$false
$settings.Preferences.OverrideSaveDataFolder=$true
$settings.Preferences.SaveDataFolder=$battery
$settings.Preferences.EnableRewind=$false
$settings.Preferences.EnableAutoSaveState=$false
$settings|ConvertTo-Json -Depth 100|Set-Content (Join-Path $Out 'settings.json')
Write-Output $runtime
