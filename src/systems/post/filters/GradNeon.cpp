// GradNeon（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::GradNeon))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_GradNeon(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    auto& u = F.u;

            if (fe.enabled) {
                float tsw = ap(fe.cp_aber >= 0.0f, fe.cp_aber / 100.0f, 1.0f, out.gneon_switch);
                // 同上：原版无 props 的 GradNeon 同样零效果
                float tfd = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 0.0f, out.gneon_fade);
                if (!out.gneon_on) { out.gneon_switch = tsw; out.gneon_fade = tfd; }
                else {
                    out.gneon_switch += (tsw - out.gneon_switch) * u;
                    out.gneon_fade += (tfd - out.gneon_fade) * u;
                }
                out.gneon_on = true;
            } else {
                out.gneon_fade += (0.0f - out.gneon_fade) * u;
                if (u >= 1.0f || out.gneon_fade < 1e-4f) { out.gneon_on = false; out.gneon_fade = 0.0f; }
            }
            return;
}

}  // namespace ho::filters
