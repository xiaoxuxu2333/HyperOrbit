// tests/sys_gate.cpp — 全系统离线回归门禁（无需 GPU，直接链接引擎 TU 验证 7 大核心系统真值）
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "systems/audio/audio.h"
#include "systems/camera/camera.h"
#include "systems/input/keyviewer.h"
#include "systems/planet/planet.h"
#include "systems/post/vfx.h"
#include "systems/time/time.h"
#include "systems/track/chart.h"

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
    GATE_NEAR(ho::time::eval_progress(100, 100, 0, EaseType::Linear), 0.0f, 1e-6, "eval_progress zero dur at start (t<=start -> 0)");
    GATE_NEAR(ho::time::eval_progress(101, 100, 0, EaseType::Linear), 1.0f, 1e-6, "eval_progress zero dur after start");
    GATE_NEAR(ho::time::eval_progress(1000, 100, 0, EaseType::Linear), 1.0f, 1e-6, "eval_progress zero dur after");
    GATE_NEAR(ho::time::eval_progress(600, 100, 1000, EaseType::Linear), 0.5f, 1e-6, "eval_progress mid linear");
    GATE_NEAR(ho::time::eval_progress(1100, 100, 1000, EaseType::Linear), 1.0f, 1e-6, "eval_progress end linear");
    GATE_CHECK(ho::time::eval_progress(600, 100, 1000, EaseType::OutBack) > 1.0f, "OutBack overshoot > 1");
    GATE_CHECK(ho::time::eval_progress(400, 100, 1000, EaseType::InBack) < 0.0f, "InBack undershoot < 0");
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
        "settings": { "version": 13, "bpm": 120, "pitch": 100, "countdownTicks": 0, "separateCountdownTime": true },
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
            { "floor": 2, "eventType": "ScalePlanets", "duration": 0, "scale": 0, "targetPlanet": "Red" },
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
        const AutoPlayState ap_mp = eval_autoplay(cpl, (t2 + t3) / 2);
        GATE_NEAR(ap_mp.planet3_t, 0.5f, 0.02f, "MultiPlanet 2->3 midpoint t=0.5");
        GATE_NEAR(std::hypot(ap_mp.p3_x - ap_mp.orbit_cx, ap_mp.p3_y - ap_mp.orbit_cy),
                  0.618 * ap_mp.orbit_radius, 0.01, "third planet 0.618R at 2->3 midpoint");
        const AutoPlayState ap_3 = eval_autoplay(cpl, t3 + 1);
        GATE_CHECK(ap_3.p3_visible, "third planet visible when settled at 3");
        GATE_NEAR(std::hypot(ap_3.p3_x - ap_3.orbit_cx, ap_3.p3_y - ap_3.orbit_cy),
                  ap_3.orbit_radius, 0.01, "third planet at R when settled");
        {
            const double deg3 = std::atan2(ap_3.p3_y - ap_3.orbit_cy, ap_3.p3_x - ap_3.orbit_cx) *
                                (180.0 / 3.14159265358979323846);
            GATE_NEAR(wrap360(ap_3.orbit_deg - deg3), 60.0, 0.5, "third planet trails p1 by 60 deg");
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
        "settings": { "version": 13, "bpm": 120, "pitch": 100, "countdownTicks": 0, "separateCountdownTime": true },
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

    // 5c. 6.649：暂停段"每拍恒 180°"的恒等式（= 原版 num5 锚点律的等价条件，也是 pause_corr 没有消费端的原因）
    //   我方砖长 = extraBeats + (180° − 转向)/180 拍，本砖总扫角 = (180° − 转向) + 180°·extraBeats
    //   ⇒ 扫角 ≡ 180°·dwell_拍，与 scrPlanet.cs:1581-1608 换锚后的 180°/拍 逐位同锚 ⇒ num2 ≡ num6 ⇒
    //   cosmeticAngle 的输入恒为 0（Backward/Forward/None 三个取值在连续式模型里都无差别）。
    //   这里对 90° / 45° 两种转向各钉一次：半程扫角 = 180°/拍 × 半程拍数、入口连续。
    auto wrap180 = [](double d) {
        d = wrap360(d);
        return (d > 180.0) ? d - 360.0 : d;
    };
    auto check_pause_dwell = [&](const char* name, const std::string& json, double expect_sweep_at_mid) {
        const fs::path path = tmp_dir / ("pause_dwell_" + std::string(name) + "_gate.adofai");
        GATE_CHECK(write_text_file(path, json), "write pause_dwell chart");
        Chart c;
        GATE_CHECK(load_or_build_chart(path.string(), c), "load pause_dwell chart");
        GATE_CHECK(c.tiles.size() >= 3, "pause_dwell tiles >= 3");
        if (c.tiles.size() < 3) return;
        const int64_t t1 = c.tiles[1].t_ns;
        const int64_t t2 = c.tiles[2].t_ns;
        const double a0 = eval_autoplay(c, t1 - 1000000LL).orbit_deg;
        const double a_enter = eval_autoplay(c, t1 + 1000000LL).orbit_deg;
        const double a_mid = eval_autoplay(c, (t1 + t2) / 2).orbit_deg;
        GATE_NEAR(wrap180(a_enter - a0), 0.0, 1.0, "pause entry is continuous (no snap to hide)");
        GATE_NEAR(std::fabs(wrap180(a_mid - a0)), expect_sweep_at_mid, 3.0,
                  "pause dwell sweeps 180 deg per beat (90/45 turn)");
    };
    // 90° 转向：本砖扫角 270°、dwell 1.5 拍 ⇒ 半程 135°；45° 转向：扫角 315°、dwell 1.75 拍 ⇒ 半程 157.5°
    check_pause_dwell("turn90", R"({
        "angleData": [0, 90, 90, 90],
        "settings": { "version": 13, "bpm": 120, "pitch": 100, "countdownTicks": 0, "separateCountdownTime": true },
        "actions": [ { "floor": 1, "eventType": "Pause", "duration": 1, "angleCorrectionDir": -1 } ]
    })", 135.0);
    check_pause_dwell("turn45", R"({
        "angleData": [0, 45, 45, 45],
        "settings": { "version": 13, "bpm": 120, "pitch": 100, "countdownTicks": 0, "separateCountdownTime": true },
        "actions": [ { "floor": 1, "eventType": "Pause", "duration": 1, "angleCorrectionDir": "Forward" } ]
    })", 157.5);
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
    const std::string chart_json = R"({
        "angleData": [0, 0, 0, 0, 0, 0, 999, 0, 0, 0, 0, 0],
        "settings": {
            "version": 13,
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
            "zoom": 100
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
            { "floor": 1, "eventType": "AddDecoration", "decorationImage": "a.png", "tag": "ov", "relativeTo": "Global", "position": [0, 0], "scale": [100, 100], "opacity": 100, "depth": -5, "imageSmoothing": true },
            { "floor": 1, "eventType": "AddDecoration", "decorationImage": "b.png", "tag": "ca", "relativeTo": "CameraAspect", "position": [10, 2], "scale": [100, 100], "opacity": 100, "depth": -4, "imageSmoothing": false },
            { "floor": 1, "eventType": "AddDecoration", "decorationImage": "m.png", "tag": "mk", "maskingType": "Mask", "maskingTarget": "grp1", "depth": 0 },
            { "floor": 1, "eventType": "AddDecoration", "decorationImage": "c.png", "tag": "inmk", "maskingType": "VisibleInsideMask", "maskingTarget": "grp1", "depth": -2 },
            { "floor": 1, "eventType": "AddParticle", "tag": "ptc", "autoPlay": true, "maxParticles": 5000, "lifeTime": [5, 5], "emissionRate": 1000, "size": [10, 10], "color": ["ffffffff", "ffffffff"], "depth": -3 },
            { "floor": 1, "eventType": "AddObject", "objectType": "Floor", "trackColorType": "Volume", "trackColor": "000000", "secondaryTrackColor": "ffffff", "depth": -1 },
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

int main() {
    test_time_system();
    const fs::path tmp_dir = fs::path("temp") / "sys_gate";
    test_mid_tile_setspeed_and_pitch(tmp_dir);
    test_all_systems(tmp_dir);
    std::error_code ec;
    fs::remove_all(tmp_dir, ec);
    if (g_fails > 0) {
        std::fprintf(stderr, "SYS_GATE FAIL: %d failure(s)\n", g_fails);
        return 1;
    }
    std::printf("SYS_GATE PASS (8 systems verified)\n");
    return 0;
}
