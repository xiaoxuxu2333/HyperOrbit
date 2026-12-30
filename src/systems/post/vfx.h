// systems/post/vfx.h — VfxState（滤镜链/one-shot 状态）与后处理解算接口。
#pragma once

#include <climits>
#include <cstdint>
#include <vector>
#include "systems/track/chart.h"

struct TileMoveActive {
    int32_t start_floor = 0;
    int32_t end_floor = 0;
    float dx = 0.0f;
    float dy = 0.0f;
    float rot_deg = 0.0f;
    float scale = 1.0f;
    float opacity = 1.0f;
    uint8_t has_dx = 0;
    uint8_t has_dy = 0;
    uint8_t has_rot = 0;
    uint8_t has_scale = 0;
    uint8_t has_opacity = 0;
    float t = 1.0f;
    int32_t gap_length = 0;
    float scale_y = 1.0f;
    uint8_t has_scale_y = 0;
};

struct TileRecolorActive {
    int32_t start_floor = 0;
    int32_t end_floor = 0;
    uint32_t color = 0xFFFFFFFF;
    uint8_t style = 0;
    uint8_t has_color = 0;
    uint8_t has_style = 0;
    float t = 1.0f;
    float glow = 100.0f;
    uint8_t has_glow = 0;
    uint32_t color_seg = 0;
    int32_t gap_length = 0;
    // Stripes（TrackColorType=1）要按「(startOfColorChange - seqID) 奇偶」逐砖选 color1/color2，
    //   再各自从当前色补间（scrFloor.ColorFloor L1806-1824 → TweenColor）。段色里没有时间，
    //   所以这一类不走 ColorSeg，改由这里带目标双色下来，与 Single 共用线性 u。
    uint32_t color2 = 0xFFFFFFFF;
    uint8_t has_color2 = 0;
    uint8_t type = 0;        // 生效的 TrackColorType（has_type ? 事件值 : 谱面默认）
    // 6.645：type≥2 的动画参数（scrFloor.ColorFloor L1799-1805 写入砖、Update L1244-1288 驱动）。
    //   这一类**不走** TweenColor：原版到位即 `floorRenderer.color = color1`，之后每帧按
    //   `Time.time + specialTimeOffset` 重算，所以这里也用同一套而不是 rc.t 插值。
    uint8_t pulse = 0;
    float anim_dur = 1.0f;
    float pulse_len = 1.0f;
    // 6.699：RecolorTrack 的 trackTexture（ffxRecolorFloorPlus.cs:143-155）。原版是事件时刻直接
    //   `target.customTexture = texture`，事件跑完之后仍保留 ⇒ 这里让"已生效的最晚一条事件"一直带下去。
    int32_t tex_index = 0;      // 0 = 不动；>0 = Chart::track_textures[k-1]
    float tex_scale = 1.0f;
    uint8_t has_tex = 0;
};

struct DecoRenderItem {
    int32_t image_id = -1;
    int32_t depth = 0;
    uint8_t rel_to = 0;     // 0=Tile, 1=Camera, 2=Global, 3=RedPlanet, 4=BluePlanet, 5=CameraAspect
    uint8_t blend_mode = 0; // 0=Alpha, 1=Additive/LinearDodge, 2=Screen, 3=Multiply, 4=Difference, 5=Overlay, 6=SoftLight
    uint8_t lock_rot = 0;
    uint8_t lock_scale = 0;
    uint8_t masking_type = 0;   // 0=None, 1=Mask, 2=VisibleInsideMask, 3=VisibleOutsideMask
    uint8_t use_mask_depth = 0;
    int32_t mask_front_depth = -1;
    int32_t mask_back_depth = -1;
    double x = 0.0, y = 0.0;
    float pivot_x = 0.0f, pivot_y = 0.0f;
    float rot_deg = 0.0f;
    float scale_x = 1.0f, scale_y = 1.0f;
    float orig_w = 0.0f, orig_h = 0.0f;
    float tile_x = 1.0f, tile_y = 1.0f;
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
    int32_t seq = 0; // 收集顺序（= 谱面 decorations 下标顺序），用于同 depth 内的稳定叠放
    std::string_view tag; // 谱面 tag 原文（调试对拍用；指向 chart 内存，生命周期够）
    std::string_view mask_target_tag;
    int32_t deco_filter_idx = -1;
    uint8_t image_smoothing = 1;
};

struct TextItem {
    float x = 0.0f, y = 0.0f;
    float size_px = 32.0f;
    float rot_deg = 0.0f;
    float scale_x = 1.0f, scale_y = 1.0f;
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
    uint8_t align = 0;
    uint8_t font_id = 0;
    uint8_t rel_to = 0;
    uint8_t lock_rot = 0;
    uint8_t lock_scale = 0;
    int depth = 0;
    int32_t seq = 0;
    std::string text;
};

struct ParticleItem {
    float x = 0.0f, y = 0.0f;
    float size = 8.0f;
    float rot = 0.0f;
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
    int32_t image_id = -1;   // 粒子贴图（decorationImage）；<0 表示原版默认白点
    int32_t depth = 0;
    int32_t seq = 0;
    uint8_t masking_type = 0, use_mask_depth = 0, blend_mode = 0;
    int32_t mask_front_depth = 0, mask_back_depth = 0;
    std::string_view tag;
    float uv_sx = 1.0f, uv_sy = 1.0f, uv_ox = 0.0f, uv_oy = 0.0f;
};

// ---- AddObject 对象装饰（kind==3）· Floor 副本 ----
// 真值链：
//   SRC scrObjectDecoration.cs:9-19  floor/floorRenderer 指向 prefab **副本**，不改 listFloors
//   SRC scrDecoration.cs:229-234      SetPosition 开头 `if (parallax == null) return;`
//   ⇒ 副本根与子物体全在 prefab 原点 = 世界 (0,0)（台账 6.490 探针实测）
//   SRC scrObjectDecoration.cs:264-289 砖面 = ColorFloor(trackColor/secondaryTrackColor/
//       trackColorType/trackColorAnimDuration)、顶光 = light_white，ScaleXY(1.28)，
//       color.a = trackGlowColor.a × 0.8 × floor.opacity
//   SRC scrFloor.cs:257-262 + scrDecoration.cs:868-874  trackType=Midspin 时 SetFloorMidspin(360°)
//       否则 SetFloorAngle(trackAngle)：_angle0=-180、_angle1=180-angle
struct ObjFloorDraw {
    float x = 0.0f, y = 0.0f;   // 世界坐标（真值恒 0,0）
    float in_deg = 180.0f;      // 入口方向（含装饰自身 rotation）
    float out_deg = 0.0f;       // 出口方向（含装饰自身 rotation）
    uint8_t midspin = 0;        // 走 PS 的 +16 尖头砖分支
    uint8_t style = 0;          // TrackStyle（Standard/Neon/NeonLight/Basic/Gems/Minimal）
    uint8_t glow_on = 0;
    uint8_t pad_[3]{};
    float half = 0.95f;         // 砖半宽（砖间距单位；= 0.95 × tileSize × scale）
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;   // 砖面颜色（已乘 trackOpacity/装饰 opacity）
    float glow_r = 1.0f, glow_g = 1.0f, glow_b = 1.0f, glow_a = 0.0f;
    float glow_half = 1.0923f;  // 顶光半边（砖间距单位；light_white 3.2768 世界单位 /1.5 /2 × scale）
    int32_t depth = 0;
    uint8_t icon = 0, icon_flip = 0, icon_outline = 0, red_swirl = 0, gray_ss = 0;
    float icon_angle = 0.0f;
};

// ---- AddObject 对象装饰（kind==3）· Planet 副本 ----
// 真值链：
//   SRC scrObjectDecoration.cs:157-168  Planet 的 6 个 appearanceRenderer 统一
//       `sortingOrder = -depth`、`sortingLayer = depth>=0 ? "Bg" : "Default"`
//       ⇒ 本体/光晕彼此不分先后，整团都在砖层之上（Bg 压 Default，台账 6.99）
//   SRC PlanetRenderer.cs:281-296  SetPlanetColor：sprite.color = color；ring alpha = a×0.4
//   SRC PlanetRenderer.cs:338-344  SetCoreColor：glow.color = color.WithAlpha(glow.color.a × color.a)
//   SRC PlanetRenderer.cs:242-246  EnableCustomColor：本体贴图 = tex_planetWhite
//   SRC PlanetSprite.cs:82-85      _Frame = unscaledTime × 12 % 11（11 帧 12fps）
//   探针真值（6.492 decos）：Planet lsc 0.9、Glow = bottomglow_E2 lsc 1.0 alpha 0.4 so=-1
//   精灵真值（UnityPy）：white-planet-pixel ppu 1.2931 ⇒ 本体方片 0.7733 世界单位；
//       bottomglow_E2 220² @ppu100 ⇒ 2.2 世界单位
//   像素真值（6.492 ff0000 帧）：本体直径 76.7px = 0.7733×0.9×110.15 ✓、外晕 ~±100px ✓
struct ObjPlanetDraw {
    float x = 0.0f, y = 0.0f;    // 世界坐标（同 Floor 副本：SetPosition 早退，恒 0,0）
    float body_half = 0.232f;    // 本体半边 = 0.7733/2 × 0.9 / 1.5（内部单位=砖距；世界→内部 ÷1.5）
    float glow_half = 0.733f;    // 光晕半边 = 2.2/2 / 1.5
    float rot = 0.0f;            // 装饰自身 rotation（弧度；圆盘无视觉差异，仅记录）
    uint8_t tex = 0;             // 0=planet-white 1=red 2=blue 3=gold
    uint8_t pad_[3]{};
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;   // 本体 color（planetColor）
    float glow_r = 1.0f, glow_g = 1.0f, glow_b = 1.0f, glow_a = 0.0f;
    float tail_r = 0.0f, tail_g = 0.0f, tail_b = 0.0f, tail_a = 0.0f;
    int32_t depth = 0;
    int32_t seq = 0;
};

// ---- AddObject 对象装饰（kind==3）· PlayerBubble（type=2）----
// 真值链：PlayerBubble.cs + scrDecoration.cs:884-898
struct ObjBubbleDraw {
    float x = 0.0f, y = 0.0f;
    float scale = 1.0f;
    float alpha = 1.0f;
    float spin_deg = 0.0f;
    int32_t depth = 0;
    int32_t seq = 0;
};

