// renderer_parts/render.inl — render() 主体，按 Pass 拆成 8 个成员函数（2026-12-15）
//
// 结构：FrameCtx 显式承载原 render() 里跨 Pass 的局部变量；每个函数开头用 auto& 别名绑定到
// FrameCtx 字段，函数体逐行与原 render() 一致（只把“声明行”改成写回 FrameCtx）。
// 目的：零行为差异（表达式、运算顺序、include 次序、宏均未改）。原文来自渲染器 11k 行时代。


// build_frame —— 旧 render.inl 5-669
void D3D12Renderer::build_frame(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud) {
    auto& BLK_SUB = c.BLK_SUB;
    auto& BLK_SZ = c.BLK_SZ;
    auto& N = c.N;
    auto& aspect = c.aspect;
    auto& barrier = c.barrier;
    auto& bg_rtv = c.bg_rtv;
    auto& bgsep = c.bgsep;
    auto& blocks_ok = c.blocks_ok;
    auto& cam_x = c.cam_x;
    auto& cam_y = c.cam_y;
    auto& cur_pso = c.cur_pso;
    auto& cur_root = c.cur_root;
    auto& cur_topo = c.cur_topo;
    auto& eff_zoom = c.eff_zoom;
    auto& end = c.end;
    auto& frame_idx = c.frame_idx;
    auto& heaps = c.heaps;
    auto& hom_accum = c.hom_accum;
    auto& hom_flash_pack = c.hom_flash_pack;
    auto& kDisplayDim = c.kDisplayDim;
    auto& main_rtv = c.main_rtv;
    auto& nblk = c.nblk;
    auto& need_post = c.need_post;
    auto& overview_on = c.overview_on;
    auto& prof = c.prof;
    auto& px_per_unit = c.px_per_unit;
    auto& rtv = c.rtv;
    auto& scissor = c.scissor;
    auto& start = c.start;
    auto& t_c1 = c.t_c1;
    auto& t_c2 = c.t_c2;
    auto& t_clears = c.t_clears;
    auto& t_prevfx = c.t_prevfx;
    auto& t_reset = c.t_reset;
    auto& tiles_off = c.tiles_off;
    auto& units_half_h = c.units_half_h;
    auto& units_half_w = c.units_half_w;
    auto& vp = c.vp;
    auto& g_lit_glow_draws = c.g_lit_glow_draws;

    g_prof.init();
c.prof = g_prof.on;
c.t_begin = prof ? prof_now_ms() : 0.0;
    frame_deco_up_ms_ = 0.0;

    // WC 写带宽线性度探针（诊断用，HYPERORBIT_WCBENCH=1）：向映射内存写 2/4/8/12/16 MB，
    // 分别测"纯常量填充"和"从普通内存 memcpy"。用来判断 parallelEmit 是不是撞在
    // 写 WC 的带宽地板上 —— 若是，耗时对字节数应近似线性；不线性则瓶颈在别处。
    if (EngineConfig::get().raw("HYPERORBIT_WCBENCH") && !wcb_bench_done_ && inst_mapped_ != nullptr) {
        wcb_bench_done_ = true;
        const size_t total_bytes =
            static_cast<size_t>(FRAME_COUNT) * inst_cap_ * sizeof(InstanceData);
        std::fprintf(stderr, "[WCB] mapped %.1f MB, %u threads\n",
                     total_bytes / 1048576.0, 6u);
        std::vector<float> srcbuf;
        for (size_t mb = 2; mb <= 16; mb += (mb < 8 ? 2 : 4)) {
            const size_t bytes = mb << 20;
            if (bytes > total_bytes) break;
            double best_a = 1e9, best_b = 1e9;
            for (int rep = 0; rep < 7; ++rep) {
                const double t0 = prof_now_ms();
                run_parallel(6, [&](unsigned t) {
                    float* p = reinterpret_cast<float*>(inst_mapped_) + (bytes / 4) * t / 6;
                    float* e = reinterpret_cast<float*>(inst_mapped_) + (bytes / 4) * (t + 1) / 6;
                    for (; p + 4 <= e; p += 4) {
                        p[0] = 1.0f; p[1] = 2.0f; p[2] = 3.0f; p[3] = 4.0f;
                    }
                });
                best_a = std::min(best_a, prof_now_ms() - t0);
            }
            srcbuf.assign(bytes / 4, 1.0f);
            for (int rep = 0; rep < 7; ++rep) {
                const double t0 = prof_now_ms();
                run_parallel(6, [&](unsigned t) {
                    const size_t a = bytes * t / 6, b = bytes * (t + 1) / 6;
                    std::memcpy(inst_mapped_ + a,
                                reinterpret_cast<const char*>(srcbuf.data()) + a, b - a);
                });
                best_b = std::min(best_b, prof_now_ms() - t0);
            }
            std::fprintf(stderr,
                         "[WCB] %2zuMB  fill %.3f ms (%.2f GB/s)  memcpy %.3f ms (%.2f GB/s)\n",
                         mb, best_a, bytes / best_a / 1e6, best_b, bytes / best_b / 1e6);
        }
    }

    if (swapchain_waitable_ && !capture_dst_) {
        WaitForSingleObjectEx(swapchain_waitable_, 1000, TRUE);
    }
    c.frame_idx = swapchain_->GetCurrentBackBufferIndex();
    cur_frame_idx_ = c.frame_idx;
    const UINT64 fv = fence_values_[frame_idx];
    if (fv != 0 && fence_->GetCompletedValue() < fv) {
        bool done = false;
        for (int sp = 0; sp < 4096; ++sp) {
            YieldProcessor();
            if ((sp & 31) == 31 && fence_->GetCompletedValue() >= fv) { done = true; break; }
        }
        if (!done) {
            fence_->SetEventOnCompletion(fv, fence_event_);
            WaitForSingleObject(fence_event_, INFINITE);
        }
    }
    flush_retired_textures(frame_idx);
    ++tex_frame_counter_;
    // 6.677：这一圈（FRAME_COUNT 帧前）的 GPU 时间已经落盘，回读进 [Prof] 的 gpu 行
    ts_harvest(frame_idx);
c.t_fence = prof ? prof_now_ms() : 0.0;

    // 全谱概览层：只在缩得很远（砖不足约 1.2px）时作为"底图"出现，
    // 逐砖绘制仍然保留（按缩放下调预算），所以永远不会出现"砖块突然消失"。
    if (overview_chart_ != nullptr && overview_chart_ != &chart) release_overview();
    {
        const double ov_eff_zoom = compute_eff_zoom(cam.zoom, user_zoom);
        const double ov_uhh = ortho_c_for_chart(chart) * (ov_eff_zoom / 100.0);
        const double ov_ppu = height_ / (2.0 * std::max(1e-9, ov_uhh));
        const double ov_extent = std::max(static_cast<double>(chart.bbox_maxx - chart.bbox_minx),
                                          static_cast<double>(chart.bbox_maxy - chart.bbox_miny));
        const double ov_size_px = ov_extent * ov_ppu;
        // 两件事都成立才铺概览底图：
        //   1) 视口里需要的砖数超过实例预算（否则逐砖就能画全，用不着底图）；
        //   2) 砖确实已经小于约 1.2px（再大时底图只会糊住真实砖块）。
        // 整谱已经缩到不足 0.9 屏时，即便砖数不多也铺（否则极缩出只剩一个小方块）。
        const bool chart_fits = ov_size_px <= 0.9 * static_cast<double>(std::max(width_, height_));
        double ov_need = 0.0;
        if (chart.tile_density > 0.0) {
            const double vis_w = static_cast<double>(width_) / ov_ppu;
            const double vis_h = static_cast<double>(height_) / ov_ppu;
            ov_need = vis_w * vis_h * chart.tile_density * 1.1;
        }
        // 手动拉远到超出"默认视角"时，概览层只是**亚像素时的底盘**：
        // 砖还看得见（≥1.2 px/格）时一律不铺 —— 概览图是按 bbox 烘焙的低分辨率位图，
        // 放大到 4 px/texel 以上就是一团带 bloom 的模糊色块（实测 Singularity 0.1× 整屏糊成橙色发光团）。
        // 远景逐砖/块级 LOD 现在都照画，不需要它来"顶缸"。
        const double ov_base_hh = ortho_c_for_chart(chart) * (compute_eff_zoom(cam.zoom, 1.0) / 100.0);
        const bool ov_clamped = ov_uhh > ov_base_hh * 1.001;
        const bool ov_over_budget = ov_need > static_cast<double>(inst_cap_ - 6144);
        const bool ov_subpixel = ov_ppu <= 1.2;   // 砖已经小于约 1.2 px
        // chart_fits：整谱本来就在一屏内，概览是"垫底装饰"，保持旧行为（零像素差基线依赖它）。
        // 手动拉远 / 砖超预算：只有到亚像素才铺概览，否则逐砖或块级 LOD 自己画得清楚。
        overview_wanted_ = (!chart.tiles.empty() &&
                            (chart_fits || (ov_subpixel && (ov_over_budget || ov_clamped))));
        ov_clamped_ = ov_clamped;
        ov_full_alpha_ = chart_fits || (ov_clamped && ov_ppu <= 0.35);
        {
            static int ov_last = -1;
            const int st = overview_wanted_ ? 1 : 0;
            if (st != ov_last) {
                std::fprintf(stderr, "[Overview] ppu=%.4f zoom=%.1f user_zoom=%.3f background=%d\n",
                             ov_ppu, cam.zoom, user_zoom, st);
                ov_last = st;
            }
        }
        if (overview_wanted_ && !overview_ready_ && !overview_tried_) ensure_overview(chart);
    }
c.overview_on = overview_ready_ && overview_wanted_;
    if (EngineConfig::get().raw("HYPERORBIT_DBG")) std::fprintf(stderr, "[Dbg] ov block done on=%d\n", overview_on ? 1 : 0);

c.t_seg_tiles = 0.0;
c.t_seg_bodies = 0.0;
c.t_seg_hud = 0.0;
c.t_reset = 0.0;
c.t_prevfx = 0.0;
    for (ID3D12Resource* r : upload_trash_[frame_idx]) {
        if (r) r->Release();
    }
    upload_trash_[frame_idx].clear();

    allocators_[frame_idx]->Reset();
    cmd_->Reset(allocators_[frame_idx], pso_);
    // 6.677：帧起点时间戳（任何绘制之前），后面按趟打点，差分成 scene/post/bloom/hud
    ts_begin_frame(frame_idx);
    // 拓扑也是持久状态：一帧两万多个精灵，逐个重设同一个 TRIANGLESTRIP 纯属浪费。
    // 只在真的换拓扑时下发（砖/精灵用 STRIP，两处圆头用 LIST），渲染结果逐位不变。
c.cur_topo = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED;
    auto set_topo = [&](D3D12_PRIMITIVE_TOPOLOGY t) { if (t != cur_topo) { cmd_->IASetPrimitiveTopology(t); cur_topo = t; } };
    // D3D12 的 PSO / 根签名是持久状态：同一段录制里重复设置同一 PSO 是纯 CPU 浪费。
    // EX4096 一帧两万多个精灵，这里只跳过“与当前状态相同”的重复设置（渲染结果逐像素不变）。
c.cur_pso = pso_;
c.cur_root = nullptr;
    auto set_pso = [&](ID3D12PipelineState* p) { if (p != cur_pso) { cmd_->SetPipelineState(p); cur_pso = p; } };
    auto set_root = [&](ID3D12RootSignature* r) { if (r != cur_root) { cmd_->SetGraphicsRootSignature(r); cur_root = r; } };
    t_reset = prof ? prof_now_ms() : 0.0;

    // 6.333：背景图必须在主 cmd 已经 Reset（处于 recording）之后、任何 draw 之前上传。
    // upload_rgba_texture 把 CopyTextureRegion + COPY_DEST→PIXEL_SHADER_RESOURCE 屏障都录进同一个
    // cmd_；如果放在 Reset 之前，那些 Copy 被随后的 Reset 直接丢掉，gt.res 变一张未初始化黑纹理，
    // 后面 if(gt.res) 早退，背景图整条零像素（BGNODRAW 前后 maxdiff=0 的根因）。
    if (tex_chart_ != &chart) reset_chart_textures(chart);
    if (vfx_.bg_img_id >= 0 && static_cast<size_t>(vfx_.bg_img_id) < deco_textures_.size()) {
        int bg_budget = 1;
        ensure_deco_texture(chart, vfx_.bg_img_id, frame_idx, bg_budget);
    }
    update_bg_video(chart, hud.time_sec, frame_idx);

c.barrier = D3D12_RESOURCE_BARRIER{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = backbuffers_[frame_idx];
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    cmd_->ResourceBarrier(1, &barrier);
c.t_bar = prof ? prof_now_ms() : 0.0;

c.rtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += static_cast<SIZE_T>(frame_idx) * rtv_inc_;

    // Build instances
    instances_.clear();
    popup_instances_.clear();
c.t_c1 = prof ? prof_now_ms() : 0.0;
    world_sprites_.clear();
    bg_text_draws_.clear();
    fg_text_draws_.clear();
    icon_draws_.clear();
    layer_sprites_.clear();
    inst_order_.clear();
    // 本帧砖实例流是否带 sortingOrder（顺序发射路径）。为 false 时飘层退回 world_sprites_。
    order_stream_ok_ = false;
    overlay_sprites_.clear();
    planet_fx_sprites_.clear();
    hold_verts_.clear();
    hold_draws_.clear();
    // 6.302：砖体发光（topGlow）延后到"所有砖都发射完之后"再入队。
    //   原版 topGlow.sortingOrder = 砖 + 10（scrFloor.cs:1775），砖与砖之间差 5（scrLevelMaker.cs:166
    //   `(100 + count - i) * 5`），所以发光盘压在**自己这块砖和后面那块砖之上**、
    //   而在行星/拖尾之下。以前我们是"垫在砖体之下"，砖面完全不变白，只有砖外一圈光晕。
    g_lit_glow_draws.clear();
    // 默认背景（TutorialBackground）在 Pass 1 开头按 BGStaticCam(layer11) -> BGMovingCam(layer10)
    // 顺序直接绘制（见 Pass 1），不再塞进 icon_draws_。
c.trail_begin = 0;
    // 砖块段：并行发射时砖块实例不进 instances_（省掉每帧 23MB 的串行拼接），
    // 只把各线程的段留在 par_buf_ 里，上传时按段直接拼进 GPU 上传缓冲。
    // tile_base = 砖块在实例流里的起点；tile_extra = 砖块实例总数（段数据占的槽位）。
c.tile_base = 0;
c.tile_extra = 0;
c.tile_parts_used = 0;
    // 砖块段在 GPU 上传缓冲里的物理布局（并行发射时每段一条，段间可能有空洞）
// 数组字段零初始化由 FrameCtx c{} 承担: tile_cnt
// 数组字段零初始化由 FrameCtx c{} 承担: tile_cum
// 数组字段零初始化由 FrameCtx c{} 承担: tile_phys
c.tile_phys_end = 0;
c.tile_direct = false;
    // 砖块段在缓冲里实际占的槽位（直写时按最坏情况预留，可能比画出来的多）。
    // 后面追加图标/拖尾/行星时的容量判断必须按这个"物理占用"算，否则会写穿预留区。
c.tile_span = 0;
    // 常驻缓存路径（砖实例在主显存里、每帧只传槽位表）用的段布局
// 数组字段零初始化由 FrameCtx c{} 承担: cache_slot_phys
// 数组字段零初始化由 FrameCtx c{} 承担: cache_slot_cnt
c.cache_slot_end = 0;
c.cache_total = 0;
    // 砖块实例段的结束槽位（trackTexture 的 run 用它划界；没有自定义贴图时用不到）
c.tex_tiles_end = 0;
c.tex_mode = false;
c.cache_parts = 0;
c.cache_used = false;
c.cache_runs.clear();
c.popup_runs.clear();
c.popup_sprite_total = 0;
c.popup_rot_rad = 0.0f;
c.popup_direct_ring = false;
// 无初值字段（原局部未初始化）: cache_pending
c.t_scan = 0.0;
c.t_sort = 0.0;
c.t_c2 = prof ? prof_now_ms() : 0.0;
c.t_clears = prof ? prof_now_ms() : 0.0;
    (void)t_c1; (void)t_c2; (void)t_clears;

c.eff_zoom = compute_eff_zoom(cam.zoom, user_zoom);
    // SRC: scrCamera.cs:421 `orthographicSize = size * userSizeMultiplier * zoomSize`，
    // 其中 size 基值 5（scrCamera.cs:102 tosize=5f），ffxCameraPlus.cs:281 `targetZoom = zoom/100`。
    // 即原版半高 = 5 × (zoom/100)；此前这里的 5/1.5 是用来迁就 720p 对比的凑数，已用环境变量做 A/B。
    // 原版世界单位 vs 我方世界单位（6.232 实证）：
    //   原版 floor 4351→4352 世界步长 **1.5000**（tilewin.csv + ADOBase.controller.tileSize=1.500），
    //   我方 chart.tiles 同步长 **1.0000**；把 4351-4395 逐砖对拍：步长比精确 1.5000、
    //   逐步夹角差 0.00°、最优统一尺度拟合 s=1.5000 —— 即「我方 1 单位 = 1 砖 = 原版 2/3 单位」。
    //   所以投影要按 1/1.5 折算，否则整场（砖尺寸+砖间距+相机位移量）一起小 1.5 倍。
    //   注：ov_uhh 里的 (5.0/1.5) 早就是这个折算，只是主管线当年漏了。
    // 2026-12-12 6.232：原版 ortho 基值 5（6.156 直读实证），但原版 1 砖 = 1.5 世界单位，
    //   我方 1 砖 = 1 单位，故除 1.5。口径搬进 camera.h 的 ortho_c_base()，相机取景（整谱俯视）
    //   必须用同一个值，否则 fit 算出来的 user_zoom 与投影对不上。
    const double kOrthoC = ortho_c_for_chart(chart);
c.units_half_h = kOrthoC * (eff_zoom / 100.0);
c.aspect = static_cast<double>(width_) / static_cast<double>(std::max(1, height_));
c.units_half_w = units_half_h * aspect;
c.px_per_unit = height_ / (2.0 * units_half_h);
c.cull_r = std::hypot(units_half_w, units_half_h) + 2.5;
    if (const char* e = EngineConfig::get().raw("HYPERORBIT_TILEDUMP")) {
        static bool done = false;
        if (!done) {
            done = true;
            int a = 4300, b = 4380;
            std::sscanf(e, "%d,%d", &a, &b);
            for (int i = a; i <= b && i < static_cast<int>(chart.tiles.size()); ++i) {
                const Tile& T = chart.tiles[static_cast<size_t>(i)];
                std::fprintf(stderr, "[TileDump] %d %.6f %.6f\n", i, T.x, T.y);
            }
        }
    }
    if (EngineConfig::get().raw("HYPERORBIT_PPUDBG")) {
        double d01 = (chart.tiles.size() > 1) ? std::hypot(chart.tiles[1].x - chart.tiles[0].x, chart.tiles[1].y - chart.tiles[0].y) : 0.0;
        std::fprintf(stderr, "[Ppu] zoom=%.2f user=%.3f eff=%.2f kOrthoC=%.3f uhh=%.4f uhw=%.4f ppu=%.3f h=%d w=%d tile0=(%.4f,%.4f) tile1=(%.4f,%.4f) d01=%.4f\n",
                     cam.zoom, user_zoom, eff_zoom, kOrthoC, units_half_h, units_half_w, px_per_unit, height_, width_,
                     chart.tiles.empty() ? 0.0 : chart.tiles[0].x, chart.tiles.empty() ? 0.0 : chart.tiles[0].y,
                     chart.tiles.size() < 2 ? 0.0 : chart.tiles[1].x, chart.tiles.size() < 2 ? 0.0 : chart.tiles[1].y, d01);
    }

    // 实例间接层：主管线改成索引绘制 + 槽位表寻址，先保证这两个资源就绪。
    ensure_quad_ib();
    if (!ident_slots_ || ident_slots_cap_ < inst_cap_) ensure_identity_slots(inst_cap_);
    // 远景砖海（ppu<4）：尝试把整谱砖实例搬进显存，之后每帧只传槽位表。
    // 显存不够会自动退回"每帧推一遍"的老路，画面上完全等价。
    if (px_per_unit < 4.0 && EngineConfig::get().raw("HYPERORBIT_TCACHE_OFF") == nullptr) {
        const size_t nt_all = chart.tiles.size();
        if (nt_all > 0 && static_cast<double>(nt_all) * sizeof(InstanceData) <= 7.0 * 1024.0 * 1024.0 * 1024.0) {
            ensure_tile_cache(nt_all);
        }
    }
    // 逐砖绘制范围 = 默认视角（zoom=100%）的窗口矩形，用和 units_half_* 完全同一套
    // 口径（kOrthoC + eff_zoom，eff_zoom 里已经含 userSizeMultiplier 的分母）。
    // 之前这里各写各的：先硬编码 5.0/1.5，又只乘 cam.zoom 忘了除 user_zoom，
    // 结果剔除框恒比可视区小一圈（0.8×0.833），屏幕最外一圈砖被整圈剔掉——
    // EX4096 里就是砖带两端笔直的竖切边、画面上下各缺一条。现在：拉近时按当前视口裁，
    // 拉远到超过默认视角才按默认视角裁。
    const double base_half_h = kOrthoC * (std::max(100.0, eff_zoom) / 100.0);
    const double base_half_w = base_half_h * aspect;
c.cull_hx = std::min(units_half_w, base_half_w) + 3.0;
c.cull_hy = std::min(units_half_h, base_half_h) + 3.0;

c.N = chart.tiles.size();
    // 原版 isCCW（= scnGame.cs L1116 `bool flag14 = false;` + L1143 Twirl 时 `flag14 = !flag14`，
    // L1272 `floor.isCCW = flag14`）：一个从头开始的奇偶位，每个 Twirl 事件翻一次。
    // 这里只存 Twirl 所在的下标（一个谱面也就几千个），查奇偶用二分：
    // EX4096 有 6709 万块砖，以前每帧都 assign(N)+扫一遍 N，光这一项就是 260~300 ms/帧。
    // 谱面换了才重建（按 数据指针 + 砖数 + 全谱包围盒 认谱，重开同一张谱不用重建）
    const uint64_t twirl_sig = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(chart.tiles.data())) * 1000003ull
                             ^ (static_cast<uint64_t>(N) * 31ull)
                             ^ static_cast<uint64_t>(static_cast<int64_t>(chart.bbox_minx * 4096.0f))
                             ^ (static_cast<uint64_t>(static_cast<int64_t>(chart.bbox_maxy * 4096.0f)) << 17)
                             ^ (static_cast<uint64_t>(chart.decorations.size()) << 40);
    if (twirl_sig_ != twirl_sig || twirl_n_ != N) {
        twirl_idx_.clear();
        hold_tile_idx_.clear();
        for (size_t i = 0; i < N; ++i) {
            if (chart.tiles[i].icon_flags & ICON_TWIRL) twirl_idx_.push_back(static_cast<uint32_t>(i));
            if (chart.tiles[i].hold_length >= 0 && !chart.tiles[i].is_midspin) hold_tile_idx_.push_back(static_cast<uint32_t>(i));
        }
        twirl_chart_ = &chart;
        twirl_n_ = N;
        twirl_sig_ = twirl_sig;
    }
c.start = 0;
c.end = 0;
    // 需要多少块砖才能铺满当前视口：视口面积 x 全谱砖密度。
    // 以前固定 16000 的索引窗口在密集谱面上只能铺半屏（截图里紫色方块在 x≈810 处被切断）。
    const double vis_area = 4.0 * units_half_w * units_half_h;
    const double need_f = vis_area * std::max(1.0, chart.tile_density) * 1.25;
    const size_t inst_budget = (inst_cap_ > 6144) ? (inst_cap_ - 6144) : inst_cap_;
    size_t window = static_cast<size_t>(std::min(need_f, static_cast<double>(inst_budget)));
    if (N > 0) {
        if (window < 2000) window = (std::min)(N, static_cast<size_t>(2000));
        window = (std::min)(window, N);
        const size_t behind = static_cast<size_t>(static_cast<double>(window) * 0.35);
        const size_t ahead  = window - behind;
        start = (ap.cur_tile > behind) ? (ap.cur_tile - behind) : 0;
        end = std::min(N, ap.cur_tile + ahead);
    }

    // 空间块索引是否可用（只跟谱面缓存有关）。可用时全谱都按块铺，
    // 不管有没有 MoveTrack/RecolorTrack 在跑：以前 VFX 一激活就退回“当前进度附近的线性窗口”，
    // 结果螺旋谱里那些空间上在视口内、索引上很远的圈整段消失（截图里缺一大块砖）。
c.BLK_SZ = size_t(1) << Chart::TILE_BLOCK_SHIFT;
c.BLK_SUB = size_t(1) << (Chart::TILE_BLOCK2_SHIFT - Chart::TILE_BLOCK_SHIFT);
c.nblk = (N + BLK_SZ - 1) / BLK_SZ;
    c.blocks_ok = N > 0 && chart.tile_blocks.size() == nblk &&   // 原声明跨行，初始化式原样续下
                           chart.tile_blocks2.size() == (nblk + BLK_SUB - 1) / BLK_SUB;

c.cam_x = cam.world_x + vfx_.shake_dx;
c.cam_y = cam.world_y + vfx_.shake_dy;
    t_prevfx = prof ? prof_now_ms() : 0.0;
    if (!builtin_sprites_loaded_) ensure_builtin_sprites(frame_idx);
    if (!hud_font_loaded_) ensure_hud_font(frame_idx);
    // 按块铺的时候视口里可能是谱面任意一段，VFX 事件就不能只收“进度窗口”里的，否则那些圈不会跟着动
    // 6.737：判定驱动的 SetConditionalEvents —— 先消化上一帧到这一帧之间的玩家命中：
    //   落在带 SetConditionalEvents 的砖上就换成那条（粘住），再按判定档位发对应槽的 tag
    //   （scrPlanet.cs:904-930）。自动播放走下面的 dispatch_cond_events（恒 Perfect）。
    if (!cond_hits_.empty()) {
        if (!chart.cond_events.empty()) {
            for (const auto& ph : cond_hits_) {
                if (const std::string* tagp = cond_slot_tag(chart, static_cast<int32_t>(ph.tile), ph.margin, vfx_)) {
                    trigger_tags(chart, *tagp, static_cast<int64_t>(ph.t_sec * 1e9), vfx_);
                }
            }
        }
        cond_hits_.clear();
    }
    // flow_state：0 None / 1 Start / 2 Countdown / 3 Checkpoint / 4 PlayerControl / 5 Fail / 6 Fail2 / 7 Won
    if (hud.flow_state >= 5 && prev_flow_state_ < 5 && prev_flow_state_ != 0) {
        if (const std::string* tagp = cond_loss_tag(chart, vfx_)) {
            trigger_tags(chart, *tagp, static_cast<int64_t>(hud.time_sec * 1e9), vfx_);
        }
    }
    if (hud.flow_state == 3 && prev_flow_state_ != 3) {
        if (const std::string* tagp = cond_checkpoint_tag(chart, vfx_)) {
            trigger_tags(chart, *tagp, static_cast<int64_t>(hud.time_sec * 1e9), vfx_);
        }
    }
    prev_flow_state_ = hud.flow_state;
    dispatch_cond_events(chart, static_cast<int64_t>(hud.time_sec * 1e9), vfx_, !hud.flow_play);
    // SetInputEvent：按原版语义派发——inputEventFfx[state][target] 存"当前生效"的那条，
    // 键按下/抬起时按 target 顺序 Any → Action1 → Action2 → Confirm → Up → Down → Left → Right
    // 处理（scrPlayer.cs:647-675）；哪个 target 真的命中由调用端的 mask 决定（systems/input/keymap.h），
    // 同帧同 target 只派发一次（原版 lastHitFrame）。每条事件里的 targetEventTag 可以是空格分隔的多个 tag。
    // 6.661：Down 只认第一个命中事件的 target（scrPlayer.cs:746 handleAll:false），Up 全放（:435 默认 true）。
    for (int st = 0; st < 2; ++st) {
        const std::uint8_t mask = pending_input_[st];
        const bool any = pending_input_any_[st];
        pending_input_[st] = 0;
        pending_input_any_[st] = false;
        if (!any || mask == 0 || chart.input_events.empty()) continue;
        const int64_t now_ns = static_cast<int64_t>(hud.time_sec * 1e9);
        std::string fired;
        for (int ti = 0; ti < ho::input::kTargetCount; ++ti) {
            if ((mask & ho::input::bit(ti)) == 0) continue;
            const InputEv* latest = nullptr;
            int64_t latest_t = INT64_MIN;
            for (const auto& ie : chart.input_events) {
                if (ie.t_ns > now_ns) break;
                if (ie.manual_only) continue;   // 6.742：被条件槽收编的闸门不参与时间轴挑选
                if (ie.state == st && ie.target == ti) { latest = &ie; latest_t = ie.t_ns; }
            }
            // 6.738：被 tag 重放装上的闸门，触发时刻晚于时间轴上的旧闸门时生效（后装覆盖先装）
            for (const auto& mi : vfx_.manual_inputs) {
                if (mi.src < 0) continue;
                const size_t ii = static_cast<size_t>(mi.src);
                if (ii >= chart.input_events.size()) continue;
                const InputEv& me = chart.input_events[ii];
                if (me.state != st || me.target != ti || mi.t0_ns <= latest_t) continue;
                latest = &me;
                latest_t = mi.t0_ns;
            }
            if (!latest) continue;
            if (!latest->tag.empty()) {
                size_t p = 0;
                while (p <= latest->tag.size()) {
                    size_t sp = latest->tag.find(' ', p);
                    if (sp == std::string::npos) sp = latest->tag.size();
                    if (sp > p) {
                        const std::string one = latest->tag.substr(p, sp - p);
                        // 同帧多 target 命中同一 tag 只触发一次：用 '\x1f' 包住做**整词**比对
                        //   （旧代码直接 find 子串，触发 "ab" 会把 "a" / "b" 一起挡掉）
                        const std::string key = std::string(1, '\x1f') + one;
                        if (fired.find(key) == std::string::npos) {
                            trigger_tag(chart, one, now_ns, vfx_);
                            fired += key;
                            fired += '\x1f';
                        }
                    }
                    if (sp == latest->tag.size()) break;
                    p = sp + 1;
                }
            }
            // SRC: scrPlayer.cs:746 `HitInputEvent(..., handleAll: false)` —— 按下只认**顺序上第一个**
            //   有对应事件的 target（Any → Action1 → … → Right），其余即使也按下也不派发；
            //   抬起走 :435 的默认 handleAll: true，全部放行。
            if (st == 0) break;
        }
    }
    double px_arr[3] = {ap.pivot_x, ap.pivot_x, ap.pivot_x};
    double py_arr[3] = {ap.pivot_y, ap.pivot_y, ap.pivot_y};
    px_arr[ap.p1_id % 3] = ap.p1_x;
    py_arr[ap.p1_id % 3] = ap.p1_y;
    if (ap.p3_visible) {
        px_arr[ap.p2_id % 3] = ap.p3_x;
        py_arr[ap.p2_id % 3] = ap.p3_y;
    }
    const double rx_p = px_arr[0];
    const double ry_p = py_arr[0];
    const double bx_p = px_arr[1];
    const double by_p = py_arr[1];
    const double gx_p = px_arr[2];
    const double gy_p = py_arr[2];
    vfx_.volume_tracker = hud.volume_tracker;
    const int64_t vfx_t_ns = static_cast<int64_t>(hud.time_sec * 1e9);
    eval_vfx(chart, vfx_t_ns,
             blocks_ok ? size_t(0) : start, blocks_ok ? N : end, cam_x, cam_y,
             units_half_w, units_half_h, vfx_, rx_p, ry_p, bx_p, by_p, &deco_img_dims_,
             cam.rot_deg, hud.wall_time_sec, gx_p, gy_p);
    if (chart.has_planet_hitboxes) {
        if (eval_planet_hitboxes(chart, vfx_t_ns, hud.eff_wall_sec(), !hud.flow_play,
                                 cam_x, cam_y, units_half_w, units_half_h,
                                 px_arr, py_arr, ap.active_mask, ap.p0_id, &deco_img_dims_, vfx_)) {
            kill_cause_ = 1;
        }
    }
    // 6.737：KillPlayer 只被 tag 触发（SetConditionalEvents / SetInputEvent），
    //   是否真的失败由 Flow 的门控决定 —— 这里只把"这一帧要死"传出去。
    if (vfx_.kill_player) {
        vfx_.kill_player = false;
        if (kill_cause_ == 0) kill_cause_ = 2;
    }
    c.post_cb_slot = 0;
    if (chart.has_bg_filters) {
        eval_bg_filters(chart, static_cast<int64_t>(hud.time_sec * 1e9), bg_vfx_);
        c.bg_filter_active = has_active_filters(bg_vfx_);
    } else {
        c.bg_filter_active = false;
    }
    eval_deco_filters(chart, static_cast<int64_t>(hud.time_sec * 1e9), vfx_, deco_filter_states_);
    // 调试隔离开关（只影响显式开启的环境变量，默认路径不变）：
    //   HYPERORBIT_NOHOM=1     关掉 HallOfMirrors 反馈
    //   HYPERORBIT_NOBLOOM=1   关掉 Bloom
    //   HYPERORBIT_NOFILTER=1  关掉所有滤镜 + ScreenTile
    // 用来逐层定位画面差异（与原版录屏对比时很有用）
    static const char* kDecoDbgFrame = EngineConfig::get().raw("HYPERORBIT_DECODBG");
    if (kDecoDbgFrame) {
        float maxsz = 0.0f, suma = 0.0f;
        for (const auto& p : vfx_.particles) { maxsz = std::max(maxsz, p.size); suma += p.a; }
        std::fprintf(stderr, "[Vfx] particles=%zu maxsize=%.2f suma=%.1f texts=%zu moves=%zu recolors=%zu segs=%zu\n",
                     vfx_.particles.size(), maxsz, suma, vfx_.text_items.size(),
                     vfx_.active_moves.size(), vfx_.active_recolors.size(), chart.color_segs.size());
        std::fprintf(stderr, "[Bg] t=%.3f color=%.3f,%.3f,%.3f,%.3f flash=%.3f,%.3f,%.3f,%.3f fgflash=%.3f,%.3f,%.3f,%.3f bloom=%.1f thr=%.2f tint=%.2f,%.2f,%.2f\n",
                     hud.time_sec,
                     vfx_.bg_color[0], vfx_.bg_color[1], vfx_.bg_color[2], vfx_.bg_color[3],
                     vfx_.bg_flash[0], vfx_.bg_flash[1], vfx_.bg_flash[2], vfx_.bg_flash[3],
                     vfx_.fg_flash[0], vfx_.fg_flash[1], vfx_.fg_flash[2], vfx_.fg_flash[3],
                     vfx_.bloom_intensity, vfx_.bloom_threshold,
                     vfx_.bloom_color[0], vfx_.bloom_color[1], vfx_.bloom_color[2]);
        std::fprintf(stderr, "[Post] gray=%.2f sepia=%.2f grain=%.2f fisheye=%.2f wave=%.2f blur=%.2f contrast=%.2f post=%.2f vhs=%.2f vign=%.2f wsh=%.2f wsv_on=%d wsv_size=%.2f aber=%.2f tile=%.3f,%.3f scroll=%.3f,%.3f px=%.2f hue=%.2f\n",
                     vfx_.filter_val[static_cast<size_t>(FilterType::Grayscale)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::Sepia)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::Grain)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::Fisheye)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::Waves)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::Blur)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::Contrast)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::Posterize)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::VHS)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::Vignette)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::WideScreenH)],
                     vfx_.ws_v_on ? 1 : 0, static_cast<double>(vfx_.ws_v_size),
                     vfx_.filter_val[static_cast<size_t>(FilterType::Aberration)],
                     vfx_.screen_tile_x, vfx_.screen_tile_y, vfx_.scroll_x, vfx_.scroll_y,
                     vfx_.filter_val[static_cast<size_t>(FilterType::Pixelate)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::HueRotate)]);
        std::fprintf(stderr, "[Arcade] on=%d d=%.3f t0=%.3f t=%.3f | brt=%d tw=%u th=%u int=%.2f thr=%.3f\n",
                     vfx_.arcade_on ? 1 : 0, static_cast<double>(vfx_.arcade_d),
                     static_cast<double>(vfx_.arcade_t0_ns) / 1e9,
                     static_cast<double>(vfx_.arcade_time),
                     (bloom_rt_ != nullptr && !EngineConfig::get().raw("HYPERORBIT_NOBLOOMRT")) ? 1 : 0,
                     bloom_tw_, bloom_th_,
                     static_cast<double>(vfx_.bloom_intensity), static_cast<double>(vfx_.bloom_threshold));
        std::fprintf(stderr, "[Glow] color_on=%d amt=%.0f thr=%.0f prec=%.0f int=%.0f | plain_on=%d amt=%.0f thr=%.0f int=%.0f\n",
                     vfx_.glow_color_on ? 1 : 0, vfx_.glow_color_amount, vfx_.glow_color_thr,
                     vfx_.glow_color_prec, vfx_.glow_color_int,
                     vfx_.glow_on ? 1 : 0, vfx_.glow_amount, vfx_.glow_thr, vfx_.glow_int);
        for (const auto& ti : vfx_.text_items) {
            std::fprintf(stderr, "[Txt] '%s' a=%.2f size=%.1f depth=%d pos=%.1f,%.1f\n",
                         ti.text.c_str(), ti.a, ti.size_px, ti.depth, ti.x, ti.y);
        }
    }
    if (EngineConfig::get().raw("HYPERORBIT_NOPART")) vfx_.particles.clear();
    if (EngineConfig::get().raw("HYPERORBIT_NOTEXT")) vfx_.text_items.clear();
    if (EngineConfig::get().raw("HYPERORBIT_NOIMG")) { vfx_.bg_decos.clear(); vfx_.fg_decos.clear(); }
    if (EngineConfig::get().raw("HYPERORBIT_NODECO")) {
        vfx_.bg_decos.clear();
        vfx_.fg_decos.clear();
        vfx_.text_items.clear();
        vfx_.particles.clear();
    }
    // 调试：HYPERORBIT_LAYERDBG=1 报告各层的条目数与最大尺寸（定位"整层白"来自谁）
    if (EngineConfig::get().raw("HYPERORBIT_LAYERDBG")) {
        float mxp = 0.f, sxp = 0.f;
        for (const auto& p : vfx_.particles) { mxp = std::max(mxp, p.size); sxp += p.a; }
        std::fprintf(stderr, "[Layer] deco=%zu/%zu text=%zu part=%zu maxPartSize=%.2f sumPartA=%.1f\n",
                     vfx_.bg_decos.size(), vfx_.fg_decos.size(), vfx_.text_items.size(),
                     vfx_.particles.size(), static_cast<double>(mxp), static_cast<double>(sxp));
        int n = 0;
        for (const auto& t : vfx_.text_items) {
            if (n++ >= 6) break;
            std::fprintf(stderr, "[LayerT] '%s' size=%.1f a=%.2f pos=%.1f,%.1f\n",
                         t.text.c_str(), static_cast<double>(t.size_px), static_cast<double>(t.a),
                         static_cast<double>(t.x), static_cast<double>(t.y));
        }
        n = 0;
        for (const auto& p : vfx_.particles) {
            if (n++ >= 6) break;
            const char* pn = (p.image_id >= 0 && static_cast<size_t>(p.image_id) < chart.image_names.size())
                                 ? chart.image_names[static_cast<size_t>(p.image_id)].c_str() : "?";
            std::fprintf(stderr, "[LayerP] '%s' size=%.2f a=%.2f pos=%.1f,%.1f rgb=%.2f,%.2f,%.2f\n",
                         pn, static_cast<double>(p.size), static_cast<double>(p.a),
                         static_cast<double>(p.x), static_cast<double>(p.y),
                         static_cast<double>(p.r), static_cast<double>(p.g), static_cast<double>(p.b));
        }
    }
    if (EngineConfig::get().raw("HYPERORBIT_NOHOM")) vfx_.hall_of_mirrors = false;
    if (EngineConfig::get().raw("HYPERORBIT_NOBLOOM")) vfx_.bloom_intensity = 0.0f;
    // 6.276：关闭 Fisheye 要回到中性 0.5（不是 0；0 是 t=-0.5 的枕形畸变，见 vfx.cpp init 注释）
    if (EngineConfig::get().raw("HYPERORBIT_NOFISH")) vfx_.filter_val[static_cast<size_t>(FilterType::Fisheye)] = 0.5f;
    if (EngineConfig::get().raw("HYPERORBIT_NOTILE")) {   // 只关 ScreenTile，其它滤镜保留（定位用）
        vfx_.screen_tile_x = 1.0f;
        vfx_.screen_tile_y = 1.0f;
    }
    if (EngineConfig::get().raw("HYPERORBIT_NOFILTER")) {
        for (size_t fi = 0; fi < static_cast<size_t>(FilterType::Count); ++fi) vfx_.filter_val[fi] = 0.0f;
        // 6.396：清 0 不等于关。Fisheye 的中性值是 0.5（0 ⇒ t=-0.5 枕形畸变，整幅会被折成同心弧），
        //   Waves 的关闭值是 -1（0 是有效波形量）。NOFILTER 的语义是「画面回到无滤镜」，
        //   必须落在这两个中性值上，否则取「干净源图」时会被畸变污染（本轮源图偏差的根因）。
        vfx_.filter_val[static_cast<size_t>(FilterType::Fisheye)] = 0.5f;
        vfx_.filter_val[static_cast<size_t>(FilterType::Waves)] = -1.0f;
        // 6.523：LightWater 的关闭值同样是 -1（组件默认 disabled，见 vfx.cpp init 注释）
        vfx_.filter_val[static_cast<size_t>(FilterType::LightWater)] = -1.0f;
        vfx_.mars_on = false;
        vfx_.mars_fade = 0.0f;
        vfx_.bcs_on = false;
        vfx_.bh_on = false;
        vfx_.om2_on = false;
        vfx_.om2_fade = 0.0f;
        // 6.395：legacy 开关型滤镜（没有 filter_val，只有 *_on 旗标），NOFILTER 必须显式关
        vfx_.funk_on = false;
        vfx_.e80_on = false;
        vfx_.screen_tile_x = 1.0f;
        vfx_.screen_tile_y = 1.0f;
        vfx_.scroll_x = 0.0f;
        vfx_.scroll_y = 0.0f;
        // 6.530：gen 批量通用滤镜（GenFirst..Count-1）走 vfx_.gen[g].on，不经过 filter_val，
        //   上面那圈清 0 管不到 ⇒ 以前 NOFILTER 取"干净底图"时 gen 滤镜仍然生效
        //   （t_inver 实测 on/off 逐像素完全相同，MAE=0，就是这条造成的假象）。
        for (size_t gi = 0; gi < VfxState::kGenFilterCap; ++gi) vfx_.gen[gi].on = false;
    }
c.t_vfx = prof ? prof_now_ms() : 0.0;
    if (EngineConfig::get().raw("HYPERORBIT_DBG")) std::fprintf(stderr, "[Dbg] math+vfx done\n");
    cam_x = cam.world_x + vfx_.shake_dx + vfx_.cam_dx;
    cam_y = cam.world_y + vfx_.shake_dy + vfx_.cam_dy;

    D3D12_CPU_DESCRIPTOR_HANDLE scene_rtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    scene_rtv.ptr += static_cast<SIZE_T>(FRAME_COUNT) * rtv_inc_;

    // 后处理链（全屏 PBR/滤镜/泛光/屏幕砖/镜像）只在真正需要时启用。
    // 否则直接渲染到后备缓冲，省掉一次全屏写 + 一次全屏读（1080p 约 2x2MP 带宽）。
    // 归档 §38：原版 scrCamera/Quad 自身无 0.70 压暗（6.307 实测为 UMM blocking UI 0.30 黑罩伪影），默认恢复 1.0f
    c.kDisplayDim = [] {   // 原声明跨行，初始化式原样续下
        const char* s = EngineConfig::get().raw("HYPERORBIT_DISPLAY_DIM");
        return (s && *s) ? std::strtof(s, nullptr) : 1.0f;
    }();
    // 6.534：判据统一走 `has_active_filters()`（bg 滤镜早就在用同一支），不再手抄一份开关表。
    //   原手抄表漏掉了**带专用 handler 的开关**（Dream2 / TV_VHS / DistortionDream / Flag /
    //   TV_Noise / Glitch2 …）：它们只写 `dd2_on`/`tvh_on` 之类的布尔位、不写 `filter_val`，
    //   于是「只有这类滤镜」的帧 need_post=0 ⇒ 整段后处理被跳过 ⇒ 滤镜参数全对但画面 0 差异
    //   （6.533 ⑨-1 的真因；当时的 0.0000 MAE 还叠了一个坏探针，见台账 6.534 ①）。
    //   `has_active_filters` 已覆盖：filter_val 非中性（含 Fisheye 0.5 / Waves·LightWater -1）、
    //   全部布尔开关、gen 槽、radial_blur/radial16_blur、Blur_Movie 半径 ⇒ 严格超集。
    c.need_post = (kDisplayDim < 0.999f) || c.bg_filter_active ||   // 原声明跨行，初始化式原样续下
                     vfx_.hall_of_mirrors ||
                     vfx_.bloom_intensity > 0.0001f ||
                     vfx_.screen_tile_x != 1.0f || vfx_.screen_tile_y != 1.0f ||
                     vfx_.scroll_x != 0.0f || vfx_.scroll_y != 0.0f ||
                     has_active_filters(vfx_);
    // 调试隔离开关：强制走「场景直画后备缓冲」的快路径（不跑任何全屏后处理）。
    //   用来对拍/排查 post 通道本身；也可验证 SetFrameRate 冻结帧的快照拷贝分支。
    if (cam.cam_disabled) {
        overview_wanted_ = false;
        c.overview_on = false;
        // SRC: scrCamera.cs:412-415 —— zoomSize == 0 只禁用主相机 camobj（前景与前景后处理），
        // BGcam 及其背景滤镜照常运行；有背景滤镜时保留 need_post 将 scene_rt_ 拷回后备缓冲。
        c.need_post = c.bg_filter_active;
    }
    if (EngineConfig::get().raw("HYPERORBIT_NOPOST")) need_post = false;
    (void)need_post;

c.main_rtv = need_post ? scene_rtv : rtv;
    if (EngineConfig::get().raw("HYPERORBIT_FDBG")) {
        std::fprintf(stderr, "[NP] t=%.3f need_post=%d main_scene=%d dim=%.3f bgf=%d hom=%d bcs=%d bh=%d om2=%d mars=%d bloom=%.4f rb=%.4f rb16=%.4f gt=%d gn=%d comp=%d sh=%d neon=%d led=%d lw=%d funk=%d e80=%d st=%.3f,%.3f sc=%.3f,%.3f\n",
                     hud.time_sec,
                     need_post ? 1 : 0, (c.main_rtv.ptr == scene_rtv.ptr) ? 1 : 0,
                     static_cast<double>(kDisplayDim), c.bg_filter_active ? 1 : 0,
                     vfx_.hall_of_mirrors ? 1 : 0, vfx_.bcs_on ? 1 : 0, vfx_.bh_on ? 1 : 0,
                     vfx_.om2_on ? 1 : 0, vfx_.mars_on ? 1 : 0,
                     static_cast<double>(vfx_.bloom_intensity),
                     static_cast<double>(vfx_.radial_blur), static_cast<double>(vfx_.radial16_blur),
                     vfx_.gtherma_on ? 1 : 0, vfx_.gneon_on ? 1 : 0, vfx_.comp_on ? 1 : 0,
                     vfx_.sharpen_on ? 1 : 0, vfx_.neon_on ? 1 : 0, vfx_.led_on ? 1 : 0,
                     vfx_.lw_on ? 1 : 0, vfx_.funk_on ? 1 : 0, vfx_.e80_on ? 1 : 0,
                     static_cast<double>(vfx_.screen_tile_x), static_cast<double>(vfx_.screen_tile_y),
                     static_cast<double>(vfx_.scroll_x), static_cast<double>(vfx_.scroll_y));
    }
    // 6.89（实验开关）：把背景装饰拆到自己一层，scene 只留前景。
    // 目的：VideoBloom 的亮部提取只吃前景（docs\原版对齐台账.md 6.88）。
    static const bool kBgSepNoClouds = EngineConfig::get().raw("HYPERORBIT_BGSEP") != nullptr;
    // 6.210：HOM 必须是「背景层自己的累积」，所以 HOM 开着时强制分层（不再要 BGSEP 环境变量）。
    // 依据：scrController.EnableHallOfMirrors 全文 = `Bgcamstatic.clearFlags = homEnabled ? Depth : Color`，
    // 即背景相机不清颜色、背景层逐帧累积；Background Flash 住在 layer 10（背景相机 mask 含 bit10，
    // 主相机 mask 652183 不含），所以黑罩是在背景层内按 (1-a) 擦除，不是擦整帧。
    // 见 docs\原版对齐台账.md 6.209。
    c.hom_accum = need_post && vfx_.hall_of_mirrors && (bg_rt_ != nullptr) &&   // 原声明跨行，初始化式原样续下
                           !EngineConfig::get().raw("HYPERORBIT_HOMNOBG") && !cam.cam_disabled;
c.bgsep = need_post && (kBgSepNoClouds || hom_accum) && (bg_rt_ != nullptr) && !cam.cam_disabled;
    if (EngineConfig::get().raw("HYPERORBIT_BGSEP_DBG")) {
        std::fprintf(stderr, "[BgSepIn] t=%.3f need_post=%d hom=%d hom_accum=%d bgsep=%d bg_rt=%d\n",
                     static_cast<double>(hud.time_sec), need_post ? 1 : 0,
                     vfx_.hall_of_mirrors ? 1 : 0, hom_accum ? 1 : 0, bgsep ? 1 : 0,
                     (bg_rt_ != nullptr) ? 1 : 0);
    }
c.bg_rtv = D3D12_CPU_DESCRIPTOR_HANDLE{};
    if (bgsep && bg_in_srv_) {
        D3D12_RESOURCE_BARRIER rb{};
        rb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        rb.Transition.pResource = bg_rt_;
        rb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        rb.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        rb.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        cmd_->ResourceBarrier(1, &rb);
        bg_in_srv_ = false;
    }
    // SetFrameRate 冻结帧（T18）：这一帧不跑 record_world，画面整帧沿用上一帧场景。
    //   ⇒ 绝不能清 main_rtv / bg_rt_：清了就只剩清屏色，冻结帧直接是黑屏（2026-12-20「限帧闪黑」根因）。
    const bool freeze_hold = hud.skip_scene_render && frozen_valid_;
    if (need_post && bg_rt_ != nullptr) {
        bg_rtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
        bg_rtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 3) * rtv_inc_;
        // 未启用分层时也要清成透明黑：post 里 `col = fg + bg*(1-fg.a)` 恒会采样 t4，
        // 留着未初始化的显存会把默认路径染坏（本轮实测：190 s 从 115 掉到 56）。
        const float clear_none[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        static const bool kBlueBg = EngineConfig::get().raw("HYPERORBIT_BGSEP_BLUE") != nullptr;
        const float clear_blue[4] = {0.0f, 0.0f, 1.0f, 1.0f};
        // 6.210：HOM 期间不清背景层颜色 —— 这就是原版「无限走廊」的物理来源（clearFlags=Depth）。
        if (freeze_hold) {
            // 冻结帧：背景层同样保留上一帧内容
        } else if (kBlueBg) {
            // 调试哨兵优先：蓝底能一眼看出背景层到底有没有进最终画面
            cmd_->ClearRenderTargetView(bg_rtv, clear_blue, 0, nullptr);
        } else if (hom_accum && bg_valid_) {
            // 累积中：保留上一帧背景内容
        } else {
            cmd_->ClearRenderTargetView(bg_rtv, bgsep ? vfx_.bg_color : clear_none, 0, nullptr);
        }
        bg_valid_ = true;
    }
    // 6.210：HOM 只让**背景层**累积。前景层（砖 + 白闪）每帧照常清屏 —— 原版主相机
    // 的 clearFlags 始终是 Color，累积只发生在 Bgcamstatic 那一层（见台账 6.209）。
    if (!freeze_hold && !(need_post && vfx_.hall_of_mirrors && feedback_valid_ && !hom_accum)) {
        if (bgsep) {
            const float clear_fg[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            cmd_->ClearRenderTargetView(main_rtv, clear_fg, 0, nullptr);
        } else {
            cmd_->ClearRenderTargetView(main_rtv, vfx_.bg_color, 0, nullptr);
        }
    }
    cmd_->OMSetRenderTargets(1, &main_rtv, FALSE, nullptr);

c.vp = D3D12_VIEWPORT{0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_), 0.0f, 1.0f};
c.scissor = D3D12_RECT{0, 0, width_, height_};
    cmd_->RSSetViewports(1, &vp);
    cmd_->RSSetScissorRects(1, &scissor);

    if (!vfx_.hall_of_mirrors) {
        feedback_valid_ = false;
    }

    // 6.333：背景图已在录制前预载（见本函数开头），这里不再重复 ensure。

    // 6.315：CustomBackground 图像层移到 record_world 的精灵管线绑定之后（见下方 default_bg 处），
    // 这里不再绘制 —— 此处根参数 2（实例 SRV）尚未绑定，直接 DrawInstanced 会踩设备。

    // 全谱概览层：整谱烘焙贴图按世界坐标铺满，盖住全谱（画在背景闪白之前）
    if (overview_on) {
        const double orot = (cam.rot_deg + (cam.cam_inverted ? 180.0 : 0.0)) * (PI / 180.0);
        SpriteConstants sc{};
        sc.cam_x = static_cast<float>(cam_x);
        sc.cam_y = static_cast<float>(cam_y);
        sc.cam_cos = static_cast<float>(std::cos(orot));
        sc.cam_sin = static_cast<float>(std::sin(orot));
        sc.scale_x = static_cast<float>(1.0 / std::max(1e-9, units_half_w));
        sc.scale_y = static_cast<float>(1.0 / std::max(1e-9, units_half_h));
        sc.sp_x = static_cast<float>(ov_cx_);
        sc.sp_y = static_cast<float>(ov_cy_);
        sc.half_w = static_cast<float>(ov_half_w_);
        sc.half_h = static_cast<float>(ov_half_h_);
        sc.sp_cos = 1.0f;
        sc.sp_sin = 0.0f;
        sc.tile_x = 1.0f;
        sc.tile_y = 1.0f;
        sc.rel_to = 0.0f;
        sc.premul = 0.0f;
        sc.r = 1.0f; sc.g = 1.0f; sc.b = 1.0f;
        sc.a = ov_full_alpha_ ? 1.0f : 0.55f;
        // 选档：0 档一个 texel 落在几个屏幕像素上，少于 1 就换更粗一档，避免缩远时摩尔纹
        ov_level_ = 0;
        {
            double texel_px = ov_l0_world_per_texel_ * px_per_unit;
            while (ov_level_ + 1u < OVERVIEW_LEVELS && texel_px < 1.0) {
                texel_px *= 2.0;
                ++ov_level_;
            }
            while (ov_level_ > 0u && overview_tex_[ov_level_] == nullptr) --ov_level_;
        }
        D3D12_GPU_DESCRIPTOR_HANDLE ovh = srv_heap_->GetGPUDescriptorHandleForHeapStart();
        ovh.ptr += static_cast<SIZE_T>(OVERVIEW_SRV_SLOT + ov_level_) * srv_inc_;
        const bool dbg = EngineConfig::get().raw("HYPERORBIT_DBG") != nullptr;
        if (dbg) {
            std::fprintf(stderr, "[Dbg] ov level=%u texel_px=%.2f\n", ov_level_,
                         ov_l0_world_per_texel_ * px_per_unit);
        }
        {
c.heaps[0] = srv_heap_;   // 原 heaps[] = { srv_heap_ }
            cmd_->SetDescriptorHeaps(1, heaps);
        }
        set_pso(sprite_pso_alpha_);
        set_root(sprite_root_sig_);
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
        cmd_->SetGraphicsRootDescriptorTable(1, ovh);
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        cmd_->DrawInstanced(4, 1, 0, 0);
        if (dbg) std::fprintf(stderr, "[Dbg] ov draw done\n");
    }

    auto emit_fullscreen_flash = [&](const float fc[4]) {
        if (fc[3] <= 0.002f || instances_.size() >= inst_cap_) return;
        InstanceData fl{};
        fl.x = width_ * 0.5f;
        fl.y = height_ * 0.5f;
        fl.half_w = width_ * 0.5f + 2.0f;
        fl.half_h = height_ * 0.5f + 2.0f;
        fl.shape_type = 4.0f;
        fl.corner_r = 0.0f;
        fl.r = fc[0]; fl.g = fc[1]; fl.b = fc[2]; fl.a = fc[3];
        fl.br = fc[0]; fl.bg = fc[1]; fl.bb = fc[2]; fl.ba = fc[3];
        instances_.push_back(fl);
    };

    // 6.179：背景黑罩是否搬到 post（默认留在场景里，见台账 6.179f 的 A/B）
    static const bool kHomFlashPost = EngineConfig::get().raw("HYPERORBIT_HOMFLASH_POST") != nullptr;
    // 6.179g：黑罩「拆分」——场景里只压 m 份（决定累积被擦掉多少），剩下的 (1-m) 在合成后补，
    //   两者相乘后最终观感与满份一致： (1-a*m)*(1-ap) = 1-a  ⇒  ap = 1-(1-a)/(1-a*m)。
    //   用来把 6.179f 的夹逼（25.6 全压 / 135.3 不压）调到原版的 39.3。
    float hom_flash_split = 1.0f;
    if (const char* e = EngineConfig::get().raw("HYPERORBIT_HOMFLASH_SPLIT")) hom_flash_split = static_cast<float>(std::atof(e));
    hom_flash_split = std::min(1.0f, std::max(0.0f, hom_flash_split));
    const bool homFlashSplit = vfx_.hall_of_mirrors && hom_flash_split < 0.999f;
    const bool homFlashPost = vfx_.hall_of_mirrors && !hom_accum && (kHomFlashPost || homFlashSplit);
c.hom_flash_pack = 0.0f;
    float bg_flash_emit[4] = {vfx_.bg_flash[0], vfx_.bg_flash[1], vfx_.bg_flash[2], vfx_.bg_flash[3]};
    if (homFlashPost) {
        // 只搬背景层（黑罩）：它会按 (1-a) 把累积画面擦掉。
        // 前景白闪**留在场景里**——原版 86.2 的那片亮场正是它被累积留下的种子。
        const float a_full = vfx_.bg_flash[3];
        const float a_scene = kHomFlashPost ? 0.0f : a_full * hom_flash_split;
        float a_post = 0.0f;
        if (kHomFlashPost) a_post = a_full;
        else if (a_scene < 0.999f) a_post = 1.0f - (1.0f - a_full) / std::max(1e-4f, 1.0f - a_scene);
        bg_flash_emit[3] = a_scene;
        if (a_post > 0.0005f) {
            float C[3];
            for (int c = 0; c < 3; ++c) C[c] = std::min(1.0f, std::max(0.0f, vfx_.bg_flash[c]));
            const unsigned a8 = static_cast<unsigned>(std::min(1.0f, a_post) * 255.0f + 0.5f) & 0xFFu;
            const unsigned r8 = static_cast<unsigned>(C[0] * 255.0f + 0.5f) & 0xFFu;
            const unsigned g8 = static_cast<unsigned>(C[1] * 255.0f + 0.5f) & 0xFFu;
            const unsigned b8 = static_cast<unsigned>(C[2] * 255.0f + 0.5f) & 0xFFu;
            const unsigned packed = a8 | (r8 << 8) | (g8 << 16) | (b8 << 24);
            float f;
            std::memcpy(&f, &packed, sizeof(f));
            hom_flash_pack = f;
        }
    }
    // 6.210 诊断：手工覆盖背景黑罩 alpha（默认不动），用来单独验证「黑罩在背景层内擦除」是否真起作用。
    if (const char* e = EngineConfig::get().raw("HYPERORBIT_BGVEIL")) {
        vfx_.bg_flash[3] = std::min(1.0f, std::max(0.0f, static_cast<float>(std::atof(e))));
    }
    [[maybe_unused]] const float kZeroFlash[4] = {0.0f, 0.0f, 0.0f, 0.0f};

    emit_fullscreen_flash(homFlashPost ? bg_flash_emit : vfx_.bg_flash);
    if (!homFlashPost && vfx_.extra_flash[3] > 0.002f) emit_fullscreen_flash(vfx_.extra_flash);
    if (ap.planets_dead && ap.explode_age >= 0.0f && ap.explode_age < 0.40f) {
        const float k = 1.0f - ap.explode_age / 0.40f;
        const float df[4] = {k, k, k, 0.30f * k};
        emit_fullscreen_flash(df);
    }
c.bg_flash_end = instances_.size();

    // 手动拉远（视口超出默认视角）时干脆不逐砖画了：外面本来就是概览层的活，
    // 整屏都交给概览层，省掉几十万次实例构建与几十万个 quad。
c.tiles_off = (ov_clamped_ && overview_on) || cam.cam_disabled;
    if (tiles_off) { dbg_tiles_ = 0; dbg_full_ = false; }
}

// build_tiles —— 旧 render.inl 671-2433
