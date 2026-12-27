param([string]$Python = "python", [string]$LlvmMosPath = "C:\llvm-mos")
$ErrorActionPreference = "Stop"
& $Python (Join-Path $PSScriptRoot "python/build.py") --sdk $LlvmMosPath
if ($LASTEXITCODE -ne 0) { throw "SNES build failed" }
