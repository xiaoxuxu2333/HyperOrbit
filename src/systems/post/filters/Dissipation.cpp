// Dissipation（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::Dissipation))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_Dissipation(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            // 6.380：CameraFilterPack_Distortion_Dissipation。真值 dissipation_ps.asm：
            //   inten = max(uv.y + 6·frac(_Value/3) - uv.x - 1, 0)²，唯一自由度就是 _Value=Dissipation；
            //   _TimeX（cb0[2].x）ps 不读 ⇒ 静态。intensity 不进计算（组件无强度字段）。
            //   反射层真值（ffxSetFilterAdvancedPlus.cs:205 / RDEditorUtils.FilterFieldToUnit）：
            //   Dissipation 是 float 且字段名不含 rotation ⇒ 单位 %，谱面值 /100 后进组件
            //   （探针 CB 实测：谱 2 ⇒ _Value=0.0200）。
            if (fe.enabled) {
                out.diss_on = true;
                out.diss_val = fe.diss_val * 0.01f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.diss_on = false;
                out.diss_val = 1.0f;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters
