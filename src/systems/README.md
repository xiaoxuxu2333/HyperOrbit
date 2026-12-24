# `src\systems` —— 11 个系统的分位与迁移顺序

这份表是**顺序真值**：先做谁、后做谁、为什么。下面的「现状」列是 2026-12-24 的实测，
搬系统时按序号走，一次只搬一个，搬完要过 143 帧对拍（`different=0`）与四项门禁。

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

## 二、现状（今天这些代码在哪）

| # | 系统 | 今天在哪 | 状态 |
| --- | --- | --- | --- |
| 1 | 时间 | `chart.cpp`（BPM / 段落表）+ `main.cpp` / `audio.cpp` 的 `steady_clock`；SetSpeed 落在 `events\SetSpeed.cpp`、进度在 `events\ev_common.h` 的 `eval_progress` | 跑：单调计时器。音频 DSP 时钟未接（`audio.cpp` 用 `QueryPerformanceCounter` 做播放推进） |
| 2 | 轨道 | `chart.cpp` 4628 行 + `chart.h`（解析、连段、midspin）；几何在 `renderer_parts\render_tiles.inl` / `tiles.inl` | 跑：midspin / 连段已对拍 |
| 3 | 行星 | `vfx.cpp` 的行星段 + `chart.h` 的行星角（`eval_autoplay` 在 `chart.cpp`） | 跑，但行星与蓝/红环尺寸偏大（≈`tileSize` 量级），开放项 |
| 4 | 事件 | `src\events\`：53 个事件一文件 + `one_shots.cpp` 调度器 + 4 个公共头 | 跑。35 个事件的运行侧代码仍散在 `vfx.cpp` / `render_frame.inl` / `chart.h`+`main.cpp` / `audio.cpp`（台账 6.557） |
| 5 | 输入 | `main.cpp` 的窗口过程（`WM_KEYDOWN`）+ `keyviewer.cpp` | 只采原始 keydown，**没有**异步按键缓冲 / 输入延迟补偿 |
| 6 | 判定 | 无。只有 `chart.cpp` 的 `eval_autoplay` 推算行星落点 | **缺**：没有判定窗口、连击、准确率 —— 这就是「跑」和「玩」的差 |
| 7 | 流程 | `main.cpp` 的 `AppState` + 播放器外壳 | **缺**：没有八态状态机（选歌 / 结算 / 重试都没有） |
| 8 | 渲染 | `renderer.cpp` / `renderer_build.cpp` / `renderer_record.cpp` 三个 TU + `renderer_parts\` 18 个 `.inl`（15315 行）+ `renderer.h` | 跑：主体渲染最厚的一块 |
| 9 | 相机 | `camera.cpp` + `camera.h` + `render_pc.inl` 的矩阵喂参 | 跑：MoveCamera 已实现 |
| 10 | 后处理 | `vfx.cpp`（2030 行，装饰 / 粒子 / 后处理公共）+ `src\filters\` 82 文件 + `render_post.inl` + `post.hlsl` | 跑：79 个滤镜有求值代码；71 条枚举还是只解析不生效 |
| 11 | 音频 | `audio.cpp` 905 行 + `audio.h` | 部分：音乐播放 + 打击音；DSP 时钟 / 输入偏移未做 |

## 三、迁移纪律

1. 一次只搬一个系统，按上面序号，不并行。
2. 搬法是**纯搬迁**：块体一字不改，跨系统的累积量用引用成员接线（事件 6.558 / 滤镜 6.559 的套路）。
3. 每个系统的验收不是「编译过」，是 `tools\repro_60fps.ps1` 143 帧逐帧 PNG 与搬前 **字节级一致**，
   加上四项门禁（`check_postcb` / `embed_shaders --check` / `fidelity_check` / `comment_links_check`）。
4. 结构改动只改 `build.ps1` 的 TU 通配，不改 `FrameConstants` CB 的字节布局、不改 `.horb` magic。
5. 这里现在**只有这份说明**，没有空壳文件。真正开搬时才按序号建子目录，目录名用系统名英文短名
   （`time` / `track` / `planet` / `events` / `input` / `judge` / `flow` / `render` / `camera` / `post` / `audio`）。
