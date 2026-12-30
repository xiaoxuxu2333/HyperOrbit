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
// 批量通用滤镜（GenFirst..Count-1）
float gen_align_pad;
float gen_kind, gen_time, gen_tex, gen_pad;
float gp0, gp1, gp2, gp3;
float gp4, gp5, gp6, gp7;
float gc0_r, gc0_g, gc0_b, gc0_a;
float gc1_r, gc1_g, gc1_b, gc1_a;
// 6.532：VideoBloom 多级合流 + 模糊乒乓链（C++ 侧 PostConstants 尾部同序，见 renderer_shared.h）
float bloom_legacy;       // 1 = 走旧单靶近似（HYPERORBIT_BLOOM_LEGACY=1）
float bloom_blend_mode;   // 0 = Add（vb5/pass3）/ 1 = Screen（vb6/pass4）
float bloom_lrg_w;        // 0.5*Master*LargeAmount；IL 默认 LargeAmount=0 ⇒ 0（D 链 dormant）
float bloom_frac_cur;     // 当前趟分数混合权重（vb2 的 cb0[5].x）
float bloom_spread_x, bloom_spread_y, bloom_spread_z, bloom_spread_w;   // 当前趟核尺度（vb0 的 cb0[3]）
float bloom_src_sel;      // 0 = A(t3) / 1 = 乒乓 A(t28) / 2 = 乒乓 B(t29)
// 6.576：FiftiesTV（legacy SetFilter "FiftiesTV" → CameraFilterPack_TV_50）
//   顺序必须与 C++ PostConstants 尾部一致：f50_on / f50_time / f50_fade
float f50_on;
float f50_time;
float f50_fade;
// 6.577：HexagonBlack（legacy SetFilter "HexagonBlack" → CameraFilterPackLegacy_FX_Hexagon_Black）
//   顺序必须与 C++ PostConstants 尾部一致：hb_on / hb_value
float hb_on;
float hb_value;
// 6.579：OilPaint（legacy SetFilter "OilPaint" → CameraFilterPackLegacy_Pixelisation_OilPaint）
//   顺序必须与 C++ PostConstants 尾部一致：oil_on / oil_value
float oil_on;
float oil_value;          // _Value = intensity/100（0..1），shader 里当像素步长
// 6.582：SuperDot —— 只有开关。PS 只读 _ScreenResolution.xy（由 inv_w / inv_h 现推），
//   _TimeX 与 _Distortion 在编译期被优化掉，所以这里不传时间、不传强度。
float sdot_on;
// 6.583：Weird3D（TV_Video3D）—— PS 通篇没有 cb0[*]，同样只有一个开关。
float w3d_on;
// 6.749：Legacy FX_Glitch1 的 _TimeX（动态，1 + Σ启用时长，>100 归零）；6.752 tvn_tex_sel: Noise_TV_2=1 / Noise_TV_3=0
float glitch_time;
float tvn_tex_sel;
// 6.760：批量通用滤镜参数槽扩容 8 → 16（尾部追加，与 C++ PostConstants 一致）
float gp8, gp9, gp10, gp11;
float gp12, gp13, gp14, gp15;
};

Texture2D gScene : register(t0);
Texture2D gBlur  : register(t1);
Texture2D gNoise : register(t2);
Texture2D gNoise2 : register(t33);   // 6.752：t33 = CameraFilterPack_TV_Noise2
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
Texture2D gGenTex[13] : register(t14);
// 6.532：VideoBloom 多级合流（vb5_full/vb6_full 的 t1/t2）+ 模糊乒乓链（vb1/vb2 的源）
Texture2D gBloomMed : register(t27);    // B = MediumBloom（w×h）
Texture2D gBloomLrg : register(t28);    // D = LargeBloom（w×h，LargeAmount=0 时 dormant）
Texture2D gBloomPing : register(t29);   // P/Q 乒乓 A（source W×H）
Texture2D gBloomPong : register(t30);   // P/Q 乒乓 B（source W×H）
// 6.686：Blur_Movie 的"降采样源"半靶（HALF2_SRV_SLOT）。src_mode=3 时 SceneColAt 取它。
Texture2D gHalf2 : register(t31);
SamplerState gSamp : register(s0);
SamplerState gNoiseSamp : register(s1);
SamplerState gFlySamp : register(s2);   // 6.447
SamplerState gPaperSamp : register(s3);   // 6.756 纸贴图专用 MIN_MAG_LINEAR_MIP_POINT + WRAP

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
    // 6.686：src_mode=3 = Blur_Movie 专用的"半分辨率源"（op16 预先降采样进 half2），
    //   让那一趟的 100 tap 在半分辨率图上相邻取样 —— 原版就是在 1/FastFilter 的临时靶上糊的。
    if (src_mode > 2.5) {
        return gHalf2.SampleLevel(gSamp, clamp(p, 0.0, 1.0), 0.0).rgb;
    }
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
        c.b = SceneColAt(p - float2(0.0, aberration)).b;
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
// SRC: temp\evidence\adofai_src\VideoBloom.cs（ffxBloomPlus 只改 Threshold / MasterAmount / Tint，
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
    if (bloom_legacy < 0.5) {
        // 6.532：忠实链口径（B/D 由 render_post 的模糊乒乓链写好，这里只做合流）
        //   SRC: vb5_full.asm L30-L37（Add）/ vb6_full.asm L30-L39（Screen）
        //   merge = tint·(wM·B + wL·D)，wM = 0.5·Master·MediumAmount(IL 默认 1)
        float3 tint_n = float3(bloom_r, bloom_g, bloom_b);
        float3 med_n = gBloomMed.SampleLevel(gSamp, uvp, 0.0).rgb;
        float3 merge = tint_n * ((0.5 * bloom_int) * med_n);
        // LargeAmount=0 时 D 链 dormant（IL 真值），此处按权重为 0 直接跳过采样，避免读未写靶
        if (bloom_lrg_w > 0.0) merge += tint_n * (bloom_lrg_w * gBloomLrg.SampleLevel(gSamp, uvp, 0.0).rgb);
        if (show_bloom > 0.28 && show_bloom < 0.32) return med_n;   // 调试：只出 B 靶本身
        if (show_bloom > 0.33 && show_bloom < 0.37) return merge;   // 调试：只出 merge（合流项）
        if (bloom_blend_mode < 0.5) return c + merge;               // pass3 / vb5_full（Add）
        return max(merge + c - c * merge, c);                       // pass4 / vb6_full（Screen + max 钳制）
    }
    // ---- 以下为 HYPERORBIT_BLOOM_LEGACY=1 的旧单靶近似（6.174 宽核版），保留作回退对照 ----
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

float4 SamplePaperTex(int gk, float2 u) {   // 6.756 改 gPaperSamp(s3)，与噪点 gNoiseSamp(s1) 解耦
    if (gk == 57) return gGenTex[1].Sample(gPaperSamp, u);
    if (gk == 58) return gGenTex[2].Sample(gPaperSamp, u);
    if (gk == 59) return gGenTex[3].Sample(gPaperSamp, u);
    return gGenTex[4].Sample(gPaperSamp, u);
}

// 6.532：VideoBloom 模糊链的源选择（0 = A 亮部靶 t3 / 1 = 乒乓 A t28 / 2 = 乒乓 B t29）
float3 BloomChainSrc(float2 u) {
    if (bloom_src_sel < 0.5) return gBloom.SampleLevel(gSamp, u, 0.0).rgb;
    if (bloom_src_sel < 1.5) return gBloomPing.SampleLevel(gSamp, u, 0.0).rgb;
    return gBloomPong.SampleLevel(gSamp, u, 0.0).rgb;
}

// 6.532：BlurHole 分解趟的源选择（0 = 合成场景 / 1 = 乒乓 A t28 / 2 = 乒乓 B t29）
float3 BhSrcAt(float2 u) {
    const float2 c = clamp(u, 0.0, 1.0);
    if (bloom_src_sel < 0.5) return SceneColAt(c);
    const float sc = (bh_alpha > 0.001 && bh_alpha < 0.999) ? bh_alpha : 1.0;
    const float2 sc_uv = clamp(u, 0.002, 0.998) * sc;
    if (bloom_src_sel < 1.5) return gBloomPing.SampleLevel(gSamp, sc_uv, 0.0).rgb;
    return gBloomPong.SampleLevel(gSamp, sc_uv, 0.0).rgb;
}

// 6.686：Blur_Movie 的核心（原版 11x11 双环 = 100 tap），从巨型 PostPS 里抽成独立函数。
//   抽出来的原因：源选择/权重参数在这次 draw 里都不变，抽成函数后可以在循环外把"源选择"算一次，
//   也让这趟的 100 tap 单独成块、好读。**不要**顺手把它改成 /O3 专用入口：实测 /O3 反而更慢
//   （100 tap 的瓶颈是取样吞吐，不是 ALU；见台账 6.686 的对照表）。
float3 BlurMovieCore(float2 uv) {
    float3 acc = float3(0.0, 0.0, 0.0);
    float3 wsumc = float3(0.0, 0.0, 0.0);
    float gain = blur_gain;
    // 源选择是**逐趟常量**（ws_flags / copy_mode 都不随 tap 变）：显式提到循环外。
    const bool src_blur_tex = fmod(ws_flags, 8.0) > 3.5;
    const bool src_w2 = (!src_blur_tex) && (copy_mode > 8.5);
    [loop] for (int i = -5; i < 5; ++i) {
        [loop] for (int j = -5; j < 5; ++j) {
            float2 off = float2(float(i + j) * blur_tex_x, float(i - j) * blur_tex_y) * blur_step;
            // 必须显式 clamp：Radius 极大时 off 会跨出好几屏，一旦采样器 wrap 就把整帧
            // 复制成一格格的网格（intro t=3 曾因此出现满屏 8×8 日期）。原版 Blit 用 Clamp。
            float2 suv = clamp(uv + off, float2(0.0, 0.0), float2(1.0, 1.0));
            float3 c = src_blur_tex ? gBlur.SampleLevel(gSamp, suv, 0.0).rgb
                                    : (src_w2 ? gWork2.SampleLevel(gSamp, suv, 0.0).rgb
                                              : SceneColAt(suv));
            float3 c2 = c * c;
            float3 w = c2 * c * gain + 1.0;
            acc += c * w;
            wsumc += w;
        }
    }
    return acc / max(wsumc, float3(1e-4, 1e-4, 1e-4));
}

float4 PostPS(PostVSOut i) : SV_TARGET {
    // 6.532：VideoBloom 模糊链（copy_mode 4.0 = vb1_full 5-tap 一趟；4.1 = vb2_full 分数复合）
    //   SRC: vb1_full.asm L33-L42：o = c·0.182 + (n1+n2+n3+n4)·0.2045
    //        vb2_full.asm L44-L45：o = src + cb0[5].x·(blur − src)
    //   spread 由 CPU 按 num4（每迭代 ×1.4142135）算成 UV 偏移后下传。
    if (copy_mode > 3.95 && copy_mode < 4.6) {
        const float2 u = i.uv;
        const float2 o1 = float2(bloom_spread_x, bloom_spread_y);
        const float2 o2 = float2(bloom_spread_z, bloom_spread_w);
        const float3 c0 = BloomChainSrc(u);
        const float3 blur = c0 * 0.182
            + (BloomChainSrc(u + o1) + BloomChainSrc(u - o1)
             + BloomChainSrc(u + o2) + BloomChainSrc(u - o2)) * 0.2045;
        const float3 o = (copy_mode > 4.05) ? (c0 + bloom_frac_cur * (blur - c0)) : blur;
        return float4(o, 1.0);
    }
    // 6.532：CameraFilterPack_Blur_BlurHole 的**分解两趟**（btsh_1 = 垂直 / btsh_3 = 水平）。
    //   原版是 V→H 两次 Graphics.Blit 的 3 抽头可分离卷积，btsh_2 再拿"模糊后的整幅"与原文做差色合成；
    //   单趟 PS 内做不了"第二趟读第一趟结果"，所以这两趟独立成 RT 趟（见 render_post.inl 的 bh 段）。
    //   真值 temp\evidence\shaders\btsh_1.asm / btsh_3.asm：
    //     center = cb0[3].xy、radius = cb0[2].w、spot = cb0[2].z、amount = cb0[2].y
    //     r  = length(v0 − center)
    //     t  = saturate((r − radius) · (1 / −spot))
    //     w  = 1 − t·(3 − 2t)·t²                    // L32-34：`mad r0.x,-r0.y,r0.x,1` ⇒ **1 − smoothstep**
    //     btsh_1（L38-41）：off = w·amount/cb1[6].x，抽头在 **Y** 轴（`mov r0.x,l(0)` 后 add r0.xy = v0+(0,off)）
    //     btsh_3（L35-41）：off = w·amount/cb1[6].y，抽头在 **X** 轴（`mov r0.y,l(0)`）
    //     ⇒ 两趟都是 (t(−off)+t(0)+t(+off))·1/3，权重和 = 1（L48-52 三条 add + `mul …, 0.333333`）
    //   cb1[6].x/.y = 全屏宽/高：定死依据是"除 X 走 Y 轴、除 Y 走 X 轴"这组交叉配对与 asm 里 l(0) 的位置，
    //   属**语义反推**（APPROX，台账 6.532 记明）；两趟用本 PS 的 inv_w/inv_h（=1/全屏 w、h）。
    // 6.534 槽名定案（**EXACT**，证据换源：不再靠 dxbc，改读 shader 资产 resources.assets 的
    //   `m_ParsedForm.m_Passes[].m_NameIndices` + `progFragment.m_CommonParameters.m_ConstantBuffers[].m_VectorParams`
    //   （名↔字节偏移），脚本 temp\audit\dump_cb_slots_6534.py，产物 cb_slots_6534.json）：
    //   资产 `CameraFilterPack/BlurTiltShift_Hole` @2659 / @2760（两者布局逐项相同；pass0=垂直趟、pass2=水平趟）：
    //     "$Globals"(=cb0): b36 cb0[2].y = _Amount    → 本段 bh_size（模糊量分子）
    //                       b40 cb0[2].z = _Value1    → bh_spot（`1/−spot` 的平滑带宽 = Smooth）
    //                       b44 cb0[2].w = _Value2    → bh_radius（圆心距内减的内半径 = Size）
    //                       b48 cb0[3].x = _Value3    → bh_cx（PositionX）
    //                       b52 cb0[3].y = _Value4    → bh_cy（PositionY）
    //     "UnityPerCamera"(=cb1): b96 cb1[6].x = _ScreenParams → W/H 走 .x/.y（**不是** TexelSize 倒数）
    //   注意：cb0[2].x 在该资产的 m_VectorParams 里**没有条目** ⇒ 死分量（PS 不读）得到资产级确认；
    //     `_ScreenResolution` 虽在 propinfo 里，但 PS 未取 ⇒ 不参与计算。
    //   ⚠ 内部变量名与 Unity 属性名的对应是「名字不同、值同」，例如 bh_radius 装的是 Size、bh_spot 装的是 Smooth。
    // 6.535 ②：center 的**方向/空间**判词（证据见台账 6.535 ②；IL 转储原件在 temp\audit\，随 6.553 清理 temp 一并删除）：
    //     · 组件 OnRenderImage 里 `_CenterX/_CenterY/_Radius/_SpotSize/_Alpha/_Alpha2` 全是
    //       `SetFloat("_CenterX", _CenterX)` **字段原值直送**：IL 内没有 `1−y`、没有除以分辨率；
    //       `_ScreenResolution` 是 `SetVector(Screen.W, Screen.H, 0, 0)`。
    //     · center 空间 = **UV 0..1**（APPROX-high）：btsh_1.asm:28 `add r0.xy, −v0.xy, cb0[3].xy`
    //       center 与 v0 直接相减；除屏宽只出现在抽头步长（L37）⇒ 我方 bh_cx/bh_cy 不需要 UV↔像素换算。
    //     · uv 方向 **仍 BLOCKED**：IL/VS 都不翻 uv（`_btsh0.asm:32` 透传），我方 PostVS 是 down-space；
    //       Center=0.5 时 `1−y` 是不变量 ⇒ 只有 CenterY≠0.5 的原版帧能定论。缺的那一步：
    //       ① 原版跑 `filter_CenterY != 50` 的探针取一帧（须真机），或 ② 反汇编 @2803 PS 核 v0.y 符号
    //       （当前 dxbc 反汇编受阻 0x80004005）。两种情况都不影响 Center=50/50 的谱面。
    //   四趟编排（组件 IL il_all.txt:3258/3264/3278/3284 真值）：pass2→pass0，然后 `_Amount×2` 再
    //   pass2→pass0，即 **V/H 交替两轮、第二轮 amount 翻倍**（C++ 侧按轮次放大 bh_size）。
    //   源选择走 bloom_src_sel：0 = 合成场景（第 1 趟）、1 = 乒乓 A（水平趟 / 第 4 趟）、2 = 乒乓 B（第 3 趟）。
    if (copy_mode > 4.95 && copy_mode < 5.6) {
        const float2 uvU = i.uv;                                         // asm 20-21 不翻 v；与复合支保持同一口径
        const float dW = (bh_alpha_in > -1.5) ? length(float2(bh_cx, bh_cy) - uvU)
                       : ((bh_alpha_in > -2.5) ? length(float2(bh_cx - uvU.x, 0.5 - uvU.x))
                                               : length(float2(0.5 - uvU.y, bh_cx - uvU.y)));
        const float tW = saturate((dW - bh_radius) * (1.0 / -max(bh_spot, 1e-4)));
        const float wM = 1.0 - tW * tW * (3.0 - 2.0 * tW);               // 1 − smoothstep
        const float3 ctr = BhSrcAt(i.uv);
        float3 a, b;
        if (copy_mode < 5.05) {
            // btsh_1：垂直趟，步长 = w·amount/width
            const float oy = wM * bh_size * inv_w;
            a = BhSrcAt(i.uv + float2(0.0, oy));
            b = BhSrcAt(i.uv - float2(0.0, oy));
        } else {
            // btsh_3：水平趟，步长 = w·amount/height
            const float ox = wM * bh_size * inv_h;
            a = BhSrcAt(i.uv + float2(ox, 0.0));
            b = BhSrcAt(i.uv - float2(ox, 0.0));
        }
        return float4((a + ctr + b) * 0.3333333, 1.0);
    }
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
        //   ⇒ 门限之前必须把 Arcade 的颜色段做进来（与 post.hlsl:2713 的 CRT 非线性+增益同式）。
        if (arcade_on > 0.5) {
            float3 ac = (acc + 0.05) + acc * float3(0.08, 0.05, 0.08);
            ac = saturate(ac * 0.6 + 0.4 * ac * ac);
            // 6.173b：**不乘**边缘遮罩 m 与扫描线 sc（那两步只作用在最终合成上），只留增益段。
            //   实证：86.5 nofilter=1 时 bloom 只加 +1.4 G，nofilter=0 时加 +25.4 G
            //   ⇒ bloom 的源确实是滤镜之后的画面；而 25.4/(1.11*0.639*0.0526)=2.7 ≈ arcade 的 2.66 增益
            //   ⇒ 源里含有增益、不含 mask/sc（mask/sc 在 post.hlsl:2728 的最终合成里再乘一次）。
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
        // 6.530 勘误：asm L30/L33 是 `dp2 r0.xx|yy, l(12.989800, 78.233002)` —— 种子标量铺满双通道
        //   与两个权重做点积（= seed*(12.9898+78.233)），此前只乘了 12.9898，抖动图案与原版不是同一张图。
        float eqHx = frac(sin(dot(float2(eqSeed, eqSeed), float2(12.9898, 78.233))) * 43758.546875);
        float eqHy = frac(sin(dot(float2(eqSeed + 23.0, eqSeed + 23.0), float2(12.9898, 78.233))) * 43758.546875);
        float2 eqOff = float2(eq_x * (eqHx - 0.5), -eq_y * (eqHy - 0.5));
        uv = frac(uv + eqOff);   // Unity 默认 sampler Repeat ⇒ wrap
    }

    // ScreenScroll (exact ADOFAI/ScreenScroll DXBC: frac(uv_unity + float2(_OffsetX, _OffsetY)))
    if (abs(scroll_x) > 1e-6 || abs(scroll_y) > 1e-6)
        uv = float2(frac(uv.x + scroll_x), 1.0 - frac((1.0 - uv.y) + scroll_y));

    // ScreenTile (exact ADOFAI/ScreenTile screentile_ps.dxbc: frac(uv_unity * tile))
    if (abs(tile_x - 1.0) > 0.002 || abs(tile_y - 1.0) > 0.002) {
        float2 t = float2(abs(tile_x) < 0.05 ? (tile_x < 0.0 ? -0.05 : 0.05) : tile_x,
                          abs(tile_y) < 0.05 ? (tile_y < 0.0 ? -0.05 : 0.05) : tile_y);
        float2 u_unity = float2(uv.x, 1.0 - uv.y);
        float2 r = frac(u_unity * t);
        uv = float2(r.x, 1.0 - r.y);
    }

    // 6.600：真值跑的是 CameraFilterPackLegacy/TV_ARCADE —— 它**不做 UV 变形**
    //   （asm 里没有 `mad_sat D*(q-uv)` 那一步），所以这里不再 warp。
    //   非 Legacy 版 CameraFilterPack/TV_ARCADE 才有桶形位移，本项目此前一直照着它写（同名撞车的坑）。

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
        float vy = 1.0 - uv.y;
        uv.x += 0.009 * sin(waves * (0.07 * tx + vy))
              + 0.005 * sin((waves - 10.0) * (0.10 * tx + vy));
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

    // Pixelate —— 真值 temp\evidence\shaders_asm\camerafilterpacklegacy_pixel_pixelisation_1.asm:24-32
    //   div  r0.xyz, (512,512,512), cb0[2].xyz     // A = 512/_Pixelisation，(512/_SizeX, 512/_SizeY)
    //   mul  r1.xy, r0.x, v0.xy
    //   round_ni r1.xy
    //   div  r0.xw, r1.xy, r0.x                    // uv1 = round_ni(uv*A)/A
    //   mul  r0.xw, r0.yz, r0.xw
    //   round_ni r0.xw
    //   div  r0.xy, r0.xw, r0.yz                   // uv2 = round_ni(uv1*B)/B
    // ⇒ _SizeX=_SizeY=1 时第二级恒等（uv1 是 1/A 的倍数，乘 512 必为 4k 整数），等价 uv = round_ni(uv*A)/A
    // 2026-12-25 逐像素定案（四组合穷举 + 真跑，都用 temp\px_ours 正确目录比对）：
    //   真值 _Pixelisation=4 ⇒ A=128 ⇒ 横格 1920/128=15px、纵格 1080/128=8.4375px（非方形，原版就是这么切的）。
    //   x 方向：truth 在 x=90..104 为背景灰(128,128,128)、x=105 起纯红(255,0,0) ⇒ floor（块6=[90,105) 采 90=灰）。
    //   y 方向：x=600 纵向跳变 truth=50/168/176/218…，floor 给 58/176/185/227（整体 +8px ≈ 一格），
    //           ceil 给 50/168/176/218（逐位一致）。基线穷举四组合，只有 **floor x + ceil y** 两轴同时命中真值。
    //   为什么两轴相反：原版 Unity 的 v0.y 向上、我方 D3D 的 uv.y 向下。原版在 Unity 空间做 floor(v_u*128)，
    //           代入 v_u = 1 − v_d3d 得 floor(128 − v_d3d·128) = 128 − ceil(v_d3d·128)，采样点再映回屏幕时
    //           恰好等价于 ceil(v_d3d·128) —— 数学推得，非凑参。
    //   注：repro_60fps.ps1 的 -Ours **不加 temp\ 前缀**，传 "px_ours" 会写到仓库根，只看 temp\px_ours 旧文件
    //       会误判「改动不生效」。必须传 "temp\px_ours"。
    if (pixelate > 0.01) {
        float blocks = 128.0 / max(pixelate, 1e-4);
        uv = float2(floor(uv.x * blocks) / blocks, ceil(uv.y * blocks) / blocks);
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
        float3 q = exp2((col - 0.5) * -20.197731);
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
        float2 q = (uvU - 0.5) / fly_value4;
        float4 o1 = (abs(fly_value4) < 1e-6)
            ? float4(0.60644263, 0.59471946, 0.47800531, 1.0)
            : gFly.Sample(gFlySamp, float2(q.x, 1.0 - q.y));
        float4 o2 = gFly.Sample(gFlySamp, i.uv);
        float k = fly_fade * (1.0 - o2.z) + o2.z;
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
        float h = (abs(s.x) + abs(s.y) > 1e-6) ? atan2(s.x, s.y) : 0.0;
        h = h * zebra_value;
        h = h * 0.63661977;
        h = floor(h);                       // round_ni
        h = h * 3.14159265;
        h = h / zebra_value;
        h = h + 1.57079633;
        float ch = cos(h);                  // r3.x = sincos(x).y（cos）
        float cg = sin(h);                  // r2.x = sincos(x).x（sin）→ mov r3.y, r2.x
        float2 d = float2(ch, cg);
        float hue = dot(d, t0);
        float lum = (s.y + s.x + s.z) * zebra_value;
        lum = lum * (1.0 / 3.0);
        lum = floor(lum);                   // round_ni
        lum = lum / zebra_value;
        hue = hue * lum;
        hue = hue * 3.14159265;
        float cosf = cos(hue);              // sincos null, r0.x, r0.x（取 cos）
        float stripe = 0.5 - 0.5 * cosf;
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
            float ax = abs(d.x) * 1.41421356, ay = abs(d.y) * 1.41421356;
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
            float T = dd2_time; float v = 1.0 - i.uv.y;
            float su = i.uv.x * dd2_dist + dd2_speed * T;
            float sv = v * dd2_dist + dd2_speed * T;
            float aa = 1.0 + 0.5 * sin(su);
            float db = 1.0 + 0.5 * cos(sv);
            float rx = aa + sin(db);
            float ry = cos(aa) + db;
            float2 uv2 = float2((i.uv.x + 0.02 * rx) * 0.9, 1.0 - (v + 0.02 * ry) * 0.9);
            col = PostColAt(uv2);
        }
        // 6.251：结构改按「分段实测反解」定稿。
        //   原版同段两帧 A/B（86.746 bloom 开 / 86.810 bloom 关，同一 arcade 相位）：
        //     y=150 内部 开 (7,21,7) G/R=3.0 ｜ 关 (11,13,11) G/R=1.18（≈2.94/2.66 的 arcade 本体）
        //     x=120 边框 开 (4,4,4) ｜ 关 (4,4,4)  ⇒ bloom 只存在于遮罩内、且被 m 硬切
        //   ⇒ 目标 = c0×gain×m（**不含 sc**），加回时不再乘 m，只把 base 补上 sc。
        //   反解校验：我方 ARCSCALE=1 时 base R=6.8（原版 7 ✓）、T=7.3/255（因含 sc≈0.4），
        //     去掉 sc 后 T=18.3/255 ⇒ bloom=0.71×0.072=13.0/255 ⇒ G/R=(6.8+13)/6.8=2.9 ≈ 原版 3.0 ✓
        if (arcade_on > 0.5 && arcade_d > 0.001) {   // 6.578：d 现在恒 0.3，门限只判"开没开"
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
        col = BlurMovieCore(uv);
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
            // 6.605 勘误：CameraFilterPackLegacy/Blur_GaussianBlur 在 Unity .shader 中含 H+V 两趟 5-tap
            //   （Graphics.Blit 无 pass 参数时顺序执行全部 Pass），两趟可分离 5-tap ×0.2 等价 5×5 盒模糊 ×0.04。
            float3 acc = float3(0.0, 0.0, 0.0);
            [unroll] for (int gy = -2; gy <= 2; ++gy) {
                [unroll] for (int gx = -2; gx <= 2; ++gx) {
                    acc += SceneColAt(uv + txl * float2(float(gx), float(gy)) * blur_gauss);
                }
            }
            col = acc * 0.04;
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
        float nw = max(neon_on - 1000.0, 0.001);
        float ns = 1.0 / (100.0 * nw);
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
    if (led_on > 1e-4) {
        float2 lres = float2(1.0 / inv_w, 1.0 / inv_h);
        // 6.604：按 temp\evidence\shaders\tv_led_1.asm 修正三处实错：
        //   ① Unity Y-up：lposc.y = (1 - uv.y) * res.y，采样前再翻回 D3D Y-down；
        //   ② L30 round_ni 是 floor（向负无穷取整），非 round；
        //   ③ L42 5.6 * cb0[2].x 是 _TimeX（led_time），非 _Size。
        float2 lposc = float2(uv.x, 1.0 - uv.y) * lres;
        float sz = led_size;
        float3 lc;
        float3 gated = float3(0.0, 0.0, 0.0);
        if (sz >= 0.5) {
            float2 lq    = lposc / sz;
            float2 cellc = floor(lq) * sz;
            lc = SceneColAt(float2(cellc.x / lres.x, 1.0 - cellc.y / lres.y));
            float2 loff = frac(lq) * sz;
            float th1 = sz / 3.0;
            float th2 = 2.0 * sz / 3.0;
            if (loff.x < th1) gated = float3(lc.x, 0.0, 0.0);
            else if (loff.x < th2) gated = float3(0.0, lc.y, 0.0);
            else gated = float3(0.0, 0.0, lc.z);
        } else {
            lc = SceneColAt(float2(0.0, 1.0));
        }
        float lphase = 6.0 * lposc.y + 5.6 * led_time;
        float lalpha = 0.5 * min(1.0, sin(lphase) + 1.25);
        col = lerp(col, (lc + gated) - 0.2 + lalpha * 0.2, led_on);
    }

    // CameraFilterPack_Light_Water2（6.532 真值换源：light_water2_1.dxbc 的 94 条反汇编，
    //   与 temp\evidence\shaders\lw2_B_1.asm 逐条同文；旧 6.390 的 EXACT 依据 light_water2_1.asm
    //   实测与 lw2_A_1.asm 逐字节相同，是**另一个变体**（CB0[4]、不读 _MainTex_ST）⇒ 名实错位见台账 6.532）。
    //   cb0 打包（dcl CB0[6] + 读取位，94 条内只出现 c2×8 / c3×3 / c5×2）：
    //     c2.x=_TimeX、c2.y=Speed、c2.z=Speed_X、c2.w=Speed_Y、c3.x=Intensity、
    //     c5.xy/.zw=_MainTex_ST（L10 `mad r0.xy, v0.xyxx, cb0[5].xyxx, cb0[5].zwzz`）；
    //     **cb0[4] 全程未被读取**（dcl 只声明 CB0[6] 的尺寸，属死槽）。
    //   ⚠ 6.534 定案（**EXACT**，证据换源：shader 资产 resources.assets 的 m_NameIndices + m_VectorParams，
    //     脚本 temp\audit\dump_cb_slots_6534.py / 产物 cb_slots_6534.json；dxbc 仍无 RDEF）：
    //     · A 版 `CameraFilterPackLegacy/Light_Water2` @2780（玩法链路唯一挂载）= 本段所用变体，
    //       "$Globals"(cb0) 里只有 b32 c2.x=_TimeX、b36 c2.y=_Value、b40 c2.z=_Value2、
    //       b44 c2.w=_Value3、b48 c3.x=_Value4 ⇒ **无 _MainTex_ST、无 cb0[4]、无 cb0[5]**。
    //     · B 版 `CameraFilterPack/Light_Water2` @2762 多一条 b80 **cb0[5].x = _MainTex_ST**（float4 占 .xy/.zw）。
    //     ⇒ 下面的 stXy/stZw 恒等常量只服务 B 版存档路径；A 版等价于不读 ST。若日后改挂 2762 须给真 ST。
    //     · cb0[4] 在**两个变体的 m_VectorParams 里都没有条目** ⇒ 死槽得到资产级确认（非"疑似 _ScreenResolution"）。
    //     · 名字对应：_Value=Speed、_Value2=Speed_X、_Value3=Speed_Y、_Value4=Intensity。
    //   组件 IL（temp\evidence\lightwater_il.txt:166-237）：每帧 SetFloat(_TimeX / _Value=Speed /
    //   _Value2=Speed_X / _Value3=Speed_Y / _Value4=Intensity)，Speed 三兄弟是 .ctor 默认
    //   0.2/0.2/0.3（SetFilter 只写 Intensity=2.4·fI）。_TimeX 见 vfx.cpp 的 lw_acc_ns。
    //   结构：三趟各 8 次旋转叠加 → c0/c1/c2 三个余弦；第二趟 x+8.53、第三趟 y+8.53 只用来
    //   去相关；u=(c0−c1)/120、w=(c0−c2)/120，b = 1+700·u·w，
    //   输出 = (u>0.012 && w>0.012 ? b^((w−0.012)(u−0.012)·2e5) : b) · tex(luv + 2(u,w))。
    if (lw_on > 0.5 && lw_inten > 0.0) {
        // _MainTex_ST：组件 IL 里没有 SetTextureScale/SetTextureOffset ⇒ 恒等（APPROX：若将来有 tiling 要读材质值）
        const float2 stXy = float2(1.0, 1.0);          // cb0[5].xy
        const float2 stZw = float2(0.0, 0.0);          // cb0[5].zw
        const float2 luv  = float2(uv.x, 1.0 - uv.y) * stXy + stZw;          // L10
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
                float p  = lT * cy * S + bY + luv.x;
                float q  = luv.y - (lT * sy * S - bZ);
                acc += cos(6.0 * (p * cy - sy * q)) * lw_inten;
            }
            c0 = cos(acc);
        }
        {
            float X0 = luv.x + 8.53;
            float acc = 0.0;
            [unroll] for (int i = 0; i < 8; ++i) {
                float a  = float(i) * 0.897598;
                float sy = sin(a), cy = cos(a);
                float p  = X0 + (lT * cy * S + bY);
                float q  = luv.y - (lT * sy * S - bZ);
                acc += cos(6.0 * (p * cy - sy * q)) * lw_inten;
            }
            c1 = cos(acc);
        }
        {
            float Y0 = luv.y + 8.53;
            float acc = 0.0;
            [unroll] for (int i = 0; i < 8; ++i) {
                float a  = float(i) * 0.897598;
                float sy = sin(a), cy = cos(a);
                float p  = (lT * cy * S + bY) + luv.x;
                float q  = Y0 - (lT * sy * S - bZ);
                acc += cos(6.0 * (p * cy - sy * q)) * lw_inten;
            }
            c2 = cos(acc);
        }
        float lwU = (c0 - c1) * 0.008333;              // /120
        float lwW = (c0 - c2) * 0.008333;              // /120
        float2 lwUv = luv + float2(lwU, lwW) * 2.0;    // 0.016667 = 1/60
        float lb = 1.0 + 700.0 * lwU * lwW;
        float lval;
        if (lwU > 0.012 && lwW > 0.012) {
            lval = exp(log(lb) * ((lwW - 0.012) * (lwU - 0.012) * 200000.0));
        } else {
            lval = lb;
        }
        col = lval * SceneColAt(clamp(float2(lwUv.x, 1.0 - lwUv.y), 0.0, 1.0));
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
        // 6.604：DXBC round_ni 为 floor（非 round），sin+1.95 ∈ [0.95, 1.0) 时落 0 形成暗带
        float eGain = min(floor(sin(evy * 6.0 + eT * 2.6) + 1.95), 1.1) * 0.25
                    + (1.0 + sin(eT * 110.0) * 0.01);
        ec *= eGain;
        bool eOut = (evx < 0.0 || evy < 0.0 || evx > 1.0 || evy > 1.0);
        col = eOut ? float3(0.0, 0.0, 0.0) : ec;
    }

    // 6.576：CameraFilterPackLegacy_TV_50（legacy SetFilter "FiftiesTV"）
    //   EXACT 转写 temp\evidence\shaders\CameraFilterPack_TV_50_1.asm（ps_4_0），
    //   常量归属由 asm 用法反推：cb0[2].x=_TimeX、cb0[2].z=_Fade、cb0[3].y=_ScreenResolution.y(=屏高)、
    //   cb0[4]=(1,1,0,0)（_MainTex_ST，恒等）。IL 真值 temp\evidence\il_tv50_cut1.txt。
    //   与 TV_80（上面 e80 段）同族，差别只有两处：① 取样前先做一段坐标非线性扭曲（asm 19-30 行）；
    //   ② 结尾把三通道压成同一亮度值（asm 92-93 行 `lerp(p1, lum*gain, _Fade)`，灰度化）。
    if (f50_on > 0.5) {
        float fT = f50_time;
        float fF = f50_fade;
        // 21-30：p = (v-0.5)*2.2 → 先按 |p.y| 压 x、再按 |p.x| 压 y（两次 0.2/0.25 平方项）
        float2 fw = (float2(uv.x, 1.0 - uv.y) - 0.5) * 2.2;
        float fk = abs(fw.y) * 0.2; fk = fk * fk + 1.0;
        fw.x = fk * fw.x;
        fk = abs(fw.x) * 0.25; fk = fk * fk + 1.0;
        fw.y = fk * fw.y;
        float2 fv = saturate((fw * 0.5 + 0.5) * 0.92 + 0.04);   // q
        // 31-38：sin(q.y*31 + 0.33T + 0.3) · sin(0.3T + 21q.y) · sin(0.7T + 29q.y)
        float fn = sin(fv.y * 31.0 + (fT * 0.33 + 0.3))
                 * sin(fv.y * 21.0 + fT * 0.3) * sin(fv.y * 29.0 + fT * 0.7);
        // 39-45：两个取样点（与 TV_80 的 p1/p2 同构，只是 v 换成扭曲后的 q）
        float2 fp1 = float2(fn * 0.0017 + fv.x + 0.001, fv.y + 0.001);
        float2 fp2 = float2((fn * 0.0017 + 0.025) * 0.75 + fv.x + 0.001, fv.y - 0.014);
        float3 fS0 = SceneColAt(clamp(float2(fp1.x, 1.0 - fp1.y), 0.0, 1.0));
        float3 fS1 = SceneColAt(clamp(float2(fp2.x, 1.0 - fp2.y), 0.0, 1.0));
        // 49-53：c = sat(0.6c0 + 0.4c0²)，c0 = S0 + 0.05 + S1·(0.08,0.05,0.08)
        float3 fc0 = fS0 + 0.05 + fS1 * float3(0.08, 0.05, 0.08);
        float3 fc  = saturate(fc0 * 0.6 + fc0 * fc0 * 0.4);
        // 54-63：幂律暗角 + 通道增益
        fc *= pow(saturate(16.0 * fv.x * fv.y * (1.0 - fv.x) * (1.0 - fv.y)), 0.3);
        fc *= float3(3.66, 2.94, 2.66);
        // 64-73：扫描线（cb0[3].y = 屏高 = 1/inv_h）
        fc *= pow(saturate(sin(fv.y * (1.0 / inv_h) * 1.5 + fT * 3.5) * 0.35 + 0.35), 1.7) * 0.7 + 0.4;
        // 74：亮度（原版 (0.222, 0.707, 0.071)）
        float flum = dot(fc, float3(0.222, 0.707, 0.071));
        // 75-83：胶片噪点 —— hash(round(q*250)*T*0.001)，frac(sin(dot(·, (12.9898,78.233)))*43758.546875)
        float frnd = frac(sin(dot(float2(round(fv.y * 250.0) * fT * 0.001,
                                        round(fv.x * 250.0) * fT * 0.001),
                                 float2(12.9898, 78.233))) * 43758.546875) + 0.25;
        // 84-91：闪烁增益 = min(round(sin(6q.y+2.6T)+1.95),1.1)·min(noise,1) + (1 + 0.01·sin(110T))
        float fgain = min(round(sin(fv.y * 6.0 + fT * 2.6) + 1.95), 1.1) * min(frnd, 1.0)
                    + (sin(fT * 110.0) * 0.01 + 1.0);
        // 92-93：out = lerp(p1, lum*gain, _Fade) —— 三通道同值 ⇒ 灰度；_Fade 恒 1
        float3 fgrey = float3(flum * fgain, flum * fgain, flum * fgain);
        col = lerp(float3(fp1, uv.y), fgrey, fF);
    }

    // 6.577：CameraFilterPackLegacy_FX_Hexagon_Black（legacy SetFilter "HexagonBlack"）
    //   EXACT 转写 temp\evidence\shaders\CameraFilterPack_FX_Hexagon_Black_1.asm（ps_4_0，60 行）。
    //   常量归属由 asm 用法反推：cb0[3].xy=_ScreenResolution.xy、cb0[4].x=_Value、
    //   cb0[5]=_MainTex_ST（恒等）。PS **不读 _TimeX**（IL 里有 SetFloat，编译后该 uniform 被优化掉）。
    //   IL 真值 temp\evidence\il_4set.txt：Value .ctor 1.0，SetFilter 写 Mathf.Max(0.2, I)
    //   ⇒ 强度恒 ≥0.2，只能靠 enabled 关。
    //   骨架：uv→像素→六边形轴向坐标(round+frac)→取格中心三点求边缘距离→smoothstep 压黑。
    if (hb_on > 0.5) {
        float  hW  = 1.0 / inv_w;
        float  hH  = 1.0 / inv_h;
        float4 r0 = float4(0, 0, 0, 0);
        float4 r1 = float4(0, 0, 0, 0);
        float4 r2 = float4(0, 0, 0, 0);
        float4 r3 = float4(0, 0, 0, 0);
        float4 r4 = float4(0, 0, 0, 0);
        float4 r5 = float4(0, 0, 0, 0);
        float2 hUv = float2(uv.x, 1.0 - uv.y);                 // v0.xy（Unity 语义）
        // 20-21：ST 恒等 → uv；再换成像素
        r0.zw = hUv * float2(hW, hH);
        r1.x  = hW * hb_value;                                  // 22：_ScreenResolution.x · _Value
        // 23
        r1.yzw = r1.xxx * float3(0.010825, 0.009375, 0.010825);
        // 24：轴向坐标（y/x/y 三分量，分母是 r1.z / r1.y / r1.z）
        r2.xyz = float3(r0.w, r0.z, r0.w) / float3(r1.z, r1.y, r1.z);
        // 25-27：符号 + frac + round（往最近格中心靠）
        r0.zw = (r2.yz >= (-r2.yz)) ? float2(1.0, 1.0) : float2(0.0, 0.0);
        r3.xy = frac(abs(r2.yz));
        r2.xyz = floor(r2.xyz);
        r0.zw = (r0.zw != 0.0) ? r3.xy : (-r3.xy);
        // 29
        r0.zw = float2(r1.w, r1.z) * r0.zw;
        // 30-31
        r1.yz = r1.xx * float2(0.003125, 0.005413);
        r1.w  = r1.y / r1.z;
        // 32-38：三个候选邻格的方向判定
        r3.x  = r0.z * r1.w;
        r1.y  = r0.z * r1.w + (-r1.y);
        r1.y  = (r0.w < r1.y) ? 1.0 : 0.0;
        r3.yz = r1.xx * float2(0.003125, 0.00625) + (-r3.xx);
        r1.w  = (r0.w < r3.x) ? 1.0 : 0.0;
        r3.xy = (r0.ww < r3.yz) ? float2(1.0, 1.0) : float2(0.0, 0.0);
        r0.z  = (r1.z < r0.z) ? 1.0 : 0.0;
        // 39-45：按判定在四邻格里挑一个（r2.y/z 是 round 后的格号）
        r4.xyzw = float4(r2.y, r2.z, r2.y, r2.z) + float4(-1.0, -1.0, -1.0, 0.0);
        r5.z  = (r3.y != 0.0) ? r4.y : r2.z;
        r5.xy = r2.yz + float2(0.0, -1.0);
        r3.yz = (r1.w != 0.0) ? r5.xy : r4.zw;
        r0.zw = (r0.z != 0.0) ? float2(r5.x, r5.z) : r3.yz;
        r2.w  = (r1.y != 0.0) ? r4.y : r2.z;
        r1.yw = (r3.x != 0.0) ? r4.xy : float2(r2.y, r2.w);
        // 46-51：行奇偶（r2.x 是三分量里那个没参与格号的分量）
        r2.x  = r2.x * 0.5;
        r2.y  = (r2.x >= (-r2.x)) ? 1.0 : 0.0;
        r2.x  = frac(abs(r2.x));
        r2.x  = (r2.y != 0.0) ? r2.x : (-r2.x);
        r2.x  = (0.0 < r2.x) ? 1.0 : 0.0;
        r0.zw = (r2.x != 0.0) ? float2(r1.y, r1.w) : r0.zw;
        // 52-58：格内偏移 → 采样坐标的格内修正量
        r1.y  = r0.w * 0.5;
        r1.w  = (r1.y >= (-r1.y)) ? 1.0 : 0.0;
        r1.y  = frac(abs(r1.y));
        r1.y  = (r1.w != 0.0) ? r1.y : (-r1.y);
        r1.y  = dot(r1.yy, r1.zz);
        r0.z  = dot(r0.zz, r1.zz);
        r2.x  = (-r1.y) + r0.z;
        r0.z  = r1.x * 0.009375;
        r2.y  = r0.z * r0.w;
        // 61-63：回到 UV 并采样
        r0.zw = r1.xx * float2(0.010825, 0.00625) + r2.xy;
        r0.xy = (-hUv) * float2(hW, hH) + r0.zw;
        r0.zw = r0.zw / float2(hW, hH);
        r2.xyzw = float4(SceneColAt(clamp(float2(r0.z, 1.0 - r0.w), 0.0, 1.0)), 1.0);
        // 65-74：六边形边缘距离 → 1 - smoothstep
        r0.y  = dot(abs(r0.xy), float2(0.5, 0.866025));
        r0.x  = max(abs(r0.x), r0.y);
        r0.y  = r1.x * 0.00625 + (-1.0);
        r0.z  = r1.x * 0.00625 + (-r0.y);
        r0.x  = r0.x * 1.154701 + (-r0.y);
        r0.y  = 1.0 / r0.z;
        r0.x  = saturate(r0.y * r0.x);
        r0.y  = r0.x * (-2.0) + 3.0;
        r0.x  = r0.x * r0.x;
        r0.x  = (-r0.y) * r0.x + 1.0;
        col = r0.x * r2.xyz;
    }

    // 6.579：CameraFilterPackLegacy_Pixelisation_OilPaint（legacy SetFilter "OilPaint"）
    //   EXACT 转写 temp\evidence\shaders\pixelisation_oilpaint_1.asm（ps_4_0，100 行指令，L27-103）。
    //   常量归属由 asm 用法反推：cb0[3].xy = _ScreenResolution.xy、cb0[4].x = _Value。
    //   PS **不读 _TimeX**（IL 里有 SetFloat("_TimeX")，但编译后该 uniform 被优化掉）⇒ 画面静止。
    //   `_Value` = 谱面 intensity 原值（0..100，ffxSetFilterPlus.cs:178 直传、不 /100），
    //   在 asm L28 里当**像素步长**：step = _Value / _ScreenResolution.xy。
    //   算法：两个「局部分布」的方差比较，取方差小的那个的均值（oil-paint 的取块取均值思想）：
    //     · 窗口 A：中心 + (0..2)² 的 8 个邻点 + (-2,-2)/(-4,-3)/(-2,-3)/(-4,-2) 四个远点 = 13 次采样；
    //     · 窗口 B：(-4..-2)² 的七点，其中 (-3,-3)、(-2,-3) 各重复累加一次 = 9 项。
    //     方差 = Σx²/9 − mean²，再取 |R|+|G|+|B| 当标量（asm L71-72 / L95-96）。
    //   ⚠ 两个窗口都**不是**规整 3×3，B 里那两个重复项是编译器留下的（L87/L91 对 r5 重复累加）。
    //     照 asm 写，不"修正" —— 修正会改变均值权重，与原版不一致。
    if (oil_on > 0.5) {
        float2 oilP = float2(uv.x, 1.0 - uv.y);                 // v0.xy（Unity 语义）
        float2 oilS = oil_value * float2(inv_w, inv_h);         // 28：div r1.xy, cb0[4].x, cb0[3].xy
        float4 r0 = float4(0, 0, 0, 0);
        float4 r1 = float4(oilS, 0, 0);
        float4 r2 = float4(0, 0, 0, 0);
        float4 r3 = float4(0, 0, 0, 0);
        float4 r4 = float4(0, 0, 0, 0);
        float4 r5 = float4(0, 0, 0, 0);
        float4 r6 = float4(0, 0, 0, 0);
        float4 r7 = float4(0, 0, 0, 0);
        float4 r8 = float4(0, 0, 0, 0);
        // 27
        r0 = float4(SceneColAt(clamp(float2(float2(oilP).x, 1.0 - float2(oilP).y), 0.0, 1.0)), 1.0);
        // 29-31
        r2 = float4(r1.xy, r1.xy) * float4(1.0, 0.0, -2.0, -2.0) + float4(oilP, oilP);
        r3 = float4(SceneColAt(clamp(float2(float2(r2.xy).x, 1.0 - float2(r2.xy).y), 0.0, 1.0)), 1.0);
        r2 = float4(SceneColAt(clamp(float2(float2(r2.zw).x, 1.0 - float2(r2.zw).y), 0.0, 1.0)), 1.0);
        // 32-34
        r4 = r3 * r3;
        r3 = r0 + r3;
        r0 = r0 * r0 + r4;
        // 35-39
        r4 = float4(r1.xy, r1.xy) * float4(2.0, 0.0, -4.0, -3.0) + float4(oilP, oilP);
        r5 = float4(SceneColAt(clamp(float2(float2(r4.xy).x, 1.0 - float2(r4.xy).y), 0.0, 1.0)), 1.0);
        r4 = float4(SceneColAt(clamp(float2(float2(r4.zw).x, 1.0 - float2(r4.zw).y), 0.0, 1.0)), 1.0);
        r0 = r5 * r5 + r0;
        r3 = r3 + r5;
        // 40-44
        r5 = float4(r1.xy, r1.xy) * float4(0.0, 1.0, -2.0, -3.0) + float4(oilP, oilP);
        r6 = float4(SceneColAt(clamp(float2(float2(r5.xy).x, 1.0 - float2(r5.xy).y), 0.0, 1.0)), 1.0);
        r5 = float4(SceneColAt(clamp(float2(float2(r5.zw).x, 1.0 - float2(r5.zw).y), 0.0, 1.0)), 1.0);
        r0 = r6 * r6 + r0;
        r3 = r3 + r6;
        // 45-48
        r1.zw = r1.xy + oilP;
        r6 = float4(SceneColAt(clamp(float2(float2(r1.zw).x, 1.0 - float2(r1.zw).y), 0.0, 1.0)), 1.0);
        r0 = r6 * r6 + r0;
        r3 = r3 + r6;
        // 49-53
        r6 = float4(r1.xy, r1.xy) * float4(2.0, 1.0, -4.0, -2.0) + float4(oilP, oilP);
        r7 = float4(SceneColAt(clamp(float2(float2(r6.xy).x, 1.0 - float2(r6.xy).y), 0.0, 1.0)), 1.0);
        r6 = float4(SceneColAt(clamp(float2(float2(r6.zw).x, 1.0 - float2(r6.zw).y), 0.0, 1.0)), 1.0);
        r0 = r7 * r7 + r0;
        r3 = r3 + r7;
        // 54-58
        r7 = float4(r1.xy, r1.xy) * float4(0.0, 2.0, -3.0, -2.0) + float4(oilP, oilP);
        r8 = float4(SceneColAt(clamp(float2(float2(r7.xy).x, 1.0 - float2(r7.xy).y), 0.0, 1.0)), 1.0);
        r7 = float4(SceneColAt(clamp(float2(float2(r7.zw).x, 1.0 - float2(r7.zw).y), 0.0, 1.0)), 1.0);
        r0 = r8 * r8 + r0;
        r3 = r3 + r8;
        // 59-62
        r1.zw = r1.xy * float2(1.0, 2.0) + oilP;
        r8 = float4(SceneColAt(clamp(float2(float2(r1.zw).x, 1.0 - float2(r1.zw).y), 0.0, 1.0)), 1.0);
        r0 = r8 * r8 + r0;
        r3 = r3 + r8;
        // 63-67
        r1.zw = r1.xy * float2(2.0, 2.0) + oilP;
        r8 = float4(r1.xy, r1.xy) * float4(-4.0, -4.0, -3.0, -3.0) + float4(oilP, oilP);
        r1 = float4(SceneColAt(clamp(float2(float2(r1.zw).x, 1.0 - float2(r1.zw).y), 0.0, 1.0)), 1.0);
        r0 = r1 * r1 + r0;
        r1 = r1 + r3;
        // 68-72：窗口 A 的 mean / var / |三通道| 和
        r1 = r1 * 0.11111111;
        r3 = r1 * r1;
        r0 = r0 * 0.11111111 - r3;
        r0.x = abs(r0.y) + abs(r0.x);
        r0.x = abs(r0.z) + r0.x;
        // 73-77：窗口 B 起手（r8 已是 (-4,-4)/(-3,-3) 的地址）
        r3 = float4(SceneColAt(clamp(float2(float2(r8.xy).x, 1.0 - float2(r8.xy).y), 0.0, 1.0)), 1.0);
        r8 = float4(SceneColAt(clamp(float2(float2(r8.zw).x, 1.0 - float2(r8.zw).y), 0.0, 1.0)), 1.0);
        r0.yzw = r8.xyz * r8.xyz;
        r0.yzw = r3.xyz * r3.xyz + r0.yzw;
        r3.xyz = r3.xyz + r8.xyz;
        // 78-82
        r3.xyz = r2.xyz + r3.xyz;
        r0.yzw = r2.xyz * r2.xyz + r0.yzw;
        r0.yzw = r4.xyz * r4.xyz + r0.yzw;
        r2.xyz = r4.xyz + r3.xyz;
        r2.xyz = r8.xyz + r2.xyz;
        // 83-91：注意 L87 与 L84 都是 r5（重复）、L91 与 L88 都是 r5（重复）—— 照抄
        r0.yzw = r8.xyz * r8.xyz + r0.yzw;
        r0.yzw = r5.xyz * r5.xyz + r0.yzw;
        r0.yzw = r6.xyz * r6.xyz + r0.yzw;
        r0.yzw = r7.xyz * r7.xyz + r0.yzw;
        r0.yzw = r5.xyz * r5.xyz + r0.yzw;
        r2.xyz = r5.xyz + r2.xyz;
        r2.xyz = r6.xyz + r2.xyz;
        r2.xyz = r7.xyz + r2.xyz;
        r2.xyz = r5.xyz + r2.xyz;
        // 92-96
        r2.xyz = r2.xyz * 0.11111111;
        r3.xyz = r2.xyz * r2.xyz;
        r0.yzw = r0.yzw * 0.11111111 - r3.xyz;
        r0.y = abs(r0.z) + abs(r0.y);
        r0.y = abs(r0.w) + r0.y;
        // 97-103：varA < min(varB,100) ? meanA : (varB<100 ? meanB : 0)
        r0.z = min(r0.y, 100.0);
        r0.y = (r0.y < 100.0) ? 1.0 : 0.0;
        r0.x = (r0.x < r0.z) ? 1.0 : 0.0;
        r2.w = 1.0;
        r2 = (r0.y != 0.0) ? r2 : float4(0, 0, 0, 0);
        r1.w = 1.0;
        col = (r0.x != 0.0) ? r1.xyz : r2.xyz;
    }

    // 6.582：CameraFilterPackLegacy_FX_superDot（legacy SetFilter "SuperDot"）
    //   EXACT 转写 temp\evidence\ex_3left\camerafilterpacklegacy_fx_superdot_1.asm（ps_4_0，22 条指令）。
    //   常量归属由 asm 用法反推：cb0[3].xy = _ScreenResolution.xy —— 组件 SetVector 写的是
    //   `src.width, src.height, 0, 0`（il_3left.txt 26A1-26BE），不是 1/w；`_TimeX` 与
    //   `_Distortion`（Properties 默认 0.3）在编译期都被优化掉 ⇒ 纯空间量化，无时间、无强度。
    //   骨架：像素坐标 → 8×8 格（round_ne(p/8)·8）→ 取格中心色 → 乘格内偏移 d 的多项式权重。
    if (sdot_on > 0.5) {
        float2 sdP = float2(uv.x, 1.0 - uv.y) * float2(1.0 / inv_w, 1.0 / inv_h);   // 1：v0·SR（像素）
        float2 sdG = round(sdP * 0.125) * 8.0;                                      // 2-4：最近格点（像素）
        float2 sdD = sdP - sdG;                                                     // 5：格内偏移 d ∈ [-4,4]
        float2 sdS = sdG * float2(inv_w, inv_h);                                    // 6：格点 uv
        float3 sdC = SceneColAt(clamp(float2(sdS.x, 1.0 - sdS.y), 0.0, 1.0));       // 7：格中心色
        float2 sdT = sdD * 0.125;                                                   // 8：  t = d/8
        float2 sdA = sdD * sdT;                                                     // 9：  d·t
        float2 sdB = sdT * sdA;                                                     // 10： t·(d·t)
        float2 sdE = sdT * sdT;                                                     // 11： t²
        float2 sdQ = sdB * 0.0625;                                                  // 12
        float2 sdR = sdA * 0.03125;                                                 // 13
        float2 sdU = sdE * sdR - sdQ;                                               // 14
        float2 sdV = sdA * 0.03125 + sdU;                                           // 15
        float2 sdW = sdV * 32.0 + 0.5;                                              // 16：w = 0.5 + d²/8 − d³/32 + d⁴/512
        col = sdC * sdW.x * sdW.y;                                                  // 17-18
    }

    // 6.583：CameraFilterPackLegacy_TV_Video3D（legacy SetFilter "Weird3D"）
    //   EXACT 转写 temp\evidence\ex_3left\camerafilterpacklegacy_tv_video3d_1.asm（ps_4_0，1980 B）。
    //   该 asm **没有任何 cb0[*] 引用**，常量全是立即数 ⇒ 不吃 _TimeX / 不吃强度 / 不吃分辨率。
    //   asm 行序：1-3 量化 / 5-16 列扫描 / 17-18 主色 / 19-30 四邻梯度 / 31-38 法线·点积 /
    //   39-43 k⁶ 增益 / 44-48 水平位置衰减 / 49 合成。
    //   ⚠ 坐标系：asm 的 v0.xy 是 Unity uv（v 向上），SceneColAt 吃 D3D uv（v 向下）⇒ 每处采样 1-v。
    //   ⚠ [loop] 必须写：80 步体内有函数调用，不强制循环 fxc 会展开 80 份，编译时间爆掉。
    if (w3d_on > 0.5) {
        float2 w3U = float2(uv.x, 1.0 - uv.y);                    // Unity uv
        float2 w3Q = floor(w3U * 500.0) * 0.002;                  // 1-3：量化到 1/500 网格 (asm: round_ni)
        float3 w3A = float3(0.0, 0.0, 0.0);                       // r2 初值 0
        [loop] for (int w3I = 0; w3I < 80; ++w3I) {               // 5-16：无 break，后满足者覆盖前者
            float  w3Y  = w3Q.y - (float)w3I * 0.002;             // 8
            float2 w3R3 = float2(w3Q.x + 0.75, 2.0 * w3Y + 0.375); // 10-11 (r3.xy)
            float2 w3SP = w3R3 * 0.4;                              // 12
            float  w3S  = SceneColAt(clamp(float2(w3SP.x, 1.0 - w3SP.y), 0.0, 1.0)).r;   // 13
            if (w3Q.y < w3S * 0.2 + w3Y) w3A = float3(w3R3, w3S * 0.2);                  // 14-16 movc
        }
        float2 w3C   = w3A.xy;                                    // r2.xy (未乘 0.4)
        float  w3CY  = w3C.y * 0.4;
        float3 w3Col = SceneColAt(clamp(float2(w3C.x * 0.4, 1.0 - w3CY), 0.0, 1.0)).rgb; // 17-18 主色
        float  w3Up  = SceneColAt(clamp(float2(w3C.x * 0.4, 1.0 - (w3C.y + 0.004) * 0.4), 0.0, 1.0)).r;  // 19-22
        float  w3Dn  = SceneColAt(clamp(float2(w3C.x * 0.4, 1.0 - (w3C.y - 0.004) * 0.4), 0.0, 1.0)).r;  // 21-22
        float  w3Gy  = max(w3Up * 0.2 - w3Dn * 0.2, 0.003);       // 23-24
        float  w3Rt  = SceneColAt(clamp(float2((w3C.x + 0.004) * 0.4, 1.0 - w3CY), 0.0, 1.0)).r;         // 25-28
        float  w3Lf  = SceneColAt(clamp(float2((w3C.x - 0.004) * 0.4, 1.0 - w3CY), 0.0, 1.0)).r; // 27-28
        float  w3Gx  = max(w3Rt * 0.2 - w3Lf * 0.2, 0.003);       // 29-30 (asm: mad r0.x, r5.x, 0.2, -r0.x)
        float3 w3N   = normalize(float3(w3Gx * 0.008, w3Gy * 0.008, -0.000064));         // 31-36
        float  w3K   = w3N.x * 0.707107 - w3N.z * 0.707107;       // 37
        w3Col *= max(w3K, 0.2);                                   // 38-39
        float  w3K2  = w3K * w3K;                                 // 40
        w3Col *= (w3K2 * (w3K2 * w3K2) + 1.0);                    // 41-43：k⁶+1
        float2 w3Dec = float2(floor(w3U.x * 500.0) * 0.0016 - 0.4,   // 44-45：r0.z = round_ni(v0.x·500)
                              floor(w3U.y * 500.0) * 0.002);         // 46：   r0.y = round_ni(v0.y·500)
        float  w3DD  = dot(w3Dec, w3Dec) + w3A.z * w3A.z;         // 47
        col = w3Col * (1.0 - w3DD) + w3DD * 0.8;                  // 48-49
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
        float4 bzSA = gSnow.SampleLevel(gNoiseSamp, float2(bzDx * bzS, 1.0 - bzY40 * bzS), 0.0);   // 41-42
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
        float4 bzSB = gSnow.SampleLevel(gNoiseSamp, float2(bzR2x * bzS, 1.0 - (bzT * 0.5 + bzY) * bzS), 0.0);
        float bzAcc = bzDx + bzSB.y;                                    // 62（+ r2.y = 采样 .y）
        // 63-79
        float bzY4  = uv.x * 0.5 + bzTb;                                // 65
        float bzW3  = uv.x * 2.0 + bzA1;                                // 64
        float bzS2  = sin(bzTb * 0.015625 + 2.0);                       // 66-67
        float bzR2x2 = sin(bzT * 0.083333 + bzW3) * 0.125 + bzT;        // 68-70
        float bzY2  = sin(bzT * 0.055556 + bzY4) * 0.083333 + bzQz;     // 71-73
        float bzR3y = bzY * 0.5 + bzQz;                                 // 74
        float bzR3x = bzY4 - bzY2;                                      // 77
        float4 bzSC = gSnow.SampleLevel(gNoiseSamp, float2(bzR3x * bzS, 1.0 - bzR3y * bzS), 0.0);   // 78-79
        // 80-84
        float bzR2x80 = bzW3 - bzR2x2;                                  // 80
        float bzY81 = bzA1 * bzR2x80;                                   // 81
        float bzR2y82 = bzY81 * 0.015625 + (bzT + 2.0 * bzY);           // 82（76：r0.x = T + 2Y）
        float4 bzSD = gSnow.SampleLevel(gNoiseSamp, float2(bzR2x80 * bzS, 1.0 - bzR2y82 * bzS), 0.0);  // 83-84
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
        float rnAcc = gRain.SampleLevel(gNoiseSamp, float2(q1x, 1.0 - q1y), 0.0).x * rnI * 0.3;   // 41-48
        rnAcc += gRain.SampleLevel(gNoiseSamp, float2(q2x, 1.0 - q2y), 0.0).x * rnI * 0.5;        // 43-48（46-47 行只有一次 ×0.5）
        float q3x = q2x * 0.65 + 0.1;                            // 44
        float q3y = q2y * 0.65 + r3y;                            // 45
        rnAcc += gRain.SampleLevel(gNoiseSamp, float2(q3x, 1.0 - q3y), 0.0).x * rnI * 0.7;        // 49-53
        float q4x = q3x * 0.5 + 0.1;                             // 50
        float q4y = q3y * 0.5 + r3y;                             // 51
        rnAcc += gRain.SampleLevel(gNoiseSamp, float2(q4x, 1.0 - q4y), 0.0).x * rnI * 0.9;        // 54/60-61
        float q5x = q4x * 0.4 + 0.1;                             // 55
        float q5y = q4y * 0.4 + r3y;                             // 56
        rnAcc += gRain.SampleLevel(gNoiseSamp, float2(q5x, 1.0 - q5y), 0.0).x * rnI * 0.9;        // 58-59/62
        float3 srcD = SceneColAt(clamp(uv + float2(rnAcc * rnD, -rnAcc * rnD), 0.0, 1.0));   // 63-64
        float3 src0 = SceneColAt(uv);                                                        // 66
        float3 rnMix = src0 + rnF * (rnAcc + srcD - src0);                                   // 67-68
        // 6.367b：const 项也必须乘 Intensity（asm 71 行 `mul r2.x, r2.y, cb0[2].z` ⇒ const = tex.y·Intensity，
        //   72 行再乘 StormFlashOnOff=1）。I=100 段 r3z=0.99 恰好落在雨贴图 y=0 行的低值区（const≈0）没暴露；
        //   I=50 段 r3z≈0.62 落在高绿行（tex.y 均值 0.2295），const 单项就有 13.17 级，漏乘 Intensity 会放大 4×。
        float rnConst = gRain.SampleLevel(gNoiseSamp, float2(uv.x * 0.001 + r3z, 1.0), 0.0).y * rnI * rnF;   // 57/70-72
        rnMix += 0.9 * rnConst;                                                              // 73
        rnMix -= src0;                                                                       // 74
        col = src0 + rnF * rnMix;                                                            // 75
    }

    // ---- BlurHole 两支（6.535 ⑤ 判据定案：证据 temp\audit\evidence_6535_bh_center_branch.md §⑤）----
    //   分支**由事件指向的组件类决定，与属性组合无关**：
    //     · `CameraFilterPack_Blur_Tilt_Shift_Hole` → Shader.Find("BlurTiltShift_Hole") = 资产 @2659/@2760
    //       ⇒ 组件内 `FastFilter > 1` 才跑四趟乒乓（IL AC64–AC6B；FastFilter<=1 直通单 Blit @AD1E）
    //       ⇒ 我方既有四趟链（btsh_1 垂直 → btsh_3 水平 → btsh_2 差色合流）
    //     · `CameraFilterPack_Blur_BlurHole` → Shader.Find("BlurHole") = 资产 @2803，单 pass 单次 Blit
    //   C++ 侧用 `cp_hole`（事件 filter 名含 `Tilt_Shift_Hole`）编码这个类信息，落到状态上即
    //   `bh_alpha_in = −1`（6.533 起不再用 cp_zoomfade=−100 哨兵）。**显式判据**见下面 bh_four_pass。
    // 两套槽位表（**EXACT**：IL `ldstr` 属性名 + 资产 m_NameIndices/m_VectorParams 名↔偏移）：
    //   单趟 @2803（`BlurHole`）：b36 `_Distortion`←Size、b40 `_Radius`←_Radius、b44 `_SpotSize`←_SpotSize、
    //     b48 `_CenterX`←_CenterX、b52 `_CenterY`←_CenterY、b56 `_Alpha`←_AlphaBlur、
    //     b60 `_Alpha2`←_AlphaBlurInside、b64 `_ScreenResolution`、b80 `_MainTex_ST`
    //   四趟 @2659/@2760（`BlurTiltShift_Hole`）：b36 `_Amount`←Amount、b40 `_Value1`←Smooth、
    //     b44 `_Value2`←Size、b48 `_Value3`←PositionX、b52 `_Value4`←PositionY、b96 cb1[6]=`_ScreenParams`
    //     （`FastFilter` 不进材质，只决定趟数/靶尺寸；`_MainTex2` = 乒乓 B）
    //   6.762：单趟 @2803（`CameraFilterPack/BlurHole`）已从 resources.assets 提取并反汇编落地
    //     （`temp\evidence\shaders\blurhole_1.asm`，ps_4_0 83 行）：5×5 盒式（0.4×0.4×0.25=0.04）、
    //     带符号 `_SpotSize*0.15` 孔边平滑、内 `_Alpha2` / 外 `_Alpha` 混合。
    if (bh_on > 0.5) {
        const bool bh_four_pass = (bh_alpha_in < -0.5);
        if (bh_four_pass) {
            // 6.532：btsh_2 差色合流（真值 temp\evidence\shaders\btsh_2.asm L36-40）
            //   `add r0.yzw, r1.xxyz, -r2.xxyz` / `mad o0.xyz, r0.xxxx, r0.yzwy, r2.xyzx`
            //   ⇒ o = m·(t0 − t1) + t1 = lerp(t1, t0, m)，t0 = `_MainTex`（源原图）、
            //   t1 = `_MainTex2`（模糊乒乓的输出）。
            //   **方向（已按参数符号与 6.532 实测帧校正）**：两条掩膜用的是**同一个 t**
            //     t = saturate((d − inner) / (−range)) = saturate((inner − d) / range)
            //     · 复合支 m = smoothstep(t)（asm 34-35：`mul_sat` → `mad r0.y,-2t+3` → `t·t` →
            //       `mul r0.x, r0.x, r0.y`，**没有** btsh_1 那步 `mad …,1`）⇒ 孔内(小 d) m→1、孔外 m→0
            //       ⇒ lerp 后 **孔内取 t0 原图（锐）、孔外取 t1 模糊整幅**。
            //     · 模糊支 w = 1 − smoothstep(t) ⇒ 孔外 w=1（全强度模糊）、孔内趋 0，
            //       与上一条互补，正是 "tilt-shift + 中心锐孔" 的语义。
            //   ⚠ 6.532 之前的初稿把方向写反（误以为孔内取模糊），实测帧（probe_bh2，Size=20/Smooth=50）
            //     显示中心锐、四周沿 x 拖尾 ⇒ 已按上表改正注释（代码本身 m=smoothstep 一直是对的）。
            //   cb0 打包与 btsh_1/3 不同（btsh_2: Cx=cb0[2].w、Cy=cb0[3].x、range=cb0[2].y、
            //   inner=cb0[2].z；且**不声明 CB1**，故 cb1[6].x/.y 只属模糊支 btsh_1/3）——
            //   我方按 uniform 名传值，槽↔字段名映射台账记 APPROX。
            //   t1 的编排：render_post.inl 的 bh 段先跑 btsh_1（垂直→乒乓A）、btsh_3（水平→乒乓B），
            //   本趟读乒乓 B（t29）。三张靶都是全分辨率 ARGBHalf⇔R16G16B16A16_FLOAT。
            //   uv 不翻转：asm 20-21 直接 `-v0.xy + cb0[3].xy/.x`，无 `1−v` 那步；本谱/真谱 Center 全 50/50，
            //   翻转与否在中心对称下等价（非中心情形待对拍）。
            //   cb0 打包与 btsh_1/3 不同（btsh_2: Cx=cb0[2].w、Cy=cb0[3].x、range=cb0[2].y、
            //   inner=cb0[2].z；且**不声明 CB1**，故 cb1[6].x/.y 只属模糊支 btsh_1/3）——
            //   我方按 uniform 名传值，槽↔字段名映射台账记 APPROX。
            //   t1 的编排：render_post.inl 的 bh 段先跑 btsh_1（垂直→乒乓A）、btsh_3（水平→乒乓B），
            //   本趟读乒乓 B（t29）。三张靶都是全分辨率 ARGBHalf⇔R16G16B16A16_FLOAT。
            float d = (bh_alpha_in > -1.5) ? length(float2(bh_cx, bh_cy) - uv)
                    : ((bh_alpha_in > -2.5) ? length(float2(bh_cx - uv.x, 0.5 - uv.x))
                                            : length(float2(0.5 - uv.y, bh_cx - uv.y)));
            float t = saturate((d - bh_radius) / (-max(bh_spot, 1e-4)));
            float m = t * t * (3.0 - 2.0 * t);          // smoothstep(t)
            float3 t0 = SceneColAt(uv);                  // _MainTex：源原图
            const float bh_sc = (bh_alpha > 0.001 && bh_alpha < 0.999) ? bh_alpha : 1.0;
            float3 t1 = gBloomPong.SampleLevel(gSamp, clamp(uv, 0.002, 0.998) * bh_sc, 0.0).rgb;   // _MainTex2：模糊后的整幅
            col = m * (t0 - t1) + t1;
        } else {
            // 6.762：EXACT CameraFilterPack/BlurHole（temp\evidence\shaders\blurhole_1.asm）
            float2 bstep = float2(inv_w, inv_h) * bh_size;
            float3 bacc = 0.0;
            [unroll] for (int bi = -2; bi <= 2; ++bi) {
                [unroll] for (int bj = -2; bj <= 2; ++bj) {
                    float2 buv = clamp(uv + float2(float(bi), float(bj)) * bstep, 0.0, 1.0);
                    bacc += SceneColAt(buv) * 0.04;
                }
            }
            float2 bdiff = float2(bh_cx, 1.0 - bh_cy) - uv;
            float bdist = length(bdiff);
            float bden = (abs(bh_spot * 0.15) > 1e-6) ? (bh_spot * 0.15) : 1e-6;
            float bt = saturate((bdist - bh_radius) / bden);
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
    if (chroma_on > 0.5 && chroma_a >= 0.0 && (copy_mode < 0.5 || copy_mode > 8.5)) {
        float zoomf = 1.0 + chroma_zoom * (sin(0.1 * time_sec * chroma_speed) * 0.1 - 0.1);
        float2 q = uv + chroma_fade * (uv - 0.5) * (zoomf - 1.0);
        float d = abs(q.x - 0.5) * chroma_a;
        float off = 0.019 * d;
        float3 c0 = SceneColAt(clamp(q, 0.0, 1.0));
        float rr = SceneColAt(clamp(float2(q.x + off, q.y), 0.0, 1.0)).r;
        float bb = SceneColAt(clamp(float2(q.x - off, q.y), 0.0, 1.0)).b;
        col.r = c0.r + chroma_fade * (rr - c0.r);
        col.g = c0.g;
        col.b = c0.b + chroma_fade * (bb - c0.b);
    }
    // C) CameraFilterPack_Distortion_Dream2（dd2_01.asm）：回采型（uv2 = (i.uv + 0.02*rx/ry)*0.9）。
    //   原版两段是因为"第二段要读第一段的靶"；顺序链每趟的源就是上一趟的输出 ⇒ 链上一趟即可。
    //   取样源走 SceneColAt（链源 / 单段模式的 gScene），旧两段路径另有 PostColAt 版（copy_mode 6.5..7.1）。
    if (dd2_on > 0.5 && copy_mode < 0.5) {
        float T = dd2_time;
        float v = 1.0 - i.uv.y;
        float su = i.uv.x * dd2_speed + dd2_dist * T;
        float sv = v * dd2_speed + dd2_dist * T;
        float aa = 1.0 + 0.5 * sin(su);
        float db = 1.0 + 0.5 * cos(sv);
        float rx = aa + sin(db);
        float ry = cos(aa) + db;
        float2 uv2 = float2((i.uv.x + 0.02 * rx) * 0.9, 1.0 - (v + 0.02 * ry) * 0.9);
        col = SceneColAt(uv2);
    }
    // B) CameraFilterPackLegacy/Color_Chromatic_Aberration（SetFilter("Aberration")）
    //    aberration_legacy_p1.dxbc：常量平移（已在 Blur 之前通过 SceneColAber 采样，避免 Blur 后覆写未模糊的 R/B）
    // ---- 6.749 Legacy FX_Glitch1（真值 temp\evidence\shaders\glitch1_p1_d.asm 全 91 条 + 组件 IL）
    //   cb0[2].x = _TimeX（动态）：round(T*4)*37.5 进块种子；round(h*16*T)/h 进逐块哈希的帧相位。
    //   cb0[2].y = _Value（组件默认恒 6.0，ffxSetFilterPlus `case Filter.Glitch: break` 不改它）。
    //   cb0[4] = _MainTex_ST=(1,1,0,0)（TRANSFORM_TEX），不是 _ScreenResolution ⇒ uv 不乘分辨率，
    //   块种子 = round(uv.y*16)/16 + round(T*4)*37.5 ⇒ 16 条横带（不是逐像素行）。
    //   两路哈希各 0.5 权 ⇒ gx∈[-1,1]，再取 sgn(gx)·max(0,(|gx|−0.6)·2.5)（|gx|≤0.6 不错位）。
    //   位移 sh = shift*_Value：uv.x += 0.1*sh；YUV 域 U 除以 (1−3|sh|·sat(0.5−sh))、
    //   V 加 0.125*sh·sat(sh−0.5)，再 YUV→RGB 逆变换。哈希内积 = a*(12.9898+78.233)（dp2 两条目）。
    if (glitch > 0.01) {
        float T = glitch_time;
        float Val = glitch;
        float by = round(uv.y * 16.0) * 0.0625 + round(T * 4.0) * 37.5;
        float fy = round(T * 8.0) * 0.125;
        bool flipY = frac(sin(dot(fy.xx, float2(12.9898, 78.233))) * 43758.546875) > 0.99;
        float h0 = frac(sin(dot(by.xx, float2(12.9898, 78.233))) * 43758.546875) * 16.0;
        float q = (h0 > 1e-4) ? round(h0 * T) / h0 : 0.0;
        float tt = q * 5.0 + uv.y;
        float a11 = round(tt * 11.0) * 0.090909;
        float a7  = round(tt * 7.0) * 0.142857;
        float h11 = frac(sin(dot(a11.xx, float2(12.9898, 78.233))) * 43758.546875);
        float h7  = frac(sin(dot(a7.xx, float2(12.9898, 78.233))) * 43758.546875);
        float gx = (0.5 * h7 + 0.5 * h11) * 2.0 - 1.0;
        float sgn = (gx > 0.0) ? -1.0 : ((gx < 0.0) ? 1.0 : 0.0);
        float shift = sgn * max((abs(gx) - 0.6) * 2.5, 0.0);
        float sh = shift * Val;
        float sat1 = saturate(0.5 - sh);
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
    // SRC: temp\evidence\shaders_asm\camerafilterpacklegacy_color_sepia_1.asm（ps_4_0 逐行，CB0[2].z = k = _Intensity）：
    //   sample r0   = c
    //   dp3    r0.w = dot(c, (0.222, 0.707, 0.071))        ⇒ lum
    //   add    r1   = -r0.xyzx + r0.wwww                   ⇒ r1 = lum - c    ← 方向是 lum 减 c！
    //   mad    r0   = k * r1 + r0                          ⇒ c + k*(lum - c)
    //   mad    o0   = k * (0.437, 0.171, 0.078) + r0       ⇒ + k*tint
    // ⇒ out = c + k*(lum - c) + k*(0.437, 0.171, 0.078)，无 lerp、无 saturate（8bit 靶自动钳）。
    //   方向是 lum-c：把颜色朝亮度收缩再染棕 ⇒ 饱和色必然塌成棕。
    //   2026-12-25 修正：旧代码写成 (col - lum)，符号反了 —— 那是"把颜色从亮度推开"，
    //   纯红 (1,0,0) 代入仍是 (1,0,0)，六色块完全不褐化（第四层 sepia 谱 meanΔ 22.19、>8% 22.88% 就是他）。
    //   真值逐点校验（k=1；stimulus 由 invert 谱 255-inv 反推）：
    //     红(255,0,0)→(168,100,76)  绿(0,255,0)→(255,224,200)  蓝(0,0,255)→(129,62,38)
    //     青(0,255,255)→(255,242,218) 品红(255,0,255)→(186,118,95) 黄(255,255,0)→(255,255,255)
    //   注：旧注释用灰值 v=0 / v=204 校验，灰时 lum==c、差恒为 0，符号错根本测不出来。
    {
        float lum = dot(col, float3(0.222, 0.707, 0.071));
        col = col + sepia * (lum - col) + sepia * float3(0.437, 0.171, 0.078);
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

    // Invert（归档 §38：6.168 / 6.307 的 0.70 为 OrbitProbe 漏隐藏 UMM blocking UI 黑罩所致，恢复纯 1.0 - col）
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
        float py  = floor(vv.y * 288.0);
        float pr  = py * 0.003472;                            // py/288
        float R2  = VhsHash(dot(float2(0.4 * T, pr), float2(12.9898, 78.233)));
        float R3  = VhsHash(dot(float2(0.013 * T, py * 0.001458), float2(12.9898, 78.233)));
        // 6.531 勘误（real_vhs_1.asm L78/L81/L89）：抖动 = 0.004·R3 **+ 0.005·cos(R2)**，
        //   此前漏掉 cos(R2) 项 ⇒ 抖动相位只剩一个 hash 通道，颗粒图案与相位都不对。
        //   待核（BLOCKED）：VhsHash 内层 asm 为 cos、我方为 sin，全链改 cos 需实机帧对比，本轮不动。
        float xd  = (0.004 * R3 + 0.005 * cos(R2)) * x3 + x2;   // L81/L89/L90
        float qx  = floor(xd * 52.0) * 0.019231;              // L91-93 列量化 1/52

        // L94-105：相位微扰（垂直量化到 288 行）
        float sn  = sin(pr), cs = cos(pr);
        float nz  = 0.5 * (max(sin(64.0 * T + 0.083333 * py), 0.0)
                         + max(sin(16.0 * T + 0.048611 * py), 0.0)) + 0.5;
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
        float r2xr = floor(VhsSgnFrac(30.0 * T) * 8.0);
        float r2yr = floor(VhsSgnFrac(3.75 * T) * 8.0);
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
        // 6.601：Legacy（1.0 / 3.0）与 Advanced（2.0）分流；统一先翻到 Unity Y-up 坐标
        float2 u_uni = float2(uv.x, 1.0 - uv.y);
        float2 duv = (u_uni - 0.5) * 2.2;
        float wx = duv.x * (1.0 + (0.2 * abs(duv.y)) * (0.2 * abs(duv.y)));
        float wy = duv.y * (1.0 + (0.25 * abs(wx)) * (0.25 * abs(wx)));
        float qx = wx * 0.5 + 0.5;
        float qy = wy * 0.5 + 0.5;
        float qxm = qx * 0.92 + 0.04;
        float qym = qy * 0.92 + 0.04;
        float scr_h = 1.0 / max(inv_h, 1e-6);
        if (arcade_on < 1.5 || arcade_on > 2.5) {
            // CameraFilterPackLegacy/TV_ARCADE（temp\evidence\shaders_asm\camerafilterpacklegacy_tv_arcade_1.asm）：
            //   不读 _Distortion、结尾直接 100% 输出 CRT（oob 写黑）。
            float qym3 = qy * 0.92 + 0.041;
            float jit = sin(21.0 * qym + 0.3 * arcade_time)
                      * sin(29.0 * qym + 0.7 * arcade_time)
                      * sin(31.0 * qym + 0.33 * arcade_time + 0.3);
            float2 s1 = float2(qxm + 0.0017 * jit + 0.001, 1.0 - qym3);
            float2 s2 = float2(0.92 * qx + 0.75 * (0.0017 * jit + 0.025) + 0.041, 1.0 - (qym3 - 0.015));
            float3 c1a = SceneColAt(s1) + 0.05;
            float3 c2a = SceneColAt(s2);
            float3 cc = c1a + c2a * float3(0.08, 0.05, 0.08);
            cc = saturate(cc * 0.6 + 0.4 * cc * cc);
            float m = pow(max(16.0 * qxm * qym * (1.0 - qxm) * (1.0 - qym), 1e-6), 0.3);
            float sc2 = pow(max(0.35 + 0.35 * sin(1.5 * qym * scr_h + 3.5 * arcade_time), 1e-6), 1.7) * 0.7 + 0.4;
            sc2 *= 1.0 + 0.01 * sin(110.0 * arcade_time);
            float3 outc = cc * m * sc2 * float3(2.66, 2.94, 2.66);
            if (qxm < 0.0 || qxm > 1.0 || qym < 0.0 || qym > 1.0) outc = float3(0.0, 0.0, 0.0);
            col = outc;
        } else {
            // CameraFilterPack/TV_ARCADE（temp\evidence\shaders_asm\camerafilterpack_tv_arcade_1.asm）：
            //   先按 _Distortion 混叠 UV，结尾 lerp(c0a, outc, _Distortion)。
            float ad = saturate(arcade_d);
            float2 auv = saturate(u_uni + ad * (float2(qxm, qym) - u_uni));
            float jit = sin(21.0 * auv.y + 0.3 * arcade_time)
                      * sin(29.0 * auv.y + 0.7 * arcade_time)
                      * sin(31.0 * auv.y + 0.33 * arcade_time + 0.3);
            float2 s1 = float2(auv.x + 0.0017 * jit + 0.001, 1.0 - (auv.y + 0.001));
            float2 s2 = float2(auv.x + 0.75 * (0.0017 * jit + 0.025) + 0.001, 1.0 - (auv.y + 0.001 - 0.015));
            float3 c0a = SceneColAt(float2(auv.x, 1.0 - auv.y));
            float3 c1a = SceneColAt(s1) + 0.05;
            float3 c2a = SceneColAt(s2);
            float3 cc = c1a + c2a * float3(0.08, 0.05, 0.08);
            cc = saturate(cc * 0.6 + 0.4 * cc * cc);
            float m = pow(max(16.0 * auv.x * auv.y * (1.0 - auv.x) * (1.0 - auv.y), 1e-6), 0.3);
            float sc2 = pow(max(0.35 + 0.35 * sin(1.5 * auv.y * scr_h + 3.5 * arcade_time), 1e-6), 1.7) * 0.7 + 0.4;
            sc2 *= 1.0 + 0.01 * sin(110.0 * arcade_time);
            float3 outc = cc * m * sc2 * float3(2.66, 2.94, 2.66);
            col = lerp(c0a, outc, ad);
        }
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
            if (arcade_d > 0.001) {   // 6.578："两段模式"开关，不再依赖强度 >0.5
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
    if (fmod(ws_flags, 2.0) > 0.5) {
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
    if (fmod(ws_flags, 4.0) > 1.5) {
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
        // 6.752：原版 CameraFilterPack_Noise_TV_2 与 CameraFilterPack_Noise_TV_3 同一 PS（9 条 asm 指令）：
        //   n = tex(Texture2, uv + TimeX*(10, 0.5))
        //   m = tex(_MainTex, uv + (n.r*Fade_Distortion*0.03125, 0))
        //   out = m + Fade*(n - m) + Fade_Additive*n   （Fade 不 clamp）
        //   Fade=1 → 满屏噪波；Fade=0, Add=0 → 原画面恒等。
        float2 uvn = float2(i.uv.x + tvn_time * 10.0, i.uv.y - tvn_time * 0.5);
        float4 nz = (tvn_tex_sel > 0.5) ? gNoise2.Sample(gNoiseSamp, uvn) : gNoise.Sample(gNoiseSamp, uvn);
        float2 m_uv = float2(i.uv.x + nz.r * tvn_dist * 0.03125, i.uv.y);
        // 主画面取链上当前结果（copy_mode 6.5..7.5 保留 bloom 链专用分支），不再乘 tvn_add 到 mcol
        float4 mcol = float4(((copy_mode > 6.5 && copy_mode < 7.5) ? col.rgb : SceneColAt(m_uv)), 1.0);
        if (show_bloom > 0.15 && show_bloom < 0.17) return float4(nz.rgb, 1.0);      // 0.16 只看 noise
        if (show_bloom > 0.18 && show_bloom < 0.20) return float4(mcol.rgb, 1.0);    // 0.19 只看 main
        col = mcol + tvn_fade * (nz - mcol) + tvn_add * nz;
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
        float cca = sin(6.0 * cr0);
        // asm: sincos r0.xy, null, ... —— dst0 = sin（dst1 = null），两项均为 sin
        float csa = sin(12.0 * cr0);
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
        float cc4 = 0.04 * sin((1.0 - i.uv.y) * 800.0);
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
        float q = floor(tvq_time * 20.0);
        precise float px = floor(i.uv.x * 1280.0) * 0.000781;
        precise float py = floor(i.uv.y * 720.0) * 0.001389;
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
        float su = i.uv.x * dd2_dist + dd2_speed * T;
        float sv = v * dd2_dist + dd2_speed * T;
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
        float uu = i.uv.x, vv = 1.0 - i.uv.y;
        float c4 = sin((vv + T) * 4.0), c8 = sin((vv + T) * 8.0), c40 = sin((vv + T) * 40.0);
        float c5 = sin((vv + T) * 5.0);
        float cu10 = sin((uu + T) * 10.0), cu30 = sin((uu + T) * 30.0);
        float dy = cu10 * 0.01 + c5 * 0.05 + cu30 * 0.004;
        float yy = dfg_dist * dy + vv;
        float dx = c4 * 0.0266 + c8 * 0.003 + c40 * 0.0025;
        float xx = dfg_dist * dx + uu;
        col = SceneColAt(clamp(float2((xx + 0.11) * 0.79, 1.0 - (yy + 0.11) * 0.79), 0.0, 1.0));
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
        float2 uv_u = float2(i.uv.x, 1.0 - i.uv.y);
        float2 duv1 = (float2(sin(dt0), cos(dt0)) + uv_u) * dd_dist * 0.15;
        float dar = SceneColAt(float2(duv1.x, 1.0 - duv1.y)).r;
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
        float4 r4 = float4(c0 < 0.2 ? 1.0 : 0.0, c0 < 0.4 ? 1.0 : 0.0, c0 < 0.6 ? 1.0 : 0.0, c0 < 0.8 ? 1.0 : 0.0);  // L34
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
        float ty = 1.0 - i.uv.y;
        float t1 = frac(sin(dot(float2(tT, ty * 25.0), float2(12.9898, 78.233))) * 43758.546875);
        float tz = frac(sin(dot(float2(15.0 * tT, ty * 80.0), float2(12.9898, 78.233))) * 43758.546875);
        float c1 = sin(80.0 * ty * tT * 0.0285714);
        float c2 = sin(25.0 * ty * tT * 0.0285714);
        float td = tvd_dist * (0.004 * t1 * c2 + 0.003 * tz * c1);
        float txx = i.uv.x + td;
        float sy = i.uv.y;
        float3 ca = SceneColAt(clamp(float2(txx + tvd_rgb, sy), 0.0, 1.0));
        float3 cb = SceneColAt(clamp(float2(txx, sy), 0.0, 1.0));
        float3 cc = SceneColAt(clamp(float2(txx - tvd_rgb, sy), 0.0, 1.0));
        col = float3(cc.r, cb.g, ca.b) - 0.04 * sin(ty * 800.0);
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
        float vb = 1.0 - gq.y;                         // 原版 RT 160x144 下 uv 底原点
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
        if (col.r == 0.0) col = GB0;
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
        float u2 = i.uv.x, v2 = 1.0 - i.uv.y;
        float r1x = floor((u2 / v2) * u2 * 200.0);
        float r1y = floor(v2 * 200.0);
        float sz = min(sin(T * 5.6 + v2 * 6.0) + 1.25, 1.0);
        float hh = min(frac(sin((r1x * T * 0.001) * 12.9898 + (r1y * T * 0.001) * 78.233) * 43758.546875) + 0.5, 1.0);
        float gg = sz * 0.75 + (hh - 0.75);
        float3 s = SceneColAt(i.uv);
        float2 q2 = i.uv - 0.5;
        float dd = sqrt(dot(q2, q2));
        float vg = 1.0 - 2.8 * exp2(log2(max(dd, 1e-9)) * 2.1);
        col = vg * float3(gg * s.r, gg * s.r, gg * s.r + 0.052);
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

    if (gen_kind > 0.5) {
        int gk = int(gen_kind + 0.5);
        float2 uv_u = float2(i.uv.x, 1.0 - i.uv.y);
        float2 res = float2(1.0 / max(inv_w, 1e-6), 1.0 / max(inv_h, 1e-6));
        switch (gk) {
            case 1: { // Distortion_Aspiration
                float val = 1.0 - gp0;
                float2 d = uv_u - float2(gp1, gp2);
                float2 dn = d * rsqrt(max(dot(d, d), 1e-12));
                float2 r0 = uv_u + dn * val;
                float2 xm = r0 - 1.0;
                float rx = (r0.x > 1.0) ? (2.0 - r0.x) : r0.x;
                float zx = (r0.x > 1.0) ? (-xm.x) : 0.0;
                if (rx < 0.0) { float r1w = rx + 1.0; zx = zx - (2.0 - r1w) + 1.0; rx = 1.0 - r1w; }
                float ry = (r0.y > 1.0) ? (2.0 - r0.y) : r0.y;
                float zy = (r0.y > 1.0) ? (-xm.y) : zx;
                if (r0.y > 1.0) zy = (-xm.y) + zx;
                if (ry < 0.0) { float r0w = ry + 1.0; zy = zy - (2.0 - r0w) + 1.0; ry = 1.0 - r0w; }
                col = SceneColAt(float2(rx, 1.0 - ry)) - abs(2.0 * zy);
                break;
            }
            case 2: { // Distortion_BlackHole
                float2 c = float2(gp0 * 0.5 + 0.5, -gp1 * 0.5 + 0.5) * res;
                float d = length(c - uv_u * res);
                float r0x = saturate(d * 0.005 - gp2);
                float r0y = 1.0 - saturate(d * 0.002 - gp2);
                float a = r0x - r0y;
                float2 u2 = uv_u + (1.0 - a);
                col = SceneColAt(float2(u2.x, 1.0 - u2.y)) * a;
                break;
            }
            case 3: { // Distortion_Water_Drop
                float n = floor(gp3 + 0.5) + 3.0;
                float2 c = float2(gp0 * 0.5 + 0.5, -gp1 * 0.5 + 0.5);
                float2 dir = uv_u - c;
                float dist = length(dir);
                float2 dn = dir * rsqrt(max(dot(dir, dir), 1e-12));
                float w = (sin(n * dist * 8.0 - 5.0 * gen_time) + 1.0) * 0.5 - 0.3;
                float off = (w * w * w * gp2 * 0.333333) / (dist * 5.0 + 1.0);
                float2 u2 = uv_u - dn * off;
                col = SceneColAt(float2(u2.x, 1.0 - u2.y));
                break;
            }
            case 4:   // Vision_Aura
            case 5: { // Vision_AuraDistortion（6.535 反汇编定案 ⇒ 与 Aura 共用块 + 末尾 7 条分岔）
                // 6.534 命名勘误（真值 temp\audit\ctor_scan_main_6534.md §2）：这两支组件 IL 的
                //   SetColor 属性名是 **"_Value2"**（颜色），不是 "Color"/"_Color"；我方走通用
                //   CB 槽 gc0（颜色）/gp*（float），映射与属性名无关 ⇒ 逻辑不变，仅更正注释口径。
                // 6.531 勘误（真值 va_01.asm L27-113 逐指令，四象限 atan 多项式 ≈ atan2 保留内建）：
                //   mask = sat(cos(2·r1x + a + cos(6a))·0.68 + 40·r·Twist − 3)   ← 原先 sin 且相位项不同
                //   r1x  = Speed·TimeX（cb0[2].x·cb0[4].z = gp3·gen_time）
                //   外循环 k = 0,1,2（原先 3,4,5）
                //   q = p + 0.2·cos(a·k + r1x)（原先 sin(p + fk + a2·fk + tx)，函数与参数都错）
                //   cell = round(g)（原先 floor）；邻域哈希 cos(cell + off + r1x)
                //   权重系数 cos(q·(14.234,16.233999))（原先 sin）
                float2 p = uv_u - float2(gp1, gp2);
                float a = atan2(p.y, p.x);
                float r = length(p);
                float r1x = gp3 * gen_time;
                float mask = saturate(cos(2.0 * r1x + a + cos(a * 6.0)) * 0.68 + (r * gp0 * 40.0 - 3.0));
                float a2 = a - r * gp0;
                float acc = 0.0;
                for (int k = 3; k < 6; ++k) {
                    float fk = float(k);
                    float2 q = p + 0.2 * cos(p + fk + a2 * fk + r1x);
                    float2 g = abs(q) * 10.0;
                    float2 f = frac(g) - 0.5;
                    float2 cell = floor(g);
                    float dmin = 1.0;
                    for (int ix = -1; ix <= 1; ++ix) {
                        for (int iy = -1; iy <= 1; ++iy) {
                            float2 off = float2(ix, iy);
                            float2 h2 = cos(cell + off + gen_time);
                            float h = h2.x + h2.y;
                            dmin = min(dmin, length(f + h * 0.3 - off));
                        }
                    }
                    float2 m2 = cos(q * float2(14.234, 16.233999));
                    acc += dmin * ((m2.x + m2.y) * 0.4 + 0.7);
                }
                float3 aura = acc * float3(gc0_r, gc0_g, gc0_b) * mask;
                if (gk == 4) {
                    // va_01.asm L110-113：o0 = 原始采样 + mask·acc·Color·α
                    col = col + aura * gc0_a;
                } else {
                    // 6.535 反汇编定案（temp\evidence\shaders\vision_auradistortion_01.asm，PS 92 条指令；
                    //   报告 temp\audit\evidence_6535_aura_distortion.md §3.2/§4.1）：L27–109 共 83 条与
                    //   va_01.asm **逐指令相同**，只有末段 7 条（L110-116）分岔：
                    //     s  = mask·acc·(Color.r + Color.g + Color.b)     ← L110-113，三通道**先求和**
                    //     uv += s·(1/3)  **x/y 同一标量**                  ← L114
                    //     o0 = tex(uv)                                    ← L115-116，**不再加 aura 颜色**
                    //   与 va_01 的 `o0 = 场景 + mask·acc·Color·α` 是两条不同的合成方向。
                    //   ⇒ 我方下式与其数值等价（aura 已含 mask/Color；off 三通道均值 = s/3）：
                    //     off = (aura.x+aura.y+aura.z)/3 ；u2 = uv_u + off ；再采样（down-space 取 1−y）。
                    //   ⚠ 唯一未对拍项：asm 在 v0（up-space）上做 `v0.y += δ`，我方 down-space 先加后翻转；
                    //     若日后拿到原版帧发现纵向 bulge 反向，只把 y 改 `−off`（x 不变）。
                    float off = (aura.x + aura.y + aura.z) * 0.333333;
                    float2 u2 = uv_u + off;
                    col = SceneColAt(float2(u2.x, 1.0 - u2.y));
                }
                break;
            }
            case 6: { // Vision_Crystal
                float3 t3 = time_sec + float3(0.07, 0.14, 0.21);
                float3 c3 = cos(t3) + gp0;
                float2 u2 = uv_u + float2(gp1, gp2);
                float2 d = u2 - 0.5;
                float r = max(length(d), 1e-6);
                float2 dn = d / r;
                float3 s3 = sin(r * 9.0 - t3 * 2.0);
                float2 px = u2 + dn * (c3.x * abs(s3.x));
                float2 py = u2 + dn * (c3.y * abs(s3.y));
                float2 pz = u2 + dn * (c3.z * abs(s3.z));
                px = float2(px.x >= 0 ? frac(px.x) : -frac(-px.x), px.y >= 0 ? frac(px.y) : -frac(-px.y)) - 0.5;
                py = float2(py.x >= 0 ? frac(py.x) : -frac(-py.x), py.y >= 0 ? frac(py.y) : -frac(-py.y)) - 0.5;
                pz = float2(pz.x >= 0 ? frac(pz.x) : -frac(-pz.x), pz.y >= 0 ? frac(pz.y) : -frac(-pz.y)) - 0.5;
                float3 addc = 0.01 / max(float3(length(abs(px)), length(abs(py)), length(abs(pz))), 1e-6);
                col = (col + addc) / r;
                break;
            }
            case 7: { // Vision_Drost
                float2 p = uv_u - 0.5;
                float a = atan2(p.x, p.y);
                float f = frac((a + 3.1415) * 0.15916 + gen_time * gp1);
                float3 acc = 0.0;
                for (int k = 0; k < 4; ++k) {
                    float2 q = p * (float(k) - f) + 0.5;
                    if (q.x >= 0.0 && q.y >= 0.0 && q.x <= 1.0 && q.y <= 1.0) {
                        acc = SceneColAt(float2(q.x, 1.0 - q.y));
                    }
                }
                float r = length(0.5 - uv_u);
                float s = saturate((r - gp0) * (-4.0));
                float m = 1.0 - s * s * (3.0 - 2.0 * s);
                col = lerp(col, acc, m);
                break;
            }
            case 8: { // Vision_Plasma
                float4 r1 = gen_time * float4(0.33, 0.924, 0.66, 0.561);
                float cx = sin(uv_u.x * 8.792 + r1.y) * 0.5 + 0.5;
                float v0 = (cos(length(uv_u - float2(cx, 0.5)) * 5.6) + 1.0) * 0.5;
                float v1 = cos(dot(uv_u, uv_u) * 4.62 + r1.x);
                float v2 = cos(length(uv_u - float2(cos(r1.z) * 1.6, sin(r1.w))) * 1.3);
                float sum = (v0 + v1 + v2) / max(gp2, 1e-6);
                float3 c3 = (sin(sum * 6.28 + gen_time * float3(1.1385, 1.0395, 0.4158)) + 1.0) * float3(0.5, 0.5, 0.4);
                float r = length(0.5 - uv_u);
                float s = saturate((r - gp0) / (-0.05 - gp1));
                float m = 1.0 - s * s * (3.0 - 2.0 * s);
                col = lerp(col, c3, m);
                break;
            }
            case 9:   // Vision_Warp
            case 10: { // Vision_Warp2
                float r = length(uv_u - 0.5);
                float z = sin((r - gen_time * 0.333333) * 5.0);
                z = z * z;
                float w = z * 99.999992;
                float s = (z <= 0.001) ? 1.0 : abs(sin(w) / w);
                float t = saturate((r - gp0) / (-0.05 - gp1));
                float m = 1.0 - t * t * (3.0 - 2.0 * t);
                if (gk == 9) {
                    col = lerp(col, float3(s, s, s), m);
                } else {
                    float2 u2 = uv_u - (s * m) * gp2;
                    col = SceneColAt(float2(u2.x, 1.0 - u2.y));
                }
                break;
            }
            case 11: { // AAA_SuperHexagon
                float2 ppx = uv_u * res;
                float hs = res.x * gp0;
                float r1y = hs * 0.010825, r1z = hs * 0.009375, r1w = hs * 0.010825;
                float3 d3 = float3(ppx.y / r1z, ppx.x / r1y, ppx.y / r1z);
                float2 f2 = float2(d3.y >= -d3.y ? frac(abs(d3.y)) : -frac(abs(d3.y)),
                                   d3.z >= -d3.z ? frac(abs(d3.z)) : -frac(abs(d3.z)));
                float3 c3 = floor(d3);
                float2 fm = float2(r1w, r1z) * f2;
                float s1 = hs * 0.00625, s2 = hs * 0.003125, s3 = hs * 0.005413;
                float sl = s2 / s3;
                float r3y = fm.x * sl;
                bool c_lt = fm.y < (r3y - s2);
                bool3 c_xyz = bool3(fm.y < (s2 - r3y), fm.y < r3y, fm.y < (s1 - r3y));
                bool c_x = s3 < fm.x;
                float4 r4 = float4(c3.y - 1.0, c3.z - 1.0, c3.y - 1.0, c3.z);
                float r5z = c_xyz.z ? r4.y : c3.z;
                float2 r5xy = float2(c3.y, c3.z - 1.0);
                float2 r3yz = c_xyz.y ? r5xy : r4.zw;
                float2 r0zw = c_x ? float2(r5xy.x, r5z) : r3yz;
                float r2w = c_lt ? r4.y : c3.z;
                float2 r2yz = c_xyz.x ? r4.xy : float2(c3.y, r2w);
                float hmod = (c3.x * 0.5 >= -(c3.x * 0.5)) ? frac(abs(c3.x * 0.5)) : -frac(abs(c3.x * 0.5));
                float2 hx = (hmod > 0.0) ? r2yz : r0zw;
                float hx_m = (hx.y * 0.5 >= -(hx.y * 0.5)) ? frac(abs(hx.y * 0.5)) : -frac(abs(hx.y * 0.5));
                float2 hpos = float2(2.0 * (hx.x - hx_m) * s3, hx.y * r1z) + float2(hs * 0.010825, hs * 0.00625);
                float2 hd = hpos - ppx;
                float3 hcol = SceneColAt(clamp(float2(hpos.x / res.x, 1.0 - hpos.y / res.y), 0.0, 1.0));
                float3 bcol = float3(gc0_r, gc0_g, gc0_b);
                float3 fcol = float3(gc1_r, gc1_g, gc1_b);
                float hdist = max(abs(hd.x), dot(abs(hd), float2(0.5, 0.866025)));
                float b0 = s1 * gp1 - 1.0;
                float b1 = s1 * gp1 - b0;
                float bt = saturate((hdist * 1.154701 - b0) / max(b1, 1e-6));
                float bm = 1.0 - bt * bt * (3.0 - 2.0 * bt);
                float3 hex_c = lerp(bcol, hcol, bm);
                float2 du = uv_u - 0.5;
                float r2d = 2.0 * (du.x * du.x) * (du.y * du.y) + 0.833333;
                float2 bv = (du * 1.2) * r2d;
                float2 buv = bv + 0.5;
                float2 bv2 = 1.0 - (bv * bv) * 1.804371;
                float bvig = 2.0 * bv2.x * bv2.y;
                float sp = gen_time * 0.25 + buv.x + 0.5;
                float spf = saturate(((sp >= -sp) ? frac(abs(sp)) : -frac(abs(sp))) * 2.0);
                float spm = 1.0 - spf * spf * (3.0 - 2.0 * spf) * 0.5;
                float3 top = (spm + hex_c) * fcol;
                float sy = buv.y * 10.0 + gen_time;
                float syf = ((sy >= -sy) ? frac(abs(sy)) : -frac(abs(sy))) + 12.0;
                float2 sc2 = sin(gen_time * float2(0.333333, 0.2)) * 0.5 + buv.y;
                float3 sbg = SceneColAt(clamp(float2(sc2.x, 1.0 - sc2.y), 0.0, 1.0));
                float3 den = (sbg + syf * 0.076923) * 0.5;
                float3 calc = (top / max(den, 1e-4)) / max(bvig, 1e-4);
                float spotd = length(float2(gp5, gp6) - buv) - gp4;
                float st = saturate(spotd / max(gp3 * 0.15, 1e-6));
                float sm = 1.0 - st * st * (3.0 - 2.0 * st);
                float3 outc = lerp(calc, col, sm);
                col = lerp(outc, col, 1.0 - gp2);
                break;
            }
            case 12: { // Special_Bubble
                float2 p2 = (uv_u * 2.0 - 1.0) * 2.0 - float2(gp0, gp1);
                float4 t1 = gen_time * float4(9.0, 3.0, 5.7, 1.9);
                float2 c1 = cos(t1.yw);
                float4 s1 = sin(t1);
                float2 dx1 = s1.xz * float2(0.15, 0.2) + p2.x;
                float2 dy1 = c1 * 0.8 + p2.y;
                float2 d1 = sqrt(dx1 * dx1 + dy1 * dy1);
                float acc = s1.y / d1.x + s1.w / d1.y;
                float4 t2 = gen_time * float4(1.8, 0.6, 3.9, 1.3);
                float2 c2 = cos(t2.yw);
                float4 s2 = sin(t2);
                float2 dx2 = s2.xz * float2(0.17, 0.14) + p2.x;
                float2 dy2 = c2 * float2(0.4, 0.6) + p2.y;
                float2 d2 = sqrt(dx2 * dx2 + dy2 * dy2);
                acc += s2.y / d2.x + s2.w / d2.y;
                float t3y = cos(gen_time * 1.8) * 0.5 + p2.y;
                float t3x = sin(gen_time * 5.4) * 0.14 + p2.x;
                acc += sin(gen_time * 1.8) / sqrt(t3x * t3x + t3y * t3y);
                float2 u2 = uv_u * 0.8 - acc * gp2 * 0.03125;
                col = SceneColAt(clamp(float2(u2.x, 1.0 - u2.y), 0.0, 1.0));
                break;
            }
            case 13: { // Retro_Loading
                float r0x = (floor(gen_time + 1.0) + gp0 * gen_time * 50.0) * 0.000667;
                float f0 = r0x >= 0 ? frac(r0x) : -frac(-r0x);
                float f30 = f0 * 30.0;
                float bar_y = 30.0 - floor(f30);
                float bar_x = (f30 >= 0 ? frac(f30) : -frac(-f30)) * 50.0;
                float2 g = uv_u * float2(50.0, 30.0);
                float2 gi = floor(g);
                float mask_bar = min(((gi.y >= bar_y) ? 1.0 : 0.0) + ((gi.x >= bar_x) ? 0.0 : ((gi.y + 1.0 >= bar_y) ? 1.0 : 0.0)), 1.0);
                float sgn = (((gi.y * 0.5) >= 0 ? frac(gi.y * 0.5) : -frac(-(gi.y * 0.5))) >= 0.5) ? 1.0 : -1.0;
                float r0w = frac(cos(gi.y) * 10000.0);
                float2 ng = g + float2(-floor(gp0 * gen_time * 10.0) * sgn * r0w, 0.0);
                float mask_grid = ((frac(g.y) >= 0.1) && (frac(ng.x) >= 0.1)) ? 1.0 : 0.0;
                float h0 = frac(sin(dot(floor(ng), float2(12.9898, 78.233))) * 43758.546875) * mask_bar;
                float h1 = frac(sin(dot(floor(ng + float2(0.1, 0.0)), float2(12.9898, 78.233))) * 43758.546875) * mask_bar;
                float h2 = frac(sin(dot(floor(ng - float2(0.1, 0.0)), float2(12.9898, 78.233))) * 43758.546875) * mask_bar;
                float3 s3 = smoothstep(0.0, 1.0, min(float3(h1, h0, h2) * float3(h1, h0, h2) * 4.0, 1.0));
                float3 step_c = float3(s3.x >= 0.25 ? 1.0 : 0.0, s3.y >= 0.25 ? 1.0 : 0.0, s3.z >= 0.25 ? 1.0 : 0.0);
                col = col + step_c * mask_grid;
                break;
            }
            case 14: { // Atmosphere_Snow_8bits
        // 6.753：gp7>0.5 为 Legacy PixelSnow（CameraFilterPackLegacy_Atmosphere_Snow_8bits）精确 8 层 asm 分支。
        // SRC: CameraFilterPackLegacy_Atmosphere_Snow_8bits PS asm（140 指令，区别于高级 Atmosphere_Snow_8bits）
        if (true) {
            float TimeX = gen_time;
            float Thr = gp0;
            float Sz = gp1;
            float DirX = gp2;
            float y_up14 = 1.0 - i.uv.y;   // 6.755：_MainTex_TexelSize.y=1/1080>0 恒 false，movc 选原版 v0.y（向上 y_u）
            float Fade = gp3;
            float3 snow_col;
            {
                float v0 = ((y_up14 + y_up14) * DirX) * 1.600000 + (i.uv.x + i.uv.x);
                float v1 = v0 * 1.010000 + (TimeX * 0.020000);
                float v2 = y_up14 * 2.020000 + (TimeX * 0.501000);
                float v3 = v0 * 1.070000 + (TimeX * 0.020000);
                float v4 = y_up14 * 2.140000 + (TimeX * 0.501000);
                float v5 = (floor(((v3 + (-floor(v3))) * Sz))) * (12.989800) + (floor(((v4 + (-floor(v4))) * Sz))) * (78.233002);
                float v6 = (floor(((v1 + (-floor(v1))) * Sz))) * (12.989800) + (floor(((v2 + (-floor(v2))) * Sz))) * (78.233002);
                float v7 = sin(v6);
                float v8 = sin(v5);
                float v9 = frac((v7 * 13758.544922)) * Thr + -0.900000;
                float v10 = frac((v8 * 13758.544922)) * Thr + -0.900000;
                float v11 = saturate(v10 * 9.999998) * -2.000000 + 3.000000;
                float v12 = saturate(v9 * 9.999998) * -2.000000 + 3.000000;
                float4 v13 = float4(SceneColAt(i.uv), 1.0);
                float v14 = ((saturate(v9 * 9.999998) * saturate(v9 * 9.999998)) * v12) * ((-v13.x) + 1.000000) + v13.x;
                float v15 = ((saturate(v9 * 9.999998) * saturate(v9 * 9.999998)) * v12) * ((-v13.y) + 1.000000) + v13.y;
                float v16 = ((saturate(v9 * 9.999998) * saturate(v9 * 9.999998)) * v12) * ((-v13.z) + 1.000000) + v13.z;
                float v17 = ((saturate(v10 * 9.999998) * saturate(v10 * 9.999998)) * v11) * ((-v14) + 0.100000) + v14;
                float v18 = ((saturate(v10 * 9.999998) * saturate(v10 * 9.999998)) * v11) * ((-v15) + 1.000000) + v15;
                float v19 = ((saturate(v10 * 9.999998) * saturate(v10 * 9.999998)) * v11) * ((-v16) + 1.000000) + v16;
                float v20 = TimeX * 0.050000 + v0;
                float v21 = TimeX * 0.500000 + (y_up14 * 2.000000);
                float v22 = (floor(((v20 + (-floor(v20))) * Sz))) * (12.989800) + (floor(((v21 + (-floor(v21))) * Sz))) * (78.233002);
                float v23 = sin(v22);
                float v24 = frac((v23 * 13758.544922)) * Thr + -0.900000;
                float v25 = saturate(v24 * 9.999998) * -2.000000 + 3.000000;
                float v26 = ((saturate(v24 * 9.999998) * saturate(v24 * 9.999998)) * v25) * ((-v17) + 1.000000) + v17;
                float v27 = ((saturate(v24 * 9.999998) * saturate(v24 * 9.999998)) * v25) * ((-v18) + 1.000000) + v18;
                float v28 = ((saturate(v24 * 9.999998) * saturate(v24 * 9.999998)) * v25) * ((-v19) + 1.000000) + v19;
                float v29 = v0 * 0.900000 + (TimeX * 0.020000);
                float v30 = y_up14 * 1.800000 + (TimeX * 0.510000);
                float v31 = v0 * 0.750000 + (TimeX * 0.070000);
                float v32 = y_up14 * 1.500000 + (TimeX * 0.493000);
                float v33 = (floor(((v29 + (-floor(v29))) * Sz))) * (12.989800) + (floor(((v30 + (-floor(v30))) * Sz))) * (78.233002);
                float v34 = (floor(((v31 + (-floor(v31))) * Sz))) * (12.989800) + (floor(((v32 + (-floor(v32))) * Sz))) * (78.233002);
                float v35 = sin(v34);
                float v36 = frac((v35 * 13758.544922)) * Thr + -0.900000;
                float v37 = sin(v33);
                float v38 = frac((v37 * 13758.544922)) * Thr + -0.900000;
                float v39 = saturate(v38 * 9.999998) * -2.000000 + 3.000000;
                float v40 = ((saturate(v38 * 9.999998) * saturate(v38 * 9.999998)) * v39) * ((-v26) + 1.000000) + v26;
                float v41 = ((saturate(v38 * 9.999998) * saturate(v38 * 9.999998)) * v39) * ((-v27) + 1.000000) + v27;
                float v42 = ((saturate(v38 * 9.999998) * saturate(v38 * 9.999998)) * v39) * ((-v28) + 1.000000) + v28;
                float v43 = saturate(v36 * 9.999998) * -2.000000 + 3.000000;
                float v44 = (v43 * (saturate(v36 * 9.999998) * saturate(v36 * 9.999998))) * ((-v40) + 1.000000) + v40;
                float v45 = (v43 * (saturate(v36 * 9.999998) * saturate(v36 * 9.999998))) * ((-v41) + 1.000000) + v41;
                float v46 = (v43 * (saturate(v36 * 9.999998) * saturate(v36 * 9.999998))) * ((-v42) + 1.000000) + v42;
                float v47 = v0 * 0.500000 + (TimeX * 0.030000);
                float v48 = y_up14 * 1.000000 + (TimeX * 0.504000);
                float v49 = v0 * 0.300000 + (TimeX * 0.020000);
                float v50 = y_up14 * 0.600000 + (TimeX * 0.497000);
                float v51 = (floor(((v47 + (-floor(v47))) * Sz))) * (12.989800) + (floor(((v48 + (-floor(v48))) * Sz))) * (78.233002);
                float v52 = (floor(((v49 + (-floor(v49))) * Sz))) * (12.989800) + (floor(((v50 + (-floor(v50))) * Sz))) * (78.233002);
                float v53 = sin(v52);
                float v54 = frac((v53 * 13758.544922)) * Thr + -0.950000;
                float v55 = sin(v51);
                float v56 = frac((v55 * 13758.544922)) * Thr + -0.940000;
                float v57 = saturate(v56 * 16.666666) * -2.000000 + 3.000000;
                float v58 = ((saturate(v56 * 16.666666) * saturate(v56 * 16.666666)) * v57) * ((-v44) + 1.000000) + v44;
                float v59 = ((saturate(v56 * 16.666666) * saturate(v56 * 16.666666)) * v57) * ((-v45) + 1.000000) + v45;
                float v60 = ((saturate(v56 * 16.666666) * saturate(v56 * 16.666666)) * v57) * ((-v46) + 1.000000) + v46;
                float v61 = saturate(v54 * 19.999996) * -2.000000 + 3.000000;
                float v62 = (v61 * (saturate(v54 * 19.999996) * saturate(v54 * 19.999996))) * ((-v58) + 1.000000) + v58;
                float v63 = (v61 * (saturate(v54 * 19.999996) * saturate(v54 * 19.999996))) * ((-v59) + 1.000000) + v59;
                float v64 = (v61 * (saturate(v54 * 19.999996) * saturate(v54 * 19.999996))) * ((-v60) + 1.000000) + v60;
                float v65 = v0 * 0.100000 + (TimeX * 0.000000);
                float v66 = y_up14 * 0.200000 + (TimeX * 0.510000);
                float v67 = v0 * 0.030000 + (TimeX * 0.000000);
                float v68 = y_up14 * 0.060000 + (TimeX * 0.523000);
                float v69 = (floor(((v65 + (-floor(v65))) * Sz))) * (12.989800) + (floor(((v66 + (-floor(v66))) * Sz))) * (78.233002);
                float v70 = (floor(((v67 + (-floor(v67))) * Sz))) * (12.989800) + (floor(((v68 + (-floor(v68))) * Sz))) * (78.233002);
                float v71 = sin(v70);
                float v72 = frac((v71 * 13758.544922)) * Thr + -0.990000;
                float v73 = sin(v69);
                float v74 = frac((v73 * 13758.544922)) * Thr + -0.960000;
                float v75 = saturate(v74 * 24.999987) * -2.000000 + 3.000000;
                float v76 = ((saturate(v74 * 24.999987) * saturate(v74 * 24.999987)) * v75) * ((-v62) + 1.000000) + v62;
                float v77 = ((saturate(v74 * 24.999987) * saturate(v74 * 24.999987)) * v75) * ((-v63) + 1.000000) + v63;
                float v78 = ((saturate(v74 * 24.999987) * saturate(v74 * 24.999987)) * v75) * ((-v64) + 1.000000) + v64;
                float v79 = saturate(v72 * 100.000099) * -2.000000 + 3.000000;
                float v80 = (v79 * (saturate(v72 * 100.000099) * saturate(v72 * 100.000099))) * ((-v76) + 1.000000) + v76;
                float v81 = (v79 * (saturate(v72 * 100.000099) * saturate(v72 * 100.000099))) * ((-v77) + 1.000000) + v77;
                float v82 = (v79 * (saturate(v72 * 100.000099) * saturate(v72 * 100.000099))) * ((-v78) + 1.000000) + v78;
                float v83 = Fade * ((-v13.x) + v80) + v13.x;
                float v84 = Fade * ((-v13.y) + v81) + v13.y;
                float v85 = Fade * ((-v13.z) + v82) + v13.z;
            snow_col = float3(v83, v84, v85);
            }
            col = snow_col;
            break;
        }
        // 6.568：按 asm 整段重写（Atmosphere_Snow_8bits_1.asm）。真值 = 8 层叠加，每层：
        //   q = u0*scale + t*time  →  s = q - round(q)（对称小数，不是 frac）  →  cell = round(s*Size(gp1))
        //   →  h = frac(cos|sin(dot(cell,(12.9898,78.233))) * 13758.544922)
        //   →  w = smoothstep(saturate((h*Threshold(gp0) - thr) * mul))
        //   细节：第 1 层 sin、其余 cos（第 1 层另一路 cos 被 `mul l(0,0,13758,13758)` 咬成 0，等于废弃）；
        //         第 1 层目标色 (0.1,1,1)，其余 (1,1,1)；最终 col = lerp(原色, 叠加结果, Fade(gp3))。
        //   未复刻：真值 vy 翻转读的是全局 cb0[5].y（滤镜参数里没有），此处沿用 gp2<0 近似。
        float vy = (gp2 < 0.0) ? (1.0 - uv_u.y) : uv_u.y;
        float2 u0 = float2(uv_u.x * 2.0 + vy * 2.0 * gp2 * 1.6, vy * 2.0);
        float3 sc = col;
        const float4 L[8] = {
            float4(1.07, 2.14, 0.050, 0.500),
            float4(1.00, 2.00, 0.050, 0.500),
            float4(0.90, 1.80, 0.020, 0.510),
            float4(0.75, 1.50, 0.070, 0.493),
            float4(0.50, 1.00, 0.030, 0.504),
            float4(0.30, 0.60, 0.020, 0.497),
            float4(0.10, 0.20, 0.000, 0.510),
            float4(0.03, 0.06, 0.000, 0.523)
        };
        const float thrs[8] = {0.90, 0.90, 0.90, 0.90, 0.94, 0.95, 0.96, 0.99};
        const float mul_s[8] = {10.0, 10.0, 10.0, 10.0, 16.666666, 19.999996, 24.999987, 100.000099};
        [unroll] for (int li = 0; li < 8; ++li) {
            float4 p = L[li];
            float2 q = u0 * p.xy + gen_time * p.zw;
            float2 cell = floor((q - floor(q)) * gp1);
            float hv = (li == 0) ? sin(dot(cell, float2(12.9898, 78.233)))
                                 : sin(dot(cell, float2(12.9898, 78.233)));
            float h = frac(hv * 13758.544922);
            float m = smoothstep(0.0, 1.0, saturate((h * gp0 - thrs[li]) * mul_s[li]));
            float3 tgt = (li == 0) ? float3(0.1, 1.0, 1.0) : float3(1.0, 1.0, 1.0);
            sc = lerp(sc, tgt, m);
        }
        col = lerp(col, sc, gp3);
        break;
    }
    case 15: { // Oculus_NightVision1
                float lc = max(gp2, 1.0);
                float line_y = floor(uv_u.y * lc) / lc;   // 6.567：真值 `round_ni r1.x, uv.y*lc`，非 floor
                float n = SceneColAt(float2(uv_u.x + gen_time * 9.0, 1.0 - (line_y + gen_time * 7.0))).x;
                float3 s = SceneColAt(float2(uv_u.x + n * 0.01, 1.0 - line_y));
                float lum = dot(s, float3(0.2, 0.5, 0.3));
                float g = n * 0.3 + 0.7;
                float e = (1.0 - lum * g) * 2.0 + 0.5;
                float f = frac(uv_u.y * lc);
                float w = pow(max(1.0 - abs(f * 2.0 - 1.0), 1e-6), e);
                float v = saturate(lum * g * w);
                float4 c_lo = v * float4(0.4, 1.0, 0.2, 2.0) + (1.0 - 2.0 * v) * float4(0.0, 0.1, 0.0, 1.0);
                float4 c_hi = (2.0 * v - 1.0) * float4(0.9, 1.0, 0.6, 1.0) + (2.0 - 2.0 * v) * float4(0.2, 0.5, 0.1, 1.0);
                float4 c4 = (v < 0.5) ? c_lo : c_hi;
                float2 d = abs(uv_u - 0.5) * gp1;
                float vig = 1.0 - d.x * d.x - d.y * d.y;
                col = c4.xyz * vig;
                break;
            }
            case 16: { // Oculus_NightVision2
                float h = frac(sin(dot(uv_u * float2(0.1, 1.0), float2(12.9898, 78.233))) * 43758.546875 + gen_time);
                float nh = 1.0 - (h * 0.5 + 0.5) * 0.5;
                float3 m;
                m.x = dot(col, float3(2.0, -2.0, -2.0)) + (-2.0);
                m.y = dot(col, float3(1.95, 0.04, -1.6)) + 0.1;
                m.z = dot(col, float3(2.0, -2.0, -2.0)) + (-2.0);
                float3 base_c = lerp(col, m * nh, gp0);
                float st = frac(sin(sin(gen_time * 0.23) + gen_time) + uv_u.y * 2.0 + gen_time * 0.25);
                float b0 = (st >= 0.4) ? 1.0 : 0.0;
                float b1 = (st >= 0.6) ? -1.0 : 0.0;
                float bw = (b0 + b1) * (1.0 - (st - 0.4) * (b0 + b1) * 5.0);
                float s_tex = SceneColAt(float2(uv_u.x * 0.5 + 1.0 + gen_time * 8.0, 1.0 - (uv_u.y + 3.0 + cos(gen_time) * gen_time * 16.0))).x;
                base_c += bw * (s_tex * s_tex);
                float scan = sin(uv_u.y * 300.0 + gen_time * 10.0) * 0.1 + 0.9;
                float flicker = cos(gen_time * 110.0) * 0.01 + 0.79;
                float band = (frac(uv_u.y * 30.0 + gen_time) + 12.0) * 0.076923;
                float vig = uv_u.x * uv_u.y * 6.0 * (1.5 - uv_u.x) * (1.5 - uv_u.y) + 0.5;
                col = base_c * band * vig * scan * flicker;
                break;
            }
            case 17: { // Oculus_NightVision3
                float t = gen_time;
                float st = frac(sin(sin(t * 0.23) + t) + uv_u.y * 2.0 + t * 0.25);
                float b0 = (st >= 0.4) ? 1.0 : 0.0;
                float b1 = (st >= 0.6) ? -1.0 : 0.0;
                float bw = (b0 + b1) * (1.0 - (st - 0.4) * (b0 + b1) * 5.0);
                float jit_on = (sin(cos(t * 2.0) * 2.0 + t) >= 0.9) ? 1.0 : 0.0;
                float jx = jit_on * sin(uv_u.y * 20.0 + t) * 0.004 * (cos(t * 80.0) + 1.0);
                float3 s = SceneColAt(float2(uv_u.x + jx, 1.0 - uv_u.y));
                float s_tex = SceneColAt(float2(uv_u.x * 0.5 + 1.0 + t * 8.0, 1.0 - (uv_u.y + 3.0 + cos(t) * t * 16.0))).x;
                float acc = s.x + bw * (s_tex * s_tex);
                float band = (frac(uv_u.y * 30.0 + t) + 12.0) * 0.076923;
                float vig = (uv_u.x * uv_u.y * 6.0 * (1.5 - uv_u.x) * (1.5 - uv_u.y)) * gp0 + 0.5;
                float v = acc * band * vig;
                float scan = sin(uv_u.y * 300.0 + t * 10.0) * 0.1 + 0.9;
                float flk = cos(t * 110.0) * 0.01 + 0.79;
                float3 tint = float3(0.55, gp0 * 0.25 + 1.55, 0.55) * gp0;
                col = float3(v, v, v) * tint * scan * flk;
                break;
            }
            case 18: { // Oculus_NightVision5
                float t = gen_time;
                float st = frac(cos(cos(t * 0.23) + t) + uv_u.y * 2.0 + t * 0.25);
                float b0 = (st >= 0.4) ? 1.0 : 0.0;
                float b1 = (st >= 0.6) ? -1.0 : 0.0;
                float bw = (b0 + b1) * (1.0 - (st - 0.4) * (b0 + b1) * 5.0);
                float s_tex = SceneColAt(float2(uv_u.x * 0.5 + 1.0 + t * 8.0, 1.0 - (uv_u.y + 3.0 + sin(t) * t * 16.0))).x;
                float streak = bw * (s_tex * s_tex) * 0.125;
                float3 m;
                m.x = dot(col, float3(2.0, -2.0, -2.0)) + (-2.0);
                m.y = dot(col, float3(1.95, 0.04, -1.6)) + 0.1;
                m.z = dot(col, float3(2.0, -2.0, -2.0)) + (-2.0);
                m += streak;
                float band = (frac(uv_u.y * 30.0 + t) + 12.0) * 0.076923;
                float vig = uv_u.x * uv_u.y * 6.0 * (1.5 - uv_u.x) * (1.5 - uv_u.y) + 0.5;
                float scan = cos(uv_u.y * 250.0 + t * 10.0) * 0.1 + 0.9;
                float flk = cos(t * 110.0) * 0.01 + 0.79;
                float3 nv = m * band * vig * scan * flk;
                float bx = uv_u.x * 1.388889;
                float s_sm = max(gp2, 1e-6);
                float m1 = 1.0 - smoothstep(0.0, 1.0, saturate((length(float2(-bx - gp3 + 0.694, -uv_u.y + 0.5)) - gp1) / (-s_sm)));
                float m2 = 1.0 - smoothstep(0.0, 1.0, saturate((length(float2(-bx + gp3 + 0.694, -uv_u.y + 0.5)) - gp1) / (-s_sm)));
                nv = nv * (1.0 - m1 * m2);
                col = lerp(col, nv, gp0);
                break;
            }
            case 19: { // Oculus_ThermaVision
                float l = (col.r + col.g + col.b) * 0.333333;
                float tv = max(gp0, 1e-6);
                if (l >= tv) {
                    float f = (l - tv) / tv;
                    col = float3(1.0, 1.0 - f, 0.0);
                } else {
                    float f = l / tv;
                    col = float3(f, 0.0, 1.0 - f);
                }
                break;
            }
            case 20: { // NightVision_4
                float h = frac(cos(dot(uv_u * float2(0.1, 1.0), float2(12.9898, 78.233))) * 43758.546875 + gen_time);
                float nh = 1.0 - (h * 0.5 + 0.5) * 0.5;
                float3 m;
                m.x = dot(col, float3(2.0, -2.0, -2.0)) + (-2.0);
                m.y = dot(col, float3(1.95, 0.04, -1.6)) + 0.1;
                m.z = dot(col, float3(2.0, -2.0, -2.0)) + (-2.0);
                col = lerp(col, m * nh, gp0);
                break;
            }
            case 21: { // NightVisionFX
                float2 d = uv_u - 0.5;
                float r2 = 2.0 * (d.x * d.x) * (d.y * d.y) + 0.83;
                float2 u_dist = lerp(uv_u, (d * 1.2) * r2 + 0.5, gp4);
                // 6.567：噪声时间种子取整是 `round_ni r0.x, cb0[2].x*8`，非 floor。
                float n = frac(sin(dot(u_dist * floor(gen_time * 8.0), float2(12.9898, 78.233))) * 43758.546875) * gp5;
                float3 s = SceneColAt(float2(u_dist.x, 1.0 - u_dist.y)) + n * 0.5;
                float rv = length(0.5 - uv_u);
                float v1 = smoothstep(0.0, 1.0, saturate((rv - (gp2 + 0.15)) * 2.857143));
                float v2 = smoothstep(0.0, 1.0, saturate((rv - (gp2 + 0.25)) * (-4.0)));
                s = s - v1 * gp3 + v2 * gp9 + gp6;
                float scan = (sin(uv_u.y * gp7 * 300.0 + gen_time * 10.0) * 0.1 - 0.2) * gp8 + 1.0;
                float3 tinted = float3(s.r * 0.55, s.g * (gp1 * 0.25 + 1.55), s.b * 0.55) * scan + float3(gp10, gp11, gp12);
                float3 nv = lerp(tinted, s, gp0);
                float bx = uv_u.x * 1.388889;
                float sm_den = (abs(gp14) > 1e-6) ? (-gp14) : -1e-6;
                float m1 = 1.0 - smoothstep(0.0, 1.0, saturate((length(float2(-bx - gp15 + 0.694, -uv_u.y + 0.5)) - gp13) / sm_den));
                float m2 = 1.0 - smoothstep(0.0, 1.0, saturate((length(float2(-bx + gp15 + 0.694, -uv_u.y + 0.5)) - gp13) / sm_den));
                col = nv * (1.0 - m1 * m2);
                break;
            }
            case 22: { // Alien_Vision
                float bt = gp2 * gen_time;
                float f0 = (sin(bt * 6.0) + 1.0) * 0.5 * (sin(bt * 16.0) * 0.5 + 1.0);
                float f3 = f0 * f0 * f0;
                float r = length(uv_u - 0.5);
                float off = r * f3;
                float3 s;
                s.r = SceneColAt(clamp(float2(uv_u.x + off * 0.05, 1.0 - uv_u.y), 0.0, 1.0)).r;
                s.g = col.g;
                s.b = SceneColAt(clamp(float2(uv_u.x - off * 0.05, 1.0 - uv_u.y), 0.0, 1.0)).b;
                s -= sin(uv_u.y * 800.0) * 0.04;
                float vig = 1.0 - r * 0.5;
                float l = (s.r * vig + s.g * vig + s.b * vig) * 0.333333;
                float tv = max(gp0, 1e-6);
                float3 c_top = float3(0.1, sin(gen_time * 4.0) * 0.241546 + 0.5, 0.0);
                float3 c_hi = lerp(float3(0.1, cos(gen_time * 2.0) * 0.241546 + 1.0, 0.1), c_top, (l - tv) / tv);
                float3 c_lo = lerp(float3(0.0, sin(gen_time) * 0.241546 + 0.5, 0.1), c_top, l / tv);
                col = (l >= tv) ? c_hi : c_lo;
                break;
            }
            case 23: { // TV_50
                float2 p = (uv_u - 0.5) * 2.2;
                float2 q;
                q.x = p.x * (1.0 + (abs(p.y) * 0.2) * (abs(p.y) * 0.2));
                q.y = p.y * (1.0 + (abs(q.x) * 0.25) * (abs(q.x) * 0.25));
                float2 u1 = saturate((q * 0.5 + 0.5) * 0.92 + 0.04);
                float w = cos(u1.y * 31.0 + gen_time * 0.33 + 0.3) * cos(u1.y * 21.0 + gen_time * 0.3) * cos(u1.y * 29.0 + gen_time * 0.7);
                float u_off = u1.x + w * 0.0017;
                float2 u_samp = lerp(uv_u, float2(u_off + 0.001, u1.y + 0.001), gp0);
                float3 c0 = SceneColAt(float2(u_samp.x, 1.0 - u_samp.y));
                float3 c1 = SceneColAt(float2(u1.x + (w * 0.0017 + 0.025) * 0.75 + 0.001, 1.0 - (u1.y + 0.001 - 0.015)));
                float3 sc = c0 + 0.05 + c1 * float3(0.08, 0.05, 0.08);
                sc = saturate(sc * 0.6 + sc * sc * 0.4);
                float vig = pow(max(u1.x * u1.y * 16.0 * (1.0 - u1.x) * (1.0 - u1.y), 1e-6), 0.3);
                sc *= vig * float3(3.66, 2.94, 2.66);
                float scan = pow(max(cos(u1.y * 0.3 * 1.5 + gen_time * 3.5) * 0.35 + 0.35, 1e-6), 1.7) * 0.7 + 0.4;
                sc *= scan;
                float lum = dot(sc, float3(0.222, 0.707, 0.071));
                // 6.567：扫描线/噪声单元是 `round_ni`（250 行像素化 + 亮度档位），三处均为 round。
                float rx = floor(u1.x * 250.0);
                float ry = floor(u1.y * 250.0);
                float h = frac(sin(dot(float2(rx, ry) * gen_time * 0.001, float2(12.9898, 78.233))) * 43758.546875) + 0.25;
                float bar = min(floor(cos(u1.y * 6.0 + gen_time * 2.6) + 1.95), 1.0);
                float flk = cos(gen_time * 110.0) * 0.01 + 1.0;
                float g = min(h, 1.1) * min(bar, 1.1);
                float3 tv50 = lum * (h * bar + flk);
                col = lerp(c0, tv50, gp0);
                break;
            }
            case 24: { // TV_Tiles
                float r = length(0.5 - uv_u);
                float m = 1.0 - smoothstep(0.0, 1.0, saturate((r - gp2) / (-max(gp3, 1e-6))));
                float3 acc = 0.0;
                float2 g = uv_u * 256.0 + gen_time;
                float step_s = max(gp0 * 2.0, 1e-4);
                for (int k = 0; k < 6; ++k) {
                    float2 ci = floor(g);
                    float2 cf = frac(g);
                    float s = sin(dot(ci, float2(7.0, 31.0)) + gen_time * 0.01);
                    float4 f4 = frac((s + float4(0.035, 0.01, 0.0, 0.7)) * 13.54517);
                    float w = smoothstep(0.0, 1.0, saturate((f4.w - 0.45) * 9.999998));
                    float e = sqrt(cf.x * cf.y * 16.0 * (1.0 - cf.x) * (1.0 - cf.y));
                    acc = (acc + f4.xyz * w * e) * 0.5;
                    g /= step_s;
                }
                float3 mulc = pow(max(acc * 2.5, 1e-6), float3(1.0, 1.0, 0.7)) * gp1;
                col = lerp(col, col * mulc, m * gp4);
                break;
            }
            case 25: { // TV_Vcr
                float2 p = uv_u - 0.5;
                float r2 = dot(p * p, p.yx * p.yx) + 0.833333;
                float2 uv2 = (p * 1.2) * r2 + 0.5;
                float2 p2 = (p * r2) * 1.2;
                float w1 = (sin(cos(gen_time * 4.0) * 4.0 + gen_time) >= 0.3) ? (sin(uv2.y * 10.0 + gen_time) * 0.02) : 0.0;
                float w2 = cos(gen_time * 80.0) + 1.0;
                float jit = (sin(cos(gen_time * 3.0) * 2.0 + gen_time) >= 0.9) ? 0.4 : 0.0;
                float ux = uv2.x + (w1 * w2) / (1.0 + 20.0 * (uv2.y - frac(gen_time * 0.25)) * w1);
                float vy = frac(uv2.y + jit * (sin(gen_time * 20.0) * sin(gen_time) + sin(gen_time * 200.0) * 0.1 * cos(gen_time) + 0.5));
                float3 c = SceneColAt(float2(ux, 1.0 - vy));
                float vig = (1.0 - p2.x * p2.x * (sin(cos(gen_time * 5.0) * 5.0 + gen_time) * 0.3 + 3.0)) *
                            (1.0 - p2.y * p2.y * (sin(cos(gen_time * 5.0) * 5.0 + gen_time) * 0.3 + 3.0));
                float st = frac(sin(sin(gen_time * 0.63) + gen_time) + uv2.y * 4.0 + gen_time * 0.5);
                float b0 = (st >= 0.5) ? 1.0 : 0.0;
                float b1 = (st >= 0.6) ? -1.0 : 0.0;
                float bw = (b0 + b1) * (1.0 - (st - 0.5) * (b0 + b1) * 9.999998);
                float s1 = SceneColAt(float2(uv2.x * 0.5 + 1.0 + gen_time * 8.0, 1.0 - (uv2.y + 3.0 + cos(gen_time) * gen_time * 16.0))).x;
                float s2 = SceneColAt(float2(uv2.x * 2.0 + gen_time * 8.0, 1.0 - (uv2.y * 2.0 + cos(gen_time) * gen_time * 16.0))).x;
                c = (c + bw * (s1 * s1) + (s2 * s2) * 0.5) * vig;
                float band = (frac(uv2.y * 30.0 + gen_time) + 12.0) * 0.076923;
                col = c * band;
                break;
            }
            case 26: { // TV_Video3D
                // 6.567：体素化网格是 `round_ni r0.xyz, uv*500`（TVVideo3D_1 L26），非 floor。
                float2 q = floor(uv_u * 500.0) * 0.002;
                float3 hit = float3(0.0, 0.0, 0.0);
                for (int k = 0; k < 64; ++k) {
                    float y = q.y - float(k) * 0.002;
                    float2 su = float2(q.x + 0.75, 2.0 * y + 0.375) * 0.4;
                    float h = SceneColAt(float2(su.x, 1.0 - su.y)).x * 0.2;
                    if (q.y < y + h) hit = float3(q.x + 0.75, 2.0 * y + 0.375, h);
                }
                float3 s = SceneColAt(float2(hit.x * 0.4, 1.0 - hit.y * 0.4));
                float hy1 = SceneColAt(float2(hit.x * 0.4, 1.0 - (hit.y + 0.004) * 0.4)).x * 0.2;
                float hy0 = SceneColAt(float2(hit.x * 0.4, 1.0 - (hit.y - 0.004) * 0.4)).x * 0.2;
                float hx1 = SceneColAt(float2((hit.x + 0.004) * 0.4, 1.0 - hit.y * 0.4)).x * 0.2;
                float hx0 = SceneColAt(float2((hit.x - 0.004) * 0.4, 1.0 - hit.y * 0.4)).x * 0.2;
                float3 n = normalize(float3(max(hx1 - hx0, 0.003) * 0.008, max(hy1 - hy0, 0.003) * 0.008, -0.000064));
                float ndotl = dot(n.xz, float2(0.707107, -0.707107));
                float3 lit = s * max(ndotl, 0.2) * (1.0 + pow(ndotl, 6.0));
                float2 dd = q * float2(0.8, 1.0) - float2(0.4, 0.0); // rough vignette
                float d2 = dot(float3(dd, hit.z), float3(dd, hit.z));
                col = lit * (1.0 - d2) + d2 * 0.8;
                break;
            }
            case 27: { // FX_Ascii
                float2 res_i = round(res);
                float2 pix = uv_u * res_i;
                float bs = max(gp1 * 8.0, 1e-4);
                float2 cell = floor(pix / bs) * bs / res_i;   // 6.568：`round_ni r1.xy, pix/(Size*8)`（bs 已含 8），非 floor
                float3 s = SceneColAt(float2(cell.x, 1.0 - cell.y));
                float lum = (s.r + s.b) / max(gp0, 1e-6);
                uint glyph = 65536u;
                if (lum > 0.8) glyph = 11512810u;
                else if (lum > 0.7) glyph = 13199452u;
                else if (lum > 0.6) glyph = 15252014u;
                else if (lum > 0.5) glyph = 23385164u;
                else if (lum > 0.4) glyph = 15255086u;
                else if (lum > 0.3) glyph = 332772u;
                else if (lum > 0.2) glyph = 65600u;
                float2 fp = frac(pix * 0.125) * 2.0 - 1.0;
                float2 gp = floor(fp * float2(4.0, -4.0) + 2.5);   // 6.568：`round_ni r0.xy`（字形格 index），非 floor
                float bit_on = 0.0;
                if (gp.x >= 0.0 && gp.x <= 4.0 && gp.y >= 0.0 && gp.y <= 4.0) {
                    uint sh = uint(gp.x + gp.y * 5.0);
                    if (((glyph >> sh) & 1u) == 1u) bit_on = 1.0;
                }
                col = lerp(s, s * bit_on, gp1);
                break;
            }
            case 28: { // FX_DarkMatter
                float2 q = (uv_u - float2(gp2, gp3)) / max(gp4, 1e-6);
                float acc = 1.0;
                for (int k = 0; k < 10; ++k) {
                    float fk = float(k);
                    float t = gen_time * gp0 + fk;
                    float2 c = float2(cos(t * 1.52) * sin(t), sin(t * 1.52) * cos(t * 1.1));
                    float d = length(q - c);
                    acc = (acc * (exp2(d * -3.770697) * sin(fk * 0.25) + 1.0)) * 0.85;
                }
                float z = acc * gp1 * 0.3;
                float w = z - gp1 * 0.06;
                float3 s = SceneColAt(float2(uv_u.x + w, 1.0 - (uv_u.y + w)));
                col = s - z * gp5;
                break;
            }
            case 29:   // FX_DigitalMatrix
            case 30: { // FX_DigitalMatrixDistortion
                float spd = (gk == 29) ? gp4 : gp2;
                float s1 = 24.0 / max(gp0 * 0.5, 1e-4);
                float2 g1 = uv_u * s1;
                float c1 = cos(ceil(g1.x) * 12.0) * 4000.0;   // 6.568：真值 `round_pi(ceil)` 取格 + `ge/frc|.|/movc` 向零取整的小数（负值留符号）
                float h1c = c1 - trunc(c1);
                float y1 = uv_u.y * s1 + ceil(gen_time * spd * h1c * 5.0);
                float h1 = frac(sin(dot(float2(ceil(g1.x), ceil(y1)), float2(12.0, 7.0))) * 4000.0);
                float2 f1 = frac(float2(g1.x, y1)) * 6.0 - float2(0.5, 0.5);
                float bit1 = (abs(frac(g1.x) * 6.0 - 2.0) <= 1.1 && int(ceil(f1.y)) == 1) ? 1.0 : 0.0;
                float d1 = (h1 > 0.3) ? bit1 : 0.0;
                float s2 = 24.0 / max(gp0, 1e-4);
                float2 g2 = uv_u * s2;
                float c2 = cos(ceil(g2.x) * 12.0) * 4000.0;
                float h2c = c2 - trunc(c2);
                float y2 = uv_u.y * s2 + ceil(gen_time * spd * h2c * 10.0);
                float h2 = frac(sin(dot(float2(ceil(g2.x), ceil(y2)), float2(12.0, 7.0))) * 4000.0);
                float bit2 = (abs(frac(g2.x) * 6.0 - 2.0) <= 1.1 && h2 > 0.4) ? 1.0 : 0.0;
                if (gk == 29) {
                    float a = d1 * 0.5 + bit2;
                    col = col + float3(gp1 * a, gp2 * a, gp3 * bit2);
                } else {
                    float off = (d1 + bit2) * gp1 * 0.007812;
                    col = SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y + off)));
                }
                break;
            }
            case 31: { // FX_Drunk
                float t = gen_time * gp1;
                float4 s1 = sin(t * float4(1.2, 1.8, 1.8, 1.2)) + 1.0;
                float4 pw = s1 * float4(-0.2, 0.2, 0.075, -0.075) + float4(1.25, 0.85, 0.95, 1.1);
                float2 sc = float2(sin(t * 2.0), cos(t * 2.0));
                float4 off = float4(0.0, sc.x, sc.y, 0.0) / max(res.x, 1.0);
                float4 u4 = uv_u.xyxy + off;
                u4 = (u4 >= -u4) ? frac(abs(u4)) : -frac(abs(u4));
                u4 = lerp(uv_u.xyxy, exp2(log2(max(u4, 1e-6)) * pw), gp4);
                float3 c_a = SceneColAt(clamp(float2(u4.x, 1.0 - u4.y), 0.0, 1.0));
                float off_a = u4.x * c_a.r * gp2 * gp5 * 0.5;
                float3 c_b = SceneColAt(clamp(float2(u4.z + off_a, 1.0 - (u4.w + off_a)), 0.0, 1.0));
                float off_tot = off_a + u4.z * c_a.r * c_b.g * gp2 * gp5 * 0.5;
                float2 ut = uv_u + gen_time;
                float4 wy = sin(ut.y * float4(4.0, 8.0, 40.0, 5.0));
                float2 wx = sin(ut.x * float2(10.0, 30.0));
                float dx = (wy.w * 0.05 + wx.x * 0.01 + wx.y * 0.004) * gp5 * gp3;
                float dy = (wy.x * 0.0266 + wy.y * 0.003 + wy.z * 0.0025) * gp5 * gp3;
                float2 u_c = float2(uv_u.x + dx, uv_u.y + dy);
                float3 c_c = SceneColAt(clamp(float2(u_c.x + off_tot, 1.0 - (u_c.y + off_tot)), 0.0, 1.0));
                float3 m = lerp(c_a, c_b, gp7 - 0.2 + s1.w * 0.2);
                m = lerp(m, c_c, 0.6);
                m.gb = lerp(m.gb - gp6, u_c, 0.4);
                col = lerp(c_c, m, gp5);
                break;
            }
            case 32: { // FX_Drunk2
                float x = sin(sin(gen_time) * 0.05);
                float3 acc = col;
                acc += SceneColAt(float2(uv_u.x - x, 1.0 - uv_u.y));
                acc += SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y - x)));
                acc += SceneColAt(float2(uv_u.x + x, 1.0 - uv_u.y));
                acc += SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y + x)));
                col = acc * 0.2;
                break;
            }
            case 33: { // FX_Hexagon
                float ix = floor(uv_u.x * 36.082848);   // 6.567：真值 `round_ni T_r0.zz`
                float rx = uv_u.x - ix * 0.027714;
                float ry = uv_u.y - frac(ix * 0.5) * 0.032;
                float iy = floor(ry * 31.25);           // 6.567：真值 `round_ni T_r0.z`
                float fy = ry - iy * 0.032;
                bool pick1 = (abs(0.5 - fy * 31.249998) * 0.018476) < rx;
                float hx = pick1 ? ix : (ix - 1.0);
                float hy = pick1 ? iy : (iy - frac((ix - 1.0) * 0.5) * 2.0 + ((fy > 0.016) ? 1.0 : 0.0));
                float u_h = hx * 0.027713;
                float v_h = hy * 0.032 + frac(hx * 0.5) * 0.032;
                col = SceneColAt(float2(u_h, 1.0 - v_h));
                break;
            }
            case 34: { // FX_Hexagon_Black
                float2 ppx = uv_u * res;
                float hs = res.x * gp0;
                float2 hsp = float2(hs * 0.009375, hs * 0.010825);
                float2 cell = floor(ppx / float2(hsp.y, hsp.x));   // 6.567：真值 `round_ni T_r2.xyz`，非 floor
                float2 hpos = cell * float2(hsp.y, hsp.x) + float2(hs * 0.010825, hs * 0.00625);
                float2 hd = hpos - ppx;
                float3 hc = SceneColAt(float2(hpos.x / res.x, 1.0 - hpos.y / res.y));
                float hdist = max(abs(hd.x), abs(hd.x) * 0.5 + abs(hd.y) * 0.866025);
                float b0 = hs * 0.00625 - 1.0;
                float t = saturate((hdist * 1.154701 - b0) / max(hs * 0.00625 - b0, 1e-6));
                col = hc * (1.0 - t * t * (3.0 - 2.0 * t));
                break;
            }
            case 35: { // FX_Hypno
                float bt = gen_time * gp0;
                float ang = bt + sin(bt);
                float ca = cos(ang), sa = sin(ang);
                float zm = sin(bt * 3.0) + 2.0;
                float2 p = uv_u * 2.0 - 1.0;
                p = p * p;
                float2 rp = float2(ca * p.x - sa * p.y, ca * p.y + sa * p.x) * zm;
                float3 q = float3(rp.x, rp.y, rp.x);
                float3 qi = floor(q * float3(6.666667, 6.666667, 1.666667));   // 6.567：真值 `round_ni T_r1.xyz`
                float3 rf = q - qi * float3(0.15, 0.15, 0.6);
                float4 s4 = saturate((rf.xxyy - float4(0.02, 0.06, 0.02, 0.06)) * float4(33.333332, 50.0, 33.333332, 50.0));
                float4 sm = s4 * s4 * (3.0 - 2.0 * s4);
                float m = sm.x * (1.0 - sm.y) + sm.z * (1.0 - sm.w);
                float cz = q.y - floor(q.y * 2.0) * 0.5;   // 6.567：真值 `round_ni r1.y, r0.y*2`
                float3 pat = abs(float3(rf.z, cz, 1.0) * m * float3(gp1, gp2, gp3));
                col = col + pat;
                break;
            }
            case 36: { // FX_InverChromiLum
                // 6.530 勘误（真值 inver_ps.asm L27-60 逐指令）：
                //   a = atan2(r, g)  ← asm 的 atan 多项式把 R 当 y、G 当 x（L46-L51 的 movc 象限修正
                //       等价于 atan2(col.r, col.g)）；此前写成 atan2(g, r)，角度本身就错了
                //   an = a*0.636620；G = a*0.127324（乘的是**未缩放角**，此前误用 an）
                //   出通道：asm L57-60  r0.y = 0.5cos+0.5 → o0.x；r0.x = 0.5sin+0.5 → o0.z
                //   （sincos dst0=sin/dst1=cos，见 FishEye tan(r*a)/tan(a) 反证）此前 R/B 颠倒
                float a = atan2(col.r, col.g);
                float l = (col.r + col.g + col.b) * 2.094393;
                float ca = cos(l) * 0.5 + 0.5;
                float sa = sin(l) * 0.5 + 0.5;
                float an = a * 0.636620;
                col = float3(ca * an * 2.0, a * 0.127324, sa * an * 2.0);
                break;
            }
            case 37: { // FX_Plasma
                float4 t4 = sin(gen_time * float4(0.11, 0.15, 0.11, 0.15)) * float4(20.0, 22.0, 20.0, 22.0) + float4(1000.0, 800.0, 1000.0, 800.0);
                float2 s_y = sin(uv_u.y * float2(0.5, 0.25));
                float2 s_x = sin(uv_u.x * float2(5.0, 3.0) + t4.w);
                float2 w2 = sin((s_y + s_x * 0.01) * t4.zw);
                float2 k2 = cos(t4.z * float2(0.01, 0.02));
                float4 r3 = t4.z * float4(0.005, 0.001, 0.001, 0.005) + uv_u.xyxy;
                float2 sc2 = float2(sin(r3.x), cos(r3.y)) * k2;
                float3 s_a = SceneColAt(float2(sc2.x * 5.0, 1.0 - sc2.y * 5.0));
                float3 s_b = SceneColAt(float2(sin(r3.z), 1.0 - cos(r3.w)));
                float4 r5_off = sin(-float4(t4.w * 0.05, t4.z * 0.035, t4.z * 0.1, t4.z * 0.1));
                float4 r4 = uv_u.xyxy + r5_off;
                float r1w = sin(r4.y * 5.0);
                float r1x_s = sin(t4.w * 0.1);
                float c_p = sin((uv_u.x + sin(-t4.w * 0.04)) * (t4.z * s_b.x * 0.09) * r1w + r1x_s);
                float p_g = abs(sin(t4.z * (uv_u.x - 0.5) * sin(uv_u.y + 0.5))) * s_b.x * 0.5;
                float p_b = w2.y * abs(c_p) * s_a.x * 0.5 + p_g;
                float r1z_s = sin(r4.w);
                float r1x2 = sin((s_b.x * (t4.z * 0.1)) * r4.x * r1w + r1x_s);
                float r0x = p_g + (w2.x * s_a.x) * r1x2 * 0.5;
                float r0y = sin((t4.z * r4.z) * r1z_s * 0.2);
                float g_add = (r0y * s_a.x) * 0.1 + r0x;
                float b_add = (abs(r0y) * s_a.x) * 0.1 + p_b;
                col = col + float3(0.0, g_add, b_add);
                break;
            }
            case 38: { // FX_Screens
                // 6.534 命名勘误（ctor_scan_main_6534.md §2）：IL 字段 `color`、SetColor 属性名 **"_color"**
                //   （下划线 + 小写，不是 "_Color"）；我方走 gc0，逻辑不变。
                float tl = max(gp0, 1.0);
                float2 cell = floor(uv_u * tl) / tl;   // 6.567：真值 `round_ni T_r0.zw, uv*tl`
                float fx = uv_u.x * tl - floor(uv_u.x * tl) - 0.5;
                float3 c_cell = SceneColAt(float2(cell.x, 1.0 - cell.y));
                float d = min(dot(float2(fx * fx - gp2, fx * fx - gp3), float2(fx * fx - gp2, fx * fx - gp3)) * 12.0, 1.0);
                float w = 1.0 - d * d;
                float pulse = clamp((1.0 - frac(c_cell.r + c_cell.g + c_cell.b + gen_time * gp1)) * 3.0 - 1.8, 0.1, 2.0);
                col = col + w * pulse * float4(gc0_r, gc0_g, gc0_b, gc0_a).rgb * 1.1;
                break;
            }
            case 39: { // FX_superDot
                float2 pix = uv_u * res;
                float2 cell = floor(pix * 0.125) * 8.0;
                float2 f = pix - cell;
                float3 s = SceneColAt(float2(cell.x / res.x, 1.0 - cell.y / res.y));
                float2 f8 = f * 0.125;
                float2 f2 = f * f8;
                float2 m = (f2 * 0.03125 + (f8 * f8) * (f2 * 0.03125) - (f8 * f2) * 0.0625) * 32.0 + 0.5;
                col = s * m.x * m.y;
                break;
            }
            case 40: { // FX_8bits
                float2 rx = float2(max(gp0, 1.0), max(gp1, 1.0));
                float2 q = (floor(uv_u * rx) + 0.5) / rx;
                float br = (abs(gp2) < 1e-9) ? 0.001 : gp2;
                float3 c = SceneColAt(float2(q.x, 1.0 - q.y)) + br;
                float3 c3 = c * c * c;
                const float3 pal_c[16] = {
                    float3(0.0, 0.0, 0.0),
                    float3(0.62890625, 0.30078125, 0.26171875),
                    float3(0.414062, 0.753906, 0.781250),
                    float3(0.632812, 0.339844, 0.644531),
                    float3(0.359375, 0.675781, 0.371094),
                    float3(0.308594, 0.265625, 0.609375),
                    float3(0.792969, 0.835938, 0.535156),
                    float3(0.636719, 0.406250, 0.226562),
                    float3(0.429688, 0.324219, 0.042969),
                    float3(0.796875, 0.496094, 0.460938),
                    float3(0.386719, 0.386719, 0.386719),
                    float3(0.542969, 0.542969, 0.542969),
                    float3(0.605469, 0.886719, 0.613281),
                    float3(0.539062, 0.496094, 0.800781),
                    float3(0.683594, 0.683594, 0.683594),
                    float3(1.0, 1.0, 1.0)
                };
                float best1 = min(dot(c3, c3), 1000.0);
                float best2 = 1000.0;
                float3 col1 = pal_c[0], col2 = pal_c[0];
                [unroll] for (int pi = 1; pi < 16; ++pi) {
                    float3 p3 = pal_c[pi] * pal_c[pi] * pal_c[pi];
                    float d = dot(c3 - p3, c3 - p3);
                    if (d < best1) { best2 = best1; col2 = col1; best1 = d; col1 = pal_c[pi]; }
                }
                float n = frac(sin(dot(q, float2(8.5, 0.05))) * 10000.0 * (abs(sin(dot(float2(q.y, q.x), float2(6.5, 0.5)))) + 0.1));
                float thr = best2 / max(best1 + best2, 1e-6) + n * 0.75;
                float chk = (q.x + q.y) - floor((q.x + q.y) * 0.5) * 2.0;
                col = (thr < chk) ? col2 : col1;
                break;
            }
            case 41:   // Drawing_CellShading
            case 42: { // Drawing_CellShading2
                float3 sum_c = 0.0, m_bot = 0.0, m_top = 0.0, m_left = 0.0, m_right = 0.0;
                for (int iy = -2; iy <= 2; ++iy) {
                    for (int ix = -2; ix <= 2; ++ix) {
                        float2 su = uv_u + float2(ix, iy) / res;
                        float3 s = SceneColAt(float2(su.x, 1.0 - su.y));
                        if (abs(ix) <= 1 && abs(iy) <= 1) sum_c += s;
                        if (abs(ix) <= 1 && iy <= 0) m_bot += s;
                        if (abs(ix) <= 1 && iy >= 0) m_top += s;
                        if (ix <= 0 && abs(iy) <= 1) m_left += s;
                        if (ix >= 0 && abs(iy) <= 1) m_right += s;
                    }
                }
                float3 ed = (abs(m_top * (1.0 / 9.0) - m_bot * (1.0 / 9.0)) + abs(m_right * (1.0 / 9.0) - m_left * (1.0 / 9.0))) * 0.5;
                float edge_v = length(ed);
                float3 quant = floor(sum_c * 0.777778) / max(gp1, 1e-6);
                if (gk == 42) {
                    float3 blur_c = 0.0;
                    for (int by = -2; by <= 2; ++by) {
                        for (int bx = -2; bx <= 2; ++bx) {
                            float2 bu = uv_u + float2(bx, by) * (2.0 * gp2) / res;
                            blur_c += 0.16 * SceneColAt(float2(bu.x, 1.0 - bu.y));
                        }
                    }
                    quant = lerp(quant, blur_c * 0.5, gp2);
                }
                col = (edge_v > gp0 + 0.05) ? float3(0.0, 0.0, 0.0) : quant;
                break;
            }
            case 43: { // Drawing_Crosshatch
                const float3 luma_w = float3(0.2126, 0.7152, 0.0722);
                float l_tl = dot(SceneColAt(float2(uv_u.x - inv_w, 1.0 - (uv_u.y - inv_h))), luma_w);
                float l_ml = dot(SceneColAt(float2(uv_u.x - inv_w, 1.0 - uv_u.y)), luma_w);
                float l_bl = dot(SceneColAt(float2(uv_u.x - inv_w, 1.0 - (uv_u.y + inv_h))), luma_w);
                float l_tm = dot(SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y - inv_h))), luma_w);
                float l_bm = dot(SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y + inv_h))), luma_w);
                float l_tr = dot(SceneColAt(float2(uv_u.x + inv_w, 1.0 - (uv_u.y - inv_h))), luma_w);
                float l_mr = dot(SceneColAt(float2(uv_u.x + inv_w, 1.0 - uv_u.y)), luma_w);
                float l_br = dot(SceneColAt(float2(uv_u.x + inv_w, 1.0 - (uv_u.y + inv_h))), luma_w);
                float gx = -l_tl - 2.0 * l_ml - l_bl + l_tr + 2.0 * l_mr + l_br;
                float gy = -l_tl - 2.0 * l_tm - l_tr + l_bl + 2.0 * l_bm + l_br;
                float edge = 1.0 - (gx * gx + gy * gy);
                float cmin = min(col.r, min(col.g, col.b));
                float cmax = max(col.r, max(col.g, col.b));
                float3 sat_c = ((cmax - cmin) > 0.1) ? (col / max(cmax, 1e-6)) : float3(1.0, 1.0, 1.0);
                float lum = dot(col, luma_w);
                // 6.566：四档条纹的相位余数是 `v - round(v*0.1)*10`，不是 `v - floor(v*0.1)*10`。
                //   真值 asm（Drawing_Crosshatch_1 L63-66 / 79-83 / 90-93 / 96-99）四处都是
                //   `mul r,0.1` → `round_ni r,r` → `mad r,-r,l(10),v`，余数落在 [-5,5]；
                //   用 floor 余数落在 [0,10)。Width(gp0) 默认 2 时，前者覆盖 ~70% 面积、后者只 ~20% ——
                //   交叉线密度差 3.5 倍，是肉眼级差异（此前一直没对过这支的真值）。
                float2 px = uv_u * res;
                float px_sum = px.x + px.y;
                float px_dif = px.x - px.y;
                float3 outc = float3(1.0, 1.0, 1.0);
                if (lum < 0.8 && (px_sum - floor(px_sum * 0.1) * 10.0) <= gp0) outc = sat_c * 0.8;
                if (lum < 0.6 && (px_dif - floor(px_dif * 0.1) * 10.0) <= gp0) outc = sat_c * 0.6;
                if (lum < 0.3 && ((px_sum - 5.0) - floor((px_sum - 5.0) * 0.1) * 10.0) <= gp0) outc = sat_c * 0.3;
                if (lum < 0.15 && ((px_dif - 5.0) - floor((px_dif - 5.0) * 0.1) * 10.0) <= gp0) outc = float3(0.0, 0.0, 0.0);
                col = outc * edge;
                break;
            }
            case 44: { // Drawing_Curve
                float lum = dot(col.rbg, float3(0.3, 0.3, 0.4));
                float sz = max(gp0, 1e-6);
                float p0 = sz * 0.001953125;
                float s_v = sin(-10.0 * uv_u.y);
                float s_u = sin(10.0 * uv_u.x);
                float s_d = sin((uv_u.x * (-0.7071) - uv_u.y * 0.7071) * 10.0);
                float diag = dot(uv_u, float2(0.7071, -0.7071));
                float w0 = diag + sz * 0.0001953125 - s_d * 0.03;
                float m0 = fmod(w0, p0);
                float res_v = 1.0;
                if (lum < 0.75 && m0 < sz * 0.000390625) res_v = min(abs((sz * 0.000390625 - m0) / (sz * 0.000390625) - 0.5) * (1.0 / 3.0) + (5.0 / 6.0), 1.0);
                float w1 = uv_u.x + sz * 0.000390625 - s_v * 0.03;
                float m1 = fmod(w1, p0);
                if (lum < 0.63 && m1 < sz * 0.00078125) res_v = min(res_v, abs((sz * 0.00078125 - m1) / (sz * 0.00078125) - 0.5) * (5.0 / 3.0) + (1.0 / 6.0));
                float w2 = uv_u.x + sz * 0.0005859375 - s_v * 0.03;
                float m2 = fmod(w2, p0);
                if (lum < 0.51 && m2 < sz * 0.001171875) res_v = min(res_v, abs((sz * 0.001171875 - m2) / (sz * 0.001171875) - 0.5) * 2.0);
                float w3 = uv_u.y + sz * 0.00078125 - s_u * 0.03;
                float m3 = fmod(w3, p0);
                if (lum < 0.39 && m3 < sz * 0.0015625) res_v = min(res_v, abs((sz * 0.0015625 - m3) / (sz * 0.0015625) - 0.5) * 2.5 - 0.25);
                float w4 = uv_u.y + sz * 0.0009765625 - s_u * 0.03;
                float m4 = fmod(w4, p0);
                if (lum < 0.27 && m4 < sz * 0.001953125) res_v = min(res_v, abs((sz * 0.001953125 - m4) / (sz * 0.001953125) - 0.5) * (10.0 / 3.0) - (2.0 / 3.0));
                // 6.531 补档（dcv_01.asm L105-114）：第 6 档 lum<0.15，off=0.001171875、div=0.00234375、k=5.0、b=−1.5
                float w5 = uv_u.x + sz * 0.001171875 - s_v * 0.03;
                float m5 = fmod(w5, p0);
                if (lum < 0.15 && m5 < sz * 0.00234375) res_v = min(res_v, abs((sz * 0.00234375 - m5) / (sz * 0.00234375) - 0.5) * 5.0 - 1.5);
                col = float3(res_v, res_v, res_v);
                break;
            }
            case 45: { // Drawing_EnhancedComics
                float lum = (col.r + col.g + col.b) * 0.333333;
                float t = smoothstep(gp0 + gp5, gp0 + gp6 + 0.1, lum);
                float3 v = (col * 8.88 - float3(1.0, gp4, gp4)) * 8.39 + float3(1.0, gp4, gp4);
                // 6.534 命名确认（ctor_scan_main_6534.md §2）：IL 字段 `Color`、SetColor 属性名 **"Color"**
                //   （无前导下划线）；我方走 gc0，与 IL 一致。
                col = (v.r > gp1 && v.g < gp2 && v.b < gp3) ? float3(gc0_r, gc0_g, gc0_b) : float3(t, t, t);
                break;
            }
            case 46:   // Drawing_Manga
            case 51:   // Drawing_Manga2
            case 53:   // Drawing_Manga4
            case 54: { // Drawing_Manga5
                const float4 w4 = float4(0.30, 0.59, 0.11, 0.25);
                const float e_off = 0.003906;
                float l_tm = dot(float4(SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y + e_off))), 1.0), w4);
                float l_tr = dot(float4(SceneColAt(float2(uv_u.x + e_off, 1.0 - (uv_u.y + e_off))), 1.0), w4);
                float l_ml = dot(float4(SceneColAt(float2(uv_u.x - e_off, 1.0 - uv_u.y)), 1.0), w4);
                float l_tl = dot(float4(SceneColAt(float2(uv_u.x - e_off, 1.0 - (uv_u.y + e_off))), 1.0), w4);
                float l_bl = dot(float4(SceneColAt(float2(uv_u.x - e_off, 1.0 - (uv_u.y - e_off))), 1.0), w4);
                float l_br = dot(float4(SceneColAt(float2(uv_u.x + e_off, 1.0 - (uv_u.y - e_off))), 1.0), w4);
                float gy = 2.0 * l_tm + l_tr + l_tl - l_bl - 2.0 * l_bl - l_br;
                float gx = l_tr + l_br + 2.0 * l_ml - l_tl - 2.0 * l_ml - l_bl;
                float edge = ((gx * gx + gy * gy) > 0.04) ? -1.0 : 0.0;
                float k = (2136.28125 / max(gp0, 1e-4)) * 1.666667;
                float u_p = uv_u.x * 0.707106 + uv_u.y * 0.707106;
                float v_p = uv_u.x * 0.707106 - uv_u.y * 0.707106;
                float d = cos(k * u_p) * ((gk == 54) ? 0.35 : 0.25) + cos(k * v_p) * 0.25 + 0.5;
                if (gk == 46) {
                    float t = smoothstep(0.0, 1.0, saturate((col.r - (gp0 * 0.125 - 0.2)) * 3.333333));
                    float b = (t > 0.3) ? (t + d) : t;
                    col = float3(b + edge * d, b + edge * d, b + edge * d);
                } else if (gk == 51) {
                    float t = smoothstep(0.0, 1.0, saturate((gp0 * 0.125 - 0.2) * (-3.333333)));
                    float3 b = col + t;
                    if (b.x > 0.3) b += d;
                    col = b + edge * d;
                } else if (gk == 53) {
                    float t = smoothstep(0.0, 1.0, saturate((gp0 * 0.125 - 0.2) * (-3.333333)));
                    float3 b = float3(col.r, col.g, col.g) + t;
                    if (b.x > 0.3) b = (col * 2.0 - d) + float3(b.x, b.z, b.z);
                    col = b + 2.0 * edge * d;
                } else {
                    float a0 = gp0 * 0.0625 - 0.2;
                    float a1 = gp0 * 0.125 + 0.1;
                    float t = smoothstep(0.0, 1.0, saturate(-a0 / max(a1 - a0, 1e-6)));
                    float3 b = col + t;
                    if (b.x > 0.4) b = (col * 2.0 - d) + b;
                    col = b + 2.0 * edge * d;
                }
                break;
            }
            case 47: { // Drawing_Manga_Color
                const float4 w4 = float4(0.1125, 0.22125, 0.04125, 0.25);
                float eo = gp0 * 0.001953125;
                float l1 = dot(float4(SceneColAt(float2(uv_u.x + eo, 1.0 - (uv_u.y - eo))), 1.0), w4);
                float l2 = dot(float4(SceneColAt(float2(uv_u.x - eo, 1.0 - (uv_u.y - eo))), 1.0), w4);
                float d_e = l1 * 4.0 - l2 * 4.0;
                float edge = (d_e * d_e > 0.04) ? -1.0 : 0.0;
                float k = (2136.28125 / max(gp0, 1e-4)) * 0.625;
                float u_p = uv_u.x * 0.707106 + uv_u.y * 0.707106;
                float v_p = uv_u.x * 0.707106 - uv_u.y * 0.707106;
                float d = cos(k * u_p) * 0.25 + 0.5 + cos(k * v_p) * 0.25;
                float4 r0 = (edge * d + 2.0 * float4(col.rgb, col.r)) * float4(0.5, 0.5, 0.5, 1.4);
                float q = floor(r0.w) * 0.357143;
                float s_sub = sin((uv_u.x * 480.0 - uv_u.y * 480.0) * q * 3.15);
                float s_add = sin((uv_u.x * 480.0 + uv_u.y * 480.0) * q * 3.15);
                float h = (r0.x < r0.y) ? s_sub : s_add;
                col = r0.xyz - h * 0.125;
                break;
            }
            case 48:   // Drawing_Manga_Flash
            case 49:   // Drawing_Manga_Flash_Color
            case 50: { // Drawing_Manga_FlashWhite
                float2 p = uv_u - float2(gp2, gp3);
                float a = atan2(p.y, p.x);
                float r = length(p);
                // 6.567：射线角度档位与时间档位都是 `round_ni`（MangaFlashWhite_1 L52-56），非 floor。
                float ang_n = floor((a + gp0 * 3.141593) / max(gp0 * 6.283185, 1e-5) * 700.0);
                float spd = max(gp1, 1.0);
                float tf = max(floor(spd * gen_time) / spd, 0.1);
                float h = frac(sin(dot(float2(ang_n * tf * 0.001429, ang_n * tf * 0.001429), float2(12.9898, 78.233002))) * 43758.546875) * 0.7 + 0.3;
                float ray = (h < tf) ? abs(r * 1.414214 - h) : 0.0;
                if (gk == 48) col = col - gp4 * ray;
                else if (gk == 49) col = lerp(col, float3(gc0_r, gc0_g, gc0_b), ray * gp4);
                else col = col + gp4 * ray;
                break;
            }
            case 52: { // Drawing_Manga3
                float k = (2136.28125 / max(gp0, 1e-4)) * 1.666667;
                float u_p = uv_u.x * 0.707106 + uv_u.y * 0.707106;
                float v_p = uv_u.x * 0.707106 - uv_u.y * 0.707106;
                float d = cos(k * v_p) * 0.25 + (cos(k * u_p) * 0.25 + 0.5);
                float t = smoothstep(0.0, 1.0, saturate((gp0 * 0.125 - 0.2) * (-3.333333)));
                float3 b = float3(col.r, col.g, col.g) + t;
                col = (b.x > 0.3) ? ((col - d * 0.5) + float3(b.x, b.z, b.z)) : b;
                break;
            }
            case 55: { // Drawing_NewCellShading
                float r_tl = SceneColAt(float2(uv_u.x - inv_w, 1.0 - (uv_u.y - inv_h))).r;
                float r_ml = SceneColAt(float2(uv_u.x - inv_w, 1.0 - uv_u.y)).r;
                float r_bl = SceneColAt(float2(uv_u.x - inv_w, 1.0 - (uv_u.y + inv_h))).r;
                float r_tm = SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y - inv_h))).r;
                float r_bm = SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y + inv_h))).r;
                float r_tr = SceneColAt(float2(uv_u.x + inv_w, 1.0 - (uv_u.y - inv_h))).r;
                float r_mr = SceneColAt(float2(uv_u.x + inv_w, 1.0 - uv_u.y)).r;
                float r_br = SceneColAt(float2(uv_u.x + inv_w, 1.0 - (uv_u.y + inv_h))).r;
                float gx = -r_tl - 2.0 * r_ml - r_bl + r_tr + 2.0 * r_mr + r_br;
                float gy = -r_tl - 2.0 * r_tm - r_tr + r_bl + 2.0 * r_bm + r_br;
                if (length(float2(gx, gy)) > gp0) col = float3(0.0, 0.0, 0.0);
                break;
            }
            case 56: { // AAA_WaterDrop (gGenTex[0])
                // 6.755：精确三点差分（CameraFilterPackLegacy_AAA_WaterDrop / CameraFilterPack_AAA_WaterDrop）+ Y 坐标通式修正。
                // SRC: CameraFilterPackLegacy_AAA_WaterDrop / CameraFilterPack_AAA_WaterDrop PS asm（高级 _MainTex_ST 实测 (1,1,0,0)）
                float y_u56 = 1.0 - i.uv.y;
                float tx56 = gen_time * gp3;
                float d56 = max(gp0, 1e-4);
                if (gp7 > 0.5) {
                    // Legacy：gp0=Distortion, gp1=SizeX, gp2=SizeY, gp3=Speed
                    float sx = i.uv.x * gp1, sy = y_u56 * gp2;
                    float2 nA = gGenTex[0].Sample(gNoiseSamp, float2(sx * 1.30, 1.0 - (sy * 1.40 + tx56 * 0.125))).xy / d56;
                    float2 nB = gGenTex[0].Sample(gNoiseSamp, float2(sx * 1.15 - 0.10, 1.0 - (sy * 1.10 + tx56 * 0.225))).xy / d56;
                    float2 nC = gGenTex[0].Sample(gNoiseSamp, float2(sx - 0.20, 1.0 - (sy + tx56 * 0.025))).xy / d56;
                    float2 out_uv = float2(i.uv.x, y_u56) - ((nA - nB) - nC) * 0.333333;
                    col = SceneColAt(float2(out_uv.x, 1.0 - out_uv.y));
                    break;
                }
                float sx = i.uv.x * gp1, sy = y_u56 * gp2;
                float2 n1 = gGenTex[0].Sample(gNoiseSamp, float2(sx * 1.15 - 0.10, 1.0 - (sy * 1.10 + tx56 * 0.225))).xy / d56;
                float2 n2 = gGenTex[0].Sample(gNoiseSamp, float2(sx * 1.30, 1.0 - (sy * 1.40 + tx56 * 0.125))).xy / d56;
                float2 n3 = gGenTex[0].Sample(gNoiseSamp, float2(sx - 0.20, 1.0 - (sy + tx56 * 0.025))).xy / d56;
                float2 out_uv2 = float2(i.uv.x, y_u56) - ((n2 - n1) - n3) * 0.333333;
                col = SceneColAt(float2(out_uv2.x, 1.0 - out_uv2.y));
                break;
            }
            case 57: // Drawing_BluePrint (gGenTex[1])
            case 58: // Drawing_Paper (gGenTex[2])
            case 59: // Drawing_Paper2 (gGenTex[3])
            case 60: { // Drawing_Paper3 (gGenTex[4])
                float a = gp3 * gen_time * 10.0;
                float sa, ca;
                sincos(a, sa, ca);
                // 6.756：原版 CameraFilterPack_Drawing_Paper asm `mul r0.y, cos, 0.02; mul r0.x, sin, 0.02; round_ni`（round_ni 对应 round，非 floor）：
                // r0.x=round(sin*0.02)、r0.y=round(cos*0.02)，随后第 37-38 行 r2.x 乘 r0.y(cos 项)、r2.y 乘 r0.x(sin 项)。
                float2 jit_rc = round(float2(sa, ca) * 0.02);
                // 6.756：纸贴图用原版离线 11 级 mip 链（保留 Unity bottom-up 行序，采样 UV 的 v 向上），故纸贴图 UV 直接取向上坐标 uv_u；
                // pap1 采 uv_u，pap2 采 uv_u + off 并由硬件屏幕导数自动选 mip（详见台账 6.756）。
                float4 pap1 = SamplePaperTex(gk, uv_u);
                float2 off = float2(jit_rc.y * 0.083333 + pap1.z * 0.02, jit_rc.x * 0.083333 + pap1.z * 0.02);
                // 差分点 UV（向上坐标系下 uv_u ± (gp0,0) 或 uv_u ± (0,gp0)，均加 off*0.007812）映射到屏幕 i.uv（y 向下）：
                float2 p_off = float2(off.x * 0.007812, -off.y * 0.007812);
                float corr = gp1 * 25.0;
                float3 s0 = SceneColAt(float2(i.uv.x + p_off.x + gp0, i.uv.y + p_off.y));
                float3 s1 = SceneColAt(float2(i.uv.x + p_off.x, i.uv.y + p_off.y - gp0));
                float3 s2 = SceneColAt(float2(i.uv.x + p_off.x - gp0, i.uv.y + p_off.y));
                float3 s3 = SceneColAt(float2(i.uv.x + p_off.x, i.uv.y + p_off.y + gp0));
                float3 d0 = max(1.0 - abs(col - s0), 0.0);
                float3 d1 = max(1.0 - abs(col - s1), 0.0);
                float3 d2 = max(1.0 - abs(col - s2), 0.0);
                float3 d3 = max(1.0 - abs(col - s3), 0.0);
                float w0 = 4.0 * exp(log(max(d0.x * d0.y * d0.z, 1e-12)) * corr);
                float w1 = 4.0 * exp(log(max(d1.x * d1.y * d1.z, 1e-12)) * corr);
                float w2 = 4.0 * exp(log(max(d2.x * d2.y * d2.z, 1e-12)) * corr);
                float w3 = 4.0 * exp(log(max(d3.x * d3.y * d3.z, 1e-12)) * corr);
                float edge = 1.0 - min(w0 * w1 * w2 * w3, 1.0);
                float pap2z = SamplePaperTex(gk, float2(uv_u.x + off.x, uv_u.y + off.y)).z;
                // 6.755 更正：逐行核对原 asm `mad r0.x, r0.y, -r0.x, r0.x`（r0.y=corner, r0.x=K'）结果即 K'*(1-corner)，原混合式正确，予以恢复。
                float corner = (1.0 - pap1.y) * gp4;
                float mask = edge * pap2z * gp2 * 1.5;
                mask = (mask - mask * corner) * gp2;
                float3 bg;
                float3 gc0_c = float3(gc0_r, gc0_g, gc0_b);
                float3 gc1_c = float3(gc1_r, gc1_g, gc1_b);
                if (gk == 57) {
                    bg = lerp(pap1.x * float3(0.175, 0.402, 0.687) + 0.1, gc1_c, gp5);
                } else if (gk == 60) {
                    bg = lerp(pap1.x * float3(0.834, 0.5952, 0.375), gc1_c, gp5);
                } else {
                    bg = lerp(pap1.xxx, gc1_c, gp5);
                }
                float3 res = lerp(bg, gc0_c, mask);

                if (gk == 59) res -= (1.0 - pap1.y) * 0.5;
                if (gk == 60) res -= corner * 0.1;
                col = lerp(col, res, gp6);
                break;
            }
            case 61: // EyesVision_1 (gGenTex[5])
            case 62: { // EyesVision_2 (gGenTex[6])
                float q = trunc(gen_time * gp2);
                float rx = frac(sin(dot(float2(q * 2.0, q * 2.0), float2(12.9898, 78.233))) * 43758.546875);
                float ry = frac(sin(dot(float2(q * 2.0 + 23.0, q * 2.0 + 23.0), float2(12.9898, 78.233))) * 43758.546875);
                float2 euv = (uv_u + float2(rx, ry) * float2(-0.024, 0.016)) * 0.8 + float2(0.075, 0.05);
                float2 w = (1.0 - uv_u) * gp0 + gp1 * gen_time;
                float wx = sin(w.x) * 0.5 + 1.0;
                float wy = cos(w.y) * 0.5 + 1.0;
                euv += float2(sin(wy) + wx, wy + cos(wx)) * 0.02;
                float2 euv_d = float2(euv.x, 1.0 - euv.y);
                float4 eye = (gk == 61) ? gGenTex[5].Sample(gNoiseSamp, euv_d) : gGenTex[6].Sample(gNoiseSamp, euv_d);
                float sh = sin(gen_time * 0.5);
                float th = (2.0 * q) * (1.0 - sh * sh);
                if (gk == 61) {
                    float2 suv = uv_u + eye.xy * 0.125;
                    float3 sc = SceneColAt(float2(suv.x, 1.0 - suv.y));
                    float3 res = eye.rgb + sc + float3(0.08, 0.08, -0.03);
                    float s1 = saturate((1.41421356 * abs(0.5 - suv.y) - th) * -1.666667);
                    float b1 = (1.0 - (3.0 - 2.0 * s1) * s1 * s1) * gp3;
                    col = res * (1.0 - b1);
                } else {
                    float r_eye = length(0.6 - euv * 1.2) - 0.4;
                    float2 suv = uv_u + eye.xy * 0.0625;
                    float3 sc = SceneColAt(float2(suv.x, 1.0 - suv.y));
                    float s1 = saturate((1.41421356 * abs(0.5 - suv.y) - th) * -1.666667);
                    float s2 = saturate(r_eye * 5.0);
                    float b1 = 1.0 - (3.0 - 2.0 * s1) * s1 * s1;
                    float b2 = (3.0 - 2.0 * s2) * s2 * s2 + b1;
                    col = sc * (1.0 - b2 * gp3) - b2 + eye.rgb;
                }
                break;
            }
            case 63: // OldFilm_Cutting1 (gGenTex[7])
            case 64: { // OldFilm_Cutting2 (gGenTex[8])
                float q = trunc(gen_time * 15.0);
                float rx = frac(sin(dot(float2(q, q), float2(12.9898, 78.233))) * 43758.546875);
                float ry = frac(sin(dot(float2(q + 23.0, q + 23.0), float2(12.9898, 78.233))) * 43758.546875);
                float3 sc = SceneColAt(i.uv + float2(rx, ry) * float2(-0.008, 0.004));
                float vig = pow(max(i.uv.x * (1.0 - i.uv.x) * i.uv.y * (1.0 - i.uv.y) * 16.0, 1e-12), 0.4) + (1.0 - gp1);
                if (gk == 63) {
                    float3 neg = sc / max(vig, 1e-4) - sc * vig;
                    float3 c = sc * vig + gp2 * neg;
                    float lum = dot(float3(0.2126, 0.7152, 0.0722), c) * gp0;
                    float3 film = gGenTex[7].Sample(gNoiseSamp, float2(gen_time * gp3 + uv_u.x, 1.0 - (ry * 0.01 + uv_u.y))).rgb * 4.0;
                    col = lum / max(film, 1e-4);
                } else {
                    float3 c = (sc + gp2 * (1.0 - 2.0 * sc)) * vig;
                    float lum = dot(float3(0.2126, 0.7152, 0.0722), c);
                    float3 film = gGenTex[8].Sample(gNoiseSamp, float2(gen_time * gp3 + uv_u.x, 1.0 - (ry * 0.01 + uv_u.y))).rgb;
                    col = film * 2.0 + lum - (2.0 - gp0);
                }
                break;
            }
            case 65: { // TV_BrokenGlass (gGenTex[9])
                float3 b0 = gGenTex[9].Sample(gNoiseSamp, i.uv * 0.5).rgb;
                float3 b1 = gGenTex[9].Sample(gNoiseSamp, i.uv * 0.5 + float2(0.5, 0.0)).rgb;
                float3 b2 = gGenTex[9].Sample(gNoiseSamp, i.uv * 0.5 + float2(0.5, 0.5)).rgb;
                float3 b3 = gGenTex[9].Sample(gNoiseSamp, i.uv * 0.5 + float2(0.0, 0.5)).rgb;
                float3 g = b1 * gp1 + b0 * gp2 + b2 * gp3 + b3 * gp4;
                col = g * gp0 + SceneColAt(float2(i.uv.x + g.x * 0.001953, i.uv.y - g.x * 0.001953));
                break;
            }
            case 66: { // TV_BrokenGlass2 (gGenTex[10])
                // tv_brokenglass2_01.asm: r1.z = 1 - r1.y (Unity bottom-up Y), t0 top-down => sample at (u, 1 - v)
                float2 bg_uv = float2(uv_u.x * 0.5, uv_u.y * 0.5);
                float4 s00 = gGenTex[10].Sample(gNoiseSamp, float2(bg_uv.x,       1.0 - (bg_uv.y)));
                float4 s10 = gGenTex[10].Sample(gNoiseSamp, float2(bg_uv.x + 0.5, 1.0 - (bg_uv.y)));
                float4 s11 = gGenTex[10].Sample(gNoiseSamp, float2(bg_uv.x + 0.5, 1.0 - (bg_uv.y + 0.5)));
                float4 s01 = gGenTex[10].Sample(gNoiseSamp, float2(bg_uv.x,       1.0 - (bg_uv.y + 0.5)));
                float4 s02 = gGenTex[10].Sample(gNoiseSamp, float2(bg_uv.x,       1.0 - (bg_uv.y + 1.0)));
                float4 s12 = gGenTex[10].Sample(gNoiseSamp, float2(bg_uv.x + 0.5, 1.0 - (bg_uv.y + 1.0)));
                float4 s03 = gGenTex[10].Sample(gNoiseSamp, float2(bg_uv.x,       1.0 - (bg_uv.y + 1.5)));
                float4 s13 = gGenTex[10].Sample(gNoiseSamp, float2(bg_uv.x + 0.5, 1.0 - (bg_uv.y + 1.5)));
                float acc = s00.x * gp0 + s10.x * gp1 + s11.x * gp2 + s01.x * gp3
                          + s01.y * gp4 + s11.y * gp5 + s12.y * gp6 + s02.y * gp7
                          + s02.z * gp8 + s12.z * gp9 + s13.z * gp10 + s03.z * gp11;
                col = SceneColAt(float2(i.uv.x + acc * 0.25, i.uv.y + acc * 0.25)) + acc;
                break;
            }
            case 67: { // TV_Horror (gGenTex[11])
                float w = col.r + (col.g * (col.r + col.g + col.b) * 0.333333) / max(col.b, 1e-4);
                float z = floor(sin(gen_time) * 12.0) * 0.0625;   // 6.567：真值 `round_ni`，非 floor
                float4 fx1 = gGenTex[11].Sample(gNoiseSamp, float2(uv_u.x, 1.0 - uv_u.y));
                float2 uv_fx2 = float2(uv_u.x, z) + gp1 * (col.rg - 0.5);
                float4 fx2 = gGenTex[11].Sample(gNoiseSamp, float2(uv_fx2.x, 1.0 - uv_fx2.y));
                float4 res = fx1 * (w * fx2);
                col = lerp(col, res.rgb, gp0);
                break;
            }
            // ---- 6.531：g8 缺失项 4 支（走 gen 通道；真值出处见 temp\audit\impl_spec_twist_flip_water.md）----
            case 68: { // Distortion_Twist（distortion_twist_01.asm:27-47）
                //   C=(CenterX,CenterY)（up 空间）；q=uv−C；d=|q|₂；h=Size/2；
                //   t=(h−d)/h（仅 d<h 带内）；θ=sin(_Distortion)·t²·16；q'=R(θ)·q
                float2 cu = float2(gp1, gp2);
                float2 qu = uv_u - cu;
                float d = length(qu);
                float h = max(gp3 * 0.5, 1e-6);
                float tw = (h - d) / h;
                float ang = sin(gp0) * tw * tw * 16.0;
                float sn = sin(ang), cs = cos(ang);
                float2 qr = float2(cs * qu.x - sn * qu.y, sn * qu.x + cs * qu.y);
                float2 qf = (d < h) ? qr : qu;
                float2 uu = saturate(qf + cu);
                col = SceneColAt(float2(uu.x, 1.0 - uu.y));
                break;
            }
            case 69: { // Distortion_Twist_Square（distortion_twist_square_01.asm:27-48）ℓ₄ 范数
                float2 cu = float2(gp1, gp2);
                float2 qu = uv_u - cu;
                float2 q2 = qu * qu;
                float d = sqrt(dot(q2, q2));
                float h = max(gp3 * 0.5, 1e-6);
                float tw = (h - d) / h;
                float ang = sin(gp0) * tw * tw * 16.0;
                float sn = sin(ang), cs = cos(ang);
                float2 qr = float2(cs * qu.x - sn * qu.y, sn * qu.x + cs * qu.y);
                float2 qf = (d < h) ? qr : qu;
                float2 uu = saturate(qf + cu);
                col = SceneColAt(float2(uu.x, 1.0 - uu.y));
                break;
            }
            case 70: { // FlipScreen（flipscreen.asm:27-30）
                float2 fu = uv_u;
                if (gp0 > 0.5) fu.x = 1.0 - fu.x;
                if (gp1 > 0.5) fu.y = 1.0 - fu.y;
                col = SceneColAt(float2(fu.x, 1.0 - fu.y));
                break;
            }
            case 71: { // Light_Water 旧版（light_water_1.asm:27-58）
                float T = gen_time;
                float A = gp0;
                float D = gp1;
                float S = gp2;
                float2 p = uv_u;
                float qz = (p.x - 1.2) * D - 10.0;
                float qw = (p.y - 1.2) * D - 10.0;
                float ax = -2.0 * T - qz;
                float ay = -2.0 * T - qw;
                float az = -2.0 * T + qw;
                float aw = -2.0 * T + qz;
                float rx = qz + sin(az) + cos(ax) - 2.0 * T;
                float ry = qw + cos(aw) + sin(ay) - 2.0 * T;
                float sx = sin(rx), cy = cos(ry);
                float r2x = qz / (abs(sx) * 100.0 + 1e-6);
                float r2y = qw / (abs(cy) * 100.0 + 1e-6);
                float z = sqrt(r2x * r2x + r2y * r2y);
                z = 1.2 / max(z, 1e-6) + 0.2;
                z = z * S * 0.666667;
                z = 1.5 - sqrt(max(z, 0.0));
                float r1x = z * z;
                float zoff = r1x * A * 0.285714;
                float3 tx1 = SceneColAt(float2(p.x + zoff, 1.0 - p.y));
                col = tx1 + A * float3(r1x, r1x + 0.3, r1x + 0.5);
                break;
            }
            case 72: { // ADOFAI/PolarScreen（globalgamemanagers.assets path_id=8）
                float2 d = uv_u - 0.5;
                float r = length(d);
                float a = (abs(d.x) + abs(d.y) > 1e-6) ? atan2(d.y, d.x) : 0.0;
                float u_out = frac(r + 0.4);
                float v_out = frac(a * 0.15915494 + 0.5);
                col = SceneColAt(float2(u_out, 1.0 - v_out));
                break;
            }
            case 73: { // Color_Adjust_Levels
                float denom = gp2 - gp0;
                float3 v = (abs(denom) > 1e-6) ? min(max(col - gp0, 0.0) / denom, 1.0) : float3(0.0, 0.0, 0.0);
                float inv_mid = (abs(gp1) > 1e-6) ? (1.0 / gp1) : 1.0;
                v = float3(
                    v.r > 0.0 ? exp2(log2(v.r) * inv_mid) : 0.0,
                    v.g > 0.0 ? exp2(log2(v.g) * inv_mid) : 0.0,
                    v.b > 0.0 ? exp2(log2(v.b) * inv_mid) : 0.0);
                col = v * (gp4 - gp3) + gp3;
                break;
            }
            case 74: { // Color_Chromatic_Plus
                float3 cR = SceneColAt(float2(uv_u.x + gp2, 1.0 - uv_u.y));
                float3 cB = SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y + gp2)));
                float3 cG = col;
                float dist = length(0.5 - uv_u);
                float t = saturate((dist - gp0) / (-gp1));
                float s = 1.0 - (3.0 - 2.0 * t) * t * t;
                col = lerp(cG, float3(cR.r, cG.g, cB.b), s);
                break;
            }
            case 75: { // Convert_Normal
                float iv = gp1;
                float3 c_px = SceneColAt(float2(uv_u.x + iv, 1.0 - uv_u.y));
                float3 c_py = SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y + iv)));
                float3 c_mx = SceneColAt(float2(uv_u.x - iv, 1.0 - uv_u.y));
                float3 c_my = SceneColAt(float2(uv_u.x, 1.0 - (uv_u.y - iv)));
                float h_px = (c_px.r + c_px.g + c_px.b) * gp0 * (1.0 / 3.0);
                float h_mx = (c_mx.r + c_mx.g + c_mx.b) * gp0 * (1.0 / 3.0);
                float h_py = (c_py.r + c_py.g + c_py.b) * gp0 * (1.0 / 3.0);
                float h_my = (c_my.r + c_my.g + c_my.b) * gp0 * (1.0 / 3.0);
                float3 n = normalize(float3((h_mx - h_px) / (2.0 * iv), (h_my - h_py) / (2.0 * iv), 1.0));
                col = n * 0.5 + 0.5;
                break;
            }
            case 76: { // Distortion_ShockWaveManual
                float d = length(uv_u - float2(gp0, gp1));
                float k = saturate((1.0 - exp2(log2(max(abs((d - gp2) * 10.0), 1e-9)) * 0.8)) * gp3 * 0.02);
                float2 uv2 = uv_u - k;
                col = SceneColAt(float2(uv2.x, 1.0 - uv2.y)) + k;
                break;
            }
            case 77: { // TV_MovieNoise
                float t = floor(gen_time * 25.0);
                float n = frac(sin(dot(uv_u * t, float2(12.9898, 78.233002))) * 43758.546875);
                col = col - n * gp0 * 0.3;
                break;
            }
            case 78: { // Broken_Simple
                float2 pos = float2(gp2, gp3);
                float2 d = uv_u - pos;
                float m = (abs(d.x) > 1e-7) ? fmod(d.x + d.y, d.x * 0.5) : 0.0;
                float sc = gp0 - m * gp1;
                float2 uv2 = d * sc + pos;
                col = SceneColAt(float2(uv2.x, 1.0 - uv2.y));
                break;
            }
            case 79: { // Broken_Spliter
                float2 pos = float2(gp0, gp1);
                float2 uv2 = abs(uv_u - pos) + pos;
                col = SceneColAt(float2(uv2.x, 1.0 - uv2.y));
                break;
            }
            case 80: { // FX_Psycho
                float3 c = frac(col + gen_time * 0.5);
                c = floor(c * 8.0) * gp0;
                col = c - floor(c * 0.5) * 2.0;
                break;
            }
            case 81: { // Glitch_Mozaic
                float b = max(gp0 * 0.04, 1e-6);
                float2 cell = floor(uv_u / b + 0.5) * b;
                float3 s = SceneColAt(float2(cell.x, 1.0 - cell.y));
                float k = exp2(log2(max(1.0 - (s.r + s.g + s.b) * (1.0 / 3.0), 1e-9)) * gp0);
                float b2 = max(b * k, 1e-6);
                float2 cell2 = floor(uv_u / b2 + 0.5) * b2;
                float2 uv2 = (cell - cell2) * k + uv_u;
                col = SceneColAt(float2(uv2.x, 1.0 - uv2.y));
                break;
            }
            case 82: { // Blur_Regular
                int lv = max(1, (int)gp0);
                float lvf = round(gp0);
                float2 step_tot = float2(gp1, gp2) / res;
                float2 p0 = uv_u - step_tot * 0.5;
                float2 d = step_tot / max(lvf - 1.0, 1.0);
                float3 acc = SceneColAt(float2(p0.x, 1.0 - p0.y));
                for (int k = 1; k < lv; ++k) {
                    p0 += d;
                    acc += SceneColAt(float2(p0.x, 1.0 - p0.y));
                }
                col = acc / max(lvf, 1.0);
                break;
            }
            case 83:   // Light_Rainbow
            case 84: { // Light_Rainbow2
                float2 p = uv_u - 0.5;
                float w = sin((p.y * gp0) * p.x * 11.1 + gen_time);
                float2 q = float2(p.x, p.y * gp0) + w * 0.15;
                float h = q.x * 0.1 + gen_time * 0.25;
                float3 t = h * 6.0 + float3(0.0, 4.0, 2.0);
                float3 rgb = saturate(abs(t - floor(t * (1.0 / 6.0)) * 6.0 - 3.0) - 1.0);
                float fade = saturate((0.7 - abs(q.y)) * 3.0);
                float band = 1.0 - sin(q.y * q.y * 30.0) * 0.26;
                float3 rb = rgb * fade * band;
                col = (gk == 83) ? (rb + col * 0.5) : (col * rb * 0.5);
                break;
            }
            case 85: { // Pixelisation_Dot
                float sz = max(gp0, 1e-6);
                float2 idx = floor(uv_u / sz);
                float2 cell = idx * sz;
                float2 f = abs((uv_u - cell) / sz - 0.5);
                float3 s = SceneColAt(float2(cell.x, 1.0 - cell.y));
                float3 d3 = s - float3(0.0, 1.0, 0.0);
                float d2 = dot(d3, d3);
                float d8 = d2 * d2 * d2 * d2;
                float t = min(d8 * (2.0 / 3.0), 1.0);
                t = t * t * (3.0 - 2.0 * t);
                float3 c1 = lerp(float3(gp1, gp1, gp1), s, t);
                float lum = dot(c1, float3(0.2126, 0.7152, 0.0722));
                float l2 = lum * lum;
                float lhs = exp2(log2(max(f.x, 1e-9)) * (l2 * 16.0)) + exp2(log2(max(f.y, 1e-9)) * (l2 * 16.0));
                float rhs = exp2(-l2 * 16.0);
                col = (lhs < rhs) ? c1 : float3(gp1, gp1, gp1);
                break;
            }
            case 86: { // TV_Vintage
                float2 p = uv_u - 0.5;
                float s1 = sin(gen_time * 0.1) * 0.1 + 0.9;
                float s2 = sin(gen_time * 110.0) * 0.01 + 0.99;
                float2 uv0 = p * s1 + 0.5;
                float3 cG = SceneColAt(float2(uv0.x, 1.0 - uv0.y));
                float3 cR = SceneColAt(float2(uv0.x + gp0 * 0.003, 1.0 - uv0.y));
                float3 cB = SceneColAt(float2(uv0.x - gp0 * 0.003, 1.0 - uv0.y));
                float3 c3 = float3(cR.r, cG.g, cB.b);
                float3 q = saturate(c3 * (c3 * 0.5) * 1.2 + c3 * 0.5);
                float vig = (1.0 - uv0.x) * (uv0.x * uv0.y * 8.0) * (1.0 - uv0.y) + 0.5;
                float scan = sin(uv0.y * 1000.0 + gen_time * 10.0) * 0.1 + 0.9;
                col = q * vig * float3(0.95, 1.05, 0.95) * scan * s2;
                break;
            }
            case 87: { // Distortion_Noise
                float2 p10 = uv_u * 10.0;
                float4 i0 = floor(float4(p10.x, p10.x, p10.y, p10.y));
                float4 a = i0 + float4(0.0, 1.0, 0.0, 1.0);
                float2 f = p10 - i0.yw;
                float4 b = a.xyxy * (a.xyxy * 34.0 + 1.0);
                b = b - floor(b * (1.0 / 289.0)) * 289.0;
                b = a.zzww + b;
                b = b * (b * 34.0 + 1.0);
                b = b - floor(b * (1.0 / 289.0)) * 289.0;
                float4 p1 = b * (b * 34.0 + 1.0);
                p1 = frac((p1 - floor(p1 * (1.0 / 289.0)) * 289.0) * (1.0 / 41.0));
                float4 b1 = b + 1.0;
                float4 p2 = b1 * (b1 * 34.0 + 1.0);
                p2 = frac((p2 - floor(p2 * (1.0 / 289.0)) * 289.0) * (1.0 / 41.0));
                float2 u = f * f * (3.0 - 2.0 * f);
                float nx = lerp(lerp(p1.x, p1.y, u.x), lerp(p1.z, p1.w, u.x), u.y);
                float ny = lerp(lerp(p2.x, p2.y, u.x), lerp(p2.z, p2.w, u.x), u.y);
                float2 uv2 = uv_u + float2(nx, ny) * gp0 * 0.1;
                col = SceneColAt(float2(uv2.x, 1.0 - uv2.y));
                break;
            }
            case 88: { // Gradients_Rainbow
                float lum = dot(col, float3(0.2126, 0.7152, 0.0722));
                float t = gp0 * (1.0 - 2.0 * lum) + lum;
                float a = abs(t - 0.65) * 3.0;
                float b = abs(t - 0.04) * 5.0;
                float s = saturate((t - 0.04) * 2.439024);
                s = s * s * (3.0 - 2.0 * s);
                float r2z = 1.0 - exp2(log2(max(a, 1e-9)) * 1.5);
                float r2y = (t < 0.5) ? s : r2z;
                float r2x = max(0.15 - b * b, r2z);
                col = lerp(col, saturate(float3(r2x, r2y, r2z)), gp1);
                break;
            }
            case 89: { // TV_VHS_Rewind
                float sx = sin(gen_time * 0.2) * 0.1 + 0.9;
                float rx = abs(sx * (uv_u.x - 0.5)) * gp0;
                float3 r1 = clamp(uv_u.y * gp0 - frac(float3(gp2, gp1, gp1) * (-gen_time)) - 0.05, 0.0, 0.1);
                float rw = (r1.y * 10.0 - 0.5) * (-4.0) + 2.0;
                r1 *= float3(10.0, 10.0, 100.0);
                float rz = rw * sin(r1.z) * 0.02;
                float2 uvc = uv_u + float2(rz, 0.0);
                float ux_p = uvc.x + rx * 0.019;
                float ux_m = uvc.x - rx * 0.019;
                float3 c_m = SceneColAt(float2(ux_m, 1.0 - uvc.y));
                float3 c_p = SceneColAt(float2(ux_p, 1.0 - uvc.y));
                float3 c_c = SceneColAt(float2(uvc.x, 1.0 - uvc.y));
                float3 c3 = float3(c_p.r, c_c.g, c_m.b);
                float w0 = 1.0 - uvc.y;
                float ax = w0 * r1.x;
                float az = w0 * r1.y;
                float3 q = lerp(c3, c3.rrr, ax);
                col = lerp(q, q.rrr, az);
                break;
            }
            case 90: { // TV_ARCADE_3
                float2 d = (uv_u - 0.5) * 2.2;
                float r1y = d.x * (1.0 + (abs(d.y) * 0.18) * (abs(d.y) * 0.18));
                float r1z = d.y * (1.0 + (abs(r1y) * 0.25) * (abs(r1y) * 0.25));
                float2 q = float2(r1y, r1z) * 0.5 + 0.5;
                float uy = q.y * 0.92 + 0.04;
                float ux = q.x * 0.92 + 0.04;
                float uz = q.y * 0.92 + 0.041;
                float s1 = sin(uy * 21.0 + gen_time * 0.3) * sin(uy * 29.0 + gen_time * 0.7);
                float s2 = sin(uy * 31.0 + gen_time * 0.3 + 0.3);
                float u_samp = ux + s1 * s2 * 0.0017 + 0.001;
                float3 s = SceneColAt(float2(u_samp, 1.0 - uz)) + 0.05;
                s = saturate(s * 0.6 + s * s * 0.4);
                float vig = exp2(log2(max(16.0 * ux * uy * (1.0 - ux) * (1.0 - uy), 1e-9)) * 0.3);
                s *= vig * float3(2.66, 2.94, 2.66);
                float sc = exp2(log2(max(sin(uy * res.y * 1.5 + gen_time * 3.5) * 0.35 + 0.35, 1e-9)) * 1.7);
                s *= (sc * gp2 * 0.7 + 0.4) * 1.01;
                bool oob = (ux < 0.0 || uy < 0.0 || ux > 1.0 || uy > 1.0);
                col = oob ? float3(0.0, 0.0, 0.0) : s;
                break;
            }
            case 91: { // Vision_Rainbow
                float2 d = uv_u - float2(gp1, gp2);
                float a = (abs(d.x) + abs(d.y) > 1e-6) ? atan2(d.y, d.x) : 0.0;
                float h = gp3 * a + (gen_time * gp0 + 20.0);
                float3 t = h * 6.0 + float3(0.0, 4.0, 2.0);
                float3 f = saturate(abs(fmod(t, 6.0) - 3.0) - 1.0);
                float3 rb = f * f * (3.0 - 2.0 * f);
                float dist = length(float2(gp1, gp2) - uv_u);
                float m = saturate((dist - gp4) * (-2.857143));
                float sm = 1.0 - (3.0 - 2.0 * m) * m * m;
                col = lerp(col, rb, sm);
                break;
            }
            case 92: { // Vision_Psycho
                float3 r1 = float3(uv_u, 1.0) - 0.5;
                float3 s01 = SceneColAt(float2(0.1, 0.5));
                float3 r2 = (s01 * 0.01 + r1) * 0.5;
                float ct = cos(gen_time);
                float3 r4 = r1;
                float3 r5 = float3(0.0, 0.0, 0.0);
                float r6x = 0.0;
                for (int w = 0; w < 12; ++w) {
                    float3 r8 = r4 + ct;
                    float r1w = r6x;
                    for (int k = 0; k < 10; ++k) {
                        r8 = abs(r8.zyx - 0.2) - 0.7;
                        r1w += exp2(abs(dot(r8, r4)) * (-2.885390));
                    }
                    r6x = r1w * 0.333333;
                    float r6y = r1w * 0.033333;
                    r4 += r2 * r6x;
                    float p2 = r6x * r6x;
                    float p3 = r6x * p2;
                    r5 = r5 * 0.97 + float3(p3 * gp2, p2 * gp3, gp3) * r6y;
                }
                float r0z = -0.05 - gp1;
                float r0w = length(0.5 - uv_u);
                float t = saturate((r0w - gp0) / r0z);
                float sm = 1.0 - (3.0 - 2.0 * t) * t * t;
                float3 lg = log2(max(r5 + 1.0, 1e-9));
                float2 uv2 = uv_u * (lg.r * 0.138629);
                float3 c2 = SceneColAt(float2(uv2.x, 1.0 - uv2.y)) + lg * 0.277259;
                col = lerp(col, c2, sm);
                break;
            }
            case 93: { // Blur_Bloom
                float2 step = gp0 / res;
                float w[3] = { 1.0, 2.0, 1.0 };
                float3 acc = float3(0.0, 0.0, 0.0);
                for (int i = 0; i < 3; ++i) {
                    for (int j = 0; j < 3; ++j) {
                        float2 uv2 = uv_u + float2((float)(i - 1) * step.x, (float)(j - 1) * step.y);
                        acc += SceneColAt(float2(uv2.x, 1.0 - uv2.y)) * (w[i] * w[j]);
                    }
                }
                col = lerp(col, acc * 0.125, gp1);
                break;
            }
            case 94: { // Blur_DitherOffset
                int lv = max(1, (int)gp0);
                float lvf = round(gp0);
                float2 step_tot = float2(gp1, gp2) / res;
                float n = frac(sin(dot(uv_u + frac(gen_time), float2(12.9898, 78.233002))) * 43758.546875);
                float2 d = step_tot / max(lvf - 1.0, 1.0);
                float2 p0 = uv_u - step_tot * 0.5 + ((n <= 0.5) ? 0.5 : 0.0) * d;
                float3 acc = SceneColAt(float2(p0.x, 1.0 - p0.y));
                for (int k = 1; k < lv; ++k) {
                    p0 += d;
                    acc += SceneColAt(float2(p0.x, 1.0 - p0.y));
                }
                col = acc / max(lvf, 1.0);
                break;
            }
            case 95: { // Blur_Steam
                float step_q = (gp1 == 1.0) ? 0.01 : max(1.0 - gp1, 0.01);
                float3 acc = float3(0.0, 0.0, 0.0);
                for (float r = 0.0; r < 1.0; r += step_q) {
                    float rad = r * gp0;
                    for (float a = 0.0; a < 1.0; a += step_q) {
                        float ang = a * 6.283184;
                        float2 uv2 = uv_u + float2(cos(ang), sin(ang)) * rad;
                        acc += SceneColAt(float2(uv2.x, 1.0 - uv2.y));
                    }
                }
                col = acc * (step_q * step_q);
                break;
            }
            case 96: { // TV_ARCADE_2
                float2 d = (uv_u - 0.5) * 2.2;
                float r1x = d.x * (1.0 + (abs(d.y) * 0.2) * (abs(d.y) * 0.2));
                float r1y = d.y * (1.0 + (abs(r1x) * 0.25) * (abs(r1x) * 0.25));
                float2 q = (float2(r1x, r1y) * 0.5 + 0.5) * 0.92 + 0.04;
                float2 uvc = saturate(uv_u + gp3 * (q - uv_u));
                float s1 = sin(uvc.y * 21.0 + gen_time * 0.3) * sin(uvc.y * 29.0 + gen_time * 0.7);
                float s2 = sin(uvc.y * 31.0 + gen_time * 0.3 + 0.3);
                float jit = s1 * s2;
                float u_a = uvc.x + jit * 0.0017 + 0.001;
                float3 c2 = SceneColAt(float2(u_a, 1.0 - (uvc.y + 0.001))) + 0.05;
                float w = clamp(uvc.y * gp0 - frac(-gp1 * gen_time) - 0.05, 0.0, 0.1);
                float w1 = (1.0 - pow(w * 10.0 - 0.5, 2.0) * 4.0) * sin(w * 100.0) * 0.02;
                float2 uvd = uvc + float2(w1, 0.0);
                float u_b = uvd.x + (jit * 0.0017 + 0.025) * 0.75 + 0.001;
                float3 c1 = SceneColAt(float2(u_b, 1.0 - (uvd.y - 0.015 + 0.001)));
                float3 s = c2 + c1 * float3(0.08, 0.05, 0.08);
                s = saturate(s * 0.6 + s * s * 0.4);
                float vig = exp2(log2(max(16.0 * uvd.x * uvd.y * (1.0 - uvd.x) * (1.0 - uvd.y), 1e-9)) * 0.3);
                s *= vig * float3(2.66, 2.94, 2.66);
                float sc = exp2(log2(max(sin(uvd.y * res.y * 1.5 + gen_time * 3.5) * 0.35 + 0.35, 1e-9)) * 1.7);
                s *= (sc * gp2 * 0.7 + 0.4) * (1.0 + sin(gen_time * 110.0) * 0.01);
                float3 base = SceneColAt(float2(uvd.x, 1.0 - uvd.y));
                col = lerp(base, s, gp3);
                break;
            }
            case 97: { // VHS_Tracking
                float r0x = frac(sin(dot(float2(gen_time, gen_time), float2(12.98, 78.129997))) * 43858.554688);
                float r0y = sin(r0x) * 0.1;
                float rx = r0x * abs(cos(gen_time)) * 100.0;
                float ry = exp2(-pow(uv_u.y * 32.0 - rx, 2.0) * 0.060112);
                float rz = uv_u.x - r0y * ry;
                float r2x = -r0y * ry;
                float row = floor(rz * 10.0);
                float off = rz * 100.0 - row * 10.0;
                float r1x = sin(gen_time) * off;
                float r0y2 = frac(sin(dot(float2(off, off), float2(12.98, 78.129997))) * 43858.554688);
                float r1y2 = sin(cos(rx * 0.5) * 36.0);
                bool band_noise = (0.4 < r0y2) || (r1y2 < r1x);
                float bt = floor(gen_time * 0.6);
                float r1z = frac(sin(dot(float2(bt, bt), float2(12.98, 78.129997))) * 43858.554688) * gp0;
                float r1x2 = frac(sin(dot(float2(r1z, gen_time), float2(12.98, 78.129997))) * 43858.554688);
                float y0 = cos(rx * 0.5);
                float y1 = y0 + r1x2 * 0.25;
                bool in_band = band_noise && (y0 < uv_u.y) && (uv_u.y < y1);
                float2 uv2 = uv_u + gp0 * float2(r2x, 0.0);
                col = SceneColAt(float2(uv2.x, 1.0 - uv2.y)) + (in_band ? 1.0 : 0.0);
                break;
            }
            case 98: { // Pixelisation_OilPaintHQ
                float2 step = gp0 / res;
                float3 m0 = float3(0.0, 0.0, 0.0), s0 = float3(0.0, 0.0, 0.0);
                float3 m1 = float3(0.0, 0.0, 0.0), s1 = float3(0.0, 0.0, 0.0);
                for (int j = 0; j <= 4; ++j) {
                    for (int ii = 0; ii <= 4; ++ii) {
                        float2 uv0 = uv_u + float2((float)ii, (float)j) * step;
                        float3 c0 = SceneColAt(float2(uv0.x, 1.0 - uv0.y));
                        m0 += c0; s0 += c0 * c0;
                        float2 uv1 = uv_u + float2((float)(ii - 4), (float)(j - 4)) * step;
                        float3 c1 = SceneColAt(float2(uv1.x, 1.0 - uv1.y));
                        m1 += c1; s1 += c1 * c1;
                    }
                }
                m0 *= 0.04; m1 *= 0.04;
                float3 d0 = abs(s0 * 0.04 - m0 * m0);
                float3 d1 = abs(s1 * 0.04 - m1 * m1);
                float v0 = d0.r + d0.g + d0.b;
                float v1 = d1.r + d1.g + d1.b;
                float3 base0 = (v0 < 100.0) ? m0 : float3(0.0, 0.0, 0.0);
                col = (v1 < min(v0, 100.0)) ? m1 : base0;
                break;
            }
            case 99: { // FX_Glitch3
                float t_q = floor(gen_time * 4.0) * 37.5;
                float band = floor(uv_u.y * 16.0);
                float h0 = frac(sin(dot(float2(band * 0.0625 + t_q, band * 0.0625 + t_q), float2(12.9898, 78.233002))) * 43758.546875) * 16.0;
                float q0 = floor(h0 * gen_time) / max(h0, 1e-6) * 5.0 + uv_u.y;
                float b1 = floor(q0 * 11.0) * 0.090909;
                float b2 = floor(q0 * 7.0) * 0.142857;
                float r1x = frac(sin(dot(float2(b1, b1), float2(12.9898, 78.233002))) * 43758.546875);
                float r0x = frac(sin(dot(float2(b2, b2), float2(12.9898, 78.233002))) * 43758.546875) * 1.5;
                float rv = (r1x * 0.5 + r0x) * 2.0 - 1.0;
                float sg = (0.0 < rv ? 1.0 : 0.0) - (rv < 0.0 ? 1.0 : 0.0);
                float mag = saturate((abs(rv) - 0.6) * 2.5) * sg;
                float r1x_div = saturate(10.5 - gp0 * mag);
                float r1y = mag * gp0;
                float r0x_clamp = saturate(gp0 * mag - 0.5);
                float denom_y = 1.0 - abs(r1y) * 3.0 * r1x_div;
                float2 uv2 = saturate(uv_u + float2(r1y * 0.1, 0.0));
                float n = frac(sin(dot(uv_u * (gen_time * 100.0), float2(12.9898, 78.233002))) * 43758.546875) * 0.5;
                float3 s = SceneColAt(float2(uv2.x, 1.0 - uv2.y));
                float y0 = dot(s, float3(-0.299, 0.587, 0.114));
                float u0 = dot(s, float3(-0.14713, -0.28886, 0.436)) / denom_y;
                float v0 = dot(s, float3(0.615, -0.51499, -0.10001)) + r1y * 1.125 * r0x_clamp;
                float3 yuv_c = float3(y0 + v0 * 1.13983, y0 + dot(float2(-0.39465, -0.58060), float2(u0, v0)), y0 + u0 * 2.03211);
                float3 mixed = lerp(yuv_c, float3(0.0, 0.0, 0.0), n);
                col = lerp(s, mixed * 2.0, gp1);
                break;
            }
            case 100: { // TV_Old_Movie
                float t_s = round(gen_time * 15.0);
                float h1 = frac(sin(dot(float2(t_s, 1.0), float2(12.9898, 78.233002))) * 43758.546875);
                float h2 = frac(sin(dot(float2(t_s + 23.0, t_s + 8.0), float2(12.9898, 78.233002))) * 43758.546875);
                float2 uvs = uv_u + float2(h1, h2) * 0.002;
                float3 s = SceneColAt(float2(uvs.x, 1.0 - uvs.y));
                float lum = dot(float3(0.2126, 0.7152, 0.0722), s);
                float rw = frac(sin(dot(float2(1.0, 1.0), float2(12.9898, 78.233002))) * 43758.546875);
                float v1 = uv_u.x * (1.0 - uv_u.x) * uv_u.y * (1.0 - uv_u.y) * 16.0;
                float r1w = v1 * ((rw + 0.5) * 0.3 + 0.7) + (rw * 0.4) + 1.0;
                float vig = exp2(log2(max(v1, 1e-9)) * 0.4) * r1w;
                int n_scr = (int)(rw * 8.0);
                for (int si = 0; si < 2; ++si) {
                    if (si < n_scr) {
                        float sh = frac(sin(dot(float2(t_s + (si == 0 ? 7.0 : 24.0), 0.0), float2(12.9898, 78.233002))) * 43758.546875);
                        float d0 = (uv_u.y * 0.01 + uv_u.x) * sh + (sh - 0.5);
                        float sc = exp2(log2(max(abs(d0), 1e-9)) * 0.125);
                        if (0.2 >= sh) sc = 2.0 - sc;
                        vig *= sc * 0.5 + 0.5;
                    }
                }
                float hw = frac(sin(dot(float2(t_s + 18.0, 0.0), float2(12.9898, 78.233002))) * 43758.546875);
                int n_bl = (int)max(hw * 8.0 - 2.0, 0.0);
                if (0 < n_bl) {
                    float bx = frac(sin(dot(float2(t_s + 6.0, 0.0), float2(12.9898, 78.233002))) * 43758.546875);
                    float rad = rw * 0.01;
                    float2 dd = float2(bx, 0.0) - uv_u;
                    float a = atan2(dd.y, dd.x);
                    float w = sin(a * bx * 6.2831) * 0.1 + 1.0;
                    float d2 = dot(dd, dd);
                    float r2 = rad * rad;
                    float bl = (d2 < r2 * w) ? 0.2 : exp2(log2(max(d2 - r2 * w, 1e-9)) * 0.0625);
                    float k0 = (1.0 - rw * 0.5) * 0.2 + 0.3;
                    vig *= lerp(k0, 1.0, bl);
                }
                if (1 < n_bl) {
                    float bx = frac(sin(dot(float2(t_s + 25.0, 0.0), float2(12.9898, 78.233002))) * 43758.546875);
                    float by = frac(sin(dot(float2(t_s + 26.0, 0.0), float2(12.9898, 78.233002))) * 43758.546875);
                    float rad = frac(sin(dot(float2(t_s + 27.0, 0.0), float2(12.9898, 78.233002))) * 43758.546875) * 0.01;
                    float2 dd = float2(bx, by) - uv_u;
                    float a = atan2(dd.y, dd.x);
                    float w = sin(a * bx * 6.2831) * 0.1 + 1.0;
                    float d2 = dot(dd, dd);
                    float r2 = rad * rad;
                    float bl = (d2 < r2 * w) ? 0.2 : exp2(log2(max(d2 - r2 * w, 1e-9)) * 0.0625);
                    float k0 = (1.0 - rw * 0.5) * 0.2 + 0.3;
                    vig *= lerp(k0, 1.0, bl);
                }
                float res_l = lum * 0.7 * vig;
                col = float3(res_l, res_l, res_l);
                break;
            }
            case 101: { // CameraFilterPack_Atmosphere_Rain_Pro
                float2 r1xy = uv;
                float r1z = 1.0 - uv.y;
                float2 r0 = float2(r1xy.x, r1z) * gp4;
                r0.x = gp2 * r0.y + r0.x;
                float2 r2uv;
                r2uv.x = r0.x * 3.0 + 0.1;
                float2 r3uv;
                r3uv.x = r2uv.x * 0.65 + 0.1;
                float tS = gen_time * gp3;
                float4 r4 = tS * float4(0.8, 0.01, 1.2, 0.2);
                r2uv.y = r0.y * 3.0 + r4.x;
                r3uv.y = r2uv.y * 0.65 + tS;
                float s1 = gRain.SampleLevel(gNoiseSamp, float2(r2uv.x, 1.0 - r2uv.y), 0.0).x;
                float s2 = gRain.SampleLevel(gNoiseSamp, float2(r3uv.x, 1.0 - r3uv.y), 0.0).x;
                float2 r6uv = float2(r3uv.x * 0.65 + 0.1, r3uv.y * 0.65 + r4.z);
                float iy = gp1 * 0.25;
                float acc = (iy * s2) * 0.5 + (iy * s1) * 0.3;
                float s3 = gRain.SampleLevel(gNoiseSamp, float2(r6uv.x, 1.0 - r6uv.y), 0.0).x;
                acc += (iy * s3) * 0.7;
                float2 r3b = float2(r6uv.x * 0.5 + 0.1, r6uv.y * 0.5 + r4.z);
                float s4 = gRain.SampleLevel(gNoiseSamp, float2(r3b.x, 1.0 - r3b.y), 0.0).x;
                float2 r5uv = float2(r3b.x * 0.4 + 0.1, r3b.y * 0.4 + r4.z);
                float s5 = gRain.SampleLevel(gNoiseSamp, float2(r5uv.x, 1.0 - r5uv.y), 0.0).x;
                acc += (iy * s4) * 0.9 + (iy * s5) * 0.9;
                float3 cD = SceneColAt(clamp(r1xy + acc * gp5, 0.0, 1.0)) + acc;
                float3 c0 = SceneColAt(r1xy);
                float3 r2c = c0 + gp0 * (cD - c0);
                float st = gRain.SampleLevel(gNoiseSamp, float2(r1xy.x * 0.001 + r4.w, 1.0 - r4.y), 0.0).y;
                r2c += 2.0 * (iy * st) * gp6;
                float fi = floor(tS * 32.0);
                float du = r1xy.x * 2.0 + fi * 0.0625 - (tS * gp2) * 0.55;
                float dv = tS * 0.15 + fi * (1.0 / 18.0) + r1z;
                float dropZ = gRain.SampleLevel(gNoiseSamp, float2(du, 1.0 - dv), 0.0).z;
                float2 invR = float2(inv_w, inv_h);
                float4 eA = float4(SceneColAt(clamp(r1xy + float2(-3.0,  3.0) * invR, 0.0, 1.0)), 1.0);
                float4 eB = float4(SceneColAt(clamp(r1xy + float2( 3.0,  3.0) * invR, 0.0, 1.0)), 1.0);
                float4 eC = float4(SceneColAt(clamp(r1xy + float2( 3.0, -3.0) * invR, 0.0, 1.0)), 1.0);
                float4 ed = (abs(eB - eC) + abs(eB - eA)) * 0.5;
                float el = length(ed);
                float3 outC = r2c + gp7 * (dropZ * el);
                col = c0 + gp0 * (outC - c0);
                break;
            }
            case 102: { // CameraFilterPack_TV_ARCADE_Fast
                float t = gp1 * gen_time * (2.0 / 3.0);
                float tf = (t >= -t) ? frac(abs(t)) : -frac(abs(t));
                float4 m = gGenTex[12].SampleLevel(gNoiseSamp, uv, 0.0);
                float d1 = tf * 1.5 - m.y;
                float2 s1 = saturate(d1 * float2(50.0, -50.0));
                s1 = s1 * s1 * (3.0 - 2.0 * s1);
                float w = s1.x + s1.y;
                float d2 = tf * 1.5 - (m.y + 0.04);
                float2 s2 = saturate(d2 * float2(50.0, -50.0));
                s2 = s2 * s2 * (3.0 - 2.0 * s2);
                w = 1.0 - 0.5 * (w + s2.x + s2.y);
                float2 u2;
                u2.x = uv_u.x + (w * gp0) * gp3;
                float ax = abs(uv_u.x) * 0.25;
                u2.y = (ax * ax * gp3 + 1.0) * uv_u.y;
                float3 c3 = SceneColAt(clamp(float2(u2.x, 1.0 - u2.y), 0.0, 1.0));
                float2 u2b = u2 + float2(0.01875, -0.015);
                float3 c2 = SceneColAt(clamp(float2(u2b.x, 1.0 - u2b.y), 0.0, 1.0));
                float3 acc = (c3 + 0.05 + c2 * float3(0.18, 0.15, 0.18)) * (m.z * gp2) * float3(3.46, 3.94, 3.46);
                float sc = sin(u2.y * (1.0 / inv_h) * 1.8 + gen_time * 2.0) * 0.175 + 0.4;
                col = c3 + gp3 * (acc * sc - c3);
                break;
            }
            case 103: { // CameraFilterPack_Pixelisation_OilPaint (EXACT: pixelisation_oilpaint_1.asm)
                float2 oilP = uv_u;
                float2 oilS = gp0 / res;
                float4 r0 = float4(0, 0, 0, 0);
                float4 r1 = float4(oilS, 0, 0);
                float4 r2 = float4(0, 0, 0, 0);
                float4 r3 = float4(0, 0, 0, 0);
                float4 r4 = float4(0, 0, 0, 0);
                float4 r5 = float4(0, 0, 0, 0);
                float4 r6 = float4(0, 0, 0, 0);
                float4 r7 = float4(0, 0, 0, 0);
                float4 r8 = float4(0, 0, 0, 0);
                r0 = float4(SceneColAt(clamp(float2(oilP.x, 1.0 - oilP.y), 0.0, 1.0)), 1.0);
                r2 = float4(r1.xy, r1.xy) * float4(1.0, 0.0, -2.0, -2.0) + float4(oilP, oilP);
                r3 = float4(SceneColAt(clamp(float2(r2.x, 1.0 - r2.y), 0.0, 1.0)), 1.0);
                r2 = float4(SceneColAt(clamp(float2(r2.z, 1.0 - r2.w), 0.0, 1.0)), 1.0);
                r4 = r3 * r3; r3 = r0 + r3; r0 = r0 * r0 + r4;
                r4 = float4(r1.xy, r1.xy) * float4(2.0, 0.0, -4.0, -3.0) + float4(oilP, oilP);
                r5 = float4(SceneColAt(clamp(float2(r4.x, 1.0 - r4.y), 0.0, 1.0)), 1.0);
                r4 = float4(SceneColAt(clamp(float2(r4.z, 1.0 - r4.w), 0.0, 1.0)), 1.0);
                r0 = r5 * r5 + r0; r3 = r3 + r5;
                r5 = float4(r1.xy, r1.xy) * float4(0.0, 1.0, -2.0, -3.0) + float4(oilP, oilP);
                r6 = float4(SceneColAt(clamp(float2(r5.x, 1.0 - r5.y), 0.0, 1.0)), 1.0);
                r5 = float4(SceneColAt(clamp(float2(r5.z, 1.0 - r5.w), 0.0, 1.0)), 1.0);
                r0 = r6 * r6 + r0; r3 = r3 + r6;
                r1.zw = r1.xy + oilP;
                r6 = float4(SceneColAt(clamp(float2(r1.z, 1.0 - r1.w), 0.0, 1.0)), 1.0);
                r0 = r6 * r6 + r0; r3 = r3 + r6;
                r6 = float4(r1.xy, r1.xy) * float4(2.0, 1.0, -4.0, -2.0) + float4(oilP, oilP);
                r7 = float4(SceneColAt(clamp(float2(r6.x, 1.0 - r6.y), 0.0, 1.0)), 1.0);
                r6 = float4(SceneColAt(clamp(float2(r6.z, 1.0 - r6.w), 0.0, 1.0)), 1.0);
                r0 = r7 * r7 + r0; r3 = r3 + r7;
                r7 = float4(r1.xy, r1.xy) * float4(0.0, 2.0, -3.0, -2.0) + float4(oilP, oilP);
                r8 = float4(SceneColAt(clamp(float2(r7.x, 1.0 - r7.y), 0.0, 1.0)), 1.0);
                r7 = float4(SceneColAt(clamp(float2(r7.z, 1.0 - r7.w), 0.0, 1.0)), 1.0);
                r0 = r8 * r8 + r0; r3 = r3 + r8;
                r1.zw = r1.xy * float2(1.0, 2.0) + oilP;
                r8 = float4(SceneColAt(clamp(float2(r1.z, 1.0 - r1.w), 0.0, 1.0)), 1.0);
                r0 = r8 * r8 + r0; r3 = r3 + r8;
                r1.zw = r1.xy * float2(2.0, 2.0) + oilP;
                r8 = float4(r1.xy, r1.xy) * float4(-4.0, -4.0, -3.0, -3.0) + float4(oilP, oilP);
                r1 = float4(SceneColAt(clamp(float2(r1.z, 1.0 - r1.w), 0.0, 1.0)), 1.0);
                r0 = r1 * r1 + r0; r1 = r1 + r3;
                r1 = r1 * 0.11111111; r3 = r1 * r1; r0 = r0 * 0.11111111 - r3;
                r0.x = abs(r0.y) + abs(r0.x); r0.x = abs(r0.z) + r0.x;
                r3 = float4(SceneColAt(clamp(float2(r8.x, 1.0 - r8.y), 0.0, 1.0)), 1.0);
                r8 = float4(SceneColAt(clamp(float2(r8.z, 1.0 - r8.w), 0.0, 1.0)), 1.0);
                r0.yzw = r8.xyz * r8.xyz; r0.yzw = r3.xyz * r3.xyz + r0.yzw; r3.xyz = r3.xyz + r8.xyz;
                r3.xyz = r2.xyz + r3.xyz; r0.yzw = r2.xyz * r2.xyz + r0.yzw;
                r0.yzw = r4.xyz * r4.xyz + r0.yzw; r2.xyz = r4.xyz + r3.xyz; r2.xyz = r8.xyz + r2.xyz;
                r0.yzw = r8.xyz * r8.xyz + r0.yzw; r0.yzw = r5.xyz * r5.xyz + r0.yzw;
                r0.yzw = r6.xyz * r6.xyz + r0.yzw; r0.yzw = r7.xyz * r7.xyz + r0.yzw;
                r0.yzw = r5.xyz * r5.xyz + r0.yzw;
                r2.xyz = r5.xyz + r2.xyz; r2.xyz = r6.xyz + r2.xyz; r2.xyz = r7.xyz + r2.xyz; r2.xyz = r5.xyz + r2.xyz;
                r2.xyz = r2.xyz * 0.11111111; r3.xyz = r2.xyz * r2.xyz;
                r0.yzw = r0.yzw * 0.11111111 - r3.xyz;
                r0.y = abs(r0.z) + abs(r0.y); r0.y = abs(r0.w) + r0.y;
                r0.z = min(r0.y, 100.0); r0.y = (r0.y < 100.0) ? 1.0 : 0.0; r0.x = (r0.x < r0.z) ? 1.0 : 0.0;
                r2.w = 1.0; r2 = (r0.y != 0.0) ? r2 : float4(0, 0, 0, 0);
                col = (r0.x != 0.0) ? r1.xyz : r2.xyz;
                break;
            }
            case 104: { // CameraFilterPack_Distortion_ShockWave (EXACT: distortion_shockwave_1.asm)
                float2 d = uv_u - float2(gp0, gp1);
                float dist = length(d);
                float2 dir = d * rsqrt(max(dot(d, d), 1e-12));
                float curTime = frac(gen_time * gp2);
                float diff = dist - curTime;
                float ringMask = 1.0 - exp2(log2(max(abs(diff * 10.0), 1e-9)) * 0.8);
                float diffUV = diff * ringMask;
                float denom = max(dist * curTime * 40.0, 1e-9);
                bool inRing = (dist <= curTime + 0.1) && (dist >= curTime - 0.1);
                float2 uv2 = inRing ? (uv_u + (dir * diffUV) / denom) : uv_u;
                float3 c = SceneColAt(float2(uv2.x, 1.0 - uv2.y));
                col = inRing ? (c + (c * ringMask) / denom) : c;
                break;
            }
            case 105: { // CameraFilterPack_Noise_TV (EXACT: noise_tv_p1.asm)
                float2 uvs = float2(i.uv.x + gen_time * 10.0, i.uv.y - gen_time * 0.5);
                float3 nzs = gStaticNoise.SampleLevel(gNoiseSamp, uvs, 0.0).rgb;
                col = lerp(col, nzs, gp0);
                break;
            }
            default: break;
        }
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
        // 6.374：原 6.307 的 0.70 显示压暗已按归档 §38 判定为 UMM 黑罩伪影，位已回收给 EQ Speed/X/Y
    }

    //  0.64：末尾品红哨兵——若回读图全品红，证明"最后这一段"的输出确实落进了回读靶
    if (show_bloom > 0.37 && show_bloom < 0.39 && copy_mode > 6.5) return float4(1.0, 0.0, 1.0, 1.0);

    float out_a = (copy_mode > 0.15 && copy_mode < 0.35)
        ? gWork1.SampleLevel(gSamp, i.uv, 0.0).a
        : 1.0;
    return float4(saturate(col), out_a);
}

// ---- 特化 /O3 /Gis 迷你入口（与 PostPS 共用 PostCB 与贴图声明，零分支膨胀） ----
float4 PostBloomBlurPS(PostVSOut i) : SV_TARGET {
    const float2 u = i.uv;
    const float2 o1 = float2(bloom_spread_x, bloom_spread_y);
    const float2 o2 = float2(bloom_spread_z, bloom_spread_w);
    const float3 c0 = BloomChainSrc(u);
    const float3 blur = c0 * 0.182
        + (BloomChainSrc(u + o1) + BloomChainSrc(u - o1)
         + BloomChainSrc(u + o2) + BloomChainSrc(u - o2)) * 0.2045;
    const float3 o = (copy_mode > 4.05) ? (c0 + bloom_frac_cur * (blur - c0)) : blur;
    return float4(o, 1.0);
}

float3 ApplyTailOps(float3 col, float2 uv) {
    if (vig_on > 0.5) {
        float2 d = uv - 0.5;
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
        col *= (1.0 - s);
    }
    if (vignette > 0.01) {
        float d = length(uv - 0.5) * 1.414;
        float v = smoothstep(0.35, 1.05, d) * saturate(vignette);
        col *= (1.0 - v * 0.85);
    }
    if (fmod(ws_flags, 2.0) > 0.5) {
        float sm_h = floor(ws_h / 1000.0);
        float size_h = ws_h - sm_h * 1000.0 - 1.0;
        float Xh = (size_h > 0.0) ? (size_h * 0.01) : 0.0;
        float Yh = (sm_h > 0.0) ? (sm_h * 0.01) : 0.0004;
        float dh = 1.41421356 * abs(uv.y - 0.5);
        float t = saturate((Xh - dh) / max(Yh, 1e-4));
        col *= t * t * (3.0 - 2.0 * t);
    }
    if (fmod(ws_flags, 4.0) > 1.5) {
        float sm_v = floor(ws_v / 1000.0);
        float size_v = ws_v - sm_v * 1000.0 - 1.0;
        float Xv = (size_v > 0.0) ? (size_v * 0.01) : 0.0;
        float Yv = (sm_v > 0.0) ? (sm_v * 0.01) : 0.0004;
        float dv = 1.41421356 * abs(uv.x - 0.5);
        float tv = saturate((Xv - dv) / max(Yv, 1e-4));
        col *= tv * tv * (3.0 - 2.0 * tv);
    }
    uint fp = asuint(flash_pack);
    float fa = float(fp & 255u) / 255.0;
    if (fa > 0.0001) {
        float3 fc = float3(float((fp >> 8) & 255u), float((fp >> 16) & 255u), float((fp >> 24) & 255u)) / 255.0;
        col = lerp(col, fc, fa);
    }
    return col;
}

float3 ApplyFusedPointAndTail(float3 col, float2 uv) {
    if (vig_on > 0.5 || vignette > 0.01 || fmod(ws_flags, 4.0) > 0.5 || asuint(flash_pack) != 0u) {
        col = ApplyTailOps(col, uv);
    }
    return col;
}

float4 PostFastTailPS(PostVSOut i) : SV_TARGET {
    float3 col = ApplyTailOps(SceneColAt(i.uv), i.uv);
    return float4(saturate(col), 1.0);
}

float4 PostBloomBrightPS(PostVSOut i) : SV_TARGET {
    float2 o = float2(bloom_tex_x, bloom_tex_y) * 0.25;
    float2 s0 = i.uv + float2(-o.x, -o.y);
    float2 s1 = i.uv + float2( o.x, -o.y);
    float2 s2 = i.uv + float2(-o.x,  o.y);
    float2 s3 = i.uv + float2( o.x,  o.y);
    float3 acc;
    if (copy_mode > 2.2) {
        acc = 0.25 * (gPost.Sample(gSamp, s0).rgb + gPost.Sample(gSamp, s1).rgb
                    + gPost.Sample(gSamp, s2).rgb + gPost.Sample(gSamp, s3).rgb);
    } else if (src_mode > 0.5) {
        acc = 0.25 * (SrcCol4(s0).rgb + SrcCol4(s1).rgb + SrcCol4(s2).rgb + SrcCol4(s3).rgb);
    } else {
        acc = 0.25 * ((gScene.Sample(gSamp, s0).rgb + filmGrain(s0))
                    + (gScene.Sample(gSamp, s1).rgb + filmGrain(s1))
                    + (gScene.Sample(gSamp, s2).rgb + filmGrain(s2))
                    + (gScene.Sample(gSamp, s3).rgb + filmGrain(s3)));
        acc = acc + (dot(acc, float3(0.222, 0.707, 0.071)).xxx - acc) * grayscale;
        acc += GlowAdd(i.uv);
        if (arcade_on > 0.5) {
            float3 ac = (acc + 0.05) + acc * float3(0.08, 0.05, 0.08);
            ac = saturate(ac * 0.6 + 0.4 * ac * ac);
            ac *= float3(2.66, 2.94, 2.66);
            acc = lerp(acc, ac, saturate(arcade_d));
        }
    }
    float lum = dot(saturate(acc), float3(0.300, 0.590, 0.110));
    return float4(lum < max(0.0, bloom_thresh) ? 0.0 : acc, 1.0);
}

float4 PostBloomCombinePS(PostVSOut i) : SV_TARGET {
    float3 col = SceneColAt(i.uv);
    col = AddBloom(col, i.uv, float2(inv_w, inv_h));
    col = ApplyFusedPointAndTail(col, i.uv);
    return float4(saturate(col), 1.0);
}

float2 MbVelUVFast(float2 uv, float cc, float csn, float pc, float ps, float rcp_w, float rcp_h) {
    float2 cs = float2((uv.x - 0.5) * 2.0 * mb_csize * mb_aspect,
                      (0.5 - uv.y) * 2.0 * mb_csize);
    float wx = mb_cx + cs.x * cc - cs.y * csn;
    float wy = mb_cy + cs.x * csn + cs.y * cc;
    float2 d = float2(wx - mb_px, wy - mb_py);
    float2 pcs = float2(d.x * pc + d.y * ps, -d.x * ps + d.y * pc);
    float2 puv = float2(0.5 + pcs.x / (2.0 * mb_psize * mb_aspect),
                        0.5 - pcs.y / (2.0 * mb_psize));
    float2 vel = (uv - puv) * float2(rcp_w, rcp_h) * mb_scale;
    float vlen = length(vel);
    vel *= clamp(vlen, 0.5, mb_max) / (vlen + 0.01);
    return vel * float2(inv_w, inv_h);
}

float2 MbVel240MaxFast(float2 gc, float cc, float csn, float pc, float ps, float rcp_w, float rcp_h) {
    float2 t240 = float2(1.0 / 240.0, 1.0 / 135.0);
    float2 off = t240 * 4.5;
    float2 best = MbVelUVFast(clamp(gc, 0.0, 1.0), cc, csn, pc, ps, rcp_w, rcp_h);
    float bestL = dot(best, best);
    [unroll] for (int i = 0; i < 4; ++i) {
        float2 c = clamp(gc + float2(((i & 1) != 0) ? off.x : -off.x,
                                     ((i & 2) != 0) ? off.y : -off.y), 0.0, 1.0);
        float2 v = MbVelUVFast(c, cc, csn, pc, ps, rcp_w, rcp_h);
        float l = dot(v, v);
        if (l > bestL) { bestL = l; best = v; }
    }
    return best;
}

Texture2D<float2> gMbVel : register(t32);

float2 PostMbVelPS(PostVSOut i) : SV_TARGET {
    float cr = radians(mb_crot);
    float cc = cos(cr), csn = sin(cr);
    float pr = radians(mb_prot);
    float pc = cos(pr), ps = sin(pr);
    float rcp_w = 1.0 / inv_w;
    float rcp_h = 1.0 / inv_h;
    float2 gc = (floor(i.pos.xy) - 0.5) / float2(240.0, 135.0);
    return MbVel240MaxFast(gc, cc, csn, pc, ps, rcp_w, rcp_h);
}

float4 PostMotionBlurPS(PostVSOut i) : SV_TARGET {
    float3 col = SceneColAt(i.uv);
    if (mb_on <= 0.5) return float4(saturate(ApplyFusedPointAndTail(col, i.uv)), 1.0);
    float cr = radians(mb_crot);
    float cc = cos(cr), csn = sin(cr);
    float pr = radians(mb_prot);
    float pc = cos(pr), ps = sin(pr);
    float rcp_w = 1.0 / inv_w;
    float rcp_h = 1.0 / inv_h;
    float2 dim = float2(240.0, 135.0);
    float2 g = i.uv * dim - 0.5;
    float2 i0 = floor(g);
    float2 f = g - i0;
    int2 p0 = clamp(int2(i0) + int2(1, 1), int2(0, 0), int2(240, 135));
    float2 v00 = gMbVel.Load(int3(p0.x,     p0.y,     0));
    float2 v10 = gMbVel.Load(int3(p0.x + 1, p0.y,     0));
    float2 v01 = gMbVel.Load(int3(p0.x,     p0.y + 1, 0));
    float2 v11 = gMbVel.Load(int3(p0.x + 1, p0.y + 1, 0));
    float2 vLow = lerp(lerp(v00, v10, f.x), lerp(v01, v11, f.x), f.y);
    float lvl = length(vLow);
    if (lvl < 5.0e-7) return float4(saturate(ApplyFusedPointAndTail(col, i.uv)), 1.0);
    float n = gNoise.Sample(gSamp, i.uv * 11.0).x * 2.0 - 1.0;
    const float invSpan = 1.0 / (mb_jitter + 10.0);
    const float invLow = 1.0 / max(0.1 * lvl, 1e-9);
    float3 acc = col * 0.75;
    float wsum = 0.75;
    const bool use_w2 = (src_mode > 1.5);
    const bool use_w1 = (src_mode > 0.5) && !use_w2;
    [unroll] for (int k = 0; k < 11; ++k) {
        if (k == 5) continue;
        float t = (float(k) + n * mb_jitter) * invSpan;
        t = t * 2.0 - 1.0;
        float2 off = vLow * t;
        float2 p = i.uv + off;
        float2 sp = saturate(p);
        float2 vp = MbVelUVFast(sp, cc, csn, pc, ps, rcp_w, rcp_h);
        float dl = length(off);
        float lv = length(vp);
        float w = max(1.0 - dl / lvl, 0.0) + max(1.0 - dl / max(lv, 1e-9), 0.0);
        float s1 = saturate((1.0 / max(0.1 * lv, 1e-9)) * (dl - 0.95 * lv));
        float s2 = saturate(invLow * (dl - 0.95 * lvl));
        s1 = s1 * s1 * (3.0 - 2.0 * s1);
        s2 = s2 * s2 * (3.0 - 2.0 * s2);
        w += s1 * s2;
        float3 sc = use_w2 ? gWork2.SampleLevel(gSamp, sp, 0.0).rgb
                           : (use_w1 ? gWork1.SampleLevel(gSamp, sp, 0.0).rgb : SceneColAt(sp));
        acc += sc * w;
        wsum += w;
    }
    return float4(saturate(ApplyFusedPointAndTail(acc / max(wsum, 1e-4), i.uv)), 1.0);
}

