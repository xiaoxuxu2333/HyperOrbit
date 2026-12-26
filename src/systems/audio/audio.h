#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>
#include "systems/track/chart.h"

class AudioEngine {
public:
    ~AudioEngine();

    bool init(const Chart& chart);
    void shutdown();

    // Offline 48kHz stereo mix to 16-bit PCM WAV for --render muxing
    bool render_mix_wav(const Chart& chart, const std::string& out_wav_path, double start_sec, double end_sec);

    // TrackColorType.Volume（scrVolumeTrackerFloat.cs）：1024 点 Blackman-Harris FFT 采样第 freq_bin 频点
    float sample_volume_tracker(double song_time_sec, int freq_bin = 20, float min_mul = 1.0f, float max_mul = 1.2f) const;

    void play();
    void pause();
    void toggle_pause();
    void restart();
    void seek_delta_sec(double delta_sec);
    void toggle_hitsound();

    bool is_paused() const { return paused_.load(std::memory_order_relaxed); }
    bool hitsound_enabled() const { return hitsound_on_.load(std::memory_order_relaxed); }
    int64_t get_time_ns() const;
    size_t music_frame_count() const { return music_pcm_.size() / 2; }

    // 诊断用：写游标 / 出声游标 / 音频线程填充次数，用来判断"时钟慢"是设备拉得慢还是线程被饿死
    int64_t diag_play_frame() const { return play_frame_.load(std::memory_order_relaxed); }
    int64_t diag_audible_frame() const { return audible_frame_.load(std::memory_order_relaxed); }
    int64_t diag_fill_calls() const { return fill_calls_.load(std::memory_order_relaxed); }
    int64_t diag_buffer_frames() const { return buf_frames_diag_.load(std::memory_order_relaxed); }

    // 跳转/重播计数器：每次 seek_delta_sec / restart 自增。
    // 渲染端用它区分"这一帧的时间跨度是玩家用方向键跳出来的"和"低帧率下一帧真的过去了这么多砖"——
    // 只有后者才算判定。之前靠"一帧跨 >64 块"猜，10fps 每帧 166 块会全被当跳转（见 docs\待做清单.md T19）。
    uint64_t seek_epoch() const { return seek_epoch_.load(std::memory_order_relaxed); }

private:
    void audio_thread_func();
    bool decode_song_ffmpeg(const std::string& song_path);
    void load_or_synth_sfx();
    void build_hit_frames(const Chart& chart);

    std::vector<float> music_pcm_; // interleaved stereo 48kHz float32
    std::vector<float> hit_pcm_;   // interleaved stereo 48kHz float32
    std::vector<float> ready_pcm_; // interleaved stereo 48kHz float32

    std::vector<int64_t> ready_frames_;
    std::vector<int64_t> hit_frames_;
    // HORB0023：SetHitsound / PlaySound
    std::vector<float> hit_gain_;            // 与 hit_frames_ 一一对应的增益
    std::vector<int8_t> hit_sound_;          // 与 hit_frames_ 一一对应的 HitSound 枚举下标（-1 = 默认）
    std::vector<std::vector<float>> hs_samples_;   // 原版 28 个击打音采样（assets\hitsounds）
    std::vector<int8_t> extra_hs_;           // PlaySound 用内置采样时的枚举下标
    std::vector<int64_t> extra_frames_;      // PlaySound 的时间点（采样帧）
    std::vector<uint16_t> extra_bank_;       // 0 = 内置击打音，1.. = banks_
    std::vector<float> extra_gain_;
    std::vector<std::vector<float>> banks_;  // 谱面目录里的自定义采样
    // 6.648：Pause 的 countdownTicks —— 暂停末尾那几下"倒数"击打
    //   SRC: scrConductor.cs:442-455（PlayHitTimes 里按 nextfloor.entryTime 反推、用当时的 HitSound/音量）。
    //   单独一条队列而不是塞进 extra_frames_：后者靠 lower_bound 假设有序，PlaySound 是文件顺序。
    std::vector<int64_t> tick_frames_;
    std::vector<float> tick_gain_;
    std::vector<int8_t> tick_hs_;
    // HORB0075：Hold 音效（0=StartFuse, 1=LoopFuse, 2=EndFuse, 3=MidFuse, 4=MidSingSing）
    struct HoldCue {
        int64_t start_f = 0;
        int64_t end_f = -1; // -1 = one-shot, >=0 = loop/stop at end_f
        float gain = 1.0f;
        uint8_t kind = 0;
    };
    std::vector<float> hold_sfx_[5];
    std::vector<HoldCue> hold_cues_;
    bool pseudo_bgm_mode_ = false;
    float song_gain_ = 0.85f;
    float song_pitch_ = 1.0f;
    int64_t countdown_frames_ = 0;
    int64_t music_start_frames_ = 0;
    int64_t offset_frames_ = 0;

    std::atomic<int64_t> play_frame_{0};    // write cursor in audio thread (0 = start of countdown)
    std::atomic<int64_t> audible_frame_{0}; // frame currently leaving DAC
    std::atomic<int64_t> audible_wall_ns_{0}; // ho::time::now_ns() when audible_frame_ was sampled
    mutable std::atomic<int64_t> last_time_ns_{0};
    std::atomic<bool> paused_{false};
    std::atomic<bool> hitsound_on_{true};
    std::atomic<bool> running_{false};
    std::atomic<int64_t> fill_calls_{0};
    std::atomic<int64_t> buf_frames_diag_{0};
    std::atomic<uint64_t> seek_epoch_{0};
    std::thread thread_;
};
