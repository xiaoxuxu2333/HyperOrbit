# HyperOrbit AI 协作指南

C++20 + D3D12 ADOFAI 播放器（LLVM-MinGW `clang++`）。状态真源是 `docs\当前状态.md`（≤ 50 行，**超 50 行就该往下沉**），收工只更新它；历史细节在 `docs\对齐台账.md`（按 `6.xxx` grep，或查 `docs\目录索引.md`）。

## 五分钟自检与命令

```powershell
python tools\embed_shaders.py        # 期望「重写 0 个」= post.hlsl 与生成物已同步
.\build.ps1 -Fast -NoEmbed          # 迭代构建 → build\HyperOrbit_fast.exe
.\tests\dev_check.ps1               # 日常自检（-NoBuild 跳过编译）；PASS 才有资格提交
.\build.ps1                         # 发版构建 → build\HyperOrbit.exe
```

## 验收口径与三档判据

刺激图目检 + 参数真值（细则见 `docs\工程记忆.md` §59）；`temp\baselines*` 只作历史，不能当提交依据。

- **A 类 确定性算术**：`meanΔ ≤ 2` 且 `>8%` 列为 0（样板：Invert 0.0018 / Sepia 0.0011 / Pixelate 0.0074）。
- **B 类 时间相位敏感**：先锁 `_TimeX` 再按 A 类比（如 Arcade 锁相 `-0.23434`、Waves 位移场 avg 0.75px / max 2px）。
- **C 类 hash / Random / 粒子**：只比效果类型与统计量，**逐像素对不上是正常的**（如 `frac(sin(...)*43758)`、PixelSnow 随机相位），别把这类报成 bug。

## 检查：真源是脚本，别在文档里复述

`tests\dev_check.ps1` 串起全部闸门，任一项失败即中止（每条管什么见 `docs\门禁总表.md`，加新门禁必须同步登记否则 T10 会红）：
- 滤镜先登记到 `docs\对齐台账.md` 才许写进 `src`（`tests\fidelity_check.ps1`，欠账 `tests\fidelity_allow.txt` 只许减）；
- `PostConstants` ↔ `post.hlsl` `cbuffer PostCB` 静态校验（`tests\check_postcb.py`）；
- `src\shaders\gen\` 与 `.hlsl` 同步（`tools\embed_shaders.py --check`）；
- 已存在 `.adofai` 不许改（`tests\check_charts.ps1`）；
- 注释指针可落地（`tests\comment_links_check.py`，欠账 `tests\comment_links_allow.txt` 只许减）；
- 全量结构门禁 T01–T14（`tests\check_total.py`）与全系统回归门禁（`tests\run_sys_gates.ps1`：`check_no_caps.py` 无硬上限 + `tests\sys_gate.cpp` 单元测试 + 综合渲染确定性校验）。

## 代码布局（实况与分工）

- **滤镜**：`src\filters\*.cpp`（CPU 求值）与 `src\filters\*.hlsl`（GPU 代码块）**不是一一对应**——`Gen.hlsl` 顶起 `gen_kind` 生成式大类；纯变换的 CPU 侧不在同名 `.cpp` 里。查 GPU → `src\filters\<名>.hlsl`；查参数求值 → 同名 `.cpp` 或 grep `filter_temps.h`。
- **事件**：`src\events\*.cpp`（一事件一 TU + `one_shots.cpp` 调度器）。
- **系统**：`src\systems\` 下 10 个子目录（audio / camera / flow / input / judge / planet / post / render / time / track，见 `src\systems\README.md`）。
- **渲染 3 个 TU**：`renderer.cpp`（设备/资源）、`renderer_build.cpp`（CPU 帧构建）、`renderer_record.cpp`（GPU 录制），共享 `renderer_parts\renderer_shared.h`；其余 `renderer_parts\*.inl` 首行自带职责。
- **谱面与流程**：`chart.cpp` 在 `src\systems\track\`，事件换算在 `chart_events.cpp`，工具在 `chart_util.cpp`，滤镜映射在 `chart_filter_map.cpp`；`main.cpp` 只留入口与主循环，窗口过程在 `input\win32_window.cpp`。
- **单滤镜命名**：`SetFilter` 按 `src\filter_order.h` `kLegacyMap` 对应组件类名；`SetFilterAdvanced` 直接用事件 `filter` 字段（`/` 换 `__`），避免简写混淆变体（如 Legacy `TV_ARCADE` vs Advanced `TV_ARCADE`）。

## 归档与检索

台账 6.0–6.490、`工程记忆` §9–§59 的流水在 `docs\archive\`；`src` 注释引用旧编号属正常，勿当断链。
大文档按 `6.xxx` grep，或查 `docs\目录索引.md`（`python tools\make_doc_index.py` 生成，勿手改）。
常用锚点：`6.586` raw 矩阵作废 / `6.592` Pixelate / `6.596` Glitch / `6.600` 滤镜拆分 / `6.601` Arcade / `6.602` 谱名统一 / `6.640` 拍长 / `6.648` 事件审计 / `6.650` 音频 / `6.660` 流程八态 / `6.663` 输入。

## 纪律与禁止事项

- **真值优先**：复刻数值只取反编译 IL / shader / prefab 真值（`temp\evidence\`），禁止凭观感猜参调参。
- **禁止设人为上限**：任何缓冲区、贴图槽、描述符堆、粒子数、弹字数、CB 槽、字号与视频分辨率均不得设置人为硬顶或静默截断，必须按需动态扩容；性能优化留待后续专门处理。
- **永久删除**：删文件一律永久删除（`Remove-Item -Force` / `os.remove`），不丢回收站。
- **启动原版 ADOFAI**：只走 `tools\orbitprobe\run_probe.ps1`（钉住工作目录）；手敲启动会让 UMM 在仓库根生成空 `Mods\`（`T13` 会红）。
- **不落磁盘缓存与 CB 布局**：谱面缓存与 dxbc 缓存均已移除，exe 运行后不得生成任何缓存文件；不动 `FrameConstants` CB 的字节布局。
- **不改已存在 `.adofai`**：`check_charts.ps1` 会 FAIL；要新画面就新建谱。
- **不在 `post.hlsl` 原位加行**：`post.hlsl` 多一行会导致展开字节偏移与 `total_allow.txt` 漂移。
- **禁止用临时脚本反复替换大文件**：要改先拆到小文件再改。
- **并行注意**：同盘多 agent 需避免同时占用 `build\HyperOrbit_fast.exe`、争用 `temp\ccache` 或覆写同一出帧目录；同一时刻只由一方跑构建/自检/出帧。
