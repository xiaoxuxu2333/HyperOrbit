// SetFilterAdvanced（6.558）：原版与 SetFilter 共用同一套字段解码：键链只看 field 名、不看 eventType，落库块也是同一个
//   （ADOFAI\LevelEvent\SetFilterAdvanced.cs 只是 SetFilter.cs 多了 Advanced 字段，两边字段名互不重叠）。
//   所以这里只做转发，真正搬过来的代码在 SetFilter.cpp。

#include "parse_temps.h"

namespace ho::events {

void store_set_filter_advanced(ParseTemps& T) {
    store_set_filter(T);  // 共用实现：SetFilter.cpp
}

}  // namespace ho::events
