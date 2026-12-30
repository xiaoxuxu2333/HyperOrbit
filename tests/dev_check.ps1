# HyperOrbit 一键开发自检（构建 + 滤镜门禁 + PostCB + shader 同步 + 谱面守卫 + 注释指针 + 结构门禁 + 全系统回归 + --snap 烟测）
#   .\tests\dev_check.ps1            Fast -NoEmbed 快速自检
#   .\tests\dev_check.ps1 -Release   Release 完整嵌入包自检
#   .\tests\dev_check.ps1 -NoBuild   跳过编译直接复测
#   .\tests\dev_check.ps1 -Perf      追加帧时门禁（tests\perf_check.ps1，开真交换链 ~8 s，默认不跑）
#   .\tests\dev_check.ps1 -Perf -Stress  帧时门禁再加两个场景（1920x1080 / 300 砖绘制压力，约 +16 s）
param(
    [switch]$Release,
    [switch]$NoBuild,
    [switch]$Perf,
    [switch]$Stress,
    [switch]$FilterGate
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Push-Location $root
$t0 = Get-Date
try {
    if (-not $NoBuild) {
        if ($Release) {
            & '.\build.ps1'
        } else {
            & '.\build.ps1' -Fast -NoEmbed
        }
        if ($LASTEXITCODE -ne 0) { throw 'build failed' }
    }

    & '.\tests\fidelity_check.ps1'
    if ($LASTEXITCODE -ne 0) { throw 'fidelity_check failed' }

    # 6.533：PostConstants <-> post.hlsl cbuffer PostCB 静态校验（字段名/顺序/宽度/偏移/字节数）
    python tests\check_postcb.py
    if ($LASTEXITCODE -ne 0) { throw 'check_postcb failed' }

    # 2026-12-24：生成物同步守卫。build 会重生成 gen\，但 -NoBuild 时看不出来，--check 才判过期。
    python tools\embed_shaders.py --check
    if ($LASTEXITCODE -ne 0) { throw 'embed_shaders --check failed: src\shaders\gen\ 与 .hlsl 不同步' }

    # 2026-12-24：谱面守卫。charts/ 未被 git 跟踪，靠内容哈希清单兜住"手改 .adofai"。
    & '.\tests\check_charts.ps1'
    if ($LASTEXITCODE -ne 0) { throw 'check_charts failed: 已存在谱面被改动' }

    # 2026-12-24：注释指针闸门。注释里的台账编号/文档路径/文件行号/§章节必须是能落地的坐标，
    # 否则文档一归档、文件一拆分，读者就照着空指针找。（白名单 tests\comment_links_allow.txt，只许减不许增）
    python tests\comment_links_check.py
    if ($LASTEXITCODE -ne 0) { throw 'comment_links_check failed: 注释里有指向不存在对象的地方' }

    # 2026-12-27：全量结构门禁（include 可解析 / TU 登记 / 文件头 / 编码卫生 / 台账编号 /
    # 欠账登记 / shader include 图 / 事件 TU 三向一致 / systems 目录 / 门禁总表自洽，T01–T10）
    python tests\check_total.py
    if ($LASTEXITCODE -ne 0) { throw 'check_total failed: 结构上有一处对不上（见 docs\门禁总表.md）' }

    # 2026-12-26：全系统回归门禁（无硬上限静态扫描 + 9大系统单元测试 + 综合渲染确定性）
    if ($Release) {
        & '.\tests\run_sys_gates.ps1' -Release
    } else {
        & '.\tests\run_sys_gates.ps1'
    }
    if ($LASTEXITCODE -ne 0) { throw 'run_sys_gates failed' }

    # 6.677/6.679：帧时门禁（opt-in）。开真交换链 + 150 帧，约 8 s，还跟机器/驱动绑定，
    #   所以不进默认路径；判据与口径见 tests\perf_check.ps1 头注释（p50 + 尾部/卡顿 + GPU 逐趟 +
    #   CPU 稳态段 + 每帧结构计数器）。-Stress 再补 1080p 与 300 砖绘制压力两跑。
    if ($Perf) {
        $perfArgs = @{}
        if ($Release) { $perfArgs.Release = $true }
        if ($Stress) { $perfArgs.Stress = $true }
        & '.\tests\perf_check.ps1' @perfArgs
        if ($LASTEXITCODE -ne 0) { throw 'perf_check failed: 帧时/结构量回退（看超限项名字定位）' }
    }

    if ($FilterGate) {
        $fgArgs = @('tests\filter_gate.py')
        if ($Release) { $fgArgs += '--release' }
        python @fgArgs
        if ($LASTEXITCODE -ne 0) { throw 'filter_gate failed' }
    }

    $exe = if ($Release) { 'build\HyperOrbit.exe' } else { 'build\HyperOrbit_fast.exe' }
    if (-not (Test-Path $exe)) { throw "missing exe: $exe" }

    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    # 6.690：这一行原先钉死 charts\1_midspin.adofai —— 本地谱改名/挪目录后，整条自检卡在最后一步
    #   （帧时门禁全绿也没用）。改成候选表取第一个存在的：滤镜谱带 VHS 贴图预载，正好覆盖下面的 marker。
    $snapChart = @(
        'charts\filters\all_filters.adofai',
        'charts\ex4096\EX4096.adofai',
        'charts\Midspin\0deg.adofai',
        'temp\perf\perf_probe.adofai'
    ) | Where-Object { Test-Path (Join-Path 'D:\HyperOrbit' $_) } | Select-Object -First 1
    if (-not $snapChart) { throw 'snap 烟测找不到可用谱面（charts\filters\all_filters.adofai 等均不存在）' }
    $snapOut = & $exe --snap (Join-Path 'D:\HyperOrbit' $snapChart) 0.0 temp\smoke 2>&1
    $snapExit = $LASTEXITCODE
    $ErrorActionPreference = $prevEap
    if ($snapExit -ne 0) {
        $snapOut | ForEach-Object { Write-Host $_ }
        throw "snap failed (exit $snapExit, chart $snapChart)"
    }
    $text = ($snapOut | Out-String)
    $needles = @('Loaded 65/65 original ADOFAI sprites', 'Captured')
    # VHS 贴图只在谱里真带 SetFilter VHS 时才预载：换到不带 VHS 的兜底谱时这一条不该判
    if ($snapChart -match 'filters|ex4096') { $needles += 'VHS texture loaded' }
    foreach ($needle in $needles) {
        if ($text -notmatch [regex]::Escape($needle)) {
            $snapOut | ForEach-Object { Write-Host $_ }
            throw "snap output missing expected marker: $needle"
        }
    }

    $sec = ((Get-Date) - $t0).TotalSeconds
    Write-Host ("DEV_CHECK PASS ({0}, {1:N2}s)" -f (Split-Path -Leaf $exe), $sec) -ForegroundColor Green
} finally {
    Pop-Location
}
