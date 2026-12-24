// ColorSwitching（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorSwitching))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_ColorSwitching(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用

            // 6.376：CameraFilterPack/Color_Switching。真值 cs_p1.asm（ps 全式）：
            //   uv 直接采样，然后按 cb0[2].y（=组件 int 字段 Color，经 `_Distortion` 传入）做 6 路
            //   `sample t0.<swizzle>`：0→rgb、1→(r,b,g)、2→(g,b,r)、3→(g,r,b)、4→(b,g,r)、5→(b,r,g)，
            //   其余值 rgb=(1,1,1)（白）。alpha 恒 1。intensity 不进计算（组件没有强度字段）。
            if (fe.enabled) {
                out.cs_on = true;
                out.cs_mode = static_cast<int>(std::lround(fe.cs_mode));
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.cs_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters
