// BlurDither2x2（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::BlurDither2x2))
#include "systems/post/filters/filter_temps.h"

namespace ho::filters {

void apply_BlurDither2x2(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    auto& u = F.u;

            // dith_01.asm（ps_4_0，单 pass）：
            //   step  = _Distance.xy / _ScreenResolution.xy            (归一化像素位移)
            //   base  = uv - step*0.5 ;  inc = step / (Level-1)
            //   dith  = 0.75 (像素 i,j 皆为偶) 否则 0
            //   p     = base + dith*inc ; 累加 Level 次 tex(p)、每次 p += inc
            //   out   = sum / Level
            // 组件 IL：SetFloat("_Level",(float)Level)、SetVector("_Distance", Distance)；.ctor Level=4、Distance=(30,0)
            // 谱面键名 filter_Level / filter_Distance（后者是 [x, y] 数组）。
            if (fe.enabled) {
                float lv = (fe.cp_smooth > 0.0f) ? fe.cp_smooth : 4.0f;
                float lx = ap(fe.cp_radius >= 0.0f, fe.cp_radius, 30.0f, out.cdith_lx);
                float ly = ap(fe.cp_factor >= 0.0f, fe.cp_factor, 0.0f, out.cdith_ly);
                if (!out.cdith_on) { out.cdith_lx = lx; out.cdith_ly = ly; out.cdith_level = lv; }
                else {
                    out.cdith_lx += (lx - out.cdith_lx) * u;
                    out.cdith_ly += (ly - out.cdith_ly) * u;
                    out.cdith_level += (lv - out.cdith_level) * u;
                }
                out.cdith_on = true;
            } else {
                if (u >= 1.0f) out.cdith_on = false;
            }
            return;
}

}  // namespace ho::filters
