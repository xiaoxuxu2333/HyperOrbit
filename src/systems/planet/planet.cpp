// systems/planet/planet.cpp — 行星角求值（6.561 从 renderer_parts\core.inl 156-357 行原样搬出）
//   依赖：Chart/Tile（track）、TileMoveEval + eval_tile_move_at（post\vfx）、eval_ease（easing）。
//   渲染 TU 反而不依赖它之后，行星角的真值只有这一处实现。
#include "systems/planet/planet.h"

#include "systems/time/time.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>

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

    // 6.758: FreeRoam 行星位置与旋转求值（手玩 + 自动播放）
    if (play && play->freeroam_active) {
        ap.pivot_x = play->freeroam_x;
        ap.pivot_y = play->freeroam_y;
        ap.orbit_cx = ap.pivot_x;
        ap.orbit_cy = ap.pivot_y;
        ap.orbit_radius = prev.radius_scale;
        const double dir = play->freeroam_cw ? -1.0 : 1.0;
        if (play->freeroam_step_count & 1) std::swap(ap.p0_id, ap.p1_id);
        if (play->freeroam_exiting) {
            const double rem_s = static_cast<double>(nxt.t_ns - eval_t_ns) / 1e9;
            const double deg_per_s = 180.0 / ho::time::beat_s(prev.bpm, pitch);
            ap.orbit_deg = static_cast<double>(prev.angle_deg) - dir * rem_s * deg_per_s;
        } else {
            ap.orbit_deg = play->freeroam_orbit_deg;
        }
        place_planets(ap, ap.orbit_deg, dir, (prev.planets == 3) ? 1.0 : 0.0, 0.0, 0.0, 0.0);
        return ap;
    }
    if (!play && !chart.freeroam_regions.empty()) {
        const int32_t ridx = chart.freeroam_region_for(prev_idx);
        if (ridx >= 0 && static_cast<size_t>(ridx) < chart.freeroam_regions.size()) {
            const auto& reg = chart.freeroam_regions[static_cast<size_t>(ridx)];
            double px = prev.x, py = prev.y;
            if (reg.start_gx >= 0 && reg.start_gy >= 0) {
                const auto& scell = reg.cells[static_cast<size_t>(reg.start_gy) * static_cast<size_t>(reg.width) +
                                              static_cast<size_t>(reg.start_gx)];
                px = static_cast<double>(scell.x);
                py = static_cast<double>(scell.y);
            }
            if (eval_t_ns >= reg.exit_start_ns && reg.exit_move_dur_ns > 0) {
                const double u_fr = std::clamp(
                    static_cast<double>(eval_t_ns - reg.exit_start_ns) / static_cast<double>(reg.exit_move_dur_ns),
                    0.0, 1.0);
                const double k_fr = static_cast<double>(eval_ease(reg.out_ease, u_fr));
                px = px + (reg.end_x - px) * k_fr;
                py = py + (reg.end_y - py) * k_fr;
            } else if (eval_t_ns >= reg.exit_start_ns) {
                px = reg.end_x;
                py = reg.end_y;
            }
            ap.pivot_x = px;
            ap.pivot_y = py;
            ap.orbit_cx = px;
            ap.orbit_cy = py;
            ap.orbit_radius = prev.radius_scale;
            const double dir = (prev.chir >= 0) ? -1.0 : 1.0;
            const double rem_s = static_cast<double>(nxt.t_ns - eval_t_ns) / 1e9;
            const double deg_per_s = 180.0 / ho::time::beat_s(prev.bpm, pitch);
            ap.orbit_deg = static_cast<double>(prev.angle_deg) - dir * rem_s * deg_per_s;
            place_planets(ap, ap.orbit_deg, dir, (prev.planets == 3) ? 1.0 : 0.0, 0.0, 0.0, 0.0);
            return ap;
        }
    }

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

struct TileArcBasis {
    double dir_chir = -1.0;
    double start_deg = 0.0;
    double total_sweep = 180.0;
    double extra_deg = 0.0;
    double base_anchor = 0.0;
    bool has_cosmetic = false;
    double cosmetic0_cw = 0.0;
    double cdur_s = 0.0;
    bool has_mp_hold = false;
    double hd_dur = 0.0;
};

TileArcBasis make_tile_arc_basis(const Chart& chart, const Tile& prev, const Tile& nxt, double pitch) {
    TileArcBasis b;
    b.dir_chir = (prev.chir >= 0) ? -1.0 : 1.0;
    b.start_deg = static_cast<double>(nxt.start_deg);
    const double end_deg = static_cast<double>(prev.angle_deg);
    b.total_sweep = (b.dir_chir < 0.0) ? wrap360(b.start_deg - end_deg) : wrap360(end_deg - b.start_deg);
    if (b.total_sweep < 1e-3) b.total_sweep = 360.0;
    if (prev.hold_length > 0) b.total_sweep += static_cast<double>(prev.hold_length) * 360.0;
    b.extra_deg = (prev.extra_beats > 0.0f) ? (static_cast<double>(prev.extra_beats) * 180.0) : 0.0;
    b.total_sweep += b.extra_deg;
    b.base_anchor = b.start_deg - b.dir_chir * b.extra_deg;

    if (prev.extra_beats > 0.0f && prev.pause_corr != 0) {
        const int num = (prev.chir >= 0) ? 1 : -1;
        const double num2 = mod2pi(cw_rad_from_yup(b.start_deg));
        const double num6 = mod2pi(cw_rad_from_yup(b.start_deg - b.dir_chir * b.extra_deg));
        const double num7 = static_cast<double>(prev.pause_corr) * (num2 - num6) *
                            static_cast<double>(num) * ((num6 < num2) ? 1.0 : -1.0);
        b.cosmetic0_cw = -num7;
        b.cdur_s = ho::time::beat_s(prev.bpm, pitch);
        b.has_cosmetic = (b.cdur_s > 1e-9);
    }
    if (prev.planets == 3 && prev.hold_length >= 0) {
        const double tile_dur_s = std::max(1e-6, static_cast<double>(nxt.dt_ns) * 1e-9);
        const double crot0 = 60.0 / std::max(1e-6, std::abs(chart.settings.bpm));
        const double fl_spd = std::abs(prev.bpm) / std::max(1e-6, std::abs(chart.settings.bpm));
        b.hd_dur = std::min(0.5 * tile_dur_s, (crot0 * fl_spd) / pitch);
        b.has_mp_hold = true;
    }
    return b;
}

void eval_tile_angle_radius_at(const Tile& prev, const Tile& nxt, const TileArcBasis& b,
                               int64_t eval_t_ns, bool allow_overrun,
                               double& out_deg, float& out_radius) {
    double u = 1.0;
    if (nxt.dt_ns > 0) {
        u = static_cast<double>(eval_t_ns - prev.t_ns) / static_cast<double>(nxt.dt_ns);
        if (!allow_overrun) u = std::clamp(u, 0.0, 1.0);
    }
    double cosmetic_deg = 0.0;
    if (b.has_cosmetic) {
        const double elapsed_s = std::max(0.0, static_cast<double>(eval_t_ns - prev.t_ns) * 1e-9);
        if (elapsed_s < b.cdur_s) {
            const double e_out = eval_ease(EaseType::OutSine, std::clamp(elapsed_s / b.cdur_s, 0.0, 1.0));
            cosmetic_deg = -(b.cosmetic0_cw * (1.0 - e_out)) * (180.0 / PI);
        }
    }
    double mp_hold_deg = 0.0;
    if (b.has_mp_hold) {
        const double el_s = std::max(0.0, static_cast<double>(eval_t_ns - prev.t_ns) * 1e-9);
        const double mp_t = eval_ease(EaseType::OutExpo, std::clamp(el_s / std::max(1e-6, b.hd_dur), 0.0, 1.0));
        mp_hold_deg = (1.0 - u) * mp_t * 60.0;
    }
    const double raw_orbit_deg = b.base_anchor + b.dir_chir * b.total_sweep * u + cosmetic_deg + mp_hold_deg;
    const double u_in = (raw_orbit_deg - b.base_anchor) / (b.dir_chir * b.total_sweep);
    double u_eased = u_in;
    if (prev.planet_ease != static_cast<uint8_t>(EaseType::Linear) && prev.planet_ease_parts > 0 && u >= 0.0 && u_in >= 0.0) {
        const double parts = static_cast<double>(prev.planet_ease_parts);
        const double num3 = u_in * parts;
        const int loops = static_cast<int>(std::floor(std::fabs(num3)));
        const double frac = num3 - static_cast<double>(loops);
        const double part_deg = b.total_sweep / parts;
        const double part_seg = ((loops % 2 != 0) && prev.planet_ease_behavior != 1)
            ? part_deg - part_deg * eval_ease(static_cast<EaseType>(prev.planet_ease), 1.0 - frac)
            : part_deg * eval_ease(static_cast<EaseType>(prev.planet_ease), frac);
        u_eased = (part_deg * static_cast<double>(loops) + part_seg) / b.total_sweep;
    }
    out_deg = b.base_anchor + b.dir_chir * b.total_sweep * u_eased;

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
    out_radius = prev.radius_scale + (nxt.radius_scale - prev.radius_scale) * static_cast<float>(u_re);
}

struct JoinTracker {
    struct State {
        bool has_end = false;
        double end_x = 0.0;
        double end_y = 0.0;
        double end_t = 0.0;
    };
    State s[3]{};

    bool is_continuous(uint8_t pid, double sx, double sy, double t0) const {
        const State& st = s[pid % 3];
        if (!st.has_end) return false;
        if (std::abs(t0 - st.end_t) >= 1e-4) return false;
        const double dx = sx - st.end_x;
        const double dy = sy - st.end_y;
        return (dx * dx + dy * dy) < 1e-6;
    }

    void record(uint8_t pid, double ex, double ey, double t1) {
        State& st = s[pid % 3];
        st.has_end = true;
        st.end_x = ex;
        st.end_y = ey;
        st.end_t = t1;
    }
};

void emit_seg_prim(std::vector<TrailPrimitive>& out, JoinTracker& tracker, uint8_t pid,
                   double x0, double y0, double x1, double y1,
                   float life0, float life1, double t0_s, double t1_s,
                   bool outer_cap0, bool outer_cap1) {
    if (life0 <= 0.004f && life1 <= 0.004f) return;
    const double dx = x1 - x0;
    const double dy = y1 - y0;
    const double dist2 = dx * dx + dy * dy;
    if (dist2 <= 1e-8 || dist2 > 12.25) return;

    const bool cap0 = outer_cap0 && !tracker.is_continuous(pid, x0, y0, t0_s);
    TrailPrimitive tp;
    tp.kind = TrailPrimitive::Kind::Segment;
    tp.planet_id = pid;
    tp.life0 = life0;
    tp.life1 = life1;
    tp.cap0 = cap0;
    tp.cap1 = outer_cap1;
    tp.x0 = static_cast<float>(x0);
    tp.y0 = static_cast<float>(y0);
    tp.x1 = static_cast<float>(x1);
    tp.y1 = static_cast<float>(y1);
    out.push_back(tp);
    tracker.record(pid, x1, y1, t1_s);
}

void emit_arc_split(std::vector<TrailPrimitive>& out, JoinTracker& tracker, uint8_t pid,
                    double cx, double cy, double r0, double r1,
                    double ang0_rad, double sweep_rad,
                    float life0, float life1, double t0_s, double t1_s,
                    bool outer_cap0, bool outer_cap1) {
    if (life0 <= 0.004f && life1 <= 0.004f) return;
    const double sx = cx + r0 * std::cos(ang0_rad);
    const double sy = cy + r0 * std::sin(ang0_rad);
    const double ex = cx + r1 * std::cos(ang0_rad + sweep_rad);
    const double ey = cy + r1 * std::sin(ang0_rad + sweep_rad);

    if (std::abs(sweep_rad) < 1e-5) {
        if (std::abs(r1 - r0) < 1e-4) return;
        emit_seg_prim(out, tracker, pid, sx, sy, ex, ey, life0, life1, t0_s, t1_s, outer_cap0, outer_cap1);
        return;
    }
    if (std::max(r0, r1) < 0.02) {
        emit_seg_prim(out, tracker, pid, sx, sy, ex, ey, life0, life1, t0_s, t1_s, outer_cap0, outer_cap1);
        return;
    }

    const int n = (std::abs(sweep_rad) > PI + 1e-4)
        ? static_cast<int>(std::ceil(std::abs(sweep_rad) / PI))
        : 1;
    const bool start_cap0 = outer_cap0 && !tracker.is_continuous(pid, sx, sy, t0_s);
    for (int i = 0; i < n; ++i) {
        const double f0 = static_cast<double>(i) / static_cast<double>(n);
        const double f1 = static_cast<double>(i + 1) / static_cast<double>(n);
        TrailPrimitive tp;
        tp.kind = TrailPrimitive::Kind::Arc;
        tp.planet_id = pid;
        tp.life0 = life0 + (life1 - life0) * static_cast<float>(f0);
        tp.life1 = life0 + (life1 - life0) * static_cast<float>(f1);
        tp.cap0 = (i == 0) ? start_cap0 : false;
        tp.cap1 = (i == n - 1) ? outer_cap1 : false;
        tp.cx = static_cast<float>(cx);
        tp.cy = static_cast<float>(cy);
        tp.r0 = static_cast<float>(r0 + (r1 - r0) * f0);
        tp.r1 = static_cast<float>(r0 + (r1 - r0) * f1);
        tp.ang0_rad = static_cast<float>(ang0_rad + sweep_rad * f0);
        tp.sweep_rad = static_cast<float>(sweep_rad * (f1 - f0));
        out.push_back(tp);
    }
    tracker.record(pid, ex, ey, t1_s);
}

void extract_planet_pos(const AutoPlayState& ap, double (&px)[3], double (&py)[3]) {
    px[0] = px[1] = px[2] = ap.pivot_x;
    py[0] = py[1] = py[2] = ap.pivot_y;
    px[ap.p1_id % 3] = ap.p1_x;
    py[ap.p1_id % 3] = ap.p1_y;
    if (ap.p3_visible) {
        px[ap.p2_id % 3] = ap.p3_x;
        py[ap.p2_id % 3] = ap.p3_y;
    }
}

void emit_sampled_curve(std::vector<TrailPrimitive>& out, JoinTracker& tracker,
                        const Chart& chart, size_t cur_tile, bool allow_overrun,
                        double seg_t0, double seg_t1, double est_sweep_deg,
                        const std::function<float(double)>& life_at, uint8_t emit_mask) {
    if (seg_t1 <= seg_t0 + 1e-9) return;
    const double dt = seg_t1 - seg_t0;
    const int n_by_deg = static_cast<int>(std::ceil(std::abs(est_sweep_deg) / 4.0));
    const int n_by_time = static_cast<int>(std::ceil(dt / 0.02));
    const int steps = std::clamp(std::max({4, n_by_deg, n_by_time}), 4, 2400);

    PlayPlanetInput pin{};
    pin.cur_tile = cur_tile;
    pin.flow_state = 4;
    pin.allow_overrun = allow_overrun;

    AutoPlayState ap0 = eval_core(chart, static_cast<int64_t>(std::llround(seg_t0 * 1e9)), &pin);
    double prev_x[3]{}, prev_y[3]{};
    extract_planet_pos(ap0, prev_x, prev_y);
    const float l0_init = life_at(seg_t0);
    double prev_t[3] = {seg_t0, seg_t0, seg_t0};
    float prev_life[3] = {l0_init, l0_init, l0_init};

    for (int i = 1; i <= steps; ++i) {
        const double f = static_cast<double>(i) / static_cast<double>(steps);
        const double t1 = seg_t0 + dt * f;
        AutoPlayState ap1 = eval_core(chart, static_cast<int64_t>(std::llround(t1 * 1e9)), &pin);
        double cur_x[3]{}, cur_y[3]{};
        extract_planet_pos(ap1, cur_x, cur_y);
        const float cur_life = life_at(t1);
        const bool is_last = (i == steps);
        for (uint8_t pid = 0; pid < 3; ++pid) {
            if ((emit_mask & (1u << pid)) == 0 || (ap1.active_mask & (1u << pid)) == 0) continue;
            const double ddx = cur_x[pid] - prev_x[pid];
            const double ddy = cur_y[pid] - prev_y[pid];
            if (!is_last && (ddx * ddx + ddy * ddy) < 0.015 * 0.015) continue;
            emit_seg_prim(out, tracker, pid, prev_x[pid], prev_y[pid], cur_x[pid], cur_y[pid],
                          prev_life[pid], cur_life, prev_t[pid], t1, true, true);
            prev_x[pid] = cur_x[pid];
            prev_y[pid] = cur_y[pid];
            prev_t[pid] = t1;
            prev_life[pid] = cur_life;
        }
    }
}

bool tile_move_is_dynamic(const Chart& chart, int32_t tile_idx, double t0_s, double t1_s, TileMoveEval& out_m0) {
    out_m0 = eval_tile_move_at(chart, tile_idx, static_cast<int64_t>(std::llround(t0_s * 1e9)));
    const double tm_s = 0.5 * (t0_s + t1_s);
    const TileMoveEval mm = eval_tile_move_at(chart, tile_idx, static_cast<int64_t>(std::llround(tm_s * 1e9)));
    const TileMoveEval m1 = eval_tile_move_at(chart, tile_idx, static_cast<int64_t>(std::llround(t1_s * 1e9)));
    auto diff = [](const TileMoveEval& a, const TileMoveEval& b) {
        return std::abs(a.dx - b.dx) > 1e-4 || std::abs(a.dy - b.dy) > 1e-4 ||
               std::abs(a.drot_deg - b.drot_deg) > 1e-4;
    };
    return diff(out_m0, mm) || diff(out_m0, m1);
}
}  // namespace

