# Opens the standalone Perde.exe on this Windows desktop and saves a screenshot of the screen:
# evidence that the editor draws on real Windows (JUCE's Direct2D path), which Wine cannot show.
# The standalone uses the same editor as the VST3. CI uploads the PNG as an artifact.
param(
  [string]$Exe = 'build/win/plugin/Perde_artefacts/Release/Standalone/Perde.exe',
  [string]$Out = 'qa-windows/editor-windows.png',
  [int]$WaitSeconds = 8)
$ErrorActionPreference = 'Stop'
Set-Location (Join-Path $PSScriptRoot '..')
New-Item -ItemType Directory -Force (Split-Path $Out) | Out-Null

$p = Start-Process (Resolve-Path $Exe).Path -PassThru
Start-Sleep -Seconds $WaitSeconds
if ($p.HasExited) { throw "Perde.exe exited early (exit $($p.ExitCode))" }

Add-Type -AssemblyName System.Windows.Forms, System.Drawing
$b = [System.Windows.Forms.Screen]::PrimaryScreen.Bounds
$bmp = New-Object System.Drawing.Bitmap $b.Width, $b.Height
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen($b.Location, [System.Drawing.Point]::Empty, $b.Size)
$path = Join-Path (Get-Location) $Out
$bmp.Save($path, [System.Drawing.Imaging.ImageFormat]::Png)
$g.Dispose(); $bmp.Dispose()
Stop-Process -Id $p.Id -Force
Write-Host "saved $path ($($b.Width)x$($b.Height))"
