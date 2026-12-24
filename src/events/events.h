#pragma once
// 事件求值入口表。
//
// 组织约定（6.556）：
//   src\events\<事件>.cpp  一个事件一个 TU，自己带「读谱落库 → 逐帧求值」两半；
//   本头只放 eval_vfx 传下来的当帧上下文 + 各事件入口声明。
//   新增事件 = 加一个 <事件>.cpp + 在这里声明 + build.ps1 自动收（glob src\events\*.cpp）。
#include <cstdint>

#include "chart.h"
#include "vfx.h"

namespace ho::events {

// eval_vfx 当帧的上下文：一个事件需要的东西全从这里取，不再摸 eval_vfx 的局部变量。
struct EvCtx {
    const Chart& chart;
    int64_t t_ns = 0;
    int32_t vis_start = 0;   // 可见砖窗口 [vis_start, vis_end)
    int32_t vis_end = 0;
    VfxState& out;
};

void ev_move_track(EvCtx& c);      // MoveTrack      SRC: ffxMoveFloorPlus.cs
void ev_recolor_track(EvCtx& c);   // RecolorTrack   SRC: ffxRecolorFloorPlus.cs

}  // namespace ho::events