void build_planet_trails(const Chart& chart, const TrailBuildInput& in,
                         std::vector<TrailPrimitive>& out) {
    out.clear();
    const size_t PLAY = chart.playable();
    if (PLAY == 0 || in.trail_life_sec <= 1e-6) return;

    const auto& tiles = chart.tiles;
    const double pitch = ho::time::pitch_mul(chart.settings.song_pitch);
    const bool play_fail = in.play_mode && (in.flow_state == 5 || in.flow_state == 6);
    const double t_end_s = play_fail ? in.fail_t_sec : in.t_now_sec;
    const double age_bias_s = play_fail ? std::max(0.0, in.fail_seconds) : 0.0;
    const double eff_life_rem = std::max(0.0, in.trail_life_sec - age_bias_s);
    const double t_min_s = std::max(in.t_origin_sec, t_end_s - eff_life_rem);

    auto life_at = [&](double ts) -> float {
        return static_cast<float>(std::clamp(1.0 - (t_end_s - ts + age_bias_s) / in.trail_life_sec, 0.0, 1.0));
    };

    JoinTracker tracker;

    if (t_end_s > t_min_s + 1e-9) {
        const int64_t first_land_ns = (PLAY > 1) ? tiles[1].t_ns : chart.countdown_ns;
        const double first_land_s = static_cast<double>(first_land_ns) * 1e-9;

        // 1. 倒计时区间
        if (t_min_s < first_land_s - 1e-9) {
            const double seg_t0 = t_min_s;
            const double seg_t1 = (PLAY <= 1 || (in.play_mode && in.play_cur_tile == 0))
                ? std::min(t_end_s, first_land_s)
                : std::min(t_end_s, first_land_s);
            if (seg_t1 > seg_t0 + 1e-9) {
                const double dir = (tiles[0].chir >= 0) ? -1.0 : 1.0;
                const double deg_per_s = 180.0 / ho::time::beat_s(tiles[0].bpm, pitch);
                const double sweep_deg = dir * (seg_t1 - seg_t0) * deg_per_s;
                TileMoveEval m0{};
                if (tiles[0].stick_to_floor && tile_move_is_dynamic(chart, 0, seg_t0, seg_t1, m0)) {
                    emit_sampled_curve(out, tracker, chart, 0, false, seg_t0, seg_t1, sweep_deg, life_at, 0x7u);
                } else {
                    const double cx = tiles[0].x + (tiles[0].stick_to_floor ? m0.dx : 0.0);
                    const double cy = tiles[0].y + (tiles[0].stick_to_floor ? m0.dy : 0.0);
                    const double rot_off = tiles[0].stick_to_floor ? m0.drot_deg : 0.0;
                    const double ang0_deg = tiles[0].angle_deg - dir * (first_land_s - seg_t0) * deg_per_s + rot_off;
                    const float l0 = life_at(seg_t0);
                    const float l1 = life_at(seg_t1);
                    const double r = static_cast<double>(tiles[0].radius_scale);
                    emit_arc_split(out, tracker, tiles[0].planet_next(), cx, cy, r, r,
                                   ang0_deg * DEG2RAD, sweep_deg * DEG2RAD, l0, l1, seg_t0, seg_t1, true, true);
                    if (tiles[0].planets == 3) {
                        const double p2_ang0 = ang0_deg - dir * 60.0;
                        emit_arc_split(out, tracker, tiles[0].planet_third(), cx, cy, r, r,
                                       p2_ang0 * DEG2RAD, sweep_deg * DEG2RAD, l0, l1, seg_t0, seg_t1, true, true);
                    }
                }
            }
        }

        // 2. 可玩砖区间 [lo, hi]
        const int64_t t_end_ns = static_cast<int64_t>(std::llround(t_end_s * 1e9));
        if (PLAY > 1 && (t_end_ns > first_land_ns || (in.play_mode && in.play_cur_tile > 0))) {
            const int64_t t_min_ns = static_cast<int64_t>(std::llround(t_min_s * 1e9));
            size_t lo = 0;
            if (t_min_ns > first_land_ns) {
                auto it_lo = std::upper_bound(tiles.begin() + 1, tiles.begin() + static_cast<ptrdiff_t>(PLAY), t_min_ns,
                    [](int64_t val, const Tile& t) { return val < t.t_ns; });
                lo = static_cast<size_t>(it_lo - tiles.begin());
                if (lo > 0) --lo;
            }
            size_t hi = PLAY - 2;
            if (in.play_mode) {
                hi = std::min(in.play_cur_tile, PLAY - 2);
            } else {
                auto it_hi = std::upper_bound(tiles.begin() + 1, tiles.begin() + static_cast<ptrdiff_t>(PLAY), t_end_ns,
                    [](int64_t val, const Tile& t) { return val < t.t_ns; });
                hi = static_cast<size_t>(it_hi - tiles.begin());
                if (hi > 0) --hi;
                hi = std::min(hi, PLAY - 2);
            }

            for (size_t k = lo; k <= hi; ++k) {
                const Tile& prev = tiles[k];
                const Tile& nxt = tiles[k + 1];
                if (nxt.dt_ns <= 0) continue;

                const double tile_t0 = static_cast<double>(prev.t_ns) * 1e-9;
                const double tile_t1 = static_cast<double>(nxt.t_ns) * 1e-9;
                const double tile_dur = static_cast<double>(nxt.dt_ns) * 1e-9;
                const bool is_play_cur = in.play_mode && (k == in.play_cur_tile);

                double seg_t0 = std::max(t_min_s, tile_t0);
                double seg_t1 = is_play_cur ? t_end_s : std::min(t_end_s, tile_t1);
                if (in.play_mode && k + 1 == in.play_cur_tile && t_end_s < tile_t1) {
                    const double cut_t = (in.last_hit_sec >= tile_t0) ? in.last_hit_sec : t_end_s;
                    seg_t1 = std::min(seg_t1, cut_t);
                }
                if (is_play_cur && t_end_s < tile_t0 && in.last_hit_sec >= 0.0) {
                    seg_t0 = std::max(t_min_s, in.last_hit_sec);
                }
                if (seg_t1 <= seg_t0 + 1e-9) continue;

                const TileArcBasis basis = make_tile_arc_basis(chart, prev, nxt, pitch);
                const double est_sweep = basis.total_sweep * ((seg_t1 - seg_t0) / std::max(1e-9, tile_dur));

                TileMoveEval m0{};
                const bool dyn_stick = prev.stick_to_floor && tile_move_is_dynamic(chart, static_cast<int32_t>(k), seg_t0, seg_t1, m0);
                if (prev.hold_length >= 0 || dyn_stick) {
                    emit_sampled_curve(out, tracker, chart, k, is_play_cur, seg_t0, seg_t1, est_sweep, life_at, 0x7u);
                    continue;
                }

                const double off_x = prev.stick_to_floor ? m0.dx : 0.0;
                const double off_y = prev.stick_to_floor ? m0.dy : 0.0;
                const double rot_off = prev.stick_to_floor ? m0.drot_deg : 0.0;
                const double cx = prev.x + off_x;
                const double cy = prev.y + off_y;

                double arc_t0 = seg_t0;
                const bool has_swirl = (prev.planets == 3 && (prev.icon_flags & ICON_TWIRL) &&
                                        k > 0 && tiles[k - 1].planets == 3);
                if (has_swirl) {
                    const double swirl_end = tile_t0 + 0.5 * tile_dur;
                    if (seg_t0 < swirl_end - 1e-9) {
                        const double st1 = std::min(seg_t1, swirl_end);
                        const double sw_est = basis.total_sweep * ((st1 - seg_t0) / std::max(1e-9, tile_dur));
                        emit_sampled_curve(out, tracker, chart, k, is_play_cur, seg_t0, st1, sw_est, life_at, 0x7u);
                        arc_t0 = st1;
                    }
                }
                if (seg_t1 <= arc_t0 + 1e-9) continue;

                const bool non_linear = (prev.planet_ease != static_cast<uint8_t>(EaseType::Linear) && prev.planet_ease_parts > 0) ||
                                        basis.has_cosmetic || basis.has_mp_hold;
                if (non_linear) {
                    const double sub_est = basis.total_sweep * ((seg_t1 - arc_t0) / std::max(1e-9, tile_dur));
                    const int sub_n = std::clamp(static_cast<int>(std::ceil(std::abs(sub_est) / 15.0)), 8, 256);
                    double da = 0.0;
                    float ra = 1.0f;
                    eval_tile_angle_radius_at(prev, nxt, basis, static_cast<int64_t>(std::llround(arc_t0 * 1e9)),
                                              is_play_cur, da, ra);
                    da += rot_off;
                    double ta = arc_t0;
                    float la = life_at(ta);
                    double prev_d = da;
                    float prev_r = ra;
                    double prev_t = ta;
                    float prev_l = la;
                    int prev_sign = 0;
                    bool first_emitted = true;
                    for (int s = 1; s <= sub_n; ++s) {
                        const double f = static_cast<double>(s) / static_cast<double>(sub_n);
                        const double tb = arc_t0 + (seg_t1 - arc_t0) * f;
                        double db = 0.0;
                        float rb = 1.0f;
                        eval_tile_angle_radius_at(prev, nxt, basis, static_cast<int64_t>(std::llround(tb * 1e9)),
                                                  is_play_cur, db, rb);
                        db += rot_off;
                        const float lb = life_at(tb);
                        const double step_sw = db - prev_d;
                        const int cur_sign = (step_sw > 1e-4) ? 1 : ((step_sw < -1e-4) ? -1 : prev_sign);
                        const bool reversed = (prev_sign != 0 && cur_sign != 0 && cur_sign != prev_sign);
                        const bool is_last = (s == sub_n);
                        if (reversed) {
                            const double sw_emit = prev_d - da;
                            if (std::abs(sw_emit) > 1e-4 || std::abs(prev_r - ra) > 1e-4f) {
                                emit_arc_split(out, tracker, prev.planet_next(), cx, cy, ra, prev_r,
                                               da * DEG2RAD, sw_emit * DEG2RAD, la, prev_l, ta, prev_t, first_emitted, true);
                                if (prev.planets == 3) {
                                    emit_arc_split(out, tracker, prev.planet_third(), cx, cy, ra, prev_r,
                                                   (da - basis.dir_chir * 60.0) * DEG2RAD, sw_emit * DEG2RAD,
                                                   la, prev_l, ta, prev_t, first_emitted, true);
                                }
                                first_emitted = false;
                            }
                            ta = prev_t; da = prev_d; ra = prev_r; la = prev_l;
                        }
                        if (is_last) {
                            const double sw_emit = db - da;
                            if (std::abs(sw_emit) > 1e-4 || std::abs(rb - ra) > 1e-4f) {
                                emit_arc_split(out, tracker, prev.planet_next(), cx, cy, ra, rb,
                                               da * DEG2RAD, sw_emit * DEG2RAD, la, lb, ta, tb, first_emitted, true);
                                if (prev.planets == 3) {
                                    emit_arc_split(out, tracker, prev.planet_third(), cx, cy, ra, rb,
                                                   (da - basis.dir_chir * 60.0) * DEG2RAD, sw_emit * DEG2RAD,
                                                   la, lb, ta, tb, first_emitted, true);
                                }
                            }
                        }
                        prev_d = db; prev_r = rb; prev_t = tb; prev_l = lb;
                        if (cur_sign != 0) prev_sign = cur_sign;
                    }
                } else {
                    double u0 = (arc_t0 - tile_t0) / tile_dur;
                    double u1 = (seg_t1 - tile_t0) / tile_dur;
                    if (!is_play_cur) {
                        u0 = std::clamp(u0, 0.0, 1.0);
                        u1 = std::clamp(u1, 0.0, 1.0);
                    }
                    const double ang0_deg = basis.base_anchor + basis.dir_chir * basis.total_sweep * u0 + rot_off;
                    const double sweep_deg = basis.dir_chir * basis.total_sweep * (u1 - u0);
                    const double ur0 = std::clamp(u0, 0.0, 1.0);
                    const double ur1 = std::clamp(u1, 0.0, 1.0);
                    const double r0 = static_cast<double>(prev.radius_scale) +
                                      static_cast<double>(nxt.radius_scale - prev.radius_scale) * ur0;
                    const double r1 = static_cast<double>(prev.radius_scale) +
                                      static_cast<double>(nxt.radius_scale - prev.radius_scale) * ur1;
                    const float l0 = life_at(arc_t0);
                    const float l1 = life_at(seg_t1);
                    emit_arc_split(out, tracker, prev.planet_next(), cx, cy, r0, r1,
                                   ang0_deg * DEG2RAD, sweep_deg * DEG2RAD, l0, l1, arc_t0, seg_t1, true, true);
                    if (prev.planets == 3) {
                        emit_arc_split(out, tracker, prev.planet_third(), cx, cy, r0, r1,
                                       (ang0_deg - basis.dir_chir * 60.0) * DEG2RAD, sweep_deg * DEG2RAD,
                                       l0, l1, arc_t0, seg_t1, true, true);
                    }
                }
            }
        }

        // 3. 末砖之后
        const Tile& last = tiles[PLAY - 1];
        if (t_end_ns > last.t_ns && (!in.play_mode || in.play_cur_tile + 1 >= PLAY)) {
            const double last_t_s = static_cast<double>(last.t_ns) * 1e-9;
            const double seg_t0 = std::max(t_min_s, last_t_s);
            const double seg_t1 = t_end_s;
            if (seg_t1 > seg_t0 + 1e-9) {
                const double dir = (last.chir >= 0) ? -1.0 : 1.0;
                const double deg_per_s = 180.0 / ho::time::beat_s(last.bpm, pitch);
                const double sweep_deg = dir * (seg_t1 - seg_t0) * deg_per_s;
                TileMoveEval ml{};
                if (last.stick_to_floor && tile_move_is_dynamic(chart, static_cast<int32_t>(PLAY - 1), seg_t0, seg_t1, ml)) {
                    emit_sampled_curve(out, tracker, chart, PLAY - 1, true, seg_t0, seg_t1, sweep_deg, life_at, 0x7u);
                } else {
                    const double cx = last.x + (last.stick_to_floor ? ml.dx : 0.0);
                    const double cy = last.y + (last.stick_to_floor ? ml.dy : 0.0);
                    const double rot_off = last.stick_to_floor ? ml.drot_deg : 0.0;
                    double start_post_deg = (PLAY >= 2)
                        ? wrap360(static_cast<double>(tiles[PLAY - 2].angle_deg) + 180.0)
                        : wrap360(static_cast<double>(last.angle_deg) + 180.0);
                    if (last.planets == 3 && !last.prev_midspin()) start_post_deg += dir * 60.0;
                    const double ang0_deg = start_post_deg + dir * (seg_t0 - last_t_s) * deg_per_s + rot_off;
                    const double r = static_cast<double>(last.radius_scale);
                    const float l0 = life_at(seg_t0);
                    const float l1 = life_at(seg_t1);

                    // 公转球 p1 始终是纯圆弧
                    emit_arc_split(out, tracker, last.planet_next(), cx, cy, r, r,
                                   ang0_deg * DEG2RAD, sweep_deg * DEG2RAD, l0, l1, seg_t0, seg_t1, true, true);
                    if (last.planets == 3) {
                        const double end_tween_s = last_t_s + 0.3;
                        if (seg_t0 < end_tween_s - 1e-9) {
                            const double st1 = std::min(seg_t1, end_tween_s);
                            const double sw_est = dir * (st1 - seg_t0) * deg_per_s;
                            const uint8_t p2_mask = static_cast<uint8_t>(1u << last.planet_third());
                            emit_sampled_curve(out, tracker, chart, PLAY - 1, true, seg_t0, st1, sw_est, life_at, p2_mask);
                        }
                        if (seg_t1 > end_tween_s + 1e-9) {
                            const double arc_s = std::max(seg_t0, end_tween_s);
                            const double p2_ang0 = start_post_deg + dir * (arc_s - last_t_s) * deg_per_s + rot_off + 180.0;
                            const double p2_sw = dir * (seg_t1 - arc_s) * deg_per_s;
                            emit_arc_split(out, tracker, last.planet_third(), cx, cy, r, r,
                                           p2_ang0 * DEG2RAD, p2_sw * DEG2RAD,
                                           life_at(arc_s), l1, arc_s, seg_t1, true, true);
                        }
                    }
                }
            }
        }
    }

    // 4. 手玩失败 Crumble / Hold 飞出
    if (play_fail && in.fail_seconds > 1e-4) {
        const double crumble_end = std::min(in.fail_seconds, 0.5);
        const double crumble_start = std::max(0.0, in.fail_seconds - in.trail_life_sec);
        if (crumble_end > crumble_start + 1e-4) {
            const double dt = crumble_end - crumble_start;
            const int steps = std::clamp(static_cast<int>(std::ceil(dt / 0.02)), 4, 128);
            const int64_t fail_ns = static_cast<int64_t>(std::llround(in.fail_t_sec * 1e9));
            auto fail_life = [&](double fs) -> float {
                return static_cast<float>(std::clamp(1.0 - (in.fail_seconds - fs) / in.trail_life_sec, 0.0, 1.0));
            };
            PlayPlanetInput pin{};
            pin.cur_tile = in.play_cur_tile;
            pin.flow_state = 5;
            pin.fail_seconds = crumble_start;
            pin.fail_was_hold = in.fail_was_hold;
            pin.fail_t_ns = fail_ns;
            pin.allow_overrun = true;
            AutoPlayState ap0 = eval_core(chart, fail_ns, &pin);
            double prev_x[3]{}, prev_y[3]{};
            extract_planet_pos(ap0, prev_x, prev_y);
            double prev_t = t_end_s + crumble_start;
            float prev_l = fail_life(crumble_start);

            for (int i = 1; i <= steps; ++i) {
                const double fs = crumble_start + dt * (static_cast<double>(i) / static_cast<double>(steps));
                pin.fail_seconds = fs;
                AutoPlayState ap1 = eval_core(chart, fail_ns, &pin);
                double cur_x[3]{}, cur_y[3]{};
                extract_planet_pos(ap1, cur_x, cur_y);
                const float cur_l = fail_life(fs);
                const double cur_t = t_end_s + fs;
                for (uint8_t pid = 0; pid < 3; ++pid) {
                    if ((ap1.active_mask & (1u << pid)) == 0) continue;
                    emit_seg_prim(out, tracker, pid, prev_x[pid], prev_y[pid], cur_x[pid], cur_y[pid],
                                  prev_l, cur_l, prev_t, cur_t, (i == 1), (i == steps));
                }
                for (int p = 0; p < 3; ++p) { prev_x[p] = cur_x[p]; prev_y[p] = cur_y[p]; }
                prev_t = cur_t;
                prev_l = cur_l;
            }
        }
    }
}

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
