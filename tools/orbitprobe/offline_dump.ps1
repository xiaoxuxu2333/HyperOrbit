<#
  离线全量取证跑批（一次命令跑完，不再逐个时刻手动起游戏）

  分两类产物，来源不同、成本差两个数量级：
    数据档（每帧一行）：一次跑完，60fps 全帧，frames/tiles/filters 每帧，decos 每 6 帧
    图像档（四档消融）：每档一次，10fps 采样

  用法：
    .\offline_dump.ps1 -Chart 'charts\N by 土豆(original ver.)\N by 土豆(original ver.)\level.adofai' -Mode data
    .\offline_dump.ps1 -Chart ... -Mode img -Level 1
    .\offline_dump.ps1 -Chart ... -Mode all          # 数据 + 四档图像，按顺序 unattended 跑完

  必须知道的两条硬约束（都踩过）：
    1) cfg 的 shots 必须留空、只靠 rfps/rfrom/rto，否则旧抓帧路径会和帧驱动抢帧
    2) 每档跑完必须把 cfg.txt 恢复，否则下次跑会带着上一次的消融参数
#>
param(
  [Parameter(Mandatory = $true)][string]$Chart,
  [ValidateSet('data', 'img', 'all')][string]$Mode = 'data',
  [int]$Level = 0,                     # img 模式：1..4；all 模式忽略
  [double]$From = 0.0,
  [double]$To = 247.26,
  [int]$Fps = 60,
  [int]$ImgFps = 10,
  [string]$OutRoot = '',
  [int]$TimeoutPerPassSec = 5400,
  [switch]$KeepRaw
)

$ErrorActionPreference = 'Stop'
$root  = 'D:\HyperOrbit'
$cfg   = Join-Path $root 'tools\orbitprobe\cfg.txt'
$log   = Join-Path $root 'tools\orbitprobe\orbitprobe.log'
$probe = Join-Path $root 'tools\orbitprobe\OrbitProbe.dll'
$mods  = 'D:\Program Files (x86)\Steam\steamapps\common\A Dance of Fire and Ice\Mods\OrbitProbe\OrbitProbe.dll'
$game  = 'D:\Program Files (x86)\Steam\steamapps\common\A Dance of Fire and Ice'
$chartPath = if ([System.IO.Path]::IsPathRooted($Chart)) { $Chart } else { Join-Path $root $Chart }
if (-not (Test-Path -LiteralPath $chartPath)) { throw "谱面不存在：$chartPath" }
$outRoot = if ($OutRoot -ne '') { $OutRoot } else { Join-Path $root 'temp\offline' }
if (-not (Test-Path -LiteralPath $outRoot)) { New-Item -ItemType Directory -Path $outRoot -Force | Out-Null }

$cfgBackup = Get-Content -LiteralPath $cfg -Raw -ErrorAction SilentlyContinue

# 四档消融：档位越高保留越多。A=只轨道+相机（也是最省的一档）
# 关键：每档的差别只在这几个开关上，改一处就必须写清依据（见 docs\原版对齐台账.md）
$levels = @{
  1 = @('killbg=1', 'noplanet=1', 'nopart=1', 'killdeco=1', 'nobloom=1', 'killflash=1', 'nofilter=1')  # 干净底：只有砖+相机
  2 = @('killbg=1', 'noplanet=1')                                       # 加装饰
  3 = @('killbg=1', 'noplanet=1', 'nobloom=0')                          # 加屏效（bloom/flash 不抑制）
  4 = @()                                                               # 全开（滤镜也在）
}

function Write-Cfg([string[]]$extra) {
  $lines = @(
    "outdir=$script:curOut",
    "chart=$chartPath",
    'start=0',
    'shots=',
    'auto=1', 'nohud=1', 'format=raw', 'encode=none', 'exit=1',
    "rfps=$Fps",
    "rfrom=$($From.ToString('F6',[System.Globalization.CultureInfo]::InvariantCulture))",
    "rto=$($To.ToString('F6',[System.Globalization.CultureInfo]::InvariantCulture))"
  ) + $extra
  [System.IO.File]::WriteAllLines($cfg, $lines, (New-Object System.Text.UTF8Encoding($false)))
}

