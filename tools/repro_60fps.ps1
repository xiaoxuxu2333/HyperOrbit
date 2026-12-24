# repro_60fps.ps1 —— 一键复跑台账 6.550 的 60 fps 逐帧对拍（真值 → 我方 → 同刻配对）
#
# 为什么收成脚本：同一串命令曾在台账 6.550 里手抄两遍，改路径就要改两处。
# 现在台账只留一行指针，命令真源只有这里。
#
# 用法：
#   .\tools\repro_60fps.ps1                # 全流程（真值 + 我方 + 比对）
#   .\tools\repro_60fps.ps1 -SkipTruth     # 真值已在 temp\Nintro1_60，只重渲我方 + 比对
#   .\tools\repro_60fps.ps1 -Chart <谱> -Truth <真值目录> -Tiles 0,6
#
# 前提：build\HyperOrbit_fast.exe 已构建（.\build.ps1 -Fast -NoEmbed）；python 与 PIL 可用。
param(
    [string]$Chart = 'temp\Nintro_lv\N_intro_1loop.adofai',
    [string]$Truth = 'temp\Nintro1_60',
    [string]$Out   = 'temp\usr_filt\fx\out_60b',
    [string]$Log   = 'temp\usr_filt\fx\o1_60b.log',
    [string]$Tiles = '0,6',
    [switch]$SkipTruth
)
$ErrorActionPreference = 'Stop'
Push-Location (Split-Path -Parent $PSScriptRoot)
try {
    if (-not $SkipTruth) {
        # 60 Hz 真值：rfps 决定 framedump 的 dt 门限（0.4/rFps…2.5/rFps），nodisk=1 只推时钟不读像素
        & .\tools\orbitprobe\run_probe.ps1 -Chart $Chart -OutDir (Split-Path -Leaf $Truth) -Start 0 -Shots '' -DumpAll 1 `
            -TimeoutSec 180 -Extra 'rfps=60','nodisk=1','framedump=1','rfrom=0','rto=3.40','coarse=0'
    }
    # 我方：把真值 144 个 t 串成一次 --snap（64×64 只为跑得快，位置与分辨率无关）
    $ts = ((Get-Content "$Truth\frames.csv" | Select-Object -Skip 1 | ForEach-Object { ($_ -split ',')[1] }) -join ',')
    $env:HYPERORBIT_W = '64'; $env:HYPERORBIT_H = '64'; $env:HYPERORBIT_TILEPOS = $Tiles
    & .\build\HyperOrbit_fast.exe --snap $Chart $ts $Out 2> $Log
    # 按 log 里的 t 同刻配对（--snap 会在 target 之间继续步进，块序号不可用）
    python .\temp\usr_filt\fx\cmp14.py $Truth $Log $Tiles 0
} finally {
    Pop-Location
}
