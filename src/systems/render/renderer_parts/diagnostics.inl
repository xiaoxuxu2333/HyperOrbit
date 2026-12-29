// renderer_parts/diagnostics.inl — 读回 buffer、Bloom 读回、render_and_capture、shutdown（来源 renderer.cpp 原 9738-9916 行）
#include <psapi.h>

bool D3D12Renderer::query_vram_mb(double& usage_mb, double& budget_mb) const {
    if (!adapter3_) return false;
    DXGI_QUERY_VIDEO_MEMORY_INFO vi{};
    if (FAILED(adapter3_->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &vi))) return false;
    usage_mb = static_cast<double>(vi.CurrentUsage) / 1048576.0;
    budget_mb = static_cast<double>(vi.Budget) / 1048576.0;
    return true;
}

void D3D12Renderer::sample_device_mem(FrameProf& prof) {
    if (adapter3_) {
        DXGI_QUERY_VIDEO_MEMORY_INFO vi{};
        if (SUCCEEDED(adapter3_->QueryVideoMemoryInfo(0, DXGI_MEMORY_SEGMENT_GROUP_LOCAL, &vi))) {
            prof.vram_mb = static_cast<double>(vi.CurrentUsage) / 1048576.0;
            prof.vram_budget_mb = static_cast<double>(vi.Budget) / 1048576.0;
        }
    }
    // 主机侧工作集：显存看不见的那一半（谱面 tiles、贴图 CPU 副本、粒子/弹字向量）全在这里。
    //   显存稳、RSS 一路涨，就是纯 CPU 侧泄漏，那种回退在帧时上只会表现为"跑久了才卡"。
    PROCESS_MEMORY_COUNTERS_EX pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
        prof.rss_mb = static_cast<double>(pmc.WorkingSetSize) / 1048576.0;
    }
}

bool D3D12Renderer::ensure_readback_buf() {
    UINT row_pitch = ((static_cast<UINT>(width_) * 4u) + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u) & ~(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u);
    UINT64 needed = static_cast<UINT64>(row_pitch) * static_cast<UINT64>(height_);
    if (readback_buf_ && readback_size_ >= needed && readback_row_pitch_ == row_pitch) return true;
    if (readback_buf_) { wait_for_gpu(); readback_buf_->Release(); readback_buf_ = nullptr; }

    readback_row_pitch_ = row_pitch;
    readback_size_ = needed;

    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = needed;
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    return SUCCEEDED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
        D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&readback_buf_)));
}

bool D3D12Renderer::ensure_bloom_readback() {
    if (!bloom_rt_ || bloom_tw_ == 0 || bloom_th_ == 0) return false;
    // 6.533：A 靶改 R16G16B16A16_FLOAT ⇒ 8 B/px（旧 UNORM8 是 4 B/px）
    const UINT rp = ((bloom_tw_ * 8u) + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u) & ~(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u);
    if (bloom_readback_ && bloom_rb_pitch_ == rp && bloom_rb_w_ == bloom_tw_ && bloom_rb_h_ == bloom_th_) return true;
    if (bloom_readback_) { wait_for_gpu(); bloom_readback_->Release(); bloom_readback_ = nullptr; }
    bloom_rb_pitch_ = rp;
    bloom_rb_w_ = bloom_tw_;
    bloom_rb_h_ = bloom_th_;
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = static_cast<UINT64>(rp) * bloom_th_;
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    return SUCCEEDED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
        D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&bloom_readback_)));
}

bool D3D12Renderer::render_and_capture(const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, const HudStats& hud, std::vector<uint8_t>& out_rgba, const CameraState* prev_cam) {
    capture_dst_ = &out_rgba;
    render(chart, cam, user_zoom, ap, false, hud, prev_cam);
    capture_dst_ = nullptr;
    if (out_rgba.empty()) {
        std::fprintf(stderr, "[Capture] empty: readback=%p device_reason=0x%08lX\n",
                     static_cast<void*>(readback_buf_),
                     device_ ? static_cast<unsigned long>(device_->GetDeviceRemovedReason()) : 0ul);
    }
    return !out_rgba.empty();
}

void D3D12Renderer::shutdown() {
    stop_deco_preloader();
    hud_fps_insts_.clear();
    hud_sys_insts_.clear();
    for (int& k : hud_fps_key_) k = -1;
    for (int i = 0; i < 5; ++i) hud_sys_key_[i] = -2;
    hud_sys_key_[5] = -1;
    wait_for_gpu();
    if (swapchain_) {
        BOOL dxgi_fs = FALSE;
        if (SUCCEEDED(swapchain_->GetFullscreenState(&dxgi_fs, nullptr)) && dxgi_fs) {
            in_fs_transition_ = true;
            swapchain_->SetFullscreenState(FALSE, nullptr);
            in_fs_transition_ = false;
        }
    }
    fullscreen_ = false;
    fullscreen_dxgi_ = false;
    // 6.677：GPU 计时环随渲染器一起释放（wait_for_gpu 之后才动，避免还在飞的顶层命令）
    if (ts_readback_) { ts_readback_->Release(); ts_readback_ = nullptr; }
    if (ts_heap_) { ts_heap_->Release(); ts_heap_ = nullptr; }
    ts_cap_ = 0;
    ts_freq_ = 0;
    ts_ready_ = false;
    release_bg_video();
    release_tile_cache();
    if (quad_ib_) { quad_ib_->Release(); quad_ib_ = nullptr; }
    if (ident_slots_) {
        ident_slots_->Unmap(0, nullptr);
        ident_slots_->Release();
        ident_slots_ = nullptr;
        ident_slots_mapped_ = nullptr;
    }
    ident_slots_cap_ = 0;
    for (UINT i = 0; i < OVERVIEW_LEVELS; ++i) {
        if (overview_tex_[i]) { overview_tex_[i]->Release(); overview_tex_[i] = nullptr; }
    }
    overview_ready_ = false;
    overview_tried_ = false;
    overview_chart_ = nullptr;
    if (popup_upload_) {
        popup_upload_->Unmap(0, nullptr);
        popup_upload_->Release();
        popup_upload_ = nullptr;
        popup_mapped_ = nullptr;
    }
    if (inst_upload_) {
        inst_upload_->Unmap(0, nullptr);
        inst_upload_->Release();
        inst_upload_ = nullptr;
        inst_mapped_ = nullptr;
    }
    if (pso_) { pso_->Release(); pso_ = nullptr; }
    if (pso_far_) { pso_far_->Release(); pso_far_ = nullptr; }
    if (pso_far_opaque_) { pso_far_opaque_->Release(); pso_far_opaque_ = nullptr; }
    if (root_sig_) { root_sig_->Release(); root_sig_ = nullptr; }
    if (post_pso_) { post_pso_->Release(); post_pso_ = nullptr; }
    if (post_pso_half_) { post_pso_half_->Release(); post_pso_half_ = nullptr; }
    if (post_bloom_blur_pso_) { post_bloom_blur_pso_->Release(); post_bloom_blur_pso_ = nullptr; }
    if (post_bloom_bright_pso_) { post_bloom_bright_pso_->Release(); post_bloom_bright_pso_ = nullptr; }
    if (post_bloom_combine_pso_) { post_bloom_combine_pso_->Release(); post_bloom_combine_pso_ = nullptr; }
    if (post_mb_pso_) { post_mb_pso_->Release(); post_mb_pso_ = nullptr; }
    if (post_mb_vel_pso_) { post_mb_vel_pso_->Release(); post_mb_vel_pso_ = nullptr; }
    if (post_single_pso_) { post_single_pso_->Release(); post_single_pso_ = nullptr; }
    if (post_movie_pso_) { post_movie_pso_->Release(); post_movie_pso_ = nullptr; }
    if (post_blur_blurry_pso_) { post_blur_blurry_pso_->Release(); post_blur_blurry_pso_ = nullptr; }
    if (post_blur_gauss_pso_) { post_blur_gauss_pso_->Release(); post_blur_gauss_pso_ = nullptr; }
    if (post_blur_focus_pso_) { post_blur_focus_pso_->Release(); post_blur_focus_pso_ = nullptr; }
    if (post_vhs_pso_) { post_vhs_pso_->Release(); post_vhs_pso_ = nullptr; }
    if (post_fast_tail_pso_) { post_fast_tail_pso_->Release(); post_fast_tail_pso_ = nullptr; }
    if (post_cb_upload_) {
        post_cb_upload_->Unmap(0, nullptr);
        post_cb_upload_->Release();
        post_cb_upload_ = nullptr;
        post_cb_mapped_ = nullptr;
    }
    if (post_root_sig_) { post_root_sig_->Release(); post_root_sig_ = nullptr; }
    if (sprite_pso_alpha_) { sprite_pso_alpha_->Release(); sprite_pso_alpha_ = nullptr; }
    if (sprite_pso_alpha_point_) { sprite_pso_alpha_point_->Release(); sprite_pso_alpha_point_ = nullptr; }
    if (sprite_pso_add_) { sprite_pso_add_->Release(); sprite_pso_add_ = nullptr; }
    if (sprite_pso_screen_) { sprite_pso_screen_->Release(); sprite_pso_screen_ = nullptr; }
    if (sprite_pso_mul_) { sprite_pso_mul_->Release(); sprite_pso_mul_ = nullptr; }
    if (sprite_pso_diff_) { sprite_pso_diff_->Release(); sprite_pso_diff_ = nullptr; }
    if (sprite_pso_blend_) { sprite_pso_blend_->Release(); sprite_pso_blend_ = nullptr; }
    if (sprite_pso_mask_write_) { sprite_pso_mask_write_->Release(); sprite_pso_mask_write_ = nullptr; }
    if (sprite_blend_root_sig_) { sprite_blend_root_sig_->Release(); sprite_blend_root_sig_ = nullptr; }
    if (sprite_root_sig_) { sprite_root_sig_->Release(); sprite_root_sig_ = nullptr; }
    if (sprite_i_pso_alpha_) { sprite_i_pso_alpha_->Release(); sprite_i_pso_alpha_ = nullptr; }
    if (sprite_i_pso_premul_) { sprite_i_pso_premul_->Release(); sprite_i_pso_premul_ = nullptr; }
    if (sprite_i_pso_add_) { sprite_i_pso_add_->Release(); sprite_i_pso_add_ = nullptr; }
    if (sprite_i_pso_screen_) { sprite_i_pso_screen_->Release(); sprite_i_pso_screen_ = nullptr; }
    if (sprite_i_pso_mul_) { sprite_i_pso_mul_->Release(); sprite_i_pso_mul_ = nullptr; }
    if (sprite_i_pso_diff_) { sprite_i_pso_diff_->Release(); sprite_i_pso_diff_ = nullptr; }
    if (sprite_i_root_sig_) { sprite_i_root_sig_->Release(); sprite_i_root_sig_ = nullptr; }
    if (sprite_i_upload_) {
        sprite_i_upload_->Unmap(0, nullptr);
        sprite_i_upload_->Release();
        sprite_i_upload_ = nullptr;
        sprite_i_mapped_ = nullptr;
    }
    sprite_i_cap_ = 0;
    if (popup_pso_) { popup_pso_->Release(); popup_pso_ = nullptr; }
    if (popup_root_sig_) { popup_root_sig_->Release(); popup_root_sig_ = nullptr; }
    if (popup_pos_upload_) {
        popup_pos_upload_->Unmap(0, nullptr);
        popup_pos_upload_->Release();
        popup_pos_upload_ = nullptr;
        popup_pos_mapped_ = nullptr;
    }
    popup_pos_cap_ = 0;
    if (popup_xy_ring_) {
        popup_xy_ring_->Unmap(0, nullptr);
        popup_xy_ring_->Release();
        popup_xy_ring_ = nullptr;
        popup_xy_ring_mapped_ = nullptr;
    }
    popup_xy_ring_cap_ = 0;
    popup_xy_cpu_.clear();
    popup_g_ring_.clear();
    popup_chunks_ring_.clear();
    popup_batches_.clear();
    popup_head_ = 0;
    popup_tail_ = 0;
    if (tex_trim_buf_) {
        tex_trim_buf_->Unmap(0, nullptr);
        tex_trim_buf_->Release();
        tex_trim_buf_ = nullptr;
        tex_trim_mapped_ = nullptr;
    }
    tex_trim_cap_ = 0;
    if (hold_pso_) { hold_pso_->Release(); hold_pso_ = nullptr; }
    if (hold_root_sig_) { hold_root_sig_->Release(); hold_root_sig_ = nullptr; }
    if (hold_vb_upload_) {
        hold_vb_upload_->Unmap(0, nullptr);
        hold_vb_upload_->Release();
        hold_vb_upload_ = nullptr;
        hold_vb_mapped_ = nullptr;
    }
    hold_vb_cap_ = 0;
    for (int i = 0; i < BS_COUNT; ++i) {
        if (builtin_sprites_[i].res) { builtin_sprites_[i].res->Release(); builtin_sprites_[i].res = nullptr; }
    }
    builtin_sprites_loaded_ = false;
    if (hud_font_tex_.res) { hud_font_tex_.res->Release(); hud_font_tex_.res = nullptr; }
    hud_font_loaded_ = false;
    hud_font_ready_ = false;
    if (noise_tex_.res) { noise_tex_.res->Release(); noise_tex_.res = nullptr; }
    if (snow_tex_.res) { snow_tex_.res->Release(); snow_tex_.res = nullptr; }
    if (rain_tex_.res) { rain_tex_.res->Release(); rain_tex_.res = nullptr; }
    if (static_noise_tex_.res) { static_noise_tex_.res->Release(); static_noise_tex_.res = nullptr; }
    if (vhs1_tex_.res) { vhs1_tex_.res->Release(); vhs1_tex_.res = nullptr; }
    if (vhs2_tex_.res) { vhs2_tex_.res->Release(); vhs2_tex_.res = nullptr; }
    if (fly_tex_.res) { fly_tex_.res->Release(); fly_tex_.res = nullptr; }
    for (int i = 0; i < GEN_TEX_COUNT; ++i) {
        if (gen_tex_[i].res) { gen_tex_[i].res->Release(); gen_tex_[i].res = nullptr; }
    }
    for (auto& gt : deco_textures_) {
        if (gt.res) { gt.res->Release(); gt.res = nullptr; }
    }
    deco_textures_.clear();
    for (auto& gt : track_textures_) {
        if (gt.res) { gt.res->Release(); gt.res = nullptr; }
    }
    track_textures_.clear();
    for (auto& tt : text_textures_) {
        if (tt.tex.res) { tt.tex.res->Release(); tt.tex.res = nullptr; }
    }
    text_textures_.clear();
    text_tex_idx_.clear();
    text_tex_free_.clear();
    for (UINT i = 0; i < FRAME_COUNT; ++i) {
        for (ID3D12Resource* r : upload_trash_[i]) {
            if (r) r->Release();
        }
        upload_trash_[i].clear();
    }
    if (wic_factory_) {
        static_cast<IWICImagingFactory*>(wic_factory_)->Release();
        wic_factory_ = nullptr;
    }
    if (text_gdi_dc_) SelectObject(text_gdi_dc_, GetStockObject(DEFAULT_GUI_FONT));
    for (auto& kv : text_gdi_fonts_) {
        if (kv.second) DeleteObject(kv.second);
    }
    text_gdi_fonts_.clear();
    text_gdi_font_last_.clear();
    if (text_dib_) {
        DeleteObject(text_dib_);
        text_dib_ = nullptr;
        text_dib_bits_ = nullptr;
        text_dib_w_ = 0;
        text_dib_h_ = 0;
    }
    if (text_gdi_dc_) {
        DeleteDC(text_gdi_dc_);
        text_gdi_dc_ = nullptr;
    }
    if (tex_up_ring_) {
        tex_up_ring_->Unmap(0, nullptr);
        tex_up_ring_->Release();
        tex_up_ring_ = nullptr;
        tex_up_mapped_ = nullptr;
    }
    tex_up_head_ = 0;
    tex_up_tail_ = 0;
    for (UINT i = 0; i < FRAME_COUNT; ++i) tex_up_frame_end_[i] = 0;
    if (scene_rt_) { scene_rt_->Release(); scene_rt_ = nullptr; }
    if (half_rt_) { half_rt_->Release(); half_rt_ = nullptr; }
    if (half2_rt_) { half2_rt_->Release(); half2_rt_ = nullptr; }
    if (mb_vel_rt_) { mb_vel_rt_->Release(); mb_vel_rt_ = nullptr; }
    if (bloom_rt_) { bloom_rt_->Release(); bloom_rt_ = nullptr; }
    // 6.532：bloom 多级合流 B/D + 模糊乒乓 P/Q 一并释放（≈32.7 MiB @1080p，漏放就是老坑）
    if (bloom_med_rt_) { bloom_med_rt_->Release(); bloom_med_rt_ = nullptr; }
    if (bloom_lrg_rt_) { bloom_lrg_rt_->Release(); bloom_lrg_rt_ = nullptr; }
    if (bloom_ping_rt_) { bloom_ping_rt_->Release(); bloom_ping_rt_ = nullptr; }
    if (bloom_pong_rt_) { bloom_pong_rt_->Release(); bloom_pong_rt_ = nullptr; }
    bloom_mid_in_srv_ = false;
    if (bg_rt_) { bg_rt_->Release(); bg_rt_ = nullptr; }
    if (post_rt_) { post_rt_->Release(); post_rt_ = nullptr; }
    if (w1_rt_) { w1_rt_->Release(); w1_rt_ = nullptr; }
    if (w2_rt_) { w2_rt_->Release(); w2_rt_ = nullptr; }
    if (frozen_rt_) { frozen_rt_->Release(); frozen_rt_ = nullptr; frozen_valid_ = false; }
    if (grab_rt_) { grab_rt_->Release(); grab_rt_ = nullptr; }
    if (mask_rt_) { mask_rt_->Release(); mask_rt_ = nullptr; }
    if (feedback_rt_) { feedback_rt_->Release(); feedback_rt_ = nullptr; feedback_valid_ = false; }
    if (readback_buf_) { readback_buf_->Release(); readback_buf_ = nullptr; readback_size_ = 0; }
    if (bloom_readback_) { bloom_readback_->Release(); bloom_readback_ = nullptr; }
    if (col_lut_up_) {
        col_lut_up_->Unmap(0, nullptr);
        col_lut_up_->Release();
        col_lut_up_ = nullptr;
        col_lut_mapped_ = nullptr;
        col_lut_cap_ = 0;
    }
    if (srv_heap_) { srv_heap_->Release(); srv_heap_ = nullptr; }
    if (srv_cpu_heap_) { srv_cpu_heap_->Release(); srv_cpu_heap_ = nullptr; }
    srv_heap_cap_ = 0;
    if (cmd_) { cmd_->Release(); cmd_ = nullptr; }
    for (UINT i = 0; i < FRAME_COUNT; ++i) {
        flush_retired_textures(i);
        if (allocators_[i]) { allocators_[i]->Release(); allocators_[i] = nullptr; }
        if (backbuffers_[i]) { backbuffers_[i]->Release(); backbuffers_[i] = nullptr; }
    }
    if (rtv_heap_) { rtv_heap_->Release(); rtv_heap_ = nullptr; }
    if (fence_) { fence_->Release(); fence_ = nullptr; }
    if (fence_event_) { CloseHandle(fence_event_); fence_event_ = nullptr; }
    if (swapchain_waitable_) { CloseHandle(swapchain_waitable_); swapchain_waitable_ = nullptr; }
    if (swapchain_) { swapchain_->Release(); swapchain_ = nullptr; }
    if (queue_) { queue_->Release(); queue_ = nullptr; }
    if (device_) { device_->Release(); device_ = nullptr; }
    if (adapter3_) { adapter3_->Release(); adapter3_ = nullptr; }
}
