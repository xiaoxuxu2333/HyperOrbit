// RecolorTrack（SRC: ffxRecolorFloorPlus.cs）
//
// 与 MoveTrack 的差别：不做 settled 缓存，每帧把「已开始且与可见窗口相交」的整批事件按
// 开始顺序推给渲染端，由渲染端取最晚一条（覆盖语义）。u 不带上条的 +25 ms 起跑延迟。
#include "events/events.h"

#include <algorithm>

#include "events/ev_common.h"

namespace ho::events {

void ev_recolor_track(EvCtx& c) {
    const Chart& chart = c.chart;
    const int64_t t_ns = c.t_ns;
    const int32_t vs = c.vis_start;
    const int32_t ve = c.vis_end;
    VfxState& out = c.out;

    for (const auto& rc : chart.recolor_track_events) {
        if (rc.t_ns > t_ns) break;
        if (rc.end_floor < vs || rc.start_floor >= ve) continue;
        float u = eval_progress(t_ns, rc.t_ns, rc.duration_ns, rc.ease);
        out.active_recolors.push_back({
            rc.start_floor, rc.end_floor, rc.color, rc.style, rc.has_color, rc.has_style, u, rc.glow, rc.has_glow, rc.color_seg, rc.gap_length
        });
    }
    out.recolor_min_floor = INT32_MAX;
    out.recolor_max_floor = INT32_MIN;
    for (const auto& rc : out.active_recolors) {
        out.recolor_min_floor = (std::min)(out.recolor_min_floor, rc.start_floor);
        out.recolor_max_floor = (std::max)(out.recolor_max_floor, rc.end_floor);
    }
}

// SetConditionalEvents 的 TFX_RECOLOR 一次性版本（prog 由 ev_one_shots 按 t0/t1 算好）。
void os_recolor_track(const VfxState::OneShot& o, float prog, int32_t vis_start, int32_t vis_end, VfxState& out) {
    if (o.b >= vis_start && o.a < vis_end) {
        out.active_recolors.push_back({o.a, o.b, o.color, o.i[2], o.i[0], o.i[1], prog, 100.0f, 0, 0, o.gap_length});
    }
}

}  // namespace ho::events
