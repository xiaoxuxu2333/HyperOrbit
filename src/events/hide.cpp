// Hide 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_hide(ParseTemps& T) {
    auto& hides = T.hides;
    auto& floor = T.floor;
    auto& h_has_icon = T.h_has_icon;
    auto& h_icon = T.h_icon;
    auto& h_judge = T.h_judge;
                        hides.push_back({floor, h_has_icon, h_icon, h_judge});
                    
}

}  // namespace ho::events
