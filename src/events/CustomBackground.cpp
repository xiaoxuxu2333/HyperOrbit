// SetBackground（谱面里的 BgColor 事件）—— SRC: ffxBackgroundPlus.cs
//
// 两个入口：
//   ev_bg_color   时间轴版本：按 t_ns 把「最后一条已起跑的事件」整色覆盖到 out.bg_color / bg_img_*；
//   os_bg_color   SetConditionalEvents 的 TFX_BGCOLOR 一次性版本（6.757 并入 manual_bgs）。
#include "events.h"
#include "parse_temps.h"

#include "ev_common.h"

#include <algorithm>

namespace ho::events {

static void apply_bg_ev(const BgColorEvent& ev, VfxState& out) {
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
            out.bg_orig_w = ev.orig_w;
            out.bg_orig_h = ev.orig_h;
            out.bg_img_smooth = ev.bg_image_smoothing;
            out.bg_img_par_x = ev.bg_parallax_x;
            out.bg_img_par_y = ev.bg_parallax_y;
        } else {
            out.bg_img_id = -1;
            out.bg_orig_w = 0.0f;
            out.bg_orig_h = 0.0f;
        }
    }
}

void ev_bg_color(EvCtx& c) {
    const Chart& chart = c.chart;
    VfxState& out = c.out;
    if (out.manual_bgs.empty()) {
        for (const auto& ev : chart.bg_color_events) {
            if (ev.t_ns > c.t_ns) break;
            if (ev.manual_only) continue;
            apply_bg_ev(ev, out);
        }
        return;
    }
    struct BgItem { int64_t t_ns; const BgColorEvent* ev; };
    std::vector<BgItem> items;
    items.reserve(chart.bg_color_events.size() + out.manual_bgs.size());
    for (const auto& ev : chart.bg_color_events) {
        if (ev.t_ns > c.t_ns) break;
        if (!ev.manual_only) items.push_back({ev.t_ns, &ev});
    }
    for (const auto& mb : out.manual_bgs) {
        if (mb.src >= 0 && static_cast<size_t>(mb.src) < chart.bg_color_events.size() && mb.t0_ns <= c.t_ns) {
            items.push_back({mb.t0_ns, &chart.bg_color_events[static_cast<size_t>(mb.src)]});
        }
    }
    std::stable_sort(items.begin(), items.end(), [](const BgItem& a, const BgItem& b) { return a.t_ns < b.t_ns; });
    for (const auto& it : items) apply_bg_ev(*it.ev, out);
}

void os_bg_color(const VfxState::OneShot& o, float prog, const Chart& chart, VfxState& out) {
    (void)o; (void)prog; (void)chart; (void)out;
}

void store_custom_background(ParseTemps& T) {
    auto& out = T.out;
    auto& img_map = T.img_map;
    auto& raw_bgs = T.raw_bgs;
    auto& floor = T.floor;
    auto& ao_val = T.ao_val;
    auto& ev_col = T.ev_col;
    auto& bg_img_name = T.bg_img_name;
    auto& bg_img_col = T.bg_img_col;
    auto& bg_mode = T.bg_mode;
    auto& bg_lock = T.bg_lock;
    auto& bg_loop = T.bg_loop;
    auto& bg_scaling = T.bg_scaling;
    auto& bg_smooth = T.bg_smooth;
    auto& morig_w = T.morig_w;
    auto& morig_h = T.morig_h;
    auto& ev_tag = T.ev_tag;
                        const int32_t bg_im = bg_img_name.empty()
                                                  ? -1
                                                  : intern_image(out.image_names, img_map, bg_img_name);
                        // SRC: scnGame.cs:1766 & ffxCustomBackgroundPlus.cs:51-67
                        //   FitToScreen 时 parallax 禁用，置 100%；即使 bgImage 为空也必须标记更新槽位以清空旧图。
                        const float bg_px = (bg_mode == 0 || !(T.md_mask & (1u << 9))) ? 100.0f : static_cast<float>(T.par_x);
                        const float bg_py = (bg_mode == 0 || !(T.md_mask & (1u << 10))) ? 100.0f : static_cast<float>(T.par_y);
                        raw_bgs.push_back({floor, ao_val, ev_col, 1,
                                           ev_tag, bg_im, std::string(), bg_img_col, bg_mode, bg_lock,
                                           bg_loop, bg_scaling,
                                           static_cast<float>(morig_w), static_cast<float>(morig_h),
                                           bg_smooth, bg_px, bg_py});

}

}  // namespace ho::events
