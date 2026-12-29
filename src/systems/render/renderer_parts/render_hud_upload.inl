// render_hud_upload.inl — HUD 文字贴图上传与排版句柄。
#include "localization.h"

// HUD 谱名清洗（UTF-8 保留）：剥掉 TextMeshPro 富文本标签（`<color=#RRGGBB>` / `</color>` /
// `<size=…>` 这类在谱面 settings.song 里是常态化写法），再去首尾空白。CJK 原样保留——
// 上屏走 ensure_text_texture 的 GDI 真字体（带 CJK 字体链接），不再折成 '?'。
static std::string hud_plain_title(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '<') {
            const size_t close = s.find('>', i + 1);
            if (close != std::string::npos && close - i <= 64) { i = close; continue; }
        }
        out.push_back(s[i]);
    }
    const size_t b = out.find_first_not_of(" \t\r\n");
    const size_t e = out.find_last_not_of(" \t\r\n");
    return (b == std::string::npos) ? std::string() : out.substr(b, e - b + 1);
}

// 谱名贴图路失败时的兜底：hud_font 图集只有 Lucida Console 的单字节 ASCII 字形（0x20..0x7E），
// 只放行可打印 ASCII，非 ASCII 每「一个字符」折成一个 '?'（UTF-8 续字节 0x80..0xBF 跳过）。
static std::string hud_ascii_title(const std::string& s, size_t max_chars) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size() && out.size() < max_chars; ++i) {
        const unsigned char ch = static_cast<unsigned char>(s[i]);
        if (ch == '<') {
            const size_t close = s.find('>', i + 1);
            if (close != std::string::npos && close - i <= 64) { i = close; continue; }
        }
        if (ch >= 0x20 && ch <= 0x7E) out.push_back(static_cast<char>(ch));
        else if (ch >= 0xC0) out.push_back('?');
    }
    return out;
}

void D3D12Renderer::build_hud_insts(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud) {
    auto& prof = c.prof;
    auto& t_hE = c.t_hE;
    auto& t_seg_hud = c.t_seg_hud;
    auto& tile_base = c.tile_base;
    auto& tile_direct = c.tile_direct;
    auto& tile_extra = c.tile_extra;
    auto& tile_phys_end = c.tile_phys_end;
    auto& tile_span = c.tile_span;

    // ---- 以下 lambda 与本文件 build_frame 中的定义逐字相同（跨函数调用，复制以保持零行为差异）----
    auto emit_fullscreen_flash = [&](const float fc[4]) {
        if (fc[3] <= 0.002f || instances_.size() + tile_span + 1 > inst_cap_) return;
        InstanceData fl{};
        fl.x = width_ * 0.5f;
        fl.y = height_ * 0.5f;
        fl.half_w = width_ * 0.5f + 2.0f;
        fl.half_h = height_ * 0.5f + 2.0f;
        fl.shape_type = 4.0f;
        fl.corner_r = 0.0f;
        fl.r = fc[0]; fl.g = fc[1]; fl.b = fc[2]; fl.a = fc[3];
        fl.br = fc[0]; fl.bg = fc[1]; fl.bb = fc[2]; fl.ba = fc[3];
        instances_.push_back(fl);
    };

    t_seg_hud = prof ? prof_now_ms() : 0.0;
    if (prof) g_prof.h_part += t_seg_hud - t_hE;
c.world_end = instances_.size();
    // 6.210 诊断：原版 86.558 三平面真值是 FG 白闪 (1,1,1,0.32)，但我方谱面解析在 86.2–86.7
    // 找不到任何 Foreground Flash 事件（见待做清单）。这里用 HYPERORBIT_FGFLASH=<a> 手工注入一层
    // 白色 FG 闪，用来验证「背景层累积 + 黑罩 + FG 白闪」这套模型能否落回原版的 99.3。
    if (const char* e = EngineConfig::get().raw("HYPERORBIT_FGFLASH")) {
        const float a = static_cast<float>(std::atof(e));
        if (a > 0.0f) {
            const float inj[4] = { 1.0f, 1.0f, 1.0f, std::min(1.0f, a) };
            emit_fullscreen_flash(inj);
        }
    }
    emit_fullscreen_flash(vfx_.fg_flash);
c.fg_flash_end = instances_.size();

    // Screen-space Showcase HUD & 12-Key KeyViewer
c.hud_inst_begin = instances_.size();

    if (hud.show_hud) {
        auto draw_rect = [&](float x, float y, float w, float h, float cr,
                             float r, float g, float b, float a,
                             float br, float bg, float bb, float ba) {
            if (instances_.size() + tile_span >= inst_cap_ || w <= 0.0f || h <= 0.0f) return;
            InstanceData rc{};
            rc.x = x + w * 0.5f;
            rc.y = y + h * 0.5f;
            rc.half_w = w * 0.5f;
            rc.half_h = h * 0.5f;
            rc.shape_type = 4.0f;
            rc.corner_r = cr;
            rc.r = r; rc.g = g; rc.b = b; rc.a = a;
            rc.br = br; rc.bg = bg; rc.bb = bb; rc.ba = ba;
            instances_.push_back(rc);
        };
        auto draw_rot_rect = [&](float cx_r, float cy_r, float w, float h, float rot_rad, float cr,
                                 float r, float g, float b, float a,
                                 float br, float bg, float bb, float ba) {
            if (instances_.size() + tile_span >= inst_cap_ || w <= 0.0f || h <= 0.0f) return;
            InstanceData rc{};
            rc.x = cx_r;
            rc.y = cy_r;
            rc.rot_rad = rot_rad;
            rc.half_w = w * 0.5f;
            rc.half_h = h * 0.5f;
            rc.shape_type = 4.0f;
            rc.corner_r = cr;
            rc.r = r; rc.g = g; rc.b = b; rc.a = a;
            rc.br = br; rc.bg = bg; rc.bb = bb; rc.ba = ba;
            instances_.push_back(rc);
        };

        auto draw_text = [&](float x, float y, const char* s, float cw, float ch, float sx,
                             float r, float g, float b, float a, bool centered = false) {
            if (!s || !*s) return;
            size_t len = std::strlen(s);
            int best_tier = 2;
            if (hud_font_ready_) {
                float min_diff = 1e9f;
                int close_tier = -1;
                for (int t = 0; t < kHudFontTiers; ++t) {
                    const float d = std::abs(ch - hud_font_tiers_[t].cell_h);
                    if (d <= 1.25f && d < min_diff) {
                        min_diff = d;
                        close_tier = t;
                    }
                }
                if (close_tier >= 0) {
                    best_tier = close_tier;
                } else {
                    int up_tier = kHudFontTiers - 1;
                    for (int t = 0; t < kHudFontTiers; ++t) {
                        if (hud_font_tiers_[t].cell_h >= ch) { up_tier = t; break; }
                    }
                    best_tier = up_tier;
                }
            }
            const HudFontTier& tier = hud_font_tiers_[best_tier];
            const bool native_tier = hud_font_ready_ && (std::abs(ch - tier.cell_h) <= 1.25f) && (std::abs(cw - tier.cell_w) <= 1.25f);
            const bool snap_px = native_tier || (cw < 12.0f);
            float qcw = native_tier ? tier.cell_w : (snap_px ? std::max(2.0f, std::floor(cw + 0.5f)) : cw);
            float qch = native_tier ? tier.cell_h : ch;
            float pitch = native_tier ? ((std::abs(sx - cw) < 0.25f) ? tier.cell_w : std::max(qcw, std::floor(sx + 0.5f)))
                                      : (snap_px ? std::max(qcw + 1.0f, std::floor(sx + 0.5f)) : sx);
            float total_w = (len > 0) ? ((len - 1) * pitch + qcw) : 0.0f;
            float start_x = centered ? std::floor(x - total_w * 0.5f + 0.5f)
                                     : (snap_px ? std::floor(x + 0.5f) : x);
            float snap_y = snap_px ? std::floor(y + 0.5f) : y;
            float cy = snap_y + qch * 0.5f;
            float sh_off = native_tier ? 1.0f : std::clamp(qcw * 0.2f, 0.5f, 1.6f);
            if (!native_tier && snap_px) sh_off = std::floor(sh_off + 0.5f);
            for (size_t ci = 0; ci < len && instances_.size() + tile_span + 2 < inst_cap_; ++ci) {
                if (s[ci] == ' ') continue;
                float gx = start_x + static_cast<float>(ci) * pitch + qcw * 0.5f;
                if (hud_font_ready_) {
                    const uint8_t idx = (s[ci] >= 0x20 && s[ci] <= 0x7E) ? static_cast<uint8_t>(s[ci] - 0x20) : 0;
                    const float* uv = tier.uv[idx];

                    InstanceData sh{};
                    sh.x = gx + sh_off;
                    sh.y = cy + sh_off;
                    sh.half_w = qcw * 0.5f;
                    sh.half_h = qch * 0.5f;
                    sh.shape_type = 7.0f;
                    sh.r = 0.0f; sh.g = 0.0f; sh.b = 0.0f; sh.a = 0.85f * a;
                    sh.br = uv[0]; sh.bg = uv[1]; sh.bb = uv[2]; sh.ba = uv[3];
                    instances_.push_back(sh);

                    InstanceData g_inst{};
                    g_inst.x = gx;
                    g_inst.y = cy;
                    g_inst.half_w = qcw * 0.5f;
                    g_inst.half_h = qch * 0.5f;
                    g_inst.shape_type = 7.0f;
                    g_inst.r = r; g_inst.g = g; g_inst.b = b; g_inst.a = a;
                    g_inst.br = uv[0]; g_inst.bg = uv[1]; g_inst.bb = uv[2]; g_inst.ba = uv[3];
                    instances_.push_back(g_inst);
                } else {
                    uint32_t b0 = 0, b1 = 0;
                    hud_font::pack_glyph(s[ci], b0, b1);

                    InstanceData sh{};
                    sh.x = gx + sh_off;
                    sh.y = cy + sh_off;
                    sh.half_w = qcw * 0.5f;
                    sh.half_h = ch * 0.5f;
                    sh.shape_type = 5.0f;
                    sh.r = 0.0f; sh.g = 0.0f; sh.b = 0.0f; sh.a = 0.85f * a;
                    std::memcpy(&sh.br, &b0, sizeof(uint32_t));
                    std::memcpy(&sh.bg, &b1, sizeof(uint32_t));
                    instances_.push_back(sh);

                    InstanceData g_inst{};
                    g_inst.x = gx;
                    g_inst.y = cy;
                    g_inst.half_w = qcw * 0.5f;
                    g_inst.half_h = ch * 0.5f;
                    g_inst.shape_type = 5.0f;
                    g_inst.r = r; g_inst.g = g; g_inst.b = b; g_inst.a = a;
                    std::memcpy(&g_inst.br, &b0, sizeof(uint32_t));
                    std::memcpy(&g_inst.bg, &b1, sizeof(uint32_t));
                    instances_.push_back(g_inst);
                }
            }
        };

        auto fmt_time = [](double sec, char* out, size_t n) {
            int s = std::max(0, static_cast<int>(sec));
            std::snprintf(out, n, "%d:%02d", s / 60, s % 60);
        };

        const float W = static_cast<float>(width_);
        const float H = static_cast<float>(height_);
        const float hud_h = hud_font_ready_ ? hud_font_cell_h_ : 14.0f;
        const float hud_w = hud_font_ready_ ? hud_font_cell_w_ : 10.0f;
        const float line_step = std::ceil(hud_h) + 3.0f;

        // 1) Top-Left Telemetry (no background)
        {
            // 0) 谱名（HUD 第一行）：settings.song（原版关卡名，原始 UTF-8）为空则退到 .adofai
            //    文件名（chart.file_stem）。整行交给 ensure_text_texture 用 GDI 真字体光栅化——
            //    CJK 歌名也能画，非 ASCII 不再折成 '?'；这一行在记录端单独一次 draw、换绑自己的
            //    SRV（见 render_present.inl 的 HUD 尾段）。贴图路失败才退回 hud_font 的 ASCII 行。
            c.hud_title_begin = 0;
            c.hud_title_count = 0;
            c.hud_title_srv_slot = 0;
            c.hud_win_begin = 0;
            c.hud_win_count = 0;
            c.hud_win_srv_slot = 0;
            const std::string raw_title =
                !chart.settings.song_title.empty() ? chart.settings.song_title : chart.file_stem;
            const std::string title_utf8 = hud_plain_title(raw_title);
            // 第一行（谱名）占的高度：遥测从 hud_row1_y 起排（贴图比字模行高时整块让位一下）
            float hud_row1_y = 14.0f + line_step;
            if (!title_utf8.empty()) {
                const float title_pad = 16.0f;                 // 贴图内自带 2px 边，视觉上跟遥测 x=18 对齐
                const float title_avail = std::max(60.0f, W - 2.0f * (title_pad + 2.0f));
                int title_px = std::max(9, static_cast<int>(std::lround(hud_h)));
                UINT tw = 0, th = 0;
                int title_slot = ensure_text_texture(title_utf8, title_px, c.frame_idx, &tw, &th);
                float title_scale = 1.0f;
                if (title_slot >= 0 && tw > 0 && static_cast<float>(tw) > title_avail) {
                    // 太长就把字号降一档重排（比直接缩一张大字贴图清晰），仍放不下再等比缩。
                    const int fit_px = std::max(8, static_cast<int>(std::lround(
                        static_cast<double>(title_px) * title_avail / static_cast<double>(tw))));
                    if (fit_px < title_px) {
                        title_px = fit_px;
                        title_slot = ensure_text_texture(title_utf8, title_px, c.frame_idx, &tw, &th);
                    }
                    if (title_slot >= 0 && tw > 0) {
                        title_scale = std::min(1.0f, title_avail / static_cast<float>(tw));
                    }
                }
                if (title_slot >= 0 && tw > 0 && th > 0 && instances_.size() + tile_span + 2 < inst_cap_) {
                    const float half_w = static_cast<float>(tw) * title_scale * 0.5f;
                    const float half_h = static_cast<float>(th) * title_scale * 0.5f;
                    const float title_cy = 14.0f + half_h;      // 贴图顶边贴住 14，行高按实际图高算
                    InstanceData sh{};
                    sh.x = title_pad + half_w + 1.0f;
                    sh.y = title_cy + 1.0f;
                    sh.half_w = half_w;
                    sh.half_h = half_h;
                    sh.shape_type = 7.0f;
                    sh.r = 0.0f; sh.g = 0.0f; sh.b = 0.0f; sh.a = 0.55f;
                    sh.br = 0.0f; sh.bg = 0.0f; sh.bb = 1.0f; sh.ba = 1.0f;
                    c.hud_title_begin = instances_.size();
                    instances_.push_back(sh);
                    InstanceData ti{};
                    ti.x = title_pad + half_w;
                    ti.y = title_cy;
                    ti.half_w = half_w;
                    ti.half_h = half_h;
                    ti.shape_type = 7.0f;
                    ti.r = 0.62f; ti.g = 0.95f; ti.b = 1.00f; ti.a = 1.0f;
                    ti.br = 0.0f; ti.bg = 0.0f; ti.bb = 1.0f; ti.ba = 1.0f;
                    instances_.push_back(ti);
                    c.hud_title_count = 2;
                    c.hud_title_srv_slot = static_cast<UINT>(title_slot);
                    hud_row1_y = 14.0f + std::max(line_step, half_h * 2.0f + 3.0f);
                } else {
                    const size_t max_chars = static_cast<size_t>(
                        std::max(6.0f, std::floor(std::max(60.0f, W - 36.0f) / std::max(2.0f, hud_w))));
                    std::string name = hud_ascii_title(chart.settings.song_title, max_chars);
                    bool has_alnum = false;
                    for (char ch2 : name) {
                        if ((ch2 >= '0' && ch2 <= '9') || (ch2 >= 'a' && ch2 <= 'z') || (ch2 >= 'A' && ch2 <= 'Z')) {
                            has_alnum = true;
                            break;
                        }
                    }
                    if (!has_alnum) name = hud_ascii_title(chart.file_stem, max_chars);
                    const size_t nb = name.find_first_not_of(' ');
                    const size_t ne = name.find_last_not_of(' ');
                    name = (nb == std::string::npos) ? std::string() : name.substr(nb, ne - nb + 1);
                    std::string title = "Chart | " + name;
                    if (title.size() > max_chars) {
                        title.resize(max_chars > 3 ? max_chars - 3 : max_chars);
                        title += "...";
                    }
                    draw_text(18.0f, 14.0f, title.c_str(), hud_w, hud_h, hud_w, 0.62f, 0.95f, 1.00f, 1.0f);
                }
            }

            char l1[64], l2[80], l3[64], l4[64], l5[96];
            char t_cur[16], t_tot[16];
            fmt_time(hud.time_sec, t_cur, sizeof(t_cur));
            fmt_time(hud.total_sec, t_tot, sizeof(t_tot));

            // 千分位：67,096,669 比 67096669 好读
            auto fmt_u64 = [](char* out, size_t n, unsigned long long v) {
                char tmp[32];
                const int len = std::snprintf(tmp, sizeof(tmp), "%llu", v);
                int j = 0;
                for (int i = 0; i < len && static_cast<size_t>(j + 1) < n; ++i) {
                    if (i > 0 && ((len - i) % 3) == 0 && static_cast<size_t>(j + 1) < n) out[j++] = ',';
                    out[j++] = tmp[i];
                }
                out[j] = '\0';
            };
            // 踩过的砖块数 / 谱面砖块总数（cur_tile 是 0 基下标，踩到第 0 块就算 1 块）
            const size_t stepped = (hud.total_tiles > 0 && hud.time_sec > 0.0)
                ? std::min<size_t>(hud.cur_tile + 1, hud.total_tiles) : 0;
            char s_step[40], s_tot[40];
            fmt_u64(s_step, sizeof(s_step), static_cast<unsigned long long>(stepped));
            fmt_u64(s_tot, sizeof(s_tot), static_cast<unsigned long long>(hud.total_tiles));

            std::snprintf(l1, sizeof(l1), "Progress | %.2f%%", hud.progress_pct);
            std::snprintf(l2, sizeof(l2), "Tiles | %s / %s", s_step, s_tot);
            // XAccuracy 权重直接取 systems/judge/judge.h（HitMarginHelper.PlayerHitMarginWeights）：
            // XPerfect/PerfectMinus/Plus = 1.0、Early/LatePerfect(GREAT) = 0.75、
            // VeryEarly/Late(GOOD) = 0.4、TooEarly/Late(MISS) = 0.2 —— 最后一档不是 0（6.659）。
            // 60fps 下全是"完美" ⇒ 100.00%，帧率掉下来才会跟着降。
            // 玩家模式（--play）改读 flow 统计：分母含死亡未打的砖（RegisterDeadTiles），
            // 和结算页同一个 percentXAcc（scrMarginTracker.cs:215-223），不再用旁观路径的 5 档近似。
            uint64_t jc[5] = {judge_count_[0], judge_count_[1], judge_count_[2], judge_count_[3], judge_count_[4]};
            uint64_t jc_total = 0;
            double jc_wsum = 0.0;
            for (int gi = 0; gi < 5; ++gi) {
                jc_total += jc[gi];
                jc_wsum += ho::judge::xacc_weight(gi) * static_cast<double>(jc[gi]);
            }
            double acc = (jc_total > 0) ? (100.0 * jc_wsum / static_cast<double>(jc_total)) : 100.0;
            if (hud.flow_play) {
                // 9 档 → 5 档聚合：XP=4、P=3+5、Gr=2+6、Gd=1+7、M=0+8
                jc[0] = hud.flow_margins[4];
                jc[1] = hud.flow_margins[3] + hud.flow_margins[5];
                jc[2] = hud.flow_margins[2] + hud.flow_margins[6];
                jc[3] = hud.flow_margins[1] + hud.flow_margins[7];
                jc[4] = hud.flow_margins[0] + hud.flow_margins[8];
                acc = 100.0 * hud.flow_xacc;
                if (acc > 100.0) acc = 100.0;
                if (acc < 0.0) acc = 0.0;
            }
            if (EngineConfig::get().raw("HYPERORBIT_JDGB")) {   // 调试：判定统计逐 30 帧打印一次
                static int dbg_n = 0;
                if ((++dbg_n % 30) == 0) {
                    std::fprintf(stderr, "[Judge] t=%.2f acc=%.2f XP=%llu P=%llu Gr=%llu Gd=%llu M=%llu | m9=%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu\n",
                                 hud.time_sec, acc,
                                 static_cast<unsigned long long>(jc[0]),
                                 static_cast<unsigned long long>(jc[1]),
                                 static_cast<unsigned long long>(jc[2]),
                                 static_cast<unsigned long long>(jc[3]),
                                 static_cast<unsigned long long>(jc[4]),
                                 static_cast<unsigned long long>(hud.flow_play ? hud.flow_margins[0] : margin_count_[0]),
                                 static_cast<unsigned long long>(hud.flow_play ? hud.flow_margins[1] : margin_count_[1]),
                                 static_cast<unsigned long long>(hud.flow_play ? hud.flow_margins[2] : margin_count_[2]),
                                 static_cast<unsigned long long>(hud.flow_play ? hud.flow_margins[3] : margin_count_[3]),
                                 static_cast<unsigned long long>(hud.flow_play ? hud.flow_margins[4] : margin_count_[4]),
                                 static_cast<unsigned long long>(hud.flow_play ? hud.flow_margins[5] : margin_count_[5]),
                                 static_cast<unsigned long long>(hud.flow_play ? hud.flow_margins[6] : margin_count_[6]),
                                 static_cast<unsigned long long>(hud.flow_play ? hud.flow_margins[7] : margin_count_[7]),
                                 static_cast<unsigned long long>(hud.flow_play ? hud.flow_margins[8] : margin_count_[8]));
                }
            }
            const uint64_t layout_tag = (static_cast<uint64_t>(width_) << 16) |
                                        (hud_font_ready_ ? 1ull : 0ull) |
                                        (static_cast<uint64_t>(std::lround(hud_row1_y)) << 2);
            const uint64_t xacc_h = (static_cast<uint64_t>(std::llround(acc * 100.0)) * 1315423911ull) ^
                                    (jc[0] * 2654435761ull) ^ (jc[1] * 2246822519ull) ^
                                    (jc[2] * 3266489917ull) ^ (jc[3] * 668265263ull) ^ (jc[4] * 374761393ull);

            auto append_cached_text = [&](std::vector<InstanceData>& dst, float x, float y, const char* s,
                                          float cw, float ch, float sx, float r, float g, float b, float a) {
                if (!s || !*s) return;
                const size_t len = std::strlen(s);
                const bool native_13pt = hud_font_ready_ && (std::abs(ch - hud_font_cell_h_) < 0.5f);
                const bool snap_px = native_13pt || (cw < 12.0f);
                const float qcw = native_13pt ? cw : (snap_px ? std::max(2.0f, std::floor(cw + 0.5f)) : cw);
                const float pitch = native_13pt ? sx : (snap_px ? std::max(qcw + 1.0f, std::floor(sx + 0.5f)) : sx);
                const float start_x = snap_px ? std::floor(x + 0.5f) : x;
                const float snap_y = snap_px ? std::floor(y + 0.5f) : y;
                const float cy = snap_y + ch * 0.5f;
                float sh_off = native_13pt ? 1.0f : std::clamp(qcw * 0.2f, 0.5f, 1.6f);
                if (!native_13pt && snap_px) sh_off = std::floor(sh_off + 0.5f);
                dst.reserve(dst.size() + len * 2);
                for (size_t ci = 0; ci < len; ++ci) {
                    if (s[ci] == ' ') continue;
                    const float gx = start_x + static_cast<float>(ci) * pitch + qcw * 0.5f;
                    if (hud_font_ready_) {
                        const uint8_t idx = (s[ci] >= 0x20 && s[ci] <= 0x7E) ? static_cast<uint8_t>(s[ci] - 0x20) : 0;
                        const float* uv = hud_font_tiers_[2].uv[idx];

                        InstanceData sh{};
                        sh.x = gx + sh_off;
                        sh.y = cy + sh_off;
                        sh.half_w = qcw * 0.5f;
                        sh.half_h = ch * 0.5f;
                        sh.shape_type = 7.0f;
                        sh.r = 0.0f; sh.g = 0.0f; sh.b = 0.0f; sh.a = 0.85f * a;
                        sh.br = uv[0]; sh.bg = uv[1]; sh.bb = uv[2]; sh.ba = uv[3];
                        dst.push_back(sh);

                        InstanceData g_inst{};
                        g_inst.x = gx;
                        g_inst.y = cy;
                        g_inst.half_w = qcw * 0.5f;
                        g_inst.half_h = ch * 0.5f;
                        g_inst.shape_type = 7.0f;
                        g_inst.r = r; g_inst.g = g; g_inst.b = b; g_inst.a = a;
                        g_inst.br = uv[0]; g_inst.bg = uv[1]; g_inst.bb = uv[2]; g_inst.ba = uv[3];
                        dst.push_back(g_inst);
                    } else {
                        uint32_t b0 = 0, b1 = 0;
                        hud_font::pack_glyph(s[ci], b0, b1);

                        InstanceData sh{};
                        sh.x = gx + sh_off;
                        sh.y = cy + sh_off;
                        sh.half_w = qcw * 0.5f;
                        sh.half_h = ch * 0.5f;
                        sh.shape_type = 5.0f;
                        sh.r = 0.0f; sh.g = 0.0f; sh.b = 0.0f; sh.a = 0.85f * a;
                        std::memcpy(&sh.br, &b0, sizeof(uint32_t));
                        std::memcpy(&sh.bg, &b1, sizeof(uint32_t));
                        dst.push_back(sh);

                        InstanceData g_inst{};
                        g_inst.x = gx;
                        g_inst.y = cy;
                        g_inst.half_w = qcw * 0.5f;
                        g_inst.half_h = ch * 0.5f;
                        g_inst.shape_type = 5.0f;
                        g_inst.r = r; g_inst.g = g; g_inst.b = b; g_inst.a = a;
                        std::memcpy(&g_inst.br, &b0, sizeof(uint32_t));
                        std::memcpy(&g_inst.bg, &b1, sizeof(uint32_t));
                        dst.push_back(g_inst);
                    }
                }
            };
            auto pack_cached_text = [&](std::vector<InstanceData>& dst, float x, float y, const char* s,
                                        float cw, float ch, float sx, float r, float g, float b, float a) {
                dst.clear();
                append_cached_text(dst, x, y, s, cw, ch, sx, r, g, b, a);
            };
            if (hud_xacc_insts_.empty() || hud_xacc_key_[0] != xacc_h || hud_xacc_key_[1] != layout_tag) {
                hud_xacc_key_[0] = xacc_h;
                hud_xacc_key_[1] = layout_tag;
                std::snprintf(l3, sizeof(l3), "XAccuracy | %.2f%%", acc);
                char l3b[112];
                std::snprintf(l3b, sizeof(l3b), "Judge | XP %llu / P %llu / Gr %llu / Gd %llu / M %llu",
                              static_cast<unsigned long long>(jc[0]),
                              static_cast<unsigned long long>(jc[1]),
                              static_cast<unsigned long long>(jc[2]),
                              static_cast<unsigned long long>(jc[3]),
                              static_cast<unsigned long long>(jc[4]));
                pack_cached_text(hud_xacc_insts_, 18.0f, hud_row1_y + 2.0f * line_step, l3, hud_w, hud_h, hud_w, 1.00f, 0.84f, 0.30f, 1.0f);
                append_cached_text(hud_xacc_insts_, 18.0f, hud_row1_y + 3.0f * line_step, l3b, hud_w, hud_h, hud_w, 0.80f, 0.86f, 0.95f, 0.90f);
            }
            const int cur_s = static_cast<int>(std::max(0.0, hud.time_sec));
            const int tot_s = static_cast<int>(std::max(0.0, hud.total_sec));
            const int lay_i = static_cast<int>(layout_tag & 0x7FFFFFFFull);
            if (hud_time_insts_.empty() || hud_time_key_[0] != cur_s || hud_time_key_[1] != tot_s || hud_time_key_[2] != lay_i) {
                hud_time_key_[0] = cur_s;
                hud_time_key_[1] = tot_s;
                hud_time_key_[2] = lay_i;
                std::snprintf(l4, sizeof(l4), "Time | %s~%s", t_cur, t_tot);
                pack_cached_text(hud_time_insts_, 18.0f, hud_row1_y + 4.0f * line_step, l4, hud_w, hud_h, hud_w, 0.94f, 0.96f, 1.00f, 1.0f);
            }

            const double fps_val = (std::isfinite(hud.fps) && hud.fps >= 0.0) ? hud.fps : 0.0;
            const double avg_val = (std::isfinite(hud.fps_avg) && hud.fps_avg >= 0.0) ? hud.fps_avg : 0.0;
            const double low_val = (std::isfinite(hud.fps_1p_low) && hud.fps_1p_low >= 0.0) ? hud.fps_1p_low : 0.0;
            const double ms_val = (std::isfinite(hud.frame_ms) && hud.frame_ms >= 0.0) ? hud.frame_ms : 0.0;
            const double cap_val = (std::isfinite(hud.fps_limit) && hud.fps_limit > 0.0) ? hud.fps_limit : 0.0;

            const int fps_key[6] = {
                static_cast<int>(std::lround(fps_val)),
                static_cast<int>(std::lround(avg_val)),
                static_cast<int>(std::lround(low_val)),
                static_cast<int>(std::lround(ms_val * 100.0)),
                static_cast<int>(std::lround(cap_val)),
                width_ * 2 + (hud_font_ready_ ? 1 : 0) + 4 * static_cast<int>(std::lround(hud_row1_y))
            };
            bool fps_dirty = false;
            for (int ki = 0; ki < 6; ++ki) {
                if (fps_key[ki] != hud_fps_key_[ki]) {
                    fps_dirty = true;
                    hud_fps_key_[ki] = fps_key[ki];
                }
            }
            if (fps_dirty) {
                if (fps_key[1] > 0 && fps_key[2] > 0) {
                    if (fps_key[4] > 0) {
                        std::snprintf(l5, sizeof(l5), "FPS | %d  Avg %d  1%%L %d (%.2f ms)  cap %d",
                                      fps_key[0], fps_key[1], fps_key[2], fps_key[3] * 0.01, fps_key[4]);
                    } else {
                        std::snprintf(l5, sizeof(l5), "FPS | %d  Avg %d  1%%L %d (%.2f ms)",
                                      fps_key[0], fps_key[1], fps_key[2], fps_key[3] * 0.01);
                    }
                } else {
                    if (fps_key[4] > 0) {
                        std::snprintf(l5, sizeof(l5), "FPS | %d (%.2f ms)  cap %d",
                                      fps_key[0], fps_key[3] * 0.01, fps_key[4]);
                    } else {
                        std::snprintf(l5, sizeof(l5), "FPS | %d (%.2f ms)",
                                      fps_key[0], fps_key[3] * 0.01);
                    }
                }
                pack_cached_text(hud_fps_insts_, 18.0f, hud_row1_y + 5.0f * line_step, l5, hud_w, hud_h, hud_w, 0.45f, 1.00f, 0.58f, 0.95f);
            }

            const double cpu_val = (std::isfinite(hud.cpu_pct) && hud.cpu_pct >= 0.0) ? std::clamp(hud.cpu_pct, 0.0, 100.0) : -1.0;
            const double gpu_val = (std::isfinite(hud.gpu_pct) && hud.gpu_pct >= 0.0) ? std::clamp(hud.gpu_pct, 0.0, 100.0) : -1.0;
            const double ram_mb_val = (std::isfinite(hud.ram_mb) && hud.ram_mb >= 0.0) ? hud.ram_mb : -1.0;
            const double ram_pct_val = (std::isfinite(hud.ram_pct) && hud.ram_pct >= 0.0) ? std::clamp(hud.ram_pct, 0.0, 100.0) : -1.0;

            const int sys_key[5] = {
                (cpu_val >= 0.0) ? static_cast<int>(std::lround(cpu_val)) : -1,
                (gpu_val >= 0.0) ? static_cast<int>(std::lround(gpu_val)) : -1,
                (ram_mb_val >= 0.0) ? static_cast<int>(std::lround(ram_mb_val)) : -1,
                (ram_pct_val >= 0.0) ? static_cast<int>(std::lround(ram_pct_val)) : -1,
                width_ * 2 + (hud_font_ready_ ? 1 : 0) + 4 * static_cast<int>(std::lround(hud_row1_y))
            };
            bool sys_dirty = false;
            for (int ki = 0; ki < 5; ++ki) {
                if (sys_key[ki] != hud_sys_key_[ki]) {
                    sys_dirty = true;
                    hud_sys_key_[ki] = sys_key[ki];
                }
            }
            if (sys_dirty) {
                char cpu_s[16], gpu_s[16], ram_s[32], l5_sys[96];
                if (sys_key[0] >= 0) std::snprintf(cpu_s, sizeof(cpu_s), "%d%%", sys_key[0]);
                else std::snprintf(cpu_s, sizeof(cpu_s), "N/A");
                if (sys_key[1] >= 0) std::snprintf(gpu_s, sizeof(gpu_s), "%d%%", sys_key[1]);
                else std::snprintf(gpu_s, sizeof(gpu_s), "N/A");
                if (sys_key[2] >= 0 && sys_key[3] >= 0) {
                    std::snprintf(ram_s, sizeof(ram_s), "%dMB (%d%%)", sys_key[2], sys_key[3]);
                } else if (sys_key[2] >= 0) {
                    std::snprintf(ram_s, sizeof(ram_s), "%dMB", sys_key[2]);
                } else if (sys_key[3] >= 0) {
                    std::snprintf(ram_s, sizeof(ram_s), "%d%%", sys_key[3]);
                } else {
                    std::snprintf(ram_s, sizeof(ram_s), "N/A");
                }
                std::snprintf(l5_sys, sizeof(l5_sys), "SYS | CPU %s  GPU %s  RAM %s", cpu_s, gpu_s, ram_s);
                pack_cached_text(hud_sys_insts_, 18.0f, hud_row1_y + 6.0f * line_step, l5_sys, hud_w, hud_h, hud_w, 0.52f, 0.92f, 0.88f, 0.92f);
            }

            const uint64_t static_flags = (hud.cam_fit ? 1ull : 0ull) |
                                          (hud.cam_free ? 2ull : 0ull) |
                                          (hud.cam_locked ? 4ull : 0ull) |
                                          (hud.vsync ? 8ull : 0ull) |
                                          (hud.hitsound ? 16ull : 0ull) |
                                          ((hud.fps_limit > 0.0) ? 32ull : 0ull) |
                                          (track_anim_on_ ? 64ull : 0ull);
            const uint64_t zoom_key = static_cast<uint64_t>(std::llround(user_zoom * 100000.0));
            if (hud_static_insts_.empty() || hud_static_key_[0] != static_flags ||
                hud_static_key_[1] != layout_tag || hud_static_key_[2] != zoom_key) {
                hud_static_key_[0] = static_flags;
                hud_static_key_[1] = layout_tag;
                hud_static_key_[2] = zoom_key;
                char l5b[96];
                std::snprintf(l5b, sizeof(l5b), "Cam:%s(F) VSync:%s(V) Hits:%s(H) HUD:F3",
                              hud.cam_fit ? "Fit(Z)" : (hud.cam_free ? "Free" : (hud.cam_locked ? "Lock" : "Smooth")),
                              hud.vsync ? "ON" : "OFF",
                              hud.hitsound ? "ON" : "OFF");
                char l5c[96];
                std::snprintf(l5c, sizeof(l5c), "Cap | %s%s",
                              hud.fps_limit > 0.0 ? "ON" : "OFF",
                              hud.fps_limit > 0.0 ? "  (F4 cycle)" : "  (F4 cycle, unlimited)");
                char l7[40];
                std::snprintf(l7, sizeof(l7), "Anim | %s  (F7)", track_anim_on_ ? "ON" : "OFF");
                char l_zoom[64];
                const char* fit_tag = hud.cam_fit ? "  FIT(Z)" : "";
                if (user_zoom >= 1.0) {
                    std::snprintf(l_zoom, sizeof(l_zoom), "Zoom | %.2fx%s", user_zoom, fit_tag);
                } else if (user_zoom >= 0.01) {
                    std::snprintf(l_zoom, sizeof(l_zoom), "Zoom | %.3fx%s", user_zoom, fit_tag);
                } else {
                    std::snprintf(l_zoom, sizeof(l_zoom), "Zoom | %.5fx%s", user_zoom, fit_tag);
                }
                pack_cached_text(hud_static_insts_, 18.0f, hud_row1_y + 7.0f * line_step, l5c, hud_w, hud_h, hud_w, 0.55f, 0.80f, 1.00f, 0.88f);
                append_cached_text(hud_static_insts_, 18.0f, hud_row1_y + 8.0f * line_step, l5b, hud_w, hud_h, hud_w, 0.65f, 0.70f, 0.78f, 0.85f);
                if (track_anim_on_) {
                    append_cached_text(hud_static_insts_, 18.0f, hud_row1_y + 10.0f * line_step, l7, hud_w, hud_h, hud_w, 0.65f, 0.70f, 0.78f, 0.85f);
                } else {
                    append_cached_text(hud_static_insts_, 18.0f, hud_row1_y + 10.0f * line_step, l7, hud_w, hud_h, hud_w, 1.00f, 0.78f, 0.30f, 0.95f);
                }
                append_cached_text(hud_static_insts_, 18.0f, hud_row1_y + 11.0f * line_step, l_zoom, hud_w, hud_h, hud_w, 0.65f, 0.78f, 0.95f, 0.85f);
            }
            char l6[64];
            // 这一行是渲染器自己的统计：本帧实际画了多少块砖（撞到硬上限时才显示分母）
            if (dbg_full_) {
                std::snprintf(l6, sizeof(l6), "Drawn | %zu/%zu FULL%s", dbg_tiles_,
                              static_cast<size_t>(inst_cap_ - 6144), dbg_ov_ ? " OV" : "");
            } else {
                std::snprintf(l6, sizeof(l6), "Drawn | %zu%s", dbg_tiles_, dbg_ov_ ? " OV" : "");
            }

            draw_text(18.0f, hud_row1_y + 0.0f * line_step, l1, hud_w, hud_h, hud_w, 0.96f, 0.97f, 1.00f, 1.0f);
            draw_text(18.0f, hud_row1_y + 1.0f * line_step, l2, hud_w, hud_h, hud_w, 0.72f, 0.92f, 1.00f, 1.0f);
            for (const auto& inst : hud_xacc_insts_) {
                if (instances_.size() + tile_span >= inst_cap_) break;
                instances_.push_back(inst);
            }
            for (const auto& inst : hud_time_insts_) {
                if (instances_.size() + tile_span >= inst_cap_) break;
                instances_.push_back(inst);
            }
            for (const auto& inst : hud_fps_insts_) {
                if (instances_.size() + tile_span >= inst_cap_) break;
                instances_.push_back(inst);
            }
            for (const auto& inst : hud_sys_insts_) {
                if (instances_.size() + tile_span >= inst_cap_) break;
                instances_.push_back(inst);
            }
            for (const auto& inst : hud_static_insts_) {
                if (instances_.size() + tile_span >= inst_cap_) break;
                instances_.push_back(inst);
            }
            draw_text(18.0f, hud_row1_y + 9.0f * line_step, l6, hud_w, hud_h, hud_w, 0.65f, 0.78f, 0.95f, 0.85f);
        }

        // 2) Top-Right Telemetry (right-aligned, no background)
        {
            char r1[64], r2[64], r3[64];
            double kps_val = hud.kv ? hud.kv->kps() : 0.0;
            std::snprintf(r1, sizeof(r1), "TBPM | %.0f", hud.tbpm);
            std::snprintf(r2, sizeof(r2), "CBPM | %.2f", hud.cbpm);
            std::snprintf(r3, sizeof(r3), "KPS | %.2f", kps_val);

            auto draw_right = [&](float y, const char* s) {
                size_t len = std::strlen(s);
                float tw = static_cast<float>(len) * hud_w;
                draw_text(W - 18.0f - tw, y, s, hud_w, hud_h, hud_w, 0.96f, 0.97f, 1.00f, 1.0f);
            };
            draw_right(14.0f + 0.0f * line_step, r1);
            draw_right(14.0f + 1.0f * line_step, r2);
            draw_right(14.0f + 2.0f * line_step, r3);
        }

        // 3) Top-Center Progress Bar + "Perfect" + Purple Combo Counter
        {
            float bar_w = std::min(460.0f, W * 0.36f);
            float bar_x = W * 0.5f - bar_w * 0.5f;
            draw_rect(bar_x, 14.0f, bar_w, 5.0f, 2.5f,
                      0.25f, 0.26f, 0.30f, 0.55f,
                      0.25f, 0.26f, 0.30f, 0.55f);
            float fill_w = std::max(6.0f, bar_w * static_cast<float>(std::clamp(hud.progress_pct / 100.0, 0.0, 1.0)));
            draw_rect(bar_x, 14.0f, fill_w, 5.0f, 2.5f,
                      0.96f, 0.97f, 1.00f, 0.95f,
                      0.96f, 0.97f, 1.00f, 0.95f);

            // 原版这里是"这一下的判定结果"。60fps 下永远是档 0 ⇒ 逐字节仍是 "Perfect"。
            // 非档 0 用原版自己的短码（language 表 HitMarginShort.*：LP/L/TL/M），
            // 不再写 PERFECT/GREAT/GOOD/MISS —— 那套英文词和弹字的中文「完美！」语义重叠，
            // 看起来像"两个不同的完美"。
            static const char* kTopGradeText[5] = {"Perfect", "LP", "L", "TL", "M"};
            static const float kTopGradeCol[5][3] = {{1.00f, 1.00f, 1.00f},
                                                     {0.85f, 1.00f, 0.88f},
                                                     {1.00f, 0.95f, 0.55f},
                                                     {1.00f, 0.78f, 0.45f},
                                                     {1.00f, 0.48f, 0.48f}};
            const uint8_t lgr = (last_grade_ <= 4) ? last_grade_ : 0;
            const float grade_cw = hud_font_ready_ ? hud_font_tiers_[3].cell_w : (hud_w * 1.15f);
            const float grade_ch = hud_font_ready_ ? hud_font_tiers_[3].cell_h : (hud_h * 1.15f);
            draw_text(W * 0.5f, 32.0f, kTopGradeText[lgr], grade_cw, grade_ch, grade_cw,
                      kTopGradeCol[lgr][0], kTopGradeCol[lgr][1], kTopGradeCol[lgr][2], 0.98f, true);

            uint64_t combo = hud.flow_play ? static_cast<uint64_t>(std::max(0, hud.flow_combo))
                                           : (hud.kv ? hud.kv->total_hits() : hud.cur_tile);
            char combo_str[32];
            std::snprintf(combo_str, sizeof(combo_str), "%llu", static_cast<unsigned long long>(combo));
            double since_hit = hud.flow_play
                                   ? std::max(0.0, hud.time_sec - hud.flow_last_hit_sec)
                                   : (hud.kv ? std::max(0.0, hud.time_sec - hud.kv->last_hit_sec()) : 1.0);
            float pop = (since_hit < 0.06) ? (1.0f + 0.14f * static_cast<float>(1.0 - since_hit / 0.06)) : 1.0f;
            const float combo_ch = (hud_font_ready_ ? hud_font_tiers_[4].cell_h : 28.0f) * pop;
            const float combo_cw = (hud_font_ready_ ? (hud_font_tiers_[4].cell_w * pop) : (combo_ch * (hud_w / std::max(1.0f, hud_h))));
            draw_text(W * 0.5f, 32.0f + grade_ch + 6.0f, combo_str, combo_cw, combo_ch, combo_cw,
                      0.78f, 0.62f, 1.00f, 1.0f, true);
        }

        // 4) Timing Scale & Precision Hit Error Dial (T20: semicircle gauge, moves below Combo when KeyViewer > 16 keys)
        {
            float cx = W * 0.5f;
            int kv_nkeys = hud.kv ? hud.kv->active_keys() : 8;
            float arc_cy = (kv_nkeys > 16) ? 168.0f : (H - 36.0f);
            float bar_y = arc_cy - 18.0f;
            const float arc_r = 46.0f;
            const float arc_thick = 7.0f;

            double m_total = 0.0, m_wsum = 0.0;
            {
                // 9 档权重同源：TooEarly/TooLate 是 0.2，不是 0（HitMarginHelper.cs:39-45，6.659）
                // 6.660：玩家模式下这张直方图来自 flow 的命中记录（hud.flow_margins）
                for (int i = 0; i < 9; ++i) {
                    const std::uint64_t mc = hud.flow_play ? hud.flow_margins[i] : margin_count_[i];
                    m_total += static_cast<double>(mc);
                    m_wsum += ho::judge::margin_weight(i) * static_cast<double>(mc);
                }
            }
            const double t_acc = (m_total > 0.0) ? (100.0 * m_wsum / m_total) : 100.0;
            char ts_lbl[64];
            if (hud.kv && !hud.kv->error_ticks().empty()) {
                std::snprintf(ts_lbl, sizeof(ts_lbl), "Timing Scale - %.0f%% (%+.1fms)",
                              t_acc, hud.kv->last_err_ms());
            } else {
                std::snprintf(ts_lbl, sizeof(ts_lbl), "Timing Scale - %.0f%%", t_acc);
            }
            draw_text(cx, arc_cy - arc_r - hud_h - 8.0f, ts_lbl, hud_w, hud_h, hud_w, 0.88f, 0.92f, 0.95f, 0.94f, true);

            // 7 段彩色半圆弧（从左 -PI 到右 0，每段 6 块旋转矩形无缝拼接）
            static const float seg_cols[7][3] = {
                {0.92f, 0.22f, 0.22f}, {0.95f, 0.55f, 0.18f}, {0.96f, 0.86f, 0.22f},
                {0.28f, 0.90f, 0.36f},
                {0.96f, 0.86f, 0.22f}, {0.95f, 0.55f, 0.18f}, {0.92f, 0.22f, 0.22f},
            };
            constexpr int kSub = 6;
            const float total_seg = static_cast<float>(7 * kSub);
            const float seg_arc_len = (static_cast<float>(PI) * arc_r) / total_seg + 1.2f;
            for (int s = 0; s < 7; ++s) {
                for (int j = 0; j < kSub; ++j) {
                    const float u = (static_cast<float>(s * kSub + j) + 0.5f) / total_seg;
                    const float ang = -static_cast<float>(PI) + u * static_cast<float>(PI); // -PI..0
                    const float px = cx + std::cos(ang) * arc_r;
                    const float py = arc_cy + std::sin(ang) * arc_r;
                    draw_rot_rect(px, py, seg_arc_len, arc_thick, ang + static_cast<float>(PI * 0.5), 0.0f,
                                  seg_cols[s][0], seg_cols[s][1], seg_cols[s][2], 0.92f,
                                  seg_cols[s][0], seg_cols[s][1], seg_cols[s][2], 0.92f);
                }
            }
            // 顶部中心 0ms 刻度
            draw_rect(cx - 1.0f, arc_cy - arc_r - 6.0f, 2.0f, 12.0f, 0.5f,
                      1.0f, 1.0f, 1.0f, 0.85f, 1.0f, 1.0f, 1.0f, 0.85f);

            // 历史误差刻度与主指针（-100ms..+100ms 映射 -PI/2..+PI/2）
            float latest_ang = -static_cast<float>(PI * 0.5);
            if (hud.kv) {
                const auto& ticks = hud.kv->error_ticks();
                for (size_t ti = 0; ti < ticks.size(); ++ti) {
                    const double age = std::max(0.0, hud.time_sec - ticks[ti].time_sec);
                    const float life = static_cast<float>(std::clamp(1.0 - age / 2.5, 0.0, 1.0));
                    if (life <= 0.04f) continue;
                    const float norm = static_cast<float>(std::clamp(ticks[ti].err_ms / 100.0, -1.0, 1.0));
                    const float tang = -static_cast<float>(PI * 0.5) + norm * static_cast<float>(PI * 0.46);
                    if (ti + 1 == ticks.size()) {
                        latest_ang = tang;
                    } else {
                        const float tx = cx + std::cos(tang) * arc_r;
                        const float ty = arc_cy + std::sin(tang) * arc_r;
                        draw_rot_rect(tx, ty, 2.0f, 11.0f, tang + static_cast<float>(PI * 0.5), 0.5f,
                                      1.0f, 1.0f, 1.0f, life * 0.7f,
                                      1.0f, 1.0f, 1.0f, life * 0.7f);
                    }
                }
            }
            const float needle_len = arc_r - 2.0f;
            draw_rot_rect(cx + std::cos(latest_ang) * (needle_len * 0.5f),
                          arc_cy + std::sin(latest_ang) * (needle_len * 0.5f),
                          needle_len, 2.4f, latest_ang, 1.0f,
                          1.0f, 1.0f, 1.0f, 0.96f, 1.0f, 1.0f, 1.0f, 0.96f);
            draw_rect(cx - 3.5f, arc_cy - 3.5f, 7.0f, 7.0f, 3.5f,
                      1.0f, 1.0f, 1.0f, 0.96f, 1.0f, 1.0f, 1.0f, 0.96f);

            // 9 个 margin 计数（原版 Timing Scale 下面那排数字）。
            // 之前中心用连击数、两侧直接写死 "0"，所以永远"全完美、周围 0"。
            // 现在 9 个都来自同一个 dt 直方图，按"离中心越远越差"排成一行（左早右晚）。
            // 排版按各自宽度依次摆放，数字变长（3→5 位）不会互相压住。
            {
                const float m_ch = hud_font_ready_ ? hud_font_tiers_[1].cell_h : std::min(14.0f, hud_h);
                const float m_cw = hud_font_ready_ ? hud_font_tiers_[1].cell_w : (m_ch * (hud_w / std::max(1.0f, hud_h)));
                const float pitch = m_cw, gap = 8.0f;
                char sbuf[9][24];
                float sw[9];
                float total_w = gap * 8.0f;
                for (int i = 0; i < 9; ++i) {
                    const std::uint64_t mc = hud.flow_play ? hud.flow_margins[i] : margin_count_[i];
                    std::snprintf(sbuf[i], sizeof(sbuf[i]), "%llu",
                                  static_cast<unsigned long long>(mc));
                    const float len = static_cast<float>(std::strlen(sbuf[i]));
                    sw[i] = (len > 0.0f) ? ((len - 1.0f) * pitch + m_cw) : 0.0f;
                    total_w += sw[i];
                }
                float x = cx - total_w * 0.5f;
                for (int i = 0; i < 9; ++i) {
                    const int d = (i > 4) ? (i - 4) : (4 - i);
                    static const float zone_col[5][3] = {
                        {0.28f, 0.96f, 0.45f},   // 0 完美：绿
                        {0.45f, 0.92f, 0.42f},
                        {0.96f, 0.86f, 0.22f},
                        {0.95f, 0.55f, 0.18f},
                        {0.92f, 0.22f, 0.22f}};
                    draw_text(x + sw[i] * 0.5f, bar_y + 18.0f, sbuf[i], m_cw, m_ch, pitch,
                              zone_col[d][0], zone_col[d][1], zone_col[d][2], 0.95f, true);
                    x += sw[i] + gap;
                }
            }
        }

        // 5) Bottom Dynamic KeyViewer (2..68 vanilla ADOFAI keys by max BPM, non-overlapping lanes)
        if (hud.kv) {
            const int nkeys = std::max(2, hud.kv->active_keys());
            const float gap = (nkeys > 24) ? 1.5f : 3.0f;
            const float max_row_w = std::max(180.0f, W - 28.0f);
            const float pref_kw = (nkeys <= 8) ? 40.0f : 34.0f;
            const float kw = std::min(pref_kw, (max_row_w - static_cast<float>(nkeys - 1) * gap) / static_cast<float>(nkeys));
            const float kh = (kw < 26.0f) ? 34.0f : 38.0f;
            const float step = kw + gap;
            const float keys_w = static_cast<float>(nkeys) * kw + static_cast<float>(nkeys - 1) * gap;
            const float total_kv_w = std::max(180.0f, keys_w);
            const float ox = (nkeys > 16) ? (W - keys_w) * 0.5f : 18.0f;
            const float row2_y = H - 14.0f - kh;
            const float row1_y = row2_y - 4.0f - kh;

            // Waterfall bars rising upward from row1_y using BPM-driven scroll_px
            constexpr float wf_height = 180.0f;
            const double cur_scroll = hud.kv->scroll_px();
            const float wf_bot = row1_y - 4.0f;
            const float wf_top_limit = wf_bot - wf_height;

            for (const auto& bar : hud.kv->waterfall_bars()) {
                if (bar.key_idx < 0 || bar.key_idx >= nkeys) continue;
                double end_px = bar.active ? cur_scroll : bar.end_px;
                float y_top = wf_bot - static_cast<float>(cur_scroll - bar.start_px);
                float y_bot = wf_bot - static_cast<float>(cur_scroll - end_px);
                y_top = std::max(y_top, wf_top_limit);
                y_bot = std::min(y_bot, wf_bot);
                float bh = y_bot - y_top;
                if (bh < 2.0f) continue;

                float dist_frac = std::clamp((wf_bot - y_bot) / wf_height, 0.0f, 1.0f);
                float alpha = std::clamp(1.0f - dist_frac * 0.78f, 0.14f, 0.92f);
                float pad_b = (kw < 24.0f) ? 1.0f : 2.0f;
                float bx = ox + static_cast<float>(bar.key_idx) * step + pad_b;
                draw_rect(bx, y_top, std::max(3.0f, kw - pad_b * 2.0f), bh, 2.0f,
                          0.66f, 0.30f, 0.98f, alpha,
                          0.82f, 0.55f, 1.00f, alpha * 0.8f);
            }

            auto fmt_compact_cnt = [](uint64_t cnt, bool compact, char* out, size_t n) {
                if (!compact || cnt < 1000ULL) {
                    std::snprintf(out, n, "%llu", static_cast<unsigned long long>(cnt));
                } else if (cnt < 1000000ULL) {
                    std::snprintf(out, n, "%lluk", static_cast<unsigned long long>(cnt / 1000ULL));
                } else {
                    std::snprintf(out, n, "%.1fM", cnt / 1000000.0);
                }
            };

            auto draw_key_cell = [&](float x, float y, float w, float h, const char* lbl, uint64_t cnt, bool pressed, bool accent = false) {
                float fr = pressed ? 0.68f : 0.06f;
                float fg = pressed ? 0.32f : 0.05f;
                float fb = pressed ? 0.98f : 0.12f;
                float fa = pressed ? 0.92f : 0.78f;
                float br = accent ? 0.85f : 0.65f;
                float bg = accent ? 0.60f : 0.35f;
                float bb = 1.00f;
                draw_rect(x, y, w, h, (w < 24.0f) ? 2.5f : 4.0f, fr, fg, fb, fa, br, bg, bb, 0.95f);

                const float aspect_w = hud_font_ready_ ? (hud_w / std::max(1.0f, hud_h)) : (5.0f / 7.0f);
                const float avail = std::max(8.0f, w - 6.0f);
                auto pick_kv_size = [&](float max_h, size_t str_len, float& out_cw, float& out_ch) {
                    if (hud_font_ready_) {
                        for (int t = 1; t >= 0; --t) {
                            const float tw_t = hud_font_tiers_[t].cell_w;
                            const float th_t = hud_font_tiers_[t].cell_h;
                            if (th_t <= max_h + 0.5f && static_cast<float>(str_len) * tw_t <= avail + 0.5f) {
                                out_cw = tw_t;
                                out_ch = th_t;
                                return;
                            }
                        }
                        out_ch = std::min(hud_font_tiers_[0].cell_h, max_h);
                        out_cw = out_ch * aspect_w;
                    } else {
                        out_ch = std::min(hud_h, max_h);
                        out_cw = out_ch * aspect_w;
                    }
                    if (str_len > 0) {
                        const float tw = static_cast<float>(str_len) * out_cw;
                        if (tw > avail && tw > 0.0f) {
                            const float k = avail / tw;
                            out_cw *= k;
                            out_ch *= k;
                        }
                    }
                };

                const size_t lbl_len = std::strlen(lbl);
                float lbl_cw = 0.0f, lbl_ch = 0.0f;
                pick_kv_size(h * 0.40f, lbl_len, lbl_cw, lbl_ch);
                draw_text(x + w * 0.5f, y + 4.0f, lbl, lbl_cw, lbl_ch, lbl_cw,
                          1.0f, 1.0f, 1.0f, 1.0f, true);

                char cbuf[24];
                auto text_w = [](const char* t, float c, float s) {
                    const size_t n = std::strlen(t);
                    return n ? (static_cast<float>(n - 1) * s + c) : 0.0f;
                };
                fmt_compact_cnt(cnt, w < 28.0f, cbuf, sizeof(cbuf));
                float cnt_cw = 0.0f, cnt_ch = 0.0f;
                pick_kv_size(h * 0.38f, std::strlen(cbuf), cnt_cw, cnt_ch);
                if (text_w(cbuf, cnt_cw, cnt_cw) > avail && cnt >= 1000ULL) {
                    fmt_compact_cnt(cnt, true, cbuf, sizeof(cbuf));
                    pick_kv_size(h * 0.38f, std::strlen(cbuf), cnt_cw, cnt_ch);
                }
                if (cnt_ch >= 7.0f && text_w(cbuf, cnt_cw, cnt_cw) <= avail) {
                    draw_text(x + w * 0.5f, y + h - cnt_ch - 3.0f, cbuf, cnt_cw, cnt_ch, cnt_cw,
                              pressed ? 1.0f : 0.82f, pressed ? 1.0f : 0.85f, 0.96f, 0.95f, true);
                }
            };

            // Row 1: all active keys in one row (each has its own exclusive waterfall lane)
            for (int k = 0; k < nkeys; ++k) {
                draw_key_cell(ox + k * step, row1_y, kw, kh,
                              hud.kv->key_label(k), hud.kv->key_count(k), hud.kv->key_pressed(k));
            }

            // Row 2: [KPS] + [Total] cleanly aligned beneath (capped width when wide)
            float row2_w = std::min(total_kv_w, 340.0f);
            float row2_x = (nkeys > 16) ? (W - row2_w) * 0.5f : ox;
            float half_w = (row2_w - 4.0f) * 0.5f;
            draw_key_cell(row2_x, row2_y, half_w, kh, "KPS", static_cast<uint64_t>(std::llround(hud.kv->kps())), false, true);
            draw_key_cell(row2_x + half_w + 4.0f, row2_y, half_w, kh, "Total", hud.kv->total_hits(), false, true);
            if (EngineConfig::get().raw("HYPERORBIT_KVDBG"))
                std::fprintf(stderr, "[KV] inst=%zu tile_span=%zu cap=%zu nkeys=%d total=%llu base=%zu extra=%zu phys_end=%zu direct=%d\n",
                             instances_.size(), tile_span, inst_cap_, nkeys,
                             static_cast<unsigned long long>(hud.kv->total_hits()),
                             tile_base, tile_extra, tile_phys_end, tile_direct ? 1 : 0);
        }

        if (hud.flow_play && hud.flow_show_auto_status && hud.flow_state == 4) {
            const float ach = hud_font_ready_ ? hud_font_tiers_[2].cell_h : 18.0f;
            const float acw = hud_font_ready_ ? hud_font_tiers_[2].cell_w : (ach * (hud_w / std::max(1.0f, hud_h)));
            draw_text(W * 0.5f, H * 0.08f, "AUTOPLAY", acw, ach, acw, 1.0f, 0.65f, 0.0f, 0.95f, true);
        }

        // 6.660 流程结算叠加层：只在 --play 且进入 Fail/Fail2/Won 时画。
        // 原版是 scnGame 的失败页/通关页（scrController.cs:598-654 FailAction 的 txtTryCalibrating、
        // :656-679 Fail2Action 的 txtPercent；:555-570 Won）。这里用同一批数字压成两页：
        //   Fail/Fail2：完成度 + 死亡数
        //   Won：准确率（percentAcc）/ XAcc（percentXAcc）/ 最大连击 / 9 档直方图
        // 自动播放路径 flow_play=false、flow_state=0 ⇒ 这段整块不执行，逐字节不变。
        if (hud.flow_play && (hud.flow_state == 5 || hud.flow_state == 6 || hud.flow_state == 7)) {
            const bool won = (hud.flow_state == 7);
            draw_rect(0.0f, 0.0f, W, H, 0.0f, 0.02f, 0.02f, 0.04f, 0.62f,
                      0.02f, 0.02f, 0.04f, 0.62f);
            const float t4_ch = hud_font_ready_ ? hud_font_tiers_[4].cell_h : 28.0f;
            const float t4_cw = hud_font_ready_ ? hud_font_tiers_[4].cell_w : (t4_ch * (hud_w / std::max(1.0f, hud_h)));
            const float t2_ch = hud_font_ready_ ? hud_font_tiers_[2].cell_h : 18.0f;
            const float t2_cw = hud_font_ready_ ? hud_font_tiers_[2].cell_w : (t2_ch * (hud_w / std::max(1.0f, hud_h)));
            float y = H * 0.28f;
            if (won) {
                // S4-8：原版 scrController.cs:1984-1986 —— 自定义文案为空时回退 RDString 的
                //   status.allPurePerfect / status.congratulations；非空时整串替换（支持 CJK，走 GDI 贴图）。
                const std::string& custom_txt = hud.flow_all_pure ? vfx_.custom_perfect_text : vfx_.custom_congrats_text;
                std::string title;
                if (!custom_txt.empty()) {
                    title = custom_txt;
                } else {
                    const char* key = hud.flow_all_pure ? "status.allPurePerfect" : "status.congratulations";
                    const std::string* loc = ho::rd_table().find(key);
                    title = (loc && !loc->empty()) ? *loc : (hud.flow_all_pure ? "Pure Perfect!" : "Congratulations!");
                }
                const int title_px = std::max(16, static_cast<int>(std::lround(t4_ch * 1.25f)));
                UINT ttw = 0, tth = 0;
                int tslot = title.empty() ? -1 : ensure_text_texture(title, title_px, c.frame_idx, &ttw, &tth);
                float tscale = 1.0f;
                const float t_avail = std::max(80.0f, W * 0.88f);
                if (tslot >= 0 && ttw > 0 && static_cast<float>(ttw) > t_avail) {
                    tscale = t_avail / static_cast<float>(ttw);
                }
                bool drew_win_tex = false;
                if (tslot >= 0 && ttw > 0 && tth > 0 && instances_.size() + tile_span + 2 < inst_cap_) {
                    const float hw = static_cast<float>(ttw) * tscale * 0.5f;
                    const float hh = static_cast<float>(tth) * tscale * 0.5f;
                    const float tcy = y + hh;
                    InstanceData wsh{};
                    wsh.x = W * 0.5f + 2.0f;
                    wsh.y = tcy + 2.0f;
                    wsh.half_w = hw;
                    wsh.half_h = hh;
                    wsh.shape_type = 7.0f;
                    wsh.r = 0.0f; wsh.g = 0.0f; wsh.b = 0.0f; wsh.a = 0.60f;
                    wsh.br = 0.0f; wsh.bg = 0.0f; wsh.bb = 1.0f; wsh.ba = 1.0f;
                    c.hud_win_begin = instances_.size();
                    instances_.push_back(wsh);
                    InstanceData wi{};
                    wi.x = W * 0.5f;
                    wi.y = tcy;
                    wi.half_w = hw;
                    wi.half_h = hh;
                    wi.shape_type = 7.0f;
                    wi.r = 0.62f; wi.g = 1.00f; wi.b = 0.72f; wi.a = 1.0f;
                    wi.br = 0.0f; wi.bg = 0.0f; wi.bb = 1.0f; wi.ba = 1.0f;
                    instances_.push_back(wi);
                    c.hud_win_count = 2;
                    c.hud_win_srv_slot = static_cast<UINT>(tslot);
                    y += hh * 2.0f + 22.0f;
                    drew_win_tex = true;
                }
                if (!drew_win_tex) {
                    draw_text(W * 0.5f, y, title.c_str(), t4_cw * 1.25f, t4_ch * 1.25f, t4_cw * 1.25f,
                              0.62f, 1.00f, 0.72f, 1.0f, true);
                    y += t4_ch * 1.25f + 22.0f;
                }
                char line[192];
                std::snprintf(line, sizeof(line), "Accuracy %.2f%%   XAcc %.2f%%",
                              100.0 * std::min(1.0, hud.flow_acc), 100.0 * std::min(1.0, hud.flow_xacc));
                draw_text(W * 0.5f, y, line, t2_cw, t2_ch, t2_cw, 0.96f, 0.97f, 1.00f, 0.98f, true);
                y += t2_ch + 10.0f;
                std::snprintf(line, sizeof(line), "Max Combo %d   Deaths %d",
                              hud.flow_max_combo, hud.flow_deaths);
                draw_text(W * 0.5f, y, line, t2_cw, t2_ch, t2_cw, 0.88f, 0.92f, 0.96f, 0.95f, true);
                y += t2_ch + 16.0f;
                static const char* kShort[9] = {"TE", "VE", "EP", "PM", "XP", "PP", "LP", "VL", "TL"};
                char mline[256];
                int off = 0;
                for (int i = 0; i < 9 && off < static_cast<int>(sizeof(mline)); ++i) {
                    off += std::snprintf(mline + off, sizeof(mline) - static_cast<size_t>(off), "%s%s %llu",
                                         (i == 0) ? "" : "  ", kShort[i],
                                         static_cast<unsigned long long>(hud.flow_margins[i]));
                }
                draw_text(W * 0.5f, y, mline, t2_cw * 0.9f, t2_ch * 0.9f, t2_cw * 0.9f,
                          0.82f, 0.86f, 0.92f, 0.92f, true);
                y += t2_ch + 26.0f;
                draw_text(W * 0.5f, y, "Press any key to retry", t2_cw, t2_ch, t2_cw,
                          0.72f, 0.76f, 0.82f, 0.85f, true);
            } else {
                draw_text(W * 0.5f, y, "FAILED", t4_cw * 1.35f, t4_ch * 1.35f, t4_cw * 1.35f,
                          1.00f, 0.42f, 0.40f, 1.0f, true);
                y += t4_ch * 1.35f + 24.0f;
                char line[160];
                std::snprintf(line, sizeof(line), "Progress %.1f%%   Deaths %d",
                              100.0 * hud.flow_pct, hud.flow_deaths);
                draw_text(W * 0.5f, y, line, t2_cw * 1.1f, t2_ch * 1.1f, t2_cw * 1.1f,
                          0.96f, 0.97f, 1.00f, 0.98f, true);
                y += t2_ch * 1.1f + 26.0f;
                draw_text(W * 0.5f, y, "Press any key to retry", t2_cw, t2_ch, t2_cw,
                          0.72f, 0.76f, 0.82f, 0.85f, true);
            }
        }
    }
}

// build_upload —— 旧 render.inl 4147-4277
void D3D12Renderer::build_upload(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud) {
    auto& aspect = c.aspect;
    auto& cam_x = c.cam_x;
    auto& cam_y = c.cam_y;
    auto& dfc = c.dfc;
    auto& fc = c.fc;
    auto& frame_idx = c.frame_idx;
    auto& hud_inst_begin = c.hud_inst_begin;
    auto& offset_bytes = c.offset_bytes;
    auto& popup_offset_bytes = c.popup_offset_bytes;
    auto& prof = c.prof;
    auto& rot_rad = c.rot_rad;
    auto& tex_mode = c.tex_mode;
    auto& tile_base = c.tile_base;
    auto& tile_direct = c.tile_direct;
    auto& tile_extra = c.tile_extra;
    auto& tile_parts_used = c.tile_parts_used;
    auto& tile_phys = c.tile_phys;
    auto& tile_phys_end = c.tile_phys_end;
    auto& tile_tex_h = c.tile_tex_h;
    auto& tilenone_h = c.tilenone_h;
    auto& gem_h = c.gem_h;
    auto& units_half_h = c.units_half_h;
    auto& units_half_w = c.units_half_w;

c.t_build = prof ? prof_now_ms() : 0.0;
    if (prof) {
        const long long hud_used = static_cast<long long>(instances_.size() - hud_inst_begin);
        g_prof.counters[4] += hud_used;
        if (hud_used > g_prof.counters[5]) g_prof.counters[5] = hud_used;
    }
    if (EngineConfig::get().raw("HYPERORBIT_DBG")) std::fprintf(stderr, "[Dbg] build done inst=%zu\n", instances_.size());
    const size_t slice_bytes = inst_cap_ * sizeof(InstanceData);
    const size_t popup_slice_bytes = popup_cap_ * sizeof(InstanceData);
c.offset_bytes = static_cast<size_t>(frame_idx) * slice_bytes;
c.popup_offset_bytes = static_cast<size_t>(frame_idx) * popup_slice_bytes;
    // 前缀 → 砖块各段 → 后缀，三段式直写上传缓冲（并行那帧砖块实例不在 instances_ 里，
    // 但写进 GPU 缓冲后的字节布局与"拼接好的一条数组"完全一致）
c.inst_total = instances_.size() + tile_extra;
    if (tile_extra > 0 && tile_parts_used > 0) {
        InstanceData* dst = reinterpret_cast<InstanceData*>(inst_mapped_ + offset_bytes);
        const size_t tail = instances_.size() - tile_base;
        if (tile_direct) {
            // 砖块实例在发射时就已经写进这一帧的映射内存了，这里只剩流里的前后两小段
            // （事件图标、拖尾、行星、前景，一般几千条），一两百微秒的事。
            if (tile_base > 0) {
                std::memcpy(dst, instances_.data(), tile_base * sizeof(InstanceData));
            }
            if (tail > 0) {
                std::memcpy(dst + tile_phys_end, instances_.data() + tile_base,
                            tail * sizeof(InstanceData));
            }
        } else {
            // 兜底路径（预留区放不下时退回按段缓存）：几段并行拷进 WC 内存
            const unsigned npart = tile_parts_used;
            run_parallel(npart, [&](unsigned t) {
                const auto& p = par_buf_[t];
                if (!p.empty()) {
                    std::memcpy(dst + tile_phys[t], p.data(), p.size() * sizeof(InstanceData));
                }
                if (t == 0) {
                    if (tile_base > 0) {
                        std::memcpy(dst, instances_.data(), tile_base * sizeof(InstanceData));
                    }
                    if (tail > 0) {
                        std::memcpy(dst + tile_phys_end, instances_.data() + tile_base,
                                    tail * sizeof(InstanceData));
                    }
                }
            });
        }
    } else if (!instances_.empty()) {
        const size_t bytes = instances_.size() * sizeof(InstanceData);
        if (bytes >= (4u << 20)) {
            // 图标/事件在场时走单线程发射，但 20 多 MB 的整块上传仍然可以切四条线程。
            const unsigned k = 4;
            const size_t per = (instances_.size() + k - 1) / k;
            InstanceData* d = reinterpret_cast<InstanceData*>(inst_mapped_ + offset_bytes);
            const InstanceData* s = instances_.data();
            run_parallel(k, [&](unsigned t) {
                const size_t lo = per * t;
                const size_t hi = std::min(instances_.size(), lo + per);
                if (lo < hi) std::memcpy(d + lo, s + lo, (hi - lo) * sizeof(InstanceData));
            });
        } else {
            std::memcpy(inst_mapped_ + offset_bytes, instances_.data(), bytes);
        }
    }
    if (!popup_instances_.empty()) {
        std::memcpy(popup_mapped_ + popup_offset_bytes, popup_instances_.data(),
                    popup_instances_.size() * sizeof(InstanceData));
    }
c.t_upload = prof ? prof_now_ms() : 0.0;


    // HYPERORBIT_ROTSIGN=-1：把相机滚转的屏幕方向反过来。只为取证探针而存在（默认不改行为）：
    //   6.77 的 84 段拟合给出「原版滚转 ≈ 我们的镜像」，要么是求值路径差，要么是屏幕方向定义反了，
    //   这条开关用来一次性判定到底是哪一种。
    static const double k_rot_sign = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_ROTSIGN");
        return (s && std::atof(s) < 0.0) ? -1.0 : 1.0;
    }();
c.rot_rad = k_rot_sign * (cam.rot_deg + (cam.cam_inverted ? 180.0 : 0.0)) * (PI / 180.0);
c.fc = FrameConstants{};
    fc.cam_x = static_cast<float>(cam_x);
    fc.cam_y = static_cast<float>(cam_y);
    fc.cos_r = static_cast<float>(std::cos(rot_rad));
    fc.sin_r = static_cast<float>(std::sin(rot_rad));
    fc.scale_x = static_cast<float>(1.0 / units_half_w);
    fc.scale_y = static_cast<float>(1.0 / units_half_h);
    fc.px_per_unit = static_cast<float>(height_ / (2.0 * units_half_h));
    fc.inv_w = 1.0f / static_cast<float>(std::max(1, width_));
    fc.inv_h = 1.0f / static_cast<float>(std::max(1, height_));
    c.base_dim_x = (chart.settings.base_floor_w > 1e-4f) ? chart.settings.base_floor_w : 0.75f;
    c.base_dim_y = (chart.settings.base_floor_h > 1e-4f) ? chart.settings.base_floor_h : 0.4125f;
    // SRC: scrFloor.cs:1652-1656 `material.SetColor("_ShadowColor", value4)`；
    // 6.722：谱面未显式设 trackShadowColor 时写 r=-1 哨兵，shader 按每块砖各自的 TrackStyle 取原版默认色。
    if (chart.settings.has_track_shadow_color) {
        float sc[4];
        unpack_rgba(vfx_.floor_shadow_color, sc);
        fc.shadow_rgba[0] = sc[0];
        fc.shadow_rgba[1] = sc[1];
        fc.shadow_rgba[2] = sc[2];
        fc.shadow_rgba[3] = sc[3];
    } else {
        fc.shadow_rgba[0] = -1.0f;
        fc.shadow_rgba[1] = 0.0f;
        fc.shadow_rgba[2] = 0.0f;
        fc.shadow_rgba[3] = 0.0f;
    }
    // pad 编码：0=都不启用，1=只有砖面贴图，2=砖面贴图 + perlin 大尺度明暗
    // 装饰层独立投影（台账 6.110）：原版装饰挂在 BGStaticCam/BGMovingCam/OverlayCam（ortho 5.000，
    // 1080p 下 108 px/unit），**不吃游玩 zoom**。旧实现让装饰与砖共用 units_half_w/h，
    // 装饰随主相机正交投影缩放（scrVisualDecoration.cs:336-339 & scrDecoration.cs:178）。
    // HYPERORBIT_DECOFIX=1 可切回旧的固定 zoom=100 投影做 A/B。
c.dfc = fc;
    if (EngineConfig::get().raw("HYPERORBIT_CAL")) {
        std::fprintf(stderr, "[CAL] px_per_unit=%.3f scale=(%.7f,%.7f) cam=(%.2f,%.2f) ortho_our=%.4f\n",
                     static_cast<double>(dfc.px_per_unit), static_cast<double>(dfc.scale_x),
                     static_cast<double>(dfc.scale_y), static_cast<double>(dfc.cam_x),
                     static_cast<double>(dfc.cam_y), static_cast<double>(1.0f / dfc.scale_y));
    }
    {
        static const bool deco_fixed = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_DECOFIX");
            return s && std::string(s) == "1";
        }();
        if (deco_fixed) {
            static const double bg_ppu = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_BGPPU");
                double v = (s && *s) ? std::atof(s) : 162.0;
                if (v < 1.0) v = 162.0;
                return v;
            }();
            const double px_per_unit_bg = bg_ppu * (static_cast<double>(height_) / 1080.0);
            const double kBgHalfH = (static_cast<double>(height_) * 0.5) / px_per_unit_bg;
            dfc.scale_y = static_cast<float>(1.0 / kBgHalfH);
            dfc.scale_x = static_cast<float>(1.0 / (kBgHalfH * aspect));
            dfc.px_per_unit = static_cast<float>(px_per_unit_bg);
        }
    }
    fc.pad = 0.0f;
    if (builtin_sprites_[BS_TILE_TEX].res && !EngineConfig::get().raw("HYPERORBIT_TILETEX_OFF")) {
        fc.pad = 1.0f;
        if (builtin_sprites_[BS_PERLIN].res && !EngineConfig::get().raw("HYPERORBIT_PERLIN_OFF")) fc.pad = 2.0f;
    }
c.tile_tex_h = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    tile_tex_h.ptr += static_cast<SIZE_T>(2u + static_cast<UINT>(BS_TILE_TEX)) * srv_inc_;
    // 非 Standard 风格的砖面贴图（tex_floorTileNone → square，2×2 纯白），走独立的 t5 槽
c.tilenone_h = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    tilenone_h.ptr += static_cast<SIZE_T>(2u + static_cast<UINT>(BS_TILE_CEMENT)) * srv_inc_;
    // 6.506 Gems 整砖 sprite 贴图（tex_gem → gem_floorMesh.png），独立 t6 槽
c.gem_h = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    gem_h.ptr += static_cast<SIZE_T>(2u + static_cast<UINT>(BS_GEM_TEX)) * srv_inc_;
c.hud_font_h = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    c.hud_font_h.ptr += static_cast<SIZE_T>(hud_font_ready_ ? HUD_FONT_SRV_SLOT : (2u + static_cast<UINT>(BS_TILE_CEMENT))) * srv_inc_;
    // ChangeTrack 的 trackTexture：本帧按需把用到的自定义砖面贴图传上显存（最多 32MB 级别）
    if (tex_mode) {
        int tex_budget = static_cast<int>(chart.track_textures.size());
        for (size_t i = 0; i < chart.track_textures.size(); ++i) {
            ensure_track_texture(chart, static_cast<int32_t>(i) + 1, frame_idx, tex_budget);
        }
    }

}
