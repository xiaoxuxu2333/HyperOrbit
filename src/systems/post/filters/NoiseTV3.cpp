// NoiseTV3（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::NoiseTV3) && fe.cp_tvnoise)
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_NoiseTV3(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    bool& tv_seen = F.tv_seen;
    int64_t& tv_t0_ns = F.tv_t0_ns;
    auto& u = F.u;

            if (fe.cp_tvfade < -9000.0f && fe.cp_tvadd < -9000.0f && fe.cp_tvdist < -9000.0f) {
                out.tvnoise_on = false;
                out.tvnoise_fade += (1.0f - out.tvnoise_fade) * u;
                return;
            }
            // EXACT：noise_tv3_p1.asm
            //   out = lerp(noise, main, _Value) + _Value2*main
            // 谱面字段是百分比（Fade/Fade_Additive/Fade_Distortion），运行时 /100。
            // Fade=100 → fade=1 → lerp 结果为原画面，正好对应"关闭"那一条的取值。
            out.tvnoise_on = fe.enabled != 0;
            if (fe.enabled) { tv_t0_ns = fe.t_ns; tv_seen = true; }
            float f = (fe.cp_tvfade > -9000.0f) ? fe.cp_tvfade / 100.0f : 1.0f;   // -100 是合法值（满雪花）
            float a = (fe.cp_tvadd > -9000.0f) ? fe.cp_tvadd / 100.0f : 0.0f;
            float d = (fe.cp_tvdist > -9000.0f) ? fe.cp_tvdist / 100.0f : 0.0f;
            out.tvnoise_fade += (f - out.tvnoise_fade) * u;
            out.tvnoise_add += (a - out.tvnoise_add) * u;
            out.tvnoise_dist += (d - out.tvnoise_dist) * u;
            if (EngineConfig::get().fdbg) {
                std::fprintf(stderr, "[Ftv] t=%.3f en=%d fade=%.2f add=%.2f dist=%.2f (raw %.1f %.1f %.1f)\n",
                             static_cast<double>(fe.t_ns) / 1e9, static_cast<int>(fe.enabled),
                             static_cast<double>(f), static_cast<double>(a), static_cast<double>(d),
                             static_cast<double>(fe.cp_tvfade), static_cast<double>(fe.cp_tvadd),
                             static_cast<double>(fe.cp_tvdist));
            }
            return;
}

}  // namespace ho::filters
