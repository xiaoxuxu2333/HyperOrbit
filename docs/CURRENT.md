# HyperOrbit 当前基线（交接入口，≤ 50 行）
> 开工读完本文件即开干；收工只更新本文件。细节一律在 `docs\原版对齐台账.md`（按 `6.xxx` grep，禁整读）。
> 接手动作、自检命令、三档判据、五条禁止见根 `HANDOFF.md`；文档地图见 `docs\目录索引.md`。

## 当前状态（最新五步，行末为台账锚点）
- **拖尾解析重建 + 读谱层批量对账（2026-12-28，6.734–6.735）**：`build_planet_trails` 按谱面时间轴把 `[t−life, t]` 重建成 `Arc`/`Segment` 图元（`floor.hlsl` 新增解析圆弧/胶囊 SDF），去掉 64 砖上限与逐帧采样。读谱层修 9 处真差异：`AddParticle` 扁平 `FloatPair` 只取到下限、`SetParticle.emissionRate` 是 `Int`（旧实现整条丢弃）+ `useTargetMode` 键缺席不该开火、`SetFilterAdvanced` 键名 `targetTag`（语料 4411 处）、装饰 `active:false`、`Hide.hideJudgment` 改**状态延续**（`hide_judge_state` 逐砖表）、`RepeatEvents` 两侧空格切分 + `EmitParticle` 纳管、`SetInputEvent` 按下只认首个 target + 整词去重、`SetFloorIcon` 四个 Hold 图标与 `None` 清空。欠账 6 项（`actions` 内嵌装饰迁移、越界 `floor` 丢弃、`actions` 键序、`tagged_actions` 缺 7 类、`RepeatEvents` 余 6 类、Flow 每砖条件）见台账。`dev_check` 全绿。
- **相机系统全量对齐收口（2026-12-28，6.732–6.733）**：补齐 `version<11` `legacyCamRelativeTo`、`position:[null,null]` 缺轴保护、`RepeatEvents`/`SetConditionalEvents` 纳管 `ScreenScroll`/`SetFrameRate`、`hitboxEventTag` `runManually`；重构 `CameraController`（`Tile` 静态锚点/`Player` 零滞后/`zoom==0` `cam_disabled`+背景滤镜/负 `zoom` 180° 倒置/无首帧伪 `Pulse`/前后跳转/`orbit_cx,cy` 跟随/`kFail` 冻结 `hold_offset`/`trigger_event`）、`ortho_c_for_chart` 与 `tile_size` 缩放；对齐 `ShakeScreen` `Kill(complete:true)` + 20 Hz vibrato、`ScreenScroll`/`ScreenTile` 跨源单组件统一（DXBC `frac` 环绕/`pitch_mul`/`dur==0` 不杀激活 tween）、`FpsGate`（`fps==0` 定格/`TFX_FPS`/全后处理 `frozen_rt_`）及限帧 `CameraMotionBlur`。`sys_gate`（10 系统）与 `render_hash.txt` 全绿。
- **行星系统全量对齐（2026-12-28，6.730–6.731）**：对齐 3 球 `plist` 队列与 `sizeof(Tile)==112`、`SetPlanetRotation` 去 `128` 上限、`ScalePlanets` `Kill()` 续接与 `active_mask`、`GreenPlanet`（`rel_to=7`）、3 球 `∓60°`/CW-CCW/`swirlTween`/`endingTween`/`mpHoldTween`/`HandlePause` `cosmeticAngle`/Hold `addBob` 仅抖 pivot；补齐 `--play` 非自动 `eval_planet_play`（超转/`Crumble`/Hold 散射飞出/`kFail2` 爆炸+`0.30` 白闪+死亡音效）、`PlanetDummy` + `multiplanetLine` 闭合白线三角（`world_sprites_`）、预制体 `Core`/`Sparks`/`DeathExplosion` 精确曲线、`scrRing` 墙钟自转及装饰 `HitboxDetectTarget.Planet` 碰撞体；按用户要求**保留平滑点迹拖尾**并修复绿球色/多砖插值/删死球停发。`sys_gate` 全绿，`render_hash.txt` 已重冻。
- **时间系统全量对齐收口（2026-12-28，6.728–6.729）**：`DspClockTracker` + QPC 补偿 + Seqlock 重构 WASAPI DSP 时钟；`Flow` 倒计时提前 1 拍切 `PlayerControl` 与三处 `pitch`、`SpeedTrial`、`INPUT/VISUAL_OFFSET`/`SKIP_INTRO`、长前奏负时间、`countdownTicks==0`、`floor[0]` 与 3 球中段 `SetSpeed` 全量对齐（6.728）；补齐 Win32 RawInput 异步输入线程（`async_input.{h,cpp}`）、`Time.time` 墙钟相位与离线确定性分离、完整 `Checkpoint` 时间线（`entryTimeAfterExtraBeats` + 淡入 + 前滚）、`RDConstants.hitSoundOffsets`（8 条真值）、`offset_ms < 0` 与 `--render` 负前奏导出（6.729）。`sys_gate` 全绿、`render_hash` 逐字节一致。
- **轨道系统缺口全面补齐与复核纠偏（2026-12-28，6.715–6.727）**：修复 `RecolorTrack` `trackTextureScale` 独立回落（6.715）、`FreeRoam` midspin `dt_ns`/`countdownTicks`（6.716）、`rc_state` 按时序推进与跨段展开（6.717）、移除死代码 `initial_style`（6.718）、`last_emit_tiles_` 统一取 `tiles_out`（6.719）；补齐 `PositionTrack.relativeTo`（6.720）、`TileShape` Short/Long/Custom 真实砖形走 `LutCB` 6 DWORD（6.721）、逐砖默认 `_ShadowColor` 恢复 Neon 白×品红裙边（6.722）、`RepeatEvents` Floor 默认 `executeOnCurrentFloor=false` 与去 4096 上限（6.723）、`ColorTrack` `start_of_change`（6.724）、`floor.hlsl` 锐角 `isPathOverlapping` 与 `(0°,5°)`（6.725）、`AnimateTrack` 消失 `sortingOrder` + 传送门旋转 + 完整 `disabled` 表（6.726）；`RecolorTrack` 重叠补间经探针实锤并实装 `Kill(complete:true)`（6.727）。`sys_gate` 新增 8 组测试全过；`NOPLANET=1` 复拍 `ctp_truth` 3.45/92.9%、`rec_truth4` 4.38/89.1%，`docs\轨道系统复核.md` 新增 §9。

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
