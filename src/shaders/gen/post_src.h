// 自动生成，请勿手改。源 = src/shaders/post.hlsl，生成器 = scripts/embed_shaders.py
// build.ps1 在编译前自动同步；改动 HLSL 只改 .hlsl，不要改本文件。
R"HLSL(
cbuffer PostCB : register(b0) {
    float time_sec;
    float inv_w;
    float inv_h;
    float bloom_int;
    float bloom_r;
    float bloom_g;
    float bloom_b;
    float tile_x;
    float tile_y;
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
    float blur_tex_x;
    float blur_tex_y;
    float blur_step;
    float blur_gain;
    float bcs_pack;    // BrightContrastSaturation: bit30=on, [0..9]=B*100, [10..19]=S*100, [20..29]=C*100; blur_movie packed in ws_flags bits3..4
    float copy_mode;
    float mars_pack;
    float chroma_on;
    float chroma_a;
    float chroma_fade;
    float chroma_zoom;
    float chroma_speed;
    float tvn_on;
    float tvn_fade;
    float tvn_add;
    float tvn_dist;
    float tvn_time;
    float bloom_tex_x;
    float bloom_tex_y;
    float bloom_on;
    float show_bloom;
    float glow_on;
    float glow_off;
    float glow_thr;
    float glow_prec;
    float glow_int;
    float glow_r;
    float glow_g;
    float glow_b;
    float glow_moff;   // 6.401: mask 偏移分母（Glow_Glow=/屏高，Color 版=/屏宽）
    float arcade_on;
    float arcade_d;
    float arcade_time;
    float ws_h;
    float ws_v;
    float flash_pack;   // 6.179：HOM 下整屏 Flash 改在最终合成后叠加（打包 RGBA8）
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
    float g2_on;
    float g2_switch;
    float g2_fade;
    float g2_kind;
    float eq_speed, eq_x, eq_y;  // 6.374：FX_EarthQuake Speed/X/Y（0 = 关/恒等）
    // UnityStandardAssets CameraMotionBlur（filterType=Reconstruction）
    float mb_on;
    float mb_scale;
    float mb_max;
    float mb_soft;
    float mb_jitter;
    float mb_cx, mb_cy, mb_crot, mb_csize;
    float mb_px, mb_py, mb_prot, mb_psize;
    float mb_aspect;
    // 6.354：Legacy Blur 三支分流（blur_{blurry,gaussianblur,focus}_1.asm）
    float blur_amt;      // Blur_Blurry 的 _Amount（像素步长 = 2*fIntensity）
    float blur_gauss;    // Blur_GaussianBlur 的 Size（像素步长）
    float focus_n;       // Blur_Focus 采样数 = ceil(5*fIntensity)
    float focus_tmax;    // Blur_Focus 位移上限 = 0.1*(n-1)
    // 6.356：Sharpen_Sharpen / TV_CompressionFX
    float sharpen_on;
    float sharpen_amt;   // 组件 Value（实测恒 4.000）
    float sharpen_off;   // 组件 Value2 = fIntensity（采样偏移 = Value2/_ScreenResolution.x）
    float static_on;     // 6.370：Static(Noise_TV) 开关（原 sharpen_pad 位）
    float comp_on;
    float comp_par;      // _Parasite = 3*fIntensity
    float comp_time;     // _TimeX = 1 + Σ(启用时长)
    float static_fade;  // 6.370：Static 的 _Value = fI（原 comp_pad 位）
    // 6.357：Edge_Neon（edge_neon_1.asm）
    float neon_on;
    // 6.358：TV_LED（tv_led_1.asm）
    float led_on;
    float led_size;      // _Size = RoundToInt(5*fIntensity)
    float led_time;      // _TimeX = 1 + Σ(启用时长)
// 6.362：Blizzard（blizzard_1.asm）：_Speed/_Size/_Fade 恒 1.0；_TimeX = 1 + Σ启用时长
float bliz_on;
float bliz_time;
float bliz_scale;
float static_time;  // 6.370：Static 的 _TimeX（原 bliz_pad 位）
// 6.364：Rain（atmosphere_rain_1.asm）。只带 3 个自由度，其余属性是原版 .ctor 默认值 ⇒ 字面量
float rain_on;
float rain_intensity;   // K = 0.5·fI
float rain_a;           // A = cb0[2].x·cb0[3].x（未定常量，台账 6.364.5）
float vh_on;   // 6.372：原 rain_pad 位 → Real_VHS 启用位（intensity=0 仍算启用）
// 6.378：CameraFilterPack/Colors_RgbClamp（顺序必须与 C++ PostConstants 尾部完全一致）
float rgbc_on;
float rgbc_r0, rgbc_r1;
float rgbc_g0, rgbc_g1;
float rgbc_b0, rgbc_b1;
float rgbc_s0, rgbc_s1;
// 6.379：CameraFilterPack/EXTRA_Rotation（er1.asm）—— 整幅画面的位移+旋转（uv 变换，不是颜色运算）
float er_on;
float er_deg;
float er_px, er_py;
float er_plane;   // 1=Foreground 整幅 / 0=Background 只背景
// 6.376：EdgeEdge 三通道 Amplifier（0..1）
float edge_amp_r, edge_amp_g, edge_amp_b;
// 6.375：SuperComputer _AlphaHexa（0..1），未传置 0；末混 a=1−sc_alpha
float sc_alpha;
// 6.380-6.382（顺序必须与 C++ PostConstants 尾部完全一致）
float diss_on;
float diss_val;
float fc_on;
float fc_rr, fc_rg, fc_rb;
float fc_gr, fc_gg, fc_gb;
float fc_br, fc_bg, fc_bb;
float fc_cr, fc_cg, fc_cb;
float eg_on;
float eg_switch, eg_fade;
// 6.386：Waves 的 _TimeX —— 原版三点实测 5.006(t=13)/8.003(t=17)，起点 = 首个 Waves 启用时刻
//   （谱里 t=8 = floor 5 的 SetFilter），不含 +1。口径见 vfx.cpp waves_acc_ns。
float waves_time;
// 6.393：LightWater（CameraFilterPack_Light_Water2）—— 顺序必须与 C++ PostConstants 尾部一致
float lw_on;
float lw_inten;
float lwater_time;
// 6.395：legacy 两支（顺序必须与 C++ PostConstants 尾部完全一致）
float funk_on;
float funk_time;
float e80_on;
float e80_time;
// 6.398：Colors_Brightness（顺序必须与 C++ PostConstants 尾部一致）
float cbright_on;
float cbright_val;
// 6.399：Colors_BleachBypass
float cbleach_on;
float cbleach_val;
// 6.402：Color_Noise
float cnoise_on;
float cnoise_val;
// 6.403：Blur_Dithering2x2
float cdith_on;
float cdith_level;
float cdith_lx;
float cdith_ly;
// 6.404：Blur_Noise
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
float edge_fade;
float edge_kind;
float edge_gain;
// 6.416：TV_Old / TV_Rgb
float tvold_on;
float tvold_time;
float tvrgb_on;
float tvrgb_dist;
float lap_fade;
// 6.420：FX_8bits_gb
float gb_on;
float gb_bright;
float gb_time;
// 6.421：Drawing_Toon
float toon_on;
float toon_thr;
float toon_dot;
// 6.422：Drawing_Comics
float comics_on;
float comics_dot;
// 6.423：Drawing_Lines
float dlines_on;
float dlines_s;
float dlines_p;
// 6.425：FX_Grid
float fxgrid_on;
float fxgrid_s;
// 6.426：FX_Scan
float fxscan_on;
float fxscan_size;
float fxscan_speed;
float fxscan_time;
// 6.427：Colors_Threshold
// 6.431：Colors_Adjust_ColorRGB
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
// 6.449：FX_ZebraColor
float zebra_on;
float zebra_value;
float zebra_time;
float thr_on;
float thr_val;
// 6.430：Colors_NewPosterize
float np_on;
float np_gamma;
float np_colors;
float np_green;
// 6.450/6.451：TV_WideScreenCircle / TV_WideScreenHV
float vig_on;
float vig_size;
float vig_smooth;
float vig_kind;
// 6.452：Vision_Tunnel
float tun_on;
float tun_val;
float tun_val2;
float tun_int;
// 6.453 顺序链：SceneColAt 取样源（0=合成场景 / 1=gWork1 / 2=gWork2）
float src_mode;
};

Texture2D gScene : register(t0);
Texture2D gBlur  : register(t1);
Texture2D gNoise : register(t2);
Texture2D gBloom : register(t3);
// 6.89：背景装饰层。scene_rt_ 只含前景（清晰透明底），bg_rt_ 是背景色 + bg 装饰，
// 最终画面 = fg 盖在 bg 上（straight-alpha over，关联性成立，与旧的"先铺背景色再画"等价）。
Texture2D gSceneBg : register(t4);
// 6.176：两段后处理的中间靶（合成+滤镜+Arcade+Glow 之后）。第二段与亮部靶都从这张图取样。
Texture2D gPost : register(t5);
// 6.362：Blizzard 的 _MainTex2 = Resources("CameraFilterPack_Blizzard1")（1024×1024，SNOW_SRV_SLOT）
Texture2D gSnow : register(t6);
// 6.364：Rain 的 Texture2 = Resources("CameraFilterPack_Atmosphere_Rain_FX")（1024×1024，RAIN_SRV_SLOT）
Texture2D gRain : register(t7);
// 6.370：Static(Noise_TV) 的雪花贴图（256×256 白噪）
Texture2D gStaticNoise : register(t8);
// 6.372：Real_VHS 的两张胶片格贴图（各 2048×2048，按 uv/8 采样 ⇒ 屏上 8×8 格阵）
Texture2D gVhs1 : register(t9);
Texture2D gVhs2 : register(t10);
Texture2D gFly  : register(t11);   // 6.447：Fly_Vision 的偏移图
// 路径2 上游工作靶乒乓对（W1=t12 / W2=t13，全屏 R8G8B8A8）。B/C 组 Blit 链从上游靶邻域取样。
Texture2D gWork1 : register(t12);
Texture2D gWork2 : register(t13);
SamplerState gSamp : register(s0);
SamplerState gNoiseSamp : register(s1);
SamplerState gFlySamp : register(s2);   // 6.447

// 6.372：Real_VHS 的哈希（live DXBC L2-9 的 sgn*frac 手法）：
//   mul 0.318471(≈1/3.14) → ge/frc/abs/movc(=sign×frac) → ×3.14 → sin → ×43758.547 → frac
float VhsSgnFrac(float x) {
    float f = frac(abs(x));
    return (x < 0.0) ? -f : f;
}
float VhsHash(float d) {
    return frac(sin(VhsSgnFrac(d * 0.318471) * 3.14) * 43758.546875);
}

// 6.89b：**滤镜必须看"合成后的画面"，不能直接采样 scene**。
// 原版每个滤镜都是一次 Blit，输入是上一步的输出 —— 背景层早就在里面了。
// 拆层后 scene_rt_ 只剩透明前景，任何直接 gScene.Sample() 的滤镜都会读到"没背景的暗图"：
// 174 s 的 Blur_Movie（Factor=20000，权重 w=1+gain*c³ 逐通道）就是这么把灰画面染成纯绿
// （实测 R=B=50 / G=138）的。这里统一走 SceneCol()。
// 6.379：CameraFilterPack/EXTRA_Rotation（真值 temp\evidence\shaders\er1.asm，ps_4_0 10 条指令）
//   a = _Value·π/180（_Value = -Rotation）；q = uv - (PositionX, PositionY)；
//   out = (q.x·cos + q.y·sin, -q.x·sin + q.y·cos) + 0.5
//   ⇒ 把画面上 (Px, Py) 那一点搬到中心并按 -Rotation 旋转；Position 0.5/0.5 + rot 0 时逐点恒等。
float2 ErotUv(float2 p) {
    if (er_on < 0.5) return p;
    float a = er_deg * 0.017444;
    float s = sin(a), c = cos(a);
    float2 q = float2(p.x, 1.0 - p.y) - float2(er_px, er_py);
    return float2(q.x * c + q.y * s + 0.5, 0.5 - (-q.x * s + q.y * c));
}

float3 SceneColAt(float2 p) {
    // 6.453 顺序链：原版每支滤镜都是一次独立 Blit，输入 = 上一支的输出。
    //   src_mode 非 0 时取样源换成链上工作靶（已合成好的画面，不再叠 bg、不再套 ER——ER 自己在链里）。
    if (src_mode > 0.5) {
        float2 q = clamp(p, 0.0, 1.0);
        return (src_mode > 1.5) ? gWork2.SampleLevel(gSamp, q, 0.0).rgb
                                : gWork1.SampleLevel(gSamp, q, 0.0).rgb;
    }
    // 6.379 修正：EXTRA_Rotation 挂 BGMovingCam（背景相机）⇒ 只包住 bg 层采样，前景原样。
    float2 cp = clamp(p, 0.0, 1.0);
    float2 bp = clamp(ErotUv(p), 0.0, 1.0);
    float4 s = gScene.SampleLevel(gSamp, cp, 0.0);
    return s.rgb + gSceneBg.SampleLevel(gSamp, bp, 0.0).rgb * (1.0 - s.a);
}

// 路径2 探针：上游靶取样（gPost = 首段滤镜链结果）。回采型段邻域取上游 col，替代恒采原始 gScene。
//   gPost 已是前景 over 背景的合成结果，不再叠加 gSceneBg，也不再套 ER 背景翻转。
float3 PostColAt(float2 p) {
    return gPost.SampleLevel(gSamp, clamp(p, 0.0, 1.0), 0.0).rgb;
}

// 路径2 分组多段：按 copy_mode 取链上当前上游靶——P3(9.0) gWork2、P2(8.0) gWork1、其余 gPost。
//   回采型 B/C 段在邻域位移后采上游帧，替代恒采 gScene（asm 真值：t0 = 上游 Blit 输出）。
float3 ChainColAt(float2 p) {
    float2 cp = clamp(p, 0.0, 1.0);
    if (copy_mode > 8.5) return gWork2.SampleLevel(gSamp, cp, 0.0).rgb;
    if (copy_mode > 7.5) return gWork1.SampleLevel(gSamp, cp, 0.0).rgb;
    return gPost.SampleLevel(gSamp, cp, 0.0).rgb;
}

// 6.454 顺序链统一输入：一支滤镜一次 Blit，输入是上一支的输出。
//   src_mode=0 → 就是 gScene（旧路径逐字节不变）；1 → gWork1；2 → gWork2。
//   规矩：滤镜体内凡是"读自己这张输入图"的采样都走这里，不许直接 gScene.Sample。
float4 SrcCol4(float2 p) {
    if (src_mode > 1.5) return gWork2.SampleLevel(gSamp, clamp(p, 0.0, 1.0), 0.0);
    if (src_mode > 0.5) return gWork1.SampleLevel(gSamp, clamp(p, 0.0, 1.0), 0.0);
    return gScene.SampleLevel(gSamp, p, 0.0);
}

// Legacy Aberration 需在 Blur 之前作用于采样源，防止 Blur 后再覆写未模糊的 R/B 导致色度分裂（粉红砖/绿边）
// 6.369：aberration_legacy_p1.asm 逐指令是
//   r0.xy = v0 + (d,0)，r0.zw = v0 + (0,d)，o0.x = tex(r0.xy).x（R）、o0.z = tex(r0.zw).z（B）
// 6.509 纠正：6.369 那次"B 取 (0,-d)"的结论是错的（依据的 ab_dir.py 只测了 R 侧与单点谱）。
//   2026-12-20 用 t_ab.adofai（只挂一条 legacy Aberration，默认 d=+0.02）与原版同刻抓帧做
//   "B 对 R 的竖向互相关"：原版 B 相对 R 位移 +15 px（1080p→720p 后），我方链式与旧路径都是 -14 px
//   ⇒ 采样点方向反了。Unity 的 v0 是**自下而上**的贴图坐标，我方 uv.y 自上而下，
//   所以原版 `v0 + (0,d)` 在我方像素空间就是 `uv + (0,d)`（**不是** 减）。
float3 SceneColAber(float2 p) {
    float3 c = SceneColAt(p);
    if (abs(aberration) > 1e-6 && !(chroma_on > 0.5 && chroma_a >= 0.0)) {
        c.r = SceneColAt(p + float2(aberration, 0.0)).r;
        c.b = SceneColAt(p + float2(0.0, aberration)).b;
    }
    return c;
}

struct PostVSOut {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

// CameraMotionBlur（UnityStandardAssets/ImageEffects，filterType=Reconstruction）：
//   pass0 用 prevViewProj * invViewProj 把当前像素投到上一帧，得到每像素速度；
//   pass2/3 取邻域最大速度；pass4 是 11-tap（跳过第 5 个）+ 深度软裁。
// 我方场景是正交 2D、所有内容同一平面，深度项恒等 ⇒ 只保留逐像素重投影速度与 11-tap 权重。
// 参数：maxVelocity=8 px、velocityScale=1.875（intensity=500）、jitter=0.05，全部来自原版 _filters.txt / IL。
float2 MbVelocityUV(float2 uv) {
    // 当前像素反投影到 z=0 世界平面
    float2 cs = float2((uv.x - 0.5) * 2.0 * mb_csize * mb_aspect,
                      (0.5 - uv.y) * 2.0 * mb_csize);
    float cr = radians(mb_crot);
    float cc = cos(cr), csn = sin(cr);
    float wx = mb_cx + cs.x * cc - cs.y * csn;
    float wy = mb_cy + cs.x * csn + cs.y * cc;
    // 同一世界点投到上一帧屏幕
    float2 d = float2(wx - mb_px, wy - mb_py);
    float pr = radians(mb_prot);
    float pc = cos(pr), ps = sin(pr);
    float2 pcs = float2(d.x * pc + d.y * ps, -d.x * ps + d.y * pc);
    float2 puv = float2(0.5 + pcs.x / (2.0 * mb_psize * mb_aspect),
                        0.5 - pcs.y / (2.0 * mb_psize));
    // 屏幕像素位移 → velocityScale → clamp(0.5, maxVelocity) 并按 (L+0.01) 软化 → 回到 UV
    //   真值 ev494(ps=2167) L42-48：rcp = max(min(L,8),0.5)/(L+0.01)，L = 0.375·|disp_px|。
    float2 vel = (uv - puv) * float2(1.0 / inv_w, 1.0 / inv_h) * mb_scale;
    float vlen = length(vel);
    vel *= clamp(vlen, 0.5, mb_max) / (vlen + 0.01);
    return vel * float2(inv_w, inv_h);
}

// 6.395：按 RenderDoc 抓帧真值（temp\rdc\ps\*.asm，ev494/513/531/557）重写整条 CameraMotionBlur 链。
//   ⚠ 6.368/6.394 依据的 temp\evidence\shaders\motion\blob08_d.asm（12 方向 icb 圆盘、mirror 双支、
//      amp 下限）**不是这支滤镜的 shader**，那两节对 MotionBlur 的结论全部作废（保留原文仅作溯源）。
//   真值链路：
//     ev494 ps=2167 → 速度：深度→世界→上帧投影→屏幕差×0.375→clamp(0.5,8)/(L+0.01)，写 RG16 1920×1080
//     ev513 ps=2174 → 240×135：8×8（半径 3.5 texel）按 |v|² 取最大
//     ev531 ps=2176 → 240×135：3×3（半径 1 texel）再取最大
//     ev557 ps=2178 → 重建：acc=src·0.75、wsum=0.75；12 taps 跳过 i=5，
//                    t=(i+jitter·noise)/10.05 → ×2−1，off=v_low·t，p=uv+off，
//                    w=(1−|off|/|v|)·softZ0 + (1−|off|/|v_p|)·softZ1 + ss1·ss2，
//                    深度软裁在 2D 正交（单一平面）恒 1；返回 acc/wsum。
//   CB 真值：cb0[18]=(jitter 0.05, velScale 0.375, 0, maxVel 8)、cb0[21].x=0.005(softZ)、cb0[3]=(1/1920,1/1080,1920,1080)。

// ev513+ev531 的合成窗口：240 图上一个格点 ±4.5 texel、步长 1 的 10×10 网格按 |v|² 取最大。
//   正交相机速度场对 uv 仿射 ⇒ |v|² 凸 ⇒ 离散网格极值必落在四角（端点最优），故 4 角取样即精确。
float2 MbVel240WindowMax(float2 gc) {
    float2 t240 = float2(1.0 / 240.0, 1.0 / 135.0);
    float2 off = t240 * 4.5;
    float2 best = MbVelocityUV(clamp(gc, 0.0, 1.0));
    float bestL = dot(best, best);
    [unroll] for (int i = 0; i < 4; ++i) {
        float2 c = clamp(gc + float2(((i & 1) != 0) ? off.x : -off.x,
                                     ((i & 2) != 0) ? off.y : -off.y), 0.0, 1.0);
        float2 v = MbVelocityUV(c);
        float l = dot(v, v);
        if (l > bestL) { bestL = l; best = v; }
    }
    return best;
}

// 240×135 速度图的硬件 bilinear 采样（ev557 的 t0/s3）
float2 MbVelocityLow(float2 uv) {
    float2 dim = float2(240.0, 135.0);
    float2 g = uv * dim - 0.5;
    float2 i0 = floor(g);
    float2 f = g - i0;
    float2 v00 = MbVel240WindowMax((i0 + float2(0.5, 0.5)) / dim);
    float2 v10 = MbVel240WindowMax((i0 + float2(1.5, 0.5)) / dim);
    float2 v01 = MbVel240WindowMax((i0 + float2(0.5, 1.5)) / dim);
    float2 v11 = MbVel240WindowMax((i0 + float2(1.5, 1.5)) / dim);
    return lerp(lerp(v00, v10, f.x), lerp(v01, v11, f.x), f.y);
}

float3 MbColor(float2 uv, float3 col) {
    float2 vLow = MbVelocityLow(uv);               // t0 = 240×135 两级膨胀速度
    float lvl = length(vLow);                      // asm: r1.x = |t0|，第一项权重/平滑阶跃都用它
    if (lvl < 5.0e-7) return col;                  // 静止：权重全 0，acc=src ⇒ 直接返回
    float n = gNoise.Sample(gSamp, uv * 11.0).x * 2.0 - 1.0;   // t4：64² 噪声 .x → [-1,1]
    const float invSpan = 1.0 / (mb_jitter + 10.0);            // 1/10.05
    const float invLow = 1.0 / max(0.1 * lvl, 1e-9);           // asm: r1.y
    float3 acc = col * 0.75;                       // r3 *= 0.75；acc = r3
    float wsum = 0.75;                             // r1.z
    // asm: i 从 0 起，i>=11 退出 ⇒ i=0..10（共 10 个样本），i==5 时 continue
    [unroll] for (int i = 0; i < 11; ++i) {
        if (i == 5) continue;
        float t = (float(i) + n * mb_jitter) * invSpan;
        t = t * 2.0 - 1.0;
        float2 off = vLow * t;
        float2 p = uv + off;                       // asm 不做 saturate（采样靠 clamp）
        float2 vp = MbVelocityUV(saturate(p));
        float dl = length(off);
        float lv = length(vp);
        // 深度软裁（2D 单一平面 ⇒ d0==dp ⇒ 两项乘数恒 1）
        float w = max(1.0 - dl / lvl, 0.0)         // 第一项分母是 |v_low|（asm r1.x）
                + max(1.0 - dl / max(lv, 1e-9), 0.0);
        float s1 = saturate((1.0 / max(0.1 * lv, 1e-9)) * (dl - 0.95 * lv));
        float s2 = saturate(invLow * (dl - 0.95 * lvl));    // asm: r1.y·(|off|−0.95|t0|)
        s1 = s1 * s1 * (3.0 - 2.0 * s1);
        s2 = s2 * s2 * (3.0 - 2.0 * s2);
        w += s1 * s2;
        acc += SceneColAt(saturate(p)) * w;
        wsum += w;
    }
    return acc / max(wsum, 1e-4);
}

PostVSOut PostVS(uint vid : SV_VertexID) {
    PostVSOut o;
    float2 uv = float2((vid << 1) & 2, vid & 2);
    o.pos = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
    o.uv = uv;
    return o;
}

float hash21(float2 p) {
    p = frac(p * float2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return frac(p.x * p.y);
}

// EXACT：CameraFilterPackLegacy_Film_Grain_p1.asm（ps_4_0，temp\ov\sh\）
//   add  r0.xy = v0.xy + 4
//   mul  r0.x  = r0.x*r0.y ; mul r0.x *= cb0[2].x        (_TimeX)
//   mul  r0.xyz= r0.x * (10, 0.769231, 0.081301)          (10, 10/13, 10/123)
//   round_ni r0.yz                                            (round，不是 floor)
//   mad  r0.x = r0.x - 13*r0.y ; r0.y = r0.x0 - 123*r0.z
//   add  +1 ; mul 乘积 ; mul *100 ; round_ni ; mad -0.01     ⇒ mod 0.01 → [0,0.01)
//   add  -0.005                                              ⇒ n ∈ [-0.005, 0.005)
//   mad  o = n * cb0[2].y + src                              (_Intensity)
// 组件侧 ffxSetFilterPlus.cs:137-139 `case Filter.Grain: Value = 32f*fIntensity`
//   ⇒ 幅度 = 0.005 * 32 * fIntensity = 0.16 * fIntensity（我们的 grain 就是 fIntensity）
// ⚠ 结论：Film_Grain 是**零均值 ±0.005*Value**（grain=1.11 时 ±0.178），不是正偏置——
//   之前把 asm 里的 "0.995" 当成上界是误读，末尾 `add -0.005` 已经把区间压回 ±0.005。
float filmGrain(float2 uv) {
    // 逐指令复刻 temp\ov\sh\CameraFilterPackLegacy_Film_Grain_p1.asm（ps_4_0）：
    //   t   = (uv.x+4)*(uv.y+4) * cb0[2].x            ; cb0[2].x = _TimeX（0..100 循环）
    //   f1  = floor(t*0.769231)  f2 = floor(t*0.081301)
    //   a   = t*10 - f1*13   + 1
    //   b   = t*10 - f2*123  + 1
    //   x   = a*b
    //   h   = x - floor(x*100)*0.01 - 0.005           ; 末尾 `add r0.x, r0.x, l(-0.005000)`
    //   o   = src + h * cb0[2].y                      ; cb0[2].y = _Value = 32*fIntensity
    // ⚠ 指令是 `round_ni`（就近取整），不是 floor：h ∈ [-0.005, 0.005)。
    // ⚠ 6.69 实测：把这条哈希链**逐指令照搬**到 HLSL（round 版）后画面反而塌掉
    //   （83.0 整帧均值 14.06 → 3.10，暗区 std 4.12、p99 4）——float32 下
    //   x = a*b ≈ 10²~10⁴，再乘 100 后超出 24-bit 尾数精度，`x - round(x*100)*0.01`
    //   恒等于 -0.005，全屏退化成常数偏置。所以这条链不能当"白噪声源"用，
    //   只能复刻**幅度口径**（±0.005*_Value = ±0.16*fIntensity），图案用 hash21。
    float tx = fmod(time_sec, 100.0);
    return (hash21(uv * 512.0 + frac(tx * 37.0)) * 2.0 - 1.0) * (0.16 * grain);
}
// SRC: temp\adofai_src\VideoBloom.cs（ffxBloomPlus 只改 Threshold / MasterAmount / Tint，
//      其余字段保持类默认：MediumAmount=1、LargeAmount=0、KernelSize=50、MediumKernelScale=1、
//      BlendMode=Add）。OnRenderImage 的算法逐步为：
//        num = 198/sourceHeight          → 中间靶 = (num*W, num*H)，1080p 即 352×198
//        radius = KernelSize*MediumKernelScale*num = 50*1*0.1833 = 9.17（以中间靶像素为单位）
//        BloomBlit：迭代次数 = (int)videoBlurGetMaxScaleFor(radius)，radius<10 时
//          scale=0.1*radius*1.468417=1.346 → 1 次整迭代 + 分数部分 0.346 的最后一击；
//          每次迭代采样偏移 = (±num4*1.3333, num4*1/3, num4*1/3, -num4*1.3333)，num4 *= 1.4142135
//        combine(Add)：dst = src + MediumBloom * (0.5*MasterAmount*MediumAmount)
// 结论：原版 bloom 是 **线性** 亮部提取 + 广域平均 + 1.625 倍相加（Master=3.25 时），
// 不是超线性平方。旧实现平方后暗部（0.05~0.15 的点阵/雾）几乎不出光，5s 段整屏比原版暗 10×。
// 核的真实形状（6.54）：vbloom_0 是**顶点**着色器，它按 Param0 直接算 4 个对角 UV：
//   o1.zw = uv + texel.xy*( x0, y0)   x0 = num4*1.3333 = 12.222, y0 = num4/3 = 3.0556
//   o2.zw = uv + texel.xy*( x1, y1)   x1 = num4/3      = 3.0556, y1 = -num4*1.3333 = -12.222
// 即「4 个点组成的旋转方环」，在中间靶上是半径 = sqrt(12.222²+3.056²) = 12.6 texel，
// 换成全分辨率 = 12.6 * 5.45 = 68.7 px（vbloom_1 的 PS：center*0.182 + 4 taps*0.2045，
// 权重和 = 1）。pass1 再做 lerp(blur, blur(半径*1.414), 0.346)。
// 旧实现用 8px/20px 两环 —— 半径比真实值小 6~8 倍，于是亮描边被 bloom 顶到 255 饱和、
// 40px 宽的砖心却一点光吃不到（84.3 我们砖心 5~50，原版 136）。这是「砖心黑、边爆白」的成因。
// ⚠ 执行顺序：原版 bloom 是相机上独立的 VideoBloom 组件，位于滤镜链**之后**。
//   证据：84.0 s 谱面 `4115 Grayscale intensity:100`，`gray_1.asm` 为
//   `o = _Intensity*(lum - c) + c`，_Intensity=1 ⇒ 画面直接变全灰；
//   但原版同刻是"灰阶底 + 红色泛光"（`Bloom(777, ff0000ff)`），说明红色是在去色**之后**叠上去的。
//   旧实现把 bloom 放在 Grayscale 之前，红色被去色吃掉 → 我们 84.0 只剩灰。
// 亮部提取一次（VideoBloom pass2 的 bright-pass 等价物）。
// 关键：原版的 bloom 源不是"干净场景"，而是**滤镜链之后的画面**（VideoBloom 是相机上的
// 第 N 个 image effect，OnRenderImage 收到的是前面 Grayscale/Grain/Vignette 的输出）。
// 所以颗粒噪点会先进 bright-pass 再被模糊：离屏靶只有 352x198，一个靶像素 ≈ 5.45x5.45
// 全分辨率像素的平均 ⇒ 靶上的 max(g+n-th,0) 是**整流**过的，E[max(g+n-th,0)] > max(g-th,0)。
// 这就是原版 84.0「灰阶底 + 大片红噪雾」的来源。
// 6.62：这里不再逐 tap 现算，改由独立的 bright-pass 写 352×198 靶（见 PostPS 的
//   copy_mode>1.5 分支）。理由：原版的盒平均是**硬件降采样**做的，一个靶像素真的是
//   5.45×5.45 全屏像素的平均 ⇒ 整流 (max(·-th,0)) 发生在平均**之后**；逐 tap 现算
//   + 单点噪声永远得不到那种"整屏连续红雾"，只能得到椒盐。

// CameraFilterPack_Glow_Glow_Color / Glow_Glow（HORB0038）
// SRC: il_all.txt:15887（组件 IL）+ glowcolor_00..04.dxbc 反汇编 + RenderDoc CB 实测（6.400）
//   6.400 真值（g6_frame537.rdc，ev274/290/307/326/343/364）：
//     pass3(CB0[4]) c2 = (TimeX, _Amount, Threshold, 0)、c3.x = Precision
//       ⇒ mask(u) = smoothstep( sat( (lum(src(u - (d,0))) - Threshold) / Precision ) )，d = Amount/屏宽
//     pass0/pass2(CB0[3]) c2.y = _Amount ⇒ 3-tap 偏移 d = Amount/屏宽（第一轮 20，第二轮 40）
//     pass1(CB0[5]) c2.z = 0.11 = _Value2 = Intensity、c4 = _GlowColor
//   流程：Blit(src→A, pass3) → (A→B, pass2 水平3tap) → (B→A, pass0 竖直3tap)
//         → SetFloat(_Amount, Amount*2) → (A→B, pass2) → (B→A, pass0) → final(pass1)
//   ⚠ 旧式 off = Amount*FastFilter/屏宽 大了 400 倍（每 tap 都被 clamp 到边界），是"整屏纯色"的来源。
//   两轮偏移恰为 d 与 2d ⇒ 水平/垂直各复合为 5-tap（权重 1,2,3,2,1 /9，步长 d）。
float GlowMask1(float2 uvp, float d, float thr, float prec) {
    float3 c = SceneColAt(clamp(uvp - float2(d, 0.0), 0.0, 1.0));
    float lum = dot(c, float3(0.330, 0.330, 0.330));
    float w = saturate((lum - thr) / max(prec, 1e-4));
    return w * w * (3.0 - 2.0 * w);
}

float3 GlowOne(float2 uvp, float offv, float moff, float thr, float prec, float inten, float3 rgb) {
    // 6.401：Amount=0 ⇒ d=0（模糊半径 0）**不等于无效果** —— 原版照样跑 pass3 生成
    //   mask、再用 0 偏移的 3-tap 模糊（退化为恒等）⇒ 输出 = mask(uv)*Intensity*Color。
    //   实测：Glow_Glow 谱 Amount=0 段原版 R 均值 117.658 vs 无滤镜 111.076（+6.58）。
    if (inten <= 0.0) return float3(0.0, 0.0, 0.0);
    if (offv < 1e-7) return GlowMask1(uvp, moff, thr, prec) * inten * rgb;
    // H3(d2)∘H3(d1) 与 V3(d2)∘V3(d1)，d1 = off，d2 = 2*off ⇒ 5-tap 卷积
    float wt[5] = { 1.0 / 9.0, 2.0 / 9.0, 3.0 / 9.0, 2.0 / 9.0, 1.0 / 9.0 };
    float of[5] = { -3.0, -1.0, 0.0, 1.0, 3.0 };
    float m = 0.0;
    [unroll] for (int j = 0; j < 5; ++j) {
        [unroll] for (int i = 0; i < 5; ++i) {
            m += wt[i] * wt[j] * GlowMask1(uvp + offv * float2(of[i], of[j]), moff, thr, prec);
        }
    }
    return m * inten * rgb;
}
// 2026-12-17：滤镜段的 pass 判据。后处理分两段（6.176）：第一段 copy_mode=6.0 跑
//   Blur→滤镜→Arcade→Glow，第二段 7.0 只补 bloom→黑边→TV噪声。滤镜必须落在第一段，
//   旧条件 `copy_mode > 6.5 || copy_mode < 0.5` 把 6.0 排除了 ⇒ PlanetMars / GradTherma /
//   GradNeon / Static 四支一次都没生效过（单滤镜谱实测：原版 PlanetMars mean 37.0，我方 110.7）。
bool InFilterPass(float cm) { return cm < 0.5 || (cm > 5.5 && cm < 6.5); }

// 路径2 分组拓扑：末段身份（单段 0.0 / 旧末段 7.0 / 新 P4=7.2）；D 叠加段（WSH/TVN/Static）
//   只在末段跑，排除 P1(6.2)/P2(8.0)/P3(9.0)。
bool IsFinalPass(float cm) { return cm < 0.5 || (cm > 6.5 && cm < 7.5); }

float3 GlowAdd(float2 uvp) {
    if (glow_on < 0.5) return float3(0.0, 0.0, 0.0);
    return GlowOne(uvp, glow_off, glow_moff, glow_thr, glow_prec, glow_int, float3(glow_r, glow_g, glow_b));
}

// 6.174：bloom 核半径（**靶 texel**，352×198 那张靶）。1.0 = 严格照 VideoBloom.cs 的 ±1.3333/±0.3333 五点。
#define BLOOM_RAD_TEXEL 1.0

// 6.188：ARCADE 在原版跑在**线性空间**（Unity Linear 色彩空间：整条 CameraFilterPack 链
//   处理的都是 linear 值，最后由屏幕做 linear→sRGB 编码）。我方整条链是 sRGB 值，
//   同一串算术直接作用在 sRGB 上会「暗一档」：
//   86.5 实测 我方 arcade 开 G25.6 / 关 G37.8（原版 39.3）⇒ 进 arcade 前解码、出来再编码。
float3 SrgbToLin3(float3 c) {
    float3 lo = c / 12.92;
    float3 hi = pow(max((c + 0.055) / 1.055, float3(0.0, 0.0, 0.0)), 2.4);
    return lerp(lo, hi, step(float3(0.04045, 0.04045, 0.04045), c));
}
float3 LinToSrgb3(float3 c) {
    float3 lo = c * 12.92;
    float3 hi = 1.055 * pow(max(c, float3(0.0, 0.0, 0.0)), 1.0 / 2.4) - 0.055;
    return saturate(lerp(lo, hi, step(float3(0.0031308, 0.0031308, 0.0031308), c)));
}

// 6.254：arcade 边缘遮罩 —— 原版是**硬边矩形**（内部 1.0），不是 pow(prod,0.3) 软边。
//   证据（86.7 段，开/关 bloom 两帧逐像素）：x=120 处 bloom 增量恒 0、x=240 处即满值；
//   y=150 一行内部 x∈[240,1680] 完全平坦（11..13），1680 处 11→4 硬跳。
//   三点反解 prod^p：x=120 需 p=0.86、x=240 需 p=0.55 ⇒ 同一帧给不出同一个 p ⇒ 不是幂函数。
//   几何实测：x∈[240,1680]、y∈[26,1054]（1440×1028）⇒ uv 0.125/0.875 / 0.024/0.976，羽化 1.5px。
// 6.259：**改回 asm 原文的软边**。`temp\ov\sh\arcade_1.asm` 第 61-68 行逐指令：
//     r0.z = auv.x*auv.y ; *16 ; *(1-auv.x) ; *(1-auv.y) ; log ; *0.3 ; exp
//   ⇒ m = pow(auv.x*auv.y*16*(1-auv.x)*(1-auv.y), 0.3)。是**宽暗角**，不是硬边矩形：
//   auv=(0.25,0.14) 时 prod=0.36 ⇒ m=0.73；中心 =1。6.254 的"硬边矩形"结论来自
//   86.746/86.810 那对**错相帧**（差 0.064 s，arcade 的 sin/cos 相位已变），已作废。
//   同刻 A/B（86.750）也支持软边：原版 band 横向 28→44 有连续起伏，我方硬边版是常数 21。
float ArcMaskRect(float2 auv, float2 inv_wh) {
    float prod = auv.x * auv.y * 16.0 * (1.0 - auv.x) * (1.0 - auv.y);
    return pow(max(prod, 1e-6), 0.3);
}

float3 AddBloom(float3 c, float2 uvp, float2 texel) {
    if (bloom_int <= 0.02) return c;
    if (bloom_on < 0.5) return c;    // 该帧没跑 bright-pass（例如 NOBLOOM）
    // SRC: VideoBloom.cs:108-173（BloomBlit）
    //   ⚠ 偏移量**不是** KernelSize：C# 里 num4 在 BloomBlit 内部从 1.0 起算（第 114 行），
    //   每次迭代 *=1.4142（第 142 行），所以 5 tap 的偏移恒为 ±1.3333 / ±0.3333 **靶 texel**。
    //   KernelSize(50) 只经 videoBlurGetMaxScaleFor(9.1667)=1.346 决定"迭代几次/末次分数"，
    //   不参与偏移尺度。（旧实现把 rad=9.1667 乘进偏移，采样半径大了 9 倍。）
    //   num4=1.346 ⇒ int=1、分数 0.346 ⇒ 中等 bloom = 0.654*K1 + 0.346*(K1 ⊛ K2)，K2 半径 = 1.4142*K1
    const float kOff = 1.3333334;
    const float kOff2 = 1.0 / 3.0;
    const float2 A1 = float2(kOff * bloom_tex_x, kOff2 * bloom_tex_y);
    const float2 B1 = float2(kOff2 * bloom_tex_x, -kOff * bloom_tex_y);
    const float2 A2 = A1 * 1.4142135;
    const float2 B2 = B1 * 1.4142135;

    #define S(p) gBloom.SampleLevel(gSamp, (p), 0.0).rgb
    #define K1(p) (S(p) * 0.182 \
        + S((p) + A1) * 0.2045 \
        + S((p) + B1) * 0.2045 \
        + S((p) - A1) * 0.2045 \
        + S((p) - B1) * 0.2045)

    // 0.654 + 0.346*0.182 = 0.71697（旧写法漏了 K1⊛K2 的中心项，总和只有 0.937）
    float3 med;
    if (BLOOM_RAD_TEXEL > 1.5) {
        // 6.174：**宽核**模式。IR 证据（VideoBloom.cs:108-173）给出的偏移是 ±1.3333 靶 texel，
        //   但那是 num4 的**起点**：BloomBlit 每迭代 num4*=1.4142，迭代次数由
        //   videoBlurGetMaxScaleFor(KernelSize*MediumKernelScale*num) 决定；num=198/source.height。
        //   只要 source.height 不是 1080（Unity 相机 RT 常是降采样/缩放后的），
        //   KernelSize*num 就会远大于 10，走 0.8*sqrt(r) 分支 ⇒ 迭代 5–8 次 ⇒ 等效半径几十靶 texel。
        //   实测支持宽核：原版 86.5 的绿色光场在**关 bloom** 时列剖面是 3..23..3（自有微光），
        //   开 bloom 后变成 3..93..3，半高宽约 ±0.2 屏宽（≈70 靶 texel）—— 5 tap±1.3 texel 做不出这种扩散。
        //   这里用 3 环 13 tap 的近似高斯，R 由 BLOOM_RAD_TEXEL 给（靶 texel 单位）。
        const float R = BLOOM_RAD_TEXEL;
        const float2 ax = float2(R * bloom_tex_x, 0.0);
        const float2 ay = float2(0.0, R * bloom_tex_y);
        const float2 dg = float2(0.7071 * R * bloom_tex_x, 0.7071 * R * bloom_tex_y);
        #define SW(p) gBloom.SampleLevel(gSamp, (p), 0.0).rgb
        med  = SW(uvp) * 0.24;
        med += (SW(uvp + ax) + SW(uvp - ax) + SW(uvp + ay) + SW(uvp - ay)) * 0.07;
        med += (SW(uvp + dg) + SW(uvp - dg) + SW(uvp + float2(dg.x, -dg.y)) + SW(uvp - float2(dg.x, -dg.y))) * 0.07;
        med += (SW(uvp + ax * 2.0) + SW(uvp - ax * 2.0) + SW(uvp + ay * 2.0) + SW(uvp - ay * 2.0)) * 0.05;
        #undef SW
    } else {
    med = K1(uvp) * 0.71697;
    med += K1(uvp + A2) * (0.346 * 0.2045);
    med += K1(uvp + B2) * (0.346 * 0.2045);
    med += K1(uvp - A2) * (0.346 * 0.2045);
    med += K1(uvp - B2) * (0.346 * 0.2045);
    }
    #undef K1
    #undef S

    // 0.5*MasterAmount*MediumAmount（MediumAmount 恒为 1），再乘 tint
    // 调试：SHOWBLOOM=0.3 只输出 bloom 的**增量本身**（0.3 落在所有早退分支之外，能跑到这里）
    if (show_bloom > 0.25 && show_bloom < 0.35) return med * float3(bloom_r, bloom_g, bloom_b) * (0.5 * bloom_int);
    // 调试哨兵 0.29：只输出模糊后的 med**本身**（不乘 tint/int），与 SHOWBLOOM=4 的靶原值直接对照
    if (show_bloom > 0.21 && show_bloom < 0.23) return float4(med, 1.0);
    return c + med * float3(bloom_r, bloom_g, bloom_b) * (0.5 * bloom_int);
}

// CameraFilterPack/TV_ARCADE（EXACT：temp\ov\sh\arcade_1.asm）
//   几何（arcade_1.asm 前 8 行，逐指令）：
//     w     = (uv-0.5)*2.2
//     wx    = w.x * (1 + (0.2*|w.y|)^2)
//     wy    = w.y * (1 + (0.25*|wx|)^2)
//     q     = (wx,wy)*0.5 + 0.5
//     q     = q*0.92 + 0.04               （4% 内缩）
//     uv'   = saturate(uv + _Distortion*(q - uv))    ← mad_sat，所以 D 按 [0,1] 钳位
//   ⇒ 中心不动、四角外推约 3%，是**桶形/针垫**级别的形变，不是大位移。
float2 ArcadeWarp(float2 uv, float d) {
    float2 w = (uv - 0.5) * 2.2;
    float wx = w.x * (1.0 + (0.2 * abs(w.y)) * (0.2 * abs(w.y)));
    float wy = w.y * (1.0 + (0.25 * abs(wx)) * (0.25 * abs(wx)));
    float2 q = float2(wx, wy) * 0.5 + 0.5;
    q = q * 0.92 + 0.04;
    return saturate(uv + d * (q - uv));
}

float4 PostPS(PostVSOut i) : SV_TARGET {
    // 调试哨兵：**必须落在没有分支的数值区间**（本谱里 < 0.5 的量级没有任何 show_bloom 分支）。
    //   0.11 直接输出背景层 t4 ／ 0.22 输出场景 alpha
    //   （曾用负数 -1/-2/-3…，结果全被下面 "show_bloom < -1.5 输出 alpha" 截胡，白测了三轮）
    if (show_bloom < 0.5) {
        if (show_bloom > 0.21 && show_bloom < 0.23) {
            float a = gScene.Sample(gSamp, i.uv).a; return float4(a, a, a, 1.0);
        }
        if (show_bloom > 0.10 && show_bloom < 0.12) return float4(gSceneBg.Sample(gSamp, i.uv).rgb, 1.0);
        //  CB 往返哨兵（0.42）：输出 R=copy_mode/10、G=grayscale、B=tile_x
        //  用来判断 GPU 侧到底读没读到 bind_post_cb 写进去的那份 CB
        if (show_bloom > 0.41 && show_bloom < 0.43) return float4(copy_mode * 0.1, grayscale, tile_x, 1.0);
        //  0.37：当前这张输入图 gScene 的 rgb+a（判断链式那趟到底读到了什么）
        if (show_bloom > 0.36 && show_bloom < 0.38) {
            float4 g = gScene.SampleLevel(gSamp, i.uv, 0.0);
            return float4(g.rgb, g.a);
        }
        //  0.385：背景层 gSceneBg 原值
        if (show_bloom > 0.38 && show_bloom < 0.39) return float4(gSceneBg.SampleLevel(gSamp, i.uv, 0.0).rgb, 1.0);
        //  0.44：blur 参数往返（R=blur_gauss G=blur_amt B=src_mode，仅 src_mode==0 的那趟输出）
        if (show_bloom > 0.43 && show_bloom < 0.445) {
            if (src_mode > 0.5) return float4(0.0, 1.0, 0.0, 1.0);
            return float4(blur_gauss * 0.1, blur_amt * 0.1, 0.0, 1.0);
        }
        //  0.49：只在"读合成场景"（src_mode==0）的那趟输出它实际读到的内容（诊断用）
        if (show_bloom > 0.485 && show_bloom < 0.495 && src_mode < 0.5) {
            return float4(SceneColAt(i.uv), 1.0);
        }
        //    R=blur_gauss*0.1  G=blur_amt*0.1  B=inv_w*1000*0.1
        if (show_bloom > 0.475 && show_bloom < 0.485 && src_mode < 0.5) {
            if (i.uv.x < 0.06 && i.uv.y < 0.06)
                return float4(blur_gauss * 0.1, blur_amt * 0.1, inv_w * 100.0, 1.0);
        }
        //  0.345：亮部靶 gBloom 原值（任何 copy_mode 都能看；链式末段与旧路径末段都能导，用于靶对拍）
        if (show_bloom > 0.33 && show_bloom < 0.36) return float4(gBloom.SampleLevel(gSamp, i.uv, 0.0).rgb, 1.0);
        //  0.46：末段到底把 t5(gPost) 采到了什么
        if (show_bloom > 0.45 && show_bloom < 0.47 && copy_mode > 6.5)
            return float4(gPost.SampleLevel(gSamp, i.uv, 0.0).rgb, 1.0);
        //  0.62：只影响末段——若回读图变成品红，说明末段输出确实写进了回读靶
        if (show_bloom > 0.61 && show_bloom < 0.63 && copy_mode > 6.5)
            return float4(1.0, 0.0, 1.0, 1.0);
    }
    // ⚠ 顺序敏感：bright-pass 用的是 copy_mode = 2.0，必须排在 0.5 分支**之前**，
    //   否则会被下面那条单点降采样拷贝吞掉（6.62 首版就是这么空跑了一轮）。
    // VideoBloom 的 bright-pass + 硬件降采样等价物（写 352×198 靶，post 的 t3）。
    if (copy_mode > 1.5 && copy_mode < 2.8) {
        // SRC: VideoBloom.cs:203-218 —— 源先 Blit 到 2*num2×2*num3（1080p 下 704×396），
        //   再 Blit 到 num2×num3（352×198）。这两级都是 `Graphics.Blit`（bilinear），
        //   在 >2 倍缩小时**不是面积平均**，而是每个目标像素只采到 4 个（2×2）源样本，
        //   大量源像素根本没被读到 —— 白砖线一旦落在采样点上就整值通过。
        // 6.62a：先用 5×5=25 点做"理想面积平均"，结果比原版暗 2.7 倍（84.3 均值 27.3 vs 46.5）。
        //   现在改成与原版同构的 **2×2 子采样**（偏移 ±0.25 靶 texel ⇒ 源上 ±1.36 全屏像素，
        //   间距 2.73 像素，正是 1920→704 的采样间隔）。
        float2 o = float2(bloom_tex_x, bloom_tex_y) * 0.25;
        float2 s0 = i.uv + float2(-o.x, -o.y);
        float2 s1 = i.uv + float2( o.x, -o.y);
        float2 s2 = i.uv + float2(-o.x,  o.y);
        float2 s3 = i.uv + float2( o.x,  o.y);
        // SRC 顺序：Film_Grain 是滤镜链里的一环，VideoBloom 收到的是**已经带噪**的画面，
        // 再经两级 Blit 硬件降采样 ⇒ 颗粒噪声是在**每个源像素**上加、然后被平均掉的（噪声 /2）。
        // 旧实现把一次性噪声加在"靶像素"上（相当于不平均），噪幅大一倍、门限通过率偏低，
        // 84 s 的靶因此只有 0.0184（原版需 0.0756）。
        float3 acc;
        if (copy_mode > 2.2) {
            // 6.176 两段模式：源 = 第一段（滤镜/Arcade/Glow 全做完）落下的 post_rt_，
            //   这里只做与原版同构的 2×2 子采样降采样。
            float2 q0 = i.uv + float2(-o.x, -o.y);
            float2 q1 = i.uv + float2( o.x, -o.y);
            float2 q2 = i.uv + float2(-o.x,  o.y);
            float2 q3 = i.uv + float2( o.x,  o.y);
            acc = 0.25 * (gPost.Sample(gSamp, q0).rgb + gPost.Sample(gSamp, q1).rgb
                        + gPost.Sample(gSamp, q2).rgb + gPost.Sample(gSamp, q3).rgb);
        } else {
        // 6.457 顺序链：VideoBloom 的那一趟，输入是链上当时那张图（src_mode），
        //   而它的 Film_Grain / Grayscale / Glow 都已经是上游独立的几趟 ⇒ 这里不能再叠一次。
        const bool chain_src = (src_mode > 0.5);
        if (chain_src) {
            acc = 0.25 * (SrcCol4(s0).rgb + SrcCol4(s1).rgb + SrcCol4(s2).rgb
                        + SrcCol4(s3).rgb);
        } else {
        acc = 0.25 * ((gScene.Sample(gSamp, s0).rgb + filmGrain(s0))
                           + (gScene.Sample(gSamp, s1).rgb + filmGrain(s1))
                           + (gScene.Sample(gSamp, s2).rgb + filmGrain(s2))
                           + (gScene.Sample(gSamp, s3).rgb + filmGrain(s3)));
        }
        }
        if (copy_mode < 2.2) {
        if (!(src_mode > 0.5)) {
        // 同 gray_1.asm：灰度权重是 (0.222,0.707,0.071)，不是 bloom 亮部的 (0.30,0.59,0.11)
        acc = acc + (dot(acc, float3(0.222, 0.707, 0.071)).xxx - acc) * grayscale;
        // Glow 在 bloom 之前，所以它也在 bloom 的源里（原版：VideoBloom 收到的是滤镜链输出）
        acc += GlowAdd(i.uv);
        }
        // 6.173：原版 VideoBloom 是滤镜链**之后**的组件（同一台相机的 OnRenderImage 按组件顺序执行），
        //   所以它的输入是"滤镜已经作用过"的画面。86.5 把这点钉死了：
        //     原版 nobloom=1 → 12.3，bloom 开 → 24.5（≈ ×2 = 1+1.11）；
        //     同一帧 nofilter=1 + nobloom=1 → 2.3，而我方场景 = 2.4。
        //   即原版 bloom 吃的是被 Arcade「+0.05 白底 ×m×sc×2.66」抬到 0.048 的画面，
        //   0.048 全部越过 thr=0.01 ⇒ 整帧进靶 ⇒ med≈整帧 ⇒ 加回 +1.11 倍 = 翻倍。
        //   我方旧实现在 raw scene（≈0.016）上先门限，绝大多数像素被砍成 0，于是只加了 +0.3。
        //   ⇒ 门限之前必须把 Arcade 的颜色段做进来（与 renderer.cpp:1349 同式）。
        if (arcade_on > 0.5) {
            float3 ac = (acc + 0.05) + acc * float3(0.08, 0.05, 0.08);
            ac = saturate(ac * 0.6 + 0.4 * ac * ac);
            // 6.173b：**不乘**边缘遮罩 m 与扫描线 sc（那两步只作用在最终合成上），只留增益段。
            //   实证：86.5 nofilter=1 时 bloom 只加 +1.4 G，nofilter=0 时加 +25.4 G
            //   ⇒ bloom 的源确实是滤镜之后的画面；而 25.4/(1.11*0.639*0.0526)=2.7 ≈ arcade 的 2.66 增益
            //   ⇒ 源里含有增益、不含 mask/sc（mask/sc 在 renderer.cpp:1349 的最终合成里再乘一次）。
            ac *= float3(2.66, 2.94, 2.66);
            acc = lerp(acc, ac, saturate(arcade_d));
        }
        }  // end：copy_mode<2.2 的旧口径（从 raw scene 现算滤镜）
        if (show_bloom > 2.5) {
            // BPTEST：看盒平均后的源到底是什么（3.0=2×2 子采样 / 3.5=单点 / 3.9=4×4 面积）
            if (show_bloom > 3.8) {
                float3 a16 = 0;
                [unroll] for (int yy = 0; yy < 4; ++yy)
                    [unroll] for (int xx = 0; xx < 4; ++xx) {
                        float2 off = (float2(xx, yy) / 4.0 - 0.375) * float2(bloom_tex_x, bloom_tex_y) * 2.0;
                        a16 += gScene.Sample(gSamp, i.uv + off).rgb;
                    }
                return float4(a16 / 16.0, 1.0);
            }
            if (show_bloom > 3.2) return float4(gScene.Sample(gSamp, i.uv).rgb, 1.0);
            return float4(acc, 1.0);
        }
        float2 tg = float2(1.0 / max(bloom_tex_x, 1e-6), 1.0 / max(bloom_tex_y, 1e-6));
        // EXACT：temp\ov\sh\vbloom_4.asm —— 亮部门是**二值门限**，不是减法
        //   lum = dp3(rgb, (0.300,0.590,0.110)) ; lt lum, _Value0(Threshold)
        //   out = rgb（整个颜色值原样通过） 或 0；没有 max(v-th,0) 这种"扣亮度"的写法。
        //   旧实现用减法，等于把整幅画面压暗 th，84 s 的靶能量因此少了 ~2.3 倍。
        //   噪声已在上面按**源像素**加过（4 点平均），这里不再另外叠一个靶级噪声。
        // 6.250：**不再解码到线性**。原版工程是 Gamma 色彩空间（6.250-A 实测），
        //   `vbloom_4.asm` 的 `dp3 rgb,(0.30,0.59,0.11)` 直接吃靶里的 gamma 值，
        //   Threshold=0.010 也是 gamma 值。6.192 那条"线性 HDR 靶"的推断作废：
        //   它把背景 (0.044) 压成线性 0.0034 < 0.01 ⇒ 整屏底噪被门限砍光 ⇒ bloom 增量恒 0
        //   （`SHOWBLOOM` 隔离输出在 y=150 全 0 就是这个原因）。
        float3 v = acc;
        float lum = dot(saturate(v), float3(0.300, 0.590, 0.110));
        return float4(lum < max(0.0, bloom_thresh) ? 0.0 : v, 1.0);
    }

    // 降采样 pass：把 scene 缩到 1/FastFilter 分辨率，供 Blur_Movie 用（copy_mode = 1.0）
    if (copy_mode > 0.5 && copy_mode < 1.5) {
        return float4(gScene.Sample(gSamp, i.uv).rgb, 1.0);
    }
    // 切片 b（#14）：multi_split P2 后把 W2(gWork2) 降采样到 half，供 P3 Movie 核糊上游链结果，
    //   不再从 gScene 现降采样（那样 half 里没有上游灰度/模糊，会被 P3 抹掉）。
    if (copy_mode >= 1.5 && copy_mode < 1.8) {
        return float4(gWork2.SampleLevel(gSamp, i.uv, 0.0).rgb, 1.0);
    }

    // 调试分支（顺序敏感：大的阈值必须先判）
    //  show_bloom = 6 ⇒ 两张靶在画面中心的常数值（判断 t3 到底绑到了谁）
    if (show_bloom > 5.5 && copy_mode > 6.5) {
        return float4(gBloom.Sample(gSamp, float2(0.5, 0.5)).rgb, 1.0);
    }
    if (show_bloom > 4.5 && copy_mode > 6.5) {
        return float4(gScene.Sample(gSamp, float2(0.5, 0.5)).rgb, 1.0);
    }
    //  show_bloom = 4 ⇒ 靶原值 ×1（读真实均值；×4 会把 >0.25 的像素钳掉）
    if (show_bloom > 3.5 && copy_mode > 6.5) {
        return float4(gBloom.Sample(gSamp, i.uv).rgb, 1.0);
    }
    //  show_bloom = 2 ⇒ 直接输出 gScene（bright-pass 的输入）
    if (show_bloom > 1.5 && copy_mode > 6.5) {
        return float4(gScene.Sample(gSamp, i.uv).rgb, 1.0);
    }
    //  show_bloom = 1 ⇒ 靶 ×4，肉眼看能量分布
    if (show_bloom > 0.5 && copy_mode > 6.5) {
        return float4(gBloom.Sample(gSamp, i.uv).rgb * 4.0, 1.0);
    }

    // ---- VideoBloom 低分辨率链（原版 VideoBloom.cs:196-231，靶 = 352×198）----
    float2 uv = i.uv;

    // 6.374：CameraFilterPack/FX_EarthQuake（真值 temp\evidence\shaders\eq_p1.asm，ps_4_0 全 46 行）
    //   s1 = round_z(_TimeX * _Value)                      // _Value = Speed = 15.0000（组件 .ctor 真值）
    //   hx = frac(sin(s1*12.9898)*43758.546875)
    //   hy = frac(sin((s1+23)*12.9898)*43758.546875)
    //   uv = v0*_MainTex_ST.xy + _MainTex_ST.zw + (_Value2*hx - _Value2*0.5, _Value3*hy - _Value3*0.5)
    //        // _Value2 = X = 0.0080、_Value3 = Y = 0.0080（.ctor 默认，filter_X/filter_Y 可改）
    //   o = tex(t0, uv)，alpha 恒 1                        // 单次 Blit、无中间 RT
    // ⇒ 整屏每帧平移一个随机 offset，范围 ±(X/2, Y/2)（uv 空间），图案 15 Hz 重掷。
    //   _TimeX 是组件寿命（OnRenderImage 里 += deltaTime、>100 归零）；我方用 song time，
    //   相位不可对位（与 Static 同一条规律），判据只比幅度与统计。
    //   Unity v 轴向上 ⇒ y 分量取负（与 Static / Aberration 同一规律）。
    //   作用点 = 链头的 uv（整屏平移），后面的每个滤镜都吃这个偏移后的 uv，
    //   与"Blit 链里某一步整体位移"等价；注意**不要**在中段直接重采样 gScene，
    //   那会绕掉上游已经算好的 aberration / Blur 结果（§6.374 首版曾因此让 SUPERMIX t=78 差 25/255）。
    if (eq_x != 0.0 || eq_y != 0.0) {
        float eqSeed = trunc(time_sec * eq_speed);
        float eqHx = frac(sin(eqSeed * 12.9898) * 43758.546875);
        float eqHy = frac(sin((eqSeed + 23.0) * 12.9898) * 43758.546875);
        float2 eqOff = float2(eq_x * (eqHx - 0.5), -eq_y * (eqHy - 0.5));
        uv = frac(uv + eqOff);   // Unity 默认 sampler Repeat ⇒ wrap
    }

    // ScreenScroll：整屏 UV 滚动（原版 shader 用 clamp 采样，滚出画面的部分拉边，不回卷）
    if (abs(scroll_x) > 1e-6 || abs(scroll_y) > 1e-6)
        uv = saturate(uv + float2(scroll_x, scroll_y));

    // ScreenTile (exact ADOFAI/ScreenTile screentile_ps.dxbc: frac(uv_unity * tile))
    if (abs(tile_x - 1.0) > 0.002 || abs(tile_y - 1.0) > 0.002) {
        float2 t = float2(abs(tile_x) < 0.05 ? (tile_x < 0.0 ? -0.05 : 0.05) : tile_x,
                          abs(tile_y) < 0.05 ? (tile_y < 0.0 ? -0.05 : 0.05) : tile_y);
        float2 u_unity = float2(uv.x, 1.0 - uv.y);
        float2 r = frac(u_unity * t);
        uv = float2(r.x, 1.0 - r.y);
    }

    // CameraFilterPack_TV_ARCADE 的坐标形变（EXACT：arcade_1.asm，见上面 ArcadeWarp 注释）
    if (arcade_on > 0.5) uv = ArcadeWarp(uv, arcade_d);

    // Fisheye（EXACT：CameraFilterPackLegacy/Distortion_FishEye ps_4_0，dnbc 见
    //   temp\ov\sh\CameraFilterPackLegacy_Distortion_FishEye_p1.asm）
    //   d = uv-0.5, r = |d|, a = |_Distortion-0.5| * 22.214468
    //   k>0.5: uv' = 0.5 + normalize(d) * 0.5 * tan(r*a)/tan(a)
    //   k<0.5: uv' = 0.5 + normalize(d) * 0.5 * atan(r*a)/atan(a)   （反汇编用 atan 级数近似）
    //   _Distortion = SetFilter 的 fIntensity（Distortion_FishEye.Distortion = fIntensity）
    // Fisheye —— EXACT: temp\ov\sh\CameraFilterPackLegacy_Distortion_FishEye_p1.asm（ps_4_0）
    //   r0.xy = uv-0.5 ; r0.z = dot(r,r) ; r0.w = sqrt = r
    //   t = cb0[2].y - 0.5            (_Distortion，见 ffxSetFilterPlus.cs:147-149 Distortion = fIntensity)
    //   t > 0 :  K1 = 4.442894 , K2 = 2.221447 = K1/2
    //            dir = rsq(r²)*r0.xy ; A = tan(r*K1*t) ; B = tan(K2*t)
    //            uv' = 0.5 + dir*0.5*(A/B)
    //   t < 0 :  K1 = -44.42894 (= -4.442894*10)，K1b = -22.214468 (= K1/2)，
    //            同一套 atan 多项式近似（|z|>1 用 1.570796 - atan(1/z)）
    //            uv' = 0.5 + dir*0.5*(atan(r*K1*t)/atan(K1b*t))
    //   ⚠ 系数是 4.442894（旧代码错写成 22.214468，强 5 倍），且分母是 tan(t*K1/2) 不是 tan(t*K1)。
    //     用错系数时 tan 在 r∈[0,0.707] 内会跨极点 → 画面被折成同心圆弧（84.0 s 那圈巨大弧线）。
    // 6.276：门限改成"偏离中性点 0.5"才算——_Distortion=0.5 是恒等（t=0），
    //   而 _Distortion=0（谱面 intensity=0）是 t=-0.5 的枕形畸变，不能当"关"跳过
    //   （原版实测 I=0 帧 vs 基准 meanabs=68.50、I=50 帧逐字节相同）。
    if (abs(fisheye - 0.5) > 1e-6) {
        float2 d = uv - 0.5;
        float r = sqrt(dot(d, d));
        float t = fisheye - 0.5;
        float2 dir = d / max(r, 1e-6);
        if (abs(t) > 1e-6 && r >= 1e-6) {
            float ratio = 1.0;
            if (t > 0.0) {
                float k1 = 4.442894 * t;
                float num = tan(r * k1);
                float den = tan(k1 * 0.5);
                ratio = num / ((abs(den) < 1e-5) ? ((den < 0) ? -1e-5 : 1e-5) : den);
            } else {
                float k1 = -44.42894 * t;
                float k1b = -22.214468 * t;
                float num = atan(r * k1);
                float den = atan(k1b);
                ratio = num / ((abs(den) < 1e-5) ? ((den < 0) ? -1e-5 : 1e-5) : den);
            }
            uv = 0.5 + dir * 0.5 * ratio;
        }
    }

    // Waves —— wave_1.asm（ps_4_0）：
    //   r0.x = W-10 ; r0.yz = mad(_TimeX*(0,0.07,0.10), v.y) ⇒ r0.y = 0.07tx+v.y、r0.z = 0.10tx+v.y
    //   r0.x = (W-10)*r0.z ; r0.y = r0.y*W ; sincos r0.xy, null, r0.xyxx
    //   mad r0.x, r0.y, 0.009, 0.005*r0.x ; uv.x += r0.x
    // DXBC 的 sincos 只吃一个标量，两种读法都试过并用原版帧量化过：
    //   (a) dst.x=sin(src.x)、dst.y=cos(src.x)  → 单正弦 0.005sin(φ)+0.009cos(φ)，φ=(W-10)(0.1tx+v)
    //   (b) 分量各自 sincos → 0.005sin((W-10)(0.1tx+v)) + 0.009cos(W(0.07tx+v))
    // 原版 I=0/50/100 三帧实测 meanabs：单正弦 6.99/6.42/8.56，双项 4.92/5.44/7.39（原版自身 4.93/5.85/6.29）
    //   ⇒ 采用 (b)，与旧基线同结构；I=100 相位残差 1.1 级、I=50 0.4 级
    // 0≠off：W=0 时仍有位移（原版 I=0 段 meanabs=4.93），所以关闭态用 waves = -1（见 vfx.cpp init 注释）
    if (waves >= 0.0) {
        // 6.386：_TimeX 走真值口径（vfx.cpp waves_time = 首个 Waves 启用时刻起的启用时长，
        //   不含 +1；原版 t=13 ⇒ 5.006、t=17 ⇒ 8.003，见 docs 台账 6.353/6.386）
        float tx = waves_time;
        uv.x += 0.009 * cos(waves * (0.07 * tx + uv.y))
              + 0.005 * sin((waves - 10.0) * (0.10 * tx + uv.y));
    }

    // CameraFilterPack_TV_CompressionFX（EXACT 结构：temp\evidence\shaders\tv_compressionfx_1.asm:27-53）
    //   uv*vec4(24,19,38,14) → floor → *4 → *t12（t12 = floor(_TimeX*12)）
    //   seed = frac(sin(dot(t12*(2,1),(127.1,311.7)))*43758.546875)
    //   g1   = frac(sin(dot(4*f1*24? , …))) 两条网格：a=(4*floor(24u)*t12, 4*floor(19v)*t12)
    //                                        b=(4*floor(38u)*t12, 4*floor(14v)*t12)
    //   dx   = seed * g1³ * _Parasite * g2³ * 0.02；uv.x += dx（只有水平分量）
    if (comp_on > 0.5 && comp_par > 0.0) {
        float t12 = round(comp_time * 12.0);   // asm L30-31: round_ni(_TimeX*12)
        float4 fq = floor(uv.xyxy * float4(24.0, 19.0, 38.0, 14.0)) * (4.0 * t12);
        float seed = frac(sin(dot(float2(t12 * 2.0, t12), float2(127.1, 311.7))) * 43758.546875);
        float ga = dot(fq.xy, float2(127.1, 311.7));
        float gb = dot(fq.zw, float2(127.1, 311.7));
        float g1 = frac(sin(ga) * 43758.546875);
        float g2 = frac(sin(gb) * 43758.546875);
        float g1c = g1 * g1 * g1;
        float g2c = g2 * g2 * g2;
        uv.x += seed * g1c * comp_par * g2c * 0.02;
    }

    // 6.373：Glitch 的采样位移改在下方滤镜链里整体重做（真值 glitch1_p1_d.asm 有 YUV 域色差，
    //   不能只挪 uv）。这里不动 uv，保证 gScene 的基准采样不被旧近似污染。

    // Pixelate —— 真值 temp\evidence\shaders\pixel_pixelisation_1.asm:27-32
    //   ps: r0 = 512/_Pixelisation；r1 = floor(v0 * r0.x)；r0.xw = r1 / r0.x * (512/_SizeX,512/_SizeY)
    //       round_ni；r0.xy = r0.xw / (512/_SizeX,512/_SizeY)
    //   ⇒ 等价 uv = floor(uv * B) / B，B = 512/_Pixelisation（与 _SizeX/_SizeY 无关，二者在推导中抵消）
    //   真值 _Pixelisation = 4*fI（_SizeX=_SizeY=1）：I=50 → 2 → B=256；I=100 → 4 → B=128
    if (pixelate > 0.01) {
        float blocks = 128.0 / max(pixelate, 1e-4);
        uv = floor(uv * blocks) / blocks;
    }

    // 6.379：EXTRA_Rotation。plane=Background(BGMovingCam) 只转背景层；plane=Foreground(主相机 Camera)
    //   整幅转（前景 gScene 也走旋转 uv）。见台账 6.379 作用域真值。
    float2 uvR = ErotUv(uv);
    float2 uvF = (er_plane > 0.5) ? uvR : uv;
    float4 sc4 = gScene.Sample(gSamp, uvF);
    // 前景盖在背景层上（bg 是背景色 + bg 装饰）。未启用分层时 scene 是全不透明的，
    // 1-a = 0，这里等于原样返回 gScene，行为不变。
    // 6.453 路径2 分组多段：copy_mode 选链上靶——P3(9.0) 采 gWork2、P2(8.0) 采 gWork1、
    //   P4 末段(7.0) 采 gPost，其余（P1/单段/half/bloom）走 gScene 链。探针拓扑，mode0 不变。
    float3 col;
    if (copy_mode > 8.5) {
        col = gWork2.SampleLevel(gSamp, i.uv, 0.0).rgb;
    } else if (copy_mode > 7.5) {
        col = gWork1.SampleLevel(gSamp, i.uv, 0.0).rgb;
    } else if (copy_mode > 6.5 && copy_mode < 7.5) {
        col = gPost.SampleLevel(gSamp, i.uv, 0.0).rgb;
    } else if (src_mode > 0.5) {
        // 6.453 顺序链：输入 = 上一支的输出（已合成的画面），不再拼 bg、不再套 ER
        //   原版 Aberration 是一支独立 Blit（R 采 uv+(d,0)、B 采 uv-(0,d) 都从上游图取），
        //   所以链上必须在这里做，而不是落到下面 else 分支（那只服务旧的分段合并路径）。
        col = ((abs(aberration) > 1e-6 && !(chroma_on > 0.5 && chroma_a >= 0.0))
               ? SceneColAber(uv)
               : SceneColAt(uv));
    } else {
        col = ((abs(aberration) > 1e-6 && !(chroma_on > 0.5 && chroma_a >= 0.0))
               ? SceneColAber(uv)
               : (sc4.rgb + gSceneBg.Sample(gSamp, uvR).rgb * (1.0 - sc4.a)));
    }
    // 6.438：CameraFilterPack_Distortion_Heat（distortion_heat_01.asm，8 条指令）
    //   c = tex(uv) ; uv2 = uv + c.rg / _Distortion ; out = tex(uv2)
    if (heat_on > 0.5) {
        float2 uvh = i.uv;
        float3 ch = SceneColAt(uvh);
        // Unity 的 v 自下而上，我方 i.uv.y 自上而下 ⇒ g 分量要取反（同 FX_Mirror 的坑）
        col = SceneColAt(uvh + float2(ch.r, -ch.g) / max(heat_dis, 1e-6));
    }

    // 6.439：CameraFilterPack_Film_ColorPerfection（film_colorperfection_01.asm，13 条指令）
    //   r = c-0.5 ; r *= -20.197731 ; r = exp(r) ; r += 1 ; r = 1/r ; r = log(r)*_Value ; out = exp(r)
    if (fcp_on > 0.5) {
        float3 q = exp((col - 0.5) * -20.197731);
        q = 1.0 / (q + 1.0);
        q = exp(log(max(q, 1e-9)) * fcp_gamma);
        col = q;
    }

    // 6.440：CameraFilterPack_Distortion_BigFace（distortion_bigface_01.asm，14 条指令）
    //   p = uv-0.5 ; p *= (_Size/_Distortion) ; d = |p| ; p /= (1-d)*_Size ; out = tex(p+0.5)
    //   ⚠ 槽位实证：cb0[2].y=_Size(5)、cb0[2].z=_Distortion(2.5)，与 IL 里 SetFloat 的书写顺序相反
    //     （原版帧网格拟合 ratio=z/y=0.5、D=y=5，err 3.8；按 IL 顺序写成 z/y=2 整帧只剩中心一块黑）
    if (bf_on > 0.5 && bf_size > 1e-6) {
        float2 p = (i.uv - 0.5) * (bf_size / max(bf_dis, 1e-6));
        float d = length(p);
        float f = (1.0 - d) * bf_size;
        p = (abs(f) > 1e-6) ? (p / f) : float2(1e6, 1e6);
        col = SceneColAt(p + 0.5);
    }

    // 6.441：CameraFilterPack_Distortion_Lens（distortion_lens_01.asm，16 条指令）
    //   C = (0.5·CenterX+0.5, 0.5-0.5·CenterY) ; p = uv - C ; out = uv - normalize(p)·_Distortion·0.1
    //   径向奇对称 ⇒ 我方 y 向下时把 C.y 取镜像 (0.5+0.5·Cy) 结果等价
    if (lens_on > 0.5) {
        float2 c = float2(0.5 + 0.5 * lens_cx, 0.5 + 0.5 * lens_cy);
        float2 p = i.uv - c;
        float len = length(p);
        p = (len > 1e-6) ? (p / len) : float2(0.0, 0.0);
        col = SceneColAt(i.uv - p * lens_dis * 0.1);
    }

    // 6.442：CameraFilterPack_FX_Spot（fx_spot_01.asm，13 条指令）
    //   d = |(PositionX,PositionY) - uv| ; x = saturate((d-_Radius)·6.666667) ; out.rgb = tex.rgb·(1 - x²(3-2x))
    if (spot_on > 0.5) {
        // ⚠ center 是 Vector2 字段：谱面写不进去，ADOFAI 的 notFound 分支把它写成 (0,0)，
        //   不是 .ctor 的 (0.5,0.5)。Unity (0,0) = 左下角 ⇒ 我方（y 向下）为 (0,1)。
        float2 d = float2(0.0, 1.0) - i.uv;
        float dist = length(d);
        float x = saturate((dist - spot_r) * 6.666667);
        col *= (1.0 - x * x * (3.0 - 2.0 * x));
    }

    // 6.443：CameraFilterPack_TV_Videoflip（tv_videoflip_01.asm，7 条指令）
    //   y2 = v + _TimeX ; uv' = (u, y2 - round(y2)) —— frac 以 round 为基准 ⇒ 值域 [-0.5,0.5)
    //   Unity v 向上 / 我方 y 向下 ⇒ 折算到 i.uv.y 上等价于「向下平移 frac(_TimeX) 后再整体回绕」。
    //   ⚠ 采样是**回绕**而不是 clamp（原版实测 = base 竖向 roll 562px，T=8.48），故这里用 frac 显式回绕。
    if (tvflip_on > 0.5) {
        float ph = tvflip_time - floor(tvflip_time);
        float ysrc = i.uv.y + 1.0 - ph;
        ysrc = ysrc - floor(ysrc);
        col = SceneColAt(float2(i.uv.x, ysrc));
    }

    // 6.444：CameraFilterPack_Distortion_Flush（distortion_flush_01.asm，21 条指令）
    //   逐条照抄：f = signedFrac(0.1*_TimeX) ; phase = (f*10 + Value)*3*sqrt(sqrt(2)*(0.5-d))
    //   out = uv + 0.0625*cos(phase)*(p.x - p.y)（两分量同加）。Unity v 向上 ⇒ (px-py) 在我方为 (px+py)，y 分量取反
    if (flush_on > 0.5) {
        float f = flush_time * 0.1;
        f = f - trunc(f);
        float2 p = i.uv - 0.5;
        float d = length(p);
        float w = sqrt(1.414214 * (0.5 - d));
        float ph2 = (f * 10.0 + flush_value) * w * 3.0;
        float val = cos(ph2) * (p.x + p.y) * 0.0625;
        col = SceneColAt(float2(i.uv.x + val, i.uv.y - val));
    }

    // 6.446：CameraFilterPack_FX_Dot_Circle（fx_dot_circle_01.asm，20 条指令）
    //   n = round_z(Value)；t = uv*res；g = floor(t/n)（实测 floor，asm 写的是 round_ni）；
    //   c = g*n + n/2；|t-c| > n*0.375 输出黑，否则取格角 g*n 处的颜色。Value<1 时除零退化：原版整幅灰 0.5。
    if (dotc_on > 0.5) {
        float rw = 1.0 / inv_w;
        float rh = 1.0 / inv_h;
        float nn = floor(dotc_n + 0.5);
        if (nn < 1.0) {
            col = float3(0.5, 0.5, 0.5);
        } else {
            float2 t = float2(i.uv.x * rw, (1.0 - i.uv.y) * rh);
            float2 g = floor(t / nn);
            float2 c = g * nn + nn * 0.5;
            if (nn * 0.375 < length(t - c)) {
                col = float3(0.0, 0.0, 0.0);
            } else {
                col = SceneColAt(float2(g.x * nn / rw, 1.0 - g.y * nn / rh));
            }
        }
    }

    // 6.447：CameraFilterPack_Fly_Vision（fly_vision_01.asm，13 条指令）
    //   q = (uv-0.5)/_Value2 ; o1 = tex2D(t0,q) ; o2 = tex2D(t0,uv)
    //   k = _Value4*(1-o2.z) + o2.z ; off = (1-o1.y, o1.x)*k - uv
    //   uv' = _Value3*off + uv ; 最后取屏幕 t1
    if (fly_on > 0.5) {
        float2 uvU = float2(i.uv.x, 1.0 - i.uv.y);
        float2 q = (uvU - 0.5) / 1.0;   // 实测最优（0.25→766, 1.0→226, 3.3→288, 3.3+去v翻转→523）
        float4 o1 = gFly.Sample(gFlySamp, q);
        float4 o2 = gFly.Sample(gFlySamp, uvU);
        float k = fly_value4 * (1.0 - o2.z) + o2.z;
        float2 off = float2(1.0 - o1.y, o1.x) * k - uvU;
        float2 uv2 = fly_dist * off + uvU;   // 参数扫描：权重是 Distortion 不是 Fade
        col = SceneColAt(float2(uv2.x, 1.0 - uv2.y));
    }

    // 6.449：CameraFilterPack/FX_ZebraColor（zebracolor_01.asm，ps_4_0，11 条 SIMD 指令）
    //   CB0[4].x = _Value（.ctor 3）；CB0[5].xy = _ScreenResolution；其余槽位 asm 未引用。
    //   1) 以分辨率把 uv 还原成像素坐标 t0 = uv·res；2) t0.xy ·= cb0[3].xy（asm 未用 cb0[3]，
    //      我方 cb0[3] 恒为 (1,1)）；3) 色调角 h = atan2(r,g)，色相循环相位由 (r+g+b)/_Value 取整；
    //      色相/亮度两路 sincos 合成方向 d，dp2(d, t0) 得到像素条纹坐标；4) 条纹因子 f =
    //      0.5 - 0.5·sin(π·(dp2(d,t0)/res·_Value))；5) 颜色按 RGB 归一化方向 ×f 输出。
    if (zebra_on > 0.5) {
        float2 rw2 = float2(1.0 / inv_w, 1.0 / inv_h);
        float2 tp = float2(i.uv.x * rw2.x, (1.0 - i.uv.y) * rw2.y);
        float2 t0 = tp * float2(1.0, 1.0);   // cb0[3].xy：asm 未引用，取恒 1
        float3 s = col;
        float mx = max(abs(s.y), abs(s.x));
        float mn = min(abs(s.y), abs(s.x));
        float z = (mx > 1e-6) ? mn / mx : 0.0;
        float z2 = z * z;
        // asm 里 atan 多项式：f = z2·(z2·(z2·0.020835 - 0.085133) + 0.180141) - 0.330299；f·z - 0.0851...
        float f = z2 * (z2 * 0.020835 - 0.085133) + 0.180141;
        f = z2 * f - 0.330299;
        f = z2 * f + 0.999866;
        f = f * z - 2.0;
        f = f + 1.570796;
        float lt = abs(s.y) < abs(s.x) ? 1.0 : 0.0;
        f = f * lt;
        float h = z * f + f;
        h = h + (s.y < -s.y ? -1.570796 : 0.0);
        float minxy = min(s.y, s.x);
        float maxxy = max(s.y, s.x);
        float sign = ((minxy < -minxy) && (maxxy >= -maxxy)) ? -1.0 : 1.0;
        h = sign * h;
        h = h * zebra_value;
        h = h * 0.636620;
        h = floor(h + 0.5);                 // round_ni
        h = h * 3.141593;
        h = h / zebra_value;
        h = h + 1.570796;
        float ch = sin(h);                  // r2.x = sincos(x).x（sin）
        float cg = cos(h);                  // r3.x = sincos(x).y（cos）
        float2 d = float2(ch, cg);
        float hue = dot(d, t0);
        float lum = (s.y + s.x + s.z) * zebra_value;
        lum = lum * 0.333333;
        lum = floor(lum + 0.5);
        lum = lum / zebra_value;
        hue = hue * lum;
        hue = hue * 3.141593;
        float sinf = sin(hue);              // sincos null, r0.x, r0.x（取 sin）
        float stripe = 0.5 - 0.5 * sinf;
        float len = sqrt(dot(s, s));
        float3 nrm = len > 1e-6 ? s / len : s;
        col = nrm * stripe;
    }

    // 6.450/6.451：TV_WideScreenCircle / TV_WideScreenHV（vig_circle_1 / vig_hv_1.asm）
    //   Circle：r=sqrt(dx²+dy²)；t=saturate((r-Size)/(-Smooth))；s=1-(3-2t)t²；out=src·(1-s)
    //   HV：|dx|、|dy| 各算 smoothstep，s=sx+sy；out=src·(1-s)。cb0[4].xy=StretchX/Y（=1，ps 不读）
    if (vig_on > 0.5) {
        float2 d = i.uv - 0.5;
        float sm = -vig_smooth;
        float s;
        if (vig_kind < 0.5) {
            float r = sqrt(dot(d, d));
            float t = saturate((r - vig_size) / sm);
            s = 1.0 - (3.0 - 2.0 * t) * t * t;
        } else {
            float ax = abs(d.x), ay = abs(d.y);
            float tx = saturate((ax - vig_size) / sm);
            float ty = saturate((ay - vig_size) / sm);
            float sx = 1.0 - (3.0 - 2.0 * tx) * tx * tx;
            float sy = 1.0 - (3.0 - 2.0 * ty) * ty * ty;
            s = sx + sy;
        }
        col = col * (1.0 - s);
    }

    // 6.436：CameraFilterPack_Color_YUV（color_yuv_01.asm，44 行）
    //   U = -0.147R -0.289G +0.436B + _U ; Y = dot(rgb,0.299/0.587/0.114) + _Y ; V = 0.615R -0.515G -0.100B + _V
    //   out.z = U*2.032 + Y ; out.y = -(U*0.395 - Y)*... 见下（逐条照抄 asm）
    if (yuv_on > 0.5) {
        float3 s = col;
        float uu = -0.147 * s.r - 0.289 * s.g + 0.436 * s.b + yuv_u;
        float yy = dot(s, float3(0.299, 0.587, 0.114)) + yuv_y;
        float vv = 0.615 * s.r - 0.515 * s.g - 0.100 * s.b + yuv_v;
        float g1 = -uu * 0.395 + yy;      // r1.z（中间量）
        col = float3(vv * 1.140 + yy, -vv * 0.581 + g1, uu * 2.032 + yy);
    }

    // 6.437：CameraFilterPack_Colors_HSV（colors_hsv_01.asm，59 行）—— 逐条照抄 asm
    //   cb0[2].x=_HueShift(度)  .y=_Saturation  .z=_ValueBrightness
    if (hsv_on > 0.5) {
        float sn, cs;
        sincos(hsv_h * 0.01745329, sn, cs);
        float sv = hsv_s * hsv_v;
        float sz = sn * sv;      // r0.z
        float sc = cs * sv;      // r0.x
        float4 A = sz * float4(0.413, 0.300, 0.588, 0.886);   // r1
        float4 B = sz * float4(0.701, 0.587, 0.114, 0.299);   // r2
        float2 ayz = hsv_v * float2(0.299, 0.587) - A.yz;
        float2 axw = hsv_v * float2(0.587, 0.114) + float2(A.x, A.w);
        ayz.x = sc * 1.250 + ayz.x;
        ayz.y = -sc * 1.050 + ayz.y;
        ayz.x = ayz.x * col.r + ayz.y * col.g;
        float z1 = -sc * 0.203 + axw.y;
        float w1 =  sc * 0.035 + axw.x;
        float oZ = z1 * col.b + ayz.x;
        float by = hsv_v * 0.299 + B.x;
        float3 b1 = hsv_v * float3(0.587, 0.114, 0.299) - B.yzw;
        by = sc * 0.168 + by;
        float bz = sc * 0.330 + b1.x;
        by = by * col.r + bz * col.g;
        float bx13 = -sc * 0.497 + b1.y;    // r1.x
        float bz13 = -sc * 0.328 + b1.z;    // r1.z
        float bx = sc * 0.292 + b1.y;
        float oX = bx13 * col.b + by;
        float oY = w1 * col.g + col.r * bz13;
        oY = bx * col.b + oY;
        col = float3(oX, oY, oZ);
    }

    // 6.434：CameraFilterPack_FX_Mirror（fx_mirror.asm，无参数，35 行）
    //   mad uv → lt 0.5<uv → movc uv = 1-uv : uv ⇒ 逐轴四象限镜像。
    //   原版它是滤镜链里的一环；我方只在它单独出现时对齐（谱面里与其它滤镜同帧叠加的
    //   顺序仍需另证，但本支本身无参数、无状态）。
    if (mirror_on > 0.5) {
        //   ⚠ y 轴：Unity 的 uv.y 自下而上，我方 i.uv.y 自上而下 ⇒ 翻转条件相反
        //   （真值 temp\\mir 反查：输出左上象限 = 原图左下象限上下翻 ⇒ 源在 v<0.5 侧）
        float2 muv = i.uv;
        muv.x = (muv.x > 0.5) ? (1.0 - muv.x) : muv.x;
        muv.y = (muv.y < 0.5) ? (1.0 - muv.y) : muv.y;
        col = SceneColAt(muv);
    }

    // 6.435：CameraFilterPack_Colors_DarkColor（colors_darkcolor_01.asm，35 行）
    //   s = r+g+b ; out = lerp(src, src·s, cb0[2].y)   —— cb0[2].y = _Value2 = 组件字段 Colors
    if (dc_on > 0.5) {
        float sdc = col.r + col.g + col.b;
        col = lerp(col, col * sdc, dc_col);
    }

    // 调试哨兵 0.33：合成后立刻输出
    if (show_bloom > 0.32 && show_bloom < 0.34 && copy_mode < 6.5) return float4(saturate(col), 1.0);

    // 6.380：CameraFilterPack_Distortion_Dissipation（真值 temp\evidence\shaders\dissipation_ps.asm）
    //   inten = max(uv.y + 6·frac(_Value/3) - uv.x - 1, 0)²（_Value = diss_val；_TimeX 未读 ⇒ 静态）
    //   外环 i=1..9：ctr = p+0.5；内环 j=0..5：e = exp(j)，dv += (tex(e·ctr·0.001).xy - 0.5)/e
    //   p += inten·dv·0.01/i；p.y -= inten·0.003；acc += tex(p)；out = acc·0.1
    //   ⚠ 扭曲向量取的是采样的 **xy（r,g）** 两个分量（asm: add r4.xy, r4.xyxx, -0.5）。
    //   inten=0 时 p 完全不动 ⇒ 10 次同点采样平均 == 输入，短路输出 col（与原版数学等价）。
    if (diss_on > 0.5) {
        float inten = max(uv.y + 6.0 * frac(diss_val * 0.333333) - uv.x - 1.0, 0.0);
        inten *= inten;
        if (inten > 1e-6) {
            float2 p = uv;
            float3 acc = 0.0;
            [loop] for (int i = 1; i < 10; ++i) {
                float2 ctr = p + 0.5;
                float2 dv = 0.0;
                [loop] for (int j = 0; j < 6; ++j) {
                    float e = exp((float)j);
                    float3 s = SrcCol4(e * ctr * 0.001).rgb;
                    dv += (s.xy - 0.5) / e;
                }
                p += inten * dv * 0.01 / (float)i;
                p.y -= inten * 0.003;
                acc += SrcCol4(p).rgb;
            }
            col = acc * 0.1;
        } else {
            // asm 外层 9 次采样累加后 ÷10（acc·0.1）；inten=0 时 p 不动，9 次同点采样
            // ⇒ 输出 0.9·输入（恒等区也衰减，不是短路原样）。2026-12-18 复验：原版纯色块
            // orig/mine≈0.898–0.900，坐实此衰减。
            col *= 0.9;
        }
    }

    // 6.375：CameraFilterPack/AAA_Super_Computer（真值 temp\evidence\shaders\sc_ps.asm，ps_4_0 188 行）
    //   组件 IL（temp\evidence\il_dump.txt）：OnRenderImage 里 TimeX += deltaTime/4.0000、>100 归零，
    //   每帧 SetFloat(_TimeX/_Value=ShapeFormula/_Value2=Shape/_PositionX/_PositionY/_Radius/
    //   _BorderSize/_AlphaHexa/_SpotSize) + SetColor(_BorderColor) + SetVector(_ScreenResolution)，单次 Blit。
    //   反射层口径（探针实测 f: 全 0）：组件未初始化时谱面未传字段置 **0**（不取 ctor）；
    //   已接通 `_AlphaHexa`（cb0[6].x → uniform sc_alpha）：a=1−sc_alpha，=0 ⇒ 原图直通。
    //   ⚠ 其余槽位（ShapeFormula/Shape/Radius/BorderSize/SpotSize/BorderColor/center）RDEF 被 strip + 原版零启用，
    //   asm 槽位推断，下面写死的 ctor 量级常量仅非零路径待验；4.z=0.30(_Distortion props 默认)、
    //   5.xyz=(0,0.2,1)(_BorderColor)、6.w=0.77(_Radius)、7.x=1.0(_BorderSize)、9=_MainTex_ST=(1,1,0,0)。
    //   开关走 ws_flags bit8（CB 512 B 已满，不加槽位）。见台账 6.375。
    if (fmod(ws_flags, 512.0) > 255.5) {   // ws_flags bit8（float 值 256）
        float3 ssrc = col.rgb;
        float2 p  = uv - 0.5;
        float2 q  = p * 2.0;
        // 组件 IL：TimeX 从 1.0 起，每帧 TimeX += deltaTime/4 ⇒ shader 收到的时间 = 1 + t/4
        float  t  = time_sec * 0.25 + 1.0;

        float  A  = round(t * 1.3);
        float  B  = frac(t * 3048.656006);
        float  h0 = frac(sin(A) * 43758.546875);
        float  h1 = frac(sin(A + 1.0) * 43758.546875);
        float  H  = lerp(h0, h1, B) * 0.8 + 0.4;     // r1.w：0.4..1.2

        float acc = 0.0;      // r2.x
        float wgt = 0.6;      // r2.y
        float scl = 1.0;      // r2.z

        for (int it = 0; it < 3; ++it) {
            float2 r3xy = q * scl;
            float2 r3zw = round(q * scl + 5.0);
            float2 fqq  = frac(r3xy);

            // 第一层 3×3 搜索（种子 = r3zw / fqq）
            float2 bst = float2(8.0, 8.0);   // (min, prevMin)
            for (int ox = -1; ox <= 1; ++ox) {
                float fy = float(ox);
                float2 b2 = float2(8.0, 8.0);      // 每列重置（asm 82 行 mov r4.zw, r5.yz）
                for (int oy = -1; oy <= 1; ++oy) {
                    float fx = float(oy);
                    float2 d = float2(fx, fy) - fqq;
                    float2 cell = r3zw + float2(fx, fy);
                    float s1 = sin(dot(cell, float2(591.320007, 154.076996)) + t);
                    float c1 = cos(dot(cell, float2(391.320007, 49.077000)) + t);
                    float2 pt = float2(frac(s1), frac(c1)) * 0.30 + d;   // 4.z = _Distortion
                    float cheb = max(abs(pt.x), abs(pt.y));
                    if (cheb < b2.x) { b2.y = b2.x; b2.x = cheb; }       // 记 (min, second-min)
                }
                bst = b2;
            }
            float e1 = bst.y - bst.x * 1.0;          // 85 行：second − min·(4.y=1)

            // 第二层（仅 it>0）：88 行把种子换成 q*scl*0.5 + t
            float e2 = 0.0;
            if (it > 0) {
                float2 s2 = r3xy * 0.5 + t;
                float2 r4xy = round(s2 + 50.0);
                float2 r3x2 = frac(s2);
                float2 bst2 = float2(8.0, 8.0);
                for (int ox2 = -1; ox2 <= 1; ++ox2) {
                    float fy2 = float(ox2);
                    float2 b2b = float2(8.0, 8.0);
                    for (int oy2 = -1; oy2 <= 1; ++oy2) {
                        float fx2 = float(oy2);
                        float2 d2 = float2(fx2, fy2) - r3x2;
                        float2 cell2 = r4xy + float2(fx2, fy2);
                        float s3 = sin(dot(cell2, float2(591.320007, 154.076996)) + t);
                        float c3 = cos(dot(cell2, float2(391.320007, 49.077000)) + t);
                        float2 pt2 = float2(frac(s3), frac(c3)) * 0.30 + d2;
                        float cheb2 = max(abs(pt2.x), abs(pt2.y));
                        if (cheb2 < b2b.x) { b2b.y = b2b.x; b2b.x = cheb2; }
                    }
                    bst2 = b2b;
                }
                e2 = bst2.y - bst2.x * 1.0;          // 125 行

                // 126-136：两层边距各过一次"近似 smoothstep"再相乘平方
                float d1 = saturate(e1 * 10.0);
                float sm1 = 1.0 - (3.0 - 2.0 * d1) * d1 * d1;
                float d2 = saturate(e2 * 12.5);
                float sm2 = 1.5 - (3.0 - 2.0 * d2) * d2 * d2;
                float v = (sm1 * sm2) * (sm1 * sm2);
                acc = wgt * v + acc;
            }

            // 138-156：用第一层边距生成 0.1..5.6 的种子 → sin-hash → 与 H 混合后累加
            float d0 = saturate(e1 * 3.333333);
            float sm0 = 1.0 - (3.0 - 2.0 * d0) * d0 * d0;
            float seed = sm0 * 5.5 + 0.1;
            float si   = round(seed);
            float sx   = frac(frac(seed * 2345.120117) * (frac(sin(si + 1.0) * 43758.546875)
                            - frac(sin(si) * 43758.546875)) + frac(sin(si) * 43758.546875));
            float add = wgt * sx;
            acc = (it > 0) ? (add + acc) : (add * H + acc);   // 156 行 movc

            wgt *= 0.7;       // 157 行
            scl *= 3.0;
        }

        // 160-169：中心高斯衰减 + 指数提升 + 4.x
        float rad = length(q);
        float g = exp(-0.865617 * rad);
        g = acc * g;
        g = g * 1.2;
        g = exp(log(max(g, 1e-6)) * 2.5);
        g = g * 10.0;                     // cb0[4].x = _Value = ShapeFormula = 10.0（最终强度倍乘）

        // 170-179：半径掩码（cb0[7].x=_BorderSize=1.0 → 过渡宽度 0.15；cb0[6].w=_Radius=0.77）
        //   注意语义：掩码=1（半径内）⇒ 保持原图；掩码=0（半径外）⇒ 叠加特效色，即"外圈光效"
        float bw = 1.0 * 0.15;
        float dm = saturate((length(-q) - 0.77) / bw);
        dm = 1.0 - (3.0 - 2.0 * dm) * dm * dm;

        // 180-186：cb0[5].xxyz = (_BorderColor.r, _BorderColor.r, _BorderColor.g) = (0,0,0.20)
        //   （asm 就是 xxyz 取法，照抄；_BorderColor 由组件 SetColor 为 (0,0.2,1)）
        float3 cadd = g * float3(0.0, 0.0, 0.20) + ssrc;
        float3 cmix = dm * (ssrc - cadd) + cadd;
        float a = 1.0 - sc_alpha;          // cb0[6].x = _AlphaHexa；未传=0 ⇒ a=1 原图直通
        col = a * (ssrc - cmix) + cmix;
    }

    // 6.376：CameraFilterPack/Edge_Edge_filter（真值 temp\evidence\shaders\edge_p1.asm，ps_4_0 47 行）
    //   ps 全式：up/dn = t0(uv ± (0,1)/res)、rt/lf = t0(uv ± (1,0)/res)、c = t0(uv)
    //     g4 = |up−dn| + |rt−lf|（4 通道各自）
    //     len = sqrt(dp4(g4·0.5))   ← 含 alpha 通道
    //     o.rgb = c.rgb + len·cb0[4].xyz；o.a = c.a
    //   组件 IL（temp\evidence\edge_il.txt）：TimeX += deltaTime（**没有 /4**，且 TimeX 根本不进 ps)，每帧
    //     SetFloat(_TimeX/_RedAmplifier/_GreenAmplifier/_BlueAmplifier) + SetVector(_ScreenResolution)，单次 Blit。
    //   .ctor 只赋 TimeX=1.0、GreenAmplifier=2.0，Red 与 Blue 是 C# 字段默认 0.0 ⇒ amp=(0,2,0)，只在绿通道加边。
    //   与 Edge_Neon 是两支不同 shader：Neon 用 Sobel 幅值**替换**原图，这支是**加性**绿描边。
    //   开关走 ws_flags bit9（严格按位：floor(w/512) 的奇偶，避免与 bit0/1 的 fmod 写法互扰）。
    if (fmod(floor(ws_flags / 512.0 + 0.001), 2.0) > 0.5) {
        float2 tpx = float2(inv_w, inv_h);
        float4 edc = SrcCol4(uv);
        float4 edg = abs(SrcCol4(uv + float2(0.0,  tpx.y))
                       - SrcCol4(uv + float2(0.0, -tpx.y)))
                   + abs(SrcCol4(uv + float2( tpx.x, 0.0))
                       - SrcCol4(uv + float2(-tpx.x, 0.0)));
        float edl = length(edg * 0.5);
        col = edc.rgb + edl * float3(edge_amp_r, edge_amp_g, edge_amp_b);
    }

    // 6.376：CameraFilterPack/Color_Switching（真值 temp\evidence\shaders\cs_p1.asm，ps_4_0 47 行）
    //   ps 全式：uv = v0·ST；然后按 cb0[2].y（组件 int 字段 Color 经 `_Distortion` 传入）逐个比较
    //     ==0 → 原样；==1 → t0.xzyw(R,B,G)；==2 → t0.yzxw(G,B,R)；==3 → t0.yxzw(G,R,B)；
    //     ==4 → t0.zyxw(B,G,R)；==5 → t0.zxyw(B,R,G)；其余 → rgb=(1,1,1) 白。alpha 恒 1。
    //   组件 IL（temp\evidence\cs_il.txt）：每帧 SetFloat(_TimeX/_Distortion=Color) + SetVector(_ScreenResolution)，单次 Blit；
    //   .ctor 只给 TimeX=1.0、Color=1 ⇒ 缺省模式 1（谱面里 `"filter_Color": 1` 也是 1）。
    //   开关 bit10；模式在 ws_flags bits20..23（2^20 倍数，不扰动别的位段）。
    if (fmod(floor(ws_flags / 1024.0), 2.0) > 0.5) {
        float  cs_m = round(ws_flags / 1048576.0);
        float4 csc = SrcCol4(uv);
        float3 csr;
        if      (cs_m < 0.5) csr = csc.rgb;                                  // 0: (R,G,B)
        else if (cs_m < 1.5) csr = float3(csc.r, csc.b, csc.g);              // 1: (R,B,G)
        else if (cs_m < 2.5) csr = float3(csc.g, csc.b, csc.r);              // 2: (G,B,R)
        else if (cs_m < 3.5) csr = float3(csc.g, csc.r, csc.b);              // 3: (G,R,B)
        else if (cs_m < 4.5) csr = float3(csc.b, csc.g, csc.r);              // 4: (B,G,R)
        else if (cs_m < 5.5) csr = float3(csc.b, csc.r, csc.g);              // 5: (B,R,G)
        else                 csr = float3(1.0, 1.0, 1.0);                    // 其它: 白
        col = csr;
    }

    // 6.378：CameraFilterPack/Colors_RgbClamp（真值 temp\evidence\shaders\rgbclamp_p1.asm，ps_4_0 9 条指令）
    //   ps 全式：c = t0(uv)
    //     b = max(c.b, cb0[3].y=_Blue_Start)
    //     r = max(c.r, cb0[2].y=_Red_Start)   g = max(c.g, cb0[2].w=_Green_Start)
    //     r = min(r, cb0[2].z=_Red_End)       g = min(g, cb0[3].x=_Green_End)
    //     b = min(b, cb0[3].z=_Blue_End)
    //     rgb = max(rgb, cb0[3].w=_RGB_Start) rgb = min(rgb, cb0[4].x=_RGB_End)
    //   ⇒ 逐通道 [Start,End] 钳制 → 整体 [RGB_Start,RGB_End] 钳制 → alpha 直通。
    //   组件 IL（temp\evidence\rgbclamp_il.txt）：TimeX += deltaTime（>100 归零，ps 不引用 ⇒ 静态），
    //     每帧 SetFloat(_Value.._Value8)+SetVector(_ScreenResolution)，单次 Blit；.ctor 只赋 End 全 1.0、
    //     Start 全 0 ⇒ 缺省 [0,1] 恒等。谱面 filter_* 是百分比 0..100，vfx 侧已 /100。
    //   注意 max 全做在 min 之前、整体钳制在最后，必须照 asm 顺序，不能"化简"。
    // 6.381：CameraFilterPack_Colors_Adjust_FullColors（真值 colors_adjust_fullcolors_ps.asm）
    //   o.r = dot(c, _Red_*) + _Red_C；o.g = dot(c, _Green_*) + _Green_C；o.b = dot(c, _Blue_*) + _Blue_C
    //   纯逐像素（无邻域），直接作用在滤镜链当前 col 上；组件 IL 每个参数 /100，vfx 侧已换算。
    if (fc_on > 0.5) {
        float3 fcc = col;
        float3 fco;
        fco.r = dot(fcc, float3(fc_rr, fc_rg, fc_rb)) + fc_cr;
        fco.g = dot(fcc, float3(fc_gr, fc_gg, fc_gb)) + fc_cg;
        fco.b = dot(fcc, float3(fc_br, fc_bg, fc_bb)) + fc_cb;
        col = fco;
    }

    if (rgbc_on > 0.5) {
        float3 rc = SrcCol4(uv).rgb;
        rc.r = max(rc.r, rgbc_r0); rc.g = max(rc.g, rgbc_g0); rc.b = max(rc.b, rgbc_b0);
        rc.r = min(rc.r, rgbc_r1); rc.g = min(rc.g, rgbc_g1); rc.b = min(rc.b, rgbc_b1);
        rc = max(rc, rgbc_s0);
        rc = min(rc, rgbc_s1);
        col = rc;
    }

    // 6.382：CameraFilterPack_Gradients_ElectricGradient（真值 gradients_electricgradient_ps.asm）
    //   v = lum + Switch·(1-2lum)；x = saturate((v-0.6)·3.3333)；s = x²(3-2x)；
    //   tgt = (saturate(8v-6.3), saturate(s²), saturate(1.7v³))；out = c + Fade·(tgt-c)。
    //   ⚠ G 通道是 s² 再 saturate（asm: mul r1.y, r1.x, r1.x 作用在 s 上），不是 smoothstep 本身。
    if (eg_on > 0.5) {
        float3 egc = col;
        float egL = dot(egc, float3(0.2126, 0.7152, 0.0722));
        float egV = egL + eg_switch * (1.0 - 2.0 * egL);
        float egX = saturate((egV - 0.6) * 3.333334);
        float egS = egX * egX * (3.0 - 2.0 * egX);
        float3 egt = float3(saturate(egV * 8.0 - 6.3), saturate(egS * egS),
                            saturate(egV * egV * egV * 1.7));
        col = egc + eg_fade * (egt - egc);
    }

    // 6.176 两段后处理：第一段（copy_mode 6）跑完 Blur→滤镜→Arcade→Glow 就落 post_rt_，
    //   第二段（copy_mode 7）从 gPost 起，只补 bloom→黑边→TV 噪声。
    //   这样 bloom 的源是「已衰减前的完整滤镜画面」，与 VideoBloom 在滤镜链末端的语义一致。
    if (copy_mode > 6.5 && copy_mode < 7.5) {
        // 路径2 探针：回采型段（Chroma2 / Dream2）挪到末段，邻域采 gPost（首段链结果），
        //   替代首段恒采原始 gScene，避免回采覆盖上游灰度/模糊。单段模式(copy0)不走此块。
        //   P2(8.0)/P3(9.0) 被区间排除；新 P4=7.2 只跑 Chroma2，DD2 归 P2。
        if (chroma_on > 0.5 && chroma_a >= 0.0) {
            float zoomf = 1.0 + chroma_zoom * (sin(0.1 * time_sec * chroma_speed) * 0.1 - 0.1);
            float2 q = uv + chroma_fade * (uv - 0.5) * (zoomf - 1.0);
            float d = abs(q.x - 0.5) * chroma_a;
            float off = 0.019 * d;
            float3 c0 = col;
            float rr = PostColAt(clamp(float2(q.x + off, q.y), 0.0, 1.0)).r;
            float bb = PostColAt(clamp(float2(q.x - off, q.y), 0.0, 1.0)).b;
            col.r = c0.r + chroma_fade * (rr - c0.r);
            col.b = c0.b + chroma_fade * (bb - c0.b);
        }
        if (dd2_on > 0.5 && copy_mode < 7.1) {
            float T = dd2_time;
            float su = i.uv.x * dd2_speed + dd2_dist * T;
            float sv = i.uv.y * dd2_speed + dd2_dist * T;
            float aa = 1.0 + 0.5 * cos(su);
            float db = 1.0 + 0.5 * sin(sv);
            float rx = aa + cos(db);
            float ry = sin(aa) + db;
            float2 uv2 = float2(i.uv.x + 0.02 * rx, i.uv.y + 0.02 * ry) * 0.9;
            col = PostColAt(uv2);
        }
        // 6.251：结构改按「分段实测反解」定稿。
        //   原版同段两帧 A/B（86.746 bloom 开 / 86.810 bloom 关，同一 arcade 相位）：
        //     y=150 内部 开 (7,21,7) G/R=3.0 ｜ 关 (11,13,11) G/R=1.18（≈2.94/2.66 的 arcade 本体）
        //     x=120 边框 开 (4,4,4) ｜ 关 (4,4,4)  ⇒ bloom 只存在于遮罩内、且被 m 硬切
        //   ⇒ 目标 = c0×gain×m（**不含 sc**），加回时不再乘 m，只把 base 补上 sc。
        //   反解校验：我方 ARCSCALE=1 时 base R=6.8（原版 7 ✓）、T=7.3/255（因含 sc≈0.4），
        //     去掉 sc 后 T=18.3/255 ⇒ bloom=0.71×0.072=13.0/255 ⇒ G/R=(6.8+13)/6.8=2.9 ≈ 原版 3.0 ✓
        if (arcade_on > 0.5 && arcade_d > 0.5) {
            float2 duv2 = (uv - 0.5) * 2.2;
            float wx2 = duv2.x * (1.0 + duv2.y * 0.2 * (duv2.y * 0.2));
            float wy2 = duv2.y * (1.0 + wx2 * 0.25 * (wx2 * 0.25));
            float2 wuv2 = float2(wx2, wy2) * 0.5 + 0.5;
            wuv2 = wuv2 * 0.92 + 0.04;
            float2 auv2 = saturate(uv + (wuv2 - uv) * saturate(arcade_d));
            float sc2 = cos(arcade_time * 3.5) * 0.35 + 0.35;
            sc2 = pow(max(sc2, 1e-4), 1.7) * 0.7 + 0.4;
            sc2 *= 1.0 + 0.01 * sin(arcade_time * 110.0);
            col *= sc2;   // base 补扫描线；bloom 不跟 sc（否则绿雾会带横条）
        }
        col = AddBloom(col, uv, float2(inv_w, inv_h));
    }
    //  0.48：cm7 段收尾处的 col（判断是不是这一段把 gPost 换掉了）
    if (show_bloom > 0.47 && show_bloom < 0.49) return float4(saturate(col), 1.0);
    if (copy_mode < 6.1 || copy_mode > 8.5) {

    // Blur（原版 CameraFilterPack_Blur_Movie / GaussianBlur / Blur_Radial 的合并近似）
    // 原版 Blur_Movie 的 filter_Radius 可以到 200000，等于把整屏糊成一团；这里按强度分两圈取样。
    float blur_mode = floor(fmod(ws_flags, 32.0) / 8.0);
    // CameraMotionBlur（原版 filterType=Reconstruction；不是高斯，优先级高于旧的 blur 近似）
    if (mb_on > 0.5) {
        col = MbColor(uv, col);
    } else if (blur_mode > 1.5 && abs(blur) > 0.0001) {
        // SRC: CameraFilterPack/Blur_Radial_Fast (radial_fast_0_1.dxbc)
        float2 rcen = float2(blur_tex_x, 1.0 - blur_tex_y);
        float2 rd = uv - rcen;
        float3 rsum = col;
        [unroll] for (int ri = 1; ri <= 7; ++ri) {
            float2 ruv = saturate(rcen + rd * (1.0 + float(ri) * 0.15 * blur));
            rsum += SceneColAt(ruv);
        }
        col = rsum * 0.125;
    } else if (blur_mode > 0.5 && blur_mode < 1.5 && blur_tex_x > 0.0) {
        // 门控用"组件开着"（blur_tex_x 只在 build_pc 的 Blur_Movie 块里被填），
        //   不能用 blur（= filter_val[Blur]，那是 legacy Blurry 的 _Amount，vfx.cpp 对 Movie 事件会清零）：
        //   旧条件 blur>0.01 让 Movie 分支永远进不来（E044）。
        // SRC: CameraFilterPack/Blur_Movie 的 ps_4_0（temp\ov\sh\blur_movie_ps.dxbc）+ IL OnRenderImage
        // ---- CameraFilterPack_Blur_Movie：按反编译的 ps_4_0 逐指令复刻 ----
        // 原 shader：11x11 双环（i+j, i-j）取样，权重 w_c = 1 + gain*c_c^3（逐通道），
        // 输出 = sum(c*w)/sum(w)。参数来自类字段：_Radius=Radius/FastFilter、_Factor=Factor，
        // 且整个 pass 在 1/FastFilter 分辨率上做（见 IL 的 RenderTexture.GetTemporary）。
        float3 acc = float3(0.0, 0.0, 0.0);
        float3 wsumc = float3(0.0, 0.0, 0.0);
        float gain = blur_gain;
        [loop] for (int i = -5; i <= 5; ++i) {
            [loop] for (int j = -5; j <= 5; ++j) {
                float2 off = float2(float(i + j) * blur_tex_x, float(i - j) * blur_tex_y) * blur_step;
                // 必须显式 clamp：Radius 极大时 off 会跨出好几屏，一旦采样器 wrap 就把整帧
                // 复制成一格格的网格（intro t=3 曾因此出现满屏 8×8 日期）。原版 Blit 用 Clamp。
                float2 suv = clamp(uv + off, float2(0.0, 0.0), float2(1.0, 1.0));
                float3 c = (fmod(ws_flags, 8.0) > 3.5) ? gBlur.SampleLevel(gSamp, suv, 0.0).rgb
                                                         : ((copy_mode > 8.5) ? gWork2.SampleLevel(gSamp, suv, 0.0).rgb
                                                                              : SceneColAt(suv));
                float3 c2 = c * c;
                float3 w = c2 * c * gain + 1.0;
                acc += c * w;
                wsumc += w;
            }
        }
        col = acc / max(wsumc, float3(1e-4, 1e-4, 1e-4));
    } else if (blur_amt > 0.001 || blur_gauss > 0.001 || focus_tmax > 0.001) {
        // SRC: temp\evidence\shaders\blur_blurry_1.asm / blur_gaussianblur_1.asm / blur_focus_1.asm
        // 6.354：三支 Legacy Blur 各按各的指令复刻，不再共用 8+8 点近似（此前原版
        //   4.25/5.99/14.27 我方全 8.37 的根因）。三者是三个独立组件，原版各跑一趟；
        //   这里按 Blurry → Gaussian → Focus 的优先级只吃一支（同时开启的组合见台账开放项）。
        float2 txl = float2(inv_w, inv_h);
        if (blur_amt > 0.001) {
            // Blur_Blurry：3×3 核 [[1,2,1],[2,4,2],[1,2,1]]/16，采样步长 = _Amount 像素
            //   （asm: r0.xy = (1/_ScreenResolution) * _Amount；末行 mul o0, 0.0625）
            float3 acc = float3(0.0, 0.0, 0.0);
            [unroll] for (int bi = -1; bi <= 1; ++bi) {
                [unroll] for (int bj = -1; bj <= 1; ++bj) {
                    float wi = (bi == 0) ? 2.0 : 1.0;
                    float wj = (bj == 0) ? 2.0 : 1.0;
                    acc += SceneColAt(uv + txl * float2(float(bj), float(bi)) * blur_amt) * (wi * wj);
                }
            }
            col = acc * 0.0625;
        } else if (blur_gauss > 0.001) {
            // Blur_GaussianBlur：两趟可分离 5-tap（中心 + ±d + ±2d，各 0.2，d = Size 像素）
            //   合成后等价 5×5 权重 0.04；原始两趟顺序不影响卷积结果
            float3 acc = float3(0.0, 0.0, 0.0);
            [unroll] for (int gi = -2; gi <= 2; ++gi) {
                [unroll] for (int gj = -2; gj <= 2; ++gj) {
                    acc += SceneColAt(uv + txl * float2(float(gj), float(gi)) * blur_gauss) * 0.04;
                }
            }
            col = acc;
        } else {
            // Blur_Focus：sd = uv - (0.5*Center + 0.5)（CenterX/Y=0 ⇒ 屏幕中心），
            //   采样点 = uv + sd²*sd*(i/_Circle)，i 从 0 起步长 0.2 直到 _Size，_Circle = _Eyes = 2
            //   ⇒ t = k*0.1，k = 0..taps-1；taps = ceil(5*fIntensity)（原版 7 个强度点反解实测）
            float2 sd = uv - 0.5;
            float sd2 = dot(sd, sd);
            float3 acc = float3(0.0, 0.0, 0.0);
            float cnt = 0.0;
            [loop] for (int fk = 0; fk < 32; ++fk) {
                if (float(fk) >= focus_n) break;
                float ft = 0.1 * float(fk);
                if (ft > focus_tmax + 1e-5) break;
                acc += SceneColAt(uv + sd2 * sd * ft);
                cnt += 1.0;
            }
            col = acc / max(cnt, 1.0);
        }
    }
    // SRC: CameraFilterPack/Blur_Radial (blur_radial_1.asm, 16-tap, i*0.075*Intensity, *0.0625)
    if (abs(rad16_int) > 0.0001) {
        float2 rcen = float2(rad16_mx, 1.0 - rad16_my);
        float2 rd = uv - rcen;
        float3 rsum = col;
        [unroll] for (int ri = 1; ri <= 15; ++ri) {
            float2 ruv = saturate(rcen + rd * (1.0 + float(ri) * 0.075 * rad16_int));
            rsum += SceneColAt(ruv);
        }
        col = rsum * 0.0625;
    }

    // CameraFilterPack_Sharpen_Sharpen（EXACT：temp\evidence\shaders\sharpen_sharpen_1.asm:27-54）
    //   r1.y = _Value2 / _ScreenResolution.x  ⇒ 采样偏移（asm 只除宽，垂直方向用同一标量）
    //   5 点：中心 + (±off,0) + (0,±off)；out = clamp(c*(1+9*V) - 1.8*V*sum5, min5, max5)
    //   真值：_Value 恒 4.000、_Value2 = fIntensity（组件实测 0.000/0.500/1.000）
    if (sharpen_on > 0.5) {
        float soff = sharpen_off * inv_w;
        float3 sc0 = col;
        float3 sh1 = SceneColAt(uv + float2(soff, 0.0));
        float3 sh2 = SceneColAt(uv + float2(0.0, soff));
        float3 sh3 = SceneColAt(uv - float2(soff, 0.0));
        float3 sh4 = SceneColAt(uv - float2(0.0, soff));
        float3 sum5 = sc0 + sh1 + sh2 + sh3 + sh4;
        float3 mn5 = min(min(min(sc0, sh1), min(sh2, sh3)), sh4);
        float3 mx5 = max(max(max(sc0, sh1), max(sh2, sh3)), sh4);
        col = clamp(sc0 * (1.0 + 9.0 * sharpen_amt) - 1.8 * sharpen_amt * sum5, mn5, mx5);
    }

    // CameraFilterPack_Edge_Neon（EXACT：temp\evidence\shaders\edge_neon_1.asm:27-56）
    //   s = 1/(_EdgeWeight*100)（UV，两轴同一标量；_EdgeWeight 恒 7.500 ⇒ 1/750）
    //   8 点 = 3×3 去中心；gx = 左列(1,2,1) - 右列(1,2,1)；gy = 上行(1,2,1) - 下行(1,2,1)
    //   o = sqrt(gx² + gy²)（逐通道）⇒ 输出整屏只剩边缘，原画面被替换
    if (neon_on > 0.5) {
        float ns = 1.0 / (100.0 * 7.5);
        float2 nuv = float2(ns, ns);
        float3 ntl = SceneColAt(uv + float2(-nuv.x,  nuv.y));
        float3 ntc = SceneColAt(uv + float2( 0.0,    nuv.y));
        float3 ntr = SceneColAt(uv + float2( nuv.x,  nuv.y));
        float3 nml = SceneColAt(uv + float2(-nuv.x,  0.0));
        float3 nmr = SceneColAt(uv + float2( nuv.x,  0.0));
        float3 nbl = SceneColAt(uv + float2(-nuv.x, -nuv.y));
        float3 nbc = SceneColAt(uv + float2( 0.0,   -nuv.y));
        float3 nbr = SceneColAt(uv + float2( nuv.x, -nuv.y));
        float3 ngx = (ntl + 2.0 * nml + nbl) - (ntr + 2.0 * nmr + nbr);
        float3 ngy = (ntl + 2.0 * ntc + ntr) - (nbl + 2.0 * nbc + nbr);
        col = sqrt(ngx * ngx + ngy * ngy);
    }

    // CameraFilterPackLegacy_TV_LED（EXACT：temp\evidence\shaders\tv_led_1.asm:27-58）
    //   _Size = RoundToInt(5*fI)（grid 周期实测 0/2/5 px）；_Distortion 恒 1.000 且 shader 未引用 ⇒ 只有开关
    //   网格按**像素**对齐：cellOrg = floor(pos/sz)*sz，整格取 cellOrg 处的颜色（子像素不做平均）
    //   子格三段 (off.x < sz/3 只留 R；< 2sz/3 只留 G；其余只留 B)
    //   o = (c + gated) - 0.2 + 0.2*alpha，alpha = 0.5*min(1, sin(6*y_px + 5.6*_TimeX) + 1.25)
    if (led_on > 0.5) {
        float2 lres = float2(1.0 / inv_w, 1.0 / inv_h);
        // 6.391：按 temp\evidence\shaders\tv_led_1.asm 逐条落码
        //   L29  r0 = v0.xy * _ScreenResolution.xy            ⇒ 像素坐标
        //   L30/L33/L34/L35/L36  r = round_ni(pos/Size)*Size/res ⇒ 格中心 = k·Size（round 语义，
        //        即格子覆盖 [k·Size−Size/2, k·Size+Size/2)，与 floor 语义差半格 ⇒ 之前「1 格相位残差」的根因）
        //   L37-38 f = frac_signed(pos/Size)*Size               ⇒ 格内偏移 0..Size
        //   L39-40/L53 f.x < Size/3 → 只留 R；< 2Size/3 → 留 G,B —— 注意中段是 (0, G, B) 不是只留 G
        //   L41/L54 f.y < Size 恒真（f.y∈[0,Size)）⇒ 掩码恒开
        //   L42-46 alpha = 0.5·min(1, sin(6·y_px + 5.6·_Size) + 1.25)  —— **不含时间项**
        //   L56-58 o = (c + gated) − 0.2 + 0.2·alpha（asm 的 r1=r0−0.2、r0=r0−r1 恒等于 0.2）
        //   旧实现的两处观感参数（2.8·_TimeX 时间项、+5.05 常数、floor 格划分）在本轮全部删除。
        float2 lposc = uv * lres;
        float sz = led_size;
        float3 lc;
        float3 gated = float3(0.0, 0.0, 0.0);
        if (sz >= 0.5) {
            // 注意 asm 的两个坐标是**不同基准**：采样点用 round_ni(pos/sz)*sz，而通道选择用
            // frac(pos/sz)*sz（相对 floor）。frac>0.5 时二者差一格 —— 这是原版行为，照抄。
            float2 lq    = lposc / sz;
            float2 cellc = round(lq) * sz;
            lc = SceneColAt(cellc / lres);
            float2 loff = frac(lq) * sz;
            float th1 = sz / 3.0;
            float th2 = 2.0 * sz / 3.0;
            // 三段各只留一个通道（asm L47-53 的 movc 链：r1.yz 第二分支取 r0.yz，而 r0.z 恒为
            //   L28 写入的 0 ⇒ 中段只剩 G；随后 movc r1.xyz 的第一分支用 r4=(r3.x,0,0) 只留 R）
            if (loff.x < th1) gated = float3(lc.x, 0.0, 0.0);
            else if (loff.x < th2) gated = float3(0.0, lc.y, 0.0);
            else gated = float3(0.0, 0.0, lc.z);
        } else {
            lc = SceneColAt(float2(0.0, 0.0));
        }
        // 扫描线相位：asm L39-42 = 6·y_px + 5.6·cb0[2].x。实测同强度 t=13/14.5/15 三帧条纹相位
        //   仅差 0.04/0.17 rad（≈1 px），与 5.6·_TimeX 应产生的 5.6 rad/s 完全不符 ⇒ 该项无时间成分，
        //   cb0[2].x 与 cb0[2].z 同为 _Size。旧实现的 2.8·_TimeX + 5.05 是反解出的观感参数，已删除。
        float lphase = 6.0 * lposc.y + 5.6 * sz;
        float lalpha = 0.5 * min(1.0, sin(lphase) + 1.25);
        col = (lc + gated) - 0.2 + lalpha * 0.2;
    }

    // CameraFilterPack_Light_Water2（EXACT：temp\evidence\shaders\light_water2_1.asm:27-115，共 116 行）
    //   组件 IL（temp\evidence\lightwater_il.txt:166-237）：每帧 SetFloat(_TimeX / _Value=Speed /
    //   _Value2=Speed_X / _Value3=Speed_Y / _Value4=Intensity)，Speed 三兄弟是 .ctor 默认
    //   0.2/0.2/0.3（SetFilter 只写 Intensity=2.4·fI）。_TimeX 见 vfx.cpp 的 lw_acc_ns。
    //   结构：三趟各 8 次旋转叠加 → c0/c1/c2 三个余弦；第二趟 x+8.53、第三趟 y+8.53 只用来
    //   去相关；u=(c0−c1)/120、w=(c0−c2)/120，b = 1+700·u·w，
    //   输出 = (u>0.012 && w>0.012 ? b^((w−0.012)(u−0.012)·2e5) : b) · tex(uv + 2(u,w))。
    if (lw_on > 0.5 && lw_inten > 0.0) {
        float lT = lwater_time * 1.3;                 // r0.x = _TimeX * 1.3
        const float S  = 0.2;                          // _Value = Speed
        const float SX = 0.2;                          // _Value2 = Speed_X
        const float SY = 0.3;                          // _Value3 = Speed_Y
        float bY = lT * SX;                            // r0.y = lT·Speed_X
        float bZ = lT * SY;                            // r0.z = lT·Speed_Y
        float c0, c1, c2;
        {
            float acc = 0.0;
            [unroll] for (int i = 0; i < 8; ++i) {
                float a  = float(i) * 0.897598;
                float sy = sin(a), cy = cos(a);
                float p  = lT * cy * S + bY + uv.x;
                float q  = uv.y - (lT * sy * S - bZ);
                acc += cos(6.0 * (p * cy - sy * q)) * lw_inten;
            }
            c0 = cos(acc);
        }
        {
            float X0 = uv.x + 8.53;
            float acc = 0.0;
            [unroll] for (int i = 0; i < 8; ++i) {
                float a  = float(i) * 0.897598;
                float sy = sin(a), cy = cos(a);
                float p  = X0 + (lT * cy * S + bY);
                float q  = uv.y - (lT * sy * S - bZ);
                acc += cos(6.0 * (p * cy - sy * q)) * lw_inten;
            }
            c1 = cos(acc);
        }
        {
            float Y0 = uv.y + 8.53;
            float acc = 0.0;
            [unroll] for (int i = 0; i < 8; ++i) {
                float a  = float(i) * 0.897598;
                float sy = sin(a), cy = cos(a);
                float p  = (lT * cy * S + bY) + uv.x;
                float q  = Y0 - (lT * sy * S - bZ);
                acc += cos(6.0 * (p * cy - sy * q)) * lw_inten;
            }
            c2 = cos(acc);
        }
        float lwU = (c0 - c1) * 0.008333;              // /120
        float lwW = (c0 - c2) * 0.008333;              // /120
        float2 lwUv = uv + float2(lwU, lwW) * 2.0;     // 0.016667 = 1/60
        float lb = 1.0 + 700.0 * lwU * lwW;
        float lval;
        if (lwU > 0.012 && lwW > 0.012) {
            lval = exp(log(lb) * ((lwW - 0.012) * (lwU - 0.012) * 200000.0));
        } else {
            lval = lb;
        }
        col = lval * SceneColAt(clamp(lwUv, 0.0, 1.0));
    }

    // 6.395：CameraFilterPackLegacy_FX_Funk —— 逐行翻译 temp\rdc\ps\funk_398.asm（ps_4_0，27-53 行）
    //   s0 = sin(T*2.704406 + 1.099609 + v.x*7.5)      // 27 + 29 行
    //   s1 = sin(T*2.124281 + 0.455078 - v.x*10.0)     // 27 + 28 行
    //   s2 = sin(T*2.704406 + 1.099609)                // 29 行 mad r0.xzw, v0.xxyy, (7.5,0,5,12.5), r0.xxzw
    //        ⇒ dst.z = v.x*0.0 + r0.x(旧) = T*2.704406 + 1.099609（与 s0 同相位、无空间项）
    //   s3 = sin(T*2.439938 + 610.460938 + v.y*5.0)    // 27 + 29 行（常量第 3 位 5.0 → r0.w）
    //   h  = frac((s0+s1+s2+s3 + 4.0) * 0.25)          // 31-36 行
    //   lum= dot(tex(v0).xzy, (0.2,0.2,0.4)) = 0.2R + 0.2B + 0.4G   // 37-38 行
    //   h  = sign(h+lum) * frac(|h+lum|)               // 39-42 行
    //   输出 = hue2rgb(S=V=1) 逐分支照抄 43-53 行，alpha 恒 1、不看源色。
    if (funk_on > 0.5) {
        float fT  = funk_time;
        float fvx = uv.x;
        float fvy = 1.0 - uv.y;  // 29 行 r0.xxzw 的 src2 取到 r0.x(旧) ⇒ s2 无 v.x；v.y 取 D3D uv（实测此向与原版一致）
        // 29 行 mad r0.xzw, v0.xxyy, l(7.5, 0, 5.0, 12.5), r0.xxzw
        //   DXBC 的 swizzle/writemask 按**分量名**配对：dst.x←src0.x(v.x)·7.5、dst.z←src0.y→取 .xxyy 的 v.y·5.0、
        //   dst.w←src0.y→v.y·12.5。imm 第 2 位 0.0 对位 .x 分量、不参与。
        //   （6.397 先用原版真输入 RT + 真输出 RT 做逐像素模拟判定：本方案 MAE 0.08，位次语义方案 126+，据此定案。）
        float fS0 = sin(fT * 2.704406 + 1.099609 + fvx * 7.5);
        float fS1 = sin(fT * 2.124281 + 0.455078 - fvx * 10.0);
        float fS2 = sin(fT * 1.902469 + 8.447266 + fvy * 5.0);
        float fS3 = sin(fT * 2.439938 + 610.460938 + fvy * 12.5);
        float fH  = frac((fS0 + fS1 + fS2 + fS3 + 4.0) * 0.25);
        float3 fSrc = SceneColAt(uv);
        float fLum = fSrc.r * 0.2 + fSrc.g * 0.4 + fSrc.b * 0.2;
        float fx   = fH + fLum;
        float fhh  = (fx >= 0.0) ? frac(fx) : -frac(-fx);
        float fh6  = fhh * 6.0;
        // 45 行 lt r0.zw, r0.xxxx, l(0.0, 0.0, 0.333333, 0.666667)：与 29 行同规则，swizzle 按名配对
        //   ⇒ r0.z = (h < 0.333333)、r0.w = (h < 0.666667)（已由逐像素模拟 0.08 定案，改回原阈值）
        float fR   = saturate(2.0 - fh6) + saturate(fh6 - 4.0);            // 46-48 / 51 行
        float fG   = (fhh < 0.3333333) ? saturate(fh6) : saturate(4.0 - fh6);  // 44 / 52 行
        float fB   = (fhh < 0.6666667) ? saturate(fh6 - 2.0) : min(6.0 - fh6, 1.0);  // 47 / 49-50 行
        col = float3(fR, fG, fB);
    }

    // 6.397：CameraFilterPackLegacy_TV_80（EightiesTV）—— 逐行翻译 temp\rdc\ps\e80_398.asm（ps_4_0，27-81 行）
    //   本版依据：同帧真输入 RT（e80in_2D_Render_Target_6422）+ 同帧 CB（cb0[2].x=_TimeX=7.93595）
    //   + 同帧 backbuffer（e80bb_460），逐行模拟对 backbuffer 翻转后 MAE 2.02 定案。
    //   w  = sin(31v.y + 0.33T + 0.30) · sin(0.70T + 29v.y) · sin(0.30T + 21v.y)   // 27-34 行（旧版把后两项配错并乘了 sin(0)）
    //   p1 = (v.x + 0.0017w + 0.001, v.y + 0.001)      // 35-37 / 40-42 行
    //   p2 = ((0.0017w + 0.025)·0.75 + v.x + 0.001, v.y - 0.014)                    // 38-41 / 44 行
    //   c  = sat(0.6·c0 + 0.4·c0²)，c0 = tex(p1)+0.05 + tex(p2)·(0.08,0.05,0.08)   // 42-48 行
    //   c *= (16·v.x·v.y·(1-v.x)(1-v.y))^0.3                                        // 49-55 行（基底是 16，旧版误写 29）
    //   c *= (3.66,2.94,2.66) · (0.7·(0.35·sin(1080·1.5·v.y + 3.5T) + 0.35)^1.7 + 0.4)  // 56-65 行
    //   c *= min(round(sin(6v.y+2.6T)+1.95), 1.1)·0.25 + 1 + 0.01·sin(110T)         // 66-75 行
    //   v 越界 ⇒ 黑；v 为 RT 空间（y 与屏幕反向，故 evy = 1-uv.y，采样前再翻回）
    if (e80_on > 0.5) {
        float eT  = e80_time;
        float evx = uv.x;
        float evy = 1.0 - uv.y;
        // 27-34：r0.x = sin(31·v.y + 0.33T + 0.30)
        //        29 行 r0.z = sin(0.70T + 29·v.y)、r0.y = sin(0.30T + 21·v.y)，三者相乘
        float eW  = sin(evy * 31.0 + eT * 0.33 + 0.30) * sin(eT * 0.70 + evy * 29.0) * sin(eT * 0.30 + evy * 21.0);
        float2 eP1 = float2(evx + 0.0017 * eW + 0.001, evy + 0.001);
        float2 eP2 = float2((0.0017 * eW + 0.025) * 0.75 + evx + 0.001, evy - 0.014);
        float3 eS1 = SceneColAt(clamp(float2(eP1.x, 1.0 - eP1.y), 0.0, 1.0)) + 0.05;
        float3 eS2 = SceneColAt(clamp(float2(eP2.x, 1.0 - eP2.y), 0.0, 1.0));
        float3 ec  = eS1 + eS2 * float3(0.08, 0.05, 0.08);
        ec = saturate(ec * 0.6 + ec * ec * 0.4);
        // 49-55：16·v.x·v.y·(1-v.x)·(1-v.y)，pow(·, 0.3)
        float eVig = pow(clamp(16.0 * evx * evy * (1.0 - evx) * (1.0 - evy), 0.0, 1.0), 0.3);
        ec *= eVig;
        ec *= float3(3.66, 2.94, 2.66);
        // 56-65：0.35 + 0.35·sin(v.y·1080·1.5 + T·3.5)，pow(·, 1.7)，再 ·0.7 + 0.4
        float eScan = pow(clamp(sin(evy * (1.0 / inv_h) * 1.5 + eT * 3.5) * 0.35 + 0.35, 0.0, 1.0), 1.7);
        ec *= (eScan * 0.7 + 0.4);
        float eGain = min(round(sin(evy * 6.0 + eT * 2.6) + 1.95), 1.1) * 0.25
                    + (1.0 + sin(eT * 110.0) * 0.01);
        ec *= eGain;
        bool eOut = (evx < 0.0 || evy < 0.0 || evx > 1.0 || evy > 1.0);
        col = eOut ? float3(0.0, 0.0, 0.0) : ec;
    }

    // 6.362：CameraFilterPackLegacy_Blizzard —— EXACT 结构，逐行翻译 temp\evidence\shaders\blizzard_1.asm
    //   （ps_4_0，29-91 行；95 行总长）。真值（IL，temp\evidence\blizzard_il.txt）：
    //   SetFloat(_Value←_Speed, _Value2←_Size, _Value3←_Fade)，三者 .ctor 默认 1.0000 且 SetFilter 不写
    //   ⇒ 强度旋钮无效、恒满强度（台账 6.360 实测 I=0/50/100 三帧均值 150.21/149.87/150.07，互差 ≤0.34）。
    //   贴图：SetTexture("_MainTex2", Resources.Load("CameraFilterPack_Blizzard1")) → gSnow(t6，1024×1024)。
    //   CB 归属（由 asm 用法反推）：cb0[2].x=_Speed、cb0[2].z=_TimeX、cb0[2].w=_Size、cb0[3].x=_Fade、
    //   cb0[5].y=flip 标志（Unity GL 平台取 1，D3D 侧我方直接取 0 ⇒ 用 v0.y 本身）。
    //   注意：asm 第 88 行把坐标项 2·(Y·0.5+_TimeX/3) 加进累加器 ⇒ 画面必然带垂直亮度梯度，
    //   这不是误差而是原版行为，照抄。
    if (bliz_on > 0.5) {
        float bzT  = bliz_time;        // _Speed * _TimeX（_Speed = 1.0）
        float bzS  = bliz_scale;       // _Size = 1.0
        float bzF  = 1.0;              // _Fade = 1.0
        float bzY  = 1.0 - uv.y;       // 56-58：cb0[5].y 是 _MainTex_TexelSize.y，D3D 平台为负 ⇒ flip=true ⇒ 取 1-v0.y
        float bzST = sin(bzT);         // 31 sincos
        // 29-33
        float bzA0 = (bzST * bzT) * 0.0625 + 1.0;   // r0.z = 1 + 0.0625·(sinT·T)
        float bzA1 = (bzST * bzT) * 0.5    + 1.0;   // r0.w = 1 + 0.5·(sinT·T)
        float bzX0 = bzA0 + uv.x;                                       // 34
        float bzY0 = sin(bzT * 0.0625 + bzX0) * 0.0625 + bzT;           // 35-37
        float bzDx = bzX0 - bzY0;                                       // 38
        float bzZ39 = bzA0 * bzDx;                                      // 39
        float bzY40 = bzZ39 * 0.03125 + bzT + bzY;                      // 40（r0.x = T + v0.y，29 行）
        float4 bzSA = gSnow.SampleLevel(gNoiseSamp, float2(bzDx, bzY40) * bzS, 0.0);   // 41-42
        // 43-55
        float bzQx = bzT * 0.5;                                         // 43
        float bzQz = bzT * 0.333333;                                    // 43
        float bzTa = sin(bzQx) * bzQx * 0.25 + 1.0;                     // 44-46
        float bzTb = sin(bzQz) * bzQz * 0.333333 + 1.0;                 // 44-46
        bzDx = max(sin(bzTb * 0.1) * bzSA.x, 0.0);                      // 47-50（乘采样1的 .x，asm 49 行 r1.x 已被 42 行 sample 覆盖）
        float bzX2 = bzTa + uv.x;                                       // 51
        float bzZ54 = sin(bzT * 0.0625 + bzX2) * 0.125 + bzQx;          // 52-54
        float bzR2x = bzX2 - bzZ54;                                     // 55
        // 59-62
        float4 bzSB = gSnow.SampleLevel(gNoiseSamp, float2(bzR2x, bzT * 0.5 + bzY) * bzS, 0.0);
        float bzAcc = bzDx + bzSB.y;                                    // 62（+ r2.y = 采样 .y）
        // 63-79
        float bzY4  = uv.x * 0.5 + bzTb;                                // 65
        float bzW3  = uv.x * 2.0 + bzA1;                                // 64
        float bzS2  = sin(bzTb * 0.015625 + 2.0);                       // 66-67
        float bzR2x2 = sin(bzT * 0.083333 + bzW3) * 0.125 + bzT;        // 68-70
        float bzY2  = sin(bzT * 0.055556 + bzY4) * 0.083333 + bzQz;     // 71-73
        float bzR3y = bzY * 0.5 + bzQz;                                 // 74
        float bzR3x = bzY4 - bzY2;                                      // 77
        float4 bzSC = gSnow.SampleLevel(gNoiseSamp, float2(bzR3x, bzR3y) * bzS, 0.0);   // 78-79
        // 80-84
        float bzR2x80 = bzW3 - bzR2x2;                                  // 80
        float bzY81 = bzA1 * bzR2x80;                                   // 81
        float bzR2y82 = bzY81 * 0.015625 + (bzT + 2.0 * bzY);           // 82（76：r0.x = T + 2Y）
        float4 bzSD = gSnow.SampleLevel(gNoiseSamp, float2(bzR2x80, bzR2y82) * bzS, 0.0);  // 83-84
        // 85-91
        float bzA = max(bzS2 * bzSD.z, 0.0);                            // 85-86（取 .z 通道）
        bzA = bzA + bzAcc;                                              // 87
        bzA = bzSC.y * 2.0 + bzA;                                      // 88（+ 2×采样3的 .y，asm 79 行 sample 已覆盖 r3）
        col = col + bzA * bzF * 0.25;                                   // 89-91（o = 0.25·acc + src，单标量广播）
    }

    // 6.364：CameraFilterPackLegacy_Atmosphere_Rain —— 逐行翻译 temp\evidence\shaders\atmosphere_rain_1.asm
    //   （ps_4_0，29-76 行）。真值：temp\evidence\rain_il.txt + 台账 6.364（黑盒 setfield 八字段实验）。
    //   t0 = 雨贴图（原版 Texture2）、t1 = 屏幕（_MainTex）：K=0 时 asm 输出 t1(v0) = src，与实测
    //   「Intensity=0 帧逐字节等于 nofilter」精确吻合 —— 这是 t0/t1 归属的唯一自洽解。
    //   acc = Intensity·(0.3·R1 + 0.5·R2 + 0.7·R3 + 0.9·R4 + 0.9·R5)，R 取雨贴图 .x（红通道 = 雨丝亮度）；
    //   级联坐标链 3u+0.1 → ×0.65+0.1 → ×0.65+0.1 → ×0.5+0.1 → ×0.4+0.1，纵向偏移依次 r3x / ts / r3y / r3y，
    //   r3 = ts·(0.8,1.2,0.4)，ts = cb0[2].x·cb0[3].x = _TimeX·Speed（RenderDoc 实测 8.9937·0.275 = 2.4733）。
    //   o = src + Fade·[ Fade·(acc + srcD − src) + 0.9·const ]，Fade = 1.0（.ctor 默认）。
    //   ⚠ 6.367 更正（RenderDoc 1.47 抓帧 CB 真值）：外层只有 Fade，**没有 Intensity 参与的外层缩放**；
    //     Intensity 只进 acc 的每一级。旧实现用 K = 0.5·fI 在内外各乘一次（K² = 0.25），
    //     统计幅度因此只有原版的 ~57%（Δ 8.6 vs 18.1 级）。
    if (rain_on > 0.5) {
        float rnI = rain_intensity;   // cb0[2].z（Intensity = 0.5·fI），每级采样乘子
        const float rnF = 1.0;   // Fade（.ctor 默认，SetFilter 不写）
        const float rnS = 1.5;   // Size
        const float rnD = 0.05;  // Distortion
        const float rnX = 0.12;  // DirectionX
        float rnA = rain_a;
        float rnY = 1.0 - uv.y;                                  // 29-31：cb0[5].y < 0 ⇒ flip
        float2 rq = float2(uv.x + rnX * rnY, rnY) * rnS;         // 33-34
        float r3x = rnA * 0.8;                                   // 38
        float r3y = rnA * 1.2;
        float r3z = rnA * 0.4;
        float q1x = rq.x * 3.0 + 0.1;                            // 35
        float q2x = q1x * 0.65 + 0.1;                            // 36
        float q1y = rq.y * 3.0 + r3x;                            // 39
        float q2y = q1y * 0.65 + rnA;                            // 40
        float rnAcc = gRain.SampleLevel(gNoiseSamp, float2(q1x, q1y), 0.0).x * rnI * 0.3;   // 41-48
        rnAcc += gRain.SampleLevel(gNoiseSamp, float2(q2x, q2y), 0.0).x * rnI * 0.5;        // 43-48（46-47 行只有一次 ×0.5）
        float q3x = q2x * 0.65 + 0.1;                            // 44
        float q3y = q2y * 0.65 + r3y;                            // 45
        rnAcc += gRain.SampleLevel(gNoiseSamp, float2(q3x, q3y), 0.0).x * rnI * 0.7;        // 49-53
        float q4x = q3x * 0.5 + 0.1;                             // 50
        float q4y = q3y * 0.5 + r3y;                             // 51
        rnAcc += gRain.SampleLevel(gNoiseSamp, float2(q4x, q4y), 0.0).x * rnI * 0.9;        // 54/60-61
        float q5x = q4x * 0.4 + 0.1;                             // 55
        float q5y = q4y * 0.4 + r3y;                             // 56
        rnAcc += gRain.SampleLevel(gNoiseSamp, float2(q5x, q5y), 0.0).x * rnI * 0.9;        // 58-59/62
        float3 srcD = SceneColAt(clamp(uv + rnAcc * rnD, 0.0, 1.0));                         // 63-64
        float3 src0 = SceneColAt(uv);                                                        // 66
        float3 rnMix = src0 + rnF * (rnAcc + srcD - src0);                                   // 67-68
        // 6.367b：const 项也必须乘 Intensity（asm 71 行 `mul r2.x, r2.y, cb0[2].z` ⇒ const = tex.y·Intensity，
        //   72 行再乘 StormFlashOnOff=1）。I=100 段 r3z=0.99 恰好落在雨贴图 y=0 行的低值区（const≈0）没暴露；
        //   I=50 段 r3z≈0.62 落在高绿行（tex.y 均值 0.2295），const 单项就有 13.17 级，漏乘 Intensity 会放大 4×。
        float rnConst = gRain.SampleLevel(gNoiseSamp, float2(uv.x * 0.001 + r3z, 0.0), 0.0).y * rnI * rnF;   // 57/70-72
        rnMix += 0.9 * rnConst;                                                              // 73
        rnMix -= src0;                                                                       // 74
        col = src0 + rnF * rnMix;                                                            // 75
    }

    // CameraFilterPack_Blur_BlurHole / Blur_Tilt_Shift_Hole (btsh_1/2/3.asm when bh_alpha_in < -0.5)
    if (bh_on > 0.5) {
        if (bh_alpha_in < -0.5) {
            float2 uvU = float2(uv.x, 1.0 - uv.y);
            float d = length(float2(bh_cx, bh_cy) - uvU);
            float t = saturate((d - bh_radius) / (-max(bh_spot, 1e-4)));
            float m = t * t * (3.0 - 2.0 * t);
            float2 st = (1.0 - m) * bh_size * float2(inv_w, inv_h);
            float3 acc = 0.0;
            [unroll] for (int bi = -1; bi <= 1; ++bi) {
                [unroll] for (int bj = -1; bj <= 1; ++bj) {
                    acc += SceneColAber(clamp(uv + float2(float(bi), float(bj)) * st, 0.0, 1.0));
                }
            }
            col = lerp(acc * (1.0 / 9.0), col, m);
        } else {
            float2 bstep = float2(inv_w, inv_h) * bh_size;
            float3 bacc = 0.0;
            [unroll] for (int bi = -2; bi <= 2; ++bi) {
                [unroll] for (int bj = -2; bj <= 2; ++bj) {
                    float2 buv = clamp(uv + float2(float(bi), float(bj)) * bstep, 0.0, 1.0);
                    bacc += SceneColAber(buv) * 0.04;
                }
            }
            float2 bdiff = float2(bh_cx, 1.0 - bh_cy) - uv;
            float bdist = length(bdiff);
            float bt = saturate((bdist - bh_radius) / max(bh_spot * 0.15, 1e-6));
            float bhole = 1.0 - bt * bt * (3.0 - 2.0 * bt);
            float3 binner = lerp(col, bacc, bh_alpha_in);
            col = lerp(binner, bacc, (1.0 - bhole) * bh_alpha);
        }
    }

    // ---- 色差（两条互斥路径，都有反编译证据）----
    // A) CameraFilterPack_TV_Chromatical2（SetFilterAdvanced，本谱正式段用的就是它）
    //    chromatical2_p1.dxbc 关键指令：
    //      r0.yz = uv*ST                  // q
    //      zoom  = 1 + ZoomFade*(sin(0.1*_TimeX*ZoomSpeed)*0.1 - 0.1)
    //      q     = uv + Fade*(uv-0.5)*(zoom-1)
    //      d     = |q.x-0.5| * _Value     // _Value = filter_Aberration/100
    //      x1 = q.x + 0.019*d ; x2 = q.x - 0.019*d
    //      o.x = c.x + Fade*(tex(x1,q.y).x - c.x)
    //      o.z = c.z + Fade*(tex(x2,q.y).z - c.z)
    //    注意 0.019 这个系数是 shader 里的字面量，不是分辨率相关；Aberration=0.05 时
    //    偏移上限只有 ~0.0005 UV（1920 宽约 1px），再被 Fade 放大色差量 —— 这才是原版
    //    那种“细彩边”，而不是整块被染色。
    // 路径2：两段模式首段(mode6)不跑本 B 位移段，回采留给末段块(mode7)采 gPost；
    //   仅单段模式(mode0)在此回采 gScene（单段既有缺陷，完整修需多 pass 链）。
    if (chroma_on > 0.5 && chroma_a >= 0.0 && copy_mode < 0.5) {
        float zoomf = 1.0 + chroma_zoom * (sin(0.1 * time_sec * chroma_speed) * 0.1 - 0.1);
        float2 q = uv + chroma_fade * (uv - 0.5) * (zoomf - 1.0);
        float d = abs(q.x - 0.5) * chroma_a;
        float off = 0.019 * d;
        float3 c0 = col;
        float rr = SceneColAt(clamp(float2(q.x + off, q.y), 0.0, 1.0)).r;
        float bb = SceneColAt(clamp(float2(q.x - off, q.y), 0.0, 1.0)).b;
        col.r = c0.r + chroma_fade * (rr - c0.r);
        col.b = c0.b + chroma_fade * (bb - c0.b);
    }
    // C) CameraFilterPack_Distortion_Dream2（dd2_01.asm）：回采型（uv2 = (i.uv + 0.02*rx/ry)*0.9）。
    //   原版两段是因为"第二段要读第一段的靶"；顺序链每趟的源就是上一趟的输出 ⇒ 链上一趟即可。
    //   取样源走 SceneColAt（链源 / 单段模式的 gScene），旧两段路径另有 PostColAt 版（copy_mode 6.5..7.1）。
    if (dd2_on > 0.5 && copy_mode < 0.5) {
        float T = dd2_time;
        float su = i.uv.x * dd2_speed + dd2_dist * T;
        float sv = i.uv.y * dd2_speed + dd2_dist * T;
        float aa = 1.0 + 0.5 * cos(su);
        float db = 1.0 + 0.5 * sin(sv);
        float rx = aa + cos(db);
        float ry = sin(aa) + db;
        float2 uv2 = float2(i.uv.x + 0.02 * rx, i.uv.y + 0.02 * ry) * 0.9;
        col = SceneColAt(uv2);
    }
    // B) CameraFilterPackLegacy/Color_Chromatic_Aberration（SetFilter("Aberration")）
    //    aberration_legacy_p1.dxbc：常量平移（已在 Blur 之前通过 SceneColAber 采样，避免 Blur 后覆写未模糊的 R/B）
    // ---- 6.373 Glitch（FX_Glitch1 pass1，真值 temp\evidence\shaders\glitch1_p1_d.asm 全 91 条）
    //   1) 16 行块的**静止**随机水平位移（±0.1·FI）：块种子 = round(uv.y*16)/16 + round(V*4)*37.5；
    //      两路哈希各 0.5 权 ⇒ x∈[-1,1]，再取 sign(x)·max(0,(|x|−0.6)·2.5) ⇒ 只有 |x|>0.6 的块会错位（约 40%）。
    //      asm 里**没有** _Time 项 ⇒ 图案逐帧静止（旧实现的 24 fps 抖动是凭观感的假值）。
    //   2) YUV 域色差：U 除以 (1 − 3|sh|·sat(0.5−sh))、V 加 0.125·sh·sat(sh−0.5)，再 YUV→RGB 逆变换。
    //   cb0[2].x = _Value（实测恒 6.000，写成字面量）；cb0[2].y = FI = filter_val。
    if (glitch > 0.01) {
        float V = 6.0;
        float FI = glitch;
        float by = floor(uv.y * 16.0 + 0.5) * 0.0625 + floor(V * 4.0 + 0.5) * 37.5;
        float fy = floor(V * 8.0 + 0.5) * 0.125;
        bool flipY = frac(sin(fy * 12.9898) * 43758.546875) > 0.99;
        float h0 = frac(sin(by * 12.9898) * 43758.546875) * 16.0;
        float q = (h0 > 1e-4) ? floor(h0 * V + 0.5) / h0 : 0.0;
        float tt = q * 5.0 + uv.y;
        float g1 = frac(sin(floor(tt * 11.0 + 0.5) * 0.090909091 * 12.9898) * 43758.546875);
        float g2 = frac(sin(floor(tt * 7.0 + 0.5) * 0.142857143 * 12.9898) * 43758.546875);
        float gx = (0.5 * g1 + 0.5 * g2) * 2.0 - 1.0;
        float sgn = (gx > 0.0) ? -1.0 : 1.0;
        float shift = sgn * max((abs(gx) - 0.6) * 2.5, 0.0);
        float sh = shift * FI;
        float sat1 = saturate(0.5 - FI * shift);
        float uScale = 1.0 - abs(sh) * 3.0 * sat1;
        float2 suv = float2(saturate(uv.x + 0.1 * sh), flipY ? (1.0 - uv.y) : uv.y);
        float3 cc = SrcCol4(suv).rgb;
        float U = dot(cc, float3(-0.14713, -0.28886, 0.436));
        float Vv = dot(cc, float3(0.615, -0.51499, -0.10001)) + 0.125 * sh * saturate(sh - 0.5);
        float Y = dot(cc, float3(0.299, 0.587, 0.114));
        U /= max(uScale, 1e-3);
        col = float3(Y + 1.13983 * Vv, Y - 0.39465 * U - 0.5806 * Vv, Y + 2.03211 * U);
    }

    // （bloom 已移到滤镜链末尾，见 AddBloom 上方的顺序说明）

    // 调试哨兵 0.31：blur/色差/glitch 之后、对比度之前
    if (show_bloom > 0.305 && show_bloom < 0.315) return float4(saturate(col), 1.0);
    // Contrast（EXACT：Color_Contrast ps_4_0：(col-0.5)*_Contrast + 0.5，
    //   _Contrast = fIntensity + 1，见 ffxSetFilterPlus.cs 的 Filter.Contrast 分支）
    if (contrast > 0.001) {
        col = saturate((col - 0.5) * (1.0 + contrast) + 0.5);
    }
    // CameraFilterPack_Color_BrightContrastSaturation (EXACT: bcs_1.asm:27-36)
    {
        uint bp = asuint(bcs_pack);
        if ((bp >> 30) != 0u) {
            float br = float(bp & 0x3FFu) * 0.01;
            float sa = float((bp >> 10) & 0x3FFu) * 0.01;
            float co = float((bp >> 20) & 0x3FFu) * 0.01;
            float3 bcol = col * br;
            float lum = dot(bcol, float3(0.2125, 0.7154, 0.0721));
            bcol = lum + sa * (bcol - lum);
            col = saturate((bcol - 0.5) * co + 0.5);
        }
    }
    // CameraFilterPack_Colors_Brightness (EXACT: bright_1.asm)
    //   o0 = (B < 1) ? tex*B : tex + (B-1)；Blit 到 UNORM RT ⇒ 隐式 saturate
    // CameraFilterPack_Colors_Brightness (EXACT: bright_1.asm)
    //   o0 = (B < 1) ? tex*B : tex + (B-1)；Blit 到 UNORM RT ⇒ 隐式 saturate
    //   ⚠ 本实现已移到 PostPS 末尾（Noise_TV/Static 段之后）：那两段会用 SceneColAt
    //   重取源重建 col，写在 BCS 之后会被整块丢弃（实测逐像素零变化）。

    // Hue Rotate (EXACT: hue_1.asm lines 28-43)
    //   r0.x = _TimeX * _Speed → sincos → YIQ luminance-preserving hue rotation matrix
    if (hue_rotate > 0.0001) {
        float s, c;
        sincos(hue_rotate, s, c);
        float4 r2 = c * float4(0.701, -0.587, -0.114, -0.299) + float4(0.299, 0.587, 0.114, 0.299)
                  + s * float4(0.168,  0.330, -0.497, -0.328);
        float4 r3 = c * float4(0.413, -0.114, -0.300, -0.588) + float4(0.587, 0.114, 0.299, 0.587)
                  + s * float4(0.035,  0.292,  1.250, -1.050);
        float3 hr;
        hr.x = dot(col, r2.xyz);
        hr.y = col.x * r2.w + col.y * r3.x + col.z * r3.y;
        hr.z = dot(col.xy, r3.zw) + col.z * (0.114 + c * 0.886 + s * (-0.203));
        col = saturate(hr);
    }

    // Grayscale（EXACT：gray_1.asm → lum = dot(c, (0.222,0.707,0.071))；o = c + _Intensity*(lum-c)）
    // ⚠ 顺序（6.146 定案）：**在 bloom 之前**，即原版是「先灰度、后把红色泛光以加色叠到屏幕上」。
    //   证据：85.05 原版 PNG（encode=1，即正确 sRGB 口径）整帧 **115.6/56.9/58.5**：
    //   灰度后底色被压成中性 lum≈57，再加上谱面指定的红色 Bloom(+58) ⇒ (115,57,57) 精确吻合。
    //   （6.145 里"原版 84 是中性灰所以灰度在 bloom 之后"是拿 0.11 s 后的另一帧下的结论，
    //     84 s 有真频闪，bloom 强度在 0↔777 之间跳，那一帧正好处于 bloom 关断相，见台账 6.146。）
    // 6.509 待办①：Intensity **可为负**（SUPERMIX 13.5 s 真值 -0.550、en=True）。
    //   gray_1.asm 里 `mad o0.xyz, cb0[2].z, (lum-c), c` 既不 abs 也不 saturate：
    //   I=-0.55 ⇒ o = 1.55c - 0.55lum（过饱和方向），打进 8bit 靶时由 UNORM 隐式钳位。
    //   旧实现 saturate(grayscale) 把 -0.55 抹成 0 ⇒ 该支彻底空跑（t_gray 单滤镜谱 n=0 实证）。
    if (abs(grayscale) > 0.0001 && InFilterPass(copy_mode)) {
        float lum = dot(col, float3(0.222, 0.707, 0.071));
        col = col + (lum.xxx - col) * grayscale;
    }

    // Sepia
    // SRC: temp\rdc\ps\sepia_398.asm（原版 frame1858 / ev398 ps_4_0 逐行，CB0[2].z = k = intensity/100）：
    //   dp3   r0.w = dot(c, (0.222, 0.707, 0.071))
    //   add   r1   = c - r0.w
    //   mad   c'   = k * r1 + c
    //   mad   out  = k * (0.437, 0.171, 0.078) + c'
    // ⇒ out = c + k*(c - lum) + k*(0.437, 0.171, 0.078)，无 lerp、无 saturate（8bit 靶自动钳）。
    //   旧实现（0.393/0.769/0.189 矩阵 + lerp + clamp）是错的：k=1 时原版把亮度差放大 2 倍再加底色偏移。
    //   实测校验：v=0,k=0.5 → (56,22,10)；v=204,k=0.5 → (255,226,214)。
    {
        float lum = dot(col, float3(0.222, 0.707, 0.071));
        col = col + sepia * (col - lum) + sepia * float3(0.437, 0.171, 0.078);
    }

    // Film Grain（EXACT：Film_Grain ps_4_0，见 filmGrain() 的逐指令注释）
    // 关键：原版 Grain 是滤镜链里的一次独立 Blit，**落盘到 8bit 相机靶时就钳在 [0,1]**，
    // 负半轴在这里被截掉 ⇒ 整幅被抬出一层正偏置底（实测原版 83.0 暗区 p50=19，我们 3.3）。
    // 我们的链路是单 pass 最后才钳，负值会一路抵消 bloom，必须在 Grain 处就钳。
    // 顺序：Grain 在 Posterize 之前（打散光滑渐变再量化，消除 80/90s 同心色阶环）。
    if (abs(grain) > 0.001) {
        col = saturate(col + filmGrain(uv));
    }

    // Posterize（EXACT：TV_Posterize ps_4_0 → div r1.x, 256, _Distortion;
    //   mul col*r1.x; round_ni; div r1.x）
    // 2026-12-17 复核：asm 虽写 round_ni，但原版逐级实测是 trunc —— 16 级灰阶（17i）
    //   输出 0,10,30,50,60,80,100,110,129,149,169,179,199,219,229,249，
    //   与 floor(17i/255 * 25.6)/25.6 逐项一致；用 round 会整体高一级（20,30,50,70,...）。
    //   （D=25.6 说明原版此刻 _Distortion=10 ⇒ intensity/100*20 = 10。）
    if (posterize > 0.01) {
        float lv = 256.0 / max(posterize, 1.0);
        col = floor(col * lv) / lv;
    }

    // CameraFilterPack_TV_Old_Movie_2 (EXACT: CameraFilterPack_TV_Old_Movie_2_1.asm:30-227)
    if (om2_on > 0.5 && om2_fade > 0.0001) {
        float t = trunc(om2_time * om2_fps);
        float2 jit = float2(
            frac(sin(dot(float2(t, 1.0), float2(12.9898, 78.233))) * 43758.546875),
            frac(sin(dot(float2(t + 23.0, 1.0), float2(12.9898, 78.233))) * 43758.546875)
        );
        float3 jcol = SceneColAt(clamp(uv + jit * 0.002, 0.0, 1.0));
        float lum = dot(jcol, float3(0.2126, 0.7152, 0.0722));
        float C = om2_contrast;
        float B = om2_burn;
        float3 sep = float3(
            lum * (B + 0.7) * (B + 0.7) * C * C,
            lum * (0.5 * B + 0.7) * (0.125 * B + 0.7) * C * C,
            lum * 0.49 * C * C
        );
        float rnd = frac(sin(dot(float2(t + 8.0, 1.0), float2(12.9898, 78.233))) * 43758.546875);
        float v = 16.0 * uv.x * uv.y * (1.0 - uv.x) * (1.0 - uv.y);
        float vig = pow(max(v, 1e-6), 0.4) * (v * ((rnd + 0.5) * 0.3 + 0.7) + rnd * 0.4 + 1.0);
        int n_lines = int(rnd * 8.0);
        float sc_a = 0.5 - om2_scenecut;
        for (int li = 0; li < 2; ++li) {
            if (n_lines > li) {
                float s_off = (li == 0) ? 7.0 : 24.0;
                float s = frac(sin(dot(float2(t + s_off, 1.0), float2(12.9898, 78.233))) * 43758.546875);
                float x = uv.x * s + (uv.y * s) * 0.01 + s - 0.5;
                float l = pow(max(abs(x), 1e-6), 0.125);
                if (s <= 0.2) l = 2.0 - l;
                vig *= lerp(sc_a, 1.0, l);
            }
        }
        int n_blot = int(max(frac(sin(dot(float2(t + 18.0, 1.0), float2(12.9898, 78.233))) * 43758.546875) * 8.0 - 2.0, 0.0));
        for (int bi = 0; bi < 2; ++bi) {
            if (n_blot > bi) {
                float s1 = (bi == 0) ? frac(sin(dot(float2(t + 6.0, 1.0), float2(12.9898, 78.233))) * 43758.546875)
                                     : frac(sin(dot(float2(t + 25.0, 1.0), float2(12.9898, 78.233))) * 43758.546875);
                float s2 = (bi == 0) ? s1
                                     : frac(sin(dot(float2(t + 26.0, 1.0), float2(12.9898, 78.233))) * 43758.546875);
                float r  = (bi == 0) ? rnd * 0.01
                                     : frac(sin(dot(float2(t + 27.0, 1.0), float2(12.9898, 78.233))) * 43758.546875) * 0.01;
                float2 dd = float2(s1, s2) - uv;
                float dx_safe = (abs(dd.x) < 1e-6) ? 1e-6 : dd.x;
                float th = atan(dd.y / dx_safe);
                float rr = r * r * (1.0 + 0.1 * sin(6.2831 * s1 * th));
                float d2 = dot(dd, dd);
                float b = (d2 < rr) ? 0.2 : pow(max(d2 - rr, 1e-6), 0.0625);
                float k = (1.0 - rnd * 0.5) * 0.2 - om2_scenecut + 0.3;
                vig *= lerp(k, 1.0, b);
            }
        }
        col = lerp(col, sep * vig, om2_fade);
    }

    // Invert（§38：6.168 / 6.307 的 0.70 为 OrbitProbe 漏隐藏 UMM blocking UI 黑罩所致，恢复纯 1.0 - col）
    if (invert > 0.01) {
        col = lerp(col, 1.0 - col, saturate(invert));
    }

    // ---- 6.389 Real_VHS：按 temp\evidence\shaders\real_vhs_1.asm（154 行 ps_4_0）逐条落码
    //   真值链（行号即 asm）：L32-41 band seed → L42-52 band mask → L53-62 sin 带位移 →
    //   L64-89 噪点相位 → L91-93 列量化 1/52 → L106 主采样 → L107-114 颜色矩阵 →
    //   L116-125 二次采样 luma + clamp[0.08,0.95] → L126-145 三分量阈值 0.476191 选择 →
    //   L146-151 VHS2 滚动叠加（权重 (1-y)·TRACKING）。
    //   参数真值（filters.txt）：TRACKING = 0.212·fI（I=50→0.106、I=100→0.212）、Constrast=1.000 恒 ⇒ CONTRAST = 1-1 = 0。
    //   时间源 cb1[0].x = Unity _Time.y ⇒ 相位逐运行不同，逐像素不可对拍（按空间结构判）。
    //   原版另经 GetTemporary(382,576)+Point 放大（IL 99-118）；该量化已实测「单谱 −1.3 / SUPERMIX 2 帧 FAIL」⇒ 暂不叠加（6.388）。
    if (vh_on > 1.5) {
        // CameraFilterPack_TV_Vintage (EXACT: c_tvvintage_01.dxbc)
        float T = time_sec;
        float2 q = float2(uv.x, 1.0 - uv.y) - 0.5;
        float rz = sin(T * 0.1) * 0.1 + 0.9;
        float rw = sin(T * 110.0) * 0.01 + 0.99;
        float2 uv2 = q * rz + 0.5;
        float dx = vhs * 0.003;
        float3 r3;
        r3.r = SceneColAt(float2(uv2.x + dx, 1.0 - uv2.y)).r;
        r3.g = SceneColAt(float2(uv2.x,      1.0 - uv2.y)).g;
        r3.b = SceneColAt(float2(uv2.x - dx, 1.0 - uv2.y)).b;
        float3 c = saturate(0.5 * r3 + 0.6 * r3 * r3);
        float vig = uv2.x * uv2.y * (1.0 - uv2.x) * (1.0 - uv2.y) * 8.0 + 0.5;
        float scan = sin(uv2.y * 1000.0 + T * 10.0) * 0.1 + 0.9;
        col = c * vig * float3(0.95, 1.05, 0.95) * scan * rw;
    } else if (vh_on > 0.5) {
        float T   = time_sec;                     // ≈ Unity _Time.y
        // 原版整支在 GetTemporary(382,576) 上跑（IL 99-118），屏上看到的是 Point 放大 ⇒ 块常量输出
        float2 vres = float2(382.0, 576.0);
        float2 vq   = (floor(uv * vres) + 0.5) / vres;
        float2 vv = float2(vq.x, 1.0 - vq.y);     // Unity 空间（y 向上）
        // 槽位：cb0[2].x 用于末项 VHS2 权重（= TRACKING）、cb0[2].y 用于色度除法（= CONTRAST）。
        // 两种指派实测：x=TRACKING 时单谱 MAE 10.8959/14.0574，x=CONTRAST 时 11.0146/14.1733 ⇒ 采用前者。
        float TRK = vhs;                          // = 0.212·fI
        float CTR = 0.0;                          // = 1 - Constrast

        // L32-41：band seed
        float R  = VhsHash(dot(float2(20.0 * T, 20.0 * T), float2(12.9898, 78.233)));
        // L42-52：band mask = smooth((y-15R)·33.3) - smooth((y-15R-0.06)·33.3)
        float tA = saturate((vv.y - 15.0 * R) * 33.333336);
        float tB = saturate((vv.y - (15.0 * R + 0.06)) * 33.333328);
        float msk = tA * tA * (3.0 - 2.0 * tA) - tB * tB * (3.0 - 2.0 * tB);

        // L53-62：水平带位移（只在屏幕最底 2.5% / 1.5% 生效——movc 的语义是「条件真才取位移值」）
        float xs0 = (vv.y - 0.05) * sin(512.0 * vv.y + 12.0 * T);
        float x0  = (vv.y < 0.025) ? (vv.x + xs0) : vv.x;                       // L56-58
        float x1  = (vv.y < 0.015) ? ((vv.y - 0.05) * sin(512.0 * vv.y + 64.0 * T) + x0) : x0;   // L59-61
        float x2  = msk * (sin(150.0 * vv.y + 48.0 * T) * 0.015625) + x1;
        float x3  = 1.0 - x2;

        // L64-89：噪点相位
        float py  = round(vv.y * 288.0);
        float pr  = py * 0.003472;                            // py/288
        float R2  = VhsHash(dot(float2(0.4 * T, pr), float2(12.9898, 78.233)));
        float R3  = VhsHash(dot(float2(0.013 * T, py * 0.001458), float2(12.9898, 78.233)));
        float xd  = (0.004 * R3) * x3 + x2;                   // L90
        float qx  = round(xd * 52.0) * 0.019231;              // L91-93 列量化 1/52

        // L94-105：相位微扰（垂直量化到 288 行）
        float sn  = sin(pr), cs = cos(pr);
        float nz  = 0.5 * (max(sin(64.0 * T + 0.083333 * py), 0.0)
                         + max(cos(16.0 * T + 0.048611 * py), 0.0)) + 0.5;
        float r4x = sn * 0.007812;
        float sx  = (sn * 0.007812 - 0.01) * r4x + qx;
        float sy  = (cs * r4x) * r4x + pr;

        // L106 + L107-114：主采样 + 颜色矩阵（原作者的近似 YUV：V=(R-Y) 系数、U=(B-Y) 系数）
        float3 c0  = SceneColAt(float2(sx, 1.0 - sy));
        float  mU  = 0.436 * c0.b - (0.147 * c0.r + 0.289 * c0.g);   // r2.y/.w = (B−Y)
        float  mV  = 0.615 * c0.r - 0.515 * c0.g - 0.100 * c0.b;      // r2.x/.z = (R−Y)
        float  nzU = nz * mU, nzV = nz * mV;                          // r0 = nz·r1 ⇒ r0.w = nz·U、r0.x/.z = nz·V
        float3 col1 = float3(nzV, nzU, nzV) / (CTR + 1.0);

        // L116-125：二次采样取 luma，clamp 后做亮部保真
        float3 c2  = clamp(SceneColAt(float2(xd, 1.0 - vv.y)), 0.08, 0.95);
        float  lum = dot(c2, float3(0.299, 0.587, 0.114));
        float  ny  = lum - 0.395 * nzU;                        // r0.y = luma − 0.395·(nz·U)
        float  cA  = clamp(nzV * 1.14 + lum, 0.08, 0.95);      // r1.x / r1.w
        float  cB  = clamp(ny - 0.581 * nzV, 0.08, 0.95);      // r1.y
        float  cC  = clamp(nzU * 2.032 + lum, 0.08, 0.95);     // r1.z

        // L128-138：VHS1 噪点按 1/8 屏幕块取样（wrap）
        float r2xr = round(VhsSgnFrac(30.0 * T) * 8.0);
        float r2yr = round(VhsSgnFrac(3.75 * T) * 8.0);
        float2 t1uv = float2(frac(vv.x * 0.125 + r2xr * 0.125),
                             frac(vv.y * 0.125 + (1.0 - r2yr * 0.125)));
        float3 ntex = gVhs1.SampleLevel(gNoiseSamp, float2(t1uv.x, 1.0 - t1uv.y), 0.0).rgb;

        // L139-145：三分量阈值 0.476191 选择（亮部保真 / 噪点加权；L139 取的是 L124-125 clamp 之后的 r0）
        float3 kA  = float3(cA * 2.1 * ntex.r, cB * 2.1 * ntex.g, cC * 2.1 * ntex.b);
        float3 inv = 1.0 - ntex;
        float3 kB  = 1.0 - 2.0 * float3(1.0 - 1.05 * cA, 1.0 - 1.05 * cB, 1.0 - 1.05 * cC) * inv;
        float3 bnd = float3((cA < 0.476191) ? kA.r : kB.r,
                            (cB < 0.476191) ? kA.g : kB.g,
                            (cC < 0.476191) ? kA.b : kB.b);

        // L146-151：VHS2 滚动叠加（wrap；权重 (1-y)·TRACKING）
        float2 t2uv = float2(t1uv.x, frac((1.0 - r2yr * 0.125) + (1.0 - vv.y * 0.125)));
        float3 v2   = gVhs2.SampleLevel(gNoiseSamp, float2(t2uv.x, 1.0 - t2uv.y), 0.0).rgb;
        col = saturate((1.0 - vv.y) * TRK * v2 + bnd);
    }

    // Vignette
    if (vignette > 0.01) {
        float d = length(i.uv - 0.5) * 1.414;
        float v = smoothstep(0.35, 1.05, d) * saturate(vignette);
        col *= (1.0 - v * 0.85);
    }

    // WideScreen 黑边**不在这里**画：原版黑边里没有任何 bloom 红光，说明它是最后裁的，
    // 见 AddBloom 之后的 widescreen 段。

    // 6.246：Glow 在**ARCADE 之前**。
    //   证据：Mod orderdump 打出 Camera 上 101 个组件的顺序 =
    //   … Chromatical2(61) → WideScreenH(64) → Glow_Glow_Color(66) → Glow_Glow(67) → … → TV_ARCADE(80)
    //   即原版先 Glow 再 ARCADE，我方此前是 ARCADE→Glow（顺序反了）。
    //   调试哨兵 0.36：所有颜色滤镜之后、glow/arcade 之前
    if (show_bloom > 0.35 && show_bloom < 0.37) return float4(saturate(col), 1.0);
    col += GlowAdd(uv);

    // CameraFilterPack_TV_ARCADE 的色彩段（EXACT：arcade_1.asm 后半，逐指令）
    //   第二路采样 = uv + (0.001, -0.014)，权重 (0.08,0.05,0.08)；再加 0.05 的白底偏置。
    //   随后 c = saturate(0.6c + 0.4c²) → 乘边缘遮罩 pow(x*y*16*(1-x)*(1-y), 0.3)
    //   → 乘扫描线/闪烁 pow(sin(3.5t + y*屏高*1.5)*0.35+0.35, 1.7)*0.7+0.4 * (1+0.01cos(110t))
    //   → 乘 (2.66, 2.94, 2.66)（中心处接近 2.7 倍亮度）
    //   最后 out = lerp(源, CRT, _Distortion)。
    // 采样源：CRT 一行吃的是**当前已合成的画面**（col，含 Glow/Bloom 的加色）。
    //   原版 84 s 整屏亮红雾就是这个加色层；若改从 gScene 取源，D=1 时会把 bloom 全丢掉
    //   （实测均值 26.2，原版 45.0）。第二路只差 0.001/0.014 的 uv，用同点近似。
    // 6.176/6.178：两段模式的第一段在这里收尾（bloom 与 m·sc 都留给第二段）
    if (arcade_on > 0.5 && copy_mode < 5.5) {
        // 6.243：arcade 全程在 **sRGB(显示)空间** 里算，不进线性空间。
        //   证据：原版关 ARCADE 后 86.63 行 y=540 边缘是 0，开了才 5.6；
        //   而 +0.05 若当线性值再编码回 sRGB 会被抬成 ~0.20（×4.9），
        //   我方 `arcblk`（NOIMG+NOBG+NOBLOOM 纯黑场景）实测 x=120 → 30.6，
        //   原版同处 5.6 —— 差 5.5×，正好是 0.05 在两种空间里的换算差。
        float3 c = (col + 0.05) + col * float3(0.08, 0.05, 0.08);
        c = saturate(c * 0.6 + 0.4 * c * c);
        // 6.199：m/sc 必须用**桶形变形 + 重映射后**的坐标（arcade_1.asm 见台账 6.197/6.199）：
        //   duv=(uv-0.5)*2.2 → 两次桶形 → wuv*0.5+0.5 → wuv*0.92+0.04 → 按 Fade 与原 uv 插值
        float2 duv = (uv - 0.5) * 2.2;
        float wx = duv.x * (1.0 + duv.y * 0.2 * (duv.y * 0.2));
        float wy = duv.y * (1.0 + wx * 0.25 * (wx * 0.25));
        float2 wuv = float2(wx, wy) * 0.5 + 0.5;
        wuv = wuv * 0.92 + 0.04;
        float2 auv = saturate(uv + (wuv - uv) * saturate(arcade_d));
        
        float m = ArcMaskRect(auv, float2(inv_w, inv_h));
        float sc = cos(arcade_time * 3.5) * 0.35 + 0.35;
        sc = pow(max(sc, 1e-4), 1.7) * 0.7 + 0.4;
        sc *= 1.0 + 0.01 * sin(arcade_time * 110.0);   // 6.263：asm 是 sincos 的 sin 分量，原来写成 cos 错了
        c *= m * sc * float3(2.66, 2.94, 2.66);
        col = lerp(col, c, saturate(arcade_d));
    }

    // Glow 已在 ARCADE 之前加过（见上方 6.246）
    }  // end：6.176 第一段（滤镜→Glow→Arcade）到此为止，bloom/黑边留给第二段
    // 6.176：两段模式的第一段在这里收尾 —— 只做 Arcade 的「CRT 非线性 + 增益」，
    //   边缘遮罩 m 与扫描线 sc 留给第二段（bloom 之后乘），bloom 本身也留给第二段。
    if (copy_mode > 5.5 && copy_mode < 6.1) {
        if (arcade_on > 0.5) {
            // 6.243：同上，sRGB 空间（不再 SrgbToLin3/LinToSrgb3）
            float3 c = (col + 0.05) + col * float3(0.08, 0.05, 0.08);
            c = saturate(c * 0.6 + 0.4 * c * c);
            // 6.188：m·sc 从第二段搬到这里 —— 原版 `out = lerp(src, CRT·m·sc·gain, D)` 里
            //   掩码乘的是**线性空间**的 CRT 分支；先编码到 sRGB 再乘 0.55 会多暗一档。
            // 6.199：同上，m/sc 用桶形变形 + 重映射后的坐标
            float2 duv = (uv - 0.5) * 2.2;
            float wx = duv.x * (1.0 + duv.y * 0.2 * (duv.y * 0.2));
            float wy = duv.y * (1.0 + wx * 0.25 * (wx * 0.25));
            float2 wuv = float2(wx, wy) * 0.5 + 0.5;
            wuv = wuv * 0.92 + 0.04;
            float2 auv = saturate(uv + (wuv - uv) * saturate(arcade_d));
            
            float m = ArcMaskRect(auv, float2(inv_w, inv_h));
            float sc = cos(arcade_time * 3.5) * 0.35 + 0.35;
            sc = pow(max(sc, 1e-4), 1.7) * 0.7 + 0.4;
            sc *= 1.0 + 0.01 * sin(arcade_time * 110.0);   // 6.263：asm 是 sincos 的 sin 分量，原来写成 cos 错了
            // 6.251：m·sc 的归属反转 —— 原版 VideoBloom 的 **源** 是「c0×gain、不含 m·sc」，
            //   加回时再整体乘 m·sc。证据（86.746/86.810 同一段，两帧开关 bloom 对比）：
            //     关 bloom：y=150 内部 (11,13,11) → G/R=1.18（正是 2.94/2.66=1.105 的 arcade 本体）
            //     开 bloom：y=150 内部 (7,21,7) → G/R=3.0 ⇒ bloom 贡献 +1.8·R
            //   若源里含 m·sc（我方旧法，G=1.105R×0.625）加回 1.11 倍最多 0.785R，差 2.3×；
            //   若源是 c0×gain（1.105R/0.625=1.77R）再乘 m·sc 加回 = 1.26R，叠加 gate 实测≈1.8R ✓。
            //   x=120 处开/关 bloom 都是 (4,4,4) ⇒ bloom 被 m 硬切 ⇒ 加回必须在 m·sc **之前**。
            if (arcade_d > 0.5) {
                c *= m * float3(2.66, 2.94, 2.66);   // 6.251：只留 m 与增益，sc 挪到第二段单独乘
            } else {
                c *= m * sc * float3(2.66, 2.94, 2.66);
            }
            col = lerp(col, c, saturate(arcade_d));
        }
        return float4(saturate(col), 1.0);
    }

    // Bloom（VideoBloom 组件在滤镜链之后，见 AddBloom 注释）
    // 6.178：两段模式的第一段（copy_mode 6）在这里就返回，bloom 由第二段在 Arcade 之前加
    if (copy_mode < 0.5) col = AddBloom(col, uv, float2(inv_w, inv_h));

    // 2026-12-17：滤镜段必须落在第一段后处理（copy_mode 6.0），旧条件
    //   `copy_mode > 6.5 || copy_mode < 0.5` 把 6.0 排除 ⇒ PlanetMars / GradTherma / GradNeon / Static
    //   四支一次都没生效过。判据用文件顶部的 InFilterPass()。

    // CameraFilterPack_TV_PlanetMars（EXACT：planetmars_ps.asm + il_all.txt:23518-23630）
    {
        uint mp = asuint(mars_pack);
        uint mf16 = mp >> 16;
        if (mf16 != 0u && InFilterPass(copy_mode)) {
            float mars_fade = float(mf16 - 1u) * 0.001;
            float d = float(mp & 0xFFFFu) * 0.001;
            if (d <= 0.0) {
                // 原版 dist=0：r1zw=(2.4*lum*d)^4=0，mars.xy = 0/0 = NaN，写 UNORM 归 0；
                //   mars.z = 0*(ny/nw)*d = 0，所以整幅只剩蓝通道（rdc mars_399 帧实测）。
                col = float3(0.0, 0.0, col.b);
            } else {
            float lum = dot(col, float3(0.2126, 0.7152, 0.0722));
            float l2 = lum * lum;
            float r1x = 1.0 - lum * 0.115897 + l2 * 2.583297;
            float3 r2 = float3(0.860118, 1.0, 0.317399)
                      + lum * float3(0.616473, 3.369681, 0.169123)
                      + l2  * float3(2.058259, 11.330322, 0.672771);
            float2 r1zw = (lum * d) * float2(2.4, 1.6);
            r1zw = r1zw * r1zw;
            r1zw = r1zw * r1zw;
            float w = r2.z / r1x;
            float x = r2.x / r2.y;
            float denom = (x + x) - w * 8.0 + 4.0;
            float nx = (x * 3.0) / denom;
            float nw = (w + w) / denom;
            float ny = 1.0 - nx - nw;
            float inv_nw = 1.0 / nw;
            float3 mars;
            mars.x = (r1zw.x * (nx * inv_nw)) / d;
            mars.y = r1zw.y / d;
            mars.z = (r1zw.y * (ny * inv_nw)) * d;
            col = saturate(lerp(col, mars, mars_fade));
            }
        }
    }

    // CameraFilterPack_Gradients_Therma (EXACT: therma_1.asm)
    if (gtherma_on > 0.5 && gtherma_fade > 0.0005 && InFilterPass(copy_mode)) {
        float luma = dot(col, float3(0.2126, 0.7152, 0.0722));
        luma = gtherma_switch * (1.0 - 2.0 * luma) + luma;
        float rx = saturate(luma * 2.857143);
        float r = rx * rx * (3.0 - 2.0 * rx) + luma * 0.5;
        float gy = saturate((luma - 0.5) * 2.0);
        float g = gy * gy * (3.0 - 2.0 * gy);
        float b = max(1.0 - luma * 1.7, luma * 7.0 - 6.0);
        float sc = (luma > 0.0 ? pow(luma, 1.5) : 0.0) * 0.8 + 0.2;
        float3 grad = saturate(float3(r, g, b) * sc);
        col = lerp(col, grad, gtherma_fade);
    }

    // CameraFilterPack_Gradients_NeonGradient (EXACT: neon_1.asm)
    if (gneon_on > 0.5 && gneon_fade > 0.0005 && InFilterPass(copy_mode)) {
        float luma = dot(col, float3(0.2126, 0.7152, 0.0722));
        luma = gneon_switch * (1.0 - 2.0 * luma) + luma;
        float r = saturate(luma * 1.3 + 0.1);
        float gt = abs(0.43 - luma) * 1.7;
        float g = saturate(gt * gt);
        float b = saturate(luma * -1.7 + 1.7);
        col = lerp(col, float3(r, g, b), gneon_fade);
    }

    // 6.414：Gradients 族其余 6 支。共同骨架（各支 asm 逐条对齐）：
    //   lum = dot(c, (0.2126,0.7152,0.0722))
    //   L   = _Value*(1-2*lum) + lum          // _Value = filter_Switch/100（.ctor 缺省 1）
    //   out = c + _Value2*(grad - c)          // _Value2 = filter_Fade/100（.ctor 缺省 0）
    if (g2_on > 0.5 && g2_fade > 0.0005 && InFilterPass(copy_mode)) {
        float lum2 = dot(col, float3(0.2126, 0.7152, 0.0722));
        float L = g2_switch * (1.0 - 2.0 * lum2) + lum2;
        int kind = (int)g2_kind;
        float3 grad = col;
        if (kind == 1) {
            // gansi_01.asm：8/4/2 三级量化，再减 2*q/2 ⇒ 每通道 -1/0/+1。
            //   28 个色块实测真值：asm 里的 round_ni 在原版驱动上表现**向零取整**（trunc），
            //   不是四舍五入（如 L=0.949 → 8L=7.59 → q=7 而非 8；4L=3.796 → q=3 而非 4；
            //   q2=trunc(1.5)=1 而非 2）。按实测落 trunc。
            float3 q1 = trunc(L * float3(8.0, 4.0, 2.0));
            float3 q2 = trunc(q1 * 0.5);
            grad = q1 - 2.0 * q2;
        } else if (kind == 2) {
            // gdes_01.asm：低段多项式 + 高段 sqrt/smoothstep 两支，movc 按 0.4 < L 选择
            float p = max(0.8 - 20.0 * L, 0.0);
            float3 low = float3(-0.7, p, 0.0) + float3(0.85, 0.45, 0.5);
            float w = 2.5 * L;
            low = w * w * low + float3(0.7, 0.3, 0.0);
            float t = L - 0.4;
            float u = saturate(2.0 * t);
            float s = u * u * (3.0 - 2.0 * u);
            float z = sqrt(saturate(1.0 - 1.666667 * t));
            float3 hi = sqrt(float3(z * (1.0 - s), z * (1.0 - 0.2 * s), 1.0));
            float m = saturate((1.0 - abs(t)) * 1.5);
            float3 g0 = (0.4 < L) ? hi : low;
            g0 = min(g0, 1.0);
            grad = g0 * m;          // asm 末尾：out = c + Fade*(g*m - c)，与通用 lerp 等价
        } else if (kind == 3) {
            // gfire_01.asm：exp(log(min(L*1.02,1))*(1.7,25,100)) 与 a^5*0.06 取大
            float lg = log(min(L * 1.02, 1.0));
            float3 e = exp(lg * float3(1.7, 25.0, 100.0));
            float a = max(1.0 - abs(L - 0.35), 0.0);
            float a2 = a * a;
            float k = a * a2 * a2 * 0.06;
            grad = max(k.xxx, e);
        } else if (kind == 4) {
            // ghue_01.asm：Hue 条带
            float3 tt = frac(L + float3(1.0, 0.666667, 0.333333));
            tt = tt * 6.0 - 3.0;
            grad = saturate(abs(tt) - 1.0);
        } else if (kind == 5) {
            // gstripe_01.asm：32 级条纹，奇数级 0.8 / 偶数级 1.0（标量 -> 三通道）
            //   与 Ansi 同：量化步用 trunc（实测真值），不是 round。
            float q = trunc(L * 32.0);
            float q2 = trunc(q * 0.5);
            float r = q - 2.0 * q2;
            grad = (r * 0.2 + 0.8).xxx;
        } else if (kind == 6) {
            // gtech_01.asm：exp(log(L+0.01)*(120,10,180))
            grad = exp(log(L + 0.01) * float3(120.0, 10.0, 180.0));
        }
        col = lerp(col, grad, g2_fade);
    }


    // WideScreen 黑边（EXACT：CameraFilterPack/TV_WideScreenHorizontal/Vertical，temp\ws_h.asm、temp\wsv.asm）
    //   PS 反汇编逐条：
    //     d  = |0.5 - uv.y|                              （水平版；垂直版用 uv.x）
    //     t  = saturate((cb0[2].y - d) / cb0[2].z)       （注意是「除以」cb0[2].z）
    //     s  = t*t*(3-2t)                                （smoothstep）
    //     out = c * s                                    （边缘 d>X 时 s=0 ⇒ 纯黑）
    //   ⇒ cb0[2].y = 压暗阈值 X，cb0[2].z = 过渡宽度 Y（= filter_Smooth）。
    //   Size → X 的定标用两点实测（台账 6.80/6.81）：
    //     Size=61（floor 9067 事件）→ 原版 75 px；Size 缺省 → 120 px(=1/9)
    //     bar_uv = 0.1778 * (1 - Size/100)，即 X = 0.5 - bar_uv，缺省 Size 等效 37.5
    //   位置在 bloom 之后：原版黑边是纯黑，同一帧画面里却有红噪雾 ⇒ 黑边最后裁。
    // 6.82 实测修正：Smooth<=0 时谱面的 Size 不生效，黑边取组件缺省 120 px（等效 Size 37.5）
    //   （206.4–206.8 / 198–199 / 209.3 / 211 / 213 s 原版恒 120 px，判据=每行 98 分位 > 12）
    if (fmod(ws_flags, 2.0) > 0.5 && IsFinalPass(copy_mode)) {
        float sm_h = floor(ws_h / 1000.0);
        float size_h = ws_h - sm_h * 1000.0 - 1.0;
        // 2026-12-17：组件缺省（谱里不给 filterProperties）时 Size 原样进 shader，A=0
        //   ⇒ t=sat((d-0)/(-B))=0 ⇒ 整幅乘 0，原版实测整帧全黑（mean 0.000）。
        //   旧的 0.55 兜底会让画面完全不遮，与真值相反。
        float Xh = (size_h > 0.0) ? (size_h * 0.01) : 0.0;
        float Yh = (sm_h > 0.0) ? (sm_h * 0.01) : 0.0004;
        float dh = 1.41421356 * abs(i.uv.y - 0.5);
        float t = saturate((Xh - dh) / max(Yh, 1e-4));
        col *= t * t * (3.0 - 2.0 * t);
    }
    if (fmod(ws_flags, 4.0) > 1.5 && IsFinalPass(copy_mode)) {
        float sm_v = floor(ws_v / 1000.0);
        float size_v = ws_v - sm_v * 1000.0 - 1.0;
        float Xv = (size_v > 0.0) ? (size_v * 0.01) : 0.0;
        float Yv = (sm_v > 0.0) ? (sm_v * 0.01) : 0.0004;
        float dv = 1.41421356 * abs(i.uv.x - 0.5);
        float tv = saturate((Xv - dv) / max(Yv, 1e-4));
        col *= tv * tv * (3.0 - 2.0 * tv);
    }

    // 调试哨兵 0.44：bloom/glow/黑边之后、TV 噪声之前
    if (show_bloom > 0.43 && show_bloom < 0.45) return float4(saturate(col), 1.0);

    // CameraFilterPack_Noise_TV_3（EXACT：temp\ov\sh\noise_tv3_p1.asm + il_all.txt L18755）
    //   PS 反汇编（noise_tv3_p1.asm，与 noise_tv2_p1.dxbc **字节完全相同**）：
    //     uv2   = uv + _TimeX * (10, 0.5)
    //     main  = tex(_MainTex, uv2)
    //     uv3   = uv2 + main.r * _Value3 * 0.03125
    //     noise = tex(Texture2, uv3)
    //     out   = noise + _Value * (noise - main) + _Value2 * main
    //           = lerp(noise, main, 1 + _Value) + _Value2 * noise
    //   IL（il_all.txt，Noise_TV_3.OnRenderImage）：_Value=Fade、_Value2=Fade_Additive、
    //   _Value3=Fade_Distortion，三者都是百分比直接 SetFloat（/100 后使用）。
    //   ⇒ **Fade=0 是「没有效果」**（lerp 权重 1），Fade=-100 才是满屏雪花；
    //     旧实现把权重写成 Fade/100，于是谱面里大量 Fade=0 的短事件被画成纯雪花。
    //   Pass state 是 srcBlend=One / destBlend=Zero（直接覆盖），输出即最终画面。
    //   Unity 的 uv 原点在左下，我们的 uv 原点在左上，所以时间滚动和 x 偏移之外的 y 方向取负。
    if (tvn_on > 0.5 && IsFinalPass(copy_mode)) {
        // uv 溢出要循环（电视卷动），不能用 CLAMP：原版画面在 _TimeX 推进时仍然完整、只被撕裂
        float2 uv2 = float2(i.uv.x + tvn_time * 10.0, i.uv.y - tvn_time * 0.5);
        // 6.210：**必须取合成后的画面**（前景 over 背景层），不能只采样 gScene。
        // 原版 Noise_TV_3 是最后一段 Blit，输入是已经合成好的整屏；分层（HOM 背景累积）后
        // 只取 gScene 会把背景层整块丢掉 —— 实测 86.563 连"背景清成纯蓝"都不影响输出，
        // 说明这一句就是背景层消失的真正原因（不是黑罩、不是黑罩混合方式）。
        // 6.255：noise 的 main 必须取**链上当前结果**。原版 Noise_TV_3 与 VideoBloom 同为相机组件，
        //   `_MainTex` 就是上一步的输出（含 bloom 加回）；旧实现固定取 `SceneColAt(uv2)`，
        //   等于把刚加回的 bloom 整块丢掉 —— 86.708 实测：AddBloom 内部算出的增量是 16/255，
        //   最终画面只多出 4.8/255（0.29×，正好等于 noise 的 (w+additive) 混合权重）。
        float4 mcol = float4(((copy_mode > 6.5 && copy_mode < 7.5) ? col.rgb : SceneColAt(uv2)), 1.0);
        float2 uvn = float2(uv2.x + mcol.r * tvn_dist * 0.03125, uv2.y);
        float4 nz = gNoise.Sample(gNoiseSamp, uvn);
        // shader 原文就是 lerp(noise, main, _Value)：_Value(=Fade)=100 → 原画面，
        // _Value2(=Fade_Additive) 再把主画面加回来。**不要改成 (1+Fade)**：
        // 谱面 floor 2 有一条 `Fade=100, Additive=0` 的开启事件（我们 t=52.125），
        // 原版 52.1 那一帧是亮的（均值 133.4），只有 w=Fade=1 → 恒等才能对上；
        // 用 (1+Fade) 会变成 2*main-noise，实测整帧压到 2.1（纯黑），明显错误。
        // Fade 可负：floor 6718 的 Noise_TV_2 用 -100 → w=-1 → lerp(noise,main,-1)=2*noise-main（高反差雪花）
        float w = clamp(tvn_fade, -1.0, 1.0);
        if (show_bloom > 0.15 && show_bloom < 0.17) return float4(nz.rgb, 1.0);      // 0.16 只看 noise
        if (show_bloom > 0.18 && show_bloom < 0.20) return float4(mcol.rgb, 1.0);    // 0.19 只看 main
        col = float4(lerp(nz.rgb, mcol.rgb, w) + tvn_add * mcol.rgb, 1.0);
    }

    // 6.370：CameraFilterPackLegacy_Noise_TV（Static）。真值 temp\evidence\shaders\noise_tv_leg_1.asm：
    //   uv2 = v0 + _TimeX*(10, 0.5)
    //   o   = _Value*(t0(uv2) - t1(v0)) + t1(v0)   ⇒  lerp(src, 雪花, _Value)
    //   t0 = 256×256 白噪贴图，按 UV 拉伸满屏（屏幕 texel 7.5×4.2 px）；原版材质属性表里没有贴图项
    //        （只有 _MainTex/_TimeX/_ScreenResolution），资源侧查不到它的名字 ⇒ 图案不可对位，判据走统计量。
    //   t1 = Blit 送进来的上一步输出。_Value = fI：I=0 段与 src 逐字节相同、I=100 段整屏雪花（均已实测）。
    //   Unity 的 v 轴向上 ⇒ y 滚动取负（与 Aberration 同一条规律）。
    if (static_on > 0.5 && IsFinalPass(copy_mode)) {
        float2 uvs = float2(i.uv.x + static_time * 10.0, i.uv.y - static_time * 0.5);
        float3 nzs = gStaticNoise.Sample(gNoiseSamp, uvs).rgb;
        col.rgb = lerp(col.rgb, nzs, static_fade);
    }

    // CameraFilterPack_Colors_Brightness (EXACT: bright_1.asm)
    //   o0 = (B < 1) ? tex*B : tex + (B-1)；Blit 到 UNORM RT ⇒ 隐式 saturate
    //   位置：必须落在 Noise_TV / Static 段之后。那两段会用 SceneColAt 重取源重建 col，
    //   把此前的写入整块丢掉（实测：写在 BCS 之后时逐像素零变化，2073600 像素全同）。
    if (cbright_on > 0.5) {
        col = saturate(cbright_val < 1.0 ? col * cbright_val : col + (cbright_val - 1.0));
    }

    // CameraFilterPack_Colors_BleachBypass (EXACT: bleach_ps.asm，ps_4_0)
    //   L      = dot((0.25,0.65,0.10), c.rgb)          dp3 r1.x, (0.25,0.65,0.10), c
    //   k      = sat((L - 0.45) * 10)                  add -0.45 / mul_sat 10
    //   screen = 1 - 2*(1-L)*(1-c)                     mad -2(1-L), (1-c), 1
    //   blend  = 2cL + k*(screen - 2cL)                lerp(2cL, screen, k)
    //   V      = cb0[2].y = _Value
    //   out.rgb = c*(1 - V*c.a) + (c.a*V)*blend ; out.a = c.a
    // 我方 col 恒 alpha=1（UNORM 链）⇒ out = c*(1-V) + V*blend。
    // 位置同 Brightness：必须在 Noise_TV / Static 段之后（它们用 SceneColAt 重取源）。
    if (cbleach_on > 0.5) {
        float3 bc = col;
        float  bl = dot(float3(0.25, 0.65, 0.10), bc);
        float  bk = saturate((bl - 0.45) * 10.0);
        float3 bs = 1.0 - 2.0 * (1.0 - bl) * (1.0 - bc);
        float3 bb = lerp(2.0 * bc * bl, bs, bk);
        col = saturate(bc * (1.0 - cbleach_val) + cbleach_val * bb);
    }

    // CameraFilterPack_Blur_Noise (EXACT: bnoise_01.asm，ps_4_0)
    //   f    = frac(_TimeX)
    //   n    = frac(sin(dot(uv + f, (12.9898,78.233)))*43758.546875) - 0.5
    //   step = _Distance.xy/_ScreenResolution.xy ; base = uv - step/2 ; inc = step/(Level-1)
    //   p    = base + n*inc  （n 同时加到 x、y）；累加 Level 次（每次 += inc），out = sum/Level
    if (bnoise_on > 0.5) {
        int   bn = (int)bnoise_level;
        float bf = round(bnoise_level);
        float2 bstp = float2(bnoise_lx, bnoise_ly) * float2(inv_w, inv_h);
        if (bn > 0 && bf > 1.0) {
            float2 bbase = i.uv - bstp * 0.5;
            float2 binc  = bstp / (bf - 1.0);
            float  bt    = frac(bnoise_time);
            float  bnz   = frac(sin(dot(i.uv + bt.xx, float2(12.9898, 78.233))) * 43758.546875) - 0.5;
            float2 bp = bbase + bnz * binc;
            float3 bacc = SceneColAt(clamp(bp, 0.0, 1.0));
            [loop] for (int bk = 1; bk < bn; ++bk) {
                bp += binc;
                bacc += SceneColAt(clamp(bp, 0.0, 1.0));
            }
            col = bacc / bf;
        }
    }

    // CameraFilterPack_Blur_Dithering2x2 (EXACT: dith_01.asm，ps_4_0)
    //   step = _Distance.xy / _ScreenResolution.xy      (归一化)
    //   base = uv - step*0.5 ;  inc = step/(Level-1)
    //   dith = 0.75 当 (像素i 偶) ∧ (像素j 偶)，否则 0
    //   p    = base + dith*inc ; 共采 Level 次（每次 += inc），out = sum/Level
    // 注：用 SceneColAt 取源（原版每个滤镜是独立的 src→dst Blit，src=上一层输出；
    //   我方单 pass 内取源 ⇒ 多滤镜串联时此处基于源而非当前链，单滤镜谱无差别）。
    if (cdith_on > 0.5) {
        int   dn = (int)cdith_level;
        float df = round(cdith_level);          // asm: round_z(_Level) 当除数，ftoi 当循环上界
        float2 stp = float2(cdith_lx, cdith_ly) * float2(inv_w, inv_h);
        if (dn > 0 && df > 1.0) {
            float2 dbase = i.uv - stp * 0.5;
            float2 dinc  = stp / (df - 1.0);
            int2  dip = int2(i.uv * float2(1.0 / inv_w, 1.0 / inv_h));
            // 对照实验（2026-12-18）：dither 置 0 ⇒ mean|d| 3.811 -> 3.889、dR -0.008 -> -0.107
            //   ⇒ 0.75 那 1/4 像素的偏移是真值，必须保留。
            float ddith = (((dip.x & 1) == 0) && ((dip.y & 1) == 0)) ? 0.75 : 0.0;
            float2 dp = dbase + ddith * dinc;
            float3 dacc = SceneColAt(clamp(dp, 0.0, 1.0));
            [loop] for (int dk = 1; dk < dn; ++dk) {
                dp += dinc;
                dacc += SceneColAt(clamp(dp, 0.0, 1.0));
            }
            col = dacc / df;
        }
    }

    // CameraFilterPack_TV_Artefact (EXACT: arto_01.asm，ps_4_0)
    if (tar_on > 0.5) {
        const float2 K = float2(127.1, 311.7);
        float T = round(tar_time * 12.0);
        // 逐步照抄 asm 的运算顺序：大参数（1e5~1e7）下 1 ulp 的差别就会让 cos 完全换值，
        //   所以不能把 dot/r1 展开成一次 T*T*kN 的常数折叠。
        float argN = (7.2341 * T) * K.x + T * K.y;              // dp2(T*(7.2341,1), K)
        float sc  = cos(argN);
        float n0  = frac(sc * 43758.546875);                    // r0.y = frac(cos)
        // asm: sincos r0.yz, null, r0.yyzy —— dst2=null ⇒ 只有 cos；且 dst.z 用的是
        //   r1.zw = T*(5,1) 那一路的参数（不是同一个 arg）。原先把 n1 当成同一 arg 的 sin 是错的。
        float argB = (5.0 * T) * K.x + T * K.y;
        float n1  = frac(cos(argB) * 43758.546875);
        float P17 = 2.0 * exp(17.0 * log(max(n0, 1.17549435e-38)));

        float4 gq = round(float4(i.uv.x, i.uv.y, i.uv.x, i.uv.y) * float4(24.0, 9.0, 8.0, 4.0)) * T;
        float h2  = frac(cos(dot(gq.xy, K)) * 43758.546875);
        float h3  = frac(cos(dot(gq.zw, K)) * 43758.546875);
        float h2p = h2 * h2; h2p *= h2p; h2p *= h2p;            // h2^8
        float D   = tar_para * h2p * (h3 * h3 * h3) - P17;

        float argA = (T * (7.2341 * T)) * K.x + (T * T) * K.y;  // dp2(T*(7.2341T, T), K)
        float hA   = frac(cos(argA) * 43758.546875);
        float hB   = frac(cos((31.0 * T) * K.x + T * K.y) * 43758.546875);
        // asm: `mul r0.xy, r0.xyxx, l(43758.546875, 0.050000)` —— 同一条 mul 顺手把 D 乘了 0.05
        D *= 0.05;

        float3 src = SceneColAt(i.uv);
        float3 cpos = SceneColAt(clamp(i.uv + float2(hB * D, 0.0), 0.0, 1.0));
        float3 cneg = SceneColAt(clamp(i.uv - float2(n1 * D, 0.0), 0.0, 1.0));
        float3 r3 = float3(src.r, cpos.g, cneg.b);

        float3 r2 = float3(hA, 1.0 - hA * tar_color, 0.5 * hA + 0.5);
        float3 ccol = (r2 * tar_noise - 2.0) * 0.08 + r3;
        col = lerp(src, ccol, tar_fade);
    }

    // CameraFilterPack_TV_Chromatical (EXACT: chroma_01.asm，ps_4_0)
    //   r0 = Speed*TimeX ; r = (sin(12r0)*0.5+1)*((1+cos(6r0))*0.5) ; amp = 0.05*r^3
    //   d  = length(uv-0.5) ; off = amp*(d*Fade)*Intensity
    //   sR = tex(uv.x+off) ; m = tex(uv)         （左偏移采样在 asm 里是死代码，不出图）
    //   bx = sR.r - 0.04*cos(uv.y*800) ; q = 1 - d*0.5 ; c = 0.04*cos(uv.y*800)
    //   out = Fade*(bx*q - m.r, bx*q - m.g, (m.g-c)*q - m.b) + m
    if (ctv_on > 0.5) {
        float cr0 = ctv_speed * ctv_time;
        float cca = cos(6.0 * cr0);
        // asm: sincos r0.xy, null, ... —— dst2 = null ⇒ 只有 cos 输出被保留，第二项也是 cos
        float csa = cos(12.0 * cr0);
        float crr = (csa * 0.5 + 1.0) * ((cca + 1.0) * 0.5);
        float camp = 0.05 * (crr * crr * crr);
        float2 cdv = i.uv - 0.5;
        float cd = length(cdv);
        float coff = camp * (cd * ctv_fade) * ctv_inten;
        float3 cm = SceneColAt(i.uv);
        float3 csr = SceneColAt(clamp(float2(i.uv.x + coff, i.uv.y), 0.0, 1.0));
        float3 csl = SceneColAt(clamp(float2(i.uv.x - coff, i.uv.y), 0.0, 1.0));
        // asm: mad r0.xzw, -cos*0.04, r2.xxyz  —— 目标 mask xzw 取 swizzle 的分量 0/2/3，
        //   即 (sR.r-c, m.g-c, sL.b-c)：经典三分量错位（红取右、绿取中、蓝取左）
        float cc4 = 0.04 * cos(i.uv.y * 800.0);
        float cq  = 1.0 - cd * 0.5;
        float3 cb3 = float3(csr.r, cm.g, csl.b) - cc4;
        float3 cpre = cb3 * cq - cm;
        col = ctv_fade * cpre + cm;
    }

    // CameraFilterPack_TV_Noise (EXACT: tvn_01.asm，ps_4_0 全 16 条 + RenderDoc CB 真值)
    //   q  = round(_TimeX * 20)                     // CB res2.x，实测 7.117165 ⇒ 142
    //   qx = round(u * 1280), qy = round(v * 720)   // 网格 1280×720 ⇒ 屏上块宽 1.5 px
    //   px = qx * 0.000781,  py = qy * 0.001389     // **字面量**，不是 1/1280、1/720（差 3e-4 相对量）
    //   x  = q*px*12.9898 + q*py*78.233             // asm 顺序：先 q*px，再 dp2；不可换成 (q*qx)*const
    //   h  = frac(sin(x) * 43758.546875) * _Fade
    //   out.rgb = in.rgb * (1 - h)                  // asm: mad(o, h, (0,0,0,1)-sample, sample)
    //   sin 而非 cos：asm 是 `sincos r0.x, null, r0.x` ⇒ dst0 = sin（fxc 实测语义）
    //   ⚠ x ≈ 5.6e3，sincos 的 range-reduction 由驱动实现：本机实测
    //     原版(D3D11/SM4 由游戏驱动) / 我方 SM4 探针(temp\d11_sincos.cpp) / 我方 D3D12 SM5.1
    //     三者两两 corr≈0、mae≈0.33（独立均匀分布），即图案相位不可跨路径复现。
    //     ⇒ 保留真值公式与强度/块宽，不追求逐像素；这也是本支无法"再逼近"的物理原因。
    if (tvq_on > 0.5) {
        float q = round(tvq_time * 20.0);
        precise float px = round(i.uv.x * 1280.0) * 0.000781;
        precise float py = round(i.uv.y * 720.0) * 0.001389;
        precise float ax = q * px;
        precise float ay = q * py;
        float hn = frac(sin(dot(float2(ax, ay), float2(12.9898, 78.233))) * 43758.546875);
        col *= (1.0 - hn * tvq_fade);
    }

    // CameraFilterPack_Distortion_Dream2 (EXACT: dd2_01.asm)
    // 路径2：两段首段(mode6)跳过，回采交给末段块(mode7)采 gPost；仅单段(mode0)回采 gScene。
    //   分组拓扑：P2=8.0 独立跑 Dream2，采上游 gWork1（ChainColAt），不回采 gScene。
    if (dd2_on > 0.5 && (copy_mode < 0.5 || (copy_mode > 7.5 && copy_mode < 8.5))) {
        float T = dd2_time;
        float v = 1.0 - i.uv.y;
        float su = i.uv.x * dd2_speed + dd2_dist * T;
        float sv = v * dd2_speed + dd2_dist * T;
        float aa = 1.0 + 0.5 * sin(su);
        float bb = 1.0 + 0.5 * cos(sv);
        float rx = aa + sin(bb);
        float ry = cos(aa) + bb;
        float2 uv2 = float2((i.uv.x + 0.02 * rx) * 0.9, 1.0 - (v + 0.02 * ry) * 0.9);
        col = (copy_mode > 7.5) ? ChainColAt(uv2) : SceneColAt(uv2);
    }

    // CameraFilterPack_Distortion_Flag (EXACT: df_01.asm)
    //   dx = 0.0266*cos(4(v+T)) + 0.003*cos(8(v+T)) + 0.0025*cos(40(v+T))
    //   dy = 0.01*cos(10(u+T)) + 0.05*cos(5(v+T)) + 0.004*cos(30(u+T))
    //   out = ((D*dx + u+T + 0.11)*0.79, (D*dy + v+T + 0.11)*0.79)
    if (dfg_on > 0.5) {
        float T = dfg_time;
        float uu = i.uv.x, vv = i.uv.y;
        float c4 = cos((vv + T) * 4.0), c8 = cos((vv + T) * 8.0), c40 = cos((vv + T) * 40.0);
        float c5 = cos((vv + T) * 5.0);
        float cu10 = cos((uu + T) * 10.0), cu30 = cos((uu + T) * 30.0);
        float dy = cu10 * 0.01 + c5 * 0.05 + cu30 * 0.004;
        float yy = dfg_dist * dy + vv;
        float dx = c4 * 0.0266 + c8 * 0.003 + c40 * 0.0025;
        float xx = dfg_dist * dx + uu;
        col = SceneColAt(float2((xx + 0.11) * 0.79, (yy + 0.11) * 0.79));
    }

    // CameraFilterPack_TV_VHS (EXACT: tvh_01.asm，ps_4_0)
    //   T = _TimeX
    //   h_z = frac(cos(v*11.9898 + (T+2)*75.133)*43528.148)   ← 同理 h_y (T+1)、h_x (v*11.9898+T*75.133)
    //   h_x2= frac(cos(T*11.9898 + v*75.133)*43528.148)
    //   uv1.x = u + (h_x2-0.5)/Cryptage
    //   b = frac(T*Calibrage + (1-v)) + (frac(cos(T*87.1228)*43528.148)-0.5)/Parasite ; uv1.y = 1-b
    //   c = tex(uv1) + 0.1*(h-0.5)（三通道各自 h）
    //   H = frac(cos((floor(b*80)+T)*11.9898 + floor(uv1.x*50)*75.133)*43528.148)
    //   cond = (11.5-30*uv1.y < H) || (H < 1.5-5*uv1.y)   ⇒ cond ? c : c+WhiteParasite
    if (tvh_on > 0.5) {
        const float2 K2 = float2(11.9898, 75.133);
        float T = tvh_time;
        float v = 1.0 - i.uv.y, u2 = i.uv.x;
        float rz = frac(sin(dot(float2(v, T + 2.0), K2)) * 43528.148438);
        float ry = frac(sin(dot(float2(v, T + 1.0), K2)) * 43528.148438);
        float rx = frac(sin(dot(float2(v, T), K2)) * 43528.148438);
        float h2 = frac(sin(dot(float2(T, v), K2)) * 43528.148438);
        float jx = (h2 - 0.5) / tvh_cryp;
        float b = frac(T * tvh_cali + v) + (frac(sin(T * 87.1228) * 43528.148438) - 0.5) / tvh_para;
        float2 uv1 = float2(u2 + jx, 1.0 - b);
        float3 c0 = SceneColAt(uv1);
        float3 nz = float3(rx, ry, rz) - 0.5;
        float3 cbase = c0 + nz * 0.1;
        float3 cwhite = cbase + tvh_white;
        float hb = frac(sin(dot(float2(floor(b * 80.0) + T, floor(uv1.x * 50.0)), K2)) * 43528.148438);
        float z1 = 11.5 - 30.0 * uv1.y;
        float z2 = 1.5 - 5.0 * uv1.y;
        bool cond = (z1 < hb) || (hb < z2);
        col = cond ? cbase : cwhite;
    }

    // CameraFilterPack_Distortion_Dream (EXACT: cd_01.asm，ps_4_0)
    //   t = _TimeX*0.75 ; s = (cos t, sin t)
    //   uv1 = (s + uv) * Distortion * 0.15 ; a = tex(uv1)
    //   uv2 = (a.r * Distortion * 0.05 + uv.x, uv.y) ; out = tex(uv2)
    if (dd_on > 0.5) {
        float dt0 = dd_time * 0.75;
        float2 duv1 = (float2(cos(dt0), sin(dt0)) + i.uv) * dd_dist * 0.15;
        float dar = SceneColAt(duv1).r;
        float2 duv2 = float2(dar * dd_dist * 0.05 + i.uv.x, i.uv.y);
        col = SceneColAt(duv2);
    }

    // CameraFilterPack_FX_Glitch2 (EXACT: gl2_01.asm，ps_4_0)
    //   取 (0.5,0.5) 的亮度 c0，用大于/小于 0.2/0.4/0.6/0.8 分出 5 档取样横坐标，
    //   再用两行 (y=0.25 / y=0.35) 的亮度做哈希分形混合，得到 RGB 增益 gain，
    //   最后 out = src*(1 + Glitch*(gain-1))。
    //   asm 里的 sincos 绝大多数 dst2=null（只有 cos）；两处例外是
    //   `sincos null, r0.z, r0.x`（sin(c0.x)）与 `sincos null, r0.yw, r3.yyyz`（sin(179x), sin(0.8468x)）。
    if (gl2_on > 0.5) {
        // EXACT: gl2_01.asm ps_4_0 逐条落码；cb2.y=_TimeX 时间（shader 未声明 _Glitch），cb4=ScreenResolution。
        // sincos 定论：dst0=sin、dst1=cos（dst 置 null 只丢弃那一路）。
        float2 glpx = float2(uv.x, 1.0 - uv.y);             // L29 归一化底原点坐标
        float3 src = SceneColAt(i.uv);
        float c0 = SceneColAt(float2(0.5, 0.5)).x;         // L27
        float lt1 = c0 < 1.0;                              // L28
        // L30 r1 = px + (100.05, -0.5, -0.5, -0.5)
        float r1x = glpx.x + 100.050003;
        float r1y = glpx.y - 0.5;
        float r1z = glpx.x - 0.5;
        float r1w = glpx.y - 0.5;
        // L32
        float r3x = r1z * 500000.0;
        float r3y = r1w * 500000.0;
        float r3z = r1z * 0.000045;
        float r3w = r1w * 0.000045;
        // L33
        float2 r0yz = lt1 > 0.5 ? float2(r3z, r3w) : float2(r1z, r1w);
        float4 r4 = (c0 < float4(0.2, 0.4, 0.6, 0.8)) ? 1.0 : 0.0;  // L34
        r0yz = r4.w > 0.5 ? float2(r3x, r3y) : r0yz;       // L35
        // L36
        float b3x = r1x * 0.00005, b3y = r1y * 0.00005;
        float b3z = r1z * 0.00045, b3w = r1w * 0.00045;
        r0yz = r4.z > 0.5 ? float2(b3z, b3w) : r0yz;       // L37
        r0yz = r4.y > 0.5 ? float2(b3x, b3y) : r0yz;       // L38
        float2 r1xy = r4.x > 0.5 ? float2(r1z, r1w) : r0yz; // L39

        float a3 = SceneColAt(float2(r1xy.x, 0.25)).x;    // L41
        float a4 = SceneColAt(float2(r1xy.x, 0.35)).x;     // L42
        float sa4 = sin(a4);                               // L43 dst0=sin(a4)
        float lz = sin(6.931472 * log(max(a3, 1.17549435e-38))) * 200.0; // L44-47 sin
        float ry = lz * r1xy.x;                            // L48-49 rx/ry/rz
        float rz = lz * r1xy.y;
        float cosc0 = cos(c0);                             // L49 dst1=cos(c0)
        // L50 r3 = r0.x(c0) * (179, 2.25, 0.8468)；三路操作数是中心亮度 c0，不是 uv.x。
        float mad1 = rz * 40005.0 + cosc0;                  // L51
        float smad = sin(mad1);                            // L52 dst0=sin
        float m2 = sa4 * smad + ry;                        // L53
        float rx = (sa4 < 0.5) ? m2 : ry;                   // L54-55
        float sin179 = sin(c0 * 179.0);                    // L56
        float cos225 = cos(c0 * 2.25);                     // L57
        float cos084 = cos(c0 * 0.8468);
        float gx = sin179 * rx;                             // L58
        float gy = sin179 * rz;
        float f1 = frac(gx);                                // L59
        float f2 = frac(gy);
        float n1 = floor(gx);                               // L60 round_ni=floor(-∞)
        float n2 = floor(gy);
        float q = n2 * 59.0 + n1;                           // L61
        float u1 = (3.0 - 2.0 * f1) * f1 * f1;             // L62-64
        float u2 = (3.0 - 2.0 * f2) * f2 * f2;
        float h0 = frac(sin(q) * 43812.175781);             // L66-68
        float g0 = cos225 * 0.4;                            // L67
        float g2 = cos084 * 0.8;
        float hx0 = frac(sin(q + 1.0) * 43812.175781);     // L69-71
        float hy0 = frac(sin(q + 59.0) * 43812.175781);
        float hz0 = frac(sin(q + 60.0) * 43812.175781);
        float t1 = u1 * (hz0 - hy0) + hy0;                  // L72-73
        float nz = u1 * (hx0 - h0) + h0;                    // L74-75
        nz = u2 * (t1 - nz) + nz;                           // L76-77
        g0 = nz * 6.2384 + g0;                              // L78
        g2 = nz * 6.2384 + g2;
        float m3 = cosc0 * nz * 6.238;                      // L79-80
        float gainR = frac(sin(m3) * 43812.175781);         // L81-83
        float gainG = frac(sin(g0) * 43812.175781);         // L84-86 G=sin(g0)
        float gainB = frac(sin(g2) * 43812.175781);         // B=sin(g2)（L84 dst0=sin）
        col = src * (1.0 + gl2_amt * (float3(gainR, gainG, gainB) - 1.0)); // L87-88
    }

    // CameraFilterPack_TV_Distorted (EXACT: tvd_01.asm，ps_4_0)
    //   d = _Distortion*(0.004*h1*cos(25*T*y/35) + 0.003*hz*cos(80*T*y/35))
    //   h1 = frac(cos(dot((T,25y),K))*43758.55) ; hz = frac(cos(dot((15T,80y),K))*43758.55)
    //   out = (tex(x+d-RGB).r, tex(x+d).g, tex(x+d+RGB).b) - 0.04*cos(800y)
    if (tvd_on > 0.5) {
        float tT = tvd_time;
        float ty = i.uv.y;
        float t1 = frac(cos(dot(float2(tT, ty * 25.0), float2(12.9898, 78.233))) * 43758.546875);
        float tz = frac(cos(dot(float2(15.0 * tT, ty * 80.0), float2(12.9898, 78.233))) * 43758.546875);
        float c1 = cos(80.0 * ty * tT * 0.0285714);
        float c2 = cos(25.0 * ty * tT * 0.0285714);
        float td = tvd_dist * (0.004 * t1 * c2 + 0.003 * tz * c1);
        float txx = i.uv.x + td;
        float3 ca = SceneColAt(clamp(float2(txx + tvd_rgb, ty), 0.0, 1.0));
        float3 cb = SceneColAt(clamp(float2(txx, ty), 0.0, 1.0));
        float3 cc = SceneColAt(clamp(float2(txx - tvd_rgb, ty), 0.0, 1.0));
        col = float3(cc.r, cb.g, ca.b) - 0.04 * cos(ty * 800.0);
    }

    // CameraFilterPack_Color_Noise (EXACT: colornoise_01.asm，ps_4_0)
    //   r0.xy = uv*ST.xy + ST.zw（ST 缺省 (1,1,0,0)）
    //   n     = frac(sin(dot(r0.xy, (12.9898, 78.233))) * 43758.546875)
    //   out   = lerp(src, n, cb0[2].y = _Noise)
    // 噪点图案与 uv 绑定、**不随时间变化**（ps 不读 _TimeX）；n 是标量 ⇒ 灰度。
    // 位置：与 Brightness / Bleach 同段（在 Noise_TV / Static 之后，它们会 SceneColAt 重取源）。
    if (cnoise_on > 0.5) {
        // 相位：实测「i.uv（像素中心）」与「i.uv - 半像素」两版逐像素差 mean|d| 8.48 vs 8.50，
        //   均值一致而图案不可对齐 ⇒ 相位由原版 RT 采样网格决定，保留 i.uv（不改）。
        float cn = frac(sin(dot(i.uv, float2(12.9898, 78.233))) * 43758.546875);
        col = lerp(col, float3(cn, cn, cn), cnoise_val);
    }

    // 6.415：Edge 四支（ebl / egold / esob / esig _01.asm，ps_4_0，均不读 _TimeX）
    //   全部是"邻域运算 → 替换整幅颜色"，用 edge_fade 与当前 col 做 lerp（CPU 侧 0/1 权重）。
    if (edge_fade > 0.0001) {
        int ek = (int)(edge_kind + 0.5);
        float3 eout = col;
        if (ek == 1) {
            // Edge_BlackLine：5×5 核（中心 24、其余 -1，偏移步长 0.01 屏），sum.r+sum.g+sum.b < 2.4 → 黑
            float3 esum = float3(0.0, 0.0, 0.0);
            [unroll] for (int bi = 0; bi < 5; bi++) {
                [unroll] for (int bj = 0; bj < 5; bj++) {
                    float bw = (bi == 2 && bj == 2) ? 24.0 : -1.0;
                    esum += bw * SceneColAt(i.uv + float2(float(bj - 2), float(bi - 2)) * 0.01);
                }
            }
            eout = (esum.r + esum.g + esum.b < 2.4) ? float3(0.0, 0.0, 0.0) : esum;
        } else if (ek == 2) {
            // Edge_Golden：四角 ±1.5 px，dp3(1/3) 亮度；dx=lum(TR)-lum(BL)、dy=lum(TL)-lum(BR)
            //   g = sqrt(max(|dx|,|dy|))；out = g*(4.5,1.8,-1.5) + (0.1,0.18,0.3)
            float3 gtl = SceneColAt(i.uv + float2(-1.5 * inv_w, -1.5 * inv_h));
            float3 gtr = SceneColAt(i.uv + float2( 1.5 * inv_w, -1.5 * inv_h));
            float3 gbl = SceneColAt(i.uv + float2(-1.5 * inv_w,  1.5 * inv_h));
            float3 gbr = SceneColAt(i.uv + float2( 1.5 * inv_w,  1.5 * inv_h));
            const float G3 = 0.333333;
            float gdx = dot(gtr, G3) - dot(gbl, G3);
            float gdy = dot(gtl, G3) - dot(gbr, G3);
            float gg = sqrt(max(abs(gdx), abs(gdy)));
            eout = gg * float3(4.5, 1.8, -1.5) + float3(0.1, 0.18, 0.3);
        } else if (ek == 3) {
            // Edge_Sobel：3×3，单点值 = length(c)；gx=(BL+2ML+TL)-(BR+2MR+TR)、gy=(BL+2BC+BR)-(TL+2TC+TR)
            float3 sTL = SceneColAt(i.uv + float2(-inv_w,  inv_h));
            float3 sTC = SceneColAt(i.uv + float2(0.0,     inv_h));
            float3 sTR = SceneColAt(i.uv + float2( inv_w,  inv_h));
            float3 sML = SceneColAt(i.uv + float2(-inv_w,  0.0));
            float3 sMR = SceneColAt(i.uv + float2( inv_w,  0.0));
            float3 sBL = SceneColAt(i.uv + float2(-inv_w, -inv_h));
            float3 sBC = SceneColAt(i.uv + float2(0.0,    -inv_h));
            float3 sBR = SceneColAt(i.uv + float2( inv_w, -inv_h));
            float lTL = length(sTL), lTC = length(sTC), lTR = length(sTR);
            float lML = length(sML), lMR = length(sMR);
            float lBL = length(sBL), lBC = length(sBC), lBR = length(sBR);
            float gx = (lBL + 2.0 * lML + lTL) - (lBR + 2.0 * lMR + lTR);
            float gy = (lBL + 2.0 * lBC + lBR) - (lTL + 2.0 * lTC + lTR);
            float gm = sqrt(gx * gx + gy * gy);
            eout = float3(gm, gm, gm);
        } else {
            // Edge_Sigmoid：3×3（中心 8、其余 -1）三通道总和
            //   t = sum/(10-_Gain) - 0.18；v = 1/(1+exp(-12.984256*t))；out = 2*(1-v)
            float3 ssum = SceneColAt(i.uv) * 8.0;
            [unroll] for (int si = -1; si <= 1; si++) {
                [unroll] for (int sj = -1; sj <= 1; sj++) {
                    if (si == 0 && sj == 0) continue;
                    ssum -= SceneColAt(i.uv + float2(float(sj) * inv_w, float(si) * inv_h));
                }
            }
            float stot = ssum.r + ssum.g + ssum.b;
            float st = stot / (10.0 - edge_gain) - 0.18;
            float sv = 1.0 / (1.0 + exp(-12.984256 * st));
            float so = 2.0 * (1.0 - sv);
            eout = float3(so, so, so);
        }
        col = lerp(col, eout, saturate(edge_fade));
    }

    // 6.423：CameraFilterPack_Drawing_Lines（dl_01.asm，ps_4_0）逐指令直译
    //   m = max(r,g,b)；fA = frac((P+345.678)*(u+v+500))；fB = frac(m*S)
    //   q = (fA < fB) ? ceil(m*S) : floor(m*S)；out = q / S（灰阶三通道同值）
    //   ⚠ DXBC 的 round_ni = floor（负无穷）、round_pi = ceil（正无穷），不是「就近取整」。
    //     整条 shader 是**有序抖动**：按 fA 的相位决定这一像素朝上还是朝下取整。
    if (dlines_on > 0.5) {
        float2 uvp = i.uv;            // 取色用 i.uv（顶原点，采样位置正确）
        float m = max(max(SceneColAt(uvp).r, SceneColAt(uvp).g), SceneColAt(uvp).b);
        // fA 的相位用原版 Unity 的 uv（底原点）：v_flip = 1 - uv.y。
        // (u+v+500)*345.678 对 v 的 1.0 偏移极敏感（相位只差 0.678），不翻会整片错相。
        float vf = 1.0 - uvp.y;
        float fA = frac((dlines_p + 345.678009) * (uvp.x + vf + 500.0));
        float ms = m * dlines_s;
        float fB = frac(ms);
        float fl = floor(ms);   // round_ni
        float rpi = ceil(ms);   // round_pi
        float q = (fA < fB) ? rpi : fl;
        float g = q / dlines_s;
        col = float3(g, g, g);
    }

    // 6.430：CameraFilterPack_Colors_NewPosterize（q_Colors_NewPosterize_01.asm，ps_4_0）
    //   c^Gamma → floor(c*Colors)/Colors → ^(1/Gamma)；o = (r*0.399, g*Green_Mod, b*0.314)
    if (np_on > 0.5) {
        float g1 = np_gamma, nn = max(np_colors, 1e-6);
        float3 c = max(col, 0.0);
        c = pow(c, g1);
        c = floor(c * nn) / nn;
        c = pow(max(c, 0.0), 1.0 / max(g1, 1e-6));
        col = float3(c.r * 0.399, c.g * np_green, c.b * 0.314);
    }

    // 6.433：CameraFilterPack_Color_RGB（color_rgb.asm，31 行）：mul o0.xyzw, r0.xyzw, cb0[4]
    //   ⇒ 整帧乘 _ColorRGB（.ctor (1,1,1,1) = 恒等；谱面 hex "4080ff" ⇒ .25/.502/1.0）
    if (rgbmul_on > 0.5) {
        col.rgb = col.rgb * float3(rgbmul_r, rgbmul_g, rgbmul_b);
    }

    // 6.431：CameraFilterPack_Colors_Adjust_ColorRGB（colrgb.asm，ps_4_0，31 行）
    //   mad  → 只做 uv 变换（无 _MainTex_ST 偏移）
    //   add r0.xyz, r0.xyzx, cb0[2].yzwy   ⇒ 逐通道 + (Red, Green, Blue)
    //   add o0.xyz, r0.xyzx, cb0[3].xxxx   ⇒ 全通道 + Brightness
    if (cargb_on > 0.5) {
        col.rgb = col.rgb + float3(cargb_r, cargb_g, cargb_b) + cargb_br;
    }

    // 6.427：CameraFilterPack_Colors_Threshold（q_Colors_Threshold_01.asm，ps_4_0）
    //   lum = dot(c, 0.33)；x = saturate((lum - _Distortion)*999.999939)；out = x*x*(3-2x)
    if (thr_on > 0.5) {
        float lum_t = dot(col, float3(0.33, 0.33, 0.33));
        float xt = saturate((lum_t - thr_val) * 999.999939);
        col = xt * xt * (3.0 - 2.0 * xt);
    }

    // 6.426：CameraFilterPack_FX_Scan（fxs_01.asm，ps_4_0）逐指令直译
    //   cb0[2] = (_TimeX, _Value=Size, _Value2=Speed, _Value3)：asm 里 `.z*.x` 就是 Speed*TimeX，
    //   `.x*5` 就是 TimeX*5（探针实测 Size=0.025、Speed=1、TimeX≈8.5 ⇒ 带宽只有 ±0.025，几乎是空操作，
    //   原版帧与无滤镜帧 99.94% 像素相同的实测结果与此吻合）。
    //   x = u - 0.4 - frac(sin(ph)*2/3)，ph = Speed*TimeX；lo = 4x - Size，hi = 4x + Size
    //   R < lo ⇒ 原样；R < hi ⇒ 取 (u+sin(9*ph), v + 5*TimeX) 再加 (1,-1,-1)；否则原样
    if (fxscan_on > 0.5) {
        float T = fxscan_time, Sz = fxscan_size, Sp = fxscan_speed;
        float3 c0 = SceneColAt(i.uv);
        float ph = Sp * T;
        float x = (i.uv.x - 0.4) - frac(sin(ph) * 0.666667);
        float lo = x * 4.0 - Sz;
        float hi = x * 4.0 + Sz;
        if (c0.r >= lo) {
            if (c0.r < hi) {
                float2 uv2 = float2(i.uv.x + sin(ph * 9.0), i.uv.y - 5.0 * T);
                col = SceneColAt(uv2) + float3(1.0, -1.0, -1.0);
            }
        }
    }

    // 6.425：CameraFilterPack_FX_Grid（fxg_01.asm，ps_4_0）逐指令直译
    //   su=u*60, sv=v*35.3；lX=mean(采样(floor(su)/60, v))，lY=mean(采样(u, floor(sv)/35.3))
    //   dX = frac(su)-0.15S-(1-0.3S)lX；dY = frac(sv)-0.15S-(1-0.3S)lY；thr=0.15S
    //   hit = |dX|<thr || |dY|<thr；out = (0, hit?avg:0.3avg, 0)
    if (fxgrid_on > 0.5) {
        float S = fxgrid_s;
        float vb = 1.0 - i.uv.y;                  // 原版 uv 底原点
        float2 sv = float2(i.uv.x * 60.0, vb * 35.3);
        float2 iu = floor(sv);
        float2 fr = frac(sv);
        float lY = dot(SceneColAt(float2(i.uv.x, 1.0 - iu.y * 0.028329)), float3(0.33, 0.33, 0.33));
        float lX = dot(SceneColAt(float2(iu.x * 0.016667, 1.0 - vb)), float3(0.33, 0.33, 0.33));
        float k = 1.0 - 0.3 * S;
        float thr = 0.15 * S;
        float dY = fr.y - 0.15 * S - k * lY;
        float dX = fr.x - 0.15 * S - k * lX;
        float hit = (abs(dY) < thr || abs(dX) < thr) ? 1.0 : 0.0;
        float avg = 0.5 * (lX + lY);
        float gy = hit > 0.5 ? avg : 0.3 * avg;
        col = float3(0.0, gy, 0.0);
    }

    // 6.422：CameraFilterPack_Drawing_Comics（dc_01.asm，ps_4_0）逐指令直译
    //   v = (c*8.88 - 0.5)*8.39 + 0.5；mask = (v.r>0.9 && v.g<0.4 && v.b<0.4) ⇒ 纯红
    //   x = saturate((c.r - DotSize)*10)，s = x²(3-2x)，其余输出灰度 s
    if (comics_on > 0.5) {
        float3 c = SceneColAt(i.uv);
        float3 v = (c * 8.88 - 0.5) * 8.39 + 0.5;
        float m = (v.r > 0.9 && v.g < 0.4 && v.b < 0.4) ? 1.0 : 0.0;
        float x = saturate((c.r - comics_dot) * 10.0);
        float st = x * x * (3.0 - 2.0 * x);
        col = (m > 0.5) ? float3(1.0, 0.0, 0.0) : float3(st, st, st);
    }

    // 6.421：CameraFilterPack_Drawing_Toon（dtoon_01.asm，ps_4_0）逐指令直译
    //   抽头（d = DotSize*0.001953）：l0=(u,v) lB=(v+d,u+d)[uv 互换] lC=(u-d,v+d)
    //                                 lD=(u-d,v-d) lE=(u+d,v-d)
    //   A  = lB + 2*l0 + lC - 2*lD - lE；Bv = lB + lE - lD - lC
    //   edge = (0.04 < A² + Bv²) ? 1 : 0
    //   asm 64 行 `mul r0.yzw, r0.yyyy, r3.xxyz` ⇒ 通道错位：输出 R=G=q(r)、B=q(g)
    //     q(x) = ( round(5*pow(2.5*x*rsqrt(dot(c,c)), 0.65)) * 0.2 )^(1/0.65)
    //   若 12.8*(B + edge) < R ⇒ 全黑（纯红块等会走这条路）
    //   luma = dot(c, (0.2126,0.7152,0.0722))，按 0.25/0.5/0.75/0.95 出 (X,Y,luma)
    if (toon_on > 0.5) {
        // ⚠ 两条回改（2026-12-18，orbitprobe 取到 Threshold/DotSize 真值后重解 asm）：
        //   1) DXBC round_ni = floor（不是就近取整）；round_pi = ceil。
        //   2) 原版 uv 是底原点，我们 i.uv 是顶原点 ⇒ 所有 dv 取反。
        //   q(x) = ( floor(5*pow(2.5*x*rsqrt(dot(c,c)+1), 0.65)) * 0.2 )^(1/0.65)，三个通道各自算
        float d = toon_dot * 0.001953;
        float3 c0 = SceneColAt(i.uv);
        float3 c2 = SceneColAt(float2(i.uv.x, i.uv.y - d));          // (u, v+d)
        float3 c3 = SceneColAt(float2(i.uv.x + d, i.uv.y - d));      // (u+d, v+d)
        float3 c4 = SceneColAt(float2(i.uv.x - d, i.uv.y - d));      // (u-d, v+d)
        float3 c5 = SceneColAt(float2(i.uv.x - d, i.uv.y + d));      // (u-d, v-d)
        float3 c6 = SceneColAt(float2(i.uv.x + d, i.uv.y + d));      // (u+d, v-d)
        const float4 LW = float4(0.1125, 0.22125, 0.04125, 0.25);
        float l2 = dot(float4(c2, 1.0), LW);
        float l3 = dot(float4(c3, 1.0), LW);
        float l4 = dot(float4(c4, 1.0), LW);
        float l5 = dot(float4(c5, 1.0), LW);
        float l6 = dot(float4(c6, 1.0), LW);
        float A2 = l3 + 2.0 * l2 + l4 - 3.0 * l5 - l6;
        float B2 = l3 + l6 - l5 - l4;
        float edge = ((A2 * A2 + B2 * B2) > 0.04) ? -1.0 : 0.0;   // asm: and r0.x,lt,0xbf800000 ⇒ -1
        float nrm = rsqrt(max(dot(float4(c0, 1.0), float4(c0, 1.0)), 1e-8));  // dp4 c,c 含 alpha=1
        float qr = pow(0.2 * floor(5.0 * pow(max(2.5 * c0.r * nrm, 1e-6), 0.65)), 1.538462);
        float qg = pow(0.2 * floor(5.0 * pow(max(2.5 * c0.g * nrm, 1e-6), 0.65)), 1.538462);
        float qb = pow(0.2 * floor(5.0 * pow(max(2.5 * c0.b * nrm, 1e-6), 0.65)), 1.538462);
        float3 ct = float3(qr, qg, qb) * toon_thr + edge;
        if (12.8 * (ct.z + ct.x) < ct.y) ct = 0.0;
        float lum = dot(ct, float3(0.2126, 0.7152, 0.0722));
        float Yv = 0.0, Zv = 0.0;
        if (lum > 0.25) { Yv = 0.5 * lum;  Zv = 0.75 * lum; }
        if (lum > 0.50) { Yv = 0.7 * lum;  Zv = 0.90 * lum; }
        if (lum > 0.75) { Yv = 0.5 * lum;  Zv = lum; }
        float ox = (lum > 0.95) ? lum : Yv;
        float oy = (lum > 0.95) ? lum : Zv;
        col = float3(ox, oy, lum);
    }

    // 6.420：CameraFilterPackLegacy_FX_8bits_gb（f8gb_01.asm，ps_4_0）
    //   IL：Blit 到 160×144 临时靶（filterMode=Point 再放大）⇒ 每格 12×7.5 px
    //   d_i = |c³ - pal_i³|²（c = 采样色 + _Distortion）
    //   ratio = 次近/(次近+最近)；A = hash*0.75 + ratio；B = 2v - 2·round(v)；dith = A < B
    //   out = dith ? 最近色链 : pal0
    if (gb_on > 0.5) {
        const float3 GB0 = float3(0.03, 0.16, 0.33);
        const float3 GB1 = float3(0.13, 0.43, 0.37);
        const float3 GB2 = float3(0.47, 0.69, 0.42);
        const float3 GB3 = float3(0.68, 0.79, 0.27);
        float2 gq = (floor(i.uv * float2(160.0, 144.0)) + 0.5) / float2(160.0, 144.0);
        float vb = 1.0 - i.uv.y;                       // 原版 uv 底原点
        float3 c = SceneColAt(gq) + gb_bright;
        float3 c3 = c * c * c;
        float3 q0 = c3 - GB0 * GB0 * GB0, q1 = c3 - GB1 * GB1 * GB1;
        float3 q2 = c3 - GB2 * GB2 * GB2, q3 = c3 - GB3 * GB3 * GB3;
        float d0 = dot(q0, q0), d1 = dot(q1, q1), d2 = dot(q2, q2), d3 = dot(q3, q3);
        float f0 = (d0 < 1000.0) ? 1.0 : 0.0;
        float m01 = min(d0, 1000.0);
        float B = (d1 < m01) ? 1.0 : 0.0;
        float y2 = (d1 < m01) ? d1 : m01;
        float z2 = 1000.0;
        float C = (d2 < y2) ? 1.0 : 0.0;
        float y3 = (d2 < y2) ? d2 : y2;
        float z3 = (d2 < y2) ? y2 : z2;
        float D = (d3 < y3) ? 1.0 : 0.0;
        float dmin = (d3 < y3) ? d3 : y3;
        float dmax = (d3 < y3) ? y3 : z3;
        float ratio = dmax / max(dmax + dmin, 1e-9);
        // asm: round_ni(sin(round_ni(TimeX))) 后 frc；sincos 分别取 sin(xx)/cos(zz)
        float seed = frac(sin(floor(gb_time)));
        float ax = gq.x * 0.5 + seed;
        float ay = vb * 0.5 + seed;
        float zz = 17.0 * ax + 0.1 * ay;
        float xx = 13.0 * ay + ax;
        float hv = frac((abs(sin(xx)) + 0.1) * (sin(zz) * 10000.0));
        float A = hv * 0.75 + ratio;
        // asm: r0.w = r1.z + r1.w = u + v；再 -2*round_ni((u+v)/2)
        float uv2 = gq.x + vb;
        float sThr = uv2 - 2.0 * floor(uv2 * 0.5);
        float cond = (A < sThr) ? 1.0 : 0.0;
        float3 A0 = f0 * GB0;                                  // in-range 基色
        float3 chainB = (B > 0.5) ? GB1 : A0;                  // r2
        float3 chThen = (D > 0.5) ? ((C > 0.5) ? GB2 : chainB)
                                  : ((C > 0.5) ? chainB : ((B > 0.5) ? A0 : 0.0));
        float3 chElse = (D > 0.5) ? GB3 : ((C > 0.5) ? GB2 : chainB);
        col = (cond > 0.5) ? chThen : chElse;
    }

    // 6.417：CameraFilterPack_Drawing_Laplacian（dlap_01.asm，ps_4_0）
    //   out = 16*center - Σ(16 邻域点)（邻域解码自 asm，实测对拍 mean|d| 0.95）
    //   r+g+b < 2.4 → 输出黑；无参数、不读 _TimeX
    if (lap_fade > 0.0001) {
        float3 lacc = SceneColAt(i.uv) * 16.0;
        const float2 loff[16] = {
            float2(-2.0,  0.0), float2(-2.0,  1.0), float2( 0.0,  1.0), float2(-2.0,  2.0),
            float2(-1.0, -2.0), float2(-1.0, -1.0), float2( 0.0, -1.0), float2( 1.0, -2.0),
            float2(-1.0,  0.0), float2( 0.0, -2.0), float2( 0.0,  2.0), float2( 2.0,  0.0),
            float2( 1.0, -1.0), float2( 1.0,  0.0), float2( 2.0, -1.0), float2( 2.0, -2.0)
        };
        [unroll] for (int li = 0; li < 16; li++)
            lacc -= SceneColAt(i.uv + loff[li] * float2(inv_w, inv_h));
        float3 lout = saturate(lacc);
        if (lacc.r + lacc.g + lacc.b < 2.4) lout = 0.0;
        col = lerp(col, lout, saturate(lap_fade));
    }

    // 6.416：CameraFilterPack_TV_Old（tvo_01.asm，ps_4_0）
    //   T = _TimeX（1 + Σ启用时长）
    //   a = u/v ; r1x = round(a*u*200) ; r1y = round(200v)
    //   sz = min(sin(6v + 5.6T) + 1.25, 1)
    //   h  = min(frac(sin((r1x*T*0.001)*12.9898 + (r1y*T*0.001)*78.233) * 43758.5469) + 0.5, 1)
    //   g  = sz*0.75 + (h - 0.75)
    //   V  = 1 - 2.8*exp(log(|uv-0.5|) * 2.1)
    //   out = V * (g*src.r, g*src.g, g*src.r + 0.052)
    if (tvold_on > 0.5) {
        float T = tvold_time;
        float u2 = i.uv.x, v2 = i.uv.y;
        float r1x = round((u2 / v2) * u2 * 200.0);
        float r1y = round(v2 * 200.0);
        float sz = min(sin(T * 5.6 + v2 * 6.0) + 1.25, 1.0);
        float hh = min(frac(sin((r1x * T * 0.001) * 12.9898 + (r1y * T * 0.001) * 78.233) * 43758.546875) + 0.5, 1.0);
        float gg = sz * 0.75 + (hh - 0.75);
        float3 s = SceneColAt(i.uv);
        float2 q2 = i.uv - 0.5;
        float dd = sqrt(dot(q2, q2));
        float vg = 1.0 - 2.8 * exp(log(dd) * 2.1);
        col = vg * float3(gg * s.r, gg * s.g, gg * s.r + 0.052);
    }

    // 6.416：CameraFilterPack_TV_Rgb（tvrgb_01.asm，ps_4_0）
    //   cell = 6*_Distortion（像素）；a = v*H/cell、b = u*W/cell（H/W 是分辨率）
    //   ra = sign(a)*frac(|a|)*cell（行余数）、rb 同理（列余数）
    //   采样点 = (round(b)*cell/W, round(a)*cell/H)
    //   输出：ra<5 才显示；rb<2 只留 R、2..4 留 G、>=4 留 B；其余为 0
    if (tvrgb_on > 0.5) {
        float cell = 6.0 * tvrgb_dist;
        float W = 1.0 / inv_w, H = 1.0 / inv_h;
        // 行相位校准：实测原版坏行落在 y ≡ 0 (mod 6)，我方 i.uv*H = y+0.5 会落到 y ≡ 5，
        //   常量偏 1 px（x 方向无需偏移，列相位本来就对齐）。见台账 6.416。
        float py = i.uv.y * H - 1.0;
        float px = i.uv.x * W;
        float ra = sign(py / cell) * frac(abs(py / cell)) * cell;
        float bb = px / cell;
        float rb = sign(bb) * frac(abs(bb)) * cell;
        // 采样点 = (round(b)*cell/W, round(a)*cell/H)，照 asm 直译（半像素混合细节见台账 6.416）
        float2 suv = float2(round(bb) * cell * inv_w, round(py / cell) * cell * inv_h);
        float3 s = SceneColAt(suv);
        float wR = (rb < 2.0) ? 1.0 : 0.0;
        float wG = (!(rb < 2.0) && (rb < 4.0)) ? 1.0 : 0.0;
        float wB = (rb >= 4.0) ? 1.0 : 0.0;
        float rowOn = (ra < 5.0) ? 1.0 : 0.0;
        col = float3(s.r * wR, s.g * wG, s.b * wB) * rowOn;
    }

    // 6.452：Vision_Tunnel（vig_tunnel_1.asm，ps_4_0）—— 极坐标隧道扭曲 + 角度条纹重复双采样混合
    //   p=uv；x=2p.x-1, y=2p.y-1；r=hypot(x,y)；θ=atan2(y,x)
    //   rem = θ/π - Intensity·round((θ/π)/Intensity)  （角度条纹重复余数，S1 采样 v 坐标）
    //   S1 = tex(0.8 - 0.1/r, rem)；k = t²(3-2t)，t=min(2r,1)（径向权重）
    //   d=|p-0.5|；W=-0.05-Value2；mask=saturate((d-Value)/W)；mp=1-mask²(3-2mask)
    //   out = S2 + mp·(S1·k - S2)，S2=col（原 uv 采样）
    if (tun_on > 0.5) {
        // 几何与管线同处向下 v 空间；原版向上公式经 y 取反等价到向下坐标（实测与原版帧对齐）
        float2 p = i.uv;
        float x = 2.0 * p.x - 1.0;
        float y = 2.0 * p.y - 1.0;
        float r = sqrt(x * x + y * y);
        float theta = atan2(y, x) * 0.318309;            // θ/π
        // asm 56: round_ni = floor 向 −∞（DXBC 非就近），不是 HLSL round()
        float rem = theta - tun_int * floor(theta / tun_int);
        float rad = 0.10 / max(r, 1e-6);
        float3 S1 = SceneColAt(float2(0.8 - rad, rem));
        float t = min(2.0 * r, 1.0);
        float k = t * t * (3.0 - 2.0 * t);
        float d = length(p - 0.5);
        float W = -0.05 - tun_val2;
        float mask = saturate((d - tun_val) / W);
        float mp = 1.0 - mask * mask * (3.0 - 2.0 * mask);
        col = col + mp * (S1 * k - col);
    }

    // 6.179：HallOfMirrors 下整屏 Flash 平面**不能**画进 camRT——它会把累积画面按 (1-a) 擦掉，
    //   实测我方等效 keep≈0.43（正好等于 Flash alpha），原版 keep≈0.96。原版里 Flash 是在累积之后叠加的。
    //   所以这里在最终合成（copy_mode 7 = 两段模式、0 = 单段模式）之后补这一层。
    if (InFilterPass(copy_mode)) {
        uint fp = asuint(flash_pack);
        float fa = float(fp & 255u) / 255.0;
        if (fa > 0.0001) {
            float3 fc = float3(float((fp >> 8) & 255u), float((fp >> 16) & 255u), float((fp >> 24) & 255u)) / 255.0;
            col.rgb = lerp(col.rgb, fc, fa);
        }
        // 6.374：原 6.307 的 0.70 显示压暗已按 §38 判定为 UMM 黑罩伪影，位已回收给 EQ Speed/X/Y
    }

    //  0.64：末尾品红哨兵——若回读图全品红，证明"最后这一段"的输出确实落进了回读靶
    if (show_bloom > 0.37 && show_bloom < 0.39 && copy_mode > 6.5) return float4(1.0, 0.0, 1.0, 1.0);

    float out_a = (copy_mode > 0.15 && copy_mode < 0.35)
        ? gWork1.SampleLevel(gSamp, i.uv, 0.0).a
        : 1.0;
    return float4(saturate(col), out_a);
}
)HLSL"