float4 PostBlurBlurryPS(PostVSOut i) : SV_TARGET {
    float2 uv = i.uv;
    if (blur_amt <= 0.001) {
        return float4(saturate(ApplyFusedPointAndTail(SceneColAt(uv), uv)), 1.0);
    }
    const float2 txl = float2(inv_w, inv_h);
    const bool use_w2 = (src_mode > 1.5);
    const bool use_w1 = (src_mode > 0.5) && !use_w2;
    precise float3 acc = float3(0.0, 0.0, 0.0);
    [unroll] for (int bi = -1; bi <= 1; ++bi) {
        [unroll] for (int bj = -1; bj <= 1; ++bj) {
            float wi = (bi == 0) ? 2.0 : 1.0;
            float wj = (bj == 0) ? 2.0 : 1.0;
            float2 suv = uv + txl * float2(float(bj), float(bi)) * blur_amt;
            float2 csuv = clamp(suv, 0.0, 1.0);
            float3 sc = use_w2 ? gWork2.SampleLevel(gSamp, csuv, 0.0).rgb
                               : (use_w1 ? gWork1.SampleLevel(gSamp, csuv, 0.0).rgb : SceneColAt(suv));
            precise float3 scw = sc * (wi * wj);
            acc = acc + scw;
        }
    }
    return float4(saturate(ApplyFusedPointAndTail(acc * 0.0625, uv)), 1.0);
}

float4 PostBlurGaussPS(PostVSOut i) : SV_TARGET {
    float2 uv = i.uv;
    if (blur_gauss <= 0.001) {
        return float4(saturate(ApplyFusedPointAndTail(SceneColAt(uv), uv)), 1.0);
    }
    const float2 txl = float2(inv_w, inv_h);
    const bool use_w2 = (src_mode > 1.5);
    const bool use_w1 = (src_mode > 0.5) && !use_w2;
    precise float3 acc = float3(0.0, 0.0, 0.0);
    [unroll] for (int gy = -2; gy <= 2; ++gy) {
        [unroll] for (int gx = -2; gx <= 2; ++gx) {
            float2 suv = uv + txl * float2(float(gx), float(gy)) * blur_gauss;
            float2 csuv = clamp(suv, 0.0, 1.0);
            float3 sc = use_w2 ? gWork2.SampleLevel(gSamp, csuv, 0.0).rgb
                               : (use_w1 ? gWork1.SampleLevel(gSamp, csuv, 0.0).rgb : SceneColAt(suv));
            acc += sc;
        }
    }
    return float4(saturate(ApplyFusedPointAndTail(acc * 0.04, uv)), 1.0);
}

float4 PostBlurFocusPS(PostVSOut i) : SV_TARGET {
    float2 uv = i.uv;
    if (focus_tmax <= 0.001) {
        return float4(saturate(ApplyFusedPointAndTail(SceneColAt(uv), uv)), 1.0);
    }
    float2 sd = uv - 0.5;
    float sd2 = dot(sd, sd);
    const bool use_w2 = (src_mode > 1.5);
    const bool use_w1 = (src_mode > 0.5) && !use_w2;
    precise float3 acc = float3(0.0, 0.0, 0.0);
    float cnt = 0.0;
    [loop] for (int fk = 0; fk < 32; ++fk) {
        if (float(fk) >= focus_n) break;
        float ft = 0.1 * float(fk);
        if (ft > focus_tmax + 1e-5) break;
        float2 suv = uv + sd2 * sd * ft;
        float2 csuv = clamp(suv, 0.0, 1.0);
        float3 sc = use_w2 ? gWork2.SampleLevel(gSamp, csuv, 0.0).rgb
                           : (use_w1 ? gWork1.SampleLevel(gSamp, csuv, 0.0).rgb : SceneColAt(suv));
        acc += sc;
        cnt += 1.0;
    }
    return float4(saturate(ApplyFusedPointAndTail(acc / max(cnt, 1.0), uv)), 1.0);
}

float4 PostVhsPS(PostVSOut i) : SV_TARGET {
    float2 uv = i.uv;
    float3 col = SceneColAt(uv);
    if (vh_on > 1.5) {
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
        float T   = time_sec;
        float2 vres = float2(382.0, 576.0);
        float2 vq   = (floor(uv * vres) + 0.5) / vres;
        float2 vv = float2(vq.x, 1.0 - vq.y);
        float TRK = vhs;
        float CTR = 0.0;

        float R  = VhsHash(dot(float2(20.0 * T, 20.0 * T), float2(12.9898, 78.233)));
        float tA = saturate((vv.y - 15.0 * R) * 33.333336);
        float tB = saturate((vv.y - (15.0 * R + 0.06)) * 33.333328);
        float msk = tA * tA * (3.0 - 2.0 * tA) - tB * tB * (3.0 - 2.0 * tB);

        float xs0 = (vv.y - 0.05) * sin(512.0 * vv.y + 12.0 * T);
        float x0  = (vv.y < 0.025) ? (vv.x + xs0) : vv.x;
        float x1  = (vv.y < 0.015) ? ((vv.y - 0.05) * sin(512.0 * vv.y + 64.0 * T) + x0) : x0;
        float x2  = msk * (sin(150.0 * vv.y + 48.0 * T) * 0.015625) + x1;
        float x3  = 1.0 - x2;

        float py  = floor(vv.y * 288.0);
        float pr  = py * 0.003472;
        float R2  = VhsHash(dot(float2(0.4 * T, pr), float2(12.9898, 78.233)));
        float R3  = VhsHash(dot(float2(0.013 * T, py * 0.001458), float2(12.9898, 78.233)));
        float xd  = (0.004 * R3 + 0.005 * cos(R2)) * x3 + x2;
        float qx  = floor(xd * 52.0) * 0.019231;

        float sn  = sin(pr), cs = cos(pr);
        float nz  = 0.5 * (max(sin(64.0 * T + 0.083333 * py), 0.0)
                         + max(sin(16.0 * T + 0.048611 * py), 0.0)) + 0.5;
        float r4x = sn * 0.007812;
        float sx  = (sn * 0.007812 - 0.01) * r4x + qx;
        float sy  = (cs * r4x) * r4x + pr;

        float3 c0  = SceneColAt(float2(sx, 1.0 - sy));
        float  mU  = 0.436 * c0.b - (0.147 * c0.r + 0.289 * c0.g);
        float  mV  = 0.615 * c0.r - 0.515 * c0.g - 0.100 * c0.b;
        float  nzU = nz * mU, nzV = nz * mV;

        float3 c2  = clamp(SceneColAt(float2(xd, 1.0 - vv.y)), 0.08, 0.95);
        float  lum = dot(c2, float3(0.299, 0.587, 0.114));
        float  ny  = lum - 0.395 * nzU;
        float  cA  = clamp(nzV * 1.14 + lum, 0.08, 0.95);
        float  cB  = clamp(ny - 0.581 * nzV, 0.08, 0.95);
        float  cC  = clamp(nzU * 2.032 + lum, 0.08, 0.95);

        float r2xr = floor(VhsSgnFrac(30.0 * T) * 8.0);
        float r2yr = floor(VhsSgnFrac(3.75 * T) * 8.0);
        float2 t1uv = float2(frac(vv.x * 0.125 + r2xr * 0.125),
                             frac(vv.y * 0.125 + (1.0 - r2yr * 0.125)));
        float3 ntex = gVhs1.SampleLevel(gNoiseSamp, float2(t1uv.x, 1.0 - t1uv.y), 0.0).rgb;

        float3 kA  = float3(cA * 2.1 * ntex.r, cB * 2.1 * ntex.g, cC * 2.1 * ntex.b);
        float3 inv = 1.0 - ntex;
        float3 kB  = 1.0 - 2.0 * float3(1.0 - 1.05 * cA, 1.0 - 1.05 * cB, 1.0 - 1.05 * cC) * inv;
        float3 bnd = float3((cA < 0.476191) ? kA.r : kB.r,
                            (cB < 0.476191) ? kA.g : kB.g,
                            (cC < 0.476191) ? kA.b : kB.b);

        float2 t2uv = float2(t1uv.x, frac((1.0 - r2yr * 0.125) + (1.0 - vv.y * 0.125)));
        float3 v2   = gVhs2.SampleLevel(gNoiseSamp, float2(t2uv.x, 1.0 - t2uv.y), 0.0).rgb;
        col = saturate((1.0 - vv.y) * TRK * v2 + bnd);
    }
    col = ApplyFusedPointAndTail(col, uv);
    return float4(saturate(col), 1.0);
}

// ---- 6.682 顺序链的"小身子"出口：常用滤镜段单跑，不再拖着巨型 PostPS ----
//   为什么值：PostPS 是 3200 行巨型 PS（fxc /Od、60+ 个分支块、寄存器压力极大）。实测一条
//   "只做一次 dot"的灰度趟也要 0.81 ms（1600×900 ≈ 2 Gpixel/s），换成十来行的独立 PS 只要 0.05 ms；
//   顺序链本来就是"一支滤镜一次 Blit"（每趟只开一支），天然适合按支单跑。
//   ⚠ 这里的算式必须与 PostPS 里对应块**逐字一致**（是复制，不是重写）。改任何一边都要同时改另一边，
//     并用 `--snap <谱> <时刻csv>` 固定时刻对拍 —— 用"第 N 帧"快照会误报（filmGrain 随 t 变）。
//   为什么是"复制"而不是抽成公共函数：抽函数要动 PostPS 本体（66 个 include 区域的字节等价性），
//   收益只是省重复；真正防止两边漂移的是固定时刻对拍 + 台账登记。
float4 PostSingleFilterPS(PostVSOut i) : SV_TARGET {
    uint op = asuint(gen_kind);
    float2 uv = i.uv;
    if (op == 9u) {
        if (abs(scroll_x) > 1e-6 || abs(scroll_y) > 1e-6)
            uv = float2(frac(uv.x + scroll_x), 1.0 - frac((1.0 - uv.y) + scroll_y));
        if (abs(tile_x - 1.0) > 0.002 || abs(tile_y - 1.0) > 0.002) {
            float2 t = float2(abs(tile_x) < 0.05 ? (tile_x < 0.0 ? -0.05 : 0.05) : tile_x,
                              abs(tile_y) < 0.05 ? (tile_y < 0.0 ? -0.05 : 0.05) : tile_y);
            float2 u_unity = float2(uv.x, 1.0 - uv.y);
            float2 r = frac(u_unity * t);
            uv = float2(r.x, 1.0 - r.y);
        }
        return float4(saturate(ApplyFusedPointAndTail(SceneColAt(uv), i.uv)), 1.0);
    }
    if (op == 5u) {
        if (abs(fisheye - 0.5) > 1e-6) {
            precise float2 d = uv - 0.5;
            precise float r = sqrt(dot(d, d));
            precise float t = fisheye - 0.5;
            precise float2 dir = d / max(r, 1e-6);
            if (abs(t) > 1e-6 && r >= 1e-6) {
                precise float ratio = 1.0;
                if (t > 0.0) {
                    precise float k1 = 4.442894 * t;
                    precise float num = tan(r * k1);
                    precise float den = tan(k1 * 0.5);
                    ratio = num / ((abs(den) < 1e-5) ? ((den < 0) ? -1e-5 : 1e-5) : den);
                } else {
                    precise float k1 = -44.42894 * t;
                    precise float k1b = -22.214468 * t;
                    precise float num = atan(r * k1);
                    precise float den = atan(k1b);
                    ratio = num / ((abs(den) < 1e-5) ? ((den < 0) ? -1e-5 : 1e-5) : den);
                }
                uv = 0.5 + dir * 0.5 * ratio;
            }
        }
        return float4(saturate(ApplyFusedPointAndTail(SceneColAt(uv), i.uv)), 1.0);
    }
    if (op == 4u) {
        return float4(saturate(ApplyFusedPointAndTail(SceneColAber(uv), uv)), 1.0);
    }
    // 6.683：Blur_Movie 半分辨率那一趟的"放大"（原版 Blit(1/ff 临时靶 → 全屏) 的默认双线性过滤）。
    //   只做一次 gBlur 采样（t1 = half_rt_），无其它算术。
    if (op == 15u) {
        return float4(saturate(ApplyFusedPointAndTail(gBlur.SampleLevel(gSamp, uv, 0.0).rgb, uv)), 1.0);
    }
    // 6.686：op16 = 把"这一趟的源"（SceneColAt 看到的那张，即链上上游）双线性降采样进半靶 half2。
    //   只采样一次、不做任何算术；写进 half2 之后，movie 支的 src_mode=3 才读得到半分辨率源。
    if (op == 16u) {
        return float4(SceneColAt(uv), 1.0);
    }
    if (op == 13u) {
        // Film_Grain：整幅 saturate(col + filmGrain(uv))（同 PostPS 的 Grain 段）
        float3 gc = SceneColAt(uv);
        if (abs(grain) > 0.001) gc = saturate(gc + filmGrain(uv));
        return float4(saturate(ApplyFusedPointAndTail(gc, uv)), 1.0);
    }
    float3 col = SceneColAt(uv);
    if (op == 1u) {
        if (contrast > 0.001) col = saturate((col - 0.5) * (1.0 + contrast) + 0.5);
    } else if (op == 2u) {
        if (abs(grayscale) > 0.0001) {
            float lum = dot(col, float3(0.222, 0.707, 0.071));
            col = col + (lum.xxx - col) * grayscale;
        }
    } else if (op == 3u) {
        float lum = dot(col, float3(0.222, 0.707, 0.071));
        // 方向必须是 lum - col（CameraFilterPackLegacy/Color_Sepia ps_4_0：add r1, -c, lum）
        col = col + sepia * (lum - col) + sepia * float3(0.437, 0.171, 0.078);
    } else if (op == 6u) {
        if (invert > 0.01) col = lerp(col, 1.0 - col, saturate(invert));
    } else if (op == 7u) {
        if (cbright_on > 0.5) col = saturate(cbright_val < 1.0 ? col * cbright_val : col + (cbright_val - 1.0));
    } else if (op == 8u) {
        if (cbleach_on > 0.5) {
            float3 bc = col;
            float bl = dot(float3(0.25, 0.65, 0.10), bc);
            float bk = saturate((bl - 0.45) * 10.0);
            float3 bs = 1.0 - 2.0 * (1.0 - bl) * (1.0 - bc);
            float3 bb = lerp(2.0 * bc * bl, bs, bk);
            col = saturate(bc * (1.0 - cbleach_val) + cbleach_val * bb);
        }
    }
    return float4(saturate(ApplyFusedPointAndTail(col, uv)), 1.0);
}

// 6.687：Blur_Movie 专用入口。整条链只有 movie 这一趟用它（render_post.inl 的 movie_half 分支第 ② 步）。
float4 PostMoviePS(PostVSOut i) : SV_TARGET {
    if (src_mode > 2.5 && !(fmod(ws_flags, 8.0) > 3.5)) {
        precise float3 acc = float3(0.0, 0.0, 0.0);
        precise float3 wsumc = float3(0.0, 0.0, 0.0);
        float gain = blur_gain;
        float2 uv = i.uv;
        [loop] for (int ii = -5; ii < 5; ++ii) {
            [unroll] for (int jj = -5; jj < 5; ++jj) {
                float2 off = float2(float(ii + jj) * blur_tex_x, float(ii - jj) * blur_tex_y) * blur_step;
                float2 suv = clamp(uv + off, float2(0.0, 0.0), float2(1.0, 1.0));
                float3 c = gHalf2.SampleLevel(gSamp, suv, 0.0).rgb;
                precise float3 c2 = c * c;
                precise float3 c3 = c2 * c;
                precise float3 cg = c3 * gain;
                precise float3 w = cg + 1.0;
                precise float3 cw = c * w;
                acc = acc + cw;
                wsumc = wsumc + w;
            }
        }
        return float4(acc / max(wsumc, float3(1e-4, 1e-4, 1e-4)), 1.0);
    }
    return float4(BlurMovieCore(i.uv), 1.0);
}
)HLSL"
