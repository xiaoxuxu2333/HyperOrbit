// renderer_parts/textures.inl — 贴图解码(WIC)、上传、文字纹理、内置精灵（来源 renderer.cpp 原 1747-2277 行）
#include "localization.h"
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

    UINT64 ring_off = 0;
    const bool use_ring = alloc_tex_ring(total_bytes, ring_off);
    ID3D12Resource* up_buf = nullptr;
    uint8_t* mapped = nullptr;
    if (use_ring) {
        up_buf = tex_up_ring_;
        mapped = tex_up_mapped_ + ring_off;
    } else {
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

        if (FAILED(device_->CreateCommittedResource(&hp_up, D3D12_HEAP_FLAG_NONE, &ud,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&up_buf)))) {
            gt.res->Release(); gt.res = nullptr;
            return false;
        }
        D3D12_RANGE rr{0, 0};
        if (FAILED(up_buf->Map(0, &rr, reinterpret_cast<void**>(&mapped)))) {
            up_buf->Release();
            gt.res->Release(); gt.res = nullptr;
            return false;
        }
    }

    for (UINT m = 0; m < mip_count; ++m) {
        const uint8_t* srcpix = (m == 0) ? pixels.data() : mips[m - 1].data();
        const UINT mw = frames[m].Footprint.Width, mh = frames[m].Footprint.Height;
        for (UINT y = 0; y < mh; ++y) {
            std::memcpy(mapped + frames[m].Offset + static_cast<size_t>(y) * frames[m].Footprint.RowPitch,
                        srcpix + static_cast<size_t>(y) * mw * 4, static_cast<size_t>(mw) * 4);
        }
    }
    if (!use_ring) up_buf->Unmap(0, nullptr);

    for (UINT m = 0; m < mip_count; ++m) {
        D3D12_TEXTURE_COPY_LOCATION dst_loc{};
        dst_loc.pResource = gt.res;
        dst_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst_loc.SubresourceIndex = m;

        D3D12_TEXTURE_COPY_LOCATION src_loc{};
        src_loc.pResource = up_buf;
        src_loc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src_loc.PlacedFootprint = frames[m];
        if (use_ring) src_loc.PlacedFootprint.Offset += ring_off;
        cmd_->CopyTextureRegion(&dst_loc, 0, 0, 0, &src_loc, nullptr);
    }

    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = gt.res;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
    b.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    cmd_->ResourceBarrier(1, &b);

    if (!use_ring) upload_trash_[frame_idx].push_back(up_buf);

    g_prof.up_bytes += total_bytes;
    ++g_prof.up_tex;

    gt.orig_w = orig_w;
    gt.orig_h = orig_h;
    gt.srv_slot = srv_slot;

    D3D12_SHADER_RESOURCE_VIEW_DESC srvd{};
    srvd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvd.Texture2D.MipLevels = static_cast<UINT>(mip_count);
    create_srv_at(gt.srv_slot, gt.res, &srvd);
    return true;
}

bool D3D12Renderer::load_dds_rgba_mips_to_gpu(const std::wstring& wpath, UINT srv_slot, UINT frame_idx, GpuTexture& gt) {
    // 6.756：读取原版纸贴图离线完整 mip 链封装成的未压缩 RGBA32 DDS（保留 Unity bottom-up 行序，字节序 R,G,B,A）。
    HANDLE hf = CreateFileW(wpath.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hf == INVALID_HANDLE_VALUE) return false;
    const DWORD fsz = GetFileSize(hf, nullptr);
    if (fsz == INVALID_FILE_SIZE || fsz < 128) { CloseHandle(hf); return false; }
    std::vector<uint8_t> buf(static_cast<size_t>(fsz));
    DWORD got = 0;
    const BOOL rd_ok = ReadFile(hf, buf.data(), fsz, &got, nullptr);
    CloseHandle(hf);
    if (!rd_ok || got != fsz || std::memcmp(buf.data(), "DDS ", 4) != 0) return false;

    auto u32at = [&](size_t off) -> uint32_t { uint32_t v = 0; std::memcpy(&v, buf.data() + off, 4); return v; };
    const uint32_t hdr_sz = u32at(4);
    const uint32_t h = u32at(12), w = u32at(16), mip_count = u32at(28);
    const uint32_t pf_sz = u32at(76), pf_flags = u32at(80), rgb_bits = u32at(88);
    const uint32_t rmask = u32at(92), gmask = u32at(96), bmask = u32at(100), amask = u32at(104);
    if (hdr_sz != 124 || pf_sz != 32 || rgb_bits != 32 || (pf_flags & 0x40u) == 0 ||
        rmask != 0x000000FFu || gmask != 0x0000FF00u || bmask != 0x00FF0000u || amask != 0xFF000000u ||
        w == 0 || h == 0 || mip_count == 0) {
        return false;
    }
    std::vector<std::vector<uint8_t>> mips;
    mips.reserve(mip_count > 1 ? mip_count - 1 : 0);
    std::vector<uint8_t> level0;
    size_t off = 128;
    uint32_t mw = w, mh = h;
    for (uint32_t m = 0; m < mip_count; ++m) {
        const size_t bytes = static_cast<size_t>(mw) * mh * 4u;
        if (off + bytes > buf.size()) return false;
        const uint8_t* src = buf.data() + off;
        if (m == 0) level0.assign(src, src + bytes);
        else mips.emplace_back(src, src + bytes);
        off += bytes;
        mw = mw > 1 ? mw / 2 : 1u;
        mh = mh > 1 ? mh / 2 : 1u;
    }
    static constexpr float kFullTrim[4] = {0.0f, 0.0f, 1.0f, 1.0f};
    return upload_rgba_texture(level0.data(), w, h, srv_slot, frame_idx, gt,
                               &mips, nullptr, DXGI_FORMAT_R8G8B8A8_UNORM, kFullTrim);
}

bool D3D12Renderer::alloc_tex_ring(UINT64 size_bytes, UINT64& out_offset) {
    if (!tex_up_ring_) {
        if (!device_) return false;
        D3D12_HEAP_PROPERTIES hp{};
        hp.Type = D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC rd{};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        rd.Width = TEX_UP_RING_SIZE;
        rd.Height = 1;
        rd.DepthOrArraySize = 1;
        rd.MipLevels = 1;
        rd.SampleDesc.Count = 1;
        rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource),
                reinterpret_cast<void**>(&tex_up_ring_)))) {
            tex_up_ring_ = nullptr;
            return false;
        }
        D3D12_RANGE rr{0, 0};
        if (FAILED(tex_up_ring_->Map(0, &rr, reinterpret_cast<void**>(&tex_up_mapped_)))) {
            tex_up_ring_->Release();
            tex_up_ring_ = nullptr;
            tex_up_mapped_ = nullptr;
            return false;
        }
    }
    if (!tex_up_mapped_ || size_bytes > (TEX_UP_RING_SIZE / 2)) return false;
    static constexpr UINT64 kAlign = 512ull;
    UINT64 aligned_head = (tex_up_head_ + (kAlign - 1ull)) & ~(kAlign - 1ull);
    UINT64 pos = aligned_head % TEX_UP_RING_SIZE;
    if (pos + size_bytes > TEX_UP_RING_SIZE) {
        aligned_head = ((aligned_head / TEX_UP_RING_SIZE) + 1ull) * TEX_UP_RING_SIZE;
        pos = 0;
    }
    if (aligned_head + size_bytes - tex_up_tail_ > TEX_UP_RING_SIZE) {
        return false;
    }
    out_offset = pos;
    tex_up_head_ = aligned_head + size_bytes;
    return true;
}

bool D3D12Renderer::upload_rgba_texture(const uint8_t* rgba, UINT w, UINT h, UINT srv_slot,
                                        UINT frame_idx, GpuTexture& gt,
                                        const std::vector<std::vector<uint8_t>>* mips,
                                        std::vector<D3D12_RESOURCE_BARRIER>* batch_barriers,
                                        DXGI_FORMAT fmt,
                                        const float* pre_trim) {
    const UINT mip_count = (mips && !mips->empty()) ? static_cast<UINT>(1 + mips->size()) : 1u;
    const size_t bpp = (fmt == DXGI_FORMAT_R8_UNORM) ? 1u : 4u;
    D3D12_RESOURCE_DESC td{};
    td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    td.Width = w;
    td.Height = h;
    td.DepthOrArraySize = 1;
    td.MipLevels = static_cast<UINT16>(mip_count);
    td.Format = fmt;
    td.SampleDesc.Count = 1;

    D3D12_HEAP_PROPERTIES hp_def{};
    hp_def.Type = D3D12_HEAP_TYPE_DEFAULT;
    if (FAILED(device_->CreateCommittedResource(&hp_def, D3D12_HEAP_FLAG_NONE, &td,
            D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&gt.res)))) {
        return false;
    }

    D3D12_PLACED_SUBRESOURCE_FOOTPRINT stack_fps[16];
    UINT stack_nrows[16];
    UINT64 stack_rbytes[16];
    std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> heap_fps;
    std::vector<UINT> heap_nrows;
    std::vector<UINT64> heap_rbytes;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT* fps = stack_fps;
    UINT* nrows = stack_nrows;
    UINT64* rbytes = stack_rbytes;
    if (mip_count > 16) {
        heap_fps.resize(mip_count);
        heap_nrows.resize(mip_count);
        heap_rbytes.resize(mip_count);
        fps = heap_fps.data();
        nrows = heap_nrows.data();
        rbytes = heap_rbytes.data();
    }
    UINT64 total_bytes = 0;
    device_->GetCopyableFootprints(&td, 0, mip_count, 0, fps, nrows, rbytes, &total_bytes);

    UINT64 ring_off = 0;
    const bool use_ring = alloc_tex_ring(total_bytes, ring_off);
    ID3D12Resource* up_buf = nullptr;
    uint8_t* mapped = nullptr;
    if (use_ring) {
        up_buf = tex_up_ring_;
        mapped = tex_up_mapped_ + ring_off;
    } else {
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

        if (FAILED(device_->CreateCommittedResource(&hp_up, D3D12_HEAP_FLAG_NONE, &ud,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&up_buf)))) {
            gt.res->Release(); gt.res = nullptr;
            return false;
        }
        D3D12_RANGE rr{0, 0};
        if (FAILED(up_buf->Map(0, &rr, reinterpret_cast<void**>(&mapped)))) {
            up_buf->Release();
            gt.res->Release(); gt.res = nullptr;
            return false;
        }
    }

    for (UINT m = 0; m < mip_count; ++m) {
        const uint8_t* srcpix = (m == 0) ? rgba : (*mips)[m - 1].data();
        const UINT mw = fps[m].Footprint.Width, mh = fps[m].Footprint.Height;
        const size_t src_pitch = static_cast<size_t>(mw) * bpp;
        for (UINT y = 0; y < mh; ++y) {
            uint8_t* dst = mapped + fps[m].Offset + static_cast<size_t>(y) * fps[m].Footprint.RowPitch;
            std::memcpy(dst, srcpix + static_cast<size_t>(y) * src_pitch, src_pitch);
        }
    }
    if (!use_ring) up_buf->Unmap(0, nullptr);

    for (UINT m = 0; m < mip_count; ++m) {
        D3D12_TEXTURE_COPY_LOCATION dst_loc{};
        dst_loc.pResource = gt.res;
        dst_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst_loc.SubresourceIndex = m;
        D3D12_TEXTURE_COPY_LOCATION src_loc{};
        src_loc.pResource = up_buf;
        src_loc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src_loc.PlacedFootprint = fps[m];
        if (use_ring) src_loc.PlacedFootprint.Offset += ring_off;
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

    if (!use_ring) upload_trash_[frame_idx].push_back(up_buf);

    g_prof.up_bytes += total_bytes;
    ++g_prof.up_tex;

    gt.orig_w = w;
    gt.orig_h = h;
    gt.srv_slot = srv_slot;

    // 计算贴图紧致非透明包围盒（仅对 >=64px 且能省 >=25% 填充率的大图裁剪，外扩 pad_px 防 Mip 溢色）
    if (pre_trim != nullptr) {
        set_tex_trim(srv_slot, pre_trim[0], pre_trim[1], pre_trim[2], pre_trim[3]);
    } else if (fmt == DXGI_FORMAT_R8G8B8A8_UNORM && rgba && w >= 64u && h >= 64u) {
        float trim[4];
        compute_alpha_trim(rgba, w, h, trim);
        set_tex_trim(srv_slot, trim[0], trim[1], trim[2], trim[3]);
    } else {
        set_tex_trim(srv_slot, 0.0f, 0.0f, 1.0f, 1.0f);
    }

    D3D12_SHADER_RESOURCE_VIEW_DESC srvd{};
    srvd.Format = fmt;
    srvd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvd.Shader4ComponentMapping = (fmt == DXGI_FORMAT_R8_UNORM)
        ? D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(
              D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1,
              D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1,
              D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1,
              D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_0)
        : D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvd.Texture2D.MipLevels = mip_count;
    create_srv_at(srv_slot, gt.res, &srvd);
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

// 6.750：动态相机/文字缩放会持续产生新的像素字号。旧实现只记录 last_used_frame，却从不回收，
//   导致每个新字号都永久占用一张 GPU 贴图、一个 SRV 槽和一个 HFONT。
//   本函数在 build_frame 等待当前 backbuffer 的旧 GPU 帧之后调用：至少 FRAME_COUNT 帧未使用的项
//   不可能仍被在途命令引用，可以立即释放；缓存项和 SRV 槽留作后续字号复用，不设缓存条数硬顶。
void D3D12Renderer::collect_unused_text_resources() {
    const auto expired = [this](uint64_t used_frame) {
        return used_frame + static_cast<uint64_t>(FRAME_COUNT) <= tex_frame_counter_;
    };
    for (size_t i = 0; i < text_textures_.size(); ++i) {
        TextTex& tt = text_textures_[i];
        if (!tt.tex.res || !expired(tt.last_used_frame)) continue;
        auto key_it = text_tex_idx_.find(tt.cache_key);
        if (key_it != text_tex_idx_.end() && key_it->second == static_cast<int>(i)) {
            text_tex_idx_.erase(key_it);
        }
        tt.tex.res->Release();
        tt.tex.res = nullptr;
        text_tex_free_.push_back(static_cast<int>(i));
    }
    // GDI 字体同样按像素字号缓存。先切回 stock font，保证没有待删 HFONT 仍选在我们的 DC 里。
    if (text_gdi_dc_) SelectObject(text_gdi_dc_, GetStockObject(DEFAULT_GUI_FONT));
    for (auto it = text_gdi_fonts_.begin(); it != text_gdi_fonts_.end();) {
        auto used = text_gdi_font_last_.find(it->first);
        if (used != text_gdi_font_last_.end() && expired(used->second) && DeleteObject(it->second)) {
            text_gdi_font_last_.erase(used);
            it = text_gdi_fonts_.erase(it);
        } else {
            ++it;
        }
    }
}

// 用 GDI 把一行 UTF-16 文字光栅化成白色 + alpha 的 RGBA8 位图（真字体，带 CJK 字体链接）。
// 按 (文字, 像素高) 缓存，SRV 槽位动态扩容、不设缓存条数上限。
int D3D12Renderer::ensure_text_texture(const std::string& utf8, int px, UINT frame_idx,
                                      UINT* out_w, UINT* out_h,
                                      uint8_t font_id, uint8_t align,
                                      uint32_t base_rgb, bool* out_has_color) {
    if (out_has_color) *out_has_color = false;
    if (utf8.empty() || px < 5) return -1;
    px = std::max(5, px);
    const bool may_have_tags = (utf8.find('<') != std::string::npos);
    uint64_t key = 14695981039346656037ULL;
    key ^= static_cast<uint64_t>(static_cast<uint32_t>(px));
    key *= 1099511628211ULL;
    key ^= static_cast<uint64_t>((static_cast<uint32_t>(font_id) << 8) | align);
    key *= 1099511628211ULL;
    if (may_have_tags) {
        key ^= static_cast<uint64_t>(base_rgb & 0xFFFFFFu);
        key *= 1099511628211ULL;
    }
    key ^= static_cast<uint64_t>(utf8.size());
    key *= 1099511628211ULL;
    for (unsigned char ch : utf8) {
        key ^= ch;
        key *= 1099511628211ULL;
    }
    {
        auto hit = text_tex_idx_.find(key);
        if (hit != text_tex_idx_.end()) {
            TextTex& it = text_textures_[static_cast<size_t>(hit->second)];
            it.last_used_frame = tex_frame_counter_;
            if (out_w) *out_w = it.w;
            if (out_h) *out_h = it.h;
            if (out_has_color) *out_has_color = it.has_color;
            return static_cast<int>(it.tex.srv_slot);
        }
    }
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

    static const wchar_t* kFontNames[7] = {
        L"Microsoft YaHei UI", L"Arial", L"Comic Sans MS", L"Courier New",
        L"Georgia", L"Impact", L"Times New Roman"
    };
    const uint8_t fid = (font_id < 7) ? font_id : 0;
    // S4-7：scrTextDecoration.SetFont 把 Unity Text.lineSpacing 乘上 fontData.lineSpacing
    //   （RDString.GetFontDataForLanguage：中文 1.0 / 日文 1.1 / 其余 0.75）。只影响行与行之间的步进，
    //   单行与字形本身不受影响；末行不缩放，避免裁掉最后一行的字形下沿。
    const float line_spacing_mul = ho::text_line_spacing_mul(fid);
    auto get_font = [&](int spx, bool bold, bool italic, bool underline = false, bool strike = false) -> HFONT {
        const uint64_t fkey = (static_cast<uint64_t>(fid) << 32) |
                              (bold ? (1ULL << 30) : 0ULL) |
                              (italic ? (1ULL << 29) : 0ULL) |
                              (underline ? (1ULL << 28) : 0ULL) |
                              (strike ? (1ULL << 27) : 0ULL) |
                              static_cast<uint32_t>(spx);
        auto fit = text_gdi_fonts_.find(fkey);
        if (fit != text_gdi_fonts_.end()) {
            text_gdi_font_last_[fkey] = tex_frame_counter_;
            return fit->second;
        }
        HFONT f = CreateFontW(-spx, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL,
                              italic ? TRUE : FALSE, underline ? TRUE : FALSE, strike ? TRUE : FALSE,
                              DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                              DEFAULT_PITCH | FF_DONTCARE, kFontNames[fid]);
        if (!f) f = CreateFontW(-spx, 0, 0, 0, bold ? FW_BOLD : FW_NORMAL,
                                italic ? TRUE : FALSE, underline ? TRUE : FALSE, strike ? TRUE : FALSE,
                                DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                                DEFAULT_PITCH | FF_DONTCARE, L"Arial");
        if (f) {
            text_gdi_fonts_[fkey] = f;
            text_gdi_font_last_[fkey] = tex_frame_counter_;
        }
        return f;
    };

    HFONT font = get_font(px, false, false);
    if (!font) return -1;
    HGDIOBJ old_font = SelectObject(dc, font);

    if (!may_have_tags) {
        std::vector<std::wstring> lines;
        {
            size_t start = 0;
            while (start <= wtext.size()) {
                size_t pos = wtext.find(L'\n', start);
                std::wstring ln = (pos == std::wstring::npos) ? wtext.substr(start) : wtext.substr(start, pos - start);
                if (!ln.empty() && ln.back() == L'\r') ln.pop_back();
                lines.push_back(std::move(ln));
                if (pos == std::wstring::npos) break;
                start = pos + 1;
            }
        }
        int max_w = 1, tot_h = 0;
        std::vector<int> line_w(lines.size(), 0);
        std::vector<int> line_h(lines.size(), px);
        std::vector<int> line_step(lines.size(), 0);
        for (size_t i = 0; i < lines.size(); ++i) {
            if (lines[i].empty()) {
                line_h[i] = std::max(1, px);
            } else {
                SIZE sz{};
                GetTextExtentPoint32W(dc, lines[i].c_str(), static_cast<int>(lines[i].size()), &sz);
                line_w[i] = static_cast<int>(sz.cx);
                line_h[i] = std::max(1, static_cast<int>(sz.cy));
            }
            max_w = std::max(max_w, line_w[i]);
            line_step[i] = (i + 1 == lines.size())
                               ? line_h[i]
                               : std::max(1, static_cast<int>(std::lround(line_h[i] * line_spacing_mul)));
            tot_h += line_step[i];
        }
        const int tw = std::max(1, max_w + 4);
        const int th = std::max(1, tot_h + 4);

        if (!text_dib_ || tw > text_dib_w_ || th > text_dib_h_) {
            if (text_dib_) {
                DeleteObject(text_dib_);
                text_dib_ = nullptr;
                text_dib_bits_ = nullptr;
            }
            const int nw = std::max(256, std::max(tw, text_dib_w_));
            const int nh = std::max(128, std::max(th, text_dib_h_));
            BITMAPINFO bi{};
            bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            bi.bmiHeader.biWidth = nw;
            bi.bmiHeader.biHeight = -nh;          // top-down
            bi.bmiHeader.biPlanes = 1;
            bi.bmiHeader.biBitCount = 32;
            bi.bmiHeader.biCompression = BI_RGB;
            text_dib_ = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &text_dib_bits_, nullptr, 0);
            if (!text_dib_ || !text_dib_bits_) {
                text_dib_ = nullptr;
                text_dib_bits_ = nullptr;
                text_dib_w_ = 0;
                text_dib_h_ = 0;
                SelectObject(dc, old_font);
                return -1;
            }
            text_dib_w_ = nw;
            text_dib_h_ = nh;
        }
        HGDIOBJ old_bmp = SelectObject(dc, text_dib_);
        for (int y = 0; y < th; ++y) {
            std::memset(static_cast<uint8_t*>(text_dib_bits_) + static_cast<size_t>(y) * text_dib_w_ * 4, 0,
                        static_cast<size_t>(tw) * 4);
        }
        int cur_y = 2;
        for (size_t i = 0; i < lines.size(); ++i) {
            if (!lines[i].empty()) {
                int ox = 2;
                if (align == 1) ox = 2 + (max_w - line_w[i]) / 2;
                else if (align == 2) ox = 2 + (max_w - line_w[i]);
                TextOutW(dc, ox, cur_y, lines[i].c_str(), static_cast<int>(lines[i].size()));
            }
            cur_y += line_step[i];
        }
        GdiFlush();

        // BGRA → R8_UNORM（亮度即 alpha，SRV swizzle 补齐 RGB=1.0）
        text_rgba_scratch_.resize(static_cast<size_t>(tw) * th);
        uint8_t* lum_buf = text_rgba_scratch_.data();
        const uint8_t* src = static_cast<const uint8_t*>(text_dib_bits_);
        int tx0 = tw, ty0 = th, tx1 = 0, ty1 = 0;
        for (int y = 0; y < th; ++y) {
            const uint8_t* srow = src + static_cast<size_t>(y) * text_dib_w_ * 4;
            uint8_t* drow = lum_buf + static_cast<size_t>(y) * tw;
            for (int x = 0; x < tw; ++x) {
                const size_t o = static_cast<size_t>(x) * 4;
                const uint8_t b = srow[o + 0], g = srow[o + 1], r = srow[o + 2];
                const uint8_t lum = static_cast<uint8_t>((r * 77 + g * 151 + b * 28) >> 8);
                drow[x] = lum;
                if (lum > 0) {
                    if (x < tx0) tx0 = x;
                    if (x + 1 > tx1) tx1 = x + 1;
                    if (y < ty0) ty0 = y;
                    if (y + 1 > ty1) ty1 = y + 1;
                }
            }
        }

        SelectObject(dc, old_bmp);
        SelectObject(dc, old_font);

        TextTex tt;
        tt.text = wtext;
        tt.px = px;
        tt.font_id = font_id;
        tt.align = align;
        tt.w = static_cast<UINT>(tw);
        tt.h = static_cast<UINT>(th);
        tt.has_color = false;
        tt.last_used_frame = tex_frame_counter_;
        tt.cache_key = key;
        float trim[4] = {0.0f, 0.0f, 1.0f, 1.0f};
        if (tx0 < tx1 && ty0 < ty1) {
            const float inv_w = 1.0f / static_cast<float>(tw);
            const float inv_h = 1.0f / static_cast<float>(th);
            trim[0] = static_cast<float>(std::max(0, tx0 - 1)) * inv_w;
            trim[1] = static_cast<float>(std::max(0, ty0 - 1)) * inv_h;
            trim[2] = static_cast<float>(std::min(tw, tx1 + 1)) * inv_w;
            trim[3] = static_cast<float>(std::min(th, ty1 + 1)) * inv_h;
        }
        size_t dst_idx = text_textures_.size();
        const bool reuse = !text_tex_free_.empty();
        int slot = -1;
        if (reuse) {
            dst_idx = text_tex_free_.back();
            text_tex_free_.pop_back();
            slot = static_cast<int>(text_textures_[dst_idx].tex.srv_slot);
        } else {
            if (!ensure_srv_capacity(next_srv_slot_ + 1, frame_idx)) return -1;
            slot = static_cast<int>(next_srv_slot_++);
        }
        tt.tex.srv_slot = static_cast<UINT>(slot);
        if (!upload_rgba_texture(lum_buf, tt.w, tt.h, static_cast<UINT>(slot), frame_idx,
                                 tt.tex, nullptr, nullptr, DXGI_FORMAT_R8_UNORM, trim)) {
            if (reuse) text_tex_free_.push_back(static_cast<int>(dst_idx));
            return -1;
        }
        if (reuse) text_textures_[dst_idx] = std::move(tt);
        else {
            text_textures_.push_back(std::move(tt));
            dst_idx = text_textures_.size() - 1;
        }
        text_tex_idx_[key] = static_cast<int>(dst_idx);
        if (g_prof.on) {
            const double dt = prof_now_ms() - t_tt0;
            g_prof.text_tex_ms += dt;
            g_prof.text_tex_cnt++;
            if (dt > g_prof.text_tex_max) g_prof.text_tex_max = dt;
        }
        if (out_w) *out_w = text_textures_[dst_idx].w;
        if (out_h) *out_h = text_textures_[dst_idx].h;
        if (out_has_color) *out_has_color = false;
        return static_cast<int>(slot);
    }

    // Unity RichTag 路径：解析 <b> / <i> / <u> / <s> / <size=N> / <color=...> / <alpha=#XX>（跨行保持标签栈）
    struct RichSpan {
        std::wstring text;
        bool bold = false;
        bool italic = false;
        bool underline = false;
        bool strike = false;
        int px = 16;
        bool has_col = false;
        uint8_t r = 255, g = 255, b = 255, a = 255;
        int w = 0, h = 0;
    };
    struct RichCol { uint8_t r = 255, g = 255, b = 255, a = 255; };
    const uint8_t base_r = static_cast<uint8_t>((base_rgb >> 16) & 0xFFu);
    const uint8_t base_g = static_cast<uint8_t>((base_rgb >> 8) & 0xFFu);
    const uint8_t base_b = static_cast<uint8_t>(base_rgb & 0xFFu);

    auto lower_ascii = [](std::string s) {
        for (char& c : s) {
            if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        return s;
    };
    auto parse_rich_color = [&](const std::string& raw, RichCol& out_c) -> bool {
        std::string s = lower_ascii(raw);
        if (!s.empty() && s.front() == '"' && s.back() == '"' && s.size() >= 2) {
            s = s.substr(1, s.size() - 2);
        }
        if (!s.empty() && s[0] == '#') {
            auto hex_val = [](char c) -> int {
                if (c >= '0' && c <= '9') return c - '0';
                if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
                return -1;
            };
            if (s.size() == 4 || s.size() == 5) {
                int v[4]{};
                for (size_t k = 1; k < s.size(); ++k) {
                    v[k - 1] = hex_val(s[k]);
                    if (v[k - 1] < 0) return false;
                }
                out_c.r = static_cast<uint8_t>(v[0] * 17);
                out_c.g = static_cast<uint8_t>(v[1] * 17);
                out_c.b = static_cast<uint8_t>(v[2] * 17);
                out_c.a = (s.size() == 5) ? static_cast<uint8_t>(v[3] * 17) : 255;
                return true;
            }
            if (s.size() == 7 || s.size() == 9) {
                int v[8]{};
                for (size_t k = 1; k < s.size(); ++k) {
                    v[k - 1] = hex_val(s[k]);
                    if (v[k - 1] < 0) return false;
                }
                out_c.r = static_cast<uint8_t>((v[0] << 4) | v[1]);
                out_c.g = static_cast<uint8_t>((v[2] << 4) | v[3]);
                out_c.b = static_cast<uint8_t>((v[4] << 4) | v[5]);
                out_c.a = (s.size() == 9) ? static_cast<uint8_t>((v[6] << 4) | v[7]) : 255;
                return true;
            }
            return false;
        }
        struct NamedCol { const char* name; uint8_t r, g, b; };
        static const NamedCol kCols[] = {
            {"aqua", 0, 255, 255}, {"cyan", 0, 255, 255}, {"black", 0, 0, 0},
            {"blue", 0, 0, 255}, {"brown", 165, 42, 42}, {"darkblue", 0, 0, 160},
            {"fuchsia", 255, 0, 255}, {"magenta", 255, 0, 255}, {"green", 0, 128, 0},
            {"grey", 128, 128, 128}, {"gray", 128, 128, 128}, {"lightblue", 173, 216, 230},
            {"lime", 0, 255, 0}, {"maroon", 128, 0, 0}, {"navy", 0, 0, 128},
            {"olive", 128, 128, 0}, {"orange", 255, 165, 0}, {"purple", 128, 0, 128},
            {"red", 255, 0, 0}, {"silver", 192, 192, 192}, {"teal", 0, 128, 128},
            {"white", 255, 255, 255}, {"yellow", 255, 255, 0},
        };
        for (const auto& nc : kCols) {
            if (s == nc.name) {
                out_c = {nc.r, nc.g, nc.b, 255};
                return true;
            }
        }
        return false;
    };

    int bold_depth = 0;
    int italic_depth = 0;
    int underline_depth = 0;
    int strike_depth = 0;
    std::vector<int> size_stack;
    std::vector<RichCol> col_stack;
    std::vector<uint8_t> alpha_stack;
    bool any_color = false;

    std::vector<std::vector<RichSpan>> rich_lines(1);
    std::string cur_run;
    auto flush_run = [&]() {
        if (cur_run.empty()) return;
        std::wstring wrun = r_utf8_to_wide(cur_run);
        cur_run.clear();
        if (wrun.empty()) return;
        RichSpan sp;
        sp.text = std::move(wrun);
        sp.bold = (bold_depth > 0);
        sp.italic = (italic_depth > 0);
        sp.underline = (underline_depth > 0);
        sp.strike = (strike_depth > 0);
        sp.px = size_stack.empty() ? px : size_stack.back();
        if (!col_stack.empty()) {
            sp.has_col = true;
            sp.r = col_stack.back().r;
            sp.g = col_stack.back().g;
            sp.b = col_stack.back().b;
            sp.a = col_stack.back().a;
            any_color = true;
        } else {
            sp.has_col = false;
            sp.r = base_r;
            sp.g = base_g;
            sp.b = base_b;
            sp.a = 255;
        }
        if (!alpha_stack.empty()) {
            sp.a = static_cast<uint8_t>((static_cast<uint32_t>(sp.a) * alpha_stack.back() + 127u) / 255u);
            sp.has_col = true;
            any_color = true;
        }
        rich_lines.back().push_back(std::move(sp));
    };

    for (size_t i = 0; i < utf8.size();) {
        if (utf8[i] == '\r') { ++i; continue; }
        if (utf8[i] == '\n') {
            flush_run();
            rich_lines.emplace_back();
            ++i;
            continue;
        }
        if (utf8[i] == '<') {
            const size_t close = utf8.find('>', i);
            if (close != std::string::npos && close - i <= 32) {
                const std::string tag_raw = utf8.substr(i + 1, close - i - 1);
                const std::string tag = lower_ascii(tag_raw);
                flush_run();
                if (tag == "b") ++bold_depth;
                else if (tag == "/b") bold_depth = std::max(0, bold_depth - 1);
                else if (tag == "i") ++italic_depth;
                else if (tag == "/i") italic_depth = std::max(0, italic_depth - 1);
                else if (tag == "u") ++underline_depth;
                else if (tag == "/u") underline_depth = std::max(0, underline_depth - 1);
                else if (tag == "s") ++strike_depth;
                else if (tag == "/s") strike_depth = std::max(0, strike_depth - 1);
                else if (tag.rfind("size=", 0) == 0) {
                    const double n = std::atof(tag.c_str() + 5);
                    const int spx = std::max(5, static_cast<int>(std::lround(static_cast<double>(px) * (n / 40.0))));
                    size_stack.push_back(spx);
                } else if (tag == "/size") {
                    if (!size_stack.empty()) size_stack.pop_back();
                } else if (tag.rfind("color=", 0) == 0) {
                    RichCol c;
                    if (parse_rich_color(tag_raw.substr(6), c)) col_stack.push_back(c);
                } else if (tag == "/color") {
                    if (!col_stack.empty()) col_stack.pop_back();
                } else if (tag.rfind("alpha=#", 0) == 0 && tag.size() == 9) {
                    auto hv = [](char c) -> int {
                        if (c >= '0' && c <= '9') return c - '0';
                        if (c >= 'a' && c <= 'f') return 10 + (c - 'a');
                        return -1;
                    };
                    const int hi = hv(tag[7]), lo = hv(tag[8]);
                    if (hi >= 0 && lo >= 0) alpha_stack.push_back(static_cast<uint8_t>((hi << 4) | lo));
                } else if (tag == "/alpha") {
                    if (!alpha_stack.empty()) alpha_stack.pop_back();
                }
                i = close + 1;
                continue;
            }
        }
        cur_run.push_back(utf8[i]);
        ++i;
    }
    flush_run();

    int max_w = 1, tot_h = 0;
    std::vector<int> line_w(rich_lines.size(), 0);
    std::vector<int> line_h(rich_lines.size(), px);
    std::vector<int> line_step(rich_lines.size(), 0);
    bool any_italic = false;
    for (size_t i = 0; i < rich_lines.size(); ++i) {
        int lw = 0;
        int lh = 0;
        for (auto& sp : rich_lines[i]) {
            if (sp.italic) any_italic = true;
            HFONT sf = get_font(sp.px, sp.bold, sp.italic, sp.underline, sp.strike);
            if (sf) SelectObject(dc, sf);
            SIZE sz{};
            GetTextExtentPoint32W(dc, sp.text.c_str(), static_cast<int>(sp.text.size()), &sz);
            sp.w = static_cast<int>(sz.cx);
            sp.h = std::max(1, static_cast<int>(sz.cy));
            lw += sp.w;
            lh = std::max(lh, sp.h);
        }
        line_w[i] = lw;
        line_h[i] = (lh > 0) ? lh : std::max(1, px);
        max_w = std::max(max_w, line_w[i]);
        line_step[i] = (i + 1 == rich_lines.size())
                           ? line_h[i]
                           : std::max(1, static_cast<int>(std::lround(line_h[i] * line_spacing_mul)));
        tot_h += line_step[i];
    }
    const int margin_x = any_italic ? 6 : 2;
    const int tw = std::max(1, max_w + margin_x * 2);
    const int th = std::max(1, tot_h + 4);

    if (!text_dib_ || tw > text_dib_w_ || th > text_dib_h_) {
        if (text_dib_) {
            DeleteObject(text_dib_);
            text_dib_ = nullptr;
            text_dib_bits_ = nullptr;
        }
        const int nw = std::max(256, std::max(tw, text_dib_w_));
        const int nh = std::max(128, std::max(th, text_dib_h_));
        BITMAPINFO bi{};
        bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        bi.bmiHeader.biWidth = nw;
        bi.bmiHeader.biHeight = -nh;          // top-down
        bi.bmiHeader.biPlanes = 1;
        bi.bmiHeader.biBitCount = 32;
        bi.bmiHeader.biCompression = BI_RGB;
        text_dib_ = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &text_dib_bits_, nullptr, 0);
        if (!text_dib_ || !text_dib_bits_) {
            text_dib_ = nullptr;
            text_dib_bits_ = nullptr;
            text_dib_w_ = 0;
            text_dib_h_ = 0;
            SelectObject(dc, old_font);
            return -1;
        }
        text_dib_w_ = nw;
        text_dib_h_ = nh;
    }
    HGDIOBJ old_bmp = SelectObject(dc, text_dib_);

    DXGI_FORMAT upload_fmt = DXGI_FORMAT_R8_UNORM;
    const uint8_t* upload_ptr = nullptr;
    std::vector<uint8_t> rgba_buf;

    if (!any_color) {
        for (int y = 0; y < th; ++y) {
            std::memset(static_cast<uint8_t*>(text_dib_bits_) + static_cast<size_t>(y) * text_dib_w_ * 4, 0,
                        static_cast<size_t>(tw) * 4);
        }
        int cur_y = 2;
        for (size_t i = 0; i < rich_lines.size(); ++i) {
            int cur_x = margin_x;
            if (align == 1) cur_x = margin_x + (max_w - line_w[i]) / 2;
            else if (align == 2) cur_x = margin_x + (max_w - line_w[i]);
            for (const auto& sp : rich_lines[i]) {
                HFONT sf = get_font(sp.px, sp.bold, sp.italic, sp.underline, sp.strike);
                if (sf) SelectObject(dc, sf);
                const int sy = cur_y + (line_h[i] - sp.h);
                TextOutW(dc, cur_x, sy, sp.text.c_str(), static_cast<int>(sp.text.size()));
                cur_x += sp.w;
            }
            cur_y += line_step[i];
        }
        GdiFlush();
        text_rgba_scratch_.resize(static_cast<size_t>(tw) * th);
        uint8_t* lum_buf = text_rgba_scratch_.data();
        const uint8_t* src = static_cast<const uint8_t*>(text_dib_bits_);
        for (int y = 0; y < th; ++y) {
            const uint8_t* srow = src + static_cast<size_t>(y) * text_dib_w_ * 4;
            uint8_t* drow = lum_buf + static_cast<size_t>(y) * tw;
            for (int x = 0; x < tw; ++x) {
                const size_t o = static_cast<size_t>(x) * 4;
                const uint8_t b = srow[o + 0], g = srow[o + 1], r = srow[o + 2];
                drow[x] = static_cast<uint8_t>((r * 77 + g * 151 + b * 28) >> 8);
            }
        }
        upload_fmt = DXGI_FORMAT_R8_UNORM;
        upload_ptr = lum_buf;
    } else {
        rgba_buf.assign(static_cast<size_t>(tw) * th * 4, 0);
        int cur_y = 2;
        for (size_t i = 0; i < rich_lines.size(); ++i) {
            int cur_x = margin_x;
            if (align == 1) cur_x = margin_x + (max_w - line_w[i]) / 2;
            else if (align == 2) cur_x = margin_x + (max_w - line_w[i]);
            for (const auto& sp : rich_lines[i]) {
                const int sy = cur_y + (line_h[i] - sp.h);
                const int x0 = std::max(0, cur_x - 6);
                const int x1 = std::min(tw, cur_x + sp.w + 6);
                const int y0 = std::max(0, sy);
                const int y1 = std::min(th, sy + sp.h);
                if (x1 > x0 && y1 > y0) {
                    for (int y = y0; y < y1; ++y) {
                        std::memset(static_cast<uint8_t*>(text_dib_bits_) +
                                        (static_cast<size_t>(y) * text_dib_w_ + static_cast<size_t>(x0)) * 4,
                                    0, static_cast<size_t>(x1 - x0) * 4);
                    }
                    HFONT sf = get_font(sp.px, sp.bold, sp.italic, sp.underline, sp.strike);
                    if (sf) SelectObject(dc, sf);
                    TextOutW(dc, cur_x, sy, sp.text.c_str(), static_cast<int>(sp.text.size()));
                    GdiFlush();
                    const uint8_t* src = static_cast<const uint8_t*>(text_dib_bits_);
                    for (int y = y0; y < y1; ++y) {
                        const uint8_t* srow = src + static_cast<size_t>(y) * text_dib_w_ * 4;
                        uint8_t* drow = rgba_buf.data() + static_cast<size_t>(y) * tw * 4;
                        for (int x = x0; x < x1; ++x) {
                            const size_t o = static_cast<size_t>(x) * 4;
                            const uint8_t cov = static_cast<uint8_t>((srow[o + 2] * 77 + srow[o + 1] * 151 + srow[o + 0] * 28) >> 8);
                            if (cov == 0) continue;
                            const uint8_t sa = static_cast<uint8_t>((static_cast<uint32_t>(cov) * sp.a + 127u) / 255u);
                            if (sa == 0) continue;
                            const uint32_t inv = 255u - sa;
                            drow[o + 0] = static_cast<uint8_t>((static_cast<uint32_t>(sp.r) * sa + drow[o + 0] * inv + 127u) / 255u);
                            drow[o + 1] = static_cast<uint8_t>((static_cast<uint32_t>(sp.g) * sa + drow[o + 1] * inv + 127u) / 255u);
                            drow[o + 2] = static_cast<uint8_t>((static_cast<uint32_t>(sp.b) * sa + drow[o + 2] * inv + 127u) / 255u);
                            drow[o + 3] = static_cast<uint8_t>(std::min<uint32_t>(255u, sa + (drow[o + 3] * inv + 127u) / 255u));
                        }
                    }
                }
                cur_x += sp.w;
            }
            cur_y += line_step[i];
        }
        upload_fmt = DXGI_FORMAT_R8G8B8A8_UNORM;
        upload_ptr = rgba_buf.data();
    }

    SelectObject(dc, old_bmp);
    SelectObject(dc, old_font);

    TextTex tt;
    tt.text = wtext;
    tt.px = px;
    tt.font_id = font_id;
    tt.align = align;
    tt.w = static_cast<UINT>(tw);
    tt.h = static_cast<UINT>(th);
    tt.has_color = any_color;
    tt.last_used_frame = tex_frame_counter_;
    tt.cache_key = key;
    size_t dst_idx = text_textures_.size();
    const bool reuse = !text_tex_free_.empty();
    int slot = -1;
    if (reuse) {
        dst_idx = text_tex_free_.back();
        text_tex_free_.pop_back();
        slot = static_cast<int>(text_textures_[dst_idx].tex.srv_slot);
    } else {
        if (!ensure_srv_capacity(next_srv_slot_ + 1, frame_idx)) return -1;
        slot = static_cast<int>(next_srv_slot_++);
    }
    tt.tex.srv_slot = static_cast<UINT>(slot);
    if (!upload_rgba_texture(upload_ptr, tt.w, tt.h, static_cast<UINT>(slot), frame_idx,
                             tt.tex, nullptr, nullptr, upload_fmt)) {
        if (reuse) text_tex_free_.push_back(static_cast<int>(dst_idx));
        return -1;
    }
    if (reuse) text_textures_[dst_idx] = std::move(tt);
    else {
        text_textures_.push_back(std::move(tt));
        dst_idx = text_textures_.size() - 1;
    }
    text_tex_idx_[key] = static_cast<int>(dst_idx);
    if (g_prof.on) {
        const double dt = prof_now_ms() - t_tt0;
        g_prof.text_tex_ms += dt;
        g_prof.text_tex_cnt++;
        if (dt > g_prof.text_tex_max) g_prof.text_tex_max = dt;
    }
    if (out_w) *out_w = text_textures_[dst_idx].w;
    if (out_h) *out_h = text_textures_[dst_idx].h;
    if (out_has_color) *out_has_color = any_color;
    return static_cast<int>(slot);
}

void D3D12Renderer::ensure_builtin_sprites(UINT frame_idx) {
    if (builtin_sprites_loaded_) return;
    builtin_sprites_loaded_ = true;

    std::wstring sprite_dir = assets::sprite_root();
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
        L"..\\textures\\portal_particle_2.png",
        L"..\\textures\\default_particle.png",   // BS_PLANET_PARTICLE：行星 Core/Sparks 粒子的软点
        L"..\\textures\\Rotating_Petals_1.png",
        L"..\\textures\\Rotating_Petals_2.png",
        L"..\\textures\\Rotating_Petals_3.png"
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
        std::wstring p = assets::find_rel(L"textures\\cfp_tv_noise3.png");
        if (!p.empty() && load_png_to_gpu(p, NOISE_SRV_SLOT, frame_idx, noise_tex_)) {
            std::printf("[Assets] Noise_TV_3 texture loaded (%ux%u)\n", noise_tex_.orig_w, noise_tex_.orig_h);
        }
    }
    // 6.752：Noise_TV_2 的噪点贴图 CameraFilterPack_TV_Noise2（NOISE2_SRV_SLOT，post 的 t33）
    {
        std::wstring p = assets::find_rel(L"textures\\CameraFilterPack_TV_Noise2.png");
        if (!p.empty() && load_png_to_gpu(p, NOISE2_SRV_SLOT, frame_idx, noise2_tex_)) {
            std::printf("[Assets] Noise_TV_2 texture loaded (%ux%u)\n", noise2_tex_.orig_w, noise2_tex_.orig_h);
        }
    }

    // 6.362：CameraFilterPackLegacy_Blizzard 的雪花贴图。原版 Resources.Load("CameraFilterPack_Blizzard1")，
    //   1024×1024 DXT5，已从 resources.assets 导出（temp\evidence\tex\CameraFilterPack_Blizzard1_1024x1024.png）。
    //   IL 已确认绑定名是 `_MainTex2`（见台账 6.361）。
    {
        std::wstring p = assets::find_rel(L"textures\\cfp_blizzard1.png");
        if (!p.empty() && load_png_to_gpu(p, SNOW_SRV_SLOT, frame_idx, snow_tex_)) {
            std::printf("[Assets] Blizzard texture loaded (%ux%u)\n", snow_tex_.orig_w, snow_tex_.orig_h);
        }
    }

    // 6.364：Rain 的雨贴图。原版 SetTexture("Texture2", Resources.Load("CameraFilterPack_Atmosphere_Rain_FX"))，
    //   1024×1024（temp\evidence\tex\CameraFilterPack_Atmosphere_Rain_FX_1024x1024.png）。
    //   asm 只取它的 .x（红通道，雨丝亮度）与 (0,0) 附近的 .y（闪光常数项）。
    {
        std::wstring p = assets::find_rel(L"textures\\cfp_rain.png");
        if (!p.empty() && load_png_to_gpu(p, RAIN_SRV_SLOT, frame_idx, rain_tex_)) {
            std::printf("[Assets] Rain texture loaded (%ux%u)\n", rain_tex_.orig_w, rain_tex_.orig_h);
        }
    }

    // 6.370：Static(Noise_TV) 的雪花贴图。原版材质的两个 sampler 之间没有声明的贴图属性，
    //   资源侧查不到它的名字；实测原版 I=100 帧（整屏 = 纯雪花）的统计与
    //   assets\textures\CameraFilterPack_TV_Noise.png 完全一致：
    //     均值 127.7 / std 60（我方贴图 127.69 / 60.15）、相邻像素差 66（放大到 7.5 px/texel 后 7.07）、
    //     频谱上限 ≈128 cyc/1920（= 1920/2/7.5，与「256 贴图按 UV 拉伸满屏」自洽）。
    //   Noise3（Noise_TV_3 用的那张，mean 143.9 / std 67.6 / 相邻差 37）统计不同，不能混用。
    {
        std::wstring p = assets::find_rel(L"textures\\CameraFilterPack_TV_Noise.png");
        if (!p.empty() && load_png_to_gpu(p, STATIC_NOISE_SRV_SLOT, frame_idx, static_noise_tex_)) {
            std::printf("[Assets] Static noise texture loaded (%ux%u)\n",
                        static_noise_tex_.orig_w, static_noise_tex_.orig_h);
        }
    }

    // 6.447：Fly_Vision 的偏移图（原版 Resources.Load("CameraFilterPack_Fly_VisionFX")，512×512）
    {
        std::wstring p = assets::find_rel(L"textures\\CameraFilterPack_Fly_VisionFX.png");
        if (!p.empty() && load_png_to_gpu(p, FLY_SRV_SLOT, frame_idx, fly_tex_)) {
            std::printf("[Assets] Fly texture loaded (%ux%u)\n", fly_tex_.orig_w, fly_tex_.orig_h);
        }
    }

    // 6.372：Real_VHS 的两张胶片贴图。原版 Resources.Load("CameraFilterPack_VHS1"/"CameraFilterPack_VHS2")，
    //   各 2048×2048（temp\evidence\tex\ 与 assets\textures\ 同 hash）。shader 里按 uv/8 采样 ⇒
    //   屏上一个 texel = 8 屏像素，呈现为 8×8 格阵；两张都是 8 格一组的胶片划痕块。
    {
        struct { const wchar_t* rel; const wchar_t* name; UINT slot; GpuTexture* tex; } vhs_tx[2] = {
            { L"textures\\CameraFilterPack_VHS1.png", L"CameraFilterPack_VHS1.png", VHS1_SRV_SLOT, &vhs1_tex_ },
            { L"textures\\CameraFilterPack_VHS2.png", L"CameraFilterPack_VHS2.png", VHS2_SRV_SLOT, &vhs2_tex_ },
        };
        for (auto& v : vhs_tx) {
            std::wstring p = assets::find_rel(v.rel);
            if (!p.empty() && load_png_to_gpu(p, v.slot, frame_idx, *v.tex)) {
                std::printf("[Assets] VHS texture loaded %ls (%ux%u)\n",
                            v.name, v.tex->orig_w, v.tex->orig_h);
            }
        }
    }

    // Group B 批量滤镜外挂贴图（t14[0..12]，GEN_TEX_SRV_BASE..+12；缺失时填 1x1 黑图防空描述符）
    {
        static constexpr const wchar_t* kGenTexRel[GEN_TEX_COUNT] = {
            L"textures\\CameraFilterPack_WaterDrop.png",
            L"textures\\CameraFilterPack_Paper2.png",
            L"textures\\CameraFilterPack_Paper1.png",
            L"textures\\CameraFilterPack_Paper3.png",
            L"textures\\CameraFilterPack_Paper4.png",
            L"textures\\CameraFilterPack_eyes_vision_1.png",
            L"textures\\CameraFilterPack_eyes_vision_2.png",
            L"textures\\CameraFilterPack_OldFilm1.png",
            L"textures\\CameraFilterPack_OldFilm2.png",
            L"textures\\CameraFilterPack_TV_BrokenGlass1.png",
            L"textures\\CameraFilterPack_TV_BrokenGlass_2.png",
            L"textures\\CameraFilterPack_TV_HorrorFX.png",
            L"textures\\CameraFilterPack_TV_Arcade1.png",
        };
        // 6.756：纸贴图槽 i=1..4（Paper2/1/3/4）优先加载原版离线完整 mip 链 DDS（CameraFilterPack_Drawing_Paper 的 pap2
        // 扭曲采样依赖高层 mip，仅 LOD0 会使刷痕退化为 LOD0 高频竖纹，见台账 6.756）；缺失时回退 PNG 并开盒式 mip 兜底。
        static constexpr const wchar_t* kGenPaperDdsRel[] = {
            L"textures\\CameraFilterPack_Paper2_mips.dds",
            L"textures\\CameraFilterPack_Paper1_mips.dds",
            L"textures\\CameraFilterPack_Paper3_mips.dds",
            L"textures\\CameraFilterPack_Paper4_mips.dds",
        };
        static constexpr uint8_t kBlack1x1[4] = {0, 0, 0, 255};
        for (UINT i = 0; i < GEN_TEX_COUNT; ++i) {
            bool loaded = false;
            if (i >= 1 && i <= 4) {
                std::wstring dp = assets::find_rel(kGenPaperDdsRel[i - 1]);
                if (!dp.empty()) loaded = load_dds_rgba_mips_to_gpu(dp, GEN_TEX_SRV_BASE + i, frame_idx, gen_tex_[i]);
            }
            if (!loaded) {
                std::wstring p = assets::find_rel(kGenTexRel[i]);
                const bool paper_mips = (i >= 1 && i <= 4);
                if (p.empty() || !load_png_to_gpu(p, GEN_TEX_SRV_BASE + i, frame_idx, gen_tex_[i], paper_mips)) {
                    upload_rgba_texture(kBlack1x1, 1, 1, GEN_TEX_SRV_BASE + i, frame_idx, gen_tex_[i]);
                }
            }
        }
    }
}

