# adofai_t5 / ADOFAI_T5_GUI — 遗产保留

2026-12-15 目录迁移时发现：旧工程根里的 `tools\adofai_t5` 是指向 `D:\HyperOrbit\tools\adofai_t5` 的**悬空 junction**（目标路径不存在，穿透后 0 文件），全盘也搜不到 `ADOFAI_T5_GUI.exe` 之外任何 T5 工程物（无 `.pth` 权重、无源码）。⇒ **ADOFAI-T5 AI Mapper（~25.78M 参数）的源码与权重早已不在本机**。

这里只保留唯一幸存产物，避免连最后的可执行件也丢掉：

- `ADOFAI_T5_GUI.exe`（1.6 MB，2026-12-07 构建，SHA256 与原旧 `build\ADOFAI_T5_GUI.exe` 一致）
- `build_adofai_t5_gui.ps1`（当时的构建入口，依赖 clang++/LLVM-MinGW 与 T5 工程源码）

要恢复训练/推理能力，必须另找 T5 工程源码与权重；这两件只能当"曾经跑通"的参考。
