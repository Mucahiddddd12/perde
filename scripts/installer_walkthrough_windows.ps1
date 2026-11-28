# Runs the installer the way the owner does (double-click, no /S) on this Windows desktop:
#   1. starts dist/Perde-*-Kurulum.exe and screenshots the welcome page ("Perde <ver> Kurulumu")
#   2. presses Enter (İleri): the files are installed and the wizard moves to the finish page
#   3. screenshots the finish page, presses Enter (Bitir) and checks the wizard closed
#   4. checks the VST3 is in C:\Program Files\Common Files\VST3
# The plugin stays installed; test_installer_windows.ps1 then reinstalls silently and uninstalls.
# Needs an interactive desktop and administrator rights (GitHub's Windows runners have both).
param([string]$OutDir = 'qa-windows')
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
New-Item -ItemType Directory -Force $OutDir | Out-Null
Add-Type -AssemblyName System.Windows.Forms, System.Drawing

function Save-Screen([string]$name) {
  $b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
  $bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size)
  $path = Join-Path (Resolve-Path $OutDir).Path $name
  $bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
  $g.Dispose(); $bmp.Dispose()
  Write-Host "saved $path"
}
function Wait-Until([scriptblock]$cond, [int]$seconds, [string]$what) {
  $deadline = (Get-Date).AddSeconds($seconds)
  while (-not (& $cond)) {
    if ((Get-Date) -gt $deadline) { throw "timed out waiting for $what" }
    Start-Sleep -Milliseconds 250
  }
}

$setup = Get-ChildItem dist/Perde-*-Kurulum.exe | Select-Object -First 1
if (-not $setup) { throw 'no installer in dist/' }
$dll = Join-Path $env:CommonProgramFiles 'VST3\Perde.vst3\Contents\x86_64-win\Perde.vst3'
if (Test-Path $dll) { throw "the VST3 is already installed before the walkthrough: $dll" }
$wsh = New-Object -ComObject WScript.Shell

$p = Start-Process $setup.FullName -PassThru
Wait-Until { $p.Refresh(); $p.MainWindowHandle -ne 0 } 30 'the installer window'
Start-Sleep -Seconds 2
$p.Refresh()
Write-Host "installer window title: '$($p.MainWindowTitle)'"
if ($p.MainWindowTitle -notlike 'Perde * Kurulumu') { throw "unexpected window: '$($p.MainWindowTitle)'" }
$null = $wsh.AppActivate($p.Id); Start-Sleep -Milliseconds 500
Save-Screen 'installer-1-welcome.png'

$wsh.SendKeys('{ENTER}')   # İleri: install
Wait-Until { Test-Path $dll } 60 'the VST3 to be installed'
Start-Sleep -Seconds 3     # the wizard moves on to the finish page by itself
$null = $wsh.AppActivate($p.Id); Start-Sleep -Milliseconds 500
Save-Screen 'installer-2-finish.png'

$wsh.SendKeys('{ENTER}')   # Bitir
if (-not $p.WaitForExit(20000)) { Stop-Process -Id $p.Id -Force; throw 'the installer did not close after Bitir' }
if ($p.ExitCode -ne 0) { throw "installer exit code $($p.ExitCode)" }
if (-not (Test-Path $dll)) { throw "the double-click install did not put the VST3 at $dll" }
Write-Host "double-click install OK: $dll"
