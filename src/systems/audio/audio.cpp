// systems/audio/audio.cpp — 音乐解码播放 + 打击音 + 混音总线（DSP 时钟来源）。
#include "systems/audio/audio.h"

#include "assets.h"
#include "config.h"
#include "systems/time/time.h"
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <unordered_map>

namespace {

constexpr int SAMPLE_RATE = 48000;
constexpr int CHANNELS = 2;

// SRC: RDUtils.cs:205-209 `SetMixerVolume` —— 滑条值（0..1）先换成 dB：
//   v > 1 ⇒ (v−1)·10；v > 0 ⇒ (v−1)·20；v = 0 ⇒ −80 dB。总线增益 = 10^(dB/20)。
//   所以满刻度 1.0 ⇒ 0 dB ⇒ 1.0，半格 0.5 ⇒ −10 dB ⇒ 0.316，不是线性。
float mixer_amp(double linear01) {
    const double db = (linear01 > 1.0) ? (linear01 - 1.0) * 10.0
                                       : (linear01 > 0.0 ? (linear01 - 1.0) * 20.0 : -80.0);
    return static_cast<float>(std::pow(10.0, db / 20.0));
}

std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), w.data(), len);
    return w;
}

bool load_wav_pcm_w(const std::wstring& wpath, std::vector<float>& out) {
    FILE* f = _wfopen(wpath.c_str(), L"rb");
    if (!f) return false;

    uint8_t hdr[12]{};
    if (std::fread(hdr, 1, 12, f) != 12 || std::memcmp(hdr, "RIFF", 4) != 0 || std::memcmp(hdr + 8, "WAVE", 4) != 0) {
        std::fclose(f);
        return false;
    }

    uint16_t audio_fmt = 0, ch = 0, bps = 0;
    uint32_t sr = 0;
    bool got_fmt = false;

    while (!std::feof(f)) {
        char id[4]{};
        uint32_t sz = 0;
        if (std::fread(id, 1, 4, f) != 4 || std::fread(&sz, 4, 1, f) != 1) break;
        if (std::memcmp(id, "fmt ", 4) == 0 && sz >= 16) {
            uint8_t fmt_buf[40]{};
            size_t r = std::min<size_t>(sz, sizeof(fmt_buf));
            std::fread(fmt_buf, 1, r, f);
            if (sz > r) std::fseek(f, static_cast<long>(sz - r), SEEK_CUR);
            std::memcpy(&audio_fmt, fmt_buf + 0, 2);
            std::memcpy(&ch, fmt_buf + 2, 2);
            std::memcpy(&sr, fmt_buf + 4, 4);
            std::memcpy(&bps, fmt_buf + 14, 2);
            got_fmt = true;
        } else if (std::memcmp(id, "data", 4) == 0 && got_fmt && sr > 0 && (ch == 1 || ch == 2)) {
            if (audio_fmt == 1 && bps == 16) {
                std::vector<int16_t> raw(sz / 2);
                std::fread(raw.data(), 2, raw.size(), f);
                size_t frames = raw.size() / ch;
                // 原版采样多为 44.1kHz，这里做线性重采样到 SAMPLE_RATE（48000）
                if (sr == static_cast<uint32_t>(SAMPLE_RATE)) {
                    out.resize(frames * 2);
                    for (size_t i = 0; i < frames; ++i) {
                        float l = raw[i * ch] / 32768.0f;
                        float r = (ch == 2 ? raw[i * 2 + 1] : raw[i]) / 32768.0f;
                        out[i * 2 + 0] = l;
                        out[i * 2 + 1] = r;
                    }
                } else {
                    const double ratio = static_cast<double>(SAMPLE_RATE) / static_cast<double>(sr);
                    const size_t oframes = static_cast<size_t>(frames * ratio);
                    out.resize(oframes * 2);
                    for (size_t i = 0; i < oframes; ++i) {
                        double sp = static_cast<double>(i) / ratio;
                        size_t i0 = static_cast<size_t>(sp);
                        size_t i1 = std::min(i0 + 1, frames ? frames - 1 : 0);
                        float frac = static_cast<float>(sp - static_cast<double>(i0));
                        if (i0 >= frames) i0 = i1 = frames ? frames - 1 : 0;
                        auto samp = [&](size_t fi, int c) {
                            return raw[fi * ch + (ch == 2 ? c : 0)] / 32768.0f;
                        };
                        float l = samp(i0, 0) * (1.0f - frac) + samp(i1, 0) * frac;
                        float r = samp(i0, ch == 2 ? 1 : 0) * (1.0f - frac) + samp(i1, ch == 2 ? 1 : 0) * frac;
                        out[i * 2 + 0] = l;
                        out[i * 2 + 1] = r;
                    }
                }
                std::fclose(f);
                return true;
            }
            break;
        } else {
            std::fseek(f, static_cast<long>(sz), SEEK_CUR);
        }
    }
    std::fclose(f);
    return false;
}

bool load_wav_pcm(const std::string& path, std::vector<float>& out) {
    return load_wav_pcm_w(utf8_to_wide(path), out);
}

// 按 assets 查找根取命中音（exe_dir\.. → exe_dir → 嵌入包释放目录 → D:\HyperOrbit）。
bool load_wav_asset(const std::string& rel_utf8, std::vector<float>& out) {
    std::wstring w = assets::find_rel(utf8_to_wide(rel_utf8).c_str());
    return !w.empty() && load_wav_pcm_w(w, out);
}

void synth_click(std::vector<float>& out, double freq, double dur_sec, float amp) {
    size_t frames = static_cast<size_t>(SAMPLE_RATE * dur_sec);
    out.resize(frames * 2);
    for (size_t i = 0; i < frames; ++i) {
        double t = static_cast<double>(i) / SAMPLE_RATE;
        double env = std::exp(-t * 45.0);
        float v = static_cast<float>(std::sin(2.0 * 3.14159265358979323846 * freq * t) * env * amp);
        out[i * 2 + 0] = v;
        out[i * 2 + 1] = v;
    }
}

constexpr size_t kPartLen = 1024;
constexpr size_t kFftN = 2048;

struct Fft2048Plan {
    uint16_t bitrev[kFftN]{};
    float tw_fwd_re[kFftN]{};
    float tw_fwd_im[kFftN]{};
    float tw_inv_re[kFftN]{};
    float tw_inv_im[kFftN]{};

    Fft2048Plan() {
        for (size_t i = 0; i < kFftN; ++i) {
            size_t x = i, r = 0;
            for (int b = 0; b < 11; ++b) {
                r = (r << 1) | (x & 1u);
                x >>= 1;
            }
            bitrev[i] = static_cast<uint16_t>(r);
        }
        constexpr double kPi = 3.14159265358979323846;
        size_t off = 0;
        for (size_t len = 2; len <= kFftN; len <<= 1) {
            const size_t half = len >> 1;
            const double ang = -2.0 * kPi / static_cast<double>(len);
            for (size_t j = 0; j < half; ++j) {
                const double c = std::cos(ang * static_cast<double>(j));
                const double s = std::sin(ang * static_cast<double>(j));
                tw_fwd_re[off + j] = static_cast<float>(c);
                tw_fwd_im[off + j] = static_cast<float>(s);
                tw_inv_re[off + j] = static_cast<float>(c);
                tw_inv_im[off + j] = static_cast<float>(-s);
            }
            off += half;
        }
    }

    void exec(float* re, float* im, bool inverse) const {
        for (size_t i = 0; i < kFftN; ++i) {
            const size_t j = bitrev[i];
            if (i < j) {
                std::swap(re[i], re[j]);
                std::swap(im[i], im[j]);
            }
        }
        const float* tw_re = inverse ? tw_inv_re : tw_fwd_re;
        const float* tw_im = inverse ? tw_inv_im : tw_fwd_im;
        size_t off = 0;
        for (size_t len = 2; len <= kFftN; len <<= 1) {
            const size_t half = len >> 1;
            for (size_t i = 0; i < kFftN; i += len) {
                for (size_t j = 0; j < half; ++j) {
                    const size_t u_idx = i + j;
                    const size_t v_idx = u_idx + half;
                    const float wr = tw_re[off + j];
                    const float wi = tw_im[off + j];
                    const float vr = re[v_idx] * wr - im[v_idx] * wi;
                    const float vi = re[v_idx] * wi + im[v_idx] * wr;
                    re[v_idx] = re[u_idx] - vr;
                    im[v_idx] = im[u_idx] - vi;
                    re[u_idx] += vr;
                    im[u_idx] += vi;
                }
            }
            off += half;
        }
        if (inverse) {
            constexpr float inv_n = 1.0f / static_cast<float>(kFftN);
            for (size_t i = 0; i < kFftN; ++i) {
                re[i] *= inv_n;
                im[i] *= inv_n;
            }
        }
    }
};

} // namespace

AudioEngine::~AudioEngine() {
    shutdown();
}

bool AudioEngine::decode_song_ffmpeg(const std::string& song_path) {
    std::wstring exe = assets::find_tool(L"ffmpeg.exe");

    std::wstring song_w = utf8_to_wide(song_path);
    std::wstring cmdline = L"\"" + exe + L"\" -v quiet -i \"" + song_w + L"\" -f f32le -ac 2 -ar 48000 -";

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    HANDLE hRead = nullptr, hWrite = nullptr;
    if (!CreatePipe(&hRead, &hWrite, &sa, 0)) {
        std::fprintf(stderr, "[Audio] CreatePipe failed\n");
        return false;
    }
    SetHandleInformation(hRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.hStdOutput = hWrite;
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);
    si.wShowWindow = SW_HIDE;

    PROCESS_INFORMATION pi{};
    BOOL ok = CreateProcessW(nullptr, cmdline.data(), nullptr, nullptr, TRUE,
                             CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(hWrite);

    if (!ok) {
        CloseHandle(hRead);
        std::fprintf(stderr, "[Audio] CreateProcessW failed for ffmpeg (err=%lu)\n", GetLastError());
        return false;
    }

    uint8_t buf[65536];
    std::vector<uint8_t> raw_bytes;
    raw_bytes.reserve(32 * 1024 * 1024);
    DWORD bytes_read = 0;
    while (ReadFile(hRead, buf, sizeof(buf), &bytes_read, nullptr) && bytes_read > 0) {
        raw_bytes.insert(raw_bytes.end(), buf, buf + bytes_read);
    }
    CloseHandle(hRead);

    WaitForSingleObject(pi.hProcess, INFINITE);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    size_t float_count = raw_bytes.size() / sizeof(float);
    float_count -= (float_count % 2);
    if (float_count > 0) {
        music_pcm_.resize(float_count);
        std::memcpy(music_pcm_.data(), raw_bytes.data(), float_count * sizeof(float));
    }

    std::printf("[Audio] Decoded BGM: %zu frames (%.2fs) from %s\n",
                music_pcm_.size() / 2,
                (music_pcm_.size() / 2) / static_cast<double>(SAMPLE_RATE),
                song_path.c_str());
    return !music_pcm_.empty();
}

void AudioEngine::load_or_synth_sfx() {
    // 兜底顺序：assets 包里的 Kick.wav → 相对 CWD 的 sounds\hit.wav（临时替换用）→ 合成点击音。
    // 6.674：删掉原先那条写死盘符的私人目录兜底（D:\A Dance of Python and C++\sounds\...），
    //        换机器必失效，而且把开发者的私有路径烧进 exe。
    if (!load_wav_asset("hitsounds\\Kick.wav", hit_pcm_) &&
        !load_wav_pcm("sounds\\hit.wav", hit_pcm_)) {
        synth_click(hit_pcm_, 1200.0, 0.06, 0.55f);
    }
    if (!load_wav_pcm("sounds\\ready.wav", ready_pcm_)) {
        synth_click(ready_pcm_, 880.0, 0.08, 0.6f);
    }
    // 原版 28 个击打音采样（与 HitSound 枚举顺序一致），缺哪个就回落到默认击打音
    static const char* kHsNames[] = {
        "Hat", "Kick", "Shaker", "Sizzle", "Chuck", "ShakerLoud", "None", "Hammer",
        "KickChroma", "SnareAcoustic2", "Sidestick", "Stick", "ReverbClack", "Squareshot",
        "PowerDown", "PowerUp", "KickHouse", "KickRupture", "HatHouse", "SnareHouse",
        "SnareVapor", "ClapHit", "ClapHitEcho", "ReverbClap", "FireTile", "IceTile",
        "VehiclePositive", "VehicleNegative",
    };
    constexpr int kCount = static_cast<int>(sizeof(kHsNames) / sizeof(kHsNames[0]));
    hs_samples_.assign(kCount, {});
    int loaded = 0;
    for (int i = 0; i < kCount; ++i) {
        if (std::strcmp(kHsNames[i], "None") == 0) continue;   // None = 静音
        const std::string name = kHsNames[i];
        std::vector<float> pcm;
        if (load_wav_asset("hitsounds\\" + name + ".wav", pcm)) {
            hs_samples_[i] = std::move(pcm);
            ++loaded;
        }
    }
    std::printf("[Audio] hitsound samples loaded: %d/%d\n", loaded, kCount - 1);

    static const char* kHoldSfxNames[5] = {
        "sndHeldbeatStartFuse", "sndHeldbeatLoopFuse", "sndHeldbeatEndFuse",
        "sndHeldbeatMidFuse", "sndHeldbeatMidSingSing"
    };
    for (int i = 0; i < 5; ++i) {
        hold_sfx_[i].clear();
        const std::string name = kHoldSfxNames[i];
        load_wav_asset("hitsounds\\" + name + ".wav", hold_sfx_[i]);
    }

    // 踩点音 = 原版 "sndHat"（scrConductor.cs:657 倒计时 / :840 暂停倒数）。
    //   AudioManager 的采样名规则是 "snd" + HitSound ⇒ HitSound.Hat 的采样 assets\hitsounds\Hat.wav。
    //   原来借 ready.wav / 880 Hz 合成点击，音色与原版不符。
    hihat_pcm_.clear();
    if (!hs_samples_.empty() && !hs_samples_[0].empty()) {
        hihat_pcm_ = hs_samples_[0];
    } else {
        hihat_pcm_ = ready_pcm_;
    }
    // 结束镲 sndCymbalCrash（scrConductor.cs:663）：原版是独立 clip、不在 28 个击打音里，
    //   仓库里暂无该素材 —— 丢进 assets\hitsounds\sndCymbalCrash.wav 即自动生效，缺失则静音。
    cymbal_pcm_.clear();
    if (!load_wav_asset("hitsounds\\sndCymbalCrash.wav", cymbal_pcm_)) {
        std::fprintf(stderr, "[Audio] sndCymbalCrash.wav 缺失：结束镲静音（scrConductor.cs:663）\n");
    }
    death_pre_pcm_.clear();
    death_exp_pcm_.clear();
    load_wav_asset("hitsounds\\sndPlanetPreExplosion.wav", death_pre_pcm_);
    load_wav_asset("hitsounds\\sndPlanetExplosion.wav", death_exp_pcm_);
}

// 6.739：PlaySound 的 tag 重放。只往运行期队列里塞一条，音频线程下一块就会起 voice；
//   静音/被跳过的源事件（volume<=0 / pitch<=0 / 音色为 None）在加载期就已经是 gain=0，这里直接丢掉。
void AudioEngine::trigger_play_sound(size_t chart_event_index) {
    if (chart_event_index >= sound_cues_.size()) return;
    const SoundCue& cue = sound_cues_[chart_event_index];
    if (cue.gain <= 0.0f) return;
    RtSfx r{};
    r.bank = cue.bank;
    r.hs = cue.hs;
    r.gain = cue.gain;
    r.rate = cue.rate;
    r.dur_f = cue.dur_f;
    std::lock_guard<std::mutex> lk(rt_sfx_mu_);
    rt_sfx_.push_back(r);
}

void AudioEngine::trigger_death_sfx(bool explode) {
    pending_ui_sfx_.fetch_or(explode ? 2u : 1u, std::memory_order_release);
}

double AudioEngine::hitsound_offset_sec(int hs) {
    // SRC: resources.assets path_id=12453 @0x12E8 (RDConstants.hitSoundOffsetsArray, 8 条)
    switch (hs) {
    case 2:  return 0.015;   // Shaker
    case 5:  return 0.015;   // ShakerLoud
    case 7:  return 0.030;   // Hammer
    case 11: return 0.021;   // Stick
    case 13: return 0.050;   // Squareshot
    case 21: return 0.036;   // ClapHit
    case 22: return 0.116;   // ClapHitEcho
    case 23: return 0.026;   // ReverbClap
    default: return 0.0;
    }
}

void AudioEngine::build_hit_frames(const Chart& chart, bool auto_mode) {
    countdown_frames_ = static_cast<int64_t>((chart.countdown_ns / 1e9) * SAMPLE_RATE);
    music_start_frames_ = chart.settings.separate_countdown_time ? countdown_frames_ : 0;
    offset_frames_ = static_cast<int64_t>((chart.settings.offset_ms / 1000.0) * SAMPLE_RATE);

    // 混音链（原版 Unity AudioMixer + AudioListener，见 audio.h 的 MixerBus 注释）
    const EngineConfig& cfg = EngineConfig::get();
    const double gv = std::clamp(cfg.vol_global, 0.0, 10.0) * 0.1;
    mixer_.master = static_cast<float>(0.5 * gv * gv);   // AudioListener.volume（scrController.cs:2722-2726）
    mixer_.music = mixer_amp(std::clamp(cfg.vol_music, 0.0, 10.0) * 0.1);
    mixer_.hitsounds = mixer_amp(std::clamp(cfg.vol_hits, 0.0, 10.0) * 0.1);
    mixer_.sfx = mixer_amp(std::clamp(cfg.vol_sfx, 0.0, 10.0) * 0.1);
    mixer_.interface_ = mixer_amp(std::clamp(cfg.vol_iface, 0.0, 10.0) * 0.1);
    mixer_.world = mixer_amp(1.0);                        // worldBalanceVolume 恒 1（scrConductor.cs:167/372）
    hits_bus_ = mixer_.master * mixer_.hitsounds;
    sfx_gain_ = mixer_.master * mixer_.sfx;
    // scrConductor.cs:405-410 `song.volume = volume*0.01` ⇒ 音乐 = master × MusicVolume 总线 × 关卡 volume
    song_gain_ = mixer_.master * mixer_.music * std::clamp(chart.settings.song_volume, 0.0f, 2.0f);
    // scnGame.cs:1629 `forceNoCountdown = (fastTakeoff = RDC.auto && seqID == 0)`：
    //   scrConductor.cs:648 `if (!fastTakeoff)` 才排倒计时踩点 ⇒ 自动播放整段没有 3-2-1 的 sndHat。
    fast_takeoff_ = auto_mode;

    const size_t PLAY = chart.playable();          // 6.305：全部砖都可击打（不再有补的终点砖）
    int cp = 0;
    if (checkpoint_ > 0 && PLAY > 1) {
        cp = std::min<int>(checkpoint_, static_cast<int>(PLAY - 1));
        if (static_cast<size_t>(cp) + 1 < PLAY &&
            chart.tiles[static_cast<size_t>(cp)].is_midspin &&
            chart.tiles[static_cast<size_t>(cp)].planets > 2) {
            ++cp;
        }
    }

    ready_frames_.clear();
    const int ticks = chart.settings.countdown_ticks;
    const double pm = ho::time::pitch_mul(chart.settings.song_pitch);
    if (cp > 0) {
        const Tile& cpt = chart.tiles[static_cast<size_t>(cp)];
        const double beat_cp = ho::time::beat_s(cpt.bpm, pm);
        const double entry_after_s = static_cast<double>(cpt.t_ns) * 1e-9 +
                                     (cpt.extra_beats > 0.0f ? static_cast<double>(cpt.extra_beats) * beat_cp : 0.0);
        int pre_ticks = 4;
        if (cpt.pause_ticks > 1 && cpt.extra_beats >= static_cast<float>(cpt.pause_ticks)) {
            pre_ticks = cpt.pause_ticks;
        }
        const double min_t = chart.settings.separate_countdown_time
                                 ? (static_cast<double>(chart.countdown_ns) * 1e-9)
                                 : 0.0;
        const double cp_start_s = std::max(entry_after_s - (auto_mode ? 0.0 : beat_cp * pre_ticks), min_t);
        checkpoint_start_frame_ = static_cast<int64_t>(std::llround(cp_start_s * SAMPLE_RATE));
        if (!fast_takeoff_ && ticks > 0) {
            const size_t ref_idx = (static_cast<size_t>(cp) + 1 < PLAY) ? static_cast<size_t>(cp) + 1 : static_cast<size_t>(cp);
            const double ref_s = static_cast<double>(chart.tiles[ref_idx].t_ns) * 1e-9;
            const double step_s = ho::time::beat_s(cpt.bpm * (static_cast<double>(cpt.planets) * 0.5), pm);
            for (int k = 0; k < ticks; ++k) {
                const double rt = ref_s - static_cast<double>(ticks - k) * step_s;
                if (rt >= cp_start_s - 1e-6) {
                    ready_frames_.push_back(static_cast<int64_t>(std::llround(rt * SAMPLE_RATE)));
                }
            }
        }
    } else {
        checkpoint_start_frame_ = 0;
        if (!fast_takeoff_ && ticks > 0) {
            for (int k = 0; k < ticks; ++k) {
                ready_frames_.push_back((countdown_frames_ * k) / ticks);
            }
        }
    }

    double dur_s = std::max(1.0, static_cast<double>(chart.total_duration_ns) / 1e9);
    double density = static_cast<double>(PLAY) / dur_s;
    pseudo_bgm_mode_ = chart.settings.song_filename.empty() && (density > 300.0);
    // 跳过 6.312 起始垫砖 tiles[0]（t=0, dt=0），避免倒计时 0.0s 处误触发击打音
    const size_t HIT_BEGIN = (cp > 0)
                                 ? std::min(static_cast<size_t>(cp) + 1, chart.tiles.size())
                                 : ((chart.tiles.size() > 1 && chart.tiles[0].t_ns == 0 && chart.tiles[0].dt_ns == 0) ? 1 : 0);
    const size_t HIT_END = chart.tiles.size();

    hit_frames_.clear();
    hit_gain_.clear();
    hit_sound_.clear();
    extra_frames_.clear();
    sound_cues_.clear();
    extra_bank_.clear();
    extra_gain_.clear();
    extra_hs_.clear();
    extra_pitch_.clear();
    extra_skip_.clear();
    extra_dur_.clear();
    banks_.clear();
    hold_cues_.clear();
    // SetHitsound / SetHoldsound：按事件时间表取每一下的采样与音量（真采样，不再靠增益近似音色）
    const float base_hs_vol = std::clamp(chart.settings.hitsound_volume, 0.0f, 2.0f);
    // 一下 sndHat 的总增益 = Hitsounds 总线 × 关卡 hitSoundVolume（原版就是这两层，没有第三层"混音余量"）。
    //   以前写死 0.45 并把关卡音量同时算进 hit_gain_[i]，hitSoundVolume≠100% 时会被平方。
    hit_mix_gain_ = hits_bus_ * base_hs_vol;
    // SRC: scrConductor.cs:409 `hitSound = levelData.hitsound` —— 关卡默认击打音（没写就是 Kick）
    default_hs_ = (chart.settings.default_hitsound >= 0 &&
                   chart.settings.default_hitsound < static_cast<int16_t>(hs_samples_.size()))
                      ? static_cast<int8_t>(chart.settings.default_hitsound)
                      : static_cast<int8_t>(-1);
    // SRC: scrConductor.cs:456-486 —— SetHitsound 的两路状态：
    //   hs/vol       = 常规击打音（GameSound.Hitsound）
    //   use_mid/mhs  = 中旋音 midspinHitSound（GameSound.Midspin）。默认值不是固定音色，而是**关卡 hitsound**
    //                  （`:410 midspinHitSound = levelData.hitsound`、`:464` 每次 PlayHitTimes 重置成当前 hitSound）；
    //                  一旦出现第一个常规 SetHitsound，`hasSetMidspinHitsound` 就会把它钉死在当时的 hitSound（`:479-483`）。
    //                  我方用 mhs = -1 表示"等同关卡默认音"，播放侧再回落到 default_hs_。
    // 逐砖重放事件表（原版是一次性预排，效果等价且不受 seek 影响）。
    auto state_at_time = [&](int64_t t_ns, float& g, int8_t& hs, int8_t& mhs, bool& use_mid) {
        g = base_hs_vol;
        hs = -1;
        mhs = -1;
        use_mid = false;
        bool has_set_midspin = false;
        for (const auto& he : chart.hitsound_events) {
            if (he.t_ns > t_ns) break;
            if (he.hold_len == -2.0f) continue;   // PlaySound 不影响常规击打音
            g = std::clamp(he.volume, 0.0f, 2.0f);
            if (he.game_sound == 1) {             // GameSound.Midspin：只换中旋音
                use_mid = true;
                mhs = static_cast<int8_t>(he.hitsound);
            } else {
                hs = static_cast<int8_t>(he.hitsound);
                if (!has_set_midspin) { has_set_midspin = true; mhs = hs; }
            }
        }
    };
    // SRC: scrConductor.cs:484-487 —— Hold 抑制三条：本砖 Hold / 前一砖 Hold / 前一砖是中旋且再前一砖 Hold。
    //   判定作用在**要被排程的那块砖**上（原版 `k` 就是那块砖的索引），所以"中旋之后那块"的 Hold 同样会挡掉这一下。
    auto hit_suppressed = [&](size_t i) {
        if (chart.tiles[i].hold_length >= 0) return true;
        if (i >= 1 && chart.tiles[i - 1].hold_length >= 0) return true;
        if (i >= 2 && chart.tiles[i - 1].is_midspin && chart.tiles[i - 2].hold_length >= 0) return true;
        return false;
    };
    // Multitap 是**逐砖**的（`ffxMultitap` 挂在某一块砖上，渲染侧也是按 floor 精确匹配）：
    //   `Tile.taps` 字段目前只有默认值 1（建砖时没有回填），所以这里按 `chart.taps` 建一张精确表。
    std::vector<uint8_t> taps_of(chart.tiles.size(), 1);
    for (const auto& tp : chart.taps) {
        if (tp.floor >= 0 && static_cast<size_t>(tp.floor) < taps_of.size()) {
            taps_of[static_cast<size_t>(tp.floor)] = tp.taps;
        }
    }
    // SRC: scrConductor.cs:492-504 —— 这一下用哪个音（`i` = 原版 `k`，即被排程的那块砖）：
    //   ① `hitSound != HitSound.None`（:495）是**整块砖的闸**，常规音是 None 时连中旋音也不响；
    //   ② `prevfloor.midSpin && useMidspinHitSound ? midspinHitSound : hitSound`（:492/497）；
    //   ③ `if (scrFloor2.tapsNeeded > 1) hitSound2 = midspinHitSound`（:498-501）—— Multitap 砖一律走中旋音。
    //   注意 `i` 是**中旋砖之后那块**：原版中旋砖本身（`!scrFloor2.midSpin`，:495）不出常规音，
    //   而中旋砖与后一块是零时长孪生砖（`scrLevelMaker.cs:628-641`，门禁 6b 有断言）⇒ 时刻不变。
    auto pick_sound = [&](size_t i, int8_t hs, int8_t mhs, bool use_mid) -> int8_t {
        const int8_t eff_hs = (hs < 0) ? default_hs_ : hs;   // -1 = 没设过 SetHitsound ⇒ 关卡默认音
        if (eff_hs == 6 /* HitSound.None */) return 6;
        if ((i >= 1 && chart.tiles[i - 1].is_midspin && use_mid) || taps_of[i] > 1) return mhs;
        return hs;
    };
    if (pseudo_bgm_mode_) {
        hit_frames_.reserve(PLAY);
        for (size_t i = HIT_BEGIN; i < HIT_END; ++i) {
            if (chart.tiles[i].is_midspin) continue;          // :495 —— 中旋砖本身不出常规音
            if (hit_suppressed(i)) continue;
            float g = 1.0f; int8_t hs = -1, mhs = -1; bool use_mid = false;
            state_at_time(chart.tiles[i].t_ns, g, hs, mhs, use_mid);
            const int8_t picked = pick_sound(i, hs, mhs, use_mid);
            const int eff_hs = (picked >= 0) ? static_cast<int>(picked) : ((default_hs_ >= 0) ? static_cast<int>(default_hs_) : 1);
            const int64_t hs_off_f = static_cast<int64_t>(std::llround(hitsound_offset_sec(eff_hs) * SAMPLE_RATE));
            hit_frames_.push_back(static_cast<int64_t>(std::llround((chart.tiles[i].t_ns / 1e9) * SAMPLE_RATE)) - hs_off_f);
            hit_gain_.push_back(g);
            // 原版在中旋砖上不出常规音、改在"中旋之后那块"出中旋音；两块是同刻孪生砖 ⇒ 时刻落在这里
            hit_sound_.push_back(picked);
        }
        std::printf("[Audio] Pseudo-BGM mode active: %zu hitsounds (%.0f/sec)\n",
                    hit_frames_.size(), density);
    } else {
        hit_frames_.reserve(PLAY);

        for (size_t i = HIT_BEGIN; i < HIT_END; ++i) {
            if (chart.tiles[i].is_midspin) continue;          // :495 —— 中旋砖本身不出常规音
            if (hit_suppressed(i)) continue;
            const int64_t f = static_cast<int64_t>((chart.tiles[i].t_ns / 1e9) * SAMPLE_RATE);
            float g = 1.0f; int8_t hs = -1, mhs = -1; bool use_mid = false;
            state_at_time(chart.tiles[i].t_ns, g, hs, mhs, use_mid);
            const int8_t picked = pick_sound(i, hs, mhs, use_mid);
            const int eff_hs = (picked >= 0) ? static_cast<int>(picked) : ((default_hs_ >= 0) ? static_cast<int>(default_hs_) : 1);
            const int64_t hs_off_f = static_cast<int64_t>(std::llround(hitsound_offset_sec(eff_hs) * SAMPLE_RATE));
            hit_frames_.push_back(f - hs_off_f);
            hit_gain_.push_back(g);
            hit_sound_.push_back(picked);
        }
    }
    if (!std::is_sorted(hit_frames_.begin(), hit_frames_.end())) {
        std::vector<size_t> ord(hit_frames_.size());
        for (size_t k = 0; k < ord.size(); ++k) ord[k] = k;
        std::stable_sort(ord.begin(), ord.end(), [&](size_t a, size_t b) { return hit_frames_[a] < hit_frames_[b]; });
        std::vector<int64_t> sf(ord.size());
        std::vector<float> sg(ord.size());
        std::vector<int8_t> ss(ord.size());
        for (size_t k = 0; k < ord.size(); ++k) {
            sf[k] = hit_frames_[ord[k]];
            sg[k] = hit_gain_[ord[k]];
            ss[k] = hit_sound_[ord[k]];
        }
        hit_frames_.swap(sf);
        hit_gain_.swap(sg);
        hit_sound_.swap(ss);
    }
    // 6.648：Pause 的 countdownTicks → 暂停末尾的"倒数"击打。
    //   SRC: scrConductor.cs:442-455 —— 对每个 countdownTicks>0 的地板 i 排 ticks 下，
    //   时刻 = floor[i+1].entryTime − (ticks−j)·crotchet/speed/pitch（j=1..ticks）。
    //   采样/音量固定 `sndHat` + 关卡 hitSoundVolume（scrConductor.cs:840），不跟 SetHitsound 走。
    //   时刻口径：我方 beat_ns(砖 bpm) = 60/有效bpm/pitch，原版 crotchetAtStart(=60/基准bpm)/floor.speed/pitch，
    //   而 floor.speed ≡ 有效bpm/基准bpm（scnGame.cs:1265 `floor7.speed = num38`，num38 = num48/bpm3）⇒ 两式恒等。
    //   原版不额外裁剪"暂停比倒数短"的情况（倒数会提前到暂停开始之前），这里照抄，不擅自夹。
    tick_frames_.clear();
    tick_gain_.clear();
    {
        const double pm = ho::time::pitch_mul(chart.settings.song_pitch);
        std::vector<int64_t> fr;
        std::vector<float> gn;
        for (size_t i = std::max<size_t>(1, HIT_BEGIN); i + 1 < chart.tiles.size(); ++i) {
            const int ticks = chart.tiles[i].pause_ticks;
            if (ticks <= 0) continue;
            const double bn = ho::time::beat_ns(chart.tiles[i].bpm, pm);
            const int64_t end_ns = chart.tiles[i + 1].t_ns;
            for (int j = 1; j <= ticks; ++j) {
                const int64_t tn = end_ns - static_cast<int64_t>(std::llround(bn * j));
                if (tn < 0) continue;
                fr.push_back(static_cast<int64_t>((tn / 1e9) * SAMPLE_RATE));
                gn.push_back(hit_mix_gain_);
            }
        }
        if (!fr.empty()) {
            std::vector<size_t> ord(fr.size());
            for (size_t k = 0; k < ord.size(); ++k) ord[k] = k;
            std::stable_sort(ord.begin(), ord.end(), [&](size_t a, size_t b) { return fr[a] < fr[b]; });
            tick_frames_.reserve(fr.size());
            tick_gain_.reserve(fr.size());
            for (size_t k : ord) {
                tick_frames_.push_back(fr[k]);
                tick_gain_.push_back(gn[k]);
            }
            std::fprintf(stderr, "[Audio] pause countdown ticks: %zu\n", tick_frames_.size());
        }
    }
    if (EngineConfig::get().hsdbg) {
        std::printf("[Audio][HSDBG] hits=%zu hs events=%zu first:", hit_frames_.size(), chart.hitsound_events.size());
        for (size_t i = 0; i < hit_sound_.size() && i < 12; ++i) std::printf(" %d", static_cast<int>(hit_sound_[i]));
        std::printf("\n");
        std::printf("[Audio][HSDBG] hit times:");
        for (size_t i = 0; i < hit_frames_.size() && i < 12; ++i)
            std::printf(" %.3f/%.2f", hit_frames_[i] / static_cast<double>(SAMPLE_RATE),
                        static_cast<double>(hit_gain_[i]));
        std::printf("\n");
        for (size_t i = 0; i < chart.hitsound_events.size() && i < 8; ++i) {
            std::printf("[Audio][HSDBG] ev %zu t=%.3f hs=%d vol=%.2f hold=%.1f\n", i,
                        chart.hitsound_events[i].t_ns / 1e9, static_cast<int>(chart.hitsound_events[i].hitsound),
                        static_cast<double>(chart.hitsound_events[i].volume),
                        static_cast<double>(chart.hitsound_events[i].hold_len));
        }
    }
    if (!chart.play_sound_events.empty()) {
        std::unordered_map<std::string, uint16_t> wav_cache;
        for (const auto& pe : chart.play_sound_events) {
            sound_cues_.emplace_back();   // 先占位，保证 cue 下标 == play_sound_events 下标
            // SRC: ffxPlaySound.cs:88-98 —— `hitsound` 是内置枚举名 ⇒ 走内置采样（`useHitSound = true`，
            //   谱面目录里的同名文件不会被用）；不是枚举名 ⇒ 当自定义键（原版 `soundKey = text + "*external"`，
            //   由 AudioManager 从谱面目录加载）。以前一律先找文件，谱面目录恰好有 `Kick.wav` 时会盖掉内置音。
            int bank = 0;
            int8_t hs = -1;
            if (pe.hitsound >= 0) {
                if (!hs_samples_.empty() && static_cast<size_t>(pe.hitsound) < hs_samples_.size()) hs = static_cast<int8_t>(pe.hitsound);
            } else if (!pe.key.empty()) {
                std::string path = chart.settings.chart_dir + "\\" + pe.key;
                auto wit = wav_cache.find(path);
                if (wit != wav_cache.end()) {
                    bank = wit->second;
                } else {
                    std::vector<float> pcm;
                    if (load_wav_pcm(path, pcm) && !pcm.empty()) {
                        banks_.push_back(std::move(pcm));
                        bank = static_cast<int>(banks_.size());
                        wav_cache.emplace(path, static_cast<uint16_t>(bank));
                    }
                }
            }
            // SRC: ffxPlaySound.cs:47-64 —— `volume`/`pitch` 若被**显式**写成 0，`volume = 0` 全静音、
            //   `audioSource.pitch = 0` 不推进采样 ⇒ 原版听不见，这一条直接不排。
            //   （缺键不走 0：`LevelEvent.Decode` 会补 schema 默认值，见 chart.cpp 的注释。）
            if (pe.volume <= 0.0f || pe.pitch <= 0.0f) {
                if (EngineConfig::get().hsdbg) {
                    std::printf("[Audio][HSDBG] PlaySound t=%.3f skipped (vol=%.2f pitch=%.2f)\n",
                                pe.t_ns / 1e9, static_cast<double>(pe.volume), static_cast<double>(pe.pitch));
                }
                continue;
            }
            int64_t f = static_cast<int64_t>((pe.t_ns / 1e9) * SAMPLE_RATE);
            // SRC: ffxPlaySound.cs:47-64 + resources.assets:12453 @0x12E8 —— 排程提前 `offset` + `hitSoundOffsets[hitSound]`；
            //   `audioSource.time = Max(hitSoundOffsets[hitSound] - 1.0, 0)`（8 条真值均 <= 0.116 s < 1.0 s ⇒ 起播恒为 0）；
            //   pitch 直接改播放速率；playDuration>0 时 `end = num + playDuration/pitch`。
            const double pitch = std::clamp(static_cast<double>(pe.pitch), 1e-3, 10.0);
            const int64_t skip = 0;
            const int64_t dur_f = pe.dur_ns > 0 ? static_cast<int64_t>(std::llround(pe.dur_ns / 1e9 * SAMPLE_RATE)) : 0;
            const int64_t hs_off_f = (pe.hitsound >= 0)
                                         ? static_cast<int64_t>(std::llround(hitsound_offset_sec(pe.hitsound) * SAMPLE_RATE))
                                         : 0;
            extra_frames_.push_back(f - (pe.offset_ns * SAMPLE_RATE) / 1000000000LL - hs_off_f);
            extra_bank_.push_back(static_cast<uint16_t>(bank));
            // 6.742：被 SetConditionalEvents 某个槽收编的 PlaySound 不进时间轴（原版 scnGame.cs:1795-1819
            //   把它从 effects 里摘掉，只由判定槽播）。这里只把"自动播放"那一份的增益压到 0，
            //   sound_cues_ 里保留真实增益 —— 手动触发（trigger_play_sound）要按事件下标取音色/增益。
            extra_gain_.push_back(pe.manual_only ? 0.0f : std::clamp(pe.volume, 0.0f, 2.0f) * sfx_gain_);
            extra_hs_.push_back(hs);
            extra_pitch_.push_back(static_cast<float>(pitch));
            extra_skip_.push_back(skip);
            extra_dur_.push_back(dur_f);
            // 6.739：运行期单发要用同一套音色/增益/变速/时长（加载期排程只负责时间轴那一份）
            {
                SoundCue& cue = sound_cues_.back();
                cue.bank = static_cast<uint16_t>(bank);
                cue.hs = hs;
                cue.gain = std::clamp(pe.volume, 0.0f, 2.0f) * sfx_gain_;
                cue.rate = static_cast<float>(pitch);
                cue.dur_f = dur_f;
            }
        }
        if (!std::is_sorted(extra_frames_.begin(), extra_frames_.end())) {
            std::vector<size_t> ord(extra_frames_.size());
            for (size_t k = 0; k < ord.size(); ++k) ord[k] = k;
            std::stable_sort(ord.begin(), ord.end(), [&](size_t a, size_t b) { return extra_frames_[a] < extra_frames_[b]; });
            std::vector<int64_t> sf(ord.size()), ssk(ord.size()), sdu(ord.size());
            std::vector<uint16_t> sb(ord.size());
            std::vector<float> sg(ord.size()), sp(ord.size());
            std::vector<int8_t> sh(ord.size());
            for (size_t k = 0; k < ord.size(); ++k) {
                const size_t j = ord[k];
                sf[k] = extra_frames_[j];
                sb[k] = extra_bank_[j];
                sg[k] = extra_gain_[j];
                sh[k] = extra_hs_[j];
                sp[k] = extra_pitch_[j];
                ssk[k] = extra_skip_[j];
                sdu[k] = extra_dur_[j];
            }
            extra_frames_.swap(sf);
            extra_bank_.swap(sb);
            extra_gain_.swap(sg);
            extra_hs_.swap(sh);
            extra_pitch_.swap(sp);
            extra_skip_.swap(ssk);
            extra_dur_.swap(sdu);
        }
    }

    // HORB0075：SetHoldsound 调度（SRC: scrConductor.cs:530-642）
    if (chart.tiles.size() >= 2) {
        HoldSoundEv cur_hs{}; // 默认：Start/Loop/End=Fuse(0), Mid=None(2), Once(0), End(1), delay=0.5, vol=1.0
        size_t hs_i = 0;
        for (size_t l = 1; l + 1 < chart.tiles.size(); ++l) {
            while (hs_i < chart.holdsound_events.size() && chart.holdsound_events[hs_i].floor <= static_cast<int32_t>(l)) {
                cur_hs = chart.holdsound_events[hs_i++];
            }
            const Tile& st = chart.tiles[l];
            if (st.hold_length < 0 || st.is_midspin) continue;
            const Tile& tl = chart.tiles[l + 1];
            const double start_s = static_cast<double>(st.t_ns) / 1e9;
            const double end_s = static_cast<double>(tl.t_ns) / 1e9;
            // SRC: scrConductor.cs:856 —— hold 音也走 `hitSoundGroup`（ConductorHitsounds）⇒ Hitsounds 总线；
            //   音量只乘 SetHoldsound 的 holdSoundVolume，不跟关卡 hitSoundVolume 走。
            const float vol = std::clamp(cur_hs.volume, 0.0f, 2.0f) * hits_bus_;
            if (vol <= 0.0f) continue;

            if (cur_hs.start_sound == 0 && !hold_sfx_[0].empty()) {
                hold_cues_.push_back({static_cast<int64_t>(std::llround(start_s * SAMPLE_RATE)), -1, vol, 0});
            }
            if (cur_hs.loop_sound == 0 && !hold_sfx_[1].empty() && end_s > start_s) {
                hold_cues_.push_back({static_cast<int64_t>(std::llround(start_s * SAMPLE_RATE)),
                                      static_cast<int64_t>(std::llround(end_s * SAMPLE_RATE)), vol, 1});
            }
            if (cur_hs.mid_sound != 2) {
                const uint8_t kind = (cur_hs.mid_sound == 0) ? 3 : 4;
                const double lead = (cur_hs.mid_sound == 0) ? 0.107 : 0.212;
                if (!hold_sfx_[kind].empty()) {
                    // 6.640：hold 中段音的拍长也归 beat_s（旧式自带 max(0.1, pitch) 与 max(1.0, |bpm|) 两套守卫）
                    const double crotchet = ho::time::beat_s(st.bpm,
                                                             ho::time::pitch_mul(chart.settings.song_pitch));
                    const double delay_s = static_cast<double>(cur_hs.mid_delay_beats) * crotchet;
                    const double m_start = start_s - lead;
                    const double m_end = end_s - lead;
                    if (cur_hs.mid_type == 0) {
                        const double mt = (cur_hs.mid_rel == 0) ? (m_start + delay_s) : (m_end - delay_s);
                        if (mt > m_start && mt < m_end && mt > 0.0) {
                            hold_cues_.push_back({static_cast<int64_t>(std::llround(mt * SAMPLE_RATE)), -1, vol, kind});
                        }
                    } else if (delay_s > 1e-4) {
                        // SRC: scrConductor.cs:608-631 —— Repeat 模式循环步长 = delay；原版只判 `num19 >= 0`，
                        //   delay 恰为 0 时 `for (...; num21 += 0)` 是死循环（原版自身的 quirk）。
                        //   这里步长非正就不排，绝不死循环。
                        if (cur_hs.mid_rel == 0) {
                            for (double mt = m_start + delay_s; mt < m_end; mt += delay_s) {
                                if (mt > 0.0) hold_cues_.push_back({static_cast<int64_t>(std::llround(mt * SAMPLE_RATE)), -1, vol, kind});
                            }
                        } else {
                            for (double mt = m_end - delay_s; mt > m_start; mt -= delay_s) {
                                if (mt > 0.0) hold_cues_.push_back({static_cast<int64_t>(std::llround(mt * SAMPLE_RATE)), -1, vol, kind});
                            }
                        }
                    }
                }
            }
            if (cur_hs.end_sound == 0 && !hold_sfx_[2].empty()) {
                const double et = end_s - 0.099;
                if (et > 0.0) {
                    hold_cues_.push_back({static_cast<int64_t>(std::llround(et * SAMPLE_RATE)), -1, vol, 2});
                }
            }
        }
        std::stable_sort(hold_cues_.begin(), hold_cues_.end(),
                         [](const HoldCue& a, const HoldCue& b) { return a.start_f < b.start_f; });
    }

    // 换球音（scrConductor.cs:522-527）：过砖时 numPlanets 变化 ⇒ VehiclePositive/Negative（音量 × 0.6）。
    //   原版这条排程在 hold 的 `continue` 之后 ⇒ 同样受 hold 抑制，但不受 midspin 影响。
    veh_frames_.clear();
    veh_gain_.clear();
    veh_hs_.clear();
    for (size_t i = 1; i < chart.tiles.size(); ++i) {
        if (chart.tiles[i].planets == chart.tiles[i - 1].planets) continue;
        if (hit_suppressed(i)) continue;
        float g = 1.0f; int8_t hs = -1, mhs = -1; bool use_mid = false;
        state_at_time(chart.tiles[i].t_ns, g, hs, mhs, use_mid);
        veh_frames_.push_back(static_cast<int64_t>(std::llround((chart.tiles[i].t_ns / 1e9) * SAMPLE_RATE)));
        veh_gain_.push_back(hits_bus_ * g * 0.6f);
        veh_hs_.push_back((chart.tiles[i].planets > chart.tiles[i - 1].planets) ? 26 /*VehiclePositive*/
                                                                               : 27 /*VehicleNegative*/);
    }
    // 结束镲 sndCymbalCrash（scrConductor.cs:661-663）：末砖 entry 处 — 素材缺失时 cymbal_pcm_ 为空即静音
    cymbal_frame_ = chart.tiles.empty()
                        ? -1
                        : static_cast<int64_t>(std::llround((chart.tiles.back().t_ns / 1e9) * SAMPLE_RATE));
}

void AudioEngine::prepare_schedule(const Chart& chart, bool auto_mode) {
    song_pitch_ = std::max(1e-4f, chart.settings.song_pitch);
    load_or_synth_sfx();
    build_hit_frames(chart, auto_mode);
}

AudioEngine::ScheduleDiag AudioEngine::schedule_diag() const {
    ScheduleDiag d;
    d.ready = ready_frames_.size();
    d.hits = hit_frames_.size();
    d.extras = extra_frames_.size();
    d.ticks = tick_frames_.size();
    d.vehicles = veh_frames_.size();
    d.holds = hold_cues_.size();
    d.cymbal_frame = cymbal_frame_;
    d.hit_mix_gain = hit_mix_gain_;
    d.default_hitsound = default_hs_;
    d.pseudo_bgm = pseudo_bgm_mode_;
    d.fast_takeoff = fast_takeoff_;
    d.mix_master = mixer_.master;
    d.mix_music = mixer_.music;
    d.mix_hitsounds = mixer_.hitsounds;
    d.mix_sfx = mixer_.sfx;
    d.hit_sounds = hit_sound_;
    d.hit_frames = hit_frames_;
    d.extra_frames = extra_frames_;
    d.ready_frames = ready_frames_;
    return d;
}

int64_t AudioEngine::compute_start_frame(int deaths) const {
    if (checkpoint_ > 0) return checkpoint_start_frame_;
    if (fast_takeoff_) return countdown_frames_;
    const double addoffset_s = static_cast<double>(offset_frames_) / static_cast<double>(SAMPLE_RATE);
    const double pitch = std::max(1e-4, static_cast<double>(song_pitch_));
    const double addoffset_wall_s = addoffset_s / pitch;
    const double sep_cd_wall_s = static_cast<double>(music_start_frames_) / static_cast<double>(SAMPLE_RATE);
    const int skip_mode = EngineConfig::get().skip_intro_mode;
    bool skip = (skip_mode == 1 && deaths > 0) || (skip_mode == 2 && addoffset_s > 2.0);
    if (sep_cd_wall_s > addoffset_wall_s) skip = false;
    if (!skip && std::abs(addoffset_wall_s) > 1e-9) {
        return -static_cast<int64_t>(std::llround(addoffset_wall_s * static_cast<double>(SAMPLE_RATE)));
    }
    return 0;
}

void AudioEngine::publish_dsp_snap(const ho::time::DspClockTracker::Snapshot& snap, uint64_t seek_ep) {
    const uint32_t s = dsp_seq_.load(std::memory_order_relaxed);
    dsp_seq_.store(s + 1u, std::memory_order_release);
    dsp_ns_ = snap.base_ns;
    dsp_wall_ns_ = snap.wall_ns;
    dsp_seek_ep_ = seek_ep;
    dsp_extrap_ok_ = snap.extrap_ok;
    dsp_live_ = snap.live;
    dsp_seq_.store(s + 2u, std::memory_order_release);
}

ho::time::DspClockTracker::Snapshot AudioEngine::read_dsp_snap(uint64_t* out_seek_ep) const {
    ho::time::DspClockTracker::Snapshot snap{};
    for (;;) {
        const uint32_t s1 = dsp_seq_.load(std::memory_order_acquire);
        if ((s1 & 1u) != 0u) continue;
        snap.base_ns = dsp_ns_;
        snap.wall_ns = dsp_wall_ns_;
        const uint64_t ep = dsp_seek_ep_;
        snap.extrap_ok = dsp_extrap_ok_;
        snap.live = dsp_live_;
        std::atomic_thread_fence(std::memory_order_acquire);
        if (dsp_seq_.load(std::memory_order_relaxed) == s1) {
            if (out_seek_ep) *out_seek_ep = ep;
            return snap;
        }
    }
}

bool AudioEngine::init(const Chart& chart) {
    shutdown();
    prepare_schedule(chart, EngineConfig::get().auto_play);
    song_pitch_ = std::max(1e-4f, chart.settings.song_pitch);

    if (!chart.settings.song_filename.empty()) {
        std::string song_path = chart.settings.chart_dir + "\\" + chart.settings.song_filename;
        decode_song_ffmpeg(song_path);
    }

    // fastTakeoff / 长前奏 offset_ms / skipOffset（scrConductor.cs:700-725）
    const int64_t start_f = compute_start_frame(0);
    min_start_frame_.store(std::min<int64_t>(0, start_f), std::memory_order_relaxed);
    clock_mode_.store(0, std::memory_order_relaxed);
    const int64_t start_ns = ho::time::DspClockTracker::frame_to_ns(start_f, SAMPLE_RATE);
    play_frame_.store(start_f, std::memory_order_relaxed);
    audible_frame_.store(start_f, std::memory_order_relaxed);
    audible_wall_ns_.store(0, std::memory_order_relaxed);
    last_time_ns_.store(start_ns, std::memory_order_relaxed);
    paused_.store(true, std::memory_order_relaxed);
    const uint64_t init_ep = seek_epoch_.load(std::memory_order_relaxed);
    publish_dsp_snap({start_ns, 0, false, false}, init_ep);
    running_.store(true, std::memory_order_relaxed);
    thread_ = std::thread(&AudioEngine::audio_thread_func, this);
    return true;
}

void AudioEngine::shutdown() {
    if (running_.exchange(false)) {
        if (thread_.joinable()) thread_.join();
    }
    music_pcm_.clear();
    hit_frames_.clear();
    ready_frames_.clear();
    hit_gain_.clear();
    hit_sound_.clear();
    extra_frames_.clear();
    sound_cues_.clear();
    extra_bank_.clear();
    extra_gain_.clear();
    extra_hs_.clear();
    extra_pitch_.clear();
    extra_skip_.clear();
    extra_dur_.clear();
    veh_frames_.clear();
    veh_gain_.clear();
    veh_hs_.clear();
    tick_frames_.clear();
    tick_gain_.clear();
    hold_cues_.clear();
    cymbal_frame_ = -1;
    banks_.clear();
}

void AudioEngine::play() {
    const int64_t now = ho::time::now_ns();
    audible_wall_ns_.store(now, std::memory_order_release);
    paused_.store(false, std::memory_order_relaxed);
}
void AudioEngine::pause() { paused_.store(true, std::memory_order_relaxed); }
void AudioEngine::toggle_pause() {
    const bool was_paused = paused_.load(std::memory_order_relaxed);
    if (was_paused) {
        const int64_t now = ho::time::now_ns();
        audible_wall_ns_.store(now, std::memory_order_release);
    }
    paused_.store(!was_paused, std::memory_order_relaxed);
}
void AudioEngine::restart(int deaths) {
    const int64_t start_f = compute_start_frame(deaths);
    min_start_frame_.store(std::min<int64_t>(0, start_f), std::memory_order_release);
    const int64_t start_ns = ho::time::DspClockTracker::frame_to_ns(start_f, SAMPLE_RATE);
    play_frame_.store(start_f, std::memory_order_relaxed);
    audible_frame_.store(start_f, std::memory_order_relaxed);
    audible_wall_ns_.store(0, std::memory_order_relaxed);
    last_time_ns_.store(start_ns, std::memory_order_release);
    seek_epoch_.fetch_add(1, std::memory_order_release);
}
void AudioEngine::toggle_hitsound() { hitsound_on_.store(!hitsound_on_.load(std::memory_order_relaxed), std::memory_order_relaxed); }

void AudioEngine::seek_delta_sec(double delta_sec) {
    int64_t cur = play_frame_.load(std::memory_order_relaxed);
    int64_t nxt = std::max<int64_t>(min_start_frame_.load(std::memory_order_acquire),
                                    cur + static_cast<int64_t>(delta_sec * SAMPLE_RATE));
    const int64_t nxt_ns = ho::time::DspClockTracker::frame_to_ns(nxt, SAMPLE_RATE);
    play_frame_.store(nxt, std::memory_order_relaxed);
    audible_frame_.store(nxt, std::memory_order_relaxed);
    last_time_ns_.store(nxt_ns, std::memory_order_release);
    audible_wall_ns_.store(ho::time::now_ns(), std::memory_order_relaxed);
    seek_epoch_.fetch_add(1, std::memory_order_release);
}

int64_t AudioEngine::get_time_ns() const {
    const int mode = clock_mode_.load(std::memory_order_acquire);
    if (mode == 0) {
        return last_time_ns_.load(std::memory_order_acquire);
    }
    const int64_t now_ns = ho::time::now_ns();
    const bool paused = paused_.load(std::memory_order_relaxed);
    const int64_t min_ns = ho::time::DspClockTracker::frame_to_ns(
        min_start_frame_.load(std::memory_order_acquire), SAMPLE_RATE);
    int64_t ns = 0;
    if (mode == 1) {
        const uint64_t cur_ep = seek_epoch_.load(std::memory_order_acquire);
        uint64_t snap_ep = 0;
        const auto snap = read_dsp_snap(&snap_ep);
        if (snap_ep != cur_ep || !snap.live) {
            return last_time_ns_.load(std::memory_order_acquire);
        }
        ns = ho::time::DspClockTracker::extrapolate(snap, now_ns, paused, min_ns);
    } else {
        const int64_t base_f = audible_frame_.load(std::memory_order_acquire);
        const int64_t base_ns = ho::time::DspClockTracker::frame_to_ns(base_f, SAMPLE_RATE);
        ns = base_ns;
        if (!paused) {
            const int64_t t0 = audible_wall_ns_.load(std::memory_order_acquire);
            if (t0 > 0) {
                const int64_t dt_ns = std::clamp<int64_t>(now_ns - t0, 0LL, 40000000LL);
                ns = base_ns + dt_ns;
            }
        }
        ns = std::max(min_ns, ns);
    }
    const int64_t prev = last_time_ns_.load(std::memory_order_relaxed);
    if (ns < prev) return prev;
    last_time_ns_.store(ns, std::memory_order_relaxed);
    return ns;
}

void AudioEngine::audio_thread_func() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    IMMDeviceEnumerator* enumerator = nullptr;
    IMMDevice* device = nullptr;
    IAudioClient* client = nullptr;
    IAudioRenderClient* render = nullptr;

    HRESULT hr = CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
                                  __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator));
    if (SUCCEEDED(hr)) {
        hr = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device);
    }
    if (SUCCEEDED(hr)) {
        hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&client));
    }

    WAVEFORMATEXTENSIBLE wfx{};
    wfx.Format.wFormatTag = WAVE_FORMAT_EXTENSIBLE;
    wfx.Format.nChannels = CHANNELS;
    wfx.Format.nSamplesPerSec = SAMPLE_RATE;
    wfx.Format.wBitsPerSample = 32;
    wfx.Format.nBlockAlign = CHANNELS * 4;
    wfx.Format.nAvgBytesPerSec = SAMPLE_RATE * CHANNELS * 4;
    wfx.Format.cbSize = 22;
    wfx.Samples.wValidBitsPerSample = 32;
    wfx.dwChannelMask = SPEAKER_FRONT_LEFT | SPEAKER_FRONT_RIGHT;
    static constexpr GUID kSubtypeIeeeFloat = {0x00000003, 0x0000, 0x0010, {0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71}};
    wfx.SubFormat = kSubtypeIeeeFloat;

    if (SUCCEEDED(hr)) {
        DWORD flags = AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY;
        hr = client->Initialize(AUDCLNT_SHAREMODE_SHARED, flags, 200000, 0, &wfx.Format, nullptr);
    }
    UINT32 buf_frames = 0;
    if (SUCCEEDED(hr)) hr = client->GetBufferSize(&buf_frames);
    buf_frames_diag_.store(static_cast<int64_t>(buf_frames), std::memory_order_relaxed);
    if (SUCCEEDED(hr)) hr = client->GetService(__uuidof(IAudioRenderClient), reinterpret_cast<void**>(&render));

    // 6.662：IAudioClock 给出设备侧真实播放位置（≈ Unity AudioSettings.dspTime，scrConductor.cs:801-810）
    IAudioClock* clock = nullptr;
    UINT64 clock_freq = 0;
    if (SUCCEEDED(hr)) {
        if (FAILED(client->GetService(__uuidof(IAudioClock), reinterpret_cast<void**>(&clock))) || !clock ||
            FAILED(clock->GetFrequency(&clock_freq)) || clock_freq == 0) {
            if (clock) { clock->Release(); clock = nullptr; }
        }
    }

    if (FAILED(hr) || !render) {
        // Fallback silent high-precision clock if no audio device exists
        clock_mode_.store(2, std::memory_order_release);
        int64_t last_ns = ho::time::now_ns();
        while (running_.load(std::memory_order_relaxed)) {
            Sleep(5);
            const int64_t now_ns = ho::time::now_ns();
            const double dt = static_cast<double>(now_ns - last_ns) * 1e-9;
            last_ns = now_ns;
            if (!paused_.load(std::memory_order_relaxed)) {
                int64_t f = play_frame_.fetch_add(static_cast<int64_t>(dt * SAMPLE_RATE), std::memory_order_relaxed);
                audible_wall_ns_.store(now_ns, std::memory_order_release);
                audible_frame_.store(f, std::memory_order_release);
            }
        }
        if (render) render->Release();
        if (client) client->Release();
        if (device) device->Release();
        if (enumerator) enumerator->Release();
        CoUninitialize();
        return;
    }

    client->Start();

    LARGE_INTEGER qpc_freq_li{};
    QueryPerformanceFrequency(&qpc_freq_li);
    const uint64_t qpc_freq = static_cast<uint64_t>(std::max<LONGLONG>(1, qpc_freq_li.QuadPart));

    // 6.728：使用 DspClockTracker（cum_written 从 0 起算 + QPC 补偿 + Seqlock 无锁发布）
    ho::time::DspClockTracker tracker(SAMPLE_RATE);
    uint64_t last_applied_seek_ep = seek_epoch_.load(std::memory_order_acquire);
    {
        const int64_t init_sf = play_frame_.load(std::memory_order_relaxed);
        tracker.reset(init_sf);
        if (clock != nullptr) {
            publish_dsp_snap({ho::time::DspClockTracker::frame_to_ns(init_sf, SAMPLE_RATE), 0, false, true},
                             last_applied_seek_ep);
            clock_mode_.store(1, std::memory_order_release);
        } else {
            clock_mode_.store(2, std::memory_order_release);
        }
    }
    auto sample_and_publish = [&]() {
        if (!clock) return;
        UINT64 pos = 0, qpc = 0;
        if (FAILED(clock->GetPosition(&pos, &qpc))) return;
        LARGE_INTEGER qpc_now_li{};
        QueryPerformanceCounter(&qpc_now_li);
        const int64_t now_ns = ho::time::now_ns();
        const uint64_t qnow = static_cast<uint64_t>(std::max<LONGLONG>(0, qpc_now_li.QuadPart));
        const uint64_t qpc_now_100ns = (qnow / qpc_freq) * 10000000ULL +
                                       ((qnow % qpc_freq) * 10000000ULL) / qpc_freq;
        const int64_t qpc_age_ns = (qpc > 0 && qpc_now_100ns >= qpc && (qpc_now_100ns - qpc) <= 400000ULL)
            ? static_cast<int64_t>(qpc_now_100ns - qpc) * 100LL
            : 0LL;
        const int64_t dev_f = static_cast<int64_t>(
            (static_cast<double>(pos) / static_cast<double>(clock_freq)) * static_cast<double>(SAMPLE_RATE));
        dsp_pos_frames_.store(dev_f, std::memory_order_relaxed);
        ho::time::DspClockTracker::Snapshot snap{};
        if (tracker.on_device_sample(pos, clock_freq, now_ns, qpc_age_ns, snap)) {
            publish_dsp_snap(snap, last_applied_seek_ep);
        }
    };

    struct ActiveVoice {
        const std::vector<float>* pcm;
        double pos;              // 采样读位置（帧，可带小数：pitch≠1 时线性插值）
        float gain;
        float rate = 1.0f;       // 每输出帧前进的采样帧数（PlaySound 的 pitch）
        int64_t end_f = -1;      // >=0：到引擎帧就停（hold loop / PlaySound 的 playDuration）
        bool loop = false;
        int64_t start_f = 0;     // 起始引擎帧（块内稀疏长尾延迟起播用）
    };
    std::vector<ActiveVoice> voices;
    voices.reserve(32);   // 只是预分配：不设声部上限（AGENTS「禁止设人为上限」）
    std::vector<ActiveVoice> ui_voices;
    auto mix_ui_voices = [&](float* dst, UINT32 count) {
        if (ui_voices.empty() || count == 0) return;
        for (UINT32 i = 0; i < count; ++i) {
            float ul = 0.0f, ur = 0.0f;
            for (size_t v = 0; v < ui_voices.size();) {
                auto& vc = ui_voices[v];
                const size_t vf = vc.pcm ? (vc.pcm->size() / 2) : 0;
                if (vf == 0 || vc.pos >= static_cast<double>(vf)) {
                    ui_voices[v] = ui_voices.back();
                    ui_voices.pop_back();
                    continue;
                }
                const size_t i0 = static_cast<size_t>(vc.pos);
                const size_t i1 = std::min(i0 + 1, vf - 1);
                const float fr = static_cast<float>(vc.pos - static_cast<double>(i0));
                ul += ((*vc.pcm)[i0 * 2 + 0] + ((*vc.pcm)[i1 * 2 + 0] - (*vc.pcm)[i0 * 2 + 0]) * fr) * vc.gain;
                ur += ((*vc.pcm)[i0 * 2 + 1] + ((*vc.pcm)[i1 * 2 + 1] - (*vc.pcm)[i0 * 2 + 1]) * fr) * vc.gain;
                vc.pos += 1.0;
                ++v;
            }
            dst[i * 2 + 0] = std::clamp(dst[i * 2 + 0] + ul, -1.0f, 1.0f);
            dst[i * 2 + 1] = std::clamp(dst[i * 2 + 1] + ur, -1.0f, 1.0f);
        }
    };

    Fft2048Plan fft_plan;
    size_t ola_cap = 16384;
    size_t ola_mask = ola_cap - 1;
    size_t ola_head = 0;
    std::vector<float> ola_ring(ola_cap * CHANNELS, 0.0f);
    auto ensure_ola_cap = [&](size_t need) {
        if (need <= ola_cap) return;
        size_t new_cap = ola_cap;
        while (new_cap < need) new_cap <<= 1;
        std::vector<float> new_ring(new_cap * CHANNELS, 0.0f);
        const size_t tail = ola_cap - ola_head;
        std::memcpy(new_ring.data(), ola_ring.data() + ola_head * CHANNELS, tail * CHANNELS * sizeof(float));
        if (ola_head > 0) {
            std::memcpy(new_ring.data() + tail * CHANNELS, ola_ring.data(), ola_head * CHANNELS * sizeof(float));
        }
        ola_ring.swap(new_ring);
        ola_cap = new_cap;
        ola_mask = new_cap - 1;
        ola_head = 0;
    };

    struct PartitionedSpec {
        size_t n_frames = 0;
        std::vector<float> part_re;
        std::vector<float> part_im;
    };
    std::unordered_map<const std::vector<float>*, PartitionedSpec> spec_cache;
    struct BlockImp {
        const std::vector<float>* pcm = nullptr;
        float imp[kPartLen]{};
        uint16_t nz_idx[kPartLen]{};
        uint16_t nz_cnt = 0;
    };
    std::vector<std::unique_ptr<BlockImp>> block_imps;
    std::vector<float> fft_x_re(kFftN, 0.0f), fft_x_im(kFftN, 0.0f);
    std::vector<float> fft_y_re(kFftN, 0.0f), fft_y_im(kFftN, 0.0f);

    bool has_seen_frame = false;
    int64_t last_seen_frame = 0;
    bool was_paused = true;
    size_t ready_idx = 0;
    size_t hit_idx = 0;
    size_t extra_idx = 0;
    size_t hold_idx = 0;
    size_t tick_idx = 0;
    size_t veh_idx = 0;
    bool cym_done = false;
    const size_t music_frames = music_pcm_.size() / 2;

    // 2-pole Butterworth 6.5 kHz LPF + DC blocker for pseudo-BGM pure hitsound playback
    const double w0 = 2.0 * 3.14159265358979323846 * 6500.0 / static_cast<double>(SAMPLE_RATE);
    const double cos_w0 = std::cos(w0);
    const double alpha = std::sin(w0) * 0.7071067811865475; // 1 / sqrt(2)
    const double a0 = 1.0 + alpha;
    const float lp_b0 = static_cast<float>(((1.0 - cos_w0) * 0.5) / a0);
    const float lp_b1 = static_cast<float>((1.0 - cos_w0) / a0);
    const float lp_b2 = lp_b0;
    const float lp_a1 = static_cast<float>((-2.0 * cos_w0) / a0);
    const float lp_a2 = static_cast<float>((1.0 - alpha) / a0);
    float dc_x1 = 0.0f, dc_y1 = 0.0f;
    float lp_x1 = 0.0f, lp_x2 = 0.0f, lp_y1 = 0.0f, lp_y2 = 0.0f;
    float env_peak = 0.25f;
    float hs_dc_x1_l = 0.0f, hs_dc_y1_l = 0.0f;
    float hs_dc_x1_r = 0.0f, hs_dc_y1_r = 0.0f;
    float hs_env = 0.75f;

    while (running_.load(std::memory_order_relaxed)) {
        const uint64_t cur_seek_ep = seek_epoch_.load(std::memory_order_acquire);
        if (cur_seek_ep != last_applied_seek_ep) {
            const int64_t sf = play_frame_.load(std::memory_order_relaxed);
            tracker.reset(sf);
            has_seen_frame = false;
            ui_voices.clear();
            pending_ui_sfx_.store(0u, std::memory_order_relaxed);
            last_applied_seek_ep = cur_seek_ep;
            publish_dsp_snap({ho::time::DspClockTracker::frame_to_ns(sf, SAMPLE_RATE), 0, false, clock != nullptr},
                             last_applied_seek_ep);
        }

        UINT32 padding = 0;
        if (FAILED(client->GetCurrentPadding(&padding))) break;
        UINT32 avail = buf_frames - padding;
        if (avail == 0) {
            if (!paused_.load(std::memory_order_relaxed)) sample_and_publish();
            Sleep(2);
            continue;
        }

        BYTE* data = nullptr;
        if (FAILED(render->GetBuffer(avail, &data))) break;
        float* out = reinterpret_cast<float*>(data);

        const uint32_t sfx_bits = pending_ui_sfx_.exchange(0u, std::memory_order_acq_rel);
        if (sfx_bits & 1u) {
            if (!death_pre_pcm_.empty()) ui_voices.push_back({&death_pre_pcm_, 0.0, 0.5f * sfx_gain_});
        }
        if (sfx_bits & 2u) {
            if (!death_exp_pcm_.empty()) ui_voices.push_back({&death_exp_pcm_, 0.0, 0.5f * sfx_gain_});
        }

        if (paused_.load(std::memory_order_relaxed)) {
            if (!was_paused) {
                const int64_t cur_pf = play_frame_.load(std::memory_order_relaxed);
                const int64_t lt_ns = last_time_ns_.load(std::memory_order_relaxed);
                const int64_t lt_f = static_cast<int64_t>(std::llround(static_cast<double>(lt_ns) * SAMPLE_RATE / 1e9));
                const int64_t frozen_f = std::clamp<int64_t>(
                    lt_f, min_start_frame_.load(std::memory_order_acquire), cur_pf);
                if (seek_epoch_.load(std::memory_order_acquire) == cur_seek_ep) {
                    play_frame_.store(frozen_f, std::memory_order_relaxed);
                }
                has_seen_frame = false;
                was_paused = true;
            }
            std::memset(out, 0, avail * CHANNELS * sizeof(float));
            mix_ui_voices(out, avail);
            if (muted_.load(std::memory_order_relaxed)) {
                std::memset(out, 0, static_cast<size_t>(avail) * CHANNELS * sizeof(float));
            }
            render->ReleaseBuffer(avail, 0);
            tracker.on_silence_written(static_cast<int64_t>(avail), play_frame_.load(std::memory_order_relaxed));
            sample_and_publish();
            Sleep(5);
            continue;
        }

        const uint64_t block_seek_ep = seek_epoch_.load(std::memory_order_acquire);
        int64_t cur_f = play_frame_.load(std::memory_order_relaxed);
        const bool discontinuity = was_paused || !has_seen_frame || cur_f < last_seen_frame ||
                                   (cur_f - last_seen_frame) > SAMPLE_RATE / 2;
        was_paused = false;
        tracker.on_audio_block_begin(cur_f, static_cast<int64_t>(avail), discontinuity);
        // Handle seek / restart
        if (!has_seen_frame || cur_f < last_seen_frame || (cur_f - last_seen_frame) > SAMPLE_RATE / 2) {
            voices.clear();
            std::fill(ola_ring.begin(), ola_ring.end(), 0.0f);
            ola_head = 0;
            dc_x1 = dc_y1 = lp_x1 = lp_x2 = lp_y1 = lp_y2 = 0.0f;
            env_peak = 0.25f;
            hs_dc_x1_l = hs_dc_y1_l = hs_dc_x1_r = hs_dc_y1_r = 0.0f;
            hs_env = 0.75f;
            ready_idx = static_cast<size_t>(std::lower_bound(ready_frames_.begin(), ready_frames_.end(), cur_f) - ready_frames_.begin());
            hit_idx = static_cast<size_t>(std::lower_bound(hit_frames_.begin(), hit_frames_.end(), cur_f) - hit_frames_.begin());
            extra_idx = static_cast<size_t>(std::lower_bound(extra_frames_.begin(), extra_frames_.end(), cur_f) - extra_frames_.begin());
            tick_idx = static_cast<size_t>(std::lower_bound(tick_frames_.begin(), tick_frames_.end(), cur_f) - tick_frames_.begin());
            veh_idx = static_cast<size_t>(std::lower_bound(veh_frames_.begin(), veh_frames_.end(), cur_f) - veh_frames_.begin());
            cym_done = (cymbal_frame_ >= 0) && (cur_f > cymbal_frame_);
            hold_idx = static_cast<size_t>(std::lower_bound(hold_cues_.begin(), hold_cues_.end(), cur_f,
                [](const HoldCue& c, int64_t f) { return c.start_f < f; }) - hold_cues_.begin());
        }

        bool hs = hitsound_on_.load(std::memory_order_relaxed);
        auto add_std_hit = [&](const std::vector<float>* pcm, uint32_t off, float gain) {
            if (!pcm || pcm->empty() || gain == 0.0f) return;
            BlockImp* target = nullptr;
            for (auto& up : block_imps) {
                if (up->pcm == pcm) { target = up.get(); break; }
            }
            if (!target) {
                block_imps.push_back(std::make_unique<BlockImp>());
                target = block_imps.back().get();
                target->pcm = pcm;
            }
            if (target->imp[off] == 0.0f) {
                target->nz_idx[target->nz_cnt++] = static_cast<uint16_t>(off);
            }
            target->imp[off] += gain;
        };

        for (UINT32 done = 0; done < avail; ) {
            const UINT32 chunk = std::min<UINT32>(avail - done, static_cast<UINT32>(kPartLen));
            const int64_t blk_f = cur_f + done;
            const int64_t blk_end = blk_f + chunk;

            if (hs) {
                // 倒计时踩点 = 原版 sndHat（scrConductor.cs:657 `AudioManager.Play("sndHat", …, hitSoundVolume)`）
                while (ready_idx < ready_frames_.size() && ready_frames_[ready_idx] < blk_end) {
                    const int64_t rf = ready_frames_[ready_idx];
                    if (rf >= blk_f && !hihat_pcm_.empty()) {
                        add_std_hit(&hihat_pcm_, static_cast<uint32_t>(rf - blk_f), hit_mix_gain_);
                    }
                    ready_idx++;
                }
                // 6.648：Pause 的 countdownTicks 倒数击打（scrConductor.cs:442-455；音色/音量见 :840，同为 sndHat）
                while (tick_idx < tick_frames_.size() && tick_frames_[tick_idx] < blk_end) {
                    const int64_t tf = tick_frames_[tick_idx];
                    if (tf >= blk_f && !hihat_pcm_.empty()) {
                        const float g = (tick_idx < tick_gain_.size()) ? tick_gain_[tick_idx] : hit_mix_gain_;
                        add_std_hit(&hihat_pcm_, static_cast<uint32_t>(tf - blk_f), g);
                    }
                    tick_idx++;
                }
                // 结束镲 sndCymbalCrash（scrConductor.cs:661-663）：末砖 entry 一下
                if (!cym_done && cymbal_frame_ >= 0 && cymbal_frame_ < blk_end) {
                    cym_done = true;
                    if (!cymbal_pcm_.empty() && cymbal_frame_ >= blk_f) {
                        add_std_hit(&cymbal_pcm_, static_cast<uint32_t>(cymbal_frame_ - blk_f), hit_mix_gain_);
                    }
                }
                if (!pseudo_bgm_mode_) {
                    while (hit_idx < hit_frames_.size() && hit_frames_[hit_idx] < blk_end) {
                        const int64_t hf = hit_frames_[hit_idx];
                        if (hf >= blk_f) {
                            float g = hits_bus_ * (hit_idx < hit_gain_.size() ? hit_gain_[hit_idx] : 1.0f);
                            const std::vector<float>* pcm = &hit_pcm_;
                            if (hit_idx < hit_sound_.size()) {
                                int8_t hsi = hit_sound_[hit_idx];
                                if (hsi < 0) hsi = default_hs_;   // scrConductor.cs:409 关卡默认击打音
                                if (hsi >= 0 && hsi < static_cast<int8_t>(hs_samples_.size()) &&
                                    !hs_samples_[static_cast<size_t>(hsi)].empty() &&
                                    hsi != 6 /* None */) {
                                    pcm = &hs_samples_[static_cast<size_t>(hsi)];
                                } else if (hsi == 6) {
                                    pcm = nullptr;   // HitSound.None：这一下不出声
                                }
                            }
                            if (pcm && !pcm->empty()) add_std_hit(pcm, static_cast<uint32_t>(hf - blk_f), g);
                        }
                        hit_idx++;
                    }
                    while (extra_idx < extra_frames_.size() && extra_frames_[extra_idx] < blk_end) {
                        const int64_t ef = extra_frames_[extra_idx];
                        if (ef >= blk_f) {
                            const uint16_t bk = extra_bank_[extra_idx];
                            int8_t hsi = (extra_idx < extra_hs_.size()) ? extra_hs_[extra_idx] : -1;
                            const std::vector<float>* pcm = &hit_pcm_;
                            if (bk != 0 && bk <= banks_.size()) {
                                pcm = &banks_[bk - 1];
                            } else if (hsi >= 0 && hsi < static_cast<int8_t>(hs_samples_.size()) &&
                                       !hs_samples_[static_cast<size_t>(hsi)].empty() && hsi != 6) {
                                pcm = &hs_samples_[static_cast<size_t>(hsi)];
                            } else if (hsi == 6) {
                                pcm = nullptr;
                            }
                            if (pcm && !pcm->empty()) {
                                const float rate = (extra_idx < extra_pitch_.size()) ? extra_pitch_[extra_idx] : 1.0f;
                                const int64_t skip = (extra_idx < extra_skip_.size()) ? extra_skip_[extra_idx] : 0;
                                const int64_t dur_f = (extra_idx < extra_dur_.size()) ? extra_dur_[extra_idx] : 0;
                                if (std::abs(rate - 1.0f) <= 1e-5f && skip <= 0 && dur_f <= 0) {
                                    add_std_hit(pcm, static_cast<uint32_t>(ef - blk_f), extra_gain_[extra_idx]);
                                } else {
                                    ActiveVoice av{pcm, 0.0, extra_gain_[extra_idx]};
                                    av.rate = rate;
                                    av.pos = static_cast<double>(std::max<int64_t>(0, skip));
                                    if (dur_f > 0) av.end_f = ef + static_cast<int64_t>(std::llround(dur_f / std::max(1e-3f, av.rate)));
                                    av.start_f = ef;
                                    voices.push_back(av);
                                }
                            }
                        }
                        extra_idx++;
                    }
                    while (veh_idx < veh_frames_.size() && veh_frames_[veh_idx] < blk_end) {
                        const int64_t vf = veh_frames_[veh_idx];
                        if (vf >= blk_f) {
                            const int8_t vhs = (veh_idx < veh_hs_.size()) ? veh_hs_[veh_idx] : -1;
                            if (vhs >= 0 && vhs < static_cast<int8_t>(hs_samples_.size()) &&
                                !hs_samples_[static_cast<size_t>(vhs)].empty()) {
                                add_std_hit(&hs_samples_[static_cast<size_t>(vhs)],
                                            static_cast<uint32_t>(vf - blk_f), veh_gain_[veh_idx]);
                            }
                        }
                        veh_idx++;
                    }
                    while (hold_idx < hold_cues_.size() && hold_cues_[hold_idx].start_f < blk_end) {
                        const auto& hc = hold_cues_[hold_idx];
                        if (hc.start_f >= blk_f && hc.kind < 5 && !hold_sfx_[hc.kind].empty()) {
                            voices.push_back({&hold_sfx_[hc.kind], 0.0, hc.gain, 1.0f, hc.end_f, hc.end_f >= 0, hc.start_f});
                        }
                        hold_idx++;
                    }
                    // 6.739：运行期单发的 PlaySound（tag 重放）。起点=本块起点，音色/增益/变速/时长
                    //   与 extra_* 那一路完全同源（都来自 Chart::play_sound_events 的同一份解码）。
                    {
                        std::vector<RtSfx> rt;
                        {
                            std::lock_guard<std::mutex> lk(rt_sfx_mu_);
                            rt.swap(rt_sfx_);
                        }
                        for (const auto& r : rt) {
                            if (r.gain <= 0.0f) continue;
                            const std::vector<float>* pcm = &hit_pcm_;
                            if (r.bank != 0 && r.bank <= banks_.size()) {
                                pcm = &banks_[r.bank - 1];
                            } else if (r.hs >= 0 && r.hs < static_cast<int8_t>(hs_samples_.size()) &&
                                       !hs_samples_[static_cast<size_t>(r.hs)].empty() && r.hs != 6) {
                                pcm = &hs_samples_[static_cast<size_t>(r.hs)];
                            } else if (r.hs == 6) {
                                pcm = nullptr;
                            }
                            if (!pcm || pcm->empty()) continue;
                            ActiveVoice av{pcm, 0.0, r.gain};
                            av.rate = (r.rate > 1e-3f) ? r.rate : 1.0f;
                            if (r.dur_f > 0) av.end_f = blk_f + static_cast<int64_t>(std::llround(r.dur_f / std::max(1e-3f, av.rate)));
                            av.start_f = blk_f;
                            voices.push_back(av);
                        }
                    }
                }

                for (auto& up : block_imps) {
                    BlockImp& bi = *up;
                    if (bi.nz_cnt == 0) continue;
                    const size_t M = bi.pcm->size() / 2;
                    if (M > 0) {
                        if (static_cast<size_t>(bi.nz_cnt) * M <= 65536) {
                            ensure_ola_cap(chunk + M);
                            const float* sp = bi.pcm->data();
                            for (uint16_t k = 0; k < bi.nz_cnt; ++k) {
                                const uint16_t off = bi.nz_idx[k];
                                const float g = bi.imp[off];
                                if (g == 0.0f) continue;
                                for (size_t j = 0; j < M; ++j) {
                                    const size_t idx = (ola_head + off + j) & ola_mask;
                                    ola_ring[idx * 2 + 0] += sp[j * 2 + 0] * g;
                                    ola_ring[idx * 2 + 1] += sp[j * 2 + 1] * g;
                                }
                            }
                        } else if (bi.nz_cnt < 16) {
                            for (uint16_t k = 0; k < bi.nz_cnt; ++k) {
                                const uint16_t off = bi.nz_idx[k];
                                const float g = bi.imp[off];
                                if (g == 0.0f) continue;
                                voices.push_back({bi.pcm, 0.0, g, 1.0f, -1, false, blk_f + off});
                            }
                        } else {
                            ensure_ola_cap(chunk + M);
                            PartitionedSpec& sp = spec_cache[bi.pcm];
                            const size_t n_parts = (M + kPartLen - 1) / kPartLen;
                            if (sp.n_frames != M) {
                                sp.n_frames = M;
                                sp.part_re.assign(n_parts * kFftN, 0.0f);
                                sp.part_im.assign(n_parts * kFftN, 0.0f);
                                const float* src = bi.pcm->data();
                                for (size_t p = 0; p < n_parts; ++p) {
                                    float* pre = sp.part_re.data() + p * kFftN;
                                    float* pim = sp.part_im.data() + p * kFftN;
                                    const size_t s0 = p * kPartLen;
                                    const size_t cnt = std::min(kPartLen, M - s0);
                                    for (size_t t = 0; t < cnt; ++t) {
                                        pre[t] = src[(s0 + t) * 2 + 0];
                                        pim[t] = src[(s0 + t) * 2 + 1];
                                    }
                                    fft_plan.exec(pre, pim, false);
                                }
                            }
                            std::fill(fft_x_re.begin(), fft_x_re.end(), 0.0f);
                            std::fill(fft_x_im.begin(), fft_x_im.end(), 0.0f);
                            std::memcpy(fft_x_re.data(), bi.imp, chunk * sizeof(float));
                            fft_plan.exec(fft_x_re.data(), fft_x_im.data(), false);
                            for (size_t p = 0; p < n_parts; ++p) {
                                const float* hre = sp.part_re.data() + p * kFftN;
                                const float* him = sp.part_im.data() + p * kFftN;
                                for (size_t t = 0; t < kFftN; ++t) {
                                    const float xr = fft_x_re[t], xi = fft_x_im[t];
                                    const float hr_v = hre[t], hi_v = him[t];
                                    fft_y_re[t] = xr * hr_v - xi * hi_v;
                                    fft_y_im[t] = xr * hi_v + xi * hr_v;
                                }
                                fft_plan.exec(fft_y_re.data(), fft_y_im.data(), true);
                                const size_t dst_off = p * kPartLen;
                                const size_t valid = std::min<size_t>(kFftN, chunk + M - dst_off);
                                for (size_t t = 0; t < valid; ++t) {
                                    const size_t idx = (ola_head + dst_off + t) & ola_mask;
                                    ola_ring[idx * 2 + 0] += fft_y_re[t];
                                    ola_ring[idx * 2 + 1] += fft_y_im[t];
                                }
                            }
                        }
                    }
                    for (uint16_t k = 0; k < bi.nz_cnt; ++k) {
                        bi.imp[bi.nz_idx[k]] = 0.0f;
                    }
                    bi.nz_cnt = 0;
                }
            }

            const float eff_song_gain = song_gain_ * song_vol_scale_.load(std::memory_order_relaxed);
            for (UINT32 i = 0; i < chunk; ++i) {
                int64_t f = blk_f + i;
                float l = 0.0f, r = 0.0f;

                // 音乐文件位置 = 引擎帧 - 倒计时 + offset。6.303 修正。
                // 引擎帧 0 = 倒计时开始 = 原版 dspTimeSong；砖 0 在 countdown 结束那一刻。
                // SRC（scrConductor.cs StartMusicCo 686-730）：倒计时 hi-hat 排在
                //   `dspTimeSong + i*crotchet`（GetCountdownTime，674 行），而
                //   `num = dspTimeSong + (separateCountdownTime ? crotchet*adjustedCountdownTicks : 0)`
                //   才是 `song.PlayScheduled(num); song.time = 0f` —— 即**音频文件 0 号位置落在倒计时结束**，
                //   不是引擎帧 0。以前写 `mf = f`，音乐整整提前了一个倒计时（bpm60 时 4 拍）先响，
                //   听感就是"开局干等好几拍、之后每一击都晚"。
                // offset：`dspTimeSongPosZero = dspTimeSong + addoffset/pitch`（263 行）⇒ 文件位置 offset
                //   对应歌曲时间 0 ⇒ 补 +offset。
                if (std::abs(song_pitch_ - 1.0f) <= 1e-4f) {
                    int64_t mf = f - music_start_frames_ + offset_frames_;
                    if (mf >= 0 && static_cast<size_t>(mf) < music_frames) {
                        l += music_pcm_[static_cast<size_t>(mf) * 2 + 0] * eff_song_gain;
                        r += music_pcm_[static_cast<size_t>(mf) * 2 + 1] * eff_song_gain;
                    }
                } else if (music_frames > 1) {
                    const double mf = static_cast<double>(f - music_start_frames_) * static_cast<double>(song_pitch_) +
                                      static_cast<double>(offset_frames_);
                    if (mf >= 0.0 && mf < static_cast<double>(music_frames - 1)) {
                        const size_t i0 = static_cast<size_t>(mf);
                        const float frac = static_cast<float>(mf - static_cast<double>(i0));
                        const float l0 = music_pcm_[i0 * 2 + 0], l1 = music_pcm_[(i0 + 1) * 2 + 0];
                        const float r0 = music_pcm_[i0 * 2 + 1], r1 = music_pcm_[(i0 + 1) * 2 + 1];
                        l += (l0 + (l1 - l0) * frac) * eff_song_gain;
                        r += (r0 + (r1 - r0) * frac) * eff_song_gain;
                    }
                }

                if (hs) {
                    float hs_l = 0.0f, hs_r = 0.0f;
                    if (pseudo_bgm_mode_) {
                        int hits = 0;
                        while (hit_idx < hit_frames_.size() && hit_frames_[hit_idx] <= f) {
                            if (hit_frames_[hit_idx] == f) ++hits;
                            hit_idx++;
                        }
                        float x = static_cast<float>(hits);
                        float dc = x - dc_x1 + 0.996f * dc_y1;
                        dc_x1 = x;
                        dc_y1 = dc;

                        float y = lp_b0 * dc + lp_b1 * lp_x1 + lp_b2 * lp_x2 - lp_a1 * lp_y1 - lp_a2 * lp_y2;
                        lp_x2 = lp_x1; lp_x1 = dc;
                        lp_y2 = lp_y1; lp_y1 = y;

                        float ay = std::abs(y);
                        env_peak = (ay > env_peak) ? (env_peak * 0.98f + ay * 0.02f)
                                                   : (env_peak * 0.99992f + ay * 0.00008f);
                        float g = 0.72f / std::max(env_peak, 0.05f);
                        float s = std::tanh(y * g);
                        hs_l += s;
                        hs_r += s;
                    }

                    hs_l += ola_ring[ola_head * 2 + 0];
                    hs_r += ola_ring[ola_head * 2 + 1];
                    ola_ring[ola_head * 2 + 0] = 0.0f;
                    ola_ring[ola_head * 2 + 1] = 0.0f;
                    ola_head = (ola_head + 1) & ola_mask;

                    for (size_t v = 0; v < voices.size();) {
                        auto& vc = voices[v];
                        if (f < vc.start_f) {
                            ++v;
                            continue;
                        }
                        const size_t v_frames = vc.pcm->size() / 2;
                        if (vc.end_f >= 0 && f >= vc.end_f) {
                            voices[v] = voices.back();
                            voices.pop_back();
                            continue;
                        }
                        if (v_frames == 0) {
                            voices[v] = voices.back();
                            voices.pop_back();
                            continue;
                        }
                        if (vc.loop && vc.pos >= static_cast<double>(v_frames)) {
                            vc.pos = std::fmod(vc.pos, static_cast<double>(v_frames));
                        }
                        if (vc.pos < static_cast<double>(v_frames)) {
                            const size_t i0 = static_cast<size_t>(vc.pos);
                            const size_t i1 = std::min(i0 + 1, v_frames - 1);
                            const float fr = static_cast<float>(vc.pos - static_cast<double>(i0));
                            const float a0 = (*vc.pcm)[i0 * 2 + 0], a1 = (*vc.pcm)[i1 * 2 + 0];
                            const float b0 = (*vc.pcm)[i0 * 2 + 1], b1 = (*vc.pcm)[i1 * 2 + 1];
                            hs_l += (a0 + (a1 - a0) * fr) * vc.gain;
                            hs_r += (b0 + (b1 - b0) * fr) * vc.gain;
                            vc.pos += static_cast<double>(vc.rate);
                            ++v;
                        } else {
                            voices[v] = voices.back();
                            voices.pop_back();
                        }
                    }

                    const float dcl = hs_l - hs_dc_x1_l + 0.998f * hs_dc_y1_l;
                    hs_dc_x1_l = hs_l; hs_dc_y1_l = dcl;
                    const float dcr = hs_r - hs_dc_x1_r + 0.998f * hs_dc_y1_r;
                    hs_dc_x1_r = hs_r; hs_dc_y1_r = dcr;
                    const float hs_pk = std::max(std::abs(dcl), std::abs(dcr));
                    hs_env = std::max(hs_pk, hs_env * 0.9998f);
                    if (hs_env < 0.75f) hs_env = 0.75f;
                    const float hs_scale = 0.75f / hs_env;
                    l += dcl * hs_scale;
                    r += dcr * hs_scale;
                }

                out[(done + i) * 2 + 0] = std::clamp(l, -1.0f, 1.0f);
                out[(done + i) * 2 + 1] = std::clamp(r, -1.0f, 1.0f);
            }
            done += chunk;
        }

        mix_ui_voices(out, avail);
        // 6.678：静默——清零输出，但混音状态与写游标照常推进，帧时/判定口径与有声跑完全一致
        if (muted_.load(std::memory_order_relaxed)) {
            std::memset(out, 0, static_cast<size_t>(avail) * CHANNELS * sizeof(float));
        }
        render->ReleaseBuffer(avail, 0);
        fill_calls_.fetch_add(1, std::memory_order_relaxed);
        tracker.on_audio_block_end(static_cast<int64_t>(avail));
        int64_t next_f = cur_f + avail;
        if (seek_epoch_.load(std::memory_order_acquire) == block_seek_ep) {
            play_frame_.store(next_f, std::memory_order_relaxed);
            int64_t dac_f = std::max<int64_t>(min_start_frame_.load(std::memory_order_acquire),
                                              next_f - static_cast<int64_t>(buf_frames));
            audible_wall_ns_.store(ho::time::now_ns(), std::memory_order_release);
            audible_frame_.store(dac_f, std::memory_order_release);
            has_seen_frame = true;
            last_seen_frame = next_f;
            if (!paused_.load(std::memory_order_relaxed)) sample_and_publish();
        } else {
            has_seen_frame = false;
        }
    }

    client->Stop();
    if (clock) clock->Release();
    render->Release();
    client->Release();
    device->Release();
    enumerator->Release();
    CoUninitialize();
}

bool AudioEngine::render_mix_wav(const Chart& chart, const std::string& out_wav_path, double start_sec, double end_sec) {
    music_pcm_.clear();
    if (!chart.settings.song_filename.empty()) {
        std::string song_path = chart.settings.chart_dir.empty()
            ? chart.settings.song_filename
            : (chart.settings.chart_dir + "\\" + chart.settings.song_filename);
        decode_song_ffmpeg(song_path);
    }
    load_or_synth_sfx();
    build_hit_frames(chart, EngineConfig::get().auto_play);

    const int64_t f_start = static_cast<int64_t>(std::llround(start_sec * SAMPLE_RATE));
    const int64_t f_end = std::max<int64_t>(f_start + 1, static_cast<int64_t>(std::llround(end_sec * SAMPLE_RATE)));
    const size_t total_out_frames = static_cast<size_t>(f_end - f_start);
    std::vector<float> mix(total_out_frames * CHANNELS, 0.0f);

    const size_t music_frames = music_pcm_.size() / 2;
    // song_gain_ 由 build_hit_frames 按混音链算好（master × MusicVolume × 关卡 volume），两条路径同源
    const float sg = song_gain_;
    // 6.640：离线混音 pip 与实时路径同一个下限（原来这里是 10%~400% 的人为硬顶，
    //   违反「不许设人为上限」且与 song_pitch_ 的口径不一致）
    const float sp = std::max(1e-4f, chart.settings.song_pitch);
    const int64_t m_start = chart.settings.separate_countdown_time ? countdown_frames_ : 0;
    if (music_frames > 0) {
        for (size_t i = 0; i < total_out_frames; ++i) {
            int64_t f = f_start + static_cast<int64_t>(i);
            if (std::abs(sp - 1.0f) <= 1e-4f) {
                int64_t mf = f - m_start + offset_frames_;
                if (mf >= 0 && static_cast<size_t>(mf) < music_frames) {
                    mix[i * 2 + 0] += music_pcm_[static_cast<size_t>(mf) * 2 + 0] * sg;
                    mix[i * 2 + 1] += music_pcm_[static_cast<size_t>(mf) * 2 + 1] * sg;
                }
            } else {
                const double mf = static_cast<double>(f - m_start) * static_cast<double>(sp) +
                                  static_cast<double>(offset_frames_);
                if (mf >= 0.0 && mf < static_cast<double>(music_frames - 1)) {
                    const size_t i0 = static_cast<size_t>(mf);
                    const float frac = static_cast<float>(mf - static_cast<double>(i0));
                    const float l0 = music_pcm_[i0 * 2 + 0], l1 = music_pcm_[(i0 + 1) * 2 + 0];
                    const float r0 = music_pcm_[i0 * 2 + 1], r1 = music_pcm_[(i0 + 1) * 2 + 1];
                    mix[i * 2 + 0] += (l0 + (l1 - l0) * frac) * sg;
                    mix[i * 2 + 1] += (r0 + (r1 - r0) * frac) * sg;
                }
            }
        }
    }

    // rate = PlaySound 的 pitch；skip = 内置采样起播偏移；dur_frames>0 到点截断（ffxPlaySound.cs:63-84）
    auto add_sample = [&](int64_t at_frame, const std::vector<float>& pcm, float gain,
                          float rate = 1.0f, int64_t skip = 0, int64_t dur_frames = 0) {
        if (pcm.empty()) return;
        const size_t pf = pcm.size() / 2;
        const float rr = std::max(1e-3f, rate);
        const int64_t n = (dur_frames > 0) ? dur_frames
                                          : static_cast<int64_t>(std::ceil(static_cast<double>(pf) / rr));
        for (int64_t k = 0; k < n; ++k) {
            const double src = static_cast<double>(std::max<int64_t>(0, skip)) + static_cast<double>(k) * rr;
            if (src >= static_cast<double>(pf)) break;
            const size_t i0 = static_cast<size_t>(src);
            const size_t i1 = std::min(i0 + 1, pf - 1);
            const float fr = static_cast<float>(src - static_cast<double>(i0));
            const int64_t gf = at_frame + k;
            if (gf < f_start || gf >= f_end) continue;
            const size_t oi = static_cast<size_t>(gf - f_start);
            mix[oi * 2 + 0] += (pcm[i0 * 2 + 0] + (pcm[i1 * 2 + 0] - pcm[i0 * 2 + 0]) * fr) * gain;
            mix[oi * 2 + 1] += (pcm[i0 * 2 + 1] + (pcm[i1 * 2 + 1] - pcm[i0 * 2 + 1]) * fr) * gain;
        }
    };

    // 倒计时踩点 / 暂停倒数 / 结束镲：与实时路径同一套（sndHat、hitSoundVolume、sndCymbalCrash）
    for (int64_t rf : ready_frames_) add_sample(rf, hihat_pcm_, hit_mix_gain_);
    for (size_t ti = 0; ti < tick_frames_.size(); ++ti) {
        add_sample(tick_frames_[ti], hihat_pcm_, ti < tick_gain_.size() ? tick_gain_[ti] : hit_mix_gain_);
    }
    if (cymbal_frame_ >= 0) add_sample(cymbal_frame_, cymbal_pcm_, hit_mix_gain_);

    if (!pseudo_bgm_mode_) {
        for (size_t hi = 0; hi < hit_frames_.size(); ++hi) {
            float g = hits_bus_ * (hi < hit_gain_.size() ? hit_gain_[hi] : 1.0f);
            const std::vector<float>* pcm = &hit_pcm_;
            if (hi < hit_sound_.size()) {
                int8_t hsi = hit_sound_[hi];
                if (hsi < 0) hsi = default_hs_;
                if (hsi >= 0 && hsi < static_cast<int8_t>(hs_samples_.size()) &&
                    !hs_samples_[static_cast<size_t>(hsi)].empty() && hsi != 6) {
                    pcm = &hs_samples_[static_cast<size_t>(hsi)];
                } else if (hsi == 6) {
                    pcm = nullptr;
                }
            }
            if (pcm) add_sample(hit_frames_[hi], *pcm, g);
        }
        for (size_t ei = 0; ei < extra_frames_.size(); ++ei) {
            const uint16_t bk = extra_bank_[ei];
            const int8_t hs = (ei < extra_hs_.size()) ? extra_hs_[ei] : -1;
            const std::vector<float>* pcm = &hit_pcm_;
            if (bk != 0 && bk <= banks_.size()) {
                pcm = &banks_[bk - 1];
            } else if (hs >= 0 && hs < static_cast<int8_t>(hs_samples_.size()) &&
                       !hs_samples_[static_cast<size_t>(hs)].empty() && hs != 6) {
                pcm = &hs_samples_[static_cast<size_t>(hs)];
            } else if (hs == 6) {
                pcm = nullptr;
            }
            if (pcm) {
                add_sample(extra_frames_[ei], *pcm, extra_gain_[ei],
                           ei < extra_pitch_.size() ? extra_pitch_[ei] : 1.0f,
                           ei < extra_skip_.size() ? extra_skip_[ei] : 0,
                           ei < extra_dur_.size() ? extra_dur_[ei] : 0);
            }
        }
        for (size_t vi = 0; vi < veh_frames_.size(); ++vi) {
            const int8_t vhs = (vi < veh_hs_.size()) ? veh_hs_[vi] : -1;
            if (vhs >= 0 && vhs < static_cast<int8_t>(hs_samples_.size()) &&
                !hs_samples_[static_cast<size_t>(vhs)].empty()) {
                add_sample(veh_frames_[vi], hs_samples_[static_cast<size_t>(vhs)], veh_gain_[vi]);
            }
        }
        for (const auto& hc : hold_cues_) {
            if (hc.kind >= 5 || hold_sfx_[hc.kind].empty()) continue;
            const auto& spcm = hold_sfx_[hc.kind];
            const int64_t sf = spcm.size() / 2;
            if (sf <= 0) continue;
            if (hc.end_f < 0) {
                add_sample(hc.start_f, spcm, hc.gain);
            } else {
                const int64_t f0 = std::max(f_start, hc.start_f);
                const int64_t f1 = std::min(f_end, hc.end_f);
                for (int64_t f = f0; f < f1; ++f) {
                    const size_t si = static_cast<size_t>((f - hc.start_f) % sf);
                    const size_t dst = static_cast<size_t>(f - f_start) * 2;
                    mix[dst + 0] += spcm[si * 2 + 0] * hc.gain;
                    mix[dst + 1] += spcm[si * 2 + 1] * hc.gain;
                }
            }
        }
    }

    FILE* fp = std::fopen(out_wav_path.c_str(), "wb");
    if (!fp) return false;
    std::vector<int16_t> pcm16(mix.size());
    for (size_t i = 0; i < mix.size(); ++i) {
        float s = std::tanh(mix[i]);
        int v = static_cast<int>(std::lround(std::clamp(s, -1.0f, 1.0f) * 32767.0f));
        pcm16[i] = static_cast<int16_t>(std::clamp(v, -32768, 32767));
    }
    const uint32_t data_bytes = static_cast<uint32_t>(pcm16.size() * sizeof(int16_t));
    const uint32_t riff_size = 36u + data_bytes;
    const uint16_t fmt_pcm = 1, ch = CHANNELS, block_align = CHANNELS * 2, bps = 16;
    const uint32_t fmt_size = 16, sr = SAMPLE_RATE, byte_rate = SAMPLE_RATE * block_align;
    std::fwrite("RIFF", 1, 4, fp); std::fwrite(&riff_size, 4, 1, fp);
    std::fwrite("WAVE", 1, 4, fp); std::fwrite("fmt ", 1, 4, fp);
    std::fwrite(&fmt_size, 4, 1, fp); std::fwrite(&fmt_pcm, 2, 1, fp);
    std::fwrite(&ch, 2, 1, fp); std::fwrite(&sr, 4, 1, fp);
    std::fwrite(&byte_rate, 4, 1, fp); std::fwrite(&block_align, 2, 1, fp);
    std::fwrite(&bps, 2, 1, fp); std::fwrite("data", 1, 4, fp);
    std::fwrite(&data_bytes, 4, 1, fp);
    if (data_bytes > 0) std::fwrite(pcm16.data(), 1, data_bytes, fp);
    std::fclose(fp);
    return true;
}

float AudioEngine::sample_volume_tracker(double song_time_sec, int freq_bin, float min_mul, float max_mul) const {
    const size_t music_frames = music_pcm_.size() / 2;
    if (music_frames == 0 || freq_bin < 0 || freq_bin >= 512) return 1.0f;
    constexpr int N = 1024;
    constexpr double kPi = 3.14159265358979323846;
    const double mf0 = (song_time_sec * static_cast<double>(SAMPLE_RATE) - static_cast<double>(music_start_frames_)) *
                           static_cast<double>(song_pitch_) +
                       static_cast<double>(offset_frames_);
    double re[N]{};
    double im[N]{};
    for (int n = 0; n < N; ++n) {
        const double mf = mf0 + static_cast<double>(n) * static_cast<double>(song_pitch_);
        float s = 0.0f;
        if (mf >= 0.0 && mf < static_cast<double>(music_frames - 1)) {
            const size_t i0 = static_cast<size_t>(mf);
            const float frac = static_cast<float>(mf - static_cast<double>(i0));
            const float l0 = music_pcm_[i0 * 2];
            const float l1 = music_pcm_[(i0 + 1) * 2];
            s = (l0 + (l1 - l0) * frac) * song_gain_;
        }
        const double a = (2.0 * kPi * static_cast<double>(n)) / static_cast<double>(N - 1);
        const double w = 0.35875 - 0.48829 * std::cos(a) + 0.14128 * std::cos(2.0 * a) - 0.01168 * std::cos(3.0 * a);
        re[n] = static_cast<double>(s) * w;
    }
    for (int i = 1, j = 0; i < N; ++i) {
        int bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            std::swap(re[i], re[j]);
            std::swap(im[i], im[j]);
        }
    }
    for (int len = 2; len <= N; len <<= 1) {
        const double ang = -2.0 * kPi / static_cast<double>(len);
        const double wlen_r = std::cos(ang);
        const double wlen_i = std::sin(ang);
        for (int i = 0; i < N; i += len) {
            double wr = 1.0, wi = 0.0;
            const int half = len >> 1;
            for (int j = 0; j < half; ++j) {
                const int u_idx = i + j;
                const int v_idx = u_idx + half;
                const double vr = re[v_idx] * wr - im[v_idx] * wi;
                const double vi = re[v_idx] * wi + im[v_idx] * wr;
                re[v_idx] = re[u_idx] - vr;
                im[v_idx] = im[u_idx] - vi;
                re[u_idx] += vr;
                im[u_idx] += vi;
                const double next_wr = wr * wlen_r - wi * wlen_i;
                wi = wr * wlen_i + wi * wlen_r;
                wr = next_wr;
            }
        }
    }
    const double mag = std::max(1e-7, std::hypot(re[freq_bin], im[freq_bin]) / static_cast<double>(N));
    const float out = static_cast<float>(std::log(mag) / 10.0 * static_cast<double>(max_mul - min_mul) +
                                         static_cast<double>(min_mul));
    return std::clamp(out, 0.0f, 1.0f);
}
