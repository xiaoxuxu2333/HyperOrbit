// MoveTrack（SRC: ffxMoveFloorPlus.cs:98-148）
//
// 语义要点（台账 6.547 / 6.554）：
//   · 起算时刻取事件砖的 entryTime（不是事件挂的那一帧），再整体晚 kMoveStartLatencyNs（6.644 起为 0）；
//   · 同一砖上多条事件是**覆盖**关系：后开始的那条 Kill(complete:true) 掉前一条，
//     任一时刻只有「最晚开始」那条在动；
//   · settled 缓存 = 已收尾那批事件的目标值（等价 DOTween Kill(complete:true) 的落点），
//     逐帧**增量**推进 settled_move_track_idx，只有 tag 触发的一次性事件会让它整体回退。
#include "parse_temps.h"
#include "events/events.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "events/ev_common.h"

namespace ho::events {

void ev_move_track(EvCtx& c) {
    const Chart& chart = c.chart;
    const int64_t t_ns = c.t_ns;
    const int32_t vs = c.vis_start;
    const int32_t ve = c.vis_end;
    VfxState& out = c.out;

    // 一次性 tag 事件（SetConditionalEvents / SetInputEvent）已经往 one_shots 里塞过东西时，
    //   本轮不做 settled 增量，改把时间轴与手动事件按 t0_ns 归并排序后再推进 active_moves。
    bool has_one_shot_mt = false;
    for (const auto& o : out.one_shots) {
        if (o.kind == TFX_MOVETRACK && o.t0 <= t_ns) {
            has_one_shot_mt = true;
            break;
        }
    }
    if (has_one_shot_mt) {
        out.settled_move_track_idx = 0;
        out.has_settled_tile_moves = false;
        out.settled_move_min_floor = INT32_MAX;
        out.settled_move_max_floor = INT32_MIN;
        struct MergedMT {
            int64_t t0_ns = 0;
            TileMoveActive item{};
        };
        std::vector<MergedMT> merged;
        for (const auto& mv : chart.move_track_events) {
            if (mv.t_ns > t_ns) break;
            if (mv.end_floor < vs || mv.start_floor >= ve) continue;
            const float u = eval_progress(t_ns - kMoveStartLatencyNs, mv.t_ns, mv.duration_ns, mv.ease);
            merged.push_back({mv.t_ns, {
                mv.start_floor, mv.end_floor, mv.dx, mv.dy, mv.rot_deg, mv.scale, mv.opacity,
                mv.has_dx, mv.has_dy, mv.has_rot, mv.has_scale, mv.has_opacity, u, mv.gap_length,
                mv.scale_y, mv.has_scale_y
            }});
        }
        for (const auto& o : out.one_shots) {
            if (o.kind != TFX_MOVETRACK || o.t0 > t_ns) continue;
            if (o.b < vs || o.a >= ve) continue;
            const float u = eval_progress(t_ns, o.t0, o.t1 - o.t0, o.ease);
            merged.push_back({o.t0, {
                o.a, o.b, o.f[0], o.f[1], o.f[2], o.f[3], o.f[4],
                o.i[0], o.i[1], o.i[2], o.i[3], o.i[4], u, o.gap_length,
                o.f[5], o.i[5]
            }});
        }
        std::stable_sort(merged.begin(), merged.end(),
                         [](const MergedMT& a, const MergedMT& b) { return a.t0_ns < b.t0_ns; });
        out.move_min_floor = INT32_MAX;
        out.move_max_floor = INT32_MIN;
        for (const auto& m : merged) {
            out.active_moves.push_back(m.item);
            out.move_min_floor = (std::min)(out.move_min_floor, m.item.start_floor);
            out.move_max_floor = (std::max)(out.move_max_floor, m.item.end_floor);
        }
        return;
    }
    if (chart.move_track_events.empty()) {
        if (!out.settled_tile_moves.empty()) {
            std::vector<VfxState::SettledTileMove>().swap(out.settled_tile_moves);
        }
        out.settled_move_track_idx = 0;
        out.settled_move_max_pad = 0.0;
        out.settled_move_min_floor = INT32_MAX;
        out.settled_move_max_floor = INT32_MIN;
        out.has_settled_tile_moves = false;
    } else if (out.cached_chart != &chart || t_ns < out.prev_eval_t_ns ||
               out.settled_tile_moves.size() != chart.tiles.size()) {
        out.settled_tile_moves.assign(chart.tiles.size(), VfxState::SettledTileMove{});
        out.settled_move_track_idx = 0;
        out.settled_move_max_pad = 0.0;
        out.settled_move_min_floor = INT32_MAX;
        out.settled_move_max_floor = INT32_MIN;
        out.has_settled_tile_moves = false;
    }
    if (!has_one_shot_mt && !out.settled_tile_moves.empty()) {
        const int32_t n_fl = static_cast<int32_t>(out.settled_tile_moves.size());
        while (out.settled_move_track_idx < chart.move_track_events.size()) {
            const auto& mv = chart.move_track_events[out.settled_move_track_idx];
            // 结算时刻必须带上 kMoveStartLatencyNs（6.644 起为 0）：补间真正的终点是 t_ns+dur+latency，
            //   只按 t_ns+dur 判会在 latency 非零时让砖提前跳到目标值（6.547 的 25 ms 下实测 18°/540°s ≈ 33 ms）。
            if (mv.t_ns > t_ns || mv.t_ns + std::max<int64_t>(0, mv.duration_ns) + kMoveStartLatencyNs > t_ns) break;
            const int32_t f0 = (std::max<int32_t>)(0, mv.start_floor);
            const int32_t f1 = (std::min<int32_t>)(n_fl - 1, mv.end_floor);
            if (f0 <= f1) {
                out.has_settled_tile_moves = true;
                out.settled_move_min_floor = (std::min)(out.settled_move_min_floor, mv.start_floor);
                out.settled_move_max_floor = (std::max)(out.settled_move_max_floor, mv.end_floor);
                out.settled_move_max_pad = std::max(out.settled_move_max_pad,
                    std::hypot(static_cast<double>(mv.dx), static_cast<double>(mv.dy)));
                if (mv.gap_length > 0) {
                    for (int32_t f = f0; f <= f1; ++f) {
                        if (!move_hits_floor(f, mv.start_floor, mv.end_floor, mv.gap_length)) continue;
                        auto& s = out.settled_tile_moves[static_cast<size_t>(f)];
                        s.has_move = 1;
                        if (mv.has_dx) s.dx = static_cast<double>(mv.dx);
                        if (mv.has_dy) s.dy = static_cast<double>(mv.dy);
                        if (mv.has_rot) s.drot_deg = static_cast<double>(mv.rot_deg);
                        if (mv.has_scale) { s.scale = mv.scale; s.has_scale = 1; }
                        if (mv.has_scale_y) { s.scale_y = mv.scale_y; s.has_scale_y = 1; }
                        if (mv.has_opacity) { s.opacity = mv.opacity; s.has_opacity = 1; }
                    }
                } else {
                    for (int32_t f = f0; f <= f1; ++f) {
                        auto& s = out.settled_tile_moves[static_cast<size_t>(f)];
                        s.has_move = 1;
                        if (mv.has_dx) s.dx = static_cast<double>(mv.dx);
                        if (mv.has_dy) s.dy = static_cast<double>(mv.dy);
                        if (mv.has_rot) s.drot_deg = static_cast<double>(mv.rot_deg);
                        if (mv.has_scale) { s.scale = mv.scale; s.has_scale = 1; }
                        if (mv.has_scale_y) { s.scale_y = mv.scale_y; s.has_scale_y = 1; }
                        if (mv.has_opacity) { s.opacity = mv.opacity; s.has_opacity = 1; }
                    }
                }
            }
            ++out.settled_move_track_idx;
        }
    }
    const size_t mt_start = has_one_shot_mt ? 0 : out.settled_move_track_idx;
    for (size_t mi = mt_start; mi < chart.move_track_events.size(); ++mi) {
        const auto& mv = chart.move_track_events[mi];
        if (mv.t_ns > t_ns) break;
        if (mv.end_floor < vs || mv.start_floor >= ve) continue;
        float u = eval_progress(t_ns - kMoveStartLatencyNs, mv.t_ns, mv.duration_ns, mv.ease);
        // HYPERORBIT_MTDBG：逐条打印本帧参与求值的 MoveTrack（起算时刻/时长/影响砖/位移/缓动/进度）。
        // 排查"砖位对不上"时用来确认某块砖到底是哪条事件在动它、起算时刻取的是哪块砖。
        if (const char* mtdbg = std::getenv("HYPERORBIT_MTDBG")) {
            std::fprintf(stderr, "[MTdbg] t=%.3f ev=%zu t_ns=%.3f dur=%.3f fl=[%d,%d] d=(%.3f,%.3f) ease=%d u=%.4f\n",
                t_ns / 1e9, mi, mv.t_ns / 1e9, mv.duration_ns / 1e9,
                mv.start_floor, mv.end_floor, static_cast<double>(mv.dx), static_cast<double>(mv.dy),
                static_cast<int>(mv.ease), static_cast<double>(u));
            (void)mtdbg;
        }
        out.active_moves.push_back({
            mv.start_floor, mv.end_floor, mv.dx, mv.dy, mv.rot_deg, mv.scale, mv.opacity,
            mv.has_dx, mv.has_dy, mv.has_rot, mv.has_scale, mv.has_opacity, u, mv.gap_length,
            mv.scale_y, mv.has_scale_y
        });
    }

    // 本帧受 MoveTrack 影响的砖窗口：渲染端据此决定要不要走逐砖 check_mv 路径。
    out.move_min_floor = has_one_shot_mt ? INT32_MAX : out.settled_move_min_floor;
    out.move_max_floor = has_one_shot_mt ? INT32_MIN : out.settled_move_max_floor;
    for (const auto& mv : out.active_moves) {
        out.move_min_floor = (std::min)(out.move_min_floor, mv.start_floor);
        out.move_max_floor = (std::max)(out.move_max_floor, mv.end_floor);
    }
}

// SetConditionalEvents 的 TFX_MOVETRACK 一次性版本：tag 触发后也压一条 active_moves，
//   与时间轴那条走同一条渲染路径（prog 由 ev_one_shots 按 t0/t1 算好）。
void os_move_track(const VfxState::OneShot& o, float prog, int32_t vis_start, int32_t vis_end, VfxState& out) {
    (void)o; (void)prog; (void)vis_start; (void)vis_end; (void)out;
}

void store_move_track(ParseTemps& T) {
    auto& raw_moves = T.raw_moves;
    auto& floor = T.floor;
    auto& dur_val = T.dur_val;
    auto& ao_val = T.ao_val;
    auto& px = T.px;
    auto& py = T.py;
    auto& prot = T.prot;
    auto& pscale = T.pscale;
    auto& popac = T.popac;
    auto& phas_x = T.phas_x;
    auto& phas_y = T.phas_y;
    auto& phas_scale = T.phas_scale;
    auto& phas_opac = T.phas_opac;
    auto& phas_rot = T.phas_rot;
    auto& mgap_len = T.mgap_len;
    auto& cam_ease = T.cam_ease;
    auto& st_off = T.st_off;
    auto& en_off = T.en_off;
    auto& st_rel = T.st_rel;
    auto& en_rel = T.en_rel;
    auto& ev_tag = T.ev_tag;
    auto& d_sx = T.d_sx;
    auto& d_sy = T.d_sy;
    auto& d_has_sx = T.d_has_sx;
    auto& d_has_sy = T.d_has_sy;
                        // 6.547：MoveTrack 的 "scale" 在谱面里几乎都写成数组（`"scale": [500, 500]`），
                        //   上面 "scale" 键走的是数组分支，只填装饰用的 d_sx/d_sy，pscale 仍是默认 100、
                        //   phas_scale 仍是 0 ⇒ has_scale=0，5 倍放大整条丢掉（真值 tiles.csv 里
                        //   1483 号砖 t=200 时 scalex=3.642，正是这条 InCubic 的 500% 途中值）。
                        //   原版口径 SRC: ffxMoveFloorPlus.cs:204 `targetScaleV2 = (Vector2)evnt["scale"]/100f`。
                        double mv_scale = pscale;
                        uint8_t mv_has_scale = phas_scale;
                        double mv_scale_y = pscale;
                        uint8_t mv_has_scale_y = phas_scale;
                        if (!mv_has_scale && (d_has_sx || d_has_sy)) {
                            if (d_has_sx) { mv_scale = d_sx; mv_has_scale = 1; }
                            if (d_has_sy) { mv_scale_y = d_sy; mv_has_scale_y = 1; }
                        }
                        raw_moves.push_back({floor, dur_val, ao_val, st_off, en_off, st_rel, en_rel, px, py, prot, mv_scale, popac, phas_x, phas_y, phas_rot, mv_has_scale, phas_opac, mgap_len < 0 ? 0 : mgap_len, cam_ease == EaseType::Unset ? EaseType::Linear : cam_ease, ev_tag, mv_scale_y, mv_has_scale_y});

}

}  // namespace ho::events
