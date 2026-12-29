// renderer_parts/buffers.inl — 弹字/实例上传 buffer、identity 槽、色表、紧凑砖表、砖缓存、容量、resize（来源 renderer.cpp 原 2970-3361 行）
bool D3D12Renderer::create_popup_upload_buffer() {
    if (const char* s = EngineConfig::get().raw("HYPERORBIT_POPUPS")) {
        long v = std::strtol(s, nullptr, 10);
        if (v > 0) popup_cap_ = static_cast<size_t>(v);
    }
    if (popup_cap_ < 1024) popup_cap_ = 1024;
    const UINT64 total_bytes = static_cast<UINT64>(FRAME_COUNT) * popup_cap_ * sizeof(InstanceData);
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;

    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = total_bytes;
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.Format = DXGI_FORMAT_UNKNOWN;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&popup_upload_)))) {
        return false;
    }

    D3D12_RANGE read_range{0, 0};
    return SUCCEEDED(popup_upload_->Map(0, &read_range, reinterpret_cast<void**>(&popup_mapped_)));
}

bool D3D12Renderer::create_instance_upload_buffer() {
    const UINT64 total_bytes = static_cast<UINT64>(FRAME_COUNT) * inst_cap_ * sizeof(InstanceData);
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;

    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = total_bytes;
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&inst_upload_)))) {
        return false;
    }

    D3D12_RANGE read_range{0, 0};
    return SUCCEEDED(inst_upload_->Map(0, &read_range, reinterpret_cast<void**>(&inst_mapped_)));
}

// 恒等槽位表：iid → iid。所有走旧上传堆（inst_upload_）的绘制都用它，
// 保证 "实例号 = 槽位号"，和加间接层之前完全等价。
void D3D12Renderer::retire_upload(ID3D12Resource*& res) {
    if (!res) return;
    res->Unmap(0, nullptr);
    upload_trash_[cur_frame_idx_].push_back(res);
    res = nullptr;
}

bool D3D12Renderer::ensure_identity_slots(size_t cap) {
    if (ident_slots_ && ident_slots_cap_ >= cap) return true;
    if (ident_slots_) {
        retire_upload(ident_slots_);
        ident_slots_mapped_ = nullptr;
    }
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = static_cast<UINT64>(cap) * sizeof(uint32_t);
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&ident_slots_)))) {
        return false;
    }
    D3D12_RANGE rr{0, 0};
    if (FAILED(ident_slots_->Map(0, &rr, reinterpret_cast<void**>(&ident_slots_mapped_)))) return false;
    for (size_t i = 0; i < cap; ++i) ident_slots_mapped_[i] = static_cast<uint32_t>(i);
    ident_slots_cap_ = cap;
    return true;
}

// 色波颜色表：每帧只有 pulseLength 个颜色（EX4096 = 50），CPU 算好直接映射进上传堆。
bool D3D12Renderer::ensure_color_lut(size_t entries) {
    const size_t need = entries * 2;   // [0,P) 主色 + [P,2P) 暗部色
    if (col_lut_up_ && col_lut_cap_ >= need) return true;
    if (col_lut_up_) {
        retire_upload(col_lut_up_);
        col_lut_mapped_ = nullptr;
        col_lut_cap_ = 0;
    }
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = static_cast<UINT64>(FRAME_COUNT) * need * 4 * sizeof(float);
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&col_lut_up_)))) {
        return false;
    }
    D3D12_RANGE rr{0, 0};
    if (FAILED(col_lut_up_->Map(0, &rr, reinterpret_cast<void**>(&col_lut_mapped_)))) return false;
    col_lut_cap_ = need;
    return true;
}

// 紧凑剔除数组：槽位表那一步只判断"这块砖画不画"，不需要 Tile 的其它字段。
// Tile 是 72 字节，逐砖读等于一行 cache line 就为一块砖；紧凑数组是 16B(x,y) + 1B 标志，
// 视口里 36 万砖时内存流量从 26MB 掉到 6MB，而且是纯顺序流读。
// x/y 保持 double 原值，判定 (`|x-cam_x| > cull_hx`) 与旧路径逐位一致。
bool D3D12Renderer::ensure_compact_tiles(const Chart& chart) {
    const size_t n = chart.tiles.size();
    if (tc_compact_ptr_ == static_cast<const void*>(chart.tiles.data()) && tc_compact_n_ == n &&
        tc_cx_.size() == n) {
        return true;
    }
    tc_compact_ptr_ = nullptr;
    tc_compact_n_ = 0;
    tc_cx_.clear(); tc_cy_.clear(); tc_flags_.clear(); tc_blk_flags_.clear();
    if (n == 0) return false;
    const double t0 = prof_now_ms();
    const size_t nblk = (n + 255) / 256;
    try {
        tc_cx_.resize(n);
        tc_cy_.resize(n);
        tc_flags_.resize(n);
        tc_blk_flags_.resize(nblk);
    } catch (...) {
        tc_cx_.clear(); tc_cy_.clear(); tc_flags_.clear(); tc_blk_flags_.clear();
        std::fprintf(stderr, "[TileCache] 紧凑剔除数组内存不足，退回逐砖读 Tile\n");
        return false;
    }
    const Tile* src = chart.tiles.data();
    double* cx = tc_cx_.data();
    double* cy = tc_cy_.data();
    uint8_t* fl = tc_flags_.data();
    uint8_t* bfl = tc_blk_flags_.data();
    run_parallel(6, [&](unsigned t) {
        g_par_worker = true;
        const size_t b_chunk = (nblk + 5) / 6;
        const size_t b_lo = static_cast<size_t>(t) * b_chunk;
        const size_t b_hi = std::min(nblk, b_lo + b_chunk);
        for (size_t b = b_lo; b < b_hi; ++b) {
            const size_t ilo = b * 256;
            const size_t ihi = std::min(n, ilo + 256);
            uint8_t all_vis = 1u;
            uint8_t any_mid = 0u;
            uint8_t all_solid = 4u;
            for (size_t i = ilo; i < ihi; ++i) {
                const Tile& s = src[i];
                cx[i] = s.x;
                cy[i] = s.y;
                uint8_t f = 0;
                if (s.is_midspin) { f |= 1u; any_mid = 2u; }
                if (s.scale > 0.001f && s.opacity > 0.001f) f |= 2u;
                else all_vis = 0u;
                if (s.opacity < 0.999f) all_solid = 0u;
                fl[i] = f;
            }
            bfl[b] = all_vis | any_mid | all_solid;
        }
    });
    tc_compact_ptr_ = static_cast<const void*>(chart.tiles.data());
    tc_compact_n_ = n;
    if (!g_par_worker || true) {
        std::fprintf(stderr, "[TileCache] 紧凑剔除数组就绪：%zu 块，%.0f MB（%.1f ms）\n", n,
                     static_cast<double>(n * (2 * sizeof(double) + 1)) / (1024.0 * 1024.0),
                     prof_now_ms() - t0);
    }
    return true;
}

// 常驻砖实例缓存：4.29GB（6700 万砖 × 64B）直接落在显存里，砖下标就是槽位。
// 分配失败（显存不够 / 别的程序占着）就老老实实退回"每帧推一遍"的老路径。
bool D3D12Renderer::ensure_tile_cache(size_t n_tiles) {
    if (tile_cache_ready_ && tile_cache_n_ >= n_tiles) return true;
    release_tile_cache();
    if (n_tiles == 0) return false;

    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = static_cast<UINT64>(n_tiles) * sizeof(InstanceData);
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    const double mb = static_cast<double>(rd.Width) / (1024.0 * 1024.0);
    HRESULT hr = device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
        D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, nullptr,
        __uuidof(ID3D12Resource), reinterpret_cast<void**>(&tile_cache_vram_));
    if (FAILED(hr)) {
        std::fprintf(stderr, "[TileCache] 显存分配失败（%.0f MB, hr=0x%08lX），退回每帧上传\n",
                     mb, static_cast<unsigned long>(hr));
        return false;
    }
    tile_cache_n_ = n_tiles;

    // 每帧槽位表：FRAME_COUNT 份切片，起步 MAX_INSTANCES，后续随 inst_cap_ 按需扩容（不设上限）
    if (!ensure_tile_slots_capacity(std::max(inst_cap_, MAX_INSTANCES))) {
        release_tile_cache();
        return false;
    }

    // 新砖块暂存（每帧一份切片，一次最多 256 个 4096 砖的大块）
    // 必须按 FRAME_COUNT 切片：单块暂存区被 CPU 下一帧覆盖时，上一帧的 CopyBufferRegion
    // 可能还没被 GPU 执行，拷过去的就是被覆盖后的字节（实测偶发几行砖错色）。
    // 视口越大、砖越密，一屏要首次上传的块就越多（EX4096 极限视角 572 块），
    // 一帧补不完就分几帧补，补齐之前继续走旧路径（宁可慢几帧，不许画错）。
    {
        // 每帧上传量已被 HYPERORBIT_TC_UPBLK（默认 24 块）限死，暂存区跟着降到 96 块/帧，
        // 3 帧共 ~72MB（原来是 640 块/帧、481MB）。小一点的内存占用对帧率抖动也更友好。
        blk_stage_cap_ = 288;
        D3D12_HEAP_PROPERTIES hu{};
        hu.Type = D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC sd = rd;
        // 每片多留一整块，给"进度高亮"那两条 64 字节的重写当暂存
        sd.Width = static_cast<UINT64>(FRAME_COUNT) * (blk_stage_cap_ + 1) * 4096u * sizeof(InstanceData);
        if (FAILED(device_->CreateCommittedResource(&hu, D3D12_HEAP_FLAG_NONE, &sd,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                __uuidof(ID3D12Resource), reinterpret_cast<void**>(&blk_stage_)))) {
            release_tile_cache();
            return false;
        }
        D3D12_RANGE rr{0, 0};
        if (FAILED(blk_stage_->Map(0, &rr, reinterpret_cast<void**>(&blk_stage_mapped_)))) {
            release_tile_cache();
            return false;
        }
    }
    {
        D3D12_HEAP_PROPERTIES hu{};
        hu.Type = D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC sd = rd;
        sd.Width = static_cast<UINT64>(TC_ASYNC_SLOTS) * 4096ull * sizeof(InstanceData);
        if (FAILED(device_->CreateCommittedResource(&hu, D3D12_HEAP_FLAG_NONE, &sd,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                __uuidof(ID3D12Resource), reinterpret_cast<void**>(&tc_async_stage_)))) {
            release_tile_cache();
            return false;
        }
        D3D12_RANGE rr{0, 0};
        if (FAILED(tc_async_stage_->Map(0, &rr, reinterpret_cast<void**>(&tc_async_stage_mapped_))) ||
            !tc_async_stage_mapped_) {
            release_tile_cache();
            return false;
        }
        std::memset(tc_async_slot_fence_, 0, sizeof(tc_async_slot_fence_));
        std::memset(tc_async_slot_state_, 0, sizeof(tc_async_slot_state_));
        tc_async_used_slots_ = 0;
    }

    // 索引缓冲：一条四顶点三角带，恒为 {0,1,2,3}，实例差别全在槽位表里
    if (!ensure_quad_ib()) {
        release_tile_cache();
        return false;
    }

    tile_cache_ready_ = true;
    std::fprintf(stderr, "[TileCache] 常驻砖实例缓存就绪：%zu 块，%.0f MB 显存\n", n_tiles, mb);
    return true;
}

// 四顶点三角带的索引缓冲（{0,1,2,3}）：所有走主管线的实例绘制都改成索引绘制，
// 实例本体由槽位表间接寻址，这样同一批实例可以被任意顺序的绘制序列复用。
bool D3D12Renderer::ensure_quad_ib() {
    if (quad_ib_) return true;
    D3D12_HEAP_PROPERTIES hu{};
    hu.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC sd{};
    sd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    sd.Width = 4 * sizeof(uint16_t);
    sd.Height = 1;
    sd.DepthOrArraySize = 1;
    sd.MipLevels = 1;
    sd.SampleDesc.Count = 1;
    sd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(device_->CreateCommittedResource(&hu, D3D12_HEAP_FLAG_NONE, &sd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&quad_ib_)))) {
        return false;
    }
    void* p = nullptr;
    D3D12_RANGE rr{0, 0};
    if (FAILED(quad_ib_->Map(0, &rr, &p)) || !p) {
        quad_ib_->Release();
        quad_ib_ = nullptr;
        return false;
    }
    static const uint16_t idx4[4] = {0, 1, 2, 3};
    std::memcpy(p, idx4, sizeof(idx4));
    return true;
}

void D3D12Renderer::generate_tile_cache_block(const Chart& chart, size_t block_idx, bool lut_color,
                                              bool hide_midspin, float tile_lift, size_t pulse_len,
                                              InstanceData* dst) {
    constexpr size_t BLK_BIG = 4096;
    const size_t n_tiles = chart.tiles.size();
    const size_t lo = block_idx * BLK_BIG;
    const size_t hi = std::min(n_tiles, lo + BLK_BIG);
    if (hi <= lo) return;
    std::memset(dst, 0, (hi - lo) * sizeof(InstanceData));

    for (size_t idx = lo; idx < hi; ++idx) {
        const Tile& t = chart.tiles[idx];
        if (t.is_midspin && hide_midspin) continue;
        const float sc = t.scale;
        const float a = t.opacity;
        if (std::abs(sc) <= 0.001f || a <= 0.001f) continue;

        float tile_col[4]{};
        if (lut_color) {
            tile_col[3] = a;
        } else {
            unpack_rgba(t.track_color, tile_col);
        }

        double out_deg = static_cast<double>(t.angle_deg);
        double in_deg = (idx > 0) ? (static_cast<double>(chart.tiles[idx - 1].angle_deg) + 180.0) : (out_deg + 180.0);
        if (t.is_midspin) {
            in_deg = static_cast<double>(t.angle_deg);
            out_deg = in_deg + 180.0;
        }
        const double total_drot = static_cast<double>(t.rot_deg);

        InstanceData inst;
        inst.x = static_cast<float>(t.x);
        inst.y = static_cast<float>(t.y);
        inst.rot_rad = static_cast<float>((out_deg + total_drot) * (PI / 180.0));
        inst.in_rot_rad = static_cast<float>((in_deg + total_drot) * (PI / 180.0));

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
        inst.half_w = 0.95f * sc * dim_len;
        inst.half_h = lut_color ? (-0.95f * sc * dim_wid) : (0.95f * sc * dim_wid);

        const int style_code = static_cast<int>(t.track_style);
        int mt2_bit = 0;
        if (style_code == 1 && !chart.taps.empty()) {
            auto tp = std::lower_bound(chart.taps.begin(), chart.taps.end(),
                                       static_cast<int32_t>(idx),
                                       [](const TapEv& e, int32_t v) { return e.floor < v; });
            if (tp != chart.taps.end() && tp->floor == static_cast<int32_t>(idx) && tp->taps == 2) {
                mt2_bit = 64;
            }
        }
        const bool tile_has_lit = (idx == 0);
        if (t.is_midspin) {
            inst.shape_type = -static_cast<float>(style_code + 16 + (tile_has_lit ? 0 : 32));
        } else {
            inst.shape_type = -static_cast<float>(style_code + (tile_has_lit ? 0 : 32) + mt2_bit);
        }
        inst.corner_r = sc;

        if (chart.uv2off.size() >= (idx + 1u) * 2u) {
            inst.uo_x = chart.uv2off[idx * 2u];
            inst.uo_y = chart.uv2off[idx * 2u + 1u];
        } else {
            uint32_t h1 = static_cast<uint32_t>(idx) * 2654435761u ^ 0x9E3779B9u;
            h1 ^= h1 >> 16; h1 *= 0x7FEB352Du; h1 ^= h1 >> 15;
            uint32_t h2 = h1 * 0x846CA68Bu ^ 0x517CC1B7u;
            h2 ^= h2 >> 16;
            inst.uo_x = static_cast<float>(h1 & 0xFFFFu) * (1.0f / 65536.0f);
            inst.uo_y = static_cast<float>(h2 & 0xFFFFu) * (1.0f / 65536.0f);
        }

        inst.r = std::min(1.0f, tile_col[0]);
        inst.g = std::min(1.0f, tile_col[1]);
        inst.b = std::min(1.0f, tile_col[2]);
        if (tile_lift > 0.0f) {
            inst.r += (1.0f - inst.r) * tile_lift;
            inst.g += (1.0f - inst.g) * tile_lift;
            inst.b += (1.0f - inst.b) * tile_lift;
        }
        inst.a = a;
        if (lut_color && pulse_len > 0) {
            const uint32_t seq = static_cast<uint32_t>(idx % pulse_len);
            std::memcpy(&inst.uo_x, &seq, sizeof(seq));
        }
        {
            const int st_vs = style_code & 15;
            const float lenk = (st_vs == 1 || st_vs == 2 || st_vs == 3) ? 1.04f : 1.0f;
            const float widk = (st_vs == 1 || st_vs == 2 || st_vs == 3 || st_vs == 5) ? 1.0909091f : 1.0f;
            const float dden = std::max(0.95f * sc, 1e-5f);
            const float L_vs = 0.5000f * sc * lenk * std::clamp(std::abs(inst.half_w) / dden, 0.0f, 20.0f);
            const float w_vs = 0.2750f * sc * widk * std::clamp(std::abs(inst.half_h) / dden, 0.0f, 20.0f);
            const float cr2 = std::cos(inst.rot_rad);
            const float sr2 = std::sin(inst.rot_rad);
            inst.br = L_vs * cr2;
            inst.bg = L_vs * sr2;
            inst.bb = -w_vs * sr2;
            inst.ba = w_vs * cr2;
        }
        std::memcpy(dst + (idx - lo), &inst, sizeof(InstanceData));
    }
}

void D3D12Renderer::tc_async_worker() {
    for (;;) {
        uint32_t b = 0;
        uint64_t gen = 0;
        const Chart* chart = nullptr;
        bool lut = false;
        bool hide_mid = false;
        float lift = 0.0f;
        size_t pulse_len = 0;
        uint32_t slot = UINT32_MAX;
        InstanceData* stage_mapped = nullptr;
        std::vector<InstanceData> buf;
        {
            std::unique_lock<std::mutex> lk(tc_async_mu_);
            tc_async_cv_.wait(lk, [&] { return tc_async_stop_ || !tc_async_queue_.empty(); });
            if (tc_async_stop_) return;
            b = tc_async_queue_.front();
            tc_async_queue_.pop_front();
            gen = tc_async_gen_;
            chart = tc_async_chart_;
            lut = tc_async_lut_;
            hide_mid = tc_async_hide_midspin_;
            lift = tc_async_tile_lift_;
            pulse_len = tc_async_pulse_len_;
            stage_mapped = tc_async_stage_mapped_;
            if (stage_mapped && fence_) {
                const uint64_t completed = fence_->GetCompletedValue();
                for (size_t s = 0; s < TC_ASYNC_SLOTS; ++s) {
                    if (tc_async_slot_state_[s] == 2 && completed >= tc_async_slot_fence_[s]) {
                        tc_async_slot_state_[s] = 0;
                    }
                    if (slot == UINT32_MAX && tc_async_slot_state_[s] == 0) {
                        tc_async_slot_state_[s] = 1;
                        slot = static_cast<uint32_t>(s);
                    }
                }
            }
            tc_async_busy_ = true;
            if (slot == UINT32_MAX && !tc_async_pool_.empty()) {
                buf = std::move(tc_async_pool_.back());
                tc_async_pool_.pop_back();
            }
        }
        if (slot != UINT32_MAX && chart && stage_mapped) {
            generate_tile_cache_block(*chart, static_cast<size_t>(b), lut, hide_mid, lift, pulse_len,
                                      stage_mapped + static_cast<size_t>(slot) * 4096u);
            std::lock_guard<std::mutex> lk(tc_async_mu_);
            if (gen == tc_async_gen_ && !tc_async_stop_) {
                tc_async_ready_.push_back({b, gen, slot, {}});
            } else {
                tc_async_slot_state_[slot] = 0;
            }
            tc_async_busy_ = false;
        } else {
            if (buf.size() < 4096) buf.resize(4096);
            if (chart) {
                generate_tile_cache_block(*chart, static_cast<size_t>(b), lut, hide_mid, lift, pulse_len,
                                          buf.data());
            }
            std::lock_guard<std::mutex> lk(tc_async_mu_);
            if (gen == tc_async_gen_ && !tc_async_stop_) {
                tc_async_ready_.push_back({b, gen, UINT32_MAX, std::move(buf)});
            } else {
                tc_async_pool_.push_back(std::move(buf));
            }
            tc_async_busy_ = false;
        }
        tc_async_done_cv_.notify_all();
    }
}

void D3D12Renderer::tc_async_start(const Chart& chart, bool lut_color, bool hide_midspin,
                                   float tile_lift, size_t pulse_len) {
    bool need_spawn = false;
    {
        std::unique_lock<std::mutex> lk(tc_async_mu_);
        if (tc_async_chart_ != &chart || tc_async_lut_ != lut_color ||
            tc_async_hide_midspin_ != hide_midspin || tc_async_tile_lift_ != tile_lift ||
            tc_async_pulse_len_ != pulse_len) {
            ++tc_async_gen_;
            tc_async_queue_.clear();
            for (auto& rb : tc_async_ready_) {
                if (rb.slot != UINT32_MAX) tc_async_slot_state_[rb.slot] = 0;
                else tc_async_pool_.push_back(std::move(rb.data));
            }
            tc_async_ready_.clear();
            tc_async_done_cv_.wait(lk, [&] { return !tc_async_busy_; });
            tc_async_chart_ = &chart;
            tc_async_lut_ = lut_color;
            tc_async_hide_midspin_ = hide_midspin;
            tc_async_tile_lift_ = tile_lift;
            tc_async_pulse_len_ = pulse_len;
        }
        if (!tc_async_thread_.joinable()) {
            tc_async_stop_ = false;
            need_spawn = true;
        }
    }
    if (need_spawn) {
        tc_async_thread_ = std::thread(&D3D12Renderer::tc_async_worker, this);
    }
}

void D3D12Renderer::tc_async_reset(bool stop_thread) {
    std::thread join_t;
    {
        std::unique_lock<std::mutex> lk(tc_async_mu_);
        ++tc_async_gen_;
        tc_async_queue_.clear();
        for (auto& rb : tc_async_ready_) {
            if (rb.slot != UINT32_MAX) tc_async_slot_state_[rb.slot] = 0;
            else tc_async_pool_.push_back(std::move(rb.data));
        }
        tc_async_ready_.clear();
        tc_async_done_cv_.wait(lk, [&] { return !tc_async_busy_; });
        tc_async_chart_ = nullptr;
        if (stop_thread && tc_async_thread_.joinable()) {
            tc_async_stop_ = true;
            join_t = std::move(tc_async_thread_);
        }
    }
    if (join_t.joinable()) {
        tc_async_cv_.notify_all();
        join_t.join();
    }
}

void D3D12Renderer::release_tile_cache() {
    tc_async_reset(true);
    if (tile_cache_vram_ || tile_slots_up_ || blk_stage_) wait_for_gpu();
    tile_cache_ready_ = false;
    tile_cache_n_ = 0;
    if (tile_cache_vram_) { tile_cache_vram_->Release(); tile_cache_vram_ = nullptr; }
    if (tile_slots_up_) {
        tile_slots_up_->Unmap(0, nullptr);
        tile_slots_up_->Release();
        tile_slots_up_ = nullptr;
        tile_slots_mapped_ = nullptr;
    }
    tile_slots_cap_ = 0;
    if (blk_stage_) {
        blk_stage_->Unmap(0, nullptr);
        blk_stage_->Release();
        blk_stage_ = nullptr;
        blk_stage_mapped_ = nullptr;
    }
    blk_stage_cap_ = 0;
    if (tc_async_stage_) {
        tc_async_stage_->Unmap(0, nullptr);
        tc_async_stage_->Release();
        tc_async_stage_ = nullptr;
        tc_async_stage_mapped_ = nullptr;
    }
    std::memset(tc_async_slot_fence_, 0, sizeof(tc_async_slot_fence_));
    std::memset(tc_async_slot_state_, 0, sizeof(tc_async_slot_state_));
    tc_async_used_slots_ = 0;
    // quad_ib_ 是通用管线资源（不属于砖缓存），由 shutdown 负责释放
    blk_up_.clear();
    blk_up_chart_ = 0;
    boost_slot_prev_ = -1;
}

bool D3D12Renderer::ensure_tile_slots_capacity(size_t need) {
    if (tile_slots_up_ && tile_slots_mapped_ && need <= tile_slots_cap_) return true;
    size_t cap = (need + 4095u) & ~static_cast<size_t>(4095u);
    if (tile_slots_cap_ > 0) cap = std::max(cap, tile_slots_cap_ * 2);
    if (tile_slots_up_) {
        retire_upload(tile_slots_up_);
        tile_slots_mapped_ = nullptr;
    }
    D3D12_HEAP_PROPERTIES hu{};
    hu.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC sd{};
    sd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    sd.Width = static_cast<UINT64>(FRAME_COUNT) * cap * sizeof(uint32_t);
    sd.Height = 1; sd.DepthOrArraySize = 1; sd.MipLevels = 1; sd.SampleDesc.Count = 1;
    sd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(device_->CreateCommittedResource(&hu, D3D12_HEAP_FLAG_NONE, &sd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&tile_slots_up_)))) {
        tile_slots_cap_ = 0;
        return false;
    }
    D3D12_RANGE rr{0, 0};
    if (FAILED(tile_slots_up_->Map(0, &rr, reinterpret_cast<void**>(&tile_slots_mapped_))) || !tile_slots_mapped_) {
        retire_upload(tile_slots_up_);
        tile_slots_mapped_ = nullptr;
        tile_slots_cap_ = 0;
        return false;
    }
    tile_slots_cap_ = cap;
    return true;
}

// 视口里的砖比当前容量多时，按需扩容实例缓冲（不设上限）
bool D3D12Renderer::ensure_inst_capacity(size_t need) {
    if (need <= inst_cap_) return true;
    size_t cap = (need + 4095u) & ~static_cast<size_t>(4095u);
    if (inst_upload_) {
        retire_upload(inst_upload_);
        inst_mapped_ = nullptr;
    }
    inst_cap_ = cap;
    if (!create_instance_upload_buffer()) {
        inst_cap_ = 0;
        return false;
    }
    instances_.reserve(inst_cap_ + 4096);
    // 恒等槽位表与砖槽位表跟着实例容量一起长
    if (!ident_slots_ || ident_slots_cap_ < inst_cap_) ensure_identity_slots(inst_cap_);
    if (tile_cache_ready_ && tile_slots_cap_ < inst_cap_) ensure_tile_slots_capacity(inst_cap_);
    std::fprintf(stderr, "[Instances] 实例缓冲扩容到 %zu（%.0f MB/帧）\n",
                 inst_cap_, static_cast<double>(inst_cap_ * sizeof(InstanceData)) / (1024.0 * 1024.0));
    return true;
}

bool D3D12Renderer::ensure_popup_capacity(size_t need) {
    if (need <= popup_cap_) return true;
    size_t cap = (need + 4095u) & ~static_cast<size_t>(4095u);
    if (popup_upload_) {
        retire_upload(popup_upload_);
        popup_mapped_ = nullptr;
    }
    popup_cap_ = cap;
    if (!create_popup_upload_buffer()) {
        popup_cap_ = 0;
        return false;
    }
    popup_instances_.reserve(popup_cap_ + 4096);
    std::fprintf(stderr, "[Popups] 弹字实例缓冲扩容到 %zu（%.0f MB/帧）\n",
                 popup_cap_, static_cast<double>(popup_cap_ * sizeof(InstanceData)) / (1024.0 * 1024.0));
    return true;
}

void D3D12Renderer::wait_for_gpu() {
    if (!queue_ || !fence_ || !fence_event_) return;
    const uint64_t fv = next_fence_++;
    queue_->Signal(fence_, fv);
    if (fence_->GetCompletedValue() < fv) {
        fence_->SetEventOnCompletion(fv, fence_event_);
        WaitForSingleObject(fence_event_, INFINITE);
    }
}

void D3D12Renderer::resize(int width, int height) {
    if (!swapchain_ || width <= 0 || height <= 0 || in_fs_transition_) return;
    if (fullscreen_dxgi_) {
        BOOL dxgi_fs = FALSE;
        if (SUCCEEDED(swapchain_->GetFullscreenState(&dxgi_fs, nullptr)) && !dxgi_fs) {
            fullscreen_dxgi_ = false;
            fullscreen_ = false;
        }
    }
    wait_for_gpu();
    for (UINT i = 0; i < FRAME_COUNT; ++i) {
        if (backbuffers_[i]) { backbuffers_[i]->Release(); backbuffers_[i] = nullptr; }
        fence_values_[i] = 0;
    }
    if (scene_rt_) { scene_rt_->Release(); scene_rt_ = nullptr; }
    if (grab_rt_) { grab_rt_->Release(); grab_rt_ = nullptr; }
    if (mask_rt_) { mask_rt_->Release(); mask_rt_ = nullptr; }
    if (feedback_rt_) { feedback_rt_->Release(); feedback_rt_ = nullptr; feedback_valid_ = false; }
    if (readback_buf_) { readback_buf_->Release(); readback_buf_ = nullptr; readback_size_ = 0; }
    width_ = width;
    height_ = height;
    UINT flags = allow_tearing_ ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;
    if (swapchain_waitable_) flags |= DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
    swapchain_->ResizeBuffers(FRAME_COUNT, width_, height_, DXGI_FORMAT_R8G8B8A8_UNORM, flags);
    create_rtvs();
    create_scene_rt();
}

bool D3D12Renderer::toggle_fullscreen() {
    if (!swapchain_ || !hwnd_) return false;
    BOOL dxgi_fs = FALSE;
    if (SUCCEEDED(swapchain_->GetFullscreenState(&dxgi_fs, nullptr))) {
        if (dxgi_fs) {
            fullscreen_dxgi_ = true;
            fullscreen_ = true;
        } else if (fullscreen_dxgi_) {
            fullscreen_dxgi_ = false;
            fullscreen_ = false;
        }
    }
    return set_fullscreen(!fullscreen_);
}

bool D3D12Renderer::set_fullscreen(bool enable) {
    if (!swapchain_ || !hwnd_) return false;
    BOOL dxgi_fs = FALSE;
    if (FAILED(swapchain_->GetFullscreenState(&dxgi_fs, nullptr))) {
        dxgi_fs = FALSE;
    }

    if (enable) {
        if (fullscreen_ && (!fullscreen_dxgi_ || dxgi_fs)) return true;

        windowed_style_ = GetWindowLongW(hwnd_, GWL_STYLE);
        windowed_exstyle_ = GetWindowLongW(hwnd_, GWL_EXSTYLE);
        GetWindowRect(hwnd_, &windowed_rect_);
        windowed_placement_.length = sizeof(WINDOWPLACEMENT);
        GetWindowPlacement(hwnd_, &windowed_placement_);
        has_windowed_state_ = true;

        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        HMONITOR mon = MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST);
        GetMonitorInfoW(mon, &mi);
        const int mon_w = std::max(1, static_cast<int>(mi.rcMonitor.right - mi.rcMonitor.left));
        const int mon_h = std::max(1, static_cast<int>(mi.rcMonitor.bottom - mi.rcMonitor.top));

        wait_for_gpu();
        in_fs_transition_ = true;
        HRESULT hr = swapchain_->SetFullscreenState(TRUE, nullptr);
        if (SUCCEEDED(hr)) {
            fullscreen_ = true;
            fullscreen_dxgi_ = true;
            in_fs_transition_ = false;
            RECT rc{};
            GetClientRect(hwnd_, &rc);
            const int w = (rc.right - rc.left) > 0 ? static_cast<int>(rc.right - rc.left) : mon_w;
            const int h = (rc.bottom - rc.top) > 0 ? static_cast<int>(rc.bottom - rc.top) : mon_h;
            resize(w, h);
            std::fprintf(stderr, "[Display] Fullscreen (DXGI Exclusive) ON (%dx%d)\n", w, h);
        } else {
            const LONG fs_style = (windowed_style_ & ~(WS_CAPTION | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX | WS_SYSMENU)) | WS_POPUP | WS_VISIBLE;
            const LONG fs_exstyle = windowed_exstyle_ & ~(WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE);
            SetWindowLongW(hwnd_, GWL_STYLE, fs_style);
            SetWindowLongW(hwnd_, GWL_EXSTYLE, fs_exstyle);
            SetWindowPos(hwnd_, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mon_w, mon_h,
                         SWP_FRAMECHANGED | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
            fullscreen_ = true;
            fullscreen_dxgi_ = false;
            in_fs_transition_ = false;
            RECT rc{};
            GetClientRect(hwnd_, &rc);
            const int w = (rc.right - rc.left) > 0 ? static_cast<int>(rc.right - rc.left) : mon_w;
            const int h = (rc.bottom - rc.top) > 0 ? static_cast<int>(rc.bottom - rc.top) : mon_h;
            resize(w, h);
            std::fprintf(stderr, "[Display] DXGI SetFullscreenState failed (hr=0x%08lX), fallback Borderless Fullscreen ON (%dx%d)\n",
                         static_cast<unsigned long>(hr), w, h);
        }
    } else {
        if (!fullscreen_ && !dxgi_fs) return false;
        wait_for_gpu();
        in_fs_transition_ = true;
        if (dxgi_fs || fullscreen_dxgi_) {
            swapchain_->SetFullscreenState(FALSE, nullptr);
        }
        if (has_windowed_state_) {
            if (!fullscreen_dxgi_) {
                SetWindowLongW(hwnd_, GWL_STYLE, windowed_style_);
                SetWindowLongW(hwnd_, GWL_EXSTYLE, windowed_exstyle_);
            }
            SetWindowPlacement(hwnd_, &windowed_placement_);
            SetWindowPos(hwnd_, HWND_NOTOPMOST,
                         windowed_rect_.left, windowed_rect_.top,
                         windowed_rect_.right - windowed_rect_.left,
                         windowed_rect_.bottom - windowed_rect_.top,
                         SWP_FRAMECHANGED | SWP_NOOWNERZORDER | SWP_SHOWWINDOW);
        }
        fullscreen_ = false;
        fullscreen_dxgi_ = false;
        in_fs_transition_ = false;
        RECT rc{};
        GetClientRect(hwnd_, &rc);
        const int w = static_cast<int>(rc.right - rc.left);
        const int h = static_cast<int>(rc.bottom - rc.top);
        if (w > 0 && h > 0) resize(w, h);
        std::fprintf(stderr, "[Display] Fullscreen OFF (%dx%d)\n", w, h);
    }
    return fullscreen_;
}

// ---- 6.677 逐趟 GPU 计时（timestamp query）----
//   为什么不是 CPU 计时：滤镜链是一串全屏 DrawInstanced(3,1)，CPU 侧只花几十微秒就录完了，
//   真正的成本全在 GPU 上；[Prof] 的 record/submit 两段对"滤镜链占 72%"没有任何分辨力。
//   为什么回读晚 FRAME_COUNT 帧：不额外插 fence、不 stall 流水线，取到的正是本帧 fence 已完成
//   的那一圈数据；统计的是平均值，滞后三帧无影响。
bool D3D12Renderer::ensure_ts_heap(UINT need) {
    if (need == 0 || device_ == nullptr) return false;
    if (ts_heap_ != nullptr && ts_cap_ >= need) return true;
    // 扩容按 2 倍走（起始 8 槽），不设硬顶：新增打点只要 < GS_COUNT 就永远够用
    UINT cap = ts_cap_ != 0 ? ts_cap_ * 2u : 8u;
    while (cap < need) cap *= 2u;
    if (ts_readback_ != nullptr) { ts_readback_->Release(); ts_readback_ = nullptr; }
    if (ts_heap_ != nullptr) { ts_heap_->Release(); ts_heap_ = nullptr; }
    ts_cap_ = 0;
    D3D12_QUERY_HEAP_DESC qh{};
    qh.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
    qh.Count = cap * FRAME_COUNT;
    qh.NodeMask = 0;
    if (FAILED(device_->CreateQueryHeap(&qh, IID_PPV_ARGS(&ts_heap_)))) return false;
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = static_cast<UINT64>(cap) * FRAME_COUNT * sizeof(UINT64);
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.Format = DXGI_FORMAT_UNKNOWN;
    rd.SampleDesc = {1, 0};
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
                                                D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                                IID_PPV_ARGS(&ts_readback_)))) {
        ts_heap_->Release();
        ts_heap_ = nullptr;
        return false;
    }
    ts_cap_ = cap;
    if (ts_freq_ == 0 && queue_ != nullptr) queue_->GetTimestampFrequency(&ts_freq_);
    for (bool& live : ts_slice_live_) live = false;
    return ts_freq_ != 0;
}

void D3D12Renderer::ts_begin_frame(UINT frame_idx) {
    for (bool& m : ts_marked_) m = false;
    ts_ready_ = g_prof.on && cmd_ != nullptr && ensure_ts_heap(GS_COUNT);
    if (ts_ready_) gpu_mark(GS_START);
    (void)frame_idx;
}

void D3D12Renderer::gpu_mark(UINT slot) {
    if (!ts_ready_ || slot >= GS_COUNT) return;
    if (ts_marked_[slot]) return;                  // 同一槽位只认第一次（泛光有两条路径）
    if (slot == GS_BLOOM_END && !ts_marked_[GS_BLOOM_BEGIN]) return;
    ts_marked_[slot] = true;
    cmd_->EndQuery(ts_heap_, D3D12_QUERY_TYPE_TIMESTAMP,
                   static_cast<UINT>(cur_frame_idx_ * ts_cap_ + slot));
}

void D3D12Renderer::ts_resolve(UINT frame_idx) {
    if (!ts_ready_ || ts_readback_ == nullptr) return;
    if (ts_marked_[GS_HUD_END] == false) return;
    const UINT base = static_cast<UINT>(frame_idx * ts_cap_);
    cmd_->ResolveQueryData(ts_heap_, D3D12_QUERY_TYPE_TIMESTAMP, base, GS_COUNT, ts_readback_,
                           static_cast<UINT64>(base) * sizeof(UINT64));
    ts_slice_live_[frame_idx] = true;
}

void D3D12Renderer::ts_harvest(UINT frame_idx) {
    if (!ts_slice_live_[frame_idx] || ts_readback_ == nullptr || ts_freq_ == 0) return;
    ts_slice_live_[frame_idx] = false;
    const SIZE_T off = static_cast<SIZE_T>(frame_idx * ts_cap_) * sizeof(UINT64);
    D3D12_RANGE rr{off, off + sizeof(UINT64) * GS_COUNT};
    void* mapped = nullptr;
    if (FAILED(ts_readback_->Map(0, &rr, &mapped))) return;
    UINT64 ts[GS_COUNT]{};
    std::memcpy(ts, static_cast<const uint8_t*>(mapped) + off, sizeof(UINT64) * GS_COUNT);
    D3D12_RANGE wr{0, 0};
    ts_readback_->Unmap(0, &wr);

    auto ms = [&](UINT a, UINT b) -> double {
        if (ts[a] == 0 || ts[b] == 0 || ts[b] < ts[a]) return 0.0;
        return static_cast<double>(ts[b] - ts[a]) * 1000.0 / static_cast<double>(ts_freq_);
    };
    const double scene = ms(GS_START, GS_SCENE_END);
    const double post = ms(GS_POST_BEGIN, GS_POST_END);
    const double bloom = ms(GS_BLOOM_BEGIN, GS_BLOOM_END);
    const double hud = ms(GS_POST_END, GS_HUD_END);
    const double total = ms(GS_START, GS_HUD_END);
    // 6.682：顺序链逐趟时长 = 本趟起点 到 下一趟起点（最后一趟到 GS_POST_END）。
    //   起点数是录制时记下的 ts_seq_len_，回读晚 FRAME_COUNT 帧也照样对得上。
    const UINT seq_n = std::min<UINT>(ts_seq_len_[frame_idx], kGpuSeqMax);
    for (UINT i = 0; i < seq_n; ++i) {
        const UINT a = GS_SEQ0 + i;
        const UINT b = (i + 1 < seq_n) ? (GS_SEQ0 + i + 1) : GS_POST_END;
        const double d = ms(a, b);
        if (d > 0.0) {
            g_prof.seq_ms[i] += d;
            ++g_prof.seq_cnt[i];
        }
    }
    if (total <= 0.0) return;
    g_prof.gpu_scene += scene;
    g_prof.gpu_post += post;
    g_prof.gpu_bloom += bloom;
    g_prof.gpu_hud += hud;
    g_prof.gpu_total += total;
    if (post > g_prof.gpu_post_max) g_prof.gpu_post_max = post;
    if (total > g_prof.gpu_total_max) g_prof.gpu_total_max = total;
    ++g_prof.gpu_frames;
}
