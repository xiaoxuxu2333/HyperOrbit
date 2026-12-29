<p align="center">
  <img src="branding/icon.png" alt="HyperOrbit Icon" width="140" />
</p>

<p align="center">
  <strong>English</strong> | <a href="README.zh-CN.md">简体中文</a>
</p>

# HyperOrbit

High-performance ADOFAI chart player & offline renderer written in **C++20 + Direct3D 12 (Triple-Buffered DXGI Flip-Discard + Persistent Upload StructuredBuffer) + Windows WASAPI**.

## Features
- **Zero-Wait Streaming Parser**: Parses multi-line or single-line `.adofai` charts (including multi-million-tile charts) in one streaming pass with legacy chart migrations — no intermediate cache file is ever written to disk.
- **Direct3D 12 Instanced Renderer**: Renders track tiles, planets/orbits, midspin tiles, holds, decorations, text/objects, particle systems, and **207 CameraFilterPack** post-processing filters (`SetFilter` & `SetFilterAdvanced` with 16-slot parameter pipeline, multi-pass `VideoBloom`, `BlurHole` / `Tilt_Shift`, `Drawing_Paper` mip chain, `Flash`, `HallOfMirrors`, `ScreenTile`, etc.).
- **Complete ADOFAI Camera, Event & Gameplay System**: Supports `MoveCamera` (`Player` / `Tile` / `Global` / `LastPosition`), `MoveTrack`, `RecolorTrack`, `AnimateTrack`, `MoveDecorations`, `SetConditionalEvents`, `RepeatEvents`, `hitboxEventTag`, `FreeRoam` 2D grid, `AutoPlayTiles`, `Multitap`, `AddParticle` / `EmitParticle`, `AddText` / `AddObject`, and standard ADOFAI easing functions.
- **No Artificial Caps**: Dynamic on-demand expansion for buffers, texture slots, descriptors, particles, text popups, and output resolutions.
- **Native WASAPI Real-Time Audio & Offline Render**: Decodes `.ogg`/`.mp3`/`.wav` via `ffmpeg` directly into memory, mixes countdown + 27 hitsounds in real time, and supports `--render` (MP4), `--snap`, and `--bench`.

## Prerequisites
- Windows 10 / 11 (x64, Direct3D 12)
- [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw) (`clang++` with UCRT)
- Python 3.10+ with `UnityPy` and `Pillow` (optional, only for extracting assets from your own ADOFAI installation)

`ffmpeg`/`ffprobe` are **not** required for the shipped release: a minimal LGPL build is embedded in
`HyperOrbit.exe` and extracted to `%LOCALAPPDATA%\HyperOrbit\runtime\<pak-hash>\tools\` on first run.
If a full `ffmpeg` build sits next to the exe (or the embedded one lacks `libx264`), `--render` falls back
to the `mpeg4` encoder automatically.

## Assets (Important)
This repository does **not** commit copyrighted textures or audio from *A Dance of Fire and Ice*.
Public pre-releases, however, embed a **required subset** (built-in sprites, shader textures, 32 hitsound
samples, `Translations.json`) inside `HyperOrbit.exe` as `assets.pak`, so a release binary shows correct
tiles/text without any local `assets/` folder. Assets are extracted to
`%LOCALAPPDATA%\HyperOrbit\runtime\<pak-hash>\assets\` at startup; chart-local decorations are still read
from the chart's own folder.

If you own the game on Steam, you can extract the full asset set locally into `assets/` using the included script
(useful for development and for assets not in the embedded subset):

```powershell
pip install UnityPy pillow
python .\tools\extract_assets.py
```

If your game is installed in a custom location, pass `--game-dir`:

```powershell
python .\tools\extract_assets.py --game-dir "D:\SteamLibrary\steamapps\common\A Dance of Fire and Ice"
```

(Without `assets/`, HyperOrbit still runs using built-in procedural fallback geometry and synthesized click audio.)

## Build & Self-Check
```powershell
# once: generate build\ffmpeg_min.exe + build\ffprobe_min.exe (LGPL minimal build, ~5 min)
.\tools\build_ffmpeg.ps1

# full release build (embeds assets.pak + shaders + ffmpeg)
.\build.ps1

# fast iterative build without embedding assets.pak
.\build.ps1 -Fast -NoEmbed

# run full structural, shader, and regression gates
.\tests\dev_check.ps1
```

`build.ps1` runs `tools\pack_assets.py` and links the resulting `assets.pak` (sprites, textures, hitsounds,
`Translations.json`, embedded ffmpeg/ffprobe) into the exe as `RCDATA`. It **fails on purpose** when the asset
set or `build\ffmpeg_min.exe` is missing, so a build can never silently ship without tiles or audio; use
`.\build.ps1 -Fast -NoEmbed` for fast local iteration without the embedded payload.

## Usage
```powershell
# Launch interactive AutoPlay & Camera showcase
.\build\HyperOrbit.exe "path\to\chart.adofai"

# Render 1920x1080 snapshots at specific timestamps (seconds)
$env:HYPERORBIT_W = "1920"; $env:HYPERORBIT_H = "1080"
.\build\HyperOrbit.exe "path\to\chart.adofai" --snap "3.00,10.00" ".\out_dir"

# Run headless parse + simulation benchmark
.\build\HyperOrbit.exe --bench "path\to\chart.adofai"
```

## Controls
- `Space`: Pause / Resume
- `R`: Restart
- `Left` / `Right`: Seek ±5s
- `Up` / `Down`: User Zoom In / Out
- `V`: Toggle VSync / Uncapped FPS
- `H`: Toggle Real-time Hitsound
- `C`: Toggle Locked Camera Follow
- `F`: Toggle Free Camera (Drag to Pan)
- `F3`: Toggle HUD
- `F4`: Cycle FPS Cap
- `F7`: Toggle Track Animations
- `Esc`: Exit

## Credits
- Developed and reverse-engineered with assistance from **Google Gemini** and **豆包 (Doubao)**.
