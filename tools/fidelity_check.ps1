<#
原版对齐闸门：代码里出现的 CameraFilterPack 滤镜必须先在台账登记。

  用法: & 'D:\HyperOrbit\tools\fidelity_check.ps1'            # 严格（默认）：未登记即 exit 1
        & 'D:\HyperOrbit\tools\fidelity_check.ps1' -NoStrict   # 只报告，不失败
        & 'D:\HyperOrbit\tools\fidelity_check.ps1' -List       # 额外打印扫描到的文件

  扫描范围: src 下递归的 *.cpp / *.h / *.inl / *.hlsl，排除 src\shaders\gen\ 与 src\shaders\gen_filters\
            （gen\ 是 .hlsl 的逐字节复制品；gen_filters\ 是 tools\asm2hlsl.py 的自动导出物，
            扫它只会把"证据可读化"当成"已实现滤镜"重复报）
  资源名排除: CameraFilterPack_*_1024x1024 这类贴图资源名不是滤镜，不计入
  白名单: tools\fidelity_allow.txt —— 历史欠账，只许减不许增

历史（2026-12-24）：此前只扫 src\*.cpp + src\*.h（非递归），漏掉 renderer_parts\*.inl
与 shaders\post.hlsl 共 30 支，其中 24 支从未登记却一直报 OK。
#>
[CmdletBinding()]
param(
    [switch]$NoStrict,
    [switch]$List
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$ledgerPath = Join-Path $root 'docs\原版对齐台账.md'
$srcDir = Join-Path $root 'src'
$allowPath = Join-Path $PSScriptRoot 'fidelity_allow.txt'

if (-not (Test-Path $ledgerPath)) {
    Write-Output "FAIL: 找不到台账 docs\原版对齐台账.md"
    exit 1
}
$ledger = Get-Content $ledgerPath -Raw

$files = @(Get-ChildItem -Path $srcDir -Recurse -File -Include *.cpp, *.h, *.inl, *.hlsl |
    Where-Object { $_.FullName -notmatch '\\gen\\' -and $_.FullName -notmatch '\\gen_filters\\' })
if ($files.Count -eq 0) {
    Write-Output "FAIL: 在 $srcDir 下没扫到任何源文件（路径或过滤条件错了）"
    exit 1
}

$used = Select-String -Path $files.FullName -Pattern 'CameraFilterPack_[A-Za-z0-9_]+' -AllMatches |
    ForEach-Object { $_.Matches.Value } |
    Where-Object { $_ -notmatch '_\d+x\d+$' } |
    Sort-Object -Unique

# provenance 统计：复刻常量应带 // SRC:，近似应带 // APPROX:
$marks = Select-String -Path $files.FullName -Pattern '// SRC:|// APPROX:' -AllMatches |
    ForEach-Object { $_.Matches } | ForEach-Object { $_.Value }
$srcCount = @($marks | Where-Object { $_ -eq '// SRC:' }).Count
$approxCount = @($marks | Where-Object { $_ -eq '// APPROX:' }).Count

$allow = @()
if (Test-Path $allowPath) {
    $allow = @(Get-Content $allowPath |
        Where-Object { $_ -match '^CameraFilterPack_' } |
        ForEach-Object { $_.Trim() })
}

$unregistered = @($used | Where-Object { $ledger -notmatch [regex]::Escape($_) })
$missing = @($unregistered | Where-Object { $allow -notcontains $_ })
$stale = @($allow | Where-Object { $used -notcontains $_ })

Write-Output ("扫描文件: {0} 个（src 递归 cpp/h/inl/hlsl，排除 gen\ 与 gen_filters\）" -f $files.Count)
Write-Output ("代码里出现的滤镜: {0} 支" -f @($used).Count)
Write-Output ("台账 SRC 标记: {0} 处, APPROX 标记: {1} 处" -f $srcCount, $approxCount)
Write-Output ("白名单放行: {0} 支（台账未登记但已知欠账）" -f $allow.Count)

if ($List) {
    $files | ForEach-Object { Write-Output ("  扫: " + $_.FullName.Replace($root + '\', '')) }
}

if ($stale.Count -gt 0) {
    Write-Output ("提示: 白名单里有 {0} 支已不在源码里（或已补进台账），可以删掉：" -f $stale.Count)
    $stale | ForEach-Object { Write-Output ("  - " + $_) }
}

if ($missing.Count -gt 0) {
    $head = if ($NoStrict) { 'WARN' } else { 'FAIL' }
    Write-Output ("{0}: 以下滤镜没有在 docs\原版对齐台账.md 登记，也不在白名单: {1}" -f $head, ($missing -join ', '))
    if ($NoStrict) {
        Write-Output '（-NoStrict 模式：仅报告，不判失败）'
        exit 0
    }
    exit 1
}

Write-Output 'OK: 滤镜全部已登记或已列入白名单'
exit 0
