// systems/camera/camera.h — 相机状态与解算接口。
#pragma once

#include <algorithm>
#include <climits>
#include <cmath>
#include <cstdlib>

#include "systems/track/chart.h"
#include "config.h"

// 用户缩放（滚轮 / ↑↓ / HYPERORBIT_ZOOM）的数值护栏。
// 这不是"一次最多拉多远"的功能上限，只防 float 有效位与退化矩阵：
//   1e-4 → eff_zoom≈1e6、屏幕半高≈3.3e4 世界单位，EX4096 这种百万砖级的谱一屏放得下还有余量；
//   1e4  → eff_zoom≈1e-2、半高≈3.3e-4 单位，已经到 float 抖动的边界（世界坐标 1e3 量级时 eps≈1e-4）。
// 再往两边推只会跨进双精度/退化区（砖边闪、z-fighting），不会多看见任何内容。
constexpr double kUserZoomMin = 1e-4;
constexpr double kUserZoomMax = 1e4;

// 投影半高基值（世界单位 @ eff_zoom=100）。两个真源互相差 1.82%，这里取"屏幕像素"那一口径：
//   · 相机参数值：scrCamera.cs:102 size=5、ADOBase tileSize=1.5 ⇒ 5/1.5 = 3.3333（1080p 下 162 px/砖）。
//     真值帧里 ortho/zoomSize 恒等于 5.0000（temp\supermix_nofx_truth\frames.csv，例 11.706/2.341）。
//   · 屏幕像素：同一帧里原版砖周期实测 **165 px @1080p / 110 px @720p**（6.497 背景图轮次的同帧实测，
//     两套独立录制一致），反推 1080/(2*165) = 3.2727 = 36/11。
//   ⇒ 原版这台机器的"参数 5.0"落到屏上是 165 px/砖，差 1.82%（相机读值与录制画面之间还有一层
//     未查明的缩放，成因未知）。像素对拍是验收口径，故默认取 36/11；这是既定选择，不是凑数。
//   HYPERORBIT_ORTHO 可覆盖：以 '5' 开头 = 源码直读 5.0，其它数值 = 直接取
//   （参数口径对照传 3.33333）。渲染与相机取景必须同一个值。
inline double ortho_c_base() {
    static const double v = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_ORTHO");
        if (s && *s && *s != '0') {
            if (*s == '5') return 5.0;
            return std::atof(s);
        }
        return 36.0 / 11.0;   // 3.272727... => 165 px/砖 @1080p（110 px/砖 @720p）
    }();
    return v;
}

inline double ortho_c_for_chart(const Chart& chart) {
    const double ts = (chart.settings.tile_size > 1e-4f)
                          ? static_cast<double>(chart.settings.tile_size)
                          : 1.5;
    return ortho_c_base() * (1.5 / ts);
}

// 跨实时主循环与离线导出共享的 SetFrameRate 节流门控：
//   - enabled=true && fps==0.0 表示永久定格（scrCamera.cs:610 1/0=+Inf）；
//   - 每次切换事件序号 / 动态触发代数 / seek_epoch / 首帧时立即刷新 1 帧再冻结。
struct FpsGate {
    int32_t last_event_idx = -2;
    uint32_t last_dyn_gen = 0;
    uint64_t last_seek_ep = static_cast<uint64_t>(-1);
    double last_render_sec = -1e18;
    uint32_t active_gen = 0;

    void reset() {
        last_event_idx = -2;
        last_dyn_gen = 0;
        last_seek_ep = static_cast<uint64_t>(-1);
        last_render_sec = -1e18;
        ++active_gen;
    }

    struct Out {
        bool active = false;
        double fps = 0.0;
        uint32_t gen = 0;
        bool skip_scene = false;
    };

    Out step(bool enabled, double fps, int32_t event_idx, uint32_t dyn_gen,
             uint64_t seek_ep, double clock_sec, bool first_frame) {
        if (!enabled) {
            last_event_idx = event_idx;
            last_dyn_gen = dyn_gen;
            last_seek_ep = seek_ep;
            return {false, 0.0, active_gen, false};
        }
        const bool switched = (event_idx != last_event_idx) || (dyn_gen != last_dyn_gen) ||
                              (seek_ep != last_seek_ep) || first_frame || (clock_sec < last_render_sec);
        if (switched) {
            last_event_idx = event_idx;
            last_dyn_gen = dyn_gen;
            last_seek_ep = seek_ep;
            last_render_sec = clock_sec;
            ++active_gen;
            return {true, fps, active_gen, false};
        }
        if (fps <= 0.0) {
            return {true, 0.0, active_gen, true};
        }
        if ((clock_sec - last_render_sec) < (1.0 / fps) - 1e-9) {
            return {true, fps, active_gen, true};
        }
        last_render_sec = clock_sec;
        return {true, fps, active_gen, false};
    }
};

// 相机缩放 × 用户缩放的唯一口径。
// 以前 renderer.cpp 两处（主投影 / Overview）+ main.cpp 自由视角拖动换算各写了一遍
// max(1.0, cam.zoom) / max(0.02, user_zoom)，等于把用户缩放封在 50× 拉远、1× 拉近。
// 现在统一走这里：cam.zoom 只做"防 0 / 防负"的数值护栏（谱面 zoom 恒 >1，实际不触发），
// 用户缩放按 kUserZoomMin/Max 夹。
inline double compute_eff_zoom(double cam_zoom, double user_zoom) {
    const double cz = (std::isfinite(cam_zoom) && cam_zoom > 1e-3) ? cam_zoom : 1e-3;
    double uz = (std::isfinite(user_zoom) && user_zoom > 0.0) ? user_zoom : 1.0;
    uz = std::clamp(uz, kUserZoomMin, kUserZoomMax);
    const double e = cz / uz;
    if (!std::isfinite(e) || e <= 0.0) return 1.0;
    // 6.413 诊断开关：HYPERORBIT_ZOOMK=k 把最终 eff_zoom 乘 k（默认 1 无影响）。
    //   用途：68s 实测原版 orthoSize=17.044、我方 281/20=14.07，视野窄 1.2146 倍，
    //   世界类装饰宽度比恰为 1.2146 ⇒ 用它单独验「视野差」能解释多少 MAE。
    static const double kZoomK = [] {
        const char* s = std::getenv("HYPERORBIT_ZOOMK");
        const double v = (s && *s) ? std::atof(s) : 1.0;
        return (std::isfinite(v) && v > 0.0) ? v : 1.0;
    }();
    return std::clamp(e, 1e-3, 1e8) * kZoomK;
}

struct CameraState {
    double world_x = 0.0;
    double world_y = 0.0;
    double rot_deg = 0.0;
    double zoom = 100.0;
    bool cam_disabled = false;
    bool cam_inverted = false;
};

class CameraController {
public:
    void init(const Chart& chart);
    void reset(const Chart& chart);
    void set_hold_offset(double hx, double hy) { hold_off_x_ = hx; hold_off_y_ = hy; }
    void update(const Chart& chart, int64_t t_ns, double dt_sec, double player_x, double player_y, double cur_bpm, int cur_tile = -1);
    void trigger_event(const Chart& chart, const CameraEvent& ev, int64_t t_ns, double player_x, double player_y);

    CameraState state() const {
        CameraState s = current_;
        // SRC: scrCamera.cs:405-421 orthographicSize = pulseSize * userSizeMultiplier * zoomSize。
        // 我方 current_.zoom 对应 zoomSize*100，pulse 是独立乘子（不写回 current_.zoom，避免累积）。
        if (std::abs(s.zoom) <= 1e-6) {
            s.cam_disabled = true;
            s.cam_inverted = false;
            s.zoom = 0.0;
        } else {
            s.cam_disabled = false;
            s.cam_inverted = (s.zoom < 0.0);
            s.zoom = std::abs(s.zoom) * pulse_mul_;
        }
        return s;
    }
    // CameraMotionBlur 的 prevViewProjMat 取的是**上一渲染帧**的相机。
    // 离线逐帧推时间时 update() 的上一帧状态就是 Unity 的上一帧。
    const CameraState& prev_state() const { return prev_state_; }
    void adjust_user_zoom(double factor);
    void reset_user_zoom() { user_zoom_ = 1.0; fit_all_ = false; }
    double user_zoom() const { return user_zoom_; }
    // 整谱俯视（Z）：构图切到谱面 bbox 中心 + 按当前窗口宽高比反解 user_zoom；
    // 再按一次回 1.0 并恢复跟随。aspect 由主循环每帧喂（snap/smoke/render 三条路径都要喂）。
    void toggle_fit_all();
    bool fit_all() const { return fit_all_; }
    void set_aspect(double a) { aspect_ = (std::isfinite(a) && a > 0.0) ? a : (16.0 / 9.0); }
    void toggle_locked_follow() { locked_follow_ = !locked_follow_; }
    bool locked_follow() const { return locked_follow_; }

    // 自由视角：脱离谱面自动运镜，手动平移 / 旋转（缩放仍走 user_zoom）
    void toggle_free_cam();
    void set_free_cam(bool on);
    bool free_cam() const { return free_cam_; }
    void free_pan(double right, double up);   // 以屏幕方向给世界位移
    void free_rotate(double ddeg);

private:
    struct PropTween {
        bool active = false;
        int64_t start_ns = 0;
        int64_t end_ns = 0;
        EaseType ease = EaseType::Linear;
        double from_a = 0.0, from_b = 0.0;
        double to_a = 0.0, to_b = 0.0;
        CamRelativeTo rel = CamRelativeTo::Player;
        double anchor_x = 0.0, anchor_y = 0.0;
    };

    CameraState current_{};
    CameraState prev_state_{};
    CamRelativeTo base_rel_ = CamRelativeTo::Player;
    CamRelativeTo last_used_rel_ = CamRelativeTo::Player;
    int32_t last_tile_cam_floor_ = -1;
    double base_anchor_x_ = 0.0;
    double base_anchor_y_ = 0.0;
    double last_ev_rel_x_ = 0.0;
    double last_ev_rel_y_ = 0.0;

    double follow_x_ = 0.0;
    double follow_y_ = 0.0;
    // 6.307 原版跟随模型（scrCamera.cs:628-666 UpdateFollowCam + 339-377 Update）：
    //   命中瞬间 from=当前相机、to=行星位置、timer=0，之后 cam=Lerp(from,to,timer/(camspeed/num5))，
    //   camspeed = 2 拍。实测证据：beat10s 13.90 原版相机 x=13.359（门世界 x=15、门在屏 1137px），
    //   我方恒 15.0（门在屏 959px），差 177 px —— 就是这套「2 拍滞后追帧」缺失。
    double follow_from_x_ = 0.0, follow_from_y_ = 0.0;
    double follow_to_x_ = 0.0, follow_to_y_ = 0.0;
    double hold_off_x_ = 0.0, hold_off_y_ = 0.0;
    double follow_timer_ = 0.0;
    int follow_tile_ = -1;
    bool follow_inited_ = false;
    double offset_x_ = 0.0;
    double offset_y_ = 0.0;
    double user_zoom_ = 1.0;
    bool locked_follow_ = false;
    bool free_cam_ = false;
    // scrCamera.Pulse()：落砖时 ortho size 5.0→5.0-pulsemagnitude→5.0（1 s）。只影响取景，
    // 不改 zoom 事件值；state() 输出时乘 pulse_mul_。
    double pulse_mul_ = 1.0;
    double pulse_timer_ = 0.0;
    double pulse_dur_ = 1.0;
    double pulse_mag_ = 0.1;
    bool pulse_on_ = false;
    // 整谱俯视：只要开着，update() 就不接受谱面运镜，每帧按 bbox + 宽高比重新取景
    bool fit_all_ = false;
    bool fit_logged_ = false;
    double aspect_ = 16.0 / 9.0;
    void apply_fit(const Chart& chart);
    double base_zoom_ = 100.0;

    PropTween pos_tween_{};   // 横向平移（原版 moveXTween）
    PropTween pos_ty_{};      // 纵向平移（原版 moveYTween）—— 两轴必须独立，见 ffxCameraPlus.cs:105-115
    PropTween rot_tween_{};
    PropTween zoom_tween_{};

    size_t next_ev_idx_ = 0;
    int64_t last_t_ns_ = LLONG_MIN;

    void apply_camera_event(const Chart& chart, const CameraEvent& ev, int64_t t0_ns,
                            int64_t eval_t_ns, bool replaying, double player_x, double player_y);
    void eval_all_tweens(int64_t at_ns);
};
