// ScalePlanets（缩放行星）—— SRC: ffxScalePlanetsPlus.cs
//
//   target：0=全部、1=红、2=蓝、3=第三个；scale 钳在 [0.05, 8]。
//   os_scale_planets 是 SetConditionalEvents 的 TFX_SCALE_PLANETS 一次性版本。
#include "events.h"
#include "parse_temps.h"

#include "ev_common.h"

#include <algorithm>

namespace ho::events {

void ev_scale_planets(EvCtx& c) {
    const Chart& chart = c.chart;
    VfxState& out = c.out;
    struct TweenState {
        float start = 1.0f;
        float target = 1.0f;
        int64_t t0_ns = 0;
        int64_t dur_ns = 0;
        EaseType ease = EaseType::Linear;
        bool active = false;
    } tw[3];
    auto eval_tw = [](const TweenState& s, int64_t t_ns) -> float {
        if (!s.active) return s.target;
        const float u = eval_progress(t_ns, s.t0_ns, s.dur_ns, s.ease);
        return s.start + (s.target - s.start) * u;
    };
    for (const auto& sp : chart.scale_planet_events) {
        if (sp.t_ns > c.t_ns) break;
        if (sp.manual_only) continue;
        const float target = std::max(0.0f, sp.scale);
        for (int p = 0; p < 3; ++p) {
            const bool hit = (sp.target == 0)
                ? ((sp.active_mask & static_cast<uint8_t>(1u << p)) != 0)
                : (sp.target == p + 1);
            if (!hit) continue;
            const float cur = eval_tw(tw[p], sp.t_ns);
            tw[p].start = cur;
            tw[p].target = target;
            tw[p].t0_ns = sp.t_ns;
            tw[p].dur_ns = sp.duration_ns;
            tw[p].ease = sp.ease;
            tw[p].active = true;
        }
    }
    for (int p = 0; p < 3; ++p) out.planet_scale[p] = eval_tw(tw[p], c.t_ns);
}

void os_scale_planets(const VfxState::OneShot& o, float prog, VfxState& out) {
    float target = std::max(0.0f, o.f[0]);
    if (o.i[0] == 0 || o.i[0] == 1) out.planet_scale[0] += (target - out.planet_scale[0]) * prog;
    if (o.i[0] == 0 || o.i[0] == 2) out.planet_scale[1] += (target - out.planet_scale[1]) * prog;
    if (o.i[0] == 0 || o.i[0] == 3) out.planet_scale[2] += (target - out.planet_scale[2]) * prog;
}

void store_scale_planets(ParseTemps& T) {
    auto& raw_scale_planets = T.raw_scale_planets;
    auto& floor = T.floor;
    auto& dur_val = T.dur_val;
    auto& ao_val = T.ao_val;
    auto& pscale = T.pscale;
    auto& cam_ease = T.cam_ease;
    auto& sp_target = T.sp_target;
    auto& ev_tag = T.ev_tag;
                        raw_scale_planets.push_back({floor, dur_val, ao_val, pscale, sp_target, cam_ease == EaseType::Unset ? EaseType::Linear : cam_ease, ev_tag});

}

}  // namespace ho::events
