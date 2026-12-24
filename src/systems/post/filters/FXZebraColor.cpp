// FXZebraColor（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::FXZebraColor))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_FXZebraColor(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    int64_t& zebra_acc_ns = F.zebra_acc_ns;
    int64_t& zebra_on_t = F.zebra_on_t;

            // 6.449：FX_ZebraColor（zebracolor_01.asm，11 条指令）
            //   条纹相位 (v + _TimeX)/_Value；_Value 缺省 3（IL .ctor）；_TimeX 走累加口径
            if (fe.enabled) {
                if (zebra_on_t < 0) zebra_on_t = fe.t_ns;
                out.zebra_on = true;
                out.zebra_value = fe.cp_zebra_value;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                if (zebra_on_t >= 0) { zebra_acc_ns += fe.t_ns - zebra_on_t; zebra_on_t = -1; }
                out.zebra_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters
