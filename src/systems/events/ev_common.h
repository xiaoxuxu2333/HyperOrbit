#pragma once
// 事件求值共用的小工具：vfx.cpp 与 src\events\*.cpp 共用同一份实现，别各写一份。
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "easing.h"

namespace ho::events {

// 6.547：MoveTrack 的 DOTween 不是从 startTime 那一帧就开跑——原版在 startTime 之后的第一个
//   Update 才 ApplyEvent（平均晚 0.5 帧），DOTween 又从再下一帧起才第一次 tick（再晚 1 帧），
//   合计 ≈ +1.5 帧 = 0.025 s @60fps。反解证据（tiles.csv 的 scale 曲线，InCubic，dur=0.6316）：
//   1483~1487 五块砖同一帧的 u 比我们慢 0.021/0.030/0.021/0.033/0.029 s（mean 0.027）。
//   只作用于 MoveTrack；其它轨道效果（Recolor 等）是否同样延迟未验（台账 6.547 §5）。
inline constexpr int64_t kMoveStartLatencyNs = 25000000;

// ADOFAI 谱面 / 事件的颜色都是 ABGR（低字节 R）；渲染侧到处要用，唯一实现在这里。
inline void unpack_col(uint32_t abgr, float out[4]) {
    out[0] = ((abgr >> 0) & 0xFF) / 255.0f;
    out[1] = ((abgr >> 8) & 0xFF) / 255.0f;
    out[2] = ((abgr >> 16) & 0xFF) / 255.0f;
    out[3] = ((abgr >> 24) & 0xFF) / 255.0f;
}

inline uint32_t pack_col(float r, float g, float b, float a) {
    auto cl = [](float v) -> uint32_t {
        int iv = static_cast<int>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
        return static_cast<uint32_t>(iv);
    };
    return (cl(a) << 24) | (cl(b) << 16) | (cl(g) << 8) | cl(r);
}

inline float eval_progress(int64_t t_ns, int64_t start_ns, int64_t dur_ns, EaseType ease) {
    if (t_ns <= start_ns) return 0.0f;
    if (dur_ns <= 0) return 1.0f;
    double raw = std::clamp(static_cast<double>(t_ns - start_ns) / static_cast<double>(dur_ns), 0.0, 1.0);
    return static_cast<float>(eval_ease(ease, raw));
}

inline bool move_hits_floor(int32_t floor, int32_t start_floor, int32_t end_floor, int32_t gap_length) {
    if (floor < start_floor || floor > end_floor) return false;
    if (gap_length > 0 && ((floor - start_floor) % (1 + gap_length)) != 0) return false;
    return true;
}

}  // namespace ho::events
