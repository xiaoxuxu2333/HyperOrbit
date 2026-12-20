// renderer_parts/textures.inl — 贴图解码(WIC)、上传、文字纹理、内置精灵（来源 renderer.cpp 原 1747-2277 行）
static UINT get_deco_tex_cap() {
    static const UINT tex_cap = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_TEXCAP");
        long v = (s && *s) ? std::atol(s) : 4096;
        if (v < 64) v = 64;
        return static_cast<UINT>(v);
    }();
    return tex_cap;
}

static bool decode_png_wic(IWICImagingFactory* fac, const std::wstring& wpath, UINT tex_cap,
                           UINT& orig_w, UINT& orig_h, UINT& gpu_w, UINT& gpu_h,
                           std::vector<uint8_t>& out_pixels) {
    if (!fac) return false;
    IWICBitmapDecoder* dec = nullptr;
    if (FAILED(fac->CreateDecoderFromFilename(wpath.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &dec))) {
        return false;
    }
    IWICBitmapFrameDecode* frame = nullptr;
    if (FAILED(dec->GetFrame(0, &frame))) { dec->Release(); return false; }

    orig_w = 0; orig_h = 0;
    frame->GetSize(&orig_w, &orig_h);
    if (orig_w == 0 || orig_h == 0) { frame->Release(); dec->Release(); return false; }

    IWICBitmapSource* src = frame;
    src->AddRef();
    gpu_w = orig_w;
    gpu_h = orig_h;
    if (gpu_w > tex_cap || gpu_h > tex_cap) {
        double scale = static_cast<double>(tex_cap) / static_cast<double>(std::max(gpu_w, gpu_h));
        gpu_w = std::max<UINT>(1, static_cast<UINT>(gpu_w * scale));
        gpu_h = std::max<UINT>(1, static_cast<UINT>(gpu_h * scale));
        IWICBitmapScaler* scaler = nullptr;
        if (SUCCEEDED(fac->CreateBitmapScaler(&scaler)) &&
            SUCCEEDED(scaler->Initialize(src, gpu_w, gpu_h, WICBitmapInterpolationModeFant))) {
            src->Release();
            src = scaler;
        } else if (scaler) {
            scaler->Release();
        }
    }

    IWICFormatConverter* conv = nullptr;
    if (FAILED(fac->CreateFormatConverter(&conv)) ||
        FAILED(conv->Initialize(src, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
        if (conv) conv->Release();
        src->Release(); frame->Release(); dec->Release();
        return false;
    }

    out_pixels.resize(static_cast<size_t>(gpu_w) * gpu_h * 4);
    if (FAILED(conv->CopyPixels(nullptr, gpu_w * 4, static_cast<UINT>(out_pixels.size()), out_pixels.data()))) {
        conv->Release(); src->Release(); frame->Release(); dec->Release();
        out_pixels.clear();
        return false;
    }
    conv->Release(); src->Release(); frame->Release(); dec->Release();
    return true;
}

bool D3D12Renderer::load_png_to_gpu(const std::wstring& wpath, UINT srv_slot, UINT frame_idx, GpuTexture& gt,
                                    bool gen_mips) {
    if (!wic_factory_) {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        IWICImagingFactory* fac = nullptr;
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac)))) {
            return false;
        }
        wic_factory_ = fac;
    }
    auto* fac = static_cast<IWICImagingFactory*>(wic_factory_);

    UINT orig_w = 0, orig_h = 0, gpu_w = 0, gpu_h = 0;
    std::vector<uint8_t> pixels;
    if (!decode_png_wic(fac, wpath, get_deco_tex_cap(), orig_w, orig_h, gpu_w, gpu_h, pixels)) {
        return false;
    }

    // 调试：HYPERORBIT_TEXDBG=1 打印每张贴图（含缩放后）的 alpha 统计，
    // 用来抓「调色板 PNG 的 tRNS 透明度没被 WIC 带进来」这类事故（以 light_flare_2.png 为例）。
    if (EngineConfig::get().raw("HYPERORBIT_TEXDBG")) {
        uint64_t asum = 0;
        size_t zero = 0;
        for (size_t i = 3; i < pixels.size(); i += 4) {
            const uint8_t a = pixels[i];
            asum += a;
            if (a < 8) ++zero;
        }
        const size_t np = static_cast<size_t>(gpu_w) * gpu_h;
        std::wstring base = wpath;
        const size_t sl = base.find_last_of(L"\\/");
        if (sl != std::wstring::npos) base = base.substr(sl + 1);
        std::fprintf(stderr, "[Tex] %ls %ux%u alpha mean=%.1f zero=%.3f\n",
                     base.c_str(), gpu_w, gpu_h,
                     np ? static_cast<double>(asum) / static_cast<double>(np) : 0.0,
                     np ? static_cast<double>(zero) / static_cast<double>(np) : 0.0);
    }

    // 台账 6.289：砖面贴图（2048² 裂纹）在 163 px 的砖上要缩到 1/125，需要 mip 链。
    // 原版 Unity Texture2D 默认开 mipmap + 三线性，所以它的大理石纹是"大块柔和"；
    // 我们只有 1 级 mip 时只能靠 PS 里 4 点盒式近似，缩到 1/125 等于没滤，出细密噪点。
    std::vector<std::vector<uint8_t>> mips;   // mips[k] = 第 k+1 级
    const bool do_mips = gen_mips && (std::max(gpu_w, gpu_h) >= 32);
    if (do_mips) {
        build_rgba_mips(pixels.data(), gpu_w, gpu_h, mips);
    }
    const UINT mip_count = static_cast<UINT>(1 + mips.size());

    D3D12_RESOURCE_DESC td{};
    td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    td.Width = gpu_w;
    td.Height = gpu_h;
    td.DepthOrArraySize = 1;
    td.MipLevels = static_cast<UINT16>(mip_count);
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;

    D3D12_HEAP_PROPERTIES hp_def{};
    hp_def.Type = D3D12_HEAP_TYPE_DEFAULT;
    if (FAILED(device_->CreateCommittedResource(&hp_def, D3D12_HEAP_FLAG_NONE, &td,
            D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&gt.res)))) {
        return false;
    }

    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};
    UINT num_rows = 0;
    UINT64 row_bytes = 0, total_bytes = 0;
    std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> frames;
    if (mip_count == 1) {
        device_->GetCopyableFootprints(&td, 0, 1, 0, &fp, &num_rows, &row_bytes, &total_bytes);
        frames.clear(); frames.push_back(fp);
    } else {
        std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> fps(mip_count);
        std::vector<UINT> nrows(mip_count);
        std::vector<UINT64> rbytes(mip_count);
        device_->GetCopyableFootprints(&td, 0, mip_count, 0, fps.data(), nrows.data(), rbytes.data(), &total_bytes);
        frames = fps;
        fp = fps[0];
    }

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

    ID3D12Resource* up_buf = nullptr;
    if (FAILED(device_->CreateCommittedResource(&hp_up, D3D12_HEAP_FLAG_NONE, &ud,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&up_buf)))) {
        gt.res->Release(); gt.res = nullptr;
        return false;
    }

    uint8_t* mapped = nullptr;
    D3D12_RANGE rr{0, 0};
    if (SUCCEEDED(up_buf->Map(0, &rr, reinterpret_cast<void**>(&mapped)))) {
        for (UINT m = 0; m < mip_count; ++m) {
            const uint8_t* srcpix = (m == 0) ? pixels.data() : mips[m - 1].data();
            const UINT mw = frames[m].Footprint.Width, mh = frames[m].Footprint.Height;
            for (UINT y = 0; y < mh; ++y) {
                std::memcpy(mapped + frames[m].Offset + static_cast<size_t>(y) * frames[m].Footprint.RowPitch,
                            srcpix + static_cast<size_t>(y) * mw * 4, static_cast<size_t>(mw) * 4);
            }
        }
        up_buf->Unmap(0, nullptr);
    }

    for (UINT m = 0; m < mip_count; ++m) {
        D3D12_TEXTURE_COPY_LOCATION dst_loc{};
        dst_loc.pResource = gt.res;
        dst_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst_loc.SubresourceIndex = m;

        D3D12_TEXTURE_COPY_LOCATION src_loc{};
        src_loc.pResource = up_buf;
        src_loc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src_loc.PlacedFootprint = frames[m];
        cmd_->CopyTextureRegion(&dst_loc, 0, 0, 0, &src_loc, nullptr);
    }

    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = gt.res;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
    b.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    cmd_->ResourceBarrier(1, &b);

    upload_trash_[frame_idx].push_back(up_buf);

    gt.orig_w = orig_w;
    gt.orig_h = orig_h;
    gt.srv_slot = srv_slot;

    D3D12_CPU_DESCRIPTOR_HANDLE cpu_h = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    cpu_h.ptr += static_cast<SIZE_T>(gt.srv_slot) * srv_inc_;
    D3D12_SHADER_RESOURCE_VIEW_DESC srvd{};
    srvd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvd.Texture2D.MipLevels = static_cast<UINT>(mip_count);
    device_->CreateShaderResourceView(gt.res, &srvd, cpu_h);
    return true;
}

bool D3D12Renderer::upload_rgba_texture(const uint8_t* rgba, UINT w, UINT h, UINT srv_slot,
                                        UINT frame_idx, GpuTexture& gt,
                                        const std::vector<std::vector<uint8_t>>* mips) {
    const UINT mip_count = (mips && !mips->empty()) ? static_cast<UINT>(1 + mips->size()) : 1u;
    D3D12_RESOURCE_DESC td{};
    td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    td.Width = w;
    td.Height = h;
    td.DepthOrArraySize = 1;
    td.MipLevels = static_cast<UINT16>(mip_count);
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;

    D3D12_HEAP_PROPERTIES hp_def{};
    hp_def.Type = D3D12_HEAP_TYPE_DEFAULT;
    if (FAILED(device_->CreateCommittedResource(&hp_def, D3D12_HEAP_FLAG_NONE, &td,
            D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&gt.res)))) {
        return false;
    }

    std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> fps(mip_count);
    std::vector<UINT> nrows(mip_count);
    std::vector<UINT64> rbytes(mip_count);
    UINT64 total_bytes = 0;
    device_->GetCopyableFootprints(&td, 0, mip_count, 0, fps.data(), nrows.data(), rbytes.data(), &total_bytes);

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

    ID3D12Resource* up_buf = nullptr;
    if (FAILED(device_->CreateCommittedResource(&hp_up, D3D12_HEAP_FLAG_NONE, &ud,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&up_buf)))) {
        gt.res->Release(); gt.res = nullptr;
        return false;
    }

    uint8_t* mapped = nullptr;
    D3D12_RANGE rr{0, 0};
    if (SUCCEEDED(up_buf->Map(0, &rr, reinterpret_cast<void**>(&mapped)))) {
        for (UINT m = 0; m < mip_count; ++m) {
            const uint8_t* srcpix = (m == 0) ? rgba : (*mips)[m - 1].data();
            const UINT mw = fps[m].Footprint.Width, mh = fps[m].Footprint.Height;
            const size_t src_pitch = static_cast<size_t>(mw) * 4;
            for (UINT y = 0; y < mh; ++y) {
                uint8_t* dst = mapped + fps[m].Offset + static_cast<size_t>(y) * fps[m].Footprint.RowPitch;
                std::memcpy(dst, srcpix + static_cast<size_t>(y) * src_pitch, src_pitch);
            }
        }
        up_buf->Unmap(0, nullptr);
    }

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
    cmd_->ResourceBarrier(1, &b);

    upload_trash_[frame_idx].push_back(up_buf);

    gt.orig_w = w;
    gt.orig_h = h;
    gt.srv_slot = srv_slot;

    D3D12_CPU_DESCRIPTOR_HANDLE cpu_h = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    cpu_h.ptr += static_cast<SIZE_T>(srv_slot) * srv_inc_;
    D3D12_SHADER_RESOURCE_VIEW_DESC srvd{};
    srvd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvd.Texture2D.MipLevels = mip_count;
    device_->CreateShaderResourceView(gt.res, &srvd, cpu_h);
    return true;
}

