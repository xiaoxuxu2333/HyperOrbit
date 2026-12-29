// FreeRoam（6.758 完整实装）：ADOFAI\LevelEvent\FreeRoam.cs / scrLevelMaker.MakeFreeroamGrid
#include "parse_temps.h"

#include <algorithm>
#include <cmath>

namespace ho::events {

void store_freeroam(ParseTemps& T) {
    const int32_t w = std::max<int32_t>(1, T.fr_has_sz_x ? static_cast<int32_t>(std::llround(T.fr_sz_x)) : 4);
    const int32_t h = std::max<int32_t>(1, T.fr_has_sz_y ? static_cast<int32_t>(std::llround(T.fr_sz_y)) : 4);
    const int32_t ox = T.phas_x ? static_cast<int32_t>(std::llround(T.px)) : 0;
    const int32_t oy = T.phas_y ? static_cast<int32_t>(std::llround(T.py)) : 0;
    T.freeroams.push_back({
        T.floor,
        T.dur_val,
        w, h, ox, oy,
        T.fr_out_time,
        T.fr_out_ease,
        T.fr_out_cam,
        T.pcd_ticks,
        T.pcorr,
        T.fr_snd_on,
        T.fr_snd_off
    });
}

}  // namespace ho::events
