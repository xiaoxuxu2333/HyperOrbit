// GradTherma（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::GradTherma))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_GradTherma(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    auto& u = F.u;

            if (fe.enabled) {
                float tsw = ap(fe.cp_aber >= 0.0f, fe.cp_aber / 100.0f, 1.0f, out.gtherma_switch);
                // 2026-12-17：原版无 props 的 GradTherma 帧与无滤镜基线逐字节相同（mean 111.1），缺省 fade 必须是 0
                float tfd = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 0.0f, out.gtherma_fade);
                if (!out.gtherma_on) { out.gtherma_switch = tsw; out.gtherma_fade = tfd; }
                else {
                    out.gtherma_switch += (tsw - out.gtherma_switch) * u;
                    out.gtherma_fade += (tfd - out.gtherma_fade) * u;
                }
                out.gtherma_on = true;
                if (EngineConfig::get().fdbg) {
                    std::fprintf(stderr, "[Gth] t=%.3f en=1 adv=%d rawfade=%.1f tfd=%.2f fade=%.2f\n",
                                 static_cast<double>(fe.t_ns) / 1e9, fe.advanced ? 1 : 0,
                                 static_cast<double>(fe.cp_fade), static_cast<double>(tfd),
                                 static_cast<double>(out.gtherma_fade));
                }
            } else {
                out.gtherma_fade += (0.0f - out.gtherma_fade) * u;
                if (u >= 1.0f || out.gtherma_fade < 1e-4f) { out.gtherma_on = false; out.gtherma_fade = 0.0f; }
            }
            return;
}

}  // namespace ho::filters
