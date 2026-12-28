// EmitParticle 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_emit_particle(ParseTemps& T) {
    auto& raw_emitparticles = T.raw_emitparticles;
    auto& floor = T.floor;
    auto& ev_active = T.ev_active;
    auto& ao_val = T.ao_val;
    auto& deco_tag = T.deco_tag;
    auto& emit_count_v = T.emit_count_v;
    auto& ev_tag = T.ev_tag;
                        // SRC: ffxEmitParticlePlus.cs:15-21+26 —— 立刻对命中 tag 的发射器 Emit(count)
                        if (ev_active) raw_emitparticles.push_back({floor, deco_tag, emit_count_v, ao_val, ev_tag});

}

}  // namespace ho::events
