# HyperOrbit 增量并行构建（逐个 TU + .d 依赖 + ccache）
#   .\build.ps1            Release（-O3 -march=native -static -flto，与单命令构建逐字一致），默认走 ccache
#   .\build.ps1 -Fast      Fast 迭代（-O2，无 LTO / 无 -static），产物 build\HyperOrbit_fast.exe，不覆盖 Release
#   .\build.ps1 -Clean     永久删除 build\obj\<preset>（Test-Path 复核）后全量构建
#   .\build.ps1 -NoCache   绕过 ccache，直连 clang（排查"缓存引起的怪问题"用）
#   .\build.ps1 -Jobs N    并行编译进程数，默认 物理核数-1
#   .\build.ps1 -NoEmbed   跳过 assets.pak 嵌入（无素材/无 ffmpeg 的临时调试用；产物不含贴图与音频解码器）
#
# 嵌入包前置：assets\ 里有内置贴图/命中音/Translations.json（tools\extract_adofai_assets.py 导出），
# 且 build\ffmpeg_min.exe、build\ffprobe_min.exe 存在（tools\build_ffmpeg.ps1 生成）。
# 缺任何一项默认直接失败，避免悄悄产出"没贴图、没声音"的 exe。
#
# 编译缓存（ccache 4.x）：
#   目录   D:\HyperOrbit\temp\ccache      （可用 HYPERORBIT_CCACHE_DIR 覆盖）
#   上限   5 GB（CCACHE_MAXSIZE，ccache 自行按 LRU 清理）
#   查看   ccache -s        清空   Remove-Item -Force -Recurse D:\HyperOrbit\temp\ccache
#   配置   CCACHE_DEPEND=1（depend 模式：命中时仍写出 -MMD 依赖文件；不启用 ignore-timestamps 等 sloppy 选项）
param(
    [switch]$Fast,      # 逻辑迭代预设：-O2，无 LTO / 无 -static；产物 build\HyperOrbit_fast.exe，不覆盖 Release
    [switch]$Clean,     # 先删 build\obj\<preset> 与 build\pch\<preset>（永久删除并复核），再全量构建
    [switch]$NoCache,   # 绕过 ccache
    [switch]$NoPch,     # 绕过 PCH（排查"PCH 引起的怪问题"用）
    [switch]$NoEmbed,   # 不做 assets.pak 嵌入（无素材调试用）
    [int]$Jobs = 0      # 并行编译进程数；默认 物理核数-1
)

$ErrorActionPreference = 'Stop'

# ---------------------------------------------------------------- 环境与预设
$root = $PSScriptRoot
$preset = if ($Fast) { 'fast' } else { 'release' }
$jobs = if ($Jobs -gt 0) { $Jobs } else { [Math]::Max(1, [Environment]::ProcessorCount - 1) }

function Find-ClangPP {
    $cmd = Get-Command clang++ -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $wingetDir = Join-Path $env:LOCALAPPDATA 'Microsoft\WinGet\Packages'
    if (Test-Path $wingetDir) {
        $found = Get-ChildItem $wingetDir -Filter 'clang++.exe' -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($found) { return $found.FullName }
    }
    throw "clang++.exe not found. Please install LLVM-MinGW (MartinStorsjo.LLVM-MinGW.UCRT)."
}

function Find-Ccache {
    $cmd = Get-Command ccache -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $wingetDir = Join-Path $env:LOCALAPPDATA 'Microsoft\WinGet\Packages'
    if (Test-Path $wingetDir) {
        $found = Get-ChildItem $wingetDir -Filter 'ccache.exe' -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($found) { return $found.FullName }
    }
    return $null
}

$clang = Find-ClangPP

