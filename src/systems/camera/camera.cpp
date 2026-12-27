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
    last_tile_cam_floor_ = -1;

    follow_x_ = chart.tiles.empty() ? 0.0 : chart.tiles[0].x;
    follow_y_ = chart.tiles.empty() ? 0.0 : chart.tiles[0].y;
    base_anchor_x_ = 0.0;
    base_anchor_y_ = 0.0;

    // SRC: scnGame.cs:1090 `ffxCameraPlus2.targetPos = levelData.camPosition * ADOBase.controller.tileSize`
    //   ⇒ 原版 position 是**砖**为单位；我方相机内部世界坐标已经是「1 单位 = 1 砖」
    //   （chart.tiles[i].x = i，kUnitScale=1.5 只在渲染期换算），所以直接取原值、**不能再乘 tileSize**。
    //   2026-12-20 对拍实证：乘 1.5 后 position=[8,0] 的相机跑到 tile 12（终点门当中心），
    //   不乘才与原版同刻对齐（原版 8 砖 = 12 Unity 世界单位 = 我方 8 内部单位）。
    offset_x_ = chart.settings.cam_pos_x;
    offset_y_ = chart.settings.cam_pos_y;

    current_.rot_deg = chart.settings.cam_rot;
    base_zoom_ = (chart.settings.cam_zoom > 1.0) ? chart.settings.cam_zoom : 100.0;
    current_.zoom = base_zoom_;
    current_.world_x = (base_rel_ == CamRelativeTo::Player ? follow_x_ : 0.0) + offset_x_;
    current_.world_y = (base_rel_ == CamRelativeTo::Player ? follow_y_ : 0.0) + offset_y_;
    prev_state_ = current_;

    pos_tween_ = {};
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
    const double eff_needed = std::max(1e-6, 100.0 * need_half_h / std::max(1e-6, ortho_c_base()));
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

