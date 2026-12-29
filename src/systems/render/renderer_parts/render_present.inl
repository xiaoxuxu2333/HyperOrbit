// render_present.inl — 交换链呈现与帧统计。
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
    auto& hud_font_h = c.hud_font_h;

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
        UINT cb[6] = { len, slot_base, 0u, 0u, 0u, 0u };
        std::memcpy(&cb[2], &tex_inv, sizeof(float));
        std::memcpy(&cb[3], &tex_ratio, sizeof(float));
        std::memcpy(&cb[4], &c.base_dim_x, sizeof(float));
        std::memcpy(&cb[5], &c.base_dim_y, sizeof(float));
        cmd_->SetGraphicsRoot32BitConstants(5, 6, cb, 0);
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
        cmd_->SetGraphicsRootDescriptorTable(8, hud_font_h);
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
        // 6.701：pad 抬到 3 = 本 run 用的是**自定义**砖面贴图（t1 已换成它）。原版
        //   scrFloor.cs:1613 对非 Standard 风格也优先 customTexture，shader 靠这个标记决定采样 t1。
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
        cmd_->SetGraphicsRootDescriptorTable(8, hud_font_h);
        bind_color_lut(false);
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        cmd_->DrawInstanced(4, static_cast<UINT>(popup_instances_.size()), 0, 0);
    }

    auto post_slot = [&](size_t i) -> size_t {
        return (tile_extra > 0 && i >= tile_base) ? (i + tile_extra) : i;
    };
    if (inst_total > post_slot(fg_flash_end) && !EngineConfig::get().raw("HYPERORBIT_NOHUDTAIL")) {
        // inst_total 已经是"含砖块段"的逻辑末尾，不能再走 inst_slot_b 换算
        const size_t hud_b = post_slot(fg_flash_end);
        // 6.676 谱名 / S4-8 结算文案：整行是一张 GDI 真字体贴图（CJK 可画），其阴影+字两个实例
        // 单独一次 draw、把 t7 换成自己的 SRV；其余 HUD 仍走 Lucida 图集。最多两段（谱名在头、结算标题在尾）。
        auto draw_gdi_text = [&](size_t first, size_t count, UINT slot) {
            set_pso(pso_);
            set_root(root_sig_);
            cmd_->SetGraphicsRoot32BitConstants(0, sizeof(FrameConstants) / 4, &fc, 0);
            cmd_->SetGraphicsRootShaderResourceView(1, inst_upload_->GetGPUVirtualAddress() + offset_bytes +
                                                           first * sizeof(InstanceData));
            cmd_->SetGraphicsRootShaderResourceView(3, ident_slots_->GetGPUVirtualAddress());
            cmd_->SetGraphicsRootDescriptorTable(2, tile_tex_h);
            cmd_->SetGraphicsRootDescriptorTable(6, tilenone_h);
            cmd_->SetGraphicsRootDescriptorTable(7, gem_h);
            D3D12_GPU_DESCRIPTOR_HANDLE tex_h = srv_heap_->GetGPUDescriptorHandleForHeapStart();
            tex_h.ptr += static_cast<SIZE_T>(slot) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(8, tex_h);
            bind_color_lut(false, 0);
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            cmd_->DrawInstanced(4, static_cast<UINT>(count), 0, 0);
            if (prof) ++g_prof.c_inst_draw;
        };
        const size_t tb = post_slot(c.hud_title_begin);
        const size_t te = tb + c.hud_title_count;
        const bool title_ok = c.hud_title_count >= 2 && c.hud_title_srv_slot > 0 && tb >= hud_b && te <= inst_total;
        const size_t wb = post_slot(c.hud_win_begin);
        const size_t we = wb + c.hud_win_count;
        const size_t after_title = title_ok ? te : hud_b;
        const bool win_ok = c.hud_win_count >= 2 && c.hud_win_srv_slot > 0 && wb >= after_title && we <= inst_total;
        size_t cur = hud_b;
        if (title_ok) {
            draw_slot_range(cur, tb);
            draw_gdi_text(tb, c.hud_title_count, c.hud_title_srv_slot);
            cur = te;
        }
        if (win_ok) {
            draw_slot_range(cur, wb);
            draw_gdi_text(wb, c.hud_win_count, c.hud_win_srv_slot);
            cur = we;
        }
        draw_slot_range(cur, inst_total);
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
        d_loc.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;   // 6.533：A 靶已升 half
        d_loc.PlacedFootprint.Footprint.Width = bloom_tw_;
        d_loc.PlacedFootprint.Footprint.Height = bloom_th_;
        d_loc.PlacedFootprint.Footprint.Depth = 1;
        d_loc.PlacedFootprint.Footprint.RowPitch = bloom_rb_pitch_;
        cmd_->CopyTextureRegion(&d_loc, 0, 0, 0, &s_loc, nullptr);
        bb.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
        bb.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmd_->ResourceBarrier(1, &bb);
    }

    gpu_mark(GS_HUD_END);        // 6.677：HUD / 抓帧拷贝之后、Close 之前
    ts_resolve(cur_frame_idx_);  // 把本帧 7 个时间点解析进 READBACK 片（下一圈回读）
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
            CreateDirectoryA("temp", nullptr);   // 产物统一落 temp\（台账 6.673）；已存在时返回 0，无害
            if (FILE* bf = std::fopen("temp\\bloom_rt.ppm", "wb")) {
                std::fprintf(bf, "P6\n%u %u\n255\n", bloom_rb_w_, bloom_rb_h_);
                std::vector<uint8_t> row(static_cast<size_t>(bloom_rb_w_) * 3);
                // 6.533：A 靶是 R16G16B16A16_FLOAT ⇒ 每像素 4 个 half，转 8bit 需先解 half
                auto h2f = [](uint16_t h) -> float {
                    const uint32_t sgn = static_cast<uint32_t>(h >> 15) & 1u;
                    uint32_t exp = static_cast<uint32_t>(h >> 10) & 0x1Fu;
                    uint32_t man = static_cast<uint32_t>(h) & 0x3FFu;
                    float v;
                    if (exp == 0) v = (man == 0) ? 0.0f : (static_cast<float>(man) * (1.0f / 16777216.0f));
                    else if (exp == 31) v = (man == 0) ? 3.4e38f : 0.0f;
                    else v = (1.0f + static_cast<float>(man) / 1024.0f) * std::ldexp(1.0f, static_cast<int>(exp) - 15);
                    return sgn ? -v : v;
                };
                auto to8 = [](float v) -> uint8_t {
                    if (!(v > 0.0f)) return 0;   // NaN / 负值 ⇒ 0
                    if (v >= 1.0f) return 255;
                    return static_cast<uint8_t>(v * 255.0f + 0.5f);
                };
                for (UINT y = 0; y < bloom_rb_h_; ++y) {
                    const uint8_t* s = bmapped + static_cast<size_t>(y) * bloom_rb_pitch_;
                    for (UINT x = 0; x < bloom_rb_w_; ++x) {
                        const uint16_t* px = reinterpret_cast<const uint16_t*>(s + static_cast<size_t>(x) * 8u);
                        row[x * 3 + 0] = to8(h2f(px[0]));
                        row[x * 3 + 1] = to8(h2f(px[1]));
                        row[x * 3 + 2] = to8(h2f(px[2]));
                    }
                    std::fwrite(row.data(), 1, row.size(), bf);
                }
                std::fclose(bf);
                std::fprintf(stderr, "[DumpBloom] %ux%u int=%.3f tint=%.3f/%.3f/%.3f thr=%.4f\n",
                             bloom_rb_w_, bloom_rb_h_, vfx_.bloom_intensity, vfx_.bloom_color[0], vfx_.bloom_color[1],
                             vfx_.bloom_color[2], vfx_.bloom_threshold);
            }
            D3D12_RANGE bwr{0, 0};
            bloom_readback_->Unmap(0, &bwr);
        }
    }

    UINT sync_interval = vsync ? 1 : 0;
    UINT present_flags = (!vsync && allow_tearing_ && !fullscreen_dxgi_) ? DXGI_PRESENT_ALLOW_TEARING : 0;
    HRESULT phr = swapchain_->Present(sync_interval, present_flags);
    if (phr == DXGI_ERROR_INVALID_CALL && (present_flags & DXGI_PRESENT_ALLOW_TEARING)) {
        BOOL dxgi_fs = FALSE;
        if (SUCCEEDED(swapchain_->GetFullscreenState(&dxgi_fs, nullptr)) && dxgi_fs) {
            fullscreen_dxgi_ = true;
            fullscreen_ = true;
            swapchain_->Present(sync_interval, 0);
        }
    }

    const uint64_t fv = next_fence_++;
    queue_->Signal(fence_, fv);
    fence_values_[frame_idx] = fv;
    if (tc_async_used_slots_ > 0) {
        std::lock_guard<std::mutex> lk(tc_async_mu_);
        for (size_t s = 0; s < TC_ASYNC_SLOTS; ++s) {
            if (tc_async_slot_state_[s] == 3) {
                tc_async_slot_fence_[s] = fv;
                tc_async_slot_state_[s] = 2;
            }
        }
        tc_async_used_slots_ = 0;
    }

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
        if (g_prof.frames >= 120) { sample_device_mem(g_prof); g_prof.report(); }
    }
}

void D3D12Renderer::render(const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud, const CameraState* prev_cam) {
    if (!swapchain_ || !cmd_) return;

    prev_cam_ = prev_cam;
    // SetFrameRate 事件值变了（起/停/换档）⇒ 两种快照全部作废，下一帧强制整帧重画。
    //   必须放在 build_frame 之前：build_frame 的 freeze_hold（跳过清屏）要读同一套有效性。
    if (hud.fps_event_active != last_event_active_ ||
        hud.fps_event_gen != last_event_gen_ ||
        hud.fps_event_cap != last_event_cap_) {
        last_event_active_ = hud.fps_event_active;
        last_event_gen_ = hud.fps_event_gen;
        last_event_cap_ = hud.fps_event_cap;
        scene_rt_valid_ = false;
        frozen_valid_ = false;
    }
    FrameCtx c{};
    build_frame(c, chart, cam, user_zoom, ap, vsync, hud);
    if (c.N > 0 && !cam.cam_disabled) {
        build_tiles(c, chart, cam, user_zoom, ap, vsync, hud);
        build_decos(c, chart, cam, user_zoom, ap, vsync, hud);
    }
    build_hud_insts(c, chart, cam, user_zoom, ap, vsync, hud);
    build_upload(c, chart, cam, user_zoom, ap, vsync, hud);
    // SetFrameRate 事件值变了（起/停/换档）⇒ 两种快照全部作废，下一帧强制整帧重画。
    const bool freeze_scene = hud.skip_scene_render && frozen_valid_;
    if (EngineConfig::get().raw("HYPERORBIT_FPSDBG")) {
        std::fprintf(stderr, "[Freeze] t=%.3f skip=%d need_post=%d scene_ok=%d frozen_ok=%d freeze=%d cap=%d\n",
                     static_cast<double>(hud.time_sec), hud.skip_scene_render ? 1 : 0, c.need_post ? 1 : 0,
                     scene_rt_valid_ ? 1 : 0, frozen_valid_ ? 1 : 0, freeze_scene ? 1 : 0,
                     capture_dst_ ? 1 : 0);
    }
    if (freeze_scene) {
        c.heaps[0] = srv_heap_;
        cmd_->SetDescriptorHeaps(1, c.heaps);
        {
            // 冻结帧把上一渲染帧（含后处理）的快照逐字节拷回后备缓冲。
            // build_frame 已在本帧跳过清屏，这里覆盖一次，保证画面 == 上一次真渲染。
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
        record_post(c, chart, cam, user_zoom, ap, vsync, hud);
        // 有限帧事件的帧：在叠 HUD 前把整屏成片（含后处理）原样存进 frozen_rt_，
        // 供后续冻结帧拷回（CopyResource：同格式同尺寸，逐字节一致）。
        if (hud.fps_event_active && frozen_rt_) {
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
        record_hud_present(c, chart, cam, user_zoom, ap, vsync, hud);
        scene_rt_valid_ = c.need_post;   // 直画后备缓冲的帧，scene_rt_ 里是旧内容，不可当冻结源
        mb_prev_x_ = c.cam_x;
        mb_prev_y_ = c.cam_y;
        mb_prev_rot_ = c.rot_rad * (180.0 / 3.14159265358979323846);
        mb_prev_size_ = c.units_half_h;
        mb_prev_t_sec_ = static_cast<double>(hud.time_sec);
        mb_prev_shake_dx_ = vfx_.shake_dx;
        mb_prev_shake_dy_ = vfx_.shake_dy;
        mb_prev_cam_dx_ = static_cast<double>(vfx_.cam_dx);
        mb_prev_cam_dy_ = static_cast<double>(vfx_.cam_dy);
        mb_prev_fps_gen_ = hud.fps_event_gen;
        mb_prev_valid_ = true;
    }
    tex_up_frame_end_[c.frame_idx] = tex_up_head_;
}
