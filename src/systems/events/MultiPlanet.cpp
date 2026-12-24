// MultiPlanet 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_multi_planet(ParseTemps& T) {
    auto& multiplanets = T.multiplanets;
    auto& floor = T.floor;
    auto& pl_val = T.pl_val;
                        multiplanets.push_back({floor, pl_val});
                    
}

}  // namespace ho::events
