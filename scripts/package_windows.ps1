# Builds the release files in dist/ from the native MSVC build (CI on windows-latest):
#   Perde-<ver>-Kurulum.exe      installer: Perde.vst3 -> C:\Program Files\Common Files\VST3
#   Perde-<ver>-Kurulum.zip      what the owner receives: that installer and nothing else (a bare
#                                .exe did not reach the owner's machine; a zip did)
#   Perde-<ver>-Windows-x64.zip  manual install: the Perde.vst3 folder and the Turkish guide
#   Perde-<ver>-source.zip       git archive of this repository (the AGPL source offer)
# The version comes from CMakeLists.txt. NSIS is installed with Chocolatey if it is missing.
param([string]$BuildDir = 'build/win')
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')

$ver = (Select-String -Path CMakeLists.txt -Pattern 'project\(Perde VERSION ([0-9.]+)').Matches[0].Groups[1].Value
$vst3 = Join-Path $BuildDir 'plugin/Perde_artefacts/Release/VST3/Perde.vst3'
if (-not (Test-Path (Join-Path $vst3 'Contents/x86_64-win/Perde.vst3'))) { throw "no VST3 build at $vst3" }

$stage = "build/package/Perde-$ver-Windows-x64"
if (Test-Path build/package) { Remove-Item -Recurse -Force build/package }
New-Item -ItemType Directory -Force -Path $stage, dist | Out-Null
Copy-Item -Recurse $vst3 $stage
Copy-Item docs/KURULUM.md (Join-Path $stage 'KURULUM.txt')   # opens in Notepad
Copy-Item scripts/installer/NOTICE.txt $stage

$zip = "dist/Perde-$ver-Windows-x64.zip"
if (Test-Path $zip) { Remove-Item $zip }
Compress-Archive -Path "$stage/*" -DestinationPath $zip

$makensis = (Get-Command makensis -ErrorAction SilentlyContinue).Source
if (-not $makensis) {
  $makensis = Join-Path ${env:ProgramFiles(x86)} 'NSIS\makensis.exe'
  if (-not (Test-Path $makensis)) { choco install nsis -y --no-progress | Out-Host }
}
$src = (Resolve-Path $stage).Path
$out = Join-Path (Resolve-Path dist).Path "Perde-$ver-Kurulum.exe"
& $makensis -V2 -INPUTCHARSET UTF8 "-DVERSION=$ver" "-DSRC=$src" "-DOUTFILE=$out" scripts/installer/perde.nsi
if ($LASTEXITCODE -ne 0) { throw "makensis failed ($LASTEXITCODE)" }
$kurulumZip = "dist/Perde-$ver-Kurulum.zip"
if (Test-Path $kurulumZip) { Remove-Item $kurulumZip }
Compress-Archive -Path $out -DestinationPath $kurulumZip

git archive --format=zip --prefix="Perde-$ver-source/" -o "dist/Perde-$ver-source.zip" HEAD
if ($LASTEXITCODE -ne 0) { throw 'git archive failed' }
Get-ChildItem dist | Format-Table Name, Length | Out-Host
