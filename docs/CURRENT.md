# HyperOrbit 当前基线（交接入口，≤ 50 行）
> 开工读完本文件即开干；收工只更新本文件。细节一律在 `docs\原版对齐台账.md`（按 `6.xxx` grep，禁整读）。
> 接手动作、自检命令、三档判据、五条禁止见根 `HANDOFF.md`；文档地图见 `docs\目录索引.md`。

## 当前状态（最新五步，行末为台账锚点）
- **事件系统剩余项全量补齐与 FreeRoam 完整实装（2026-12-29，6.758）**：补齐全部 8 条手动重放通道（`Flash` / `HallOfMirrors` / `ScalePlanets` / `MoveTrack` / `RecolorTrack` / `MoveDecorations` / `SetText` / `SetDefaultText` / `SetObject`）与时间轴按触发时刻 `t0_ns` 归并排序、`TFX_CHECKPOINT` 0.3 alpha/0.4s 白闪；`ScaleRadius` 对齐 `scnGame.cs:1176-1177` 纯静态语义不再被捕获；`legacyFlash`/`legacyCamRelativeTo`/`legacyTween` 按 `LevelData.cs:822-840` 无条件随版本号覆写、`AddObject(Planet)` 按 `legacyTween` 保持默认深度；`AutoPlayTiles` 补齐 `hitMarginLimit` 安全门控与 `showStatusText` 橙字 HUD、`Multitap` 补齐半击 Neon 双边与 `_FlashColor` 瞬白；完整实装 `FreeRoam` / `FreeRoamTwirl` / `FreeRoamRemove` / `FreeRoamWarning` 2D 网格生成、渲染、四向手玩、旋向翻转与 `outTime`/`outEase`/`outCam` 退出过渡；`sys_gate` 新增 `test_event_parity_6758` 全过（6.758）
- **事件系统全量对齐补齐、手动重放、AutoPlayTiles/Multitap 与旧谱迁移（2026-12-29，6.757）**：补齐 `RepeatEvents`（`ScalePlanets`、`ScaleRadius`/`Checkpoint` 捕获、空 tag 跳过 `SetHitsound`）、`MoveDecorations` 手动重放与 `Kill(complete:true)`、`SetConditionalEvents` 同砖精确匹配/自动播放逐砖派发/检查点回退重放、`hitboxEventTag` 23 类统一收编与 `HitboxDetectTarget.Decoration` OBB 碰撞、`CustomBackground`/`RecolorTrack`/`SetFilterAdvanced`/`SetParticle`（`particleLifetime`/`arcMode`/`velocityLimitOverLifetime`/`colorOverLifetime`）手动重放、`Bloom` `Kill(complete:true)` 与 `enabled:false`、`AutoPlayTiles`（`safetyTiles`）+`Multitap`、`actions` 缓冲键序无关与 `Add*` 装饰、越界 `floor` 丢弃、`legacyFlash`/`legacyTween`/v7/v9–16 迁移；`sys_gate` 新增 `test_event_parity_6757` 全过（6.757）
- **高级 Drawing_Paper 纸纹 mip 链根因修复与滤镜一致性复核（2026-12-29，6.756）**：自建 D3D11 原版 DXBC 硬件直跑证实公式已等价（仅 LOD0 时 DXBC 同为 23.74），根因是原版 Paper1–4 有 11 级离线 DXT1 mip 链且 `FilterMode=Bilinear`（D3D `MIN_MAG_LINEAR_MIP_POINT`），我方只传了 LOD0 且用三线性。从 `resources.assets.resS` 提取原版 11 级 BC1 解码封装为未压缩 RGBA8 `.dds`（`load_dds_rgba_mips_to_gpu` 上传，保留 bottom-up），`case 57..60` 改 `uv_u` + 硬件导数自动选 mip，`jitter` 改回 `round`（asm 中乘 0.02 后恒 0），新增专用 `gPaperSamp`（`s3`，不动噪点共用 `gNoiseSamp`），`pack_assets.py` 同步收 `.dds`。`ADV_DrawPaper_RG` meanD **23.74 → 4.4927**（DXBC 同条件基准 4.4899）；Legacy `SetFilter_Drawing` 无偏移 **9.34 → 5.8864**（优于 DXBC 通用输入基准 6.356，6.755 的 3.55 系旧 `floor` 跳变偶然拟合）；驻留单进程 `rserve=1` + `rreq load` 热换 7 支谱实测 `game_launches=1`、全程同一 PID、`stimulus.png` 装饰原样未动，`dev_check` 全 PASS。留专项：8 槽丢参（NightVisionFX 等）、TiltShift→BlurHole、ShockWave→Waves、高级 OilPaint 错映 Pixelate、高级 Noise_TV 槽序、`gk=57/59/60` 专属分支（6.756）
- **Legacy Drawing / Snow / WaterDrop Y 坐标与参数真值（2026-12-29，6.755）**：按 y_u 向上通式修 Legacy WaterDrop 与 Drawing 采样坐标，`Drawing` 的 `Pencil_Size` 真值取 `[MAT]` uniform `0.000800`（纠正 F3 打印 0.001 的误读），加 `gen_time` 相位偏移调试口；随后 `case 58` 通用项在 6.756 完成 mip 链收敛（6.755–6.756）
- **Legacy PixelSnow 精确映射与 WaterDrop 三点差分（2026-12-29，6.753–6.754）**：`SetFilter` PixelSnow 纠正到 8 层雪实现（原版 53.06 为随机相位差，C 类）；Legacy WaterDrop 改精确三点 `(A-B-C)` 差分公式；Aura Red 红光晕 R/B 已对齐（9.344，本轮驻留复核一致）（6.751–6.754）
## 代码分层
- `src\systems\` 十目录：audio camera flow input judge planet post render time track；`events\`、`filters\` 按要求留 `src\` 根。
- `track\`：`chart.cpp`（读 → 摆砖/时间轴 → 登录）、`chart_events.cpp`、`chart_util.cpp`、`chart_filter_map.cpp`、`chart_internal.h`、`chart_raw.h`。
- `flow\`：`main.cpp`（入口 + 主循环）、`app_state.h`、`app_render.cpp`、`app_bench.cpp`、`flow.{h,cpp}`（八态）。
- 渲染三 TU：`renderer.cpp`（设备/资源）、`renderer_build.cpp`（CPU 帧构建）、`renderer_record.cpp`（GPU 录制），共享 `renderer_parts\renderer_shared.h`。
- 拍长唯一式 `ho::time::beat_s/beat_ns/pitch_mul`（6.640）；`judge\` 窗口公式纯算术（6.659）；`flow\`/`input\` 零 GPU/窗口/音频依赖，`sys_gate` 直接单测。

## 验收口径与门禁
- 目检刺激图 + 参数真值（`docs\工程记忆.md` §59）。`tests\dev_check.ps1` 串起 T01–T14 + 滤镜登记 + `PostConstants`↔`post.hlsl` + 生成物 +
  谱面不可改 + 注释指针 + 全系统回归（`SHA256` 自比 + 冻结帧基线）；帧时门禁要开真交换链，`-Perf` 显式拉起。
- 对拍三档：A 确定性算术（meanΔ≤2 且 >8% 列 0）/ B 锁 `_TimeX` 再比 / C hash·Random·粒子只比类型与统计量。
  滤镜层现状 `PASS_A:109 / PASS_B:63 / PASS_C:37 / REVIEW:1 / INVALID_CHART:4`；轨道层（6.714）A 16 谱 **9162** 砖-帧配对 / B 7 组 1920×1080 帧 / C 2 谱确定性，`REVIEW` 0（`sc_truth_a` 90 条落散开随机包络，判 C 成立）。
- 像素对照**必须** `--snap <谱> <时刻csv> <目录>`；`HYPERORBIT_SNAPAFTER` 是"第 N 帧"，`filmGrain` 随 t 变（6.682 坑①）。A/B 实验一律 `HIDDEN=1 MUTE=1` 且 `--smoke` 不可省（6.683 坑①②）。

## 实测基线（RTX 3060 / 1600×900 / Fast，去前 20 帧）
- 任务谱 S3（`--start 30`）：p50 **0.877 ms**（1,140 fps）｜CPU build 0.288（6.688 前是 0.852）｜budget 达成 109–115%。
- 任务谱重段（t≈98，段内事件全开）：p50 **1.79 ms**（558 fps，连跑三趟才稳）｜`tiles split` 的 `vfx 0.45` = `eval_all` 每帧从头折 1801 条事件。
- 探针（`--start 6.0`）：p50 **0.62**（稳态，≈1600 fps）｜movie 100 tap 0.22 / 其余基底 0.39 / 四趟 post + HUD + present。
- 帧时门禁基线：`tests\perf_baseline.json`（待重冻 S7）p50 **0.998 ms** + S6 稳态 0.635 / S8 0.438·0.660·0.924；EX4096 `--start 28.0`（13 万砖 + 100% `65.6万` 弹字）**p50 0.887 ms (1,127.6 FPS)** / `build 0.372` / `record 0.054` / `RSS 10,196 MB`；`HYPERORBIT_NOPOPUP=1` 下 **p50 0.449 ms (2,229.7 FPS)**（`mean 0.488` / `gpu 0.202`）。

## 瓶颈与下一步
- CPU 侧：`eval_all` 每帧从头折 1801 事件（0.45 ms）；EX4096 `build_steady` **0.8 ms**（每帧扫描 16,397 个大块；首帧 `compact` 496 ms）
  ⇒ 下一批 ① `eval_all` "游标 + 快照"增量折叠（核对 `bliz_acc_ns`/`led_acc_ns`/`tv_seen` 时基） ② 超大谱四叉树/BVH 块裁剪。
- GPU 侧：Blur_Movie 100 tap 已到取样吞吐底（`/O3` 无效）/ BlurGaussian 0.46，泛光 0.06–0.13；下一步 ① 泛光 combine 拆独立 PS ② MotionBlur 速度场 240×135 ③ movie 减抽头（= 改像素，需另立台账 + 目检）。
- 已过：`check_total`（T01–T14）+ `run_sys_gates -Release`（10 系统 + `SHA256=97E1D2EBC2A8`）+ Release `--snap`/`--smoke`（65/65 贴图 + 27/27 击打音）；**v0.1.0-pre.8 已发**（tag `ac871c9` / main `046c6bf`，资产 `HyperOrbit.exe` 52.95 MB，sha256 `ce940729…cc7d5c39`）。

## 历史锚点（只留编号，正文见台账）
- 相机 6.655/6.656｜后处理链序 6.657｜背景逐组件链 6.658｜判定 6.659｜音频 6.650–6.654｜轨道 6.641–6.649、6.692–6.714｜事件审计 6.648｜
  第四层滤镜 6.591–6.631｜无上限原则 + 行星环/粒子 6.632–6.639｜玩法与输入 6.661–6.663｜60 fps 基线 6.567。
