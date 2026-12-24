// FreeRoamTwirl（6.558）：原版在自由漫游里加一次自转（ADOFAI\LevelEvent\FreeRoamTwirl.cs），依赖 FreeRoam 的漫游态。
//   **本复刻未实装**：随 freeroam.cpp 一起欠账（漫游态都不存在，自转无处施加）。
#include "parse_temps.h"

namespace ho::events {

void store_freeroam_twirl(ParseTemps& T) {
    (void)T;  // 未实装（欠账见文件头）
}

}  // namespace ho::events
