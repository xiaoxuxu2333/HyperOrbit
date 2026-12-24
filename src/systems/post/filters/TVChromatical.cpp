// TVChromatical（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::TVChromatical))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_TVChromatical(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    int64_t& ctv_on_t = F.ctv_on_t;
    auto& u = F.u;

            // chroma_01.asm（ps_4_0，单 pass）：cb0[2] = (_TimeX, Fade, Intensity, Speed)
            //   r0 = Speed*TimeX
            //   r  = (sin(12*r0)*0.5 + 1) * ((1 + cos(6*r0))*0.5)   ; D3D 的 sincos 第一输出是 cos
            //   amp= 0.05 * r^3
            //   d = length(uv-0.5) ; off = amp * (d*Fade) * Intensity
            //   sL = tex(uv.x-off) —— asm 里采了但结果没进最终表达式（死采样）
            //   sR = tex(uv.x+off) ; m = tex(uv)
            //   bx = sR.r - 0.04*cos(uv.y*800) ; q = 1 - d*0.5
            //   pre = (bx*q - m.r, bx*q - m.g, (m.g-0.04c)*q - m.b)     ; asm 的 r0.xzw / r0.xzwx
            //   out = Fade*pre + m
            if (fe.enabled) {
                float fd = (fe.cp_fade < -9000.0f) ? 1.0f : (fe.cp_fade / 100.0f);
                float it = (fe.cp_tvfade < -9000.0f) ? 1.0f : (fe.cp_tvfade / 100.0f);
                float sp = (fe.cp_tvadd < -9000.0f) ? 1.0f : (fe.cp_tvadd / 100.0f);
                if (!out.ctv_on) { out.ctv_fade = fd; out.ctv_inten = it; out.ctv_speed = sp; }
                else {
                    out.ctv_fade += (fd - out.ctv_fade) * u;
                    out.ctv_inten += (it - out.ctv_inten) * u;
                    out.ctv_speed += (sp - out.ctv_speed) * u;
                }
                out.ctv_on = true;
                if (ctv_on_t < 0) ctv_on_t = fe.t_ns;
            } else {
                // 关闭 ⇒ 组件销毁。IL 里 TimeX 是**组件实例字段**，ffxSetFilterAdvanced 每段重建组件，
                //   所以下一段从 0 重新计时，**不跨段累计**（6.406 实测：17.5 档按跨段累加 tx=15 时
                //   错位量明显大于原版，按本段累加 tx=8 才对上）。
                ctv_on_t = -1;
                if (u >= 1.0f) out.ctv_on = false;
            }
            return;
}

}  // namespace ho::filters
