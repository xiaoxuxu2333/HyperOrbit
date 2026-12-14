#pragma once

#include <cstdint>
#include <vector>
#include "chart.h"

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
};

struct DecoRenderItem {
    int32_t image_id = -1;
    int32_t depth = 0;
    uint8_t rel_to = 0;     // 0=Tile, 1=Camera, 2=Global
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
    float tile_x = 1.0f, tile_y = 1.0f;
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
    int32_t seq = 0; // 收集顺序（= 谱面 decorations 下标顺序），用于同 depth 内的稳定叠放
    std::string_view tag; // 谱面 tag 原文（调试对拍用；指向 chart 内存，生命周期够）
};

struct TextItem {
    float x = 0.0f, y = 0.0f;
    float size_px = 32.0f;
    float rot_deg = 0.0f;
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
    uint8_t align = 0;
    int depth = 0;
    std::string text;
};

struct ParticleItem {
    float x = 0.0f, y = 0.0f;
    float size = 8.0f;
    float r = 1.0f, g = 1.0f, b = 1.0f, a = 1.0f;
    int32_t image_id = -1;   // 粒子贴图（decorationImage）；<0 表示原版默认白点
};

struct VfxState {    float bg_color[4] = {0.0f, 0.0f, 0.0f, 1.0f};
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
    float arcade_time = 0.0f;   // 组件自己的 _TimeX（从最近一次开启起累加）
    int64_t arcade_t0_ns = 0;   // 开启时刻（算 _TimeX 用）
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
    bool mars_on = false;
    float mars_fade = 0.0f;
    float mars_dist = 1.0f;
    bool bcs_on = false;
    float bcs_bright = 1.0f;
    float bcs_sat = 1.0f;
    float bcs_cont = 1.0f;
    // CameraFilterPack_Noise_TV_3（电视雪花，noise_tv3_p1.asm / il_all.txt L18755）
    // 已 /100：fade=1 等价原画面（无雪），fade=0 全雪花；add 是叠加主画面的系数
    bool tvnoise_on = false;
    float tvnoise_fade = 1.0f;
    float tvnoise_add = 0.0f;
    float tvnoise_dist = 0.0f;
    // 原版 _TimeX 是组件自己的累计时间（OnRenderImage 里 TimeX += deltaTime，>100 归零），
    // 不是全局 t。这里取"最近一次启用该滤镜的事件时刻"当起点。
    float tvnoise_time = 0.0f;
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
    float planet_rot_deg = 0.0f;   // SetPlanetRotation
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

    struct OneShot {
        uint8_t kind = 0;
        int64_t t0 = 0, t1 = 0;
        float f[6] = {0, 0, 0, 0, 0, 0};
        uint32_t color = 0xFFFFFFFF;
        uint8_t i[6] = {0, 0, 0, 0, 0, 0};
        int32_t a = 0, b = 0;
        EaseType ease = EaseType::Linear;
        float t = 0.0f;
    };
    std::vector<OneShot> one_shots;
    size_t cond_cursor = 0;
    int64_t cond_base_ns = 0;
    std::vector<TextItem> text_items;
    std::vector<ParticleItem> particles;
    std::vector<TileMoveActive> active_moves;
    std::vector<TileRecolorActive> active_recolors;
    int32_t move_min_floor = 0, move_max_floor = -1;
    int32_t recolor_min_floor = 0, recolor_max_floor = -1;
    std::vector<DecoRenderItem> bg_decos;
    std::vector<DecoRenderItem> fg_decos;
    std::vector<DecoRenderItem> mask_decos;

    struct DecoWork {
        int32_t floor = 0;
        int32_t image_id = -1;
        std::string_view tag;
        uint8_t rel_to = 0;
        uint8_t visible = 1;
        uint8_t blend_mode = 0;
        uint8_t lock_rot = 0;
        uint8_t lock_scale = 0;
        uint8_t masking_type = 0;
        uint8_t use_mask_depth = 0;
        int32_t mask_front_depth = -1;
        int32_t mask_back_depth = -1;
        float pos_x = 0.0f, pos_y = 0.0f;
        float pivot_x = 0.0f, pivot_y = 0.0f;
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
        float p_start = 0.0f;
        float p_stop = 1.0e9f;
    };

    // Cached tag-to-decoration index table (built once per chart)
    const Chart* cached_chart = nullptr;
    std::vector<std::vector<uint32_t>> move_targets;
    std::vector<std::vector<uint32_t>> set_text_targets;
    std::vector<DecoWork> base_work_decos;
    std::vector<DecoWork> work_decos;
};

// half_w / half_h = 相机可视半宽/半高（世界格）。relativeTo:Camera / CameraAspect 的装饰
// 按原版 scrParallax.cs:84-89 走 ScreenToWorldPoint，需要用可视范围换算成世界坐标。
void eval_vfx(const Chart& chart, int64_t t_ns, size_t vis_start, size_t vis_end,
              double cam_x, double cam_y, double half_w, double half_h, VfxState& out,
              double red_x = 0.0, double red_y = 0.0, double blue_x = 0.0, double blue_y = 0.0);
// 2.9：把一个 tag 对应的动作立刻派发成一次性效果（SetConditionalEvents / SetInputEvent 用）
void trigger_tag(const Chart& chart, const std::string& tag, int64_t t_ns, VfxState& st);
// 每帧推进 SetConditionalEvents（自动播放恒 Perfect）
void dispatch_cond_events(const Chart& chart, int64_t t_ns, VfxState& st);
// 进度条/玩家历史回退时清掉一次性状态
void reset_runtime_fx(VfxState& st);
void apply_tile_vfx(const VfxState& vfx, int32_t floor, double& x, double& y,
                    float& scale, float& opacity, uint32_t& color, uint8_t& style,
                    float* glow_gain_io = nullptr, bool* recolored_out = nullptr);
