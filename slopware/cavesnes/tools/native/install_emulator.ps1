# Place the emulator in a capture directory without another 70 MB copy.
# One cached copy per emulator SHA-256 lives under out\.emulator-cache; each
# capture gets an NTFS hardlink to it (plain copy if linking is unavailable).
# Returns the shared .NET bundle-extraction directory for that emulator build.
param([Parameter(Mandatory=$true)][string]$Mesen,[Parameter(Mandatory=$true)][string]$Destination)
$ErrorActionPreference='Stop'
$hash=(Get-FileHash -LiteralPath $Mesen -Algorithm SHA256).Hash
$cache=Join-Path (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path "out\.emulator-cache\$hash"
$cached=Join-Path $cache 'Mesen.exe'
$runtime=Join-Path $cache 'runtime'
New-Item -ItemType Directory -Force -Path $cache,$runtime|Out-Null
if(!(Test-Path -LiteralPath $cached) -or (Get-FileHash -LiteralPath $cached -Algorithm SHA256).Hash -ne $hash){
  $temporary="$cached.$PID.tmp";Copy-Item -LiteralPath $Mesen -Destination $temporary
  if(Test-Path -LiteralPath $cached){Remove-Item -LiteralPath $cached -Force}
  Move-Item -LiteralPath $temporary -Destination $cached
}
if(Test-Path -LiteralPath $Destination){
  if((Get-FileHash -LiteralPath $Destination -Algorithm SHA256).Hash -eq $hash){return $runtime}
  # Never overwrite in place: the old file may be hardlinked into other captures.
  Remove-Item -LiteralPath $Destination -Force
}
try{New-Item -ItemType HardLink -Path $Destination -Target $cached|Out-Null}
catch{Copy-Item -LiteralPath $cached -Destination $Destination}
if((Get-FileHash -LiteralPath $Destination -Algorithm SHA256).Hash -ne $hash){throw "emulator install mismatch: $Destination"}
# Mesen unpacks these beside itself on first start. Link cached copies so it finds them present.
foreach($name in 'MesenCore.dll','libSkiaSharp.dll','libHarfBuzzSharp.dll'){
  $library=Join-Path $cache $name;$target=Join-Path (Split-Path -Parent $Destination) $name
  if((Test-Path -LiteralPath $library) -and !(Test-Path -LiteralPath $target)){try{New-Item -ItemType HardLink -Path $target -Target $library|Out-Null}catch{}}
}
return $runtime
