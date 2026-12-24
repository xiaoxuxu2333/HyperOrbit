// PlaySound 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_play_sound(ParseTemps& T) {
    auto& raw_sounds = T.raw_sounds;
    auto& floor = T.floor;
    auto& ao_val = T.ao_val;
    auto& ev_tag = T.ev_tag;
    auto& snd_hitsound = T.snd_hitsound;
    auto& snd_vol = T.snd_vol;
    auto& snd_pitch = T.snd_pitch;
    auto& snd_off = T.snd_off;
    auto& snd_dur = T.snd_dur;
                        raw_sounds.push_back({floor, ao_val, 0.0, snd_hitsound, -1,
                                              static_cast<float>(snd_vol / 100.0), static_cast<float>(snd_pitch / 100.0),
                                              snd_off, snd_dur, 0, 1, ev_tag});
                    
}

}  // namespace ho::events
