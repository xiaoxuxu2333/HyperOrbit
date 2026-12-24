// FXGlitch2（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::FXGlitch2))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_FXGlitch2(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    int64_t& gl2_on_t = F.gl2_on_t;
    auto& u = F.u;

            // gl2_01.asm（ps_4_0）：只读 cb0[2].y 与 cb0[4]=ScreenResolution。
            //   RenderDoc CB 实值终判：g0=0 / g50=0.5 / g100=1.0，cb0[2].y = filter_Glitch/100（谱面强度），
            //   不是 _TimeX、不做时间累加；shader 内未读 _TimeX。缺省 props 按 .ctor 1.0。
            if (EngineConfig::get().fdbg)
                std::fprintf(stderr, "[Gl2] t=%.3f en=%d fade=%g int=%g\n",
                             static_cast<double>(fe.t_ns) / 1e9, static_cast<int>(fe.enabled),
                             static_cast<double>(fe.cp_fade), static_cast<double>(fe.intensity));
            if (fe.enabled) {
                if (gl2_on_t < 0) gl2_on_t = fe.t_ns;
                out.gl2_on = true;
                out.gl2_amt = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 1.0f, out.gl2_amt);
            } else {
                gl2_on_t = -1;
                if (u >= 1.0f) out.gl2_on = false;
            }
            return;
}

}  // namespace ho::filters
