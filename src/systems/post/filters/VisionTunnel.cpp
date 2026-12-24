// VisionTunnel（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::VisionTunnel))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_VisionTunnel(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            if (fe.enabled) {
                out.tun_on = true;
                out.tun_val = fe.cp_tun_val;
                out.tun_val2 = fe.cp_tun_val2;
                out.tun_int = fe.cp_tun_int;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.tun_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters
