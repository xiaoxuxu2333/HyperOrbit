// 一次性 tag 效果的调度：SetConditionalEvents / SetInputEvent 触发后往 out.one_shots 里压一条，
//   这里每帧做「过期剔除 → 按 kind 分发」。每个 kind 的求值体都在它自己的事件 TU 里。
#include "events.h"

#include "ev_common.h"

#include <algorithm>

namespace ho::events {

void ev_one_shots(EvCtx& c) {
    VfxState& out = c.out;
    const int64_t t_ns = c.t_ns;

    // 摄像头偏移是「每帧清零再由一次性效果累加」；时间轴 MoveCamera 走 camera.cpp，另加。
    out.cam_dx = 0.0f;
    out.cam_dy = 0.0f;

    if (!out.one_shots.empty()) {
        out.one_shots.erase(std::remove_if(out.one_shots.begin(), out.one_shots.end(),
                                           [&](const VfxState::OneShot& o) {
                                               if (o.kind == TFX_SHAKE) return t_ns > o.t1;
                                               if (o.kind == TFX_FLASH && o.f[1] <= 0.001f) return o.t1 + 5000000000LL < t_ns;
                                               return false;
                                           }),
                            out.one_shots.end());
    }
    for (const auto& o : out.one_shots) {
        if (t_ns < o.t0) continue;
        float u = eval_progress(t_ns, o.t0, o.t1 - o.t0, o.ease);
        float prog = (o.t1 <= o.t0) ? 1.0f : u;
        switch (o.kind) {
        case TFX_FLASH: os_flash(o, prog, out, c.chart.settings.legacy_flash); break;
        case TFX_SHAKE: os_shake(o, prog, t_ns, c.chart, out); break;
        case TFX_BLOOM: os_bloom(o, prog, out); break;
        case TFX_FILTER: os_filter(o, prog, out); break;
        case TFX_BGCOLOR: os_bg_color(o, prog, c.chart, out); break;
        case TFX_SCREENTILE: os_screen_tile(o, prog, out); break;
        case TFX_SCROLL: os_screen_scroll(o, prog, t_ns, out); break;
        case TFX_HALL: os_hall_of_mirrors(o, prog, out); break;
        case TFX_CAMERA: os_cam(c, o, prog); break;
        case TFX_SCALE_PLANETS: os_scale_planets(o, prog, out); break;
        case TFX_SCALE_RADIUS: os_scale_radius(o, prog, out); break;
        case TFX_MOVETRACK: os_move_track(o, prog, c.vis_start, c.vis_end, out); break;
        case TFX_RECOLOR: os_recolor_track(o, prog, c.vis_start, c.vis_end, out); break;
        default: break;
        }
    }
}

}  // namespace ho::events
