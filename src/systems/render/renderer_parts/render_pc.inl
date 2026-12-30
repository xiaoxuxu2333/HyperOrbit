// renderer_parts/render_pc.inl — build_pc_impl（仅由 renderer_record.cpp 引入）
static PostConstants build_pc_impl(
    const D3D12Renderer::FrameCtx& c, const VfxPostScalars& v, float copy_mode_in, bool use_half,
    const HudStats& hud, const CameraState& cam, const CameraState& pmb, double mb_psize,
    int width, int height, UINT bloom_tw, UINT bloom_th, ID3D12Resource* bloom_rt, bool mb_prev_valid,
    double prev_shx, double prev_shy)
{
    static const bool kForceGray = EngineConfig::get().raw("HYPERORBIT_FORCEGRAY") != nullptr;
    static const bool kNoTar = EngineConfig::get().raw("HYPERORBIT_NOTAR") != nullptr;
    static const bool kNoTvh = EngineConfig::get().raw("HYPERORBIT_NOTVH") != nullptr;
    static const char* kTvqFadeEnv = std::getenv("HYPERORBIT_TVQ_FADE");
    static const bool kNoDd2 = EngineConfig::get().raw("HYPERORBIT_NODD2") != nullptr;
    static const bool kFdbg = EngineConfig::get().raw("HYPERORBIT_FDBG") != nullptr;
    static const bool kNoCnoise = EngineConfig::get().raw("HYPERORBIT_NOCNOISE") != nullptr;
    static const char* kHueTEnv = EngineConfig::get().raw("HYPERORBIT_HUET");
    static const bool kNoBloomRt = EngineConfig::get().raw("HYPERORBIT_NOBLOOMRT") != nullptr;
    static const char* kBloomLegEnv = EngineConfig::get().raw("HYPERORBIT_BLOOM_LEGACY");
    static const char* kBloomLargeEnv = EngineConfig::get().raw("HYPERORBIT_BLOOMLARGE");
    static const char* kBloomBlendEnv = EngineConfig::get().raw("HYPERORBIT_BLOOMBLEND");
    static const bool kNoGlow = EngineConfig::get().raw("HYPERORBIT_NOGLOW") != nullptr;
    static const char* kShowBloomEnv = EngineConfig::get().raw("HYPERORBIT_SHOWBLOOM");
    static const bool kFsum = EngineConfig::get().raw("HYPERORBIT_FSUM") != nullptr;
    static const bool kNoChroma = EngineConfig::get().raw("HYPERORBIT_NOCHROMA") != nullptr;
    static const char* kChromaScaleEnv = EngineConfig::get().raw("HYPERORBIT_CHROMASCALE");
    static const bool kNoTv = std::getenv("HYPERORBIT_NOTV") != nullptr;
    static const char* kNoMaskEnv = EngineConfig::get().raw("HYPERORBIT_NOMASK");
    static const char* kNoArcadeEnv = EngineConfig::get().raw("HYPERORBIT_NOARCADE");
    static const bool kNoBlur = EngineConfig::get().raw("HYPERORBIT_NOBLUR") != nullptr;
    static const char* kBlurStepEnv = EngineConfig::get().raw("HYPERORBIT_BLURSTEP");
    static const bool kMbDbg = EngineConfig::get().raw("HYPERORBIT_MBDBG") != nullptr;
    static const bool kDecoList = EngineConfig::get().raw("HYPERORBIT_DECOLIST") != nullptr;
    static const bool kDecoDbg = EngineConfig::get().raw("HYPERORBIT_DECODBG") != nullptr;
    const auto& fc = c.fc;
    PostConstants pc{};
    pc.time_sec = static_cast<float>(hud.eff_wall_sec());
    if (const char* lt_env = std::getenv("HYPERORBIT_LOCK_TIMEX"); lt_env && *lt_env) {
        double t0 = 0.0, tx0 = 0.0, rate = 1.0;
        if (std::sscanf(lt_env, "%lf:%lf:%lf", &t0, &tx0, &rate) >= 2) {
            double locked = tx0 + (hud.time_sec - t0) * rate;
            if (locked > 100.0) locked = std::fmod(locked, 100.0);
            if (locked < 0.0) locked = 0.0;
            pc.time_sec = static_cast<float>(locked);
        }
    }
    pc.inv_w = fc.inv_w;
    pc.inv_h = fc.inv_h;
    // 6.62 调试：bloom 强度增益反解开关（默认 1.0，只用于确定原版等效 w）
    static const float kBloomGain = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_BLOOMGAIN");
        return s ? std::strtof(s, nullptr) : 1.0f;
    }();
    pc.bloom_int = v.bloom_intensity * kBloomGain;
    pc.bloom_r = v.bloom_color[0];
    pc.bloom_g = v.bloom_color[1];
    pc.bloom_b = v.bloom_color[2];
    pc.tile_x = v.screen_tile_x;
    pc.tile_y = v.screen_tile_y;
    pc.grayscale    = v.filter_val[static_cast<size_t>(FilterType::Grayscale)];
    if (kForceGray) pc.grayscale = 1.0f;
    pc.sepia        = v.filter_val[static_cast<size_t>(FilterType::Sepia)];
    pc.invert       = v.filter_val[static_cast<size_t>(FilterType::Invert)];
    pc.contrast     = v.filter_val[static_cast<size_t>(FilterType::Contrast)];
    pc.posterize    = v.filter_val[static_cast<size_t>(FilterType::Posterize)];
    pc.aberration   = v.filter_val[static_cast<size_t>(FilterType::Aberration)];
    pc.blur         = v.filter_val[static_cast<size_t>(FilterType::Blur)];
    // 6.354：Legacy Blur 家族三支各走各的公式（不再共用一个 8+8 点近似）
    //   Blur_Blurry      : Amount = 2*fIntensity（ffxSetFilterPlus.cs case Filter.Blur）⇒ 采样步长 px
    //   Blur_GaussianBlur: Size   = fIntensity（组件字段实测 0.000/0.500/1.000）⇒ 像素步长
    //   Blur_Focus       : IL 真值（bfocus_il.txt:91-102）_Size 上材质前做
    //                      q = Mathf.Round(_Size/0.2)*0.2（银行家舍入）⇒ taps = q/0.2 = round(5*fI)
    //                      不是 ceil；I=50 (Mathf.Round(2.5)=2) ⇒ taps=2、位移上限 0.1*(taps-1)
    pc.blur_amt     = 2.0f * pc.blur;
    pc.blur_gauss   = v.filter_val[static_cast<size_t>(FilterType::BlurGaussian)];
    {
        float fz = v.filter_val[static_cast<size_t>(FilterType::BlurFocus)];
        int taps = static_cast<int>(std::nearbyint(fz * 5.0f));
        if (taps < 1) taps = 1;
        if (taps > 32) taps = 32;
        pc.focus_n    = static_cast<float>(taps);
        pc.focus_tmax = 0.1f * static_cast<float>(taps - 1);
    }
    // 6.356：Sharpen / Compression（真值 temp\evidence\shaders\{sharpen_sharpen,tv_compressionfx}_1.asm）
    //   Sharpen 段 _filters.txt 三点：Value 恒 4.000、Value2 = 0.000/0.500/1.000（= fIntensity）
    pc.sharpen_on  = v.sharpen_on ? 1.0f : 0.0f;
    pc.sharpen_amt = 4.0f;
    pc.sharpen_off = v.sharpen_off;
    pc.comp_on     = v.comp_on ? 1.0f : 0.0f;
    pc.comp_par    = v.filter_val[static_cast<size_t>(FilterType::Compression)];
    pc.comp_time   = v.comp_time;
    // 6.395：legacy 两支（Funk / EightiesTV=TV_80）—— 只有开关 + _TimeX
    pc.funk_on     = v.funk_on ? 1.0f : 0.0f;
    pc.funk_time   = v.funk_time;
    pc.e80_on      = v.e80_on ? 1.0f : 0.0f;
    pc.e80_time    = v.e80_time;
    // 6.576：FiftiesTV（TV_50）
    pc.f50_on      = v.f50_on ? 1.0f : 0.0f;
    pc.f50_time    = v.f50_time;
    pc.f50_fade    = v.f50_fade;
    // 6.577：HexagonBlack（FX_Hexagon_Black）
    pc.hb_on       = v.hb_on ? 1.0f : 0.0f;
    pc.hb_value    = v.hb_value;
    // 6.579：OilPaint（Pixelisation_OilPaint）
    pc.oil_on      = v.oil_on ? 1.0f : 0.0f;
    pc.oil_value   = v.oil_value;
    // 6.582：SuperDot（FX_superDot）—— 只有开关
    pc.sdot_on     = v.sdot_on ? 1.0f : 0.0f;
    // 6.583：Weird3D（TV_Video3D）—— 只有开关
    pc.w3d_on      = v.w3d_on ? 1.0f : 0.0f;
    // 6.398：Colors_Brightness（单参数 B）
    pc.cbright_on  = v.cbright_on ? 1.0f : 0.0f;
    pc.cbright_val = v.cbright_val;
    // 6.399：Colors_BleachBypass（单参数 V）
    pc.cbleach_on  = v.cbleach_on ? 1.0f : 0.0f;
    pc.cbleach_val = v.cbleach_val;
    // 6.402：Color_Noise（单参数 _Noise，可负；组件值 = 百分比/100）
    // 6.405：TV_Artefact
    pc.tar_on    = v.tar_on ? 1.0f : 0.0f;
    if (kNoTar) pc.tar_on = 0.0f;   // 调试：跳过 TV_Artefact（已验证 68s 原版 en=False）
    pc.tar_fade  = v.tar_fade;
    pc.tar_color = v.tar_color;
    pc.tar_para  = v.tar_para;
    pc.tar_noise = v.tar_noise;
    pc.tar_time  = v.tar_time;
    // 6.406：TV_Chromatical
    pc.ctv_on    = v.ctv_on ? 1.0f : 0.0f;
    pc.ctv_fade  = v.ctv_fade;
    pc.ctv_inten = v.ctv_inten;
    pc.ctv_speed = v.ctv_speed;
    pc.ctv_time  = v.ctv_time;
    // 6.407：TV_Distorted
    pc.tvd_on   = v.tvd_on ? 1.0f : 0.0f;
    pc.tvd_dist = v.tvd_dist;
    pc.tvd_rgb  = v.tvd_rgb;
    pc.tvd_time = v.tvd_time;
    // 6.408：FX_Glitch2
    pc.gl2_on  = v.gl2_on ? 1.0f : 0.0f;
    pc.gl2_amt = v.gl2_amt;
    // 6.409：Distortion_Dream
    pc.dd_on   = v.dd_on ? 1.0f : 0.0f;
    pc.dd_dist = v.dd_dist;
    pc.dd_time = v.dd_time;
    // 6.410：TV_VHS（字段前缀 tvh_，与 Real_VHS 的 vhs_ 区分）
    pc.tvh_on    = v.tvh_on ? 1.0f : 0.0f;
    if (kNoTvh) pc.tvh_on = 0.0f;   // 6.534 调试：跳过 TV_VHS（与 NODD2 对称，用于 on/off 求差）
    pc.tvh_cryp  = v.tvh_cryp;
    pc.tvh_para  = v.tvh_para;
    pc.tvh_cali  = v.tvh_cali;
    pc.tvh_white = v.tvh_white;
    pc.tvh_time  = v.tvh_time;
    // 6.413：TV_Noise
    pc.tvq_on   = v.tvq_on ? 1.0f : 0.0f;
    pc.tvq_fade = v.tvq_fade;
    if (kTvqFadeEnv) pc.tvq_fade = static_cast<float>(std::atof(kTvqFadeEnv));
    pc.tvq_time = v.tvq_time;
    // 6.412：Dream2
    pc.dd2_on    = v.dd2_on ? 1.0f : 0.0f;
    if (kNoDd2) pc.dd2_on = 0.0f;   // 调试：跳过 Distortion_Dream2
    pc.dd2_dist  = v.dd2_dist;
    pc.dd2_speed = v.dd2_speed;
    pc.dd2_time  = v.dd2_time;
    // 6.411：Distortion_Flag
    pc.dfg_on   = v.dfg_on ? 1.0f : 0.0f;
    pc.dfg_dist = v.dfg_dist;
    pc.dfg_time = v.dfg_time;
    if (kFdbg)
        std::fprintf(stderr, "[Ctvq] t=%.3f on=%.0f fade=%.4f time=%.2f\n",
                     hud.time_sec, static_cast<double>(pc.tvq_on), static_cast<double>(pc.tvq_fade),
                     static_cast<double>(pc.tvq_time));
    if (kFdbg)
        std::fprintf(stderr, "[Cdd2] t=%.3f on=%.0f dist=%.3f speed=%.3f time=%.2f\n",
                     hud.time_sec, static_cast<double>(pc.dd2_on), static_cast<double>(pc.dd2_dist),
                     static_cast<double>(pc.dd2_speed), static_cast<double>(pc.dd2_time));
    if (kFdbg)
        std::fprintf(stderr, "[Cdfg] t=%.3f on=%.0f dist=%.3f time=%.3f\n",
                     hud.time_sec, static_cast<double>(pc.dfg_on),
                     static_cast<double>(pc.dfg_dist), static_cast<double>(pc.dfg_time));
    if (kFdbg)
        std::fprintf(stderr, "[Ctvh] t=%.3f on=%.0f cryp=%.2f para=%.2f cali=%.2f white=%.2f time=%.2f\n",
                     hud.time_sec, static_cast<double>(pc.tvh_on), static_cast<double>(pc.tvh_cryp),
                     static_cast<double>(pc.tvh_para), static_cast<double>(pc.tvh_cali),
                     static_cast<double>(pc.tvh_white), static_cast<double>(pc.tvh_time));
    if (kFdbg)
        std::fprintf(stderr, "[Cgl2] t=%.3f on=%.0f amt=%.2f\n",
                     hud.time_sec, static_cast<double>(pc.gl2_on), static_cast<double>(pc.gl2_amt));
    if (kFdbg)
        std::fprintf(stderr, "[Ctvd] t=%.3f on=%.0f d=%.2f rgb=%.3f tx=%.3f\n",
                     hud.time_sec, static_cast<double>(pc.tvd_on),
                     static_cast<double>(pc.tvd_dist), static_cast<double>(pc.tvd_rgb),
                     static_cast<double>(pc.tvd_time));
    if (kFdbg)
        std::fprintf(stderr, "[Cctv] t=%.3f on=%.0f fade=%.2f int=%.2f spd=%.2f tx=%.3f\n",
                     hud.time_sec, static_cast<double>(pc.ctv_on),
                     static_cast<double>(pc.ctv_fade), static_cast<double>(pc.ctv_inten),
                     static_cast<double>(pc.ctv_speed), static_cast<double>(pc.ctv_time));
    if (kFdbg)
        std::fprintf(stderr, "[Carto] t=%.3f on=%.0f fade=%.2f col=%.2f para=%.2f noise=%.2f tx=%.3f\n",
                     hud.time_sec, static_cast<double>(pc.tar_on),
                     static_cast<double>(pc.tar_fade), static_cast<double>(pc.tar_color),
                     static_cast<double>(pc.tar_para), static_cast<double>(pc.tar_noise),
                     static_cast<double>(pc.tar_time));
    // 6.404：Blur_Noise
    pc.bnoise_on    = v.bnoise_on ? 1.0f : 0.0f;
    pc.bnoise_level = v.bnoise_level;
    pc.bnoise_lx    = v.bnoise_lx;
    pc.bnoise_ly    = v.bnoise_ly;
    pc.bnoise_time  = v.bnoise_time;
    if (kFdbg)
        std::fprintf(stderr, "[Cbn] t=%.3f on=%.0f lv=%.1f d=(%.1f,%.1f) tx=%.3f\n",
                     hud.time_sec, static_cast<double>(pc.bnoise_on),
                     static_cast<double>(pc.bnoise_level),
                     static_cast<double>(pc.bnoise_lx), static_cast<double>(pc.bnoise_ly),
                     static_cast<double>(pc.bnoise_time));
    // 6.403：Blur_Dithering2x2
    pc.cdith_on    = v.cdith_on ? 1.0f : 0.0f;
    pc.cdith_level = v.cdith_level;
    pc.cdith_lx    = v.cdith_lx;
    pc.cdith_ly    = v.cdith_ly;
    if (kFdbg)
        std::fprintf(stderr, "[Cdith] t=%.3f on=%.0f lv=%.1f d=(%.1f,%.1f)\n",
                     hud.time_sec, static_cast<double>(pc.cdith_on),
                     static_cast<double>(pc.cdith_level),
                     static_cast<double>(pc.cdith_lx), static_cast<double>(pc.cdith_ly));
    pc.cnoise_on  = v.cnoise_on ? 1.0f : 0.0f;
    if (kNoCnoise) pc.cnoise_on = 0.0f;   // 调试：跳过 Color_Noise
    pc.cnoise_val = v.cnoise_val;
    if (kFdbg)
        std::fprintf(stderr, "[Cnoise] t=%.3f on=%.0f raw=%.1f v=%.4f\n",
                     hud.time_sec, static_cast<double>(pc.cnoise_on),
                     static_cast<double>(v.cnoise_val), static_cast<double>(pc.cnoise_val));
    pc.neon_on     = v.neon_on ? (1000.0f + std::max(0.001f, v.filter_val[static_cast<size_t>(FilterType::Neon)])) : 0.0f;
    pc.led_on      = v.led_on ? std::clamp(v.filter_val[static_cast<size_t>(FilterType::LED)], 0.0f, 1.0f) : 0.0f;
    pc.led_size    = v.led_size;
    pc.led_time    = v.led_time;
    // 6.362：Blizzard —— 不看 fIntensity（原版三个字段恒 1.0），只有开关与 _TimeX
    pc.bliz_on     = v.bliz_on ? 1.0f : 0.0f;
    pc.bliz_time   = v.bliz_time;
    pc.bliz_scale  = v.bliz_scale;
    // 6.364：Rain —— 只有 K 随强度；其余 7 个字段是原版 .ctor 默认值（台账 6.364.4/6.364.5）
    pc.rain_on        = v.rain_on ? 1.0f : 0.0f;
    pc.rain_intensity = v.rain_intensity;
    pc.rain_a         = v.rain_a;
    // 6.370：Static(Noise_TV)：out = lerp(src, noise(uv + _TimeX*(10,0.5)), _Value=fI)
    pc.static_on      = v.static_on ? 1.0f : 0.0f;
    pc.static_fade    = v.filter_val[static_cast<size_t>(FilterType::Static)];
    pc.static_time    = v.static_time;
    // 6.372：Real_VHS（live DXBC temp\rdc\vhs_live.asm）。CB 里 cb0[2].x = amt = 0.212 × (intensity/100)
    //   只在最后一项 (1-uv.y)·amt·tex(VHS2) 上起作用；位移 / 52 格错位 / YIQ 色差都不看 amt
    //   ⇒ 「强度 0 不是关」是 shader 内生的，不需要额外开关。
    pc.vhs          = (v.vhs_vintage ? 1.0f : 0.212f) * v.filter_val[static_cast<size_t>(FilterType::VHS)];
    pc.vh_on        = v.vhs_on ? (v.vhs_vintage ? 2.0f : 1.0f) : 0.0f;
    // 6.378：Colors_RgbClamp —— 8 个上下限（vfx 侧已 /100）+ 开关
    pc.rgbc_on = v.rgbc_on ? 1.0f : 0.0f;
    pc.rgbc_r0 = v.rgbc_r0; pc.rgbc_r1 = v.rgbc_r1;
    pc.rgbc_g0 = v.rgbc_g0; pc.rgbc_g1 = v.rgbc_g1;
    pc.rgbc_b0 = v.rgbc_b0; pc.rgbc_b1 = v.rgbc_b1;
    pc.rgbc_s0 = v.rgbc_s0; pc.rgbc_s1 = v.rgbc_s1;
    // 6.379：EXTRA_Rotation —— er1.asm 读 cb0[2].y/z/w = (-Rotation, PositionX, PositionY)
    pc.er_on  = v.er_on ? 1.0f : 0.0f;
    pc.er_deg = v.er_deg;
    pc.er_px  = v.er_px;
    pc.er_py  = v.er_py;
    pc.er_plane = static_cast<float>(v.er_plane);
    pc.edge_amp_r = v.edge_amp_r;
    pc.edge_amp_g = v.edge_amp_g;
    pc.edge_amp_b = v.edge_amp_b;
    pc.sc_alpha = v.sc_alpha;
    // 6.380-6.382
    pc.diss_on = v.diss_on ? 1.0f : 0.0f;
    pc.diss_val = v.diss_val;
    pc.fc_on = v.fc_on ? 1.0f : 0.0f;
    pc.fc_rr = v.fc_rr; pc.fc_rg = v.fc_rg; pc.fc_rb = v.fc_rb;
    pc.fc_gr = v.fc_gr; pc.fc_gg = v.fc_gg; pc.fc_gb = v.fc_gb;
    pc.fc_br = v.fc_br; pc.fc_bg = v.fc_bg; pc.fc_bb = v.fc_bb;
    pc.fc_cr = v.fc_cr; pc.fc_cg = v.fc_cg; pc.fc_cb = v.fc_cb;
    pc.eg_on = v.eg_on ? 1.0f : 0.0f;
    pc.eg_switch = v.eg_switch;
    pc.eg_fade = v.eg_fade;
    pc.waves_time = v.waves_time;   // 6.386: Waves 的 _TimeX
    // 6.393：LightWater（CameraFilterPack_Light_Water2，cb0[2].x=_TimeX / y=Speed / z=Speed_X / w=Speed_Y，
    //   cb0[3].x=Intensity）。Speed 三兄弟是 .ctor 默认 0.2/0.2/0.3，SetFilter 不写。
    pc.lw_on = v.lw_on ? 1.0f : 0.0f;
    pc.lw_inten = v.lw_inten;
    pc.lwater_time = v.lwater_time;
    // 6.749：FX_Glitch1 —— glitch 位即 _Value（恒 6.0），glitch_time 即 _TimeX（动态）
    pc.glitch       = v.glitch_on ? v.filter_val[static_cast<size_t>(FilterType::Glitch)] : 0.0f;
    pc.glitch_time  = v.glitch_time;
    pc.tvn_tex_sel  = v.tvnoise_tex_sel;
    pc.fisheye      = v.filter_val[static_cast<size_t>(FilterType::Fisheye)];
    pc.waves        = v.filter_val[static_cast<size_t>(FilterType::Waves)];
    pc.pixelate     = v.filter_val[static_cast<size_t>(FilterType::Pixelate)];
    pc.grain        = v.filter_val[static_cast<size_t>(FilterType::Grain)];
    pc.ws_flags     = v.filter_val[static_cast<size_t>(FilterType::WideScreenH)]
                    + (v.ws_v_on ? 2.0f : 0.0f) + (use_half ? 4.0f : 0.0f)
                    + (v.sc_on ? 256.0f : 0.0f)   // 6.375：bit8 = AAA_SuperComputer 开关
                    + (v.edge_edge_on ? 512.0f : 0.0f)   // 6.376：bit9 = Edge_Edge_filter 开关
                    + (v.cs_on ? (1024.0f + static_cast<float>(v.cs_mode) * 1048576.0f) : 0.0f);   // 6.376：bit10 = Color_Switching 开关，bits20..23 = 模式
    {
        // 2026-12-17：高位用 +1 偏移表示「组件启用」——原版 fade=0/dist=0 时画面仍变 (0,0,b)
        //   （shader 里 0/0=NaN 写 UNORM 归 0），所以不能用 fade>0 当启用判据。
        uint32_t mf = v.mars_on ? (static_cast<uint32_t>(std::clamp(v.mars_fade, 0.0f, 10.0f) * 1000.0f + 0.5f) + 1u) : 0u;
        uint32_t md = static_cast<uint32_t>(std::clamp(v.mars_dist, 0.0f, 10.0f) * 1000.0f + 0.5f);
        uint32_t mp = ((mf & 0xFFFFu) << 16) | (md & 0xFFFFu);
        std::memcpy(&pc.mars_pack, &mp, sizeof(float));
    }
    pc.vignette     = v.filter_val[static_cast<size_t>(FilterType::Vignette)];
    // HueRotate 的 _TimeX*_Speed 是弧度角，由 CPU 侧乘好（hue_time 从启用时刻累加）
    pc.hue_rotate   = v.filter_val[static_cast<size_t>(FilterType::HueRotate)] * v.hue_time;
    // 调试：HYPERORBIT_HUET=<弧度> 直接覆盖角度，用来反解原版某一帧的相位
    if (kHueTEnv) pc.hue_rotate = static_cast<float>(std::atof(kHueTEnv));
    pc.bloom_thresh = v.bloom_threshold;
    pc.bloom_tex_x = bloom_tw ? (1.0f / static_cast<float>(bloom_tw)) : 0.0f;
    pc.bloom_tex_y = bloom_th ? (1.0f / static_cast<float>(bloom_th)) : 0.0f;
    pc.bloom_on = (v.bloom_intensity > 0.02f) && (bloom_rt != nullptr) &&
                  (bloom_tw > 1 && bloom_th > 1) && !kNoBloomRt ? 1.0f : 0.0f;
    // 6.532：VideoBloom 多级合流 + 模糊链。回退开关 HYPERORBIT_BLOOM_LEGACY=1 走旧单靶近似。
    //   blend_mode / lrg_w / frac_cur / spread / src_sel 由 render_post 的链内逐趟覆盖。
    {
        const char* bl = kBloomLegEnv;
        pc.bloom_legacy = (bl != nullptr && bl[0] == '1') ? 1.0f : 0.0f;
        // 谱面 BloomEvent 没有 LargeAmount / BlendMode 字段（chart.h:415-424），
        //   这里按 IL 默认（LargeAmount=0、BlendMode=Add）落码，另留两个调试口：
        //   HYPERORBIT_BLOOMLARGE=<LargeAmount> 启用 D 链、HYPERORBIT_BLOOMBLEND=1 走 Screen(pass4)。
        const char* la = kBloomLargeEnv;
        const float large_amt = la ? static_cast<float>(std::atof(la)) : 0.0f;
        const char* bm = kBloomBlendEnv;
        pc.bloom_blend_mode = (bm != nullptr && bm[0] == '1') ? 1.0f : 0.0f;
        pc.bloom_lrg_w = 0.5f * pc.bloom_int * large_amt;   // 0.5·Master·LargeAmount
        pc.bloom_frac_cur = 0.0f;
        pc.bloom_spread_x = 0.0f;
        pc.bloom_spread_y = 0.0f;
        pc.bloom_spread_z = 0.0f;
        pc.bloom_spread_w = 0.0f;
        pc.bloom_src_sel = 0.0f;
    }
    {
        // Glow（HORB0038）：UV 偏移 = _Amount / _ScreenParams.x
        //   真值（RenderDoc CB 实测，6.400）：pass3/pass0/pass2 的 `div r1.y, cb0[2].y, cb1[6].x`
        //   中 cb1[6] = (1920, 1080, 1.00052, 1.00093) = Unity _ScreenParams，**分母是全屏宽**；
        //   cb0[2].y = 20 / 40（= 谱面 Amount 2000/100，第二轮 SetFloat(_Amount, Amount*2) ⇒ 40）。
        //   ⇒ off = (amount/100)/屏宽，不是 amount*FastFilter/屏宽（旧式大了 400 倍，靠 clamp 蒙对）。
        bool use_color = v.glow_color_on;
        bool use_plain = v.glow_on;
        float sw = static_cast<float>(width);
        pc.glow_on = (use_color || use_plain) ? 1.0f : 0.0f;
        if (kNoGlow) pc.glow_on = 0.0f;
        // 6.245：原版 Glow_Glow 与 Glow_Glow_Color 是两个独立组件，各跑一遍自己的 blit 链后**相加**。
        //   我方 CB 只剩 63 DWORD 预算，开不了第二组常量，所以先用「等半径近似」：
        //   强度取两者之和（radius 用 color 那组，实测两者的 Amount 在 clamp 后都 >>1 UV，等价于边界色）。
        // 6.245：试过「Glow_Glow + Glow_Glow_Color 强度相加」，同一帧 86.708 逐字节无变化
        //   （mask 在该帧几乎为 0，见台账 6.245），先回退到只用 color 那组，等 mask 口径定案再合。
        float sum_int = (use_color ? v.glow_color_int : 0.0f)
                      + (use_plain ? std::max(0.0f, v.glow_int) : 0.0f);
        pc.glow_off = (sw > 1.0f)
            ? (((use_color ? v.glow_color_amount : v.glow_amount) / 100.0f) / sw)
            : 0.0f;
        // 6.401：mask 偏移的分母不同 —— Glow_Glow（无 Color）的 pass3 是
        //   `div r0.x, cb0[2].y, cb1[6].y`（glowplain_04.asm），分母 = **屏高 1080**；
        //   Color 版是 `.x`（屏宽）。blur 的 pass0/pass2 两者都是 `.x`。
        {
            float sh2 = static_cast<float>(height);
            float mo = 0.0f;
            if (use_color) mo = (sw > 1.0f) ? (v.glow_color_amount / 100.0f) / sw : 0.0f;
            else if (use_plain) mo = (sh2 > 1.0f) ? (v.glow_amount / 100.0f) / sh2 : 0.0f;
            pc.glow_moff = mo;
        }
        pc.glow_thr = (use_color ? v.glow_color_thr : v.glow_thr) / 100.0f;
        pc.glow_prec = (use_color ? v.glow_color_prec : v.glow_prec) / 100.0f;
        pc.glow_int = sum_int / 100.0f;
        pc.glow_r = use_color ? v.glow_color_rgb[0] : 1.0f;
        pc.glow_g = use_color ? v.glow_color_rgb[1] : 1.0f;
        pc.glow_b = use_color ? v.glow_color_rgb[2] : 1.0f;
        if (kFdbg) {
            std::fprintf(stderr, "[Cglow] t=%.3f on=%.0f col=%d on_c=%d amt=%.1f off=%.6f moff=%.6f thr=%.4f prec=%.4f int=%.4f rgb=%.2f,%.2f,%.2f\n",
                         hud.time_sec, static_cast<double>(pc.glow_on),
                         static_cast<int>(use_plain), static_cast<int>(use_color),
                         static_cast<double>(v.glow_color_amount),
                         static_cast<double>(pc.glow_off), static_cast<double>(pc.glow_moff),
                         static_cast<double>(pc.glow_thr),
                         static_cast<double>(pc.glow_prec), static_cast<double>(pc.glow_int),
                         static_cast<double>(pc.glow_r), static_cast<double>(pc.glow_g), static_cast<double>(pc.glow_b));
        }
    }
    {
        pc.arcade_on = v.arcade_on_leg ? (v.arcade_on_adv ? 3.0f : 1.0f)
                                       : (v.arcade_on_adv ? 2.0f : 0.0f);
        // 6.205：实验用缩放（默认 1.0）。实测原版场亮 ≈ 我方的 0.64（中心）/0.35~0.50（边缘），
    //   先用 HYPERORBIT_ARCSCALE 把整体幅度对齐，再解 cb0[4] 的映射做边缘项。
    {
        static const float kArcScale = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_ARCSCALE");
            // 6.251：默认 1.0。0.56 是 6.243 之前「arcade 跑在线性空间」时代用来压亮度的补偿；
            //   6.250 定案 gamma 空间后，全额 d 才与原版同亮（86.708 y=150 实测 R=6.8 vs 原版 7）。
            return s ? std::strtof(s, nullptr) : 1.0f;
        }();
        pc.arcade_d = v.arcade_d * kArcScale;
    }
        // 6.578：_TimeX 由 eval 侧算好（1 + Σ启用时长，>100 归零），见 eval.cpp 的 arcade 收尾块。
        //   旧法 `hud.time_sec - arcade_t0_ns` 每次重开都归零 ⇒ 谱面三档取样点都落在「开」后 1.5 s，
        //   三帧逐位相同（MD5 8D53D9BBB498），与原版「关闭冻结、重开续涨」不符。
        pc.arcade_time = v.arcade_time;
        {
            float sh = (v.ws_h_size >= 0.0f) ? (v.ws_h_size + 1.0f) : 0.0f;
            float sv = (v.ws_v_size >= 0.0f) ? (v.ws_v_size + 1.0f) : 0.0f;
            float smh = (v.ws_h_smooth > 0.0f) ? v.ws_h_smooth : 0.0f;
            float smv = (v.ws_v_smooth > 0.0f) ? v.ws_v_smooth : 0.0f;
            pc.ws_h = sh + 1000.0f * smh;
            pc.ws_v = sv + 1000.0f * smv;
            if (kFdbg) {
                std::fprintf(stderr, "[Ws] t=%.3f enH=%.2f size=%.2f smooth=%.2f block=%d pack=%.2f | fonV=%d sizeV=%.2f smoothV=%.2f packV=%.2f flags=%.1f\n",
                             hud.time_sec,
                             static_cast<double>(v.filter_val[static_cast<size_t>(FilterType::WideScreenH)]),
                             static_cast<double>(v.ws_h_size), static_cast<double>(v.ws_h_smooth),
                             v.ws_h_block ? 1 : 0, static_cast<double>(pc.ws_h),
                             v.ws_v_on ? 1 : 0, static_cast<double>(v.ws_v_size),
                             static_cast<double>(v.ws_v_smooth), static_cast<double>(pc.ws_v),
                             static_cast<double>(pc.ws_flags));
            }
        }
    }
    {
        // 数值语义：1=靶×4（旧口径）、2=gScene 直出、4=靶×1、5=scene 中心、6=bloom 中心
        const char* e = kShowBloomEnv;
        pc.show_bloom = e ? std::strtof(e, nullptr) : 0.0f;
    }
    if (kFsum) {   // 调试：打印本帧全部滤镜值（非 0 才打）        std::fprintf(stderr, "[Fsum] t=%.3f", hud.time_sec);
        for (size_t i = 1; i < static_cast<size_t>(FilterType::Count); ++i)
            if (v.filter_val[i] > 0.0001f || v.filter_val[i] < -0.0001f) std::fprintf(stderr, " %zu=%.3f", i, static_cast<double>(v.filter_val[i]));
        std::fprintf(stderr, " hue_time=%.3f hue=%.3f sepia=%.3f bl=% .3f th=%.3f\n",
                     static_cast<double>(v.hue_time), static_cast<double>(pc.hue_rotate),
                     static_cast<double>(v.filter_val[2]),
                     static_cast<double>(pc.bloom_int), static_cast<double>(pc.bloom_thresh));
    }
    pc.scroll_x = v.scroll_x;
    pc.scroll_y = v.scroll_y;
    {
        uint32_t bp = 0u;
        if (v.bcs_on) {
            uint32_t bb = static_cast<uint32_t>(std::clamp(v.bcs_bright, 0.0f, 10.23f) * 100.0f + 0.5f);
            uint32_t bs = static_cast<uint32_t>(std::clamp(v.bcs_sat, 0.0f, 10.23f) * 100.0f + 0.5f);
            uint32_t bc = static_cast<uint32_t>(std::clamp(v.bcs_cont, 0.0f, 10.23f) * 100.0f + 0.5f);
            bp = (1u << 30) | ((bc & 0x3FFu) << 20) | ((bs & 0x3FFu) << 10) | (bb & 0x3FFu);
        }
        std::memcpy(&pc.bcs_pack, &bp, sizeof(float));
    }
    float blur_mode = v.blur_movie;
    pc.chroma_on = v.chroma_on ? 1.0f : 0.0f;
    if (kNoChroma) pc.chroma_on = 0.0f;   // 调试：跳过 Chromatical2
    // 6.607：Aberration.cpp:17 已把 cp_aber 除以 100（v.chroma_a 已是 0..1 的 _Value），
    //   删掉 6.235 遗留的二次 * 0.01f（TV_Chromatical2__nz 实测 truth 右缘左移 16px = 0.019*|q.x-0.5|*1.0*1920）。
    pc.chroma_a = v.chroma_a;
    // 6.236 调试口：HYPERORBIT_CHROMASCALE 覆盖 0.01 这个「/100」折算，用同刻 |R-B| 分位数标定。
    if (kChromaScaleEnv) pc.chroma_a = v.chroma_a * static_cast<float>(std::atof(kChromaScaleEnv));
    pc.chroma_fade = v.chroma_fade;
    pc.chroma_zoom = v.chroma_zoom;
    pc.chroma_speed = v.chroma_speed;
    // 6.255 探针：HYPERORBIT_NOTV=1 强制关掉 Noise_TV_3（它会把 col 整块重写成 lerp(noise,main,w)+add*main）
    pc.tvn_on = (v.tvnoise_on && !kNoTv) ? 1.0f : 0.0f;
    pc.tvn_fade = v.tvnoise_fade;
    pc.tvn_add = v.tvnoise_add;
    pc.tvn_dist = v.tvnoise_dist;
    pc.tvn_time = v.tvnoise_time;
    // 调试：HYPERORBIT_NOMASK=1 时第二段不乘 Arcade 的 m·sc（用来量「未衰减的 bloom 源」）
    if (copy_mode_in > 6.5) {
        const char* nm = kNoMaskEnv;
        if (nm != nullptr && std::atoi(nm) != 0) pc.arcade_on = 0.0f;
    }
    pc.copy_mode = copy_mode_in;
    // 调试：HYPERORBIT_NOARCADE=1 直接关掉 Arcade 全部段（量「去掉白底增益后的真实场景」）
    if (kNoArcadeEnv) { if (std::atoi(kNoArcadeEnv) != 0) pc.arcade_on = 0.0f; }
    pc.blur_tex_x = 0.0f; pc.blur_tex_y = 0.0f; pc.blur_step = 0.0f; pc.blur_gain = 0.0f;
    if (v.blur_movie > 0.5f && v.blur_radius > 0.0f && !kNoBlur) {
        // SRC: CameraFilterPack_Blur_Movie.OnRenderImage（il_all.txt 反汇编，IL_0059-IL_00A1）：
        //   material.SetFloat("_Radius", Radius / (float)FastFilter);
        //   material.SetFloat("_Factor", Factor);
        //   material.SetVector("_ScreenResolution", (Screen.width/ff, Screen.height/ff));
        // SRC: ps_4_0（temp\ov\sh\blur_movie_ps.dxbc）：
        //   cb3 = _ScreenResolution = (W/ff, H/ff)        （ps 里 cb3.y 同时当“分辨率高度”用）
        //   cb4.x = _Radius = Radius/ff ,  cb4.y = _Factor = Factor
        //   texel = 1/cb3.xy            = (ff/W, ff/H)
        //   step  = 2 * cb4.x / cb3.y   = 2 * (Radius/ff) / (H/ff) = 2*Radius/H
        //   gain  = 64 * cb4.y / cb3.y  = 64 * Factor / (H/ff)     = 64*Factor*ff/H
        //   偏移  = ((i+j), (i-j)) * texel * step，i,j ∈ [-5,5]；权重 w=1+gain*c^3（逐通道），输出 Σ(c·w)/Σw
        // 注意：vfx 里 blur_radius / blur_factor 存的是 chart 原值 /100（见 vfx.cpp）。
        const float W = 1.0f / std::max(fc.inv_w, 1e-6f);
        const float H = 1.0f / std::max(fc.inv_h, 1e-6f);
        const float ff = std::max(v.blur_fast, 1.0f);
        // 单位：chart 里 filter_Radius 是“百分之一”为单位（200000 = 2000.00），
        // 组件字段 Radius 的 .ctor 默认是 150、Factor 默认 200；chart 的 20000 → 200 正好等于 Factor 默认值，
        // 说明这两个字段都要 /100 后再进 shader（vfx 里已 /100，这里不能再乘回 100）。
        // 之前乘回 100 让 gain=2370，权重变成“只取最亮的那一个样点”，
        // intro t=3 才会出现满屏 12 份日期复制的伪影；原版同帧是平滑泥团（权重接近均匀）。
        static const bool blur_raw = EngineConfig::get().raw("HYPERORBIT_BLURRAW") != nullptr;
        const float radius = blur_raw ? v.blur_radius * 100.0f : v.blur_radius;
        const float factor = blur_raw ? v.blur_factor * 100.0f : v.blur_factor;
        static const int blur_model = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_BLURMODEL");
            return (s && *s) ? std::atoi(s) : 0;
        }();
        if (blur_model == 1) {
            // 备选解读：cb3 = 采样贴图分辨率(W,H)，cb4 = _ScreenResolution(W/ff,H/ff)
            pc.blur_tex_x = 1.0f / W;
            pc.blur_tex_y = 1.0f / H;
            pc.blur_step = 2.0f * (W / ff) / H;
            pc.blur_gain = 64.0f / ff;
        } else {
            pc.blur_tex_x = ff / W;
            pc.blur_tex_y = ff / H;
            // SRC: ps 里 r0.w = cb4.x / cb3.x（除以**宽**，不是高）：
            //   step = 2*(Radius/ff)/(W/ff) = 2*Radius/W
            //   off.x = (i+j) * (ff/W) * step = 2*Radius*ff/W^2
            //   off.y = (i-j) * (ff/H) * step = 2*Radius*ff/(W*H)
            // 两者换算成像素都是 2*Radius*ff/W，各向同性；之前用 /H 会让 x 方向步长偏大 W/H 倍，
            // 采样点在屏幕上排成竖条纹/网格（intro t=3 日期周围那圈斜纹就是它）。
            pc.blur_step = 2.0f * radius / W;
            pc.blur_gain = 64.0f * factor * ff / H;
        }
        if (kBlurStepEnv) pc.blur_step = static_cast<float>(std::atof(kBlurStepEnv));
    } else if (std::fabs(v.radial_blur) > 0.0001f && !kNoBlur) {
        blur_mode = 2.0f;
        pc.blur       = v.radial_blur;
        pc.blur_tex_x = v.radial_mov_x;
        pc.blur_tex_y = v.radial_mov_y;
    }
    pc.ws_flags += 8.0f * blur_mode;
    pc.bh_on = v.bh_on ? 1.0f : 0.0f;
    pc.bh_size = v.bh_size;
    pc.bh_radius = v.bh_radius;
    pc.bh_spot = v.bh_spot;
    pc.bh_cx = v.bh_cx;
    pc.bh_cy = v.bh_cy;
    pc.bh_alpha = v.bh_alpha;
    pc.bh_alpha_in = v.bh_alpha_in;
    pc.om2_on = v.om2_on ? 1.0f : 0.0f;
    pc.om2_time = v.om2_time;
    pc.om2_fps = v.om2_fps;
    pc.om2_contrast = v.om2_contrast;
    pc.om2_burn = v.om2_burn;
    pc.om2_scenecut = v.om2_scenecut;
    pc.om2_fade = v.om2_fade;
    pc.rad16_int = !kNoBlur ? v.radial16_blur : 0.0f;
    pc.rad16_mx = v.radial16_mov_x;
    pc.rad16_my = v.radial16_mov_y;
    pc.gtherma_on = v.gtherma_on ? 1.0f : 0.0f;
    pc.gtherma_switch = v.gtherma_switch;
    pc.gtherma_fade = v.gtherma_fade;
    pc.gneon_on = v.gneon_on ? 1.0f : 0.0f;
    pc.gneon_switch = v.gneon_switch;
    pc.gneon_fade = v.gneon_fade;
    pc.g2_on = v.g2_on ? 1.0f : 0.0f;
    pc.g2_switch = v.g2_switch;
    pc.g2_fade = v.g2_fade;
    pc.g2_kind = static_cast<float>(v.g2_kind);
    // 6.415：Edge 四支（kind 1..4；fade 既是开关也是最终 lerp 权重）
    pc.edge_fade = v.edge_fade;
    pc.edge_kind = static_cast<float>(v.edge_kind);
    pc.edge_gain = v.edge_gain;
    // 6.416：TV_Old / TV_Rgb
    pc.tvold_on = v.tvold_on ? 1.0f : 0.0f;
    pc.tvold_time = v.tvold_time;
    pc.tvrgb_on = v.tvrgb_on ? 1.0f : 0.0f;
    pc.tvrgb_dist = v.tvrgb_dist;
 pc.lap_fade = v.lap_fade;
        pc.gb_on = v.gb_on ? 1.0f : 0.0f;
        pc.gb_bright = v.gb_bright;
        pc.gb_time = v.gb_time;
        pc.toon_on = v.toon_on ? 1.0f : 0.0f;
        pc.toon_thr = v.toon_thr;
        pc.toon_dot = v.toon_dot;
        pc.comics_on = v.comics_on ? 1.0f : 0.0f;
        pc.comics_dot = v.comics_dot;
        pc.dlines_on = v.dlines_on ? 1.0f : 0.0f;
        pc.dlines_s = v.dlines_s;
        pc.dlines_p = v.dlines_p;
        pc.fxgrid_on = v.fxgrid_on ? 1.0f : 0.0f;
        pc.fxgrid_s = v.fxgrid_s;
        pc.fxscan_on = v.fxscan_on ? 1.0f : 0.0f;
        pc.fxscan_size = v.fxscan_size;
        pc.fxscan_speed = v.fxscan_speed;
        pc.fxscan_time = v.fxscan_time;
        pc.cargb_on = v.cargb_on ? 1.0f : 0.0f;
        pc.cargb_r = v.cargb_r;
        pc.cargb_g = v.cargb_g;
        pc.cargb_b = v.cargb_b;
        pc.cargb_br = v.cargb_br;
        pc.rgbmul_on = v.rgbmul_on ? 1.0f : 0.0f;
        pc.rgbmul_r = v.rgbmul_r;
        pc.rgbmul_g = v.rgbmul_g;
        pc.rgbmul_b = v.rgbmul_b;
        pc.mirror_on = v.mirror_on ? 1.0f : 0.0f;
        pc.dc_on = v.dc_on ? 1.0f : 0.0f;
        pc.dc_col = v.dc_col;
        pc.yuv_on = v.yuv_on ? 1.0f : 0.0f;
        pc.yuv_y = v.yuv_y;
        pc.yuv_u = v.yuv_u;
        pc.yuv_v = v.yuv_v;
        pc.hsv_on = v.hsv_on ? 1.0f : 0.0f;
        pc.hsv_h = v.hsv_h;
        pc.hsv_s = v.hsv_s;
        pc.hsv_v = v.hsv_v;
        pc.heat_on = v.heat_on ? 1.0f : 0.0f;
        pc.heat_dis = v.heat_dis;
        pc.fcp_on = v.fcp_on ? 1.0f : 0.0f;
        pc.fcp_gamma = v.fcp_gamma;
        pc.bf_on = v.bf_on ? 1.0f : 0.0f;
        pc.bf_size = v.bf_size;
        pc.bf_dis = v.bf_dis;
        pc.lens_on = v.lens_on ? 1.0f : 0.0f;
        pc.lens_cx = v.lens_cx;
        pc.lens_cy = v.lens_cy;
        pc.lens_dis = v.lens_dis;
        pc.spot_on = v.spot_on ? 1.0f : 0.0f;
        pc.spot_r = v.spot_r;
        pc.tvflip_on = v.tvflip_on ? 1.0f : 0.0f;
        pc.tvflip_time = v.tvflip_time;
        pc.flush_on = v.flush_on ? 1.0f : 0.0f;
        pc.flush_value = v.flush_value;
        pc.flush_time = v.flush_time;
        pc.dotc_on = v.dotc_on ? 1.0f : 0.0f;
        pc.dotc_n = v.dotc_n;
        pc.fly_on = v.fly_on ? 1.0f : 0.0f;
        pc.fly_dist = v.fly_dist;
        pc.fly_fade = v.fly_fade;
        pc.fly_value4 = v.fly_value4;
        pc.zebra_on = v.zebra_on ? 1.0f : 0.0f;
        pc.zebra_value = v.zebra_value;
        pc.zebra_time = v.zebra_time;
        pc.thr_on = v.thr_on ? 1.0f : 0.0f;
        pc.thr_val = v.thr_val;
        pc.np_on = v.np_on ? 1.0f : 0.0f;
        pc.np_gamma = v.np_gamma;
        pc.np_colors = v.np_colors;
        pc.np_green = v.np_green;
        pc.vig_on = v.vig_on ? 1.0f : 0.0f;
        pc.vig_size = v.vig_size;
        pc.vig_smooth = v.vig_smooth;
        pc.vig_kind = v.vig_kind;
        pc.tun_on = v.tun_on ? 1.0f : 0.0f;
        pc.tun_val = v.tun_val;
        pc.tun_val2 = v.tun_val2;
        pc.tun_int = v.tun_int;
    // 6.374：FX_EarthQuake Speed/X/Y（见 header.inl PostConstants 注释）
    pc.eq_speed = v.eq_on ? v.eq_speed : 0.0f;
    pc.eq_x = v.eq_on ? v.eq_x : 0.0f;
    pc.eq_y = v.eq_on ? v.eq_y : 0.0f;
    // CameraMotionBlur（UnityStandardAssets filterType=Reconstruction）：
    //   速度 = 上一帧 vs 当前正交相机的屏幕位移，11-tap 模糊由 shader 按 Shader pass4 复刻。
    //   prev 缺省 = 当前，速度为 0（只影响首帧，不引入假模糊）。
    float mb_scale = v.filter_val[static_cast<size_t>(FilterType::MotionBlur)];    pc.mb_on = (mb_scale > 0.0001f && !kNoBlur) ? 1.0f : 0.0f;
    pc.mb_scale = mb_scale;
    pc.mb_max = 8.0f;       // CameraMotionBlur.maxVelocity 默认 8.000
    pc.mb_soft = 0.005f;    // softZDistance 默认 0.005
    pc.mb_jitter = 0.05f;   // jitter 默认 0.050
    const double mb_uhh = c.units_half_h;
    const double mb_aspect = static_cast<double>(width) / static_cast<double>(std::max(1, height));
    // 6.368：速度 = **上一渲染帧（t−1/60）** 的相机，与 CameraMotionBlur 的 _ToPrevViewProjCombined 同义。
    //   旧实现取 mb_prev_* 缓存（跨 snap 时刻会被拉到几秒前，速度虚高后被 _MaxVelocity 截断成 8 px），
    //   现在统一走 render() 传进来的 prev_cam；缺省 = 当前相机 ⇒ 速度 0（首帧不引入假模糊）。
    const double mb_cx = c.cam_x;
    const double mb_cy = c.cam_y;
    const double mb_crot = c.rot_rad * (180.0 / 3.14159265358979323846);
    const double mb_px = pmb.world_x + prev_shx;
    const double mb_py = pmb.world_y + prev_shy;
    const double mb_prot = pmb.rot_deg + (pmb.cam_inverted ? 180.0 : 0.0);
    pc.mb_cx = static_cast<float>(mb_cx);
    pc.mb_cy = static_cast<float>(mb_cy);
    pc.mb_crot = static_cast<float>(mb_crot);
    pc.mb_csize = static_cast<float>(mb_uhh);
    pc.mb_px = static_cast<float>(mb_px);
    pc.mb_py = static_cast<float>(mb_py);
    pc.mb_prot = static_cast<float>(mb_prot);
    pc.mb_psize = static_cast<float>(mb_psize);
    pc.mb_aspect = static_cast<float>(mb_aspect);
    for (size_t g = 0; g < VfxState::kGenFilterCap; ++g) {
        if (!v.gen[g].on) continue;
        pc.gen_kind = static_cast<float>(g);
        pc.gen_time = v.gen[g].time_x;
        pc.gen_tex = static_cast<float>(v.gen[g].tex_id);
        pc.gp0 = v.gen[g].p[0]; pc.gp1 = v.gen[g].p[1]; pc.gp2 = v.gen[g].p[2]; pc.gp3 = v.gen[g].p[3];
        pc.gp4 = v.gen[g].p[4]; pc.gp5 = v.gen[g].p[5]; pc.gp6 = v.gen[g].p[6]; pc.gp7 = v.gen[g].p[7];
        pc.gp8 = v.gen[g].p[8]; pc.gp9 = v.gen[g].p[9]; pc.gp10 = v.gen[g].p[10]; pc.gp11 = v.gen[g].p[11];
        pc.gp12 = v.gen[g].p[12]; pc.gp13 = v.gen[g].p[13]; pc.gp14 = v.gen[g].p[14]; pc.gp15 = v.gen[g].p[15];
        const uint32_t c0 = v.gen[g].col[0];
        const uint32_t c1 = v.gen[g].col[1];
        pc.gc0_r = static_cast<float>((c0 >> 16) & 0xFFu) / 255.0f;
        pc.gc0_g = static_cast<float>((c0 >> 8) & 0xFFu) / 255.0f;
        pc.gc0_b = static_cast<float>(c0 & 0xFFu) / 255.0f;
        pc.gc0_a = static_cast<float>((c0 >> 24) & 0xFFu) / 255.0f;
        pc.gc1_r = static_cast<float>((c1 >> 16) & 0xFFu) / 255.0f;
        pc.gc1_g = static_cast<float>((c1 >> 8) & 0xFFu) / 255.0f;
        pc.gc1_b = static_cast<float>(c1 & 0xFFu) / 255.0f;
        pc.gc1_a = static_cast<float>((c1 >> 24) & 0xFFu) / 255.0f;
        break;
    }
    if (kMbDbg) {
        std::fprintf(stderr, "[MB] on=%.1f scale=%.4f blur=%.3f mode=%.0f cam=(%.2f,%.2f,%.2f,%.3f) prev=(%.2f,%.2f,%.2f,%.3f) valid=%d\n",
                     static_cast<double>(pc.mb_on), static_cast<double>(pc.mb_scale),
                     static_cast<double>(pc.blur), static_cast<double>(blur_mode),
                     mb_cx, mb_cy, mb_crot, mb_uhh,
                     mb_px, mb_py, mb_prot, mb_psize, mb_prev_valid ? 1 : 0);
    }

    if (kDecoList || (kDecoDbg && c.frame_idx < 2)) {
        std::fprintf(stderr, "[Filt] movie=%.0f radius=%.1f factor=%.1f fast=%.1f step=%.1f gain=%.0f tex=%.5f,%.5f half=%.0f\n",
                     static_cast<double>(blur_mode), static_cast<double>(v.blur_radius),
                     static_cast<double>(v.blur_factor), static_cast<double>(v.blur_fast),
                     static_cast<double>(pc.blur_step), static_cast<double>(pc.blur_gain),
                     static_cast<double>(pc.blur_tex_x), static_cast<double>(pc.blur_tex_y),
                     use_half ? 1.0 : 0.0);
        std::fprintf(stderr, "[Filt2]");
        for (size_t fi = 0; fi < static_cast<size_t>(FilterType::Count); ++fi) {
            if (v.filter_val[fi] != 0.0f) std::fprintf(stderr, " %zu=%.3f", fi, v.filter_val[fi]);
        }
        std::fprintf(stderr, " | tile=%.2f,%.2f scroll=%.3f,%.3f bloom=%.2f/%.2f\n",
                     v.screen_tile_x, v.screen_tile_y, v.scroll_x, v.scroll_y,
                     v.bloom_intensity, v.bloom_threshold);
    }

    return pc;
}

// record_world —— 旧 render.inl 4278-5562
