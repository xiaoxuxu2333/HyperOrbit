// ScalePlanets（缩放行星）—— SRC: ffxScalePlanetsPlus.cs
//
//   target：0=全部、1=红、2=蓝、3=第三个；scale 钳在 [0.05, 8]。
//   os_scale_planets 是 SetConditionalEvents 的 TFX_SCALE_PLANETS 一次性版本（6.758 并入 ev_scale_planets 按时间戳归并）。
#include "events.h"
#include "parse_temps.h"

#include "ev_common.h"

#include <algorithm>
#include <vector>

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
    bool has_manual = false;
    for (const auto& o : out.one_shots) {
        if (o.kind == TFX_SCALE_PLANETS && o.t0 <= c.t_ns) { has_manual = true; break; }
    }
    auto apply_sp = [&](int64_t t0_ns, int64_t dur_ns, float raw_scale, uint8_t target_p,
                        uint8_t active_mask, EaseType ease) {
        const float target = std::max(0.0f, raw_scale);
        for (int p = 0; p < 3; ++p) {
            const bool hit = (target_p == 0)
                ? ((active_mask & static_cast<uint8_t>(1u << p)) != 0)
                : (target_p == p + 1);
            if (!hit) continue;
            const float cur = eval_tw(tw[p], t0_ns);
            tw[p].start = cur;
            tw[p].target = target;
            tw[p].t0_ns = t0_ns;
            tw[p].dur_ns = dur_ns;
            tw[p].ease = ease;
            tw[p].active = true;
        }
    };
    if (!has_manual) {
        for (const auto& sp : chart.scale_planet_events) {
            if (sp.t_ns > c.t_ns) break;
            if (sp.manual_only) continue;
            apply_sp(sp.t_ns, sp.duration_ns, sp.scale, sp.target, sp.active_mask, sp.ease);
        }
    } else {
        struct MergedSP {
            int64_t t0_ns = 0, dur_ns = 0;
            float scale = 1.0f;
            uint8_t target = 0, active_mask = 0x7u;
            EaseType ease = EaseType::Linear;
        };
        std::vector<MergedSP> merged;
        for (const auto& sp : chart.scale_planet_events) {
            if (sp.t_ns > c.t_ns) break;
            if (sp.manual_only) continue;
            merged.push_back({sp.t_ns, sp.duration_ns, sp.scale, sp.target, sp.active_mask, sp.ease});
        }
        auto mask_at = [&](int64_t t_at) -> uint8_t {
            if (chart.tiles.empty()) return 0x7u;
            auto it_t = std::upper_bound(chart.tiles.begin(), chart.tiles.end(), t_at,
                [](int64_t val, const Tile& t) { return val < t.t_ns; });
            const size_t idx = (it_t == chart.tiles.begin()) ? 0 : static_cast<size_t>((it_t - chart.tiles.begin()) - 1);
            const Tile& tf = chart.tiles[idx];
            uint8_t amask = static_cast<uint8_t>((1u << tf.pivot_parity) | (1u << tf.planet_next()));
            if (tf.planets == 3 && tf.planet_third() < 3) amask |= static_cast<uint8_t>(1u << tf.planet_third());
            return amask;
        };
        for (const auto& o : out.one_shots) {
            if (o.kind != TFX_SCALE_PLANETS || o.t0 > c.t_ns) continue;
            const uint8_t amask = (o.i[0] == 0) ? mask_at(o.t0) : 0x7u;
            merged.push_back({o.t0, o.t1 - o.t0, o.f[0], o.i[0], amask, o.ease});
        }
        std::stable_sort(merged.begin(), merged.end(),
                         [](const MergedSP& a, const MergedSP& b) { return a.t0_ns < b.t0_ns; });
        for (const auto& m : merged) {
            apply_sp(m.t0_ns, m.dur_ns, m.scale, m.target, m.active_mask, m.ease);
        }
    }
    for (int p = 0; p < 3; ++p) out.planet_scale[p] = eval_tw(tw[p], c.t_ns);
}

void os_scale_planets(const VfxState::OneShot& o, float prog, VfxState& out) {
    (void)o; (void)prog; (void)out;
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