void CameraController::toggle_free_cam() {
    free_cam_ = !free_cam_;
    if (!free_cam_) {
        // 退出自由视角：强制让下一帧从 0 重放相机事件，回到谱面正确的运镜
        last_t_ns_ = LLONG_MIN;
    }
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
    // If user sought backwards, replay events from 0 up to t_ns
    bool replaying = false;
    if (t_ns < last_t_ns_) {
        replaying = true;
        double saved_uz = user_zoom_;
        bool saved_lock = locked_follow_;
        reset(chart);
        user_zoom_ = saved_uz;
        locked_follow_ = saved_lock;
        follow_x_ = player_x;
        follow_y_ = player_y;
        follow_from_x_ = follow_to_x_ = follow_x_;
        follow_from_y_ = follow_to_y_ = follow_y_;
        follow_timer_ = 0.0;
        follow_inited_ = false;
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
        //   customLevel: camspeed = (60/bpm)*2（两拍）；num5 只在 |to-from|>5 时放大到 1.5。
        //   注意：这里是从「上一帧相机」起跑、2 拍内线性走完并停在 to，不是指数平滑；
        //   两者的稳态滞后完全不同（平滑 = v/speed，原版 = 最多 2 拍的位移量）。
        if (!follow_inited_ || cur_tile != follow_tile_) {
            follow_from_x_ = follow_x_;
            follow_from_y_ = follow_y_;
            follow_to_x_ = player_x - hold_off_x_;
            follow_to_y_ = player_y - hold_off_y_;
            follow_timer_ = 0.0;
            follow_tile_ = cur_tile;
            follow_inited_ = true;
            // SRC: scrCamera.cs:446-464 Pulse()：每次落砖（含第一次）重置 1 s 的 size 回弹。
            if (chart.settings.cam_pulse_on_floor) {
                pulse_on_ = true;
                pulse_timer_ = 0.0;
                pulse_dur_ = 1.0;
                pulse_mag_ = chart.settings.cam_pulse_mag;
            }
        }
        if (dt_sec > 0.0 && dt_sec < 0.25) follow_timer_ += dt_sec;
        // SRC: scrCamera.cs:371-374 camspeed = (60/bpm)*2（两拍）；旧写法自带
        //   max(0.01, pitch) 与 max(1.0, |bpm|*pitch) 两套私货守卫，6.640 起统一走 beat_s()
        //   （pitch 下限由 pitch_mul 给、bpm 除零由 beat_s 兜），与砖时轴同一个口径。
        const double beat = ho::time::beat_s(cur_bpm, ho::time::pitch_mul(chart.settings.song_pitch));
        const double camspeed = beat * 2.0;
        const double tgt_x = follow_to_x_ + hold_off_x_;
        const double tgt_y = follow_to_y_ + hold_off_y_;
        const double num5 = 1.0;   // scrCamera.cs:371-374: customLevel has followMovingPlatforms=false => num5=1f
        const double u = std::clamp(follow_timer_ / (camspeed / num5), 0.0, 1.0);
        follow_x_ = follow_from_x_ + (tgt_x - follow_from_x_) * u;
        follow_y_ = follow_from_y_ + (tgt_y - follow_from_y_) * u;
    }

    // Trigger any camera events whose start time <= t_ns
    const auto& evs = chart.camera_events;
    // 6.655：原版是「事件帧之后那一帧 Update 才建 DOTween」⇒ 延迟整整一帧，不是固定 16.67 ms
    //   （6.237 的 +17 ms 是 60 fps 网格下的实测值）。离线复现固定 60 Hz，dt=1/60 ⇒ 与旧常量逐位相同；
    //   实时播放按实际帧长走（144 Hz 就是 +6.9 ms），不再与帧率解耦。
    const int64_t kActionLatencyNs =
        (std::isfinite(dt_sec) && dt_sec > 1e-6 && dt_sec < 0.25)
            ? static_cast<int64_t>(std::llround(dt_sec * 1e9))
            : 16666667LL;
    while (next_ev_idx_ < evs.size() && evs[next_ev_idx_].t_ns + kActionLatencyNs <= t_ns) {
        const CameraEvent& ev = evs[next_ev_idx_++];
        auto is_last_pos = [](CamRelativeTo r) {
            return r == CamRelativeTo::LastPosition || r == CamRelativeTo::LastPositionNoRotation;
        };
        bool mov_used = (ev.relative_to != CamRelativeTo::Unset);
        const bool pos_used = (ev.has_pos != 0);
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
        int64_t end_ns = ev.t_ns + std::max<int64_t>(0, ev.duration_ns);
        // **6.237 实测：原版相机 tween 比谱面时刻晚一整帧（60 fps ⇒ 16.67 ms）才起跑。**
        //   证据（temp\o865_rot\rottrace.csv，86.48/86.72 两个 dur0+8 组）：
        //     谱面 floor4325 的 `dur0 zoom311` + `dur16 zoom366` 在 JSON 里 t=86.4631，
        //     而原版 ortho 直到 86.460 仍是 18.300(=366)，**86.480 才出现 311**，
        //     之后按同一 OutExpo 曲线回升（用 D=0.47s 反解起点：三段独立解出 86.480/86.478/86.482）。
        //     ⇒ 曲线形状（duration≈0.47 s）与我方完全一致，只是**整体平移 +17 ms**；
        //     17 ms ≈ 1 帧 @60fps —— 原版 MoveCamera 走 scrFloor onHit 的下一帧 Update 才建 DOTween。
        //   当前砖号不受影响（86.76 我方 tile=4346、原版 86.762 curFloor=4346），所以这不是全局时钟偏差，
        //   只作用在「动作生效」这一侧。
        const int64_t t0_ns = ev.t_ns + kActionLatencyNs;
        const int64_t end_t_ns = end_ns + kActionLatencyNs;
        const int64_t eval_t_ns = replaying ? t0_ns : t_ns;

        auto player_anchor_at_ev = [&]() -> std::pair<double, double> {
            if (!replaying || chart.tiles.empty()) return {follow_x_, follow_y_};
            size_t fl = static_cast<size_t>(std::clamp<int32_t>(ev.floor, 0, static_cast<int32_t>(chart.tiles.size() - 1)));
            const TileMoveEval fm = eval_tile_move_at(chart, static_cast<int32_t>(fl), eval_t_ns);
            return {chart.tiles[fl].x + fm.dx, chart.tiles[fl].y + fm.dy};
        };
        const auto [p_ax, p_ay] = player_anchor_at_ev();
        const double old_ax = (base_rel_ == CamRelativeTo::Player) ? p_ax : base_anchor_x_;
        const double old_ay = (base_rel_ == CamRelativeTo::Player) ? p_ay : base_anchor_y_;
        auto resolve_anchor = [&](CamRelativeTo r) -> std::pair<double, double> {
            if (r == CamRelativeTo::Player) return {p_ax, p_ay};
            if (r == CamRelativeTo::Tile) {
                size_t fl = static_cast<size_t>(std::clamp<int32_t>(ev.floor, 0, static_cast<int32_t>(chart.tiles.size() - 1)));
                const TileMoveEval fm = eval_tile_move_at(chart, static_cast<int32_t>(fl), eval_t_ns);
                return {chart.tiles[fl].x + fm.dx, chart.tiles[fl].y + fm.dy};
            }
            if (is_last_pos(r)) {
                return {old_ax + offset_x_, old_ay + offset_y_};
            }
            return {0.0, 0.0};
        };
        auto rebase_anchor = [&](CamRelativeTo r, double new_ax, double new_ay) {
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
            // SRC: ffxCameraPlus.cs:138-208（关键）：`LastPosition` 的坐标基准是 **camParent.position**。
            //   - followMode（Player 跟随）时 parent 被归零（`:159-161` 把 parent 减掉行星位置），
            //     所以 `LastPosition` 的 parent 就是 (0,0)，`finalPos = vector + (0,0)`；
            //     相机世界位置 = parent + 仍在跟随的 local ⇒ 等价于「Player 跟随 + vector 偏移」，
            //     **不会**把相机钉死在当时的世界坐标。
            //   - freeMode（Tile/Global）时 parent 才是「上一次相机世界坐标」，此时才是绝对叠加。
            const bool last_pos_following = is_last_pos(rel) && base_rel_ == CamRelativeTo::Player;
            double ax = 0.0, ay = 0.0;
            if (!last_pos_following) {
                auto a = resolve_anchor(rel);
                ax = a.first;
                ay = a.second;
                rebase_anchor(rel, ax, ay);
                if (rel == CamRelativeTo::Tile) last_tile_cam_floor_ = ev.floor;
            }

            if (has_x || mov_used) {
                double target_x = (has_x ? ev.pos_x : 0.0) + (last_pos_following ? offset_x_ : 0.0);
                if (end_ns <= ev.t_ns) {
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
                double target_y = (has_y ? ev.pos_y : 0.0) + (last_pos_following ? offset_y_ : 0.0);
                if (end_ns <= ev.t_ns) {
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
            // HYPERORBIT_ROTDBG=1：把真正触发的地面/时间/目标角打出来，用来和原版录屏拟合角同轴对比
            static const bool rotdbg = EngineConfig::get().rotdbg;
            static const double rdbg_lo = [] { const char* s = std::getenv("HYPERORBIT_ROTDBG_LO"); return s ? std::atof(s) : 80.0; }();
            static const double rdbg_hi = [] { const char* s = std::getenv("HYPERORBIT_ROTDBG_HI"); return s ? std::atof(s) : 87.0; }();
            if (rotdbg && ev.t_ns >= static_cast<int64_t>(rdbg_lo * 1e9) && ev.t_ns <= static_cast<int64_t>(rdbg_hi * 1e9)) {
                std::fprintf(stderr, "[CamFire] t=%.4f floor=%d dur=%.4f ease=%d from=%.2f to=%.2f\n",
                             ev.t_ns / 1e9, ev.floor, ev.duration_ns / 1e9, static_cast<int>(ease),
                             current_.rot_deg, ev.rot);
            }
            // SRC: ffxCameraPlus.cs:116-119 —— 新旋转事件到来时 `rotationTween?.Kill(complete: true)`
            if (rot_tween_.active) {
                current_.rot_deg = rot_tween_.to_a;
                rot_tween_.active = false;
            }
            // SRC: ffxCameraPlus.cs:116-120,189-195,230-235 —— `LastPosition` 加当前角；`LastPositionNoRotation` 取绝对角。
            //   legacyRelativeTo 分支（:140）根本进不到 :156-196 的 switch，`num` 恒 0 ⇒ legacy 下一律绝对角，
            //   所以这里用 !legacy_rel 排除它是**对齐**而不是漏项（6.655 复核）。
            const double base_rot = (!legacy_rel && rel == CamRelativeTo::LastPosition) ? current_.rot_deg : 0.0;
            const double rot_to = base_rot + (ev.has_rot ? ev.rot : 0.0);
            if (end_ns <= ev.t_ns) {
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
            // 同上：ffxCameraPlus.cs:120-123 `zoomTween?.Kill(complete: true)`
            if (zoom_tween_.active) {
                current_.zoom = zoom_tween_.to_a;
                zoom_tween_.active = false;
            }
            double z = std::max(1.0, ev.zoom);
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
            if (end_ns <= ev.t_ns) {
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

    auto eval_tween = [&](PropTween& tw, double& a, double* b = nullptr) {
        if (!tw.active) return;
        if (t_ns >= tw.end_ns) {
            a = tw.to_a;
            if (b) *b = tw.to_b;
            tw.active = false;
            return;
        }
        double u = static_cast<double>(t_ns - tw.start_ns) / static_cast<double>(tw.end_ns - tw.start_ns);
        if (u < 0.0) u = 0.0;   // 6.237：动作延迟一帧起跑 ⇒ 触发后、起跑前停在起点值
        if (u > 1.0) u = 1.0;
        double k = eval_ease(tw.ease, u);
        a = tw.from_a + (tw.to_a - tw.from_a) * k;
        if (b) *b = tw.from_b + (tw.to_b - tw.from_b) * k;
    };

    eval_tween(pos_tween_, offset_x_);
    eval_tween(pos_ty_, offset_y_);
    eval_tween(rot_tween_, current_.rot_deg);
    eval_tween(zoom_tween_, current_.zoom);

    // 6.xxx 2026-12-24 实证：**无 MoveCamera 的谱，zoom 就是谱面 theme zoom 常量，不随 BPM 变**。
    //   证据（temp\N_core_data\data_full\frames.csv，1917 砖全程 14740 帧）：
    //     ortho min=median=max=7.500、zoomSize min=median=max=1.500 —— 全程零变化。
    //   旧实现在 evs.empty() 时按 cur_bpm/base_bpm 做 log2 倍率（0.72~2.80），
    //   N 谱 theme zoom=150 被放大到 192（ortho 6.28 vs 真值 5.0 砖单位），
    //   同帧亮部覆盖只有真值 56%，画面整体偏窄。已删除该倍率。

    double ax = (base_rel_ == CamRelativeTo::Player) ? follow_x_ : base_anchor_x_;
    double ay = (base_rel_ == CamRelativeTo::Player) ? follow_y_ : base_anchor_y_;
    current_.world_x = ax + offset_x_;
    current_.world_y = ay + offset_y_;

    // SRC: scrCamera.cs:405-421 UpdateSize：num = Lerp(5-mag, 5, pulsetimer/1)；
    //   orthographicSize = num * userSizeMultiplier * zoomSize。我方在 state() 里乘 pulse_mul_。
    if (pulse_on_ && dt_sec > 0.0 && dt_sec < 0.25) pulse_timer_ += dt_sec;
    const double pulse_u = std::clamp(pulse_timer_ / pulse_dur_, 0.0, 1.0);
    const double pulse_size = (5.0 - pulse_mag_) + pulse_mag_ * pulse_u;
    // 我方 camera.zoom 是「越大视野越宽」，与原版 ortho size 同向；size 4.9 对应 zoom 98.0。
    // 6.468：pulse 未开启（pulseOnFloor=false，如 corners 谱）时必须留 1.0。
    //   原版是不调用 Pulse()，ortho size 直接 5×zoomSize（corners 实测 4.000 = 5×0.8）；
    //   旧代码不管开没开都按 timer=0 算成 (5-mag)/5 = 0.98 ⇒ 整帧多放大 2%，
    //   对拍时表现为「我方砖比原版厚 2%（ppu 206.63 vs 202.5）」。
    pulse_mul_ = pulse_on_ ? (pulse_size / 5.0) : 1.0;
    if (pulse_u >= 1.0) pulse_on_ = false;

    // HYPERORBIT_CAMDBG=1：把「相机 - 行星」拆开打出来，用来判断取景偏移是
    //   follow 平滑滞后，还是 MoveCamera 的 offset 残留/未清零。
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
