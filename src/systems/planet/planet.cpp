// systems/planet/planet.cpp — 行星角求值（6.561 从 renderer_parts\core.inl 156-357 行原样搬出）
//   依赖：Chart/Tile（track）、TileMoveEval + eval_tile_move_at（post\vfx）、eval_ease（easing）。
//   渲染 TU 反而不依赖它之后，行星角的真值只有这一处实现。
#include "systems/planet/planet.h"

#include <algorithm>
#include <cmath>

#include "easing.h"
#include "systems/post/vfx.h"

namespace {
constexpr double PI = 3.14159265358979323846;
}  // namespace

// wrap360 已外提至 renderer_shared.h
// 残差：从 start 扫 signed_sweep 之后离 target 还差多少（mod 360 最小夹角）
[[maybe_unused]] static double sweep_residual(double start_deg, double target_deg, double signed_sweep) {
    const double d = std::abs(wrap360(start_deg + signed_sweep - target_deg));
    return std::min(d, 360.0 - d);
}

// 6.298：整张谱**只允许一个旋向**（原版 scrFloor.isCCW / isCW 由手性定，
//   SetupFloorAngles 里 `isCCW = !flag2`，无 Twirl 时全谱同一个值；planet 的
//   angle 一律 `+= ... * (isCW ? 1 : -1)`），不存在"每块砖按几何就近拐"这种事。
//   我 6.297 用"就近选一侧"修 45deg，代价是直行砖被选了 +1、弯砖被选了 -1，
//   同一条谱里旋向在每块砖之间来回翻 —— 用户看到的就是"全是顺时针/方向反了"。
//   现在：旋向由手性给（chir 为 +1=CW / -1=CCW，取反即为我方 y-up 世界里的数学角方向；不再乘 bpm 符号以免双重取反抵消），
//   端点只做**保护性校验**：若手性那一侧在数学上到不了出口（极少数畸形步长），才回退。
[[maybe_unused]] static double pick_dir(double start_deg, double target_deg, double sweep_deg, double pref) {
    if (sweep_deg <= 1e-9) return pref;
    const double e_pref = sweep_residual(start_deg, target_deg, pref * sweep_deg);
    const double e_other = sweep_residual(start_deg, target_deg, -pref * sweep_deg);
    return (e_other + 0.75 < e_pref) ? -pref : pref;
}

AutoPlayState eval_autoplay(const Chart& chart, int64_t t_ns) {
    AutoPlayState ap{};
    if (chart.tiles.empty()) return ap;

    const auto& tiles = chart.tiles;
    // 末尾补的"终点砖"不是可玩地板：判定/停靠都只能到 playable()-1
    const size_t PLAY = chart.playable();

    if (t_ns <= chart.countdown_ns) {
        ap.cur_tile = 0;
        ap.pivot_x = tiles[0].x;
        ap.pivot_y = tiles[0].y;
        ap.bpm = tiles[0].bpm;
        ap.planets = tiles[0].planets;
        ap.orbit_radius = tiles[0].radius_scale;
        double rem_s = static_cast<double>(chart.countdown_ns - t_ns) / 1e9;
        double total_s = static_cast<double>(chart.countdown_ns) / 1e9;
        double deg_per_s = (std::abs(tiles[0].bpm) / 60.0) * 180.0;
        // 6.298：旋向与进行中分支同一套（chir 为 +1=CW / -1=CCW，取反即 y-up 世界数学角方向；不乘 bpm 符号以免抵消）
        const double dir = (tiles[0].chir >= 0) ? -1.0 : 1.0;
        // 6.283：倒计时用**已过时间**推进（total-rem），不是剩余时间。
        //   原来写成 `+ dir*rem_s*deg_per_s`：rem 随时间递减 ⇒ 视觉上倒着转（开局蓝球顺时针），
        //   到 0 拍结束时又和进行中分支的 `start_deg + dir*elapsed` 接上，看上去就像凭空插了个 Twirl。
        //   SRC: scrPlanet.cs:383 的 angle 是随 songposition 单调累加的，到第一下命中时
        //   angle = countdown_ticks*π（0deg 谱 3 拍 ⇒ 540°≡180° = tiles[1].start_deg），与进行中分支连续。
        ap.orbit_deg = tiles[0].angle_deg + dir * (total_s - rem_s) * deg_per_s;
        if (tiles[0].stick_to_floor) {
            const TileMoveEval m0 = eval_tile_move_at(chart, 0, t_ns);
            ap.pivot_x += m0.dx;
            ap.pivot_y += m0.dy;
            ap.orbit_deg += m0.drot_deg;
        }
        ap.orbit_cx = ap.pivot_x;
        ap.orbit_cy = ap.pivot_y;
        return ap;
    }

    auto it = std::upper_bound(tiles.begin(), tiles.end(), t_ns,
        [](int64_t val, const Tile& t) { return val < t.t_ns; });

    size_t next_idx = static_cast<size_t>(it - tiles.begin());
    if (next_idx >= PLAY) {
        const Tile& last = tiles[PLAY - 1];
        ap.cur_tile = PLAY - 1;
        ap.pivot_x = last.x;
        ap.pivot_y = last.y;
        ap.bpm = last.bpm;
        ap.planets = last.planets;
        ap.pivot_parity = last.pivot_parity;
        ap.orbit_radius = last.radius_scale;

        const double after_s = (t_ns > last.t_ns)
            ? static_cast<double>(t_ns - last.t_ns) / 1e9 : 0.0;
        const double deg_per_s = (std::abs(last.bpm) / 60.0) * 180.0;
        const double dir = (last.chir >= 0) ? -1.0 : 1.0;
        const Tile& before_last = (PLAY >= 2) ? tiles[PLAY - 2] : last;
        const double dx = before_last.x - last.x;
        const double dy = before_last.y - last.y;
        const double start_post_deg = (std::hypot(dx, dy) > 1e-6)
            ? std::atan2(dy, dx) * (180.0 / PI)
            : static_cast<double>(last.angle_deg) + 180.0;
        ap.orbit_deg = start_post_deg + dir * after_s * deg_per_s;
        if (last.stick_to_floor) {
            const TileMoveEval ml = eval_tile_move_at(chart, static_cast<int32_t>(PLAY - 1), t_ns);
            ap.pivot_x += ml.dx;
            ap.pivot_y += ml.dy;
            ap.orbit_deg += ml.drot_deg;
        }
        ap.orbit_cx = ap.pivot_x;
        ap.orbit_cy = ap.pivot_y;
        return ap;
    }

    const size_t land_idx = next_idx;
    const size_t prev_idx = (land_idx > 0) ? (land_idx - 1) : 0;
    const size_t prev_prev_idx = (prev_idx > 0) ? (prev_idx - 1) : 0;

    const Tile& prev = tiles[prev_idx];
    const Tile& nxt = tiles[land_idx];
    ap.cur_tile = prev_idx; // 已落脚砖下标（t_ns <= 当前时刻的最大砖，与倒计时=0/收尾=PLAY-1连续）
    ap.pivot_x = prev.x;
    ap.pivot_y = prev.y;
    ap.orbit_cx = prev.x;
    ap.orbit_cy = prev.y;
    ap.bpm = prev.bpm;
    ap.planets = prev.planets;
    ap.pivot_parity = prev.pivot_parity;

    const double dir_chir = (prev.chir >= 0) ? -1.0 : 1.0;
    double start_deg = nxt.start_deg;
    double end_deg = (prev.hold_length >= 0) ? static_cast<double>(prev.angle_deg) : static_cast<double>(nxt.angle_deg);

    if (prev.hold_length < 0) {
        const double dx_next = nxt.x - prev.x;
        const double dy_next = nxt.y - prev.y;
        const double d2_next = dx_next * dx_next + dy_next * dy_next;
        if (d2_next >= 0.04 && d2_next <= 6.25) {
            end_deg = std::atan2(dy_next, dx_next) * (180.0 / PI);
        }
    }
    if (prev_idx > 0) {
        const Tile& prev_prev = tiles[prev_prev_idx];
        const double dx_prev = prev_prev.x - prev.x;
        const double dy_prev = prev_prev.y - prev.y;
        const double d2_prev = dx_prev * dx_prev + dy_prev * dy_prev;
        if (d2_prev >= 0.04 && d2_prev <= 6.25) {
            start_deg = std::atan2(dy_prev, dx_prev) * (180.0 / PI);
        }
    }

    double total_sweep = (dir_chir < 0.0) ? wrap360(start_deg - end_deg) : wrap360(end_deg - start_deg);
    if (total_sweep < 1e-3) total_sweep = 360.0;
    if (prev.hold_length > 0) total_sweep += static_cast<double>(prev.hold_length) * 360.0;

    const double u = (nxt.dt_ns > 0)
        ? std::clamp(static_cast<double>(t_ns - prev.t_ns) / static_cast<double>(nxt.dt_ns), 0.0, 1.0)
        : 1.0;

    // HORB0077：SetPlanetRotation（编辑器中文名"设置星球轨道"）—— **行星位移比例缓动**
    //   SRC: scrPlanet.cs:456-466 `float num10 = scrMisc.EasedAngle(num9 + num8, targetExitAngle, num,
    //        controller.rotationEase, currfloor.planetEaseParts, currfloor.planetEasePartBehavior);`
    //        （Hold 路径 scrPlanet.cs:307-330 是同一套 loops/Mirror/Repeat 算法）
    //   公式（scrMisc.cs:451-475）：num3 = |num2/num| * easeParts；loops = floor(num3)；
    //        num 先除以 easeParts → 每段角度；Mirror 且 loops 为奇 → 该段取"反着缓"的值
    //        （num - EasedValue(0, num, 1-frac)），否则 EasedValue(0, num, frac)。
    //   我方以 u（时间比例 = |num2/num|）表达，符号由 dir_chir 提出来，逐段同构。
    //   Linear 时恒等（原版 `if (rotationEase != Ease.Linear && planetEaseParts > 0)` 才动）。
    double u_eased = u;
    if (prev.planet_ease != static_cast<uint8_t>(EaseType::Linear) && prev.planet_ease_parts > 0) {
        const double parts = static_cast<double>(prev.planet_ease_parts);
        const double num3 = u * parts;
        const int loops = static_cast<int>(std::floor(std::fabs(num3)));
        const double frac = num3 - static_cast<double>(loops);
        const double part_deg = total_sweep / parts;      // scrMisc: num /= easeParts
        const double part_seg = ((loops % 2 != 0) && prev.planet_ease_behavior != 1)
            ? part_deg - part_deg * eval_ease(static_cast<EaseType>(prev.planet_ease), 1.0 - frac)
            : part_deg * eval_ease(static_cast<EaseType>(prev.planet_ease), frac);
        u_eased = (part_deg * static_cast<double>(loops) + part_seg) / total_sweep;
    }
    ap.orbit_deg = start_deg + dir_chir * total_sweep * u_eased;
    ap.orbit_radius = prev.radius_scale + (nxt.radius_scale - prev.radius_scale) * static_cast<float>(u_eased);

    if (prev.hold_length >= 0) {
        const double exit_rad = static_cast<double>(prev.angle_deg) * (PI / 180.0);
        const double next_r = static_cast<double>(nxt.radius_scale);
        if (nxt.stick_to_floor) {
            const TileMoveEval mp = eval_tile_move_at(chart, static_cast<int32_t>(prev_idx), t_ns);
            const TileMoveEval mn = eval_tile_move_at(chart, static_cast<int32_t>(land_idx), t_ns);
            const double cur_px = prev.x + mp.dx;
            const double cur_py = prev.y + mp.dy;
            const double target_x = (nxt.x + mn.dx) - next_r * std::cos(exit_rad);
            const double target_y = (nxt.y + mn.dy) - next_r * std::sin(exit_rad);
            ap.hold_off_x = u_eased * (target_x - cur_px) + mp.dx;
            ap.hold_off_y = u_eased * (target_y - cur_py) + mp.dy;
        } else {
            const double target_x = nxt.x - next_r * std::cos(exit_rad);
            const double target_y = nxt.y - next_r * std::sin(exit_rad);
            ap.hold_off_x = u_eased * (target_x - prev.x);
            ap.hold_off_y = u_eased * (target_y - prev.y);
        }
        const double bob = (prev.hold_tiles > 0.0f)
            ? (0.1 * std::sin((static_cast<double>(prev.angle_deg) - ap.orbit_deg) * (PI / 180.0)))
            : 0.0;
        ap.pivot_x = prev.x + ap.hold_off_x + bob;
        ap.pivot_y = prev.y + ap.hold_off_y + bob;
        ap.orbit_cx = ap.pivot_x;
        ap.orbit_cy = ap.pivot_y;
        if (prev.stick_to_floor) {
            const TileMoveEval mp_rot = eval_tile_move_at(chart, static_cast<int32_t>(prev_idx), t_ns);
            ap.orbit_deg += mp_rot.drot_deg;
        }
    } else if (prev.stick_to_floor) {
        const TileMoveEval mp = eval_tile_move_at(chart, static_cast<int32_t>(prev_idx), t_ns);
        ap.pivot_x = prev.x + mp.dx;
        ap.pivot_y = prev.y + mp.dy;
        ap.orbit_cx = ap.pivot_x;
        ap.orbit_cy = ap.pivot_y;
        ap.orbit_deg += mp.drot_deg;
    }
    return ap;
}
