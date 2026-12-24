// SetPlanetRotation（设置星球轨道缓动）—— SRC: scrPlanet.cs:460 scrMisc.EasedAngle
//
// HORB0077 纠正：这个事件**不是**「行星朝向角覆盖/累加」。原版该事件只有
//   ease / easeParts / easePartBehavior，语义是「行星沿砖行进的位移比例缓动」。
// 所以逐帧求值侧没有残留量：行星角由 Tile::planet_ease* 在 eval_autoplay 里消费，
// 这里只保留「不要被当成朝向角」的显式清零 + 原因说明。
#include "events.h"
#include "parse_temps.h"

#include "ev_common.h"

namespace ho::events {

void ev_set_planet_rotation(EvCtx& c) {
    c.out.planet_rot_deg = 0.0f;
}

void store_set_planet_rotation(ParseTemps& T) {
    auto& raw_planet_eases = T.raw_planet_eases;
    auto& floor = T.floor;
    auto& cam_ease = T.cam_ease;
    auto& pr_parts = T.pr_parts;
    auto& pr_behavior = T.pr_behavior;
                        // HORB0077：ease / easeParts / easePartBehavior 三元组，逐砖状态（原版 scnGame.cs:385-387）
                        raw_planet_eases.push_back({floor,
                                                    cam_ease == EaseType::Unset ? EaseType::Linear : cam_ease,
                                                    std::clamp(static_cast<int32_t>(std::llround(pr_parts)), 1, 128),
                                                    pr_behavior});
                    
}

}  // namespace ho::events
