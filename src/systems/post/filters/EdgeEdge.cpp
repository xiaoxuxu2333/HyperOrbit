// EdgeEdge（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::EdgeEdge))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_EdgeEdge(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            // 6.376：CameraFilterPack/Edge_Edge_filter。真值 edge_p1.asm（47 行）+ edge_il.txt：
            //   o.rgb = c.rgb + len·(_RedAmplifier,_GreenAmplifier,_BlueAmplifier)，len = sqrt(dp4(|∇|*0.5))；
            //   反射层未传字段置 0（非 ctor Green=2.0）。amp 已是 0..1（chart.cpp /100）。
            if (fe.enabled) {
                out.edge_edge_on = true;
                out.edge_amp_r = fe.edge_amp_r;
                out.edge_amp_g = fe.edge_amp_g;
                out.edge_amp_b = fe.edge_amp_b;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.edge_edge_on = false;
                out.edge_amp_r = out.edge_amp_g = out.edge_amp_b = 0.0f;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters
