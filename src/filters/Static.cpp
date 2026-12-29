// Static（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::Static))
#include "filters/filter_temps.h"

namespace ho::filters {

void apply_Static(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            if (fe.enabled) {
                out.static_on = true;
                if (fe.advanced) {
                    // 6.752：高级 CameraFilterPack_Noise_TV 的 _Value 取 filter_Fade/100（.ctor Fade=1，首启未给 0）
                    const bool pf = fe.cp_tvfade > -9000.0f;
                    out.filter_val[fe.filter_id] = F.ap(pf, fe.cp_tvfade / 100.0f, 1.0f, out.filter_val[fe.filter_id]);
                } else {
                    out.filter_val[fe.filter_id] = fe.intensity / 100.0f;   // _Value = fI
                }
            } else {
                out.static_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters
