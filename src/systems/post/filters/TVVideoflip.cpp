// TVVideoflip（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::TVVideoflip))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_TVVideoflip(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    int64_t& tflip_acc_ns = F.tflip_acc_ns;
    int64_t& tflip_on_t = F.tflip_on_t;

            // 6.443：TV_Videoflip（tv_videoflip_01.asm，7 条指令）
            //   y2 = v + _TimeX ; uv' = (u, y2 - round(y2)) ；无谱面参数
            if (fe.enabled) {
                if (tflip_on_t < 0) tflip_on_t = fe.t_ns;
                out.tvflip_on = true;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                if (tflip_on_t >= 0) { tflip_acc_ns += fe.t_ns - tflip_on_t; tflip_on_t = -1; }
                out.tvflip_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters
