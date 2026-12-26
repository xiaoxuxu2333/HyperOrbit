# HyperOrbit 当前基线（交接入口，≤ 50 行）
> 开工读完本文件即开干；收工只更新本文件。细节一律在 `docs\原版对齐台账.md`（按 `6.xxx` grep，禁整读）。
> 接手动作、自检命令、三档判据、五条禁止见根 `HANDOFF.md`；文档地图见 `docs\目录索引.md`。

## 当前状态（最新五步，行末为台账锚点）
- **6.668 全量结构门禁（2026-12-27）**：`tests\check_total.py` 11 条纯静态检查（T01–T11：include 可解析 / `$srcs`↔磁盘双向 / 文件头 /
  编码卫生 / 台账编号 / TODO 欠账 / shader 包含图 / 事件 TU 双向 / 目录非空 / 总表自洽 / 警告棘轮），已挂进 `dev_check`；
  判据与「机器判不了的五类」见 `docs\门禁总表.md`，欠账在 `tests\total_allow.txt`（只许减）。
- **6.665–6.667 结构拆分（2026-12-27）**：`chart.cpp` 5077 → 3481 行，拆出 `chart_util`（工具）/ `chart_filter_map`（滤镜名）/
  `chart_events`（原始事件 → 运行时结构，30 个 `std::vector&` 的 `ChartRawEvents` 视图接线）；`main.cpp` 1331 → 709 行，
  拆出 `input\win32_window.cpp`（窗口过程）与 `flow\app_state.h` / `app_render.cpp` / `app_bench.cpp`。三步各自过门禁、`SHA256` 不变；
  建砖循环（时间轴/轨道/行星交错）刻意未动，属阶段 3 重写而非搬迁。
- **6.663 输入系统收尾（2026-12-26）**：`consecMultipressCounter` 改由「本帧主键数 = 1」清零（`Flow::note_press_count()`，
  `main.cpp` 在消费 keyTimes 之前每帧报数，真值 `scrPlayer.cs:525-536`）；`Press.multipress` = 进 multipress 通道即为真
  （轻档也算，0.35 只在 flag6 吃，`scrPlanet.cs:843-844`）；`multipress_geometry` 中旋跳过改回单格 `if`（`:1318-1348`）。`sys_gate` 用例 21。
- **6.662 输入系统第二轮（2026-12-26）**：任何键都是主键 —— `systems\input\keymap.{h,cpp}` 把「键 → 主键/target」收成一张表
  （主键 = 任意键 − 排除表；**Space 只属 Confirm，不属 Action1**），`main.cpp` 按任意主键入队/抬起；8 target 派发
  （`Flow::input_event_targets` 按 Any→Action1→Action2→Confirm→Up→Down→Left→Right 取最近事件，Down `handleAll:false`、
  Up `true`，`Press.targets` 位掩码 → `Renderer::input_event`）；multipress 两档（轻档 `consec++`、重档 flag6 +0.35，`consec>8` 直死）；
  判定时钟改 DSP `songposition`（`IAudioClock::GetPosition` 反推引擎帧 + 墙钟外推，设备不可用回退旧推算）。`sys_gate` 18/18b/19/20。
- **6.661 玩法层收口（2026-12-26）**：中旋砖免费过砖 + `HitMargin.Midspin` 记账；`Stats` 只对 `IsCounted(None)` 记九档
  （Midspin/Multipress/Fail* 单列，`percentAcc` 分母 = `Count + GetDeaths()`）；Hold 全链路（`_holdMargin` 时间域、早松判死 / 非严格
  `CancelHold` + `LockInput(0.4/pitch)`）；漏砖 `CheckPostHoldFail`（**6.660「不按不会死」作废**）；multipress 0.35 通道 + 每拍衰减 0.2 / 6 拍清零 + key limiter；
  `SetInputEvent.ignoreInput` 生效、Down 在 `Hit()` 内派发；`WM_KEYDOWN` 滤 `0x40000000`（自动重复不当连击）、暂停吞输入。`sys_gate` 新增 6 例。
- **6.660 流程系统（2026-12-26，除暂停菜单/选歌）**：`systems\flow\flow.{h,cpp}` 八态状态机 + 判定接线 + 失败条 + 死亡重开，
  `--play` 才启用，旁观路径一字不动；详见台账。
- 三步共同基线：**`DEV_CHECK PASS`、`SYS_GATE PASS (10 systems verified)`、确定性 `SHA256=5E187F5A66C1` 不变**；实机机器人 `Won @5.505`（acc 100.08%）。

## 代码分层
- `src\systems\` 十目录：audio camera flow input judge planet post render time track；`events\`、`filters\` 按要求留 `src\` 根（一事件/一滤镜一 TU）。
- `track\`：`chart.cpp`（读 → 摆砖/时间轴 → 登录）、`chart_events.cpp`（事件换算）、`chart_util.cpp`、`chart_filter_map.cpp`、`chart_internal.h`、`chart_raw.h`。
- `flow\`：`main.cpp`（入口 + 主循环）、`app_state.h`（跨 TU 状态）、`app_render.cpp`（snap/render）、`app_bench.cpp`、`flow.{h,cpp}`（八态）；窗口过程在 `input\win32_window.cpp`。
- 拍长唯一式 `ho::time::beat_s/beat_ns/pitch_mul`（6.640）：砖时轴、事件角度与时长、动画 lead/dur、倒计时冲击、相机跟拍、hold 中段音全走它。
- `judge\` 窗口公式纯算术（6.659）；`flow\`、`input\` 零 GPU/窗口/音频依赖，`sys_gate` 直接单测。

## 验收口径与门禁
- 目检刺激图 + 参数真值（`docs\工程记忆.md` §59）。门禁总表 `docs\门禁总表.md`；`tests\dev_check.ps1` 串起：全量结构门禁 T01–T11
  （include/TU/文件头/卫生/台账编号/欠账/shader 图/事件 TU/目录/总表/警告棘轮）+ 滤镜登记 + `PostConstants`↔`post.hlsl` + 生成物 +
  谱面不可改 + 注释指针 + 全系统回归（`check.ps1`、`verify4.ps1` 已停用）。
- 对拍三档：A 确定性算术（meanΔ≤2 且 >8% 列 0）/ B 锁 `_TimeX` 再比 / C hash·Random·粒子只比类型与统计量。
  现状 `PASS_A:109 / PASS_B:63 / PASS_C:37 / REVIEW:1 / INVALID_CHART:4`。

## 实测基线（RTX 3060 / 1600×900 / Fast，去前 60 帧）
- t=120 p50 5.224 ms（191 FPS）｜t=139 1.798 ms（556）｜t=205 5.017 ms（199）｜t=350 2.039 ms（490）｜对照 NOFILTER+NOBLOOM 0.141 ms（1706）。

## 瓶颈与下一步
- GPU wait 主导（每趟都跑巨型 `PostPS`）：滤镜链 ≈72% 帧时间、bloom ≈18%。路线：① MotionBlur 速度场预计算 240×135；② 纯变换型走 O3 迷你入口；③ Bloom 趟数与分辨率复核。
- 未完成：Release 全量 `.\build.ps1`、刺激图目检、任务谱（1916 砖 / 1801 事件）对标 ~1000 fps **未达标**；逐趟 GPU 成本不可测（无时间戳查询，`[Prof]` 只到整帧五段）。

## 历史锚点（只留编号，正文见台账）
- 相机 6.655/6.656（运镜一致到 1%，取景基值仍 36/11 属刻意像素口径）｜后处理链序 6.657｜背景逐组件链 6.658｜判定 6.659｜
  音频 6.650–6.654（混音总线 / 采样与 Hold 抑制 / fastTakeoff / 事件名归一化）｜轨道 6.641–6.649｜事件审计 6.648｜
  第四层滤镜 6.591–6.631｜无上限原则 + 行星环/粒子 6.632–6.639｜60 fps 基线 6.567。
