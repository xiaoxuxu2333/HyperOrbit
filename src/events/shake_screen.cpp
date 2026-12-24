// ShakeScreen（屏幕抖动）—— SRC: ffxShakeScreenPlus.cs
//
//   ev_shake_screen   时间轴版本：正弦/余弦双轴、频率由 intensity 推、强度按 strength/100*0.45；
//   os_shake          SetConditionalEvents 的 TFX_SHAKE 一次性版本。
#include "events.h"

#include "ev_common.h"

#include <algorithm>
#include <cmath>

namespace ho::events {

void ev_shake_screen(EvCtx& c) {
    const Chart& chart = c.chart;
    VfxState& out = c.out;
    out.shake_dx = 0.0;
    out.shake_dy = 0.0;
    // 已结束的事件用游标跳过（每帧不必从头扫）
    if (c.t_ns < out.prev_eval_t_ns || out.cached_chart != &chart) out.settled_shake_idx = 0;
    while (out.settled_shake_idx < chart.shake_events.size()) {
        const auto& sh = chart.shake_events[out.settled_shake_idx];
        if (sh.t_ns > c.t_ns || sh.t_ns + std::max<int64_t>(0, sh.duration_ns) >= c.t_ns) break;
        ++out.settled_shake_idx;
    }
    double sec = static_cast<double>(c.t_ns) / 1e9;
    for (size_t si = out.settled_shake_idx; si < chart.shake_events.size(); ++si) {
        const auto& sh = chart.shake_events[si];
        if (sh.t_ns > c.t_ns) break;
        if (sh.duration_ns <= 0 || c.t_ns > sh.t_ns + sh.duration_ns) continue;
        double u = std::clamp(static_cast<double>(c.t_ns - sh.t_ns) / static_cast<double>(sh.duration_ns), 0.0, 1.0);
        double env = sh.fade_out ? (1.0 - eval_ease(sh.ease, u)) : 1.0;
        double amp = (sh.strength / 100.0) * 0.45 * env;
        double freq = 45.0 + std::clamp(static_cast<double>(sh.intensity), 0.0, 200.0) * 0.6;
        out.shake_dx += std::sin(sec * freq * 6.2831853 + 0.7) * amp;
        out.shake_dy += std::cos(sec * freq * 5.7182818 + 1.9) * amp;
    }
}

void os_shake(const VfxState::OneShot& o, float prog, int64_t t_ns, VfxState& out) {
    (void)prog;
    if (o.t1 > o.t0 && t_ns <= o.t1) {
        double sec = static_cast<double>(t_ns) / 1e9;
        double raw_u = std::clamp(static_cast<double>(t_ns - o.t0) / static_cast<double>(o.t1 - o.t0), 0.0, 1.0);
        double env = o.i[0] ? (1.0 - eval_ease(o.ease, raw_u)) : 1.0;
        double amp = (o.f[0] / 100.0) * 0.45 * env;
        double freq = 45.0 + std::clamp(static_cast<double>(o.f[1]), 0.0, 200.0) * 0.6;
        out.shake_dx += std::sin(sec * freq * 6.2831853 + 0.7) * amp;
        out.shake_dy += std::cos(sec * freq * 5.7182818 + 1.9) * amp;
    }
}

}  // namespace ho::events
