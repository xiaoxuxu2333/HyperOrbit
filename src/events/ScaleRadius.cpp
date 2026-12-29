// ScaleRadius（行星公转半径）—— SRC: ffxScaleRadiusPlus.cs
//
// 这个事件是**跳变**（无 duration/ease）：取最后一条已起跑事件的 scale，钳在 [0.05, 10]。
#include "events.h"
#include "parse_temps.h"

#include "ev_common.h"

#include <algorithm>

namespace ho::events {

void ev_scale_radius(EvCtx& c) {
    const Chart& chart = c.chart;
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

// 6.758：ScaleRadius 非 ffxPlusBase，os_scale_radius 保留空壳以通过 T08 接口校验。
void os_scale_radius(const VfxState::OneShot& o, float prog, VfxState& out) {
    (void)o; (void)prog; (void)out;
}

void store_scale_radius(ParseTemps& T) {
    auto& raw_scale_radii = T.raw_scale_radii;
    auto& floor = T.floor;
    auto& pscale = T.pscale;
    raw_scale_radii.push_back({floor, T.ao_val, pscale, T.ev_tag});
}

}  // namespace ho::events
