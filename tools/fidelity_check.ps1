# 原版对齐闸门：代码里出现的 CameraFilterPack 滤镜必须先在台账登记
# 用法: & 'D:\HyperOrbit\tools\fidelity_check.ps1'   （退出码 1 = 有未登记项）
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$ledgerPath = Join-Path $root 'docs\原版对齐台账.md'
$srcDir = Join-Path $root 'src'

if (-not (Test-Path $ledgerPath)) {
    Write-Output "FAIL: 找不到台账 docs\原版对齐台账.md"
    exit 1
}
$ledger = Get-Content $ledgerPath -Raw

$used = Select-String -Path (Join-Path $srcDir '*.cpp'), (Join-Path $srcDir '*.h') -Pattern 'CameraFilterPack_[A-Za-z0-9_]+' -AllMatches |
    ForEach-Object { $_.Matches.Value } | Sort-Object -Unique

$missing = @()
foreach ($name in $used) {
    if ($ledger -notmatch [regex]::Escape($name)) { $missing += $name }
}

# provenance 统计：复刻常量应带 // SRC:，近似应带 // APPROX:
$src = Select-String -Path (Join-Path $srcDir '*.cpp'), (Join-Path $srcDir '*.h') -Pattern '// SRC:|// APPROX:' -AllMatches |
    ForEach-Object { $_.Matches } | ForEach-Object { $_.Value }
$srcCount = ($src | Where-Object { $_ -eq '// SRC:' }).Count
$approxCount = ($src | Where-Object { $_ -eq '// APPROX:' }).Count

Write-Output ("代码里出现的滤镜: " + ($used -join ', '))
Write-Output ("台账 SRC 标记: $srcCount 处, APPROX 标记: $approxCount 处")

if ($missing.Count -gt 0) {
    Write-Output ("FAIL: 以下滤镜没有在 docs\原版对齐台账.md 登记: " + ($missing -join ', '))
    exit 1
}
Write-Output 'OK: 滤镜全部已登记'
exit 0
