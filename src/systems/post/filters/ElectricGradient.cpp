// ElectricGradient（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::ElectricGradient))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_ElectricGradient(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            // 6.382：CameraFilterPack_Gradients_ElectricGradient。真值 gradients_electricgradient_ps.asm：
            //   v = lum + Switch·(1-2lum)（lum = dot(c,(0.2126,0.7152,0.0722))）
            //   tgt = (saturate(8v-6.3), saturate(s²), saturate(1.7v³))，s = x²(3-2x)，x=saturate((v-0.6)·3.3333)
            //   out = c + Fade·(tgt - c)（Fade>1 允许超范围，照抄）
            //   反射层真值：Switch/Fade 是 float 且不含 rotation ⇒ 单位 %，谱面值 /100 后进组件
            //   （探针 CB 实测：Switch 5 ⇒ _Value=0.0500，Fade 30 ⇒ _Value2=0.3000）。
            //   .ctor 各 1.0；intensity 不进计算。
            if (fe.enabled) {
                out.eg_on = true;
                out.eg_switch = fe.eg_switch * 0.01f;
                out.eg_fade = fe.eg_fade * 0.01f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.eg_on = false;
                out.eg_switch = 1.0f;
                out.eg_fade = 1.0f;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters
