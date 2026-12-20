// renderer_parts/decos.inl — 装饰预载线程、装饰/轨道贴图按帧预算上传（来源 renderer.cpp 原 2278-2613 行）
void D3D12Renderer::stop_deco_preloader() {
    {
        std::lock_guard<std::mutex> lk(deco_pre_.mu);
        deco_pre_.stop = true;
    }
    deco_pre_.cv_work.notify_all();
    deco_pre_.cv_sync.notify_all();
    for (auto& th : deco_pre_.workers) {
        if (th.joinable()) th.join();
    }
    deco_pre_.workers.clear();
    deco_pre_.items.clear();
    deco_pre_.high_q.clear();
    deco_pre_.low_q.clear();
    deco_pre_.ready_order.clear();
    deco_pre_.ready_head = 0;
    deco_pre_.ready_bytes = 0;
    deco_pre_.ready_count = 0;
}

void D3D12Renderer::deco_pre_worker() {
    const HRESULT hr_com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IWICImagingFactory* fac = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac)))) {
        if (SUCCEEDED(hr_com)) CoUninitialize();
        return;
    }
    const UINT tex_cap = get_deco_tex_cap();

    for (;;) {
        int32_t id = -1;
        std::string full_utf8;
        {
            std::unique_lock<std::mutex> lk(deco_pre_.mu);
            deco_pre_.cv_work.wait(lk, [&] {
                if (deco_pre_.stop) return true;
                if (!deco_pre_.high_q.empty()) return deco_pre_.ready_bytes < 512ULL * 1024 * 1024;
                if (!deco_pre_.low_q.empty()) return deco_pre_.ready_count < 24 && deco_pre_.ready_bytes < 160ULL * 1024 * 1024;
                return false;
            });
            if (deco_pre_.stop) break;
            while (!deco_pre_.high_q.empty()) {
                int32_t cand = deco_pre_.high_q.front();
                deco_pre_.high_q.pop_front();
                if (cand >= 0 && static_cast<size_t>(cand) < deco_pre_.items.size() &&
                    deco_pre_.items[cand].state == DecoDecodeState::Queued) {
                    id = cand;
                    break;
                }
            }
            if (id < 0) {
                while (!deco_pre_.low_q.empty()) {
                    int32_t cand = deco_pre_.low_q.front();
                    deco_pre_.low_q.pop_front();
                    if (cand >= 0 && static_cast<size_t>(cand) < deco_pre_.items.size() &&
                        deco_pre_.items[cand].state == DecoDecodeState::Queued) {
                        id = cand;
                        break;
                    }
                }
            }
            if (id < 0) continue;
            deco_pre_.items[id].state = DecoDecodeState::Decoding;
            full_utf8 = deco_pre_.chart_dir + "\\" + deco_pre_.image_names[id];
        }

        UINT orig_w = 0, orig_h = 0, gpu_w = 0, gpu_h = 0;
        std::vector<uint8_t> pixels;
        std::vector<std::vector<uint8_t>> mips;
        size_t total_bytes = 0;
        bool ok = false;
        int wlen = MultiByteToWideChar(CP_UTF8, 0, full_utf8.c_str(), -1, nullptr, 0);
        if (wlen > 0) {
            std::wstring wpath(static_cast<size_t>(wlen - 1), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, full_utf8.c_str(), -1, wpath.data(), wlen);
            ok = decode_png_wic(fac, wpath, tex_cap, orig_w, orig_h, gpu_w, gpu_h, pixels);
            if (ok) {
                total_bytes = pixels.size();
                if (is_deco_mip_on() && std::max(gpu_w, gpu_h) >= 32) {
                    total_bytes += build_rgba_mips(pixels.data(), gpu_w, gpu_h, mips);
                }
            }
        }

        {
            std::lock_guard<std::mutex> lk(deco_pre_.mu);
            if (!deco_pre_.stop && ok) {
                DecodedImage& item = deco_pre_.items[id];
                item.orig_w = orig_w;
                item.orig_h = orig_h;
                item.gpu_w = gpu_w;
                item.gpu_h = gpu_h;
                item.rgba = std::move(pixels);
                item.mips = std::move(mips);
                item.total_bytes = total_bytes;
                item.state = DecoDecodeState::Ready;
                deco_pre_.ready_bytes += total_bytes;
                deco_pre_.ready_count += 1;
                deco_pre_.ready_order.push_back(id);
            } else if (!deco_pre_.stop) {
                deco_pre_.items[id].state = DecoDecodeState::Failed;
            }
        }
        deco_pre_.cv_sync.notify_all();
    }

    fac->Release();
    if (SUCCEEDED(hr_com)) CoUninitialize();
}

void D3D12Renderer::start_deco_preloader(const Chart& chart) {
    stop_deco_preloader();
    const size_t n = chart.image_names.size();
    if (n == 0) return;

    deco_pre_.stop = false;
    deco_pre_.chart_dir = chart.settings.chart_dir;
    deco_pre_.image_names = chart.image_names;
    deco_pre_.items.assign(n, DecodedImage{});

    std::vector<int32_t> first_floor(n, INT32_MAX);
    for (const auto& d : chart.decorations) {
        if (d.image_id >= 0 && static_cast<size_t>(d.image_id) < n) {
            first_floor[d.image_id] = std::min(first_floor[d.image_id], d.floor);
        }
    }
    std::vector<int32_t> order(n);
    for (size_t i = 0; i < n; ++i) order[i] = static_cast<int32_t>(i);
    std::stable_sort(order.begin(), order.end(), [&](int32_t a, int32_t b) {
        return first_floor[a] < first_floor[b];
    });

    for (int32_t id : order) {
        deco_pre_.items[id].state = DecoDecodeState::Queued;
        deco_pre_.low_q.push_back(id);
    }

    const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
    const unsigned nw = std::clamp<unsigned>(hw / 2, 2u, 4u);
    deco_pre_.workers.reserve(nw);
    for (unsigned i = 0; i < nw; ++i) {
        deco_pre_.workers.emplace_back([this] { deco_pre_worker(); });
    }
}

void D3D12Renderer::reset_chart_textures(const Chart& chart) {
    stop_deco_preloader();
    wait_for_gpu();
    release_bg_video();
    for (auto& gt : deco_textures_) {
        if (gt.res) { gt.res->Release(); gt.res = nullptr; }
    }
    for (auto& gt : track_textures_) {
        if (gt.res) { gt.res->Release(); gt.res = nullptr; }
    }
    deco_textures_.assign(chart.image_names.size(), GpuTexture{});
    track_textures_.assign(chart.track_textures.size(), GpuTexture{});
    tex_chart_ = &chart;
    next_srv_slot_ = 2 + BS_COUNT;
    start_deco_preloader(chart);
}

bool D3D12Renderer::upload_decoded_deco(int32_t image_id, UINT frame_idx, UINT orig_w, UINT orig_h,
                                        UINT gpu_w, UINT gpu_h, const uint8_t* rgba,
                                        const std::vector<std::vector<uint8_t>>* mips, GpuTexture& gt) {
    (void)image_id;
    if (next_srv_slot_ >= 2 + BS_COUNT + MAX_DECO_TEXTURES) return false;
    const double t0 = g_prof.on ? prof_now_ms() : 0.0;
    const double tu0 = prof_now_ms();
    if (!upload_rgba_texture(rgba, gpu_w, gpu_h, next_srv_slot_, frame_idx, gt, mips)) {
        return false;
    }
    gt.orig_w = orig_w;
    gt.orig_h = orig_h;
    gt.tried = true;
    next_srv_slot_++;
    const double dt_up = prof_now_ms() - tu0;
    frame_deco_up_ms_ += dt_up;
    if (g_prof.on) {
        const double dt = prof_now_ms() - t0;
        g_prof.deco_tex_ms += dt;
        g_prof.deco_tex_cnt++;
        if (dt > g_prof.deco_tex_max) g_prof.deco_tex_max = dt;
    }
    return true;
}

void D3D12Renderer::pump_deco_uploads(const Chart& chart, UINT frame_idx, double budget_ms) {
    if (tex_chart_ != &chart) reset_chart_textures(chart);
    static const bool sync_tex_env = EngineConfig::get().raw("HYPERORBIT_SYNCTEX") != nullptr;
    if (sync_tex_ || capture_dst_ != nullptr || sync_tex_env || budget_ms <= 0.0) return;

    while (frame_deco_up_ms_ < budget_ms && next_srv_slot_ < 2 + BS_COUNT + MAX_DECO_TEXTURES - 32) {
        int32_t id = -1;
        UINT orig_w = 0, orig_h = 0, gpu_w = 0, gpu_h = 0;
        std::vector<uint8_t> rgba;
        std::vector<std::vector<uint8_t>> mips;
        {
            std::lock_guard<std::mutex> lk(deco_pre_.mu);
            while (deco_pre_.ready_head < deco_pre_.ready_order.size()) {
                int32_t cand = deco_pre_.ready_order[deco_pre_.ready_head++];
                if (cand >= 0 && static_cast<size_t>(cand) < deco_pre_.items.size() &&
                    deco_pre_.items[cand].state == DecoDecodeState::Ready &&
                    !deco_textures_[cand].res) {
                    DecodedImage& item = deco_pre_.items[cand];
                    id = cand;
                    orig_w = item.orig_w;
                    orig_h = item.orig_h;
                    gpu_w = item.gpu_w;
                    gpu_h = item.gpu_h;
                    rgba = std::move(item.rgba);
                    mips = std::move(item.mips);
                    deco_pre_.ready_bytes -= item.total_bytes;
                    item.total_bytes = 0;
                    deco_pre_.ready_count -= 1;
                    item.state = DecoDecodeState::Uploaded;
                    break;
                }
            }
        }
        if (id < 0) break;
        deco_pre_.cv_work.notify_all();
        upload_decoded_deco(id, frame_idx, orig_w, orig_h, gpu_w, gpu_h, rgba.data(),
                            mips.empty() ? nullptr : &mips, deco_textures_[id]);
    }
}

int D3D12Renderer::ensure_deco_texture(const Chart& chart, int32_t image_id, UINT frame_idx, int& budget) {
    if (image_id < 0 || static_cast<size_t>(image_id) >= chart.image_names.size()) return -1;
    if (tex_chart_ != &chart) reset_chart_textures(chart);

    GpuTexture& gt = deco_textures_[image_id];
    if (gt.res) return image_id;
    if (gt.tried) return -1;
    if (budget <= 0 || next_srv_slot_ >= 2 + BS_COUNT + MAX_DECO_TEXTURES) return -1;

    static const bool sync_tex_env = EngineConfig::get().raw("HYPERORBIT_SYNCTEX") != nullptr;
    const bool sync_mode = sync_tex_ || (capture_dst_ != nullptr) || sync_tex_env;

    std::unique_lock<std::mutex> lk(deco_pre_.mu);
    if (static_cast<size_t>(image_id) < deco_pre_.items.size()) {
        DecodedImage& item = deco_pre_.items[image_id];
        if (sync_mode && item.state == DecoDecodeState::Decoding) {
            deco_pre_.cv_sync.wait(lk, [&] {
                return deco_pre_.stop || item.state != DecoDecodeState::Decoding;
            });
        }
        if (item.state == DecoDecodeState::Ready) {
            if (!sync_mode && frame_deco_up_ms_ >= 4.0) return -1;
            UINT orig_w = item.orig_w, orig_h = item.orig_h, gpu_w = item.gpu_w, gpu_h = item.gpu_h;
            std::vector<uint8_t> rgba = std::move(item.rgba);
            std::vector<std::vector<uint8_t>> mips = std::move(item.mips);
            deco_pre_.ready_bytes -= item.total_bytes;
            item.total_bytes = 0;
            deco_pre_.ready_count -= 1;
            item.state = DecoDecodeState::Uploaded;
            lk.unlock();
            deco_pre_.cv_work.notify_all();
            budget--;
            return upload_decoded_deco(image_id, frame_idx, orig_w, orig_h, gpu_w, gpu_h, rgba.data(),
                                       mips.empty() ? nullptr : &mips, gt) ? image_id : -1;
        }
        if (item.state == DecoDecodeState::Failed) {
            gt.tried = true;
            return -1;
        }
        if (!sync_mode) {
            if ((item.state == DecoDecodeState::Idle || item.state == DecoDecodeState::Queued) && !item.prioritized) {
                item.prioritized = true;
                if (item.state == DecoDecodeState::Idle) item.state = DecoDecodeState::Queued;
                deco_pre_.high_q.push_back(image_id);
                deco_pre_.cv_work.notify_one();
            }
            return -1;
        }
        // sync_mode and Idle/Queued: decode synchronously on main thread
        item.state = DecoDecodeState::Decoding;
    }
    lk.unlock();

    gt.tried = true;
    budget--;
    const double t_dt0 = g_prof.on ? prof_now_ms() : 0.0;

    std::string full_utf8 = chart.settings.chart_dir + "\\" + chart.image_names[image_id];
    int wlen = MultiByteToWideChar(CP_UTF8, 0, full_utf8.c_str(), -1, nullptr, 0);
    if (wlen <= 0) return -1;
    std::wstring wpath(static_cast<size_t>(wlen - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, full_utf8.c_str(), -1, wpath.data(), wlen);

    const bool ok_load = load_png_to_gpu(wpath, next_srv_slot_, frame_idx, gt, is_deco_mip_on());
    {
        std::lock_guard<std::mutex> lk2(deco_pre_.mu);
        if (static_cast<size_t>(image_id) < deco_pre_.items.size()) {
            deco_pre_.items[image_id].state = ok_load ? DecoDecodeState::Uploaded : DecoDecodeState::Failed;
        }
    }
    deco_pre_.cv_sync.notify_all();
    if (g_prof.on) {
        const double dt = prof_now_ms() - t_dt0;
        g_prof.deco_tex_ms += dt;
        g_prof.deco_tex_cnt++;
        if (dt > g_prof.deco_tex_max) g_prof.deco_tex_max = dt;
    }
    if (!ok_load) {
        return -1;
    }
    next_srv_slot_++;
    return image_id;
}

// ChangeTrack 的 trackTexture：与 ensure_deco_texture 同一套槽位分配（都在 2+BS_COUNT
// 之后的动态区），路径相对谱面目录，首帧按需上传，之后常驻。
int D3D12Renderer::ensure_track_texture(const Chart& chart, int32_t tex_id, UINT frame_idx, int& budget) {
    if (tex_id <= 0 || static_cast<size_t>(tex_id) > chart.track_textures.size()) return -1;
    if (tex_chart_ != &chart) reset_chart_textures(chart);
    if (track_textures_.size() < chart.track_textures.size())
        track_textures_.resize(chart.track_textures.size());
    GpuTexture& gt = track_textures_[static_cast<size_t>(tex_id) - 1];
    if (gt.tried) return gt.res ? tex_id : -1;
    if (budget <= 0 || next_srv_slot_ >= 2 + BS_COUNT + MAX_DECO_TEXTURES) return -1;

    gt.tried = true;
    budget--;

    std::string full_utf8 = chart.settings.chart_dir + "\\" + chart.track_textures[static_cast<size_t>(tex_id) - 1];
    int wlen = MultiByteToWideChar(CP_UTF8, 0, full_utf8.c_str(), -1, nullptr, 0);
    if (wlen <= 0) return -1;
    std::wstring wpath(static_cast<size_t>(wlen - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, full_utf8.c_str(), -1, wpath.data(), wlen);
    if (!load_png_to_gpu(wpath, next_srv_slot_, frame_idx, gt)) return -1;
    next_srv_slot_++;
    std::printf("[TrackTex] loaded %s (%ux%u)\n", chart.track_textures[static_cast<size_t>(tex_id) - 1].c_str(),
                gt.orig_w, gt.orig_h);
    return tex_id;
}
