// RepeatEvents 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_repeat_events(ParseTemps& T) {
    auto& raw_repeats = T.raw_repeats;
    auto& floor = T.floor;
    auto& mgap_len = T.mgap_len;
    auto& deco_tag = T.deco_tag;
    auto& rep_is_floor = T.rep_is_floor;
    auto& rep_exec = T.rep_exec;
    auto& rep_cnt = T.rep_cnt;
    auto& rep_fcount = T.rep_fcount;
    auto& rep_interval = T.rep_interval;
                        raw_repeats.push_back({floor, rep_is_floor, rep_cnt, rep_fcount, rep_interval, rep_exec, deco_tag, mgap_len});
                    
}

}  // namespace ho::events
