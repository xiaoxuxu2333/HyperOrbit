// systems/audio/audio.h — 音频系统对外接口：播放控制、采样加载、DSP 位置查询。
#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "systems/time/time.h"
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

    // 只装采样 + 排程，不打开音频设备（sys_gate 门禁用；init() 也走它，保持两条路径同源）
    //   auto_mode = 原版 `RDC.auto && seqID == 0`（scnGame.cs:1629）：true ⇒ fastTakeoff，跳过倒计时踩点。
    void prepare_schedule(const Chart& chart, bool auto_mode = false);
    // 排程诊断：让门禁能断言"倒数几下 / 换球几下 / 有没有被节流吃掉"这类看不见的量
    struct ScheduleDiag {
        size_t ready = 0;        // 倒计时踩点（= countdownTicks）
        size_t hits = 0;         // 常规击打
        size_t extras = 0;       // PlaySound
        size_t ticks = 0;        // Pause 的 countdownTicks 倒数
        size_t vehicles = 0;     // 换球音
        size_t holds = 0;        // Hold 音效 cue
        int64_t cymbal_frame = -1;
        float hit_mix_gain = 0.0f;
        int8_t default_hitsound = -1;
        bool pseudo_bgm = false;
        bool fast_takeoff = false;      // 自动播放跳倒计时（scnGame.cs:1629）
        float mix_master = 1.0f;        // AudioListener.volume = 0.5*(globalVolume/10)^2
        float mix_music = 1.0f;         // MusicVolume 总线（线性幅度）
        float mix_hitsounds = 1.0f;     // HitsoundsVolume 总线
        float mix_sfx = 1.0f;           // SfxVolume 总线（PlaySound 的 ConductorPlaySound 组）
        std::vector<int8_t> hit_sounds;   // 逐下生效音色（-1 = 关卡默认，6 = None 静音）
        std::vector<int64_t> hit_frames;
        std::vector<int64_t> extra_frames;
        std::vector<int64_t> ready_frames;
    };
    ScheduleDiag schedule_diag() const;
    static double hitsound_offset_sec(int hs);

    void play();
    void pause();
    void toggle_pause();
    void restart(int deaths = 0);
    void seek_delta_sec(double delta_sec);
    void toggle_hitsound();
    void set_checkpoint(int seq) { checkpoint_ = std::max(0, seq); }
    void set_song_volume_scale(float s) { song_vol_scale_.store(std::clamp(s, 0.0f, 1.0f), std::memory_order_relaxed); }
    void trigger_death_sfx(bool explode);
    // 6.739：PlaySound 的 tag 重放 —— 运行期即时起一路（音色/增益/变速/playDuration 与加载期排程同一套语义）。
    //   参数是 Chart::play_sound_events 的下标（已排序表），越界或静音项直接忽略。
    void trigger_play_sound(size_t chart_event_index);
    int64_t compute_start_frame(int deaths = 0) const;

    // 6.678：静默跑（HYPERORBIT_HIDDEN / HYPERORBIT_MUTE）把输出清零——设备照常拉时钟、DSP 与
    //   voices 一步不改，只是扬声器里没声音。故意不关设备：一关就退回墙钟外推，判定与音频门禁
    //   的口径会跟着变，帧时也就不能跟有声跑比了。
    void set_muted(bool m) { muted_.store(m, std::memory_order_relaxed); }
    bool muted() const { return muted_.load(std::memory_order_relaxed); }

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
    void build_hit_frames(const Chart& chart, bool auto_mode);

    // 原版混音链（Unity AudioMixer + AudioListener）：
    //   master = AudioListener.volume = 0.5*(globalVolume/10)^2（scrController.cs:2722-2726）
    //   其余总线：`SetMixerVolume` 把 0..1 换成 dB = (v−1)·20（>1 时 (v−1)·10、0 时 −80），
    //   取 10^(dB/20) 得线性幅度（RDUtils.cs:205-209）。默认全 10/10 ⇒ 各总线 0 dB = 1.0。
    //   原版归属：音乐 → MusicVolume；击打/踩点/镲/Hold/换球（hitSoundGroup=ConductorHitsounds）→ HitsoundsVolume；
    //   PlaySound（ConductorPlaySound）→ SfxVolume（组层级本身在 mixer 资产里，反编译子集看不到，按名称推断）；
    //   InterfaceVolume 是界面音（我方无）、WorldVolume 由 `worldBalanceVolume` 驱动且恒 1（scrConductor.cs:167/372）。
    struct MixerBus {
        float master = 0.5f;
        float music = 1.0f;
        float hitsounds = 1.0f;
        float sfx = 1.0f;
        float interface_ = 1.0f;
        float world = 1.0f;
    };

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
    // PlaySound 的另外三个量（ffxPlaySound.cs:63-84）：
    //   pitch → `audioSource.pitch`；offset(ms) → 排程提前 + 内置采样跳过开头；playDuration → 到点截断
    std::vector<float> extra_pitch_;         // 倍率（% / 100）
    std::vector<int64_t> extra_skip_;        // 起播时跳过采样开头的帧
    std::vector<int64_t> extra_dur_;         // 时长（采样帧），0 = 播完为止
    // 换球音（scrConductor.cs:522-527）：numPlanets 变化时 VehiclePositive/Negative × 0.6
    std::vector<int64_t> veh_frames_;
    std::vector<float> veh_gain_;
    std::vector<int8_t> veh_hs_;
    std::vector<float> hihat_pcm_;           // sndHat：倒计时踩点 + 暂停倒数（scrConductor.cs:657/840）
    std::vector<float> cymbal_pcm_;          // sndCymbalCrash：结束镲（scrConductor.cs:663）
    std::vector<float> death_pre_pcm_;       // sndPlanetPreExplosion（PlanetarySystem.cs:270）
    std::vector<float> death_exp_pcm_;       // sndPlanetExplosion（PlanetarySystem.cs:304）
    std::atomic<uint32_t> pending_ui_sfx_{0};
    // 6.739：PlaySound 的运行期单发通路。加载期排程表（extra_*）是有序 vector，音频线程按下标推进，
    //   不能从主线程插行；所以另开一条队列，音频线程每块 swap 出来直接起 voice。
    struct SoundCue { uint16_t bank = 0; int8_t hs = -1; float gain = 0.0f; float rate = 1.0f; int64_t dur_f = 0; };
    std::vector<SoundCue> sound_cues_;   // 与 chart.play_sound_events 一一对应（被跳过的项 gain=0）
    struct RtSfx { uint16_t bank = 0; int8_t hs = -1; float gain = 0.0f; float rate = 1.0f; int64_t dur_f = 0; };
    std::mutex rt_sfx_mu_;
    std::vector<RtSfx> rt_sfx_;
    int64_t cymbal_frame_ = -1;              // 末砖 entry（-1 = 无）
    // hit_mix_gain_ = Hitsounds 总线（含 master）× 关卡 hitSoundVolume：一下 sndHat / 结束镲的总增益
    //   （scrConductor.cs:657/663/840 的 `AudioManager.Play(..., hitSoundVolume)`）
    float hit_mix_gain_ = 1.0f;
    // 逐下击打用 Hitsounds 总线（master × HitsoundsVolume）；每一下再乘 SetHitsound 的音量状态
    float hits_bus_ = 1.0f;
    // PlaySound 走 SfxVolume 总线（master × SfxVolume）
    float sfx_gain_ = 1.0f;
    MixerBus mixer_{};
    bool fast_takeoff_ = false;              // = RDC.auto && seqID == 0（scnGame.cs:1629）
    int8_t default_hs_ = -1;                 // 关卡默认击打音（scrConductor.cs:409）
    std::vector<std::vector<float>> banks_;  // 谱面目录里的自定义采样
    // 6.648：Pause 的 countdownTicks —— 暂停末尾那几下"倒数"击打
    //   SRC: scrConductor.cs:442-455（PlayHitTimes 里按 nextfloor.entryTime 反推、采样固定 sndHat，
    //   音量取关卡 hitSoundVolume，见 scrConductor.cs:840）。
    //   单独一条队列而不是塞进 extra_frames_：后者靠 lower_bound 假设有序，PlaySound 是文件顺序。
    std::vector<int64_t> tick_frames_;
    std::vector<float> tick_gain_;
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
    float song_gain_ = 0.5f;
    float song_pitch_ = 1.0f;
    int64_t countdown_frames_ = 0;
    int64_t music_start_frames_ = 0;
    int64_t offset_frames_ = 0;
    int checkpoint_ = 0;
    int64_t checkpoint_start_frame_ = 0;
    std::atomic<float> song_vol_scale_{1.0f};
    std::atomic<int64_t> min_start_frame_{0};
    std::atomic<int> clock_mode_{0}; // 0=init, 1=wasapi, 2=fallback

    std::atomic<int64_t> play_frame_{0};    // write cursor in audio thread (0 = start of countdown)
    std::atomic<int64_t> audible_frame_{0}; // frame currently leaving DAC（缓冲级推算，做回退/诊断）
    std::atomic<int64_t> audible_wall_ns_{0}; // ho::time::now_ns() when audible_frame_ was sampled
    // 6.728：IAudioClock::GetPosition + QPC 补偿 + Seqlock 无锁发布（DspClockTracker 驱动）。
    mutable std::atomic<uint32_t> dsp_seq_{0};
    int64_t dsp_ns_ = 0;
    int64_t dsp_wall_ns_ = 0;
    uint64_t dsp_seek_ep_ = 0;
    bool dsp_extrap_ok_ = false;
    bool dsp_live_ = false;
    std::atomic<int64_t> dsp_pos_frames_{0};   // 设备侧累计已播帧（诊断）
    // 严格单写者：仅 init()（启动音频线程前）与 audio_thread_func() 可调用
    void publish_dsp_snap(const ho::time::DspClockTracker::Snapshot& snap, uint64_t seek_ep);
    ho::time::DspClockTracker::Snapshot read_dsp_snap(uint64_t* out_seek_ep = nullptr) const;
    mutable std::atomic<int64_t> last_time_ns_{0};
    std::atomic<bool> paused_{false};
    std::atomic<bool> hitsound_on_{true};
    std::atomic<bool> muted_{false};   // 6.678：静默跑（见 set_muted），只吞输出不动时钟
    std::atomic<bool> running_{false};
    std::atomic<int64_t> fill_calls_{0};
    std::atomic<int64_t> buf_frames_diag_{0};
    std::atomic<uint64_t> seek_epoch_{0};
    std::thread thread_;
};
