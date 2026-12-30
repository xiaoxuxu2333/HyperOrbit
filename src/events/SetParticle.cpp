// SetParticle 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_set_particle(ParseTemps& T) {
    auto& raw_setparticles = T.raw_setparticles;
    auto& floor = T.floor;
    auto& ev_active = T.ev_active;
    auto& dur_val = T.dur_val;
    auto& ao_val = T.ao_val;
    auto& cam_ease = T.cam_ease;
    auto& ev_col = T.ev_col;
    auto& deco_tag = T.deco_tag;
    auto& ev_target_mode = T.ev_target_mode;
    auto& spc_col = T.spc_col;
    auto& spc_life = T.spc_life;
    auto& spc_size = T.spc_size;
    auto& spc_sol = T.spc_sol;
    auto& spc_vel = T.spc_vel;
    auto& spc_rad = T.spc_rad;
    auto& spc_rate = T.spc_rate;
    auto& spc_max = T.spc_max;
    auto& spc_sim = T.spc_sim;
    auto& spc_arc = T.spc_arc;
    auto& spc_shape = T.spc_shape;
    auto& spc_lrot = T.spc_lrot;
    auto& spc_lscale = T.spc_lscale;
    auto& spc_rotot = T.spc_rotot;
    auto& spc_arcmode = T.spc_arcmode;
    auto& spc_arcmode_v = T.spc_arcmode_v;
    auto& spc_drag = T.spc_drag;
    auto& spc_drag0 = T.spc_drag0;
    auto& spc_drag1 = T.spc_drag1;
    auto& spc_life_lo = T.spc_life_lo;
    auto& spc_life_hi = T.spc_life_hi;
    auto& spc_col_over = T.spc_col_over;
    auto& spc_col_grad = T.spc_col_grad;
    auto& spc_col_over_grad = T.spc_col_over_grad;
    auto& spc_life_v = T.spc_life_v;
    auto& spc_size_v = T.spc_size_v;
    auto& spc_sol0 = T.spc_sol0;
    auto& spc_sol1 = T.spc_sol1;
    auto& spc_size_lo = T.spc_size_lo;
    auto& spc_size_hi = T.spc_size_hi;
    auto& spc_vx0 = T.spc_vx0;
    auto& spc_vx1 = T.spc_vx1;
    auto& spc_vy0 = T.spc_vy0;
    auto& spc_vy1 = T.spc_vy1;
    auto& spc_rad_v = T.spc_rad_v;
    auto& spc_rate_v = T.spc_rate_v;
    auto& spc_max_v = T.spc_max_v;
    auto& spc_sim_v = T.spc_sim_v;
    auto& spc_arc_v = T.spc_arc_v;
    auto& spc_shape_v = T.spc_shape_v;
    auto& spc_lrot_v = T.spc_lrot_v;
    auto& spc_lscale_v = T.spc_lscale_v;
    auto& spc_rotot_v = T.spc_rotot_v;
    auto& spc_rotot_lo = T.spc_rotot_lo;
    auto& spc_rotot_hi = T.spc_rotot_hi;
    auto& spc_alpha = T.spc_alpha;
                        // SRC: ffxSetParticlePlus.cs:113-241
                        //   · targetMode 三态：Start 播放 / Stop 停发 / Clear 停发并清屏（:115-127）
                        //   · 其余参数各自一条 DOTween，**只有谱面里出现过的键**才补间
                        //     （LevelEvent.cs:315 键缺失 ⇒ disabled ⇒ useXxx=false ⇒ 参数不动）
                        // 6.478 修正：旧的「没带参数就按 Stop 落库」（6.416）是误读 —— 键缺失不是「写成 0」，
                        //   而是「完全不动」。SUPERMIX 的 32 条 SetParticle 全是纯开关，按源码必须真的开火。
                        RawSetParticleEv sp{};
                        sp.floor = floor;
                        sp.tag = deco_tag;
                        sp.event_tag = T.ev_tag;
                        // SRC: ffxSetParticlePlus.cs:295 `useTargetMode = !evnt.disabled["targetMode"]`
                        //   6.735：targetMode 键缺席 ⇒ 不补间播放模式（旧实现按空串落成 Start，没写也强行开火）。
                        sp.has_mode = ev_target_mode.empty() ? 0 : 1;
                        sp.mode = static_cast<uint8_t>(ev_target_mode == "Stop" ? 1 : ev_target_mode == "Clear" ? 2 : 0);
                        sp.duration_beats = dur_val;
                        sp.angle_offset = ao_val;
                        sp.ease = (cam_ease == EaseType::Unset) ? EaseType::Linear : cam_ease;
                        sp.has_color = spc_col; sp.color = (ev_col & 0x00FFFFFFu) | (static_cast<uint32_t>(std::lround(std::clamp(spc_alpha, 0.0f, 1.0f) * 255.0f)) << 24);
                        sp.col_grad = std::move(spc_col_grad);
                        sp.has_life = spc_life; sp.life = spc_life_v;
                        sp.life_lo = spc_life_lo; sp.life_hi = spc_life_hi;
                        sp.has_arcmode = spc_arcmode; sp.arc_mode = spc_arcmode_v;
                        sp.has_drag = spc_drag; sp.drag0 = spc_drag0; sp.drag1 = spc_drag1;
                        sp.has_col_over = spc_col_over;
                        sp.col_over_grad = std::move(spc_col_over_grad);
                        sp.has_size = spc_size; sp.size = spc_size_v;
                        sp.size_lo = spc_size_lo; sp.size_hi = spc_size_hi;
                        sp.has_sol = spc_sol; sp.sol0 = spc_sol0; sp.sol1 = spc_sol1;
                        sp.has_vel = spc_vel;
                        sp.vx0 = spc_vx0; sp.vx1 = spc_vx1; sp.vy0 = spc_vy0; sp.vy1 = spc_vy1;
                        sp.has_radius = spc_rad; sp.radius = spc_rad_v;
                        sp.has_rate = spc_rate; sp.rate = spc_rate_v;
                        sp.has_max = spc_max; sp.maxp = spc_max_v;
                        sp.has_sim = spc_sim; sp.sim = spc_sim_v;
                        sp.has_arc = spc_arc; sp.arc = spc_arc_v;
                        sp.has_shape = spc_shape; sp.shape = static_cast<uint8_t>(spc_shape_v);
                        sp.has_lockrot = spc_lrot; sp.lock_rot = static_cast<uint8_t>(spc_lrot_v);
                        sp.has_lockscale = spc_lscale; sp.lock_scale = static_cast<uint8_t>(spc_lscale_v);
                        sp.has_rotot = spc_rotot; sp.rot_over_time = spc_rotot_v;
                        sp.rotot_lo = spc_rotot_lo; sp.rotot_hi = spc_rotot_hi;
                        sp.active = ev_active;   // scnGame.cs:1015
                        raw_setparticles.push_back(std::move(sp));

}

}  // namespace ho::events
