// render_world.inl — 行星/拖尾/世界的录制。
void D3D12Renderer::record_world(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud) {
    // 原版贴图像素→世界单位固定 pixelsPerUnit=100；本渲染器 1 世界单位 = 1 个砖间距，
    // tileSize=baseFloorDimensions.x*2（Long 1.5 / Short 1.0 / Custom 2*customFloorW）。
    // ⇒ PPU（本渲染器单位） = 100 * tile_size。HYPERORBIT_DECO_PPU 仍可覆盖用于 A/B。
    const float deco_ppu = [&]() -> float {
        if (const char* s = EngineConfig::get().raw("HYPERORBIT_DECO_PPU"); s && *s)
            return static_cast<float>(std::atof(s));
        float ts = chart.settings.tile_size;
        if (!(ts > 1e-4f)) ts = 1.5f;
        return 100.0f * ts;
    }();
    auto& aspect = c.aspect;
    auto& bg_flash_end = c.bg_flash_end;
    auto& bg_rtv = c.bg_rtv;
    auto& bgsep = c.bgsep;
    auto& cache_parts = c.cache_parts;
    auto& cache_slot_cnt = c.cache_slot_cnt;
    auto& cache_slot_phys = c.cache_slot_phys;
    auto& cache_total = c.cache_total;
    auto& cache_used = c.cache_used;
    auto& cam_x = c.cam_x;
    auto& cam_y = c.cam_y;
    auto& cur_pso = c.cur_pso;
    auto& cur_root = c.cur_root;
    auto& cur_topo = c.cur_topo;
    auto& dfc = c.dfc;
    auto& eff_zoom = c.eff_zoom;
    auto& fc = c.fc;
    auto& fg_flash_end = c.fg_flash_end;
    auto& frame_idx = c.frame_idx;
    auto& heaps = c.heaps;
    auto& hom_accum = c.hom_accum;
    auto& main_rtv = c.main_rtv;
    auto& need_post = c.need_post;
    auto& offset_bytes = c.offset_bytes;
    auto& prof = c.prof;
    auto& tex_mode = c.tex_mode;
    auto& tex_tiles_end = c.tex_tiles_end;
    auto& tile_base = c.tile_base;
    auto& tile_cnt = c.tile_cnt;
    auto& tile_cum = c.tile_cum;
    auto& tile_extra = c.tile_extra;
    auto& tile_parts_used = c.tile_parts_used;
    auto& tile_phys = c.tile_phys;
    auto& tile_phys_end = c.tile_phys_end;
    auto& tile_tex_h = c.tile_tex_h;
    auto& tilenone_h = c.tilenone_h;
    auto& gem_h = c.gem_h;
    auto& hud_font_h = c.hud_font_h;
    auto& trail_begin = c.trail_begin;
    auto& world_end = c.world_end;

    // ---- 以下 lambda 与本文件 build_frame 中的定义逐字相同（跨函数调用，复制以保持零行为差异）----
    auto set_topo = [&](D3D12_PRIMITIVE_TOPOLOGY t) { if (t != cur_topo) { cmd_->IASetPrimitiveTopology(t); cur_topo = t; } };
    auto set_pso = [&](ID3D12PipelineState* p) { if (p != cur_pso) { cmd_->SetPipelineState(p); cur_pso = p; } };
    auto set_root = [&](ID3D12RootSignature* r) { if (r != cur_root) { cmd_->SetGraphicsRootSignature(r); cur_root = r; } };

    // Pass 1: World -> offscreen scene_rt_
c.heaps[0] = srv_heap_;   // 原 heaps[] = { srv_heap_ }
    cmd_->SetDescriptorHeaps(1, heaps);
    if (bgsep && !hom_accum) cmd_->OMSetRenderTargets(1, &bg_rtv, FALSE, nullptr);

    // bgVideo 视频背景层（Unity VideoPlayer CameraFarPlane on BGStaticCam，VideoAspectRatio.FitHorizontally）
    if (bg_vid_.visible && bg_vid_.has_frame && bg_vid_.tex.res) {
        const float vid_aspect = static_cast<float>(bg_vid_.orig_w) /
                                 static_cast<float>(std::max<UINT>(1u, bg_vid_.orig_h));
        SpriteConstants sc{};
        sc.cam_x = 0.0f; sc.cam_y = 0.0f;
        sc.cam_cos = 1.0f; sc.cam_sin = 0.0f;
        sc.scale_x = 1.0f; sc.scale_y = 1.0f;
        sc.sp_x = 0.0f; sc.sp_y = 0.0f;
        sc.half_w = 1.0f;
        sc.half_h = static_cast<float>(aspect) / vid_aspect;
        sc.sp_cos = 1.0f; sc.sp_sin = 0.0f;
        sc.tile_x = 1.0f; sc.tile_y = 1.0f;
        sc.rel_to = 1.0f;
        sc.premul = 0.0f;
        sc.r = 1.0f; sc.g = 1.0f; sc.b = 1.0f; sc.a = 1.0f;

        set_pso(sprite_pso_alpha_);
        set_root(sprite_root_sig_);
        D3D12_GPU_DESCRIPTOR_HANDLE gh = srv_heap_->GetGPUDescriptorHandleForHeapStart();
        gh.ptr += static_cast<SIZE_T>(BG_VIDEO_SRV_SLOT) * srv_inc_;
        cmd_->SetGraphicsRootDescriptorTable(1, gh);
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        cmd_->DrawInstanced(4, 1, 0, 0);
    }

    // 6.315：CustomBackground 图像层（画在默认背景之前，占据背景相机那一层）。
    //   真值 scrCustomBackgroundSprite.cs:58-85：FitToScreen 时 `displayedSprite.size =
    //   (2*ortho*aspect, 2*ortho)` —— 拉伸铺满相机视口、不保比例；imageColor 乘 sprite.color；
    //   lockRot 时随相机转，否则恒 identity。BURN 的 10 条全是 FitToScreen/scaling100/lockRot true。
    //   Unscaled / Tiled 各自需要 originalSize/PPU 口径，真值未取全前不落猜测实现。
    if (vfx_.bg_img_id >= 0 &&
        !EngineConfig::get().raw("HYPERORBIT_NOBGIMG") &&
        static_cast<size_t>(vfx_.bg_img_id) < deco_textures_.size()) {
        const GpuTexture& bgt = deco_textures_[static_cast<size_t>(vfx_.bg_img_id)];
        if (EngineConfig::get().raw("HYPERORBIT_BGDBG")) {
            std::fprintf(stderr, "[BgImg] id=%d mode=%d lock=%d scale=%.2f res=%p slot=%u orig=%ux%u half=%.3f,%.3f\n",
                         static_cast<int>(vfx_.bg_img_id), static_cast<int>(vfx_.bg_img_mode),
                         static_cast<int>(vfx_.bg_img_lock_rot), static_cast<double>(vfx_.bg_img_scaling),
                         static_cast<void*>(bgt.res), bgt.srv_slot, bgt.orig_w, bgt.orig_h,
                         c.units_half_w, c.units_half_h);
        }
        if (bgt.res && !EngineConfig::get().raw("HYPERORBIT_BGNODRAW")) {
            const float fw = static_cast<float>(c.units_half_w);
            const float fh = static_cast<float>(c.units_half_h);
            // 贴图像素 → 世界单位：与装饰同一个 PPU（TextureManager.GetOrAddSprite 同一把尺子，
            //   见 5503 行 kDecoPpu=150 的取证）。原版 imgSize = rect.size / pixelsPerUnit。
            const float iw = static_cast<float>(bgt.orig_w) / deco_ppu;
            const float ih = static_cast<float>(bgt.orig_h) / deco_ppu;
            const bool has_orig = (bgt.orig_w > 0 && bgt.orig_h > 0 && vfx_.bg_orig_w > 0.0f && vfx_.bg_orig_h > 0.0f);
            const float tex_scl_x = has_orig ? (vfx_.bg_orig_w / static_cast<float>(bgt.orig_w)) : 1.0f;
            const float tex_scl_y = has_orig ? (vfx_.bg_orig_h / static_cast<float>(bgt.orig_h)) : 1.0f;
            const float scl_x = vfx_.bg_img_scaling * tex_scl_x;
            const float scl_y = vfx_.bg_img_scaling * tex_scl_y;
            const int mode = static_cast<int>(vfx_.bg_img_mode);
            const bool loop = vfx_.bg_img_loop != 0;
            if (fw > 1e-6f && fh > 1e-6f && iw > 1e-6f && ih > 1e-6f) {
                SpriteConstants sc{};
                float half_w = fw * scl_x, half_h = fh * scl_y;   // FitToScreen
                float tile_x = 1.0f, tile_y = 1.0f;
                float ux = 2.0f * fw * scl_x, uy = 2.0f * fh * scl_y;  // 一个重复单位（世界单位）
                // 非平铺 + loopBG：原版在 !tiled && looping 时均开 3×3 副本（scrCustomBackgroundSprite.cs:76-84, 245）
                int cells = loop ? 3 : 1;
                if (mode == 1) {
                    // Unscaled：size = imgSize（scrCustomBackgroundSprite.cs:80）
                    half_w = iw * 0.5f * scl_x;
                    half_h = ih * 0.5f * scl_y;
                    ux = iw * scl_x;
                    uy = ih * scl_y;
                } else if (mode == 2) {
                    // Tiled：num = ceil(视口/(imgSize*textureScaleMultiplier))，向上取偶（不除以 scalingRatio，scrCustomBackgroundSprite.cs:65-75）
                    auto even_up = [](float v) { int n = static_cast<int>(std::ceil(v)); if (n % 2) n++; return std::max(1, n); };
                    const int nx = even_up(2.0f * fw / (iw * std::max(1e-4f, std::abs(tex_scl_x))));
                    const int ny = even_up(2.0f * fh / (ih * std::max(1e-4f, std::abs(tex_scl_y))));
                    const float w = static_cast<float>(nx) * iw;
                    const float h = static_cast<float>(ny) * ih;
                    half_w = w * 0.5f * scl_x;
                    half_h = h * 0.5f * scl_y;
                    ux = w * scl_x;
                    uy = h * scl_y;
                    tile_x = static_cast<float>(nx) * (loop ? 3.0f : 1.0f);
                    tile_y = static_cast<float>(ny) * (loop ? 3.0f : 1.0f);
                    if (loop) { half_w *= 3.0f; half_h *= 3.0f; }
                    cells = 1;
                }
                // 循环背景的整格步进：原版 LateUpdate 里相机越过 ±num3/±num4 就把整组 sprite
                //   平移一个重复单位（并改 parallax.posCamAtStart），视觉上等价于
                //   「组中心 = round(cam/单位)*单位」。mode 0 图铺满视口，步进看不出差别，直接置 0。
                // SRC: scrParallax.cs:89 + scrCustomBackgroundSprite.cs:91-194
                //   位置跟随严格由 parallax 决定（FitToScreen 时为 1.0），与 lockRot 解耦；
                //   loop && mode != 0 时相机越过半格即平移一个重复单位，等价于「以视差基准为中心对 (cam - base) 按单位取整」；
                //   lockRot 仅控制旋转（true 时随相机旋转、屏幕上恒正立；false 时世界空间恒 identity）。
                const bool lock = vfx_.bg_img_lock_rot != 0;
                const double orot = cam.rot_deg * (PI / 180.0);
                const double pxf = (mode == 0) ? 1.0 : static_cast<double>(vfx_.bg_img_par_x) / 100.0;
                const double pyf = (mode == 0) ? 1.0 : static_cast<double>(vfx_.bg_img_par_y) / 100.0;
                const double bx = cam_x * pxf;
                const double by = cam_y * pyf;
                const double step_x = (loop && mode != 0) ? static_cast<double>(ux) : 0.0;
                const double step_y = (loop && mode != 0) ? static_cast<double>(uy) : 0.0;
                const double cx0 = (step_x > 1e-9) ? (bx + std::round((cam_x - bx) / step_x) * step_x) : bx;
                const double cy0 = (step_y > 1e-9) ? (by + std::round((cam_y - by) / step_y) * step_y) : by;
                const double cam_c = std::cos(orot), cam_s = std::sin(orot);
                const double sp_c = lock ? cam_c : 1.0;
                const double sp_s = lock ? cam_s : 0.0;
                sc.cam_x = static_cast<float>(cam_x);
                sc.cam_y = static_cast<float>(cam_y);
                // lockRot=true 时 sprite 是相机的子物体：世界空间里随相机转，但**屏幕空间里恒正立**。
                // 我们是把相机旋转烘进 sp 变换的，所以这里必须取 identity，否则转相机时四角出黑边。
                sc.cam_cos = static_cast<float>(cam_c);
                sc.cam_sin = static_cast<float>(cam_s);
                sc.scale_x = 1.0f / fw;
                sc.scale_y = 1.0f / fh;
                sc.sp_x = 0.0f;
                sc.sp_y = 0.0f;
                sc.half_w = half_w;
                sc.half_h = half_h;
                sc.sp_cos = static_cast<float>(sp_c);
                sc.sp_sin = static_cast<float>(sp_s);
                sc.tile_x = tile_x;
                sc.tile_y = tile_y;
                sc.rel_to = 0.0f;
                sc.premul = 0.0f;
                sc.r = vfx_.bg_img_color[0];
                sc.g = vfx_.bg_img_color[1];
                sc.b = vfx_.bg_img_color[2];
                sc.a = vfx_.bg_img_color[3];

                // imageSmoothing=false ⇒ 原版 SetPointSamplingVariant(true)：点采样变体
                set_pso(vfx_.bg_img_smooth ? sprite_pso_alpha_ : sprite_pso_alpha_point_);
                set_root(sprite_root_sig_);
                D3D12_GPU_DESCRIPTOR_HANDLE gh = srv_heap_->GetGPUDescriptorHandleForHeapStart();
                gh.ptr += static_cast<SIZE_T>(bgt.srv_slot) * srv_inc_;
                cmd_->SetGraphicsRootDescriptorTable(1, gh);
                set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
                const int half_cells = cells / 2;
                for (int j = -half_cells; j <= half_cells; ++j) {
                    for (int i = -half_cells; i <= half_cells; ++i) {
                        const double ox = static_cast<double>(i) * ux;
                        const double oy = static_cast<double>(j) * uy;
                        const double wx = cx0 + ox * sp_c - oy * sp_s;
                        const double wy = cy0 + ox * sp_s + oy * sp_c;
                        sc.sp_x = static_cast<float>(wx);
                        sc.sp_y = static_cast<float>(wy);
                        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
                        cmd_->DrawInstanced(4, 1, 0, 0);
                    }
                }
            }
        }
    }

    // 原版默认背景（TutorialBackground1, level4 GO 250）：
    //   1) BGStaticCam (depth=-1.63, orthoSize=5.0 固定不随 zoom 缩放, layer=11): opt_background_tile
    //   2) BGMovingCam (depth=-1.11, scrMatchCameraSize 随 zoom 缩放, layer=10): opt_tutorial_grayscale_a..i
    //   之后才绘 bg_flash (layer=10 Default) -> 装饰/砖块 (主 Camera depth=-1.0) -> PostPS (×0.70)。
    // ── TutorialBackground 的落砖抽动（DOPunchScale）──────────────────────────
    // SRC: TutorialBackground.cs:59-80 LateUpdate —— 当 controller.currentFloorID > lastFloorID
    //   或（state==Countdown && Time.frameCount == conductor.onBeatFrame）时，
    //   对 elements 里每个元素以 Random.value < 0.3f 概率执行
    //     element.DOPunchScale(startScales[i] * 0.1f, crotchetAtStart / 2f, 5)   // elasticity 默认 1
    // 曲线真值 = DOTween.dll IL（DOTween::Punch，dncil 反汇编）：
    //   elasticity=Clamp01(elasticity)
    //   mag0=|punch|; n=max(2,(int)(vibrato*duration)); step=mag0/n
    //   w[0]=punch
    //   for i>=1 且 i<n-1:  i 偶 -> ClampMagnitude(punch, mag_i)
    //                       i 奇 -> -ClampMagnitude(punch, mag_i*elasticity)
    //                       （每次迭代末 mag -= step）
    //   w[n-1]=0；段时长 durs[i]=duration*(i+1)/n 归一化到总和=duration
    //   末了 ToArray(...).NoFrom().SetSpecialStartupMode(3) ⇒ 路点是**相对起始值的增量**，
    //   每段用 DOTween.defaultEaseType（OutQuad）插值。
    // 触发时刻 = 落到新砖的那一帧；倒计时期间每拍一次。
    //   随机源原版用 UnityEngine.Random（不可复现），我方按 (拍/砖序号, 元素序号) 哈希取
    //   uniform[0,1)，同一砖同一元素结果恒定 —— 分布一致、可逐帧复现。
    const double t_now = hud.time_sec;
    // 6.640：倒计时里"每拍一次"的道具冲击必须与 countdown_ns / 音频 hi-hat 同一格点：
    //   原来写 60/max(1,|bpm|) 丢了 pitch，pitch != 100% 时视觉节拍率先与鼓点错相。
    const double crotchet0 = ho::time::beat_s(chart.settings.bpm,
                                              ho::time::pitch_mul(chart.settings.song_pitch));
    const double punch_dur = crotchet0 * 0.5;
    const double countdown_s = static_cast<double>(chart.countdown_ns) / 1e9;
    double punch_t0 = 0.0;
    int64_t punch_key = 0;
    if (t_now >= 0.0 && t_now < countdown_s) {
        const double k = std::floor(std::max(0.0, t_now) / crotchet0);
        punch_t0 = k * crotchet0;
        punch_key = -1 - static_cast<int64_t>(k);
    } else if (!chart.tiles.empty()) {
        const size_t cur = static_cast<size_t>(std::min<int64_t>(
            ap.cur_tile, static_cast<int64_t>(chart.tiles.size()) - 1));
        punch_t0 = static_cast<double>(chart.tiles[cur].t_ns) / 1e9;
        punch_key = static_cast<int64_t>(cur) + 1;
    }
    const double punch_age = t_now - punch_t0;
    // HYPERORBIT_PUNCH：仅取证用 —— 未设=按源码 0.3 概率；"0"=关闭；"1"=强制全中
    static const int punch_mode = [] {
        const char* e = std::getenv("HYPERORBIT_PUNCH");
        if (!e || !*e) return -1;
        return e[0] == '0' ? 0 : 1;
    }();

    auto punch_wave = [&](int elem) -> double {
        if (punch_mode == 0) return 0.0;
        if (punch_age < 0.0 || punch_age >= punch_dur) return 0.0;
        if (punch_mode < 0) {
            uint64_t x = static_cast<uint64_t>(punch_key) * 0x9E3779B97F4A7C15ull
                       + static_cast<uint64_t>(elem) * 0xC2B2AE3D27D4EB4Full;
            x ^= x >> 30; x *= 0xBF58476D1CE4E5B9ull;
            x ^= x >> 27; x *= 0x94D049BB133111EBull;
            x ^= x >> 31;
            if (static_cast<double>(x >> 11) * (1.0 / 9007199254740992.0) >= 0.3) return 0.0;
        }
        constexpr int k_vibrato = 5;
        constexpr double k_elasticity = 1.0;   // DOPunchScale 未传，DOTween 默认 1
        int n = static_cast<int>(k_vibrato * punch_dur);
        if (n < 2) n = 2;
        // 段时长归一化：raw=(i+1)/n*dur，总和=dur*sum((i+1)/n)
        double raw_total = 0.0;
        for (int i = 0; i < n; ++i) raw_total += punch_dur * static_cast<double>(i + 1) / n;
        const double seg_norm = punch_dur / raw_total;
        double acc = 0.0;
        double prev = 0.0;          // 起始增量为 0（NoFrom）
        double mag = 1.0;           // |punch| 归一化
        const double step = 1.0 / n;
        for (int i = 0; i < n; ++i) {
            double w;
            if (i == n - 1) w = 0.0;
            else if (i == 0) w = 1.0;
            else w = (i % 2 == 0) ? mag : -(mag * k_elasticity);
            const double d = punch_dur * static_cast<double>(i + 1) / n * seg_norm;
            if (punch_age < acc + d || i == n - 1) {
                double u = d > 0.0 ? (punch_age - acc) / d : 1.0;
                u = u < 0.0 ? 0.0 : (u > 1.0 ? 1.0 : u);
                const double e = 1.0 - (1.0 - u) * (1.0 - u);   // OutQuad
                return prev + (w - prev) * e;
            }
            acc += d;
            prev = w;
            mag -= step;
        }
        return 0.0;
    };

    if (vfx_.default_bg_visible) {
        constexpr float kPi = 3.14159265358979323846f;
        constexpr float kDegToRad = kPi / 180.0f;
        const float kUnitScale = (chart.settings.tile_size > 1e-4f) ? chart.settings.tile_size : 1.5f;   // 1 HO 单位 = tile_size Unity 世界单位
        // HYPERORBIT_PUNCH_DBG=1：把抽动曲线数值打到 stderr（取证用，默认关）
        static const bool punch_dbg = [] {
            const char* e = std::getenv("HYPERORBIT_PUNCH_DBG");
            return e && *e && e[0] != '0';
        }();
        if (punch_dbg) {
            std::fprintf(stderr, "[Punch] t=%.3f key=%lld t0=%.3f age=%.4f dur=%.4f w[h]=%.5f w[a]=%.5f\n",
                         t_now, static_cast<long long>(punch_key), punch_t0, punch_age, punch_dur,
                         punch_wave(7), punch_wave(0));
        }

        if (chart.settings.bg_default_tile && builtin_sprites_[BS_BG_SQUARE].res) {
            float tc[4]{};
            unpack_rgba(chart.settings.bg_default_tile_color, tc);
            const double static_half_h = 5.0 / static_cast<double>(kUnitScale);
            const double static_half_w = static_half_h * aspect;
            constexpr float kTileSizeX = 13.126585f;
            constexpr float kTileSizeY = 12.5f;
            constexpr float kTileScale = 1.8714f;
            constexpr float kTileTexUnits = 0.48f;   // 48 px / PPU 100
            constexpr float kTileRotRad = 29.1561f * kDegToRad;

            SpriteConstants sc{};
            sc.cam_x = 0.0f;
            sc.cam_y = 0.0f;
            sc.cam_cos = fc.cos_r;
            sc.cam_sin = fc.sin_r;
            sc.scale_x = static_cast<float>(1.0 / static_half_w);
            sc.scale_y = static_cast<float>(1.0 / static_half_h);
            const float tile_v_phase = (kTileSizeY / kTileTexUnits) - std::floor(kTileSizeY / kTileTexUnits);
            const float shift_v = -tile_v_phase * (kTileTexUnits * kTileScale / kUnitScale);
            sc.sp_x = -shift_v * std::sin(kTileRotRad);
            sc.sp_y =  shift_v * std::cos(kTileRotRad);
            sc.half_w = (kTileSizeX * kTileScale * 0.5f) / kUnitScale;
            sc.half_h = (kTileSizeY * kTileScale * 0.5f) / kUnitScale;
            sc.sp_cos = std::cos(kTileRotRad);
            sc.sp_sin = std::sin(kTileRotRad);
            sc.tile_x = kTileSizeX / kTileTexUnits;
            sc.tile_y = kTileSizeY / kTileTexUnits;
            sc.rel_to = 0.0f;
            sc.premul = 0.0f;
            // SetTileColor(levelData.bgDefaultBGTileColor) 是整条 Color，alpha 也吃设置（原来写死 1.0）
            sc.r = tc[0]; sc.g = tc[1]; sc.b = tc[2]; sc.a = tc[3];

            set_pso(sprite_pso_alpha_point_ ? sprite_pso_alpha_point_ : sprite_pso_alpha_);
            set_root(sprite_root_sig_);
            cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
            D3D12_GPU_DESCRIPTOR_HANDLE gh = srv_heap_->GetGPUDescriptorHandleForHeapStart();
            gh.ptr += static_cast<SIZE_T>(builtin_sprites_[BS_BG_SQUARE].srv_slot) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(1, gh);
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            cmd_->DrawInstanced(4, 1, 0, 0);
        }

        if (chart.settings.bg_default_shape_type != 2 && builtin_sprites_[BS_TILE_CEMENT].res) {
            // 几何/颜色 = 场景实例真值（level4 = scnGame 里 TutorialBackground1 的子物体，
            //   UnityPy 读 Transform.localPosition/localScale/rotZ + SpriteRenderer.m_Color），
            //   元素贴图 = whitesquare（1×1, PPU 1 ⇒ 世界尺寸 = localScale）。
            //   idx = TutorialBackground.Awake 里 elements 的序号（a,b,c,d,e,f,g,h,i），只用于抽动随机种子。
            struct DefaultShapeSpec {
                float x, y, rot_deg, sx, sy;
                float r, g, b, a;
                int idx;
            };
            static const DefaultShapeSpec kShapes[8] = {
                {  7.4315f, -4.2120f,  0.0000f,  3.8004f, 1.2447f, 0.2870f, 0.1635f, 0.2725f, 0.5590f, 0 }, // a
                {  9.2560f, -3.6660f,  0.0000f,  3.0019f, 1.0000f, 0.0131f, 0.3710f, 0.2779f, 0.3600f, 1 }, // b
                {  6.5710f,  1.1530f,  7.4898f,  3.3076f, 3.3449f, 0.0359f, 0.0493f, 0.0560f, 0.5970f, 2 }, // c
                { 10.2100f,  2.5800f,  0.0000f,  1.8328f, 1.8233f, 0.1887f, 0.1369f, 0.0000f, 0.6970f, 3 }, // d
                {  8.7290f,  3.0070f,  0.0000f,  1.5438f, 1.5342f, 0.2057f, 0.1263f, 0.2310f, 0.4090f, 4 }, // e
                {  5.9700f,  2.1000f, -6.7256f, 12.2800f, 0.0800f, 0.1290f, 0.2036f, 0.2240f, 0.4840f, 6 }, // g
                {  7.4500f, -2.7290f,  4.1305f, 21.9698f, 0.0685f, 0.1984f, 0.1947f, 0.3220f, 0.7590f, 7 }, // h
                {  6.7428f,  2.4750f,  8.2761f, 11.8401f, 0.0813f, 0.3010f, 0.2037f, 0.2771f, 0.6160f, 8 }, // i
            };
            const bool single_col = (chart.settings.bg_default_shape_type == 1);
            float sh_col[4]{};
            unpack_rgba(chart.settings.bg_default_shape_color, sh_col);

            const float par_cam_x = fc.cam_x * 0.5f;
            const float par_cam_y = fc.cam_y * 0.5f;

            set_pso(sprite_pso_alpha_);
            set_root(sprite_root_sig_);
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);

            D3D12_GPU_DESCRIPTOR_HANDLE white_gh = srv_heap_->GetGPUDescriptorHandleForHeapStart();
            white_gh.ptr += static_cast<SIZE_T>(builtin_sprites_[BS_TILE_CEMENT].srv_slot) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(1, white_gh);

            for (const auto& s : kShapes) {
                const double pw = punch_wave(s.idx);
                const float pscale = static_cast<float>(1.0 + 0.1 * pw);   // startScale + startScale*0.1*wave
                SpriteConstants sc{};
                sc.cam_x = fc.cam_x;
                sc.cam_y = fc.cam_y;
                sc.cam_cos = fc.cos_r;
                sc.cam_sin = fc.sin_r;
                sc.scale_x = fc.scale_x;
                sc.scale_y = fc.scale_y;
                sc.sp_x = par_cam_x + s.x / kUnitScale;
                sc.sp_y = par_cam_y + s.y / kUnitScale;
                sc.half_w = (s.sx * 0.5f * pscale) / kUnitScale;
                sc.half_h = (s.sy * 0.5f * pscale) / kUnitScale;
                const float r_rad = s.rot_deg * kDegToRad;
                sc.sp_cos = std::cos(r_rad);
                sc.sp_sin = std::sin(r_rad);
                sc.tile_x = 1.0f;
                sc.tile_y = 1.0f;
                sc.rel_to = 0.0f;
                sc.premul = 0.0f;
                sc.r = single_col ? sh_col[0] : s.r;
                sc.g = single_col ? sh_col[1] : s.g;
                sc.b = single_col ? sh_col[2] : s.b;
                sc.a = s.a;
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
                cmd_->DrawInstanced(4, 1, 0, 0);
            }

            if (builtin_sprites_[BS_BG_TRIANGLE].res) {
                D3D12_GPU_DESCRIPTOR_HANDLE tri_gh = srv_heap_->GetGPUDescriptorHandleForHeapStart();
                tri_gh.ptr += static_cast<SIZE_T>(builtin_sprites_[BS_BG_TRIANGLE].srv_slot) * srv_inc_;
                cmd_->SetGraphicsRootDescriptorTable(1, tri_gh);

                SpriteConstants sc{};
                sc.cam_x = fc.cam_x;
                sc.cam_y = fc.cam_y;
                sc.cam_cos = fc.cos_r;
                sc.cam_sin = fc.sin_r;
                sc.scale_x = fc.scale_x;
                sc.scale_y = fc.scale_y;
                // 三角形网格 opt_tutorial_grayscale_f：prefab 真值 —— pos(-3.4030,-3.6120)
                //   rotZ 158.0441（= 场景里 -201.9559）、localScale(1.6036,1.6036,1.7502)、
                //   Mesh "Plane" 3 顶点 (-0.0065,0,-0.5748)/(-1,0,1)/(1,0,1)。
                //   材质不是 prefab 里那份 triangleWorld9（灰 0.2941）：scnGame 场景实例把
                //   m_Materials 覆盖成 pathID 56（资产名 SparksGold / 材质名 triangleWorld1），
                //   _Color = (0.2940,0.224824,0.0,0.391)，_MainTex 为空 ⇒ 纯色暖褐。
                //   贴图 tutorial_triangle.png 是这块网格的烘焙，quad 覆盖其包围盒；
                //   抽动时按**物体原点**缩放（localScale 乘的是网格坐标）。
                const double pw_tri = punch_wave(5);
                const float tri_scale = static_cast<float>(1.0 + 0.1 * pw_tri);
                sc.sp_x = par_cam_x + (-3.4030f + (-0.654385f) * tri_scale) / kUnitScale;
                sc.sp_y = par_cam_y + (-3.6120f + (-0.646865f) * tri_scale) / kUnitScale;
                sc.half_w = (1.487295f * tri_scale) / kUnitScale;
                sc.half_h = (1.575965f * tri_scale) / kUnitScale;
                sc.sp_cos = 1.0f;
                sc.sp_sin = 0.0f;
                sc.tile_x = 1.0f;
                sc.tile_y = 1.0f;
                sc.rel_to = 0.0f;
                sc.premul = 0.0f;
                sc.r = single_col ? sh_col[0] : 0.2940f;
                sc.g = single_col ? sh_col[1] : 0.224824f;
                sc.b = single_col ? sh_col[2] : 0.0f;
                sc.a = 0.3910f;
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
                cmd_->DrawInstanced(4, 1, 0, 0);
            }
        }
    }

    if (bg_flash_end > 0 && !hom_accum) {
        set_pso(pso_);
        set_root(root_sig_);
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(FrameConstants) / 4, &fc, 0);
        cmd_->SetGraphicsRootShaderResourceView(1, inst_upload_->GetGPUVirtualAddress() + offset_bytes);
        cmd_->SetGraphicsRootShaderResourceView(3, ident_slots_->GetGPUVirtualAddress());
        cmd_->SetGraphicsRootDescriptorTable(2, tile_tex_h);
        cmd_->SetGraphicsRootDescriptorTable(6, tilenone_h);
        cmd_->SetGraphicsRootDescriptorTable(7, gem_h);
        cmd_->SetGraphicsRootDescriptorTable(8, hud_font_h);
        {
            UINT c[4] = { 0u, 0u, 0u, 0u };
            cmd_->SetGraphicsRoot32BitConstants(5, 4, c, 0);
            cmd_->SetGraphicsRootShaderResourceView(4, ident_slots_->GetGPUVirtualAddress());
        }
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        cmd_->DrawInstanced(4, static_cast<UINT>(bg_flash_end), 0, 0);
    }
    // 6.658：背景层（BGMovingCam）也走"逐组件一次全屏 Blit"的链，而不是把整层滤镜塞进一趟合并 PS。
    //   顺序 = 背景组件链（post_seq_table.h 同一张 pass 表 + filter_rank_adv_bg 首现序）。
    //   与前景链的差别：没有 VideoBloom / ScreenTile / ScreenScroll / legacy Arcade 这些前景专属组件；
    //   第一趟 src_mode=0（gScene over gSceneBg + ExtraRotation），之后在 W1/W2 间乒乓。
    //   链尾把结果 CopyResource 回 scene_rt_，调用方照旧按"scene_rt_ 已是背景成片"往下走。
    // 调试开关：HYPERORBIT_BGSEQ=0 强制回退旧单趟合并（对拍用）
    static const bool kBgSeqOff = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_BGSEQ");
        return s != nullptr && std::atoi(s) == 0;
    }();
    auto record_bg_post_chain = [&]() {
        if (scene_rt_ == nullptr || w1_rt_ == nullptr || w2_rt_ == nullptr ||
            post_pso_ == nullptr || post_cb_upload_ == nullptr || post_cb_mapped_ == nullptr) return false;
        const bool buse_fps_prev = hud.fps_event_active && mb_prev_valid_ && (mb_prev_fps_gen_ == hud.fps_event_gen);
        CameraState bpmb_eff = buse_fps_prev ? cam : (prev_cam_ ? *prev_cam_ : cam);
        double bmb_psize = 0.0, bprev_shx = 0.0, bprev_shy = 0.0;
        if (buse_fps_prev) {
            bpmb_eff.world_x = mb_prev_x_;
            bpmb_eff.world_y = mb_prev_y_;
            bpmb_eff.rot_deg = mb_prev_rot_;
            bpmb_eff.cam_inverted = false;
            bmb_psize = mb_prev_size_;
        } else {
            bmb_psize = ortho_c_for_chart(chart) * (compute_eff_zoom(bpmb_eff.zoom, user_zoom) / 100.0);
            bprev_shx = vfx_.shake_dx + vfx_.cam_dx;
            bprev_shy = vfx_.shake_dy + vfx_.cam_dy;
        }

        // ---- 组链 ----
        std::vector<std::pair<size_t, float>> chain;
        bool unhandled = false;
        for (const auto& d : kPostSeqDefs) {
            if (post_seq_filter_on(bg_vfx_, d)) chain.emplace_back(d.id, bg_vfx_.filter_val[d.id]);
        }
        for (size_t g = 0; g < VfxState::kGenFilterCap; ++g) {
            if (bg_vfx_.gen[g].on) chain.emplace_back(static_cast<size_t>(FilterType::GenFirst) + g, 1.0f);
        }
        if (bg_vfx_.chroma_on) chain.emplace_back(kChroma2Id, 1.0f);
        if (bg_vfx_.blur_movie > 0.5f && bg_vfx_.blur_radius > 0.0f)
            chain.emplace_back(kBlurMovieId, bg_vfx_.blur_radius);
        // 表外的背景滤镜：没有对应的单趟语义（ExtraRotation/WideScreen/Vignette 是末段的事）⇒ 回退旧合并路径
        for (size_t i = 1; i < static_cast<size_t>(FilterType::GenFirst); ++i) {
            if (i == static_cast<size_t>(FilterType::ExtraRotation) ||
                i == static_cast<size_t>(FilterType::WideScreenH) ||
                i == static_cast<size_t>(FilterType::WideScreenV) ||
                i == static_cast<size_t>(FilterType::WideScreenCircle) ||
                i == static_cast<size_t>(FilterType::WideScreenHV) ||
                i == static_cast<size_t>(FilterType::Vignette)) continue;
            bool known = false;
            for (const auto& d : kPostSeqDefs) if (d.id == i) { known = true; break; }
            if (!known && std::abs(bg_vfx_.filter_val[i] - post_seq_neutral(i)) > 1e-6f) {
                unhandled = true;
                if (EngineConfig::get().raw("HYPERORBIT_SEQDBG"))
                    std::fprintf(stderr, "[BgSeq] unhandled idx=%zu val=%.3f\n", i,
                                 static_cast<double>(bg_vfx_.filter_val[i]));
                break;
            }
        }
        // 背景组件是加载期 AddComponent 的动态段：顺序 = 谱面里首次出现的先后
        std::stable_sort(chain.begin(), chain.end(), [&](const auto& a, const auto& b) {
            auto key = [&](size_t id) -> int {
                if (id == kChroma2Id)
                    return 5000 + static_cast<int>(bg_vfx_.filter_rank_adv_bg[static_cast<size_t>(FilterType::Aberration)]);
                if (id == kBlurMovieId)
                    return 5000 + static_cast<int>(bg_vfx_.filter_rank_adv_bg[static_cast<size_t>(FilterType::Blur)]);
                if (id >= static_cast<size_t>(FilterType::GenFirst))
                    return 5000 + static_cast<int>(bg_vfx_.filter_rank_adv_bg[id]);
                return 5000 + static_cast<int>(bg_vfx_.filter_rank_adv_bg[id]);
            };
            return key(a.first) < key(b.first);
        });
        const bool dbg = EngineConfig::get().raw("HYPERORBIT_SEQDBG") != nullptr;
        if (dbg) {
            std::fprintf(stderr, "[BgSeq] chain t=%.3f n=%zu unhandled=%d:", hud.time_sec, chain.size(), unhandled ? 1 : 0);
            for (const auto& it : chain) {
                if (it.first == kChroma2Id) std::fprintf(stderr, " chroma2");
                else if (it.first == kBlurMovieId) std::fprintf(stderr, " blurmovie(%.4f)", static_cast<double>(it.second));
                else std::fprintf(stderr, " %zu(%.3f/%u)", it.first, static_cast<double>(it.second),
                                  static_cast<unsigned>(bg_vfx_.filter_rank_adv_bg[it.first]));
            }
            std::fprintf(stderr, "\n");
        }
        if (chain.empty()) return true;   // 没有可成趟的组件（例如只有 ExtraRotation）⇒ 交给旧合并路径

        // 单趟状态：只开这一支，其余归中性
        auto bg_pass_state = [&](size_t id) {
            VfxPostScalars one = static_cast<const VfxPostScalars&>(bg_vfx_);
            for (const auto& d : kPostSeqDefs) {
                if (d.id == id) continue;
                one.filter_val[d.id] = post_seq_neutral(d.id);
                if (d.gate != nullptr) one.*(d.gate) = false;
            }
            one.arcade_on = false;
            one.arcade_on_leg = false;
            one.arcade_on_adv = false;
            for (size_t g = 0; g < VfxState::kGenFilterCap; ++g) {
                if (id != static_cast<size_t>(FilterType::GenFirst) + g) one.gen[g].on = false;
            }
            if (id == kBlurMovieId) {
                VfxPostScalars m = neutral_post_vfx();
                m.blur_movie = bg_vfx_.blur_movie;
                m.blur_radius = bg_vfx_.blur_radius;
                m.blur_factor = bg_vfx_.blur_factor;
                m.blur_fast = bg_vfx_.blur_fast;
                one = m;
            } else if (id == kChroma2Id) {
                VfxPostScalars ch = neutral_post_vfx();
                ch.chroma_on = bg_vfx_.chroma_on;
                ch.chroma_a = bg_vfx_.chroma_a;
                ch.chroma_fade = bg_vfx_.chroma_fade;
                ch.chroma_zoom = bg_vfx_.chroma_zoom;
                ch.chroma_speed = bg_vfx_.chroma_speed;
                one = ch;
            } else {
                one.filter_val[id] = bg_vfx_.filter_val[id];
                if (id == static_cast<size_t>(FilterType::Arcade)) {
                    one.arcade_on = true;
                    one.arcade_on_adv = true;
                }
            }
            if (id != kChroma2Id) one.chroma_on = false;
            if (id != kBlurMovieId) {
                one.blur_movie = 0.0f;
                one.blur_fast = 0.0f;
            }
            one.bloom_intensity = 0.0f;
            if (id != static_cast<size_t>(FilterType::LightWater)) {
                one.lw_on = false;
                one.lw_inten = 0.0f;
            }
            if (id != static_cast<size_t>(FilterType::RadialBlur)) one.radial_blur = 0.0f;
            if (id != static_cast<size_t>(FilterType::RadialBlur16)) one.radial16_blur = 0.0f;
            if (post_seq_g2_kind(id) == 0) { one.g2_on = false; one.g2_fade = 0.0f; }
            if (post_seq_edge_kind(id) == 0) { one.edge_on = false; one.edge_fade = 0.0f; }
            one.screen_tile_x = 1.0f;
            one.screen_tile_y = 1.0f;
            one.scroll_x = 0.0f;
            one.scroll_y = 0.0f;
            one.filter_val[static_cast<size_t>(FilterType::WideScreenH)] = 0.0f;
            one.filter_val[static_cast<size_t>(FilterType::WideScreenV)] = 0.0f;
            one.ws_v_on = false;
            one.vig_on = false;
            return one;
        };

        // ---- 资源状态（本帧局部记账）----
        D3D12_RESOURCE_STATES st_w1 = w1_in_srv_ ? D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE
                                                 : D3D12_RESOURCE_STATE_RENDER_TARGET;
        D3D12_RESOURCE_STATES st_w2 = w2_in_srv_ ? D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE
                                                 : D3D12_RESOURCE_STATE_RENDER_TARGET;
        auto to_state = [&](ID3D12Resource* res, D3D12_RESOURCE_STATES& cur, D3D12_RESOURCE_STATES want) {
            if (res == nullptr || cur == want) return;
            D3D12_RESOURCE_BARRIER tb{};
            tb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            tb.Transition.pResource = res;
            tb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            tb.Transition.StateBefore = cur;
            tb.Transition.StateAfter = want;
            cmd_->ResourceBarrier(1, &tb);
            cur = want;
        };
        D3D12_RESOURCE_STATES st_scene = D3D12_RESOURCE_STATE_RENDER_TARGET;
        to_state(scene_rt_, st_scene, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);

        ID3D12Resource* last = nullptr;
        int mode = 0;
        int pass = 0;
        for (const auto& it : chain) {
            const int wi = pass % 2;
            ID3D12Resource* dst = (wi == 1) ? w2_rt_ : w1_rt_;
            D3D12_RESOURCE_STATES& dst_state = (wi == 1) ? st_w2 : st_w1;
            to_state(dst, dst_state, D3D12_RESOURCE_STATE_RENDER_TARGET);
            D3D12_CPU_DESCRIPTOR_HANDLE drtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
            drtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 6 + wi) * rtv_inc_;
            cmd_->OMSetRenderTargets(1, &drtv, FALSE, nullptr);
            cmd_->RSSetViewports(1, &c.vp);
            cmd_->RSSetScissorRects(1, &c.scissor);

            VfxPostScalars one = bg_pass_state(it.first);
            if (pass > 0) { one.er_on = false; one.er_deg = 0.0f; one.er_px = 0.0f; one.er_py = 0.0f; }
            PostConstants p = build_pc_impl(c, one, 0.0f, false, hud, cam, bpmb_eff, bmb_psize,
                                            width_, height_, bloom_tw_, bloom_th_, bloom_rt_, mb_prev_valid_,
                                            bprev_shx, bprev_shy);
            p.bloom_int = 0.0f;
            p.bloom_on = 0.0f;
            p.vignette = 0.0f;
            p.er_plane = 1.0f;              // 背景层：ExtraRotation 作用在 bg 采样上
            p.src_mode = static_cast<float>(mode);
            if (it.first == kBlurMovieId && (static_cast<int>(p.ws_flags) & 4) != 0)
                p.ws_flags -= 4.0f;        // 链上源是上一趟输出，不是 gScene 的 1/ff 副本
            if (!ensure_post_cb_capacity(static_cast<size_t>(c.post_cb_slot) + 1) ||
                post_cb_upload_ == nullptr || post_cb_mapped_ == nullptr) break;
            const size_t off = (static_cast<size_t>(frame_idx) * post_cb_cap_ + c.post_cb_slot) * POST_CB_BYTES;
            ++c.post_cb_slot;
            std::memcpy(post_cb_mapped_ + off, &p, sizeof(PostConstants));
            set_pso(post_pso_);
            set_root(post_root_sig_);
            cmd_->SetGraphicsRootConstantBufferView(0, post_cb_upload_->GetGPUVirtualAddress() + off);
            cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            cmd_->DrawInstanced(3, 1, 0, 0);
            to_state(dst, dst_state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            last = dst;
            mode = wi + 1;
            ++pass;
        }
        if (last != nullptr) {
            D3D12_RESOURCE_STATES st_last = (last == w2_rt_) ? st_w2 : st_w1;
            st_last = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            to_state(last, st_last, D3D12_RESOURCE_STATE_COPY_SOURCE);
            to_state(scene_rt_, st_scene, D3D12_RESOURCE_STATE_COPY_DEST);
            cmd_->CopyResource(scene_rt_, last);
            to_state(last, st_last, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            to_state(scene_rt_, st_scene, D3D12_RESOURCE_STATE_RENDER_TARGET);
            w1_in_srv_ = (st_w1 == D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            w2_in_srv_ = (st_w2 == D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            if (dbg) std::fprintf(stderr, "[BgSeq] t=%.3f passes=%d mode=%d\n", hud.time_sec, pass, mode);
        }
        cmd_->OMSetRenderTargets(1, &main_rtv, FALSE, nullptr);
        return unhandled;
    };

    // 旧合并路径（表外滤镜回退用）：整层滤镜一趟 PS 合成
    auto record_bg_post_merged = [&]() {
        D3D12_RESOURCE_BARRIER rb_s2r[2]{};
        UINT rb_cnt = 0;
        rb_s2r[rb_cnt].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        rb_s2r[rb_cnt].Transition.pResource = scene_rt_;
        rb_s2r[rb_cnt].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        rb_s2r[rb_cnt].Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        rb_s2r[rb_cnt].Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        ++rb_cnt;
        if (w1_in_srv_) {
            rb_s2r[rb_cnt].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            rb_s2r[rb_cnt].Transition.pResource = w1_rt_;
            rb_s2r[rb_cnt].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            rb_s2r[rb_cnt].Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            rb_s2r[rb_cnt].Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
            ++rb_cnt;
            w1_in_srv_ = false;
        }
        cmd_->ResourceBarrier(rb_cnt, rb_s2r);

        D3D12_CPU_DESCRIPTOR_HANDLE w1_rtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
        w1_rtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 6) * rtv_inc_;
        cmd_->OMSetRenderTargets(1, &w1_rtv, FALSE, nullptr);
        cmd_->RSSetViewports(1, &c.vp);
        cmd_->RSSetScissorRects(1, &c.scissor);

        const bool use_fps_prev = hud.fps_event_active && mb_prev_valid_ && (mb_prev_fps_gen_ == hud.fps_event_gen);
        CameraState pmb_eff = use_fps_prev ? cam : (prev_cam_ ? *prev_cam_ : cam);
        double mb_psize = 0.0, prev_shx = 0.0, prev_shy = 0.0;
        if (use_fps_prev) {
            pmb_eff.world_x = mb_prev_x_;
            pmb_eff.world_y = mb_prev_y_;
            pmb_eff.rot_deg = mb_prev_rot_;
            pmb_eff.cam_inverted = false;
            mb_psize = mb_prev_size_;
        } else {
            mb_psize = ortho_c_for_chart(chart) * (compute_eff_zoom(pmb_eff.zoom, user_zoom) / 100.0);
            prev_shx = vfx_.shake_dx + vfx_.cam_dx;
            prev_shy = vfx_.shake_dy + vfx_.cam_dy;
        }
        PostConstants bg_pc = build_pc_impl(c, bg_vfx_, 0.0f, false, hud, cam, pmb_eff, mb_psize,
                                            width_, height_, bloom_tw_, bloom_th_, bloom_rt_, mb_prev_valid_,
                                            prev_shx, prev_shy);
        bg_pc.bloom_int = 0.0f;
        bg_pc.bloom_on = 0.0f;
        bg_pc.vignette = 0.0f;
        bg_pc.er_plane = 1.0f;

        if (ensure_post_cb_capacity(static_cast<size_t>(c.post_cb_slot) + 1) &&
            post_cb_upload_ && post_cb_mapped_) {
            const size_t off = (static_cast<size_t>(frame_idx) * post_cb_cap_ + c.post_cb_slot) * POST_CB_BYTES;
            ++c.post_cb_slot;
            std::memcpy(post_cb_mapped_ + off, &bg_pc, sizeof(PostConstants));
            set_pso(post_pso_);
            set_root(post_root_sig_);
            cmd_->SetGraphicsRootConstantBufferView(0, post_cb_upload_->GetGPUVirtualAddress() + off);
            cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            cmd_->DrawInstanced(3, 1, 0, 0);
        }

        D3D12_RESOURCE_BARRIER cbar[2]{};
        cbar[0].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        cbar[0].Transition.pResource = w1_rt_;
        cbar[0].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        cbar[0].Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        cbar[0].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
        cbar[1].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        cbar[1].Transition.pResource = scene_rt_;
        cbar[1].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        cbar[1].Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cbar[1].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
        cmd_->ResourceBarrier(2, cbar);
        cmd_->CopyResource(scene_rt_, w1_rt_);
        cbar[0].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
        cbar[0].Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cbar[1].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
        cbar[1].Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        cmd_->ResourceBarrier(2, cbar);
        w1_in_srv_ = true;
    };

    if (bgsep && !hom_accum) {
        cmd_->OMSetRenderTargets(1, &main_rtv, FALSE, nullptr);
    } else if (c.bg_filter_active && !hom_accum && !bgsep && scene_rt_ && w1_rt_ &&
               post_pso_ && post_cb_upload_ && post_cb_mapped_) {
        if (kBgSeqOff || record_bg_post_chain()) record_bg_post_merged();
        cmd_->OMSetRenderTargets(1, &main_rtv, FALSE, nullptr);
    }
    if (cam.cam_disabled) return;

    // 2026-12-12（6.165）：贴图预算 12 太小 —— 90.0 s 原版同刻在同一像素上就能命中 54 个
    //   SpriteRenderer（bg1 / flare 31033 / huge-square Difference / rekam_* 雾层 …），
    //   我方只有 12 个贴图名额，超出的装饰直接 continue 不画 ⇒ 遮不住 310 倍拉长的 flare，
    //   整屏被那条白粉带刷成 191（原版 82）。按本谱 1006 条装饰的贴图去重数量放宽到 96。
    static const int kDecoTexBudget = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_DECOTEX");
        return (s && *s) ? std::atoi(s) : 96;
    }();
    static const double kPreupMs = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_PREUP_MS");
        return (s && *s) ? std::atof(s) : 0.4;
    }();
    pump_deco_uploads(chart, frame_idx, kPreupMs);
    int tex_budget = kDecoTexBudget;
    const double base_zoom = (chart.settings.cam_zoom > 1.0) ? chart.settings.cam_zoom : 100.0;

    int bg_iters_est = 1;
    if (hom_accum) {
        if (const char* e = EngineConfig::get().raw("HYPERORBIT_HOMBGIT")) {
            bg_iters_est = std::clamp(std::atoi(e), 1, 64);
        }
    }
    size_t sprite_i_used = 0;
    if (sprite_i_ready_) {
        const size_t est_sprite_insts =
            (vfx_.bg_decos.size() + bg_text_draws_.size()) * static_cast<size_t>(bg_iters_est) +
            vfx_.particles.size() + world_sprites_.size() +
            (popup_pso_ ? 0u : c.popup_sprite_total) +
            overlay_sprites_.size() + planet_fx_sprites_.size() + vfx_.fg_decos.size() + fg_text_draws_.size() +
            icon_draws_.size() + layer_sprites_.size();
        ensure_sprite_inst_capacity(est_sprite_insts);
    }
    const D3D12_GPU_DESCRIPTOR_HANDLE spr_hbase = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    auto get_sprite_inst_pso = [&](uint8_t bm) -> ID3D12PipelineState* {
        if (bm == 1) return sprite_i_pso_add_;
        if (bm == 2 && sprite_i_pso_screen_) return sprite_i_pso_screen_;
        if (bm == 3 && sprite_i_pso_mul_) return sprite_i_pso_mul_;
        if (bm == 4 && sprite_i_pso_diff_) return sprite_i_pso_diff_;
        return sprite_i_pso_alpha_;
    };
    bool mask_built = false;
    int32_t mask_built_depth = 0;
    std::string_view mask_built_tag;
    const bool mask_modern = vfx_.mask_modern != 0;
    bool any_depth_mask = false;
    bool any_tag_mask = false;
    for (const auto& m : vfx_.mask_decos) {
        if (!mask_modern && m.use_mask_depth) any_depth_mask = true;
    }
    // 现代 AlphaMask 路径按消费者 tag 查表（SpriteAlphaMaskUtils.UpdateAlphaMaskCache）：
    // 每个不同 tag 组合都要重建 mask 缓冲；旧版 SpriteMask 只用深度键。
    if (mask_modern) any_tag_mask = true;
    // 原版 ffxMoveDecorationsPlus/scrDecoration tags 按空格拆 token 后做 HashSet 精确命中；
    // mask target 是单个字符串（含空格也永远匹配不到 token）。
    auto mask_tag_matches = [](std::string_view mask_tgt, std::string_view item_tag) -> bool {
        if (mask_tgt.empty() || mask_tgt == "NO TAG" || item_tag.empty()) return false;
        if (item_tag == mask_tgt) return true;
        size_t k = 0;
        while (k < item_tag.size()) {
            while (k < item_tag.size() && (item_tag[k] == ' ' || item_tag[k] == '\t')) ++k;
            size_t l = k;
            while (l < item_tag.size() && item_tag[l] != ' ' && item_tag[l] != '\t') ++l;
            if (l > k && item_tag.substr(k, l - k) == mask_tgt) return true;
            k = l;
        }
        return false;
    };
    auto mask_applies = [&](const DecoRenderItem& m, int32_t target_depth, std::string_view target_tag) -> bool {
        if (mask_modern) {
            return mask_tag_matches(m.mask_target_tag, target_tag);
        }
        // 旧版 SpriteMask：maskingTarget 不参与裁剪（SpriteMask 按 sorting layer/order 范围裁剪），
        // 只有 useMaskingDepth=true（isCustomRangeActive）才按 [front, back] 排序序范围过滤。
        if (m.use_mask_depth && (target_depth < m.mask_front_depth || target_depth > m.mask_back_depth)) return false;
        return true;
    };
    auto ensure_mask_for_depth = [&](int32_t target_depth, std::string_view target_tag, D3D12_CPU_DESCRIPTOR_HANDLE restore_rtv) {
        if (!mask_rt_ || !sprite_pso_mask_write_) return;
        if (mask_built && (!any_depth_mask || mask_built_depth == target_depth) && (!any_tag_mask || mask_built_tag == target_tag)) return;
        const double t_mk0 = g_prof.on ? prof_now_ms() : 0.0;
        mask_built = true;
        mask_built_depth = target_depth;
        mask_built_tag = target_tag;

        D3D12_RESOURCE_BARRIER bm_in{};
        bm_in.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        bm_in.Transition.pResource = mask_rt_;
        bm_in.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        bm_in.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        bm_in.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        cmd_->ResourceBarrier(1, &bm_in);

        D3D12_CPU_DESCRIPTOR_HANDLE mrtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
        mrtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 5) * rtv_inc_;
        cmd_->OMSetRenderTargets(1, &mrtv, FALSE, nullptr);
        const float kZeroMask[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        cmd_->ClearRenderTargetView(mrtv, kZeroMask, 0, nullptr);

        for (const auto& m : vfx_.mask_decos) {
            if (!mask_applies(m, target_depth, target_tag)) continue;
            int mtid = ensure_deco_texture(chart, m.image_id, frame_idx, tex_budget);
            if (mtid < 0) continue;
            const GpuTexture& mgt = deco_textures_[mtid];
            const float mtw = (m.orig_w > 0.0f && m.orig_h > 0.0f) ? m.orig_w : static_cast<float>(mgt.orig_w);
            const float mth = (m.orig_w > 0.0f && m.orig_h > 0.0f) ? m.orig_h : static_cast<float>(mgt.orig_h);
            float mhw = (mtw / deco_ppu) * 0.5f * m.scale_x;
            float mhh = (mth / deco_ppu) * 0.5f * m.scale_y;
            if (m.lock_scale != 0) {
                float lock_mul = static_cast<float>(eff_zoom / base_zoom);
                mhw *= lock_mul;
                mhh *= lock_mul;
            }
            double mrot = static_cast<double>(m.rot_deg);
            if (m.rel_to != 1 && m.rel_to != 5 && m.lock_rot != 0) mrot += cam.rot_deg;
            double mdrad = mrot * (PI / 180.0);
            SpriteConstants msc{};
            msc.cam_x = dfc.cam_x;
            msc.cam_y = dfc.cam_y;
            msc.cam_cos = dfc.cos_r;
            msc.cam_sin = dfc.sin_r;
            msc.scale_x = dfc.scale_x;
            msc.scale_y = dfc.scale_y;
            msc.sp_x = static_cast<float>((cam.cam_inverted && (m.rel_to == 1 || m.rel_to == 5)) ? -m.x : m.x);
            msc.sp_y = static_cast<float>((cam.cam_inverted && (m.rel_to == 1 || m.rel_to == 5)) ? -m.y : m.y);
            msc.half_w = mhw;
            msc.half_h = mhh;
            const double m_inv = (cam.cam_inverted && (m.rel_to == 1 || m.rel_to == 5)) ? -1.0 : 1.0;
            msc.sp_cos = static_cast<float>(m_inv * std::cos(mdrad));
            msc.sp_sin = static_cast<float>(m_inv * std::sin(mdrad));
            msc.tile_x = m.tile_x;
            msc.tile_y = m.tile_y;
            msc.rel_to = (m.rel_to == 1 || m.rel_to == 5) ? 1.0f : 0.0f;
            msc.premul = 0.0f;
            msc.r = 1.0f; msc.g = 1.0f; msc.b = 1.0f; msc.a = 1.0f;
            set_pso(sprite_pso_mask_write_);
            set_root(sprite_root_sig_);
            cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &msc, 0);
            D3D12_GPU_DESCRIPTOR_HANDLE mgh = srv_heap_->GetGPUDescriptorHandleForHeapStart();
            mgh.ptr += static_cast<SIZE_T>(mgt.srv_slot) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(1, mgh);
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            cmd_->DrawInstanced(4, 1, 0, 0);
        }

        D3D12_RESOURCE_BARRIER bm_out = bm_in;
        bm_out.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        bm_out.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmd_->ResourceBarrier(1, &bm_out);
        cmd_->OMSetRenderTargets(1, &restore_rtv, FALSE, nullptr);
        if (g_prof.on) {
            const double dt = prof_now_ms() - t_mk0;
            g_prof.mask_rt_ms += dt;
            g_prof.mask_rt_cnt++;
            if (dt > g_prof.mask_rt_max) g_prof.mask_rt_max = dt;
        }
    };
    // 6.180d：装饰「人口统计」。原版 86.5 屏心命中 1054 个 SpriteRenderer（全集 21255），
    // 单个贴图族消融全为零效果 ⇒ 差值只能是「几百上千个低 α 加色精灵累积」。
    // 这里统计我方每帧 bg/fg 两条装饰批次：绘制数、α 总和、屏幕覆盖面积总和（px²，未裁剪）。
    static const bool kDecoStat = EngineConfig::get().raw("HYPERORBIT_DECOSTAT") != nullptr;
    auto draw_decos = [&](const std::vector<DecoRenderItem>& list, const char* stat_tag,
                          size_t p_begin, size_t p_end,
                          const std::vector<DepthSpriteDraw>& text_list,
                          size_t op_begin, size_t op_end,
                          size_t ob_begin, size_t ob_end) {
        if (list.empty() && p_begin >= p_end && text_list.empty() && op_begin >= op_end && ob_begin >= ob_end) return;
        double stat_sum_a = 0.0, stat_sum_px = 0.0, stat_sum_a_px = 0.0;
        int stat_drawn = 0, stat_skipped = 0;
        if (EngineConfig::get().raw("HYPERORBIT_DECOLIST")) {
            static int calls = 0;
            ++calls;
            std::fprintf(stderr, "[DecoList] call=%d n=%zu frame=%d\n", calls, list.size(), frame_idx);
        }
        static const char* kSkipImg = EngineConfig::get().raw("HYPERORBIT_SKIPIMG");   // 逗号分隔的图名子串，调试用
        // 6.223：反向开关——只画名字含该子串的装饰（定位"某张卡到底是谁画的"）
        static const char* kOnlyImg = EngineConfig::get().raw("HYPERORBIT_ONLYIMG");
        // 6.40x：按 **装饰 tag 子串**（逗号分隔）整组剔除，只用于定位哪一组装饰多画/过曝。
        //   与 SKIPIMG 的区别：SKIPIMG 匹配贴图文件名（同一张图被多个 tag 复用时切不干净），
        //   这里直接匹配 DecoRenderItem.tag（= 谱面 decorations[].tag 原文），可做到逐组 A/B。
        //   默认空字符串 = 行为完全不变。
        static const char* kSkipTag = EngineConfig::get().raw("HYPERORBIT_SKIPTAG");
        // 6.221：按层 + dep 区间二分（bg 层 1295 条单精灵消融无效，只能整段剪）
        //   HYPERORBIT_BGDEPLO / HYPERORBIT_BGDEPHI 只对 lay=bg 生效，闭区间。
        static const bool kBgDepBisect = [] {
            return EngineConfig::get().raw("HYPERORBIT_BGDEPLO") || EngineConfig::get().raw("HYPERORBIT_BGDEPHI");
        }();
        static const double kBgDepLo = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_BGDEPLO");
            return (s && *s) ? std::atof(s) : -1e9;
        }();
        static const double kBgDepHi = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_BGDEPHI");
            return (s && *s) ? std::atof(s) : 1e9;
        }();
        const bool is_bg_pass = (std::strcmp(stat_tag, "bg") == 0);
        const bool can_batch = sprite_i_ready_ && (sprite_i_used < sprite_i_cap_);
        const bool use_unify_premul = false;
        uint8_t batch_blend = 0;
        size_t batch_start = 0;
        size_t batch_count = 0;
        bool inst_cb_bound = false;
        bool spr_table_bound = false;
        float bound_premul = -1.0f;
        const D3D12_GPU_DESCRIPTOR_HANDLE heap_base = srv_heap_->GetGPUDescriptorHandleForHeapStart();
        static const bool kDecoScrSize = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_DECOSCR");
            return s && *s == '1';
        }();
        static const char* kDecoFixNdc = EngineConfig::get().raw("HYPERORBIT_DECOFIXNDC");
        static const bool kDecoList = EngineConfig::get().raw("HYPERORBIT_DECOLIST") != nullptr;
        static const bool kDecoDbg = EngineConfig::get().raw("HYPERORBIT_DECODBG") != nullptr;
        static const bool kDecoScreen = EngineConfig::get().raw("HYPERORBIT_DECOSCREEN") != nullptr;
        static const bool kBMAlpha0 = EngineConfig::get().raw("HYPERORBIT_BMALPHA0") != nullptr;
        static const bool kBMWhite = EngineConfig::get().raw("HYPERORBIT_BMWHITE") != nullptr;
        static const bool kBMDbg = EngineConfig::get().raw("HYPERORBIT_BMDBG") != nullptr;
        static const bool kBMFlushDbg = EngineConfig::get().raw("HYPERORBIT_BMDBG") != nullptr;
        static const bool kDbgScale = EngineConfig::get().raw("HYPERORBIT_DEBUG_SCALE") != nullptr;
        static const bool kGrabOpt = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_GRABOPT");
            return !s || *s != '0';
        }();
        struct ProgDrawItem {
            SpriteConstants sc;
            UINT srv_slot;
            int x0, y0, x1, y1;
            int32_t depth;
            std::string_view mask_tag;
            bool need_mask;
            bool need_grab;
        };
        std::vector<ProgDrawItem> prog_batch;
        bool prog_has_mask = false;
        bool prog_has_grab = false;
        int32_t prog_mask_depth = 0;
        std::string_view prog_mask_tag;

        auto calc_screen_rect = [&](float sp_x_f, float sp_y_f, float hw_f, float hh_f,
                                    float c_v, float s_v, bool rel_cam,
                                    int& x0, int& y0, int& x1, int& y1) -> bool {
            if (hw_f == 0.0f || hh_f == 0.0f) return false;
            const float cx[4] = {-1.0f, 1.0f, -1.0f, 1.0f};
            const float cy[4] = {-1.0f, -1.0f, 1.0f, 1.0f};
            float min_x = 1e30f, max_x = -1e30f, min_y = 1e30f, max_y = -1e30f;
            const float fw = static_cast<float>(width_);
            const float fh = static_cast<float>(height_);
            for (int k = 0; k < 4; ++k) {
                const float lx = cx[k] * hw_f;
                const float ly = cy[k] * hh_f;
                const float rx = lx * c_v - ly * s_v;
                const float ry = lx * s_v + ly * c_v;
                const float px_w = sp_x_f + rx;
                const float py_w = sp_y_f + ry;
                float csx, csy;
                if (rel_cam) {
                    csx = px_w;
                    csy = py_w;
                } else {
                    const float wx = px_w - dfc.cam_x;
                    const float wy = py_w - dfc.cam_y;
                    csx = wx * dfc.cos_r + wy * dfc.sin_r;
                    csy = -wx * dfc.sin_r + wy * dfc.cos_r;
                }
                const float ndc_x = csx * dfc.scale_x;
                const float ndc_y = csy * dfc.scale_y;
                const float sx = (ndc_x * 0.5f + 0.5f) * fw;
                const float sy = (-ndc_y * 0.5f + 0.5f) * fh;
                if (sx < min_x) min_x = sx;
                if (sx > max_x) max_x = sx;
                if (sy < min_y) min_y = sy;
                if (sy > max_y) max_y = sy;
            }
            const int W = static_cast<int>(width_);
            const int H = static_cast<int>(height_);
            x0 = std::clamp(static_cast<int>(std::floor(min_x)) - 2, 0, W);
            x1 = std::clamp(static_cast<int>(std::ceil(max_x)) + 2, 0, W);
            y0 = std::clamp(static_cast<int>(std::floor(min_y)) - 2, 0, H);
            y1 = std::clamp(static_cast<int>(std::ceil(max_y)) + 2, 0, H);
            return (x0 < x1) && (y0 < y1);
        };

        bool depth_grab_ready = false;
        int32_t depth_grab_val = 0;
        auto capture_full_grab = [&]() {
            ID3D12Resource* cur_rt_res = (bgsep && is_bg_pass) ? bg_rt_
                                       : (need_post ? scene_rt_ : backbuffers_[frame_idx]);
            D3D12_RESOURCE_BARRIER b_in[2]{};
            b_in[0].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b_in[0].Transition.pResource = cur_rt_res;
            b_in[0].Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
            b_in[0].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
            b_in[0].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            b_in[1].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b_in[1].Transition.pResource = grab_rt_;
            b_in[1].Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            b_in[1].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
            b_in[1].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            cmd_->ResourceBarrier(2, b_in);
            cmd_->CopyResource(grab_rt_, cur_rt_res);
            D3D12_RESOURCE_BARRIER b_out[2]{};
            b_out[0] = b_in[0];
            b_out[0].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
            b_out[0].Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
            b_out[1] = b_in[1];
            b_out[1].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
            b_out[1].Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            cmd_->ResourceBarrier(2, b_out);
            if (g_prof.on) g_prof.grab_copy_cnt++;
        };

        auto flush_prog_batch = [&]() {
            if (prog_batch.empty()) return;
            D3D12_CPU_DESCRIPTOR_HANDLE cur_rtv = (bgsep && is_bg_pass) ? bg_rtv : main_rtv;
            if (prog_has_mask) {
                ensure_mask_for_depth(prog_mask_depth, prog_mask_tag, cur_rtv);
            }
            if (prog_has_grab && !(depth_grab_ready && prog_batch[0].depth == depth_grab_val)) {
                ID3D12Resource* cur_rt_res = (bgsep && is_bg_pass) ? bg_rt_
                                           : (need_post ? scene_rt_ : backbuffers_[frame_idx]);
                D3D12_RESOURCE_BARRIER b_in[2]{};
                b_in[0].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                b_in[0].Transition.pResource = cur_rt_res;
                b_in[0].Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
                b_in[0].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
                b_in[0].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                b_in[1].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                b_in[1].Transition.pResource = grab_rt_;
                b_in[1].Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
                b_in[1].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
                b_in[1].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                cmd_->ResourceBarrier(2, b_in);

                D3D12_TEXTURE_COPY_LOCATION dst_loc{};
                dst_loc.pResource = grab_rt_;
                dst_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
                dst_loc.SubresourceIndex = 0;
                D3D12_TEXTURE_COPY_LOCATION src_loc{};
                src_loc.pResource = cur_rt_res;
                src_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
                src_loc.SubresourceIndex = 0;
                for (const auto& item : prog_batch) {
                    if (!item.need_grab) continue;
                    D3D12_BOX box{};
                    box.left = static_cast<UINT>(item.x0);
                    box.top = static_cast<UINT>(item.y0);
                    box.front = 0;
                    box.right = static_cast<UINT>(item.x1);
                    box.bottom = static_cast<UINT>(item.y1);
                    box.back = 1;
                    cmd_->CopyTextureRegion(&dst_loc, static_cast<UINT>(item.x0), static_cast<UINT>(item.y0), 0, &src_loc, &box);
                }
                if (g_prof.on) g_prof.grab_copy_cnt++;

                D3D12_RESOURCE_BARRIER b_out[2]{};
                b_out[0] = b_in[0];
                b_out[0].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
                b_out[0].Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
                b_out[1] = b_in[1];
                b_out[1].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
                b_out[1].Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
                cmd_->ResourceBarrier(2, b_out);
            }

            set_pso(sprite_pso_blend_);
            set_root(sprite_blend_root_sig_);
            D3D12_GPU_DESCRIPTOR_HANDLE gbh = spr_hbase;
            gbh.ptr += static_cast<SIZE_T>(GRAB_SRV_SLOT) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(2, gbh);
            D3D12_GPU_DESCRIPTOR_HANDLE mkh = spr_hbase;
            mkh.ptr += static_cast<SIZE_T>(MASK_SRV_SLOT) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(3, mkh);
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            for (const auto& item : prog_batch) {
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &item.sc, 0);
                D3D12_GPU_DESCRIPTOR_HANDLE gh = spr_hbase;
                gh.ptr += static_cast<SIZE_T>(item.srv_slot) * srv_inc_;
                cmd_->SetGraphicsRootDescriptorTable(1, gh);
                cmd_->DrawInstanced(4, 1, 0, 0);
                if (prof) { ++g_prof.c_spr_draw; ++g_prof.c_pso_set; }
            }
            prog_batch.clear();
            prog_has_mask = false;
            prog_has_grab = false;
        };
        auto flush_deco_batch = [&]() {
            if (batch_count == 0) return;
            if (kBMFlushDbg) {
                std::fprintf(stderr, "[BMflush] tag=%s n=%d blend=%d\n", stat_tag,
                             static_cast<int>(batch_count), static_cast<int>(batch_blend));
            }
            ID3D12PipelineState* pso_b = (batch_blend == 100) ? sprite_i_pso_premul_ : get_sprite_inst_pso(batch_blend);
            const bool root_changed = (cur_root != sprite_i_root_sig_);
            set_pso(pso_b);
            set_root(sprite_i_root_sig_);
            const float want_premul = (batch_blend == 100) ? 0.0f : ((batch_blend != 0) ? 1.0f : 0.0f);
            if (root_changed || !inst_cb_bound || bound_premul != want_premul) {
                SpriteInstCB cb{};
                cb.cam_x = dfc.cam_x;
                cb.cam_y = dfc.cam_y;
                cb.cam_cos = dfc.cos_r;
                cb.cam_sin = dfc.sin_r;
                cb.scale_x = dfc.scale_x;
                cb.scale_y = dfc.scale_y;
                cb.premul = want_premul;
                if (kDbgScale) {
                    std::fprintf(stderr, "[VS] scale=(%.6f,%.6f) cam=(%.3f,%.3f)\n",
                                 static_cast<double>(cb.scale_x), static_cast<double>(cb.scale_y),
                                 static_cast<double>(cb.cam_x), static_cast<double>(cb.cam_y));
                }
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteInstCB) / 4, &cb, 0);
                inst_cb_bound = true;
                bound_premul = want_premul;
            }
            if (root_changed || !spr_table_bound) {
                cmd_->SetGraphicsRootDescriptorTable(1, heap_base);
                cmd_->SetGraphicsRootShaderResourceView(3, tex_trim_buf_->GetGPUVirtualAddress());
                spr_table_bound = true;
            }
            cmd_->SetGraphicsRootShaderResourceView(
                2, sprite_i_upload_->GetGPUVirtualAddress()
                       + static_cast<UINT64>(frame_idx) * sprite_i_cap_ * sizeof(SpriteInst)
                       + static_cast<UINT64>(batch_start) * sizeof(SpriteInst));
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            cmd_->DrawInstanced(4, static_cast<UINT>(batch_count), 0, 0);
            if (prof) ++g_prof.c_inst_draw;
            batch_count = 0;
        };

        static const bool kPartEqRev = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_DECO_EQDEPTH");
            if (!s || !*s) return true;
            if (s[0] == 'a' || s[0] == 'A' || s[0] == '0' || s[0] == 'b' || s[0] == 'B') return false;
            return true;
        }();
        auto part_need_overlay = [](const ParticleItem&) -> bool {
            return true;
        };
        int ov_part_tex_budget = 8;
        size_t ov_pi = p_begin;
        size_t ov_ti = 0;
        size_t ov_opi = op_begin;
        size_t ov_obi = ob_begin;
        const bool skip_obj_planet = (EngineConfig::get().raw("HYPERORBIT_NOOBJPLANET") != nullptr);
        if (skip_obj_planet) ov_opi = op_end;
        while (ov_pi < p_end && !part_need_overlay(vfx_.particles[ov_pi])) ++ov_pi;
        auto emit_part_overlay = [&](const ParticleItem& p) {
            UINT p_slot = 0;
            if (p.image_id >= 0) {
                int tid = ensure_deco_texture(chart, p.image_id, frame_idx, ov_part_tex_budget);
                if (tid < 0) return;
                p_slot = deco_textures_[tid].srv_slot;
            } else {
                if (!builtin_sprites_[BS_TILE_CEMENT].res) return;
                p_slot = builtin_sprites_[BS_TILE_CEMENT].srv_slot;
            }
            const float p_cos = std::cos(p.rot);
            const float p_sin = std::sin(p.rot);
            const bool p_mask = (p.masking_type == 2 || p.masking_type == 3);
            const bool p_prog = (p.blend_mode >= 4 || ((p.blend_mode == 2 || p.blend_mode == 3) && p.a < 0.995f) || p_mask)
                                && sprite_pso_blend_ && grab_rt_ && mask_rt_ &&
                                (need_post || scene_format_ == DXGI_FORMAT_R8G8B8A8_UNORM);
            if (p_prog) {
                flush_deco_batch();
                inst_cb_bound = false;
                SpriteConstants sc{};
                sc.cam_x = dfc.cam_x; sc.cam_y = dfc.cam_y;
                sc.cam_cos = dfc.cos_r; sc.cam_sin = dfc.sin_r;
                sc.scale_x = dfc.scale_x; sc.scale_y = dfc.scale_y;
                sc.sp_x = p.x; sc.sp_y = p.y;
                sc.half_w = p.size; sc.half_h = p.size;
                sc.sp_cos = p_cos; sc.sp_sin = p_sin;
                sc.tile_x = p.uv_sx; sc.tile_y = p.uv_sy;
                sc.rel_to = 0.0f;
                sc.premul = static_cast<float>(p.blend_mode + (p_mask ? (static_cast<int>(p.masking_type) * 16) : 0));
                sc.r = p.r; sc.g = p.g; sc.b = p.b; sc.a = p.a;
                sc.uv_off_x = p.uv_ox; sc.uv_off_y = p.uv_oy;
                int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
                if (kGrabOpt && calc_screen_rect(sc.sp_x, sc.sp_y, p.size, p.size, p_cos, p_sin, false, x0, y0, x1, y1)) {
                    const bool need_grab = (p.blend_mode >= 1);
                    if (p_mask && prog_has_mask && ((any_depth_mask && p.depth != prog_mask_depth) || (any_tag_mask && p.tag != prog_mask_tag))) {
                        flush_prog_batch();
                    }
                    if (need_grab && !prog_batch.empty() && !(depth_grab_ready && p.depth == depth_grab_val)) {
                        bool overlap = false;
                        for (const auto& prev : prog_batch) {
                            if (!(x1 <= prev.x0 || x0 >= prev.x1 || y1 <= prev.y0 || y0 >= prev.y1)) { overlap = true; break; }
                        }
                        if (overlap) flush_prog_batch();
                    }
                    if (p_mask) { prog_has_mask = true; prog_mask_depth = p.depth; prog_mask_tag = p.tag; }
                    if (need_grab) prog_has_grab = true;
                    prog_batch.push_back(ProgDrawItem{sc, p_slot, x0, y0, x1, y1, p.depth, p.tag, p_mask, need_grab});
                }
            } else if (can_batch && sprite_i_used < sprite_i_cap_) {
                flush_prog_batch();
                const bool unify = use_unify_premul && (p.blend_mode == 0 || p.blend_mode == 1);
                const uint8_t eff_blend = unify ? 100 : p.blend_mode;
                if (batch_count > 0 && eff_blend != batch_blend) {
                    flush_deco_batch();
                }
                if (batch_count == 0) {
                    batch_blend = eff_blend;
                    batch_start = sprite_i_used;
                }
                uint32_t fbits = 0u;
                if (unify) {
                    fbits |= 2u;
                    if (p.blend_mode == 1) fbits |= 4u;
                }
                SpriteInst tmp{};
                tmp.x = p.x; tmp.y = p.y;
                tmp.half_w = p.size; tmp.half_h = p.size;
                tmp.cos_v = p_cos; tmp.sin_v = p_sin;
                tmp.r = p.r; tmp.g = p.g; tmp.b = p.b; tmp.a = p.a;
                tmp.tile_x = p.uv_sx; tmp.tile_y = p.uv_sy; tmp.rel_to = static_cast<float>(fbits); tmp.pad = p.uv_ox;
                tmp.uv_off_y = p.uv_oy; tmp.tex_idx = p_slot;
                std::memcpy(&sprite_i_mapped_[static_cast<size_t>(frame_idx) * sprite_i_cap_ + sprite_i_used], &tmp, sizeof(SpriteInst));
                ++sprite_i_used;
                ++batch_count;
            } else {
                flush_prog_batch();
                flush_deco_batch();
                inst_cb_bound = false;
                SpriteConstants sc{};
                sc.cam_x = dfc.cam_x; sc.cam_y = dfc.cam_y;
                sc.cam_cos = dfc.cos_r; sc.cam_sin = dfc.sin_r;
                sc.scale_x = dfc.scale_x; sc.scale_y = dfc.scale_y;
                sc.sp_x = p.x; sc.sp_y = p.y;
                sc.half_w = p.size; sc.half_h = p.size;
                sc.sp_cos = p_cos; sc.sp_sin = p_sin;
                sc.tile_x = p.uv_sx; sc.tile_y = p.uv_sy;
                sc.rel_to = 0.0f; sc.premul = (p.blend_mode != 0) ? 1.0f : 0.0f;
                sc.r = p.r; sc.g = p.g; sc.b = p.b; sc.a = p.a;
                sc.uv_off_x = p.uv_ox; sc.uv_off_y = p.uv_oy;
                ID3D12PipelineState* p_pso = sprite_pso_alpha_;
                if (p.blend_mode == 1 && sprite_pso_add_) p_pso = sprite_pso_add_;
                else if (p.blend_mode == 2 && sprite_pso_screen_) p_pso = sprite_pso_screen_;
                else if (p.blend_mode == 3 && sprite_pso_mul_) p_pso = sprite_pso_mul_;
                else if (p.blend_mode == 4 && sprite_pso_diff_) p_pso = sprite_pso_diff_;
                set_pso(p_pso);
                set_root(sprite_root_sig_);
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
                D3D12_GPU_DESCRIPTOR_HANDLE gh = spr_hbase;
                gh.ptr += static_cast<SIZE_T>(p_slot) * srv_inc_;
                cmd_->SetGraphicsRootDescriptorTable(1, gh);
                set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
                cmd_->DrawInstanced(4, 1, 0, 0);
                if (prof) { ++g_prof.c_spr_draw; ++g_prof.c_pso_set; }
            }
        };
        auto emit_text_overlay = [&](const DepthSpriteDraw& td) {
            const BuiltinSpriteDraw& ws = td.d;
            const UINT slot = static_cast<UINT>(ws.slot);
            const float c_v = std::cos(ws.rot_rad);
            const float s_v = std::sin(ws.rot_rad);
            if (can_batch && sprite_i_used < sprite_i_cap_) {
                flush_prog_batch();
                const bool unify = use_unify_premul && (ws.blend_mode == 0 || ws.blend_mode == 1);
                const uint8_t eff_blend = unify ? 100 : ws.blend_mode;
                if (batch_count > 0 && eff_blend != batch_blend) {
                    flush_deco_batch();
                }
                if (batch_count == 0) {
                    batch_blend = eff_blend;
                    batch_start = sprite_i_used;
                }
                uint32_t fbits = (td.rel_to == 1 || td.rel_to == 5) ? 1u : 0u;
                if (unify) {
                    fbits |= 2u;
                    if (ws.blend_mode == 1) fbits |= 4u;
                }
                SpriteInst tmp{};
                tmp.x = ws.x; tmp.y = ws.y;
                tmp.half_w = ws.half_w; tmp.half_h = ws.half_h;
                tmp.cos_v = c_v; tmp.sin_v = s_v;
                tmp.r = ws.r; tmp.g = ws.g; tmp.b = ws.b; tmp.a = ws.a;
                tmp.tile_x = ws.tile_u; tmp.tile_y = 1.0f; tmp.rel_to = static_cast<float>(fbits); tmp.pad = ws.uv_off_x;
                tmp.uv_off_y = 0.0f; tmp.tex_idx = slot;
                std::memcpy(&sprite_i_mapped_[static_cast<size_t>(frame_idx) * sprite_i_cap_ + sprite_i_used], &tmp, sizeof(SpriteInst));
                ++sprite_i_used;
                ++batch_count;
            } else {
                flush_prog_batch();
                flush_deco_batch();
                inst_cb_bound = false;
                SpriteConstants sc{};
                sc.cam_x = dfc.cam_x; sc.cam_y = dfc.cam_y;
                sc.cam_cos = dfc.cos_r; sc.cam_sin = dfc.sin_r;
                sc.scale_x = dfc.scale_x; sc.scale_y = dfc.scale_y;
                sc.sp_x = ws.x; sc.sp_y = ws.y;
                sc.half_w = ws.half_w; sc.half_h = ws.half_h;
                sc.sp_cos = c_v; sc.sp_sin = s_v;
                sc.tile_x = ws.tile_u; sc.tile_y = 1.0f;
                sc.rel_to = (td.rel_to == 1 || td.rel_to == 5) ? 1.0f : 0.0f; sc.premul = (ws.blend_mode != 0) ? 1.0f : 0.0f;
                sc.r = ws.r; sc.g = ws.g; sc.b = ws.b; sc.a = ws.a;
                set_pso(sprite_pso_alpha_);
                set_root(sprite_root_sig_);
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
                D3D12_GPU_DESCRIPTOR_HANDLE gh = spr_hbase;
                gh.ptr += static_cast<SIZE_T>(slot) * srv_inc_;
                cmd_->SetGraphicsRootDescriptorTable(1, gh);
                set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
                cmd_->DrawInstanced(4, 1, 0, 0);
                if (prof) { ++g_prof.c_spr_draw; ++g_prof.c_pso_set; }
            }
        };
        auto emit_obj_planet_overlay = [&](const ObjPlanetDraw& op) {
            if (builtin_sprites_[BS_PLANET_PARTICLE].res && op.a > 0.002f) {
                const int pslot = static_cast<int>(builtin_sprites_[BS_PLANET_PARTICLE].srv_slot);
                const double pscale = static_cast<double>(op.body_half) / 0.2320;
                const double w2t = 0.6 * pscale;
                const double tnow = hud.time_sec;
                const float cr = (op.tex == 1) ? 1.0f : (op.tex == 2) ? 0.0f : (op.tex == 3) ? 1.0f : op.r;
                const float cg = (op.tex == 1) ? 0.0f : (op.tex == 2) ? 0.0f : (op.tex == 3) ? 0.902f : op.g;
                const float cb = (op.tex == 1) ? 0.0f : (op.tex == 2) ? 1.0f : (op.tex == 3) ? 0.004f : op.b;
                auto h32 = [](uint32_t x) -> uint32_t {
                    x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
                    return x;
                };
                auto h01 = [&](int64_t k, uint32_t salt) -> double {
                    const uint64_t m = static_cast<uint64_t>(k) * 0x9E3779B97F4A7C15ull + salt * 0xBF58476D1CE4E5B9ull;
                    return static_cast<double>(h32(static_cast<uint32_t>(m >> 32) ^ static_cast<uint32_t>(m)) & 0xFFFFFFu) / 16777216.0;
                };
                auto sz_c = [](double u) {
                    constexpr double kT = 0.5039370059967041;
                    if (u >= kT) return 0.0;
                    const double t = std::max(0.0, u / kT);
                    return (1.0 - t) * (1.0 - t) * (1.0 + 2.0 * t);
                };
                {
                    constexpr double kLife = 0.94, kRate = 500.0;
                    const double r_spawn = 0.27 * w2t;
                    const double half0 = 0.5 * 0.14 * w2t;
                    const int64_t k_end = static_cast<int64_t>(std::floor(tnow * kRate));
                    for (int64_t k = k_end, guard = 0; guard < 250; --k, ++guard) {
                        const double age = tnow - static_cast<double>(k) / kRate;
                        if (age < 0.0) continue;
                        if (age > kLife) break;
                        const double u = age / kLife;
                        const double hw = half0 * sz_c(u);
                        if (hw <= 0.0004) continue;
                        const double z = 2.0 * h01(k, 1) - 1.0;
                        const double phi = 6.283185307179586 * h01(k, 2);
                        const double rr = r_spawn * std::cbrt(h01(k, 3));
                        const double sr = std::sqrt(std::max(0.0, 1.0 - z * z));
                        const bool second = h01(k, 4) >= 0.5;
                        const double shade = (second ? 0.6 : 1.0) * (1.0 - 0.4 * u);
                        const float pa = static_cast<float>((second ? 0.6 : 0.4) * (1.0 - u)) * op.a;
                        if (pa <= 0.002f) continue;
                        emit_text_overlay({{pslot, static_cast<float>(op.x + rr * sr * std::cos(phi)),
                                            static_cast<float>(op.y + rr * sr * std::sin(phi)),
                                            static_cast<float>(hw), static_cast<float>(hw), 0.0f,
                                            static_cast<float>(cr * cr * shade),
                                            static_cast<float>(cg * cg * shade),
                                            static_cast<float>(cb * cb * shade), pa, 0}, op.depth, op.seq});
                    }
                }
                {
                    constexpr double kLife = 0.53, kRate = 10.0;
                    const double r_spawn = 0.25 * w2t;
                    const double half0 = 0.5 * 0.10 * w2t;
                    const double spd = 1.84 * w2t;
                    const int64_t k_end = static_cast<int64_t>(std::floor(tnow * kRate));
                    for (int64_t k = k_end, guard = 0; guard < 12; --k, ++guard) {
                        const double age = tnow - static_cast<double>(k) / kRate;
                        if (age < 0.0) continue;
                        if (age > kLife) break;
                        const double u = age / kLife;
                        const double hw = half0 * sz_c(u);
                        if (hw <= 0.0004) continue;
                        const double sz = 2.0 * h01(k, 11) - 1.0;
                        const double sphi = 6.283185307179586 * h01(k, 12);
                        const double ssr = std::sqrt(std::max(0.0, 1.0 - sz * sz));
                        const double dz = 2.0 * h01(k, 13) - 1.0;
                        const double dphi = 6.283185307179586 * h01(k, 14);
                        const double dsr = std::sqrt(std::max(0.0, 1.0 - dz * dz));
                        const double travel = spd * age;
                        const float pa = static_cast<float>(1.0 - u) * op.a;
                        if (pa <= 0.002f) continue;
                        emit_text_overlay({{pslot, static_cast<float>(op.x + ssr * std::cos(sphi) * r_spawn + dsr * std::cos(dphi) * travel),
                                            static_cast<float>(op.y + ssr * std::sin(sphi) * r_spawn + dsr * std::sin(dphi) * travel),
                                            static_cast<float>(hw), static_cast<float>(hw), 0.0f,
                                            static_cast<float>(1.0 + (0.6117 - 1.0) * u),
                                            static_cast<float>(0.8196 - 0.8196 * u),
                                            static_cast<float>(0.6823 - 0.6823 * u), pa, 0}, op.depth, op.seq});
                    }
                }
            }
            if (op.tail_a > 0.002f && builtin_sprites_[BS_GLOW].res) {
                emit_text_overlay({{static_cast<int>(builtin_sprites_[BS_GLOW].srv_slot),
                                   op.x, op.y, op.glow_half * 0.85f, op.glow_half * 0.85f, 0.0f,
                                   op.tail_r, op.tail_g, op.tail_b, op.tail_a * 0.5f, 1}, op.depth, op.seq});
            }
            if (op.glow_a > 0.002f && builtin_sprites_[BS_GLOW].res) {
                emit_text_overlay({{static_cast<int>(builtin_sprites_[BS_GLOW].srv_slot),
                                   op.x, op.y, op.glow_half, op.glow_half, 0.0f,
                                   op.glow_r, op.glow_g, op.glow_b, op.glow_a, 1}, op.depth, op.seq});
            }
            const int tex_slot = (op.tex == 1) ? static_cast<int>(BS_OBJ_PLANET_R)
                                : (op.tex == 2) ? static_cast<int>(BS_OBJ_PLANET_B)
                                : (op.tex == 3) ? static_cast<int>(BS_OBJ_PLANET_G)
                                                : static_cast<int>(BS_OBJ_PLANET_W);
            if (builtin_sprites_[tex_slot].res) {
                const GpuTexture& pg = builtin_sprites_[tex_slot];
                float tile_u = 1.0f, uv_ox = 0.0f;
                if (pg.orig_w >= 512) {
                    const int pframe = static_cast<int>(std::floor(std::fmod(std::max(0.0, hud.eff_wall_sec()) * 12.0, 11.0)));
                    tile_u = 93.0f / static_cast<float>(pg.orig_w);
                    uv_ox = static_cast<float>(pframe) * tile_u;
                }
                emit_text_overlay({{static_cast<int>(pg.srv_slot),
                                   op.x, op.y, op.body_half, op.body_half, op.rot,
                                   op.r, op.g, op.b, op.a, 0, tile_u, uv_ox}, op.depth, op.seq});
            }
        };
        auto emit_obj_bubble_overlay = [&](const ObjBubbleDraw& ob) {
            if (ob.alpha <= 0.002f || ob.scale <= 1e-4f) return;
            if (builtin_sprites_[BS_PLANET_RING].res) {
                emit_text_overlay({{static_cast<int>(builtin_sprites_[BS_PLANET_RING].srv_slot),
                                   ob.x, ob.y, 0.55f * ob.scale, 0.55f * ob.scale, 0.0f,
                                   1.0f, 1.0f, 1.0f, ob.alpha * 0.85f, 0}, ob.depth, ob.seq});
            }
            const float r_rad = ob.spin_deg * (static_cast<float>(PI) / 180.0f);
            const float off = 0.22f * ob.scale;
            const float ox = std::cos(r_rad) * off;
            const float oy = std::sin(r_rad) * off;
            if (builtin_sprites_[BS_OBJ_PLANET_R].res) {
                emit_text_overlay({{static_cast<int>(builtin_sprites_[BS_OBJ_PLANET_R].srv_slot),
                                   ob.x + ox, ob.y + oy, 0.14f * ob.scale, 0.14f * ob.scale, 0.0f,
                                   1.0f, 1.0f, 1.0f, ob.alpha, 0}, ob.depth, ob.seq});
            }
            if (builtin_sprites_[BS_OBJ_PLANET_B].res) {
                emit_text_overlay({{static_cast<int>(builtin_sprites_[BS_OBJ_PLANET_B].srv_slot),
                                   ob.x - ox, ob.y - oy, 0.14f * ob.scale, 0.14f * ob.scale, 0.0f,
                                   1.0f, 1.0f, 1.0f, ob.alpha, 0}, ob.depth, ob.seq});
            }
        };
        auto flush_overlays_until = [&](int32_t target_depth, int32_t target_seq, bool all_remaining) {
            auto seq_before = [&](int32_t s_a, int32_t s_b) -> bool {
                return kPartEqRev ? (s_a > s_b) : (s_a < s_b);
            };
            auto before_target = [&](int32_t d, int32_t s) -> bool {
                return all_remaining || (d > target_depth) || (d == target_depth && seq_before(s, target_seq));
            };
            while (ov_pi < p_end || ov_ti < text_list.size() || ov_opi < op_end || ov_obi < ob_end) {
                int best_kind = -1;
                int32_t best_d = 0, best_s = 0;
                auto try_cand = [&](int kind, int32_t d, int32_t s) {
                    if (!before_target(d, s)) return;
                    if (best_kind < 0 || d > best_d || (d == best_d && seq_before(s, best_s))) {
                        best_kind = kind; best_d = d; best_s = s;
                    }
                };
                if (ov_pi < p_end) try_cand(0, vfx_.particles[ov_pi].depth, vfx_.particles[ov_pi].seq);
                if (ov_ti < text_list.size()) try_cand(1, text_list[ov_ti].depth, text_list[ov_ti].seq);
                if (ov_opi < op_end) try_cand(2, vfx_.obj_planets[ov_opi].depth, vfx_.obj_planets[ov_opi].seq);
                if (ov_obi < ob_end) try_cand(3, vfx_.obj_bubbles[ov_obi].depth, vfx_.obj_bubbles[ov_obi].seq);
                if (best_kind < 0) break;
                if (best_kind == 0) {
                    emit_part_overlay(vfx_.particles[ov_pi]);
                    ++ov_pi;
                    while (ov_pi < p_end && !part_need_overlay(vfx_.particles[ov_pi])) ++ov_pi;
                } else if (best_kind == 1) {
                    emit_text_overlay(text_list[ov_ti]);
                    ++ov_ti;
                } else if (best_kind == 2) {
                    emit_obj_planet_overlay(vfx_.obj_planets[ov_opi]);
                    ++ov_opi;
                } else {
                    emit_obj_bubble_overlay(vfx_.obj_bubbles[ov_obi]);
                    ++ov_obi;
                }
            }
        };

        const double half_w_cam = 1.0 / std::max(1e-6, static_cast<double>(dfc.scale_x));
        const double half_h_cam = 1.0 / std::max(1e-6, static_cast<double>(dfc.scale_y));
        const double cam_wx = half_w_cam * std::abs(static_cast<double>(dfc.cos_r)) +
                              half_h_cam * std::abs(static_cast<double>(dfc.sin_r));
        const double cam_wy = half_w_cam * std::abs(static_cast<double>(dfc.sin_r)) +
                              half_h_cam * std::abs(static_cast<double>(dfc.cos_r));
        const bool can_depth_grab = (sprite_pso_blend_ && grab_rt_ &&
                                     (need_post || scene_format_ == DXGI_FORMAT_R8G8B8A8_UNORM));
        for (size_t li = 0; li < list.size(); ++li) {
            const auto& d = list[li];
            if (li == 0 || d.depth != list[li - 1].depth) {
                if (depth_grab_ready) {
                    flush_deco_batch();
                    flush_prog_batch();
                    depth_grab_ready = false;
                }
                if (can_depth_grab) {
                    bool has_b0 = false, has_bg = false;
                    for (size_t lj = li; lj < list.size() && list[lj].depth == d.depth; ++lj) {
                        if (list[lj].blend_mode == 0) has_b0 = true;
                        else if (list[lj].blend_mode >= 4) has_bg = true;
                        if (has_b0 && has_bg) break;
                    }
                    if (has_b0 && has_bg) {
                        flush_deco_batch();
                        flush_prog_batch();
                        capture_full_grab();
                        depth_grab_ready = true;
                        depth_grab_val = d.depth;
                    }
                }
            }
            flush_overlays_until(d.depth, d.seq, false);
            if (kBgDepBisect && is_bg_pass &&
                (static_cast<double>(d.depth) < kBgDepLo || static_cast<double>(d.depth) > kBgDepHi)) continue;
            if (kOnlyImg && *kOnlyImg) {
                if (static_cast<size_t>(d.image_id) >= chart.image_names.size()) continue;
                if (chart.image_names[static_cast<size_t>(d.image_id)].find(kOnlyImg) == std::string::npos) continue;
            }
            if (kSkipTag && *kSkipTag) {
                static const std::string kTagKeys(kSkipTag);
                size_t tp = 0;
                bool thit = false;
                while (tp <= kTagKeys.size()) {
                    size_t tq = kTagKeys.find(',', tp);
                    std::string one = kTagKeys.substr(tp, (tq == std::string::npos ? kTagKeys.size() : tq) - tp);
                    if (!one.empty() && std::string(d.tag).find(one) != std::string::npos) { thit = true; break; }
                    if (tq == std::string::npos) break;
                    tp = tq + 1;
                }
                if (thit) continue;
            }
            if (kSkipImg && *kSkipImg && static_cast<size_t>(d.image_id) < chart.image_names.size()) {
                const std::string& nm = chart.image_names[static_cast<size_t>(d.image_id)];
                std::string keys(kSkipImg);
                size_t p = 0;
                bool hit = false;
                while (p <= keys.size()) {
                    size_t q = keys.find(',', p);
                    std::string one = keys.substr(p, (q == std::string::npos ? keys.size() : q) - p);
                    if (!one.empty() && nm.find(one) != std::string::npos) { hit = true; break; }
                    if (q == std::string::npos) break;
                    p = q + 1;
                }
                if (hit) continue;
            }
            int tid = ensure_deco_texture(chart, d.image_id, frame_idx, tex_budget);
            if (tid < 0) { ++stat_skipped; continue; }
            // 调试：HYPERORBIT_DECODRAW=1 打印真正进入绘制的每个装饰（bg/fg 两条都会经过这里）
            static const bool kDrawLog = EngineConfig::get().raw("HYPERORBIT_DECODRAW") != nullptr;
            if (kDrawLog) {
                const char* nm = (d.image_id >= 0 && static_cast<size_t>(d.image_id) < chart.image_names.size())
                                     ? chart.image_names[static_cast<size_t>(d.image_id)].c_str() : "?";
                std::fprintf(stderr, "[Draw] '%s' x=%.1f y=%.1f sc=%.2fx%.2f a=%.2f blend=%d depth=%.0f rot=%.1f\n",
                             nm, static_cast<double>(d.x), static_cast<double>(d.y),
                             static_cast<double>(d.scale_x), static_cast<double>(d.scale_y),
                             static_cast<double>(d.a), static_cast<int>(d.blend_mode),
                             static_cast<double>(d.depth), static_cast<double>(d.rot_deg));
            }
            const GpuTexture& gt = deco_textures_[tid];
            [[maybe_unused]] float zoom_mul = static_cast<float>(eff_zoom / 100.0);
            // SRC: TextureManager.cs:63 `CustomSprite(..., float pixelsPerUnit = 100f)`，
            // scrVisualDecoration.cs:265 世界尺寸 = 纹理像素 / pixelsPerUnit × scale。
            // 之前这里用 150 是又一次迁就 720p 对比的凑数，装饰整体被缩小 1/1.5。
            // 2026-12-10 改为源码值 100：t=33 的巨型黑盘 sc[190,185] 在世界坐标半宽 = 1000/100*0.5*1.9
            // = 9.5 单位；实测原版 v35.89 该盘半径 455px、我们 46.2px/单位 → 应为 9.85 单位，
            // ppu=100 给出 439px（差 3.6%，落在缩放补间误差内）；ppu=150 只有 293px，肉眼可见偏小。
            // 装饰尺寸 = 贴图px / kDecoPpu * scale * 0.5（半宽高）。
            // 源码口径装饰尺寸是「世界单位」，而原版 tileSize=1.5（相邻砖世界距 1.5 单位，Mod 实测），
            // 我方 1 砖 = 1 单位 ⇒ 原版单位 = 2/3 砖 ⇒ 装饰要按 100*(1.5) = 150 ppu 折算。
            // 实测（172 s flare 增量场）：ppu100 dMean+41.9 / ppu120 +36.5 / **ppu150 +23.9**（原版 +21.9），
            // 竖向 10 带 ppu150 = 56 55 48 36 20 14 6 3 1 1（原版 51 51 43 31 20 13 7 3 1 -1）。
            const float kDecoPpu = deco_ppu;
            // 6.262：装饰 scale 是**百分比**，且 **0 表示"原始尺寸"（×1）**，不是 0 倍。
            //   证据（同刻 DECOLIST，86.750）：
            //     `rekam_cloud` ow=2112 oh=1188 sc=6000.000,0.000 ⇒ 旧写法 hw=42240/hh=0（退化成零高，整条丢掉）；
            //     `rekam_cloud` sc=0.000,0.000 ⇒ 旧写法 hw=0（同样丢掉）；
            //     `rekam_sine`  ow=1998 oh=300 sc=3000.000,0.000 tile=100x1 ⇒ 同样是零高。
            //   谱面里 `[0,0]` 出现 235 次、`[0,200]` 50 次、`[100,100]` 37 次、`[6000,0]` 一类大量存在，
            //   全部是"百分比 + 0=原始"的口径 ⇒ factor = (v>0 ? v/100 : 1)。
            // 6.266：**回退到原始"scale 直接当倍数"**。6.261/6.265 两次改口径都被证伪（详见台账 6.266）：
            //   底图均值"对上"是假象 —— 把 406 条原版不画的单/双轴 0 装饰全画了出来，
            //   其中 `rekam5_trns1`（纯黑、depth -32760）直接糊住砖链（中心 16.4 vs 原版 84）。
            //   真正的装饰尺寸口径（百分比？ppu？单轴 0 语义？）要另做一次受控取证，
            //   在那之前保持原状：0 轴 ⇒ 零面积 ⇒ 不画，视觉上与 `HYPERORBIT_DECOZ1=0` 等价。
            float eff_sx = d.scale_x;
            float eff_sy = d.scale_y;
            // 受控实验开关：HYPERORBIT_DECOZ_EQ=1 时按「百分比 + 单轴0等比 + 双轴0不画」解释，
            //   配合 HYPERORBIT_ONLYIMG=<贴图> 单画一条装饰，直接量它自己的像素尺寸/亮度，不掺别的层。
            static const bool kZEq = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_DECOZ_EQ");
                return s && *s == '1';
            }();
            if (kZEq) {
                eff_sx = d.scale_x * 0.01f;
                eff_sy = d.scale_y * 0.01f;
                if (eff_sx == 0.0f && eff_sy == 0.0f) continue;
                if (eff_sx == 0.0f) eff_sx = eff_sy;
                else if (eff_sy == 0.0f) eff_sy = eff_sx;
            }
            const float tex_w = (d.orig_w > 0.0f && d.orig_h > 0.0f) ? d.orig_w : static_cast<float>(gt.orig_w);
            const float tex_h = (d.orig_w > 0.0f && d.orig_h > 0.0f) ? d.orig_h : static_cast<float>(gt.orig_h);
            float hw = (tex_w / kDecoPpu) * 0.5f * eff_sx;
            float hh = (tex_h / kDecoPpu) * 0.5f * eff_sy;
            // 6.396：relativeTo=Camera 的装饰是**屏幕空间**（render.inl 里 rel_cam 分支直接把 sp_x/hw 当像素用），
            //   尺寸口径也与世界空间不同：scrDecoration.UpdateScreenClamp 把 position 归一到
            //   (pos+pivot)/20+0.5，scale 走 camScaleMultiplier（zoom≈100 时 ≈1），即
            //   「贴图px × scale/100」直接就是屏幕像素（stimulus 1920×1080 scale 92.59 ⇒ 半宽 888.9 px）。
            //   按世界空间的 /150 ppu 折一遍会小 1.5 倍（旧值 592.6 ⇒ 屏上 1185 px）。
            // 6.461（2026-12-19，探针实测推翻 6.396 的「屏幕空间」口径）：
            //   原版 `sira Si-4 Si-4rain`（relativeTo=Camera、parallax=89、scale=2222）在 t=68.176 的
            //   `sr.bounds` 对应世界尺寸 = 贴图2000/100 × 22.22 = **444.4 原版单位**，与「世界空间」公式逐位一致；
            //   而按 6.396 的「贴图px × scale/100 = 屏幕像素」口径会得到 44440 px，比原版大 2.6 倍。
            //   ⇒ relativeTo=Camera 只影响**位置**（UpdateScreenClamp 归一），**尺寸仍走世界单位**。
            //   HYPERORBIT_DECOSCR=1 可还原旧口径做 A/B。
            if ((d.rel_to == 1 || d.rel_to == 5) && kDecoScrSize) {
                const float ndc_hw = (tex_w * 0.5f * eff_sx) / (static_cast<float>(width_) * 0.5f);
                const float ndc_hh = (tex_h * 0.5f * eff_sy) / (static_cast<float>(height_) * 0.5f);
                hw = ndc_hw / dfc.scale_x;
                hh = ndc_hh / dfc.scale_y;
                if (kDecoFixNdc && *kDecoFixNdc) {
                    const float k = static_cast<float>(std::atof(kDecoFixNdc));
                    hw = k / dfc.scale_x;
                    hh = k / dfc.scale_y;
                }
            }
            double sp_x = d.x;
            double sp_y = d.y;
            float lock_mul = 1.0f;
            float ortho_our = 1.0f / dfc.scale_y;   // 我方相机半高（我方单位，1 单位 = 1 砖）
            if (d.lock_scale != 0) {
                const float kTileSz = (chart.settings.tile_size > 1e-4f) ? chart.settings.tile_size : 1.5f;
                const float ortho_orig = ortho_our * kTileSz;
                const float cam_zoom = static_cast<float>(chart.settings.cam_zoom);
                lock_mul = ortho_orig * 0.2f / ((cam_zoom > 1.0f) ? cam_zoom / 100.0f : 1.0f);
                hw *= lock_mul;
                hh *= lock_mul;
            }
            if (d.masking_type == 0 && !kDecoList && !kDecoDbg && !kDecoStat && !kDecoScreen) {
                const double rad = std::abs(static_cast<double>(hw)) + std::abs(static_cast<double>(hh)) + 0.25;
                if (d.rel_to == 1 || d.rel_to == 5) {
                    if (std::abs(sp_x) > half_w_cam + rad ||
                        std::abs(sp_y) > half_h_cam + rad) continue;
                } else {
                    if (std::abs(sp_x - static_cast<double>(dfc.cam_x)) > cam_wx + rad ||
                        std::abs(sp_y - static_cast<double>(dfc.cam_y)) > cam_wy + rad) continue;
                }
            }
            if (kDecoList || (kDecoDbg && c.frame_idx < 2)) {
                const char* nm = (static_cast<size_t>(d.image_id) < chart.image_names.size())
                                     ? chart.image_names[static_cast<size_t>(d.image_id)].c_str() : "?";
                std::fprintf(stderr, "[Draw] f=%d lay=%s i=%d tag=['%.*s'] '%s' tid=%d ow=%u oh=%u sc=%.3f,%.3f hw=%.2f hh=%.2f at=%.1f,%.1f rel=%d lock=%d lm=%.4f ho=%.3f rot=%.2f a=%.2f tuv=%.2f,%.2f piv=%.2f,%.2f bl=%d rgb=%.3f/%.3f/%.3f dep=%d\n",
                             frame_idx, stat_tag, d.seq, static_cast<int>(d.tag.size()), d.tag.data(), nm, tid, gt.orig_w, gt.orig_h, d.scale_x, d.scale_y, hw, hh, sp_x, sp_y,
                             static_cast<int>(d.rel_to), static_cast<int>(d.lock_scale), static_cast<double>(lock_mul), static_cast<double>(ortho_our), d.rot_deg, d.a,
                             static_cast<double>(d.tile_x), static_cast<double>(d.tile_y),
                             static_cast<double>(d.pivot_x), static_cast<double>(d.pivot_y),
                             static_cast<int>(d.blend_mode), static_cast<double>(d.r), static_cast<double>(d.g), static_cast<double>(d.b), d.depth);
            }
            if (kDecoStat) {
                ++stat_drawn;
                stat_sum_a += static_cast<double>(d.a);
                const double px = static_cast<double>(hw * 2.0 * dfc.scale_x * 960.0) *
                                  static_cast<double>(hh * 2.0 * dfc.scale_y * 540.0);
                stat_sum_px += px;
                stat_sum_a_px += px * static_cast<double>(d.a);
            }
            double rot_deg = static_cast<double>(d.rot_deg);
            if (d.rel_to != 1 && d.rel_to != 5 && d.lock_rot != 0) {
                rot_deg += cam.rot_deg;
            } else if (cam.cam_inverted && (d.rel_to == 1 || d.rel_to == 5)) {
                sp_x = -sp_x;
                sp_y = -sp_y;
                rot_deg += 180.0;
            }
            if (kDecoScreen) {
                const char* nm2 = (static_cast<size_t>(d.image_id) < chart.image_names.size())
                                      ? chart.image_names[static_cast<size_t>(d.image_id)].c_str() : "?";
                const double rc = std::cos(rot_deg * PI / 180.0), rs = std::sin(rot_deg * PI / 180.0);
                const double px_x = (std::abs(rc) * hw + std::abs(rs) * hh) * dfc.scale_x * 960.0;
                const double px_y = (std::abs(rs) * hw + std::abs(rc) * hh) * dfc.scale_y * 540.0;
                double rx0 = 1e30, ry0 = 1e30, rx1 = -1e30, ry1 = -1e30;
                {
                    const double cxs[4] = {-1.0, 1.0, -1.0, 1.0};
                    const double cys[4] = {-1.0, -1.0, 1.0, 1.0};
                    for (int k = 0; k < 4; ++k) {
                        const double lx = cxs[k] * hw, ly = cys[k] * hh;
                        const double px_ = sp_x + lx * rc - ly * rs;
                        const double py_ = sp_y + lx * rs + ly * rc;
                        double csx = px_, csy = py_;
                        if (d.rel_to != 1 && d.rel_to != 5) {
                            const double wx = px_ - dfc.cam_x, wy = py_ - dfc.cam_y;
                            csx = wx * dfc.cos_r + wy * dfc.sin_r;
                            csy = -wx * dfc.sin_r + wy * dfc.cos_r;
                        }
                        const double sx = (csx * dfc.scale_x * 0.5 + 0.5) * static_cast<double>(width_);
                        const double sy = (-csy * dfc.scale_y * 0.5 + 0.5) * static_cast<double>(height_);
                        rx0 = std::min(rx0, sx); rx1 = std::max(rx1, sx);
                        ry0 = std::min(ry0, sy); ry1 = std::max(ry1, sy);
                    }
                }
                std::fprintf(stderr, "[Scr] i=%d lay=%s '%s' rot=%.1f half=(%.2f,%.2f)u -> screen half=(%.0f,%.0f)px full=(%.0f,%.0f)px a=%.2f srect=%.1f,%.1f,%.1f,%.1f rel=%d\n",
                             static_cast<int>(d.seq), stat_tag, nm2, rot_deg, static_cast<double>(hw), static_cast<double>(hh),
                             px_x, px_y, px_x * 2.0, px_y * 2.0, static_cast<double>(d.a),
                             rx0, ry0, rx1, ry1, static_cast<int>(d.rel_to));
            }
            double drad = rot_deg * (PI / 180.0);
            const float sp_cos = static_cast<float>(std::cos(drad));
            const float sp_sin = static_cast<float>(std::sin(drad));

            const bool need_mask = (d.masking_type == 2 || d.masking_type == 3);
            const bool bm_alpha0 = d.blend_mode != 0 && kBMAlpha0;
            const bool bm_white = d.blend_mode != 0 && kBMWhite;
            const float pr = bm_white ? 1.0f : d.r;
            const float pg = bm_white ? 1.0f : d.g;
            const float pb = bm_white ? 1.0f : d.b;
            const float pa = bm_alpha0 ? 0.0f : (bm_white ? 1.0f : d.a);
            static const bool kBMGrab = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_BMGRAB");
                return s && *s == '1';
            }();
            static const bool kBMPProg = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_BMPROG");
                return s && *s == '1';
            }();
            const bool use_prog = (d.blend_mode >= 4 || ((d.blend_mode == 2 || d.blend_mode == 3) && pa < 0.995f) || ((kBMGrab || kBMPProg) && d.blend_mode >= 1) || need_mask) && sprite_pso_blend_ && grab_rt_ && mask_rt_ &&
                                  (need_post || scene_format_ == DXGI_FORMAT_R8G8B8A8_UNORM);
            if (d.blend_mode != 0 && kBMDbg) {
                const char* nm3 = (static_cast<size_t>(d.image_id) < chart.image_names.size())
                                      ? chart.image_names[static_cast<size_t>(d.image_id)].c_str() : "?";
                std::fprintf(stderr, "[BM] %s '%s' bl=%d slot=%d prog=%d batch=%d cap=%d draw=%d a=%.2f rgb=%.3f pso_add=%p pso_alpha=%p\n",
                             stat_tag, nm3, static_cast<int>(d.blend_mode), static_cast<int>(gt.srv_slot), use_prog ? 1 : 0,
                             can_batch ? 1 : 0, sprite_i_ready_ ? 1 : 0,
                             static_cast<int>(cmd_ != nullptr),
                             static_cast<double>(d.a), static_cast<double>(d.r),
                             static_cast<void*>(sprite_i_pso_add_), static_cast<void*>(sprite_i_pso_alpha_));
            }
            const bool has_deco_filt =
                (d.deco_filter_idx >= 0) &&
                (static_cast<size_t>(d.deco_filter_idx) < deco_filter_states_.size()) &&
                w1_rt_ && w2_rt_ && post_pso_ && post_cb_upload_ && post_cb_mapped_;
            UINT use_srv_slot = gt.srv_slot;
            if (has_deco_filt) {
                flush_prog_batch();
                flush_deco_batch();
                inst_cb_bound = false;

                if (w1_in_srv_) {
                    D3D12_RESOURCE_BARRIER rb{};
                    rb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                    rb.Transition.pResource = w1_rt_;
                    rb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                    rb.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
                    rb.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
                    cmd_->ResourceBarrier(1, &rb);
                    w1_in_srv_ = false;
                }
                D3D12_CPU_DESCRIPTOR_HANDLE w1_rtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
                w1_rtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 6) * rtv_inc_;
                const float kClearZero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
                cmd_->ClearRenderTargetView(w1_rtv, kClearZero, 0, nullptr);
                cmd_->OMSetRenderTargets(1, &w1_rtv, FALSE, nullptr);
                cmd_->RSSetViewports(1, &c.vp);
                cmd_->RSSetScissorRects(1, &c.scissor);

                SpriteConstants fsc{};
                fsc.cam_cos = 1.0f; fsc.cam_sin = 0.0f;
                fsc.scale_x = 1.0f; fsc.scale_y = 1.0f;
                fsc.half_w = 1.0f; fsc.half_h = 1.0f;
                fsc.sp_cos = 1.0f; fsc.sp_sin = 0.0f;
                fsc.tile_x = 1.0f; fsc.tile_y = 1.0f;
                fsc.rel_to = 1.0f;
                fsc.r = 1.0f; fsc.g = 1.0f; fsc.b = 1.0f; fsc.a = 1.0f;
                set_pso(sprite_pso_alpha_);
                set_root(sprite_root_sig_);
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &fsc, 0);
                D3D12_GPU_DESCRIPTOR_HANDLE raw_gh = spr_hbase;
                raw_gh.ptr += static_cast<SIZE_T>(gt.srv_slot) * srv_inc_;
                cmd_->SetGraphicsRootDescriptorTable(1, raw_gh);
                set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
                cmd_->DrawInstanced(4, 1, 0, 0);

                D3D12_RESOURCE_BARRIER b2[2]{};
                UINT b2_cnt = 0;
                b2[b2_cnt].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                b2[b2_cnt].Transition.pResource = w1_rt_;
                b2[b2_cnt].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                b2[b2_cnt].Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
                b2[b2_cnt].Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
                ++b2_cnt;
                w1_in_srv_ = true;
                if (w2_in_srv_) {
                    b2[b2_cnt].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                    b2[b2_cnt].Transition.pResource = w2_rt_;
                    b2[b2_cnt].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                    b2[b2_cnt].Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
                    b2[b2_cnt].Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
                    ++b2_cnt;
                    w2_in_srv_ = false;
                }
                cmd_->ResourceBarrier(b2_cnt, b2);

                D3D12_CPU_DESCRIPTOR_HANDLE w2_rtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
                w2_rtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 7) * rtv_inc_;
                cmd_->OMSetRenderTargets(1, &w2_rtv, FALSE, nullptr);

                const bool use_fps_prev = hud.fps_event_active && mb_prev_valid_ && (mb_prev_fps_gen_ == hud.fps_event_gen);
                CameraState pmb_eff = use_fps_prev ? cam : (prev_cam_ ? *prev_cam_ : cam);
                double mb_psize = 0.0, prev_shx = 0.0, prev_shy = 0.0;
                if (use_fps_prev) {
                    pmb_eff.world_x = mb_prev_x_;
                    pmb_eff.world_y = mb_prev_y_;
                    pmb_eff.rot_deg = mb_prev_rot_;
                    pmb_eff.cam_inverted = false;
                    mb_psize = mb_prev_size_;
                } else {
                    mb_psize = ortho_c_for_chart(chart) * (compute_eff_zoom(pmb_eff.zoom, user_zoom) / 100.0);
                    prev_shx = vfx_.shake_dx + vfx_.cam_dx;
                    prev_shy = vfx_.shake_dy + vfx_.cam_dy;
                }
                PostConstants dpc = build_pc_impl(c, deco_filter_states_[static_cast<size_t>(d.deco_filter_idx)],
                                                  0.25f, false, hud, cam, pmb_eff, mb_psize,
                                                  width_, height_, bloom_tw_, bloom_th_, bloom_rt_, mb_prev_valid_,
                                                  prev_shx, prev_shy);
                dpc.src_mode = 1.0f;
                dpc.bloom_int = 0.0f;
                dpc.bloom_on = 0.0f;
                dpc.vignette = 0.0f;
                dpc.er_plane = 1.0f;

                if (ensure_post_cb_capacity(static_cast<size_t>(c.post_cb_slot) + 1) &&
                    post_cb_upload_ && post_cb_mapped_) {
                    const size_t off = (static_cast<size_t>(frame_idx) * post_cb_cap_ + c.post_cb_slot) * POST_CB_BYTES;
                    ++c.post_cb_slot;
                    std::memcpy(post_cb_mapped_ + off, &dpc, sizeof(PostConstants));
                    set_pso(post_pso_);
                    set_root(post_root_sig_);
                    cmd_->SetGraphicsRootConstantBufferView(0, post_cb_upload_->GetGPUVirtualAddress() + off);
                    cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
                    set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                    cmd_->DrawInstanced(3, 1, 0, 0);
                }

                D3D12_RESOURCE_BARRIER b_w2{};
                b_w2.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                b_w2.Transition.pResource = w2_rt_;
                b_w2.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                b_w2.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
                b_w2.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
                cmd_->ResourceBarrier(1, &b_w2);
                w2_in_srv_ = true;

                D3D12_CPU_DESCRIPTOR_HANDLE restore_rtv = (bgsep && is_bg_pass) ? bg_rtv : main_rtv;
                cmd_->OMSetRenderTargets(1, &restore_rtv, FALSE, nullptr);
                use_srv_slot = WORK2_SRV_SLOT;
            }
            if (use_prog) {
                flush_deco_batch();
                inst_cb_bound = false;
                SpriteConstants sc{};
                sc.cam_x = dfc.cam_x;
                sc.cam_y = dfc.cam_y;
                sc.cam_cos = dfc.cos_r;
                sc.cam_sin = dfc.sin_r;
                sc.scale_x = dfc.scale_x;
                sc.scale_y = dfc.scale_y;
                sc.sp_x = static_cast<float>(sp_x);
                sc.sp_y = static_cast<float>(sp_y);
                sc.half_w = hw;
                sc.half_h = hh;
                sc.sp_cos = sp_cos;
                sc.sp_sin = sp_sin;
                sc.tile_x = d.tile_x;
                sc.tile_y = d.tile_y;
                sc.rel_to = (d.rel_to == 1 || d.rel_to == 5) ? 1.0f : 0.0f;
                sc.premul = static_cast<float>(d.blend_mode + (need_mask ? (static_cast<int>(d.masking_type) * 16) : 0)
                                               + ((kBMGrab && d.blend_mode >= 1) ? 64 : 0)
                                               + ((d.image_smoothing == 0) ? 128 : 0));
                sc.r = pr; sc.g = pg; sc.b = pb; sc.a = pa;

                if (kGrabOpt && !has_deco_filt) {
                    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
                    if (!calc_screen_rect(sc.sp_x, sc.sp_y, hw, hh, sp_cos, sp_sin, (d.rel_to == 1 || d.rel_to == 5), x0, y0, x1, y1)) {
                        continue;
                    }
                    const bool need_grab = (d.blend_mode >= 1);
                    if (need_mask && prog_has_mask && ((any_depth_mask && d.depth != prog_mask_depth) || (any_tag_mask && d.tag != prog_mask_tag))) {
                        flush_prog_batch();
                    }
                    if (need_grab && !prog_batch.empty() && !(depth_grab_ready && d.depth == depth_grab_val)) {
                        bool overlap = false;
                        for (const auto& prev : prog_batch) {
                            if (!(x1 <= prev.x0 || x0 >= prev.x1 || y1 <= prev.y0 || y0 >= prev.y1)) {
                                overlap = true;
                                break;
                            }
                        }
                        if (overlap) flush_prog_batch();
                    }
                    if (need_mask) {
                        prog_has_mask = true;
                        prog_mask_depth = d.depth;
                        prog_mask_tag = d.tag;
                    }
                    if (need_grab) prog_has_grab = true;
                    prog_batch.push_back(ProgDrawItem{sc, gt.srv_slot, x0, y0, x1, y1, d.depth, d.tag, need_mask, need_grab});
                } else {
                    D3D12_CPU_DESCRIPTOR_HANDLE cur_rtv = (bgsep && is_bg_pass) ? bg_rtv : main_rtv;
                    if (need_mask) {
                        ensure_mask_for_depth(d.depth, d.tag, cur_rtv);
                    }
                    if (d.blend_mode >= 1) {
                        ID3D12Resource* cur_rt_res = (bgsep && is_bg_pass) ? bg_rt_
                                                   : (need_post ? scene_rt_ : backbuffers_[frame_idx]);
                        D3D12_RESOURCE_BARRIER b_in[2]{};
                        b_in[0].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                        b_in[0].Transition.pResource = cur_rt_res;
                        b_in[0].Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
                        b_in[0].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
                        b_in[0].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                        b_in[1].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                        b_in[1].Transition.pResource = grab_rt_;
                        b_in[1].Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
                        b_in[1].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
                        b_in[1].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                        cmd_->ResourceBarrier(2, b_in);
                        cmd_->CopyResource(grab_rt_, cur_rt_res);
                        if (g_prof.on) g_prof.grab_copy_cnt++;
                        D3D12_RESOURCE_BARRIER b_out[2]{};
                        b_out[0] = b_in[0];
                        b_out[0].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
                        b_out[0].Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
                        b_out[1] = b_in[1];
                        b_out[1].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
                        b_out[1].Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
                        cmd_->ResourceBarrier(2, b_out);
                    }
                    set_pso(sprite_pso_blend_);
                    set_root(sprite_blend_root_sig_);
                    cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
                    D3D12_GPU_DESCRIPTOR_HANDLE gh = spr_hbase;
                    gh.ptr += static_cast<SIZE_T>(use_srv_slot) * srv_inc_;
                    cmd_->SetGraphicsRootDescriptorTable(1, gh);
                    D3D12_GPU_DESCRIPTOR_HANDLE gbh = spr_hbase;
                    gbh.ptr += static_cast<SIZE_T>(GRAB_SRV_SLOT) * srv_inc_;
                    cmd_->SetGraphicsRootDescriptorTable(2, gbh);
                    D3D12_GPU_DESCRIPTOR_HANDLE mkh = spr_hbase;
                    mkh.ptr += static_cast<SIZE_T>(MASK_SRV_SLOT) * srv_inc_;
                    cmd_->SetGraphicsRootDescriptorTable(3, mkh);
                    set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
                    cmd_->DrawInstanced(4, 1, 0, 0);
                    if (prof) { ++g_prof.c_spr_draw; ++g_prof.c_pso_set; }
                }
            } else if (can_batch && !has_deco_filt && d.image_smoothing != 0 && sprite_i_used < sprite_i_cap_) {
                flush_prog_batch();
                const bool unify = use_unify_premul && (d.blend_mode == 0 || d.blend_mode == 1);
                const uint8_t eff_blend = unify ? 100 : d.blend_mode;
                if (batch_count > 0 && eff_blend != batch_blend) {
                    flush_deco_batch();
                }
                if (batch_count == 0) {
                    batch_blend = eff_blend;
                    batch_start = sprite_i_used;
                }
                uint32_t fbits = (d.rel_to == 1 || d.rel_to == 5) ? 1u : 0u;
                if (unify) {
                    fbits |= 2u;
                    if (d.blend_mode == 1) fbits |= 4u;
                }
                SpriteInst tmp{};
                tmp.x = static_cast<float>(sp_x);
                tmp.y = static_cast<float>(sp_y);
                tmp.half_w = hw;
                tmp.half_h = hh;
                tmp.cos_v = sp_cos;
                tmp.sin_v = sp_sin;
                tmp.r = pr; tmp.g = pg; tmp.b = pb; tmp.a = pa;
                tmp.tile_x = d.tile_x;
                tmp.tile_y = d.tile_y;
                tmp.rel_to = static_cast<float>(fbits);
                tmp.pad = 0.0f;
                tmp.uv_off_y = 0.0f;
                tmp.tex_idx = gt.srv_slot;
                std::memcpy(&sprite_i_mapped_[static_cast<size_t>(frame_idx) * sprite_i_cap_ + sprite_i_used], &tmp, sizeof(SpriteInst));
                ++sprite_i_used;
                ++batch_count;
            } else {
                flush_prog_batch();
                flush_deco_batch();
                inst_cb_bound = false;
                SpriteConstants sc{};
                sc.cam_x = dfc.cam_x;
                sc.cam_y = dfc.cam_y;
                sc.cam_cos = dfc.cos_r;
                sc.cam_sin = dfc.sin_r;
                sc.scale_x = dfc.scale_x;
                sc.scale_y = dfc.scale_y;
                sc.sp_x = static_cast<float>(sp_x);
                sc.sp_y = static_cast<float>(sp_y);
                sc.half_w = hw;
                sc.half_h = hh;
                sc.sp_cos = sp_cos;
                sc.sp_sin = sp_sin;
                sc.tile_x = d.tile_x;
                sc.tile_y = d.tile_y;
                sc.rel_to = (d.rel_to == 1 || d.rel_to == 5) ? 1.0f : 0.0f;
                sc.premul = (d.blend_mode != 0) ? 1.0f : 0.0f;
                sc.r = pr; sc.g = pg; sc.b = pb; sc.a = pa;

                ID3D12PipelineState* blend_pso = (d.image_smoothing == 0 && sprite_pso_alpha_point_)
                    ? sprite_pso_alpha_point_ : sprite_pso_alpha_;
                if (d.blend_mode == 1) blend_pso = sprite_pso_add_;
                else if (d.blend_mode == 2) blend_pso = sprite_pso_screen_;
                else if (d.blend_mode == 3) blend_pso = sprite_pso_mul_;
                else if (d.blend_mode == 4) blend_pso = sprite_pso_diff_;
                set_pso(blend_pso);
                set_root(sprite_root_sig_);
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
                D3D12_GPU_DESCRIPTOR_HANDLE gh = spr_hbase;
                gh.ptr += static_cast<SIZE_T>(use_srv_slot) * srv_inc_;
                cmd_->SetGraphicsRootDescriptorTable(1, gh);
                set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
                cmd_->DrawInstanced(4, 1, 0, 0);
                if (prof) { ++g_prof.c_spr_draw; ++g_prof.c_pso_set; }
            }
        }
        flush_overlays_until(0, 0, true);
        flush_deco_batch();
        flush_prog_batch();
        depth_grab_ready = false;
        if (stat_skipped > 0) {
            static const Chart* s_last_skip_chart = nullptr;
            static int s_skip_logs = 0;
            if (s_last_skip_chart != &chart) { s_last_skip_chart = &chart; s_skip_logs = 0; }
            if (s_skip_logs < 5) {
                ++s_skip_logs;
                std::fprintf(stderr, "[DecoSkip] %s t=%.3f skipped=%d/%zu\n",
                             stat_tag, static_cast<double>(hud.time_sec), stat_skipped, list.size());
            }
        }
        if (kDecoStat) {
            std::fprintf(stderr, "[DecoStat] %s t=%.3f n=%d skip=%d sumA=%.2f sumPx=%.0f sumAPx=%.0f frame=%d\n",
                         stat_tag, static_cast<double>(hud.time_sec), stat_drawn, stat_skipped,
                         stat_sum_a, stat_sum_px, stat_sum_a_px, frame_idx);
        }
    };

    size_t part_fg_begin = 0;
    while (part_fg_begin < vfx_.particles.size() && vfx_.particles[part_fg_begin].depth >= 0) {
        ++part_fg_begin;
    }
    size_t op_fg_begin = 0;
    while (op_fg_begin < vfx_.obj_planets.size() && vfx_.obj_planets[op_fg_begin].depth >= 0) {
        ++op_fg_begin;
    }
    size_t ob_fg_begin = 0;
    while (ob_fg_begin < vfx_.obj_bubbles.size() && vfx_.obj_bubbles[ob_fg_begin].depth >= 0) {
        ++ob_fg_begin;
    }

    if (bgsep) {
        cmd_->OMSetRenderTargets(1, &bg_rtv, FALSE, nullptr);
        if (EngineConfig::get().raw("HYPERORBIT_BGSEP_DBG")) {
            std::fprintf(stderr, "[BgSep] bg_rtv.ptr=0x%llx n=%zu first=(%.2f,%.2f,%.2f,%.2f) pos=%.1f,%.1f sc=%.2f,%.2f depth=%d\n",
                         static_cast<unsigned long long>(bg_rtv.ptr), vfx_.bg_decos.size(),
                         vfx_.bg_decos.empty() ? 0.0 : static_cast<double>(vfx_.bg_decos[0].r),
                         vfx_.bg_decos.empty() ? 0.0 : static_cast<double>(vfx_.bg_decos[0].g),
                         vfx_.bg_decos.empty() ? 0.0 : static_cast<double>(vfx_.bg_decos[0].b),
                         vfx_.bg_decos.empty() ? 0.0 : static_cast<double>(vfx_.bg_decos[0].a),
                         vfx_.bg_decos.empty() ? 0.0 : vfx_.bg_decos[0].x,
                         vfx_.bg_decos.empty() ? 0.0 : vfx_.bg_decos[0].y,
                         vfx_.bg_decos.empty() ? 0.0 : static_cast<double>(vfx_.bg_decos[0].scale_x),
                         vfx_.bg_decos.empty() ? 0.0 : static_cast<double>(vfx_.bg_decos[0].scale_y),
                         vfx_.bg_decos.empty() ? 0 : vfx_.bg_decos[0].depth);
        }
    }
    {
        // 6.210：HOM 背景累积。原版背景相机 `clearFlags=Depth` ⇒ 每帧只把新的背景装饰叠上去，
        // 永不擦除；Background Flash 黑罩住在 layer 10（=背景相机层），所以它在背景层内按 (1-a)
        // 逐帧擦掉累积，而不是擦整帧。见 docs\对齐台账.md 6.209。
        // HYPERORBIT_HOMBGIT=N 在**一帧内**多迭代 N 次，用来验证「累积收敛成固定点、与帧数无关」。
        int bg_iters = 1;
        if (hom_accum) {
            if (const char* e = EngineConfig::get().raw("HYPERORBIT_HOMBGIT")) {
                bg_iters = std::atoi(e);
                if (bg_iters < 1) bg_iters = 1;
                if (bg_iters > 64) bg_iters = 64;
            }
        }
        static const bool kNoBgDraw = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_NOBG");   // 6.220：整层背景不画，用于量净贡献
            return s && *s == '1';
        }();
        for (int it = 0; it < bg_iters; ++it) {
            if (hom_accum && bg_flash_end > 0) {
                if (EngineConfig::get().raw("HYPERORBIT_BGSEP_DBG")) {
                    std::fprintf(stderr, "[BgVeil] it=%d/%d n=%zu t=%.3f\n", it, bg_iters,
                                 bg_flash_end, static_cast<double>(hud.time_sec));
                }
                set_pso(pso_);
                set_root(root_sig_);
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(FrameConstants) / 4, &fc, 0);
                cmd_->SetGraphicsRootShaderResourceView(1, inst_upload_->GetGPUVirtualAddress() + offset_bytes);
                cmd_->SetGraphicsRootShaderResourceView(3, ident_slots_->GetGPUVirtualAddress());
                cmd_->SetGraphicsRootDescriptorTable(2, tile_tex_h);
                cmd_->SetGraphicsRootDescriptorTable(6, tilenone_h);
        cmd_->SetGraphicsRootDescriptorTable(7, gem_h);
        cmd_->SetGraphicsRootDescriptorTable(8, hud_font_h);
                {
                    UINT c[4] = { 0u, 0u, 0u, 0u };
                    cmd_->SetGraphicsRoot32BitConstants(5, 4, c, 0);
                    cmd_->SetGraphicsRootShaderResourceView(4, ident_slots_->GetGPUVirtualAddress());
                }
                set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
                cmd_->DrawInstanced(4, static_cast<UINT>(bg_flash_end), 0, 0);
            }
            if (!kNoBgDraw) draw_decos(vfx_.bg_decos, "bg", 0, part_fg_begin, bg_text_draws_, 0, op_fg_begin, 0, ob_fg_begin);
        }
    }
    if (bgsep) cmd_->OMSetRenderTargets(1, &main_rtv, FALSE, nullptr);
    // 6.212：HOM 分层必须把背景层合成到**下面**，不能再靠 post 的 `fg + bg*(1-fg.a)`。
    // 原因（126 s 实测三组）：HOM 开 7.27 ｜ NOHOM 68.70 ｜ 只出背景层 109.54。
    // 加色层（bl=1）走 ONE/ONE 时 alpha 侧是 `ONE + INV_SRC_ALPHA`，a=1 的巨幅 quad 会把
    // 前景靶的 alpha 写成 1 ⇒ (1-a)=0 把整张背景抹掉，只剩前景那点 0.43*tex。
    // 原版语义（scrController.EnableHallOfMirrors）：Bgcamstatic.clearFlags=Depth 逐帧累积背景，
    // 主相机 clearFlags=Color 只在帧首清一次 —— 前景直接盖在已画好的背景上。
    // 这里用一次 CopyResource 等价实现（两步之间主靶上还没画任何东西）。
    if (bgsep && hom_accum && scene_rt_) {
        D3D12_RESOURCE_BARRIER cbar[2]{};
        cbar[0].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        cbar[0].Transition.pResource = bg_rt_;
        cbar[0].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        cbar[0].Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        cbar[0].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
        cbar[1].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        cbar[1].Transition.pResource = scene_rt_;
        cbar[1].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        cbar[1].Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        cbar[1].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
        cmd_->ResourceBarrier(2, cbar);
        cmd_->CopyResource(scene_rt_, bg_rt_);
        cbar[0].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
        cbar[0].Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        cbar[1].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
        cbar[1].Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        cmd_->ResourceBarrier(2, cbar);
        if (g_prof.on) g_prof.grab_copy_cnt++;
    }
    if (bgsep && hom_accum && c.bg_filter_active && scene_rt_ && w1_rt_ && bg_rt_ &&
        post_pso_ && post_cb_upload_ && post_cb_mapped_) {
        if (kBgSeqOff || record_bg_post_chain()) record_bg_post_merged();
        cmd_->OMSetRenderTargets(1, &main_rtv, FALSE, nullptr);
    }

    // 粒子（AddParticle 的贴图粒子）已按 depth 穿插进 draw_decos("bg"/"fg") 渲染；
    // 无贴图粒子（image_id < 0）仍由下方白点实例流绘制。

    // 绘制顺序：砖块 → 事件图标 → 行星拖尾 → 行星本体 → 前景
    // （拖尾必须压事件图标之上，否则图标会把拖尾盖掉；行星本体再压在拖尾之上）
    // instances_ 下标 → GPU 缓冲槽位：并行发射那帧砖块段不在 instances_ 里，
    // 它在 GPU 缓冲里占 [tile_base, tile_phys_end) 这一整段。
    // 起点用“大于”换算（下标正好等于 tile_base 表示砖块段开头，不加），
    // 终点用“大于等于”（下标等于 tile_base 表示砖块段末尾，要加上整段长度），
    // 这样跨过砖块段的区间长度自然就是“砖块段之前的部分 + 整段砖”。
    auto inst_slot_a = [&](size_t i) { return (tile_extra > 0 && i > tile_base) ? i + tile_extra : i; };
    auto inst_slot_b = [&](size_t i) { return (tile_extra > 0 && i >= tile_base) ? i + tile_extra : i; };
    // 绑 b1（色波周期）+ t4（色波颜色表）。非砖实例把 pulseLen 绑 0，VS 里的查表分支直接不成立。
        auto bind_color_lut = [&](bool with_lut, UINT slot_base = 0, float tex_inv = 0.0f,
                              float tex_ratio = 0.0f, bool direct_rev = false) {
        UINT len = 0;
        D3D12_GPU_VIRTUAL_ADDRESS va = 0;
        if (with_lut && col_lut_up_ && col_lut_cap_ > 0) {
            len = static_cast<UINT>(lut_len_);
            va = col_lut_up_->GetGPUVirtualAddress() +
                 static_cast<UINT64>(frame_idx) * col_lut_cap_ * 4 * sizeof(float);
        }
        if (direct_rev) len |= 0x80000000u;
        if (va == 0) va = ident_slots_->GetGPUVirtualAddress();   // 占位（不会被采样）
        UINT cb[6] = { len, slot_base, 0u, 0u, 0u, 0u };
        std::memcpy(&cb[2], &tex_inv, sizeof(float));
        std::memcpy(&cb[3], &tex_ratio, sizeof(float));
        std::memcpy(&cb[4], &c.base_dim_x, sizeof(float));
        std::memcpy(&cb[5], &c.base_dim_y, sizeof(float));
        cmd_->SetGraphicsRoot32BitConstants(5, 6, cb, 0);
        cmd_->SetGraphicsRootShaderResourceView(4, va);
    };
    auto draw_inst_slots = [&](size_t slot, size_t count) {
        if (count == 0) return;
        set_pso(pso_);
        set_root(root_sig_);
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(FrameConstants) / 4, &fc, 0);
        cmd_->SetGraphicsRootShaderResourceView(1, inst_upload_->GetGPUVirtualAddress() + offset_bytes + slot * sizeof(InstanceData));
        // 恒等槽位表：槽位号就是"相对这条缓冲起点"的下标（0,1,2,...），偏移全在基址上
        cmd_->SetGraphicsRootShaderResourceView(3, ident_slots_->GetGPUVirtualAddress());
        cmd_->SetGraphicsRootDescriptorTable(2, tile_tex_h);
        cmd_->SetGraphicsRootDescriptorTable(6, tilenone_h);
        cmd_->SetGraphicsRootDescriptorTable(7, gem_h);
        cmd_->SetGraphicsRootDescriptorTable(8, hud_font_h);
        bind_color_lut(false, 0);
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        cmd_->DrawInstanced(4, static_cast<UINT>(count), 0, 0);
        if (prof) ++g_prof.c_inst_draw;
    };
    // 常驻缓存里的砖：实例本体在显存，槽位表是本帧现填的。按段下发（段内槽位连续）。
    auto draw_cached_tiles = [&]() {
        if (!cache_used || cache_total == 0 || !tile_cache_vram_) return;
        set_pso(pso_);
        set_root(root_sig_);
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(FrameConstants) / 4, &fc, 0);
        cmd_->SetGraphicsRootShaderResourceView(1, tile_cache_vram_->GetGPUVirtualAddress());
        cmd_->SetGraphicsRootDescriptorTable(2, tile_tex_h);
        cmd_->SetGraphicsRootDescriptorTable(6, tilenone_h);
        cmd_->SetGraphicsRootDescriptorTable(7, gem_h);
        cmd_->SetGraphicsRootDescriptorTable(8, hud_font_h);
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        const UINT64 slots_base_off =
            static_cast<UINT64>(frame_idx) * tile_slots_cap_ * sizeof(uint32_t);
        cmd_->SetGraphicsRootShaderResourceView(3, tile_slots_up_->GetGPUVirtualAddress() + slots_base_off);
        bind_color_lut(true);
        static const char* tc_part_env = EngineConfig::get().raw("HYPERORBIT_TC_PART");
        const int tc_only = tc_part_env ? std::atoi(tc_part_env) : -1;
        static const char* tc_cap_env = EngineConfig::get().raw("HYPERORBIT_TC_CAP");
        const long tc_cap = tc_cap_env ? std::atol(tc_cap_env) : -1;
        if (!c.cache_runs.empty()) {
            const UINT lut_len_base = (col_lut_up_ && col_lut_cap_ > 0) ? static_cast<UINT>(lut_len_) : 0u;
            for (const auto& run : c.cache_runs) {
                if (run.count == 0) continue;
                ID3D12PipelineState* p = (run.direct_rev && run.opaque && pso_far_opaque_)
                    ? pso_far_opaque_
                    : (pso_far_ ? pso_far_ : pso_);
                set_pso(p);
                UINT lut_c[6] = { lut_len_base | (run.direct_rev ? 0x80000000u : 0u), run.base, 0u, 0u, 0u, 0u };
                std::memcpy(&lut_c[4], &c.base_dim_x, sizeof(float));
                std::memcpy(&lut_c[5], &c.base_dim_y, sizeof(float));
                cmd_->SetGraphicsRoot32BitConstants(5, 6, lut_c, 0);
                cmd_->DrawInstanced(4, run.count, 0, 0);
                if (prof) ++g_prof.c_inst_draw;
            }
        } else {
            for (unsigned t = 0; t < cache_parts; ++t) {
                if (cache_slot_cnt[t] == 0) continue;
                if (tc_only >= 0 && static_cast<int>(t) != tc_only) continue;
                size_t cnt = cache_slot_cnt[t];
                if (tc_cap >= 0 && static_cast<size_t>(tc_cap) < cnt) cnt = static_cast<size_t>(tc_cap);
                static const char* tc_sadd_env = EngineConfig::get().raw("HYPERORBIT_TC_START_ADD");
                const long tc_sadd = tc_sadd_env ? std::atol(tc_sadd_env) : 0;
                // 段起点走 b1.gSlotBase（不靠 StartInstanceLocation，见 VSMain 注释）
                bind_color_lut(true, static_cast<UINT>(cache_slot_phys[t] + static_cast<size_t>(tc_sadd)));
                cmd_->DrawInstanced(4, static_cast<UINT>(cnt), 0, 0);
            }
        }
    };
    // ChangeTrack 的 trackTexture：取某段砖面贴图的描述符（0 = 原版默认砖面）
    auto tile_tex_handle = [&](int32_t tid) -> D3D12_GPU_DESCRIPTOR_HANDLE {
        if (tid > 0 && static_cast<size_t>(tid) <= track_textures_.size()) {
            const GpuTexture& gt = track_textures_[static_cast<size_t>(tid) - 1];
            if (gt.res) {
                D3D12_GPU_DESCRIPTOR_HANDLE h = srv_heap_->GetGPUDescriptorHandleForHeapStart();
                h.ptr += static_cast<SIZE_T>(gt.srv_slot) * srv_inc_;
                return h;
            }
        }
// 无初值字段（原局部未初始化）: tile_tex_h
        return c.tile_tex_h;
    };
    auto draw_inst_slots_tex = [&](size_t slot, size_t count, int32_t tid, float tscale) {
        if (count == 0) return;
        if (tid <= 0 || static_cast<size_t>(tid) > track_textures_.size()) { draw_inst_slots(slot, count); return; }
        set_pso(pso_);
        set_root(root_sig_);
        // 6.701：pad 抬到 3 = 本 run 用的是自定义砖面贴图（见 floor.hlsl 的 tex_custom）
        FrameConstants fc_tex = fc;
        if (fc_tex.pad < 3.0f) fc_tex.pad = 3.0f;
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(FrameConstants) / 4, &fc_tex, 0);
        cmd_->SetGraphicsRootShaderResourceView(1, inst_upload_->GetGPUVirtualAddress() + offset_bytes + slot * sizeof(InstanceData));
        cmd_->SetGraphicsRootShaderResourceView(3, ident_slots_->GetGPUVirtualAddress());
        cmd_->SetGraphicsRootDescriptorTable(2, tile_tex_handle(tid));
        cmd_->SetGraphicsRootDescriptorTable(6, tilenone_h);
        cmd_->SetGraphicsRootDescriptorTable(7, gem_h);
        cmd_->SetGraphicsRootDescriptorTable(8, hud_font_h);
        // 原版 scrFloor.SetTrackStyle：自定义贴图时 _TileScale = customTextureScale
        // （默认贴图才是 10），_TextureRatio = w / h 用来修正非正方形贴图的横向重复。
        const GpuTexture& gt = track_textures_[static_cast<size_t>(tid) - 1];
        const float inv = 1.0f / std::max(tscale, 0.02f);
        const float ratio = (gt.orig_h > 0) ? (static_cast<float>(gt.orig_w) / static_cast<float>(gt.orig_h)) : 1.0f;
        bind_color_lut(false, 0, inv, ratio);
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        cmd_->DrawInstanced(4, static_cast<UINT>(count), 0, 0);
        if (prof) ++g_prof.c_inst_draw;
    };
    // 槽位区间 → 若干次 Draw：槽位空间里 [0, tile_base) 是前缀，按原样一次画完；
    // [tile_base, tile_base+tile_extra) 是砖块段，直写模式下被切成若干小段、段间留了
    // 空洞（按最坏情况预留），必须逐段下发；之后是尾巴（拖尾/行星/前景），
    // 整体从 tile_phys_end 开始。
    auto draw_slot_range = [&](size_t s0, size_t s1) {
        if (s1 <= s0) return;
        // 自定义砖面贴图的谱：砖段按 tex_runs_ 分段下发（每段一次贴图绑定），
        // 砖段前后的前缀/尾巴仍是默认砖面。这条路上 tile_extra 恒为 0（走单线程发射）。
        if (tex_mode) {
            if (s0 < tile_base) {
                const size_t e = std::min(s1, tile_base);
                draw_inst_slots(s0, e - s0);
            }
            const size_t a = std::max(s0, tile_base);
            const size_t b = std::min(s1, tex_tiles_end);
            if (b > a) {
                for (const auto& r : tex_runs_) {
                    if (r.e <= a) continue;
                    if (r.b >= b) break;
                    const size_t rb = std::max<size_t>(r.b, a);
                    const size_t re = std::min<size_t>(r.e, b);
                    if (re > rb) draw_inst_slots_tex(rb, re - rb, r.tex, r.scale);
                }
            }
            if (s1 > tex_tiles_end) {
                const size_t st = std::max(s0, tex_tiles_end);
                draw_inst_slots(st, s1 - st);
            }
            return;
        }
        const size_t tb = tile_base;
        const size_t tt = tile_base + tile_extra;
        if (s0 < tb) {
            const size_t e = std::min(s1, tb);
            draw_inst_slots(s0, e - s0);
        }
        const size_t lo = std::max(s0, tb);
        const size_t hi = std::min(s1, tt);
        if (hi > lo) {
            for (unsigned t = 0; t < tile_parts_used; ++t) {
                const size_t c0 = tile_cum[t];
                const size_t c1 = c0 + tile_cnt[t];
                const size_t l = std::max(lo - tb, c0);
                const size_t h = std::min(hi - tb, c1);
                if (h > l) draw_inst_slots(tile_phys[t] + (l - c0), h - l);
            }
        }
        if (s1 > tt) {
            const size_t e = std::max(s0, tt);
            draw_inst_slots(tile_phys_end + (e - tt), s1 - e);
        }
    };
    auto draw_inst_range = [&](size_t a, size_t b) {
        if (b <= a) return;
        draw_slot_range(inst_slot_a(a), inst_slot_b(b));
    };
    auto draw_sprite_one = [&](const BuiltinSpriteDraw& ws) {
        SpriteConstants sc{};
        sc.cam_x = fc.cam_x;
        sc.cam_y = fc.cam_y;
        sc.cam_cos = fc.cos_r;
        sc.cam_sin = fc.sin_r;
        sc.scale_x = fc.scale_x;
        sc.scale_y = fc.scale_y;
        sc.sp_x = ws.x;
        sc.sp_y = ws.y;
        sc.half_w = ws.half_w;
        sc.half_h = ws.half_h;
        sc.sp_cos = std::cos(ws.rot_rad);
        sc.sp_sin = std::sin(ws.rot_rad);
        sc.tile_x = ws.tile_u;
        sc.tile_y = 1.0f;
        sc.rel_to = 0.0f;
        sc.premul = (ws.blend_mode != 0) ? 1.0f : 0.0f;
        sc.r = ws.r; sc.g = ws.g; sc.b = ws.b; sc.a = ws.a;

        set_pso(ws.blend_mode == 1 ? sprite_pso_add_ : sprite_pso_alpha_);
        set_root(sprite_root_sig_);
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
        D3D12_GPU_DESCRIPTOR_HANDLE gh = srv_heap_->GetGPUDescriptorHandleForHeapStart();
        gh.ptr += static_cast<SIZE_T>(ws.slot) * srv_inc_;
        cmd_->SetGraphicsRootDescriptorTable(1, gh);
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        cmd_->DrawInstanced(4, 1, 0, 0);
        if (prof) { ++g_prof.c_spr_draw; ++g_prof.c_pso_set; }
    };
    auto draw_sprite_list = [&](const std::vector<BuiltinSpriteDraw>& list) {
        for (const auto& ws : list) draw_sprite_one(ws);
    };
    // 批量：把整表按原顺序写进实例缓冲，再按“连续相同 (slot, blend=0/1)”切 run 下发。
    // 混合模式 2/3/4（screen/mul/diff）数量极少，仍走单条路径，顺序不变。
    // 同一帧里 world / overlay 会各调一次 batch：命令列表整帧最后提交时才读缓冲，
    // 若两次都用段首地址，后一次会把前一次的数据覆盖掉，所以按游标往后追加。
    auto draw_sprite_batch = [&](const std::vector<BuiltinSpriteDraw>& list) {
        if (!sprite_i_ready_ || list.empty()) { draw_sprite_list(list); return; }
        if (sprite_i_used + list.size() > sprite_i_cap_) {
            // 仅当预估不足时才回退单条绘制（不销毁已录制命令引用的缓冲）
            draw_sprite_list(list);
            return;
        }
        SpriteInst* dst_base = sprite_i_mapped_ + static_cast<size_t>(frame_idx) * sprite_i_cap_
                               + sprite_i_used;
        float last_rot = 1e30f, last_cos = 1.0f, last_sin = 0.0f;
        size_t n = 0;
        for (const auto& ws : list) {
            SpriteInst tmp{};
            tmp.x = ws.x; tmp.y = ws.y;
            tmp.half_w = ws.half_w; tmp.half_h = ws.half_h;
            // 同屏精灵的旋转大多是同一个值（弹字全部跟相机同角），缓存一下省两万次三角函数
            if (ws.rot_rad != last_rot) {
                last_rot = ws.rot_rad;
                last_cos = std::cos(ws.rot_rad);
                last_sin = std::sin(ws.rot_rad);
            }
            tmp.cos_v = last_cos; tmp.sin_v = last_sin;
            tmp.r = ws.r; tmp.g = ws.g; tmp.b = ws.b; tmp.a = ws.a;
            tmp.tile_x = ws.tile_u; tmp.tile_y = 1.0f; tmp.rel_to = 0.0f; tmp.pad = ws.uv_off_x;
            tmp.uv_off_y = 0.0f; tmp.tex_idx = static_cast<uint32_t>(ws.slot);
            std::memcpy(&dst_base[n], &tmp, sizeof(SpriteInst));
            ++n;
        }
        const D3D12_GPU_DESCRIPTOR_HANDLE heap_base = srv_heap_->GetGPUDescriptorHandleForHeapStart();
        size_t s = 0;
        while (s < list.size()) {
            const BuiltinSpriteDraw& h0 = list[s];
            size_t e = s + 1;
            while (e < list.size() && list[e].blend_mode == h0.blend_mode) {
                ++e;
            }
            SpriteInstCB cb{};
            cb.cam_x = fc.cam_x; cb.cam_y = fc.cam_y;
            cb.cam_cos = fc.cos_r; cb.cam_sin = fc.sin_r;
            cb.scale_x = fc.scale_x; cb.scale_y = fc.scale_y;
            cb.premul = (h0.blend_mode != 0) ? 1.0f : 0.0f;
            set_pso(get_sprite_inst_pso(h0.blend_mode));
            set_root(sprite_i_root_sig_);
            cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteInstCB) / 4, &cb, 0);
            cmd_->SetGraphicsRootDescriptorTable(1, heap_base);
            cmd_->SetGraphicsRootShaderResourceView(3, tex_trim_buf_->GetGPUVirtualAddress());
            cmd_->SetGraphicsRootShaderResourceView(
                2, sprite_i_upload_->GetGPUVirtualAddress()
                       + static_cast<UINT64>(frame_idx) * sprite_i_cap_ * sizeof(SpriteInst)
                       + static_cast<UINT64>(sprite_i_used + s) * sizeof(SpriteInst));
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            cmd_->DrawInstanced(4, static_cast<UINT>(e - s), 0, 0);
            if (prof) ++g_prof.c_inst_draw;
            s = e;
        }
        sprite_i_used += n;
    };

    const size_t trail_mid = std::min(trail_begin, world_end);
    // 绘制顺序：砖块（事件图标 + 终点门 + 点亮光晕按 sortingOrder 穿插进来）→ 轨道虚线
    //   → 拖尾 → 行星本体 → 前景。sprite 的先后不再由 push 顺序决定，全部由 draw_order.h
    //   里的原版 sortingOrder 决定：图标 = 砖 + 2，终点门 = 砖 + 1/+3，点亮光晕 = 砖 + 10。
    {
        struct LayerItem {
            int order;
            size_t pos;
            bool by_pos;
            const BuiltinSpriteDraw* d;
        };
        std::vector<LayerItem> items;
        items.reserve(icon_draws_.size() + layer_sprites_.size());
        const size_t io_n = std::min(inst_order_.size(), trail_mid);
        for (const auto& ic : icon_draws_) {
            const int ord = (ic.first < io_n) ? inst_order_[ic.first] : std::numeric_limits<int>::max();
            items.push_back({ord, ic.first, true, &ic.second});
        }
        for (const auto& ks : layer_sprites_) items.push_back({ks.order, 0, false, &ks.d});
        std::stable_sort(items.begin(), items.end(),
                         [](const LayerItem& a, const LayerItem& b) { return a.order < b.order; });
        size_t cursor = bg_flash_end;
        std::vector<BuiltinSpriteDraw> run_sprites;
        for (size_t ii = 0; ii < items.size();) {
            const auto& it = items[ii];
            size_t pos;
            if (it.by_pos) {
                pos = std::min(std::max(it.pos, cursor), trail_mid);
            } else if (order_stream_ok_ && cursor < io_n) {
                pos = draw_order::upper_index(inst_order_, cursor, io_n, it.order);
            } else {
                pos = trail_mid;
            }
            pos = std::min(std::max(pos, cursor), trail_mid);
            draw_inst_range(cursor, pos);
            cursor = pos;
            run_sprites.clear();
            run_sprites.push_back(*it.d);
            size_t jj = ii + 1;
            while (jj < items.size()) {
                const auto& nxt = items[jj];
                size_t npos;
                if (nxt.by_pos) {
                    npos = std::min(std::max(nxt.pos, cursor), trail_mid);
                } else if (order_stream_ok_ && cursor < io_n) {
                    npos = draw_order::upper_index(inst_order_, cursor, io_n, nxt.order);
                } else {
                    npos = trail_mid;
                }
                npos = std::min(std::max(npos, cursor), trail_mid);
                if (npos != pos) break;
                run_sprites.push_back(*nxt.d);
                ++jj;
            }
            if (run_sprites.size() >= 2 && sprite_i_ready_) {
                draw_sprite_batch(run_sprites);
            } else {
                for (const auto& sd : run_sprites) draw_sprite_one(sd);
            }
            ii = jj;
        }
        if (cache_used) {
            // 缓存路径下 instances_ 里没有砖段：[bg_flash_end, tile_base) 是前缀，
            // 砖块画在它之后，再画尾巴 [tile_base, ...)。
            const size_t p = std::max(cursor, std::min(tile_base, trail_mid));
            draw_inst_range(cursor, p);
            draw_cached_tiles();
            draw_inst_range(p, trail_mid);
        } else {
            draw_inst_range(cursor, trail_mid);
        }
    }
    if (!hold_draws_.empty() && hold_pso_ && hold_root_sig_ && builtin_sprites_[BS_HOLD_TEX].res) {
        const size_t vb_bytes = hold_verts_.size() * sizeof(HoldVertex);
        if (ensure_hold_vb_capacity(vb_bytes)) {
            const size_t slice_off = static_cast<size_t>(frame_idx) * hold_vb_cap_;
            std::memcpy(hold_vb_mapped_ + slice_off, hold_verts_.data(), vb_bytes);
            D3D12_VERTEX_BUFFER_VIEW vbv{};
            vbv.BufferLocation = hold_vb_upload_->GetGPUVirtualAddress() + slice_off;
            vbv.SizeInBytes = static_cast<UINT>(vb_bytes);
            vbv.StrideInBytes = sizeof(HoldVertex);
            set_pso(hold_pso_);
            set_root(hold_root_sig_);
            cmd_->IASetVertexBuffers(0, 1, &vbv);
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            D3D12_GPU_DESCRIPTOR_HANDLE hh = srv_heap_->GetGPUDescriptorHandleForHeapStart();
            hh.ptr += static_cast<SIZE_T>(builtin_sprites_[BS_HOLD_TEX].srv_slot) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(1, hh);
            for (const auto& hd : hold_draws_) {
                HoldConstants hc{};
                hc.cam_x = fc.cam_x;
                hc.cam_y = fc.cam_y;
                hc.cam_cos = fc.cos_r;
                hc.cam_sin = fc.sin_r;
                hc.scale_x = fc.scale_x;
                hc.scale_y = fc.scale_y;
                hc.completion = hd.completion;
                hc.angle_length = hd.angle_len;
                hc.fill_r = hd.r;
                hc.fill_g = hd.g;
                hc.fill_b = hd.b;
                hc.fill_a = hd.a;
                hc.time_sec = static_cast<float>(hud.time_sec);
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(HoldConstants) / 4, &hc, 0);
                cmd_->DrawInstanced(hd.vert_count, 1, hd.vb_offset_verts, 0);
            }
        }
    }
    draw_sprite_batch(world_sprites_);
    if (c.popup_sprite_total > 0) {
        const size_t nh = popup_hits_.size();
        const float* pxy = popup_xy_cpu_.data();
        const uint64_t pmask = (popup_xy_ring_cap_ > 0) ? static_cast<uint64_t>(popup_xy_ring_cap_ - 1u) : 0ull;
        const bool use_ring = c.popup_direct_ring && popup_xy_ring_;
        if (popup_pso_ && popup_root_sig_ &&
            (use_ring || ensure_popup_pos_capacity(c.popup_sprite_total))) {
            if (!use_ring) {
                float* pdst = popup_pos_mapped_ + static_cast<size_t>(frame_idx) * popup_pos_cap_ * 2u;
                for (const auto& run : c.popup_runs) {
                    for (uint32_t k = run.k_begin; k < run.k_end; ++k) {
                        const size_t slot = static_cast<size_t>(popup_hits_[nh - 1 - k] & pmask);
                        pdst[0] = pxy[slot * 2u + 0u];
                        pdst[1] = pxy[slot * 2u + 1u];
                        pdst += 2;
                    }
                }
            }
            set_pso(popup_pso_);
            set_root(popup_root_sig_);
            cmd_->SetGraphicsRootShaderResourceView(
                2, use_ring ? popup_xy_ring_->GetGPUVirtualAddress()
                            : (popup_pos_upload_->GetGPUVirtualAddress()
                               + static_cast<UINT64>(frame_idx) * popup_pos_cap_ * 2ull * sizeof(float)));
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            const D3D12_GPU_DESCRIPTOR_HANDLE heap_base = srv_heap_->GetGPUDescriptorHandleForHeapStart();
            const float p_cos = std::cos(c.popup_rot_rad);
            const float p_sin = std::sin(c.popup_rot_rad);
            struct PopupCBData {
                float cam_x, cam_y, cam_cos, cam_sin;
                float scale_x, scale_y, half_w, half_h;
                float rot_cos, rot_sin, lift_x, lift_y;
                float r, g, b, a;
                float u0, v0, u1, v1;
                uint32_t base, rev, pad1, pad2;
            };
            int last_slot = -1;
            uint32_t base_off = 0;
            for (const auto& run : c.popup_runs) {
                const uint32_t cnt = run.k_end - run.k_begin;
                if (cnt == 0) continue;
                if (run.slot != last_slot) {
                    D3D12_GPU_DESCRIPTOR_HANDLE th = heap_base;
                    th.ptr += static_cast<SIZE_T>(run.slot) * srv_inc_;
                    cmd_->SetGraphicsRootDescriptorTable(1, th);
                    last_slot = run.slot;
                }
                float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
                if (tex_trim_mapped_ && static_cast<UINT>(run.slot) < tex_trim_cap_) {
                    const float* tr = tex_trim_mapped_ + static_cast<size_t>(run.slot) * 4u;
                    u0 = tr[0]; v0 = tr[1]; u1 = tr[2]; v1 = tr[3];
                }
                const uint32_t run_base = use_ring ? (run.k_end - 1u) : base_off;
                PopupCBData pcb{
                    fc.cam_x, fc.cam_y, fc.cos_r, fc.sin_r,
                    fc.scale_x, fc.scale_y, run.half_w, run.half_h,
                    p_cos, p_sin, run.lift_wx, run.lift_wy,
                    run.r, run.g, run.b, run.a,
                    u0, v0, u1, v1,
                    run_base, use_ring ? 1u : 0u, 0u, 0u
                };
                cmd_->SetGraphicsRoot32BitConstants(0, 24, &pcb, 0);
                cmd_->DrawInstanced(4, cnt, 0, 0);
                if (prof) ++g_prof.c_inst_draw;
                base_off += cnt;
            }
        } else if (sprite_i_ready_ && sprite_i_used + c.popup_sprite_total <= sprite_i_cap_) {
            SpriteInst* dst = sprite_i_mapped_ + static_cast<size_t>(frame_idx) * sprite_i_cap_ + sprite_i_used;
            const float p_cos = std::cos(c.popup_rot_rad);
            const float p_sin = std::sin(c.popup_rot_rad);
            for (const auto& run : c.popup_runs) {
                SpriteInst tmp{};
                tmp.half_w = run.half_w;
                tmp.half_h = run.half_h;
                tmp.cos_v = p_cos;
                tmp.sin_v = p_sin;
                tmp.r = run.r;
                tmp.g = run.g;
                tmp.b = run.b;
                tmp.a = run.a;
                tmp.tile_x = 1.0f;
                tmp.tile_y = 1.0f;
                tmp.rel_to = 0.0f;
                tmp.pad = 0.0f;
                tmp.uv_off_y = 0.0f;
                tmp.tex_idx = static_cast<uint32_t>(run.slot);
                for (uint32_t k = run.k_begin; k < run.k_end; ++k) {
                    const size_t slot = static_cast<size_t>(popup_hits_[nh - 1 - k] & pmask);
                    tmp.x = pxy[slot * 2u + 0u] + run.lift_wx;
                    tmp.y = pxy[slot * 2u + 1u] + run.lift_wy;
                    std::memcpy(dst++, &tmp, sizeof(SpriteInst));
                }
            }
            const D3D12_GPU_DESCRIPTOR_HANDLE heap_base = srv_heap_->GetGPUDescriptorHandleForHeapStart();
            SpriteInstCB cb{};
            cb.cam_x = fc.cam_x; cb.cam_y = fc.cam_y;
            cb.cam_cos = fc.cos_r; cb.cam_sin = fc.sin_r;
            cb.scale_x = fc.scale_x; cb.scale_y = fc.scale_y;
            cb.premul = 0.0f;
            set_pso(get_sprite_inst_pso(0));
            set_root(sprite_i_root_sig_);
            cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteInstCB) / 4, &cb, 0);
            cmd_->SetGraphicsRootDescriptorTable(1, heap_base);
            cmd_->SetGraphicsRootShaderResourceView(3, tex_trim_buf_->GetGPUVirtualAddress());
            cmd_->SetGraphicsRootShaderResourceView(
                2, sprite_i_upload_->GetGPUVirtualAddress()
                       + static_cast<UINT64>(frame_idx) * sprite_i_cap_ * sizeof(SpriteInst)
                       + static_cast<UINT64>(sprite_i_used) * sizeof(SpriteInst));
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            cmd_->DrawInstanced(4, static_cast<UINT>(c.popup_sprite_total), 0, 0);
            if (prof) ++g_prof.c_inst_draw;
            sprite_i_used += c.popup_sprite_total;
        } else {
            for (const auto& run : c.popup_runs) {
                for (uint32_t k = run.k_begin; k < run.k_end; ++k) {
                    const size_t slot = static_cast<size_t>(popup_hits_[nh - 1 - k] & pmask);
                    draw_sprite_one({run.slot, pxy[slot * 2u + 0u] + run.lift_wx, pxy[slot * 2u + 1u] + run.lift_wy,
                                     run.half_w, run.half_h, c.popup_rot_rad,
                                     run.r, run.g, run.b, run.a, 0});
                }
            }
        }
    }
    draw_inst_range(trail_mid, world_end);
    draw_sprite_batch(overlay_sprites_);
    // 6.639：行星 Core/Sparks 粒子画在最上（原版同 sortingOrder，注册顺序在本体之后）
    draw_sprite_batch(planet_fx_sprites_);

    // 6.167：原版 FG Flash 的 sortingLayer 是 "FgFlash"，在 "Default" 之下——
    //   88.5 s 整屏灰罩（Default/50 的 tiled 云层）盖住了黑色 Flash，Invert 之后才得到 179 而不是纯白。
    //   所以 FG Flash 必须画在 FG 装饰之前。
    if (fg_flash_end > world_end) {
        auto post_slot = [&](size_t i) -> size_t {
            return (tile_extra > 0 && i >= tile_base) ? (i + tile_extra) : i;
        };
        draw_slot_range(post_slot(world_end), post_slot(fg_flash_end));
    }

    draw_decos(vfx_.fg_decos, "fg", part_fg_begin, vfx_.particles.size(), fg_text_draws_,
               op_fg_begin, vfx_.obj_planets.size(), ob_fg_begin, vfx_.obj_bubbles.size());

    gpu_mark(GS_SCENE_END);   // 6.677：世界/砖块/装饰全部录完
}

// record_post —— 旧 render.inl 5563-6042
