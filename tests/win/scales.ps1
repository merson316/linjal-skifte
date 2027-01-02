# The settings window at each display scale, and under the mouse: tests\win\scales.ps1 <path to Skifte.exe>
# For Windows PowerShell. It changes the display's size and scale, so it's for a machine that's thrown away.
param([string]$Source)
$ErrorActionPreference = 'Stop'
$script:failed = 0
trap { Write-Host "FAIL stopped at line $($_.InvocationInfo.ScriptLineNumber): $_"; exit 1 }
function Check([bool]$ok, [string]$what) {
    if ($ok) { Write-Host "ok   $what" } else { Write-Host "FAIL $what"; $script:failed++ }
}
$pictures = Join-Path (Get-Location) 'pictures'
$null = New-Item -ItemType Directory $pictures -Force
$env:LOCALAPPDATA = Join-Path $env:USERPROFILE 'Skifte scales'
$data = Join-Path $env:LOCALAPPDATA 'Skifte'
$null = New-Item -ItemType Directory $data -Force
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing @'
using System; using System.Drawing; using System.Drawing.Imaging; using System.Collections.Generic;
using System.Diagnostics; using System.Runtime.InteropServices;
public static class Screen {
    public struct Place { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr context);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindow(string kind, string name);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr FindWindowEx(IntPtr parent, IntPtr after, string kind, string name);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr window, int id);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr window, out Place place);
    [DllImport("user32.dll")] static extern int GetWindowRgnBox(IntPtr window, out Place place);
    [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr window);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window, uint message, IntPtr a, IntPtr b);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr window);
    [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
    [DllImport("user32.dll")] public static extern void mouse_event(uint what, int x, int y, int data, IntPtr extra);
    [DllImport("user32.dll")] public static extern bool SystemParametersInfo(uint action, uint number, IntPtr value, uint flags);
    [DllImport("user32.dll", CharSet = CharSet.Ansi)] static extern bool EnumDisplaySettingsA(string device, int number, byte[] mode);
    [DllImport("user32.dll", CharSet = CharSet.Ansi)] static extern int ChangeDisplaySettingsA(byte[] mode, int flags);
    [DllImport("user32.dll")] static extern int GetDisplayConfigBufferSizes(uint flags, out uint paths, out uint modes);
    [DllImport("user32.dll")] static extern int QueryDisplayConfig(uint flags, ref uint paths, byte[] path, ref uint modes, byte[] mode, IntPtr topology);
    [DllImport("user32.dll")] static extern int DisplayConfigGetDeviceInfo(byte[] packet);
    [DllImport("user32.dll")] static extern int DisplayConfigSetDeviceInfo(byte[] packet);

    public static Rectangle Of(IntPtr window) {
        Place p; GetWindowRect(window, out p); return Rectangle.FromLTRB(p.Left, p.Top, p.Right, p.Bottom);
    }
    public static int Region(IntPtr window) { Place p; return GetWindowRgnBox(window, out p); }

    public static int Size(int w, int h) {
        for (int i = 0; ; i++) {
            var mode = new byte[156]; mode[36] = 156;
            if (!EnumDisplaySettingsA(null, i, mode)) return -100;
            if (BitConverter.ToInt32(mode, 108) == w && BitConverter.ToInt32(mode, 112) == h) return ChangeDisplaySettingsA(mode, 0);
        }
    }
    // Windows has no documented way to set the scale; this is the one its own settings use.
    static byte[] Packet(int type, int size) {
        uint paths, modes; GetDisplayConfigBufferSizes(2, out paths, out modes);
        var path = new byte[paths * 72]; var mode = new byte[modes * 64];
        QueryDisplayConfig(2, ref paths, path, ref modes, mode, IntPtr.Zero);
        var packet = new byte[size];
        BitConverter.GetBytes(type).CopyTo(packet, 0); BitConverter.GetBytes(size).CopyTo(packet, 4);
        Array.Copy(path, 0, packet, 8, 12); // the adapter and the number of the first display
        return packet;
    }
    static readonly int[] Scales = {100, 125, 150, 175, 200, 225, 250, 300, 350, 400, 450, 500};
    public static string Scale(int percent) {
        var now = Packet(-3, 32); int got = DisplayConfigGetDeviceInfo(now);
        int least = BitConverter.ToInt32(now, 20), usual = -least;
        var packet = Packet(-4, 24);
        BitConverter.GetBytes(Array.IndexOf(Scales, percent) - usual).CopyTo(packet, 20);
        return got + " " + DisplayConfigSetDeviceInfo(packet) + ", most " + BitConverter.ToInt32(now, 28);
    }

    public static Bitmap Take(Rectangle at) {
        var picture = new Bitmap(at.Width, at.Height, PixelFormat.Format32bppRgb);
        using (var g = Graphics.FromImage(picture)) g.CopyFromScreen(at.Location, Point.Empty, at.Size);
        return picture;
    }
    static int[] Pixels(Bitmap b, Rectangle at) {
        var pixels = new int[at.Width * at.Height];
        var d = b.LockBits(at, ImageLockMode.ReadOnly, PixelFormat.Format32bppRgb);
        for (int y = 0; y < at.Height; y++) Marshal.Copy(d.Scan0 + y * d.Stride, pixels, y * at.Width, at.Width);
        b.UnlockBits(d);
        return pixels;
    }
    public static int Colors(Rectangle at) {
        using (var b = Take(at)) return new HashSet<int>(Pixels(b, new Rectangle(Point.Empty, at.Size))).Count;
    }
    [DllImport("user32.dll")] static extern bool RedrawWindow(IntPtr window, IntPtr part, IntPtr region, uint how);
    // How many pixels of a window change when all of it is painted again.
    public static int Stale(IntPtr window) {
        var at = Of(window); var all = new Rectangle(Point.Empty, at.Size); int stale = 0;
        using (var before = Take(at)) {
            RedrawWindow(window, IntPtr.Zero, IntPtr.Zero, 0x1 | 0x80 | 0x100);
            System.Threading.Thread.Sleep(150);
            using (var after = Take(at)) {
                int[] a = Pixels(before, all), b = Pixels(after, all);
                for (int i = 0; i < a.Length; i++) if (((a[i] ^ b[i]) & 0xffffff) != 0) stale++;
            }
        }
        return stale;
    }
    // How often a part of the screen changes in the time after the mouse is moved or its wheel turned.
    public static int Changes(Rectangle at, Rectangle part, int x, int y, int wheel, int ms, string file) {
        var frames = new List<Bitmap>(); int[] last = null; int changes = 0;
        part.Offset(-at.X, -at.Y);
        var watch = Stopwatch.StartNew(); bool moved = false;
        while (watch.ElapsedMilliseconds < ms) {
            var b = Take(at); var now = Pixels(b, part);
            bool same = last != null;
            for (int i = 0; same && i < now.Length; i++) same = ((now[i] ^ last[i]) & 0xffffff) == 0;
            if (same) b.Dispose(); else { frames.Add(b); if (last != null) changes++; last = now; }
            if (!moved) { moved = true; if (wheel != 0) mouse_event(0x800, 0, 0, wheel, IntPtr.Zero); else SetCursorPos(x, y); }
        }
        int n = Math.Min(frames.Count, 24), rows = (n + 3) / 4;
        using (var all = new Bitmap(4 * (at.Width + 6), rows * (at.Height + 6))) {
            using (var g = Graphics.FromImage(all)) {
                g.Clear(Color.Magenta);
                for (int i = 0; i < n; i++) g.DrawImageUnscaled(frames[i], i % 4 * (at.Width + 6), i / 4 * (at.Height + 6));
            }
            all.Save(file);
        }
        return changes;
    }
}
'@
$null = [Screen]::SetProcessDpiAwarenessContext(-4)
Write-Host "---  display: $([Screen]::Size(1600, 1200))"
$null = [Screen]::SystemParametersInfo(0x1043, 0, 1, 3) # controls that fade
Set-Content (Join-Path $data 'settings.ini') "[settings]`r`nkinds=536870902" # all but Triangles and Squares
Start-Sleep 2
$null = Start-Process $Source -ArgumentList '/c'
function Dialog { [Screen]::FindWindow('SkifteSettings', [NullString]::Value) }
for ($i = 0; $i -lt 100 -and (Dialog) -eq 0; $i++) { Start-Sleep -Milliseconds 100 }
Check ((Dialog) -ne 0) 'opens'
$null = [Screen]::SetForegroundWindow((Dialog))
foreach ($scale in 100, 125, 150, 175) {
    $null = [Screen]::SetCursorPos(1, 1)
    $did = [Screen]::Scale($scale)
    Start-Sleep 4
    $window = [Screen]::Of((Dialog))
    Check ([Screen]::GetDpiForWindow((Dialog)) -eq $scale * 96 / 100) "the display is at $scale% ($did); the window is $($window.Width) x $($window.Height)"
    $photo = [Screen]::Take($window)
    $photo.Save("$pictures\scale-$scale.png")
    $photo.Dispose()
    $scroller = [Screen]::FindWindowEx((Dialog), 0, 'SkifteScroll', [NullString]::Value)
    $view = [Screen]::Of($scroller)
    # All the tiles, from the top down to the bottom.
    $seen = @{}
    $blank = @()
    $null = [Screen]::SetCursorPos($view.X + 4, $view.Bottom - 4)
    foreach ($turn in 0..12) {
        if ($turn) { 1..3 | ForEach-Object { [Screen]::mouse_event(0x800, 0, 0, -120, 0) } }
        Start-Sleep -Milliseconds 700
        foreach ($kind in 0..63) {
            $tile = [Screen]::Of([Screen]::GetDlgItem($scroller, 550 + $kind))
            if ($tile.Bottom -gt $view.Bottom -or $tile.Top -lt $view.Top -or $seen[$kind]) { continue }
            $seen[$kind] = $true
            $middle = New-Object Drawing.Rectangle ($tile.X + $tile.Width / 4), ($tile.Y + $tile.Height / 4), ($tile.Width / 2), ($tile.Height / 3)
            if ([Screen]::Colors($middle) -lt 2) { $blank += $kind }
        }
        if ($turn -eq 12) {
            $photo = [Screen]::Take($window)
            $photo.Save("$pictures\scrolled-$scale.png")
            $photo.Dispose()
        }
    }
    Check ($seen.Count -eq 64 -and $blank.Count -eq 0) "its $($seen.Count) tiles have pictures at $scale% (blank: $blank)"
    # Scrolling moves what's on the screen: it has to be as if all were painted again.
    $stale = @()
    $null = [Screen]::PostMessage((Dialog), 0x111, 402, 0)
    Start-Sleep 1
    $photo = [Screen]::Take($window)
    $photo.Save("$pictures\create-$scale.png")
    $photo.Dispose()
    foreach ($page in 401, 405, 400) {
        $null = [Screen]::PostMessage((Dialog), 0x111, $page, 0)
        Start-Sleep -Milliseconds 300
        if ($page -eq 401) {
            $photo = [Screen]::Take($window)
            $photo.Save("$pictures\colours-$scale.png")
            $photo.Dispose()
        }
        foreach ($wheel in 3600, -120, -47, -7, -333, 61, -3600, 95) {
            1..3 | ForEach-Object { [Screen]::mouse_event(0x800, 0, 0, $wheel, 0) }
            Start-Sleep -Milliseconds 150
            $stale += [Screen]::Stale($scroller)
        }
    }
    Check (($stale | Measure-Object -Sum).Sum -eq 0) "what is scrolled leaves nothing behind at $scale% ($stale)"
    1..20 | ForEach-Object { [Screen]::mouse_event(0x800, 0, 0, 120, 0) }
    Start-Sleep -Milliseconds 300
    $before = [Screen]::Of([Screen]::GetDlgItem($scroller, 550)).Y
    1..120 | ForEach-Object { $null = [Screen]::PostMessage($scroller, 0x20a, -65536, 0) } # Windows loses some of the mouse's own
    Start-Sleep -Milliseconds 300
    $moved = $before - [Screen]::Of([Screen]::GetDlgItem($scroller, 550)).Y
    Check ([Math]::Abs($moved - 60 * $scale / 100) -le 1) "the smallest steps of a touchpad add up at $scale% ($moved)"
    1..20 | ForEach-Object { [Screen]::mouse_event(0x800, 0, 0, 120, 0) }
    Start-Sleep 1
    $null = [Screen]::SetCursorPos(1, 1)
    Start-Sleep 1
    foreach ($kind in 0, 1) {
        $tile = [Screen]::Of([Screen]::GetDlgItem($scroller, 550 + $kind))
        $tick = [Screen]::Of([Screen]::GetDlgItem($scroller, 200 + $kind))
        if ($kind -eq 0) { Write-Host "---  regions: tile $([Screen]::Region([Screen]::GetDlgItem($scroller, 550))), tick $([Screen]::Region([Screen]::GetDlgItem($scroller, 200)))" }
        $middle = New-Object Drawing.Rectangle ($tick.X + $tick.Width / 3), ($tick.Y + $tick.Height / 3), ($tick.Width / 4), ($tick.Height / 4)
        $x = [int]($tile.X + $tile.Width / 3); $y = [int]($tile.Y + $tile.Height / 2)
        $first = [Screen]::Changes($tile, $middle, $x, $y, 0, 700, "$pictures\hover-$scale-$kind-on.png")
        $off = [Screen]::Changes($tile, $middle, 1, 1, 0, 700, "$pictures\hover-$scale-$kind-off.png")
        $on = [Screen]::Changes($tile, $middle, $x, $y, 0, 700, "$pictures\hover-$scale-$kind-again.png")
        # Onto the tick itself, and back to its tile.
        $null = [Screen]::Changes($tile, $tile, ($tick.X + $tick.Width / 2), ($tick.Y + $tick.Height / 2), 0, 700, "$pictures\hover-$scale-$kind-tick.png")
        $null = [Screen]::Changes($tile, $tile, $x, $y, 0, 700, "$pictures\hover-$scale-$kind-back.png")
        $left = [Screen]::Changes($tile, $middle, 1, 1, 0, 700, "$pictures\hover-$scale-$kind-left.png")
        Check ($first -eq 0 -and $on -eq 0 -and $off -eq 0 -and $left -eq 0) "a tile under the mouse leaves its tick alone at $scale% (kind $kind`: $first, $on, $off, $left)"
    }
}
$null = [Screen]::Scale(100)
Start-Sleep 4
$usual = [Screen]::Of((Dialog)).Width
$null = New-Item 'HKCU:\Software\Microsoft\Accessibility' -Force
Set-ItemProperty 'HKCU:\Software\Microsoft\Accessibility' TextScaleFactor 130 -Type DWord
$null = [Screen]::SystemParametersInfo(0x1043, 0, 1, 3) # tells every window that a setting has changed
Start-Sleep 3
$window = [Screen]::Of((Dialog))
$photo = [Screen]::Take($window)
$photo.Save("$pictures\text-130.png")
$photo.Dispose()
Check ([math]::Abs($window.Width / $usual - 1.3) -lt 0.03) "grows with Windows' text ($usual to $($window.Width))"
$null = [Screen]::PostMessage((Dialog), 0x111, 2, 0)
Write-Host "--- $script:failed failed"
exit [int]($script:failed -gt 0)
