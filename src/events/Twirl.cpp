// Twirl 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_twirl(ParseTemps& T) {
    auto& twirl_floors = T.twirl_floors;
    auto& floor = T.floor;
                        twirl_floors.push_back(floor);
                    
}

}  // namespace ho::events
