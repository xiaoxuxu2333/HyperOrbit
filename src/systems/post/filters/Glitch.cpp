// Glitch（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::Glitch))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_Glitch(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            // 6.373：FX_Glitch1（真值 temp\evidence\shaders\glitch1_p1_d.asm）。
            //   cb0[2].x = _Value 恒 6.000（只进块种子）；cb0[2].y = FI 只缩放位移与色差强度。
            //   原版三段实测块位移幅度 32 px(I=0) / 71,75 px(I=50) / 124 px(I=100)，
            //   I=0 : I=100 = 32 : 124 = 0.258 ⇒ intensity=0 走组件默认强度 0.25（不是关），
            //   50/100 走 0.5/1.0。故单独记 on 位，数值仍落 filter_val。
            if (fe.enabled) {
                out.glitch_on = true;
                float fi = fe.intensity / 100.0f;
                out.filter_val[fe.filter_id] = (fi > 0.001f) ? fi : 0.25f;
            } else {
                out.glitch_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters
