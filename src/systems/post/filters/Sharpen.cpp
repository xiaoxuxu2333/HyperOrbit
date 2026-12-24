// Sharpen（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::Sharpen))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_Sharpen(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            out.sharpen_on = (fe.enabled != 0);
            // Value2 由 SetFilter 写入 fIntensity（intensity/100，不钳位；I=0 时是合法 0 → 偏移 0 = 恒等）
            out.sharpen_off = fe.intensity / 100.0f;
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters
