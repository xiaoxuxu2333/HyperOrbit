// renderer_parts/core.inl — mip 生成、并行线程池、wrap360/sweep_residual/pick_dir、eval_autoplay、init/PSO/根签名/场景 RT（来源 renderer.cpp 原 331-1746 行）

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

// wrap360 已外提至 renderer_shared.h
// 残差：从 start 扫 signed_sweep 之后离 target 还差多少（mod 360 最小夹角）
[[maybe_unused]] static double sweep_residual(double start_deg, double target_deg, double signed_sweep) {
    const double d = std::abs(wrap360(start_deg + signed_sweep - target_deg));
    return std::min(d, 360.0 - d);
}

// 6.298：整张谱**只允许一个旋向**（原版 scrFloor.isCCW / isCW 由手性定，
//   SetupFloorAngles 里 `isCCW = !flag2`，无 Twirl 时全谱同一个值；planet 的
//   angle 一律 `+= ... * (isCW ? 1 : -1)`），不存在"每块砖按几何就近拐"这种事。
//   我 6.297 用"就近选一侧"修 45deg，代价是直行砖被选了 +1、弯砖被选了 -1，
//   同一条谱里旋向在每块砖之间来回翻 —— 用户看到的就是"全是顺时针/方向反了"。
//   现在：旋向由手性给（chir 为 +1=CW / -1=CCW，取反即为我方 y-up 世界里的数学角方向；不再乘 bpm 符号以免双重取反抵消），
//   端点只做**保护性校验**：若手性那一侧在数学上到不了出口（极少数畸形步长），才回退。
[[maybe_unused]] static double pick_dir(double start_deg, double target_deg, double sweep_deg, double pref) {
    if (sweep_deg <= 1e-9) return pref;
    const double e_pref = sweep_residual(start_deg, target_deg, pref * sweep_deg);
    const double e_other = sweep_residual(start_deg, target_deg, -pref * sweep_deg);
    return (e_other + 0.75 < e_pref) ? -pref : pref;
}

AutoPlayState eval_autoplay(const Chart& chart, int64_t t_ns) {
    AutoPlayState ap{};
    if (chart.tiles.empty()) return ap;

    const auto& tiles = chart.tiles;
    // 末尾补的"终点砖"不是可玩地板：判定/停靠都只能到 playable()-1
    const size_t PLAY = chart.playable();

    if (t_ns <= chart.countdown_ns) {
        ap.cur_tile = 0;
        ap.pivot_x = tiles[0].x;
        ap.pivot_y = tiles[0].y;
        ap.bpm = tiles[0].bpm;
        ap.planets = tiles[0].planets;
        ap.orbit_radius = tiles[0].radius_scale;
        double rem_s = static_cast<double>(chart.countdown_ns - t_ns) / 1e9;
        double total_s = static_cast<double>(chart.countdown_ns) / 1e9;
        double deg_per_s = (std::abs(tiles[0].bpm) / 60.0) * 180.0;
        // 6.298：旋向与进行中分支同一套（chir 为 +1=CW / -1=CCW，取反即 y-up 世界数学角方向；不乘 bpm 符号以免抵消）
        const double dir = (tiles[0].chir >= 0) ? -1.0 : 1.0;
        // 6.283：倒计时用**已过时间**推进（total-rem），不是剩余时间。
        //   原来写成 `+ dir*rem_s*deg_per_s`：rem 随时间递减 ⇒ 视觉上倒着转（开局蓝球顺时针），
        //   到 0 拍结束时又和进行中分支的 `start_deg + dir*elapsed` 接上，看上去就像凭空插了个 Twirl。
        //   SRC: scrPlanet.cs:383 的 angle 是随 songposition 单调累加的，到第一下命中时
        //   angle = countdown_ticks*π（0deg 谱 3 拍 ⇒ 540°≡180° = tiles[1].start_deg），与进行中分支连续。
        ap.orbit_deg = tiles[0].angle_deg + dir * (total_s - rem_s) * deg_per_s;
        if (tiles[0].stick_to_floor) {
            const TileMoveEval m0 = eval_tile_move_at(chart, 0, t_ns);
            ap.pivot_x += m0.dx;
            ap.pivot_y += m0.dy;
            ap.orbit_deg += m0.drot_deg;
        }
        ap.orbit_cx = ap.pivot_x;
        ap.orbit_cy = ap.pivot_y;
        return ap;
    }

    auto it = std::upper_bound(tiles.begin(), tiles.end(), t_ns,
        [](int64_t val, const Tile& t) { return val < t.t_ns; });

    size_t next_idx = static_cast<size_t>(it - tiles.begin());
    if (next_idx >= PLAY) {
        const Tile& last = tiles[PLAY - 1];
        ap.cur_tile = PLAY - 1;
        ap.pivot_x = last.x;
        ap.pivot_y = last.y;
        ap.bpm = last.bpm;
        ap.planets = last.planets;
        ap.pivot_parity = last.pivot_parity;
        ap.orbit_radius = last.radius_scale;

        const double after_s = (t_ns > last.t_ns)
            ? static_cast<double>(t_ns - last.t_ns) / 1e9 : 0.0;
        const double deg_per_s = (std::abs(last.bpm) / 60.0) * 180.0;
        const double dir = (last.chir >= 0) ? -1.0 : 1.0;
        const Tile& before_last = (PLAY >= 2) ? tiles[PLAY - 2] : last;
        const double dx = before_last.x - last.x;
        const double dy = before_last.y - last.y;
        const double start_post_deg = (std::hypot(dx, dy) > 1e-6)
            ? std::atan2(dy, dx) * (180.0 / PI)
            : static_cast<double>(last.angle_deg) + 180.0;
        ap.orbit_deg = start_post_deg + dir * after_s * deg_per_s;
        if (last.stick_to_floor) {
            const TileMoveEval ml = eval_tile_move_at(chart, static_cast<int32_t>(PLAY - 1), t_ns);
            ap.pivot_x += ml.dx;
            ap.pivot_y += ml.dy;
            ap.orbit_deg += ml.drot_deg;
        }
        ap.orbit_cx = ap.pivot_x;
        ap.orbit_cy = ap.pivot_y;
        return ap;
    }

    const size_t land_idx = next_idx;
    const size_t prev_idx = (land_idx > 0) ? (land_idx - 1) : 0;
    const size_t prev_prev_idx = (prev_idx > 0) ? (prev_idx - 1) : 0;

    const Tile& prev = tiles[prev_idx];
    const Tile& nxt = tiles[land_idx];
    ap.cur_tile = prev_idx; // 已落脚砖下标（t_ns <= 当前时刻的最大砖，与倒计时=0/收尾=PLAY-1连续）
    ap.pivot_x = prev.x;
    ap.pivot_y = prev.y;
    ap.orbit_cx = prev.x;
    ap.orbit_cy = prev.y;
    ap.bpm = prev.bpm;
    ap.planets = prev.planets;
    ap.pivot_parity = prev.pivot_parity;

    const double dir_chir = (prev.chir >= 0) ? -1.0 : 1.0;
    double start_deg = nxt.start_deg;
    double end_deg = (prev.hold_length >= 0) ? static_cast<double>(prev.angle_deg) : static_cast<double>(nxt.angle_deg);

    if (prev.hold_length < 0) {
        const double dx_next = nxt.x - prev.x;
        const double dy_next = nxt.y - prev.y;
        const double d2_next = dx_next * dx_next + dy_next * dy_next;
        if (d2_next >= 0.04 && d2_next <= 6.25) {
            end_deg = std::atan2(dy_next, dx_next) * (180.0 / PI);
        }
    }
    if (prev_idx > 0) {
        const Tile& prev_prev = tiles[prev_prev_idx];
        const double dx_prev = prev_prev.x - prev.x;
        const double dy_prev = prev_prev.y - prev.y;
        const double d2_prev = dx_prev * dx_prev + dy_prev * dy_prev;
        if (d2_prev >= 0.04 && d2_prev <= 6.25) {
            start_deg = std::atan2(dy_prev, dx_prev) * (180.0 / PI);
        }
    }

    double total_sweep = (dir_chir < 0.0) ? wrap360(start_deg - end_deg) : wrap360(end_deg - start_deg);
    if (total_sweep < 1e-3) total_sweep = 360.0;
    if (prev.hold_length > 0) total_sweep += static_cast<double>(prev.hold_length) * 360.0;

    const double u = (nxt.dt_ns > 0)
        ? std::clamp(static_cast<double>(t_ns - prev.t_ns) / static_cast<double>(nxt.dt_ns), 0.0, 1.0)
        : 1.0;

    // HORB0077：SetPlanetRotation（编辑器中文名"设置星球轨道"）—— **行星位移比例缓动**
    //   SRC: scrPlanet.cs:456-466 `float num10 = scrMisc.EasedAngle(num9 + num8, targetExitAngle, num,
    //        controller.rotationEase, currfloor.planetEaseParts, currfloor.planetEasePartBehavior);`
    //        （Hold 路径 scrPlanet.cs:307-330 是同一套 loops/Mirror/Repeat 算法）
    //   公式（scrMisc.cs:451-475）：num3 = |num2/num| * easeParts；loops = floor(num3)；
    //        num 先除以 easeParts → 每段角度；Mirror 且 loops 为奇 → 该段取"反着缓"的值
    //        （num - EasedValue(0, num, 1-frac)），否则 EasedValue(0, num, frac)。
    //   我方以 u（时间比例 = |num2/num|）表达，符号由 dir_chir 提出来，逐段同构。
    //   Linear 时恒等（原版 `if (rotationEase != Ease.Linear && planetEaseParts > 0)` 才动）。
    double u_eased = u;
    if (prev.planet_ease != static_cast<uint8_t>(EaseType::Linear) && prev.planet_ease_parts > 0) {
        const double parts = static_cast<double>(prev.planet_ease_parts);
        const double num3 = u * parts;
        const int loops = static_cast<int>(std::floor(std::fabs(num3)));
        const double frac = num3 - static_cast<double>(loops);
        const double part_deg = total_sweep / parts;      // scrMisc: num /= easeParts
        const double part_seg = ((loops % 2 != 0) && prev.planet_ease_behavior != 1)
            ? part_deg - part_deg * eval_ease(static_cast<EaseType>(prev.planet_ease), 1.0 - frac)
            : part_deg * eval_ease(static_cast<EaseType>(prev.planet_ease), frac);
        u_eased = (part_deg * static_cast<double>(loops) + part_seg) / total_sweep;
    }
    ap.orbit_deg = start_deg + dir_chir * total_sweep * u_eased;
    ap.orbit_radius = prev.radius_scale + (nxt.radius_scale - prev.radius_scale) * static_cast<float>(u_eased);

    if (prev.hold_length >= 0) {
        const double exit_rad = static_cast<double>(prev.angle_deg) * (PI / 180.0);
        const double next_r = static_cast<double>(nxt.radius_scale);
        if (nxt.stick_to_floor) {
            const TileMoveEval mp = eval_tile_move_at(chart, static_cast<int32_t>(prev_idx), t_ns);
            const TileMoveEval mn = eval_tile_move_at(chart, static_cast<int32_t>(land_idx), t_ns);
            const double cur_px = prev.x + mp.dx;
            const double cur_py = prev.y + mp.dy;
            const double target_x = (nxt.x + mn.dx) - next_r * std::cos(exit_rad);
            const double target_y = (nxt.y + mn.dy) - next_r * std::sin(exit_rad);
            ap.hold_off_x = u_eased * (target_x - cur_px) + mp.dx;
            ap.hold_off_y = u_eased * (target_y - cur_py) + mp.dy;
        } else {
            const double target_x = nxt.x - next_r * std::cos(exit_rad);
            const double target_y = nxt.y - next_r * std::sin(exit_rad);
            ap.hold_off_x = u_eased * (target_x - prev.x);
            ap.hold_off_y = u_eased * (target_y - prev.y);
        }
        const double bob = (prev.hold_tiles > 0.0f)
            ? (0.1 * std::sin((static_cast<double>(prev.angle_deg) - ap.orbit_deg) * (PI / 180.0)))
            : 0.0;
        ap.pivot_x = prev.x + ap.hold_off_x + bob;
        ap.pivot_y = prev.y + ap.hold_off_y + bob;
        ap.orbit_cx = ap.pivot_x;
        ap.orbit_cy = ap.pivot_y;
        if (prev.stick_to_floor) {
            const TileMoveEval mp_rot = eval_tile_move_at(chart, static_cast<int32_t>(prev_idx), t_ns);
            ap.orbit_deg += mp_rot.drot_deg;
        }
    } else if (prev.stick_to_floor) {
        const TileMoveEval mp = eval_tile_move_at(chart, static_cast<int32_t>(prev_idx), t_ns);
        ap.pivot_x = prev.x + mp.dx;
        ap.pivot_y = prev.y + mp.dy;
        ap.orbit_cx = ap.pivot_x;
        ap.orbit_cy = ap.pivot_y;
        ap.orbit_deg += mp.drot_deg;
    }
    return ap;
}

D3D12Renderer::~D3D12Renderer() {
    pool_stop();
    shutdown();
}

bool D3D12Renderer::init(HWND hwnd, int width, int height) {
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
    rtv_hd.NumDescriptors = FRAME_COUNT + 12;   // +1 half / +2 bloom / +3 bg / +4 post / +5 mask / +6 w1 / +7 w2 / +8..+11 bloom 多级(B/D/P/Q)
    rtv_hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    if (FAILED(device_->CreateDescriptorHeap(&rtv_hd, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void**>(&rtv_heap_)))) {
        return false;
    }
    rtv_inc_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    D3D12_DESCRIPTOR_HEAP_DESC srv_hd{};
    srv_hd.NumDescriptors = GEN_TEX_SRV_BASE + GEN_TEX_COUNT + BLOOM_CHAIN_SRV_EXTRA;   // 6.532: t26..t29
    srv_hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    srv_hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    if (FAILED(device_->CreateDescriptorHeap(&srv_hd, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void**>(&srv_heap_)))) {
        return false;
    }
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
    D3D12_CPU_DESCRIPTOR_HANDLE srv_h = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    device_->CreateShaderResourceView(scene_rt_, &srvd_scene, srv_h);
    srv_h.ptr += srv_inc_;
    device_->CreateShaderResourceView(feedback_rt_, &srvd_scene, srv_h);

    // Blur_Movie 的低分辨率靶，放在 SRV 堆最后一个槽（post 的 t1）
    D3D12_CPU_DESCRIPTOR_HANDLE hsrv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    hsrv.ptr += static_cast<SIZE_T>(HALF_SRV_SLOT) * srv_inc_;
    device_->CreateShaderResourceView(half_rt_, &srvd, hsrv);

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
    D3D12_CPU_DESCRIPTOR_HANDLE bsrv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    bsrv.ptr += static_cast<SIZE_T>(BLOOM_SRV_SLOT) * srv_inc_;
    D3D12_SHADER_RESOURCE_VIEW_DESC srvd_a = srvd;
    srvd_a.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
    device_->CreateShaderResourceView(bloom_rt_, &srvd_a, bsrv);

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
            D3D12_CPU_DESCRIPTOR_HANDLE csrv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
            csrv.ptr += static_cast<SIZE_T>(t.srv_slot) * srv_inc_;
            device_->CreateShaderResourceView(*t.rt, &bsrvd, csrv);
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
    D3D12_CPU_DESCRIPTOR_HANDLE gsrv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    gsrv.ptr += static_cast<SIZE_T>(BG_SRV_SLOT) * srv_inc_;
    device_->CreateShaderResourceView(bg_rt_, &srvd_scene, gsrv);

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
    D3D12_CPU_DESCRIPTOR_HANDLE psrv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    psrv.ptr += static_cast<SIZE_T>(POST_SRV_SLOT) * srv_inc_;
    device_->CreateShaderResourceView(post_rt_, &srvd, psrv);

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
        D3D12_CPU_DESCRIPTOR_HANDLE wsrv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
        wsrv.ptr += static_cast<SIZE_T>(srv_slot) * srv_inc_;
        device_->CreateShaderResourceView(*w, &srvd, wsrv);
    }

    D3D12_RESOURCE_DESC grab_d = rd;
    grab_d.Flags = D3D12_RESOURCE_FLAG_NONE;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &grab_d,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&grab_rt_)))) {
        return false;
    }
    D3D12_CPU_DESCRIPTOR_HANDLE gbsrv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    gbsrv.ptr += static_cast<SIZE_T>(GRAB_SRV_SLOT) * srv_inc_;
    device_->CreateShaderResourceView(grab_rt_, &srvd_scene, gbsrv);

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
    D3D12_CPU_DESCRIPTOR_HANDLE msrv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    msrv.ptr += static_cast<SIZE_T>(MASK_SRV_SLOT) * srv_inc_;
    device_->CreateShaderResourceView(mask_rt_, &msrvd, msrv);
    return true;
}

bool D3D12Renderer::create_pipeline() {
    D3D12_ROOT_PARAMETER params[8]{};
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

    // Param 5: b1 根常量 —— x = 色波周期（pulseLength）
    params[5].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[5].Constants.ShaderRegister = 1;
    params[5].Constants.RegisterSpace = 0;
    params[5].Constants.Num32BitValues = 4;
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

    D3D12_STATIC_SAMPLER_DESC tile_samp{};
    tile_samp.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    tile_samp.AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    tile_samp.AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    tile_samp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    tile_samp.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    tile_samp.MaxLOD = D3D12_FLOAT32_MAX;
    tile_samp.ShaderRegister = 0;
    tile_samp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    // 6.488：s3 = 砖面 point-wrap 采样器（TILESAMP_POINT 开关用，判「我方略糊」来源）
    D3D12_STATIC_SAMPLER_DESC tile_samp_pt = tile_samp;
    tile_samp_pt.Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
    tile_samp_pt.ShaderRegister = 3;
    D3D12_STATIC_SAMPLER_DESC floor_samps[2] = { tile_samp, tile_samp_pt };

    D3D12_ROOT_SIGNATURE_DESC rsd{};
    rsd.NumParameters = 8;
    rsd.pParameters = params;
    rsd.NumStaticSamplers = 2;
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
    if (FAILED(hr)) std::fprintf(stderr, "[Init] tile PSO failed hr=0x%08lX\n", static_cast<unsigned long>(hr));
    return SUCCEEDED(hr);
}

bool D3D12Renderer::create_post_pipeline() {
    // 四个 SRV：t0 = scene，t1 = Blur_Movie 低分辨率靶，t2 = Noise_TV_3 的噪点贴图，
    // t3 = VideoBloom 亮部靶（352×198）
    D3D12_DESCRIPTOR_RANGE ranges[19]{};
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

    // 6.532：t26..t29 = VideoBloom 多级合流的三源合流靶 + 模糊乒乓对。
    //   全部单槽 range、各自带堆内偏移，既有 t0..t25 的 range 一字不动。
    ranges[15].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[15].NumDescriptors = 1;
    ranges[15].BaseShaderRegister = 26;    // t26 = B（MediumBloom，w×h）
    ranges[15].RegisterSpace = 0;
    ranges[15].OffsetInDescriptorsFromTableStart = BLOOM_MED_SRV_SLOT;
    ranges[16].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[16].NumDescriptors = 1;
    ranges[16].BaseShaderRegister = 27;    // t27 = D（LargeBloom，w×h）
    ranges[16].RegisterSpace = 0;
    ranges[16].OffsetInDescriptorsFromTableStart = BLOOM_LRG_SRV_SLOT;
    ranges[17].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[17].NumDescriptors = 1;
    ranges[17].BaseShaderRegister = 28;    // t28 = 乒乓 A
    ranges[17].RegisterSpace = 0;
    ranges[17].OffsetInDescriptorsFromTableStart = BLOOM_PING_SRV_SLOT;
    ranges[18].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[18].NumDescriptors = 1;
    ranges[18].BaseShaderRegister = 29;    // t29 = 乒乓 B
    ranges[18].RegisterSpace = 0;
    ranges[18].OffsetInDescriptorsFromTableStart = BLOOM_PONG_SRV_SLOT;

    D3D12_ROOT_PARAMETER params[2]{};
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    params[0].Descriptor.ShaderRegister = 0;
    params[0].Descriptor.RegisterSpace = 0;
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable.NumDescriptorRanges = 19;
    params[1].DescriptorTable.pDescriptorRanges = ranges;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_STATIC_SAMPLER_DESC samp[3]{};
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

    D3D12_ROOT_SIGNATURE_DESC rsd{};
    rsd.NumParameters = 2;
    rsd.pParameters = params;
    rsd.NumStaticSamplers = 3;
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
        if (SUCCEEDED(compile_shader_cached("post_bloom_bright", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostBloomBrightPS", "ps_5_1", nullptr, kPostExactFlags, &pb, &eb))) {
            pso_desc.PS = {pb->GetBufferPointer(), pb->GetBufferSize()};
            pso_desc.RTVFormats[0] = DXGI_FORMAT_R16G16B16A16_FLOAT;
            device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_bloom_bright_pso_));
            pb->Release();
        } else if (eb) { eb->Release(); }
        pb = nullptr; eb = nullptr;
        if (SUCCEEDED(compile_shader_cached("post_bloom_combine", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostBloomCombinePS", "ps_5_1", nullptr, kPostExactFlags, &pb, &eb))) {
            pso_desc.PS = {pb->GetBufferPointer(), pb->GetBufferSize()};
            pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
            device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_bloom_combine_pso_));
            pb->Release();
        } else if (eb) { eb->Release(); }
        pb = nullptr; eb = nullptr;
        if (SUCCEEDED(compile_shader_cached("post_mb", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostMotionBlurPS", "ps_5_1", nullptr, kPostExactFlags, &pb, &eb))) {
            pso_desc.PS = {pb->GetBufferPointer(), pb->GetBufferSize()};
            pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
            device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_mb_pso_));
            pb->Release();
        } else if (eb) { eb->Release(); }
        pb = nullptr; eb = nullptr;
        if (SUCCEEDED(compile_shader_cached("post_single", POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), "PostSingleFilterPS", "ps_5_1", nullptr, kPostExactFlags, &pb, &eb))) {
            pso_desc.PS = {pb->GetBufferPointer(), pb->GetBufferSize()};
            pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
            device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_single_pso_));
            pb->Release();
        } else if (eb) { eb->Release(); }
    }
    vs_blob->Release();

    // 6.378：RgbClamp 的 9 个 float 越过旧 512 B 槽 ⇒ 步长放宽到 1024 B（uint 常量见 POST_CB_BYTES）
    static_assert(sizeof(PostConstants) <= POST_CB_BYTES, "PostConstants exceeds CBV slot");
    if (!post_cb_upload_) {
        D3D12_HEAP_PROPERTIES hp{};
        hp.Type = D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC rd{};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        rd.Width = static_cast<UINT64>(FRAME_COUNT) * kPostCbSlots * POST_CB_BYTES;
        rd.Height = 1;
        rd.DepthOrArraySize = 1;
        rd.MipLevels = 1;
        rd.SampleDesc.Count = 1;
        rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                __uuidof(ID3D12Resource), reinterpret_cast<void**>(&post_cb_upload_)))) {
            return false;
        }
        D3D12_RANGE rr{0, 0};
        if (FAILED(post_cb_upload_->Map(0, &rr, reinterpret_cast<void**>(&post_cb_mapped_)))) {
            return false;
        }
    }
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
        tex_trim_cap_ = GEN_TEX_SRV_BASE + GEN_TEX_COUNT + BLOOM_CHAIN_SRV_EXTRA;
        D3D12_HEAP_PROPERTIES hp{};
        hp.Type = D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC rd{};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        rd.Width = static_cast<UINT64>(tex_trim_cap_) * 16ull;
        rd.Height = 1; rd.DepthOrArraySize = 1; rd.MipLevels = 1; rd.SampleDesc.Count = 1;
        rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (SUCCEEDED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource),
                reinterpret_cast<void**>(&tex_trim_buf_)))) {
            D3D12_RANGE rr{0, 0};
            if (SUCCEEDED(tex_trim_buf_->Map(0, &rr, reinterpret_cast<void**>(&tex_trim_mapped_)))) {
                for (UINT k = 0; k < tex_trim_cap_; ++k) {
                    tex_trim_mapped_[k * 4 + 0] = 0.0f;
                    tex_trim_mapped_[k * 4 + 1] = 0.0f;
                    tex_trim_mapped_[k * 4 + 2] = 1.0f;
                    tex_trim_mapped_[k * 4 + 3] = 1.0f;
                }
            }
        }
    }
    sprite_i_ready_ = SUCCEEDED(hr) && tex_trim_buf_ != nullptr;
    return sprite_i_ready_;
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
