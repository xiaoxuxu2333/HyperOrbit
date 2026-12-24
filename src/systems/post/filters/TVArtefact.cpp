// TVArtefact（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::TVArtefact))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_TVArtefact(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    int64_t& tar_acc_ns = F.tar_acc_ns;
    int64_t& tar_on_t = F.tar_on_t;
    auto& u = F.u;

            // arto_01.asm（ps_4_0，单 pass）：
            //   T  = round_ni(_TimeX*12)                       ; cb0[2].x
            //   n0 = frac(sin(T*(127.1*7.2341+311.7))*43758.55)  ; 同一次 sincos 的 cos 给 n1
            //   g  = round_ni((u,v,u,v)*(24,9,8,4)) * T
            //   h2 = frac(sin(dot(g.xy,K))*43758.55) ; h3 = frac(sin(dot(g.zw,K))*43758.55) ; K=(127.1,311.7)
            //   D  = Parasite*h2^8*h3^3 - 2*n0^17             ; cb0[2].z = Parasite
            //   hA = frac(sin(T*T*(127.1*7.2341+311.7))*43758.55)    ; 横向通道错位量，乘 D
            //   hB = frac(sin(T*127.1*31+311.7*T)*43758.55)
            //   src = tex(uv) ; cp = tex(uv + (hB*D, 0)) ; cm = tex(uv - (n1*D, 0))
            //   r3  = (src.r, cp.g, cm.b)
            //   col = 0.08*((hA, 1-hA*Colorisation, 0.5*hA+0.5)*Noise - 2) + r3     ; cb0[2].y=Colorisation, cb0[2].w=Noise
            //   out = lerp(src, col, Fade)                                          ; cb0[3].x = Fade
            if (fe.enabled) {
                float fd = (fe.cp_fade < -9000.0f) ? 1.0f : (fe.cp_fade / 100.0f);
                float co = (fe.cp_tvfade < -9000.0f) ? 1.0f : (fe.cp_tvfade / 100.0f);
                float pa = (fe.cp_tvadd < -9000.0f) ? 1.0f : (fe.cp_tvadd / 100.0f);
                float no = (fe.cp_tvdist < -9000.0f) ? 1.0f : (fe.cp_tvdist / 100.0f);
                if (!out.tar_on) {
                    out.tar_fade = fd; out.tar_color = co; out.tar_para = pa; out.tar_noise = no;
                } else {
                    out.tar_fade += (fd - out.tar_fade) * u;
                    out.tar_color += (co - out.tar_color) * u;
                    out.tar_para += (pa - out.tar_para) * u;
                    out.tar_noise += (no - out.tar_noise) * u;
                }
                out.tar_on = true;
                if (tar_on_t < 0) tar_on_t = fe.t_ns;
            } else {
                // 关闭 ⇒ 组件销毁，_TimeX 停在事件时刻（同 6.404）
                if (tar_on_t >= 0) {
                    tar_acc_ns += std::max<int64_t>(0, fe.t_ns - tar_on_t);
                    tar_on_t = -1;
                }
                if (u >= 1.0f) out.tar_on = false;
            }
            return;
}

}  // namespace ho::filters
