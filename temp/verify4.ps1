$root = 'D:\HyperOrbit'
$exe = "$root\build\HyperOrbit.exe"
$chart = 'D:\HyperOrbit\charts\ex4096\EX4096.adofai'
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

# 2026-12-14 重冻（用户缩放取消上限那一轮）：旧 t53.0d / q1.0c3 是 12-12 的二进制产出的，
# 之后代码又动过（两套旧 exe 都复现不出旧基线，逐字节全 FAIL），所以基线改为
# 本轮改动前的同一份源码编译出的 t53.0e / q1.0c4。判据仍是「5 项逐字节零差」。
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