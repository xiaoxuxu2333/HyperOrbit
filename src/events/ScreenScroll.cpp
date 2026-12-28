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
#include <vector>

namespace ho::events {

void ev_screen_scroll(EvCtx& c) {
    const Chart& chart = c.chart;
    VfxState& out = c.out;
    out.scroll_x = 0.0f;
    out.scroll_y = 0.0f;

    // SRC: ffxScreenScrollPlus.cs:27-30 + ScreenScroll.cs:48-63 —— 主相机单个 ScreenScroll 组件，
    // 时间轴与 TFX_SCROLL 一次性事件按时间合并排序，后触发直接覆写 scrollSpeed（0,0 清零）。
    struct ScrollSeg {
        int64_t t_ns;
        int order;
        float x;
        float y;
    };
    std::vector<ScrollSeg> merged;
    merged.reserve(chart.scroll_events.size() + out.one_shots.size());
    for (const auto& se : chart.scroll_events) {
        if (se.manual_only) continue;   // 6.742
        if (se.t_ns > c.t_ns) break;
        merged.push_back({se.t_ns, 0, se.x, se.y});
    }
    for (const auto& o : out.one_shots) {
        if (o.kind == TFX_SCROLL && o.t0 <= c.t_ns) {
            merged.push_back({o.t0, 1, o.f[0], o.f[1]});
        }
    }
    if (merged.empty()) return;
    std::stable_sort(merged.begin(), merged.end(), [](const ScrollSeg& a, const ScrollSeg& b) {
        if (a.t_ns != b.t_ns) return a.t_ns < b.t_ns;
        return a.order < b.order;
    });

    for (size_t i = 0; i < merged.size(); ++i) {
        const auto& se = merged[i];
        if (se.x == 0.0f && se.y == 0.0f) {
            out.scroll_x = 0.0f;
            out.scroll_y = 0.0f;
            continue;
        }
        int64_t seg_end = (i + 1 < merged.size()) ? merged[i + 1].t_ns : c.t_ns;
        seg_end = std::min(seg_end, c.t_ns);
        const double dt = static_cast<double>(seg_end - se.t_ns) / 1e9;
        if (dt > 0.0) {
            out.scroll_x += se.x * static_cast<float>(dt);
            out.scroll_y += se.y * static_cast<float>(dt);
        }
    }
}

void os_screen_scroll(const VfxState::OneShot& o, float prog, int64_t t_ns, VfxState& out) {
    // 6.733: 已在 ev_screen_scroll 中与时间轴合并为单组件状态机；保留本函数仅作 T08 接口兼容兜底。
    (void)o;
    (void)prog;
    (void)t_ns;
    (void)out;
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
