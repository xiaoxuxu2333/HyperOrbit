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
                        // 6.745：mgap_len 是 MoveTrack/RecolorTrack 等共用的解析暂存（-1=键缺席，它们按 0=无缝），
                //   RepeatEvents 的 gapLength schema 默认是 1（LevelEditorProperties.json）—— 在这里归一；
                //   显式 0 原样保留（原版 num*num34=0 会叠在同一砖上），别动共用默认值。
                raw_repeats.push_back({floor, rep_is_floor, rep_cnt, rep_fcount, rep_interval, rep_exec, deco_tag,
                                       mgap_len < 0 ? 1 : mgap_len});

}

}  // namespace ho::events
