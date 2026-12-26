// systems/planet/planet.cpp — 行星角求值（6.561 从 renderer_parts\core.inl 156-357 行原样搬出）
//   依赖：Chart/Tile（track）、TileMoveEval + eval_tile_move_at（post\vfx）、eval_ease（easing）。
//   渲染 TU 反而不依赖它之后，行星角的真值只有这一处实现。
#include "systems/planet/planet.h"

#include "systems/time/time.h"

#include <algorithm>
#include <cmath>

#include "easing.h"
#include "systems/post/vfx.h"

namespace {
constexpr double PI = 3.14159265358979323846;

// 第三颗行星的位置（原版 scrPlanet.cs:529-550）：
//   endingTween 常态为 0 —— 只有末砖 `nextfloor == null` 时才用 0.3 s OutSine 补到 1
//   （scrPlanet.cs:1254 / :1457），所以正常播放走的是"枢轴偏移 + 收拢半径"那一路：
//     num12 = cosmeticRadius / (2 sin(π/num3))
//     num4  = θ − dir·GetInverseAnglePerBeatMultiplanet(num3)/2
//     num13 = dir·2π·((−i − (num3−e)/2)/(num3−e)) + num4·(1−e) + θ·e      （i=2、e=0）
//     p3    = tempTransPos + num12·(vec(num4) + vec(num13))
//   num3 是"当前显示球数"，2↔3 过渡按砖内时间比例 num7 线性插值 ⇒ 用 t∈[0,1] 表达。
//   收敛态 num3=3 化简为 R@(θ−60°)：三球排成边长一砖的正三角（被选球在砖心）。
//   num4/num13 里的 dir 只决定"往前还是往后 60°"；我方 orbit_deg 恒沿运动方向增长，
//   所以统一写成"落后角"即可，不再带符号。
void place_planet3(AutoPlayState& ap, double t) {
    t = std::clamp(t, 0.0, 1.0);
    const double n3 = 2.0 + t;
    const double R = std::max(1e-6, static_cast<double>(ap.orbit_radius));
    const double r12 = R / (2.0 * std::sin(PI / n3));
    const double a4 = ap.orbit_deg - 90.0 * (n3 - 2.0) / n3;
    const double a13 = a4 - 360.0 * (2.0 / n3 + 0.5);
    const double r4 = a4 * (PI / 180.0);
    const double r13 = a13 * (PI / 180.0);
    ap.p3_x = static_cast<float>(ap.orbit_cx + r12 * (std::cos(r4) + std::cos(r13)));
    ap.p3_y = static_cast<float>(ap.orbit_cy + r12 * (std::sin(r4) + std::sin(r13)));
    ap.planet3_t = static_cast<float>(t);
    ap.p3_visible = (t > 1e-4);
}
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

    const int64_t first_land_ns = (PLAY > 1) ? tiles[1].t_ns : chart.countdown_ns;
    if (t_ns <= first_land_ns) {
        ap.cur_tile = 0;
        ap.pivot_x = tiles[0].x;
        ap.pivot_y = tiles[0].y;
        ap.bpm = tiles[0].bpm;
        ap.planets = tiles[0].planets;
        ap.orbit_radius = tiles[0].radius_scale;
        const double rem_s = static_cast<double>(first_land_ns - t_ns) / 1e9;
        // 6.640：角速度 = 180° / 每拍秒（唯一式 beat_s），与砖时轴同一个 pitch 口径
        const double deg_per_s = 180.0 / ho::time::beat_s(tiles[0].bpm,
                                                          ho::time::pitch_mul(chart.settings.song_pitch));
        // 6.298：旋向与进行中分支同一套（chir 为 +1=CW / -1=CCW，取反即 y-up 世界数学角方向；不乘 bpm 符号以免抵消）
        const double dir = (tiles[0].chir >= 0) ? -1.0 : 1.0;
        // 倒计时结束于 tiles[1].t_ns 时精确指向 tiles[1]（tiles[0].angle_deg），反向推算任意 t_ns <= first_land_ns 的角。
        ap.orbit_deg = tiles[0].angle_deg - dir * rem_s * deg_per_s;
        if (tiles[0].stick_to_floor) {
            const TileMoveEval m0 = eval_tile_move_at(chart, 0, t_ns);
            ap.pivot_x += m0.dx;
            ap.pivot_y += m0.dy;
            ap.orbit_deg += m0.drot_deg;
        }
        ap.orbit_cx = ap.pivot_x;
        ap.orbit_cy = ap.pivot_y;
        place_planet3(ap, (ap.planets == 3) ? 1.0 : 0.0);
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
        // 6.640：同 beat_s（原版过关后角速度 = pitch x 基础速，见 6.637）
        const double deg_per_s = 180.0 / ho::time::beat_s(last.bpm,
                                                          ho::time::pitch_mul(chart.settings.song_pitch));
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
        place_planet3(ap, (ap.planets == 3) ? 1.0 : 0.0);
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
    const double extra_deg = (prev.extra_beats > 0.0f) ? (static_cast<double>(prev.extra_beats) * 180.0) : 0.0;
    total_sweep += extra_deg;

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
    ap.orbit_deg = (start_deg - dir_chir * extra_deg) + dir_chir * total_sweep * u_eased;
    ap.orbit_radius = prev.radius_scale + (nxt.radius_scale - prev.radius_scale) * static_cast<float>(u_eased);

    // 6.649：为什么 pause_corr（angleCorrectionDir）在这里**没有消费端**——不是漏，是恒等式。
    // SRC: scrPlanet.cs:1581-1608 HandlePause（angleDiff=0 的自动播放路径，调用点 scrPlanet.cs:1205）：
    //   命中暂停砖时把锚点换成 num5（下一砖方向往回退 (extraBeats+1)/2 圈），之后 Update_RefreshAngles
    //   仍按 π/crotchet（180°/拍）推进 —— 整段暂停**角速度不变**，变的只是锚点；换锚那一下的跳变
    //   num2−num6 由 cosmeticAngle 在一拍内 OutSine 归零（scrPlanet.cs:1559-1569），
    //   方向由 angleCorrectionType 选（num7 = c·(num2−num6)·(isCW?1:−1)·(num6<num2?1:−1)）。
    //   我方建砖时砖长 = extraBeats + (180° − 转向)/180 拍（见 chart.cpp 的 dt 分配），而本砖总扫角
    //   total_sweep = (180° − 转向) + 180°·extraBeats ⇒ **total_sweep ≡ 180°·dwell_拍**，
    //   与 num5 的锚点律逐位同锚 ⇒ num2 ≡ num6（两侧 mod 360 后相等）⇒ cosmetic0 ≡ 0。
    //   也就是说连续式行星角模型里根本不存在那一下跳变可补：这里是等价而不是省略。
    //   门禁 tests\sys_gate.cpp 5c 用 90°/45° 转向的暂停砖把这条恒等式钉住（每拍恒 180°、入口连续），
    //   哪天 dt 分配改成"每砖固定一拍"，5c 会立刻失败，届时就该按 num5 + cosmetic tween 落地。
    // 显示球数 num3 是"当前砖球数 → 下一砖球数"的线性插值（scrPlanet.cs:430-442 的原版口径），
    // 用砖内**原始**时间比例 u（不是缓动后的 u_eased）推进，和 num7 一致。
    const double t3 = (prev.planets == 3 && nxt.planets == 3) ? 1.0
                    : (prev.planets == 2 && nxt.planets == 3) ? u
                    : (prev.planets == 3 && nxt.planets == 2) ? (1.0 - u)
                                                              : 0.0;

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
    place_planet3(ap, t3);
    return ap;
}
