// NoiseTV3（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::NoiseTV3) && fe.cp_tvnoise)
#include "filters/filter_temps.h"

namespace ho::filters {

void apply_NoiseTV3(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& u = F.u;

            // 6.752：原版 CameraFilterPack_Noise_TV_2 / CameraFilterPack_Noise_TV_3 的 enableFilter 开关。
            // 三项全缺时按高级三态首启写 0 → Fade=0, Add=0 → 公式 m+Fade*(n-m)+Add*n 自然输出原画面恒等。
            out.tvnoise_on = fe.enabled != 0;
            const bool pf = fe.cp_tvfade > -9000.0f;
            const bool pa = fe.cp_tvadd  > -9000.0f;
            const bool pd = fe.cp_tvdist > -9000.0f;
            // .ctor 默认：Fade=1, Fade_Additive=0, Fade_Distortion=0
            const float f = F.ap(pf, fe.cp_tvfade / 100.0f, 1.0f, out.tvnoise_fade);
            const float a = F.ap(pa, fe.cp_tvadd  / 100.0f, 0.0f, out.tvnoise_add);
            const float d = F.ap(pd, fe.cp_tvdist / 100.0f, 0.0f, out.tvnoise_dist);
            out.tvnoise_fade += (f - out.tvnoise_fade) * u;
            out.tvnoise_add  += (a - out.tvnoise_add)  * u;
            out.tvnoise_dist += (d - out.tvnoise_dist) * u;
            if (fe.cp_tvnoise != 0) out.tvnoise_tex_sel = (fe.cp_tvnoise == 2) ? 1.0f : 0.0f;
            if (EngineConfig::get().fdbg) {
                std::fprintf(stderr, "[Ftv] t=%.3f en=%d fade=%.2f add=%.2f dist=%.2f tex2=%d\n",
                             static_cast<double>(fe.t_ns) / 1e9, static_cast<int>(fe.enabled),
                             static_cast<double>(f), static_cast<double>(a), static_cast<double>(d),
                             static_cast<int>(out.tvnoise_tex_sel > 0.5f));
            }
            return;
}

}  // namespace ho::filters