# ccache：默认启用；-NoCache 直连 clang
$ccache = if ($NoCache) { $null } else { Find-Ccache }
$cacheDir = if ($env:HYPERORBIT_CCACHE_DIR) { $env:HYPERORBIT_CCACHE_DIR } else { 'D:\HyperOrbit\temp\ccache' }
if ($ccache) {
    $env:CCACHE_DIR = $cacheDir
    $env:CCACHE_MAXSIZE = '5G'
    $env:CCACHE_DEPEND = '1'      # depend 模式：命中时仍生成 -MMD 依赖，不做忽略时间戳/忽略编译器
    New-Item -ItemType Directory -Force -Path $cacheDir | Out-Null
}
$ccachePath = if ($ccache) { $ccache } else { $null }

$outDir = Join-Path $root 'build'
$objDir = Join-Path $outDir "obj\$preset"
$pchDir = Join-Path $outDir "pch\$preset"
$logDir = Join-Path $objDir 'log'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null

# 预设参数：release 与原单命令构建逐字一致
if ($Fast) {
    $compileFlags = @('-std=c++20', '-O2', '-march=native', '-DNDEBUG', '-Wall', '-Wextra', '-Wno-unused-parameter')
    $linkFlags = $compileFlags
    $outExe = Join-Path $outDir 'HyperOrbit_fast.exe'
} else {
    $compileFlags = @('-std=c++20', '-O3', '-march=native', '-DNDEBUG', '-static', '-flto=thin', '-Wall', '-Wextra', '-Wno-unused-parameter')
    $ltoCacheDir = Join-Path $root 'temp\lto_cache'
    New-Item -ItemType Directory -Force -Path $ltoCacheDir | Out-Null
    $linkFlags = $compileFlags + @("-Wl,--thinlto-cache-dir=$ltoCacheDir")
    $outExe = Join-Path $outDir 'HyperOrbit.exe'
}
$libs = @('-ld3d12', '-ldxgi', '-ld3dcompiler', '-lole32', '-lcomdlg32', '-luuid', '-lgdi32', '-luser32',
    '-lshell32', '-lwindowscodecs', '-lwinmm', '-lpdh', '-lpsapi')
$srcs = [ordered]@{
    'main'            = 'src\systems\flow\main.cpp'
    'chart'           = 'src\systems\track\chart.cpp'
    'chart_util'      = 'src\systems\track\chart_util.cpp'
    'chart_filter_map' = 'src\systems\track\chart_filter_map.cpp'
    'chart_events'    = 'src\systems\track\chart_events.cpp'
    'sysmon'          = 'src\sysmon.cpp'
    'assets'          = 'src\assets.cpp'
    'camera'          = 'src\systems\camera\camera.cpp'
    'audio'           = 'src\systems\audio\audio.cpp'
    'time'            = 'src\systems\time\time.cpp'
    'planet'          = 'src\systems\planet\planet.cpp'
    'flow'            = 'src\systems\flow\flow.cpp'
    'app_bench'       = 'src\systems\flow\app_bench.cpp'
    'app_render'      = 'src\systems\flow\app_render.cpp'
    'win32_window'    = 'src\systems\input\win32_window.cpp'
    'keyviewer'       = 'src\systems\input\keyviewer.cpp'
    'keymap'          = 'src\systems\input\keymap.cpp'
    'async_input'     = 'src\systems\input\async_input.cpp'
    'vfx'             = 'src\systems\post\vfx.cpp'
    'renderer'        = 'src\systems\render\renderer.cpp'
    'renderer_build'  = 'src\systems\render\renderer_build.cpp'
    'renderer_record' = 'src\systems\render\renderer_record.cpp'
}
# 事件 TU：src\events\*.cpp，一个事件一个文件，文件名即 TU 名。新增事件不用改本脚本。
$tuRel = [ordered]@{}
foreach ($name in $srcs.Keys) { $tuRel[$name] = $srcs[$name] }
$eventDir = Join-Path $root 'src\events'
if (Test-Path -LiteralPath $eventDir) {
    foreach ($f in (Get-ChildItem -LiteralPath $eventDir -Filter '*.cpp' | Sort-Object Name)) {
        $tuRel[$f.BaseName] = "src\events\$($f.Name)"
    }
}
# 滤镜 TU：src\filters\*.cpp，一个滤镜一个文件，文件名即 FilterType 名（6.559）。
$filterDir = Join-Path $root 'src\filters'
if (Test-Path -LiteralPath $filterDir) {
    foreach ($f in (Get-ChildItem -LiteralPath $filterDir -Filter '*.cpp' | Sort-Object Name)) {
        $tuRel[$f.BaseName] = "src\filters\$($f.Name)"
    }
}

