<#
  原版取证统一入口（唯一允许的启动方式）
  用法：
    .\run_probe.ps1 -OutDir orbit_x -Shots 172.00,178.00 -Extra 'ablate=4_61','ablateexact=1'
  内部强制：UTF-8 无 BOM 写 cfg（回读校验无 0x3F）+ 谱面存在性/尺寸校验 + 清空输出目录
            + 强制前台轮询 + 校验 orbitprobe.log 出现 level loaded 才算成功
#>
param(
  [Parameter(Mandatory = $true)][string]$OutDir,
  [double]$Start = 170.5,
  [string]$Shots = '172.00',
  # 6.3xx：允许指定别的谱（滤镜测试谱等）。默认仍是 SUPERMIX，旧调用一字不改。
  [string]$Chart = '',
  [string[]]$Extra = @(),
  [int]$Nobloom = 1,
  [int]$DumpAll = 0,
  [int]$DumpDeco = 0,
  [int]$FormatRaw = 1,
  [int]$Encode = 0,
  [int]$WaitExit = 0,
  [int]$TimeoutSec = 120,
  # 6.208 新增：-Trace 用于「逐帧相机轨迹」取证（活播 4 s，不渲染视频，不落帧）
  [switch]$Trace,
  [double]$TraceLo = 88.0,
  [double]$TraceHi = 92.0
)

$ErrorActionPreference = 'Stop'
$root   = 'D:\HyperOrbit'
$temp   = Join-Path $root 'temp'
$cfg    = Join-Path $root 'tools\orbitprobe\cfg.txt'
$log    = Join-Path $root 'tools\orbitprobe\orbitprobe.log'
$chart  = if ($Chart -ne '') { if ([System.IO.Path]::IsPathRooted($Chart)) { $Chart } else { Join-Path $root $Chart } } else { Join-Path $root 'charts\메인\(SUPERMIX) Camellia - Hello (BPM) SUPERMIX.adofai' }
$chartBytes = 2166951
$game   = 'D:\Program Files (x86)\Steam\steamapps\common\A Dance of Fire and Ice'
$out    = if ([System.IO.Path]::IsPathRooted($OutDir)) { $OutDir } else { Join-Path $temp $OutDir }

# ---------- 1. 谱面预检 ----------
if (-not (Test-Path -LiteralPath $chart)) { throw "谱面不存在：$chart" }
$clen = (Get-Item -LiteralPath $chart).Length
if ($Chart -eq '' -and $clen -ne $chartBytes) { Write-Host "[warn] 谱面长度 $clen != 期望 $chartBytes（谱子被改过？）" -ForegroundColor Yellow }

# ---------- 2. 写 cfg（UTF-8 无 BOM）----------
$lines = @(
  "outdir=$out",
  "chart=$chart",
  "start=$($Start.ToString([System.Globalization.CultureInfo]::InvariantCulture))",
  $(if ($Trace) { 'shots=' } else { "shots=$Shots" }),
  'auto=1', 'nohud=1',
  "nobloom=$Nobloom",
  "dumpall=$DumpAll",
  "dumpdeco=$DumpDeco",
  $(if ($FormatRaw -eq 1) { 'format=raw' } else { 'format=png' }),
  $(if ($Encode -eq 1) { 'encode=1' } else { 'encode=none' }), 'exit=1'
) + $(if ($Trace) { ,@("rottrace=1:$($TraceLo.ToString([System.Globalization.CultureInfo]::InvariantCulture)):$($TraceHi.ToString([System.Globalization.CultureInfo]::InvariantCulture))") } else { @() }) + $Extra
[System.IO.File]::WriteAllLines($cfg, $lines, (New-Object System.Text.UTF8Encoding($false)))

# ---------- 3. cfg 回读校验（这一步就是防"载入错误"）----------
$bytes = [System.IO.File]::ReadAllBytes($cfg)
if ($bytes -contains 0x3F) { throw "cfg 含 0x3F(?)：路径被破坏，拒绝启动" }
$back = [System.IO.File]::ReadAllLines($cfg, [System.Text.Encoding]::UTF8)
$chartLine = @($back | Where-Object { $_ -like 'chart=*' })[0]
$chartPath = $chartLine.Substring(6)
if (-not (Test-Path -LiteralPath $chartPath)) { throw "cfg 里的谱面路径不可用：$chartPath" }
Write-Host "[ok] cfg 校验通过  chart=$chartPath" -ForegroundColor Green

# ---------- 4. 清空输出目录 ----------
if (Test-Path -LiteralPath $out) { Remove-Item -LiteralPath $out -Recurse -Force }
New-Item -ItemType Directory -Path $out -Force | Out-Null
$t0 = Get-Date

# ---------- 5. 启动 + 强制前台 ----------
Add-Type @"
using System; using System.Runtime.InteropServices;
public class ProbeFg {
  [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr h, int c);
  [DllImport("user32.dll")] public static extern IntPtr GetForegroundWindow();
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern bool AttachThreadInput(uint a, uint b, bool f);
  [DllImport("kernel32.dll")] public static extern uint GetCurrentThreadId();
}
"@
function Force-Fore([IntPtr]$h) {
  [ProbeFg]::ShowWindow($h, 9) | Out-Null
  $fg = [ProbeFg]::GetForegroundWindow(); $p = 0
  $ft = [ProbeFg]::GetWindowThreadProcessId($fg, [ref]$p)
  $ct = [ProbeFg]::GetCurrentThreadId()
  [ProbeFg]::AttachThreadInput($ct, $ft, $true) | Out-Null
  [ProbeFg]::SetForegroundWindow($h) | Out-Null
  [ProbeFg]::AttachThreadInput($ct, $ft, $false) | Out-Null
}
try { Get-Process -Name 'A Dance of Fire and Ice' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue } catch { Write-Host '[warn] 已有游戏进程无法结束，尝试继续' }
Start-Sleep -Seconds 2
if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }
Start-Process -FilePath (Join-Path $game 'A Dance of Fire and Ice.exe') -WorkingDirectory $game

$deadline = (Get-Date).AddSeconds($TimeoutSec)
$got = $null
while ((Get-Date) -lt $deadline) {
  Start-Sleep -Milliseconds 1100
  $pr = Get-Process -Name 'A Dance of Fire and Ice' -ErrorAction SilentlyContinue
  if ($pr -and $pr.MainWindowHandle -ne 0) { Force-Fore $pr.MainWindowHandle }
  if ($Trace) {
    # Trace 模式：只等 rottrace.csv 把时间窗写满，然后主动结束游戏
    $csv = Join-Path $out 'rottrace.csv'
    if (Test-Path -LiteralPath $csv) {
      $last = Get-Content -LiteralPath $csv -Tail 1 -ErrorAction SilentlyContinue
      $lt = 0.0
      if ($last) { $p0 = ($last -split ',')[0]; [double]::TryParse($p0, [System.Globalization.NumberStyles]::Float, [System.Globalization.CultureInfo]::InvariantCulture, [ref]$lt) | Out-Null }
      if ($lt -ge ($TraceHi - 0.15)) { $got = Get-Item -LiteralPath $csv; break }
    }
  } else {
    $f = Get-ChildItem -LiteralPath $out -File -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($f) { $got = $f; break }
  }
}
if ($Trace) {
  try { Get-Process -Name 'A Dance of Fire and Ice' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue } catch { }
}

# ---------- 6. 判定有效 ----------
$loaded = $false
if (Test-Path -LiteralPath $log) {
  $loaded = [bool](Select-String -LiteralPath $log -Pattern 'level loaded, floors=' -Quiet)
}
$logTail = if (Test-Path -LiteralPath $log) { (Get-Content -LiteralPath $log -Tail 4) -join "`n" } else { '(无 log)' }
if (-not $got) {
  Write-Host "[FAIL] $TimeoutSec s 内没有出帧 —— 本次取证无效" -ForegroundColor Red
  Write-Host $logTail; exit 2
}
if (-not $loaded) {
  Write-Host "[FAIL] log 里没有 'level loaded' —— 画面可能是上一个场景，数据作废" -ForegroundColor Red
  Write-Host $logTail; exit 3
}
if ($WaitExit -eq 1) { $pr = Get-Process -Name 'A Dance of Fire and Ice' -ErrorAction SilentlyContinue; if ($pr) { $pr | Wait-Process -Timeout 120 -ErrorAction SilentlyContinue } }
# ---------- 6.5 自动校正翻转：.raw 行序自下而上，统一出正立 png ----------
# 见 docs\工程记忆.md 第 17 条 / docs\错误清单.md E038、E050。raw 本体不改，只额外出 png。
if ($FormatRaw -eq 1) {
  $conv = Join-Path $PSScriptRoot '..\raw2png.py'
  if (Test-Path -LiteralPath $conv) {
    try {
      & python $conv --dir $out 2>&1 | Out-Host
    } catch { Write-Host "[warn] raw2png 失败：$_（.raw 仍在，需手动 python tools\raw2png.py --dir <目录>）" -ForegroundColor Yellow }
  } else {
    Write-Host "[warn] 缺少 tools\raw2png.py，raw 未经翻转校正" -ForegroundColor Yellow
  }
}
$files = Get-ChildItem -LiteralPath $out -File | Select-Object Name, Length, LastWriteTime
Write-Host "[ok] 取证成功  出帧目录=$out" -ForegroundColor Green
$files | Format-Table -AutoSize | Out-String | Write-Host
Write-Host $logTail

