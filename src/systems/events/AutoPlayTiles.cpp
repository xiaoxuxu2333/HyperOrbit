// AutoPlayTiles（6.558）：原版是编辑器「试玩这一段」的起始砖标记（ADOFAI\LevelEvent\AutoPlayTiles.cs），
//   只在编辑器启动试玩时用，播放端（scrLevelMaker / scrPlanet / scrController）不读它。
//   函数体空着是**事实**（原版没有播放侧动作），不是没写完。
#include "parse_temps.h"

namespace ho::events {

void store_autoplay_tiles(ParseTemps& T) {
    (void)T;  // 原版无播放侧效果
}

}  // namespace ho::events
