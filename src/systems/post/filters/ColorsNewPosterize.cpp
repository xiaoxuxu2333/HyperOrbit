// ColorsNewPosterize（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsNewPosterize))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_ColorsNewPosterize(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            // 6.430：CameraFilterPack_Colors_NewPosterize
            if (fe.enabled) {
                out.np_on = true;
                out.np_gamma = (fe.cp_np_gamma > -9000.0f) ? fe.cp_np_gamma : 1.0f;
                if (out.np_gamma > 1.5f) out.np_gamma /= 100.0f;
                out.np_colors = (fe.cp_np_colors > -9000.0f) ? fe.cp_np_colors : 11.0f;
                if (out.np_colors > 1.5f) out.np_colors /= 100.0f;
                out.np_green = (fe.cp_np_green > -9000.0f) ? fe.cp_np_green : 1.0f;
                if (out.np_green > 1.5f) out.np_green /= 100.0f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.np_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters
