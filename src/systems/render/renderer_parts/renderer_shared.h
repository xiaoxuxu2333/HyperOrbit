// renderer_parts/renderer_shared.h — 渲染 3-TU 共享头（不含任何 shaders/gen/*.h）
#pragma once

#include "systems/render/renderer.h"
#include "systems/time/time.h"   // 6.640：拍长唯一式（beat_s / beat_ns / pitch_mul），各 .inl 都用
#include "assets.h"
#include "config.h"
#include "hud_font.h"

#include <d3dcompiler.h>
#include <wincodec.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>


// 砖块并行发射的 worker 标记（并行时跳过共享的性能计数器，避免缓存行争用）
inline thread_local bool g_par_worker = false;

inline constexpr double PI = 3.14159265358979323846;

// 6.561：wrap360 已归行星系统（systems\planet\planet.h，经 renderer.h 传递进来）

// ---- optional per-stage frame profiling: HYPERORBIT_PROF=1 ----
inline double prof_now_ms() {
    return std::chrono::duration<double, std::milli>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

// 6.677 逐趟 GPU 计时的槽位枚举在 renderer.h（GpuSeg）；本头只放累加字段与打印。
struct FrameProf {
    bool on = false;
    bool inited = false;
    double wait_ms = 0, build_ms = 0, upload_ms = 0, record_ms = 0, submit_ms = 0;
    double seg_tiles = 0, seg_bodies = 0, seg_hud = 0, seg_deco = 0;
    double seg_vfx = 0, seg_tileloop = 0, seg_icons = 0;
    double seg_reset = 0, seg_pre = 0;
    double seg_barrier = 0, seg_clears = 0;
    double seg_c2 = 0, seg_c3 = 0;
    double vfx_max = 0, build_max = 0, frame_max = 0;
    double seg_exec = 0, seg_present = 0;
    // hud 段内细分 / record 段调用数（用于定位 3.4ms / 3.2ms 花在哪）
    double h_pop = 0, h_text = 0, h_jpop = 0, h_title = 0, h_part = 0;
    double seg_scan = 0, seg_sort = 0, seg_pemit = 0;
    double pop_a = 0, pop_b = 0, pop_c = 0, pop_pack = 0;
    double last_t = 0;
    int slow[5] = {0, 0, 0, 0, 0};
    double worst_frame_ms = 0, worst_frame_t = 0, worst_frame_drawn = 0, worst_frame_alive = 0;
    double deco_tex_ms = 0, deco_tex_max = 0;
    double text_tex_ms = 0, text_tex_max = 0;
    double mask_rt_ms = 0, mask_rt_max = 0;
    long long deco_tex_cnt = 0, text_tex_cnt = 0, mask_rt_cnt = 0, grab_copy_cnt = 0;
    long long c_inst_draw = 0, c_spr_draw = 0, c_pso_set = 0;
    long long counters[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    int vfx_slow = 0, build_slow = 0;
    int frames = 0;
    // ---- 6.677 GPU 逐趟（timestamp query 回读；HYPERORBIT_PROF=1 且后端建出 query 堆才累加）----
    double gpu_scene = 0, gpu_post = 0, gpu_bloom = 0, gpu_hud = 0, gpu_total = 0;
    double gpu_total_max = 0, gpu_post_max = 0;
    long long gpu_frames = 0;
    // ---- 6.680 资源侧：显存占用 + 贴图上传字节。帧时门禁判的是"快了没"，
    //      这一行判的是"代价是多少"，贴图/RT 无声膨胀只能从这里看出来。----
    unsigned long long up_bytes = 0, up_tex = 0;   // 上窗内由 CPU 传给 GPU 的贴图字节 / 张数
    double vram_mb = 0, vram_budget_mb = 0;        // 由 sample_device_mem() 在 report 前填
    double rss_mb = 0;                             // 主机侧工作集（谱面/贴图 CPU 副本/vfx 向量）
    // ---- 6.682 顺序链趟数：post 是最大一块开销，但"几趟 × 每趟多少"从来没人量过。
    //      有了这行，post/N 才是每趟成本，优化前后能说清是"趟数少了"还是"单趟便宜了"。----
    long long seq_passes = 0;                      // 累计整屏趟数（每趟一次全屏 draw）
    long long seq_single = 0;                      // 其中"单算子迷你入口"能接的趟数
    int seq_max = 0, seq_last = 0;                 // 单帧最多几趟 / 最后一帧几趟
    double seq_ms[kGpuSeqMax] = {};                // 第 i 趟的累计 GPU 毫秒（按序号，不是按滤镜）
    long long seq_cnt[kGpuSeqMax] = {};            // 第 i 趟被计量的帧数
    int seq_ids[kGpuSeqMax] = {};                  // 最后一帧第 i 趟的链 id（report 时对名字用）

    void init() {
        if (inited) return;
        inited = true;
        const char* e = EngineConfig::get().raw("HYPERORBIT_PROF");
        on = (e != nullptr && e[0] == '1');
    }

    void report() {
        if (!on || frames <= 0) return;
        const double n = static_cast<double>(frames);
        std::fprintf(stderr,
                     "[Prof] %d frames | wait %.3f  build %.3f  upload %.3f  record %.3f  submit %.3f  (ms/frame)  t=%.2f\n",
                     frames, wait_ms / n, build_ms / n, upload_ms / n, record_ms / n, submit_ms / n, last_t);
        if (gpu_frames > 0) {
            const double g = static_cast<double>(gpu_frames);
            std::fprintf(stderr,
                         "[Prof]   gpu       | scene %.3f  post %.3f (bloom %.3f)  hud %.3f  total %.3f  max total %.3f  (%lld frames, ms/frame)\n",
                         gpu_scene / g, gpu_post / g, gpu_bloom / g, gpu_hud / g, gpu_total / g,
                         gpu_total_max, gpu_frames);
        }
        std::fprintf(stderr,
                     "[Prof]   build split | tiles %.3f  bodies %.3f  hud %.3f  deco %.3f\n",
                     seg_tiles / n, seg_bodies / n, seg_hud / n, seg_deco / n);
        std::fprintf(stderr,
                     "[Prof]   tiles split | reset %.3f  barrier %.3f  clear_inst %.3f  clear_spr %.3f  ensure_sprites %.3f  math %.3f  vfx %.3f  tile_loop %.3f  icons %.3f  other %.3f\n",
                     seg_reset / n, seg_barrier / n, seg_clears / n, seg_c2 / n, seg_c3 / n, seg_pre / n, seg_vfx / n, seg_tileloop / n, seg_icons / n,
                     (seg_tiles - seg_reset - seg_pre - seg_vfx - seg_tileloop - seg_icons) / n);
        std::fprintf(stderr,
                     "[Prof]   spikes  | vfx max %.3f (>0.15ms x%d)  build max %.3f (>1ms x%d)  frame max %.3f\n",
                     vfx_max, vfx_slow, build_max, build_slow, frame_max);
        std::fprintf(stderr,
                     "[Prof]   slow      | <7ms %d  7-10 %d  10-16 %d  16-33 %d  >=33 %d   worst %.2f @t=%.2f drawn=%.0f alive=%.0f\n",
                     slow[0], slow[1], slow[2], slow[3], slow[4], worst_frame_ms, worst_frame_t,
                     worst_frame_drawn, worst_frame_alive);
        std::fprintf(stderr,
                     "[Prof]   hotspots  | decoTex %.3f (max %.2f x%lld)  textTex %.3f (max %.2f x%lld)  maskRt %.3f (max %.2f x%lld)  grabCopy %lld/f\n",
                     deco_tex_ms / n, deco_tex_max, deco_tex_cnt,
                     text_tex_ms / n, text_tex_max, text_tex_cnt,
                     mask_rt_ms / n, mask_rt_max, mask_rt_cnt,
                     grab_copy_cnt / std::max<long long>(1, frames));
        std::fprintf(stderr,
                     "[Prof]   resources | upload %.1f MB (%.1f KB/f, %llu tex)  vram %.0f / %.0f MB  rss %.0f MB\n",
                     static_cast<double>(up_bytes) / 1048576.0,
                     static_cast<double>(up_bytes) / 1024.0 / n,
                     up_tex, vram_mb, vram_budget_mb, rss_mb);
        std::fprintf(stderr,
                     "[Prof]   submit split | exec %.3f  present %.3f\n", seg_exec / n, seg_present / n);
        if (gpu_frames > 0 && seq_passes > 0) {
            const double s = static_cast<double>(seq_passes);
            const double gf = static_cast<double>(gpu_frames);
            std::fprintf(stderr,
                         "[Prof]   seq       | passes %.2f/frame (max %d, last %d)  single-eligible %.2f/frame  => per-pass %.3f ms (post/gpu)\n",
                         s / gf, seq_max, seq_last, static_cast<double>(seq_single) / gf,
                         (gpu_post / gf) / std::max(1.0, s / gf));
            for (unsigned i = 0; i < kGpuSeqMax && seq_cnt[i] > 0; ++i) {
                const double per = seq_ms[i] / static_cast<double>(seq_cnt[i]);
                std::fprintf(stderr, "[Prof]     pass%d   | id %d  %.3f ms  (x%lld)\n",
                             i, seq_ids[i], per, seq_cnt[i]);
            }
        }
        std::fprintf(stderr,
                     "[Prof]   tiles | scanned %.0f/frame  drawn %.0f/frame  blocks %.0f (skip %.0f)\n",
                     counters[0] / n, counters[1] / n, counters[2] / n, counters[3] / n);
        std::fprintf(stderr,
                     "[Prof]   inst  | hud avg %.0f  max %lld\n", counters[4] / n, counters[5]);
        std::fprintf(stderr,
                     "[Prof]   judge | popup drawn avg %.0f  max %lld  alive avg %.0f  max %lld\n",
                     counters[6] / n, counters[7], counters[8] / n, counters[9]);
        std::fprintf(stderr,
                     "[Prof]   hud split | popup %.3f  text %.3f  popupTex %.3f  title %.3f  part %.3f\n",
                     h_pop / n, h_text / n, h_jpop / n, h_title / n, h_part / n);
        std::fprintf(stderr,
                     "[Prof]   record    | instDraw %.0f/f  sprDraw %.0f/f  psoSet %.0f/f\n",
                     static_cast<double>(c_inst_draw) / n, static_cast<double>(c_spr_draw) / n,
                     static_cast<double>(c_pso_set) / n);
        std::fprintf(stderr,
                     "[Prof]   emit      | scan %.3f  sort %.3f  parallelEmit %.3f\n",
                     seg_scan / n, seg_sort / n, seg_pemit / n);
        std::fprintf(stderr,
                     "[Prof]   popup     | calcA %.3f  texB %.3f  placeC %.3f  pack %.3f\n",
                     pop_a / n, pop_b / n, pop_c / n, pop_pack / n);
        wait_ms = build_ms = upload_ms = record_ms = submit_ms = 0.0;
        seg_tiles = seg_bodies = seg_hud = seg_deco = 0.0;
        seg_vfx = seg_tileloop = seg_icons = 0.0;
        seg_reset = seg_pre = seg_barrier = seg_clears = seg_c2 = seg_c3 = 0.0;
        vfx_max = build_max = frame_max = 0.0;
        slow[0] = slow[1] = slow[2] = slow[3] = slow[4] = 0;
        worst_frame_ms = worst_frame_t = worst_frame_drawn = worst_frame_alive = 0.0;
        deco_tex_ms = deco_tex_max = text_tex_ms = text_tex_max = mask_rt_ms = mask_rt_max = 0.0;
        deco_tex_cnt = text_tex_cnt = mask_rt_cnt = grab_copy_cnt = 0;
        seg_exec = seg_present = 0.0;
        h_pop = h_text = h_jpop = h_title = h_part = 0.0;
        seg_scan = seg_sort = seg_pemit = 0.0;
        pop_a = pop_b = pop_c = pop_pack = 0.0;
        c_inst_draw = c_spr_draw = c_pso_set = 0;
        counters[0] = counters[1] = counters[2] = counters[3] = counters[4] = counters[5] = 0;
        counters[6] = counters[7] = counters[8] = counters[9] = 0;
        vfx_slow = build_slow = 0;
        frames = 0;
        gpu_scene = gpu_post = gpu_bloom = gpu_hud = gpu_total = 0.0;
        gpu_total_max = gpu_post_max = 0.0;
        gpu_frames = 0;
        up_bytes = up_tex = 0;
    }
};
inline FrameProf g_prof;

struct FrameConstants {
    float cam_x;
    float cam_y;
    float cos_r;
    float sin_r;
    float scale_x;
    float scale_y;
    float px_per_unit;
    float inv_w;
    float inv_h;
    float pad;
    // 6.504：cbuffer 打包对齐。HLSL 的 `float4` 必须落在 16 字节边界上，
    //   原先 C++ 把 shadow_rgba 放在 offset 40，HLSL 却把它读成 48..63
    //   ⇒ 着色器里的 shadow_rgba 实际读到的是 [2],[3],pad2,pad3（rgb 恒 0、a 恒 0），
    //   外侧阴影条带整段失效（实测 Standard 砖带 298 px 无裙边，原版 352）。
    //   这里显式补两个 float 空洞，让 shadow_rgba 落在 48。
    float pad_hi[2];          // 40..47 空洞
    // SRC: scrFloor.cs:1656 `material.SetColor("_ShadowColor", ...)` —— rgb + a（条带的剖面乘 a）
    float shadow_rgba[4];     // 48..63
};

// 0..255 → 0..1 的查表。和 `v/255.0f` 逐位相同（编译器按 IEEE 正确舍入算常量），
// 但省掉每块砖 8 次浮点除法（几十万块砖时这是实打实的几十个周期/砖）。
struct ByteToUnit { float v[256]; };
constexpr ByteToUnit make_byte_to_unit() {
    ByteToUnit b{};
    for (int i = 0; i < 256; ++i) b.v[i] = static_cast<float>(i) / 255.0f;
    return b;
}
inline constexpr ByteToUnit kByteToUnit = make_byte_to_unit();

inline void unpack_rgba(uint32_t abgr, float out[4]) {
    out[0] = kByteToUnit.v[(abgr >> 0) & 0xFF];
    out[1] = kByteToUnit.v[(abgr >> 8) & 0xFF];
    out[2] = kByteToUnit.v[(abgr >> 16) & 0xFF];
    out[3] = kByteToUnit.v[(abgr >> 24) & 0xFF];
}

inline constexpr uint16_t kGlyphWan[16] = {
    0x00C0, 0x0180, 0xFFFE, 0xC006, 0x6003, 0x1FF8, 0x0000, 0x0000,
    0x7FFE, 0x0660, 0x0660, 0x0660, 0x6630, 0x6630, 0x6618, 0x7C0E
};
inline constexpr uint16_t kGlyphMei[16] = {
    0x0C30, 0x0660, 0x7FFE, 0x0180, 0x0180, 0x3FFC, 0x0180, 0x0180,
    0xFFFF, 0x0180, 0x0180, 0x7FFE, 0x03C0, 0x0660, 0x1C38, 0xF00F
};

struct PostConstants {
    float time_sec;
    float inv_w;
    float inv_h;
    float bloom_int;
    float bloom_r, bloom_g, bloom_b;
    float tile_x, tile_y;
    float grayscale;
    float sepia;
    float invert;
    float contrast;
    float posterize;
    float aberration;
    float blur;
    float vhs;
    float glitch;
    float fisheye;
    float waves;
    float pixelate;
    float grain;
    float ws_flags;   // 6.179：WideScreen H(+1) / V(+2) 打包，腾一个 DWORD 给 flash_pack
    float vignette;
    float hue_rotate;
    float bloom_thresh;
    float scroll_x;
    float scroll_y;
    // CameraFilterPack_Blur_Movie（按反编译 shader 复刻）：UV 步长 / 亮度增益 / 开关
    float blur_tex_x;
    float blur_tex_y;
    float blur_step;
    float blur_gain;
    float bcs_pack;    // BrightContrastSaturation: bit30=on, [0..9]=B*100, [10..19]=S*100, [20..29]=C*100; blur_movie packed in ws_flags bits3..4
    float copy_mode;   // 1 = 只做降采样拷贝（Blur_Movie 的 1/FastFilter pass）
    float mars_pack;   // TV_PlanetMars（fade*1000 << 16 | dist*1000）；use_half 改打包到 ws_flags+4
    // CameraFilterPack_TV_Chromatical2（色差）：_Value / Fade / ZoomFade / ZoomSpeed
    float chroma_on;
    float chroma_a;
    float chroma_fade;
    float chroma_zoom;
    float chroma_speed;
    // CameraFilterPack_Noise_TV_3（电视雪花）：开关 / Fade / Fade_Additive / Fade_Distortion
    float tvn_on;
    float tvn_fade;
    float tvn_add;
    float tvn_dist;
    float tvn_time;   // 组件自己的累计时间（原版 _TimeX），不是全局 t
    // VideoBloom 亮部靶（352×198 级）：靶 texel 尺寸 + 是否可用（0 = 该帧没跑 bright-pass）
    float bloom_tex_x;
    float bloom_tex_y;
    float bloom_on;
    float show_bloom;  // 调试：1 = 直接把亮部靶放大输出（查靶内容用）
    // CameraFilterPack_Glow_Glow_Color / Glow_Glow（HORB0038）：UV 偏移 = Amount*FastFilter/屏宽
    float glow_on;
    float glow_off;
    float glow_thr;
    float glow_prec;
    float glow_int;
    float glow_r;
    float glow_g;
    float glow_b;
    float glow_moff;   // 6.401: mask 偏移（Glow_Glow=/屏高，Color=/屏宽）
    // CameraFilterPack_TV_ARCADE（arcade_1.asm）：开关 / _Distortion / _TimeX
    float arcade_on;
    float arcade_d;
    float arcade_time;
    // TV_WideScreen：Size 与 Smooth 打包成两个 float（每个轴一个）——
    // 根签名总上限 64 DWORD（63 个常量 + 1 个描述符表），不能再开新槽。
    //   ws_h = (size_h + 1) + 1000*smooth_h   （size 的 -1 哨兵用 +1 保住）
    float ws_h;
    float ws_v;
    // 6.179：HallOfMirrors 下整屏 Flash 平面不参与 camRT 累积，改在最终合成之后叠加。
    //   打包进 1 个 DWORD（根签名只剩这 1 个空位）：
    //     bit0..7 = alpha，bit8..15 = R，bit16..23 = G，bit24..31 = B（都是 0..255）
    float flash_pack;
    // CameraFilterPack_Blur_BlurHole（CameraFilterPack_BlurHole_1.asm）
    float bh_on;
    float bh_size;
    float bh_radius;
    float bh_spot;
    float bh_cx;
    float bh_cy;
    float bh_alpha;
    float bh_alpha_in;
    // CameraFilterPack_TV_Old_Movie_2（CameraFilterPack_TV_Old_Movie_2_1.asm）
    float om2_on;
    float om2_time;
    float om2_fps;
    float om2_contrast;
    float om2_burn;
    float om2_scenecut;
    float om2_fade;
    // CameraFilterPack_Blur_Radial（blur_radial_1.asm，16-tap）
    float rad16_int;
    float rad16_mx;
    float rad16_my;
    // CameraFilterPack_Gradients_Therma / NeonGradient（therma_1.asm / neon_1.asm）
    float gtherma_on;
    float gtherma_switch;
    float gtherma_fade;
    float gneon_on;
    float gneon_switch;
    float gneon_fade;
    // 6.414：Gradients 族其余 6 支（g2_kind: 1=Ansi 2=Desert 3=Fire 4=Hue 5=Stripe 6=Tech）
    float g2_on;
    float g2_switch;
    float g2_fade;
    float g2_kind;
    // 6.374：FX_EarthQuake Speed/X/Y（组件字段值，0 = 关/恒等）。
    //   反射层未传=0（非 ctor Speed=15/X=Y=0.008）；CB 已放宽到 1280 B。
    float eq_speed, eq_x, eq_y;
    // UnityStandardAssets CameraMotionBlur（filterType=Reconstruction）：
    //   mb_scale = velocityScale（0.375*intensity/100），mb_max = 8 px，mb_soft = 0.005，mb_jitter = 0.05
    //   cur/prev = 相机世界位置、rotZ、ortho 半高；速度由两帧正交投影反解（shader 内 11-tap）
    float mb_on;
    float mb_scale;
    float mb_max;
    float mb_soft;
    float mb_jitter;
    float mb_cx, mb_cy, mb_crot, mb_csize;
    float mb_px, mb_py, mb_prot, mb_psize;
    float mb_aspect;
    // 6.354：Legacy Blur 家族三支分流（真值 temp\evidence\shaders\blur_*_1.asm）
    //   blur_amt   = Blur_Blurry 的 _Amount（采样像素步长，= 2*fIntensity）
    //   blur_gauss = Blur_GaussianBlur 的 Size（像素步长，两趟 5-tap ×0.2）
    //   focus_n / focus_tmax = Blur_Focus 的采样数与位移上限（_Size 按 0.2 量化后 / _Circle=2）
    float blur_amt;
    float blur_gauss;
    float focus_n;
    float focus_tmax;
    // 6.356：Sharpen_Sharpen（sharpen_sharpen_1.asm）
    //   sharpen_amt = 组件 Value（实测恒 4.000）；sharpen_off = 组件 Value2 = fIntensity（像素偏移/@1920）
    float sharpen_on;
    float sharpen_amt;
    float sharpen_off;
    float static_on;   // 6.370：原 sharpen_pad 位 → Static(Noise_TV) 开关（CB 512 B 已满，只能回收 pad）
    // 6.356：TV_CompressionFX（tv_compressionfx_1.asm）
    //   comp_par = _Parasite = 3*fIntensity；comp_time = _TimeX = 1 + Σ(启用时长)
    float comp_on;
    float comp_par;
    float comp_time;
    float static_fade;   // 6.370：原 comp_pad 位 → Static 的 _Value（= Fade = fI）
    // 6.357：Edge_Neon（edge_neon_1.asm）：只有开关，_EdgeWeight 恒 7.500（采样步长 = 1/(100*EdgeWeight)）
    float neon_on;
    // 6.358：TV_LED（tv_led_1.asm）：_Size = RoundToInt(5*fI)、_TimeX = 1 + Σ启用时长
    float led_on;
    float led_size;
    float led_time;
    // 6.362：Blizzard（blizzard_1.asm）：_Speed/_Size/_Fade 恒 1.0；_TimeX = 1 + Σ启用时长
    float bliz_on;
    float bliz_time;
    float bliz_scale;
    float static_time;   // 6.370：原 bliz_pad 位 → Static 的 _TimeX
    // 6.364：Rain（atmosphere_rain_1.asm）。CB 只带 3 个自由度 —— 其余 6 个属性是原版 .ctor 默认值
    //   （Fade=1 / DirX=0.12 / Size=1.5 / Dist=0.05 / Storm=1 / TimeX 不进可见计算），直接写成 shader 字面量。
    float rain_on;
    float rain_intensity;   // K = 0.5·fI
    float rain_a;           // A = cb0[2].x·cb0[3].x（未定常量，台账 6.364.5）
    float vh_on;   // 6.372：原 rain_pad 位 → Real_VHS 启用位（intensity=0 仍算启用）
    // 6.378：CameraFilterPack/Colors_RgbClamp（rgbclamp_p1.asm 9 条指令）。
    //   ps CB 布局：cb0[2].x=_TimeX，_Value.._Value8 紧排 2.y→4.x ⇒ R:[2.y,2.z] G:[2.w,3.x] B:[3.y,3.z]
    //   全:[3.w,4.x]，即 _Value=Red_Start、_Value2=Red_End、_Value3=Green_Start、_Value4=Green_End、
    //   _Value5=Blue_Start、_Value6=Blue_End、_Value7=RGB_Start、_Value8=RGB_End（由组件 IL 逐个 SetFloat 印证）。
    //   9 float 使 PostConstants 越过旧 512 B 槽 ⇒ 本批把 CB 步长放宽到 1024 B（core.inl / render.inl 同步）。
    float rgbc_on;
    float rgbc_r0, rgbc_r1;
    float rgbc_g0, rgbc_g1;
    float rgbc_b0, rgbc_b1;
    float rgbc_s0, rgbc_s1;
    // 6.379：CameraFilterPack/EXTRA_Rotation（er1.asm ps_4_0）—— uv 变换，4 个自由度
    //   er_deg = -Rotation（度）、er_px/er_py = PositionX/PositionY（0..1）
    float er_on;
    float er_deg;
    float er_px, er_py;
    float er_plane;   // 1=Foreground 整幅 / 0=Background 只背景
    // 6.376：EdgeEdge 三通道 Amplifier（0..1），未传置 0
    float edge_amp_r, edge_amp_g, edge_amp_b;
    // 6.375：SuperComputer _AlphaHexa（0..1），未传置 0；末混 a=1−sc_alpha
    float sc_alpha;
    // 6.380-6.382：Dissipation(1) + FullColors(13) + ElectricGradient(3)
    float diss_on;
    float diss_val;
    float fc_on;
    float fc_rr, fc_rg, fc_rb;
    float fc_gr, fc_gg, fc_gb;
    float fc_br, fc_bg, fc_bb;
    float fc_cr, fc_cg, fc_cb;
    float eg_on;
    float eg_switch, eg_fade;
    float waves_time;   // 6.386: Waves 的 _TimeX
    // 6.393：LightWater（CameraFilterPack_Light_Water2）
    float lw_on;
    float lw_inten;     // _Value4 = Intensity = 2.4·fI
    float lwater_time;  // _TimeX（.ctor 初值 1.0，OnRenderImage 里 += deltaTime，>100 归 0）
    // 6.395：legacy 两支（Funk / EightiesTV=TV_80）—— 只有开关 + _TimeX，强度无效。
    //   顺序必须与 post.hlsl 的 PostCB 完全一致。
    float funk_on;
    float funk_time;
    float e80_on;
    float e80_time;
    // 6.398：Colors_Brightness（bright_1.asm，B<1 ⇒ src*B，B>=1 ⇒ src+(B-1)）
    float cbright_on;
    float cbright_val;
    // 6.399：Colors_BleachBypass（bleach_ps.asm，V = _Value，out = c*(1-V) + V*lerp(2cL, screen, k)）
    float cbleach_on;
    float cbleach_val;
    // 6.402：Color_Noise（colornoise_01.asm，单参数 _Noise，可负）
    float cnoise_on;
    float cnoise_val;
    // 6.403：Blur_Dithering2x2（Level 采样数 + 像素位移向量）
    float cdith_on;
    float cdith_level;
    float cdith_lx;
    float cdith_ly;
    // 6.404：Blur_Noise（同族 + _TimeX 噪声相位）
    float bnoise_on;
    float bnoise_level;
    float bnoise_lx;
    float bnoise_ly;
    float bnoise_time;
    // 6.405：TV_Artefact
    float tar_on;
    float tar_fade;
    float tar_color;
    float tar_para;
    float tar_noise;
    float tar_time;
    float ctv_on;
    float ctv_fade;
    float ctv_inten;
    float ctv_speed;
    float ctv_time;
    float tvd_on;
    float tvd_dist;
    float tvd_rgb;
    float tvd_time;
    float gl2_on;
    float gl2_amt;
    float dd_on;
    float dd_dist;
    float dd_time;
    float tvq_on;
    float tvq_fade;
    float tvq_time;
    float dd2_on;
    float dd2_dist;
    float dd2_speed;
    float dd2_time;
    float dfg_on;
    float dfg_dist;
    float dfg_time;
    float tvh_on;
    float tvh_cryp;
    float tvh_para;
    float tvh_cali;
    float tvh_white;
    float tvh_time;
    // 6.415：Edge 四支（ebl/egold/esob/esig_01.asm）
    //   edge_kind: 1=BlackLine 2=Golden 3=Sobel 4=Sigmoid；edge_fade = 最终 lerp 权重（1 = 全效果）
    //   edge_gain 只给 Sigmoid 用（分母 10-_Gain）
    float edge_fade;
    float edge_kind;
    float edge_gain;
    // 6.416：TV_Old（_TimeX = 1 + Σ启用时长）与 TV_Rgb（cell = 6*_Distortion 像素）
    float tvold_on;
    float tvold_time;
    float tvrgb_on;
    float tvrgb_dist;
float lap_fade;
    // 6.420: FX_8bits_gb
    float gb_on;
    float gb_bright;
    float gb_time;
    // 6.421: Drawing_Toon
    float toon_on;
    float toon_thr;
    float toon_dot;
    // 6.422: Drawing_Comics
    float comics_on;
    float comics_dot;
    // 6.423: Drawing_Lines
    float dlines_on;
    float dlines_s;
    float dlines_p;
    // 6.425: FX_Grid
    float fxgrid_on;
    float fxgrid_s;
    // 6.426: FX_Scan
    float fxscan_on;
    float fxscan_size;
    float fxscan_speed;
    float fxscan_time;
    // 6.427: Colors_Threshold
    // 6.431: Colors_Adjust_ColorRGB
    float cargb_on;
    float cargb_r;
    float cargb_g;
    float cargb_b;
    float cargb_br;
    // 6.433: Color_RGB
    float rgbmul_on;
    float rgbmul_r;
    float rgbmul_g;
    float rgbmul_b;
    // 6.434/6.435
    float mirror_on;
    float dc_on;
    float dc_col;
    // 6.436/6.437
    float yuv_on;
    float yuv_y;
    float yuv_u;
    float yuv_v;
    float hsv_on;
    float hsv_h;
    float hsv_s;
    float hsv_v;
    // 6.438-6.440
    float heat_on;
    float heat_dis;
    float fcp_on;
    float fcp_gamma;
    float bf_on;
    float bf_size;
    float bf_dis;
    // 6.441-6.442
    float lens_on;
    float lens_cx;
    float lens_cy;
    float lens_dis;
    float spot_on;
    float spot_r;
    // 6.443
    float tvflip_on;
    float tvflip_time;
    // 6.444
    float flush_on;
    float flush_value;
    float flush_time;
    // 6.446
    float dotc_on;
    float dotc_n;
    // 6.447
    float fly_on;
    float fly_dist;
    float fly_fade;
    float fly_value4;
    // 6.449
    float zebra_on;
    float zebra_value;
    float zebra_time;
    float thr_on;
    float thr_val;
    // 6.430: Colors_NewPosterize
    float np_on;
    float np_gamma;
    float np_colors;
    float np_green;
    // 6.450/6.451: TV_WideScreenCircle / TV_WideScreenHV
    float vig_on;
    float vig_size;
    float vig_smooth;
    float vig_kind;
    // 6.452: Vision_Tunnel
    float tun_on;
    float tun_val;
    float tun_val2;
    float tun_int;
    // 6.453 顺序链（seqpass）：SceneColAt 的取样源。
    //   0 = 现口径（gScene 合成 gSceneBg，再套 ER）；1 = gWork1 链上结果；2 = gWork2 链上结果。
    //   原版每支滤镜都是独立 Blit，输入就是上一次 Blit 的输出，这里用它把"上一支的结果"喂进 PS。
    float src_mode;
    // 批量通用滤镜（GenFirst..Count-1）：1 个对齐填充 + 5 个 float4（84 B），总计 1344 <= 1536
    float gen_align_pad;
    float gen_kind, gen_time, gen_tex, gen_pad;
    float gp0, gp1, gp2, gp3;
    float gp4, gp5, gp6, gp7;
    float gc0_r, gc0_g, gc0_b, gc0_a;
    float gc1_r, gc1_g, gc1_b, gc1_a;
    // 6.532：VideoBloom 多级合流（vb5/vb6）+ 模糊乒乓链（vb1/vb2）—— 尾部追加，禁重排
    float bloom_legacy;       // 1 = 旧单靶近似（HYPERORBIT_BLOOM_LEGACY=1）
    float bloom_blend_mode;   // 0 = Add（vb5/pass3）/ 1 = Screen（vb6/pass4）
    float bloom_lrg_w;        // 0.5*Master*LargeAmount（IL 默认 0 ⇒ D 链 dormant）
    float bloom_frac_cur;     // 当前趟分数混合权重（vb2 的 cb0[5].x）
    float bloom_spread_x, bloom_spread_y, bloom_spread_z, bloom_spread_w;   // 当前趟核尺度（UV 偏移，vb0 的 cb0[3]）
    float bloom_src_sel;      // 0 = A(t3) / 1 = 乒乓 A(t28) / 2 = 乒乓 B(t29)
    // 6.576：FiftiesTV（legacy SetFilter "FiftiesTV" → CameraFilterPack_TV_50）
    //   IL temp\evidence\il_tv50_cut1.txt：字段只有 TimeX(.ctor 1.0，每帧 += deltaTime，>100 归零)
    //   与 Fade(.ctor 1.0)，SetFilter 的 switch 里 FiftiesTV 落在 `break` ⇒ intensity 不影响任何字段。
    float f50_on;
    float f50_time;           // _TimeX（1 + Σ启用时长）
    float f50_fade;           // _Fade（恒 1.0）
    // 6.577：HexagonBlack（legacy SetFilter "HexagonBlack" → CameraFilterPackLegacy_FX_Hexagon_Black）
    //   IL temp\evidence\il_4set.txt：字段 TimeX(.ctor 1) / Value(.ctor 1)，PS 只读 _Value 与
    //   _ScreenResolution.xy；强度 = Mathf.Max(0.2, I)。
    float hb_on;
    float hb_value;           // _Value（max(0.2, intensity/100)）
    // 6.579：OilPaint（legacy SetFilter "OilPaint" → CameraFilterPackLegacy_Pixelisation_OilPaint）
    //   IL temp\evidence\il_oil.txt：字段 TimeX(.ctor 1) / Value(.ctor 1)，OnRenderImage 写
    //   _TimeX / _ScreenResolution / _Value；但 PS 只读 cb0[3].xy 与 cb0[4].x，**不读 _TimeX**。
    //   ffxSetFilterPlus.cs:178 `Value = fIntensity`（直传谱面 intensity 0..100，不 /100）。
    float oil_on;
    float oil_value;          // _Value（= intensity/100，0..1；shader 里当像素步长）
    // 6.582：SuperDot（legacy SetFilter "SuperDot" → CameraFilterPackLegacy_FX_superDot）
    //   IL temp\evidence\il_3left.txt：字段只有 TimeX(.ctor 1)；PS 只读 _ScreenResolution.xy
    //   （_TimeX / _Distortion 全被优化掉）⇒ 只有开关，没有强度、没有时间。
    float sdot_on;
    // 6.583：Weird3D（legacy SetFilter "Weird3D" → CameraFilterPackLegacy_TV_Video3D）
    //   PS 通篇无 cb0[*] 引用（全立即数）⇒ 只有开关，时间/强度/分辨率都不参与。
    float w3d_on;
    // 6.749：Legacy FX_Glitch1 的 _TimeX（动态，1 + Σ启用时长，>100 归零）
    float glitch_time;
    // 6.752：Noise_TV_2（1）与 Noise_TV_3（0）噪点贴图选择
    float tvn_tex_sel;
    // 6.760：批量通用滤镜参数槽扩容 8 → 16（NightVisionFX 等 >8 参滤镜），尾部追加
    float gp8, gp9, gp10, gp11;
    float gp12, gp13, gp14, gp15;
};

// 6.378: post CB per-slot bytes (was 512; widened to 1024 for RgbClamp's 9 floats).
// 6.431: Colors_Adjust_ColorRGB 的 5 个 float 越过 1024 B ⇒ 步长放宽到 1280 B
// 6.526: 批量通用滤镜通道再扩 84 B ⇒ 1536 B（256 B 对齐）
inline constexpr UINT POST_CB_BYTES = 1536;
static_assert(sizeof(PostConstants) <= POST_CB_BYTES, "PostConstants exceeds POST_CB_BYTES");
// 6.520：每帧 post CB 环的槽数。原来写死 8，顺序链跑 8 趟 + bloom/half/末段后
//   末段的 bind_post_cb 会撞 `slot>=8` 直接 return（[CBFAIL]），于是末段那一趟
//   用的是上一趟的 CB —— 黑边/暗角参数根本没送达 shader（wsH 从 0→1 画面零变化）。
inline constexpr UINT kPostCbSlots = 64;

struct HoldConstants {
    float cam_x, cam_y;
    float cam_cos, cam_sin;
    float scale_x, scale_y;
    float completion;
    float angle_length;
    float fill_r, fill_g, fill_b, fill_a;
    float time_sec;
    float pad0, pad1, pad2;
};

struct SpriteConstants {
    float cam_x, cam_y;
    float cam_cos, cam_sin;
    float scale_x, scale_y;
    float sp_x, sp_y;
    float half_w, half_h;
    float sp_cos, sp_sin;
    float tile_x, tile_y;
    float rel_to, premul;
    float r, g, b, a;
    float uv_off_x, uv_off_y;
};

// ---------------- 精灵实例化（批量）----------------
// 每组常量只含“整组相同”的量：相机、premul；逐精灵的量（含 tileUV/rel_to）走实例缓冲。
// PS 逐字复制 SPRITE_SHADER_SRC 的 4-tap 盒式平均，保证缩小采样逐像素一致。
struct SpriteInstCB {
    float cam_x, cam_y;
    float cam_cos, cam_sin;
    float scale_x, scale_y;
    float premul;
};

// ---- 编译期常量：原 render() 内的 constexpr，提升到文件作用域（无副作用）----
inline constexpr unsigned NT_MAX = 8;

struct D3D12Renderer::FrameCtx {
    // ---- 跨 Pass 状态（原 render() 局部变量）----
    bool prof;   // 旧 render.inl:6
    double t_begin;   // 旧 render.inl:7
    UINT frame_idx;   // 旧 render.inl:51
    double t_fence;   // 旧 render.inl:56
    bool overview_on;   // 旧 render.inl:104
    double t_seg_tiles;   // 旧 render.inl:107
    double t_seg_bodies;   // 旧 render.inl:107
    double t_seg_hud;   // 旧 render.inl:107
    double t_reset;   // 旧 render.inl:108
    double t_prevfx;   // 旧 render.inl:108
    D3D12_PRIMITIVE_TOPOLOGY cur_topo;   // 旧 render.inl:118
    ID3D12PipelineState* cur_pso;   // 旧 render.inl:122
    ID3D12RootSignature* cur_root;   // 旧 render.inl:123
    D3D12_RESOURCE_BARRIER barrier;   // 旧 render.inl:128
    double t_bar;   // 旧 render.inl:135
    D3D12_CPU_DESCRIPTOR_HANDLE rtv;   // 旧 render.inl:137
    double t_c1;   // 旧 render.inl:143
    size_t trail_begin;   // 旧 render.inl:158
    size_t tile_base;   // 旧 render.inl:162
    size_t tile_extra;   // 旧 render.inl:163
    size_t tile_parts_used;   // 旧 render.inl:164
    size_t tile_cnt[NT_MAX];   // 旧 render.inl:167
    size_t tile_cum[NT_MAX + 1];   // 旧 render.inl:168
    size_t tile_phys[NT_MAX];   // 旧 render.inl:169
    size_t tile_phys_end;   // 旧 render.inl:170
    bool tile_direct;   // 旧 render.inl:171
    size_t tile_span;   // 旧 render.inl:174
    size_t cache_slot_phys[NT_MAX];   // 旧 render.inl:176
    size_t cache_slot_cnt[NT_MAX];   // 旧 render.inl:177
    size_t cache_slot_end;   // 旧 render.inl:178
    size_t cache_total;   // 旧 render.inl:179
    size_t tex_tiles_end;   // 旧 render.inl:181
    bool tex_mode;   // 旧 render.inl:182
    unsigned cache_parts;   // 旧 render.inl:183
    bool cache_used;   // 旧 render.inl:184
    struct CacheDrawRun { uint32_t base; uint32_t count; bool direct_rev; bool opaque; };
    std::vector<CacheDrawRun> cache_runs;
    struct PopupRun {
        uint32_t k_begin, k_end;
        int slot;
        float half_w, half_h;
        float lift_wx, lift_wy;
        float r, g, b, a;
    };
    std::vector<PopupRun> popup_runs;
    size_t popup_sprite_total;
    float popup_rot_rad;
    bool popup_direct_ring;
    std::vector<uint32_t> cache_pending;   // 旧 render.inl:185
    double t_scan;   // 旧 render.inl:186
    double t_sort;   // 旧 render.inl:187
    double t_c2;   // 旧 render.inl:188
    double t_clears;   // 旧 render.inl:189
    double eff_zoom;   // 旧 render.inl:192
    double units_half_h;   // 旧 render.inl:206
    double aspect;   // 旧 render.inl:207
    double units_half_w;   // 旧 render.inl:208
    double px_per_unit;   // 旧 render.inl:209
    double cull_r;   // 旧 render.inl:210
    double cull_hx;   // 旧 render.inl:250
    double cull_hy;   // 旧 render.inl:251
    size_t N;   // 旧 render.inl:253
    size_t start;   // 旧 render.inl:273
    size_t end;   // 旧 render.inl:273
    size_t BLK_SZ;   // 旧 render.inl:292
    size_t BLK_SUB;   // 旧 render.inl:293
    size_t nblk;   // 旧 render.inl:294
    bool blocks_ok;   // 旧 render.inl:295
    double cam_x;   // 旧 render.inl:298
    double cam_y;   // 旧 render.inl:299
    double t_vfx;   // 旧 render.inl:453
    float kDisplayDim;   // 旧 render.inl:464
    bool need_post;   // 旧 render.inl:468
    D3D12_CPU_DESCRIPTOR_HANDLE main_rtv;   // 旧 render.inl:487
    bool hom_accum;   // 旧 render.inl:496
    bool bgsep;   // 旧 render.inl:498
    bool bg_filter_active;
    uint32_t post_cb_slot;
    D3D12_CPU_DESCRIPTOR_HANDLE bg_rtv;   // 旧 render.inl:505
    D3D12_VIEWPORT vp;   // 旧 render.inl:547
    D3D12_RECT scissor;   // 旧 render.inl:548
    float hom_flash_pack;   // 旧 render.inl:632
    size_t bg_flash_end;   // 旧 render.inl:664
    bool tiles_off;   // 旧 render.inl:668
    size_t tile_budget;   // 旧 render.inl:671
    size_t inst_before;   // 旧 render.inl:674
    bool path_order_ok;   // 旧 render.inl:694
    bool budget_blocked;   // 旧 render.inl:697
    std::vector<InstanceData> mid_defer;   // 旧 render.inl:700
    size_t n_tiles;   // 旧 render.inl:803
    size_t dbg_est;   // 旧 render.inl:1755
    double t_hE;   // 旧 render.inl:3454
    size_t world_end;   // 旧 render.inl:3473
    size_t fg_flash_end;   // 旧 render.inl:3486
    size_t hud_inst_begin;   // 旧 render.inl:3489
    double t_build;   // 旧 render.inl:4147
    size_t offset_bytes;   // 旧 render.inl:4156
    size_t popup_offset_bytes;   // 旧 render.inl:4157
    size_t inst_total;   // 旧 render.inl:4160
    double t_upload;   // 旧 render.inl:4214
    double rot_rad;   // 旧 render.inl:4224
    FrameConstants fc;   // 旧 render.inl:4225
    FrameConstants dfc;   // 旧 render.inl:4240
    D3D12_GPU_DESCRIPTOR_HANDLE tile_tex_h;   // 旧 render.inl:4265
    D3D12_GPU_DESCRIPTOR_HANDLE tilenone_h;   // 旧 render.inl:4268
    D3D12_GPU_DESCRIPTOR_HANDLE gem_h;        // 6.506: t6 = Gems 整砖 sprite（gem_floorMesh.png）
    D3D12_GPU_DESCRIPTOR_HANDLE hud_font_h;   // t7 = HUD 预烘焙字体图集（Lucida Console 13pt）
    // 6.676 HUD 谱名：整行谱名走 ensure_text_texture 的 GDI 真字体贴图（CJK 可画），
    //   [hud_title_begin, hud_title_begin + hud_title_count) 是它在 HUD 段里的实例区间，
    //   记录端就这一个区间换绑 hud_title_srv_slot 的 SRV 表，其余 HUD 仍绑 hud_font 图集。
    size_t hud_title_begin;
    size_t hud_title_count;   // 0 = 本帧没有谱名
    UINT hud_title_srv_slot;
    // S4-8 结算文案（congratsText/perfectText）：同样是 GDI 真字体贴图（可画 CJK），
    //   挂在 HUD 实例末尾，[hud_win_begin, hud_win_begin + hud_win_count) 换绑 hud_win_srv_slot。
    size_t hud_win_begin;
    size_t hud_win_count;     // 0 = 本帧没有结算标题贴图
    UINT hud_win_srv_slot;
    ID3D12DescriptorHeap* heaps[1];   // 旧 render.inl:4279
    // ---- 原 render() 内的函数级 static（每帧 clear() 一次，放进 FrameCtx 等价）----
    // 6.721 / 6.726：当前谱面基础砖半长/半厚，与末砖动画旋转角（传送门跟随）
    float base_dim_x = 0.75f;
    float base_dim_y = 0.4125f;
    float portal_anim_drot = 0.0f;
    // 点亮光晕（topGlow）：带所属砖有效 sortingOrder（6.726），绘制时按 sortingOrder + kTopGlow 插进砖流
    std::vector<std::pair<int, BuiltinSpriteDraw>> g_lit_glow_draws;
    std::mutex g_lit_glow_mu;
    // ---- 被提升为 lambda 的持久状态（供各函数里复制的 set_topo/set_pso/set_root 共用）----
};
