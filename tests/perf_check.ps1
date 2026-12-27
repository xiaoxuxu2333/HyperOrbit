# tests\perf_check.ps1 — 6.677/6.679 帧时门禁（opt-in）：固定口径跑 --smoke，对冻结基线断言五类量
#
#   为什么单独一个脚本、且不进 dev_check 默认路径：这条门禁要真开一块 1600x900 的 D3D12 交换链，
#   一次约 8 s（含 2.5 s 启动），而且依赖当前机器/驱动。默认自检保持"结构类 <1 s、渲染类 <5 s"
#   的预算，帧时口径由 `.\tests\dev_check.ps1 -Perf` 显式拉起（见 docs\门禁总表.md §二 第 4 条）。
#
#   口径（与 docs\源码拆分方案B评估.md §4 同源，禁随手改）：
#     exe=build\HyperOrbit_fast.exe（-Release 则 build\HyperOrbit.exe）
#     1600x900 / 240 帧 / 跳过 60 帧 / --start 6 / HYPERORBIT_PROF=1 / HYPERORBIT_HIDDEN=1
#       （6.685：150/40 → 240/60。n=110 时 p99 基本等于"次大值"，一次外部抢占就红；n=180 才有统计意义。
#        命令行带任何 --xxx 开关时 exe 已自动静默，HIDDEN 只是显式口径，留着无害。）
#     谱 = 脚本现生成的 temp\perf\perf_probe.adofai（64 砖 + 灰化 + 宽屏 + 电影模糊 + 泛光）
#
#   6.679 起一次运行断言五类量（全部来自同一份 stderr，不多跑一次）：
#     ① 帧时 p50（对 tol_pct），超了原样复跑一次取小值；
#     ② 尾部分位与卡顿计数 p99 / >=16ms / >=33ms（steady 窗口已跳过预热帧）；
#     ③ GPU 逐趟 scene / post(bloom) / hud / total —— 指出是哪一趟涨的；
#     ④ CPU 帧构建 build / vfx / hud / emit —— GPU 没涨而 p50 涨时靠它归因；
#     ⑤ 每帧结构计数器 decoTex / textTex / maskRt / grabCopy / instDraw / sprDraw / psoSet / drawn / hudInst
#        —— 机器无关，专抓"每帧多干一点"的隐性回退（6.632 环带预取 +20 块那类）。
#
#   -Stress（额外七跑，opt-in；6.690 起单趟总墙钟 ~3 min）：
#     S1 perf_probe 换 1920x1080 —— 分辨率敏感度；
#     S2 temp\perf\stress_probe.adofai（300 砖 + 粒子 + 文字 + AddObject，GPU 只留灰化/反色）
#        —— CPU 构建与绘制调用主导的路径，p50 只记录，判据看计数器和 CPU 段。
#     S3 任务谱 charts\N by 土豆(original ver.)\...\level.adofai（1917 砖 / 1801 事件）
#        —— 真机谱面（装饰流式加载、谱面事件扫描都只在真谱上有），并且它是 budget 判据的载体。
#     S6 稳态（6.687）：同一探针，跳过 **4000** 帧再量 4800 帧 —— 前 10–15 s 显卡还在低频档，
#        主块（240/60）量到的 p50 里有一大半是"钟没提上来"（实测冷 1.15 / 稳态 0.62 ms）。
#        不单独量稳态，真优化会被低频段的噪声吞掉，门禁也会被冻在低频档上。
#     S7 EX4096（6.690）：charts\ex4096\EX4096.adofai —— 67,096,670 砖 / 4,136 事件 / angleData 192 MB。
#        它是唯一能把"每砖发射"这一项顶到 300 ms 量级的谱（探针 64 砖、任务谱 1917 砖都看不见这段：
#        vfx 0.005 / 0.05 ms）。现在只有 2.7 fps，所以 p50 只当**上限**判；真正判的是 build/vfx 稳态、
#        RSS（12 GB 量级）与加载时长 —— 砖侧任何"每砖多干一点"都只会在这张谱上现形。
#     S8 滤镜谱（6.690）：charts\filters\all_filters.adofai（246 砖 / 20 种滤镜每 24 砖轮换）。
#        三个时刻 t=66 MotionBlur / t=152 GaussianBlur / t=236 VHS。这张谱的成本全在 GPU 滤镜趟
#        （scene 0.46–1.28 / post 1.29–1.61 ms），砖侧只有 0.06 ms —— 判它是为了在改砖侧/发射代码时
#        确认"没顺手把滤镜趟拖慢"，与 S7 正好互为对照组。判据是 gpu.total / build / 结构性计数；
#        p50 在这个尺度上被 GPU 队列时有时无放大到 3–4×（6.691 实测），只记录，滤镜链成本由 costFilter 兜。
#
#   6.680 补的三类（"够不够快"之外还得回答"代价多大 / 还能不能再压"）：
#     ⑥ 资源侧 resources：upload KB/f（贴图上传量）、tex（上传张数）、vram（进程显存 / 预算）
#        —— 帧时不涨但显存一路涨，就是泄漏或贴图膨胀；
#     ⑦ CPU 纯求值：--bench 的 AutoPlay+Camera us/frame（10000 次循环，机器相关但极稳）；
#     ⑧ budget：任务谱 p50 对"1000 fps = 1.000 ms"的目标。默认只打印达成率（现状远未达标，
#        硬失败会让自检长期红），加 -Strict 才算失败项。
#
#   .\tests\perf_check.ps1                                 跑门禁
#   .\tests\perf_check.ps1 -UpdateBaseline                 重冻基线（含 ①②③④⑤⑥⑦）
#   .\tests\perf_check.ps1 -Stress -UpdateBaseline         连 -Stress 三跑一起冻
#   .\tests\perf_check.ps1 -Stress                         跑门禁 + Stress 场景
#   .\tests\perf_check.ps1 -Stress -Strict                 budget 未达标也算红
#   .\tests\perf_check.ps1 -Release                        用 Release exe 测（基线要另存）
param(
    [switch]$Release,
    [switch]$UpdateBaseline,
    [switch]$Stress,
    [switch]$EX4096,
    [switch]$Strict,
    [int]$Frames = 240,
    [int]$Skip = 60,
    [double]$Start = 6.0,
    [double]$TolPct = 10.0
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$exe = if ($Release) { 'build\HyperOrbit.exe' } else { 'build\HyperOrbit_fast.exe' }
$baselinePath = Join-Path $PSScriptRoot 'perf_baseline.json'
$tmpDir = Join-Path $root 'temp\perf'
$probe = Join-Path $tmpDir 'perf_probe.adofai'
$stressProbe = Join-Path $tmpDir 'stress_probe.adofai'
# S3 正好用 docs\CURRENT.md 里那份"任务谱"（1917 砖 / 1801 事件）：它就是 budget 目标的对标对象。
#   路径含全角括号与空格，凡是给 Start-Process 之类用，放参数表里加引号。
$taskChart = 'charts\N by 土豆(original ver.)\N by 土豆(original ver.)\level.adofai'
$taskStart = 30.0
# 6.690：S7/S8 两张谱互为对照 —— 前者砖数爆炸（67M）、GPU 空转；后者砖只有 246、成本全在滤镜趟。
#   缺文件就 SKIP（EX4096 有 192 MB，别人 clone 下来不一定带）。
$exChart = 'charts\ex4096\EX4096.adofai'
$exStart = 10.0
$filterChart = 'charts\filters\all_filters.adofai'
$filterStarts = @(66.0, 152.0, 236.0)   # MotionBlur / GaussianBlur / VHS（见该谱 20 种滤镜的轮换顺序）

$probeJson = @'
{
    "angleData": [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                  0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
    "settings": { "version": 13, "bpm": 150, "countdownTicks": 0, "separateCountdownTime": true, "song": "perf probe" },
    "actions": [
        { "floor": 1, "eventType": "SetFilter", "filter": "Grayscale", "enabled": true, "intensity": 100, "angleOffset": 0 },
        { "floor": 1, "eventType": "SetFilterAdvanced", "filter": "CameraFilterPack_TV_WideScreenHorizontal", "enabled": true, "disableOthers": false, "duration": 0, "ease": "Linear", "targetType": "Camera", "plane": "Foreground", "targetTag": "", "filterProperties": "\"filter_Size\": 53.45, \"filter_Smooth\": 0", "angleOffset": 0, "eventTag": "" },
        { "floor": 1, "eventType": "SetFilterAdvanced", "filter": "CameraFilterPack_Blur_Movie", "enabled": true, "disableOthers": false, "duration": 0, "ease": "Linear", "targetType": "Camera", "plane": "Foreground", "targetTag": "", "filterProperties": "\"filter_Radius\": 200000, \"filter_Factor\": 20000, \"filter_FastFilter\": 2", "angleOffset": 0, "eventTag": "" },
        { "floor": 1, "eventType": "Bloom", "enabled": true, "threshold": 5, "intensity": 100, "color": "ffffff", "duration": 0, "ease": "Linear", "angleOffset": 0, "eventTag": "" }
    ],
    "decorations": []
}
'@

# stress 探针：300 砖 + 30 处粒子发射 + 6 段文字 + 双粒子源 + AddObject。
#   滤镜只留灰化/反色（GPU 便宜），目的是让 CPU 帧构建与绘制调用当瓶颈。
function New-StressProbeJson {
    $tiles = 300
    $angles = @(1..$tiles | ForEach-Object { 0 })
    $actions = @(
        @{ floor = 1; eventType = 'SetFilter'; filter = 'Grayscale'; enabled = $true; intensity = 100; angleOffset = 0 }
        @{ floor = 1; eventType = 'SetFilter'; filter = 'Invert'; enabled = $true; intensity = 100; angleOffset = 0 }
    )
    for ($f = 10; $f -le $tiles; $f += 10) {
        $actions += @{ floor = $f; eventType = 'EmitParticle'; tag = 'ptc'; count = 48; angleOffset = 0 }
    }
    for ($i = 0; $i -lt 6; $i++) {
        $actions += @{ floor = 1; eventType = 'AddText'; decText = "Gate stress $i <color=#ff8800>alpha</color>"; position = @(0, 2 + $i); depth = -3 }
    }
    $decorations = @(
        @{ floor = 1; eventType = 'AddParticle'; tag = 'ptc'; autoPlay = $true; maxParticles = 256; lifeTime = @(5, 5); emissionRate = 20; size = @(15, 15); depth = -2 }
        @{ floor = 1; eventType = 'AddParticle'; tag = 'ptc2'; autoPlay = $true; maxParticles = 256; lifeTime = @(3, 3); emissionRate = 20; size = @(10, 10); depth = -1 }
        @{ floor = 1; eventType = 'AddObject'; objectType = 'Floor'; trackColorType = 'Volume'; trackColor = '000000'; secondaryTrackColor = 'ffffff'; depth = -1 }
        @{ floor = 1; eventType = 'AddObject'; objectType = 'Planet'; planetColorType = 'DefaultRed'; depth = 2 }
    )
    $doc = [ordered]@{
        angleData   = $angles
        settings    = [ordered]@{ version = 13; bpm = 150; countdownTicks = 0; separateCountdownTime = $true; song = 'stress probe' }
        actions     = $actions
        decorations = $decorations
    }
    return ($doc | ConvertTo-Json -Depth 8)
}

function Invoke-PerfRun([string]$tag, [int]$w, [int]$h, [string]$chart, [int]$frames, [int]$skip, [double]$start, [switch]$Fit, [switch]$NoBloom, [switch]$NoFilter, [switch]$NoPopup) {
    $log = Join-Path $tmpDir ("run_{0}.log" -f $tag)
    $env:HYPERORBIT_W = "$w"
    $env:HYPERORBIT_H = "$h"
    $env:HYPERORBIT_PROF = '1'
    $env:HYPERORBIT_HIDDEN = '1'            # 静默：两个窗口都不映射、输出静音，鼠标/桌面都碰不到
    $env:HYPERORBIT_SMOKE_FRAMES = "$frames"
    $env:HYPERORBIT_SMOKE_SKIP = "$skip"
    # 6.681 代价分解：关掉某一层后 p50 的差值 = 这一层真实吃掉的帧时。
    #   只看"总帧时涨没涨"永远不知道该削哪层；这两跑把"滤镜链/泛光各值多少"变成可断言数。
    if ($NoBloom) { $env:HYPERORBIT_NOBLOOM = '1' } else { Remove-Item Env:\HYPERORBIT_NOBLOOM -ErrorAction SilentlyContinue }
    if ($NoFilter) { $env:HYPERORBIT_NOFILTER = '1' } else { Remove-Item Env:\HYPERORBIT_NOFILTER -ErrorAction SilentlyContinue }
    if ($NoPopup) { $env:HYPERORBIT_NOPOPUP = '1' } else { Remove-Item Env:\HYPERORBIT_NOPOPUP -ErrorAction SilentlyContinue }
    # fit-all：把整张谱缩进视口。S2 靠它才有 300 砖同时可见（否则裁剪后只画十几块，压不到绘制调用）
    if ($Fit) { $env:HYPERORBIT_FIT = '1' } else { Remove-Item Env:\HYPERORBIT_FIT -ErrorAction SilentlyContinue }
    if (Test-Path $log) { Remove-Item -Force $log }
    # T13：起游戏进程必须 -WorkingDirectory（UMM 按 CWD 找 Mods）
    $p = Start-Process -FilePath (Join-Path $root $exe) `
        -ArgumentList '--smoke', '--start', "$start", ('"' + $chart + '"') `
        -WorkingDirectory $root -PassThru -NoNewWindow `
        -RedirectStandardError $log -RedirectStandardOutput ($log + '.out')
    if (-not $p.WaitForExit(180000)) {
        try { $p.Kill() } catch { }
        throw "perf run 超时（180 s）：$tag"
    }
    Remove-Item Env:\HYPERORBIT_FIT -ErrorAction SilentlyContinue
    Remove-Item Env:\HYPERORBIT_NOPOPUP -ErrorAction SilentlyContinue
    $text = ''
    foreach ($f in @($log, ($log + '.out'))) {
        if (Test-Path $f) { $text += (Get-Content $f -Raw) }
    }
    if ($text -notmatch 'p50\s+[0-9]') {
        Get-Content $log -ErrorAction SilentlyContinue | ForEach-Object { Write-Host $_ }
        throw "perf run 没打出 [Smoke] steady（帧时口径断了，按门禁自己崩了算）：$tag"
    }
    return ($text | ConvertFrom-PerfLog)
}

# 把一次运行的全部指标解析出来；任何一段缺失就置 $null（断言层按"没测到"处理）
function ConvertFrom-PerfLog {
    param([Parameter(ValueFromPipeline = $true)][string]$text)
    process {
        $m = [pscustomobject]@{
            adapter  = ''
            steady   = $null
            prof     = $null
            gpu      = $null
            cpu      = $null
            counters = $null
            res      = $null
            boot_ms  = $null
        }
        $a = [regex]::Match($text, '\[Smoke\] GPU=([^|]+)\|')
        if ($a.Success) { $m.adapter = $a.Groups[1].Value.Trim() }

        $s = [regex]::Match($text, '\[Smoke\] steady \(skip (\d+) warmup, n=(\d+)\) \| mean ([0-9.]+)\s+p50 ([0-9.]+)\s+p90 ([0-9.]+)\s+p95 ([0-9.]+)\s+p99 ([0-9.]+)\s+p99\.9 ([0-9.]+)\s+max ([0-9.]+) \(@t=([0-9.]+)\) \| >=16ms=(\d+)\s+>=33ms=(\d+) \| burst=(\d+) std=([0-9.]+)')
        if ($s.Success) {
            $m.steady = [ordered]@{
                n     = [int]$s.Groups[2].Value
                mean  = [double]$s.Groups[3].Value
                p50   = [double]$s.Groups[4].Value
                p90   = [double]$s.Groups[5].Value
                p95   = [double]$s.Groups[6].Value
                p99   = [double]$s.Groups[7].Value
                p999  = [double]$s.Groups[8].Value
                max   = [double]$s.Groups[9].Value
                ge16  = [int]$s.Groups[11].Value
                ge33  = [int]$s.Groups[12].Value
                burst = [int]$s.Groups[13].Value
                std   = [double]$s.Groups[14].Value
            }
        }
        $bf = [regex]::Match($text, '\[Boot\s+(\d+) ms\] 首帧已呈现')
        if ($bf.Success) { $m.boot_ms = [int]$bf.Groups[1].Value }

        $profBlocks = [regex]::Matches($text, '(?m)^\[Prof\] \d+ frames \|')
        $firstProf = $text
        $lastProf = $text
        if ($profBlocks.Count -ge 2) {
            $firstProf = $text.Substring($profBlocks[0].Index, $profBlocks[1].Index - $profBlocks[0].Index)
            $lastProf = $text.Substring($profBlocks[$profBlocks.Count - 1].Index)
        } elseif ($profBlocks.Count -eq 1) {
            $firstProf = $text.Substring($profBlocks[0].Index)
            $lastProf = $firstProf
        }

        $p = [regex]::Match($lastProf, '\[Prof\] (\d+) frames \| wait ([0-9.]+)\s+build ([0-9.]+)\s+upload ([0-9.]+)\s+record ([0-9.]+)\s+submit ([0-9.]+)')
        $bs = [regex]::Match($lastProf, 'build split\s+\| tiles ([0-9.]+)\s+bodies ([0-9.]+)\s+hud ([0-9.]+)\s+deco ([0-9.]+)')
        $ts = [regex]::Match($lastProf, 'tiles split\s+\| reset ([0-9.]+)\s+barrier ([0-9.]+)\s+clear_inst ([0-9.]+)\s+clear_spr ([0-9.]+)\s+ensure_sprites ([0-9.]+)\s+math ([0-9.]+)\s+vfx ([0-9.]+)\s+tile_loop ([0-9.]+)\s+icons ([0-9.]+)')
        $em = [regex]::Match($lastProf, 'emit\s+\| scan ([0-9.]+)\s+sort ([0-9.]+)\s+parallelEmit ([0-9.]+)')
        if ($p.Success) {
            $m.prof = [ordered]@{
                frames = [int]$p.Groups[1].Value
                wait   = [double]$p.Groups[2].Value
                build  = [double]$p.Groups[3].Value
                upload = [double]$p.Groups[4].Value
                record = [double]$p.Groups[5].Value
                submit = [double]$p.Groups[6].Value
            }
        }
        if ($bs.Success) {
            # build / vfx 的"均值"被冷启动那一帧（~700 ms 的滤镜链/RT 首次创建）吃掉大半：
            #   5.8 of 6.19 全都来自一帧。所以另算"剔除最慢一帧"的稳态均值，
            #   判据用稳态值，冷启动那一帧单独用 coldBuild / coldVfx 上限看（1.6×）。
            $framesN = if ($p.Success) { [int]$p.Groups[1].Value } else { 0 }
            $bMean = [double]$bs.Groups[1].Value
            $vMean = $(if ($ts.Success) { [double]$ts.Groups[7].Value } else { $null })
            $spFirst = [regex]::Match($firstProf, 'spikes\s+\| vfx max ([0-9.]+) \(>0\.15ms x(\d+)\)\s+build max ([0-9.]+) \(>1ms x(\d+)\)\s+frame max ([0-9.]+)')
            $spLast = [regex]::Match($lastProf, 'spikes\s+\| vfx max ([0-9.]+) \(>0\.15ms x(\d+)\)\s+build max ([0-9.]+) \(>1ms x(\d+)\)\s+frame max ([0-9.]+)')
            $bMaxFirst = $(if ($spFirst.Success) { [double]$spFirst.Groups[3].Value } else { $null })
            $vMaxFirst = $(if ($spFirst.Success) { [double]$spFirst.Groups[1].Value } else { $null })
            $bMaxLast = $(if ($spLast.Success) { [double]$spLast.Groups[3].Value } else { $null })
            $vMaxLast = $(if ($spLast.Success) { [double]$spLast.Groups[1].Value } else { $null })
            $steady = {
                param($mean, $max)
                if ($null -eq $mean -or $null -eq $max -or $framesN -le 3 -or $max -le 0) { return $mean }
                $v = ($mean * $framesN - $max) / ($framesN - 1)
                if ($v -lt 0) { return 0.0 }
                return $v
            }
            $m.cpu = [ordered]@{
                build_tiles  = $bMean
                build_steady = $(if ($profBlocks.Count -ge 2) { $bMean } else { (& $steady $bMean $bMaxLast) })
                build_total  = $(if ($p.Success) { [double]$p.Groups[3].Value } else { $null })
                record       = $(if ($p.Success) { [double]$p.Groups[5].Value } else { $null })
                build_max    = $bMaxLast
                bodies       = [double]$bs.Groups[2].Value
                build_hud    = [double]$bs.Groups[3].Value
                deco         = [double]$bs.Groups[4].Value
                vfx          = $vMean
                vfx_steady   = $(if ($profBlocks.Count -ge 2) { $vMean } else { (& $steady $vMean $vMaxLast) })
                cold_build   = $bMaxFirst
                cold_vfx     = $vMaxFirst
                emit_scan    = $(if ($em.Success) { [double]$em.Groups[1].Value } else { $null })
                emit_pemit   = $(if ($em.Success) { [double]$em.Groups[3].Value } else { $null })
            }
        }

        $g = [regex]::Match($lastProf, 'gpu\s+\|\s+scene ([0-9.]+)\s+post ([0-9.]+) \(bloom ([0-9.]+)\)\s+hud ([0-9.]+)\s+total ([0-9.]+)\s+max total ([0-9.]+)')
        if ($g.Success) {
            $m.gpu = [ordered]@{
                scene     = [double]$g.Groups[1].Value
                post      = [double]$g.Groups[2].Value
                bloom     = [double]$g.Groups[3].Value
                hud       = [double]$g.Groups[4].Value
                total     = [double]$g.Groups[5].Value
                total_max = [double]$g.Groups[6].Value
            }
        }

        $hs = [regex]::Match($lastProf, 'hotspots\s+\| decoTex ([0-9.]+) \(max ([0-9.]+) x(\d+)\)\s+textTex ([0-9.]+) \(max ([0-9.]+) x(\d+)\)\s+maskRt ([0-9.]+) \(max ([0-9.]+) x(\d+)\)\s+grabCopy (\d+)/f')
        $tl = [regex]::Match($lastProf, 'tiles\s+\| scanned (\d+)/frame  drawn (\d+)/frame  blocks (\d+)')
        $rc = [regex]::Match($lastProf, 'record\s+\| instDraw (\d+)/f  sprDraw (\d+)/f  psoSet (\d+)/f')
        $in = [regex]::Match($lastProf, 'inst\s+\| hud avg (\d+)  max (\d+)')
        if ($hs.Success -or $tl.Success -or $rc.Success -or $in.Success) {
            $m.counters = [ordered]@{
                deco_tex  = $(if ($hs.Success) { [int]$hs.Groups[3].Value } else { $null })
                text_tex  = $(if ($hs.Success) { [int]$hs.Groups[6].Value } else { $null })
                mask_rt   = $(if ($hs.Success) { [int]$hs.Groups[9].Value } else { $null })
                grab_copy = $(if ($hs.Success) { [int]$hs.Groups[10].Value } else { $null })
                drawn     = $(if ($tl.Success) { [int]$tl.Groups[2].Value } else { $null })
                inst_draw = $(if ($rc.Success) { [int]$rc.Groups[1].Value } else { $null })
                spr_draw  = $(if ($rc.Success) { [int]$rc.Groups[2].Value } else { $null })
                pso_set   = $(if ($rc.Success) { [int]$rc.Groups[3].Value } else { $null })
                hud_inst  = $(if ($in.Success) { [int]$in.Groups[1].Value } else { $null })
            }
        }
        $m.res = ConvertFrom-PerfRes $lastProf
        $m
    }
}

# ⑥ 资源侧读数（6.680 新加：[Prof]   resources 行）
#   字段间距同样不等，统一 \s+ 吸掉；缺这一行就整组 SKIP（旧 exe 跑新脚本不至于直接崩）
function ConvertFrom-PerfRes([string]$text) {
    $r = [regex]::Match($text, 'resources\s+\|\s+upload ([0-9.]+) MB \(([0-9.]+) KB/f, (\d+) tex\)\s+vram (\d+) / (\d+) MB\s+rss (\d+) MB')
    if (-not $r.Success) { return $null }
    return [ordered]@{
        upload_kb = [double]$r.Groups[2].Value
        up_tex    = [int]$r.Groups[3].Value
        vram_mb   = [int]$r.Groups[4].Value
        vram_cap  = [int]$r.Groups[5].Value
        rss_mb    = [int]$r.Groups[6].Value
    }
}

# ⑦ --bench：AutoPlay + Camera 的纯 CPU 求值（ITERS=10000，不碰 GPU）。三次取最小。
#   它只受代码路径影响，跟显卡/窗口/滤镜全都无关，是"CPU 侧是不是变慢了"最干净的一路。
function Invoke-BenchRun([string]$tag, [string]$chart) {
    $log = Join-Path $tmpDir ("bench_{0}.log" -f $tag)
    $env:HYPERORBIT_HIDDEN = '1'
    if (Test-Path $log) { Remove-Item -Force $log }
    $p = Start-Process -FilePath (Join-Path $root $exe) `
        -ArgumentList '--bench', ('"' + $chart + '"') `
        -WorkingDirectory $root -PassThru -NoNewWindow `
        -RedirectStandardError $log -RedirectStandardOutput ($log + '.out')
    if (-not $p.WaitForExit(60000)) {
        try { $p.Kill() } catch { }
        throw "bench run 超时（60 s）：$tag"
    }
    $text = ''
    foreach ($f in @($log, ($log + '.out'))) { if (Test-Path $f) { $text += (Get-Content $f -Raw) } }
    $b = [regex]::Match($text, 'Avg AutoPlay \+ Camera frame eval: ([0-9.]+) us/frame')
    if (-not $b.Success) { throw "bench 没打出求值耗时（--bench 路径断了）：$tag" }
    return [double]$b.Groups[1].Value
}

# 断言表：每行 { 名, 实值, 基线, 限值, 说明 }；限值 = f(基线)，容差写死在下面
function Add-Check([System.Collections.ArrayList]$list, [string]$name, $actual, $base, [double]$limit, [string]$hint) {
    if ($null -eq $actual -or $null -eq $base) {
        [void]$list.Add([pscustomobject]@{ name = $name; actual = $actual; base = $base; limit = $limit; ok = $true; skipped = $true; hint = $hint })
        return
    }
    [void]$list.Add([pscustomobject]@{ name = $name; actual = $actual; base = $base; limit = $limit; ok = ($actual -le $limit); skipped = $false; hint = $hint })
}

function Write-CheckTable([System.Collections.ArrayList]$list) {
    foreach ($c in $list) {
        if ($c.skipped) {
            Write-Host ("  -  {0,-10} 未测到（跳过）" -f $c.name) -ForegroundColor DarkGray
        } elseif ($c.ok) {
            Write-Host ("  OK {0,-10} {1,8:N3}  ≤ {2,8:N3}  (基线 {3,8:N3})" -f $c.name, $c.actual, $c.limit, $c.base)
        } else {
            Write-Host ("  !! {0,-10} {1,8:N3}  > {2,8:N3}  (基线 {3,8:N3})  {4}" -f $c.name, $c.actual, $c.limit, $c.base, $c.hint) -ForegroundColor Red
        }
    }
}

# 中位数（三趟冻结时用来压单趟抖动；偶数个取中间偏左那个）
function Get-Median([double[]]$vals) {
    if ($null -eq $vals -or $vals.Count -eq 0) { return $null }
    $s = @($vals | Sort-Object)
    return $s[[int][math]::Floor(($s.Count - 1) / 2)]
}

# 6.685：冻结用的稳健统计。三趟里取中位数；但如果同一台机器上这三趟散了 >1.4×，
#   说明这个量本来就不稳（实测 S3 的 gpu.post 在三趟里出现过 0.53 / 0.72 / 1.34），
#   中位数会把门禁冻在"运气最好的那一趟"，之后每次跑都红。这种量改冻**最大值**：
#   门禁变宽一点，但判的是"这台机器上真能稳定跑出来的水平"，不是一次侥幸。
function Get-RobustBase([double[]]$vals) {
    if ($null -eq $vals -or $vals.Count -eq 0) { return $null }
    $s = @($vals | Sort-Object)
    $med = if ($s.Count -eq 2) { ($s[0] + $s[1]) / 2.0 } else { $s[[int][math]::Floor(($s.Count - 1) / 2)] }
    $mn = $s[0]; $mx = $s[$s.Count - 1]
    if ($mn -gt 0.05 -and ($mx / [math]::Max($mn, 1e-9)) -gt 1.4) { return $mx }
    return $med
}

function New-BaselineBlock($m, [double]$tolPct) {
    return [ordered]@{
        p50_ms    = [math]::Round($m.steady.p50, 3)
        tol_pct   = $tolPct
        steady    = $m.steady
        gpu_ref   = $m.gpu
        cpu_ref   = $m.cpu
        counters  = $m.counters
        res_ref   = $m.res
    }
}

# 6.685：多趟冻结一个基线块（-Stress 的五个场景各跑三趟）。单趟冻结等于把门禁冻在运气上：
#   实测 S3 的 gpu.post 三趟 0.53 / 0.72 / 1.34，冻了 0.53 之后每次跑都红。
#   逐字段走 Get-RobustBase（中位数；离散 >1.4× 就取最大值）。
function New-RobustBlock([object[]]$runs, [double]$tolPct) {
    $first = $runs[0]
    $pick = {
        param($grp, $key)
        $vals = @()
        foreach ($r in $runs) {
            $d = $r.$grp
            if ($null -ne $d -and $null -ne $d[$key]) { $vals += [double]$d[$key] }
        }
        if ($vals.Count -eq 0) { return $null }
        return (Get-RobustBase $vals)
    }
    $blocks = [ordered]@{}
    foreach ($grp in @('steady', 'gpu', 'cpu', 'counters', 'res')) {
        $src = $first.$grp
        if ($null -eq $src) { continue }
        $out = [ordered]@{}
        foreach ($k in @($src.Keys)) {
            $v = & $pick $grp $k
            if ($null -ne $v) { $out[$k] = $v }
        }
        $blocks[$grp] = $out
    }
    return [ordered]@{
        p50_ms   = [math]::Round([double]$blocks.steady.p50, 3)
        tol_pct  = $tolPct
        steady   = $blocks.steady
        gpu_ref  = $blocks.gpu
        cpu_ref  = $blocks.cpu
        counters = $blocks.counters
        res_ref  = $blocks.res
    }
}

function ConvertTo-OrderedMap($obj) {
    if ($null -eq $obj) { return $null }
    if ($obj -is [System.Collections.IDictionary]) {
        $ht = [ordered]@{}
        foreach ($k in $obj.Keys) { $ht[$k] = ConvertTo-OrderedMap $obj[$k] }
        return $ht
    }
    if ($obj -is [System.Management.Automation.PSCustomObject]) {
        $ht = [ordered]@{}
        foreach ($p in $obj.PSObject.Properties) { $ht[$p.Name] = ConvertTo-OrderedMap $p.Value }
        return $ht
    }
    if ($obj -is [System.Collections.IEnumerable] -and -not ($obj -is [string])) {
        $arr = @()
        foreach ($item in $obj) { $arr += ,(ConvertTo-OrderedMap $item) }
        return $arr
    }
    return $obj
}

function Read-PerfJson([string]$path) {
    return (ConvertTo-OrderedMap (Get-Content $path -Raw -Encoding UTF8 | ConvertFrom-Json))
}

function Invoke-EX4096Suite([bool]$update) {
    $s7a = Invoke-PerfRun 's7' 1600 900 $exChart 120 20 $exStart
    Write-Host ("perf: S7 EX4096 t=10 p50 {0:N3} ms（{1:N1} fps）  build {2:N3}  vfx {3:N3}  RSS {4} MB" -f `
        $s7a.steady.p50, (1000.0 / [math]::Max(0.001, $s7a.steady.p50)),
        $s7a.cpu.build_steady, $s7a.cpu.vfx_steady, $s7a.res.rss_mb)
    $s7b = Invoke-PerfRun 's7b_28' 1600 900 $exChart 240 30 28.0
    Write-Host ("perf: S7b EX4096 t=28(100%弹字) p50 {0:N3} ms（{1:N0} fps）  build {2:N3} (tiles {3:N3} bodies {4:N3} hud {5:N3})  rec {6:N3}  drawn {7}" -f `
        $s7b.steady.p50, (1000.0 / [math]::Max(0.001, $s7b.steady.p50)),
        $s7b.cpu.build_total, $s7b.cpu.build_steady, $s7b.cpu.bodies, $s7b.cpu.build_hud,
        $s7b.cpu.record, $s7b.counters.drawn)
    $s7c = Invoke-PerfRun 's7c_np' 1600 900 $exChart 240 30 28.0 -NoPopup
    Write-Host ("perf: S7c EX4096 t=28(NOPOPUP) p50 {0:N3} ms（{1:N0} fps）  build {2:N3}  rec {3:N3}  gpu {4:N3}  drawn {5}" -f `
        $s7c.steady.p50, (1000.0 / [math]::Max(0.001, $s7c.steady.p50)),
        $s7c.cpu.build_total, $s7c.cpu.record, $s7c.gpu.total, $s7c.counters.drawn)
    $s7d = Invoke-PerfRun 's7d_tr' 1600 900 $exChart 180 10 15.8
    Write-Host ("perf: S7d EX4096 t=15.8过渡 p50 {0:N3} ms（{1:N0} fps）  drawn {2}  ge33 {3}" -f `
        $s7d.steady.p50, (1000.0 / [math]::Max(0.001, $s7d.steady.p50)),
        $s7d.counters.drawn, $s7d.steady.ge33)
    $res = [ordered]@{
        s7a = $s7a; s7b = $s7b; s7c = $s7c; s7d = $s7d
        b7a = $null; b7b = $null; b7c = $null; b7d = $null
    }
    if ($update) {
        Write-Host 'perf: EX4096 冻结：S7a/S7b/S7c 再跑一趟取稳健值…'
        $s7a2 = Invoke-PerfRun 's7_2' 1600 900 $exChart 120 20 $exStart
        $s7b2 = Invoke-PerfRun 's7b_2' 1600 900 $exChart 240 30 28.0
        $s7c2 = Invoke-PerfRun 's7c_2' 1600 900 $exChart 240 30 28.0 -NoPopup
        $res.b7a = New-RobustBlock @($s7a, $s7a2) $TolPct
        $res.b7b = New-RobustBlock @($s7b, $s7b2) $TolPct
        $res.b7c = New-RobustBlock @($s7c, $s7c2) $TolPct
        $res.b7d = New-BaselineBlock $s7d $TolPct
    }
    return $res
}

function Assert-EX4096Suite([System.Collections.ArrayList]$sc, $suite, $sb) {
    $s7a = $suite.s7a; $s7b = $suite.s7b; $s7c = $suite.s7c; $s7d = $suite.s7d
    if ($sb.s7_ex4096 -and $s7a) {
        $ref = $sb.s7_ex4096
        if ($s7a.steady.p50 -gt ([double]$ref.p50_ms * 1.30)) {
            $r = Invoke-PerfRun 's7r' 1600 900 $exChart 120 20 $exStart
            if ($r.steady.p50 -lt $s7a.steady.p50) { $s7a = $r }
        }
        Add-Check $sc 'S7.p50' $s7a.steady.p50 $ref.p50_ms ([double]$ref.p50_ms * 1.30) 'EX4096 t=10 整体变慢'
        Add-Check $sc 'S7.gpu.tot' $s7a.gpu.total $ref.gpu_ref.total ([math]::Max([double]$ref.gpu_ref.total * 1.40, [double]$ref.gpu_ref.total + 0.60)) 'EX4096 t=10 GPU 变贵'
        Add-Check $sc 'S7.build' $s7a.cpu.build_steady $ref.cpu_ref.build_steady ([math]::Max([double]$ref.cpu_ref.build_steady * 1.50, [double]$ref.cpu_ref.build_steady + 0.05)) 'EX4096 t=10 稳态摆砖变贵'
        Add-Check $sc 'S7.vfx' $s7a.cpu.vfx_steady $ref.cpu_ref.vfx_steady ([math]::Max([double]$ref.cpu_ref.vfx_steady * 1.60, [double]$ref.cpu_ref.vfx_steady + 0.03)) 'EX4096 t=10 稳态 vfx 变贵'
        Add-Check $sc 'S7.vram' $s7a.res.vram_mb $ref.res_ref.vram_mb ([double]$ref.res_ref.vram_mb * 1.15 + 32) 'EX4096 t=10 显存上涨'
        Add-Check $sc 'S7.rss' $s7a.res.rss_mb $ref.res_ref.rss_mb ([double]$ref.res_ref.rss_mb * 1.15) 'EX4096 每砖驻留上涨'
    }
    if ($sb.s7b_ex4096_28s -and $s7b) {
        $ref = $sb.s7b_ex4096_28s
        $s7bRecLim = [math]::Max([double]$ref.cpu_ref.record * 1.50, [double]$ref.cpu_ref.record + 0.05)
        $s7bBldLim = [math]::Max([double]$ref.cpu_ref.build_total * 1.35, [double]$ref.cpu_ref.build_total + 0.10)
        if ($s7b.steady.p50 -gt ([double]$ref.p50_ms * 1.30) -or $s7b.cpu.build_total -gt $s7bBldLim -or $s7b.cpu.record -gt $s7bRecLim) {
            $r = Invoke-PerfRun 's7br' 1600 900 $exChart 240 30 28.0
            if ($r.steady.p50 -lt $s7b.steady.p50) { $s7b.steady.p50 = $r.steady.p50 }
            if ($r.cpu.build_total -lt $s7b.cpu.build_total) { $s7b.cpu.build_total = $r.cpu.build_total }
            if ($r.cpu.record -lt $s7b.cpu.record) { $s7b.cpu.record = $r.cpu.record }
            if ($r.gpu.total -lt $s7b.gpu.total) { $s7b.gpu.total = $r.gpu.total }
            if ($r.gpu.scene -lt $s7b.gpu.scene) { $s7b.gpu.scene = $r.gpu.scene }
        }
        Add-Check $sc 'S7b.p50' $s7b.steady.p50 $ref.p50_ms ([double]$ref.p50_ms * 1.30) 'EX4096 100%弹字 p50 变慢'
        Add-Check $sc 'S7b.gpu' $s7b.gpu.total $ref.gpu_ref.total ([math]::Max([double]$ref.gpu_ref.total * 1.40, [double]$ref.gpu_ref.total + 0.40)) 'EX4096 100%弹字 GPU 变贵'
        Add-Check $sc 'S7b.scene' $s7b.gpu.scene $ref.gpu_ref.scene ([math]::Max([double]$ref.gpu_ref.scene * 1.40, [double]$ref.gpu_ref.scene + 0.40)) 'EX4096 100%弹字 scene 变贵'
        Add-Check $sc 'S7b.bldTot' $s7b.cpu.build_total $ref.cpu_ref.build_total $s7bBldLim 'EX4096 100%弹字 build 总耗时变贵'
        Add-Check $sc 'S7b.tiles' $s7b.cpu.build_steady $ref.cpu_ref.build_steady ([math]::Max([double]$ref.cpu_ref.build_steady * 1.45, [double]$ref.cpu_ref.build_steady + 0.04)) 'EX4096 100%弹字 tiles 变贵'
        Add-Check $sc 'S7b.bodies' $s7b.cpu.bodies $ref.cpu_ref.bodies ([math]::Max([double]$ref.cpu_ref.bodies * 1.40, [double]$ref.cpu_ref.bodies + 0.06)) 'EX4096 100%弹字 bodies/弹字环变贵'
        Add-Check $sc 'S7b.hud' $s7b.cpu.build_hud $ref.cpu_ref.build_hud ([math]::Max([double]$ref.cpu_ref.build_hud * 1.60, [double]$ref.cpu_ref.build_hud + 0.03)) 'EX4096 HUD 缓存失效'
        Add-Check $sc 'S7b.bldMax' $s7b.cpu.build_max $ref.cpu_ref.build_max ([math]::Max([double]$ref.cpu_ref.build_max * 2.0, [double]$ref.cpu_ref.build_max + 2.0)) 'EX4096 出现卡顿尖峰'
        Add-Check $sc 'S7b.record' $s7b.cpu.record $ref.cpu_ref.record $s7bRecLim 'EX4096 命令录制变贵'
        Add-Check $sc 'S7b.drawn' $s7b.counters.drawn $ref.counters.drawn ([double]$ref.counters.drawn * 1.15 + 100) 'EX4096 绘制砖数异常变多'
        Add-Check $sc 'S7b.drawnMin' (-$s7b.counters.drawn) (-$ref.counters.drawn) (-100000.0) 'EX4096 绘制砖数暴跌（禁止丢砖）'
        Add-Check $sc 'S7b.instDrw' $s7b.counters.inst_draw $ref.counters.inst_draw ([double]$ref.counters.inst_draw * 1.20 + 8) 'EX4096 批次合并退化'
        Add-Check $sc 'S7b.sprDrw' $s7b.counters.spr_draw $ref.counters.spr_draw 2.0 'EX4096 弹字退回非实例化绘制'
        Add-Check $sc 'S7b.vram' $s7b.res.vram_mb $ref.res_ref.vram_mb ([double]$ref.res_ref.vram_mb * 1.15 + 64) 'EX4096 显存上涨'
        Add-Check $sc 'S7b.rss' $s7b.res.rss_mb $ref.res_ref.rss_mb ([double]$ref.res_ref.rss_mb * 1.15) 'EX4096 内存上涨'
    }
    if ($sb.s7c_ex4096_nopop -and $s7c) {
        $ref = $sb.s7c_ex4096_nopop
        $s7cRecLim = [math]::Max([double]$ref.cpu_ref.record * 1.50, [double]$ref.cpu_ref.record + 0.05)
        $s7cBldLim = [math]::Max([double]$ref.cpu_ref.build_total * 1.45, [double]$ref.cpu_ref.build_total + 0.08)
        if ($s7c.steady.p50 -gt ([double]$ref.p50_ms * 1.30) -or $s7c.cpu.build_total -gt $s7cBldLim -or $s7c.cpu.record -gt $s7cRecLim) {
            $r = Invoke-PerfRun 's7cr' 1600 900 $exChart 240 30 28.0 -NoPopup
            if ($r.steady.p50 -lt $s7c.steady.p50) { $s7c.steady.p50 = $r.steady.p50 }
            if ($r.cpu.build_total -lt $s7c.cpu.build_total) { $s7c.cpu.build_total = $r.cpu.build_total }
            if ($r.cpu.record -lt $s7c.cpu.record) { $s7c.cpu.record = $r.cpu.record }
            if ($r.gpu.total -lt $s7c.gpu.total) { $s7c.gpu.total = $r.gpu.total }
            if ($r.gpu.scene -lt $s7c.gpu.scene) { $s7c.gpu.scene = $r.gpu.scene }
        }
        Add-Check $sc 'S7c.p50' $s7c.steady.p50 $ref.p50_ms ([double]$ref.p50_ms * 1.30) 'EX4096 NOPOPUP p50 变慢'
        Add-Check $sc 'S7c.gpu' $s7c.gpu.total $ref.gpu_ref.total ([math]::Max([double]$ref.gpu_ref.total * 1.40, [double]$ref.gpu_ref.total + 0.30)) 'EX4096 NOPOPUP GPU 变贵'
        Add-Check $sc 'S7c.scene' $s7c.gpu.scene $ref.gpu_ref.scene ([math]::Max([double]$ref.gpu_ref.scene * 1.40, [double]$ref.gpu_ref.scene + 0.30)) 'EX4096 NOPOPUP scene 变贵'
        Add-Check $sc 'S7c.bldTot' $s7c.cpu.build_total $ref.cpu_ref.build_total $s7cBldLim 'EX4096 NOPOPUP build 变贵'
        Add-Check $sc 'S7c.record' $s7c.cpu.record $ref.cpu_ref.record $s7cRecLim 'EX4096 NOPOPUP record 变贵'
        Add-Check $sc 'S7c.drawn' $s7c.counters.drawn $ref.counters.drawn ([double]$ref.counters.drawn * 1.15 + 100) 'EX4096 NOPOPUP 绘制砖数异常变多'
        Add-Check $sc 'S7c.drawnMin' (-$s7c.counters.drawn) (-$ref.counters.drawn) (-100000.0) 'EX4096 NOPOPUP 绘制砖数暴跌（禁止丢砖）'
        Add-Check $sc 'S7c.instDrw' $s7c.counters.inst_draw $ref.counters.inst_draw ([double]$ref.counters.inst_draw * 1.20 + 8) 'EX4096 NOPOPUP 批次合并退化'
    }
    if ($sb.s7d_ex4096_trans -and $s7d) {
        $ref = $sb.s7d_ex4096_trans
        Add-Check $sc 'S7d.drawnMin' (-$s7d.counters.drawn) (-$ref.counters.drawn) (-10000.0) 'EX4096 t=15.8 过渡段未正常绘制砖块'
        Add-Check $sc 'S7d.ge33' $s7d.steady.ge33 $ref.steady.ge33 ([double]$ref.steady.ge33 + 2) 'EX4096 t=15.8 过渡段卡顿变多'
    }
}

Push-Location $root
try {
    New-Item -ItemType Directory -Force -Path $tmpDir | Out-Null
    [System.IO.File]::WriteAllText($probe, $probeJson, [System.Text.UTF8Encoding]::new($false))
    [System.IO.File]::WriteAllText($stressProbe, (New-StressProbeJson), [System.Text.UTF8Encoding]::new($false))
    if (-not (Test-Path $exe)) { throw "缺少 exe：$exe（先 .\build.ps1 -Fast）" }

    if ($EX4096 -and -not $Stress) {
        if (-not (Test-Path (Join-Path $root $exChart))) {
            Write-Host ("SKIP: 缺 {0}，EX4096 门禁不跑（该谱 192 MB，不进仓库）" -f $exChart) -ForegroundColor Yellow
            exit 0
        }
        $exSuite = Invoke-EX4096Suite $UpdateBaseline.IsPresent
        if ($UpdateBaseline) {
            $base = if (Test-Path $baselinePath) { Read-PerfJson $baselinePath } else { [ordered]@{} }
            if (-not $base.Contains('stress') -or $null -eq $base['stress']) { $base['stress'] = [ordered]@{} }
            $base['stress']['s7_ex4096'] = $exSuite.b7a
            $base['stress']['s7b_ex4096_28s'] = $exSuite.b7b
            $base['stress']['s7c_ex4096_nopop'] = $exSuite.b7c
            $base['stress']['s7d_ex4096_trans'] = $exSuite.b7d
            $base['stress']['s7_meta'] = [ordered]@{ width = 1600; height = 900; frames = 120; skip = 20; start = $exStart; probe = $exChart + '（EX4096 t=10）' }
            $base['stress']['s7b_meta'] = [ordered]@{ width = 1600; height = 900; frames = 240; skip = 30; start = 28.0; probe = $exChart + '（EX4096 t=28 100%弹字）' }
            $base['stress']['s7c_meta'] = [ordered]@{ width = 1600; height = 900; frames = 240; skip = 30; start = 28.0; probe = $exChart + '（EX4096 t=28 NOPOPUP）' }
            $base['stress']['s7d_meta'] = [ordered]@{ width = 1600; height = 900; frames = 180; skip = 10; start = 15.8; probe = $exChart + '（EX4096 t=15.8 过渡段）' }
            ($base | ConvertTo-Json -Depth 8) | Set-Content -Path $baselinePath -Encoding utf8
            Write-Host 'OK: EX4096 四场景基线已冻结 -> tests\perf_baseline.json' -ForegroundColor Green
            exit 0
        }
        if (-not (Test-Path $baselinePath)) { throw "缺少基线 tests\perf_baseline.json（先跑 -EX4096 -UpdateBaseline）" }
        $b = Read-PerfJson $baselinePath
        if (-not $b.stress -or -not $b.stress.s7b_ex4096_28s) { throw "基线缺少 EX4096 四场景块（先跑 -EX4096 -UpdateBaseline）" }
        $sc = [System.Collections.ArrayList]::new()
        Assert-EX4096Suite $sc $exSuite $b.stress
        Write-Host 'perf: EX4096 专项门禁明细'
        Write-CheckTable $sc
        $exFail = @($sc | Where-Object { -not $_.ok })
        if ($exFail.Count -gt 0) {
            Write-Host ("FAIL: EX4096 {0} 项超限 —— {1}" -f $exFail.Count, (($exFail | ForEach-Object { $_.name }) -join ', ')) -ForegroundColor Red
            exit 1
        }
        Write-Host ("OK: EX4096 专项门禁通过（{0} 项全绿）" -f $sc.Count) -ForegroundColor Green
        exit 0
    }

    $r1 = Invoke-PerfRun 'a' 1600 900 $probe $Frames $Skip $Start
    Write-Host ("perf: p50 {0:N3} ms  p99 {1:N3}  ge16 {2}  gpu total {3}  ({4}, 1600x900)" -f `
        $r1.steady.p50, $r1.steady.p99, $r1.steady.ge16,
        $(if ($r1.gpu) { "{0:N3}" -f $r1.gpu.total } else { "n/a" }), $r1.adapter)
    if ($r1.gpu) {
        Write-Host ("perf: gpu 段 | scene {0:N3}  post {1:N3} (bloom {2:N3})  hud {3:N3}" -f `
            $r1.gpu.scene, $r1.gpu.post, $r1.gpu.bloom, $r1.gpu.hud)
    }
    if ($r1.cpu) {
        Write-Host ("perf: cpu 段 | build {0:N3}（稳态，已剔冷启动帧）  vfx {1:N3}  hud {2:N3}" -f `
            $r1.cpu.build_steady, $r1.cpu.vfx_steady, $r1.cpu.build_hud)
    }
    if ($r1.res) {
        Write-Host ("perf: 资源 | upload {0:N1} KB/f ({1} tex)  显存 {2} / {3} MB  主机 {4} MB" -f `
            $r1.res.upload_kb, $r1.res.up_tex, $r1.res.vram_mb, $r1.res.vram_cap, $r1.res.rss_mb)
    }
    if ($r1.boot_ms) { Write-Host ("perf: 启动→首帧 {0} ms" -f $r1.boot_ms) }

    # ⑦ --bench：纯 CPU 求值，三次取最小（1 次 ~0.3 s，含启动 ~1 s）
    $benchUs = $null
    if ($r1.res -or $r1.gpu) {
        $us = @()
        foreach ($t in @('b1', 'b2', 'b3')) { $us += (Invoke-BenchRun $t $probe) }
        $benchUs = ($us | Measure-Object -Minimum).Minimum
        Write-Host ("perf: bench(AutoPlay+Camera) {0:N3} us/frame（三次取最小：{1}）" -f `
            $benchUs, (($us | ForEach-Object { "{0:N3}" -f $_ }) -join ' / '))
    }

    $stressRun = $null
    $s1 = $null; $s2 = $null; $s3 = $null; $s6 = $null; $s7 = $null; $s8 = @()
    if ($Stress) {
        $s1 = Invoke-PerfRun 's1' 1920 1080 $probe 120 30 6.0
        Write-Host ("perf: S1 1920x1080 p50 {0:N3} ms  gpu total {1:N3}" -f $s1.steady.p50,
            $(if ($s1.gpu) { $s1.gpu.total } else { 0 }))
        $s2 = Invoke-PerfRun 's2' 1600 900 $stressProbe 120 30 20.0 -Fit
        Write-Host ("perf: S2 stress p50 {0:N3} ms  build {1:N3}  drawn {2}/f  instDraw {3}/f" -f `
            $s2.steady.p50, $s2.cpu.build_steady, $s2.counters.drawn, $s2.counters.inst_draw)
        $s3 = Invoke-PerfRun 's3' 1600 900 $taskChart 120 30 $taskStart
        Write-Host ("perf: S3 任务谱 p50 {0:N3} ms（{1:N0} fps）  gpu post {2:N3}  显存 {3} MB" -f `
            $s3.steady.p50, (1000.0 / [math]::Max(0.001, $s3.steady.p50)),
            $(if ($s3.gpu) { $s3.gpu.post } else { 0 }), $(if ($s3.res) { $s3.res.vram_mb } else { 0 }))
        # S4/S5：同一探针关掉泛光 / 关掉整条滤镜链，差值就是这两层的真实代价。
        #   判据用它（costFilter / costBloom），比"总帧时"更能说明"优化到底省了多少"。
        $s4 = Invoke-PerfRun 's4' 1600 900 $probe $Frames $Skip $Start -NoBloom
        $s5 = Invoke-PerfRun 's5' 1600 900 $probe $Frames $Skip $Start -NoFilter
        $costBloom = $r1.steady.p50 - $s4.steady.p50
        $costFilter = $r1.steady.p50 - $s5.steady.p50
        # 6.687：S6 = **稳态**（跳过 4000 帧再量 4800 帧）。这条必须单独有，因为前 10–15 s
        #   显卡还压在低频档：主块（240/60）量到的 p50 1.15 ms 里有一大半是"钟还没提上来",
        #   真正跑图的成本是 0.6 ms 量级。只看冷机段会让优化被噪声吞掉、也会把门禁冻在低频档。
        $s6 = Invoke-PerfRun 's6' 1600 900 $probe 4800 4000 $Start
        Write-Host ("perf: S6 稳态 p50 {0:N3} ms（{1:N0} fps，跳过 4000 帧后量 4800 帧）" -f `
            $s6.steady.p50, (1000.0 / [math]::Max(0.001, $s6.steady.p50)))
        # S7 EX4096（6.690）：砖侧的唯一放大镜。120 帧是因为 [Prof] 每 120 帧才吐一次块，
        #   少于 120 帧拿不到 build/vfx/gpu 分解；120 帧 × 0.38 s ≈ 46 s + 加载 13 s。
        $exSuite = $null
        if (Test-Path (Join-Path $root $exChart)) {
            $exSuite = Invoke-EX4096Suite $UpdateBaseline.IsPresent
            $s7 = $exSuite.s7a
        } else {
            Write-Host ("SKIP: 缺 {0}，S7 不跑（该谱 192 MB，不进仓库）" -f $exChart) -ForegroundColor Yellow
        }
        # S8 滤镜谱（6.690）：三个时刻各跑 120 帧。判 GPU 滤镜趟 / build / 结构性计数（p50 只记录，见下方断言段说明），
        #   与 S7 的砖侧互不重叠 —— 改砖侧代码时这一组必须一动不动。
        if (Test-Path (Join-Path $root $filterChart)) {
            for ($i = 0; $i -lt $filterStarts.Count; ++$i) {
                $r = Invoke-PerfRun ("s8_" + [int]$filterStarts[$i]) 1600 900 $filterChart 120 30 $filterStarts[$i]
                $s8 += $r
                Write-Host ("perf: S8 滤镜谱 t={0,5:N0} s p50 {1:N3} ms（{2:N0} fps）  gpu scene {3:N3}  post {4:N3}  build {5:N3}" -f `
                    $filterStarts[$i], $r.steady.p50, (1000.0 / [math]::Max(0.001, $r.steady.p50)),
                    $(if ($r.gpu) { $r.gpu.scene } else { 0 }), $(if ($r.gpu) { $r.gpu.post } else { 0 }),
                    $(if ($r.cpu) { $r.cpu.build_steady } else { 0 }))
            }
        } else {
            Write-Host ("SKIP: 缺 {0}，S8 不跑" -f $filterChart) -ForegroundColor Yellow
        }
        Write-Host ("perf: 代价分解 | 全开 {0:N3}  关泛光 {1:N3}  关滤镜 {2:N3} → 泛光 {3:N3} ms  滤镜链 {4:N3} ms" -f `
            $r1.steady.p50, $s4.steady.p50, $s5.steady.p50, $costBloom, $costFilter)
        # 6.685：冻结时五个场景各再跑两趟（共三趟），逐字段取稳健值。
        #   单趟冻结会把门禁冻在"运气最好的那一趟"（S3 的 gpu.post 三趟 0.53/0.72/1.34 就是实例）。
        $b1 = $null; $b2 = $null; $b3 = $null; $b4 = $null; $b5 = $null; $b6 = $null; $b7 = $null; $b7b = $null; $b7c = $null; $b7d = $null; $b8 = @()
        if ($UpdateBaseline) {
            Write-Host 'perf: -Stress 冻结：八个场景各再跑两趟（共三趟），逐字段取稳健值…'
            $g1 = @($s1, (Invoke-PerfRun 's1b' 1920 1080 $probe 120 30 6.0), (Invoke-PerfRun 's1c' 1920 1080 $probe 120 30 6.0))
            $g2 = @($s2, (Invoke-PerfRun 's2b' 1600 900 $stressProbe 120 30 20.0 -Fit), (Invoke-PerfRun 's2c' 1600 900 $stressProbe 120 30 20.0 -Fit))
            $g3 = @($s3, (Invoke-PerfRun 's3b' 1600 900 $taskChart 120 30 $taskStart), (Invoke-PerfRun 's3c' 1600 900 $taskChart 120 30 $taskStart))
            $g4 = @($s4, (Invoke-PerfRun 's4b' 1600 900 $probe $Frames $Skip $Start -NoBloom), (Invoke-PerfRun 's4c' 1600 900 $probe $Frames $Skip $Start -NoBloom))
            $g5 = @($s5, (Invoke-PerfRun 's5b' 1600 900 $probe $Frames $Skip $Start -NoFilter), (Invoke-PerfRun 's5c' 1600 900 $probe $Frames $Skip $Start -NoFilter))
            $g6 = @($s6, (Invoke-PerfRun 's6b' 1600 900 $probe 4800 4000 $Start), (Invoke-PerfRun 's6c' 1600 900 $probe 4800 4000 $Start))
            $b1 = New-RobustBlock $g1 $TolPct; $b2 = New-RobustBlock $g2 $TolPct; $b3 = New-RobustBlock $g3 $TolPct
            $b4 = New-RobustBlock $g4 $TolPct; $b5 = New-RobustBlock $g5 $TolPct; $b6 = New-RobustBlock $g6 $TolPct
            if ($null -ne $exSuite) {
                $b7 = $exSuite.b7a; $b7b = $exSuite.b7b; $b7c = $exSuite.b7c; $b7d = $exSuite.b7d
            }
            if ($s8.Count -gt 0) {
                for ($i = 0; $i -lt $s8.Count; ++$i) {
                    $tag = "s8_" + [int]$filterStarts[$i]
                    $gx = @($s8[$i],
                            (Invoke-PerfRun ($tag + 'b') 1600 900 $filterChart 120 30 $filterStarts[$i]),
                            (Invoke-PerfRun ($tag + 'c') 1600 900 $filterChart 120 30 $filterStarts[$i]))
                    $b8 += (New-RobustBlock $gx $TolPct)
                }
            }
            # 代价分解跟着稳健值走，别一边取三趟最小值、一边取单趟
            $costBloom = $r1.steady.p50 - $b4.steady.p50
            $costFilter = $r1.steady.p50 - $b5.steady.p50
        } else {
            $b1 = New-BaselineBlock $s1 $TolPct; $b2 = New-BaselineBlock $s2 $TolPct; $b3 = New-BaselineBlock $s3 $TolPct
            $b4 = New-BaselineBlock $s4 $TolPct; $b5 = New-BaselineBlock $s5 $TolPct
        }
        $stressRun = [ordered]@{
            s1_1080 = $b1
            s2_cpu  = $b2
            s3_task = $b3
            s4_nobloom = $b4
            s5_nofilter = $b5
            s6_steady = $b6
            s7_ex4096 = $b7
            s7b_ex4096_28s = $b7b
            s7c_ex4096_nopop = $b7c
            s7d_ex4096_trans = $b7d
            s8_filters = $b8
            cost    = [ordered]@{ bloom_ms = [math]::Round($costBloom, 3); filter_ms = [math]::Round($costFilter, 3) }
            s1_meta = [ordered]@{ width = 1920; height = 1080; frames = 120; skip = 30; start = 6.0; probe = 'temp\perf\perf_probe.adofai' }
            s2_meta = [ordered]@{ width = 1600; height = 900; frames = 120; skip = 30; start = 20.0; probe = 'temp\perf\stress_probe.adofai（300 砖 + 粒子 + 文字 + AddObject）' }
            s3_meta = [ordered]@{ width = 1600; height = 900; frames = 120; skip = 30; start = $taskStart; probe = $taskChart + '（任务谱 1917 砖 / 1801 事件）' }
            s4_meta = [ordered]@{ width = 1600; height = 900; frames = $Frames; skip = $Skip; start = $Start; probe = 'perf_probe + HYPERORBIT_NOBLOOM=1' }
            s5_meta = [ordered]@{ width = 1600; height = 900; frames = $Frames; skip = $Skip; start = $Start; probe = 'perf_probe + HYPERORBIT_NOFILTER=1' }
            s6_meta = [ordered]@{ width = 1600; height = 900; frames = 4800; skip = 4000; start = $Start; probe = 'perf_probe（稳态：跳过 4000 帧，显卡已提到高频档）' }
            s7_meta = [ordered]@{ width = 1600; height = 900; frames = 120; skip = 20; start = $exStart; probe = $exChart + '（EX4096：67,096,670 砖 / 4,136 事件 / angleData 192 MB）' }
            s8_meta = [ordered]@{ width = 1600; height = 900; frames = 120; skip = 30; start = ($filterStarts -join ','); probe = $filterChart + '（滤镜谱：246 砖 / 20 种滤镜轮换）' }
        }
    }

    if ($UpdateBaseline) {
        # 冻结取三次里 p50 最小的一次：单次冻结会撞上系统负载，实测同一台机器相邻两次能差 ±8%，
        #   直接冻进去就把容差吃掉一半（基线偏高 → 门禁形同虚设）。多跑两趟只在冻结时发生。
        #
        # 但 GPU/CPU/计数器/资源这几组**不能跟着"p50 最好的那趟"走**：它们的抖动跟 p50 不同源。
        #   实测冻进去的一趟 gpu.post 4.936，隔一趟就是 5.736（+16%）——门禁当场顶着 1.25× 的边。
        #   所以这几组取**三趟的中位数**（对单趟抖动稳健），只有 p50/p99/steady 用最好那趟。
        $runs = @($r1)
        foreach ($t in @('u2', 'u3')) {
            $rx = Invoke-PerfRun $t 1600 900 $probe $Frames $Skip $Start
            $runs += $rx
            if ($rx.steady.p50 -lt $r1.steady.p50) { $r1 = $rx }
        }
        Write-Host ("perf: 冻结用最好的一趟 p50 {0:N3} ms（组件量取三趟中位数）" -f $r1.steady.p50)
        $base = [ordered]@{
            note      = '6.681 帧时/资源基线；口径见 tests\perf_check.ps1 头注释。换机器/驱动/分辨率要重冻。'
            exe       = $exe
            adapter   = $r1.adapter
            width     = 1600
            height    = 900
            frames    = $Frames
            skip      = $Skip
            start     = $Start
            probe     = 'temp\perf\perf_probe.adofai（64 砖 + 灰化 + 宽屏 + 电影模糊 + 泛光）'
            bench_us  = $benchUs
            boot_ms   = $r1.boot_ms
            budget    = [ordered]@{
                task_chart    = $taskChart
                target_p50_ms = 1.0
                target_fps    = 1000
                note          = '任务谱对标 ~1000 fps（docs\CURRENT.md）。默认只打印达成率，-Strict 才判红。'
            }
            updated   = (Get-Date).ToString('yyyy-MM-dd')
        }
        $blk = New-BaselineBlock $r1 $TolPct
        $propOf = @{ gpu_ref = 'gpu'; cpu_ref = 'cpu'; counters = 'counters'; res_ref = 'res' }
        foreach ($grp in $propOf.Keys) {
            if ($null -eq $blk[$grp]) { continue }
            $prop = $propOf[$grp]
            foreach ($k in @($blk[$grp].Keys)) {
                $vals = @()
                foreach ($rr in $runs) {
                    $d = $rr.$prop
                    if ($null -ne $d -and $null -ne $d[$k]) { $vals += [double]$d[$k] }
                }
                if ($vals.Count -gt 0) { $blk[$grp][$k] = Get-RobustBase $vals }
            }
        }
        foreach ($kv in $blk.GetEnumerator()) { $base[$kv.Key] = $kv.Value }
        if ($stressRun) { $base['stress'] = $stressRun }
        elseif (Test-Path $baselinePath) {
            $old = Read-PerfJson $baselinePath
            if ($old.Contains('stress')) { $base['stress'] = $old.stress }
        }
        ($base | ConvertTo-Json -Depth 8) | Set-Content -Path $baselinePath -Encoding utf8
        Write-Host ("OK: 基线已重冻 p50={0:N3} ms -> tests\perf_baseline.json" -f $r1.steady.p50) -ForegroundColor Green
        if ($stressRun) { Write-Host 'OK: -Stress 八个场景的基线一并冻结（s1_1080 / s2_cpu / s3_task / s4_nobloom / s5_nofilter / s6_steady / s7_ex4096 / s8_filters + cost）' -ForegroundColor Green }
        exit 0
    }

    if (-not (Test-Path $baselinePath)) {
        throw "缺少基线 tests\perf_baseline.json（先跑 -UpdateBaseline）"
    }
    $b = Read-PerfJson $baselinePath
    if ($b.adapter -ne $r1.adapter -or [int]$b.width -ne 1600 -or [int]$b.height -ne 900 -or
        [int]$b.frames -ne $Frames -or [int]$b.skip -ne $Skip -or [double]$b.start -ne $Start) {
        Write-Host ("SKIP: 基线与本次口径不同（基线 {0} {1}x{2} {3}帧/skip{4}/start{5}，本次 {6} 1600x900 {7}帧/skip{8}/start{9}）" -f `
            $b.adapter, $b.width, $b.height, $b.frames, $b.skip, $b.start, $r1.adapter, $Frames, $Skip, $Start) -ForegroundColor Yellow
        Write-Host 'SKIP: 换机器/驱动/分辨率后没冻结基线，这一项不断言（确认无误后跑 -UpdateBaseline）' -ForegroundColor Yellow
        exit 0
    }

    # ① p50 / 尾部：超了先原样复跑一次取小值（同机抖动、后台进程都可能多吃一两个 3σ 帧）
    #   6.685：原来只对 p50 复跑，p99/p90 一次就判红 → 桌面上开着聊天客户端/任务管理器时几乎必红。
    #   现在三项都触发复跑，且**逐字段取两趟的小值**（噪声只往上加，取小不会掩盖真回退：
    #   真回退两趟都慢，min 仍超限）。gpu/cpu/计数器跟随 p50 较小的那趟，避免混用两趟的组件量。
    $p50Limit = [double]$b.p50_ms * (1.0 + [double]$b.tol_pct / 100.0)
    # 6.690：p99 的绝对余量 0.6 → 1.0 ms。n=180 时 p99 就是"次大值"，任何一个 3 ms 级系统 stutter 都能顶上去：
    #   同一 build 连跑实测 p99 2.09 / 2.21 / 2.96 / 6.43 / 7.53（前两个是稳态，后三个都是单帧），
    #   而 p50 全程 0.95–0.99 一动不动。1.20× 那一侧不动（真回退是整体抬升），只放宽绝对值这一侧。
    $p99Limit = [math]::Max([double]$b.steady.p99 * 1.20, [double]$b.steady.p99 + 1.0)
    $p90Limit = if ($null -ne $b.steady.p90) { [math]::Max([double]$b.steady.p90 * 1.20, [double]$b.steady.p90 + 0.4) } else { [double]::MaxValue }
    # 6.688：GPU 逐趟（scene/post/total）也纳入"复跑取小"。这几项是 timestamp 相减，
    #   设 1.25× 门限是为了抓"翻倍级"真回退，可实测单趟就能 0.48 ↔ 1.04（后台一个剪辑/浏览器
    #   在跑就够），一次判红等于把噪声当回退。噪声只会往上加，取两趟的逐字段小值不会掩盖真回退。
    $GpuLim = {
        param($k, $gb)
        if ($k -eq 'total') { return [math]::Max($gb * 1.25, $gb + 0.90) }
        if ($k -eq 'post') { return [math]::Max($gb * 1.6, $gb + 0.45) }
        return [math]::Max($gb * 1.6, $gb + 0.20)
    }
    $gpuBad = $false
    if ($r1.gpu -and $b.gpu_ref) {
        foreach ($k in @('scene', 'post', 'bloom', 'hud', 'total')) {
            $lim = & $GpuLim $k ([double]$b.gpu_ref[$k])
            if ([double]$r1.gpu[$k] -gt $lim) { $gpuBad = $true }
        }
    }
    # 6.688：超限最多复跑**两次**（共三趟），逐字段取小。
    #   本机实测出现过 p99 6.4 ms 而 p50 只有 0.95、ge16=1 —— 单帧系统级 stutter（Defender / 同机构建进程），
    #   不是渲染路径回退；一次复跑有时两趟都吃到同一个尖刺，两次足够。真回退三趟都慢，min 仍超限。
    for ($try = 0; $try -lt 2; ++$try) {
        $over = ($r1.steady.p50 -gt $p50Limit) -or ($r1.steady.p99 -gt $p99Limit) -or
                ($null -ne $r1.steady.p90 -and $r1.steady.p90 -gt $p90Limit) -or $gpuBad
        if (-not $over) { break }
        Write-Host ("perf: 第 {0} 趟 p50 {1:N3} / p99 {2:N3} / p90 {3:N3} 有超限（{4:N3} / {5:N3} / {6:N3}）{7}，复跑取小值…" -f `
            ($try + 1), $r1.steady.p50, $r1.steady.p99, $r1.steady.p90, $p50Limit, $p99Limit, $p90Limit,
            $(if ($gpuBad) { ' 或 GPU 逐趟有超限' } else { '' })) -ForegroundColor Yellow
        $r2 = Invoke-PerfRun 'b' 1600 900 $probe $Frames $Skip $Start
        $keep = if ($r2.steady.p50 -le $r1.steady.p50) { $r2 } else { $r1 }
        $side = if ($r2.steady.p50 -le $r1.steady.p50) { $r1 } else { $r2 }
        foreach ($k in @('p50', 'mean', 'p90', 'p95', 'p99', 'p999', 'ge16', 'ge33', 'burst')) {
            if ($null -ne $side.steady[$k] -and [double]$side.steady[$k] -lt [double]$keep.steady[$k]) {
                $keep.steady[$k] = [double]$side.steady[$k]
            }
        }
        # GPU 逐趟同样逐字段取小（见上方 $gpuBad 的注释）
        if ($keep.gpu -and $side.gpu) {
            foreach ($k in @('scene', 'post', 'bloom', 'hud', 'total')) {
                if ($null -ne $side.gpu[$k] -and [double]$side.gpu[$k] -lt [double]$keep.gpu[$k]) {
                    $keep.gpu[$k] = [double]$side.gpu[$k]
                }
            }
        }
        $r1 = $keep
        $gpuBad = $false
        if ($r1.gpu -and $b.gpu_ref) {
            foreach ($k in @('scene', 'post', 'bloom', 'hud', 'total')) {
                $lim = & $GpuLim $k ([double]$b.gpu_ref[$k])
                if ([double]$r1.gpu[$k] -gt $lim) { $gpuBad = $true }
            }
        }
        Write-Host ("perf: 复跑后 p50 {0:N3} / p99 {1:N3} / p90 {2:N3}" -f `
            $r1.steady.p50, $r1.steady.p99, $r1.steady.p90) -ForegroundColor Yellow
    }

    $checks = [System.Collections.ArrayList]::new()
    Add-Check $checks 'p50' $r1.steady.p50 $b.p50_ms $p50Limit '看下面 gpu / cpu 段是哪一侧涨的'
    # ② 尾部与卡顿：p99 相对基线 +20%（再给 0.6 ms 绝对余量），卡顿计数只许 +2 / +1
    Add-Check $checks 'p99' $r1.steady.p99 $b.steady.p99 $p99Limit '稳态尾部变胖（不是开机预热：skip 已排除）'
    Add-Check $checks 'ge16' $r1.steady.ge16 $b.steady.ge16 ([double]$b.steady.ge16 + 2) '16 ms 以上帧变多，查 [Prof] hotspots / decoTex'
    Add-Check $checks 'ge33' $r1.steady.ge33 $b.steady.ge33 ([double]$b.steady.ge33 + 1) '33 ms 以上帧变多，通常是纹理/RT 首次创建或流式加载'
    # ②b 抖动与连击（6.681）：p90 是"典型帧"的稳健镜头（不受单帧尖刺支配，std 就不是——实测 std 被一帧 147 ms 顶到 13.6）；
    #     burst 是最长连续 >=16 ms 帧数，ge16=5 可能是 5 次单发，也可能是一次连掉 5 帧，后者才是玩家嘴里的"卡"。
    if ($null -ne $b.steady.p90) {
        Add-Check $checks 'p90' $r1.steady.p90 $b.steady.p90 $p90Limit '典型帧变慢（比 p99 更稳的抖动镜头）'
    }
    if ($null -ne $b.steady.burst) {
        Add-Check $checks 'burst' $r1.steady.burst $b.steady.burst ([double]$b.steady.burst + 1) '连续掉帧变长（连击比单发更伤体感）'
    }
    # ③ GPU 逐趟：post/total 各 +25%；scene/bloom/hud 是 0.0x–0.4 ms 的小量，
    #    实测同一台机器相邻两趟能差到 ±50%（0.38 ↔ 0.60，桌面上开着聊天客户端时甚至 0.87），
    #    用 1.25×/+0.15 判会天天误报。6.685 改成 1.6×/+0.20：这两项只负责抓"翻倍"级的真回退，
    #    细节回退看 post/total 与 [Prof] 逐趟（数值本身小，±20% 在这台机器上不是信号是噪声）。
    if ($r1.gpu -and $b.gpu_ref) {
        foreach ($k in @('scene', 'post', 'bloom', 'hud', 'total')) {
            $gb = [double]$b.gpu_ref[$k]
            # 6.688：post 也按"翻倍级"判（1.6×/+0.45）。段内夹 CPU 空隙 ⇒ 同机同 exe 相邻两趟
            #   实测 1.39 / 2.35 / 2.58 / 2.68（1.9×），1.25× 天天误报；真回退由 gpu.total（1.25×，6.691 起带 +0.90 绝对余量）+ 逐趟 pass 兜底。
            $lim = if ($k -eq 'total') { [math]::Max($gb * 1.25, $gb + 0.90) }
                   elseif ($k -eq 'post') { [math]::Max($gb * 1.6, $gb + 0.45) }
                   else { [math]::Max($gb * 1.6, $gb + 0.20) }
            Add-Check $checks ("gpu." + $k) $r1.gpu[$k] $gb $lim '这一趟变贵了'
        }
    }
    # ④ CPU 帧构建：判据用"剔除冷启动帧"的稳态均值（build/vfx 的裸均值被一帧 ~700 ms 撑大，
    #    对它断言等于什么都没断言）；冷启动那一帧单独用 coldBuild / coldVfx 看是否翻倍。
    if ($r1.cpu -and $b.cpu_ref) {
        Add-Check $checks 'build' $r1.cpu.build_steady $b.cpu_ref.build_steady ([math]::Max([double]$b.cpu_ref.build_steady * 1.30, [double]$b.cpu_ref.build_steady + 0.20)) '稳态摆砖变贵（tiles split 看细分）'
        Add-Check $checks 'vfx' $r1.cpu.vfx_steady $b.cpu_ref.vfx_steady ([math]::Max([double]$b.cpu_ref.vfx_steady * 1.30, [double]$b.cpu_ref.vfx_steady + 0.10)) '稳态特效/纹理准备变贵'
        Add-Check $checks 'coldBuild' $r1.cpu.cold_build $b.cpu_ref.cold_build ([double]$b.cpu_ref.cold_build * 1.60) '冷启动那帧（滤镜链/RT 首次创建）翻车'
        Add-Check $checks 'coldVfx' $r1.cpu.cold_vfx $b.cpu_ref.cold_vfx ([double]$b.cpu_ref.cold_vfx * 1.60) '冷启动 vfx 段翻车'
        Add-Check $checks 'hud' $r1.cpu.build_hud $b.cpu_ref.build_hud ([math]::Max([double]$b.cpu_ref.build_hud * 1.30, 0.30)) 'HUD 构建变贵'
        if ($null -ne $b.cpu_ref.emit_pemit) {
            Add-Check $checks 'emit' $r1.cpu.emit_pemit $b.cpu_ref.emit_pemit ([math]::Max([double]$b.cpu_ref.emit_pemit * 1.30, 0.10)) '并行提交段变贵'
        }
    }
    # ⑤ 结构计数器：机器无关，专抓"每帧多干一点"
    if ($r1.counters -and $b.counters) {
        Add-Check $checks 'decoTex' $r1.counters.deco_tex $b.counters.deco_tex ([double]$b.counters.deco_tex + 2) '每帧新建装饰贴图变多（环带预取那类）'
        Add-Check $checks 'textTex' $r1.counters.text_tex $b.counters.text_tex ([double]$b.counters.text_tex + 3) '文字贴图重建变多'
        Add-Check $checks 'maskRt' $r1.counters.mask_rt $b.counters.mask_rt ([double]$b.counters.mask_rt + 1) '遮罩 RT 变多'
        Add-Check $checks 'grabCopy' $r1.counters.grab_copy $b.counters.grab_copy ([double]$b.counters.grab_copy + 1) '抓屏拷贝变多'
        Add-Check $checks 'drawn' $r1.counters.drawn $b.counters.drawn ([double]$b.counters.drawn * 1.15 + 1) '每帧绘制砖数变多（分块/裁剪退化）'
        Add-Check $checks 'instDraw' $r1.counters.inst_draw $b.counters.inst_draw ([double]$b.counters.inst_draw * 1.15 + 1) '实例绘制调用变多（合批退化）'
        Add-Check $checks 'sprDraw' $r1.counters.spr_draw $b.counters.spr_draw ([double]$b.counters.spr_draw * 1.15 + 1) '精灵绘制调用变多'
        Add-Check $checks 'psoSet' $r1.counters.pso_set $b.counters.pso_set ([double]$b.counters.pso_set * 1.20 + 1) 'PSO 切换变多（状态排序退化）'
        Add-Check $checks 'hudInst' $r1.counters.hud_inst $b.counters.hud_inst ([double]$b.counters.hud_inst * 1.10 + 4) 'HUD 实例数变多'
    }
    # ⑥ 资源侧：上传量、上传张数、显存。帧时不涨而显存涨 = 泄漏或贴图膨胀，
    #    这三项是唯一能看出来的一路（6.680 新加）。
    if ($r1.res -and $b.res_ref) {
        Add-Check $checks 'upload' $r1.res.upload_kb $b.res_ref.upload_kb ([math]::Max([double]$b.res_ref.upload_kb * 1.30, [double]$b.res_ref.upload_kb + 64)) '每帧贴图上传量变多（流式预取变激进/重复上传）'
        Add-Check $checks 'upTex' $r1.res.up_tex $b.res_ref.up_tex ([double]$b.res_ref.up_tex * 1.30 + 4) '上窗内新建贴图张数变多'
        Add-Check $checks 'vram' $r1.res.vram_mb $b.res_ref.vram_mb ([double]$b.res_ref.vram_mb * 1.15 + 32) '进程显存占用涨了（贴图/RT 没回收或尺寸放大）'
        if ($null -ne $b.res_ref.rss_mb) {
            Add-Check $checks 'rss' $r1.res.rss_mb $b.res_ref.rss_mb ([double]$b.res_ref.rss_mb * 1.15 + 96) '主机内存涨了（谱面缓存/贴图 CPU 副本/粒子向量）'
        }
    }
    # ⑦ CPU 纯求值（--bench）：跟显卡无关，代码路径一变就会响
    if ($null -ne $benchUs -and $null -ne $b.bench_us) {
        Add-Check $checks 'benchUs' $benchUs $b.bench_us ([double]$b.bench_us * 1.15 + 0.01) 'AutoPlay+Camera 求值变慢（纯 CPU 路径）'
    }
    # ⑦b 启动→首帧（6.681）：冷启动那一帧里塞着滤镜链/RT/PSO 的首次创建，是"按开游戏多久看见画面"的端到端读数。
    #   实测同一台机器 5014 / 5052 / 5113 / 5236 / 6670 ms（音频解码 4.5 s 占了八成，磁盘/驱动状态一起抖），
    #   所以容差放到 1.5×+500 ms：抓的是"多花两秒"这种真回退，不跟 IO 抖动较劲。
    if ($null -ne $r1.boot_ms -and $null -ne $b.boot_ms) {
        Add-Check $checks 'bootMs' $r1.boot_ms $b.boot_ms ([math]::Max([double]$b.boot_ms * 1.50, [double]$b.boot_ms + 500)) '启动变慢（着色器/PSO/资源初始化退化）'
    }

    Write-Host 'perf: 断言明细（实值 ≤ 限值）'
    Write-CheckTable $checks
    $fail = @($checks | Where-Object { -not $_.ok })

    # Stress 场景（opt-in）：判据同 ②③④⑤ —— p50 只记录不判（换分辨率后绝对值本就不同，靠 gpu/cpu/计数器归因）
    #   S1/S2/S3 在上面 $Stress 段已经跑过，这里复用（早先重复跑一遍，白烧 20 s）。
    $stressFail = @()
    if ($Stress -and $b.stress) {
        $sc = [System.Collections.ArrayList]::new()
        # 6.691：S 场景的 p50 也要"超限复跑一次取小" —— 6.689 那套复跑只覆盖主块。
        #   S3 实测 0.877 / 0.891 / 0.916 / 0.927 / 1.760（单趟 2×，build 0.31→0.38、gpu.total 同期正常），
        #   一次离群不该判红；真回退复跑还是慢，取小也挡不住。
        if ($b.stress.s1_1080 -and $s1 -and $s1.steady.p50 -gt ([double]$b.stress.s1_1080.p50_ms * 1.30)) {
            $s1r = Invoke-PerfRun 's1r' 1920 1080 $probe 120 30 6.0
            if ($s1r.steady.p50 -lt $s1.steady.p50) { $s1 = $s1r }
            Write-Host ("perf: S1 p50 超限，复跑取小后 {0:N3} ms" -f $s1.steady.p50) -ForegroundColor Yellow
        }
        if ($b.stress.s3_task -and $s3 -and $s3.steady.p50 -gt ([double]$b.stress.s3_task.p50_ms * 1.30)) {
            $s3r = Invoke-PerfRun 's3r' 1600 900 $taskChart 120 30 $taskStart
            if ($s3r.steady.p50 -lt $s3.steady.p50) { $s3 = $s3r }
            Write-Host ("perf: S3 p50 超限，复跑取小后 {0:N3} ms" -f $s3.steady.p50) -ForegroundColor Yellow
        }
        # 6.690：S7（EX4096 = 砖侧放大镜）与 S8（滤镜谱 = GPU 滤镜趟）互为对照组；
        #   缺该谱或基线里没这一组就跳过（EX4096 有 192 MB，不一定随仓库带）。
        $pairs = @(
            @('S1-1080', $s1, $b.stress.s1_1080, $true),
            @('S2-cpu', $s2, $b.stress.s2_cpu, $false),
            @('S3-task', $s3, $b.stress.s3_task, $true),
            @('S6-steady', $s6, $b.stress.s6_steady, $true)
        )
        if ($null -ne $exSuite) { Assert-EX4096Suite $sc $exSuite $b.stress }
        foreach ($pair in $pairs) {
            $tag = $pair[0]; $run = $pair[1]; $ref = $pair[2]; $judgeP50 = $pair[3]
            if ($null -eq $ref) { continue }
            # S2 的 p50 不判：fit-all 小场景连着 1080p 那趟跑，实测 1.36 / 1.47 / 2.03 / 2.17（±50%），
            #   它本来就是"看 CPU 段与计数器"的场景；p50 一判就是随机红。S1/S3 稳定（±5%）才判。
            if ($judgeP50) {
                Add-Check $sc ($tag + '.p50') $run.steady.p50 $ref.p50_ms ([double]$ref.p50_ms * 1.30) '整体变慢（该场景 p50 容差放宽到 30%）'
            } else {
                Write-Host ("  ~  {0,-10} p50 {1,6:N3} ms（只记录，不判：该场景 p50 抖动 ±50%）" -f $tag, $run.steady.p50) -ForegroundColor DarkGray
            }
            if ($run.gpu -and $ref.gpu_ref) {
                # 6.688：逐场景只判 gpu.total，gpu.post 只记录。原因：这些场的 post 是"时间戳相减"，
                #   段内夹着 draw 之间的 CPU 空隙 —— CPU 一侧变快/变慢时同一天同一份 exe 的
                #   S2.gpu.post 实测 0.394 / 0.614 / 1.154（3×），而 gpu.total 同期只在 1.6–2.0 之间晃。
                #   只判 post 等于拿"空隙怎么分摊"当回退；total 才是真趟价。S2 连 p50 都不判，同理。
                # 6.691：total 也吃到这份空隙（同一 build 实测 S1 2.965 / 3.669、S6 2.727 / 3.165，基线 3.093 / 2.572，
                #   1.30× 只剩 0.03–0.07 ms 余量，两趟都是贴边绿）→ 统一 max(1.40×, +0.60)，真回退仍是翻倍级。
                Add-Check $sc ($tag + '.gpu.total') $run.gpu.total $ref.gpu_ref.total ([math]::Max([double]$ref.gpu_ref.total * 1.40, [double]$ref.gpu_ref.total + 0.60)) 'GPU 整帧变贵'
                if ($null -ne $run.gpu.post) {
                    Write-Host ("  ~  {0,-10} gpu.post {1,6:N3} ms（只记录，不判：段内夹 CPU 空隙，实测 3× 抖动）" -f $tag, $run.gpu.post) -ForegroundColor DarkGray
                }
            }
            if ($run.cpu -and $ref.cpu_ref) {
                # 6.691：稳态 build 在这些小场景上是 0.05–0.09 ms 量级，1.35× 相对项只有 0.01–0.02 ms 的窗口
                #   （S3-task.build 实测 0.303 / 0.392，基线 0.311 → 上限 0.420 贴边）→ 相对放到 1.50×，并给 +0.05 绝对余量。
                Add-Check $sc ($tag + '.build') $run.cpu.build_steady $ref.cpu_ref.build_steady ([math]::Max([double]$ref.cpu_ref.build_steady * 1.50, [double]$ref.cpu_ref.build_steady + 0.05)) 'CPU 稳态摆砖变贵'
            }
            if ($run.counters -and $ref.counters) {
                # 6.691：EX4096 的 drawn/instDraw/sprDraw 不可判 —— 这张谱只有 2.7 fps，120 帧窗口在谱内跨 40+ s，
                #   4,126 个 Twirl 让"视口里有多少砖"在窗口里翻几倍（同一 build 实测 3/11/1 ↔ 16/17/6）。
                #   这一场判的是**每砖成本**（p50/build/rss），绘制调用数只记录。
                if ($tag -eq 'S7-ex4096') {
                    Write-Host ("  ~  {0,-10} drawn {1,5:N0} / instDraw {2,4:N0} / sprDraw {3,3:N0}（只记录，不判：2.7 fps 下 120 帧跨 40+ s 谱内时间，Twirl 让视口内容翻几倍）" -f `
                        $tag, $run.counters.drawn, $run.counters.inst_draw, $run.counters.spr_draw) -ForegroundColor DarkGray
                } else {
                    Add-Check $sc ($tag + '.drawn') $run.counters.drawn $ref.counters.drawn ([double]$ref.counters.drawn * 1.20 + 2) '每帧绘制砖数变多'
                    Add-Check $sc ($tag + '.instDraw') $run.counters.inst_draw $ref.counters.inst_draw ([double]$ref.counters.inst_draw * 1.20 + 2) '实例绘制调用变多'
                    Add-Check $sc ($tag + '.sprDraw') $run.counters.spr_draw $ref.counters.spr_draw ([double]$ref.counters.spr_draw * 1.20 + 2) '精灵绘制调用变多'
                }
                Add-Check $sc ($tag + '.ge16') $run.steady.ge16 $ref.steady.ge16 ([double]$ref.steady.ge16 + 3) '卡顿帧变多'
            }
            if ($run.res -and $ref.res_ref) {
                Add-Check $sc ($tag + '.vram') $run.res.vram_mb $ref.res_ref.vram_mb ([double]$ref.res_ref.vram_mb * 1.15 + 32) '这个场景的显存涨了'
            }
            # 6.690：EX4096 的 RSS 是"每砖驻留字节 × 67M"的直接读数（现在 12.3 GB）。
            #   砖侧任何新加的每砖数组都会在这里翻倍级现形，只在这一场判（别的场景量级太小，噪声占比高）。
            if ($tag -eq 'S7-ex4096' -and $run.res -and $ref.res_ref.rss_mb) {
                Add-Check $sc ($tag + '.rss') $run.res.rss_mb $ref.res_ref.rss_mb ([double]$ref.res_ref.rss_mb * 1.15) 'EX4096 的每砖驻留涨了（67M 砖 × 结构体，RSS 12 GB 量级）'
            }
        }
        # S8 滤镜谱（6.690 / 6.691 定稿）：三个时刻各一组，判 gpu.total / build / 结构性计数，p50 只记录。
        #   它是"改砖侧代码时不该动的那一侧"的证据：滤镜谱砖侧只有 0.06 ms，任何变化都说明动到了共用路径。
        if ($null -ne $b.stress.s8_filters -and $s8.Count -gt 0) {
            for ($i = 0; $i -lt $s8.Count -and $i -lt $b.stress.s8_filters.Count; ++$i) {
                $ref = $b.stress.s8_filters[$i]
                if ($null -eq $ref) { continue }
                $r8 = $s8[$i]
                $nm = 'S8-t' + [int]$filterStarts[$i]
                # 6.691：这一场的 p50 不可判。滤镜谱只有 246 砖、帧时 0.4–0.9 ms，GPU 队列时有时无，
                #   同一份 exe 实测 t66 0.438 / 0.474 / 1.305、t152 0.660 / 0.701 / 0.342（3–4×），
                #   只有 t236（VHS，post 固定 1.1 ms 压住帧时）稳定 0.906–0.924。
                #   滤镜链到底多贵由 costFilter（主场景"全开 vs 关滤镜"）负责，那项实测 0.077 / 0.086，稳得多。
                Write-Host ("  ~  {0,-10} p50 {1,6:N3} ms（只记录，不判：GPU 队列时有时无，实测 3–4× 抖动；成本看 costFilter）" -f $nm, $r8.steady.p50) -ForegroundColor DarkGray
                if ($r8.gpu -and $ref.gpu_ref) {
                    # 6.691：滤镜谱的 gpu.total 同样夹 CPU 空隙（同一 build 实测 1.35 / 2.13 / 2.74 / 2.84）→ max(1.50×, +0.60)。
                    Add-Check $sc ($nm + '.gpu.total') $r8.gpu.total $ref.gpu_ref.total ([math]::Max([double]$ref.gpu_ref.total * 1.50, [double]$ref.gpu_ref.total + 0.60)) '滤镜趟变贵（这一侧本该一动不动）'
                }
                if ($r8.cpu -and $ref.cpu_ref) {
                    Add-Check $sc ($nm + '.build') $r8.cpu.build_steady $ref.cpu_ref.build_steady ([math]::Max([double]$ref.cpu_ref.build_steady * 1.60, [double]$ref.cpu_ref.build_steady + 0.03)) 'CPU 摆砖变贵'
                }
                # 结构性计数（整数、噪声为零）：滤镜谱的砖侧只有 0.06 ms，动到共用绘制路径时这里先现形。
                if ($r8.counters -and $ref.counters) {
                    Add-Check $sc ($nm + '.drawn') $r8.counters.drawn $ref.counters.drawn ([double]$ref.counters.drawn * 1.20 + 2) '每帧绘制砖数变多（共用路径被改动）'
                    Add-Check $sc ($nm + '.instDraw') $r8.counters.inst_draw $ref.counters.inst_draw ([double]$ref.counters.inst_draw * 1.20 + 2) '实例绘制调用变多'
                    Add-Check $sc ($nm + '.sprDraw') $r8.counters.spr_draw $ref.counters.spr_draw ([double]$ref.counters.spr_draw * 1.20 + 2) '精灵绘制调用变多'
                    Add-Check $sc ($nm + '.ge16') $r8.steady.ge16 $ref.steady.ge16 ([double]$ref.steady.ge16 + 3) '卡顿帧变多'
                }
            }
        }
        # 代价分解（6.681）：同一探针"关泛光/关滤镜"的 p50 差 = 那一层真实成本。
        #   注意它是"省不省得下来"的镜子：cost 变大意味着这层变贵，cost 变小意味着优化真的生效了。
        if ($b.stress.cost) {
            Add-Check $sc 'costFilter' $costFilter $b.stress.cost.filter_ms ([math]::Max([double]$b.stress.cost.filter_ms * 1.30, [double]$b.stress.cost.filter_ms + 0.30)) '滤镜链成本变高（关掉它的收益没有以前大）'
            # 泛光成本在这个探针上只有 0.06 ms 量级，跟 ±0.1 ms 的单趟噪声同阶（实测甚至出过 -0.07），
            #   所以只记录；泛光自身的回退由 ③ 的 gpu.bloom（timestamp 口径，噪声低得多）负责。
            Write-Host ("  i  代价 | 全开 {0:N3} = 基底 {1:N3} + 泛光 {2:N3} + 滤镜链 {3:N3} ms（泛光只记录：与噪声同阶）" -f `
                $r1.steady.p50, ($r1.steady.p50 - $costBloom - $costFilter), $costBloom, $costFilter)
        }
        Write-Host 'perf: -Stress 明细'
        Write-CheckTable $sc
        $stressFail = @($sc | Where-Object { -not $_.ok })
    } elseif ($Stress) {
        Write-Host 'SKIP: 基线里没有 stress 段（先 -Stress -UpdateBaseline）' -ForegroundColor Yellow
    }

    # ⑧ budget（目标判据）：现有断言全是"不比基线慢"，没有"必须达到多少"。
    #   任务谱对标 ~1000 fps 是 docs\CURRENT.md 记着的未达标项；这里只算出差距，
    #   默认不进失败项（否则自检会一直红到达标为止），-Strict 时才判红。
    $budgetFail = @()
    if ($Stress -and $s3 -and $b.budget -and [double]$b.budget.target_p50_ms -gt 0) {
        $target = [double]$b.budget.target_p50_ms
        $got = [double]$s3.steady.p50
        $ratio = $target / [math]::Max(0.001, $got)
        $color = if ($ratio -ge 1.0) { 'Green' } else { 'Yellow' }
        Write-Host ("budget: 任务谱 p50 {0:N3} ms = {1:N0} fps，目标 {2:N0} fps（{3:N3} ms）→ 达成 {4:P0}" -f `
            $got, (1000.0 / $got), [double]$b.budget.target_fps, $target, $ratio) -ForegroundColor $color
        if ($Strict -and $ratio -lt 1.0) {
            $budgetFail += [pscustomobject]@{ name = 'budget.fps' }
        }
    } elseif ($Strict) {
        Write-Host 'SKIP: -Strict 需要 -Stress 才有任务谱数据（budget 判据挂在 S3 上）' -ForegroundColor Yellow
    }

    $allFail = $fail + $stressFail + $budgetFail
    if ($allFail.Count -gt 0) {
        Write-Host ("FAIL: {0} 项超限 —— {1}" -f $allFail.Count, (($allFail | ForEach-Object { $_.name }) -join ', ')) -ForegroundColor Red
        Write-Host 'FAIL: 先按超限项的名字定位（gpu.* = GPU 趟；build/vfx/hud/benchUs = CPU；upload/vram = 资源；drawn/psoSet = 每帧结构量）。' -ForegroundColor Red
        Write-Host 'FAIL: 确认是"该接受的变快/变慢"之后才 -UpdateBaseline 重冻；否则改代码。' -ForegroundColor Red
        exit 1
    }
    Write-Host ("OK: 帧时门禁通过 p50 {0:N3} ms ≤ {1:N3} ms（基线 {2:N3} + {3:N0}%），其余 {4} 项断言全绿" -f `
        $r1.steady.p50, $p50Limit, $b.p50_ms, $b.tol_pct, ($checks.Count - 1)) -ForegroundColor Green
    exit 0
} finally {
    Pop-Location
}
