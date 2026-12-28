// systems/track/chart_util.cpp — chart 解析的叶子工具（6.665 从 chart.cpp 的匿名 namespace 搬出）
//
//   日志 / 文件 IO、渐变键积分、枚举字符串 → 枚举、路径字符表、标签切分。
//   全部无状态，只依赖 chart.h 里的类型；声明在 chart_internal.h，调用方只有 chart.cpp。
#include "systems/track/chart_internal.h"

#include "config.h"
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>

#ifndef _WIN32
#define _stat64 stat
#endif

// 加载进度日志：统一 "[Load  1234 ms] " 前缀，走 stderr（无缓冲，重定向到文件也能实时看到）。
double load_now_ms() {
    using clock = std::chrono::steady_clock;
    static const clock::time_point t0 = clock::now();
    return std::chrono::duration<double, std::milli>(clock::now() - t0).count();
}

void load_log(const char* fmt, ...) {
    std::fprintf(stderr, "[Load %8.0f ms] ", load_now_ms());
    va_list ap;
    va_start(ap, fmt);
    std::vfprintf(stderr, fmt, ap);
    va_end(ap);
    std::fputc('\n', stderr);
    std::fflush(stderr);
}

#ifdef _WIN32
std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 0) return {};
    std::wstring w(static_cast<size_t>(len - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, w.data(), len);
    return w;
}

FILE* open_utf8(const std::string& path, const wchar_t* mode) {
    std::wstring wp = utf8_to_wide(path);
    return wp.empty() ? nullptr : _wfopen(wp.c_str(), mode);
}
#else
FILE* open_utf8(const std::string& path, const char* mode) {
    return std::fopen(path.c_str(), mode);
}
#endif

bool get_file_info(const std::string& path, uint64_t& size_out, uint64_t& mtime_out) {
    struct _stat64 st{};
#ifdef _WIN32
    std::wstring wp = utf8_to_wide(path);
    if (wp.empty() || _wstat64(wp.c_str(), &st) != 0) return false;
#else
    if (_stat64(path.c_str(), &st) != 0) return false;
#endif
    size_out = static_cast<uint64_t>(st.st_size);
    mtime_out = static_cast<uint64_t>(st.st_mtime);
    return true;
}



double integrate_alpha_keys(std::vector<GradAlphaKey>& keys) {
    if (keys.empty()) return -1.0;
    for (auto& k : keys) k.t = std::clamp(k.t, 0.0, 1.0);
    std::stable_sort(keys.begin(), keys.end(), [](const GradAlphaKey& x, const GradAlphaKey& y) { return x.t < y.t; });
    double sum = keys.front().a * keys.front().t;
    for (size_t i = 1; i < keys.size(); ++i) {
        sum += 0.5 * (keys[i - 1].a + keys[i].a) * (keys[i].t - keys[i - 1].t);
    }
    sum += keys.back().a * (1.0 - keys.back().t);
    return std::clamp(sum, 0.0, 1.0);
}

void integrate_color_keys(std::vector<GradColorKey>& keys, uint32_t& col_inout) {
    if (keys.empty()) return;
    for (auto& k : keys) k.t = std::clamp(k.t, 0.0, 1.0);
    std::stable_sort(keys.begin(), keys.end(), [](const GradColorKey& x, const GradColorKey& y) { return x.t < y.t; });
    double sr = keys.front().r * keys.front().t;
    double sg = keys.front().g * keys.front().t;
    double sb = keys.front().b * keys.front().t;
    for (size_t i = 1; i < keys.size(); ++i) {
        const double dt = keys[i].t - keys[i - 1].t;
        sr += 0.5 * (keys[i - 1].r + keys[i].r) * dt;
        sg += 0.5 * (keys[i - 1].g + keys[i].g) * dt;
        sb += 0.5 * (keys[i - 1].b + keys[i].b) * dt;
    }
    const double tail = 1.0 - keys.back().t;
    sr += keys.back().r * tail;
    sg += keys.back().g * tail;
    sb += keys.back().b * tail;
    uint32_t r8 = static_cast<uint32_t>(std::clamp<long>(std::lround(sr), 0, 255));
    uint32_t g8 = static_cast<uint32_t>(std::clamp<long>(std::lround(sg), 0, 255));
    uint32_t b8 = static_cast<uint32_t>(std::clamp<long>(std::lround(sb), 0, 255));
    col_inout = (col_inout & 0xFF000000u) | (b8 << 16) | (g8 << 8) | r8;
}

CamRelativeTo parse_rel_to(std::string_view s) {
    if (s == "Player") return CamRelativeTo::Player;
    if (s == "Tile") return CamRelativeTo::Tile;
    if (s == "Global") return CamRelativeTo::Global;
    if (s == "LastPosition") return CamRelativeTo::LastPosition;
    if (s == "LastPositionNoRotation") return CamRelativeTo::LastPositionNoRotation;
    return CamRelativeTo::Unset;
}

TrackStyle parse_track_style(std::string_view s) {
    if (s == "Neon") return TrackStyle::Neon;
    if (s == "NeonLight") return TrackStyle::NeonLight;
    if (s == "Basic") return TrackStyle::Basic;
    if (s == "Minimal") return TrackStyle::Minimal;
    if (s == "Gems") return TrackStyle::Gems;
    return TrackStyle::Standard;
}

// 原版 TrackColorType（scrFloor.ColorFloor 里那套枚举）
uint8_t parse_track_color_type(std::string_view s) {
    if (s == "Stripes") return 1;
    if (s == "Glow") return 2;
    if (s == "Blink") return 3;
    if (s == "Switch") return 4;
    if (s == "Rainbow") return 5;
    if (s == "Volume") return 6;
    return 0;
}

// 原版 TrackAnimationType / TrackAnimationType2（ffxFloorAppearPlus / ffxFloorDisappearPlus）
// 同名项合起来编号是因为两边共用 0=None，渲染时按 type_appear / type_disp 分开解释。
uint8_t parse_anim_type(std::string_view s) {
    if (s == "Assemble") return 1;
    if (s == "Assemble_Far") return 2;
    if (s == "Extend") return 3;
    if (s == "Grow") return 4;
    if (s == "Grow_Spin") return 5;
    if (s == "Fade") return 6;
    if (s == "Drop") return 7;
    if (s == "Rise") return 8;
    if (s == "Scatter") return 1;      // TrackAnimationType2 段
    if (s == "Scatter_Far") return 2;
    if (s == "Retract") return 3;
    if (s == "Shrink") return 4;
    if (s == "Shrink_Spin") return 5;
    return 0;
}

bool try_path_char_to_angle(char c, double& out_angle) {
    switch (c) {
        case 'R': out_angle = 0.0; return true;
        case 'p': out_angle = 15.0; return true;
        case 'J': out_angle = 30.0; return true;
        case 'E': out_angle = 45.0; return true;
        case 'T': out_angle = 60.0; return true;
        case 'o': out_angle = 75.0; return true;
        case 'U': out_angle = 90.0; return true;
        case 'q': out_angle = 105.0; return true;
        case 'G': out_angle = 120.0; return true;
        case 'Q': out_angle = 135.0; return true;
        case 'H': out_angle = 150.0; return true;
        case 'W': out_angle = 165.0; return true;
        case 'L': out_angle = 180.0; return true;
        case 'x': out_angle = 195.0; return true;
        case 'N': out_angle = 210.0; return true;
        case 'Z': out_angle = 225.0; return true;
        case 'F': out_angle = 240.0; return true;
        case 'V': out_angle = 255.0; return true;
        case 'D': out_angle = 270.0; return true;
        case 'Y': out_angle = 285.0; return true;
        case 'B': out_angle = 300.0; return true;
        case 'C': out_angle = 315.0; return true;
        case 'M': out_angle = 330.0; return true;
        case 'A': out_angle = 345.0; return true;
        case '!': out_angle = 999.0; return true;
        default: return false;
    }
}

double path_char_rel_delta(char c) {
    // SRC: ADOFAI\FloorHelper.cs:275-287 (MigratePathData)
    switch (c) {
        case '5': return 72.0;
        case '6': return -72.0;
        case '7': return 52.0;
        case '8': return -52.0;
        case '9': return -30.0;
        case 'h': return 120.0;
        case 'j': return -120.0;
        case 't': return 60.0;
        case 'y': return 300.0;
        default: return 0.0;
    }
}


// 原版 HitSound 枚举 → 索引（我们只用来区分"有没有换击打音"，音色按索引映射）
// 原版 HitSound 枚举顺序（temp\evidence\adofai_src\HitSound.cs）
int hit_sound_index(const std::string& s) {
    static const char* kNames[] = {
        "Hat", "Kick", "Shaker", "Sizzle", "Chuck", "ShakerLoud", "None", "Hammer",
        "KickChroma", "SnareAcoustic2", "Sidestick", "Stick", "ReverbClack", "Squareshot",
        "PowerDown", "PowerUp", "KickHouse", "KickRupture", "HatHouse", "SnareHouse",
        "SnareVapor", "ClapHit", "ClapHitEcho", "ReverbClap", "FireTile", "IceTile",
        "VehiclePositive", "VehicleNegative",
    };
    for (int i = 0; i < static_cast<int>(sizeof(kNames) / sizeof(kNames[0])); ++i) {
        if (s == kNames[i]) return i;
    }
    return -1;
}


uint8_t parse_floor_icon(const std::string& s) {
    // 6.735：`None` 是显式取值（CustomFloorIcon.None = 0）。原版 SetFloorIcon icon=None 会
    //   把该砖图标真的清成空（scnGame.cs:940-948 `if (eventIcon == custom) floorIcon = FloorIcon.None`），
    //   旧实现落到 FI_OTHER（画默认圆点）⇒ 清不掉。
    if (s == "None") return FI_NONE;
    if (s == "Checkpoint") return FI_CHECKPOINT;
    if (s == "Twirl") return FI_TWIRL;
    if (s == "Swirl") return FI_SWIRL;
    if (s == "SpeedUp" || s == "Rabbit") return FI_SPEED_UP;
    if (s == "DoubleRabbit") return FI_DOUBLE_SPEED_UP;
    if (s == "SpeedDown" || s == "Snail") return FI_SPEED_DOWN;
    if (s == "DoubleSnail") return FI_DOUBLE_SPEED_DOWN;
    if (s == "TwoPlanets" || s == "MultiPlanetTwo") return FI_TWO_PLANETS;
    if (s == "ThreePlanets" || s == "MultiPlanetThreeMore") return FI_THREE_PLANETS;
    if (s == "Camera") return FI_CAMERA;
    if (s == "Pause") return FI_PAUSE;
    if (s == "Hold") return FI_HOLD;
    if (s == "Multitap") return FI_MULTITAP;
    if (s == "Portal") return FI_PORTAL;
    // 6.735：CustomFloorIcon.cs:7-10
    if (s == "HoldArrowShort") return FI_HOLD_ARROW_SHORT;
    if (s == "HoldArrowLong") return FI_HOLD_ARROW_LONG;
    if (s == "HoldReleaseShort") return FI_HOLD_RELEASE_SHORT;
    if (s == "HoldReleaseLong") return FI_HOLD_RELEASE_LONG;
    return FI_OTHER;
}



bool has_tag_token(std::string_view tag_str, std::string_view target) {
    if (tag_str.empty() || target.empty()) return false;
    // 6.735：两侧都要按空格切分。原版 scnGame.cs:978 先 `RepeatEvents.tag.Split(" ")` 再逐个 token
    //   去和事件的 `eventTag`（:1026 同样 Split(" ")）比对；旧实现只切左侧，`"tag": "a b"` 永远命中不了任何事件。
    auto next_token = [](std::string_view s, size_t& i) -> std::string_view {
        while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
        size_t j = i;
        while (j < s.size() && s[j] != ' ' && s[j] != '\t') ++j;
        std::string_view tok = s.substr(i, j - i);
        i = j;
        return tok;
    };
    size_t ti = 0;
    while (true) {
        const std::string_view t = next_token(target, ti);
        if (t.empty()) break;
        size_t si = 0;
        while (true) {
            const std::string_view s = next_token(tag_str, si);
            if (s.empty()) break;
            if (s == t) return true;
        }
    }
    return false;
}
