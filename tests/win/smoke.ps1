# Runs Skifte.exe on a real Windows: tests\win\smoke.ps1 <path to Skifte.exe>
param([string]$Source)
$ErrorActionPreference = 'Stop'
$script:failed = 0
trap { Write-Host "FAIL stopped at line $($_.InvocationInfo.ScriptLineNumber): $_"; exit 1 }
function Check([bool]$ok, [string]$what) {
    if ($ok) { Write-Host "ok   $what" } else { Write-Host "FAIL $what"; $script:failed++ }
}
function Run([string[]]$words, [int]$seconds = 60) {
    $process = Start-Process $exe -ArgumentList $words -PassThru
    $null = $process.Handle
    if (-not $process.WaitForExit($seconds * 1000)) { $process.Kill(); return -1 }
    return $process.ExitCode
}

# The lines of a file, or nothing if there's none. Skifte may be writing it just now, and then a part of it is locked.
# Get-Content can keep the file open for some seconds after that, so that it can't be deleted.
function Lines([string]$path) {
    for ($i = 0; ; $i++) {
        if (-not (Test-Path $path)) { return }
        $file = $null
        try {
            $file = [IO.FileStream]::new($path, 'Open', 'Read', 'ReadWrite, Delete')
            $text = [IO.StreamReader]::new($file).ReadToEnd()
            break
        } catch [IO.IOException] { if ($i -ge 40) { throw } } finally { if ($file) { $file.Dispose() } }
        Start-Sleep -Milliseconds 50
    }
    if ($text) { $text.TrimEnd("`r", "`n") -split "`r?`n" }
}
# Another program, such as the virus scanner, may have a file open just now.
function Clear-Data {
    for ($i = 0; $i -lt 20; $i++) { try { Remove-Item $data -Recurse -Force; return } catch [IO.IOException] { Start-Sleep -Milliseconds 100 } }
    Remove-Item $data -Recurse -Force
}

# A folder with a name that isn't all ASCII, as a user's may be.
$name = "$([char]0xC5)sa test"
$folder = Join-Path $env:USERPROFILE $name # not the temporary one, where it won't start at sign-in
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
Check ((Run '--render-file', '30064771079', '1920', '1080', "`"$png`"") -eq 0) 'draws a pattern of the first version'
Check ((Run '--render-file', '7', '0', '1080', "`"$png`"") -eq 1) 'refuses a size of 0'
Check ((Run '--render-file', '7', '64', '64', "`"$folder\none\x.png`"") -eq 1) 'fails where it cannot write'
Check ((Run '--nonsense') -eq 2) 'refuses unknown words'
Check ((Run '--render-file', '7') -eq 2) 'refuses missing words'

Write-Host '--- time to draw and save 3840 x 2160'
$kinds = 'Triangles', 'Shards', 'Splinters', 'Cells', 'Squares', 'Hexagons', 'Cubes', 'Bricks',
    'Herringbone', 'Chevrons', 'Quilt', 'Penrose', 'Stripes', 'Rays', 'Waves', 'Peaks', 'Steps', 'Rings', 'Plaid', 'Scales',
    'Arches', 'Colour wash', 'Bubbles', 'Dots', 'Blobs', 'Confetti', 'Contours', 'Truchet', 'Flow', 'Heat map', 'Dither', 'Nu Industrial',
    'Sashiko', 'Ridgelines', 'Weave', 'One line', 'Op art', 'Isometric city', 'Pixel land', 'Guilloche', 'Engraving',
    'Botanical', 'Spectrogram', 'Scanlines', 'Growth', 'Split color', 'Light bars', 'Glass lights', 'ASCII', 'Readouts', 'Figures', 'Turing', 'Circuit board', 'Coral', 'Map',
    'Flux', 'Carved', 'Black hole', 'Folded', 'Wireframe', 'Marbling', 'Mid-century', 'Petals', 'Metro'
$seeds = 6, 13, 46, 4, 41, 16, 7, 19, 65, 89, 55, 47, 261, 63, 242, 1, 15, 39, 10, 116, 12, 35, 192, 8, 231, 0, 3, 97, 45, 104, 2, 107, 50, 23, 108, 187, 58, 73, 293, 175, 118, 9, 114, 17, 51, 21, 11, 172, 32, 37, 28, 36, 49, 25, 278, 81, 64, 5, 67, 105, 57, 113, 27, 24 # the first of each kind
for ($i = 0; $i -lt $kinds.Count; $i++) {
    # Cloth is drawn thread by thread, and ridges and carvings are fades over most of the picture, one on another. Marbling takes every pixel back through all that was done to its ink. GitHub's slowest machines take twice as long as its fastest.
    $most = switch ($kinds[$i]) { 'Weave' { 6 } 'Guilloche' { 6 } 'Sashiko' { 4 } 'Ridgelines' { 4 } 'Scales' { 2 } 'Heat map' { 2 } 'Dither' { 2 } 'Engraving' { 2 } 'Botanical' { 2 } 'Spectrogram' { 2 } 'Scanlines' { 2 } 'Split color' { 2 } 'Light bars' { 2 } 'Turing' { 2 } 'Glass lights' { 3 } 'Carved' { 4 } 'Marbling' { 6 } default { 1 } }
    # The machine is shared and stalls now and then: the best of three counts.
    $all = @()
    do { $all += (Measure-Command { $script:code = Run '--render-file', "$($seeds[$i])", '3840', '2160', "`"$png`"" }).TotalSeconds } while ($all[-1] -ge $most -and $all.Count -lt 3)
    $took = ($all | Measure-Object -Minimum).Minimum
    if ($all.Count -gt 1) { Write-Host "---  $($kinds[$i]) took $($all -join ', ') s" }
    Check ($script:code -eq 0 -and $took -lt $most) ('{0,-10} {1:N2} s' -f $kinds[$i], $took)
}

Write-Host '--- settings'
$data = Join-Path $env:LOCALAPPDATA 'Skifte'
$null = New-Item -ItemType Directory $data -Force
Set-Content (Join-Path $data 'settings.ini') "[settings]`r`nminutes=lots`r`nseconds=-4`r`nkinds=0`r`n%%%`r`n[[["
Check ((Run '--self-test', 'settings') -eq 0) 'mends a damaged settings file, and keeps what is saved'
Clear-Data
$null = New-Item -ItemType Directory $data -Force
Set-Content (Join-Path $data 'settings.ini') "[settings]`r`npatterns=32767`r`ncolours=7"
Set-Content (Join-Path $data 'state.ini') "[state]`r`nwanted=77`r`n[monitors]`r`n0123456789abcdef=5 6 4294967302"
Check ((Run '--self-test', 'old-files') -eq 0) 'takes over the choices and patterns of the first version'
Check ((Lines (Join-Path $data 'settings.ini')) -contains 'patterns=32767') 'leaves its choices for its screensaver'
Clear-Data

$code = Run '--self-test', 'busy'
Check ($code -eq 0) "waits for a file that another program has open ($code)"

Write-Host '--- new versions'
$null = New-Item -ItemType Directory $data -Force
$code = Run '--self-test', 'update'
Check ($code -eq 0) "finds the newest version on GitHub, and says so once ($code)"
Clear-Data
$code = Run '--look-for-update'
$state = Lines (Join-Path $data 'state.ini')
Check ($code -eq 0 -and "$($state -match '^update=')" -match '^update=\d+\.\d+') "looks for one ($code, $($state -match '^update'))"
Clear-Data

$personal = 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize'
function Set-Dark([int]$dark) { $null = New-Item $personal -Force -ErrorAction SilentlyContinue; Set-ItemProperty $personal AppsUseLightTheme (1 - $dark) -Type DWord }
$pictures = Join-Path (Get-Location) 'pictures'
$null = New-Item -ItemType Directory $pictures -Force
Add-Type -AssemblyName System.Windows.Forms, System.Drawing
Write-Host '--- wallpaper'
Add-Type @'
using System; using System.Runtime.InteropServices; using System.Text;
public static class Native {
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern bool SystemParametersInfo(uint action, uint number, StringBuilder text, uint flags);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern bool SystemParametersInfo(uint action, uint number, string text, uint flags);
    public struct Place { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")]
    public static extern bool GetWindowRect(IntPtr window, out Place place);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern IntPtr FindWindow(string kind, string name);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern IntPtr FindWindowEx(IntPtr parent, IntPtr after, string kind, string name);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern bool PostMessage(IntPtr window, uint message, IntPtr a, IntPtr b);
    [DllImport("user32.dll")]
    public static extern bool IsIconic(IntPtr window);
    [DllImport("user32.dll")]
    public static extern bool IsWindowEnabled(IntPtr window);
    [DllImport("user32.dll")]
    public static extern bool IsWindowVisible(IntPtr window);
    [DllImport("user32.dll")]
    public static extern IntPtr GetDlgItem(IntPtr window, int id);
    [DllImport("kernel32.dll", CharSet = CharSet.Unicode)]
    public static extern bool WritePrivateProfileString(string section, string name, string value, string file);
    [DllImport("user32.dll")]
    public static extern bool SetCursorPos(int x, int y);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern uint RegisterWindowMessage(string name);
    [DllImport("user32.dll")]
    public static extern void keybd_event(byte key, byte scan, uint flags, IntPtr extra);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern IntPtr SendMessageTimeout(IntPtr window, uint message, IntPtr a, string b, uint flags, uint ms, out IntPtr result);
}
[ComImport, Guid("B92B56A9-8B55-4E14-9A89-0199BBB6F93B"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
public interface IDesktopWallpaper {
    void SetWallpaper([MarshalAs(UnmanagedType.LPWStr)] string monitor, [MarshalAs(UnmanagedType.LPWStr)] string path);
    [return: MarshalAs(UnmanagedType.LPWStr)] string GetWallpaper([MarshalAs(UnmanagedType.LPWStr)] string monitor);
    [return: MarshalAs(UnmanagedType.LPWStr)] string GetMonitorDevicePathAt(uint index);
}
public static class Desktop {
    static readonly IDesktopWallpaper it = (IDesktopWallpaper)Activator.CreateInstance(
        Type.GetTypeFromCLSID(new Guid("C2CF3110-460E-4FC1-B9D0-8A1C0C9CC4BD")));
    public static string Get() { return it.GetWallpaper(it.GetMonitorDevicePathAt(0)); }
    public static void Set(string path) { it.SetWallpaper(null, path); }
}
'@
# There are two ways to set and ask for the wallpaper, and they don't always agree.
function Wallpaper { [Desktop]::Get() }
function Wallpaper-Old {
    $text = New-Object Text.StringBuilder 1024
    $null = [Native]::SystemParametersInfo(0x73, 1024, $text, 0)
    $text.ToString()
}
function Until([scriptblock]$true_, [int]$seconds) {
    for ($i = 0; $i -lt $seconds * 10; $i++) { if (& $true_) { return $true }; Start-Sleep -Milliseconds 100 }
    return $false
}
# Copying fails without a word while another program has the clipboard open.
function Copy-Text([string]$text) {
    if (-not (Until { Set-Clipboard $text; "$(Get-Clipboard)" -eq $text } 5)) { throw 'the clipboard stays in use' }
}
# Windows itself may be reading it just after a change, and then there seems to be nothing in it.
function Clipboard { $null = Until { $script:text = "$(Get-Clipboard)"; $script:text } 3; $script:text }
# After the newer way was used, Windows takes some seconds to tell the older one.
function Settle { if (-not (Until { (Wallpaper-Old) -like '*TranscodedWallpaper' } 10)) { Write-Host "---  not settled: $(Wallpaper-Old)" } }
function Set-Wallpaper([string]$path) {
    [Desktop]::Set($path)
    Start-Sleep 1
}
function Set-Wallpaper-Old([string]$path) {
    Settle
    $null = [Native]::SystemParametersInfo(0x14, 0, $path, 3)
    Start-Sleep 1
}
function Show-Kept {
    Write-Host "---  now: $(Wallpaper) or $(Wallpaper-Old)"
    Lines (Join-Path $data 'state.ini') | ForEach-Object { Write-Host "---  $_" }
}
function Drawn { @(Get-ChildItem $data -Filter 'wall-*.png') }
$before = Join-Path $folder 'before.png'
Copy-Item $png $before
$desktop = $false
try { Set-Wallpaper $before; $desktop = (Wallpaper) -eq $before } catch { Write-Host "---  $_" }
if ($desktop) { $desktop = (Run '--self-test', 'desktop') -eq 0 }
if (-not $desktop) {
    Write-Host 'SKIPPED: desktop (none to set a wallpaper on here)'
    if ($env:CI) { Check $false 'has a desktop, so that what follows is checked' }
}
else {
    Check ((Run '--render', 'next') -eq 0) 'sets a new wallpaper'
    $first = Drawn
    Check ($first.Count -ge 1 -and (Run '--self-test', 'shown') -eq 0) 'the wallpaper is the one drawn'
    $hash = (Get-FileHash $first[0].FullName).Hash
    Check ((Run '--render', 'same') -eq 0) 'draws the same again'
    Check ((Get-FileHash (Drawn)[0].FullName).Hash -eq $hash -and (Drawn)[0].Name -ne $first[0].Name) 'the same again is the same'
    $null = Run '--render', 'next'
    $null = Run '--render', 'next'
    Check ((Get-FileHash (Drawn)[0].FullName).Hash -ne $hash -and (Run '--self-test', 'shown') -eq 0) 'the next is another'
    Check ((Drawn).Count -eq $first.Count) 'only the current pictures are kept'
    $last = (Get-FileHash (Drawn)[0].FullName).Hash
    $null = Run '--render', 'next'
    $hashAhead = (Get-FileHash (Drawn)[0].FullName).Hash
    Check ((Run '--render', 'previous') -eq 0 -and (Get-FileHash (Drawn)[0].FullName).Hash -eq $last) 'goes back to the one before'
    $null = Run '--render', 'forward'
    $newest = (Get-FileHash (Drawn)[0].FullName).Hash
    Check ($newest -ne $last -and $newest -eq $hashAhead) 'and forward to it again'
    $null = Run '--render', 'forward'
    Check ((Get-FileHash (Drawn)[0].FullName).Hash -ne $newest) 'and then to a new one'
    $null = Run '--render', 'next', '42'
    $size = [Drawing.Image]::FromFile((Drawn)[0].FullName)
    $null = Run '--render-file', '42', $size.Width, $size.Height, "`"$(Join-Path $folder '42.png')`""
    $size.Dispose()
    Check ((Get-FileHash (Drawn)[0].FullName).Hash -eq (Get-FileHash (Join-Path $folder '42.png')).Hash) 'draws the one it is given'
    Copy-Text 'nothing'
    $code = Run '--link'
    function Pattern([string]$link) {
        $text = ($link -replace '^.*#', '').Replace('-', '+').Replace('_', '/')
        $json = [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String($text + '=' * ((4 - $text.Length % 4) % 4)))
        ($json | ConvertFrom-Json).pattern | ConvertTo-Json -Compress
    }
    $link = Clipboard
    $wanted = ((Get-Content (Join-Path $PSScriptRoot '..\fixtures\link.txt')) -match '^42 ')[0] -split ' ' | Select-Object -Last 1 # the others are older seeds'
    Check ($code -eq 0 -and $link -like 'https://linjal.app/patterns#*' -and (Pattern $link) -eq (Pattern $wanted)) 'copies a link to it'
    function Favourites { "$(Lines (Join-Path $data 'favourites.txt'))" }
    Check ((Run '--favourite') -eq 0 -and (Favourites) -ne '') "adds it to the favourites ($(Favourites))"
    Check ((Run '--favourite') -eq 0 -and (Favourites) -eq '') 'and takes it away again'
    $null = Run '--render', 'next'
    Copy-Text "Look: $link thanks"
    $code = Run '--open-link'
    Check ($code -eq 0 -and (Get-ChildItem $data -Filter 'link-*.txt').Count -eq 1) 'keeps the pattern of a copied link'
    $null = Run '--render', 'next'
    Copy-Text 'nothing'
    $code = Run '--link'
    Check ($code -eq 0 -and (Pattern (Clipboard)) -eq (Pattern $wanted)) 'and shows it'
    Copy-Text 'nothing'
    Check ((Run '--open-link') -eq 1) 'refuses a clipboard without a link'
    Copy-Text 'Look: https://linjal.app/p/ls89MxtxORdg thanks' # a permanent share of Linjal's
    $code = Run '--open-link'
    $kept = "$(Lines (Join-Path $data 'link-2.txt'))"
    if ($code -eq 4) { Write-Host '::warning::linjal.app could not be reached, so short links were not checked.' }
    else { Check ($code -eq 0 -and $kept -like 'https://linjal.app/patterns#eyJ*' -and (Pattern $kept) -like '*"kind":"flow"*') "opens a short link, and keeps its long one (exit $code)" }
    Copy-Text 'https://linjal.app/p/AAAAAAAAAAAA'
    $code = Run '--open-link'
    if ($code -ne 4) { Check ($code -eq 3) "says when a short link has expired (exit $code)" }
    $newer = [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes('{"v":99,"pattern":{"kind":"waves"}}')).TrimEnd('=').Replace('+', '-').Replace('/', '_')
    Copy-Text "https://linjal.app/patterns#$newer"
    $code = Run '--open-link'
    Check ($code -eq 5 -and -not (Test-Path (Join-Path $data 'link-3.txt'))) "says when a link is newer than it knows, and keeps nothing (exit $code)"
    function Link([string]$json) { 'https://linjal.app/patterns#' + [Convert]::ToBase64String([Text.Encoding]::UTF8.GetBytes($json)).TrimEnd('=').Replace('+', '-').Replace('/', '_') }
    Copy-Text (Link '{"v":3,"pattern":{"kind":"waves"},"grid":{"enabled":true}}')
    $code = Run '--open-link'
    Check ($code -eq 6) "says when a link holds a grid of patterns (exit $code)"
    foreach ($kind in 'wash', 'blobs') {
        Copy-Text (Link "{`"v`":3,`"pattern`":{`"kind`":`"$kind`",`"colors`":[`"#ff8800`"]}}")
        $opened = Run '--open-link'
        $code = Run '--render', 'next'
        Check ($opened -eq 0 -and $code -eq 0) "draws a $kind of one colour ($opened, $code)"
    }
    $null = Run '--render', 'previous'
    $null = Run '--render', 'previous'
    $null = Run '--render', 'previous'
    $saved = Join-Path ([Environment]::GetFolderPath('MyPictures')) 'Skifte'
    $took = (Measure-Command { $script:code = Run '--save' }).TotalSeconds
    $picture = [Drawing.Image]::FromFile((Get-ChildItem $saved)[0].FullName)
    $size = "$($picture.Width) x $($picture.Height)"
    Check ($code -eq 0 -and [math]::Max($picture.Width, $picture.Height) -eq 7680) ("saves the picture ({0}, {1:n1} s, {2:n1} MB)" -f $size, $took, ((Get-ChildItem $saved)[0].Length / 1MB))
    $picture.Dispose()
    $null = Run '--save'
    Check (@(Get-ChildItem $saved).Count -eq 2 * (Drawn).Count) 'saving again keeps the one there was'
    Remove-Item "$saved\*"
    Set-Content (Join-Path $data 'settings.ini') "[settings]`r`nsave-shape=1"
    $null = Run '--save'
    $picture = [Drawing.Image]::FromFile((Get-ChildItem $saved)[0].FullName)
    Check ($picture.Width -eq 7680 -and $picture.Height -eq 4320) "saves it in 16:9 when asked ($($picture.Width) x $($picture.Height))"
    $picture.Dispose()
    Remove-Item "$saved\*"
    Set-Content (Join-Path $data 'settings.ini') "[settings]`r`nsave-shape=2"
    $code = Run '--save', '42'
    $picture = [Drawing.Image]::FromFile((Get-ChildItem $saved)[0].FullName)
    Check ($code -eq 0 -and $picture.Width -eq 2160 -and $picture.Height -eq 4680) "saves one of the gallery's for a phone ($($picture.Width) x $($picture.Height))"
    $picture.Save((Join-Path $pictures 'phone.png'))
    $picture.Dispose()
    Copy-Text 'nothing'
    $code = Run '--link', '42'
    Check ($code -eq 0 -and (Pattern (Clipboard)) -eq (Pattern $wanted)) "copies a link to one of the gallery's"
    $code = Run '--copy'
    $null = Until { $script:copied = [Windows.Forms.Clipboard]::GetImage(); $script:copied } 3
    $now = [Drawing.Image]::FromFile((Drawn)[0].FullName)
    $apart = 0
    foreach ($i in 1..63) {
        $x = [int]($now.Width * $i / 64); $y = [int]($now.Height * ($i * 11 % 64) / 64)
        if ($copied -and $copied.GetPixel($x, $y).ToArgb() -ne $now.GetPixel($x, $y).ToArgb()) { $apart++ }
    }
    Check ($code -eq 0 -and $copied.Width -eq $now.Width -and $copied.Height -eq $now.Height -and $apart -eq 0) "copies the picture itself ($code, $($copied.Width) x $($copied.Height), $apart apart)"
    $now.Dispose()
    $code = Run '--self-test', 'picture'
    Check ($code -eq 0) "takes colours from a picture ($code)"
    $code = Run '--self-test', 'lock-same'
    Check ($code -eq 0) "gives the lock screen the wallpaper's pattern ($code)"
    Remove-Item (Join-Path $data 'settings.ini')
    Remove-Item $saved -Recurse -Force
    $shows = (Lines (Join-Path $data 'state.ini')) -match '^0=[0-9a-f]{16} \d+ \d+ 0$'
    Check (@($shows).Count -eq 1) "notes what the monitor shows ($shows)"
    $key = "$shows".Substring(2, 16)
    $shown = (Drawn)[0].Name
    Check ((Run '--render', 'next', '--on', '0000000000000000') -eq 1 -and (Drawn)[0].Name -eq $shown) 'changes no other monitor than the one asked for'
    Check ((Run '--render', 'next', '--on', $key) -eq 0 -and (Drawn)[0].Name -ne $shown) 'and that one'
    $mine = Join-Path $folder 'mine.png'
    Copy-Item $png $mine
    Set-Wallpaper $mine
    $null = Run '--render', 'due'
    Check ((Wallpaper) -eq $mine) 'leaves a picture that the user has chosen alone when it is time for another'
    Check ((Run '--render', 'forward') -eq 0 -and (Wallpaper) -ne $mine) 'but not when asked for the next'
    Check ((Run '--self-test', 'restore') -eq 0 -and (Wallpaper) -eq $mine) 'and puts that one back when it goes'
    Clear-Data
    Set-Wallpaper $before
    $null = Run '--render', 'next'
    Check ((Run '--self-test', 'restore') -eq 0) 'puts the old wallpaper back'
    Check ((Wallpaper) -eq $before) 'the old wallpaper is the one from before'
    Clear-Data

    # More than once, as Explorer does its part some time later.
    $left = @()
    foreach ($i in 1..4) {
        # Ten tries: Explorer may write the picture from before over it, and then Skifte would rightly keep that.
        $plain = Until { Set-Wallpaper-Old ''; Start-Sleep 1; (Wallpaper-Old) -eq '' } 1
        if (-not $plain) { $left += "$i (no plain colour to begin with)"; continue }
        $null = Run '--render', 'next'
        Settle
        $code = Run '--self-test', 'restore'
        Start-Sleep 2
        if ($code -ne 0 -or (Wallpaper-Old) -ne '') { $left += "$i ($code): $(Wallpaper-Old)"; Show-Kept }
        Clear-Data
        Set-Wallpaper $before
    }
    Check ($left.Count -eq 0) "puts a plain colour back $left"
    $null = New-Item -ItemType Directory $data
    Clear-Data

    Set-Wallpaper $before
    $null = Run '--render', 'next'
    Check ((Run '--self-test', 'other-monitor') -eq 0 -and (Run '--self-test', 'restore') -eq 0 -and (Wallpaper) -eq $before) 'a monitor that was not there before gets the old wallpaper too'
    Clear-Data

    $older = Join-Path $folder 'older.png'
    Copy-Item $png $older
    Set-Wallpaper-Old $older
    $null = Run '--render', 'next'
    Check ((Run '--self-test', 'restore') -eq 0 -and (Wallpaper) -eq $older) 'puts back a picture that was set the older way'
    Clear-Data

    Set-Wallpaper $before
    $null = Run '--render', 'next'
    Set-Wallpaper $older
    $null = Run '--render', 'same'
    Check ((Wallpaper) -eq $older) 'a change of monitors leaves a picture chosen since then alone'
    Set-Wallpaper $older
    Check ((Run '--self-test', 'restore') -eq 0 -and (Wallpaper) -eq $older) 'and so does Remove'
    Clear-Data

    $lost = Join-Path $folder 'lost.png'
    Copy-Item $png $lost
    Set-Wallpaper $lost
    $null = Run '--render', 'next'
    Remove-Item $lost, (Join-Path $data 'before-*')
    $code = Run '--self-test', 'restore'
    Check ($code -gt 2) "says so if the old picture is lost ($code)"
    if ($code -le 2) { Show-Kept }
    Set-Wallpaper $before
    Check ((Run '--self-test', 'restore') -eq 0 -and (Wallpaper) -eq $before) 'but leaves one chosen since then alone'
    Clear-Data
}

Write-Host '--- lock screen'
$null = New-Item -ItemType Directory $data -Force
$code = Run '--self-test', 'lock-screen'
Check ($code -eq 0) "changes the lock screen, and puts the old picture back ($code)"
Get-ChildItem $data | ForEach-Object { Write-Host "---  left: $($_.Name), $($_.Length)" }
Clear-Data

Write-Host '--- tray'
function Tray { [Native]::FindWindow('SkifteTray', [NullString]::Value) }
function Changed {
    $state = Join-Path $data 'state.ini'
    if (-not (Test-Path $state)) { return 0 }
    $line = Lines $state | Where-Object { $_ -like 'changed=*' }
    if ($line) { [long]($line -replace 'changed=', '') } else { 0 }
}
Check ((Run '--self-test', 'settings-usual') -eq 0) 'saves usual settings'
if ((Get-Date).Minute -ge 58) { Start-Sleep 125 } # it changes on the hour
$tray = Start-Process $exe -PassThru
$null = $tray.Handle
Check (Until { (Tray) -ne 0 } 10) 'starts'
Check (Until { (Changed) -gt 0 } 30) 'changes the wallpaper at first'
Check ((Run @('--render', 'none')) -eq 2) 'refuses to render something else'
$second = Start-Process $exe -PassThru
$null = $second.Handle
Check ($second.WaitForExit(10000) -and $second.ExitCode -eq 0) 'a second start ends'
Get-Process Skifte -ErrorAction SilentlyContinue | Where-Object { $_.Id -ne $tray.Id } | Stop-Process -Force
Start-Sleep 3
$tray.Refresh()
$busy = $tray.TotalProcessorTime.TotalMilliseconds
Start-Sleep 20
$tray.Refresh()
$used = $tray.TotalProcessorTime.TotalMilliseconds - $busy
$private = [math]::Round($tray.PrivateMemorySize64 / 1MB, 2)
$working = [math]::Round($tray.WorkingSet64 / 1MB, 2)
Write-Host "---  tray: $private MB private, $working MB working set, $used ms CPU in 20 s, $($tray.Modules.Count) modules"
Write-Host "---  $(($tray.Modules | ForEach-Object { $_.ModuleName }) -join ' ')"
Check ($private -lt 3) 'private memory is under 3 MB'
Check ($used -eq 0) 'takes no CPU when idle'
$last = Changed
$null = [Native]::PostMessage((Tray), 0x8003, 0, 0)
Check (Until { (Changed) -gt $last } 30) 'changes when asked'
$created = [Native]::RegisterWindowMessage('TaskbarCreated')
$null = [Native]::PostMessage((Tray), $created, 0, 0)
Start-Sleep 1
Check (-not $tray.HasExited) 'outlives the taskbar starting again'
$null = [Native]::PostMessage((Tray), 0x8002, 0, 0)
Check ($tray.WaitForExit(10000) -and $tray.ExitCode -eq 0) 'quits when asked'
Set-Content (Join-Path $data 'settings.ini') "[settings]`r`nminutes=1"
$tray = Start-Process $exe -PassThru
$null = $tray.Handle
if (Until { (Tray) -ne 0 } 10) {
    Start-Sleep 5 # it may have been due already
    $last = Changed
    # One asked for late in a minute, as above, is followed by a whole one.
    Check ((Until { (Changed) -gt $last } 100) -and (Changed) % 60 -le 3) "changes by the clock ($((Changed) % 60) s past the minute)"
    $null = [Native]::PostMessage((Tray), 0x8002, 0, 0)
}
if (-not $tray.WaitForExit(10000)) { $tray.Kill() }

Write-Host '--- following Windows'
function State([string]$name) { "$((Lines (Join-Path $data 'state.ini')) -match "^$name=")" }
function Seeds { "$((Lines (Join-Path $data 'state.ini')) -match '^[0-9a-f]{16}=\d')" }
function Thrown([string]$seed) { [uint64]$seed -band 0xffffffffffff } # without the colours, which are added once another comes
function Key([int[]]$keys) {
    foreach ($key in $keys) { [Native]::keybd_event($key, 0, 0, 0) }
    foreach ($key in $keys) { [Native]::keybd_event($key, 0, 2, 0) }
    Start-Sleep 3
}
function Current { "$((Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\VirtualDesktops' -ErrorAction SilentlyContinue).CurrentVirtualDesktop)" }
Set-Dark 0
Set-Content (Join-Path $data 'settings.ini') "[settings]`r`nby-mode=3"
$null = Run '--render', 'next'
Check ((State 'mode') -eq 'mode=1') 'chooses a dark pattern under a light Windows, if they are to be dark'
Set-Content (Join-Path $data 'settings.ini') "[settings]`r`nby-mode=1`r`nall-desktops=1"
$null = Run '--render', 'next'
Check ((State 'mode') -eq 'mode=0') 'notes that a pattern was chosen for a light Windows'
Key 0x5b, 0x11, 0x44 # another virtual desktop, so that Windows keeps which one is shown
$tray = Start-Process $exe -PassThru
$null = $tray.Handle
$null = Until { (Tray) -ne 0 } 10
Start-Sleep 5
$last = Changed
Set-Dark 1
$answer = [IntPtr]::Zero
$null = [Native]::SendMessageTimeout(0xffff, 0x1a, 0, 'ImmersiveColorSet', 2, 2000, [ref]$answer)
Check ((Until { (Changed) -gt $last } 30) -and (Until { (State 'mode') -eq 'mode=1' } 20)) 'changes when Windows goes dark'
Start-Sleep 3
$last = Seeds
$null = [Native]::PostMessage((Tray), 0x8004, 0, 0x202)
$null = [Native]::PostMessage((Tray), 0x8004, 0, 0x203)
$null = [Native]::PostMessage((Tray), 0x8004, 0, 0x202)
$null = Until { (Seeds) -ne $last } 20
Start-Sleep 5
$seeds = (Seeds) -replace '^.*=', '' -split '[ ,]'
$first = ($last -replace '^.*=', '' -split '[ ,]')[0]
Check ((Thrown $seeds[0]) -ne (Thrown $first) -and (Thrown $seeds[1]) -eq (Thrown $first)) "a double click on its icon gives one new wallpaper ($seeds after $first)"
$last = Seeds
Start-Sleep 1
$null = [Native]::PostMessage((Tray), 0x8004, 0, 0x202)
Check (Until { (Seeds) -ne $last } 20) 'and so does a click'
Start-Sleep 3
if (Current) {
    $ours = Wallpaper
    Set-Wallpaper $before
    $was = Current
    Key 0x5b, 0x11, 0x25
    Check ((Current) -ne $was -and (Until { (Wallpaper) -eq $ours } 10)) 'the same wallpaper on the other virtual desktop'
    $tray.Refresh()
    $busy = $tray.TotalProcessorTime.TotalMilliseconds
    Start-Sleep 10
    $tray.Refresh()
    Check ($tray.TotalProcessorTime.TotalMilliseconds -eq $busy -and $tray.PrivateMemorySize64 -lt 3MB) 'waiting for that takes no CPU either'
}
else { Write-Host '---  no virtual desktops here' }
$null = [Native]::PostMessage((Tray), 0x8002, 0, 0)
if (-not $tray.WaitForExit(10000)) { $tray.Kill() }
Set-Dark 0

Write-Host '--- screensaver'
function Saver { [Native]::FindWindow('SkifteSaver', [NullString]::Value) }
$saver = Start-Process $exe -ArgumentList '/s' -PassThru
$null = $saver.Handle
Check (Until { (Saver) -ne 0 } 10) 'covers the screen'
Start-Sleep 5
$saver.Refresh()
Check (-not $saver.HasExited) 'stays while nothing is touched'
if (-not $saver.HasExited) {
    $start = $saver.TotalProcessorTime.TotalMilliseconds
    Start-Sleep 5
    $saver.Refresh()
    Write-Host "---  screensaver: $([math]::Round($saver.PrivateMemorySize64 / 1MB, 1)) MB private, $($saver.TotalProcessorTime.TotalMilliseconds - $start) ms CPU in 5 s between pictures"
    $null = [Native]::PostMessage((Saver), 0x100, 0x20, 0)
    Check ($saver.WaitForExit(1000) -and $saver.ExitCode -eq 0) 'ends at a key'
}
$form = New-Object Windows.Forms.Form -Property @{ Width = 300; Height = 240; TopMost = $true }
$form.Show()
$preview = Start-Process $exe -ArgumentList '/p', $form.Handle -PassThru
$null = $preview.Handle
$inside = Until { [Windows.Forms.Application]::DoEvents(); [Native]::FindWindowEx($form.Handle, 0, 'SkifteSaver', [NullString]::Value) -ne 0 } 10
Check $inside 'shows in the dialog'
$form.Close()
$form.Dispose()
Check ($preview.WaitForExit(5000)) 'ends with the dialog'
if (-not $preview.HasExited) { $preview.Kill() }
Check ((Run '/p', '0') -eq 1) 'refuses a window that is none'

Write-Host '--- settings window'
Clear-Data
Set-Wallpaper $before
function Dialog { [Native]::FindWindow('SkifteSettings', [NullString]::Value) }
function Photo([IntPtr]$window, [string]$file) {
    $place = New-Object Native+Place
    $null = [Native]::GetWindowRect($window, [ref]$place)
    $bitmap = New-Object Drawing.Bitmap ([math]::Max($place.Right - $place.Left, 1)), ([math]::Max($place.Bottom - $place.Top, 1))
    $graphics = [Drawing.Graphics]::FromImage($bitmap)
    $graphics.CopyFromScreen($place.Left, $place.Top, 0, 0, $bitmap.Size)
    $bitmap.Save((Join-Path $pictures $file))
    $graphics.Dispose(); $bitmap.Dispose()
}
$tray = Start-Process $exe -PassThru
$null = $tray.Handle
Check (Until { (Dialog) -ne 0 } 10) 'the first start asks for settings'
Check ([Native]::FindWindow('SkifteSettings', 'Linjal: Skifte') -ne 0) 'it has the whole name'
function Pages([string]$name) {
    Start-Sleep 2
    for ($i = 0; $i -lt 7; $i++) {
        $null = [Native]::PostMessage((Dialog), 0x111, 400 + $i, 0)
        Start-Sleep -Milliseconds 700
        Photo (Dialog) "$name-$i.png"
    }
}
Pages 'light'
Check (-not (Test-Path (Join-Path $data 'wall-*.png'))) 'nothing is changed before they are given'
$null = [Native]::PostMessage((Dialog), 0x111, 2, 0)
Check ($tray.WaitForExit(10000)) 'Cancel at the first start ends it'
Check (-not (Test-Path (Join-Path $data 'settings.ini'))) 'Cancel saves nothing'
$tray = Start-Process $exe -PassThru
$null = $tray.Handle
$null = Until { (Dialog) -ne 0 } 10
$null = [Native]::PostMessage((Dialog), 0x111, 1, 0)
Check (Until { (Tray) -ne 0 } 10) 'OK goes on to the tray'
Check (Until { (Drawn).Count -gt 0 } 30) 'and to a first wallpaper'
Check ((Dialog) -ne 0) 'with the settings still open'
Start-Sleep 1
function May-Save { [Native]::IsWindowEnabled([Native]::GetDlgItem((Dialog), 1)) }
$null = [Native]::PostMessage((Dialog), 0x111, 403, 0)
Start-Sleep 1
$switch = [Native]::GetDlgItem((Dialog), 137)
$saved = May-Save
$null = [Native]::PostMessage($switch, 0xf5, 0, 0)
$changed = Until { May-Save } 5
$null = [Native]::PostMessage($switch, 0xf5, 0, 0)
Check (-not $saved -and $changed -and (Until { -not (May-Save) } 5)) 'Save is there only while there is something to save'
Photo (Dialog) 'saved.png'
Check (-not [Native]::IsWindowVisible([Native]::GetDlgItem((Dialog), 135))) 'and the first start''s tick box gone, on other pages too'
$null = [Native]::PostMessage((Dialog), 0x111, 2, 0)
Check (Until { (Dialog) -eq 0 } 10) 'which Close closes, as there is nothing to save'
function Seen { "$((Lines (Join-Path $data 'state.ini')) -match '^kinds-seen=')" }
Check ((Seen) -eq 'kinds-seen=-1') 'all the patterns there are are seen at the first start'
function Kinds { "$((Lines (Join-Path $data 'settings.ini')) -match '^kinds=')" }
function Click-Settings([int[]]$ids) {
    $null = Start-Process $exe
    $null = Until { (Dialog) -ne 0 } 10
    Start-Sleep 1
    foreach ($id in $ids) { $null = [Native]::PostMessage((Dialog), 0x111, $id, 0); Start-Sleep -Milliseconds 300 }
}
Click-Settings 400, 720, 701 # Only Scenes, and all of Graphic
Photo (Dialog) 'styles.png'
$null = [Native]::PostMessage((Dialog), 0x111, 1, 0)
Check (Until { (Kinds) -eq 'kinds=-8478255611660730368' } 5) "Only these leaves one style, and Select all adds another ($(Kinds))"
$null = [Native]::PostMessage((Dialog), 0x111, 723, 0)
Start-Sleep 1
Photo (Dialog) 'only-abstract.png'
$null = [Native]::PostMessage((Dialog), 0x111, 2, 0)
function Question { [Native]::FindWindow('#32770', 'Linjal: Skifte') }
$asked = Until { (Question) -ne 0 } 5
$null = [Native]::PostMessage((Question), 0x111, 7, 0) # No
Check ($asked -and (Until { (Dialog) -eq 0 } 10) -and (Kinds) -eq 'kinds=-8478255611660730368') 'and closing without saving takes Only these back'
Click-Settings 700, 701, 702, 703, 1
Check (Until { (Kinds) -eq 'kinds=-1' } 5) "the four styles are all the patterns ($(Kinds))"
$null = [Native]::PostMessage((Dialog), 0x111, 2, 0)
$null = Until { (Dialog) -eq 0 } 10
Start-Sleep 5 # for the wallpapers that saving may have asked for
# No set of colours, only patterns' own.
function Colours { "$((Lines (Join-Path $data 'settings.ini')) -match '^(sets|its-own-colours)=')" }
$null = [Native]::WritePrivateProfileString('settings', 'its-own-colours', '1', (Join-Path $data 'settings.ini'))
Click-Settings 401, 714
Photo (Dialog) 'only-own-colours.png'
$null = [Native]::PostMessage((Dialog), 0x111, 1, 0)
Check (Until { (Colours) -match 'sets=0( |$)' } 5) "every set can be cleared while patterns' own colours are on ($(Colours))"
$null = [Native]::PostMessage((Dialog), 0x111, 2, 0)
$null = Until { (Dialog) -eq 0 } 10
Check ((Run '--render', 'next') -eq 0 -and (Colours) -match 'sets=0( |$)') 'and there are wallpapers in them'
$null = [Native]::WritePrivateProfileString('settings', 'its-own-colours', '0', (Join-Path $data 'settings.ini'))
Click-Settings 704, 1
Check (Until { (Colours) -notmatch 'sets=0( |$)' } 5) "and all sets can be chosen again ($(Colours))"
$null = [Native]::PostMessage((Dialog), 0x111, 2, 0)
$null = Until { (Dialog) -eq 0 } 10
Start-Sleep 5
# As if Penrose had come with an update.
$null = [Native]::WritePrivateProfileString('state', 'kinds-seen', '-2097153', (Join-Path $data 'state.ini'))
$null = Start-Process $exe
Check (Until { (Dialog) -ne 0 } 10) 'a second start opens the settings'
Start-Sleep 1
$last = Changed
Start-Sleep 1
$null = [Native]::PostMessage((Dialog), 0x111, 142, 0)
Check (Until { (Changed) -gt $last } 20) 'Next wallpaper changes it'
Check ((Dialog) -ne 0) 'and stays open'
Start-Sleep 2
Photo (Dialog) 'new.png'
$chosen = (Lines (Join-Path $data 'settings.ini')) -match '^(kinds|sets)='
$scroller = [Native]::FindWindowEx((Dialog), 0, 'SkifteScroll', [NullString]::Value)
$null = [Native]::PostMessage((Dialog), 0x111, 571, 0) # a click on Penrose's tile
$off = Until { May-Save } 5
$null = [Native]::PostMessage((Dialog), 0x111, 571, 0)
Check ($off -and (Until { -not (May-Save) } 5)) 'a click on a pattern turns it off, and another on'
# A right click, and the only one of its menu: Open in Create.
function Menu { [Native]::FindWindow('#32768', [NullString]::Value) }
function Keys([int[]]$keys) {
    $null = Until { (Menu) -ne 0 } 5
    Start-Sleep 1
    foreach ($key in $keys) { $null = [Native]::PostMessage((Dialog), 0x100, $key, 0); Start-Sleep -Milliseconds 100 }
    $null = Until { (Menu) -eq 0 } 5
}
$null = [Native]::PostMessage((Dialog), 0x7b, [Native]::GetDlgItem($scroller, 571), -1)
Keys 0x28, 0x0d
Check (Until { [Native]::IsWindowVisible([Native]::GetDlgItem((Dialog), 146)) } 5) 'a right click on a pattern opens it in Create'
Start-Sleep 2
Photo (Dialog) 'create-penrose.png'
# A right click on the preview, and the last of its menu: Copy link.
function Link-Json {
    $text = ("$(Get-Clipboard)" -replace '^.*#', '').Replace('-', '+').Replace('_', '/')
    [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String($text + '=' * ((4 - $text.Length % 4) % 4)))
}
Copy-Text 'nothing'
$place = New-Object Native+Place
$null = [Native]::GetWindowRect((Dialog), [ref]$place)
$null = [Native]::PostMessage((Dialog), 0x7b, (Dialog), (($place.Top + 230) * 65536 + $place.Left + 600))
$menu = Until { [Native]::FindWindow('#32768', [NullString]::Value) -ne 0 } 5
Start-Sleep 1
Photo (Dialog) 'preview-menu.png'
$null = [Native]::PostMessage((Dialog), 0x100, 0x26, 0)
$null = [Native]::PostMessage((Dialog), 0x100, 0x0d, 0)
$copied = Until { "$(Get-Clipboard)" -like 'https://linjal.app/*' } 10
Check ($menu -and $copied -and (Link-Json) -like '*"kind":"penrose"*') "a right click on the preview copies a link to it ($menu, $copied)"
Check ((Seen) -eq 'kinds-seen=-1') 'a new pattern is marked until it is seen'
$null = [Native]::PostMessage((Dialog), 0x111, 401, 0)
Start-Sleep 1
1..20 | ForEach-Object { $null = [Native]::PostMessage((Dialog), 0x20a, -7864320, 0) }
Start-Sleep 1
Photo (Dialog) 'colours-end.png'
$null = [Native]::PostMessage((Dialog), 0x111, 402, 0)
Start-Sleep 1
# The lists with pictures: of the colours, the first of Linjal's own after Random and its heading.
$null = [Native]::PostMessage((Dialog), 0x111, 146, 0)
$null = Until { (Menu) -ne 0 } 5
Start-Sleep 1
Photo (Menu) 'create-patterns.png'
Keys 0x1b
$null = [Native]::PostMessage((Dialog), 0x111, 147, 0)
$null = Until { (Menu) -ne 0 } 5
Start-Sleep 1
Photo (Menu) 'create-colours.png'
Keys 0x28, 0x28, 0x0d
Start-Sleep 2
Photo (Dialog) 'create-dusk.png'
foreach ($id in 148, 149) {
    $use = [Native]::GetDlgItem((Dialog), $id)
    $null = [Native]::PostMessage($use, 0xf5, 0, 0)
    $changed = Until { May-Save } 5
    $null = [Native]::PostMessage($use, 0xf5, 0, 0)
    Check ($changed -and (Until { -not (May-Save) } 5)) "what is shown can be turned off and on there ($id)"
}
$null = [Native]::PostMessage((Dialog), 0x111, 110, 0) # Generate
Start-Sleep 1
$last = Changed
Start-Sleep 1
$null = [Native]::PostMessage((Dialog), 0x111, 111, 0)
$null = Until { (Changed) -gt $last } 20
# That's when it starts to draw; the link is to the new pattern once it's on the desktop.
$null = Until {
    Copy-Text 'nothing'
    $script:code = Run '--link'
    $text = ("$(Get-Clipboard)" -replace '^.*#', '').Replace('-', '+').Replace('_', '/')
    $script:json = [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String($text + '=' * ((4 - $text.Length % 4) % 4)))
    $script:json -like '*"kind":"penrose"*'
} 2
Check ($code -eq 0 -and $json -like '*"kind":"penrose"*' -and $json -like '*#7a3cff*') "Set as wallpaper puts what was created on the desktop ($json)"
function Minutes { (Lines (Join-Path $data 'settings.ini')) -match '^minutes=' }
$null = [Native]::PostMessage((Dialog), 0x112, 0xf020, 0)
Check (Until { [Native]::IsIconic((Dialog)) } 5) 'can be minimised'
$null = Start-Process $exe
Check (Until { -not [Native]::IsIconic((Dialog)) } 10) 'and is brought back by another start'
$null = [Native]::PostMessage((Tray), 0x111, 101, 0)
Check (Until { (Minutes) -eq 'minutes=5' } 5) 'the menu changes how often'
$null = [Native]::PostMessage((Dialog), 0x111, 1, 0)
Start-Sleep 2
Check ((Dialog) -ne 0 -and (Minutes) -eq 'minutes=5') 'and saving the settings leaves that alone, and the window open'
$null = [Native]::PostMessage((Dialog), 0x111, 2, 0)
Check ("$((Lines (Join-Path $data 'settings.ini')) -match '^(kinds|sets)=')" -eq "$chosen" -and $chosen.Count -eq 2) 'creating turns nothing on or off'
$null = Until { (Dialog) -eq 0 } 10
$hotkey = "$((Lines (Join-Path $data 'state.ini')) -match '^hotkey-taken=')"
$last = Changed
Start-Sleep 1
$null = [Native]::PostMessage((Tray), 0x312, 1, 0)
Check ($hotkey -eq '' -and (Until { (Changed) -gt $last } 20)) "the keys give the next wallpaper $hotkey"
Check ((Run '--favourite') -eq 0) 'makes a favourite while the tray runs'
Check ("$((Lines (Join-Path $data 'state.ini')) -match '^update-looked=')" -ne '') 'the tray notes when to look for a new version'
$null = [Native]::WritePrivateProfileString('state', 'update', '99.0', (Join-Path $data 'state.ini'))
Set-Dark 1
$null = Start-Process $exe
$null = Until { (Dialog) -ne 0 } 10
Pages 'dark'
function Shows([int]$id) {
    $scroller = [Native]::FindWindowEx((Dialog), 0, 'SkifteScroll', [NullString]::Value)
    [Native]::IsWindowVisible([Native]::GetDlgItem($scroller, $id))
}
$null = [Native]::PostMessage((Dialog), 0x111, 405, 0)
Check ((Until { Shows 1012 } 5) -and -not (Shows 1013)) 'the gallery shows the favourite'
$state = Join-Path $data 'state.ini'
$first = "$((Lines $state) -match '^[0-9a-f]{16}=')"
$null = [Native]::PostMessage((Tray), 0x8003, 0, 0)
$null = Until { "$((Lines $state) -match '^[0-9a-f]{16}=')" -ne $first } 20
$null = Run '--favourite'
Check (Until { Shows 1013 } 5) 'and one that is added while it is open'
Photo (Dialog) 'gallery.png'
$null = [Native]::PostMessage((Dialog), 0x111, 1012, 0)
Check (Until { [Native]::IsWindowVisible([Native]::GetDlgItem((Dialog), 146)) } 5) 'a click on one opens it in Create'
# More than fit the page: it scrolls, and draws those that come into view.
$list = Join-Path $data 'favourites.txt'
$kept = Lines $list
$null = [Native]::PostMessage((Dialog), 0x111, 2, 0)
$null = Until { (Dialog) -eq 0 } 10
Set-Content $list (@($kept) + (1..98 | ForEach-Object { 844424930131968 + 281474976710656 * ($_ % 17) + $_ }))
$null = Start-Process $exe
$null = Until { (Dialog) -ne 0 } 10
Start-Sleep 1
$null = [Native]::PostMessage((Dialog), 0x111, 405, 0)
Check ((Until { Shows 1111 } 5) -and -not (Shows 1112)) 'shows a hundred favourites'
Start-Sleep 1
Photo (Dialog) 'favourites.png'
1..60 | ForEach-Object { $null = [Native]::PostMessage((Dialog), 0x20a, -7864320, 0) }
Start-Sleep 2
Photo (Dialog) 'favourites-end.png'
$null = Run '--favourite'
$null = Run '--favourite'
Check (@(Lines $list).Count -eq 100) 'and keeps them all when one is added and taken away'
Set-Content $list $kept
$null = [Native]::PostMessage((Dialog), 0x111, 2, 0)
$null = Until { (Dialog) -eq 0 } 10
$null = Start-Process $exe
$null = Until { (Dialog) -ne 0 } 10
$null = [Native]::PostMessage((Dialog), 0x111, 405, 0)
$null = Until { Shows 1013 } 5
$null = Run '--favourite'
Check (Until { -not (Shows 1013) } 5) 'and not one that is taken away'
$null = [Native]::PostMessage((Dialog), 0x111, 2, 0)
$null = Until { (Dialog) -eq 0 } 10
foreach ($dark in 1, 0) {
    Set-Dark $dark
    $null = [Native]::SetCursorPos(200, 300)
    $null = [Native]::PostMessage((Tray), 0x8004, 0, 0x205)
    $shown = Until { (Menu) -ne 0 } 5
    Check $shown 'shows its menu'
    Start-Sleep 1
    if ($shown) { Photo (Menu) "menu-$dark.png" }
    $null = [Native]::PostMessage((Tray), 0x1f, 0, 0)
    $null = Until { (Menu) -eq 0 } 5
}
$null = [Native]::PostMessage((Tray), 0x8002, 0, 0)
Check ($tray.WaitForExit(10000)) 'quits'

Write-Host '--- in Windows'
Check ((Run '--self-test', 'startup') -eq 0) 'starts at sign-in only when asked, and follows the file'
$usual = $exe
$exe = Join-Path ([IO.Path]::GetTempPath()) 'Skifte.exe'
Copy-Item $Source $exe -Force
$code = Run '--self-test', 'startup-temporary'
Check ($code -eq 0) "does not start at sign-in from a temporary folder, as when run inside a zip ($code)"
Remove-Item $exe
$exe = $usual
$code = Run '--self-test', 'saver'
Check ($code -eq 0) "is the screensaver when asked, and puts back the old one ($code)"
if ($desktop) {
    Set-Content (Join-Path $data 'mine.txt') 'not of Skifte'
    $null = Run '--render', 'next'
    Show-Kept
    $code = Run '--self-test', 'remove'
    Check ($code -eq 0) "takes itself away ($code)"
    Check ("$((Get-ChildItem $data).Name)" -eq 'mine.txt') "and leaves only what isn't its own: $((Get-ChildItem $data).Name)"
    Check ((Wallpaper) -eq $before) 'and the old wallpaper'
    Remove-Item (Join-Path $data 'mine.txt')
    $code = Run '--self-test', 'remove'
    Check ($code -eq 0 -and -not (Test-Path $data)) "leaves no folder behind ($code): $(if (Test-Path $data) { (Get-ChildItem $data).Name })"
}

Write-Host "--- $script:failed failed"
exit [int]($script:failed -gt 0)