Write-Host "HyperOrbit build | preset=$preset | jobs=$jobs | compiler=$clang"
if ($ccachePath) { Write-Host "ccache: $ccachePath  (dir=$cacheDir, max=5G, depend=1)" } else { Write-Host "ccache: OFF" }

if ($Clean) {
    if (Test-Path $objDir) { Remove-Item -Path $objDir -Force -Recurse }
    if (Test-Path $pchDir) { Remove-Item -Path $pchDir -Force -Recurse }
    "obj dir removed -> Test-Path = $(Test-Path $objDir) | pch dir removed -> Test-Path = $(Test-Path $pchDir)"
}
New-Item -ItemType Directory -Force -Path $logDir | Out-Null

$t0 = Get-Date

# ---------------------------------------------------------------- shader 生成物同步
$embed = Join-Path $root 'scripts\embed_shaders.py'
if (Test-Path $embed) {
    $py = Get-Command python -ErrorAction SilentlyContinue
    if ($py) {
        & python $embed
        if ($LASTEXITCODE -ne 0) { throw "shader 生成失败（exit $LASTEXITCODE）" }
    } else {
        # 2026-12-24：缺 python 时不再静默用旧 gen\*_src.h —— 那会让「改了 .hlsl 却没同步」变成隐形错误。
        throw "缺 python：无法同步 src\shaders\gen\（改过 .hlsl 就会编译到旧 shader）。装 python 后重试，或删掉 scripts\embed_shaders.py 显式放弃同步。"
    }
}

# ---------------------------------------------------------------- 嵌入素材包（assets.pak）
# 内置精灵/贴图/命中音/本地化表 + 最小 ffmpeg 打进 build\pak\assets.pak，构建期以 RCDATA 嵌入 exe。
$packPy = Join-Path $root 'tools\pack_assets.py'
$pakDir = Join-Path $root 'build\pak'
$pakFile = Join-Path $pakDir 'assets.pak'
if ((Test-Path $packPy) -and (-not $NoEmbed)) {
    $py = Get-Command python -ErrorAction SilentlyContinue
    if (-not $py) { throw "未找到 python：无法生成 assets.pak（exe 会没有贴图/命中音）。装 python 或加 -NoEmbed 调试构建" }
    & python $packPy
    if ($LASTEXITCODE -ne 0) {
        throw "assets.pak 打包失败（exit $LASTEXITCODE）。素材缺失见上方提示：tools\extract_adofai_assets.py 导出 assets\，缺 ffmpeg 时先跑 tools\build_ffmpeg.ps1；仅调试可加 -NoEmbed"
    }
} elseif ($NoEmbed) {
    Write-Host "  -NoEmbed：跳过 assets.pak（产物不含嵌入贴图/命中音/ffmpeg）"
}

# ---------------------------------------------------------------- 资源
$rcFile = Join-Path $root 'src\hyperorbit.rc'
$windres = Join-Path (Split-Path -Parent $clang) 'llvm-windres.exe'
$resObj = Join-Path $objDir 'hyperorbit_res.o'
if ((Test-Path $rcFile) -and (Test-Path $windres)) {
    $needRes = (-not (Test-Path $resObj)) -or ((Get-Item $rcFile -Force).LastWriteTimeUtc -gt (Get-Item $resObj -Force).LastWriteTimeUtc)
    if ($needRes) {
        & $windres -O coff $rcFile $resObj
        if ($LASTEXITCODE -ne 0) { throw "Resource compile failed with exit code $LASTEXITCODE" }
    }
}

