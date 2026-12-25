# HyperOrbit 当前基线（交接入口，≤ 50 行）
> 开工读完本文件即开干；收工只更新本文件，细历史在 `docs\原版对齐台账.md`。**接手动作、自检命令、三档判据、禁止事项见根 `HANDOFF.md`。**

## 当前状态
- **基线 6.567**：MoveTrack 四条语义一致化（6.547）+ RepeatEvents 步长修正（6.548）+ 7 砖闭环几何全等（6.549）+ **逐帧 60 fps 对拍 143/143 帧、max|dp| 0.0184 砖**（6.550/6.552；帧数每轮抖 2 帧，别写死）。复跑 `tools\repro_60fps.ps1`。
- **动画层与 MoveTrack 一致（6.554/6.555，画面级）**：散开曾是**叠加层**、`beatsBehind:-100` 把 `startD` 推到极过去 ⇒ 整层永存；
  现在砖被 MoveTrack 起跑后按 `own_w=1-u` 递减吃掉、结算归零，`startD+dur<=0` 的窗口整段不施加（`render_tiles.inl` `type_disp`）。
  遗留画面差（另立）：行星 + 蓝/红环比真值大一个 `tileSize`。
- **`[TilePos]` 是半盲探针**：只覆盖 MoveTrack 位置，动画/散开必须看像素（6.551）；散开用 `anim_hash1` 仿 `Random.Range` ⇒ mid-flight 不可逐值对拍。
- **事件代码在 `src\events\<事件>.cpp`，一事件一 TU（6.558 起 53 个）**：`events.h` 只放 `EvCtx` + 运行侧入口，
  读谱落库在 `parse_temps.h` 的 `store_<事件>()` + `deco_temps.h` 的 `store_add_*()`；读谱产物在 `raw_events.h`，共用小工具在
  `parse_helpers.h`。目录 54 个 cpp = 53 事件 + `one_shots.cpp`（调度器）；`chart.cpp` 两落库链每分支只剩一行调用（4630 行）。
  缺口：FreeRoam 三件未实装，Bookmark/EditorComment/AutoPlayTiles 原版无播放侧效果。全量地图见台账 6.557/6.558。
- **滤镜求值在 `src\filters\`，一滤镜一 TU（6.559 起 79 个）**：文件名 = `FilterType` 枚举名；骨架 `eval.cpp`，
  接线表 `filter_temps.h`（`FilterTemps` 39 个成员），元数据 `gen_meta.h`。切法见 6.559。**shader 侧代码块也在同目录（6.600）**：66 个 `<滤镜>.hlsl` 由 `tools\split_post.py` 按大括号平衡原样切出，`post.hlsl` 5533 → 3273 行、原位 `#include`（说明注释留在 post.hlsl）；`embed_shaders.py` 展开 include 后再包 raw string、fxc 带 `/I src\shaders /I src\filters`、dxbc hash 改按展开正文 ⇒ **逐字节等价**（7 谱 259 帧 MD5 全同）。**6.602 单滤镜谱统一改名**：`charts\filters\one\` 165 谱改成组件全名（`SetFilter` 走 `filter_order.h` 的 `kLegacyMap`、`SetFilterAdvanced` 直用 `filter` 字段、`/`→`__`；13 组多份加 `__<原名>`、原文件名即组件名的加 `__std`），`backup.adofai` 不动；`make_filter_charts.py` 模板名 + `slug()` 同步，清单 `-Freeze` 319 条。映射表 `docs\滤镜单谱清单.md`。
- **滤镜源码自动导出（6.563/6.564）**：`tools\dxbc2asm.py`（`D3DDisassemble`）把 `.dxbc` 反汇编成 asm，
  `tools\asm2hlsl.py` 再转成 `src\shaders\gen_filters\` 的 **799 个可读 HLSL**（481 PS + 318 VS，42396 行），
  `fxc ps_4_0/vs_4_0` **799/799** 编译过；cb 还原成 `cbuffer`，`icb[]`/`indexableTemp` 还原成数组。
- **6.565-6.571 验穿通路**：`filter_asset_map.py` 配素材（76 条缩写别名）；`gen_vs_post_audit.py` 71 个 gk case **差分全 0**（反查出 `movc` 对调）；**6.571 更正「5 支无素材」是漏扫 `temp\rdc\ps`** ⇒ 代码 176/176、真值依据 176/176。
- **6.573/6.575 砖块几何**：ScaleRadius 改「本砖 s 沿 entry 回退 (s−1) + 累积」，旧实现用前一块 s ⇒ **缩放错位一格**（s=100% 恒等故对拍看不见），合成谱 9/9（`temp\geo\check_geo.py`），影响 35/335 谱；`HYPERORBIT_TDBG` 现同时打 y。**掉头砖（2π）不是满格方砖而是 D 形**：平端 `+0.5833L`、圆头圆心 `−0.0833L` 半径 `w`、总长 `0.9125` 世界 = 0.608 格（真值 `temp\geo_mesh\o_2_40_at2_416_mesh.txt` F2 / `FloorMesh.cs:604`）；旧写法把 F0/F4 的 piAngle 顶点（±0.75）当成 zeroAngle 实测值。
- **6.570-6.577 生效性矩阵（口径两次推翻，raw 已跑完 136/136）**：126 支里 **99 支有画面效果（78.6%）/ 27 支空跑**。`SetFilter` 只认 `filterToComp` 41 条 —— **键是 `Filter` 枚举名**（6.574 拿组件类型名去比是错的，`Filter.Arcade→CameraFilterPackLegacy_TV_ARCADE`），按正确判据 12 支 SetFilter 空跑全在表内 ⇒ 真缺陷（10 支仍无 TU）；`SetFilterAdvanced` 走反射、强度走组件字段 ⇒ 旧 `int_6572.py` 的 intensity 改写埋掉 28 支（`gradients_tech` 152.21）。**空地补实装 2 支**：FiftiesTV(6.576)、HexagonBlack(6.577)，判据是 GPU↔CPU 逐行复算 `max|Δ|=1/255`（`temp\hb\sim_hx.py`，比 OrbitProbe 快两个量级）。OilPaint 在 6.577 定性为「`Value≤1` ⇒ 步长上限 1 像素、原版满强度也几乎看不见」，不是缺陷。
  **6.578/6.579 空地补实装 +2**：Arcade 的 `_Distortion` 恒 0.3（legacy 无字段、advanced 的 `SetFloat("Fade")` 打在空 uniform）+ `_TimeX` 改「1+Σ启用时长」；OilPaint 枚举/parse/TU/shader 全缺 ⇒ 五处补齐，`_Value` 定案 0..1（步长上限 1 px，满强度 meanΔ 1.58/255）。
  **6.580 WaterDrop 判「原版退化」**：`_ScreenResolution` 默认 (0,0,0,0) 且 12 支里只有它不 `SetVector` ⇒ 水波采样坐标塌成常量，输出退化为「整屏常量平移 ≤ 0.5 px」= 屏幕无差，不实装。27 支空跑已出清 3 支（Arcade 修/OilPaint 弱/WaterDrop 退化 ⇒ 剩 24），12 支 SetFilter **5/12** 有结论、剩 7 支。**6.581 Drawing 勘查**：Properties 只 4 项但组件设 13 个（`_PColor`/`_Value1..7` **非**死字段）；cb0 布局按「死代码不该存在」定为 `(PColor, PColor2, TimeX+V1..V3, V4..V7)`；阻塞 = 需第五张 SRV（`Paper1` 1024²），工作量大于 OilPaint。
  **6.582 SuperDot 实装 + 揪出共性坑**：本支只有 `_TimeX`、无强度参数（I=0/50/100 三帧 **MD5 逐位相同**、与关闭帧 meanΔ 49.47、>8 占 79.32%）。
  坑：谱面 `filter` 字段写的是 **`Filter` 枚举名**（`"SuperDot"`），`parse_filter_type` 只认 shader 名（`"FX_superDot"`）⇒ 事件被解析成 `None` 整条丢掉；
  同批 6 支中招（`Drawing`/`Handheld`/`NightVision`/`Weird3D`/`WaterDrop`/`SuperDot`，`LightWater` 因 `has("LightWater")` 侥幸命中、矩阵里有值可作对照）。
  ⇒ **raw 矩阵对这批支的「空跑」判定无效**，6.580 WaterDrop「原版退化」的实测支撑作废（`_ScreenResolution` 推理仍成立，只是没测过）。12 支 SetFilter **9/12** 有结论：**6.583** 出清 `Handheld`（补 `has("Handheld")` 一行即生效，TU 6.420 就有；meanΔ 65.85 / `>8` 99.75%）与 `Weird3D`（新 TU，PS 无 `cb0[*]` ⇒ 纯静态，80 步列扫描 + 四邻梯度，**三档 MD5 全同** `347AE53D8FD5`、meanΔ 91.44 / `>8` 96.04%，每像素 ≈170 次采样是本项目最重的一支）；剩 `NightVision`、`Drawing`（卡第五张 SRV）、`Petals`×2。**6.584 解析全量审计**（`tools\filter_parse_audit.py`，184 分支 / 0 翻译失败）：335 谱的 filter 值里补前 8 个解析成 `None`，补 `WaterDrop`/`Drawing`/`NightVision` 三个枚举名后**三支全部出画面**（`id` 165/167/124，meanΔ 26.97 / 101.21 / 98.34）—— 根因是它们一直走 **gen-pass 通用通道**（`post.hlsl` L4033 `switch (gk)`，C++ `g2_kind_of`），实现早就在、只缺解析映射；**更正 6.580/6.581**：WaterDrop 非「原版退化」、Drawing 不卡第五张 SRV（纸纹理 `gGenTex[2]` 程序化生成，`gk==58`）。12 支现 **10/12** 有画面，剩 `Petals`×2（CPU 粒子 `FallingPetals`）。**6.585 `TV_Vignetting` 判「原版资源缺失、不实装」**：组件 `Resources.Load("CameraFilterPack_TV_Vignetting1")` 的贴图在 337 条清单里不存在（只有不带 1 的），采样未绑定纹理的结果平台相关、不可复刻；组件本身三处有保护（shader 缺失直通、SetTexture 传 null 不抛、类存在不触发 NRE）⇒ 不是硬崩溃而是效果不可信，显式 `return FilterType::None`（`docs\主程序集未实现滤镜覆盖表.md` L85 记的「近似 ≈ Vignette」不采纳）。
  **6.586 第三层口径翻转**：重跑 14 支 Advanced 探针谱，13 支四帧 MD5 全同、`id`/`en`/`int` 全对 ⇒ 非解析问题；扫全谱定案 **原版谱（67 个含滤镜事件）只用到 35 种组合**，13 支空跑里 **12 支原版 0 次**（只在我方 166 个探针谱里），唯一覆盖的 `FX_EarthQuake` 是 `props=null` ⇒ 按 IL「未传字段写 0」原版本身恒等。探针谱普遍直通的根因是**建谱脚本把 `filterProperties` 写成 JSON 对象**，而 `chart.cpp:1929` 的 `sc.read_string` 只认原版那种**字符串** ⇒ 参数整串丢（引擎对原版谱解析正确，不改解析器）。**⇒ 第三层按「原版谱真实用例」已满**，此后不以探针谱 raw 矩阵作判据；未验项（`Color_Switching`/`GaussianBlur`/`BlurFocus`/`VHS`/`Contrast` 无单支画面记录）见台账 6.586 末段。
  **第四层已开张（6.587/6.588）**：`.\tools\repro_60fps.ps1` + `temp\pixdiff2.py` 跑逐帧像素对拍。**Invert 37/37 帧 meanΔ 0.0018、max 1、>8% 0** 通过（反证 111.072+143.924≈255）；**Compression 37/37 帧 meanΔ 4.09** 判「结构 EXACT、逐像素不可对拍」—— `frac(sin(t12·565.9)·43758.5)` 在 t12≈120 时 sin 自变量 67908、float32 ulp 0.0078，seed 不可预测（D3D11 vs D3D12 差最后一位即全变）。
  **对拍分三档**：A 确定性算术（meanΔ≤2）/ B 锁 `_TimeX` 后比 / C hash·Random·粒子（只比效果类型与统计量）。**勘误**：Grayscale 曾被我误判「灰阶卡无效」，实为 `stimulus.png` 是彩色卡、`chroma=0`（去色）才是生效证据，mean 不变是数学恒等。
  **第四层首个真 bug（6.591）**：`Sepia` 把原版 `lum−c` 写成 `c−lum`，六色块完全不褐化（meanΔ 22.19 / >8% 22.88%），而它在代码登记/真值依据/谱面效果三层全绿；改后 **meanΔ 0.0011 / max 1 / >8% 0**。教训：旧注释用两个**灰值**做校验，灰时 `lum==c`，符号错不可见 —— `f(c,lum)` 类算子必须用饱和色验证。
  **Pixelate 闭环（6.592）**：真值 asm 是 `round_ni`，但四组合穷举证明必须 **x 轴 floor + y 轴 ceil** 才逐位对 —— 原版 Unity `v0.y` 向上、我方 D3D `uv.y` 向下，`floor(1−v)` 等价 `ceil(v)`，横轴无翻转。meanΔ **9.55 → 0.0074**、`>8%` **0**（`max 255` 仅来自 y=607 一行 60 像素的黑白硬边界 1px tie，37 帧位置固定）。**坑**：`repro_60fps.ps1` 的 `-Ours` **不加 `temp\` 前缀**，传 `px_ours` 会写到仓库根，被 `temp\px_ours` 的旧帧骗成「改动不生效」（`-Truth` 相反，要加前缀）；**6.593 已改成硬门禁**：目录幂等规范化 + 跑完校验本轮新写帧的时间戳（`run_probe` 自己拼 `temp\`，传给它要剥前缀）。A 类现 **5/5** 通过（Invert/Grayscale/Contrast/Sepia/Pixelate）。**B 类 2/2（6.594/6.595）**：Waves 逐像素 meanΔ 3.62 达不到 A 类，但相对无滤镜基线的逐行位移场 avg 0.75px / max 2px、振幅 17px 合理论 ⇒ 判通过（残差是 1px 棋盘格对 1~2px 位移的摩尔纹）；MotionBlur meanΔ 0.715 / max 34 / >8% 3.72% ⇒ 通过。**6.601 Arcade 已闭环（B 类 3/3）**：真值跑 Legacy 变体，此前除 `0.5`/`0.92` 重映射外还错三处：Legacy asm 无 `_Distortion` `lerp`（100% CRT 输出）、`jit` 中 `21*qym` 误写 `cos`、Unity Y-up 与 D3D Y-down 未翻转；`render_pc.inl` 用 `arcade_on=1/2/3` 分流 Legacy/Advanced、`eval.cpp` 支持 `HYPERORBIT_ARCTIME` `+/-` 相对偏移、`post.hlsl` 按 asm 逐指令修正，锁相 `-0.23434` 实机 37 帧 **平均 `meanΔ 0.0910`、>8% 均值 `0.00%`**（f01–f36 全 0.00%，f00 0.01%）。**6.603–6.605 第四层 11 支清零**：A 类 11/11（补过 Neon/Fisheye/Blur/BlurFocus/Color_Switching/GaussianBlur）；B 类过 LED/EightiesTV/Funk；C 类过 Grain/VHS。**6.606–6.611 SetFilterAdvanced 批与 `src\events` / `MoveCamera` 补齐**：`TV_WideScreenHorizontal`（`0.0000`）与 `TV_Chromatical2__nz`（`0.0018`，37/37 帧 `>8%=0.00%`）过 A 类；`Fly_Vision__nz`（`46.89→2.8807`）与 `Blur_Movie__nz`（`2.9213 / max 80`）完成非零参对拍；`make_filter_charts.py` 已硬化。`src\events` 补齐 `AddText`/`SetText` RichTag、`cropPivotOffset`、`originalSize`、粒子三项对齐；`MoveCamera` 对齐 `LastPositionNoRotation`/`minVfxOnly`/仅切 `relativeTo` 补间。`tools\dev_check.ps1` 全绿。**6.612**：完成 125 支现有滤镜 Layer-4 逐帧全扫（PASS_A 69 / B 6 / C 6 / REVIEW 43 / 坏谱 3），按真值修复 HexagonBlack、GB8bits、TV_Video3D、Gen.hlsl 24 处 round_ni、WideScreenHV、FlipScreen、ColorPerfection、Zebra、Drawing_Curve 并补齐 ADOFAI/PolarScreen（0.0012）。
- **验收口径与门禁**：刺激图目检 + 参数真值（`docs\工程记忆.md` §59）；`check.ps1`/`verify4.ps1` 已停用，`temp\baselines*` 只作历史。门禁真源 `tools\dev_check.ps1`，6.565 起**全绿**（`backup.adofai` 已移出 `check_charts` 守卫）。本轮任务谱 `charts\N by 土豆(original ver.)\…\level.adofai`（1916 砖 / 1801 事件）对标 ~1000 fps，**未达标**。
- **探针与取证**：`HYPERORBIT_TILEPOS=lo,hi`、`MTLIST`、`MTDBG`、`NOANIM`、`NOVISWIN`；`tools\orbitprobe`（`framedump=1` 落
  frames/tiles/decos/filters.csv，`nodisk=1` 只推时钟）→ `raw2png.py` 转帧 → `frame_export.py` 出 PNG/联络表/mp4；比对 `cmp_tiles.py`。

## 实测基线（RTX 3060 / 1600×900 / Fast，去前 60 帧）

- t=120 p50 5.224 ms（191 FPS，Bloom+Grain+Contrast）｜t=139 1.798 ms（556 FPS，MB200+Fisheye47）｜t=205 5.017 ms（199 FPS，MB300+Fisheye47+Contrast）｜t=350 2.039 ms（490 FPS，Focus100+MB200+Fisheye48）｜对照 NOFILTER+NOBLOOM 0.141 ms（1706 FPS），留 bloom 1249、留滤镜 197。

## 瓶颈与下一步

- GPU wait 主导：每趟都跑巨型 `PostPS`（`fxc /Od`），9 趟把 p50 压到 ~5 ms；滤镜链 ≈72% 帧时间、bloom 附加 ≈18%，场景/装饰/CPU 不是瓶颈（`NOFILTER` 就 1249 FPS）。
- 路线（成本从低到高）：① MotionBlur 速度场预计算到 240×135 RT，主趟只做 11-tap 采样；② 纯变换型（Fisheye/Aberration/
  Contrast/Grayscale/Sepia/Invert）走 O3 迷你入口，须先过零差异；③ Bloom 趟数/分辨率复核。
- **未完成**：Release 全量 `.\build.ps1`、刺激图目检、本谱半分辨率/粗筛的画面验收；逐趟 GPU 成本不可测（无时间戳查询，`[Prof]` 只到整帧五段）。
- **系统分层在 `src\systems\`（6.560-6.562）**：`track flow render camera post input audio time planet` 九个目录；`events\`、`filters\`
  按要求留在 `src\` 根（一事件/一滤镜一 TU），公共层 + `shaders\` 也在根。`time\`＝三式（`now_ns()` 未接主循环），`planet\`＝
  `AutoPlayState`+`eval_autoplay`，`judge\` 仍空；`chart.cpp` 建砖循环三者仍交错、`main.cpp` 仍含窗口过程。见 `systems\README.md`。
