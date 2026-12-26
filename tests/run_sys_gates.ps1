# HyperOrbit 全系统回归门禁（无硬上限静态检查 + 10 大系统单元测试 + 综合渲染确定性检查）
param(
    [switch]$Release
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

    & $sysGateExe
    if ($LASTEXITCODE -ne 0) { throw 'sys_gate unit tests failed' }

    # 3. 综合渲染端到端与确定性门禁（两次同刻 --snap 必须逐字节一致）
    $exe = if ($Release) { 'build\HyperOrbit.exe' } else { 'build\HyperOrbit_fast.exe' }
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
        { "floor": 1, "eventType": "SetFilter", "filter": "Invert", "enabled": true, "intensity": 100, "angleOffset": 0 }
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

    $out1 = Join-Path $tmpDir 'snap_a'
    $out2 = Join-Path $tmpDir 'snap_b'
    $prevEap = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    & $exe --snap $probeChart 1.25 $out1 *> $null
    $e1 = $LASTEXITCODE
    & $exe --snap $probeChart 1.25 $out2 *> $null
    $e2 = $LASTEXITCODE
    $ErrorActionPreference = $prevEap
    if ($e1 -ne 0 -or $e2 -ne 0) { throw "render determinism snap failed (exits: $e1, $e2)" }

    $ppm1 = Join-Path $out1 'snap_0.ppm'
    $ppm2 = Join-Path $out2 'snap_0.ppm'
    if (-not (Test-Path $ppm1) -or -not (Test-Path $ppm2)) { throw 'render determinism snap missing ppm output' }
    $h1 = (Get-FileHash $ppm1 -Algorithm SHA256).Hash
    $h2 = (Get-FileHash $ppm2 -Algorithm SHA256).Hash
    if ($h1 -ne $h2) { throw "render determinism check failed: $h1 != $h2" }
    Write-Host ("OK: 渲染端到端与确定性门禁通过 (SHA256={0})" -f $h1.Substring(0, 12)) -ForegroundColor Green
} finally {
    $tmpDir = Join-Path $root 'temp\sys_gate'
    if (Test-Path $tmpDir) { Remove-Item -Force -Recurse $tmpDir -ErrorAction SilentlyContinue }
    Pop-Location
}
