<#
Measures one run of the desktop app and prints one line (or a CSV when -Csv is given).
Read-only: it starts the app, samples it with documented .NET process counters, and closes it.

  -Mode startup   Time until the window exists, over -Runs launches
  -Mode steady    Memory, handles, threads, CPU and GPU after -Settle seconds, over -Seconds
  -Mode session   One sample every -Every seconds until -Seconds of awake time, written to -Csv
-OffScreen parks the window outside the desktop, where it keeps drawing but cannot be closed by accident.
-Active switches page once a second with window messages sent to this app only.
#>
param([Parameter(Mandatory)][string]$Exe, [ValidateSet('startup','steady','session')][string]$Mode='steady',
      [string]$AppArgs='', [string]$Label='', [int]$Settle=12, [int]$Seconds=10, [int]$Every=10, [int]$Runs=5, [string]$Csv='', [switch]$Active, [switch]$OffScreen)
Add-Type @"
using System; using System.Runtime.InteropServices;
public class Native {
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  [DllImport("user32.dll")] public static extern uint GetDpiForWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern int GetGuiResources(IntPtr p, int kind);
  [DllImport("user32.dll")] public static extern bool SetProcessDpiAwarenessContext(IntPtr c);
  [DllImport("kernel32.dll")] public static extern uint SetThreadExecutionState(uint f);
  [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr a, int x, int y, int cx, int cy, uint f);
  [StructLayout(LayoutKind.Sequential)] struct LastInput { public uint size; public uint tick; }
  [DllImport("user32.dll")] static extern bool GetLastInputInfo(ref LastInput i);
  // Seconds since anyone used the mouse or keyboard. Tells a person closing the window from a fault.
  public static int IdleSeconds() { var i=new LastInput(); i.size=8; GetLastInputInfo(ref i); return (int)((uint)Environment.TickCount-i.tick)/1000; }
}
"@
[void][Native]::SetProcessDpiAwarenessContext([IntPtr](-4))
function Start-App {
  $sp=@{FilePath=$Exe;PassThru=$true}; if($AppArgs){$sp.ArgumentList=$AppArgs}
  $sw=[Diagnostics.Stopwatch]::StartNew(); $p=Start-Process @sp; $null=$p.Handle
  while($p.MainWindowHandle -eq 0 -and $sw.ElapsedMilliseconds -lt 15000){ Start-Sleep -Milliseconds 5; $p.Refresh() }
  if($p.MainWindowHandle -eq 0){ throw "no window" }
  $ms=$sw.ElapsedMilliseconds
  if($OffScreen){ [void][Native]::SetWindowPos($p.MainWindowHandle,[IntPtr]::Zero,-6000,100,0,0,0x15) }
  [pscustomobject]@{P=$p;Ms=$ms}
}
function Stop-App($p) { [void]$p.CloseMainWindow(); if($p.WaitForExit(8000)){"exit $($p.ExitCode)"}else{$p.Kill();"KILLED"} }
function Switch-Page($p,$i) {
  $s=[Native]::GetDpiForWindow($p.MainWindowHandle)/96.0
  $x=[int](60*$s); $y=[int]((83+33.3*($i%8))*$s); $l=[IntPtr](($y -shl 16) -bor $x)
  foreach($m in @(0x200,0),@(0x201,1),@(0x202,0)){ [void][Native]::PostMessage($p.MainWindowHandle,$m[0],[IntPtr]$m[1],$l) }
}
if($Mode -eq 'startup'){
  $t=1..$Runs|%{ $a=Start-App; Start-Sleep -Milliseconds 700; $null=Stop-App $a.P; $a.Ms }
  $o=$t|sort; "$Label startup to window ms: $($t -join ', ') median $($o[[int][math]::Floor($o.Count/2)])"; exit
}
$a=Start-App; $p=$a.P; Start-Sleep $Settle; $p.Refresh(); if($p.HasExited){ "app exited during settling, code $($p.ExitCode)"; exit 1 } $c0=$p.TotalProcessorTime; $sw=[Diagnostics.Stopwatch]::StartNew()
if($Mode -eq 'session'){
  # Ask Windows to stay awake for this run only. A closed lid or idle standby on battery can still
  # suspend the computer, so only awake time counts towards -Seconds.
  [void][Native]::SetThreadExecutionState([uint32]"0x80000001")
  'elapsed_s,working_set_mib,private_mib,handles,threads,gdi,user,cpu_ms,responding,user_idle_s' | Out-File $Csv -Encoding ascii
  $awake=0.0; $last=0.0; $gaps=0
  while($awake -lt $Seconds){
    $now=$sw.Elapsed.TotalSeconds; $step=$now-$last; $last=$now
    if($step -gt $Every+5){ $gaps++; $step=$Every }; $awake+=$step
    $p.Refresh(); if($p.HasExited){ "app exited early at $($p.ExitTime), code $($p.ExitCode), last user input $([Native]::IdleSeconds()) s ago"; exit 1 }
    "$([int]$sw.Elapsed.TotalSeconds),$([math]::Round($p.WorkingSet64/1MB,2)),$([math]::Round($p.PrivateMemorySize64/1MB,2)),$($p.HandleCount),$($p.Threads.Count),$([Native]::GetGuiResources($p.Handle,0)),$([Native]::GetGuiResources($p.Handle,1)),$([int]($p.TotalProcessorTime-$c0).TotalMilliseconds),$($p.Responding),$([Native]::IdleSeconds())" | Out-File $Csv -Append -Encoding ascii
    Start-Sleep $Every
  }
  "session done: $([int]$awake) s awake, $([int]$sw.Elapsed.TotalSeconds) s elapsed, $gaps gaps, $(Stop-App $p)"; exit
}
$i=0; while($sw.Elapsed.TotalSeconds -lt $Seconds){ if($Active){ Switch-Page $p $i; $i++ }; Start-Sleep -Milliseconds 1000 }
$p.Refresh(); if($p.HasExited){ "$Label exited early at $($p.ExitTime), code $($p.ExitCode), last user input $([Native]::IdleSeconds()) s ago"; exit 1 }
$cpu=($p.TotalProcessorTime-$c0).TotalSeconds/$sw.Elapsed.TotalSeconds*100
$gpu=try{ [math]::Round(((Get-Counter "\GPU Engine(pid_$($p.Id)_*)\Utilization Percentage" -ErrorAction Stop).CounterSamples|measure CookedValue -Sum).Sum,2) }catch{'n/a'}
"{0,-22} ws {1,6:N1}  private {2,6:N1}  peak_ws {3,6:N1} MiB  handles {4}  threads {5}  cpu {6:N2}% of one core ({7:N3}% of total)  gpu {8}%  {9}" -f $Label,($p.WorkingSet64/1MB),($p.PrivateMemorySize64/1MB),($p.PeakWorkingSet64/1MB),$p.HandleCount,$p.Threads.Count,$cpu,($cpu/[Environment]::ProcessorCount),$gpu,(Stop-App $p)
