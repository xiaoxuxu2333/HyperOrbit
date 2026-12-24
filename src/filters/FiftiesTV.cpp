// FiftiesTV（6.576）：legacy SetFilter "FiftiesTV" → CameraFilterPackLegacy_TV_50。
//   真值 temp\evidence\il_tv50_cut1.txt（IL）：
//     · 字段只有 TimeX(.ctor 1.0) 与 Fade(.ctor 1.0)；OnRenderImage 每帧 TimeX += deltaTime，
//       >100 归零，然后 SetFloat(_TimeX, TimeX)、SetFloat(_Fade, Fade)、
//       SetVector(_ScreenResolution, w, h, 0, 0)。
//     · ffxSetFilterPlus.cs 的 switch 里 Filter.FiftiesTV 落在 `break` ⇒ intensity 一个字段都不写。
//   ⇒ 只有开关与 _TimeX 推进；强度无效、恒满强度（与 EightiesTV/Funk 同族）。
#include "filters/filter_temps.h"

namespace ho::filters {

void apply_FiftiesTV(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    int64_t& f50_on_t = F.f50_on_t;


            if (fe.enabled) {
                if (f50_on_t < 0) f50_on_t = fe.t_ns;
                out.f50_on = true;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                if (f50_on_t >= 0) { F.f50_acc_ns += std::max<int64_t>(0, fe.t_ns - f50_on_t); f50_on_t = -1; }
                out.f50_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            return;
}

}  // namespace ho::filters
