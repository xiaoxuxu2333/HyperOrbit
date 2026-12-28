// SetInputEvent 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_set_input_event(ParseTemps& T) {
    auto& raw_inputs = T.raw_inputs;
    auto& floor = T.floor;
    auto& ao_val = T.ao_val;
    auto& in_tag = T.in_tag;
    auto& in_target = T.in_target;
    auto& in_state = T.in_state;
    auto& in_ignore = T.in_ignore;
    auto& ev_tag = T.ev_tag;
                        raw_inputs.push_back({floor, ao_val, in_target, in_state, in_ignore, in_tag, ev_tag});

}

}  // namespace ho::events
