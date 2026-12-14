# 重建 OrbitProbe Mod DLL（路径常量变更后必须重编，否则 Mod 仍读旧目录的 cfg/日志）
# 2026-12-15 迁移验证过的编译链：.NET Framework 自带 csc + 游戏 Managed 全部程序集
$ErrorActionPreference = 'Stop'
$root = 'D:\HyperOrbit'
$gameManaged = 'D:\Program Files (x86)\Steam\steamapps\common\A Dance of Fire and Ice\A Dance of Fire and Ice_Data\Managed'
$csc = 'C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe'
$src = Join-Path $root 'tools\orbitprobe\OrbitProbe.cs'
$out = Join-Path $root 'tools\orbitprobe\OrbitProbe.dll'

if (-not (Test-Path $csc)) { throw "找不到 csc：$csc" }
if (-not (Test-Path $gameManaged)) { throw "找不到游戏 Managed 目录：$gameManaged" }

$refs = @()
Get-ChildItem $gameManaged -Filter '*.dll' | Where-Object { $_.Name -notmatch 'I18N|Mono.Security' } | ForEach-Object { $refs += "/r:$($_.FullName)" }

& $csc /nologo /noconfig /nostdlib+ /target:library /out:$out @refs $src
if ($LASTEXITCODE -ne 0) { throw "编译失败（exit=$LASTEXITCODE）" }
Write-Output ("built {0} ({1} bytes)" -f $out, (Get-Item $out).Length)
Write-Output '注意：还要手动同步到游戏 Mods\OrbitProbe\OrbitProbe.dll 才会生效（属游戏目录，需用户许可）'