static std::wstring r_utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    const int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring w(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), w.data(), len);
    return w;
}

// 用 GDI 把一行 UTF-16 文字光栅化成白色 + alpha 的 RGBA8 位图（真字体，带 CJK 字体链接）。// 按 (文字, 像素高) 缓存，缓存满后不再新建（避免无上限吃显存）。
int D3D12Renderer::ensure_text_texture(const std::string& utf8, int px, UINT frame_idx,
                                      UINT* out_w, UINT* out_h) {
    if (utf8.empty() || px < 5) return -1;
    px = std::clamp(px, 5, 320);
    // 命中率统计：EX4096 上本函数每帧被调上万次，原来每次线性扫 192 项比 wstring，
    // 实测 hud 段 popupTex 一项就吃 2.8ms。改成哈希索引，key 用 utf8 避免每次
    // 调 MultiByteToWideChar 分配 wstring。命中集合与返回的纹理完全一致（零像素）。
    // 热路径：每帧上万次，key 用 thread_local 缓冲复用，避免 std::string 分配与 to_string。
    uint64_t key = 14695981039346656037ULL;
    key ^= static_cast<uint64_t>(static_cast<uint32_t>(px));
    key *= 1099511628211ULL;
    key ^= static_cast<uint64_t>(utf8.size());
    key *= 1099511628211ULL;
    for (unsigned char ch : utf8) {
        key ^= ch;
        key *= 1099511628211ULL;
    }
    {
        auto hit = text_tex_idx_.find(key);
        if (hit != text_tex_idx_.end()) {
            const TextTex& it = text_textures_[static_cast<size_t>(hit->second)];
            if (out_w) *out_w = it.w;
            if (out_h) *out_h = it.h;
            return static_cast<int>(it.tex.srv_slot);
        }
    }
    if (text_textures_.size() >= MAX_TEXT_TEXTURES) return -1;
    const double t_tt0 = g_prof.on ? prof_now_ms() : 0.0;
    const std::wstring wtext = r_utf8_to_wide(utf8);
    if (wtext.empty()) return -1;

    if (!text_gdi_dc_) {
        HDC screen = GetDC(nullptr);
        text_gdi_dc_ = CreateCompatibleDC(screen);
        ReleaseDC(nullptr, screen);
        if (!text_gdi_dc_) return -1;
        SetBkMode(text_gdi_dc_, TRANSPARENT);
        SetTextColor(text_gdi_dc_, RGB(255, 255, 255));
        SetTextAlign(text_gdi_dc_, TA_LEFT | TA_TOP);
    }
    HDC dc = text_gdi_dc_;

    // 字体：优先微软雅黑（覆盖中英），失败回落 Arial（GDI 仍会做字体链接）
    HFONT font = nullptr;
    auto fit = text_gdi_fonts_.find(px);
    if (fit != text_gdi_fonts_.end()) {
        font = fit->second;
    } else {
        font = CreateFontW(-px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                           DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
        if (!font) font = CreateFontW(-px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                      OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                                      DEFAULT_PITCH | FF_DONTCARE, L"Arial");
        if (!font) return -1;
        text_gdi_fonts_[px] = font;
    }
    HGDIOBJ old_font = SelectObject(dc, font);

    SIZE sz{};
    GetTextExtentPoint32W(dc, wtext.c_str(), static_cast<int>(wtext.size()), &sz);
    const int tw = std::max(1, static_cast<int>(sz.cx) + 4);
    const int th = std::max(1, static_cast<int>(sz.cy) + 4);

    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = tw;
    bi.bmiHeader.biHeight = -th;          // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bmp || !bits) {
        SelectObject(dc, old_font);
        return -1;
    }
    HGDIOBJ old_bmp = SelectObject(dc, bmp);
    std::memset(bits, 0, static_cast<size_t>(tw) * th * 4);
    TextOutW(dc, 2, 2, wtext.c_str(), static_cast<int>(wtext.size()));
    GdiFlush();

    // BGRA → RGBA，并把亮度折进 alpha（PS 用 SrcAlpha 混合，白字直接用 alpha 即可）
    text_rgba_scratch_.resize(static_cast<size_t>(tw) * th * 4);
    uint8_t* rgba = text_rgba_scratch_.data();
    const uint8_t* src = static_cast<const uint8_t*>(bits);
    for (int y = 0; y < th; ++y) {
        for (int x = 0; x < tw; ++x) {
            const size_t o = (static_cast<size_t>(y) * tw + x) * 4;
            const uint8_t b = src[o + 0], g = src[o + 1], r = src[o + 2];
            // 注意：GDI 往 32bpp DIB 里画字不会填 alpha 通道（恒为 0），
            // 所以用亮度当覆盖率（背景是纯黑，白字 + 抗锯齿灰度）
            const uint8_t lum = static_cast<uint8_t>((r * 77 + g * 151 + b * 28) >> 8);
            rgba[o + 0] = 255; rgba[o + 1] = 255; rgba[o + 2] = 255;
            rgba[o + 3] = lum;
        }
    }

    SelectObject(dc, old_bmp);
    DeleteObject(bmp);
    SelectObject(dc, old_font);

    TextTex tt;
    tt.text = wtext;
    tt.px = px;
    tt.w = static_cast<UINT>(tw);
    tt.h = static_cast<UINT>(th);
    const UINT slot = TEXT_SRV_SLOT + static_cast<UINT>(text_textures_.size());
    if (!upload_rgba_texture(rgba, tt.w, tt.h, slot, frame_idx, tt.tex)) return -1;
    text_textures_.push_back(std::move(tt));
    text_tex_idx_[key] = text_textures_.size() - 1;
    if (g_prof.on) {
        const double dt = prof_now_ms() - t_tt0;
        g_prof.text_tex_ms += dt;
        g_prof.text_tex_cnt++;
        if (dt > g_prof.text_tex_max) g_prof.text_tex_max = dt;
    }
    if (out_w) *out_w = text_textures_.back().w;
    if (out_h) *out_h = text_textures_.back().h;
    return static_cast<int>(slot);
}

void D3D12Renderer::ensure_builtin_sprites(UINT frame_idx) {
    if (builtin_sprites_loaded_) return;
    builtin_sprites_loaded_ = true;

    wchar_t exe_buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe_buf, MAX_PATH);
    std::wstring exe_dir = exe_buf;
    size_t sl = exe_dir.find_last_of(L"\\/");
    if (sl != std::wstring::npos) exe_dir = exe_dir.substr(0, sl);
    // 嵌入包已释放时，把查找根切到释放目录：它下面同样有 assets\sprites、assets\textures，
    // 因此下面那几条 exe_dir 相对的候选路径无需改动即可命中。
    if (!assets::runtime_dir().empty()) exe_dir = assets::runtime_dir();

    std::wstring cands[3] = {
        exe_dir + L"\\..\\assets\\sprites",
        exe_dir + L"\\assets\\sprites",
        L"D:\\HyperOrbit\\assets\\sprites"
    };
    std::wstring sprite_dir;
    for (const auto& c : cands) {
        DWORD attr = GetFileAttributesW(c.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
            sprite_dir = c;
            break;
        }
    }
    if (sprite_dir.empty()) return;

    const wchar_t* files[BS_COUNT] = {
        L"swirl_red.png",
        L"swirl_blue.png",
        L"swirl_outline.png",
        L"tile_rabbit_light_new0.png",
        L"tile_snail_light_new0.png",
        L"tile_multiplanet_three_more.png",
        L"tile_multiplanet_two.png",
        L"MoveCamera.png",
        L"Pause.png",
        L"planet_0.png",
        L"planet_disc.png",   // 自己生成的完美圆形行星（orb_fill.png 其实是圆角方块）
        L"white-ring.png",
        L"..\\textures\\tile_texture_2020_cracks_tiled_2048.png",   // BS_TILE_TEX = 原版 tex_floorTileDefault（_TileTex 白色大理石）
        L"..\\textures\\perlin.png",   // BS_PERLIN = 原版 perlin.png（砖面大尺度明暗）
        L"midspinWhite.png",
        L"..\\sprites\\bottomglow_E2.png",   // BS_GLOW = 原版砖块 topGlow/bottomGlow 的白色方形柔光
        L"..\\textures\\light_white.png",    // BS_GLOW_LW = light_white（128²、ppu50 ⇒ 2.56 砖）
        L"Checkpoint.png",
        L"Multitap.png",
        L"Hold.png",
        L"tile_unlit.png",
        L"outline_diamond.png",
        L"..\\textures\\square_white_2px.png",   // BS_TILE_CEMENT = 原版 tex_floorTileNone（2×2 纯白，非 Standard 的 _TileTex）
        L"planet_red_shaded.png",   // BS_PLANET_RED  ：第 0 帧 ×0.70（按原版实测拟合的着色）
        L"planet_blue_shaded.png",  // BS_PLANET_BLUE ：第 0 帧 ×0.70
        L"..\\textures\\glow.png", // BS_PLANET_GLOW：原版行星 glow（白心红晕）
        L"..\\textures\\tutorial_tile.png",          // BS_BG_SQUARE：原版 tutorial_tile（48×48 二值 alpha）
        L"..\\textures\\tutorial_triangle.png",      // BS_BG_TRIANGLE：原版 opt_tutorial_grayscale_f 三角形网格
        L"tiles_portal_cap_slight_glow.png",   // BS_PORTAL_CAP ：终点门圆盘
        L"tiles_portal_circle_new_outer.png",  // BS_PORTAL_GLOW：终点门光环（原版 portalGlow 用的就是这张）
        L"..\\textures\\holdTex.png",          // BS_HOLD_TEX：HoldShader 摆线丝带贴图
        L"tile_hold_arrowshort.png",           // BS_HOLD_ARROW_SHORT
        L"tile_hold_arrowlong.png",            // BS_HOLD_ARROW_LONG
        L"tile_hold_release_short.png",        // BS_HOLD_RELEASE_SHORT
        L"tile_hold_release_long.png",         // BS_HOLD_RELEASE_LONG
        L"planet_white_strip.png",             // BS_OBJ_PLANET_W（planet-white 1024×93 11 帧横排图集）
        L"planet_red_strip.png",               // BS_OBJ_PLANET_R
        L"planet_blue_strip.png",              // BS_OBJ_PLANET_B
        L"planet_gold_strip.png",              // BS_OBJ_PLANET_G
        L"..\\textures\\gem_floorMesh.png",    // BS_GEM_TEX（Gems 整砖 sprite，511×512）
        L"tile_rabbit_light_new0_outline.png",
        L"tile_snail_light_new0_outline.png",
        L"outline_hold_arrowshort.png",
        L"outline_hold_arrowlong.png",
        L"outline_hold_release.png",
        L"outline_multiplanet_two.png",
        L"outline_multiplanet_three.png",
        L"tile_rabbit_light_new1.png",
        L"tile_rabbit_light_new1_outline.png",
        L"tile_rabbit_light_gray.png",
        L"tile_rabbit_double_light_new0.png",
        L"tile_rabbit_double_light_new0_outline.png",
        L"tile_rabbit_double_light_new1.png",
        L"tile_rabbit_double_light_new1_outline.png",
        L"tile_rabbit_double_light_gray.png",
        L"tile_snail_light_new1.png",
        L"tile_snail_light_new1_outlines.png",
        L"tile_snail_light_gray.png",
        L"tile_snail_double_light_new0.png",
        L"tile_snail_double_light_new0_outline.png",
        L"tile_snail_double_light_new1.png",
        L"tile_snail_double_light_new1_outline.png",
        L"tile_snail_double_light_gray.png",
        L"..\\textures\\portal_particle_2.png"
    };
    int loaded = 0;
    for (int i = 0; i < BS_COUNT; ++i) {
        builtin_sprites_[i].tried = true;
        // 只有砖面贴图（2048² 裂纹）需要 mip 链：原版 Unity 贴图默认 mipmap + 三线性。
        // 6.482：perlin 也必须带 mip 链。原版 `tex2D(_PerlinTex, uv)` 是硬件 LOD，perlin uv 每像素
        //   推进 (1.5/0.36)/ppu，512² 在 ppu≈108 时 ≈ 19.7 texel/px ⇒ LOD≈4.3（≈32² 的粗颗粒）。
        //   我方原来只有 mip0 ⇒ SampleLevel(lod>0) 被硬件 clamp 回 0，压暗带里是逐像素抖动，
        //   原版是粗而平滑的颗粒（接缝 4 列 139~146、缝内几乎无抖动）。
        const bool want_mips = (i == static_cast<int>(BS_TILE_TEX) || i == static_cast<int>(BS_PERLIN));
        if (load_png_to_gpu(sprite_dir + L"\\" + files[i], 2u + static_cast<UINT>(i), frame_idx,
                            builtin_sprites_[i], want_mips)) {
            ++loaded;
        }
    }
    std::printf("[Assets] Loaded %d/%d original ADOFAI sprites\n", loaded, static_cast<int>(BS_COUNT));

    // CameraFilterPack_Noise_TV_3 的噪点贴图：原版 Resources.Load("CameraFilterPack_TV_Noise3")，
    // 256×256 RGBA，直接从 resources.assets 解出来的原图（temp\ov\sh\CameraFilterPack_TV_Noise3.png）
    {
        std::wstring cands2[3] = {
            exe_dir + L"\\..\\assets\\textures\\cfp_tv_noise3.png",
            exe_dir + L"\\assets\\textures\\cfp_tv_noise3.png",
            L"D:\\HyperOrbit\\assets\\textures\\cfp_tv_noise3.png"
        };
        for (const auto& c : cands2) {
            if (load_png_to_gpu(c, NOISE_SRV_SLOT, frame_idx, noise_tex_)) {
                std::printf("[Assets] Noise_TV_3 texture loaded (%ux%u)\n", noise_tex_.orig_w, noise_tex_.orig_h);
                break;
            }
        }
    }

    // 6.362：CameraFilterPackLegacy_Blizzard 的雪花贴图。原版 Resources.Load("CameraFilterPack_Blizzard1")，
    //   1024×1024 DXT5，已从 resources.assets 导出（temp\evidence\tex\CameraFilterPack_Blizzard1_1024x1024.png）。
    //   IL 已确认绑定名是 `_MainTex2`（见台账 6.361）。
    {
        std::wstring cands3[3] = {
            exe_dir + L"\\..\\assets\\textures\\cfp_blizzard1.png",
            exe_dir + L"\\assets\\textures\\cfp_blizzard1.png",
            L"D:\\HyperOrbit\\assets\\textures\\cfp_blizzard1.png"
        };
        for (const auto& c : cands3) {
            if (load_png_to_gpu(c, SNOW_SRV_SLOT, frame_idx, snow_tex_)) {
                std::printf("[Assets] Blizzard texture loaded (%ux%u)\n", snow_tex_.orig_w, snow_tex_.orig_h);
                break;
            }
        }
    }

    // 6.364：Rain 的雨贴图。原版 SetTexture("Texture2", Resources.Load("CameraFilterPack_Atmosphere_Rain_FX"))，
    //   1024×1024（temp\evidence\tex\CameraFilterPack_Atmosphere_Rain_FX_1024x1024.png）。
    //   asm 只取它的 .x（红通道，雨丝亮度）与 (0,0) 附近的 .y（闪光常数项）。
    {
        std::wstring cands4[3] = {
            exe_dir + L"\\..\\assets\\textures\\cfp_rain.png",
            exe_dir + L"\\assets\\textures\\cfp_rain.png",
            L"D:\\HyperOrbit\\assets\\textures\\cfp_rain.png"
        };
        for (const auto& c : cands4) {
            if (load_png_to_gpu(c, RAIN_SRV_SLOT, frame_idx, rain_tex_)) {
                std::printf("[Assets] Rain texture loaded (%ux%u)\n", rain_tex_.orig_w, rain_tex_.orig_h);
                break;
            }
        }
    }

    // 6.370：Static(Noise_TV) 的雪花贴图。原版材质的两个 sampler 之间没有声明的贴图属性，
    //   资源侧查不到它的名字；实测原版 I=100 帧（整屏 = 纯雪花）的统计与
    //   assets\textures\CameraFilterPack_TV_Noise.png 完全一致：
    //     均值 127.7 / std 60（我方贴图 127.69 / 60.15）、相邻像素差 66（放大到 7.5 px/texel 后 7.07）、
    //     频谱上限 ≈128 cyc/1920（= 1920/2/7.5，与「256 贴图按 UV 拉伸满屏」自洽）。
    //   Noise3（Noise_TV_3 用的那张，mean 143.9 / std 67.6 / 相邻差 37）统计不同，不能混用。
    {
        std::wstring cands5[3] = {
            exe_dir + L"\\..\\assets\\textures\\CameraFilterPack_TV_Noise.png",
            exe_dir + L"\\assets\\textures\\CameraFilterPack_TV_Noise.png",
            L"D:\\HyperOrbit\\assets\\textures\\CameraFilterPack_TV_Noise.png"
        };
        for (const auto& c : cands5) {
            if (load_png_to_gpu(c, STATIC_NOISE_SRV_SLOT, frame_idx, static_noise_tex_)) {
                std::printf("[Assets] Static noise texture loaded (%ux%u)\n",
                            static_noise_tex_.orig_w, static_noise_tex_.orig_h);
                break;
            }
        }
    }

    // 6.447：Fly_Vision 的偏移图（原版 Resources.Load("CameraFilterPack_Fly_VisionFX")，512×512）
    {
        std::wstring cands6[3] = {
            exe_dir + L"\\..\\assets\\textures\\CameraFilterPack_Fly_VisionFX.png",
            exe_dir + L"\\assets\\textures\\CameraFilterPack_Fly_VisionFX.png",
            L"D:\\HyperOrbit\\assets\\textures\\CameraFilterPack_Fly_VisionFX.png"
        };
        for (const auto& c : cands6) {
            if (load_png_to_gpu(c, FLY_SRV_SLOT, frame_idx, fly_tex_)) {
                std::printf("[Assets] Fly texture loaded (%ux%u)\n", fly_tex_.orig_w, fly_tex_.orig_h);
                break;
            }
        }
    }

    // 6.372：Real_VHS 的两张胶片贴图。原版 Resources.Load("CameraFilterPack_VHS1"/"CameraFilterPack_VHS2")，
    //   各 2048×2048（temp\evidence\tex\ 与 assets\textures\ 同 hash）。shader 里按 uv/8 采样 ⇒
    //   屏上一个 texel = 8 屏像素，呈现为 8×8 格阵；两张都是 8 格一组的胶片划痕块。
    {
        struct { const wchar_t* name; UINT slot; GpuTexture* tex; } vhs_tx[2] = {
            { L"CameraFilterPack_VHS1.png", VHS1_SRV_SLOT, &vhs1_tex_ },
            { L"CameraFilterPack_VHS2.png", VHS2_SRV_SLOT, &vhs2_tex_ },
        };
        for (auto& v : vhs_tx) {
            std::wstring cands[3] = {
                exe_dir + L"\\..\\assets\\textures\\" + v.name,
                exe_dir + L"\\assets\\textures\\" + v.name,
                std::wstring(L"D:\\HyperOrbit\\assets\\textures\\") + v.name
            };
            for (const auto& c : cands) {
                if (load_png_to_gpu(c, v.slot, frame_idx, *v.tex)) {
                    std::printf("[Assets] VHS texture loaded %ls (%ux%u)\n",
                                v.name, v.tex->orig_w, v.tex->orig_h);
                    break;
                }
            }
        }
    }
}
