# HyperOrbit 当前基线（交接入口，≤ 50 行）
> 开工读完本文件即开干；收工只更新本文件，细历史在 `docs\原版对齐台账.md`。

## 当前状态

- **基线 6.555**：MoveTrack 四条语义一致化（6.547）+ RepeatEvents 步长修正（6.548）+ 7 砖闭环几何全等（6.549）+
  **逐帧 60 fps 对拍 143/143 帧、max|dp| 0.0184 砖**（6.550/6.552；帧数每轮抖 2 帧，别写死）。一条命令复跑：`tools\repro_60fps.ps1`
  （默认 60 fps + 带像素 + 逐帧 PNG，见 6.552）。
- **动画层与 MoveTrack 一致（6.554/6.555，已修，画面级）**：散开位移曾是**叠加层**、`beatsBehind:-100` 把 `startD` 推到极过去 ⇒
  整层永存。现在两条：① 砖被 MoveTrack 起跑后按 `own_w=1-u` 递减吃掉散开、结算后归零（`render_tiles.inl` `type_disp`）；
  ② `type_disp` 窗口在开播前就整段结束（`startD+dur<=0`）一律不施加 —— 真值 675 帧里 tile0..6 `rot≡0`、位置全在基准格。
  逐帧串图 `temp\Nintro1_60p\sheet.png`；数值闸门看不见这层（`[TilePos]` 打在动画前）。
- **遗留画面差（另立，非 MoveTrack）**：行星 + 蓝/红环明显比真值大、真值该区间几乎看不到环，量级 = `tileSize`（Long=1.5）。
- **`[TilePos]` 是半盲探针**：打在动画层之前，只覆盖 MoveTrack 位置；动画/散开必须看像素（6.551 的教训）。原版散开用
  `Random.Range`、我方用 `anim_hash01` 复现 ⇒ 该层 mid-flight 天生不可逐值对拍。
- **事件代码在 `src\systems\events\<事件>.cpp`，一个事件一个 TU（6.558 起是 53 个）**：`events.h` 只放 `EvCtx` + 运行侧入口，
  读谱落库在 `parse_temps.h` 的 `store_<事件>()` + `deco_temps.h` 的 `store_add_*()`；读谱产物结构体在 `raw_events.h`，
  共用小工具在 `parse_helpers.h`。目录里 54 个 cpp = **53 个事件 + `one_shots.cpp`（调度器）**；`chart.cpp` 两个落库链
  每分支只剩一行调用（4630 行）。缺口：FreeRoam 三件未实装，Bookmark/EditorComment/AutoPlayTiles 原版无播放侧效果。
  全量地图与切法见台账 6.557 / 6.558。
- **滤镜求值在 `src\systems\post\filters\`，一个滤镜一个 TU（6.559 起 79 个）**：文件名 = `FilterType` 枚举名；
  骨架在 `eval.cpp`，接线表 `filter_temps.h`（`FilterTemps` 39 个引用成员），元数据 `gen_meta.h`。切法见台账 6.559。
- **验收口径**：刺激图目检 + 参数真值（细则 `docs\工程记忆.md` §59）；`tools\check.ps1`、`verify4.ps1` 已停用，`temp\baselines*` 只作历史，不是准入闸门。
- **门禁**：`tools\dev_check.ps1`（真源是脚本，本文不复述）；唯一恒失败是 `check_charts.ps1` 的两张 `backup.adofai`，等 `-Freeze` 决定。
- **本轮任务**：`charts\N by 土豆(original ver.)\…\level.adofai`（1916 砖 / 1801 事件）对标竞品 ~1000 fps，**未达标**。
- **探针开关**：`HYPERORBIT_TILEPOS=lo,hi`、`HYPERORBIT_MTLIST`、`HYPERORBIT_MTDBG`、`HYPERORBIT_NOANIM`、`HYPERORBIT_NOVISWIN`。
- **取证管线**：`tools\orbitprobe`（`framedump=1` 落 frames/tiles/decos/filters.csv，`nodisk=1` 只推时钟）、`tools\raw2png.py`
  转帧、`tools\frame_export.py` 出逐帧 PNG/并排图/联络表/mp4；比对脚本 `tools\cmp_tiles.py`（同刻配对，读真值目录自带的 `tiles.csv`）。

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
- **系统分层在 `src\systems\`（6.560/6.561）**：`events\ track\ flow\ render\ camera\ post\ input\ audio\ time\ planet\` 十个目录已归位，
  公共层 + `shaders\` 留 `src\` 根。`time\`＝倒计时/扫过时长/进度三式（`now_ns()` 未接主循环），`planet\`＝`AutoPlayState`+`eval_autoplay`，
  `judge\` 仍空（判定一行没有）；`chart.cpp` 建砖循环里三者仍交错、`main.cpp` 仍含窗口过程。见 `src\systems\README.md`。
