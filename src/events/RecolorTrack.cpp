// RecolorTrack（SRC: ffxRecolorFloorPlus.cs）
//
// 与 MoveTrack 的差别：不做 settled 缓存，每帧把「已开始且与可见窗口相交」的整批事件按
// 开始顺序推给渲染端，由渲染端取最晚一条（覆盖语义）。
// 起跑相位：换色**不带**延迟。原版 `ffxRecolorFloorPlus.StartEffect` 直接调
//   `scrFloor.ColorFloor` → `TweenColor`（SRC: ffxRecolorFloorPlus.cs:73-128 / scrFloor.cs:1732），
//   TweenColor 的起算点就是事件时刻本身；6.644 真值实测（temp\rec_truth4，60fps）：
//   t=2.5000（事件帧）sr_g=1.0000 → 2.5167=0.9830 → 2.5333=0.9670，即 t0=2.5000±1 ms、斜率 1/60 每帧。
//   6.642 曾给它加 kMoveStartLatencyNs（25 ms），曲线整体后移 1.5 帧（真值 3.5000 到纯红、我方 3.5500）；
//   6.644 把常量改回 0，这里不再传。
#include "parse_temps.h"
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

    if (out.manual_recolors.empty()) {
        for (const auto& rc : chart.recolor_track_events) {
            if (rc.t_ns > t_ns) break;
            if (rc.end_floor < vs || rc.start_floor >= ve) continue;
            float u = eval_progress(t_ns, rc.t_ns, rc.duration_ns, rc.ease);
            out.active_recolors.push_back({
                rc.start_floor, rc.end_floor, rc.color, rc.style, rc.has_color, rc.has_style, u, rc.glow, rc.has_glow, rc.color_seg, rc.gap_length,
                rc.color2, rc.has_color2, rc.type, rc.pulse, rc.anim_dur, rc.pulse_len,
                rc.tex_index, rc.tex_scale, rc.has_tex
            });
        }
    } else {
        struct MergedRC {
            int64_t t0_ns = 0;
            TileRecolorActive item{};
        };
        std::vector<MergedRC> merged;
        for (const auto& rc : chart.recolor_track_events) {
            if (rc.t_ns > t_ns) break;
            if (rc.end_floor < vs || rc.start_floor >= ve) continue;
            float u = eval_progress(t_ns, rc.t_ns, rc.duration_ns, rc.ease);
            merged.push_back({rc.t_ns, {
                rc.start_floor, rc.end_floor, rc.color, rc.style, rc.has_color, rc.has_style, u, rc.glow, rc.has_glow, rc.color_seg, rc.gap_length,
                rc.color2, rc.has_color2, rc.type, rc.pulse, rc.anim_dur, rc.pulse_len,
                rc.tex_index, rc.tex_scale, rc.has_tex
            }});
        }
        for (const auto& mr : out.manual_recolors) {
            if (mr.src < 0 || static_cast<size_t>(mr.src) >= chart.manual_recolor_events.size()) continue;
            if (mr.t0_ns > t_ns) continue;
            const auto& rc = chart.manual_recolor_events[static_cast<size_t>(mr.src)];
            if (rc.end_floor < vs || rc.start_floor >= ve) continue;
            float u = eval_progress(t_ns, mr.t0_ns, rc.duration_ns, rc.ease);
            merged.push_back({mr.t0_ns, {
                rc.start_floor, rc.end_floor, rc.color, rc.style, rc.has_color, rc.has_style, u, rc.glow, rc.has_glow, rc.color_seg, rc.gap_length,
                rc.color2, rc.has_color2, rc.type, rc.pulse, rc.anim_dur, rc.pulse_len,
                rc.tex_index, rc.tex_scale, rc.has_tex
            }});
        }
        std::stable_sort(merged.begin(), merged.end(),
                         [](const MergedRC& a, const MergedRC& b) { return a.t0_ns < b.t0_ns; });
        for (const auto& m : merged) out.active_recolors.push_back(m.item);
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
    (void)o; (void)prog; (void)vis_start; (void)vis_end; (void)out;
}

void store_recolor_track(ParseTemps& T) {
    auto& raw_recolors = T.raw_recolors;
    auto& floor = T.floor;
    auto& dur_val = T.dur_val;
    auto& ao_val = T.ao_val;
    auto& mgap_len = T.mgap_len;
    auto& c_has_col = T.c_has_col;
    auto& c_has_style = T.c_has_style;
    auto& c_col = T.c_col;
    auto& c_style = T.c_style;
    auto& cam_ease = T.cam_ease;
    auto& st_off = T.st_off;
    auto& en_off = T.en_off;
    auto& st_rel = T.st_rel;
    auto& en_rel = T.en_rel;
    auto& ev_tag = T.ev_tag;
    auto& cs_has_c2 = T.cs_has_c2;
    auto& cs_has_type = T.cs_has_type;
    auto& cs_has_pulse = T.cs_has_pulse;
    auto& cs_has_dur = T.cs_has_dur;
    auto& cs_has_plen = T.cs_has_plen;
    auto& cs_c2 = T.cs_c2;
    auto& cs_type = T.cs_type;
    auto& cs_pulse = T.cs_pulse;
    auto& cs_dur = T.cs_dur;
    auto& cs_plen = T.cs_plen;
    auto& cs_glow = T.cs_glow;
    auto& cs_has_glow = T.cs_has_glow;
    auto& cs_tex = T.cs_tex;
    auto& cs_txs = T.cs_txs;
    auto& cs_has_tex = T.cs_has_tex;
    auto& cs_has_txs = T.cs_has_txs;
    auto& dis_tex = T.dis_tex;   // 6.709：disabled.trackTexture / trackTextureScale（与 ChangeTrack 同口径）
    auto& dis_txs = T.dis_txs;
                        raw_recolors.push_back({floor, dur_val, ao_val, st_off, en_off, st_rel, en_rel, c_col, static_cast<uint8_t>(c_style), c_has_col, c_has_style, cam_ease == EaseType::Unset ? EaseType::Linear : cam_ease, ev_tag,
                                                cs_c2, cs_has_c2, cs_type, cs_has_type, cs_pulse, cs_has_pulse,
                                                static_cast<float>(cs_dur), static_cast<float>(cs_plen), cs_has_dur, cs_has_plen,
                                                static_cast<float>(cs_glow), cs_has_glow, mgap_len < 0 ? 0 : mgap_len,
                                                cs_tex, static_cast<float>(cs_txs),
                                                dis_tex ? static_cast<uint8_t>(0) : cs_has_tex,
                                                dis_txs ? static_cast<uint8_t>(0) : cs_has_txs});

}

}  // namespace ho::events
