// SetText 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_set_text(ParseTemps& T) {
    auto& raw_set_texts = T.raw_set_texts;
    auto& floor = T.floor;
    auto& ao_val = T.ao_val;
    auto& deco_tag = T.deco_tag;
    auto& dec_text_val = T.dec_text_val;
                        raw_set_texts.push_back({floor, ao_val, deco_tag, strip_rich_tags(dec_text_val)});
                    
}

}  // namespace ho::events
