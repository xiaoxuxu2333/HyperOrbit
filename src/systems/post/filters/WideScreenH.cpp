// WideScreenH（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenH))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_WideScreenH(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            out.filter_val[fe.filter_id] = (fe.enabled && !out.ws_h_block) ? 1.0f : 0.0f;
            if (EngineConfig::get().fdbg) {
                static int last_wsh = -1;
                const int cur = static_cast<int>(out.filter_val[fe.filter_id]);
                if (cur != last_wsh) {
                    last_wsh = cur;
                    std::fprintf(stderr, "[WSH] t=%.3f en=%d -> %d\n",
                                 static_cast<double>(fe.t_ns) / 1e9, fe.enabled ? 1 : 0, cur);
                }
            }
            return;
}

}  // namespace ho::filters
