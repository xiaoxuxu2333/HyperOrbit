// WideScreenCircle（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   覆盖：WideScreenCircle / WideScreenHV
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenCircle) || fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenHV))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_WideScreenCircle(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };

            // 6.520：两支是原版的两个独立组件，必须各自留状态（同帧可同时开，实测 Circle 0.52 / Horizontal 0.5345）
            const bool is_hv = (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenHV));
            if (fe.enabled) {
                const float sz = ap(fe.cp_vig_size >= 0.0f, fe.cp_vig_size,
                                    0.55f, is_hv ? out.vigh_size : out.vig_size);   // ctor Size=.55
                const float sm = ap(fe.cp_smooth >= 0.0f, fe.cp_smooth / 100.0f,
                                    0.01f, is_hv ? out.vigh_smooth : out.vig_smooth);   // ctor Smooth=.01
                if (is_hv) {
                    out.vigh_on = true;
                    out.vigh_size = sz;
                    out.vigh_smooth = sm;
                } else {
                    out.vig_on = true;
                    out.vig_kind = 0.0f;
                    out.vig_size = sz;
                    out.vig_smooth = sm;
                }
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                if (is_hv) out.vigh_on = false;
                else out.vig_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters
