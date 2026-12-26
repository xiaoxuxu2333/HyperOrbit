// SetHitsound 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_set_hitsound(ParseTemps& T) {
    auto& raw_sounds = T.raw_sounds;
    auto& floor = T.floor;
    auto& ao_val = T.ao_val;
    auto& ev_tag = T.ev_tag;
    auto& snd_hitsound = T.snd_hitsound;
    auto& snd_vol = T.snd_vol;
                        raw_sounds.push_back({floor, ao_val, 0.0, snd_hitsound, -1,
                                              static_cast<float>(snd_vol / 100.0), 1.0f, 0.0, 0.0, 0, 0, ev_tag});
                        // GameSound.Midspin：只换"中旋专用击打音"，不动常规击打音（scrConductor.cs:469-475）
                        raw_sounds.back().game_sound = T.snd_game_sound;
                    
}

}  // namespace ho::events
