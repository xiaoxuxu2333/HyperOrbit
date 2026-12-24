// renderer_parts/tiles.inl — 概览贴图(overview)、block_avgs（来源 renderer.cpp 原 2614-2969 行）
void D3D12Renderer::release_overview() {    bool any = false;
    for (UINT i = 0; i < OVERVIEW_LEVELS; ++i) if (overview_tex_[i]) any = true;
    if (any) {
        wait_for_gpu();
        for (UINT i = 0; i < OVERVIEW_LEVELS; ++i) {
            if (overview_tex_[i]) { overview_tex_[i]->Release(); overview_tex_[i] = nullptr; }
        }
    }
    overview_ready_ = false;
    overview_tried_ = false;
    overview_chart_ = nullptr;
}

// 把整张谱面的砖一次性烘焙成世界空间贴图：极端缩出时一条 draw 就能显示全谱，
// 不再受 16000 砖窗口和 65536 实例上限的约束。
void D3D12Renderer::ensure_overview(const Chart& chart) {
    overview_tried_ = true;
    overview_chart_ = &chart;
    if (!device_ || chart.tiles.empty() || chart.tile_blocks.empty()) return;

    double mnx = chart.bbox_minx, mny = chart.bbox_miny;
    double mxx = chart.bbox_maxx, mxy = chart.bbox_maxy;
    if (!(mxx > mnx) || !(mxy > mny)) return;

    const double cx = (mnx + mxx) * 0.5;
    const double cy = (mny + mxy) * 0.5;
    const double ext_x = (mxx - mnx) * 1.02;
    const double ext_y = (mxy - mny) * 1.02;
    if (!(ext_x > 0.0) || !(ext_y > 0.0)) return;

    // 按谱面真实宽高比分配纹理：正方形 4096² 对"宽 16721 × 高 1472"这种细长条谱面
    // 等于纵向只有几百个 texel，缩远看就是一块灰板。这里保持像素近似正方，
    // 用像素总量上限控制显存。
    const double area = ext_x * ext_y;
    double s = std::sqrt(static_cast<double>(OVERVIEW_MAX_PIXELS) / area);
    UINT resx = static_cast<UINT>(std::clamp<double>(ext_x * s, 64.0, static_cast<double>(OVERVIEW_MAX_DIM)));
    UINT resy = static_cast<UINT>(std::clamp<double>(ext_y * s, 64.0, static_cast<double>(OVERVIEW_MAX_DIM)));
    if (resx < 1) resx = 1;
    if (resy < 1) resy = 1;
    const UINT RESX = resx, RESY = resy;
    const double invx = static_cast<double>(RESX) / ext_x;
    const double invy = static_cast<double>(RESY) / ext_y;

    const size_t texels = static_cast<size_t>(RESX) * RESY;
    // acc: r,g,b 累加和 + 命中计数（16 位够用，饱和处理）。不能直接饱和到 255，
    // 否则密集谱面整片糊成纯白，看不出砖块颜色与疏密。
    std::vector<uint16_t> acc(texels * 4, 0);

    const size_t N = chart.tiles.size();
    const size_t sample_budget = texels * 3;
    size_t stride = (N > sample_budget) ? (N / sample_budget) : 1;
    if (stride < 1) stride = 1;

    const auto add16 = [](uint16_t v, uint32_t a) -> uint16_t {
        const uint32_t s = static_cast<uint32_t>(v) + a;
        return static_cast<uint16_t>(s > 65535u ? 65535u : s);
    };

    for (size_t i = 0; i < N; i += stride) {
        const Tile& t = chart.tiles[i];
        if (t.is_midspin) continue;
        if (t.scale <= 0.001f || t.opacity <= 0.02f) continue;
        float c[4];
        unpack_rgba(t.track_color, c);
        const double fx = (t.x - cx) * invx + RESX * 0.5;
        const double fy = (cy - t.y) * invy + RESY * 0.5;
        if (!(fx >= 0.0 && fy >= 0.0 && fx < static_cast<double>(RESX) && fy < static_cast<double>(RESY))) continue;
        uint16_t* d = &acc[(static_cast<size_t>(fy) * RESX + static_cast<size_t>(fx)) * 4];
        d[0] = add16(d[0], static_cast<uint32_t>(c[0] * 255.0f));
        d[1] = add16(d[1], static_cast<uint32_t>(c[1] * 255.0f));
        d[2] = add16(d[2], static_cast<uint32_t>(c[2] * 255.0f));
        d[3] = add16(d[3], 1u);
    }

    std::vector<uint32_t> px(texels, 0u);
    const double inv_stride = 1.0 / static_cast<double>(stride);
    const double dense_ref = 2.5;   // 每 texel 平均约 2.5 块砖即视为不透明（原来是 5，
                                    //   1 砖/texel 的稀疏段只剩 0.2 alpha，拉远后看不见）
    for (size_t p = 0; p < texels; ++p) {
        const uint16_t* d = &acc[p * 4];
        if (d[3] == 0) continue;
        const double invn = 1.0 / static_cast<double>(d[3]);
        const uint32_t r = static_cast<uint32_t>(std::min(255.0, d[0] * invn));
        const uint32_t g = static_cast<uint32_t>(std::min(255.0, d[1] * invn));
        const uint32_t b = static_cast<uint32_t>(std::min(255.0, d[2] * invn));
        const double dens = static_cast<double>(d[3]) * inv_stride;
        const uint32_t a = static_cast<uint32_t>(255.0 * std::min(1.0, dens / dense_ref));
        px[p] = r | (g << 8) | (b << 16) | (a << 24);
    }
    std::vector<uint16_t>().swap(acc);

    // 概览金字塔：0 档保留原始烘焙（最细），1/2 档逐级 2× 降采样（alpha 加权 2×2 盒式平均）。
    // 渲染时按“一个 texel 落在几个屏幕像素上”选档：离得越远选越粗，既不摩尔纹也不会糊成一团。
    UINT lvl_w[OVERVIEW_LEVELS] = {RESX, 0, 0};
    UINT lvl_h[OVERVIEW_LEVELS] = {RESY, 0, 0};
    std::vector<uint32_t> lvl_px[OVERVIEW_LEVELS];
    for (UINT l = 1; l < OVERVIEW_LEVELS; ++l) {
        const UINT pw = lvl_w[l - 1], ph = lvl_h[l - 1];
        const UINT w = pw > 1u ? pw / 2u : 1u, h = ph > 1u ? ph / 2u : 1u;
        const std::vector<uint32_t>& src = (l == 1u) ? px : lvl_px[l - 1];
        lvl_px[l].assign(static_cast<size_t>(w) * h, 0u);
        for (UINT y = 0; y < h; ++y) {
            for (UINT x = 0; x < w; ++x) {
                double sr = 0.0, sg = 0.0, sb = 0.0, sa = 0.0, amax = 0.0;
                for (UINT dy = 0; dy < 2u; ++dy) {
                    const UINT sy = std::min(ph - 1u, y * 2u + dy);
                    for (UINT dx = 0; dx < 2u; ++dx) {
                        const UINT sx = std::min(pw - 1u, x * 2u + dx);
                        const uint32_t v = src[static_cast<size_t>(sy) * pw + sx];
                        const double a = static_cast<double>((v >> 24) & 0xFFu) / 255.0;
                        sr += static_cast<double>(v & 0xFFu) * a;
                        sg += static_cast<double>((v >> 8) & 0xFFu) * a;
                        sb += static_cast<double>((v >> 16) & 0xFFu) * a;
                        sa += a;
                        if (a > amax) amax = a;
                    }
                }
                uint32_t o = 0u;
                if (sa > 1e-6) {
                    const uint32_t r = static_cast<uint32_t>(std::min(255.0, sr / sa));
                    const uint32_t g = static_cast<uint32_t>(std::min(255.0, sg / sa));
                    const uint32_t b = static_cast<uint32_t>(std::min(255.0, sb / sa));
                    // 2026-12-14：alpha 取 2×2 的 max 而不是平均。稀疏谱面一条砖线在烘焙里
                    // 只有 ~0.2 的 alpha，按面积平均每降一级再砍一半（0.2 → 0.1 → 0.05），
                    // 整谱一屏时那条线就彻底看不见了（EX4096 这种密集谱反而糊成一块灰板）。
                    // 取 max 相当于 alpha 膨胀，线在任意档位都保持可见，密集区不变。
                    const uint32_t a = static_cast<uint32_t>(std::min(255.0, amax * 255.0));
                    o = r | (g << 8) | (b << 16) | (a << 24);
                }
                lvl_px[l][static_cast<size_t>(y) * w + x] = o;
            }
        }
        lvl_w[l] = w;
        lvl_h[l] = h;
    }

    if (EngineConfig::get().raw("HYPERORBIT_DUMPOV")) {
        if (FILE* f = std::fopen("D:\\snap_ov\\bake.ppm", "wb")) {
            std::fprintf(f, "P6\n%u %u\n255\n", RESX, RESY);
            std::vector<uint8_t> rgb(static_cast<size_t>(RESX) * RESY * 3);
            for (size_t p = 0; p < static_cast<size_t>(RESX) * RESY; ++p) {
                const uint32_t v = px[p];
                // 预乘到黑底，便于观察密度
                const float a = ((v >> 24) & 0xFFu) / 255.0f;
                rgb[p * 3 + 0] = static_cast<uint8_t>(std::min(255.0f, ((v & 0xFFu) / 255.0f) * a * 255.0f));
                rgb[p * 3 + 1] = static_cast<uint8_t>(std::min(255.0f, (((v >> 8) & 0xFFu) / 255.0f) * a * 255.0f));
                rgb[p * 3 + 2] = static_cast<uint8_t>(std::min(255.0f, (((v >> 16) & 0xFFu) / 255.0f) * a * 255.0f));
            }
            std::fwrite(rgb.data(), 1, rgb.size(), f);
            std::fclose(f);
            std::fprintf(stderr, "[Overview] 已导出烘焙贴图 D:\\snap_ov\\bake.ppm\n");
        }
    }

    wait_for_gpu();
    const UINT fi = 0;
    allocators_[fi]->Reset();
    cmd_->Reset(allocators_[fi], pso_);

    std::vector<ID3D12Resource*> ups;
    for (UINT l = 0; l < OVERVIEW_LEVELS; ++l) {
        const UINT w = lvl_w[l], h = lvl_h[l];
        if (w == 0u || h == 0u) continue;
        const std::vector<uint32_t>& spx = (l == 0u) ? px : lvl_px[l];

        D3D12_RESOURCE_DESC td{};
        td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        td.Width = w;
        td.Height = h;
        td.DepthOrArraySize = 1;
        td.MipLevels = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;

        D3D12_HEAP_PROPERTIES def_hp{};
        def_hp.Type = D3D12_HEAP_TYPE_DEFAULT;
        if (overview_tex_[l]) { overview_tex_[l]->Release(); overview_tex_[l] = nullptr; }
        if (FAILED(device_->CreateCommittedResource(&def_hp, D3D12_HEAP_FLAG_NONE, &td,
                D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource),
                reinterpret_cast<void**>(&overview_tex_[l])))) {
            overview_tex_[l] = nullptr;
            continue;
        }

        const UINT src_pitch = w * 4u;
        const UINT row_pitch = (src_pitch + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u) & ~(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u);
        const UINT64 upload_size = static_cast<UINT64>(row_pitch) * h;

        D3D12_RESOURCE_DESC bd{};
        bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        bd.Width = upload_size;
        bd.Height = 1;
        bd.DepthOrArraySize = 1;
        bd.MipLevels = 1;
        bd.Format = DXGI_FORMAT_UNKNOWN;
        bd.SampleDesc.Count = 1;
        bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

        D3D12_HEAP_PROPERTIES up_hp{};
        up_hp.Type = D3D12_HEAP_TYPE_UPLOAD;
        ID3D12Resource* up_buf = nullptr;
        if (FAILED(device_->CreateCommittedResource(&up_hp, D3D12_HEAP_FLAG_NONE, &bd,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource),
                reinterpret_cast<void**>(&up_buf)))) {
            continue;
        }
        void* mapped = nullptr;
        if (FAILED(up_buf->Map(0, nullptr, &mapped))) { up_buf->Release(); continue; }
        for (UINT y = 0; y < h; ++y) {
            std::memcpy(static_cast<uint8_t*>(mapped) + static_cast<size_t>(y) * row_pitch,
                        reinterpret_cast<const uint8_t*>(spx.data()) + static_cast<size_t>(y) * src_pitch, src_pitch);
        }
        up_buf->Unmap(0, nullptr);

        D3D12_TEXTURE_COPY_LOCATION dst{};
        dst.pResource = overview_tex_[l];
        dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst.SubresourceIndex = 0;
        D3D12_TEXTURE_COPY_LOCATION src{};
        src.pResource = up_buf;
        src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src.PlacedFootprint.Offset = 0;
        src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        src.PlacedFootprint.Footprint.Width = w;
        src.PlacedFootprint.Footprint.Height = h;
        src.PlacedFootprint.Footprint.Depth = 1;
        src.PlacedFootprint.Footprint.RowPitch = row_pitch;
        cmd_->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);

        D3D12_RESOURCE_BARRIER tb{};
        tb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        tb.Transition.pResource = overview_tex_[l];
        tb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        tb.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
        tb.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmd_->ResourceBarrier(1, &tb);

        D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        sd.Texture2D.MipLevels = 1;
        D3D12_CPU_DESCRIPTOR_HANDLE hd = srv_heap_->GetCPUDescriptorHandleForHeapStart();
        hd.ptr += static_cast<SIZE_T>(OVERVIEW_SRV_SLOT + l) * srv_inc_;
        device_->CreateShaderResourceView(overview_tex_[l], &sd, hd);

        ups.push_back(up_buf);   // 命令列还没执行，上传缓冲要等 GPU 跑完才能放
    }
    cmd_->Close();
    ID3D12CommandList* lists[] = { cmd_ };
    queue_->ExecuteCommandLists(1, lists);
    wait_for_gpu();
    for (ID3D12Resource* u : ups) if (u) u->Release();
    std::vector<uint32_t>().swap(px);

    ov_cx_ = cx;
    ov_cy_ = cy;
    ov_half_w_ = ext_x * 0.5;
    ov_half_h_ = ext_y * 0.5;
    ov_resx_ = RESX;
    ov_resy_ = RESY;
    ov_l0_world_per_texel_ = ext_x / static_cast<double>(RESX);
    overview_ready_ = true;
    std::fprintf(stderr, "[Overview] 烘焙 %.0f x %.0f 世界单位 -> %ux%u + %ux%u + %ux%u (stride %zu)\n",
                 ext_x, ext_y, lvl_w[0], lvl_h[0], lvl_w[1], lvl_h[1],
                 OVERVIEW_LEVELS > 2 ? lvl_w[2] : 0u, OVERVIEW_LEVELS > 2 ? lvl_h[2] : 0u, stride);
}

// 远景 LOD：把"块"（2^8 砖）与"超块"（2^12 砖）的砖数/均色预先算好，供拉远时合并绘制。
// 只在需要时算一次（EX4096 是 6700 万砖，单趟约 0.3~0.6s，日志里报出来）。
void D3D12Renderer::ensure_block_avgs(const Chart& chart) {
    if (blk_avg_chart_ == &chart && blk_avg_n_ == chart.tiles.size()) return;
    const size_t N = chart.tiles.size();
    const size_t nb = (N + (size_t(1) << Chart::TILE_BLOCK_SHIFT) - 1) >> Chart::TILE_BLOCK_SHIFT;
    const size_t nb2 = (nb + (size_t(1) << Chart::TILE_BLOCK2_SHIFT) - 1) >> Chart::TILE_BLOCK2_SHIFT;
    std::vector<uint64_t> sr(nb, 0), sg(nb, 0), sb(nb, 0);
    blk_cnt_.assign(nb, 0);
    const double t0 = prof_now_ms();
    for (size_t i = 0; i < N; ++i) {
        const Tile& t = chart.tiles[i];
        if (t.is_midspin) continue;
        if (t.scale <= 0.001f || t.opacity <= 0.02f) continue;
        const size_t b = i >> Chart::TILE_BLOCK_SHIFT;
        const uint32_t c = t.track_color;   // 0xAABBGGRR（R 在低字节，与 unpack_rgba 同序）
        sr[b] += c & 255u;
        sg[b] += (c >> 8) & 255u;
        sb[b] += (c >> 16) & 255u;
        ++blk_cnt_[b];
    }
    blk_avg_.assign(nb, 0u);
    for (size_t b = 0; b < nb; ++b) {
        const uint32_t n = blk_cnt_[b];
        if (!n) continue;
        blk_avg_[b] = ((sr[b] / n) << 16) | (((sg[b] / n) & 255u) << 8) | ((sb[b] / n) & 255u);
    }
    // 中块：16 个块（= 4096 砖）合一个 quad —— 块数超预算时不再一步跳到超块（4096 块 = 104.9 万砖，
    // 大谱全谱只有几十个，退到那一级等于把整谱压成几个色块）。这里同样只累加已完成的那一趟。
    const size_t per16 = 16;
    const size_t nb16 = (nb + per16 - 1) / per16;
    blk16_cnt_.assign(nb16, 0);
    blk16_avg_.assign(nb16, 0u);
    blk16_box_.assign(nb16, Chart::TileBlock{0.0f, 0.0f, 0.0f, 0.0f});
    for (size_t m = 0; m < nb16; ++m) {
        uint64_t cr = 0, cg = 0, cb = 0, cn = 0;
        const size_t e = std::min(nb, (m + 1) * per16);
        float mnx = 1e30f, mny = 1e30f, mxx = -1e30f, mxy = -1e30f;
        for (size_t b = m * per16; b < e; ++b) {
            const uint64_t n = blk_cnt_[b];
            if (!n) continue;
            cr += sr[b]; cg += sg[b]; cb += sb[b]; cn += n;
            if (b >= chart.tile_blocks.size()) continue;
            const Chart::TileBlock& bb = chart.tile_blocks[b];
            mnx = std::min(mnx, bb.minx); mny = std::min(mny, bb.miny);
            mxx = std::max(mxx, bb.maxx); mxy = std::max(mxy, bb.maxy);
        }
        if (!cn) continue;
        blk16_cnt_[m] = static_cast<uint32_t>(cn);
        blk16_avg_[m] = static_cast<uint32_t>(((cr / cn) << 16) | (((cg / cn) & 255u) << 8) | ((cb / cn) & 255u));
        blk16_box_[m] = Chart::TileBlock{mnx, mny, mxx, mxy};
    }
    // 超块：16 个块的累加量直接相加（同一趟已完成，无需再扫砖）
    blk2_cnt_.assign(nb2, 0);
    blk2_avg_.assign(nb2, 0u);
    const size_t per2 = size_t(1) << Chart::TILE_BLOCK2_SHIFT;
    for (size_t b2 = 0; b2 < nb2; ++b2) {
        uint64_t cr = 0, cg = 0, cb = 0, cn = 0;
        const size_t e = std::min(nb, (b2 + 1) * per2);
        for (size_t b = b2 * per2; b < e; ++b) {
            const uint64_t n = blk_cnt_[b];
            if (!n) continue;
            cr += sr[b]; cg += sg[b]; cb += sb[b]; cn += n;
        }
        if (!cn) continue;
        blk2_cnt_[b2] = static_cast<uint32_t>(cn);
        blk2_avg_[b2] = static_cast<uint32_t>(((cr / cn) << 16) | (((cg / cn) & 255u) << 8) | ((cb / cn) & 255u));
    }
    blk_avg_chart_ = &chart;
    blk_avg_n_ = N;
    if (EngineConfig::get().raw("HYPERORBIT_LODDBG")) {
        uint64_t ar = 0, ag = 0, ab = 0; size_t m = 0;
        for (size_t b = 0; b < nb; b += 97) {
            if (!blk_cnt_[b]) continue;
            ar += (blk_avg_[b] >> 16) & 255u; ag += (blk_avg_[b] >> 8) & 255u; ab += blk_avg_[b] & 255u; ++m;
        }
        std::fprintf(stderr, "[LOD] 块均色抽样 %zu 块 R=%.1f G=%.1f B=%.1f；样本砖色 %06x %06x\n",
                     m, m ? double(ar) / m : 0.0, m ? double(ag) / m : 0.0, m ? double(ab) / m : 0.0,
                     N > 1000 ? chart.tiles[1000].track_color : 0u,
                     N > 200000000 ? 0u : (N > 50000000 ? chart.tiles[50000000].track_color : 0u));
    }
    if (EngineConfig::get().raw("HYPERORBIT_PROF") || EngineConfig::get().raw("HYPERORBIT_DBG")) {
        std::fprintf(stderr, "[LOD] 块均色缓存 n=%zu 块=%zu 超块=%zu 耗时 %.1f ms\n",
                     N, nb, nb2, prof_now_ms() - t0);
    }
}
