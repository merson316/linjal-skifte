# Runs Skifte.exe on a real Windows: tests\win\smoke.ps1 <path to Skifte.exe>
param([string]$Source)
$ErrorActionPreference = 'Stop'
$script:failed = 0
function Check([bool]$ok, [string]$what) {
    if ($ok) { Write-Host "ok   $what" } else { Write-Host "FAIL $what"; $script:failed++ }
}
function Run([string[]]$words, [int]$seconds = 60) {
    $process = Start-Process $exe -ArgumentList $words -PassThru
    $null = $process.Handle
    if (-not $process.WaitForExit($seconds * 1000)) { $process.Kill(); return -1 }
    return $process.ExitCode
}

# A folder with a name that isn't all ASCII, as a user's may be.
$name = "$([char]0xC5)sa test"
$folder = Join-Path ([IO.Path]::GetTempPath()) $name
if (Test-Path $folder) { Remove-Item $folder -Recurse -Force }
$null = New-Item -ItemType Directory $folder
$env:LOCALAPPDATA = Join-Path $folder 'Local'
$null = New-Item -ItemType Directory $env:LOCALAPPDATA
$exe = Join-Path $folder 'Skifte.exe'
Copy-Item $Source $exe

Write-Host '--- pictures'
Add-Type -AssemblyName System.Drawing
$png = Join-Path $folder 'out.png'
Check ((Run '--render-file', '7', '1920', '1080', "`"$png`"") -eq 0) 'draws a file'
$image = [Drawing.Image]::FromFile($png)
Check ($image.Width -eq 1920 -and $image.Height -eq 1080) 'the file is 1920 x 1080'
$image.Dispose()
Check ((Run '--render-file', '7', '0', '1080', "`"$png`"") -eq 1) 'refuses a size of 0'
Check ((Run '--render-file', '7', '64', '64', "`"$folder\none\x.png`"") -eq 1) 'fails where it cannot write'
Check ((Run '--nonsense') -eq 2) 'refuses unknown words'
Check ((Run '--render-file', '7') -eq 2) 'refuses missing words'

Write-Host '--- settings'
$data = Join-Path $env:LOCALAPPDATA 'Skifte'
$null = New-Item -ItemType Directory $data -Force
Set-Content (Join-Path $data 'settings.ini') "[settings]`r`nminutes=lots`r`nseconds=-4`r`nkinds=0`r`n%%%`r`n[[["
Check ((Run '--self-test', 'settings') -eq 0) 'mends a damaged settings file, and keeps what is saved'
Remove-Item $data -Recurse -Force

Write-Host '--- wallpaper'
Add-Type @'
using System; using System.Runtime.InteropServices; using System.Text;
public static class Native {
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern bool SystemParametersInfo(uint action, uint number, StringBuilder text, uint flags);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern bool SystemParametersInfo(uint action, uint number, string text, uint flags);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern IntPtr FindWindow(string kind, string name);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern bool PostMessage(IntPtr window, uint message, IntPtr a, IntPtr b);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern uint RegisterWindowMessage(string name);
}
'@
function Wallpaper {
    $text = New-Object Text.StringBuilder 1024
    $null = [Native]::SystemParametersInfo(0x73, 1024, $text, 0)
    $text.ToString()
}
function Drawn { @(Get-ChildItem $data -Filter 'wall-*.png') }
$before = Join-Path $folder 'before.png'
Copy-Item $png $before
$null = [Native]::SystemParametersInfo(0x14, 0, $before, 3)
Start-Sleep 1
$desktop = (Wallpaper) -eq $before
if ($desktop) { $desktop = (Run '--self-test', 'desktop') -eq 0 }
if (-not $desktop) { Write-Host 'SKIPPED: desktop (none to set a wallpaper on here)' }
else {
    Check ((Run '--render', 'next') -eq 0) 'sets a new wallpaper'
    $first = Drawn
    Check ($first.Count -ge 1 -and $first.FullName -contains (Wallpaper)) 'the wallpaper is the one drawn'
    $hash = (Get-FileHash (Wallpaper)).Hash
    Check ((Run '--render', 'same') -eq 0) 'draws the same again'
    Check ((Get-FileHash (Wallpaper)).Hash -eq $hash) 'the same again is the same'
    $null = Run '--render', 'next'
    $null = Run '--render', 'next'
    Check ((Get-FileHash (Wallpaper)).Hash -ne $hash) 'the next is another'
    Check ((Drawn).Count -eq $first.Count) 'only the current pictures are kept'
    Check ((Run '--self-test', 'restore') -eq 0) 'puts the old wallpaper back'
    Check ((Wallpaper) -eq $before) 'the old wallpaper is the one from before'
    Remove-Item $data -Recurse -Force
}

Write-Host "--- $script:failed failed"
exit [int]($script:failed -gt 0)
