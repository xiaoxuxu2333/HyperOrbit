// SetFrameRate 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_set_frame_rate(ParseTemps& T) {
    auto& raw_fps = T.raw_fps;
    auto& floor = T.floor;
    auto& ao_val = T.ao_val;
    auto& fps_en = T.fps_en;
    auto& fps_val = T.fps_val;
    auto& ev_tag = T.ev_tag;
                        // SRC: ffxSetFrameRatePlus.cs:15-19 + scrCamera.cs:587-616
                        raw_fps.push_back({floor, ao_val, fps_en, static_cast<float>(fps_val), ev_tag});

}

}  // namespace ho::events
