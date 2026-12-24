// FreeRoamRemove（6.558）：原版退出自由漫游（ADOFAI\LevelEvent\FreeRoamRemove.cs），把行星交回轨道。
//   **本复刻未实装**：随 freeroam.cpp 一起欠账（从未进入漫游态，退出也无事可做）。
#include "parse_temps.h"

namespace ho::events {

void store_freeroam_remove(ParseTemps& T) {
    (void)T;  // 未实装（欠账见文件头）
}

}  // namespace ho::events
