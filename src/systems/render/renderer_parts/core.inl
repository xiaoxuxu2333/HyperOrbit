// renderer_parts/core.inl — mip 生成、并行线程池、init/PSO/根签名/场景 RT（来源 renderer.cpp 原 331-1746 行）

// 无磁盘缓存：shader 每次启动现场 D3DCompile，不落盘 dxbc。成功 *out_blob 由调用方 Release。
static HRESULT compile_shader_cached(const char* name, const char* src, size_t srclen,
                                     const char* entry, const char* target,
                                     const D3D_SHADER_MACRO* macros,
                                     UINT compile_flags,
                                     ID3DBlob** out_blob, ID3DBlob** err_blob) {
    auto t0 = std::chrono::steady_clock::now();
    HRESULT hr = D3DCompile(src, srclen, nullptr, macros, nullptr, entry, target,
                     compile_flags, 0, out_blob, err_blob);
    static const bool trace = getenv("HYPERORBIT_SHADER_TIME") != nullptr;
    if (trace) {
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        std::fprintf(stderr, "[ShaderTime] %-14s %-14s %8.2f ms  hr=0x%08x\n", name, entry, ms, (unsigned)hr);
    }
    return hr;
}

static bool is_deco_mip_on() {
    static const bool on = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_DECOMIP");
        return !s || *s != '0';
    }();
    return on;
}

static size_t build_rgba_mips(const uint8_t* base_rgba, UINT gpu_w, UINT gpu_h,
                              std::vector<std::vector<uint8_t>>& out_mips) {
    out_mips.clear();
    if (!base_rgba || gpu_w == 0 || gpu_h == 0) return 0;
    UINT mip_count = 1;
    UINT s = std::max(gpu_w, gpu_h);
    while (s > 1) { s >>= 1; ++mip_count; }
    out_mips.reserve(mip_count - 1);
    size_t total_mip_bytes = 0;
    UINT mw = gpu_w, mh = gpu_h;
    const uint8_t* cf = base_rgba;
    while (mw > 1 || mh > 1) {
        const UINT nw = std::max<UINT>(1, mw / 2), nh = std::max<UINT>(1, mh / 2);
        std::vector<uint8_t> nxt(static_cast<size_t>(nw) * nh * 4);
        for (UINT y = 0; y < nh; ++y) {
            const UINT y0 = std::min(mh - 1, y * 2), y1 = std::min(mh - 1, y * 2 + 1);
            for (UINT x = 0; x < nw; ++x) {
                const UINT x0 = std::min(mw - 1, x * 2), x1 = std::min(mw - 1, x * 2 + 1);
                for (int c = 0; c < 4; ++c) {
                    const uint32_t v = static_cast<uint32_t>(cf[(static_cast<size_t>(y0) * mw + x0) * 4 + c])
                        + cf[(static_cast<size_t>(y0) * mw + x1) * 4 + c]
                        + cf[(static_cast<size_t>(y1) * mw + x0) * 4 + c]
                        + cf[(static_cast<size_t>(y1) * mw + x1) * 4 + c];
                    nxt[(static_cast<size_t>(y) * nw + x) * 4 + c] = static_cast<uint8_t>((v + 2) >> 2);
                }
            }
        }
        total_mip_bytes += nxt.size();
        out_mips.push_back(std::move(nxt));
        cf = out_mips.back().data();
        mw = nw; mh = nh;
    }
    return total_mip_bytes;
}

// -----------------------------------------------------------------------------
// 常驻工作线程池
// 之前每帧 create/join N 条 std::thread：Windows 上单条创建 10~30µs，六条就是 0.1~0.2ms 的
// 纯系统调用，还会带进几毫秒的调度毛刺（p95/p99）。这里改成常驻线程 + 自旋等待，
// 一次派遣只有几微秒。空闲时先自旋约 3ms 再 Sleep(1)，不吃 CPU。
// seen 必须由创建线程传进来：如果 worker 自己在启动时才读 pool_gen_，而此时主线程已经
// 发过任务（gen 已经 +1），它会把这一代当成"已经处理过"，主线程就永远等不到它。
void D3D12Renderer::pool_worker(unsigned idx, uint32_t seen) {
    // 提帧（零像素）：worker 只在帧内干活，抬高自身优先级能明显减少"被后台进程抢走
    // 几毫秒"造成的长尾帧。默认 ABOVE_NORMAL；HYPERORBIT_PRIO=0 关、=2 用 HIGHEST。
    static const int pool_prio = [] {
        const char* e = EngineConfig::get().raw("HYPERORBIT_PRIO");
        return e ? std::atoi(e) : 1;   // 与主进程同档
    }();
    if (pool_prio > 0) {
        SetThreadPriority(GetCurrentThread(),
                          pool_prio >= 2 ? THREAD_PRIORITY_HIGHEST : THREAD_PRIORITY_ABOVE_NORMAL);
    }
    for (;;) {
        uint32_t spins = 0;
        while (pool_gen_.load(std::memory_order_acquire) == seen) {
            if (pool_quit_.load(std::memory_order_relaxed)) return;
            // 先短自旋（约 0.2ms）扛住连续帧，之后就阻塞等：空闲时线程池不吃 CPU。
            // 原来无条件自旋 ~5ms 再 Sleep(1)，等于 5 个常驻线程一直打满 6 个核里的 5 个，
            // 音频线程（还有系统里的别的进程）被挤到调度队列后面，会偶发爆音；
            // 主线程等 worker 时也会被拖出几十毫秒的毛刺（实测 emit 0.7ms 偶尔变 26ms）。
            if (++spins < 20000) { YieldProcessor(); continue; }
            std::unique_lock<std::mutex> lk(pool_mu_);
            pool_cv_.wait_for(lk, std::chrono::milliseconds(200), [&] {
                return pool_gen_.load(std::memory_order_relaxed) != seen ||
                       pool_quit_.load(std::memory_order_relaxed);
            });
            spins = 0;
        }
        seen = pool_gen_.load(std::memory_order_acquire);
        if (pool_quit_.load(std::memory_order_relaxed)) return;
        if (idx > pool_active_.load(std::memory_order_relaxed)) continue;
        pool_fn_(pool_ctx_, idx);
        pool_done_.fetch_add(1, std::memory_order_release);
    }
}

void D3D12Renderer::pool_stop() {
    if (pool_th_.empty()) return;
    pool_quit_.store(true, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lk(pool_mu_);
        pool_gen_.fetch_add(1, std::memory_order_release);
    }
    pool_cv_.notify_all();
    for (auto& t : pool_th_) if (t.joinable()) t.join();
    pool_th_.clear();
    pool_quit_.store(false, std::memory_order_relaxed);
    pool_active_.store(0, std::memory_order_relaxed);
}

// 只增不减：一帧里会先用 w 个 worker 生成新块、再用 5 个 worker 发槽位，
// 原来的实现每次数量变化都 pool_stop()+重建全部线程，等于每帧 8 条线程的 create/join，
// 这就是"帧率不稳"的主因之一（join 时还会等自旋中的 worker 退出）。
void D3D12Renderer::pool_ensure(unsigned nworkers) {
    if (pool_th_.size() >= nworkers) return;
    const uint32_t g0 = pool_gen_.load(std::memory_order_relaxed);
    const size_t old = pool_th_.size();
    pool_th_.reserve(nworkers);
    for (size_t i = old; i < nworkers; ++i) {
        pool_th_.emplace_back([this, i, g0] { pool_worker(static_cast<unsigned>(i + 1), g0); });
    }
}

void D3D12Renderer::run_parallel_raw(unsigned n, void (*fn)(void*, unsigned), void* ctx) {
    if (n <= 1) { fn(ctx, 0); return; }
    pool_ensure(n - 1);
    pool_active_.store(n - 1, std::memory_order_relaxed);
    pool_fn_ = fn;
    pool_ctx_ = ctx;
    pool_done_.store(0, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lk(pool_mu_);
        pool_gen_.fetch_add(1, std::memory_order_release);
    }
    pool_cv_.notify_all();
    fn(ctx, 0);                                  // 主线程自己也干一段
    // 兜底看门狗：正常几毫秒就等到，这里只是万一线程池出问题时别把主循环焊死。
    long long spins = 0;
    while (pool_done_.load(std::memory_order_acquire) < n - 1) {
        if ((++spins & 0xFFFF) == 0 && spins > 200000000LL) {
            std::fprintf(stderr, "[Pool] wait timeout (%u/%u)\n", pool_done_.load(), n - 1);
            break;
        }
        YieldProcessor();
    }
}

// 6.561：sweep_residual / pick_dir / eval_autoplay 已搬到 src\systems\planet\planet.cpp（行星系统）。

D3D12Renderer::~D3D12Renderer() {
    pool_stop();
    shutdown();
}

bool D3D12Renderer::init(HWND hwnd, int width, int height) {
    hwnd_ = hwnd;
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    // 提帧（零像素）：把本进程/主线程抬一档优先级，减少被后台进程抢占造成的长尾帧
    // （压力谱上平均 5.2 ms，但 30% 的帧会冒到 7–44 ms，全是正常负载下的调度抖动）。
    // 默认 ABOVE_NORMAL（不抢音频、又能压住长尾）；HYPERORBIT_PRIO=0 关，=2 HIGHEST。
    {
        const char* pe = EngineConfig::get().raw("HYPERORBIT_PRIO");
        const int p = pe ? std::atoi(pe) : 1;   // 默认 ABOVE_NORMAL：保住长尾，又不抢音频
        if (p > 0) {
            SetPriorityClass(GetCurrentProcess(),
                             p >= 2 ? HIGH_PRIORITY_CLASS : ABOVE_NORMAL_PRIORITY_CLASS);
            SetThreadPriority(GetCurrentThread(),
                              p >= 2 ? THREAD_PRIORITY_HIGHEST : THREAD_PRIORITY_ABOVE_NORMAL);
        }
    }

    IDXGIFactory4* factory4 = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory4), reinterpret_cast<void**>(&factory4)))) {
        return false;
    }

    IDXGIFactory5* factory5 = nullptr;
    if (SUCCEEDED(factory4->QueryInterface(__uuidof(IDXGIFactory5), reinterpret_cast<void**>(&factory5)))) {
        BOOL tearing = FALSE;
        if (SUCCEEDED(factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tearing, sizeof(tearing)))) {
            allow_tearing_ = (tearing == TRUE);
        }
        factory5->Release();
    }

    IDXGIAdapter1* adapter = nullptr;
    IDXGIFactory6* factory6 = nullptr;
    if (SUCCEEDED(factory4->QueryInterface(__uuidof(IDXGIFactory6), reinterpret_cast<void**>(&factory6)))) {
        for (UINT i = 0; factory6->EnumAdapterByGpuPreference(i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
                __uuidof(IDXGIAdapter1), reinterpret_cast<void**>(&adapter)) != DXGI_ERROR_NOT_FOUND; ++i) {
            DXGI_ADAPTER_DESC1 desc{};
            adapter->GetDesc1(&desc);
            if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) { adapter->Release(); adapter = nullptr; continue; }
            if (SUCCEEDED(D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), reinterpret_cast<void**>(&device_)))) {
                WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, adapter_name_, sizeof(adapter_name_), nullptr, nullptr);
                break;
            }
            adapter->Release();
            adapter = nullptr;
        }
        factory6->Release();
    }
    if (!device_) {
        for (UINT i = 0; factory4->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i) {
            DXGI_ADAPTER_DESC1 desc{};
            adapter->GetDesc1(&desc);
            if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) { adapter->Release(); adapter = nullptr; continue; }
            if (SUCCEEDED(D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), reinterpret_cast<void**>(&device_)))) {
                WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, adapter_name_, sizeof(adapter_name_), nullptr, nullptr);
                break;
            }
            adapter->Release();
            adapter = nullptr;
        }
    }
    // 6.680：留一份 adapter 的 IDXGIAdapter3，用来查进程显存占用 / 预算。
    //   资源侧判断"还能不能再压"必须看得见显存，否则贴图/RT 膨胀只会以"越来越卡"出现。
    if (adapter && !adapter3_) {
        if (FAILED(adapter->QueryInterface(__uuidof(IDXGIAdapter3), reinterpret_cast<void**>(&adapter3_)))) {
            adapter3_ = nullptr;
        }
    }
    if (adapter) adapter->Release();

    if (!device_) {
        std::fprintf(stderr, "[Init] no D3D12 device (adapters enum failed)\n");
        factory4->Release();
        return false;
    }

    D3D12_COMMAND_QUEUE_DESC qd{};
    qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    if (FAILED(device_->CreateCommandQueue(&qd, __uuidof(ID3D12CommandQueue), reinterpret_cast<void**>(&queue_)))) {
        std::fprintf(stderr, "[Init] CreateCommandQueue failed\n");
        factory4->Release();
        return false;
    }

    DXGI_SWAP_CHAIN_DESC1 scd{};
    scd.Width = width_;
    scd.Height = height_;
    scd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.SampleDesc.Count = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.BufferCount = FRAME_COUNT;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    const UINT base_flags = allow_tearing_ ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0u;
    scd.Flags = base_flags | DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;

    IDXGISwapChain1* sc1 = nullptr;
    HRESULT hr = factory4->CreateSwapChainForHwnd(queue_, hwnd, &scd, nullptr, nullptr, &sc1);
    bool use_waitable = SUCCEEDED(hr);
    if (!use_waitable) {
        scd.Flags = base_flags;
        hr = factory4->CreateSwapChainForHwnd(queue_, hwnd, &scd, nullptr, nullptr, &sc1);
    }
    factory4->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
    factory4->Release();
    if (FAILED(hr)) { std::fprintf(stderr, "[Init] CreateSwapChainForHwnd failed hr=0x%08lX\n", static_cast<unsigned long>(hr)); return false; }

    sc1->QueryInterface(__uuidof(IDXGISwapChain3), reinterpret_cast<void**>(&swapchain_));
    sc1->Release();
    if (use_waitable && swapchain_) {
        swapchain_->SetMaximumFrameLatency(FRAME_COUNT);
        swapchain_waitable_ = swapchain_->GetFrameLatencyWaitableObject();
    }

    D3D12_DESCRIPTOR_HEAP_DESC rtv_hd{};
    rtv_hd.NumDescriptors = FRAME_COUNT + 14;   // +1 half / +2 bloom / +3 bg / +4 post / +5 mask / +6 w1 / +7 w2 / +8..+11 bloom 多级(B/D/P/Q) / +12 half2 / +13 mb_vel
    rtv_hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    if (FAILED(device_->CreateDescriptorHeap(&rtv_hd, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void**>(&rtv_heap_)))) {
        return false;
    }
    rtv_inc_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    D3D12_DESCRIPTOR_HEAP_DESC srv_hd{};
    srv_hd.NumDescriptors = SRV_HEAP_INIT_SIZE;
    srv_hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    srv_hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    if (FAILED(device_->CreateDescriptorHeap(&srv_hd, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void**>(&srv_heap_)))) {
        return false;
    }
    D3D12_DESCRIPTOR_HEAP_DESC srv_cpu_hd = srv_hd;
    srv_cpu_hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    if (FAILED(device_->CreateDescriptorHeap(&srv_cpu_hd, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void**>(&srv_cpu_heap_)))) {
        return false;
    }
    srv_heap_cap_ = SRV_HEAP_INIT_SIZE;
    srv_inc_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

    create_rtvs();
    {
        const char* e = EngineConfig::get().raw("HYPERORBIT_SCENEHDR");
        if (e != nullptr && e[0] == '1') scene_format_ = DXGI_FORMAT_R16G16B16A16_FLOAT;
    }
    if (!create_scene_rt()) return false;

    for (UINT i = 0; i < FRAME_COUNT; ++i) {
        if (FAILED(device_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(ID3D12CommandAllocator), reinterpret_cast<void**>(&allocators_[i])))) {
            return false;
        }
    }
    if (FAILED(device_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocators_[0], nullptr,
                                         __uuidof(ID3D12GraphicsCommandList), reinterpret_cast<void**>(&cmd_)))) {
        return false;
    }
    cmd_->Close();

    if (FAILED(device_->CreateFence(0, D3D12_FENCE_FLAG_NONE, __uuidof(ID3D12Fence), reinterpret_cast<void**>(&fence_)))) {
        return false;
    }
    fence_event_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);

    {
        // 分步创建：失败时打印是哪一级（排障用；成功路径不加任何输出）
        if (!create_pipeline()) { std::fprintf(stderr, "[Init] create_pipeline failed\n"); return false; }
        if (!create_post_pipeline()) {
            std::fprintf(stderr, "[Init] create_post_pipeline failed (PostConstants=%zu B)\n",
                         sizeof(PostConstants));
            return false;
        }
        if (!create_sprite_pipeline()) { std::fprintf(stderr, "[Init] create_sprite_pipeline failed\n"); return false; }
        if (!create_hold_pipeline()) { std::fprintf(stderr, "[Init] create_hold_pipeline failed\n"); return false; }
        if (!create_instance_upload_buffer()) { std::fprintf(stderr, "[Init] instance upload buffer failed\n"); return false; }
        if (!create_popup_upload_buffer()) { std::fprintf(stderr, "[Init] popup upload buffer failed\n"); return false; }
    }
    {
        const char* e = EngineConfig::get().raw("HYPERORBIT_SPRBATCH");
        sprite_batch_off_ = (e != nullptr && e[0] == '0');
    }
    // 精灵实例化管线失败不致命：draw_sprite_batch 会自动回落到逐条路径
    if (!sprite_batch_off_) create_sprite_inst_pipeline();

    instances_.reserve(inst_cap_);
    return true;
}

void D3D12Renderer::create_rtvs() {
    D3D12_CPU_DESCRIPTOR_HANDLE h = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    for (UINT i = 0; i < FRAME_COUNT; ++i) {
        swapchain_->GetBuffer(i, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&backbuffers_[i]));
        device_->CreateRenderTargetView(backbuffers_[i], nullptr, h);
        h.ptr += rtv_inc_;
    }
}

bool D3D12Renderer::create_scene_rt() {
    if (scene_rt_) { scene_rt_->Release(); scene_rt_ = nullptr; }
    if (frozen_rt_) { frozen_rt_->Release(); frozen_rt_ = nullptr; }
    frozen_valid_ = false;
    frozen_in_src_ = false;
    last_event_cap_ = 0.0;
    if (feedback_rt_) { feedback_rt_->Release(); feedback_rt_ = nullptr; }
    if (half_rt_) { half_rt_->Release(); half_rt_ = nullptr; }
    if (half2_rt_) { half2_rt_->Release(); half2_rt_ = nullptr; }
    if (mb_vel_rt_) { mb_vel_rt_->Release(); mb_vel_rt_ = nullptr; }
    if (bloom_rt_) { bloom_rt_->Release(); bloom_rt_ = nullptr; }
    if (bloom_med_rt_) { bloom_med_rt_->Release(); bloom_med_rt_ = nullptr; }
    if (bloom_lrg_rt_) { bloom_lrg_rt_->Release(); bloom_lrg_rt_ = nullptr; }
    if (bloom_ping_rt_) { bloom_ping_rt_->Release(); bloom_ping_rt_ = nullptr; }
    if (bloom_pong_rt_) { bloom_pong_rt_->Release(); bloom_pong_rt_ = nullptr; }
    bloom_mid_in_srv_ = false;
    if (post_rt_) { post_rt_->Release(); post_rt_ = nullptr; }
    if (grab_rt_) { grab_rt_->Release(); grab_rt_ = nullptr; }
    if (mask_rt_) { mask_rt_->Release(); mask_rt_ = nullptr; }
    if (w1_rt_) { w1_rt_->Release(); w1_rt_ = nullptr; }
    if (w2_rt_) { w2_rt_->Release(); w2_rt_ = nullptr; }
    post_in_srv_ = false;
    half_in_srv_ = false;
    half2_in_srv_ = false;
    mb_vel_in_srv_ = false;
    bloom_in_srv_ = false;
    w1_in_srv_ = false;
    w2_in_srv_ = false;
    scene_rt_cleared_ = false;
    scene_rt_valid_ = false;
    feedback_valid_ = false;

    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    rd.Width = static_cast<UINT64>(std::max(1, width_));
    rd.Height = static_cast<UINT>(std::max(1, height_));
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.Format = scene_format_;
    rd.SampleDesc.Count = 1;
    rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
            D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&scene_rt_)))) {
        return false;
    }

    D3D12_RESOURCE_DESC fd = rd;
    fd.Flags = D3D12_RESOURCE_FLAG_NONE;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &fd,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&feedback_rt_)))) {
        return false;
    }

    D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += static_cast<SIZE_T>(FRAME_COUNT) * rtv_inc_;
    device_->CreateRenderTargetView(scene_rt_, nullptr, rtv);

    // SetFrameRate 冻结帧快照靶（T18）：尺寸/格式必须与后备缓冲完全一致，CopyResource 才合法
    {
        D3D12_RESOURCE_DESC frd = rd;
        frd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        frd.Flags = D3D12_RESOURCE_FLAG_NONE;
        if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &frd,
                D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                __uuidof(ID3D12Resource), reinterpret_cast<void**>(&frozen_rt_)))) {
            return false;
        }
        frozen_in_src_ = false;
        frozen_valid_ = false;
    }

    // 1/FastFilter 分辨率的中间靶（Blur_Movie 的 pass 真的在低分辨率上跑，见 IL）
    D3D12_RESOURCE_DESC hrd = rd;
    hrd.Width = static_cast<UINT64>(std::max(1, width_ / 2));
    hrd.Height = static_cast<UINT>(std::max(1, height_ / 2));
    hrd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;   // post PSO 的 RTV 是 UNORM，这个靶必须同格式
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &hrd,
            D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&half_rt_)))) {
        return false;
    }
    D3D12_CPU_DESCRIPTOR_HANDLE hrtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    hrtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 1) * rtv_inc_;
    device_->CreateRenderTargetView(half_rt_, nullptr, hrtv);

    D3D12_SHADER_RESOURCE_VIEW_DESC srvd{};
    srvd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvd.Texture2D.MipLevels = 1;
    D3D12_SHADER_RESOURCE_VIEW_DESC srvd_scene = srvd;
    srvd_scene.Format = scene_format_;
    create_srv_at(0, scene_rt_, &srvd_scene);
    create_srv_at(1, feedback_rt_, &srvd_scene);

    // Blur_Movie 的低分辨率靶（post 的 t1）
    create_srv_at(HALF_SRV_SLOT, half_rt_, &srvd);

    // 6.686：再开一张同尺寸的"半靶源"。Blur_Movie 的 100 tap 要**读**一张半分辨率图才省带宽：
    //   先 op16 把链上源（SceneColAt 看到的那张）双线性降采样写进这里，movie 支再读它、写 half_rt_，
    //   最后 op15 把 half_rt_ 放大回这一趟的靶 —— 与原版「先 Blit 进 1/ff 临时靶，再在那张小图上糊」一致。
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &hrd,
            D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&half2_rt_)))) {
        return false;
    }
    D3D12_CPU_DESCRIPTOR_HANDLE h2rtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    h2rtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 12) * rtv_inc_;
    device_->CreateRenderTargetView(half2_rt_, nullptr, h2rtv);
    create_srv_at(HALF2_SRV_SLOT, half2_rt_, &srvd);

    // CameraMotionBlur 242x137 膨胀速度图 (R32G32_FLOAT)
    {
        D3D12_RESOURCE_DESC mrd = rd;
        mrd.Width = 242;
        mrd.Height = 137;
        mrd.Format = DXGI_FORMAT_R32G32_FLOAT;
        mrd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &mrd,
                D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
                __uuidof(ID3D12Resource), reinterpret_cast<void**>(&mb_vel_rt_)))) {
            return false;
        }
        mb_vel_in_srv_ = true;
        D3D12_CPU_DESCRIPTOR_HANDLE mvrtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
        mvrtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 13) * rtv_inc_;
        device_->CreateRenderTargetView(mb_vel_rt_, nullptr, mvrtv);
        D3D12_SHADER_RESOURCE_VIEW_DESC msrv = srvd;
        msrv.Format = DXGI_FORMAT_R32G32_FLOAT;
        create_srv_at(MB_VEL_SRV_SLOT, mb_vel_rt_, &msrv);
    }

    // VideoBloom 亮部靶：高固定 198（VideoBloom.cs `num = 198/height`），宽按同比例。
    // 原版这里是两次硬件降采样（w→w/大量 像素平均），我们用一个 bright-pass 里 3×3 盒平均近似。
    bloom_th_ = static_cast<UINT>(std::max<int64_t>(1, static_cast<int64_t>(height_) * 198 / 1080));
    bloom_tw_ = static_cast<UINT>(std::max<int64_t>(1, static_cast<int64_t>(width_) * 198 / 1080));
    D3D12_RESOURCE_DESC brd = rd;
    brd.Width = bloom_tw_;
    brd.Height = bloom_th_;
    // 6.533：A 靶（亮部靶）改 ARGBHalf。真值：VideoBloom.cs 七处 GetTemporary 全传
    //   RenderTextureFormat.ARGBHalf（L123/135/158/196/197/210/221）⇒ DepthBufferBits=0/Bilinear/Clamp，
    //   即原版 A/B/D/C 与模糊靶同格式。我方旧的 R8G8B8A8_UNORM 是「决策项」（详见台账 D1），本轮升真值。
    //   写 A 的趟必须改用 post_pso_half_（post_pso_ 的 RTVFormats[0] 是 UNORM8，格式不匹配会丢 PSO）。
    brd.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &brd,
            D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&bloom_rt_)))) {
        return false;
    }
    D3D12_CPU_DESCRIPTOR_HANDLE brtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    brtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 2) * rtv_inc_;
    device_->CreateRenderTargetView(bloom_rt_, nullptr, brtv);
    D3D12_SHADER_RESOURCE_VIEW_DESC srvd_a = srvd;
    srvd_a.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    create_srv_at(BLOOM_SRV_SLOT, bloom_rt_, &srvd_a);

    // 6.532：VideoBloom 多级合流（B=MediumBloom / D=LargeBloom，均为 w×h）+ 模糊乒乓 P/Q（source W×H）。
    //   6.533：A（bloom_rt_）随真值一并升 R16G16B16A16_FLOAT，至此 A/B/D/P/Q 五张靶格式统一。
    //   1080p 实测增量：B/D 各 352·198·8 B≈0.53 MiB，P/Q 各 1920·1080·8 B≈15.82 MiB ⇒ 合计 ≈32.7 MiB。
    {
        struct BloomChainTarget {
            ID3D12Resource** rt;
            UINT rtv_off;
            UINT srv_slot;
            UINT w, h;
        };
        bloom_pw_ = static_cast<UINT>(std::max(1, width_ / 2));
        bloom_ph_ = static_cast<UINT>(std::max(1, height_ / 2));
        const BloomChainTarget chain[4] = {
            {&bloom_med_rt_,  static_cast<UINT>(FRAME_COUNT + 8),  BLOOM_MED_SRV_SLOT,  bloom_tw_, bloom_th_},
            {&bloom_lrg_rt_,  static_cast<UINT>(FRAME_COUNT + 9),  BLOOM_LRG_SRV_SLOT,  bloom_tw_, bloom_th_},
            {&bloom_ping_rt_, static_cast<UINT>(FRAME_COUNT + 10), BLOOM_PING_SRV_SLOT, bloom_pw_, bloom_ph_},
            {&bloom_pong_rt_, static_cast<UINT>(FRAME_COUNT + 11), BLOOM_PONG_SRV_SLOT, bloom_pw_, bloom_ph_},
        };
        D3D12_SHADER_RESOURCE_VIEW_DESC bsrvd{};
        bsrvd.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
        bsrvd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        bsrvd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        bsrvd.Texture2D.MipLevels = 1;
        for (const BloomChainTarget& t : chain) {
            D3D12_RESOURCE_DESC crd = rd;
            crd.Width = t.w;
            crd.Height = t.h;
            crd.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
            crd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
            if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &crd,
                    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
                    __uuidof(ID3D12Resource), reinterpret_cast<void**>(t.rt)))) {
                return false;
            }
            D3D12_CPU_DESCRIPTOR_HANDLE crtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
            crtv.ptr += static_cast<SIZE_T>(t.rtv_off) * rtv_inc_;
            device_->CreateRenderTargetView(*t.rt, nullptr, crtv);
            create_srv_at(t.srv_slot, *t.rt, &bsrvd);
        }
        // 初始即 SRV 态（与创建状态一致），链内用 bloom_mid_in_srv_ 统一记账
        bloom_mid_in_srv_ = true;
    }

    // 背景装饰层（全分辨率，格式同 scene），post 的 t4
    if (bg_rt_) { bg_rt_->Release(); bg_rt_ = nullptr; }
    bg_in_srv_ = false;
    bg_valid_ = false;   // 6.210：新靶没有可信的累积内容
    D3D12_RESOURCE_DESC grd = rd;
    grd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &grd,
            D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&bg_rt_)))) {
        return false;
    }
    D3D12_CPU_DESCRIPTOR_HANDLE grtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    grtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 3) * rtv_inc_;
    device_->CreateRenderTargetView(bg_rt_, nullptr, grtv);
    create_srv_at(BG_SRV_SLOT, bg_rt_, &srvd_scene);

    // 6.176：两段后处理的中间靶（全屏，与 post PSO 的 RTV 同格式）
    D3D12_RESOURCE_DESC prd = rd;
    prd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    prd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &prd,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&post_rt_)))) {
        return false;
    }
    post_in_srv_ = true;
    D3D12_CPU_DESCRIPTOR_HANDLE prtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    prtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 4) * rtv_inc_;
    device_->CreateRenderTargetView(post_rt_, nullptr, prtv);
    create_srv_at(POST_SRV_SLOT, post_rt_, &srvd);

    // 路径2 上游工作靶乒乓对（全屏 R8G8B8A8_UNORM，格式同 post_rt_）。
    //   初始 SRV 态；B/C 组 Blit 链写靶前由 render.inl 屏障切到 RENDER_TARGET。
    D3D12_RESOURCE_DESC wrd = rd;
    wrd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    wrd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    for (int wi = 0; wi < 2; ++wi) {
        ID3D12Resource** w = (wi == 0) ? &w1_rt_ : &w2_rt_;
        UINT rtv_off = static_cast<UINT>(FRAME_COUNT + 6 + wi);
        UINT srv_slot = (wi == 0) ? WORK1_SRV_SLOT : WORK2_SRV_SLOT;
        bool* w_in_srv = (wi == 0) ? &w1_in_srv_ : &w2_in_srv_;
        if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &wrd,
                D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
                __uuidof(ID3D12Resource), reinterpret_cast<void**>(w)))) {
            return false;
        }
        *w_in_srv = true;
        D3D12_CPU_DESCRIPTOR_HANDLE wrtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
        wrtv.ptr += static_cast<SIZE_T>(rtv_off) * rtv_inc_;
        device_->CreateRenderTargetView(*w, nullptr, wrtv);
        create_srv_at(srv_slot, *w, &srvd);
    }

    D3D12_RESOURCE_DESC grab_d = rd;
    grab_d.Flags = D3D12_RESOURCE_FLAG_NONE;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &grab_d,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&grab_rt_)))) {
        return false;
    }
    create_srv_at(GRAB_SRV_SLOT, grab_rt_, &srvd_scene);

    D3D12_RESOURCE_DESC mrd = rd;
    mrd.Format = DXGI_FORMAT_R8_UNORM;
    mrd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &mrd,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&mask_rt_)))) {
        return false;
    }
    D3D12_CPU_DESCRIPTOR_HANDLE mrtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    mrtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 5) * rtv_inc_;
    device_->CreateRenderTargetView(mask_rt_, nullptr, mrtv);
    D3D12_SHADER_RESOURCE_VIEW_DESC msrvd = srvd;
    msrvd.Format = DXGI_FORMAT_R8_UNORM;
    create_srv_at(MASK_SRV_SLOT, mask_rt_, &msrvd);
    return true;
}

bool D3D12Renderer::create_pipeline() {
    D3D12_ROOT_PARAMETER params[9]{};
    // Param 0: 8 x 32-bit Root Constants at b0
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[0].Constants.ShaderRegister = 0;
    params[0].Constants.RegisterSpace = 0;
    params[0].Constants.Num32BitValues = sizeof(FrameConstants) / 4;
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    // Param 1: Root SRV at t0 (StructuredBuffer<InstanceData>)
    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    params[1].Descriptor.ShaderRegister = 0;
    params[1].Descriptor.RegisterSpace = 0;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

    // Param 2: 砖块纹理 tile_unlit（t1），只有像素阶段用到
    D3D12_DESCRIPTOR_RANGE tile_range{};
    tile_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    tile_range.NumDescriptors = 2;   // t1 = 砖面贴图，t2 = perlin 大尺度明暗
    tile_range.BaseShaderRegister = 1;
    tile_range.RegisterSpace = 0;
    tile_range.OffsetInDescriptorsFromTableStart = 0;
    params[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[2].DescriptorTable.NumDescriptorRanges = 1;
    params[2].DescriptorTable.pDescriptorRanges = &tile_range;
    params[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    // Param 3: Root SRV at t3 —— 实例槽位表（StructuredBuffer<uint>，只有顶点阶段用）
    params[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    params[3].Descriptor.ShaderRegister = 3;
    params[3].Descriptor.RegisterSpace = 0;
    params[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

    // Param 4: Root SRV at t4 —— 轨道色波的颜色表（StructuredBuffer<float4>）
    params[4].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    params[4].Descriptor.ShaderRegister = 4;
    params[4].Descriptor.RegisterSpace = 0;
    params[4].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

    // Param 5: b1 根常量 —— gPulseLen/gSlotBase/tex_inv/tex_ratio/gBaseDimX/gBaseDimY (6.721)
    params[5].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[5].Constants.ShaderRegister = 1;
    params[5].Constants.RegisterSpace = 0;
    params[5].Constants.Num32BitValues = 6;
    // b1 原来只有 VS 用（色波查表的 pulseLen/slotBase）；ChangeTrack 的 trackTexture
    // 需要 PS 也能读到砖面贴图的重复尺度与宽高比，所以可见性放到 ALL。
    params[5].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    // Param 6: t5 —— 非 Standard 风格的砖面贴图 tex_floorTileNone（=原版 square，2×2 纯白）
    // SRC: scrFloor.cs:1613 `texture2D = style == Standard ? tex_floorTileDefault : tex_floorTileNone`
    // t3/t4 已被根 SRV（实例槽位表 / 色波色表）占用，所以单独开 t5 + 独立描述符表。
    D3D12_DESCRIPTOR_RANGE tilenone_range{};
    tilenone_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    tilenone_range.NumDescriptors = 1;
    tilenone_range.BaseShaderRegister = 5;
    tilenone_range.RegisterSpace = 0;
    tilenone_range.OffsetInDescriptorsFromTableStart = 0;
    params[6].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[6].DescriptorTable.NumDescriptorRanges = 1;
    params[6].DescriptorTable.pDescriptorRanges = &tilenone_range;
    params[6].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    // Param 7: t6 —— Gems 轨道风格的整砖 sprite 贴图 gc.tex_gem（gem_floorMesh.png 511×512）
    // SRC: scrFloor.cs:1608-1613（style==Gems ⇒ _TileTex = tex_gem、_isSprite = 1）
    D3D12_DESCRIPTOR_RANGE gem_range{};
    gem_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    gem_range.NumDescriptors = 1;
    gem_range.BaseShaderRegister = 6;
    gem_range.RegisterSpace = 0;
    gem_range.OffsetInDescriptorsFromTableStart = 0;
    params[7].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[7].DescriptorTable.NumDescriptorRanges = 1;
    params[7].DescriptorTable.pDescriptorRanges = &gem_range;
    params[7].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    // Param 8: t7 —— HUD 预烘焙字体图集（Lucida Console 13pt）
    D3D12_DESCRIPTOR_RANGE hud_font_range{};
    hud_font_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    hud_font_range.NumDescriptors = 1;
    hud_font_range.BaseShaderRegister = 7;
    hud_font_range.RegisterSpace = 0;
    hud_font_range.OffsetInDescriptorsFromTableStart = 0;
    params[8].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[8].DescriptorTable.NumDescriptorRanges = 1;
    params[8].DescriptorTable.pDescriptorRanges = &hud_font_range;
    params[8].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_STATIC_SAMPLER_DESC tile_samp{};
    tile_samp.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    tile_samp.AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    tile_samp.AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    tile_samp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    tile_samp.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    tile_samp.MaxLOD = D3D12_FLOAT32_MAX;
    tile_samp.ShaderRegister = 0;
    tile_samp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    // s1 = HUD 字体线性钳位采样器
    D3D12_STATIC_SAMPLER_DESC hud_font_samp = tile_samp;
    hud_font_samp.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    hud_font_samp.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    hud_font_samp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    hud_font_samp.ShaderRegister = 1;

    // 6.488：s3 = 砖面 point-wrap 采样器（TILESAMP_POINT 开关用，判「我方略糊」来源）
    D3D12_STATIC_SAMPLER_DESC tile_samp_pt = tile_samp;
    tile_samp_pt.Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
    tile_samp_pt.ShaderRegister = 3;
    D3D12_STATIC_SAMPLER_DESC floor_samps[3] = { tile_samp, hud_font_samp, tile_samp_pt };

    D3D12_ROOT_SIGNATURE_DESC rsd{};
    rsd.NumParameters = 9;
    rsd.pParameters = params;
    rsd.NumStaticSamplers = 3;
    rsd.pStaticSamplers = floor_samps;
    rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    ID3DBlob* sig_blob = nullptr;
    ID3DBlob* err_blob = nullptr;
    if (FAILED(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "RS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    HRESULT hr = device_->CreateRootSignature(0, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                              __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&root_sig_));
    sig_blob->Release();
    if (FAILED(hr)) return false;

    ID3DBlob* vs_blob = nullptr;
    ID3DBlob* ps_blob = nullptr;
    // 砖面 Standard 参数：把 SHADER_SRC 里的 #define STD_SHADOW_A / STD_SHEEN 替换成环境变量值
    // （HYPERORBIT_STD_SHADOW / HYPERORBIT_STD_SHEEN），未设置则用默认 0.45 / 0.0。
    std::string floor_src = SHADER_SRC;
    {
        auto subst = [&](const char* key, const char* env, const char* dflt) {
            const char* ev = EngineConfig::get().raw(env);
            char buf[64];
            std::snprintf(buf, sizeof buf, "#define %s %s", key, ev ? ev : dflt);
            char from[64];
            std::snprintf(from, sizeof from, "#define %s %s", key, dflt);
            size_t p = floor_src.find(from);
            if (p != std::string::npos) floor_src.replace(p, std::strlen(from), buf);
        };
        subst("STD_SHADOW_A", "HYPERORBIT_STD_SHADOW", "0.0");
        subst("STD_SHEEN", "HYPERORBIT_STD_SHEEN", "0.0");
        subst("UV2OFF_ON", "HYPERORBIT_UV2OFF", "1");   // 6.483: 0 = 关掉逐砖随机 uv 相位
        subst("TILELOD_ON", "HYPERORBIT_TILELOD", "0"); // 6.484: 1 = 砖面贴图用解析 LOD
        subst("TILEUV_K", "HYPERORBIT_TILEUV", "1.0");  // 6.485: 砖面贴图 uv 标度
        subst("PERLUV_ON", "HYPERORBIT_PERLUV", "0");   // 6.485: 1 = perlin uv 直接用 uvT
    subst("TILESAMP_POINT", "HYPERORBIT_TILESAMP", "0");  // 6.488: 1 = 砖面 point-wrap 采样
    subst("PERL_DIV", "HYPERORBIT_PERLDIV", "0.24");  // 6.489: perlin uv 分母（0.36 = uv1/_PerlinScale 真值）
    }
    if (FAILED(compile_shader_cached("floor", floor_src.c_str(), floor_src.size(), "VSMain", "vs_5_1", nullptr, 0, &vs_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "VS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    if (FAILED(compile_shader_cached("floor", floor_src.c_str(), floor_src.size(), "PSMain", "ps_5_1", nullptr, 0, &ps_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "PS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        vs_blob->Release();
        return false;
    }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_desc{};
    pso_desc.pRootSignature = root_sig_;
    pso_desc.VS = {vs_blob->GetBufferPointer(), vs_blob->GetBufferSize()};
    pso_desc.PS = {ps_blob->GetBufferPointer(), ps_blob->GetBufferSize()};
    pso_desc.BlendState.AlphaToCoverageEnable = FALSE;
    pso_desc.BlendState.IndependentBlendEnable = FALSE;
    pso_desc.BlendState.RenderTarget[0].BlendEnable = TRUE;
    pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
    pso_desc.BlendState.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
    pso_desc.BlendState.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
    pso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pso_desc.SampleMask = UINT_MAX;
    pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso_desc.RasterizerState.DepthClipEnable = TRUE;
    pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso_desc.NumRenderTargets = 1;
    pso_desc.RTVFormats[0] = scene_format_;   // 场景靶：原版 ARGBHalf
    pso_desc.SampleDesc.Count = 1;

    hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&pso_));
    vs_blob->Release();
    ps_blob->Release();
    if (FAILED(hr)) {
        std::fprintf(stderr, "[Init] tile PSO failed hr=0x%08lX\n", static_cast<unsigned long>(hr));
        return false;
    }
    {
        ID3DBlob* fvs = nullptr;
        ID3DBlob* fps = nullptr;
        if (SUCCEEDED(compile_shader_cached("floor", floor_src.c_str(), floor_src.size(), "VSMainFar", "vs_5_1", nullptr, 0, &fvs, &err_blob)) &&
            SUCCEEDED(compile_shader_cached("floor", floor_src.c_str(), floor_src.size(), "PSMainFar", "ps_5_1", nullptr, 0, &fps, &err_blob))) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC fd = pso_desc;
            fd.VS = {fvs->GetBufferPointer(), fvs->GetBufferSize()};
            fd.PS = {fps->GetBufferPointer(), fps->GetBufferSize()};
            device_->CreateGraphicsPipelineState(&fd, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&pso_far_));
            fd.BlendState.RenderTarget[0].BlendEnable = FALSE;
            device_->CreateGraphicsPipelineState(&fd, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&pso_far_opaque_));
        } else if (err_blob) {
            std::fprintf(stderr, "[Init] floor_far shader error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer()));
            err_blob->Release();
            err_blob = nullptr;
        }
        if (fvs) fvs->Release();
        if (fps) fps->Release();
    }
    return true;
}

bool D3D12Renderer::create_post_pipeline() {
    // 四个 SRV：t0 = scene，t1 = Blur_Movie 低分辨率靶，t2 = Noise_TV_3 的噪点贴图，
    // t3 = VideoBloom 亮部靶（352×198）
    D3D12_DESCRIPTOR_RANGE ranges[22]{};   // 6.752：追加 t33 = NOISE2_SRV_SLOT
    ranges[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[0].NumDescriptors = 1;
    ranges[0].BaseShaderRegister = 0;      // t0 = scene
    ranges[0].RegisterSpace = 0;
    ranges[0].OffsetInDescriptorsFromTableStart = 0;
    ranges[1].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[1].NumDescriptors = 1;
    ranges[1].BaseShaderRegister = 1;      // t1 = Blur_Movie 低分辨率靶
    ranges[1].RegisterSpace = 0;
    ranges[1].OffsetInDescriptorsFromTableStart = HALF_SRV_SLOT;
    ranges[2].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[2].NumDescriptors = 1;
    ranges[2].BaseShaderRegister = 2;      // t2 = Noise_TV_3 噪点贴图
    ranges[2].RegisterSpace = 0;
    ranges[2].OffsetInDescriptorsFromTableStart = NOISE_SRV_SLOT;
    ranges[3].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[3].NumDescriptors = 1;
    ranges[3].BaseShaderRegister = 3;      // t3 = VideoBloom 亮部靶
    ranges[3].RegisterSpace = 0;
    ranges[3].OffsetInDescriptorsFromTableStart = BLOOM_SRV_SLOT;
    ranges[4].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[4].NumDescriptors = 1;
    ranges[4].BaseShaderRegister = 4;      // t4 = 背景装饰层（6.89）
    ranges[4].RegisterSpace = 0;
    ranges[4].OffsetInDescriptorsFromTableStart = BG_SRV_SLOT;
    ranges[5].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[5].NumDescriptors = 1;
    ranges[5].BaseShaderRegister = 5;      // t5 = 两段后处理的中间靶（6.176）
    ranges[5].RegisterSpace = 0;
    ranges[5].OffsetInDescriptorsFromTableStart = POST_SRV_SLOT;

    // 6.362：t6 = Blizzard 的雪花贴图（原版 _MainTex2）。追加在第 7 个 range 上，
    //   post 的表句柄仍然只绑 srv_heap 起点，槽位偏移由这个 range 自己带（堆尾 SNOW_SRV_SLOT），
    //   所以 grab/mask 等已有槽位与所有既有 post 绘制调用一字不改。
    ranges[6].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[6].NumDescriptors = 1;
    ranges[6].BaseShaderRegister = 6;      // t6 = CameraFilterPack_Blizzard1
    ranges[6].RegisterSpace = 0;
    ranges[6].OffsetInDescriptorsFromTableStart = SNOW_SRV_SLOT;
    // 6.364：t7 = Rain 的雨贴图（原版 Texture2）。同法追加，槽位走堆尾 RAIN_SRV_SLOT。
    ranges[7].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[7].NumDescriptors = 1;
    ranges[7].BaseShaderRegister = 7;      // t7 = CameraFilterPack_Atmosphere_Rain_FX
    ranges[7].RegisterSpace = 0;
    ranges[7].OffsetInDescriptorsFromTableStart = RAIN_SRV_SLOT;
    // 6.370：t8 = Static(Noise_TV) 的雪花贴图（256×256 白噪）。同法追加，槽位走堆尾。
    ranges[8].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[8].NumDescriptors = 1;
    ranges[8].BaseShaderRegister = 8;      // t8 = Static 雪花贴图
    ranges[8].RegisterSpace = 0;
    ranges[8].OffsetInDescriptorsFromTableStart = STATIC_NOISE_SRV_SLOT;

    // 6.372：t9 / t10 = Real_VHS 的两张胶片贴图（2048×2048）。同法追加。
    ranges[9].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[9].NumDescriptors = 1;
    ranges[9].BaseShaderRegister = 9;      // t9 = CameraFilterPack_VHS1
    ranges[9].RegisterSpace = 0;
    ranges[9].OffsetInDescriptorsFromTableStart = VHS1_SRV_SLOT;

    ranges[10].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[10].NumDescriptors = 1;
    ranges[10].BaseShaderRegister = 10;    // t10 = CameraFilterPack_VHS2
    ranges[10].RegisterSpace = 0;
    ranges[10].OffsetInDescriptorsFromTableStart = VHS2_SRV_SLOT;

    // 6.447：t11 = Fly_Vision 的偏移图（512×512，原版 Resources.Load("CameraFilterPack_Fly_VisionFX")）
    ranges[11].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[11].NumDescriptors = 1;
    ranges[11].BaseShaderRegister = 11;
    ranges[11].RegisterSpace = 0;
    ranges[11].OffsetInDescriptorsFromTableStart = FLY_SRV_SLOT;

    // 路径2：t12/t13 = 上游工作靶乒乓对（W1/W2）。B/C 组 Blit 链从上游靶邻域取样。
    ranges[12].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[12].NumDescriptors = 1;
    ranges[12].BaseShaderRegister = 12;
    ranges[12].RegisterSpace = 0;
    ranges[12].OffsetInDescriptorsFromTableStart = WORK1_SRV_SLOT;
    ranges[13].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[13].NumDescriptors = 1;
    ranges[13].BaseShaderRegister = 13;
    ranges[13].RegisterSpace = 0;
    ranges[13].OffsetInDescriptorsFromTableStart = WORK2_SRV_SLOT;
    ranges[14].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[14].NumDescriptors = GEN_TEX_COUNT;
    ranges[14].BaseShaderRegister = 14;
    ranges[14].RegisterSpace = 0;
    ranges[14].OffsetInDescriptorsFromTableStart = GEN_TEX_SRV_BASE;

    // 6.532：t27..t30 = VideoBloom 多级合流的三源合流靶 + 模糊乒乓对。
    //   全部单槽 range、各自带堆内偏移，既有 t0..t26 的 range 一字不动。
    ranges[15].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[15].NumDescriptors = 1;
    ranges[15].BaseShaderRegister = 27;    // t27 = B（MediumBloom，w×h）
    ranges[15].RegisterSpace = 0;
    ranges[15].OffsetInDescriptorsFromTableStart = BLOOM_MED_SRV_SLOT;
    ranges[16].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[16].NumDescriptors = 1;
    ranges[16].BaseShaderRegister = 28;    // t28 = D（LargeBloom，w×h）
    ranges[16].RegisterSpace = 0;
    ranges[16].OffsetInDescriptorsFromTableStart = BLOOM_LRG_SRV_SLOT;
    ranges[17].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[17].NumDescriptors = 1;
    ranges[17].BaseShaderRegister = 29;    // t29 = 乒乓 A
    ranges[17].RegisterSpace = 0;
    ranges[17].OffsetInDescriptorsFromTableStart = BLOOM_PING_SRV_SLOT;
    ranges[18].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[18].NumDescriptors = 1;
    ranges[18].BaseShaderRegister = 30;    // t30 = 乒乓 B
    ranges[18].RegisterSpace = 0;
    ranges[18].OffsetInDescriptorsFromTableStart = BLOOM_PONG_SRV_SLOT;

    // 6.686：t31 = Blur_Movie 的"降采样源"半靶（HALF2_SRV_SLOT）。单槽 range，既有 19 个 range 一字不动。
    ranges[19].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[19].NumDescriptors = 1;
    ranges[19].BaseShaderRegister = 31;    // t31 = half2（Blur_Movie 的 100 tap 读它）
    ranges[19].RegisterSpace = 0;
    ranges[19].OffsetInDescriptorsFromTableStart = HALF2_SRV_SLOT;

    ranges[20].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[20].NumDescriptors = 1;
    ranges[20].BaseShaderRegister = 32;    // t32 = mb_vel (242x137 R32G32_FLOAT)
    ranges[20].RegisterSpace = 0;
    ranges[20].OffsetInDescriptorsFromTableStart = MB_VEL_SRV_SLOT;
    // 6.752：t33 = Noise_TV_2 的噪点贴图（CameraFilterPack_TV_Noise2）
    ranges[21].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[21].NumDescriptors = 1;
    ranges[21].BaseShaderRegister = 33;    // t33 = Noise_TV_2 噪点贴图
    ranges[21].RegisterSpace = 0;
    ranges[21].OffsetInDescriptorsFromTableStart = NOISE2_SRV_SLOT;

    D3D12_ROOT_PARAMETER params[2]{};
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    params[0].Descriptor.ShaderRegister = 0;
    params[0].Descriptor.RegisterSpace = 0;
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable.NumDescriptorRanges = 22;
    params[1].DescriptorTable.pDescriptorRanges = ranges;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_STATIC_SAMPLER_DESC samp[4]{};
    samp[0].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    samp[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp[0].ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    samp[0].MaxLOD = D3D12_FLOAT32_MAX;
    samp[0].ShaderRegister = 0;
    samp[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    // 噪点贴图要平铺（原版 Texture2D wrapMode = Repeat）
    samp[1] = samp[0];
    samp[1].AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp[1].AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp[1].AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp[1].ShaderRegister = 1;
    // 6.447：Fly_Vision 的偏移图是 Repeat 采样（Unity 贴图 wrapMode 默认 Repeat）
    samp[2] = samp[1];
    samp[2].ShaderRegister = 2;
    // 6.756：原版纸贴图 m_FilterMode=1 (Bilinear) 在 D3D 对应 MIN_MAG_LINEAR_MIP_POINT（纹理内双线性、mip 级点选）+ Repeat
    samp[3] = samp[1];
    samp[3].Filter = D3D12_FILTER_MIN_MAG_LINEAR_MIP_POINT;
    samp[3].ShaderRegister = 3;

    D3D12_ROOT_SIGNATURE_DESC rsd{};
    rsd.NumParameters = 2;
    rsd.pParameters = params;
    rsd.NumStaticSamplers = 4;
    rsd.pStaticSamplers = samp;
    rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    ID3DBlob* sig_blob = nullptr;
    ID3DBlob* err_blob = nullptr;
    if (FAILED(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "PostRS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    HRESULT hr = device_->CreateRootSignature(0, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                              __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&post_root_sig_));
    sig_blob->Release();
    if (FAILED(hr)) return false;

    ID3DBlob* vs_blob = nullptr;
    if (FAILED(compile_shader_cached("post", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostVS", "vs_5_1", nullptr, 0, &vs_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "PostVS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_desc{};
    pso_desc.pRootSignature = post_root_sig_;
    pso_desc.VS = {vs_blob->GetBufferPointer(), vs_blob->GetBufferSize()};
    pso_desc.PS = {POST_PS_DXBC, POST_PS_DXBC_SIZE};
    pso_desc.BlendState.RenderTarget[0].BlendEnable = FALSE;
    pso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pso_desc.SampleMask = UINT_MAX;
    pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso_desc.NumRenderTargets = 1;
    pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    pso_desc.SampleDesc.Count = 1;

    hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_pso_));
    if (FAILED(hr)) { vs_blob->Release(); return false; }

    // 6.532：bloom 模糊链专用 PSO —— 与 post_pso_ 同根签名/shader/光栅状态，只有 RTV 格式不同
    //   （B/D/P/Q 都是 R16G16B16A16_FLOAT，post_pso_ 的 RTV 是 UNORM，不能通用）。
    //   ⚠ 必须在 vs_blob->Release() **之前**建：pso_desc.VS 用的是 blob 内存指针，
    //   释放后再用就是悬垂指针（实测表现 = 随机 E_FAIL 0x80004005，约 50% 概率）。
    pso_desc.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
    hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_pso_half_));
    if (FAILED(hr)) {
        vs_blob->Release();
        std::fprintf(stderr, "[Init] bloom chain PSO(half) failed hr=0x%08lX\n", static_cast<unsigned long>(hr));
        return false;
    }
    {
        static constexpr UINT kPostOptFlags = (1u << 15) | (1u << 1); // D3DCOMPILE_OPTIMIZATION_LEVEL3 | IEEE_STRICTNESS
        static constexpr UINT kPostExactFlags = (1u << 2) | (1u << 1); // D3DCOMPILE_SKIP_OPTIMIZATION | IEEE_STRICTNESS
        static constexpr UINT kPostOdNoGis = (1u << 2);  // D3DCOMPILE_SKIP_OPTIMIZATION (exact match to embed_shaders.py PostPS)
        ID3DBlob* pb = nullptr; ID3DBlob* eb = nullptr;
        if (SUCCEEDED(compile_shader_cached("post_bloom_blur", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostBloomBlurPS", "ps_5_1", nullptr, kPostOptFlags, &pb, &eb))) {
            pso_desc.PS = {pb->GetBufferPointer(), pb->GetBufferSize()};
            pso_desc.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
            device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_bloom_blur_pso_));
            pb->Release();
        } else if (eb) { eb->Release(); }
        pb = nullptr; eb = nullptr;
        if (SUCCEEDED(compile_shader_cached("post_fast_tail", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostFastTailPS", "ps_5_1", nullptr, kPostOptFlags, &pb, &eb))) {
            pso_desc.PS = {pb->GetBufferPointer(), pb->GetBufferSize()};
            pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
            device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_fast_tail_pso_));
            pb->Release();
        } else if (eb) { eb->Release(); }
        pb = nullptr; eb = nullptr;
        if (SUCCEEDED(compile_shader_cached("post_bloom_bright", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostBloomBrightPS", "ps_5_1", nullptr, kPostOptFlags, &pb, &eb))) {
            pso_desc.PS = {pb->GetBufferPointer(), pb->GetBufferSize()};
            pso_desc.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
            device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_bloom_bright_pso_));
            pb->Release();
        } else if (eb) { eb->Release(); }
        pb = nullptr; eb = nullptr;
        if (SUCCEEDED(compile_shader_cached("post_bloom_combine", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostBloomCombinePS", "ps_5_1", nullptr, kPostOptFlags, &pb, &eb))) {
            pso_desc.PS = {pb->GetBufferPointer(), pb->GetBufferSize()};
            pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
            device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_bloom_combine_pso_));
            pb->Release();
        } else if (eb) { eb->Release(); }
        pb = nullptr; eb = nullptr;
        if (SUCCEEDED(compile_shader_cached("post_mb_vel", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostMbVelPS", "ps_5_1", nullptr, kPostOdNoGis, &pb, &eb))) {
            pso_desc.PS = {pb->GetBufferPointer(), pb->GetBufferSize()};
            pso_desc.RTVFormats[0] = DXGI_FORMAT_R32G32_FLOAT;
            device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_mb_vel_pso_));
            pb->Release();
        } else if (eb) { eb->Release(); }
        pb = nullptr; eb = nullptr;
        if (SUCCEEDED(compile_shader_cached("post_mb", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostMotionBlurPS", "ps_5_1", nullptr, kPostOdNoGis, &pb, &eb))) {
            pso_desc.PS = {pb->GetBufferPointer(), pb->GetBufferSize()};
            pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
            device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_mb_pso_));
            pb->Release();
        } else if (eb) { eb->Release(); }
        pb = nullptr; eb = nullptr;
        static const bool kSingleO3 = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_SINGLE_O3");
            return s != nullptr && std::atoi(s) != 0;
        }();
        const UINT single_flags = kSingleO3 ? kPostOptFlags : kPostExactFlags;
        if (SUCCEEDED(compile_shader_cached("post_single", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostSingleFilterPS", "ps_5_1", nullptr, single_flags, &pb, &eb))) {
            pso_desc.PS = {pb->GetBufferPointer(), pb->GetBufferSize()};
            pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
            device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_single_pso_));
            pb->Release();
        } else if (eb) { eb->Release(); }
        pb = nullptr; eb = nullptr;
        if (SUCCEEDED(compile_shader_cached("post_blur_blurry", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostBlurBlurryPS", "ps_5_1", nullptr, kPostOptFlags, &pb, &eb))) {
            pso_desc.PS = {pb->GetBufferPointer(), pb->GetBufferSize()};
            pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
            device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_blur_blurry_pso_));
            pb->Release();
        } else if (eb) { eb->Release(); }
        pb = nullptr; eb = nullptr;
        if (SUCCEEDED(compile_shader_cached("post_blur_gauss", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostBlurGaussPS", "ps_5_1", nullptr, kPostOptFlags, &pb, &eb))) {
            pso_desc.PS = {pb->GetBufferPointer(), pb->GetBufferSize()};
            pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
            device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_blur_gauss_pso_));
            pb->Release();
        } else if (eb) { eb->Release(); }
        pb = nullptr; eb = nullptr;
        if (SUCCEEDED(compile_shader_cached("post_blur_focus", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostBlurFocusPS", "ps_5_1", nullptr, kPostOptFlags, &pb, &eb))) {
            pso_desc.PS = {pb->GetBufferPointer(), pb->GetBufferSize()};
            pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
            device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_blur_focus_pso_));
            pb->Release();
        } else if (eb) { eb->Release(); }
        pb = nullptr; eb = nullptr;
        if (SUCCEEDED(compile_shader_cached("post_vhs", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostVhsPS", "ps_5_1", nullptr, kPostExactFlags, &pb, &eb))) {
            pso_desc.PS = {pb->GetBufferPointer(), pb->GetBufferSize()};
            pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
            device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_vhs_pso_));
            pb->Release();
        } else if (eb) { eb->Release(); }
        pb = nullptr; eb = nullptr;
        if (EngineConfig::get().raw("HYPERORBIT_MOVIEOFF") == nullptr &&
            SUCCEEDED(compile_shader_cached("post_movie", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostMoviePS", "ps_5_1", nullptr, kPostOptFlags, &pb, &eb))) {
            pso_desc.PS = {pb->GetBufferPointer(), pb->GetBufferSize()};
            pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
            device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_movie_pso_));
            pb->Release();
        } else if (eb) { eb->Release(); }
    }
    vs_blob->Release();

    // 6.378：RgbClamp 的 9 个 float 越过旧 512 B 槽 ⇒ 步长放宽到 1024 B（uint 常量见 POST_CB_BYTES）
    static_assert(sizeof(PostConstants) <= POST_CB_BYTES, "PostConstants exceeds CBV slot");
    if (!post_cb_upload_) {
        if (!ensure_post_cb_capacity(kPostCbSlots)) return false;
    }
    return true;
}

bool D3D12Renderer::ensure_post_cb_capacity(size_t need_slots) {
    if (post_cb_upload_ && post_cb_mapped_ && need_slots <= post_cb_cap_) return true;
    const size_t old_cap = post_cb_cap_;
    size_t new_cap = (old_cap > 0) ? old_cap : static_cast<size_t>(kPostCbSlots);
    while (new_cap < need_slots) new_cap *= 2;
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = static_cast<UINT64>(FRAME_COUNT) * new_cap * POST_CB_BYTES;
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ID3D12Resource* new_buf = nullptr;
    uint8_t* new_mapped = nullptr;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&new_buf)))) {
        return false;
    }
    D3D12_RANGE rr{0, 0};
    if (FAILED(new_buf->Map(0, &rr, reinterpret_cast<void**>(&new_mapped))) || !new_mapped) {
        new_buf->Release();
        return false;
    }
    if (post_cb_upload_ && post_cb_mapped_ && old_cap > 0) {
        const size_t cur_off_old = static_cast<size_t>(cur_frame_idx_) * old_cap * POST_CB_BYTES;
        const size_t cur_off_new = static_cast<size_t>(cur_frame_idx_) * new_cap * POST_CB_BYTES;
        std::memcpy(new_mapped + cur_off_new, post_cb_mapped_ + cur_off_old, old_cap * POST_CB_BYTES);
        retire_upload(post_cb_upload_);
        post_cb_mapped_ = nullptr;
    }
    post_cb_upload_ = new_buf;
    post_cb_mapped_ = new_mapped;
    post_cb_cap_ = new_cap;
    return true;
}

bool D3D12Renderer::create_sprite_pipeline() {
    D3D12_DESCRIPTOR_RANGE range{};
    range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    range.NumDescriptors = 1;
    range.BaseShaderRegister = 0;

    D3D12_ROOT_PARAMETER params[2]{};
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[0].Constants.ShaderRegister = 0;
    params[0].Constants.Num32BitValues = sizeof(SpriteConstants) / 4;
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable.NumDescriptorRanges = 1;
    params[1].DescriptorTable.pDescriptorRanges = &range;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_STATIC_SAMPLER_DESC samp[3]{};
    const bool use_mip = is_deco_mip_on();
    samp[0].Filter = use_mip ? D3D12_FILTER_ANISOTROPIC : D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    samp[0].MaxAnisotropy = use_mip ? 4 : 1;
    samp[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp[0].ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    samp[0].MaxLOD = D3D12_FLOAT32_MAX;
    samp[0].ShaderRegister = 0;
    samp[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    samp[1] = samp[0];
    samp[1].Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
    samp[1].MaxAnisotropy = 1;
    samp[1].ShaderRegister = 1;
    // 6.447：Fly_Vision 的偏移图是 Repeat 采样（Unity 贴图 wrapMode 默认 Repeat）
    samp[2] = samp[1];
    samp[2].ShaderRegister = 2;

    const D3D_SHADER_MACRO spr_macros[] = {
        { "USE_HW_MIP", use_mip ? "1" : "0" },
        { nullptr, nullptr }
    };

    D3D12_ROOT_SIGNATURE_DESC rsd{};
    rsd.NumParameters = 2;
    rsd.pParameters = params;
    rsd.NumStaticSamplers = 3;
    rsd.pStaticSamplers = samp;
    rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    ID3DBlob* sig_blob = nullptr;
    ID3DBlob* err_blob = nullptr;
    if (FAILED(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "SpriteRS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    HRESULT hr = device_->CreateRootSignature(0, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                              __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&sprite_root_sig_));
    sig_blob->Release();
    if (FAILED(hr)) return false;

    ID3DBlob* vs_blob = nullptr;
    ID3DBlob* ps_blob = nullptr;
    if (FAILED(compile_shader_cached("sprite", SPRITE_SHADER_SRC, std::strlen(SPRITE_SHADER_SRC), "SpriteVS", "vs_5_1", spr_macros, 0, &vs_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "SpriteVS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    if (FAILED(compile_shader_cached("sprite", SPRITE_SHADER_SRC, std::strlen(SPRITE_SHADER_SRC), "SpritePS", "ps_5_1", spr_macros, 0, &ps_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "SpritePS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        vs_blob->Release();
        return false;
    }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_desc{};
    pso_desc.pRootSignature = sprite_root_sig_;
    pso_desc.VS = {vs_blob->GetBufferPointer(), vs_blob->GetBufferSize()};
    pso_desc.PS = {ps_blob->GetBufferPointer(), ps_blob->GetBufferSize()};
    pso_desc.BlendState.RenderTarget[0].BlendEnable = TRUE;
    pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
    pso_desc.BlendState.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
    pso_desc.BlendState.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
    pso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pso_desc.SampleMask = UINT_MAX;
    pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso_desc.NumRenderTargets = 1;
    pso_desc.RTVFormats[0] = scene_format_;   // 场景靶
    pso_desc.SampleDesc.Count = 1;

    hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_pso_alpha_));
    if (SUCCEEDED(hr)) {
        ID3DBlob* pps_blob = nullptr;
        if (SUCCEEDED(compile_shader_cached("sprite_point", SPRITE_SHADER_SRC, std::strlen(SPRITE_SHADER_SRC), "SpritePSPoint", "ps_5_1", nullptr, 0, &pps_blob, &err_blob))) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_pt = pso_desc;
            pso_pt.PS = {pps_blob->GetBufferPointer(), pps_blob->GetBufferSize()};
            device_->CreateGraphicsPipelineState(&pso_pt, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_pso_alpha_point_));
            pps_blob->Release();
        } else if (err_blob) {
            err_blob->Release();
            err_blob = nullptr;
        }
    }
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_ONE;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_pso_add_));
    }
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_COLOR;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_pso_screen_));
    }
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_DEST_COLOR;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_pso_mul_));
    }
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_INV_DEST_COLOR;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_COLOR;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_pso_diff_));
    }

    // 可编程混合管线（Difference / Overlay / SoftLight：t0=贴图, t1=当前渲染靶读回拷贝）
    if (SUCCEEDED(hr)) {
        D3D12_DESCRIPTOR_RANGE b_range0{};
        b_range0.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        b_range0.NumDescriptors = 1;
        b_range0.BaseShaderRegister = 0;

        D3D12_DESCRIPTOR_RANGE b_range1{};
        b_range1.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        b_range1.NumDescriptors = 1;
        b_range1.BaseShaderRegister = 1;

        D3D12_DESCRIPTOR_RANGE b_range2{};
        b_range2.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        b_range2.NumDescriptors = 1;
        b_range2.BaseShaderRegister = 2;

        D3D12_ROOT_PARAMETER b_params[4]{};
        b_params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        b_params[0].Constants.ShaderRegister = 0;
        b_params[0].Constants.Num32BitValues = sizeof(SpriteConstants) / 4;
        b_params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

        b_params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        b_params[1].DescriptorTable.NumDescriptorRanges = 1;
        b_params[1].DescriptorTable.pDescriptorRanges = &b_range0;
        b_params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        b_params[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        b_params[2].DescriptorTable.NumDescriptorRanges = 1;
        b_params[2].DescriptorTable.pDescriptorRanges = &b_range1;
        b_params[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        b_params[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        b_params[3].DescriptorTable.NumDescriptorRanges = 1;
        b_params[3].DescriptorTable.pDescriptorRanges = &b_range2;
        b_params[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        D3D12_ROOT_SIGNATURE_DESC brsd{};
        brsd.NumParameters = 4;
        brsd.pParameters = b_params;
        brsd.NumStaticSamplers = 1;
        brsd.pStaticSamplers = &samp[0];
        brsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

        ID3DBlob* bsig_blob = nullptr;
        ID3DBlob* berr_blob = nullptr;
        if (FAILED(D3D12SerializeRootSignature(&brsd, D3D_ROOT_SIGNATURE_VERSION_1, &bsig_blob, &berr_blob))) {
            if (berr_blob) { std::fprintf(stderr, "SpriteBlendRS error: %s\n", static_cast<const char*>(berr_blob->GetBufferPointer())); berr_blob->Release(); }
            hr = E_FAIL;
        } else {
            hr = device_->CreateRootSignature(0, bsig_blob->GetBufferPointer(), bsig_blob->GetBufferSize(),
                                              __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&sprite_blend_root_sig_));
            bsig_blob->Release();
        }
        ID3DBlob* bps_blob = nullptr;
        if (SUCCEEDED(hr)) {
            if (FAILED(compile_shader_cached("sprite_blend", SPRITE_SHADER_SRC, std::strlen(SPRITE_SHADER_SRC), "SpriteBlendPS", "ps_5_1", spr_macros, 0, &bps_blob, &berr_blob))) {
                if (berr_blob) { std::fprintf(stderr, "SpriteBlendPS error: %s\n", static_cast<const char*>(berr_blob->GetBufferPointer())); berr_blob->Release(); }
                hr = E_FAIL;
            }
        }
        if (SUCCEEDED(hr) && bps_blob) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC bpso_desc{};
            bpso_desc.pRootSignature = sprite_blend_root_sig_;
            bpso_desc.VS = {vs_blob->GetBufferPointer(), vs_blob->GetBufferSize()};
            bpso_desc.PS = {bps_blob->GetBufferPointer(), bps_blob->GetBufferSize()};
            bpso_desc.BlendState.RenderTarget[0].BlendEnable = TRUE;
            bpso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
            bpso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
            bpso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
            bpso_desc.BlendState.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
            bpso_desc.BlendState.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
            bpso_desc.BlendState.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
            bpso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
            bpso_desc.SampleMask = UINT_MAX;
            bpso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
            bpso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
            bpso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
            bpso_desc.NumRenderTargets = 1;
            bpso_desc.RTVFormats[0] = scene_format_;
            bpso_desc.SampleDesc.Count = 1;
            hr = device_->CreateGraphicsPipelineState(&bpso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_pso_blend_));
        }
        if (bps_blob) bps_blob->Release();

        ID3DBlob* mps_blob = nullptr;
        if (SUCCEEDED(hr)) {
            if (FAILED(compile_shader_cached("sprite_mask", SPRITE_SHADER_SRC, std::strlen(SPRITE_SHADER_SRC), "SpriteMaskWritePS", "ps_5_1", spr_macros, 0, &mps_blob, &berr_blob))) {
                if (berr_blob) { std::fprintf(stderr, "SpriteMaskWritePS error: %s\n", static_cast<const char*>(berr_blob->GetBufferPointer())); berr_blob->Release(); }
                hr = E_FAIL;
            }
        }
        if (SUCCEEDED(hr) && mps_blob) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC mpso_desc = pso_desc;
            mpso_desc.PS = {mps_blob->GetBufferPointer(), mps_blob->GetBufferSize()};
            mpso_desc.BlendState.RenderTarget[0].BlendEnable = FALSE;
            mpso_desc.RTVFormats[0] = DXGI_FORMAT_R8_UNORM;
            hr = device_->CreateGraphicsPipelineState(&mpso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_pso_mask_write_));
        }
        if (mps_blob) mps_blob->Release();
    }

    vs_blob->Release();
    ps_blob->Release();
    return SUCCEEDED(hr);
}

bool D3D12Renderer::create_hold_pipeline() {
    D3D12_DESCRIPTOR_RANGE range{};
    range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    range.NumDescriptors = 1;
    range.BaseShaderRegister = 0;

    D3D12_ROOT_PARAMETER params[2]{};
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[0].Constants.ShaderRegister = 0;
    params[0].Constants.Num32BitValues = sizeof(HoldConstants) / 4;
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable.NumDescriptorRanges = 1;
    params[1].DescriptorTable.pDescriptorRanges = &range;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_STATIC_SAMPLER_DESC samp{};
    samp.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    samp.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp.AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    samp.MaxLOD = D3D12_FLOAT32_MAX;
    samp.ShaderRegister = 0;
    samp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_ROOT_SIGNATURE_DESC rsd{};
    rsd.NumParameters = 2;
    rsd.pParameters = params;
    rsd.NumStaticSamplers = 1;
    rsd.pStaticSamplers = &samp;
    rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    ID3DBlob* sig_blob = nullptr;
    ID3DBlob* err_blob = nullptr;
    if (FAILED(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "HoldRS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    HRESULT hr = device_->CreateRootSignature(0, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                              __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&hold_root_sig_));
    sig_blob->Release();
    if (FAILED(hr)) return false;

    ID3DBlob* vs_blob = nullptr;
    ID3DBlob* ps_blob = nullptr;
    if (FAILED(compile_shader_cached("hold", HOLD_SHADER_SRC, std::strlen(HOLD_SHADER_SRC), "HoldVS", "vs_5_1", nullptr, 0, &vs_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "HoldVS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    if (FAILED(compile_shader_cached("hold", HOLD_SHADER_SRC, std::strlen(HOLD_SHADER_SRC), "HoldPS", "ps_5_1", nullptr, 0, &ps_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "HoldPS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        vs_blob->Release();
        return false;
    }

    D3D12_INPUT_ELEMENT_DESC il[3]{};
    il[0] = {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0};
    il[1] = {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0};
    il[2] = {"COLOR", 0, DXGI_FORMAT_R32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0};

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_desc{};
    pso_desc.pRootSignature = hold_root_sig_;
    pso_desc.VS = {vs_blob->GetBufferPointer(), vs_blob->GetBufferSize()};
    pso_desc.PS = {ps_blob->GetBufferPointer(), ps_blob->GetBufferSize()};
    pso_desc.InputLayout = {il, 3};
    pso_desc.BlendState.RenderTarget[0].BlendEnable = TRUE;
    pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
    pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
    pso_desc.BlendState.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
    pso_desc.BlendState.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
    pso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pso_desc.SampleMask = UINT_MAX;
    pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso_desc.NumRenderTargets = 1;
    pso_desc.RTVFormats[0] = scene_format_;
    pso_desc.SampleDesc.Count = 1;

    hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&hold_pso_));
    vs_blob->Release();
    ps_blob->Release();
    return SUCCEEDED(hr);
}

bool D3D12Renderer::ensure_hold_vb_capacity(size_t need_bytes) {
    if (need_bytes <= hold_vb_cap_ && hold_vb_upload_) return true;
    if (hold_vb_upload_) {
        retire_upload(hold_vb_upload_);
        hold_vb_mapped_ = nullptr;
    }
    size_t cap = std::max<size_t>(need_bytes, 256u * 1024u);
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = cap * FRAME_COUNT;
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
                                                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                __uuidof(ID3D12Resource), reinterpret_cast<void**>(&hold_vb_upload_)))) {
        hold_vb_cap_ = 0;
        return false;
    }
    D3D12_RANGE rr{0, 0};
    if (FAILED(hold_vb_upload_->Map(0, &rr, reinterpret_cast<void**>(&hold_vb_mapped_)))) {
        hold_vb_upload_->Release();
        hold_vb_upload_ = nullptr;
        hold_vb_cap_ = 0;
        return false;
    }
    hold_vb_cap_ = cap;
    return true;
}

// 精灵实例化管线：与 create_sprite_pipeline 同一套数学/混合/采样，只把逐精灵的量
// 挪到实例缓冲（t1）。调用方按“连续相同 (slot, blend)”切 run，一次 DrawInstanced 画完。
bool D3D12Renderer::create_sprite_inst_pipeline() {
    if (sprite_batch_off_) return true;
    D3D12_DESCRIPTOR_RANGE range{};
    range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    range.NumDescriptors = UINT_MAX;
    range.BaseShaderRegister = 0;
    range.RegisterSpace = 1;

    D3D12_ROOT_PARAMETER params[4]{};
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[0].Constants.ShaderRegister = 0;
    params[0].Constants.Num32BitValues = sizeof(SpriteInstCB) / 4;
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable.NumDescriptorRanges = 1;
    params[1].DescriptorTable.pDescriptorRanges = &range;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    params[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    params[2].Descriptor.ShaderRegister = 1;
    params[2].Descriptor.RegisterSpace = 0;
    params[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

    params[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    params[3].Descriptor.ShaderRegister = 2;
    params[3].Descriptor.RegisterSpace = 0;
    params[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

    D3D12_STATIC_SAMPLER_DESC samp{};
    const bool use_mip = is_deco_mip_on();
    samp.Filter = use_mip ? D3D12_FILTER_ANISOTROPIC : D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    samp.MaxAnisotropy = use_mip ? 4 : 1;
    samp.AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp.AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    samp.MaxLOD = D3D12_FLOAT32_MAX;
    samp.ShaderRegister = 0;
    samp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    const D3D_SHADER_MACRO spr_macros[] = {
        { "USE_HW_MIP", use_mip ? "1" : "0" },
        { nullptr, nullptr }
    };

    D3D12_ROOT_SIGNATURE_DESC rsd{};
    rsd.NumParameters = 4;
    rsd.pParameters = params;
    rsd.NumStaticSamplers = 1;
    rsd.pStaticSamplers = &samp;
    rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    ID3DBlob* sig_blob = nullptr;
    ID3DBlob* err_blob = nullptr;
    if (FAILED(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "SpriteInstRS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    HRESULT hr = device_->CreateRootSignature(0, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                              __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&sprite_i_root_sig_));
    sig_blob->Release();
    if (FAILED(hr)) return false;

    ID3DBlob* vs_blob = nullptr;
    ID3DBlob* ps_blob = nullptr;
    static constexpr UINT kD3DCompileUnbounded = (1u << 20);
    if (FAILED(compile_shader_cached("sprite_inst", SPRITE_INST_SHADER_SRC, std::strlen(SPRITE_INST_SHADER_SRC), "SpriteVS", "vs_5_1", spr_macros, kD3DCompileUnbounded, &vs_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "SpriteInstVS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    if (FAILED(compile_shader_cached("sprite_inst", SPRITE_INST_SHADER_SRC, std::strlen(SPRITE_INST_SHADER_SRC), "SpritePS", "ps_5_1", spr_macros, kD3DCompileUnbounded, &ps_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "SpriteInstPS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        vs_blob->Release();
        return false;
    }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_desc{};
    pso_desc.pRootSignature = sprite_i_root_sig_;
    pso_desc.VS = {vs_blob->GetBufferPointer(), vs_blob->GetBufferSize()};
    pso_desc.PS = {ps_blob->GetBufferPointer(), ps_blob->GetBufferSize()};
    pso_desc.BlendState.RenderTarget[0].BlendEnable = TRUE;
    pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
    pso_desc.BlendState.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
    pso_desc.BlendState.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
    pso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pso_desc.SampleMask = UINT_MAX;
    pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso_desc.NumRenderTargets = 1;
    pso_desc.RTVFormats[0] = scene_format_;   // 场景靶
    pso_desc.SampleDesc.Count = 1;

    hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_i_pso_alpha_));
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_i_pso_premul_));
    }
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_ONE;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_i_pso_add_));
    }
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_COLOR;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_i_pso_screen_));
    }
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_DEST_COLOR;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_i_pso_mul_));
    }
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_INV_DEST_COLOR;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_COLOR;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_i_pso_diff_));
    }
    vs_blob->Release();
    ps_blob->Release();
    if (SUCCEEDED(hr) && !tex_trim_buf_) {
        ensure_tex_trim_capacity(srv_heap_cap_);
    }
    sprite_i_ready_ = SUCCEEDED(hr) && tex_trim_buf_ != nullptr;

    // 专属弹字管线（单绑定 t0 + 8 字节 float2 位置流 + 无各向异性过滤）
    if (sprite_i_ready_) {
        D3D12_DESCRIPTOR_RANGE prange{};
        prange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        prange.NumDescriptors = 1;
        prange.BaseShaderRegister = 0;   // t0 = gPopupTex
        prange.RegisterSpace = 0;
        prange.OffsetInDescriptorsFromTableStart = 0;

        D3D12_ROOT_PARAMETER pparams[3]{};
        pparams[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        pparams[0].Constants.ShaderRegister = 0;   // b0 = PopupCB (24 DWORDs)
        pparams[0].Constants.Num32BitValues = 24;
        pparams[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

        pparams[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        pparams[1].DescriptorTable.NumDescriptorRanges = 1;
        pparams[1].DescriptorTable.pDescriptorRanges = &prange;
        pparams[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        pparams[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
        pparams[2].Descriptor.ShaderRegister = 1;   // t1 = gPopupPos
        pparams[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

        D3D12_STATIC_SAMPLER_DESC psamp{};
        psamp.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
        psamp.MaxAnisotropy = 1;
        psamp.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        psamp.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        psamp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        psamp.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
        psamp.MaxLOD = D3D12_FLOAT32_MAX;
        psamp.ShaderRegister = 0;
        psamp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        D3D12_ROOT_SIGNATURE_DESC prsd{};
        prsd.NumParameters = 3;
        prsd.pParameters = pparams;
        prsd.NumStaticSamplers = 1;
        prsd.pStaticSamplers = &psamp;
        prsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

        ID3DBlob* psig = nullptr;
        if (SUCCEEDED(D3D12SerializeRootSignature(&prsd, D3D_ROOT_SIGNATURE_VERSION_1, &psig, &err_blob))) {
            if (SUCCEEDED(device_->CreateRootSignature(0, psig->GetBufferPointer(), psig->GetBufferSize(),
                    __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&popup_root_sig_)))) {
                ID3DBlob* pvs = nullptr;
                ID3DBlob* pps = nullptr;
                if (SUCCEEDED(compile_shader_cached("sprite_inst", SPRITE_INST_SHADER_SRC, std::strlen(SPRITE_INST_SHADER_SRC), "PopupVS", "vs_5_1", nullptr, 0, &pvs, &err_blob)) &&
                    SUCCEEDED(compile_shader_cached("sprite_inst", SPRITE_INST_SHADER_SRC, std::strlen(SPRITE_INST_SHADER_SRC), "PopupPS", "ps_5_1", nullptr, 0, &pps, &err_blob))) {
                    D3D12_GRAPHICS_PIPELINE_STATE_DESC ppd{};
                    ppd.pRootSignature = popup_root_sig_;
                    ppd.VS = {pvs->GetBufferPointer(), pvs->GetBufferSize()};
                    ppd.PS = {pps->GetBufferPointer(), pps->GetBufferSize()};
                    ppd.BlendState.RenderTarget[0].BlendEnable = TRUE;
                    ppd.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
                    ppd.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
                    ppd.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
                    ppd.BlendState.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
                    ppd.BlendState.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
                    ppd.BlendState.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
                    ppd.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
                    ppd.SampleMask = UINT_MAX;
                    ppd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
                    ppd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
                    ppd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
                    ppd.NumRenderTargets = 1;
                    ppd.RTVFormats[0] = scene_format_;
                    ppd.SampleDesc.Count = 1;
                    device_->CreateGraphicsPipelineState(&ppd, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&popup_pso_));
                } else if (err_blob) {
                    std::fprintf(stderr, "[Init] popup shader error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer()));
                    err_blob->Release();
                    err_blob = nullptr;
                }
                if (pvs) pvs->Release();
                if (pps) pps->Release();
            }
            psig->Release();
        } else if (err_blob) {
            std::fprintf(stderr, "[Init] PopupRS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer()));
            err_blob->Release();
            err_blob = nullptr;
        }
    }
    return sprite_i_ready_;
}

void D3D12Renderer::create_srv_at(UINT slot, ID3D12Resource* res, const D3D12_SHADER_RESOURCE_VIEW_DESC* desc) {
    if (!device_ || !srv_heap_ || !srv_cpu_heap_ || !res || slot >= srv_heap_cap_) return;
    D3D12_CPU_DESCRIPTOR_HANDLE gpu_h = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    gpu_h.ptr += static_cast<SIZE_T>(slot) * srv_inc_;
    device_->CreateShaderResourceView(res, desc, gpu_h);

    D3D12_CPU_DESCRIPTOR_HANDLE cpu_h = srv_cpu_heap_->GetCPUDescriptorHandleForHeapStart();
    cpu_h.ptr += static_cast<SIZE_T>(slot) * srv_inc_;
    device_->CreateShaderResourceView(res, desc, cpu_h);
}

bool D3D12Renderer::ensure_tex_trim_capacity(UINT need_cap) {
    if (tex_trim_buf_ && tex_trim_mapped_ && need_cap <= tex_trim_cap_) return true;
    const UINT old_cap = tex_trim_cap_;
    UINT new_cap = (old_cap > 0) ? old_cap : std::max<UINT>(SRV_HEAP_INIT_SIZE, need_cap);
    while (new_cap < need_cap) new_cap *= 2;
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = static_cast<UINT64>(new_cap) * 16ull;
    rd.Height = 1; rd.DepthOrArraySize = 1; rd.MipLevels = 1; rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    ID3D12Resource* new_buf = nullptr;
    float* new_mapped = nullptr;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource),
            reinterpret_cast<void**>(&new_buf)))) {
        return false;
    }
    D3D12_RANGE rr{0, 0};
    if (FAILED(new_buf->Map(0, &rr, reinterpret_cast<void**>(&new_mapped))) || !new_mapped) {
        new_buf->Release();
        return false;
    }
    if (tex_trim_buf_ && tex_trim_mapped_ && old_cap > 0) {
        std::memcpy(new_mapped, tex_trim_mapped_, static_cast<size_t>(old_cap) * 16ull);
        retire_upload(tex_trim_buf_);
        tex_trim_mapped_ = nullptr;
    }
    for (UINT k = old_cap; k < new_cap; ++k) {
        new_mapped[k * 4 + 0] = 0.0f;
        new_mapped[k * 4 + 1] = 0.0f;
        new_mapped[k * 4 + 2] = 1.0f;
        new_mapped[k * 4 + 3] = 1.0f;
    }
    tex_trim_buf_ = new_buf;
    tex_trim_mapped_ = new_mapped;
    tex_trim_cap_ = new_cap;
    return true;
}

bool D3D12Renderer::ensure_srv_capacity(UINT need_slots, UINT frame_idx) {
    if (need_slots <= srv_heap_cap_) return true;
    UINT new_cap = (srv_heap_cap_ > 0) ? srv_heap_cap_ : SRV_HEAP_INIT_SIZE;
    while (new_cap < need_slots) new_cap *= 2;
    D3D12_DESCRIPTOR_HEAP_DESC gpu_hd{};
    gpu_hd.NumDescriptors = new_cap;
    gpu_hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    gpu_hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    ID3D12DescriptorHeap* new_gpu = nullptr;
    if (FAILED(device_->CreateDescriptorHeap(&gpu_hd, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void**>(&new_gpu)))) {
        return false;
    }
    D3D12_DESCRIPTOR_HEAP_DESC cpu_hd = gpu_hd;
    cpu_hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
    ID3D12DescriptorHeap* new_cpu = nullptr;
    if (FAILED(device_->CreateDescriptorHeap(&cpu_hd, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void**>(&new_cpu)))) {
        new_gpu->Release();
        return false;
    }
    if (srv_heap_cap_ > 0 && srv_cpu_heap_) {
        device_->CopyDescriptorsSimple(
            srv_heap_cap_,
            new_cpu->GetCPUDescriptorHandleForHeapStart(),
            srv_cpu_heap_->GetCPUDescriptorHandleForHeapStart(),
            D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        device_->CopyDescriptorsSimple(
            srv_heap_cap_,
            new_gpu->GetCPUDescriptorHandleForHeapStart(),
            srv_cpu_heap_->GetCPUDescriptorHandleForHeapStart(),
            D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    }
    if (frame_idx < FRAME_COUNT) {
        if (srv_heap_) retired_srv_heaps_[frame_idx].push_back(srv_heap_);
        if (srv_cpu_heap_) retired_srv_heaps_[frame_idx].push_back(srv_cpu_heap_);
    } else {
        if (srv_heap_) srv_heap_->Release();
        if (srv_cpu_heap_) srv_cpu_heap_->Release();
    }
    srv_heap_ = new_gpu;
    srv_cpu_heap_ = new_cpu;
    srv_heap_cap_ = new_cap;
    ensure_tex_trim_capacity(new_cap);
    std::fprintf(stderr, "[SRV] 描述符堆动态扩容至 %u 槽位\n", srv_heap_cap_);
    return true;
}

void D3D12Renderer::set_tex_trim(UINT srv_slot, float u0, float v0, float u1, float v1) {
    if (!tex_trim_mapped_ || srv_slot >= tex_trim_cap_) return;
    float* p = tex_trim_mapped_ + static_cast<size_t>(srv_slot) * 4;
    p[0] = u0; p[1] = v0; p[2] = u1; p[3] = v1;
}

bool D3D12Renderer::ensure_sprite_inst_capacity(size_t need) {
    if (need <= sprite_i_cap_) return true;
    size_t cap = (need + 8191u) & ~static_cast<size_t>(8191u);
    if (sprite_i_upload_) {
        retire_upload(sprite_i_upload_);
        sprite_i_mapped_ = nullptr;
    }
    sprite_i_cap_ = cap;
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = static_cast<UINT64>(FRAME_COUNT) * cap * sizeof(SpriteInst);
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&sprite_i_upload_)))) {
        sprite_i_cap_ = 0;
        return false;
    }
    D3D12_RANGE read_range{0, 0};
    if (FAILED(sprite_i_upload_->Map(0, &read_range, reinterpret_cast<void**>(&sprite_i_mapped_)))) {
        sprite_i_cap_ = 0;
        return false;
    }
    return true;
}

bool D3D12Renderer::ensure_popup_pos_capacity(size_t need) {
    if (popup_pos_upload_ && popup_pos_mapped_ && need <= popup_pos_cap_) return true;
    size_t cap = (popup_pos_cap_ > 0) ? popup_pos_cap_ : 8192u;
    while (cap < need) cap *= 2u;
    cap = (cap + 4095u) & ~static_cast<size_t>(4095u);
    if (popup_pos_upload_) {
        retire_upload(popup_pos_upload_);
        popup_pos_mapped_ = nullptr;
    }
    popup_pos_cap_ = cap;
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = static_cast<UINT64>(FRAME_COUNT) * cap * 2ull * sizeof(float);
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&popup_pos_upload_)))) {
        popup_pos_cap_ = 0;
        return false;
    }
    D3D12_RANGE rr{0, 0};
    if (FAILED(popup_pos_upload_->Map(0, &rr, reinterpret_cast<void**>(&popup_pos_mapped_))) || !popup_pos_mapped_) {
        popup_pos_cap_ = 0;
        return false;
    }
    return true;
}

bool D3D12Renderer::ensure_popup_xy_ring_capacity(size_t need_alive) {
    if (popup_xy_ring_cap_ >= need_alive + 512u && popup_xy_ring_ && popup_xy_ring_mapped_) return true;
    const size_t old_cap = popup_xy_ring_cap_;
    size_t cap = (old_cap > 0) ? old_cap : 262144u;
    while (cap < need_alive + 512u) cap *= 2u;
    if (cap > old_cap || popup_xy_cpu_.size() < cap * 2u) {
        std::vector<float> new_xy(cap * 2u);
        std::vector<uint8_t> new_g(cap);
        std::vector<PopupChunk> new_ch(cap >> 8);
        if (popup_tail_ > popup_head_ && old_cap > 0) {
            const uint64_t old_rmask = static_cast<uint64_t>(old_cap - 1u);
            const uint64_t new_rmask = static_cast<uint64_t>(cap - 1u);
            for (uint64_t idx = popup_head_; idx < popup_tail_; ++idx) {
                const size_t os = static_cast<size_t>(idx & old_rmask);
                const size_t ns = static_cast<size_t>(idx & new_rmask);
                new_xy[ns * 2u + 0u] = popup_xy_cpu_[os * 2u + 0u];
                new_xy[ns * 2u + 1u] = popup_xy_cpu_[os * 2u + 1u];
                new_g[ns] = popup_g_ring_[os];
            }
            const uint64_t old_cmask = static_cast<uint64_t>((old_cap >> 8) - 1u);
            const uint64_t new_cmask = static_cast<uint64_t>((cap >> 8) - 1u);
            const uint64_t c0 = popup_head_ >> 8;
            const uint64_t c1 = (popup_tail_ - 1u) >> 8;
            for (uint64_t c_idx = c0; c_idx <= c1; ++c_idx) {
                new_ch[static_cast<size_t>(c_idx & new_cmask)] =
                    popup_chunks_ring_[static_cast<size_t>(c_idx & old_cmask)];
            }
        }
        popup_xy_cpu_.swap(new_xy);
        popup_g_ring_.swap(new_g);
        popup_chunks_ring_.swap(new_ch);
    }
    if (popup_xy_ring_) {
        retire_upload(popup_xy_ring_);
        popup_xy_ring_mapped_ = nullptr;
    }
    popup_xy_ring_cap_ = cap;
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = static_cast<UINT64>(cap) * 2ull * sizeof(float);
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&popup_xy_ring_)))) {
        return false;
    }
    D3D12_RANGE rr{0, 0};
    if (FAILED(popup_xy_ring_->Map(0, &rr, reinterpret_cast<void**>(&popup_xy_ring_mapped_))) || !popup_xy_ring_mapped_) {
        return false;
    }
    if (popup_tail_ > popup_head_) {
        const uint64_t rmask = static_cast<uint64_t>(cap - 1u);
        const size_t alive = static_cast<size_t>(popup_tail_ - popup_head_);
        const size_t h_slot = static_cast<size_t>(popup_head_ & rmask);
        const size_t first = std::min(alive, cap - h_slot);
        std::memcpy(popup_xy_ring_mapped_ + h_slot * 2u,
                    popup_xy_cpu_.data() + h_slot * 2u,
                    first * 2u * sizeof(float));
        if (alive > first) {
            std::memcpy(popup_xy_ring_mapped_,
                        popup_xy_cpu_.data(),
                        (alive - first) * 2u * sizeof(float));
        }
    }
    return true;
}
