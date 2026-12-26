<#
谱面守卫：已存在的 .adofai 不许改；新增谱面不受限。

为什么用哈希清单而不是 git：charts/ 在 .gitignore 里（0 个文件被跟踪），
git 对谱面改动完全看不见，git-based 守卫会永远 PASS，属于假门禁。

  用法: & 'D:\HyperOrbit\tools\check_charts.ps1'          # 校验：改动已存在谱面 → exit 1
        & 'D:\HyperOrbit\tools\check_charts.ps1' -Freeze   # 重建基线清单（明确要接纳新谱/重冻时）
        & 'D:\HyperOrbit\tools\check_charts.ps1' -List     # 额外打印全部条目

  清单: tools\charts_manifest.txt（被 git 跟踪，被篡改在 git diff 里看得见）
  判据: 已登记谱面哈希变了 → FAIL；谱面消失 → 提示（不算失败）；新谱 → 提示（不算失败）
  例外: `backup.adofai` 不进守卫 —— 它是原版关卡编辑器的自动备份产物，每次保存都会重写，
        不作为谱面素材使用（用户口径）。守它只会恒红。
#>
[CmdletBinding()]
param(
    [switch]$Freeze,
    [switch]$List
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$chartsDir = Join-Path $root 'charts'
$manifestPath = Join-Path $PSScriptRoot 'charts_manifest.txt'

if (-not (Test-Path $chartsDir)) {
    Write-Output "FAIL: 找不到谱面目录 $chartsDir"
    exit 1
}

$files = @(Get-ChildItem -Path $chartsDir -Recurse -File -Filter *.adofai |
    Where-Object { $_.Name -ne 'backup.adofai' } |
    Sort-Object FullName)
$now = @{}
foreach ($f in $files) {
    $rel = $f.FullName.Substring($root.Length + 1)
    $now[$rel] = (Get-FileHash -LiteralPath $f.FullName -Algorithm SHA256).Hash
}

if ($Freeze) {
    $lines = @('# .adofai 内容哈希基线（tools\check_charts.ps1 -Freeze 生成，勿手改）',
               ('# 生成时间: {0:yyyy-MM-dd HH:mm:ss}  条目: {1}' -f (Get-Date), $now.Count))
    foreach ($k in ($now.Keys | Sort-Object)) { $lines += ('{0}  {1}' -f $now[$k], $k) }
    $lines | Set-Content -LiteralPath $manifestPath -Encoding UTF8
    Write-Output ("FREEZE: 已写入 {0} 条 → {1}" -f $now.Count, 'tools\charts_manifest.txt')
    exit 0
}

if (-not (Test-Path $manifestPath)) {
    Write-Output 'FAIL: 缺少 tools\charts_manifest.txt，先跑一次 -Freeze 建立基线'
    exit 1
}

$old = @{}
foreach ($line in (Get-Content -LiteralPath $manifestPath)) {
    if ($line -match '^\s*#' -or $line.Trim().Length -lt 66) { continue }
    $hash = $line.Substring(0, 64)
    $rel = $line.Substring(64).Trim()
    if ($rel) { $old[$rel] = $hash }
}

$modified = @(); $deleted = @(); $added = @()
foreach ($k in $old.Keys) {
    if (-not $now.ContainsKey($k)) { $deleted += $k }
    elseif ($now[$k] -ne $old[$k]) { $modified += $k }
}
foreach ($k in $now.Keys) { if (-not $old.ContainsKey($k)) { $added += $k } }

Write-Output ("清单条目: {0} / 当前谱面: {1} / 新增: {2}" -f $old.Count, $now.Count, $added.Count)

if ($List) { ($now.Keys | Sort-Object) | ForEach-Object { Write-Output ("  " + $_) } }

if ($added.Count -gt 0) {
    $added | ForEach-Object { Write-Output ("  新增谱面（允许）: " + $_) }
}
if ($deleted.Count -gt 0) {
    Write-Output ("提示: {0} 张已登记谱面不见了（不算失败，确认是有意删除）:" -f $deleted.Count)
    $deleted | ForEach-Object { Write-Output ("  - " + $_) }
}
if ($modified.Count -gt 0) {
    Write-Output ("FAIL: 以下已存在谱面被改动（.adofai 一律不许改）:")
    $modified | ForEach-Object { Write-Output ("  ! " + $_) }
    Write-Output '  若确实需要改谱面：说明理由，再跑 -Freeze 重冻基线。'
    exit 1
}

Write-Output 'OK: 已登记谱面均未改动'
exit 0
