// 移动摄像头（MoveCamera）
//
//   本 TU 现在只有 SetConditionalEvents 的 TFX_CAMERA 一次性版本（os_cam），
//   它把偏移按进度收敛到目标后累加进 cam_dx/cam_dy（cam_dx/cam_dy 每帧在 ev_one_shots 里清零）。
//   时间轴版本（ffxMoveCameraPlus）还在 src\camera.cpp，下一批搬进来。
#include "events.h"
#include "parse_temps.h"

#include "ev_common.h"

namespace ho::events {

void os_cam(EvCtx& c, const VfxState::OneShot& o, float prog) {
    // 6.732: TFX_CAMERA 已在 trigger_tag 中直接转入 VfxState::pending_cam_triggers
    // 并回流 CameraController::trigger_event；保留本函数仅作 T08 接口兼容兜底。
    (void)c;
    (void)o;
    (void)prog;
}

void store_move_camera(ParseTemps& T) {
    auto& raw_cams = T.raw_cams;
    auto& floor = T.floor;
    auto& dur_val = T.dur_val;
    auto& ao_val = T.ao_val;
    auto& cam_rel = T.cam_rel;
    auto& cam_min_vfx = T.cam_min_vfx;
    auto& cam_ease = T.cam_ease;
    auto& has_pos = T.has_pos;
    auto& has_rot = T.has_rot;
    auto& has_zoom = T.has_zoom;
    auto& cam_x = T.cam_x;
    auto& cam_y = T.cam_y;
    auto& cam_rot = T.cam_rot;
    auto& cam_zoom = T.cam_zoom;
    auto& ev_tag = T.ev_tag;
                        if (cam_min_vfx != 0) return;  // SRC: ffxCameraPlus.cs:71-78,286 Full VFX 下跳过 minVfxOnly
                        raw_cams.push_back({floor, cam_rel, cam_ease, has_pos, has_rot, has_zoom, cam_x, cam_y, cam_rot, cam_zoom, dur_val, ao_val, ev_tag});

}

}  // namespace ho::events
