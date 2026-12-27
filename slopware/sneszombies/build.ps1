param([string]$Python='C:/Python310/python.exe',[string]$Sdk='C:/llvm-mos')
& $Python "$PSScriptRoot/tools/build.py" --sdk $Sdk
exit $LASTEXITCODE
