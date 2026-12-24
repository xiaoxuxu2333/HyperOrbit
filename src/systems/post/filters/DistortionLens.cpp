// DistortionLens（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionLens))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_DistortionLens(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            // 6.441：Distortion_Lens
            if (fe.enabled) { out.lens_on = true; out.lens_cx = fe.cp_lens_cx; out.lens_cy = fe.cp_lens_cy;
                              out.lens_dis = fe.cp_lens_dis; out.filter_val[fe.filter_id] = 1.0f; }
            else { out.lens_on = false; out.filter_val[fe.filter_id] = 0.0f; }
            return;
}

}  // namespace ho::filters
