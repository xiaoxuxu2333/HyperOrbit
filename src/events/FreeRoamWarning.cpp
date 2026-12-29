// FreeRoamWarning（6.758）：标记自由漫游网格中带警告提示的格子（ADOFAI\LevelEvent\FreeRoamWarning.cs）。
#include "parse_temps.h"

namespace ho::events {

void store_freeroam_warning(ParseTemps& T) {
    const int32_t x = T.phas_x ? static_cast<int32_t>(std::llround(T.px)) : 1;
    const int32_t y = T.phas_y ? static_cast<int32_t>(std::llround(T.py)) : 0;
    T.freeroam_warnings.push_back({T.floor, x, y});
}

}  // namespace ho::events
