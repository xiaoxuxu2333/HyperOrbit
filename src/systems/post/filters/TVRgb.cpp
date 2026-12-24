// TVRgb（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::TVRgb))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_TVRgb(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            // 6.416：CameraFilterPack/TV_Rgb。唯一参数 Distortion（props 百分比 /100，缺省 1.0）。
            if (fe.enabled) {
                out.tvrgb_on = true;
                out.tvrgb_dist = (fe.cp_tvrgb_dist > -9000.0f) ? (fe.cp_tvrgb_dist / 100.0f) : 1.0f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.tvrgb_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters
