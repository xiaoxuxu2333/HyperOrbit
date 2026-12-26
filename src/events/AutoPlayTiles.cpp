// AutoPlayTiles（6.558 落库；6.648 更正注释）：原版确实是编辑器「试玩这一段」的起始砖标记
//   （ADOFAI\LevelEvent\AutoPlayTiles.cs），但**播放端会读它**：
//   SRC: scnGame.cs:590-594 —— enabled → floor.auto / shouldBeAutoPlayed，showStatusText → 状态文字，
//   safetyTiles → 安全砖（不判 miss）。
//   本引擎全自动回放：砖本来就是自动击打，auto 语义无差别；状态文字与安全砖属于玩家侧 UI/判定，
//   这里既不画也不判，所以**播放侧没有可见动作**——函数体空着是这个原因，不是没写完。
#include "parse_temps.h"

namespace ho::events {

void store_autoplay_tiles(ParseTemps& T) {
    (void)T;  // 播放侧无可见动作：auto/statusText/safetyTiles 都落在玩家 UI 与判定上
}

}  // namespace ho::events
