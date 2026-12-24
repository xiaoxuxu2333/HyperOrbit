// DrawingComics（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::DrawingComics))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_DrawingComics(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;

            // 6.422：CameraFilterPack_Drawing_Comics（dc_01.asm）
            //   IL：只 SetFloat _TimeX / _DotSize；.ctor DotSize=0.5，shader 只读 cb0[4].x
            if (fe.enabled) {
                out.comics_on = true;
                out.comics_dot = (fe.cp_comics_dot > -9000.0f) ? fe.cp_comics_dot : 0.5f;
                if (out.comics_dot > 1.5f) out.comics_dot /= 100.0f;   // 百分比量纲
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.comics_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters
