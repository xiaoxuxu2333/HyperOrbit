// DrawingLines（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::DrawingLines))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_DrawingLines(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            // 6.423：CameraFilterPack_Drawing_Lines（dl_01.asm）
            //   IL：_TimeX / _Value=Number / _Value2=Random / _Value3=PositionY / _Value4
            //   shader 只用 _Value（S）与 _Value2（P）；.ctor Number=1.0、Random=0.5
            if (fe.enabled) {
                out.dlines_on = true;
                out.dlines_s = (fe.cp_lines_s > -9000.0f) ? fe.cp_lines_s : 1.0f;
                out.dlines_p = (fe.cp_lines_p > -9000.0f) ? fe.cp_lines_p : 0.5f;
                if (out.dlines_s > 1.5f) out.dlines_s /= 100.0f;   // 百分比量纲
                if (out.dlines_p > 1.5f) out.dlines_p /= 100.0f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.dlines_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters
