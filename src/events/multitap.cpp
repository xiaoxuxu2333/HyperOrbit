// Multitap 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_multitap(ParseTemps& T) {
    auto& raw_taps = T.raw_taps;
    auto& floor = T.floor;
    auto& tap_cnt = T.tap_cnt;
                        raw_taps.push_back({floor, tap_cnt});
                    
}

}  // namespace ho::events
