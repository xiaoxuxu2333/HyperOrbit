// ScaleMargin 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_scale_margin(ParseTemps& T) {
    auto& raw_scale_margins = T.raw_scale_margins;
    auto& floor = T.floor;
    auto& pscale = T.pscale;
                        // HORB0077：原版 scnGame.cs:595 `num8 = scale/100f`（默认 100%）
                        raw_scale_margins.push_back({floor, static_cast<float>(pscale)});
                    
}

}  // namespace ho::events
