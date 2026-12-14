#pragma once

#include "chart.h"

struct CameraState {
    double world_x = 0.0;
    double world_y = 0.0;
    double rot_deg = 0.0;
    double zoom = 100.0;
};

class CameraController {
public:
    void init(const Chart& chart);
    void reset(const Chart& chart);
    void set_hold_offset(double hx, double hy) { hold_off_x_ = hx; hold_off_y_ = hy; }
    void update(const Chart& chart, int64_t t_ns, double dt_sec, double player_x, double player_y, double cur_bpm, int cur_tile = -1);

    CameraState state() const { return current_; }
    void adjust_user_zoom(double factor);
    void reset_user_zoom() { user_zoom_ = 1.0; }
    double user_zoom() const { return user_zoom_; }
    void toggle_locked_follow() { locked_follow_ = !locked_follow_; }
    bool locked_follow() const { return locked_follow_; }

    // 自由视角：脱离谱面自动运镜，手动平移 / 旋转（缩放仍走 user_zoom）
    void toggle_free_cam();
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
    CamRelativeTo base_rel_ = CamRelativeTo::Player;
    double base_anchor_x_ = 0.0;
    double base_anchor_y_ = 0.0;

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
    double base_zoom_ = 100.0;
    double base_bpm_ = 100.0;

    PropTween pos_tween_{};   // 横向平移（原版 moveXTween）
    PropTween pos_ty_{};      // 纵向平移（原版 moveYTween）—— 两轴必须独立，见 ffxCameraPlus.cs:105-115
    PropTween rot_tween_{};
    PropTween zoom_tween_{};

    size_t next_ev_idx_ = 0;
    int64_t last_t_ns_ = -1;
};
