# `src\systems` —— 11 个系统的分位、顺序与现状

这份表是**顺序真值**：先做谁、后做谁、为什么。第三列是 2026-12-24 搬迁后的真实路径与状态，
「迁移纪律」见文末。**目录里没有任何空壳**：只有已经有代码的系统才有目录。

## 一、顺序与理由

| # | 系统 | 排这个位置的理由 |
| --- | --- | --- |
| 1 | 时间系统 | 其他所有系统的输入源。bpm 每关都有（100%），而 SetSpeed 在 29% 的关卡里会改写时钟。先用单调计时器跑通，音频 DSP 时钟后补 |
| 2 | 轨道系统 | 其他所有系统都依赖它的几何。100%，midspin 20%，连段 p90 193 / 最长 81.9 万 |
| 3 | 行星系统 | 依赖 1+2，100%。没有它，轨道就是一张不动的地图 |
| 4 | 事件系统 | 事件是修改前三个系统的唯一通道。56% 的关卡靠它（SetSpeed 29% + Twirl 27%）；没有它，只能跑匀速直线图 |
| 5 | 输入系统 | 100%（除非自动播放）。要异步按键缓冲，越晚补越难插 |
| 6 | 判定系统 | 依赖 1+3+5，100%。这决定「跑」和「玩」的区别 |
| 7 | 流程系统 | 依赖 6。八态状态机；没有它就无法开始和结束，但内核已经能推演 |
| 8 | 渲染系统 | 表现层第一位。67% 的关卡要外部 png（1141 个文件名），所以它比装饰 / 粒子 / 贴图三个都早 |
| 9 | 相机系统 | 18.7%，26987 次。不改判定，所以排在渲染后 |
| 10 | 后处理系统 | 覆盖率最高（SetFilterAdvanced 47% + SetFilter 33%），但一行判定都不改，所以放这里 |
| 11 | 音频系统 | 音乐 100%、打击音 13%、PlaySound 10 关。静音也能完整跑一局，所以垫底 |

## 二、现状（目录 ← 代码）

```
src\
├─ assets.cpp/.h  config.h  draw_order.h  easing.h  filter_order.h
├─ hud_font.h  localization.h  sysmon.cpp/.h  hyperorbit.rc        ← 公共层 / 平台层，不属于某个系统
├─ shaders\                                                       ← GPU 侧（post.hlsl 等 11 个文件 + gen\）
├─ events\     60 个文件：53 个事件一文件 + one_shots.cpp 调度器 + 4 个公共头 + 2 个 temps 头（6.562 搬回）
├─ filters\    82 个文件：79 个滤镜 TU + eval.cpp + filter_temps.h + gen_meta.h（6.562 搬回）
└─ systems\
   ├─ track\    chart.cpp（4630 行）/ chart.h                        ← 谱面解析 + 轨道几何（建砖循环里时间/行星状态仍交错）
   ├─ time\     time.h / time.cpp                                   ← 倒计时 + 每砖扫过时长 + 事件进度 + now_ns（6.561）
   ├─ planet\   planet.h / planet.cpp                               ← AutoPlayState + eval_autoplay + wrap360（6.561）
   ├─ flow\     main.cpp（1117 行）                                  ← 主循环 + 播放器外壳（窗口过程也还在这个 TU 里）
   ├─ render\   renderer.cpp / renderer_build.cpp / renderer_record.cpp / renderer.h + renderer_parts\ 18 个 .inl（15315 行）
   ├─ camera\   camera.cpp（475）/ camera.h
   ├─ post\     vfx.cpp（2030）/ vfx.h                              ← 滤镜链装配 + PostPS 参数（滤镜求值体在 src\filters\）
   ├─ input\    keyviewer.cpp（299）/ keyviewer.h
   └─ audio\    audio.cpp（905）/ audio.h
```

| # | 系统 | 目录 | 状态 |
| --- | --- | --- | --- |
| 1 | 时间 | `systems\time\`（6.561：`countdown_ns` / `sweep_step_ns` / `eval_progress` / `now_ns`；6.640：+ 拍长唯一式 `beat_s` / `beat_ns` / `pitch_mul`）+ `chart.cpp` 建砖循环调用；SetSpeed 在 `src\events\SetSpeed.cpp` | 部分归位：拍长只剩一式（动画/倒计时/相机/音频 hold 都已接），`now_ns()` 还没接主循环，建砖循环结构未动 |
| 2 | 轨道 | `systems\track\` + `systems\render\renderer_parts\render_tiles.inl` / `tiles.inl`（几何） | 已归位；`chart.cpp` 仍混装时间轴与行星角 |
| 3 | 行星 | `systems\planet\`（6.561：`AutoPlayState` + `eval_autoplay` + `wrap360`）；绘制在 `render\renderer_parts\render_world.inl` | 已归位：行星角只有 planet.cpp 一个实现；尺寸偏大仍开放 |
| 4 | 事件 | `src\events\`（**不在 systems 下**，6.562 按用户要求搬回） | 已归位。53 个事件 TU 里 38 个只有落库半边，运行侧代码散在各系统（台账 6.557 / 6.648） |
| 5 | 输入 | `systems\input\keyviewer.*`；窗口过程 `WM_KEYDOWN` 仍在 `systems\flow\main.cpp` | 部分归位，**无异步按键缓冲 / 输入延迟补偿** |
| 6 | 判定 | —— | **缺**：没有判定窗口、连击、准确率。目录都不建，因为没有一行代码 |
| 7 | 流程 | `systems\flow\main.cpp` | 部分：没有八态状态机（选歌 / 结算 / 重试都没有） |
| 8 | 渲染 | `systems\render\` | 已归位 |
| 9 | 相机 | `systems\camera\` + `render_pc.inl` 的矩阵喂参 | 已归位 |
| 10 | 后处理 | `systems\post\`（链装配）+ `src\filters\`（求值体，**不在 systems 下**，6.562） | 已归位：79 个滤镜有求值代码，71 条枚举只解析不生效 |
| 11 | 音频 | `systems\audio\` | 已归位：音乐 + 打击音；DSP 时钟 / 输入偏移未做 |

## 三、迁移纪律

1. **一次只搬一个系统**，按上面序号推进，不并行。
2. 纯搬迁：块体一字不改；跨系统累积量用引用成员接线（6.558 事件 / 6.559 滤镜的套路）。
3. 验收不是「编译过」，是 `tools\repro_60fps.ps1` **143 帧逐帧 PNG 与搬前字节级一致**，
   加四项门禁（`check_postcb` / `embed_shaders --check` / `fidelity_check` / `comment_links_check`）。
4. include 一律**从 `src` 根寻址**（`-I src`）：`#include "systems/track/chart.h"`、`#include "filters/Blur.h"`。不要写 `../`。
   `events\` 与 `filters\` 直接挂 `src\` 根（用户 6.562 指定），它们不归 `systems\`。
5. 新增 TU 只改 `build.ps1` 的 `$srcs` / 目录通配；不动 `FrameConstants` CB 的字节布局、不动 `.horb` magic。
6. 还差的拆分：`judge`（判定，一行代码都没有）与 `chart.cpp` 那个约 3580 行解析函数里的建砖循环 ——
   时间 / 轨道 / 行星三者的状态更新写在**同一个循环体**里交错执行，要真拆得重写建砖流程，单独立项再动。
   `main.cpp` 的窗口过程同理（拆去 `input`）。
