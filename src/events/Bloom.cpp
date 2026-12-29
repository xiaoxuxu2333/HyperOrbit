// Bloom（泛光）—— SRC: ffxBloomPlus.cs:35-59
//
//   ev_bloom   时间轴 + tag 重放合并求值：threshold / intensity 取谱面原值 /100、不截断；
//              重叠补间 Kill(complete:true)，enabled:false 仍保留目标值供后续启用补间起点。
#include "events.h"
#include "parse_temps.h"

#include "ev_common.h"

#include <algorithm>

namespace ho::events {

void ev_bloom(EvCtx& c) {
    const Chart& chart = c.chart;
    VfxState& out = c.out;
    struct BlEv {
        int64_t t0 = 0, dur = 0;
        float thresh = 50.0f, intensity = 100.0f;
        uint32_t color = 0xFFFFFFFFu;
        uint8_t enabled = 1;
        EaseType ease = EaseType::Linear;
    };
    std::vector<BlEv> evs;
    evs.reserve(chart.bloom_events.size());
    for (const auto& bl : chart.bloom_events) {
        if (bl.t_ns > c.t_ns) break;
        if (bl.manual_only) continue;
        evs.push_back({bl.t_ns, bl.duration_ns, bl.threshold, bl.intensity, bl.color, bl.enabled, bl.ease});
    }
    for (const auto& o : out.one_shots) {
        if (o.kind != TFX_BLOOM || o.t0 > c.t_ns) continue;
        evs.push_back({o.t0, std::max<int64_t>(0, o.t1 - o.t0), o.f[0], o.f[1], o.color, o.i[0], o.ease});
    }
    std::stable_sort(evs.begin(), evs.end(), [](const BlEv& a, const BlEv& b) { return a.t0 < b.t0; });

    bool enabled = false;
    float cur_i = 0.0f, cur_t = 0.5f, cur_c[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    bool has_tw = false;
    int64_t tw_t0 = 0, tw_dur = 0;
    EaseType tw_ease = EaseType::Linear;
    float s_i = 0.0f, s_t = 0.5f, s_c[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    float e_i = 0.0f, e_t = 0.5f, e_c[4] = {1.0f, 1.0f, 1.0f, 1.0f};

    for (const auto& ev : evs) {
        if (has_tw) {
            cur_i = e_i; cur_t = e_t;
            for (int k = 0; k < 4; ++k) cur_c[k] = e_c[k];
        }
        enabled = (ev.enabled != 0);
        s_i = cur_i; s_t = cur_t;
        for (int k = 0; k < 4; ++k) s_c[k] = cur_c[k];
        e_i = std::max(0.0f, ev.intensity / 100.0f);
        e_t = std::max(0.0f, ev.thresh / 100.0f);
        unpack_col(ev.color, e_c);
        tw_t0 = ev.t0;
        tw_dur = ev.dur;
        tw_ease = ev.ease;
        has_tw = true;
    }
    if (has_tw) {
        const float u = eval_progress(c.t_ns, tw_t0, tw_dur, tw_ease);
        cur_i = s_i + (e_i - s_i) * u;
        cur_t = s_t + (e_t - s_t) * u;
        for (int k = 0; k < 3; ++k) cur_c[k] = s_c[k] + (e_c[k] - s_c[k]) * u;
    }
    out.bloom_threshold = cur_t;
    out.bloom_color[0] = cur_c[0];
    out.bloom_color[1] = cur_c[1];
    out.bloom_color[2] = cur_c[2];
    out.bloom_intensity = enabled ? cur_i : 0.0f;
}

void os_bloom(const VfxState::OneShot& o, float prog, VfxState& out) {
    (void)o; (void)prog; (void)out;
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
