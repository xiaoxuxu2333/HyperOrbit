// SetSpeed 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_set_speed(ParseTemps& T) {
    auto& setspeeds = T.setspeeds;
    auto& floor = T.floor;
    auto& is_mult = T.is_mult;
    auto& has_speed_type = T.has_speed_type;
    auto& has_mult = T.has_mult;
    auto& has_bpm_val = T.has_bpm_val;
    auto& bpm_val = T.bpm_val;
    auto& mult_val = T.mult_val;
    auto& ao_val = T.ao_val;
                        if (!has_speed_type && has_mult && !has_bpm_val) is_mult = 1;
                        setspeeds.push_back({floor, is_mult, is_mult ? mult_val : bpm_val, ao_val});
                    
}

}  // namespace ho::events
