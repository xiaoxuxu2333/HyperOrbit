// Blizzard（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::Blizzard))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_Blizzard(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    int64_t& bliz_acc_ns = F.bliz_acc_ns;
    int64_t& bliz_on_t = F.bliz_on_t;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            if (fe.enabled) {
                if (bliz_on_t < 0) bliz_on_t = fe.t_ns;
                out.bliz_on = true;
                out.bliz_scale = 1.0f;                 // _Size = 1.0000
                out.filter_val[fe.filter_id] = 1.0f;   // _Fade = 1.0000（恒满强度）
            } else {
                if (bliz_on_t >= 0) { bliz_acc_ns += fe.t_ns - bliz_on_t; bliz_on_t = -1; }
                out.bliz_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters
