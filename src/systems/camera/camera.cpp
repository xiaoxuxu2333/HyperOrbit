// systems/camera/camera.cpp — 每帧相机解算：跟拍/事件偏移/缩放，产出 feed 给渲染端的矩阵。
#include "systems/camera/camera.h"

#include "config.h"
#include "systems/post/vfx.h"
#include "systems/time/time.h"
#include <climits>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace {
constexpr double PI = 3.14159265358979323846;
// 1 砖 = 1.5 世界单位（scrController.cs:379 tileSize = baseFloorDimensions.x*2，Long 默认）
[[maybe_unused]] constexpr double kTileUnits = 1.5;
}

void CameraController::init(const Chart& chart) {
    user_zoom_ = 1.0;
    fit_all_ = false;
    fit_logged_ = false;
    reset(chart);
}

void CameraController::reset(const Chart& chart) {
    base_rel_ = (chart.settings.cam_relative_to == CamRelativeTo::Unset)
        ? CamRelativeTo::Player
        : chart.settings.cam_relative_to;
    last_used_rel_ = base_rel_;

    follow_x_ = chart.tiles.empty() ? 0.0 : chart.tiles[0].x;
    follow_y_ = chart.tiles.empty() ? 0.0 : chart.tiles[0].y;
    if (base_rel_ == CamRelativeTo::Tile) {
        last_tile_cam_floor_ = 0;
        base_anchor_x_ = last_ev_rel_x_ = follow_x_;
        base_anchor_y_ = last_ev_rel_y_ = follow_y_;
    } else {
        last_tile_cam_floor_ = -1;
        base_anchor_x_ = last_ev_rel_x_ = 0.0;
        base_anchor_y_ = last_ev_rel_y_ = 0.0;
    }

    // SRC: scnGame.cs:1090 `ffxCameraPlus2.targetPos = levelData.camPosition * ADOBase.controller.tileSize`
    //   ⇒ 原版 position 是**砖**为单位；我方相机内部世界坐标已经是「1 单位 = 1 砖」
    //   （chart.tiles[i].x = i，kUnitScale=1.5 只在渲染期换算），所以直接取原值、**不能再乘 tileSize**。
    //   2026-12-20 对拍实证：乘 1.5 后 position=[8,0] 的相机跑到 tile 12（终点门当中心），
    //   不乘才与原版同刻对齐（原版 8 砖 = 12 Unity 世界单位 = 我方 8 内部单位）。
    offset_x_ = chart.settings.cam_pos_x;
    offset_y_ = chart.settings.cam_pos_y;

    current_.rot_deg = chart.settings.cam_rot;
    base_zoom_ = std::isfinite(chart.settings.cam_zoom) ? chart.settings.cam_zoom : 100.0;
    current_.zoom = base_zoom_;
    current_.cam_disabled = (std::abs(current_.zoom) <= 1e-6);
    current_.world_x = (base_rel_ == CamRelativeTo::Player ? follow_x_ : base_anchor_x_) + offset_x_;
    current_.world_y = (base_rel_ == CamRelativeTo::Player ? follow_y_ : base_anchor_y_) + offset_y_;
    prev_state_ = current_;

    pos_tween_ = {};
    pos_ty_ = {};
    rot_tween_ = {};
    zoom_tween_ = {};
    follow_from_x_ = follow_to_x_ = follow_x_;
    follow_from_y_ = follow_to_y_ = follow_y_;
    hold_off_x_ = 0.0;
    hold_off_y_ = 0.0;
    follow_timer_ = 0.0;
    follow_tile_ = -1;
    follow_inited_ = false;
    pulse_mul_ = 1.0;
    pulse_timer_ = 0.0;
    pulse_dur_ = 1.0;
    pulse_mag_ = 0.1;
    pulse_on_ = false;
    next_ev_idx_ = 0;
    last_t_ns_ = LLONG_MIN;
}

void CameraController::adjust_user_zoom(double factor) {
    if (!std::isfinite(factor) || factor <= 0.0) return;
    double z = user_zoom_ * factor;
    if (!std::isfinite(z) || z <= 0.0) z = 1.0;
    // 双向放开到数值护栏（1e-4 ~ 1e4），不再有 0.02/20 的功能上限
    user_zoom_ = std::clamp(z, kUserZoomMin, kUserZoomMax);
    // 手动滚轮 / ↑↓ / HYPERORBIT_ZOOM 接管构图，退出整谱俯视
    fit_all_ = false;
}

void CameraController::toggle_fit_all() {
    fit_all_ = !fit_all_;
    fit_logged_ = false;
    if (fit_all_) {
        user_zoom_ = 1.0;   // 由 apply_fit 按 bbox 反解
    } else {
        // 退出俯视：和自由视角同口径，下一帧从 0 重放相机事件回到谱面运镜
        last_t_ns_ = LLONG_MIN;
    }
}

void CameraController::apply_fit(const Chart& chart) {
    const double minx = static_cast<double>(chart.bbox_minx);
    const double maxx = static_cast<double>(chart.bbox_maxx);
    const double miny = static_cast<double>(chart.bbox_miny);
    const double maxy = static_cast<double>(chart.bbox_maxy);
    double half_w = 0.5 * (maxx - minx);
    double half_h = 0.5 * (maxy - miny);
    if (!(half_w > 0.0)) half_w = 1.0;
    if (!(half_h > 0.0)) half_h = 1.0;
    constexpr double kMargin = 1.08;   // 四周留 8%，砖边（含发光外扩）不被切
    const double asp = (std::isfinite(aspect_) && aspect_ > 0.05) ? aspect_ : (16.0 / 9.0);
    // 视口半高（世界单位）= ortho * eff/100；要同时装下 bbox 的高、以及宽（宽按 aspect 折算成半高）
    const double need_half_h = std::max(half_h, half_w / asp) * kMargin;
    const double eff_needed = std::max(1e-6, 100.0 * need_half_h / std::max(1e-6, ortho_c_for_chart(chart)));
    current_.world_x = 0.5 * (minx + maxx);
    current_.world_y = 0.5 * (miny + maxy);
    current_.rot_deg = 0.0;
    current_.zoom = base_zoom_;
    user_zoom_ = std::clamp(base_zoom_ / eff_needed, kUserZoomMin, kUserZoomMax);
    if (!fit_logged_) {
        fit_logged_ = true;
        std::fprintf(stderr, "[Fit] bbox x[%.2f,%.2f] y[%.2f,%.2f] aspect=%.4f -> eff=%.1f user_zoom=%.6g (half_h=%.1f)\n",
                     minx, maxx, miny, maxy, asp, base_zoom_ / user_zoom_, user_zoom_, need_half_h);
    }
}

void CameraController::set_free_cam(bool on) {
    if (free_cam_ == on) return;
    free_cam_ = on;
    if (!free_cam_) {
        // 退出自由视角：强制让下一帧从 0 重放相机事件，回到谱面正确的运镜
        last_t_ns_ = LLONG_MIN;
    }
}

void CameraController::toggle_free_cam() {
    set_free_cam(!free_cam_);
}

void CameraController::free_pan(double right, double up) {
    const double r = current_.rot_deg * (PI / 180.0);
    const double cs = std::cos(r);
    const double sn = std::sin(r);
    current_.world_x += right * cs + up * sn;
    current_.world_y += -right * sn + up * cs;
}

void CameraController::free_rotate(double ddeg) {
    current_.rot_deg += ddeg;
    if (current_.rot_deg > 180.0) current_.rot_deg -= 360.0;
    if (current_.rot_deg < -180.0) current_.rot_deg += 360.0;
}

void CameraController::update(const Chart& chart, int64_t t_ns, double dt_sec, double player_x, double player_y, double cur_bpm, int cur_tile) {
    prev_state_ = state();
    if (fit_all_) {   // 整谱俯视：构图完全由 bbox + 窗口宽高比决定，不接受谱面运镜
        apply_fit(chart);
        last_t_ns_ = t_ns;
        return;
    }
    if (free_cam_) {  // 自由视角下不接受谱面运镜，位置完全由用户控制
        last_t_ns_ = t_ns;
        return;
    }
    // If user sought backwards or jumped forward across a large span (--start / --checkpoint / seek)
    const bool backward = (t_ns < last_t_ns_);
    const bool forward_jump = (last_t_ns_ == LLONG_MIN && t_ns > 100000000LL) ||
                              (last_t_ns_ != LLONG_MIN && (t_ns - last_t_ns_) > 500000000LL);
    const bool replaying = backward || forward_jump;
    if (backward) {
        double saved_uz = user_zoom_;
        bool saved_lock = locked_follow_;
        reset(chart);
        user_zoom_ = saved_uz;
        locked_follow_ = saved_lock;
    }
    if (replaying) {
        follow_x_ = player_x - hold_off_x_;
        follow_y_ = player_y - hold_off_y_;
        follow_from_x_ = follow_to_x_ = follow_x_;
        follow_from_y_ = follow_to_y_ = follow_y_;
        follow_timer_ = 0.0;
        follow_tile_ = cur_tile;
        follow_inited_ = true;
    }
    last_t_ns_ = t_ns;

    // BPM-scaled smooth follow for Player anchor (or zero-lag locked follow)
    if (locked_follow_) {
        follow_x_ = player_x;
        follow_y_ = player_y;
        follow_from_x_ = follow_to_x_ = follow_x_;
        follow_from_y_ = follow_to_y_ = follow_y_;
        follow_timer_ = 0.0;
        follow_tile_ = cur_tile;
        follow_inited_ = true;
    } else if (EngineConfig::get().camexp) {
        // 旧路径（指数平滑）—— 仅供 A/B，默认不走
        double speed = std::max(8.5, (std::abs(cur_bpm) / 60.0) * 3.0);
        double alpha = (dt_sec > 0.0 && dt_sec < 0.25) ? (1.0 - std::exp(-speed * dt_sec)) : 1.0;
        follow_x_ += (player_x - follow_x_) * alpha;
        follow_y_ += (player_y - follow_y_) * alpha;

        double max_lag = 1.5 * std::max(1.0, current_.zoom / 100.0);
        double dx = player_x - follow_x_;
        double dy = player_y - follow_y_;
        double dist = std::hypot(dx, dy);
        if (dist > max_lag) {
            double s = (dist - max_lag) / dist;
            follow_x_ += dx * s;
            follow_y_ += dy * s;
        }
    } else {
        // SRC: scrCamera.cs:628-666（UpdateFollowCam）—— 每次命中/换砖：from=当前相机、to=行星位置、timer=0
        // SRC: scrCamera.cs:339-377（Update）—— cam = Lerp(from, to+offset, timer/(camspeed/num5))
        if (!follow_inited_) {
            // 正常开局首帧直接对齐，不触发伪 Pulse（原版 Pulse 仅由 scrPlayer.Hit 落砖触发）
            follow_x_ = player_x - hold_off_x_;
            follow_y_ = player_y - hold_off_y_;
            follow_from_x_ = follow_to_x_ = follow_x_;
            follow_from_y_ = follow_to_y_ = follow_y_;
            follow_timer_ = 0.0;
            follow_tile_ = cur_tile;
            follow_inited_ = true;
        } else if (cur_tile != follow_tile_) {
            follow_tile_ = cur_tile;
            if (base_rel_ == CamRelativeTo::Player) {
                follow_from_x_ = follow_x_;
                follow_from_y_ = follow_y_;
                follow_to_x_ = player_x - hold_off_x_;
                follow_to_y_ = player_y - hold_off_y_;
                follow_timer_ = 0.0;
            }
            // SRC: scrCamera.cs:446-464 Pulse()：每次落砖重置 1 s 的 size 回弹。
            if (chart.settings.cam_pulse_on_floor && !replaying) {
                pulse_on_ = true;
                pulse_timer_ = 0.0;
                pulse_dur_ = 1.0;
                pulse_mag_ = chart.settings.cam_pulse_mag;
            }
        }
        if (base_rel_ == CamRelativeTo::Player) {
            if (dt_sec > 0.0 && dt_sec < 0.25) follow_timer_ += dt_sec;
            // SRC: scrCamera.cs:371-374 camspeed = (60/bpm)*2（两拍）；6.640 起统一走 beat_s()
            const double beat = ho::time::beat_s(cur_bpm, ho::time::pitch_mul(chart.settings.song_pitch));
            const double camspeed = beat * 2.0;
            const double tgt_x = follow_to_x_ + hold_off_x_;
            const double tgt_y = follow_to_y_ + hold_off_y_;
            const double num5 = 1.0;   // scrCamera.cs:371-374: customLevel has followMovingPlatforms=false => num5=1f
            const double u = std::clamp(follow_timer_ / (camspeed / num5), 0.0, 1.0);
            follow_x_ = follow_from_x_ + (tgt_x - follow_from_x_) * u;
            follow_y_ = follow_from_y_ + (tgt_y - follow_from_y_) * u;
        }
    }

    // Trigger any camera events whose start time <= t_ns
    const auto& evs = chart.camera_events;
    // 6.655：原版是「事件帧之后那一帧 Update 才建 DOTween」⇒ 延迟整整一帧，不是固定 16.67 ms
    const int64_t kActionLatencyNs =
        (std::isfinite(dt_sec) && dt_sec > 1e-6 && dt_sec < 0.25)
            ? static_cast<int64_t>(std::llround(dt_sec * 1e9))
            : 16666667LL;
    while (next_ev_idx_ < evs.size() && evs[next_ev_idx_].t_ns + kActionLatencyNs <= t_ns) {
        const CameraEvent& ev = evs[next_ev_idx_++];
        const int64_t t0_ns = ev.t_ns + kActionLatencyNs;
        const int64_t eval_t_ns = replaying ? t0_ns : t_ns;
        eval_all_tweens(t0_ns);
        apply_camera_event(chart, ev, t0_ns, eval_t_ns, replaying, player_x, player_y);
    }
    if (replaying && base_rel_ == CamRelativeTo::Player) {
        follow_x_ = player_x;
        follow_y_ = player_y;
        follow_from_x_ = follow_to_x_ = follow_x_;
        follow_from_y_ = follow_to_y_ = follow_y_;
        follow_timer_ = 0.0;
    }

    eval_all_tweens(t_ns);

    double ax = (base_rel_ == CamRelativeTo::Player) ? follow_x_ : base_anchor_x_;
    double ay = (base_rel_ == CamRelativeTo::Player) ? follow_y_ : base_anchor_y_;
    current_.world_x = ax + offset_x_;
    current_.world_y = ay + offset_y_;
    current_.cam_disabled = (std::abs(current_.zoom) <= 1e-6);

    // SRC: scrCamera.cs:405-421 UpdateSize：num = Lerp(5-mag, 5, pulsetimer/1)；
    //   orthographicSize = num * userSizeMultiplier * zoomSize。我方在 state() 里乘 pulse_mul_。
    if (pulse_on_ && dt_sec > 0.0 && dt_sec < 0.25) pulse_timer_ += dt_sec;
    const double pulse_u = std::clamp(pulse_timer_ / pulse_dur_, 0.0, 1.0);
    const double pulse_size = (5.0 - pulse_mag_) + pulse_mag_ * pulse_u;
    pulse_mul_ = pulse_on_ ? (pulse_size / 5.0) : 1.0;
    if (pulse_u >= 1.0) pulse_on_ = false;

    static const bool camdbg = EngineConfig::get().camdbg;
    if (camdbg) {
        std::fprintf(stderr,
                     "[Cam] t=%.3f player=(%.3f,%.3f) follow=(%.3f,%.3f) anchor=(%.3f,%.3f) "
                     "off=(%.3f,%.3f) cam=(%.3f,%.3f) zoom=%.1f rel=%d locked=%d "
                     "from=(%.3f,%.3f) to=(%.3f,%.3f) timer=%.4f\n",
                     t_ns / 1e9, player_x, player_y, follow_x_, follow_y_, base_anchor_x_, base_anchor_y_,
                     offset_x_, offset_y_, current_.world_x, current_.world_y, current_.zoom * pulse_mul_,
                     static_cast<int>(base_rel_), locked_follow_ ? 1 : 0,
                     follow_from_x_, follow_from_y_, follow_to_x_, follow_to_y_, follow_timer_);
    }
}

