// SetPlanetRotation（设置星球轨道缓动）—— SRC: scrPlanet.cs:460 scrMisc.EasedAngle
//
// HORB0077 纠正：这个事件**不是**「行星朝向角覆盖/累加」。原版该事件只有
//   ease / easeParts / easePartBehavior，语义是「行星沿砖行进的位移比例缓动」。
// 所以逐帧求值侧没有残留量：行星角由 Tile::planet_ease* 在 eval_autoplay 里消费，
// 这里只保留「不要被当成朝向角」的显式清零 + 原因说明。
#include "events.h"

#include "ev_common.h"

namespace ho::events {

void ev_set_planet_rotation(EvCtx& c) {
    c.out.planet_rot_deg = 0.0f;
}

}  // namespace ho::events
