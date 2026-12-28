# HyperOrbit 当前基线（交接入口，≤ 50 行）
> 开工读完本文件即开干；收工只更新本文件。细节一律在 `docs\原版对齐台账.md`（按 `6.xxx` grep，禁整读）。
> 接手动作、自检命令、三档判据、五条禁止见根 `HANDOFF.md`；文档地图见 `docs\目录索引.md`。

## 当前状态（最新五步，行末为台账锚点）
- **事件层新发现四处补齐（2026-12-28，6.745）**：重读原版挖出并修掉：① RepeatEvents 字典（`scnGame.cs:970-1085`）——空 tag（schema 默认 `""`，`"".Split(" ")` 得一个空 token）会展开同砖 tagless 事件；按事件 eventTag token 顺序取**第一个**命中的 key，同砖同 token 后写覆盖先写 ⇒ 一条事件最多展开一次（旧实现逐条 rep 各展开会多副本）；`RawRepeatEv` 缺键默认改 schema 值（repetitions/floorCount=1、exec_cur=False；Floor 取参用 floorCount；共享解析暂存 `mgap_len` 缺键=-1 哨兵：MoveTrack/RecolorTrack 按 0、RepeatEvents 按 1）。② hitbox 注册 = `hitbox != None`（Kill 与 Event 都注册），空 hitboxEventTag 回落 `"NO TAG"`（整串带空格不可达、实际惰性）。③ SetInputEvent 的 targetEventTag 捕获（`ffxSetInputEventPlus.cs:26-39`）：同组件砖 + eventTag token 含 targetEventTag **整串**的效果不进时间轴（`Chart::input_captures` / `event_manual()` 全表接入），按键 `trigger_input_event` 只触发捕获集、不拆 targetEventTag。④ StartEffectWithOffset（`ffxPlusBase.cs:105-114`）：tag/判定槽/hitbox 触发按 `delay_ns = (t_ns - tiles[fl].t_ns) * speed²` 延迟起跑（`TaggedAction.delay_ns` + `VfxState::delayed` + `drain_delayed`）；lossTag 用 `trigger_tags_now` 不延迟、onCheckpointTag 仍即时近似。`sys_gate` 0i 七谱 28 断言。`build` + `dev_check` + `SYS_GATE` 全绿，冻结帧 `A5075B34E237` 未动；债务 6 条见台账 6.745 第六节
- **条件收编口径归一 + ScaleRadius 退出 RepeatEvents 展开（2026-12-28，6.743）**：6.736 曾在 `chart.cpp` 留过一段 raw 层 `gate_vec`（`has_tag_token` 逐 token 匹配）直接 `remove_if` 掉 `raw_*`，与 6.742 的 `cond_owns`（整串相等）双套并存，口径三处不同（token vs 整串、`none` 只认 2 值 vs 6 值、漏 `perfect` 槽）⇒ `eventTag:"a b"` 会被槽 `"a"` 误删（原版整串 `"a b" != "a"` 不收编、应照常自动播）。整段删除，口径只留 `cond_owns`（`chart_events.cpp:294-302`）。另：`ScaleRadius` 属原版 `soloTypes`（`EditorConstants.cs:247`），`scnGame.cs:1056` 在展开内层循环 `break` 不复制，我方 `expand_vec` 把它也展开了 ⇒ 覆盖改 21/22。`build` + `SYS_GATE` 全绿（`SHA256=A5075B34E237` 未动）。债务 4 条见台账 6.743 第四节：① 收编判定原版看**事件起始砖** `floor2`，我方看展开后砖（多砖展开时部分副本漏收编）② 显式空串 `eventTag` 会被原版空槽收编 ③ 同砖两条 `SetConditionalEvents` 原版 `dictionary2.Add` 抛重复键 ④ `active` 过滤未逐例核
- **条件收编：起始砖 + schema 缺键默认 "NONE" + 空串槽语义（2026-12-28，6.744）**：① 收编判定按原版 `scnGame.cs:1022` 的**事件起始砖** `floor2`（不是 RepeatEvents 展开后的砖），命中即 break 不再复制副本 ⇒ 21 个 raw 结构加 `origin_floor`，`chart.cpp` 展开前 stamp + 提前 `chart_build_cond_owned`，`expand_vec` 跳收编、`chart_events.cpp` 22 处 `cond_owns` 改 `origin_floor`；② 原版 `LevelEvent.Decode` 对缺键填 schema 默认：`eventTag`→`""`、`SetConditionalEvents` 12 键→`"NONE"`，`noneTags` 不含 `""` ⇒ **显式空串槽**会收编同砖无 tag 的 23 类 schema 事件，缺键槽（"NONE"）不会；`RawCondEv.has_mask` + `cond_resolve_slots()` 统一派发与收编，顺带修 `NONE` 不回落 hitTag/barelyTag/missTag 与 loss/oncp 缺 none 过滤；③ `ScaleRadius` 原版无 eventTag schema ⇒ 永不收编（`false`）；④ 债务 5/6 收口：同砖双条件事件原版 `dictionary2.Add` 抛异常（我方容忍，故意差异）、`active` 已有 `chart.cpp:2220` 全局跳过（等价）。`sys_gate` 0h 五谱 11 断言。`build` + `SYS_GATE` 全绿，冻结帧 `A5075B34E237` 未动
- **被条件槽收编的效果不进时间轴（2026-12-28，6.742）**：`scnGame.cs:1790-1819` —— 砖上 `conditionalInfo` 置位的效果 `triggered=true` 且**不**进 `scrVfxPlus.effects`，只由判定槽播；我方过去两边都播（双发），没打中也照播。新增 `Chart::cond_owned`（`(floor,tag)` 二分，`cond_owns()`）+ 各事件结构 `manual_only`；条件事件解析块为此前移到 `dur_from_beats` 之后（粒子烘焙早期就要用）。已接通：`SetText`（settled 只跳应用、游标照推）、`SetDefaultText`、`SetObject`（settled + 并行扫）、`SetParticle`/`EmitParticle`（烘焙循环）、`PlaySound`（只压 `extra_gain_`，`sound_cues_` 保真值）、`SetInputEvent`（闸门挑选跳过）、`Flash`/`ShakeScreen`/`CustomBackground`/`Bloom`/`ScalePlanets`/`ScaleRadius`/`HallOfMirrors`/`ScreenTile`/`ScreenScroll`（各 `manual_only` 一行）。**其余 6 张（move_track/recolor/camera/filter/move_deco/fps）在解析期整条 `continue`**（不进表 ⇒ 不补间、不建索引、不烘焙），12 张时间轴表全覆盖，累计 21 项；`sys_gate` 0g 端到端钉住两种接法（打标 / 解析期丢弃）；门禁失败时末尾回显 `[GATE FAIL] file:line`（日志 `temp\sys_gate_out.txt`）。`build` + `dev_check` + `SYS_GATE` 全绿，冻结帧 `A5075B34E237` 未动
- **条件事件槽的"无"哨兵值（2026-12-28，6.741）**：原版 `RDUtils.cs:25` 的 `noneTags = {"NONE","无","無","AUCUN","ŽÁDNÝ","NICHTS"}`（全大写 `NONE`）经 `NullIfEmptyConditionalTag` 归一成 null，六个判定槽随后 `?? hitTag/barelyTag/missTag` 回落；我方 `cond_slot_tag` 只判 `empty()`，而 AO 编辑器这些字段默认值常就是 `"NONE"` ⇒ 回落被整段跳过。修法：加 `is_none_cond_tag()`，末判 `empty() || is_none_cond_tag(*tag)`，**只改六槽**（`lossTag`/`oncpTag` 原版不过归一，`"NONE"` 在那两槽是有效 tag）。同层另三条已坐实等价、不改：`IsPerfect()→perfectEffects` 与我方 margin 3/4/5→`perfect` 同构；`TooEarly/TooLate` 属 miss 路径（我方命/miss 两处派发互斥）；`earlyPerfectTag`/`latePerfectTag` 同时回落 `hitTag` 的叠加也一致。`runOnHit` 触发点（原版"经过该砖"vs 我方 `t_ns` 到点）记为债务。`sys_gate` 0e 块钉三个哨兵。`build` + `dev_check` + `SYS_GATE` 全绿，冻结帧 `A5075B34E237` 未动。
- **粒子与音效的 tag 手动重放（2026-12-28，6.739）**：`SetParticle`/`EmitParticle` 现在也能被 `eventTag` 重放。`chart.h` 新增 `ParticleSetEv`/`ParticleEmitEv` + `Chart::particle_set_events`/`particle_emit_events`（补间生成抽成 `ho_particle_twens`，与烘焙共用同一份算法）；`VfxState` 增 `manual_ptwens`/`manual_pbursts`，`trigger_tag` 增 `TFX_PTW`/`TFX_PEMIT`（按 tag 匹配粒子装饰、补间整体平移到触发时刻）；粒子求值块把「烘焙表 ∪ 手动表」按 `t0` 合并后求值，烘焙数据一个字节不改。`sys_gate` 从"只钉烘焙"扩到"生产端+消费端"，并当场逼出"手动表不能整表清空"这条语义修正（同 eventTag 常挂多条 SetParticle）。`build` + `dev_check` + `SYS_GATE` 全绿，冻结帧基线未动。`PlaySound` 同批接通：`Chart::PlaySoundEv` 补 `event_tag`、`TaggedAction::src` 在排序后登记，`TFX_SOUND` 记 `VfxState::manual_sounds`，`AudioEngine::trigger_play_sound` 走独立 `rt_sfx_` 队列让音频线程即时起 voice（不动加载期 `extra_*` 排程表）。**事件派发层的手动重放至此全部接通。**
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