function Wait-Pass([string]$markerPath, [int]$timeoutSec) {
  $deadline = (Get-Date).AddSeconds($timeoutSec)
  while ((Get-Date) -lt $deadline) {
    Start-Sleep -Milliseconds 1500
    if (Test-Path -LiteralPath $markerPath) { return $true }
    if (-not (Get-Process -Name 'A Dance of Fire and Ice' -ErrorAction SilentlyContinue)) {
      # 进程已退出：done.txt 就是完成标记，再给 2 s 让文件落盘
      Start-Sleep -Seconds 2
      return (Test-Path -LiteralPath $markerPath)
    }
  }
  return $false
}

function Run-Pass([string]$name, [string[]]$extra) {
  $script:curOut = Join-Path $outRoot $name
  if (Test-Path -LiteralPath $script:curOut) { Remove-Item -LiteralPath $script:curOut -Recurse -Force }
  New-Item -ItemType Directory -Path $script:curOut -Force | Out-Null
  Write-Cfg $extra
  Get-Process -Name 'A Dance of Fire and Ice' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
  Start-Sleep -Seconds 2
  if (Test-Path -LiteralPath $log) { Remove-Item -LiteralPath $log -Force }
  Start-Process -FilePath (Join-Path $game 'A Dance of Fire and Ice.exe') -WorkingDirectory $game
  $t0 = Get-Date
  $ok = Wait-Pass (Join-Path $script:curOut 'done.txt') $TimeoutPerPassSec
  $sec = [int]((Get-Date) - $t0).TotalSeconds
  Get-Process -Name 'A Dance of Fire and Ice' -ErrorAction SilentlyContinue | Stop-Process -Force -ErrorAction SilentlyContinue
  if (-not $ok) { Write-Host "[FAIL] $name 在 $sec s 内没跑完（没有 done.txt）" -ForegroundColor Red; return $false }
  $raw = @(Get-ChildItem -LiteralPath $script:curOut -Filter 'r_*.raw' -ErrorAction SilentlyContinue)
  Write-Host ("[ok] {0}  {1} s  raw={2}" -f $name, $sec, $raw.Count) -ForegroundColor Green
  if ($raw.Count -gt 0 -and -not $KeepRaw) {
    & python (Join-Path $root 'tools\raw2png.py') --dir $script:curOut 2>&1 | Out-Host
    Get-ChildItem -LiteralPath $script:curOut -Filter 'r_*.raw' | Remove-Item -Force
  }
  return $true
}

try {
  Copy-Item -LiteralPath $probe -Destination $mods -Force

  if ($Mode -eq 'data' -or $Mode -eq 'all') {
    # 数据只跑一遍：数据与消融无关，档 4（全开）才有意义
    $ok = Run-Pass 'data_full' @('framedump=1', 'fddeco=6', 'fdtiles=24', 'sceneinv=1', 'nodisk=1')
    if (-not $ok) { throw 'data 档失败' }
  }

  if ($Mode -eq 'img' -or $Mode -eq 'all') {
    $list = if ($Level -gt 0) { @($Level) } else { @(1, 2, 3, 4) }
    foreach ($L in $list) {
      if ($L -lt 1 -or $L -gt 4) { throw "Level 只能是 1..4（收到 $L）" }
      $ok = Run-Pass ("img_L{0}" -f $L) $levels[$L]
      if (-not $ok) { throw "img 档 L$L 失败" }
    }
  }
}
finally {
  if ($null -ne $cfgBackup) { [System.IO.File]::WriteAllText($cfg, $cfgBackup, (New-Object System.Text.UTF8Encoding($false))) }
  Write-Host "产物目录：$outRoot"
}
