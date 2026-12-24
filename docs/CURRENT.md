# HyperOrbit 当前基线（交接入口，≤ 50 行）
> 新会话开工读完本文件即停手开干；收工只更新本文件，详细历史在 `docs\原版对齐台账.md`。

## 当前状态

- **基线版本**：6.550（分支 `fix/camera-default-zoom`，未推远端）；6.550 = MoveTrack **逐帧 60 fps** 对拍（144/144 帧 max|dp| 0.017 砖）；6.549 = `temp\Nintro_lv\N_intro_1loop.adofai`（7 砖闭环）几何全等；6.548 = Floor 型 RepeatEvents 步长 `1+gapLength` → `max(1,gapLength)`（原版 `num*gapLength`，`scnGame.cs:1047-1052`）；6.547 = MoveTrack 四条语义一致化（起算砖 / 覆盖式合成 / 500% 缩放 / +25 ms 起跑延迟）；6.542 = 无 MoveCamera 的谱默认 zoom 不随 BPM 变；6.541 = 逐砖 MoveTrack 起算时刻晚一块砖（**已被 6.546/6.547 推翻**）
- **6.550 逐帧对拍**：探针 `rfps=60 nodisk=1` 拿真 60 Hz 真值（`capFps=60`），t=1.000–3.400 共 144 帧（127/143 帧砖在飞、峰值 2.79 砖/s）同刻配对：max|dp| 0.017 砖、mean 0.0065、无帧 >0.02、scale 0.000、等效时间残差中位 4.77 ms 且正负混号（+25 ms 与原版同相位）。**纠正 6.549**：41 fps 真值上 t=3.0–3.35 的 0.03–0.07 是真值标签早一帧（≈24 ms）的伪影。盲区：t<0.97 无 60 fps 真值（帧驱动 catch_t≈0.973）、本谱 `angleOffset:1260` 在 rotz 上恒 0 故未验 tile 旋转/缩放。
- **6.548 RepeatEvents 步长（已落地，详见台账）**：`gapLength:1` 的谱此前隔一块砖铺副本 ⇒ **奇数号砖整段丢位移**（`charts\N_intro.adofai` t=6.0 砖 1/3/5 差 −2.00、偶数砖全对）。改后同谱 9 个时间点 × 25 砖 max|d| ≤ 0.018；`level - core.adofai`（85 条 RepeatEvents 均无 `gapLength` 键）t=6.0 全 12 砖 0.010、t=202/203.5 仍 0.148/0.001 无回归。全库扫描 1107 条带 `gapLength` 的 RepeatEvents 取值全为 1。未闭合：`executeOnCurrentFloor=false` 的 Floor 型 offset 项、`gapLength>1`（源码支撑无样本）。
- **6.547 MoveTrack 一致化（已落地，详见台账）**：①起算取**事件砖** entryTime（撤 6.541 的 8 行，2758 条偏早一块砖已消）；②同砖多事件**覆盖式合成**（绝对目标 + 后建 Kill 前一条，不累加）；③`scale` 数组 `[500,500]` 之前整条丢失（共享键解析只填装饰字段），已按 `evnt["scale"]/100` 生效；④补 **+25 ms（1.5 帧）起跑延迟**（原版 startTime 后第一帧 ApplyEvent、DOTween 再下一帧才 tick，五砖 scale 曲线反解 mean 0.027 s）。
- **验收口径**：**刺激图目检**（`docs\工程记忆.md` §59，2026-12-24 已在该文件恢复活条目）。`tools\check.ps1`、`tools\verify4.ps1` 均已停用，下文出现的「6 点零差异对拍 / `cmp2.py` / `temp\baselines*`」一律按历史记录读，**不是准入判据**。
- **门禁（2026-12-24 收紧）**：`dev_check.ps1` 现含 **6 道**闸门——滤镜登记（扫描扩到 cpp/h/inl/hlsl）、PostCB 对齐、`gen\` 与 `.hlsl` 同步、已存在 `.adofai` 不许改、注释指针可落地（`comment_links_check.py`）、`--snap` 烟测。
- **本轮任务**：新谱子 `charts\N by 土豆(original ver.)\…\level.adofai`（1916 砖 / 250 装饰 / 1801 事件 / 11 条 Bloom）对标竞品 ~1000fps；**尚未达标**。
- **离线取证管线（2026-12-24 新建）**：`tools\orbitprobe` 的 `framedump=1` 逐帧落 `frames/tiles/decos/filters.csv`（`nodisk=1` 不抓像素，全程 14740 帧 5.5 min）；`tools\orbitprobe\offline_dump.ps1 -Mode data|img`；消融谱 `tools\make_ablation_charts.py`。用户消融谱 `level_filtered_filtered.adofai`（无装饰/无 MoveCamera）是相机与几何的干净真值底。
- **6.551 帧 PNG 目检（已定位，未修）**：`temp\Nintro1_60px` 145 帧双边 PNG + `sbs\` 并排 + `sbs.mp4` 一看就露——我方 7 砖全程带 ±4 世界单位 + 75° 散开，原版紧凑。根因：`render_tiles.inl:365` 的 `startD = nextEntry + beats_behind(=-100)*beat` ⇒ u≡1，且这是**叠加层**，MoveTrack（绝对目标）覆盖不掉；原版那个 tween 落在同一 transform 上、被后续 Position tween Kill。`HYPERORBIT_NOANIM=1` 关掉动画层后 bbox 524×672 → 288×250（真值 214×168，仍差 1.35–1.5× ≈ tileSize 1.5，另立）。
- **6.547⑤ 残差归因（已证实，非 MoveTrack）**：t=198–201.5 的 mid-flight 差 1.6–2.8 格来自 `ffxFloorDisappearPlus` 的 Scatter——真值那批砖在 MoveTrack 起算前已被 `Random.Range(-4,4)` + `Random.Range(-75,75)` 打散并停住（t=199.9 的 1512 号：真值 = 原位 +(2.05,-0.54)、rot −57.3°，我方仍在原位 rot 0）；Scatter 是独立 DOTween、不进 `moveTweens`，MoveTrack 从被打散的位置起跑、终点才是绝对量 ⇒ 收尾 0.000、mid-flight 随随机值差。我方 `render_tiles.inl:271` 用下标哈希代替 `UnityEngine.Random`（为可对拍）⇒ 这一段 mid-flight 天生不可对拍，要更像只能调散射统计/时机。
- **实测基线**（RTX 3060 1600×900 Fast，`--smoke --start <t> HYPERORBIT_PROF=1`，去前 60 帧）：
  - `t=120`（Bloom+Grain+Contrast 段）：`wait 3.856ms | p50 5.224ms (191.4 FPS) | p90 6.152ms`
  - `t=139`（MotionBlur200+Fisheye47）：`wait 1.360ms | p50 1.798ms (556.2 FPS)`
  - `t=205`（MotionBlur300+Fisheye47+Contrast）：`wait 3.776ms | p50 5.017ms (199.3 FPS)`
  - `t=350`（Focus100+MotionBlur200+Fisheye48）：`p50 2.039ms (490.3 FPS)`
  - 对照：`NOFILTER+NOBLOOM` 纯场景 `wait 0.141ms / p50 1706fps`；`NOFILTER`（留 bloom）1249fps；`NOBLOOM`（留滤镜）197fps。

## 本轮已落地（保留在源码）

1. **Bloom 乒乓链 P/Q 靶降半分辨率**（`renderer.h`、`core.inl:683-684`、`render_post.inl:430-447`）：`bloom_pw_/bloom_ph_ = width/2×height/2`，乒乓趟 viewport/texel 同步半分辨率；B/D（med/lrg 293×165）与 AddBloom 双线性采样不变。
2. **装饰初值可见性粗筛**（`vfx.h`、`vfx.cpp:1074-1083`）：缓存期构建 `tag_vis_groups` 与 `deco_init_hidden`；eval fast-path 跳过 `deco_init_hidden`。本谱 250 装饰 / 225 relTo=Tile、24 relTo=Camera，CPU 侧收益有限（vfx max 0.116ms）。
3. **逐砖 MoveTrack**（`chart.cpp` + `vfx.cpp`）：起算砖、覆盖式合成、`scale` 数组、+25 ms 起跑延迟四条见上「6.547」；探针 `HYPERORBIT_MTDBG=1`（逐帧参与求值的事件）、`HYPERORBIT_MTLIST=lo,hi`（解析后的全量事件表）、`HYPERORBIT_TILEPOS=lo,hi`（逐砖 x/y/rot/scale/opacity，可与 `tiles.csv` ÷1.5 直比）。
4. **对拍边界**：原版播放头前方 ≥10 块（本谱 #58 起）每次启动位置随机 1.5–5.8 格（Scatter 的 `Random.Range`），**不可对拍**；只比已安定砖与播放头 ±10 块内的飞行砖。

**6 点快照验收结论（2026-12-21，历史口径，判据已换），基准 `temp\baselines_cur\`，对比脚本 `temp\audit\cmp2.py`）**：当前重建源码对旧基线 5/6 逐像素一致（midspin_0 / arche_15 / arche_182 / mm2_20 / mm2_362 均 0/0）；F1/F2 在这 6 点无可测画面改动。旧记录中 arche/mm2 四点低幅差异来自过期 9:08 二进制，重建后已消解。唯一未解释差异：`coal_10` MAE 8.6171/max255，F1/F2 已排除，根因 unknown，待原版 `.raw` 探针分层取证；定位前不动默认背景/轨道砖渲染。完整归因/剖面/优化评估见 `temp\audit\worker_reports\FINAL_integrated.md`。

## 已尝试并回退（当前源码已复原，勿再沿用）

- 末段 `PostFastTailPS` 特化、单滤镜 `post_single_pso_` 启用：均因与 `fxc /Od` 巨型 PS 存在微量浮点/UNORM 差异，快照对拍不过，已回退旁路（`false &&`）。
- `PostMotionBlurPS` / `PostSingleFilterPS` 历史上就是被安全旁路的；特化 shader 接生产路径前必须先过 6 点 `--snap` 零差异。

## 关键卡点（快照对拍 / 性能）

- 日常对拍基准改用 `temp\baselines_cur\`（当前工作区源码重建，确定性已验）；旧基线 `temp\perf2k_r3_base\` 仅作历史对照。
- `coal_10` 大块差异（8.6171/255）根因未定位：谱面 0 装饰/0 背景图/背景形状 Disabled，亮形为「竖条+中横带」十字形；需原版探针分层读回背景层/轨道层归属。
- **逐趟 GPU 成本不可测**：源码无 D3D12 时间戳查询（QueryTimestamp 0 命中），趟循环无 `prof_now_ms` 埋点；`[Prof]` 只到整帧五段。要定量单趟重滤镜须先加埋点。
- 剖面（t=120 四组对照）：滤镜链增量 ≈4.57ms（≈72%），bloom 附加 ≈1.16ms（≈18%）；最可疑重滤镜 MotionBlur / BlurFocus / Blur(BlurGaussian)，未逐趟定量。
- 优化路线排序：C（Bloom 趟数/分辨率复核，回滚成本最低）→ A（MB 240×135 速度场 RT）→ B（纯逐像素滤镜 `/Od` 迷你入口，零差异与 O3 冲突，最后做）。
- 6 点谱面/时间点：`1_midspin 0.0`、`Arche [FULL] 15.0/182.0`、`The Sun - Coal/level.adofai 10.0`、`Ciforance II 20.0/362.0`；ppm 对比脚本 `temp\audit\cmp2.py`。

## 下一步（剩余主瓶颈）

- **GPU wait 主导**：链上每趟都跑巨型 `PostPS`（`fxc /Od`），9 趟时 p50 被压到 ~5ms。`NOFILTER` 即 1249fps ⇒ 瓶颈在滤镜趟（含 MotionBlur 11 次 `SceneColAt` 采样 + Fisheye/Aberration/Contrast），不在场景绘制、装饰或 CPU。
- 可继续方向：① 把 MotionBlur 速度场预计算到独立 RT（240×135 低分辨率），主趟只做 11-tap 采样；② 纯变换型滤镜（Fisheye/Aberration/Contrast/Grayscale/Sepia/Invert）在 6 点零差异前提下走 O3 迷你入口；③ Bloom 链趟数/分辨率复核（`run_level` iters 由 `scale_for(radius)` 决定）。
- **未完成**：Release 全量 `.\build.ps1`、刺激图目检通过、本谱半分辨率/粗筛的画面验收。

