// BlurNoise（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::BlurNoise))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_BlurNoise(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    int64_t& bn_acc_ns = F.bn_acc_ns;
    int64_t& bn_on_t = F.bn_on_t;
    auto& u = F.u;

            // bnoise_01.asm（ps_4_0，单 pass）：
            //   f    = frac(_TimeX)                                  ; cb0[2].x
            //   n    = frac(sin(dot(uv + f, (12.9898,78.233)))*43758.546875) - 0.5   ∈ [-0.5,0.5)
            //   step = _Distance.xy / _ScreenResolution.xy ;  base = uv - step/2 ;  inc = step/(Level-1)
            //   p    = base + n*inc   （同一标量 n 加到 x、y 两个分量上）
            //   累加 Level 次（每次 += inc），out = sum/Level
            // 组件 IL：_TimeX / _Level / _Distance / _ScreenResolution；.ctor TimeX=1、Level=4、Distance=(30,0)
            if (fe.enabled) {
                float lv = (fe.cp_smooth > 0.0f) ? fe.cp_smooth : 4.0f;
                float lx = ap(fe.cp_radius >= 0.0f, fe.cp_radius, 30.0f, out.bnoise_lx);
                float ly = ap(fe.cp_factor >= 0.0f, fe.cp_factor, 0.0f, out.bnoise_ly);
                if (!out.bnoise_on) { out.bnoise_lx = lx; out.bnoise_ly = ly; out.bnoise_level = lv; }
                else {
                    out.bnoise_lx += (lx - out.bnoise_lx) * u;
                    out.bnoise_ly += (ly - out.bnoise_ly) * u;
                    out.bnoise_level += (lv - out.bnoise_level) * u;
                }
                out.bnoise_on = true;
                if (bn_on_t < 0) bn_on_t = fe.t_ns;
            } else {
                // 6.404：关闭 ⇒ 组件销毁，_TimeX 停在 EventTime（不是当前帧时刻）
                if (bn_on_t >= 0) {
                    bn_acc_ns += std::max<int64_t>(0, fe.t_ns - bn_on_t);
                    bn_on_t = -1;
                }
                if (u >= 1.0f) out.bnoise_on = false;
            }
            return;
}

}  // namespace ho::filters
