// TVNoise（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::TVNoise))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_TVNoise(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    int64_t& tvq_on_t = F.tvq_on_t;
    auto& u = F.u;

            // tvq_01.asm：cb0[2] = (_TimeX, _Fade)
            if (fe.enabled) {
                float ff = ap(fe.has_fade, fe.cp_fade / 100.0f, 0.01f, out.tvq_fade);
                if (!out.tvq_on) out.tvq_fade = ff;
                else out.tvq_fade += (ff - out.tvq_fade) * u;
                out.tvq_on = true;
                if (tvq_on_t < 0) tvq_on_t = fe.t_ns;
            } else {
                out.tvq_on = false;
            }
            return;
}

}  // namespace ho::filters
