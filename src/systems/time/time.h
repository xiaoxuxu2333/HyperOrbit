#pragma once
// systems/time/time.h — 时间系统（6.561）：节拍换算、事件进度、单调时钟
//
// 原版里这三件事都在 scrConductor / scrMisc 上：BPM 与 song_pitch 决定每拍多少秒，
// 事件进度是 (t - start) / dur 再过缓动，墙上时钟是 songposition 的驱动源。
// 我方把它们收在这里，chart.cpp 建砖、事件求值、主循环都调这一份。
#include <algorithm>
#include <cmath>
#include <cstdint>

#include "easing.h"

namespace ho::time {

// 每拍秒 / 每拍纳秒（原版 song.pitch 口径）：60 / (|bpm| * pitch)。
// **全工程唯一实现**（6.640）：砖时轴、事件 angleOffset 与时长、动画 lead/dur、倒计时节拍、
// 相机跟拍、音频 hold 中段音都走这一式。|bpm| 夹到 1e-6 只为除零兜底（SetSpeed 能给 0），
// pitch 的下限由 pitch_mul() 统一给。调用点各自保留原有的 llround / 截断语义。
inline double beat_s(double bpm, double pitch_mul_) {
    return 60.0 / (std::max(1e-6, std::abs(bpm)) * pitch_mul_);
}
inline double beat_ns(double bpm, double pitch_mul_) { return beat_s(bpm, pitch_mul_) * 1e9; }

// 歌曲 pitch 的唯一下限（6.640）：原版既无上限也没有 10% 下限（那个下限已在真值对齐时取消），
// 这里只做除零兜底。所有拿 song_pitch 算时间的调用点都必须过这一层。
inline double pitch_mul(float song_pitch) { return std::max(1e-4, static_cast<double>(song_pitch)); }

// 事件进度：t 落在 [start, start+dur] 的比例再过缓动。
// 6.561 之前叫 ho::events::eval_progress（调用点全部保持原名，见 events\ev_common.h 的 using 行）。
// 原版语义（scrVfxPlus.cs:217 + ffxPlusBase.cs:125 ScrubToTime）：
//   t < start 立刻 0；t >= start 且 dur <= 0 立刻 1（包含 t == start）；否则 (t - start) / dur 过缓动。
inline float eval_progress(int64_t t_ns, int64_t start_ns, int64_t dur_ns, EaseType ease) {
    if (t_ns < start_ns) return 0.0f;
    if (dur_ns <= 0) return 1.0f;
    if (t_ns == start_ns) return 0.0f;
    double raw = std::clamp(static_cast<double>(t_ns - start_ns) / static_cast<double>(dur_ns), 0.0, 1.0);
    return static_cast<float>(eval_ease(ease, raw));
}

// 倒计时时长：countdown_ticks 拍 × 每拍秒。bpm 先被 song_pitch 拉伸（原版 song.pitch 口径）。
int64_t countdown_ns(double bpm, double pitch_mul, double countdown_ticks);

// 一块砖的扫过时长：扫过角度 / 180 拍 + hold（2 拍/格）+ pause，再乘每拍秒。
// deg_swept 是带旋向的几何扫角；hold_length < 0 表示非 Hold 砖。
int64_t sweep_step_ns(double deg_swept, double bpm, double pitch_mul, int32_t hold_length, double pause_beats);

// 单调时钟（ns）。不受系统时间调整影响，主循环/视频帧/音频对齐共用这一个基准。
int64_t now_ns();

// 无 Win32/WASAPI 依赖的 DSP 时钟状态机（6.728）：
//   把设备累计已播帧（pos/clock_freq）+ 硬件采样年龄（qpc_age_ns）+ 写入流帧数（cum_written）
//   映射为此刻 DAC 上的引擎时间（ns）与外推锚点，消除 +1 缓冲超前、暂停泄漏及 10ms 阶梯顿挫。
struct DspClockTracker {
    struct Snapshot {
        int64_t base_ns = 0;
        int64_t wall_ns = 0;
        bool extrap_ok = false;
        bool live = false;
    };

    int32_t sample_rate = 48000;
    int64_t cum_written = 0;
    bool seg_active = false;
    int64_t seg_stream_f = 0;
    int64_t seg_engine_f = 0;
    int64_t written_end_f = 0;
    int64_t frozen_engine_f = 0;
    bool has_last_pos = false;
    uint64_t last_raw_pos = 0;

    explicit DspClockTracker(int32_t sr = 48000) : sample_rate(sr > 0 ? sr : 48000) {}

    static int64_t frame_to_ns(int64_t f, int32_t sr) {
        const int64_t s = (sr > 0) ? static_cast<int64_t>(sr) : 48000LL;
        return (f / s) * 1000000000LL + ((f % s) * 1000000000LL) / s;
    }

    int64_t frame_to_ns(int64_t f) const { return frame_to_ns(f, sample_rate); }

    void reset(int64_t start_engine_f);
    void on_silence_written(int64_t avail_f, int64_t freeze_engine_f);
    void on_audio_block_begin(int64_t cur_engine_f, int64_t avail_f, bool discontinuity);
    void on_audio_block_end(int64_t avail_f);
    bool on_device_sample(uint64_t raw_pos, uint64_t clock_freq, int64_t now_wall_ns,
                          int64_t qpc_age_ns, Snapshot& out_snap);

    static int64_t extrapolate(const Snapshot& s, int64_t now_wall_ns, bool paused, int64_t min_ns);
};

}  // namespace ho::time
