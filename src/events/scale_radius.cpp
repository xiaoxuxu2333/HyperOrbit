// ScaleRadius（行星公转半径）—— SRC: ffxScaleRadiusPlus.cs
//
// 这个事件是**跳变**（无 duration/ease）：取最后一条已起跑事件的 scale，钳在 [0.05, 10]。
#include "events.h"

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
        if (it != chart.scale_radius_events.begin()) out.orbit_radius = std::clamp((it - 1)->scale, 0.05f, 10.0f);
    }
}

}  // namespace ho::events
