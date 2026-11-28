# Installs dist/Perde-*-Kurulum.exe silently on this Windows machine, as the user would, and checks:
#   - the VST3 lands in C:\Program Files\Common Files\VST3\Perde.vst3 (the folder FL Studio scans)
#   - no standalone app is installed (in 1.0.0 it was mistaken for the plugin)
#   - the installed DLL needs no Visual C++ redistributable
#   - pluginval (strictness 10) passes on the installed copy, loaded from that folder
#   - the uninstaller removes the plugin and its Apps & features entry
# Needs administrator rights (GitHub's Windows runners have them) and pluginval at -Pluginval.
param([string]$Pluginval = 'pluginval/pluginval.exe')
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')

$setup = Get-ChildItem dist/Perde-*-Kurulum.exe | Select-Object -First 1
if (-not $setup) { throw 'no installer in dist/' }
$vst3 = Join-Path $env:CommonProgramFiles 'VST3\Perde.vst3'
$dll = Join-Path $vst3 'Contents\x86_64-win\Perde.vst3'
$inst = Join-Path $env:ProgramFiles 'Perde'
$key = 'HKLM:\Software\Microsoft\Windows\CurrentVersion\Uninstall\Perde'

Write-Host "Installing $($setup.Name) silently"
$p = Start-Process $setup.FullName -ArgumentList '/S' -Wait -PassThru
if ($p.ExitCode -ne 0) { throw "installer exit code $($p.ExitCode)" }
if (-not (Test-Path $dll)) { throw "VST3 not installed at $dll" }
if (Test-Path (Join-Path $inst 'Perde.exe')) { throw 'the standalone app must not be installed' }
foreach ($f in 'KURULUM.txt', 'NOTICE.txt', 'Kaldir.exe') {
  if (-not (Test-Path (Join-Path $inst $f))) { throw "missing $inst\$f" }
}
if (-not (Test-Path $key)) { throw 'Apps & features entry missing' }
Get-ChildItem -Recurse $vst3 | ForEach-Object { Write-Host "  $($_.FullName)" }

$deps = dumpbin /nologo /dependents $dll | Out-String
Write-Host $deps
if ($deps -match '(?i)(vcruntime|msvcp)\d*\.dll') { throw 'installed plugin needs the Visual C++ redistributable' }

Write-Host 'pluginval on the installed copy (GUI tests included: this is a real Windows desktop)'
# pluginval is a GUI-subsystem program: PowerShell's & neither waits for it nor sets $LASTEXITCODE,
# so start it explicitly, wait, and read its exit code and output.
$pvLog = Join-Path ($env:RUNNER_TEMP ?? $env:TEMP) 'pluginval-installed.log'
$pvArgs = '--strictness-level', '10', '--validate-in-process', '--timeout-ms', '120000', '--validate', "`"$vst3`""
$pv = Start-Process (Resolve-Path $Pluginval).Path -ArgumentList $pvArgs -Wait -PassThru -NoNewWindow -RedirectStandardOutput $pvLog
Get-Content $pvLog | Write-Host
if ($pv.ExitCode -ne 0) { throw "pluginval failed on the installed plugin (exit $($pv.ExitCode))" }
if (-not (Select-String -Path $pvLog -Pattern 'SUCCESS' -Quiet)) { throw 'pluginval did not report SUCCESS' }
if (Select-String -Path $pvLog -Pattern 'Num plugins found: 0' -Quiet) { throw 'pluginval found no plugin' }

Write-Host 'Uninstalling silently'
# _?= runs the uninstaller in place, so Start-Process -Wait really waits for it.
$u = Start-Process (Join-Path $inst 'Kaldir.exe') -ArgumentList '/S', "_?=$inst" -Wait -PassThru
if ($u.ExitCode -ne 0) { throw "uninstaller exit code $($u.ExitCode)" }
if (Test-Path $vst3) { throw 'the uninstaller left the VST3 behind' }
if (Test-Path $key) { throw 'the uninstaller left the Apps & features entry behind' }
Write-Host 'Install test passed'
