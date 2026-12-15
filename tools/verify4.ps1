# HyperOrbit 验收闸门：EX4096 t=53.0 四个参数点 + zoom1.0 t=6.6，逐字节比对冻结基线
#
# 基线版本演进（只列仍然有效的判据）：
#   t53.0      / q1.0      —— 2026-12-10 前，剔除框 80% 时代（已废弃）
#   t53.0c     / q1.0c     —— 2026-12-10 剔除框 100%（已废弃）
#   q1.0c2                 —— 2026-12-11 全砖发光（已废弃）
#   t53.0d     / q1.0c3    —— 2026-12-12 VideoBloom 吃滤镜后的亮部靶（已废弃：6.212/6.213 改了 HOM 分层合成）
#   t53.0e     / q1.0c4    —— 2026-12-14 用改动前同一份源码编译产物重冻，**当前有效**
# 旧目录 D:\HyperOrbit_Doubao 的 t53.0d / q1.0c3 已随 2026-12-15 迁移永久删除，
# 它们在新源码下必然 5/5 False（§52 记录的“基线过期”，不是回归）。
#
# 用法： & '.\tools\verify4.ps1'   （要求 5/5 True；会写 temp\verify4.log，覆盖 temp\v4_* 下的 snap）
$root = 'D:\HyperOrbit'
$exe = "$root\build\HyperOrbit.exe"
$chart = "$root\charts\ex4096\EX4096.adofai"
$env:HYPERORBIT_NOPOPUP = '1'
# 砖块淡入淡出（原版 AnimateTrack/settings 动画）会改变 EX4096 的显隐范围，
# 逐字节回归先把动画关掉（与旧 verify4 同口径）。
$env:HYPERORBIT_NOANIM = '1'
Remove-Item Env:HYPERORBIT_FIT, Env:HYPERORBIT_HUD, Env:HYPERORBIT_W, Env:HYPERORBIT_H -ErrorAction SilentlyContinue
$log = "$root\temp\verify4.log"
"start $(Get-Date -Format HH:mm:ss)" | Set-Content $log

function Snap($tag, $par, $zoom, $t) {
    if ($null -ne $par) { $env:HYPERORBIT_PAR = "$par" } else { Remove-Item Env:HYPERORBIT_PAR -ErrorAction SilentlyContinue }
    if ($null -ne $zoom) { $env:HYPERORBIT_ZOOM = "$zoom" } else { Remove-Item Env:HYPERORBIT_ZOOM -ErrorAction SilentlyContinue }
    $d = "$root\temp\v4_$tag"
    New-Item -ItemType Directory -Force -Path $d | Out-Null
    & $exe --snap $chart $t $d 2>&1 | ForEach-Object { if ($_ -match 'snap 0|snap 1') { "  [$tag] $_" | Add-Content $log } }
    "snap $tag done $(Get-Date -Format HH:mm:ss)" | Add-Content $log
    return (Get-FileHash "$d\snap_0.ppm").Hash
}

$h0 = (Get-FileHash "$root\temp\t53.0e\snap_0.ppm").Hash
$h1 = Snap '1' 1 $null 53.0
$h4 = Snap '4' 4 $null 53.0
$h6 = Snap '6' 6 $null 53.0
$hd = Snap 'D' $null $null 53.0
$hz = Snap 'z1' $null '1.0' 6.6
$hz0 = (Get-FileHash "$root\temp\q1.0c4\snap_0.ppm").Hash

$r = @()
$r += "par1    == 基线 53.0e : $($h1 -eq $h0)"
$r += "par4    == 基线 53.0e : $($h4 -eq $h0)"
$r += "par6    == 基线 53.0e : $($h6 -eq $h0)"
$r += "默认     == 基线 53.0e : $($hd -eq $h0)"
$r += "zoom1.0 == 基线 q1.0c4 : $($hz -eq $hz0)"
$r | Add-Content $log
$r | Write-Output
Remove-Item Env:HYPERORBIT_ZOOM, Env:HYPERORBIT_PAR, Env:HYPERORBIT_NOPOPUP -ErrorAction SilentlyContinue
"end $(Get-Date -Format HH:mm:ss)" | Add-Content $log
