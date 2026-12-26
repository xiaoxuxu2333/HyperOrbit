# HyperOrbit AI 协作指南

C++20 + D3D12 ADOFIA 播放器（LLVM-MinGW `clang++`）。接手先读 `HANDOFF.md`（自检命令 / 目录实况 / 三档判据 / 禁止事项），
再用 `docs\CURRENT.md`（≤ 50 行）确认状态基线；收工更新 CURRENT。

## 验收口径

刺激图目检 + 参数真值（细则见 `docs\工程记忆.md` §59）。像素闸门 `tools\check.ps1`、`tools\verify4.ps1` 已停用；
`temp\baselines*` 里的冻结帧只作历史，不能当"能不能提交"的依据。

## 命令

| 用途 | 命令 |
| --- | --- |
| 迭代构建 | `.\build.ps1 -Fast -NoEmbed` → `build\HyperOrbit_fast.exe` |
| 日常自检 | `.\tests\dev_check.ps1`（`-NoBuild` 跳过编译）；PASS 才有资格提交 |
| 发版构建 | `.\build.ps1` → `build\HyperOrbit.exe` |

## 检查：真源是脚本，别在文档里复述

`tests\dev_check.ps1` 串起全部闸门，任一项失败即中止 —— 滤镜先登记到 `docs\原版对齐台账.md` 才许写进 src（`tests\fidelity_check.ps1`，
欠账 `tests\fidelity_allow.txt` 只许减）、`PostConstants` ↔ `post.hlsl` cbuffer（`tests\check_postcb.py`）、`src\shaders\gen\` 与
`.hlsl` 同步（`scripts\embed_shaders.py --check`，缺 python 直接构建失败）、已存在 `.adofai` 不许改（`tests\check_charts.ps1`）、
注释指针可落地（`tests\comment_links_check.py`，欠账 `tests\comment_links_allow.txt` 只许减）、**全系统回归门禁**（`tests\run_sys_gates.ps1`：
`check_no_caps.py` 无硬上限静态检查 + `tests\sys_gate.cpp` 9 大系统单元测试 + 综合渲染确定性校验）。

## 归档与检索

台账 6.0–6.490、`工程记忆` §9–§59 的流水在 `docs\archive\`；src 注释引用这些旧编号是正常的，别当断链。
大文档按 `6.xxx` grep，或查 `docs\目录索引.md`（`python tools\make_doc_index.py` 生成，勿手改）。

## 需要判断的

- 复刻数值只取反编译 IL / shader / prefab 真值（`temp\evidence\`），禁止凭观感猜参调参。
- **禁止设人为上限**：任何缓冲区、贴图槽、描述符堆、粒子数、弹字数、CB 槽、字号与视频分辨率均不得设置人为硬顶或静默截断，必须按需动态扩容；性能优化留待后续专门处理。
- 删文件一律永久删除（`Remove-Item -Force` / `os.remove`），不丢回收站。
- 启动 ADOFAI 只走 `tools\orbitprobe\run_probe.ps1`（钉住工作目录）；手敲启动会让 UMM 在仓库根生成空 `Mods\`（`T13` 会红）。
- 不落磁盘缓存：谱面缓存与 dxbc 缓存均已移除（2026-12-19），exe 运行后不得生成任何缓存文件；不动 `FrameConstants` CB 的字节布局。
- 渲染是 3 个 TU：`renderer.cpp`（设备/资源）、`renderer_build.cpp`（CPU 帧构建）、`renderer_record.cpp`（GPU 录制），
  共享 `renderer_parts\renderer_shared.h`；其余 `renderer_parts\*.inl` 首行自带职责。
