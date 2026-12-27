// renderer_parts/hud.inl — 判定窗/档位/权重的渲染侧取值（纯算术在 systems/judge/judge.h）
// ---------------------------------------------------------------------------
// 自动播放 = 「宏」（macro）语义
//   真宏的做法：每一帧把「本帧该按的键」按下去，按下时刻只能落在渲染帧的时刻上，
//   于是相对砖的精确时刻总有一个 [0, dt] 的迟到误差，帧率越低误差越大，判定自然掉档。
//   （原版 autoplay 是 player.auto ⇒ 恒 HitMargin.XPerfect，scrPlanet.cs:889-892；
//    这里保留宏语义是本项目自己的口径，见 6.659：掉档的「数值」按真值算，档位才是宏的产物。）
//
// 真值口径（6.659 收口，全部转发 ho::judge）：
//   窗口 = max(下限, AngleToTime(deg, bpm) / pitch * marginScale)
//          下限 Normal 桌面 16.67 / 25 / 30 / 65 ms；deg = 12.5 / 30 / 45 / 60；
//          XPerfect 不除 pitch、不乘 marginScale（scrMisc.cs:280）。
//   bpm  = 「进这块砖时生效」的 bpm × 速度 = 前一块砖的 |Tile::bpm|。
//          原版判定发生在 MoveToNextFloor 之前，此刻 planetarySystem.speed 还是上一块的速度
//          （scrPlanet.cs:642 判 → :901 AddHit → :943 MoveToNextFloor → :1157 才换 speed）。
//          Tile::bpm 带方向符号（chart.cpp 的 `sign * tile_bpm`），必须取 |·|，否则 twirl 之后
//          bpm 变负会被钳成 1，窗放大到秒级、恒 XPerfect（6.659 实测复现）。
//   marginScale 取目标砖（scrPlanet.cs:637 读 nextfloor.marginScale）。
// ---------------------------------------------------------------------------
#include <cctype>
#include <string>

#include "systems/judge/judge.h"

// 调试覆盖：HYPERORBIT_JW="xp,p,g,gd"（毫秒）。原版没有这个口子，只用于压测掉档。
static const ho::judge::Windows& judge_debug_windows() {
    static const ho::judge::Windows w = [] {
        ho::judge::Windows r;
        const char* s = EngineConfig::get().raw("HYPERORBIT_JW");
        if (s && *s) {
            double v[4];
            if (std::sscanf(s, "%lf,%lf,%lf,%lf", &v[0], &v[1], &v[2], &v[3]) == 4 &&
                v[0] > 0.0 && v[1] >= v[0] && v[2] >= v[1] && v[3] >= v[2]) {
                r.xp = v[0]; r.p = v[1]; r.g = v[2]; r.gd = v[3];
                r.custom = true;
            }
        }
        return r;
    }();
    return w;
}

// 难度 / 速通倍率：原版读的是玩家设置（GCS.difficulty、GCS.currentSpeedTrial）。
// 这里给同样的外部口子，默认取 GCS 的默认值 Normal / 1（scrUIController.cs:141）。
static int judge_difficulty_env() {
    static const int d = ho::judge::difficulty_from_name(EngineConfig::get().raw("HYPERORBIT_DIFFICULTY"));
    return d;
}

static double judge_speed_trial_env() {
    static const double v = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_SPEEDTRIAL");
        const double t = s ? std::atof(s) : 0.0;
        return (t > 0.0) ? t : 1.0;
    }();
    return v;
}

// ScaleMargin（"定时窗口大小"）：逐砖判定窗缩放，初值 1.0（scrFloor.cs:320 / scnGame.cs:595-632）
static inline double tile_margin_scale(const Tile& tile) {
    const double ms = static_cast<double>(tile.margin_scale);
    return (ms > 0.0) ? ms : 1.0;
}

// bpm 由调用方给「进砖那块砖」的 |bpm|（见文件头）
static inline ho::judge::Windows tile_judge_windows(const Tile& tile, double pitch, double bpm) {
    ho::judge::Ctx c;
    c.bpm = bpm;
    c.pitch = pitch;
    c.margin_scale = tile_margin_scale(tile);
    c.difficulty = judge_difficulty_env();
    c.speed_trial = judge_speed_trial_env();
    c.mobile = false;   // ADOBase.isMobile：PC 恒 false

    ho::judge::Windows w = ho::judge::windows(c);
    const ho::judge::Windows& dbg = judge_debug_windows();
    if (dbg.custom) {
        const double ms = c.margin_scale;
        w = {dbg.xp * ms, dbg.p * ms, dbg.g * ms, dbg.gd * ms, true};
    }
    return w;
}

// 返回 0..4（XP / P / Gr / Gd / M），dt 可以为负（早按），档位按原版严格下界判定。
static inline uint8_t judge_grade_for(const Tile& tile, double frame_sec, double pitch, double bpm,
                                      double* dt_ms_out = nullptr) {
    const ho::judge::Windows w = tile_judge_windows(tile, pitch, bpm);
    const double dt_ms = (frame_sec - static_cast<double>(tile.t_ns) * 1e-9) * 1000.0;
    if (dt_ms_out) *dt_ms_out = dt_ms;
    return static_cast<uint8_t>(ho::judge::grade_of(dt_ms, w));
}

// 9 档下标（原版 HitMargin 枚举顺序：0 TooEarly … 4 XPerfect … 8 TooLate）
static inline int margin_index(double dt_ms, const Tile& tile, double pitch, double bpm) {
    return ho::judge::margin_of(dt_ms, tile_judge_windows(tile, pitch, bpm));
}
