$ErrorActionPreference = 'Stop'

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

$clang = Find-ClangPP
Write-Host "Using compiler: $clang"

$root = Split-Path -Parent $MyInvocation.MyCommand.Path
$outDir = Join-Path $root 'build'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$outExe = Join-Path $outDir 'HyperOrbit.exe'

$srcs = @(
    (Join-Path $root 'src\main.cpp'),
    (Join-Path $root 'src\chart.cpp'),
    (Join-Path $root 'src\camera.cpp'),
    (Join-Path $root 'src\audio.cpp'),
    (Join-Path $root 'src\keyviewer.cpp'),
    (Join-Path $root 'src\vfx.cpp'),
    (Join-Path $root 'src\renderer.cpp'),
    (Join-Path $root 'src\sysmon.cpp')
)

# shader 生成物同步：src\shaders\*.hlsl 原文 -> src\shaders\gen\*_src.h（只搬运字符串，编译参数不变）
$embed = Join-Path $root 'scripts\embed_shaders.py'
if (Test-Path $embed) {
    $py = Get-Command python -ErrorAction SilentlyContinue
    if ($py) {
        $pyPath = if ($py.Path) { $py.Path } elseif ($py.Definition -and $py.CommandType -eq 'Alias') { $py.Definition } else { $py.Source }
        & $pyPath $embed
        if ($LASTEXITCODE -ne 0) { throw "shader 生成失败（exit $LASTEXITCODE）" }
    } else {
        Write-Host "警告：未找到 python，使用已提交的 src\shaders\gen\*_src.h（改 .hlsl 后需手动同步）"
    }
}

$extraObjs = @()
$rcFile = Join-Path $root 'src\hyperorbit.rc'
$windres = Join-Path (Split-Path -Parent $clang) 'llvm-windres.exe'
if ((Test-Path $rcFile) -and (Test-Path $windres)) {
    $resObj = Join-Path $outDir 'hyperorbit_res.o'
    & $windres -O coff $rcFile $resObj
    if ($LASTEXITCODE -ne 0) { throw "Resource compile failed with exit code $LASTEXITCODE" }
    $extraObjs += $resObj
}

& $clang -std=c++20 -O3 -march=native -DNDEBUG -static -flto -Wall -Wextra -Wno-unused-parameter `
    @srcs @extraObjs `
    -o $outExe `
    -ld3d12 -ldxgi -ld3dcompiler -lole32 -lcomdlg32 -luuid -lgdi32 -luser32 -lshell32 -lwindowscodecs -lwinmm -lpdh -lpsapi

if ($LASTEXITCODE -ne 0) {
    throw "Build failed with exit code $LASTEXITCODE"
}

Write-Host "Built successfully: $outExe"
