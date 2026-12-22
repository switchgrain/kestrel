# Starts Kestrel, saves a picture of its window as a PNG, and asks the window to close.
#
#   powershell -File tools\capture-window.ps1 -Exe build\debug\kestrel.exe -Out build\shots\kestrel.png
#
# A stopgap for looking at the window while the host is being built. Kestrel's own automation, a
# start-up script that drives the window and saves pictures as V1's does, will replace it.
#
# It touches nothing but the Kestrel it started: the picture is taken from that window alone, not
# from the screen, and no keys or mouse input are sent. Kestrel runs with a settings folder beside
# the picture, so the user's own settings are not used.
param(
    [Parameter(Mandatory)] [string]$Exe,
    [Parameter(Mandatory)] [string]$Out,
    [string]$Theme = "dark",
    [int]$WaitSeconds = 3
)

Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class KestrelCapture {
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr window, IntPtr deviceContext, uint flags);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr window, out Rect rect);
    [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
    public struct Rect { public int Left, Top, Right, Bottom; }
}
"@

$exePath = (Resolve-Path $Exe).Path
$outFolder = Split-Path -Parent $Out
New-Item -ItemType Directory -Force $outFolder | Out-Null
$outPath = Join-Path (Resolve-Path $outFolder).Path (Split-Path -Leaf $Out)
$settings = Join-Path (Resolve-Path $outFolder).Path "settings"

# Without this, Windows reports the window's size in scaled units on a display above 100 %, and the
# picture is cropped.
[KestrelCapture]::SetProcessDPIAware() | Out-Null

# An old picture must not pass for a new one if saving fails. This stops here if the old file is
# open in a program that will not let it go. LiteralPath: a name such as shot[a].png is otherwise
# read as a pattern and would delete shota.png.
if (Test-Path -LiteralPath $outPath) { Remove-Item -LiteralPath $outPath -ErrorAction Stop }

# The picture shows the default layout, not the one an earlier picture's run left.
$layout = Join-Path $settings "layout.ini"
if (Test-Path -LiteralPath $layout) { Remove-Item -LiteralPath $layout -ErrorAction Stop }

$kestrel = Start-Process -FilePath $exePath -ArgumentList "--theme $Theme --settings-folder `"$settings`"" -PassThru `
    -RedirectStandardError (Join-Path $outFolder "console.txt")
$handle = $kestrel.Handle # PowerShell only reports the exit code of a process whose handle it has read
Start-Sleep -Seconds $WaitSeconds
$kestrel.Refresh()
if ($kestrel.HasExited -or $kestrel.MainWindowHandle -eq [IntPtr]::Zero) {
    Write-Error "Kestrel has no window after $WaitSeconds seconds. See $settings\kestrel.log."
    if (-not $kestrel.HasExited) { Stop-Process -Id $kestrel.Id -Force }
    exit 1
}

$rect = New-Object KestrelCapture+Rect
[KestrelCapture]::GetWindowRect($kestrel.MainWindowHandle, [ref]$rect) | Out-Null
$bitmap = New-Object System.Drawing.Bitmap ($rect.Right - $rect.Left), ($rect.Bottom - $rect.Top)
$graphics = [System.Drawing.Graphics]::FromImage($bitmap)
$deviceContext = $graphics.GetHdc()
# 2 is PW_RENDERFULLCONTENT: without it a window drawn by the GPU comes out black.
$captured = [KestrelCapture]::PrintWindow($kestrel.MainWindowHandle, $deviceContext, 2)
$graphics.ReleaseHdc($deviceContext)
$graphics.Dispose()
$bitmap.Save($outPath, [System.Drawing.Imaging.ImageFormat]::Png)
$bitmap.Dispose()

# The same request as clicking the window's close button.
$kestrel.CloseMainWindow() | Out-Null
if (-not $kestrel.WaitForExit(5000)) {
    Stop-Process -Id $kestrel.Id -Force
    Write-Error "Kestrel did not close when asked and was stopped."
    exit 1
}
if (-not $captured -or -not (Test-Path -LiteralPath $outPath)) {
    Write-Error "The picture of the window could not be taken or saved."
    exit 1
}
Write-Output "Saved $outPath; Kestrel exited with $($kestrel.ExitCode)."
exit $kestrel.ExitCode
