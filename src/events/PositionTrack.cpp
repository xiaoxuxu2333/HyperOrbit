// PositionTrack 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_position_track(ParseTemps& T) {
    auto& postracks = T.postracks;
    auto& floor = T.floor;
    auto& px = T.px;
    auto& py = T.py;
    auto& prot = T.prot;
    auto& pscale = T.pscale;
    auto& popac = T.popac;
    auto& pjust = T.pjust;
    auto& pedit = T.pedit;
    auto& phas_scale = T.phas_scale;
    auto& phas_opac = T.phas_opac;
    auto& phas_rot = T.phas_rot;
    auto& pstick = T.pstick;
    auto& phas_stick = T.phas_stick;
    auto& phas_x = T.phas_x;
    auto& phas_y = T.phas_y;
    auto& pt_rel_off = T.pt_rel_off;
    auto& pt_rel_mode = T.pt_rel_mode;
    auto& pt_has_rel = T.pt_has_rel;
                        if (!pedit) {
                            const uint8_t has_pos = static_cast<uint8_t>(phas_x || phas_y);
                            postracks.push_back({floor, px, py, prot, pscale, popac, pjust, pedit, phas_scale, phas_opac, phas_rot, pstick, phas_stick, has_pos, pt_rel_off, pt_rel_mode, pt_has_rel});
                        }

}

}  // namespace ho::events
