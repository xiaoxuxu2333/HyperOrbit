// Bloom（泛光）—— SRC: ffxBloomPlus.cs:58-59
//
//   ev_bloom   时间轴版本：threshold / intensity 都取谱面原值 /100、**不截断**（旧代码把 intensity
//              硬钳在 4.0，导致 84 s 的红泛光只有原版一半，见台账 6.2xx）；
//   os_bloom   SetConditionalEvents 的 TFX_BLOOM 一次性版本。
#include "events.h"
#include "parse_temps.h"

#include "ev_common.h"

#include <algorithm>

namespace ho::events {

void ev_bloom(EvCtx& c) {
    const Chart& chart = c.chart;
    VfxState& out = c.out;
    out.bloom_intensity = 0.0f;
    out.bloom_threshold = 0.5f;
    out.bloom_color[0] = out.bloom_color[1] = out.bloom_color[2] = 1.0f;
    for (const auto& bl : chart.bloom_events) {
        if (bl.t_ns > c.t_ns) break;
        if (bl.manual_only) continue;
        if (!bl.enabled) {
            out.bloom_intensity = 0.0f;
            continue;
        }
        float u = eval_progress(c.t_ns, bl.t_ns, bl.duration_ns, bl.ease);
        float target_i = std::max(0.0f, bl.intensity / 100.0f);
        float target_t = std::max(0.0f, bl.threshold / 100.0f);
        float bc[4];
        unpack_col(bl.color, bc);
        out.bloom_intensity = out.bloom_intensity + (target_i - out.bloom_intensity) * u;
        out.bloom_threshold = out.bloom_threshold + (target_t - out.bloom_threshold) * u;
        out.bloom_color[0] = out.bloom_color[0] + (bc[0] - out.bloom_color[0]) * u;
        out.bloom_color[1] = out.bloom_color[1] + (bc[1] - out.bloom_color[1]) * u;
        out.bloom_color[2] = out.bloom_color[2] + (bc[2] - out.bloom_color[2]) * u;
    }
}

void os_bloom(const VfxState::OneShot& o, float prog, VfxState& out) {
    if (!o.i[0]) {
        out.bloom_intensity = 0.0f;
        return;
    }
    float target_i = std::max(0.0f, o.f[1] / 100.0f);
    float target_t = std::max(0.0f, o.f[0] / 100.0f);
    float bc[4];
    unpack_col(o.color, bc);
    out.bloom_intensity += (target_i - out.bloom_intensity) * prog;
    out.bloom_threshold += (target_t - out.bloom_threshold) * prog;
    out.bloom_color[0] += (bc[0] - out.bloom_color[0]) * prog;
    out.bloom_color[1] += (bc[1] - out.bloom_color[1]) * prog;
    out.bloom_color[2] += (bc[2] - out.bloom_color[2]) * prog;
}

void store_bloom(ParseTemps& T) {
    auto& raw_blooms = T.raw_blooms;
    auto& floor = T.floor;
    auto& dur_val = T.dur_val;
    auto& ao_val = T.ao_val;
    auto& cam_ease = T.cam_ease;
    auto& ev_col = T.ev_col;
    auto& bl_en = T.bl_en;
    auto& ev_int = T.ev_int;
    auto& bl_thresh = T.bl_thresh;
    auto& ev_tag = T.ev_tag;
                        raw_blooms.push_back({floor, dur_val, ao_val, bl_thresh, ev_int, ev_col, bl_en, cam_ease == EaseType::Unset ? EaseType::Linear : cam_ease, ev_tag});

}

}  // namespace ho::events
