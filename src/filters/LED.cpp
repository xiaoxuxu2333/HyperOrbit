// LED（6.559）：从 vfx.cpp 的 eval_filters_from_list 整段搬出，一个滤镜一个 TU。
//   块体一字未改 —— 只有「跨事件累积量」（_TimeX 累加 / 段起点…）变成 FilterTemps 的引用，
//   接线在下面 auto& 那几行；所有权仍在 eval.cpp。
//   触发条件（留在 eval.cpp 的骨架里）：if (fe.filter_id == static_cast<uint8_t>(FilterType::LED))
#include "filters/filter_temps.h"

namespace ho::filters {

void apply_LED(FilterTemps& F) {
    auto& fe = F.fe;
    auto& out = F.out;
    auto& filter_from_adv = F.filter_from_adv;   // 数组引用
    int64_t& led_acc_ns = F.led_acc_ns;
    int64_t& led_on_t = F.led_on_t;

            if (fe.enabled) {
                if (led_on_t < 0) led_on_t = fe.t_ns;
                // Mathf.RoundToInt(5·fI)，fI = intensity/100；Unity 的 RoundToInt 是 round-half-to-even
                // （I=50 ⇒ 2.5 → 2，与原版网格周期实测 2 px 一致），所以用 nearbyint 而不是 floor(x+0.5)
                float sz = fe.advanced
                    ? F.ap(fe.has_fade != 0, fe.cp_fade, 5.0f, out.led_size)
                    : std::nearbyint(0.05f * fe.intensity);
                float fade = fe.advanced
                    ? F.ap(fe.has_zoomfade != 0, fe.cp_zoomfade / 100.0f, 0.0f, out.filter_val[fe.filter_id])
                    : 1.0f;
                out.led_on = true;
                out.led_size = sz;
                out.filter_val[fe.filter_id] = fade;
            } else {
                if (led_on_t >= 0) { led_acc_ns += fe.t_ns - led_on_t; led_on_t = -1; }
                out.led_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            return;
}

}  // namespace ho::filters
