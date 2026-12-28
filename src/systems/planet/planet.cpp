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
constexpr double DEG2RAD = PI / 180.0;

double cw_rad_from_yup(double deg) {
    return (90.0 - deg) * DEG2RAD;
}

double mod2pi(double x) {
    double r = std::fmod(x, 2.0 * PI);
    return (r < 0.0) ? (r + 2.0 * PI) : r;
}

// 第三颗行星与公转球位置（原版 scrPlanet.cs:497-550）：
//   - num2 <= 2 时不显示第三球（2->3 在踩上三球砖瞬间才生成，此前由 PlanetDummy 预告）
//   - 带手性符号 dir_chir（-1=CW, +1=CCW）：默认 CW 时第三球在公转球后方 +60°
//   - 支持末砖 endingTween（0.3s OutSine 展开至对径 180°）与三球 Twirl 的 swirlTween 镜像插值
void place_planets(AutoPlayState& ap, double orbit_deg, double dir_chir, double t,
                   double ending_t, double swirl_t, double normal_deg) {
    const double R = std::max(0.0, static_cast<double>(ap.orbit_radius));
    const double refl_orb = 2.0 * normal_deg - orbit_deg;
    const double r_orb = orbit_deg * DEG2RAD;
    const double r_rorb = refl_orb * DEG2RAD;
    const double ax1 = ap.orbit_cx + R * std::cos(r_orb);
    const double ay1 = ap.orbit_cy + R * std::sin(r_orb);
    if (swirl_t > 1e-6) {
        const double ox1 = ap.orbit_cx + R * std::cos(r_rorb);
        const double oy1 = ap.orbit_cy + R * std::sin(r_rorb);
        ap.p1_x = ax1 + (ox1 - ax1) * swirl_t;
        ap.p1_y = ay1 + (oy1 - ay1) * swirl_t;
    } else {
        ap.p1_x = ax1;
        ap.p1_y = ay1;
    }

    t = std::clamp(t, 0.0, 1.0);
    ap.planet3_t = static_cast<float>(t);
    ap.p3_visible = (t > 1e-4);
    if (!ap.p3_visible) {
        ap.p3_x = static_cast<float>(ap.orbit_cx);
        ap.p3_y = static_cast<float>(ap.orbit_cy);
        return;
    }

    const double n3 = 2.0 + t;
    const double e = std::clamp(ending_t, 0.0, 1.0);
    const double R_safe = std::max(1e-6, R);
    const double r12 = R_safe / (2.0 * std::sin(PI / n3));
    const double r14 = e * R + r12 * (1.0 - e);
    const double a4 = orbit_deg - dir_chir * (90.0 * (n3 - 2.0) / n3);
    const double a13 = a4 * (1.0 - e) + orbit_deg * e - dir_chir * 360.0 * (2.0 / (n3 - e) + 0.5);
    const double r4 = a4 * DEG2RAD;
    const double r13 = a13 * DEG2RAD;
    const double act_mx = ap.orbit_cx + r12 * (1.0 - e) * std::cos(r4);
    const double act_my = ap.orbit_cy + r12 * (1.0 - e) * std::sin(r4);
    if (swirl_t > 1e-6) {
        const double ra4 = (2.0 * normal_deg - a4) * DEG2RAD;
        const double ra13 = (2.0 * normal_deg - a13) * DEG2RAD;
        const double opp_mx = ap.orbit_cx + r12 * (1.0 - e) * std::cos(ra4);
        const double opp_my = ap.orbit_cy + r12 * (1.0 - e) * std::sin(ra4);
        const double act_px = act_mx + r14 * std::cos(r13);
        const double act_py = act_my + r14 * std::sin(r13);
        const double opp_px = opp_mx + r14 * std::cos(ra13);
        const double opp_py = opp_my + r14 * std::sin(ra13);
        ap.p3_x = static_cast<float>(act_px + (opp_px - act_px) * swirl_t);
        ap.p3_y = static_cast<float>(act_py + (opp_py - act_py) * swirl_t);
    } else {
        ap.p3_x = static_cast<float>(act_mx + r14 * std::cos(r13));
        ap.p3_y = static_cast<float>(act_my + r14 * std::sin(r13));
    }
}

void fill_planet_ids(AutoPlayState& ap, const Tile& tile) {
    ap.p0_id = tile.pivot_parity;
    ap.p1_id = tile.planet_next();
    ap.p2_id = tile.planet_third();
    uint8_t mask = static_cast<uint8_t>((1u << ap.p0_id) | (1u << ap.p1_id));
    if (tile.planets == 3 && ap.p2_id < 3) mask |= static_cast<uint8_t>(1u << ap.p2_id);
    ap.active_mask = mask;
    ap.chir = tile.chir;
}

AutoPlayState eval_core(const Chart& chart, int64_t t_ns, const PlayPlanetInput* play) {
    AutoPlayState ap{};
    if (chart.tiles.empty()) return ap;

    const auto& tiles = chart.tiles;
    const size_t PLAY = chart.playable();
    const double pitch = ho::time::pitch_mul(chart.settings.song_pitch);

    const bool is_fail1 = play && (play->flow_state == 5);
    const bool is_fail2 = play && (play->flow_state == 6);
    const int64_t eval_t_ns = (is_fail1 || is_fail2) ? play->fail_t_ns : t_ns;

    const int64_t first_land_ns = (PLAY > 1) ? tiles[1].t_ns : chart.countdown_ns;
    bool use_countdown = false;
    bool use_post_last = false;
    size_t prev_idx = 0;
    size_t land_idx = 0;

    if (play) {
        const size_t ct = std::min(play->cur_tile, PLAY - 1);
        if (ct == 0 && (PLAY <= 1 || eval_t_ns <= first_land_ns)) {
            use_countdown = true;
        } else if (ct + 1 >= PLAY) {
            use_post_last = true;
        } else {
            prev_idx = ct;
            land_idx = ct + 1;
        }
    } else {
        if (eval_t_ns <= first_land_ns) {
            use_countdown = true;
        } else {
            auto it = std::upper_bound(tiles.begin(), tiles.end(), eval_t_ns,
                [](int64_t val, const Tile& t) { return val < t.t_ns; });
            size_t next_idx = static_cast<size_t>(it - tiles.begin());
            if (next_idx >= PLAY) {
                use_post_last = true;
            } else {
                land_idx = next_idx;
                prev_idx = (land_idx > 0) ? (land_idx - 1) : 0;
            }
        }
    }

    if (use_countdown) {
        ap.cur_tile = 0;
        ap.pivot_x = tiles[0].x;
        ap.pivot_y = tiles[0].y;
        ap.bpm = tiles[0].bpm;
        ap.planets = tiles[0].planets;
        ap.pivot_parity = tiles[0].pivot_parity;
        ap.orbit_radius = tiles[0].radius_scale;
        ap.ring_target_radius = (PLAY > 1) ? tiles[1].radius_scale : tiles[0].radius_scale;
        fill_planet_ids(ap, tiles[0]);
        const double rem_s = static_cast<double>(first_land_ns - eval_t_ns) / 1e9;
        const double deg_per_s = 180.0 / ho::time::beat_s(tiles[0].bpm, pitch);
        const double dir = (tiles[0].chir >= 0) ? -1.0 : 1.0;
        ap.orbit_deg = tiles[0].angle_deg - dir * rem_s * deg_per_s;
        if (tiles[0].stick_to_floor) {
            const TileMoveEval m0 = eval_tile_move_at(chart, 0, eval_t_ns);
            ap.pivot_x += m0.dx;
            ap.pivot_y += m0.dy;
            ap.orbit_deg += m0.drot_deg;
        }
        ap.orbit_cx = ap.pivot_x;
        ap.orbit_cy = ap.pivot_y;
        place_planets(ap, ap.orbit_deg, dir, (ap.planets == 3) ? 1.0 : 0.0, 0.0, 0.0, 0.0);
        return ap;
    }

    if (use_post_last) {
        const Tile& last = tiles[PLAY - 1];
        ap.cur_tile = PLAY - 1;
        ap.pivot_x = last.x;
        ap.pivot_y = last.y;
        ap.bpm = last.bpm;
        ap.planets = last.planets;
        ap.pivot_parity = last.pivot_parity;
        ap.orbit_radius = last.radius_scale;
        ap.ring_target_radius = last.radius_scale;
        fill_planet_ids(ap, last);

        const double after_s = (eval_t_ns > last.t_ns)
            ? static_cast<double>(eval_t_ns - last.t_ns) / 1e9 : 0.0;
        const double deg_per_s = 180.0 / ho::time::beat_s(last.bpm, pitch);
        const double dir = (last.chir >= 0) ? -1.0 : 1.0;
        double start_post_deg = (PLAY >= 2)
            ? wrap360(static_cast<double>(tiles[PLAY - 2].angle_deg) + 180.0)
            : wrap360(static_cast<double>(last.angle_deg) + 180.0);
        if (last.planets == 3 && !last.prev_midspin()) start_post_deg += dir * 60.0;
        ap.orbit_deg = start_post_deg + dir * after_s * deg_per_s;
        if (last.stick_to_floor) {
            const TileMoveEval ml = eval_tile_move_at(chart, static_cast<int32_t>(PLAY - 1), eval_t_ns);
            ap.pivot_x += ml.dx;
            ap.pivot_y += ml.dy;
            ap.orbit_deg += ml.drot_deg;
        }
        ap.orbit_cx = ap.pivot_x;
        ap.orbit_cy = ap.pivot_y;
        const double end_t = (last.planets == 3 && after_s > 0.0)
            ? static_cast<double>(eval_ease(EaseType::OutSine, std::clamp(after_s / 0.3, 0.0, 1.0)))
            : 0.0;
        place_planets(ap, ap.orbit_deg, dir, (ap.planets == 3) ? 1.0 : 0.0, end_t, 0.0, 0.0);
        return ap;
    }

    const Tile& prev = tiles[prev_idx];
    const Tile& nxt = tiles[land_idx];
    ap.cur_tile = prev_idx;
    ap.pivot_x = prev.x;
    ap.pivot_y = prev.y;
    ap.orbit_cx = prev.x;
    ap.orbit_cy = prev.y;
    ap.bpm = prev.bpm;
    ap.planets = prev.planets;
    ap.pivot_parity = prev.pivot_parity;
    ap.ring_target_radius = nxt.radius_scale;
    fill_planet_ids(ap, prev);

    const double dir_chir = (prev.chir >= 0) ? -1.0 : 1.0;
    const double start_deg = static_cast<double>(nxt.start_deg);
    const double end_deg = static_cast<double>(prev.angle_deg);

    double total_sweep = (dir_chir < 0.0) ? wrap360(start_deg - end_deg) : wrap360(end_deg - start_deg);
    if (total_sweep < 1e-3) total_sweep = 360.0;
    if (prev.hold_length > 0) total_sweep += static_cast<double>(prev.hold_length) * 360.0;
    const double extra_deg = (prev.extra_beats > 0.0f) ? (static_cast<double>(prev.extra_beats) * 180.0) : 0.0;
    total_sweep += extra_deg;

    double u = 1.0;
    if (nxt.dt_ns > 0) {
        u = static_cast<double>(eval_t_ns - prev.t_ns) / static_cast<double>(nxt.dt_ns);
        if (!play || !play->allow_overrun) u = std::clamp(u, 0.0, 1.0);
    }

    // Pause cosmeticAngle（scrPlanet.cs:1559-1609）：1 拍 OutSine 过渡（仅奇数/小数拍 Pause 产生非零差值）
    double cosmetic_deg = 0.0;
    if (prev.extra_beats > 0.0f && prev.pause_corr != 0) {
        const int num = (prev.chir >= 0) ? 1 : -1;
        const double num2 = mod2pi(cw_rad_from_yup(start_deg));
        const double num6 = mod2pi(cw_rad_from_yup(start_deg - dir_chir * extra_deg));
        const double num7 = static_cast<double>(prev.pause_corr) * (num2 - num6) *
                            static_cast<double>(num) * ((num6 < num2) ? 1.0 : -1.0);
        const double cosmetic0_cw = -num7;
        const double cdur_s = ho::time::beat_s(prev.bpm, pitch);
        const double elapsed_s = std::max(0.0, static_cast<double>(eval_t_ns - prev.t_ns) * 1e-9);
        if (cdur_s > 1e-9 && elapsed_s < cdur_s) {
            const double e_out = eval_ease(EaseType::OutSine, std::clamp(elapsed_s / cdur_s, 0.0, 1.0));
            cosmetic_deg = -(cosmetic0_cw * (1.0 - e_out)) * (180.0 / PI);
        }
    }

    // 三球 mpHoldTween（scrPlanet.cs:448-450, 1084-1099）
    double mp_hold_deg = 0.0;
    if (prev.planets == 3 && prev.hold_length >= 0) {
        const double tile_dur_s = std::max(1e-6, static_cast<double>(nxt.dt_ns) * 1e-9);
        const double crot0 = 60.0 / std::max(1e-6, std::abs(chart.settings.bpm));
        const double fl_spd = std::abs(prev.bpm) / std::max(1e-6, std::abs(chart.settings.bpm));
        const double hd_dur = std::min(0.5 * tile_dur_s, (crot0 * fl_spd) / pitch);
        const double el_s = std::max(0.0, static_cast<double>(eval_t_ns - prev.t_ns) * 1e-9);
        const double mp_t = eval_ease(EaseType::OutExpo, std::clamp(el_s / std::max(1e-6, hd_dur), 0.0, 1.0));
        mp_hold_deg = (1.0 - u) * mp_t * 60.0;
    }

    const double base_anchor = start_deg - dir_chir * extra_deg;
    const double raw_orbit_deg = base_anchor + dir_chir * total_sweep * u + cosmetic_deg + mp_hold_deg;
    const double u_in = (raw_orbit_deg - base_anchor) / (dir_chir * total_sweep);

    double u_eased = u_in;
    if (prev.planet_ease != static_cast<uint8_t>(EaseType::Linear) && prev.planet_ease_parts > 0 && u >= 0.0 && u_in >= 0.0) {
        const double parts = static_cast<double>(prev.planet_ease_parts);
        const double num3 = u_in * parts;
        const int loops = static_cast<int>(std::floor(std::fabs(num3)));
        const double frac = num3 - static_cast<double>(loops);
        const double part_deg = total_sweep / parts;
        const double part_seg = ((loops % 2 != 0) && prev.planet_ease_behavior != 1)
            ? part_deg - part_deg * eval_ease(static_cast<EaseType>(prev.planet_ease), 1.0 - frac)
            : part_deg * eval_ease(static_cast<EaseType>(prev.planet_ease), frac);
        u_eased = (part_deg * static_cast<double>(loops) + part_seg) / total_sweep;
    }
    ap.orbit_deg = base_anchor + dir_chir * total_sweep * u_eased;

    // 半径补间（scrPlanet.cs:471-495）
    const double u_r = std::clamp(u, 0.0, 1.0);
    double u_re = u_r;
    if (prev.planet_ease != static_cast<uint8_t>(EaseType::Linear) && prev.planet_ease_parts > 0 && u_r >= 0.0) {
        const double parts = static_cast<double>(prev.planet_ease_parts);
        const double num3 = u_r * parts;
        const int loops = static_cast<int>(std::floor(std::fabs(num3)));
        const double frac = num3 - static_cast<double>(loops);
        const double part_seg = ((loops % 2 != 0) && prev.planet_ease_behavior != 1)
            ? (1.0 - eval_ease(static_cast<EaseType>(prev.planet_ease), 1.0 - frac))
            : eval_ease(static_cast<EaseType>(prev.planet_ease), frac);
        u_re = (static_cast<double>(loops) + part_seg) / parts;
    }
    ap.orbit_radius = prev.radius_scale + (nxt.radius_scale - prev.radius_scale) * static_cast<float>(u_re);

    if (prev.hold_length >= 0) {
        const double exit_rad = static_cast<double>(prev.angle_deg) * DEG2RAD;
        const double next_r = static_cast<double>(nxt.radius_scale);
        if (nxt.stick_to_floor) {
            const TileMoveEval mp = eval_tile_move_at(chart, static_cast<int32_t>(prev_idx), eval_t_ns);
            const TileMoveEval mn = eval_tile_move_at(chart, static_cast<int32_t>(land_idx), eval_t_ns);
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
        // Hold bob（scrPlanet.cs:342-345, 518-521, 546）：只抖被选球（pivot），不抖公转球与第三球（orbit_c）
        const double bob = (prev.hold_tiles > 0.0f)
            ? (0.1 * std::sin((static_cast<double>(prev.angle_deg) - ap.orbit_deg) * DEG2RAD))
            : 0.0;
        ap.pivot_x = prev.x + ap.hold_off_x + bob;
        ap.pivot_y = prev.y + ap.hold_off_y + bob;
        ap.orbit_cx = prev.x + ap.hold_off_x;
        ap.orbit_cy = prev.y + ap.hold_off_y;
        if (prev.stick_to_floor) {
            const TileMoveEval mp_rot = eval_tile_move_at(chart, static_cast<int32_t>(prev_idx), eval_t_ns);
            ap.orbit_deg += mp_rot.drot_deg;
        }
    } else if (prev.stick_to_floor) {
        const TileMoveEval mp = eval_tile_move_at(chart, static_cast<int32_t>(prev_idx), eval_t_ns);
        ap.pivot_x = prev.x + mp.dx;
        ap.pivot_y = prev.y + mp.dy;
        ap.orbit_cx = ap.pivot_x;
        ap.orbit_cy = ap.pivot_y;
        ap.orbit_deg += mp.drot_deg;
    }

    // 手玩失败 Crumble（0.5s 缩圈 + Hold 死亡飞出）与 Fail2（死亡爆炸）
    if (is_fail1) {
        const double crumble = std::clamp(1.0 - play->fail_seconds / 0.5, 0.0, 1.0);
        ap.orbit_radius *= static_cast<float>(crumble);
        if (play->fail_was_hold && u < 0.99) {
            double death_cw = cw_rad_from_yup(static_cast<double>(prev.angle_deg));
            if (prev.stick_to_floor) {
                const TileMoveEval mp_d = eval_tile_move_at(chart, static_cast<int32_t>(prev_idx), eval_t_ns);
                const TileMoveEval mn_d = eval_tile_move_at(chart, static_cast<int32_t>(land_idx), eval_t_ns);
                death_cw = std::atan2((nxt.x + mn_d.dx) - (prev.x + mp_d.dx),
                                      (nxt.y + mn_d.dy) - (prev.y + mp_d.dy));
            }
            const double init_cw = cw_rad_from_yup(start_deg);
            const double sgn = (std::sin(init_cw - death_cw) < 0.0) ? 1.0 : -1.0;
            uint64_t h = (static_cast<uint64_t>(prev_idx) * 0x9E3779B97F4A7C15ULL) ^
                         static_cast<uint64_t>(play->fail_t_ns);
            h = (h ^ (h >> 30)) * 0xBF58476D1CE4E5B9ULL;
            h = (h ^ (h >> 27)) * 0x94D049BB133111EBULL;
            h ^= (h >> 31);
            const double u_rand = static_cast<double>(h & 0xFFFFFFULL) / 16777216.0;
            const double rand_scatter = (u_rand * 2.0 - 1.0) * (PI / 6.0);
            const double move_cw = death_cw + rand_scatter - PI * 0.5;
            const double spd = (8.0 / 1.5) * play->fail_seconds * sgn;
            const double dx = spd * std::sin(move_cw);
            const double dy = spd * std::cos(move_cw);
            ap.pivot_x += dx;
            ap.pivot_y += dy;
            ap.orbit_cx += dx;
            ap.orbit_cy += dy;
        }
    } else if (is_fail2) {
        ap.orbit_radius = 0.0f;
        ap.planets_dead = true;
        ap.explode_age = static_cast<float>(std::max(0.0, play->fail_seconds - 0.5));
        ap.explode_size = 1.0f;
    }

    // 三球 Twirl swirlTween（scrPlanet.cs:497-548, 1063-1083）
    double swirl_t = 0.0;
    double normal_deg = 0.0;
    if (prev.planets == 3 && (prev.icon_flags & ICON_TWIRL) && prev_idx > 0 && tiles[prev_idx - 1].planets == 3) {
        const double dur = std::max(1e-6, 0.5 * static_cast<double>(nxt.dt_ns) * 1e-9);
        const double el_s = std::max(0.0, static_cast<double>(eval_t_ns - prev.t_ns) * 1e-9);
        swirl_t = 1.0 - eval_ease(EaseType::OutSine, std::clamp(el_s / dur, 0.0, 1.0));
        if (swirl_t > 1e-6) {
            const double prev_entry_deg = wrap360(static_cast<double>(tiles[prev_idx - 1].angle_deg) + 180.0);
            const double ea = cw_rad_from_yup(prev_entry_deg);
            double xa = cw_rad_from_yup(static_cast<double>(prev.angle_deg));
            if (std::abs(ea - xa) > 2.0 * PI) xa += (xa < ea ? 2.0 : -2.0) * PI;
            const double adiff = mod2pi(std::abs(ea - xa));
            const double u_sw = std::clamp(u, 0.0, 1.0);
            const double norm_cw = (adiff < 1e-4 || adiff > 2.0 * PI - 1e-4)
                ? ea
                : ((ea > xa) ? (ea + (xa + PI - ea) * u_sw) : (ea + (xa - PI - ea) * u_sw));
            normal_deg = 90.0 - norm_cw * (180.0 / PI);
        }
    }

    place_planets(ap, ap.orbit_deg, dir_chir, (prev.planets == 3) ? 1.0 : 0.0, 0.0, swirl_t, normal_deg);
    return ap;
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
[[maybe_unused]] static double pick_dir(double start_deg, double target_deg, double sweep_deg, double pref) {
    if (sweep_deg <= 1e-9) return pref;
    const double e_pref = sweep_residual(start_deg, target_deg, pref * sweep_deg);
    const double e_other = sweep_residual(start_deg, target_deg, -pref * sweep_deg);
    return (e_other + 0.75 < e_pref) ? -pref : pref;
}

AutoPlayState eval_autoplay(const Chart& chart, int64_t t_ns) {
    return eval_core(chart, t_ns, nullptr);
}

AutoPlayState eval_planet_play(const Chart& chart, int64_t t_ns, const PlayPlanetInput& in) {
    return eval_core(chart, t_ns, &in);
}
