// renderer_parts/render.inl — render() 主体，按 Pass 拆成 8 个成员函数（2026-12-15）
//
// 结构：FrameCtx 显式承载原 render() 里跨 Pass 的局部变量；每个函数开头用 auto& 别名绑定到
// FrameCtx 字段，函数体逐行与原 render() 一致（只把“声明行”改成写回 FrameCtx）。
// 目的：零行为差异（表达式、运算顺序、include 次序、宏均未改）。原文来自渲染器 11k 行时代。

// ---- 编译期常量：原 render() 内的 constexpr，提升到文件作用域（无副作用）----
static constexpr unsigned NT_MAX = 8;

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
    ID3D12DescriptorHeap* heaps[1];   // 旧 render.inl:4279
    // ---- 原 render() 内的函数级 static（每帧 clear() 一次，放进 FrameCtx 等价）----
    // 点亮光晕（topGlow）：带所属砖下标，绘制时按 sortingOrder = 砖 + 10 插进砖流
    std::vector<std::pair<size_t, BuiltinSpriteDraw>> g_lit_glow_draws;
    std::mutex g_lit_glow_mu;
    // ---- 被提升为 lambda 的持久状态（供各函数里复制的 set_topo/set_pso/set_root 共用）----
};

// build_frame —— 旧 render.inl 5-669
void D3D12Renderer::build_frame(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud) {
    auto& BLK_SUB = c.BLK_SUB;
    auto& BLK_SZ = c.BLK_SZ;
    auto& N = c.N;
    auto& aspect = c.aspect;
    auto& barrier = c.barrier;
    auto& bg_flash_end = c.bg_flash_end;
    auto& bg_rtv = c.bg_rtv;
    auto& bgsep = c.bgsep;
    auto& blocks_ok = c.blocks_ok;
    auto& cache_parts = c.cache_parts;
    auto& cache_slot_end = c.cache_slot_end;
    auto& cache_total = c.cache_total;
    auto& cache_used = c.cache_used;
    auto& cam_x = c.cam_x;
    auto& cam_y = c.cam_y;
    auto& cull_hx = c.cull_hx;
    auto& cull_hy = c.cull_hy;
    auto& cull_r = c.cull_r;
    auto& cur_pso = c.cur_pso;
    auto& cur_root = c.cur_root;
    auto& cur_topo = c.cur_topo;
    auto& eff_zoom = c.eff_zoom;
    auto& end = c.end;
    auto& fc = c.fc;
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
    auto& t_bar = c.t_bar;
    auto& t_begin = c.t_begin;
    auto& t_c1 = c.t_c1;
    auto& t_c2 = c.t_c2;
    auto& t_clears = c.t_clears;
    auto& t_fence = c.t_fence;
    auto& t_prevfx = c.t_prevfx;
    auto& t_reset = c.t_reset;
    auto& t_scan = c.t_scan;
    auto& t_seg_bodies = c.t_seg_bodies;
    auto& t_seg_hud = c.t_seg_hud;
    auto& t_seg_tiles = c.t_seg_tiles;
    auto& t_sort = c.t_sort;
    auto& t_vfx = c.t_vfx;
    auto& tex_mode = c.tex_mode;
    auto& tex_tiles_end = c.tex_tiles_end;
    auto& tile_base = c.tile_base;
    auto& tile_direct = c.tile_direct;
    auto& tile_extra = c.tile_extra;
    auto& tile_parts_used = c.tile_parts_used;
    auto& tile_phys_end = c.tile_phys_end;
    auto& tile_span = c.tile_span;
    auto& tiles_off = c.tiles_off;
    auto& trail_begin = c.trail_begin;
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

c.frame_idx = swapchain_->GetCurrentBackBufferIndex();
    if (fence_values_[frame_idx] != 0 && fence_->GetCompletedValue() < fence_values_[frame_idx]) {
        fence_->SetEventOnCompletion(fence_values_[frame_idx], fence_event_);
        WaitForSingleObject(fence_event_, INFINITE);
    }
c.t_fence = prof ? prof_now_ms() : 0.0;

    // 全谱概览层：只在缩得很远（砖不足约 1.2px）时作为"底图"出现，
    // 逐砖绘制仍然保留（按缩放下调预算），所以永远不会出现"砖块突然消失"。
    if (overview_chart_ != nullptr && overview_chart_ != &chart) release_overview();
    {
        const double ov_eff_zoom = compute_eff_zoom(cam.zoom, user_zoom);
        const double ov_uhh = ortho_c_base() * (ov_eff_zoom / 100.0);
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
        const double ov_base_hh = ortho_c_base() * (compute_eff_zoom(cam.zoom, 1.0) / 100.0);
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
    const double kOrthoC = ortho_c_base();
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
        for (size_t i = 0; i < N; ++i) {
            if (chart.tiles[i].icon_flags & ICON_TWIRL) twirl_idx_.push_back(static_cast<uint32_t>(i));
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
    // 按块铺的时候视口里可能是谱面任意一段，VFX 事件就不能只收“进度窗口”里的，否则那些圈不会跟着动
    dispatch_cond_events(chart, static_cast<int64_t>(hud.time_sec * 1e9), vfx_);
    // SetInputEvent：按原版语义派发——inputEventFfx[state][target] 存"当前生效"的那条，
    // 键按下/抬起时依次处理 Any → Action1 → Confirm（本播放器只有空格一个键），
    // 每条事件里的 targetEventTag 可以是空格分隔的多个 tag。
    for (int st = 0; st < 2; ++st) {
        if (pending_input_[st] <= 0) continue;
        pending_input_[st] = 0;
        if (chart.input_events.empty()) continue;
        const int64_t now_ns = static_cast<int64_t>(hud.time_sec * 1e9);
        static const int kTargets[3] = {0, 1, 3};   // Any, Action1, Confirm
        std::string fired;
        for (int ti = 0; ti < 3; ++ti) {
            const InputEv* latest = nullptr;
            for (const auto& ie : chart.input_events) {
                if (ie.t_ns > now_ns) break;
                if (ie.state == st && ie.target == kTargets[ti]) latest = &ie;
            }
            if (!latest || latest->tag.empty()) continue;
            size_t p = 0;
            while (p <= latest->tag.size()) {
                size_t sp = latest->tag.find(' ', p);
                if (sp == std::string::npos) sp = latest->tag.size();
                if (sp > p) {
                    const std::string one = latest->tag.substr(p, sp - p);
                    if (fired.find(one) == std::string::npos) {   // 同帧多 target 命中同一 tag 只触发一次
                        trigger_tag(chart, one, now_ns, vfx_);
                        fired += one;
                        fired += '\x1f';
                    }
                }
                if (sp == latest->tag.size()) break;
                p = sp + 1;
            }
        }
    }
    const double orb_rad = ap.orbit_deg * (PI / 180.0);
    const double orb_x = ap.pivot_x + static_cast<double>(vfx_.orbit_radius) * std::cos(orb_rad);
    const double orb_y = ap.pivot_y + static_cast<double>(vfx_.orbit_radius) * std::sin(orb_rad);
    const double rx_p = (ap.pivot_parity == 0) ? ap.pivot_x : orb_x;
    const double ry_p = (ap.pivot_parity == 0) ? ap.pivot_y : orb_y;
    const double bx_p = (ap.pivot_parity == 0) ? orb_x : ap.pivot_x;
    const double by_p = (ap.pivot_parity == 0) ? orb_y : ap.pivot_y;
    eval_vfx(chart, static_cast<int64_t>(hud.time_sec * 1e9),
             blocks_ok ? size_t(0) : start, blocks_ok ? N : end, cam_x, cam_y,
             units_half_w, units_half_h, vfx_, rx_p, ry_p, bx_p, by_p);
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
    if (EngineConfig::get().raw("HYPERORBIT_DECODBG")) {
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
    }
c.t_vfx = prof ? prof_now_ms() : 0.0;
    if (EngineConfig::get().raw("HYPERORBIT_DBG")) std::fprintf(stderr, "[Dbg] math+vfx done\n");
    cam_x = cam.world_x + vfx_.shake_dx + vfx_.cam_dx;
    cam_y = cam.world_y + vfx_.shake_dy + vfx_.cam_dy;

    D3D12_CPU_DESCRIPTOR_HANDLE scene_rtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    scene_rtv.ptr += static_cast<SIZE_T>(FRAME_COUNT) * rtv_inc_;

    // 后处理链（全屏 PBR/滤镜/泛光/屏幕砖/镜像）只在真正需要时启用。
    // 否则直接渲染到后备缓冲，省掉一次全屏写 + 一次全屏读（1080p 约 2x2MP 带宽）。
    // §38：原版 scrCamera/Quad 自身无 0.70 压暗（6.307 实测为 UMM blocking UI 0.30 黑罩伪影），默认恢复 1.0f
    c.kDisplayDim = [] {   // 原声明跨行，初始化式原样续下
        const char* s = EngineConfig::get().raw("HYPERORBIT_DISPLAY_DIM");
        return (s && *s) ? std::strtof(s, nullptr) : 1.0f;
    }();
    c.need_post = (kDisplayDim < 0.999f) || c.bg_filter_active ||   // 原声明跨行，初始化式原样续下
                     vfx_.hall_of_mirrors ||
                     vfx_.bcs_on ||
                     vfx_.bh_on ||
                     vfx_.om2_on ||
                     vfx_.mars_on ||
                     vfx_.bloom_intensity > 0.0001f ||
                     std::fabs(vfx_.radial_blur) > 0.0001f ||
                     std::fabs(vfx_.radial16_blur) > 0.0001f ||
                     vfx_.gtherma_on || vfx_.gneon_on ||
                     vfx_.comp_on || vfx_.sharpen_on ||
                     vfx_.neon_on ||
                     vfx_.led_on || vfx_.lw_on ||
                     vfx_.funk_on || vfx_.e80_on ||
                     vfx_.screen_tile_x != 1.0f || vfx_.screen_tile_y != 1.0f ||
                     vfx_.scroll_x != 0.0f || vfx_.scroll_y != 0.0f;
    if (!need_post) {
        for (size_t fi = 0; fi < static_cast<size_t>(FilterType::Count); ++fi) {
            // 6.276：Fisheye 的恒等值是 0.5（见 vfx.cpp init 注释），不能用 !=0 判"有滤镜"，
            //   否则无滤镜帧也会走 post 通道，像素结果可能因合成路径不同而与基线不再逐字节相同。
            // 6.351：Waves 的关闭值是 -1（W=0 仍会形变，见 init 注释）。
            // 6.523：LightWater 的关闭值也是 -1（组件默认 disabled，见 vfx.cpp init 注释）。
            float neutral = 0.0f;
            if (fi == static_cast<size_t>(FilterType::Fisheye)) neutral = 0.5f;
            else if (fi == static_cast<size_t>(FilterType::Waves)) neutral = -1.0f;
            else if (fi == static_cast<size_t>(FilterType::LightWater)) neutral = -1.0f;
            if (vfx_.filter_val[fi] != neutral) { need_post = true; break; }
        }
    }
    // 调试隔离开关：强制走「场景直画后备缓冲」的快路径（不跑任何全屏后处理）。
    //   用来对拍/排查 post 通道本身；也可验证 SetFrameRate 冻结帧的快照拷贝分支。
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
                           !EngineConfig::get().raw("HYPERORBIT_HOMNOBG");
c.bgsep = need_post && (kBgSepNoClouds || hom_accum) && (bg_rt_ != nullptr);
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
    const bool freeze_hold = hud.skip_scene_render && (need_post ? scene_rt_valid_ : frozen_valid_);
    if (bg_rt_ != nullptr) {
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
        const double orot = cam.rot_deg * (PI / 180.0);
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
    const float kZeroFlash[4] = {0.0f, 0.0f, 0.0f, 0.0f};

    emit_fullscreen_flash(homFlashPost ? bg_flash_emit : vfx_.bg_flash);
    if (!homFlashPost && vfx_.extra_flash[3] > 0.002f) emit_fullscreen_flash(vfx_.extra_flash);
c.bg_flash_end = instances_.size();

    // 手动拉远（视口超出默认视角）时干脆不逐砖画了：外面本来就是概览层的活，
    // 整屏都交给概览层，省掉几十万次实例构建与几十万个 quad。
c.tiles_off = ov_clamped_ && overview_on;
    if (tiles_off) { dbg_tiles_ = 0; dbg_full_ = false; }
}

// build_tiles —— 旧 render.inl 671-2433
void D3D12Renderer::build_tiles(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud) {
    auto& BLK_SUB = c.BLK_SUB;
    auto& BLK_SZ = c.BLK_SZ;
    auto& N = c.N;
    auto& aspect = c.aspect;
    auto& blocks_ok = c.blocks_ok;
    auto& budget_blocked = c.budget_blocked;
    auto& cache_parts = c.cache_parts;
    auto& cache_pending = c.cache_pending;
    auto& cache_slot_cnt = c.cache_slot_cnt;
    auto& cache_slot_end = c.cache_slot_end;
    auto& cache_slot_phys = c.cache_slot_phys;
    auto& cache_total = c.cache_total;
    auto& cache_used = c.cache_used;
    auto& cam_x = c.cam_x;
    auto& cam_y = c.cam_y;
    auto& cull_hx = c.cull_hx;
    auto& cull_hy = c.cull_hy;
    auto& dbg_est = c.dbg_est;
    auto& end = c.end;
    auto& frame_idx = c.frame_idx;
    auto& inst_before = c.inst_before;
    auto& n_tiles = c.n_tiles;
    auto& nblk = c.nblk;
    auto& overview_on = c.overview_on;
    auto& path_order_ok = c.path_order_ok;
    auto& prof = c.prof;
    auto& px_per_unit = c.px_per_unit;
    auto& rot_rad = c.rot_rad;
    auto& start = c.start;
    auto& t_scan = c.t_scan;
    auto& t_sort = c.t_sort;
    auto& tex_mode = c.tex_mode;
    auto& tile_base = c.tile_base;
    auto& tile_budget = c.tile_budget;
    auto& tile_cnt = c.tile_cnt;
    auto& tile_cum = c.tile_cum;
    auto& tile_direct = c.tile_direct;
    auto& tile_extra = c.tile_extra;
    auto& tile_parts_used = c.tile_parts_used;
    auto& tile_phys = c.tile_phys;
    auto& tile_phys_end = c.tile_phys_end;
    auto& tile_span = c.tile_span;
    auto& tiles_off = c.tiles_off;
    auto& g_lit_glow_draws = c.g_lit_glow_draws;
    auto& g_lit_glow_mu = c.g_lit_glow_mu;

c.tile_budget = inst_cap_ - 6144;
        // 不再按缩放压缩预算：缩得很远时砖只有零点几像素，一旦压到 4000 块，
        // 屏幕上看过去就"根本没有砖"了（用户反馈的核心问题）。宁可多烧几毫秒。
c.inst_before = instances_.size();
        tile_base = inst_before;
        const bool tile_vfx_active = !(vfx_.active_moves.empty() && vfx_.active_recolors.empty());
    if (EngineConfig::get().raw("HYPERORBIT_DECODBG") && frame_idx < 2) {
        std::fprintf(stderr, "[Rc] n=%zu\n", vfx_.active_recolors.size());
        int k = 0;
        for (const auto& rc : vfx_.active_recolors) {
            if (k++ > 12) break;
            std::fprintf(stderr, "[Rc] floor=%zu..%zu style=%d hascol=%d col=%08x t=%.2f\n",
                         rc.start_floor, rc.end_floor, static_cast<int>(rc.style),
                         static_cast<int>(rc.has_color), rc.color, rc.t);
        }
    }
        const bool icons_on = (px_per_unit >= 9.0);
        // 砖很小的时候（ppu<4，一块砖就一两个像素）不画投影：0.03 单位的偏移、12% 的放大
        // 在这个尺度上完全是亚像素，画了看不见，却让每块砖多占一个实例
        // —— 视口里几十万块砖时，正是这一层把实例预算吃光、导致屏幕剩下半张黑。
        const bool tile_lod_simple = (px_per_unit < 4.0);
        static const bool icon_on_top = EngineConfig::get().raw("HYPERORBIT_ICONTOP") != nullptr;
        // 砖块是否按谱面顺序发射（决定事件图标能不能有真正的“前后遮挡”关系）
c.path_order_ok = true;
        // 预算真的顶到、并且还有“看得见的砖”没放下时置位（只看被 cull 掉的砖不算数，
        // 否则正好铺满的情况会被误判成“超预算”，图标的谱面顺序遮挡就白白丢了）
c.budget_blocked = false;
        // 中旋砖的实例先攒在这里，等所有普通砖发完再追加：旧几何下中旋砖和相邻砖
        // 落在同一个格位上，如果按谱面顺序发就会被后面同位置的砖整块盖掉。
// 无初值字段（原局部未初始化）: mid_defer

        // Glow/Blink/Switch 的色波只取决于 seq = idx % pulseLen 和当前时间，与砖本身无关。
        // 每帧预先把 seq→k 算成一张小表（EX4096 pulseLen=50，就 50 次 cos），逐砖只做一次 lerp，
        // 省掉每块砖一次 cos + fmod（67 万砖/帧时这是实打实的开销）。
        const uint8_t ct_mode = chart.settings.track_color_type;
        const bool color_wave = (ct_mode == 2 || ct_mode == 3 || ct_mode == 4);
        double wave_anim = chart.settings.track_anim_dur;
        if (!(wave_anim > 1e-4)) wave_anim = 1.0;
        double wave_pl = chart.settings.track_pulse_len;
        if (!(wave_pl >= 1.0)) wave_pl = 1.0;
        std::vector<double> wave_k;
        bool wave_lut = false;
        size_t wave_n = 1;
        if (color_wave && wave_pl <= 4096.0 && wave_pl == std::floor(wave_pl)) {
            const size_t nseq = static_cast<size_t>(wave_pl);
            wave_n = nseq;
            wave_k.resize(nseq);
            for (size_t s = 0; s < nseq; ++s) {
                double off = 0.0;
                if (chart.settings.track_pulse_type == 1)      off = (1.0 - static_cast<double>(s) / wave_pl) * wave_anim;
                else if (chart.settings.track_pulse_type == 2) off = (static_cast<double>(s) / wave_pl) * wave_anim;
                const double num = hud.time_sec + off;
                if (ct_mode == 2)      wave_k[s] = (1.0 - std::cos(2.0 * PI * (num / wave_anim))) * 0.5;
                else if (ct_mode == 3) wave_k[s] = std::fmod(num, wave_anim) / wave_anim;
                else                   wave_k[s] = (std::fmod(num, wave_anim) < wave_anim * 0.5) ? 0.0 : 1.0;
            }
            wave_lut = true;
        }
        float wave_c2[4]{};
        unpack_rgba(chart.settings.sec_track_color, wave_c2);

        // 色波能不能用“颜色表”替砖块存色：必须满足
        //   ① pulseLength 是整数（seq = idx % P 是离散的，才能只算 P 个颜色）
        //   ② 全谱所有砖的 trackColor 一致（有 ColorTrack 事件时每块砖底色都不同）
        // 满足时，砖实例里只留几何+透明度，RGB 每帧由这张 P 条的表给出 —— 画面上逐字节等价，
        // 因为表里的值就是用原来那段 CPU 公式算出来的同一批 float。
        bool lut_color_ok = false;
        // 有 ChangeTrack 段时每块砖的颜色都可能不同，色波查找表那套前提不成立。
        const bool seg_mode_early = !chart.color_segs.empty();
        static const bool lut_off = EngineConfig::get().raw("HYPERORBIT_LUT_OFF") != nullptr;
        static const bool tc_nolut = EngineConfig::get().raw("HYPERORBIT_TC_NOLUT") != nullptr;   // 诊断：缓存保留、颜色用静态色
        // 诊断开关：缓存路径用“烘焙好的静态实例色”而不是查找表（几何/槽位不变）
        static const bool tc_bake = EngineConfig::get().raw("HYPERORBIT_TC_BAKE") != nullptr;
        if (color_wave && wave_lut && !lut_off && !tc_nolut) {
            const void* tbase = chart.tiles.data();
            if (tile_color_uniform_ptr_ != tbase || tile_color_uniform_chart_ != chart.tiles.size()) {
                bool uni = true;
                uint32_t first = chart.tiles.empty() ? 0u : chart.tiles[0].track_color;
                for (size_t i = 1; i < chart.tiles.size(); ++i) {
                    if (chart.tiles[i].track_color != first) { uni = false; break; }
                }
                tile_color_uniform_ = uni;
                tile_uniform_color_ = first;
                tile_color_uniform_ptr_ = tbase;
                tile_color_uniform_chart_ = chart.tiles.size();
            }
            lut_color_ok = !seg_mode_early && tile_color_uniform_ && wave_n > 0 && wave_n <= 4096;
            if (lut_color_ok) lut_color_ok = ensure_color_lut(wave_n);
        }
        lut_len_ = (lut_color_ok && !tc_bake) ? wave_n : 0;
        if (lut_color_ok) {
            // 每帧只算 P 个颜色（EX4096 = 50 个），公式与逐砖那段完全一致。
            float c1[4]{};
            unpack_rgba(tile_uniform_color_, c1);
            float* dst = col_lut_mapped_ + static_cast<size_t>(frame_idx) * col_lut_cap_ * 4;
            auto q = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
            for (size_t s = 0; s < wave_n; ++s) {
                const float k = static_cast<float>(wave_k[s]);
                const float lr = c1[0] + (wave_c2[0] - c1[0]) * k;
                const float lg = c1[1] + (wave_c2[1] - c1[1]) * k;
                const float lb = c1[2] + (wave_c2[2] - c1[2]) * k;
                dst[s * 4 + 0] = kByteToUnit.v[q(lr)];
                dst[s * 4 + 1] = kByteToUnit.v[q(lg)];
                dst[s * 4 + 2] = kByteToUnit.v[q(lb)];
                dst[s * 4 + 3] = 1.0f;
            }
        }

        // 砖块实例的输出目标：可以是普通向量（单线程/中旋延迟），
        // 也可以直接写进这一帧那块 GPU 映射内存（并行发射时，省掉事后 23MB 的整段拷贝）。
        struct OutBuf {
            std::vector<InstanceData>* v = nullptr;   // 向量模式
            InstanceData* p = nullptr;                // 直写模式：下一个写入位置
            InstanceData* e = nullptr;                // 直写模式：预留区末尾（防御越界）
            size_t n = 0;                             // 直写模式已写条数
            void push_back(const InstanceData& d) {
                if (v) { v->push_back(d); return; }
                // 直写目标是 64 字节对齐的显卡映射内存：逐字段赋值会变成 16 条 4B store，
                // 改成一次整块拷贝（编译器会出 2~4 条宽 store），少掉四分之三的 store 指令。
                if (p < e) { std::memcpy(p, &d, sizeof(InstanceData)); ++p; ++n; }
            }
            size_t size() const { return v ? v->size() : n; }
        };

        // 每次调用都读一遍函数内 static 会触发 guard 变量检查（几十万砖/帧就是上百万次），
        // 这些开关一帧只读一次就够了，提到发射函数外面。
        const bool hide_midspin = EngineConfig::get().raw("HYPERORBIT_MIDSPIN_OFF") != nullptr;
        // 预取距离（单位=块）：砖数组里逆序遍历，硬件预取器不吃这一套，全靠手动。
        const int pf_dist = [] {
            const char* e = EngineConfig::get().raw("HYPERORBIT_PF");
            return e ? std::atoi(e) : 8;
        }();
c.n_tiles = chart.tiles.size();
        // ChangeTrack 的 trackTexture：谱面里只要有一段换了砖面贴图，就走"逐砖记贴图 run"
        // 这条路（这类谱都很小）：退到单线程发射 + 每段一次 draw，绝不去动砖海那条
        // 并行直写 / 常驻缓存管线 —— 那边一个字节都不能变。
        tex_mode = !chart.track_textures.empty() && !EngineConfig::get().raw("HYPERORBIT_NOTEX");
        if (tex_mode) tex_runs_.clear();
        // 换谱后的第一帧就把紧凑剔除数组建好（0.5s，属于加载期）。
        // 放到"缩远那一刻"再建，会正好在玩到一半时卡一下。
        if (tc_compact_ptr_ != static_cast<const void*>(chart.tiles.data()) || tc_compact_n_ != n_tiles) {
            ensure_compact_tiles(chart);
        }

        // ---------- 原版砖块出现/消失动画（AnimateTrack）----------
        // 对应 ffxFloorAppearPlus / ffxFloorDisappearPlus：每块砖按"自己距事件多少拍"
        // 起算，出现动画在 entryTime - beatsAhead*事件拍长 开始跑一场 min(半拍, 0.5s)，
        // 消失动画在 nextfloor.entryTime + beatsBehind*事件拍长 开始。缓动也照抄：
        // 透明度补间走 DOTween 默认 Linear，缩放默认 OutQuad，位移/旋转显式 OutSine。
        const bool anim_on = !chart.anim_segs.empty() && track_anim_on_ &&
            EngineConfig::get().raw("HYPERORBIT_NOANIM") == nullptr;   // 调试/性能对照：关掉动画（环境变量优先）
        // 预剔除的放宽量：动画里会产生位移的只有 Assemble/Scatter(4~8 格)、Drop/Rise(8 格)、
        // Extend/Retract(位移=到相邻砖的距离，无上限)。只要谱面里有 Extend/Retract 就整体关掉预剔除；
        // 否则按 8 格放宽，再叠上 MoveTrack 的位移（和块级 blk_pad 同一套算法）。
        static const bool pc_forced_off = EngineConfig::get().raw("HYPERORBIT_NOPRECULL") != nullptr;
        // 发射成本分级探针：0=全量，1=跑到精确剔除就返回，2=跑到预剔除就返回。
        // 只用于定位 "取数 / 剔除 / 配色与填充" 三段的占比，不影响默认行为。
        static const int emit_probe = [] {
            if (const char* e = EngineConfig::get().raw("HYPERORBIT_EMITPROBE")) return std::atoi(e);
            return EngineConfig::get().raw("HYPERORBIT_EMITCULLONLY") ? 1 : 0;
        }();
        double pc_anim_pad = 0.0;
        bool pc_anim_ok = true;
        for (const auto& s : chart.anim_segs) {
            const uint8_t ta = s.type_appear, td = s.type_disp;
            if (ta == 3 || td == 3) { pc_anim_ok = false; break; }
            if (ta == 1 || ta == 2 || ta == 7 || ta == 8 || td == 1 || td == 2) pc_anim_pad = 8.0;
        }
        double pc_pad = pc_anim_pad;
        if (pc_anim_ok && tile_vfx_active) {
            for (const auto& mv : vfx_.active_moves) {
                pc_pad = std::max(pc_pad, std::hypot(static_cast<double>(mv.dx), static_cast<double>(mv.dy)));
            }
        }
        const bool pc_on = pc_anim_ok && !pc_forced_off;
        const double pc_hx = cull_hx + pc_pad;
        const double pc_hy = cull_hy + pc_pad;

        const int64_t anim_now_ns = static_cast<int64_t>(hud.time_sec * 1e9);
        // ---------- 原版砖块发光层（topGlow / bottomGlow）----------
        // scrFloor.InstantiateGlow：每块砖挂 topGlow（sortingOrder = 砖 +10，缩放 1.28）
        // 和 bottomGlow（砖 -12）两个 SpriteRenderer；踩中时 LightUp() → hasLit=true
        // 打开两层，颜色纯白，alpha = 0.8 * glowMultiplier（trackGlowIntensity/100），
        // 再被砖自身 alpha 夹一次（SetToRandomColor L1484-1520）。
        // 我们只在近景 LOD 画（远景 ppu<4 时视口里几十万块砖，多两层实例会直接翻倍，
        // 而远景本来就分不清发光），所以 far LOD 的像素和以前逐字节一致。
        static const bool glow_env_off = EngineConfig::get().raw("HYPERORBIT_NOGLOW") != nullptr;
        float glow_gain = static_cast<float>(chart.settings.track_glow_intensity / 100.0);
        if (!(glow_gain > 0.0f)) glow_gain = 0.0f;
        const bool glow_on = !glow_env_off && glow_gain > 0.0f &&
                             builtin_sprites_[BS_GLOW].res != nullptr;
        // 调参用：HYPERORBIT_GLOW_SIZE / HYPERORBIT_GLOW_ALPHA（一帧读一次）
        // SRC: scrFloor.cs L478 `topGlow.transform.ScaleXY(dontChangeMySprite ? 0.32f : 1.28f)`
        //      ⇒ 发光 sprite 是 1.28 砖宽，半边长 = 0.64 砖
        //      L1342 `topGlow.color = (1,1,1, opacity * glowMultiplier * 0.8f)` ⇒ alpha = 0.8*glowMult*opacity
        //      L654/L1226 topGlow 对**每一块砖**都是 active 的（不是只对踩过的砖）
        static const float glow_size_env = [] {
            const char* e = EngineConfig::get().raw("HYPERORBIT_GLOW_SIZE");
            // 6.261：默认值从 0.64 改成 1.6385（半边长，世界单位，砖间距=1）。
            //   证据：原版发光用的是 `light_white` 128×128、ppu=50 ⇒ 世界尺寸 128/50=2.56，
            //   再乘 scrFloor.cs L478 的 ScaleXY(1.28) ⇒ 3.277 ⇒ **半边长 1.6385**。
            //   我方旧值 0.64（=1.28 砖宽，拿 bottomglow_E2.png 按 ppu=150 折出来的）小了 2.56×,
            //   这正是 86.750 关 arcade 后 band 全黑（原版 41–84/255 灰场）的原因。
            return e ? static_cast<float>(std::atof(e)) : 1.0923f;
        }();
        static const float glow_alpha_env = [] {
            const char* e = EngineConfig::get().raw("HYPERORBIT_GLOW_ALPHA");
            return e ? static_cast<float>(std::atof(e)) : 1.0f;
        }();
        const int64_t glow_lit_max = static_cast<int64_t>(ap.cur_tile);
        auto anim_seg_of = [&](size_t idx) -> const AnimSeg* {
            if (chart.anim_segs.empty()) return nullptr;
            auto it = std::upper_bound(chart.anim_segs.begin(), chart.anim_segs.end(), idx,
                                       [](size_t v, const AnimSeg& s) {
                                           return v < static_cast<size_t>(s.first);
                                       });
            if (it == chart.anim_segs.begin()) return nullptr;
            --it;
            if (static_cast<int32_t>(idx) > it->last) return nullptr;
            return &*it;
        };
        auto ease_out_sine = [](double u) { return std::sin(u * (PI * 0.5)); };
        auto ease_out_quad = [](double u) { return 1.0 - (1.0 - u) * (1.0 - u); };
        // 原版 Assemble/Scatter 用 UnityEngine.Random 摇偏移，这里换成按砖下标的确定性哈希，
        // 保证同一块砖每帧摇出来的数一样（否则会抖成雪花）。
        auto anim_hash01 = [](uint32_t seed, uint32_t salt) {
            uint32_t h = (seed * 2654435761u) ^ (salt + 0x9E3779B9u);
            h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; h ^= h >> 16;
            return static_cast<double>(h) * (1.0 / 4294967296.0);
        };
        // 直接改 tx/ty/sc/a/drot；返回 false 表示这块砖这一帧不该画
        auto apply_tile_anim = [&](size_t idx, double& x, double& y, float& sc, float& a,
                                   double& drot) -> bool {
            const AnimSeg* s = anim_seg_of(idx);
            if (!s) return true;
            const Tile& t = chart.tiles[idx];
            // 发射是按砖号连续走的，同一段的连续砖几乎总是同段同 BPM。这三个量只依赖
            // (段, bpm)，每砖重算要多付一次 double 除法和几次 min/比较；缓存命中与未命中
            // 走的是同一套公式、只做精确相等校验，数值完全相同（像素不变）。
            static thread_local const AnimSeg* ca_seg = nullptr;
            static thread_local double ca_bpm = 0.0;
            static thread_local double ca_beat_i = 0.0, ca_beat_ev = 0.0, ca_dur_norm = 0.0;
            if (s != ca_seg || t.bpm != ca_bpm) {
                const double abs_bpm = std::abs(t.bpm);
                ca_seg = s;
                ca_bpm = t.bpm;
                ca_beat_i = (abs_bpm > 1e-6) ? (60e9 / abs_bpm)
                                             : static_cast<double>(s->beat_ev_ns);
                ca_beat_ev = (s->beat_ev_ns > 0) ? static_cast<double>(s->beat_ev_ns)
                                                 : (ca_beat_i > 0.0 ? ca_beat_i : 1.0);
                ca_dur_norm = std::min(0.5 * ca_beat_i, 5e8);
            }
            const double beat_i = ca_beat_i;
            const double beat_ev = ca_beat_ev;
            const double dur_norm = ca_dur_norm;
            const double now = static_cast<double>(anim_now_ns);

            if (s->type_appear != 0) {
                const bool heavy = (s->type_appear == 7 || s->type_appear == 8); // Drop / Rise
                const double lead = (heavy ? 2.0 : 1.0) * static_cast<double>(s->beats_ahead) * beat_ev;
                const double startA = std::max(static_cast<double>(t.t_ns) - lead, 0.0);
                const double durA = heavy ? static_cast<double>(s->beats_ahead) * beat_ev : dur_norm;
                double u = (durA > 0.0) ? (now - startA) / durA : 1.0;
                u = std::clamp(u, 0.0, 1.0);
                if (u < 1.0) {
                    switch (s->type_appear) {
                    case 6:   // Fade：TweenOpacity(1f, duration) → DOTween 默认 Linear
                        a *= static_cast<float>(u);
                        break;
                    case 4:   // Grow：DOScale(Vector3.one, duration) → 默认 OutQuad
                        sc *= static_cast<float>(ease_out_quad(u));
                        break;
                    case 5: { // Grow_Spin：缩放 OutQuad + 旋转 OutSine 到 0
                        const double e = ease_out_sine(u);
                        sc *= static_cast<float>(ease_out_quad(u));
                        drot += -180.0 * (1.0 - e);
                        break;
                    }
                    case 3: { // Extend：起点=上一块位置、缩放 0，OutSine 长到本体
                        const double e = ease_out_sine(u);
                        const size_t p = (idx > 0) ? (idx - 1) : idx;
                        sc *= static_cast<float>(e);
                        x = chart.tiles[p].x + (t.x - chart.tiles[p].x) * e;
                        y = chart.tiles[p].y + (t.y - chart.tiles[p].y) * e;
                        break;
                    }
                    case 1:   // Assemble
                    case 2: { // Assemble_Far
                        const double e = ease_out_sine(u);
                        const double r = (s->type_appear == 1) ? 4.0 : 8.0;
                        const uint32_t k = static_cast<uint32_t>(idx);
                        x = t.x + (anim_hash01(k, 11u) * 2.0 - 1.0) * r * (1.0 - e);
                        y = t.y + (anim_hash01(k, 23u) * 2.0 - 1.0) * r * (1.0 - e);
                        drot += (anim_hash01(k, 37u) * 2.0 - 1.0) * 75.0 * (1.0 - e);
                        break;
                    }
                    case 7:   // Drop：从上方 8 格落下
                    case 8: { // Rise：从下方 8 格升起
                        const double dir = (s->type_appear == 7) ? 8.0 : -8.0;
                        sc *= static_cast<float>(ease_out_quad(std::min(u * 8.0, 1.0))); // duration/8
                        y = t.y + dir * (1.0 - u);                                       // DOMove Linear
                        break;
                    }
                    default: break;
                    }
                }
            }
            if (s->type_disp != 0) {
                const size_t nb = idx + 1;
                if (nb < chart.tiles.size()) {
                    const double startD = static_cast<double>(chart.tiles[nb].t_ns) +
                                          static_cast<double>(s->beats_behind) * beat_ev;
                    double u = (dur_norm > 0.0) ? (now - startD) / dur_norm : 1.0;
                    u = std::clamp(u, 0.0, 1.0);
                    if (u > 0.0) {
                        switch (s->type_disp) {
                        case 6:   // Fade
                            a *= static_cast<float>(1.0 - u);
                            break;
                        case 4:   // Shrink
                            sc *= static_cast<float>(1.0 - ease_out_quad(u));
                            break;
                        case 5: { // Shrink_Spin
                            sc *= static_cast<float>(1.0 - ease_out_quad(u));
                            drot += -180.0 * ease_out_sine(u);
                            break;
                        }
                        case 3: { // Retract：收进下一块
                            const double e = ease_out_sine(u);
                            sc *= static_cast<float>(1.0 - e);
                            x = t.x + (chart.tiles[nb].x - t.x) * e;
                            y = t.y + (chart.tiles[nb].y - t.y) * e;
                            break;
                        }
                        case 1:   // Scatter
                        case 2: { // Scatter_Far
                            const double e = ease_out_sine(u);
                            const double r = (s->type_disp == 1) ? 4.0 : 8.0;
                            const uint32_t k = static_cast<uint32_t>(idx);
                            x = t.x + (anim_hash01(k, 41u) * 2.0 - 1.0) * r * e;
                            y = t.y + (anim_hash01(k, 53u) * 2.0 - 1.0) * r * e;
                            drot += (anim_hash01(k, 67u) * 2.0 - 1.0) * 75.0 * e;
                            break;
                        }
                        default: break;
                        }
                    }
                }
            }
            return true;
        };

        // ---------- Fade 时间窗裁剪 ----------
        // 谱面把 trackAnimation/trackDisappearAnimation 设成 Fade 时，一块砖是否可见只取决于
        // "它的时间 vs 当前时间"，而且砖按时间升序存放 —— 可见集合是一条连续索引区间
        // （前半段已淡出、后半段还没淡入、中间才是真的看得见的那批）。
        // 实测 EX4096 一帧视口内 502,005 块候选砖只有 122,615 块 alpha>0，其余 379,390 块
        // 照样要走完取数+MoveTrack+动画三条路，占了发射用时的大头。
        // 这里先粗扫找边、再二分收边，判据直接用 apply_tile_anim 算出来的真实 alpha（不复制公式），
        // 最后 64 点抽样自检：区间外若还有可见砖，就整体放弃裁剪，行为回退到改动前。
        size_t vis_lo = 0, vis_hi = chart.tiles.size();
        static const bool vis_win_off = EngineConfig::get().raw("HYPERORBIT_NOVISWIN") != nullptr;
        bool vis_win_ok = false;
        if (!vis_win_off && anim_on && !chart.tiles.empty()) {
            bool only_fade = true;
            for (const auto& s2 : chart.anim_segs) {
                if (!((s2.type_appear == 0 || s2.type_appear == 6) &&
                      (s2.type_disp == 0 || s2.type_disp == 6))) { only_fade = false; break; }
            }
            if (only_fade) {
                auto tile_visible = [&](size_t i) -> bool {
                    double x = chart.tiles[i].x, y = chart.tiles[i].y, dr = 0.0;
                    float s3 = chart.tiles[i].scale, a3 = chart.tiles[i].opacity;
                    apply_tile_anim(i, x, y, s3, a3, dr);
                    return s3 > 0.001f && a3 > 0.001f;
                };
                const size_t n_t = chart.tiles.size();
                const size_t step = std::max<size_t>(1, n_t / 4096);
                size_t coarse_first = n_t, coarse_last = n_t;
                for (size_t i = 0; i < n_t; i += step) {
                    if (tile_visible(i)) { coarse_first = i; break; }
                }
                for (size_t i = (n_t > 1 ? ((n_t - 1) / step) * step : 0); ; i -= step) {
                    if (tile_visible(i)) { coarse_last = i; break; }
                    if (i == 0) break;
                }
                if (coarse_first < n_t) {
                    size_t lo = (coarse_first >= step) ? (coarse_first - step) : 0;
                    size_t hi_b = std::min(n_t - 1, coarse_first);
                    while (lo < hi_b) {                     // 首个可见
                        const size_t m = (lo + hi_b) / 2;
                        if (tile_visible(m)) hi_b = m; else lo = m + 1;
                    }
                    const size_t vis_first = lo;
                    size_t lo2 = coarse_last;
                    size_t hi2 = std::min(n_t - 1, coarse_last + step);
                    while (lo2 < hi2) {                     // 末个可见
                        const size_t m = (lo2 + hi2 + 1) / 2;
                        if (tile_visible(m)) lo2 = m; else hi2 = m - 1;
                    }
                    const size_t vis_last = lo2;
                    bool bad = vis_last < vis_first;
                    for (int k = 0; k < 64 && !bad; ++k) {  // 自检
                        const size_t i = std::min(n_t - 1, (n_t / 64 + 1) * static_cast<size_t>(k));
                        if (!tile_visible(i)) continue;
                        if (i < vis_first || i > vis_last) bad = true;
                    }
                    if (!bad) { vis_win_ok = true; vis_lo = vis_first; vis_hi = vis_last + 1; }
                }
                // 粗扫一块可见砖都没找到：可能是"整屏确实都淡出了"，也可能只是取样没扫到。
                // 这两种情况从判据上分不开，所以这里不裁 —— 宁可多画，不能整屏黑。
            }
        }

        // ---------- 原版 ChangeTrack：逐段换色 ----------
        // scnGame L608-624 把整组 trackColor* 状态换掉并一直延续下去（ffxChangeTrack.PrepFloor），
        // 每块砖用"自己那一段"的 color1/color2/type/pulse/pulseLength/animDuration 算颜色。
        // 公式和上面全局色波完全同源（scrFloor.ColorFloor / scrFloor.Update L1244-1256），
        // 只是参数从 settings 换成段里的值。没有 ChangeTrack 的谱 color_segs 是空的，
        // 这里全部走不进去，画面逐字节不变。
        const bool seg_mode = !chart.color_segs.empty();
        auto hsv_to_rgb = [](double h, double v, float out[3]) {
            const double hh = (h - std::floor(h)) * 6.0;
            const int i = static_cast<int>(hh) % 6;
            const double f = hh - std::floor(hh);
            switch (i) {
                case 0: out[0] = static_cast<float>(v); out[1] = static_cast<float>(v * f); out[2] = 0.0f; break;
                case 1: out[0] = static_cast<float>(v * (1.0 - f)); out[1] = static_cast<float>(v); out[2] = 0.0f; break;
                case 2: out[0] = 0.0f; out[1] = static_cast<float>(v); out[2] = static_cast<float>(v * f); break;
                case 3: out[0] = 0.0f; out[1] = static_cast<float>(v * (1.0 - f)); out[2] = static_cast<float>(v); break;
                case 4: out[0] = static_cast<float>(v * f); out[1] = 0.0f; out[2] = static_cast<float>(v); break;
                default: out[0] = static_cast<float>(v); out[1] = 0.0f; out[2] = static_cast<float>(v * (1.0 - f)); break;
            }
        };
        auto seg_color = [&](const ColorSeg& g, size_t idx, float out[4]) {
            float c1[4]{}, c2[4]{};
            unpack_rgba(g.color1, c1);
            unpack_rgba(g.color2, c2);
            const uint8_t ty = g.type;
            if (ty == 1) {          // Stripes：原版按 (seqID - startOfColorChange) 的奇偶选色
                const int64_t d = static_cast<int64_t>(idx) - static_cast<int64_t>(g.start_of_change);
                const float* src = ((d & 1) != 0) ? c2 : c1;
                out[0] = src[0]; out[1] = src[1]; out[2] = src[2]; out[3] = src[3];
                return;
            }
            if (ty == 5) {          // Rainbow：原版 SetColor(white) 后由 HSL 循环着色
                const double ad = (g.anim_dur > 1e-4f) ? g.anim_dur : 1.0;
                const double pl = (g.pulse_len >= 1.0f) ? g.pulse_len : 1.0;
                const double h = static_cast<double>(idx) / pl + hud.time_sec / ad;
                float rgb[3]{};
                hsv_to_rgb(h, 1.0, rgb);
                out[0] = rgb[0]; out[1] = rgb[1]; out[2] = rgb[2]; out[3] = c1[3];
                return;
            }
            if (ty == 2 || ty == 3 || ty == 4) {   // Glow / Blink / Switch
                const double ad = (g.anim_dur > 1e-4f) ? g.anim_dur : 1.0;
                const double pl = (g.pulse_len >= 1.0f) ? g.pulse_len : 1.0;
                const double seq = std::fmod(static_cast<double>(idx), pl);
                double off = 0.0;
                if (g.pulse == 1)      off = (1.0 - seq / pl) * ad;
                else if (g.pulse == 2) off = (seq / pl) * ad;
                const double num = hud.time_sec + off;
                double k;
                if (ty == 2)      k = (1.0 - std::cos(2.0 * PI * (num / ad))) * 0.5;
                else if (ty == 3) k = std::fmod(num, ad) / ad;
                else              k = (std::fmod(num, ad) < ad * 0.5) ? 0.0 : 1.0;
                auto q = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
                const float fk = static_cast<float>(k);
                out[0] = kByteToUnit.v[q(c1[0] + (c2[0] - c1[0]) * fk)];
                out[1] = kByteToUnit.v[q(c1[1] + (c2[1] - c1[1]) * fk)];
                out[2] = kByteToUnit.v[q(c1[2] + (c2[2] - c1[2]) * fk)];
                out[3] = c1[3];
                return;
            }
            out[0] = c1[0]; out[1] = c1[1]; out[2] = c1[2]; out[3] = c1[3];   // Solid / Volume
        };

        // force_gen：只用来"生成某砖的静态实例数据"（上传进常驻缓存），此时跳过
        // 视口剔除/预算/进度高亮——这三样都随相机或时间变，不该写进静态数据里。
        auto emit_tile_core = [&](OutBuf& out, size_t idx, bool force_gen = false, int64_t boost_idx = -1,
                                  bool lut_color = false) {
            // 6.306：这里原来有一道 `if (idx + 1 >= n_tiles) return;`，是 6.305 之前为了藏掉
            //   末尾那块**假的终点砖**（画出来会顶在中旋尖头后面）。6.305 已经把那块删了，
            //   现在 n_tiles-1 就是**真的最后一格角度砖**（= 原版终点门所在那格），
            //   还留着这道判断的话最后一格永远不发射 —— 用户看到的"连终点砖影子都没有"。
            //   几何只用到 t 自己的 x/y/angle_deg，不需要 idx+1，直接放行。
            if (n_tiles == 0) return;
            if (prof && !force_gen && !g_par_worker) g_prof.counters[0]++;
            if (pf_dist > 0 && idx >= static_cast<size_t>(pf_dist)) {
                __builtin_prefetch(&chart.tiles[idx - static_cast<size_t>(pf_dist)], 0, 1);
            }
            const Tile& t = chart.tiles[idx];
            // 中旋砖按原版 scrFloor.SetSpriteFromChar 处理：砖面直接换成 arrMidspin 那张图
            // （就是 midspinWhite.png 这个尖头砖形），不是先画普通砖再叠一层标记。
            // HYPERORBIT_MIDSPIN_OFF=1 可以不画。
            if (t.is_midspin && hide_midspin) return;
            // 预剔除：动画 / MoveTrack 会把砖挪位置，所以真正的剔除必须放在它们之后；
            // 但视口里 80% 的候选砖其实挪多远都进不来，没必要为它们先算一遍动画和配色。
            // 这里用原始坐标 + 一个"动画/MoveTrack 最大位移"放宽量先挡一道，
            // 放宽量算不准时（Extend 这类位移无上限的动画在场）就整体关掉预剔除。
            // TDBG 范围：HYPERORBIT_TDBG="lo,hi" 指定砖下标区间；旧的 "1" 保留为 15200..15270
            static int tdbg_lo = -2, tdbg_hi = -2;
            if (tdbg_lo == -2) {
                tdbg_lo = -1; tdbg_hi = -1;
                const char* e = EngineConfig::get().raw("HYPERORBIT_TDBG");
                if (e) {
                    int lo = 0, hi = 0;
                    if (std::sscanf(e, "%d,%d", &lo, &hi) == 2) { tdbg_lo = lo; tdbg_hi = hi; }
                    else { tdbg_lo = 15200; tdbg_hi = 15270; }
                }
            }
            if (tdbg_lo >= 0 && static_cast<int>(idx) >= tdbg_lo && static_cast<int>(idx) < tdbg_hi) {
                std::fprintf(stderr,
                             "[TileDbg] idx=%zu pos=(%.2f,%.2f) sc=%.4f op=%.4f cam=(%.2f,%.2f) cull=(%.1f,%.1f) pc_on=%d\n",
                             idx, t.x, t.y, static_cast<double>(t.scale), static_cast<double>(t.opacity),
                             cam_x, cam_y, cull_hx, cull_hy, pc_on ? 1 : 0);
            }
            // HYPERORBIT_DUMPTILE="lo,hi"：只读导出一段砖实际发射的实例（含投影/hold 副本），
            // 用来查"同 idx 重复发射 / rot=0 的异常副本 / 用了 border 色的矩形"。
            static int dt_lo = -2, dt_hi = -2;
            if (dt_lo == -2) {
                dt_lo = -1; dt_hi = -1;
                const char* e = EngineConfig::get().raw("HYPERORBIT_DUMPTILE");
                if (e) {
                    int lo = 0, hi = 0;
                    if (std::sscanf(e, "%d,%d", &lo, &hi) == 2) { dt_lo = lo; dt_hi = hi; }
                }
            }
            auto dump_inst = [&](const char* kind, const InstanceData& v) {
                if (dt_lo < 0 || static_cast<int>(idx) < dt_lo || static_cast<int>(idx) > dt_hi) return;
                std::fprintf(stderr,
                             "[DumpTile] %s idx=%zu x=%.3f y=%.3f rot=%.1f hw=%.4f hh=%.4f shp=%.0f "
                             "col=%.3f,%.3f,%.3f bd=%.3f,%.3f,%.3f a=%.2f\n",
                             kind, idx, static_cast<double>(v.x), static_cast<double>(v.y),
                             static_cast<double>(v.rot_rad) * (180.0 / PI),
                             static_cast<double>(v.half_w), static_cast<double>(v.half_h),
                             static_cast<double>(v.shape_type),
                             static_cast<double>(v.r), static_cast<double>(v.g), static_cast<double>(v.b),
                             static_cast<double>(v.br), static_cast<double>(v.bg), static_cast<double>(v.bb),
                             static_cast<double>(v.a));
            };
            if (!force_gen && pc_on && t.hold_tiles <= 0.5f &&
                (std::abs(t.x - cam_x) > pc_hx || std::abs(t.y - cam_y) > pc_hy)) return;
            if (emit_probe >= 2) return;   // 探针：只测"取数 + 预剔除"
            double tx = t.x, ty = t.y;
            float sc = t.scale;
            float a = t.opacity;
            uint32_t tile_col_u32 = t.track_color;
            uint8_t tile_style = t.track_style;
            const ColorSeg* cseg = (seg_mode && t.color_seg)
                ? &chart.color_segs[static_cast<size_t>(t.color_seg - 1)] : nullptr;
            if (cseg) tile_style = cseg->style;
            float tile_glow_gain = glow_gain;
            if (t.color_seg > 0 && static_cast<size_t>(t.color_seg) <= chart.color_segs.size()) {
                const float g = chart.color_segs[static_cast<size_t>(t.color_seg) - 1].glow / 100.0f;
                tile_glow_gain = (g > 0.0f) ? g : 0.0f;
            }
            bool vfx_recolored = false;
            if (tile_vfx_active) {
                if (cseg && static_cast<int32_t>(idx) >= vfx_.recolor_min_floor &&
                    static_cast<int32_t>(idx) <= vfx_.recolor_max_floor) {
                    float sc0[4];
                    seg_color(*cseg, idx, sc0);
                    auto q8 = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
                    tile_col_u32 = (q8(sc0[0]) << 24) | (q8(sc0[1]) << 16) | (q8(sc0[2]) << 8) | q8(sc0[3]);
                }
                apply_tile_vfx(vfx_, static_cast<int32_t>(idx), tx, ty, sc, a, tile_col_u32, tile_style, &tile_glow_gain, &vfx_recolored);
            }
            if (tdbg_lo >= 0 && static_cast<int>(idx) >= tdbg_lo && static_cast<int>(idx) < tdbg_hi)
                std::fprintf(stderr, "[TStyle] idx=%zu style=%d hold=%.0f mid=%d\n",
                             idx, static_cast<int>(tile_style), static_cast<double>(t.hold_tiles),
                             t.is_midspin ? 1 : 0);

            double anim_drot = 0.0;
            if (anim_on && !force_gen) apply_tile_anim(idx, tx, ty, sc, a, anim_drot);

            if (sc <= 0.001f || a <= 0.001f) return;
            // Hold 砖本体常常在视口外（它自己的锚点在起点），但它的长条会伸进画面，
            // 所以带 Hold 的砖不能按本体位置剔除，交给下面的分段剔除。
            const bool tile_culled = !force_gen &&
                (std::abs(tx - cam_x) > cull_hx || std::abs(ty - cam_y) > cull_hy);
            if (tile_culled && t.hold_tiles <= 0.5f) return;
            // 性能定位用：只走到这里就返回，用来把"候选砖的前半段开销（取数/预剔除/
            // MoveTrack/动画/精确剔除）"和"后半段开销（配色/角度/实例填充）"分开计时。
            if (emit_probe >= 1) return;
            // 预算检查放在 cull 之后：只有“本来该画出来”的砖被挡下才算真超预算
            if (!force_gen && out.size() >= tile_budget) { budget_blocked = true; return; }
            // 本砖第一个实例的槽位（贴图 run 记录用）
            const size_t slot0 = tex_mode ? out.size() : 0;

            // 原版 TrackColorType：Glow/Blink/Switch 不是“一块砖一个固定色”，而是
            // 每块砖按 seqID 带一个时间偏移、整条轨道形成一个流动的色波
            // （scrFloor.ColorFloor L1851-1862 算 specialTimeOffset，scrFloor.Update
            //  L1244-1256 用 cos 波在 color1/color2 之间插值）。
            // 挪到裁剪之后再算：视口外那几十万块砖不用算颜色。
            float tile_col[4];
            if (vfx_recolored) {
                unpack_rgba(tile_col_u32, tile_col);
            } else if (cseg) {
                // ChangeTrack 段：用自己的 color1/color2/type/pulse 算
                seg_color(*cseg, idx, tile_col);
            } else if (lut_color) {
                // 色波走 GPU 查表：RGB 每帧由 gColLut 提供（按 seq 索引），实例里只留透明度。
                // half_h 取负是给 VS 的标记位（砖的 half_h 恒为正，不会撞车）。
                tile_col[0] = 0.0f;
                tile_col[1] = 0.0f;
                tile_col[2] = 0.0f;
                tile_col[3] = a;
            } else if (color_wave) {
                double k = 0.0;
                if (wave_lut) {
                    // pulseLength 是整数时 seq = idx % pulseLength，用整数取模就够，
                    // 别每块砖花几十个周期在 double 的 fmod 上（35 万砖/帧时是几毫秒）
                    k = wave_k[idx % wave_n];
                } else {
                    const double seq = std::fmod(static_cast<double>(idx), wave_pl);
                    double off = 0.0;
                    if (chart.settings.track_pulse_type == 1)      off = (1.0 - seq / wave_pl) * wave_anim; // Forward
                    else if (chart.settings.track_pulse_type == 2) off = (seq / wave_pl) * wave_anim;       // Backward
                    const double num = hud.time_sec + off;
                    if (ct_mode == 2) {                       // Glow: 余弦往返
                        k = (1.0 - std::cos(2.0 * PI * (num / wave_anim))) * 0.5;
                    } else if (ct_mode == 3) {                // Blink: 线性
                        k = std::fmod(num, wave_anim) / wave_anim;
                    } else {                                  // Switch: 前半 color1 / 后半 color2
                        k = (std::fmod(num, wave_anim) < wave_anim * 0.5) ? 0.0 : 1.0;
                    }
                }
                float c1[4]{};
                unpack_rgba(t.track_color, c1);
                const float* c2 = wave_c2;
                float lr = c1[0] + (c2[0] - c1[0]) * static_cast<float>(k);
                float lg = c1[1] + (c2[1] - c1[1]) * static_cast<float>(k);
                float lb = c1[2] + (c2[2] - c1[2]) * static_cast<float>(k);
                auto q = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
                // 量化成 8 位后直接查表，不再 pack 成 uint32 再 unpack 回来（一进一出十几条指令）
                tile_col[0] = kByteToUnit.v[q(lr)];
                tile_col[1] = kByteToUnit.v[q(lg)];
                tile_col[2] = kByteToUnit.v[q(lb)];
                tile_col[3] = kByteToUnit.v[q(c1[3])];
            } else {
                unpack_rgba(tile_col_u32, tile_col);
            }

            auto exit_dir_c = [&](int k) -> double {
                if (k < 0) return 0.0;
                return static_cast<double>(chart.tiles[static_cast<size_t>(k)].angle_deg);
            };
            double out_deg = exit_dir_c(static_cast<int>(idx));
            double in_deg = out_deg + 180.0;
            if (idx > 0) in_deg = exit_dir_c(static_cast<int>(idx) - 1) + 180.0;
            if (t.is_midspin) {
                // 中旋砖的 angle_deg 已按 scrLevelMaker L519 存成反向出口角（指向前一块），
                // 绘制朝向（尖头）沿来路前进方向 = in_deg + 180。
                in_deg = static_cast<double>(t.angle_deg);
                out_deg = in_deg + 180.0;
            }

            // 16 个字段下面全都要写，别用 {} 先清零（每块砖白写 64 字节）
            InstanceData inst;
            inst.x = static_cast<float>(tx);
            inst.y = static_cast<float>(ty);
            inst.rot_rad = static_cast<float>((out_deg + anim_drot) * (PI / 180.0));
            inst.in_rot_rad = static_cast<float>(in_deg * (PI / 180.0));
            // TileDimensions：砖的长/宽倍率（原版 lengthMult / widthMult，区间延续到下一个事件）
            float dim_len = 1.0f, dim_wid = 1.0f;
            if (!chart.dim_segs.empty()) {
                auto dit = std::upper_bound(chart.dim_segs.begin(), chart.dim_segs.end(),
                                            static_cast<int32_t>(idx),
                                            [](int32_t v, const DimSeg& d) { return v < d.first; });
                if (dit != chart.dim_segs.begin()) {
                    const DimSeg& d = *(dit - 1);
                    dim_len = d.len;
                    dim_wid = d.wid;
                }
            }
            const bool use_lut = lut_color && !vfx_recolored;
            inst.half_w = 0.95f * sc * dim_len;
            // lut_color 时 half_h 取负：给顶点着色器留一个"RGB 从色波表取"的标记位
            inst.half_h = use_lut ? (-0.95f * sc * dim_wid) : (0.95f * sc * dim_wid);
            int style_code = static_cast<int>(tile_style);
            // 6.507：Multitap 剩 2 下时 Neon 换边缘贴图（双亮线），占编码位 +64。
            //   SRC scrFloor.cs:1637 / :1932-1938 —— 条件是 `tapsNeeded - tapsSoFar == 2`。
            //   我方还没有输入模拟，tapsSoFar 恒 0（= 该砖一下未敲），所以条件退化为 taps == 2；
            //   敲到一半的状态等输入系统接上再补（真值里的 tapsSoFar 由 scrPlanet.cs:867 维护）。
            int mt2_bit = 0;
            if (style_code == 1 && !chart.taps.empty()) {
                auto tp = std::lower_bound(chart.taps.begin(), chart.taps.end(),
                                           static_cast<int32_t>(idx),
                                           [](const TapEv& e, int32_t v) { return e.floor < v; });
                if (tp != chart.taps.end() && tp->floor == static_cast<int32_t>(idx) && tp->taps == 2) {
                    mt2_bit = 64;
                }
            }
            // 6.284：未踩过的砖打 +32 标记（max(1000) 留给投影副本），
            //   着色器据此不加 topGlow 那层白罩。SRC: scrFloor.cs:647。
            // 6.291：`idx < cur_tile` 漏掉两种"已踩却不亮"的砖：
            //   ① 中旋砖（末尾 999）—— 收尾分支把 cur_tile 钉在 PLAY-1，自己永远 < 自己；
            //   ② 时间已经越过某砖 t_ns 但 cur_tile 还没推进（跳砖/收尾帧）。
            //   原版 hasLit 是 LightUp() 在"行星经过该砖"那一刻置位（scrFloor.cs:1201、
            //   scrPlanet.cs:1182），本质是**时间判据**，所以这里按 t_ns <= now 补上。
            // 6.293：开局那一下也要亮 —— SRC: scnGame.cs:1675 每次（重）开局对
            //   `floor.seqID <= seqID` 的砖一律 `topGlow.SetActive(true)`，即**行星当前站着的那块砖**
            //   在开打前就已经发光（不是等第一次命中）。这里的"站着"= cur_tile 的前一块。
            // 6.301：判据改成"行星**此刻站着**的那块砖就要亮"，不是"踩下一块时才亮"。
            //   实测（HYPERORBIT_LITDBG，0deg）：now=2.55 时 cur_tile=1、行星正压在砖 1 上，
            //   而旧判据 `idx < cur_tile` 只点亮 {0} ⇒ 用户看到的"点砖延迟一块砖"。
            //   SRC: scrFloor.LightUp() 由 scrPlanet.cs:1182 在**落砖那一瞬**调用，
            //   scnGame.cs:1675 开局又对 seqID ≤ 当前砖全部 topGlow.SetActive(true)，
            //   即"站着的那块砖＝已点亮"，不存在晚一块。
            // SRC: scnGame.cs:1669-1676 (seqID=0 时仅点亮起始砖 floor[0]) + scrPlanet.cs:1182 (落砖时刻调用 LightUp)
            const bool tile_has_lit = (idx == 0) || (t.t_ns <= anim_now_ns);
            static const bool litdbg = EngineConfig::get().raw("HYPERORBIT_LITDBG") != nullptr;
            if (litdbg && idx < 12) {
                std::fprintf(stderr, "[Lit] now=%.4f idx=%zu cur=%lld t_ns=%.4f lit=%d\n",
                             static_cast<double>(anim_now_ns) / 1e9, static_cast<size_t>(idx),
                             static_cast<long long>(ap.cur_tile), static_cast<double>(t.t_ns) / 1e9,
                             tile_has_lit ? 1 : 0);
            }
            inst.shape_type = -static_cast<float>(style_code + (tile_has_lit ? 0 : 32) + mt2_bit);
            inst.corner_r = sc;
            // 6.483: 逐砖 _UV2Offset（原版 scrFloor.cs:673-680 = UnityEngine.Random.value×4，每砖独立）。
            //   有 `<chart>.uvoff`（探针 uvoffdump 产物）就按 seqID 精确复现原版相位；没有就用位置哈希，
            //   保证相邻砖纹理/噪点相位不同（原版如此，旧实现全砖零相位 ⇒ 十块砖一个花纹）。
            if (chart.uv2off.size() >= (idx + 1u) * 2u) {
                inst.uo_x = chart.uv2off[idx * 2u];
                inst.uo_y = chart.uv2off[idx * 2u + 1u];
            } else {
                const double bx = static_cast<double>(tx), by = static_cast<double>(ty);
                double v1 = std::sin(bx * 12.9898 + by * 78.233) * 43758.5453;
                double v2 = std::sin(bx * 39.3468 + by * 11.135) * 24634.6345;
                inst.uo_x = static_cast<float>(v1 - std::floor(v1));
                inst.uo_y = static_cast<float>(v2 - std::floor(v2));
            }
            // 6.295：删掉"当前砖 ×1.25"的提亮。原版砖面颜色与 hasLit/是否当前砖无关
            //   （scrFloor.LightUp 只开 topGlow，不动 floorRenderer.color）；
            //   实测原版站着的砖面 145/122/80 反而**低于**未踩砖 156/131/86。
            //   boost_idx 只留给调试覆盖。
            float boost = (boost_idx >= 0 && static_cast<int64_t>(idx) == boost_idx) ? 1.25f : 1.0f;
            inst.r = std::min(1.0f, tile_col[0] * boost);
            inst.g = std::min(1.0f, tile_col[1] * boost);
            inst.b = std::min(1.0f, tile_col[2] * boost);
            {   // 砖面"提白"：原版砖面 = 大理石(亮) × trackColor 再被白光/环境提亮，
                // 实测原版 0deg 砖面 median(178,152,133) 明显比 trackColor 去饱和；
                // 这里按 lift 向白色线性靠拢复现该去饱和（仅砖面，不含发光层）。
                static const float tile_lift = [] {
                    const char* e = EngineConfig::get().raw("HYPERORBIT_TILELIFT");
                    return e ? static_cast<float>(std::atof(e)) : 0.0f;
                }();
                if (tile_lift > 0.0f) {
                    inst.r += (1.0f - inst.r) * tile_lift;
                    inst.g += (1.0f - inst.g) * tile_lift;
                    inst.b += (1.0f - inst.b) * tile_lift;
                }
            }
            inst.a = a;
            inst.br = tile_col[0] * 0.42f; inst.bg = tile_col[1] * 0.42f; inst.bb = tile_col[2] * 0.42f; inst.ba = a;
            static const bool cdbg = EngineConfig::get().raw("HYPERORBIT_CDBG") != nullptr;
            if (cdbg && idx < 40) {
                std::fprintf(stderr, "[Col] idx=%zu col=%.2f,%.2f,%.2f track_col=%08X style=%d seg=%d sc=%.2f\n",
                             static_cast<size_t>(idx), static_cast<double>(tile_col[0]),
                             static_cast<double>(tile_col[1]), static_cast<double>(tile_col[2]),
                             t.track_color, static_cast<int>(t.track_style),
                             static_cast<int>(t.color_seg), static_cast<double>(sc));
            }

            // 发光层：只在近景 LOD、踩过的砖上画。6.302：改为**压在砖体之上**（原版口径见下），
            // 延后到全部砖发射完再统一入队，见 g_lit_glow_draws。
            // SRC: scrFloor.cs:1775 `topGlow.sortingOrder = floorRenderer.sortingOrder + 10`
            //      （outline +1 / icon +2 / bottomGlow -12）；砖序差 5（scrLevelMaker.cs:166
            //      `num = (100 + count - i) * 5`）⇒ 发光盘盖住自己这块和下一块砖，但在行星之下。
            // SRC: scrFloor.cs:1484 OnlyTopWhite `topGlow.color = white.WithAlpha(0.8f*glowMultiplier)`
            //      —— 只动 topGlow，**不改砖体贴图/颜色**，所以砖面是被白光"洗白"，不是换色。
            const bool lit_glow = glow_on && tile_has_lit && !tile_lod_simple && !force_gen && a > 0.004f;
            // 6.278：原版不同 trackStyle 用的是**不同的 topGlow 精灵**（prefab_topGlow 的贴图随样式换），
            //   6.261 那条 1.6385 的口径来自 light_white(128²、ppu50、×1.28)，那是 Neon 系的大光晕；
            //   Standard 的 prefab 精灵小得多。0deg（Standard、glow=100）实测原版全帧通道均值
            //   9.91/8.86/10.56 ⇒ 半边 ≈1.0（扫 0.85/1.00/1.15/1.30 得 1.00 最贴），
            //   SUPERMIX 86.60（Neon、glow=15）原版 11.15/37.36/11.33 ⇒ 仍用 1.6385。
            // 6.281：0deg 三帧重扫（0.55/0.65/0.7/0.85/1.0），0.62 处通道均值最贴原版
            //   （t=1.824 9.2/8.5/10.3 vs 原版 9.9/8.9/10.6），mean|Δ| 8.4（1.0 时 10.65）。
            // 6.302：发光盘改成压在砖面之上以后，0.62 这套口径（当年按"砖外光晕"扫的）不适用了：
            //   实测 0deg 2.433 原版砖面被白光洗成 (177,158,142)（未踩砖 (156,131,86)，
            //   即 R+21 / G+27 / B+56，约等于 0.2 的白罩），且从砖心到砖缘几乎不变平。
            //   扫 0.62/1.0/1.4/1.8 × alpha 0.3~1.0：0.62 太尖（砖心 +29、砖缘 +9），
            //   1.4 太平太淡（+10）。取 1.0 + 强度 0.45：砖心 +20/+30/+50、砖缘 +13/+25/+50，
            //   和原版 (+21/+27/+56) 基本同高同平。
            // 6.493：Standard 档回到真值 —— 探针 dumpfloor 实测（temp\lf_base，base7.adofai）：
            //   `SR topGlow light_white 128x128 ppu=50 col=1,1,1,0.800 worldScale=1.280 bounds=3.277`
            //   ⇒ 半边 = 3.277/2/1.5 = 1.0923（sprite 空间 1 单位 = 164 px ⇒ 179 px 半边 = 358 px 盘），
            //     alpha = 0.8 × glowMult(1.0) × 砖 alpha。
            //   6.281/6.302 的 `min(1.00)` + `×0.56` 是当年发光盘还画在砖下面时的补偿，撤销。
            static const float glow_std_size = [] {
                const char* e = EngineConfig::get().raw("HYPERORBIT_GLOW_SIZE_STD");
                return e ? static_cast<float>(std::atof(e)) : 1.0923f;
            }();
            const bool std_style = (tile_style == 0);
            const float glow_half = (std_style ? std::min(glow_size_env, glow_std_size) : glow_size_env) * sc;
            const float glow_a = std::min(0.8f * tile_glow_gain * glow_alpha_env, 1.0f) * a;
            if (lit_glow) {
                // Standard 用小号的 light_white（实测半边 1.0），其它样式沿用方形柔光 + 1.6385（6.261 口径）
                const int gslot = std_style && builtin_sprites_[BS_GLOW_LW].res
                                      ? static_cast<int>(builtin_sprites_[BS_GLOW_LW].srv_slot)
                                      : static_cast<int>(builtin_sprites_[BS_GLOW].srv_slot);
                BuiltinSpriteDraw bg{gslot,
                                     static_cast<float>(tx), static_cast<float>(ty),
                                     glow_half, glow_half,
                                     static_cast<float>(out_deg * (PI / 180.0)),
                                     1.0f, 1.0f, 1.0f, glow_a, 0};
                // 6.302：不在这里入队（否则发光盘排在砖体之前=被砖盖住），统一延后。
                // 6.473：连所属砖下标一起带出去 —— 绘制时按 sortingOrder = 砖 + 10 插进砖流。
                {
                    std::lock_guard<std::mutex> lk(g_lit_glow_mu);
                    g_lit_glow_draws.emplace_back(idx, bg);
                }
            }

            // 投影：原版每块砖都先画一张 soft shadow 再画砖体，并沿砖法线往“下”偏一点
            // （原版截图里砖的底边和接缝明显更暗、顶边更亮）。成本是一块砖多一个实例，
            // 所以仍然受 tile_budget 约束。
            if (!tile_lod_simple && out.size() + 2 < tile_budget) {
                const double nrad = in_deg * (PI / 180.0);
                const float nrm_x = static_cast<float>(-std::sin(nrad));
                const float nrm_y = static_cast<float>(std::cos(nrad));
                InstanceData sh = inst;
                sh.shape_type = -static_cast<float>(1000 + style_code + (t.is_midspin ? 16 : 0));
                // SRC: FloorMesh.cs:43 shadowWidth = 0.11，且 CreateInsetFromPolygon 是**按多边形
                //   法线外扩一个绝对距离**，不是把整块放大 1.12 倍。旧写法 `1.12f*sc` 把半长半厚
                //   都换成了 1.12*sc 的**正方形**：一块长 1.9、厚 0.19 的砖背后垫了 2.24×2.24 的
                //   大方块，bloom 一上就是 84.0 s 那两条沿砖链的红色阶梯条带。
                //   正确：外扩量 = 0.11 * 砖厚 = 0.22 * 半厚，长、厚两个方向都加同一个绝对量。
                const float hw0 = std::abs(inst.half_w);
                const float hh0 = std::abs(inst.half_h);
                const float grow = 0.22f * hh0;
                sh.half_w = hw0 + grow;
                sh.half_h = (inst.half_h < 0.0f) ? -(hh0 + grow) : (hh0 + grow);
                sh.x -= nrm_x * 0.03f * sc;
                sh.y -= nrm_y * 0.03f * sc;
                out.push_back(sh); dump_inst("shadow", sh);
            }

            // 中旋砖：原版把整张砖贴图换成 arrMidspin（尖头砖），砖的质感、边框、轨道色都不变。
            // 我们是程序化砖，等价做法是让砖体本身走尖头形状分支（style 码高位置位），砖色纹理
            // 全部沿用，和邻砖同色。它和普通砖一样按自己的索引排队，不再延后绘制。
            static const bool mid_dbg = EngineConfig::get().raw("HYPERORBIT_MIDDBG") != nullptr;
            if (t.is_midspin) {
                // 6.285：中旋位是第 4 位（+16），"未踩"是第 5 位（+32），两位可以并存
                inst.shape_type = -static_cast<float>(style_code + 16 + (tile_has_lit ? 0 : 32));
                if (mid_dbg) {
                    std::fprintf(stderr, "[MidDbg] idx=%zu pos=(%.2f,%.2f) out=%.0f in=%.0f\n",
                                 idx, tx, ty, out_deg, in_deg);
                }
            }
            // 调试：HYPERORBIT_NOTILEDRAW=1 不画砖（定位"整层白/整层黑"是不是砖本身造成的）
            static const bool kNoTileDraw = EngineConfig::get().raw("HYPERORBIT_NOTILEDRAW") != nullptr;
            if (!kNoTileDraw) { out.push_back(inst); dump_inst("tile", inst); }

            // 事件图标：紧跟在自己这块砖之后入队 → 后画的砖块(更靠近当前进度)会真的压住
            // 前面的图标，和原版的遮挡关系一致；同一块砖上的图标永远在自己的砖面之上。
            // SetFloorIcon / Checkpoint：单砖自定义图标（原版 scrFloor.usedCustomFloorIcon，
            // 从事件砖起持续到下一个图标事件）
            uint8_t custom_icon = FI_NONE;
            float custom_ang = 0.0f;
            int custom_flip = 0, custom_gray = 0;
            if (!chart.floor_icons.empty()) {
                // 原版 SetFloorIcon 只作用于事件所在的那一块砖（scnGame: list2 是"本砖上的事件"）
                auto it = std::lower_bound(chart.floor_icons.begin(), chart.floor_icons.end(),
                                           static_cast<int32_t>(idx),
                                           [](const FloorIconEv& e, int32_t v) { return e.floor < v; });
                if (it != chart.floor_icons.end() && it->floor == static_cast<int32_t>(idx) && it->icon != FI_NONE) {
                    custom_icon = it->icon;
                    custom_ang = it->angle_deg;
                    custom_flip = it->flipped;
                    custom_gray = it->gray;
                }
            }
            if (icons_on && (custom_icon != FI_NONE || ((t.icon_flags != ICON_NONE || t.hold_length >= 0 || (t.hold_flags & 6) != 0) && t.hide_icon == 0)) &&
                out.size() + 6144 < inst_cap_) {
                // Swirl（Twirl 事件）图标：原版 scrFloor.UpdateIconSprite L993-1032
                //   num  = GetAngleMoved(entryangle, exitangle, !isCCW)   // mod((exit-entry)*(isCCW?-1:+1), 2π)
                //   直线砖（|num|≈0 且非中旋）时 num = 2π
                //   红/蓝 = num < π ? red : blue                            // L1000
                //   镜像 = SetIconFlipped(isCCW)                            // L1004
                //   角   = entryangle + (num/2)*(!isCCW ? 1 : -1)（mesh 路径取 -num4）// L1030-1031
                // 落到我们这套世界坐标上实测就是 s·num/2：EX4096 0~17s 的 wing 里
                // entry=0/exit=165 的块实测 82.5° 不镜像，entry=180/exit=15 的块实测
                // 277.5° 且镜像 —— 正好是 s·num/2 配上 isCCW 镜像。
                int swirl_flip = 0;
                int swirl_bs = BS_TWIRL;
                double swirl_rot_deg = 0.0;
                {
                    const uint8_t ccw = (std::upper_bound(twirl_idx_.begin(), twirl_idx_.end(),
                                                          static_cast<uint32_t>(idx)) -
                                         twirl_idx_.begin()) & 1u;
                    const double entry_deg = (idx > 0) ? exit_dir_c(static_cast<int>(idx) - 1) : out_deg;
                    const double delta = out_deg - entry_deg;
                    const double s = ccw ? -1.0 : 1.0;
                    double num = std::fmod(delta * s, 360.0);
                    if (num < 0.0) num += 360.0;
                    if (std::fabs(delta) < 1e-4 && !t.is_midspin) num = 360.0;
                    swirl_rot_deg = s * num * 0.5;
                    swirl_flip = ccw ? 1 : 0;
                    swirl_bs = (num < 180.0) ? BS_TWIRL : BS_SWIRL_BLUE;
                }

                auto pick_speed_sprite = [&](bool is_up, bool is_dbl, bool is_gray, double tile_bpm, double song_sec) -> int {
                    if (is_gray) {
                        if (is_up) return is_dbl ? BS_SPEED_UP_DBL_GRAY : BS_SPEED_UP_GRAY;
                        return is_dbl ? BS_SPEED_DOWN_DBL_GRAY : BS_SPEED_DOWN_GRAY;
                    }
                    const double beat_sec = 60.0 / std::max(1e-3, std::fabs(tile_bpm));
                    const double period = beat_sec * 2.0;
                    const bool f1 = (song_sec - period * std::floor(song_sec / period)) < beat_sec;
                    if (is_up) {
                        if (is_dbl) return f1 ? BS_SPEED_UP_DBL_1 : BS_SPEED_UP_DBL_0;
                        return f1 ? BS_SPEED_UP_1 : BS_SPEED_UP;
                    }
                    if (is_dbl) return f1 ? BS_SPEED_DOWN_DBL_1 : BS_SPEED_DOWN_DBL_0;
                    return f1 ? BS_SPEED_DOWN_1 : BS_SPEED_DOWN;
                };
                const bool passed = (ap.cur_tile >= idx);
                const bool spd_dbl = (t.icon_flags & ICON_SPEED_DOUBLE) != 0;

                struct IconEntry { float id; int bs; float r, g, b; float rot; int flip; };
                IconEntry ilist[4]{};
                int icnt = 0;
                if (custom_icon != FI_NONE) {
                    int cbs = BS_TWIRL;
                    float cr = 1.0f, cg = 1.0f, cb = 1.0f;
                    switch (custom_icon) {
                    case FI_CHECKPOINT:        cbs = BS_CHECKPOINT; cr = 0.55f; cg = 1.00f; cb = 0.90f; break;
                    case FI_TWIRL:             cbs = BS_TWIRL; break;
                    case FI_SWIRL:             cbs = BS_SWIRL_BLUE; break;
                    case FI_SPEED_UP:          cbs = pick_speed_sprite(true,  false, custom_gray != 0 || passed, t.bpm, hud.time_sec); break;
                    case FI_DOUBLE_SPEED_UP:   cbs = pick_speed_sprite(true,  true,  custom_gray != 0 || passed, t.bpm, hud.time_sec); break;
                    case FI_SPEED_DOWN:        cbs = pick_speed_sprite(false, false, custom_gray != 0 || passed, t.bpm, hud.time_sec); break;
                    case FI_DOUBLE_SPEED_DOWN: cbs = pick_speed_sprite(false, true,  custom_gray != 0 || passed, t.bpm, hud.time_sec); break;
                    case FI_TWO_PLANETS:       cbs = BS_TWO_PLANETS; cr = 0.65f; cg = 0.85f; cb = 1.00f; break;
                    case FI_THREE_PLANETS:     cbs = BS_THREE_PLANETS; cr = 0.35f; cg = 1.00f; cb = 0.55f; break;
                    case FI_CAMERA:            cbs = BS_CAMERA; cr = 1.00f; cg = 0.92f; cb = 0.45f; break;
                    case FI_PAUSE:             cbs = BS_PAUSE; cr = 1.00f; cg = 0.85f; cb = 0.25f; break;
                    case FI_HOLD:              cbs = BS_HOLD; break;
                    case FI_MULTITAP:          cbs = BS_MULTITAP; break;
                    case FI_PORTAL:            cbs = BS_PORTAL_CAP; cr = 0.96f; cg = 0.96f; cb = 0.96f; break;
                    default:                   cbs = BS_TWIRL; cr = 0.80f; cg = 0.80f; cb = 0.80f; break;
                    }
                    if (custom_gray && custom_icon != FI_SPEED_UP && custom_icon != FI_DOUBLE_SPEED_UP &&
                        custom_icon != FI_SPEED_DOWN && custom_icon != FI_DOUBLE_SPEED_DOWN) {
                        cr = cg = cb = 0.55f;
                    }
                    ilist[icnt++] = {0.5f, cbs, cr, cg, cb, custom_ang, custom_flip};
                } else {
                if ((t.icon_flags & ICON_SPEED_UP) && icnt < 4)      ilist[icnt++] = {2.0f, pick_speed_sprite(true,  spd_dbl, passed, t.bpm, hud.time_sec), 1.00f, 1.00f, 1.00f, 0.0f, 0};
                if ((t.icon_flags & ICON_SPEED_DOWN) && icnt < 4)    ilist[icnt++] = {3.0f, pick_speed_sprite(false, spd_dbl, passed, t.bpm, hud.time_sec), 1.00f, 1.00f, 1.00f, 0.0f, 0};
                if ((t.icon_flags & ICON_TWIRL) && icnt < 4)         ilist[icnt++] = {1.0f, swirl_bs, 1.00f, 1.00f, 1.00f, static_cast<float>(swirl_rot_deg), swirl_flip};
                if ((t.icon_flags & ICON_THREE_PLANETS) && icnt < 4) ilist[icnt++] = {4.0f, BS_THREE_PLANETS, 0.35f, 1.00f, 0.55f, 0.0f, 0};
                if ((t.icon_flags & ICON_TWO_PLANETS) && icnt < 4)   ilist[icnt++] = {5.0f, BS_TWO_PLANETS, 0.65f, 0.85f, 1.00f, 0.0f, 0};
                // MoveCamera is an editor-only tile icon in ADOFAI (hidden during gameplay)
                if ((t.icon_flags & ICON_PAUSE) && icnt < 4)         ilist[icnt++] = {7.0f, BS_PAUSE, 1.00f, 0.85f, 0.25f, 0.0f, 0};
                if (t.hold_length >= 0 && icnt < 2) {
                    ilist[icnt++] = {8.0f, (t.hold_length == 0 ? BS_HOLD_ARROW_SHORT : BS_HOLD_ARROW_LONG), 1.0f, 1.0f, 1.0f, 0.0f, 0};
                } else if (icnt == 0 && (t.hold_flags & 6) != 0) {
                    ilist[icnt++] = {9.0f, ((t.hold_flags & 2) ? BS_HOLD_RELEASE_SHORT : BS_HOLD_RELEASE_LONG), 1.0f, 1.0f, 1.0f, 0.0f, 0};
                }
                }
                if (icnt > 0) {
                    const float isc = std::max(0.1f, sc);
                    const double irad2 = t.angle_deg * (PI / 180.0);
                    const double iux = std::cos(irad2), iuy = std::sin(irad2);
                    static const bool icon_follow_tile = EngineConfig::get().raw("HYPERORBIT_ICONROT") == nullptr ||
                                                         std::atoi(EngineConfig::get().raw("HYPERORBIT_ICONROT")) != 0;
                    const float icon_rot = icon_follow_tile ? static_cast<float>(irad2)
                                                            : static_cast<float>(cam.rot_deg * (PI / 180.0));
                    // 原版 scrFloor.SetIconOutlineSprite 第一句就是 `if (!outline) sprite = null;`
                    // —— 描边层由实例上的 outline 开关决定。EX4096 的实机截图里图标内部像素
                    // 就是贴图原色（红 (182.9,29.8,39.0) vs 贴图 (189.2,27.4,34.9)，且图标区域
                    // 最暗的 2% 像素是 (138,45,49)，压根没有近黑像素），说明那次是真机 outline=off。
                    // 所以默认不画描边，只有 HYPERORBIT_ICONOUTLINE=1 时才叠 svrOutlineSwirl。
                    // 6.498：改为读关卡设置 miscSettings.floorIconOutlines（LevelData.cs:327 → scnGame.cs:319/645
                    //   `floor4.outline = tempOutline` → scrFloor.cs:1050 `outlineSprite.enabled = outline`）。
                    //   以前是 HYPERORBIT_ICONOUTLINE 环境变量，设置面板等于不生效。
                    //   现有谱面默认写 false（charts\1_midspin.adofai:75），与我方既有观感一致。
                    static const bool icon_outline_env = EngineConfig::get().raw("HYPERORBIT_ICONOUTLINE") != nullptr;
                    const bool icon_outline = icon_outline_env || t.icon_outline != 0;
                    // 同一块砖多个事件：并排且互不叠压，整体超宽就等比缩小
                    float R = 0.40f * isc;
                    float istep = 2.0f * R * 1.06f;
                    float multi_k = 1.0f;
                    if (icnt > 1) {
                        const float span = 1.60f * isc;
                        const float want = istep * static_cast<float>(icnt - 1) + 2.0f * R;
                        if (want > span) { multi_k = span / want; R *= multi_k; istep *= multi_k; }
                    }
                    auto icon_sprite_ppu = [](int bs) -> float {
                        switch (bs) {
                        case BS_TWIRL:
                        case BS_SWIRL_BLUE:
                        case BS_SWIRL_OUTLINE:            return 340.0f;
                        case BS_SPEED_UP:
                        case BS_SPEED_UP_OUTLINE:
                        case BS_SPEED_UP_1:
                        case BS_SPEED_UP_1_OUTLINE:
                        case BS_SPEED_UP_GRAY:
                        case BS_SPEED_UP_DBL_0:
                        case BS_SPEED_UP_DBL_0_OUTLINE:
                        case BS_SPEED_UP_DBL_1:
                        case BS_SPEED_UP_DBL_1_OUTLINE:
                        case BS_SPEED_UP_DBL_GRAY:
                        case BS_SPEED_DOWN:
                        case BS_SPEED_DOWN_OUTLINE:
                        case BS_SPEED_DOWN_1:
                        case BS_SPEED_DOWN_1_OUTLINE:
                        case BS_SPEED_DOWN_GRAY:
                        case BS_SPEED_DOWN_DBL_0:
                        case BS_SPEED_DOWN_DBL_0_OUTLINE:
                        case BS_SPEED_DOWN_DBL_1:
                        case BS_SPEED_DOWN_DBL_1_OUTLINE:
                        case BS_SPEED_DOWN_DBL_GRAY:  return 256.0f;
                        case BS_PORTAL_CAP:               return 290.0f;
                        case BS_HOLD_ARROW_SHORT:
                        case BS_HOLD_ARROW_LONG:
                        case BS_HOLD_RELEASE_SHORT:
                        case BS_HOLD_RELEASE_LONG:
                        case BS_HOLD_ARROW_SHORT_OUTLINE:
                        case BS_HOLD_ARROW_LONG_OUTLINE:
                        case BS_HOLD_RELEASE_OUTLINE:
                        case BS_TWO_PLANETS:
                        case BS_THREE_PLANETS:
                        case BS_TWO_PLANETS_OUTLINE:
                        case BS_THREE_PLANETS_OUTLINE:    return 170.0f;
                        case BS_CHECKPOINT:
                        case BS_CHECKPOINT_OUTLINE:       return 100.0f;
                        default:                          return 0.0f;
                        }
                    };
                    for (int k = 0; k < icnt && out.size() + 6144 < inst_cap_; ++k) {
                        const double off = (icnt == 1) ? 0.0 : ((k - 0.5 * (icnt - 1)) * istep);
                        const float ix = static_cast<float>(tx + iux * off);
                        const float iy = static_cast<float>(ty + iuy * off);
                        const GpuTexture& gt = builtin_sprites_[ilist[k].bs];
                        if (gt.res && (!path_order_ok || icon_draws_.size() < 4096)) {
c.aspect = (gt.orig_h > 0) ? (static_cast<float>(gt.orig_w) / static_cast<float>(gt.orig_h)) : 1.0f;
                            const float ppu = icon_sprite_ppu(ilist[k].bs);
                            float hw = 0.0f, hh = 0.0f;
                            if (ppu > 0.0f && gt.orig_w > 0 && gt.orig_h > 0) {
                                // SRC: scrFloor.cs:1069/1178 _IconScale = scale * (tex.width / ppu)
                                // 1 砖 = 1.5 Unity 世界单位 ⇒ 半宽 = tex_w * isc / (3 * ppu)
                                hw = static_cast<float>(gt.orig_w) * isc / (3.0f * ppu) * multi_k;
                                hh = static_cast<float>(gt.orig_h) * isc / (3.0f * ppu) * multi_k;
                            } else {
                                hh = 0.5f * R;
                                hw = hh * aspect;
                                if (hw > 0.5f * R) { const float s2 = (0.5f * R) / hw; hw *= s2; hh *= s2; }
                            }
                            // 原版 SetIconFlipped(isCCW)：镜像在图标自己的局部 X 轴上做（再整体旋转），
                            // 等价于把半宽取负 —— sprite 通道的 local.x 直接取反就是水平镜像。
                            const bool is_swirl = (ilist[k].bs == BS_TWIRL || ilist[k].bs == BS_SWIRL_BLUE);
                            const bool is_cp = (ilist[k].bs == BS_CHECKPOINT);
                            const bool is_hold_rel = (ilist[k].bs == BS_HOLD_RELEASE_SHORT || ilist[k].bs == BS_HOLD_RELEASE_LONG);
                            const float k_rot = is_swirl ? static_cast<float>(ilist[k].rot * (PI / 180.0)) : (is_hold_rel ? 0.0f : icon_rot);
                            const float k_hw = (is_swirl && ilist[k].flip) ? -hw : hw;
                            // 原版 FloorIcon.Checkpoint：sprIconCheckpoint(Diamond) + sprOutlineCheckpoint(=outline_diamond)
                            // 已经踩过（GCS.checkpointNum >= seqID）用 lit 版，否则用未点亮版
                            float cr2 = ilist[k].r, cg2 = ilist[k].g, cb2 = ilist[k].b;
                            if (is_cp) {
                                // 原版 sprIconCheckpoint 本身就是纯白菱形贴图；
                                // lit 版（sprIconCheckpointLit）本机素材库里不存在，同样按白色画
                                cr2 = 1.00f; cg2 = 1.00f; cb2 = 1.00f;
                            }
                            auto push_icon_sprite = [&](const BuiltinSpriteDraw& sdd) {
                                // HYPERORBIT_ICONTOP=1：退回“图标永远在最上层”，不做砖块遮挡
                                if (path_order_ok && !icon_on_top) icon_draws_.emplace_back(out.size(), sdd);
                                else world_sprites_.push_back(sdd);
                            };
                            if (is_cp) {
                                // 存档点：白色菱形 + 暗色菱形描边（按各自原图尺寸与 PPU 换算）
                                const GpuTexture& go = builtin_sprites_[BS_CHECKPOINT_OUTLINE];
                                if (go.res && go.orig_w > 0 && go.orig_h > 0) {
                                    const float ol_ppu = icon_sprite_ppu(BS_CHECKPOINT_OUTLINE);
                                    const float ohw = static_cast<float>(go.orig_w) * isc / (3.0f * ol_ppu) * multi_k;
                                    const float ohh = static_cast<float>(go.orig_h) * isc / (3.0f * ol_ppu) * multi_k;
                                    BuiltinSpriteDraw od{static_cast<int>(go.srv_slot), ix, iy,
                                                         ohw, ohh, k_rot,
                                                         0.10f, 0.09f, 0.09f, a, 0};
                                    push_icon_sprite(od);
                                }
                            }
                            if (icon_outline && !is_cp) {
                                int ol_id = -1;
                                switch (ilist[k].bs) {
                                case BS_TWIRL:
                                case BS_SWIRL_BLUE:         ol_id = BS_SWIRL_OUTLINE; break;
                                case BS_SPEED_UP:           ol_id = BS_SPEED_UP_OUTLINE; break;
                                case BS_SPEED_UP_1:         ol_id = BS_SPEED_UP_1_OUTLINE; break;
                                case BS_SPEED_UP_DBL_0:     ol_id = BS_SPEED_UP_DBL_0_OUTLINE; break;
                                case BS_SPEED_UP_DBL_1:     ol_id = BS_SPEED_UP_DBL_1_OUTLINE; break;
                                case BS_SPEED_DOWN:         ol_id = BS_SPEED_DOWN_OUTLINE; break;
                                case BS_SPEED_DOWN_1:       ol_id = BS_SPEED_DOWN_1_OUTLINE; break;
                                case BS_SPEED_DOWN_DBL_0:   ol_id = BS_SPEED_DOWN_DBL_0_OUTLINE; break;
                                case BS_SPEED_DOWN_DBL_1:   ol_id = BS_SPEED_DOWN_DBL_1_OUTLINE; break;
                                case BS_HOLD_ARROW_SHORT:   ol_id = BS_HOLD_ARROW_SHORT_OUTLINE; break;
                                case BS_HOLD_ARROW_LONG:    ol_id = BS_HOLD_ARROW_LONG_OUTLINE; break;
                                case BS_HOLD_RELEASE_SHORT:
                                case BS_HOLD_RELEASE_LONG:  ol_id = BS_HOLD_RELEASE_OUTLINE; break;
                                case BS_TWO_PLANETS:        ol_id = BS_TWO_PLANETS_OUTLINE; break;
                                case BS_THREE_PLANETS:      ol_id = BS_THREE_PLANETS_OUTLINE; break;
                                default: break;
                                }
                                if (ol_id >= 0) {
                                    const GpuTexture& go = builtin_sprites_[ol_id];
                                    const float ol_ppu = icon_sprite_ppu(ol_id);
                                    if (go.res && ol_ppu > 0.0f && go.orig_w > 0 && go.orig_h > 0) {
                                        float ohw = static_cast<float>(go.orig_w) * isc / (3.0f * ol_ppu) * multi_k;
                                        const float ohh = static_cast<float>(go.orig_h) * isc / (3.0f * ol_ppu) * multi_k;
                                        if (is_swirl && ilist[k].flip) ohw = -ohw;
                                        BuiltinSpriteDraw od{static_cast<int>(go.srv_slot), ix, iy,
                                                             ohw, ohh, k_rot,
                                                             a, a, a, a, 0};
                                        push_icon_sprite(od);
                                    }
                                }
                            }
                            BuiltinSpriteDraw sd{static_cast<int>(gt.srv_slot), ix, iy, k_hw, hh, k_rot, cr2, cg2, cb2, a, 0};
                            push_icon_sprite(sd);
                        } else {
                            InstanceData ic{};
                            ic.x = ix; ic.y = iy;
                            ic.rot_rad = (ilist[k].bs == BS_TWIRL || ilist[k].bs == BS_SWIRL_BLUE)
                                             ? static_cast<float>(ilist[k].rot * (PI / 180.0)) : icon_rot;
                            ic.half_w = R; ic.half_h = R;
                            ic.shape_type = 3.0f;
                            ic.corner_r = ilist[k].id;
                            ic.r = (ilist[k].id == 2.0f) ? 1.00f : (ilist[k].id == 3.0f ? 0.28f : ilist[k].r);
                            ic.g = (ilist[k].id == 2.0f) ? 0.52f : (ilist[k].id == 3.0f ? 0.82f : ilist[k].g);
                            ic.b = (ilist[k].id == 2.0f) ? 0.14f : (ilist[k].id == 3.0f ? 1.00f : ilist[k].b);
                            ic.a = a;
                            out.push_back(ic);
                        }
                    }
                }
            }

            // 贴图 run：这块砖写在 [slot0, out.size()) 这段槽位上（含投影/本体/图标），
            // 相邻同贴图的砖直接并进上一条，最后每段只需要一次 draw + 一次贴图绑定。
            if (tex_mode) {
                const size_t slot1 = out.size();
                if (slot1 > slot0) {
                    const int32_t tid = cseg ? cseg->tex_index
                                             : (tex_mode ? chart.settings.track_tex_index : 0);
                    const float ts = cseg ? cseg->tex_scale
                                          : (tex_mode ? chart.settings.track_tex_scale : 1.0f);
                    if (!tex_runs_.empty() && tex_runs_.back().e == slot0 &&
                        tex_runs_.back().tex == tid && tex_runs_.back().scale == ts) {
                        tex_runs_.back().e = static_cast<uint32_t>(slot1);
                    } else {
                        tex_runs_.push_back({static_cast<uint32_t>(slot0),
                                             static_cast<uint32_t>(slot1), tid, ts});
                    }
                }
            }
        };
        // 单线程路径：直接写进主实例数组
        //   顺手按 draw_order.h 记下每条实例的原版 sortingOrder（与 instances_ 下标对齐，
        //   前缀实例用"比谁都小"的占位），供绘制时把飘层 sprite 按 order 插进砖流。
        auto emit_tile = [&](size_t idx) {
            OutBuf ob;
            ob.v = &instances_;
            const size_t b0 = instances_.size();
            emit_tile_core(ob, idx);
            const int ord = draw_order::floor_order(static_cast<int>(idx), static_cast<int>(n_tiles));
            if (inst_order_.size() < b0) {
                inst_order_.resize(b0, draw_order::prefix_order());
            }
            inst_order_.insert(inst_order_.end(), instances_.size() - b0, ord);
        };

        // 常驻缓存路径的发射：实例数据早在显存里了，这里只决定"哪些砖、按什么顺序画"，
        // 每条输出 4 字节的槽位号（槽位号就是砖下标）。cull 条件必须和 emit_tile_core
        // 里字面一致，否则画出来的砖集合和旧路径会有差别。
        struct SlotBuf {
            uint32_t* p = nullptr;
            uint32_t* e = nullptr;
            size_t n = 0;
            void push_back(uint32_t v) { if (p < e) { *p++ = v; ++n; } }
            size_t size() const { return n; }
        };
        bool compact_ok = false;   // 紧凑剔除数组是否可用（进缓存路径时构建）
        auto emit_slot_core = [&](SlotBuf& out, size_t idx) {
            if (idx >= n_tiles) return;   // 6.306：同上，最后一格是真砖，必须发射
            if (compact_ok) {
                const uint8_t f = tc_flags_[idx];
                if ((f & 1u) && hide_midspin) return;
                if ((f & 2u) == 0) return;
                if (tc_cx_[idx] - cam_x > cull_hx || cam_x - tc_cx_[idx] > cull_hx) return;
                if (tc_cy_[idx] - cam_y > cull_hy || cam_y - tc_cy_[idx] > cull_hy) return;
            } else {
                if (pf_dist > 0 && idx >= static_cast<size_t>(pf_dist)) {
                    __builtin_prefetch(&chart.tiles[idx - static_cast<size_t>(pf_dist)], 0, 1);
                }
                const Tile& t = chart.tiles[idx];
                if (t.is_midspin && hide_midspin) return;
                if (t.scale <= 0.001f || t.opacity <= 0.001f) return;
                if (std::abs(t.x - cam_x) > cull_hx || std::abs(t.y - cam_y) > cull_hy) return;
            }
            if (out.size() >= tile_budget) { budget_blocked = true; return; }
            out.push_back(static_cast<uint32_t>(idx));
        };

        // 空间包围盒裁剪 + "从当前砖所在块向两侧扩展"的绘制顺序。
        // 顺序很关键：这种立体螺旋谱的谱尾会折回到视口里，如果从谱尾倒序画，
        // 实例预算会全花在远端那一段上，镜头正下方反而是空的（屏幕上半条带、下半空）。
        const size_t BS = BLK_SZ;
        const size_t SUB = BLK_SUB;
        const bool use_blocks = blocks_ok;
        // MoveTrack 会把砖平移出它原本所在的块，块级包围盒要按最大位移放宽，
        // 不然被移进视口的那一段会被块级剔除直接丢掉（逐砖剔除用的是移动后的位置，仍然准）
        double blk_pad = 0.0;
        if (tile_vfx_active) {
            for (const auto& mv : vfx_.active_moves) {
                blk_pad = std::max(blk_pad, std::hypot(static_cast<double>(mv.dx), static_cast<double>(mv.dy)));
            }
        }
        const double bmax_x = cam_x + cull_hx + blk_pad;
        const double bmin_x = cam_x - cull_hx - blk_pad;
        const double bmax_y = cam_y + cull_hy + blk_pad;
        const double bmin_y = cam_y - cull_hy - blk_pad;
c.dbg_est = 0;
        if (use_blocks) {
            const size_t nblk2 = chart.tile_blocks2.size();
            // 候选块 = 所有与视口相交的块（不再按“离当前砖索引的距离”提前 break）。
            // 螺旋谱在同一个视口里会叠很多圈，如果只收索引上靠近当前砖的块，
            // 屏幕上就只剩当前所在的那一条带子，上下两侧全是黑的。
            struct Cand { size_t lo, hi; float d2; };
            std::vector<Cand> cands;
            cands.reserve(1024);
            // 饱和分支专用：按 d2 的精确升序做两趟 16 位计数排序（O(n)，等价 std::sort）。
            // d2 是非负 float，其 IEEE 位模式对非负数就是数值序，所以直接拿位模式当 key。
            auto radix_sort_by_d2 = [](std::vector<Cand>& v) {
                const size_t n = v.size();
                if (n < 2) return;
                std::vector<uint32_t> key(n);
                for (size_t i = 0; i < n; ++i) {
                    uint32_t b = 0;
                    std::memcpy(&b, &v[i].d2, sizeof(b));
                    key[i] = b;
                }
                std::vector<Cand> tmp(n);
                std::vector<uint32_t> tkey(n);
                std::vector<uint32_t> cnt(65537);
                for (int pass = 0; pass < 2; ++pass) {
                    const int shift = pass * 16;
                    std::fill(cnt.begin(), cnt.end(), 0u);
                    for (size_t i = 0; i < n; ++i) ++cnt[((key[i] >> shift) & 0xFFFFu) + 1];
                    for (size_t i = 1; i <= 65536; ++i) cnt[i] += cnt[i - 1];
                    for (size_t i = 0; i < n; ++i) {
                        const uint32_t d = cnt[(key[i] >> shift) & 0xFFFFu]++;
                        tmp[d] = v[i];
                        tkey[d] = key[i];
                    }
                    v.swap(tmp);
                    key.swap(tkey);
                }
            };
            // 视口内的 4096 砖大块 / 视口外扩一圈的"预取环"大块。
            // 预取环是为了把显存上传摊平：只补视口内的块，相机动得快时某一帧会突然
            // 冒出几十上百个新块（一帧几百 MB 的 PCIe 拷贝 + CPU 写映射内存），
            // 那一帧能卡 20ms 以上，声音都会断。提前按环带补，每帧的量就基本恒定。
            std::vector<uint32_t> view_b2, pref_b2;
            view_b2.reserve(1024);
            pref_b2.reserve(2048);
            // 候选块 = 所有与视口相交的块（不再按“离当前砖索引的距离”提前 break）。
            // 螺旋谱在同一个视口里会叠很多圈，如果只收索引上靠近当前砖的块，
            // 屏幕上就只剩当前所在的那一条带子，上下两侧全是黑的。
            // 先用 4096 砖大块粗筛，整块不在视口内就一次跳掉 16 个小组。
            // 视口内的小组规模 = 砖数/256，最多几千个，排序是微秒级；
            // 真正的性能坑是每帧重建 Twirl 奇偶表（已改缓存），不是这里。
            size_t est = 0;
            const double t_blk0 = prof ? prof_now_ms() : 0.0;
            // 预取环外扩比例（1.0 = 关闭预取）。实测这台机器上开环带反而更慢：
            // 环带每帧都要新生成 20+ 块（约 10 万砖）却大多用不上，p50 从 2.9ms 涨到 5.6ms。
            static const double tc_pref_k = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_TC_PREF");
                if (!s) return 1.0;
                const double v = std::atof(s);
                return v > 1.0 ? v : 1.0;
            }();
            const double pmax_x = cam_x + (cull_hx + blk_pad) * tc_pref_k;
            const double pmin_x = cam_x - (cull_hx + blk_pad) * tc_pref_k;
            const double pmax_y = cam_y + (cull_hy + blk_pad) * tc_pref_k;
            const double pmin_y = cam_y - (cull_hy + blk_pad) * tc_pref_k;
            for (size_t b2 = 0; b2 < nblk2; ++b2) {
                const Chart::TileBlock& p2 = chart.tile_blocks2[b2];
                if (p2.maxx < bmin_x || p2.minx > bmax_x ||
                    p2.maxy < bmin_y || p2.miny > bmax_y) {
                    if (prof) { g_prof.counters[2]++; g_prof.counters[3]++; }
                    // 视口外的块不进候选，但如果落在预取环里就记下来（只影响上传，不影响出图）
                    if (tc_pref_k > 1.0 && !(p2.maxx < pmin_x || p2.minx > pmax_x ||
                                             p2.maxy < pmin_y || p2.miny > pmax_y)) {
                        pref_b2.push_back(static_cast<uint32_t>(b2));
                    }
                    continue;
                }
                view_b2.push_back(static_cast<uint32_t>(b2));
                const size_t sub_lo = b2 * SUB;
                const size_t sub_hi = std::min(nblk, sub_lo + SUB);
                for (size_t b = sub_lo; b < sub_hi; ++b) {
                    const Chart::TileBlock& bb = chart.tile_blocks[b];
                    if (bb.maxx < bmin_x || bb.minx > bmax_x ||
                        bb.maxy < bmin_y || bb.miny > bmax_y) {
                        if (prof) { g_prof.counters[2]++; g_prof.counters[3]++; }
                        continue;
                    }
                    if (prof) g_prof.counters[2]++;
                    const size_t hi0 = std::min(N, (b + 1) * BS);
                    const size_t lo0 = b * BS;
                    // Fade 时间窗：把候选区间裁到"当前时间下真的有 alpha"的那一段，
                    // 窗外的砖连取数都不用做（见 vis_lo/vis_hi 那段注释）。
                    const size_t lo = vis_win_ok ? std::max(lo0, vis_lo) : lo0;
                    const size_t hi = vis_win_ok ? std::min(hi0, vis_hi) : hi0;
                    if (hi <= lo) continue;
                    const float dx = static_cast<float>(0.5 * (bb.minx + bb.maxx) - cam_x);
                    const float dy = static_cast<float>(0.5 * (bb.miny + bb.maxy) - cam_y);
                    cands.push_back({ lo, hi, dx * dx + dy * dy });
                    est += hi - lo;
                }
            }
            dbg_est = est;
            t_scan = prof ? prof_now_ms() - t_blk0 : 0.0;
            // 视口里有多少块砖就扩到多大：不设人为上限，否则缩得远一点屏幕就缺轨。
            // 每块砖最多产生 2 个实例（砖体 + 投影），实例缓冲按这个上限算，
            // 免得 est 是砖数、预算却是实例数，一半的屏幕被预算挡下（用户看到的"下半张黑"）。
            const size_t inst_need = (tile_lod_simple ? est : est * 2) + 8192;
            if (inst_need > inst_cap_) {
                ensure_inst_capacity(std::min(inst_need, MAX_INSTANCES_HARD));
                tile_budget = (inst_cap_ > 6144) ? (inst_cap_ - 6144) : inst_cap_;
            }
            const bool saturated = est > tile_budget && !tiles_off;
            if (EngineConfig::get().raw("HYPERORBIT_LODDBG") && frame_idx < 6)
                std::fprintf(stderr, "[LODdbg] tiles_off=%d est=%zu budget=%zu ppu=%.3f ov_clamped=%d ov_on=%d\n",
                             tiles_off ? 1 : 0, est, tile_budget, px_per_unit, ov_clamped_ ? 1 : 0, overview_on ? 1 : 0);
            // ---------- 远景 LOD（块级合并）----------
            // 拉远超过默认视角、逐砖又超预算时，原来整屏只画概览位图（EX4096 就是一块灰板，
            // 折线走向全丢）。改成按块合并：一个块（256 砖）画一根"代表砖"，
            // 颜色 = 块内砖均色、方向 = 相邻块中心的连线、长度 = 块 bbox，
            // 仍然走砖管线（同一套 VS/PS/光照/贴图），所以密集谱能看出原来的折线走向。
            // 块数还超预算时退一级到超块（4096 砖），保证全谱均匀覆盖而不是只铺镜头附近。
            // 只在 tiles_off（超出默认视角）时启用：1.0 视角永远走原逐砖路径，像素零变化。
            // 触发条件：超出默认视角（tiles_off）并且"逐砖不划算"——要么候选数顶到预算，
            // 要么砖已经小到亚像素（<0.35px/格，此时每块 256 砖占不到 7px²，
            // 逐砖只能糊成一片，块级合并看不出区别，却省掉几十万实例）。
            const bool lod_wanted = !EngineConfig::get().raw("HYPERORBIT_LOD_OFF") &&
                                    tiles_off && (est > tile_budget || px_per_unit < 0.35);
            if (lod_wanted) {
                ensure_block_avgs(chart);
                path_order_ok = false;
                double lod_area = 0.0;
                float lod_maxext = 0.0f;
                auto blk_c = [&](size_t b, float& x, float& y) {
                    const Chart::TileBlock& t = chart.tile_blocks[b];
                    x = 0.5f * static_cast<float>(t.minx + t.maxx);
                    y = 0.5f * static_cast<float>(t.miny + t.maxy);
                };
                auto emit_lod = [&](const Chart::TileBlock& bb, uint32_t col, float dx, float dy) {
                    if (budget_blocked) return;
                    if (instances_.size() >= tile_budget) { budget_blocked = true; return; }
                    // 一个块 = 一块"填满自己 bbox 的纯色板"：
                    //   quad 的 half_ext 就是对 block bbox（PS 不裁切，但光栅化只画 quad 内部），
                    //   sc 取到"砖体在两个轴上都盖住 quad"的程度，多出来的部分自然被 quad 边界切掉，
                    //   于是每块砖 = 精确的 bbox 矩形、颜色 = 块内砖均色 ⇒ 块与块严丝合缝拼成整谱。
                    // （PS: L = 0.505*sc、w = 0.2754*sc，所以要 max(hw/0.505, hh/0.2754)。）
                    const float hw = std::max(0.55f, 0.5f * static_cast<float>(bb.maxx - bb.minx) + 0.10f);
                    const float hh = std::max(0.55f, 0.5f * static_cast<float>(bb.maxy - bb.miny) + 0.10f);
                    const float ang = (std::fabs(dx) + std::fabs(dy) > 1e-6f) ? std::atan2(dy, dx) : 0.0f;
                    InstanceData in{};
                    in.x = 0.5f * static_cast<float>(bb.minx + bb.maxx);
                    in.y = 0.5f * static_cast<float>(bb.miny + bb.maxy);
                    // 两条臂反向（d1 = ang、d2 = ang+π）⇒ PS 走"直行砖"分支，砖体是 ±L × ±w 的矩形，
                    // 两个方向都盖满 quad，多出来的被 quad 边界切掉。
                    in.rot_rad = ang + 3.14159265f;
                    in.half_w = hw;
                    in.half_h = hh;
                    // Standard（style 0）+ 未踩位：砖面 = 轨道色 × 大理石贴图（与原版砖面同一套材质）。
                    // 块级合并把每块砖的"端面暗带 + 砖缝"平均没了，实测比逐砖略亮：
                    // 1920×1080 EX4096 t=53 带区 mean 142.7（LOD）vs 127.4（逐砖）≈ ×0.89，
                    // 这里乘回去，拉远后的整体明度与原画面一致。
                    in.shape_type = -32.0f;
                    in.corner_r = std::max(hw / 0.5050f, hh / 0.2754f);
                    in.in_rot_rad = ang;
                    const float kLodSeam = 0.89f;
                    in.r = (((col >> 16) & 255u) / 255.0f) * kLodSeam;
                    in.g = (((col >> 8) & 255u) / 255.0f) * kLodSeam;
                    in.b = ((col & 255u) / 255.0f) * kLodSeam;
                    in.a = 1.0f;
                    in.br = in.bg = in.bb = in.ba = 0.0f;
                    instances_.push_back(in);
                    ++dbg_tiles_;
                    lod_area += 4.0 * static_cast<double>(hw) * static_cast<double>(hh);
                    lod_maxext = std::max(lod_maxext, std::max(hw, hh));
                };
                const size_t nb_vis = cands.size();
                // 两档：0 = 块(256 砖) / 1 = 中块(16 块 = 4096 砖)。
                // 中块是从 cands 里按 `lo >> (TILE_BLOCK_SHIFT+4)` 合并出来的，和块档共用同一份视口剔除与
                // Fade 时间窗 —— 所以它只画"当前真的有 alpha"的区段。
                // （原来块数超预算时退到 chart.tile_blocks2 那一支：那份索引本身就是 4096 砖，
                //   粒度跟中块相同，却按视口的 4096 砖大块整块发射、不看 Fade 窗 ⇒ 会把整块里
                //   此刻已经不显示（alpha=0）的砖也按块均色满不透明地铺出来。这里直接去掉那一支。）
                size_t nb_mid = 0;
                {
                    size_t last = size_t(-1);
                    for (const auto& c : cands) {
                        const size_t m = (c.lo >> Chart::TILE_BLOCK_SHIFT) >> 4;
                        if (m != last) { ++nb_mid; last = m; }
                    }
                }
                int lvl = 0;
                // 什么时候用中块：① 块数顶到实例预算（否则会一路丢砖）；② 块 quad 数超过 20 万
                // （每实例 64B，20 万实例 ≈ 12.8MB/帧过 PCIe，60fps 就是 768MB/s，明显不划算；
                //   到这个量级块 quad 本身已经 1~2px，合并成 4~8px 的中块在观感上几乎无差）。
                // 没有触发就永远走块档 —— 块档 bbox 贴得最紧、形状最准（实测 Singularity 整谱：
                // 块档 51M 面积、中块档 322M 面积，中块会把密集圈糊成实心方块，所以不能默认合并）。
                const size_t kLodMidQuadHint = 200000;
                if ((nb_vis > tile_budget || nb_vis > kLodMidQuadHint) && nb_mid <= tile_budget) lvl = 1;
                if (const char* lv = EngineConfig::get().raw("HYPERORBIT_LOD_LVL")) {
                    const int f = std::atoi(lv);
                    if (f >= 0 && f <= 1) lvl = f;
                }
                size_t lod_drop = 0;
                if (lvl == 0) {
                    for (size_t i = nb_vis; i-- > 0;) {
                        const size_t b = cands[i].lo >> Chart::TILE_BLOCK_SHIFT;
                        if (b >= chart.tile_blocks.size() || !blk_cnt_[b]) continue;
                        float cx, cy, px, py, nx, ny;
                        blk_c(b, cx, cy);
                        if (b > 0) blk_c(b - 1, px, py); else { px = cx; py = cy; }
                        if (b + 1 < chart.tile_blocks.size()) blk_c(b + 1, nx, ny); else { nx = cx; ny = cy; }
                        emit_lod(chart.tile_blocks[b], blk_avg_[b], nx - px, ny - py);
                        if (budget_blocked) { lod_drop += i; break; }
                    }
                } else {   // lvl == 1：中块（16 块 = 4096 砖）
                    auto mid_c = [&](size_t m, float& x, float& y) {
                        const Chart::TileBlock& t = blk16_box_[m];
                        x = 0.5f * static_cast<float>(t.minx + t.maxx);
                        y = 0.5f * static_cast<float>(t.miny + t.maxy);
                    };
                    size_t last_mid = size_t(-1);
                    for (size_t i = nb_vis; i-- > 0;) {
                        const size_t m = (cands[i].lo >> Chart::TILE_BLOCK_SHIFT) >> 4;
                        if (m == last_mid) continue;
                        last_mid = m;
                        if (m >= blk16_box_.size() || !blk16_cnt_[m]) continue;
                        float cx, cy, px, py, nx, ny;
                        mid_c(m, cx, cy);
                        if (m > 0) mid_c(m - 1, px, py); else { px = cx; py = cy; }
                        if (m + 1 < blk16_box_.size()) mid_c(m + 1, nx, ny); else { nx = cx; ny = cy; }
                        emit_lod(blk16_box_[m], blk16_avg_[m], nx - px, ny - py);
                        if (budget_blocked) { lod_drop += i; break; }
                    }
                }
                if (prof && lod_drop) {
                    std::fprintf(stderr, "[LOD] 块级预算顶到上限，剩余 %zu 个%s块未画（inst=%zu）\n",
                                 lod_drop, lvl == 1 ? "中" : "", instances_.size());
                }
                if (EngineConfig::get().raw("HYPERORBIT_LODDBG")) {
                    std::fprintf(stderr, "[LOD] 本帧 quad=%zu 档=%s 可见块=%zu 中块=%zu 总面积=%.0f 最大半径=%.1f (屏幕面积=%.0f)\n",
                                 instances_.size() - tile_base, lvl == 0 ? "0-块" : "1-中块",
                                 nb_vis, nb_mid, lod_area, lod_maxext,
                                 static_cast<double>(width_ * height_));
                }
            } else if (tiles_off) {
                // 拉远了但砖不多（小谱 / 整谱一屏）：照常逐砖画，概览位图只当底盘。
                // 旧行为是这里直接不画砖、整屏交给概览层，稀疏谱那条线几乎看不见。
                path_order_ok = false;
                for (size_t k = N; k-- > 0;) {
                    emit_tile(k);
                    if (budget_blocked) break;
                }
            } else if (saturated) {
                // 上限硬顶时（超过 MAX_INSTANCES_HARD）按“块中心离镜头多远”由近及远铺。
                // 排序键 d2 是非负 float，IEEE 位模式对非负数与数值同序，所以两趟 16 位计数排序
                // 就是它的精确升序（等价 std::sort，但是 O(n)）——原来 std::sort 在这条分支上
                // 实测 48ms，是加载/相机突变那一帧的唯一大卡顿。
                path_order_ok = false;
                static const bool sort_std = EngineConfig::get().raw("HYPERORBIT_SORTSTD") != nullptr;
                if (sort_std) {
                    std::sort(cands.begin(), cands.end(),
                              [](const Cand& a, const Cand& b) { return a.d2 < b.d2; });
                } else {
                    radix_sort_by_d2(cands);
                }
                for (const auto& c : cands) {
                    for (size_t idx = c.lo; idx < c.hi; ++idx) {
                        emit_tile(idx);
                        if (budget_blocked) break;
                    }
                    if (budget_blocked) break;
                }
            } else {
                // 原版砖块层级是索引越小越靠上（FloorMeshOld.cs:52 sortingOrder = 1000 - index*2 + 1），
                // 所以从谱尾往谱头发射：谱头最后画 = 压在最上面。事件图标紧跟所属砖块入队，
                // 前后遮挡自然跟着反过来。
                // 候选块本来就是按 b2 升序、块内 b 升序 push 进去的，lo 天然单调递增；
                // 所以"按 lo 降序"不需要排序，整体 reverse 就等价（O(n) 而不是 O(n log n)）。
                // 只有将来某处往 cands 里乱序追加时，才回退到真正的 sort。
                static const bool sort_old = EngineConfig::get().raw("HYPERORBIT_SORTOLD") != nullptr;
                bool lo_ascending = true;
                for (size_t i = 1; i < cands.size(); ++i) {
                    if (cands[i].lo <= cands[i - 1].lo) { lo_ascending = false; break; }
                }
                if (lo_ascending && !sort_old) {
                    std::reverse(cands.begin(), cands.end());
                } else {
                    std::sort(cands.begin(), cands.end(),
                              [](const Cand& a, const Cand& b) { return a.lo > b.lo; });
                }
                t_sort = prof ? prof_now_ms() - t_blk0 - t_scan : 0.0;

                // ---------- 常驻砖实例缓存 ----------
                // 砖的实例数据只取决于谱面（世界坐标、尺寸、颜色、角度），和相机/缩放无关。
                // 远景砖海（ppu<4，无图标/无色波/无 vfx）时，35 万条 × 64B = 23MB 每帧过一遍
                // PCIe 完全是白费：改成"砖下标即槽位"，第一次进视口时上传一次，之后每帧只传
                // 槽位表（4 字节/条）。绘制顺序、每个实例的字节都和旧路径一致。
                {
                    static const bool tc_off = EngineConfig::get().raw("HYPERORBIT_TCACHE_OFF") != nullptr;
                    if (EngineConfig::get().raw("HYPERORBIT_TCDBG")) {
                        std::fprintf(stderr,
                                     "[TCache] gate off=%d ready=%d lod=%d icons=%d wave=%d vfx=%d anim=%d\n",
                                     tc_off ? 1 : 0, tile_cache_ready_ ? 1 : 0,
                                     tile_lod_simple ? 1 : 0, icons_on ? 1 : 0,
                                     color_wave ? 1 : 0, tile_vfx_active ? 1 : 0, anim_on ? 1 : 0);
                    }
                    if (!tc_off && tile_cache_ready_ && tile_lod_simple && !icons_on &&
                        (!color_wave || lut_color_ok) && !tile_vfx_active && !anim_on && !seg_mode) {
                        // 紧凑数组在换谱后的第一帧就建好了（见 n_tiles 定义处），这里只确认可用
                        compact_ok = (tc_compact_n_ == n_tiles && tc_cx_.size() == n_tiles);
                        const size_t BLK_BIG = BS * SUB;   // 4096 砖一个大块（= 256KB 实例数据）
                        const size_t n_big = (n_tiles + BLK_BIG - 1) / BLK_BIG;
                        if (blk_up_chart_ != n_tiles) {
                            blk_up_.assign(n_big, 0);
                            blk_up_chart_ = n_tiles;
                        }
                        // 1) 上传队列：视口内的块最优先，其次预取环。
                        //    两种情况分开处理，避免"边补块边退回旧路径"把一帧的活干两份：
                        //    · 视口缺的块本帧一次补得完（<= tc_up_cap）：全补掉，本帧直接用缓存画；
                        //    · 补不完（刚跳进一个新区域，要补几百块）：本帧只补一小批（tc_up_fill），
                        //      整帧退回旧路径照常出图。这样新区域是"smooth 地填"，不是三帧 25ms 的尖峰。
                        static const size_t tc_up_cap = [] {
                            const char* s = EngineConfig::get().raw("HYPERORBIT_TC_UPBLK");
                            if (!s) return static_cast<size_t>(256);
                            long long v = std::atoll(s);
                            if (v < 1) v = 1;
                            if (v > 4096) v = 4096;
                            return static_cast<size_t>(v);
                        }();
                        static const size_t tc_up_fill = [] {
                            const char* s = EngineConfig::get().raw("HYPERORBIT_TC_FILLBLK");
                            if (!s) return static_cast<size_t>(32);
                            long long v = std::atoll(s);
                            if (v < 1) v = 1;
                            if (v > 4096) v = 4096;
                            return static_cast<size_t>(v);
                        }();
                        cache_pending.clear();
                        size_t view_need = 0;
                        for (uint32_t b : view_b2) {
                            if (b < blk_up_.size() && blk_up_[b] != 1) ++view_need;
                        }
                        const size_t quota = (view_need <= tc_up_cap) ? tc_up_cap : tc_up_fill;
                        size_t view_queued = 0;
                        for (uint32_t b : view_b2) {
                            if (b >= blk_up_.size() || blk_up_[b] == 1) continue;
                            if (cache_pending.size() >= quota) continue;
                            blk_up_[b] = 2;
                            cache_pending.push_back(b);
                            ++view_queued;
                        }
                        for (uint32_t b : pref_b2) {
                            if (cache_pending.size() >= tc_up_cap) break;
                            if (b >= blk_up_.size() || blk_up_[b] != 0) continue;
                            blk_up_[b] = 2;
                            cache_pending.push_back(b);
                        }
                        // 2) 一帧最多补 blk_stage_cap_ 块：超了就整帧退回旧路径（宁可慢，不许缺砖）
                        auto tc_trans = [&](D3D12_RESOURCE_STATES a, D3D12_RESOURCE_STATES b) {
                            D3D12_RESOURCE_BARRIER tb{};
                            tb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                            tb.Transition.pResource = tile_cache_vram_;
                            tb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                            tb.Transition.StateBefore = a;
                            tb.Transition.StateAfter = b;
                            cmd_->ResourceBarrier(1, &tb);
                        };
                        // 显存里的实例平时是 VS 的 SRV，本帧要往里写就得先转成 COPY_DEST
                        tc_trans(D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
                                 D3D12_RESOURCE_STATE_COPY_DEST);
                        // 本帧要补的块只要能全部塞进暂存区，本帧就能直接用缓存绘制：
                        // CopyBufferRegion 记在绘制之前，同一条命令列表里先拷后画，数据是有效的。
                        // （之前要求"本帧没有新块"才敢用，结果相机一动就永远命中不了。）
                        // 视口内的块只要本帧全都排进了上传队列（拷贝记在绘制之前，同一条
                        // 命令列表里先拷后画，数据一定有效），本帧就能直接用缓存绘制。
                        // 视口块装不进本帧限额（急速甩镜头）才退回旧路径，宁可慢一帧也不缺砖。
                        bool ok = (view_queued == view_need) && cache_pending.size() <= blk_stage_cap_;
                        if (EngineConfig::get().raw("HYPERORBIT_TCDBG")) {
                            std::fprintf(stderr, "[TCache] pending=%zu cap=%zu view=%zu/%zu ok=%d\n",
                                         cache_pending.size(), blk_stage_cap_, view_queued,
                                         view_need, ok ? 1 : 0);
                        }
                        // 装不下就只补前 blk_stage_cap_ 块（本帧仍走旧路径，下一帧接着补）；
                        // 装得下就一次补完，本帧直接用缓存画。
                        {
                            const unsigned nb = static_cast<unsigned>(
                                std::min<size_t>(cache_pending.size(), blk_stage_cap_));
                            for (size_t i = nb; i < cache_pending.size(); ++i) {
                                blk_up_[cache_pending[i]] = 0;
                            }
                            cache_pending.resize(nb);
                        }
                        // 暂存区按帧切片：这一帧写自己那片，GPU 还在拷上一帧那片也不会被覆盖
                        const UINT64 stage_off = static_cast<UINT64>(frame_idx) *
                                                 (blk_stage_cap_ + 1) * 4096ull * sizeof(InstanceData);
                        uint8_t* stage_slice = blk_stage_mapped_ + stage_off;
                        if (!cache_pending.empty()) {
                            const unsigned nb = static_cast<unsigned>(cache_pending.size());
                            const unsigned w = std::min<unsigned>(nb, 6u);                            run_parallel(w, [&](unsigned t) {
                                g_par_worker = true;
                                for (unsigned i = t; i < nb; i += w) {
                                    const size_t b = cache_pending[i];
                                    const size_t lo = b * BLK_BIG;
                                    const size_t hi = std::min(n_tiles, lo + BLK_BIG);
                                    InstanceData* dst = reinterpret_cast<InstanceData*>(
                                        stage_slice + static_cast<size_t>(i) * BLK_BIG * sizeof(InstanceData));
                                    std::memset(dst, 0, (hi - lo) * sizeof(InstanceData));
                                    // 槽位 = 砖下标，所以每条必须写到自己的固定位置：
                                    // emit 会跳过中旋隐藏/透明砖，顺序写会让后面所有砖整体错位。
                                    // （远景路径 tile_lod_simple 恒真，一块砖最多产出一条实例。）
                                    for (size_t idx = lo; idx < hi; ++idx) {
                                        OutBuf gb;
                                        gb.p = dst + (idx - lo);
                                        gb.e = gb.p + 1;
                                        emit_tile_core(gb, idx, true, -1, lut_color_ok && lut_len_ > 0);
                                    }
                                }
                            });
                            for (unsigned i = 0; i < nb; ++i) {
                                const size_t b = cache_pending[i];
                                const size_t lo = b * BLK_BIG;
                                const size_t hi = std::min(n_tiles, lo + BLK_BIG);
                                cmd_->CopyBufferRegion(tile_cache_vram_, lo * sizeof(InstanceData),
                                                       blk_stage_,
                                                       stage_off + static_cast<UINT64>(i) * BLK_BIG * sizeof(InstanceData),
                                                       (hi - lo) * sizeof(InstanceData));
                                blk_up_[b] = 1;
                            }
                            // 诊断：留一份"应该出现在显存里"的字节，帧末回读对比
                            static const bool tc_verify = EngineConfig::get().raw("HYPERORBIT_TC_VERIFY") != nullptr;
                            if (tc_verify && !tc_verify_done_) {
                                const size_t b0 = cache_pending[0];
                                const size_t lo0 = b0 * BLK_BIG;
                                const size_t hi0 = std::min(n_tiles, lo0 + BLK_BIG);
                                tc_verify_block_ = b0;
                                tc_verify_bytes_.assign(stage_slice,
                                    stage_slice + (hi0 - lo0) * sizeof(InstanceData));
                            }
                        }
                        // 3) 进度高亮（1.25 倍）只有当前这一块砖有，写进静态槽会留到永远：
                        //    每帧单独重写这一条，离开时把上一条恢复成 1.0。
                        const size_t boost_base = static_cast<size_t>(blk_stage_cap_) * BLK_BIG;
                        auto rewrite_one = [&](size_t idx, int64_t boost_idx, size_t stage_slot) {
                            if (idx >= n_tiles) return;
                            const size_t b = idx / BLK_BIG;
                            if (b >= blk_up_.size() || blk_up_[b] != 1) return;
                            InstanceData* dst = reinterpret_cast<InstanceData*>(
                                stage_slice + stage_slot * sizeof(InstanceData));
                            OutBuf gb;
                            gb.p = dst;
                            gb.e = dst + 1;
                            emit_tile_core(gb, idx, true, boost_idx, lut_color_ok && lut_len_ > 0 && boost_idx < 0);
                            if (gb.n == 1) {
                                cmd_->CopyBufferRegion(tile_cache_vram_, idx * sizeof(InstanceData),
                                                       blk_stage_,
                                                       stage_off + static_cast<UINT64>(stage_slot) * sizeof(InstanceData),
                                                       sizeof(InstanceData));
                            }
                        };
                        const int64_t cur_t = (ap.cur_tile < n_tiles)
                                                  ? static_cast<int64_t>(ap.cur_tile) : -1;
                        if (boost_slot_prev_ >= 0 && boost_slot_prev_ != cur_t) {
                            rewrite_one(static_cast<size_t>(boost_slot_prev_), -1, boost_base);
                        }
                        if (cur_t >= 0) rewrite_one(static_cast<size_t>(cur_t), cur_t, boost_base + 1);
                        boost_slot_prev_ = cur_t;
                        tc_trans(D3D12_RESOURCE_STATE_COPY_DEST,
                                 D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);

                        // 4) 槽位表：砖块段的发射只剩"剔除 + 记下标"
                        if (ok) {
                            unsigned nt2 = 1;
                            if (cands.size() > 64 && est > 20000) {
                                const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
                                nt2 = std::clamp<unsigned>(hw, 2u, 6u);
                                if (nt2 > static_cast<unsigned>(cands.size() / 16)) {
                                    nt2 = std::max(1u, static_cast<unsigned>(cands.size() / 16));
                                }
                                if (nt2 > NT_MAX) nt2 = NT_MAX;
                            }
                            std::vector<size_t> bnd(nt2 + 1, 0);
                            {
                                size_t total = 0;
                                for (const auto& c : cands) total += c.hi - c.lo;
                                size_t acc = 0, seg = 0;
                                for (size_t i = 0; i < cands.size() && seg < nt2; ++i) {
                                    acc += cands[i].hi - cands[i].lo;
                                    if (acc >= total * (seg + 1) / nt2) bnd[++seg] = i + 1;
                                }
                                while (seg < nt2) bnd[++seg] = cands.size();
                            }
                            std::vector<size_t> need2(nt2, 0);
                            size_t reserve2 = 0;
                            for (unsigned t = 0; t < nt2; ++t) {
                                size_t n = 0;
                                for (size_t i = bnd[t]; i < bnd[t + 1]; ++i) n += cands[i].hi - cands[i].lo;
                                need2[t] = n;
                                reserve2 += n;
                            }
                            if (reserve2 <= tile_slots_cap_) {
                                uint32_t* slots_base = tile_slots_mapped_ +
                                                       static_cast<size_t>(frame_idx) * tile_slots_cap_;
                                size_t acc = 0;
                                for (unsigned t = 0; t < nt2; ++t) {
                                    cache_slot_phys[t] = acc;
                                    acc += need2[t];
                                }
                                const double t_slot0 = prof ? prof_now_ms() : 0.0;
                                run_parallel(nt2, [&](unsigned t) {
                                    g_par_worker = true;
                                    SlotBuf sb;
                                    sb.p = slots_base + cache_slot_phys[t];
                                    sb.e = sb.p + need2[t];
                                    for (size_t i = bnd[t]; i < bnd[t + 1]; ++i) {
                                        for (size_t k = cands[i].hi; k-- > cands[i].lo;) {
                                            emit_slot_core(sb, k);
                                        }
                                    }
                                    cache_slot_cnt[t] = sb.n;
                                });
                                if (prof) {
                                    dbg_slot_ms_ = prof_now_ms() - t_slot0;
                                    dbg_par_emit_ = dbg_slot_ms_;
                                    dbg_par_merge_ = 0.0;
                                }
                                cache_slot_end = acc;
                                cache_parts = nt2;
                                cache_total = 0;
                                for (unsigned t = 0; t < nt2; ++t) cache_total += cache_slot_cnt[t];
                                if (EngineConfig::get().raw("HYPERORBIT_TCDBG")) {
                                    for (unsigned t = 0; t < nt2; ++t) {
                                        const uint32_t* s = slots_base + cache_slot_phys[t];
                                        std::fprintf(stderr,
                                                     "[TCache] part%u phys=%zu cnt=%zu slot0=%u slotN=%u\n",
                                                     t, cache_slot_phys[t], cache_slot_cnt[t],
                                                     cache_slot_cnt[t] ? s[0] : 0u,
                                                     cache_slot_cnt[t] ? s[cache_slot_cnt[t] - 1] : 0u);
                                    }
                                }
                                cache_used = true;
                                tile_extra = 0;
                                tile_parts_used = 0;
                                tile_phys_end = tile_base;
                                tile_span = 0;
                                tile_direct = false;
                                dbg_par_ = static_cast<int>(nt2);
                            }
                        }
                    }
                }

                if (!cache_used) {
                    // 视口里几十万块砖时，逐砖发射是唯一的热点（其余分段都是微秒级）。
                    // 这种时候砖只有一两个像素，既没有事件图标（icons_on 要求 ppu>=9）也没有
                    // 砖体 vfx，每块砖就是一条互不相关的实例 —— 可以按候选块切成若干段，
                    // 各线程分别写进自己的数组，最后按原顺序拼起来。
                    // 输出顺序、每个字节都和单线程一致，只是不再一条线程算 36 万次。
                    const bool par_ok = !tex_mode && !icons_on && !budget_blocked &&
                                    cands.size() > 64 && est > 20000 &&
                                    (tile_lod_simple ? est : est * 2 + 1024) <= tile_budget;
                unsigned nt = 1;
                if (par_ok) {
                    static const unsigned par_env = [] {
                        const char* e = EngineConfig::get().raw("HYPERORBIT_PAR");
                        return e ? static_cast<unsigned>(std::atoi(e)) : 0u;
                    }();
                    // 这台机器（i5-9400F，6 核 6 线程）：去掉"写内存"之后发射只剩读，
                    // 实测 6 条最快（4.07ms），4 条要 4.82ms，7 条以上超订直接崩到 25ms。
                    // 所以默认吃满物理核，上限 6。
                    const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
                    nt = par_env ? par_env : std::clamp<unsigned>(hw, 2u, 6u);
                    if (nt > static_cast<unsigned>(cands.size() / 16)) {
                        nt = std::max(1u, static_cast<unsigned>(cands.size() / 16));
                    }
                }
                if (nt > 1) {
                    dbg_par_ = static_cast<int>(nt);
                    // 按砖数把候选块均分成 nt 段（保持段内连续，段间顺序不变）
                    std::vector<size_t> bnd(nt + 1, 0);
                    {
                        size_t total = 0;
                        for (const auto& c : cands) total += c.hi - c.lo;
                        size_t acc = 0, seg = 0;
                        bnd[0] = 0;
                        for (size_t i = 0; i < cands.size() && seg < nt; ++i) {
                            acc += cands[i].hi - cands[i].lo;
                            if (acc >= total * (seg + 1) / nt) bnd[++seg] = i + 1;
                        }
                        while (seg < nt) bnd[++seg] = cands.size();
                    }
                    std::vector<size_t> need(nt, 0);
                    size_t reserve = 0;
                    for (unsigned t = 0; t < nt; ++t) {
                        size_t n = 0;
                        for (size_t i = bnd[t]; i < bnd[t + 1]; ++i) n += cands[i].hi - cands[i].lo;
                        need[t] = n;
                        reserve += n;
                    }
                    // 直接把实例写进这一帧的 GPU 映射内存，省掉"先写内存再整段拷到 WC 内存"
                    // （那一步 23MB，实测 2.0~2.3ms，而且 PCIe 带宽是死的、多线程也压不下去）。
                    // 每段按最坏情况预留槽位（剔除只会变少不会变多），段间因此可能有空洞，
                    // 绘制时按段分别下发 SetGraphicsRootShaderResourceView + DrawInstanced。
                    const size_t tail_now = instances_.size() - tile_base;
                    const bool direct = (EngineConfig::get().raw("HYPERORBIT_EMITBUF") == nullptr) &&
                                        inst_mapped_ != nullptr && nt <= NT_MAX &&
                                        tile_base + reserve + tail_now + 6144 <= inst_cap_;
                    const double t_par0 = prof ? prof_now_ms() : 0.0;
                    if (direct) {
                        InstanceData* fdst = reinterpret_cast<InstanceData*>(
                            inst_mapped_ + static_cast<size_t>(frame_idx) * inst_cap_ * sizeof(InstanceData));
                        // 物理位置按“最坏情况”紧凑排下去（段间可能留空洞）；
                        // 逻辑起点 tile_cum 要等发射完拿到各段实际条数再算。
                        size_t acc = tile_base;
                        for (unsigned t = 0; t < nt; ++t) {
                            tile_phys[t] = acc;
                            acc += need[t];
                        }
                        run_parallel(nt, [&](unsigned t) {
                            g_par_worker = true;
                            OutBuf ob;
                            ob.p = fdst + tile_phys[t];
                            ob.e = ob.p + need[t];
                            for (size_t i = bnd[t]; i < bnd[t + 1]; ++i) {
                                for (size_t k = cands[i].hi; k-- > cands[i].lo;) {
                                    emit_tile_core(ob, k);
                                }
                            }
                            tile_cnt[t] = ob.n;
                        });
                        tile_phys_end = acc;
                        tile_direct = true;
                        tile_cum[0] = 0;
                        for (unsigned t = 0; t < nt; ++t) tile_cum[t + 1] = tile_cum[t] + tile_cnt[t];
                        tile_extra = tile_cum[nt];
                    } else {
                        if (par_buf_.size() < nt) par_buf_.resize(nt);
                        std::vector<std::vector<InstanceData>>& parts = par_buf_;
                        for (unsigned t = 0; t < nt; ++t) {
                            parts[t].clear();          // 容量跨帧保留
                            if (parts[t].capacity() < need[t]) parts[t].reserve(need[t]);
                        }
                        run_parallel(nt, [&](unsigned t) {
                            g_par_worker = true;
                            auto& dst = parts[t];
                            OutBuf ob;
                            ob.v = &dst;
                            for (size_t i = bnd[t]; i < bnd[t + 1]; ++i) {
                                for (size_t k = cands[i].hi; k-- > cands[i].lo;) {
                                    emit_tile_core(ob, k);
                                }
                            }
                        });
                        tile_cum[0] = 0;
                        for (unsigned t = 0; t < nt; ++t) {
                            tile_cnt[t] = parts[t].size();
                            tile_phys[t] = tile_base + tile_cum[t];
                            tile_cum[t + 1] = tile_cum[t] + tile_cnt[t];
                        }
                        tile_phys_end = tile_base + tile_cum[nt];
                        tile_direct = false;
                        tile_extra = tile_cum[nt];
                    }
                    const double t_par1 = prof ? prof_now_ms() : 0.0;
                    tile_parts_used = nt;
                    if (prof) { dbg_par_emit_ = t_par1 - t_par0; dbg_par_merge_ = 0.0; }
                } else {
                    for (const auto& c : cands) {
                        for (size_t k = c.hi; k-- > c.lo;) {
                            emit_tile(k);
                            if (budget_blocked) break;
                        }
                        if (budget_blocked) break;
                    }
                }
                }   // if (!cache_used)
            }
        } else {
            for (size_t k = end; k-- > start && !budget_blocked && !tiles_off;) {
                emit_tile(k);
            }
        }
}

// build_decos —— 旧 render.inl 2434-3209,3212-3469
void D3D12Renderer::build_decos(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud) {
    auto& N = c.N;
    auto& blocks_ok = c.blocks_ok;
    auto& budget_blocked = c.budget_blocked;
    auto& cache_total = c.cache_total;
    auto& cache_used = c.cache_used;
    auto& cam_x = c.cam_x;
    auto& cam_y = c.cam_y;
    auto& cull_hx = c.cull_hx;
    auto& cull_hy = c.cull_hy;
    auto& cull_r = c.cull_r;
    auto& dbg_est = c.dbg_est;
    auto& end = c.end;
    auto& frame_idx = c.frame_idx;
    auto& inst_before = c.inst_before;
    auto& mid_defer = c.mid_defer;
    auto& n_tiles = c.n_tiles;
    auto& nblk = c.nblk;
    auto& overview_on = c.overview_on;
    auto& path_order_ok = c.path_order_ok;
    auto& prof = c.prof;
    auto& px_per_unit = c.px_per_unit;
    auto& rot_rad = c.rot_rad;
    auto& start = c.start;
    auto& t_bar = c.t_bar;
    auto& t_c1 = c.t_c1;
    auto& t_c2 = c.t_c2;
    auto& t_clears = c.t_clears;
    auto& t_fence = c.t_fence;
    auto& t_hE = c.t_hE;
    auto& t_prevfx = c.t_prevfx;
    auto& t_reset = c.t_reset;
    auto& t_scan = c.t_scan;
    auto& t_seg_bodies = c.t_seg_bodies;
    auto& t_seg_tiles = c.t_seg_tiles;
    auto& t_sort = c.t_sort;
    auto& t_vfx = c.t_vfx;
    auto& tex_tiles_end = c.tex_tiles_end;
    auto& tile_base = c.tile_base;
    auto& tile_budget = c.tile_budget;
    auto& tile_extra = c.tile_extra;
    auto& tile_phys_end = c.tile_phys_end;
    auto& tile_span = c.tile_span;
    auto& tiles_off = c.tiles_off;
    auto& trail_begin = c.trail_begin;
    auto& units_half_h = c.units_half_h;
    auto& units_half_w = c.units_half_w;
    auto& g_lit_glow_draws = c.g_lit_glow_draws;


        // 砖块实例到此为止（后面接拖尾/行星等，仍用默认砖面贴图）
        tex_tiles_end = instances_.size();

        // 中旋砖最后追加：保证它在同位置的邻砖之上完整可见
        if (!mid_defer.empty()) {
            instances_.insert(instances_.end(), mid_defer.begin(), mid_defer.end());
        }

        // HORB0075：Hold 摆线丝带顶点生成（ADOFAI/HoldShader + scrHoldRenderer.cs）
        if (!tiles_off && builtin_sprites_[BS_HOLD_TEX].res && n_tiles >= 2) {
            const int64_t now_ns = static_cast<int64_t>(hud.time_sec * 1e9);
            const size_t h_lo = (n_tiles <= 2048) ? 0 : start;
            const size_t h_hi = (n_tiles <= 2048) ? (n_tiles - 1) : std::min(end, n_tiles - 1);
            auto wrap360_d = [](double d) {
                double r = std::fmod(d, 360.0);
                return (r < 0.0) ? (r + 360.0) : r;
            };
            auto live_tile_state = [&](size_t ti, double& ox, double& oy, float& osc, float& oop) {
                const Tile& tt = chart.tiles[ti];
                ox = tt.x; oy = tt.y; osc = tt.scale; oop = tt.opacity;
                uint32_t tc = tt.track_color;
                uint8_t ts = tt.track_style;
                float tg = 1.0f; bool vr = false;
                apply_tile_vfx(vfx_, static_cast<int32_t>(ti), ox, oy, osc, oop, tc, ts, &tg, &vr);
            };
            for (size_t idx = h_lo; idx < h_hi; ++idx) {
                const Tile& st = chart.tiles[idx];
                if (st.hold_length < 0 || st.is_midspin) continue;
                const Tile& hd = chart.tiles[idx > 0 ? idx - 1 : 0];
                const Tile& tl = chart.tiles[idx + 1];

                double hx = 0, hy = 0, sx = 0, sy = 0, tx = 0, ty = 0;
                float hsc = 1.0f, ssc = 1.0f, tsc = 1.0f;
                float hop = 1.0f, sop = 1.0f, top = 1.0f;
                live_tile_state(idx > 0 ? idx - 1 : 0, hx, hy, hsc, hop);
                live_tile_state(idx, sx, sy, ssc, sop);
                live_tile_state(idx + 1, tx, ty, tsc, top);
                if ((hop <= 0.001f || hsc <= 0.001f) && (top <= 0.001f || tsc <= 0.001f)) continue;

                const double min_x = std::min({hx, sx, tx}) - 2.0;
                const double max_x = std::max({hx, sx, tx}) + 2.0;
                const double min_y = std::min({hy, sy, ty}) - 2.0;
                const double max_y = std::max({hy, sy, ty}) + 2.0;
                if (max_x < cam_x - cull_hx || min_x > cam_x + cull_hx ||
                    max_y < cam_y - cull_hy || min_y > cam_y + cull_hy) continue;

                const double exit_deg = static_cast<double>(st.angle_deg);
                const double exit_rad = exit_deg * (PI / 180.0);
                const double entry_deg = (idx > 0) ? wrap360_d(static_cast<double>(hd.angle_deg) + 180.0) : 180.0;
                const double entry_rad = entry_deg * (PI / 180.0);
                const double dir_chir = (st.chir >= 0) ? -1.0 : 1.0;
                double ang_moved = (dir_chir < 0.0) ? wrap360_d(entry_deg - exit_deg) : wrap360_d(exit_deg - entry_deg);
                if (ang_moved < 1e-3) ang_moved = 360.0;
                const double total_deg = ang_moved + static_cast<double>(st.hold_length) * 360.0;
                const double angle_len = total_deg * (PI / 180.0);

                const int num_segs = std::clamp(static_cast<int>(std::floor(100.0 * total_deg / 360.0)), 4, 2400);
                const double end_cx = tx - std::cos(exit_rad);
                const double end_cy = ty - std::sin(exit_rad);

                const uint32_t voff = static_cast<uint32_t>(hold_verts_.size());
                const float kHalfHoldWidth = 0.5f * (0.4f / 1.5f); // HoldShader _HoldWidth=0.4 (1.5 world/tile)
                for (int s = 0; s <= num_segs; ++s) {
                    const double frac = static_cast<double>(s) / static_cast<double>(num_segs);
                    const double ang = entry_rad + dir_chir * angle_len * frac;
                    const double ca = std::cos(ang), sa = std::sin(ang);
                    const double cx = sx + (end_cx - sx) * frac;
                    const double cy = sy + (end_cy - sy) * frac;
                    const float hw = kHalfHoldWidth * (hsc + (tsc - hsc) * static_cast<float>(frac));
                    const float al = hop + (top - hop) * static_cast<float>(frac);
                    const float v_uv = static_cast<float>(s) / 100.0f;
                    hold_verts_.push_back({static_cast<float>(cx + (1.0 - hw) * ca), static_cast<float>(cy + (1.0 - hw) * sa), 0.0f, v_uv, al});
                    hold_verts_.push_back({static_cast<float>(cx + (1.0 + hw) * ca), static_cast<float>(cy + (1.0 + hw) * sa), 1.0f, v_uv, al});
                }

                float comp = 0.0f;
                if (now_ns >= tl.t_ns) comp = 1.0f;
                else if (now_ns > st.t_ns && tl.t_ns > st.t_ns) {
                    comp = static_cast<float>(static_cast<double>(now_ns - st.t_ns) / static_cast<double>(tl.t_ns - st.t_ns));
                }
                const bool orb_red = (st.pivot_parity == 1);
                const float fr = orb_red ? 1.0f : 0.0f;
                const float fg = 0.0f;
                const float fb = orb_red ? 0.0f : 1.0f;
                hold_draws_.push_back({voff, static_cast<uint32_t>((num_segs + 1) * 2), comp, static_cast<float>(angle_len), fr, fg, fb, 1.0f});

                // landingAnimation（showHoldTiming）：尾砖收缩白环（scrHoldRenderer.cs:350-380）
                if ((st.hold_flags & 1) != 0 && builtin_sprites_[BS_PLANET_RING].res && comp > 0.0f && comp < 1.0f) {
                    const float early_frac = static_cast<float>(std::min(1.0, (2.0 * PI) / std::max(angle_len, 1e-5)));
                    const float p = std::clamp(comp / early_frac - (1.0f / early_frac - 1.0f), 0.0f, 1.0f);
                    const float rad_tiles = (1.8f + (0.3f - 1.8f) * (p * p)) / 1.5f;
                    const float alp = 1.0f - (1.0f - p) * (1.0f - p);
                    const GpuTexture& rg = builtin_sprites_[BS_PLANET_RING];
                    world_sprites_.push_back({static_cast<int>(rg.srv_slot), static_cast<float>(tx), static_cast<float>(ty),
                                              rad_tiles, rad_tiles, 0.0f, 1.0f, 1.0f, 1.0f, alp, 0});
                }
            }
        }

        // 6.306：原版**终点门**（用户："我连终点砖影子都没看见呢"）。
        //   SRC: scrLevelMaker.cs:412 `scrFloor5.isportal = j == text.Length-1 && gameworld`
        //        scrLevelMaker.cs:552 另一分支同样 `isportal = true`
        //        scrFloor.cs:1523 SpawnPortalParticles() → Instantiate(gc.animatedPortalPrefab)
        //   一切数值都取**运行时 prefab 真值**（temp\beat10s_portal\portal.txt，由 Mod
        //   dumpportal=1 直接把末砖组件打出来，不靠截图量）：
        //     tileSize = 1.5000（世界单位/砖）
        //     portalGlow : sprite=tiles_portal_circle_new_outer 256² ppu=290
        //                  color=(0.584,0.211,0.877,1.0)  order=506  bounds=0.8828×0.8828
        //     portalParticles: order=507（粒子，暂不画）
        //     cap        : sprite=tiles_portal_cap_slight_glow 256² ppu=290
        //                  color=(0.960,0.960,0.960,1.0) order=508  bounds=0.8828×0.8828
        //     topGlow    : order=515（= 砖 505 + 10）⇒ 门在砖之上、点亮光晕之下
        //   半边长按 bound 算 0.8828/1.5/2 = 0.29427 砖 —— 这对 portalGlow 成立（它的
        //   texRect = 255.92/256，画面正好铺满 quad）。但 cap 是**紧致裁切**的贴图：
        //   spriteRect 256²（bound 0.8828 世界）而 m_RD.textureRect = 176.85×175.85，
        //   ppu 290 ⇒ 实际画面只有 176.85/290/1.5 = 0.40655 砖（=65 px 一档，与原版
        //   13.90 帧实测 cap 盘直径 65 px 吻合）。我们 assets 里那张 PNG 是已裁好的
        //   177×176，若按 0.29427 铺 quad 会把画面撑大 256/176.85 = 1.45 倍，白盘
        //   盖满紫环 → 所以 cap 半边长取 176.85/290/1.5/2 = 0.20327。
        //   （数值全部由 UnityPy 读 sprite 的 m_Rect / textureRect / ppu 得出，非截图试参）
        //   绘制顺序（6.473 修正）：以前这里 push 进 world_sprites_，而 world_sprites_ 是
        //   "所有砖之后"才有一次批量下发 ⇒ 终点门永远压在所有砖之上（用户："终点砖上的传送门
        //   绘制顺序怎么在最上面了"）。原版真值是 sortingOrder：
        //     末砖 = 5*(100 + N - (N-1)) = 505，portalGlow 506、粒子 507、cap 508（scrFloor.cs:1529-1533），
        //     而倒数第二块砖是 510 ⇒ 门只压在自己这块砖上，**被所有更早的砖盖住**。
        //   所以改走绘制顺序管理器（draw_order.h）：带 order 进 layer_sprites_，绘制时按
        //   order 二分找插入点、与砖实例流交替下发。顺序发射路径才有 inst_order_；
        //   并行/缓存路径下退回 world_sprites_（旧行为，不会更差）。
        order_stream_ok_ = path_order_ok && !cache_used && tile_extra == 0 &&
                           inst_order_.size() == instances_.size();
        const bool inst_order_ok = order_stream_ok_;
        if (EngineConfig::get().raw("HYPERORBIT_ORDERDBG")) {
            std::fprintf(stderr,
                         "[Order] ok=%d path=%d cache=%d extra=%zu inst=%zu ord=%zu portal=%zu layer=%zu\n",
                         inst_order_ok ? 1 : 0, path_order_ok ? 1 : 0, cache_used ? 1 : 0,
                         tile_extra, instances_.size(), inst_order_.size(), chart.tiles.size(),
                         layer_sprites_.size());
        }
        const int portal_base_ord =
            chart.tiles.empty() ? 0 : draw_order::floor_order(static_cast<int>(chart.tiles.size()) - 1,
                                                              static_cast<int>(chart.tiles.size()));
        if (!EngineConfig::get().raw("HYPERORBIT_NOPORTAL") && !chart.tiles.empty() &&
            builtin_sprites_[BS_PORTAL_CAP].res) {
            const float ex = static_cast<float>(chart.tiles.back().x);
            const float ey = static_cast<float>(chart.tiles.back().y);
            if (builtin_sprites_[BS_PORTAL_GLOW].res) {
                const GpuTexture& rg = builtin_sprites_[BS_PORTAL_GLOW];
                const BuiltinSpriteDraw gd{static_cast<int>(rg.srv_slot), ex, ey, 0.29427f, 0.29427f,
                                           0.0f, 0.584f, 0.211f, 0.877f, 1.0f, 0};
                if (inst_order_ok) layer_sprites_.push_back({portal_base_ord + draw_order::kPortalGlow, gd});
                else world_sprites_.push_back(gd);
            }
            if (builtin_sprites_[BS_PORTAL_PARTICLE].res &&
                chart.tiles.back().opacity >= 0.999f && chart.tiles.back().scale >= 0.999f) {
                const GpuTexture& pg = builtin_sprites_[BS_PORTAL_PARTICLE];
                constexpr int kPortalPtcCount = 500;
                constexpr float kLife = 2.0f;
                constexpr float kScaleToTile = 0.17f / 1.5f;
                constexpr float kVr = (-1.11f - 1.0f) * kScaleToTile;
                const double t_sim = std::max(0.0, hud.time_sec) + 1.0;
                auto h01 = [](uint32_t x) -> float {
                    x ^= x >> 16; x *= 0x7feb352du;
                    x ^= x >> 15; x *= 0x846ca68bu;
                    x ^= x >> 16;
                    return static_cast<float>(x & 0xFFFFFFu) / 16777216.0f;
                };
                for (int i = 0; i < kPortalPtcCount; ++i) {
                    const double phase = t_sim + static_cast<double>(i) * (static_cast<double>(kLife) / static_cast<double>(kPortalPtcCount));
                    const double cyc = std::floor(phase / static_cast<double>(kLife));
                    const float age = static_cast<float>(phase - cyc * static_cast<double>(kLife));
                    const uint32_t seed = static_cast<uint32_t>(i) * 747796405u +
                                          static_cast<uint32_t>(static_cast<int64_t>(cyc)) * 2891336453u;
                    const float r0 = (2.16f + 0.24f * h01(seed ^ 0x11u)) * kScaleToTile;
                    const float r = r0 + kVr * age;
                    if (r <= 0.01f) continue;
                    const float theta0 = 6.2831853f * h01(seed ^ 0x22u);
                    const float omega = -4.0f + 2.0f * h01(seed ^ 0x33u);
                    const float sz = (0.4f + 0.1f * h01(seed ^ 0x44u)) * kScaleToTile;
                    const float theta = theta0 + omega * age;
                    const float ct = std::cos(theta), st = std::sin(theta);
                    const float px = ex + r * ct;
                    const float py = ey + r * st;
                    const float vx = kVr * ct - r * omega * st;
                    const float vy = kVr * st + r * omega * ct;
                    const float rot = std::atan2(vy, vx);
                    const float u = age / kLife;
                    const float cm = 1.0f - 0.24f * u;
                    const float tri_a = (u < 0.512f) ? (u / 0.512f) : ((1.0f - u) / (1.0f - 0.512f));
                    const float pa = tri_a * 0.282f * 0.4667f;
                    const BuiltinSpriteDraw pd{static_cast<int>(pg.srv_slot), px, py,
                                               sz * 2.0f, sz * 0.5f, rot,
                                               0.584f * cm, 0.212f * cm, 0.878f * cm, pa, 0};
                    if (inst_order_ok) layer_sprites_.push_back({portal_base_ord + draw_order::kPortalParticles, pd});
                    else world_sprites_.push_back(pd);
                }
            }
            const GpuTexture& cg = builtin_sprites_[BS_PORTAL_CAP];
            const BuiltinSpriteDraw cd{static_cast<int>(cg.srv_slot), ex, ey, 0.20327f, 0.20327f,
                                       0.0f, 0.960f, 0.960f, 0.960f, 1.0f, 0};
            if (inst_order_ok) layer_sprites_.push_back({portal_base_ord + draw_order::kPortalCap, cd});
            else world_sprites_.push_back(cd);
        }
        // 单线程原地发射（tile_extra == 0）时砖块实例就躺在 instances_ 里，
        // 槽位映射必须是恒等（tile_phys_end == tile_base）。以前这里没归位，
        // tile_phys_end 还留着初始 0，于是尾巴整体往前偏一格：
        //   draw_inst_slots(tile_phys_end + (e - tt), s1 - e) = (e - 1, s1 - e)
        // 中间项会被相邻区间重复画一次（看不出来），但**每帧最后一条实例永远画不出来**。
        // HUD 里最后压的那条实例正是 Total 数字的"本体"，于是最后一位只剩黑色阴影。
        if (tile_extra == 0 && tile_phys_end < tile_base) tile_phys_end = tile_base;
        tile_span = tile_phys_end - tile_base;

        const size_t tiles_out = cache_used
                                     ? cache_total
                                     : static_cast<size_t>(instances_.size() - inst_before) + tile_extra;
        dbg_tiles_ = tiles_out;
        // 记下“真正需要多少实例”，下一帧用它判断预算够不够（真被挡下过就记成超预算）
        last_tile_need_ = dbg_tiles_ + (budget_blocked ? 8192 : 0);
        dbg_full_ = budget_blocked;
        dbg_ov_ = overview_on;        // On-tile event icons (prefer original ADOFAI sprites, fallback to SDF)
        if (EngineConfig::get().raw("HYPERORBIT_DBG2")) {
            std::fprintf(stderr,
                         "[Tiles] ppu=%.2f half_w=%.1f half_h=%.1f cull_r=%.1f budget=%zu est=%zu drawn=%lld scanned=%lld blocks_hit=%lld blocks_skip=%lld ov=%d ovwant=%d blk=%d (%zu/%zu %zu) cache=%d/%zu\n",
                         px_per_unit, units_half_w, units_half_h, cull_r, tile_budget, dbg_est,
                         static_cast<long long>(tiles_out),
                         g_prof.counters[0], g_prof.counters[2], g_prof.counters[3],
                         overview_on ? 1 : 0, overview_wanted_ ? 1 : 0,
                         blocks_ok ? 1 : 0, chart.tile_blocks.size(), chart.tile_blocks2.size(), nblk,
                         cache_used ? 1 : 0, cache_total);
        }
        if (prof) {
            g_prof.counters[1] += static_cast<long long>(tiles_out);
        }
        const double t_tileloop = prof ? prof_now_ms() : 0.0;
        // Orbit ring
        t_seg_tiles = prof ? prof_now_ms() : 0.0;
        if (prof && EngineConfig::get().raw("HYPERORBIT_DBG2")) {
            std::fprintf(stderr,
                         "[Tiles]  seg total=%.2f reset=%.2f pre=%.2f vfx=%.2f loop=%.2f icons=%.2f par=%d emit=%.2f merge=%.2f scan=%.2f sort=%.2f\n",
                         t_seg_tiles - t_fence, t_reset - t_fence, t_prevfx - t_clears,
                         t_vfx - t_prevfx, t_tileloop - t_vfx, t_seg_tiles - t_tileloop, dbg_par_,
                         dbg_par_emit_, dbg_par_merge_, t_scan, t_sort);
        }
        if (prof) {
            g_prof.last_t = hud.time_sec;
            g_prof.seg_reset += t_reset - t_fence;
            g_prof.seg_barrier += t_bar - t_reset;
            g_prof.seg_clears += t_c1 - t_bar;
            g_prof.seg_c2 += t_c2 - t_c1;
            g_prof.seg_c3 += t_clears - t_c2;
            g_prof.seg_pre += t_prevfx - t_clears;
            g_prof.seg_vfx += t_vfx - t_prevfx;
            g_prof.seg_scan += t_scan;
            g_prof.seg_sort += t_sort;
            g_prof.seg_pemit += dbg_par_emit_;
            {
                const double dv = t_vfx - t_prevfx;
                if (dv > g_prof.vfx_max) g_prof.vfx_max = dv;
                if (dv > 0.15) g_prof.vfx_slow++;
            }
            g_prof.seg_tileloop += t_tileloop - t_vfx;
            g_prof.seg_icons += t_seg_tiles - t_tileloop;
        }
        const bool planet_old = EngineConfig::get().raw("HYPERORBIT_PLANETOLD") != nullptr;
        // HYPERORBIT_NOPLANET=1：整颗行星与拖尾都不画（对拍时排除行星，只看砖/装饰层）
        const bool no_planet = EngineConfig::get().raw("HYPERORBIT_NOPLANET") != nullptr;
        const float orb_r = vfx_.orbit_radius;

        // 原版 scrRing（temp\adofai_src\scrRing.cs）：每颗行星自己带一圈 LineRenderer 细虚线环
        // （white-ring.png，24 段、gap 0.4），颜色 = 该行星颜色，alpha = 1 × 0.4。
        // 它不是画在双星枢轴上的实心圆 —— 旧的枢轴环整段删掉，改到 add_planet 里逐行星画。

        // 原版行星 = tex_planetRed/Blue 本体贴图 + glow.png 光晕 + 上面那圈同色虚线环
        // 尺寸按 deg0_rc 逐像素实测（1080p、1 砖 = 162 px）：本体直径 0.506 砖（82 px）、虚线环半径 0.772 砖（125 px）
        auto add_planet = [&](double px, double py, float pscale, float r, float g, float b, int tex_bs,
                              int ring_idx = -1) {
            if (no_planet) return;
            const float body_r = 0.3867f * pscale;
            if (planet_old) {
                if (builtin_sprites_[BS_PLANET].res) {
                    const GpuTexture& pg = builtin_sprites_[BS_PLANET];
                    float fpx = static_cast<float>(px);
                    float fpy = static_cast<float>(py);
                    if (vfx_.bloom_intensity > 0.05f) {
                        float ba = std::clamp(vfx_.bloom_intensity * 0.22f, 0.0f, 0.55f);
                        overlay_sprites_.push_back({
                            static_cast<int>(pg.srv_slot), fpx, fpy, 0.78f * pscale, 0.78f * pscale, 0.0f,
                            std::min(1.0f, r * 0.6f + vfx_.bloom_color[0] * 0.4f),
                            std::min(1.0f, g * 0.6f + vfx_.bloom_color[1] * 0.4f),
                            std::min(1.0f, b * 0.6f + vfx_.bloom_color[2] * 0.4f), ba, 1
                        });
                    }
                    overlay_sprites_.push_back({static_cast<int>(pg.srv_slot), fpx, fpy, 0.44f * pscale, 0.44f * pscale, 0.0f, r, g, b, 1.0f, 1});
                    overlay_sprites_.push_back({static_cast<int>(pg.srv_slot), fpx, fpy, 0.24f * pscale, 0.24f * pscale, 0.0f,
                                              std::min(1.0f, r * 0.45f + 0.55f),
                                              std::min(1.0f, g * 0.45f + 0.55f),
                                              std::min(1.0f, b * 0.45f + 0.55f), 0.65f, 1});
                    return;
                }
            } else if (builtin_sprites_[BS_PLANET_BODY].res && tex_bs < 0) {
                const GpuTexture& bg = builtin_sprites_[BS_PLANET_BODY];
                // 原版预制体：SpriteRenderer size = 0.7733 砖（直径），world sprite 路径要再乘 0.5
                float hs = 0.5f * body_r;
                overlay_sprites_.push_back({
                    static_cast<int>(bg.srv_slot),
                    static_cast<float>(px), static_cast<float>(py),
                    hs, hs, 0.0f, r, g, b, 1.0f, 0
                });
                return;
            }
            // 虚线轨道环（scrRing）：6.292 按源码重写。
            //   SRC: scrRing.cs UpdateScale —— `localScale = scalePercent * targetScale / planet.scale`，
            //        targetScale = scrController.tileSize（Switch(chosen) 里乘 currfloor.radiusScale），
            //        即**环的半径就是一块砖的尺寸 = 场上两颗球的间距**（不是固定 0.679 砖）。
            //   SRC: scrRing.cs Switch —— chosen ? 1 : 0，DOTween 线性 0.1 s；未 chosen 会缩到 0（消失）。
            //   ⇒ 站在砖上的那颗行星展开虚线圈，另一颗用 0.1 s 缩掉。
            if (builtin_sprites_[BS_PLANET_RING].res && ring_idx >= 0) {
                const float pct = (ring_idx < 3) ? ring_scale_[ring_idx] : 0.0f;
                if (pct > 0.01f) {
                    const GpuTexture& rg = builtin_sprites_[BS_PLANET_RING];
                    // 贴图里头 dash 环半径 217 / 半幅 223，故 ×(223/217) 后屏幕半径 = orbit_radius（实测原版 162 px、砖距 163 px）。
                    const float rh = static_cast<float>(vfx_.orbit_radius) * pct * (223.0f / 217.0f);
                    world_sprites_.push_back({
                        static_cast<int>(rg.srv_slot),
                        static_cast<float>(px), static_cast<float>(py),
                        rh, rh, static_cast<float>(-ring_rot_deg_ * (PI / 180.0)), r, g, b, 0.34f, 0
                    });
                }
            }
            // glow.png 光晕（原版 PlanetRenderer.glow，按行星色着色）。
            // 必须走 world_sprites_：overlay 批次会按贴图槽排序，光晕一旦排到本体之上就会把球洗白。
            if (builtin_sprites_[BS_PLANET_GLOW].res) {
                const GpuTexture& gg = builtin_sprites_[BS_PLANET_GLOW];
                const float gh = 0.6600f * pscale;   // 2.2 * 0.5 * 0.9 / 1.5 = 0.6600（与 Planet 预制体 / AddObject-Planet 同口径）
                world_sprites_.push_back({
                    static_cast<int>(gg.srv_slot),
                    static_cast<float>(px), static_cast<float>(py),
                    gh, gh, 0.0f, r, g, b, 0.45f, 1
                });
            }
            // 本体：原版 11 帧横排图集（PlanetSprite.cs:84 `_Frame = unscaledTime * 12 % 11`）
            if (tex_bs >= 0 && builtin_sprites_[tex_bs].res) {
                const GpuTexture& pg = builtin_sprites_[tex_bs];
                const float hs = 0.253f * pscale;
                const bool is_shaded = (tex_bs == BS_PLANET_RED || tex_bs == BS_PLANET_BLUE);
                const float p_unshade = is_shaded ? (1.0f / 0.70f) : 1.0f;
                const float pr = (tex_bs == BS_OBJ_PLANET_W) ? r : p_unshade;
                const float pgc = (tex_bs == BS_OBJ_PLANET_W) ? g : p_unshade;
                const float pb = (tex_bs == BS_OBJ_PLANET_W) ? b : p_unshade;
                float tile_u = 1.0f, uv_ox = 0.0f;
                if (pg.orig_w >= 512) {
                    const int pframe = static_cast<int>(std::floor(std::fmod(std::max(0.0, hud.time_sec) * 12.0, 11.0)));
                    tile_u = 93.0f / static_cast<float>(pg.orig_w);
                    uv_ox = static_cast<float>(pframe) * tile_u;
                }
                overlay_sprites_.push_back({
                    static_cast<int>(pg.srv_slot),
                    static_cast<float>(px), static_cast<float>(py),
                    hs, hs, 0.0f, pr, pgc, pb, 1.0f, 0, tile_u, uv_ox
                });
                return;
            }
            InstanceData p{};
            p.x = static_cast<float>(px);
            p.y = static_cast<float>(py);
            p.half_w = body_r;
            p.half_h = body_r;
            p.shape_type = 1.0f;
            p.corner_r = body_r;
            p.r = r; p.g = g; p.b = b; p.a = 1.0f;
            instances_.push_back(p);
        };

        bool swap = (ap.pivot_parity == 1);
        // 6.292：scrRing 状态推进（源码口径见 renderer.h 的 ring_scale_ 注释）
        //   scalePercent 0.1 s 线性补间、整圈 30°/s 自转；chosen = 站砖那颗。
        {
            const double dt_ring = (last_ring_time_ < 0.0)
                                       ? 0.0
                                       : std::clamp(hud.time_sec - last_ring_time_, -0.5, 0.25);
            last_ring_time_ = hud.time_sec;
            const bool cw = (ap.bpm >= 0.0);
            if (dt_ring > 0.0 && !hud.paused) ring_rot_deg_ += (cw ? 1.0 : -1.0) * dt_ring * 30.0;
            const float tgt[3] = {swap ? 0.0f : 1.0f, swap ? 1.0f : 0.0f, 0.0f};
            if (dt_ring < 0.0) {                       // 拖进度条/seek：直接归位，不做补间穿越
                ring_scale_[0] = tgt[0];
                ring_scale_[1] = tgt[1];
                ring_scale_[2] = 0.0f;
            } else if (dt_ring > 0.0 && !hud.paused) {
                const float step = static_cast<float>(dt_ring / 0.1);   // DOTween 0.1 s 线性
                for (int k = 0; k < 3; ++k) {
                    float& v = ring_scale_[k];
                    v = (v < tgt[k]) ? std::min(tgt[k], v + step) : std::max(tgt[k], v - step);
                }
            }
        }
        // HORB0077：行星角（含 SetPlanetRotation 的位移缓动）全在 eval_autoplay 里算完，这里不再叠加偏置。
        const double orbit_deg_draw = ap.orbit_deg;
        double rad = orbit_deg_draw * (PI / 180.0);
        double ox_orb = ap.orbit_cx + std::cos(rad) * vfx_.orbit_radius;
        double oy_orb = ap.orbit_cy + std::sin(rad) * vfx_.orbit_radius;

        const double fire_x = swap ? ox_orb : ap.pivot_x;
        const double fire_y = swap ? oy_orb : ap.pivot_y;
        const double ice_x  = swap ? ap.pivot_x : ox_orb;
        const double ice_y  = swap ? ap.pivot_y : oy_orb;
        double rad3 = (orbit_deg_draw + (ap.bpm >= 0.0 ? 120.0 : -120.0)) * (PI / 180.0);
        double grn_x = ap.orbit_cx + std::cos(rad3) * vfx_.orbit_radius;
        double grn_y = ap.orbit_cy + std::sin(rad3) * vfx_.orbit_radius;
        if (EngineConfig::get().raw("HYPERORBIT_PLANETDBG")) {
            std::fprintf(stderr, "[Planet] t=%.4f tile=%zu par=%d piv=(%.4f,%.4f) deg=%.2f fire=(%.4f,%.4f)\n",
                         hud.time_sec, ap.cur_tile, ap.pivot_parity, ap.pivot_x, ap.pivot_y,
                         ap.orbit_deg, fire_x, fire_y);
        }

        // Update planet motion trails
        if (hud.time_sec < last_trail_time_) {
            for (int p = 0; p < 3; ++p) trails_[p].clear();
            last_trail_tile_ = ap.cur_tile;
            feedback_valid_ = false;
        }
        if (no_planet) {
            // NOPLANET 时连拖尾一起清掉：否则本体虽隐藏，1 s 生命期的拖尾残影还在场
            for (int p = 0; p < 3; ++p) trails_[p].clear();
        }
        last_trail_time_ = hud.time_sec;

        constexpr double trail_life = 1.0;
        if (!hud.paused && !no_planet) {
            auto push_trail = [&](int p, double px, double py, double t_sec) {
                auto& tr = trails_[p];
                if (!tr.empty()) {
                    double dx = px - tr.back().x;
                    double dy = py - tr.back().y;
                    double dist = std::hypot(dx, dy);
                    if (dist > 3.5) {
                        // PositionTrack jump: push new point without clearing history or bridging across the gap
                        tr.push_back({static_cast<float>(px), static_cast<float>(py), t_sec});
                    } else if (dist >= 0.025) {
                        if (dist > 0.14) {
                            int steps = std::min(3, static_cast<int>(dist / 0.10));
                            double t0 = tr.back().time_sec;
                            float x0 = tr.back().x, y0 = tr.back().y;
                            for (int s = 1; s <= steps; ++s) {
                                double f = static_cast<double>(s) / static_cast<double>(steps + 1);
                                tr.push_back({
                                    static_cast<float>(x0 + dx * f),
                                    static_cast<float>(y0 + dy * f),
                                    t0 + (t_sec - t0) * f
                                });
                            }
                        }
                        tr.push_back({static_cast<float>(px), static_cast<float>(py), t_sec});
                    }
                } else {
                    tr.push_back({static_cast<float>(px), static_cast<float>(py), t_sec});
                }
            };

            if (ap.cur_tile > last_trail_tile_ + 1 && ap.cur_tile < N) {
                size_t span = ap.cur_tile - last_trail_tile_ - 1;
                size_t samples = std::min<size_t>(span, 64);
                for (size_t s = 1; s <= samples; ++s) {
                    size_t k = last_trail_tile_ + (span * s) / (samples + 1);
                    if (k >= N) break;
                    const Tile& tk = chart.tiles[k];
                    if (tk.is_midspin) continue;
                    double kt = static_cast<double>(tk.t_ns) / 1e9;
                    int piv = tk.pivot_parity & 1;
                    int orb = piv ^ 1;
                    push_trail(piv, tk.x, tk.y, kt);
                    double krad = tk.angle_deg * (PI / 180.0);
                    push_trail(orb, tk.x + std::cos(krad), tk.y + std::sin(krad), kt);
                }
            }

            push_trail(0, fire_x, fire_y, hud.time_sec);
            push_trail(1, ice_x, ice_y, hud.time_sec);
            if (ap.planets == 3) {
                push_trail(2, grn_x, grn_y, hud.time_sec);
            } else {
                trails_[2].clear();
            }

            for (int p = 0; p < 3; ++p) {
                auto& tr = trails_[p];
                while (!tr.empty() && (hud.time_sec - tr.front().time_sec) > trail_life) {
                    tr.pop_front();
                }
            }
            last_trail_tile_ = ap.cur_tile;
        }

        const float trail_cols[3][3] = {
            {1.00f, 0.18f, 0.05f},
            {0.11f, 0.19f, 1.00f},
            {0.10f, 0.90f, 0.15f},
        };
        // 6.302：砖体发光盘在这里统一入队 —— 此刻 instances_ 里砖块已经全部发完，
        //   位置取 instances_.size() 就落在"最后一块砖之后、第一条拖尾之前"，
        //   即原版的 topGlow（砖 +10）层级：压砖、不压行星。
        //   砖缓存路径（远景砖海）下砖是 draw_cached_tiles 现画的，改走 world_sprites_
        //   （它在砖块那一段之后、拖尾之前批量下发），顺序同样是"砖 → 发光 → 拖尾/行星"。
        if (!g_lit_glow_draws.empty()) {
            if (order_stream_ok_) {
                // 6.473：按原版 sortingOrder = 所属砖 + 10 入飘层（scrFloor.cs:1775）。
                //   以前一律钉在 instances_.size()（= 所有砖之上），在砖序里其实是"最前那块砖
                //   的 +10"，会给谱头的发光盘压住更早的砖；现在按真值插。
                for (const auto& g : g_lit_glow_draws) {
                    layer_sprites_.push_back(
                        {draw_order::floor_order(static_cast<int>(g.first), static_cast<int>(n_tiles)) +
                             draw_order::kTopGlow,
                         g.second});
                }
            } else {
                for (const auto& g : g_lit_glow_draws) world_sprites_.push_back(g.second);
            }
            g_lit_glow_draws.clear();
        }

        // 踩上末砖（isportal / levelnumber=EndOfLevel）的那一帧，行星就被"收进洞"：
        //   scrPlanet.cs:1151  `if (floor.isportal) controller.OnLandOnPortal(movingToNext, ...)`
        //   scrController.cs:1913 OnLandOnPortal → 玩家从 planetarySystem 里被摘掉
        //   （item.planetarySystem.chosenPlanet = ...SwitchChosen(null)），行星渲染直接消失。
        // 取证（temp\beat10s_end 25 帧，蓝/红像素计数）：12.93 红球还有 3255 px，
        // 13.00（正好是末砖 entryTime）起红蓝全 0 px，一直到 14.20 都是 0。
        // 判据用 ap.cur_tile == 最后一块（=踩上末砖的那一帧），不要用 hud.time_sec
        //   ——那一路是"歌曲时间"，和 tiles[].t_ns（wall 时间）不是同一基准，
        //   实测用它 13.90 判不出来（9.9 s vs 13.0 s），行星照样画在门上。
        // 行星消失后拖尾也一起收（原版画面里 13.00 起连拖尾像素都是 0）。
        // 6.309（用户要求）：走到传送门**不消失行星/拖尾**。
        // 源码依据：scrController.cs:1913 OnLandOnPortal 里只做 scrFlash.Flash(white,0.4) 与 ChangeState(Won)，
        //   没有对 scrPlanet 做 SetActive(false)/隐藏；全工程搜不到 "行星隐藏" 的调用点。
        // 旧行为（6.306 起默认、按 beat10s 原版帧 13.0 之后无蓝像素推的）保留成开关 HYPERORBIT_PORTALEXIT=1。
        const bool entered_portal = EngineConfig::get().raw("HYPERORBIT_PORTALEXIT") && n_tiles > 0 &&
                                    ap.cur_tile + 1 >= n_tiles;
        trail_begin = instances_.size();
        for (int p = 0; p < (no_planet || entered_portal ? 0 : 3); ++p) {
            for (const auto& pt : trails_[p]) {
                if (instances_.size() + tile_span + 4096 >= inst_cap_) break;
                if (std::abs(pt.x - cam.world_x) > cull_r || std::abs(pt.y - cam.world_y) > cull_r) continue;
                double age = std::max(0.0, hud.time_sec - pt.time_sec);
                double life = std::clamp(1.0 - age / trail_life, 0.0, 1.0);
                if (life <= 0.02) continue;
                float r_core = 0.13f * (0.20f + 0.80f * static_cast<float>(life));
                InstanceData td{};
                td.x = pt.x;
                td.y = pt.y;
                td.half_w = r_core * 1.9f;
                td.half_h = r_core * 1.9f;
                td.shape_type = 1.0f;
                td.corner_r = r_core;
                td.r = trail_cols[p][0];
                td.g = trail_cols[p][1];
                td.b = trail_cols[p][2];
                td.a = 0.50f * static_cast<float>(life * life);
                instances_.push_back(td);
            }
        }

        if (!entered_portal) {
            add_planet(fire_x, fire_y, vfx_.planet_scale[0], 1.00f, 0.00f, 0.00f, BS_OBJ_PLANET_R, 0);
            add_planet(ice_x, ice_y, vfx_.planet_scale[1], 0.00f, 0.00f, 1.00f, BS_OBJ_PLANET_B, 1);
            if (ap.planets == 3) {
                add_planet(grn_x, grn_y, vfx_.planet_scale[2], 0.10f, 0.90f, 0.15f, BS_OBJ_PLANET_W, 2);
            }
        }

        // On-tile floating "完美!" judgment popups（无内置限流：越过几块砖就弹几个）
        // 调试开关：HYPERORBIT_NOPOPUP=1 全关判定弹字（截图看砖形时用）
        // show_hud=0（--render RNOHUD=1、--snap 未开 SNAPHUD、F3 隐藏）时也不画：
        // 弹字属于判定 HUD，原版无 HUD 录屏里没有它；留着会污染对比视频的像素统计。
        // 实测：84.0 一帧我们堆了 30+ 个「完美！/太慢！/失误……」，原版同帧 0 个。
        static const bool popup_cull0 = EngineConfig::get().raw("HYPERORBIT_POPUP_CULL0") != nullptr;
        static const bool popup_old = EngineConfig::get().raw("HYPERORBIT_POPUP_OLD") != nullptr;
        static const bool pgdbg = EngineConfig::get().raw("HYPERORBIT_PGDBG") != nullptr;
        // 跳转判定：只看 seek_epoch 变没变（方向键 ±5s / R 重播会让它自增）。
        // 不再用"一帧跨 >64 块"猜：10fps × 100000BPM 一帧就是 166 块，那种猜法会把正常播放全丢掉（T19）。
        const bool seek_frame = (hud.seek_epoch != last_seek_epoch_);
        last_seek_epoch_ = hud.seek_epoch;
        const bool no_popup = (EngineConfig::get().raw("HYPERORBIT_NOPOPUP") != nullptr) || !hud.show_hud;
        if (no_popup || hud.time_sec < last_judge_time_ - 0.05 || ap.cur_tile < last_judge_tile_) {
            popup_clear();
            last_judge_tile_ = ap.cur_tile;
            last_judge_time_ = hud.time_sec;
        }
        if (!no_popup && !hud.paused && ap.cur_tile > last_judge_tile_ && ap.cur_tile < N) {
            size_t lo = last_judge_tile_ + 1;
            size_t hi = ap.cur_tile;
            if (hi >= lo) {
                if (hi >= N) hi = N - 1;
                // 只防御"跳转/拖进度条"造成的病态跨度（一次跨几百万砖），正常播放不受影响
                constexpr size_t kMaxSpawnPerFrame = 262144;
                if (hi - lo + 1 > kMaxSpawnPerFrame) lo = hi + 1 - kMaxSpawnPerFrame;
                // 一帧跨几十万块只可能是跳转（这里只防御 seek_epoch 没覆盖到的病态跨度），
                // 正常播放哪怕 10fps × 100000BPM（一帧 166 块）也照实计入。
                const bool count_this_frame = !seek_frame && (hi - lo + 1) <= 20000;
                int gh[5] = {0, 0, 0, 0, 0};
                double dt_ms = 0.0;
                for (size_t k = lo; k <= hi; ++k) {
                    const Tile& jt = chart.tiles[k];
                    if (k > 0 && chart.tiles[k - 1].is_midspin) continue; // 中旋后 0 时长自动补击不弹判定字
                    // Hide.hideJudgment：这块砖不弹判定字
                    if (!chart.hide_judge_floors.empty() &&
                        std::binary_search(chart.hide_judge_floors.begin(), chart.hide_judge_floors.end(),
                                           static_cast<int32_t>(k))) continue;
                    popup_x_.push_back(static_cast<float>(jt.x));
                    popup_y_.push_back(static_cast<float>(jt.y));
                    popup_t_.push_back(hud.time_sec);
                    const double song_pitch = std::max(0.1, static_cast<double>(chart.settings.song_pitch));
                    const uint8_t gr = judge_grade_for(jt, hud.time_sec, song_pitch, &dt_ms);
                    popup_g_.push_back(gr);
                    if (count_this_frame) {
                        judge_count_[gr]++;
                        // 顶部 Timing Scale 那 9 个计数（TooEarly…Perfect…TooLate）跟判定同源
                        // 原版这里就是 9 个 margin 的直方图；我们之前两边写死 "0"，所以永远"周围 0 计数"。
                        margin_count_[margin_index(dt_ms, jt, song_pitch)]++;
                    }
                    if (pgdbg) gh[gr]++;
                    if (popup_old) {   // 只为 A/B 参照维护一份 deque，默认不开
                        judge_popups_.push_back({static_cast<float>(jt.x), static_cast<float>(jt.y), hud.time_sec});
                    }
                }
                if (pgdbg) {
                    const double d0 = (hud.time_sec - static_cast<double>(chart.tiles[lo].t_ns) * 1e-9) * 1000.0;
                    const double dN = (hud.time_sec - static_cast<double>(chart.tiles[hi].t_ns) * 1e-9) * 1000.0;
                    std::fprintf(stderr, "[PG] t=%.3f n=%zu xp=%d p=%d gr=%d gd=%d m=%d dtlo=%.1f dthi=%.1f\n",
                                 hud.time_sec, hi - lo + 1, gh[0], gh[1], gh[2], gh[3], gh[4], d0, dN);
                }
            }
            last_judge_tile_ = ap.cur_tile;
            last_judge_time_ = hud.time_sec;
            if (hi >= lo) last_grade_ = popup_g_.empty() ? 0 : popup_g_.back();
        }
        constexpr double kJudgeLife = 0.55;
        while (popup_x_.size() > popup_head_ && (hud.time_sec - popup_t_[popup_head_]) > kJudgeLife) {
            ++popup_head_;
        }
        while (popup_old && !judge_popups_.empty() && (hud.time_sec - judge_popups_.front().time_sec) > kJudgeLife) {
            judge_popups_.pop_front();
        }
        // 过期的都堆在数组头部，攒到一半就整体前移一次（每帧 8000 条，纯 push 会让数组一直涨）。
        // 只挪数据、不改数值，弹字的先后顺序不受影响。
        if (popup_head_ >= 65536 && popup_head_ * 2 >= popup_x_.size()) {
            const size_t keep = popup_x_.size() - popup_head_;
            if (keep > 0) {
                std::memmove(popup_x_.data(), popup_x_.data() + popup_head_, keep * sizeof(float));
                std::memmove(popup_y_.data(), popup_y_.data() + popup_head_, keep * sizeof(float));
                std::memmove(popup_t_.data(), popup_t_.data() + popup_head_, keep * sizeof(double));
                std::memmove(popup_g_.data(), popup_g_.data() + popup_head_, keep * sizeof(uint8_t));
            }
            popup_x_.resize(keep);
            popup_y_.resize(keep);
            popup_t_.resize(keep);
            popup_g_.resize(keep);
            popup_head_ = 0;
        }

        t_seg_bodies = prof ? prof_now_ms() : 0.0;
        auto draw_cjk16 = [&](float cx, float cy, float sz, const uint16_t rows[16],
                              float r, float g, float b, float a) {
            auto emit_half = [&](float hx, float hy, int row_off, float cr, float cg, float cb, float ca) {
                if (popup_instances_.size() >= popup_cap_) return;
                uint32_t w0 = static_cast<uint32_t>(rows[row_off + 0]) | (static_cast<uint32_t>(rows[row_off + 1]) << 16);
                uint32_t w1 = static_cast<uint32_t>(rows[row_off + 2]) | (static_cast<uint32_t>(rows[row_off + 3]) << 16);
                uint32_t w2 = static_cast<uint32_t>(rows[row_off + 4]) | (static_cast<uint32_t>(rows[row_off + 5]) << 16);
                uint32_t w3 = static_cast<uint32_t>(rows[row_off + 6]) | (static_cast<uint32_t>(rows[row_off + 7]) << 16);
                InstanceData inst{};
                inst.x = hx;
                inst.y = hy;
                inst.half_w = sz * 0.5f;
                inst.half_h = sz * 0.25f;
                inst.shape_type = 6.0f;
                inst.r = cr; inst.g = cg; inst.b = cb; inst.a = ca;
                std::memcpy(&inst.br, &w0, sizeof(uint32_t));
                std::memcpy(&inst.bg, &w1, sizeof(uint32_t));
                std::memcpy(&inst.bb, &w2, sizeof(uint32_t));
                std::memcpy(&inst.ba, &w3, sizeof(uint32_t));
                popup_instances_.push_back(inst);
            };
            emit_half(cx + 1.5f, cy - sz * 0.25f + 1.5f, 0, 0.0f, 0.0f, 0.0f, 0.85f * a);
            emit_half(cx + 1.5f, cy + sz * 0.25f + 1.5f, 8, 0.0f, 0.0f, 0.0f, 0.85f * a);
            emit_half(cx, cy - sz * 0.25f, 0, r, g, b, a);
            emit_half(cx, cy + sz * 0.25f, 8, r, g, b, a);
        };

        auto draw_excl = [&](float cx, float cy, float cw, float ch, float r, float g, float b, float a) {
            if (popup_instances_.size() + 2 > popup_cap_) return;
            uint32_t b0 = 0, b1 = 0;
            hud_font::pack_glyph('!', b0, b1);
            InstanceData sh{};
            sh.x = cx + 1.5f; sh.y = cy + 1.5f;
            sh.half_w = cw * 0.5f; sh.half_h = ch * 0.5f;
            sh.shape_type = 5.0f;
            sh.r = 0.0f; sh.g = 0.0f; sh.b = 0.0f; sh.a = 0.85f * a;
            std::memcpy(&sh.br, &b0, sizeof(uint32_t));
            std::memcpy(&sh.bg, &b1, sizeof(uint32_t));
            popup_instances_.push_back(sh);

            InstanceData gi{};
            gi.x = cx; gi.y = cy;
            gi.half_w = cw * 0.5f; gi.half_h = ch * 0.5f;
            gi.shape_type = 5.0f;
            gi.r = r; gi.g = g; gi.b = b; gi.a = a;
            std::memcpy(&gi.br, &b0, sizeof(uint32_t));
            std::memcpy(&gi.bg, &b1, sizeof(uint32_t));
            popup_instances_.push_back(gi);
        };

        double cam_rot_rad = cam.rot_deg * (PI / 180.0);
        double cam_cos = std::cos(cam_rot_rad);
        double cam_sin = std::sin(cam_rot_rad);
        // 画一个弹字；返回 true 表示本帧实例缓冲装不下了，要停。
        // do_cull：老实现把可视判定放在发射循环里做，新实现已经在扫描阶段做完了。
        auto popup_body = [&](double jpx, double jpy, double jt, bool do_cull, int grade = 0) -> bool {
            if (popup_instances_.size() + 10 > popup_cap_) return true;
            // 弹字不再走 popup 实例缓冲：这里的点阵只有「完美」两个字（kGlyphWan/kGlyphMei），
            // 别的档只能退回 ASCII 的 PERFECT/GREAT，于是同一屏出现"完美！"和"PERFECT"两套说法。
            // 现在统一改到 2.9 段的真字体纹理（任意汉字），见下面的 kPopupText。
            (void)jpx; (void)jpy; (void)jt; (void)do_cull; (void)grade;
            return false;
            double age = std::max(0.0, hud.time_sec - jt);
            double u = std::clamp(age / kJudgeLife, 0.0, 1.0);
            float alpha = (u > 0.55) ? static_cast<float>(1.0 - (u - 0.55) / 0.45) : 1.0f;
            if (alpha <= 0.02f) return false;

            double wx = jpx - cam_x;
            double wy = jpy - cam_y;
            double ndc_x = (wx * cam_cos + wy * cam_sin) / units_half_w;
            double ndc_y = (-wx * cam_sin + wy * cam_cos) / units_half_h;
            if (do_cull && (std::abs(ndc_x) > 1.15 || std::abs(ndc_y) > 1.15)) return false;

            float pop_scale = (u < 0.14) ? (0.75f + 0.35f * static_cast<float>(u / 0.14))
                                         : ((u < 0.28) ? (1.10f - 0.10f * static_cast<float>((u - 0.14) / 0.14)) : 1.0f);
            float lift = -std::max(18.0f, static_cast<float>(px_per_unit * 0.55))
                         - 26.0f * (1.0f - static_cast<float>((1.0 - u) * (1.0 - u)));
            float sx = static_cast<float>((ndc_x + 1.0) * 0.5 * width_);
            float sy = static_cast<float>((1.0 - ndc_y) * 0.5 * height_) + lift;

            float sz = std::clamp(static_cast<float>(px_per_unit * 0.28), 14.0f, 22.0f) * pop_scale;
            float excl_w = sz * 0.42f;
            float excl_h = sz * 0.88f;
            float gap = sz * 0.12f;
            float total_w = sz * 2.0f + excl_w + gap * 2.0f;
            float x0 = sx - total_w * 0.5f;

            draw_cjk16(x0 + sz * 0.5f, sy, sz, kGlyphWan, 0.36f, 1.0f, 0.45f, alpha);
            draw_cjk16(x0 + sz * 1.5f + gap, sy, sz, kGlyphMei, 0.36f, 1.0f, 0.45f, alpha);
            draw_excl(x0 + sz * 2.0f + gap * 2.0f + excl_w * 0.5f, sy, excl_w, excl_h, 0.36f, 1.0f, 0.45f, alpha);
            return false;
        };

        // 弹字走独立实例缓冲，不跟砖块/ HUD 抢名额。
        // 老写法每帧把 30 万条存活弹字扫两遍（先数可见数定容量、再画），每条都要算一次
        // age/alpha 再做两次双精度除法，实测 5.1ms/帧，是可见窗口里最大的一笔。
        // 现在拆成两步：
        //   ① 只按位置挑出可见的。x/y/t 是三个连续数组（不再逐条穿 std::deque 的块），
        //      而且这一步不算 alpha；
        //   ② 倒序发射，顺序与老代码的 rbegin 一致。
        // 位置的浮点算式原样保留（同样是 cx / units_half_w 与 1.15 比），不引入任何近值改写。
        // 屏外判定从"每砖两次 double 除法"改成"乘界限比较"（压力谱上这里是 33 万条/帧，
        // 两次 double 除法就占了一大半）。差异只可能出现在 |A/w| 与 1.15 相差 1 ulp 的极端
        // 边界上，而那条弹字中心在 1.15 倍视口之外（屏外 15% ≈ 96 px），远大于弹字半径
        // （≤20 px）⇒ 它本来就一个像素都画不到，可见画面完全不变。
        const double popup_lim_w = 1.15 * units_half_w;
        const double popup_lim_h = 1.15 * units_half_h;
        const double t_hA = prof ? prof_now_ms() : 0.0;
        if (popup_old) {
            size_t vis = 0;
            for (const auto& jp : judge_popups_) {
                const double age = std::max(0.0, hud.time_sec - jp.time_sec);
                const double u = std::clamp(age / kJudgeLife, 0.0, 1.0);
                if ((u > 0.55) ? (1.0 - (u - 0.55) / 0.45) <= 0.02 : false) continue;
                const double wx = jp.x - cam_x;
                const double wy = jp.y - cam_y;
                if (std::abs(wx * cam_cos + wy * cam_sin) > popup_lim_w) continue;
                if (std::abs(-wx * cam_sin + wy * cam_cos) > popup_lim_h) continue;
                ++vis;
            }
            const size_t need = vis * 10u + 64u;
            if (need > popup_cap_) {
                ensure_popup_capacity(need < POPUP_MAX_HARD ? need : POPUP_MAX_HARD);
            }
        } else {
            popup_hits_.clear();
            const size_t pn = popup_x_.size();
            const float* px = popup_x_.data();
            const float* py = popup_y_.data();
            const size_t n0 = popup_head_;
            const size_t cnt = (pn > n0) ? (pn - n0) : 0;
            // 存活量在压力谱上是几十万条：单线程扫一遍要 0.5ms+。这里按区间切成几段并行扫，
            // 每段顺序不变、最后按段序拼接 ⇒ popup_hits_ 的内容与顺序跟串行完全一致。
            if (cnt >= 65536) {
                unsigned nt_s = std::clamp<unsigned>(
                    std::max(1u, std::thread::hardware_concurrency()), 2u, 6u);
                if (popup_scan_buf_.size() < nt_s) popup_scan_buf_.resize(nt_s);
                run_parallel(nt_s, [&](unsigned t) {
                    const size_t a = n0 + cnt * t / nt_s, b = n0 + cnt * (t + 1) / nt_s;
                    auto& v = popup_scan_buf_[t];
                    v.clear();
                    for (size_t i = a; i < b; ++i) {
                        const double wx = static_cast<double>(px[i]) - cam_x;
                        const double wy = static_cast<double>(py[i]) - cam_y;
                        if (std::abs(wx * cam_cos + wy * cam_sin) > popup_lim_w) continue;
                        if (std::abs(-wx * cam_sin + wy * cam_cos) > popup_lim_h) continue;
                        v.push_back(static_cast<uint32_t>(i));
                    }
                });
                size_t tot = 0;
                for (unsigned t = 0; t < nt_s; ++t) tot += popup_scan_buf_[t].size();
                popup_hits_.reserve(tot);
                for (unsigned t = 0; t < nt_s; ++t) {
                    popup_hits_.insert(popup_hits_.end(), popup_scan_buf_[t].begin(),
                                       popup_scan_buf_[t].end());
                }
            } else {
                for (size_t i = n0; i < pn; ++i) {
                    const double wx = static_cast<double>(px[i]) - cam_x;
                    const double wy = static_cast<double>(py[i]) - cam_y;
                    if (std::abs(wx * cam_cos + wy * cam_sin) > popup_lim_w) continue;
                    if (std::abs(-wx * cam_sin + wy * cam_cos) > popup_lim_h) continue;
                    popup_hits_.push_back(static_cast<uint32_t>(i));
                }
            }
        }
        // 按当前容量画；画不下（首次进入某片区域、可见弹字暴涨，极少见）就扩容后整帧重画一遍，
        // 两次结果逐字节相同（同一批弹字、同一 alpha、同一位置）。
        for (int attempt = 0;; ++attempt) {
            if (attempt > 0) popup_instances_.clear();
            bool overflow = false;
            if (popup_old) {
                for (auto it = judge_popups_.rbegin(); it != judge_popups_.rend(); ++it) {
                    if (popup_cull0) break;   // 探针：只测扫描成本
                    if (popup_body(it->x, it->y, it->time_sec, true)) {
                        overflow = true;      // 只剩显存保险兜底
                        break;
                    }
                }
            } else {
                for (size_t hi = popup_hits_.size(); hi-- > 0;) {
                    if (popup_cull0) break;   // 探针：只测扫描成本
                    const size_t i = popup_hits_[hi];
                    if (popup_body(static_cast<double>(popup_x_[i]),
                                   static_cast<double>(popup_y_[i]), popup_t_[i], false,
                                   static_cast<int>(popup_g_[i]))) {
                        overflow = true;
                        break;
                    }
                }
            }
            if (!overflow) break;
            const size_t want = std::min<size_t>(
                POPUP_MAX_HARD, std::max<size_t>(popup_cap_ * 2, popup_instances_.size() + 4096));
            if (want <= popup_cap_) break;    // 已经到硬上限，维持"画到装不下为止"
            ensure_popup_capacity(want);
        }
        if (prof) {
            const long long drawn = static_cast<long long>(popup_instances_.size() / 4);
            const long long alive = static_cast<long long>(popup_alive());
            g_prof.counters[6] += drawn;
            if (drawn > g_prof.counters[7]) g_prof.counters[7] = drawn;
            g_prof.counters[8] += alive;
            if (alive > g_prof.counters[9]) g_prof.counters[9] = alive;
        }
        if (prof) g_prof.h_pop += prof_now_ms() - t_hA;
    // ---- 2.9：文字装饰（AddText / SetText / Multitap）：真字体纹理（GDI 光栅化，带 CJK）----
    {
        const double t_hB = prof ? prof_now_ms() : 0.0;
        // 屏幕像素坐标 → 世界坐标（反向套用工旋转）
        // EX4096 上这个 lambda 每帧被调用两万多次，里面的 cos/sin 只依赖相机角度、
        // 在整个帧内是常量，提到外面算一次（结果逐位相同）。
        const double text_rot = cam.rot_deg * (PI / 180.0);
        const double text_cos = std::cos(text_rot);
        const double text_sin = std::sin(text_rot);
        auto px_to_world = [&](float cx, float cy, double& wx, double& wy) {
            const double ndc_x = (static_cast<double>(cx) / width_) * 2.0 - 1.0;
            const double ndc_y = 1.0 - (static_cast<double>(cy) / height_) * 2.0;
            const double lx = ndc_x * units_half_w;
            const double ly = ndc_y * units_half_h;
            wx = cam_x + lx * text_cos - ly * text_sin;
            wy = cam_y + lx * text_sin + ly * text_cos;
        };
        auto emit_text = [&](double wx, double wy, float size_px, const std::string& s,
                             float rot_deg, uint8_t align, float r, float g, float b, float a) {
            if (s.empty() || a <= 0.01f || size_px < 4.0f) return;
            const int rpx = std::clamp(static_cast<int>(std::lround(size_px * 1.3f)), 6, 300);
            UINT tw = 0, th = 0;
            const int slot = ensure_text_texture(s, rpx, frame_idx, &tw, &th);
            if (slot < 0 || th == 0) return;
            const double world_h = static_cast<double>(size_px) / std::max(1.0, px_per_unit);
            const double world_w = world_h * static_cast<double>(tw) / static_cast<double>(th);
            const double off = (align == 1) ? -world_w * 0.5 : (align == 2 ? -world_w : 0.0);
            const double rr = rot_deg * (PI / 180.0);
            const double ox = std::cos(rr) * off, oy = std::sin(rr) * off;
            world_sprites_.push_back({slot, static_cast<float>(wx + ox), static_cast<float>(wy + oy),
                                      static_cast<float>(world_w * 0.5), static_cast<float>(world_h * 0.5),
                                      static_cast<float>(rr), r, g, b, a, 0});
        };
        for (const auto& ti : vfx_.text_items) {
            if (ti.text.empty() || ti.a <= 0.01f) continue;
            const float base_px = std::max(6.0f, ti.size_px * static_cast<float>(px_per_unit) / 50.0f);
            const float max_sc = std::max(std::fabs(ti.scale_x), std::fabs(ti.scale_y));
            if (max_sc < 1e-4f) continue;
            const int rpx = std::clamp(static_cast<int>(std::lround(base_px * max_sc * 1.3f)), 6, 300);
            UINT tw = 0, th = 0;
            const int slot = ensure_text_texture(ti.text, rpx, frame_idx, &tw, &th);
            if (slot < 0 || th == 0) continue;
            float lock_mul = 1.0f;
            if (ti.lock_scale != 0) {
                const float ortho_orig = static_cast<float>(units_half_h) * 1.5f;
                const float cam_zoom = static_cast<float>(chart.settings.cam_zoom);
                lock_mul = ortho_orig * 0.2f / ((cam_zoom > 1.0f) ? cam_zoom / 100.0f : 1.0f);
            }
            const double world_h = (static_cast<double>(base_px) / std::max(1.0, px_per_unit)) *
                                   std::fabs(static_cast<double>(ti.scale_y)) * lock_mul;
            const double world_w = (static_cast<double>(base_px) / std::max(1.0, px_per_unit)) *
                                   (static_cast<double>(tw) / static_cast<double>(th)) *
                                   std::fabs(static_cast<double>(ti.scale_x)) * lock_mul;
            const double off = (ti.align == 1) ? -world_w * 0.5 : (ti.align == 2 ? -world_w : 0.0);
            const float eff_rot = (ti.rel_to != 1 && ti.lock_rot != 0)
                                      ? (ti.rot_deg + static_cast<float>(cam.rot_deg))
                                      : ti.rot_deg;
            const double rr = static_cast<double>(eff_rot) * (PI / 180.0);
            const double ox = std::cos(rr) * off, oy = std::sin(rr) * off;
            DepthSpriteDraw dsd{};
            dsd.d = {slot, static_cast<float>(ti.x + ox), static_cast<float>(ti.y + oy),
                     static_cast<float>(world_w * 0.5), static_cast<float>(world_h * 0.5),
                     static_cast<float>(rr), ti.r, ti.g, ti.b, ti.a, 0};
            dsd.depth = ti.depth;
            dsd.seq = ti.seq;
            if (ti.depth >= 0) bg_text_draws_.push_back(dsd);
            else fg_text_draws_.push_back(dsd);
        }
        for (const auto& tp : chart.taps) {
            if (tp.floor < 0 || static_cast<size_t>(tp.floor) >= N) continue;
            long long d = static_cast<long long>(tp.floor) - static_cast<long long>(ap.cur_tile);
            if (d < -24 || d > 24) continue;
            const Tile& tk = chart.tiles[static_cast<size_t>(tp.floor)];
            std::string s = "x" + std::to_string(static_cast<int>(tp.taps));
            emit_text(tk.x, tk.y, std::max(10.0f, 26.0f * static_cast<float>(px_per_unit) / 108.0f),
                      s, static_cast<float>(cam.rot_deg), 1, 1.0f, 1.0f, 1.0f, 0.9f);
        }
        if (prof) g_prof.h_text += prof_now_ms() - t_hB;
        // 判定弹字：原版 scrHitTextManager/scrHitTextMesh 用 TMP 画 RDString("HitMargin."+margin)，
        // 中文版文案抄自 resources.assets 的语言表：完美！/稍慢！/太慢！/太慢！！/失误……。
        // 旧实现是 1bit 点阵且只有「完美」两个字，掉档只能退回 ASCII 的 PERFECT/GREAT，
        // 一屏上"完美"和"PERFECT"两套说法打架；这里统一改走真字体纹理。
        {
            const double t_hC = prof ? prof_now_ms() : 0.0;
            static const char* kPopupText[5] = {"完美！", "稍慢！", "太慢！", "太慢！！", "失误……"};
            // 颜色：档 0 取原版 colourPerfect —— 从录屏 ov36.png 的文字像素采样到 (247,236,182)，
            // 是偏黄的奶白，不是绿；掉档沿用同一套暖色阶梯（绿→黄→橙→红只留给 Timing Scale 色带）。
            static const float kPopupCol[5][3] = {{0.97f, 0.92f, 0.71f},
                                                  {1.00f, 0.84f, 0.45f},
                                                  {1.00f, 0.66f, 0.30f},
                                                  {1.00f, 0.44f, 0.26f},
                                                  {0.95f, 0.34f, 0.34f}};
            const double prot = cam.rot_deg * (PI / 180.0);
            const double pcam_cos = std::cos(prot);
            const double pcam_sin = std::sin(prot);
            int pg_onscr = 0, pg_draw = 0;
            const size_t nh = popup_hits_.size();
            popup_pre_.resize(nh);
            const double t_x0 = prof ? prof_now_ms() : 0.0;
            unsigned nt = 1;
            if (nh >= 2048) {
                static const unsigned par_env3 = [] {
                    const char* e = EngineConfig::get().raw("HYPERORBIT_PAR");
                    return e ? static_cast<unsigned>(std::atoi(e)) : 0u;
                }();
                const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
                nt = par_env3 ? par_env3 : std::clamp<unsigned>(hw, 2u, 6u);
            }
            // 阶段 A（并行）：只算 alpha / 缩放 / 字号，完全不碰纹理缓存。
            auto do_popup_calc = [&](unsigned wi, unsigned wn) {
                const size_t k0 = nh * wi / wn, k1 = nh * (wi + 1) / wn;
                // 弹字的屏幕像素尺寸**不跟随用户缩放**：ppu 正比于 user_zoom
                // （eff_zoom = max(1,cam.zoom)/user_zoom ⇒ units_half_h ∝ eff_zoom ⇒ ppu ∝ user_zoom），
                // 所以除掉 user_zoom 就回到"用户缩放 1.0 时这张谱自己的 ppu"，即原版相机在自然取景下的像素密度。
                // 于是滚轮/↑↓/Z 只改变可见世界范围，弹字始终是同一档像素大小（14~22px 的老口径不变）；
                // user_zoom == 1.0 时结果与改前逐位相同（零像素差基线靠这个）。
                const float ppu_pop_natural = static_cast<float>(px_per_unit / (user_zoom > 1e-6 ? user_zoom : 1e-6));
                const float sz_base = std::clamp(ppu_pop_natural * 0.28f, 14.0f, 22.0f);
                for (size_t k = k0; k < k1; ++k) {
                    const size_t i = popup_hits_[nh - 1 - k];
                    PopupPre& pr = popup_pre_[k];
                    pr.slot = -1;
                    pr.rpx = -1;
                    const uint8_t g = (popup_g_[i] <= 4) ? popup_g_[i] : 0;
                    const double age = std::max(0.0, hud.time_sec - popup_t_[i]);
                    const double u = std::clamp(age / 0.55, 0.0, 1.0);
                    const float alpha = (u > 0.55) ? static_cast<float>(1.0 - (u - 0.55) / 0.45) : 1.0f;
                    pr.alpha = alpha;
                    pr.g = g;
                    if (alpha <= 0.02f) continue;
                    const float pop_scale = (u < 0.14) ? (0.75f + 0.35f * static_cast<float>(u / 0.14))
                                                       : ((u < 0.28) ? (1.10f - 0.10f * static_cast<float>((u - 0.14) / 0.14)) : 1.0f);
                    const float sz = sz_base * pop_scale;
                    pr.sz_show = sz * 1.25f;
                    // lround 在 -O3 下是 libcall；sz*0.65 恒为正，正数下 (int)(v+0.5f) 与
                    // std::lround(v) 结果完全相同（像素不变），这里换成内联写法省掉调用。
                    const int rpx = static_cast<int>(sz * 0.65f + 0.5f) * 2;
                    pr.rpx = (rpx < 6) ? 6 : ((rpx > 300) ? 300 : rpx);
                }
            };
            if (nt > 1) run_parallel(nt, [&](unsigned t) { do_popup_calc(t, nt); });
            else do_popup_calc(0, 1);
            const double t_x1 = prof ? prof_now_ms() : 0.0;
            // 阶段 B（串行）：按 k 递增（= 旧实现的纹理请求顺序）解析槽位。
            // 同一帧里 (档位, 字号) 只有 5×~20 种组合，用组合表避免两万次哈希查找；
            // “首次遇到才真正创建”，所以纹理创建顺序、槽位分配都与旧实现一致（像素不变）。
            int slot_tab[5][301];
            UINT tw_tab[5][301], th_tab[5][301];
            std::memset(slot_tab, 0xFF, sizeof(slot_tab));
            for (size_t k = 0; k < nh; ++k) {
                PopupPre& pr = popup_pre_[k];
                if (pr.rpx < 0) continue;
                const uint8_t g = static_cast<uint8_t>(pr.g);
                const int rpx = pr.rpx;
                UINT tw = 0, th = 0;
                int slot = slot_tab[g][rpx];
                if (slot < 0) {
                    slot = ensure_text_texture(kPopupText[g], rpx, frame_idx, &tw, &th);
                    slot_tab[g][rpx] = slot;
                    tw_tab[g][rpx] = tw;
                    th_tab[g][rpx] = th;
                } else {
                    tw = tw_tab[g][rpx];
                    th = th_tab[g][rpx];
                }
                if (slot < 0 || th == 0) { pr.rpx = -1; continue; }
                pr.slot = slot;
                pr.tw = tw;
                pr.th = th;
                ++pg_onscr;
                ++pg_draw;
            }
            const double t_x2 = prof ? prof_now_ms() : 0.0;
            if (prof) { g_prof.pop_a += t_x1 - t_x0; g_prof.pop_b += t_x2 - t_x1; }
            // 阶段 2（并行）：只做屏幕→世界坐标与写 sprite。每条写自己的下标，
            // 最后按原顺序压缩掉无效项，绘制顺序不变。
            if (pg_draw > 0) {
                const size_t base = world_sprites_.size();
                world_sprites_.resize(base + nh);
                BuiltinSpriteDraw* outp = world_sprites_.data() + base;
                auto do_popup_chunk = [&](unsigned wi, unsigned wn) {
                    const size_t k0 = nh * wi / wn, k1 = nh * (wi + 1) / wn;
                    // 与字号同口径：抬升量也按"用户缩放回到 1.0 的 ppu"算，免得拉远/拉近时弹字跳得忽高忽低。
                    const float px_pop_natural = static_cast<float>(px_per_unit / (user_zoom > 1e-6 ? user_zoom : 1e-6));
                    for (size_t k = k0; k < k1; ++k) {
                        BuiltinSpriteDraw& d = outp[k];
                        const PopupPre& pr = popup_pre_[k];
                        if (pr.slot < 0) { d.slot = INT_MIN; continue; }
                        const size_t i = popup_hits_[nh - 1 - k];
                        const double age = std::max(0.0, hud.time_sec - popup_t_[i]);
                        const double u = std::clamp(age / 0.55, 0.0, 1.0);
                        const double wx = static_cast<double>(popup_x_[i]) - cam_x;
                        const double wy = static_cast<double>(popup_y_[i]) - cam_y;
                        const double ndc_x = (wx * pcam_cos + wy * pcam_sin) / units_half_w;
                        const double ndc_y = (-wx * pcam_sin + wy * pcam_cos) / units_half_h;
                        const float pop_scale = (u < 0.14) ? (0.75f + 0.35f * static_cast<float>(u / 0.14))
                                                           : ((u < 0.28) ? (1.10f - 0.10f * static_cast<float>((u - 0.14) / 0.14)) : 1.0f);
                        const float lift = -std::max(18.0f, static_cast<float>(px_pop_natural * 0.55))
                                           - 26.0f * (1.0f - static_cast<float>((1.0 - u) * (1.0 - u)));
                        const float sx = static_cast<float>((ndc_x + 1.0) * 0.5 * width_);
                        const float sy = static_cast<float>((1.0 - ndc_y) * 0.5 * height_) + lift;
                        // 折回世界尺寸必须用**真实投影 ppu**（屏幕 px = world_h * ppu，恒等于 sz_show）。
                        // 旧写法这里是 max(1.0, px_per_unit)：一旦拉远到 ppu < 1（1080p 下 user_zoom ≲ 0.014），
                        // 分母被抬到 1.0，屏幕尺寸就变成 sz_show * ppu 跟着缩水 —— 这就是"拉远时弹字还是会变小"。
                        const double world_h = static_cast<double>(pr.sz_show) / std::max(1e-9, px_per_unit);
                        const double world_w = world_h * static_cast<double>(pr.tw) / static_cast<double>(pr.th);
                        double tx = 0.0, ty = 0.0;
                        px_to_world(sx, sy, tx, ty);
                        d.slot = pr.slot;
                        d.x = static_cast<float>(tx);
                        d.y = static_cast<float>(ty);
                        d.half_w = static_cast<float>(world_w * 0.5);
                        d.half_h = static_cast<float>(world_h * 0.5);
                        d.rot_rad = static_cast<float>(prot);
                        d.r = kPopupCol[pr.g][0]; d.g = kPopupCol[pr.g][1]; d.b = kPopupCol[pr.g][2];
                        d.a = pr.alpha;
                        d.blend_mode = 0;
                    }
                };
                if (nt > 1) run_parallel(nt, [&](unsigned t) { do_popup_chunk(t, nt); });
                else do_popup_chunk(0, 1);
                const double t_x3 = prof ? prof_now_ms() : 0.0;
                size_t w = 0;
                for (size_t k = 0; k < nh; ++k) {
                    if (outp[k].slot == INT_MIN) continue;
                    if (w != k) outp[w] = outp[k];
                    ++w;
                }
                world_sprites_.resize(base + w);
                if (prof) { g_prof.pop_c += t_x3 - t_x2; g_prof.pop_pack += prof_now_ms() - t_x3; }
            }
            if (EngineConfig::get().raw("HYPERORBIT_PGDBG")) {
                // sz = 弹字的屏幕像素字号。它按"用户缩放回到 1.0 的 ppu"算，所以拉远/拉近都不变；
                // 改之前这里是 px_per_unit*0.28，跟着滚轮一起变（14~22px 之间来回）。
                const float sz_dbg = std::clamp(static_cast<float>(px_per_unit / (user_zoom > 1e-6 ? user_zoom : 1e-6)) * 0.28f, 14.0f, 22.0f);
                // show = 弹字（未播动画时）真正占的屏幕像素高度 = sz_show/ppu*ppu，必须恒等于 sz*1.25。
                const double show_dbg = (static_cast<double>(sz_dbg) * 1.25 / std::max(1e-9, px_per_unit)) * px_per_unit;
                std::fprintf(stderr, "[GRD] t=%.3f hits=%zu onscr=%d draw=%d px=%zu sz=%.2f show=%.2f ppu=%.3f user=%.4f\n",
                             hud.time_sec, popup_hits_.size(), pg_onscr, pg_draw, popup_x_.size(), sz_dbg, show_dbg,
                             px_per_unit, user_zoom);
            }
            if (prof) g_prof.h_jpop += prof_now_ms() - t_hC;
        }

        // SetDefaultText：常驻关卡名（原版 scrController.txtLevelName）。
        //   状态由 vfx 帧更新算好（颜色/阴影/anchoredPosition 偏移/文本），这里只画。
        //   文本为空不画（探针播放取证：原版编辑器播放里同样不画标题）。
        {
            const double t_hD = prof ? prof_now_ms() : 0.0;
            const VfxState::HudTitle& ht = vfx_.hud_title;
            if (!ht.text.empty()) {
                const float a = ((ht.color >> 24) & 0xFF) / 255.0f;
                const float cr = ((ht.color >> 0) & 0xFF) / 255.0f;
                const float cg = ((ht.color >> 8) & 0xFF) / 255.0f;
                const float cb = ((ht.color >> 16) & 0xFF) / 255.0f;
                double twx = 0.0, twy = 0.0;
                // 基准位置：顶部居中像素行 12%（与旧口径一致；prefab 的 anchoredPosition(0,-50)、
                //   pivot(0.5,1)、height 160 换出来的文本框中心约在此行）。levelTitlePosition 是
                //   画布像素偏移、UI y 向上 → 屏幕 y 要减。
                const double tpx = static_cast<double>(width_) * 0.5 + static_cast<double>(ht.off_x);
                const double tpy = static_cast<double>(height_) * 0.12 - static_cast<double>(ht.off_y);
                // Text 上的 Unity UI Shadow：effectColor = defaultTextShadowColor，effectDistance 默认 (1,-1)
                //   （UI y 向上 ⇒ 屏幕上 = 右 1px、下 1px）。原版一直有这层，只是黑底上看不出来。
                //   SRC: ffxSetDefaultText.cs:112-124（改 shadow.effectColor）
                const float sa = ((ht.shadow >> 24) & 0xFF) / 255.0f;
                if (sa > 0.002f && (ht.shadow & 0x00FFFFFFu) != 0u) {
                    double swx = 0.0, swy = 0.0;
                    px_to_world(static_cast<float>(tpx + 1.0), static_cast<float>(tpy + 1.0), swx, swy);
                    emit_text(swx, swy, std::max(12.0f, 44.0f * static_cast<float>(px_per_unit) / 108.0f),
                              ht.text, static_cast<float>(cam.rot_deg), 1,
                              ((ht.shadow >> 0) & 0xFF) / 255.0f,
                              ((ht.shadow >> 8) & 0xFF) / 255.0f,
                              ((ht.shadow >> 16) & 0xFF) / 255.0f, sa);
                }
                px_to_world(static_cast<float>(tpx), static_cast<float>(tpy), twx, twy);
                emit_text(twx, twy, std::max(12.0f, 44.0f * static_cast<float>(px_per_unit) / 108.0f),
                          ht.text, static_cast<float>(cam.rot_deg), 1, cr, cg, cb, a);
            }
            if (prof) g_prof.h_title += prof_now_ms() - t_hD;
        }
    }

    // ---- 2.9：粒子装饰 ----
c.t_hE = prof ? prof_now_ms() : 0.0;
    if (!vfx_.particles.empty()) {
        for (const auto& p : vfx_.particles) {
            if (p.image_id >= 0) continue;   // 有贴图的已经在上面按 sprite 画过了
            if (instances_.size() + 1 >= inst_cap_) break;
            InstanceData pi{};
            pi.x = p.x;
            pi.y = p.y;
            pi.half_w = p.size;
            pi.half_h = p.size;
            pi.shape_type = 1.0f;
            pi.corner_r = p.size;
            pi.r = p.r; pi.g = p.g; pi.b = p.b; pi.a = p.a;
            instances_.push_back(pi);
        }
    }
    // ---- AddObject-Planet 副本（台账 6.492）----
    //   SRC scrObjectDecoration.cs:157-168 本体与光晕同 sortingOrder=-depth、同在 Bg 层 ⇒ 都在砖之上；
    //   两者都进 overlay_sprites_（overlay 批次按贴图槽分段，光晕槽与本体槽不同，
    //   批内顺序 = 槽序，实测本体压在光晕之上，与 prefab 的 Pivot 在 Glow 之后一致）。
    if (EngineConfig::get().raw("HYPERORBIT_OBJDBG")) {
        static bool cnt_once = false;
        if (!cnt_once) { cnt_once = true; std::fprintf(stderr, "[ObjPlanetCnt] n=%zu\n", vfx_.obj_planets.size()); }
    }
    for (const auto& op : vfx_.obj_planets) {
        if (EngineConfig::get().raw("HYPERORBIT_NOOBJPLANET")) break;   // 调试：整段跳过，用于分离「真实行星/我方装饰」
        if (op.glow_a > 0.002f && builtin_sprites_[BS_GLOW].res) {
            // 加色：prefab 的 Glow 子物体材质是 PlanetGlow = Mobile/Particles/Additive
            // （m_SavedProperties _SrcBlend=1 One、_DstBlend=1 One），不是 alpha 混合。
            // 尺寸 bottomglow_E2 220px@ppu100 = 2.2 世界单位（含父级 Planet lsc 0.9，
            // 见 vfx.cpp 里 glow_half 的推导），color.a=0.4×画布色 a。
            // 6.492 实测：additive 下 tint rgb 与 tint.a 都严格生效
            // （探针 rgb=1/a=1 → 254、rgb=1/a=.5 → 127、rgb=.5/a=1 → 127）。
            overlay_sprites_.push_back({static_cast<int>(builtin_sprites_[BS_GLOW].srv_slot),
                                      op.x, op.y, op.glow_half, op.glow_half, 0.0f,
                                      op.glow_r, op.glow_g, op.glow_b, op.glow_a, 1});
        }
        const int tex_slot = (op.tex == 1) ? static_cast<int>(BS_OBJ_PLANET_R)
                            : (op.tex == 2) ? static_cast<int>(BS_OBJ_PLANET_B)
                            : (op.tex == 3) ? static_cast<int>(BS_OBJ_PLANET_G)
                                            : static_cast<int>(BS_OBJ_PLANET_W);
        if (builtin_sprites_[tex_slot].res) {
            const GpuTexture& pg = builtin_sprites_[tex_slot];
            float tile_u = 1.0f, uv_ox = 0.0f;
            if (pg.orig_w >= 512) {
                const int pframe = static_cast<int>(std::floor(std::fmod(std::max(0.0, hud.time_sec) * 12.0, 11.0)));
                tile_u = 93.0f / static_cast<float>(pg.orig_w);
                uv_ox = static_cast<float>(pframe) * tile_u;
            }
            overlay_sprites_.push_back({static_cast<int>(pg.srv_slot),
                                        op.x, op.y, op.body_half, op.body_half, op.rot,
                                        op.r, op.g, op.b, op.a, 0, tile_u, uv_ox});
        }
        if (EngineConfig::get().raw("HYPERORBIT_OBJDBG")) {
            std::fprintf(stderr,
                         "[ObjPlanet] pos=(%.2f,%.2f) tex=%d body_half=%.4f glow_half=%.4f "
                         "col=(%.3f,%.3f,%.3f,%.3f) glow=(%.3f,%.3f,%.3f,%.3f) depth=%d\n",
                         static_cast<double>(op.x), static_cast<double>(op.y),
                         static_cast<int>(op.tex), static_cast<double>(op.body_half),
                         static_cast<double>(op.glow_half),
                         static_cast<double>(op.r), static_cast<double>(op.g),
                         static_cast<double>(op.b), static_cast<double>(op.a),
                         static_cast<double>(op.glow_r), static_cast<double>(op.glow_g),
                         static_cast<double>(op.glow_b), static_cast<double>(op.glow_a),
                         static_cast<int>(op.depth));
        }
    }
    // ---- AddObject-Floor 副本砖（台账 6.489/6.490）----
    //   原版是 scrObjectDecoration 的 floor 副本：位置永远在世界 (0,0)（parallax==null，
    //   scrDecoration.cs:229-234），砖体走 FloorMeshRenderer，顶光是 light_white（lsc 1.28）。
    //   画在砖段之后（原版 sortingLayer：depth>=0 → "Bg"，6.99 实测 Bg 在 Default 之上），
    //   走砖实例流（负 shape = 砖 PS），样式/中旋/砖面颜色全部复用现有砖管线。
    for (const auto& of : vfx_.obj_floors) {
        if (instances_.size() + 2 >= inst_cap_) break;
        InstanceData in{};
        in.x = of.x;
        in.y = of.y;
        in.rot_rad = static_cast<float>(of.out_deg * (PI / 180.0));
        in.in_rot_rad = static_cast<float>(of.in_deg * (PI / 180.0));
        in.half_w = of.half;
        in.half_h = of.half;
        // +32 = "不加内置白罩"：副本有自己的 topGlow 精灵（scrFloor.cs:1342 口径），
        //   再叠 PS 的 sheen 会白两层。
        in.shape_type = -static_cast<float>(static_cast<int>(of.style) + (of.midspin ? 16 : 0) + 32);
        in.corner_r = of.half / 0.95f;
        in.r = of.r; in.g = of.g; in.b = of.b;
        in.br = of.r * 0.42f; in.bg = of.g * 0.42f; in.bb = of.b * 0.42f;
        in.a = of.a; in.ba = of.a;
        // 原版每个 floor 的 _UV2Offset 是独立 UnityEngine.Random（scrFloor.cs:673-680），
        //   副本那份相位没有探针真值；位置恒 (0,0)，用固定相位保证稳定。
        in.uo_x = 0.416f;
        in.uo_y = 0.733f;
        instances_.push_back(in);
        if (of.glow_on && of.glow_a > 0.002f && builtin_sprites_[BS_GLOW_LW].res) {
            // topGlow：光斑中心与副本同心（探针 CH topGlow wpos=0,0）
            overlay_sprites_.push_back({static_cast<int>(builtin_sprites_[BS_GLOW_LW].srv_slot),
                                        of.x, of.y, of.glow_half, of.glow_half, 0.0f,
                                        of.glow_r, of.glow_g, of.glow_b, of.glow_a, 0});
        }
        if (EngineConfig::get().raw("HYPERORBIT_OBJDBG")) {
            std::fprintf(stderr,
                         "[ObjFloor] pos=(%.2f,%.2f) in=%.1f out=%.1f style=%d mid=%d half=%.3f "
                         "col=(%.3f,%.3f,%.3f,%.3f) glow=%d a=%.3f half=%.3f rgb=(%.3f,%.3f,%.3f)\n",
                         static_cast<double>(of.x), static_cast<double>(of.y),
                         static_cast<double>(of.in_deg), static_cast<double>(of.out_deg),
                         static_cast<int>(of.style), static_cast<int>(of.midspin),
                         static_cast<double>(of.half),
                         static_cast<double>(of.r), static_cast<double>(of.g),
                         static_cast<double>(of.b), static_cast<double>(of.a),
                         static_cast<int>(of.glow_on), static_cast<double>(of.glow_a),
                         static_cast<double>(of.glow_half),
                         static_cast<double>(of.glow_r), static_cast<double>(of.glow_g),
                         static_cast<double>(of.glow_b));
        }
    }
    if (EngineConfig::get().raw("HYPERORBIT_DISCDBG")) {
        int n = 0;
        for (const auto& q : instances_) {
            if (q.shape_type >= 0.5f && q.shape_type < 1.5f) {
                std::fprintf(stderr, "[Disc] #%d pos=(%.3f,%.3f) hw=%.3f a=%.2f col=(%.2f,%.2f,%.2f)\n",
                             n++, q.x, q.y, q.half_w, q.a, q.r, q.g, q.b);
                if (n >= 8) break;
            }
        }
        std::fprintf(stderr, "[Disc] total=%d inst=%zu spr=%zu\n", n, instances_.size(), overlay_sprites_.size());
        for (const auto& q : instances_) {
            if (q.shape_type >= 0.0f) continue;                 // 只看砖（负 shape）
            double dd = static_cast<double>(q.in_rot_rad) - static_cast<double>(q.rot_rad);
            while (dd < 0.0) dd += 6.283185307179586;
            double ang = (dd > 3.141592653589793) ? (6.283185307179586 - dd) : dd;
            std::fprintf(stderr, "[Tile] pos=(%.3f,%.3f) code=%.0f cr=%.3f hw=%.3f hh=%.3f a0=%.1f a1=%.1f ang=%.1f\n",
                         q.x, q.y, -static_cast<double>(q.shape_type), q.corner_r, q.half_w, q.half_h,
                         q.rot_rad * 57.2957795, q.in_rot_rad * 57.2957795, ang * 57.2957795);
        }
        int m = 0;
        for (const auto& s : overlay_sprites_) {
            if (s.half_w > 0.2f) {
                std::fprintf(stderr, "[Spr] #%d slot=%d pos=(%.3f,%.3f) hw=%.3f a=%.2f bm=%d\n",
                             m++, s.slot, s.x, s.y, s.half_w, s.a, static_cast<int>(s.blend_mode));
                if (m >= 10) break;
            }
        }
    }
}

// build_hud_insts —— 旧 render.inl 3471-4145
void D3D12Renderer::build_hud_insts(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud) {
    auto& fc = c.fc;
    auto& fg_flash_end = c.fg_flash_end;
    auto& hud_inst_begin = c.hud_inst_begin;
    auto& prof = c.prof;
    auto& t_hE = c.t_hE;
    auto& t_seg_hud = c.t_seg_hud;
    auto& tile_base = c.tile_base;
    auto& tile_direct = c.tile_direct;
    auto& tile_extra = c.tile_extra;
    auto& tile_phys_end = c.tile_phys_end;
    auto& tile_span = c.tile_span;
    auto& world_end = c.world_end;

    // ---- 以下 lambda 与本文件 build_frame 中的定义逐字相同（跨函数调用，复制以保持零行为差异）----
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

    t_seg_hud = prof ? prof_now_ms() : 0.0;
    if (prof) g_prof.h_part += t_seg_hud - t_hE;
c.world_end = instances_.size();
    // 6.210 诊断：原版 86.558 三平面真值是 FG 白闪 (1,1,1,0.32)，但我方谱面解析在 86.2–86.7
    // 找不到任何 Foreground Flash 事件（见待做清单）。这里用 HYPERORBIT_FGFLASH=<a> 手工注入一层
    // 白色 FG 闪，用来验证「背景层累积 + 黑罩 + FG 白闪」这套模型能否落回原版的 99.3。
    if (const char* e = EngineConfig::get().raw("HYPERORBIT_FGFLASH")) {
        const float a = static_cast<float>(std::atof(e));
        if (a > 0.0f) {
            const float inj[4] = { 1.0f, 1.0f, 1.0f, std::min(1.0f, a) };
            emit_fullscreen_flash(inj);
        }
    }
    emit_fullscreen_flash(vfx_.fg_flash);
    if (vfx_.extra_flash[3] > 0.002f) emit_fullscreen_flash(vfx_.extra_flash);
c.fg_flash_end = instances_.size();

    // Screen-space Showcase HUD & 12-Key KeyViewer
c.hud_inst_begin = instances_.size();

    if (hud.show_hud) {
        auto draw_rect = [&](float x, float y, float w, float h, float cr,
                             float r, float g, float b, float a,
                             float br, float bg, float bb, float ba) {
            if (instances_.size() + tile_span >= inst_cap_ || w <= 0.0f || h <= 0.0f) return;
            InstanceData rc{};
            rc.x = x + w * 0.5f;
            rc.y = y + h * 0.5f;
            rc.half_w = w * 0.5f;
            rc.half_h = h * 0.5f;
            rc.shape_type = 4.0f;
            rc.corner_r = cr;
            rc.r = r; rc.g = g; rc.b = b; rc.a = a;
            rc.br = br; rc.bg = bg; rc.bb = bb; rc.ba = ba;
            instances_.push_back(rc);
        };
        auto draw_rot_rect = [&](float cx_r, float cy_r, float w, float h, float rot_rad, float cr,
                                 float r, float g, float b, float a,
                                 float br, float bg, float bb, float ba) {
            if (instances_.size() + tile_span >= inst_cap_ || w <= 0.0f || h <= 0.0f) return;
            InstanceData rc{};
            rc.x = cx_r;
            rc.y = cy_r;
            rc.rot_rad = rot_rad;
            rc.half_w = w * 0.5f;
            rc.half_h = h * 0.5f;
            rc.shape_type = 4.0f;
            rc.corner_r = cr;
            rc.r = r; rc.g = g; rc.b = b; rc.a = a;
            rc.br = br; rc.bg = bg; rc.bb = bb; rc.ba = ba;
            instances_.push_back(rc);
        };

        auto draw_text = [&](float x, float y, const char* s, float cw, float ch, float sx,
                             float r, float g, float b, float a, bool centered = false) {
            if (!s || !*s) return;
            size_t len = std::strlen(s);
            // 小字号（HUD 数字这一档）全部落到整数像素：
            //   * 字宽、字距、起点都取整 → 每个字的左右边界都在像素线上，不会被插值糊掉；
            //   * 字距也取整 → 一串数字里每个间隙都恰好一样宽。
            // 以前 cw=6 / sx=6.7 这种小数步进，累积到中间那一对字时会四舍五入到同一列，
            // 于是"偶数位数时中间两位粘在一起"。
            const bool snap_px = (cw < 12.0f);
            float qcw = snap_px ? std::max(2.0f, std::floor(cw + 0.5f)) : cw;
            float pitch = snap_px ? std::max(qcw + 1.0f, std::floor(sx + 0.5f)) : sx;
            float total_w = (len > 0) ? ((len - 1) * pitch + qcw) : 0.0f;
            float start_x = centered ? std::floor(x - total_w * 0.5f + 0.5f)
                                     : (snap_px ? std::floor(x + 0.5f) : x);
            float cy = y + ch * 0.5f;
            float sh_off = std::clamp(qcw * 0.2f, 0.5f, 1.6f);
            if (snap_px) sh_off = std::floor(sh_off + 0.5f);
            for (size_t ci = 0; ci < len && instances_.size() + tile_span + 2 < inst_cap_; ++ci) {
                if (s[ci] == ' ') continue;
                uint32_t b0 = 0, b1 = 0;
                hud_font::pack_glyph(s[ci], b0, b1);
                float gx = start_x + static_cast<float>(ci) * pitch + qcw * 0.5f;

                InstanceData sh{};
                sh.x = gx + sh_off;
                sh.y = cy + sh_off;
                sh.half_w = qcw * 0.5f;
                sh.half_h = ch * 0.5f;
                sh.shape_type = 5.0f;
                sh.r = 0.0f; sh.g = 0.0f; sh.b = 0.0f; sh.a = 0.85f * a;
                std::memcpy(&sh.br, &b0, sizeof(uint32_t));
                std::memcpy(&sh.bg, &b1, sizeof(uint32_t));
                instances_.push_back(sh);

                InstanceData g_inst{};
                g_inst.x = gx;
                g_inst.y = cy;
                g_inst.half_w = qcw * 0.5f;
                g_inst.half_h = ch * 0.5f;
                g_inst.shape_type = 5.0f;
                g_inst.r = r; g_inst.g = g; g_inst.b = b; g_inst.a = a;
                std::memcpy(&g_inst.br, &b0, sizeof(uint32_t));
                std::memcpy(&g_inst.bg, &b1, sizeof(uint32_t));
                instances_.push_back(g_inst);
            }
        };

        auto fmt_time = [](double sec, char* out, size_t n) {
            int s = std::max(0, static_cast<int>(sec));
            std::snprintf(out, n, "%d:%02d", s / 60, s % 60);
        };

        const float W = static_cast<float>(width_);
        const float H = static_cast<float>(height_);

        // 1) Top-Left Telemetry (no background)
        {
            char l1[64], l2[80], l3[64], l4[64], l5[96];
            char t_cur[16], t_tot[16];
            fmt_time(hud.time_sec, t_cur, sizeof(t_cur));
            fmt_time(hud.total_sec, t_tot, sizeof(t_tot));

            // 千分位：67,096,669 比 67096669 好读
            auto fmt_u64 = [](char* out, size_t n, unsigned long long v) {
                char tmp[32];
                const int len = std::snprintf(tmp, sizeof(tmp), "%llu", v);
                int j = 0;
                for (int i = 0; i < len && static_cast<size_t>(j + 1) < n; ++i) {
                    if (i > 0 && ((len - i) % 3) == 0 && static_cast<size_t>(j + 1) < n) out[j++] = ',';
                    out[j++] = tmp[i];
                }
                out[j] = '\0';
            };
            // 踩过的砖块数 / 谱面砖块总数（cur_tile 是 0 基下标，踩到第 0 块就算 1 块）
            const size_t stepped = (hud.total_tiles > 0 && hud.time_sec > 0.0)
                ? std::min<size_t>(hud.cur_tile + 1, hud.total_tiles) : 0;
            char s_step[40], s_tot[40];
            fmt_u64(s_step, sizeof(s_step), static_cast<unsigned long long>(stepped));
            fmt_u64(s_tot, sizeof(s_tot), static_cast<unsigned long long>(hud.total_tiles));

            std::snprintf(l1, sizeof(l1), "Progress | %.2f%%", hud.progress_pct);
            std::snprintf(l2, sizeof(l2), "Tiles | %s / %s", s_step, s_tot);
            // XAccuracy 用原版 HitMarginHelper.cs 的权重（PlayerHitMarginWeights）：
            // XPerfect/Perfect = 1.0、Early/LatePerfect(我们记为 GREAT) = 0.75、VeryEarly/Late(GOOD) = 0.4、Miss = 0。
            // 60fps 下全是"完美" ⇒ 100.00%，帧率掉下来才会跟着降。
            static const double kAccW[5] = {1.0, 1.0, 0.75, 0.4, 0.0};
            uint64_t jc_total = 0;
            double jc_wsum = 0.0;
            for (int gi = 0; gi < 5; ++gi) {
                jc_total += judge_count_[gi];
                jc_wsum += kAccW[gi] * static_cast<double>(judge_count_[gi]);
            }
            const double acc = (jc_total > 0) ? (100.0 * jc_wsum / static_cast<double>(jc_total)) : 100.0;
            if (EngineConfig::get().raw("HYPERORBIT_JDGB")) {   // 调试：判定统计逐 30 帧打印一次
                static int dbg_n = 0;
                if ((++dbg_n % 30) == 0) {
                    std::fprintf(stderr, "[Judge] t=%.2f acc=%.2f XP=%llu P=%llu Gr=%llu Gd=%llu M=%llu | m9=%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu\n",
                                 hud.time_sec, acc,
                                 static_cast<unsigned long long>(judge_count_[0]),
                                 static_cast<unsigned long long>(judge_count_[1]),
                                 static_cast<unsigned long long>(judge_count_[2]),
                                 static_cast<unsigned long long>(judge_count_[3]),
                                 static_cast<unsigned long long>(judge_count_[4]),
                                 static_cast<unsigned long long>(margin_count_[0]),
                                 static_cast<unsigned long long>(margin_count_[1]),
                                 static_cast<unsigned long long>(margin_count_[2]),
                                 static_cast<unsigned long long>(margin_count_[3]),
                                 static_cast<unsigned long long>(margin_count_[4]),
                                 static_cast<unsigned long long>(margin_count_[5]),
                                 static_cast<unsigned long long>(margin_count_[6]),
                                 static_cast<unsigned long long>(margin_count_[7]),
                                 static_cast<unsigned long long>(margin_count_[8]));
                }
            }
            std::snprintf(l3, sizeof(l3), "XAccuracy | %.2f%%", acc);
            char l3b[112];
            std::snprintf(l3b, sizeof(l3b), "Judge | XP %llu / P %llu / Gr %llu / Gd %llu / M %llu",
                          static_cast<unsigned long long>(judge_count_[0]),
                          static_cast<unsigned long long>(judge_count_[1]),
                          static_cast<unsigned long long>(judge_count_[2]),
                          static_cast<unsigned long long>(judge_count_[3]),
                          static_cast<unsigned long long>(judge_count_[4]));
            std::snprintf(l4, sizeof(l4), "Time | %s~%s", t_cur, t_tot);

            auto pack_cached_text = [](std::vector<InstanceData>& dst, float x, float y, const char* s,
                                       float cw, float ch, float sx, float r, float g, float b, float a) {
                dst.clear();
                if (!s || !*s) return;
                const size_t len = std::strlen(s);
                const bool snap_px = (cw < 12.0f);
                const float qcw = snap_px ? std::max(2.0f, std::floor(cw + 0.5f)) : cw;
                const float pitch = snap_px ? std::max(qcw + 1.0f, std::floor(sx + 0.5f)) : sx;
                const float start_x = snap_px ? std::floor(x + 0.5f) : x;
                const float cy = y + ch * 0.5f;
                float sh_off = std::clamp(qcw * 0.2f, 0.5f, 1.6f);
                if (snap_px) sh_off = std::floor(sh_off + 0.5f);
                dst.reserve(len * 2);
                for (size_t ci = 0; ci < len; ++ci) {
                    if (s[ci] == ' ') continue;
                    uint32_t b0 = 0, b1 = 0;
                    hud_font::pack_glyph(s[ci], b0, b1);
                    const float gx = start_x + static_cast<float>(ci) * pitch + qcw * 0.5f;

                    InstanceData sh{};
                    sh.x = gx + sh_off;
                    sh.y = cy + sh_off;
                    sh.half_w = qcw * 0.5f;
                    sh.half_h = ch * 0.5f;
                    sh.shape_type = 5.0f;
                    sh.r = 0.0f; sh.g = 0.0f; sh.b = 0.0f; sh.a = 0.85f * a;
                    std::memcpy(&sh.br, &b0, sizeof(uint32_t));
                    std::memcpy(&sh.bg, &b1, sizeof(uint32_t));
                    dst.push_back(sh);

                    InstanceData g_inst{};
                    g_inst.x = gx;
                    g_inst.y = cy;
                    g_inst.half_w = qcw * 0.5f;
                    g_inst.half_h = ch * 0.5f;
                    g_inst.shape_type = 5.0f;
                    g_inst.r = r; g_inst.g = g; g_inst.b = b; g_inst.a = a;
                    std::memcpy(&g_inst.br, &b0, sizeof(uint32_t));
                    std::memcpy(&g_inst.bg, &b1, sizeof(uint32_t));
                    dst.push_back(g_inst);
                }
            };

            const double fps_val = (std::isfinite(hud.fps) && hud.fps >= 0.0) ? hud.fps : 0.0;
            const double avg_val = (std::isfinite(hud.fps_avg) && hud.fps_avg >= 0.0) ? hud.fps_avg : 0.0;
            const double low_val = (std::isfinite(hud.fps_1p_low) && hud.fps_1p_low >= 0.0) ? hud.fps_1p_low : 0.0;
            const double ms_val = (std::isfinite(hud.frame_ms) && hud.frame_ms >= 0.0) ? hud.frame_ms : 0.0;
            const double cap_val = (std::isfinite(hud.fps_limit) && hud.fps_limit > 0.0) ? hud.fps_limit : 0.0;

            const int fps_key[6] = {
                static_cast<int>(std::lround(fps_val)),
                static_cast<int>(std::lround(avg_val)),
                static_cast<int>(std::lround(low_val)),
                static_cast<int>(std::lround(ms_val * 100.0)),
                static_cast<int>(std::lround(cap_val)),
                static_cast<int>(width_)
            };
            bool fps_dirty = false;
            for (int ki = 0; ki < 6; ++ki) {
                if (fps_key[ki] != hud_fps_key_[ki]) {
                    fps_dirty = true;
                    hud_fps_key_[ki] = fps_key[ki];
                }
            }
            if (fps_dirty) {
                if (fps_key[1] > 0 && fps_key[2] > 0) {
                    if (fps_key[4] > 0) {
                        std::snprintf(l5, sizeof(l5), "FPS | %d  Avg %d  1%%L %d (%.2f ms)  cap %d",
                                      fps_key[0], fps_key[1], fps_key[2], fps_key[3] * 0.01, fps_key[4]);
                    } else {
                        std::snprintf(l5, sizeof(l5), "FPS | %d  Avg %d  1%%L %d (%.2f ms)",
                                      fps_key[0], fps_key[1], fps_key[2], fps_key[3] * 0.01);
                    }
                } else {
                    if (fps_key[4] > 0) {
                        std::snprintf(l5, sizeof(l5), "FPS | %d (%.2f ms)  cap %d",
                                      fps_key[0], fps_key[3] * 0.01, fps_key[4]);
                    } else {
                        std::snprintf(l5, sizeof(l5), "FPS | %d (%.2f ms)",
                                      fps_key[0], fps_key[3] * 0.01);
                    }
                }
                const float fcw = (W >= 1280.0f) ? 9.0f : 8.0f;
                const float fch = (W >= 1280.0f) ? 13.0f : 11.0f;
                const float fsx = (W >= 1280.0f) ? 11.0f : 9.5f;
                pack_cached_text(hud_fps_insts_, 18.0f, 118.0f, l5, fcw, fch, fsx, 0.45f, 1.00f, 0.58f, 0.95f);
            }

            const double cpu_val = (std::isfinite(hud.cpu_pct) && hud.cpu_pct >= 0.0) ? std::clamp(hud.cpu_pct, 0.0, 100.0) : -1.0;
            const double gpu_val = (std::isfinite(hud.gpu_pct) && hud.gpu_pct >= 0.0) ? std::clamp(hud.gpu_pct, 0.0, 100.0) : -1.0;
            const double ram_mb_val = (std::isfinite(hud.ram_mb) && hud.ram_mb >= 0.0) ? hud.ram_mb : -1.0;
            const double ram_pct_val = (std::isfinite(hud.ram_pct) && hud.ram_pct >= 0.0) ? std::clamp(hud.ram_pct, 0.0, 100.0) : -1.0;

            const int sys_key[5] = {
                (cpu_val >= 0.0) ? static_cast<int>(std::lround(cpu_val)) : -1,
                (gpu_val >= 0.0) ? static_cast<int>(std::lround(gpu_val)) : -1,
                (ram_mb_val >= 0.0) ? static_cast<int>(std::lround(ram_mb_val)) : -1,
                (ram_pct_val >= 0.0) ? static_cast<int>(std::lround(ram_pct_val)) : -1,
                static_cast<int>(width_)
            };
            bool sys_dirty = false;
            for (int ki = 0; ki < 5; ++ki) {
                if (sys_key[ki] != hud_sys_key_[ki]) {
                    sys_dirty = true;
                    hud_sys_key_[ki] = sys_key[ki];
                }
            }
            if (sys_dirty) {
                char cpu_s[16], gpu_s[16], ram_s[32], l5_sys[96];
                if (sys_key[0] >= 0) std::snprintf(cpu_s, sizeof(cpu_s), "%d%%", sys_key[0]);
                else std::snprintf(cpu_s, sizeof(cpu_s), "N/A");
                if (sys_key[1] >= 0) std::snprintf(gpu_s, sizeof(gpu_s), "%d%%", sys_key[1]);
                else std::snprintf(gpu_s, sizeof(gpu_s), "N/A");
                if (sys_key[2] >= 0 && sys_key[3] >= 0) {
                    std::snprintf(ram_s, sizeof(ram_s), "%dMB (%d%%)", sys_key[2], sys_key[3]);
                } else if (sys_key[2] >= 0) {
                    std::snprintf(ram_s, sizeof(ram_s), "%dMB", sys_key[2]);
                } else if (sys_key[3] >= 0) {
                    std::snprintf(ram_s, sizeof(ram_s), "%d%%", sys_key[3]);
                } else {
                    std::snprintf(ram_s, sizeof(ram_s), "N/A");
                }
                std::snprintf(l5_sys, sizeof(l5_sys), "SYS | CPU %s  GPU %s  RAM %s", cpu_s, gpu_s, ram_s);
                const float scw = (W >= 1280.0f) ? 8.0f : 7.0f;
                const float sch = (W >= 1280.0f) ? 11.0f : 10.0f;
                const float ssx = (W >= 1280.0f) ? 9.5f : 8.5f;
                pack_cached_text(hud_sys_insts_, 18.0f, 136.0f, l5_sys, scw, sch, ssx, 0.52f, 0.92f, 0.88f, 0.92f);
            }

            char l5b[96];
            std::snprintf(l5b, sizeof(l5b), "Cam:%s(F) VSync:%s(V) Hits:%s(H) HUD:F3",
                          hud.cam_fit ? "Fit(Z)" : (hud.cam_free ? "Free" : (hud.cam_locked ? "Lock" : "Smooth")),
                          hud.vsync ? "ON" : "OFF",
                          hud.hitsound ? "ON" : "OFF");
            char l5c[96];
            std::snprintf(l5c, sizeof(l5c), "Cap | %s%s",
                          hud.fps_limit > 0.0 ? "ON" : "OFF",
                          hud.fps_limit > 0.0 ? "  (F4 cycle)" : "  (F4 cycle, unlimited)");
            char l6[64];
            // 这一行是渲染器自己的统计：本帧实际画了多少块砖（撞到硬上限时才显示分母）
            if (dbg_full_) {
                std::snprintf(l6, sizeof(l6), "Drawn | %zu/%zu FULL%s", dbg_tiles_,
                              static_cast<size_t>(inst_cap_ - 6144), dbg_ov_ ? " OV" : "");
            } else {
                std::snprintf(l6, sizeof(l6), "Drawn | %zu%s", dbg_tiles_, dbg_ov_ ? " OV" : "");
            }

            draw_text(18.0f, 16.0f, l1, 10.0f, 14.0f, 12.0f, 0.96f, 0.97f, 1.00f, 1.0f);
            draw_text(18.0f, 38.0f, l2, 10.0f, 14.0f, 12.0f, 0.72f, 0.92f, 1.00f, 1.0f);
            draw_text(18.0f, 60.0f, l3, 10.0f, 14.0f, 12.0f, 1.00f, 0.84f, 0.30f, 1.0f);
            draw_text(18.0f, 78.0f, l3b, 8.0f, 11.0f, 9.5f, 0.80f, 0.86f, 0.95f, 0.90f);
            draw_text(18.0f, 96.0f, l4, 10.0f, 14.0f, 12.0f, 0.94f, 0.96f, 1.00f, 1.0f);
            for (const auto& inst : hud_fps_insts_) {
                if (instances_.size() + tile_span >= inst_cap_) break;
                instances_.push_back(inst);
            }
            for (const auto& inst : hud_sys_insts_) {
                if (instances_.size() + tile_span >= inst_cap_) break;
                instances_.push_back(inst);
            }
            draw_text(18.0f, 154.0f, l5c, 8.0f, 11.0f, 9.5f, 0.55f, 0.80f, 1.00f, 0.88f);
            draw_text(18.0f, 172.0f, l5b, 8.0f, 11.0f, 9.5f, 0.65f, 0.70f, 0.78f, 0.85f);
            draw_text(18.0f, 188.0f, l6, 8.0f, 11.0f, 9.5f, 0.65f, 0.78f, 0.95f, 0.85f);
            // 用户缩放读数（滚轮 / ↑↓ / HYPERORBIT_ZOOM 的生效值）。1e-4 ~ 1e4 全段都要读得出，
            // 所以按量级换格式；整谱俯视（Z）开着时标 FIT。
            {
                char l_zoom[64];
                const char* fit_tag = hud.cam_fit ? "  FIT(Z)" : "";
                if (user_zoom >= 1.0) {
                    std::snprintf(l_zoom, sizeof(l_zoom), "Zoom | %.2fx%s", user_zoom, fit_tag);
                } else if (user_zoom >= 0.01) {
                    std::snprintf(l_zoom, sizeof(l_zoom), "Zoom | %.3fx%s", user_zoom, fit_tag);
                } else {
                    std::snprintf(l_zoom, sizeof(l_zoom), "Zoom | %.5fx%s", user_zoom, fit_tag);
                }
                draw_text(18.0f, 224.0f, l_zoom, 8.0f, 11.0f, 9.5f, 0.65f, 0.78f, 0.95f, 0.85f);
            }
            // 轨道动画（F7）状态单独占一行：它改变的是画面本身，不该混在上面的灰字里。
            // 关掉时用琥珀色，一眼能看出"现在看到的不是动画本来的样子"。
            {
                char l7[40];
                std::snprintf(l7, sizeof(l7), "Anim | %s  (F7)", track_anim_on_ ? "ON" : "OFF");
                if (track_anim_on_) {
                    draw_text(18.0f, 206.0f, l7, 8.0f, 11.0f, 9.5f, 0.65f, 0.70f, 0.78f, 0.85f);
                } else {
                    draw_text(18.0f, 206.0f, l7, 8.0f, 11.0f, 9.5f, 1.00f, 0.78f, 0.30f, 0.95f);
                }
            }
        }

        // 2) Top-Right Telemetry (right-aligned, no background)
        {
            char r1[64], r2[64], r3[64];
            double kps_val = hud.kv ? hud.kv->kps() : 0.0;
            std::snprintf(r1, sizeof(r1), "TBPM | %.0f", hud.tbpm);
            std::snprintf(r2, sizeof(r2), "CBPM | %.2f", hud.cbpm);
            std::snprintf(r3, sizeof(r3), "KPS | %.2f", kps_val);

            auto draw_right = [&](float y, const char* s) {
                size_t len = std::strlen(s);
                float tw = (len > 0) ? ((len - 1) * 12.0f + 10.0f) : 0.0f;
                draw_text(W - 18.0f - tw, y, s, 10.0f, 14.0f, 12.0f, 0.96f, 0.97f, 1.00f, 1.0f);
            };
            draw_right(16.0f, r1);
            draw_right(38.0f, r2);
            draw_right(60.0f, r3);
        }

        // 3) Top-Center Progress Bar + "Perfect" + Purple Combo Counter
        {
            float bar_w = std::min(460.0f, W * 0.36f);
            float bar_x = W * 0.5f - bar_w * 0.5f;
            draw_rect(bar_x, 14.0f, bar_w, 5.0f, 2.5f,
                      0.25f, 0.26f, 0.30f, 0.55f,
                      0.25f, 0.26f, 0.30f, 0.55f);
            float fill_w = std::max(6.0f, bar_w * static_cast<float>(std::clamp(hud.progress_pct / 100.0, 0.0, 1.0)));
            draw_rect(bar_x, 14.0f, fill_w, 5.0f, 2.5f,
                      0.96f, 0.97f, 1.00f, 0.95f,
                      0.96f, 0.97f, 1.00f, 0.95f);

            // 原版这里是"这一下的判定结果"。60fps 下永远是档 0 ⇒ 逐字节仍是 "Perfect"。
            // 非档 0 用原版自己的短码（language 表 HitMarginShort.*：LP/L/TL/M），
            // 不再写 PERFECT/GREAT/GOOD/MISS —— 那套英文词和弹字的中文「完美！」语义重叠，
            // 看起来像"两个不同的完美"。
            static const char* kTopGradeText[5] = {"Perfect", "LP", "L", "TL", "M"};
            static const float kTopGradeCol[5][3] = {{1.00f, 1.00f, 1.00f},
                                                     {0.85f, 1.00f, 0.88f},
                                                     {1.00f, 0.95f, 0.55f},
                                                     {1.00f, 0.78f, 0.45f},
                                                     {1.00f, 0.48f, 0.48f}};
            const uint8_t lgr = (last_grade_ <= 4) ? last_grade_ : 0;
            draw_text(W * 0.5f, 34.0f, kTopGradeText[lgr], 14.0f, 20.0f, 17.0f,
                      kTopGradeCol[lgr][0], kTopGradeCol[lgr][1], kTopGradeCol[lgr][2], 0.98f, true);

            uint64_t combo = hud.kv ? hud.kv->total_hits() : hud.cur_tile;
            char combo_str[32];
            std::snprintf(combo_str, sizeof(combo_str), "%llu", static_cast<unsigned long long>(combo));
            double since_hit = hud.kv ? std::max(0.0, hud.time_sec - hud.kv->last_hit_sec()) : 1.0;
            float pop = (since_hit < 0.06) ? (1.0f + 0.14f * static_cast<float>(1.0 - since_hit / 0.06)) : 1.0f;
            draw_text(W * 0.5f, 64.0f, combo_str, 20.0f * pop, 28.0f * pop, 24.0f * pop,
                      0.78f, 0.62f, 1.00f, 1.0f, true);
        }

        // 4) Timing Scale & Precision Hit Error Dial (T20: semicircle gauge, moves below Combo when KeyViewer > 16 keys)
        {
            float cx = W * 0.5f;
            int kv_nkeys = hud.kv ? hud.kv->active_keys() : 8;
            float arc_cy = (kv_nkeys > 16) ? 168.0f : (H - 36.0f);
            float bar_y = arc_cy - 18.0f;
            const float arc_r = 46.0f;
            const float arc_thick = 7.0f;

            double m_total = 0.0, m_wsum = 0.0;
            {
                static const double kMW[5] = {1.0, 1.0, 0.75, 0.4, 0.0};
                for (int i = 0; i < 9; ++i) {
                    const int d = (i > 4) ? (i - 4) : (4 - i);
                    m_total += static_cast<double>(margin_count_[i]);
                    m_wsum += kMW[d] * static_cast<double>(margin_count_[i]);
                }
            }
            const double t_acc = (m_total > 0.0) ? (100.0 * m_wsum / m_total) : 100.0;
            char ts_lbl[64];
            if (hud.kv && !hud.kv->error_ticks().empty()) {
                std::snprintf(ts_lbl, sizeof(ts_lbl), "Timing Scale - %.0f%% (%+.1fms)",
                              t_acc, hud.kv->last_err_ms());
            } else {
                std::snprintf(ts_lbl, sizeof(ts_lbl), "Timing Scale - %.0f%%", t_acc);
            }
            draw_text(cx, arc_cy - arc_r - 22.0f, ts_lbl, 8.0f, 11.0f, 9.5f, 0.88f, 0.92f, 0.95f, 0.94f, true);

            // 7 段彩色半圆弧（从左 -PI 到右 0，每段 6 块旋转矩形无缝拼接）
            static const float seg_cols[7][3] = {
                {0.92f, 0.22f, 0.22f}, {0.95f, 0.55f, 0.18f}, {0.96f, 0.86f, 0.22f},
                {0.28f, 0.90f, 0.36f},
                {0.96f, 0.86f, 0.22f}, {0.95f, 0.55f, 0.18f}, {0.92f, 0.22f, 0.22f},
            };
            constexpr int kSub = 6;
            const float total_seg = static_cast<float>(7 * kSub);
            const float seg_arc_len = (static_cast<float>(PI) * arc_r) / total_seg + 1.2f;
            for (int s = 0; s < 7; ++s) {
                for (int j = 0; j < kSub; ++j) {
                    const float u = (static_cast<float>(s * kSub + j) + 0.5f) / total_seg;
                    const float ang = -static_cast<float>(PI) + u * static_cast<float>(PI); // -PI..0
                    const float px = cx + std::cos(ang) * arc_r;
                    const float py = arc_cy + std::sin(ang) * arc_r;
                    draw_rot_rect(px, py, seg_arc_len, arc_thick, ang + static_cast<float>(PI * 0.5), 0.0f,
                                  seg_cols[s][0], seg_cols[s][1], seg_cols[s][2], 0.92f,
                                  seg_cols[s][0], seg_cols[s][1], seg_cols[s][2], 0.92f);
                }
            }
            // 顶部中心 0ms 刻度
            draw_rect(cx - 1.0f, arc_cy - arc_r - 6.0f, 2.0f, 12.0f, 0.5f,
                      1.0f, 1.0f, 1.0f, 0.85f, 1.0f, 1.0f, 1.0f, 0.85f);

            // 历史误差刻度与主指针（-100ms..+100ms 映射 -PI/2..+PI/2）
            float latest_ang = -static_cast<float>(PI * 0.5);
            if (hud.kv) {
                const auto& ticks = hud.kv->error_ticks();
                for (size_t ti = 0; ti < ticks.size(); ++ti) {
                    const double age = std::max(0.0, hud.time_sec - ticks[ti].time_sec);
                    const float life = static_cast<float>(std::clamp(1.0 - age / 2.5, 0.0, 1.0));
                    if (life <= 0.04f) continue;
                    const float norm = static_cast<float>(std::clamp(ticks[ti].err_ms / 100.0, -1.0, 1.0));
                    const float tang = -static_cast<float>(PI * 0.5) + norm * static_cast<float>(PI * 0.46);
                    if (ti + 1 == ticks.size()) {
                        latest_ang = tang;
                    } else {
                        const float tx = cx + std::cos(tang) * arc_r;
                        const float ty = arc_cy + std::sin(tang) * arc_r;
                        draw_rot_rect(tx, ty, 2.0f, 11.0f, tang + static_cast<float>(PI * 0.5), 0.5f,
                                      1.0f, 1.0f, 1.0f, life * 0.7f,
                                      1.0f, 1.0f, 1.0f, life * 0.7f);
                    }
                }
            }
            const float needle_len = arc_r - 2.0f;
            draw_rot_rect(cx + std::cos(latest_ang) * (needle_len * 0.5f),
                          arc_cy + std::sin(latest_ang) * (needle_len * 0.5f),
                          needle_len, 2.4f, latest_ang, 1.0f,
                          1.0f, 1.0f, 1.0f, 0.96f, 1.0f, 1.0f, 1.0f, 0.96f);
            draw_rect(cx - 3.5f, arc_cy - 3.5f, 7.0f, 7.0f, 3.5f,
                      1.0f, 1.0f, 1.0f, 0.96f, 1.0f, 1.0f, 1.0f, 0.96f);

            // 9 个 margin 计数（原版 Timing Scale 下面那排数字）。
            // 之前中心用连击数、两侧直接写死 "0"，所以永远"全完美、周围 0"。
            // 现在 9 个都来自同一个 dt 直方图，按"离中心越远越差"排成一行（左早右晚）。
            // 排版按各自宽度依次摆放，数字变长（3→5 位）不会互相压住。
            {
                const float cw = 8.0f, pitch = 9.5f, gap = 6.0f;
                char sbuf[9][24];
                float sw[9];
                float total_w = gap * 8.0f;
                for (int i = 0; i < 9; ++i) {
                    std::snprintf(sbuf[i], sizeof(sbuf[i]), "%llu",
                                  static_cast<unsigned long long>(margin_count_[i]));
                    const float len = static_cast<float>(std::strlen(sbuf[i]));
                    sw[i] = (len > 0.0f) ? ((len - 1.0f) * pitch + cw) : 0.0f;
                    total_w += sw[i];
                }
                float x = cx - total_w * 0.5f;
                for (int i = 0; i < 9; ++i) {
                    const int d = (i > 4) ? (i - 4) : (4 - i);
                    static const float zone_col[5][3] = {
                        {0.28f, 0.96f, 0.45f},   // 0 完美：绿
                        {0.45f, 0.92f, 0.42f},
                        {0.96f, 0.86f, 0.22f},
                        {0.95f, 0.55f, 0.18f},
                        {0.92f, 0.22f, 0.22f}};
                    draw_text(x + sw[i] * 0.5f, bar_y + 18.0f, sbuf[i], cw, 12.0f, pitch,
                              zone_col[d][0], zone_col[d][1], zone_col[d][2], 0.95f, true);
                    x += sw[i] + gap;
                }
            }
        }

        // 5) Bottom Dynamic KeyViewer (2..68 vanilla ADOFAI keys by max BPM, non-overlapping lanes)
        if (hud.kv) {
            const int nkeys = std::max(2, hud.kv->active_keys());
            const float gap = (nkeys > 24) ? 1.5f : 3.0f;
            const float max_row_w = std::max(180.0f, W - 28.0f);
            const float pref_kw = (nkeys <= 8) ? 40.0f : 34.0f;
            const float kw = std::min(pref_kw, (max_row_w - static_cast<float>(nkeys - 1) * gap) / static_cast<float>(nkeys));
            const float kh = (kw < 26.0f) ? 34.0f : 38.0f;
            const float step = kw + gap;
            const float keys_w = static_cast<float>(nkeys) * kw + static_cast<float>(nkeys - 1) * gap;
            const float total_kv_w = std::max(180.0f, keys_w);
            const float ox = (nkeys > 16) ? (W - keys_w) * 0.5f : 18.0f;
            const float row2_y = H - 14.0f - kh;
            const float row1_y = row2_y - 4.0f - kh;

            // Waterfall bars rising upward from row1_y using BPM-driven scroll_px
            constexpr float wf_height = 180.0f;
            const double cur_scroll = hud.kv->scroll_px();
            const float wf_bot = row1_y - 4.0f;
            const float wf_top_limit = wf_bot - wf_height;

            for (const auto& bar : hud.kv->waterfall_bars()) {
                if (bar.key_idx < 0 || bar.key_idx >= nkeys) continue;
                double end_px = bar.active ? cur_scroll : bar.end_px;
                float y_top = wf_bot - static_cast<float>(cur_scroll - bar.start_px);
                float y_bot = wf_bot - static_cast<float>(cur_scroll - end_px);
                y_top = std::max(y_top, wf_top_limit);
                y_bot = std::min(y_bot, wf_bot);
                float bh = y_bot - y_top;
                if (bh < 2.0f) continue;

                float dist_frac = std::clamp((wf_bot - y_bot) / wf_height, 0.0f, 1.0f);
                float alpha = std::clamp(1.0f - dist_frac * 0.78f, 0.14f, 0.92f);
                float pad_b = (kw < 24.0f) ? 1.0f : 2.0f;
                float bx = ox + static_cast<float>(bar.key_idx) * step + pad_b;
                draw_rect(bx, y_top, std::max(3.0f, kw - pad_b * 2.0f), bh, 2.0f,
                          0.66f, 0.30f, 0.98f, alpha,
                          0.82f, 0.55f, 1.00f, alpha * 0.8f);
            }

            auto fmt_compact_cnt = [](uint64_t cnt, bool compact, char* out, size_t n) {
                if (!compact || cnt < 1000ULL) {
                    std::snprintf(out, n, "%llu", static_cast<unsigned long long>(cnt));
                } else if (cnt < 1000000ULL) {
                    std::snprintf(out, n, "%lluk", static_cast<unsigned long long>(cnt / 1000ULL));
                } else {
                    std::snprintf(out, n, "%.1fM", cnt / 1000000.0);
                }
            };

            auto draw_key_cell = [&](float x, float y, float w, float h, const char* lbl, uint64_t cnt, bool pressed, bool accent = false) {
                float fr = pressed ? 0.68f : 0.06f;
                float fg = pressed ? 0.32f : 0.05f;
                float fb = pressed ? 0.98f : 0.12f;
                float fa = pressed ? 0.92f : 0.78f;
                float br = accent ? 0.85f : 0.65f;
                float bg = accent ? 0.60f : 0.35f;
                float bb = 1.00f;
                draw_rect(x, y, w, h, (w < 24.0f) ? 2.5f : 4.0f, fr, fg, fb, fa, br, bg, bb, 0.95f);

                float lbl_cw = std::clamp(w * 0.24f, 5.5f, 9.0f);
                float lbl_ch = std::clamp(h * 0.34f, 8.0f, 13.0f);
                float lbl_sx = lbl_cw + std::max(1.0f, lbl_cw * 0.22f);
                draw_text(x + w * 0.5f, y + 4.5f, lbl, lbl_cw, lbl_ch, lbl_sx,
                          1.0f, 1.0f, 1.0f, 1.0f, true);

                char cbuf[24];
                auto text_w = [](const char* t, float c, float s) {
                    const size_t n = std::strlen(t);
                    return n ? (static_cast<float>(n - 1) * s + c) : 0.0f;
                };
                const float avail = std::max(8.0f, w - 6.0f);
                // 计数用 5x7 点阵，所以按整数倍放大：字格正好是整数像素，
                // 数字的笔画边缘不会被插值糊成一片（以前 6x9 是 1.2x1.29 的非整数格）。
                // 先试 2 倍（10x14，宽格用），放不下退 1 倍（5x7），最后才按宽度等比压。
                float cnt_cw = 5.0f, cnt_ch = 7.0f, cnt_sx = 7.0f;
                bool picked = false;
                for (float sc = 2.0f; sc >= 1.0f && !picked; sc -= 1.0f) {
                    const float c = 5.0f * sc, s2 = c + 2.0f * sc;
                    // 2 倍只用在高一点的格子（Row2 的 KPS/Total），窄键位仍用 1 倍
                    if (sc > 1.0f && (h < 32.0f || w < 26.0f)) continue;
                    fmt_compact_cnt(cnt, w < 28.0f, cbuf, sizeof(cbuf));
                    if (text_w(cbuf, c, s2) > avail && cnt >= 1000ULL) {
                        fmt_compact_cnt(cnt, true, cbuf, sizeof(cbuf));
                    }
                    if (text_w(cbuf, c, s2) <= avail) {
                        cnt_cw = c; cnt_sx = s2; cnt_ch = 7.0f * sc; picked = true;
                    }
                }
                if (!picked) {
                    fmt_compact_cnt(cnt, true, cbuf, sizeof(cbuf));
                    cnt_cw = 5.0f; cnt_sx = 7.0f; cnt_ch = 7.0f;
                    const float tw = text_w(cbuf, cnt_cw, cnt_sx);
                    if (tw > avail) {
                        const float k = avail / tw;
                        cnt_cw = std::max(2.6f, cnt_cw * k);
                        cnt_sx = std::max(cnt_cw + 0.8f, cnt_sx * k);
                    }
                }
                // 缩到最小字宽还放不下（68 键这种 17px 窄格）就干脆不画计数：
                // 画出去只会压到右边的键位，看上去是一长串糊连在一起。
                if (text_w(cbuf, cnt_cw, cnt_sx) <= avail) {
                    draw_text(x + w * 0.5f, y + h - cnt_ch - 3.0f, cbuf, cnt_cw, cnt_ch, cnt_sx,
                              pressed ? 1.0f : 0.82f, pressed ? 1.0f : 0.85f, 0.96f, 0.95f, true);
                }
            };

            // Row 1: all active keys in one row (each has its own exclusive waterfall lane)
            for (int k = 0; k < nkeys; ++k) {
                draw_key_cell(ox + k * step, row1_y, kw, kh,
                              hud.kv->key_label(k), hud.kv->key_count(k), hud.kv->key_pressed(k));
            }

            // Row 2: [KPS] + [Total] cleanly aligned beneath (capped width when wide)
            float row2_w = std::min(total_kv_w, 340.0f);
            float row2_x = (nkeys > 16) ? (W - row2_w) * 0.5f : ox;
            float half_w = (row2_w - 4.0f) * 0.5f;
            draw_key_cell(row2_x, row2_y, half_w, kh, "KPS", static_cast<uint64_t>(std::llround(hud.kv->kps())), false, true);
            draw_key_cell(row2_x + half_w + 4.0f, row2_y, half_w, kh, "Total", hud.kv->total_hits(), false, true);
            if (EngineConfig::get().raw("HYPERORBIT_KVDBG"))
                std::fprintf(stderr, "[KV] inst=%zu tile_span=%zu cap=%zu nkeys=%d total=%llu base=%zu extra=%zu phys_end=%zu direct=%d\n",
                             instances_.size(), tile_span, inst_cap_, nkeys,
                             static_cast<unsigned long long>(hud.kv->total_hits()),
                             tile_base, tile_extra, tile_phys_end, tile_direct ? 1 : 0);
        }
    }
}

// build_upload —— 旧 render.inl 4147-4277
void D3D12Renderer::build_upload(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud) {
    auto& aspect = c.aspect;
    auto& cam_x = c.cam_x;
    auto& cam_y = c.cam_y;
    auto& dfc = c.dfc;
    auto& fc = c.fc;
    auto& frame_idx = c.frame_idx;
    auto& hud_inst_begin = c.hud_inst_begin;
    auto& inst_total = c.inst_total;
    auto& offset_bytes = c.offset_bytes;
    auto& popup_offset_bytes = c.popup_offset_bytes;
    auto& prof = c.prof;
    auto& px_per_unit = c.px_per_unit;
    auto& rot_rad = c.rot_rad;
    auto& t_build = c.t_build;
    auto& t_upload = c.t_upload;
    auto& tex_mode = c.tex_mode;
    auto& tile_base = c.tile_base;
    auto& tile_direct = c.tile_direct;
    auto& tile_extra = c.tile_extra;
    auto& tile_parts_used = c.tile_parts_used;
    auto& tile_phys = c.tile_phys;
    auto& tile_phys_end = c.tile_phys_end;
    auto& tile_tex_h = c.tile_tex_h;
    auto& tilenone_h = c.tilenone_h;
    auto& gem_h = c.gem_h;
    auto& units_half_h = c.units_half_h;
    auto& units_half_w = c.units_half_w;

c.t_build = prof ? prof_now_ms() : 0.0;
    if (prof) {
        const long long hud_used = static_cast<long long>(instances_.size() - hud_inst_begin);
        g_prof.counters[4] += hud_used;
        if (hud_used > g_prof.counters[5]) g_prof.counters[5] = hud_used;
    }
    if (EngineConfig::get().raw("HYPERORBIT_DBG")) std::fprintf(stderr, "[Dbg] build done inst=%zu\n", instances_.size());
    const size_t slice_bytes = inst_cap_ * sizeof(InstanceData);
    const size_t popup_slice_bytes = popup_cap_ * sizeof(InstanceData);
c.offset_bytes = static_cast<size_t>(frame_idx) * slice_bytes;
c.popup_offset_bytes = static_cast<size_t>(frame_idx) * popup_slice_bytes;
    // 前缀 → 砖块各段 → 后缀，三段式直写上传缓冲（并行那帧砖块实例不在 instances_ 里，
    // 但写进 GPU 缓冲后的字节布局与"拼接好的一条数组"完全一致）
c.inst_total = instances_.size() + tile_extra;
    if (tile_extra > 0 && tile_parts_used > 0) {
        InstanceData* dst = reinterpret_cast<InstanceData*>(inst_mapped_ + offset_bytes);
        const size_t tail = instances_.size() - tile_base;
        if (tile_direct) {
            // 砖块实例在发射时就已经写进这一帧的映射内存了，这里只剩流里的前后两小段
            // （事件图标、拖尾、行星、前景，一般几千条），一两百微秒的事。
            if (tile_base > 0) {
                std::memcpy(dst, instances_.data(), tile_base * sizeof(InstanceData));
            }
            if (tail > 0) {
                std::memcpy(dst + tile_phys_end, instances_.data() + tile_base,
                            tail * sizeof(InstanceData));
            }
        } else {
            // 兜底路径（预留区放不下时退回按段缓存）：几段并行拷进 WC 内存
            const unsigned npart = tile_parts_used;
            run_parallel(npart, [&](unsigned t) {
                const auto& p = par_buf_[t];
                if (!p.empty()) {
                    std::memcpy(dst + tile_phys[t], p.data(), p.size() * sizeof(InstanceData));
                }
                if (t == 0) {
                    if (tile_base > 0) {
                        std::memcpy(dst, instances_.data(), tile_base * sizeof(InstanceData));
                    }
                    if (tail > 0) {
                        std::memcpy(dst + tile_phys_end, instances_.data() + tile_base,
                                    tail * sizeof(InstanceData));
                    }
                }
            });
        }
    } else if (!instances_.empty()) {
        const size_t bytes = instances_.size() * sizeof(InstanceData);
        if (bytes >= (4u << 20)) {
            // 图标/事件在场时走单线程发射，但 20 多 MB 的整块上传仍然可以切四条线程。
            const unsigned k = 4;
            const size_t per = (instances_.size() + k - 1) / k;
            InstanceData* d = reinterpret_cast<InstanceData*>(inst_mapped_ + offset_bytes);
            const InstanceData* s = instances_.data();
            run_parallel(k, [&](unsigned t) {
                const size_t lo = per * t;
                const size_t hi = std::min(instances_.size(), lo + per);
                if (lo < hi) std::memcpy(d + lo, s + lo, (hi - lo) * sizeof(InstanceData));
            });
        } else {
            std::memcpy(inst_mapped_ + offset_bytes, instances_.data(), bytes);
        }
    }
    if (!popup_instances_.empty()) {
        std::memcpy(popup_mapped_ + popup_offset_bytes, popup_instances_.data(),
                    popup_instances_.size() * sizeof(InstanceData));
    }
c.t_upload = prof ? prof_now_ms() : 0.0;


    // HYPERORBIT_ROTSIGN=-1：把相机滚转的屏幕方向反过来。只为取证探针而存在（默认不改行为）：
    //   6.77 的 84 段拟合给出「原版滚转 ≈ 我们的镜像」，要么是求值路径差，要么是屏幕方向定义反了，
    //   这条开关用来一次性判定到底是哪一种。
    static const double k_rot_sign = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_ROTSIGN");
        return (s && std::atof(s) < 0.0) ? -1.0 : 1.0;
    }();
c.rot_rad = k_rot_sign * cam.rot_deg * (PI / 180.0);
c.fc = FrameConstants{};
    fc.cam_x = static_cast<float>(cam_x);
    fc.cam_y = static_cast<float>(cam_y);
    fc.cos_r = static_cast<float>(std::cos(rot_rad));
    fc.sin_r = static_cast<float>(std::sin(rot_rad));
    fc.scale_x = static_cast<float>(1.0 / units_half_w);
    fc.scale_y = static_cast<float>(1.0 / units_half_h);
    fc.px_per_unit = static_cast<float>(height_ / (2.0 * units_half_h));
    fc.inv_w = 1.0f / static_cast<float>(std::max(1, width_));
    fc.inv_h = 1.0f / static_cast<float>(std::max(1, height_));
    // SRC: scrFloor.cs:1652-1656 `material.SetColor("_ShadowColor", value4)`；条带 PS 的 alpha 剖面
    //   乘的是 _ShadowColor.a、颜色是 _ShadowColor.rgb。谱面 trackShadowColor 缺键时 vfx 已按风格填好默认。
    {
        float sc[4];
        unpack_rgba(vfx_.floor_shadow_color, sc);
        fc.shadow_rgba[0] = sc[0];
        fc.shadow_rgba[1] = sc[1];
        fc.shadow_rgba[2] = sc[2];
        fc.shadow_rgba[3] = sc[3];
    }
    // pad 编码：0=都不启用，1=只有砖面贴图，2=砖面贴图 + perlin 大尺度明暗
    // 装饰层独立投影（台账 6.110）：原版装饰挂在 BGStaticCam/BGMovingCam/OverlayCam（ortho 5.000，
    // 1080p 下 108 px/unit），**不吃游玩 zoom**。旧实现让装饰与砖共用 units_half_w/h，
    // 装饰随主相机正交投影缩放（scrVisualDecoration.cs:336-339 & scrDecoration.cs:178）。
    // HYPERORBIT_DECOFIX=1 可切回旧的固定 zoom=100 投影做 A/B。
c.dfc = fc;
    if (EngineConfig::get().raw("HYPERORBIT_CAL")) {
        std::fprintf(stderr, "[CAL] px_per_unit=%.3f scale=(%.7f,%.7f) cam=(%.2f,%.2f) ortho_our=%.4f\n",
                     static_cast<double>(dfc.px_per_unit), static_cast<double>(dfc.scale_x),
                     static_cast<double>(dfc.scale_y), static_cast<double>(dfc.cam_x),
                     static_cast<double>(dfc.cam_y), static_cast<double>(1.0f / dfc.scale_y));
    }
    {
        static const bool deco_fixed = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_DECOFIX");
            return s && std::string(s) == "1";
        }();
        if (deco_fixed) {
            static const double bg_ppu = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_BGPPU");
                double v = (s && *s) ? std::atof(s) : 162.0;
                if (v < 1.0) v = 162.0;
                return v;
            }();
            const double px_per_unit_bg = bg_ppu * (static_cast<double>(height_) / 1080.0);
            const double kBgHalfH = (static_cast<double>(height_) * 0.5) / px_per_unit_bg;
            dfc.scale_y = static_cast<float>(1.0 / kBgHalfH);
            dfc.scale_x = static_cast<float>(1.0 / (kBgHalfH * aspect));
            dfc.px_per_unit = static_cast<float>(px_per_unit_bg);
        }
    }
    fc.pad = 0.0f;
    if (builtin_sprites_[BS_TILE_TEX].res && !EngineConfig::get().raw("HYPERORBIT_TILETEX_OFF")) {
        fc.pad = 1.0f;
        if (builtin_sprites_[BS_PERLIN].res && !EngineConfig::get().raw("HYPERORBIT_PERLIN_OFF")) fc.pad = 2.0f;
    }
c.tile_tex_h = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    tile_tex_h.ptr += static_cast<SIZE_T>(2u + static_cast<UINT>(BS_TILE_TEX)) * srv_inc_;
    // 非 Standard 风格的砖面贴图（tex_floorTileNone → square，2×2 纯白），走独立的 t5 槽
c.tilenone_h = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    tilenone_h.ptr += static_cast<SIZE_T>(2u + static_cast<UINT>(BS_TILE_CEMENT)) * srv_inc_;
    // 6.506 Gems 整砖 sprite 贴图（tex_gem → gem_floorMesh.png），独立 t6 槽
c.gem_h = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    gem_h.ptr += static_cast<SIZE_T>(2u + static_cast<UINT>(BS_GEM_TEX)) * srv_inc_;
    // ChangeTrack 的 trackTexture：本帧按需把用到的自定义砖面贴图传上显存（最多 32MB 级别）
    if (tex_mode) {
        int tex_budget = static_cast<int>(chart.track_textures.size());
        for (size_t i = 0; i < chart.track_textures.size(); ++i) {
            ensure_track_texture(chart, static_cast<int32_t>(i) + 1, frame_idx, tex_budget);
        }
    }

}

static PostConstants build_pc_impl(
    const D3D12Renderer::FrameCtx& c, const VfxState& v, float copy_mode_in, bool use_half,
    const HudStats& hud, const CameraState& cam, const CameraState& pmb, double mb_psize,
    int width, int height, UINT bloom_tw, UINT bloom_th, ID3D12Resource* bloom_rt, bool mb_prev_valid)
{
    const auto& fc = c.fc;
    PostConstants pc{};
    pc.time_sec = static_cast<float>(hud.time_sec);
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
    if (EngineConfig::get().raw("HYPERORBIT_FORCEGRAY")) pc.grayscale = 1.0f;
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
    // 6.398：Colors_Brightness（单参数 B）
    pc.cbright_on  = v.cbright_on ? 1.0f : 0.0f;
    pc.cbright_val = v.cbright_val;
    // 6.399：Colors_BleachBypass（单参数 V）
    pc.cbleach_on  = v.cbleach_on ? 1.0f : 0.0f;
    pc.cbleach_val = v.cbleach_val;
    // 6.402：Color_Noise（单参数 _Noise，可负；组件值 = 百分比/100）
    // 6.405：TV_Artefact
    pc.tar_on    = v.tar_on ? 1.0f : 0.0f;
    if (EngineConfig::get().raw("HYPERORBIT_NOTAR")) pc.tar_on = 0.0f;   // 调试：跳过 TV_Artefact（已验证 68s 原版 en=False）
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
    pc.tvh_cryp  = v.tvh_cryp;
    pc.tvh_para  = v.tvh_para;
    pc.tvh_cali  = v.tvh_cali;
    pc.tvh_white = v.tvh_white;
    pc.tvh_time  = v.tvh_time;
    // 6.413：TV_Noise
    pc.tvq_on   = v.tvq_on ? 1.0f : 0.0f;
    pc.tvq_fade = v.tvq_fade;
    if (const char* fv = std::getenv("HYPERORBIT_TVQ_FADE")) pc.tvq_fade = static_cast<float>(std::atof(fv));
    pc.tvq_time = v.tvq_time;
    // 6.412：Dream2
    pc.dd2_on    = v.dd2_on ? 1.0f : 0.0f;
    if (EngineConfig::get().raw("HYPERORBIT_NODD2")) pc.dd2_on = 0.0f;   // 调试：跳过 Distortion_Dream2
    pc.dd2_dist  = v.dd2_dist;
    pc.dd2_speed = v.dd2_speed;
    pc.dd2_time  = v.dd2_time;
    // 6.411：Distortion_Flag
    pc.dfg_on   = v.dfg_on ? 1.0f : 0.0f;
    pc.dfg_dist = v.dfg_dist;
    pc.dfg_time = v.dfg_time;
    if (EngineConfig::get().raw("HYPERORBIT_FDBG"))
        std::fprintf(stderr, "[Ctvq] t=%.3f on=%.0f fade=%.4f time=%.2f\n",
                     hud.time_sec, static_cast<double>(pc.tvq_on), static_cast<double>(pc.tvq_fade),
                     static_cast<double>(pc.tvq_time));
    if (EngineConfig::get().raw("HYPERORBIT_FDBG"))
        std::fprintf(stderr, "[Cdd2] t=%.3f on=%.0f dist=%.3f speed=%.3f time=%.2f\n",
                     hud.time_sec, static_cast<double>(pc.dd2_on), static_cast<double>(pc.dd2_dist),
                     static_cast<double>(pc.dd2_speed), static_cast<double>(pc.dd2_time));
    if (EngineConfig::get().raw("HYPERORBIT_FDBG"))
        std::fprintf(stderr, "[Cdfg] t=%.3f on=%.0f dist=%.3f time=%.3f\n",
                     hud.time_sec, static_cast<double>(pc.dfg_on),
                     static_cast<double>(pc.dfg_dist), static_cast<double>(pc.dfg_time));
    if (EngineConfig::get().raw("HYPERORBIT_FDBG"))
        std::fprintf(stderr, "[Ctvh] t=%.3f on=%.0f cryp=%.2f para=%.2f cali=%.2f white=%.2f time=%.2f\n",
                     hud.time_sec, static_cast<double>(pc.tvh_on), static_cast<double>(pc.tvh_cryp),
                     static_cast<double>(pc.tvh_para), static_cast<double>(pc.tvh_cali),
                     static_cast<double>(pc.tvh_white), static_cast<double>(pc.tvh_time));
    if (EngineConfig::get().raw("HYPERORBIT_FDBG"))
        std::fprintf(stderr, "[Cgl2] t=%.3f on=%.0f amt=%.2f\n",
                     hud.time_sec, static_cast<double>(pc.gl2_on), static_cast<double>(pc.gl2_amt));
    if (EngineConfig::get().raw("HYPERORBIT_FDBG"))
        std::fprintf(stderr, "[Ctvd] t=%.3f on=%.0f d=%.2f rgb=%.3f tx=%.3f\n",
                     hud.time_sec, static_cast<double>(pc.tvd_on),
                     static_cast<double>(pc.tvd_dist), static_cast<double>(pc.tvd_rgb),
                     static_cast<double>(pc.tvd_time));
    if (EngineConfig::get().raw("HYPERORBIT_FDBG"))
        std::fprintf(stderr, "[Cctv] t=%.3f on=%.0f fade=%.2f int=%.2f spd=%.2f tx=%.3f\n",
                     hud.time_sec, static_cast<double>(pc.ctv_on),
                     static_cast<double>(pc.ctv_fade), static_cast<double>(pc.ctv_inten),
                     static_cast<double>(pc.ctv_speed), static_cast<double>(pc.ctv_time));
    if (EngineConfig::get().raw("HYPERORBIT_FDBG"))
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
    if (EngineConfig::get().raw("HYPERORBIT_FDBG"))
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
    if (EngineConfig::get().raw("HYPERORBIT_FDBG"))
        std::fprintf(stderr, "[Cdith] t=%.3f on=%.0f lv=%.1f d=(%.1f,%.1f)\n",
                     hud.time_sec, static_cast<double>(pc.cdith_on),
                     static_cast<double>(pc.cdith_level),
                     static_cast<double>(pc.cdith_lx), static_cast<double>(pc.cdith_ly));
    pc.cnoise_on  = v.cnoise_on ? 1.0f : 0.0f;
    if (EngineConfig::get().raw("HYPERORBIT_NOCNOISE")) pc.cnoise_on = 0.0f;   // 调试：跳过 Color_Noise
    pc.cnoise_val = v.cnoise_val;
    if (EngineConfig::get().raw("HYPERORBIT_FDBG"))
        std::fprintf(stderr, "[Cnoise] t=%.3f on=%.0f raw=%.1f v=%.4f\n",
                     hud.time_sec, static_cast<double>(pc.cnoise_on),
                     static_cast<double>(v.cnoise_val), static_cast<double>(pc.cnoise_val));
    pc.neon_on     = v.neon_on ? 1.0f : 0.0f;
    pc.led_on      = v.led_on ? 1.0f : 0.0f;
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
    // 6.373：FX_Glitch1 —— glitch 位即 FI（0.25 起，0 不是关；见 vfx.cpp 的 Glitch 分支）
    pc.glitch       = v.glitch_on ? v.filter_val[static_cast<size_t>(FilterType::Glitch)] : 0.0f;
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
    if (const char* ht = EngineConfig::get().raw("HYPERORBIT_HUET")) pc.hue_rotate = static_cast<float>(std::atof(ht));
    pc.bloom_thresh = v.bloom_threshold;
    pc.bloom_tex_x = bloom_tw ? (1.0f / static_cast<float>(bloom_tw)) : 0.0f;
    pc.bloom_tex_y = bloom_th ? (1.0f / static_cast<float>(bloom_th)) : 0.0f;
    pc.bloom_on = (v.bloom_intensity > 0.02f) && (bloom_rt != nullptr) &&
                  (bloom_tw > 1 && bloom_th > 1) && !EngineConfig::get().raw("HYPERORBIT_NOBLOOMRT") ? 1.0f : 0.0f;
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
        if (EngineConfig::get().raw("HYPERORBIT_NOGLOW")) pc.glow_on = 0.0f;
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
        if (EngineConfig::get().raw("HYPERORBIT_FDBG")) {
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
        pc.arcade_on = v.arcade_on ? 1.0f : 0.0f;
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
        // 组件的 _TimeX 从最近一次开启起累加（原版是组件自己的 age）。
        // hud.time_sec 是绝对 ns/1e9 的同一时间轴，所以直接用 arcade_t0_ns 换算。
        double at = hud.time_sec - static_cast<double>(v.arcade_t0_ns) / 1e9;
        pc.arcade_time = static_cast<float>(at < 0.0 ? 0.0 : at);
        {
            float sh = (v.ws_h_size >= 0.0f) ? (v.ws_h_size + 1.0f) : 0.0f;
            float sv = (v.ws_v_size >= 0.0f) ? (v.ws_v_size + 1.0f) : 0.0f;
            float smh = (v.ws_h_smooth > 0.0f) ? v.ws_h_smooth : 0.0f;
            float smv = (v.ws_v_smooth > 0.0f) ? v.ws_v_smooth : 0.0f;
            pc.ws_h = sh + 1000.0f * smh;
            pc.ws_v = sv + 1000.0f * smv;
            if (EngineConfig::get().raw("HYPERORBIT_FDBG")) {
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
        const char* e = EngineConfig::get().raw("HYPERORBIT_SHOWBLOOM");
        pc.show_bloom = e ? std::strtof(e, nullptr) : 0.0f;
    }
    if (EngineConfig::get().raw("HYPERORBIT_FSUM")) {   // 调试：打印本帧全部滤镜值（非 0 才打）        std::fprintf(stderr, "[Fsum] t=%.3f", hud.time_sec);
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
    if (EngineConfig::get().raw("HYPERORBIT_NOCHROMA")) pc.chroma_on = 0.0f;   // 调试：跳过 Chromatical2
    // 6.235：shader 里的 `_Value` 是 **filter_Aberration / 100**（chromatical2_p1 的 CB 映射，
    //   见 1315 行注释）；vfx_ 里存的是谱面原值（86.56 原版 DumpFx `Aberration=2.000`）。
    //   不除 100 的话 off = 0.019*2.0*|q.x-0.5| ≈ 36px，整条砖链被染成黄蓝双影（实测过），
    //   原版只有 ~0.4px 的细彩边。
    pc.chroma_a = v.chroma_a * 0.01f;
    // 6.236 调试口：HYPERORBIT_CHROMASCALE 覆盖 0.01 这个「/100」折算，用同刻 |R-B| 分位数标定。
    if (const char* cs = EngineConfig::get().raw("HYPERORBIT_CHROMASCALE")) pc.chroma_a = v.chroma_a * static_cast<float>(std::atof(cs));
    pc.chroma_fade = v.chroma_fade;
    pc.chroma_zoom = v.chroma_zoom;
    pc.chroma_speed = v.chroma_speed;
    // 6.255 探针：HYPERORBIT_NOTV=1 强制关掉 Noise_TV_3（它会把 col 整块重写成 lerp(noise,main,w)+add*main）
    pc.tvn_on = (v.tvnoise_on && getenv("HYPERORBIT_NOTV") == nullptr) ? 1.0f : 0.0f;
    pc.tvn_fade = v.tvnoise_fade;
    pc.tvn_add = v.tvnoise_add;
    pc.tvn_dist = v.tvnoise_dist;
    pc.tvn_time = v.tvnoise_time;
    // 调试：HYPERORBIT_NOMASK=1 时第二段不乘 Arcade 的 m·sc（用来量「未衰减的 bloom 源」）
    if (copy_mode_in > 6.5) {
        const char* nm = EngineConfig::get().raw("HYPERORBIT_NOMASK");
        if (nm != nullptr && std::atoi(nm) != 0) pc.arcade_on = 0.0f;
    }
    pc.copy_mode = copy_mode_in;
    // 调试：HYPERORBIT_NOARCADE=1 直接关掉 Arcade 全部段（量「去掉白底增益后的真实场景」）
    if (const char* na = EngineConfig::get().raw("HYPERORBIT_NOARCADE")) { if (std::atoi(na) != 0) pc.arcade_on = 0.0f; }
    pc.blur_tex_x = 0.0f; pc.blur_tex_y = 0.0f; pc.blur_step = 0.0f; pc.blur_gain = 0.0f;
    if (v.blur_movie > 0.5f && v.blur_radius > 0.0f && !EngineConfig::get().raw("HYPERORBIT_NOBLUR")) {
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
        if (const char* bs = EngineConfig::get().raw("HYPERORBIT_BLURSTEP")) pc.blur_step = static_cast<float>(std::atof(bs));
    } else if (std::fabs(v.radial_blur) > 0.0001f && !EngineConfig::get().raw("HYPERORBIT_NOBLUR")) {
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
    pc.rad16_int = !EngineConfig::get().raw("HYPERORBIT_NOBLUR") ? v.radial16_blur : 0.0f;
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
    float mb_scale = v.filter_val[static_cast<size_t>(FilterType::MotionBlur)];    pc.mb_on = (mb_scale > 0.0001f && !EngineConfig::get().raw("HYPERORBIT_NOBLUR")) ? 1.0f : 0.0f;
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
    const double mb_px = pmb.world_x + v.shake_dx;
    const double mb_py = pmb.world_y + v.shake_dy;
    const double mb_prot = pmb.rot_deg;
    pc.mb_cx = static_cast<float>(mb_cx);
    pc.mb_cy = static_cast<float>(mb_cy);
    pc.mb_crot = static_cast<float>(mb_crot);
    pc.mb_csize = static_cast<float>(mb_uhh);
    pc.mb_px = static_cast<float>(mb_px);
    pc.mb_py = static_cast<float>(mb_py);
    pc.mb_prot = static_cast<float>(mb_prot);
    pc.mb_psize = static_cast<float>(mb_psize);
    pc.mb_aspect = static_cast<float>(mb_aspect);
    if (EngineConfig::get().raw("HYPERORBIT_MBDBG")) {
        std::fprintf(stderr, "[MB] on=%.1f scale=%.4f blur=%.3f mode=%.0f cam=(%.2f,%.2f,%.2f,%.3f) prev=(%.2f,%.2f,%.2f,%.3f) valid=%d\n",
                     static_cast<double>(pc.mb_on), static_cast<double>(pc.mb_scale),
                     static_cast<double>(pc.blur), static_cast<double>(blur_mode),
                     mb_cx, mb_cy, mb_crot, mb_uhh,
                     mb_px, mb_py, mb_prot, mb_psize, mb_prev_valid ? 1 : 0);
    }

    if (EngineConfig::get().raw("HYPERORBIT_DECOLIST") || (EngineConfig::get().raw("HYPERORBIT_DECODBG") && c.frame_idx < 2)) {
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
void D3D12Renderer::record_world(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud) {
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
    auto& rot_rad = c.rot_rad;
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
    if (bg_vid_.visible && bg_vid_.has_frame && bg_vid_.tex.res && !hom_accum) {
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
    if (vfx_.bg_img_id >= 0 && !hom_accum &&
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
            static const float kBgPpu = 150.0f;
            const float iw = static_cast<float>(bgt.orig_w) / kBgPpu;
            const float ih = static_cast<float>(bgt.orig_h) / kBgPpu;
            const float scl = vfx_.bg_img_scaling;
            const int mode = static_cast<int>(vfx_.bg_img_mode);
            const bool loop = vfx_.bg_img_loop != 0;
            if (fw > 1e-6f && fh > 1e-6f && iw > 1e-6f && ih > 1e-6f) {
                SpriteConstants sc{};
                float half_w = fw * scl, half_h = fh * scl;   // FitToScreen
                float tile_x = 1.0f, tile_y = 1.0f;
                float ux = 2.0f * fw * scl, uy = 2.0f * fh * scl;  // 一个重复单位（世界单位）
                int cells = 1;                                     // 非平铺循环时的副本网格边长
                if (mode == 1) {
                    // Unscaled：size = imgSize（scrCustomBackgroundSprite.cs:80）
                    half_w = iw * 0.5f * scl;
                    half_h = ih * 0.5f * scl;
                    ux = iw * scl;
                    uy = ih * scl;
                    // 非平铺 + loopBG：原版另开 8 个 loopSprites，位置 = loopCoords[i]*(imgSize)，
                    //   即 3×3 邻格（scrCustomBackgroundSprite.cs:245-250 ToggleTiledAndLooping）
                    cells = loop ? 3 : 1;
                } else if (mode == 2) {
                    // Tiled：num = ceil(视口/imgSize)，向上取偶；size = num*imgSize，
                    //   looping 时 size = 3*vector2（:64-90）
                    auto even_up = [](float v) { int n = static_cast<int>(std::ceil(v)); if (n % 2) n++; return std::max(1, n); };
                    const int nx = even_up(2.0f * fw / iw);
                    const int ny = even_up(2.0f * fh / ih);
                    const float w = static_cast<float>(nx) * iw;
                    const float h = static_cast<float>(ny) * ih;
                    half_w = w * 0.5f * scl;
                    half_h = h * 0.5f * scl;
                    tile_x = static_cast<float>(nx) * (loop ? 3.0f : 1.0f);
                    tile_y = static_cast<float>(ny) * (loop ? 3.0f : 1.0f);
                    if (loop) { half_w *= 3.0f; half_h *= 3.0f; }
                }
                // 循环背景的整格步进：原版 LateUpdate 里相机越过 ±num3/±num4 就把整组 sprite
                //   平移一个重复单位（并改 parallax.posCamAtStart），视觉上等价于
                //   「组中心 = round(cam/单位)*单位」。mode 0 图铺满视口，步进看不出差别，直接置 0。
                const bool lock = vfx_.bg_img_lock_rot != 0;
                const double orot = cam.rot_deg * (PI / 180.0);
                const double step_x = (loop && mode != 0) ? static_cast<double>(ux) : 0.0;
                const double step_y = (loop && mode != 0) ? static_cast<double>(uy) : 0.0;
                const double cx0 = (step_x > 1e-9) ? std::round(cam_x / step_x) * step_x : 0.0;
                const double cy0 = (step_y > 1e-9) ? std::round(cam_y / step_y) * step_y : 0.0;
                sc.cam_x = lock ? 0.0f : static_cast<float>(cam_x);
                sc.cam_y = lock ? 0.0f : static_cast<float>(cam_y);
                // lockRot=true 时 sprite 是相机的子物体：世界空间里随相机转，但**屏幕空间里恒正立**。
                // 我们是把相机旋转烘进 sp 变换的，所以这里必须取 identity，否则转相机时四角出黑边。
                sc.cam_cos = lock ? 1.0f : static_cast<float>(std::cos(orot));
                sc.cam_sin = lock ? 0.0f : static_cast<float>(std::sin(orot));
                sc.scale_x = 1.0f / fw;
                sc.scale_y = 1.0f / fh;
                sc.sp_x = 0.0f;
                sc.sp_y = 0.0f;
                sc.half_w = half_w;
                sc.half_h = half_h;
                sc.sp_cos = 1.0f;
                sc.sp_sin = 0.0f;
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
                        double wx = cx0 + static_cast<double>(i) * ux;
                        double wy = cy0 + static_cast<double>(j) * uy;
                        if (lock) { wx -= cam_x; wy -= cam_y; }   // 屏幕空间：sprite 跟着相机走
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
    const double crotchet0 = 60.0 / std::max(1.0, std::abs(chart.settings.bpm));
    const double punch_dur = crotchet0 * 0.5;
    const double countdown_s = static_cast<double>(chart.countdown_ns) / 1e9;
    double punch_t0 = 0.0;
    int64_t punch_key = 0;
    if (t_now < countdown_s) {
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

    if (vfx_.default_bg_visible && !hom_accum) {
        constexpr float kPi = 3.14159265358979323846f;
        constexpr float kDegToRad = kPi / 180.0f;
        constexpr float kUnitScale = 1.5f;   // 1 HO 单位 = 1.5 Unity 世界单位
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
        {
            UINT c[4] = { 0u, 0u, 0u, 0u };
            cmd_->SetGraphicsRoot32BitConstants(5, 4, c, 0);
            cmd_->SetGraphicsRootShaderResourceView(4, ident_slots_->GetGPUVirtualAddress());
        }
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        cmd_->DrawInstanced(4, static_cast<UINT>(bg_flash_end), 0, 0);
    }
    if (bgsep && !hom_accum) {
        cmd_->OMSetRenderTargets(1, &main_rtv, FALSE, nullptr);
    } else if (c.bg_filter_active && !hom_accum && !bgsep && scene_rt_ && w1_rt_ &&
               post_pso_ && post_cb_upload_ && post_cb_mapped_) {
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

        const CameraState& pmb = prev_cam_ ? *prev_cam_ : cam;
        const double mb_psize = ortho_c_base() * (compute_eff_zoom(pmb.zoom, user_zoom) / 100.0);
        PostConstants bg_pc = build_pc_impl(c, bg_vfx_, 0.0f, false, hud, cam, pmb, mb_psize,
                                            width_, height_, bloom_tw_, bloom_th_, bloom_rt_, mb_prev_valid_);
        bg_pc.bloom_int = 0.0f;
        bg_pc.bloom_on = 0.0f;
        bg_pc.vignette = 0.0f;
        bg_pc.er_plane = 1.0f;

        if (c.post_cb_slot < kPostCbSlots) {
            const size_t off = (static_cast<size_t>(frame_idx) * kPostCbSlots + c.post_cb_slot) * POST_CB_BYTES;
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

        cmd_->OMSetRenderTargets(1, &main_rtv, FALSE, nullptr);
    }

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
        return (s && *s) ? std::atof(s) : 2.0;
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
            overlay_sprites_.size() + vfx_.fg_decos.size() + fg_text_draws_.size() +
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
    bool any_depth_mask = false;
    for (const auto& m : vfx_.mask_decos) {
        if (m.use_mask_depth) { any_depth_mask = true; break; }
    }
    auto ensure_mask_for_depth = [&](int32_t target_depth, D3D12_CPU_DESCRIPTOR_HANDLE restore_rtv) {
        if (!mask_rt_ || !sprite_pso_mask_write_) return;
        if (mask_built && (!any_depth_mask || mask_built_depth == target_depth)) return;
        const double t_mk0 = g_prof.on ? prof_now_ms() : 0.0;
        mask_built = true;
        mask_built_depth = target_depth;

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

        static const float kMaskPpu = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_DECO_PPU");
            return (s && *s) ? static_cast<float>(std::atof(s)) : 150.0f;
        }();
        for (const auto& m : vfx_.mask_decos) {
            if (m.use_mask_depth && (target_depth < m.mask_front_depth || target_depth > m.mask_back_depth)) continue;
            int mtid = ensure_deco_texture(chart, m.image_id, frame_idx, tex_budget);
            if (mtid < 0) continue;
            const GpuTexture& mgt = deco_textures_[mtid];
            float mhw = (static_cast<float>(mgt.orig_w) / kMaskPpu) * 0.5f * m.scale_x;
            float mhh = (static_cast<float>(mgt.orig_h) / kMaskPpu) * 0.5f * m.scale_y;
            if (m.lock_scale != 0) {
                float lock_mul = static_cast<float>(eff_zoom / base_zoom);
                mhw *= lock_mul;
                mhh *= lock_mul;
            }
            double mrot = static_cast<double>(m.rot_deg);
            if (m.rel_to != 1 && m.lock_rot != 0) mrot += cam.rot_deg;
            double mdrad = mrot * (PI / 180.0);
            SpriteConstants msc{};
            msc.cam_x = dfc.cam_x;
            msc.cam_y = dfc.cam_y;
            msc.cam_cos = dfc.cos_r;
            msc.cam_sin = dfc.sin_r;
            msc.scale_x = dfc.scale_x;
            msc.scale_y = dfc.scale_y;
            msc.sp_x = static_cast<float>(m.x);
            msc.sp_y = static_cast<float>(m.y);
            msc.half_w = mhw;
            msc.half_h = mhh;
            msc.sp_cos = static_cast<float>(std::cos(mdrad));
            msc.sp_sin = static_cast<float>(std::sin(mdrad));
            msc.tile_x = m.tile_x;
            msc.tile_y = m.tile_y;
            msc.rel_to = (m.rel_to == 1) ? 1.0f : 0.0f;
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
                          const std::vector<DepthSpriteDraw>& text_list) {
        if (list.empty() && p_begin >= p_end && text_list.empty()) return;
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
        UINT batch_slot = 0;
        uint8_t batch_blend = 0;
        size_t batch_start = 0;
        size_t batch_count = 0;
        bool inst_cb_bound = false;
        float bound_premul = -1.0f;
        static const bool kGrabOpt = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_GRABOPT");
            return !s || *s != '0';
        }();
        struct ProgDrawItem {
            SpriteConstants sc;
            UINT srv_slot;
            int x0, y0, x1, y1;
            int32_t depth;
            bool need_mask;
            bool need_grab;
        };
        std::vector<ProgDrawItem> prog_batch;
        bool prog_has_mask = false;
        bool prog_has_grab = false;
        int32_t prog_mask_depth = 0;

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

        auto flush_prog_batch = [&]() {
            if (prog_batch.empty()) return;
            D3D12_CPU_DESCRIPTOR_HANDLE cur_rtv = (bgsep && is_bg_pass) ? bg_rtv : main_rtv;
            if (prog_has_mask) {
                ensure_mask_for_depth(prog_mask_depth, cur_rtv);
            }
            if (prog_has_grab) {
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
            if (EngineConfig::get().raw("HYPERORBIT_BMDBG")) {
                std::fprintf(stderr, "[BMflush] tag=%s n=%d slot=%u blend=%d\n", stat_tag,
                             static_cast<int>(batch_count), batch_slot, static_cast<int>(batch_blend));
            }
            set_pso(get_sprite_inst_pso(batch_blend));
            set_root(sprite_i_root_sig_);
            const float want_premul = (batch_blend != 0) ? 1.0f : 0.0f;
            if (!inst_cb_bound || bound_premul != want_premul) {
                SpriteInstCB cb{};
                cb.cam_x = dfc.cam_x;
                cb.cam_y = dfc.cam_y;
                cb.cam_cos = dfc.cos_r;
                cb.cam_sin = dfc.sin_r;
                cb.scale_x = dfc.scale_x;
                cb.scale_y = dfc.scale_y;
                cb.premul = want_premul;
                if (EngineConfig::get().raw("HYPERORBIT_DEBUG_SCALE")) {
                    std::fprintf(stderr, "[VS] scale=(%.6f,%.6f) cam=(%.3f,%.3f)\n",
                                 static_cast<double>(cb.scale_x), static_cast<double>(cb.scale_y),
                                 static_cast<double>(cb.cam_x), static_cast<double>(cb.cam_y));
                }
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteInstCB) / 4, &cb, 0);
                inst_cb_bound = true;
                bound_premul = want_premul;
            }
            D3D12_GPU_DESCRIPTOR_HANDLE gh = spr_hbase;
            gh.ptr += static_cast<SIZE_T>(batch_slot) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(1, gh);
            cmd_->SetGraphicsRootShaderResourceView(
                2, sprite_i_upload_->GetGPUVirtualAddress()
                       + static_cast<UINT64>(frame_idx) * sprite_i_cap_ * sizeof(SpriteInst)
                       + static_cast<UINT64>(batch_start) * sizeof(SpriteInst));
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            cmd_->DrawInstanced(4, static_cast<UINT>(batch_count), 0, 0);
            if (prof) ++g_prof.c_inst_draw;
            batch_count = 0;
        };

        int ov_part_tex_budget = 8;
        size_t ov_pi = p_begin;
        size_t ov_ti = 0;
        while (ov_pi < p_end && vfx_.particles[ov_pi].image_id < 0) ++ov_pi;
        auto emit_part_overlay = [&](const ParticleItem& p) {
            int tid = ensure_deco_texture(chart, p.image_id, frame_idx, ov_part_tex_budget);
            if (tid < 0) return;
            const GpuTexture& gt = deco_textures_[tid];
            if (can_batch && sprite_i_used < sprite_i_cap_) {
                flush_prog_batch();
                if (batch_count > 0 && (gt.srv_slot != batch_slot || 0 != batch_blend)) {
                    flush_deco_batch();
                }
                if (batch_count == 0) {
                    batch_slot = gt.srv_slot;
                    batch_blend = 0;
                    batch_start = sprite_i_used;
                }
                SpriteInst& it = sprite_i_mapped_[static_cast<size_t>(frame_idx) * sprite_i_cap_ + sprite_i_used];
                it.x = p.x; it.y = p.y;
                it.half_w = p.size; it.half_h = p.size;
                it.cos_v = 1.0f; it.sin_v = 0.0f;
                it.r = p.r; it.g = p.g; it.b = p.b; it.a = p.a;
                it.tile_x = 1.0f; it.tile_y = 1.0f; it.rel_to = 0.0f; it.pad = 0.0f;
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
                sc.sp_cos = 1.0f; sc.sp_sin = 0.0f;
                sc.tile_x = 1.0f; sc.tile_y = 1.0f;
                sc.rel_to = 0.0f; sc.premul = 0.0f;
                sc.r = p.r; sc.g = p.g; sc.b = p.b; sc.a = p.a;
                set_pso(sprite_pso_alpha_);
                set_root(sprite_root_sig_);
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
                D3D12_GPU_DESCRIPTOR_HANDLE gh = spr_hbase;
                gh.ptr += static_cast<SIZE_T>(gt.srv_slot) * srv_inc_;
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
                if (batch_count > 0 && (slot != batch_slot || ws.blend_mode != batch_blend)) {
                    flush_deco_batch();
                }
                if (batch_count == 0) {
                    batch_slot = slot;
                    batch_blend = ws.blend_mode;
                    batch_start = sprite_i_used;
                }
                SpriteInst& it = sprite_i_mapped_[static_cast<size_t>(frame_idx) * sprite_i_cap_ + sprite_i_used];
                it.x = ws.x; it.y = ws.y;
                it.half_w = ws.half_w; it.half_h = ws.half_h;
                it.cos_v = c_v; it.sin_v = s_v;
                it.r = ws.r; it.g = ws.g; it.b = ws.b; it.a = ws.a;
                it.tile_x = ws.tile_u; it.tile_y = 1.0f; it.rel_to = 0.0f; it.pad = ws.uv_off_x;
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
                sc.rel_to = 0.0f; sc.premul = (ws.blend_mode != 0) ? 1.0f : 0.0f;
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
        auto flush_overlays_until = [&](int32_t target_depth, int32_t target_seq, bool all_remaining) {
            while (ov_pi < p_end || ov_ti < text_list.size()) {
                const bool p_ok = (ov_pi < p_end) &&
                    (all_remaining || (vfx_.particles[ov_pi].depth > target_depth) ||
                     (vfx_.particles[ov_pi].depth == target_depth && vfx_.particles[ov_pi].seq < target_seq));
                const bool t_ok = (ov_ti < text_list.size()) &&
                    (all_remaining || (text_list[ov_ti].depth > target_depth) ||
                     (text_list[ov_ti].depth == target_depth && text_list[ov_ti].seq < target_seq));
                if (!p_ok && !t_ok) break;
                bool pick_part = p_ok;
                if (p_ok && t_ok) {
                    const auto& pa = vfx_.particles[ov_pi];
                    const auto& tb = text_list[ov_ti];
                    pick_part = (pa.depth != tb.depth) ? (pa.depth > tb.depth) : (pa.seq < tb.seq);
                }
                if (pick_part) {
                    emit_part_overlay(vfx_.particles[ov_pi]);
                    ++ov_pi;
                    while (ov_pi < p_end && vfx_.particles[ov_pi].image_id < 0) ++ov_pi;
                } else {
                    emit_text_overlay(text_list[ov_ti]);
                    ++ov_ti;
                }
            }
        };

        for (const auto& d : list) {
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
            float zoom_mul = static_cast<float>(eff_zoom / 100.0);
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
            static const float kDecoPpu = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_DECO_PPU");
                // 台账 6.113：配套 162 px/单位(原版 1.5 砖/单位)，ppu 用 100*1.5=150，
                // 这样「贴图像素 → 世界尺寸」与「世界尺寸 → 屏幕像素」两步都按原版口径，尺寸不变、位置还原。
                return (s && *s) ? static_cast<float>(std::atof(s)) : 150.0f;
            }();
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
            // 6.267 受控实验开关：HYPERORBIT_DECOZ_EQ=1 时按「百分比 + 单轴0等比 + 双轴0不画」解释，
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
            float hw = (static_cast<float>(gt.orig_w) / kDecoPpu) * 0.5f * eff_sx;
            float hh = (static_cast<float>(gt.orig_h) / kDecoPpu) * 0.5f * eff_sy;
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
            const bool kDecoScrSize = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_DECOSCR");
                return s && *s == '1';
            }();
            if (d.rel_to == 1 && kDecoScrSize) {
                // 目标：装饰在屏幕上正好是「贴图px × scale/100」。NDC 半宽 = 屏半宽px / 屏半宽px，
                // 再除以 dfc.scale_x（世界→NDC 比例）换成 shader 里的 cam_space 量。
                const float ndc_hw = (static_cast<float>(gt.orig_w) * 0.5f * eff_sx) / (static_cast<float>(width_) * 0.5f);
                const float ndc_hh = (static_cast<float>(gt.orig_h) * 0.5f * eff_sy) / (static_cast<float>(height_) * 0.5f);
                hw = ndc_hw / dfc.scale_x;
                hh = ndc_hh / dfc.scale_y;
                // 诊断：HYPERORBIT_DECOFIXNDC=<NDC 半宽> 直接钉死尺寸，用来判定 GPU 路径本身是否正常。
                if (const char* fx = EngineConfig::get().raw("HYPERORBIT_DECOFIXNDC")) {
                    if (*fx) {
                        const float k = static_cast<float>(std::atof(fx));
                        hw = k / dfc.scale_x;
                        hh = k / dfc.scale_y;
                    }
                }
            }
            double sp_x = d.x;
            double sp_y = d.y;
            float lock_mul = 1.0f;
            float ortho_our = 1.0f / dfc.scale_y;   // 我方相机半高（我方单位，1 单位 = 1 砖）
            if (d.lock_scale != 0) {
                // 6.462（2026-12-19，源码 rectification of 6.461）：`camScaleMultiplier`
                //   = orthographicSize * 0.2 / (levelData.camZoom / 100)   [scrDecoration.cs:178]
                //   其中 **camZoom 就是谱面 `settings.zoom`**（本谱 500），不是运行时 20*ortho。
                //   6.461 把它当成 20*ortho=315.88 ⇒ 算出乘子恒 1 ⇒ 结论「无乘子」是错的，作废。
                //   原版 ortho（世界单位）= 我方半高 * 1.5（原版 1 砖 = 1.5 单位）。
                //   校验（t=68.176，ortho_orig=15.794，camZoom=500）：M = 15.794*0.2/5 = 0.6318，
                //   探针实测 lockScale 装饰 lsc = scale/*100 × 0.6318（631.769 / 63.177 / 0.979 三个都中），
                //   而非 lock 的 rainbow lsc = 2222/100 = 22.22 × 1.0。⇒ 乘子确实存在，且只作用于 lockScale。
                const float ortho_orig = ortho_our * 1.5f;
                const float cam_zoom = static_cast<float>(chart.settings.cam_zoom);
                lock_mul = ortho_orig * 0.2f / ((cam_zoom > 1.0f) ? cam_zoom / 100.0f : 1.0f);
                hw *= lock_mul;
                hh *= lock_mul;
            }
            if (EngineConfig::get().raw("HYPERORBIT_DECOLIST") || (EngineConfig::get().raw("HYPERORBIT_DECODBG") && c.frame_idx < 2)) {
                const char* nm = (static_cast<size_t>(d.image_id) < chart.image_names.size())
                                     ? chart.image_names[static_cast<size_t>(d.image_id)].c_str() : "?";
                // 注意：hw/hh 打印在 lock 乘子之后，即**屏上真实半尺寸**（6.461 曾在乘子前打印，读数全废）。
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
            if (d.rel_to != 1 && d.lock_rot != 0) {
                rot_deg += cam.rot_deg;
            }
            // 调试：HYPERORBIT_DECOSCREEN=1 打印该装饰在屏幕上的实际像素半宽/半高（含 rot 后的轴投影），
            // 用来核对「谱面 scale×贴图尺寸」到底落到多少像素，排除口径推理误差。
            if (EngineConfig::get().raw("HYPERORBIT_DECOSCREEN")) {
                const char* nm2 = (static_cast<size_t>(d.image_id) < chart.image_names.size())
                                      ? chart.image_names[static_cast<size_t>(d.image_id)].c_str() : "?";
                const double rc = std::cos(rot_deg * PI / 180.0), rs = std::sin(rot_deg * PI / 180.0);
                const double px_x = (std::abs(rc) * hw + std::abs(rs) * hh) * dfc.scale_x * 960.0;
                const double px_y = (std::abs(rs) * hw + std::abs(rc) * hh) * dfc.scale_y * 540.0;
                // 6.41x：给出去钳位（unclamped）的屏幕矩形，坐标 top-down、像素，可直接与 OrbitProbe
                //   装饰 dump 的 screenRectLBRT（Unity bottom-up）对拍：x0/x1 同向，y 需 1080 - y 互换。
                //   之前只打 half/full 尺寸、不给位置，导致"按面积比装饰"时把位移误算成尺寸差。
                double rx0 = 1e30, ry0 = 1e30, rx1 = -1e30, ry1 = -1e30;
                {
                    const double cxs[4] = {-1.0, 1.0, -1.0, 1.0};
                    const double cys[4] = {-1.0, -1.0, 1.0, 1.0};
                    for (int k = 0; k < 4; ++k) {
                        const double lx = cxs[k] * hw, ly = cys[k] * hh;
                        const double px_ = sp_x + lx * rc - ly * rs;
                        const double py_ = sp_y + lx * rs + ly * rc;
                        double csx = px_, csy = py_;
                        if (d.rel_to != 1) {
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
            // HYPERORBIT_BMALPHA0=1：实验 —— 把 bl>=1 的层的颜色与 alpha 全部清零后再画，
            // 用来判定「整屏被压暗」到底是这一层自己的颜色造成的，还是它的存在触发了别的机制。
            const bool kBMAlpha0 = d.blend_mode != 0 && EngineConfig::get().raw("HYPERORBIT_BMALPHA0") != nullptr;
            // HYPERORBIT_BMWHITE=1：实验 —— 把 bl>=1 层的颜色强制成纯白（保留正常混合），
            // 用于判定 instanced 通道对 bl=1 到底走的是 ADD（→整屏炸白）还是 ALPHA（→仍是一张小图）。
            const bool kBMWhite = d.blend_mode != 0 && EngineConfig::get().raw("HYPERORBIT_BMWHITE") != nullptr;
            const float pr = kBMWhite ? 1.0f : d.r;
            const float pg = kBMWhite ? 1.0f : d.g;
            const float pb = kBMWhite ? 1.0f : d.b;
            const float pa = kBMAlpha0 ? 0.0f : (kBMWhite ? 1.0f : d.a);
            // HYPERORBIT_BMGRAB=1：实验开关 —— 让 bl>=1 的层也走 prog（可编程混合）并把 src 换成 grab
            // （= 当前屏幕内容），用来验证原版 Hidden/BlendModes/*/Grab 的「dst + color*dst」语义。
            static const bool kBMGrab = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_BMGRAB");
                return s && *s == '1';
            }();
            // HYPERORBIT_BMPROG=1：实验 —— bl>=1 全部走可编程混合（Shader 内 dst+src），
            // 绕开 instanced 通道里疑似把 add 落成 alpha 的问题。
            static const bool kBMPProg = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_BMPROG");
                return s && *s == '1';
            }();
            const bool use_prog = (d.blend_mode >= 4 || ((kBMGrab || kBMPProg) && d.blend_mode >= 1) || need_mask) && sprite_pso_blend_ && grab_rt_ && mask_rt_ &&
                                  (need_post || scene_format_ == DXGI_FORMAT_R8G8B8A8_UNORM);
            // 诊断：HYPERORBIT_BMDBG=1 打印每条带混合模式的装饰实际走哪条路径（批 / 单绘 / prog）。
            if (d.blend_mode != 0 && EngineConfig::get().raw("HYPERORBIT_BMDBG")) {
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

                const CameraState& pmb = prev_cam_ ? *prev_cam_ : cam;
                const double mb_psize = ortho_c_base() * (compute_eff_zoom(pmb.zoom, user_zoom) / 100.0);
                PostConstants dpc = build_pc_impl(c, deco_filter_states_[static_cast<size_t>(d.deco_filter_idx)],
                                                  0.25f, false, hud, cam, pmb, mb_psize,
                                                  width_, height_, bloom_tw_, bloom_th_, bloom_rt_, mb_prev_valid_);
                dpc.src_mode = 1.0f;
                dpc.bloom_int = 0.0f;
                dpc.bloom_on = 0.0f;
                dpc.vignette = 0.0f;
                dpc.er_plane = 1.0f;

                if (c.post_cb_slot < kPostCbSlots) {
                    const size_t off = (static_cast<size_t>(frame_idx) * kPostCbSlots + c.post_cb_slot) * POST_CB_BYTES;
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
                sc.rel_to = (d.rel_to == 1) ? 1.0f : 0.0f;
                sc.premul = static_cast<float>(d.blend_mode + (need_mask ? (static_cast<int>(d.masking_type) * 16) : 0)
                                               + ((kBMGrab && d.blend_mode >= 1) ? 64 : 0));
                sc.r = pr; sc.g = pg; sc.b = pb; sc.a = pa;

                if (kGrabOpt && !has_deco_filt) {
                    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
                    if (!calc_screen_rect(sc.sp_x, sc.sp_y, hw, hh, sp_cos, sp_sin, d.rel_to == 1, x0, y0, x1, y1)) {
                        continue;
                    }
                    const bool need_grab = (d.blend_mode >= 1);
                    if (need_mask && any_depth_mask && prog_has_mask && d.depth != prog_mask_depth) {
                        flush_prog_batch();
                    }
                    if (need_grab && !prog_batch.empty()) {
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
                    }
                    if (need_grab) prog_has_grab = true;
                    prog_batch.push_back(ProgDrawItem{sc, gt.srv_slot, x0, y0, x1, y1, d.depth, need_mask, need_grab});
                } else {
                    D3D12_CPU_DESCRIPTOR_HANDLE cur_rtv = (bgsep && is_bg_pass) ? bg_rtv : main_rtv;
                    if (need_mask) {
                        ensure_mask_for_depth(d.depth, cur_rtv);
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
            } else if (can_batch && !has_deco_filt && sprite_i_used < sprite_i_cap_) {
                flush_prog_batch();
                if (batch_count > 0 && (gt.srv_slot != batch_slot || d.blend_mode != batch_blend)) {
                    flush_deco_batch();
                }
                if (batch_count == 0) {
                    batch_slot = gt.srv_slot;
                    batch_blend = d.blend_mode;
                    batch_start = sprite_i_used;
                }
                SpriteInst& it = sprite_i_mapped_[static_cast<size_t>(frame_idx) * sprite_i_cap_ + sprite_i_used];
                it.x = static_cast<float>(sp_x);
                it.y = static_cast<float>(sp_y);
                it.half_w = hw;
                it.half_h = hh;
                it.cos_v = sp_cos;
                it.sin_v = sp_sin;
                it.r = pr; it.g = pg; it.b = pb; it.a = pa;
                it.tile_x = d.tile_x;
                it.tile_y = d.tile_y;
                it.rel_to = (d.rel_to == 1) ? 1.0f : 0.0f;
                it.pad = 0.0f;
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
                sc.rel_to = (d.rel_to == 1) ? 1.0f : 0.0f;
                sc.premul = (d.blend_mode != 0) ? 1.0f : 0.0f;
                sc.r = pr; sc.g = pg; sc.b = pb; sc.a = pa;

                ID3D12PipelineState* blend_pso = sprite_pso_alpha_;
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
        // 逐帧擦掉累积，而不是擦整帧。见 docs\原版对齐台账.md 6.209。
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
                {
                    UINT c[4] = { 0u, 0u, 0u, 0u };
                    cmd_->SetGraphicsRoot32BitConstants(5, 4, c, 0);
                    cmd_->SetGraphicsRootShaderResourceView(4, ident_slots_->GetGPUVirtualAddress());
                }
                set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
                cmd_->DrawInstanced(4, static_cast<UINT>(bg_flash_end), 0, 0);
            }
            if (!kNoBgDraw) draw_decos(vfx_.bg_decos, "bg", 0, part_fg_begin, bg_text_draws_);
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

        const CameraState& pmb = prev_cam_ ? *prev_cam_ : cam;
        const double mb_psize = ortho_c_base() * (compute_eff_zoom(pmb.zoom, user_zoom) / 100.0);
        PostConstants bg_pc = build_pc_impl(c, bg_vfx_, 0.0f, false, hud, cam, pmb, mb_psize,
                                            width_, height_, bloom_tw_, bloom_th_, bloom_rt_, mb_prev_valid_);
        bg_pc.bloom_int = 0.0f;
        bg_pc.bloom_on = 0.0f;
        bg_pc.vignette = 0.0f;
        bg_pc.er_plane = 1.0f;

        if (c.post_cb_slot < kPostCbSlots) {
            const size_t off = (static_cast<size_t>(frame_idx) * kPostCbSlots + c.post_cb_slot) * POST_CB_BYTES;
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
                              float tex_ratio = 0.0f) {
        UINT len = 0;
        D3D12_GPU_VIRTUAL_ADDRESS va = 0;
        if (with_lut && col_lut_up_ && col_lut_cap_ > 0) {
            len = static_cast<UINT>(lut_len_);
            va = col_lut_up_->GetGPUVirtualAddress() +
                 static_cast<UINT64>(frame_idx) * col_lut_cap_ * 4 * sizeof(float);
        }
        if (va == 0) va = ident_slots_->GetGPUVirtualAddress();   // 占位（不会被采样）
        UINT c[4] = { len, slot_base, 0u, 0u };
        std::memcpy(&c[2], &tex_inv, sizeof(float));
        std::memcpy(&c[3], &tex_ratio, sizeof(float));
        cmd_->SetGraphicsRoot32BitConstants(5, 4, c, 0);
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
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        const UINT64 slots_base_off =
            static_cast<UINT64>(frame_idx) * tile_slots_cap_ * sizeof(uint32_t);
        cmd_->SetGraphicsRootShaderResourceView(3, tile_slots_up_->GetGPUVirtualAddress() + slots_base_off);
        bind_color_lut(true);
        static const char* tc_part_env = EngineConfig::get().raw("HYPERORBIT_TC_PART");
        const int tc_only = tc_part_env ? std::atoi(tc_part_env) : -1;
        static const char* tc_cap_env = EngineConfig::get().raw("HYPERORBIT_TC_CAP");
        const long tc_cap = tc_cap_env ? std::atol(tc_cap_env) : -1;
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
    };
    auto draw_inst_slots_tex = [&](size_t slot, size_t count, int32_t tid, float tscale) {
        if (count == 0) return;
        if (tid <= 0) { draw_inst_slots(slot, count); return; }
        set_pso(pso_);
        set_root(root_sig_);
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(FrameConstants) / 4, &fc, 0);
        cmd_->SetGraphicsRootShaderResourceView(1, inst_upload_->GetGPUVirtualAddress() + offset_bytes + slot * sizeof(InstanceData));
        cmd_->SetGraphicsRootShaderResourceView(3, ident_slots_->GetGPUVirtualAddress());
        cmd_->SetGraphicsRootDescriptorTable(2, tile_tex_handle(tid));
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
        sc.tile_x = 1.0f;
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
            SpriteInst& it = dst_base[n];
            it.x = ws.x; it.y = ws.y;
            it.half_w = ws.half_w; it.half_h = ws.half_h;
            // 同屏精灵的旋转大多是同一个值（弹字全部跟相机同角），缓存一下省两万次三角函数
            if (ws.rot_rad != last_rot) {
                last_rot = ws.rot_rad;
                last_cos = std::cos(ws.rot_rad);
                last_sin = std::sin(ws.rot_rad);
            }
            it.cos_v = last_cos; it.sin_v = last_sin;
            it.r = ws.r; it.g = ws.g; it.b = ws.b; it.a = ws.a;
            it.tile_x = ws.tile_u; it.tile_y = 1.0f; it.rel_to = 0.0f; it.pad = ws.uv_off_x;
            ++n;
        }
        const D3D12_GPU_DESCRIPTOR_HANDLE hbase = spr_hbase;
        size_t s = 0;
        while (s < list.size()) {
            const BuiltinSpriteDraw& h0 = list[s];
            size_t e = s + 1;
            while (e < list.size() && list[e].slot == h0.slot && list[e].blend_mode == h0.blend_mode) {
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
            D3D12_GPU_DESCRIPTOR_HANDLE gh = hbase;
            gh.ptr += static_cast<SIZE_T>(h0.slot) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(1, gh);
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
        for (const auto& it : items) {
            size_t pos;
            if (it.by_pos) {
                pos = std::min(std::max(it.pos, cursor), trail_mid);
            } else if (order_stream_ok_ && cursor < io_n) {
                // 插入点 = 第一条 order 更大的砖实例：飘层落在自己那块砖之后、下一块砖之前
                pos = draw_order::upper_index(inst_order_, cursor, io_n, it.order);
            } else {
                pos = trail_mid;   // 没有 order 流（并行/缓存/饱和路径）：退化到"砖之后"
            }
            pos = std::min(std::max(pos, cursor), trail_mid);
            draw_inst_range(cursor, pos);
            draw_sprite_one(*it.d);
            cursor = pos;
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
    draw_inst_range(trail_mid, world_end);
    draw_sprite_batch(overlay_sprites_);

    // 6.167：原版 FG Flash 的 sortingLayer 是 "FgFlash"，在 "Default" 之下——
    //   88.5 s 整屏灰罩（Default/50 的 tiled 云层）盖住了黑色 Flash，Invert 之后才得到 179 而不是纯白。
    //   所以 FG Flash 必须画在 FG 装饰之前。
    draw_inst_range(world_end, fg_flash_end);

    draw_decos(vfx_.fg_decos, "fg", part_fg_begin, vfx_.particles.size(), fg_text_draws_);

}

// record_post —— 旧 render.inl 5563-6042
void D3D12Renderer::record_post(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud) {
    auto& bgsep = c.bgsep;
    auto& cur_pso = c.cur_pso;
    auto& cur_root = c.cur_root;
    auto& cur_topo = c.cur_topo;
    auto& fc = c.fc;
    auto& frame_idx = c.frame_idx;
    auto& heaps = c.heaps;
    auto& hom_flash_pack = c.hom_flash_pack;
    auto& kDisplayDim = c.kDisplayDim;
    auto& need_post = c.need_post;
    auto& rtv = c.rtv;
    auto& scissor = c.scissor;
    auto& vp = c.vp;

    // ---- 以下 lambda 与本文件 build_frame 中的定义逐字相同（跨函数调用，复制以保持零行为差异）----
    auto set_topo = [&](D3D12_PRIMITIVE_TOPOLOGY t) { if (t != cur_topo) { cmd_->IASetPrimitiveTopology(t); cur_topo = t; } };
    auto set_pso = [&](ID3D12PipelineState* p) { if (p != cur_pso) { cmd_->SetPipelineState(p); cur_pso = p; } };
    auto set_root = [&](ID3D12RootSignature* r) { if (r != cur_root) { cmd_->SetGraphicsRootSignature(r); cur_root = r; } };

    // Pass 2: Post-process scene_rt_ -> backbuffer (只在需要后处理时执行)
    if (need_post) {
    // 6.176 两段后处理：Arcade 开启时两段（VideoBloom 吃 Arcade 抬亮后的输出）；
    // 6.453 路径2 探针：存在回采型 B 段（Chroma2 / Dream2）时也两段——单 PS 内位移段
    //   不能自读刚写的靶，必须两段 pass，B 段末段从 gPost（上游链结果）取样，替代恒采 gScene。
    //   已在主谱 65s(Contrast/灰雾/bloom)、105s(撕裂/白带) 强制两段对照，零可见回归、bloom 未塌陷。
    //   其余 B/C 回采段在 #14 逐支推广时纳入此判定。可用 HYPERORBIT_POSTSPLIT=0/1 显式覆盖。
    const char* ps_env = EngineConfig::get().raw("HYPERORBIT_POSTSPLIT");
    // 该不该切第二段，由 filter_order.h 的回采型名单裁决（别再在这里手写滤镜名）：
    // Arcade / Chromatical2 / Dream2 只要有一支在跑，就必须两段，B 段才能吃到上游链结果。
    const bool split_wanted = filter_order::needs_split({
        {"CameraFilterPack_TV_ARCADE", vfx_.arcade_on},
        {"CameraFilterPack_TV_Chromatical2", vfx_.chroma_on},
        {"CameraFilterPack_Distortion_Dream2", vfx_.dd2_on},
    });
    const char* sq_env0 = EngineConfig::get().raw("HYPERORBIT_SEQPASS");
    const bool seq_env = (sq_env0 == nullptr || std::atoi(sq_env0) != 0);
    // 开了顺序链就不再切两段：回采型（Chromatical2 / Dream2）在链上就是普通一趟，
    //   它的样本源天然是"上一趟的输出"，不需要再用 gPost 当中转（E043）。
    //   万一链自己回退（有表外滤镜），旧路径单趟近似仍能画，不会黑屏。
    const bool post_split = (post_rt_ != nullptr) &&
        (ps_env ? (std::atoi(ps_env) != 0) : (split_wanted && !seq_env));
    // 6.453 路径2 分组多段（#14 切片 a）：env 强制开启，默认关 ⇒ 现状两段/单段一字不动。
    //   P1(6.0) gScene→W1 → P2(8.0) W1→W2 → P3(9.0) W2→gPost → P4(7.2) gPost→backbuffer。
    //   HYPERORBIT_PN=1..4 逐 pass 观察（第 N pass 直写 backbuffer，跳过其后 pass），默认 4 全链。
    const char* ms_env = EngineConfig::get().raw("HYPERORBIT_MULTISPLIT");
    const bool multi_split = post_split && (w1_rt_ != nullptr) && (w2_rt_ != nullptr) &&
        (ms_env != nullptr && std::atoi(ms_env) != 0);
    const char* pn_env = EngineConfig::get().raw("HYPERORBIT_PN");
    const int pn = (pn_env != nullptr && std::atoi(pn_env) > 0) ? std::atoi(pn_env) : 4;
    const bool p1_only = (pn <= 1);
    const bool use_half = (vfx_.blur_movie > 0.5f) && (vfx_.blur_radius > 0.0f) &&
                          (vfx_.blur_fast >= 1.5f) && (half_rt_ != nullptr) &&
                          !EngineConfig::get().raw("HYPERORBIT_NOHALF") &&
                          !(EngineConfig::get().raw("HYPERORBIT_BLURMODEL") && std::atoi(EngineConfig::get().raw("HYPERORBIT_BLURMODEL")) == 1);
    if (EngineConfig::get().raw("HYPERORBIT_FDBG")) {
        std::fprintf(stderr, "[Pass] t=%.3f post_split=%d bloom_rt=%d post_rt=%d half=%d bw=%u bh=%u bl=%.3f thr=%.3f arcade=%d chroma=%d ca=%.3f cfade=%.3f\n",
                     hud.time_sec, post_split ? 1 : 0, bloom_rt_ ? 1 : 0, post_rt_ ? 1 : 0, use_half ? 1 : 0,
                     bloom_tw_, bloom_th_, static_cast<double>(vfx_.bloom_intensity),
                     static_cast<double>(vfx_.bloom_threshold), vfx_.arcade_on ? 1 : 0,
                     vfx_.chroma_on ? 1 : 0, static_cast<double>(vfx_.chroma_a), static_cast<double>(vfx_.chroma_fade));
    }

    auto build_pc = [&](float copy_mode_in, const VfxState& v) -> PostConstants {
        const CameraState& pmb = prev_cam_ ? *prev_cam_ : cam;
        const double mb_psize = ortho_c_base() * (compute_eff_zoom(pmb.zoom, user_zoom) / 100.0);
        return build_pc_impl(c, v, copy_mode_in, use_half, hud, cam, pmb, mb_psize,
                             width_, height_, bloom_tw_, bloom_th_, bloom_rt_, mb_prev_valid_);
    };
    uint32_t& post_cb_slot = c.post_cb_slot;
    auto bind_post_cb = [&](const PostConstants& p) {
        if (!post_cb_upload_ || !post_cb_mapped_ || post_cb_slot >= kPostCbSlots) {
            if (EngineConfig::get().raw("HYPERORBIT_FDBG"))
                std::fprintf(stderr, "[CBFAIL] slot=%u up=%d map=%d cm=%.2f\n", post_cb_slot,
                             post_cb_upload_ ? 1 : 0, post_cb_mapped_ ? 1 : 0, static_cast<double>(p.copy_mode));
            return;
        }
        const size_t off = (static_cast<size_t>(frame_idx) * kPostCbSlots + post_cb_slot) * POST_CB_BYTES;
        if (EngineConfig::get().raw("HYPERORBIT_FDBG"))
            std::fprintf(stderr, "[CB] slot=%u off=%zu cm=%.2f gray=%.3f\n", post_cb_slot, off,
                         static_cast<double>(p.copy_mode), static_cast<double>(p.grayscale));
        ++post_cb_slot;
        std::memcpy(post_cb_mapped_ + off, &p, sizeof(PostConstants));
        cmd_->SetGraphicsRootConstantBufferView(0, post_cb_upload_->GetGPUVirtualAddress() + off);
    };
    D3D12_RESOURCE_BARRIER rt_to_srv{};
    rt_to_srv.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    rt_to_srv.Transition.pResource = scene_rt_;
    rt_to_srv.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    rt_to_srv.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
    rt_to_srv.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    cmd_->ResourceBarrier(1, &rt_to_srv);
    if (bgsep) {
        D3D12_RESOURCE_BARRIER gb{};
        gb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        gb.Transition.pResource = bg_rt_;
        gb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        gb.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        gb.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmd_->ResourceBarrier(1, &gb);
        bg_in_srv_ = true;
    }

    // 原版 Blur_Movie 的 pass 跑在 1/FastFilter 分辨率上（IL：GetTemporary(w/ff, h/ff) → 糊 → 放大）。
    // 先把 scene 降采样到 half_rt_，blur 分支从它取样，这样高频细节是真的被丢掉了。
    // 切片 b：multi_split 时 half 改在 P2 后从 W2(gWork2) 重降采样（见 P2 后 pass），链前不从 gScene 采。
    if (use_half && !multi_split) {
        D3D12_CPU_DESCRIPTOR_HANDLE hrtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
        hrtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 1) * rtv_inc_;
        cmd_->OMSetRenderTargets(1, &hrtv, FALSE, nullptr);
        D3D12_VIEWPORT hvp{0.0f, 0.0f, static_cast<float>(std::max(1, width_ / 2)),
                           static_cast<float>(std::max(1, height_ / 2)), 0.0f, 1.0f};
        D3D12_RECT hsc{0, 0, std::max(1, width_ / 2), std::max(1, height_ / 2)};
        cmd_->RSSetViewports(1, &hvp);
        cmd_->RSSetScissorRects(1, &hsc);
        set_pso(post_pso_);
        set_root(post_root_sig_);
        cmd_->SetDescriptorHeaps(1, heaps);
        PostConstants pcd{};
        pcd.inv_w = fc.inv_w; pcd.inv_h = fc.inv_h;
        pcd.copy_mode = 1.0f;
        bind_post_cb(pcd);
        cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        cmd_->DrawInstanced(3, 1, 0, 0);

        D3D12_RESOURCE_BARRIER hb{};
        hb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        hb.Transition.pResource = half_rt_;
        hb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        hb.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        hb.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmd_->ResourceBarrier(1, &hb);
        half_in_srv_ = true;
    }

    // 6.62：VideoBloom 的 bright-pass 写 352×198 靶（t3）。这是 84 s 段"整屏红雾"的必要前提：
    //   bright-pass 必须在**降采样后的靶**上做，整流 (max(·-th,0)) 才会发生在盒平均之后。
    // 6.176 第一段：合成 + 滤镜 + Arcade + Glow → post_rt_（bloom 的源）
    if (multi_split) {
        // P1 (6.0)：gScene 合成 + 灰度/Aberration/ER/A 段 → W1
        if (w1_in_srv_) {
            D3D12_RESOURCE_BARRIER w1r{};
            w1r.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            w1r.Transition.pResource = w1_rt_;
            w1r.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            w1r.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            w1r.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
            cmd_->ResourceBarrier(1, &w1r);
            w1_in_srv_ = false;
        }
        {
            D3D12_CPU_DESCRIPTOR_HANDLE p1_rtv;
            if (p1_only) {
                p1_rtv = rtv; // 隔离：P1 直写 backbuffer，跳过 P4
            } else {
                p1_rtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
                p1_rtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 6) * rtv_inc_;
            }
            cmd_->OMSetRenderTargets(1, &p1_rtv, FALSE, nullptr);
            cmd_->RSSetViewports(1, &vp);
            cmd_->RSSetScissorRects(1, &scissor);
            set_pso(post_pso_); set_root(post_root_sig_);
            cmd_->SetDescriptorHeaps(1, heaps);
            PostConstants pc1 = build_pc(6.0f, vfx_);
            bind_post_cb(pc1);
            cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            cmd_->DrawInstanced(3, 1, 0, 0);
        }
        {
            D3D12_RESOURCE_BARRIER w1s{};
            w1s.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            w1s.Transition.pResource = w1_rt_;
            w1s.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            w1s.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
            w1s.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            cmd_->ResourceBarrier(1, &w1s);
            w1_in_srv_ = true;
        }

        // P2 (8.0)：W1 → Dream2 位移 → W2
        if (pn >= 2) {
        if (w2_in_srv_) {
            D3D12_RESOURCE_BARRIER w2r{};
            w2r.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            w2r.Transition.pResource = w2_rt_;
            w2r.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            w2r.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            w2r.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
            cmd_->ResourceBarrier(1, &w2r);
            w2_in_srv_ = false;
        }
        {
            D3D12_CPU_DESCRIPTOR_HANDLE p2_rtv = (pn == 2)
                ? rtv : [&]() {
                    D3D12_CPU_DESCRIPTOR_HANDLE h = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
                    h.ptr += static_cast<SIZE_T>(FRAME_COUNT + 7) * rtv_inc_;
                    return h;
                }();
            cmd_->OMSetRenderTargets(1, &p2_rtv, FALSE, nullptr);
            cmd_->RSSetViewports(1, &vp);
            cmd_->RSSetScissorRects(1, &scissor);
            set_pso(post_pso_); set_root(post_root_sig_);
            cmd_->SetDescriptorHeaps(1, heaps);
            PostConstants pc2 = build_pc(8.0f, vfx_);
            bind_post_cb(pc2);
            cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            cmd_->DrawInstanced(3, 1, 0, 0);
        }
        {
            D3D12_RESOURCE_BARRIER w2s{};
            w2s.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            w2s.Transition.pResource = w2_rt_;
            w2s.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            w2s.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
            w2s.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            cmd_->ResourceBarrier(1, &w2s);
            w2_in_srv_ = true;
        }
        } // P2 (8.0)

        // 切片 b（#14）：P2 后把 W2(gWork2) 降采样到 half，供 P3 Movie 核糊上游链结果。
        //   链前 gScene→half pass 在 multi_split 已跳过（6806），half 进入本 pass 时已是 RTV 态
        //   （上帧末 7096 复位），画完转 SRV 供 P3 gBlur 取样。
        if (use_half && pn >= 3) {
            D3D12_CPU_DESCRIPTOR_HANDLE hrtv2 = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
            hrtv2.ptr += static_cast<SIZE_T>(FRAME_COUNT + 1) * rtv_inc_;
            cmd_->OMSetRenderTargets(1, &hrtv2, FALSE, nullptr);
            D3D12_VIEWPORT hvp2{0.0f, 0.0f, static_cast<float>(std::max(1, width_ / 2)),
                                 static_cast<float>(std::max(1, height_ / 2)), 0.0f, 1.0f};
            D3D12_RECT hsc2{0, 0, std::max(1, width_ / 2), std::max(1, height_ / 2)};
            cmd_->RSSetViewports(1, &hvp2);
            cmd_->RSSetScissorRects(1, &hsc2);
            set_pso(post_pso_);
            set_root(post_root_sig_);
            cmd_->SetDescriptorHeaps(1, heaps);
            PostConstants ph2{};
            ph2.inv_w = fc.inv_w; ph2.inv_h = fc.inv_h;
            ph2.copy_mode = 1.6f;
            bind_post_cb(ph2);
            cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            cmd_->DrawInstanced(3, 1, 0, 0);

            D3D12_RESOURCE_BARRIER hb2{};
            hb2.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            hb2.Transition.pResource = half_rt_;
            hb2.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            hb2.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
            hb2.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            cmd_->ResourceBarrier(1, &hb2);
            half_in_srv_ = true;
        }

        // P3 (9.0)：W2 → Movie 核 → gPost
        if (pn >= 3) {
        if (post_in_srv_) {
            D3D12_RESOURCE_BARRIER pr{};
            pr.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            pr.Transition.pResource = post_rt_;
            pr.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            pr.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            pr.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
            cmd_->ResourceBarrier(1, &pr);
            post_in_srv_ = false;
        }
        {
            D3D12_CPU_DESCRIPTOR_HANDLE p3_rtv = (pn == 3)
                ? rtv : [&]() {
                    D3D12_CPU_DESCRIPTOR_HANDLE h = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
                    h.ptr += static_cast<SIZE_T>(FRAME_COUNT + 4) * rtv_inc_;
                    return h;
                }();
            cmd_->OMSetRenderTargets(1, &p3_rtv, FALSE, nullptr);
            cmd_->RSSetViewports(1, &vp);
            cmd_->RSSetScissorRects(1, &scissor);
            set_pso(post_pso_); set_root(post_root_sig_);
            cmd_->SetDescriptorHeaps(1, heaps);
            PostConstants pc3 = build_pc(9.0f, vfx_);
            bind_post_cb(pc3);
            cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            cmd_->DrawInstanced(3, 1, 0, 0);
        }
        {
            D3D12_RESOURCE_BARRIER ps{};
            ps.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            ps.Transition.pResource = post_rt_;
            ps.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            ps.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
            ps.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            cmd_->ResourceBarrier(1, &ps);
            post_in_srv_ = true;
        }
        } // P3 (9.0)
    }

    if (post_split && !multi_split) {
        if (post_in_srv_) {
            D3D12_RESOURCE_BARRIER pb{};
            pb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            pb.Transition.pResource = post_rt_;
            pb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            pb.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            pb.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
            cmd_->ResourceBarrier(1, &pb);
            post_in_srv_ = false;
        }
        D3D12_CPU_DESCRIPTOR_HANDLE prtv_h = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
        prtv_h.ptr += static_cast<SIZE_T>(FRAME_COUNT + 4) * rtv_inc_;
        cmd_->OMSetRenderTargets(1, &prtv_h, FALSE, nullptr);
        cmd_->RSSetViewports(1, &vp);
        cmd_->RSSetScissorRects(1, &scissor);
        set_pso(post_pso_);
        set_root(post_root_sig_);
        cmd_->SetDescriptorHeaps(1, heaps);
        PostConstants pa = build_pc(6.0f, vfx_);
        bind_post_cb(pa);
        cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        cmd_->DrawInstanced(3, 1, 0, 0);
        D3D12_RESOURCE_BARRIER pa2{};
        pa2.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        pa2.Transition.pResource = post_rt_;
        pa2.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        pa2.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        pa2.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmd_->ResourceBarrier(1, &pa2);
        post_in_srv_ = true;
    }

    const bool use_bloom_rt = (vfx_.bloom_intensity > 0.02f) && (bloom_rt_ != nullptr) &&
                              (bloom_tw_ > 1 && bloom_th_ > 1) &&
                              !EngineConfig::get().raw("HYPERORBIT_NOBLOOMRT");
    if (EngineConfig::get().raw("HYPERORBIT_BLDBG")) {
        std::fprintf(stderr, "[BL] t=%.3f use=%d int=%.3f thr=%.4f rt=%d %ux%u split=%d in_srv=%d\n",
                     hud.time_sec, use_bloom_rt ? 1 : 0,
                     static_cast<double>(vfx_.bloom_intensity),
                     static_cast<double>(vfx_.bloom_threshold),
                     bloom_rt_ ? 1 : 0, bloom_tw_, bloom_th_,
                     post_split ? 1 : 0, bloom_in_srv_ ? 1 : 0);
    }
    if (use_bloom_rt) {
        if (bloom_in_srv_) {
            D3D12_RESOURCE_BARRIER back{};
            back.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            back.Transition.pResource = bloom_rt_;
            back.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            back.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            back.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
            cmd_->ResourceBarrier(1, &back);
        }
        D3D12_CPU_DESCRIPTOR_HANDLE brtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
        brtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 2) * rtv_inc_;
        cmd_->OMSetRenderTargets(1, &brtv, FALSE, nullptr);
        D3D12_VIEWPORT bvp{0.0f, 0.0f, static_cast<float>(bloom_tw_),
                           static_cast<float>(bloom_th_), 0.0f, 1.0f};
        D3D12_RECT bsc{0, 0, static_cast<LONG>(bloom_tw_), static_cast<LONG>(bloom_th_)};
        cmd_->RSSetViewports(1, &bvp);
        cmd_->RSSetScissorRects(1, &bsc);
        set_pso(post_pso_);
        set_root(post_root_sig_);
        cmd_->SetDescriptorHeaps(1, heaps);
        PostConstants pcb{};
        pcb.time_sec = static_cast<float>(hud.time_sec);
        pcb.inv_w = fc.inv_w;   // 全屏 texel：5×5 盒采样的步长
        pcb.inv_h = fc.inv_h;
        pcb.copy_mode = post_split ? 2.5f : 2.0f;
        pcb.grayscale = vfx_.filter_val[static_cast<size_t>(FilterType::Grayscale)];
        pcb.grain = vfx_.filter_val[static_cast<size_t>(FilterType::Grain)];
        pcb.bloom_thresh = vfx_.bloom_threshold;
        // 6.173：bright-pass 的门限必须作用在**滤镜之后**的画面上（原版 VideoBloom 是滤镜链之后的组件）。
        //   86.5 实证：原版 bloom 吃的是被 Arcade 抬到 ~0.048 的整帧 ⇒ 全部越过 thr=0.01 ⇒ +1.11 倍 = 翻倍；
        //   我方旧实现拿 raw scene（≈0.016）先门限，绝大多数像素被砍 0 ⇒ 只加 +0.3。
        pcb.arcade_on = (post_split ? 0.0f : (vfx_.arcade_on ? 1.0f : 0.0f));   // 两段模式下 Arcade 已在第一段做完
        pcb.arcade_d = vfx_.arcade_d;
        pcb.arcade_time = static_cast<float>(vfx_.arcade_time);
        pcb.bloom_tex_x = 1.0f / static_cast<float>(bloom_tw_);
        pcb.bloom_tex_y = 1.0f / static_cast<float>(bloom_th_);
        {
            const char* e = EngineConfig::get().raw("HYPERORBIT_BPTEST");
            if (e != nullptr) {
                int m = std::atoi(e);
                pcb.show_bloom = (m <= 1) ? 3.0f : (m == 2 ? 3.5f : 3.9f);
            }
        }
        bind_post_cb(pcb);
        cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        cmd_->DrawInstanced(3, 1, 0, 0);

        D3D12_RESOURCE_BARRIER bb{};
        bb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        bb.Transition.pResource = bloom_rt_;
        bb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        bb.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        bb.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmd_->ResourceBarrier(1, &bb);
        bloom_in_srv_ = true;
    }

    cmd_->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    cmd_->RSSetViewports(1, &vp);
    cmd_->RSSetScissorRects(1, &scissor);
    set_pso(post_pso_);
    set_root(post_root_sig_);
    cmd_->SetDescriptorHeaps(1, heaps);

    // 6.453 顺序链（照抄原版 OnRenderImage 链）：一支滤镜 = 一次全屏 Blit，输入是上一支的输出。
    //   开关 HYPERORBIT_SEQPASS=1，默认关 ⇒ 下面旧路径一字不改。
    //   本支支持范围：纯 legacy 点/邻域滤镜（灰度 / Aberration）；谱面里有别的高级滤镜就回退旧路径并打日志。
    //   顺序 = filter_order 组件序（灰度 22 → Aberration 33），不在这里另写顺序。
    bool seq_ran = false;
    if (seq_env) {
        const size_t kGrayIdx = static_cast<size_t>(FilterType::Grayscale);
        const size_t kAbIdx = static_cast<size_t>(FilterType::Aberration);
        // 6.455/6.456 pass 表：已接入顺序链的滤镜。
        //   filter_val 驱动的那批 neutral=0；布尔开关驱动的那批 gate 指向各自的 *_on。
        //   cls 只用来查原版组件 slot（静态段 4..51 在 filter_order.h）；空串 = 高级滤镜（动态段），
        //   顺序改用 vfx_.filter_rank（= 谱面里第一次出现的先后，等价 AddComponent 顺序）。
        struct SeqDef { size_t id; const char* cls; bool VfxState::* gate; };
        static const SeqDef kSeqDefs[] = {
            // ---- 静态段（预制体组件，slot 固定）----
            {static_cast<size_t>(FilterType::Funk),        "CameraFilterPackLegacy_FX_Funk", &VfxState::funk_on},
            {static_cast<size_t>(FilterType::LED),         "CameraFilterPackLegacy_TV_LED", &VfxState::led_on},
            {static_cast<size_t>(FilterType::Static),      "CameraFilterPackLegacy_Noise_TV", &VfxState::static_on},
            {static_cast<size_t>(FilterType::VHS),         "CameraFilterPackLegacy_Real_VHS", &VfxState::vhs_on},
            {static_cast<size_t>(FilterType::Fisheye),     "CameraFilterPackLegacy_Distortion_FishEye", nullptr},
            {static_cast<size_t>(FilterType::EightiesTV),  "CameraFilterPackLegacy_TV_80", &VfxState::e80_on},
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
            {static_cast<size_t>(FilterType::Posterize),   "CameraFilterPackLegacy_TV_Posterize", nullptr},
            {static_cast<size_t>(FilterType::Blur),        "CameraFilterPackLegacy_Blur_Blurry", nullptr},
            {static_cast<size_t>(FilterType::BlurFocus),   "CameraFilterPackLegacy_Blur_Focus", nullptr},
            {static_cast<size_t>(FilterType::Sharpen),     "CameraFilterPackLegacy_Sharpen_Sharpen", &VfxState::sharpen_on},
            {static_cast<size_t>(FilterType::Contrast),    "CameraFilterPackLegacy_Color_Contrast", nullptr},
            {static_cast<size_t>(FilterType::LightWater),  "CameraFilterPackLegacy_Light_Water2", &VfxState::lw_on},
            {static_cast<size_t>(FilterType::BlurGaussian),"CameraFilterPackLegacy_Blur_GaussianBlur", nullptr},
            // ---- 高级滤镜（动态段，按 filter_rank 首现序排列）----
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
            {static_cast<size_t>(FilterType::Arcade),                "", &VfxState::arcade_on},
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
            {static_cast<size_t>(FilterType::DistortionDream2),      "CameraFilterPack_Distortion_Dream2", &VfxState::dd2_on},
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
        };
        auto seq_cls = [](size_t id) -> const char* {
            for (const auto& d : kSeqDefs) if (d.id == id) return d.cls;
            return nullptr;
        };
        auto seq_known = [](size_t id) { for (const auto& d : kSeqDefs) if (d.id == id) return true; return false; };
        auto seq_gated = [](bool VfxState::* p) {
            for (const auto& d : kSeqDefs) if (d.gate == p) return true;
            return false;
        };
        bool others = false;
        for (size_t i = 0; i < static_cast<size_t>(FilterType::Count); ++i) {
            if (seq_known(i)) continue;
            // 这两个不是"滤镜趟"，而是**末段**才该做的事：
            //   ExtraRotation = 采背景层时的 uv 变形（6.379，BGMovingCam 上的组件）
            //   WideScreenH/V = 上下/左右黑边，原版在 bloom **之后**才裁（6.53-D 录屏实证）
            //   所以链上各趟一律不带，只在最后一趟合成时按 vfx_ 原值给。
            if (i == static_cast<size_t>(FilterType::ExtraRotation) ||
                i == static_cast<size_t>(FilterType::WideScreenH) ||
                i == static_cast<size_t>(FilterType::WideScreenV) ||
                i == static_cast<size_t>(FilterType::WideScreenCircle) ||
                i == static_cast<size_t>(FilterType::WideScreenHV) ||
                i == static_cast<size_t>(FilterType::Vignette)) continue;
            // 中性值：Fisheye 恒等 = 0.5、Waves 关闭 = -1、LightWater 关闭 = -1（与 need_post 同一口径），其余 0
            float neutral = 0.0f;
            if (i == static_cast<size_t>(FilterType::Fisheye)) neutral = 0.5f;
            else if (i == static_cast<size_t>(FilterType::Waves)) neutral = -1.0f;
            else if (i == static_cast<size_t>(FilterType::LightWater)) neutral = -1.0f;
            if (vfx_.filter_val[i] != neutral) {
                others = true;
                if (EngineConfig::get().raw("HYPERORBIT_SEQDBG"))
                    std::fprintf(stderr, "[Seq] others idx=%zu val=%.3f\n", i,
                                 static_cast<double>(vfx_.filter_val[i]));
                break;
            }
        }
        if (!others) {
// 布尔开关：已经在 pass 表里的（seq_gated 命中）不算"表外滤镜"，其余仍然一票回退旧路径
#define SEQ_ANYB(n) if (!seq_gated(&VfxState::n) && vfx_.n) { if (EngineConfig::get().raw("HYPERORBIT_SEQDBG")) std::fprintf(stderr, "[Seq] on=%s\n", #n); others = true; }
#define SEQ_ANYON(x) if (vfx_.x) { if (EngineConfig::get().raw("HYPERORBIT_SEQDBG")) std::fprintf(stderr, "[Seq] on=%s\n", #x); others = true; }
            // chroma_on / dd2_on 已进链（回采型单趟，E043），不再是表外滤镜；Arcade 仍回退
            SEQ_ANYB(arcade_on)
            SEQ_ANYB(glow_on) SEQ_ANYB(mars_on)
            SEQ_ANYB(bh_on) SEQ_ANYB(om2_on) SEQ_ANYB(gtherma_on) SEQ_ANYB(gneon_on)
            SEQ_ANYB(sharpen_on) SEQ_ANYB(static_on) SEQ_ANYB(comp_on)
            SEQ_ANYB(neon_on) SEQ_ANYB(led_on) SEQ_ANYB(bliz_on) SEQ_ANYB(rain_on) SEQ_ANYB(vhs_on)
            SEQ_ANYB(rgbc_on) SEQ_ANYB(diss_on) SEQ_ANYB(fc_on) SEQ_ANYB(eg_on)
            SEQ_ANYB(funk_on) SEQ_ANYB(e80_on) SEQ_ANYB(cbright_on) SEQ_ANYB(cbleach_on)
            SEQ_ANYB(cnoise_on) SEQ_ANYB(cdith_on) SEQ_ANYB(bnoise_on) SEQ_ANYB(tar_on) SEQ_ANYB(ctv_on)
            SEQ_ANYB(tvd_on) SEQ_ANYB(gl2_on) SEQ_ANYB(dd_on) SEQ_ANYB(tvq_on) SEQ_ANYB(dfg_on)
            SEQ_ANYB(tvh_on) SEQ_ANYB(tvold_on) SEQ_ANYB(tvrgb_on) SEQ_ANYB(gb_on) SEQ_ANYB(toon_on)
            SEQ_ANYB(comics_on) SEQ_ANYB(dlines_on) SEQ_ANYB(fxgrid_on) SEQ_ANYB(fxscan_on) SEQ_ANYB(cargb_on)
            SEQ_ANYB(rgbmul_on) SEQ_ANYB(mirror_on) SEQ_ANYB(dc_on) SEQ_ANYB(yuv_on) SEQ_ANYB(hsv_on)
            SEQ_ANYB(heat_on) SEQ_ANYB(fcp_on) SEQ_ANYB(bf_on) SEQ_ANYB(lens_on) SEQ_ANYB(spot_on)
            SEQ_ANYB(tvflip_on) SEQ_ANYB(flush_on) SEQ_ANYB(dotc_on) SEQ_ANYB(fly_on) SEQ_ANYB(zebra_on)
            SEQ_ANYB(thr_on) SEQ_ANYB(np_on) SEQ_ANYB(tun_on)
            // vig_on（TV_WideScreenCircle/HV 的窗口遮罩）与 WideScreenH/V 同类：原版在最后一步做，
            //   链上各趟不带，末段合成时按 vfx_ 原值给（render.inl 末段已经这么做了）⇒ 不算表外滤镜。

#undef SEQ_ANYB
#undef SEQ_ANYON
        }
        if (EngineConfig::get().raw("HYPERORBIT_SEQDBG")) std::fprintf(stderr, "[Seq] tile=%.3f,%.3f scroll=%.3f,%.3f\n", (double)vfx_.screen_tile_x, (double)vfx_.screen_tile_y, (double)vfx_.scroll_x, (double)vfx_.scroll_y);
        const bool seq_ok = !others && !post_split && !multi_split &&
                            (w1_rt_ != nullptr) && (w2_rt_ != nullptr);
        if (!seq_ok && EngineConfig::get().raw("HYPERORBIT_SEQDBG"))
            std::fprintf(stderr, "[Seq] skip t=%.3f others=%d split=%d multi=%d\n",
                         hud.time_sec, others ? 1 : 0, post_split ? 1 : 0, multi_split ? 1 : 0);
        // 中性 VfxState：全零不等于"无滤镜"——Fisheye 恒等是 0.5、Waves/LightWater 关闭是 -1（同 need_post 口径）
        auto neutral_vfx = [&]() -> VfxState {
            VfxState n{};
            n.filter_val[static_cast<size_t>(FilterType::Fisheye)] = 0.5f;
            n.filter_val[static_cast<size_t>(FilterType::Waves)] = -1.0f;
            n.filter_val[static_cast<size_t>(FilterType::LightWater)] = -1.0f;
            return n;
        };
        // 单个滤镜的中性值（"这一趟不跑它"时要归到的值，不是 0）
        auto seq_neutral = [](size_t id) -> float {
            if (id == static_cast<size_t>(FilterType::Fisheye)) return 0.5f;
            if (id == static_cast<size_t>(FilterType::Waves)) return -1.0f;
            if (id == static_cast<size_t>(FilterType::LightWater)) return -1.0f;
            return 0.0f;
        };
        if (seq_ok) {
            // 6.457 VideoBloom（slot 32）在链上是个"两趟"条目：先按链上当前图取亮部写 bloom 靶，
            //   再把 bloom 加回同一张图写下一张 W。哨兵 id 用 Count（不占 FilterType）。
            const size_t kBloomId = static_cast<size_t>(FilterType::Count);
            // TV_Chromatical2 在 vfx 里不是 FilterType（借用 Aberration 的 filter_id + cp_chroma），
            //   所以给它一个伪 id，和 bloom 一样不占 FilterType 空间（E043）。
            const size_t kChroma2Id = static_cast<size_t>(FilterType::Count) + 1;
            // Blur_Movie（CameraFilterPack_Blur_Movie）在 vfx 里是 blur_movie 浮点开关 + radius/factor/fast，
            //   没有 FilterType 可查 slot；同样给伪 id（真值顺序见谱面组件序：Dream2 → Blur_Movie → Chromatical2）。
            const size_t kBlurMovieId = static_cast<size_t>(FilterType::Count) + 2;
            const size_t kScreenTileScrollId = static_cast<size_t>(FilterType::Count) + 3;
            auto g2_kind_of = [](size_t id) -> int {
                if (id == static_cast<size_t>(FilterType::GradAnsi)) return 1;
                if (id == static_cast<size_t>(FilterType::GradDesert)) return 2;
                if (id == static_cast<size_t>(FilterType::GradFire)) return 3;
                if (id == static_cast<size_t>(FilterType::GradHue)) return 4;
                if (id == static_cast<size_t>(FilterType::GradStripe)) return 5;
                if (id == static_cast<size_t>(FilterType::GradTech)) return 6;
                return 0;
            };
            auto edge_kind_of = [](size_t id) -> int {
                if (id == static_cast<size_t>(FilterType::EdgeBlackLine)) return 1;
                if (id == static_cast<size_t>(FilterType::EdgeGolden)) return 2;
                if (id == static_cast<size_t>(FilterType::EdgeSobel)) return 3;
                if (id == static_cast<size_t>(FilterType::EdgeSigmoid)) return 4;
                return 0;
            };
            std::vector<std::pair<size_t, float>> chain;   // (FilterType 下标, 参数)
            // 在链上 = 参数非中性 或 自己的布尔开关为真（Edge_Edge / 通道重排那类没有强度字段）
            for (const auto& d : kSeqDefs) {
                const float val = vfx_.filter_val[d.id];
                const float neutral = seq_neutral(d.id);
                bool on = (std::abs(val - neutral) > 1e-6f) || (d.gate != nullptr && vfx_.*(d.gate));
                if (d.id == static_cast<size_t>(FilterType::LightWater)) {
                    on = (vfx_.lw_on && vfx_.lw_inten > 0.0001f);
                } else if (d.id == static_cast<size_t>(FilterType::RadialBlur)) {
                    on = (std::fabs(vfx_.radial_blur) > 0.0001f);
                } else if (d.id == static_cast<size_t>(FilterType::RadialBlur16)) {
                    on = (std::fabs(vfx_.radial16_blur) > 0.0001f);
                } else if (int gk = g2_kind_of(d.id); gk != 0) {
                    on = (vfx_.g2_on && vfx_.g2_kind == gk);
                } else if (int ek = edge_kind_of(d.id); ek != 0) {
                    on = (vfx_.edge_on && vfx_.edge_kind == ek);
                }
                if (on) chain.emplace_back(d.id, val);
            }
            if (vfx_.chroma_on) chain.emplace_back(kChroma2Id, 1.0f);
            if (vfx_.blur_movie > 0.5f && vfx_.blur_radius > 0.0f)
                chain.emplace_back(kBlurMovieId, vfx_.blur_radius);
            if (vfx_.bloom_intensity > 0.02f && bloom_rt_ != nullptr && bloom_tw_ > 1 && bloom_th_ > 1)
                chain.emplace_back(kBloomId, vfx_.bloom_intensity);
            if (vfx_.screen_tile_x != 1.0f || vfx_.screen_tile_y != 1.0f ||
                vfx_.scroll_x != 0.0f || vfx_.scroll_y != 0.0f) {
                chain.emplace_back(kScreenTileScrollId, 1.0f);
            }
            // 顺序 = 原版组件顺序：静态段查 filter_order 的 slot；高级滤镜用 filter_rank（谱面首现序）
            std::stable_sort(chain.begin(), chain.end(), [&](const auto& a, const auto& b) {
                auto key = [&](size_t id) -> int {
                    if (id == static_cast<size_t>(FilterType::Count)) return 32;   // VideoBloom
                    if (id == kScreenTileScrollId) return 90000;
                    if (id == kBlurMovieId)  // Blur_Movie 与 legacy Blur_Blurry 共用 FilterType::Blur ⇒ 共用首现序
                        return 5000 + static_cast<int>(vfx_.filter_rank[static_cast<size_t>(FilterType::Blur)]);
                    if (id == kChroma2Id)   // chroma2 与 legacy Aberration 共用 filter_id ⇒ 共用首现序
                        return 5000 + static_cast<int>(
                            vfx_.filter_rank[static_cast<size_t>(FilterType::Aberration)]);
                    const char* c = seq_cls(id);
                    if (c != nullptr && c[0] != '\0') return filter_order::slot_of(filter_order::kPlaneFg, c);
                    return 5000 + static_cast<int>(vfx_.filter_rank[id]);
                };
                return key(a.first) < key(b.first);
            });
            int mode = 0;              // 0 = 合成场景（gScene over gSceneBg）
            if (EngineConfig::get().raw("HYPERORBIT_SEQMODE")) mode = std::atoi(EngineConfig::get().raw("HYPERORBIT_SEQMODE"));   // 调试：强制末段取样源
            if (EngineConfig::get().raw("HYPERORBIT_SEQDBG")) {
                std::fprintf(stderr, "[Seq] chain t=%.3f n=%zu:", hud.time_sec, chain.size());
                for (const auto& it : chain) {
                    if (it.first == kBloomId) std::fprintf(stderr, " bloom(%.2f)", static_cast<double>(it.second));
                    else if (it.first == kChroma2Id) std::fprintf(stderr, " chroma2(%.3f)", static_cast<double>(it.second));
                    else if (it.first == kBlurMovieId) std::fprintf(stderr, " blurmovie(%.4f)", static_cast<double>(it.second));
                    else std::fprintf(stderr, " %zu(%.3f)", it.first, static_cast<double>(it.second));
                }
                std::fprintf(stderr, "\n");
            }
            // 6.511：链上资源状态改成**本帧局部记账**。
            //   原版是一支组件一次 `Graphics.Blit(src, dst)`：src/dst 由 Unity 每步显式给，
            //   没有"跨路径共享的状态标志"。我方原来复用 w1_in_srv_/w2_in_srv_/bloom_in_srv_，
            //   旧分段路径和顺序链互相改写这几个 bool ⇒ 同一条链连跑两次能出两个不同结果
            //   （13.5 s 实测 128.90 vs 174.06，中间只多了一句 lw_on 归零）。
            //   这里改成：进块时从标志读一次真实状态，之后只动局部变量，出块再写回。
            auto st_of = [](bool in_srv) {
                return in_srv ? D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE
                              : D3D12_RESOURCE_STATE_RENDER_TARGET;
            };
            D3D12_RESOURCE_STATES st_w1 = st_of(w1_in_srv_);
            D3D12_RESOURCE_STATES st_w2 = st_of(w2_in_srv_);
            D3D12_RESOURCE_STATES st_bloom = st_of(bloom_in_srv_);
            auto to_state = [&](ID3D12Resource* res, D3D12_RESOURCE_STATES& cur,
                                D3D12_RESOURCE_STATES want) {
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
            int pass = 0;
            for (const auto& it : chain) {
                const bool is_bloom = (it.first == kBloomId);
                // 这一趟只跑目标这一支：其余表内滤镜的 filter_val 归中性、布尔开关关掉；
                //   辅助参数（cp_*、rgbc 上下限、颜色矩阵…）整份留着——它们只在各自分支里被读。
                VfxState one = vfx_;
                if (is_bloom) {
                    VfxState b = neutral_vfx();
                    b.bloom_intensity = vfx_.bloom_intensity;
                    b.bloom_threshold = vfx_.bloom_threshold;
                    for (int k = 0; k < 3; ++k) b.bloom_color[k] = vfx_.bloom_color[k];
                    one = b;
                } else {
                    for (const auto& d : kSeqDefs) {
                        if (d.id == it.first) continue;
                        // 归"中性值"而不是归 0：Fisheye 的中性是 0.5（0 = 强枕形畸变）、Waves 是 -1
                        //   （0 仍会跑位移分支）。归 0 会让每趟凭空多套一次畸变
                        //   —— 这是 t_gauss / t_glitch 单滤镜谱"链式暗到 1/3、画面被径向拉伸"的真凶（E041）。
                        one.filter_val[d.id] = seq_neutral(d.id);
                        if (d.gate != nullptr) one.*(d.gate) = false;
                    }
                    if (it.first == kScreenTileScrollId) {
                        VfxState st = neutral_vfx();
                        st.screen_tile_x = vfx_.screen_tile_x;
                        st.screen_tile_y = vfx_.screen_tile_y;
                        st.scroll_x = vfx_.scroll_x;
                        st.scroll_y = vfx_.scroll_y;
                        one = st;
                    } else if (it.first == kBlurMovieId) {
                        // 只开 Blur_Movie 这一趟：其余全中性（半径/Factor/FastFilter 原样带过去）
                        VfxState m = neutral_vfx();
                        m.blur_movie = vfx_.blur_movie;
                        m.blur_radius = vfx_.blur_radius;
                        m.blur_factor = vfx_.blur_factor;
                        m.blur_fast = vfx_.blur_fast;
                        one = m;
                    } else if (it.first == kChroma2Id) {
                        // chroma2 不在 kSeqDefs（不是 FilterType），上面那圈归零管不到它：
                        //   整份换成中性态，只把它自己的 5 个字段带过来
                        VfxState c = neutral_vfx();
                        c.chroma_on = vfx_.chroma_on;
                        c.chroma_a = vfx_.chroma_a;
                        c.chroma_fade = vfx_.chroma_fade;
                        c.chroma_zoom = vfx_.chroma_zoom;
                        c.chroma_speed = vfx_.chroma_speed;
                        one = c;
                    } else {
                        one.filter_val[it.first] = it.second;
                    }
                    // 其它各趟都不许跑 chroma2 / Blur_Movie（它们不在归零循环里，vfx_ 原值会漏进来）
                    if (it.first != kChroma2Id) one.chroma_on = false;
                    if (it.first != kBlurMovieId) one.blur_movie = 0.0f;
                    // VideoBloom 是链上独立的一趟：其它各趟都不许再叠泛光，
                    //   否则「灰度趟 + bloom 趟」会把泛光加两遍（实测 1.84×、p99 221 vs 111）。
                    one.bloom_intensity = 0.0f;
                    // 6.510：LightWater 组件常驻（lw_on=true 但强度 0），不在 LightWater 趟时必须清零。
                    if (it.first != static_cast<size_t>(FilterType::LightWater)) {
                        one.lw_on = false;
                        one.lw_inten = 0.0f;
                    }
                    if (it.first != static_cast<size_t>(FilterType::RadialBlur)) one.radial_blur = 0.0f;
                    if (it.first != static_cast<size_t>(FilterType::RadialBlur16)) one.radial16_blur = 0.0f;
                    if (g2_kind_of(it.first) == 0) { one.g2_on = false; one.g2_fade = 0.0f; }
                    if (edge_kind_of(it.first) == 0) { one.edge_on = false; one.edge_fade = 0.0f; }
                    if (it.first != kScreenTileScrollId) {
                        one.screen_tile_x = 1.0f;
                        one.screen_tile_y = 1.0f;
                        one.scroll_x = 0.0f;
                        one.scroll_y = 0.0f;
                    }
                    // EXTRA_Rotation 是"采背景层时的 uv 变形"（6.379，挂 BGMovingCam），
                    //   只在**第一次采 gScene**的那趟生效；后面各趟的输入已经是含变形的合成图，
                    //   再套一次等于对整屏二次旋转。
                    if (pass > 0 || mode != 0) one.er_on = false;
                    // 黑边（WideScreenH/V）也只在末段裁一次，链上各趟都不带
                    one.filter_val[static_cast<size_t>(FilterType::WideScreenH)] = 0.0f;
                    one.filter_val[static_cast<size_t>(FilterType::WideScreenV)] = 0.0f;
                    one.ws_v_on = false;
                    // TV_WideScreenCircle / WideScreenHV 走 vig_on+vig_kind（6.450/6.451），
                    //   同样是"窗口遮罩"，原版在最后一步，链上各趟都不带
                    one.vig_on = false;
                    // Blur_Movie 的半分辨率支路是**上游**的事（half_rt_ 从链首降采样），
                    //   链内每趟不该再触发它，否则模糊核会吃到错误的半分辨率内容
                    // 6.509 待办③：Blur_Movie 趟必须保留组件自带 FastFilter（原版 ScreenResolution=W/ff，
                    //   13.5 s 实测 ff=2、960x540）；别的趟照旧清零，避免误触发半分辨率支路
                    if (it.first != kBlurMovieId && (pass > 0 || mode != 0)) one.blur_fast = 0.0f;
                }
                const int wi = pass % 2;
                ID3D12Resource* dst = (wi == 0) ? w1_rt_ : w2_rt_;
                D3D12_RESOURCE_STATES& dst_state = (wi == 0) ? st_w1 : st_w2;
                to_state(dst, dst_state, D3D12_RESOURCE_STATE_RENDER_TARGET);
                D3D12_CPU_DESCRIPTOR_HANDLE drtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
                drtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 6 + wi) * rtv_inc_;
                if (is_bloom) {
                    // 6.457 亮部 pass：源 = 链上当前那张图（src_mode），2×2 子采样降采样 + 二值门限
                    to_state(bloom_rt_, st_bloom, D3D12_RESOURCE_STATE_RENDER_TARGET);
                    D3D12_CPU_DESCRIPTOR_HANDLE brtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
                    brtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 2) * rtv_inc_;
                    cmd_->OMSetRenderTargets(1, &brtv, FALSE, nullptr);
                    D3D12_VIEWPORT bvp{0.0f, 0.0f, static_cast<float>(bloom_tw_),
                                       static_cast<float>(bloom_th_), 0.0f, 1.0f};
                    D3D12_RECT bsc{0, 0, static_cast<LONG>(bloom_tw_), static_cast<LONG>(bloom_th_)};
                    cmd_->RSSetViewports(1, &bvp);
                    cmd_->RSSetScissorRects(1, &bsc);
                    set_pso(post_pso_);
                    set_root(post_root_sig_);
                    PostConstants pb{};
                    pb.time_sec = static_cast<float>(hud.time_sec);
                    pb.inv_w = fc.inv_w;
                    pb.inv_h = fc.inv_h;
                    pb.copy_mode = 2.0f;
                    pb.bloom_thresh = vfx_.bloom_threshold;
                    pb.bloom_tex_x = 1.0f / static_cast<float>(bloom_tw_);
                    pb.bloom_tex_y = 1.0f / static_cast<float>(bloom_th_);
                    pb.src_mode = static_cast<float>(mode);
                    bind_post_cb(pb);
                    cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
                    set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                    cmd_->DrawInstanced(3, 1, 0, 0);
                    to_state(bloom_rt_, st_bloom, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                }
                cmd_->OMSetRenderTargets(1, &drtv, FALSE, nullptr);
                cmd_->RSSetViewports(1, &vp);
                cmd_->RSSetScissorRects(1, &scissor);
                set_pso(post_pso_);
                set_root(post_root_sig_);
                PostConstants p = build_pc(0.0f, one);
                p.src_mode = static_cast<float>(mode);
                // ws_flags bit2（值 4）= "Blur_Movie 从 gBlur（gScene 的 1/ff 副本）取样"。
                //   链上那一趟的源是**上一趟的输出**，不是 gScene 副本 ⇒ 清掉这一位，走 SceneColAt。
                if (it.first == kBlurMovieId && use_half) p.ws_flags -= 4.0f;
                if (EngineConfig::get().raw("HYPERORBIT_SEQDBG"))
                    std::fprintf(stderr, "[Seq] p%d id=%zu btex=%.4f bstep=%.4f bgain=%.2f bmovie=%.1f brad=%.2f fast=%.1f ws=%.0f src=%.1f\n",
                                 pass, it.first, static_cast<double>(p.blur_tex_x), static_cast<double>(p.blur_step),
                                 static_cast<double>(p.blur_gain), static_cast<double>(one.blur_movie),
                                 static_cast<double>(one.blur_radius), static_cast<double>(one.blur_fast),
                                 static_cast<double>(p.ws_flags), static_cast<double>(p.src_mode));
                if (EngineConfig::get().raw("HYPERORBIT_SEQDBG") && pass == 0)
                    std::fprintf(stderr,
                                 "[Seq] pass%d pc blur=%.3f blur_amt=%.3f gauss=%.3f focus_tmax=%.3f "
                                 "focus_n=%.3f invw=%.6f invh=%.6f copy=%.1f src=%.1f\n",
                                 pass, static_cast<double>(p.blur), static_cast<double>(p.blur_amt),
                                 static_cast<double>(p.blur_gauss), static_cast<double>(p.focus_tmax),
                                 static_cast<double>(p.focus_n), static_cast<double>(p.inv_w),
                                 static_cast<double>(p.inv_h), static_cast<double>(p.copy_mode),
                                 static_cast<double>(p.src_mode));
                if (EngineConfig::get().raw("HYPERORBIT_SEQDBG") && pass == 0)
                    std::fprintf(stderr,
                                 "[Seq] pass0 uvsrc tile=%.3f/%.3f fish=%.3f waves=%.2f pix=%.2f "
                                 "scroll=%.4f/%.4f eq=%.4f/%.4f arcade=%.2f/%.3f chroma=%.1f/%.1f\n",
                                 static_cast<double>(p.tile_x), static_cast<double>(p.tile_y),
                                 static_cast<double>(p.fisheye), static_cast<double>(p.waves),
                                 static_cast<double>(p.pixelate), static_cast<double>(p.scroll_x),
                                 static_cast<double>(p.scroll_y), static_cast<double>(p.eq_x),
                                 static_cast<double>(p.eq_y), static_cast<double>(p.arcade_on),
                                 static_cast<double>(p.arcade_d), static_cast<double>(p.chroma_on),
                                 static_cast<double>(p.chroma_zoom));
                if (EngineConfig::get().raw("HYPERORBIT_SEQDBG"))
                    std::fprintf(stderr,
                                 "[Seq] q%d post=%.2f con=%.3f gray=%.3f sep=%.3f grain=%.3f bloom=%.2f "
                                 "thr=%.3f copy=%.1f ws=%.0f src=%.1f\n",
                                 pass, static_cast<double>(p.posterize), static_cast<double>(p.contrast),
                                 static_cast<double>(p.grayscale), static_cast<double>(p.sepia),
                                 static_cast<double>(p.grain), static_cast<double>(p.bloom_int),
                                 static_cast<double>(p.bloom_thresh), static_cast<double>(p.copy_mode),
                                 static_cast<double>(p.ws_flags), static_cast<double>(p.src_mode));
                bind_post_cb(p);
                cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
                set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                cmd_->DrawInstanced(3, 1, 0, 0);
                to_state(dst, dst_state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                mode = wi + 1;          // 下一趟从"刚写好的这张"取样
                ++pass;
                // 调试：HYPERORBIT_SEQDUMP=N 只跑到第 N 趟（含）就收尾，用于逐趟看中间图
                if (const char* sd = EngineConfig::get().raw("HYPERORBIT_SEQDUMP"))
                    if (std::atoi(sd) == pass) break;
            }
            // 末段：把链结果贴到 backbuffer（不带任何滤镜）
            VfxState none = neutral_vfx();
            none.er_on = (mode == 0) ? vfx_.er_on : false;   // 只在直采 gScene 时才需要背景层 uv 变形
            if (none.er_on) {
                none.er_deg = vfx_.er_deg;
                none.er_px = vfx_.er_px;
                none.er_py = vfx_.er_py;
                none.er_plane = vfx_.er_plane;
            }
            // 黑边在 bloom 之后裁（6.53-D）：末段合成才给
            none.filter_val[static_cast<size_t>(FilterType::WideScreenH)] =
                vfx_.filter_val[static_cast<size_t>(FilterType::WideScreenH)];
            none.filter_val[static_cast<size_t>(FilterType::WideScreenV)] =
                vfx_.filter_val[static_cast<size_t>(FilterType::WideScreenV)];
            none.ws_v_on = vfx_.ws_v_on;
            // 6.520：黑边的 Size/Smooth 也必须带过来 —— 只带 filter_val[WideScreenH] 会让
            //   pc.ws_h 落到 0（ws_h_size=-1 的缺省），shader 里 size_h=-1 ⇒ Xh=0 ⇒ 整幅乘 0/或完全
            //   不遮，两种都错。原版组件此刻 _Size 来自 floor 3 的 filterProperties(53.45)。
            none.ws_h_size = vfx_.ws_h_size;
            none.ws_h_smooth = vfx_.ws_h_smooth;
            none.ws_v_size = vfx_.ws_v_size;
            none.ws_v_smooth = vfx_.ws_v_smooth;
            none.vig_on = vfx_.vig_on;
            none.vig_size = vfx_.vig_size;
            none.vig_smooth = vfx_.vig_smooth;   // 6.520：Circle 的 _Value2(0.40) 走这个字段，漏拷会变成缺省过渡
            none.vig_kind = vfx_.vig_kind;
            none.filter_val[static_cast<size_t>(FilterType::Vignette)] =
                vfx_.filter_val[static_cast<size_t>(FilterType::Vignette)];
            PostConstants pf = build_pc(0.0f, none);
            pf.src_mode = static_cast<float>(mode);
            if (EngineConfig::get().raw("HYPERORBIT_SEQDBG"))
                std::fprintf(stderr, "[Tail] t=%.3f cm=%.2f src=%.0f flags=%.1f ws_h=%.2f vig=%d/%.3f/%.3f\n",
                             hud.time_sec, static_cast<double>(pf.copy_mode), static_cast<double>(pf.src_mode),
                             static_cast<double>(pf.ws_flags), static_cast<double>(pf.ws_h),
                             pf.vig_on > 0.5f ? 1 : 0, static_cast<double>(pf.vig_size),
                             static_cast<double>(pf.vig_smooth));
            if (vfx_.vigh_on) {
                // 6.520：原版 Circle 与 Horizontal 是两个独立组件，各自一次 Blit。
                //   PostConstants 只有一套 vig_*，这里照原版管线拆两趟：
                //   ① 黑边(WideScreenH/V) + Circle → 另一张工作图（不能写正在被采样那张）
                //   ② Horizontal（vig_kind=1，参数换成 vigh_*）→ backbuffer
                const int wi2 = (mode == 1) ? 1 : 0;
                ID3D12Resource* mid = (wi2 == 0) ? w1_rt_ : w2_rt_;
                D3D12_RESOURCE_STATES& mst = (wi2 == 0) ? st_w1 : st_w2;
                to_state(mid, mst, D3D12_RESOURCE_STATE_RENDER_TARGET);
                D3D12_CPU_DESCRIPTOR_HANDLE mrtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
                mrtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 6 + wi2) * rtv_inc_;
                cmd_->OMSetRenderTargets(1, &mrtv, FALSE, nullptr);
                cmd_->RSSetViewports(1, &vp);
                cmd_->RSSetScissorRects(1, &scissor);
                set_pso(post_pso_);
                set_root(post_root_sig_);
                bind_post_cb(pf);
                cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
                set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                cmd_->DrawInstanced(3, 1, 0, 0);
                to_state(mid, mst, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                VfxState hz = neutral_vfx();
                hz.vig_on = true;
                hz.vig_kind = 1.0f;
                hz.vig_size = vfx_.vigh_size;
                hz.vig_smooth = vfx_.vigh_smooth;
                PostConstants ph = build_pc(0.0f, hz);
                ph.src_mode = static_cast<float>(wi2 + 1);
                cmd_->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
                cmd_->RSSetViewports(1, &vp);
                cmd_->RSSetScissorRects(1, &scissor);
                set_pso(post_pso_);
                set_root(post_root_sig_);
                bind_post_cb(ph);
                cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
                set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                cmd_->DrawInstanced(3, 1, 0, 0);
            } else {
            cmd_->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
            cmd_->RSSetViewports(1, &vp);
            cmd_->RSSetScissorRects(1, &scissor);
            set_pso(post_pso_);
            set_root(post_root_sig_);
            bind_post_cb(pf);
            cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            cmd_->DrawInstanced(3, 1, 0, 0);
            }
            // 6.511：局部状态写回，供下一帧/旧路径读
            w1_in_srv_ = (st_w1 == D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            w2_in_srv_ = (st_w2 == D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            bloom_in_srv_ = (st_bloom == D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            seq_ran = true;
            if (EngineConfig::get().raw("HYPERORBIT_SEQDBG"))
                std::fprintf(stderr, "[Seq] t=%.3f passes=%d mode=%.0f gray=%.1f ab=%.2f"
                                     " wsH=%.2f/%.3f/%.3f vigh=%d/%.3f/%.3f circ=%d/%.3f/%.3f\n",
                             hud.time_sec, pass, static_cast<double>(pf.src_mode),
                             static_cast<double>(vfx_.filter_val[kGrayIdx]),
                             static_cast<double>(vfx_.filter_val[kAbIdx]),
                             static_cast<double>(vfx_.filter_val[static_cast<size_t>(FilterType::WideScreenH)]),
                             static_cast<double>(vfx_.ws_h_size), static_cast<double>(vfx_.ws_h_smooth),
                             vfx_.vigh_on ? 1 : 0, static_cast<double>(vfx_.vigh_size),
                             static_cast<double>(vfx_.vigh_smooth),
                             vfx_.vig_on ? 1 : 0, static_cast<double>(vfx_.vig_size),
                             static_cast<double>(vfx_.vig_smooth));
        }
    }

    if (pn >= 4 && !seq_ran) {
    PostConstants pc = build_pc(multi_split ? 7.2f : (post_split ? 7.0f : 0.0f), vfx_);
    if (EngineConfig::get().raw("HYPERORBIT_FDBG")) {
#define ONLIST(X) X(chroma_on) X(tvn_on) X(bloom_on) X(glow_on) X(arcade_on) X(bh_on) X(om2_on) \
    X(gtherma_on) X(gneon_on) X(g2_on) X(mb_on) X(sharpen_on) X(static_on) X(comp_on) X(neon_on) \
    X(led_on) X(bliz_on) X(rain_on) X(vh_on) X(rgbc_on) X(er_on) X(diss_on) X(fc_on) X(eg_on) \
    X(lw_on) X(funk_on) X(e80_on) X(cbright_on) X(cbleach_on) X(cnoise_on) X(cdith_on) \
    X(bnoise_on) X(tar_on) X(ctv_on) X(tvd_on) X(gl2_on) X(dd_on) X(tvq_on) X(dd2_on) \
    X(dfg_on) X(tvh_on) X(tvold_on) X(tvrgb_on) X(gb_on) X(toon_on) X(comics_on) X(dlines_on) \
    X(fxgrid_on) X(fxscan_on) X(cargb_on) X(rgbmul_on) X(mirror_on) X(dc_on) X(yuv_on) \
    X(hsv_on) X(heat_on) X(fcp_on) X(bf_on) X(lens_on) X(spot_on) X(tvflip_on) X(flush_on) \
    X(dotc_on) X(fly_on) X(zebra_on) X(thr_on) X(np_on) X(vig_on) X(tun_on)
        std::fprintf(stderr, "[Ons] t=%.3f", hud.time_sec);
#define ONP(n) if (pc.n > 0.5f) std::fprintf(stderr, " %s", #n);
        ONLIST(ONP)
        std::fprintf(stderr, "\n");
#undef ONP
#undef ONLIST
    }
    if (EngineConfig::get().raw("HYPERORBIT_FDBG")) {
        std::fprintf(stderr, "[Final] t=%.3f cm=%.2f multi=%d split=%d gray=%.3f tile=%.3f,%.3f\n",
                     hud.time_sec, static_cast<double>(pc.copy_mode), multi_split ? 1 : 0,
                     post_split ? 1 : 0, static_cast<double>(pc.grayscale),
                     static_cast<double>(pc.tile_x), static_cast<double>(pc.tile_y));
    }
    pc.flash_pack = hom_flash_pack;   // 6.179：HOM 的整屏 Flash 在最终合成后叠加
    bind_post_cb(pc);
    cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
    set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    cmd_->DrawInstanced(3, 1, 0, 0);
    }

    D3D12_RESOURCE_BARRIER srv_to_rt{};
    srv_to_rt.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    srv_to_rt.Transition.pResource = scene_rt_;
    srv_to_rt.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    srv_to_rt.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    srv_to_rt.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    cmd_->ResourceBarrier(1, &srv_to_rt);

    if (half_in_srv_) {
        D3D12_RESOURCE_BARRIER hb2{};
        hb2.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        hb2.Transition.pResource = half_rt_;
        hb2.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        hb2.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        hb2.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        cmd_->ResourceBarrier(1, &hb2);
        half_in_srv_ = false;
    }

    } // need_post

    if (vfx_.hall_of_mirrors) {
        feedback_valid_ = true;
    }

}

// record_hud_present —— 旧 render.inl 6043-6316
void D3D12Renderer::record_hud_present(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud) {
    auto& barrier = c.barrier;
    auto& cache_pending = c.cache_pending;
    auto& cur_pso = c.cur_pso;
    auto& cur_root = c.cur_root;
    auto& cur_topo = c.cur_topo;
    auto& fc = c.fc;
    auto& fg_flash_end = c.fg_flash_end;
    auto& frame_idx = c.frame_idx;
    auto& inst_total = c.inst_total;
    auto& offset_bytes = c.offset_bytes;
    auto& popup_offset_bytes = c.popup_offset_bytes;
    auto& prof = c.prof;
    auto& rot_rad = c.rot_rad;
    auto& t_begin = c.t_begin;
    auto& t_build = c.t_build;
    auto& t_fence = c.t_fence;
    auto& t_scan = c.t_scan;
    auto& t_seg_bodies = c.t_seg_bodies;
    auto& t_seg_hud = c.t_seg_hud;
    auto& t_seg_tiles = c.t_seg_tiles;
    auto& t_sort = c.t_sort;
    auto& t_upload = c.t_upload;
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

    // ---- 以下 lambda 与本文件 build_frame 中的定义逐字相同（跨函数调用，复制以保持零行为差异）----
    auto set_topo = [&](D3D12_PRIMITIVE_TOPOLOGY t) { if (t != cur_topo) { cmd_->IASetPrimitiveTopology(t); cur_topo = t; } };
    auto set_pso = [&](ID3D12PipelineState* p) { if (p != cur_pso) { cmd_->SetPipelineState(p); cur_pso = p; } };
    auto set_root = [&](ID3D12RootSignature* r) { if (r != cur_root) { cmd_->SetGraphicsRootSignature(r); cur_root = r; } };
    auto inst_slot_a = [&](size_t i) { return (tile_extra > 0 && i > tile_base) ? i + tile_extra : i; };
    auto bind_color_lut = [&](bool with_lut, UINT slot_base = 0, float tex_inv = 0.0f,
                              float tex_ratio = 0.0f) {
        UINT len = 0;
        D3D12_GPU_VIRTUAL_ADDRESS va = 0;
        if (with_lut && col_lut_up_ && col_lut_cap_ > 0) {
            len = static_cast<UINT>(lut_len_);
            va = col_lut_up_->GetGPUVirtualAddress() +
                 static_cast<UINT64>(frame_idx) * col_lut_cap_ * 4 * sizeof(float);
        }
        if (va == 0) va = ident_slots_->GetGPUVirtualAddress();   // 占位（不会被采样）
        UINT c[4] = { len, slot_base, 0u, 0u };
        std::memcpy(&c[2], &tex_inv, sizeof(float));
        std::memcpy(&c[3], &tex_ratio, sizeof(float));
        cmd_->SetGraphicsRoot32BitConstants(5, 4, c, 0);
        cmd_->SetGraphicsRootShaderResourceView(4, va);
    };
    auto tile_tex_handle = [&](int32_t tid) -> D3D12_GPU_DESCRIPTOR_HANDLE {
        if (tid > 0 && static_cast<size_t>(tid) <= track_textures_.size()) {
            const GpuTexture& gt = track_textures_[static_cast<size_t>(tid) - 1];
            if (gt.res) {
                D3D12_GPU_DESCRIPTOR_HANDLE h = srv_heap_->GetGPUDescriptorHandleForHeapStart();
                h.ptr += static_cast<SIZE_T>(gt.srv_slot) * srv_inc_;
                return h;
            }
        }
        return tile_tex_h;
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
        bind_color_lut(false, 0);
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        cmd_->DrawInstanced(4, static_cast<UINT>(count), 0, 0);
        if (prof) ++g_prof.c_inst_draw;
    };
    auto draw_inst_slots_tex = [&](size_t slot, size_t count, int32_t tid, float tscale) {
        if (count == 0) return;
        if (tid <= 0) { draw_inst_slots(slot, count); return; }
        set_pso(pso_);
        set_root(root_sig_);
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(FrameConstants) / 4, &fc, 0);
        cmd_->SetGraphicsRootShaderResourceView(1, inst_upload_->GetGPUVirtualAddress() + offset_bytes + slot * sizeof(InstanceData));
        cmd_->SetGraphicsRootShaderResourceView(3, ident_slots_->GetGPUVirtualAddress());
        cmd_->SetGraphicsRootDescriptorTable(2, tile_tex_handle(tid));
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

    // Pass 3: Crisp HUD & KeyViewer -> backbuffer (unfiltered)
    // 弹字用独立实例缓冲单独一次 draw（屏幕空间，不受砖块预算限制）
    if (!popup_instances_.empty()) {
        set_pso(pso_);
        set_root(root_sig_);
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(FrameConstants) / 4, &fc, 0);
        cmd_->SetGraphicsRootShaderResourceView(1, popup_upload_->GetGPUVirtualAddress() + popup_offset_bytes);
        cmd_->SetGraphicsRootShaderResourceView(3, ident_slots_->GetGPUVirtualAddress());
        cmd_->SetGraphicsRootDescriptorTable(2, tile_tex_h);
        cmd_->SetGraphicsRootDescriptorTable(6, tilenone_h);
        cmd_->SetGraphicsRootDescriptorTable(7, gem_h);
        bind_color_lut(false);
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        cmd_->DrawInstanced(4, static_cast<UINT>(popup_instances_.size()), 0, 0);
    }

    if (inst_total > fg_flash_end && !EngineConfig::get().raw("HYPERORBIT_NOHUDTAIL")) {
        // inst_total 已经是"含砖块段"的逻辑末尾，不能再走 inst_slot_b 换算
        draw_slot_range(inst_slot_a(fg_flash_end), inst_total);
    }

    if (capture_dst_ && ensure_readback_buf()) {
        if (EngineConfig::get().raw("HYPERORBIT_FDBG")) {
            std::fprintf(stderr, "[CAP] bb=%p scene=%p post=%p idx=%u\n",
                         static_cast<void*>(backbuffers_[frame_idx]),
                         static_cast<void*>(scene_rt_), static_cast<void*>(post_rt_),
                         static_cast<unsigned>(frame_idx));
        }
        barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
        cmd_->ResourceBarrier(1, &barrier);

        D3D12_TEXTURE_COPY_LOCATION src_loc{};
        src_loc.pResource = backbuffers_[frame_idx];
        src_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        src_loc.SubresourceIndex = 0;
        // 调试：HYPERORBIT_CAPPOST=1 时改为回读 post_rt_（两段后处理的中间靶），
        //   用来判定「滤镜到底作用没作用」——回读 backbuffer 只能看到最终结果。
        if (EngineConfig::get().raw("HYPERORBIT_CAPPOST") && post_rt_) {
            D3D12_RESOURCE_BARRIER pb{};
            pb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            pb.Transition.pResource = post_rt_;
            pb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            pb.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            pb.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
            cmd_->ResourceBarrier(1, &pb);
            src_loc.pResource = post_rt_;
            D3D12_TEXTURE_COPY_LOCATION d2 = {};
            d2.pResource = readback_buf_;
            d2.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
            d2.PlacedFootprint.Offset = 0;
            d2.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            d2.PlacedFootprint.Footprint.Width = static_cast<UINT>(width_);
            d2.PlacedFootprint.Footprint.Height = static_cast<UINT>(height_);
            d2.PlacedFootprint.Footprint.Depth = 1;
            d2.PlacedFootprint.Footprint.RowPitch = readback_row_pitch_;
            cmd_->CopyTextureRegion(&d2, 0, 0, 0, &src_loc, nullptr);
            pb.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
            pb.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            cmd_->ResourceBarrier(1, &pb);
        }

        const bool cap_post = (EngineConfig::get().raw("HYPERORBIT_CAPPOST") != nullptr) && (post_rt_ != nullptr);
        if (!cap_post) {
            D3D12_TEXTURE_COPY_LOCATION dst_loc{};
            dst_loc.pResource = readback_buf_;
            dst_loc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
            dst_loc.PlacedFootprint.Offset = 0;
            dst_loc.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            dst_loc.PlacedFootprint.Footprint.Width = static_cast<UINT>(width_);
            dst_loc.PlacedFootprint.Footprint.Height = static_cast<UINT>(height_);
            dst_loc.PlacedFootprint.Footprint.Depth = 1;
            dst_loc.PlacedFootprint.Footprint.RowPitch = readback_row_pitch_;

            cmd_->CopyTextureRegion(&dst_loc, 0, 0, 0, &src_loc, nullptr);
        }

        barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
        barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
        cmd_->ResourceBarrier(1, &barrier);
    } else {
        barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
        cmd_->ResourceBarrier(1, &barrier);
    }

    // 6.254 调试：把 bloom_rt_（352×198 亮部靶）回读落盘，用来一次性确认
    //   「AddBloom 采到的到底是哪张纹理、值是多少」——哨兵法在 6.253 已证明自相矛盾。
    if (EngineConfig::get().raw("HYPERORBIT_DUMPBLOOM") && bloom_rt_ != nullptr && ensure_bloom_readback()) {
        D3D12_RESOURCE_BARRIER bb{};
        bb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        bb.Transition.pResource = bloom_rt_;
        bb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        bb.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        bb.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
        cmd_->ResourceBarrier(1, &bb);
        D3D12_TEXTURE_COPY_LOCATION s_loc{};
        s_loc.pResource = bloom_rt_;
        s_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        s_loc.SubresourceIndex = 0;
        D3D12_TEXTURE_COPY_LOCATION d_loc{};
        d_loc.pResource = bloom_readback_;
        d_loc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        d_loc.PlacedFootprint.Offset = 0;
        d_loc.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        d_loc.PlacedFootprint.Footprint.Width = bloom_tw_;
        d_loc.PlacedFootprint.Footprint.Height = bloom_th_;
        d_loc.PlacedFootprint.Footprint.Depth = 1;
        d_loc.PlacedFootprint.Footprint.RowPitch = bloom_rb_pitch_;
        cmd_->CopyTextureRegion(&d_loc, 0, 0, 0, &s_loc, nullptr);
        bb.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
        bb.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmd_->ResourceBarrier(1, &bb);
    }

    cmd_->Close();
    const double t_record = prof ? prof_now_ms() : 0.0;
    ID3D12CommandList* lists[] = {cmd_};
    queue_->ExecuteCommandLists(1, lists);
    const double t_exec = prof ? prof_now_ms() : 0.0;

    if (capture_dst_ && readback_buf_) {
        wait_for_gpu();
        uint8_t* mapped = nullptr;
        D3D12_RANGE rr{0, static_cast<SIZE_T>(readback_size_)};
        if (SUCCEEDED(readback_buf_->Map(0, &rr, reinterpret_cast<void**>(&mapped)))) {
            capture_dst_->resize(static_cast<size_t>(width_) * height_ * 4);
            const size_t row_bytes = static_cast<size_t>(width_) * 4;
            for (int y = 0; y < height_; ++y) {
                std::memcpy(capture_dst_->data() + static_cast<size_t>(y) * row_bytes,
                            mapped + static_cast<size_t>(y) * readback_row_pitch_, row_bytes);
            }
            D3D12_RANGE wr{0, 0};
            readback_buf_->Unmap(0, &wr);
        }
    }

    if (EngineConfig::get().raw("HYPERORBIT_DUMPBLOOM") && bloom_readback_) {
        wait_for_gpu();
        uint8_t* bmapped = nullptr;
        D3D12_RANGE brr{0, static_cast<SIZE_T>(bloom_rb_pitch_) * bloom_rb_h_};
        if (SUCCEEDED(bloom_readback_->Map(0, &brr, reinterpret_cast<void**>(&bmapped)))) {
            if (FILE* bf = std::fopen("temp\\bloom_rt.ppm", "wb")) {
                std::fprintf(bf, "P6\n%u %u\n255\n", bloom_rb_w_, bloom_rb_h_);
                std::vector<uint8_t> row(static_cast<size_t>(bloom_rb_w_) * 3);
                for (UINT y = 0; y < bloom_rb_h_; ++y) {
                    const uint8_t* s = bmapped + static_cast<size_t>(y) * bloom_rb_pitch_;
                    for (UINT x = 0; x < bloom_rb_w_; ++x) {
                        row[x * 3 + 0] = s[x * 4 + 0];
                        row[x * 3 + 1] = s[x * 4 + 1];
                        row[x * 3 + 2] = s[x * 4 + 2];
                    }
                    std::fwrite(row.data(), 1, row.size(), bf);
                }
                std::fclose(bf);
                std::fprintf(stderr, "[DumpBloom] %ux%u int=%.3f tint=%.3f/%.3f/%.3f thr=%.4f gain=%.2f \\n",
                             bloom_rb_w_, bloom_rb_h_, vfx_.bloom_intensity, vfx_.bloom_color[0], vfx_.bloom_color[1],
                             vfx_.bloom_color[2], vfx_.bloom_threshold);
            }
            D3D12_RANGE bwr{0, 0};
            bloom_readback_->Unmap(0, &bwr);
        }
    }

    UINT sync_interval = vsync ? 1 : 0;
    UINT present_flags = (!vsync && allow_tearing_) ? DXGI_PRESENT_ALLOW_TEARING : 0;
    swapchain_->Present(sync_interval, present_flags);

    const uint64_t fv = next_fence_++;
    queue_->Signal(fence_, fv);
    fence_values_[frame_idx] = fv;

    // 诊断（HYPERORBIT_TC_VERIFY=1）：把刚上传的大块从显存回读，与 CPU 写的字节对比。
    // 只跑一次：确认 "槽位→实例数据" 这条链路上，显存里到底是不是我们写进去的东西。
    {
        static const bool tc_verify = EngineConfig::get().raw("HYPERORBIT_TC_VERIFY") != nullptr;
        if (tc_verify && !tc_verify_done_ && tc_verify_block_ != static_cast<size_t>(-1)) {
            tc_verify_done_ = true;
            const size_t vbytes = tc_verify_bytes_.size();
            ID3D12Resource* rb = nullptr;
            D3D12_HEAP_PROPERTIES hp{};
            hp.Type = D3D12_HEAP_TYPE_READBACK;
            D3D12_RESOURCE_DESC rd{};
            rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
            rd.Width = vbytes;
            rd.Height = 1;
            rd.DepthOrArraySize = 1;
            rd.MipLevels = 1;
            rd.SampleDesc.Count = 1;
            rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
            if (SUCCEEDED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
                    D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource),
                    reinterpret_cast<void**>(&rb)))) {
                ID3D12CommandAllocator* va = nullptr;
                ID3D12GraphicsCommandList* vl = nullptr;
                if (SUCCEEDED(device_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                        __uuidof(ID3D12CommandAllocator), reinterpret_cast<void**>(&va))) &&
                    SUCCEEDED(device_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, va,
                        nullptr, __uuidof(ID3D12GraphicsCommandList), reinterpret_cast<void**>(&vl)))) {
                    D3D12_RESOURCE_BARRIER tb{};
                    tb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                    tb.Transition.pResource = tile_cache_vram_;
                    tb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                    tb.Transition.StateBefore = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
                    tb.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
                    vl->ResourceBarrier(1, &tb);
                    vl->CopyBufferRegion(rb, 0, tile_cache_vram_,
                                         tc_verify_block_ * 4096ull * sizeof(InstanceData), vbytes);
                    tb.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
                    tb.Transition.StateAfter = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
                    vl->ResourceBarrier(1, &tb);
                    vl->Close();
                    ID3D12CommandList* cl[] = {vl};
                    queue_->ExecuteCommandLists(1, cl);
                    wait_for_gpu();
                    void* m = nullptr;
                    D3D12_RANGE rr{0, static_cast<SIZE_T>(vbytes)};
                    if (SUCCEEDED(rb->Map(0, &rr, &m)) && m) {
                        const uint8_t* got = static_cast<const uint8_t*>(m);
                        const uint8_t* want = tc_verify_bytes_.data();
                        size_t diff_inst = 0;
                        size_t first = static_cast<size_t>(-1);
                        const size_t n_inst = vbytes / sizeof(InstanceData);
                        for (size_t i = 0; i < n_inst; ++i) {
                            if (std::memcmp(got + i * sizeof(InstanceData),
                                            want + i * sizeof(InstanceData), sizeof(InstanceData)) != 0) {
                                ++diff_inst;
                                if (first == static_cast<size_t>(-1)) first = i;
                            }
                        }
                        std::fprintf(stderr, "[TCVerify] blk=%zu inst=%zu diff=%zu\n",
                                     tc_verify_block_, n_inst, diff_inst);
                        if (first != static_cast<size_t>(-1)) {
                            const InstanceData* a = reinterpret_cast<const InstanceData*>(got + first * sizeof(InstanceData));
                            const InstanceData* b = reinterpret_cast<const InstanceData*>(want + first * sizeof(InstanceData));
                            std::fprintf(stderr, "[TCVerify] first=%zu want(%.3f,%.3f rot=%.1f hw=%.3f hh=%.3f sh=%.1f)\n"
                                                 "                     got (%.3f,%.3f rot=%.1f hw=%.3f hh=%.3f sh=%.1f)\n",
                                         first, b->x, b->y, b->rot_rad, b->half_w, b->half_h, b->shape_type,
                                         a->x, a->y, a->rot_rad, a->half_w, a->half_h, a->shape_type);
                        }
                        D3D12_RANGE wr{0, 0};
                        rb->Unmap(0, &wr);
                    }
                }
                if (vl) vl->Release();
                if (va) va->Release();
            }
            if (rb) rb->Release();
        }
    }

    if (prof) {
        const double t_end = prof_now_ms();
        // 慢帧单帧明细：只在超过阈值时打一行，输出量小、本身不干扰时序
        static const bool flog = EngineConfig::get().raw("HYPERORBIT_FLOG") != nullptr;
        static const double flog_th = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_FLOG_MS");
            return s ? std::atof(s) : 6.0;
        }();
        if (flog && (t_end - t_begin) > flog_th) {
            std::fprintf(stderr,
                         "[FS] total=%.2f wait=%.2f build=%.2f tiles=%.2f bodies=%.2f hud=%.2f deco=%.2f "
                         "emit=%.2f scan=%.2f sort=%.2f upload=%.2f submit=%.2f pend=%zu drawn=%lld\n",
                         t_end - t_begin, t_fence - t_begin, t_build - t_fence, t_seg_tiles - t_fence,
                         t_seg_bodies - t_seg_tiles, t_seg_hud - t_seg_bodies, t_build - t_seg_hud,
                         dbg_slot_ms_, t_scan, t_sort, t_upload - t_build,
                         t_end - t_record, cache_pending.size(),
                         static_cast<long long>(g_prof.counters[1]));
        }
        g_prof.wait_ms += t_fence - t_begin;
        g_prof.build_ms += t_build - t_fence;
        g_prof.upload_ms += t_upload - t_build;
        g_prof.record_ms += t_record - t_upload;
        g_prof.submit_ms += t_end - t_record;
        if (prof) {
            g_prof.seg_exec += t_exec - t_record;
            g_prof.seg_present += t_end - t_exec;
        }
        g_prof.seg_tiles += t_seg_tiles - t_fence;
        g_prof.seg_bodies += t_seg_bodies - t_seg_tiles;
        g_prof.seg_hud += t_seg_hud - t_seg_bodies;
        g_prof.seg_deco += t_build - t_seg_hud;
        {
            const double db = t_build - t_fence;
            if (db > g_prof.build_max) g_prof.build_max = db;
            if (db > 1.0) g_prof.build_slow++;
            const double df = t_end - t_begin;
            if (df > g_prof.frame_max) g_prof.frame_max = df;
            // 慢帧画像：平均帧时再低，只要偶尔冒 10 ms+ 的帧，手感就是"卡"。
            // 这里把整帧耗时按桶计数，并记住最慢那帧当时的谱面时间 / 砖数 / 弹字存活数，
            // 方便判断尖刺到底是"负载真涨了"还是"分配/同步抖了一下"。
            if (prof) {
                if (df < 7.0) ++g_prof.slow[0];
                else if (df < 10.0) ++g_prof.slow[1];
                else if (df < 16.0) ++g_prof.slow[2];
                else if (df < 33.0) ++g_prof.slow[3];
                else ++g_prof.slow[4];
                if (df > g_prof.worst_frame_ms) {
                    g_prof.worst_frame_ms = df;
                    g_prof.worst_frame_t = hud.time_sec;
                    g_prof.worst_frame_drawn = static_cast<double>(dbg_tiles_);
                    g_prof.worst_frame_alive = static_cast<double>(popup_alive());
                }
            }
        }
        g_prof.frames++;
        if (g_prof.frames >= 120) g_prof.report();
    }
}

void D3D12Renderer::render(const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud, const CameraState* prev_cam) {
    if (!swapchain_ || !cmd_) return;

    prev_cam_ = prev_cam;
    // SetFrameRate 事件值变了（起/停/换档）⇒ 两种快照全部作废，下一帧强制整帧重画。
    //   必须放在 build_frame 之前：build_frame 的 freeze_hold（跳过清屏）要读同一套有效性。
    if (hud.fps_event_cap != last_event_cap_) {
        last_event_cap_ = hud.fps_event_cap;
        scene_rt_valid_ = false;
        frozen_valid_ = false;
    }
    FrameCtx c{};
    build_frame(c, chart, cam, user_zoom, ap, vsync, hud);
    if (c.N > 0) {
        build_tiles(c, chart, cam, user_zoom, ap, vsync, hud);
        build_decos(c, chart, cam, user_zoom, ap, vsync, hud);
    }
    build_hud_insts(c, chart, cam, user_zoom, ap, vsync, hud);
    build_upload(c, chart, cam, user_zoom, ap, vsync, hud);
    // SetFrameRate 事件值变了（起/停/换档）⇒ 两种快照全部作废，下一帧强制整帧重画。
    const bool freeze_scene = hud.skip_scene_render &&
                              (c.need_post ? scene_rt_valid_ : frozen_valid_);
    if (EngineConfig::get().raw("HYPERORBIT_FPSDBG")) {
        std::fprintf(stderr, "[Freeze] t=%.3f skip=%d need_post=%d scene_ok=%d frozen_ok=%d freeze=%d cap=%d\n",
                     static_cast<double>(hud.time_sec), hud.skip_scene_render ? 1 : 0, c.need_post ? 1 : 0,
                     scene_rt_valid_ ? 1 : 0, frozen_valid_ ? 1 : 0, freeze_scene ? 1 : 0,
                     capture_dst_ ? 1 : 0);
    }
    if (freeze_scene) {
        c.heaps[0] = srv_heap_;
        cmd_->SetDescriptorHeaps(1, c.heaps);
        if (c.need_post) {
            const VfxState cur_vfx = vfx_;
            vfx_ = cached_scene_vfx_;
            record_post(c, chart, cam, user_zoom, ap, vsync, hud);
            vfx_ = cur_vfx;
        } else {
            // 无后处理：场景本来就直画后备缓冲，冻结帧把上一帧快照逐字节拷回去。
            // build_frame 已在本帧跳过清屏，这里再覆盖一次，保证画面 == 上一次真渲染。
            D3D12_RESOURCE_BARRIER b[2]{};
            int bn = 0;
            b[bn].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b[bn].Transition.pResource = backbuffers_[c.frame_idx];
            b[bn].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            b[bn].Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
            b[bn].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
            ++bn;
            if (!frozen_in_src_) {
                b[bn].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                b[bn].Transition.pResource = frozen_rt_;
                b[bn].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                b[bn].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
                b[bn].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
                ++bn;
                frozen_in_src_ = true;
            }
            cmd_->ResourceBarrier(bn, b);
            cmd_->CopyResource(backbuffers_[c.frame_idx], frozen_rt_);
            b[0].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
            b[0].Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
            cmd_->ResourceBarrier(1, &b[0]);
        }
        record_hud_present(c, chart, cam, user_zoom, ap, vsync, hud);
    } else {
        record_world(c, chart, cam, user_zoom, ap, vsync, hud);
        // 有限帧事件的帧：场景若没走后处理，就在叠 HUD 前把整屏原样存进 frozen_rt_，
        // 供后续冻结帧拷回（CopyResource：同格式同尺寸，逐字节一致，不经过采样）。
        if (hud.fps_event_cap > 0.0 && !c.need_post && frozen_rt_) {
            D3D12_RESOURCE_BARRIER b[2]{};
            int bn = 0;
            b[bn].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b[bn].Transition.pResource = backbuffers_[c.frame_idx];
            b[bn].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            b[bn].Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
            b[bn].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
            ++bn;
            if (frozen_in_src_) {
                b[bn].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                b[bn].Transition.pResource = frozen_rt_;
                b[bn].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                b[bn].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
                b[bn].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
                ++bn;
                frozen_in_src_ = false;
            }
            cmd_->ResourceBarrier(bn, b);
            cmd_->CopyResource(frozen_rt_, backbuffers_[c.frame_idx]);
            b[0].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
            b[0].Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
            cmd_->ResourceBarrier(1, &b[0]);
            frozen_valid_ = true;
        }
        record_post(c, chart, cam, user_zoom, ap, vsync, hud);
        record_hud_present(c, chart, cam, user_zoom, ap, vsync, hud);
        cached_scene_vfx_ = vfx_;
        scene_rt_valid_ = c.need_post;   // 直画后备缓冲的帧，scene_rt_ 里是旧内容，不可当冻结源
        mb_prev_x_ = c.cam_x;
        mb_prev_y_ = c.cam_y;
        mb_prev_rot_ = c.rot_rad * (180.0 / 3.14159265358979323846);
        mb_prev_size_ = c.units_half_h;
        mb_prev_valid_ = true;
    }
}
