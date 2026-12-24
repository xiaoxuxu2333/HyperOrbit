# 构建最小 ffmpeg/ffprobe 到 build\ffmpeg_min.exe / build\ffprobe_min.exe（供 build.ps1 嵌入 exe）
#
#   pwsh tools\build_ffmpeg.ps1            首次构建（约 5 分钟，8 路并行）
#   pwsh tools\build_ffmpeg.ps1 -Force     强制重建
#   pwsh tools\build_ffmpeg.ps1 -Jobs 4    限制并行度
#
# 依赖：llvm-mingw（winget 装的 MartinStorsjo.LLVM-MinGW）、nasm、git-bash、python 无关。
# 产物不入 git（build/ 被忽略），但本脚本入库，任何一次干净克隆都能重造。
#
# 许可：ffmpeg 7.1，LGPL 2.1，--disable-everything 后按需开启（不含 x264 等 GPL 组件）。
param(
    [switch]$Force,
    [int]$Jobs = 8
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $MyInvocation.MyCommand.Path)
$work = Join-Path $root 'temp\ffbuild'
$srcDir = Join-Path $work 'ffmpeg-7.1'
$outFfmpeg = Join-Path $root 'build\ffmpeg_min.exe'
$outFfprobe = Join-Path $root 'build\ffprobe_min.exe'

$ffVersion = '7.1'
$ffUrl = "https://ffmpeg.org/releases/ffmpeg-$ffVersion.tar.xz"
$ffSha = '40973D44970DBC83EF302B0609F2E74982BE2D85916DD2EE7472D30678A7ABE6'
$ffSize = 11011364

if ((-not $Force) -and (Test-Path $outFfmpeg) -and (Test-Path $outFfprobe)) {
    Write-Host "已存在：$outFfmpeg / $outFfprobe（要重建加 -Force）"
    return
}

function ConvertTo-MsysPath {
    param([string]$WinPath)
    $p = $WinPath -replace '\\', '/'
    if ($p -match '^([A-Za-z]):/(.*)$') {
        return "/$($Matches[1].ToLower())/$($Matches[2])"
    }
    return $p
}

# ---------------------------------------------------------------- 工具链定位
$clang = $null
$wingetDir = Join-Path $env:LOCALAPPDATA 'Microsoft\WinGet\Packages'
if (Test-Path $wingetDir) {
    $clang = Get-ChildItem $wingetDir -Filter 'clang++.exe' -Recurse -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -like '*LLVM-MinGW*' } | Select-Object -First 1
}
if (-not $clang) { throw "找不到 llvm-mingw 的 clang++（winget install MartinStorsjo.LLVM-MinGW）" }
$llvmBin = $clang.DirectoryName

$nasm = (Get-Command nasm.exe -ErrorAction SilentlyContinue).Source
if (-not $nasm) { $nasm = Join-Path $env:LOCALAPPDATA 'bin\NASM\nasm.exe' }
if (-not (Test-Path $nasm)) { throw "找不到 nasm：$nasm（winget install NASM.NASM 后会落在这里）" }

$bash = 'D:\Program Files\Git\bin\bash.exe'
if (-not (Test-Path $bash)) {
    $bash = (Get-Command bash.exe -ErrorAction SilentlyContinue).Source
}
if (-not $bash) { throw "找不到 git-bash（ffmpeg 的 Makefile 需要 POSIX shell 与 rm/printf）" }
$gitUsrBin = Join-Path (Split-Path -Parent (Split-Path -Parent $bash)) 'usr\bin'

New-Item -ItemType Directory -Force -Path $work | Out-Null

# ---------------------------------------------------------------- 源码包
$tarPkg = Join-Path $work "ffmpeg-$ffVersion.tar.xz"
$needDownload = $true
if (Test-Path $tarPkg) {
    if ((Get-Item $tarPkg).Length -eq $ffSize -and
        (Get-FileHash $tarPkg -Algorithm SHA256).Hash -eq $ffSha) {
        $needDownload = $false
    } else {
        Remove-Item $tarPkg -Force
    }
}
if ($needDownload) {
    Write-Host "下载 $ffUrl ..."
    $proxy = $env:HYPERORBIT_PROXY
    $req = @{ Uri = $ffUrl; OutFile = $tarPkg; UseBasicParsing = $true }
    if ($proxy) { $req.Proxy = $proxy }
    Invoke-WebRequest @req
    $got = (Get-FileHash $tarPkg -Algorithm SHA256).Hash
    if ((Get-Item $tarPkg).Length -ne $ffSize -or $got -ne $ffSha) {
        throw "源码包校验失败：size=$((Get-Item $tarPkg).Length) sha256=$got（需要 $ffSize / $ffSha）"
    }
}

$workMsys = ConvertTo-MsysPath $work
$srcMsys = ConvertTo-MsysPath $srcDir
$gitUsrBinMsys = ConvertTo-MsysPath $gitUsrBin
$nasmDirMsys = ConvertTo-MsysPath (Split-Path -Parent $nasm)
$nasmMsys = ConvertTo-MsysPath $nasm
$llvmBinMsys = ConvertTo-MsysPath $llvmBin
$bashMsys = ConvertTo-MsysPath $bash

if (-not (Test-Path (Join-Path $srcDir 'configure'))) {
    Write-Host "解包 ..."
    & $bash -lc "cd '$workMsys' && tar xf 'ffmpeg-$ffVersion.tar.xz'"
    if ($LASTEXITCODE -ne 0) { throw "解包失败（tar exit $LASTEXITCODE）" }
}

# ---------------------------------------------------------------- configure / make 脚本
$cfgSh = Join-Path $work 'cfg.sh'
$buildSh = Join-Path $work 'build.sh'
$cfgShMsys = ConvertTo-MsysPath $cfgSh
$buildShMsys = ConvertTo-MsysPath $buildSh
$cfgBody = @"
#!/bin/bash
set -e
export PATH="${gitUsrBinMsys}:${nasmDirMsys}:${llvmBinMsys}:`$PATH"
cd '$srcMsys'
./configure \
  --target-os=mingw32 --arch=x86_64 \
  --cc=clang --cxx=clang++ --ar=llvm-ar --ranlib=llvm-ranlib --strip=llvm-strip --windres=llvm-windres --nm=llvm-nm \
  --enable-cross-compile --cross-prefix= --x86asmexe='$nasmMsys' \
  --prefix='$workMsys/out' \
  --disable-shared --enable-static --disable-doc --disable-debug --enable-small \
  --disable-network --disable-autodetect --disable-iconv --disable-sdl2 --disable-xlib \
  --disable-everything \
  --enable-ffmpeg --enable-ffprobe \
  --enable-protocol=file,pipe \
  --enable-demuxer=ogg,mp3,wav,mov,matroska,avi,mpegts,flv,image2,rawvideo \
  --enable-decoder=vorbis,mp3,mp3float,opus,flac,aac,h264,hevc,mpeg4,vp8,vp9,mjpeg,gif,rawvideo,pcm_s16le,pcm_s16be,pcm_s24le,pcm_s32le,pcm_f32le,pcm_u8,pcm_mulaw,pcm_alaw \
  --enable-parser=ogg,vorbis,opus,flac,aac,h264,hevc,mpegaudio,vp3,vp8,vp9 \
  --enable-encoder=aac,pcm_s16le,pcm_f32le,mpeg4 \
  --enable-muxer=mp4,mov,wav,matroska,null,rawvideo,pcm_f32le,pcm_s16le \
  --enable-filter=scale,crop,format,fps,setpts,trim,atrim,aresample,anull,null,pad,hflip,vflip,transpose \
  --enable-swscale --enable-swresample --enable-avfilter \
  --extra-cflags="-O2" --extra-ldflags="-static -s" > '$workMsys/configure.log' 2>&1
# configure 会把 llvm-ar 当 MSVC lib.exe：-nologo / -out:<lib> 都会让 llvm-ar 报 unknown option
sed -i 's/^ARFLAGS=-nologo/ARFLAGS=rcs/' ffbuild/config.mak
sed -i 's|^AR_O=-out:\$@|AR_O=\$@|' ffbuild/config.mak
grep -E '^ARFLAGS=|^AR_O=' ffbuild/config.mak
echo CFG_OK
"@
$buildBody = @"
#!/bin/bash
set -e
export PATH="${gitUsrBinMsys}:${nasmDirMsys}:${llvmBinMsys}:`$PATH"
cd '$srcMsys'
mingw32-make -j$Jobs SHELL='$bashMsys' > '$workMsys/make.log' 2>&1
echo MAKE_OK
"@
[IO.File]::WriteAllText($cfgSh, $cfgBody.Replace("`r`n", "`n"), (New-Object System.Text.UTF8Encoding($false)))
[IO.File]::WriteAllText($buildSh, $buildBody.Replace("`r`n", "`n"), (New-Object System.Text.UTF8Encoding($false)))

Write-Host "configure ..."
& $bash -lc "bash '$cfgShMsys'"
if ($LASTEXITCODE -ne 0) { throw "configure 失败，见 $work\configure.log" }

Write-Host "make -j$Jobs ..."
& $bash -lc "bash '$buildShMsys'"
if ($LASTEXITCODE -ne 0) { throw "make 失败，见 $work\make.log" }

# ---------------------------------------------------------------- 收产物
$ff = Join-Path $srcDir 'ffmpeg.exe'
$fp = Join-Path $srcDir 'ffprobe.exe'
if (-not (Test-Path $ff) -or -not (Test-Path $fp)) { throw "make 结束但没有 ffmpeg.exe/ffprobe.exe" }
New-Item -ItemType Directory -Force -Path (Split-Path -Parent $outFfmpeg) | Out-Null
Copy-Item $ff $outFfmpeg -Force
Copy-Item $fp $outFfprobe -Force
foreach ($p in @($outFfmpeg, $outFfprobe)) {
    $len = (Get-Item $p).Length
    $sha = (Get-FileHash $p -Algorithm SHA256).Hash.Substring(0, 16)
    Write-Host ("  {0}  {1:N0} B  sha256={2}..." -f (Split-Path -Leaf $p), $len, $sha)
}
Write-Host "完成：build\ffmpeg_min.exe / build\ffprobe_min.exe（LGPL 2.1 最小构建，无 x264）"