struct VfxPostScalars {
    float bg_color[4] = {0.0f, 0.0f, 0.0f, 1.0f};    // 6.315：当前 CustomBackground 图像（chart.image_names 下标，-1 = 无）
    int32_t bg_img_id = -1;
    float bg_img_color[4] = {1.0f, 1.0f, 1.0f, 1.0f};
    uint8_t bg_img_lock_rot = 1;
    uint8_t bg_img_mode = 0;     // 0=FitToScreen 1=Unscaled 2=Tiled
    float bg_img_scaling = 1.0f;
    float bg_orig_w = 0.0f, bg_orig_h = 0.0f;
    uint8_t bg_img_loop = 1;     // loopBG（scrCustomBackgroundSprite.cs:91-184 的重复逻辑）
    uint8_t bg_img_smooth = 1;   // imageSmoothing（false ⇒ SetPointSamplingVariant(true)）
    float bg_img_par_x = 100.0f, bg_img_par_y = 100.0f;  // scrParallax multiplier (%)
    // SRC: scrFloor.cs:1623-1655 —— _ShadowColor 按风格给默认（Basic/Minimal 透明、
    //   Neon/NeonLight 白 0.35、Standard 黑 0.45），谱面写了 trackShadowColor 就整色覆盖。
    //   口径 ABGR（parse_hex_color 同口径）。
    uint32_t floor_shadow_color = 0x73000000u;  // 默认 Standard：黑 a=0.45
    uint8_t floor_icon_outline = 0;             // miscSettings.floorIconOutlines
    float bg_flash[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float fg_flash[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    double shake_dx = 0.0;
    double shake_dy = 0.0;
    float bloom_intensity = 0.0f;
    float bloom_threshold = 0.5f;
    // CameraFilterPack_Colors_HUE_Rotate 的 _TimeX：从该滤镜启用时刻起每秒 +1（含初始 1），>100 归 0
    float hue_time = 1.0f;
    float bloom_color[3] = {1.0f, 1.0f, 1.0f};
    float planet_scale[3] = {1.0f, 1.0f, 1.0f};
    float orbit_radius = 1.0f;
    float filter_val[static_cast<size_t>(FilterType::Count)]{};
    // 6.456 组件安装序（顺序链用）：原版 Decode→Setup 按谱面 actions 的顺序 AddComponent，
    //   动态段就从 52/13 往后追加 ⇒ "某个滤镜第一次出现在谱面里"的先后 = 组件在相机上的先后。
    //   存 1 起算（0 = 没出现过），由 vfx.cpp 的事件循环按时间顺序打标。
    uint16_t filter_rank[static_cast<size_t>(FilterType::Count)]{};
    uint16_t filter_rank_next = 0;
    // 6.6xx：只记 **advanced**（= 加载期真正 AddComponent 的那一支）的首现序。
    //   filter_rank 会把 legacy SetFilter 也算进去；同一 FilterType 同时有 legacy/advanced 两支时
    //   （Arcade、Aberration/Chroma2、Blur/Blur_Movie），动态段的排序必须用这一份，否则会被
    //   早出现但根本不装组件的 legacy 事件把序提前。
    uint16_t filter_rank_adv[static_cast<size_t>(FilterType::Count)]{};
    uint16_t filter_rank_adv_next = 0;
    // 6.658：背景层（BGMovingCam）自己的 advanced 首现序。前景/背景是两条独立组件链，
    //   混用 filter_rank_adv 会让两条链互相插序（例：背景先出现 SuperComputer 会把前景的序顶掉）。
    uint16_t filter_rank_adv_bg[static_cast<size_t>(FilterType::Count)]{};
    uint16_t filter_rank_adv_bg_next = 0;
    // CameraFilterPack_Blur_Movie 的真实字段（对应 shader 的 _Radius / _Factor / FastFilter）
    float blur_movie = 0.0f;
    float blur_radius = 0.0f;   // 已 /100 的 Radius
    float blur_factor = 200.0f; // 已 /100 的 Factor
    float blur_fast = 1.0f;
    // CameraFilterPack_TV_Chromatical2 的真实字段（_Value / Fade / ZoomFade / ZoomSpeed，均已 /100）
    bool chroma_on = false;
    float chroma_a = 0.0f;
    float chroma_fade = 1.0f;
    float chroma_zoom = 0.0f;
    float chroma_speed = 0.0f;
    // CameraFilterPack_TV_ARCADE（CRT 桶形+扫描线，arcade_1.asm）：_Distortion 已 /100
    bool arcade_on = false;
    // 6.171：legacy（SetFilter "Arcade"）与 advanced（CameraFilterPack_TV_ARCADE）是两份独立组件，
    //   arcade_on 只是二者的 OR；reset 时必须分开清（见 vfx.cpp 注释）
    bool arcade_on_leg = false;
    bool arcade_on_adv = false;
    float arcade_d = 0.0f;
    float arcade_time = 0.0f;   // 6.578：_TimeX = 1 + Σ启用时长（关闭冻结、重开续涨，>100 归零）
    int64_t arcade_t0_ns = 0;   // 仅调试打印用（最近一次开启时刻）
    // 6.579：OilPaint（legacy SetFilter "OilPaint" → CameraFilterPackLegacy_Pixelisation_OilPaint）
    //   `_Value` = 谱面 intensity 原值（0..100），shader 里当**像素步长**用（step = Value/(W,H)）。
    bool oil_on = false;
    float oil_value = 0.0f;
    // TV_WideScreen 的 Size（事件的 filter_Size，未换算；<0 = 没给）
    float ws_h_size = -1.0f;
    float ws_v_size = -1.0f;
    // HORB0040：同上的 filter_Smooth（<0 = 没给）。shader 里它是硬边的过渡宽度（cb0[2].z）。
    float ws_h_smooth = -1.0f;
    float ws_v_smooth = -1.0f;
    // 6.82 取证结论（temp\tb3.py 实测，判据=每行 98 分位 > 12）：
    //   原版 174–191 s 上黑边 75 px（= Size 61 生效，Smooth 1）；191.6 s 被 floor 9605 的
    //   `Grayscale(false, disableOthers)`/`AAA_SuperComputer(false, disableOthers)` 清掉后归 0；
    //   之后 9606 的 H(Size 55, Smooth 0, dur 0) **没能点回来**（192–205 s 恒 0）；
    //   206.0 s 起 H(Size 55, Smooth 0, dur 16) 点回来了，但黑边是 **120 px（组件缺省 Size=37.5）**，
    //   即 Smooth=0 时谱面的 Size 不生效（= ResetFilterValues 把字段还原成预制体默认）。
    //   ⇒ 三条落码规则：①任何 disableOthers 事件把 H 闩掉；②只有 duration>0 的 H 事件能解闩；
    //   ③Smooth<=0 时黑边取缺省 120 px（Size 忽略），Smooth>0 才用谱面 Size。
    bool ws_h_block = false;
    // 6.155：TV_WideScreenVertical **会**出现（84–92 s 实测 186/281 px）。
    //   6.83 的"从不出现"结论作废：174–191 s 那些点 Size≈80，按下面的线性拟合本来就该是 0 黑边。
    //   竖版落码：bar_uv = max(0, 0.5964 - 0.009*Size)，两点实测拟合
    //   （Size 50 → 281 px、Size 55.5 → 186 px，均在 1920 宽上量得）。
    bool ws_v_on = false;
    // 6.356：CameraFilterPackLegacy_Sharpen_Sharpen（sharpen_sharpen_1.asm）
    //   组件字段 Value 恒 4.000（0/50/100 三点实测），Value2 = fIntensity ⇒ 采样偏移 = Value2/_ScreenResolution.x
    bool sharpen_on = false;
    float sharpen_off = 0.0f;   // = _Value2 = fIntensity（0..1）
    // 6.356：CameraFilterPackLegacy_TV_CompressionFX（tv_compressionfx_1.asm）
    //   _Parasite = 3*fIntensity（_filters.txt 实测 0/1.500/3.000）
    //   _TimeX    = 1 + Σ(启用时长)（实测 2.5076 / 5.5042 / 8.4934，段与段之间不清零）
    bool comp_on = false;
    float comp_time = 1.0f;
    // 6.357：CameraFilterPackLegacy_Edge_Neon（edge_neon_1.asm）
    //   只有开关：_EdgeWeight 恒 7.500（0/50/100 三点实测相同），强度不写入组件
    bool neon_on = false;
    // 6.358：CameraFilterPackLegacy_TV_LED（tv_led_1.asm）
    //   组件字段 {TimeX, Distortion(private), Size}；_Distortion 实测三点恒 1.000 ⇒ 不随强度写。
    //   _Size = RoundToInt(5·fIntensity)：原版三强度网格周期实测 0(=整屏单格) / 2 px / 5 px。
    //   _TimeX 与 Compression 同语义：1 + Σ(启用时长)。
    bool led_on = false;
    float led_size = 0.0f;
    float led_time = 1.0f;
    // 6.362：Blizzard（blizzard_1.asm）：只有开关 + 时间相位；_Size/_Fade 恒 1.0 ⇒ 不看 fIntensity
    bool bliz_on = false;
    float bliz_time = 1.0f;      // _TimeX = 1 + Σ(启用时长)，>100 归零
    float bliz_scale = 1.0f;     // _Size = 1.0000（.ctor 默认值，SetFilter 不写）
    // 6.364：Rain（atmosphere_rain_1.asm）：只有 Intensity 随强度（K = 0.5·fI），其余字段 .ctor 默认、
    //   SetFilter 不写 ⇒ Fade=1 DirX=0.12 Speed=0.275 Size=1.5 Dist=0.05 Storm=1。
    //   _TimeX 已实测不参与可见计算（台账 6.364.2），保留只为与 Compression/LED 同口径。
    bool rain_on = false;
    float rain_time = 1.0f;
    float rain_intensity = 0.0f;   // K = 0.5·fI（原版 _filters.txt I=100 段实测 Intensity=0.500）
    float rain_fade = 1.0f;
    float rain_dirx = 0.12f;
    float rain_size = 1.5f;
    float rain_dist = 0.05f;
    float rain_sflash = 1.0f;
    float rain_a = 1.0f;           // ts = cb0[2].x·cb0[3].x = _TimeX·Speed（6.367 RenderDoc 真值）
    // 6.370：CameraFilterPackLegacy_Noise_TV（Static）。真值 temp\evidence\shaders\noise_tv_leg_1.asm：
    //   uv2 = v0 + _TimeX*(10, 0.5)；o = _Value*(tex(uv2) - src) + src
    //   _Value = fI（_filters.txt Static 段 Fade=1.000 / Value2..4 恒 1.000 且 shader 只用 cb0[2].y）
    bool static_on = false;
    float static_time = 1.0f;      // _TimeX = 1 + Σ(启用时长)，>100 归零
    // 6.372：Real_VHS 启用标志。原版 intensity=0 也有效果（amt 只乘最后一项 VHS2 叠加），
    //   所以 filter_val 为 0 不能当"关"，需要独立开关位。
    bool vhs_on = false;
    bool vhs_vintage = false;
    // 6.749：Legacy FX_Glitch1 启用标志与 _TimeX。
    //   真值 glitch1_p1_d.asm：cb0[2].x = _TimeX（动态，round(T*4) 进块种子、round(h*16*T)/h 进逐块哈希），
    //   cb0[2].y = _Value（组件默认恒 6.0，只缩放位移/色差强度；intensity 不参与）。
    //   原版 OnRenderImage 每帧 `TimeX += deltaTime; if (TimeX > 100) TimeX = 0`（.ctor 1.0）
    //   ⇒ 1 + Σ启用时长，关闭冻结、重开续涨。6.596 曾把 cb0[2].x/y 语义颠倒成静态 0.75，已废止。
    bool glitch_on = false;
    float glitch_time = 1.0f;      // _TimeX = 1 + Σ(启用时长)，>100 归零
    // 6.374：CameraFilterPack/FX_EarthQuake（eq_p1.asm + eq_il.txt）。
    //   shader 只读 cb0[2] = (_TimeX, _Value=Speed, _Value2=X, _Value3=Y)：
    //     s1 = round_z(_TimeX*Speed)；hx/hy = 哈希(s1) / 哈希(s1+23)
    //     uv = v0 + (X*hx - X*0.5, Y*hy - Y*0.5)  ⇒ 每帧整屏平移 ±(X/2, Y/2)
    //   反射层未初始化未传字段置 0（非 ctor Speed=15/X=Y=0.008）；0 ⇒ s1=0、offset=0 恒等。
    //   eq_speed/eq_x/eq_y 已是组件字段值（chart.cpp 谱面 % /100）。intensity 不进计算。
    bool eq_on = false;
    float eq_speed = 0.0f, eq_x = 0.0f, eq_y = 0.0f;
    // 6.375：CameraFilterPack/AAA_SuperComputer（sc_ps.asm 188 行）。
    //   反射层未初始化未传字段置 0（非 ctor）。末混 `a = 1 − _AlphaHexa`：
    //   _AlphaHexa=0 ⇒ a=1 原图直通；=1 ⇒ a=0 全用计算色。sc_alpha 已是 0..1（chart.cpp /100）。
    //   其余槽位（ShapeFormula/Shape/Radius/BorderSize/SpotSize/BorderColor/center）asm 槽位推断，非零帧待验。
    bool sc_on = false;
    float sc_alpha = 0.0f;   // _AlphaHexa（cb0[6].x），缺省 0 ⇒ 直通
    // 6.376：CameraFilterPack/Edge_Edge_filter（edge_p1.asm 47 行 + edge_il.txt）。
    //   ps：g4 = |up−dn| + |rt−lf|，len = sqrt(dp4(g4*0.5))（含 alpha 通道），o.rgb = c.rgb + len·amp.rgb。
    //   组件 .ctor 只给 TimeX=1.0 / GreenAmplifier=2.0，Red/Blue 是 C# 字段默认 0.0 ⇒ amp = (0,2,0)，
    //   intensity 不进计算（组件无该字段）。开关走 ws_flags bit9。
    bool edge_edge_on = false;
    // 6.376：三通道 Amplifier（float，反射层 % ⇒ /100）。运行时未传字段置 0（非 ctor Green=2.0）。
    float edge_amp_r = 0.0f, edge_amp_g = 0.0f, edge_amp_b = 0.0f;
    // 6.376：CameraFilterPack/Color_Switching（cs_p1.asm）：按模式做 6 路通道重排，
    //   模式来自 filter_Color（组件把 int Color 塞进 `_Distortion`），其它值输出白。
    //   开关走 ws_flags bit10，模式放 bits 20..23（2^20 倍数，对所有既有 fmod 判据无扰动）。
    bool cs_on = false;
    int cs_mode = 1;   // 0..5；缺省 = 组件 .ctor 的 Color=1
    // 6.378：CameraFilterPack/Colors_RgbClamp（rgbclamp_p1.asm）。8 个上下限已换算成 0..1：
    //   逐通道先 [Start,End] 钳制，再整体 [RGB_Start,RGB_End] 钳制；alpha 直通。
    //   缺省按 .ctor：Start 全 0 / End 全 1（恒等）。
    bool  rgbc_on = false;
    float rgbc_r0 = 0.0f, rgbc_r1 = 1.0f;
    float rgbc_g0 = 0.0f, rgbc_g1 = 1.0f;
    float rgbc_b0 = 0.0f, rgbc_b1 = 1.0f;
    float rgbc_s0 = 0.0f, rgbc_s1 = 1.0f;
    // 6.379：CameraFilterPack/EXTRA_Rotation（er1.asm ps_4_0）。uv 变换不是颜色运算：
    //   out = R(-rot)·(uv-(px,py)) + 0.5；rot=0 且 px=py=0.5 时逐字节恒等。
    bool  er_on = false;
    float er_deg = 0.0f;   // = -filter_Rotation（ps 里乘 π/180，IL 里先 neg）
    float er_px = 0.5f;    // PositionX/100
    float er_py = 0.5f;    // PositionY/100
    uint8_t er_plane = 1;  // 1=Foreground(主相机整幅) / 0=Background(BGMovingCam 只背景层)
    // 6.380：Distortion_Dissipation（= cb0[2].y；inten=0 时数学恒等，见 post.hlsl 短路）
    bool  diss_on = false;
    float diss_val = 1.0f;
    // 6.381：Colors_Adjust_FullColors（vfx 侧已 /100）
    bool  fc_on = false;
    float fc_rr = 1.0f, fc_rg = 0.0f, fc_rb = 0.0f;
    float fc_gr = 0.0f, fc_gg = 1.0f, fc_gb = 0.0f;
    float fc_br = 0.0f, fc_bg = 0.0f, fc_bb = 1.0f;
    float fc_cr = 0.0f, fc_cg = 0.0f, fc_cb = 0.0f;
    // 6.382：Gradients_ElectricGradient（不 /100）
    bool  eg_on = false;
    float eg_switch = 1.0f, eg_fade = 1.0f;
    float waves_time = 0.0f;   // 6.386: Waves 的 _TimeX（首个启用时刻起的启用时长）
    // 6.393：CameraFilterPack_Light_Water2。真值 temp\evidence\lightwater_il.txt：
    //   字段 TimeX(初值 1) / Speed(0.2) / Speed_X(0.2) / Speed_Y(0.3) / Intensity(2.4)，
    //   OnRenderImage 里 `TimeX += deltaTime`（不乘 Speed）、>100 归 0，然后
    //   SetFloat _TimeX / _Value=Speed / _Value2=Speed_X / _Value3=Speed_Y / _Value4=Intensity。
    //   SetFilter 只写 Intensity = 2.4·fI（台账 6.356），Speed 三兄弟保持 .ctor 默认。
    bool  lw_on = false;
    float lw_inten = 0.0f;     // = 2.4·fI
    float lw_speed = 0.2f;
    float lw_speedx = 0.2f;
    float lw_speedy = 0.3f;
    float lwater_time = 1.0f;  // _TimeX（.ctor 初值 1.0，只能由区间累加推进）
    // 6.395：CameraFilterPackLegacy_FX_Funk / CameraFilterPackLegacy_TV_80（legacy 15 项里唯二
    //   被谱面真实用到的）。两者在 ffxSetFilterPlus.cs 里都是空 fallthrough ⇒ 只写开关、
    //   强度无效；shader（funk_398.asm / e80_398.asm）只读 _TimeX（+ TV_80 的 _ScreenResolution.y）。
    //   _TimeX 与 Compression 同口径：1 + Σ启用时长，>100 归零。
    bool  funk_on = false;
    float funk_time = 1.0f;
    bool  e80_on = false;
    float e80_time = 1.0f;
    // 6.576：legacy "FiftiesTV" → CameraFilterPack_TV_50（IL temp\evidence\il_tv50_cut1.txt）
    //   字段只有 TimeX / Fade（.ctor 都 1.0），SetFilter 落在 `break` ⇒ 强度无效、恒满强度。
    //   _TimeX 与 TV_80 同口径（1 + Σ启用时长，>100 归零）；shader 还读 _ScreenResolution.y。
    bool  f50_on = false;
    float f50_time = 1.0f;
    float f50_fade = 1.0f;
    // 6.577：legacy "HexagonBlack" → CameraFilterPackLegacy_FX_Hexagon_Black（IL temp\evidence\il_4set.txt）
    //   字段 TimeX(.ctor 1) / Value(.ctor 1)；PS 只读 _Value 与 _ScreenResolution.xy（_TimeX 被优化掉）。
    //   强度 = `Mathf.Max(0.2, I)`（ffxSetFilterPlus.cs:161）⇒ 恒非零，只能靠 enabled 关。
    bool  hb_on = false;
    float hb_value = 1.0f;
    // 6.582：legacy "SuperDot" → CameraFilterPackLegacy_FX_superDot（IL temp\evidence\il_3left.txt）
    //   字段只有 TimeX(.ctor 1)；PS 只读 _ScreenResolution.xy（_TimeX / _Distortion 都被优化掉）
    //   ⇒ 纯空间量化，没有强度参数，也没有时间项。
    bool sdot_on = false;
    // 6.583：legacy "Weird3D" → CameraFilterPackLegacy_TV_Video3D（IL 同 il_3left.txt）
    //   PS 通篇没有 cb0[*]，全是立即数 ⇒ 纯静态：不吃时间、不吃强度、不吃分辨率。
    bool w3d_on = false;
    bool mars_on = false;
    float mars_fade = 0.0f;
    float mars_dist = 1.0f;
    bool bcs_on = false;
    float bcs_bright = 1.0f;
    float bcs_sat = 1.0f;
    float bcs_cont = 1.0f;
    // 6.398：CameraFilterPack_Colors_Brightness（bright_1.asm，单参数 B = _Brightness）
    bool  cbright_on = false;
    float cbright_val = 1.5f;   // 组件 .ctor 缺省 1.5
    // 6.399：CameraFilterPack_Colors_BleachBypass（_Value，0..1；关闭时回 0 = 恒等）
    bool  cbleach_on = false;
    float cbleach_val = 1.0f;   // 组件 .ctor 缺省 1.0（= 100% 漂白）
    // 6.415：Edge 四支（Edge_BlackLine / Golden / Sobel / Sigmoid）
    //   kind: 1=BlackLine 2=Golden 3=Sobel 4=Sigmoid（0 = 关）
    //   gain 只对 Sigmoid 有效（_Gain，.ctor 缺省 3.0，谱面 filter_Gain 为百分比 /100）
    bool  edge_on = false;
    float edge_fade = 0.0f;   // 0..1（组件销毁后收尾用；原版无渐变量，最终 lerp 权重）
    int   edge_kind = 0;
    float edge_gain = 3.0f;
    // 6.416：TV_Old（tvo_01.asm）—— _TimeX = 1 + Σ启用时长；无其它参数
    bool  tvold_on = false;
    float tvold_time = 1.0f;
    // 6.416：TV_Rgb（tvrgb_01.asm）—— 唯一参数 Distortion（cell = 6*Distortion 像素）
    bool  tvrgb_on = false;
    float tvrgb_dist = 1.0f;
// 6.417：Drawing_Laplacian（dlap_01.asm）—— 无参数，只维护开关与淡入淡出
bool  lap_on = false;
float lap_fade = 0.0f;
// 6.420：FX_8bits_gb（f8gb_01.asm）—— 开关 / Brightness（_Distortion）/ _TimeX
bool  gb_on = false;
float gb_bright = 0.001f;
float gb_time = 1.0f;
// 6.421：Drawing_Toon（dtoon_01.asm）—— 开关 / Threshold（cb0[2].y）/ DotSize（cb0[4].x）
bool  toon_on = false;
float toon_thr = 1.0f;
float toon_dot = 1.0f;
// 6.422：Drawing_Comics（dc_01.asm）—— 开关 / DotSize（cb0[4].x，.ctor 0.5）
bool  comics_on = false;
float comics_dot = 0.5f;
// 6.423：Drawing_Lines（dl_01.asm）—— S=cb0[2].y(_Value=Number) / P=cb0[2].z(_Value2=Random)
bool  dlines_on = false;
float dlines_s = 1.0f;
float dlines_p = 0.5f;
// 6.425：FX_Grid（fxg_01.asm）—— S = cb0[2].y(_Distortion)，.ctor 1.0
bool  fxgrid_on = false;
float fxgrid_s = 1.0f;
// 6.426：FX_Scan（fxs_01.asm）—— cb0[2].x=_Value(Size, .ctor 0.025) / cb0[2].y=_Value2(Speed, 1.0)
bool  fxscan_on = false;
float fxscan_size = 0.025f;
float fxscan_speed = 1.0f;
float fxscan_time = 0.0f;
// 6.427：Colors_Threshold（q_Colors_Threshold_01.asm）—— _Distortion = Threshold（.ctor 0.3）
bool  thr_on = false;
float thr_val = 0.3f;
// 6.431：Colors_Adjust_ColorRGB —— 逐通道加法偏移（已 /100，0..1 量纲）
bool  cargb_on = false;
float cargb_r = 0.0f, cargb_g = 0.0f, cargb_b = 0.0f, cargb_br = 0.0f;
// 6.433：Color_RGB —— 乘性颜色（0..1 三分量）；rgbmul_on = 这一帧生效
bool  rgbmul_on = false;
float rgbmul_r = 1.0f, rgbmul_g = 1.0f, rgbmul_b = 1.0f;
// 6.434：FX_Mirror（无参数）
bool  mirror_on = false;
// 6.435：Colors_DarkColor —— _Value2（缺省 11）
bool  dc_on = false;
float dc_col = 11.0f;
// 6.436：Color_YUV（_Y/_U/_V，缺省 0）
bool  yuv_on = false;
float yuv_y = 0.0f, yuv_u = 0.0f, yuv_v = 0.0f;
// 6.437：Colors_HSV（_HueShift=180, _Saturation=1, _ValueBrightness=1）
bool  hsv_on = false;
float hsv_h = 180.0f, hsv_s = 1.0f, hsv_v = 1.0f;
// 6.438-6.440
bool  heat_on = false;
float heat_dis = 1.0f;
bool  fcp_on = false;
float fcp_gamma = 1.0f;
bool  bf_on = false;
float bf_size = 1.0f, bf_dis = 1.0f;
// 6.441-6.442
bool  lens_on = false;
float lens_cx = 0.0f, lens_cy = 0.0f, lens_dis = 1.0f;
bool  spot_on = false;
float spot_r = 0.2f;
// 6.443：TV_Videoflip 的 _TimeX = 1 + Σ(启用时长)
bool  tvflip_on = false;
float tvflip_time = 1.0f;
// 6.444：Distortion_Flush（_TimeX = 1 + Σ启用时长；Value 谱面可给）
bool  flush_on = false;
float flush_value = 5.0f;
float flush_time = 1.0f;
// 6.446：FX_Dot_Circle（Value = 网格边长 px）
bool  dotc_on = false;
float dotc_n = 0.0f;
// 6.447：Fly_Vision（Distortion/Fade/Zoom 谱面可给；fly_value4 复用为 Zoom）
bool  fly_on = false;
float fly_dist = 0.25f;
float fly_fade = 0.4f;
float fly_value4 = 0.25f;
// 6.449：FX_ZebraColor（_Value .ctor 3；_TimeX 累加）
bool  zebra_on = false;
float zebra_value = 3.0f;
float zebra_time = 1.0f;
// 6.450/6.451：TV_WideScreenCircle/HV（Size .55 / Smooth .01；_TimeX 累加；StretchX/Y=1 不读）
bool  vig_on = false;
float vig_size = 0.55f;
float vig_smooth = 0.01f;
float vig_kind = 0.0f;   // 0 = Circle（径向），1 = HV（x/y 分离）
// 6.520：TV_WideScreenHorizontal 在原版是**独立组件**（Camera 上 Circle 与 Horizontal 同帧都 en=True，
//   13.62 s 真值 0.52 / 0.5345）。PostConstants 只有一套 vig_*，所以末段按原版"每支一次 Blit"
//   拆成两趟：第一趟 Circle（写工作图），第二趟 Horizontal（kind=1，写 backbuffer）。
bool  vigh_on = false;
float vigh_size = 0.55f;
float vigh_smooth = 0.01f;
// 6.452：Vision_Tunnel（_Value .60 / _Value2 .40 / _Value3=Intensity 1）
bool  tun_on = false;
float tun_val = 0.60f;
float tun_val2 = 0.40f;
float tun_int = 1.00f;
// 6.430：Colors_NewPosterize（_Value=Gamma 1.0 / _Value2=Colors 11 / _Value3=Green_Mod 1）
bool  np_on = false;
float np_gamma = 1.0f;
float np_colors = 11.0f;
float np_green = 1.0f;
    // 6.402：CameraFilterPack_Color_Noise（_Noise，可负；.ctor 缺省 0.235）
    bool  cnoise_on = false;
    float cnoise_val = 0.235f;
    // 6.403：CameraFilterPack_Blur_Dithering2x2（_Level / _Distance，Distance 是像素）
    bool  cdith_on = false;
    float cdith_lx = 0.0f, cdith_ly = 0.0f;
    float cdith_level = 4.0f;
    // 6.404：CameraFilterPack_Blur_Noise（同族参数 + _TimeX 噪声相位）
    bool  bnoise_on = false;
    float bnoise_lx = 0.0f, bnoise_ly = 0.0f;
    float bnoise_level = 4.0f;
    float bnoise_time = 1.0f;   // _TimeX（.ctor 1.0，按启用时长累加，>100 归 0）
    // 6.405：CameraFilterPack_TV_Artefact（Fade 是最终 lerp 系数；另三参各占一个槽）
    bool  tar_on = false;
    float tar_fade = 1.0f, tar_color = 1.0f, tar_para = 1.0f, tar_noise = 1.0f;
    float tar_time = 1.0f;      // _TimeX（.ctor 1.0，按启用时长累加，>100 归 0）
    // 6.406：CameraFilterPack_TV_Chromatical（Fade 是 lerp 系数，Intensity 是偏移强度，Speed 乘 TimeX）
    bool  ctv_on = false;
    float ctv_fade = 1.0f, ctv_inten = 1.0f, ctv_speed = 1.0f;
    float ctv_time = 0.0f;      // _TimeX：初值 0（IL 无 .ctor 赋值），每帧 += dt*2，>100 归 0
    // 6.407：CameraFilterPack_TV_Distorted（Distortion 幅度、RGB 三分量间距）
    bool  tvd_on = false;
    float tvd_dist = 1.0f, tvd_rgb = 0.002f;
    float tvd_time = 1.0f;      // _TimeX：初值 1（.ctor），每帧 += dt，>100 归 0，每段重建
    // 6.413：CameraFilterPack_TV_Noise（Fade % → /100）；前缀 tvq_ 避开 Noise_TV_3 的 tvn_
    bool  tvq_on = false;
    float tvq_fade = 0.01f;
    float tvq_time = 1.0f;
    // 6.412：CameraFilterPack_Distortion_Dream2（Distortion % → /100；Speed 原值）
    bool  dd2_on = false;
    float dd2_dist = 1.0f;
    float dd2_speed = 5.0f;
    float dd2_time = 1.0f;
    // 6.411：CameraFilterPack_Distortion_Flag（Distortion % → /100；TimeX 同 1+本段秒）
    bool  dfg_on = false;
    float dfg_dist = 1.0f;
    float dfg_time = 1.0f;
    // 6.410：CameraFilterPack_TV_VHS（Cryptage 64 / Parasite 32 / Calibrage 0 / WhiteParasite 1；全部 % → /100）
    //   注意：Real_VHS（6.372）已占用 vhs_* 前缀，这里统一用 tvh_*
    bool  tvh_on = false;
    float tvh_cryp = 64.0f, tvh_para = 32.0f, tvh_cali = 0.0f, tvh_white = 1.0f;
    float tvh_time = 1.0f;
    // 6.409：CameraFilterPack_Distortion_Dream（Distortion，% → /100；TimeX 初值 1、每帧 += dt、>100 归 0）
    bool  dd_on = false;
    float dd_dist = 1.0f;
    float dd_time = 1.0f;
    // 6.408：CameraFilterPack_FX_Glitch2（单参数 Glitch）
    bool  gl2_on = false;
    float gl2_amt = 1.0f;
    // CameraFilterPack_Noise_TV_3（电视雪花，noise_tv3_p1.asm / il_all.txt L18755）
    // 已 /100：fade=1 等价原画面（无雪），fade=0 全雪花；add 是叠加主画面的系数
    bool tvnoise_on = false;
    float tvnoise_fade = 1.0f;
    float tvnoise_add = 0.0f;
    float tvnoise_dist = 0.0f;
    // 原版 _TimeX 是组件自己的累计时间（OnRenderImage 里 TimeX += deltaTime，>100 归零），
    // 不是全局 t。这里取"最近一次启用该滤镜的事件时刻"当起点。
    float tvnoise_time = 0.0f;
    float tvnoise_tex_sel = 0.0f;   // 6.752：0 = Noise_TV_3 贴图，1 = Noise_TV_2 贴图（纯 CPU 状态）
    // CameraFilterPack_Glow_Glow_Color / Glow_Glow（HORB0038）
    // 原样保存 filterProperties 的值：amount 是像素，thr/prec/int 是百分比（用时 /100）
    bool glow_color_on = false;
    float glow_color_amount = 0.0f;
    float glow_color_thr = 0.0f;
    float glow_color_prec = 0.0f;
    float glow_color_int = 0.0f;
    float glow_color_rgb[3] = {1.0f, 1.0f, 1.0f};
    bool glow_on = false;
    float glow_amount = 0.0f;
    float glow_thr = 0.0f;
    float glow_prec = 0.0f;
    float glow_int = 0.0f;
    float screen_tile_x = 1.0f;
    float screen_tile_y = 1.0f;
    bool hall_of_mirrors = false;
    // ---- 2.9 新事件状态（HORB0023）----
    float scroll_x = 0.0f;      // 屏幕空间 UV 滚动偏移（1.0 = 一屏）
    float scroll_y = 0.0f;
    // HORB0077：SetPlanetRotation 的旧"角度覆盖"通道已删除（语义本就是位移缓动，
    // 现由 Tile::planet_ease* 在 eval_autoplay 内消费）。保留字段仅供调试输出。
    float planet_rot_deg = 0.0f;
    float cam_dx = 0.0f, cam_dy = 0.0f;   // tag 触发的 MoveCamera 位移（世界单位）
    float extra_flash[4] = {0.0f, 0.0f, 0.0f, 0.0f};   // Checkpoint 闪白
    bool hide_judgment = false;
    float radial_blur = 0.0f;
    float radial_mov_x = 0.5f;
    float radial_mov_y = 0.5f;
    // CameraFilterPack_Blur_BlurHole（CameraFilterPack_BlurHole_1.asm）
    bool bh_on = false;
    float bh_size = 10.0f;
    float bh_radius = 0.25f;
    float bh_spot = 1.0f;
    float bh_cx = 0.5f;
    float bh_cy = 0.5f;
    float bh_alpha = 1.0f;
    bool default_bg_visible = false;   // TutorialBackground 可见性（scnGame / ffxCustomBackgroundPlus）
    float bh_alpha_in = 0.0f;
    int32_t bh_fast = 8;
    // CameraFilterPack_TV_Old_Movie_2（CameraFilterPack_TV_Old_Movie_2_1.asm）
    bool om2_on = false;
    float om2_fps = 15.0f;
    float om2_contrast = 1.0f;
    float om2_burn = 0.0f;
    float om2_scenecut = 1.0f;
    float om2_fade = 0.0f;
    float om2_time = 1.0f;
    int64_t om2_t0_ns = 0;
    // CameraFilterPack_Blur_Radial（blur_radial_1.asm，16-tap）
    float radial16_blur = 0.0f;
    float radial16_mov_x = 0.5f;
    float radial16_mov_y = 0.5f;
    // CameraFilterPack_Gradients_Therma / NeonGradient（therma_1.asm / neon_1.asm）
    bool gtherma_on = false;
    float gtherma_switch = 1.0f;
    float gtherma_fade = 0.0f;
    bool gneon_on = false;
    float gneon_switch = 1.0f;
    float gneon_fade = 0.0f;
    // 6.414：Gradients 族其余 6 支，共用一组字段 + g2_kind 区分（1=Ansi 2=Desert 3=Fire 4=Hue 5=Stripe 6=Tech）
    bool g2_on = false;
    float g2_switch = 1.0f;
    float g2_fade = 0.0f;
    int g2_kind = 0;

    // FallingPetals（SetFilter "Petals" / "PetalsInstant"）
    bool  petals_on = false;
    float petals_t0 = 0.0f;
    float petals_start_time = 6.0f;

    // 批量通用滤镜状态（FilterType::GenFirst..Count-1 共用）
    static constexpr size_t kGenFilterCap = 128;
    struct GenFilterSlot {
        bool on = false;
        uint16_t tex_id = 0;
        float time_x = 0.0f;
        float p[16] = {};
        uint32_t col[2] = {0xFFFFFFFFu, 0xFFFFFFFFu};
    };
    GenFilterSlot gen[kGenFilterCap]{};
};

struct VfxState : VfxPostScalars {
    struct OneShot {
        uint8_t kind = 0;
        int64_t t0 = 0, t1 = 0;
        float f[6] = {0, 0, 0, 0, 0, 0};
        uint32_t color = 0xFFFFFFFF;
        uint8_t i[6] = {0, 0, 0, 0, 0, 0};
        int32_t a = 0, b = 0;
        int32_t gap_length = 0;
        EaseType ease = EaseType::Linear;
        float t = 0.0f;
    };
    std::vector<OneShot> one_shots;
    std::vector<CameraEvent> pending_cam_triggers;
    bool has_dyn_fps = false;
    bool dyn_fps_en = false;
    double dyn_fps_val = 0.0;
    uint32_t dyn_fps_gen = 0;
    int64_t shake_last_t0_ns = LLONG_MIN;
    size_t cond_cursor = 0;
    int64_t cond_base_ns = 0;
    std::vector<TextItem> text_items;
    std::vector<ParticleItem> particles;
    std::vector<ObjFloorDraw> obj_floors;   // AddObject-Floor 副本砖（每帧重建）
    std::vector<ObjPlanetDraw> obj_planets; // AddObject-Planet 副本（每帧重建）
    std::vector<ObjBubbleDraw> obj_bubbles; // AddObject-PlayerBubble 副本（合作模式显示）
    struct SettledTileMove {
        double dx = 0.0, dy = 0.0, drot_deg = 0.0;
        float scale = 1.0f, scale_y = 1.0f, opacity = 1.0f;
        uint8_t has_scale = 0, has_scale_y = 0, has_opacity = 0;
        uint8_t has_move = 0;   // 至少有一条 MoveTrack 落过这块砖（已结算 ⇒ 位置已到绝对目标）
    };
    std::vector<SettledTileMove> settled_tile_moves;
    size_t settled_move_track_idx = 0;
    double settled_move_max_pad = 0.0;
    int32_t settled_move_min_floor = INT32_MAX;
    int32_t settled_move_max_floor = INT32_MIN;
    bool has_settled_tile_moves = false;
    std::vector<TileMoveActive> active_moves;
    std::vector<TileRecolorActive> active_recolors;
    int32_t move_min_floor = 0, move_max_floor = -1;
    int32_t recolor_min_floor = 0, recolor_max_floor = -1;
    std::vector<DecoRenderItem> bg_decos;
    std::vector<DecoRenderItem> fg_decos;
    std::vector<DecoRenderItem> mask_decos;
    // true = v15+ SpriteAlphaMask 路径（tagged mask target + consumer tag 精确 token 匹配，
    // 忽略 depth 范围，且被遮罩消费者 tile 固定为 1）；false = 旧版 SpriteMask 路径
    // （mask target 不参与筛选，只按 useMaskingDepth 的 [front, back] 深度范围裁剪）。
    uint8_t mask_modern = 0;

    struct DecoWork {
        int32_t floor = 0;
        int32_t image_id = -1;
        uint32_t orig_idx = 0;
        std::string_view tag;
        uint8_t rel_to = 0;
        uint8_t visible = 1;
        uint8_t blend_mode = 0;
        uint8_t lock_rot = 0;
        uint8_t lock_scale = 0;
        uint8_t stick_to_floor = 0;
        uint8_t masking_type = 0;
        uint8_t use_mask_depth = 0;
        int32_t mask_front_depth = -1;
        int32_t mask_back_depth = -1;
        std::string_view mask_target_tag;
        float scale_mul = 1.0f;
        uint8_t sync_floor_depth = 0;
        float pos_x = 0.0f, pos_y = 0.0f;
        float pivot_x = 0.0f, pivot_y = 0.0f;
        float crop_pivot_x = 0.0f, crop_pivot_y = 0.0f;
        float orig_w = 0.0f, orig_h = 0.0f;
        float rot_deg = 0.0f;
        float scale_x = 100.0f, scale_y = 100.0f;
        float tile_x = 1.0f, tile_y = 1.0f;
        float opacity = 100.0f;
        float parallax_x = 0.0f, parallax_y = 0.0f;
        float parallax_ox = 0.0f, parallax_oy = 0.0f;
        uint32_t color = 0xFFFFFFFF;
        int32_t depth = 0;
        uint8_t kind = 0;
        uint8_t text_align = 0;
        uint8_t font_id = 0;
        uint8_t image_smoothing = 1;
        const std::string* text_ptr = nullptr;
        float font_size = 40.0f;
        float p_rate = 10.0f;
        float p_life = 1.0f;
        float p_size = 10.0f;
        float p_size_end = 0.0f;
        float p_vx = 0.0f, p_vy = 0.0f;
        float p_vx2 = 0.0f, p_vy2 = 0.0f;
        float p_gravity = 0.0f;
        float p_spread = 1.0f;
        uint8_t p_shape = 0;
        uint8_t p_auto = 0;
        uint8_t p_arc_mode = 0;
        float p_start = 0.0f;
    };

    // Cached tag-to-decoration index table (built once per chart)
    const Chart* cached_chart = nullptr;
    std::vector<std::vector<uint32_t>> move_targets;
    std::vector<std::vector<uint32_t>> deco_move_events;
    std::vector<std::vector<uint32_t>> set_text_targets;
    std::vector<std::vector<uint32_t>> set_obj_targets;   // SetObject：事件 → 命中对象装饰
    // ---- 6.738：状态型事件的 tag 手动重放（SetText / SetDefaultText / SetObject）----
    //   原版这三种事件都继承 ffxPlusBase，可以被 SetConditionalEvents 判定槽 / SetInputEvent 的
    //   eventTag 直接重放（`runManually` 路径）。它们改写的是**持久状态**而不是一次性特效，
    //   所以不能走 one_shots；这里存"源事件下标 + 触发时刻"，每帧在时间轴求值之后重铺一遍。
    struct ManualTextRef { uint32_t di = 0; const std::string* text = nullptr; int64_t t0_ns = 0; };
    struct ManualHudRef { int32_t src = -1; int64_t t0_ns = 0; };
    struct ManualObjRef { int32_t src = -1; int64_t t0_ns = 0; };
    struct ManualMoveDecoRef { int32_t src = -1; int64_t t0_ns = 0; };
    std::vector<ManualTextRef> manual_text;   // 6.758: 带触发时刻，按时间归并
    std::vector<int64_t> manual_cp_flashes;   // 6.758: TFX_CHECKPOINT 手动触发白闪时刻
    std::vector<ManualHudRef> manual_hud;     // 常驻关卡名，最多一条（后到覆盖）
    std::vector<ManualObjRef> manual_objs;    // 可叠加多条（不同 tag）
    std::vector<ManualMoveDecoRef> manual_move_decos;
    // SetInputEvent 的 tag 重放：装上一条闸门（state/target + tag），t0 决定它压过时间轴上的旧闸门
    struct ManualInputRef { int32_t src = -1; int64_t t0_ns = 0; };
    std::vector<ManualInputRef> manual_inputs;
    // ---- 6.739：SetParticle / EmitParticle 的 tag 重放 ----
    //   这两类事件读谱时就把补间烘进了 Decoration::p_twens / p_modes / p_bursts，chart 里另存了
    //   逐事件副本（Chart::particle_set_events / particle_emit_events）。手动触发时把副本的 t0
    //   整体平移到触发时刻，粒子求值块再把「烘焙表 ∪ 本表」按 t0 合并成一份视图求值 —— 烘焙数据
    //   本身一个字节都不改，所以冻帧基线不受影响。
    struct ManualPtwRef {
        uint32_t di = 0;                      // 目标粒子装饰
        std::vector<ParticleTween> twens;     // 已平移到触发时刻的补间
        std::vector<ParticleMode> modes;      // 触发时刻的 Start/Stop/Clear（无 targetMode 时为空）
        std::vector<Decoration::ParticleShapeEv> shapes;
        std::vector<Decoration::ParticleShapeEv> arcmodes;
        std::vector<Decoration::ParticleShapeEv> lockrots;
        std::vector<Decoration::ParticleShapeEv> lockscales;
        std::vector<Decoration::ParticleColEv> cols;
        std::vector<Decoration::ParticleColOverEv> colovers;
    };
    std::vector<ManualPtwRef> manual_ptwens;  // 每个装饰只留最后一次覆盖（原版同名 tween 后到 Kill 前者）
    struct ManualPBurstRef { uint32_t di = 0; double t = 0.0; int32_t count = 0; };
    std::vector<ManualPBurstRef> manual_pbursts;   // 可叠加（原版每次重放都 Emit 一次）
    // ---- 6.739：PlaySound 的 tag 重放 ----
    //   音频层不在 vfx 里，所以这里只记"要播哪条源事件"（src = 已排序 play_sound_events 下标），
    //   由 main 每帧抽干交给 AudioEngine::trigger_play_sound（见 renderer::collect_manual_sounds）。
    struct ManualSoundRef { int32_t src = -1; int64_t t0_ns = 0; };
    std::vector<ManualSoundRef> manual_sounds;
    size_t settled_sound_idx = 0;
    struct ManualBgRef { int32_t src = -1; int64_t t0_ns = 0; };
    std::vector<ManualBgRef> manual_bgs;
    struct ManualRecolorRef { int32_t src = -1; int64_t t0_ns = 0; };
    std::vector<ManualRecolorRef> manual_recolors;
    struct ManualFilterRef { int32_t src = -1; int64_t t0_ns = 0; };
    std::vector<ManualFilterRef> manual_filters;
    // SetObject 改写后的对象装饰运行态（每帧从谱面初值重算再套事件；台账 6.494）
    struct ObjState {
        uint32_t color = 0xFFFFFFFFu;   // planet: planetColor / floor: specialColor1
        uint32_t tail = 0xFFFFFFFFu;    // planet: planetTailColor（我方不画尾迹）
        uint32_t color2 = 0xFFFFFFFFu;  // floor: specialColor2
        uint32_t glow = 0xFFFFFFFFu;    // floor: topGlow 色
        float angle = 0.0f;             // floor: trackAngle（-angle..+angle）
        float opacity = 100.0f;         // floor: 0..100（源值已 ×100）
        float anim = 1.0f;              // floor: trackColorAnimDuration
        float icon_angle = 0.0f;
        uint8_t color_type = 0, style = 0, glow_on = 0;
        uint8_t icon = 0, icon_flip = 0, icon_outline = 0, red_swirl = 0, gray_ss = 0;
        uint8_t sync_floor_depth = 0;
    };
    std::vector<ObjState> obj_states;
    std::vector<ObjState> base_obj_states;
    std::vector<ObjState> settled_obj_states;
    size_t settled_obj_idx = 0;
    size_t settled_text_idx = 0;
    size_t settled_shake_idx = 0;
    int64_t prev_eval_t_ns = INT64_MIN;
    // SetDefaultText（台账 6.495）：原版改的是 scrController.txtLevelName（Unity UI Text）的
    //   颜色 / Shadow.effectColor / anchoredPosition 偏移 / 文本，全部持久化不回落；
    //   文本为空时本引擎不画标题（探针播放取证：原版编辑器播放里也不画）。
    struct HudTitle {
        std::string text;
        uint32_t color = 0xFFFFFFFFu;    // ABGR
        uint32_t shadow = 0x00000000u;   // ABGR（本引擎文本渲染暂无阴影层，仅保存状态）
        float off_x = 0.0f;              // 画布像素，右为正（anchoredPosition 增量）
        float off_y = 0.0f;              // 画布像素，上为正
    };
    HudTitle hud_title;
    // S4-8：scrController.customTxtCongrats / customTxtPurePerfect。初值取 miscSettings 的
    //   congratsText/perfectText；SetDefaultText 运行期改写（每帧从初始值重算，见 eval_vfx）。
    std::string custom_congrats_text;
    std::string custom_perfect_text;
    std::vector<DecoWork> base_work_decos;
    std::vector<DecoWork> settled_work_decos;
    size_t settled_move_idx = 0;
    std::vector<DecoWork> work_decos;
    std::vector<uint32_t> dirty_decos;
    std::vector<uint8_t> dirty_deco_mark;
    std::vector<uint32_t> sorted_deco_order;
    // tag 可见性快速索引——每个 tag 一组被 MoveDecorations 按可见性开关的装饰
    //   （未被任何可见性事件命中的装饰，其 visible 就是谱面初值，不归入）。
    //   每帧 eval_vfx 只遍历"当前时间戳可见性事件落在其上"的 tag 组，而不是 250 条全量。
    struct TagVisGroup {
        std::string tag;
        std::vector<uint32_t> deco_idx;   // 有序去重后的 work_decos 下标
        int64_t last_event_t_ns = INT64_MIN; // 该组最近一次可见性事件时间戳（粗筛用）
    };
    std::vector<TagVisGroup> tag_vis_groups;
    // 未被任何可见性事件管理、谱面初值就是 false 的装饰下标集合（fast-path 直接跳过）
    std::vector<uint32_t> deco_init_hidden;
    bool settled_depth_dirty = false;
    std::vector<DecoRenderItem> sort_deco_tmp;
    std::vector<ParticleItem> sort_part_tmp;
    std::vector<uint64_t> sort_keys_tmp;
    float volume_tracker = 1.0f;
    double wall_time_sec = -1.0;  // 6.729：<0 表示离线确定性模式（回落 t_ns）
    struct HitboxState {
        uint8_t hit_once = 0;
        uint32_t last_hit_frame = 0;
        double last_trigger_s = -1e9;
    };
    std::vector<HitboxState> hitbox_states;
    uint32_t hitbox_frame = 0;
    bool hitbox_killed = false;
    // 6.740：检查点序号推进。原版 ffxCheckpoint.StartEffect 是 `num = seqID + tileOffset`，只有 num 比
    //   GCS.checkpointNum 大才生效（ffxCheckpoint.cs:28-29）。时间轴与 tag 重放共用一个"待推进"槽，
    //   main 每帧抽干后调 Flow::set_checkpoint（同时同步 AudioEngine 的 checkpoint）。
    int32_t checkpoint_advance = -1;
    // 6.737：KillPlayer（只有被 tag 触发时才置位，原版没有"到点必杀"，见 chart.h KillEv 注释）。
    //   渲染层每帧消费后清掉，真正的失败由 Flow 决定（autoplay / noFail / 已 Fail 都不杀）。
    bool kill_player = false;
    // 6.737：SetConditionalEvents 的"粘住的那块砖"。下标进 chart.cond_events；-1 = 还没踩到任何一条。
    int32_t cond_floor_active = -1;
    // lossTag / onCheckpointTag 每段只触发一次（原版是 HashSet<ffxPlusBase> 集合，同一事件不会重复入列）
    uint8_t cond_loss_done = 0;
    uint8_t cond_cp_done = 0;
    // 6.745：StartEffectWithOffset 延迟队列 —— tag/判定槽/hitbox 触发的效果若带角度偏移（delay_ns>0），
    //   先压这里，到 t0_ns 由 drain_delayed 走同一条即时派发路径（ffxPlusBase.cs:105-114）。
    struct DelayedTrig { int64_t t0_ns = 0; TaggedAction action; };
    std::vector<DelayedTrig> delayed;
    size_t cond_auto_tile = 0;
    int32_t cond_oncp_floor = -1;
    std::string cond_oncp_tag;
    std::vector<uint8_t> cond_oncp_fired;
};

// half_w / half_h = 相机可视半宽/半高（世界格）。relativeTo:Camera / CameraAspect 的装饰
// 按原版 scrParallax.cs:84-89 走 ScreenToWorldPoint，需要用可视范围换算成世界坐标。
void eval_vfx(const Chart& chart, int64_t t_ns, size_t vis_start, size_t vis_end,
              double cam_x, double cam_y, double half_w, double half_h, VfxState& out,
              double red_x = 0.0, double red_y = 0.0, double blue_x = 0.0, double blue_y = 0.0,
              const std::vector<std::pair<uint32_t, uint32_t>>* img_dims = nullptr,
              double cam_rot_deg = 0.0, double wall_time_sec = -1.0,
              double green_x = 0.0, double green_y = 0.0);
void eval_bg_filters(const Chart& chart, int64_t t_ns, VfxState& out,
                     const std::vector<VfxState::ManualFilterRef>* manual = nullptr);
bool has_active_filters(const VfxState& v);
void eval_deco_filters(const Chart& chart, int64_t t_ns, VfxState& vfx,
                       std::vector<VfxState>& out_states);
// 2.9：把一个 tag 对应的动作立刻派发成一次性效果（SetConditionalEvents / SetInputEvent 用）
void trigger_tag(const Chart& chart, const std::string& tag, int64_t t_ns, VfxState& st);
// 一条事件里的 tag 串（空格分隔的多个 tag）→ 逐个 trigger_tag
void trigger_tags(const Chart& chart, const std::string& multi, int64_t t_ns, VfxState& st);
// 6.745：同上但**不走** StartEffectWithOffset 延迟 —— lossTag 在原版是 lossEffect.StartEffect() 直呼
//   （scrController.cs:645-648）；onCheckpointTag 复活在原版是回时间轴（见台账 6.745 债务栏，这里仍按即时近似）。
void trigger_tags_now(const Chart& chart, const std::string& multi, int64_t t_ns, VfxState& st);
// 6.745：SetInputEvent 按键派发 —— 只触发该闸门 PrepVfx 时捕获的**同砖**效果，targetEventTag 整串比对
//   （ffxSetInputEventPlus.cs:26-39 + scrPlayer.cs:685-688；见 trigger_input_event 注释）。
void trigger_input_event(const Chart& chart, int32_t input_idx, int64_t t_ns, VfxState& st);
void trigger_hitbox_tags(const Chart& chart, const std::vector<std::string>& hb_tags, int64_t t_ns, VfxState& st);
// 6.745：到点的延迟触发（eval_vfx 每帧开头调用；reset_runtime_fx 清空队列）
void drain_delayed(const Chart& chart, int64_t t_ns, VfxState& st);
// 每帧推进 SetConditionalEvents 的**自动播放**通道（自动播放恒 Perfect；玩家模式走 cond_slot_tag）
void dispatch_cond_events(const Chart& chart, int64_t t_ns, VfxState& st, bool autoplay = true);
int32_t cond_active_floor(const Chart& chart, const VfxState& st);
void trigger_cond_tag(const Chart& chart, int32_t cond_floor, const std::string& exact_tag,
                      int64_t t_ns, VfxState& st, bool with_offset = true);
void sync_cond_on_checkpoint(const Chart& chart, int32_t cp_floor, VfxState& st);
void dispatch_oncp_events(const Chart& chart, int64_t t_ns, VfxState& st);
// 6.737：一次玩家判定 → 返回当前生效 SetConditionalEvents 的对应判定槽 tag 串（空 ⇒ 不动）。
//   顺带维护"粘住的 conditionalFloor"（scrPlanet.cs:904-906 / :1417-1426）：
//   落在带 SetConditionalEvents 的砖上就换成那条，落别的砖沿用上一条。
//   margin = ho::judge 的 0..8（0 TooEarly … 4 XPerfect … 8 TooLate）
const std::string* cond_slot_tag(const Chart& chart, int32_t floor, int margin, VfxState& st);
// 6.737：死亡 → 当前生效条件事件的 lossTag（scrFloor.lossEffects）；同一段死亡只取一次
const std::string* cond_loss_tag(const Chart& chart, VfxState& st);
// 6.737：过存档点 → onCheckpointTag
const std::string* cond_checkpoint_tag(const Chart& chart, VfxState& st);
// 进度条/玩家历史回退时清掉一次性状态
void reset_runtime_fx(VfxState& st);
// 6.731：装饰物 HitboxDetectTarget.Planet 碰撞检测（返回 true = Kill 命中且非自动播放）
bool eval_planet_hitboxes(const Chart& chart, int64_t t_ns, double wall_s, bool autoplay,
                          double cam_x, double cam_y, double half_w, double half_h,
                          const double px[3], const double py[3], uint8_t active_mask, uint8_t p0_id,
                          const std::vector<std::pair<uint32_t, uint32_t>>* img_dims, VfxState& st);

struct TileMoveEval {
    double dx = 0.0;
    double dy = 0.0;
    double drot_deg = 0.0;
    float scale = 1.0f;
    float opacity = 1.0f;
    float scale_y = 1.0f;
};
TileMoveEval eval_tile_move_at(const Chart& chart, int32_t floor, int64_t t_ns,
                               float init_scale = 1.0f, float init_opacity = 1.0f);
TileMoveEval eval_tile_move_vfx(const VfxState& vfx, int32_t floor,
                                float init_scale = 1.0f, float init_opacity = 1.0f);

void apply_tile_vfx(const VfxState& vfx, int32_t floor, double& x, double& y,
                    float& scale, float& opacity, uint32_t& color, uint8_t& style,
                    float* glow_gain_io = nullptr, bool* recolored_out = nullptr,
                    float* rot_deg_io = nullptr, uint32_t* color_seg_io = nullptr,
                    int64_t dbg_now_ns = 0,   // 仅 HYPERORBIT_TILEPOS 打印用：本帧时刻
                    // 6.554：本砖的 MoveTrack 接管权重 —— 原版 MoveTrack 起跑时对同一 transform
                    //   的 position/rotation 挂新 tween 并 Kill(complete:true)（ffxMoveFloorPlus.cs:98-148），
                    //   先前那些 AnimateTrack 位移（Scatter/Assemble）就此作废、只作为新 tween 的起点被吃掉。
                    //   输出 w = 1 - (最晚一条已起跑 MoveTrack 的进度)；没有 MoveTrack 落过这块砖则不写。
                    float* move_own_w_out = nullptr,
                    float* scale_y_io = nullptr,
                    // 6.699：本砖此刻生效的 trackTexture（RecolorTrack 事件带下来的）
                    int32_t* tex_index_io = nullptr,
                    float* tex_scale_io = nullptr);

// 6.693：`HYPERORBIT_TILEPOS=lo,hi` 逐砖诊断区间（含端点）。环境变量只读一次（同 6.688 的理由）。
//   以前这个区间只在"无 MoveTrack/RecolorTrack 事件"的早退分支里判，真实谱里几乎每块砖都带
//   事件 ⇒ 对拍取不到数；现在改由发射点调用，事件砖与干净砖一律覆盖。
bool tile_diag_pos_hit(int32_t floor);
