// AnimateTrack 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_animate_track(ParseTemps& T) {
    auto& raw_anims = T.raw_anims;
    auto& floor = T.floor;
    auto& an_has_ap = T.an_has_ap;
    auto& an_ap = T.an_ap;
    auto& an_has_dp = T.an_has_dp;
    auto& an_dp = T.an_dp;
    auto& an_ba = T.an_ba;
    auto& an_bb = T.an_bb;
    auto& dis_ap = T.dis_ap;
    auto& dis_dp = T.dis_dp;
                        raw_anims.push_back({floor,
                                             dis_ap ? static_cast<uint8_t>(0) : an_has_ap,
                                             dis_ap ? static_cast<uint8_t>(0) : an_ap,
                                             dis_dp ? static_cast<uint8_t>(0) : an_has_dp,
                                             dis_dp ? static_cast<uint8_t>(0) : an_dp,
                                             static_cast<float>(an_ba), static_cast<float>(an_bb)});
                    
}

}  // namespace ho::events
