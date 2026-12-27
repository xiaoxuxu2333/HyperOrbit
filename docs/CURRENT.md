# HyperOrbit 当前基线（交接入口，≤ 50 行）
> 开工读完本文件即开干；收工只更新本文件。细节一律在 `docs\原版对齐台账.md`（按 `6.xxx` grep，禁整读）。
> 接手动作、自检命令、三档判据、五条禁止见根 `HANDOFF.md`；文档地图见 `docs\目录索引.md`。

## 当前状态（最新五步，行末为台账锚点）
- **6.691 门禁去假红二轮（2026-12-27）**：同 exe 连跑三趟的分布证明"S8 滤镜谱 p50"不可判（0.34↔1.31，3–4×）⇒ S8 的 `p50` 只记录，
  改判 `gpu.total` max(1.50×,+0.60)/`build` max(1.60×,+0.03)/结构性计数；`-Stress` 通用 `gpu.total`→max(1.40×,+0.60)、`build`→max(1.50×,+0.05)、主块 `gpu.total` 带 +0.90。
  `-Stress` 断言 50→**59 项**（S8 加结构性计数、S7 计数只记录、S1/S3 的 p50 超限复跑一次取小）。
- **6.690 门禁补 S7 EX4096 + S8 滤镜谱（2026-12-27）**：`-Stress` 加两张互为对照的谱 —— EX4096（67,096,670 砖 / `angleData` 192 MB / RSS 12.3 GB）
  实测 p50 **363 ms（2.8 fps）**、`tiles split: vfx` **331 ms** 占 90%+（纯 CPU 每砖发射）；滤镜谱 246 砖 p50 0.44/0.66/0.92（1,100–2,300 fps），成本全在 GPU 滤镜趟。
- **6.689 帧时门禁去假红（2026-12-27）**：GPU 逐趟 `post` 只判翻倍级（1.6×/+0.45，段内夹 CPU 空隙、同机相邻趟实测 0.39↔1.15），
  `total` 判 1.25×（6.691 再补 +0.90 绝对余量）；超限复跑改"最多两次共三趟"逐字段取小；`-Stress` 逐场景只判 `total`。`DEV_CHECK PASS 115.08s`（31+39 全绿）。
- **6.688 逐砖 getenv → 静态（2026-12-27）**：`apply_tile_vfx` 里三处逐砖 `std::getenv`（TILEPOS/TILECOL）合并成一次性 `static`，
  任务谱 `tiles` **0.674 → 0.111 ms**（`tile_loop` 0.588→0.024），S3 p50 1.108→**0.877**（1,140 fps）、build 0.852→0.288。撤回两处诊断改动。
- **6.687 movie 专属入口 + 门禁加"稳态"（2026-12-27）**：`PostMoviePS` 用与巨型 PS 同级的 `/Od` 编译（像素 maxΔ0），冷机段 p50 1.09→**0.87**；
  `perf_check` 加 **S6 稳态**（skip 4000 量 4800）。查清测量坑：**前 10–15 s 显卡在低频档** ⇒ 稳态 p50 **0.62**（≈1600 fps），movie 100 tap = 0.22 ms、基底 0.39 ms。
- **6.682–6.686（2026-12-27）**：`PostSingleFilterPS` 迷你入口（13 支，任务谱 post 4.05→1.07）+ Blur_Movie 先 op16 降采样进 `half2_rt_`（t31）再做 100 tap、op15 放大
  （post 3.0→2.6、movie 2.43→1.9，半/全 maxΔ13）+ 任何 `--xxx` 开关即"藏控制台 + 藏窗口 + 静音"（`HYPERORBIT_SHOW=1` 强制显示）。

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
  现状 `PASS_A:109 / PASS_B:63 / PASS_C:37 / REVIEW:1 / INVALID_CHART:4`。
- 像素对照**必须** `--snap <谱> <时刻csv> <目录>`；`HYPERORBIT_SNAPAFTER` 是"第 N 帧"，`filmGrain` 随 t 变（6.682 坑①）。A/B 实验一律 `HIDDEN=1 MUTE=1` 且 `--smoke` 不可省（6.683 坑①②）。

## 实测基线（RTX 3060 / 1600×900 / Fast，去前 20 帧）
- 任务谱 S3（`--start 30`）：p50 **0.877 ms**（1,140 fps）｜CPU build 0.288（6.688 前是 0.852）｜budget 达成 109–115%。
- 任务谱重段（t≈98，段内事件全开）：p50 **1.79 ms**（558 fps，连跑三趟才稳）｜`tiles split` 的 `vfx 0.45` = `eval_all` 每帧从头折 1801 条事件。
- 探针（`--start 6.0`）：p50 **0.62**（稳态，≈1600 fps）｜movie 100 tap 0.22 / 其余基底 0.39 / 四趟 post + HUD + present。
- 帧时门禁基线：`tests\perf_baseline.json` p50 **0.998 ms**（240/60）+ p90 1.511 / p99 2.217 / gpu.post 2.295 / gpu.total 2.790 /
  **S6 稳态 0.635**（skip 4000 量 4800）/ upload 1008 KB/f·vram 216 MB·rss 701 MB·boot 5757 ms·bench 0.113 us/f｜**S7 EX4096 363 ms·build 333·vfx 332·RSS 12,349 MB**｜**S8 0.438/0.660/0.924**。

## 瓶颈与下一步
- CPU 侧：**EX4096（67M 砖）`vfx` 332 ms/帧 = 每砖发射 ~0.7 µs × 视口 50 万候选**（S7 已挂门禁，363 ms 只当上限）；`eval_all` 每帧从头折 1801 事件（0.45 ms）仍在
  ⇒ 下一批 ① 每砖发射瘦身（并行分段/槽位/vis 窗口） ② "游标 + 快照"增量折叠（需逐条核对 `bliz_acc_ns`/`led_acc_ns`/`tv_seen` 时基）。
- GPU 侧：Blur_Movie 100 tap 已到取样吞吐底（`/O3` 无效）/ BlurGaussian 0.46，泛光 0.06–0.13；下一步 ① 泛光 combine 拆独立 PS ② MotionBlur 速度场 240×135 ③ movie 减抽头（= 改像素，需另立台账 + 目检）。
- 已过：`DEV_CHECK PASS`（fast 210.99s，p50 1.014 ≤ 1.098，31+59 全绿，S7 372 ms / S8 `gpu.total` 1.71·1.62·2.41 / `costFilter` 0.126），像素基线 `SHA256=97E1D2EBC2A8` 未变；
  **v0.1.0-pre.7 已发**（tag `02048f9` / main `7c925fe`，资产 `HyperOrbit.exe` 52.91 MB，digest `64a79b65…949520`）。

## 历史锚点（只留编号，正文见台账）
- 相机 6.655/6.656｜后处理链序 6.657｜背景逐组件链 6.658｜判定 6.659｜音频 6.650–6.654｜轨道 6.641–6.649｜事件审计 6.648｜
  第四层滤镜 6.591–6.631｜无上限原则 + 行星环/粒子 6.632–6.639｜玩法与输入 6.661–6.663｜60 fps 基线 6.567。
