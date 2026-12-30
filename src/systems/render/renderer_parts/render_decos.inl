// render_decos.inl — 装饰物（图片/裁剪/遮罩）的录制。
void D3D12Renderer::build_decos(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud) {
    auto& N = c.N;
    auto& blocks_ok = c.blocks_ok;
    auto& budget_blocked = c.budget_blocked;
    auto& cache_total = c.cache_total;
    auto& cache_used = c.cache_used;
    auto& cam_x = c.cam_x;
    auto& cam_y = c.cam_y;
    auto& cull_hx = c.cull_hx;
    auto& cull_hy = c.cull_hy;
    auto& cull_r = c.cull_r;
    auto& dbg_est = c.dbg_est;
    auto& end = c.end;
    auto& frame_idx = c.frame_idx;
    auto& inst_before = c.inst_before;
    auto& mid_defer = c.mid_defer;
    auto& n_tiles = c.n_tiles;
    auto& nblk = c.nblk;
    auto& overview_on = c.overview_on;
    auto& path_order_ok = c.path_order_ok;
    auto& prof = c.prof;
    auto& px_per_unit = c.px_per_unit;
    auto& start = c.start;
    auto& t_bar = c.t_bar;
    // 6.694：本帧时刻（与 build_tiles 的 anim_now_ns 同源）。暂留/传送门砖的 vfx 从 t=0 挪到本帧，
    //   缺了它换色与出现/消失动画永远停在开头那一帧。
    const int64_t anim_now_ns = static_cast<int64_t>(hud.time_sec * 1e9);
    auto& t_c1 = c.t_c1;
    auto& t_c2 = c.t_c2;
    auto& t_clears = c.t_clears;
    auto& t_fence = c.t_fence;
    auto& t_prevfx = c.t_prevfx;
    auto& t_reset = c.t_reset;
    auto& t_scan = c.t_scan;
    auto& t_seg_bodies = c.t_seg_bodies;
    auto& t_seg_tiles = c.t_seg_tiles;
    auto& t_sort = c.t_sort;
    auto& t_vfx = c.t_vfx;
    auto& tex_tiles_end = c.tex_tiles_end;
    auto& tile_base = c.tile_base;
    auto& tile_budget = c.tile_budget;
    auto& tile_extra = c.tile_extra;
    auto& tile_phys_end = c.tile_phys_end;
    auto& tile_span = c.tile_span;
    auto& tiles_off = c.tiles_off;
    auto& trail_begin = c.trail_begin;
    auto& units_half_h = c.units_half_h;
    auto& units_half_w = c.units_half_w;
    auto& g_lit_glow_draws = c.g_lit_glow_draws;


        // 砖块实例到此为止（后面接拖尾/行星等，仍用默认砖面贴图）
        tex_tiles_end = instances_.size();

        // 中旋砖最后追加：保证它在同位置的邻砖之上完整可见
        if (!mid_defer.empty()) {
            instances_.insert(instances_.end(), mid_defer.begin(), mid_defer.end());
        }

        // HORB0075：Hold 摆线丝带顶点生成（ADOFAI/HoldShader + scrHoldRenderer.cs）
        if (!tiles_off && builtin_sprites_[BS_HOLD_TEX].res && n_tiles >= 2 && !hold_tile_idx_.empty()) {
            const int64_t now_ns = static_cast<int64_t>(hud.time_sec * 1e9);
            const size_t h_lo = (n_tiles <= 2048) ? 0 : start;
            const size_t h_hi = (n_tiles <= 2048) ? (n_tiles - 1) : std::min(end, n_tiles - 1);
            auto wrap360_d = [](double d) {
                double r = std::fmod(d, 360.0);
                return (r < 0.0) ? (r + 360.0) : r;
            };
            auto live_tile_state = [&](size_t ti, double& ox, double& oy, float& osc, float& oop, float* orot = nullptr) {
                const Tile& tt = chart.tiles[ti];
                ox = tt.x; oy = tt.y; osc = tt.scale; oop = tt.opacity;
                uint32_t tc = tt.track_color;
                uint8_t ts = tt.track_style;
                float tg = 1.0f; bool vr = false;
                // 6.694：同上，缺 dbg_now_ns 时按 t=0 算颜色/动画 ⇒ 暂留砖（HallOfMirrors 镜像、
                //   Hold 抄写）拿到的是开头那一帧的换色结果。补上本帧时刻。
                apply_tile_vfx(vfx_, static_cast<int32_t>(ti), ox, oy, osc, oop, tc, ts, &tg, &vr, orot,
                               nullptr, anim_now_ns);
            };
            auto hit_it = std::lower_bound(hold_tile_idx_.begin(), hold_tile_idx_.end(), static_cast<uint32_t>(h_lo));
            for (; hit_it != hold_tile_idx_.end(); ++hit_it) {
                const size_t idx = static_cast<size_t>(*hit_it);
                if (idx >= h_hi) break;
                const Tile& st = chart.tiles[idx];
                const Tile& hd = chart.tiles[idx > 0 ? idx - 1 : 0];
                const Tile& tl = chart.tiles[idx + 1];

                double hx = 0, hy = 0, sx = 0, sy = 0, tx = 0, ty = 0;
                float hsc = 1.0f, ssc = 1.0f, tsc = 1.0f;
                float hop = 1.0f, sop = 1.0f, top = 1.0f;
                float srot = 0.0f;
                live_tile_state(idx > 0 ? idx - 1 : 0, hx, hy, hsc, hop);
                live_tile_state(idx, sx, sy, ssc, sop, &srot);
                live_tile_state(idx + 1, tx, ty, tsc, top);
                if ((hop <= 0.001f || hsc <= 0.001f) && (top <= 0.001f || tsc <= 0.001f)) continue;

                const double min_x = std::min({hx, sx, tx}) - 2.0;
                const double max_x = std::max({hx, sx, tx}) + 2.0;
                const double min_y = std::min({hy, sy, ty}) - 2.0;
                const double max_y = std::max({hy, sy, ty}) + 2.0;
                if (max_x < cam_x - cull_hx || min_x > cam_x + cull_hx ||
                    max_y < cam_y - cull_hy || min_y > cam_y + cull_hy) continue;

                const double rot_off_deg = st.stick_to_floor ? (static_cast<double>(st.rot_deg) + static_cast<double>(srot)) : 0.0;
                const double exit_deg = static_cast<double>(st.angle_deg);
                const double exit_rad = exit_deg * (PI / 180.0);
                const double entry_deg = ((idx > 0) ? wrap360_d(static_cast<double>(hd.angle_deg) + 180.0) : 180.0) + rot_off_deg;
                const double entry_rad = entry_deg * (PI / 180.0);
                const double exit_eff_deg = exit_deg + rot_off_deg;
                const double dir_chir = (st.chir >= 0) ? -1.0 : 1.0;
                double ang_moved = (dir_chir < 0.0) ? wrap360_d(entry_deg - exit_eff_deg) : wrap360_d(exit_eff_deg - entry_deg);
                if (ang_moved < 1e-3) ang_moved = 360.0;
                if (st.planets > 2) {
                    ang_moved -= 180.0 - 360.0 / static_cast<double>(st.planets);
                    if (ang_moved < 1e-3) ang_moved += 360.0;
                }
                const double total_deg = ang_moved + static_cast<double>(st.hold_length) * 360.0;
                const double angle_len = total_deg * (PI / 180.0);

                const int num_segs = std::clamp(static_cast<int>(std::floor(100.0 * total_deg / 360.0)), 4, 2400);
                const double r0 = static_cast<double>(st.radius_scale);
                const double r1 = static_cast<double>(tl.radius_scale);
                const double end_cx = tx - r1 * std::cos(exit_rad);
                const double end_cy = ty - r1 * std::sin(exit_rad);

                const uint32_t voff = static_cast<uint32_t>(hold_verts_.size());
                const float kHalfHoldWidth = 0.5f * (0.4f / 1.5f); // HoldShader _HoldWidth=0.4 (1.5 world/tile)
                for (int s = 0; s <= num_segs; ++s) {
                    const double frac = static_cast<double>(s) / static_cast<double>(num_segs);
                    const double ang = entry_rad + dir_chir * angle_len * frac;
                    const double ca = std::cos(ang), sa = std::sin(ang);
                    const double cx = sx + (end_cx - sx) * frac;
                    const double cy = sy + (end_cy - sy) * frac;
                    const double r_frac = r0 + (r1 - r0) * frac;
                    const float hw = kHalfHoldWidth * (hsc + (tsc - hsc) * static_cast<float>(frac));
                    const float al = hop + (top - hop) * static_cast<float>(frac);
                    const float v_uv = static_cast<float>(s) / 100.0f;
                    hold_verts_.push_back({static_cast<float>(cx + (r_frac - hw) * ca), static_cast<float>(cy + (r_frac - hw) * sa), 0.0f, v_uv, al});
                    hold_verts_.push_back({static_cast<float>(cx + (r_frac + hw) * ca), static_cast<float>(cy + (r_frac + hw) * sa), 1.0f, v_uv, al});
                }

                auto eval_hold_comp = [&](int64_t t_q) -> float {
                    if (t_q >= tl.t_ns) return 1.0f;
                    if (t_q <= st.t_ns || tl.t_ns <= st.t_ns) return 0.0f;
                    double u_lin = std::clamp(static_cast<double>(t_q - st.t_ns) / static_cast<double>(tl.t_ns - st.t_ns), 0.0, 1.0);
                    double u_e = u_lin;
                    if (st.planet_ease != static_cast<uint8_t>(EaseType::Linear) && st.planet_ease_parts > 0) {
                        const double parts = static_cast<double>(st.planet_ease_parts);
                        const double num3 = u_lin * parts;
                        const int loops = static_cast<int>(std::floor(std::fabs(num3)));
                        const double frac_e = num3 - static_cast<double>(loops);
                        const double part_seg = ((loops % 2 != 0) && st.planet_ease_behavior != 1)
                            ? (1.0 - eval_ease(static_cast<EaseType>(st.planet_ease), 1.0 - frac_e))
                            : eval_ease(static_cast<EaseType>(st.planet_ease), frac_e);
                        u_e = (static_cast<double>(loops) + part_seg) / parts;
                    }
                    return static_cast<float>(u_e);
                };
                float comp = eval_hold_comp(now_ns);
                if (hud.flow_play && hud.flow_fail_was_hold && hud.flow_fail_t_sec > 0.0) {
                    const int64_t fail_ns = static_cast<int64_t>(hud.flow_fail_t_sec * 1e9);
                    if (fail_ns > st.t_ns && fail_ns < tl.t_ns && now_ns >= fail_ns) {
                        const float comp_fail = eval_hold_comp(fail_ns);
                        const double uf_age = std::max(0.0, hud.time_sec - hud.flow_fail_t_sec);
                        const float uf_u = static_cast<float>(std::clamp(uf_age / 0.8, 0.0, 1.0));
                        const float uf_e = 1.0f - (1.0f - uf_u) * (1.0f - uf_u) * (1.0f - uf_u);
                        comp = comp_fail * (1.0f - uf_e);
                    }
                }
                const int horb = st.planet_next();
                const float fr = (horb == 0) ? 1.0f : ((horb == 2) ? 0.30f : 0.0f);
                const float fg = (horb == 2) ? 0.70f : 0.0f;
                const float fb = (horb == 1) ? 1.0f : 0.0f;
                hold_draws_.push_back({voff, static_cast<uint32_t>((num_segs + 1) * 2), comp, static_cast<float>(angle_len), fr, fg, fb, 1.0f});

                // landingAnimation（showHoldTiming）：尾砖收缩白环 + 命中后 0.4s 扩散淡出（scrHoldRenderer.cs:126-169, 350-380）
                if ((st.hold_flags & 1) != 0 && builtin_sprites_[BS_PLANET_RING].res && comp > 0.0f && comp < 1.0f) {
                    const float early_frac = static_cast<float>(std::min(1.0, (2.0 * PI) / std::max(angle_len, 1e-5)));
                    const float p = std::clamp(comp / early_frac - (1.0f / early_frac - 1.0f), 0.0f, 1.0f);
                    const float rad_tiles = (1.8f + (0.3f - 1.8f) * (p * p)) / 1.5f;
                    const float alp = 1.0f - (1.0f - p) * (1.0f - p);
                    const GpuTexture& rg = builtin_sprites_[BS_PLANET_RING];
                    world_sprites_.push_back({static_cast<int>(rg.srv_slot), static_cast<float>(tx), static_cast<float>(ty),
                                              rad_tiles, rad_tiles, 0.0f, 1.0f, 1.0f, 1.0f, alp, 0});
                } else if ((st.hold_flags & 1) != 0 && builtin_sprites_[BS_PLANET_RING].res && now_ns >= tl.t_ns) {
                    const double hit_age = static_cast<double>(now_ns - tl.t_ns) * 1e-9;
                    if (hit_age >= 0.0 && hit_age < 0.4) {
                        const float u = static_cast<float>(hit_age / 0.4);
                        const float e = 1.0f - (1.0f - u) * (1.0f - u) * (1.0f - u);
                        const float rad_tiles = (0.3f + (1.8f - 0.3f) * e) / 1.5f;
                        const float alp = 1.0f - u;
                        const GpuTexture& rg = builtin_sprites_[BS_PLANET_RING];
                        world_sprites_.push_back({static_cast<int>(rg.srv_slot), static_cast<float>(tx), static_cast<float>(ty),
                                                  rad_tiles, rad_tiles, 0.0f, 1.0f, 1.0f, 1.0f, alp, 0});
                    }
                }
            }
        }

        // 6.306：原版**终点门**（用户："我连终点砖影子都没看见呢"）。
        //   SRC: scrLevelMaker.cs:412 `scrFloor5.isportal = j == text.Length-1 && gameworld`
        //        scrLevelMaker.cs:552 另一分支同样 `isportal = true`
        //        scrFloor.cs:1523 SpawnPortalParticles() → Instantiate(gc.animatedPortalPrefab)
        //   一切数值都取**运行时 prefab 真值**（temp\beat10s_portal\portal.txt，由 Mod
        //   dumpportal=1 直接把末砖组件打出来，不靠截图量）：
        //     tileSize = 1.5000（世界单位/砖）
        //     portalGlow : sprite=tiles_portal_circle_new_outer 256² ppu=290
        //                  color=(0.584,0.211,0.877,1.0)  order=506  bounds=0.8828×0.8828
        //     portalParticles: order=507（已于下方 BS_PORTAL_PARTICLE 接入）
        //     cap        : sprite=tiles_portal_cap_slight_glow 256² ppu=290
        //                  color=(0.960,0.960,0.960,1.0) order=508  bounds=0.8828×0.8828
        //     topGlow    : order=515（= 砖 505 + 10）⇒ 门在砖之上、点亮光晕之下
        //   半边长按 bound 算 0.8828/1.5/2 = 0.29427 砖 —— 这对 portalGlow 成立（它的
        //   texRect = 255.92/256，画面正好铺满 quad）。但 cap 是**紧致裁切**的贴图：
        //   spriteRect 256²（bound 0.8828 世界）而 m_RD.textureRect = 176.85×175.85，
        //   ppu 290 ⇒ 实际画面只有 176.85/290/1.5 = 0.40655 砖（=65 px 一档，与原版
        //   13.90 帧实测 cap 盘直径 65 px 吻合）。我们 assets 里那张 PNG 是已裁好的
        //   177×176，若按 0.29427 铺 quad 会把画面撑大 256/176.85 = 1.45 倍，白盘
        //   盖满紫环 → 所以 cap 半边长取 176.85/290/1.5/2 = 0.20327。
        //   （数值全部由 UnityPy 读 sprite 的 m_Rect / textureRect / ppu 得出，非截图试参）
        //   绘制顺序（6.473 修正）：以前这里 push 进 world_sprites_，而 world_sprites_ 是
        //   "所有砖之后"才有一次批量下发 ⇒ 终点门永远压在所有砖之上（用户："终点砖上的传送门
        //   绘制顺序怎么在最上面了"）。原版真值是 sortingOrder：
        //     末砖 = 5*(100 + N - (N-1)) = 505，portalGlow 506、粒子 507、cap 508（scrFloor.cs:1529-1533），
        //     而倒数第二块砖是 510 ⇒ 门只压在自己这块砖上，**被所有更早的砖盖住**。
        //   所以改走绘制顺序管理器（draw_order.h）：带 order 进 layer_sprites_，绘制时按
        //   order 二分找插入点、与砖实例流交替下发。顺序发射路径才有 inst_order_；
        //   并行/缓存路径下退回 world_sprites_（旧行为，不会更差）。
        order_stream_ok_ = path_order_ok && !cache_used && tile_extra == 0 &&
                           inst_order_.size() == instances_.size();
        const bool inst_order_ok = order_stream_ok_;
        if (EngineConfig::get().raw("HYPERORBIT_ORDERDBG")) {
            std::fprintf(stderr,
                         "[Order] ok=%d path=%d cache=%d extra=%zu inst=%zu ord=%zu portal=%zu layer=%zu\n",
                         inst_order_ok ? 1 : 0, path_order_ok ? 1 : 0, cache_used ? 1 : 0,
                         tile_extra, instances_.size(), inst_order_.size(), chart.tiles.size(),
                         layer_sprites_.size());
        }
        const int portal_base_ord =
            chart.tiles.empty() ? 0 : draw_order::floor_order(static_cast<int>(chart.tiles.size()) - 1,
                                                              static_cast<int>(chart.tiles.size()));
        if (!EngineConfig::get().raw("HYPERORBIT_NOPORTAL") && !chart.tiles.empty() &&
            builtin_sprites_[BS_PORTAL_CAP].res) {
            const size_t p_idx = chart.tiles.size() - 1;
            const Tile& ptile = chart.tiles[p_idx];
            double pdx = ptile.x, pdy = ptile.y;
            float psc = ptile.scale, pop = ptile.opacity;
            float prot_vfx = 0.0f;
            uint32_t pcol = ptile.track_color;
            uint8_t psty = ptile.track_style;
            apply_tile_vfx(vfx_, static_cast<int32_t>(p_idx), pdx, pdy, psc, pop, pcol, psty,
                           nullptr, nullptr, &prot_vfx, nullptr, anim_now_ns);
            const float prot_rad = static_cast<float>(
                (static_cast<double>(ptile.rot_deg) + static_cast<double>(prot_vfx) +
                 static_cast<double>(c.portal_anim_drot)) * (PI / 180.0));
            if (pop > 0.001f && psc > 0.001f &&
                std::abs(pdx - cam_x) <= cull_hx + 2.0 &&
                std::abs(pdy - cam_y) <= cull_hy + 2.0) {
            const float ex = static_cast<float>(pdx);
            const float ey = static_cast<float>(pdy);
            if (builtin_sprites_[BS_PORTAL_GLOW].res) {
                const GpuTexture& rg = builtin_sprites_[BS_PORTAL_GLOW];
                const BuiltinSpriteDraw gd{static_cast<int>(rg.srv_slot), ex, ey, 0.29427f * psc, 0.29427f * psc,
                                           prot_rad, 0.584f, 0.211f, 0.877f, pop, 0};
                if (inst_order_ok) layer_sprites_.push_back({portal_base_ord + draw_order::kPortalGlow, gd});
                else world_sprites_.push_back(gd);
            }
            if (builtin_sprites_[BS_PORTAL_PARTICLE].res &&
                pop >= 0.999f && psc >= 0.999f) {
                const GpuTexture& pg = builtin_sprites_[BS_PORTAL_PARTICLE];
                constexpr int kPortalPtcCount = 500;
                constexpr float kLife = 2.0f;
                constexpr float kScaleToTile = 0.17f / 1.5f;
                constexpr float kVr = (-1.11f - 1.0f) * kScaleToTile;
                const double t_sim = std::max(0.0, hud.time_sec) + 1.0;
                auto h01 = [](uint32_t x) -> float {
                    x ^= x >> 16; x *= 0x7feb352du;
                    x ^= x >> 15; x *= 0x846ca68bu;
                    x ^= x >> 16;
                    return static_cast<float>(x & 0xFFFFFFu) / 16777216.0f;
                };
                for (int i = 0; i < kPortalPtcCount; ++i) {
                    const double phase = t_sim + static_cast<double>(i) * (static_cast<double>(kLife) / static_cast<double>(kPortalPtcCount));
                    const double cyc = std::floor(phase / static_cast<double>(kLife));
                    const float age = static_cast<float>(phase - cyc * static_cast<double>(kLife));
                    const uint32_t seed = static_cast<uint32_t>(i) * 747796405u +
                                          static_cast<uint32_t>(static_cast<int64_t>(cyc)) * 2891336453u;
                    const float r0 = (2.16f + 0.24f * h01(seed ^ 0x11u)) * kScaleToTile;
                    const float r = r0 + kVr * age;
                    if (r <= 0.01f) continue;
                    const float theta0 = 6.2831853f * h01(seed ^ 0x22u);
                    const float omega = -4.0f + 2.0f * h01(seed ^ 0x33u);
                    const float sz = (0.4f + 0.1f * h01(seed ^ 0x44u)) * kScaleToTile;
                    const float theta = theta0 + omega * age + prot_rad;
                    const float ct = std::cos(theta), st = std::sin(theta);
                    const float px = ex + r * ct;
                    const float py = ey + r * st;
                    const float vx = kVr * ct - r * omega * st;
                    const float vy = kVr * st + r * omega * ct;
                    const float rot = std::atan2(vy, vx);
                    const float u = age / kLife;
                    const float cm = 1.0f - 0.24f * u;
                    const float tri_a = (u < 0.512f) ? (u / 0.512f) : ((1.0f - u) / (1.0f - 0.512f));
                    const float pa = tri_a * 0.282f * 0.4667f;
                    const BuiltinSpriteDraw pd{static_cast<int>(pg.srv_slot), px, py,
                                               sz * 2.0f, sz * 0.5f, rot,
                                               0.584f * cm, 0.212f * cm, 0.878f * cm, pa, 0};
                    if (inst_order_ok) layer_sprites_.push_back({portal_base_ord + draw_order::kPortalParticles, pd});
                    else world_sprites_.push_back(pd);
                }
            }
            const GpuTexture& cg = builtin_sprites_[BS_PORTAL_CAP];
            const BuiltinSpriteDraw cd{static_cast<int>(cg.srv_slot), ex, ey, 0.20327f * psc, 0.20327f * psc,
                                       prot_rad, 0.960f, 0.960f, 0.960f, pop, 0};
            if (inst_order_ok) layer_sprites_.push_back({portal_base_ord + draw_order::kPortalCap, cd});
            else world_sprites_.push_back(cd);
            }
        }
        // 单线程原地发射（tile_extra == 0）时砖块实例就躺在 instances_ 里，
        // 槽位映射必须是恒等（tile_phys_end == tile_base）。以前这里没归位，
        // tile_phys_end 还留着初始 0，于是尾巴整体往前偏一格：
        //   draw_inst_slots(tile_phys_end + (e - tt), s1 - e) = (e - 1, s1 - e)
        // 中间项会被相邻区间重复画一次（看不出来），但**每帧最后一条实例永远画不出来**。
        // HUD 里最后压的那条实例正是 Total 数字的"本体"，于是最后一位只剩黑色阴影。
        if (tile_extra == 0 && tile_phys_end < tile_base) tile_phys_end = tile_base;
        tile_span = tile_phys_end - tile_base;

        const size_t tiles_out = cache_used
                                     ? cache_total
                                     : static_cast<size_t>(instances_.size() - inst_before) + tile_extra;
        dbg_tiles_ = tiles_out;
        // 6.719：统一由 tiles_out 汇总（涵盖常驻缓存与并行发射路径）
        last_emit_tiles_ = tiles_out;
        // 记下“真正需要多少实例”，下一帧用它判断预算够不够（真被挡下过就记成超预算）
        last_tile_need_ = dbg_tiles_ + (budget_blocked ? 8192 : 0);
        dbg_full_ = budget_blocked;
        dbg_ov_ = overview_on;        // On-tile event icons (prefer original ADOFAI sprites, fallback to SDF)
        if (EngineConfig::get().raw("HYPERORBIT_DBG2")) {
            std::fprintf(stderr,
                         "[Tiles] ppu=%.2f half_w=%.1f half_h=%.1f cull_r=%.1f budget=%zu est=%zu drawn=%lld scanned=%lld blocks_hit=%lld blocks_skip=%lld ov=%d ovwant=%d blk=%d (%zu/%zu %zu) cache=%d/%zu\n",
                         px_per_unit, units_half_w, units_half_h, cull_r, tile_budget, dbg_est,
                         static_cast<long long>(tiles_out),
                         g_prof.counters[0], g_prof.counters[2], g_prof.counters[3],
                         overview_on ? 1 : 0, overview_wanted_ ? 1 : 0,
                         blocks_ok ? 1 : 0, chart.tile_blocks.size(), chart.tile_blocks2.size(), nblk,
                         cache_used ? 1 : 0, cache_total);
        }
        if (prof) {
            g_prof.counters[1] += static_cast<long long>(tiles_out);
        }
        const double t_tileloop = prof ? prof_now_ms() : 0.0;
        // Orbit ring
        t_seg_tiles = prof ? prof_now_ms() : 0.0;
        if (prof && EngineConfig::get().raw("HYPERORBIT_DBG2")) {
            std::fprintf(stderr,
                         "[Tiles]  seg total=%.2f reset=%.2f pre=%.2f vfx=%.2f loop=%.2f icons=%.2f par=%d emit=%.2f merge=%.2f scan=%.2f sort=%.2f\n",
                         t_seg_tiles - t_fence, t_reset - t_fence, t_prevfx - t_clears,
                         t_vfx - t_prevfx, t_tileloop - t_vfx, t_seg_tiles - t_tileloop, dbg_par_,
                         dbg_par_emit_, dbg_par_merge_, t_scan, t_sort);
        }
        if (prof) {
            g_prof.last_t = hud.time_sec;
            g_prof.seg_reset += t_reset - t_fence;
            g_prof.seg_barrier += t_bar - t_reset;
            g_prof.seg_clears += t_c1 - t_bar;
            g_prof.seg_c2 += t_c2 - t_c1;
            g_prof.seg_c3 += t_clears - t_c2;
            g_prof.seg_pre += t_prevfx - t_clears;
            g_prof.seg_vfx += t_vfx - t_prevfx;
            g_prof.seg_scan += t_scan;
            g_prof.seg_sort += t_sort;
            g_prof.seg_pemit += dbg_par_emit_;
            {
                const double dv = t_vfx - t_prevfx;
                if (dv > g_prof.vfx_max) g_prof.vfx_max = dv;
                if (dv > 0.15) g_prof.vfx_slow++;
            }
            g_prof.seg_tileloop += t_tileloop - t_vfx;
            g_prof.seg_icons += t_seg_tiles - t_tileloop;
        }
        const bool planet_old = EngineConfig::get().raw("HYPERORBIT_PLANETOLD") != nullptr;
        // HYPERORBIT_NOPLANET=1：整颗行星与拖尾都不画（对拍时排除行星，只看砖/装饰层）
        const bool no_planet = EngineConfig::get().raw("HYPERORBIT_NOPLANET") != nullptr;
        [[maybe_unused]] const float orb_r = vfx_.orbit_radius;

        // 原版 scrRing（temp\evidence\adofai_src\scrRing.cs）：每颗行星自己带一圈 LineRenderer 细虚线环
        // （white-ring.png，24 段、gap 0.4），颜色 = 该行星颜色，alpha = 1 × 0.4。
        // 它不是画在双星枢轴上的实心圆 —— 旧的枢轴环整段删掉，改到 add_planet 里逐行星画。

        // 原版行星 = tex_planetRed/Blue 本体贴图 + glow.png 光晕 + 上面那圈同色虚线环
        // 尺寸按 deg0_rc 逐像素实测（1080p、1 砖 = 162 px）：本体直径 0.506 砖（82 px）、虚线环半径 0.772 砖（125 px）
        auto add_planet = [&](double px, double py, float pscale, float r, float g, float b, int tex_bs,
                              int ring_idx = -1) {
            if (no_planet) return;
            const float body_r = 0.3867f * pscale;
            if (planet_old) {
                if (builtin_sprites_[BS_PLANET].res) {
                    const GpuTexture& pg = builtin_sprites_[BS_PLANET];
                    float fpx = static_cast<float>(px);
                    float fpy = static_cast<float>(py);
                    if (vfx_.bloom_intensity > 0.05f) {
                        float ba = std::clamp(vfx_.bloom_intensity * 0.22f, 0.0f, 0.55f);
                        overlay_sprites_.push_back({
                            static_cast<int>(pg.srv_slot), fpx, fpy, 0.78f * pscale, 0.78f * pscale, 0.0f,
                            std::min(1.0f, r * 0.6f + vfx_.bloom_color[0] * 0.4f),
                            std::min(1.0f, g * 0.6f + vfx_.bloom_color[1] * 0.4f),
                            std::min(1.0f, b * 0.6f + vfx_.bloom_color[2] * 0.4f), ba, 1
                        });
                    }
                    overlay_sprites_.push_back({static_cast<int>(pg.srv_slot), fpx, fpy, 0.44f * pscale, 0.44f * pscale, 0.0f, r, g, b, 1.0f, 1});
                    overlay_sprites_.push_back({static_cast<int>(pg.srv_slot), fpx, fpy, 0.24f * pscale, 0.24f * pscale, 0.0f,
                                              std::min(1.0f, r * 0.45f + 0.55f),
                                              std::min(1.0f, g * 0.45f + 0.55f),
                                              std::min(1.0f, b * 0.45f + 0.55f), 0.65f, 1});
                    return;
                }
            } else if (builtin_sprites_[BS_PLANET_BODY].res && tex_bs < 0) {
                const GpuTexture& bg = builtin_sprites_[BS_PLANET_BODY];
                // 原版预制体：SpriteRenderer size = 0.7733 砖（直径），world sprite 路径要再乘 0.5
                float hs = 0.5f * body_r;
                overlay_sprites_.push_back({
                    static_cast<int>(bg.srv_slot),
                    static_cast<float>(px), static_cast<float>(py),
                    hs, hs, 0.0f, r, g, b, 1.0f, 0
                });
                return;
            }
            // 虚线轨道环（scrRing）：6.292 按源码重写。
            //   SRC: scrRing.cs UpdateScale —— `localScale = scalePercent * targetScale / planet.scale`，
            //        targetScale = scrController.tileSize（Switch(chosen) 里乘 currfloor.radiusScale），
            //        即**环的半径就是一块砖的尺寸 = 场上两颗球的间距**（不是固定 0.679 砖）。
            //   SRC: scrRing.cs Switch —— chosen ? 1 : 0，DOTween 线性 0.1 s；未 chosen 会缩到 0（消失）。
            //   ⇒ 站在砖上的那颗行星展开虚线圈，另一颗用 0.1 s 缩掉。
            if (builtin_sprites_[BS_PLANET_RING].res && ring_idx >= 0) {
                const float pct = (ring_idx < 3) ? ring_scale_[ring_idx] : 0.0f;
                if (pct > 0.01f) {
                    const GpuTexture& rg = builtin_sprites_[BS_PLANET_RING];
                    // 贴图里头 dash 环半径 217 / 半幅 223，故 ×(223/217) 后屏幕半径 = orbit_radius（实测原版 162 px、砖距 163 px）。
                    const float rh = ring_radius_[ring_idx] * pct * (223.0f / 217.0f);
                    // alpha 口径（6.639）：PlanetRenderer.cs:295 `ringComp.color = color.WithAlpha(color.a * 0.4f)`
                    //   ⇒ 环 alpha = 0.4（原来写的 0.34 是拍的）。
                    // 6.731：prefab_planet_parts.json 实测 m_NumAlphaKeys = 2（key0 a=1, key1 a=1, key2 未启用），
                    //   整圈恒定 0.40 alpha，与原版一致。
                    world_sprites_.push_back({
                        static_cast<int>(rg.srv_slot),
                        static_cast<float>(px), static_cast<float>(py),
                        rh, rh, static_cast<float>(-ring_rot_deg_ * (PI / 180.0)), r, g, b, 0.40f, 0
                    });
                }
            }
            // glow.png 光晕（原版 PlanetRenderer.glow，按行星色着色）。
            // 必须走 world_sprites_：overlay 批次会按贴图槽排序，光晕一旦排到本体之上就会把球洗白。
            if (builtin_sprites_[BS_PLANET_GLOW].res) {
                const GpuTexture& gg = builtin_sprites_[BS_PLANET_GLOW];
                const float gh = 0.6600f * pscale;   // 2.2 * 0.5 * 0.9 / 1.5 = 0.6600（与 Planet 预制体 / AddObject-Planet 同口径）
                // alpha 口径（6.639）：预制体 Pivot/Glow 的 SpriteRenderer.m_Color = (1,1,1,0.4)，
                //   SetCoreColor 里 `glow.color = color.WithAlpha(glow.color.a * color.a)` ⇒ 0.4 × 1 = 0.4
                //   （原来写的 0.45 是拍的）。
                world_sprites_.push_back({
                    static_cast<int>(gg.srv_slot),
                    static_cast<float>(px), static_cast<float>(py),
                    gh, gh, 0.0f, r, g, b, 0.40f, 1
                });
            }
            // 本体：原版 11 帧横排图集（PlanetSprite.cs:84 `_Frame = unscaledTime * 12 % 11`）
            if (tex_bs >= 0 && builtin_sprites_[tex_bs].res) {
                const GpuTexture& pg = builtin_sprites_[tex_bs];
                const float hs = 0.2320f * pscale;
                // 乘色口径（6.638）：原版默认红/蓝走 `sprite.color = Color.white`
                // （PlanetRenderer.cs:252-278 `EnableDefaultFireAndIceColor`），颜色已经烘在
                // tex_planetRed/Blue 图集里 —— 再乘基色会把高光 (255,80,42) 压成 (255,0,0)。
                // 只有白图集（Custom 色 / 绿球）才按 r,g,b 着色。
                const bool body_precolored = (tex_bs == BS_OBJ_PLANET_R || tex_bs == BS_OBJ_PLANET_B ||
                                              tex_bs == BS_OBJ_PLANET_G || tex_bs == BS_PLANET_RED ||
                                              tex_bs == BS_PLANET_BLUE);
                // BS_PLANET_RED/BLUE 是"第 0 帧 ×0.70"的拟合变体，乘 1/0.70 还原
                const float p_unshade = (tex_bs == BS_PLANET_RED || tex_bs == BS_PLANET_BLUE)
                                            ? (1.0f / 0.70f) : 1.0f;
                const float pr = body_precolored ? p_unshade : r;
                const float pgc = body_precolored ? p_unshade : g;
                const float pb = body_precolored ? p_unshade : b;
                float tile_u = 1.0f, uv_ox = 0.0f;
                if (pg.orig_w >= 512) {
                    const int pframe = static_cast<int>(std::floor(std::fmod(std::max(0.0, hud.eff_wall_sec()) * 12.0, 11.0)));
                    tile_u = 93.0f / static_cast<float>(pg.orig_w);
                    uv_ox = static_cast<float>(pframe) * tile_u;
                }
                overlay_sprites_.push_back({
                    static_cast<int>(pg.srv_slot),
                    static_cast<float>(px), static_cast<float>(py),
                    hs, hs, 0.0f, pr, pgc, pb, 1.0f, 0, tile_u, uv_ox
                });
                return;
            }
            InstanceData p{};
            p.x = static_cast<float>(px);
            p.y = static_cast<float>(py);
            p.half_w = body_r;
            p.half_h = body_r;
            p.shape_type = 1.0f;
            p.corner_r = body_r;
            p.r = r; p.g = g; p.b = b; p.a = 1.0f;
            instances_.push_back(p);
        };

        // ---- 6.639 行星粒子：原版 Pivot 预制体的 Core / Sparks ----
        // 真值（game 的 resources.assets：GameObject「Pivot」→ Core / Sparks 的 ParticleSystem 序列化字段）：
        //   Core  : rateOverTime 500/s、startLifetime 0.94、startSize 0.14(world)、Sphere radius 0.27
        //           radiusThickness 1（球体内均匀发射）、startSpeed 0、SizeModule 1→0 @生命比 0.5039、
        //           maxNumParticles 10000；只有**被选球** emit（scrPlanet.cs:263 `emission.enabled = isChosen`）。
        //   Sparks: rateOverTime 10/s、startLifetime 0.53、startSize 0.10、startSpeed 1.84、
        //           Sphere radius 0.25 radiusThickness 0（表面发射）、同一条 SizeModule 曲线、
        //           colorOverLifetime (1,0.82,0.68,a=1) → (0.61,0,0,a=0)；两颗球都 emit。
        // 颜色：PlanetRenderer.SetCoreColor → SetParticleSystemColor 把 core 的 startColor 设成行星色，
        //   colorOverLifetime 换成两条渐变（a 0.4→0 的 baseColor、a 0.6→0 的 baseColor 压黑 0.4 倍），
        //   每条粒子随机取一条 ⇒ 最终 rgb = 行星色 × 渐变 rgb（颜色乘了两次）。
        // 尺寸换算：预制体本体半径 0.3867 world，本方本体半径 0.253·pscale 砖 ⇒ w2t = br/0.3867，
        //   核心/火花的 radius/size/speed 全部乘 w2t（自动带上行星 transform 的 0.9×planetScale）。
        // 着色器 = Legacy Shaders/Particles/Alpha Blended Premultiply（Material「Default-Particle」），
        //   预乘 alpha 等价于标准 alpha 混合（rgb 已乘 a）⇒ blend 0；贴图 BS_PLANET_PARTICLE（64² 软点）。
        // 位置是 t 的纯函数（不积累帧间状态）：暂停/拖进度条都不会漂移，随机数取发射序号的哈希 ⇒ 逐次运行一致。
        auto hash_u32 = [](uint32_t x) -> uint32_t {
            x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
            return x;
        };
        auto hash01 = [&](int64_t k, uint32_t salt) -> double {
            const uint64_t m = static_cast<uint64_t>(k) * 0x9E3779B97F4A7C15ull + salt * 0xBF58476D1CE4E5B9ull;
            const uint32_t h = hash_u32(static_cast<uint32_t>(m >> 32) ^ static_cast<uint32_t>(m));
            return static_cast<double>(h & 0xFFFFFFu) / 16777216.0;
        };
        // 预制体 SizeModule 单曲线：1 → 0（拐点 0.503937），三次 Hermite 平滑下降，拐点之后保持 0
        auto size_curve = [](double u) {
            constexpr double kT = 0.5039370059967041;
            if (u >= kT) return 0.0;
            const double t = std::max(0.0, u / kT);
            return (1.0 - t) * (1.0 - t) * (1.0 + 2.0 * t);
        };
        auto planet_particles = [&](double cxp, double cyp, float pscale, float cr, float cg, float cb, bool chosen, int pid) {
            if (no_planet || !builtin_sprites_[BS_PLANET_PARTICLE].res) return;
            const int pslot = static_cast<int>(builtin_sprites_[BS_PLANET_PARTICLE].srv_slot);
            const double tnow = hud.time_sec;
            const double w2t = 0.6 * static_cast<double>(pscale);
            auto emit_dot = [&](double x, double y, double halfw, float r, float g, float b, float a) {
                if (halfw <= 0.0004 || a <= 0.002f) return;
                planet_fx_sprites_.push_back({pslot, static_cast<float>(x), static_cast<float>(y),
                                              static_cast<float>(halfw), static_cast<float>(halfw), 0.0f,
                                              r, g, b, a, 0});
            };
            const bool core_residual = (!chosen && pid >= 0 && pid < 3 && (tnow - core_last_chosen_end_[pid]) >= 0.0 && (tnow - core_last_chosen_end_[pid]) < 0.48);
            if (chosen || core_residual) {   // ---- Core ----
                constexpr double kLife = 0.94, kRate = 500.0;
                const double r_spawn = 0.27 * w2t;
                const double half0 = 0.5 * 0.14 * w2t;
                const double birth_cap = chosen ? tnow : core_last_chosen_end_[pid];
                const int64_t k_end = static_cast<int64_t>(std::floor(birth_cap * kRate));
                // k 允许为负：预制体里 Core 是 `prewarm=true`，倒计时阶段（t<0）本来就有一整簇
                //   已经铺开的粒子，按"负龄"发射即可复现（循环次数用 life*rate 上界卡住）。
                for (int64_t k = k_end, guard = 0; guard < 600; --k, ++guard) {
                    const double age = tnow - static_cast<double>(k) / kRate;
                    if (age < 0.0) continue;
                    if (age > kLife) break;
                    const double u = age / kLife;
                    const double hw = half0 * size_curve(u);
                    if (hw <= 0.0) continue;
                    // 球体内均匀点（丢弃 z，只取 2D 投影）
                    const double z = 2.0 * hash01(k, 1) - 1.0;
                    const double phi = 6.283185307179586 * hash01(k, 2);
                    const double rr = r_spawn * std::cbrt(hash01(k, 3));
                    const double sr = std::sqrt(std::max(0.0, 1.0 - z * z));
                    const bool second = hash01(k, 4) >= 0.5;
                    const double shade = (second ? 0.6 : 1.0) * (1.0 - 0.4 * u);
                    emit_dot(cxp + rr * sr * std::cos(phi), cyp + rr * sr * std::sin(phi), hw,
                             static_cast<float>(static_cast<double>(cr) * cr * shade),
                             static_cast<float>(static_cast<double>(cg) * cg * shade),
                             static_cast<float>(static_cast<double>(cb) * cb * shade),
                             static_cast<float>((second ? 0.6 : 0.4) * (1.0 - u)));
                }
            }
            {   // ---- Sparks ----
                constexpr double kLife = 0.53, kRate = 10.0;
                const double r_spawn = 0.25 * w2t;
                const double half0 = 0.5 * 0.10 * w2t;
                const double spd = 1.84 * w2t;
                const int64_t k_end = static_cast<int64_t>(std::floor(tnow * kRate));
                for (int64_t k = k_end, guard = 0; guard < 24; --k, ++guard) {
                    const double age = tnow - static_cast<double>(k) / kRate;
                    if (age < 0.0) continue;
                    if (age > kLife) break;
                    const double u = age / kLife;
                    const double hw = half0 * size_curve(u);
                    if (hw <= 0.0) continue;
                    const double sz = 2.0 * hash01(k, 11) - 1.0;
                    const double sphi = 6.283185307179586 * hash01(k, 12);
                    const double ssr = std::sqrt(std::max(0.0, 1.0 - sz * sz));
                    const double dz = 2.0 * hash01(k, 13) - 1.0;
                    const double dphi = 6.283185307179586 * hash01(k, 14);
                    const double dsr = std::sqrt(std::max(0.0, 1.0 - dz * dz));
                    const double travel = spd * age;
                    emit_dot(cxp + ssr * std::cos(sphi) * r_spawn + dsr * std::cos(dphi) * travel,
                             cyp + ssr * std::sin(sphi) * r_spawn + dsr * std::sin(dphi) * travel, hw,
                             static_cast<float>(1.0 + (0.6117 - 1.0) * u),
                             static_cast<float>(0.8196 - 0.8196 * u),
                             static_cast<float>(0.6823 - 0.6823 * u),
                             static_cast<float>(1.0 - u));
                }
            }
        };

        const bool seek_frame = (hud.seek_epoch != last_seek_epoch_);
        last_seek_epoch_ = hud.seek_epoch;
        const int piv = static_cast<int>(ap.p0_id) % 3;
        if (seek_frame || hud.time_sec < last_trail_time_) {
            core_last_chosen_end_[0] = core_last_chosen_end_[1] = core_last_chosen_end_[2] = -1e9;
            core_prev_piv_ = piv;
        } else if (core_prev_piv_ >= 0 && core_prev_piv_ != piv && core_prev_piv_ < 3) {
            core_last_chosen_end_[core_prev_piv_] = hud.time_sec;
            core_prev_piv_ = piv;
        } else {
            core_prev_piv_ = piv;
        }
        // 6.292：scrRing 状态推进（源码口径见 renderer.h 的 ring_scale_ 注释）
        //   scalePercent 0.1 s 线性补间、整圈 30°/s 自转；chosen = 站砖那颗。
        {
            const double ring_t = hud.eff_wall_sec();
            const double dt_ring = (last_ring_time_ < 0.0)
                                       ? 0.0
                                       : std::clamp(ring_t - last_ring_time_, -0.5, 0.25);
            last_ring_time_ = ring_t;
            const bool cw = (ap.chir >= 0);
            if (dt_ring > 0.0 && !hud.paused) ring_rot_deg_ += (cw ? 1.0 : -1.0) * dt_ring * 30.0;
            const float tgt[3] = {
                (!ap.planets_dead && piv == 0 && (ap.active_mask & 1u)) ? 1.0f : 0.0f,
                (!ap.planets_dead && piv == 1 && (ap.active_mask & 2u)) ? 1.0f : 0.0f,
                (!ap.planets_dead && piv == 2 && (ap.active_mask & 4u)) ? 1.0f : 0.0f
            };
            if (seek_frame || dt_ring < 0.0) {         // 拖进度条/seek：直接归位，不做补间穿越
                for (int k = 0; k < 3; ++k) {
                    ring_scale_[k] = tgt[k];
                    ring_radius_[k] = ap.ring_target_radius;
                }
            } else {
                if (last_ring_piv_ != piv) {
                    ring_radius_[piv] = ap.ring_target_radius;
                }
                if (dt_ring > 0.0 && !hud.paused) {
                    const float step = static_cast<float>(dt_ring / 0.1);   // DOTween 0.1 s 线性
                    for (int k = 0; k < 3; ++k) {
                        float& v = ring_scale_[k];
                        v = (v < tgt[k]) ? std::min(tgt[k], v + step) : std::max(tgt[k], v - step);
                    }
                }
            }
            last_ring_piv_ = piv;
        }
        double px_arr[3] = {ap.pivot_x, ap.pivot_x, ap.pivot_x};
        double py_arr[3] = {ap.pivot_y, ap.pivot_y, ap.pivot_y};
        px_arr[ap.p1_id % 3] = ap.p1_x;
        py_arr[ap.p1_id % 3] = ap.p1_y;
        const bool show_p3 = ap.p3_visible;
        if (show_p3) {
            px_arr[ap.p2_id % 3] = ap.p3_x;
            py_arr[ap.p2_id % 3] = ap.p3_y;
        }
        const double fire_x = px_arr[0];
        const double fire_y = py_arr[0];
        const double ice_x  = px_arr[1];
        const double ice_y  = py_arr[1];
        const double grn_x  = px_arr[2];
        const double grn_y  = py_arr[2];
        if (EngineConfig::get().raw("HYPERORBIT_PLANETDBG")) {
            std::fprintf(stderr, "[Planet] t=%.4f tile=%zu par=%d piv=(%.4f,%.4f) deg=%.2f fire=(%.4f,%.4f)\n",
                         hud.time_sec, ap.cur_tile, ap.pivot_parity, ap.pivot_x, ap.pivot_y,
                         ap.orbit_deg, fire_x, fire_y);
        }

        // 6.734: 拖尾已改为时间解析重建，这里仅保留回退/跳转时对 HallOfMirrors 反馈缓冲的失效通知
        if (seek_frame || hud.time_sec < last_trail_time_) {
            feedback_valid_ = false;
        }
        last_trail_time_ = hud.time_sec;

        const float trail_cols[3][3] = {
            {1.00f, 0.18f, 0.05f},
            {0.11f, 0.19f, 1.00f},
            {0.30f, 0.70f, 0.00f},
        };
        // 6.302：砖体发光盘在这里统一入队 —— 此刻 instances_ 里砖块已经全部发完，
        //   位置取 instances_.size() 就落在"最后一块砖之后、第一条拖尾之前"，
        //   即原版的 topGlow（砖 +10）层级：压砖、不压行星。
        //   砖缓存路径（远景砖海）下砖是 draw_cached_tiles 现画的，改走 world_sprites_
        //   （它在砖块那一段之后、拖尾之前批量下发），顺序同样是"砖 → 发光 → 拖尾/行星"。
        if (!g_lit_glow_draws.empty()) {
            if (order_stream_ok_) {
                // 6.473：按原版 sortingOrder = 所属砖 + 10 入飘层（scrFloor.cs:1775）。
                //   以前一律钉在 instances_.size()（= 所有砖之上），在砖序里其实是"最前那块砖
                //   的 +10"，会给谱头的发光盘压住更早的砖；现在按真值插。
                for (const auto& g : g_lit_glow_draws) {
                    layer_sprites_.push_back({g.first + draw_order::kTopGlow, g.second});
                }
            } else {
                for (const auto& g : g_lit_glow_draws) world_sprites_.push_back(g.second);
            }
            g_lit_glow_draws.clear();
        }

        // 踩上末砖（isportal / levelnumber=EndOfLevel）的那一帧，行星就被"收进洞"：
        //   scrPlanet.cs:1151  `if (floor.isportal) controller.OnLandOnPortal(movingToNext, ...)`
        //   scrController.cs:1913 OnLandOnPortal → 玩家从 planetarySystem 里被摘掉
        //   （item.planetarySystem.chosenPlanet = ...SwitchChosen(null)），行星渲染直接消失。
        // 取证（temp\beat10s_end 25 帧，蓝/红像素计数）：12.93 红球还有 3255 px，
        // 13.00（正好是末砖 entryTime）起红蓝全 0 px，一直到 14.20 都是 0。
        // 判据用 ap.cur_tile == 最后一块（=踩上末砖的那一帧），不要用 hud.time_sec
        //   ——那一路是"歌曲时间"，和 tiles[].t_ns（wall 时间）不是同一基准，
        //   实测用它 13.90 判不出来（9.9 s vs 13.0 s），行星照样画在门上。
        // 行星消失后拖尾也一起收（原版画面里 13.00 起连拖尾像素都是 0）。
        // 6.309（用户要求）：走到传送门**不消失行星/拖尾**。
        // 源码依据：scrController.cs:1913 OnLandOnPortal 里只做 scrFlash.Flash(white,0.4) 与 ChangeState(Won)，
        //   没有对 scrPlanet 做 SetActive(false)/隐藏；全工程搜不到 "行星隐藏" 的调用点。
        // 旧行为（6.306 起默认、按 beat10s 原版帧 13.0 之后无蓝像素推的）保留成开关 HYPERORBIT_PORTALEXIT=1。
        const bool entered_portal = EngineConfig::get().raw("HYPERORBIT_PORTALEXIT") && n_tiles > 0 &&
                                    ap.cur_tile + 1 >= n_tiles;
        trail_begin = instances_.size();
        if (!no_planet && !entered_portal) {
            TrailBuildInput tbi{};
            tbi.t_now_sec = hud.time_sec;
            tbi.trail_life_sec = 1.0;
            tbi.t_origin_sec = 0.0;
            tbi.play_mode = hud.flow_play;
            tbi.play_cur_tile = ap.cur_tile;
            tbi.flow_state = hud.flow_state;
            tbi.fail_t_sec = hud.flow_fail_t_sec;
            tbi.fail_seconds = hud.flow_fail_seconds;
            tbi.fail_was_hold = hud.flow_fail_was_hold;
            tbi.last_hit_sec = hud.flow_last_hit_sec;
            build_planet_trails(chart, tbi, trail_prims_);

            constexpr float kTrailAlpha = 0.80f;
            const float aa_pad = std::max(0.05f, 2.0f / std::max(static_cast<float>(px_per_unit), 1.0f));
            const size_t need_cap = instances_.size() + tile_span + trail_prims_.size() + 4096;
            if (need_cap > inst_cap_) {
                std::vector<InstanceData> saved_tiles;
                if (c.tile_direct && inst_mapped_ && tile_phys_end > tile_base) {
                    const size_t cnt = tile_phys_end - tile_base;
                    saved_tiles.resize(cnt);
                    const InstanceData* src = reinterpret_cast<const InstanceData*>(
                        inst_mapped_ + static_cast<size_t>(frame_idx) * inst_cap_ * sizeof(InstanceData));
                    std::memcpy(saved_tiles.data(), src + tile_base, cnt * sizeof(InstanceData));
                }
                if (ensure_inst_capacity(need_cap) && !saved_tiles.empty() && inst_mapped_) {
                    InstanceData* dst = reinterpret_cast<InstanceData*>(
                        inst_mapped_ + static_cast<size_t>(frame_idx) * inst_cap_ * sizeof(InstanceData));
                    std::memcpy(dst + tile_base, saved_tiles.data(), saved_tiles.size() * sizeof(InstanceData));
                }
            }

            for (const TrailPrimitive& tp : trail_prims_) {
                if (instances_.size() + tile_span + 4096 >= inst_cap_) break;
                const uint8_t pid = tp.planet_id % 3;
                const float life_peak = std::max(tp.life0, tp.life1);
                const float pad = 0.13f * (0.20f + 0.80f * life_peak) * 1.9f + aa_pad;

                InstanceData td{};
                td.r = trail_cols[pid][0];
                td.g = trail_cols[pid][1];
                td.b = trail_cols[pid][2];
                td.a = kTrailAlpha;
                td.br = tp.life0;
                td.bg = tp.life1;
                td.uo_x = tp.cap0 ? 1.0f : 0.0f;
                td.uo_y = tp.cap1 ? 1.0f : 0.0f;

                if (tp.kind == TrailPrimitive::Kind::Arc) {
                    const float r_max_val = std::max(tp.r0, tp.r1);
                    const float r_min_val = std::min(tp.r0, tp.r1);
                    if (std::abs(tp.cx - cam.world_x) > cull_r + r_max_val + pad ||
                        std::abs(tp.cy - cam.world_y) > cull_r + r_max_val + pad) {
                        continue;
                    }
                    const float ang_mid = tp.ang0_rad + 0.5f * tp.sweep_rad;
                    const float H = 0.5f * std::abs(tp.sweep_rad);
                    const float x_max = r_max_val;
                    const float x_min = (H < static_cast<float>(PI * 0.5))
                        ? (r_min_val * std::cos(H))
                        : (r_max_val * std::cos(H));
                    const float y_max = (H >= static_cast<float>(PI * 0.5))
                        ? r_max_val
                        : (r_max_val * std::sin(H));
                    td.x = tp.cx;
                    td.y = tp.cy;
                    td.rot_rad = ang_mid;
                    td.half_w = 0.5f * (x_max - x_min) + pad;
                    td.half_h = y_max + pad;
                    td.shape_type = 1.5f;
                    td.corner_r = 0.5f * tp.sweep_rad;
                    td.in_rot_rad = 0.5f * (x_min + x_max);
                    td.bb = tp.r0;
                    td.ba = tp.r1;
                } else {
                    const float mx = 0.5f * (tp.x0 + tp.x1);
                    const float my = 0.5f * (tp.y0 + tp.y1);
                    const float dx = tp.x1 - tp.x0;
                    const float dy = tp.y1 - tp.y0;
                    const float hl = 0.5f * std::sqrt(dx * dx + dy * dy);
                    if (std::abs(mx - cam.world_x) > cull_r + hl + pad ||
                        std::abs(my - cam.world_y) > cull_r + hl + pad) {
                        continue;
                    }
                    td.x = mx;
                    td.y = my;
                    td.rot_rad = std::atan2(dy, dx);
                    td.half_w = hl + pad;
                    td.half_h = pad;
                    td.shape_type = 1.75f;
                    td.corner_r = hl;
                }
                instances_.push_back(td);
            }
        }

        if (!entered_portal && !ap.planets_dead) {
            if (ap.active_mask & 1u) {
                add_planet(fire_x, fire_y, vfx_.planet_scale[0], 1.00f, 0.00f, 0.00f, BS_OBJ_PLANET_R, 0);
                planet_particles(fire_x, fire_y, vfx_.planet_scale[0], 1.00f, 0.00f, 0.00f, piv == 0, 0);
            }
            if (ap.active_mask & 2u) {
                add_planet(ice_x, ice_y, vfx_.planet_scale[1], 0.00f, 0.00f, 1.00f, BS_OBJ_PLANET_B, 1);
                planet_particles(ice_x, ice_y, vfx_.planet_scale[1], 0.00f, 0.00f, 1.00f, piv == 1, 1);
            }
            if (ap.active_mask & 4u) {
                // 绿球真值色 (0.3,0.7,0)：PlanetarySystem.cs:373 `planetGreen.SetColor(new PlanetColor(new Color(0.3f,0.7f,0f,1f)))`
                add_planet(grn_x, grn_y, vfx_.planet_scale[2], 0.30f, 0.70f, 0.00f, BS_OBJ_PLANET_W, 2);
                planet_particles(grn_x, grn_y, vfx_.planet_scale[2], 0.30f, 0.70f, 0.00f, piv == 2, 2);
            }
        }
        auto hermite_val_int = [](double u, double T, double v0, double m0, double v1, double m1,
                                double& out_val, double& out_int) {
            const double s = std::clamp(u / T, 0.0, 1.0);
            const double dm0 = m0 * T;
            const double dm1 = m1 * T;
            const double s2 = s * s;
            const double s3 = s2 * s;
            const double s4 = s2 * s2;
            out_val = (u >= T) ? 0.0 : ((2.0 * s3 - 3.0 * s2 + 1.0) * v0 + (s3 - 2.0 * s2 + s) * dm0 +
                                        (-2.0 * s3 + 3.0 * s2) * v1 + (s3 - s2) * dm1);
            out_int = T * ((0.5 * s4 - s3 + s) * v0 + (0.25 * s4 - (2.0 / 3.0) * s3 + 0.5 * s2) * dm0 +
                           (-0.5 * s4 + s3) * v1 + (0.25 * s4 - (1.0 / 3.0) * s3) * dm1);
        };
        auto emit_death_explosion = [&](double ex, double ey, int pid, double age, float explode_size) {
            if (!builtin_sprites_[BS_PLANET_PARTICLE].res || explode_size <= 0.0f) return;
            const double life = 1.2 * static_cast<double>(explode_size);
            if (age < 0.0 || age >= life) return;
            const int pslot = static_cast<int>(builtin_sprites_[BS_PLANET_PARTICLE].srv_slot);
            const double u = age / life;
            const int burst = static_cast<int>(2000.0 * static_cast<double>(explode_size));
            double r_val_max = 0.0, r_int_max = 0.0;
            double r_val_min = 0.0, r_int_min = 0.0;
            hermite_val_int(u, 0.4871232509613037, 1.0, -6.362749099731445,
                            0.009427931159734726, -0.21819861233234406, r_val_max, r_int_max);
            hermite_val_int(u, 0.12307673692703247, 0.029758453369140625, -0.7033314108848572,
                            1.0207295417785645e-6, -0.10242720693349838, r_val_min, r_int_min);
            r_val_max = std::max(0.0, r_val_max);
            r_val_min = std::max(0.0, r_val_min);
            double o_val_max = 0.0, o_int_max = 0.0;
            double o_val_min = 0.0, o_int_min = 0.0;
            hermite_val_int(u, 1.0, 0.49113330245018005, -0.17922821640968323,
                            0.01813565380871296, 0.0, o_val_max, o_int_max);
            hermite_val_int(u, 0.9986265897750854, -0.4774806499481201, 0.4279986619949341,
                            -0.018449386581778526, 0.0, o_val_min, o_int_min);
            constexpr double kAtMax1 = 17155.0 / 65535.0;
            const double a_max = (u <= kAtMax1)
                ? (1.0 + (0.96875 - 1.0) * (u / kAtMax1))
                : (0.96875 * (1.0 - (u - kAtMax1) / (1.0 - kAtMax1)));
            constexpr double kAtMin1 = 13300.0 / 65535.0;
            constexpr double kAtMin2 = 33346.0 / 65535.0;
            const double a_min = (u <= kAtMin1)
                ? (1.0 + (0.9530519 - 1.0) * (u / kAtMin1))
                : ((u <= kAtMin2) ? (0.9530519 * (1.0 - (u - kAtMin1) / (kAtMin2 - kAtMin1))) : 0.0);
            const float pcols[3][3] = {
                {1.00f, 0.00f, 0.00f},
                {0.00f, 0.00f, 1.00f},
                {0.30f, 0.70f, 0.00f},
            };
            const int cidx = (pid >= 0 && pid < 3) ? pid : 0;
            const float cr = pcols[cidx][0];
            const float cg = pcols[cidx][1];
            const float cb = pcols[cidx][2];
            for (int i = 0; i < burst; ++i) {
                const int64_t seed = static_cast<int64_t>(i) + static_cast<int64_t>(cidx) * 100000;
                const double sz = 2.0 * hash01(seed, 21) - 1.0;
                const double phi = 6.283185307179586 * hash01(seed, 22);
                const double sr = std::sqrt(std::max(0.0, 1.0 - sz * sz));
                const double r_mix = hash01(seed, 23);
                const double o_mix = hash01(seed, 24);
                const double c_mix = hash01(seed, 26);
                const double dist = 8.0 * 0.6 * life * std::max(0.0, r_int_min + (r_int_max - r_int_min) * r_mix);
                const double cur_spd = 8.0 * std::max(0.0, r_val_min + (r_val_max - r_val_min) * r_mix);
                const double orb = life * (o_int_min + (o_int_max - o_int_min) * o_mix);
                const double ang = phi + orb;
                const double st = std::clamp(cur_spd, 0.0, 1.0);
                double sbs_val = 1.0, sbs_int = 0.0;
                hermite_val_int(st, 1.0, 0.41986084, 0.83962828, 1.0, 0.0, sbs_val, sbs_int);
                const double size_mul = std::clamp(sbs_val, 0.41986084, 1.0);
                const double hw = 0.5 * (0.04 + 0.11 * hash01(seed, 25)) * 0.6 * size_mul;
                const float pa = static_cast<float>(std::clamp(a_min + (a_max - a_min) * c_mix, 0.0, 1.0));
                if (hw <= 0.0004 || pa <= 0.002f) continue;
                planet_fx_sprites_.push_back({
                    pslot,
                    static_cast<float>(ex + sr * std::cos(ang) * dist),
                    static_cast<float>(ey + sr * std::sin(ang) * dist),
                    static_cast<float>(hw), static_cast<float>(hw), 0.0f,
                    cr, cg, cb, pa, 0
                });
            }
        };
        // PlanetDummy + multiplanetLine（2 -> 3 闭合白线三角 + 灰白虚球）与 3 -> 2 减球 Die(0.3f) 爆炸
        if (!no_planet && !entered_portal && !chart.mp_change_floors.empty()) {
            auto emit_tri_edge = [&](double ax, double ay, double bx, double by, float alpha) {
                if (alpha <= 0.002f || !builtin_sprites_[BS_TILE_CEMENT].res) return;
                world_sprites_.push_back({
                    static_cast<int>(builtin_sprites_[BS_TILE_CEMENT].srv_slot),
                    static_cast<float>(0.5 * (ax + bx)),
                    static_cast<float>(0.5 * (ay + by)),
                    static_cast<float>(0.5 * std::hypot(bx - ax, by - ay)),
                    0.01667f,
                    static_cast<float>(std::atan2(by - ay, bx - ax)),
                    1.0f, 1.0f, 1.0f, alpha, 0
                });
            };
            const int64_t now_ns = static_cast<int64_t>(hud.time_sec * 1e9);
            for (const size_t mk : chart.mp_change_floors) {
                if (mk >= N) continue;
                const Tile& mt = chart.tiles[mk];
                double tx = mt.x;
                double ty = mt.y;
                double m_entry_deg = (mk > 0) ? wrap360(static_cast<double>(chart.tiles[mk - 1].angle_deg) + 180.0) : 180.0;
                if (mt.stick_to_floor) {
                    const TileMoveEval mm = eval_tile_move_at(chart, static_cast<int32_t>(mk), now_ns);
                    tx += mm.dx;
                    ty += mm.dy;
                    m_entry_deg += mm.drot_deg;
                }
                if (std::abs(tx - cam.world_x) > cull_r + 2.0 || std::abs(ty - cam.world_y) > cull_r + 2.0) continue;
                if (mt.mp_added()) {
                    const double mchir = (mt.chir >= 0) ? 1.0 : -1.0;
                    const double mr = static_cast<double>(mt.radius_scale);
                    const double e_rad = m_entry_deg * (PI / 180.0);
                    const double d_rad = (m_entry_deg - mchir * 60.0) * (PI / 180.0);
                    const double v0x = tx + std::cos(e_rad) * mr;
                    const double v0y = ty + std::sin(e_rad) * mr;
                    const double v2x = tx + std::cos(d_rad) * mr;
                    const double v2y = ty + std::sin(d_rad) * mr;
                    float line_a = mt.opacity * 0.5f;
                    if (ap.cur_tile >= mk) {
                        const double fade_age = hud.time_sec - static_cast<double>(mt.t_ns) * 1e-9;
                        line_a *= static_cast<float>(std::clamp(1.0 - fade_age / 0.5, 0.0, 1.0));
                    }
                    if (line_a > 0.002f) {
                        emit_tri_edge(v0x, v0y, tx, ty, line_a);
                        emit_tri_edge(tx, ty, v2x, v2y, line_a);
                        emit_tri_edge(v2x, v2y, v0x, v0y, line_a);
                    }
                    if (ap.cur_tile < mk) {
                        add_planet(v2x, v2y, 1.0f, 0.90f, 0.90f, 0.90f, BS_OBJ_PLANET_W, -1);
                    }
                } else if (mt.mp_dead_id() < 3 && ap.cur_tile >= mk) {
                    const double die_age = hud.time_sec - static_cast<double>(mt.t_ns) * 1e-9;
                    if (die_age >= 0.0 && die_age < 1.2 * 0.3) {
                        const double prev_chir = (mk > 0 && chart.tiles[mk - 1].chir < 0) ? -1.0 : 1.0;
                        const double d_rad = (m_entry_deg - prev_chir * 60.0) * (PI / 180.0);
                        const double mr = static_cast<double>(mt.radius_scale);
                        emit_death_explosion(tx + std::cos(d_rad) * mr, ty + std::sin(d_rad) * mr,
                                             mt.mp_dead_id(), die_age, 0.3f);
                    }
                }
            }
        }
        // DeathExplosion（Fail2 时从死球位置爆开）
        if (ap.planets_dead && !no_planet && ap.explode_age >= 0.0f && ap.explode_size > 0.0f) {
            for (int p = 0; p < 3; ++p) {
                if ((ap.active_mask & (1u << p)) == 0) continue;
                emit_death_explosion(px_arr[p], py_arr[p], p, static_cast<double>(ap.explode_age), ap.explode_size);
            }
        }
        // FallingPetals（SetFilter "Petals" / "PetalsInstant"：petals1/petals2/petals3 粒子）
        if (vfx_.petals_on) {
            const int petal_slots[3] = {
                builtin_sprites_[BS_PETAL_1].res ? static_cast<int>(builtin_sprites_[BS_PETAL_1].srv_slot) : -1,
                builtin_sprites_[BS_PETAL_2].res ? static_cast<int>(builtin_sprites_[BS_PETAL_2].srv_slot) : -1,
                builtin_sprites_[BS_PETAL_3].res ? static_cast<int>(builtin_sprites_[BS_PETAL_3].srv_slot) : -1
            };
            const double petal_rates[3] = {1.0, 3.0, 2.0};
            constexpr double kPetalSim = 0.3;
            const double elapsed_real = std::max(0.0, (hud.time_sec - static_cast<double>(vfx_.petals_t0)) + static_cast<double>(vfx_.petals_start_time));
            const double ts_p = std::max(0.1, static_cast<double>(chart.settings.tile_size));
            const double p_scale = units_half_h / 5.0;
            const double cam_rad_p = cam.rot_deg * (PI / 180.0);
            const double c_p = std::cos(cam_rad_p), s_p = std::sin(cam_rad_p);
            for (int sys = 0; sys < 3; ++sys) {
                if (petal_slots[sys] < 0) continue;
                const double eff_rate = petal_rates[sys] * kPetalSim;
                const int64_t k_end = static_cast<int64_t>(std::floor(elapsed_real * eff_rate));
                const int64_t k_start = static_cast<int64_t>(std::max(0.0, std::ceil((elapsed_real - 60.0 / kPetalSim) * eff_rate)));
                for (int64_t k = k_start; k <= k_end; ++k) {
                    const double age_real = elapsed_real - static_cast<double>(k) / eff_rate;
                    if (age_real < 0.0) continue;
                    const double age = age_real * kPetalSim;
                    const int64_t seed = k + static_cast<int64_t>(sys) * 1000000;
                    const double life = 30.0 + 30.0 * hash01(seed, 51);
                    if (age > life) continue;
                    const double spd = (1.0 + 4.0 * hash01(seed, 52)) * p_scale / ts_p;
                    const double grav = 9.81 * 0.1 * (p_scale / 10.0) / ts_p;
                    const double lx = (hash01(seed, 53) - 0.5) * 2.0 * (units_half_w * 1.4);
                    const double ly = units_half_h * 1.15 - spd * age - 0.5 * grav * age * age;
                    if (ly < -units_half_h * 1.35) continue;
                    const float hw = static_cast<float>(0.5 * (0.5 + 1.5 * hash01(seed, 54)) * p_scale / ts_p);
                    const float rot = static_cast<float>(6.2831853 * hash01(seed, 55) + 0.78539818 * age);
                    const float wx = static_cast<float>(cam.world_x + c_p * lx - s_p * ly);
                    const float wy = static_cast<float>(cam.world_y + s_p * lx + c_p * ly);
                    overlay_sprites_.push_back({petal_slots[sys], wx, wy, hw, hw, rot, 1.0f, 1.0f, 1.0f, 1.0f, 0});
                }
            }
        }

        // On-tile floating "完美!" judgment popups（无内置限流：越过几块砖就弹几个）
        // 调试开关：HYPERORBIT_NOPOPUP=1 全关判定弹字（截图看砖形时用）
        // show_hud=0（--render RNOHUD=1、--snap 未开 SNAPHUD、F3 隐藏）时也不画：
        // 弹字属于判定 HUD，原版无 HUD 录屏里没有它；留着会污染对比视频的像素统计。
        // 实测：84.0 一帧我们堆了 30+ 个「完美！/太慢！/失误……」，原版同帧 0 个。
        static const bool popup_cull0 = EngineConfig::get().raw("HYPERORBIT_POPUP_CULL0") != nullptr;
        static const bool popup_old = EngineConfig::get().raw("HYPERORBIT_POPUP_OLD") != nullptr;
        static const bool pgdbg = EngineConfig::get().raw("HYPERORBIT_PGDBG") != nullptr;
        // 跳转判定：只看 seek_epoch 变没变（方向键 ±5s / R 重播会让它自增）。
        // 不再用"一帧跨 >64 块"猜：10fps × 100000BPM 一帧就是 166 块，那种猜法会把正常播放全丢掉（T19）。
        const bool no_popup = (EngineConfig::get().raw("HYPERORBIT_NOPOPUP") != nullptr) || !hud.show_hud;
        if (no_popup || seek_frame || hud.time_sec < last_judge_time_ - 0.05 || ap.cur_tile < last_judge_tile_) {
            popup_clear();
            last_judge_tile_ = ap.cur_tile;
            last_judge_time_ = hud.time_sec;
        }
        auto push_popup = [&](float jpx, float jpy, double jt, uint8_t gr) {
            const size_t alive_now = popup_alive();
            if (alive_now + 513u > popup_xy_ring_cap_ || !popup_xy_ring_mapped_) {
                ensure_popup_xy_ring_capacity(alive_now + 1u);
            }
            if (popup_xy_ring_cap_ == 0) return;
            const uint64_t idx = popup_tail_;
            const size_t slot = static_cast<size_t>(idx & static_cast<uint64_t>(popup_xy_ring_cap_ - 1u));
            popup_xy_cpu_[slot * 2u + 0u] = jpx;
            popup_xy_cpu_[slot * 2u + 1u] = jpy;
            if (popup_xy_ring_mapped_) {
                popup_xy_ring_mapped_[slot * 2u + 0u] = jpx;
                popup_xy_ring_mapped_[slot * 2u + 1u] = jpy;
            }
            popup_g_ring_[slot] = gr;
            const size_t cmask = (popup_xy_ring_cap_ >> 8) - 1u;
            const size_t ch = static_cast<size_t>(idx >> 8) & cmask;
            PopupChunk& ck = popup_chunks_ring_[ch];
            if ((idx & 255u) == 0u) {
                ck = {jpx, jpx, jpy, jpy};
            } else {
                if (jpx < ck.minx) ck.minx = jpx;
                if (jpx > ck.maxx) ck.maxx = jpx;
                if (jpy < ck.miny) ck.miny = jpy;
                if (jpy > ck.maxy) ck.maxy = jpy;
            }
            if (!popup_batches_.empty() && popup_batches_.back().t == jt && popup_batches_.back().end == idx) {
                PopupBatch& b = popup_batches_.back();
                b.end = idx + 1u;
                if (b.single_g != gr) b.single_g = 255;
            } else {
                popup_batches_.push_back({idx, idx + 1u, jt, gr});
            }
            ++popup_tail_;
        };
        if (hud.flow_play) {
            // 6.660：玩家模式。弹字与 9 档计数都只由「按键命中」驱动（scrPlanet.cs:948-957 ShowHitText
            // 是按键那一下弹的，不是越砖弹的）。越砖只把游标推到当前砖，切回自动播放时不会补一屏。
            last_judge_tile_ = ap.cur_tile;
            last_judge_time_ = hud.time_sec;
            int last_play_gr = -1;
            const bool popup_ok = !no_popup && !hud.paused;
            for (const PlayerHit& ph : player_hits_) {
                if (ph.tile >= N) continue;
                const uint8_t pgr = static_cast<uint8_t>(ho::judge::grade_of_margin(ph.margin));
                judge_count_[pgr]++;
                margin_count_[(ph.margin >= 0 && ph.margin <= 8) ? ph.margin : 0]++;
                last_play_gr = pgr;
                if (!popup_ok) continue;
                if (static_cast<size_t>(ph.tile) < chart.hide_judge_state.size() &&
                    chart.hide_judge_state[static_cast<size_t>(ph.tile)]) continue;
                const Tile& pt = chart.tiles[ph.tile];
                const TileMoveEval jmv = eval_tile_move_at(chart, static_cast<int32_t>(ph.tile), pt.t_ns);
                static constexpr uint8_t kMarginToPopup[9] = {8, 7, 6, 5, 0, 1, 2, 3, 4};
                const uint8_t pop_gr = (ph.margin >= 0 && ph.margin < 9) ? kMarginToPopup[ph.margin] : 0;
                push_popup(static_cast<float>(pt.x + jmv.dx), static_cast<float>(pt.y + jmv.dy), hud.time_sec, pop_gr);
            }
            player_hits_.clear();
            if (last_play_gr >= 0) last_grade_ = static_cast<uint8_t>(last_play_gr);
        } else if (!no_popup && !hud.paused && ap.cur_tile > last_judge_tile_ && ap.cur_tile < N) {
            size_t lo = last_judge_tile_ + 1;
            size_t hi = ap.cur_tile;
            int last_gr = -1;
            const bool count_this_frame = !seek_frame && (hi >= lo) && (hi - lo + 1) <= 20000;
            if (hi >= lo && count_this_frame) {
                if (hi >= N) hi = N - 1;
                int gh[5] = {0, 0, 0, 0, 0};
                double dt_ms = 0.0;
                // 原版直接除 conductor.song.pitch（song.pitch 下限已是 0.1），只在 0 值上兜底防除零
                const double song_pitch_raw = static_cast<double>(chart.settings.song_pitch);
                const double song_pitch = (song_pitch_raw > 0.0) ? song_pitch_raw : 1.0;
                const bool has_moves = !chart.move_track_events.empty();
                const bool has_hide = !chart.hide_judge_state.empty();
                ensure_popup_xy_ring_capacity(popup_alive() + (hi - lo + 1u));
                if (popup_xy_ring_cap_ > 0) {
                    const uint64_t rmask = static_cast<uint64_t>(popup_xy_ring_cap_ - 1u);
                    const uint64_t cmask = static_cast<uint64_t>((popup_xy_ring_cap_ >> 8) - 1u);
                    float* cpu_xy = popup_xy_cpu_.data();
                    uint8_t* g_ring = popup_g_ring_.data();
                    PopupChunk* ch_ring = popup_chunks_ring_.data();
                    uint64_t tail = popup_tail_;
                    const uint64_t batch_begin = tail;
                    uint8_t batch_single_g = 254;
                    uint64_t l_jc[5] = {0, 0, 0, 0, 0};
                    uint64_t l_mc[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0};
                    float cminx = 1e30f, cmaxx = -1e30f, cminy = 1e30f, cmaxy = -1e30f;
                    if ((tail & 255u) != 0u && popup_tail_ > popup_head_) {
                        const PopupChunk& cur_ck = ch_ring[static_cast<size_t>((tail >> 8) & cmask)];
                        cminx = cur_ck.minx; cmaxx = cur_ck.maxx;
                        cminy = cur_ck.miny; cmaxy = cur_ck.maxy;
                    }
                    double w_bpm = -1.0;
                    float w_ms = -1.0f;
                    ho::judge::Windows w_cur{};
                    const Tile* prev_t = &chart.tiles[lo > 0 ? lo - 1 : lo];
                    for (size_t k = lo; k <= hi; ++k) {
                        const Tile& jt = chart.tiles[k];
                        if (k > 0 && prev_t->is_midspin) { prev_t = &jt; continue; }
                        const double bpm_abs = std::abs(prev_t->bpm);
                        prev_t = &jt;
                        if (bpm_abs != w_bpm || jt.margin_scale != w_ms) {
                            w_bpm = bpm_abs;
                            w_ms = jt.margin_scale;
                            w_cur = tile_judge_windows(jt, song_pitch, bpm_abs);
                        }
                        dt_ms = (hud.time_sec - static_cast<double>(jt.t_ns) * 1e-9) * 1000.0;
                        int m = 4;
                        uint8_t gr = 0;
                        if (!(dt_ms > -w_cur.xp && dt_ms <= w_cur.xp)) {
                            m = ho::judge::margin_of(dt_ms, w_cur);
                            gr = static_cast<uint8_t>(ho::judge::grade_of_margin(m));
                        }
                        last_gr = gr;
                        l_jc[gr]++;
                        l_mc[m]++;
                        if (pgdbg) gh[gr]++;
                        if (has_hide && k < chart.hide_judge_state.size() && chart.hide_judge_state[k]) continue;
                        float jpx = static_cast<float>(jt.x);
                        float jpy = static_cast<float>(jt.y);
                        if (has_moves) {
                            const TileMoveEval jmv = eval_tile_move_at(chart, static_cast<int32_t>(k), jt.t_ns);
                            jpx = static_cast<float>(jt.x + jmv.dx);
                            jpy = static_cast<float>(jt.y + jmv.dy);
                        }
                        const size_t slot = static_cast<size_t>(tail & rmask);
                        cpu_xy[slot * 2u + 0u] = jpx;
                        cpu_xy[slot * 2u + 1u] = jpy;
                        g_ring[slot] = gr;
                        if ((tail & 255u) == 0u) {
                            cminx = jpx; cmaxx = jpx; cminy = jpy; cmaxy = jpy;
                        } else {
                            if (jpx < cminx) cminx = jpx;
                            if (jpx > cmaxx) cmaxx = jpx;
                            if (jpy < cminy) cminy = jpy;
                            if (jpy > cmaxy) cmaxy = jpy;
                        }
                        if ((tail & 255u) == 255u) {
                            ch_ring[static_cast<size_t>((tail >> 8) & cmask)] = {cminx, cmaxx, cminy, cmaxy};
                        }
                        if (batch_single_g == 254) batch_single_g = gr;
                        else if (batch_single_g != gr) batch_single_g = 255;
                        ++tail;
                        if (popup_old) {
                            judge_popups_.push_back({jpx, jpy, hud.time_sec});
                        }
                    }
                    if (tail > batch_begin && (tail & 255u) != 0u) {
                        ch_ring[static_cast<size_t>((tail >> 8) & cmask)] = {cminx, cmaxx, cminy, cmaxy};
                    }
                    for (int gi = 0; gi < 5; ++gi) judge_count_[gi] += l_jc[gi];
                    for (int mi = 0; mi < 9; ++mi) margin_count_[mi] += l_mc[mi];
                    if (tail > batch_begin) {
                        popup_tail_ = tail;
                        if (!popup_batches_.empty() && popup_batches_.back().t == hud.time_sec &&
                            popup_batches_.back().end == batch_begin) {
                            PopupBatch& b = popup_batches_.back();
                            b.end = tail;
                            if (b.single_g != batch_single_g) b.single_g = 255;
                        } else {
                            popup_batches_.push_back({batch_begin, tail, hud.time_sec, batch_single_g});
                        }
                        if (popup_xy_ring_mapped_) {
                            const size_t cnt = static_cast<size_t>(tail - batch_begin);
                            const size_t b_slot = static_cast<size_t>(batch_begin & rmask);
                            const size_t first = std::min(cnt, popup_xy_ring_cap_ - b_slot);
                            std::memcpy(popup_xy_ring_mapped_ + b_slot * 2u,
                                        cpu_xy + b_slot * 2u,
                                        first * 2u * sizeof(float));
                            if (cnt > first) {
                                std::memcpy(popup_xy_ring_mapped_,
                                            cpu_xy,
                                            (cnt - first) * 2u * sizeof(float));
                            }
                        }
                    }
                }
                if (pgdbg) {
                    const double d0 = (hud.time_sec - static_cast<double>(chart.tiles[lo].t_ns) * 1e-9) * 1000.0;
                    const double dN = (hud.time_sec - static_cast<double>(chart.tiles[hi].t_ns) * 1e-9) * 1000.0;
                    std::fprintf(stderr, "[PG] t=%.3f n=%zu xp=%d p=%d gr=%d gd=%d m=%d dtlo=%.1f dthi=%.1f\n",
                                 hud.time_sec, hi - lo + 1, gh[0], gh[1], gh[2], gh[3], gh[4], d0, dN);
                }
            }
            last_judge_tile_ = ap.cur_tile;
            last_judge_time_ = hud.time_sec;
            if (last_gr >= 0) last_grade_ = static_cast<uint8_t>(last_gr);   // 顶部中间的判定文字：取这一帧最后判的那块（隐藏砖也照样更新）
        }
        // 弹字寿命：原版 TMP 先停 0.5 s 再 0.7 s 淡出（scrHitTextMesh.cs:~170 FadeOut/MoveUp），合计 ~1.2 s
        constexpr double kJudgeLife = 1.2;
        while (!popup_batches_.empty() && (hud.time_sec - popup_batches_.front().t) > kJudgeLife) {
            popup_head_ = popup_batches_.front().end;
            popup_batches_.pop_front();
        }
        while (popup_old && !judge_popups_.empty() && (hud.time_sec - judge_popups_.front().time_sec) > kJudgeLife) {
            judge_popups_.pop_front();
        }

        t_seg_bodies = prof ? prof_now_ms() : 0.0;
        auto draw_cjk16 = [&](float cx, float cy, float sz, const uint16_t rows[16],
                              float r, float g, float b, float a) {
            auto emit_half = [&](float hx, float hy, int row_off, float cr, float cg, float cb, float ca) {
                if (popup_instances_.size() >= popup_cap_) return;
                uint32_t w0 = static_cast<uint32_t>(rows[row_off + 0]) | (static_cast<uint32_t>(rows[row_off + 1]) << 16);
                uint32_t w1 = static_cast<uint32_t>(rows[row_off + 2]) | (static_cast<uint32_t>(rows[row_off + 3]) << 16);
                uint32_t w2 = static_cast<uint32_t>(rows[row_off + 4]) | (static_cast<uint32_t>(rows[row_off + 5]) << 16);
                uint32_t w3 = static_cast<uint32_t>(rows[row_off + 6]) | (static_cast<uint32_t>(rows[row_off + 7]) << 16);
                InstanceData inst{};
                inst.x = hx;
                inst.y = hy;
                inst.half_w = sz * 0.5f;
                inst.half_h = sz * 0.25f;
                inst.shape_type = 6.0f;
                inst.r = cr; inst.g = cg; inst.b = cb; inst.a = ca;
                std::memcpy(&inst.br, &w0, sizeof(uint32_t));
                std::memcpy(&inst.bg, &w1, sizeof(uint32_t));
                std::memcpy(&inst.bb, &w2, sizeof(uint32_t));
                std::memcpy(&inst.ba, &w3, sizeof(uint32_t));
                popup_instances_.push_back(inst);
            };
            emit_half(cx + 1.5f, cy - sz * 0.25f + 1.5f, 0, 0.0f, 0.0f, 0.0f, 0.85f * a);
            emit_half(cx + 1.5f, cy + sz * 0.25f + 1.5f, 8, 0.0f, 0.0f, 0.0f, 0.85f * a);
            emit_half(cx, cy - sz * 0.25f, 0, r, g, b, a);
            emit_half(cx, cy + sz * 0.25f, 8, r, g, b, a);
        };

        auto draw_excl = [&](float cx, float cy, float cw, float ch, float r, float g, float b, float a) {
            if (popup_instances_.size() + 2 > popup_cap_) return;
            uint32_t b0 = 0, b1 = 0;
            hud_font::pack_glyph('!', b0, b1);
            InstanceData sh{};
            sh.x = cx + 1.5f; sh.y = cy + 1.5f;
            sh.half_w = cw * 0.5f; sh.half_h = ch * 0.5f;
            sh.shape_type = 5.0f;
            sh.r = 0.0f; sh.g = 0.0f; sh.b = 0.0f; sh.a = 0.85f * a;
            std::memcpy(&sh.br, &b0, sizeof(uint32_t));
            std::memcpy(&sh.bg, &b1, sizeof(uint32_t));
            popup_instances_.push_back(sh);

            InstanceData gi{};
            gi.x = cx; gi.y = cy;
            gi.half_w = cw * 0.5f; gi.half_h = ch * 0.5f;
            gi.shape_type = 5.0f;
            gi.r = r; gi.g = g; gi.b = b; gi.a = a;
            std::memcpy(&gi.br, &b0, sizeof(uint32_t));
            std::memcpy(&gi.bg, &b1, sizeof(uint32_t));
            popup_instances_.push_back(gi);
        };

        double cam_rot_rad = cam.rot_deg * (PI / 180.0);
        double cam_cos = std::cos(cam_rot_rad);
        double cam_sin = std::sin(cam_rot_rad);
        // 画一个弹字；返回 true 表示本帧实例缓冲装不下了，要停。
        // do_cull：老实现把可视判定放在发射循环里做，新实现已经在扫描阶段做完了。
        auto popup_body = [&](double jpx, double jpy, double jt, bool do_cull, int grade = 0) -> bool {
            if (popup_instances_.size() + 10 > popup_cap_) return true;
            // 弹字不再走 popup 实例缓冲：这里的点阵只有「完美」两个字（kGlyphWan/kGlyphMei），
            // 别的档只能退回 ASCII 的 PERFECT/GREAT，于是同一屏出现"完美！"和"PERFECT"两套说法。
            // 现在统一改到 2.9 段的真字体纹理（任意汉字），见下面的 kPopupText。
            (void)jpx; (void)jpy; (void)jt; (void)do_cull; (void)grade;
            return false;
            double age = std::max(0.0, hud.time_sec - jt);
            double u = std::clamp(age / kJudgeLife, 0.0, 1.0);
            float alpha = (u > 0.55) ? static_cast<float>(1.0 - (u - 0.55) / 0.45) : 1.0f;
            if (alpha <= 0.02f) return false;

            double wx = jpx - cam_x;
            double wy = jpy - cam_y;
            double ndc_x = (wx * cam_cos + wy * cam_sin) / units_half_w;
            double ndc_y = (-wx * cam_sin + wy * cam_cos) / units_half_h;
            if (do_cull && (std::abs(ndc_x) > 1.15 || std::abs(ndc_y) > 1.15)) return false;

            float pop_scale = (u < 0.14) ? (0.75f + 0.35f * static_cast<float>(u / 0.14))
                                         : ((u < 0.28) ? (1.10f - 0.10f * static_cast<float>((u - 0.14) / 0.14)) : 1.0f);
            float lift = -std::max(18.0f, static_cast<float>(px_per_unit * 0.55))
                         - 26.0f * (1.0f - static_cast<float>((1.0 - u) * (1.0 - u)));
            float sx = static_cast<float>((ndc_x + 1.0) * 0.5 * width_);
            float sy = static_cast<float>((1.0 - ndc_y) * 0.5 * height_) + lift;

            float sz = std::clamp(static_cast<float>(px_per_unit * 0.28), 14.0f, 22.0f) * pop_scale;
            float excl_w = sz * 0.42f;
            float excl_h = sz * 0.88f;
            float gap = sz * 0.12f;
            float total_w = sz * 2.0f + excl_w + gap * 2.0f;
            float x0 = sx - total_w * 0.5f;

            draw_cjk16(x0 + sz * 0.5f, sy, sz, kGlyphWan, 0.36f, 1.0f, 0.45f, alpha);
            draw_cjk16(x0 + sz * 1.5f + gap, sy, sz, kGlyphMei, 0.36f, 1.0f, 0.45f, alpha);
            draw_excl(x0 + sz * 2.0f + gap * 2.0f + excl_w * 0.5f, sy, excl_w, excl_h, 0.36f, 1.0f, 0.45f, alpha);
            return false;
        };

        // 弹字走独立实例缓冲，不跟砖块/ HUD 抢名额。
        // 老写法每帧把 30 万条存活弹字扫两遍（先数可见数定容量、再画），每条都要算一次
        // age/alpha 再做两次双精度除法，实测 5.1ms/帧，是可见窗口里最大的一笔。
        // 现在拆成两步：
        //   ① 只按位置挑出可见的。x/y/t 是三个连续数组（不再逐条穿 std::deque 的块），
        //      而且这一步不算 alpha；
        //   ② 倒序发射，顺序与老代码的 rbegin 一致。
        // 位置的浮点算式原样保留（同样是 cx / units_half_w 与 1.15 比），不引入任何近值改写。
        // 屏外判定从"每砖两次 double 除法"改成"乘界限比较"（压力谱上这里是 33 万条/帧，
        // 两次 double 除法就占了一大半）。差异只可能出现在 |A/w| 与 1.15 相差 1 ulp 的极端
        // 边界上，而那条弹字中心在 1.15 倍视口之外（屏外 15% ≈ 96 px），远大于弹字半径
        // （≤20 px）⇒ 它本来就一个像素都画不到，可见画面完全不变。
        const double popup_lim_w = 1.15 * units_half_w;
        const double popup_lim_h = 1.15 * units_half_h;
        const double bound_x = std::abs(cam_cos) * popup_lim_w + std::abs(cam_sin) * popup_lim_h;
        const double bound_y = std::abs(cam_sin) * popup_lim_w + std::abs(cam_cos) * popup_lim_h;
        const float bmin_x = static_cast<float>(cam_x - bound_x);
        const float bmax_x = static_cast<float>(cam_x + bound_x);
        const float bmin_y = static_cast<float>(cam_y - bound_y);
        const float bmax_y = static_cast<float>(cam_y + bound_y);
        const double t_hA = prof ? prof_now_ms() : 0.0;
        if (popup_old) {
            size_t vis = 0;
            for (const auto& jp : judge_popups_) {
                const double age = std::max(0.0, hud.time_sec - jp.time_sec);
                const double u = std::clamp(age / kJudgeLife, 0.0, 1.0);
                if ((u > 0.55) ? (1.0 - (u - 0.55) / 0.45) <= 0.02 : false) continue;
                const double wx = jp.x - cam_x;
                const double wy = jp.y - cam_y;
                if (std::abs(wx * cam_cos + wy * cam_sin) > popup_lim_w) continue;
                if (std::abs(-wx * cam_sin + wy * cam_cos) > popup_lim_h) continue;
                ++vis;
            }
            const size_t need = vis * 10u + 64u;
            if (need > popup_cap_) {
                ensure_popup_capacity(need);
            }
        } else if (popup_xy_ring_ && popup_xy_ring_mapped_ && popup_xy_ring_cap_ > 0 && !popup_batches_.empty()) {
            c.popup_direct_ring = true;
        } else {
            popup_hits_.clear();
            const uint64_t pn = popup_tail_;
            const uint64_t n0 = popup_head_;
            if (pn > n0 && popup_xy_ring_cap_ > 0) {
                const float* pxy = popup_xy_cpu_.data();
                const uint64_t rmask = static_cast<uint64_t>(popup_xy_ring_cap_ - 1u);
                const uint64_t cmask = static_cast<uint64_t>((popup_xy_ring_cap_ >> 8) - 1u);
                const uint64_t ch0 = n0 >> 8;
                const uint64_t ch1 = ((pn - 1u) >> 8) + 1u;
                for (uint64_t c_idx = ch0; c_idx < ch1; ++c_idx) {
                    const PopupChunk& ch = popup_chunks_ring_[static_cast<size_t>(c_idx & cmask)];
                    if (ch.maxx < bmin_x || ch.minx > bmax_x ||
                        ch.maxy < bmin_y || ch.miny > bmax_y) continue;
                    const uint64_t ilo = std::max(n0, c_idx << 8);
                    const uint64_t ihi = std::min(pn, (c_idx + 1u) << 8);
                    for (uint64_t i = ilo; i < ihi; ++i) {
                        const size_t slot = static_cast<size_t>(i & rmask);
                        const double wx = static_cast<double>(pxy[slot * 2u + 0u]) - cam_x;
                        const double wy = static_cast<double>(pxy[slot * 2u + 1u]) - cam_y;
                        if (std::abs(wx * cam_cos + wy * cam_sin) > popup_lim_w) continue;
                        if (std::abs(-wx * cam_sin + wy * cam_cos) > popup_lim_h) continue;
                        popup_hits_.push_back(i);
                    }
                }
            }
        }
        // popup_body 已被置为恒返回 false（真字体弹字在下方 popupTex/placeC 分支绘制）。
        // 直接跳过死循环，保留容量统计。
        if (prof) {
            const long long drawn = static_cast<long long>(popup_instances_.size() / 4);
            const long long alive = static_cast<long long>(popup_alive());
            g_prof.counters[6] += drawn;
            if (drawn > g_prof.counters[7]) g_prof.counters[7] = drawn;
            g_prof.counters[8] += alive;
            if (alive > g_prof.counters[9]) g_prof.counters[9] = alive;
        }
        if (prof) g_prof.h_pop += prof_now_ms() - t_hA;
    // ---- 2.9：文字装饰（AddText / SetText / Multitap）：真字体纹理（GDI 光栅化，带 CJK）----
    {
        const double t_hB = prof ? prof_now_ms() : 0.0;
        // 屏幕像素坐标 → 世界坐标（反向套用工旋转）
        // EX4096 上这个 lambda 每帧被调用两万多次，里面的 cos/sin 只依赖相机角度、
        // 在整个帧内是常量，提到外面算一次（结果逐位相同）。
        const double text_rot = cam.rot_deg * (PI / 180.0);
        const double text_cos = std::cos(text_rot);
        const double text_sin = std::sin(text_rot);
        auto px_to_world = [&](float cx, float cy, double& wx, double& wy) {
            const double ndc_x = (static_cast<double>(cx) / width_) * 2.0 - 1.0;
            const double ndc_y = 1.0 - (static_cast<double>(cy) / height_) * 2.0;
            const double lx = ndc_x * units_half_w;
            const double ly = ndc_y * units_half_h;
            wx = cam_x + lx * text_cos - ly * text_sin;
            wy = cam_y + lx * text_sin + ly * text_cos;
        };
        auto emit_text = [&](double wx, double wy, float size_px, const std::string& s,
                             float rot_deg, uint8_t align, float r, float g, float b, float a) {
            if (s.empty() || a <= 0.01f || size_px < 4.0f) return;
            const int rpx = std::max(6, static_cast<int>(std::lround(size_px * 1.3f)));
            UINT tw = 0, th = 0;
            const int slot = ensure_text_texture(s, rpx, frame_idx, &tw, &th);
            if (slot < 0 || th == 0) return;
            const double world_h = static_cast<double>(size_px) / std::max(1.0, px_per_unit);
            const double world_w = world_h * static_cast<double>(tw) / static_cast<double>(th);
            const double off = (align == 1) ? -world_w * 0.5 : (align == 2 ? -world_w : 0.0);
            const double rr = rot_deg * (PI / 180.0);
            const double ox = std::cos(rr) * off, oy = std::sin(rr) * off;
            world_sprites_.push_back({slot, static_cast<float>(wx + ox), static_cast<float>(wy + oy),
                                      static_cast<float>(world_w * 0.5), static_cast<float>(world_h * 0.5),
                                      static_cast<float>(rr), r, g, b, a, 0});
        };
        for (const auto& ti : vfx_.text_items) {
            if (ti.text.empty() || ti.a <= 0.01f) continue;
            const float base_px = std::max(6.0f, ti.size_px * static_cast<float>(px_per_unit) / 50.0f);
            const float max_sc = std::max(std::fabs(ti.scale_x), std::fabs(ti.scale_y));
            if (max_sc < 1e-4f) continue;
            const int rpx = std::max(6, static_cast<int>(std::lround(base_px * max_sc * 1.3f)));
            UINT tw = 0, th = 0;
            const uint32_t base_rgb =
                (static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(ti.r * 255.0f)), 0, 255)) << 16) |
                (static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(ti.g * 255.0f)), 0, 255)) << 8) |
                static_cast<uint32_t>(std::clamp(static_cast<int>(std::lround(ti.b * 255.0f)), 0, 255));
            bool has_col = false;
            const int slot = ensure_text_texture(ti.text, rpx, frame_idx, &tw, &th, ti.font_id, ti.align,
                                                 base_rgb, &has_col);
            if (slot < 0 || th == 0) continue;
            float lock_mul = 1.0f;
            if (ti.lock_scale != 0) {
                const float kTileSz = (chart.settings.tile_size > 1e-4f) ? chart.settings.tile_size : 1.5f;
                const float ortho_orig = static_cast<float>(units_half_h) * kTileSz;
                const float cam_zoom = static_cast<float>(chart.settings.cam_zoom);
                lock_mul = ortho_orig * 0.2f / ((cam_zoom > 1.0f) ? cam_zoom / 100.0f : 1.0f);
            }
            const double world_h = (static_cast<double>(base_px) / std::max(1.0, px_per_unit)) *
                                   std::fabs(static_cast<double>(ti.scale_y)) * lock_mul;
            const double world_w = (static_cast<double>(base_px) / std::max(1.0, px_per_unit)) *
                                   (static_cast<double>(tw) / static_cast<double>(th)) *
                                   std::fabs(static_cast<double>(ti.scale_x)) * lock_mul;
            const double off = (ti.align == 0) ? world_w * 0.5 : (ti.align == 2 ? -world_w * 0.5 : 0.0);
            float eff_rot = (ti.rel_to != 1 && ti.rel_to != 5 && ti.lock_rot != 0)
                                ? (ti.rot_deg + static_cast<float>(cam.rot_deg))
                                : ti.rot_deg;
            const double rr = static_cast<double>(eff_rot) * (PI / 180.0);
            const double ox = std::cos(rr) * off, oy = std::sin(rr) * off;
            double sp_x = ti.x + ox, sp_y = ti.y + oy;
            if (cam.cam_inverted && (ti.rel_to == 1 || ti.rel_to == 5)) {
                sp_x = -sp_x;
                sp_y = -sp_y;
                eff_rot += 180.0f;
            }
            const double draw_rr = static_cast<double>(eff_rot) * (PI / 180.0);
            DepthSpriteDraw dsd{};
            const float dr = has_col ? 1.0f : ti.r;
            const float dg = has_col ? 1.0f : ti.g;
            const float db = has_col ? 1.0f : ti.b;
            dsd.d = {slot, static_cast<float>(sp_x), static_cast<float>(sp_y),
                     static_cast<float>(world_w * 0.5), static_cast<float>(world_h * 0.5),
                     static_cast<float>(draw_rr), dr, dg, db, ti.a, 0};
            dsd.depth = ti.depth;
            dsd.seq = ti.seq;
            dsd.rel_to = ti.rel_to;
            if (ti.depth >= 0) bg_text_draws_.push_back(dsd);
            else fg_text_draws_.push_back(dsd);
        }
        {
            const long long min_fl = static_cast<long long>(ap.cur_tile) - 24;
            const long long max_fl = static_cast<long long>(ap.cur_tile) + 24;
            auto it = std::lower_bound(chart.taps.begin(), chart.taps.end(), min_fl,
                                       [](const auto& tp, long long v) { return static_cast<long long>(tp.floor) < v; });
            for (; it != chart.taps.end() && static_cast<long long>(it->floor) <= max_fl; ++it) {
                const auto& tp = *it;
                if (tp.floor < 0 || static_cast<size_t>(tp.floor) >= N) continue;
                const Tile& tk = chart.tiles[static_cast<size_t>(tp.floor)];
                const TileMoveEval tmv = eval_tile_move_vfx(vfx_, tp.floor);
                std::string s = "x" + std::to_string(static_cast<int>(tp.taps));
                emit_text(tk.x + tmv.dx, tk.y + tmv.dy, std::max(10.0f, 26.0f * static_cast<float>(px_per_unit) / 108.0f),
                          s, static_cast<float>(cam.rot_deg), 1, 1.0f, 1.0f, 1.0f, 0.9f);
            }
        }
        if (prof) g_prof.h_text += prof_now_ms() - t_hB;
        // 判定弹字：原版 scrHitTextManager/scrHitTextMesh 用 TMP 画 RDString("HitMargin."+margin)，
        // 中文版文案抄自 resources.assets 的语言表：完美！/稍慢！/太慢！/太慢！！/失误……。
        // 旧实现是 1bit 点阵且只有「完美」两个字，掉档只能退回 ASCII 的 PERFECT/GREAT，
        // 一屏上"完美"和"PERFECT"两套说法打架；这里统一改走真字体纹理。
        {
            const double t_hC = prof ? prof_now_ms() : 0.0;
            // 0..4 兼容自动播放 5 档（0=Perfect, 1=LatePerfect, 2=VeryLate, 3=TooLate, 4=FailMiss/TooLate），
            // 5..8 对应手玩早按档位（5=EarlyPerfect/PerfectMinus, 6=VeryEarly/EarlyPerfect, 7=VeryEarly, 8=TooEarly）。
            static const char* kPopupText[9] = {
                "完美！", "稍慢！", "太慢！", "太慢！！", "失误……",
                "稍快！", "太快！", "太快！！", "太早……"
            };
            static const float kPopupCol[9][3] = {
                {0.97f, 0.92f, 0.71f}, // 0 Perfect / XPerfect
                {1.00f, 0.84f, 0.45f}, // 1 LatePerfect
                {1.00f, 0.66f, 0.30f}, // 2 VeryLate
                {1.00f, 0.44f, 0.26f}, // 3 TooLate (VeryLate+)
                {0.95f, 0.34f, 0.34f}, // 4 FailMiss / TooLate
                {0.62f, 0.96f, 0.68f}, // 5 PerfectMinus / EarlyPerfect
                {0.40f, 0.82f, 1.00f}, // 6 EarlyPerfect
                {0.35f, 0.62f, 1.00f}, // 7 VeryEarly
                {0.95f, 0.34f, 0.34f}  // 8 TooEarly
            };
            const double prot = cam.rot_deg * (PI / 180.0);
            const double pcam_cos = std::cos(prot);
            const double pcam_sin = std::sin(prot);
            int pg_onscr = 0, pg_draw = 0;
            const size_t nh = popup_hits_.size();
            const double t_x0 = prof ? prof_now_ms() : 0.0;
            const float ppu_pop_natural = static_cast<float>(px_per_unit / (user_zoom > 1e-6 ? user_zoom : 1e-6));
            const float sz_base = std::clamp(ppu_pop_natural * 0.28f, 14.0f, 22.0f);
            const float lift_base = -std::max(18.0f, ppu_pop_natural * 0.55f);
            const double inv_ppu_real = 1.0 / std::max(1e-9, px_per_unit);
            const float rot_f = static_cast<float>(prot);
            int slot_tab[9][301];
            UINT tw_tab[9][301], th_tab[9][301];
            std::memset(slot_tab, 0xFF, sizeof(slot_tab));
            c.popup_rot_rad = rot_f;
            c.popup_runs.clear();
            c.popup_runs.reserve(256);
            c.popup_sprite_total = 0;
            const uint8_t* pg = popup_g_ring_.data();
            double cache_t = -1e30;
            uint8_t cache_g = 255;
            bool cache_valid = false;
            int cache_slot = -1;
            float cache_hw = 0.0f, cache_hh = 0.0f;
            float cache_lift_wx = 0.0f, cache_lift_wy = 0.0f;
            float cache_a = 0.0f, cache_r = 0.0f, cache_gc = 0.0f, cache_b = 0.0f;
            auto eval_tg = [&](double t_i, uint8_t g) {
                if (g >= 9) g = 0;
                if (t_i == cache_t && g == cache_g) return;
                cache_t = t_i;
                cache_g = g;
                cache_valid = false;
                const double age = std::max(0.0, hud.time_sec - t_i);
                const double ft = std::clamp((age - 0.5) / 0.7, 0.0, 1.0);
                const float alpha = static_cast<float>((1.0 - ft) * (1.0 - ft));
                if (alpha <= 0.02f) return;
                const double u = std::clamp(age / kJudgeLife, 0.0, 1.0);
                const float uf = static_cast<float>(u);
                const float pop_scale = (uf < 0.35f)
                    ? (1.0f + 0.25f * std::exp(-8.0f * uf) * std::sin(uf * 20.0f))
                    : 1.0f;
                const float sz = sz_base * pop_scale;
                const float sz_show = sz * 1.25f;
                const int rpx_raw = static_cast<int>(sz * 0.65f + 0.5f) * 2;
                const int rpx = (rpx_raw < 6) ? 6 : ((rpx_raw > 300) ? 300 : rpx_raw);
                UINT tw = 0, th = 0;
                int slot = slot_tab[g][rpx];
                if (slot < 0) {
                    slot = ensure_text_texture(kPopupText[g], rpx, frame_idx, &tw, &th);
                    slot_tab[g][rpx] = slot;
                    tw_tab[g][rpx] = tw;
                    th_tab[g][rpx] = th;
                } else {
                    tw = tw_tab[g][rpx];
                    th = th_tab[g][rpx];
                }
                if (slot >= 0 && th > 0) {
                    const float lift = lift_base;
                    const double lift_w = static_cast<double>(lift) * inv_ppu_real;
                    cache_lift_wx = static_cast<float>(lift_w * pcam_sin);
                    cache_lift_wy = static_cast<float>(-lift_w * pcam_cos);
                    const double world_h = static_cast<double>(sz_show) * inv_ppu_real;
                    const double world_w = world_h * static_cast<double>(tw) / static_cast<double>(th);
                    cache_slot = slot;
                    cache_hw = static_cast<float>(world_w * 0.5);
                    cache_hh = static_cast<float>(world_h * 0.5);
                    cache_r = kPopupCol[g][0];
                    cache_gc = kPopupCol[g][1];
                    cache_b = kPopupCol[g][2];
                    cache_a = alpha;
                    cache_valid = true;
                }
            };
            auto emit_run_slice = [&](uint32_t k_lo, uint32_t k_hi) {
                if (!cache_valid || k_hi <= k_lo) return;
                const size_t cnt = static_cast<size_t>(k_hi - k_lo);
                if (hud.flow_play && cache_g == 0) {
                    c.popup_runs.push_back({k_lo, k_hi, cache_slot, cache_hw * 1.06f, cache_hh * 1.06f,
                                            cache_lift_wx, cache_lift_wy, 1.0f, 0.90f, 0.35f, cache_a * 0.65f});
                    c.popup_sprite_total += cnt;
                }
                if (!c.popup_runs.empty()) {
                    auto& prev = c.popup_runs.back();
                    if (prev.k_end == k_lo &&
                        prev.slot == cache_slot && prev.half_w == cache_hw && prev.half_h == cache_hh &&
                        prev.lift_wx == cache_lift_wx && prev.lift_wy == cache_lift_wy &&
                        prev.r == cache_r && prev.g == cache_gc && prev.b == cache_b && prev.a == cache_a) {
                        prev.k_end = k_hi;
                    } else {
                        c.popup_runs.push_back({k_lo, k_hi, cache_slot, cache_hw, cache_hh,
                                                cache_lift_wx, cache_lift_wy, cache_r, cache_gc, cache_b, cache_a});
                    }
                } else {
                    c.popup_runs.push_back({k_lo, k_hi, cache_slot, cache_hw, cache_hh,
                                            cache_lift_wx, cache_lift_wy, cache_r, cache_gc, cache_b, cache_a});
                }
                c.popup_sprite_total += cnt;
                pg_onscr += static_cast<int>(cnt);
                pg_draw += static_cast<int>(cnt);
            };
            if (c.popup_direct_ring) {
                const uint64_t rmask = static_cast<uint64_t>(popup_xy_ring_cap_ - 1u);
                const uint64_t cmask = static_cast<uint64_t>((popup_xy_ring_cap_ >> 8) - 1u);
                auto emit_ring_slice = [&](uint64_t s_lo, uint64_t s_hi) {
                    if (!cache_valid || s_hi <= s_lo) return;
                    const size_t cnt = static_cast<size_t>(s_hi - s_lo);
                    const size_t r_lo = static_cast<size_t>(s_lo & rmask);
                    auto push_seg = [&](uint32_t k_lo, uint32_t k_hi) {
                        if (k_hi <= k_lo) return;
                        if (!c.popup_runs.empty()) {
                            auto& prev = c.popup_runs.back();
                            if (prev.k_begin == k_hi &&
                                prev.slot == cache_slot && prev.half_w == cache_hw && prev.half_h == cache_hh &&
                                prev.lift_wx == cache_lift_wx && prev.lift_wy == cache_lift_wy &&
                                prev.r == cache_r && prev.g == cache_gc && prev.b == cache_b && prev.a == cache_a) {
                                prev.k_begin = k_lo;
                            } else {
                                c.popup_runs.push_back({k_lo, k_hi, cache_slot, cache_hw, cache_hh,
                                                        cache_lift_wx, cache_lift_wy, cache_r, cache_gc, cache_b, cache_a});
                            }
                        } else {
                            c.popup_runs.push_back({k_lo, k_hi, cache_slot, cache_hw, cache_hh,
                                                    cache_lift_wx, cache_lift_wy, cache_r, cache_gc, cache_b, cache_a});
                        }
                        const size_t seg_cnt = static_cast<size_t>(k_hi - k_lo);
                        c.popup_sprite_total += seg_cnt;
                        pg_onscr += static_cast<int>(seg_cnt);
                        pg_draw += static_cast<int>(seg_cnt);
                    };
                    if (r_lo + cnt <= popup_xy_ring_cap_) {
                        push_seg(static_cast<uint32_t>(r_lo), static_cast<uint32_t>(r_lo + cnt));
                    } else {
                        const uint32_t hi_cnt = static_cast<uint32_t>(r_lo + cnt - popup_xy_ring_cap_);
                        push_seg(0u, hi_cnt);
                        push_seg(static_cast<uint32_t>(r_lo), static_cast<uint32_t>(popup_xy_ring_cap_));
                    }
                };
                for (size_t bi = popup_batches_.size(); bi-- > 0;) {
                    const PopupBatch& bt = popup_batches_[bi];
                    const uint64_t b_lo = std::max(bt.begin, popup_head_);
                    const uint64_t b_hi = bt.end;
                    if (b_hi <= b_lo) continue;
                    const uint64_t c_lo = b_lo >> 8;
                    const uint64_t c_hi = ((b_hi - 1u) >> 8) + 1u;
                    if (bt.single_g != 255) {
                        const uint8_t g = (bt.single_g < 9) ? bt.single_g : 0;
                        eval_tg(bt.t, g);
                        if (!cache_valid) continue;
                        for (uint64_t c_idx = c_hi; c_idx-- > c_lo;) {
                            const PopupChunk& ch = popup_chunks_ring_[static_cast<size_t>(c_idx & cmask)];
                            if (ch.maxx < bmin_x || ch.minx > bmax_x ||
                                ch.maxy < bmin_y || ch.miny > bmax_y) continue;
                            const uint64_t sub_lo = std::max(b_lo, c_idx << 8);
                            const uint64_t sub_hi = std::min(b_hi, (c_idx + 1u) << 8);
                            emit_ring_slice(sub_lo, sub_hi);
                        }
                    } else {
                        for (uint64_t c_idx = c_hi; c_idx-- > c_lo;) {
                            const PopupChunk& ch = popup_chunks_ring_[static_cast<size_t>(c_idx & cmask)];
                            if (ch.maxx < bmin_x || ch.minx > bmax_x ||
                                ch.maxy < bmin_y || ch.miny > bmax_y) continue;
                            const uint64_t sub_lo = std::max(b_lo, c_idx << 8);
                            const uint64_t sub_hi = std::min(b_hi, (c_idx + 1u) << 8);
                            for (uint64_t pos = sub_hi; pos-- > sub_lo;) {
                                const uint8_t gv = pg[static_cast<size_t>(pos & rmask)];
                                const uint8_t g = (gv <= 4) ? gv : 0;
                                eval_tg(bt.t, g);
                                emit_ring_slice(pos, pos + 1u);
                            }
                        }
                    }
                }
            } else if (nh > 0 && !popup_batches_.empty() && popup_xy_ring_cap_ > 0) {
                const uint64_t rmask = static_cast<uint64_t>(popup_xy_ring_cap_ - 1u);
                size_t h_cur = nh;
                for (size_t bi = popup_batches_.size(); bi-- > 0 && h_cur > 0;) {
                    const PopupBatch& bt = popup_batches_[bi];
                    const uint64_t first_idx = popup_hits_[h_cur - 1];
                    if (first_idx < bt.begin) continue;
                    auto it = std::lower_bound(popup_hits_.begin(),
                                               popup_hits_.begin() + static_cast<ptrdiff_t>(h_cur),
                                               bt.begin);
                    const size_t h_lo = static_cast<size_t>(it - popup_hits_.begin());
                    const size_t h_hi = h_cur;
                    h_cur = h_lo;
                    if (h_hi <= h_lo) continue;
                    if (bt.single_g != 255) {
                        const uint8_t g = (bt.single_g < 9) ? bt.single_g : 0;
                        eval_tg(bt.t, g);
                        const uint32_t k_lo = static_cast<uint32_t>(nh - h_hi);
                        const uint32_t k_hi = static_cast<uint32_t>(nh - h_lo);
                        emit_run_slice(k_lo, k_hi);
                    } else {
                        for (size_t pos = h_hi; pos-- > h_lo;) {
                            const uint64_t i = popup_hits_[pos];
                            const uint8_t gv = pg[static_cast<size_t>(i & rmask)];
                            const uint8_t g = (gv <= 4) ? gv : 0;
                            eval_tg(bt.t, g);
                            const uint32_t k = static_cast<uint32_t>(nh - 1 - pos);
                            emit_run_slice(k, k + 1);
                        }
                    }
                }
            }
            if (prof) {
                const double dt_ms = prof_now_ms() - t_x0;
                g_prof.pop_a += dt_ms;
            }
            if (EngineConfig::get().raw("HYPERORBIT_PGDBG")) {
                // sz = 弹字的屏幕像素字号。它按"用户缩放回到 1.0 的 ppu"算，所以拉远/拉近都不变；
                // 改之前这里是 px_per_unit*0.28，跟着滚轮一起变（14~22px 之间来回）。
                const float sz_dbg = std::clamp(static_cast<float>(px_per_unit / (user_zoom > 1e-6 ? user_zoom : 1e-6)) * 0.28f, 14.0f, 22.0f);
                // show = 弹字（未播动画时）真正占的屏幕像素高度 = sz_show/ppu*ppu，必须恒等于 sz*1.25。
                const double show_dbg = (static_cast<double>(sz_dbg) * 1.25 / std::max(1e-9, px_per_unit)) * px_per_unit;
                std::fprintf(stderr, "[GRD] t=%.3f hits=%zu onscr=%d draw=%d px=%zu sz=%.2f show=%.2f ppu=%.3f user=%.4f\n",
                             hud.time_sec, popup_hits_.size(), pg_onscr, pg_draw, popup_alive(), sz_dbg, show_dbg,
                             px_per_unit, user_zoom);
            }
            if (prof) g_prof.h_jpop += prof_now_ms() - t_hC;
        }

        // SetDefaultText：常驻关卡名（原版 scrController.txtLevelName）。
        //   状态由 vfx 帧更新算好（颜色/阴影/anchoredPosition 偏移/文本），这里只画。
        //   文本为空不画（探针播放取证：原版编辑器播放里同样不画标题）。
        {
            const double t_hD = prof ? prof_now_ms() : 0.0;
            const VfxState::HudTitle& ht = vfx_.hud_title;
            if (!ht.text.empty()) {
                const float a = ((ht.color >> 24) & 0xFF) / 255.0f;
                const float cr = ((ht.color >> 0) & 0xFF) / 255.0f;
                const float cg = ((ht.color >> 8) & 0xFF) / 255.0f;
                const float cb = ((ht.color >> 16) & 0xFF) / 255.0f;
                double twx = 0.0, twy = 0.0;
                // 基准位置：顶部居中像素行 12%（与旧口径一致；prefab 的 anchoredPosition(0,-50)、
                //   pivot(0.5,1)、height 160 换出来的文本框中心约在此行）。levelTitlePosition 是
                //   画布像素偏移、UI y 向上 → 屏幕 y 要减。
                const double tpx = static_cast<double>(width_) * 0.5 + static_cast<double>(ht.off_x);
                const double tpy = static_cast<double>(height_) * 0.12 - static_cast<double>(ht.off_y);
                // Text 上的 Unity UI Shadow：effectColor = defaultTextShadowColor，effectDistance 默认 (1,-1)
                //   （UI y 向上 ⇒ 屏幕上 = 右 1px、下 1px）。原版一直有这层，只是黑底上看不出来。
                //   SRC: ffxSetDefaultText.cs:112-124（改 shadow.effectColor）
                const float sa = ((ht.shadow >> 24) & 0xFF) / 255.0f;
                if (sa > 0.002f) {
                    double swx = 0.0, swy = 0.0;
                    px_to_world(static_cast<float>(tpx + 1.0), static_cast<float>(tpy + 1.0), swx, swy);
                    emit_text(swx, swy, std::max(12.0f, 44.0f * static_cast<float>(px_per_unit) / 108.0f),
                              ht.text, static_cast<float>(cam.rot_deg), 1,
                              ((ht.shadow >> 0) & 0xFF) / 255.0f,
                              ((ht.shadow >> 8) & 0xFF) / 255.0f,
                              ((ht.shadow >> 16) & 0xFF) / 255.0f, sa);
                }
                px_to_world(static_cast<float>(tpx), static_cast<float>(tpy), twx, twy);
                emit_text(twx, twy, std::max(12.0f, 44.0f * static_cast<float>(px_per_unit) / 108.0f),
                          ht.text, static_cast<float>(cam.rot_deg), 1, cr, cg, cb, a);
            }
            if (prof) g_prof.h_title += prof_now_ms() - t_hD;
        }
        // 倒计时文字（scrCountdown.cs:22-94）：Get Ready / 3 / 2 / 1 / Go!
        if (!chart.tiles.empty() && chart.settings.countdown_ticks > 0 && chart.tiles[0].t_ns > 0) {
            const int ticks = chart.settings.countdown_ticks;
            const int64_t countdown_ns = chart.tiles[0].t_ns;
            const int64_t tick_ns = std::max<int64_t>(1, countdown_ns / ticks);
            if (anim_now_ns >= 0 && anim_now_ns < countdown_ns + tick_ns) {
                std::string cd_text;
                float cd_alpha = 1.0f;
                if (anim_now_ns < countdown_ns) {
                    const int rem = static_cast<int>((countdown_ns - anim_now_ns - 1) / tick_ns) + 1;
                    cd_text = (rem == ticks && ticks >= 4) ? "Get Ready" : std::to_string(rem);
                } else {
                    cd_text = "Go!";
                    const float u = static_cast<float>(anim_now_ns - countdown_ns) / static_cast<float>(tick_ns);
                    cd_alpha = std::clamp(1.0f - u, 0.0f, 1.0f);
                }
                if (cd_alpha > 0.02f) {
                    const float cd_sz = std::max(18.0f, 64.0f * static_cast<float>(px_per_unit) / 108.0f);
                    const float cpx = static_cast<float>(width_) * 0.5f;
                    const float cpy = static_cast<float>(height_) * 0.32f;
                    double swx = 0.0, swy = 0.0, cwx = 0.0, cwy = 0.0;
                    px_to_world(cpx + 1.0f, cpy + 1.0f, swx, swy);
                    emit_text(swx, swy, cd_sz, cd_text, static_cast<float>(cam.rot_deg), 1, 0.0f, 0.0f, 0.0f, cd_alpha * 0.75f);
                    px_to_world(cpx, cpy, cwx, cwy);
                    emit_text(cwx, cwy, cd_sz, cd_text, static_cast<float>(cam.rot_deg), 1, 1.0f, 1.0f, 1.0f, cd_alpha);
                }
            }
        }
    }

    // ---- 2.9：粒子装饰（全部走 render_world.inl::draw_decos 按 depth/seq 混排与混合模式绘制）----
c.t_hE = prof ? prof_now_ms() : 0.0;
    // ---- AddObject-Planet 副本（台账 6.492）----
    //   SRC scrObjectDecoration.cs:157-168 本体与光晕同 sortingOrder=-depth、同在 Bg 层 ⇒ 都在砖之上；
    //   两者都进 overlay_sprites_（overlay 批次按贴图槽分段，光晕槽与本体槽不同，
    //   批内顺序 = 槽序，实测本体压在光晕之上，与 prefab 的 Pivot 在 Glow 之后一致）。
    // AddObject-Planet 与 AddObject-PlayerBubble 已迁入 render_world.inl::draw_decos 按 (depth, seq) 混排绘制
    // ---- AddObject-Floor 副本砖（台账 6.489/6.490）----
    //   原版是 scrObjectDecoration 的 floor 副本：位置永远在世界 (0,0)（parallax==null，
    //   scrDecoration.cs:229-234），砖体走 FloorMeshRenderer，顶光是 light_white（lsc 1.28）。
    //   画在砖段之后（原版 sortingLayer：depth>=0 → "Bg"，6.99 实测 Bg 在 Default 之上），
    //   走砖实例流（负 shape = 砖 PS），样式/中旋/砖面颜色全部复用现有砖管线。
    for (const auto& of : vfx_.obj_floors) {
        if (instances_.size() + tile_span + 2 >= inst_cap_) break;
        InstanceData in{};
        in.x = of.x;
        in.y = of.y;
        in.rot_rad = static_cast<float>(of.out_deg * (PI / 180.0));
        in.in_rot_rad = static_cast<float>(of.in_deg * (PI / 180.0));
        in.half_w = of.half;
        in.half_h = of.half;
        // +32 = "不加内置白罩"：副本有自己的 topGlow 精灵（scrFloor.cs:1342 口径），
        //   再叠 PS 的 sheen 会白两层。
        in.shape_type = -static_cast<float>(static_cast<int>(of.style) + (of.midspin ? 16 : 0) + 32);
        in.corner_r = of.half / 0.95f;
        in.r = of.r; in.g = of.g; in.b = of.b;
        in.br = of.r * 0.42f; in.bg = of.g * 0.42f; in.bb = of.b * 0.42f;
        in.a = of.a; in.ba = of.a;
        // 原版每个 floor 的 _UV2Offset 是独立 UnityEngine.Random（scrFloor.cs:673-680），
        //   副本那份相位没有探针真值；位置恒 (0,0)，用固定相位保证稳定。
        in.uo_x = 0.416f;
        in.uo_y = 0.733f;
        instances_.push_back(in);
        if (of.glow_on && of.glow_a > 0.002f && builtin_sprites_[BS_GLOW_LW].res) {
            // topGlow：光斑中心与副本同心（探针 CH topGlow wpos=0,0）
            overlay_sprites_.push_back({static_cast<int>(builtin_sprites_[BS_GLOW_LW].srv_slot),
                                        of.x, of.y, of.glow_half, of.glow_half, 0.0f,
                                        of.glow_r, of.glow_g, of.glow_b, of.glow_a, 0});
        }
        if (of.icon != FI_NONE) {
            int ibs = -1, obs = -1;
            switch (of.icon) {
            case FI_CHECKPOINT: ibs = BS_CHECKPOINT; obs = BS_CHECKPOINT_OUTLINE; break;
            case FI_TWIRL:
            case FI_SWIRL:      ibs = of.red_swirl ? BS_TWIRL : BS_SWIRL_BLUE; obs = BS_SWIRL_OUTLINE; break;
            case FI_SPEED_UP:   ibs = of.gray_ss ? BS_SPEED_UP_GRAY : BS_SPEED_UP; obs = BS_SPEED_UP_OUTLINE; break;
            case FI_DOUBLE_SPEED_UP: ibs = of.gray_ss ? BS_SPEED_UP_DBL_GRAY : BS_SPEED_UP_DBL_0; obs = BS_SPEED_UP_DBL_0_OUTLINE; break;
            case FI_SPEED_DOWN: ibs = of.gray_ss ? BS_SPEED_DOWN_GRAY : BS_SPEED_DOWN; obs = BS_SPEED_DOWN_OUTLINE; break;
            case FI_DOUBLE_SPEED_DOWN: ibs = of.gray_ss ? BS_SPEED_DOWN_DBL_GRAY : BS_SPEED_DOWN_DBL_0; obs = BS_SPEED_DOWN_DBL_0_OUTLINE; break;
            case FI_TWO_PLANETS:   ibs = BS_TWO_PLANETS; obs = BS_TWO_PLANETS_OUTLINE; break;
            case FI_THREE_PLANETS: ibs = BS_THREE_PLANETS; obs = BS_THREE_PLANETS_OUTLINE; break;
            case FI_CAMERA:     ibs = BS_CAMERA; break;
            case FI_PAUSE:      ibs = BS_PAUSE; break;
            case FI_HOLD:       ibs = BS_HOLD; break;
            case FI_MULTITAP:   ibs = BS_MULTITAP; break;
            case FI_PORTAL:     ibs = BS_PORTAL_CAP; break;
            default: break;
            }
            const float isc = of.half / 0.95f;
            const float irot = static_cast<float>(of.icon_angle * (PI / 180.0));
            if (of.icon_outline && obs >= 0 && builtin_sprites_[obs].res) {
                const float ihw = 0.25f * isc * (of.icon_flip ? -1.0f : 1.0f);
                overlay_sprites_.push_back({static_cast<int>(builtin_sprites_[obs].srv_slot),
                                            of.x, of.y, ihw, 0.25f * isc, irot,
                                            0.0f, 0.0f, 0.0f, of.a, 0});
            }
            if (ibs >= 0 && builtin_sprites_[ibs].res) {
                const float ihw = 0.25f * isc * (of.icon_flip ? -1.0f : 1.0f);
                overlay_sprites_.push_back({static_cast<int>(builtin_sprites_[ibs].srv_slot),
                                            of.x, of.y, ihw, 0.25f * isc, irot,
                                            1.0f, 1.0f, 1.0f, of.a, 0});
            }
        }
        if (EngineConfig::get().raw("HYPERORBIT_OBJDBG")) {
            std::fprintf(stderr,
                         "[ObjFloor] pos=(%.2f,%.2f) in=%.1f out=%.1f style=%d mid=%d half=%.3f "
                         "col=(%.3f,%.3f,%.3f,%.3f) glow=%d a=%.3f half=%.3f rgb=(%.3f,%.3f,%.3f)\n",
                         static_cast<double>(of.x), static_cast<double>(of.y),
                         static_cast<double>(of.in_deg), static_cast<double>(of.out_deg),
                         static_cast<int>(of.style), static_cast<int>(of.midspin),
                         static_cast<double>(of.half),
                         static_cast<double>(of.r), static_cast<double>(of.g),
                         static_cast<double>(of.b), static_cast<double>(of.a),
                         static_cast<int>(of.glow_on), static_cast<double>(of.glow_a),
                         static_cast<double>(of.glow_half),
                         static_cast<double>(of.glow_r), static_cast<double>(of.glow_g),
                         static_cast<double>(of.glow_b));
        }
    }
    if (EngineConfig::get().raw("HYPERORBIT_DISCDBG")) {
        int n = 0;
        for (const auto& q : instances_) {
            if (q.shape_type >= 0.5f && q.shape_type < 1.5f) {
                std::fprintf(stderr, "[Disc] #%d pos=(%.3f,%.3f) hw=%.3f a=%.2f col=(%.2f,%.2f,%.2f)\n",
                             n++, q.x, q.y, q.half_w, q.a, q.r, q.g, q.b);
                if (n >= 8) break;
            }
        }
        std::fprintf(stderr, "[Disc] total=%d inst=%zu spr=%zu\n", n, instances_.size(), overlay_sprites_.size());
        for (const auto& q : instances_) {
            if (q.shape_type >= 0.0f) continue;                 // 只看砖（负 shape）
            double dd = static_cast<double>(q.in_rot_rad) - static_cast<double>(q.rot_rad);
            while (dd < 0.0) dd += 6.283185307179586;
            double ang = (dd > 3.141592653589793) ? (6.283185307179586 - dd) : dd;
            std::fprintf(stderr, "[Tile] pos=(%.3f,%.3f) code=%.0f cr=%.3f hw=%.3f hh=%.3f a0=%.1f a1=%.1f ang=%.1f\n",
                         q.x, q.y, -static_cast<double>(q.shape_type), q.corner_r, q.half_w, q.half_h,
                         q.rot_rad * 57.2957795, q.in_rot_rad * 57.2957795, ang * 57.2957795);
        }
        int m = 0;
        for (const auto& s : overlay_sprites_) {
            if (s.half_w > 0.2f) {
                std::fprintf(stderr, "[Spr] #%d slot=%d pos=(%.3f,%.3f) hw=%.3f a=%.2f bm=%d\n",
                             m++, s.slot, s.x, s.y, s.half_w, s.a, static_cast<int>(s.blend_mode));
                if (m >= 10) break;
            }
        }
    }
}

// build_hud_insts —— 旧 render.inl 3471-4145
