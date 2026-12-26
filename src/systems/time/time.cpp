// systems/time/time.cpp — 时间系统的三支实现（6.561）
//   countdown_ns / sweep_step_ns 是 chart.cpp 建砖循环里的算式**原样外提**：
//   6.561 之前写在 systems\track\chart.cpp:3217 与 3298-3305，逐位一致（143 帧对拍 different=0）。
#include "systems/time/time.h"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace ho::time {

int64_t countdown_ns(double bpm, double pitch_mul, double countdown_ticks) {
    // SRC: scrConductor.countdown / 原 chart.cpp:3217
    //   ticks * (60 / (bpm * pitch)) * 1e9，直接截断成 int64（不 round）
    // 6.640：每拍秒归 beat_s()（唯一实现），乘 1e9 留在外面 —— 与老算式同序，逐位一致；
    //   顺带补上 bpm=0 的除零兜底（老式直接 inf → int64 未定义，与同文件 sweep_step_ns 不一致）。
    return static_cast<int64_t>(countdown_ticks * beat_s(bpm, pitch_mul) * 1e9);
}

int64_t sweep_step_ns(double deg_swept, double bpm, double pitch_mul, int32_t hold_length, double pause_beats) {
    // SRC: scrLevelMaker 的 entryTime 累加 / 原 chart.cpp:3298-3305
    //   bpm 夹到 >= 1e-6（SetSpeed 可能给 0）；每拍秒 = 60 / (bpm * pitch)；
    //   附加拍 = Hold(2 拍/格，仅 > 0) + Pause；最后 llround 到 ns
    const double beat_s_ = beat_s(bpm, pitch_mul);
    const double extra_beats =
        (hold_length > 0 ? static_cast<double>(hold_length) * 2.0 : 0.0) + pause_beats;
    return static_cast<int64_t>(std::llround(((deg_swept / 180.0) + extra_beats) * beat_s_ * 1e9));
}

int64_t now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

}  // namespace ho::time
