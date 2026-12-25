// Aberration（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::Aberration) && fe.cp_chroma)
#include "filters/filter_temps.h"

namespace ho::filters {

void apply_Aberration(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& u = F.u;

            // CameraFilterPack_TV_Chromatical2（EXACT，shader 反汇编见 chromatical2_p1.dxbc）
            // 字段：_Value=Aberration、Fade、ZoomFade、ZoomSpeed；浮点单位 %，运行时 /100
            out.chroma_on = fe.enabled != 0;
            float a  = (fe.cp_aber      < 0.0f) ? 0.0f : (fe.cp_aber      / 100.0f);
            float fa = (fe.cp_fade      < 0.0f) ? 0.0f : (fe.cp_fade      / 100.0f);
            float zf = (fe.cp_zoomfade  < 0.0f) ? 0.0f : (fe.cp_zoomfade  / 100.0f);
            float zs = (fe.cp_zoomspeed < 0.0f) ? 0.0f : (fe.cp_zoomspeed / 100.0f);
            out.chroma_a += (a - out.chroma_a) * u;
            out.chroma_fade += (fa - out.chroma_fade) * u;
            out.chroma_zoom += (zf - out.chroma_zoom) * u;
            out.chroma_speed += (zs - out.chroma_speed) * u;
            return;
}

}  // namespace ho::filters
