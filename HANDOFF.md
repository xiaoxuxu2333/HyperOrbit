# HANDOFF — 接手 HyperOrbit 的第一小时

状态真源是 `docs\CURRENT.md`（46 行，最长单行 129 字符，**超 50 行就该往下沉**）。本文件只解决两件事：入口不丢关键信息、有一组「跑得通 = 环境对」的自检。
历史在 `docs\原版对齐台账.md`：6011 行 / 42.7 万字符 / 141 个 `6.xxx` 小节（6.5xx 69 个、6.6xx 64 个），**读不完，只能按编号 grep**（锚点见 §6）。

## 0. 五分钟自检（三条，任一条失败就别往下走）

```
python scripts\embed_shaders.py      # 期望「重写 0 个」= post.hlsl 与生成物已同步
.\build.ps1 -Fast -NoEmbed          # 期望 Built successfully: build\HyperOrbit_fast.exe
.\tests\dev_check.ps1               # 期望 DEV_CHECK PASS（约 20–40s）
```

`tests\dev_check.ps1` 串起全部闸门：**全量结构门禁（`check_total.py` T01–T14：include 可解析 / TU 登记双向 / 文件头 / 编码卫生 / 台账编号 / 欠账登记 / shader include 图 / 事件 TU 三向一致 / systems 目录 / 门禁总表自洽 / 构建警告棘轮 / 死概念哨兵 / 空 Mods 哨兵 / 调试产物哨兵）**、滤镜登记、`PostConstants` ↔ `post.hlsl` cbuffer、shader 生成物同步、已存在 `.adofai` 未改、注释指针可落地、全系统回归门禁。每条管什么、管不到什么见 `docs\门禁总表.md`（加新门禁必须同时登记那张表，否则 T10 会红）。
**它输出 PASS 才有资格提交**，比任何人的主观判断可靠。`check.ps1` / `verify4.ps1` 已停用，`temp\baselines*` 只作历史。

## 1. 代码在哪（实测计数）

| 位置 | 内容 | 实测 |
| --- | --- | --- |
| `src\filters\*.cpp` | CPU 求值，一 `FilterType` 一 TU | 85 个 |
| `src\filters\*.hlsl` | GPU 代码块，按渲染块切 | 66 个 |
| `src\events\*.cpp` | 一事件一 TU | 54（53 事件 + `one_shots.cpp` 调度器） |
| `src\systems\` | audio camera flow input judge planet post render time track | 10 个目录 |
| `src\shaders\post.hlsl` | 3279 行，66 条 `#include "../filters/*.hlsl"`（4 空格缩进） | |

**两个最容易搞错的点**

- `.cpp` 和 `.hlsl` **不是一一对应**：42 个 `.hlsl` 没有同名 `.cpp`。`Gen.hlsl` 一个文件顶 `gen_kind` 整个生成式大类；`Mirror` / `Fisheye` 这类纯变换的 CPU 侧不在同名文件里。查 GPU 代码 → `src\filters\<名>.hlsl`；查参数求值 → 同名 `.cpp`，没有就 grep `filter_temps.h`。
- `chart.cpp` 不在 `src\` 根，在 `src\systems\track\chart.cpp`（6.560 系统分层搬过去的）。本文件里所有指针都是搬完之后的位置。
- 谱面这条线 6.665–6.667 已按职责拆成 6 个 TU（见 `src\systems\README.md` 目录树）：`chart.cpp` 3481 行只负责读 → 摆砖/时间轴 → 登录，
  事件换算在 `chart_events.cpp`（`ChartRawEvents` 引用视图接线），工具在 `chart_util.cpp`，滤镜名映射在 `chart_filter_map.cpp`。
  `flow\` 同理：`main.cpp` 709 行只剩入口与主循环，窗口过程在 `input\win32_window.cpp`。

## 2. 三件曾经卡住的（现已全部闭环，结论别推翻）

1. **Arcade（6.601，已闭环，B 类锁 `_TimeX` 通过）** — 查清真值 `CameraFilterPackLegacy_TV_ARCADE` 三处实错：无 `_Distortion` `lerp`（100% CRT 输出）、`jit` 中 `21*qym` 误写 `cos`、Unity Y-up 与 D3D Y-down 未翻转。已在 `render_pc.inl`（`arcade_on=1/2/3`）+ `post.hlsl` 分流 Legacy/Advanced，锁相 `-0.23434` 实机 37 帧平均 **`meanΔ 0.0910` / >8% 均值 `0.00%`**（f01–f36 全 0.00%，f00 0.01%）。`ArcadeWarp()`（`post.hlsl` L851）与两段模式段（`copy_mode > 5.5`）暂保留。
2. **探针谱参数整串丢（6.607 已闭环）** — `tools\make_filter_charts.py` 已硬化为将 `filterProperties` 字典序列化为 `"k": v` 字符串并支持 `--suffix`；全量审计 `charts\filters\one\*.adofai` 为 `dict=2 / str=94 / str_empty=21`（旧谱不动，新建 3 个 `*__nz.adofai` 探针谱）。
3. **第四层 11 支原版高频已全部清零**（6.603–6.605）；**6.606–6.607 SetFilterAdvanced 批**：`TV_WideScreenHorizontal`（`0.0000`）与 `TV_Chromatical2__nz`（去 `render_pc.inl` 二次 `*0.01f` 后 **`0.0018` / >8% `0.00%`**）过 A 类；`Fly_Vision__nz`（修 `gFly` Y 翻转，`46.89→2.8807`，50/90% 分位 `[0,0]`）与 `Blur_Movie__nz`（`2.9213 / max 80 / >8% 10.90%`）已完成非零参实测。

## 3. 判据三档（全项目最贵的知识，别自己另立标准）

- **A 类 确定性算术**：`meanΔ ≤ 2` 且 `>8%` 列为 0。样板：Invert 0.0018 / Sepia 0.0011 / Pixelate 0.0074。
- **B 类 时间相位敏感**：先锁 `_TimeX` 再按 A 类比。Waves `meanΔ 3.62` 判过，依据是逐行位移场 avg 0.75px / max 2px（残差是 1px 棋盘格对 1~2px 位移的摩尔纹）。
- **C 类 hash / Random / 粒子**：只比效果类型与统计量，**逐像素对不上是正常的**。Compression 的 `frac(sin(t·565.9)·43758.5)` 在 t≈120 时自变量 67908、float32 ulp 0.0078，seed 不可预测。别把这类报成 bug。

跑一支的模板：

```
.\tools\repro_60fps.ps1 -Chart "charts\filters\one\<组件名>.adofai" -Truth "<name>_truth" -Ours "temp\<name>_ours" -Log "temp\<name>_ours\o.log" -Tiles "0,17" -From 17.0 -To 17.6 -NoVideo
python temp\pixdiff2.py temp\<name>_truth temp\<name>_ours
```

## 4. 五条禁止（每条都真踩过）

1. **不许凭观感调参**。数值只取 `temp\evidence\`（3137 文件 / 27.6 MB）里的反编译 IL / shader asm / prefab 真值。
2. **不许改已存在的 `.adofai`**。`check_charts.ps1` 会 FAIL；要新画面就新建谱。
3. **不许在 `post.hlsl` 原位加行**。子文件里多一行（哪怕一句注释）展开后字节就不等价，`embed_shaders.py` 的 hash 会变、对拍会整体飘。
4. **`repro_60fps.ps1` 的 `-Ours` 必须带 `temp\` 前缀，`-Truth` 相反**。传错会把帧写到仓库根，而 `temp\` 里留着上一次的旧帧，于是「改了 shader 没生效」可以骗你四轮编译。
5. **不许用临时脚本反复替换大文件里的代码**（用户明确批评过）。要改先拆到小文件再改。

## 5. 单滤镜谱命名（6.602 起）

谱名 = 事件真正启用的组件类名，大小写一致：

- `SetFilter` → 查 `src\filter_order.h:121` 的 `kLegacyMap`（40 条）
- `SetFilterAdvanced` → 直接用事件 `filter` 字段，`/` 换 `__`
- 多份加 `__<原名>`；原文件名本来就等于组件名加 `__std`；组合谱用 `+` 连接；零 filter 事件的关闭基线用 `NoFilter__<原名>`
- 映射表 `docs\滤镜单谱清单.md`（165 条映射）；`charts\filters\one\` 现有 273 个谱（含后续 `__nz` 探针）；`backup.adofai` 是原版编辑器自动产物，不动也不进守卫

**为什么必须这样**：`CameraFilterPackLegacy_TV_ARCADE` 与 `CameraFilterPack/TV_ARCADE` 是两支不同 shader（3272 B vs 3269 B，前者不做 UV 变形）。谱名用简写时无法区分真值跑的是哪支，6.601 就是这么撞进去的。

## 6. 台账锚点（只查这几个，别通读）

`6.586` 探针谱 raw 矩阵整体作废 / `6.592` Pixelate 的 floor+ceil 与 `-Ours` 前缀坑 / `6.596` Glitch 归因被推翻 / `6.600` 滤镜代码拆分与构建链三处改动 / `6.601` Arcade Legacy 变体 / `6.602` 谱名统一 / `6.640` 拍长唯一式 / `6.648` 事件审计 / `6.650` 音频总线与采样 / `6.660` 流程八态 / `6.663` 输入收尾。
查别的：`grep -n "^## 6\." docs\原版对齐台账.md` 看清单，或读 `docs\目录索引.md`。

## 7. 并行提示

同盘两个 agent 会互相踩：`build\HyperOrbit_fast.exe` 被占用、`temp\ccache` 争用、`temp\<name>_ours` 出帧目录同名覆盖。要并行就分工——一方改 `src`，另一方只读验证，同一时刻只有一个跑 `dev_check` 或出帧。
