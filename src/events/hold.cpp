// Hold 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_hold(ParseTemps& T) {
    auto& holds = T.holds;
    auto& floor = T.floor;
    auto& dur_val = T.dur_val;
    auto& dm_val = T.dm_val;
    auto& hold_landing_anim = T.hold_landing_anim;
                        // SRC: scnGame.cs:488-502 / scrLevelMaker.cs:598-648
                        // 退化角度（≈0° 或 ≈360°）在铺砖循环中按 entry_deg/exit_deg/chir 精确判定，此处保留原始参数
                        const int32_t hdur = static_cast<int32_t>(std::llround(dur_val));
                        if (hdur >= 0) {
                            const double dm = (dm_val > 0.0) ? (dm_val / 100.0) : 1.0;
                            holds.push_back({floor, hdur, dm, hold_landing_anim});
                        }
                    
}

}  // namespace ho::events