$pakObj = Join-Path $objDir 'assets_res.o'
if ((-not $NoEmbed) -and (Test-Path $pakFile) -and (Test-Path $windres)) {
    $pakRc = Join-Path $pakDir 'assets_res.rc'
    Set-Content -LiteralPath $pakRc -Value 'ASSETPAK RCDATA "assets.pak"' -Encoding ascii
    $needPak = (-not (Test-Path $pakObj)) -or ((Get-Item $pakFile -Force).LastWriteTimeUtc -gt (Get-Item $pakObj -Force).LastWriteTimeUtc)
    if ($needPak) {
        & $windres -I $pakDir -O coff $pakRc $pakObj
        if ($LASTEXITCODE -ne 0) { throw "assets.pak 资源编译失败（exit $LASTEXITCODE）" }
    }
}

# ---------------------------------------------------------------- 依赖判定（.d 由 -MMD 生成，含 .h/.inl）
function Test-NeedRebuild {
    param([string]$Obj, [string]$Dep)
    if (-not (Test-Path -LiteralPath $Obj)) { return $true }
    if (-not (Test-Path -LiteralPath $Dep)) { return $true }
    $objTime = (Get-Item -LiteralPath $Obj -Force).LastWriteTimeUtc
    $raw = Get-Content -LiteralPath $Dep -Raw
    $raw = $raw -replace '\\\r?\n', ' '     # 合并续行
    foreach ($tok in ($raw -split '\s+')) {
        if ($tok -eq '') { continue }
        if ($tok.EndsWith(':')) { continue }        # 目标 token（xxx.o:）
        if (-not (Test-Path -LiteralPath $tok)) { return $true }
        if ((Get-Item -LiteralPath $tok -Force).LastWriteTimeUtc -gt $objTime) { return $true }
    }
    return $false
}

