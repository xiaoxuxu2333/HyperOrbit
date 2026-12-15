param([string]$chart = 'D:\HyperOrbit\charts\ex4096\EX4096.adofai', [int]$wait = 45, [string]$out = 'x.png', [string]$extra = '')
Add-Type -AssemblyName System.Drawing
Add-Type @"
using System;
using System.Runtime.InteropServices;
public class W7 {
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
}
"@
$env:HYPERORBIT_AUTOSTART = '20'
if ($extra -ne '') { foreach ($kv in $extra.Split(';')) { if ($kv -match '=') { $p2 = $kv.Split('=', 2); Set-Item -Path ("Env:" + $p2[0]) -Value $p2[1] } } }
$log = 'D:\HyperOrbit\temp\ex4096.log'
$p = Start-Process -FilePath 'D:\HyperOrbit\build\HyperOrbit.exe' -ArgumentList ('"' + $chart + '"') -RedirectStandardError $log -PassThru
Start-Sleep -Seconds $wait
$h = $p.MainWindowHandle
[void][W7]::SetForegroundWindow($h)
Start-Sleep -Milliseconds 300
$r = New-Object W7+RECT
[void][W7]::GetWindowRect($h, [ref]$r)
$w = $r.R - $r.L; $hh = $r.B - $r.T
$bmp = New-Object System.Drawing.Bitmap($w, $hh)
$g = [System.Drawing.Graphics]::FromImage($bmp)
$g.CopyFromScreen($r.L, $r.T, 0, 0, $bmp.Size)
$bmp.Save($out)
$g.Dispose(); $bmp.Dispose()
Start-Sleep -Milliseconds 200
Stop-Process -Id $p.Id -Force -ErrorAction SilentlyContinue
"ok -> $out"
