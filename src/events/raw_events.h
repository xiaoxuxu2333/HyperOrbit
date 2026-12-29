#pragma once
// 事件数据结构（读谱产物）：原样搬自 chart.cpp 的匿名 namespace，
//   只为让 src\events\<事件>.cpp 能拿到自己那条事件的数据形状。
#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "systems/track/chart.h"

namespace ho::parse {

struct SetSpeedEv {
    int32_t floor;
    uint8_t is_mult;
    double val;
    double angle_offset;
};

struct MultiPlanetEv {
    int32_t floor;
    uint8_t planets;
};

// SRC: scnGame.cs:1149-1165 —— Pause 一次写三个量进 floor：
//   extraBeats += duration；countdownTicks = countdownTicks；angleCorrectionType = angleCorrectionDir。
//   门控 `if (nextfloor != null && !midSpin)` 在建砖循环里（chart.cpp 6.648）。
//   countdownTicks 是暂停末尾那几声"倒数"击打（scrConductor.cs:442-455 按 nextfloor.entryTime 反推），
//   angleCorrectionDir 是 scrPlanet.cs:1606 的 cosmetic 角补正 tween 方向（-1 Backward / 0 None / 1 Forward）。
struct PauseEv {
    int32_t floor;
    double duration_beats;
    int32_t countdown_ticks;
    int8_t angle_correction;
    int8_t snd_on = -1;
    int8_t snd_off = -1;
};

struct FreeRoamEv {
    int32_t floor = 0;
    double duration_beats = 16.0;
    int32_t width = 4;
    int32_t height = 4;
    int32_t off_x = 0;
    int32_t off_y = 0;
    double out_time = 4.0;
    EaseType out_ease = EaseType::InOutSine;
    uint8_t out_cam = 1;
    int32_t countdown_ticks = 4;
    int8_t angle_correction = -1;
    int8_t snd_on = -1;
    int8_t snd_off = -1;
};

struct FreeRoamTwirlEv {
    int32_t floor = 0;
    int32_t x = 1;
    int32_t y = 0;
};

struct FreeRoamRemoveEv {
    int32_t floor = 0;
    int32_t x = 1;
    int32_t y = 0;
    int32_t sx = 1;
    int32_t sy = 1;
};

struct FreeRoamWarningEv {
    int32_t floor = 0;
    int32_t x = 1;
    int32_t y = 0;
};

// HORB0075：Hold 事件（scnGame.cs:488-502 / scrLevelMaker.cs:598-648）
//   duration = 额外绕转圈数（整数拍，0=不额外绕圈仅半圈/转角；>0 则多绕 duration 整圈即 duration*2 拍）
//   dist_mult = distanceMultiplier/100（砖体长度倍率，100 → ×1）
struct HoldEv {
    int32_t floor;
    int32_t duration;
    double dist_mult;
    uint8_t landing_anim;
};

struct RawHoldSoundEv {
    int32_t floor = 0;
    double angle_offset = 0.0;
    uint8_t start_sound = 0;
    uint8_t loop_sound = 0;
    uint8_t end_sound = 0;
    uint8_t mid_sound = 2;
    uint8_t mid_type = 0;
    uint8_t mid_rel = 1;
    float mid_delay_beats = 0.5f;
    float volume = 1.0f;
};

struct PosTrackEv {
    int32_t floor;
    double dx, dy;
    double rot;
    double scale;
    double opacity;
    uint8_t just_this_tile;
    uint8_t editor_only;
    uint8_t has_scale;
    uint8_t has_opacity;
    uint8_t has_rot;
    uint8_t stick = 0;
    uint8_t has_stick = 0;
    uint8_t has_pos = 0;
    int32_t rel_off = 0;
    uint8_t rel_mode = 0;   // 6.720: 0=ThisTile, 1=Start, 2=End
    uint8_t has_rel = 0;
};

struct ColorTrackEv {
    int32_t floor;
    uint8_t has_color;
    uint8_t has_style;
    uint32_t color;
    TrackStyle style;
    uint8_t has_outline = 0;
    uint8_t outline = 0;
    uint8_t just_this_tile = 0;
};

struct HideEv {
    int32_t floor;
    uint8_t has_hide_icon;
    uint8_t hide_icon;
    uint8_t hide_judgment;   // 1 = 该砖不弹判定字
};

struct RawCamEv {
    int32_t floor = 0;
    CamRelativeTo rel = CamRelativeTo::Unset;
    EaseType ease = EaseType::Unset;
    uint8_t has_pos = 0;
    uint8_t has_rot = 0;
    uint8_t has_zoom = 0;
    double pos_x = 0.0;
    double pos_y = 0.0;
    double rot = 0.0;
    double zoom = 100.0;
    double duration_beats = 0.0;
    double angle_offset = 0.0;
    std::string event_tag;
    int32_t origin_floor = -1; };

struct RawFlashEv {
    int32_t floor = 0;
    double duration_beats = 0.0;
    double angle_offset = 0.0;
    uint32_t start_color = 0xFFFFFFFF;
    uint32_t end_color = 0xFFFFFFFF;
    double start_opacity = 100.0;
    double end_opacity = 0.0;
    uint8_t plane = 1;
    EaseType ease = EaseType::Linear;
    std::string event_tag;
    int32_t origin_floor = -1; };

struct RawShakeEv {
    int32_t floor = 0;
    double duration_beats = 0.0;
    double angle_offset = 0.0;
    double strength = 100.0;
    double intensity = 100.0;
    uint8_t fade_out = 1;
    EaseType ease = EaseType::Linear;
    std::string event_tag;
    int32_t origin_floor = -1; };

struct RawBgEv {
    int32_t floor = 0;
    double angle_offset = 0.0;
    uint32_t color = 0xFF000000;
    uint8_t has_image = 0;
    std::string event_tag;
    // 6.315：CustomBackground 的图像真值（ffxCustomBackgroundPlus.cs / scnGame.cs:1767-1773）
    int32_t image_id = -1;
    std::string image_name;
    uint32_t image_color = 0xFFFFFFFF;
    uint8_t display_mode = 0;   // 0=FitToScreen 1=Unscaled 2=Tiled
    uint8_t lock_rot = 0;
    uint8_t loop_bg = 0;
    float scaling = 1.0f;
    float orig_w = 0.0f, orig_h = 0.0f;
    uint8_t image_smoothing = 1;
    float parallax_x = 100.0f, parallax_y = 100.0f;
    int32_t origin_floor = -1; };

struct RawFpsEv {   // SetFrameRate（ffxSetFrameRatePlus.cs）
    int32_t floor = 0;
    double angle_offset = 0.0;
    uint8_t enabled = 0;
    float fps = 0.0f;
    std::string event_tag;
    int32_t origin_floor = -1; };

struct RawBloomEv {
    int32_t floor = 0;
    double duration_beats = 0.0;
    double angle_offset = 0.0;
    double threshold = 50.0;
    double intensity = 100.0;
    uint32_t color = 0xFFFFFFFF;
    uint8_t enabled = 1;
    EaseType ease = EaseType::Linear;
    std::string event_tag;
    int32_t origin_floor = -1; };

struct RawScalePlanetEv {
    int32_t floor = 0;
    double duration_beats = 0.0;
    double angle_offset = 0.0;
    double scale = 100.0;
    uint8_t target = 0;
    EaseType ease = EaseType::Linear;
    std::string event_tag;
    int32_t origin_floor = -1; };

struct RawScaleRadiusEv {
    int32_t floor = 0;
    double angle_offset = 0.0;
    double scale = 100.0;
    std::string event_tag;   // 6.736：ScaleRadius 带 eventTag，可被 RepeatEvents 复制 / 手动触发
    int32_t origin_floor = -1;
};

// SetParticle：按 tag 启动/停止某个粒子发射器（原版语义：autoPlay=false 的发射器只有在 Start 之后才发）
// SRC: ffxSetParticlePlus.cs:113-127（targetMode 三态）+ :128-241（各参数各自一条 DOTween）
// SRC: ADOFAI\LevelEvent.cs:315 `disabled[key] = !dict.ContainsKey(key)` —— 谱面没写的键
//      ⇒ disabled=true ⇒ Decode 里 useXxx=false ⇒ **该参数完全不动**（不是写成 0）。
struct RawSetParticleEv {
    int32_t floor = 0;
    std::string tag;
    std::string event_tag;   // 6.736：SetParticle 自身的 eventTag（`tag` 是目标发射器）
    uint8_t mode = 0;               // 0=Start 1=Stop 2=Clear（原版 targetMode 是三态）
    double duration_beats = 0.0;
    double angle_offset = 0.0;
    EaseType ease = EaseType::Linear;
    uint8_t has_color = 0, has_life = 0, has_size = 0, has_sol = 0, has_vel = 0;
    uint8_t has_radius = 0, has_rate = 0, has_max = 0, has_sim = 0, has_arc = 0;
    uint8_t has_shape = 0, has_lockrot = 0, has_lockscale = 0, has_rotot = 0;
    uint8_t has_arcmode = 0, arc_mode = 0;
    uint8_t has_drag = 0;
    double drag0 = 0.0, drag1 = 0.0;
    double life_lo = 1.0, life_hi = 1.0;
    uint8_t has_col_over = 0;
    std::vector<ParticleAlphaKey> alpha_keys;
    std::vector<ParticleColorKey> color_keys;
    uint32_t color = 0xFFFFFFFFu;
    double life = 1.0, size = 10.0, sol0 = 100.0, sol1 = 100.0;
    double size_lo = 10.0, size_hi = 10.0;   // particleSize 随机区间（原版 MinMaxCurve）
    double vx0 = 0.0, vx1 = 0.0, vy0 = 0.0, vy1 = 0.0;
    double radius = 1.0, rate = 10.0, maxp = 1000.0, sim = 1.0, arc = 360.0;
    uint8_t shape = 0;
    uint8_t lock_rot = 0, lock_scale = 0;
    // 6.735：`useTargetMode = !evnt.disabled["targetMode"]`（ffxSetParticlePlus.cs:295）——
    //   谱面没写 targetMode 就**不补间播放模式**；旧实现一律按 Start 落库，没写也强行开火。
    uint8_t has_mode = 0;
    double rot_over_time = 0.0;
    double rotot_lo = 0.0, rotot_hi = 0.0;
    uint8_t active = 1;             // 谱面 active:false ⇒ 原版跳过（scnGame.cs:1015）
    int32_t origin_floor = -1; };

// EmitParticle：立刻喷 count 颗（SRC: ffxEmitParticlePlus.cs:19）
struct RawEmitParticleEv {
    int32_t floor = 0;
    std::string tag;
    int32_t count = 0;
    double angle_offset = 0.0;
    std::string event_tag;   // 6.735：EmitParticle 的 eventTag（RepeatEvents / 手动触发都要用）
    int32_t origin_floor = -1; };

struct RawMoveTrackEv {
    int32_t floor = 0;
    double duration_beats = 0.0;
    double angle_offset = 0.0;
    int32_t start_off = 0, end_off = 0;
    uint8_t start_rel = 0, end_rel = 0;
    double dx = 0.0, dy = 0.0, rot_deg = 0.0, scale = 100.0, opacity = 100.0;
    uint8_t has_dx = 0, has_dy = 0, has_rot = 0, has_scale = 0, has_opacity = 0;
    int32_t gap_length = 0;
    EaseType ease = EaseType::Linear;
    std::string event_tag;
    double scale_y = 100.0;
    uint8_t has_scale_y = 0;
    int32_t origin_floor = -1; };

struct RawRecolorTrackEv {
    int32_t floor = 0;
    double duration_beats = 0.0;
    double angle_offset = 0.0;
    int32_t start_off = 0, end_off = 0;
    uint8_t start_rel = 0, end_rel = 0;
    uint32_t color = 0xFFFFFFFF;
    uint8_t style = 0;
    uint8_t has_color = 0, has_style = 0;
    EaseType ease = EaseType::Linear;
    std::string event_tag;
    // SRC: ffxRecolorFloorPlus.cs:137-151 —— RecolorTrack 与 ChangeTrack 用同一组
    //   trackColor* 字段（secondaryTrackColor / trackColorType / trackColorPulse /
    //   trackPulseLength / trackColorAnimDuration）。原版 ColorFloor 把它们整组换掉，
    //   这里必须一起存，否则 Blink 双色与色波全部丢失（只剩单色）。
    uint32_t color2 = 0xFFFFFFFF;
    uint8_t has_color2 = 0;
    uint8_t type = 0, has_type = 0;
    uint8_t pulse = 0, has_pulse = 0;
    float anim_dur = 0.0f, pulse_len = 0.0f;
    uint8_t has_anim_dur = 0, has_pulse_len = 0;
    float glow = 100.0f;
    uint8_t has_glow = 0;
    int32_t gap_length = 0;
    // 6.699：ffxRecolorFloorPlus.cs:143-155 —— RecolorTrack 换的是**整组** trackColor*，其中也包括
    //   trackTexture / trackTextureScale：StartEffect 里 `target.customTexture = texture` 直接写进
    //   每块砖（不补间、同帧生效）。空字符串 = 恢复默认砖面。旧实现把这两项整个丢了。
    std::string tex;
    float tex_scale = 1.0f;
    uint8_t has_tex = 0, has_tex_scale = 0;
    int32_t origin_floor = -1; };

struct RawColorEv {
    int32_t floor = 0;
    uint32_t color1 = 0xFFFFFFFF, color2 = 0xFFFFFFFF;
    uint8_t has_color1 = 0, has_color2 = 0;
    uint8_t type = 0, has_type = 0;
    uint8_t pulse = 0, has_pulse = 0;
    float anim_dur = 0.0f;
    float pulse_len = 0.0f;
    uint8_t has_anim_dur = 0, has_pulse_len = 0;
    uint8_t style = 0, has_style = 0;
    // 原版 trackTexture / trackTextureScale：空字符串 = 恢复默认砖面贴图
    std::string tex;
    float tex_scale = 1.0f;
    uint8_t has_tex = 0, has_tex_scale = 0;
    // 原版 trackGlowIntensity（百分比，100 = 默认）
    float glow = 100.0f;
    uint8_t has_glow = 0;
    uint8_t just_this_tile = 0;
};

struct RawFilterEv {
    int32_t floor = 0;
    double duration_beats = 0.0;
    double angle_offset = 0.0;
    double intensity = 100.0;
    FilterType filter = FilterType::None;
    uint8_t enabled = 1;
    uint8_t disable_others = 0;
    EaseType ease = EaseType::Linear;
    double cp_radius = -1.0;
    double cp_factor = -1.0;
    int32_t cp_fast = 1;
    uint8_t cp_movie = 0;
    double cp_aber = -1.0;
    double cp_fade = -1.0;
    double cp_zoomfade = -1.0;
    double cp_zoomspeed = -1.0;
    uint8_t cp_chroma = 0;
    double cp_tvfade = -1.0;
    double cp_tvadd = -1.0;
    double cp_tvdist = -1.0;
    uint8_t cp_tvnoise = 0;
    double cp_glow_amount = 0.0;
    double cp_glow_thr = 0.0;
    double cp_glow_prec = 0.0;
    double cp_glow_int = 0.0;
    uint32_t cp_glow_rgb = 0xFFFFFFu;
    uint8_t cp_glow = 0;
    double cp_smooth = -1.0;
    double cp_bright = -1e9;   // 6.398：Colors_Brightness 的 filter__Brightness（%，-1e9 = 字段没出现）
    double cp_bleach = -1e9;   // 6.399：Colors_BleachBypass 的 filter_Value（%）
    double cp_edge_gain = -1e9; // 6.415：Edge_Sigmoid 的 filter_Gain（%）
    double cp_tvrgb_dist = -1e9; // 6.416：TV_Rgb 的 filter_Distortion（%）
    double cp_gb_bright = -1e9;  // 6.420：FX_8bits_gb 的 filter_Brightness
    double cp_toon_thr = -1e9;   // 6.421：Drawing_Toon 的 filter_Threshold
    double cp_toon_dot = -1e9;   // 6.421：Drawing_Toon 的 filter_DotSize
    double cp_comics_dot = -1e9; // 6.422：Drawing_Comics 的 filter_DotSize
    double cp_lines_s = -1e9;    // 6.423：Drawing_Lines 的 filter_Number
    double cp_lines_p = -1e9;    // 6.423：Drawing_Lines 的 filter_Random
    double cp_fxgrid_s = -1e9;   // 6.425：FX_Grid 的 filter_Distortion
    double cp_scan_size = -1e9;  // 6.426：FX_Scan 的 filter_Size
    double cp_scan_speed = -1e9; // 6.426：FX_Scan 的 filter_Speed
    double cp_cthr = -1e9;       // 6.427：Colors_Threshold 的 filter_Threshold
    double cp_np_gamma = -1e9;   // 6.430：Colors_NewPosterize 的 filter_Gamma（.ctor 1）
    double cp_np_colors = -1e9;  // 6.430：filter_Colors（.ctor 11）
    double cp_np_green = -1e9;   // 6.430：filter_Green_Mod（.ctor 1）
    uint8_t advanced = 0;   // 1 = SetFilterAdvanced（见 chart.h FilterEvent）
    std::string event_tag;
    double cp_movx = 0.5, cp_movy = 0.5;
    uint8_t plane = 1;      // 0 = Background, 1 = Foreground
    double fp_color = -1e9;   // 6.376：Color_Switching 的 filter_Color（int 模式 0..5）
    // 6.378：Colors_RgbClamp 的 8 个上下限（未出现的字段留 -1e9，由 push 时按 .ctor 缺省补 0/1）
    double fp_r0 = -1e9, fp_r1 = -1e9, fp_g0 = -1e9, fp_g1 = -1e9;
    double fp_b0 = -1e9, fp_b1 = -1e9, fp_s0 = -1e9, fp_s1 = -1e9;
    // 6.379：EXTRA_Rotation 的 Rotation/PositionX/PositionY（缺省 -1e9 ⇒ push 时按 .ctor 补 0/50/50）
    double fp_rot = -1e9, fp_posx = -1e9, fp_posy = -1e9;
    // 6.376：EdgeEdge 三通道 Amplifier（缺省 -1e9 ⇒ push 时补 0）
    double fp_amp_r = -1e9, fp_amp_g = -1e9, fp_amp_b = -1e9;
    // 6.375：SuperComputer _AlphaHexa（缺省 -1e9 ⇒ push 时补 0）
    double fp_sc_alpha = -1e9;
    // 6.374：EarthQuake Speed/X/Y（缺省 -1e9 ⇒ push 时补 0）
    double fp_eq_speed = -1e9, fp_eq_x = -1e9, fp_eq_y = -1e9;
    // 6.380-6.382：Dissipation 1 参 / FullColors 12 参 / ElectricGradient 2 参
    double fp_diss = -1e9;
    // 6.431：Colors_Adjust_ColorRGB 四参
    double fp_car_r = -1e9, fp_car_g = -1e9, fp_car_b = -1e9, fp_car_br = -1e9;
    double fp_rr = -1e9, fp_rg = -1e9, fp_rb = -1e9;
    double fp_gr = -1e9, fp_gg = -1e9, fp_gb = -1e9;
    double fp_br = -1e9, fp_bg = -1e9, fp_bb = -1e9;
    double fp_cr = -1e9, fp_cg = -1e9, fp_cb = -1e9;
    double fp_sw = -1e9, fp_fd = -1e9;
    uint32_t fp_rgbcol = 0xFFFFFFu;   // 6.433：Color_RGB 的 filter_ColorRGB（hex）
    double fp_dc_col = -1e9;          // 6.435：Colors_DarkColor 的 filter_Alpha（百分比，乘到 lerp 因子上）
    double fp_yuv_y = -1e9, fp_yuv_u = -1e9, fp_yuv_v = -1e9;   // 6.436
    double fp_hsv_h = -1e9, fp_hsv_s = -1e9, fp_hsv_v = -1e9;   // 6.437
    double fp_heat_dis = -1e9, fp_bf_size = -1e9, fp_bf_dis = -1e9, fp_cp_gamma = -1e9;   // 6.438-6.440
    double fp_lens_cx = -1e9, fp_lens_cy = -1e9, fp_lens_dis = -1e9, fp_spot_r = -1e9;   // 6.441-6.442
    double fp_flush_value = -1e9;   // 6.444
    double fp_dotc_n = -1e9;   // 6.446
    double fp_fly_dist = -1e9, fp_fly_fade = -1e9;   // 6.447
    double fp_zebra_value = -1e9;   // 6.449：FX_ZebraColor 的 filter_Value
    double fp_vig_size = -1e9;      // 6.450/6.451：Circle/HV 的 filter_Size（%，-1e9 = 未出现）
    // 6.452：Vision_Tunnel 的 filter_Value / filter_Value2 / filter_Intensity（%）
    double fp_tun_val = -1e9, fp_tun_val2 = -1e9, fp_tun_int = -1e9;
    uint8_t target_type = 0;   // 0 = Camera, 1 = Decoration
    std::string deco_tag;
    float gp[16] = {};
    uint32_t gcol[2] = {0xFFFFFFFFu, 0xFFFFFFFFu};
    uint16_t gp_mask = 0;
    uint8_t gcol_mask = 0;
    // 6.533：「是否提供」与「参数值」拆开（见 chart.h FilterEvent 同名字段的注释）。
    //   pf_mask: bit0 = filter_Fade 给了、bit1 = filter_ZoomFade、bit2 = filter_ZoomSpeed。
    uint8_t pf_mask = 0;   // bit3 = filter_Aberration 给了
    uint8_t cp_hole = 0;      // 1 = Blur_Tilt_Shift_Hole（原 cp_zoomfade = −100 的合成哨兵）
    uint8_t cp_vintage = 0;   // 1 = TV_VHS vintage（原 cp_zoomfade = −100 的合成哨兵）
    uint8_t pad_m = 0;
    double fp_fly_zoom = -1e9;
    int32_t origin_floor = -1;
};

struct RawScreenTileEv {
    int32_t floor = 0;
    double duration_beats = 0.0;
    double angle_offset = 0.0;
    double tile_x = 1.0, tile_y = 1.0;
    EaseType ease = EaseType::Linear;
    std::string event_tag;
    int32_t origin_floor = -1; };

struct RawHallEv {
    int32_t floor = 0;
    double angle_offset = 0.0;
    uint8_t enabled = 1;
    std::string event_tag;
    int32_t origin_floor = -1; };

struct RawMoveDecoEv {
    int32_t floor = 0;
    double duration_beats = 0.0;
    double angle_offset = 0.0;
    std::string tag;
    std::string event_tag;
    int32_t image_id = -1;
    double px = 0.0, py = 0.0, rot_deg = 0.0, sx = 100.0, sy = 100.0, opacity = 100.0;
    double par_x = 0.0, par_y = 0.0, par_ox = 0.0, par_oy = 0.0;
    uint32_t color = 0xFFFFFFFF;
    int32_t depth = 0;
    uint8_t visible = 1;
    EaseType ease = EaseType::Linear;
    uint32_t mask = 0;
    double piv_x = 0.0, piv_y = 0.0;
    double crop_piv_x = 0.0, crop_piv_y = 0.0;
    double orig_w = 0.0, orig_h = 0.0;
    uint8_t rel_to = 6;   // 0=Tile 1=Camera 2=Global 3=RedPlanet 4=BluePlanet 5=CameraAspect 6=LastPosition
    uint8_t masking_type = 0;
    uint8_t use_mask_depth = 0;
    int32_t mask_front_depth = 0;
    int32_t mask_back_depth = 0;
    std::string mask_target_tag;
    uint8_t image_smoothing = 1;
    int32_t origin_floor = -1; };

struct RawRepeatEv {
    // 6.745：缺键按原版 Decode 填 schema 默认（LevelEditorProperties.json RepeatEvents：
    //   repetitions=1 / floorCount=1 / interval=1 / gapLength=1 / executeOnCurrentFloor=False / repeatType=Beat / tag=""）
    int32_t floor = 0;
    uint8_t is_floor = 0; // 0=Beat, 1=Floor
    int32_t repetitions = 1;
    int32_t floor_count = 1;
    double interval = 1.0;
    uint8_t exec_cur = 0;
    std::string tag;
    int32_t gap_length = 1;
};

// 原版 AnimateTrack 事件（scnGame L466-483）：只记"这段区间用什么动画"，其余交给渲染
struct RawAnimEv {
    int32_t floor = 0;
    uint8_t has_ap = 0, ap = 0;   // trackAnimation / 已按 disabled 归零
    uint8_t has_dp = 0, dp = 0;   // trackDisappearAnimation
    float ba = 3.0f, bb = 4.0f;   // beatsAhead / beatsBehind
};

// ---- 2.9 新增事件的原始记录（HORB0023）----
struct RawScrollEv {
    int32_t floor = 0;
    double angle_offset = 0.0;
    double sx = 0.0, sy = 0.0;
    std::string event_tag;
    int32_t origin_floor = -1; };

// HORB0077：SetPlanetRotation（"设置星球轨道"）—— 不再是"角度覆盖"，而是行星位移缓动状态。
// SRC: LevelEditorProperties SetPlanetRotation = { ease: Enum:Ease, easeParts: Int 1..128,
//      easePartBehavior: Enum:EasePartBehavior(Mirror/Repeat) }；scnGame.cs:385-387 写状态，
//      :635-637 逐砖落库，消费端 scrPlanet.cs:460 scrMisc.EasedAngle。
struct RawPlanetEaseEv {
    int32_t floor = 0;
    EaseType ease = EaseType::Linear;
    int32_t parts = 1;
    uint8_t behavior = 0;   // 0 = Mirror, 1 = Repeat
};

// HORB0077：ScaleMargin（"定时窗口大小"）—— 逐砖判定窗缩放百分比。
// SRC: LevelEditorProperties ScaleMargin = { scale: Float 25..200, 默认 100, 单位 % }
struct RawScaleMarginEv {
    int32_t floor = 0;
    float scale_pct = 100.0f;
};

struct RawCondEv {
    int32_t floor = 0;
    double angle_offset = 0.0;
    std::string perfect, early, late, very_early, very_late, too_early, too_late, miss, loss, oncp;
    std::string hit_tag, barely_tag;
    // 6.744：键存在位（bit0..11 = perfectTag / earlyPerfectTag / latePerfectTag / veryEarlyTag /
    //   veryLateTag / tooEarlyTag / tooLateTag / missTag / lossTag / onCheckpointTag / hitTag / barelyTag）。
    //   原版 LevelEvent.Decode（ADOFAI/LevelEvent.cs:299-321）对**缺键**的属性填 schema 默认值：
    //   SetConditionalEvents 这 12 个 String 在 LevelEditorProperties.json 里默认全是 "NONE"，
    //   所以"没写"≠"写了空串"—— 缺键 == "NONE"（none 哨兵，不收编）；显式写 "" 才是空串，
    //   而 noneTags（RDUtils.cs:25）不含空串 ⇒ 空串槽会以 `eventTag == ""` 收编**无 tag 的事件**。
    uint16_t has_mask = 0;
};

// 6.744：RDUtils.cs:25 noneTags 六个哨兵 + :767-779 NullIfEmptyConditionalTag。
//   返回 true 表示这个字符串是"无"（含空串归一前的判断由调用方决定）。
inline bool cond_none_tag(const std::string& s) {
    static const char* const kNone[] = {"NONE", "无", "無", "AUCUN", "ŽÁDNÝ", "NICHTS"};
    for (const char* n : kNone) {
        if (s == n) return true;
    }
    return false;
}

// 6.744：scnGame.cs:993-1012 的九槽（ConditionalEventTags 顺序同 scnGame.cs:26）：
//   perfect / early / late / veryEarly / veryLate / tooEarly / tooLate / loss / onCheckpoint。
//   缺键 → schema 默认 "NONE"；中间六槽 `NullIfEmptyConditionalTag() ?? hitTag|barelyTag|missTag`；
//   loss / oncp 不过归一（"NONE" 在那两槽是有效 tag）。空槽（显式 ""）保留为空串，不当 none。
inline void cond_resolve_slots(const RawCondEv& rc, std::string out[9]) {
    auto raw = [&](int bit, const std::string& v) -> std::string {
        return (rc.has_mask & (1u << bit)) ? v : std::string("NONE");
    };
    auto nullif = [](const std::string& s) -> std::string {
        if (!s.empty() && !cond_none_tag(s)) return s;
        return std::string();
    };
    auto fallback = [](const std::string& a, const std::string& b) -> std::string {
        const std::string t = a;   // 已 nullif：空串=null
        return t.empty() ? b : t;
    };
    const std::string hit = raw(10, rc.hit_tag);
    const std::string barely = raw(11, rc.barely_tag);
    const std::string miss = raw(7, rc.miss);
    out[0] = raw(0, rc.perfect);
    out[1] = fallback(nullif(raw(1, rc.early)), hit);
    out[2] = fallback(nullif(raw(2, rc.late)), hit);
    out[3] = fallback(nullif(raw(3, rc.very_early)), barely);
    out[4] = fallback(nullif(raw(4, rc.very_late)), barely);
    out[5] = fallback(nullif(raw(5, rc.too_early)), miss);
    out[6] = fallback(nullif(raw(6, rc.too_late)), miss);
    out[7] = raw(8, rc.loss);
    out[8] = raw(9, rc.oncp);
}

struct RawInputEv {
    int32_t floor = 0;
    double angle_offset = 0.0;
    uint8_t target = 0, state = 0;
    bool ignore_input = false;   // ffxSetInputEventPlus.ignoreInput：Down 事件吞掉这次击打
    std::string tag;
    std::string event_tag;   // 6.736
    int32_t origin_floor = -1; };

struct RawSoundEv {
    int32_t floor = 0;
    double angle_offset = 0.0;
    double duration_beats = 0.0;
    std::string hitsound;      // 名字（"Kick"/"Snare"/自定义键）
    int32_t hitsound_id = -1;  // 若是内置枚举名，映射到下标
    float volume = 1.0f;
    float pitch = 1.0f;
    double offset_ms = 0.0;
    double dur_ms = 0.0;
    uint8_t is_hold = 0;
    uint8_t is_play_sound = 0;
    std::string event_tag;
    // SetHitsound 的 gameSound（0 = Hitsound, 1 = Midspin，见 GameSound.cs）
    uint8_t game_sound = 0;
    int32_t origin_floor = -1; };

struct RawDimEv {
    int32_t floor = 0;
    double len = 100.0, wid = 100.0;
};

struct RawTapEv {
    int32_t floor = 0;
    int32_t taps = 1;
};

struct RawIconEv {
    int32_t floor = 0;
    uint8_t icon = FI_NONE;
    uint8_t flip = 0, gray = 0;
    float angle = 0.0f;
};

struct RawHudTextEv {
    int32_t floor = 0;
    double duration_beats = 0.0;
    double angle_offset = 0.0;
    std::string title;
    uint32_t color = 0xFFFFFFFF;
    uint8_t has_title = 0, has_color = 0, has_pos = 0;
    double px = 0.0, py = 0.0;
    EaseType ease = EaseType::Linear;
    // SRC: ffxSetDefaultText.cs:160-171 —— defaultTextShadowColor / levelTitlePosition
    uint32_t shadow = 0x00000000u;
    uint8_t has_shadow = 0;
    std::string congrats_text;
    std::string perfect_text;
    uint8_t has_congrats = 0, has_perfect = 0;   // S4-8：键是否出现（原版 disabled 语义）
    std::string event_tag;   // 6.736
    int32_t origin_floor = -1; };

    struct RawSetTextEv { int32_t floor = 0; double angle_offset = 0.0; std::string tag; std::string text;
                          std::string event_tag;  int32_t origin_floor = -1; };   // 6.736

    // SRC: ffxSetObjectPlus.cs:238-283 —— SetObject 原始参数（时序在收尾统一换算）
    struct RawSetObjEv { int32_t floor = 0; double angle_offset = 0.0; SetObjectEv ev{}; double duration_beats = 0.0;
                         std::string event_tag; int32_t origin_floor = -1; };   // 6.736

    struct RawChk { int32_t floor; double ao; int32_t off; std::string event_tag; int32_t origin_floor = -1; };

    struct RawAutoPlayEv {
        int32_t floor = 0;
        uint8_t enabled = 1;
        uint8_t safety_tiles = 0;
        uint8_t show_status = 1;
    };

}  // namespace ho::parse
