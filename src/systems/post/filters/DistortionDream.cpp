// DistortionDream（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionDream))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_DistortionDream(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    int64_t& dd_on_t = F.dd_on_t;
    auto& u = F.u;

            // cd_01.asm（ps_4_0）：cb0[2] = (_TimeX, _Distortion)
            //   t = _TimeX*0.75 ; uv1 = ((cos t, sin t) + uv) * D * 0.15 ; a = tex(uv1)
            //   out = tex((a.r*D*0.05 + uv.x, uv.y))
            if (fe.enabled) {
                float dd = ap(fe.has_fade, fe.cp_fade / 100.0f, 1.0f, out.dd_dist);   // 6.533：缺省 1.0 = 组件 .ctor
                if (const char* ed = std::getenv("HYPERORBIT_DD_D")) dd = static_cast<float>(std::atof(ed));
                if (!out.dd_on) out.dd_dist = dd;
                else out.dd_dist += (dd - out.dd_dist) * u;
                out.dd_on = true;
                if (dd_on_t < 0) dd_on_t = fe.t_ns;
            } else {
                dd_on_t = -1;
                out.dd_on = false;
            }
            return;
}

}  // namespace ho::filters
