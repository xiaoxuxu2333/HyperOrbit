// ColorsDarkColor（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsDarkColor))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_ColorsDarkColor(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            // 6.435：CameraFilterPack_Colors_DarkColor —— out = lerp(src, src·(r+g+b), Alpha)
            //   _Value2 = 组件字段 Colors（.ctor 缺省 11）；cb0[2].y（darkcolor asm 第 32 行）
            if (fe.enabled) {
                out.dc_on = true;
                out.dc_col = fe.cp_dc_col;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.dc_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters
