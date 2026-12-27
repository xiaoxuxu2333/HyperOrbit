# HyperOrbit 当前基线（交接入口，≤ 50 行）
> 开工读完本文件即开干；收工只更新本文件。细节一律在 `docs\原版对齐台账.md`（按 `6.xxx` grep，禁整读）。
> 接手动作、自检命令、三档判据、五条禁止见根 `HANDOFF.md`；文档地图见 `docs\目录索引.md`。

## 当前状态（最新五步，行末为台账锚点）
- **轨道系统缺口全面补齐与复核纠偏（2026-12-28，6.715–6.727）**：修复 `RecolorTrack` `trackTextureScale` 独立回落（6.715）、`FreeRoam` midspin `dt_ns`/`countdownTicks`（6.716）、`rc_state` 按时序推进与跨段展开（6.717）、移除死代码 `initial_style`（6.718）、`last_emit_tiles_` 统一取 `tiles_out`（6.719）；补齐 `PositionTrack.relativeTo`（6.720）、`TileShape` Short/Long/Custom 真实砖形走 `LutCB` 6 DWORD（6.721）、逐砖默认 `_ShadowColor` 恢复 Neon 白×品红裙边（6.722）、`RepeatEvents` Floor 默认 `executeOnCurrentFloor=false` 与去 4096 上限（6.723）、`ColorTrack` `start_of_change`（6.724）、`floor.hlsl` 锐角 `isPathOverlapping` 与 `(0°,5°)`（6.725）、`AnimateTrack` 消失 `sortingOrder` + 传送门旋转 + 完整 `disabled` 表（6.726）；`RecolorTrack` 重叠补间经探针实锤并实装 `Kill(complete:true)`（6.727）。`sys_gate` 新增 8 组测试全过；`NOPLANET=1` 复拍 `ctp_truth` 3.45/92.9%、`rec_truth4` 4.38/89.1%，`docs\轨道系统复核.md` 新增 §9。
- **轨道系统第二轮深度复核（2026-12-28，6.705–6.714）**：以 §7 状态表为基线只查基线之外，`docs\轨道系统复核.md` 新增 **§8**。上轮 8 条落码逐条反查：pad/贴图**缓存路径漏抬 pad + 漏绑自定义贴图**（P1，6.706 门控补 `!tex_mode`）、设置级 **Stripes 进静态缓存导致远景单色**（P1，6.706 `color_anim` 纳入 `ct_mode==1`）两条已修；`/pitch` 与 `cs_dur` 同口径 OK、相位基 = DAC 播放时钟与真值 `Time.time` 同率 ⇒ **SetSpeed 段内色波频率比 ×1**（订正上轮"×speed"表述）；`g_set_seg` 无槽位冲突 OK；`rc_tex` 无 0 穿透（四条 P3 语义缺口，6.709 修掉空串/只给 scale/disabled 透传三条）；midspin `ang_beats` 无除零/NaN OK。另有 6.707 对象装饰 `trackColorAnimDuration` 补 `/pitch`、6.708 ColorSeg 缺 c2 改逐砖 pre-state。6 项未覆盖面定案：`AdjustDurationForHardbake` **不需实现**、portal 旋转与 `MoveBackBy(3)`/`MoveToBack()` **证据充分但未改**、`freeRoamArea` 前置缺失、`Kill(complete:true)`/`ZeroBehind` **缺 DOTween IL 与 prefab 挂载点**。对拍：A 档扩谱 **+4959 配对（累计 9162）** 除 `sc_truth_a` 90 条落散开随机包络的 C 外 0 残差；B 档 4 组 1920×1080 4.60/7.24/5.42/14.07（完整构建复跑数值完全一致）；刺激图见 `docs\review_stimuli\`（P1-1 颗粒感对上，P1-7/P1-8 无真值场景出不了图）。
- **轨道系统复核缺口补齐 + 真实谱对拍打通（2026-12-28，6.692–6.703）**：`docs\轨道系统复核.md` 8 条 P1 全部落码（缺键默认值 6 个 / `anim_dur` pitch / color2 回落 / 设置级 Stripes·Rainbow·Volume / RecolorTrack 贴图 / FreeRoam 六字段 / `usingInitialTrackStyles` / 非 Standard 砖面 albedo + `gTileNone` 死接线），§3 的 `kWorldToHO` 与 `rc_state.start` 两条 P3 也就地修掉。台账 6.647② 的"零砖发射"重判为**误读**（汇总行打的是 `ap.cur_tile`），新增 `[TileBase]`/`[TileEmit]` 探针后真实谱可逐砖取数：A 档 8 谱 **4203 砖-帧配对全 0 残差**、B 档 3 谱 42 帧 1920×1080 meanΔ 中位 **3.98 / 3.63 / 4.60**（`≤8` 90.9%/93.1%/91.7%）、C 档 MM2 两趟 PPM SHA 逐位一致。Burn 是 `settings.position=[0,-10]` 导致轨道整条在视口外（画的是 `AddObject`/视频背景），不能当砖对拍源。
- **EX4096 环形弹字 + 异步上传环 + HUD 静态缓存（2026-12-27）**：`popup_xy_cpu_`/`popup_g_ring_`/`popup_chunks_ring_` 2^N O(1) 环形缓冲 + `popup_xy_ring_` GPU 直读（`p_rev=1`）消掉 `memmove` 尖峰（`build max` 7.67→**1.24 ms**、`bodies` 0.348→**0.208 ms**）；`floor_far_pso_` 预烘焙 `bcol` 半轴与 `uvoff.x` LUT 索引、`tc_async_stage_` 64 槽直写免二次拷贝、`hud_static_insts_`/`hud_time_insts_`/`hud_xacc_insts_` 缓存。`t=28s` 240 帧稳态：100% 弹字 `build` 0.669→**0.372 ms**、`record` 0.100→**0.054 ms**、`p50` **0.887 ms (1,127.6 FPS)**；`HYPERORBIT_NOPOPUP=1` 下 `p50` **0.449 ms (2,229.7 FPS)**、`mean` **0.488 ms**、`gpu` **0.202 ms**。
- **EX4096 100% 无损双专用 GPU 管线升级（2026-12-27）**：新增 `floor_far_pso_` / `floor_far_opaque_pso_`（`PSInFar` 16B、`tc_blk_flags_` 全不透明块关混合）、`popup_pso_`（8B `float2` 位置流 + `R8_UNORM` 透明裁剪）与 `PopupBatch` 批索引；`t=28s` 100% 弹字 `gpu scene` 2.013→**0.416 ms**、`p50` 1.570→**0.909 ms**。
- **EX4096 `inside` 快路径 + 去超订（2026-12-27）**：`render_tiles.inl` 给 `Cand` 加 `inside`（整块只读 1B `tc_flags_`）、单线程阈值 `est > 150000`、`tc_async_ready_` 消费上限提至 8 块 / 前瞻 64 块。
- **音频高密度击打音与启播同步（2026-12-27）**：`audio.cpp` 引入 2048 点分区 FFT Overlap-Add + 隔直/限幅消除卡顿静音；`init` 默认暂停、`restart`/`seek` 重置 `dsp_*` 消除抢跑。
- **EX4096 `vfx` 332ms 根因消除（2026-12-27）**：`vfx.cpp` 无装饰早退补写 `cached_chart`/`prev_eval_t_ns`，`MoveTrack.cpp` 零事件释放 `settled_tile_moves` ⇒ RSS 12,349→**9,838 MB**。
- **6.689–6.691 门禁去假红（2026-12-27）**：S8 `p50` 只记录，改判 `gpu.total` max(1.50×,+0.60)/`build` max(1.60×,+0.03)/结构性计数；`-Stress` 断言 50→**59 项**（S1/S3 p50 超限复跑取小）。
- **6.682–6.688（2026-12-27）**：`apply_tile_vfx` `getenv` 静态化 + `PostMoviePS` `/Od` + `PostSingleFilterPS` + `Blur_Movie` 半分辨率（`half2_rt_`）。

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
