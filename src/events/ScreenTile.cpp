// ScreenTile（平铺：屏幕空间重复次数）—— SRC: ffxScreenTilePlus.cs
//
//   tile_x/tile_y 是「屏幕里横向/纵向铺几格」，默认 1.0；按 ease 进度插值到目标值。
//   os_screen_tile 是 SetConditionalEvents 的 TFX_SCREENTILE 一次性版本。
#include "events.h"
#include "parse_temps.h"

#include "ev_common.h"

#include <algorithm>
#include <vector>

namespace ho::events {

void ev_screen_tile(EvCtx& c) {
    const Chart& chart = c.chart;
    VfxState& out = c.out;
    out.screen_tile_x = 1.0f;
    out.screen_tile_y = 1.0f;
    // SRC: ffxScreenTilePlus.cs:29-55 —— 时间轴与 TFX_SCREENTILE 共用静态 tweenX/tweenY：
    //   - duration > 0 时 Kill(complete: true) 补完前序 tween 再从终值起跳；
    //   - duration == 0 时直接设值且不杀正在运行的 tween。
    struct TileEv {
        int64_t t_ns;
        int64_t dur_ns;
        int order;
        float tx;
        float ty;
        EaseType ease;
    };
    std::vector<TileEv> merged;
    merged.reserve(chart.screen_tile_events.size() + out.one_shots.size());
    for (const auto& st : chart.screen_tile_events) {
        if (st.manual_only) continue;   // 6.742
        if (st.t_ns > c.t_ns) break;
        merged.push_back({st.t_ns, st.duration_ns, 0, st.tile_x, st.tile_y, st.ease});
    }
    for (const auto& o : out.one_shots) {
        if (o.kind == TFX_SCREENTILE && o.t0 <= c.t_ns) {
            merged.push_back({o.t0, std::max<int64_t>(0, o.t1 - o.t0), 1, o.f[0], o.f[1], o.ease});
        }
    }
    if (merged.empty()) return;
    std::stable_sort(merged.begin(), merged.end(), [](const TileEv& a, const TileEv& b) {
        if (a.t_ns != b.t_ns) return a.t_ns < b.t_ns;
        return a.order < b.order;
    });

    float cur_x = 1.0f, cur_y = 1.0f;
    bool tw_active = false;
    int64_t tw_t0 = 0, tw_t1 = 0;
    float tw_from_x = 1.0f, tw_from_y = 1.0f;
    float tw_to_x = 1.0f, tw_to_y = 1.0f;
    EaseType tw_ease = EaseType::Linear;

    for (const auto& e : merged) {
        if (tw_active && e.t_ns >= tw_t1) {
            cur_x = tw_to_x;
            cur_y = tw_to_y;
            tw_active = false;
        }
        if (e.dur_ns <= 0) {
            if (!tw_active) {
                cur_x = e.tx;
                cur_y = e.ty;
            }
        } else {
            if (tw_active) {
                cur_x = tw_to_x;
                cur_y = tw_to_y;
            }
            tw_active = true;
            tw_t0 = e.t_ns;
            tw_t1 = e.t_ns + e.dur_ns;
            tw_from_x = cur_x;
            tw_from_y = cur_y;
            tw_to_x = e.tx;
            tw_to_y = e.ty;
            tw_ease = e.ease;
        }
    }
    if (tw_active) {
        const float u = eval_progress(c.t_ns, tw_t0, tw_t1 - tw_t0, tw_ease);
        cur_x = tw_from_x + (tw_to_x - tw_from_x) * u;
        cur_y = tw_from_y + (tw_to_y - tw_from_y) * u;
    }
    out.screen_tile_x = cur_x;
    out.screen_tile_y = cur_y;
}

void os_screen_tile(const VfxState::OneShot& o, float prog, VfxState& out) {
    // 6.733: 已在 ev_screen_tile 中与时间轴合并为单 tween 状态机；保留本函数仅作 T08 接口兼容兜底。
    (void)o;
    (void)prog;
    (void)out;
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
