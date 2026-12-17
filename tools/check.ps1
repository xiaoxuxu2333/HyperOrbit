<#
.SYNOPSIS
    HyperOrbit 分层一键回归：对冻结基线出 Δ 与 PASS/FAIL，非零退出码。

.DESCRIPTION
    目标是把「改完 → 知道有没有回退」自动化。三层预设（quick / mid / full）都对着
    temp\baselines\frozen\<Tag>\<CHART>\t<t>\snap_0.ppm 做逐字节比对。

    渲染口径（缺一不可，脚本强制设定）：
        HYPERORBIT_W=1920  HYPERORBIT_H=1080  HYPERORBIT_RNOHUD=1
        HYPERORBIT_NOANIM=1  HYPERORBIT_NOPOPUP=1  user_zoom=1.0（不设 ZOOM）
        assets 根 = D:\HyperOrbit\assets（由 exe 位置 build\HyperOrbit.exe 决定，跑前断言）
        出图后校验 PPM 头真实分辨率必须 1920x1080，不符立即中止。

    判据：
        · 冻结基线是同一 exe 的自身快照，因此基线 MAE = 0，正常帧必须零差：
          max_diff=0 且 diff_bytes=0 → PASS(zero)
        · 基线是 MAE 型（带原版参照）时，走容差分支：Δ ≤ 0.05 且 cur_mae ≤ base_mae*1.01
        · 基线里没有这一帧 → observational：只报数，不判 FAIL（用于 full 的全表扫描）
        · 任何 FAIL → 退出码 1；全部 PASS → 0；前置条件不满足 → 2

    ⚠ 为什么「每帧独立进程」而不是一次进程跑整条 CSV（实测结论，2026-12-15）：
        --snap 支持一次传多帧，但同一进程里第 2 帧及以后是从上一帧的 cur_ns 续跑的，
        像素与「该帧单独起进程」并不一致（实测 SUPERMIX t=88 差 12684 B / max_diff 25、
        t=268 差 2895 B / max_diff 96、CIFORANCE t=110 差 180487 B / max_diff 9，均确定性可复现）。
        而冻结基线与 verify4 都是「一帧一进程」口径，单帧跑才 0 差。
        多帧省下的只是每帧约 0.4–2 s（进程启动 5–8 s 才是大头），却会污染判据 → 不用。
        本脚本因此固定 -Jobs 1（同一 GPU 并行互相干扰），一帧一进程串行。

.PARAMETER Chart
    SUPERMIX | CIFORANCE | EX4096 | HOLD | TWIRL | BEAT10S | BURN。只跑这一张谱（配合 -Frames）。
    不加 -Chart 时按 -Set 预设跑多张谱。

.PARAMETER Set
    quick（默认）| mid | full，见下面预设表。用 -Frames 可覆盖。

.PARAMETER Frames
    覆盖预设帧集，例如 -Chart SUPERMIX -Frames "3,88,268"。

.PARAMETER NoBuild
    跳过 .\build.ps1，直接用现有 Release 产物。

.PARAMETER Json
    只输出 JSON lines（给脚本/模型用），不打印人读表格与进度条。

.PARAMETER Freeze
    基线冻结子命令：把当前 Release 产物渲出的整表帧固化成新基线 + manifest.json。

.PARAMETER Tag
    -Freeze 的新基线标签，格式 yyyy-MM-dd_x，例如 2026-12-15_r1。

.PARAMETER Jobs
    固定 1。传其它值直接报错（禁止并行）。

.PARAMETER BaselineTag
    指定要比对的基线标签；默认读 temp\baselines\frozen\CURRENT.json 的 current。

.PARAMETER NoPrune
    -Freeze 成功后不删除「上一版之外」的旧基线（默认按规则永久删除更老的）。

.EXAMPLE
    .\tools\check.ps1                      # quick，先构建再判
    .\tools\check.ps1 -Set mid -NoBuild     # 改完代码用现成 exe 跑 mid
    .\tools\check.ps1 -Set full -Json       # 给脚本读的 full 全表
    .\tools\check.ps1 -Chart SUPERMIX -Frames "3,88" -NoBuild
    .\tools\check.ps1 -Freeze -Tag 2026-12-15_r1

.NOTES
    预设帧集（只用已冻结过的帧，不凭空扩）：
        quick  SUPERMIX 3,88,268 + CIFORANCE 28                        （4 帧 / 4 进程）
        mid    quick + SUPERMIX 33,198,234 + CIFORANCE 110 + BURN 9 帧 （17 帧 / 17 进程）
        full   SUPERMIX 24 帧 + CIFORANCE 28,110 + BURN 24 帧           （50 帧 / 50 进程）
    中间目录 temp\runs\<时间戳>\，结束永久删除并 Test-Path 复核 False；绝不写 frozen。
    运行日志覆盖写 temp\check.log（含每帧 Δ 与耗时，方便跨天对比效率）。
#>
[CmdletBinding()]
param(
    [string]$Chart,
    [ValidateSet('quick', 'mid', 'full')][string]$Set = 'quick',
    [string]$Frames,
    [switch]$NoBuild,
    [switch]$Json,
    [switch]$Freeze,
    [string]$Tag,
    [int]$Jobs = 1,
    [string]$BaselineTag,
    [switch]$NoPrune
)

$ErrorActionPreference = 'Stop'
$Version = 'check.ps1 v1.0 (2026-12-15)'
$Root = Split-Path $PSScriptRoot -Parent
$ExeRel = 'build\HyperOrbit.exe'
$Exe = Join-Path $Root $ExeRel
$AssetsRoot = Join-Path $Root 'assets'
$FrozenRoot = Join-Path $Root 'temp\baselines\frozen'
$PointerFile = Join-Path $FrozenRoot 'CURRENT.json'
$LogPath = Join-Path $Root 'temp\check.log'
$BaseCmp = Join-Path $Root 'tools\analysis\base_cmp.py'
$Verify4 = Join-Path $Root 'tools\verify4.ps1'

# ---------------------------------------------------------------- 谱表 / 帧集
$ChartMap = [ordered]@{
    SUPERMIX  = Join-Path $Root 'charts\메인\(SUPERMIX) Camellia - Hello (BPM) SUPERMIX.adofai'
    CIFORANCE = Join-Path $Root 'charts\Ciforance MEGAMIX 2 - 福瑞老吴FurryWU & 西福 (Ciforance)\Ciforance MEGAMIX II.adofai'
    EX4096    = Join-Path $Root 'charts\ex4096\EX4096.adofai'
    HOLD      = Join-Path $Root 'charts\hold.adofai'
    TWIRL     = Join-Path $Root 'charts\twirl.adofai'
    BEAT10S   = Join-Path $Root 'charts\Test10s\beat10s.adofai'
    BURN      = Join-Path $Root 'charts\NceS - Burn [Featured ver.]\main.adofai'
}

$SmFull = @('3', '16', '33', '44', '56', '68', '78', '88', '94', '106', '118', '126',
            '136', '146', '158', '174', '186', '198', '210', '222', '234', '246', '256', '268')
$SmQuick = @('3', '88', '268')
$SmMid = @('3', '33', '88', '198', '234', '268')
$CfQuick = @('28')
$CfMid = @('28', '110')
$CfFull = @('28', '110')
# BURN：只进 mid/full，quick 仍只跑 SUPERMIX + CIFORANCE。
# mid 取覆盖前后段与最差帧的 9 帧；full 取完整 24 帧（t130 已替代结束屏 t134）。
$BurnMid = @('3', '14', '26', '38', '52', '74', '110', '122', '130')
$BurnFull = @('3', '5', '7', '9', '11', '14', '26', '38', '50', '52', '56', '60',
              '62', '64', '74', '86', '98', '110', '112', '115', '118', '121', '122', '130')

$Presets = [ordered]@{
    quick = [ordered]@{ SUPERMIX = $SmQuick; CIFORANCE = $CfQuick }
    mid   = [ordered]@{ SUPERMIX = $SmMid;   CIFORANCE = $CfMid;   BURN = $BurnMid }
    full  = [ordered]@{ SUPERMIX = $SmFull;  CIFORANCE = $CfFull;  BURN = $BurnFull }
}

# ---------------------------------------------------------------- 环境变量账本
$OwnedVars = @('HYPERORBIT_W', 'HYPERORBIT_H', 'HYPERORBIT_RNOHUD', 'HYPERORBIT_NOANIM', 'HYPERORBIT_NOPOPUP')
$ClearedVars = @('HYPERORBIT_PAR', 'HYPERORBIT_ZOOM', 'HYPERORBIT_FIT', 'HYPERORBIT_HUD',
                 'HYPERORBIT_RSTART', 'HYPERORBIT_ORTHO', 'HYPERORBIT_SNAPHUD')

$script:LogLines = New-Object System.Collections.Generic.List[string]
$script:Timings = [ordered]@{ build = 0.0; snap = 0.0; verify4 = 0.0; frames = 0 }

function Write-Log([string]$line) {
    $script:LogLines.Add($line)
    if (-not $Json) { Write-Host $line }
}

function Write-Event([hashtable]$obj) {
    if ($Json) { Write-Host ($obj | ConvertTo-Json -Compress -Depth 6) }
}

function Show-Bar([int]$i, [int]$n, [string]$msg) {
    if ($Json) { return }
    $w = 20
    $fill = [int][math]::Round($w * $i / [math]::Max(1, $n))
    $bar = ('#' * $fill) + ('-' * ($w - $fill))
    $pct = [int](100 * $i / [math]::Max(1, $n))
    Write-Host ("  [{0}] {1,3}%  {2}/{3}  {4}" -f $bar, $pct, $i, $n, $msg)
}

function Get-PpmHeader([string]$path) {
    $fs = [IO.File]::OpenRead($path)
    try {
        $buf = New-Object byte[] 64
        $n = $fs.Read($buf, 0, 64)
        $txt = [Text.Encoding]::ASCII.GetString($buf, 0, $n)
        $m = [regex]::Match($txt, '^P6\s+(\d+)\s+(\d+)\s+(\d+)')
        if (-not $m.Success) { throw "PPM 头无法解析: $path" }
        return [pscustomobject]@{ w = [int]$m.Groups[1].Value; h = [int]$m.Groups[2].Value; max = [int]$m.Groups[3].Value }
    } finally { $fs.Dispose() }
}

function Backup-Env {
    $script:EnvBackup = @{}
    foreach ($k in ($OwnedVars + $ClearedVars)) {
        $script:EnvBackup[$k] = [Environment]::GetEnvironmentVariable($k)
    }
}

function Set-SnapEnv {
    $env:HYPERORBIT_W = '1920'
    $env:HYPERORBIT_H = '1080'
    $env:HYPERORBIT_RNOHUD = '1'
    $env:HYPERORBIT_NOANIM = '1'
    $env:HYPERORBIT_NOPOPUP = '1'
    foreach ($k in $ClearedVars) { Remove-Item "Env:$k" -ErrorAction SilentlyContinue }
}

function Clear-SnapEnv {
    foreach ($k in ($OwnedVars + $ClearedVars)) { Remove-Item "Env:$k" -ErrorAction SilentlyContinue }
}

function Restore-Env {
    foreach ($k in $script:EnvBackup.Keys) {
        $v = $script:EnvBackup[$k]
        if ([string]::IsNullOrEmpty($v)) { Remove-Item "Env:$k" -ErrorAction SilentlyContinue }
        else { Set-Item "Env:$k" $v }
    }
}

function Get-ExternalSwitches {
    $known = $OwnedVars + $ClearedVars
    $out = @()
    foreach ($e in (Get-ChildItem Env: | Where-Object { $_.Name -like 'HYPERORBIT_*' })) {
        if ($known -notcontains $e.Name) { $out += "$($e.Name)=$($e.Value)" }
    }
    return $out | Sort-Object
}

function Invoke-Snap([string]$chartName, [string]$frame, [string]$outDir) {
    New-Item -ItemType Directory -Force -Path $outDir | Out-Null
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $raw = & $Exe '--snap' $ChartMap[$chartName] $frame $outDir 2>&1
    $sw.Stop()
    $rc = $LASTEXITCODE
    $ppm = Join-Path $outDir 'snap_0.ppm'
    if ($rc -ne 0) { throw "snap 退出码 $rc（$chartName t=$frame）`n$($raw -join "`n")" }
    if (-not (Test-Path -LiteralPath $ppm)) { throw "没有产出 snap_0.ppm（$chartName t=$frame）`n$($raw -join "`n")" }
    $hdr = Get-PpmHeader $ppm
    if ($hdr.w -ne 1920 -or $hdr.h -ne 1080) {
        throw "分辨率不符：$($hdr.w)x$($hdr.h)（要求 1920x1080，$chartName t=$frame）—— 检查 HYPERORBIT_W/H 是否被外部覆盖"
    }
    return [pscustomobject]@{ ppm = $ppm; sec = $sw.Elapsed.TotalSeconds; header = "$($hdr.w)x$($hdr.h)" }
}

function Invoke-Compare([string]$chartName, [object[]]$pairs, [string]$baselineTag, [string]$auxDir) {
    $baseChart = Join-Path (Join-Path $FrozenRoot $baselineTag) $chartName
    $pf = Join-Path $auxDir ("pairs_$chartName.json")
    ($pairs | ConvertTo-Json -Depth 4 -AsArray) | Set-Content -LiteralPath $pf -Encoding UTF8
    $raw = & python $BaseCmp $baseChart '--pairs' $pf '--json' 2>&1
    if ($LASTEXITCODE -ne 0) { throw ("base_cmp.py 失败（$chartName）`n" + ($raw -join "`n")) }
    return ($raw | Out-String | ConvertFrom-Json)
}

function Get-Verdict($row, [bool]$hasBaseline) {
    if ($row.missing_base -or $row.missing_cur -or $row.shape_mismatch) {
        if ($row.missing_base) { return 'OBSERVATIONAL' }
        return 'FAIL'
    }
    if (-not $hasBaseline) { return 'OBSERVATIONAL' }
    if ([int]$row.max_diff -eq 0 -and [int]$row.diff_bytes -eq 0) { return 'PASS' }
    if ([double]$row.base_mae -gt 0) {
        if ([double]$row.delta -le 0.05 -and [double]$row.cur_mae -le ([double]$row.base_mae * 1.01)) { return 'PASS' }
    }
    return 'FAIL'
}

function Format-T($t) {
    $s = ([string]$t).Trim()
    if ($s -match '^\d+\.0+$') { return $s.Split('.')[0] }
    return $s
}

# ---------------------------------------------------------------- 前置检查
$preErr = $null
try {
    if ($Jobs -ne 1) { throw "-Jobs 只允许 1（同一 GPU 并行跑多个 snap 会互相干扰；拒绝 $Jobs）" }
    if ($Freeze -and -not $Tag) { throw '-Freeze 必须配 -Tag <yyyy-MM-dd_x>' }
    if ($Tag -and -not $Freeze) { throw '-Tag 只用于 -Freeze；普通回归用 -BaselineTag 指定要比的基线' }
    if ($Freeze -and $Tag -notmatch '^\d{4}-\d{2}-\d{2}_[A-Za-z0-9]+$') { throw "-Tag 格式必须是 yyyy-MM-dd_x，例如 2026-12-15_r1（收到 '$Tag'）" }
    if ($Frames -and -not $Chart) { throw '-Frames 必须配 -Chart' }
    if ($Frames -and $Chart -and -not $ChartMap.Contains($Chart)) { throw "未知谱名 '$Chart'；可用：$($ChartMap.Keys -join ' / ')" }
    if (-not (Test-Path -LiteralPath $AssetsRoot)) { throw "assets 根不存在：$AssetsRoot" }
    if (-not (Test-Path -LiteralPath $BaseCmp)) { throw "缺少比对脚本：$BaseCmp" }
} catch { $preErr = $_.Exception.Message }
if ($preErr) {
    if ($Json) { [ordered]@{ event = 'error'; stage = 'precondition'; message = $preErr } | ConvertTo-Json -Compress | Write-Host }
    else { Write-Host "[error] $preErr" }
    exit 2
}

if ($Freeze -and -not $Frames -and $Set -ne 'full') {
    Write-Log ("[freeze] 冻结强制用 full 帧集（收到 -Set={0}）" -f $Set)
    $Set = 'full'
}
Backup-Env
$runsDir = Join-Path $Root ("temp\runs\" + (Get-Date -Format 'yyyyMMdd_HHmmss'))
$exitCode = 0
$failFrames = @()

try {
    # ---- 构建
    $buildSec = 0.0
    if ($NoBuild) {
        Write-Log ("[build] 跳过（-NoBuild），使用现成产物 $ExeRel")
    } else {
        $swBuild = [Diagnostics.Stopwatch]::StartNew()
        $braw = & (Join-Path $Root 'build.ps1') 2>&1
        $swBuild.Stop()
        $buildSec = $swBuild.Elapsed.TotalSeconds
        if ($LASTEXITCODE -ne 0) { throw "build.ps1 失败（退出码 $LASTEXITCODE）`n$($braw -join "`n")" }
        Write-Log ("[build] Release OK  {0:N1} s" -f $buildSec)
    }
    $script:Timings.build = $buildSec
    Write-Event @{ event = 'build'; sec = [math]::Round($buildSec, 2); skipped = [bool]$NoBuild }

    # ---- exe 身份断言（禁止 -Fast 产物判像素）
    if (-not (Test-Path -LiteralPath $Exe)) { throw "Release 产物不存在：$Exe（先跑 .\build.ps1）" }
    $exeItem = Get-Item -LiteralPath $Exe
    if ($exeItem.Name -ne 'HyperOrbit.exe') { throw "exe 名字不对：$($exeItem.Name)（必须是 build\HyperOrbit.exe）" }
    if ($exeItem.Length -lt 2500000) {
        throw ("exe 只有 {0:N0} B，看起来是 -Fast 产物（Release LTO 约 3.06 MB / Fast 约 1.51 MB）。禁止用 -Fast 判像素，先跑 .\build.ps1" -f $exeItem.Length)
    }
    $fastExe = Join-Path $Root 'build\HyperOrbit_fast.exe'
    if (Test-Path -LiteralPath $fastExe) {
        $fastItem = Get-Item -LiteralPath $fastExe
        if ($fastItem.LastWriteTime -gt $exeItem.LastWriteTime) {
            Write-Log ("[warn] build\HyperOrbit_fast.exe 比 Release 新（{0}），本次仍只用 Release" -f $fastItem.LastWriteTime.ToString('HH:mm:ss'))
        }
    }
    $exeSha = (Get-FileHash -LiteralPath $Exe -Algorithm SHA256).Hash

    # ---- 基线标签
    if (-not $BaselineTag) {
        if (Test-Path -LiteralPath $PointerFile) {
            $ptr = Get-Content -LiteralPath $PointerFile -Raw | ConvertFrom-Json
            $BaselineTag = $ptr.current
        }
    }
    if (-not $BaselineTag) {
        $cands = Get-ChildItem -LiteralPath $FrozenRoot -Directory -ErrorAction SilentlyContinue |
                 Where-Object { $_.Name -match '^\d{4}-\d{2}-\d{2}' } | Sort-Object Name
        if (-not $cands) { throw "没有可用基线目录（$FrozenRoot）；先用 -Freeze -Tag <yyyy-MM-dd_x> 冻结一版" }
        $BaselineTag = $cands[-1].Name
    }
    $baseRoot = Join-Path $FrozenRoot $BaselineTag
    if (-not (Test-Path -LiteralPath $baseRoot)) { throw "基线目录不存在：$baseRoot" }

    # ---- 口径 + 外部注入开关（负向测试靠这一行辨认是环境被改，不是代码回退）
    Set-SnapEnv
    $assetCount = (Get-ChildItem -LiteralPath $AssetsRoot -Recurse -File | Measure-Object).Count
    $extern = Get-ExternalSwitches
    Write-Log ""
    Write-Log ("[{0}] {1}" -f $Version, $(if ($Freeze) { 'FREEZE' } else { "SET=$Set" }))
    Write-Log ("  基线 {0}  {1}" -f $BaselineTag, $baseRoot)
    Write-Log ("  exe  {0}  {1:N0} B  SHA256 {2}" -f $ExeRel, $exeItem.Length, $exeSha.Substring(0, 16) + '…')
    Write-Log ("  口径 W=1920 H=1080 RNOHUD=1 NOANIM=1 NOPOPUP=1 user_zoom=1.0 | assets {0} 文件" -f $assetCount)
    if ($extern.Count -gt 0) { Write-Log ("  外部注入开关：{0}" -f ($extern -join '  ')) }
    else { Write-Log "  外部注入开关：无（纯默认口径）" }
    Write-Log ""

    New-Item -ItemType Directory -Force -Path $runsDir | Out-Null

    # ---- 运行计划
    $plan = [ordered]@{}
    if ($Frames) {
        $plan[$Chart] = @($Frames.Split(',') | ForEach-Object { Format-T $_ } | Where-Object { $_ -ne '' })
    } elseif ($Chart) {
        if (-not $Presets[$Set].Contains($Chart)) {
            throw ("预设 $Set 不含谱 $Chart；可用 -Chart $($Presets[$Set].Keys -join ' / ') -Frames ""<t1,t2,...>""")
        }
        $plan[$Chart] = $Presets[$Set][$Chart]
    } else {
        foreach ($k in $Presets[$Set].Keys) { $plan[$k] = $Presets[$Set][$k] }
    }
    $totalFrames = 0
    foreach ($k in $plan.Keys) { $totalFrames += $plan[$k].Count }
    $frameDesc = ($plan.Keys | ForEach-Object { "$_[$($plan[$_] -join ',')]" }) -join ' + '
    Write-Log ("  帧集 {0} 帧：{1}" -f $totalFrames, $frameDesc)

    # ---- 渲染（一帧一进程）
    $results = New-Object System.Collections.Generic.List[object]
    $i = 0
    $outDirs = @{}
    foreach ($cn in $plan.Keys) {
        foreach ($t in $plan[$cn]) {
            $i++
            $outDir = Join-Path $runsDir ("{0}_t{1}" -f $cn, $t)
            $snap = Invoke-Snap $cn $t $outDir
            $outDirs["$cn|$t"] = $snap.ppm
            $script:Timings.frames++
            $script:Timings.snap += $snap.sec
            $results.Add([pscustomobject]@{ chart = $cn; t = $t; ppm = $snap.ppm; sec = $snap.sec; hdr = $snap.header })
            Show-Bar $i $totalFrames ("{0} t={1}  {2}  {3:N1}s" -f $cn, $t, $snap.header, $snap.sec)
            Write-Event @{ event = 'snap'; chart = $cn; t = $t; sec = [math]::Round($snap.sec, 2); px = $snap.header }
        }
    }

    # ---- 比对
    $allRows = @{}
    foreach ($cn in $plan.Keys) {
        $pairs = @()
        $idx = 0
        foreach ($t in $plan[$cn]) {
            $pairs += [ordered]@{ idx = $idx; t = $t; ppm = $outDirs["$cn|$t"] }
            $idx++
        }
        $allRows[$cn] = Invoke-Compare $cn $pairs $BaselineTag $runsDir
    }

    # ---- 判定（-Freeze 模式下基线 = 上一版，比对结果同时做「full 必须 PASS」的闸门）
    $pass = 0; $fail = 0; $obs = 0; $zero = 0
    $rowsOut = New-Object System.Collections.Generic.List[object]
    foreach ($cn in $plan.Keys) {
        $rows = $allRows[$cn]
        foreach ($r in $rows) {
            $hasBase = -not ($r.missing_base)
            $verdict = Get-Verdict $r $hasBase
            if ($verdict -eq 'PASS' -and [int]$r.max_diff -eq 0) { $zero++ }
            switch ($verdict) {
                'PASS' { $pass++ }
                'FAIL' { $fail++; $failFrames += ("{0} t={1}" -f $cn, $r.t) }
                'OBSERVATIONAL' { $obs++ }
            }
            $rowsOut.Add([pscustomobject]@{
                chart = $cn; t = $r.t; base_mae = $r.base_mae; cur_mae = $r.cur_mae; delta = $r.delta
                max_diff = $r.max_diff; diff_bytes = $r.diff_bytes; mean_shift = $r.mean_shift
                verdict = $verdict; note = $(if ($r.shape_mismatch) { $r.shape_mismatch } elseif ($r.missing_base) { '基线无此帧' } else { '' })
            })
        }
    }

    # ---- 人读表格
    Write-Log ""
    Write-Log ("{0,-12} {1,6} {2,9} {3,9} {4,9} {5,9} {6,11}  {7}" -f '帧', 't', '基线MAE', '当前MAE', 'Δ', 'max_diff', 'diff_bytes', '判定')
    foreach ($r in $rowsOut) {
        if ($r.note) {
            Write-Log ("{0,-12} {1,6} {2,9} {3,9} {4,9} {5,9} {6,11}  {7}" -f `
                $r.chart, $r.t, '-', '-', '-', '-', '-', 'OBSERVATIONAL（' + $r.note + '）')
            Write-Event @{ event = 'frame'; chart = $r.chart; t = $r.t; verdict = 'OBSERVATIONAL'; note = $r.note }
            continue
        }
        Write-Log ("{0,-12} {1,6} {2,9:N4} {3,9:N4} {4,9:N4} {5,9} {6,11}  {7}" -f `
            $r.chart, $r.t, [double]$r.base_mae, [double]$r.cur_mae, [double]$r.delta, $r.max_diff, $r.diff_bytes,
            $(switch ($r.verdict) { 'PASS' { if ([int]$r.max_diff -eq 0) { 'PASS(zero)' } else { 'PASS(Δ)' } } 'FAIL' { 'FAIL' } default { 'OBSERVATIONAL' } }))
        Write-Event @{ event = 'frame'; chart = $r.chart; t = $r.t; delta = [math]::Round([double]$r.delta, 4)
            max_diff = $r.max_diff; diff_bytes = $r.diff_bytes; verdict = $r.verdict }
    }

    # ---- 汇总
    $avg = if ($script:Timings.frames -gt 0) { $script:Timings.snap / $script:Timings.frames } else { 0 }
    Write-Log ""
    Write-Log ("汇总：PASS {0}（零差 {1}）  FAIL {2}  OBSERVATIONAL {3}  共 {4} 帧" -f $pass, $zero, $fail, $obs, $rowsOut.Count)
    Write-Log ("耗时：build {0:N1}s | snap 总 {1:N1}s | 每帧平均 {2:N2}s | 合计 {3:N1}s" -f $buildSec, $script:Timings.snap, $avg, ($buildSec + $script:Timings.snap))
    Write-Event @{ event = 'summary'; pass = $pass; zero = $zero; fail = $fail; obs = $obs; frames = $rowsOut.Count
        build_sec = [math]::Round($buildSec, 2); snap_sec = [math]::Round($script:Timings.snap, 2)
        per_frame_sec = [math]::Round($avg, 2); fail_frames = $failFrames }

    if ($fail -gt 0) {
        Write-Log ("FAIL 帧：{0}" -f ($failFrames -join '  '))
        if ($extern.Count -gt 0) { Write-Log ("提示：本轮有外部注入开关（{0}），先确认不是环境造成的差异" -f ($extern -join '  ')) }
    }
    if ($obs -gt 0 -and -not $Freeze) {
        Write-Log ("提示：{0} 帧属于 observational（基线里没有），可用 -Freeze -Tag <yyyy-MM-dd_x> 纳入基线" -f $obs)
    }

    # ------------------------------------------------------------ FREEZE
    if ($Freeze) {
        if ($fail -gt 0) {
            Write-Log "禁止冻结：full 未全部 PASS（存在 FAIL 帧）。"
            $exitCode = 1
        } else {
            $tagDir = Join-Path $FrozenRoot $Tag
            if (Test-Path -LiteralPath $tagDir) { throw "标签已存在：$tagDir（换一个 -Tag，或先人工确认后删除）" }
            Write-Log ""
            Write-Log ("[freeze] 固化到 {0}" -f $tagDir)
            New-Item -ItemType Directory -Force -Path $tagDir | Out-Null
            $committed = $false

            try {
                # 已渲染的帧直接搬进新标签（同一批次产物，不是重渲）
                $frozenFrames = @{}
                $j = 0
                foreach ($cn in $plan.Keys) {
                    foreach ($t in $plan[$cn]) {
                        $j++
                        $dstDir = Join-Path (Join-Path $tagDir $cn) ("t" + $t)
                        New-Item -ItemType Directory -Force -Path $dstDir | Out-Null
                        $dst = Join-Path $dstDir 'snap_0.ppm'
                        Copy-Item -LiteralPath $outDirs["$cn|$t"] -Destination $dst -Force
                        $frozenFrames["$cn`|$t"] = @{ ppm = $dst; sha = (Get-FileHash -LiteralPath $dst -Algorithm SHA256).Hash; bytes = (Get-Item -LiteralPath $dst).Length }
                        Show-Bar $j $totalFrames ("freeze {0} t={1}" -f $cn, $t)
                    }
                }

                # 新基线自检：与上一版逐帧对比，必须 PASS
                $newRows = @{}
                foreach ($cn in $plan.Keys) {
                    $pairs = @(); $idx = 0
                    foreach ($t in $plan[$cn]) { $pairs += [ordered]@{ idx = $idx; t = $t; ppm = $frozenFrames["$cn`|$t"].ppm }; $idx++ }
                    $newRows[$cn] = Invoke-Compare $cn $pairs $BaselineTag $runsDir
                }
                $passTable = @()
                $bad = 0
                foreach ($cn in $newRows.Keys) {
                    foreach ($r in $newRows[$cn]) {
                        $v = Get-Verdict $r (-not $r.missing_base)
                        $passTable += [ordered]@{ chart = $cn; t = $r.t; verdict = $v; max_diff = $r.max_diff; diff_bytes = $r.diff_bytes }
                        if ($v -eq 'FAIL') { $bad++ }
                    }
                }
                if ($bad -gt 0) { throw "新基线自检发现 $bad 帧 FAIL（与上一版不一致），已放弃本次冻结" }

                # 清单
                $prevTag = $null
                if (Test-Path -LiteralPath $PointerFile) { $prevTag = (Get-Content -LiteralPath $PointerFile -Raw | ConvertFrom-Json).current }
                $clangVer = ''
                try {
                    $clangVer = ((& clang++ '--version' 2>&1) | Select-Object -First 1)
                } catch { $clangVer = '未检测到 clang++' }
                $manifest = [ordered]@{
                    tag = $Tag
                    generated_at = (Get-Date).ToString('s')
                    generator = $Version
                    generator_sha256 = (Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash
                    mode = 'one-process-per-frame'
                    exe = [ordered]@{
                        path = $ExeRel; sha256 = $exeSha; bytes = $exeItem.Length
                        mtime = $exeItem.LastWriteTime.ToString('s')
                    }
                    toolchain = [ordered]@{ clang = ([string]$clangVer).Trim(); host = "$($env:COMPUTERNAME) / $([Environment]::OSVersion.VersionString)" }
                    assets = [ordered]@{ root = $AssetsRoot; files = $assetCount }
                    env = [ordered]@{
                        HYPERORBIT_W = '1920'; HYPERORBIT_H = '1080'; HYPERORBIT_RNOHUD = '1'
                        HYPERORBIT_NOANIM = '1'; HYPERORBIT_NOPOPUP = '1'; user_zoom = '1.0'
                    }
                    charts = [ordered]@{}
                    pass_table = $passTable
                    verify4 = [ordered]@{ ran = $false; pass = 0; total = 5 }
                    previous = $prevTag
                }
                foreach ($cn in $plan.Keys) {
                    $lst = @()
                    foreach ($t in $plan[$cn]) {
                        $f = $frozenFrames["$cn`|$t"]
                        $lst += [ordered]@{ t = $t; file = "t$t\snap_0.ppm"; sha256 = $f.sha; bytes = $f.bytes }
                    }
                    $manifest.charts[$cn] = [ordered]@{ frames = $lst; chart_path = $ChartMap[$cn] }
                }

                # 空图表清单里补上其它预设用到的帧（保持 mid 可用）
                foreach ($cn in $Presets['full'].Keys) {
                    if (-not $manifest.charts.Contains($cn)) { $manifest.charts[$cn] = [ordered]@{ frames = @() } }
                }

                $manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $tagDir 'manifest.json') -Encoding UTF8
                $readme = @(
                    "# frozen $Tag 回归基线（check.ps1 -Freeze 生成）",
                    "",
                    "渲染口径（复现必须一致）：",
                    "- exe: $ExeRel（$($exeItem.LastWriteTime.ToString('yyyy-MM-dd HH:mm'))，SHA256 $exeSha）",
                    "- 环境: HYPERORBIT_W=1920 HYPERORBIT_H=1080 HYPERORBIT_NOANIM=1 HYPERORBIT_NOPOPUP=1 HYPERORBIT_RNOHUD=1 user_zoom=1.0",
                    "- assets 根: $AssetsRoot（$assetCount 文件）",
                    "- 采样: 每帧独立进程（--snap <chart> <t> <dir>），与 verify4 同口径",
                    "",
                    "帧表：$frameDesc",
                    "",
                    "比对：``.\tools\check.ps1 -Set quick -NoBuild``（基线指针在 temp\baselines\frozen\CURRENT.json）",
                    "清单：manifest.json（含 exe SHA256 / clang / assets 文件数 / 逐帧 SHA256 / 自检 PASS 表）"
                ) -join "`n"
                $readme | Set-Content -LiteralPath (Join-Path $tagDir 'README.md') -Encoding UTF8

                # 冻结后立刻用 verify4 复跑（不许冻完没验）
                Write-Log "[freeze] verify4 复跑…"
                Clear-SnapEnv
                $swV = [Diagnostics.Stopwatch]::StartNew()
                $vout = & $Verify4 2>&1
                $swV.Stop()
                $script:Timings.verify4 = $swV.Elapsed.TotalSeconds
                $vtrue = @($vout | Where-Object { $_ -match ':\s*True\s*$' }).Count
                $vtotal = @($vout | Where-Object { $_ -match '==\s*基线' }).Count
                $manifest.verify4 = [ordered]@{ ran = $true; pass = $vtrue; total = [math]::Max(5, $vtotal); sec = [math]::Round($swV.Elapsed.TotalSeconds, 1) }
                $manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path $tagDir 'manifest.json') -Encoding UTF8
                Write-Log ("[freeze] verify4 {0}/{1}（{2:N1}s）" -f $vtrue, [math]::Max(5, $vtotal), $swV.Elapsed.TotalSeconds)
                if ($vtrue -lt 5) { throw "verify4 未过 5/5（$vtrue/5），放弃本次冻结并回滚" }

                # 提交：更新指针 + 按规则清旧
                $history = @()
                if (Test-Path -LiteralPath $PointerFile) {
                    $old = Get-Content -LiteralPath $PointerFile -Raw | ConvertFrom-Json
                    if ($old.history) { $history += @($old.history) }
                    elseif ($old.current) { $history += $old.current }
                }
                if ($history -notcontains $Tag) { $history += $Tag }
                $keep = @($history | Select-Object -Last 2)
                $prune = @($history | Where-Object { $keep -notcontains $_ })
                $ptr = [ordered]@{
                    current = $Tag
                    previous = $keep[0]
                    history = $history
                    updated_at = (Get-Date).ToString('s')
                    exe_sha256 = $exeSha
                }
                $ptr | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $PointerFile -Encoding UTF8
                Write-Log ("[freeze] 指针 → current={0} previous={1}" -f $ptr.current, $ptr.previous)

                if ($prune.Count -gt 0 -and -not $NoPrune) {
                    foreach ($p in $prune) {
                        $pdir = Join-Path $FrozenRoot $p
                        if (Test-Path -LiteralPath $pdir) {
                            Remove-Item -LiteralPath $pdir -Recurse -Force
                            if (Test-Path -LiteralPath $pdir) { throw "删除旧基线失败，仍存在：$pdir" }
                            Write-Log ("[freeze] 永久删除更老基线 {0}（Test-Path=False 已复核）" -f $p)
                        }
                    }
                } elseif ($prune.Count -gt 0) {
                    Write-Log ("[freeze] -NoPrune：保留更老基线 {0}" -f ($prune -join ', '))
                }
                $committed = $true
                Write-Log ("[freeze] 完成：{0}（{1} 帧，verify4 5/5）" -f $Tag, $totalFrames)
                Write-Event @{ event = 'freeze'; tag = $Tag; frames = $totalFrames; verify4 = '5/5'; previous = $prevTag }
            } catch {
                Write-Log ("[freeze] 失败并回滚：{0}" -f $_.Exception.Message)
                if (Test-Path -LiteralPath $tagDir) {
                    Remove-Item -LiteralPath $tagDir -Recurse -Force
                    Write-Log ("[freeze] 回滚后 tagDir Test-Path = {0}" -f (Test-Path -LiteralPath $tagDir))
                }
                $exitCode = 1
            }
        }
    } else {
        if ($fail -gt 0) { $exitCode = 1 }
    }
} catch {
    Write-Log ("[error] " + $_.Exception.Message)
    Write-Event @{ event = 'error'; message = $_.Exception.Message }
    $exitCode = 2
} finally {
    # 收尾：还原环境 + 永久删除中间目录 + 复核
    Restore-Env
    if (Test-Path -LiteralPath $runsDir) {
        Remove-Item -LiteralPath $runsDir -Recurse -Force
        if (Test-Path -LiteralPath $runsDir) { Write-Log "[error] 中间目录删除失败：$runsDir"; $exitCode = 2 }
        else { Write-Log ("[clean] 中间目录已永久删除：{0}  Test-Path=False" -f $runsDir.Replace("$Root\", '')) }
    }
    try {
        $script:LogLines -join "`n" | Set-Content -LiteralPath $LogPath -Encoding UTF8
    } catch { }
    Write-Event @{ event = 'exit'; code = $exitCode; pass = $pass; fail = $fail; obs = $obs; runs_removed = -not (Test-Path -LiteralPath $runsDir) }
}

exit $exitCode
