// AutoPlayTiles（6.558 落库；6.757 接入 Chart::tile_auto_flags 与 Flow 判定/安全砖）
//   SRC: scnGame.cs:590-630 —— enabled → floor.auto / shouldBeAutoPlayed，
//   showStatusText → 状态文字，safetyTiles → 安全砖（不判 miss / 过砖不死）。
#include "parse_temps.h"

namespace ho::events {

void store_autoplay_tiles(ParseTemps& T) {
    T.raw_autoplays.push_back({T.floor, T.bl_en, T.ap_safety, T.ap_show_status});
}

}  // namespace ho::events
