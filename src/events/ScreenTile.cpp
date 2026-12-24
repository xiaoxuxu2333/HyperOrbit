// ScreenTile（平铺：屏幕空间重复次数）—— SRC: ffxScreenTilePlus.cs
//
//   tile_x/tile_y 是「屏幕里横向/纵向铺几格」，默认 1.0；按 ease 进度插值到目标值。
//   os_screen_tile 是 SetConditionalEvents 的 TFX_SCREENTILE 一次性版本。
#include "events.h"
#include "parse_temps.h"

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

void store_screen_tile(ParseTemps& T) {
    auto& raw_screen_tiles = T.raw_screen_tiles;
    auto& floor = T.floor;
    auto& dur_val = T.dur_val;
    auto& ao_val = T.ao_val;
    auto& cam_ease = T.cam_ease;
    auto& st_x = T.st_x;
    auto& st_y = T.st_y;
    auto& ev_tag = T.ev_tag;
                        raw_screen_tiles.push_back({floor, dur_val, ao_val, st_x, st_y, cam_ease == EaseType::Unset ? EaseType::Linear : cam_ease, ev_tag});
                    
}

}  // namespace ho::events
