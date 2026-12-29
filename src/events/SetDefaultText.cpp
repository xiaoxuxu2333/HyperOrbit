// SetDefaultText 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_set_default_text(ParseTemps& T) {
    auto& raw_hudtexts = T.raw_hudtexts;
    auto& floor = T.floor;
    auto& dur_val = T.dur_val;
    auto& ao_val = T.ao_val;
    auto& cam_ease = T.cam_ease;
    auto& hud_title = T.hud_title;
    auto& hud_col = T.hud_col;
    auto& hud_has_title = T.hud_has_title;
    auto& hud_has_col = T.hud_has_col;
    auto& hud_shadow = T.hud_shadow;
    auto& hud_has_shadow = T.hud_has_shadow;
    auto& hud_px = T.hud_px;
    auto& hud_py = T.hud_py;
    auto& hud_has_pos = T.hud_has_pos;
    auto& hud_congrats = T.hud_congrats;
    auto& hud_perfect = T.hud_perfect;
    auto& hud_has_congrats = T.hud_has_congrats;
    auto& hud_has_perfect = T.hud_has_perfect;
                        raw_hudtexts.push_back({floor, dur_val, ao_val, hud_title, hud_col,
                                                hud_has_title, hud_has_col, hud_has_pos, hud_px, hud_py,
                                                cam_ease == EaseType::Unset ? EaseType::Linear : cam_ease,
                                                hud_shadow, hud_has_shadow, hud_congrats, hud_perfect,
                                                hud_has_congrats, hud_has_perfect, T.ev_tag});

}

}  // namespace ho::events
