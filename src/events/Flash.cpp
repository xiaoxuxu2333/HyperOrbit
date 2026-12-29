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
    for (const auto& fl : chart.flash_events) {
        if (fl.t_ns > c.t_ns) break;
        if (fl.manual_only) continue;
        float u = eval_progress(c.t_ns, fl.t_ns, fl.duration_ns, fl.ease);
        float sc[4], ec[4];
        unpack_col(fl.start_color, sc);
        unpack_col(fl.end_color, ec);
        float sa = fl.start_opacity;
        float ea = fl.end_opacity;
        float r = sc[0] + (ec[0] - sc[0]) * u;
        float g = sc[1] + (ec[1] - sc[1]) * u;
        float b = sc[2] + (ec[2] - sc[2]) * u;
        float a = std::clamp(sa + (ea - sa) * u, 0.0f, 1.0f);
        float* dst = (fl.plane == 0) ? out.bg_flash : out.fg_flash;
        dst[0] = r; dst[1] = g; dst[2] = b; dst[3] = a;
        if (chart.settings.legacy_flash) {
            (fl.plane == 0 ? out.fg_flash[3] : out.bg_flash[3]) = 0.0f;
        }
        if (EngineConfig::get().decodbg) {
            std::fprintf(stderr, "[Flash] t=%.3f dur=%.3f plane=%d sc=%08X ec=%08X op=%.2f->%.2f u=%.3f a=%.3f\n",
                         static_cast<double>(fl.t_ns) / 1e9, static_cast<double>(fl.duration_ns) / 1e9,
                         static_cast<int>(fl.plane), fl.start_color, fl.end_color,
                         static_cast<double>(fl.start_opacity), static_cast<double>(fl.end_opacity),
                         static_cast<double>(u), static_cast<double>(a));
        }
    }
}

void os_flash(const VfxState::OneShot& o, float prog, VfxState& out, bool legacy_flash) {
    float sc[4], ec[4];
    unpack_col(o.color, sc);
    ec[0] = static_cast<float>(((o.a >> 0) & 0xFF)) / 255.0f;
    ec[1] = static_cast<float>(((o.a >> 8) & 0xFF)) / 255.0f;
    ec[2] = static_cast<float>(((o.a >> 16) & 0xFF)) / 255.0f;
    ec[3] = static_cast<float>(((static_cast<uint32_t>(o.a) >> 24) & 0xFF)) / 255.0f;
    float r = sc[0] + (ec[0] - sc[0]) * prog;
    float g = sc[1] + (ec[1] - sc[1]) * prog;
    float b = sc[2] + (ec[2] - sc[2]) * prog;
    float a = std::clamp(o.f[0] + (o.f[1] - o.f[0]) * prog, 0.0f, 1.0f);
    float* dst = (o.i[0] == 0) ? out.bg_flash : out.fg_flash;
    dst[0] = r; dst[1] = g; dst[2] = b; dst[3] = a;
    if (legacy_flash) {
        (o.i[0] == 0 ? out.fg_flash[3] : out.bg_flash[3]) = 0.0f;
    }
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
