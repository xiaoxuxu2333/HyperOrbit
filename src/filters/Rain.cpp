// Rain（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::Rain))
#include "filters/filter_temps.h"

namespace ho::filters {

void apply_Rain(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto ap = [&F](bool p, float g, float c, float cur) { return F.ap(p, g, c, cur); };
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用
    int64_t& rain_acc_ns = F.rain_acc_ns;
    int64_t& rain_on_t = F.rain_on_t;

            if (fe.enabled) {
                if (rain_on_t < 0) rain_on_t = fe.t_ns;
                out.rain_on = true;
                if (fe.advanced) {
                    // CameraFilterPack_Atmosphere_Rain_Pro（atmosphere_rain_pro_1.dxbc）：
                    //   Intensity 乘子为 0.25（Legacy 为 0.50），且支持 Fade / DirectionX / Size / Speed
                    out.rain_fade = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 1.0f, out.rain_fade);
                    out.rain_intensity = ap(fe.cp_factor >= 0.0f, fe.cp_factor / 100.0f, 0.5f, out.rain_intensity);
                    out.rain_dirx = ap(fe.cp_smooth >= 0.0f, fe.cp_smooth / 100.0f, 0.12f, out.rain_dirx);
                    out.rain_size = ap(fe.cp_radius >= 0.0f, fe.cp_radius / 100.0f, 1.5f, out.rain_size);
                    out.rain_dist = 0.05f;
                    out.rain_sflash = 0.0f;
                } else {
                    out.rain_intensity = 0.5f * (fe.intensity / 100.0f);   // _Value2 = 0.5·fI
                    out.rain_fade = 1.0f;
                    out.rain_dirx = 0.12f;
                    out.rain_size = 1.5f;
                    out.rain_dist = 0.05f;
                    out.rain_sflash = 1.0f;
                }
                // rain_a（= _TimeX·Speed）在下方时间块算完 _TimeX 后赋值，见 6.367
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                if (rain_on_t >= 0) { rain_acc_ns += fe.t_ns - rain_on_t; rain_on_t = -1; }
                out.rain_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters
