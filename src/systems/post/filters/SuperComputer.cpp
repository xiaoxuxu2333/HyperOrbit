// SuperComputer（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::SuperComputer))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_SuperComputer(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            // 6.375：AAA_SuperComputer 独立开关（此前并进 Glitch，会把 Glitch 误关）。
            //   像素效果见 post.hlsl 的 6.375 段；参数全是组件 .ctor 真值，写死。
            if (fe.enabled) {
                out.sc_on = true;
                out.sc_alpha = fe.sc_alpha;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.sc_on = false;
                out.sc_alpha = 0.0f;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters
