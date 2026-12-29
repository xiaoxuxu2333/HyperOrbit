#pragma once
// 事件求值入口表。
//
// 组织约定（6.556，6.648 更正措辞）：
//   src\events\<事件>.cpp  一个事件一个 TU，**保证「读谱落库」这一半在事件自己的文件里**；
//   求值半边不一定在同一个 TU：时间轴类（本头 ev_*）在 vfx 求值链里，逐砖状态类
//   （Twirl/SetSpeed/Hold/Pause/…）在建砖循环里求值，位置见 docs\原版对齐台账.md 6.557 的地图。
//   实测 53 个事件 TU 里 15 个同时带求值体，38 个只有落库半边 —— 别再按"两半都在这"的假设找代码。
//   本头只放 eval_vfx 传下来的当帧上下文 + 各事件入口声明。
//   新增事件 = 加一个 <事件>.cpp + 在这里声明（若走时间轴求值）+ build.ps1 自动收（glob src\events\*.cpp）。
#include <cstdint>

#include "systems/track/chart.h"
#include "systems/post/vfx.h"

namespace ho::events {

// eval_vfx 当帧的上下文：一个事件需要的东西全从这里取，不再摸 eval_vfx 的局部变量。
struct EvCtx {
    const Chart& chart;
    int64_t t_ns = 0;
    int32_t vis_start = 0;   // 可见砖窗口 [vis_start, vis_end)
    int32_t vis_end = 0;
    VfxState& out;
};

// ---- 时间轴事件：eval_vfx 里按原顺序逐个调用，调用点顺序 = 求值顺序（叠加语义） ----
void ev_bg_color(EvCtx& c);             // CustomBackground SRC: ffxCustomBackgroundPlus.cs（原版枚举里没有 SetBackground）
void ev_flash(EvCtx& c);                // Flash           SRC: ffxFlashPlus.cs
void ev_shake_screen(EvCtx& c);         // ShakeScreen     SRC: ffxShakeScreenPlus.cs
void ev_bloom(EvCtx& c);                // Bloom           SRC: ffxBloomPlus.cs:58-59
void ev_scale_planets(EvCtx& c);        // ScalePlanets    SRC: ffxScalePlanetsPlus.cs
void ev_scale_radius(EvCtx& c);         // ScaleRadius     SRC: ffxScaleRadiusPlus.cs
void ev_screen_tile(EvCtx& c);          // ScreenTile      SRC: ffxScreenTilePlus.cs
void ev_hall_of_mirrors(EvCtx& c);      // HallOfMirrors   SRC: scrController.cs:648
void ev_screen_scroll(EvCtx& c);        // ScreenScroll    SRC: ffxScreenScrollPlus.cs
void ev_set_planet_rotation(EvCtx& c);  // SetPlanetRotation SRC: scrPlanet.cs:460
void ev_checkpoint(EvCtx& c);           // Checkpoint      SRC: scrCheckpoint.cs
void ev_move_track(EvCtx& c);           // MoveTrack       SRC: ffxMoveFloorPlus.cs
void ev_recolor_track(EvCtx& c);        // RecolorTrack    SRC: ffxRecolorFloorPlus.cs

// ---- 一次性 tag 效果（SetConditionalEvents / SetInputEvent 的 TFX_*）----
//   ev_one_shots 负责「过期剔除 + 按 kind 分发」，每个 kind 的求值体在它自己的事件 TU 里。
void ev_one_shots(EvCtx& c);

void os_flash(const VfxState::OneShot& o, float prog, VfxState& out, bool legacy_flash = false);                 // TFX_FLASH
void os_shake(const VfxState::OneShot& o, float prog, int64_t t_ns, const Chart& chart, VfxState& out);   // TFX_SHAKE
void os_bloom(const VfxState::OneShot& o, float prog, VfxState& out);                 // TFX_BLOOM
void os_filter(const VfxState::OneShot& o, float prog, VfxState& out);                // TFX_FILTER
void os_bg_color(const VfxState::OneShot& o, float prog, const Chart& chart, VfxState& out);
void os_screen_tile(const VfxState::OneShot& o, float prog, VfxState& out);
void os_screen_scroll(const VfxState::OneShot& o, float prog, int64_t t_ns, VfxState& out);
void os_hall_of_mirrors(const VfxState::OneShot& o, float prog, VfxState& out);
void os_cam(EvCtx& c, const VfxState::OneShot& o, float prog);                        // TFX_CAMERA
void os_scale_radius(const VfxState::OneShot& o, float prog, VfxState& out);          // TFX_SCALE_RADIUS（6.736）
void os_scale_planets(const VfxState::OneShot& o, float prog, VfxState& out);
void os_move_track(const VfxState::OneShot& o, float prog, int32_t vis_start, int32_t vis_end, VfxState& out);
void os_recolor_track(const VfxState::OneShot& o, float prog, int32_t vis_start, int32_t vis_end, VfxState& out);

}  // namespace ho::events