void D3D12Renderer::ensure_hud_font(UINT frame_idx) {
    if (hud_font_loaded_) return;
    hud_font_loaded_ = true;

    HDC screen = GetDC(nullptr);
    HDC dc = CreateCompatibleDC(screen);
    ReleaseDC(nullptr, screen);
    if (!dc) return;

    static constexpr int kTierPx[kHudFontTiers] = {11, 14, 17, 20, 28};
    static constexpr int kCols = 16;
    static constexpr int kRows = 6;
    static constexpr int kPad = 2;

    HFONT fonts[kHudFontTiers]{};
    int cell_w[kHudFontTiers]{};
    int cell_h[kHudFontTiers]{};
    int slot_w[kHudFontTiers]{};
    int slot_h[kHudFontTiers]{};
    int tier_y0[kHudFontTiers]{};
    int atlas_w = 0;
    int atlas_h = 0;

    auto create_hud_font = [](int px_h) -> HFONT {
        const wchar_t* faces[3] = {L"Lucida Console", L"Consolas", L"Courier New"};
        for (const wchar_t* face : faces) {
            HFONT f = CreateFontW(-px_h, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                  OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                                  FIXED_PITCH | FF_MODERN, face);
            if (f) return f;
        }
        return nullptr;
    };

    HGDIOBJ orig_font = nullptr;
    for (int t = 0; t < kHudFontTiers; ++t) {
        fonts[t] = create_hud_font(kTierPx[t]);
        if (!fonts[t]) {
            for (int k = 0; k < t; ++k) if (fonts[k]) DeleteObject(fonts[k]);
            DeleteDC(dc);
            return;
        }
        HGDIOBJ prev = SelectObject(dc, fonts[t]);
        if (t == 0) orig_font = prev;
        TEXTMETRICW tm{};
        GetTextMetricsW(dc, &tm);
        int cw = std::max<int>(1, static_cast<int>(tm.tmAveCharWidth));
        int ch = std::max<int>(1, static_cast<int>(tm.tmHeight));
        for (int i = 0; i < 95; ++i) {
            wchar_t glyph_ch = static_cast<wchar_t>(0x20 + i);
            SIZE sz{};
            if (GetTextExtentPoint32W(dc, &glyph_ch, 1, &sz)) {
                cw = std::max(cw, static_cast<int>(sz.cx));
                ch = std::max(ch, static_cast<int>(sz.cy));
            }
        }
        cell_w[t] = cw;
        cell_h[t] = ch;
        slot_w[t] = cw + kPad * 2;
        slot_h[t] = ch + kPad * 2;
        atlas_w = std::max(atlas_w, kCols * slot_w[t]);
        tier_y0[t] = atlas_h;
        atlas_h += kRows * slot_h[t];
    }

    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = atlas_w;
    bi.bmiHeader.biHeight = -atlas_h;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* dib_bits = nullptr;
    HBITMAP dib = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &dib_bits, nullptr, 0);
    if (!dib || !dib_bits) {
        if (dib) DeleteObject(dib);
        if (orig_font) SelectObject(dc, orig_font);
        for (HFONT f : fonts) if (f) DeleteObject(f);
        DeleteDC(dc);
        return;
    }

    HGDIOBJ old_bmp = SelectObject(dc, dib);
    std::memset(dib_bits, 0, static_cast<size_t>(atlas_w) * atlas_h * 4);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    SetTextAlign(dc, TA_LEFT | TA_TOP);

    for (int t = 0; t < kHudFontTiers; ++t) {
        hud_font_tiers_[t].cell_w = static_cast<float>(cell_w[t]);
        hud_font_tiers_[t].cell_h = static_cast<float>(cell_h[t]);
        if (t <= 2) SelectObject(dc, fonts[t]);
        for (int i = 0; i < 95; ++i) {
            const int col = i % kCols;
            const int row = i / kCols;
            const int gx = col * slot_w[t] + kPad;
            const int gy = tier_y0[t] + row * slot_h[t] + kPad;
            if (t <= 2) {
                wchar_t glyph_ch = static_cast<wchar_t>(0x20 + i);
                TextOutW(dc, gx, gy, &glyph_ch, 1);
            }

            hud_font_tiers_[t].uv[i][0] = static_cast<float>(gx) / static_cast<float>(atlas_w);
            hud_font_tiers_[t].uv[i][1] = static_cast<float>(gy) / static_cast<float>(atlas_h);
            hud_font_tiers_[t].uv[i][2] = static_cast<float>(gx + cell_w[t]) / static_cast<float>(atlas_w);
            hud_font_tiers_[t].uv[i][3] = static_cast<float>(gy + cell_h[t]) / static_cast<float>(atlas_h);
        }
    }
    GdiFlush();

    std::vector<uint8_t> rgba(static_cast<size_t>(atlas_w) * atlas_h * 4, 0);
    const uint8_t* src = static_cast<const uint8_t*>(dib_bits);
    static constexpr float kTierGamma[3] = {1.5f, 1.5f, 1.0f};
    const int y_end_low = tier_y0[3];
    int cur_t = 0;
    for (int y = 0; y < y_end_low; ++y) {
        while (cur_t + 1 < 3 && y >= tier_y0[cur_t + 1]) ++cur_t;
        const float gam = kTierGamma[cur_t];
        for (int x = 0; x < atlas_w; ++x) {
            const int p = y * atlas_w + x;
            uint8_t a = std::max({src[p * 4 + 0], src[p * 4 + 1], src[p * 4 + 2]});
            if (gam != 1.0f && a > 0 && a < 255) {
                const float norm = static_cast<float>(a) / 255.0f;
                a = static_cast<uint8_t>(std::clamp(std::lround(std::pow(norm, gam) * 255.0f), 0L, 255L));
            }
            rgba[p * 4 + 0] = 255;
            rgba[p * 4 + 1] = 255;
            rgba[p * 4 + 2] = 255;
            rgba[p * 4 + 3] = a;
        }
    }

    // 4× 超采样 + 椭圆微腐蚀收细 + 4×4 降采样，使大字号保持与 13pt 一致的 1px 细笔画
    for (int t = 3; t < kHudFontTiers; ++t) {
        constexpr int kSS = 4;
        const int ss_w = cell_w[t] * kSS;
        const int ss_h = cell_h[t] * kSS;
        HFONT ss_font = create_hud_font(kTierPx[t] * kSS);
        if (!ss_font) continue;

        BITMAPINFO sbi{};
        sbi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        sbi.bmiHeader.biWidth = ss_w;
        sbi.bmiHeader.biHeight = -ss_h;
        sbi.bmiHeader.biPlanes = 1;
        sbi.bmiHeader.biBitCount = 32;
        sbi.bmiHeader.biCompression = BI_RGB;
        void* ss_bits = nullptr;
        HBITMAP ss_dib = CreateDIBSection(dc, &sbi, DIB_RGB_COLORS, &ss_bits, nullptr, 0);
        if (!ss_dib || !ss_bits) {
            if (ss_dib) DeleteObject(ss_dib);
            DeleteObject(ss_font);
            continue;
        }

        SelectObject(dc, ss_dib);
        SelectObject(dc, ss_font);

        const float rx = (t == 3) ? 1.6f : 2.8f;
        const float ry = (t == 3) ? 1.2f : 2.2f;
        const int irx = static_cast<int>(std::ceil(rx));
        const int iry = static_cast<int>(std::ceil(ry));
        struct EOff { int dx, dy; float w; };
        std::vector<EOff> kernel;
        for (int dy = -iry; dy <= iry; ++dy) {
            for (int dx = -irx; dx <= irx; ++dx) {
                const float d = std::hypot(static_cast<float>(dx) / rx, static_cast<float>(dy) / ry);
                if (d <= 1.0f) {
                    const float w = (d <= 0.7f) ? 1.0f : std::clamp(1.0f - (d - 0.7f) / 0.3f, 0.0f, 1.0f);
                    kernel.push_back({dx, dy, w});
                }
            }
        }

        std::vector<float> cov(static_cast<size_t>(ss_w) * ss_h);
        std::vector<float> eroded(static_cast<size_t>(ss_w) * ss_h);
        const uint8_t* ss_src = static_cast<const uint8_t*>(ss_bits);

        for (int i = 0; i < 95; ++i) {
            std::memset(ss_bits, 0, static_cast<size_t>(ss_w) * ss_h * 4);
            wchar_t glyph_ch = static_cast<wchar_t>(0x20 + i);
            TextOutW(dc, 0, 0, &glyph_ch, 1);
            GdiFlush();

            for (int p = 0; p < ss_w * ss_h; ++p) {
                const uint8_t v = std::max({ss_src[p * 4 + 0], ss_src[p * 4 + 1], ss_src[p * 4 + 2]});
                cov[p] = (v == 0) ? 0.0f : ((v == 255) ? 1.0f : std::pow(static_cast<float>(v) / 255.0f, 2.2f));
            }
            for (int sy = 0; sy < ss_h; ++sy) {
                for (int sx = 0; sx < ss_w; ++sx) {
                    float m = cov[sy * ss_w + sx];
                    if (m > 0.0f) {
                        for (const auto& k : kernel) {
                            const int nx = sx + k.dx;
                            const int ny = sy + k.dy;
                            const float nv = (nx >= 0 && nx < ss_w && ny >= 0 && ny < ss_h) ? cov[ny * ss_w + nx] : 0.0f;
                            const float ev = 1.0f - k.w * (1.0f - nv);
                            if (ev < m) m = ev;
                        }
                    }
                    eroded[sy * ss_w + sx] = m;
                }
            }

            const int col = i % kCols;
            const int row = i / kCols;
            const int gx = col * slot_w[t] + kPad;
            const int gy = tier_y0[t] + row * slot_h[t] + kPad;
            for (int dy = 0; dy < cell_h[t]; ++dy) {
                for (int dx = 0; dx < cell_w[t]; ++dx) {
                    float sum = 0.0f;
                    for (int sy = 0; sy < kSS; ++sy) {
                        for (int sx = 0; sx < kSS; ++sx) {
                            sum += eroded[(dy * kSS + sy) * ss_w + (dx * kSS + sx)];
                        }
                    }
                    const int ap = (gy + dy) * atlas_w + (gx + dx);
                    rgba[ap * 4 + 0] = 255;
                    rgba[ap * 4 + 1] = 255;
                    rgba[ap * 4 + 2] = 255;
                    rgba[ap * 4 + 3] = static_cast<uint8_t>(std::clamp(std::lround((sum / 16.0f) * 255.0f), 0L, 255L));
                }
            }
        }

        SelectObject(dc, dib);
        DeleteObject(ss_dib);
        DeleteObject(ss_font);
    }

    if (upload_rgba_texture(rgba.data(), static_cast<UINT>(atlas_w), static_cast<UINT>(atlas_h),
                            HUD_FONT_SRV_SLOT, frame_idx, hud_font_tex_)) {
        hud_font_cell_w_ = hud_font_tiers_[2].cell_w;
        hud_font_cell_h_ = hud_font_tiers_[2].cell_h;
        hud_font_ready_ = true;
    }

    SelectObject(dc, old_bmp);
    DeleteObject(dib);
    if (orig_font) SelectObject(dc, orig_font);
    for (HFONT f : fonts) if (f) DeleteObject(f);
    DeleteDC(dc);
}
