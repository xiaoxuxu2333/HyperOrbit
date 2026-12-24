// 移动摄像头（MoveCamera）
//
//   本 TU 现在只有 SetConditionalEvents 的 TFX_CAMERA 一次性版本（os_cam），
//   它把偏移按进度收敛到目标后累加进 cam_dx/cam_dy（cam_dx/cam_dy 每帧在 ev_one_shots 里清零）。
//   时间轴版本（ffxMoveCameraPlus）还在 src\camera.cpp，下一批搬进来。
#include "events.h"

#include "ev_common.h"

namespace ho::events {

void os_cam(EvCtx& c, const VfxState::OneShot& o, float prog) {
    if (o.i[0]) {
        c.out.cam_dx += (o.f[0] - c.out.cam_dx) * prog;
        c.out.cam_dy += (o.f[1] - c.out.cam_dy) * prog;
    }
}

}  // namespace ho::events
