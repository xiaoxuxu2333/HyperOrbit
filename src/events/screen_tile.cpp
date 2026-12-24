// ScreenTile（平铺：屏幕空间重复次数）—— SRC: ffxScreenTilePlus.cs
//
//   tile_x/tile_y 是「屏幕里横向/纵向铺几格」，默认 1.0；按 ease 进度插值到目标值。
//   os_screen_tile 是 SetConditionalEvents 的 TFX_SCREENTILE 一次性版本。
#include "events.h"

#include "ev_common.h"

namespace ho::events {

void ev_screen_tile(EvCtx& c) {
    const Chart& chart = c.chart;
    VfxState& out = c.out;
    out.screen_tile_x = 1.0f;
    out.screen_tile_y = 1.0f;
    for (const auto& st : chart.screen_tile_events) {
        if (st.t_ns > c.t_ns) break;
        float u = eval_progress(c.t_ns, st.t_ns, st.duration_ns, st.ease);
        out.screen_tile_x += (st.tile_x - out.screen_tile_x) * u;
        out.screen_tile_y += (st.tile_y - out.screen_tile_y) * u;
    }
}

void os_screen_tile(const VfxState::OneShot& o, float prog, VfxState& out) {
    out.screen_tile_x += (o.f[0] - out.screen_tile_x) * prog;
    out.screen_tile_y += (o.f[1] - out.screen_tile_y) * prog;
}

}  // namespace ho::events
