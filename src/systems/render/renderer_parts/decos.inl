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
    for (auto& item : deco_pre_.items) {
        if (item.gpu_res) { item.gpu_res->Release(); item.gpu_res = nullptr; }
        if (item.up_buf) { item.up_buf->Release(); item.up_buf = nullptr; }
    }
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
        float trim[4] = {0.0f, 0.0f, 1.0f, 1.0f};
        bool has_trim = false;
        ID3D12Resource* gpu_res = nullptr;
        ID3D12Resource* up_buf = nullptr;
        std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> fps;
        UINT mip_count = 0;
        int wlen = MultiByteToWideChar(CP_UTF8, 0, full_utf8.c_str(), -1, nullptr, 0);
        if (wlen > 0) {
            std::wstring wpath(static_cast<size_t>(wlen - 1), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, full_utf8.c_str(), -1, wpath.data(), wlen);
            ok = decode_png_wic(fac, wpath, tex_cap, orig_w, orig_h, gpu_w, gpu_h, pixels);
            if (ok) {
                compute_alpha_trim(pixels.data(), gpu_w, gpu_h, trim);
                has_trim = true;
                total_bytes = pixels.size();
                if (is_deco_mip_on() && std::max(gpu_w, gpu_h) >= 32) {
                    total_bytes += build_rgba_mips(pixels.data(), gpu_w, gpu_h, mips);
                }
                if (device_) {
                    const UINT mc = mips.empty() ? 1u : static_cast<UINT>(1 + mips.size());
                    D3D12_RESOURCE_DESC td{};
                    td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
                    td.Width = gpu_w;
                    td.Height = gpu_h;
                    td.DepthOrArraySize = 1;
                    td.MipLevels = static_cast<UINT16>(mc);
                    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                    td.SampleDesc.Count = 1;
                    D3D12_HEAP_PROPERTIES hp_def{};
                    hp_def.Type = D3D12_HEAP_TYPE_DEFAULT;
                    if (SUCCEEDED(device_->CreateCommittedResource(&hp_def, D3D12_HEAP_FLAG_NONE, &td,
                            D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource),
                            reinterpret_cast<void**>(&gpu_res)))) {
                        fps.resize(mc);
                        std::vector<UINT> nrows(mc);
                        std::vector<UINT64> rbytes(mc);
                        UINT64 up_bytes = 0;
                        device_->GetCopyableFootprints(&td, 0, mc, 0, fps.data(), nrows.data(), rbytes.data(), &up_bytes);
                        D3D12_HEAP_PROPERTIES hp_up{};
                        hp_up.Type = D3D12_HEAP_TYPE_UPLOAD;
                        D3D12_RESOURCE_DESC ud{};
                        ud.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
                        ud.Width = up_bytes;
                        ud.Height = 1;
                        ud.DepthOrArraySize = 1;
                        ud.MipLevels = 1;
                        ud.SampleDesc.Count = 1;
                        ud.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
                        if (SUCCEEDED(device_->CreateCommittedResource(&hp_up, D3D12_HEAP_FLAG_NONE, &ud,
                                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource),
                                reinterpret_cast<void**>(&up_buf)))) {
                            uint8_t* mapped = nullptr;
                            D3D12_RANGE rr{0, 0};
                            if (SUCCEEDED(up_buf->Map(0, &rr, reinterpret_cast<void**>(&mapped)))) {
                                for (UINT m = 0; m < mc; ++m) {
                                    const uint8_t* srcpix = (m == 0) ? pixels.data() : mips[m - 1].data();
                                    const UINT mw = fps[m].Footprint.Width, mh = fps[m].Footprint.Height;
                                    const size_t sp = static_cast<size_t>(mw) * 4;
                                    for (UINT y = 0; y < mh; ++y) {
                                        std::memcpy(mapped + fps[m].Offset + static_cast<size_t>(y) * fps[m].Footprint.RowPitch,
                                                    srcpix + static_cast<size_t>(y) * sp, sp);
                                    }
                                }
                                up_buf->Unmap(0, nullptr);
                                mip_count = mc;
                                pixels.clear(); pixels.shrink_to_fit();
                                mips.clear(); mips.shrink_to_fit();
                            } else {
                                up_buf->Release(); up_buf = nullptr;
                                gpu_res->Release(); gpu_res = nullptr;
                                fps.clear();
                            }
                        } else {
                            gpu_res->Release(); gpu_res = nullptr;
                            fps.clear();
                        }
                    }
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
                for (int k = 0; k < 4; ++k) item.trim[k] = trim[k];
                item.has_trim = has_trim;
                item.gpu_res = gpu_res;
                item.up_buf = up_buf;
                item.fps = std::move(fps);
                item.mip_count = mip_count;
                item.state = DecoDecodeState::Ready;
                deco_pre_.ready_bytes += total_bytes;
                deco_pre_.ready_count += 1;
                deco_pre_.ready_order.push_back(id);
            } else {
                if (gpu_res) gpu_res->Release();
                if (up_buf) up_buf->Release();
                if (!deco_pre_.stop) {
                    deco_pre_.items[id].state = DecoDecodeState::Failed;
                }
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

void D3D12Renderer::flush_retired_textures(UINT frame_idx) {
    if (frame_idx >= FRAME_COUNT) return;
    if (tex_up_frame_end_[frame_idx] > tex_up_tail_) {
        tex_up_tail_ = tex_up_frame_end_[frame_idx];
    }
    for (ID3D12Resource* r : retired_tex_res_[frame_idx]) {
        if (r) r->Release();
    }
    retired_tex_res_[frame_idx].clear();
}

UINT D3D12Renderer::alloc_deco_srv_slot(UINT frame_idx, int32_t owner_id) {
    if (deco_slot_owner_.size() != MAX_DECO_TEXTURES) {
        deco_slot_owner_.assign(MAX_DECO_TEXTURES, -1);
    }
    if (next_srv_slot_ < 2 + BS_COUNT + MAX_DECO_TEXTURES) {
        const UINT slot = next_srv_slot_++;
        deco_slot_owner_[slot - (2 + BS_COUNT)] = owner_id;
        return slot;
    }
    int32_t best_idx = -1;
    uint64_t best_frame = UINT64_MAX;
    for (size_t i = 0; i < deco_slot_owner_.size(); ++i) {
        const int32_t own = deco_slot_owner_[i];
        if (own < 0 || static_cast<size_t>(own) >= deco_textures_.size()) continue;
        const GpuTexture& old_gt = deco_textures_[static_cast<size_t>(own)];
        if (!old_gt.res) continue;
        if (old_gt.last_used_frame + FRAME_COUNT >= tex_frame_counter_) continue;
        if (old_gt.last_used_frame < best_frame) {
            best_frame = old_gt.last_used_frame;
            best_idx = static_cast<int32_t>(i);
        }
    }
    if (best_idx < 0) return UINT_MAX;
    const int32_t old_id = deco_slot_owner_[static_cast<size_t>(best_idx)];
    GpuTexture& old_gt = deco_textures_[static_cast<size_t>(old_id)];
    if (old_gt.res) {
        retired_tex_res_[frame_idx].push_back(old_gt.res);
        old_gt.res = nullptr;
    }
    old_gt.tried = false;
    {
        std::lock_guard<std::mutex> lk(deco_pre_.mu);
        if (static_cast<size_t>(old_id) < deco_pre_.items.size()) {
            deco_pre_.items[static_cast<size_t>(old_id)].state = DecoDecodeState::Idle;
        }
    }
    deco_slot_owner_[static_cast<size_t>(best_idx)] = owner_id;
    return 2 + BS_COUNT + static_cast<UINT>(best_idx);
}

void D3D12Renderer::reset_chart_textures(const Chart& chart) {
    stop_deco_preloader();
    wait_for_gpu();
    release_bg_video();
    for (UINT i = 0; i < FRAME_COUNT; ++i) flush_retired_textures(i);
    tex_up_head_ = 0;
    tex_up_tail_ = 0;
    for (UINT i = 0; i < FRAME_COUNT; ++i) tex_up_frame_end_[i] = 0;
    for (auto& gt : deco_textures_) {
        if (gt.res) { gt.res->Release(); gt.res = nullptr; }
    }
    for (auto& gt : track_textures_) {
        if (gt.res) { gt.res->Release(); gt.res = nullptr; }
    }
    for (auto& tt : text_textures_) {
        if (tt.tex.res) { tt.tex.res->Release(); tt.tex.res = nullptr; }
    }
    text_textures_.clear();
    text_tex_idx_.clear();
    deco_textures_.assign(chart.image_names.size(), GpuTexture{});
    deco_img_dims_.assign(chart.image_names.size(), {0u, 0u});
    track_textures_.assign(chart.track_textures.size(), GpuTexture{});
    deco_slot_owner_.assign(MAX_DECO_TEXTURES, -1);
    tex_chart_ = &chart;
    next_srv_slot_ = 2 + BS_COUNT;
    start_deco_preloader(chart);
}

bool D3D12Renderer::upload_prepared_deco(int32_t image_id, UINT frame_idx, UINT orig_w, UINT orig_h,
                                         UINT gpu_w, UINT gpu_h, ID3D12Resource* gpu_res, ID3D12Resource* up_buf,
                                         const std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT>& fps, UINT mip_count,
                                         GpuTexture& gt, std::vector<D3D12_RESOURCE_BARRIER>* batch_barriers,
                                         const float* pre_trim) {
    if (!gpu_res || !up_buf || mip_count == 0) {
        if (gpu_res) gpu_res->Release();
        if (up_buf) up_buf->Release();
        return false;
    }
    const UINT slot = alloc_deco_srv_slot(frame_idx, image_id);
    if (slot == UINT_MAX) {
        gpu_res->Release();
        up_buf->Release();
        return false;
    }
    const double t0 = g_prof.on ? prof_now_ms() : 0.0;
    const double tu0 = prof_now_ms();
    gt.res = gpu_res;
    for (UINT m = 0; m < mip_count; ++m) {
        D3D12_TEXTURE_COPY_LOCATION dst_loc{};
        dst_loc.pResource = gt.res;
        dst_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst_loc.SubresourceIndex = m;
        D3D12_TEXTURE_COPY_LOCATION src_loc{};
        src_loc.pResource = up_buf;
        src_loc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src_loc.PlacedFootprint = fps[m];
        cmd_->CopyTextureRegion(&dst_loc, 0, 0, 0, &src_loc, nullptr);
    }
    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = gt.res;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
    b.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    if (batch_barriers) {
        batch_barriers->push_back(b);
    } else {
        cmd_->ResourceBarrier(1, &b);
    }
    upload_trash_[frame_idx].push_back(up_buf);
    if (pre_trim != nullptr) {
        set_tex_trim(slot, pre_trim[0], pre_trim[1], pre_trim[2], pre_trim[3]);
    } else {
        set_tex_trim(slot, 0.0f, 0.0f, 1.0f, 1.0f);
    }
    D3D12_CPU_DESCRIPTOR_HANDLE cpu_h = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    cpu_h.ptr += static_cast<SIZE_T>(slot) * srv_inc_;
    D3D12_SHADER_RESOURCE_VIEW_DESC srvd{};
    srvd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvd.Texture2D.MipLevels = mip_count;
    device_->CreateShaderResourceView(gt.res, &srvd, cpu_h);
    gt.orig_w = orig_w;
    gt.orig_h = orig_h;
    if (static_cast<size_t>(image_id) < deco_img_dims_.size()) {
        deco_img_dims_[static_cast<size_t>(image_id)] = {orig_w, orig_h};
    }
    gt.srv_slot = slot;
    gt.tried = true;
    gt.last_used_frame = tex_frame_counter_;
    frame_deco_up_ms_ += prof_now_ms() - tu0;
    if (g_prof.on) {
        const double dt = prof_now_ms() - t0;
        g_prof.deco_tex_ms += dt;
        g_prof.deco_tex_cnt++;
        if (dt > g_prof.deco_tex_max) g_prof.deco_tex_max = dt;
    }
    return true;
}

bool D3D12Renderer::upload_decoded_deco(int32_t image_id, UINT frame_idx, UINT orig_w, UINT orig_h,
                                        UINT gpu_w, UINT gpu_h, const uint8_t* rgba,
                                        const std::vector<std::vector<uint8_t>>* mips, GpuTexture& gt,
                                        std::vector<D3D12_RESOURCE_BARRIER>* batch_barriers,
                                        const float* pre_trim) {
    const UINT slot = alloc_deco_srv_slot(frame_idx, image_id);
    if (slot == UINT_MAX) return false;
    const double t0 = g_prof.on ? prof_now_ms() : 0.0;
    const double tu0 = prof_now_ms();
    if (!upload_rgba_texture(rgba, gpu_w, gpu_h, slot, frame_idx, gt, mips, batch_barriers,
                             DXGI_FORMAT_R8G8B8A8_UNORM, pre_trim)) {
        deco_slot_owner_[slot - (2 + BS_COUNT)] = -1;
        return false;
    }
    gt.orig_w = orig_w;
    gt.orig_h = orig_h;
    if (static_cast<size_t>(image_id) < deco_img_dims_.size()) {
        deco_img_dims_[static_cast<size_t>(image_id)] = {orig_w, orig_h};
    }
    gt.tried = true;
    gt.last_used_frame = tex_frame_counter_;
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

    deco_upload_barriers_.clear();
    while (frame_deco_up_ms_ < budget_ms && next_srv_slot_ < 2 + BS_COUNT + MAX_DECO_TEXTURES - 32) {
        int32_t id = -1;
        UINT orig_w = 0, orig_h = 0, gpu_w = 0, gpu_h = 0;
        std::vector<uint8_t> rgba;
        std::vector<std::vector<uint8_t>> mips;
        float trim[4] = {0.0f, 0.0f, 1.0f, 1.0f};
        bool has_trim = false;
        ID3D12Resource* gpu_res = nullptr;
        ID3D12Resource* up_buf = nullptr;
        std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> fps;
        UINT mip_count = 0;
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
                    for (int k = 0; k < 4; ++k) trim[k] = item.trim[k];
                    has_trim = item.has_trim;
                    gpu_res = item.gpu_res; item.gpu_res = nullptr;
                    up_buf = item.up_buf; item.up_buf = nullptr;
                    fps = std::move(item.fps);
                    mip_count = item.mip_count; item.mip_count = 0;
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
        if (gpu_res && up_buf) {
            upload_prepared_deco(id, frame_idx, orig_w, orig_h, gpu_w, gpu_h, gpu_res, up_buf, fps, mip_count,
                                 deco_textures_[id], &deco_upload_barriers_, has_trim ? trim : nullptr);
        } else {
            upload_decoded_deco(id, frame_idx, orig_w, orig_h, gpu_w, gpu_h, rgba.data(),
                                mips.empty() ? nullptr : &mips, deco_textures_[id], &deco_upload_barriers_,
                                has_trim ? trim : nullptr);
        }
    }
    if (!deco_upload_barriers_.empty()) {
        cmd_->ResourceBarrier(static_cast<UINT>(deco_upload_barriers_.size()), deco_upload_barriers_.data());
        deco_upload_barriers_.clear();
    }
}

int D3D12Renderer::ensure_deco_texture(const Chart& chart, int32_t image_id, UINT frame_idx, int& budget) {
    if (image_id < 0 || static_cast<size_t>(image_id) >= chart.image_names.size()) return -1;
    if (tex_chart_ != &chart) reset_chart_textures(chart);

    GpuTexture& gt = deco_textures_[image_id];
    if (gt.res) { gt.last_used_frame = tex_frame_counter_; return image_id; }
    if (gt.tried) return -1;
    if (budget <= 0) return -1;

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
            float trim[4] = {0.0f, 0.0f, 1.0f, 1.0f};
            for (int k = 0; k < 4; ++k) trim[k] = item.trim[k];
            const bool has_trim = item.has_trim;
            ID3D12Resource* gpu_res = item.gpu_res; item.gpu_res = nullptr;
            ID3D12Resource* up_buf = item.up_buf; item.up_buf = nullptr;
            std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> fps = std::move(item.fps);
            const UINT mip_count = item.mip_count; item.mip_count = 0;
            deco_pre_.ready_bytes -= item.total_bytes;
            item.total_bytes = 0;
            deco_pre_.ready_count -= 1;
            item.state = DecoDecodeState::Uploaded;
            lk.unlock();
            deco_pre_.cv_work.notify_all();
            budget--;
            if (gpu_res && up_buf) {
                return upload_prepared_deco(image_id, frame_idx, orig_w, orig_h, gpu_w, gpu_h, gpu_res, up_buf, fps,
                                            mip_count, gt, nullptr, has_trim ? trim : nullptr) ? image_id : -1;
            }
            return upload_decoded_deco(image_id, frame_idx, orig_w, orig_h, gpu_w, gpu_h, rgba.data(),
                                       mips.empty() ? nullptr : &mips, gt, nullptr,
                                       has_trim ? trim : nullptr) ? image_id : -1;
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

    const UINT slot = alloc_deco_srv_slot(frame_idx, image_id);
    if (slot == UINT_MAX) {
        gt.tried = false;
        return -1;
    }
    const bool ok_load = load_png_to_gpu(wpath, slot, frame_idx, gt, is_deco_mip_on());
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
        deco_slot_owner_[slot - (2 + BS_COUNT)] = -1;
        return -1;
    }
    gt.last_used_frame = tex_frame_counter_;
    return image_id;
}

// ChangeTrack 的 trackTexture：与 ensure_deco_texture 同一套槽位分配（都在 2+BS_COUNT
// 之后的动态区），路径相对谱面目录，首帧按需上传，之后常驻（owner_id=-2 永不淘汰）。
int D3D12Renderer::ensure_track_texture(const Chart& chart, int32_t tex_id, UINT frame_idx, int& budget) {
    if (tex_id <= 0 || static_cast<size_t>(tex_id) > chart.track_textures.size()) return -1;
    if (tex_chart_ != &chart) reset_chart_textures(chart);
    if (track_textures_.size() < chart.track_textures.size())
        track_textures_.resize(chart.track_textures.size());
    GpuTexture& gt = track_textures_[static_cast<size_t>(tex_id) - 1];
    if (gt.tried) return gt.res ? tex_id : -1;
    if (budget <= 0) return -1;

    const UINT slot = alloc_deco_srv_slot(frame_idx, -2);
    if (slot == UINT_MAX) return -1;
    gt.tried = true;
    budget--;

    std::string full_utf8 = chart.settings.chart_dir + "\\" + chart.track_textures[static_cast<size_t>(tex_id) - 1];
    int wlen = MultiByteToWideChar(CP_UTF8, 0, full_utf8.c_str(), -1, nullptr, 0);
    if (wlen <= 0) { deco_slot_owner_[slot - (2 + BS_COUNT)] = -1; return -1; }
    std::wstring wpath(static_cast<size_t>(wlen - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, full_utf8.c_str(), -1, wpath.data(), wlen);
    if (!load_png_to_gpu(wpath, slot, frame_idx, gt)) { deco_slot_owner_[slot - (2 + BS_COUNT)] = -1; return -1; }
    std::printf("[TrackTex] loaded %s (%ux%u)\n", chart.track_textures[static_cast<size_t>(tex_id) - 1].c_str(),
                gt.orig_w, gt.orig_h);
    return tex_id;
}
