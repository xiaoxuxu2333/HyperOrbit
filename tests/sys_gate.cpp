// tests/sys_gate.cpp — 全系统离线回归门禁（无需 GPU，直接链接引擎 TU 验证 10 大核心系统真值）
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "systems/audio/audio.h"
#include "systems/camera/camera.h"
#include "systems/flow/flow.h"
#include "systems/input/async_input.h"
#include "systems/input/keymap.h"
#include "systems/input/keyviewer.h"
#include "systems/judge/judge.h"
#include "systems/planet/planet.h"
#include "systems/post/vfx.h"
#include "systems/time/time.h"
#include "systems/track/chart.h"
#include "systems/track/chart_internal.h"
#include "localization.h"
#include "easing.h"
#include "filters/filter_temps.h"

namespace fs = std::filesystem;

static int g_fails = 0;

#define GATE_CHECK(cond, msg)                                                                  \
    do {                                                                                       \
        if (!(cond)) {                                                                         \
            std::fprintf(stderr, "[GATE FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg));        \
            ++g_fails;                                                                         \
        }                                                                                      \
    } while (0)

#define GATE_NEAR(a, b, eps, msg)                                                              \
    do {                                                                                       \
        const double _va = static_cast<double>(a);                                             \
        const double _vb = static_cast<double>(b);                                             \
        if (!std::isfinite(_va) || std::abs(_va - _vb) > (eps)) {                              \
            std::fprintf(stderr, "[GATE FAIL] %s:%d: %s (got=%.6f, expect=%.6f, eps=%.6g)\n",  \
                         __FILE__, __LINE__, (msg), _va, _vb, static_cast<double>(eps));       \
            ++g_fails;                                                                         \
        }                                                                                      \
    } while (0)

static bool write_text_file(const fs::path& p, const std::string& content) {
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    std::ofstream ofs(p, std::ios::binary);
    if (!ofs) return false;
    ofs.write(content.data(), static_cast<std::streamsize>(content.size()));
    return ofs.good();
}

static void test_time_system() {
    // 1. countdown_ns: 120 BPM (0.5s/beat) * pitch 1.0 * 4 ticks = 2.0s
    GATE_CHECK(ho::time::countdown_ns(120.0, 1.0, 4.0) == 2000000000LL, "countdown_ns 120bpm 4ticks");
    // 2. sweep_step_ns: 180 deg = 1 beat @ 120 BPM = 0.5s
    GATE_CHECK(ho::time::sweep_step_ns(180.0, 120.0, 1.0, -1, 0.0) == 500000000LL, "sweep_step_ns 180deg");
    // 2b. 6.640：拍长唯一式 —— 砖时轴 / 事件 / 动画 / 倒计时 / 相机共用 beat_s()，pitch 必须线性生效
    GATE_NEAR(ho::time::beat_s(120.0, 1.0), 0.5, 1e-12, "beat_s 120bpm pitch=1");
    GATE_NEAR(ho::time::beat_s(120.0, 2.0), 0.25, 1e-12, "beat_s 120bpm pitch=2");
    GATE_NEAR(ho::time::beat_ns(-120.0, 2.0), 250000000.0, 1e-3, "beat_ns takes |bpm| and pitch");
    GATE_NEAR(ho::time::beat_s(0.0, 1.0), 60.0 / 1e-6, 1e6, "beat_s bpm=0 divides by the 1e-6 guard (no inf)");
    GATE_NEAR(ho::time::pitch_mul(0.0f), 1e-4, 1e-12, "pitch_mul lower guard 1e-4");
    GATE_NEAR(ho::time::pitch_mul(6.0f), 6.0, 1e-12, "pitch_mul keeps 600% (no cap)");
    // 2c. 同一条谱面时轴：倒计时 4 拍 = 4 x beat_s
    GATE_CHECK(ho::time::countdown_ns(120.0, 2.0, 4.0) == 1000000000LL, "countdown_ns scales with pitch");
    // 3. eval_progress 边界与缓动
    GATE_NEAR(ho::time::eval_progress(50, 100, 1000, EaseType::Linear), 0.0f, 1e-6, "eval_progress before");
    GATE_NEAR(ho::time::eval_progress(100, 100, 0, EaseType::Linear), 1.0f, 1e-6, "eval_progress zero dur at start (t>=start -> 1)");
    GATE_NEAR(ho::time::eval_progress(100, 100, 1000, EaseType::Linear), 0.0f, 1e-6, "eval_progress positive dur at start -> 0");
    GATE_NEAR(ho::time::eval_progress(101, 100, 0, EaseType::Linear), 1.0f, 1e-6, "eval_progress zero dur after start");
    GATE_NEAR(ho::time::eval_progress(1000, 100, 0, EaseType::Linear), 1.0f, 1e-6, "eval_progress zero dur after");
    GATE_NEAR(ho::time::eval_progress(600, 100, 1000, EaseType::Linear), 0.5f, 1e-6, "eval_progress mid linear");
    GATE_NEAR(ho::time::eval_progress(1100, 100, 1000, EaseType::Linear), 1.0f, 1e-6, "eval_progress end linear");
    GATE_CHECK(ho::time::eval_progress(600, 100, 1000, EaseType::OutBack) > 1.0f, "OutBack overshoot > 1");
    GATE_CHECK(ho::time::eval_progress(400, 100, 1000, EaseType::InBack) < 0.0f, "InBack undershoot < 0");
}

// 6.749：Legacy FX_Glitch1 的 _TimeX 必须动态：1 + Σ启用时长（关闭冻结、重开续涨）且 _Value 恒 6.0。
static void test_glitch_dynamic_time() {
    constexpr uint8_t gid = static_cast<uint8_t>(FilterType::Glitch);
    FilterEvent on{};
    on.t_ns = 0; on.filter_id = gid; on.enabled = 1; on.intensity = 100.0f;
    FilterEvent off{};
    off.t_ns = 3000000000LL; off.filter_id = gid; off.enabled = 0;
    FilterEvent on2{};
    on2.t_ns = 5000000000LL; on2.filter_id = gid; on2.enabled = 1;

    VfxState s1;
    ho::filters::eval_all({on}, 2500000000LL, 0, s1);
    GATE_CHECK(s1.glitch_on, "Glitch on after enable");
    GATE_NEAR(s1.glitch_time, 3.5, 1e-4, "Glitch _TimeX = 1 + active 2.5s");
    GATE_NEAR(s1.filter_val[gid], 6.0, 1e-6, "Glitch _Value constant 6.0");

    VfxState s2;
    ho::filters::eval_all({on, off}, 4000000000LL, 0, s2);
    GATE_CHECK(!s2.glitch_on, "Glitch off after disable");
    GATE_NEAR(s2.glitch_time, 4.0, 1e-4, "Glitch _TimeX frozen while disabled");

    VfxState s3;
    ho::filters::eval_all({on, off, on2}, 6000000000LL, 0, s3);
    GATE_CHECK(s3.glitch_on, "Glitch resumes on second enable");
    GATE_NEAR(s3.glitch_time, 5.0, 1e-4, "Glitch _TimeX resumes accumulating across toggle");
}

static void test_mid_tile_setspeed_and_pitch(const fs::path& tmp_dir) {
    // 1. pitch 600% 不受旧 400% 上限截断（100 BPM * 6.0 -> 0.1s/beat，4 ticks = 0.4s）
    const std::string pitch_json = R"({
        "angleData": [0, 0, 0],
        "settings": { "version": 13, "bpm": 100, "pitch": 600, "countdownTicks": 4, "separateCountdownTime": true },
        "actions": []
    })";
    const fs::path p_path = tmp_dir / "pitch_gate.adofai";
    GATE_CHECK(write_text_file(p_path, pitch_json), "write pitch_gate chart");
    Chart cp;
    GATE_CHECK(load_or_build_chart(p_path.string(), cp), "load pitch_gate chart");
    GATE_NEAR(cp.settings.song_pitch, 6.0f, 1e-4, "song_pitch=6.0 (no 400% cap)");
    GATE_CHECK(std::llabs(cp.countdown_ns - 400000000LL) <= 2000LL, "countdown_ns @ pitch 600% = 0.4s");

    // 2. 同砖带 angleOffset=90 的 SetSpeed(200 BPM)：100->200 BPM @ 90°/180° -> 等效 133.3333 BPM，0.45s，下一砖继承 200 BPM
    const std::string speed_json = R"({
        "angleData": [0, 0, 0, 0, 0],
        "settings": { "version": 13, "bpm": 100, "pitch": 100, "countdownTicks": 0, "separateCountdownTime": true },
        "actions": [
            { "floor": 2, "eventType": "SetSpeed", "speedType": "Bpm", "beatsPerMinute": 200, "angleOffset": 90 }
        ]
    })";
    const fs::path s_path = tmp_dir / "mid_speed_gate.adofai";
    GATE_CHECK(write_text_file(s_path, speed_json), "write mid_speed_gate chart");
    Chart cs;
    GATE_CHECK(load_or_build_chart(s_path.string(), cs), "load mid_speed_gate chart");
    GATE_CHECK(cs.tiles.size() >= 5, "mid_speed_gate tiles >= 5");
    if (cs.tiles.size() >= 5) {
        GATE_NEAR(std::abs(cs.tiles[2].bpm), 133.3333, 1e-2, "floor 2 mid-tile SetSpeed eq BPM=133.33");
        GATE_CHECK(std::llabs(cs.tiles[3].dt_ns - 450000000LL) <= 2000LL, "floor 3 dt_ns = 0.45s");
        GATE_NEAR(std::abs(cs.tiles[3].bpm), 200.0, 1e-2, "floor 3 inherits final 200 BPM");
    }

    // 3. 首砖非 0 度时的 floor[1].t_ns = (countdownTicks - 1)*beat0 + sweep(floor[0])
    const std::string f0_json = R"({
        "angleData": [90, 0, 0],
        "settings": { "version": 13, "bpm": 120, "pitch": 100, "countdownTicks": 4, "separateCountdownTime": true },
        "actions": []
    })";
    const fs::path f0_path = tmp_dir / "first_tile_gate.adofai";
    GATE_CHECK(write_text_file(f0_path, f0_json), "write first_tile_gate chart");
    Chart cf0;
    GATE_CHECK(load_or_build_chart(f0_path.string(), cf0), "load first_tile_gate chart");
    GATE_CHECK(cf0.countdown_ns == 2000000000LL, "countdown_ns remains 2.0s (4 beats @ 120bpm)");
    GATE_CHECK(cf0.tiles.size() >= 2 && std::llabs(cf0.tiles[1].t_ns - 1750000000LL) <= 2000LL,
               "floor 1 entryTime @ angle[0]=90 is 1.75s (3.5 beats)");

    // 4. 轨道无硬上限与 FreeRoam extraBeats 门禁：
    //    - ScaleRadius=1500 (15.0x > 10x)
    //    - TileDimensions length=0, width=0 (无 5% 下限)
    //    - floor 1 FreeRoam duration=4 (ang_beats=1 -> extraBeats=3 -> 总 4 拍 @ 120 BPM = 2.0s)
    const std::string trk_json = R"({
        "angleData": [0, 0, 0, 0],
        "settings": { "version": 17, "bpm": 120, "pitch": 100, "countdownTicks": 0, "separateCountdownTime": true },
        "actions": [
            { "floor": 1, "eventType": "ScaleRadius", "scale": 1500 },
            { "floor": 1, "eventType": "TileDimensions", "length": 0, "width": 0 },
            { "floor": 1, "eventType": "FreeRoam", "duration": 4 }
        ]
    })";
    const fs::path trk_path = tmp_dir / "track_gate.adofai";
    GATE_CHECK(write_text_file(trk_path, trk_json), "write track_gate chart");
    Chart ctrk;
    GATE_CHECK(load_or_build_chart(trk_path.string(), ctrk), "load track_gate chart");
    GATE_CHECK(ctrk.tiles.size() >= 3, "track_gate tiles >= 3");
    if (ctrk.tiles.size() >= 3) {
        GATE_NEAR(ctrk.tiles[1].radius_scale, 15.0f, 1e-3, "ScaleRadius=1500 -> 15.0 (no 10x cap)");
        GATE_CHECK(std::llabs(ctrk.tiles[2].dt_ns - 2000000000LL) <= 2000LL, "FreeRoam duration=4 -> dt_ns=2.0s");
    }
    GATE_CHECK(!ctrk.dim_segs.empty() && ctrk.dim_segs[0].len == 0.0f && ctrk.dim_segs[0].wid == 0.0f,
               "TileDimensions 0% allowed (no 0.05 floor)");

    // 5. 行星系统门禁：
    //    - Pause(2) 在 floor 1 (120 BPM, 1.5s, 540°): 中点相对起点扫过 270°、终点落 0°
    //    - ScalePlanets: 1200% (无 800% 上限) 与 0% (无 5% 下限)
    //    - MultiPlanet 2->3：过渡中点 |p3−中心|=0.618R；收敛态 |p3−中心|=R 且落后 p1 60°
    //      （原版 scrPlanet.cs:529-550，三球是边长一砖的正三角，不是 120° 均分）
    //    - 过关后 pitch=200% 转速翻倍
    const std::string pl_json = R"({
        "angleData": [0, 0, 0, 0],
        "settings": { "version": 13, "bpm": 120, "pitch": 200, "countdownTicks": 0, "separateCountdownTime": true },
        "actions": [
            { "floor": 1, "eventType": "Pause", "duration": 2 },
            { "floor": 1, "eventType": "ScalePlanets", "duration": 0, "scale": 1200, "targetPlanet": "All" },
            { "floor": 2, "eventType": "ScalePlanets", "duration": 0, "scale": 0, "targetPlanet": "FirePlanet" },
            { "floor": 3, "eventType": "MultiPlanet", "planets": "ThreePlanets" }
        ]
    })";
    const fs::path pl_path = tmp_dir / "planet_gate.adofai";
    GATE_CHECK(write_text_file(pl_path, pl_json), "write planet_gate chart");
    Chart cpl;
    GATE_CHECK(load_or_build_chart(pl_path.string(), cpl), "load planet_gate chart");
    GATE_CHECK(cpl.tiles.size() >= 4, "planet_gate tiles >= 4");
    if (cpl.tiles.size() >= 4) {
        const int64_t t1 = cpl.tiles[1].t_ns;
        const int64_t t2 = cpl.tiles[2].t_ns;
        const AutoPlayState ap0 = eval_autoplay(cpl, t1 + 1);
        const AutoPlayState ap_mid = eval_autoplay(cpl, (t1 + t2) / 2);
        const AutoPlayState ap_end = eval_autoplay(cpl, t2 - 1);
        GATE_NEAR(std::abs(ap_mid.orbit_deg - ap0.orbit_deg), 270.0, 1.5, "Pause(2) midpoint sweeps 270 deg");
        GATE_NEAR(wrap360(ap_end.orbit_deg), 0.0, 1e-2, "Pause(2) ends at exit_deg 0");

        const int64_t t3 = cpl.tiles[3].t_ns;
        const int64_t t4 = cpl.tiles[4].t_ns;
        const AutoPlayState ap_pre = eval_autoplay(cpl, (t2 + t3) / 2);
        GATE_CHECK(!ap_pre.p3_visible && ap_pre.active_mask == 0x3u, "third planet hidden before ThreePlanets tile");
        const AutoPlayState ap_mp = eval_autoplay(cpl, (t3 + t4) / 2);
        GATE_CHECK(ap_mp.p3_visible && ap_mp.active_mask == 0x7u, "third planet visible on ThreePlanets tile");
        GATE_NEAR(ap_mp.planet3_t, 1.0f, 0.02f, "MultiPlanet 2->3 n3=3 on tile");
        const AutoPlayState ap_4 = eval_autoplay(cpl, t4 + 1);
        GATE_CHECK(ap_4.p3_visible, "third planet visible when settled at 4");
        GATE_NEAR(std::hypot(ap_4.p3_x - ap_4.orbit_cx, ap_4.p3_y - ap_4.orbit_cy),
                  ap_4.orbit_radius, 0.01, "third planet at R when settled");
        {
            const double deg3 = std::atan2(ap_4.p3_y - ap_4.orbit_cy, ap_4.p3_x - ap_4.orbit_cx) *
                                (180.0 / 3.14159265358979323846);
            GATE_NEAR(wrap360(deg3 - ap_4.orbit_deg), 60.0, 0.5, "third planet CW offset +60 deg");
        }

        VfxState vpl1, vpl2;
        eval_vfx(cpl, t1 + 100000LL, 0, 4, 0.0, 0.0, 16.0, 9.0, vpl1);
        eval_vfx(cpl, t2 + 100000LL, 0, 4, 0.0, 0.0, 16.0, 9.0, vpl2);
        GATE_NEAR(vpl1.planet_scale[0], 12.0f, 1e-3, "ScalePlanets=1200 -> 12.0 (no 8x cap)");
        GATE_NEAR(vpl2.planet_scale[0], 0.0f, 1e-3, "ScalePlanets=0 -> 0.0 (no 0.05 floor)");

        const int64_t t_last = cpl.tiles[cpl.playable() - 1].t_ns;
        const AutoPlayState ap_p0 = eval_autoplay(cpl, t_last);
        const AutoPlayState ap_p1 = eval_autoplay(cpl, t_last + 250000000LL); // 0.25s @ 120bpm*2.0 = 180 deg
        GATE_NEAR(std::abs(ap_p1.orbit_deg - ap_p0.orbit_deg), 180.0, 0.5, "post-clear rotation scales with pitch=2.0");
    }

    // 5b. 6.648：Pause 的三个量 + 原版门控（scnGame.cs:1149-1161 `nextfloor != null && !midSpin`）
    //   floor 1/3 生效（数字/字符串两种 angleCorrectionDir 写法都要收），floor 2 是 midspin 砖、
    //   floor 6 是终点门（i==N）⇒ 原版整条无效，不该留下 extraBeats 或倒数击打。
    const std::string pause_json = R"({
        "angleData": [0, 0, 999, 0, 0, 0],
        "settings": { "version": 17, "bpm": 120, "pitch": 100, "countdownTicks": 0, "separateCountdownTime": true },
        "actions": [
            { "floor": 1, "eventType": "Pause", "duration": 2, "countdownTicks": 2, "angleCorrectionDir": -1 },
            { "floor": 2, "eventType": "Pause", "duration": 5, "countdownTicks": 4, "angleCorrectionDir": "Forward" },
            { "floor": 3, "eventType": "Pause", "duration": 0.5, "countdownTicks": 4, "angleCorrectionDir": "Forward" },
            { "floor": 6, "eventType": "Pause", "duration": 3 }
        ]
    })";
    const fs::path pause_path = tmp_dir / "pause_fields_gate.adofai";
    GATE_CHECK(write_text_file(pause_path, pause_json), "write pause_fields chart");
    Chart cpz;
    GATE_CHECK(load_or_build_chart(pause_path.string(), cpz), "load pause_fields chart");
    if (cpz.tiles.size() >= 7) {
        GATE_NEAR(cpz.tiles[1].extra_beats, 2.0, 1e-6, "Pause(duration 2) -> extra_beats 2");
        GATE_CHECK(cpz.tiles[1].pause_ticks == 2, "Pause countdownTicks 2 lands on tile");
        GATE_CHECK(cpz.tiles[1].pause_corr == -1, "angleCorrectionDir numeric -1 -> Backward");
        GATE_NEAR(cpz.tiles[2].extra_beats, 0.0, 1e-6, "Pause on midspin tile is ignored (no extra_beats)");
        GATE_CHECK(cpz.tiles[2].pause_ticks == 0, "Pause on midspin tile schedules no ticks");
        GATE_NEAR(cpz.tiles[3].extra_beats, 0.5, 1e-6, "Pause(duration 0.5) -> extra_beats 0.5");
        GATE_CHECK(cpz.tiles[3].pause_corr == 1, "angleCorrectionDir \"Forward\" -> Forward");
        GATE_NEAR(cpz.tiles[6].extra_beats, 0.0, 1e-6, "Pause on portal floor (no nextfloor) is ignored");
    } else {
        GATE_CHECK(false, "pause_fields tiles >= 7");
    }

    // 5c. HandlePause（scrPlanet.cs:1581-1608）：入口连续，cosmeticAngle 在 1 拍内 OutSine 归零，出口收敛到下砖入口角
    auto wrap180 = [](double d) {
        d = wrap360(d);
        return (d > 180.0) ? d - 360.0 : d;
    };
    auto check_pause_dwell = [&](const char* name, const std::string& json) {
        const fs::path path = tmp_dir / ("pause_dwell_" + std::string(name) + "_gate.adofai");
        GATE_CHECK(write_text_file(path, json), "write pause_dwell chart");
        Chart c;
        GATE_CHECK(load_or_build_chart(path.string(), c), "load pause_dwell chart");
        GATE_CHECK(c.tiles.size() >= 3, "pause_dwell tiles >= 3");
        if (c.tiles.size() < 3) return;
        const int64_t t1 = c.tiles[1].t_ns;
        const int64_t t2 = c.tiles[2].t_ns;
        const AutoPlayState ap_before = eval_autoplay(c, t1 - 1000000LL);
        const AutoPlayState ap_enter = eval_autoplay(c, t1 + 1000000LL);
        const double a0 = ap_before.orbit_deg;
        const double a_enter = ap_enter.orbit_deg;
        const double a_exit = eval_autoplay(c, t2 - 1000000LL).orbit_deg;
        const double a_next = eval_autoplay(c, t2 + 1000000LL).orbit_deg;
        GATE_NEAR(wrap180(a_enter - wrap360(a0 + 180.0)), 0.0, 2.0, "pause entry swaps pivot/orbiter smoothly");
        GATE_CHECK(std::hypot(ap_enter.p1_x - ap_before.pivot_x, ap_enter.p1_y - ap_before.pivot_y) < 0.05,
                   "pause entry world pos is continuous");
        GATE_NEAR(wrap180(a_next - wrap360(a_exit + 180.0)), 0.0, 2.0, "pause exit arrives at next tile entry");
    };
    check_pause_dwell("turn90", R"({
        "angleData": [0, 90, 90, 90],
        "settings": { "version": 17, "bpm": 120, "pitch": 100, "countdownTicks": 0, "separateCountdownTime": true },
        "actions": [ { "floor": 1, "eventType": "Pause", "duration": 1, "angleCorrectionDir": -1 } ]
    })");
    check_pause_dwell("turn45", R"({
        "angleData": [0, 45, 45, 45],
        "settings": { "version": 17, "bpm": 120, "pitch": 100, "countdownTicks": 0, "separateCountdownTime": true },
        "actions": [ { "floor": 1, "eventType": "Pause", "duration": 1, "angleCorrectionDir": "Forward" } ]
    })");
    // 6. 6.640：动画层拍长与砖时轴同一口径 —— pitch=200% 时 anim_segs 的 beat_ev_ns 必须是
    //   60e9/(120*2)=0.25s（旧式 60e9/120=0.5s 丢 pitch，appear/disappear 会按 1/pitch 缩放错）
    const std::string anim_json = R"({
        "angleData": [0, 0, 0, 0],
        "settings": { "version": 13, "bpm": 120, "pitch": 200, "countdownTicks": 4, "separateCountdownTime": true },
        "actions": [
            { "floor": 1, "eventType": "AnimateTrack", "trackAnimation": "Scatter", "beatsAhead": 4, "beatsBehind": 0, "duration": 2 }
        ]
    })";
    const fs::path anim_path = tmp_dir / "anim_pitch_gate.adofai";
    GATE_CHECK(write_text_file(anim_path, anim_json), "write anim_pitch_gate chart");
    Chart canim;
    GATE_CHECK(load_or_build_chart(anim_path.string(), canim), "load anim_pitch_gate chart");
    GATE_CHECK(!canim.anim_segs.empty(), "anim_pitch_gate has anim segment");
    if (!canim.anim_segs.empty()) {
        GATE_CHECK(std::llabs(canim.anim_segs[0].beat_ev_ns - 250000000LL) <= 2LL,
                   "anim_seg beat_ev_ns = 0.25s @ 120bpm pitch=200% (pitch applied)");
    }
    GATE_CHECK(canim.tiles.size() >= 3 && std::llabs(canim.tiles[2].dt_ns - 250000000LL) <= 2000LL,
               "tile dt_ns = 0.25s @ 120bpm pitch=200% (same beat length as anim)");
    GATE_CHECK(std::llabs(canim.countdown_ns - 1000000000LL) <= 2000LL,
               "countdown_ns = 4 x 0.25s @ 120bpm pitch=200% (same beat length again)");
}

static void test_all_systems(const fs::path& tmp_dir) {
    // 构造覆盖轨道/事件/行星/相机/装饰/粒子/对象/滤镜的综合谱面（120 BPM -> 0.5s/beat）
    // 6.692：pulseOnFloor 的 schema 缺键默认已改为 true（LevelEditorProperties.json:4985-4987）；
    //   本 fixture 的相机断言（zoom -> 200）测的是 MoveCamera 补间本身、不含落砖脉冲，
    //   故显式钉 false，脉冲另有门禁覆盖。
    const std::string chart_json = R"({
        "angleData": [0, 0, 0, 0, 0, 0, 999, 0, 0, 0, 0, 0],
        "settings": {
            "version": 14,
            "bpm": 120,
            "pitch": 100,
            "countdownTicks": 0,
            "separateCountdownTime": true,
            "tileColor": "ffffff",
            "trackColor": "ffffff",
            "backgroundColor": "000000",
            "bgImage": "bg0.png",
            "bgDisplayMode": "Unscaled",
            "parallax": [50, 25],
            "showDefaultBGIfNoImage": true,
            "zoom": 100,
            "pulseOnFloor": false
        },
        "actions": [
            { "floor": 1, "eventType": "SetSpeed", "speedType": "Multiplier", "bpmMultiplier": 2.0 },
            { "floor": 2, "eventType": "CustomBackground", "bgImage": "bg1.png", "bgDisplayMode": "Tiled", "parallax": [20, 80], "imageSmoothing": false, "lockRot": true, "scalingRatio": 200 },
            { "floor": 4, "eventType": "CustomBackground", "bgImage": "", "color": "112233" },
            { "floor": 2, "eventType": "Twirl" },
            { "floor": 3, "eventType": "ScaleRadius", "scale": 200 },
            { "floor": 4, "eventType": "Hold", "duration": 1, "distanceMultiplier": 100, "landingAnimation": false },
            { "floor": 5, "eventType": "Pause", "duration": 1.0, "countdownTicks": 0, "angleCorrectionDir": -1 },
            { "floor": 1, "eventType": "MoveTrack", "startTile": [8, "ThisTile"], "endTile": [8, "ThisTile"], "duration": 0, "scale": [200, 0], "angleOffset": 0 },
            { "floor": 1, "eventType": "MoveCamera", "duration": 2, "relativeTo": "Global", "position": [10, -4], "rotation": 45, "zoom": 200, "angleOffset": 0, "ease": "Linear" },
            { "floor": 1, "eventType": "MoveDecorations", "duration": 4, "tag": "ov", "positionOffset": [10, 0], "opacity": 20, "angleOffset": 0, "ease": "Linear" },
            { "floor": 1, "eventType": "MoveDecorations", "duration": 4, "tag": "ov", "positionOffset": [20, 0], "angleOffset": 360, "ease": "Linear", "imageSmoothing": false },
            { "floor": 1, "eventType": "EmitParticle", "tag": "ptc", "count": 4500, "angleOffset": 0 },
            { "floor": 1, "eventType": "SetFilter", "filter": "Invert", "enabled": true, "intensity": 100, "angleOffset": 0 },
            { "floor": 2, "eventType": "SetFilterAdvanced", "filter": "CameraFilterPack/TV_Chromatical2", "enabled": true, "filterProperties": "\"Aberration\": 10, \"Fade\": 100", "angleOffset": 0 }
        ],
        "decorations": [
            { "floor": 1, "eventType": "AddDecoration", "decorationImage": "a.png", "tag": "ov", "relativeTo": "Global", "position": [0, 0], "parallax": [0, 0], "scale": [100, 100], "opacity": 100, "depth": -5, "imageSmoothing": true },
            { "floor": 1, "eventType": "AddDecoration", "decorationImage": "b.png", "tag": "ca", "relativeTo": "CameraAspect", "position": [10, 2], "scale": [100, 100], "opacity": 100, "depth": -4, "imageSmoothing": false },
            { "floor": 1, "eventType": "AddDecoration", "decorationImage": "m.png", "tag": "mk", "maskingType": "Mask", "maskingTarget": "grp1", "depth": 0 },
            { "floor": 1, "eventType": "AddDecoration", "decorationImage": "c.png", "tag": "inmk", "maskingType": "VisibleInsideMask", "maskingTarget": "grp1", "depth": -2 },
            { "floor": 1, "eventType": "AddParticle", "tag": "ptc", "autoPlay": true, "maxParticles": 5000, "lifeTime": [5, 5], "emissionRate": 1000, "size": [10, 10], "color": ["ffffffff", "ffffffff"], "depth": -3 },
            { "floor": 1, "eventType": "AddObject", "objectType": "Floor", "trackColorType": "Volume", "trackColor": "00000000", "secondaryTrackColor": "ffffff", "depth": -1 },
            { "floor": 2, "eventType": "AddObject", "objectType": "Planet", "planetColorType": "DefaultRed", "depth": 5 },
            { "floor": 3, "eventType": "AddObject", "objectType": "PlayerBubble", "appearStartOffset": 1, "disappearOffset": 2, "depth": -6 }
        ]
    })";

    const fs::path chart_path = tmp_dir / "sys_gate.adofai";
    GATE_CHECK(write_text_file(chart_path, chart_json), "write temp chart");

    Chart chart;
    GATE_CHECK(load_or_build_chart(chart_path.string(), chart), "load_or_build_chart");
    GATE_CHECK(chart.tiles.size() >= 12, "parsed tile count >= 12");

    // 1. 轨道与事件解析门禁
    for (size_t i = 1; i < chart.tiles.size(); ++i) {
        GATE_CHECK(chart.tiles[i].t_ns >= chart.tiles[i - 1].t_ns, "tile timestamps monotonic");
    }
    // ScaleRadius(200%) 在 floor 3 起半径翻倍 -> floor 3..4 间距 = 2.0
    const double step3 = std::hypot(chart.tiles[4].x - chart.tiles[3].x, chart.tiles[4].y - chart.tiles[3].y);
    GATE_NEAR(step3, 2.0, 1e-3, "floor 3 ScaleRadius step = 2.0");
    // MoveTrack 保留 2D scale_y == 0
    bool found_2d_mt = false;
    for (const auto& mt : chart.move_track_events) {
        if (mt.has_scale && mt.has_scale_y && std::abs(mt.scale - 2.0f) < 1e-3f && std::abs(mt.scale_y) < 1e-4f) {
            found_2d_mt = true;
        }
    }
    GATE_CHECK(found_2d_mt, "MoveTrack preserves 2D scale [200, 0]");
    GATE_CHECK(chart.decorations.size() == 8, "8 decorations parsed");
    GATE_CHECK(chart.decorations[0].image_smoothing == 1, "deco[0] imageSmoothing=true");
    GATE_CHECK(chart.decorations[1].rel_to == 5, "deco[1] CameraAspect rel_to=5");
    GATE_CHECK(chart.decorations[1].image_smoothing == 0, "deco[1] imageSmoothing=false");
    GATE_CHECK(chart.decorations[2].masking_type == 1 && chart.decorations[2].mask_target_tag == "grp1", "Mask targetTag parsed");

    // 2. 行星系统门禁
    size_t prev_tile = 0;
    for (int step = 0; step <= 20; ++step) {
        const int64_t t_ns = static_cast<int64_t>(step) * 200000000LL;
        AutoPlayState ap = eval_autoplay(chart, t_ns);
        GATE_CHECK(ap.cur_tile >= prev_tile, "autoplay cur_tile monotonic");
        prev_tile = ap.cur_tile;
        GATE_CHECK(std::isfinite(ap.pivot_x) && std::isfinite(ap.pivot_y) && std::isfinite(ap.orbit_deg), "autoplay finite");
    }

    // 3. 相机系统门禁 (floor 1 在 t=0.5s, 240 BPM 后 2 beats = 0.5s, t=1.1s 必已到达目标)
    CameraController cam;
    cam.init(chart);
    for (int f = 0; f <= 30; ++f) {
        const int64_t t_ns = static_cast<int64_t>(f) * 50000000LL;
        AutoPlayState ap = eval_autoplay(chart, t_ns);
        cam.update(chart, t_ns, 0.05, ap.pivot_x, ap.pivot_y, ap.bpm, static_cast<int>(ap.cur_tile));
    }
    const CameraState cs = cam.state();
    GATE_NEAR(cs.world_x, 10.0, 0.05, "MoveCamera Global X -> 10");
    GATE_NEAR(cs.world_y, -4.0, 0.05, "MoveCamera Global Y -> -4");
    GATE_NEAR(cs.rot_deg, 45.0, 0.05, "MoveCamera rot -> 45");
    GATE_NEAR(cs.zoom, 200.0, 1.0, "MoveCamera zoom -> 200");

    // 4. 装饰 / 粒子 / 对象 / 滤镜门禁
    // floor 1 后 SetSpeed 2x -> 240 BPM (0.25s/beat)
    // MoveDecorations A: dur=4 beats @240bpm = 1.0s, pos=[10,0], opacity=20
    // MoveDecorations B: ao=360 (2 beats @240bpm = 0.5s), dur=1.0s, pos=[20,0], imageSmoothing=false
    // 在 t = tiles[1].t_ns + 0.75s:
    //   A 的 X 被 B Kill(complete:true) -> 10.0；B 进度 u=0.25 -> pos_x = 10 + (20-10)*0.25 = 12.5
    //   A 的 opacity 未被 B 覆盖 -> u_A=0.75 -> opacity = 100 + (20-100)*0.75 = 40 -> a = 0.40
    const int64_t t_vfx = chart.tiles[1].t_ns + 750000000LL;
    VfxState vfx;
    vfx.volume_tracker = 0.25f;
    eval_vfx(chart, t_vfx, 0, chart.tiles.size(), 0.0, 0.0, 16.0, 9.0, vfx);

    const DecoRenderItem* ov_item = nullptr;
    const DecoRenderItem* ca_item = nullptr;
    for (const auto& it : vfx.fg_decos) {
        if (it.tag == "ov") ov_item = &it;
        if (it.tag == "ca") ca_item = &it;
    }
    GATE_CHECK(ov_item != nullptr, "ov deco emitted in fg_decos");
    if (ov_item) {
        GATE_NEAR(ov_item->x, 12.5, 1e-3, "MoveDecorations Kill(complete:true) X=12.5");
        GATE_NEAR(ov_item->a, 0.40f, 1e-3, "MoveDecorations non-overridden opacity a=0.40");
        GATE_CHECK(ov_item->image_smoothing == 0, "MoveDecorations imageSmoothing=false applied");
    }
    GATE_CHECK(ca_item != nullptr, "CameraAspect deco emitted");
    if (ca_item) {
        const double expect_x = ((10.0 * (9.0 / 16.0)) / 20.0) * 2.0 * 16.0;
        GATE_NEAR(ca_item->x, expect_x, 1e-3, "CameraAspect X scaled by half_h/half_w");
        GATE_CHECK(ca_item->image_smoothing == 0, "AddDecoration imageSmoothing=false preserved");
    }

    // Volume 变色门禁
    GATE_CHECK(vfx.obj_floors.size() == 1, "AddObject Floor emitted");
    if (!vfx.obj_floors.empty()) {
        GATE_NEAR(vfx.obj_floors[0].r, 0.25f, 1e-3, "AddObject Floor Volume r=0.25");
        GATE_NEAR(vfx.obj_floors[0].g, 0.25f, 1e-3, "AddObject Floor Volume g=0.25");
        GATE_NEAR(vfx.obj_floors[0].b, 0.25f, 1e-3, "AddObject Floor Volume b=0.25");
        GATE_NEAR(vfx.obj_floors[0].a, 0.0f, 1e-3, "AddObject Floor alpha multiplies trackColor.a (RGBA 00 = transparent)");
    }
    // Planet seq 门禁
    GATE_CHECK(vfx.obj_planets.size() == 1 && vfx.obj_planets[0].depth == 5, "AddObject Planet depth=5 emitted");
    // PlayerBubble 未开 COOP 时隐藏
    GATE_CHECK(vfx.obj_bubbles.empty(), "PlayerBubble hidden without HYPERORBIT_COOP");
    // 粒子无 3000 硬上限门禁（EmitParticle 4500 + emissionRate）
    GATE_CHECK(vfx.particles.size() >= 4500, "particles.size() >= 4500 (no 3000 hard cap)");
    // 滤镜求值门禁
    GATE_CHECK(vfx.filter_val[static_cast<size_t>(FilterType::Invert)] > 0.99f, "SetFilter Invert active");
    GATE_CHECK(vfx.chroma_on, "SetFilterAdvanced TV_Chromatical2 active");

    // 4.5 背景系统门禁（settings.parallax + CustomBackground 切换/点采样 + 空 bgImage 清空）
    {
        VfxState vbg0;
        eval_vfx(chart, chart.tiles[0].t_ns, 0, 12, 0.0, 0.0, 16.0, 9.0, vbg0);
        GATE_CHECK(vbg0.bg_img_id >= 0, "settings.bgImage active at t=0");
        GATE_NEAR(vbg0.bg_img_par_x, 50.0f, 1e-3, "settings bg_img_par_x=50");
        GATE_NEAR(vbg0.bg_img_par_y, 25.0f, 1e-3, "settings bg_img_par_y=25");
        GATE_CHECK(vbg0.bg_img_smooth == 1, "settings bg_img_smooth=1");
        GATE_CHECK(!vbg0.default_bg_visible, "default_bg_visible=false when bgImage set");

        VfxState vbg2;
        eval_vfx(chart, chart.tiles[2].t_ns, 0, 12, 0.0, 0.0, 16.0, 9.0, vbg2);
        GATE_CHECK(vbg2.bg_img_id >= 0 && vbg2.bg_img_id != vbg0.bg_img_id, "floor 2 CustomBackground switched image");
        GATE_CHECK(vbg2.bg_img_mode == 2, "floor 2 CustomBackground Tiled mode=2");
        GATE_NEAR(vbg2.bg_img_par_x, 20.0f, 1e-3, "floor 2 CustomBackground par_x=20");
        GATE_NEAR(vbg2.bg_img_par_y, 80.0f, 1e-3, "floor 2 CustomBackground par_y=80");
        GATE_CHECK(vbg2.bg_img_smooth == 0, "floor 2 CustomBackground imageSmoothing=false");
        GATE_CHECK(vbg2.bg_img_lock_rot == 1, "floor 2 CustomBackground lockRot=true");
        GATE_NEAR(vbg2.bg_img_scaling, 2.0f, 1e-3, "floor 2 CustomBackground scaling=2.0");

        VfxState vbg4;
        eval_vfx(chart, chart.tiles[4].t_ns + 1000LL, 0, 12, 0.0, 0.0, 16.0, 9.0, vbg4);
        GATE_CHECK(vbg4.bg_img_id == -1, "floor 4 CustomBackground empty bgImage clears bg_img_id");
        GATE_CHECK(vbg4.default_bg_visible, "floor 4 CustomBackground restores default_bg_visible");
        GATE_NEAR(vbg4.bg_color[0], 0x11 / 255.0f, 1e-3, "floor 4 bg_color R=0x11");
        GATE_NEAR(vbg4.bg_color[1], 0x22 / 255.0f, 1e-3, "floor 4 bg_color G=0x22");
        GATE_NEAR(vbg4.bg_color[2], 0x33 / 255.0f, 1e-3, "floor 4 bg_color B=0x33");
    }

    // 5. 输入 / KeyViewer 门禁
    AutoPlayKeyViewer kv;
    kv.init(chart);
    GATE_CHECK(kv.active_keys() >= 2, "KeyViewer active_keys >= 2");
    for (int f = 0; f <= 10; ++f) {
        const int64_t t_ns = static_cast<int64_t>(f) * 100000000LL;
        AutoPlayState ap = eval_autoplay(chart, t_ns);
        kv.update(chart, ap.cur_tile, t_ns, 0.1, ap.bpm);
    }

    // 6. 音频系统门禁
    AudioEngine audio;
    const float vt = audio.sample_volume_tracker(0.5);
    GATE_NEAR(vt, 1.0f, 1e-6, "AudioEngine::sample_volume_tracker default=1.0");

    // 6b. 音频排程门禁（6.650）：sndHat 踩点 / 暂停倒数 / 换球音 / PlaySound 三参 / 结束镲 / 默认击打音
    {
        // 12 砖 @120bpm（0.5 s/beat，0° 转向的砖 1 拍、90° 转向半拍）+ countdownTicks 4
        const std::string a_json = R"({
            "angleData": [0, 0, 0, 90, 90, 180, 180, 270, 270, 0, 0, 90],
            "settings": {
                "version": 13, "bpm": 120, "pitch": 100, "countdownTicks": 4,
                "separateCountdownTime": true, "hitsound": "SnareHouse", "hitsoundVolume": 100,
                "trackColor": "ffffff", "backgroundColor": "000000", "zoom": 100
            },
            "actions": [
                { "floor": 2, "eventType": "MultiPlanet", "planets": "ThreePlanets" },
                { "floor": 2, "eventType": "SetHitsound", "hitsound": "Hat", "gameSound": "Midspin", "hitsoundVolume": 100 },
                { "floor": 3, "eventType": "PlaySound", "hitsound": "Kick", "pitch": 80, "offset": 0, "hitsoundVolume": 100 },
                { "floor": 4, "eventType": "Multitap", "taps": 2 },
                { "floor": 5, "eventType": "Pause", "duration": 1, "countdownTicks": 4 },
                { "floor": 7, "eventType": "MultiPlanet", "planets": "TwoPlanets" },
                { "floor": 8, "eventType": "PlaySound", "hitsound": "Hat", "pitch": 50, "offset": 0, "hitsoundVolume": 100 },
                { "floor": 9, "eventType": "Hold", "duration": 1, "distanceMultiplier": 100 }
            ],
            "decorations": []
        })";
        const fs::path a_path = tmp_dir / "audio_gate.adofai";
        GATE_CHECK(write_text_file(a_path, a_json), "write audio_gate chart");
        Chart ca;
        GATE_CHECK(load_or_build_chart(a_path.string(), ca), "load audio_gate chart");

        AudioEngine ae;
        ae.prepare_schedule(ca);
        const auto d = ae.schedule_diag();
        std::printf("[GATE-DIAG] audio_gate: tiles=%zu ready=%zu hits=%zu extras=%zu ticks=%zu veh=%zu holds=%zu cym=%lld hs=%d gain=%.3f\n",
                    ca.tiles.size(), d.ready, d.hits, d.extras, d.ticks, d.vehicles, d.holds,
                    static_cast<long long>(d.cymbal_frame), static_cast<int>(d.default_hitsound),
                    static_cast<double>(d.hit_mix_gain));
        std::printf("[GATE-DIAG] audio_gate hit_sounds:");
        for (int8_t s : d.hit_sounds) std::printf(" %d", static_cast<int>(s));
        std::printf("\n[GATE-DIAG] audio_gate taps=%zu:", ca.taps.size());
        for (const auto& tp : ca.taps) std::printf(" (f=%d,t=%d)", static_cast<int>(tp.floor), static_cast<int>(tp.taps));
        std::printf("\n");
        // scrConductor.cs:657 —— 倒计时 ticks 下 sndHat（settings.countdownTicks=4）
        GATE_CHECK(d.ready == 4, "audio: countdown ticks = 4 (sndHat 踩点)");
        // scrConductor.cs:409 —— 关卡默认击打音 settings.hitsound（HitSound.SnareHouse = 19）
        GATE_CHECK(d.default_hitsound == 19, "audio: level default hitsound = SnareHouse(19)");
        // 混音链（scrController.cs:2722-2734 + RDUtils.cs:205-209）：
        //   AudioListener.volume = 0.5*(globalVolume/10)^2 ⇒ 缺省 globalVolume=10 ⇒ 0.5
        //   各总线缺省 10/10 ⇒ 0 dB ⇒ 1.0 ⇒ 一下 sndHat 的总增益 = 0.5 × 1.0 × hitsoundVolume(1.0) = 0.5
        GATE_NEAR(d.mix_master, 0.5f, 1e-4f, "audio: mixer master = 0.5*(globalVolume/10)^2");
        GATE_NEAR(d.mix_music, 1.0f, 1e-4f, "audio: MusicVolume bus 0 dB at slider 10");
        GATE_NEAR(d.mix_hitsounds, 1.0f, 1e-4f, "audio: HitsoundsVolume bus 0 dB at slider 10");
        GATE_NEAR(d.mix_sfx, 1.0f, 1e-4f, "audio: SfxVolume bus 0 dB at slider 10");
        GATE_NEAR(d.hit_mix_gain, 0.5f, 1e-4f, "audio: hit mix gain = master x hitsounds x hitsoundVolume");
        GATE_CHECK(!d.fast_takeoff, "audio: normal run keeps the countdown (no fastTakeoff)");
        // scnGame.cs:1629 / scrConductor.cs:648 —— 自动播放（fastTakeoff）不出倒计时踩点
        {
            AudioEngine auto_ae;
            auto_ae.prepare_schedule(ca, /*auto_mode=*/true);
            const auto ad = auto_ae.schedule_diag();
            GATE_CHECK(ad.fast_takeoff && ad.ready == 0,
                       "audio: fastTakeoff (RDC.auto) skips countdown hi-hats");
            GATE_CHECK(ad.hits == d.hits && ad.cymbal_frame == d.cymbal_frame,
                       "audio: fastTakeoff only drops the countdown ticks");
        }
        // scrConductor.cs:442-455 —— 一个 Pause(countdownTicks=4) 排 4 下倒数
        GATE_CHECK(d.ticks == 4, "audio: pause countdown ticks = 4");
        // scrConductor.cs:522-527 —— 两次 numPlanets 变化 -> 两条换球音
        GATE_CHECK(d.vehicles == 2, "audio: 2 planet-change vehicles sounds");
        // ffxPlaySound.cs —— 两条 PlaySound（pitch 80 / 50）
        GATE_CHECK(d.extras == 2, "audio: 2 PlaySound events scheduled");
        // scrConductor.cs:661-663 —— 结束镲排在末砖 entry
        {
            const long long expect = static_cast<long long>(
                std::llround(ca.tiles.back().t_ns / 1e9 * 48000.0));
            GATE_CHECK(d.cymbal_frame == expect, "audio: cymbal crash scheduled at last floor entry");
        }
        GATE_CHECK(!d.pseudo_bgm, "audio: normal path (no pseudo-BGM) for a 12-floor chart");
        GATE_CHECK(d.hits > 0, "audio: hits scheduled");
        // scrConductor.cs:492-501 —— Multitap(tapsNeeded>1) 那一下改走中旋音：本谱只有一个 Multitap 砖，
        //   SetHitsound{gameSound:Midspin, Hat} 把中旋音钉成 Hat(0)，其余砖仍是关卡默认 SnareHouse(19)
        {
            // hit_sounds 里 -1 = "跟随关卡默认音"（= SnareHouse 19），0 = Hat
            size_t hat = 0, eff_snare = 0;
            for (int8_t s : d.hit_sounds) {
                if (s == 0) ++hat;
                else if (s == 19 || s == -1) ++eff_snare;
            }
            GATE_CHECK(hat == 1 && eff_snare == d.hit_sounds.size() - 1,
                       "audio: Multitap floor uses midspin hitsound (Hat), others keep SnareHouse");
        }

        // 密集谱（6000 bpm -> 10 ms 一砖）：证明没有 15 ms 击打节流，也没有人为声部上限
        std::string dense_angles = "0";
        for (int i = 1; i < 64; ++i) dense_angles += ", 0";
        const std::string b_json = std::string(R"({
            "angleData": [)") + dense_angles + R"(],
            "settings": {
                "version": 13, "bpm": 6000, "pitch": 100, "countdownTicks": 1,
                "separateCountdownTime": true, "hitsound": "Kick", "hitsoundVolume": 100,
                "trackColor": "ffffff", "backgroundColor": "000000", "zoom": 100
            },
            "actions": [],
            "decorations": []
        })";
        const fs::path b_path = tmp_dir / "audio_dense_gate.adofai";
        GATE_CHECK(write_text_file(b_path, b_json), "write audio_dense_gate chart");
        Chart cb;
        GATE_CHECK(load_or_build_chart(b_path.string(), cb), "load audio_dense_gate chart");
        AudioEngine be;
        be.prepare_schedule(cb);
        const auto db = be.schedule_diag();
        std::printf("[GATE-DIAG] audio_dense: tiles=%zu hits=%zu dt1=%.6f\n", cb.tiles.size(), db.hits,
                    cb.tiles.size() > 2 ? cb.tiles[1].dt_ns / 1e9 : -1.0);
        // 64 砖（首砖是起始垫砖，跳过）-> 64 下全留。间隔 10 ms 小于旧节流 15 ms、总数大于旧上限 24，
        // 旧实现会砍掉近一半，所以这条同时钉住"无 15 ms 节流"与"无声部上限"。
        GATE_CHECK(db.hits == 64, "audio: 64/64 hits kept @10ms spacing (no 15ms throttle, no voice cap)");

        // 常规击打音为 None 时整块砖静音（scrConductor.cs:495 的 `hitSound != HitSound.None` 闸，
        //   连中旋音也不响）—— 这里给一块 Midspin 砖并配 Midspin 音，仍然应该静音
        const std::string c_json = R"({
            "angleData": [0, 0, 999, 0, 0, 90, 90],
            "settings": {
                "version": 13, "bpm": 120, "pitch": 100, "countdownTicks": 2,
                "separateCountdownTime": true, "hitsound": "None", "hitsoundVolume": 100,
                "trackColor": "ffffff", "backgroundColor": "000000", "zoom": 100
            },
            "actions": [
                { "floor": 1, "eventType": "SetHitsound", "hitsound": "Hat", "gameSound": "Midspin", "hitsoundVolume": 100 }
            ],
            "decorations": []
        })";
        const fs::path c_path = tmp_dir / "audio_none_gate.adofai";
        GATE_CHECK(write_text_file(c_path, c_json), "write audio_none_gate chart");
        Chart cc;
        GATE_CHECK(load_or_build_chart(c_path.string(), cc), "load audio_none_gate chart");
        AudioEngine ce;
        ce.prepare_schedule(cc);
        const auto dc = ce.schedule_diag();
        bool all_none = dc.default_hitsound == 6;
        for (int8_t s : dc.hit_sounds) all_none = all_none && (s == 6);
        GATE_CHECK(all_none, "audio: hitsound None mutes every hit (midspin sound included)");

        // 中旋砖是"零时长孪生砖"（scrLevelMaker.cs:628-641：midSpin 时 num4=0 ⇒ 下一砖同刻；
        //   台账 5.5xx 的 `temp\chart_time.py` 对表也是 midspin dt=0）。音频靠这条才等价：
        //   原版在 midspin 砖静音、把中旋音排到**下一砖**（scrConductor.cs:495 `!scrFloor2.midSpin`），
        //   我方排在中旋砖本身 —— 只有两砖同刻时才是同一瞬间。
        {
            size_t mid = cc.tiles.size();
            for (size_t i = 0; i < cc.tiles.size(); ++i) {
                if (cc.tiles[i].is_midspin) { mid = i; break; }
            }
            GATE_CHECK(mid + 1 < cc.tiles.size(), "audio: midspin tile present in probe chart");
            if (mid + 1 < cc.tiles.size()) {
                GATE_CHECK(cc.tiles[mid].t_ns == cc.tiles[mid + 1].t_ns,
                           "audio: midspin tile is a zero-length twin (same t_ns as next)");
            }
        }
    }
}

static void test_judge_system() {
    using namespace ho::judge;

    // 1. 窗口公式：bpm 100 / pitch 1 / marginScale 1（Normal、桌面、无速通）
    Ctx c;
    c.bpm = 100.0;
    const Windows w = windows(c);
    GATE_NEAR(w.xp, 12.5 / 180.0 * 600.0, 1e-9, "judge: XPerfect 12.5deg @100bpm");
    GATE_NEAR(w.p, 100.0, 1e-9, "judge: Pure 30deg @100bpm");
    GATE_NEAR(w.g, 150.0, 1e-9, "judge: Perfect 45deg @100bpm");
    GATE_NEAR(w.gd, 200.0, 1e-9, "judge: Counted 60deg @100bpm");

    // 2. 符号回归（6.659）：twirl 之后 Tile::bpm 为负，窗必须与正向逐位一致
    Ctx cn = c;
    cn.bpm = -100.0;
    const Windows wn = windows(cn);
    GATE_CHECK(wn.xp == w.xp && wn.p == w.p && wn.g == w.g && wn.gd == w.gd,
               "judge: CCW floor (bpm<0) keeps CW windows (twirl regression)");

    // 3. pitch 只除后三档，XPerfect 不动（scrMisc.cs:280）
    Ctx cp = c;
    cp.pitch = 2.0;
    const Windows wp = windows(cp);
    GATE_NEAR(wp.xp, w.xp, 1e-12, "judge: pitch does not scale XPerfect");
    GATE_NEAR(wp.p, 50.0, 1e-9, "judge: pitch 2 halves Pure");
    GATE_NEAR(wp.g, 75.0, 1e-9, "judge: pitch 2 halves Perfect");
    GATE_NEAR(wp.gd, 100.0, 1e-9, "judge: pitch 2 halves Counted");

    // 4. marginScale 同样只作用后三档
    Ctx cm = c;
    cm.margin_scale = 0.5;
    const Windows wm = windows(cm);
    GATE_NEAR(wm.xp, w.xp, 1e-12, "judge: marginScale does not scale XPerfect");
    GATE_NEAR(wm.p, 50.0, 1e-9, "judge: marginScale 0.5 halves Pure");
    GATE_NEAR(wm.gd, 100.0, 1e-9, "judge: marginScale 0.5 halves Counted");

    // 5. 难度 / 速通 / 移动端：只动下限（bpm 1000 让角度项远小于下限）
    Ctx cf = c;
    cf.bpm = 1000.0;
    GATE_NEAR(windows(cf).gd, 65.0, 1e-9, "judge: Normal Counted floor 65ms");
    Ctx cs = cf;
    cs.difficulty = kStrict;
    GATE_NEAR(windows(cs).gd, 40.0, 1e-9, "judge: Strict Counted floor 40ms");
    Ctx cl = cf;
    cl.difficulty = kLenient;
    GATE_NEAR(windows(cl).gd, 91.0, 1e-9, "judge: Lenient Counted floor 91ms");
    Ctx ct = cf;
    ct.speed_trial = 2.0;
    GATE_NEAR(windows(ct).gd, 32.5, 1e-9, "judge: speedTrial 2 halves the floors");
    Ctx cmob = cf;
    cmob.mobile = true;
    GATE_NEAR(windows(cmob).gd, 90.0, 1e-9, "judge: mobile Counted floor 90ms");

    // 6. 9 档边界：早侧开区间、晚侧半开（scrMisc.cs:317-353 逐字）
    GATE_CHECK(margin_of(0.0, w) == 4, "judge: dt 0 = XPerfect");
    GATE_CHECK(margin_of(w.xp, w) == 4, "judge: dt == xp still XPerfect (closed upper)");
    GATE_CHECK(margin_of(w.xp + 1e-6, w) == 5, "judge: dt > xp = PerfectPlus");
    GATE_CHECK(margin_of(w.p, w) == 5, "judge: dt == p = PerfectPlus");
    GATE_CHECK(margin_of(w.p + 1e-6, w) == 6, "judge: dt > p = LatePerfect");
    GATE_CHECK(margin_of(w.g + 1e-6, w) == 7, "judge: dt > g = VeryLate");
    GATE_CHECK(margin_of(w.gd + 1e-6, w) == 8, "judge: dt > gd = TooLate");
    GATE_CHECK(margin_of(-w.xp, w) == 3, "judge: dt == -xp = PerfectMinus (open lower bound)");
    GATE_CHECK(margin_of(-w.p, w) == 2, "judge: dt == -p = EarlyPerfect (open lower)");
    GATE_CHECK(margin_of(-w.g, w) == 1, "judge: dt == -g = VeryEarly");
    GATE_CHECK(margin_of(-w.gd, w) == 0, "judge: dt == -gd = TooEarly");

    // 7. 5 档折叠 + 权重（TooEarly/Late = 0.2，不是 0）
    GATE_CHECK(grade_of_margin(4) == 0 && grade_of_margin(3) == 1 && grade_of_margin(5) == 1 &&
                   grade_of_margin(2) == 2 && grade_of_margin(6) == 2 && grade_of_margin(1) == 3 &&
                   grade_of_margin(7) == 3 && grade_of_margin(0) == 4 && grade_of_margin(8) == 4,
               "judge: 9 margins fold into 5 grades");
    GATE_NEAR(xacc_weight(0), 1.0, 1e-12, "judge: XPerfect weight 1.0");
    GATE_NEAR(xacc_weight(2), 0.75, 1e-12, "judge: Great weight 0.75");
    GATE_NEAR(xacc_weight(3), 0.4, 1e-12, "judge: Good weight 0.4");
    GATE_NEAR(xacc_weight(4), 0.2, 1e-12, "judge: TooEarly/Late weight 0.2");
    GATE_NEAR(margin_weight(0), 0.2, 1e-12, "judge: margin[TooEarly] weight 0.2");
    GATE_NEAR(margin_weight(8), 0.2, 1e-12, "judge: margin[TooLate] weight 0.2");
    GATE_NEAR(margin_weight(3), 1.0, 1e-12, "judge: margin[PerfectMinus] weight 1.0");

    // 8. XAccuracy：全 MISS 必须 20.00%，空表 100%
    const std::uint64_t all5[5] = {0, 0, 0, 0, 10};
    GATE_NEAR(xacc_from_5(all5), 20.0, 1e-9, "judge: all-MISS XAccuracy = 20%");
    const std::uint64_t all9[9] = {0, 0, 0, 0, 0, 0, 0, 0, 10};
    GATE_NEAR(xacc_from_9(all9), 20.0, 1e-9, "judge: all-TooLate 9-count = 20%");
    const std::uint64_t zero5[5] = {0, 0, 0, 0, 0};
    GATE_NEAR(xacc_from_5(zero5), 100.0, 1e-12, "judge: no hits = 100%");
    const std::uint64_t mix5[5] = {5, 5, 0, 0, 0};
    GATE_NEAR(xacc_from_5(mix5), 100.0, 1e-12, "judge: XP + P = 100%");
}

static void test_flow_system(const fs::path& tmp_dir) {
    using ho::flow::Flow;
    using ho::flow::State;

    // 1. 八态枚举顺序（States.cs:1-11 逐字：None/Start/Countdown/Checkpoint/PlayerControl/Fail/Fail2/Won）
    GATE_CHECK(static_cast<int>(State::kNone) == 0 && static_cast<int>(State::kStart) == 1 &&
                   static_cast<int>(State::kCountdown) == 2 && static_cast<int>(State::kCheckpoint) == 3 &&
                   static_cast<int>(State::kPlayerControl) == 4 && static_cast<int>(State::kFail) == 5 &&
                   static_cast<int>(State::kFail2) == 6 && static_cast<int>(State::kWon) == 7,
               "flow: States order matches States.cs");

    // 8 块 0° 砖 @120bpm + 4 tick 倒计时：tiles[1] = 2.0 s，之后每块 0.5 s
    std::string angles = "0";
    for (int i = 1; i < 8; ++i) angles += ", 0";
    const std::string json = std::string(R"({
        "angleData": [)") + angles + R"(],
        "settings": {
            "version": 13, "bpm": 120, "pitch": 100, "countdownTicks": 4,
            "separateCountdownTime": true, "hitsound": "Kick", "hitsoundVolume": 100,
            "trackColor": "ffffff", "backgroundColor": "000000", "zoom": 100
        },
        "actions": [],
        "decorations": []
    })";
    const fs::path path = tmp_dir / "flow_gate.adofai";
    GATE_CHECK(write_text_file(path, json), "write flow_gate chart");
    Chart chart;
    GATE_CHECK(load_or_build_chart(path.string(), chart), "load flow_gate chart");
    GATE_CHECK(chart.countdown_ns == 2000000000LL, "flow: countdown = 4 ticks @120bpm = 2.0 s");
    GATE_NEAR(chart.tiles[1].t_ns / 1e9, 2.0, 1e-9, "flow: tiles[1] entry = countdown end");

    ho::flow::Settings fs_default;   // Normal / pitch 1 / 速通 1 / 非自动
    Flow f;
    f.attach(&chart);
    f.set_settings(fs_default);

    // 2. 起播：Begin → Countdown；第 1 砖前 1 拍（1.50 s）切入 PlayerControl，支持首砖早按
    f.begin();
    GATE_CHECK(f.state() == State::kCountdown, "flow: begin -> Countdown");
    GATE_CHECK(!f.press(1.0).handled, "flow: press during Countdown is ignored");
    f.tick(1.49, 0.0);
    GATE_CHECK(f.state() == State::kCountdown, "flow: still Countdown at 1.49 s");
    f.tick(1.50, 0.5);
    GATE_CHECK(f.state() == State::kPlayerControl, "flow: (countdownTicks - 1) beats -> PlayerControl");
    // 首砖早按（1.97 s 命中 2.00 s，dt = -30 ms -> XPerfect）与 <180° 首砖（90° -> t1 = 1.75 s）
    {
        Flow f_early;
        f_early.attach(&chart);
        f_early.set_settings(fs_default);
        f_early.begin();
        f_early.tick(1.50, 0.5);
        const auto pe = f_early.press(1.97);
        GATE_CHECK(pe.counted && pe.margin == 4 && pe.advanced, "flow: early hit on floor 1 before 2.0s succeeds");

        const std::string js90 = R"({
            "angleData": [90, 0, 0],
            "settings": { "version": 13, "bpm": 120, "pitch": 100, "countdownTicks": 4, "separateCountdownTime": true },
            "actions": []
        })";
        const fs::path p90 = tmp_dir / "flow_first90.adofai";
        GATE_CHECK(write_text_file(p90, js90), "write flow_first90 chart");
        Chart c90;
        GATE_CHECK(load_or_build_chart(p90.string(), c90), "load flow_first90 chart");
        Flow f90;
        f90.attach(&c90);
        f90.set_settings(fs_default);
        f90.begin();
        f90.tick(1.50, 0.5);
        GATE_CHECK(f90.state() == State::kPlayerControl, "flow(90deg): PlayerControl active before t1=1.75s");
        const auto p90h = f90.press(1.75);
        GATE_CHECK(p90h.counted && p90h.margin == 4, "flow(90deg): floor 1 hit at 1.75s succeeds");
    }

    // 3. 命中：压点 = XPerfect（窗 max(16.67, 12.5°/180° * 0.5 s) = 34.72 ms）
    ho::flow::Flow::Press p = f.press(2.0);
    GATE_CHECK(p.handled && p.counted && p.advanced && p.margin == 4, "flow: on-time press = XPerfect, advanced");
    GATE_CHECK(f.next_tile() == 2, "flow: next_tile advances to 2");
    GATE_CHECK(f.stats().counts[4] == 1 && f.stats().combo == 1 && f.stats().max_combo == 1,
               "flow: XPerfect recorded, combo = 1");
    GATE_CHECK(f.state() == State::kPlayerControl, "flow: mid-chart press keeps PlayerControl");

    // 4. TooLate（过窗 200 ms > gd 166.7 ms）：只记 Miss、不掉血、不推进（scrPlanet.cs:774 skipDamage）
    p = f.press(2.5 + 0.2);
    GATE_CHECK(p.margin == 8 && !p.counted && !p.died, "flow: late press = TooLate, no damage");
    GATE_CHECK(f.next_tile() == 2 && f.stats().combo == 0, "flow: TooLate neither advances nor keeps combo");
    GATE_CHECK(f.state() == State::kPlayerControl, "flow: TooLate press does not kill (fail bar untouched)");

    // 5. TooEarly：每下 0.5 伤，第三次（1.5 > 1）才死（scrFailBar.cs:73-88）
    p = f.press(2.5 - 0.25);
    GATE_CHECK(p.margin == 0 && !p.counted && !p.died, "flow: 1st too-early press only damages");
    GATE_CHECK(f.state() == State::kPlayerControl, "flow: 1st too-early press is not lethal");
    p = f.press(2.5 - 0.25);
    GATE_CHECK(!p.died && f.state() == State::kPlayerControl, "flow: 2nd too-early press still alive (bar = 1.0)");
    p = f.press(2.5 - 0.25);
    GATE_CHECK(p.died && f.state() == State::kFail, "flow: 3rd too-early press fills the bar -> Fail");
    GATE_CHECK(f.stats().deaths == 1, "flow: death counted");
    GATE_CHECK(f.stats().failed_floors == chart.playable() - 2, "flow: remaining floors registered as FailedFloor");

    // 6. Fail → 0.5 s 死亡动画 → Fail2（PlanetarySystem.cs:293-296）
    f.tick(2.5, 0.4);
    GATE_CHECK(f.state() == State::kFail, "flow: Fail holds during the 0.5 s crumble");
    f.tick(2.5, 0.2);
    GATE_CHECK(f.state() == State::kFail2, "flow: Fail -> Fail2 after 0.5 s");

    // 7. 重开：统计清零、回到 Countdown
    f.reset();
    f.begin();
    GATE_CHECK(f.state() == State::kCountdown && f.stats().total == 0 && f.stats().deaths == 0,
               "flow: restart clears stats and returns to Countdown");

    // 8. 打穿全谱 → Won（scrController.cs:2078），percentComplete = (seq+1)/N
    f.tick(2.0, 2.0);
    GATE_CHECK(f.state() == State::kPlayerControl, "flow: replay enters PlayerControl");
    bool won = false;
    for (std::size_t k = 1; k < chart.playable(); ++k) {
        const double t = static_cast<double>(chart.tiles[k].t_ns) * 1e-9;
        const auto r = f.press(t);
        GATE_CHECK(r.counted, "flow: clean hit on every floor");
        won = r.won;
    }
    GATE_CHECK(won && f.state() == State::kWon, "flow: last floor hit -> Won");
    GATE_NEAR(f.percent_complete(), 1.0, 1e-12, "flow: percentComplete = 100% on win");
    GATE_CHECK(f.stats().all_pure_perfect(false), "flow: all-XPerfect clear is All Pure Perfect");
    GATE_CHECK(!f.stats().all_pure_perfect(true), "flow: startedFromCheckpoint is never All Pure Perfect");

    // 9. 准确率口径（scrMarginTracker.cs:199-223）
    ho::flow::Stats st;
    for (int i = 0; i < 4; ++i) st.add(4);   // 4 x XPerfect
    st.add(2);                               // 1 x EarlyPerfect（半完美）
    st.add(8);                               // 1 x TooLate（玩家命中，权重 0.2）
    // percentAcc = perfect+semi / (hits+deaths) + perfect*1e-4 - failed*1e-4
    GATE_NEAR(st.percent_acc(), 5.0 / 6.0 + 4e-4, 1e-12, "flow: percentAcc formula");
    // percentXAcc = Σ权重 / 玩家命中数 = (4*1.0 + 0.75 + 0.2) / 6
    GATE_NEAR(st.percent_xacc(0), 4.95 / 6.0, 1e-12, "flow: percentXAcc formula");
    GATE_NEAR(st.percent_xacc(1), 4.95 / 6.0 * 0.9875, 1e-12, "flow: checkpoint penalty 0.9875^n");
    GATE_NEAR(static_cast<double>(st.perfect_hits()), 4.0, 1e-12, "flow: PerfectHitMargins count");
    GATE_NEAR(static_cast<double>(st.semiperfect_hits()), 1.0, 1e-12, "flow: SemiPerfectHitMargins count");
    ho::flow::Stats miss_only;
    miss_only.add(0);
    miss_only.add(8);
    GATE_NEAR(miss_only.percent_xacc(0), 0.2, 1e-12, "flow: all-miss XAcc = 20%");
    ho::flow::Stats empty;
    GATE_NEAR(empty.percent_xacc(0), 1.0, 1e-12, "flow: empty table XAcc = 100%");

    // 10. 自动播放：恒 XPerfect、逐砖推进、末砖 Won（本流程不参与画面，只记账）
    Flow fa;
    fa.attach(&chart);
    ho::flow::Settings fs_auto = fs_default;
    fs_auto.autoplay = true;
    fa.set_settings(fs_auto);
    fa.begin();
    fa.tick(2.0, 2.0);
    GATE_CHECK(fa.state() == State::kPlayerControl, "flow(auto): countdown end -> PlayerControl");
    fa.tick(2.0, 0.0);
    GATE_CHECK(fa.next_tile() == 2, "flow(auto): floor 1 auto-hit at its entry time");
    fa.tick(static_cast<double>(chart.tiles.back().t_ns) * 1e-9, 10.0);
    GATE_CHECK(fa.state() == State::kWon, "flow(auto): reaches Won at the last floor");
    GATE_CHECK(fa.stats().total == chart.playable() - 1 && fa.stats().counts[4] == chart.playable() - 1,
               "flow(auto): every floor recorded as XPerfect");

    // 11. 检查点：从 checkpoint 起播，到该砖 entry 才进 PlayerControl（scrController.cs:489-498）
    Flow fc;
    fc.attach(&chart);
    fc.set_settings(fs_default);
    fc.set_checkpoint(3);
    fc.begin();
    GATE_CHECK(fc.state() == State::kCheckpoint, "flow: checkpoint != 0 -> Checkpoint");
    GATE_CHECK(fc.next_tile() == 4, "flow: checkpoint resumes at seq+1");
    fc.tick(2.0, 0.0);
    GATE_CHECK(fc.state() == State::kCheckpoint, "flow: Checkpoint waits until its entry time");
    fc.tick(static_cast<double>(chart.tiles[3].t_ns) * 1e-9, 0.0);
    GATE_CHECK(fc.state() == State::kPlayerControl, "flow: Checkpoint -> PlayerControl at entry");
    // 12. 诊断打印：本谱在 Normal/120bpm 下的四档窗口（与 judge 门禁用同一公式）
    ho::judge::Ctx wc;
    wc.bpm = 120.0;
    const ho::judge::Windows wprobe = ho::judge::windows(wc);
    std::printf("[GATE-DIAG] flow_gate: floors=%zu countdown=%.2fs windows(xp/p/g/gd)=%.2f/%.2f/%.2f/%.2f ms\n",
                chart.playable(), chart.countdown_ns / 1e9, wprobe.xp, wprobe.p, wprobe.g, wprobe.gd);

    // ---------------------------------------------------------------- 6.661 输入系统补齐
    const std::string kSet = R"("settings": {"version": 13, "bpm": 120, "pitch": 100, "countdownTicks": 4,
        "separateCountdownTime": true, "hitsound": "Kick", "hitsoundVolume": 100,
        "trackColor": "ffffff", "backgroundColor": "000000", "zoom": 100},)";

    // 13. midspin：中旋砖照常判一次，落地后免费过一次砖并记 Midspin（scrPlanet.cs:777-798）
    {
        const std::string js = "{" + kSet + R"(
            "angleData": [0, 0, 999, 0, 0, 0, 0],
            "actions": [], "decorations": []})";
        const fs::path p = tmp_dir / "flow_midspin.adofai";
        GATE_CHECK(write_text_file(p, js), "write flow_midspin chart");
        Chart map;
        GATE_CHECK(load_or_build_chart(p.string(), map), "load flow_midspin chart");
        std::size_t mid = 0;
        for (std::size_t i = 1; i < map.playable(); ++i) {
            if (map.tiles[i].is_midspin) { mid = i; break; }
        }
        GATE_CHECK(mid != 0, "flow(midspin): chart contains a midspin tile");
        Flow fm;
        fm.attach(&map);
        fm.set_settings(fs_default);
        fm.begin();
        fm.tick(static_cast<double>(map.countdown_ns) * 1e-9, 2.0);
        GATE_CHECK(fm.state() == State::kPlayerControl, "flow(midspin): PlayerControl after countdown");
        bool clean = true;
        for (std::size_t i = 1; i < mid; ++i) {
            clean = clean && fm.press(static_cast<double>(map.tiles[i].t_ns) * 1e-9).counted;
        }
        GATE_CHECK(clean && fm.next_tile() == mid, "flow(midspin): walk up to the midspin tile");
        const auto pm = fm.press(static_cast<double>(map.tiles[mid].t_ns) * 1e-9);
        GATE_CHECK(pm.counted && pm.advanced, "flow(midspin): midspin tile is judged like a normal one");
        GATE_CHECK(fm.next_tile() == mid + 2, "flow(midspin): one press crosses midspin + the tile after it");
        GATE_CHECK(fm.stats().midspin == 1 && fm.stats().counts[4] == mid,
                   "flow(midspin): Midspin recorded, nine-grade histogram untouched");
        GATE_NEAR(fm.stats().percent_xacc(0), 1.0, 1e-12,
                  "flow(midspin): Midspin is not a player hit margin (XAcc denominator)");
        GATE_CHECK(fm.stats().all_pure_perfect(false), "flow(midspin): Midspin still counts as Perfect");
    }

    // 14. Hold：进砖记一次命中；release 早松即死，过窗后松手落下下一砖（scrPlayer.cs:558-641）
    {
        const std::string js = "{" + kSet + R"(
            "angleData": [0, 0, 0, 0, 0, 0],
            "actions": [{"floor": 2, "eventType": "Hold", "duration": 2, "distanceMultiplier": 100}],
            "decorations": []})";
        const fs::path p = tmp_dir / "flow_hold.adofai";
        GATE_CHECK(write_text_file(p, js), "write flow_hold chart");
        Chart hm;
        GATE_CHECK(load_or_build_chart(p.string(), hm), "load flow_hold chart");
        GATE_CHECK(hm.tiles[2].hold_length == 2, "flow(hold): Hold event lands on tiles[2]");
        const double t1 = static_cast<double>(hm.tiles[1].t_ns) * 1e-9;
        const double t2 = static_cast<double>(hm.tiles[2].t_ns) * 1e-9;
        const double dur = static_cast<double>(hm.tiles[3].t_ns - hm.tiles[2].t_ns) * 1e-9;
        GATE_CHECK(dur > 1.0, "flow(hold): hold traversal is stretched to (2·duration+1) beats");

        Flow fh;
        fh.attach(&hm);
        fh.set_settings(fs_default);
        fh.begin();
        fh.tick(static_cast<double>(hm.countdown_ns) * 1e-9, 2.0);
        GATE_CHECK(fh.press(t1).counted, "flow(hold): hit the tile before the hold");
        const auto ph = fh.press(t2);
        GATE_CHECK(ph.counted && fh.holding(), "flow(hold): landing on a Hold tile starts the hold");
        GATE_CHECK(fh.next_tile() == 3, "flow(hold): next target is the hold end");
        GATE_CHECK(!fh.press(t2 + 0.1).handled, "flow(hold): extra press during hold is swallowed (strictHolds)");
        const auto early = fh.release(t2 + dur * 0.3);
        GATE_CHECK(early.died && fh.state() == State::kFail, "flow(hold): releasing early kills (requireHolding)");
        GATE_CHECK(fh.stats().fail_miss == 1, "flow(hold): early release is booked as FailMiss");

        Flow fh2;
        fh2.attach(&hm);
        fh2.set_settings(fs_default);
        fh2.begin();
        fh2.tick(static_cast<double>(hm.countdown_ns) * 1e-9, 2.0);
        fh2.press(t1);
        GATE_CHECK(fh2.press(t2).counted && fh2.holding(), "flow(hold): second flow enters the hold");
        const auto late = fh2.release(t2 + dur * 0.995);
        GATE_CHECK(late.counted && late.advanced && fh2.next_tile() == 4,
                   "flow(hold): releasing after the counted boundary hits and lands the next tile");
        GATE_CHECK(!fh2.holding() && fh2.state() == State::kPlayerControl, "flow(hold): hold is closed");

        // 非严格 Hold（holdBehavior = NoHoldNeeded）：早松只是 CancelHold —— 退回这块砖 + LockInput 0.4 s
        ho::flow::Settings fs_lenient = fs_default;
        fs_lenient.require_holding = false;
        Flow fh3;
        fh3.attach(&hm);
        fh3.set_settings(fs_lenient);
        fh3.begin();
        fh3.tick(static_cast<double>(hm.countdown_ns) * 1e-9, 2.0);
        fh3.press(t1);
        fh3.press(t2);
        const auto cancel = fh3.release(t2 + dur * 0.3);
        GATE_CHECK(cancel.handled && fh3.state() == State::kPlayerControl && fh3.next_tile() == 2,
                   "flow(hold): non-strict early release cancels back to the hold tile");
        GATE_CHECK(!fh3.press(t2 + dur * 0.35).handled, "flow(hold): LockInput swallows presses for 0.4 s");
    }

    // 15. 漏砖（CheckPostHoldFail）：过砖角 > max(π, 2·minAngleMargin) ⇒ Die（scrPlayer.cs:466-488）
    {
        Flow fp;
        fp.attach(&chart);
        fp.set_settings(fs_default);
        fp.begin();
        fp.tick(static_cast<double>(chart.countdown_ns) * 1e-9, 2.0);
        const double t1 = static_cast<double>(chart.tiles[1].t_ns) * 1e-9;
        fp.tick(t1 + 0.49, 0.49);
        GATE_CHECK(fp.state() == State::kPlayerControl, "flow(pass): 490 ms late (< 1 beat) is still alive");
        fp.tick(t1 + 0.60, 0.11);
        GATE_CHECK(fp.state() == State::kFail && fp.stats().fail_miss == 1,
                   "flow(pass): passing a tile without pressing kills (FailMiss)");
        GATE_CHECK(fp.stats().deaths == 1 && fp.stats().failed_floors == chart.playable() - 1,
                   "flow(pass): death counted, remaining floors registered as FailedFloor");
    }

    // 16. 暂停吞输入：scrPlayer.cs:807-816 ValidInputWasTriggered 在 controller.paused 时返回 false
    {
        Flow fz;
        fz.attach(&chart);
        fz.set_settings(fs_default);
        fz.begin();
        fz.tick(static_cast<double>(chart.countdown_ns) * 1e-9, 2.0);
        const double t1 = static_cast<double>(chart.tiles[1].t_ns) * 1e-9;
        fz.set_paused(true);
        GATE_CHECK(!fz.press(t1).handled, "flow(paused): press while paused is ignored");
        fz.set_paused(false);
        GATE_CHECK(fz.press(t1).counted, "flow(paused): unpaused press counts again");
    }

    // 17. SetInputEvent(ignoreInput)：Down 事件吞掉这次击打（scrPlayer.cs:690-693）
    {
        const std::string js = "{" + kSet + R"(
            "angleData": [0, 0, 0, 0],
            "actions": [{"floor": 1, "eventType": "SetInputEvent", "target": "Any", "state": "Down",
                         "ignoreInput": true, "targetEventTag": "NONE", "angleOffset": 0, "eventTag": ""}],
            "decorations": []})";
        const fs::path p = tmp_dir / "flow_ignoreinput.adofai";
        GATE_CHECK(write_text_file(p, js), "write flow_ignoreinput chart");
        Chart im;
        GATE_CHECK(load_or_build_chart(p.string(), im), "load flow_ignoreinput chart");
        GATE_CHECK(im.input_events.size() == 1 && im.input_events[0].ignore_input == 1,
                   "flow(ignoreInput): ignoreInput parsed into InputEv");
        Flow fi;
        fi.attach(&im);
        fi.set_settings(fs_default);
        fi.begin();
        fi.tick(static_cast<double>(im.countdown_ns) * 1e-9, 2.0);
        const double t1 = static_cast<double>(im.tiles[1].t_ns) * 1e-9;
        const auto pi = fi.press(t1);
        GATE_CHECK(pi.handled && pi.ignored && !pi.advanced, "flow(ignoreInput): hit is swallowed, tile not advanced");
        GATE_CHECK(fi.next_tile() == 1 && fi.state() == State::kPlayerControl && fi.stats().total == 0,
                   "flow(ignoreInput): no margin, no damage, still PlayerControl");
    }

    // 18. 同帧第二下：第一下照常推进，第二下落在下一块砖上变 TooEarly
    //     6.662：同帧多键（keys_left > 0 的那一下 landing 之后，下一击走 multipress 通道）
    {
        Flow fs2;
        fs2.attach(&chart);
        fs2.set_settings(fs_default);
        fs2.begin();
        fs2.tick(static_cast<double>(chart.countdown_ns) * 1e-9, 2.0);
        const double t1 = static_cast<double>(chart.tiles[1].t_ns) * 1e-9;
        const auto p1 = fs2.press(t1, 1);
        const auto p2 = fs2.press(t1, 0);
        GATE_CHECK(p1.counted && p1.advanced, "flow(multi): first press of the frame counts");
        GATE_CHECK(!p2.counted && p2.margin == 0 && p2.tile == 2,
                   "flow(multi): second press of the same frame hits the next tile too early");
        // 这块砖的 GetAngleMoved = 180°（ADOFAI 每块砖至少绕半圈）⇒ flag6 成立，走 0.35 通道
        GATE_CHECK(p2.multipress, "flow(multi): 180° arc > 1.569 rad reaches the multipress flag6");
        GATE_CHECK(fs2.state() == State::kPlayerControl && fs2.stats().combo == 0,
                   "flow(multi): 0.35 + 0.5 damage, combo reset, still alive");
    }

    // 18b. multipress 重档：180° 砖（angleMoved = π > 1.569、tile_sec 0.5 s > 3.5·帧时且 > 0.04）
    //      ⇒ 同帧第二下额外吃 scrFailBar.Damage(multipress: true) = +0.35（scrPlanet.cs:836-846）
    {
        const std::string js = "{" + kSet + R"(
            "angleData": [0, 180, 0, 180, 0, 180, 0, 180, 0, 180],
            "actions": [], "decorations": []})";
        const fs::path p = tmp_dir / "flow_multipress.adofai";
        GATE_CHECK(write_text_file(p, js), "write flow_multipress chart");
        Chart mm;
        GATE_CHECK(load_or_build_chart(p.string(), mm), "load flow_multipress chart");
        Flow fmp;
        fmp.attach(&mm);
        fmp.set_settings(fs_default);
        fmp.begin();
        fmp.tick(static_cast<double>(mm.countdown_ns) * 1e-9, 2.0);
        const double t1 = static_cast<double>(mm.tiles[1].t_ns) * 1e-9;
        const double t2 = static_cast<double>(mm.tiles[2].t_ns) * 1e-9;
        const double t3 = static_cast<double>(mm.tiles[3].t_ns) * 1e-9;
        GATE_CHECK(mm.tiles[1].bpm > 0.0f, "flow(multipress): forward-spinning chart");
        // 走到第 3 块（这块砖自己的 entry/exit 差 180°，flag6 三条件全满足）
        GATE_CHECK(fmp.press(t1, 0).counted, "flow(multipress): clean hit on floor 1");
        GATE_CHECK(fmp.press(t2, 0).counted, "flow(multipress): clean hit on floor 2");
        const auto q1 = fmp.press(t3, 1);          // 同帧还有 1 个键
        GATE_CHECK(q1.counted && q1.advanced && q1.tile == 3 && !q1.multipress,
                   "flow(multipress): first press of the pair is a clean hit on the 180° floor");
        const auto q2 = fmp.press(t3, 0);          // 第二下 ⇒ IsMultipress 通道
        GATE_CHECK(q2.multipress, "flow(multipress): second same-frame press is flagged as multipress");
        GATE_CHECK(!q2.died && fmp.state() == State::kPlayerControl,
                   "flow(multipress): one 0.35 on the multipress bar is not lethal (bar counter is separate)");
        // scrFailBar 有两条独立计数（overload / multipressCounter），各自 > 1 才死：
        //   连着 3 块砖各多按一下 ⇒ 0.35×3 = 1.05 > 1
        const double t4 = static_cast<double>(mm.tiles[4].t_ns) * 1e-9;
        const double t5 = static_cast<double>(mm.tiles[5].t_ns) * 1e-9;
        GATE_CHECK(fmp.press(t4, 1).counted && fmp.press(t4, 0).multipress,
                   "flow(multipress): 2nd multipress floor adds another 0.35");
        GATE_CHECK(fmp.state() == State::kPlayerControl, "flow(multipress): 0.70 is still alive");
        GATE_CHECK(fmp.press(t5, 1).counted, "flow(multipress): clean hit on floor 5");
        const auto q6 = fmp.press(t5, 0);
        GATE_CHECK(q6.multipress && fmp.state() == State::kFail,
                   "flow(multipress): 0.35×3 > 1 kills through the multipress bar");
    }

    // 21. multipress 轻档：flag6 不成立时只累计 consecMultipressCounter、不吃 0.35
    //     （scrPlanet.cs:843 OnDamage(multipress:true, applyMultipressDamage:flag6) + scrPlayer.cs:294-297）；
    //     并且「本帧只按了 1 个主键」会把它清零（scrPlayer.cs:532-535，且在消费 keyTimes 之前）
    {
        const std::string js = std::string("{") + R"("settings": {"version": 13, "bpm": 2400, "pitch": 100, "countdownTicks": 4,
            "separateCountdownTime": true, "hitsound": "Kick", "hitsoundVolume": 100,
            "trackColor": "ffffff", "backgroundColor": "000000", "zoom": 100},)" + R"(
            "angleData": [0, 180, 0, 180, 0, 180, 0, 180, 0, 180],
            "actions": [], "decorations": []})";
        const fs::path p = tmp_dir / "flow_multipress_light.adofai";
        GATE_CHECK(write_text_file(p, js), "write flow_multipress_light chart");
        Chart ml;
        GATE_CHECK(load_or_build_chart(p.string(), ml), "load flow_multipress_light chart");
        Flow fl;
        fl.attach(&ml);
        fl.set_settings(fs_default);
        fl.begin();
        fl.tick(static_cast<double>(ml.countdown_ns) * 1e-9, 2.0);
        const double t1 = static_cast<double>(ml.tiles[1].t_ns) * 1e-9;
        const double t2 = static_cast<double>(ml.tiles[2].t_ns) * 1e-9;
        const double t3 = static_cast<double>(ml.tiles[3].t_ns) * 1e-9;
        // 首块砖在 angleData[0] = 0 时弧长为 0（GetMultipressPenalty 对它会返回 false），
        //   所以走到第 2 块再测：bpm 高 ⇒ 180° 砖只走几十毫秒，flag6 的「> 3.5 帧时」不成立 ⇒ 轻档
        GATE_CHECK(fl.press(t1, 0).counted, "flow(mp-light): clean hit on floor 1");
        fl.note_press_count(2);
        const auto p1 = fl.press(t2, 1);
        GATE_CHECK(p1.counted && p1.advanced && !p1.multipress,
                   "flow(mp-light): first press of the pair is a clean hit");
        const auto s2 = fl.press(t2, 0);
        std::printf("[GATE-DIAG] mp-light: t2=%.4f s2(mp=%d held=%d margin=%d dt=%.2fms tile=%zu) consec=%d state=%s\n",
                    t2, static_cast<int>(s2.multipress), static_cast<int>(s2.handled), s2.margin, s2.dt_ms,
                    s2.tile, fl.consec_multipress(), ho::flow::state_name(fl.state()));
        GATE_CHECK(s2.multipress, "flow(mp-light): second same-frame press enters the multipress path");
        GATE_CHECK(fl.consec_multipress() == 1,
                   "flow(mp-light): light tier bumps consecMultipressCounter instead of dealing 0.35");
        GATE_CHECK(fl.state() == State::kPlayerControl && !s2.died,
                   "flow(mp-light): light tier is not lethal (no multipress bar damage)");
        // 下一帧只有 1 个主键 ⇒ consec 清零（先报按键数，再逐下 press）
        fl.note_press_count(1);
        GATE_CHECK(fl.consec_multipress() == 0,
                   "flow(mp-light): a one-key frame resets consecMultipressCounter to 0");
        GATE_CHECK(fl.press(t3, 0).counted, "flow(mp-light): the single press still hits the next floor");
    }

    // 19. 键模型：任意键都是主键（RDInputType_Keyboard.cs:151-158 mainKeys = KeyCode 0..320），
    //     只有排除表里的键不算（:235-306 CountSpecialInput）；Space 只属 Confirm，不属 Action1
    {
        using ho::input::kAction1;
        using ho::input::kAction2;
        using ho::input::kAny;
        using ho::input::kConfirm;
        using ho::input::kLeft;
        const auto a1 = ho::input::targets_of('A');
        const auto a2 = ho::input::targets_of('Y');
        const auto sp = ho::input::targets_of(VK_SPACE);
        const auto rt = ho::input::targets_of(VK_RETURN);
        const auto lf = ho::input::targets_of(VK_LEFT);
        GATE_CHECK((a1 & ho::input::bit(kAction1)) && !(a1 & ho::input::bit(kAction2)),
                   "keymap: 'A' -> Action1 (Any is unconditional at dispatch, not a key bit)");
        GATE_CHECK((a2 & ho::input::bit(kAction2)) && !(a2 & ho::input::bit(kAction1)),
                   "keymap: 'Y' -> Action2 only");
        GATE_CHECK((sp & ho::input::bit(kConfirm)) && !(sp & ho::input::bit(kAction1)),
                   "keymap: Space -> Confirm only (not Action1)");
        GATE_CHECK((rt & ho::input::bit(kAction2)) && (rt & ho::input::bit(kConfirm)),
                   "keymap: Return belongs to both Action2 and Confirm");
        GATE_CHECK((lf & ho::input::bit(kLeft)) != 0 && (lf & ho::input::bit(kAction1)) == 0,
                   "keymap: Left arrow -> Left target only");
        GATE_CHECK(ho::input::is_main_key('A', false), "keymap: letters are main keys");
        GATE_CHECK(!ho::input::is_main_key(VK_ESCAPE, false) && !ho::input::is_main_key(VK_F1, false) &&
                       !ho::input::is_main_key(VK_TAB, false) && !ho::input::is_main_key(VK_LMENU, false),
                   "keymap: Escape / F1-F12 / Tab / Alt are excluded from main keys");
        GATE_CHECK(ho::input::is_main_key(VK_LSHIFT, false),
                   "keymap: Shift is NOT excluded (LeftKeys / RightKeys carry Shift)");
        GATE_CHECK(!ho::input::is_main_key('Q', true) && ho::input::is_main_key('Q', false),
                   "keymap: Q only stops being a main key while paused (pausedKeys)");
        GATE_CHECK(ho::input::is_main_key(VK_LEFT, false) && !ho::input::is_main_key(VK_LEFT, true),
                   "keymap: arrows are main keys during play, pausedKeys exclude them while paused");
    }

    // 20. SetInputEvent target 归属：同一砖上 Action1 与 Confirm 各一条 Down，
    //     'A' 只命中 Action1，Space 只命中 Confirm（scrPlayer.cs:647-675 + :690 ignoreInput）
    {
        const std::string js = "{" + kSet + R"(
            "angleData": [0, 0, 0, 0],
            "actions": [
              {"floor": 1, "eventType": "SetInputEvent", "target": "Action1", "state": "Down",
               "ignoreInput": true, "targetEventTag": "T1", "angleOffset": 0, "eventTag": ""},
              {"floor": 1, "eventType": "SetInputEvent", "target": "Confirm", "state": "Down",
               "ignoreInput": false, "targetEventTag": "T2", "angleOffset": 0, "eventTag": ""}],
            "decorations": []})";
        const fs::path p = tmp_dir / "flow_targets.adofai";
        GATE_CHECK(write_text_file(p, js), "write flow_targets chart");
        Chart tm;
        GATE_CHECK(load_or_build_chart(p.string(), tm), "load flow_targets chart");
        GATE_CHECK(tm.input_events.size() == 2, "flow(target): two SetInputEvent parsed");
        const double t1 = static_cast<double>(tm.tiles[1].t_ns) * 1e-9;

        Flow fa1;
        fa1.attach(&tm);
        fa1.set_settings(fs_default);
        fa1.begin();
        fa1.tick(static_cast<double>(tm.countdown_ns) * 1e-9, 2.0);
        const auto pa = fa1.press(t1, 0, 'A');
        GATE_CHECK((pa.targets & ho::input::bit(ho::input::kAction1)) != 0,
                   "flow(target): 'A' dispatches Action1");
        GATE_CHECK((pa.targets & ho::input::bit(ho::input::kConfirm)) == 0,
                   "flow(target): 'A' does not dispatch Confirm");
        GATE_CHECK(pa.ignored && !pa.advanced, "flow(target): Action1 ignoreInput swallows the hit");

        Flow fcf;
        fcf.attach(&tm);
        fcf.set_settings(fs_default);
        fcf.begin();
        fcf.tick(static_cast<double>(tm.countdown_ns) * 1e-9, 2.0);
        const auto pc = fcf.press(t1, 0, VK_SPACE);
        GATE_CHECK((pc.targets & ho::input::bit(ho::input::kConfirm)) != 0 &&
                       (pc.targets & ho::input::bit(ho::input::kAction1)) == 0,
                   "flow(target): Space dispatches Confirm only");
        GATE_CHECK(!pc.ignored && pc.counted && pc.advanced,
                   "flow(target): Confirm has ignoreInput = false -> the hit stands");
    }
}

