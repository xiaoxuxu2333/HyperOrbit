// Flash（前景/背景两个平面的闪色）—— SRC: ffxFlashPlus.cs
//
//   ev_flash   时间轴版本：一条事件的 start→end 颜色与透明度按 ease 进度插值，直接覆盖该平面；
//   os_flash   SetConditionalEvents 的 TFX_FLASH 一次性版本（o.a 是目标色 ABGR，o.f[0]/f[1] 是起止不透明度）。
#include "events.h"
#include "parse_temps.h"

#include "config.h"
#include "ev_common.h"

#include <algorithm>
#include <cstdio>

namespace ho::events {

void ev_flash(EvCtx& c) {
    const Chart& chart = c.chart;
    VfxState& out = c.out;
    out.bg_flash[0] = out.bg_flash[1] = out.bg_flash[2] = out.bg_flash[3] = 0.0f;
    out.fg_flash[0] = out.fg_flash[1] = out.fg_flash[2] = out.fg_flash[3] = 0.0f;
    bool has_manual = false;
    for (const auto& o : out.one_shots) {
        if (o.kind == TFX_FLASH && o.t0 <= c.t_ns) { has_manual = true; break; }
    }
    auto apply_flash_item = [&](int64_t t0_ns, int64_t dur_ns, EaseType ease, uint32_t scol, uint32_t ecol,
                                float sa, float ea, uint8_t plane) {
        const float u = eval_progress(c.t_ns, t0_ns, dur_ns, ease);
        float sc[4], ec[4];
        unpack_col(scol, sc);
        unpack_col(ecol, ec);
        const float r = sc[0] + (ec[0] - sc[0]) * u;
        const float g = sc[1] + (ec[1] - sc[1]) * u;
        const float b = sc[2] + (ec[2] - sc[2]) * u;
        const float a = std::clamp(sa + (ea - sa) * u, 0.0f, 1.0f);
        float* dst = (plane == 0) ? out.bg_flash : out.fg_flash;
        dst[0] = r; dst[1] = g; dst[2] = b; dst[3] = a;
        if (chart.settings.legacy_flash) {
            (plane == 0 ? out.fg_flash[3] : out.bg_flash[3]) = 0.0f;
        }
        if (EngineConfig::get().decodbg) {
            std::fprintf(stderr, "[Flash] t=%.3f dur=%.3f plane=%d sc=%08X ec=%08X op=%.2f->%.2f u=%.3f a=%.3f\n",
                         static_cast<double>(t0_ns) / 1e9, static_cast<double>(dur_ns) / 1e9,
                         static_cast<int>(plane), scol, ecol,
                         static_cast<double>(sa), static_cast<double>(ea),
                         static_cast<double>(u), static_cast<double>(a));
        }
    };
    if (!has_manual) {
        for (const auto& fl : chart.flash_events) {
            if (fl.t_ns > c.t_ns) break;
            if (fl.manual_only) continue;
            apply_flash_item(fl.t_ns, fl.duration_ns, fl.ease, fl.start_color, fl.end_color,
                             fl.start_opacity, fl.end_opacity, fl.plane);
        }
        return;
    }
    struct MergedFlash {
        int64_t t0_ns = 0, dur_ns = 0;
        EaseType ease = EaseType::Linear;
        uint32_t scol = 0xFFFFFFFFu, ecol = 0xFFFFFFFFu;
        float sa = 0.0f, ea = 0.0f;
        uint8_t plane = 1;
    };
    std::vector<MergedFlash> merged;
    for (const auto& fl : chart.flash_events) {
        if (fl.t_ns > c.t_ns) break;
        if (fl.manual_only) continue;
        merged.push_back({fl.t_ns, fl.duration_ns, fl.ease, fl.start_color, fl.end_color,
                          fl.start_opacity, fl.end_opacity, fl.plane});
    }
    for (const auto& o : out.one_shots) {
        if (o.kind != TFX_FLASH || o.t0 > c.t_ns) continue;
        merged.push_back({o.t0, o.t1 - o.t0, o.ease, o.color, static_cast<uint32_t>(o.a),
                          o.f[0], o.f[1], o.i[0]});
    }
    std::stable_sort(merged.begin(), merged.end(),
                     [](const MergedFlash& a, const MergedFlash& b) { return a.t0_ns < b.t0_ns; });
    for (const auto& m : merged) {
        apply_flash_item(m.t0_ns, m.dur_ns, m.ease, m.scol, m.ecol, m.sa, m.ea, m.plane);
    }
}

void os_flash(const VfxState::OneShot& o, float prog, VfxState& out, bool legacy_flash) {
    (void)o; (void)prog; (void)out; (void)legacy_flash;
}

void store_flash(ParseTemps& T) {
    auto& raw_flashes = T.raw_flashes;
    auto& floor = T.floor;
    auto& dur_val = T.dur_val;
    auto& ao_val = T.ao_val;
    auto& cam_ease = T.cam_ease;
    auto& fl_scol = T.fl_scol;
    auto& fl_ecol = T.fl_ecol;
    auto& fl_sop = T.fl_sop;
    auto& fl_eop = T.fl_eop;
    auto& fl_plane = T.fl_plane;
    auto& ev_tag = T.ev_tag;
                        raw_flashes.push_back({floor, dur_val, ao_val, fl_scol, fl_ecol, fl_sop, fl_eop, fl_plane, cam_ease == EaseType::Unset ? EaseType::Linear : cam_ease, ev_tag});

}

}  // namespace ho::events
