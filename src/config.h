// config.h — 环境变量/命令行开关的唯一读取点（EngineConfig：dump 开关、NOFILTER 之类）。
#pragma once

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

// Startup-cached environment configuration.
// Eliminates 230+ per-frame std::getenv() CRT-lock scans across renderer/vfx/chart/camera/main.
struct EngineConfig {
    // Hot-path boolean flags (direct struct field access = 1 instruction)
    bool dbg = false;
    bool dbg2 = false;
    bool prof = false;
    bool decodbg = false;
    bool decolist = false;
    bool decdrop = false;
    bool decoscreen = false;
    bool fdbg = false;
    bool tdbg = false;
    bool hsdbg = false;
    bool norc = false;
    bool noflash = false;
    bool bgflash_off = false;
    bool nopart = false;
    bool notext = false;
    bool noimg = false;
    bool nodeco = false;
    bool nohom = false;
    bool nobloom = false;
    bool nobloomrt = false;
    bool nofilter = false;
    bool noglow = false;
    bool notex = false;
    bool nopopup = false;
    bool noanim = false;
    bool noblur = false;
    bool nohalf = false;
    bool notile = false;
    bool notiledraw = false;
    bool nofish = false;
    bool nochroma = false;
    bool noarcade = false;
    bool nobg = false;
    bool noplanet = false;
    bool noportal = false;
    bool nomask = false;
    bool rnohud = false;
    bool camexp = false;
    bool noviswin = false;
    bool noprecull = false;
    bool sortold = false;
    bool sortstd = false;
    bool sprbatch_off = false;
    bool scene_hdr = false;
    bool bgsep = false;
    bool pivot = false;
    bool dumpbloom = false;
    bool showbloom = false;
    bool blurraw = false;
    bool blurmodel = false;
    bool tcache_off = false;
    bool homnobg = false;
    bool midspin_off = false;
    bool flog = false;
    bool rottrace = false;
    bool camdbg = false;
    bool rotdbg = false;
    bool freecam = false;
    bool hud_force = false;
    bool snaphud = false;

    // Hot-path numeric/string overrides
    int w = 0;
    int h = 0;
    double maxfps = 0.0;
    bool has_maxfps = false;
    double rstart = 0.0;
    bool has_rstart = false;
    double rwarm = 1.0;
    double ortho = 0.0;
    bool has_ortho = false;
    double bloom_gain = 1.0;
    bool has_bloom_gain = false;
    double blur_step = 0.0;
    bool has_blur_step = false;
    double deco_ppu = 100.0;
    std::vector<std::string> skipimg;

    // 音频混音链（原版 Persistence 五个滑条 + RDC.auto，0..10 与游戏内同刻度）
    //   scrController.cs:2722-2734 `AudioListener.volume = 0.5*(globalVolume/10)^2`、
    //   `SetMixerVolume("MusicVolume"/"HitsoundsVolume"/"SfxVolume"/"InterfaceVolume", v/10)`。
    bool auto_play = false;      // = RDC.auto：scnGame.cs:1629 `fastTakeoff = RDC.auto && seqID == 0`
    double vol_global = 10.0;
    double vol_music = 10.0;
    double vol_hits = 10.0;
    double vol_sfx = 10.0;
    double vol_iface = 10.0;

    // 6.728：时间校准 / 前奏跳过 / 速通倍率（默认与原版一致）
    double speed_trial = 1.0;        // HYPERORBIT_SPEEDTRIAL（> 0 生效）
    double input_offset_ms = 0.0;    // HYPERORBIT_INPUT_OFFSET（scrConductor.calibration_i * 1000）
    double visual_offset_ms = 0.0;   // HYPERORBIT_VISUAL_OFFSET（scrConductor.calibration_v * 1000）
    int skip_intro_mode = 1;         // HYPERORBIT_SKIP_INTRO（never=0 / after_first=1 默认 / always=2）
    bool async_input = true;         // HYPERORBIT_ASYNC_INPUT（0 关闭；默认开启独立 RawInput 线程）
    int checkpoint = 0;              // HYPERORBIT_CHECKPOINT（>0 从指定检查点砖序号起播）

    static const EngineConfig& get() {
        static const EngineConfig inst = load_once();
        return inst;
    }

    bool has(std::string_view key) const noexcept {
        return find_raw(key) != nullptr;
    }

    const char* raw(std::string_view key) const noexcept {
        return find_raw(key);
    }

    int as_int(std::string_view key, int def = 0) const noexcept {
        const char* v = find_raw(key);
        return v ? std::atoi(v) : def;
    }

    double as_double(std::string_view key, double def = 0.0) const noexcept {
        const char* v = find_raw(key);
        return v ? std::atof(v) : def;
    }

private:
    std::vector<std::pair<std::string, std::string>> raw_vars_;

    const char* find_raw(std::string_view key) const noexcept {
        auto it = std::lower_bound(
            raw_vars_.begin(), raw_vars_.end(), key,
            [](const auto& kv, std::string_view k) { return kv.first < k; }
        );
        if (it != raw_vars_.end() && it->first == key) {
            return it->second.c_str();
        }
        return nullptr;
    }

    static EngineConfig load_once() {
        EngineConfig c;
        if (LPWCH env_block = GetEnvironmentStringsW()) {
            const wchar_t* p = env_block;
            while (*p) {
                const wchar_t* eq = wcschr(p, L'=');
                if (eq && eq > p) {
                    std::wstring wk(p, eq);
                    if (wk.rfind(L"HYPERORBIT_", 0) == 0 || wk == L"HSDBG") {
                        int klen = WideCharToMultiByte(CP_UTF8, 0, wk.data(), static_cast<int>(wk.size()), nullptr, 0, nullptr, nullptr);
                        std::string k(static_cast<size_t>(klen), '\0');
                        WideCharToMultiByte(CP_UTF8, 0, wk.data(), static_cast<int>(wk.size()), k.data(), klen, nullptr, nullptr);

                        const wchar_t* wv = eq + 1;
                        int wvlen = static_cast<int>(wcslen(wv));
                        int vlen = WideCharToMultiByte(CP_UTF8, 0, wv, wvlen, nullptr, 0, nullptr, nullptr);
                        std::string v(static_cast<size_t>(vlen), '\0');
                        if (vlen > 0) {
                            WideCharToMultiByte(CP_UTF8, 0, wv, wvlen, v.data(), vlen, nullptr, nullptr);
                        }
                        c.raw_vars_.emplace_back(std::move(k), std::move(v));
                    }
                }
                p += wcslen(p) + 1;
            }
            FreeEnvironmentStringsW(env_block);
        }
        std::sort(c.raw_vars_.begin(), c.raw_vars_.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });

        c.dbg = c.has("HYPERORBIT_DBG");
        c.dbg2 = c.has("HYPERORBIT_DBG2");
        c.prof = c.has("HYPERORBIT_PROF");
        c.decodbg = c.has("HYPERORBIT_DECODBG");
        c.decolist = c.has("HYPERORBIT_DECOLIST");
        c.decdrop = c.has("HYPERORBIT_DECDROP");
        c.decoscreen = c.has("HYPERORBIT_DECOSCREEN");
        c.fdbg = c.has("HYPERORBIT_FDBG");
        c.tdbg = c.has("HYPERORBIT_TDBG");
        c.hsdbg = c.has("HSDBG");
        c.norc = c.has("HYPERORBIT_NORC");
        c.noflash = c.has("HYPERORBIT_NOFLASH");
        if (const char* s = c.raw("HYPERORBIT_BGFLASH")) c.bgflash_off = (std::atoi(s) == 0);
        c.nopart = c.has("HYPERORBIT_NOPART");
        c.notext = c.has("HYPERORBIT_NOTEXT");
        c.noimg = c.has("HYPERORBIT_NOIMG");
        c.nodeco = (c.as_int("HYPERORBIT_NODECO", 0) != 0) || c.has("HYPERORBIT_NODECO");
        if (const char* s = c.raw("HYPERORBIT_NODECO")) {
            c.nodeco = (*s == '\0') ? true : (std::atoi(s) != 0);
        }
        c.nohom = c.has("HYPERORBIT_NOHOM");
        c.nobloom = c.has("HYPERORBIT_NOBLOOM");
        c.nobloomrt = c.has("HYPERORBIT_NOBLOOMRT");
        c.nofilter = c.has("HYPERORBIT_NOFILTER");
        c.noglow = c.has("HYPERORBIT_NOGLOW");
        c.notex = c.has("HYPERORBIT_NOTEX");
        c.nopopup = c.has("HYPERORBIT_NOPOPUP");
        c.noanim = c.has("HYPERORBIT_NOANIM");
        c.noblur = c.has("HYPERORBIT_NOBLUR");
        c.nohalf = c.has("HYPERORBIT_NOHALF");
        c.notile = c.has("HYPERORBIT_NOTILE");
        c.notiledraw = c.has("HYPERORBIT_NOTILEDRAW");
        c.nofish = c.has("HYPERORBIT_NOFISH");
        c.nochroma = c.has("HYPERORBIT_NOCHROMA");
        c.noarcade = c.has("HYPERORBIT_NOARCADE");
        c.nobg = c.has("HYPERORBIT_NOBG");
        c.noplanet = c.has("HYPERORBIT_NOPLANET");
        c.noportal = c.has("HYPERORBIT_NOPORTAL");
        c.nomask = c.has("HYPERORBIT_NOMASK");
        c.rnohud = c.has("HYPERORBIT_RNOHUD");
        c.camexp = c.has("HYPERORBIT_CAMEXP");
        c.noviswin = c.has("HYPERORBIT_NOVISWIN");
        c.noprecull = c.has("HYPERORBIT_NOPRECULL");
        c.sortold = c.has("HYPERORBIT_SORTOLD");
        c.sortstd = c.has("HYPERORBIT_SORTSTD");
        if (const char* s = c.raw("HYPERORBIT_SPRBATCH")) c.sprbatch_off = (std::atoi(s) == 0);
        if (const char* s = c.raw("HYPERORBIT_SCENEHDR")) c.scene_hdr = (std::atoi(s) != 0);
        if (const char* s = c.raw("HYPERORBIT_BGSEP")) c.bgsep = (std::atoi(s) != 0);
        if (const char* s = c.raw("HYPERORBIT_PIVOT")) c.pivot = (std::atoi(s) != 0);
        c.dumpbloom = c.has("HYPERORBIT_DUMPBLOOM");
        c.showbloom = c.has("HYPERORBIT_SHOWBLOOM");
        c.blurraw = c.has("HYPERORBIT_BLURRAW");
        if (const char* s = c.raw("HYPERORBIT_BLURMODEL")) c.blurmodel = (std::atoi(s) != 0);
        c.tcache_off = c.has("HYPERORBIT_TCACHE_OFF");
        c.homnobg = c.has("HYPERORBIT_HOMNOBG");
        c.midspin_off = c.has("HYPERORBIT_MIDSPIN_OFF");
        c.flog = c.has("HYPERORBIT_FLOG");
        c.rottrace = c.has("HYPERORBIT_ROTTRACE");
        c.camdbg = c.has("HYPERORBIT_CAMDBG");
        c.rotdbg = c.has("HYPERORBIT_ROTDBG");
        c.freecam = c.has("HYPERORBIT_FREECAM");
        c.hud_force = c.has("HYPERORBIT_HUD");
        c.snaphud = c.has("HYPERORBIT_SNAPHUD");

        if (const char* s = c.raw("HYPERORBIT_W")) c.w = (std::max)(64, std::atoi(s));
        if (const char* s = c.raw("HYPERORBIT_H")) c.h = (std::max)(64, std::atoi(s));
        if (const char* s = c.raw("HYPERORBIT_MAXFPS")) {
            c.maxfps = std::atof(s);
            c.has_maxfps = true;
        }
        if (const char* s = c.raw("HYPERORBIT_RSTART")) {
            c.rstart = std::atof(s);
            c.has_rstart = true;
        }
        if (const char* s = c.raw("HYPERORBIT_RWARM")) c.rwarm = std::atof(s);
        if (const char* s = c.raw("HYPERORBIT_ORTHO")) {
            c.ortho = std::atof(s);
            c.has_ortho = true;
        }
        if (const char* s = c.raw("HYPERORBIT_BLOOMGAIN")) {
            c.bloom_gain = std::atof(s);
            c.has_bloom_gain = true;
        }
        if (const char* s = c.raw("HYPERORBIT_BLURSTEP")) {
            c.blur_step = std::atof(s);
            c.has_blur_step = true;
        }
        if (const char* s = c.raw("HYPERORBIT_DECO_PPU")) {
            double v = std::atof(s);
            if (v > 0.0) c.deco_ppu = v;
        }
        if (const char* skip = c.raw("HYPERORBIT_SKIPIMG")) {
            std::string_view sv(skip);
            size_t pos = 0;
            while (pos < sv.size()) {
                size_t comma = sv.find(',', pos);
                std::string_view tok = (comma == std::string_view::npos) ? sv.substr(pos) : sv.substr(pos, comma - pos);
                if (!tok.empty()) c.skipimg.emplace_back(tok);
                if (comma == std::string_view::npos) break;
                pos = comma + 1;
            }
        }
        // 音频：自动播放（= 原版 RDC.auto，跳过倒计时踩点）与五个混音滑条
        c.auto_play = c.has("HYPERORBIT_AUTO");
        if (const char* s = c.raw("HYPERORBIT_VOL_GLOBAL")) c.vol_global = (std::min)(10.0, (std::max)(0.0, std::atof(s)));
        if (const char* s = c.raw("HYPERORBIT_VOL_MUSIC")) c.vol_music = (std::min)(10.0, (std::max)(0.0, std::atof(s)));
        if (const char* s = c.raw("HYPERORBIT_VOL_HITS")) c.vol_hits = (std::min)(10.0, (std::max)(0.0, std::atof(s)));
        if (const char* s = c.raw("HYPERORBIT_VOL_SFX")) c.vol_sfx = (std::min)(10.0, (std::max)(0.0, std::atof(s)));
        if (const char* s = c.raw("HYPERORBIT_VOL_INTERFACE")) c.vol_iface = (std::min)(10.0, (std::max)(0.0, std::atof(s)));
        if (const char* s = c.raw("HYPERORBIT_SPEEDTRIAL")) {
            const double v = std::atof(s);
            if (v > 0.0) c.speed_trial = v;
        }
        if (const char* s = c.raw("HYPERORBIT_INPUT_OFFSET")) c.input_offset_ms = std::atof(s);
        if (const char* s = c.raw("HYPERORBIT_VISUAL_OFFSET")) c.visual_offset_ms = std::atof(s);
        if (const char* s = c.raw("HYPERORBIT_SKIP_INTRO")) {
            if (std::strcmp(s, "never") == 0 || std::strcmp(s, "0") == 0) c.skip_intro_mode = 0;
            else if (std::strcmp(s, "always") == 0 || std::strcmp(s, "2") == 0) c.skip_intro_mode = 2;
            else c.skip_intro_mode = 1;
        }
        if (const char* s = c.raw("HYPERORBIT_ASYNC_INPUT")) {
            c.async_input = (std::strcmp(s, "0") != 0 && std::strcmp(s, "false") != 0);
        }
        if (const char* s = c.raw("HYPERORBIT_CHECKPOINT")) {
            c.checkpoint = (std::max)(0, std::atoi(s));
        }
        return c;
    }
};
