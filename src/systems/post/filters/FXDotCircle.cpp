// FXDotCircle（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::FXDotCircle))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_FXDotCircle(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            // 6.446：FX_Dot_Circle（fx_dot_circle_01.asm，20 条指令）
            //   n = round_z(Value) ; g = floor(t/n)（实测是 floor，不是 asm 的 round_ni）
            if (fe.enabled) {
                out.dotc_on = true;
                out.dotc_n = fe.cp_dotc_n;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.dotc_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters
