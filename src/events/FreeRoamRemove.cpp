// FreeRoamRemove（6.758 完整实装）：从自由漫游网格中移除矩形区域（scnGame.cs:1184-1192）。
#include "parse_temps.h"

#include <algorithm>
#include <cmath>

namespace ho::events {

void store_freeroam_remove(ParseTemps& T) {
    const int32_t x = T.phas_x ? static_cast<int32_t>(std::llround(T.px)) : 1;
    const int32_t y = T.phas_y ? static_cast<int32_t>(std::llround(T.py)) : 0;
    const int32_t sx = std::max<int32_t>(1, T.fr_has_sz_x ? static_cast<int32_t>(std::llround(T.fr_sz_x)) : 1);
    const int32_t sy = std::max<int32_t>(1, T.fr_has_sz_y ? static_cast<int32_t>(std::llround(T.fr_sz_y)) : 1);
    T.freeroam_removes.push_back({T.floor, x, y, sx, sy});
}

}  // namespace ho::events
