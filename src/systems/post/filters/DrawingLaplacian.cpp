// DrawingLaplacian（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::DrawingLaplacian))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_DrawingLaplacian(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& u = F.u;

            // 6.417：Drawing_Laplacian（dlap_01.asm）—— 无参数、无 _TimeX，只维护开关
            if (fe.enabled) {
                out.lap_on = true;
                out.lap_fade += (1.0f - out.lap_fade) * u;
            } else {
                out.lap_fade += (0.0f - out.lap_fade) * u;
                if (u >= 1.0f) { out.lap_on = false; out.lap_fade = 0.0f; }
            }
            return;
}

}  // namespace ho::filters
