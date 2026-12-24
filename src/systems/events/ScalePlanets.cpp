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
    out.planet_scale[0] = out.planet_scale[1] = out.planet_scale[2] = 1.0f;
    for (const auto& sp : chart.scale_planet_events) {
        if (sp.t_ns > c.t_ns) break;
        float u = eval_progress(c.t_ns, sp.t_ns, sp.duration_ns, sp.ease);
        float target = std::clamp(sp.scale, 0.05f, 8.0f);
        if (sp.target == 0 || sp.target == 1) out.planet_scale[0] += (target - out.planet_scale[0]) * u;
        if (sp.target == 0 || sp.target == 2) out.planet_scale[1] += (target - out.planet_scale[1]) * u;
        if (sp.target == 0 || sp.target == 3) out.planet_scale[2] += (target - out.planet_scale[2]) * u;
    }
}

void os_scale_planets(const VfxState::OneShot& o, float prog, VfxState& out) {
    float target = std::clamp(o.f[0], 0.05f, 8.0f);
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
