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
