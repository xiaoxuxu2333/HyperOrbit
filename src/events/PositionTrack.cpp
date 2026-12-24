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
                        if (!pedit) {
                            postracks.push_back({floor, px, py, prot, pscale, popac, pjust, pedit, phas_scale, phas_opac, phas_rot, pstick, phas_stick});
                        }
                    
}

}  // namespace ho::events
