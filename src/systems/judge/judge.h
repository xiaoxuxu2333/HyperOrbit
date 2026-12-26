// systems/judge/judge.h — 判定的唯一实现：窗口 / 档位 / 准确率权重（纯算术、零依赖）
// ---------------------------------------------------------------------------
// 真值：
//   scrMisc.cs:230-353  GetMinimumTimes / GetAdjustedTimeBoundaries / SelectHitMarginByTimeBoundary
//   HitMarginHelper.cs:8-58  PlayerHitMarginWeights / HitMarginXScores
//   scrPlanet.cs:637/972  判定用目标砖的 marginScale、命中瞬间的 conductor.bpm * planetarySystem.speed
//   scrMarginTracker.cs:189-219  percentXAcc = Σ(权重) / 玩家命中数
//
// 这里只放算术，方便 tests\sys_gate.cpp 直接单测；渲染层（renderer_parts/hud.inl）
// 负责从 EngineConfig / Tile 取值后转发，不再自己维护第二套公式。
//
// 档位（原版 HitMargin 枚举顺序，9 档）：
//   0 TooEarly / 1 VeryEarly / 2 EarlyPerfect / 3 PerfectMinus / 4 XPerfect
//   5 PerfectPlus / 6 LatePerfect / 7 VeryLate / 8 TooLate
// 渲染层的 5 档只是 9 档的折叠：4→0、3/5→1、2/6→2、1/7→3、0/8→4。
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ho::judge {

// Difficulty：原版 GCS.difficulty（Lenient / Normal / Strict），影响 Counted 那一档的下限。
enum Difficulty : int { kLenient = 0, kNormal = 1, kStrict = 2 };

// 设置名 → 枚举（默认 Normal，与 scrUIController.cs:141 的缺省一致）。
// 渲染层（hud.inl）与流程系统（flow/settings）共用这一个解析，避免两处口子各写一套。
inline int difficulty_from_name(const char* s) {
    if (!s || !*s) return kNormal;
    auto eq = [](const char* a, const char* b) {
        for (; *a && *b; ++a, ++b) {
            const char ca = (*a >= 'A' && *a <= 'Z') ? static_cast<char>(*a - 'A' + 'a') : *a;
            const char cb = (*b >= 'A' && *b <= 'Z') ? static_cast<char>(*b - 'A' + 'a') : *b;
            if (ca != cb) return false;
        }
        return *a == '\0' && *b == '\0';
    };
    if (eq(s, "lenient") || eq(s, "easy")) return kLenient;
    if (eq(s, "strict") || eq(s, "hard")) return kStrict;
    return kNormal;
}

struct Windows {
    double xp = 0.0;   // XPerfect：闭区间上界，且不除 pitch、不乘 marginScale
    double p  = 0.0;   // PerfectMinus / PerfectPlus
    double g  = 0.0;   // EarlyPerfect / LatePerfect
    double gd = 0.0;   // VeryEarly / VeryLate（超出 = TooEarly / TooLate）
    bool custom = false;   // true = 调试覆盖（HYPERORBIT_JW），不走角度公式
};

struct Ctx {
    double bpm = 100.0;          // 判定瞬间的 conductor.bpm × planetarySystem.speed（内部取 |·|）
    double pitch = 1.0;          // conductor.song.pitch
    double margin_scale = 1.0;   // 目标砖 floor.marginScale（scrFloor.cs 初值 1.0）
    int difficulty = kNormal;    // GCS.difficulty
    double speed_trial = 1.0;    // GCS.currentSpeedTrial
    bool mobile = false;         // ADOBase.isMobile（PC 恒 false）
};

// scrMisc.cs:230-252 —— 三档下限（单位：秒）
inline void minimum_times(double* counted, double* perfect, double* pure,
                          int difficulty = kNormal, bool mobile = false, double speed_trial = 1.0) {
    double c = (difficulty == kLenient) ? 0.091 : ((difficulty == kStrict) ? 0.04 : 0.065);
    double p = 0.03;   // HITMARGIN_PERFECT_MINIMUM_SECONDS
    double u = 0.02;   // HITMARGIN_PURE_MINIMUM_SECONDS
    if (mobile) {
        c = 0.09;
        p = 0.07;
        u = 0.05;
    } else {
        const double trial = (speed_trial > 0.0) ? speed_trial : 1.0;
        c /= trial;
        p /= trial;
        u /= trial;
    }
    // HITMARGIN_ABSOLUTE_MINIMUM_SECONDS = 0.025
    *counted = std::max(c, 0.025);
    *perfect = std::max(p, 0.025);
    *pure = std::max(u, 0.025);
}

// scrMisc.AngleToTime(angle, bpm) * 1000：180° = 一拍 = 60000/bpm ms（mod 2π 对判定角无影响）
inline double angle_to_ms(double deg, double bpm) {
    const double b = std::max(1e-6, std::fabs(bpm));
    return (deg / 180.0) * (60000.0 / b);
}

// scrMisc.cs:272-287 GetAdjustedTimeBoundaries
//   Counted = max(min_counted, AngleToTime(60°)/pitch*marginMult)
//   Perfect = max(min_perfect, AngleToTime(45°)/pitch*marginMult)
//   Pure    = max(min_pure,    AngleToTime(30°)/pitch*marginMult)
//   XPerfect= max(1/60,        AngleToTime(12.5°))       ← 不除 pitch、不乘 marginMult
inline Windows windows(const Ctx& c) {
    double min_c = 0.0, min_p = 0.0, min_u = 0.0;
    minimum_times(&min_c, &min_p, &min_u, c.difficulty, c.mobile, c.speed_trial);
    const double pitch = (c.pitch > 0.0) ? c.pitch : 1.0;
    const double ms = (c.margin_scale > 0.0) ? c.margin_scale : 1.0;
    Windows w;
    w.xp = std::max(1000.0 / 60.0, angle_to_ms(12.5, c.bpm));
    w.p = std::max(min_u * 1000.0, angle_to_ms(30.0, c.bpm) / pitch * ms);
    w.g = std::max(min_p * 1000.0, angle_to_ms(45.0, c.bpm) / pitch * ms);
    w.gd = std::max(min_c * 1000.0, angle_to_ms(60.0, c.bpm) / pitch * ms);
    return w;
}

// scrMisc.cs:317-353 SelectHitMarginByTimeBoundary —— 逐字复刻（早侧开区间、晚侧半开）
//   注意：下界是严格 `>`，所以恰好 -Pure 落 EarlyPerfect，恰好 -Perfect 落 VeryEarly，等等。
inline int margin_of(double dt_ms, const Windows& w) {
    if (dt_ms > -w.xp && dt_ms <= w.xp) return 4;   // XPerfect
    int r = 0;                                       // TooEarly
    if (dt_ms > -w.gd) r = 1;                        // VeryEarly
    if (dt_ms > -w.g) r = 2;                         // EarlyPerfect
    if (dt_ms > -w.p) r = 3;                         // PerfectMinus
    if (dt_ms > 0.0) r = 5;                          // PerfectPlus
    if (dt_ms > w.p) r = 6;                          // LatePerfect
    if (dt_ms > w.g) r = 7;                          // VeryLate
    if (dt_ms > w.gd) r = 8;                         // TooLate
    return r;
}

// 9 档 → 5 档（HUD 的 XP / P / Gr / Gd / M）
inline int grade_of_margin(int margin) {
    static const int kMap[9] = {4, 3, 2, 1, 0, 1, 2, 3, 4};
    return kMap[(margin < 0 || margin > 8) ? 8 : margin];
}

inline int grade_of(double dt_ms, const Windows& w) { return grade_of_margin(margin_of(dt_ms, w)); }

// HitMarginHelper.PlayerHitMarginWeights（XPerfect 1.0 / PerfectMinus,Plus 1.0 /
//   Early,LatePerfect 0.75 / VeryEarly,Late 0.4 / TooEarly,Late 0.2 / Fail* 0）
inline double xacc_weight(int grade) {
    static const double k[5] = {1.0, 1.0, 0.75, 0.4, 0.2};
    return k[(grade < 0 || grade > 4) ? 4 : grade];
}

inline double margin_weight(int margin) {
    static const double k[9] = {0.2, 0.4, 0.75, 1.0, 1.0, 1.0, 0.75, 0.4, 0.2};
    return k[(margin < 0 || margin > 8) ? 8 : margin];
}

// scrMarginTracker.cs:199-217 percentXAcc = Σ(权重×次数) / 玩家命中总数（无死亡时）
inline double xacc_from_5(const std::uint64_t* counts) {
    double total = 0.0, wsum = 0.0;
    for (int i = 0; i < 5; ++i) {
        total += static_cast<double>(counts[i]);
        wsum += xacc_weight(i) * static_cast<double>(counts[i]);
    }
    return (total > 0.0) ? (100.0 * wsum / total) : 100.0;
}

inline double xacc_from_9(const std::uint64_t* counts) {
    double total = 0.0, wsum = 0.0;
    for (int i = 0; i < 9; ++i) {
        total += static_cast<double>(counts[i]);
        wsum += margin_weight(i) * static_cast<double>(counts[i]);
    }
    return (total > 0.0) ? (100.0 * wsum / total) : 100.0;
}

}   // namespace ho::judge
