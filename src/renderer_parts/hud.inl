// renderer_parts/hud.inl — 判定窗口(XPerfect/Perfect/Great/Good)与评级、判定边距（来源 renderer.cpp 原 3362-3421 行）
// ---------------------------------------------------------------------------
// 自动播放 = 「宏」（macro）语义
//   真宏的做法：每一帧把「本帧该按的键」按下去，按下时刻只能落在渲染帧的时刻上，
//   于是相对砖的精确时刻总有一个 [0, dt] 的迟到误差，帧率越低误差越大，判定自然掉档。
//   旧实现是 eval_autoplay(chart, t_ns) 按精确时间求状态，判定与帧无关 ⇒ 永远完美，和宏不符。
//   这里把「按下时刻」钉在帧时刻 hud.time_sec 上，误差 = 帧时刻 − 砖时刻（只会晚），再按窗口分档。
//
// 窗口（毫秒，T14 原版实测）：XPerfect ±17 / Perfect ±25 / Great ±30 / Good ±65，超出 = MISS，
// 可用 HYPERORBIT_JW="17,25,30,65" 覆盖。
// ---------------------------------------------------------------------------
struct JudgeWindows {
    double xp = 17.0, p = 25.0, g = 30.0, gd = 65.0;
};
static const JudgeWindows& judge_windows() {
    static const JudgeWindows w = [] {
        JudgeWindows r;
        const char* s = EngineConfig::get().raw("HYPERORBIT_JW");
        if (s && *s) {
            double v[4];
            if (std::sscanf(s, "%lf,%lf,%lf,%lf", &v[0], &v[1], &v[2], &v[3]) == 4 &&
                v[0] > 0.0 && v[1] >= v[0] && v[2] >= v[1] && v[3] >= v[2]) {
                r.xp = v[0]; r.p = v[1]; r.g = v[2]; r.gd = v[3];
            }
        }
        return r;
    }();
    return w;
}

// HORB0077：ScaleMargin（"定时窗口大小"）—— 逐砖判定窗缩放。
//   SRC: scrMisc.cs:270-290 GetAdjustedTimeBoundaries(..., marginMult)：四个边界都是
//        AngleToTime(角度) / pitch * marginMult（再取 Max(min, ·)），即随 marginScale 线性放大；
//        scrController.cs:1370 `double marginScale = listFloors[seqID].marginScale;`
//   ⇒ 我方四档毫秒直接乘 marginScale（100% = 恒等）。
static inline double tile_margin_scale(const Tile& tile) {
    const double ms = static_cast<double>(tile.margin_scale);
    return (ms > 0.0) ? ms : 1.0;
}

// 返回 0..4；误差只会「晚」（按下只能发生在砖时刻之后的第一个渲染帧）
static uint8_t judge_grade_for(const Tile& tile, double frame_sec, double* dt_ms_out = nullptr) {
    const JudgeWindows& w = judge_windows();
    const double ms = tile_margin_scale(tile);
    double dt_ms = (frame_sec - static_cast<double>(tile.t_ns) * 1e-9) * 1000.0;
    if (dt_ms < 0.0) dt_ms = 0.0;   // 提前按不算提前，钳到 0（档位仍是最高的那档）
    if (dt_ms_out) *dt_ms_out = dt_ms;
    if (dt_ms <= w.xp * ms) return 0;
    if (dt_ms <= w.p * ms) return 1;
    if (dt_ms <= w.g * ms) return 2;
    if (dt_ms <= w.gd * ms) return 3;
    return 4;
}

// 顶部 Timing Scale 下面那 9 个数字用的下标（原版 9 个 HitMargin：TooEarly … Perfect … TooLate）。
//   0 TooEarly / 1 VeryEarly / 2 Early / 3 SlightlyEarly / 4 Perfect /
//   5 SlightlyLate / 6 Late / 7 VeryLate / 8 TooLate
// 分界就是我们的判定窗口（xp/p/g/gd 毫秒），只是把「早/晚」拆开：
// 宏语义下按下时刻只能晚于砖时刻，所以早侧永远是 0 计数——这是语义本身，不是没算。
static int margin_index(double dt_ms, const Tile& tile) {
    const JudgeWindows& w = judge_windows();
    const double ms = tile_margin_scale(tile);
    const bool late = (dt_ms >= 0.0);
    const double a = std::abs(dt_ms);
    int zone = 4;                                  // 0..4，4 = 超出 gd
    if (a <= w.xp * ms) zone = 0;
    else if (a <= w.p * ms) zone = 1;
    else if (a <= w.g * ms) zone = 2;
    else if (a <= w.gd * ms) zone = 3;
    if (zone == 0) return 4;
    return late ? (4 + zone) : (4 - zone);
}
