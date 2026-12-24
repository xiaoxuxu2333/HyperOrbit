// ColorYUV（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorYUV))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_ColorYUV(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            // 6.436：CameraFilterPack_Color_YUV —— RGB→YUV 后加偏移再转回 RGB
            if (fe.enabled) {
                out.yuv_on = true;
                out.yuv_y = fe.cp_yuv_y;
                out.yuv_u = fe.cp_yuv_u;
                out.yuv_v = fe.cp_yuv_v;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.yuv_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters
