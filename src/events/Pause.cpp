// Pause 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
// 6.648：补齐原版一次写入的三个量（scnGame.cs:1149-1159）—— duration / countdownTicks / angleCorrectionDir。
#include "parse_temps.h"

namespace ho::events {

void store_pause(ParseTemps& T) {
    auto& pauses = T.pauses;
    pauses.push_back({T.floor, T.dur_val, T.pcd_ticks, T.pcorr});
}

}  // namespace ho::events
