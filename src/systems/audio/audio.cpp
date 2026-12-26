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
    if (!load_wav_asset("hitsounds\\Kick.wav", hit_pcm_) &&
        !load_wav_pcm("D:\\A Dance of Python and C++\\sounds\\hit.wav", hit_pcm_) &&
        !load_wav_pcm("sounds\\hit.wav", hit_pcm_)) {
        synth_click(hit_pcm_, 1200.0, 0.06, 0.55f);
    }
    if (!load_wav_pcm("D:\\A Dance of Python and C++\\sounds\\ready.wav", ready_pcm_) &&
        !load_wav_pcm("sounds\\ready.wav", ready_pcm_)) {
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
}

void AudioEngine::build_hit_frames(const Chart& chart) {
    countdown_frames_ = static_cast<int64_t>((chart.countdown_ns / 1e9) * SAMPLE_RATE);
    music_start_frames_ = chart.settings.separate_countdown_time ? countdown_frames_ : 0;
    offset_frames_ = static_cast<int64_t>((chart.settings.offset_ms / 1000.0) * SAMPLE_RATE);

    ready_frames_.clear();
    int ticks = std::max(1, chart.settings.countdown_ticks);
    for (int k = 0; k < ticks; ++k) {
        ready_frames_.push_back((countdown_frames_ * k) / ticks);
    }

    double dur_s = std::max(1.0, static_cast<double>(chart.total_duration_ns) / 1e9);
    const size_t PLAY = chart.playable();          // 6.305：全部砖都可击打（不再有补的终点砖）
    double density = static_cast<double>(PLAY) / dur_s;
    pseudo_bgm_mode_ = chart.settings.song_filename.empty() && (density > 300.0);
    // 跳过 6.312 起始垫砖 tiles[0]（t=0, dt=0），避免倒计时 0.0s 处误触发击打音
    const size_t HIT_BEGIN = (chart.tiles.size() > 1 && chart.tiles[0].t_ns == 0 && chart.tiles[0].dt_ns == 0) ? 1 : 0;
    const size_t HIT_END = chart.tiles.size();

    hit_frames_.clear();
    hit_gain_.clear();
    hit_sound_.clear();
    extra_frames_.clear();
    extra_bank_.clear();
    extra_gain_.clear();
    extra_hs_.clear();
    banks_.clear();
    hold_cues_.clear();
    // SetHitsound / SetHoldsound：按事件时间表取每一下的采样与音量（真采样，不再靠增益近似音色）
    const float base_hs_vol = std::clamp(chart.settings.hitsound_volume, 0.0f, 2.0f);
    auto state_at_time = [&](int64_t t_ns, float& g, int8_t& hs) {
        g = base_hs_vol;
        hs = -1;
        for (const auto& he : chart.hitsound_events) {
            if (he.t_ns > t_ns) break;
            if (he.hold_len == -2.0f) continue;   // PlaySound 不影响常规击打音
            g = std::clamp(he.volume, 0.0f, 2.0f);
            hs = static_cast<int8_t>(he.hitsound);
        }
    };
    if (pseudo_bgm_mode_) {
        hit_frames_.reserve(PLAY);
        for (size_t i = HIT_BEGIN; i < HIT_END; ++i) {
            if (i > 0 && chart.tiles[i - 1].is_midspin) continue;
            float g = 1.0f; int8_t hs = -1;
            state_at_time(chart.tiles[i].t_ns, g, hs);
            hit_frames_.push_back(static_cast<int64_t>(std::llround((chart.tiles[i].t_ns / 1e9) * SAMPLE_RATE)));
            hit_gain_.push_back(g);
            hit_sound_.push_back(hs);
        }
        std::printf("[Audio] Pseudo-BGM mode active: %zu hitsounds (%.0f/sec)\n",
                    hit_frames_.size(), density);
    } else {
        hit_frames_.reserve(std::min<size_t>(PLAY, 250000));
        constexpr int64_t min_gap_frames = static_cast<int64_t>(0.015 * SAMPLE_RATE); // 15 ms spam throttle
        int64_t last_f = -min_gap_frames;

        for (size_t i = HIT_BEGIN; i < HIT_END; ++i) {
            if (i > 0 && chart.tiles[i - 1].is_midspin) continue;
            int64_t f = static_cast<int64_t>((chart.tiles[i].t_ns / 1e9) * SAMPLE_RATE);
            if (f - last_f >= min_gap_frames) {
                float g = 1.0f; int8_t hs = -1;
                state_at_time(chart.tiles[i].t_ns, g, hs);
                hit_frames_.push_back(f);
                hit_gain_.push_back(g);
                hit_sound_.push_back(hs);
                last_f = f;
            }
        }
    }
    // 6.648：Pause 的 countdownTicks → 暂停末尾的"倒数"击打。
    //   SRC: scrConductor.cs:442-455 —— 对每个 countdownTicks>0 的地板 i 排 ticks 下，
    //   时刻 = floor[i+1].entryTime − (ticks−j)·crotchet/speed/pitch（j=1..ticks），采样/音量取当时的 HitSound 状态。
    //   原版不额外裁剪"暂停比倒数短"的情况（倒数会提前到暂停开始之前），这里照抄，不擅自夹。
    tick_frames_.clear();
    tick_gain_.clear();
    tick_hs_.clear();
    {
        const double pm = ho::time::pitch_mul(chart.settings.song_pitch);
        std::vector<int64_t> fr;
        std::vector<float> gn;
        std::vector<int8_t> hsn;
        for (size_t i = 1; i + 1 < chart.tiles.size(); ++i) {
            const int ticks = chart.tiles[i].pause_ticks;
            if (ticks <= 0) continue;
            const double bn = ho::time::beat_ns(chart.tiles[i].bpm, pm);
            const int64_t end_ns = chart.tiles[i + 1].t_ns;
            for (int j = 1; j <= ticks; ++j) {
                const int64_t tn = end_ns - static_cast<int64_t>(std::llround(bn * j));
                if (tn < 0) continue;
                float g = 1.0f; int8_t hsv = -1;
                state_at_time(tn, g, hsv);
                fr.push_back(static_cast<int64_t>((tn / 1e9) * SAMPLE_RATE));
                gn.push_back(g);
                hsn.push_back(hsv);
            }
        }
        if (!fr.empty()) {
            std::vector<size_t> ord(fr.size());
            for (size_t k = 0; k < ord.size(); ++k) ord[k] = k;
            std::stable_sort(ord.begin(), ord.end(), [&](size_t a, size_t b) { return fr[a] < fr[b]; });
            tick_frames_.reserve(fr.size());
            tick_gain_.reserve(fr.size());
            tick_hs_.reserve(fr.size());
            for (size_t k : ord) {
                tick_frames_.push_back(fr[k]);
                tick_gain_.push_back(gn[k]);
                tick_hs_.push_back(hsn[k]);
            }
            std::fprintf(stderr, "[Audio] pause countdown ticks: %zu\n", tick_frames_.size());
        }
    }
    if (EngineConfig::get().hsdbg) {
        std::printf("[Audio][HSDBG] hits=%zu hs events=%zu first:", hit_frames_.size(), chart.hitsound_events.size());
        for (size_t i = 0; i < hit_sound_.size() && i < 12; ++i) std::printf(" %d", static_cast<int>(hit_sound_[i]));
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
            int bank = 0;
            int8_t hs = -1;
            if (!pe.key.empty()) {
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
                    } else if (pe.hitsound >= 0 && pe.hitsound < static_cast<int16_t>(hs_samples_.size()) &&
                               !hs_samples_[static_cast<size_t>(pe.hitsound)].empty()) {
                        hs = static_cast<int8_t>(pe.hitsound);   // 内置原版采样
                    }
                }
            }
            int64_t f = static_cast<int64_t>((pe.t_ns / 1e9) * SAMPLE_RATE);
            extra_frames_.push_back(f);
            extra_bank_.push_back(static_cast<uint16_t>(bank));
            extra_gain_.push_back(std::clamp(pe.volume, 0.0f, 2.0f));
            extra_hs_.push_back(hs);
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
            const float vol = std::clamp(cur_hs.volume, 0.0f, 2.0f);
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
}

bool AudioEngine::init(const Chart& chart) {
    shutdown();
    load_or_synth_sfx();
    build_hit_frames(chart);
    song_gain_ = 0.85f * std::clamp(chart.settings.song_volume, 0.0f, 2.0f);
    song_pitch_ = std::max(1e-4f, chart.settings.song_pitch);

    if (!chart.settings.song_filename.empty()) {
        std::string song_path = chart.settings.chart_dir + "\\" + chart.settings.song_filename;
        decode_song_ffmpeg(song_path);
    }

    play_frame_.store(0, std::memory_order_relaxed);
    audible_frame_.store(0, std::memory_order_relaxed);
    audible_wall_ns_.store(0, std::memory_order_relaxed);
    last_time_ns_.store(0, std::memory_order_relaxed);
    paused_.store(false, std::memory_order_relaxed);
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
}

void AudioEngine::play() {
    // 6.640：恢复播放时把"外推基准"刷新到此刻。audible_wall_ns_ 只在 fill 里更新，
    //   暂停期间不外推；不刷新的话恢复首帧的 dt = now - 暂停前的 t0，被 clamp 成 40 ms，
    //   且 last_time_ns_ 单调锁死 ⇒ 每暂停一次视频就永久比音频超前 ~40 ms。
    audible_wall_ns_.store(ho::time::now_ns(), std::memory_order_relaxed);
    paused_.store(false, std::memory_order_relaxed);
}
void AudioEngine::pause() { paused_.store(true, std::memory_order_relaxed); }
void AudioEngine::toggle_pause() {
    // 6.640：空格起播/暂停走的是这一条（不是 play()），恢复时同样要刷新外推基准，
    //   否则恢复首帧 dt 被 clamp 到 40 ms，视频永久超前音频（见 play() 注释）。
    const bool was_paused = paused_.load(std::memory_order_relaxed);
    if (was_paused) audible_wall_ns_.store(ho::time::now_ns(), std::memory_order_relaxed);
    paused_.store(!was_paused, std::memory_order_relaxed);
}
void AudioEngine::restart() {
    play_frame_.store(0, std::memory_order_relaxed);
    audible_frame_.store(0, std::memory_order_relaxed);
    audible_wall_ns_.store(0, std::memory_order_relaxed);
    last_time_ns_.store(0, std::memory_order_relaxed);
    seek_epoch_.fetch_add(1, std::memory_order_relaxed);
}
void AudioEngine::toggle_hitsound() { hitsound_on_.store(!hitsound_on_.load(std::memory_order_relaxed), std::memory_order_relaxed); }

void AudioEngine::seek_delta_sec(double delta_sec) {
    int64_t cur = play_frame_.load(std::memory_order_relaxed);
    int64_t nxt = std::max<int64_t>(0, cur + static_cast<int64_t>(delta_sec * SAMPLE_RATE));
    play_frame_.store(nxt, std::memory_order_relaxed);
    audible_frame_.store(nxt, std::memory_order_relaxed);
    last_time_ns_.store((nxt * 1000000000LL) / SAMPLE_RATE, std::memory_order_relaxed);
    audible_wall_ns_.store(ho::time::now_ns(), std::memory_order_relaxed);
    seek_epoch_.fetch_add(1, std::memory_order_relaxed);
}

int64_t AudioEngine::get_time_ns() const {
    int64_t base_f = audible_frame_.load(std::memory_order_acquire);
    int64_t base_ns = (base_f * 1000000000LL) / SAMPLE_RATE;
    int64_t ns = base_ns;
    if (!paused_.load(std::memory_order_relaxed)) {
        int64_t t0 = audible_wall_ns_.load(std::memory_order_acquire);
        if (t0 > 0) {
            int64_t dt_ns = std::clamp<int64_t>(ho::time::now_ns() - t0, 0LL, 40000000LL);
            ns = base_ns + dt_ns;
        }
    }
    int64_t prev = last_time_ns_.load(std::memory_order_relaxed);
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

    if (FAILED(hr) || !render) {
        // Fallback silent high-precision clock if no audio device exists
        auto last = std::chrono::steady_clock::now();
        while (running_.load(std::memory_order_relaxed)) {
            Sleep(5);
            auto now = std::chrono::steady_clock::now();
            double dt = std::chrono::duration<double>(now - last).count();
            last = now;
            if (!paused_.load(std::memory_order_relaxed)) {
                int64_t f = play_frame_.fetch_add(static_cast<int64_t>(dt * SAMPLE_RATE), std::memory_order_relaxed);
                audible_frame_.store(f, std::memory_order_relaxed);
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

    struct ActiveVoice {
        const std::vector<float>* pcm;
        size_t pos;
        float gain;
        int64_t end_f = -1;
        bool loop = false;
    };
    std::vector<ActiveVoice> voices;
    voices.reserve(32);

    int64_t last_seen_frame = -1;
    size_t ready_idx = 0;
    size_t hit_idx = 0;
    size_t extra_idx = 0;
    size_t hold_idx = 0;
    size_t tick_idx = 0;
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

    while (running_.load(std::memory_order_relaxed)) {
        UINT32 padding = 0;
        if (FAILED(client->GetCurrentPadding(&padding))) break;
        UINT32 avail = buf_frames - padding;
        if (avail == 0) {
            Sleep(2);
            continue;
        }

        BYTE* data = nullptr;
        if (FAILED(render->GetBuffer(avail, &data))) break;
        float* out = reinterpret_cast<float*>(data);

        if (paused_.load(std::memory_order_relaxed)) {
            std::memset(out, 0, avail * CHANNELS * sizeof(float));
            render->ReleaseBuffer(avail, 0);
            Sleep(5);
            continue;
        }

        const uint64_t block_seek_ep = seek_epoch_.load(std::memory_order_acquire);
        int64_t cur_f = play_frame_.load(std::memory_order_relaxed);
        // Handle seek / restart
        if (last_seen_frame < 0 || cur_f < last_seen_frame || (cur_f - last_seen_frame) > SAMPLE_RATE / 2) {
            voices.clear();
            dc_x1 = dc_y1 = lp_x1 = lp_x2 = lp_y1 = lp_y2 = 0.0f;
            env_peak = 0.25f;
            ready_idx = static_cast<size_t>(std::lower_bound(ready_frames_.begin(), ready_frames_.end(), cur_f) - ready_frames_.begin());
            hit_idx = static_cast<size_t>(std::lower_bound(hit_frames_.begin(), hit_frames_.end(), cur_f) - hit_frames_.begin());
            extra_idx = static_cast<size_t>(std::lower_bound(extra_frames_.begin(), extra_frames_.end(), cur_f) - extra_frames_.begin());
            tick_idx = static_cast<size_t>(std::lower_bound(tick_frames_.begin(), tick_frames_.end(), cur_f) - tick_frames_.begin());
            hold_idx = static_cast<size_t>(std::lower_bound(hold_cues_.begin(), hold_cues_.end(), cur_f,
                [](const HoldCue& c, int64_t f) { return c.start_f < f; }) - hold_cues_.begin());
        }

        bool hs = hitsound_on_.load(std::memory_order_relaxed);

        for (UINT32 i = 0; i < avail; ++i) {
            int64_t f = cur_f + i;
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
                    l += music_pcm_[static_cast<size_t>(mf) * 2 + 0] * song_gain_;
                    r += music_pcm_[static_cast<size_t>(mf) * 2 + 1] * song_gain_;
                }
            } else if (music_frames > 1) {
                const double mf = static_cast<double>(f - music_start_frames_) * static_cast<double>(song_pitch_) +
                                  static_cast<double>(offset_frames_);
                if (mf >= 0.0 && mf < static_cast<double>(music_frames - 1)) {
                    const size_t i0 = static_cast<size_t>(mf);
                    const float frac = static_cast<float>(mf - static_cast<double>(i0));
                    const float l0 = music_pcm_[i0 * 2 + 0], l1 = music_pcm_[(i0 + 1) * 2 + 0];
                    const float r0 = music_pcm_[i0 * 2 + 1], r1 = music_pcm_[(i0 + 1) * 2 + 1];
                    l += (l0 + (l1 - l0) * frac) * song_gain_;
                    r += (r0 + (r1 - r0) * frac) * song_gain_;
                }
            }

            if (hs) {
                while (ready_idx < ready_frames_.size() && ready_frames_[ready_idx] <= f) {
                    if (ready_frames_[ready_idx] == f && !ready_pcm_.empty()) {
                        voices.push_back({&ready_pcm_, 0, 0.55f});
                    }
                    ready_idx++;
                }
                // 6.648：Pause 的 countdownTicks 倒数击打（scrConductor.cs:442-455）。
                //   与常规击打音同一套开关/采样/音量；跟 pseudo-BGM 无关，所以放在分支之前。
                while (tick_idx < tick_frames_.size() && tick_frames_[tick_idx] <= f) {
                    if (tick_frames_[tick_idx] == f && voices.size() < 24) {
                        const float g = 0.45f * (tick_idx < tick_gain_.size() ? tick_gain_[tick_idx] : 1.0f);
                        const int8_t ths = (tick_idx < tick_hs_.size()) ? tick_hs_[tick_idx] : -1;
                        const std::vector<float>* pcm = &hit_pcm_;
                        if (ths >= 0 && ths < static_cast<int8_t>(hs_samples_.size()) &&
                            !hs_samples_[static_cast<size_t>(ths)].empty() && ths != 6) {
                            pcm = &hs_samples_[static_cast<size_t>(ths)];
                        } else if (ths == 6) {
                            pcm = nullptr;
                        }
                        if (pcm && !pcm->empty()) voices.push_back({pcm, 0, g, -1, false});
                    }
                    tick_idx++;
                }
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
                    l += s;
                    r += s;
                } else {
                    while (hit_idx < hit_frames_.size() && hit_frames_[hit_idx] <= f) {
                        if (hit_frames_[hit_idx] == f && voices.size() < 24) {
                            float g = 0.45f * (hit_idx < hit_gain_.size() ? hit_gain_[hit_idx] : 1.0f);
                            const std::vector<float>* pcm = &hit_pcm_;
                            if (hit_idx < hit_sound_.size()) {
                                const int8_t hs = hit_sound_[hit_idx];
                                if (hs >= 0 && hs < static_cast<int8_t>(hs_samples_.size()) &&
                                    !hs_samples_[static_cast<size_t>(hs)].empty() &&
                                    hs != 6 /* None */) {
                                    pcm = &hs_samples_[static_cast<size_t>(hs)];
                                } else if (hs == 6) {
                                    pcm = nullptr;   // HitSound.None：这一下不出声
                                }
                            }
                            if (pcm && !pcm->empty()) voices.push_back({pcm, 0, g});
                        }
                        hit_idx++;
                    }
                    while (extra_idx < extra_frames_.size() && extra_frames_[extra_idx] <= f) {
                        if (extra_frames_[extra_idx] == f && voices.size() < 24) {
                            const uint16_t bk = extra_bank_[extra_idx];
                            const int8_t hs = (extra_idx < extra_hs_.size()) ? extra_hs_[extra_idx] : -1;
                            const std::vector<float>* pcm = &hit_pcm_;
                            if (bk != 0 && bk <= banks_.size()) {
                                pcm = &banks_[bk - 1];
                            } else if (hs >= 0 && hs < static_cast<int8_t>(hs_samples_.size()) &&
                                       !hs_samples_[static_cast<size_t>(hs)].empty() && hs != 6) {
                                pcm = &hs_samples_[static_cast<size_t>(hs)];
                            } else if (hs == 6) {
                                pcm = nullptr;
                            }
                            if (pcm && !pcm->empty()) voices.push_back({pcm, 0, extra_gain_[extra_idx], -1, false});
                        }
                        extra_idx++;
                    }
                    while (hold_idx < hold_cues_.size() && hold_cues_[hold_idx].start_f <= f) {
                        const auto& hc = hold_cues_[hold_idx];
                        if (hc.start_f == f && voices.size() < 24 && hc.kind < 5 && !hold_sfx_[hc.kind].empty()) {
                            voices.push_back({&hold_sfx_[hc.kind], 0, hc.gain, hc.end_f, hc.end_f >= 0});
                        }
                        hold_idx++;
                    }
                }

                for (size_t v = 0; v < voices.size();) {
                    auto& vc = voices[v];
                    size_t v_frames = vc.pcm->size() / 2;
                    if (vc.end_f >= 0 && f >= vc.end_f) {
                        voices[v] = voices.back();
                        voices.pop_back();
                        continue;
                    }
                    if (vc.loop && v_frames > 0 && vc.pos >= v_frames) vc.pos %= v_frames;
                    if (vc.pos < v_frames) {
                        l += (*vc.pcm)[vc.pos * 2 + 0] * vc.gain;
                        r += (*vc.pcm)[vc.pos * 2 + 1] * vc.gain;
                        vc.pos++;
                        ++v;
                    } else {
                        voices[v] = voices.back();
                        voices.pop_back();
                    }
                }
            }

            out[i * 2 + 0] = std::clamp(l, -1.0f, 1.0f);
            out[i * 2 + 1] = std::clamp(r, -1.0f, 1.0f);
        }

        render->ReleaseBuffer(avail, 0);
        fill_calls_.fetch_add(1, std::memory_order_relaxed);
        int64_t next_f = cur_f + avail;
        if (seek_epoch_.load(std::memory_order_acquire) == block_seek_ep) {
            play_frame_.store(next_f, std::memory_order_relaxed);
            int64_t dac_f = std::max<int64_t>(0, next_f - static_cast<int64_t>(buf_frames));
            audible_wall_ns_.store(ho::time::now_ns(), std::memory_order_release);
            audible_frame_.store(dac_f, std::memory_order_release);
            last_seen_frame = next_f;
        } else {
            last_seen_frame = -1;
        }
    }

    client->Stop();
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
    build_hit_frames(chart);

    const int64_t f_start = std::max<int64_t>(0, static_cast<int64_t>(std::llround(start_sec * SAMPLE_RATE)));
    const int64_t f_end = std::max<int64_t>(f_start + 1, static_cast<int64_t>(std::llround(end_sec * SAMPLE_RATE)));
    const size_t total_out_frames = static_cast<size_t>(f_end - f_start);
    std::vector<float> mix(total_out_frames * CHANNELS, 0.0f);

    const size_t music_frames = music_pcm_.size() / 2;
    const float sg = 0.85f * std::clamp(chart.settings.song_volume, 0.0f, 2.0f);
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

    auto add_sample = [&](int64_t at_frame, const std::vector<float>& pcm, float gain) {
        if (pcm.empty()) return;
        const size_t pf = pcm.size() / 2;
        for (size_t k = 0; k < pf; ++k) {
            int64_t gf = at_frame + static_cast<int64_t>(k);
            if (gf < f_start || gf >= f_end) continue;
            size_t oi = static_cast<size_t>(gf - f_start);
            mix[oi * 2 + 0] += pcm[k * 2 + 0] * gain;
            mix[oi * 2 + 1] += pcm[k * 2 + 1] * gain;
        }
    };

    for (int64_t rf : ready_frames_) {
        add_sample(rf, ready_pcm_, 0.55f);
    }

    if (!pseudo_bgm_mode_) {
        for (size_t hi = 0; hi < hit_frames_.size(); ++hi) {
            float g = 0.45f * (hi < hit_gain_.size() ? hit_gain_[hi] : 1.0f);
            const std::vector<float>* pcm = &hit_pcm_;
            if (hi < hit_sound_.size()) {
                const int8_t hs = hit_sound_[hi];
                if (hs >= 0 && hs < static_cast<int8_t>(hs_samples_.size()) &&
                    !hs_samples_[static_cast<size_t>(hs)].empty() && hs != 6) {
                    pcm = &hs_samples_[static_cast<size_t>(hs)];
                } else if (hs == 6) {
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
            if (pcm) add_sample(extra_frames_[ei], *pcm, extra_gain_[ei]);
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
