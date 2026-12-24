# HyperOrbit 当前基线（交接入口，≤ 50 行）
> 开工读完本文件即开干；收工只更新本文件，细历史在 `docs\原版对齐台账.md`。

## 当前状态

- **基线 6.551**：MoveTrack 四条语义一致化（6.547）+ RepeatEvents 步长修正（6.548）+ 7 砖闭环几何全等（6.549）+
  **逐帧 60 fps 对拍 143/143 帧、max|dp| 0.013~0.017 砖**（6.550/6.552；帧数每轮抖 2 帧，别写死）。一条命令复跑：`tools\repro_60fps.ps1`
  （默认 60 fps + 带像素 + 逐帧 PNG，见 6.552）。
- **当前最大已知画面差（6.551，已定位未修）**：动画层的散开位移**没被 MoveTrack 覆盖** —— `N_intro_1loop` 我方 7 砖全程带
  ±4 世界单位 + 75° 永存偏移（`render_tiles.inl:365` 的 `startD` 被 `beatsBehind:-100` 推到极过去 ⇒ `u≡1`）；原版那层是同一
  `transform` 上的 tween，被后续 MoveTrack `Kill` 掉。对照开关 `HYPERORBIT_NOANIM=1`（关掉整层动画）。
- **遗留尺寸差（另立，非 MoveTrack）**：关掉动画层后画面仍比真值大 1.35–1.5×，量级 = `tileSize`（Long=1.5），未立项。
- **`[TilePos]` 是半盲探针**：打在动画层之前，只覆盖 MoveTrack 位置；动画/散开必须看像素（6.551 的教训）。原版散开用
  `Random.Range`、我方用 `anim_hash01` 复现 ⇒ 该层 mid-flight 天生不可逐值对拍。
- **验收口径**：刺激图目检 + 参数真值（细则 `docs\工程记忆.md` §59）。`tools\check.ps1`、`verify4.ps1` 已停用，
  `temp\baselines*` 只作历史记录，不是准入闸门。
- **门禁**：`tools\dev_check.ps1`（真源就是脚本，本文不复述）。当前唯一恒失败是 `check_charts.ps1`：两张 `backup.adofai`
  被改过，等 `-Freeze` 重冻的决定。
- **本轮任务**：`charts\N by 土豆(original ver.)\…\level.adofai`（1916 砖 / 1801 事件）对标竞品 ~1000 fps，**未达标**。
- **探针开关**：`HYPERORBIT_TILEPOS=lo,hi`、`HYPERORBIT_MTLIST`、`HYPERORBIT_MTDBG`、`HYPERORBIT_NOANIM`、`HYPERORBIT_NOVISWIN`。
- **取证管线**：`tools\orbitprobe`（`framedump=1` 落 frames/tiles/decos/filters.csv，`nodisk=1` 只推时钟）、`tools\raw2png.py`
  转帧、`tools\frame_export.py` 出逐帧 PNG/并排图/联络表/mp4；比对脚本 `temp\usr_filt\fx\cmp14.py`（同刻配对）、`cmp15.py`（等效时间残差）。

## 实测基线（RTX 3060 / 1600×900 / Fast，去前 60 帧）

| 时间点 | wait | p50 | 该段滤镜 |
| --- | --- | --- | --- |
| t=120 | 3.856 ms | 5.224 ms（191 FPS） | Bloom+Grain+Contrast |
| t=139 | 1.360 ms | 1.798 ms（556 FPS） | MotionBlur200+Fisheye47 |
| t=205 | 3.776 ms | 5.017 ms（199 FPS） | MB300+Fisheye47+Contrast |
| t=350 | — | 2.039 ms（490 FPS） | Focus100+MB200+Fisheye48 |
| 对照 | 0.141 ms | 1706 FPS（NOFILTER+NOBLOOM） | 纯场景 / 1249（留 bloom）/ 197（留滤镜） |

## 瓶颈与下一步

- GPU wait 主导：每趟都跑巨型 `PostPS`（`fxc /Od`），9 趟把 p50 压到 ~5 ms；滤镜链 ≈72% 帧时间、bloom 附加 ≈18%，
  场景绘制/装饰/CPU 不是瓶颈（`NOFILTER` 就 1249 FPS）。
- 路线（成本从低到高）：① MotionBlur 速度场预计算到 240×135 RT，主趟只做 11-tap 采样；② 纯变换型滤镜（Fisheye /
  Aberration / Contrast / Grayscale / Sepia / Invert）走 O3 迷你入口，须先过零差异；③ Bloom 趟数/分辨率复核。
- **逐趟 GPU 成本目前不可测**：源码无时间戳查询，`[Prof]` 只到整帧五段；要定量单趟得先跑埋点。
- **未完成**：Release 全量 `.\build.ps1`、刺激图目检、本谱半分辨率/粗筛的画面验收。
