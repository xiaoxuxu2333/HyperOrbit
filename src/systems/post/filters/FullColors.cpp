// FullColors（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::FullColors))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_FullColors(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            // 6.381：CameraFilterPack_Colors_Adjust_FullColors。真值 colors_adjust_fullcolors_ps.asm：
            //   o.r = dot(c, Red_*)   + Red_Constant
            //   o.g = dot(c, Green_*) + Green_Constant
            //   o.b = dot(c, Blue_*)  + Blue_Constant     （组件 IL 每个 SetFloat 都 /100）
            //   .ctor 只给 Red_R/Green_G/Blue_B=100 ⇒ 缺省恒等；intensity 不进计算。
            if (fe.enabled) {
                out.fc_on = true;
                out.fc_rr = fe.fc_rr * 0.01f; out.fc_rg = fe.fc_rg * 0.01f; out.fc_rb = fe.fc_rb * 0.01f;
                out.fc_gr = fe.fc_gr * 0.01f; out.fc_gg = fe.fc_gg * 0.01f; out.fc_gb = fe.fc_gb * 0.01f;
                out.fc_br = fe.fc_br * 0.01f; out.fc_bg = fe.fc_bg * 0.01f; out.fc_bb = fe.fc_bb * 0.01f;
                out.fc_cr = fe.fc_cr * 0.01f; out.fc_cg = fe.fc_cg * 0.01f; out.fc_cb = fe.fc_cb * 0.01f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.fc_on = false;
                out.fc_rr = 1.0f; out.fc_rg = 0.0f; out.fc_rb = 0.0f;
                out.fc_gr = 0.0f; out.fc_gg = 1.0f; out.fc_gb = 0.0f;
                out.fc_br = 0.0f; out.fc_bg = 0.0f; out.fc_bb = 1.0f;
                out.fc_cr = 0.0f; out.fc_cg = 0.0f; out.fc_cb = 0.0f;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters
