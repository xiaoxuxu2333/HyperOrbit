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
    tc_cx_.clear(); tc_cy_.clear(); tc_flags_.clear();
    if (n == 0) return false;
    const double t0 = prof_now_ms();
    try {
        tc_cx_.resize(n);
        tc_cy_.resize(n);
        tc_flags_.resize(n);
    } catch (...) {
        tc_cx_.clear(); tc_cy_.clear(); tc_flags_.clear();
        std::fprintf(stderr, "[TileCache] 紧凑剔除数组内存不足，退回逐砖读 Tile\n");
        return false;
    }
    const Tile* src = chart.tiles.data();
    double* cx = tc_cx_.data();
    double* cy = tc_cy_.data();
    uint8_t* fl = tc_flags_.data();
    run_parallel(6, [&](unsigned t) {
        g_par_worker = true;
        const size_t chunk = (n + 5) / 6;
        size_t lo = static_cast<size_t>(t) * chunk;
        size_t hi = std::min(n, lo + chunk);
        for (size_t i = lo; i < hi; ++i) {
            const Tile& s = src[i];
            cx[i] = s.x;
            cy[i] = s.y;
            uint8_t f = 0;
            if (s.is_midspin) f |= 1u;
            if (s.scale > 0.001f && s.opacity > 0.001f) f |= 2u;
            fl[i] = f;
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

void D3D12Renderer::release_tile_cache() {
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
    if (!swapchain_ || width <= 0 || height <= 0) return;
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
