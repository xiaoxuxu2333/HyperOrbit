# repro_60fps.ps1 —— 对拍总入口：60 fps 真值 → 我方逐帧 → 逐帧 PNG → 数值比对
#
# 默认（不传任何参数）就是台账 6.552 的口径：
#   真值 60 Hz、带像素；我方按同一 1/60 网格逐帧渲染；导出每帧 PNG（真值 / 我方 / 并排）+ 联络表 + mp4；
#   最后跑 cmp14 打印 max|dp| 等数字。
#
# 常用开关：
#   -SkipTruth        真值已在（temp\<Truth>），只重渲我方 + 比对 + 导出
#   -NoPixels         只要数字：真值 nodisk=1（不读像素）、我方 64×64，快一个数量级
#   -NoVideo          不出 mp4（没 ffmpeg 时本来也会跳过）
#   -KeepRaw          保留 6.2 MB/帧的 .raw（默认转完 png 即删）
#   -Fps 30           换帧率（默认 60；framedump 的 dt 门限会自动跟着变）
#   -Chart / -Truth / -From / -To / -Tiles   换谱、换区间、换砖范围
#
# 前提：build\HyperOrbit_fast.exe 已构建（.\build.ps1 -Fast -NoEmbed）；python 带 PIL / numpy。
param(
    [string]$Chart = 'temp\Nintro_lv\N_intro_1loop.adofai',
    [string]$Truth = 'Nintro1_60px',
    [string]$Ours  = 'temp\usr_filt\fx\out_60px',
    [string]$Log   = 'temp\usr_filt\fx\o1_60px.log',
    [string]$Tiles = '0,6',
    [int]$Fps = 60,
    [double]$From = 1.0,
    [double]$To = 3.40,
    [switch]$SkipTruth,
    [switch]$NoPixels,
    [switch]$NoVideo,
    [switch]$KeepRaw,
    [switch]$NoCompare
)
$ErrorActionPreference = 'Stop'
# 目录参数规范化（台账 6.592）：相对路径一律落到 temp\ 下，已带 temp\ 前缀的幂等不重复加。
# 起因：$Ours 原来原样传给 exe，传 "px_ours" 就写到仓库根 D:\HyperOrbit\px_ours，
#   而 temp\px_ours 留着上一轮的旧帧 ⇒ 边界不动、连破坏性探针都"看不出变化"，误判 shader 没生效。
#   $Truth 侧原来硬 Join-Path 'temp'，传 "temp\px_truth" 会拼成 temp\temp\px_truth 报错；这里一并幂等。
function Resolve-TempDir([string]$p) {
    if ([System.IO.Path]::IsPathRooted($p)) { return $p }
    $q = $p -replace '^[.][\\/]+', ''
    if ($q -match '^temp([\\/]|$)') { return $q }
    return (Join-Path 'temp' $q)
}
$Truth = Resolve-TempDir $Truth
$Ours  = Resolve-TempDir $Ours
$Log   = Resolve-TempDir $Log
# run_probe.ps1 内部自己会 Join-Path 'temp' $OutDir，所以传给它时必须剥掉 temp\ 前缀，
# 否则拼成 temp\temp\<name>（台账 6.593 实测踩过：出帧进了 temp\temp\waves_truth，脚本回头找不到）。
$TruthArg = $Truth -replace '^temp[\\/]+', ''
Push-Location (Split-Path -Parent $PSScriptRoot)
try {
    $tdir = $Truth

    if (-not $SkipTruth) {
        # 逐帧落盘：framedump=1 按 rFps 自适应 dt 门限（0.4…2.5 / rFps），所以 60 Hz 的 1/60 步进不会被丢；
        # nodisk=1 = 只推时钟不读像素（只要数字时用）。
        $extra = @("rfps=$Fps", 'framedump=1', "rfrom=$From", "rto=$To", 'coarse=0')
        if ($NoPixels) { $extra += 'nodisk=1' }
        & .\tools\orbitprobe\run_probe.ps1 -Chart $Chart -OutDir $TruthArg -Start 0 -Shots '' -DumpAll 1 `
            -TimeoutSec 300 -Extra $extra

        # 探针返回时 dump 往往还在落盘（实测返回后 frames.csv/r_* 还会继续长），等文件稳定再往下走，
        # 否则会按半截的 r_index.txt 渲出少一半帧、并排图对不上。
        $stable = 0; $last = -1; $t0 = Get-Date
        while ($stable -lt 3 -and ((Get-Date) - $t0).TotalSeconds -lt 180) {
            Start-Sleep -Milliseconds 500
            $n = (Get-ChildItem $tdir -Filter 'r_*.*' -ErrorAction SilentlyContinue).Count
            $f = Join-Path $tdir 'frames.csv'
            if (Test-Path $f) { $n += (Get-Content $f).Count }
            if ($n -eq $last) { $stable++ } else { $stable = 0; $last = $n }
        }
        "真值落盘稳定：r_* 文件 $((Get-ChildItem $tdir -Filter 'r_*.*').Count) 个、frames.csv $((Get-Content (Join-Path $tdir 'frames.csv')).Count) 行"
    }
    # 探针自己也会转一批 png，但常漏尾（实测 145 帧只转出 24 张）；这里统一补转一次（幂等），
    # 之后全流程只认 png，-SkipTruth 复跑也靠这一步把上次剩的 raw 补齐。
    if (Get-ChildItem $tdir -Filter 'r_*.raw' -ErrorAction SilentlyContinue) { python .\tools\raw2png.py --dir $tdir }

    # 时间轴：有像素时用 r_index.txt 的 grabSong（= 实际抓帧的歌内时间，等于 frames.csv 的 t）；
    # 用 vt（请求时间）会让首帧差 ~10 ms、整段对拍系统性错位。只拿数字时用 frames.csv 的 t。
    $times = @()
    $idx = Join-Path $tdir 'r_index.txt'
    if (-not $NoPixels -and (Test-Path $idx)) {
        $times = Get-Content $idx | ForEach-Object {
            if ($_ -match 'grabSong=([\d.]+)') { $Matches[1] }
            else { $p = $_ -split "`t"; if ($p.Count -ge 2) { $p[1] } }
        } | Where-Object { $_ -match '^\d+(\.\d+)?$' }
    }
    if (-not $times) {
        $csv = Join-Path $tdir 'frames.csv'
        if (-not (Test-Path $csv)) { throw "真值缺 $csv" }
        $times = Get-Content $csv | Select-Object -Skip 1 | ForEach-Object { ($_ -split ',')[1] }
    }
    $ts = ($times -join ',')

    # 我方分辨率：有像素时跟真值一致（否则并排图两边缩放不同），只要数字时 64×64 足够
    $w = 64; $h = 64
    if (-not $NoPixels) {
        $res = $null
        $idx = Join-Path $tdir 'r_index.txt'
        if (Test-Path $idx) {
            $res = (Get-Content $idx | Select-Object -First 1) -split "`t" | Where-Object { $_ -match '^\d+x\d+$' } | Select-Object -First 1
        }
        if ($res) { $w, $h = $res -split 'x' } else { $w = 1920; $h = 1080 }
        $free = [math]::Round((Get-PSDrive D).Free / 1GB, 1)
        if (-not $SkipTruth -and $free -lt 3) { throw "D 盘只剩 $free GB，不够落像素（每帧≈6 MB）；先清 temp 或加 -NoPixels" }
    }

    $env:HYPERORBIT_W = "$w"; $env:HYPERORBIT_H = "$h"; $env:HYPERORBIT_TILEPOS = $Tiles
    New-Item -ItemType Directory -Force -Path $Ours | Out-Null
    # 上次多渲的帧留着会跟这一轮的真值帧数对不上（真值帧数每轮有 1~2 帧抖动），先清干净
    Get-ChildItem $Ours -Filter 'snap_*' -ErrorAction SilentlyContinue | Remove-Item -Force
    $timesCsv = Join-Path $Ours 'times.csv'
    Set-Content -LiteralPath $timesCsv -Value $ts -Encoding utf8 -NoNewline
    # 两个流都收进日志：cmp14 要 stderr 的 [TilePos]，每帧的 t 在 stdout 的 Captured/snap 行
    $tRun = Get-Date
    $prevEAP = $ErrorActionPreference; $ErrorActionPreference = 'Continue'
    & .\build\HyperOrbit_fast.exe --snap $Chart $ts $Ours *> $Log
    $ErrorActionPreference = $prevEAP
    # 门禁（台账 6.592）：这次必须真的写出新帧。防两类静默失败——
    #   ① -Ours 落错目录（写出去了但不在这里，读的是旧帧）；② exe 中途失败但日志只写了一半。
    $written = @(Get-ChildItem $Ours -Filter 'snap_*' -ErrorAction SilentlyContinue |
        Where-Object { $_.LastWriteTime -ge $tRun.AddSeconds(-2) })
    if ($written.Count -eq 0) {
        throw "门禁失败：$Ours 下没有本轮新写的 snap_*（渲染输出没落到这个目录）。检查 -Ours=[$Ours] 与 exe 日志 $Log"
    }
    "我方渲染: ${w}x${h}, 目标帧数 $(($ts -split ',').Count), 输出 $Ours（本轮新写 $($written.Count) 帧）"

    if (-not $NoCompare) {
        # 按 log 里的 t 同刻配对（--snap 会在 target 之间继续步进，块序号不可用）
        python .\tools\cmp_tiles.py $tdir $Log $Tiles 0
    }

    # --times 给 4 位小数的目标 t（日志只有 2 位），index.csv / 并排图顶栏用它
    $expArgs = @('.\tools\frame_export.py', '--truth', $tdir, '--ours', $Ours, '--log', $Log, '--times', $timesCsv)
    if ($NoVideo) { $expArgs += '--no-video' }
    if ($KeepRaw) { $expArgs += '--keep-raw' }
    python @expArgs
} finally {
    Pop-Location
}
