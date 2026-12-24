// ScreenScroll（卷屏）—— SRC: ffxScreenScrollPlus.cs
//
// 语义：事件给的是**屏幕 UV 速度**（x/y 每秒移动多少屏），位置 = 速度对时间的积分。
//   逐段累加：段 i 的时长 = 下一条事件时间 - 本条时间（最后一条到当前 t）；
//   x=y=0 的事件表示「清零回位」（原版把 scroll 归零）。
//   os_screen_scroll 是 SetConditionalEvents 的 TFX_SCROLL 一次性版本（一次给 dt 积分）。
#include "events.h"
#include "parse_temps.h"

#include "ev_common.h"

#include <algorithm>

namespace ho::events {

void ev_screen_scroll(EvCtx& c) {
    const Chart& chart = c.chart;
    VfxState& out = c.out;
    out.scroll_x = 0.0f;
    out.scroll_y = 0.0f;
    for (size_t i = 0; i < chart.scroll_events.size(); ++i) {
        const auto& se = chart.scroll_events[i];
        if (se.t_ns > c.t_ns) break;
        if (se.x == 0.0f && se.y == 0.0f) {
            out.scroll_x = 0.0f;
            out.scroll_y = 0.0f;
            continue;
        }
        int64_t seg_end = (i + 1 < chart.scroll_events.size()) ? chart.scroll_events[i + 1].t_ns : c.t_ns;
        seg_end = std::min(seg_end, c.t_ns);
        double dt = static_cast<double>(seg_end - se.t_ns) / 1e9;
        if (dt > 0.0) {
            out.scroll_x += se.x * static_cast<float>(dt);
            out.scroll_y += se.y * static_cast<float>(dt);
        }
    }
}

void os_screen_scroll(const VfxState::OneShot& o, float prog, int64_t t_ns, VfxState& out) {
    (void)prog;
    if (o.f[0] == 0.0f && o.f[1] == 0.0f) {
        out.scroll_x = 0.0f;
        out.scroll_y = 0.0f;
    } else {
        const double dt_s = std::max(0.0, static_cast<double>(t_ns - o.t0) / 1e9);
        out.scroll_x += o.f[0] * static_cast<float>(dt_s);
        out.scroll_y += o.f[1] * static_cast<float>(dt_s);
    }
}

void store_screen_scroll(ParseTemps& T) {
    auto& raw_scrolls = T.raw_scrolls;
    auto& floor = T.floor;
    auto& ao_val = T.ao_val;
    auto& ev_tag = T.ev_tag;
    auto& sc_x = T.sc_x;
    auto& sc_y = T.sc_y;
    auto& sc_has_x = T.sc_has_x;
    auto& sc_has_y = T.sc_has_y;
                        raw_scrolls.push_back({floor, ao_val, sc_has_x ? sc_x : 0.0, sc_has_y ? sc_y : 0.0, ev_tag});
                    
}

}  // namespace ho::events
