// PlanetMars（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::PlanetMars))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_PlanetMars(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    auto& u = F.u;

            if (fe.enabled) {
                // 2026-12-17：原版「无 props」的 PlanetMars 帧（rdc ev399）CB cb0[2].y/z 读到 (dist,fade)=(0,0)，
                //   而该帧画面是 (0,0,b) —— 因为 shader 里 r1zw=(2.4*lum*d)^4=0 后 /d 得 0/0=NaN，
                //   NaN 写 UNORM 归 0，只有 z 通道 (r1zw.y*ny/nw*d)=0 保留 col.b。故缺省必须是 0，不是 1。
                float tf = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 0.0f, out.mars_fade);
                float td = ap(fe.cp_tvdist >= 0.0f, fe.cp_tvdist / 100.0f, 0.0f, out.mars_dist);
                if (!out.mars_on) out.mars_dist = td;
                else out.mars_dist += (td - out.mars_dist) * u;
                out.mars_fade += (tf - out.mars_fade) * u;
                out.mars_on = true;
                if (EngineConfig::get().fdbg) {
                    std::fprintf(stderr, "[Fmars] t=%.3f en=1 rawfade=%.1f rawdist=%.1f tf=%.2f td=%.2f fade=%.2f\n",
                                 static_cast<double>(fe.t_ns) / 1e9, static_cast<double>(fe.cp_fade),
                                 static_cast<double>(fe.cp_tvdist), static_cast<double>(tf),
                                 static_cast<double>(td), static_cast<double>(out.mars_fade));
                }
            } else {
                out.mars_fade += (0.0f - out.mars_fade) * u;
                if (u >= 1.0f || out.mars_fade < 1e-4f) {
                    out.mars_on = false;
                    out.mars_fade = 0.0f;
                }
            }
            return;
}

}  // namespace ho::filters
