// render_post.inl — 后处理各趟（PostPS）的录制。
void D3D12Renderer::record_post(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud) {
    auto& bgsep = c.bgsep;
    auto& cur_pso = c.cur_pso;
    auto& cur_root = c.cur_root;
    auto& cur_topo = c.cur_topo;
    auto& fc = c.fc;
    auto& frame_idx = c.frame_idx;
    auto& heaps = c.heaps;
    auto& hom_flash_pack = c.hom_flash_pack;
    auto& need_post = c.need_post;
    auto& rtv = c.rtv;
    auto& scissor = c.scissor;
    auto& vp = c.vp;

    // ---- 以下 lambda 与本文件 build_frame 中的定义逐字相同（跨函数调用，复制以保持零行为差异）----
    auto set_topo = [&](D3D12_PRIMITIVE_TOPOLOGY t) { if (t != cur_topo) { cmd_->IASetPrimitiveTopology(t); cur_topo = t; } };
    auto set_pso = [&](ID3D12PipelineState* p) { if (p != cur_pso) { cmd_->SetPipelineState(p); cur_pso = p; } };
    auto set_root = [&](ID3D12RootSignature* r) { if (r != cur_root) { cmd_->SetGraphicsRootSignature(r); cur_root = r; } };

    // Pass 2: Post-process scene_rt_ -> backbuffer (只在需要后处理时执行)
    gpu_mark(GS_POST_BEGIN);   // 6.677：后处理入口（need_post=false 时与 GS_POST_END 相邻，post≈0）
    if (need_post) {
    if (cam.cam_disabled && scene_rt_) {
        if (scene_format_ == DXGI_FORMAT_R8G8B8A8_UNORM) {
            D3D12_RESOURCE_BARRIER b[2]{};
            b[0].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b[0].Transition.pResource = scene_rt_;
            b[0].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            b[0].Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
            b[0].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
            b[1].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b[1].Transition.pResource = backbuffers_[frame_idx];
            b[1].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            b[1].Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
            b[1].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
            cmd_->ResourceBarrier(2, b);
            cmd_->CopyResource(backbuffers_[frame_idx], scene_rt_);
            b[0].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
            b[0].Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
            b[1].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
            b[1].Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
            cmd_->ResourceBarrier(2, b);
        } else if (post_pso_ && post_cb_upload_ && post_cb_mapped_) {
            D3D12_RESOURCE_BARRIER b{};
            b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b.Transition.pResource = scene_rt_;
            b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            b.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
            b.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            cmd_->ResourceBarrier(1, &b);
            cmd_->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
            cmd_->RSSetViewports(1, &vp);
            cmd_->RSSetScissorRects(1, &scissor);
            set_pso(post_pso_);
            set_root(post_root_sig_);
            cmd_->SetDescriptorHeaps(1, heaps);
            PostConstants pcd{};
            pcd.inv_w = fc.inv_w; pcd.inv_h = fc.inv_h;
            pcd.copy_mode = 1.0f;
            const size_t off = (static_cast<size_t>(frame_idx) * post_cb_cap_ + c.post_cb_slot) * POST_CB_BYTES;
            ++c.post_cb_slot;
            std::memcpy(post_cb_mapped_ + off, &pcd, sizeof(PostConstants));
            cmd_->SetGraphicsRootConstantBufferView(0, post_cb_upload_->GetGPUVirtualAddress() + off);
            cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            cmd_->DrawInstanced(3, 1, 0, 0);
            b.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            b.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
            cmd_->ResourceBarrier(1, &b);
        }
        cmd_->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
        gpu_mark(GS_POST_END);
        return;
    }
    // 6.176 两段后处理：Arcade 开启时两段（VideoBloom 吃 Arcade 抬亮后的输出）；
    // 6.453 路径2 探针：存在回采型 B 段（Chroma2 / Dream2）时也两段——单 PS 内位移段
    //   不能自读刚写的靶，必须两段 pass，B 段末段从 gPost（上游链结果）取样，替代恒采 gScene。
    //   已在主谱 65s(Contrast/灰雾/bloom)、105s(撕裂/白带) 强制两段对照，零可见回归、bloom 未塌陷。
    //   其余 B/C 回采段在 #14 逐支推广时纳入此判定。可用 HYPERORBIT_POSTSPLIT=0/1 显式覆盖。
    static const char* ps_env = EngineConfig::get().raw("HYPERORBIT_POSTSPLIT");
    const bool split_wanted = filter_order::needs_split({
        {"CameraFilterPack_TV_ARCADE", vfx_.arcade_on},
        {"CameraFilterPack_TV_Chromatical2", vfx_.chroma_on},
        {"CameraFilterPack_Distortion_Dream2", vfx_.dd2_on},
    });
    static const char* sq_env0 = EngineConfig::get().raw("HYPERORBIT_SEQPASS");
    const bool seq_env = (sq_env0 == nullptr || std::atoi(sq_env0) != 0);
    const bool post_split = (post_rt_ != nullptr) &&
        (ps_env ? (std::atoi(ps_env) != 0) : (split_wanted && !seq_env));
    static const char* ms_env = EngineConfig::get().raw("HYPERORBIT_MULTISPLIT");
    const bool multi_split = post_split && (w1_rt_ != nullptr) && (w2_rt_ != nullptr) &&
        (ms_env != nullptr && std::atoi(ms_env) != 0);
    static const char* pn_env = EngineConfig::get().raw("HYPERORBIT_PN");
    const int pn = (pn_env != nullptr && std::atoi(pn_env) > 0) ? std::atoi(pn_env) : 4;
    const bool p1_only = (pn <= 1);
    static const bool kNoHalf = EngineConfig::get().raw("HYPERORBIT_NOHALF") != nullptr;
    static const char* kBlurModelEnv = EngineConfig::get().raw("HYPERORBIT_BLURMODEL");
    static const int kBlurModel = (kBlurModelEnv && *kBlurModelEnv) ? std::atoi(kBlurModelEnv) : 0;
    const bool use_half = (vfx_.blur_movie > 0.5f) && (vfx_.blur_radius > 0.0f) &&
                          (vfx_.blur_fast >= 1.5f) && (half_rt_ != nullptr) &&
                          !kNoHalf && (kBlurModel != 1);
    static const bool kFdbg = EngineConfig::get().raw("HYPERORBIT_FDBG") != nullptr;
    if (kFdbg) {
        std::fprintf(stderr, "[Pass] t=%.3f post_split=%d bloom_rt=%d post_rt=%d half=%d bw=%u bh=%u bl=%.3f thr=%.3f arcade=%d chroma=%d ca=%.3f cfade=%.3f\n",
                     hud.time_sec, post_split ? 1 : 0, bloom_rt_ ? 1 : 0, post_rt_ ? 1 : 0, use_half ? 1 : 0,
                     bloom_tw_, bloom_th_, static_cast<double>(vfx_.bloom_intensity),
                     static_cast<double>(vfx_.bloom_threshold), vfx_.arcade_on ? 1 : 0,
                     vfx_.chroma_on ? 1 : 0, static_cast<double>(vfx_.chroma_a), static_cast<double>(vfx_.chroma_fade));
    }

    auto build_pc = [&](float copy_mode_in, const VfxPostScalars& v) -> PostConstants {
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
            const bool same_seq = mb_prev_valid_ && std::abs(hud.time_sec - mb_prev_t_sec_) < 0.1;
            prev_shx = same_seq ? (mb_prev_shake_dx_ + mb_prev_cam_dx_) : (v.shake_dx + v.cam_dx);
            prev_shy = same_seq ? (mb_prev_shake_dy_ + mb_prev_cam_dy_) : (v.shake_dy + v.cam_dy);
        }
        return build_pc_impl(c, v, copy_mode_in, use_half, hud, cam, pmb_eff, mb_psize,
                             width_, height_, bloom_tw_, bloom_th_, bloom_rt_, mb_prev_valid_,
                             prev_shx, prev_shy);
    };
    uint32_t& post_cb_slot = c.post_cb_slot;
    auto bind_post_cb = [&](const PostConstants& p) {
        if (!ensure_post_cb_capacity(static_cast<size_t>(post_cb_slot) + 1) ||
            !post_cb_upload_ || !post_cb_mapped_) {
            if (EngineConfig::get().raw("HYPERORBIT_FDBG"))
                std::fprintf(stderr, "[CBFAIL] slot=%u up=%d map=%d cm=%.2f\n", post_cb_slot,
                             post_cb_upload_ ? 1 : 0, post_cb_mapped_ ? 1 : 0, static_cast<double>(p.copy_mode));
            return;
        }
        const size_t off = (static_cast<size_t>(frame_idx) * post_cb_cap_ + post_cb_slot) * POST_CB_BYTES;
        if (EngineConfig::get().raw("HYPERORBIT_FDBG"))
            std::fprintf(stderr, "[CB] slot=%u off=%zu cm=%.2f gray=%.3f\n", post_cb_slot, off,
                         static_cast<double>(p.copy_mode), static_cast<double>(p.grayscale));
        ++post_cb_slot;
        std::memcpy(post_cb_mapped_ + off, &p, sizeof(PostConstants));
        cmd_->SetGraphicsRootConstantBufferView(0, post_cb_upload_->GetGPUVirtualAddress() + off);
    };
    {
        D3D12_RESOURCE_BARRIER rb[2]{};
        UINT bn = 0;
        rb[bn].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        rb[bn].Transition.pResource = scene_rt_;
        rb[bn].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        rb[bn].Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        rb[bn].Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        ++bn;
        if (bgsep) {
            rb[bn].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            rb[bn].Transition.pResource = bg_rt_;
            rb[bn].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            rb[bn].Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
            rb[bn].Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            ++bn;
            bg_in_srv_ = true;
        }
        cmd_->ResourceBarrier(bn, rb);
    }

    // 原版 Blur_Movie 的 pass 跑在 1/FastFilter 分辨率上（IL：GetTemporary(w/ff, h/ff) → 糊 → 放大）。
    // 先把 scene 降采样到 half_rt_，blur 分支从它取样，这样高频细节是真的被丢掉了。
    // 切片 b：multi_split 时 half 改在 P2 后从 W2(gWork2) 重降采样（见 P2 后 pass），链前不从 gScene 采。
    if (use_half && !multi_split && (!seq_env || post_split)) {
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

    const bool use_bloom_rt = (vfx_.bloom_intensity > 1e-5f) && (bloom_rt_ != nullptr) &&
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
    // 6.532：VideoBloom 模糊乒乓链 + 多级合流（IL VideoBloom.cs:107-175 BloomBlit；asm vb0/vb1/vb2）
    //   pass0 = vb1_full 5-tap 迭代（intM 趟，num4 每趟 ×1.4142135，源在 A→P→Q 之间乒乓，**全分辨率**）
    //   pass1 = vb2_full 分数复合 src + frac·(blur − src)，落到 B（MediumBloom，w×h）
    //   LargeAmount≠0 时再跑一条更长的链落到 D（LargeBloom）；IL 默认 0 ⇒ 整段 dormant
    //   1080p 显存：B/D 各 352·198·8 B≈0.53 MiB，P/Q 各 1920·1080·8 B≈15.82 MiB ⇒ 合计 ≈32.7 MiB
    const float kBloomLargeAmt = [] {
        const char* e = EngineConfig::get().raw("HYPERORBIT_BLOOMLARGE");
        return e ? static_cast<float>(std::atof(e)) : 0.0f;   // 调试用：谱面 BloomEvent 无 LargeAmount 字段
    }();
    auto draw_bloom_pass = [&](ID3D12Resource* dst, UINT dst_rtv, UINT dst_w, UINT dst_h, int src_sel,
                               float ox, float oy, float oz, float ow, float frac, float mode) {
        D3D12_CPU_DESCRIPTOR_HANDLE drt = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
        drt.ptr += static_cast<SIZE_T>(dst_rtv) * rtv_inc_;
        cmd_->OMSetRenderTargets(1, &drt, FALSE, nullptr);
        D3D12_VIEWPORT dvv{0.0f, 0.0f, static_cast<float>(dst_w), static_cast<float>(dst_h), 0.0f, 1.0f};
        D3D12_RECT dsc{0, 0, static_cast<LONG>(dst_w), static_cast<LONG>(dst_h)};
        cmd_->RSSetViewports(1, &dvv);
        cmd_->RSSetScissorRects(1, &dsc);
        set_pso(post_bloom_blur_pso_ ? post_bloom_blur_pso_ : post_pso_half_);
        set_root(post_root_sig_);
        cmd_->SetDescriptorHeaps(1, heaps);
        PostConstants pb{};
        pb.time_sec = static_cast<float>(hud.time_sec);
        pb.inv_w = 1.0f / static_cast<float>(dst_w);
        pb.inv_h = 1.0f / static_cast<float>(dst_h);
        pb.copy_mode = mode;
        pb.bloom_src_sel = static_cast<float>(src_sel);
        pb.bloom_spread_x = ox;
        pb.bloom_spread_y = oy;
        pb.bloom_spread_z = oz;
        pb.bloom_spread_w = ow;
        pb.bloom_frac_cur = frac;
        bind_post_cb(pb);
        cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        cmd_->DrawInstanced(3, 1, 0, 0);
    };
    auto run_bloom_chain = [&]() {
        const char* lg = EngineConfig::get().raw("HYPERORBIT_BLOOM_LEGACY");
        if (lg != nullptr && lg[0] == '1') return;
        if (!bloom_med_rt_ || !bloom_ping_rt_ || !bloom_pong_rt_ || !post_pso_half_) return;
        if (width_ < 2 || height_ < 2 || bloom_tw_ < 2 || bloom_th_ < 2) return;
        D3D12_RESOURCE_STATES st_med = bloom_mid_in_srv_ ? D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE : D3D12_RESOURCE_STATE_RENDER_TARGET;
        D3D12_RESOURCE_STATES st_lrg = st_med;
        D3D12_RESOURCE_STATES st_ping = st_med;
        D3D12_RESOURCE_STATES st_pong = st_med;
        auto bloom_to_state = [&](ID3D12Resource* r, D3D12_RESOURCE_STATES& cur, D3D12_RESOURCE_STATES dst_st) {
            if (!r || cur == dst_st) return;
            D3D12_RESOURCE_BARRIER b{};
            b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            b.Transition.pResource = r;
            b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            b.Transition.StateBefore = cur;
            b.Transition.StateAfter = dst_st;
            cmd_->ResourceBarrier(1, &b);
            cur = dst_st;
        };
        const float num = 198.0f / static_cast<float>(std::max(1, height_));   // IL：num = 198/height
        // SRC: VideoBloom.cs:88-97 videoBlurGetMaxScaleFor
        auto scale_for = [](float radius) {
            if (radius <= 0.0f) return 0.0f;
            if (radius < 10.0f) return 0.1f * radius * 1.468417f;
            if (radius < 36.3287f) return 0.127368f * radius + 0.194737f;
            return 0.8f * std::sqrt(radius);
        };
        // vb0 的 cb0[3] = 5-tap 核尺度（前两项 ±o1、后两项 ±o2）
        const float bx = 1.3333334f, by = 0.3333334f, bz = -0.3333334f, bw = 1.3333334f;
        auto run_level = [&](float kernel_scale, ID3D12Resource* dst, D3D12_RESOURCE_STATES& dst_st, UINT dst_rtv,
                             UINT dst_w, UINT dst_h) {
            const float radius = 50.0f * kernel_scale * num;   // KernelSize(50) × 该级核尺度 × num
            const float sc = scale_for(radius);
            int iters = static_cast<int>(sc);
            if (iters < 0) iters = 0;
            float frac = sc - static_cast<float>(iters);
            float num4 = 1.0f;
            int src_sel = 0;   // 0 = A（t3 亮部靶）
            for (int i = 0; i < iters; ++i) {
                const bool to_ping = (i % 2) == 0;
                ID3D12Resource* tgt = to_ping ? bloom_ping_rt_ : bloom_pong_rt_;
                D3D12_RESOURCE_STATES& tgt_st = to_ping ? st_ping : st_pong;
                bloom_to_state(tgt, tgt_st, D3D12_RESOURCE_STATE_RENDER_TARGET);
                const UINT tgt_rtv = static_cast<UINT>(FRAME_COUNT + 10 + (to_ping ? 0 : 1));
                const float num5 = ((i % 2) != 0) ? -1.0f : 1.0f;
                const float tx = (src_sel == 0) ? (1.0f / static_cast<float>(bloom_tw_))
                                                : (1.0f / static_cast<float>(bloom_pw_));
                const float ty = (src_sel == 0) ? (1.0f / static_cast<float>(bloom_th_))
                                                : (1.0f / static_cast<float>(bloom_ph_));
                draw_bloom_pass(tgt, tgt_rtv, bloom_pw_, bloom_ph_, src_sel,
                                bx * num4 * num5 * tx, by * num4 * ty, bz * num4 * num5 * tx, bw * num4 * ty, 0.0f, 4.0f);
                bloom_to_state(tgt, tgt_st, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                num4 *= 1.4142135f;
                src_sel = to_ping ? 1 : 2;
            }
            const float last_num5 = ((iters % 2) != 0) ? -1.0f : 1.0f;
            const float tx = (src_sel == 0) ? (1.0f / static_cast<float>(bloom_tw_))
                                            : (1.0f / static_cast<float>(bloom_pw_));
            const float ty = (src_sel == 0) ? (1.0f / static_cast<float>(bloom_th_))
                                            : (1.0f / static_cast<float>(bloom_ph_));
            // pass1：分数复合，输出降回 w×h（B / D）
            bloom_to_state(dst, dst_st, D3D12_RESOURCE_STATE_RENDER_TARGET);
            draw_bloom_pass(dst, dst_rtv, dst_w, dst_h, src_sel,
                            bx * num4 * last_num5 * tx, by * num4 * ty, bz * num4 * last_num5 * tx, bw * num4 * ty, frac, 4.1f);
        };
        run_level(1.0f, bloom_med_rt_, st_med, static_cast<UINT>(FRAME_COUNT + 8), bloom_tw_, bloom_th_);
        if (bloom_lrg_rt_ && kBloomLargeAmt > 0.0f)
            run_level(3.0f, bloom_lrg_rt_, st_lrg, static_cast<UINT>(FRAME_COUNT + 9), bloom_tw_, bloom_th_);
        {
            struct { ID3D12Resource* r; D3D12_RESOURCE_STATES* st; } items[4] = {
                {bloom_med_rt_, &st_med}, {bloom_lrg_rt_, &st_lrg},
                {bloom_ping_rt_, &st_ping}, {bloom_pong_rt_, &st_pong}
            };
            D3D12_RESOURCE_BARRIER b4[4]{};
            UINT bn = 0;
            for (auto& it : items) {
                if (!it.r || *it.st == D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE) continue;
                b4[bn].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                b4[bn].Transition.pResource = it.r;
                b4[bn].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                b4[bn].Transition.StateBefore = *it.st;
                b4[bn].Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
                *it.st = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
                ++bn;
            }
            if (bn > 0) cmd_->ResourceBarrier(bn, b4);
        }
        bloom_mid_in_srv_ = true;
    };

    // 6.532：BlurHole 的模糊趟（btsh_1 垂直 / btsh_3 水平，3 抽头 ×1/3，两轮、第二轮 amount×2）。
    //   原版 CameraFilterPack_Blur_Tilt_Shift_Hole 是三次独立 Blit：
    //     pass2(source→RT3) → pass0(RT3→RT4) → `_Amount×2` → pass2(RT4→RT3) → pass0(RT3→RT4)
    //     → SetTexture("_MainTex2", RT4) → pass1(source→dest) 复合   （il_all.txt:3258/3264/3278/3284/3299）
    //   单趟 PS 内取不到"第二趟的结果"，故这里把模糊图铺进乒乓靶（复用 6.532 的 P/Q + post_pso_half_），
    //   复合趟（post.hlsl 的 bh_alpha_in<−0.5 分支）按 btsh_2 的 o = lerp(t1, t0, m) 采样 t1 = gBloomPong。
    //   四趟落靶顺序：V(源)→ping、H(ping)→pong、V(pong,amt×2)→ping、H(ping)→pong，
    //   末趟正好落在 pong = t29，与复合趟采样口一致。
    auto run_bh_blur = [&](PostConstants& base) {
        if (base.bh_on < 0.5f || base.bh_alpha_in >= -0.5f) return;
        if (!bloom_ping_rt_ || !bloom_pong_rt_ || !post_pso_half_) return;
        if (width_ < 2 || height_ < 2) return;
        bloom_mid_in_srv_ = false;
        D3D12_RESOURCE_STATES st_ping = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        D3D12_RESOURCE_STATES st_pong = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        auto set_rt_state = [&](ID3D12Resource* r, D3D12_RESOURCE_STATES& cur, D3D12_RESOURCE_STATES want) {
            if (!r || cur == want) return;
            D3D12_RESOURCE_BARRIER tb{};
            tb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            tb.Transition.pResource = r;
            tb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            tb.Transition.StateBefore = cur;
            tb.Transition.StateAfter = want;
            cmd_->ResourceBarrier(1, &tb);
            cur = want;
        };
        const float fw = static_cast<float>(std::max(1, width_));
        const float fh = static_cast<float>(std::max(1, height_));
        const int ff = std::max(1, vfx_.bh_fast);
        const UINT bh_w = std::max<UINT>(1, std::min<UINT>(bloom_pw_, static_cast<UINT>(std::max(1, width_ / ff))));
        const UINT bh_h = std::max<UINT>(1, std::min<UINT>(bloom_ph_, static_cast<UINT>(std::max(1, height_ / ff))));
        const float bpw = static_cast<float>(bh_w);
        const float bph = static_cast<float>(bh_h);
        const float uv_sc = static_cast<float>(bh_w) / static_cast<float>(std::max<UINT>(1, bloom_pw_));
        base.bh_alpha = uv_sc;
        struct BhPass { int rtv_off; float mode; int src_sel; float amt_scale; };
        const BhPass bh_passes[4] = {
            {10, 5.1f, 0, 1.0f}, {11, 5.0f, 1, 1.0f}, {10, 5.1f, 2, 2.0f}, {11, 5.0f, 1, 2.0f},
        };
        for (const BhPass& bp : bh_passes) {
            if (bp.src_sel == 1) set_rt_state(bloom_ping_rt_, st_ping, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            else if (bp.src_sel == 2) set_rt_state(bloom_pong_rt_, st_pong, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            if (bp.rtv_off == 10) set_rt_state(bloom_ping_rt_, st_ping, D3D12_RESOURCE_STATE_RENDER_TARGET);
            else set_rt_state(bloom_pong_rt_, st_pong, D3D12_RESOURCE_STATE_RENDER_TARGET);
            D3D12_CPU_DESCRIPTOR_HANDLE bdrt = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
            bdrt.ptr += static_cast<SIZE_T>(FRAME_COUNT + bp.rtv_off) * rtv_inc_;
            cmd_->OMSetRenderTargets(1, &bdrt, FALSE, nullptr);
            D3D12_VIEWPORT bhvp{0.0f, 0.0f, bpw, bph, 0.0f, 1.0f};
            D3D12_RECT bhsc{0, 0, static_cast<LONG>(bpw), static_cast<LONG>(bph)};
            cmd_->RSSetViewports(1, &bhvp);
            cmd_->RSSetScissorRects(1, &bhsc);
            set_pso(post_pso_half_);
            set_root(post_root_sig_);
            cmd_->SetDescriptorHeaps(1, heaps);
            PostConstants bhpb = base;              // 复用同一批 bh_* / src_mode uniform
            bhpb.copy_mode = bp.mode;
            bhpb.bloom_src_sel = static_cast<float>(bp.src_sel);
            bhpb.bh_size = base.bh_size * bp.amt_scale;
            bhpb.bh_alpha = uv_sc;
            bhpb.inv_w = 1.0f / fw;
            bhpb.inv_h = 1.0f / fh;
            bind_post_cb(bhpb);
            cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            cmd_->DrawInstanced(3, 1, 0, 0);
            if (EngineConfig::get().raw("HYPERORBIT_BHDBG"))
                std::fprintf(stderr, "[BH] t=%.3f cm=%.1f sel=%d rt=%ux%u rad=%.4f spot=%.4f amt=%.3f c=%.3f,%.3f\n",
                             hud.time_sec, static_cast<double>(bp.mode), bp.src_sel,
                             static_cast<unsigned>(bpw), static_cast<unsigned>(bph),
                             static_cast<double>(base.bh_radius), static_cast<double>(base.bh_spot),
                             static_cast<double>(bhpb.bh_size),
                             static_cast<double>(base.bh_cx), static_cast<double>(base.bh_cy));
        }
        set_rt_state(bloom_ping_rt_, st_ping, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        set_rt_state(bloom_pong_rt_, st_pong, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        bloom_mid_in_srv_ = true;
    };

    if (use_bloom_rt && (!seq_env || post_split || multi_split)) {
        gpu_mark(GS_BLOOM_BEGIN);   // 6.677：泛光亮部趟起点（乒乓链紧跟其后）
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
        set_pso(post_pso_half_);   // 6.533：A 靶已升 R16G16B16A16_FLOAT，写它的趟必须用 half PSO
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
        // 6.532：亮部靶写好之后立刻跑模糊乒乓链（B/D），供下面的合成段采样 t26/t27
        run_bloom_chain();
        gpu_mark(GS_BLOOM_END);   // 6.677：泛光链结束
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
        // 6.658：pass 表搬到 post_seq_table.h，背景链（render_world.inl）共用同一张，避免两份顺序表漂移。
        const auto& kSeqDefs = kPostSeqDefs;
        auto seq_cls = [](size_t id) -> const char* {
            for (const auto& d : kSeqDefs) if (d.id == id) return d.cls;
            return nullptr;
        };
        auto seq_known = [](size_t id) { for (const auto& d : kSeqDefs) if (d.id == id) return true; return false; };
        auto seq_gated = [](bool VfxPostScalars::* p) {
            for (const auto& d : kSeqDefs) if (d.gate == p) return true;
            return false;
        };
        bool others = false;
        for (size_t i = 0; i < static_cast<size_t>(FilterType::Count); ++i) {
            if (i >= static_cast<size_t>(FilterType::GenFirst)) continue;
            if (seq_known(i)) continue;
            // ExtraRotation = 采背景层时的 uv 变形（BGMovingCam 上的组件），只在背景合成时生效。
            if (i == static_cast<size_t>(FilterType::ExtraRotation)) continue;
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
            // chroma_on / dd2_on 已进链（回采型单趟，E043）；Arcade 的 legacy/advanced 两支现在
            //   都在链上（legacy 走伪 id、advanced 走 pass 表），所以不能再拿 combined arcade_on 一票回退。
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
        // 中性 VfxPostScalars：全零不等于"无滤镜"——Fisheye 恒等是 0.5、Waves/LightWater 关闭是 -1（同 need_post 口径）
        auto neutral_vfx = [&]() -> VfxPostScalars {
            VfxPostScalars n{};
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
            const size_t kScreenTileId = static_cast<size_t>(FilterType::Count) + 3;
            const size_t kScreenScrollId = static_cast<size_t>(FilterType::Count) + 4;
            // 6.6xx：legacy Arcade（CameraFilterPackLegacy_TV_ARCADE，真值 slot 15）不是 FilterType 的
            //   动态支；给伪 id 单独进链，才能和 advanced Arcade（加载期追加）各占各的位置。
            const size_t kArcadeLegId = static_cast<size_t>(FilterType::Count) + 5;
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
                } else if (d.id == static_cast<size_t>(FilterType::WideScreenCircle)) {
                    on = vfx_.vig_on;
                } else if (d.id == static_cast<size_t>(FilterType::WideScreenHV)) {
                    on = vfx_.vigh_on;
                } else if (d.id == static_cast<size_t>(FilterType::Vignette)) {
                    on = (std::abs(val - neutral) > 1e-6f);
                } else if (int gk = g2_kind_of(d.id); gk != 0) {
                    on = (vfx_.g2_on && vfx_.g2_kind == gk);
                } else if (int ek = edge_kind_of(d.id); ek != 0) {
                    on = (vfx_.edge_on && vfx_.edge_kind == ek);
                }
                if (on) chain.emplace_back(d.id, val);
            }
            for (size_t g = 0; g < VfxState::kGenFilterCap; ++g) {
                if (vfx_.gen[g].on) {
                    chain.emplace_back(static_cast<size_t>(FilterType::GenFirst) + g, 1.0f);
                }
            }
            if (vfx_.chroma_on) chain.emplace_back(kChroma2Id, 1.0f);
            if (vfx_.blur_movie > 0.5f && vfx_.blur_radius > 0.0f)
                chain.emplace_back(kBlurMovieId, vfx_.blur_radius);
            if (vfx_.bloom_intensity > 1e-5f && bloom_rt_ != nullptr && bloom_tw_ > 1 && bloom_th_ > 1)
                chain.emplace_back(kBloomId, vfx_.bloom_intensity);
            if (vfx_.screen_tile_x != 1.0f || vfx_.screen_tile_y != 1.0f) {
                chain.emplace_back(kScreenTileId, 1.0f);
            }
            if (vfx_.scroll_x != 0.0f || vfx_.scroll_y != 0.0f) {
                chain.emplace_back(kScreenScrollId, 1.0f);
            }
            // legacy Arcade = 预制体 slot 15 的组件，必须从第一趟就参与（Bloom 要吃它抬亮后的输出）
            if (vfx_.arcade_on_leg) chain.emplace_back(kArcadeLegId, 1.0f);
            // 顺序 = 原版组件顺序：静态段查 filter_order 的 slot；高级滤镜用 filter_rank（谱面首现序）
            std::stable_sort(chain.begin(), chain.end(), [&](const auto& a, const auto& b) {
                auto key = [&](size_t id) -> int {
                    if (id == static_cast<size_t>(FilterType::Count)) return 32;   // VideoBloom
                    // 6.6xx：ScreenTile / ScreenScroll 是预制体槽 34/35 的组件，不是"末段"。
                    //   原先写 90000 会让它们在所有动态滤镜之后执行，与 Aberration→Tile→Dream2/Movie 的真值反了。
                    if (id == kScreenTileId) return 34;
                    if (id == kScreenScrollId) return 35;
                    if (id == kArcadeLegId) {
                        return filter_order::slot_of(filter_order::kPlaneFg, "CameraFilterPackLegacy_TV_ARCADE");
                    }
                    // 动态段用 advanced 专属首现序（legacy 事件不装组件，不能占位）
                    if (id == kBlurMovieId)  // Blur_Movie 与 legacy Blur_Blurry 共用 FilterType::Blur ⇒ 共用首现序
                        return 5000 + static_cast<int>(vfx_.filter_rank_adv[static_cast<size_t>(FilterType::Blur)]);
                    if (id == kChroma2Id)   // chroma2 与 legacy Aberration 共用 filter_id ⇒ 共用首现序
                        return 5000 + static_cast<int>(
                            vfx_.filter_rank_adv[static_cast<size_t>(FilterType::Aberration)]);
                    const char* c = seq_cls(id);
                    if (c != nullptr && c[0] != '\0') {
                        const int slot = filter_order::slot_of(filter_order::kPlaneFg, c);
                        if (slot > 0) return slot;
                    }
                    return 5000 + static_cast<int>(vfx_.filter_rank_adv[id]);
                };
                return key(a.first) < key(b.first);
            });
            // 6.682 归因：post 是最贵的一段，但"几趟 × 每趟多少"一直没人量过。
            //   这里把趟数与其中能走迷你入口的趟数记进 [Prof]，report 时按 gpu_post 除出单趟成本。
            g_prof.seq_passes += static_cast<long long>(chain.size());
            g_prof.seq_last = static_cast<int>(chain.size());
            if (g_prof.seq_last > g_prof.seq_max) g_prof.seq_max = g_prof.seq_last;
            for (const auto& it : chain) {
                if (post_single_op_of(it.first) != 0u || post_has_dedicated_pso(it.first)) ++g_prof.seq_single;
            }
            // 逐趟打点用的"本帧链长 + 各趟 id"（回读在 ts_harvest，晚 FRAME_COUNT 帧）
            static_assert(kGpuSeqMax >= std::size(kPostSeqDefs),
                          "kGpuSeqMax 小于顺序链表的条目数 ⇒ 逐趟归因会被静默截断，先把 renderer.h 的槽位加上去");
            if (g_prof.on) {
                ts_seq_len_[frame_idx] =
                    static_cast<unsigned char>(std::min<size_t>(chain.size(), kGpuSeqMax));
                for (size_t i = 0; i < chain.size() && i < kGpuSeqMax; ++i) {
                    g_prof.seq_ids[i] = static_cast<int>(chain[i].first);
                }
            }
            int mode = 0;              // 0 = 合成场景（gScene over gSceneBg）
            if (EngineConfig::get().raw("HYPERORBIT_SEQMODE")) mode = std::atoi(EngineConfig::get().raw("HYPERORBIT_SEQMODE"));   // 调试：强制末段取样源
            if (EngineConfig::get().raw("HYPERORBIT_SEQDBG")) {
                std::fprintf(stderr, "[Seq] chain t=%.3f n=%zu:", hud.time_sec, chain.size());
                for (const auto& it : chain) {
                    if (it.first == kBloomId) std::fprintf(stderr, " bloom(%.2f)", static_cast<double>(it.second));
                    else if (it.first == kChroma2Id) std::fprintf(stderr, " chroma2(%.3f)", static_cast<double>(it.second));
                    else if (it.first == kBlurMovieId) std::fprintf(stderr, " blurmovie(%.4f)", static_cast<double>(it.second));
                    else if (it.first == kScreenTileId) std::fprintf(stderr, " tile(%.3f)", static_cast<double>(it.second));
                    else if (it.first == kScreenScrollId) std::fprintf(stderr, " scroll(%.3f)", static_cast<double>(it.second));
                    else if (it.first == kArcadeLegId) std::fprintf(stderr, " arcadeL(%.3f)", static_cast<double>(it.second));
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
            // 6.683：Blur_Movie 趟要往 half_rt_ 写一版（见下面 movie_half 分支），状态同样按局部记账
            D3D12_RESOURCE_STATES st_half = st_of(half_in_srv_);
            // 6.686：movie 那趟还会先往 half2_rt_ 写一版"降采样源"
            D3D12_RESOURCE_STATES st_half2 = st_of(half2_in_srv_);
            D3D12_RESOURCE_STATES st_mb_vel = st_of(mb_vel_in_srv_);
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
            static const char* kSeqDumpEnv = EngineConfig::get().raw("HYPERORBIT_SEQDUMP");
            static const char* kSeqModeEnv = EngineConfig::get().raw("HYPERORBIT_SEQMODE");
            static const bool kShowBloomOn = EngineConfig::get().raw("HYPERORBIT_SHOWBLOOM") != nullptr;
            static const bool kSeqDbgOn = EngineConfig::get().raw("HYPERORBIT_SEQDBG") != nullptr;
            static const bool kBhDbgOn = EngineConfig::get().raw("HYPERORBIT_BHDBG") != nullptr;
            static const bool kSingleDbgOn = EngineConfig::get().raw("HYPERORBIT_SINGLEDBG") != nullptr;
            static const char* kSingleEnv = EngineConfig::get().raw("HYPERORBIT_SINGLE");
            static const bool single_ok = !(kSingleEnv != nullptr && std::atoi(kSingleEnv) == 0);
            static const char* kSingleSkip = EngineConfig::get().raw("HYPERORBIT_SINGLESKIP");
            static const int kSingleSkipOp = kSingleSkip ? std::atoi(kSingleSkip) : 0;
            static const bool kNoBlur = EngineConfig::get().raw("HYPERORBIT_NOBLUR") != nullptr;
            static const bool kBlurRaw = EngineConfig::get().raw("HYPERORBIT_BLURRAW") != nullptr;
            static const char* kBlurStepEnv = EngineConfig::get().raw("HYPERORBIT_BLURSTEP");
            static const bool kForceGray = EngineConfig::get().raw("HYPERORBIT_FORCEGRAY") != nullptr;
            static const float kBloomGain = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_BLOOMGAIN");
                return s ? std::strtof(s, nullptr) : 1.0f;
            }();
            static const bool kNoBloomRt = EngineConfig::get().raw("HYPERORBIT_NOBLOOMRT") != nullptr;
            static const char* kBloomLegEnv = EngineConfig::get().raw("HYPERORBIT_BLOOM_LEGACY");
            static const char* kBloomLargeEnv = EngineConfig::get().raw("HYPERORBIT_BLOOMLARGE");
            static const float kBloomLargeAmt = kBloomLargeEnv ? static_cast<float>(std::atof(kBloomLargeEnv)) : 0.0f;
            static const char* kBloomBlendEnv = EngineConfig::get().raw("HYPERORBIT_BLOOMBLEND");
            static const char* kShowBloomEnv = EngineConfig::get().raw("HYPERORBIT_SHOWBLOOM");
            static const float kShowBloomVal = kShowBloomEnv ? std::strtof(kShowBloomEnv, nullptr) : 0.0f;

            const bool tail_identity =
                !vfx_.vigh_on &&
                hom_flash_pack == 0.0f &&
                !vfx_.er_on &&
                !kSeqDumpEnv && !kSeqModeEnv &&
                !chain.empty();
            const bool tail_fusable =
                !vfx_.vigh_on && !vfx_.er_on && !kSeqDumpEnv && !kSeqModeEnv &&
                !kShowBloomOn && !kSeqDbgOn && !chain.empty();
            bool tail_was_fused = false;

            set_root(post_root_sig_);
            cmd_->SetDescriptorHeaps(1, heaps);
            cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

            auto fill_tail_fields = [&](PostConstants& pt) {
                pt.flash_pack = hom_flash_pack;
            };

            int pass = 0;
            int dst_wi = 0;
            for (size_t ci = 0; ci < chain.size(); ++ci) {
                const auto& it = chain[ci];
                const bool is_bloom = (it.first == kBloomId);
                if (pass < static_cast<int>(kGpuSeqMax)) gpu_mark(GS_SEQ0 + pass);

                uint32_t single_op = 0u;
                ID3D12PipelineState* chosen_pso = post_pso_;
                if (!kShowBloomOn && !kSeqDbgOn && !(pass == 0 && mode == 0 && vfx_.er_on)) {
                    if (is_bloom && post_bloom_combine_pso_) {
                        chosen_pso = post_bloom_combine_pso_;
                    } else if (it.first == static_cast<size_t>(FilterType::MotionBlur) &&
                               post_mb_pso_ && post_mb_vel_pso_ && mb_vel_rt_) {
                        chosen_pso = post_mb_pso_;
                    } else if (it.first == static_cast<size_t>(FilterType::Blur) && post_blur_blurry_pso_) {
                        chosen_pso = post_blur_blurry_pso_;
                    } else if (it.first == static_cast<size_t>(FilterType::BlurGaussian) && post_blur_gauss_pso_) {
                        chosen_pso = post_blur_gauss_pso_;
                    } else if (it.first == static_cast<size_t>(FilterType::BlurFocus) && post_blur_focus_pso_) {
                        chosen_pso = post_blur_focus_pso_;
                    } else if (it.first == static_cast<size_t>(FilterType::VHS) && post_vhs_pso_) {
                        chosen_pso = post_vhs_pso_;
                    } else if (single_ok && post_single_pso_ != nullptr) {
                        single_op = post_single_op_of(it.first);
                        if (single_op != 0u && kSingleSkipOp == static_cast<int>(single_op))
                            single_op = 0u;
                        if (single_op != 0u) chosen_pso = post_single_pso_;
                    }
                }
                const bool movie_half = (it.first == kBlurMovieId) && use_half &&
                                        (half_rt_ != nullptr) && (half2_rt_ != nullptr) &&
                                        (post_single_pso_ != nullptr) && (post_movie_pso_ != nullptr);
                const bool is_mini = (chosen_pso != post_pso_) || movie_half;

                PostConstants p{};
                if (is_mini) {
                    p.time_sec = static_cast<float>(hud.time_sec);
                    p.inv_w = fc.inv_w;
                    p.inv_h = fc.inv_h;
                    p.src_mode = static_cast<float>(mode);
                    if (is_bloom) {
                        p.bloom_int = vfx_.bloom_intensity * kBloomGain;
                        p.bloom_r = vfx_.bloom_color[0];
                        p.bloom_g = vfx_.bloom_color[1];
                        p.bloom_b = vfx_.bloom_color[2];
                        p.bloom_on = (vfx_.bloom_intensity > 1e-5f && bloom_rt_ != nullptr &&
                                      bloom_tw_ > 1 && bloom_th_ > 1 && !kNoBloomRt) ? 1.0f : 0.0f;
                        p.bloom_legacy = (kBloomLegEnv != nullptr && kBloomLegEnv[0] == '1') ? 1.0f : 0.0f;
                        p.bloom_blend_mode = (kBloomBlendEnv != nullptr && kBloomBlendEnv[0] == '1') ? 1.0f : 0.0f;
                        p.bloom_lrg_w = 0.5f * p.bloom_int * kBloomLargeAmt;
                        p.bloom_tex_x = bloom_tw_ ? (1.0f / static_cast<float>(bloom_tw_)) : 0.0f;
                        p.bloom_tex_y = bloom_th_ ? (1.0f / static_cast<float>(bloom_th_)) : 0.0f;
                        p.show_bloom = kShowBloomVal;
                    } else if (chosen_pso == post_mb_pso_) {
                        const float mb_scale = vfx_.filter_val[static_cast<size_t>(FilterType::MotionBlur)];
                        p.mb_on = (mb_scale > 0.0001f && !kNoBlur) ? 1.0f : 0.0f;
                        p.mb_scale = mb_scale;
                        p.mb_max = 8.0f;
                        p.mb_soft = 0.005f;
                        p.mb_jitter = 0.05f;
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
                            const bool same_seq = mb_prev_valid_ && std::abs(hud.time_sec - mb_prev_t_sec_) < 0.1;
                            prev_shx = same_seq ? (mb_prev_shake_dx_ + mb_prev_cam_dx_) : (vfx_.shake_dx + vfx_.cam_dx);
                            prev_shy = same_seq ? (mb_prev_shake_dy_ + mb_prev_cam_dy_) : (vfx_.shake_dy + vfx_.cam_dy);
                        }
                        p.mb_cx = static_cast<float>(c.cam_x);
                        p.mb_cy = static_cast<float>(c.cam_y);
                        p.mb_crot = static_cast<float>(c.rot_rad * (180.0 / 3.14159265358979323846));
                        p.mb_csize = static_cast<float>(c.units_half_h);
                        p.mb_px = static_cast<float>(pmb_eff.world_x + prev_shx);
                        p.mb_py = static_cast<float>(pmb_eff.world_y + prev_shy);
                        p.mb_prot = static_cast<float>(pmb_eff.rot_deg + (pmb_eff.cam_inverted ? 180.0 : 0.0));
                        p.mb_psize = static_cast<float>(mb_psize);
                        p.mb_aspect = static_cast<float>(static_cast<double>(width_) / static_cast<double>(std::max(1, height_)));
                    } else if (chosen_pso == post_blur_blurry_pso_) {
                        p.blur = vfx_.filter_val[static_cast<size_t>(FilterType::Blur)];
                        p.blur_amt = 2.0f * p.blur;
                    } else if (chosen_pso == post_blur_gauss_pso_) {
                        p.blur_gauss = vfx_.filter_val[static_cast<size_t>(FilterType::BlurGaussian)];
                    } else if (chosen_pso == post_blur_focus_pso_) {
                        const float fz = vfx_.filter_val[static_cast<size_t>(FilterType::BlurFocus)];
                        int taps = static_cast<int>(std::nearbyint(fz * 5.0f));
                        if (taps < 1) taps = 1;
                        if (taps > 32) taps = 32;
                        p.focus_n = static_cast<float>(taps);
                        p.focus_tmax = 0.1f * static_cast<float>(taps - 1);
                    } else if (chosen_pso == post_vhs_pso_) {
                        p.vhs = (vfx_.vhs_vintage ? 1.0f : 0.212f) * vfx_.filter_val[static_cast<size_t>(FilterType::VHS)];
                        p.vh_on = vfx_.vhs_on ? (vfx_.vhs_vintage ? 2.0f : 1.0f) : 0.0f;
                    } else if (movie_half) {
                        if (pass == 0 && mode == 0 && vfx_.er_on) {
                            p.er_on = 1.0f;
                            p.er_deg = vfx_.er_deg;
                            p.er_px = vfx_.er_px;
                            p.er_py = vfx_.er_py;
                            p.er_plane = static_cast<float>(vfx_.er_plane);
                        }
                        if (vfx_.blur_movie > 0.5f && vfx_.blur_radius > 0.0f && !kNoBlur) {
                            const float W = 1.0f / std::max(fc.inv_w, 1e-6f);
                            const float H = 1.0f / std::max(fc.inv_h, 1e-6f);
                            const float ff = std::max(vfx_.blur_fast, 1.0f);
                            const float radius = kBlurRaw ? vfx_.blur_radius * 100.0f : vfx_.blur_radius;
                            const float factor = kBlurRaw ? vfx_.blur_factor * 100.0f : vfx_.blur_factor;
                            p.blur_tex_x = ff / W;
                            p.blur_tex_y = ff / H;
                            p.blur_step = kBlurStepEnv ? static_cast<float>(std::atof(kBlurStepEnv)) : (2.0f * radius / W);
                            p.blur_gain = 64.0f * factor * ff / H;
                        }
                        p.ws_flags = 8.0f * vfx_.blur_movie;
                    } else if (single_op != 0u) {
                        std::memcpy(&p.gen_kind, &single_op, sizeof(uint32_t));
                        if (single_op == 1u) p.contrast = vfx_.filter_val[static_cast<size_t>(FilterType::Contrast)];
                        else if (single_op == 2u) p.grayscale = kForceGray ? 1.0f : vfx_.filter_val[static_cast<size_t>(FilterType::Grayscale)];
                        else if (single_op == 3u) p.sepia = vfx_.filter_val[static_cast<size_t>(FilterType::Sepia)];
                        else if (single_op == 4u) p.aberration = vfx_.filter_val[static_cast<size_t>(FilterType::Aberration)];
                        else if (single_op == 5u) p.fisheye = vfx_.filter_val[static_cast<size_t>(FilterType::Fisheye)];
                        else if (single_op == 6u) p.invert = vfx_.filter_val[static_cast<size_t>(FilterType::Invert)];
                        else if (single_op == 7u) { p.cbright_on = vfx_.cbright_on ? 1.0f : 0.0f; p.cbright_val = vfx_.cbright_val; }
                        else if (single_op == 8u) { p.cbleach_on = vfx_.cbleach_on ? 1.0f : 0.0f; p.cbleach_val = vfx_.cbleach_val; }
                        else if (single_op == 9u) {
                            if (it.first == kScreenTileId) {
                                p.tile_x = vfx_.screen_tile_x;
                                p.tile_y = vfx_.screen_tile_y;
                            } else {
                                p.tile_x = 1.0f;
                                p.tile_y = 1.0f;
                                p.scroll_x = vfx_.scroll_x;
                                p.scroll_y = vfx_.scroll_y;
                            }
                        } else if (single_op == 13u) {
                            p.grain = vfx_.filter_val[static_cast<size_t>(FilterType::Grain)];
                        }
                    }
                } else {
                    VfxPostScalars one = static_cast<const VfxPostScalars&>(vfx_);
                    if (is_bloom) {
                        VfxPostScalars b = neutral_vfx();
                        b.bloom_intensity = vfx_.bloom_intensity;
                        b.bloom_threshold = vfx_.bloom_threshold;
                        for (int k = 0; k < 3; ++k) b.bloom_color[k] = vfx_.bloom_color[k];
                        one = b;
                    } else {
                        for (const auto& d : kSeqDefs) {
                            if (d.id == it.first) continue;
                            one.filter_val[d.id] = seq_neutral(d.id);
                            if (d.gate != nullptr) one.*(d.gate) = false;
                        }
                        one.arcade_on = false;
                        one.arcade_on_leg = false;
                        one.arcade_on_adv = false;
                        if (it.first != static_cast<size_t>(FilterType::WideScreenCircle) &&
                            it.first != static_cast<size_t>(FilterType::WideScreenHV) &&
                            it.first != static_cast<size_t>(FilterType::Vignette)) {
                            one.vig_on = false;
                            one.vigh_on = false;
                        }
                        for (size_t g = 0; g < VfxState::kGenFilterCap; ++g) {
                            if (it.first != static_cast<size_t>(FilterType::GenFirst) + g) {
                                one.gen[g].on = false;
                            }
                        }
                        if (it.first == kScreenTileId) {
                            VfxPostScalars st = neutral_vfx();
                            st.screen_tile_x = vfx_.screen_tile_x;
                            st.screen_tile_y = vfx_.screen_tile_y;
                            one = st;
                        } else if (it.first == kScreenScrollId) {
                            VfxPostScalars st = neutral_vfx();
                            st.scroll_x = vfx_.scroll_x;
                            st.scroll_y = vfx_.scroll_y;
                            one = st;
                        } else if (it.first == kArcadeLegId) {
                            one.arcade_on = true;
                            one.arcade_on_leg = true;
                        } else if (it.first == kBlurMovieId) {
                            VfxPostScalars m = neutral_vfx();
                            m.blur_movie = vfx_.blur_movie;
                            m.blur_radius = vfx_.blur_radius;
                            m.blur_factor = vfx_.blur_factor;
                            m.blur_fast = vfx_.blur_fast;
                            one = m;
                        } else if (it.first == kChroma2Id) {
                            VfxPostScalars ch = neutral_vfx();
                            ch.chroma_on = vfx_.chroma_on;
                            ch.chroma_a = vfx_.chroma_a;
                            ch.chroma_fade = vfx_.chroma_fade;
                            ch.chroma_zoom = vfx_.chroma_zoom;
                            ch.chroma_speed = vfx_.chroma_speed;
                            one = ch;
                        } else {
                            one.filter_val[it.first] = it.second;
                            if (it.first == static_cast<size_t>(FilterType::Arcade)) {
                                one.arcade_on = true;
                                one.arcade_on_adv = true;
                            }
                        }
                        if (it.first != kChroma2Id) one.chroma_on = false;
                        if (it.first != kBlurMovieId) one.blur_movie = 0.0f;
                        one.bloom_intensity = 0.0f;
                        if (it.first != static_cast<size_t>(FilterType::LightWater)) {
                            one.lw_on = false;
                            one.lw_inten = 0.0f;
                        }
                        if (it.first != static_cast<size_t>(FilterType::RadialBlur)) one.radial_blur = 0.0f;
                        if (it.first != static_cast<size_t>(FilterType::RadialBlur16)) one.radial16_blur = 0.0f;
                        if (g2_kind_of(it.first) == 0) { one.g2_on = false; one.g2_fade = 0.0f; }
                        if (edge_kind_of(it.first) == 0) { one.edge_on = false; one.edge_fade = 0.0f; }
                        if (it.first != kScreenTileId && it.first != kScreenScrollId) {
                            one.screen_tile_x = 1.0f;
                            one.screen_tile_y = 1.0f;
                            one.scroll_x = 0.0f;
                            one.scroll_y = 0.0f;
                        }
                        if (pass > 0 || mode != 0) one.er_on = false;
                        if (it.first != static_cast<size_t>(FilterType::WideScreenH))
                            one.filter_val[static_cast<size_t>(FilterType::WideScreenH)] = 0.0f;
                        if (it.first != static_cast<size_t>(FilterType::WideScreenV)) {
                            one.filter_val[static_cast<size_t>(FilterType::WideScreenV)] = 0.0f;
                            one.ws_v_on = false;
                        }
                        if (it.first != static_cast<size_t>(FilterType::WideScreenCircle))
                            one.vig_on = false;
                        if (it.first != kBlurMovieId && (pass > 0 || mode != 0)) one.blur_fast = 0.0f;
                    }
                    p = build_pc(0.0f, one);
                    p.src_mode = static_cast<float>(mode);
                    if (kBhDbgOn && it.first == static_cast<size_t>(FilterType::BlurHole))
                        std::fprintf(stderr, "[BH] state p%d on=%.2f ain=%.3f size=%.3f rad=%.3f spot=%.3f c=%.3f,%.3f\n",
                                     pass, static_cast<double>(p.bh_on), static_cast<double>(p.bh_alpha_in),
                                     static_cast<double>(p.bh_size), static_cast<double>(p.bh_radius),
                                     static_cast<double>(p.bh_spot), static_cast<double>(p.bh_cx),
                                     static_cast<double>(p.bh_cy));
                    run_bh_blur(p);
                    if (kSeqDbgOn)
                        std::fprintf(stderr, "[Seq] genpass p%d id=%zu gk=%.1f gt=%.3f gtex=%.0f gp0=%.4f\n",
                                     pass, it.first, static_cast<double>(p.gen_kind),
                                     static_cast<double>(p.gen_time), static_cast<double>(p.gen_tex),
                                     static_cast<double>(p.gp0));
                    if (it.first == kBlurMovieId && use_half) p.ws_flags -= 4.0f;
                    if (kSeqDbgOn)
                        std::fprintf(stderr, "[Seq] p%d id=%zu btex=%.4f bstep=%.4f bgain=%.2f bmovie=%.1f brad=%.2f fast=%.1f ws=%.0f src=%.1f\n",
                                     pass, it.first, static_cast<double>(p.blur_tex_x), static_cast<double>(p.blur_step),
                                     static_cast<double>(p.blur_gain), static_cast<double>(one.blur_movie),
                                     static_cast<double>(one.blur_radius), static_cast<double>(one.blur_fast),
                                     static_cast<double>(p.ws_flags), static_cast<double>(p.src_mode));
                    if (kSeqDbgOn && pass == 0)
                        std::fprintf(stderr,
                                     "[Seq] pass%d pc blur=%.3f blur_amt=%.3f gauss=%.3f focus_tmax=%.3f "
                                     "focus_n=%.3f invw=%.6f invh=%.6f copy=%.1f src=%.1f\n",
                                     pass, static_cast<double>(p.blur), static_cast<double>(p.blur_amt),
                                     static_cast<double>(p.blur_gauss), static_cast<double>(p.focus_tmax),
                                     static_cast<double>(p.focus_n), static_cast<double>(p.inv_w),
                                     static_cast<double>(p.inv_h), static_cast<double>(p.copy_mode),
                                     static_cast<double>(p.src_mode));
                    if (kSeqDbgOn && pass == 0)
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
                    if (kSeqDbgOn)
                        std::fprintf(stderr,
                                     "[Seq] q%d post=%.2f con=%.3f gray=%.3f sep=%.3f grain=%.3f bloom=%.2f "
                                     "thr=%.3f copy=%.1f ws=%.0f src=%.1f\n",
                                     pass, static_cast<double>(p.posterize), static_cast<double>(p.contrast),
                                     static_cast<double>(p.grayscale), static_cast<double>(p.sepia),
                                     static_cast<double>(p.grain), static_cast<double>(p.bloom_int),
                                     static_cast<double>(p.bloom_thresh), static_cast<double>(p.copy_mode),
                                     static_cast<double>(p.ws_flags), static_cast<double>(p.src_mode));
                }

                const bool is_last_pass = (ci + 1 == chain.size());
                const bool can_fuse_tail = is_last_pass && !tail_identity && tail_fusable && is_mini;
                const bool is_last_direct = is_last_pass && (tail_identity || can_fuse_tail);
                if (can_fuse_tail) {
                    tail_was_fused = true;
                    if (!movie_half) fill_tail_fields(p);
                }

                if (chosen_pso == post_mb_pso_ && pass > 0 && !is_last_direct && !can_fuse_tail &&
                    p.mb_cx == p.mb_px && p.mb_cy == p.mb_py && p.mb_crot == p.mb_prot &&
                    p.mb_csize == p.mb_psize && p.mb_crot == 0.0f) {
                    ++pass;
                    continue;
                }

                const int wi = dst_wi;
                ID3D12Resource* dst = (wi == 0) ? w1_rt_ : w2_rt_;
                D3D12_RESOURCE_STATES& dst_state = (wi == 0) ? st_w1 : st_w2;
                D3D12_CPU_DESCRIPTOR_HANDLE drtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
                drtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 6 + wi) * rtv_inc_;
                if (is_last_direct) drtv = rtv;

                if (is_bloom) {
                    gpu_mark(GS_BLOOM_BEGIN);
                    to_state(bloom_rt_, st_bloom, D3D12_RESOURCE_STATE_RENDER_TARGET);
                    D3D12_CPU_DESCRIPTOR_HANDLE brtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
                    brtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 2) * rtv_inc_;
                    cmd_->OMSetRenderTargets(1, &brtv, FALSE, nullptr);
                    D3D12_VIEWPORT bvp{0.0f, 0.0f, static_cast<float>(bloom_tw_),
                                       static_cast<float>(bloom_th_), 0.0f, 1.0f};
                    D3D12_RECT bsc{0, 0, static_cast<LONG>(bloom_tw_), static_cast<LONG>(bloom_th_)};
                    cmd_->RSSetViewports(1, &bvp);
                    cmd_->RSSetScissorRects(1, &bsc);
                    set_pso(post_bloom_bright_pso_ ? post_bloom_bright_pso_ : post_pso_half_);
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
                    cmd_->DrawInstanced(3, 1, 0, 0);
                    to_state(bloom_rt_, st_bloom, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                    run_bloom_chain();
                    gpu_mark(GS_BLOOM_END);
                }

                if (kSingleDbgOn)
                    std::fprintf(stderr, "[Seq] mini p%d id=%zu op=%u pso=%s\n", pass, it.first, single_op,
                                 (chosen_pso == post_single_pso_) ? "single"
                                     : ((chosen_pso == post_bloom_combine_pso_) ? "bloomcombine" : "post"));

                if (!movie_half) {
                    if (chosen_pso == post_mb_pso_) {
                        bind_post_cb(p);
                        to_state(mb_vel_rt_, st_mb_vel, D3D12_RESOURCE_STATE_RENDER_TARGET);
                        D3D12_CPU_DESCRIPTOR_HANDLE mvrtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
                        mvrtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 13) * rtv_inc_;
                        cmd_->OMSetRenderTargets(1, &mvrtv, FALSE, nullptr);
                        D3D12_VIEWPORT mvvp{0.0f, 0.0f, 242.0f, 137.0f, 0.0f, 1.0f};
                        D3D12_RECT mvsc{0, 0, 242, 137};
                        cmd_->RSSetViewports(1, &mvvp);
                        cmd_->RSSetScissorRects(1, &mvsc);
                        set_pso(post_mb_vel_pso_);
                        cmd_->DrawInstanced(3, 1, 0, 0);
                        to_state(mb_vel_rt_, st_mb_vel, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                        if (!is_last_direct) {
                            to_state(dst, dst_state, D3D12_RESOURCE_STATE_RENDER_TARGET);
                        }
                        cmd_->OMSetRenderTargets(1, &drtv, FALSE, nullptr);
                        cmd_->RSSetViewports(1, &vp);
                        cmd_->RSSetScissorRects(1, &scissor);
                        set_pso(post_mb_pso_);
                        cmd_->DrawInstanced(3, 1, 0, 0);
                    } else {
                        if (!is_last_direct) {
                            to_state(dst, dst_state, D3D12_RESOURCE_STATE_RENDER_TARGET);
                        }
                        cmd_->OMSetRenderTargets(1, &drtv, FALSE, nullptr);
                        cmd_->RSSetViewports(1, &vp);
                        cmd_->RSSetScissorRects(1, &scissor);
                        set_pso(chosen_pso);
                        bind_post_cb(p);
                        cmd_->DrawInstanced(3, 1, 0, 0);
                    }
                } else {
                    const UINT hw = static_cast<UINT>(std::max(1, width_ / 2));
                    const UINT hh = static_cast<UINT>(std::max(1, height_ / 2));
                    D3D12_VIEWPORT hvp{0.0f, 0.0f, static_cast<float>(hw), static_cast<float>(hh), 0.0f, 1.0f};
                    D3D12_RECT hsc{0, 0, static_cast<LONG>(hw), static_cast<LONG>(hh)};
                    // ① 降采样：源 = 链上上游（src_mode 不动），靶 = half2
                    to_state(half2_rt_, st_half2, D3D12_RESOURCE_STATE_RENDER_TARGET);
                    D3D12_CPU_DESCRIPTOR_HANDLE h2rtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
                    h2rtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 12) * rtv_inc_;
                    cmd_->OMSetRenderTargets(1, &h2rtv, FALSE, nullptr);
                    cmd_->RSSetViewports(1, &hvp);
                    cmd_->RSSetScissorRects(1, &hsc);
                    set_pso(post_single_pso_);
                    uint32_t ds_op = 16u;
                    PostConstants pds = p;
                    std::memcpy(&pds.gen_kind, &ds_op, sizeof(uint32_t));
                    bind_post_cb(pds);
                    cmd_->DrawInstanced(3, 1, 0, 0);
                    to_state(half2_rt_, st_half2, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                    // ② movie：源 = half2（src_mode=3），靶 = half_rt_
                    to_state(half_rt_, st_half, D3D12_RESOURCE_STATE_RENDER_TARGET);
                    D3D12_CPU_DESCRIPTOR_HANDLE hrtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
                    hrtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 1) * rtv_inc_;
                    cmd_->OMSetRenderTargets(1, &hrtv, FALSE, nullptr);
                    cmd_->RSSetViewports(1, &hvp);
                    cmd_->RSSetScissorRects(1, &hsc);
                    set_pso(post_movie_pso_ ? post_movie_pso_ : post_pso_);
                    PostConstants pm = p;
                    pm.src_mode = 3.0f;
                    bind_post_cb(pm);
                    cmd_->DrawInstanced(3, 1, 0, 0);
                    to_state(half_rt_, st_half, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                    // ③ 放大：目标 = 这一趟原本的靶（可能是 backbuffer），源 = half_rt_（t1 = gBlur）
                    if (!is_last_direct) {
                        to_state(dst, dst_state, D3D12_RESOURCE_STATE_RENDER_TARGET);
                    }
                    cmd_->OMSetRenderTargets(1, &drtv, FALSE, nullptr);
                    cmd_->RSSetViewports(1, &vp);
                    cmd_->RSSetScissorRects(1, &scissor);
                    set_pso(post_single_pso_);
                    uint32_t up_op = 15u;
                    PostConstants pu = p;
                    std::memcpy(&pu.gen_kind, &up_op, sizeof(uint32_t));
                    if (can_fuse_tail) fill_tail_fields(pu);
                    bind_post_cb(pu);
                    cmd_->DrawInstanced(3, 1, 0, 0);
                }
                if (!is_last_direct) {
                    to_state(dst, dst_state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
                    mode = wi + 1;
                    dst_wi ^= 1;
                }
                ++pass;
                if (kSeqDumpEnv && std::atoi(kSeqDumpEnv) == pass) break;
            }
            if (!tail_identity && !tail_was_fused) {
            // 末段：把链结果贴到 backbuffer（不带任何滤镜）
            VfxPostScalars none = neutral_vfx();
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
            pf.flash_pack = hom_flash_pack;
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
                VfxPostScalars hz = neutral_vfx();
                hz.vig_on = true;
                hz.vig_kind = 1.0f;
                hz.vig_size = vfx_.vigh_size;
                hz.vig_smooth = vfx_.vigh_smooth;
                PostConstants ph = build_pc(0.0f, hz);
                ph.src_mode = static_cast<float>(wi2 + 1);
                ph.flash_pack = hom_flash_pack;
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
            const bool can_fast_tail = post_fast_tail_pso_ && !none.er_on && !EngineConfig::get().raw("HYPERORBIT_SHOWBLOOM");
            set_pso(can_fast_tail ? post_fast_tail_pso_ : post_pso_);
            set_root(post_root_sig_);
            bind_post_cb(pf);
            cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
            cmd_->DrawInstanced(3, 1, 0, 0);
            }
            } // !tail_identity && !tail_was_fused
            // 6.511：局部状态写回，供下一帧/旧路径读
            w1_in_srv_ = (st_w1 == D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            w2_in_srv_ = (st_w2 == D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            bloom_in_srv_ = (st_bloom == D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            half_in_srv_ = (st_half == D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            half2_in_srv_ = (st_half2 == D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            mb_vel_in_srv_ = (st_mb_vel == D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
            seq_ran = true;
            if (EngineConfig::get().raw("HYPERORBIT_SEQDBG"))
                std::fprintf(stderr, "[Seq] t=%.3f passes=%d mode=%d gray=%.1f ab=%.2f"
                                     " wsH=%.2f/%.3f/%.3f vigh=%d/%.3f/%.3f circ=%d/%.3f/%.3f\n",
                             hud.time_sec, pass, mode,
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
    // 6.532：BlurHole 的模糊趟（btsh_1 垂直 / btsh_3 水平，两轮、第二轮 amount×2）。
    //   原版是三次独立 Blit，单趟 PS 里取不到"第二趟的结果"，故落到全分辨率乒乓靶上，
    //   主趟再按 btsh_2 的 o = lerp(t1, t0, m) 取 t1（模糊后的整幅）。
    //   组件 IL 真值（il_all.txt:3258/3264/3278/3284）：pass2 → pass0，再 `_Amount×2` → pass2 → pass0。
    //   只在 bh 的 hole 变体（bh_alpha_in < −0.5 = cp_hole 的 −1 哨兵，见 filters\BlurHole.cpp:39）启用。
    run_bh_blur(pc);
    cmd_->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    cmd_->RSSetViewports(1, &vp);
    cmd_->RSSetScissorRects(1, &scissor);
    set_pso(post_pso_);
    set_root(post_root_sig_);
    cmd_->SetDescriptorHeaps(1, heaps);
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

    gpu_mark(GS_POST_END);   // 6.677：后处理（含末段上屏）全部录完
}

// record_hud_present —— 旧 render.inl 6043-6316
