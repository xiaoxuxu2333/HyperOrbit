// SetBackground（谱面里的 BgColor 事件）—— SRC: ffxBackgroundPlus.cs
//
// 两个入口：
//   ev_bg_color   时间轴版本：按 t_ns 把「最后一条已起跑的事件」整色覆盖到 out.bg_color / bg_img_*；
//   os_bg_color   SetConditionalEvents 的 TFX_BGCOLOR 一次性版本。
#include "events.h"

#include "ev_common.h"

namespace ho::events {

void ev_bg_color(EvCtx& c) {
    const Chart& chart = c.chart;
    VfxState& out = c.out;
    for (const auto& ev : chart.bg_color_events) {
        if (ev.t_ns > c.t_ns) break;
        unpack_col(ev.color, out.bg_color);
        // flags&1 = 这次事件同时换了背景图（image 键）；没换图就只改底色
        if (ev.flags & 1u) {
            if (ev.image_id >= 0) {
                out.bg_img_id = ev.image_id;
                unpack_col(ev.image_color, out.bg_img_color);
                out.bg_img_lock_rot = ev.bg_lock_rot;
                out.bg_img_mode = ev.bg_display_mode;
                out.bg_img_scaling = ev.bg_scaling;
                out.bg_img_loop = ev.bg_loop;
            } else {
                out.bg_img_id = -1;
            }
        }
    }
}

void os_bg_color(const VfxState::OneShot& o, float prog, const Chart& chart, VfxState& out) {
    (void)prog;  // 背景色是一次性覆盖，不插值
    unpack_col(o.color, out.bg_color);
    out.default_bg_visible = !(o.i[0] != 0) && chart.settings.bg_show_default_if_no_image &&
                             (chart.settings.bg_default_tile || (chart.settings.bg_default_shape_type != 2));
}

}  // namespace ho::events
