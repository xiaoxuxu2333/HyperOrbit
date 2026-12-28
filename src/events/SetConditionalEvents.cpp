// SetConditionalEvents 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_set_conditional_events(ParseTemps& T) {
    auto& raw_conds = T.raw_conds;
    auto& floor = T.floor;
    auto& ao_val = T.ao_val;
    auto& cond_p = T.cond_p;
    auto& cond_e = T.cond_e;
    auto& cond_l = T.cond_l;
    auto& cond_ve = T.cond_ve;
    auto& cond_vl = T.cond_vl;
    auto& cond_te = T.cond_te;
    auto& cond_tl = T.cond_tl;
    auto& cond_miss = T.cond_miss;
    auto& cond_loss = T.cond_loss;
    auto& cond_oncp = T.cond_oncp;
    auto& cond_hit = T.cond_hit;
    auto& cond_barely = T.cond_barely;
    auto& cond_mask = T.cond_mask;
                        raw_conds.push_back({floor, ao_val, cond_p, cond_e, cond_l, cond_ve, cond_vl, cond_te, cond_tl, cond_miss, cond_loss, cond_oncp, cond_hit, cond_barely, cond_mask});

}

}  // namespace ho::events