# ---------------------------------------------------------------- PCH（仅 renderer TU，与其它 TU 并行生成）
# PCH 只挂 Fast：Fast 的编译时间就是迭代时间，PCH 让 renderer 单编 9.47→7.45（-21%）；
# Release 的增量时间被 LTO 链接（10.7 s 固定地板）主导，PCH 省的 ~1.8 s 不值得牺牲
# renderer 的 ccache 可缓存性（-include-pch 会让 ccache 判 uncacheable，热全量从 11.9 s 掉到 22 s）
$usePch = (-not $NoPch) -and $Fast
$pchProc = $null
$pchSec = 0.0
$pchOut = $null
$pchDep = $null
if ($usePch) {
    New-Item -ItemType Directory -Force -Path $pchDir | Out-Null
    $pchBody = @'
// HyperOrbit PCH（build.ps1 生成物，非仓库源码）：只覆盖 renderer TU 的稳定头
// 与 src\systems\render\renderer_parts\*.inl 前几行 include 对应；改这里的 include 会触发 PCH 重建
#include "systems/render/renderer.h"
#include "config.h"
#include "hud_font.h"

#include <d3dcompiler.h>
#include <wincodec.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>
'@
    $pchH = Join-Path $pchDir 'pch.h'
    $pchOut = Join-Path $pchDir 'pch.pch'
    $pchDep = Join-Path $pchDir 'pch.d'
    $oldPchH = if (Test-Path $pchH) { [IO.File]::ReadAllText($pchH, [System.Text.Encoding]::UTF8) } else { '' }
    if ($oldPchH.TrimEnd() -ne $pchBody.TrimEnd()) { [IO.File]::WriteAllText($pchH, $pchBody, (New-Object System.Text.UTF8Encoding($false))) }
    if (Test-NeedRebuild -Obj $pchOut -Dep $pchDep) {
        # PCH 生成直连 clang（不走 ccache）：-x c++-header 的输出 ccache 无法缓存，
        # 且 ccache 进程在 4~7 s 内会与并行的 vfx/renderer 抢同一缓存目录锁，
        # 实测让 vfx 从 0.2 s 命中退化成 4 s 真编
        $pargs = @()
        $pargs += $compileFlags
        $pargs += @('-I', (Join-Path $root 'src'), '-MMD', '-MF', $pchDep, '-MT', $pchOut, '-x', 'c++-header', $pchH, '-o', $pchOut)
        $pex = $clang
        $script:pchStart = Get-Date
        $pchProc = Start-Process -FilePath $pex -ArgumentList $pargs -NoNewWindow -PassThru `
            -RedirectStandardOutput (Join-Path $logDir 'pch.out.log') -RedirectStandardError (Join-Path $logDir 'pch.err.log')
        $null = $pchProc.Handle
        Write-Host "  PCH   rebuild (async; renderer waits for it)"
    }
}

$need = @()
foreach ($name in $tuRel.Keys) {
    $src = Join-Path $root $tuRel[$name]
    $obj = Join-Path $objDir "$name.o"
    $dep = Join-Path $objDir "$name.d"
    if (Test-NeedRebuild -Obj $obj -Dep $dep) {
        $need += [pscustomobject]@{ Name = $name; Src = $src; Obj = $obj; Dep = $dep }
    }
}

$skipped = $tuRel.Count - $need.Count

# ---------------------------------------------------------------- 并行编译
$filtered = @()
foreach ($task in $need) {
    $logOut = Join-Path $logDir "$($task.Name).out.log"
    $logErr = Join-Path $logDir "$($task.Name).err.log"
    $argList = @()
    if ($ccachePath) { $argList += $clang }     # ccache 包在 clang 前面
    $argList += $compileFlags
    if ($usePch -and ($task.Name -in @('renderer', 'renderer_build', 'renderer_record'))) { $argList += @('-include-pch', $pchOut) }
    $argList += @('-I', (Join-Path $root 'src'))   # 事件 TU 在 src\events\ 下，统一按 src 根寻址
    $argList += @('-MMD', '-MF', $task.Dep, '-MT', $task.Obj, '-c', $task.Src, '-o', $task.Obj)
    $task | Add-Member -NotePropertyName ArgList -NotePropertyValue $argList -Force
    $task | Add-Member -NotePropertyName LogOut -NotePropertyValue $logOut -Force
    $task | Add-Member -NotePropertyName LogErr -NotePropertyValue $logErr -Force
}

$i = 0
$running = @()
$compiled = @()
$failed = $false

while ($i -lt $need.Count -or $running.Count -gt 0) {
    while ($running.Count -lt $jobs -and $i -lt $need.Count) {
        $task = $need[$i]; $i++
        if ($pchProc -and ($task.Name -in @('renderer', 'renderer_build', 'renderer_record'))) {
            $pchProc.WaitForExit()
            if ($pchProc.ExitCode -ne 0) {
                Get-Content (Join-Path $logDir 'pch.err.log') -ErrorAction SilentlyContinue | Select-Object -Last 20 | ForEach-Object { Write-Host "    $_" }
                throw "PCH build failed"
            }
            $pchSec = ((Get-Date) - $script:pchStart).TotalSeconds
            Write-Host ("  PCH   {0,8:N2} s (ready)" -f $pchSec)
            $pchProc = $null
        }
        $exe = if ($ccachePath) { $ccachePath } else { $clang }
        $p = Start-Process -FilePath $exe -ArgumentList $task.ArgList -NoNewWindow -PassThru `
            -RedirectStandardOutput $task.LogOut -RedirectStandardError $task.LogErr
        $null = $p.Handle
        $running += [pscustomobject]@{ Name = $task.Name; Proc = $p; Start = (Get-Date); LogErr = $task.LogErr; LogOut = $task.LogOut }
    }
    if ($running.Count -eq 0) { break }
    Start-Sleep -Milliseconds 80
    $still = @()
    foreach ($r in $running) {
        if ($r.Proc.HasExited) {
            $r.Proc.WaitForExit()
            $sec = ((Get-Date) - $r.Start).TotalSeconds
            if ($r.Proc.ExitCode -ne 0) {
                Write-Host ("  FAIL  {0}  {1:N1} s" -f $r.Name, $sec) -ForegroundColor Red
                Get-Content $r.LogErr -ErrorAction SilentlyContinue | Select-Object -Last 25 | ForEach-Object { Write-Host "    $_" }
                $failed = $true
            } else {
                $w = (Get-Content $r.LogErr -ErrorAction SilentlyContinue | Select-String -Pattern 'warnings? generated|warning:').Count
                Write-Host ("  CC    {0,-10} {1,6:N2} s{2}" -f $r.Name, $sec, $(if ($w) { "  ($w 条警告/行)" } else { "" }))
                $compiled += [pscustomobject]@{ Name = $r.Name; Sec = $sec }
            }
        } else {
            $still += $r
        }
    }
    $running = $still
}

if ($failed) { throw "Build failed" }

# ---------------------------------------------------------------- 链接（有变更才做）
$objs = @()
foreach ($name in $tuRel.Keys) { $objs += (Join-Path $objDir "$name.o") }
if (Test-Path $resObj) { $objs += $resObj }
if ((-not $NoEmbed) -and (Test-Path $pakObj)) { $objs += $pakObj }

$needLink = $true
if ((Test-Path $outExe) -and ($compiled.Count -eq 0) -and ($need.Count -eq 0)) {
    $exeTime = (Get-Item -LiteralPath $outExe -Force).LastWriteTimeUtc
    $needLink = $false
    foreach ($o in $objs) {
        if (-not (Test-Path -LiteralPath $o)) { $needLink = $true; break }
        if ((Get-Item -LiteralPath $o -Force).LastWriteTimeUtc -gt $exeTime) { $needLink = $true; break }
    }
    if ((-not $needLink) -and $NoEmbed -and ((Get-Item -LiteralPath $outExe -Force).Length -ge 20MB)) {
        $needLink = $true
    }
}
if ($need.Count -gt 0) { $needLink = $true }

$linkSec = 0.0
if ($needLink) {
    foreach ($o in $objs) { if (-not (Test-Path -LiteralPath $o)) { throw "missing object: $o" } }
    $tl = Get-Date
    & $clang @linkFlags @objs -o $outExe @libs
    if ($LASTEXITCODE -ne 0) { throw "Build failed with exit code $LASTEXITCODE" }
    $linkSec = ((Get-Date) - $tl).TotalSeconds
    Write-Host ("  LINK  {0,10:N2} s" -f $linkSec)
} else {
    Write-Host ("  LINK  {0,10}" -f "skip (exe up-to-date)")
}

# ---------------------------------------------------------------- 汇总
$total = ((Get-Date) - $t0).TotalSeconds
$compiledText = if ($compiled.Count -gt 0) { ($compiled | ForEach-Object { "$($_.Name) $([math]::Round($_.Sec,2))s" }) -join ', ' } else { '无' }
Write-Host ""
Write-Host ("preset={0}  compiled={1}  skipped={2}  link={3}  total={4:N2}s" -f $preset, $compiled.Count, $skipped, $($(if ($needLink) { "yes" } else { "no" }) + " " + [math]::Round($linkSec, 2) + "s"), $total)
if ($compiledText -ne '无') { Write-Host "  compiled: $compiledText" }
if ($usePch) { Write-Host ("pch: {0}" -f $(if ($pchSec -gt 0) { "rebuilt {0:N2}s" -f $pchSec } else { 'reused' })) }
if ($ccachePath) {
    $st = (& $ccachePath -s 2>&1 | Select-Object -First 3) -join ' | '
    Write-Host ("ccache totals: {0}" -f ($st -replace '\s+', ' '))
}
# 嵌入包自检：带嵌入的产物不可能只有几 MB；小了说明 pak 没进链接（例如 rc 编译被跳过）
if ((-not $NoEmbed) -and (Test-Path $outExe)) {
    $mb = (Get-Item -LiteralPath $outExe).Length / 1MB
    if ($mb -lt 20) {
        throw ("产物只有 {0:N2} MB，说明 assets.pak 没嵌进去（预期 >=20 MB）。检查 build\pak\assets.pak 与 assets_res.o" -f $mb)
    }
    Write-Host ("embedded pak: yes ({0:N2} MB exe)" -f $mb)
}
Write-Host "Built successfully: $outExe"
