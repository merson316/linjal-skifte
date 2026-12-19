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

Write-Host "--- $script:failed failed"
exit [int]($script:failed -gt 0)
