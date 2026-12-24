// RadialBlur16（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::RadialBlur16))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_RadialBlur16(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    auto& u = F.u;

            float target = fe.enabled ? (fe.intensity / 100.0f) : 0.0f;
            out.radial16_blur += (target - out.radial16_blur) * u;
            out.radial16_mov_x = ap(fe.cp_movx >= 0.0f, fe.cp_movx, 0.5f, out.radial16_mov_x);
            out.radial16_mov_y = ap(fe.cp_movy >= 0.0f, fe.cp_movy, 0.5f, out.radial16_mov_y);
            return;
}

}  // namespace ho::filters
