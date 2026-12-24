# HyperOrbit AI 协作指南

C++20 + D3D12 ADOFIA 播放器（LLVM-MinGW `clang++`）。开工读 `docs\CURRENT.md`，收工更新它（≤ 50 行）。

## 验收口径

**看刺激图目检**（`docs\工程记忆.md` §59）。`tools\check.ps1`（2026-12-18 停）、`tools\verify4.ps1`（2026-12-17 停）都不是准入闸门，
`temp\baselines*` 里的冻结帧只作历史记录。别拿"零差异对拍"当能不能提交的依据。

## 命令

| 用途 | 命令 |
| --- | --- |
| 迭代构建 | `.\build.ps1 -Fast -NoEmbed` → `build\HyperOrbit_fast.exe` |
| 日常自检 | `.\tools\dev_check.ps1`（`-NoBuild` 跳过编译）；PASS 才有资格提交 |
| 发版构建 | `.\build.ps1` → `build\HyperOrbit.exe` |

## 已写成检查的，别再靠文字记

`dev_check.ps1` 串起下面全部，任一项失败即中止：

- 滤镜必须先在 `docs\原版对齐台账.md` 登记 → `tools\fidelity_check.ps1`（扫 src 递归 cpp/h/inl/hlsl，排除 gen\；历史欠账在 `tools\fidelity_allow.txt`，只许减不许增）
- `PostConstants` 与 `post.hlsl` 的 cbuffer 对齐 → `tools\check_postcb.py`
- `src\shaders\gen\` 与 `.hlsl` 同步 → `scripts\embed_shaders.py --check`；缺 python 时 build 直接失败，不再静默用旧头文件
- 已存在的 `.adofai` 不许改 → `tools\check_charts.ps1`（charts/ 未被 git 跟踪，靠内容哈希清单；新增谱面不受限，确需改谱面要显式 `-Freeze` 重冻）
- 注释里引用的坐标必须能落地 → `tools\comment_links_check.py`（台账编号 6.xxx / `docs\`·`tools\` 路径 / `文件:行号` / `§章节` 逐个存在性校验；历史欠账在 `tools\comment_links_allow.txt`，只许减不许增）

## 归档在哪（2026-12-24 瘦身）

台账 6.0–6.490 在 `docs\archive\原版对齐台账_归档_6.0-6.490.md`；`工程记忆` §9–§59 的流水在 `docs\archive\工程记忆_归档_流水.md`。
src 注释引用这些旧编号是正常的，别当断链。

## 还剩需要判断的

- 复刻数值只取反编译 IL / shader / prefab 真值（`temp\evidence\`），禁止凭观感猜参调参。
- 删文件一律永久删除（`Remove-Item -Force` / `os.remove`），不丢回收站。
- 改 `.horb` 结构必须升 magic；不动 `FrameConstants` CB 的字节布局。
- 渲染是 3 个 TU：`renderer.cpp`（设备/资源）、`renderer_build.cpp`（CPU 帧构建）、`renderer_record.cpp`（GPU 录制），共享 `renderer_parts\renderer_shared.h`；其余 `renderer_parts\*.inl` 首行自带职责。
- 大文档（`docs\原版对齐台账.md` 等）先按 `6.xxx` grep 或查 `docs\目录索引.md`，勿整读。
