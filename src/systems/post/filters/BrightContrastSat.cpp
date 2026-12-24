// BrightContrastSat（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::BrightContrastSat))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_BrightContrastSat(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    auto& u = F.u;

            if (fe.enabled) {
                // 2026-12-17：原版无 props 的 BrightContrastSaturation 帧是整屏 0.5 灰（所有探测点均为 127）⇒
                //   bcs_1.asm 的 out=(c*B - 0.5)*C + 0.5 在 C=0 时恒定 0.5，故组件缺省 B=S=C=0。
                float tb = ap(fe.cp_aber >= 0.0f, fe.cp_aber / 100.0f, 0.0f, out.bcs_bright);
                float ts = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 0.0f, out.bcs_sat);
                float tc = ap(fe.cp_zoomfade >= 0.0f, fe.cp_zoomfade / 100.0f, 0.0f, out.bcs_cont);
                if (!out.bcs_on) {
                    out.bcs_bright = tb;
                    out.bcs_sat = ts;
                    out.bcs_cont = tc;
                } else {
                    out.bcs_bright += (tb - out.bcs_bright) * u;
                    out.bcs_sat += (ts - out.bcs_sat) * u;
                    out.bcs_cont += (tc - out.bcs_cont) * u;
                }
                out.bcs_on = true;
                if (EngineConfig::get().fdbg) {
                    std::fprintf(stderr, "[Bcs] t=%.3f raw=(%.1f,%.1f,%.1f) B=%.2f S=%.2f C=%.2f\n",
                                 static_cast<double>(fe.t_ns) / 1e9, static_cast<double>(fe.cp_aber),
                                 static_cast<double>(fe.cp_fade), static_cast<double>(fe.cp_zoomfade),
                                 static_cast<double>(tb), static_cast<double>(ts), static_cast<double>(tc));
                }
            } else {
                out.bcs_bright += (1.0f - out.bcs_bright) * u;
                out.bcs_sat += (1.0f - out.bcs_sat) * u;
                out.bcs_cont += (1.0f - out.bcs_cont) * u;
                if (u >= 1.0f) out.bcs_on = false;
            }
            return;
}

}  // namespace ho::filters
