# HyperOrbit 全系统回归门禁（无硬上限静态检查 + 10 大系统单元测试 + 综合渲染确定性 + 冻结帧像素基线）
#   .\tests\run_sys_gates.ps1             用 build\HyperOrbit_fast.exe
#   .\tests\run_sys_gates.ps1 -Release    用 build\HyperOrbit.exe
#   .\tests\run_sys_gates.ps1 -UpdateHash 重冻 tests\render_hash.txt（只在确认过画面该变之后用）
param(
    [switch]$Release,
    [switch]$UpdateHash
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Push-Location $root
try {
    # 1. 静态无硬上限门禁
    python tests\check_no_caps.py
    if ($LASTEXITCODE -ne 0) { throw 'check_no_caps failed' }

    # 2. 查找 clang++ 并链接 build\obj\<preset>\*.o 编译 tests\sys_gate.cpp
    function Find-ClangPP {
        $cmd = Get-Command clang++ -ErrorAction SilentlyContinue
        if ($cmd) { return $cmd.Source }
        $wingetDir = Join-Path $env:LOCALAPPDATA 'Microsoft\WinGet\Packages'
        if (Test-Path $wingetDir) {
            $found = Get-ChildItem $wingetDir -Filter 'clang++.exe' -Recurse -ErrorAction SilentlyContinue | Select-Object -First 1
            if ($found) { return $found.FullName }
        }
        throw 'clang++.exe not found'
    }

    $preset = if ($Release) { 'release' } else { 'fast' }
    $objDir = Join-Path $root "build\obj\$preset"
    if (-not (Test-Path $objDir)) { throw "missing obj dir: $objDir (run build.ps1 first)" }

    $clang = Find-ClangPP
    # 仅取 build.ps1 $srcs 登记的 TU 对应的 .o（避免 build\obj 下旧名残留 .o 冲突）
    $buildLines = Get-Content (Join-Path $root 'build.ps1')
    $validNames = [System.Collections.Generic.HashSet[string]]::new([System.StringComparer]::OrdinalIgnoreCase)
    $inSrcs = $false
    foreach ($ln in $buildLines) {
        if ($ln -match '^\$srcs\s*=\s*\[ordered\]@\{') { $inSrcs = $true; continue }
        if ($inSrcs) {
            if ($ln -match '^\}') { break }
            if ($ln -match "^\s*'([^']+)'\s*=") {
                $k = $Matches[1]
                if ($k -ne 'main' -and $k -ne 'rc') { [void]$validNames.Add($k) }
            }
        }
    }
    foreach ($dir in @('src\events', 'src\filters')) {
        Get-ChildItem (Join-Path $root $dir) -Filter '*.cpp' | ForEach-Object { [void]$validNames.Add($_.BaseName) }
    }
    $objs = Get-ChildItem $objDir -Filter '*.o' | Where-Object { $validNames.Contains($_.BaseName) } | ForEach-Object { $_.FullName }
    $sysGateExe = Join-Path $root 'build\sys_gate.exe'
    $libs = @('-ld3d12', '-ldxgi', '-ld3dcompiler', '-lole32', '-lcomdlg32', '-luuid', '-lgdi32', '-luser32',
        '-lshell32', '-lwindowscodecs', '-lwinmm', '-lpdh', '-lpsapi')
    $flags = @('-std=c++20', '-O2', '-DNDEBUG', '-Isrc', 'tests\sys_gate.cpp', '-o', $sysGateExe) + $objs + $libs
    & $clang @flags
    if ($LASTEXITCODE -ne 0) { throw 'sys_gate compile/link failed' }

    # 失败时必须把断言行回显出来：外层常以 `| Select-Object -Last N` 收尾，而 sys_gate 会刷几十行
    #   [Load ...]，GATE FAIL 会被挤出 tail —— 所以这里留日志并在末尾重打一遍。
    $gateLog = Join-Path $root 'temp\sys_gate_out.txt'
    & $sysGateExe *>&1 | Set-Content -LiteralPath $gateLog -Encoding utf8
    $gateRc = $LASTEXITCODE
    Get-Content -LiteralPath $gateLog | ForEach-Object { Write-Host $_ }
    if ($gateRc -ne 0) {
        $fails = @(Select-String -LiteralPath $gateLog -Pattern '\[GATE FAIL\]' | ForEach-Object { $_.Line })
        Write-Host ''
        Write-Host "==== sys_gate: $($fails.Count) assertion failure(s) ===="
        foreach ($f in $fails) { Write-Host "  $f" }
        Write-Host "==== full log: temp\sys_gate_out.txt ===="
        throw "sys_gate unit tests failed ($($fails.Count) assertion(s))"
    }
    & $sysGateExe

    # 3. 综合渲染端到端：同一 build 连跑两次，同刻 --snap 必须逐字节一致（无非确定性）
    # 4. 6.677 冻结帧像素基线：把哈希钉进 tests\render_hash.txt。
    #    只做"自己跟自己"比的话，性能优化里最常见的降精度 / 近似 / 少跑一趟全部静默通过；
    #    探针谱因此带上滤镜链（灰化 + 宽屏 + 电影模糊 + Invert）和一发泛光，正好覆盖会被动的那层。
    #    适配器 / 分辨率 / 预设对不上时这一项跳过并提示重冻（哈希跟 GPU 与驱动走，不是到处都成立）。
    $exe = if ($Release) { 'build\HyperOrbit.exe' } else { 'build\HyperOrbit_fast.exe' }
    $preset = if ($Release) { 'release' } else { 'fast' }
    $tmpDir = Join-Path $root 'temp\sys_gate'
    New-Item -ItemType Directory -Force -Path $tmpDir | Out-Null
    $probeChart = Join-Path $tmpDir 'render_probe.adofai'
    $probeJson = @'
{
    "angleData": [0, 0, 0, 0, 0, 0, 0, 0],
    "settings": { "version": 13, "bpm": 120, "countdownTicks": 0, "separateCountdownTime": true },
    "actions": [
        { "floor": 1, "eventType": "MoveTrack", "startTile": [3, "ThisTile"], "endTile": [3, "ThisTile"], "duration": 0, "scale": [200, 0] },
        { "floor": 1, "eventType": "MoveDecorations", "duration": 4, "tag": "ov", "positionOffset": [6, 0], "opacity": 50, "angleOffset": 0, "ease": "Linear" },
        { "floor": 1, "eventType": "MoveDecorations", "duration": 4, "tag": "ov", "positionOffset": [12, 0], "angleOffset": 180, "ease": "Linear", "imageSmoothing": false },
        { "floor": 1, "eventType": "EmitParticle", "tag": "ptc", "count": 64, "angleOffset": 0 },
        { "floor": 1, "eventType": "SetFilter", "filter": "Invert", "enabled": true, "intensity": 100, "angleOffset": 0 },
        { "floor": 1, "eventType": "SetFilter", "filter": "Grayscale", "enabled": true, "intensity": 100, "angleOffset": 0 },
        { "floor": 1, "eventType": "SetFilterAdvanced", "filter": "CameraFilterPack_TV_WideScreenHorizontal", "enabled": true, "disableOthers": false, "duration": 0, "ease": "Linear", "targetType": "Camera", "plane": "Foreground", "targetTag": "", "filterProperties": "\"filter_Size\": 53.45, \"filter_Smooth\": 0", "angleOffset": 0, "eventTag": "" },
        { "floor": 1, "eventType": "SetFilterAdvanced", "filter": "CameraFilterPack_Blur_Movie", "enabled": true, "disableOthers": false, "duration": 0, "ease": "Linear", "targetType": "Camera", "plane": "Foreground", "targetTag": "", "filterProperties": "\"filter_Radius\": 200000, \"filter_Factor\": 20000, \"filter_FastFilter\": 2", "angleOffset": 0, "eventTag": "" },
        { "floor": 1, "eventType": "Bloom", "enabled": true, "threshold": 5, "intensity": 100, "color": "ffffff", "duration": 0, "ease": "Linear", "angleOffset": 0, "eventTag": "" }
    ],
    "decorations": [
        { "floor": 1, "eventType": "AddText", "decText": "<b><i><u><s><color=#f00><alpha=#80>Gate</alpha></color></s></u></i></b>", "position": [0, 2], "depth": -3 },
        { "floor": 1, "eventType": "AddParticle", "tag": "ptc", "autoPlay": true, "maxParticles": 128, "lifeTime": [5, 5], "emissionRate": 10, "size": [15, 15], "depth": -2 },
        { "floor": 1, "eventType": "AddObject", "objectType": "Floor", "trackColorType": "Volume", "trackColor": "000000", "secondaryTrackColor": "ffffff", "depth": -1 },
        { "floor": 1, "eventType": "AddObject", "objectType": "Planet", "planetColorType": "DefaultRed", "depth": 2 }
    ]
}
'@
    [System.IO.File]::WriteAllText($probeChart, $probeJson, [System.Text.UTF8Encoding]::new($false))

    $times = '1.25,2.00'
    $env:HYPERORBIT_W = '1600'
    $env:HYPERORBIT_H = '900'
    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    $out1 = Join-Path $tmpDir 'snap_a'
    $log1 = Join-Path $tmpDir 'snap_a.log'
    & $exe --snap $probeChart $times $out1 *> $log1
    $e1 = $LASTEXITCODE
    $out2 = Join-Path $tmpDir 'snap_b'
    $log2 = Join-Path $tmpDir 'snap_b.log'
    & $exe --snap $probeChart $times $out2 *> $log2
    $e2 = $LASTEXITCODE
    $ErrorActionPreference = $prevEap
    if ($e1 -ne 0 -or $e2 -ne 0) { throw "render determinism snap failed (exits: $e1, $e2)" }

    $adapter = ''
    $bootTxt = Get-Content $log1 -Raw
    $am = [regex]::Match($bootTxt, '\[Snap\] GPU=(.+?)\s+(\d+)x(\d+)')
    if ($am.Success) { $adapter = $am.Groups[1].Value.Trim() }
    if (-not $am.Success) { throw 'snap 输出里没有 [Snap] GPU= 标识行（app_render.cpp 的打印被删了？）' }

    $hashes = [ordered]@{}
    $i = 0
    foreach ($t in $times.Split(',')) {
        $ppm1 = Join-Path $out1 ("snap_{0}.ppm" -f $i)
        $ppm2 = Join-Path $out2 ("snap_{0}.ppm" -f $i)
        if (-not (Test-Path $ppm1) -or -not (Test-Path $ppm2)) { throw "render determinism snap missing ppm output (t=$t)" }
        $h1 = (Get-FileHash $ppm1 -Algorithm SHA256).Hash
        $h2 = (Get-FileHash $ppm2 -Algorithm SHA256).Hash
        if ($h1 -ne $h2) { throw "render determinism check failed at t=$t : $h1 != $h2" }
        $hashes[$t] = $h1
        $i++
    }
    Write-Host ("OK: 渲染确定性门禁通过（两次同刻逐字节一致，{0} 帧，SHA256={1}）" -f `
        $hashes.Count, ($hashes[$times.Split(',')[0]].Substring(0, 12))) -ForegroundColor Green

    $hashFile = Join-Path $PSScriptRoot 'render_hash.txt'
    if ($UpdateHash) {
        $sb = [System.Text.StringBuilder]::new()
        [void]$sb.AppendLine('# 6.677 冻结帧像素基线（tests\run_sys_gates.ps1 断言，-UpdateHash 重冻）')
        [void]$sb.AppendLine('# 探针谱 = temp\sys_gate\render_probe.adofai（8 砖 + 文字 + 粒子 + AddObject + Invert/灰化/宽屏/电影模糊/Bloom）')
        [void]$sb.AppendLine('# 哈希跟 GPU、驱动、分辨率、编译预设走：对不上时门禁跳过这一项并提示重冻，不算红')
        [void]$sb.AppendLine("adapter=$adapter")
        [void]$sb.AppendLine('size=1600x900')
        [void]$sb.AppendLine("preset=$preset")
        foreach ($k in $hashes.Keys) { [void]$sb.AppendLine("t=$k sha256=$($hashes[$k])") }
        [System.IO.File]::WriteAllText($hashFile, $sb.ToString(), [System.Text.UTF8Encoding]::new($false))
        Write-Host ("OK: 冻结帧基线已重冻 -> tests\render_hash.txt（{0} 帧）" -f $hashes.Count) -ForegroundColor Green
    } elseif (-not (Test-Path $hashFile)) {
        throw '缺少 tests\render_hash.txt（先跑一次 .\tests\run_sys_gates.ps1 -UpdateHash）'
    } else {
        $pinned = @{}
        $padapter = ''
        $psize = ''
        $ppreset = ''
        foreach ($ln in Get-Content $hashFile) {
            if ($ln -match '^adapter=(.*)$') { $padapter = $Matches[1].Trim() }
            elseif ($ln -match '^size=(.*)$') { $psize = $Matches[1].Trim() }
            elseif ($ln -match '^preset=(.*)$') { $ppreset = $Matches[1].Trim() }
            elseif ($ln -match '^t=([0-9.]+)\s+sha256=([0-9A-Fa-f]+)$') { $pinned[$Matches[1]] = $Matches[2].ToUpperInvariant() }
        }
        if ($padapter -ne $adapter -or $psize -ne '1600x900' -or $ppreset -ne $preset) {
            Write-Host ("SKIP: 冻结帧基线与本次口径不同（基线 {0} {1} {2}，本次 {3} 1600x900 {4}）" -f `
                $padapter, $psize, $ppreset, $adapter, $preset) -ForegroundColor Yellow
            Write-Host 'SKIP: 这一项不断言（确认画面无误后跑 .\tests\run_sys_gates.ps1 -UpdateHash 重冻）' -ForegroundColor Yellow
        } else {
            foreach ($k in $hashes.Keys) {
                if (-not $pinned.ContainsKey($k)) {
                    throw "冻结帧基线缺 t=$k 这一帧（画面口径变了？确认后用 -UpdateHash 重冻）"
                }
                if ($pinned[$k] -ne $hashes[$k]) {
                    throw ("冻结帧像素变了 t={0}: 基线 {1} != 本次 {2}（不是确定性抖动：两次自比是一致的）" -f `
                        $k, $pinned[$k].Substring(0, 12), $hashes[$k].Substring(0, 12))
                }
            }
            Write-Host ("OK: 冻结帧像素基线通过（{0} 帧与 tests\render_hash.txt 一致）" -f $hashes.Count) -ForegroundColor Green
        }
    }
} finally {
    $tmpDir = Join-Path $root 'temp\sys_gate'
    if (Test-Path $tmpDir) { Remove-Item -Force -Recurse $tmpDir -ErrorAction SilentlyContinue }
    Pop-Location
}
