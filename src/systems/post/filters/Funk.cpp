// Funk（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::Funk))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_Funk(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用
    int64_t& funk_acc_ns = F.funk_acc_ns;
    int64_t& funk_on_t = F.funk_on_t;

            if (fe.enabled) {
                if (funk_on_t < 0) funk_on_t = fe.t_ns;
                out.funk_on = true;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                if (funk_on_t >= 0) { funk_acc_ns += std::max<int64_t>(0, fe.t_ns - funk_on_t); funk_on_t = -1; }
                out.funk_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters
