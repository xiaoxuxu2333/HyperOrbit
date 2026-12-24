// DrawingToon（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::DrawingToon))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_DrawingToon(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            // 6.421：CameraFilterPack_Drawing_Toon（dtoon_01.asm + temp\il_toon.txt）
            //   IL：_TimeX（shader 不用）、_Distortion = Threshold、_DotSize = DotSize，都进 material
            //   缺省各 1.0（.ctor 真值）
            if (fe.enabled) {
                out.toon_on = true;
                out.toon_thr = (fe.cp_toon_thr > -9000.0f) ? fe.cp_toon_thr : 1.0f;
                if (out.toon_thr > 1.5f) out.toon_thr /= 100.0f;   // 参数是百分比单位
                out.toon_dot = (fe.cp_toon_dot > -9000.0f) ? fe.cp_toon_dot : 1.0f;
                if (out.toon_dot > 1.5f) out.toon_dot /= 100.0f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.toon_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters
