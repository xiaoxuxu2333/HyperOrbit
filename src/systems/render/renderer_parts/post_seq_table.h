#pragma once
// 顺序链（OnRenderImage 逐组件 Blit）的共享真值表。
//   前景链（render_post.inl）与背景链（render_world.inl）用同一张表，避免两份顺序表漂移。
//   表内容 = 预制体组件顺序（filter_order.h 的 kFg/kBg）+ 已接入链的滤镜清单。
//   cls 只用来查原版组件 slot（静态段 4..51）；空串 = 高级滤镜（动态段），
//   顺序改用 vfx.filter_rank_adv（= 谱面里 advanced 事件的首次出现先后，等价 AddComponent 顺序）。
#include "systems/post/vfx.h"

struct PostSeqDef { size_t id; const char* cls; bool VfxPostScalars::* gate; };

// 链上伪 id（不占 FilterType）：与 pass 表同一套编号，背景链复用
inline constexpr size_t kBloomId = static_cast<size_t>(FilterType::Count);
inline constexpr size_t kChroma2Id = kBloomId + 1;
inline constexpr size_t kBlurMovieId = kBloomId + 2;
inline constexpr size_t kScreenTileId = kBloomId + 3;
inline constexpr size_t kScreenScrollId = kBloomId + 4;
inline constexpr size_t kArcadeLegId = kBloomId + 5;

inline constexpr PostSeqDef kPostSeqDefs[] = {
    // ---- 静态段（预制体组件，slot 固定）----
    {static_cast<size_t>(FilterType::Funk),        "CameraFilterPackLegacy_FX_Funk", &VfxState::funk_on},
    {static_cast<size_t>(FilterType::LED),         "CameraFilterPackLegacy_TV_LED", &VfxState::led_on},
    {static_cast<size_t>(FilterType::Static),      "CameraFilterPackLegacy_Noise_TV", &VfxState::static_on},
    {static_cast<size_t>(FilterType::VHS),         "CameraFilterPackLegacy_Real_VHS", &VfxState::vhs_on},
    {static_cast<size_t>(FilterType::Fisheye),     "CameraFilterPackLegacy_Distortion_FishEye", nullptr},
    {static_cast<size_t>(FilterType::EightiesTV),  "CameraFilterPackLegacy_TV_80", &VfxState::e80_on},
    // 6.657：这三支原先不在 pass 表里，filter_val!=0 会把整帧打回旧单 PS 合并路径。
    //   真值 slot：TV_50=12 / FX_Hexagon_Black=38 / Pixelisation_OilPaint=46（filter_order.h）。
    {static_cast<size_t>(FilterType::FiftiesTV),   "CameraFilterPackLegacy_TV_50", &VfxState::f50_on},
    {static_cast<size_t>(FilterType::Compression), "CameraFilterPackLegacy_TV_CompressionFX", &VfxState::comp_on},
    {static_cast<size_t>(FilterType::Glitch),      "CameraFilterPackLegacy_FX_Glitch1", &VfxState::glitch_on},
    {static_cast<size_t>(FilterType::Waves),       "CameraFilterPackLegacy_Distortion_Wave_Horizontal", nullptr},
    {static_cast<size_t>(FilterType::Pixelate),    "CameraFilterPackLegacy_Pixel_Pixelisation", nullptr},
    {static_cast<size_t>(FilterType::Sepia),       "CameraFilterPackLegacy_Color_Sepia", nullptr},
    {static_cast<size_t>(FilterType::Grayscale),   "CameraFilterPackLegacy_Color_GrayScale", nullptr},
    {static_cast<size_t>(FilterType::Rain),        "CameraFilterPackLegacy_Atmosphere_Rain", &VfxState::rain_on},
    {static_cast<size_t>(FilterType::Invert),      "CameraFilterPackLegacy_Color_Invert", nullptr},
    {static_cast<size_t>(FilterType::Blizzard),    "CameraFilterPackLegacy_Blizzard", &VfxState::bliz_on},
    {static_cast<size_t>(FilterType::MotionBlur),  "CameraMotionBlur", nullptr},
    {static_cast<size_t>(FilterType::Neon),        "CameraFilterPackLegacy_Edge_Neon", &VfxState::neon_on},
    {static_cast<size_t>(FilterType::FX8bitsGb),   "CameraFilterPackLegacy_FX_8bits_gb", &VfxState::gb_on},
    {static_cast<size_t>(FilterType::Grain),       "CameraFilterPackLegacy_Film_Grain", nullptr},
    {static_cast<size_t>(FilterType::Aberration),  "CameraFilterPackLegacy_Color_Chromatic_Aberration", nullptr},
    {static_cast<size_t>(FilterType::HexagonBlack), "CameraFilterPackLegacy_FX_Hexagon_Black", &VfxState::hb_on},
    {static_cast<size_t>(FilterType::Posterize),   "CameraFilterPackLegacy_TV_Posterize", nullptr},
    {static_cast<size_t>(FilterType::Blur),        "CameraFilterPackLegacy_Blur_Blurry", nullptr},
    {static_cast<size_t>(FilterType::BlurFocus),   "CameraFilterPackLegacy_Blur_Focus", nullptr},
    {static_cast<size_t>(FilterType::Sharpen),     "CameraFilterPackLegacy_Sharpen_Sharpen", &VfxState::sharpen_on},
    {static_cast<size_t>(FilterType::Contrast),    "CameraFilterPackLegacy_Color_Contrast", nullptr},
    {static_cast<size_t>(FilterType::OilPaint),   "CameraFilterPackLegacy_Pixelisation_OilPaint", &VfxState::oil_on},
    {static_cast<size_t>(FilterType::LightWater),  "CameraFilterPackLegacy_Light_Water2", &VfxState::lw_on},
    {static_cast<size_t>(FilterType::BlurGaussian),"CameraFilterPackLegacy_Blur_GaussianBlur", nullptr},
    // ---- 高级滤镜（动态段，按 filter_rank_adv 首现序排列）----
    {static_cast<size_t>(FilterType::HueRotate),             "", nullptr},
    {static_cast<size_t>(FilterType::BrightContrastSat),     "", &VfxState::bcs_on},
    {static_cast<size_t>(FilterType::ColorsBrightness),      "", &VfxState::cbright_on},
    {static_cast<size_t>(FilterType::BleachBypass),          "", &VfxState::cbleach_on},
    {static_cast<size_t>(FilterType::GradTherma),            "", &VfxState::gtherma_on},
    {static_cast<size_t>(FilterType::GradNeon),              "", &VfxState::gneon_on},
    {static_cast<size_t>(FilterType::ElectricGradient),      "", &VfxState::eg_on},
    {static_cast<size_t>(FilterType::ColorNoise),            "", &VfxState::cnoise_on},
    {static_cast<size_t>(FilterType::BlurDither2x2),         "", &VfxState::cdith_on},
    {static_cast<size_t>(FilterType::BlurNoise),             "", &VfxState::bnoise_on},
    {static_cast<size_t>(FilterType::TVArtefact),            "", &VfxState::tar_on},
    {static_cast<size_t>(FilterType::TVChromatical),         "", &VfxState::ctv_on},
    {static_cast<size_t>(FilterType::TVDistorted),           "", &VfxState::tvd_on},
    {static_cast<size_t>(FilterType::TVNoise),               "", &VfxState::tvq_on},
    {static_cast<size_t>(FilterType::DistortionDream),       "", &VfxState::dd_on},
    {static_cast<size_t>(FilterType::DistortionFlag),        "", &VfxState::dfg_on},
    {static_cast<size_t>(FilterType::Dissipation),           "", &VfxState::diss_on},
    {static_cast<size_t>(FilterType::BlurHole),              "", &VfxState::bh_on},
    {static_cast<size_t>(FilterType::OldMovie2),             "", &VfxState::om2_on},
    {static_cast<size_t>(FilterType::PlanetMars),            "", &VfxState::mars_on},
    {static_cast<size_t>(FilterType::TVOld),                 "", &VfxState::tvold_on},
    {static_cast<size_t>(FilterType::TVRgb),                 "", &VfxState::tvrgb_on},
    {static_cast<size_t>(FilterType::DrawingToon),           "", &VfxState::toon_on},
    {static_cast<size_t>(FilterType::DrawingComics),         "", &VfxState::comics_on},
    {static_cast<size_t>(FilterType::DrawingLines),          "", &VfxState::dlines_on},
    {static_cast<size_t>(FilterType::FXGrid),                "", &VfxState::fxgrid_on},
    {static_cast<size_t>(FilterType::FXScan),                "", &VfxState::fxscan_on},
    {static_cast<size_t>(FilterType::VisionTunnel),          "", &VfxState::tun_on},
    // 6.657：Arcade 拆成两支组件（legacy slot 15 / advanced 动态段），这里只登记 advanced；
    //   legacy 用伪 id kArcadeLegId 单独进链。
    {static_cast<size_t>(FilterType::Arcade),                "", &VfxState::arcade_on_adv},
    {static_cast<size_t>(FilterType::TVVhs),                 "", &VfxState::tvh_on},
    {static_cast<size_t>(FilterType::ColorsRgbClamp),        "", &VfxState::rgbc_on},
    {static_cast<size_t>(FilterType::ColorSwitching),        "", &VfxState::cs_on},
    {static_cast<size_t>(FilterType::EdgeEdge),              "", &VfxState::edge_edge_on},
    {static_cast<size_t>(FilterType::FullColors),            "", &VfxState::fc_on},
    {static_cast<size_t>(FilterType::ColorsThreshold),       "", &VfxState::thr_on},
    {static_cast<size_t>(FilterType::ColorsNewPosterize),    "", &VfxState::np_on},
    {static_cast<size_t>(FilterType::ColorsAdjustColorRGB),  "", &VfxState::cargb_on},
    {static_cast<size_t>(FilterType::ColorRGBMul),           "", &VfxState::rgbmul_on},
    {static_cast<size_t>(FilterType::ColorsDarkColor),       "", &VfxState::dc_on},
    {static_cast<size_t>(FilterType::ColorYUV),              "", &VfxState::yuv_on},
    {static_cast<size_t>(FilterType::ColorsHSV),             "", &VfxState::hsv_on},
    {static_cast<size_t>(FilterType::FXMirrorFlag),          "", &VfxState::mirror_on},
    {static_cast<size_t>(FilterType::DistortionHeat),        "", &VfxState::heat_on},
    {static_cast<size_t>(FilterType::FilmColorPerfection),   "", &VfxState::fcp_on},
    {static_cast<size_t>(FilterType::DistortionBigFace),     "", &VfxState::bf_on},
    {static_cast<size_t>(FilterType::DistortionLens),        "", &VfxState::lens_on},
    {static_cast<size_t>(FilterType::FXSpot),                "", &VfxState::spot_on},
    {static_cast<size_t>(FilterType::TVVideoflip),           "", &VfxState::tvflip_on},
    {static_cast<size_t>(FilterType::DistortionFlush),       "", &VfxState::flush_on},
    {static_cast<size_t>(FilterType::FXDotCircle),           "", &VfxState::dotc_on},
    {static_cast<size_t>(FilterType::FlyVision),             "", &VfxState::fly_on},
    {static_cast<size_t>(FilterType::FXZebraColor),          "", &VfxState::zebra_on},
    {static_cast<size_t>(FilterType::EarthQuake),            "", &VfxState::eq_on},
    {static_cast<size_t>(FilterType::FXGlitch2),             "", &VfxState::gl2_on},
    {static_cast<size_t>(FilterType::DistortionDream2),      "", &VfxState::dd2_on},
    {static_cast<size_t>(FilterType::NoiseTV3),              "", &VfxState::tvnoise_on},
    {static_cast<size_t>(FilterType::Glow),                  "", &VfxState::glow_on},
    {static_cast<size_t>(FilterType::GlowColor),             "", &VfxState::glow_color_on},
    {static_cast<size_t>(FilterType::RadialBlur),            "", nullptr},
    {static_cast<size_t>(FilterType::RadialBlur16),          "", nullptr},
    {static_cast<size_t>(FilterType::SuperComputer),         "", &VfxState::sc_on},
    {static_cast<size_t>(FilterType::DrawingLaplacian),      "", &VfxState::lap_on},
    {static_cast<size_t>(FilterType::GradAnsi),              "", nullptr},
    {static_cast<size_t>(FilterType::GradDesert),            "", nullptr},
    {static_cast<size_t>(FilterType::GradFire),              "", nullptr},
    {static_cast<size_t>(FilterType::GradHue),               "", nullptr},
    {static_cast<size_t>(FilterType::GradStripe),            "", nullptr},
    {static_cast<size_t>(FilterType::GradTech),              "", nullptr},
    {static_cast<size_t>(FilterType::EdgeBlackLine),         "", nullptr},
    {static_cast<size_t>(FilterType::EdgeGolden),            "", nullptr},
    {static_cast<size_t>(FilterType::EdgeSobel),             "", nullptr},
    {static_cast<size_t>(FilterType::EdgeSigmoid),           "", nullptr},
    {static_cast<size_t>(FilterType::WideScreenH),           "", nullptr},
    {static_cast<size_t>(FilterType::WideScreenV),           "", &VfxState::ws_v_on},
    {static_cast<size_t>(FilterType::WideScreenCircle),      "", nullptr},
    {static_cast<size_t>(FilterType::WideScreenHV),          "", nullptr},
    {static_cast<size_t>(FilterType::Vignette),              "", nullptr},
};

// 单个滤镜的中性值（"这一趟不跑它"时要归到的值，不是 0）
inline float post_seq_neutral(size_t id) {
    if (id == static_cast<size_t>(FilterType::Fisheye)) return 0.5f;
    if (id == static_cast<size_t>(FilterType::Waves)) return -1.0f;
    if (id == static_cast<size_t>(FilterType::LightWater)) return -1.0f;
    return 0.0f;
}

// 中性 VfxPostScalars：全零不等于"无滤镜"——Fisheye 恒等是 0.5、Waves/LightWater 关闭是 -1（同 need_post 口径）
inline VfxPostScalars neutral_post_vfx() {
    VfxPostScalars n{};
    n.filter_val[static_cast<size_t>(FilterType::Fisheye)] = 0.5f;
    n.filter_val[static_cast<size_t>(FilterType::Waves)] = -1.0f;
    n.filter_val[static_cast<size_t>(FilterType::LightWater)] = -1.0f;
    return n;
}

inline int post_seq_g2_kind(size_t id) {
    if (id == static_cast<size_t>(FilterType::GradAnsi)) return 1;
    if (id == static_cast<size_t>(FilterType::GradDesert)) return 2;
    if (id == static_cast<size_t>(FilterType::GradFire)) return 3;
    if (id == static_cast<size_t>(FilterType::GradHue)) return 4;
    if (id == static_cast<size_t>(FilterType::GradStripe)) return 5;
    if (id == static_cast<size_t>(FilterType::GradTech)) return 6;
    return 0;
}

inline int post_seq_edge_kind(size_t id) {
    if (id == static_cast<size_t>(FilterType::EdgeBlackLine)) return 1;
    if (id == static_cast<size_t>(FilterType::EdgeGolden)) return 2;
    if (id == static_cast<size_t>(FilterType::EdgeSobel)) return 3;
    if (id == static_cast<size_t>(FilterType::EdgeSigmoid)) return 4;
    return 0;
}

// 6.682：单算子迷你入口（post.hlsl 的 PostSingleFilterPS）能接的 op 编号；0 = 走巨型 PostPS。
//   同一张表同时喂"选 PSO"和"[Prof] seq 的 single-eligible 计数"——两处各写一份必然漂移。
inline unsigned post_single_op_of(size_t id) {
    if (id == static_cast<size_t>(FilterType::Contrast)) return 1u;
    if (id == static_cast<size_t>(FilterType::Grayscale)) return 2u;
    if (id == static_cast<size_t>(FilterType::Sepia)) return 3u;
    if (id == static_cast<size_t>(FilterType::Aberration)) return 4u;
    if (id == static_cast<size_t>(FilterType::Fisheye)) return 5u;
    if (id == static_cast<size_t>(FilterType::Invert)) return 6u;
    if (id == static_cast<size_t>(FilterType::ColorsBrightness)) return 7u;
    if (id == static_cast<size_t>(FilterType::BleachBypass)) return 8u;
    if (id == kScreenTileId || id == kScreenScrollId) return 9u;
    if (id == static_cast<size_t>(FilterType::Grain)) return 13u;         // Film_Grain
    return 0u;
}

inline bool post_has_dedicated_pso(size_t id) {
    return id == static_cast<size_t>(FilterType::Blur) ||
           id == static_cast<size_t>(FilterType::BlurGaussian) ||
           id == static_cast<size_t>(FilterType::BlurFocus) ||
           id == static_cast<size_t>(FilterType::MotionBlur) ||
           id == static_cast<size_t>(FilterType::VHS) ||
           id == kBloomId ||
           id == kBlurMovieId;
}

// 一支滤镜是否在链上（参数非中性 或 自己的布尔开关为真）
inline bool post_seq_filter_on(const VfxState& v, const PostSeqDef& d) {
    const float val = v.filter_val[d.id];
    const float neutral = post_seq_neutral(d.id);
    bool on = (std::abs(val - neutral) > 1e-6f) || (d.gate != nullptr && v.*(d.gate));
    if (d.id == static_cast<size_t>(FilterType::LightWater)) {
        on = (v.lw_on && v.lw_inten > 0.0001f);
    } else if (d.id == static_cast<size_t>(FilterType::RadialBlur)) {
        on = (std::fabs(v.radial_blur) > 0.0001f);
    } else if (d.id == static_cast<size_t>(FilterType::RadialBlur16)) {
        on = (std::fabs(v.radial16_blur) > 0.0001f);
    } else if (int gk = post_seq_g2_kind(d.id); gk != 0) {
        on = (v.g2_on && v.g2_kind == gk);
    } else if (int ek = post_seq_edge_kind(d.id); ek != 0) {
        on = (v.edge_on && v.edge_kind == ek);
    }
    return on;
}
