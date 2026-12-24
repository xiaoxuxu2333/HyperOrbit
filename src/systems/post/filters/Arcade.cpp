// Arcade（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::Arcade))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_Arcade(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    auto& u = F.u;

            // CameraFilterPack_TV_ARCADE（EXACT：temp\evidence\shaders\arcade_1.asm）
            // 参数只有 _Distortion（= filter_Fade 或 SetFilter 的 intensity，都是 %），/100 后 clamp。
            // shader 里 mad_sat 与最终 lerp 都按 [0,1] 处理，所以 100 与 1.0 等价。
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
            float d = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, fe.intensity / 100.0f, out.arcade_d);
            if (d > 1.0f) d = 1.0f;
            if (d < 0.0f) d = 0.0f;
            out.arcade_d += (d - out.arcade_d) * u;
            if (fe.enabled) out.arcade_t0_ns = fe.t_ns;
            return;
}

}  // namespace ho::filters
