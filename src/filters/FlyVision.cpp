// FlyVision（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::FlyVision))
#include "filters/filter_temps.h"

namespace ho::filters {

void apply_FlyVision(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            // 6.447：Fly_Vision（fly_vision_01.asm，13 条指令）
            if (fe.enabled) {
                out.fly_on = true;
                out.fly_dist = fe.cp_fly_dist;
                out.fly_fade = fe.cp_fly_fade;
                out.fly_value4 = fe.cp_fly_zoom;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.fly_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters
