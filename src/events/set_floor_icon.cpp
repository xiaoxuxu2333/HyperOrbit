// SetFloorIcon 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_set_floor_icon(ParseTemps& T) {
    auto& raw_icons = T.raw_icons;
    auto& floor = T.floor;
    auto& fi_icon = T.fi_icon;
    auto& fi_flip = T.fi_flip;
    auto& fi_gray = T.fi_gray;
    auto& fi_angle = T.fi_angle;
                        raw_icons.push_back({floor, fi_icon, fi_flip, fi_gray, static_cast<float>(fi_angle)});
                    
}

}  // namespace ho::events
