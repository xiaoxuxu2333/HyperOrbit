// FreeRoam（6.558）：原版是「自由漫游」镜头事件（ADOFAI\LevelEvent\FreeRoam.cs）：进入后行星不再被迫沿轨道走，
//   玩家可以用鼠标推拉镜头，duration 拍后恢复。
//   **本复刻未实装**：行星位置只由谱面轨道 + MoveTrack 决定，没有自由漫游链路；
//   参数（duration / ease）现在被 chart.cpp 的键链当未知键跳过，画面零变化。
//   接的时候三步：① chart.h 加 free_roam_segs ② 行星位置求值支持漫游态 ③ 相机跟随。
#include "parse_temps.h"

namespace ho::events {

void store_freeroam(ParseTemps& T) {
    // SRC: scnGame.cs:1161-1166 —— FreeRoam extraBeats 在建砖循环按 floor 角度补齐
    T.freeroams.push_back({T.floor, T.dur_val});
}

}  // namespace ho::events
