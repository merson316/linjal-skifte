param([string]$exe)
$pictures = Join-Path (Get-Location) 'pictures'; $null = New-Item -ItemType Directory $pictures -Force
$env:LOCALAPPDATA = Join-Path $env:USERPROFILE 'hover'
$data = Join-Path $env:LOCALAPPDATA 'Skifte'; $null = New-Item -ItemType Directory $data -Force
Add-Type -AssemblyName System.Drawing
Add-Type -ReferencedAssemblies System.Drawing @'
using System; using System.Drawing; using System.Collections.Generic; using System.Runtime.InteropServices; using System.Diagnostics; using System.Threading;
public static class N {
  [StructLayout(LayoutKind.Sequential)] public struct R { public int L, T, Ri, B; }
  [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr c);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string k, string n);
  [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindowEx(IntPtr p, IntPtr a, string k, string n);
  [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr w, int id);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr w, out R r);
  [DllImport("user32.dll", SetLastError=true)] public static extern bool PostMessage(IntPtr w, uint m, IntPtr a, IntPtr b);
  [DllImport("user32.dll")] public static extern bool SetCursorPos(int x, int y);
  [DllImport("user32.dll")] public static extern void mouse_event(uint f, int x, int y, int d, IntPtr e);
  [DllImport("user32.dll")] public static extern int GetSystemMetrics(int i);
  [DllImport("user32.dll")] public static extern bool SystemParametersInfo(uint a, uint n, IntPtr p, uint f);
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr w);
  [DllImport("user32.dll", CharSet=CharSet.Ansi)] static extern bool EnumDisplaySettingsA(string d, int m, byte[] b);
  [DllImport("user32.dll", CharSet=CharSet.Ansi)] static extern int ChangeDisplaySettingsA(byte[] b, int f);
  public static string Largest() { var best = new byte[156]; int most = 0; string all = "";
    for (int i = 0; ; i++) { var b = new byte[156]; b[36] = 156; if (!EnumDisplaySettingsA(null, i, b)) break;
      int w = BitConverter.ToInt32(b, 108), h = BitConverter.ToInt32(b, 112); if (all.IndexOf(w + "x" + h) < 0) all += w + "x" + h + " ";
      if (w <= 2600 && w * h > most) { most = w * h; best = b; } }
    return ChangeDisplaySettingsA(best, 0) + " of " + all; }
  static bool Same(byte[] a, byte[] b) { for (int i = 0; i < a.Length; i++) if (a[i] != b[i]) return false; return true; }
  // frames for a while, those that differ, side by side
  public static string Film(Rectangle at, int ms, Action act, string file) {
    var frames = new List<Bitmap>(); var times = new List<long>(); var w = Stopwatch.StartNew(); byte[] last = null; int taken = 0;
    bool did = false;
    while (w.ElapsedMilliseconds < ms) {
      var b = new Bitmap(at.Width, at.Height); using (var g = Graphics.FromImage(b)) g.CopyFromScreen(at.Location, Point.Empty, at.Size);
      taken++;
      var d = b.LockBits(new Rectangle(0,0,b.Width,b.Height), System.Drawing.Imaging.ImageLockMode.ReadOnly, System.Drawing.Imaging.PixelFormat.Format32bppRgb);
      var now = new byte[d.Stride * d.Height]; Marshal.Copy(d.Scan0, now, 0, now.Length); b.UnlockBits(d);
      if (last == null || !Same(now, last)) { frames.Add(b); times.Add(w.ElapsedMilliseconds); last = now; } else b.Dispose();
      if (!did) { did = true; act(); }
    }
    int n = Math.Min(frames.Count, 24), cols = 4;
    using (var all = new Bitmap(cols * (at.Width + 6), Math.Max(1, (n + cols - 1) / cols) * (at.Height + 6))) {
      using (var g = Graphics.FromImage(all)) { g.Clear(Color.Magenta); for (int i = 0; i < n; i++) g.DrawImageUnscaled(frames[i], i % cols * (at.Width + 6), i / cols * (at.Height + 6)); }
      all.Save(file); }
    return file + ": " + taken + " taken, differing at " + string.Join(" ", times);
  }
}
'@
$null = [N]::SetProcessDpiAwarenessContext(-4)
Write-Host "display $([N]::Largest())"
Start-Sleep 2
$null = [N]::SystemParametersInfo(0x1043, 0, 1, 3) # animations in windows
$null = [N]::SystemParametersInfo(0x103F, 0, 1, 3)
Write-Host "screen $([N]::GetSystemMetrics(0)) x $([N]::GetSystemMetrics(1))"
# Triangles and Cells not chosen
Set-Content (Join-Path $data 'settings.ini') "[settings]`r`nkinds=536870902"
$null = Start-Process $exe -ArgumentList '/c' -PassThru
function Dialog { [N]::FindWindow('SkifteSettings', [NullString]::Value) }
for ($i = 0; $i -lt 100 -and (Dialog) -eq 0; $i++) { Start-Sleep -Milliseconds 100 }
Start-Sleep 2
function RectOf($w) { $r = New-Object N+R; $null = [N]::GetWindowRect($w, [ref]$r); $r }
foreach ($dpi in 96, 120, 144, 168, 192) {
    $ok = [N]::PostMessage((Dialog), 0x2E0, $dpi, 0)
    Start-Sleep 3
    $null = [N]::SetForegroundWindow((Dialog))
    $null = [N]::SetCursorPos(1, 1)
    $r = RectOf (Dialog)
    Write-Host "dpi $dpi posted $ok, window $($r.Ri - $r.L) x $($r.B - $r.T)"
    $area = New-Object Drawing.Rectangle $r.L, $r.T, ($r.Ri - $r.L), ($r.B - $r.T)
    $bitmap = New-Object Drawing.Bitmap $area.Width, $area.Height
    $g = [Drawing.Graphics]::FromImage($bitmap); $g.CopyFromScreen($area.Left, $area.Top, 0, 0, $area.Size); $bitmap.Save("$pictures\scale-$dpi.png")
    if ($dpi -notin 96, 168) { continue }
    $scroller = [N]::FindWindowEx((Dialog), 0, 'SkifteScroll', [NullString]::Value)
    $kids = @(); $kid = [IntPtr]::Zero
    while (($kid = [N]::FindWindowEx($scroller, $kid, 'Button', [NullString]::Value)) -ne 0) { $k = RectOf $kid; if ($k.Ri -gt $k.L) { $kids += $k } }
    # add order: all, clear, tile, tick, tile, tick
    $tile = $kids[2]; $tick = $kids[3]; $second = $kids[4]; $tick2 = $kids[5]
    Write-Host "tile $($tile.L),$($tile.T),$($tile.Ri),$($tile.B) tick $($tick.L),$($tick.T),$($tick.Ri),$($tick.B)"
    $film = New-Object Drawing.Rectangle ($tile.L - 4), ($tile.T - 4), ($second.Ri - $tile.L + 8), ($tile.B - $tile.T + 8)
    $mid = { param($k) [N]::SetCursorPos(($k.L + $k.Ri) / 2, ($k.T + $k.B) / 2 + 8) }
    [N]::Film($film, 700, { $null = & $mid $tile }, "$pictures\hover-$dpi-1-tile.png")
    [N]::Film($film, 700, { $null = [N]::SetCursorPos($tick.L + 18, $tick.T + 12) }, "$pictures\hover-$dpi-2-tick.png")
    [N]::Film($film, 700, { $null = & $mid $second }, "$pictures\hover-$dpi-3-second.png")
    [N]::Film($film, 700, { $null = [N]::SetCursorPos($tick2.L + 18, $tick2.T + 12) }, "$pictures\hover-$dpi-4-tick2.png")
    [N]::Film($film, 700, { $null = [N]::SetCursorPos(1, 1) }, "$pictures\hover-$dpi-5-off.png")
    $null = & $mid $second
    Start-Sleep 1
    [N]::Film($film, 700, { [N]::mouse_event(0x800, 0, 0, -120, 0) }, "$pictures\hover-$dpi-6-wheel.png")
    [N]::Film($film, 700, { [N]::mouse_event(0x800, 0, 0, 120, 0) }, "$pictures\hover-$dpi-7-back.png")
}
$null = [N]::PostMessage((Dialog), 0x111, 2, 0)
exit 0