static void test_track_fixes(const fs::path& tmp_dir) {
    // 0. 6.735 读谱层：Hide 状态延续 / SetFloorIcon(None) / SetParticle.emissionRate(Int) 不吃 targetMode
    {
        const std::string js = R"({
            "angleData": [0, 0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120, "countdownTicks": 4, "songPitch": 100},
            "actions": [
              {"floor": 1, "eventType": "Hide", "hideJudgment": true, "hideTileIcon": false},
              {"floor": 2, "eventType": "SetFloorIcon", "icon": "None"},
              {"floor": 3, "eventType": "Hide", "hideJudgment": false, "hideTileIcon": false},
              {"floor": 2, "eventType": "SetParticle", "tag": "pk", "emissionRate": 77, "duration": 0}
            ],
            "decorations": [
              {"floor": 0, "eventType": "AddParticle", "tag": "pk", "position": [0, 0]}
            ]})";
        const fs::path p = tmp_dir / "read_layer_parity.adofai";
        GATE_CHECK(write_text_file(p, js), "write read_layer_parity chart");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c) && c.tiles.size() == 6, "load read_layer_parity");

        // Hide.hideJudgment 是状态延续（scnGame.cs:598-631）：砖 1 打开、砖 3 关闭
        GATE_CHECK(c.hide_judge_state.size() == c.tiles.size(), "hide_judge_state sized like tiles");
        if (c.hide_judge_state.size() == c.tiles.size()) {
            GATE_CHECK(c.hide_judge_state[0] == 0 && c.hide_judge_state[1] == 1 && c.hide_judge_state[2] == 1 &&
                           c.hide_judge_state[3] == 0 && c.hide_judge_state[4] == 0,
                       "hideJudgment carries over and turns off at the next Hide");
        }

        // SetFloorIcon icon=None 要落成 FI_NONE（显式清空），不是 FI_OTHER 的灰点
        bool icon_none = false;
        for (const auto& it : c.floor_icons) {
            if (it.floor == 2 && it.icon == FI_NONE) icon_none = true;
        }
        GATE_CHECK(icon_none, "SetFloorIcon None lands as FI_NONE");

        // SetParticle.emissionRate 是 Int（ffxSetParticlePlus.cs:286）；targetMode 缺席 ⇒ 不补间播放模式
        const Decoration* pk = nullptr;
        for (const auto& dc : c.decorations) {
            if (dc.tag == "pk") pk = &dc;
        }
        GATE_CHECK(pk != nullptr, "SetParticle target decoration present");
        if (pk) {
            bool rate_ok = false;
            for (const auto& tw : pk->p_twens) {
                if (tw.field == PF_RATE && std::fabs(tw.to - 77.0f) < 0.51f) rate_ok = true;
            }
            GATE_CHECK(rate_ok, "SetParticle emissionRate=77 lands as PF_RATE");
            GATE_CHECK(pk->p_modes.empty(), "missing targetMode does not emit a mode change");
        }

        // 纯函数：四类 Hold 图标 / None / 两侧空格切分
        GATE_CHECK(parse_floor_icon("HoldArrowShort") == FI_HOLD_ARROW_SHORT &&
                       parse_floor_icon("HoldArrowLong") == FI_HOLD_ARROW_LONG &&
                       parse_floor_icon("HoldReleaseShort") == FI_HOLD_RELEASE_SHORT &&
                       parse_floor_icon("HoldReleaseLong") == FI_HOLD_RELEASE_LONG,
                   "CustomFloorIcon Hold* enums parsed");
        GATE_CHECK(parse_floor_icon("None") == FI_NONE && parse_floor_icon("NoSuchIcon") == FI_OTHER,
                   "CustomFloorIcon None vs unknown");
        GATE_CHECK(has_tag_token("a b", "b") && has_tag_token("b", "a b") && !has_tag_token("ab", "a"),
                   "has_tag_token splits both sides");
    }

    // 0b. 6.738 粒子烘焙真值锁定（给"SetParticle/EmitParticle 手动重放"改动铺网）：
    //   这两类事件在读谱时被烘进 Decoration::p_twens / p_modes / p_bursts，后面要按事件保留副本
    //   并接手动通道，所以先把"烘出来的表长什么样"钉死 —— 值一旦漂，这里立刻红。
    {
        const std::string js = R"({
            "angleData": [0, 0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120, "countdownTicks": 4, "songPitch": 100},
            "actions": [
              {"floor": 1, "eventType": "SetParticle", "tag": "pb", "eventTag": "pe1", "startColor": ["ffffffff", "ffffffff"],
               "emissionRate": 250, "particleLifetime": [1.5, 1.5], "duration": 1, "targetMode": "Start"},
              {"floor": 2, "eventType": "SetParticle", "tag": "pb", "eventTag": "pe1", "emissionRate": 400, "duration": 0},
              {"floor": 2, "eventType": "EmitParticle", "tag": "pb", "eventTag": "pe2", "count": 7}
            ],
            "decorations": [
              {"floor": 0, "eventType": "AddParticle", "tag": "pb", "position": [0, 0], "maxParticles": 100}
            ]})";
        const fs::path p = tmp_dir / "particle_bake.adofai";
        GATE_CHECK(write_text_file(p, js), "write particle_bake chart");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c) && c.tiles.size() == 6, "load particle_bake");
        const Decoration* pb = nullptr;
        for (const auto& dc : c.decorations) {
            if (dc.tag == "pb") pb = &dc;
        }
        GATE_CHECK(pb != nullptr, "particle_bake decoration present");
        if (pb) {
            // 两条 SetParticle 都命中这个 tag：mode 一条（floor 1 只有第一条带 targetMode）、
            //   补间按字段各一条（rate 250 / rate 400 / life 1.5）
            GATE_CHECK(pb->p_modes.size() == 1, "one mode change from targetMode:Start");
            GATE_CHECK(pb->p_twens.size() == 5, "five tweens (rate250 + rate400 + life + life_lo + life_hi)");
            int n_rate = 0;
            bool life_ok = false;
            for (const auto& tw : pb->p_twens) {
                if (tw.field == PF_RATE && std::fabs(tw.to - 250.0f) < 0.51f) ++n_rate;
                if (tw.field == PF_RATE && std::fabs(tw.to - 400.0f) < 0.51f) ++n_rate;
                if (tw.field == PF_LIFE) life_ok = true;
            }
            GATE_CHECK(n_rate == 2, "both emissionRate tweens present (250 and 400)");
            GATE_CHECK(life_ok, "life tween present");
            GATE_CHECK(pb->p_bursts.size() == 1 && pb->p_bursts[0].count == 7, "EmitParticle burst count=7");
            // 补间表必须按 t0 升序（手动通道要按时刻插入，顺序错了插值就错）
            bool sorted_ok = true;
            for (size_t i = 1; i < pb->p_twens.size(); ++i)
                if (pb->p_twens[i].t0 < pb->p_twens[i - 1].t0) sorted_ok = false;
            GATE_CHECK(sorted_ok, "p_twens sorted by t0");
            // 6.739：逐事件副本 + tag 重放（生产端和消费端一起钉）。
            //   断言点选在"副本条数 / 补间平移 / 模式带上 / 爆发带上 / 烘焙表没被改写"，
            //   都是这次改动会直接算错的地方；原版语义对不对仍然只能靠台账 + 目检。
            GATE_CHECK(c.particle_set_events.size() == 2, "two retained SetParticle events");
            GATE_CHECK(c.particle_emit_events.size() == 1, "one retained EmitParticle event");
            int n_pa = 0, n_pe = 0;
            for (const auto& ta : c.tagged_actions) {
                if (ta.kind == TFX_PTW) ++n_pa;
                if (ta.kind == TFX_PEMIT) ++n_pe;
            }
            GATE_CHECK(n_pa == 2 && n_pe == 1, "tagged actions carry TFX_PTW x2 + TFX_PEMIT x1");
            uint32_t pb_di = 0;
            for (uint32_t i = 0; i < c.decorations.size(); ++i) if (c.decorations[i].tag == "pb") pb_di = i;
            if (!c.particle_set_events.empty()) {
                VfxState st;
                const int64_t trig = c.tiles[3].t_ns;
                trigger_tag(c, "pe1", trig, st);
                const bool hit = !st.manual_ptwens.empty() && st.manual_ptwens[0].di == pb_di;
                GATE_CHECK(hit, "TFX_PTW lands a manual ptw on the particle decoration");
                if (hit) {
                    const double want = static_cast<double>(trig) / 1e9;
                    const auto& m = st.manual_ptwens[0].twens;
                    GATE_CHECK(!m.empty() && std::fabs(m[0].t0 - want) < 1e-6, "manual tween t0 shifted to trigger time");
                    GATE_CHECK(st.manual_ptwens[0].modes.size() == 1 && st.manual_ptwens[0].modes[0].mode == 0,
                               "manual mode carries targetMode:Start");
                }
                trigger_tag(c, "pe2", trig, st);
                GATE_CHECK(st.manual_pbursts.size() == 1 && st.manual_pbursts[0].count == 7, "TFX_PEMIT lands a manual burst");
                GATE_CHECK(pb->p_twens.size() == 5 && pb->p_bursts.size() == 1, "baked tables untouched by manual replay");
            }
        }
    }

    // 0c. 6.739 PlaySound 的 tag 重放（音频层运行期单发）：
    //   钉三件事 —— 事件表留了 event_tag、tagged_actions 的 src 指向**排序后**下标、trigger_tag 只
    //   往 manual_sounds 记账（音频线程的起 voice 在 audio.cpp，那条路径由 ScheduleDiag 与 dev_check 兜）。
    {
        const std::string js = R"({
            "angleData": [0, 0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120, "countdownTicks": 4, "songPitch": 100},
            "actions": [
              {"floor": 1, "eventType": "PlaySound", "hitsound": "Hat", "volume": 70, "eventTag": "ps_tag"},
              {"floor": 3, "eventType": "PlaySound", "hitsound": "Hat", "volume": 40, "eventTag": "ps_tag"}
            ],
            "decorations": []})";
        const fs::path p = tmp_dir / "play_sound_tag.adofai";
        GATE_CHECK(write_text_file(p, js), "write play_sound_tag chart");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c) && c.tiles.size() == 6, "load play_sound_tag");
        GATE_CHECK(c.play_sound_events.size() == 2, "two PlaySound events retained");
        bool ev_tag_ok = c.play_sound_events.size() == 2;
        for (const auto& pe : c.play_sound_events) if (pe.event_tag != "ps_tag") ev_tag_ok = false;
        GATE_CHECK(ev_tag_ok, "PlaySoundEv keeps event_tag");
        int n_snd = 0;
        bool src_ok = true;
        for (const auto& ta : c.tagged_actions) {
            if (ta.kind != TFX_SOUND || ta.tag != "ps_tag") continue;
            ++n_snd;
            if (ta.src < 0 || static_cast<size_t>(ta.src) >= c.play_sound_events.size()) src_ok = false;
        }
        GATE_CHECK(n_snd == 2 && src_ok, "TFX_SOUND src points into sorted play_sound_events");
        VfxState st;
        trigger_tag(c, "ps_tag", c.tiles[2].t_ns, st);
        GATE_CHECK(st.manual_sounds.size() == 2, "trigger_tag books both PlaySound replays");
        bool t0_ok = true;
        for (const auto& r : st.manual_sounds) if (r.t0_ns != c.tiles[2].t_ns) t0_ok = false;
        GATE_CHECK(t0_ok, "manual sound carries the trigger timestamp");
    }

    // 0d. 6.740 Checkpoint 的 tag 重放（唯一一条"原版重放有实质效果"的 plus 事件）：
    //   钉住 event_tag 落到 checkpoints、tagged_actions 有 TFX_CHECKPOINT、trigger 推进 checkpoint_advance。
    //   （SetHitsound / SetHoldsound 的 StartEffect 是空的，效果在 Decode 里，故不给它们开通道。）
    {
        const std::string js = R"({
            "angleData": [0, 0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120, "countdownTicks": 4, "songPitch": 100},
            "actions": [
              {"floor": 2, "eventType": "Checkpoint", "tileOffset": 0, "eventTag": "cp_tag"}
            ],
            "decorations": []})";
        const fs::path p = tmp_dir / "checkpoint_tag.adofai";
        GATE_CHECK(write_text_file(p, js), "write checkpoint_tag chart");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c) && c.tiles.size() == 6, "load checkpoint_tag");
        GATE_CHECK(c.checkpoints.size() == 1 && c.checkpoints[0].event_tag == "cp_tag",
                   "CheckpointEv keeps event_tag");
        int n_cp = 0;
        for (const auto& ta : c.tagged_actions) if (ta.kind == TFX_CHECKPOINT && ta.tag == "cp_tag") ++n_cp;
        GATE_CHECK(n_cp == 1, "tagged_actions carry TFX_CHECKPOINT");
        if (c.checkpoints.size() == 1) {
            VfxState st;
            trigger_tag(c, "cp_tag", c.tiles[2].t_ns, st);
            GATE_CHECK(st.checkpoint_advance == c.checkpoints[0].floor + c.checkpoints[0].tile_offset,
                       "TFX_CHECKPOINT advances checkpoint_advance");
        }
    }

    // 0e. 6.741 条件事件槽的"无"哨兵值（RDUtils.cs:25 noneTags）：
    //   六个判定槽遇到 NONE/无/無/AUCUN/ŽÁDNÝ/NICHTS 必须当作没填（回落到 hitTag/barelyTag/missTag），
    //   lossTag / oncpTag 不走这套归一，所以 "NONE" 在那两槽仍是有效 tag。
    {
        Chart c2;
        ConditionalEv ce{};
        ce.too_late = "NONE";
        ce.too_early = "无";
        ce.very_late = "NICHTS";
        ce.late = "late_tag";
        c2.cond_events.push_back(ce);
        VfxState st2;
        st2.cond_floor_active = 0;
        GATE_CHECK(cond_slot_tag(c2, 0, 8, st2) == nullptr, "NONE sentinel in tooLateTag treated as empty");
        GATE_CHECK(cond_slot_tag(c2, 0, 0, st2) == nullptr, "CJK 'wu' sentinel in tooEarlyTag treated as empty");
        GATE_CHECK(cond_slot_tag(c2, 0, 7, st2) == nullptr, "NICHTS sentinel in veryLateTag treated as empty");
        GATE_CHECK(cond_slot_tag(c2, 0, 6, st2) != nullptr, "real tag in latePerfectTag still resolves");
    }

    // 0f. 6.742 (floor, tag) 二分表 —— 被条件槽收编的效果靠它从时间轴摘掉（scnGame.cs:1795-1819）
    {
        Chart c3;
        c3.cond_owned = {{5, "a"}, {5, "b"}, {9, "c"}};
        GATE_CHECK(c3.cond_owns(5, "a"), "cond_owns hits first tag on floor 5");
        GATE_CHECK(c3.cond_owns(5, "b"), "cond_owns hits second tag on floor 5");
        GATE_CHECK(c3.cond_owns(9, "c"), "cond_owns hits tag on another floor");
        GATE_CHECK(!c3.cond_owns(5, "c"), "cond_owns rejects tag owned by another floor");
        GATE_CHECK(!c3.cond_owns(5, "z"), "cond_owns rejects unknown tag");
        GATE_CHECK(!c3.cond_owns(7, "a"), "cond_owns rejects unknown floor");
    }

    // 0g. 6.742 端到端：SetConditionalEvents 九槽引用的"同砖同 tag"事件不进时间轴
    //   （scnGame.cs:1790-1819 把它从 effects 摘掉）；没被引用的事件照常进表。
    {
        const std::string own_js = R"({
            "angleData": [0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120, "countdownTicks": 4, "songPitch": 100},
            "actions": [
              {"floor": 1, "eventType": "Flash", "duration": 1, "plane": "Background",
               "startColor": "ffffff", "startOpacity": 100, "endColor": "000000", "endOpacity": 0,
               "eventTag": "fs1"},
              {"floor": 1, "eventType": "SetFrameRate", "fps": 30, "eventTag": "fps1"},
              {"floor": 1, "eventType": "SetConditionalEvents", "perfectTag": "fs1", "earlyPerfectTag": "fps1"}
            ],
            "decorations": []})";
        const fs::path own_p = tmp_dir / "cond_own_yes.adofai";
        GATE_CHECK(write_text_file(own_p, own_js), "write cond_own_yes chart");
        Chart c_own;
        GATE_CHECK(load_or_build_chart(own_p.string(), c_own), "load cond_own_yes");
        GATE_CHECK(c_own.cond_owns(1, "fs1") && c_own.cond_owns(1, "fps1"),
                   "cond_owned records tags referenced by conditional slots");
        // Flash 走的是"表内保留 + 标 manual_only",消费端跳过;SetFrameRate 是解析期整条丢弃 —— 两种接法都钉死
        GATE_CHECK(c_own.flash_events.size() == 1 && c_own.flash_events[0].manual_only,
                   "Flash owned by a conditional slot is flagged off-timeline");
        GATE_CHECK(c_own.fps_events.empty(), "SetFrameRate owned by a conditional slot is off-timeline");

        const std::string free_js = R"({
            "angleData": [0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120, "countdownTicks": 4, "songPitch": 100},
            "actions": [
              {"floor": 1, "eventType": "Flash", "duration": 1, "plane": "Background",
               "startColor": "ffffff", "startOpacity": 100, "endColor": "000000", "endOpacity": 0,
               "eventTag": "fs1"},
              {"floor": 1, "eventType": "SetFrameRate", "fps": 30, "eventTag": "fps1"}
            ],
            "decorations": []})";
        const fs::path free_p = tmp_dir / "cond_own_no.adofai";
        GATE_CHECK(write_text_file(free_p, free_js), "write cond_own_no chart");
        Chart c_free;
        GATE_CHECK(load_or_build_chart(free_p.string(), c_free), "load cond_own_no");
        GATE_CHECK(!c_free.cond_owns(1, "fs1"), "no conditional slot -> tag stays free");
        GATE_CHECK(c_free.flash_events.size() == 1 && !c_free.flash_events[0].manual_only,
                   "Flash without conditional owner stays on timeline (unflagged)");
        GATE_CHECK(c_free.fps_events.size() == 1, "SetFrameRate without conditional owner stays on timeline");
    }
    // 0h. 6.744：收编判定的三个原版口径（scnGame.cs:1022/1060/1073 + LevelEvent.Decode 的 schema 默认）
    {
        // (a) 收编只看**事件起始砖**：Flash 在砖 1、被 RepeatEvents 摊到 2/3，
        //     SetConditionalEvents 在砖 1 → 原版 num=0 ApplyEvent 后 break，只剩起始砖 1 份 manual_only。
        const std::string a_js = R"({
            "angleData": [0, 0, 0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120},
            "actions": [
              {"floor": 1, "eventType": "Flash", "duration": 1, "plane": "Background",
               "startColor": "ffffff", "startOpacity": 100, "endColor": "000000", "endOpacity": 0,
               "eventTag": "o1"},
              {"floor": 1, "eventType": "RepeatEvents", "repeatType": "Floor", "floorCount": 2, "gapLength": 1,
               "executeOnCurrentFloor": true, "tag": "o1"},
              {"floor": 1, "eventType": "SetConditionalEvents", "perfectTag": "o1"}
            ],
            "decorations": []})";
        const fs::path ap = tmp_dir / "cond_origin_owned.adofai";
        GATE_CHECK(write_text_file(ap, a_js), "write cond_origin_owned chart");
        Chart ca;
        GATE_CHECK(load_or_build_chart(ap.string(), ca), "load cond_origin_owned");
        GATE_CHECK(ca.cond_owns(1, "o1") && !ca.cond_owns(2, "o1"), "cond_owned keyed by SetConditionalEvents floor");
        GATE_CHECK(ca.flash_events.size() == 1 && ca.flash_events[0].manual_only,
                   "origin-floor capture: captured event is not repeated across RepeatEvents copies");

        // (b) 对照：SetConditionalEvents 在砖 2（不是起始砖 1）→ 原版判定看 floor2=1，不收编 → 3 份都照播
        const std::string b_js = R"({
            "angleData": [0, 0, 0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120},
            "actions": [
              {"floor": 1, "eventType": "Flash", "duration": 1, "plane": "Background",
               "startColor": "ffffff", "startOpacity": 100, "endColor": "000000", "endOpacity": 0,
               "eventTag": "o2"},
              {"floor": 1, "eventType": "RepeatEvents", "repeatType": "Floor", "floorCount": 2, "gapLength": 1,
               "executeOnCurrentFloor": true, "tag": "o2"},
              {"floor": 2, "eventType": "SetConditionalEvents", "perfectTag": "o2"}
            ],
            "decorations": []})";
        const fs::path bp = tmp_dir / "cond_origin_free.adofai";
        GATE_CHECK(write_text_file(bp, b_js), "write cond_origin_free chart");
        Chart cb;
        GATE_CHECK(load_or_build_chart(bp.string(), cb), "load cond_origin_free");
        bool any_manual = false;
        for (const auto& f : cb.flash_events) any_manual = any_manual || f.manual_only;
        GATE_CHECK(cb.flash_events.size() == 3 && !any_manual,
                   "slot on a later floor does not capture the event whose origin floor is 1");

        // (c) 显式空串槽不是 none 哨兵（noneTags 不含 ""）→ 会收编 eventTag=="" 的带 schema 事件；
        //     ScaleRadius 在原版 schema 里没有 eventTag（GetString 返回 null）→ 永不收编。
        const std::string c_js = R"({
            "angleData": [0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120},
            "actions": [
              {"floor": 1, "eventType": "Flash", "duration": 1, "plane": "Background",
               "startColor": "ffffff", "startOpacity": 100, "endColor": "000000", "endOpacity": 0},
              {"floor": 1, "eventType": "ScaleRadius", "scale": 100, "eventTag": "sr1"},
              {"floor": 1, "eventType": "SetConditionalEvents", "perfectTag": ""}
            ],
            "decorations": []})";
        const fs::path cp = tmp_dir / "cond_empty_slot.adofai";
        GATE_CHECK(write_text_file(cp, c_js), "write cond_empty_slot chart");
        Chart cc;
        GATE_CHECK(load_or_build_chart(cp.string(), cc), "load cond_empty_slot");
        GATE_CHECK(cc.cond_owns(1, ""), "explicit empty slot is stored as an owned empty tag");
        GATE_CHECK(cc.flash_events.size() == 1 && cc.flash_events[0].manual_only,
                   "explicit empty slot captures tagless schema-event (eventTag default \"\")");
        GATE_CHECK(cc.scale_radius_events.size() == 1 && !cc.scale_radius_events[0].manual_only,
                   "ScaleRadius has no eventTag schema -> never captured by an empty slot");

        // (d) 缺键的槽 == schema 默认 "NONE"（不是 ""）→ 不误收编同砖无 tag 事件
        const std::string d_js = R"({
            "angleData": [0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120},
            "actions": [
              {"floor": 1, "eventType": "Flash", "duration": 1, "plane": "Background",
               "startColor": "ffffff", "startOpacity": 100, "endColor": "000000", "endOpacity": 0},
              {"floor": 1, "eventType": "SetConditionalEvents", "perfectTag": "other"}
            ],
            "decorations": []})";
        const fs::path dp = tmp_dir / "cond_none_default.adofai";
        GATE_CHECK(write_text_file(dp, d_js), "write cond_none_default chart");
        Chart cd;
        GATE_CHECK(load_or_build_chart(dp.string(), cd), "load cond_none_default");
        GATE_CHECK(cd.flash_events.size() == 1 && !cd.flash_events[0].manual_only,
                   "missing slot keys default to NONE, do not capture tagless events");

        // (e) 兜底前要先把 none 归一成 null（NullIfEmptyConditionalTag）：earlyPerfectTag="NONE" → 回落 hitTag
        const std::string e_js = R"({
            "angleData": [0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120},
            "actions": [
              {"floor": 1, "eventType": "SetConditionalEvents", "earlyPerfectTag": "NONE", "hitTag": "h1"}
            ],
            "decorations": []})";
        const fs::path ep = tmp_dir / "cond_none_fallback.adofai";
        GATE_CHECK(write_text_file(ep, e_js), "write cond_none_fallback chart");
        Chart ce;
        GATE_CHECK(load_or_build_chart(ep.string(), ce), "load cond_none_fallback");
        GATE_CHECK(!ce.cond_events.empty() && ce.cond_events[0].early == "h1",
                   "earlyPerfectTag=NONE falls back to hitTag after none normalization");
    }

    // 0i. 6.745：事件层四处原版口径补齐（RepeatEvents 字典 / hitbox 注册 / SetInputEvent 捕获 / StartEffectWithOffset）
    {
        // (a) RepeatEvents 字典（scnGame.cs:970-1085）：tag 缺键 schema 默认 ""，C# `"".Split(" ")` 得一个空 token，
        //     会命中同砖 eventTag 也为空的事件；repetitions 缺键默认 1（旧实现两项都不成立：不展开）。
        const std::string a_js = R"({
            "angleData": [0, 0, 0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120},
            "actions": [
              {"floor": 1, "eventType": "Flash", "duration": 1, "plane": "Background",
               "startColor": "ffffff", "startOpacity": 100, "endColor": "000000", "endOpacity": 0},
              {"floor": 1, "eventType": "RepeatEvents"}
            ],
            "decorations": []})";
        const fs::path ap = tmp_dir / "rep_empty_tag.adofai";
        GATE_CHECK(write_text_file(ap, a_js), "write rep_empty_tag chart");
        Chart ca;
        GATE_CHECK(load_or_build_chart(ap.string(), ca), "load rep_empty_tag");
        const int64_t beat120 = static_cast<int64_t>(ho::time::beat_ns(120.0, 1.0));
        GATE_CHECK(ca.flash_events.size() == 2,
                   "empty-tag RepeatEvents repeats same-floor tagless event (schema defaults: repetitions=1)");
        if (ca.flash_events.size() == 2) {
            GATE_CHECK(ca.flash_events[1].t_ns == ca.flash_events[0].t_ns + beat120,
                       "empty-tag Beat repeat puts the copy 1 interval (180 deg) later");
        }

        // (b) 字典取参：事件 eventTag 的 token 顺序找**第一个**命中的 key 即 break（一条事件最多展开一次）；
        //     同砖同 token 两条 RepeatEvents 后写覆盖先写（"a" 被 reps=2 那条覆盖；"b" 那条不生效）。
        const std::string b_js = R"({
            "angleData": [0, 0, 0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120},
            "actions": [
              {"floor": 1, "eventType": "Flash", "duration": 1, "plane": "Background",
               "startColor": "ffffff", "startOpacity": 100, "endColor": "000000", "endOpacity": 0,
               "eventTag": "a b"},
              {"floor": 1, "eventType": "RepeatEvents", "repeatType": "Beat", "repetitions": 1, "interval": 1, "tag": "a"},
              {"floor": 1, "eventType": "RepeatEvents", "repeatType": "Beat", "repetitions": 2, "interval": 1, "tag": "a"},
              {"floor": 1, "eventType": "RepeatEvents", "repeatType": "Beat", "repetitions": 1, "interval": 3, "tag": "b"}
            ],
            "decorations": []})";
        const fs::path bp = tmp_dir / "rep_dict_semantics.adofai";
        GATE_CHECK(write_text_file(bp, b_js), "write rep_dict_semantics chart");
        Chart cb;
        GATE_CHECK(load_or_build_chart(bp.string(), cb), "load rep_dict_semantics");
        GATE_CHECK(cb.flash_events.size() == 3,
                   "first-token-wins + later-same-token-overrides: exactly 2 copies (old code made 4)");
        if (cb.flash_events.size() == 3) {
            GATE_CHECK(cb.flash_events[1].t_ns == cb.flash_events[0].t_ns + beat120 &&
                       cb.flash_events[2].t_ns == cb.flash_events[0].t_ns + 2 * beat120,
                       "overridden 'a' repetition params (repetitions=2, interval=1) drive the copies");
        }

        // (c) hitboxEventTag 注册：原版 useHitbox = (hitbox != None)，Kill 与 Event 都注册（scrDecoration.cs:812-830）；
        //     hitboxEventTag 空串回落 "NO TAG"（:817-821）。
        const std::string c_js = R"({
            "angleData": [0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120},
            "actions": [
              {"floor": 1, "eventType": "ShakeScreen", "duration": 1, "eventTag": "hk1"},
              {"floor": 1, "eventType": "ShakeScreen", "duration": 1, "eventTag": "NO TAG"},
              {"floor": 1, "eventType": "ShakeScreen", "duration": 1, "eventTag": "NO"},
              {"floor": 2, "eventType": "ShakeScreen", "duration": 1, "eventTag": "hk2"}
            ],
            "decorations": [
              {"floor": 1, "tag": "d1", "decorationImage": "x.png", "hitbox": "Kill", "hitboxEventTag": "hk1"},
              {"floor": 1, "tag": "d2", "decorationImage": "x.png", "hitbox": "Event", "hitboxEventTag": ""}
            ]})";
        const fs::path cp = tmp_dir / "hitbox_register.adofai";
        GATE_CHECK(write_text_file(cp, c_js), "write hitbox_register chart");
        Chart cc;
        GATE_CHECK(load_or_build_chart(cp.string(), cc), "load hitbox_register");
        // runManually 的效果不进时间轴（chart_events.cpp 的 is_hitbox_manual 整条跳过）：
        //   砖 1 的 hk1（Kill 装饰，hitbox_type!=0 才注册 —— 旧实现只注册 Event 型）被摘掉。
        //   空 hitboxEventTag 回落注册的是整串 key "NO TAG"，而匹配侧是 eventTag 按单空格切出的 token 精确相等
        //   ⇒ "NO TAG" 这个 key 永远不可达：eventTag "NO TAG"（token 是 "NO"/"TAG"）和 "NO" 都留在时间轴上。
        GATE_CHECK(cc.shake_events.size() == 4 &&
                       cc.shake_events[0].manual_only &&
                       cc.shake_events[1].t_ns == cc.tiles[1].t_ns &&
                       cc.shake_events[2].t_ns == cc.tiles[1].t_ns &&
                       cc.shake_events[3].t_ns == cc.tiles[2].t_ns &&
                       !cc.shake_events[1].manual_only && !cc.shake_events[2].manual_only && !cc.shake_events[3].manual_only,
                   "Kill hitbox tag marks hk1 manual_only; \"NO TAG\" key is an unreachable whole-string (tokens NO / TAG / NO TAG stay)");

        // (d) SetInputEvent 捕获（ffxSetInputEventPlus.cs:26-39）：同砖 + eventTag token 含 targetEventTag 整串的事件
        //     不进时间轴（manual_only），按键只触发捕获集（不同砖的同 tag 事件不触发、也不摘除）。
        const std::string d_js = R"({
            "angleData": [0, 0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120},
            "actions": [
              {"floor": 1, "eventType": "SetInputEvent", "target": "Confirm", "state": "Down", "targetEventTag": "cap1"},
              {"floor": 1, "eventType": "ShakeScreen", "duration": 1, "eventTag": "cap1"},
              {"floor": 2, "eventType": "ShakeScreen", "duration": 1, "eventTag": "cap1"},
              {"floor": 2, "eventType": "ShakeScreen", "duration": 1, "eventTag": "cap1 other"}
            ],
            "decorations": []})";
        const fs::path dp = tmp_dir / "input_capture.adofai";
        GATE_CHECK(write_text_file(dp, d_js), "write input_capture chart");
        Chart cd;
        GATE_CHECK(load_or_build_chart(dp.string(), cd), "load input_capture");
        GATE_CHECK(cd.input_events.size() == 1 && cd.input_events[0].tag == "cap1" && cd.input_events[0].floor == 1,
                   "input_capture: SetInputEvent gate loaded (floor 1, targetEventTag cap1)");
        GATE_CHECK(cd.shake_events.size() == 3, "input_capture: 3 shakes loaded");
        if (cd.shake_events.size() == 3) {
            GATE_CHECK(cd.shake_events[0].manual_only,
                       "same-floor effect captured by SetInputEvent is off-timeline (manual_only)");
            GATE_CHECK(!cd.shake_events[1].manual_only, "tag on another floor is NOT captured");
            GATE_CHECK(!cd.shake_events[2].manual_only, "token match needs floor equality (cap1 other on floor 2 free)");
        }
        {
            VfxState st;
            trigger_input_event(cd, 0, 1000, st);
            GATE_CHECK(st.one_shots.size() == 1 && st.delayed.empty(),
                       "input dispatch fires only the same-floor captured shake (floor-2 same-tag not fired)");
        }

        // (d2) targetEventTag 整串比对（`text.Split(" ").Contains(tag)`）："x y" 不命中 eventTag "x"
        const std::string d2_js = R"({
            "angleData": [0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120},
            "actions": [
              {"floor": 1, "eventType": "SetInputEvent", "target": "Confirm", "state": "Down", "targetEventTag": "x y"},
              {"floor": 1, "eventType": "ShakeScreen", "duration": 1, "eventTag": "x"}
            ],
            "decorations": []})";
        const fs::path d2p = tmp_dir / "input_whole_tag.adofai";
        GATE_CHECK(write_text_file(d2p, d2_js), "write input_whole_tag chart");
        Chart cd2;
        GATE_CHECK(load_or_build_chart(d2p.string(), cd2), "load input_whole_tag");
        GATE_CHECK(cd2.shake_events.size() == 1 && !cd2.shake_events[0].manual_only,
                   "targetEventTag is compared whole (\"x y\" does not capture eventTag \"x\")");
        {
            VfxState st;
            trigger_input_event(cd2, 0, 1000, st);
            GATE_CHECK(st.one_shots.empty() && st.delayed.empty(), "whole-tag mismatch fires nothing");
        }

        // (e) StartEffectWithOffset（ffxPlusBase.cs:105-114）：tag 触发带角度偏移的效果延迟起跑。
        //     120 BPM、速度 1x：delay = (90/180) * beat = 250 ms；到点前 one_shots 为空，drain 后落 one_shots。
        const std::string e_js = R"({
            "angleData": [0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120},
            "actions": [
              {"floor": 1, "eventType": "ShakeScreen", "duration": 1, "angleOffset": 90, "eventTag": "dl1"},
              {"floor": 1, "eventType": "SetConditionalEvents", "perfectTag": "dl1"}
            ],
            "decorations": []})";
        const fs::path ep = tmp_dir / "trigger_delay.adofai";
        GATE_CHECK(write_text_file(ep, e_js), "write trigger_delay chart");
        Chart ce2;
        GATE_CHECK(load_or_build_chart(ep.string(), ce2), "load trigger_delay");
        {
            VfxState st;
            trigger_tag(ce2, "dl1", 1000, st);
            GATE_CHECK(st.one_shots.empty() && st.delayed.size() == 1 &&
                       st.delayed[0].t0_ns == 1000 + beat120 / 2,
                       "tag-triggered effect with 90deg offset is delayed by half a beat (StartEffectWithOffset)");
            drain_delayed(ce2, 1000 + beat120 / 2 - 1, st);
            GATE_CHECK(st.one_shots.empty() && st.delayed.size() == 1, "delayed trigger not fired before t0");
            drain_delayed(ce2, 1000 + beat120 / 2, st);
            GATE_CHECK(st.one_shots.size() == 1 && st.delayed.empty(), "delayed trigger fires at t0");
        }
        {
            // lossTag 走 lossEffect.StartEffect() 直呼（scrController.cs:645-648）→ 不延迟
            VfxState st;
            trigger_tags_now(ce2, "dl1", 2000, st);
            GATE_CHECK(st.one_shots.size() == 1 && st.delayed.empty(), "trigger_tags_now bypasses the delay");
        }
    }

    // 1. PositionTrack.relativeTo（6.720）：后向 ThisTile / Start / 前向 Start / justThisTile
    {
        const std::string js = R"({
            "angleData": [0, 0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120, "countdownTicks": 4, "songPitch": 100},
            "actions": [
              {"floor": 2, "eventType": "PositionTrack", "positionOffset": [0, 2], "relativeTo": [-2, "ThisTile"], "justThisTile": false},
              {"floor": 3, "eventType": "PositionTrack", "positionOffset": [1, 0], "relativeTo": [0, "Start"], "justThisTile": true},
              {"floor": 4, "eventType": "PositionTrack", "positionOffset": [0, -1], "relativeTo": [5, "Start"], "justThisTile": false}
            ],
            "decorations": []})";
        const fs::path p = tmp_dir / "track_pos_rel.adofai";
        GATE_CHECK(write_text_file(p, js), "write track_pos_rel chart");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c) && c.tiles.size() == 6, "load track_pos_rel");
        // tile 0:(0,0), tile 1:(1,0)
        // tile 2: ref=0 (0,0), base=(2,0), vec=(0,0) -> vec2 = (0,2)+(0,0)-(2,0) = (-2,2) -> pos=(0,2), vec=(-2,2)
        // tile 3: justThisTile, ref=0 (0,0), base=(3,0), vec=(-2,2) -> vec2 = (-2,2)+(1,0)+(0,0)-(1,2) = (-2,0) -> pos=(1,0), vec=(-2,2)
        // tile 4: ref=5 (forward base=(5,0)), base=(4,0), vec=(-2,2) -> vec2 = (-2,2)+(0,-1)+(5,0)-(2,2) = (1,-1) -> pos=(5,-1), vec=(1,-1)
        // tile 5: base=(5,0), vec=(1,-1) -> pos=(6,-1)
        GATE_CHECK(std::abs(c.tiles[2].x - 0.0) < 1e-6 && std::abs(c.tiles[2].y - 2.0) < 1e-6, "PositionTrack.relativeTo backward ThisTile");
        GATE_CHECK(std::abs(c.tiles[3].x - 1.0) < 1e-6 && std::abs(c.tiles[3].y - 0.0) < 1e-6, "PositionTrack.relativeTo justThisTile Start");
        GATE_CHECK(std::abs(c.tiles[4].x - 5.0) < 1e-6 && std::abs(c.tiles[4].y - (-1.0)) < 1e-6, "PositionTrack.relativeTo forward Start");
        GATE_CHECK(std::abs(c.tiles[5].x - 6.0) < 1e-6 && std::abs(c.tiles[5].y - (-1.0)) < 1e-6, "PositionTrack.relativeTo propagate after forward");
    }

    // 2. TileShape Short / Long / Custom（6.721）
    {
        auto load_shape = [&](const char* name, const std::string& extra) {
            const std::string js = std::string("{\"angleData\":[0,0],\"settings\":{\"version\":15,\"bpm\":120,\"tileShape\":\"") +
                                   name + "\"" + extra + "},\"actions\":[],\"decorations\":[]}";
            const fs::path p = tmp_dir / (std::string("shape_") + name + ".adofai");
            GATE_CHECK(write_text_file(p, js), "write shape chart");
            Chart c;
            GATE_CHECK(load_or_build_chart(p.string(), c), "load shape chart");
            return c.settings;
        };
        const auto s_short = load_shape("Short", "");
        const auto s_long = load_shape("Long", "");
        const auto s_custom = load_shape("Custom", ",\"customFloorDimensions\":[0.6,0.3]");
        GATE_CHECK(std::abs(s_short.base_floor_w - 0.50f) < 1e-5f && std::abs(s_short.base_floor_h - 0.413f) < 1e-5f && std::abs(s_short.tile_size - 1.0f) < 1e-5f,
                   "TileShape Short dims");
        GATE_CHECK(std::abs(s_long.base_floor_w - 0.75f) < 1e-5f && std::abs(s_long.base_floor_h - 0.4125f) < 1e-5f && std::abs(s_long.tile_size - 1.5f) < 1e-5f,
                   "TileShape Long dims");
        GATE_CHECK(std::abs(s_custom.base_floor_w - 0.60f) < 1e-5f && std::abs(s_custom.base_floor_h - 0.30f) < 1e-5f && std::abs(s_custom.tile_size - 1.20f) < 1e-5f,
                   "TileShape Custom dims");
    }

    // 3. FreeRoam 落 midspin 砖的 dt_ns 与 countdownTicks（6.716）
    {
        const std::string js = R"({
            "angleData": [0, 999, 0],
            "settings": {"version": 15, "bpm": 120, "countdownTicks": 4},
            "actions": [
              {"floor": 1, "eventType": "Pause", "duration": 0, "countdownTicks": 3},
              {"floor": 1, "eventType": "FreeRoam", "duration": 4, "countdownTicks": 0}
            ],
            "decorations": []})";
        const fs::path p = tmp_dir / "freeroam_mid.adofai";
        GATE_CHECK(write_text_file(p, js), "write freeroam_mid chart");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c) && c.tiles.size() == 4, "load freeroam_mid");
        // bpm=120 -> 0.5s/beat -> 4 beats = 2.0s = 2_000_000_000 ns
        GATE_CHECK(c.tiles[2].dt_ns == 2000000000LL, "FreeRoam on midspin accumulates extraBeats into next tile dt_ns");
        GATE_CHECK(c.tiles[1].pause_ticks == 0, "FreeRoam overwrites pause_ticks=0");
    }

    // 4. ColorTrack start_of_change 仅 has_type 时更新（6.724）
    {
        const std::string js = R"({
            "angleData": [0, 0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120},
            "actions": [
              {"floor": 1, "eventType": "ChangeTrack", "trackColorType": "Stripes", "trackColor": "ff0000", "secondaryTrackColor": "00ff00"},
              {"floor": 3, "eventType": "ChangeTrack", "trackColor": "0000ff"}
            ],
            "decorations": []})";
        const fs::path p = tmp_dir / "ct_soc.adofai";
        GATE_CHECK(write_text_file(p, js), "write ct_soc chart");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c) && c.color_segs.size() >= 2, "load ct_soc");
        GATE_CHECK(c.color_segs[0].start_of_change == 1 && c.color_segs[1].start_of_change == 1,
                   "ColorTrack start_of_change preserved when trackColorType omitted");
    }

    // 5. RecolorTrack 跨 ChangeTrack 回落 + gapLength + 独立 trackTextureScale（6.715 / 6.717）
    {
        const std::string js = R"({
            "angleData": [0, 0, 0, 0, 0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120},
            "actions": [
              {"floor": 0, "eventType": "ChangeTrack", "trackColorType": "Glow", "trackColor": "ff0000", "secondaryTrackColor": "112233"},
              {"floor": 4, "eventType": "ChangeTrack", "trackColorType": "Glow", "trackColor": "ff0000", "secondaryTrackColor": "445566"},
              {"floor": 1, "eventType": "RecolorTrack", "startTile": [0, "Start"], "endTile": [7, "Start"],
               "trackColorType": "Glow", "trackColor": "ffffff", "gapLength": 1},
              {"floor": 2, "eventType": "RecolorTrack", "startTile": [2, "Start"], "endTile": [2, "Start"],
               "trackTextureScale": 2.5}
            ],
            "decorations": []})";
        const fs::path p = tmp_dir / "rc_cross_seg.adofai";
        GATE_CHECK(write_text_file(p, js), "write rc_cross_seg chart");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c), "load rc_cross_seg");
        uint32_t c2_f0 = 0, c2_f4 = 0;
        bool has_f1 = false;
        for (const auto& ev : c.recolor_track_events) {
            if (ev.start_floor == 0 && ev.end_floor == 0 && ev.type == 2) c2_f0 = ev.color2;
            if (ev.start_floor == 4 && ev.end_floor == 4 && ev.type == 2) c2_f4 = ev.color2;
            if (ev.start_floor == 1 && ev.end_floor == 1 && ev.type == 2) has_f1 = true;
        }
        GATE_CHECK(c2_f0 == 0xFF332211u && c2_f4 == 0xFF665544u && !has_f1,
                   "RecolorTrack across ChangeTrack inherits per-tile secondaryTrackColor with gapLength");

        VfxState vfx;
        eval_vfx(c, c.tiles[2].t_ns + 1000LL, 0, 8, 0.0, 0.0, 16.0, 9.0, vfx);
        double vx = 0.0, vy = 0.0; float vsc = 1.0f, vop = 1.0f;
        uint32_t vcol = 0; uint8_t vsty = 0;
        int32_t tid = 0; float tscale = 0.0f;
        apply_tile_vfx(vfx, 2, vx, vy, vsc, vop, vcol, vsty, nullptr, nullptr, nullptr, nullptr,
                       c.tiles[2].t_ns + 1000LL, nullptr, nullptr, &tid, &tscale);
        GATE_CHECK(tid == 0 && std::abs(tscale - 2.5f) < 1e-4f,
                   "RecolorTrack trackTextureScale-only updates scale without clearing tex_index");
    }

    // 6. RepeatEvents Floor executeOnCurrentFloor 默认 false / 显式 true + Beat >4096（6.723）
    {
        const std::string js = R"({
            "angleData": [0, 0, 0, 0, 0],
            "settings": {"version": 15, "bpm": 120},
            "actions": [
              {"floor": 1, "eventType": "MoveCamera", "position": [1, 0], "duration": 0, "angleOffset": 0, "eventTag": "rf_def"},
              {"floor": 1, "eventType": "RepeatEvents", "repeatType": "Floor", "floorCount": 2, "gapLength": 1, "tag": "rf_def"},
              {"floor": 1, "eventType": "MoveCamera", "position": [2, 0], "duration": 0, "angleOffset": 0, "eventTag": "rf_cur"},
              {"floor": 1, "eventType": "RepeatEvents", "repeatType": "Floor", "floorCount": 2, "gapLength": 1, "executeOnCurrentFloor": true, "tag": "rf_cur"},
              {"floor": 1, "eventType": "MoveCamera", "position": [3, 0], "duration": 0, "angleOffset": 0, "eventTag": "rb_big"},
              {"floor": 1, "eventType": "RepeatEvents", "repeatType": "Beat", "repetitions": 5000, "interval": 1, "tag": "rb_big"}
            ],
            "decorations": []})";
        const fs::path p = tmp_dir / "rep_fixes.adofai";
        GATE_CHECK(write_text_file(p, js), "write rep_fixes chart");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c), "load rep_fixes");
        int cnt_def_fl1 = 0, cnt_cur_fl2 = 0, cnt_big = 0;
        for (const auto& ce : c.camera_events) {
            if (std::abs(ce.pos_x - 1.0) < 1e-4 && ce.floor == 1) ++cnt_def_fl1;
            if (std::abs(ce.pos_x - 2.0) < 1e-4 && ce.floor == 2) ++cnt_cur_fl2;
            if (std::abs(ce.pos_x - 3.0) < 1e-4) ++cnt_big;
        }
        GATE_CHECK(cnt_def_fl1 == 3 && cnt_cur_fl2 == 1,
                   "RepeatEvents Floor defaults executeOnCurrentFloor=false (keeps floor, offsets beat)");
        GATE_CHECK(cnt_big == 5001, "RepeatEvents Beat repetitions=5000 not capped at 4096");
    }

    // 7. 轨道事件完整 disabled 表（disabled 在被禁用键之前出现仍须生效，6.726）
    {
        const std::string js = R"({
            "angleData": [0, 0, 0],
            "settings": {"version": 15, "bpm": 120},
            "actions": [
              {"floor": 1, "eventType": "PositionTrack",
               "disabled": {"positionOffset": true, "scale": true},
               "positionOffset": [5, 5], "scale": 200},
              {"floor": 1, "eventType": "MoveTrack", "startTile": [2, "Start"], "endTile": [2, "Start"],
               "disabled": {"positionOffset": true, "rotationOffset": true},
               "positionOffset": [3, 4], "rotationOffset": 45},
              {"floor": 1, "eventType": "RecolorTrack", "startTile": [2, "Start"], "endTile": [2, "Start"],
               "disabled": {"trackColor": true},
               "trackColor": "123456"}
            ],
            "decorations": []})";
        const fs::path p = tmp_dir / "track_disabled.adofai";
        GATE_CHECK(write_text_file(p, js), "write track_disabled chart");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c) && c.tiles.size() == 4, "load track_disabled");
        GATE_CHECK(std::abs(c.tiles[1].x - 1.0) < 1e-6 && std::abs(c.tiles[1].y) < 1e-6 &&
                       std::abs(c.tiles[1].scale - 1.0f) < 1e-5f,
                   "PositionTrack disabled positionOffset/scale ignored regardless of key order");
        GATE_CHECK(c.move_track_events.size() == 1 && !c.move_track_events[0].has_dx &&
                       !c.move_track_events[0].has_dy && !c.move_track_events[0].has_rot,
                   "MoveTrack disabled positionOffset/rotationOffset ignored");
        GATE_CHECK(c.recolor_track_events.empty(), "RecolorTrack disabled trackColor ignored");
    }

    // 8. RecolorTrack 重叠补间 Kill(complete:true)（6.727）
    {
        const std::string js = R"({
            "angleData": [0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
            "settings": {"version": 19, "bpm": 120, "countdownTicks": 4,
                         "trackColor": "ffffff", "trackGlowIntensity": 100},
            "actions": [
              {"floor": 2, "eventType": "RecolorTrack", "startTile": [2, "Start"], "endTile": [6, "Start"],
               "duration": 4, "trackColor": "0000ff", "trackColorType": "Single", "trackGlowIntensity": 0, "ease": "Linear"},
              {"floor": 4, "eventType": "RecolorTrack", "startTile": [2, "Start"], "endTile": [6, "Start"],
               "duration": 4, "trackColor": "ff0000", "trackColorType": "Single", "trackGlowIntensity": 50, "ease": "Linear"},
              {"floor": 2, "eventType": "RecolorTrack", "startTile": [7, "Start"], "endTile": [9, "Start"],
               "duration": 4, "trackColor": "0000ff", "trackColorType": "Single", "ease": "Linear"},
              {"floor": 4, "eventType": "RecolorTrack", "startTile": [7, "Start"], "endTile": [9, "Start"],
               "duration": 4, "trackColor": "00ff00", "secondaryTrackColor": "ff0000", "trackColorType": "Stripes", "ease": "Linear"}
            ],
            "decorations": []})";
        const fs::path p = tmp_dir / "rec_kill_complete.adofai";
        GATE_CHECK(write_text_file(p, js), "write rec_kill_complete chart");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c) && c.tiles.size() == 11, "load rec_kill_complete");
        VfxState vfx;
        const int64_t t4 = 4000000000LL;   // 4.00 s: A at u=0.75, B at u=0.25
        eval_vfx(c, t4, 0, c.tiles.size(), 0.0, 0.0, 16.0, 9.0, vfx);
        auto eval_fl = [&](int32_t fl, float& glow_out) {
            double x = c.tiles[fl].x, y = c.tiles[fl].y;
            float sc = c.tiles[fl].scale, op = c.tiles[fl].opacity;
            uint32_t col = c.tiles[fl].track_color;
            uint8_t sty = c.tiles[fl].track_style;
            apply_tile_vfx(vfx, fl, x, y, sc, op, col, sty, &glow_out, nullptr, nullptr, nullptr, t4);
            return col;
        };
        float g3 = 1.0f, g7 = 1.0f, g8 = 1.0f;
        const uint32_t c3 = eval_fl(3, g3);
        const uint32_t c7 = eval_fl(7, g7);
        const uint32_t c8 = eval_fl(8, g8);
        auto ch = [](uint32_t col, int shift) { return static_cast<int>((col >> shift) & 0xFFu); };
        // ABGR: R=shift 0, G=shift 8, B=shift 16
        GATE_CHECK(ch(c3, 0) >= 63 && ch(c3, 0) <= 65 && ch(c3, 8) == 0 && ch(c3, 16) >= 190 && ch(c3, 16) <= 192,
                   "RecolorTrack Kill(complete:true) Single->Single clears green residual");
        GATE_CHECK(std::abs(g3 - 0.125f) < 1e-4f, "RecolorTrack Kill(complete:true) Glow completes prior tween");
        GATE_CHECK(ch(c7, 0) == 0 && ch(c7, 8) >= 63 && ch(c7, 8) <= 65 && ch(c7, 16) >= 190 && ch(c7, 16) <= 192,
                   "RecolorTrack Kill(complete:true) Single->Stripes even tile");
        GATE_CHECK(ch(c8, 0) >= 63 && ch(c8, 0) <= 65 && ch(c8, 8) == 0 && ch(c8, 16) >= 190 && ch(c8, 16) <= 192,
                   "RecolorTrack Kill(complete:true) Single->Stripes odd tile");
    }
}

static void test_time_alignment_and_dsp(const fs::path& tmp_dir) {
    using ho::time::DspClockTracker;

    // 1. DspClockTracker：稳态 0 ms 偏差（无 +buf_frames 超前）
    {
        DspClockTracker trk(48000);
        DspClockTracker::Snapshot snap{};
        const int64_t buf_f = 960; // 20 ms
        int64_t play_f = 0;
        // 预填两块 480 帧
        trk.on_audio_block_begin(play_f, 480, true);
        trk.on_audio_block_end(480);
        play_f += 480;
        trk.on_audio_block_begin(play_f, 480, false);
        trk.on_audio_block_end(480);
        play_f += 480;
        // 稳态：每 10 ms 写 480 帧，设备已播 dev_f = cum_written - buf_frames
        for (int step = 0; step < 5; ++step) {
            const uint64_t dev_f = static_cast<uint64_t>(trk.cum_written - buf_f);
            const int64_t wall = 1000000000LL + step * 10000000LL;
            GATE_CHECK(trk.on_device_sample(dev_f, 48000ULL, wall, 0, snap), "dsp steady sample accepted");
            const int64_t expect_ns = DspClockTracker::frame_to_ns(play_f - buf_f, 48000);
            GATE_CHECK(std::llabs(snap.base_ns - expect_ns) <= 1000LL, "dsp steady zero +1 buffer lead");
            trk.on_audio_block_begin(play_f, 480, false);
            trk.on_audio_block_end(480);
            play_f += 480;
        }
    }

    // 2. DspClockTracker：10 ms 阶梯 pos + 2 ms 轮询 + 1000 FPS (1 ms) 采样连续性，零顿挫
    {
        DspClockTracker trk(48000);
        DspClockTracker::Snapshot snap{};
        int64_t play_f = 0;
        trk.on_audio_block_begin(play_f, 960, true);
        trk.on_audio_block_end(960);
        play_f += 960;
        uint64_t dev_pos = 0;
        int64_t prev_ns = -1;
        for (int ms = 0; ms < 100; ++ms) {
            const int64_t wall_ns = 1000000000LL + static_cast<int64_t>(ms) * 1000000LL;
            if (ms % 10 == 0) {
                dev_pos = static_cast<uint64_t>((ms / 10) * 480);
                if (ms > 0) {
                    trk.on_audio_block_begin(play_f, 480, false);
                    trk.on_audio_block_end(480);
                    play_f += 480;
                }
            }
            if (ms % 2 == 0) {
                DspClockTracker::Snapshot next_snap{};
                if (trk.on_device_sample(dev_pos, 48000ULL, wall_ns, 0, next_snap)) {
                    snap = next_snap;
                }
            }
            const int64_t t_ns = DspClockTracker::extrapolate(snap, wall_ns, false, 0);
            if (prev_ns >= 0) {
                const int64_t dt = t_ns - prev_ns;
                GATE_CHECK(dt >= 900000LL && dt <= 1100000LL, "dsp 1000fps dt in [0.9ms, 1.1ms] (zero stutter)");
            }
            prev_ns = t_ns;
        }
    }

    // 3. DspClockTracker：QPC 迟到轮询补偿
    {
        DspClockTracker trk(48000);
        DspClockTracker::Snapshot snap{};
        trk.on_audio_block_begin(0, 960, true);
        trk.on_audio_block_end(960);
        // 设备在 10.0 ms 步进到 480 帧，音频线程 11.8 ms 才采到 (age=1.8ms)
        GATE_CHECK(trk.on_device_sample(480ULL, 48000ULL, 11800000LL, 1800000LL, snap), "dsp qpc sample");
        const int64_t t_at_11_9 = DspClockTracker::extrapolate(snap, 11900000LL, false, 0);
        GATE_CHECK(std::llabs(t_at_11_9 - 11900000LL) <= 5000LL, "dsp qpc age compensation eliminates polling lag");
    }

    // 4. DspClockTracker：暂停写静音 50 ms 严格冻结，恢复后排空预填静音再平滑前进
    {
        DspClockTracker trk(48000);
        DspClockTracker::Snapshot snap{};
        trk.on_audio_block_begin(0, 960, true);
        trk.on_audio_block_end(960);
        GATE_CHECK(trk.on_device_sample(480ULL, 48000ULL, 10000000LL, 0, snap), "dsp before pause");
        const int64_t frozen_f = 480;
        // 暂停写入 5 * 480 静音帧
        for (int k = 0; k < 5; ++k) {
            trk.on_silence_written(480, frozen_f);
            GATE_CHECK(trk.on_device_sample(480ULL + static_cast<uint64_t>(k * 480), 48000ULL,
                                            20000000LL + k * 10000000LL, 0, snap), "dsp paused sample");
            GATE_CHECK(!snap.extrap_ok && snap.base_ns == DspClockTracker::frame_to_ns(frozen_f, 48000),
                       "dsp strictly frozen during pause");
        }
        // 恢复：cum_written = 960 + 2400 = 3360
        trk.on_audio_block_begin(frozen_f, 480, true);
        trk.on_audio_block_end(480);
        // 设备还在排空静音 (dev_f = 2880 < 3360) -> 保持冻结在 frozen_f
        GATE_CHECK(trk.on_device_sample(2880ULL, 48000ULL, 70000000LL, 0, snap), "dsp draining prefill silence");
        GATE_CHECK(!snap.extrap_ok && snap.base_ns == DspClockTracker::frame_to_ns(frozen_f, 48000),
                   "dsp waits for prefill silence drain before advancing");
        // 进入播放段 (dev_f = 3360 + 240 = 3600 -> frozen_f + 240 = 720)
        GATE_CHECK(trk.on_device_sample(3600ULL, 48000ULL, 75000000LL, 0, snap), "dsp resumes smoothly");
        GATE_CHECK(snap.extrap_ok && snap.base_ns == DspClockTracker::frame_to_ns(720, 48000),
                   "dsp resumes at exact engine frame");
    }

    // 5. DspClockTracker：负帧前奏 (-2.0s = -96000 帧) 平滑推进至 +1.0s
    {
        DspClockTracker trk(48000);
        DspClockTracker::Snapshot snap{};
        const int64_t start_f = -96000;
        trk.reset(start_f);
        trk.on_audio_block_begin(start_f, 144000, true);
        trk.on_audio_block_end(144000);
        GATE_CHECK(trk.on_device_sample(48000ULL, 48000ULL, 1000000000LL, 0, snap), "dsp negative intro sample");
        GATE_CHECK(snap.base_ns == -1000000000LL, "dsp negative intro at -1.0s");
        GATE_CHECK(trk.on_device_sample(144000ULL, 48000ULL, 3000000000LL, 0, snap), "dsp crossed zero to +1.0s");
        GATE_CHECK(snap.base_ns == 1000000000LL, "dsp negative intro reaches +1.0s");
    }

    // 6. SpeedTrial 缩放全谱时间轴与 track_anim_dur
    {
        const std::string js = R"({
            "angleData": [0, 0, 0],
            "settings": { "version": 15, "bpm": 120, "pitch": 100, "countdownTicks": 4,
                          "separateCountdownTime": true, "trackColorAnimDuration": 3.0 },
            "actions": [], "decorations": []
        })";
        const fs::path p = tmp_dir / "speedtrial_gate.adofai";
        GATE_CHECK(write_text_file(p, js), "write speedtrial chart");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c, 1.5), "load speedtrial=1.5 chart");
        GATE_NEAR(c.settings.song_pitch, 1.5f, 1e-5, "SpeedTrial 1.5 multiplies song_pitch");
        GATE_NEAR(c.settings.speed_trial, 1.5f, 1e-5, "SpeedTrial stored in settings");
        GATE_CHECK(std::llabs(c.countdown_ns - 1333333333LL) <= 5000LL, "SpeedTrial 1.5 scales countdown_ns by 1/1.5");
        GATE_CHECK(std::llabs(c.tiles[2].dt_ns - 333333333LL) <= 5000LL, "SpeedTrial 1.5 scales tile dt_ns by 1/1.5");
        GATE_NEAR(c.settings.track_anim_dur, 2.0, 1e-4, "SpeedTrial 1.5 divides track_anim_dur");
    }

    // 7. Flow pitch=2.0：FailBar 衰减 2x / CancelHold LockInput 0.20s / multipress 按 bpm*pitch
    {
        const std::string js = R"({
            "angleData": [0, 180, 0, 180, 0],
            "settings": { "version": 13, "bpm": 120, "pitch": 200, "countdownTicks": 4, "separateCountdownTime": true },
            "actions": [ {"floor": 2, "eventType": "Hold", "duration": 2, "distanceMultiplier": 100} ],
            "decorations": []
        })";
        const fs::path p = tmp_dir / "flow_pitch2.adofai";
        GATE_CHECK(write_text_file(p, js), "write flow_pitch2 chart");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c), "load flow_pitch2 chart");

        // 7a. FailBar 衰减：pitch=2.0 下 0.5/次 + 0.4/拍，0.25s = 1 拍 -> 衰减 0.4，再按两次 0.5 -> 1.1 > 1 死；
        //     0.5s = 2 拍 -> 衰减 0.8（清零），再按两次 0.5 -> 1.0 <= 1 不死！
        ho::flow::Settings fs_p2;
        fs_p2.pitch = 2.0;
        fs_p2.require_holding = false;
        ho::flow::Flow ff;
        ff.attach(&c);
        ff.set_settings(fs_p2);
        ff.begin();
        ff.tick(static_cast<double>(c.countdown_ns) * 1e-9, 1.0);
        const double t1 = static_cast<double>(c.tiles[1].t_ns) * 1e-9;
        GATE_CHECK(!ff.press(t1 - 0.15).died, "flow(p=2): 1st too-early bar=0.5");
        ff.tick(t1 - 0.15, 0.5); // 2 beats @ pitch=2 (0.25s/beat) -> 0.5 - 0.8 = 0
        GATE_CHECK(!ff.press(t1 - 0.10).died, "flow(p=2): after 0.5s (2 beats) bar decayed, 0.5 alive");
        GATE_CHECK(!ff.press(t1 - 0.09).died, "flow(p=2): 1.0 <= 1.0 alive (proves 2x decay)");

        // 7b. CancelHold LockInput: 0.4 / 2.0 = 0.20s（0.15s 仍锁定，0.25s 解锁）
        const std::string js_hold = R"({
            "angleData": [0, 0, 0, 0],
            "settings": { "version": 13, "bpm": 60, "pitch": 200, "countdownTicks": 4, "separateCountdownTime": true },
            "actions": [ {"floor": 2, "eventType": "Hold", "duration": 2, "distanceMultiplier": 100} ],
            "decorations": []
        })";
        const fs::path p_hold = tmp_dir / "flow_pitch2_hold.adofai";
        GATE_CHECK(write_text_file(p_hold, js_hold), "write flow_pitch2_hold chart");
        Chart ch_hold;
        GATE_CHECK(load_or_build_chart(p_hold.string(), ch_hold), "load flow_pitch2_hold chart");
        ho::flow::Flow fh;
        fh.attach(&ch_hold);
        fh.set_settings(fs_p2);
        fh.begin();
        fh.tick(static_cast<double>(ch_hold.countdown_ns) * 1e-9, 1.0);
        const double ht1 = static_cast<double>(ch_hold.tiles[1].t_ns) * 1e-9;
        const double ht2 = static_cast<double>(ch_hold.tiles[2].t_ns) * 1e-9;
        GATE_CHECK(fh.press(ht1).counted, "flow(p=2 hold): hit tile 1");
        GATE_CHECK(fh.press(ht2).counted && fh.holding(), "flow(p=2 hold): enter hold");
        GATE_CHECK(fh.release(ht2 + 0.05).handled, "flow(p=2 hold): cancel hold");
        fh.tick(ht2 + 0.05 + 0.15, 0.15);
        GATE_CHECK(!fh.press(ht2 + 0.05 + 0.15).handled, "flow(p=2 hold): still locked at 0.15s (< 0.20s)");
        fh.tick(ht2 + 0.05 + 0.25, 0.10);
        GATE_CHECK(fh.press(ht2).handled, "flow(p=2 hold): unlocked at 0.25s (> 0.20s, not 0.10s)");
    }

    // 8. countdownTicks==0 + floor[0] Hold/Pause 不计 + 3 球 SetSpeed 角度基准 + 长前奏 compute_start_frame
    {
        const std::string js = R"({
            "angleData": [0, 0, 0],
            "settings": { "version": 15, "bpm": 120, "pitch": 100, "offset": 5000,
                          "countdownTicks": 0, "separateCountdownTime": true },
            "actions": [
                {"floor": 0, "eventType": "Hold", "duration": 2, "distanceMultiplier": 100},
                {"floor": 0, "eventType": "Pause", "duration": 3},
                {"floor": 1, "eventType": "MultiPlanet", "planets": "ThreePlanets"},
                {"floor": 1, "eventType": "SetSpeed", "speedType": "Bpm", "beatsPerMinute": 240, "angleOffset": 90}
            ],
            "decorations": []
        })";
        const fs::path p = tmp_dir / "edge_time_gate.adofai";
        GATE_CHECK(write_text_file(p, js), "write edge_time chart");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c), "load edge_time chart");
        GATE_CHECK(c.tiles[1].t_ns == 0LL, "floor[0] Hold/Pause ignored at countdownTicks=0 -> t1=0");
        // 3 球砖 floor 1 (0->0, 180 deg) @ 120->240 @ 90 deg -> 等效 160 BPM
        GATE_NEAR(std::abs(c.tiles[1].bpm), 160.0, 1e-2, "3-planet mid-tile SetSpeed uses entry_deg (160 BPM)");

        AudioEngine ae;
        ae.prepare_schedule(c, false);
        GATE_CHECK(ae.schedule_diag().ready == 0, "countdownTicks==0 schedules 0 ready hi-hats");
        GATE_CHECK(ae.compute_start_frame(0) == -240000LL, "offset=5000ms first try starts at -5.0s (-240000 frames)");
        GATE_CHECK(ae.compute_start_frame(1) == 0LL, "offset=5000ms after first try skips intro to 0");
    }
}

static void test_time_full_parity(const fs::path& tmp_dir) {
    // 1. RawKeyFilter + AsyncInput 生命周期（6.729）
    {
        ho::input::RawKeyFilter rf;
        int vk = 0;
        GATE_CHECK(ho::input::RawKeyFilter::normalize_raw_vk(VK_SHIFT, 0x2A, 0, vk) && vk == VK_LSHIFT,
                   "RawKeyFilter left shift");
        GATE_CHECK(ho::input::RawKeyFilter::normalize_raw_vk(VK_SHIFT, 0x36, 0, vk) && vk == VK_RSHIFT,
                   "RawKeyFilter right shift");
        GATE_CHECK(ho::input::RawKeyFilter::normalize_raw_vk(VK_MENU, 0x38, 0x02, vk) && vk == VK_RMENU,
                   "RawKeyFilter right alt");
        GATE_CHECK(!ho::input::RawKeyFilter::normalize_raw_vk(0xFF, 0, 0, vk), "RawKeyFilter rejects 0xFF");
        GATE_CHECK(!ho::input::RawKeyFilter::normalize_raw_vk('A', 0, 0x04, vk), "RawKeyFilter rejects E1");

        bool is_up = false;
        GATE_CHECK(rf.accept('J', 0x24, 0, is_up, vk) && !is_up && vk == 'J', "RawKeyFilter accepts J down");
        GATE_CHECK(!rf.accept('J', 0x24, 0, is_up, vk), "RawKeyFilter drops J auto-repeat");
        GATE_CHECK(rf.accept('J', 0x24, 0x01, is_up, vk) && is_up && vk == 'J', "RawKeyFilter accepts J up");
        GATE_CHECK(rf.accept('J', 0x24, 0, is_up, vk) && !is_up, "RawKeyFilter accepts J down after up");
        rf.reset();
        GATE_CHECK(rf.accept('J', 0x24, 0, is_up, vk), "RawKeyFilter reset clears held");
        GATE_CHECK(!rf.accept(VK_ESCAPE, 0x01, 0, is_up, vk), "RawKeyFilter rejects ESC");
        GATE_CHECK(!rf.accept('P', 0x19, 0, is_up, vk), "RawKeyFilter rejects P down");
        GATE_CHECK(!rf.accept('R', 0x13, 0, is_up, vk), "RawKeyFilter rejects R down");

        ho::input::AsyncInput ai;
        GATE_CHECK(ai.start(nullptr), "AsyncInput start(nullptr)");
        GATE_CHECK(ai.active(), "AsyncInput active");
        ai.stop();
        GATE_CHECK(!ai.active(), "AsyncInput stop clears active");
    }

    // 2. Time.time 墙钟相位独立性与负时间正取模（6.729）
    {
        const fs::path w_path = tmp_dir / "wall_phase_gate.adofai";
        const std::string w_json = R"({
            "angleData": [0, 0, 0, 0],
            "settings": { "version": 15, "bpm": 120, "countdownTicks": 0, "separateCountdownTime": true },
            "decorations": [
                { "floor": 1, "eventType": "AddObject", "objectType": "Floor",
                  "trackColorType": "Switch", "trackColor": "ff0000", "secondaryTrackColor": "0000ff",
                  "trackColorAnimDuration": 2.0, "depth": 0 }
            ]
        })";
        GATE_CHECK(write_text_file(w_path, w_json), "write wall_phase_gate");
        Chart cw;
        GATE_CHECK(load_or_build_chart(w_path.string(), cw), "load wall_phase_gate");

        VfxState v1, v2, vneg;
        eval_vfx(cw, 100000000LL, 0, cw.tiles.size(), 0.0, 0.0, 10.0, 10.0, v1,
                 0.0, 0.0, 0.0, 0.0, nullptr, 0.0, 0.25);
        eval_vfx(cw, 100000000LL, 0, cw.tiles.size(), 0.0, 0.0, 10.0, 10.0, v2,
                 0.0, 0.0, 0.0, 0.0, nullptr, 0.0, 1.25);
        GATE_CHECK(v1.obj_floors.size() == 1 && v2.obj_floors.size() == 1, "AddObject floor emitted");
        GATE_CHECK(v1.obj_floors[0].r > 0.9f && v1.obj_floors[0].b < 0.1f, "Switch phase 0.25s -> color1 (red)");
        GATE_CHECK(v2.obj_floors[0].r < 0.1f && v2.obj_floors[0].b > 0.9f, "Switch phase 1.25s -> color2 (blue)");

        // 离线负时间正取模保护（t_ns = -0.25s, wall_time_sec = -1.0 回落 t_ns）
        eval_vfx(cw, -250000000LL, 0, cw.tiles.size(), 0.0, 0.0, 10.0, 10.0, vneg);
        GATE_CHECK(vneg.obj_floors.size() == 1 && vneg.obj_floors[0].b > 0.9f,
                   "Negative offline t_ns uses positive modulo -> color2");
    }

    // 3. Checkpoint 完整时间线（entryTimeAfterExtraBeats + 淡入 + 前滚倒计时，6.729）
    {
        const fs::path cp_path = tmp_dir / "checkpoint_gate.adofai";
        const std::string cp_json = R"({
            "angleData": [0, 0, 0, 0, 0, 0],
            "settings": { "version": 15, "bpm": 120, "countdownTicks": 4, "separateCountdownTime": true },
            "actions": [
                { "floor": 2, "eventType": "Pause", "duration": 2.0, "countdownTicks": 3 }
            ]
        })";
        GATE_CHECK(write_text_file(cp_path, cp_json), "write checkpoint_gate");
        Chart ccp;
        GATE_CHECK(load_or_build_chart(cp_path.string(), ccp), "load checkpoint_gate");

        ho::flow::Flow fcp;
        fcp.attach(&ccp);
        fcp.set_checkpoint(2);
        fcp.begin();
        GATE_CHECK(fcp.state() == ho::flow::State::kCheckpoint, "Checkpoint state entered");
        const double t_entry = static_cast<double>(ccp.tiles[2].t_ns) * 1e-9;
        const double t_after = fcp.checkpoint_entry_sec();
        GATE_NEAR(t_after - t_entry, 1.0, 1e-6, "entryTimeAfterExtraBeats = entry + 2 beats @120BPM (+1.0s)");

        fcp.tick(t_entry - 1.0, 0.016, 0.016);
        GATE_NEAR(fcp.checkpoint_volume_scale(), 0.0, 1e-4, "Checkpoint volume scale starts at 0");
        fcp.tick(t_entry, 0.016, 0.016);
        GATE_CHECK(fcp.state() == ho::flow::State::kCheckpoint, "Checkpoint waits through extraBeats");
        GATE_NEAR(fcp.checkpoint_volume_scale(), 0.5, 1e-2, "Checkpoint volume scale ramps linearly (~0.5)");
        fcp.tick(t_after + 0.001, 0.016, 0.016);
        GATE_CHECK(fcp.state() == ho::flow::State::kPlayerControl, "Checkpoint -> PlayerControl at entryAfterExtraBeats");
        GATE_NEAR(fcp.checkpoint_volume_scale(), 1.0, 1e-6, "Checkpoint volume scale reaches 1.0");

        AudioEngine aecp;
        aecp.set_checkpoint(2);
        aecp.prepare_schedule(ccp, false);
        const auto dcp = aecp.schedule_diag();
        const int64_t cp_sf = aecp.compute_start_frame(0);
        const int64_t after_f = static_cast<int64_t>(std::llround(t_after * 48000.0));
        GATE_CHECK(cp_sf < after_f && cp_sf >= static_cast<int64_t>(ccp.countdown_ns * 48000LL / 1000000000LL),
                   "Audio Checkpoint start frame has pre-roll clamped to countdown");
        GATE_CHECK(dcp.ready == 4, "Audio Checkpoint schedules countdownTicks ready hi-hats");
        GATE_CHECK(dcp.hits == 4, "Audio Checkpoint suppresses hits on floors <= cp (floors 3..6)");
    }

    // 4. hitSoundOffsets + 负 offset_ms + 离线负前奏 render_mix_wav（6.729）
    {
        GATE_NEAR(AudioEngine::hitsound_offset_sec(2), 0.015, 1e-9, "hitSoundOffsets Shaker");
        GATE_NEAR(AudioEngine::hitsound_offset_sec(5), 0.015, 1e-9, "hitSoundOffsets ShakerLoud");
        GATE_NEAR(AudioEngine::hitsound_offset_sec(7), 0.030, 1e-9, "hitSoundOffsets Hammer");
        GATE_NEAR(AudioEngine::hitsound_offset_sec(11), 0.021, 1e-9, "hitSoundOffsets Stick");
        GATE_NEAR(AudioEngine::hitsound_offset_sec(13), 0.050, 1e-9, "hitSoundOffsets Squareshot");
        GATE_NEAR(AudioEngine::hitsound_offset_sec(21), 0.036, 1e-9, "hitSoundOffsets ClapHit");
        GATE_NEAR(AudioEngine::hitsound_offset_sec(22), 0.116, 1e-9, "hitSoundOffsets ClapHitEcho");
        GATE_NEAR(AudioEngine::hitsound_offset_sec(23), 0.026, 1e-9, "hitSoundOffsets ReverbClap");
        GATE_NEAR(AudioEngine::hitsound_offset_sec(1), 0.0, 1e-9, "hitSoundOffsets Kick = 0");

        const fs::path hso_path = tmp_dir / "hso_gate.adofai";
        const std::string hso_json = R"({
            "angleData": [0, 0, 0],
            "settings": { "version": 15, "bpm": 120, "pitch": 100, "offset": -500, "countdownTicks": 0, "separateCountdownTime": false, "hitsound": "ClapHitEcho" },
            "actions": [
                { "floor": 1, "eventType": "SetHitsound", "hitsound": "Kick" },
                { "floor": 2, "eventType": "PlaySound", "hitsound": "ClapHitEcho", "offset": 0, "hitsoundVolume": 100, "pitch": 100 },
                { "floor": 1, "eventType": "PlaySound", "hitsound": "Kick", "offset": 0, "hitsoundVolume": 100, "pitch": 100 }
            ]
        })";
        GATE_CHECK(write_text_file(hso_path, hso_json), "write hso_gate");
        Chart chso;
        GATE_CHECK(load_or_build_chart(hso_path.string(), chso), "load hso_gate");

        AudioEngine aeh;
        aeh.prepare_schedule(chso, false);
        const auto dh = aeh.schedule_diag();
        GATE_CHECK(aeh.compute_start_frame(0) == 24000LL, "negative offset=-500ms starts at +0.5s (+24000 frames)");
        GATE_CHECK(dh.hit_frames.size() >= 2 && std::is_sorted(dh.hit_frames.begin(), dh.hit_frames.end()),
                   "hit_frames sorted after hitSoundOffsets");
        GATE_CHECK(dh.extra_frames.size() == 2 && std::is_sorted(dh.extra_frames.begin(), dh.extra_frames.end()),
                   "extra_frames sorted after hitSoundOffsets");
        const int64_t f_tile2 = static_cast<int64_t>((chso.tiles[2].t_ns / 1e9) * 48000.0);
        GATE_CHECK(dh.extra_frames[1] == f_tile2 - 5568LL,
                   "ClapHitEcho PlaySound shifted earlier by 0.116s (5568 frames)");

        const fs::path wav_path = tmp_dir / "neg_intro.wav";
        GATE_CHECK(aeh.render_mix_wav(chso, wav_path.string(), -2.0, 1.0), "render_mix_wav negative start_sec");
        std::error_code wec;
        const auto fsz = fs::file_size(wav_path, wec);
        GATE_CHECK(!wec && fsz == 44ULL + 144000ULL * 4ULL, "render_mix_wav negative start_sec length = 3.0s");
    }
}

static void test_planet_full_parity(const fs::path& tmp_dir) {
    const std::string json = R"({
        "angleData": [0, 0, 0, 0, 0, 0],
        "settings": { "version": 17, "bpm": 120, "pitch": 100, "countdownTicks": 0, "separateCountdownTime": true },
        "actions": [
            { "floor": 2, "eventType": "MultiPlanet", "planets": "ThreePlanets" },
            { "floor": 4, "eventType": "MultiPlanet", "planets": "TwoPlanets" },
            { "floor": 1, "eventType": "ScalePlanets", "duration": 2, "scale": 200, "targetPlanet": "All" },
            { "floor": 2, "eventType": "ScalePlanets", "duration": 2, "scale": 100, "targetPlanet": "GreenPlanet" },
            { "floor": 1, "eventType": "AddDecoration", "decorationImage": "dot.png", "tag": "gp", "relativeTo": "GreenPlanet", "position": [0, 0] }
        ]
    })";
    const fs::path p = tmp_dir / "planet_full_parity.adofai";
    GATE_CHECK(write_text_file(p, json), "write planet_full_parity");
    Chart c;
    GATE_CHECK(load_or_build_chart(p.string(), c), "load planet_full_parity");
    GATE_CHECK(c.tiles.size() >= 6, "planet_full_parity tiles >= 6");
    if (c.tiles.size() < 6) return;

    const AutoPlayState ap1 = eval_autoplay(c, c.tiles[1].t_ns + 1000);
    GATE_CHECK(ap1.active_mask == 0x3u && !ap1.p3_visible, "2-planet active_mask = 0x3 before ThreePlanets");

    const AutoPlayState ap2 = eval_autoplay(c, c.tiles[2].t_ns + 1000);
    GATE_CHECK(ap2.active_mask == 0x7u && ap2.p3_visible, "3-planet active_mask = 0x7 at ThreePlanets");

    const AutoPlayState ap4 = eval_autoplay(c, c.tiles[4].t_ns + 1000);
    GATE_CHECK(ap4.active_mask == 0x6u && ap4.p0_id == 1 && ap4.p1_id == 2 &&
               c.tiles[4].mp_dead_id() == 0 && !ap4.p3_visible,
               "2-planet active_mask = 0x6 (Blue+Green, Red removed) after TwoPlanets");

    VfxState v1, v2;
    eval_vfx(c, c.tiles[1].t_ns + 250000000LL, 0, 6, 0.0, 0.0, 16.0, 9.0, v1);
    GATE_NEAR(v1.planet_scale[0], 1.25f, 0.05f, "ScalePlanets(All, 200, dur=2) at 0.5 beat = 1.25");
    eval_vfx(c, c.tiles[2].t_ns + 250000000LL, 0, 6, 0.0, 0.0, 16.0, 9.0, v2);
    GATE_NEAR(v2.planet_scale[2], 1.0f, 0.05f, "ScalePlanets(GreenPlanet) unaffected by earlier All when inactive");

    PlayPlanetInput pin;
    pin.cur_tile = 2;
    pin.flow_state = static_cast<int>(ho::flow::State::kFail2);
    pin.fail_seconds = 0.7;
    pin.fail_t_ns = c.tiles[2].t_ns + 100000000LL;
    const AutoPlayState ap_fail = eval_planet_play(c, c.tiles[2].t_ns + 100000000LL, pin);
    GATE_CHECK(ap_fail.planets_dead, "eval_planet_play Fail2 sets planets_dead");
    GATE_NEAR(ap_fail.explode_age, 0.2f, 1e-3, "eval_planet_play explode_age = fail_timer - 0.5");

    // 6.731: Hold Fail1 deterministic scatter flyout + Decoration Planet Hitboxes
    {
        const std::string hb_json = R"({
            "angleData": [0, 0, 0, 0],
            "settings": { "version": 17, "bpm": 120, "pitch": 100, "countdownTicks": 0, "separateCountdownTime": true },
            "actions": [
                { "floor": 1, "eventType": "Hold", "duration": 1, "distanceMultiplier": 100 },
                { "floor": 1, "eventType": "Flash", "duration": 1, "plane": "Background", "startColor": "ffffff", "startOpacity": 100, "endColor": "000000", "endOpacity": 0, "eventTag": "hb_ev" }
            ],
            "decorations": [
                { "floor": 2, "eventType": "AddDecoration", "decorationImage": "dot.png", "position": [0, 0], "hitbox": "Event", "failHitboxType": "Circle", "failHitboxScale": [100, 100], "hitboxDetectTarget": "Planet", "hitboxTargetPlanet": "Center", "hitboxTriggerType": "Repeat", "hitboxRepeatInterval": 500, "hitboxEventTag": "hb_ev" },
                { "floor": 3, "eventType": "AddDecoration", "decorationImage": "kill.png", "position": [0, 0], "hitbox": "Kill", "failHitboxType": "Box", "failHitboxScale": [100, 100], "hitboxDetectTarget": "Planet", "hitboxTargetPlanet": "Orbiting", "hitboxTriggerType": "Once" }
            ]
        })";
        const fs::path hp = tmp_dir / "planet_hitbox_hold.adofai";
        GATE_CHECK(write_text_file(hp, hb_json), "write planet_hitbox_hold");
        Chart ch;
        GATE_CHECK(load_or_build_chart(hp.string(), ch), "load planet_hitbox_hold");
        GATE_CHECK(ch.has_planet_hitboxes, "chart sets has_planet_hitboxes");

        PlayPlanetInput hpin;
        hpin.cur_tile = 1;
        hpin.flow_state = static_cast<int>(ho::flow::State::kFail);
        hpin.fail_was_hold = true;
        hpin.fail_seconds = 0.25;
        hpin.fail_t_ns = ch.tiles[1].t_ns + 100000000LL;
        const AutoPlayState aph = eval_planet_play(ch, hpin.fail_t_ns, hpin);
        GATE_CHECK(std::isfinite(aph.pivot_x) && std::isfinite(aph.pivot_y) &&
                   std::hypot(aph.pivot_x - ch.tiles[1].x, aph.pivot_y - ch.tiles[1].y) > 0.1,
                   "Hold Fail1 deterministic scatter flyout moves pivot");

        VfxState vh;
        const int64_t t2 = ch.tiles[2].t_ns + 1000;
        eval_vfx(ch, t2, 0, ch.tiles.size(), 0.0, 0.0, 16.0, 9.0, vh);
        double px[3] = {ch.tiles[2].x, ch.tiles[2].x + 1.0, 0.0};
        double py[3] = {ch.tiles[2].y, ch.tiles[2].y, 0.0};
        GATE_CHECK(!eval_planet_hitboxes(ch, t2, 1.0, true, 0.0, 0.0, 16.0, 9.0, px, py, 0x3u, 0, nullptr, vh),
                   "Hitbox Event does not kill");
        GATE_CHECK(!vh.one_shots.empty(), "Hitbox Event triggers tagged one_shot");
        vh.one_shots.clear();
        GATE_CHECK(!eval_planet_hitboxes(ch, t2, 1.2, true, 0.0, 0.0, 16.0, 9.0, px, py, 0x3u, 0, nullptr, vh) &&
                   vh.one_shots.empty(), "Hitbox Repeat respects 500ms cooldown");
        GATE_CHECK(!eval_planet_hitboxes(ch, t2, 1.6, true, 0.0, 0.0, 16.0, 9.0, px, py, 0x3u, 0, nullptr, vh) &&
                   !vh.one_shots.empty(), "Hitbox Repeat re-triggers after 500ms");

        double px_k[3] = {0.0, ch.tiles[3].x, 0.0};
        double py_k[3] = {0.0, ch.tiles[3].y, 0.0};
        GATE_CHECK(!eval_planet_hitboxes(ch, ch.tiles[3].t_ns, 2.0, true, 0.0, 0.0, 16.0, 9.0, px_k, py_k, 0x3u, 0, nullptr, vh),
                   "Hitbox Kill ignored in autoplay");
        GATE_CHECK(eval_planet_hitboxes(ch, ch.tiles[3].t_ns, 2.0, false, 0.0, 0.0, 16.0, 9.0, px_k, py_k, 0x3u, 0, nullptr, vh),
                   "Hitbox Kill triggers in play mode for Orbiting target");

        ho::flow::Flow ff;
        ff.attach(&ch);
        ff.begin();
        ff.tick(static_cast<double>(ch.countdown_ns) * 1e-9, 0.01);
        ff.fail_by_hitbox();
        GATE_CHECK(ff.state() == ho::flow::State::kFail && std::string(ff.fail_reason()) == "hitbox",
                   "Flow::fail_by_hitbox transitions PlayerControl -> kFail");
    }
}

static void test_camera_full_parity(const fs::path& tmp_dir) {
    std::printf("[sys_gate] test_camera_full_parity...\n");
    std::error_code ec;
    fs::create_directories(tmp_dir, ec);

    // 1. version < 11 vs version >= 11 relativeTo fallback, [null, null] position flag,
    //    schema defaults (duration=1.0, SetFrameRate enabled=true fps=5.0), Hexagon tile_size
    {
        const fs::path p_v10 = tmp_dir / "cam_v10.adofai";
        const std::string j_v10 = R"({
            "angleData": [0, 0, 0, 0],
            "settings": {
                "version": 10, "bpm": 120.0, "tileShape": "Short",
                "relativeTo": "Global", "position": [0, 0], "zoom": 100
            },
            "actions": [
                { "floor": 1, "eventType": "MoveCamera", "position": [null, null] },
                { "floor": 2, "eventType": "SetFrameRate" },
                { "floor": 3, "eventType": "MoveCamera", "zoom": 0, "duration": 0 }
            ]
        })";
        GATE_CHECK(write_text_file(p_v10, j_v10), "write cam_v10.adofai");
        Chart ch;
        GATE_CHECK(load_or_build_chart(p_v10.string(), ch), "load cam_v10.adofai");
        GATE_CHECK(ch.settings.version == 10 && ch.settings.legacy_cam_relative_to,
                   "version 10 enables legacy_cam_relative_to");
        GATE_CHECK(std::abs(ch.settings.tile_size - 1.0f) < 1e-3f,
                   "Short tileShape yields tile_size=1.0");
        GATE_CHECK(ortho_c_for_chart(ch) > ortho_c_base(),
                   "ortho_c_for_chart scales up when tile_size < 1.5");
        GATE_CHECK(ch.camera_events.size() >= 2, "v10 parsed 2 MoveCamera events");
        if (ch.camera_events.size() >= 2) {
            GATE_CHECK(ch.camera_events[0].has_pos == 4,
                       "position:[null,null] sets bit2 (has_pos==4) without x/y");
            GATE_CHECK(std::abs(ch.camera_events[0].duration_ns - 500000000LL) < 1000,
                       "MoveCamera default duration = 1.0 beat (0.5s @120bpm)");
            GATE_CHECK(ch.camera_events[1].has_zoom && ch.camera_events[1].zoom == 0.0,
                       "MoveCamera zoom=0 preserved");
        }
        const Chart::FpsState fs0 = ch.frame_rate_state_ns(ch.tiles[2].t_ns + 1000);
        GATE_CHECK(fs0.enabled && std::abs(fs0.fps - 5.0) < 1e-6,
                   "SetFrameRate omitted fields default to enabled=true, fps=5.0");

        CameraController cam;
        cam.init(ch);
        cam.update(ch, ch.tiles[3].t_ns + 50000000LL, 1.0 / 60.0, ch.tiles[3].x, ch.tiles[3].y, 120.0, 3);
        GATE_CHECK(cam.state().cam_disabled, "zoom=0 sets CameraState::cam_disabled");
    }

    // 2. [null,null] same-relativeTo guard + Tile static anchor + Player tracking + trigger_event
    {
        const fs::path p_rel = tmp_dir / "cam_rel.adofai";
        const std::string j_rel = R"({
            "angleData": [0, 0, 0, 0, 0, 0],
            "settings": { "version": 15, "bpm": 120.0, "relativeTo": "Player", "position": [0, 0], "zoom": 100 },
            "actions": [
                { "floor": 1, "eventType": "MoveCamera", "relativeTo": "Player", "position": [4, 2], "duration": 0 },
                { "floor": 2, "eventType": "MoveCamera", "position": [null, null], "duration": 0 },
                { "floor": 3, "eventType": "MoveCamera", "relativeTo": "Tile", "position": [1, 0], "duration": 0 },
                { "floor": 4, "eventType": "MoveCamera", "relativeTo": "Global", "position": [5, -3], "duration": 0, "eventTag": "cam_tag" }
            ],
            "decorations": [
                { "floor": 1, "eventType": "AddDecoration", "hitbox": "Event", "hitboxEventTag": "cam_tag" }
            ]
        })";
        GATE_CHECK(write_text_file(p_rel, j_rel), "write cam_rel.adofai");
        Chart ch;
        GATE_CHECK(load_or_build_chart(p_rel.string(), ch), "load cam_rel.adofai");
        GATE_CHECK(ch.camera_events.size() == 3, "tagged MoveCamera excluded from auto timeline");

        CameraController cam;
        cam.init(ch);
        // At floor 2, [null,null] with same relativeTo (Player) must preserve [4,2] offset
        cam.update(ch, ch.tiles[2].t_ns + 50000000LL, 1.0 / 60.0, ch.tiles[2].x, ch.tiles[2].y, 120.0, 2);
        GATE_CHECK(std::abs(cam.state().world_x - (ch.tiles[2].x + 4.0)) < 1e-4 &&
                   std::abs(cam.state().world_y - (ch.tiles[2].y + 2.0)) < 1e-4,
                   "position:[null,null] preserves prior offset on same relativeTo");

        // At floor 3, Tile anchor stays fixed at tiles[3] even if orbit_cx moves
        cam.update(ch, ch.tiles[3].t_ns + 50000000LL, 1.0 / 60.0, 999.0, 888.0, 120.0, 3);
        GATE_CHECK(std::abs(cam.state().world_x - (ch.tiles[3].x + 1.0)) < 1e-4 &&
                   std::abs(cam.state().world_y - ch.tiles[3].y) < 1e-4,
                   "Tile relativeTo anchors statically on event tile");

        // Trigger tagged MoveCamera via trigger_tag -> pending_cam_triggers -> trigger_event -> Global [5, -3]
        VfxState vfx_trig;
        trigger_tag(ch, "cam_tag", ch.tiles[4].t_ns, vfx_trig);
        GATE_CHECK(vfx_trig.pending_cam_triggers.size() == 1,
                   "trigger_tag populates pending_cam_triggers for TFX_CAMERA");
        if (!vfx_trig.pending_cam_triggers.empty()) {
            cam.trigger_event(ch, vfx_trig.pending_cam_triggers[0], ch.tiles[4].t_ns, 999.0, 888.0);
            GATE_CHECK(std::abs(cam.state().world_x - 5.0) < 1e-4 &&
                       std::abs(cam.state().world_y + 3.0) < 1e-4,
                       "trigger_event moves Global camera to [5, -3]");
        }
    }

    // 3. FpsGate fps=0 permanent freeze + ScreenScroll pitch scaling + ShakeScreen/ScreenTile Kill(complete)
    {
        FpsGate gate;
        const FpsGate::Out f0 = gate.step(true, 0.0, 0, 0, 0, 1.0, true);
        const FpsGate::Out f1 = gate.step(true, 0.0, 0, 0, 0, 10.0, false);
        const FpsGate::Out f2 = gate.step(false, 0.0, -1, 0, 0, 10.1, false);
        GATE_CHECK(f0.active && !f0.skip_scene && f1.active && f1.skip_scene && !f2.active && !f2.skip_scene,
                   "FpsGate fps=0 renders once then freezes until disabled");

        const fs::path p_fx = tmp_dir / "cam_fx.adofai";
        const std::string j_fx = R"({
            "angleData": [0, 0, 0, 0],
            "settings": { "version": 15, "bpm": 120.0, "pitch": 200 },
            "actions": [
                { "floor": 1, "eventType": "ScreenScroll", "scroll": [100.0, 0.0] },
                { "floor": 1, "eventType": "ScreenTile", "tile": [2.0, 2.0], "duration": 2.0 },
                { "floor": 2, "eventType": "ScreenTile", "tile": [4.0, 4.0], "duration": 1.0 }
            ]
        })";
        GATE_CHECK(write_text_file(p_fx, j_fx), "write cam_fx.adofai");
        Chart ch;
        GATE_CHECK(load_or_build_chart(p_fx.string(), ch), "load cam_fx.adofai");
        GATE_CHECK(!ch.scroll_events.empty() && std::abs(ch.scroll_events[0].x - 2.0) < 1e-4,
                   "ScreenScroll speed scales with chart pitch");
        VfxState vfx;
        eval_vfx(ch, ch.tiles[2].t_ns + 125000000LL, 0, ch.tiles.size(), 0.0, 0.0, 16.0, 9.0, vfx);
        GATE_CHECK(vfx.screen_tile_x > 2.0f && vfx.screen_tile_x < 4.0f,
                   "ScreenTile Kill(complete) interpolates from previous target");
    }

    // 4. Negative zoom inversion + unified ScreenScroll override + unified ScreenTile cross-source & dur=0 quirk
    {
        const fs::path p_edge = tmp_dir / "cam_edge.adofai";
        const std::string j_edge = R"({
            "angleData": [0, 0, 0, 0, 0, 0],
            "settings": { "version": 15, "bpm": 120.0, "zoom": 100 },
            "actions": [
                { "floor": 1, "eventType": "MoveCamera", "zoom": -100, "duration": 0 },
                { "floor": 1, "eventType": "ScreenScroll", "scroll": [100.0, 0.0] },
                { "floor": 2, "eventType": "ScreenScroll", "scroll": [0.0, 0.0], "eventTag": "scr_zero" },
                { "floor": 3, "eventType": "ScreenScroll", "scroll": [200.0, 0.0], "eventTag": "scr_two" },
                { "floor": 1, "eventType": "ScreenTile", "tile": [2.0, 2.0], "duration": 2.0 },
                { "floor": 2, "eventType": "ScreenTile", "tile": [9.0, 9.0], "duration": 0.0 },
                { "floor": 3, "eventType": "ScreenTile", "tile": [4.0, 4.0], "duration": 1.0, "eventTag": "tile_four" }
            ],
            "decorations": [
                { "floor": 1, "eventType": "AddDecoration", "hitbox": "Event", "hitboxEventTag": "scr_zero" },
                { "floor": 1, "eventType": "AddDecoration", "hitbox": "Event", "hitboxEventTag": "scr_two" },
                { "floor": 1, "eventType": "AddDecoration", "hitbox": "Event", "hitboxEventTag": "tile_four" }
            ]
        })";
        GATE_CHECK(write_text_file(p_edge, j_edge), "write cam_edge.adofai");
        Chart ch;
        GATE_CHECK(load_or_build_chart(p_edge.string(), ch), "load cam_edge.adofai");

        CameraController cam;
        cam.init(ch);
        cam.update(ch, ch.tiles[1].t_ns + 50000000LL, 1.0 / 60.0, ch.tiles[1].x, ch.tiles[1].y, 120.0, 1);
        const CameraState st_neg = cam.state();
        GATE_CHECK(!st_neg.cam_disabled && st_neg.cam_inverted && std::abs(st_neg.zoom - 100.0) < 1e-4,
                   "negative zoom sets cam_inverted without disabling camera");

        VfxState vfx;
        // At tiles[2] + 0.1s (while floor 1's 1.0s ScreenTile [1->2] is still active),
        // floor 2's dur=0 ScreenTile [9,9] must NOT kill the active tween.
        eval_vfx(ch, ch.tiles[2].t_ns + 100000000LL, 0, ch.tiles.size(), 0.0, 0.0, 16.0, 9.0, vfx);
        GATE_CHECK(vfx.screen_tile_x > 1.0f && vfx.screen_tile_x < 2.1f,
                   "ScreenTile dur=0 does not kill active tween");

        // Trigger TFX_SCROLL zero at tiles[2], then TFX_SCROLL 200 at tiles[3];
        // at tiles[3] + 0.5s, scroll_x must be 2.0 * 0.5 = 1.0 (not adding floor 1's 1.0/s).
        trigger_tag(ch, "scr_zero", ch.tiles[2].t_ns, vfx);
        trigger_tag(ch, "scr_two", ch.tiles[3].t_ns, vfx);
        trigger_tag(ch, "tile_four", ch.tiles[3].t_ns, vfx);
        eval_vfx(ch, ch.tiles[3].t_ns + 250000000LL, 0, ch.tiles.size(), 0.0, 0.0, 16.0, 9.0, vfx);
        GATE_CHECK(std::abs(vfx.scroll_x - 0.5f) < 1e-3f,
                   "TFX_SCROLL overrides timeline ScreenScroll as single component");
        // Halfway through tile_four (dur=1 beat = 0.5s @120bpm -> 0.25s = halfway), Kill(complete) from 2 -> 4 => ~3.0
        GATE_CHECK(vfx.screen_tile_x > 2.5f && vfx.screen_tile_x < 3.5f,
                   "TFX_SCREENTILE Kill(complete) completes active timeline tween to 2.0 before interpolating to 4.0");
    }
}

static void test_planet_trail_system(const fs::path& tmp_dir) {
    constexpr double kPi = 3.14159265358979323846;

    // 1. 常规 120 BPM 与 300 BPM：纯圆弧精度、|sweep|<=PI、末端贴合 eval_autoplay
    {
        const std::string j_basic = R"({
            "angleData": [0, 90, 0, -90, 0, 180, 90, 0],
            "settings": { "version": 13, "bpm": 300, "countdownTicks": 0, "separateCountdownTime": true },
            "actions": []
        })";
        const fs::path p = tmp_dir / "trail_basic.adofai";
        GATE_CHECK(write_text_file(p, j_basic), "write trail_basic");
        Chart ch;
        GATE_CHECK(load_or_build_chart(p.string(), ch), "load trail_basic");

        const int64_t t_ns = ch.tiles[4].t_ns + ch.tiles[5].dt_ns / 2;
        const AutoPlayState ap = eval_autoplay(ch, t_ns);
        TrailBuildInput in{};
        in.t_now_sec = static_cast<double>(t_ns) * 1e-9;
        in.trail_life_sec = 1.0;
        std::vector<TrailPrimitive> prims;
        build_planet_trails(ch, in, prims);

        GATE_CHECK(!prims.empty(), "trail_basic produces primitives");
        bool all_arc = true;
        bool sweep_ok = true;
        for (const auto& tp : prims) {
            if (tp.kind != TrailPrimitive::Kind::Arc) all_arc = false;
            if (std::abs(tp.sweep_rad) > static_cast<float>(kPi) + 1e-4f) sweep_ok = false;
        }
        GATE_CHECK(all_arc, "trail_basic emits only Kind::Arc");
        GATE_CHECK(sweep_ok, "trail_basic all arcs have |sweep| <= PI");

        const TrailPrimitive& last_arc = prims.back();
        const double ex = last_arc.cx + last_arc.r1 * std::cos(last_arc.ang0_rad + last_arc.sweep_rad);
        const double ey = last_arc.cy + last_arc.r1 * std::sin(last_arc.ang0_rad + last_arc.sweep_rad);
        GATE_NEAR(ex, ap.p1_x, 1e-4, "trail_basic latest arc end_x matches eval_autoplay");
        GATE_NEAR(ey, ap.p1_y, 1e-4, "trail_basic latest arc end_y matches eval_autoplay");
    }

    // 2. 极高 BPM (60,000 BPM, 1,200 砖)：无 64 砖上限截断、全圆弧
    {
        std::string angles = "0";
        for (int i = 1; i < 1200; ++i) angles += ", 0";
        const std::string j_high = std::string(R"({
            "angleData": [)") + angles + R"(],
            "settings": { "version": 13, "bpm": 60000, "countdownTicks": 0, "separateCountdownTime": true },
            "actions": []
        })";
        const fs::path p = tmp_dir / "trail_extreme_bpm.adofai";
        GATE_CHECK(write_text_file(p, j_high), "write trail_extreme_bpm");
        Chart ch;
        GATE_CHECK(load_or_build_chart(p.string(), ch), "load trail_extreme_bpm");

        const int64_t t_ns = 1100000000LL; // 1.1s (1,100 tiles into 60,000 BPM -> 1,000 tiles/sec)
        TrailBuildInput in{};
        in.t_now_sec = static_cast<double>(t_ns) * 1e-9;
        in.trail_life_sec = 1.0;
        std::vector<TrailPrimitive> prims;
        build_planet_trails(ch, in, prims);

        GATE_CHECK(prims.size() >= 950, "extreme 60,000 BPM emits >= 950 arcs in 1s (no 64-tile cap)");
        bool all_arc = true;
        bool life_ok = true;
        for (const auto& tp : prims) {
            if (tp.kind != TrailPrimitive::Kind::Arc) all_arc = false;
            if (tp.life0 < -1e-4f || tp.life1 > 1.0001f || tp.life1 + 1e-5f < tp.life0) life_ok = false;
        }
        GATE_CHECK(all_arc, "extreme BPM emits only Kind::Arc");
        GATE_CHECK(life_ok, "extreme BPM life monotonic in [0, 1]");
    }

    // 3. 超 180° / 超 360° 拆分 (Pause 2.5 拍)
    {
        const std::string j_pause = R"({
            "angleData": [0, 0, 0, 0],
            "settings": { "version": 13, "bpm": 120, "countdownTicks": 0, "separateCountdownTime": true },
            "actions": [
                { "floor": 1, "eventType": "Pause", "duration": 2.5, "countdownTicks": 0 }
            ]
        })";
        const fs::path p = tmp_dir / "trail_pause.adofai";
        GATE_CHECK(write_text_file(p, j_pause), "write trail_pause");
        Chart ch;
        GATE_CHECK(load_or_build_chart(p.string(), ch), "load trail_pause");

        const int64_t t_ns = ch.tiles[2].t_ns - 1000000LL; // near end of floor 1 (total sweep 180 + 450 = 630 deg)
        TrailBuildInput in{};
        in.t_now_sec = static_cast<double>(t_ns) * 1e-9;
        in.trail_life_sec = 3.0;
        std::vector<TrailPrimitive> prims;
        build_planet_trails(ch, in, prims);

        int f1_arcs = 0;
        double sum_sweep = 0.0;
        bool internal_caps_ok = true;
        for (size_t i = 0; i < prims.size(); ++i) {
            if (prims[i].kind == TrailPrimitive::Kind::Arc &&
                std::abs(prims[i].cx - ch.tiles[1].x) < 1e-3f) {
                ++f1_arcs;
                sum_sweep += std::abs(prims[i].sweep_rad);
                GATE_CHECK(std::abs(prims[i].sweep_rad) <= static_cast<float>(kPi) + 1e-4f,
                           "Pause split arc |sweep| <= PI");
            }
        }
        GATE_CHECK(f1_arcs >= 3, "2.5-beat Pause splits into >= 3 arcs");
        GATE_CHECK(sum_sweep > 2.5 * kPi, "Pause total sweep exceeds 2.5*PI");
        if (f1_arcs >= 2) {
            // 至少存在内部接口 cap==false
            bool has_seamless = false;
            for (const auto& tp : prims) {
                if (!tp.cap0 || !tp.cap1) { has_seamless = true; break; }
            }
            GATE_CHECK(has_seamless && internal_caps_ok, "Pause split arcs use seamless internal joins");
        }
    }

    // 4. 3 球等边三角圆弧 + PositionTrack 跳转
    {
        const std::string j_mp_pos = R"({
            "angleData": [0, 0, 0, 0, 0, 0],
            "settings": { "version": 13, "bpm": 240, "countdownTicks": 0, "separateCountdownTime": true },
            "actions": [
                { "floor": 1, "eventType": "MultiPlanet", "planets": "ThreePlanets" },
                { "floor": 3, "eventType": "PositionTrack", "positionOffset": [20, 0], "editorOnly": false }
            ]
        })";
        const fs::path p = tmp_dir / "trail_mp_pos.adofai";
        GATE_CHECK(write_text_file(p, j_mp_pos), "write trail_mp_pos");
        Chart ch;
        GATE_CHECK(load_or_build_chart(p.string(), ch), "load trail_mp_pos");

        const int64_t t_ns = ch.tiles[4].t_ns + ch.tiles[5].dt_ns / 2;
        const AutoPlayState ap = eval_autoplay(ch, t_ns);
        TrailBuildInput in{};
        in.t_now_sec = static_cast<double>(t_ns) * 1e-9;
        in.trail_life_sec = 2.0;
        std::vector<TrailPrimitive> prims;
        build_planet_trails(ch, in, prims);

        bool has_p2 = false;
        bool has_seg = false;
        for (const auto& tp : prims) {
            if (tp.kind != TrailPrimitive::Kind::Arc) has_seg = true;
            if (tp.planet_id == 2) has_p2 = true;
        }
        GATE_CHECK(has_p2 && !has_seg, "3-planet + PositionTrack emits pure arcs for all 3 planets with zero bridging segments");

        // 找到最后两条不同球 ID 的圆弧，验证末端分别贴合 p1 与 p3
        const TrailPrimitive* last_p1 = nullptr;
        const TrailPrimitive* last_p2 = nullptr;
        for (auto it = prims.rbegin(); it != prims.rend(); ++it) {
            if (!last_p1 && it->planet_id == ap.p1_id) last_p1 = &(*it);
            if (!last_p2 && it->planet_id == ap.p2_id) last_p2 = &(*it);
            if (last_p1 && last_p2) break;
        }
        GATE_CHECK(last_p1 && last_p2, "3-planet emits arcs for both p1 and p2");
        if (last_p1 && last_p2) {
            const double x1 = last_p1->cx + last_p1->r1 * std::cos(last_p1->ang0_rad + last_p1->sweep_rad);
            const double y1 = last_p1->cy + last_p1->r1 * std::sin(last_p1->ang0_rad + last_p1->sweep_rad);
            const double x2 = last_p2->cx + last_p2->r1 * std::cos(last_p2->ang0_rad + last_p2->sweep_rad);
            const double y2 = last_p2->cy + last_p2->r1 * std::sin(last_p2->ang0_rad + last_p2->sweep_rad);
            GATE_NEAR(x1, ap.p1_x, 1e-4, "3-planet p1 arc end_x matches eval_autoplay");
            GATE_NEAR(y1, ap.p1_y, 1e-4, "3-planet p1 arc end_y matches eval_autoplay");
            GATE_NEAR(x2, ap.p3_x, 1e-4, "3-planet p2 arc end_x matches eval_autoplay");
            GATE_NEAR(y2, ap.p3_y, 1e-4, "3-planet p2 arc end_y matches eval_autoplay");
        }
    }

    // 5. SetPlanetRotation(InOutExpo) + ScaleRadius + Hold + 手玩超转 & kFail2
    {
        const std::string j_mix = R"({
            "angleData": [0, 0, 0, 0, 0, 0],
            "settings": { "version": 13, "bpm": 120, "countdownTicks": 0, "separateCountdownTime": true },
            "actions": [
                { "floor": 1, "eventType": "SetPlanetRotation", "ease": "InOutExpo", "easeParts": 1 },
                { "floor": 2, "eventType": "ScaleRadius", "scale": 150 },
                { "floor": 3, "eventType": "Hold", "duration": 1, "distanceMultiplier": 100 }
            ]
        })";
        const fs::path p = tmp_dir / "trail_mix.adofai";
        GATE_CHECK(write_text_file(p, j_mix), "write trail_mix");
        Chart ch;
        GATE_CHECK(load_or_build_chart(p.string(), ch), "load trail_mix");

        // 在 floor 2 末检查 SetPlanetRotation + ScaleRadius 仍全为 Kind::Arc 且存在 r0 != r1
        {
            const int64_t t_ns = ch.tiles[3].t_ns - 1000000LL;
            TrailBuildInput in{};
            in.t_now_sec = static_cast<double>(t_ns) * 1e-9;
            in.trail_life_sec = 1.5;
            std::vector<TrailPrimitive> prims;
            build_planet_trails(ch, in, prims);
            bool all_arc = !prims.empty();
            bool has_spiral = false;
            for (const auto& tp : prims) {
                if (tp.kind != TrailPrimitive::Kind::Arc) all_arc = false;
                if (std::abs(tp.r1 - tp.r0) > 1e-3f) has_spiral = true;
            }
            GATE_CHECK(all_arc && has_spiral, "SetPlanetRotation + ScaleRadius emit spiral Kind::Arc");
        }

        // 在 floor 3 (Hold) 中段检查 Segment 贴合 eval_autoplay
        {
            const int64_t t_ns = ch.tiles[3].t_ns + ch.tiles[4].dt_ns / 2;
            const AutoPlayState ap = eval_autoplay(ch, t_ns);
            TrailBuildInput in{};
            in.t_now_sec = static_cast<double>(t_ns) * 1e-9;
            in.trail_life_sec = 0.4;
            std::vector<TrailPrimitive> prims;
            build_planet_trails(ch, in, prims);
            bool has_seg = false;
            for (const auto& tp : prims) {
                if (tp.kind == TrailPrimitive::Kind::Segment) has_seg = true;
            }
            const TrailPrimitive* last_p1_seg = nullptr;
            for (auto it = prims.rbegin(); it != prims.rend(); ++it) {
                if (it->kind == TrailPrimitive::Kind::Segment && it->planet_id == ap.p1_id) {
                    last_p1_seg = &(*it);
                    break;
                }
            }
            GATE_CHECK(has_seg && last_p1_seg != nullptr, "Hold emits Segment primitives for p1");
            if (last_p1_seg) {
                GATE_NEAR(last_p1_seg->x1, ap.p1_x, 1e-3, "Hold trail end_x matches eval_autoplay");
                GATE_NEAR(last_p1_seg->y1, ap.p1_y, 1e-3, "Hold trail end_y matches eval_autoplay");
            }
        }

        // 手玩超转与 kFail2 衰减归零
        {
            TrailBuildInput in{};
            in.t_now_sec = static_cast<double>(ch.tiles[1].t_ns + ch.tiles[2].dt_ns * 2) * 1e-9;
            in.trail_life_sec = 1.0;
            in.play_mode = true;
            in.play_cur_tile = 1;
            in.flow_state = 4;
            std::vector<TrailPrimitive> prims;
            build_planet_trails(ch, in, prims);
            GATE_CHECK(!prims.empty(), "play overrun emits trail arcs");

            in.flow_state = 6; // kFail2
            in.fail_t_sec = static_cast<double>(ch.tiles[2].t_ns) * 1e-9;
            in.fail_seconds = 1.6;
            build_planet_trails(ch, in, prims);
            GATE_CHECK(prims.empty(), "kFail2 trail clears completely after 0.5 + 1.0s");
        }
    }
}

static void test_deco_alignment(const fs::path& tmp_dir) {
    // 1. 6.746：多行文本行距倍率（scrTextDecoration.cs:64-77 / RDString.GetFontDataForLanguage）
    //    Default(0)：简繁中文 1.0、日文 1.1、韩文/英文 0.75；非 Default 字体恒 0.75。
    const char* old_lang = std::getenv("HYPERORBIT_LANG");
    const std::string saved_lang = old_lang ? old_lang : "";
    auto set_lang = [](const char* v) {
#ifdef _WIN32
        _putenv_s("HYPERORBIT_LANG", v);
#else
        setenv("HYPERORBIT_LANG", v, 1);
#endif
    };
    set_lang("2");
    GATE_NEAR(ho::text_line_spacing_mul(0), 1.0f, 1e-6, "Default font zh-Hans lineSpacing=1.0");
    GATE_NEAR(ho::text_line_spacing_mul(1), 0.75f, 1e-6, "Arial font lineSpacing=0.75");
    set_lang("3");
    GATE_NEAR(ho::text_line_spacing_mul(0), 1.0f, 1e-6, "Default font zh-Hant lineSpacing=1.0");
    set_lang("6");
    GATE_NEAR(ho::text_line_spacing_mul(0), 1.1f, 1e-6, "Default font ja lineSpacing=1.1");
    set_lang("0");
    GATE_NEAR(ho::text_line_spacing_mul(0), 0.75f, 1e-6, "Default font en lineSpacing=0.75");
    set_lang("1");
    GATE_NEAR(ho::text_line_spacing_mul(0), 0.75f, 1e-6, "Default font ko lineSpacing=0.75");
    set_lang(saved_lang.empty() ? "" : saved_lang.c_str());

    // 2. 6.746：ChartSettings.congrats_text/perfect_text、HudTextEv has_* 标志、
    //    AddParticle 缺键 schema 默认（LevelEditorProperties.json）。
    const std::string j_deco = R"({
        "angleData": [0, 0, 0],
        "settings": { "version": 13, "bpm": 120, "countdownTicks": 0, "separateCountdownTime": true,
                      "congratsText": "Meta Congrats", "perfectText": "Meta Perfect" },
        "actions": [
            { "floor": 1, "eventType": "SetDefaultText", "duration": 0,
              "congratsText": "Ev Congrats", "perfectText": "Ev Perfect" },
            { "floor": 2, "eventType": "SetDefaultText", "duration": 0,
              "perfectText": "Only Perfect" }
        ],
        "decorations": [
            { "floor": 1, "eventType": "AddParticle", "tag": "pt" },
            { "floor": 1, "eventType": "AddText", "decText": "A\nB", "font": "Arial", "position": [0, 0] }
        ]
    })";
    const fs::path p = tmp_dir / "deco_alignment.adofai";
    GATE_CHECK(write_text_file(p, j_deco), "write deco_alignment");
    Chart ch;
    GATE_CHECK(load_or_build_chart(p.string(), ch), "load deco_alignment");
    GATE_CHECK(ch.settings.congrats_text == "Meta Congrats", "settings.congrats_text parsed");
    GATE_CHECK(ch.settings.disable_v15_features == 1, "version 13 default disableV15Features=true");
    GATE_CHECK(ch.settings.perfect_text == "Meta Perfect", "settings.perfect_text parsed");
    GATE_CHECK(ch.hud_text_events.size() == 2, "two SetDefaultText events");
    if (ch.hud_text_events.size() == 2) {
        const HudTextEv& h0 = ch.hud_text_events[0];
        const HudTextEv& h1 = ch.hud_text_events[1];
        GATE_CHECK(h0.has_congrats == 1 && h0.has_perfect == 1, "HudTextEv[0] both keys present");
        GATE_CHECK(h0.congrats_text == "Ev Congrats" && h0.perfect_text == "Ev Perfect", "HudTextEv[0] texts");
        GATE_CHECK(h1.has_congrats == 0 && h1.has_perfect == 1, "HudTextEv[1] only perfect key present");
    }
    bool found_particle = false, found_text = false;
    for (const auto& d : ch.decorations) {
        if (d.kind == 2) {
            found_particle = true;
            GATE_NEAR(d.p_life, 10.0f, 1e-6, "AddParticle missing particleLifetime -> 10s");
            GATE_NEAR(d.p_life_lo, 10.0f, 1e-6, "AddParticle lifetime lo 10s");
            GATE_NEAR(d.p_life_hi, 10.0f, 1e-6, "AddParticle lifetime hi 10s");
            GATE_NEAR(d.p_size, 1.0f, 1e-6, "AddParticle missing particleSize -> 100% = 1.0 world");
            GATE_NEAR(d.p_size_lo, 1.0f, 1e-6, "AddParticle size lo 100% = 1.0 world");
            GATE_NEAR(d.p_size_hi, 1.0f, 1e-6, "AddParticle size hi 100% = 1.0 world");
            GATE_CHECK(d.p_auto == 1, "AddParticle missing autoPlay -> true");
            GATE_NEAR(d.p_play_dur, 5.0f, 1e-6, "AddParticle missing playDuration -> 5");
            GATE_CHECK(d.p_loop == 1, "AddParticle missing loop -> true");
            GATE_NEAR(d.p_max, 1000.0f, 1e-6, "AddParticle missing maxParticles -> 1000");
        }
        if (d.kind == 1) {
            found_text = true;
            GATE_CHECK(d.font_id == 1, "AddText font Arial -> font_id 1");
            GATE_CHECK(d.text == "A\nB", "AddText keeps multiline text");
        }
    }
    GATE_CHECK(found_particle && found_text, "AddParticle + AddText decorations parsed");

    // 3. 6.746：VfxState 结算文案初值来自 settings；SetDefaultText 按原版 if/else 更新
    //    （ffxSetDefaultText.cs:139-148：两键都在只改 congrats，perfect 留原值/沿用）。 
    const int64_t t1 = ch.tiles[1].t_ns + 1000000LL;
    const int64_t t2 = ch.tiles[2].t_ns + 1000000LL;
    VfxState st{};
    eval_vfx(ch, t1, 0, ch.tiles.size(), 0, 0, 10, 10, st);
    GATE_CHECK(st.custom_congrats_text == "Ev Congrats", "VfxState congrats from both-key event");
    GATE_CHECK(st.custom_perfect_text == "Meta Perfect",
               "both-key event only changes congrats (perfect stays settings)");
    eval_vfx(ch, t2, 0, ch.tiles.size(), 0, 0, 10, 10, st);
    GATE_CHECK(st.custom_congrats_text == "Ev Congrats", "later perfect-only event keeps congrats");
    GATE_CHECK(st.custom_perfect_text == "Only Perfect", "perfect-only event updates perfect");

    // 4. 图片装饰补齐：Flash 缓动族、空 decorationImage 清图、零视差 parallaxOffset 门控、
    //    scaleMultiplier、syncFloorDepth、tag NO TAG、遮罩深度默认 -1、
    //    cropPivotOffset/Camera pivotOffset 归一化、遮罩双路径（现代 tagged alpha mask）。
    GATE_CHECK(parse_ease("Flash") == EaseType::Flash, "parse_ease Flash");
    GATE_CHECK(parse_ease("InFlash") == EaseType::InFlash, "parse_ease InFlash");
    GATE_CHECK(parse_ease("OutFlash") == EaseType::OutFlash, "parse_ease OutFlash");
    GATE_CHECK(parse_ease("InOutFlash") == EaseType::InOutFlash, "parse_ease InOutFlash");
    // DOTween SetEase(Ease) 把 defaultEaseOvershootOrAmplitude=1.70158 截断成 1（period=0），
    // Flash 族等价于 Linear / InQuad / OutQuad / InOutQuad。
    GATE_NEAR(eval_ease(EaseType::Flash, 0.25), 0.25, 1e-9, "Flash(0.25)=0.25");
    GATE_NEAR(eval_ease(EaseType::InFlash, 0.25), 0.0625, 1e-9, "InFlash=InQuad");
    GATE_NEAR(eval_ease(EaseType::OutFlash, 0.25), 0.4375, 1e-9, "OutFlash=OutQuad");
    GATE_NEAR(eval_ease(EaseType::InOutFlash, 0.25), 0.125, 1e-9, "InOutFlash=InOutQuad");

    const std::string j_img = R"({
        "angleData": [0, 0, 0],
        "settings": { "version": 19, "bpm": 120, "countdownTicks": 0, "separateCountdownTime": true,
                      "disableV15Features": false },
        "actions": [
            { "floor": 1, "eventType": "MoveDecorations", "tag": "", "duration": 0.01,
              "visible": false, "decorationImage": "", "relativeTo": "Camera",
              "positionOffset": [0, 0], "pivotOffset": [2, 3] },
            { "floor": 1, "eventType": "MoveDecorations", "tag": "keep", "duration": 0.01,
              "positionOffset": [0, 0], "parallaxOffset": [5, 6] },
            { "floor": 1, "eventType": "MoveDecorations", "tag": "cam", "duration": 0.01,
              "relativeTo": "Camera", "positionOffset": [0, 0], "pivotOffset": [2, 3] }
        ],
        "decorations": [
            { "floor": 1, "eventType": "AddDecoration", "decorationImage": "a.png", "tag": "",
              "position": [0, 0], "relativeTo": "Tile", "rotation": 0, "scale": [100, 100],
              "scaleMultiplier": 2, "cropPivotOffset": [50, 25], "tile": [1, 1],
              "parallax": [0, 0], "parallaxOffset": [20, 2], "depth": 10, "syncFloorDepth": true,
              "opacity": 100, "maskingType": "None" },
            { "floor": 1, "eventType": "AddDecoration", "decorationImage": "a.png", "tag": "keep",
              "position": [0, 0], "relativeTo": "Tile", "rotation": 0, "scale": [100, 100],
              "scaleMultiplier": 2, "tile": [1, 1], "parallax": [50, 50], "parallaxOffset": [4, 6],
              "depth": -2, "opacity": 100, "maskingType": "None" },
            { "floor": 1, "eventType": "AddDecoration", "decorationImage": "a.png", "tag": "cam",
              "position": [0, 0], "relativeTo": "Camera", "pivotOffset": [2, 3], "rotation": 0,
              "scale": [100, 100], "tile": [1, 1], "depth": -3, "opacity": 100, "maskingType": "None" },
            { "floor": 1, "eventType": "AddDecoration", "decorationImage": "b.png", "tag": "floor",
              "position": [0, 0], "relativeTo": "Tile", "rotation": 0, "scale": [100, 100],
              "tile": [1, 1], "depth": 12, "syncFloorDepth": true, "opacity": 100, "maskingType": "None" },
            { "floor": 1, "eventType": "AddDecoration", "decorationImage": "b.png", "tag": "m1",
              "position": [0, 0], "relativeTo": "Tile", "rotation": 0, "scale": [100, 100],
              "tile": [1, 1], "depth": 2, "opacity": 100, "maskingType": "Mask",
              "maskingTarget": "grp", "useMaskingDepth": true,
              "maskingFrontDepth": 5, "maskingBackDepth": 7 },
            { "floor": 1, "eventType": "AddDecoration", "decorationImage": "a.png", "tag": "grp",
              "position": [0, 0], "relativeTo": "Tile", "rotation": 0, "scale": [100, 100],
              "tile": [3, 4], "depth": 0, "opacity": 100, "maskingType": "VisibleInsideMask" }
        ]
    })";
    const fs::path pi = tmp_dir / "deco_image_gate.adofai";
    GATE_CHECK(write_text_file(pi, j_img), "write deco_image_gate");
    Chart ci;
    GATE_CHECK(load_or_build_chart(pi.string(), ci), "load deco_image_gate");
    GATE_CHECK(ci.settings.disable_v15_features == 0, "version 19 disableV15Features=false parsed");
    GATE_NEAR(ci.settings.tile_size, 1.5f, 1e-6, "Long tile_size=1.5");
    GATE_CHECK(ci.decorations.size() == 6, "six image decorations parsed");
    if (ci.decorations.size() == 6) {
        const Decoration& d0 = ci.decorations[0];
        GATE_CHECK(d0.tag == "NO TAG", "empty tag normalized to NO TAG");
        GATE_NEAR(d0.parallax_ox, 0.0f, 1e-6, "zero parallax ignores parallaxOffset.x");
        GATE_NEAR(d0.parallax_oy, 0.0f, 1e-6, "zero parallax ignores parallaxOffset.y");
        GATE_NEAR(d0.scale_mul, 2.0f, 1e-6, "scaleMultiplier parsed");
        GATE_NEAR(d0.crop_pivot_x, 50.0f / 150.0f, 1e-5, "AddDecoration cropPivotOffset.x / (100*tileSize)");
        GATE_NEAR(d0.crop_pivot_y, 25.0f / 150.0f, 1e-5, "AddDecoration cropPivotOffset.y / (100*tileSize)");
        GATE_CHECK(d0.sync_floor_depth == 1, "syncFloorDepth parsed on image deco");
        GATE_CHECK(d0.mask_front_depth == -1 && d0.mask_back_depth == -1,
                   "AddDecoration missing maskingFront/BackDepth default -1");
        const Decoration& d1 = ci.decorations[1];
        GATE_NEAR(d1.parallax_ox, 4.0f, 1e-6, "nonzero parallax keeps parallaxOffset.x");
        GATE_NEAR(d1.parallax_oy, 6.0f, 1e-6, "nonzero parallax keeps parallaxOffset.y");
        const Decoration& d2 = ci.decorations[2];
        GATE_NEAR(d2.pivot_x, 2.0f, 1e-6, "AddDecoration Camera pivotOffset.x is raw grid units");
        GATE_NEAR(d2.pivot_y, 3.0f, 1e-6, "AddDecoration Camera pivotOffset.y is raw grid units");
        const Decoration& d4 = ci.decorations[4];
        GATE_CHECK(d4.mask_target_tag == "grp", "maskingTarget parsed");
    }
    const int64_t ti_eval = ci.tiles[1].t_ns + 100000000LL;
    VfxState sti{};
    eval_vfx(ci, ti_eval, 0, ci.tiles.size(), 0, 0, 10, 10, sti);
    GATE_CHECK(sti.mask_modern == 1, "v19 tagged mask enters modern alpha-mask path");
    auto find_work = [&](uint32_t orig_idx) -> const VfxState::DecoWork* {
        for (const auto& w : sti.work_decos) if (w.orig_idx == orig_idx) return &w;
        return nullptr;
    };
    if (ci.decorations.size() == 6) {
        const auto* w0 = find_work(0);
        GATE_CHECK(w0 != nullptr, "NO TAG deco present in work");
        if (w0) {
            GATE_CHECK(w0->image_id == -1, "MoveDecorations empty decorationImage clears sprite");
            GATE_CHECK(w0->visible == 0, "empty-tag MoveDecorations targets NO TAG deco");
            GATE_NEAR(w0->pivot_x, 2.0f * 1.5f, 1e-5, "MoveDecorations Camera pivotOffset.x * tile_size");
            GATE_NEAR(w0->pivot_y, 3.0f * 1.5f, 1e-5, "MoveDecorations Camera pivotOffset.y * tile_size");
        }
        const auto* w1 = find_work(1);
        if (w1) {
            GATE_NEAR(w1->parallax_ox, 5.0f, 1e-5, "MoveDecorations parallaxOffset applies even if parallax was nonzero");
            GATE_NEAR(w1->parallax_oy, 6.0f, 1e-5, "MoveDecorations parallaxOffset.y applies");
        }
        const auto* w2 = find_work(2);
        if (w2) {
            GATE_NEAR(w2->pivot_x, 2.0f * 1.5f, 1e-5, "MoveDecorations Camera pivot x scaled at runtime");
            GATE_NEAR(w2->pivot_y, 3.0f * 1.5f, 1e-5, "MoveDecorations Camera pivot y scaled at runtime");
        }
        auto find_item = [&](std::string_view tag) -> const DecoRenderItem* {
            for (const auto& it : sti.fg_decos) if (it.tag == tag) return &it;
            for (const auto& it : sti.bg_decos) if (it.tag == tag) return &it;
            return nullptr;
        };
        const DecoRenderItem* keep = find_item("keep");
        GATE_CHECK(keep != nullptr, "keep deco rendered");
        if (keep) GATE_NEAR(keep->scale_x, 2.0f, 1e-5, "scaleMultiplier applied to render scale.x");
        const DecoRenderItem* floor_item = find_item("floor");
        GATE_CHECK(floor_item != nullptr, "syncFloorDepth deco routed to fg bucket");
        bool floor_in_fg = false;
        for (const auto& it : sti.fg_decos) if (it.tag == "floor") floor_in_fg = true;
        GATE_CHECK(floor_in_fg, "syncFloorDepth deco not in bg bucket");
        const DecoRenderItem* grp = find_item("grp");
        GATE_CHECK(grp != nullptr, "masked consumer rendered");
        if (grp) GATE_CHECK(grp->tile_x == 1.0f && grp->tile_y == 1.0f,
                             "modern masked consumer tile forced to (1,1)");
        GATE_CHECK(sti.mask_decos.size() == 1, "mask deco collected");
    }
}

static void test_event_parity_6757(const fs::path& tmp_dir) {
    // 1. MoveDecorations manual-only (TFX_MOVE_DECO) + Kill(complete:true) overlap,
    //    ScalePlanets repeat + capture, ScaleRadius/Checkpoint capture, empty-tag RepeatEvents skipping SetHitsound
    {
        const fs::path p = tmp_dir / "parity_6757_1.adofai";
        const std::string json = R"({
            "angleData": [0, 0, 0, 0, 0, 0, 0, 0],
            "settings": { "version": 17, "bpm": 120.0, "countdownTicks": 0 },
            "decorations": [
                { "floor": 1, "eventType": "AddDecoration", "tag": "box", "position": [0, 0], "scale": [100, 100] }
            ],
            "actions": [
                { "floor": 1, "eventType": "SetConditionalEvents", "perfectTag": "go", "lossTag": "NONE", "onCheckpointTag": "NONE" },
                { "floor": 1, "eventType": "MoveDecorations", "tag": "box", "duration": 2, "positionOffset": [10, 0], "eventTag": "go" },
                { "floor": 1, "eventType": "MoveDecorations", "tag": "box", "duration": 2, "angleOffset": 180, "positionOffset": [20, 5], "eventTag": "go" },
                { "floor": 2, "eventType": "ScalePlanets", "duration": 1, "targetPlanet": "Both", "scale": 200, "eventTag": "sp_rep" },
                { "floor": 2, "eventType": "RepeatEvents", "repeatType": "Beat", "repetitions": 2, "interval": 1, "tag": "sp_rep" },
                { "floor": 2, "eventType": "ScalePlanets", "duration": 1, "targetPlanet": "Both", "scale": 150, "eventTag": "sp_cond" },
                { "floor": 2, "eventType": "ScaleRadius", "scale": 150, "eventTag": "sr" },
                { "floor": 2, "eventType": "Checkpoint", "tileOffset": 0, "eventTag": "cp" },
                { "floor": 2, "eventType": "SetConditionalEvents", "perfectTag": "sr", "earlyPerfectTag": "cp", "latePerfectTag": "sp_cond", "lossTag": "NONE", "onCheckpointTag": "NONE" },
                { "floor": 4, "eventType": "SetHitsound", "hitsound": "Kick" },
                { "floor": 4, "eventType": "RepeatEvents", "repeatType": "Beat", "repetitions": 2, "interval": 1, "tag": "" }
            ]
        })";
        GATE_CHECK(write_text_file(p, json), "write parity_6757_1.adofai");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c), "load parity_6757_1");
        GATE_CHECK(c.move_deco_events.size() == 2 && c.move_deco_events[0].manual_only && c.move_deco_events[1].manual_only,
                   "MoveDecorations captured by SetConditionalEvents are manual_only");
        GATE_CHECK(c.checkpoints.size() == 1 && c.checkpoints[0].manual_only,
                   "Checkpoint captured by SetConditionalEvents is manual_only");
        GATE_CHECK(c.scale_radius_events.size() == 1 && !c.scale_radius_events[0].manual_only,
                   "ScaleRadius is static-only and not captured as manual_only");
        int sp_man = 0, sp_tl = 0;
        for (const auto& sp : c.scale_planet_events) {
            if (sp.manual_only) ++sp_man; else ++sp_tl;
        }
        GATE_CHECK(sp_tl == 3 && sp_man == 1,
                   "ScalePlanets expanded by RepeatEvents (3) + conditional captured (1 manual_only)");
        GATE_CHECK(c.hitsound_events.size() == 1,
                   "empty-tag RepeatEvents does not expand SetHitsound");

        // Trigger MoveDecorations via conditional autoplay at tile 1 -> overlapping Kill(complete:true)
        VfxState st{};
        const int64_t t1 = c.tiles[1].t_ns;
        dispatch_cond_events(c, t1, st, true);
        eval_vfx(c, t1 + 1000000000LL, 0, c.tiles.size(), 0, 0, 10, 10, st);
        GATE_CHECK(st.work_decos.size() == 1, "work_decos has 1 box");
        if (!st.work_decos.empty()) {
            // First MoveDecorations (+10, 0) was Kill(complete:true) when second fired at +0.5s;
            // second MoveDecorations (+20, +5) is halfway at +1.0s (dur=1.0s, started at +0.5s -> prog=0.5 -> x=15.0, y=2.5)
            GATE_NEAR(st.work_decos[0].pos_x, 15.0f, 1e-4, "MoveDecorations Kill(complete:true) preserves first target pos_x");
            GATE_NEAR(st.work_decos[0].pos_y, 2.5f, 1e-4, "second MoveDecorations animates pos_y");
        }
        // Check that captured Checkpoint didn't fire on timeline at floor 2
        eval_vfx(c, c.tiles[2].t_ns + 10000000LL, 0, c.tiles.size(), 0, 0, 10, 10, st);
        GATE_CHECK(st.checkpoint_advance < 0, "manual_only Checkpoint does not advance on timeline");
    }

    // 2. SetConditionalEvents: same-floor isolation, exact multi-word tag "a b", explicit "", autoplay per-tile & NONE, checkpoint backtrack + oncp
    {
        const fs::path p = tmp_dir / "parity_6757_2.adofai";
        const std::string json = R"({
            "angleData": [0, 0, 0, 0, 0, 0],
            "settings": { "version": 17, "bpm": 120.0, "countdownTicks": 0 },
            "actions": [
                { "floor": 1, "eventType": "SetConditionalEvents", "perfectTag": "a b", "hitTag": "", "earlyPerfectTag": "", "lossTag": "NONE", "onCheckpointTag": "cp_go" },
                { "floor": 1, "eventType": "Flash", "plane": "Foreground", "startColor": "ff0000ff", "endColor": "ff0000ff", "startOpacity": 100, "endOpacity": 100, "duration": 1, "eventTag": "a b" },
                { "floor": 1, "eventType": "Flash", "plane": "Background", "startColor": "00ff00ff", "endColor": "00ff00ff", "startOpacity": 80, "endOpacity": 80, "duration": 1, "eventTag": "" },
                { "floor": 1, "eventType": "Flash", "plane": "Foreground", "startColor": "0000ffff", "endColor": "0000ffff", "startOpacity": 50, "endOpacity": 50, "duration": 1, "eventTag": "cp_go" },
                { "floor": 2, "eventType": "Flash", "plane": "Foreground", "startColor": "ffffffff", "endColor": "ffffffff", "startOpacity": 40, "endOpacity": 40, "duration": 1, "eventTag": "a b" },
                { "floor": 3, "eventType": "SetConditionalEvents", "perfectTag": "NONE", "lossTag": "NONE", "onCheckpointTag": "NONE" }
            ]
        })";
        GATE_CHECK(write_text_file(p, json), "write parity_6757_2.adofai");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c), "load parity_6757_2");
        GATE_CHECK(c.cond_events.size() == 2, "2 SetConditionalEvents loaded");
        GATE_CHECK(c.cond_events[0].early.empty(), "explicit empty earlyPerfectTag preserved");
        GATE_CHECK(c.flash_events.size() == 4 && c.flash_events[0].manual_only && c.flash_events[1].manual_only &&
                   c.flash_events[2].manual_only && !c.flash_events[3].manual_only,
                   "same-floor isolation: floor 2 'a b' stays on timeline, floor 1 slots captured");

        VfxState st{};
        // Trigger floor 1 exact multi-word tag "a b" -> fires only floor 1 Flash (fg red), not floor 2
        trigger_cond_tag(c, 1, "a b", c.tiles[1].t_ns, st, true);
        GATE_CHECK(st.one_shots.size() == 1, "exact multi-word tag 'a b' fires only same-floor match");
        // Explicit empty slot "" fires same-floor empty-tag Flash
        const std::string* ep_tag = cond_slot_tag(c, 1, 2, st); // EarlyPerfect
        GATE_CHECK(ep_tag != nullptr && ep_tag->empty(), "explicit empty earlyPerfectTag returns non-null empty tag");
        if (ep_tag) trigger_cond_tag(c, 1, *ep_tag, c.tiles[1].t_ns, st, true);
        GATE_CHECK(st.one_shots.size() == 2, "empty slot fires same-floor empty-tag Flash");

        // Autoplay per-tile + NONE silence at floor 3
        VfxState st_auto{};
        dispatch_cond_events(c, c.tiles[3].t_ns + 1000000LL, st_auto, true);
        // Tiles 1 and 2 fire floor 1's perfectTag ("a b"), tile 3 switches to NONE and stays silent
        GATE_CHECK(st_auto.one_shots.size() == 2, "autoplay dispatches per-tile perfectTag until NONE");

        // Checkpoint backtrack & oncp replay
        VfxState st_cp{};
        st_cp.cond_floor_active = 1; // at floor 3
        sync_cond_on_checkpoint(c, 2, st_cp);
        GATE_CHECK(st_cp.cond_floor_active == 0, "sync_cond_on_checkpoint backtracks active cond floor");
        GATE_CHECK(st_cp.cond_oncp_floor == 1 && st_cp.cond_oncp_tag == "cp_go", "sync_cond_on_checkpoint arms oncp");
        dispatch_oncp_events(c, c.tiles[1].t_ns, st_cp);
        GATE_CHECK(st_cp.one_shots.size() == 1, "dispatch_oncp_events fires oncp at event_t_ns");
    }

    // 3. hitboxEventTag (all event types manual + multi-token) + HitboxDetectTarget.Decoration
    //    + AddParticle.emissionRate [10,30] + SetParticle multi-tag & new fields
    {
        const fs::path p = tmp_dir / "parity_6757_3.adofai";
        const std::string json = R"({
            "angleData": [0, 0, 0, 0],
            "settings": { "version": 17, "bpm": 120.0, "countdownTicks": 0 },
            "decorations": [
                {
                    "floor": 1, "eventType": "AddDecoration", "tag": "det", "position": [0, 0], "scale": [200, 200],
                    "hitbox": "Event", "hitboxDetectTarget": "Decoration", "hitboxDecoTag": "tgt",
                    "hitboxTriggerType": "Once", "hitboxEventTag": "hb1 hb2"
                },
                {
                    "floor": 1, "eventType": "AddDecoration", "tag": "tgt", "position": [0, 0], "scale": [200, 200]
                },
                {
                    "floor": 1, "eventType": "AddParticle", "tag": "pa pb", "position": [0, 0],
                    "emissionRate": [10, 30], "autoPlay": true
                }
            ],
            "actions": [
                { "floor": 1, "eventType": "CustomBackground", "color": "123456ff", "eventTag": "hb1" },
                { "floor": 1, "eventType": "RecolorTrack", "startTile": [0, "ThisTile"], "endTile": [0, "ThisTile"], "trackColor": "00ff00ff", "eventTag": "hb2" },
                { "floor": 1, "eventType": "SetFilterAdvanced", "enabled": true, "filter": "Blur", "targetType": "Camera", "intensity": 50, "eventTag": "hb1" },
                {
                    "floor": 2, "eventType": "SetParticle", "tag": "pb", "targetMode": "Start",
                    "particleLifetime": [0.5, 1.5], "arcMode": "PingPong",
                    "velocityLimitOverLifetime": [25, 75],
                    "colorOverLifetime": { "alphaKeys": [{"time": 0, "alpha": 1}, {"time": 1, "alpha": 0}], "colorKeys": [] }
                },
                { "floor": 1, "eventType": "Bloom", "enabled": true, "intensity": 200, "threshold": 40, "duration": 1 },
                { "floor": 2, "eventType": "Bloom", "enabled": false, "intensity": 300, "threshold": 60, "duration": 1 }
            ]
        })";
        GATE_CHECK(write_text_file(p, json), "write parity_6757_3.adofai");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c), "load parity_6757_3");
        GATE_CHECK(c.has_deco_hitboxes, "has_deco_hitboxes set for HitboxDetectTarget.Decoration");
        GATE_CHECK(c.bg_color_events.size() == 1 && c.bg_color_events[0].manual_only, "hitboxEventTag marks CustomBackground manual_only");
        GATE_CHECK(c.manual_recolor_events.size() == 1 && c.recolor_track_events.empty(),
                   "hitboxEventTag moves RecolorTrack to manual_recolor_events");
        GATE_CHECK(c.manual_filter_events.size() == 1 && c.filter_events.empty(),
                   "hitboxEventTag moves SetFilterAdvanced to manual_filter_events");
        GATE_CHECK(c.decorations.size() == 3 && std::abs(c.decorations[2].p_rate - 20.0f) < 1e-4f,
                   "AddParticle.emissionRate [10,30] averages to 20");
        GATE_CHECK(!c.decorations[2].p_arcmode_evs.empty() && c.decorations[2].p_arcmode_evs[0].val == 3,
                   "SetParticle multi-tag 'pb' matches deco 'pa pb' and sets arcMode PingPong");
        GATE_CHECK(!c.decorations[2].p_colover_evs.empty(), "SetParticle colorOverLifetime baked");
        GATE_CHECK(!c.decorations[2].p_twens.empty(), "SetParticle particleLifetime/velocityLimitOverLifetime baked");

        VfxState st{};
        eval_vfx(c, c.tiles[1].t_ns, 0, c.tiles.size(), 0, 0, 10, 10, st);
        const double px[3] = {100.0, 100.0, 100.0}, py[3] = {100.0, 100.0, 100.0};
        const bool killed = eval_planet_hitboxes(c, c.tiles[1].t_ns, 1.0, false, 0, 0, 10, 10,
                                                 px, py, 0x3u, 0, nullptr, st);
        GATE_CHECK(!killed, "Decoration hitbox Event does not kill");
        GATE_CHECK(st.manual_bgs.size() == 1 && st.manual_recolors.size() == 1 && st.manual_filters.size() == 1,
                   "Decoration hitbox triggers multi-token hb1 hb2 manual replay");

        // Bloom enabled:false preserves threshold/color targets and outputs 0 intensity
        eval_vfx(c, c.tiles[2].t_ns + 600000000LL, 0, c.tiles.size(), 0, 0, 10, 10, st);
        GATE_NEAR(st.bloom_intensity, 0.0f, 1e-5, "Bloom enabled:false outputs 0 intensity");
        GATE_NEAR(st.bloom_threshold, 0.6f, 1e-4, "Bloom enabled:false keeps target threshold");
    }

    // 4. AutoPlayTiles (safetyTiles + auto) & Multitap (taps:2 + multitap_hit_once)
    {
        const fs::path p = tmp_dir / "parity_6757_4.adofai";
        const std::string json = R"({
            "angleData": [0, 0, 0, 0, 0, 0],
            "settings": { "version": 17, "bpm": 120.0, "countdownTicks": 0 },
            "actions": [
                { "floor": 1, "eventType": "AutoPlayTiles", "enabled": true, "safetyTiles": true },
                { "floor": 2, "eventType": "AutoPlayTiles", "enabled": false, "safetyTiles": true },
                { "floor": 3, "eventType": "AutoPlayTiles", "enabled": false, "safetyTiles": false },
                { "floor": 2, "eventType": "Multitap", "taps": 2 }
            ]
        })";
        GATE_CHECK(write_text_file(p, json), "write parity_6757_4.adofai");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c), "load parity_6757_4");
        GATE_CHECK((c.tile_auto_flag(1) & 1u) != 0 && (c.tile_auto_flag(2) & 1u) == 0,
                   "AutoPlayTiles enabled/disabled per-tile flags");
        GATE_CHECK((c.tile_auto_flag(2) & 2u) != 0 && (c.tile_auto_flag(3) & 2u) == 0,
                   "AutoPlayTiles safetyTiles flag");
        GATE_CHECK(c.tile_taps_needed(2) == 2, "Multitap taps=2 on tile 2");

        ho::flow::Flow fl;
        fl.attach(&c);
        fl.begin();
        // Advance past tile 1 (auto) -> lands on tile 2 (Multitap taps=2, safetyTiles=true)
        fl.tick(static_cast<double>(c.tiles[1].t_ns) * 1e-9 + 0.01, 0.01, 0.01);
        GATE_CHECK(fl.current_seq() == 1 && fl.next_tile() == 2, "AutoPlayTiles auto-hits tile 1");
        const double t2 = static_cast<double>(c.tiles[2].t_ns) * 1e-9;
        const auto p1 = fl.press(t2, 0, 'A');
        GATE_CHECK(p1.counted && !p1.advanced, "Multitap taps=2 first press does not advance");
        const auto p2 = fl.press(t2, 0, 'S');
        GATE_CHECK(p2.counted && p2.advanced && fl.next_tile() == 3, "Multitap taps=2 second press advances");
        // Missing tile 3 with safetyTiles on current_seq==2 does not kill
        fl.tick(static_cast<double>(c.tiles[3].t_ns) * 1e-9 + 0.5, 0.5, 0.5);
        GATE_CHECK(fl.state() == ho::flow::State::kPlayerControl, "safetyTiles prevents death on miss");

        // multitap_hit_once = true advances in 1 hit
        ho::flow::Settings fs2{};
        fs2.multitap_hit_once = true;
        fl.set_settings(fs2);
        fl.begin();
        fl.tick(static_cast<double>(c.tiles[1].t_ns) * 1e-9 + 0.01, 0.01, 0.01);
        const auto p_once = fl.press(t2, 0, 'A');
        GATE_CHECK(p_once.counted && p_once.advanced, "multitap_hit_once advances in 1 hit");
    }

    // 5. Parser & legacy migrations: key-order independence, AddDecoration/AddText in actions,
    //    OOR floor discard vs decorations -1, legacyFlash/legacyTween, v7 enabled->active,
    //    v9..16 Pause/FreeRoam, unscaledSize, failHitbox, parallax fallback, v<=12 scrLockToCamera
    {
        const fs::path p = tmp_dir / "parity_6757_5.adofai";
        const std::string json = R"({
            "angleData": [0, 180, 0, 0],
            "settings": {
                "version": 12, "bpm": 120.0, "countdownTicks": 0,
                "legacyFlash": true, "legacyTween": true,
                "bgDisplayMode": "Unscaled", "unscaledSize": 250
            },
            "decorations": [
                { "floor": -1, "eventType": "AddDecoration", "decorationImage": "a.png", "depth": 3, "failHitbox": "Enabled" },
                { "floor": 1, "eventType": "AddText", "decText": "hi", "depth": -1 },
                { "floor": 1, "eventType": "AddDecoration", "decorationImage": "off.png", "enabled": false },
                { "floor": 1, "eventType": "AddDecoration", "decorationImage": "cam.png", "components": "\"scrLockToCamera\":{\"lockRot\":true,\"lockScale\":true,\"lockPos\":true}" }
            ],
            "actions": [
                { "pivotOffset": [4, 5], "floor": 1, "eventType": "MoveDecorations", "tag": "t" },
                { "targetPlanet": "Both", "floor": 1, "eventType": "ScalePlanets", "scale": 150 },
                { "floor": 1, "eventType": "AddText", "decText": "act_txt", "depth": 4 },
                { "floor": 99, "eventType": "Flash", "plane": "Foreground", "startOpacity": 50, "endOpacity": 50, "duration": 1 },
                { "floor": 1, "eventType": "Pause", "duration": 2 },
                { "floor": 2, "eventType": "FreeRoam", "duration": 3.5 }
            ]
        })";
        GATE_CHECK(write_text_file(p, json), "write parity_6757_5.adofai");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c), "load parity_6757_5");
        GATE_CHECK(c.settings.legacy_flash == 1 && c.settings.legacy_tween == 1, "legacyFlash & legacyTween parsed");
        GATE_NEAR(c.settings.bg_scaling_set, 2.5f, 1e-4, "unscaledSize 250 -> bg_scaling_set 2.5");
        GATE_CHECK(c.flash_events.empty(), "out-of-range floor=99 Flash discarded from actions");
        GATE_CHECK(c.decorations.size() == 4, "v7 enabled:false dropped, floor=-1 kept, AddText from actions kept");
        if (c.decorations.size() == 4) {
            GATE_CHECK(c.decorations[0].floor == -1 && c.decorations[0].hitbox_type == 1 &&
                       c.decorations[0].parallax_x == 3.0f,
                       "decorations[0]: floor=-1, failHitbox='Enabled'->Kill, parallax fallback=3");
            GATE_CHECK(c.decorations[1].parallax_x == 0.0f && c.decorations[1].parallax_y == 0.0f,
                       "depth=-1 parallax fallback clamps to 0");
            GATE_CHECK(c.decorations[2].lock_rot == 1 && c.decorations[2].lock_scale == 1 &&
                       std::abs(c.decorations[2].scale_mul - 100.0f / 240.0f) < 1e-4f &&
                       c.decorations[2].parallax_x == 100.0f,
                       "v<=12 scrLockToCamera migrates lockRot/lockScale/lockPos");
            GATE_CHECK(c.decorations[3].kind == 1 && c.decorations[3].parallax_x == 4.0f,
                       "AddText from actions parsed with parallax fallback=4");
        }
        GATE_CHECK(c.move_deco_events.size() == 1 && (c.move_deco_events[0].mask & (1u << 18)) != 0 &&
                   std::abs(c.move_deco_events[0].pivot_x - 4.0f) < 1e-4f,
                   "actions key-order independence: pivotOffset before eventType");
        GATE_CHECK(c.scale_planet_events.size() == 1 && c.scale_planet_events[0].target == 0,
                   "targetPlanet:'Both' normalized to All (0)");
        // v12 migration: floor 1 has angleData 0->180 (turnaround), Pause duration 2 -> 1;
        // floor 2 FreeRoam 3.5 -> integer 3 (extra_beats=2.0) + Pause 0.5 -> tile 2 extra_beats == 2.5
        GATE_CHECK(c.tiles.size() > 2 && std::abs(c.tiles[1].extra_beats - 1.0f) < 1e-4f &&
                   std::abs(c.tiles[2].extra_beats - 2.5f) < 1e-4f,
                   "v12 Pause turnaround & FreeRoam fractional split migrated");
    }
}

static void test_event_parity_6758(const fs::path& tmp_dir) {
    // 1. Chronological merge of manual replay + timeline across all 8 channels + TFX_CHECKPOINT flash
    {
        const fs::path p = tmp_dir / "parity_6758_merge.adofai";
        const std::string json = R"({
            "angleData": [0, 0, 0, 0, 0, 0, 0, 0],
            "settings": { "version": 17, "bpm": 120.0, "countdownTicks": 0 },
            "decorations": [
                { "floor": 1, "eventType": "AddDecoration", "tag": "d1", "position": [0, 0] },
                { "floor": 1, "eventType": "AddText", "tag": "t1", "decText": "init" },
                { "floor": 1, "eventType": "AddObject", "tag": "o1", "objectType": "Floor", "trackColor": "111111" }
            ],
            "actions": [
                { "floor": 1, "eventType": "SetConditionalEvents", "perfectTag": "man", "lossTag": "NONE", "onCheckpointTag": "NONE" },
                { "floor": 1, "eventType": "Flash", "duration": 0, "plane": "Foreground", "startColor": "00ff00", "endColor": "00ff00", "startOpacity": 50, "endOpacity": 50, "eventTag": "man" },
                { "floor": 1, "eventType": "HallOfMirrors", "enabled": true, "eventTag": "man" },
                { "floor": 1, "eventType": "ScalePlanets", "duration": 0, "targetPlanet": "FirePlanet", "scale": 200, "eventTag": "man" },
                { "floor": 1, "eventType": "MoveTrack", "duration": 0, "startTile": [2, "Start"], "endTile": [2, "Start"], "positionOffset": [5, 0], "eventTag": "man" },
                { "floor": 1, "eventType": "RecolorTrack", "duration": 0, "startTile": [2, "Start"], "endTile": [2, "Start"], "trackColor": "00ff00", "eventTag": "man" },
                { "floor": 1, "eventType": "MoveDecorations", "tag": "d1", "duration": 0, "positionOffset": [5, 0], "eventTag": "man" },
                { "floor": 1, "eventType": "SetText", "tag": "t1", "decText": "manual", "eventTag": "man" },
                { "floor": 1, "eventType": "SetDefaultText", "duration": 0, "levelTitleText": "ManualTitle", "eventTag": "man" },
                { "floor": 1, "eventType": "SetObject", "tag": "o1", "trackColor": "00ff00", "eventTag": "man" },
                { "floor": 1, "eventType": "Checkpoint", "tileOffset": 0, "eventTag": "man" },
                { "floor": 3, "eventType": "Flash", "duration": 0, "plane": "Foreground", "startColor": "0000ff", "endColor": "0000ff", "startOpacity": 80, "endOpacity": 80 },
                { "floor": 3, "eventType": "HallOfMirrors", "enabled": false },
                { "floor": 3, "eventType": "ScalePlanets", "duration": 0, "targetPlanet": "FirePlanet", "scale": 300 },
                { "floor": 3, "eventType": "MoveTrack", "duration": 0, "startTile": [2, "Start"], "endTile": [2, "Start"], "positionOffset": [9, 0] },
                { "floor": 3, "eventType": "RecolorTrack", "duration": 0, "startTile": [2, "Start"], "endTile": [2, "Start"], "trackColor": "0000ff" },
                { "floor": 3, "eventType": "MoveDecorations", "tag": "d1", "duration": 0, "positionOffset": [9, 0] },
                { "floor": 3, "eventType": "SetText", "tag": "t1", "decText": "later_tl" },
                { "floor": 3, "eventType": "SetDefaultText", "duration": 0, "levelTitleText": "LaterTL" },
                { "floor": 3, "eventType": "SetObject", "tag": "o1", "trackColor": "0000ff" }
            ]
        })";
        GATE_CHECK(write_text_file(p, json), "write parity_6758_merge.adofai");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c), "load parity_6758_merge");

        VfxState st{};
        const int64_t t1 = c.tiles[1].t_ns;
        dispatch_cond_events(c, t1, st, true);
        // At t1 + 50ms: manual events are active (and TFX_CHECKPOINT flashes white)
        eval_vfx(c, t1 + 50000000LL, 0, c.tiles.size(), 0, 0, 10, 10, st);
        GATE_CHECK(st.fg_flash[1] > 0.9f && std::abs(st.fg_flash[3] - 0.5f) < 1e-3f, "manual Flash active at t1+50ms");
        GATE_CHECK(st.hall_of_mirrors, "manual HallOfMirrors active at t1+50ms");
        GATE_NEAR(st.planet_scale[0], 2.0f, 1e-3, "manual ScalePlanets=2.0 at t1+50ms");
        GATE_CHECK(st.extra_flash[3] > 0.1f, "manual TFX_CHECKPOINT produces extra_flash");

        // At t3 + 50ms: later timeline events (floor 3) MUST win over earlier manual events (floor 1)!
        const int64_t t3 = c.tiles[3].t_ns + 50000000LL;
        eval_vfx(c, t3, 0, c.tiles.size(), 0, 0, 10, 10, st);
        GATE_CHECK(st.fg_flash[2] > 0.9f && std::abs(st.fg_flash[3] - 0.8f) < 1e-3f, "later timeline Flash overrides earlier manual");
        GATE_CHECK(!st.hall_of_mirrors, "later timeline HallOfMirrors overrides earlier manual");
        GATE_NEAR(st.planet_scale[0], 3.0f, 1e-3, "later timeline ScalePlanets overrides earlier manual");
        const TileMoveEval tm2 = eval_tile_move_vfx(st, 2, 1.0f, 1.0f);
        GATE_NEAR(tm2.dx, 9.0, 1e-3, "later timeline MoveTrack overrides earlier manual");
        GATE_CHECK(!st.active_recolors.empty() && st.active_recolors.back().color == 0xFFFF0000u,
                   "later timeline RecolorTrack overrides earlier manual");
        const VfxState::DecoWork* d1_w = nullptr;
        const VfxState::DecoWork* t1_w = nullptr;
        for (const auto& w : st.work_decos) {
            if (w.tag == "d1") d1_w = &w;
            if (w.tag == "t1") t1_w = &w;
        }
        GATE_CHECK(d1_w && std::abs(d1_w->pos_x - 9.0f) < 1e-3f,
                   "later timeline MoveDecorations overrides earlier manual");
        GATE_CHECK(t1_w && t1_w->text_ptr && *t1_w->text_ptr == "later_tl",
                   "later timeline SetText overrides earlier manual");
        GATE_CHECK(st.hud_title.text == "LaterTL", "later timeline SetDefaultText overrides earlier manual");
        GATE_CHECK(st.obj_states.size() >= 3 && st.obj_states[2].color == 0xFFFF0000u,
                   "later timeline SetObject overrides earlier manual");
    }

    // 2. Unconditional legacy* version overrides & AddObject(Planet) legacyTween depth
    {
        const fs::path p = tmp_dir / "parity_6758_legacy.adofai";
        const std::string json = R"({
            "angleData": [0, 0, 0],
            "settings": { "version": 3, "bpm": 120.0, "legacyFlash": false, "legacyCamRelativeTo": false, "legacyTween": false },
            "decorations": [
                { "floor": 0, "eventType": "AddObject", "objectType": "Planet", "depth": 5 }
            ]
        })";
        GATE_CHECK(write_text_file(p, json), "write parity_6758_legacy.adofai");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c), "load parity_6758_legacy");
        GATE_CHECK(c.settings.legacy_flash && c.settings.legacy_cam_relative_to && c.settings.legacy_tween,
                   "version < 4/11/14 unconditionally forces legacy* true");
        VfxState st{};
        eval_vfx(c, 0, 0, c.tiles.size(), 0, 0, 10, 10, st);
        GATE_CHECK(st.obj_planets.size() == 1 && st.obj_planets[0].depth == 0,
                   "AddObject(Planet) keeps depth=0 when legacyTween=true");
    }

    // 3. AutoPlayTiles (hitMarginLimit + showStatusText) & Multitap flash
    {
        const fs::path p = tmp_dir / "parity_6758_ap_mt.adofai";
        const std::string json = R"({
            "angleData": [0, 0, 0, 0, 0],
            "settings": { "version": 17, "bpm": 120.0, "countdownTicks": 0 },
            "actions": [
                { "floor": 1, "eventType": "AutoPlayTiles", "enabled": true, "safetyTiles": true, "showStatusText": true },
                { "floor": 2, "eventType": "AutoPlayTiles", "enabled": false, "safetyTiles": true, "showStatusText": false },
                { "floor": 2, "eventType": "Multitap", "taps": 3 }
            ]
        })";
        GATE_CHECK(write_text_file(p, json), "write parity_6758_ap_mt.adofai");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c), "load parity_6758_ap_mt");

        ho::flow::Flow flow;
        flow.attach(&c);
        ho::flow::Settings fs_lim;
        fs_lim.hit_margin_limit = 1; // NoMiss
        flow.set_settings(fs_lim);
        flow.begin();
        GATE_CHECK(flow.show_auto_status(), "show_auto_status true on AutoPlayTiles(enabled+showStatusText)");
        flow.tick(static_cast<double>(c.tiles[1].t_ns) * 1e-9 + 0.01, 0.01);
        GATE_CHECK(flow.current_seq() == 1, "AutoPlayTiles auto-hits floor 1");
        GATE_CHECK(!flow.curr_tile_safe(), "safetyTiles disabled when hit_margin_limit != 0");

        const double t2 = static_cast<double>(c.tiles[2].t_ns) * 1e-9;
        auto pr1 = flow.press(t2);
        GATE_CHECK(pr1.counted && !pr1.advanced && flow.taps_on_floor() == 1, "Multitap 1st tap increments counter");
        GATE_NEAR(flow.multitap_flash_sec(), t2, 1e-6, "Multitap 1st tap records flash timestamp");
    }

    // 4. Full FreeRoam (FreeRoam + FreeRoamTwirl + FreeRoamRemove + FreeRoamWarning)
    {
        const fs::path p = tmp_dir / "parity_6758_freeroam.adofai";
        const std::string json = R"({
            "angleData": [0, 0, 0, 0],
            "settings": { "version": 17, "bpm": 120.0, "countdownTicks": 0 },
            "actions": [
                { "floor": 1, "eventType": "FreeRoam", "duration": 8, "size": [3, 3], "positionOffset": [-1, -1], "outTime": 2, "outEase": "OutQuad", "outCam": true },
                { "floor": 1, "eventType": "FreeRoamTwirl", "position": [2, 1] },
                { "floor": 1, "eventType": "FreeRoamRemove", "position": [0, 1], "size": [1, 1] },
                { "floor": 1, "eventType": "FreeRoamWarning", "position": [1, 2] }
            ]
        })";
        GATE_CHECK(write_text_file(p, json), "write parity_6758_freeroam.adofai");
        Chart c;
        GATE_CHECK(load_or_build_chart(p.string(), c), "load parity_6758_freeroam");
        GATE_CHECK(c.freeroam_regions.size() == 1 && c.freeroam_region_for(1) == 0, "FreeRoamRegion built for floor 1");
        const auto& reg = c.freeroam_regions[0];
        GATE_CHECK(reg.cells.size() == 9 && reg.start_gx == 1 && reg.start_gy == 1, "FreeRoam 3x3 grid with start (1,1)");
        GATE_CHECK(reg.cells[1 * 3 + 2].is_swirl && reg.cells[1 * 3 + 0].removed && reg.cells[2 * 3 + 1].is_warning,
                   "FreeRoamTwirl / FreeRoamRemove / FreeRoamWarning applied to cells");

        // AutoPlay check across FreeRoam & exit
        const AutoPlayState ap_mid = eval_autoplay(c, reg.enter_ns + 500000000LL);
        GATE_NEAR(ap_mid.pivot_x, c.tiles[1].x, 1e-4, "autoplay pivot stays on start grid cell");
        const AutoPlayState ap_end = eval_autoplay(c, reg.exit_end_ns - 1000000LL);
        GATE_CHECK(std::isfinite(ap_end.pivot_x) && std::isfinite(ap_end.p1_x), "autoplay FreeRoam exit is finite");

        // Manual Flow play check
        ho::flow::Flow flow;
        flow.attach(&c);
        flow.begin();
        const double t1 = static_cast<double>(c.tiles[1].t_ns) * 1e-9;
        auto hit1 = flow.press(t1);
        GATE_CHECK(hit1.counted && hit1.advanced && flow.freeroam_active(), "entering floor 1 activates FreeRoam");
        GATE_CHECK(flow.freeroam_gx() == 1 && flow.freeroam_gy() == 1, "FreeRoam starts at (1,1)");
        flow.tick(t1 + 0.06, 0.06); // clear 0.05s lockInput

        // Planet starts at start_deg = 180 deg, CCW/CW: wait until orbit_deg is near 0 deg (Right)
        // Find t_right where card == 0 (+1, 0)
        double t_right = t1 + 0.06;
        for (int step = 0; step < 200; ++step) {
            const double cand = t1 + 0.06 + step * 0.01;
            const double deg = flow.freeroam_orbit_deg(cand);
            if (deg < 20.0 || deg > 340.0) { t_right = cand; break; }
        }
        const bool cw_before = flow.freeroam_cw();
        auto step_r = flow.press(t_right);
        GATE_CHECK(step_r.counted && !step_r.advanced, "FreeRoam step right counted without leaving FreeRoam");
        GATE_CHECK(flow.freeroam_gx() == 2 && flow.freeroam_gy() == 1, "FreeRoam moved to (2,1)");
        GATE_CHECK(flow.freeroam_cw() != cw_before, "landing on FreeRoamTwirl flips chirality");

        // Step out-of-bounds right (to (3,1)) -> skipDamage: does not advance, does not fail
        double t_oob = t_right + 0.01;
        for (int step = 0; step < 200; ++step) {
            const double cand = t_right + 0.01 + step * 0.01;
            const double deg = flow.freeroam_orbit_deg(cand);
            if (deg < 20.0 || deg > 340.0) { t_oob = cand; break; }
        }
        auto step_oob = flow.press(t_oob);
        GATE_CHECK(step_oob.handled && !step_oob.counted && !step_oob.advanced &&
                   flow.state() == ho::flow::State::kPlayerControl,
                   "out-of-bounds FreeRoam step does not advance or kill");
        GATE_CHECK(flow.freeroam_gx() == 2 && flow.freeroam_gy() == 1, "FreeRoam stays at (2,1) after OOB step");

        // Advance to exit_start_ns
        const double t_exit_start = static_cast<double>(reg.exit_start_ns) * 1e-9 + 0.01;
        flow.tick(t_exit_start, 0.01);
        GATE_CHECK(flow.freeroam_exiting(), "FreeRoam enters exiting phase at exit_start_ns");

        // Advance to exit_end_ns and hit next_tile (floor 2) to leave FreeRoam
        const double t_exit_end = static_cast<double>(reg.exit_end_ns) * 1e-9;
        flow.tick(t_exit_end, std::max(0.0, t_exit_end - t_exit_start));
        auto hit2 = flow.press(t_exit_end);
        GATE_CHECK(hit2.counted && hit2.advanced && !flow.freeroam_active() && flow.current_seq() == 2,
                   "hitting floor 2 exits FreeRoam cleanly");
    }
}

static void test_particle_parity(const fs::path& tmp_dir) {
    fs::create_directories(tmp_dir);
    const fs::path p_chart = tmp_dir / "particle_parity.adofai";
    // BPM=60 -> 1 beat = 1.0s, countdown_ticks=0 -> tile[0].t_ns = 0, tile[k].t_ns = k * 1e9
    write_text_file(p_chart, R"({
        "pathData": "RRRRRRRRRRRR",
        "settings": { "version": 15, "bpm": 60, "countdownTicks": 0, "separateCountdownTime": false, "tileSize": 1.5 },
        "actions": [
            { "floor": 1, "eventType": "EmitParticle", "tag": "emit_only", "count": 4 },
            { "floor": 1, "eventType": "EmitParticle", "tag": "rate_zero", "count": 3 },
            { "floor": 2, "eventType": "SetParticle", "tag": "multi_seg", "targetMode": "Stop" },
            { "floor": 3, "eventType": "SetParticle", "tag": "multi_seg", "targetMode": "Start" },
            { "floor": 2, "eventType": "SetParticle", "tag": "sp_unit", "duration": 0, "shapeRadius": 3.0, "velocity": [[3,0],[3,0]], "color": {"mode":"Color","color1":"00ff00"}, "lockRotation": true, "lockScale": true },
            { "floor": 4, "eventType": "SetFilter", "filter": "Petals", "enabled": true },
            { "floor": 5, "eventType": "SetFilter", "filter": "PetalsInstant", "enabled": true },
            { "floor": 6, "eventType": "SetFilter", "filter": "Invert", "enabled": true, "disableOthers": true }
        ],
        "decorations": [
            {
                "floor": 0, "eventType": "AddParticle", "tag": "cont",
                "autoPlay": true, "loop": true, "emissionRate": [2, 2], "particleLifetime": [5, 5],
                "particleSize": [100, 100], "velocity": [[2, 0], [2, 0]], "shapeRadius": 0, "simulationSpeed": 100,
                "color": {"mode":"Color","color1":"ffffff"},
                "colorOverLifetime": {
                    "mode": "Gradient",
                    "gradient1": {
                        "alphaKeys": [{"time":0.0,"alpha":1.0},{"time":1.0,"alpha":0.0}],
                        "colorKeys": [{"time":0.0,"color":"FF0000"},{"time":1.0,"color":"0000FF"}]
                    }
                }
            },
            {
                "floor": 0, "eventType": "AddParticle", "tag": "emit_only",
                "autoPlay": false, "loop": true, "emissionRate": [0, 0], "particleLifetime": [5, 5],
                "particleSize": [100, 100], "shapeRadius": 0
            },
            {
                "floor": 0, "eventType": "AddParticle", "tag": "rate_zero",
                "autoPlay": true, "loop": true, "emissionRate": [0, 0], "particleLifetime": [5, 5],
                "particleSize": [100, 100], "shapeRadius": 0
            },
            {
                "floor": 0, "eventType": "AddParticle", "tag": "sim_nonloop",
                "autoPlay": true, "loop": false, "playDuration": 1.0, "emissionRate": [10, 10],
                "particleLifetime": [5, 5], "particleSize": [100, 100], "shapeRadius": 0, "simulationSpeed": 200
            },
            {
                "floor": 0, "eventType": "AddParticle", "tag": "multi_seg",
                "autoPlay": true, "loop": true, "emissionRate": [2, 2], "particleLifetime": [5, 5],
                "particleSize": [100, 100], "shapeRadius": 0
            },
            {
                "floor": 0, "eventType": "AddParticle", "tag": "sp_unit",
                "autoPlay": true, "loop": true, "emissionRate": [1, 1], "particleLifetime": [5, 5],
                "particleSize": [100, 100], "shapeRadius": 0, "velocity": [[0,0],[0,0]]
            }
        ]
    })");
    Chart c;
    GATE_CHECK(load_or_build_chart(p_chart.string(), c), "particle_parity chart loaded");
    GATE_CHECK(c.decorations.size() == 6, "6 particle decorations loaded");
    GATE_CHECK(c.decorations[0].p_col_over_grad.enabled == 1 &&
               c.decorations[0].p_col_over_grad.a1.size() == 2 &&
               c.decorations[0].p_col_over_grad.c1.size() == 2,
               "nested gradient1 colorOverLifetime parsed");
    GATE_CHECK(c.decorations[5].lock_rot == 0 && !c.decorations[5].p_lockrot_evs.empty(),
               "SetParticle lockRotation stored as timeline event");

    VfxState st;
    auto count_tag = [&](const char* tag) {
        int n = 0;
        for (const auto& p : st.particles) if (p.tag == tag) ++n;
        return n;
    };
    // t = 1.2s
    eval_vfx(c, 1200000000LL, 0, c.tiles.size(), 0.0, 0.0, 8.0, 4.5, st);
    double max_x_12 = -1e9;
    float r_12 = 0.0f, b_12 = 0.0f, a_12 = 0.0f;
    for (const auto& p : st.particles) {
        if (p.tag == "cont" && p.x > max_x_12) { max_x_12 = p.x; r_12 = p.r; b_12 = p.b; a_12 = p.a; }
    }
    GATE_CHECK(count_tag("emit_only") == 4, "autoPlay:false EmitParticle emits 4");
    GATE_CHECK(count_tag("rate_zero") == 3, "emissionRate:0 EmitParticle emits 3");
    // simSpd=200 -> eff_rate=20/s, playDuration=1.0 -> stops at 0.5s real -> ~10-11 particles
    const int n_sim = count_tag("sim_nonloop");
    GATE_CHECK(n_sim >= 10 && n_sim <= 12, "simulationSpeed scales rate and non-loop playDuration");
    GATE_CHECK(r_12 > 0.4f && a_12 < 0.99f, "colorOverLifetime red->blue and alpha fade applied");

    // t = 1.5s: continuous particles must advance in x
    eval_vfx(c, 1500000000LL, 0, c.tiles.size(), 0.0, 0.0, 8.0, 4.5, st);
    double max_x_15 = -1e9;
    for (const auto& p : st.particles) {
        if (p.tag == "cont" && p.x > max_x_15) max_x_15 = p.x;
    }
    GATE_CHECK(max_x_15 > max_x_12 + 0.4, "continuous particle advances over time (not frozen)");

    // t = 3.2s: multi_seg Start(0..2) + Stop(2..3) + Start(3..3.2) keeps alive particles from [0..2]
    eval_vfx(c, 3200000000LL, 0, c.tiles.size(), 0.0, 0.0, 8.0, 4.5, st);
    GATE_CHECK(count_tag("multi_seg") >= 4, "multi-segment Start->Stop->Start retains alive particles");

    // SetParticle instant color (00ff00) + velocity/tileSize
    bool sp_green = false;
    for (const auto& p : st.particles) {
        if (p.tag == "sp_unit" && p.g > 0.9f && p.r < 0.1f) sp_green = true;
    }
    GATE_CHECK(sp_green, "SetParticle instant color applied");

    // FallingPetals filter states (floor 4 @ 3.0s, floor 5 @ 4.0s, floor 6 @ 5.0s)
    eval_vfx(c, 3500000000LL, 0, c.tiles.size(), 0.0, 0.0, 8.0, 4.5, st);
    GATE_CHECK(st.petals_on && std::fabs(st.petals_start_time - 6.0f) < 0.01f, "Petals enabled with startTime=6");
    eval_vfx(c, 4500000000LL, 0, c.tiles.size(), 0.0, 0.0, 8.0, 4.5, st);
    GATE_CHECK(st.petals_on && std::fabs(st.petals_start_time - 28.0f) < 0.01f, "PetalsInstant enabled with startTime=28");
    eval_vfx(c, 5500000000LL, 0, c.tiles.size(), 0.0, 0.0, 8.0, 4.5, st);
    GATE_CHECK(!st.petals_on, "Petals cleared by disableOthers");
}

int main() {
    test_time_system();
    test_glitch_dynamic_time();
    test_judge_system();
    const fs::path tmp_dir = fs::path("temp") / "sys_gate";
    test_mid_tile_setspeed_and_pitch(tmp_dir);
    test_deco_alignment(tmp_dir);
    test_all_systems(tmp_dir);
    test_flow_system(tmp_dir);
    test_track_fixes(tmp_dir);
    test_time_alignment_and_dsp(tmp_dir);
    test_time_full_parity(tmp_dir);
    test_planet_full_parity(tmp_dir);
    test_camera_full_parity(tmp_dir);
    test_planet_trail_system(tmp_dir);
    test_event_parity_6757(tmp_dir);
    test_event_parity_6758(tmp_dir);
    test_particle_parity(tmp_dir);
    std::error_code ec;
    fs::remove_all(tmp_dir, ec);
    if (g_fails > 0) {
        std::fprintf(stderr, "SYS_GATE FAIL: %d failure(s)\n", g_fails);
        return 1;
    }
    std::printf("SYS_GATE PASS (10 systems verified)\n");
    return 0;
}
