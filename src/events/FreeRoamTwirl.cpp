// FreeRoamTwirl（6.758 完整实装）：自由漫游网格中的旋向翻转格（scnGame.cs:1178-1182）。
#include "parse_temps.h"

#include <cmath>

namespace ho::events {

void store_freeroam_twirl(ParseTemps& T) {
    const int32_t x = T.phas_x ? static_cast<int32_t>(std::llround(T.px)) : 1;
    const int32_t y = T.phas_y ? static_cast<int32_t>(std::llround(T.py)) : 0;
    T.freeroam_twirls.push_back({T.floor, x, y});
}

}  // namespace ho::events
