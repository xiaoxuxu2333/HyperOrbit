// ScaleRadius（行星公转半径）—— SRC: ffxScaleRadiusPlus.cs
//
// 这个事件是**跳变**（无 duration/ease）：取最后一条已起跑事件的 scale，钳在 [0.05, 10]。
#include "events.h"
#include "parse_temps.h"

#include "ev_common.h"

#include <algorithm>

namespace ho::events {

void ev_scale_radius(EvCtx& c) {    const Chart& chart = c.chart;
    VfxState& out = c.out;
    out.orbit_radius = 1.0f;
    if (!chart.scale_radius_events.empty()) {
        auto it = std::upper_bound(chart.scale_radius_events.begin(), chart.scale_radius_events.end(), c.t_ns,
                                   [](int64_t t, const auto& e) { return t < e.t_ns; });
        for (auto r = it; r != chart.scale_radius_events.begin();) {
            --r;
            if (r->manual_only) continue;
            out.orbit_radius = std::max(1e-4f, r->scale);
            break;
        }
    }
}

// 6.736：TFX_SCALE_RADIUS —— tag 触发的一次性版本。原版 ffxScaleRadiusPlus 也是 ffxPlusBase，
//   没有 duration/ease（就是跳变），所以这里直接写 orbit_radius。
//   求值顺序上 ev_scale_radius（:153）先跑、ev_one_shots（:192）后跑，手动触发能压过时间轴最后一条。
void os_scale_radius(const VfxState::OneShot& o, float prog, VfxState& out) {
    (void)prog;
    out.orbit_radius = std::max(1e-4f, o.f[0]);
}

void store_scale_radius(ParseTemps& T) {    auto& raw_scale_radii = T.raw_scale_radii;
    auto& floor = T.floor;
    auto& pscale = T.pscale;
    auto& ev_tag = T.ev_tag;
                        raw_scale_radii.push_back({floor, T.ao_val, pscale, ev_tag});

}

}  // namespace ho::events
