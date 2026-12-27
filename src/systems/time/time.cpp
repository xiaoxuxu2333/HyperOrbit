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

void DspClockTracker::reset(int64_t start_engine_f) {
    seg_active = false;
    frozen_engine_f = start_engine_f;
    written_end_f = start_engine_f;
    has_last_pos = false;
}

void DspClockTracker::on_silence_written(int64_t avail_f, int64_t freeze_engine_f) {
    cum_written += avail_f;
    seg_active = false;
    frozen_engine_f = freeze_engine_f;
    has_last_pos = false;
}

void DspClockTracker::on_audio_block_begin(int64_t cur_engine_f, int64_t avail_f, bool discontinuity) {
    if (!seg_active || discontinuity) {
        seg_active = true;
        seg_stream_f = cum_written;
        seg_engine_f = cur_engine_f;
        frozen_engine_f = cur_engine_f;
        has_last_pos = false;
    }
    written_end_f = cur_engine_f + avail_f;
}

void DspClockTracker::on_audio_block_end(int64_t avail_f) {
    cum_written += avail_f;
}

bool DspClockTracker::on_device_sample(uint64_t raw_pos, uint64_t clock_freq, int64_t now_wall_ns,
                                       int64_t qpc_age_ns, Snapshot& out_snap) {
    if (clock_freq == 0) return false;
    if (!seg_active) {
        out_snap = {frame_to_ns(frozen_engine_f), 0, false, true};
        return true;
    }
    const double dev_f = (static_cast<double>(raw_pos) / static_cast<double>(clock_freq)) *
                         static_cast<double>(sample_rate);
    if (dev_f < static_cast<double>(seg_stream_f)) {
        out_snap = {frame_to_ns(seg_engine_f), 0, false, true};
        return true;
    }
    if (has_last_pos && raw_pos == last_raw_pos) {
        return false;
    }
    if (dev_f > static_cast<double>(cum_written) + static_cast<double>(sample_rate) * 0.5) {
        seg_stream_f = static_cast<int64_t>(std::llround(dev_f));
        seg_engine_f = written_end_f;
    }
    const double ef_d = static_cast<double>(seg_engine_f) + (dev_f - static_cast<double>(seg_stream_f));
    const int64_t min_ns = frame_to_ns(seg_engine_f);
    const int64_t max_ns = frame_to_ns(written_end_f);
    const int64_t ef_ns = std::clamp(
        static_cast<int64_t>(std::llround(ef_d * 1e9 / static_cast<double>(sample_rate))),
        min_ns, max_ns);
    const int64_t age = std::clamp<int64_t>(qpc_age_ns, 0LL, 40000000LL);
    const int64_t sample_wall_ns = now_wall_ns - age;
    has_last_pos = true;
    last_raw_pos = raw_pos;
    out_snap = {ef_ns, sample_wall_ns, true, true};
    return true;
}

int64_t DspClockTracker::extrapolate(const Snapshot& s, int64_t now_wall_ns, bool paused, int64_t min_ns) {
    int64_t ns = s.base_ns;
    if (!paused && s.extrap_ok && s.wall_ns > 0) {
        const int64_t dt = std::clamp<int64_t>(now_wall_ns - s.wall_ns, 0LL, 40000000LL);
        ns = s.base_ns + dt;
    }
    return std::max(min_ns, ns);
}

}  // namespace ho::time
