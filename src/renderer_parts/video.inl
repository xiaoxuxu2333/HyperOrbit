// renderer_parts/video.inl — bgVideo 视频背景解码（ffprobe/ffmpeg 管道）与 GPU 动态纹理上传

static std::wstring bgv_utf8_to_wide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return L"";
    std::wstring out(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), out.data(), n);
    return out;
}

static std::wstring bgv_find_tool(const wchar_t* exe_name) {
    std::wstring cand1 = std::wstring(L"D:\\ffmpeg-2025-08-20-git-4d7c609be3-full_build\\bin\\") + exe_name;
    if (GetFileAttributesW(cand1.c_str()) != INVALID_FILE_ATTRIBUTES) return cand1;
    std::wstring cand2 = std::wstring(L"D:\\A Dance of Python and C++\\") + exe_name;
    if (GetFileAttributesW(cand2.c_str()) != INVALID_FILE_ATTRIBUTES) return cand2;
    return std::wstring(exe_name);
}

static bool bgv_probe_video(const std::wstring& full_path, UINT& out_w, UINT& out_h,
                            double& out_fps, double& out_dur_s) {
    out_w = 0;
    out_h = 0;
    out_fps = 30.0;
    out_dur_s = 0.0;

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE h_read = nullptr, h_write = nullptr;
    if (!CreatePipe(&h_read, &h_write, &sa, 0)) return false;
    SetHandleInformation(h_read, HANDLE_FLAG_INHERIT, 0);

    std::wstring exe = bgv_find_tool(L"ffprobe.exe");
    std::wstring cmd = L"\"" + exe + L"\" -v error -select_streams v:0 "
        L"-show_entries stream=width,height,r_frame_rate,duration "
        L"-show_entries format=duration -of default=noprint_wrappers=1 \"" + full_path + L"\"";

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = h_write;
    si.hStdError = h_write;
    si.hStdInput = INVALID_HANDLE_VALUE;
    PROCESS_INFORMATION pi{};
    BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                             nullptr, nullptr, &si, &pi);
    CloseHandle(h_write);
    if (!ok) {
        CloseHandle(h_read);
        return false;
    }

    std::string stdout_str;
    char buf[1024];
    DWORD nr = 0;
    while (ReadFile(h_read, buf, sizeof(buf), &nr, nullptr) && nr > 0) {
        stdout_str.append(buf, nr);
    }
    CloseHandle(h_read);
    WaitForSingleObject(pi.hProcess, 5000);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);

    size_t pos = 0;
    while (pos < stdout_str.size()) {
        size_t eol = stdout_str.find('\n', pos);
        if (eol == std::string::npos) eol = stdout_str.size();
        std::string line = stdout_str.substr(pos, eol - pos);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        pos = eol + 1;

        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string k = line.substr(0, eq);
        std::string v = line.substr(eq + 1);
        if (k == "width") {
            out_w = static_cast<UINT>(std::strtoul(v.c_str(), nullptr, 10));
        } else if (k == "height") {
            out_h = static_cast<UINT>(std::strtoul(v.c_str(), nullptr, 10));
        } else if (k == "r_frame_rate") {
            size_t sl = v.find('/');
            if (sl != std::string::npos) {
                double num = std::atof(v.substr(0, sl).c_str());
                double den = std::atof(v.substr(sl + 1).c_str());
                if (num > 0.0 && den > 0.0) out_fps = num / den;
            } else {
                double f = std::atof(v.c_str());
                if (f > 0.0) out_fps = f;
            }
        } else if (k == "duration") {
            double d = std::atof(v.c_str());
            if (d > 0.0 && out_dur_s <= 0.0) out_dur_s = d;
        }
    }
    if (out_fps < 1.0 || out_fps > 240.0) out_fps = 30.0;
    return out_w > 0 && out_h > 0;
}

void D3D12Renderer::close_bg_video_pipe() {
    if (bg_vid_.pipe_read) {
        CloseHandle(bg_vid_.pipe_read);
        bg_vid_.pipe_read = nullptr;
    }
    if (bg_vid_.proc_handle) {
        TerminateProcess(bg_vid_.proc_handle, 0);
        WaitForSingleObject(bg_vid_.proc_handle, 200);
        CloseHandle(bg_vid_.proc_handle);
        bg_vid_.proc_handle = nullptr;
    }
    bg_vid_.cur_frame_idx = -1;
    bg_vid_.eof = false;
}

void D3D12Renderer::release_bg_video() {
    close_bg_video_pipe();
    if (bg_vid_.tex.res) {
        bg_vid_.tex.res->Release();
        bg_vid_.tex.res = nullptr;
    }
    for (UINT i = 0; i < FRAME_COUNT; ++i) {
        if (bg_vid_.up_buf[i]) {
            if (bg_vid_.up_mapped[i]) {
                bg_vid_.up_buf[i]->Unmap(0, nullptr);
                bg_vid_.up_mapped[i] = nullptr;
            }
            bg_vid_.up_buf[i]->Release();
            bg_vid_.up_buf[i] = nullptr;
        }
    }
    bg_vid_ = BgVideoState{};
}

void D3D12Renderer::update_bg_video(const Chart& chart, double t_now, UINT frame_idx) {
    if (bg_vid_.chart != &chart || bg_vid_.filename != chart.settings.bg_video) {
        if (bg_vid_.tex.res) wait_for_gpu();
        release_bg_video();
        bg_vid_.chart = &chart;
        bg_vid_.filename = chart.settings.bg_video;
    }
    if (chart.settings.bg_video.empty()) {
        bg_vid_.visible = false;
        return;
    }

    if (!bg_vid_.tried_open) {
        bg_vid_.tried_open = true;
        std::wstring wvid = bgv_utf8_to_wide(chart.settings.bg_video);
        for (wchar_t& ch : wvid) {
            if (ch == L'/') ch = L'\\';
        }
        bool is_abs = (wvid.size() >= 2 && wvid[1] == L':') ||
                      (wvid.size() >= 2 && wvid[0] == L'\\' && wvid[1] == L'\\');
        if (is_abs) {
            bg_vid_.full_path = wvid;
        } else {
            std::wstring wdir = bgv_utf8_to_wide(chart.settings.chart_dir);
            if (!wdir.empty() && wdir.back() != L'\\' && wdir.back() != L'/') wdir.push_back(L'\\');
            bg_vid_.full_path = wdir + wvid;
        }
        if (GetFileAttributesW(bg_vid_.full_path.c_str()) == INVALID_FILE_ATTRIBUTES) {
            std::fprintf(stderr, "[BgVideo] missing file: %ls\n", bg_vid_.full_path.c_str());
            return;
        }

        UINT ow = 0, oh = 0;
        double fps = 30.0, dur = 0.0;
        if (!bgv_probe_video(bg_vid_.full_path, ow, oh, fps, dur)) {
            std::fprintf(stderr, "[BgVideo] ffprobe failed: %ls\n", bg_vid_.full_path.c_str());
            return;
        }
        bg_vid_.orig_w = ow;
        bg_vid_.orig_h = oh;
        bg_vid_.fps = fps;
        bg_vid_.duration_s = dur;

        UINT dw = ow, dh = oh;
        constexpr UINT kMaxDim = 1920;
        if (dw > kMaxDim || dh > kMaxDim) {
            double sc = static_cast<double>(kMaxDim) / static_cast<double>(std::max(dw, dh));
            dw = static_cast<UINT>(dw * sc);
            dh = static_cast<UINT>(dh * sc);
        }
        dw = std::max<UINT>(2u, (dw + 1u) & ~1u);
        dh = std::max<UINT>(2u, (dh + 1u) & ~1u);
        bg_vid_.dec_w = dw;
        bg_vid_.dec_h = dh;

        D3D12_RESOURCE_DESC td{};
        td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        td.Width = dw;
        td.Height = dh;
        td.DepthOrArraySize = 1;
        td.MipLevels = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;

        D3D12_HEAP_PROPERTIES hp_def{};
        hp_def.Type = D3D12_HEAP_TYPE_DEFAULT;
        if (FAILED(device_->CreateCommittedResource(
                &hp_def, D3D12_HEAP_FLAG_NONE, &td,
                D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
                __uuidof(ID3D12Resource), reinterpret_cast<void**>(&bg_vid_.tex.res)))) {
            return;
        }

        D3D12_SHADER_RESOURCE_VIEW_DESC srvd{};
        srvd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srvd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        srvd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srvd.Texture2D.MipLevels = 1;
        D3D12_CPU_DESCRIPTOR_HANDLE ch = srv_heap_->GetCPUDescriptorHandleForHeapStart();
        ch.ptr += static_cast<SIZE_T>(BG_VIDEO_SRV_SLOT) * srv_inc_;
        device_->CreateShaderResourceView(bg_vid_.tex.res, &srvd, ch);
        bg_vid_.tex.srv_slot = BG_VIDEO_SRV_SLOT;
        bg_vid_.tex.orig_w = ow;
        bg_vid_.tex.orig_h = oh;

        UINT num_rows = 0;
        UINT64 row_bytes = 0, total_bytes = 0;
        device_->GetCopyableFootprints(&td, 0, 1, 0, &bg_vid_.fp, &num_rows, &row_bytes, &total_bytes);

        D3D12_HEAP_PROPERTIES hp_up{};
        hp_up.Type = D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC ud{};
        ud.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        ud.Width = total_bytes;
        ud.Height = 1;
        ud.DepthOrArraySize = 1;
        ud.MipLevels = 1;
        ud.SampleDesc.Count = 1;
        ud.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

        D3D12_RANGE rr{0, 0};
        for (UINT i = 0; i < FRAME_COUNT; ++i) {
            if (FAILED(device_->CreateCommittedResource(
                    &hp_up, D3D12_HEAP_FLAG_NONE, &ud,
                    D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                    __uuidof(ID3D12Resource), reinterpret_cast<void**>(&bg_vid_.up_buf[i])))) {
                release_bg_video();
                return;
            }
            if (FAILED(bg_vid_.up_buf[i]->Map(0, &rr, reinterpret_cast<void**>(&bg_vid_.up_mapped[i])))) {
                release_bg_video();
                return;
            }
        }
        bg_vid_.rgba_buf.resize(static_cast<size_t>(dw) * dh * 4);
        bg_vid_.valid = true;
    }

    if (!bg_vid_.valid) {
        bg_vid_.visible = false;
        return;
    }

    // SRC: scrVfxPlus.cs:238-252, scnGame.cs:1596
    const double pitch_mul = std::max(0.1, static_cast<double>(chart.settings.song_pitch));
    const double t_start = chart.settings.separate_countdown_time
        ? (static_cast<double>(chart.countdown_ns) / 1e9)
        : 0.0;
    double vid_t = (t_now - t_start) * pitch_mul + chart.settings.vid_offset_ms * 0.001;
    if (vid_t < 0.0) {
        bg_vid_.visible = false;
        return;
    }
    if (bg_vid_.duration_s > 0.0) {
        if (chart.settings.loop_video) {
            vid_t = std::fmod(vid_t, bg_vid_.duration_s);
            if (vid_t < 0.0) vid_t += bg_vid_.duration_s;
        } else if (vid_t >= bg_vid_.duration_s) {
            bg_vid_.visible = false;
            return;
        }
    }
    bg_vid_.visible = true;

    int64_t target_f = static_cast<int64_t>(std::floor((vid_t - bg_vid_.stream_start_s) * bg_vid_.fps + 1e-6));
    if (!bg_vid_.pipe_read || target_f < bg_vid_.cur_frame_idx ||
        target_f > bg_vid_.cur_frame_idx + 60 ||
        (bg_vid_.eof && target_f > bg_vid_.cur_frame_idx)) {
        close_bg_video_pipe();
        SECURITY_ATTRIBUTES sa{};
        sa.nLength = sizeof(sa);
        sa.bInheritHandle = TRUE;
        HANDLE h_read = nullptr, h_write = nullptr;
        if (!CreatePipe(&h_read, &h_write, &sa, 0)) return;
        SetHandleInformation(h_read, HANDLE_FLAG_INHERIT, 0);

        wchar_t ss_buf[64], scale_buf[64];
        std::swprintf(ss_buf, 64, L"%.6f", vid_t);
        std::swprintf(scale_buf, 64, L"scale=%u:%u", bg_vid_.dec_w, bg_vid_.dec_h);
        std::wstring exe = bgv_find_tool(L"ffmpeg.exe");
        std::wstring cmd = L"\"" + exe + L"\" -v error -ss " + ss_buf +
            L" -i \"" + bg_vid_.full_path + L"\" -f rawvideo -pix_fmt rgba -vf " +
            scale_buf + L" -";

        STARTUPINFOW si{};
        si.cb = sizeof(si);
        si.dwFlags = STARTF_USESTDHANDLES;
        si.hStdOutput = h_write;
        si.hStdError = INVALID_HANDLE_VALUE;
        si.hStdInput = INVALID_HANDLE_VALUE;
        PROCESS_INFORMATION pi{};
        BOOL ok = CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                                 nullptr, nullptr, &si, &pi);
        CloseHandle(h_write);
        if (!ok) {
            CloseHandle(h_read);
            return;
        }
        CloseHandle(pi.hThread);
        bg_vid_.proc_handle = pi.hProcess;
        bg_vid_.pipe_read = h_read;
        bg_vid_.stream_start_s = vid_t;
        bg_vid_.cur_frame_idx = -1;
        bg_vid_.eof = false;
        target_f = 0;
    }

    bool frame_dirty = false;
    const size_t frame_bytes = bg_vid_.rgba_buf.size();
    while (bg_vid_.cur_frame_idx < target_f && bg_vid_.pipe_read && !bg_vid_.eof) {
        size_t got = 0;
        while (got < frame_bytes) {
            DWORD chunk = static_cast<DWORD>(std::min<size_t>(frame_bytes - got, 1u << 20));
            DWORD nr = 0;
            if (!ReadFile(bg_vid_.pipe_read, bg_vid_.rgba_buf.data() + got, chunk, &nr, nullptr) || nr == 0) {
                bg_vid_.eof = true;
                break;
            }
            got += nr;
        }
        if (got < frame_bytes) {
            bg_vid_.eof = true;
            break;
        }
        bg_vid_.cur_frame_idx++;
        bg_vid_.has_frame = true;
        frame_dirty = true;
    }

    if (frame_dirty && bg_vid_.tex.res && bg_vid_.up_mapped[frame_idx]) {
        const size_t row_bytes = static_cast<size_t>(bg_vid_.dec_w) * 4;
        const UINT pitch = bg_vid_.fp.Footprint.RowPitch;
        uint8_t* dst = bg_vid_.up_mapped[frame_idx];
        const uint8_t* src = bg_vid_.rgba_buf.data();
        for (UINT y = 0; y < bg_vid_.dec_h; ++y) {
            std::memcpy(dst + static_cast<size_t>(y) * pitch,
                        src + static_cast<size_t>(y) * row_bytes, row_bytes);
        }

        D3D12_RESOURCE_BARRIER b_in{};
        b_in.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b_in.Transition.pResource = bg_vid_.tex.res;
        b_in.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        b_in.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
        b_in.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        cmd_->ResourceBarrier(1, &b_in);

        D3D12_TEXTURE_COPY_LOCATION dst_loc{};
        dst_loc.pResource = bg_vid_.tex.res;
        dst_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst_loc.SubresourceIndex = 0;

        D3D12_TEXTURE_COPY_LOCATION src_loc{};
        src_loc.pResource = bg_vid_.up_buf[frame_idx];
        src_loc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src_loc.PlacedFootprint = bg_vid_.fp;
        cmd_->CopyTextureRegion(&dst_loc, 0, 0, 0, &src_loc, nullptr);

        D3D12_RESOURCE_BARRIER b_out = b_in;
        b_out.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
        b_out.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmd_->ResourceBarrier(1, &b_out);
    }
}
