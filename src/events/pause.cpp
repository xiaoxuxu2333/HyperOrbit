// Pause 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_pause(ParseTemps& T) {
    auto& pauses = T.pauses;
    auto& floor = T.floor;
    auto& dur_val = T.dur_val;
                        pauses.push_back({floor, dur_val});
                    
}

}  // namespace ho::events