void CameraController::eval_all_tweens(int64_t at_ns) {
    auto eval_tween = [&](PropTween& tw, double& a, double* b = nullptr) {
        if (!tw.active) return;
        if (at_ns >= tw.end_ns) {
            a = tw.to_a;
            if (b) *b = tw.to_b;
            tw.active = false;
            return;
        }
        double u = static_cast<double>(at_ns - tw.start_ns) / static_cast<double>(tw.end_ns - tw.start_ns);
        if (u < 0.0) u = 0.0;
        if (u > 1.0) u = 1.0;
        double k = eval_ease(tw.ease, u);
        a = tw.from_a + (tw.to_a - tw.from_a) * k;
        if (b) *b = tw.from_b + (tw.to_b - tw.from_b) * k;
    };

    eval_tween(pos_tween_, offset_x_);
    eval_tween(pos_ty_, offset_y_);
    eval_tween(rot_tween_, current_.rot_deg);
    eval_tween(zoom_tween_, current_.zoom);
}

void CameraController::trigger_event(const Chart& chart, const CameraEvent& ev, int64_t t_ns,
                                     double player_x, double player_y) {
    eval_all_tweens(t_ns);
    apply_camera_event(chart, ev, t_ns, t_ns, false, player_x, player_y);
    eval_all_tweens(t_ns);
    double ax = (base_rel_ == CamRelativeTo::Player) ? follow_x_ : base_anchor_x_;
    double ay = (base_rel_ == CamRelativeTo::Player) ? follow_y_ : base_anchor_y_;
    current_.world_x = ax + offset_x_;
    current_.world_y = ay + offset_y_;
    current_.cam_disabled = (std::abs(current_.zoom) <= 1e-6);
}

void CameraController::apply_camera_event(const Chart& chart, const CameraEvent& ev, int64_t t0_ns,
                                          int64_t eval_t_ns, bool replaying,
                                          double player_x, double player_y) {
    auto is_last_pos = [](CamRelativeTo r) {
        return r == CamRelativeTo::LastPosition || r == CamRelativeTo::LastPositionNoRotation;
    };
    bool mov_used = (ev.relative_to != CamRelativeTo::Unset);
    const bool pos_used = (ev.has_pos & 7) != 0;
    const bool has_x = (ev.has_pos & 1) != 0;
    const bool has_y = (ev.has_pos & 2) != 0;
    // SRC: ffxCameraPlus.cs:96-100 —— 同类型同砖且缺轴时取消 movementTypeUsed，避免把缺轴置 0
    if (mov_used && (ev.relative_to != CamRelativeTo::Tile || ev.floor == last_tile_cam_floor_) &&
        pos_used && (!has_x || !has_y) && ev.relative_to == last_used_rel_ &&
        ev.relative_to != CamRelativeTo::Global && !is_last_pos(ev.relative_to)) {
        mov_used = false;
    }
    const bool legacy_rel = chart.settings.legacy_cam_relative_to && !mov_used;
    const CamRelativeTo rel = legacy_rel ? CamRelativeTo::LastPosition
                                         : (mov_used ? ev.relative_to : last_used_rel_);
    EaseType ease = (ev.ease == EaseType::Unset) ? EaseType::Linear : ev.ease;
    const int64_t dur_ns = std::max<int64_t>(0, ev.duration_ns);
    const int64_t end_t_ns = t0_ns + dur_ns;

    auto player_anchor_at_ev = [&]() -> std::pair<double, double> {
        if (!replaying || chart.tiles.empty()) return {player_x, player_y};
        size_t fl = static_cast<size_t>(std::clamp<int32_t>(ev.floor, 0, static_cast<int32_t>(chart.tiles.size() - 1)));
        double px = chart.tiles[fl].x;
        double py = chart.tiles[fl].y;
        if (chart.tiles[fl].stick_to_floor) {
            const TileMoveEval fm = eval_tile_move_at(chart, static_cast<int32_t>(fl), eval_t_ns);
            px += fm.dx;
            py += fm.dy;
        }
        return {px, py};
    };

    auto rebase_anchor = [&](CamRelativeTo r, double old_ax, double old_ay, double new_ax, double new_ay) {
        const double dx_a = old_ax - new_ax;
        const double dy_a = old_ay - new_ay;
        offset_x_ += dx_a;
        offset_y_ += dy_a;
        if (pos_tween_.active) { pos_tween_.from_a += dx_a; pos_tween_.to_a += dx_a; }
        if (pos_ty_.active)    { pos_ty_.from_a    += dy_a; pos_ty_.to_a    += dy_a; }
        base_rel_ = r;
        base_anchor_x_ = (r == CamRelativeTo::Player) ? 0.0 : new_ax;
        base_anchor_y_ = (r == CamRelativeTo::Player) ? 0.0 : new_ay;
    };

    if (pos_used || mov_used) {
        // SRC: ffxCameraPlus.cs:105-115 —— 只 Kill「本事件给了值」或切换了 relativeTo 的轴 tween（Kill(complete:true)）
        if ((has_x || mov_used) && pos_tween_.active) {
            offset_x_ = pos_tween_.to_a;
            pos_tween_.active = false;
        }
        if ((has_y || mov_used) && pos_ty_.active) {
            offset_y_ = pos_ty_.to_a;
            pos_ty_.active = false;
        }

        // SRC: ffxCameraPlus.cs:138-208 —— vector2 = positionUsed ? vector : (lastEventRelativePosition - camParent.position)
        const double cp_x = (base_rel_ == CamRelativeTo::Player) ? offset_x_ : (base_anchor_x_ + offset_x_);
        const double cp_y = (base_rel_ == CamRelativeTo::Player) ? offset_y_ : (base_anchor_y_ + offset_y_);
        const double vec2_x = pos_used ? (has_x ? ev.pos_x : 0.0) : (last_ev_rel_x_ - cp_x);
        const double vec2_y = pos_used ? (has_y ? ev.pos_y : 0.0) : (last_ev_rel_y_ - cp_y);

        const bool last_pos_following = (legacy_rel || is_last_pos(rel)) && base_rel_ == CamRelativeTo::Player;
        double target_x = 0.0;
        double target_y = 0.0;
        double ax = 0.0, ay = 0.0;

        if (legacy_rel || is_last_pos(rel)) {
            if (last_pos_following) {
                target_x = (pos_used && has_x ? ev.pos_x : 0.0) + offset_x_;
                target_y = (pos_used && has_y ? ev.pos_y : 0.0) + offset_y_;
            } else {
                rebase_anchor(rel, base_anchor_x_, base_anchor_y_, cp_x, cp_y);
                ax = cp_x;
                ay = cp_y;
                target_x = (pos_used && has_x) ? ev.pos_x : 0.0;
                target_y = (pos_used && has_y) ? ev.pos_y : 0.0;
            }
        } else if (rel == CamRelativeTo::Player) {
            if (base_rel_ != CamRelativeTo::Player) {
                const auto [p_ax, p_ay] = player_anchor_at_ev();
                const double old_ax = base_anchor_x_;
                const double old_ay = base_anchor_y_;
                follow_x_ = p_ax - (replaying ? 0.0 : hold_off_x_);
                follow_y_ = p_ay - (replaying ? 0.0 : hold_off_y_);
                follow_from_x_ = follow_to_x_ = follow_x_;
                follow_from_y_ = follow_to_y_ = follow_y_;
                follow_timer_ = 0.0;
                rebase_anchor(CamRelativeTo::Player, old_ax, old_ay, p_ax, p_ay);
            }
            target_x = vec2_x;
            target_y = vec2_y;
        } else if (rel == CamRelativeTo::Tile) {
            double fl_x = 0.0, fl_y = 0.0;
            if (!chart.tiles.empty()) {
                size_t fl = static_cast<size_t>(std::clamp<int32_t>(ev.floor, 0, static_cast<int32_t>(chart.tiles.size() - 1)));
                fl_x = chart.tiles[fl].x;
                fl_y = chart.tiles[fl].y;
            }
            const auto [pa_x, pa_y] = replaying ? player_anchor_at_ev() : std::pair<double, double>{follow_x_, follow_y_};
            const double old_ax = (base_rel_ == CamRelativeTo::Player) ? pa_x : base_anchor_x_;
            const double old_ay = (base_rel_ == CamRelativeTo::Player) ? pa_y : base_anchor_y_;
            last_ev_rel_x_ = fl_x;
            last_ev_rel_y_ = fl_y;
            last_tile_cam_floor_ = ev.floor;
            rebase_anchor(CamRelativeTo::Tile, old_ax, old_ay, fl_x, fl_y);
            ax = fl_x;
            ay = fl_y;
            target_x = vec2_x;
            target_y = vec2_y;
        } else { // CamRelativeTo::Global
            const auto [pa_x, pa_y] = replaying ? player_anchor_at_ev() : std::pair<double, double>{follow_x_, follow_y_};
            const double old_ax = (base_rel_ == CamRelativeTo::Player) ? pa_x : base_anchor_x_;
            const double old_ay = (base_rel_ == CamRelativeTo::Player) ? pa_y : base_anchor_y_;
            last_ev_rel_x_ = 0.0;
            last_ev_rel_y_ = 0.0;
            rebase_anchor(CamRelativeTo::Global, old_ax, old_ay, 0.0, 0.0);
            target_x = vec2_x;
            target_y = vec2_y;
        }

        if (has_x || mov_used) {
            if (dur_ns <= 0) {
                offset_x_ = target_x;
                pos_tween_.active = false;
            } else {
                pos_tween_.active = true;
                pos_tween_.start_ns = t0_ns;
                pos_tween_.end_ns = end_t_ns;
                pos_tween_.ease = ease;
                pos_tween_.rel = rel;
                pos_tween_.anchor_x = ax;
                pos_tween_.anchor_y = ay;
                pos_tween_.from_a = offset_x_;
                pos_tween_.to_a = target_x;
            }
        }
        if (has_y || mov_used) {
            if (dur_ns <= 0) {
                offset_y_ = target_y;
                pos_ty_.active = false;
            } else {
                pos_ty_.active = true;
                pos_ty_.start_ns = t0_ns;
                pos_ty_.end_ns = end_t_ns;
                pos_ty_.ease = ease;
                pos_ty_.rel = rel;
                pos_ty_.anchor_x = ax;
                pos_ty_.anchor_y = ay;
                pos_ty_.from_a = offset_y_;
                pos_ty_.to_a = target_y;
            }
        }
    }
    if (mov_used) last_used_rel_ = ev.relative_to;

    if (ev.has_rot || (mov_used && is_last_pos(ev.relative_to))) {
        static const bool rotdbg = EngineConfig::get().rotdbg;
        static const double rdbg_lo = [] { const char* s = std::getenv("HYPERORBIT_ROTDBG_LO"); return s ? std::atof(s) : 80.0; }();
        static const double rdbg_hi = [] { const char* s = std::getenv("HYPERORBIT_ROTDBG_HI"); return s ? std::atof(s) : 87.0; }();
        if (rotdbg && ev.t_ns >= static_cast<int64_t>(rdbg_lo * 1e9) && ev.t_ns <= static_cast<int64_t>(rdbg_hi * 1e9)) {
            std::fprintf(stderr, "[CamFire] t=%.4f floor=%d dur=%.4f ease=%d from=%.2f to=%.2f\n",
                         ev.t_ns / 1e9, ev.floor, ev.duration_ns / 1e9, static_cast<int>(ease),
                         current_.rot_deg, ev.rot);
        }
        if (rot_tween_.active) {
            current_.rot_deg = rot_tween_.to_a;
            rot_tween_.active = false;
        }
        const double base_rot = (!legacy_rel && rel == CamRelativeTo::LastPosition) ? current_.rot_deg : 0.0;
        const double rot_to = base_rot + (ev.has_rot ? ev.rot : 0.0);
        if (dur_ns <= 0) {
            current_.rot_deg = rot_to;
            rot_tween_.active = false;
        } else {
            rot_tween_.active = true;
            rot_tween_.start_ns = t0_ns;
            rot_tween_.end_ns = end_t_ns;
            rot_tween_.ease = ease;
            rot_tween_.from_a = current_.rot_deg;
            rot_tween_.to_a = rot_to;
        }
    }

    if (ev.has_zoom) {
        if (zoom_tween_.active) {
            current_.zoom = zoom_tween_.to_a;
            zoom_tween_.active = false;
        }
        double z = std::isfinite(ev.zoom) ? ev.zoom : 100.0;
        {
            static const bool zdbg = EngineConfig::get().rotdbg;
            static const double zlo = [] { const char* s = std::getenv("HYPERORBIT_ROTDBG_LO"); return s ? std::atof(s) : 80.0; }();
            static const double zhi = [] { const char* s = std::getenv("HYPERORBIT_ROTDBG_HI"); return s ? std::atof(s) : 87.0; }();
            if (zdbg && ev.t_ns >= static_cast<int64_t>(zlo * 1e9) && ev.t_ns <= static_cast<int64_t>(zhi * 1e9)) {
                std::fprintf(stderr, "[CamZoom] t=%.4f floor=%d dur=%.4f ease=%d from=%.2f to=%.2f\n",
                             ev.t_ns / 1e9, ev.floor, ev.duration_ns / 1e9, static_cast<int>(ease),
                             current_.zoom, z);
            }
        }
        if (dur_ns <= 0) {
            current_.zoom = z;
            zoom_tween_.active = false;
        } else {
            zoom_tween_.active = true;
            zoom_tween_.start_ns = t0_ns;
            zoom_tween_.end_ns = end_t_ns;
            zoom_tween_.ease = ease;
            zoom_tween_.from_a = current_.zoom;
            zoom_tween_.to_a = z;
        }
    }
}
