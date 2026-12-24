// FXGrid（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::FXGrid))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_FXGrid(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            // 6.425：CameraFilterPack_FX_Grid（fxg_01.asm）
            //   IL：_TimeX / _Distortion；shader 只读 cb0[2].y（_Distortion），.ctor 1.0
            if (fe.enabled) {
                out.fxgrid_on = true;
                out.fxgrid_s = (fe.cp_fxgrid_s > -9000.0f) ? fe.cp_fxgrid_s : 1.0f;
                if (out.fxgrid_s > 1.5f) out.fxgrid_s /= 100.0f;   // 百分比量纲
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.fxgrid_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters
