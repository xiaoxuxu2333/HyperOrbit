// TVDistorted（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::TVDistorted))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_TVDistorted(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    int64_t& tvd_on_t = F.tvd_on_t;
    auto& u = F.u;

            // tvd_01.asm（ps_4_0）：cb0[2] = (_TimeX, _Distortion, _RGB)
            //   a1 = dot((T, 25y), (12.9898,78.233)) ; h1 = frac(cos(a1)*43758.55)
            //   c1 = cos(80*y*T/35) ; c2 = cos(25*y*T/35)      ; sincos dst2=null ⇒ 两个都是 cos
            //   a2 = dot((15T, 80y), (12.9898,78.233)) ; hz = frac(cos(a2)*43758.55)
            //   d  = D*(0.004*h1*c2 + 0.003*hz*c1)
            //   R = tex(x+d-RGB).r ; G = tex(x+d).g ; B = tex(x+d+RGB).b ; 再减 0.04*cos(800y)
            if (fe.enabled) {
                float ds = (fe.cp_fade < -9000.0f) ? 1.0f : (fe.cp_fade / 100.0f);
                // filter_RGB 单位也是 %（谱面 0.2 ⇔ 组件 .ctor 的 0.002）；按原值用会整屏错位 384 px
                float rg = (fe.cp_tvfade < -9000.0f) ? 0.002f : (fe.cp_tvfade * 0.01f);
                if (!out.tvd_on) { out.tvd_dist = ds; out.tvd_rgb = rg; }
                else {
                    out.tvd_dist += (ds - out.tvd_dist) * u;
                    out.tvd_rgb  += (rg - out.tvd_rgb) * u;
                }
                out.tvd_on = true;
                if (tvd_on_t < 0) tvd_on_t = fe.t_ns;
            } else {
                // 组件销毁 ⇒ 下一段 TimeX 从 .ctor 的 1 重新开始
                tvd_on_t = -1;
                if (u >= 1.0f) out.tvd_on = false;
            }
            return;
}

}  // namespace ho::filters
