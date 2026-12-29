// Checkpoint（检查点）—— SRC: scrCheckpoint.cs
//
// 踩到检查点砖时 scrCheckpoint 打一次 0.3 白闪、0.4 s 线性衰减；这里把它折进 extra_flash
//   （extra_flash 是「盖在 fg_flash 之上的一层白」）。
#include "events.h"
#include "parse_temps.h"

#include "ev_common.h"

namespace ho::events {

void ev_checkpoint(EvCtx& c) {
    const Chart& chart = c.chart;
    VfxState& out = c.out;
    out.extra_flash[0] = out.extra_flash[1] = out.extra_flash[2] = out.extra_flash[3] = 0.0f;
    int64_t latest_flash_t = INT64_MIN;
    for (const auto& cp : chart.checkpoints) {
        if (cp.t_ns > c.t_ns) break;
        if (cp.manual_only) continue;
        // 6.740：原版 StartEffect 的实质是"checkpointNum 前进"（ffxCheckpoint.cs:28-49）：
        //   num = seqID + tileOffset，只有比当前大才生效；砖序号按 Decode 的 clamp 夹在 [0, 末砖-2]。
        int32_t seq = cp.floor + cp.tile_offset;
        if (seq < 0) seq = 0;
        if (chart.tiles.size() >= 2 && seq > static_cast<int32_t>(chart.tiles.size()) - 2)
            seq = static_cast<int32_t>(chart.tiles.size()) - 2;
        if (seq > out.checkpoint_advance) out.checkpoint_advance = seq;
        if (cp.t_ns >= latest_flash_t) latest_flash_t = cp.t_ns;
    }
    for (int64_t mt : out.manual_cp_flashes) {
        if (mt <= c.t_ns && mt >= latest_flash_t) latest_flash_t = mt;
    }
    if (latest_flash_t != INT64_MIN) {
        const double dt = static_cast<double>(c.t_ns - latest_flash_t) / 1e9;
        if (dt >= 0.0 && dt < 0.4) {
            const float inv = static_cast<float>(1.0 - dt / 0.4);
            const float a = 0.3f * inv;
            out.extra_flash[0] = inv; out.extra_flash[1] = inv;
            out.extra_flash[2] = inv; out.extra_flash[3] = a;
        }
    }
}

void store_checkpoint(ParseTemps& T) {
    auto& raw_icons = T.raw_icons;
    auto& raw_checks = T.raw_checks;
    auto& floor = T.floor;
    auto& ao_val = T.ao_val;
    auto& chk_off = T.chk_off;
                        raw_icons.push_back({floor, FI_CHECKPOINT, 0, 0, 0.0f});
                        raw_checks.push_back({floor, ao_val, chk_off, T.ev_tag});

}

}  // namespace ho::events
