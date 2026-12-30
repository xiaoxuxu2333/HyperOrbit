// Arcade（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::Arcade))
#include "filters/filter_temps.h"

namespace ho::filters {

void apply_Arcade(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            // CameraFilterPack_TV_ARCADE（EXACT：temp\evidence\shaders\arcade_1.asm）
            // 6.171：legacy（SetFilter "Arcade" → CameraFilterPackLegacy_TV_ARCADE）与 advanced
            //   （SetFilterAdvanced CameraFilterPack_TV_ARCADE）是**两个独立组件**，必须分开记开关：
            //   谱面 floor 4316 两条都开，之后 4325-4384 有一串 legacy `SetFilter Fisheye
            //   disableOthers=true`（ffxSetFilterPlus.cs:70-84 只遍历 legacy 自己的 filterToComp），
            //   只关 legacy Arcade，advanced 那支仍在 ⇒ 原版 86.5 DumpFx 里
            //   `CameraFilterPack_TV_ARCADE enabled=True`。之前共用一个 flag，legacy reset 把
            //   advanced 也关掉，导致 86.5 整段 arcade 吸收（+0.05 白底 × m × sc × 2.66）丢失。
            if (fe.advanced) out.arcade_on_adv = (fe.enabled != 0);
            else out.arcade_on_leg = (fe.enabled != 0);
            out.arcade_on = out.arcade_on_leg || out.arcade_on_adv;
            // 6.578：`_TimeX` 与 TV_50/TV_80/Funk 同口径 —— 原版 `CameraFilterPackLegacy_TV_ARCADE.OnRenderImage`
            //   （temp\evidence\il_arcade.txt L41-57）每帧 `TimeX += deltaTime`，`>100` 归零，再 SetFloat("_TimeX")。
            //   .ctor 给 1.0。所以是「1 + Σ启用时长，>100 归零」，且**跨开关累积**（关闭期间冻结、重开接着涨）。
            //   此前 render_pc.inl 用 `hud.time_sec - arcade_t0_ns`（每次重开从 0 起）⇒ 谱面 arcade 三档
            //   都在「开」后 1.5 s 取样 ⇒ 三帧逐位相同（MD5 8D53D9BBB498），相位与真实播放不符。
            if (fe.enabled) {
                if (F.arc_on_t < 0) F.arc_on_t = fe.t_ns;
            } else {
                if (F.arc_on_t >= 0) { F.arc_acc_ns += std::max<int64_t>(0, fe.t_ns - F.arc_on_t); F.arc_on_t = -1; }
            }
            // 6.578：`_Distortion` 恒 = shader Properties 默认 0.3，intensity 完全不参与。
            //   证据（两份 IL + 一份 shader props，全部取真值）：
            //   ① legacy 组件 CameraFilterPackLegacy_TV_ARCADE 只有 SCShader/TimeX/SCMaterial 三个字段
            //      （temp\evidence\il_arcade.txt），OnRenderImage 只 SetFloat("_TimeX") ⇒ 没有字段可写 _Distortion。
            //   ② advanced 组件 CameraFilterPack_TV_ARCADE 有 Fade（.ctor 1.0），但 OnRenderImage 写的是
            //      `SetFloat("Fade", Fade)`（temp\evidence\il_arcade_adv.txt L58-61）—— shader 里根本没有
            //      叫 `Fade` 的 uniform（只有 _MainTex/_TimeX/_Distortion/_ScreenResolution）⇒ 这次 SetFloat
            //      打在空气上，Fade 字段是**死字段**。
            //   ③ shader `CameraFilterPackLegacy/TV_ARCADE` 的 `_Distortion` 是 Range 默认 **0.3**
            //      （temp\evidence\sh_props_def.py）。
            //   故此前「arcade_d = intensity/100」是错的：谱面 intensity=0 时 d=0 ⇒ 整支被当成
            //   恒等，raw 矩阵把 Arcade 判成"空跑"。原版是恒定 0.3、与谱面强度无关。
            //   副作用：三档 intensity（0/50/100）在原版应给出**逐位相同**的画面，这正好当验证判据。
            if (fe.advanced) {
                out.arcade_d = F.ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 1.0f, out.arcade_d);
            } else {
                out.arcade_d = 0.3f;
            }
            if (fe.enabled) out.arcade_t0_ns = fe.t_ns;
            return;
}

}  // namespace ho::filters
