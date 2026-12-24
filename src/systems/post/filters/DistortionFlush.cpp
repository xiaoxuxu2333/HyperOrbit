// DistortionFlush（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionFlush))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_DistortionFlush(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    int64_t& flush_acc_ns = F.flush_acc_ns;
    int64_t& flush_on_t = F.flush_on_t;

            // 6.444：Distortion_Flush（distortion_flush_01.asm，21 条指令）
            //   phase = (frac_signed(0.1*_TimeX)*10 + Value) * 3 * sqrt(sqrt(2)*(0.5-d))
            if (fe.enabled) {
                if (flush_on_t < 0) flush_on_t = fe.t_ns;
                out.flush_on = true;
                out.flush_value = fe.cp_flush_value;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                if (flush_on_t >= 0) { flush_acc_ns += fe.t_ns - flush_on_t; flush_on_t = -1; }
                out.flush_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters
