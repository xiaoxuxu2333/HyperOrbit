<p align="center">
  <img src="branding/icon.png" alt="HyperOrbit Icon" width="140" />
</p>

<p align="center">
  <strong>简体中文</strong> | <a href="README.en.md">English</a>
</p>

# HyperOrbit

基于 **C++20 + Direct3D 12（三重缓冲 DXGI Flip-Discard + Root Constants + 持久上传 StructuredBuffer）+ Windows WASAPI** 编写的高性能 ADOFAI（《冰与火之舞》）谱面播放器与离线渲染引擎。

## 核心特性
- **零等待流式解析**：支持多行与单行压缩 `.adofai` 谱面（包括数百万砖块超大型谱面）及旧版本谱面迁移，一趟流式解析到位，**不向磁盘写任何缓存文件**。
- **Direct3D 12 实例化渲染器**：支持轨道砖块、双星与轨道光环、中旋（Midspin）、长按（Hold）、装饰系统（Decorations）、文字/对象、粒子系统，以及 **207 支 CameraFilterPack** 后处理滤镜（完整支持 `SetFilter` 与 `SetFilterAdvanced` 16 槽参数管线、多趟 `VideoBloom`、`BlurHole` / `Tilt_Shift`、`Drawing_Paper` mip 链、`Flash`、`HallOfMirrors`、`ScreenTile` 等）。
- **完整 ADOFAI 运镜、事件与玩法系统**：支持 `MoveCamera`（`Player` / `Tile` / `Global` / `LastPosition`）、`MoveTrack`、`RecolorTrack`、`AnimateTrack`、`MoveDecorations`、`SetConditionalEvents`、`RepeatEvents`、`hitboxEventTag`、`FreeRoam` 2D 网格、`AutoPlayTiles`、`Multitap`、`AddParticle` / `EmitParticle`、`AddText` / `AddObject` 及标准 ADOFAI 缓动曲线。
- **无硬上限动态扩容**：缓冲区、贴图槽、描述符堆、粒子、弹字与输出分辨率均按需动态扩容，无静默截断。
- **原生 WASAPI 实时音频与离线渲染**：通过 `ffmpeg` 直接将 `.ogg`/`.mp3`/`.wav` 解码至内存，实时混音倒计时与 27 种原版击打音效，并支持 `--render`（MP4 音画合成）、`--snap`（指定时间点截图）与 `--bench`（性能基准）。

## 环境依赖
- Windows 10 / 11（x64，支持 Direct3D 12）
- [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw)（包含 UCRT 版 `clang++` 与 `llvm-windres`）
- Python 3.10+ 及 `UnityPy`、`Pillow`（仅在使用脚本从本地游戏提取素材时需要）

正式发版二进制**无需**额外安装 `ffmpeg`/`ffprobe`：最小化 LGPL 构建已内嵌进 `HyperOrbit.exe`，首次运行时自动释放到 `%LOCALAPPDATA%\HyperOrbit\runtime\<pak-hash>\tools\`。

## 游戏素材说明（重要）
本仓库**不重新分发**《冰与火之舞》（*A Dance of Fire and Ice*）的受版权保护贴图与音频素材。  
如果你已在 Steam 上购买并安装了正版游戏，可以使用内置脚本从本机游戏目录自动提取所需精灵贴图与击打音效到 `assets/`：

```powershell
pip install UnityPy pillow
python .\tools\extract_assets.py
```

如果游戏安装在自定义路径，可以通过 `--game-dir` 手动指定：

```powershell
python .\tools\extract_assets.py --game-dir "D:\SteamLibrary\steamapps\common\A Dance of Fire and Ice"
```

（即使没有 `assets/`，HyperOrbit 也会自动回落到内置几何图形与合成点击音效正常运行。）

## 编译与自检
```powershell
# 首次执行：构建最小化 LGPL 版 ffmpeg_min.exe / ffprobe_min.exe（约 5 分钟）
.\tools\build_ffmpeg.ps1

# 完整发版构建（内嵌 assets.pak + shader + ffmpeg）
.\build.ps1

# 本地快速迭代构建（跳过 assets.pak 打包）
.\build.ps1 -Fast -NoEmbed

# 运行全量结构、着色器与系统回归门禁
.\tests\dev_check.ps1
```

## 用法
```powershell
# 启动交互式 AutoPlay 与运镜演示窗口
.\build\HyperOrbit.exe "path\to\chart.adofai"

# 在指定时间点（秒）渲染 1920x1080 截图
$env:HYPERORBIT_W = "1920"; $env:HYPERORBIT_H = "1080"
.\build\HyperOrbit.exe "path\to\chart.adofai" --snap "3.00,10.00" ".\out_dir"

# 运行无头解析 + 模拟基准测试
.\build\HyperOrbit.exe --bench "path\to\chart.adofai"
```

## 快捷键
- `Space`：暂停 / 继续
- `R`：重新开始
- `Left` / `Right`：快退 / 快进 5 秒
- `Up` / `Down`：手动缩放视角
- `V`：切换垂直同步（VSync）/ 无上限帧率
- `H`：开关实时击打音
- `C`：切换锁定跟随相机
- `F`：切换自由视角（鼠标左键拖拽平移）
- `F3`：显示 / 隐藏 HUD
- `F4`：循环切换帧率上限
- `F7`：开关轨道动画
- `Esc`：退出

## 致谢
- 本项目在开发与原版对齐过程中由 **Google Gemini** 与 **豆包 (Doubao)** 协助完成。
