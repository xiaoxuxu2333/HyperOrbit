// SetFilter / SetFilterAdvanced 的一次性 tag 版本（SetConditionalEvents 的 TFX_FILTER）。
//   时间轴版本还在 vfx.cpp 的 eval_filters_for_plane（约 300 行，下一批搬进本 TU）。
//   语义：i[2]=clearOthers（先把其它滤镜归零）、i[0]=滤镜槽、i[1]=enabled、f[0]=强度百分比。
#include "events.h"
#include "parse_temps.h"

#include "ev_common.h"

#include <algorithm>

namespace ho::events {

void os_filter(const VfxState::OneShot& o, float prog, VfxState& out) {
    if (o.i[2]) {
        for (size_t fi = 1; fi < static_cast<size_t>(FilterType::Count); ++fi) {
            if (fi != o.i[0]) out.filter_val[fi] = 0.0f;
        }
    }
    if (o.i[0] > 0 && o.i[0] < static_cast<uint8_t>(FilterType::Count)) {
        float target = o.i[1] ? std::clamp(o.f[0] / 100.0f, 0.0f, 3.0f) : 0.0f;
        out.filter_val[o.i[0]] += (target - out.filter_val[o.i[0]]) * prog;
    }
}

void store_set_filter(ParseTemps& T) {
    auto& raw_filters = T.raw_filters;
    auto& floor = T.floor;
    auto& et = T.et;
    auto& dur_val = T.dur_val;
    auto& ao_val = T.ao_val;
    auto& cam_ease = T.cam_ease;
    auto& fl_plane = T.fl_plane;
    auto& bl_en = T.bl_en;
    auto& ev_int = T.ev_int;
    auto& has_ev_int = T.has_ev_int;
    auto& f_type = T.f_type;
    auto& f_dis_others = T.f_dis_others;
    auto& f_tilt_shift_hole = T.f_tilt_shift_hole;
    auto& f_vintage = T.f_vintage;
    auto& f_target_type = T.f_target_type;
    auto& f_deco_tag = T.f_deco_tag;
    auto& fp_raw = T.fp_raw;
    auto& fp_radius = T.fp_radius;
    auto& fp_intensity = T.fp_intensity;
    auto& fp_factor = T.fp_factor;
    auto& fp_wave_int = T.fp_wave_int;
    auto& fp_pix = T.fp_pix;
    auto& fp_glitch_adv = T.fp_glitch_adv;
    auto& fp_smooth = T.fp_smooth;
    auto& fp_color = T.fp_color;
    auto& fp_r0 = T.fp_r0;
    auto& fp_r1 = T.fp_r1;
    auto& fp_g0 = T.fp_g0;
    auto& fp_g1 = T.fp_g1;
    auto& fp_b0 = T.fp_b0;
    auto& fp_b1 = T.fp_b1;
    auto& fp_s0 = T.fp_s0;
    auto& fp_s1 = T.fp_s1;
    auto& fp_rot = T.fp_rot;
    auto& fp_posx = T.fp_posx;
    auto& fp_posy = T.fp_posy;
    auto& fp_amp_r = T.fp_amp_r;
    auto& fp_amp_g = T.fp_amp_g;
    auto& fp_amp_b = T.fp_amp_b;
    auto& fp_sc_alpha = T.fp_sc_alpha;
    auto& fp_eq_speed = T.fp_eq_speed;
    auto& fp_eq_x = T.fp_eq_x;
    auto& fp_eq_y = T.fp_eq_y;
    auto& fp_diss = T.fp_diss;
    auto& fp_car_r = T.fp_car_r;
    auto& fp_car_g = T.fp_car_g;
    auto& fp_car_b = T.fp_car_b;
    auto& fp_car_br = T.fp_car_br;
    auto& fp_rr = T.fp_rr;
    auto& fp_rg = T.fp_rg;
    auto& fp_rb = T.fp_rb;
    auto& fp_gr = T.fp_gr;
    auto& fp_gg = T.fp_gg;
    auto& fp_gb = T.fp_gb;
    auto& fp_br = T.fp_br;
    auto& fp_bg = T.fp_bg;
    auto& fp_bb = T.fp_bb;
    auto& fp_cr = T.fp_cr;
    auto& fp_cg = T.fp_cg;
    auto& fp_cb = T.fp_cb;
    auto& fp_sw = T.fp_sw;
    auto& fp_fd = T.fp_fd;
    auto& fp_rgbcol = T.fp_rgbcol;
    auto& fp_dc_col = T.fp_dc_col;
    auto& fp_yuv_y = T.fp_yuv_y;
    auto& fp_yuv_u = T.fp_yuv_u;
    auto& fp_yuv_v = T.fp_yuv_v;
    auto& fp_hsv_h = T.fp_hsv_h;
    auto& fp_hsv_s = T.fp_hsv_s;
    auto& fp_hsv_v = T.fp_hsv_v;
    auto& fp_heat_dis = T.fp_heat_dis;
    auto& fp_bf_size = T.fp_bf_size;
    auto& fp_bf_dis = T.fp_bf_dis;
    auto& fp_cp_gamma = T.fp_cp_gamma;
    auto& fp_lens_cx = T.fp_lens_cx;
    auto& fp_lens_cy = T.fp_lens_cy;
    auto& fp_lens_dis = T.fp_lens_dis;
    auto& fp_spot_r = T.fp_spot_r;
    auto& fp_flush_value = T.fp_flush_value;
    auto& fp_dotc_n = T.fp_dotc_n;
    auto& fp_fly_dist = T.fp_fly_dist;
    auto& fp_fly_fade = T.fp_fly_fade;
    auto& fp_fly_zoom = T.fp_fly_zoom;
    auto& fp_zebra_value = T.fp_zebra_value;
    auto& fp_vig_size = T.fp_vig_size;
    auto& fp_tun_val = T.fp_tun_val;
    auto& fp_tun_val2 = T.fp_tun_val2;
    auto& fp_tun_int = T.fp_tun_int;
    auto& cp_hole = T.cp_hole;
    auto& cp_vintage = T.cp_vintage;
    auto& fp_fast = T.fp_fast;
    auto& f_movie = T.f_movie;
    auto& cp_aber = T.cp_aber;
    auto& cp_fade = T.cp_fade;
    auto& cp_zoomfade = T.cp_zoomfade;
    auto& cp_zoomspeed = T.cp_zoomspeed;
    auto& tv_fade = T.tv_fade;
    auto& tv_add = T.tv_add;
    auto& tv_dist = T.tv_dist;
    auto& cp_noise = T.cp_noise;
    auto& cp_bright = T.cp_bright;
    auto& cp_bleach = T.cp_bleach;
    auto& cp_edge_gain = T.cp_edge_gain;
    auto& cp_tvrgb_dist = T.cp_tvrgb_dist;
    auto& cp_gb_bright = T.cp_gb_bright;
    auto& cp_toon_thr = T.cp_toon_thr;
    auto& cp_toon_dot = T.cp_toon_dot;
    auto& cp_comics_dot = T.cp_comics_dot;
    auto& cp_lines_s = T.cp_lines_s;
    auto& cp_lines_p = T.cp_lines_p;
    auto& cp_fxgrid_s = T.cp_fxgrid_s;
    auto& cp_scan_size = T.cp_scan_size;
    auto& cp_scan_speed = T.cp_scan_speed;
    auto& cp_cthr = T.cp_cthr;
    auto& cp_np_gamma = T.cp_np_gamma;
    auto& cp_np_colors = T.cp_np_colors;
    auto& cp_np_green = T.cp_np_green;
    auto& av_c = T.av_c;
    auto& av_p = T.av_p;
    auto& av_n = T.av_n;
    auto& gp_amount = T.gp_amount;
    auto& gp_thr = T.gp_thr;
    auto& gp_prec = T.gp_prec;
    auto& gp_int = T.gp_int;
    auto& gp_rgb = T.gp_rgb;
    auto& f_tvnoise = T.f_tvnoise;
    auto& cp_movx = T.cp_movx;
    auto& cp_movy = T.cp_movy;
    auto& ev_tag = T.ev_tag;
                        // Grain 的 intensity 在谱面里常常整个省略（例如 floor 4115 的
                        // `{"filter":"Grain","enabled":true}`）。原版 event.intensity 默认 0、
                        // Filter.Grain 是 `Value = 32*fIntensity` ⇒ 实际无颗粒。
                        // 我们旧的 ev_int 默认 100 会让 84 s 整帧叠一层 ±0.16 的噪声，
                        // 实测把亮部靶从 0.0435 压到 0.0184（less 2.4 倍）。
                        // Grain 的强度口径（ffxSetFilterPlus.cs:137-139 `Value = 32*fIntensity`）：
                        //   · SetFilterAdvanced 的 CameraFilterPack_Color_Noise 唯一字段是 filter_Noise（-5 ⇒ -0.05）
                        //   · legacy SetFilter 没写 intensity ⇒ 原版 event.intensity = 0
                        // 我们旧代码统一给 ev_int=100（grain=1.0），84 s 的亮部靶因此从 0.0435 掉到 0.0184。
                        if (f_type == FilterType::Grain) {
                            if (cp_noise > -9998.0) ev_int = std::fabs(cp_noise);
                            else if (!has_ev_int) ev_int = 0.0;
                        }
                        // 6.402：Color_Noise 唯一参数 filter_Noise（%，可为负 —— SUPERMIX 有 -10 / -15），
                        //   保留符号（负值 = lerp 反向），用 ev_int 承载，不进 Grain 的 fabs 口径。
                        if (f_type == FilterType::ColorNoise) {
                            ev_int = (cp_noise > -9998.0) ? cp_noise : 0.0;
                        }
                        // Glow 家族的强度全在 filterProperties 里（事件本身没有 intensity）
                        if (f_type == FilterType::Glow || f_type == FilterType::GlowColor) {
                            ev_int = (gp_int > -9998.0) ? gp_int : 0.0;
                        }
                        // 模糊类滤镜（Blur_Movie / Blur_Radial / GaussianBlur …）的强度从 filterProperties 取
                        if (f_type == FilterType::RadialBlur || f_type == FilterType::RadialBlur16) {
                            // 2026-12-17 实测：两份单滤镜谱（Blur_Radial / Blur_Radial_Fast）无 filterProperties 时
                            //   原版帧与无滤镜基线**逐像素完全相同**（MAE 0.000）⇒ 组件缺省强度=0。
                            //   旧的 12.5 兜底会让整屏轻微径向模糊（MAE 24.7）。真实谱 100% 带 filter_Intensity。
                            ev_int = (fp_intensity > -1e7) ? fp_intensity : 0.0;
                        }
                        if (f_type == FilterType::Waves && et == "SetFilterAdvanced" && fp_wave_int > -9998.0) {
                            ev_int = fp_wave_int * 0.1;
                        }
                        if (f_type == FilterType::Pixelate && et == "SetFilterAdvanced" && fp_pix > -9998.0) {
                            ev_int = fp_pix * 0.25;
                        }
                        if (f_type == FilterType::Glitch && et == "SetFilterAdvanced" && fp_glitch_adv > -9998.0) {
                            ev_int = fp_glitch_adv;
                        }
                        if (f_type == FilterType::VHS && f_vintage) {
                            cp_vintage = 1;   // 6.533：原 cp_zoomfade = −100 哨兵，改为显式标志
                        }
                        if (f_type == FilterType::BlurHole && f_tilt_shift_hole && fp_radius < 0.0) {
                            fp_radius = 300.0 * 8.0; fp_factor = 20.0; cp_aber = 50.0;
                            cp_movx = 0.5; cp_movy = 0.5; cp_fade = 100.0; cp_hole = 1;
                        }
                        if (f_type == FilterType::Blur) {
                            if (f_movie) {
                                // Blur_Movie 用真实字段（Radius/Factor/FastFilter）走精确 shader 复刻，
                                // filter_val 只当开关用
                                ev_int = 100.0;
                            } else if (fp_radius >= 0.0) {
                                ev_int = std::min(120.0, std::sqrt(fp_radius) * 2.4);
                            } else if (fp_intensity >= 0.0) {
                                ev_int = std::min(120.0, fp_intensity * 40.0);
                            }
                        }
                        raw_filters.push_back({floor, dur_val, ao_val, ev_int, f_type, bl_en, f_dis_others,
                                               cam_ease == EaseType::Unset ? EaseType::Linear : cam_ease,
                                               fp_radius, fp_factor, fp_fast, f_movie,
                                               std::max(0.0, cp_aber),
                                               // 2026-12-17：cameraFilterPack 的 cp_fade 用 -9999 表示「props 里没有 filter_Fade」，
                                               //   不能被下面的 max(0, ·) 钳成 0 —— 否则 PlanetMars 会拿到 Fade=0（原版是全强度）。
                                               (cp_fade < -9000.0 ? -9999.0 : std::max(0.0, cp_fade)),
                                               // 6.533：「是否提供」不再靠参数位里的负哨兵。
                                               //   以前这里有一层 BlurHole 白名单把 cp_zoomfade = −100 放过去；
                                               //   现在哨兵改成了显式标志（cp_hole / cp_vintage + pf_mask），
                                               //   参数位恢复成纯数值、照旧钳到 ≥0 ⇒ 白名单已删除。
                                               std::max(0.0, cp_zoomfade),
                                               std::max(0.0, cp_zoomspeed),
                                               static_cast<uint8_t>(f_type == FilterType::Aberration && (cp_aber >= 0.0 || et == "SetFilterAdvanced") ? 1 : 0),
                                               // Noise_TV 的 Fade 允许负值：floor 6718 用的是 -100
                                               // （-1 = 满雪花，0 = 无效果，+100 = 反向）。不能 clamp 到 0。
                                               (f_type == FilterType::TVArtefact ? av_c : tv_fade),
                                               (f_type == FilterType::TVArtefact ? av_p : tv_add),
                                               (f_type == FilterType::TVArtefact ? av_n : tv_dist),
                                               f_tvnoise,
                                               static_cast<float>(gp_amount < -9998.0 ? 0.0 : gp_amount),
                                               static_cast<float>(gp_thr < -9998.0 ? 0.0 : gp_thr),
                                               static_cast<float>(gp_prec < -9998.0 ? 0.0 : gp_prec),
                                               static_cast<float>(gp_int < -9998.0 ? 0.0 : gp_int),
                                               gp_rgb,
                                               static_cast<uint8_t>((f_type == FilterType::Glow || f_type == FilterType::GlowColor) ? 1 : 0),
                                               fp_smooth,
                                               cp_bright,
                                               cp_bleach,
                                               cp_edge_gain,
                                               cp_tvrgb_dist,
                                               cp_gb_bright,
                                               cp_toon_thr, cp_toon_dot,
                                               cp_comics_dot,
                                               cp_lines_s, cp_lines_p,
                                               cp_fxgrid_s,
                                               cp_scan_size, cp_scan_speed,
                                               cp_cthr,
                                               cp_np_gamma, cp_np_colors, cp_np_green,
                                               static_cast<uint8_t>(et == "SetFilterAdvanced" ? 1 : 0),
                                               ev_tag, cp_movx, cp_movy, static_cast<uint8_t>(fl_plane),
                                               // 6.376：Color_Switching 的模式（缺省 = 组件 .ctor 的 Color=1，即 (R,B,G)）
                                               static_cast<float>(fp_color > -1e8 ? fp_color : 1.0),
                                               // 6.378：RgbClamp 的 Start 缺省 0、End 缺省 100（= .ctor 的 0.0/1.0）
                                               static_cast<float>(fp_r0 > -1e8 ? fp_r0 : 0.0),
                                               static_cast<float>(fp_r1 > -1e8 ? fp_r1 : 100.0),
                                               static_cast<float>(fp_g0 > -1e8 ? fp_g0 : 0.0),
                                               static_cast<float>(fp_g1 > -1e8 ? fp_g1 : 100.0),
                                               static_cast<float>(fp_b0 > -1e8 ? fp_b0 : 0.0),
                                               static_cast<float>(fp_b1 > -1e8 ? fp_b1 : 100.0),
                                               static_cast<float>(fp_s0 > -1e8 ? fp_s0 : 0.0),
                                               static_cast<float>(fp_s1 > -1e8 ? fp_s1 : 100.0),
                                                // 6.379：EXTRA_Rotation —— Rotation 缺省 0（.ctor 未赋），
                                                //   PositionX/PositionY 缺省 50 = .ctor 的 0.5
                                                static_cast<float>(fp_rot > -1e8 ? fp_rot : 0.0),
                                                static_cast<float>(fp_posx > -1e8 ? fp_posx : 50.0),
                                                static_cast<float>(fp_posy > -1e8 ? fp_posy : 50.0),
                                                static_cast<float>(fp_amp_r > -1e8 ? fp_amp_r : 0.0),
                                                static_cast<float>(fp_amp_g > -1e8 ? fp_amp_g : 0.0),
                                                static_cast<float>(fp_amp_b > -1e8 ? fp_amp_b : 0.0),
                                                static_cast<float>(fp_sc_alpha > -1e8 ? fp_sc_alpha : 0.0),
                                                static_cast<float>(fp_eq_speed > -1e8 ? fp_eq_speed : 0.0),
                                                static_cast<float>(fp_eq_x > -1e8 ? fp_eq_x : 0.0),
                                                static_cast<float>(fp_eq_y > -1e8 ? fp_eq_y : 0.0),
                                                // 6.380：Dissipation 缺省 1.0（.ctor）
                                                static_cast<float>(fp_diss > -1e8 ? fp_diss : 1.0),
                                                // 6.431：ColorRGB 四参（原始百分比，-1e9 = 未出现）
                                                static_cast<float>(fp_car_r), static_cast<float>(fp_car_g),
                                                static_cast<float>(fp_car_b), static_cast<float>(fp_car_br),
                                                // 6.381/6.430：FullColors 组件字段是**百分数**（.ctor 100 = 恒等，OnRenderImage 里 x/100 再进材质）；
                                                //   而谱面 filterProperties 是「百分比」，ADOFAI 写字段时又 /100（谱 80 ⇒ 字段 0.8 ⇒ 材质 0.008，
                                                //   实测原版这帧几乎全黑＝真值）。所以这里：有属性 ⇒ /100，无属性 ⇒ 100（.ctor）
                                                static_cast<float>(fp_rr > -1e8 ? fp_rr / 100.0 : 100.0),
                                                static_cast<float>(fp_rg > -1e8 ? fp_rg / 100.0 : 0.0),
                                                static_cast<float>(fp_rb > -1e8 ? fp_rb / 100.0 : 0.0),
                                                static_cast<float>(fp_gr > -1e8 ? fp_gr / 100.0 : 0.0),
                                                static_cast<float>(fp_gg > -1e8 ? fp_gg / 100.0 : 100.0),
                                                static_cast<float>(fp_gb > -1e8 ? fp_gb / 100.0 : 0.0),
                                                static_cast<float>(fp_br > -1e8 ? fp_br / 100.0 : 0.0),
                                                static_cast<float>(fp_bg > -1e8 ? fp_bg / 100.0 : 0.0),
                                                static_cast<float>(fp_bb > -1e8 ? fp_bb / 100.0 : 100.0),
                                                static_cast<float>(fp_cr > -1e8 ? fp_cr / 100.0 : 0.0),
                                                static_cast<float>(fp_cg > -1e8 ? fp_cg / 100.0 : 0.0),
                                                static_cast<float>(fp_cb > -1e8 ? fp_cb / 100.0 : 0.0),
                                                // 6.382：ElectricGradient 缺省 Switch=1 / Fade=1（.ctor）
                                                static_cast<float>(fp_sw > -1e8 ? fp_sw : 1.0),
                                                static_cast<float>(fp_fd > -1e8 ? fp_fd : 1.0),
                                                fp_rgbcol,
                                                fp_dc_col,
                                                fp_yuv_y, fp_yuv_u, fp_yuv_v,
                                                fp_hsv_h, fp_hsv_s, fp_hsv_v,
                                                fp_heat_dis, fp_bf_size, fp_bf_dis, fp_cp_gamma,
                                                fp_lens_cx, fp_lens_cy, fp_lens_dis, fp_spot_r, fp_flush_value, fp_dotc_n, fp_fly_dist, fp_fly_fade, fp_zebra_value, fp_vig_size,
                                                fp_tun_val, fp_tun_val2, fp_tun_int,
                                                f_target_type, f_deco_tag});
                        {
                            // 6.533：mask + 显式标志。聚合初始化到这里只覆盖到 deco_tag，
                            //   后面的 gp/gcol/gp_mask/gcol_mask 由默认成员初始化器兜底，
                            //   所以新字段在 push 之后再补（不要往聚合表里继续加，位置会对到 gp[8]）。
                            RawFilterEv& rfe = raw_filters.back();
                            rfe.pf_mask = static_cast<uint8_t>((cp_fade >= -0.5 ? 1u : 0u)
                                                               | (cp_zoomfade >= -0.5 ? 2u : 0u)
                                                               | (cp_zoomspeed >= -0.5 ? 4u : 0u)
                                                               | (cp_aber >= -0.5 ? 8u : 0u));
                            rfe.cp_hole = cp_hole;
                            rfe.cp_vintage = cp_vintage;
                            rfe.fp_fly_zoom = fp_fly_zoom;
                        }
                        if (f_type >= FilterType::GenFirst) {
                            parse_gen_filter_props(f_type, fp_raw, raw_filters.back());
                        }
                    
}

}  // namespace ho::events
