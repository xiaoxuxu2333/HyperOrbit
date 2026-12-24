// SetHoldSound 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_set_hold_sound(ParseTemps& T) {
    auto& raw_holdsounds = T.raw_holdsounds;
    auto& floor = T.floor;
    auto& ao_val = T.ao_val;
    auto& hold_start = T.hold_start;
    auto& hold_loop = T.hold_loop;
    auto& hold_end = T.hold_end;
    auto& hold_mid = T.hold_mid;
    auto& hold_mid_type = T.hold_mid_type;
    auto& hold_mid_rel = T.hold_mid_rel;
    auto& hold_vol = T.hold_vol;
    auto& hold_mid_delay = T.hold_mid_delay;
                        RawHoldSoundEv rhs{};
                        rhs.floor = floor;
                        rhs.angle_offset = ao_val;
                        rhs.start_sound = (hold_start == "None") ? 1 : 0;
                        rhs.loop_sound  = (hold_loop  == "None") ? 1 : 0;
                        rhs.end_sound   = (hold_end   == "None") ? 1 : 0;
                        rhs.mid_sound   = (hold_mid   == "Fuse") ? 0 : (hold_mid == "SingSing" ? 1 : 2);
                        rhs.mid_type    = (hold_mid_type == "Repeat") ? 1 : 0;
                        rhs.mid_rel     = (hold_mid_rel  == "Start")  ? 0 : 1;
                        rhs.mid_delay_beats = static_cast<float>(hold_mid_delay);
                        rhs.volume      = static_cast<float>(hold_vol / 100.0);
                        raw_holdsounds.push_back(rhs);
                    
}

}  // namespace ho::events
