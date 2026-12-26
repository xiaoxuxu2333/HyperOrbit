#pragma once
// 事件求值共用的小工具：vfx.cpp 与 src\events\*.cpp 共用同一份实现，别各写一份。
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "easing.h"
#include "systems/time/time.h"

namespace ho::events {

// 6.561：事件进度（时间语义）归时间系统，实现只有一份 —— systems\time\time.h 的 ho::time::eval_progress。
//   src\events\ 下各事件 TU 仍按 eval_progress(...) 调用，这里只做名字传递，不另写实现。
using ho::time::eval_progress;

// 6.644：事件补间起算点 = 事件时刻本身，**没有延迟**（此前 6.547 的 +25 ms 已撤销）。
//   6.547 的反解证据取自 InCubic（dur=0.6316）的 scale 曲线：InCubic 在 u<0.1 段值 <1e-3，
//   与真值 dump 的量化噪声同量级，反解出的 t0 系统性偏晚 → 误判出 27 ms 延迟。
//   6.644 改用 Linear 的 rotation 曲线（temp\rotp_truth2，60fps，斜率 360°/s，信噪比高）：
//   t0=2.0000（事件帧）时 t≥2.1 段残差恒 0.00°（21 帧全中）、整段 max 6.00°；
//   t0=2.0250（旧常量）时 t≥2.1 段 max 9.00°、mean 2.40°。
//   换色通道同理（temp\rec_truth4）：t=2.5000 事件帧 sr_g=1.0000 → 2.5167=0.9830 → 2.5333=0.9670，t0=2.5000±1 ms。
//   保留常量名与结构以便回退；值为 0 即「当帧起算」。
inline constexpr int64_t kMoveStartLatencyNs = 0;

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

inline bool move_hits_floor(int32_t floor, int32_t start_floor, int32_t end_floor, int32_t gap_length) {
    if (floor < start_floor || floor > end_floor) return false;
    if (gap_length > 0 && ((floor - start_floor) % (1 + gap_length)) != 0) return false;
    return true;
}

}  // namespace ho::events
