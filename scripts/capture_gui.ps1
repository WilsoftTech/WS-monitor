<#
Starts the desktop app on a page, optionally clicks points in its own window, and saves PNG captures.
-Clicks is a list of "x,y" in window points (96 DPI units), or "wheel,N" to scroll N steps (negative is down), or "wait,N" for N seconds,
or "drag,x,y1,y2" to drag vertically, or "key,N" to press the virtual key N (34 is Page Down). One capture is taken before the first
click and one after each. Input is posted to this app's window only; the desktop is never captured.
#>
param([Parameter(Mandatory)][string]$Exe, [string]$Page='storage', [string[]]$Clicks=@(), [Parameter(Mandatory)][string]$Out, [int]$Settle=5, [int]$W=0, [int]$H=0)
Add-Type -ReferencedAssemblies System.Drawing @"
using System; using System.Drawing; using System.Runtime.InteropServices;
public class Cap {
  [StructLayout(LayoutKind.Sequential)] public struct R { public int l,t,r,b; }
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr c);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out R r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr dc, uint f);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int cx, int cy, uint f);
  public static void Save(IntPtr h, string path) {
    R r; GetWindowRect(h, out r);
    using (var b = new Bitmap(r.r-r.l, r.b-r.t)) { using (var g = Graphics.FromImage(b)) { var dc=g.GetHdc(); PrintWindow(h, dc, 2); g.ReleaseHdc(dc); } b.Save(path); }
  }
}
"@
function Send-Wheel([int]$turns) {
  $r=New-Object Cap+R; [void][Cap]::GetWindowRect($h,[ref]$r)
  $x=[int](($r.l+$r.r)/2+100); $y=[int](($r.t+$r.b)/2); $l=[IntPtr](($y -shl 16) -bor ($x -band 0xFFFF))
  for($i=0;$i -lt [math]::Abs($turns);$i++){ [void][Cap]::PostMessage($h,0x20A,[IntPtr](([math]::Sign($turns)*120) -shl 16),$l); Start-Sleep -Milliseconds 30 }
  Start-Sleep -Milliseconds 800
}
[void][Cap]::SetProcessDpiAwarenessContext([IntPtr](-4))
$p=Start-Process $Exe -ArgumentList "--page $Page" -PassThru; $null=$p.Handle
try {
  for($i=0;$i -lt 500 -and $p.MainWindowHandle -eq 0;$i++){ Start-Sleep -Milliseconds 20; $p.Refresh() }
  $h=$p.MainWindowHandle; if($h -eq 0){ throw 'no window' }
  $s=[Cap]::GetDpiForWindow($h)/96.0
  if($W -gt 0){ [void][Cap]::SetWindowPos($h,[IntPtr]::Zero,0,0,[int]($W*$s),[int]($H*$s),0x16) }
  Start-Sleep $Settle
  [Cap]::Save($h,"$Out-0.png"); $n=0
  foreach($c in $Clicks){
    $n++; $q=$c.Split(",")
    if($q[0] -eq "wheel"){ Send-Wheel ([int]$q[1]); [Cap]::Save($h,"$Out-$n.png"); continue }
    if($q[0] -eq "wait"){ Start-Sleep ([int]$q[1]); [Cap]::Save($h,"$Out-$n.png"); continue }
    if($q[0] -eq "key"){ foreach($m in 0x100,0x101){ [void][Cap]::PostMessage($h,$m,[IntPtr][int]$q[1],[IntPtr]0) }; Start-Sleep -Milliseconds 500; [Cap]::Save($h,"$Out-$n.png"); continue }
    if($q[0] -eq "drag"){
      $x=[int]([double]$q[1]*$s); $a=[int]([double]$q[2]*$s); $b=[int]([double]$q[3]*$s)
      $at={ param($y) [IntPtr](($y -shl 16) -bor $x) }
      foreach($m in @(0x200,0),@(0x201,1)){ [void][Cap]::PostMessage($h,$m[0],[IntPtr]$m[1],(& $at $a)); Start-Sleep -Milliseconds 60 }
      for($i=1;$i -le 8;$i++){ [void][Cap]::PostMessage($h,0x200,[IntPtr]1,(& $at ([int]($a+($b-$a)*$i/8)))); Start-Sleep -Milliseconds 40 }
      Start-Sleep -Milliseconds 200; [Cap]::Save($h,"$Out-$n.png")
      [void][Cap]::PostMessage($h,0x202,[IntPtr]0,(& $at $b)); Start-Sleep -Milliseconds 300; continue
    }
    $l=[IntPtr](([int]([double]$q[1]*$s) -shl 16) -bor [int]([double]$q[0]*$s))
    foreach($m in @(0x200,0),@(0x201,1),@(0x202,0)){ [void][Cap]::PostMessage($h,$m[0],[IntPtr]$m[1],$l); Start-Sleep -Milliseconds 40 }
    Start-Sleep -Milliseconds 1200; [Cap]::Save($h,"$Out-$n.png")
  }
} finally { [void]$p.CloseMainWindow(); if($p.WaitForExit(8000)){ "exit $($p.ExitCode)" } else { $p.Kill(); 'KILLED' } }
