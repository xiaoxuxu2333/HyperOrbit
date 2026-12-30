// Neon（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::Neon))
#include "filters/filter_temps.h"

namespace ho::filters {

void apply_Neon(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            if (fe.enabled) {
                out.neon_on = true;
                if (fe.advanced) {
                    out.filter_val[fe.filter_id] = F.ap(fe.has_fade != 0, fe.cp_fade / 100.0f, 7.5f, out.filter_val[fe.filter_id]);
                } else {
                    out.filter_val[fe.filter_id] = 7.5f;
                }
            } else {
                out.neon_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters
