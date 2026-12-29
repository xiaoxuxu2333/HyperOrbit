// render_tiles.inl — 轨道砖面几何与实例录制的落地点。
void D3D12Renderer::build_tiles(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud) {
    auto& BLK_SUB = c.BLK_SUB;
    auto& BLK_SZ = c.BLK_SZ;
    auto& N = c.N;
    auto& aspect = c.aspect;
    auto& blocks_ok = c.blocks_ok;
    auto& budget_blocked = c.budget_blocked;
    auto& cache_parts = c.cache_parts;
    auto& cache_pending = c.cache_pending;
    auto& cache_slot_cnt = c.cache_slot_cnt;
    auto& cache_slot_end = c.cache_slot_end;
    auto& cache_slot_phys = c.cache_slot_phys;
    auto& cache_total = c.cache_total;
    auto& cache_used = c.cache_used;
    auto& cam_x = c.cam_x;
    auto& cam_y = c.cam_y;
    auto& cull_hx = c.cull_hx;
    auto& cull_hy = c.cull_hy;
    auto& dbg_est = c.dbg_est;
    auto& end = c.end;
    auto& frame_idx = c.frame_idx;
    auto& inst_before = c.inst_before;
    auto& n_tiles = c.n_tiles;
    auto& nblk = c.nblk;
    auto& overview_on = c.overview_on;
    auto& path_order_ok = c.path_order_ok;
    auto& prof = c.prof;
    auto& px_per_unit = c.px_per_unit;
    auto& start = c.start;
    auto& t_scan = c.t_scan;
    auto& t_sort = c.t_sort;
    auto& tex_mode = c.tex_mode;
    auto& tile_base = c.tile_base;
    auto& tile_budget = c.tile_budget;
    auto& tile_cnt = c.tile_cnt;
    auto& tile_cum = c.tile_cum;
    auto& tile_direct = c.tile_direct;
    auto& tile_extra = c.tile_extra;
    auto& tile_parts_used = c.tile_parts_used;
    auto& tile_phys = c.tile_phys;
    auto& tile_phys_end = c.tile_phys_end;
    auto& tile_span = c.tile_span;
    auto& tiles_off = c.tiles_off;
    auto& g_lit_glow_draws = c.g_lit_glow_draws;
    auto& g_lit_glow_mu = c.g_lit_glow_mu;

c.tile_budget = inst_cap_ - 6144;
        // 不再按缩放压缩预算：缩得很远时砖只有零点几像素，一旦压到 4000 块，
        // 屏幕上看过去就"根本没有砖"了（用户反馈的核心问题）。宁可多烧几毫秒。
c.inst_before = instances_.size();
        tile_base = inst_before;
        const bool tile_vfx_active = !(vfx_.active_moves.empty() && vfx_.active_recolors.empty()) || vfx_.has_settled_tile_moves;
    if (EngineConfig::get().raw("HYPERORBIT_DECODBG") && frame_idx < 2) {
        std::fprintf(stderr, "[Rc] n=%zu\n", vfx_.active_recolors.size());
        int k = 0;
        for (const auto& rc : vfx_.active_recolors) {
            if (k++ > 12) break;
            std::fprintf(stderr, "[Rc] floor=%d..%d style=%d hascol=%d col=%08x t=%.2f\n",
                         rc.start_floor, rc.end_floor, static_cast<int>(rc.style),
                         static_cast<int>(rc.has_color), rc.color, rc.t);
        }
    }
        const bool icons_on = (px_per_unit >= 9.0);
        // 砖很小的时候（ppu<4，一块砖就一两个像素）不画投影：0.03 单位的偏移、12% 的放大
        // 在这个尺度上完全是亚像素，画了看不见，却让每块砖多占一个实例
        // —— 视口里几十万块砖时，正是这一层把实例预算吃光、导致屏幕剩下半张黑。
        const bool tile_lod_simple = (px_per_unit < 4.0);
        static const bool icon_on_top = EngineConfig::get().raw("HYPERORBIT_ICONTOP") != nullptr;
        // 砖块是否按谱面顺序发射（决定事件图标能不能有真正的“前后遮挡”关系）
c.path_order_ok = true;
        // 预算真的顶到、并且还有“看得见的砖”没放下时置位（只看被 cull 掉的砖不算数，
        // 否则正好铺满的情况会被误判成“超预算”，图标的谱面顺序遮挡就白白丢了）
c.budget_blocked = false;
        // 中旋砖的实例先攒在这里，等所有普通砖发完再追加：旧几何下中旋砖和相邻砖
        // 落在同一个格位上，如果按谱面顺序发就会被后面同位置的砖整块盖掉。
// 无初值字段（原局部未初始化）: mid_defer

        // Glow/Blink/Switch 的色波只取决于 seq = idx % pulseLen 和当前时间，与砖本身无关。
        // 每帧预先把 seq→k 算成一张小表（EX4096 pulseLen=50，就 50 次 cos），逐砖只做一次 lerp，
        // 省掉每块砖一次 cos + fmod（67 万砖/帧时这是实打实的开销）。
        const double wall_sec = hud.eff_wall_sec();
        auto pos_fmod = [](double x, double m) {
            const double r = std::fmod(x, m);
            return (r < 0.0) ? (r + m) : r;
        };
        const uint8_t ct_mode = chart.settings.track_color_type;
        const bool color_wave = (ct_mode == 2 || ct_mode == 3 || ct_mode == 4);
        double wave_anim = chart.settings.track_anim_dur;
        if (!(wave_anim > 1e-4)) wave_anim = 1.0;
        double wave_pl = chart.settings.track_pulse_len;
        if (!(wave_pl >= 1.0)) wave_pl = 1.0;
        std::vector<double> wave_k;
        bool wave_lut = false;
        size_t wave_n = 1;
        if (color_wave && wave_pl <= 4096.0 && wave_pl == std::floor(wave_pl)) {
            const size_t nseq = static_cast<size_t>(wave_pl);
            wave_n = nseq;
            wave_k.resize(nseq);
            for (size_t s = 0; s < nseq; ++s) {
                double off = 0.0;
                if (chart.settings.track_pulse_type == 1)      off = (1.0 - static_cast<double>(s) / wave_pl) * wave_anim;
                else if (chart.settings.track_pulse_type == 2) off = (static_cast<double>(s) / wave_pl) * wave_anim;
                const double num = wall_sec + off;
                if (ct_mode == 2)      wave_k[s] = (1.0 - std::cos(2.0 * PI * (num / wave_anim))) * 0.5;
                else if (ct_mode == 3) wave_k[s] = pos_fmod(num, wave_anim) / wave_anim;
                else                   wave_k[s] = (pos_fmod(num, wave_anim) < wave_anim * 0.5) ? 0.0 : 1.0;
            }
            wave_lut = true;
        }
        float wave_c2[4]{};
        unpack_rgba(chart.settings.sec_track_color, wave_c2);

        // 色波能不能用“颜色表”替砖块存色：必须满足
        //   ① pulseLength 是整数（seq = idx % P 是离散的，才能只算 P 个颜色）
        //   ② 全谱所有砖的 trackColor 一致（有 ColorTrack 事件时每块砖底色都不同）
        // 满足时，砖实例里只留几何+透明度，RGB 每帧由这张 P 条的表给出 —— 画面上逐字节等价，
        // 因为表里的值就是用原来那段 CPU 公式算出来的同一批 float。
        bool lut_color_ok = false;
        // 有 ChangeTrack 段时每块砖的颜色都可能不同，色波查找表那套前提不成立。
        const bool seg_mode_early = !chart.color_segs.empty();
        static const bool lut_off = EngineConfig::get().raw("HYPERORBIT_LUT_OFF") != nullptr;
        static const bool tc_nolut = EngineConfig::get().raw("HYPERORBIT_TC_NOLUT") != nullptr;   // 诊断：缓存保留、颜色用静态色
        // 诊断开关：缓存路径用“烘焙好的静态实例色”而不是查找表（几何/槽位不变）
        static const bool tc_bake = EngineConfig::get().raw("HYPERORBIT_TC_BAKE") != nullptr;
        if (color_wave && wave_lut && !lut_off && !tc_nolut) {
            const void* tbase = chart.tiles.data();
            if (tile_color_uniform_ptr_ != tbase || tile_color_uniform_chart_ != chart.tiles.size()) {
                bool uni = true;
                uint32_t first = chart.tiles.empty() ? 0u : chart.tiles[0].track_color;
                for (size_t i = 1; i < chart.tiles.size(); ++i) {
                    if (chart.tiles[i].track_color != first) { uni = false; break; }
                }
                tile_color_uniform_ = uni;
                tile_uniform_color_ = first;
                tile_color_uniform_ptr_ = tbase;
                tile_color_uniform_chart_ = chart.tiles.size();
            }
            lut_color_ok = !seg_mode_early && tile_color_uniform_ && wave_n > 0 && wave_n <= 4096;
            if (lut_color_ok) lut_color_ok = ensure_color_lut(wave_n);
        }
        lut_len_ = (lut_color_ok && !tc_bake) ? wave_n : 0;
        if (lut_color_ok) {
            // 每帧只算 P 个颜色（EX4096 = 50 个），公式与逐砖那段完全一致。
            float c1[4]{};
            unpack_rgba(tile_uniform_color_, c1);
            float* dst = col_lut_mapped_ + static_cast<size_t>(frame_idx) * col_lut_cap_ * 4;
            auto q = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
            for (size_t s = 0; s < wave_n; ++s) {
                const float k = static_cast<float>(wave_k[s]);
                const float lr = c1[0] + (wave_c2[0] - c1[0]) * k;
                const float lg = c1[1] + (wave_c2[1] - c1[1]) * k;
                const float lb = c1[2] + (wave_c2[2] - c1[2]) * k;
                dst[s * 4 + 0] = kByteToUnit.v[q(lr)];
                dst[s * 4 + 1] = kByteToUnit.v[q(lg)];
                dst[s * 4 + 2] = kByteToUnit.v[q(lb)];
                dst[s * 4 + 3] = 1.0f;
            }
        }

        // 砖块实例的输出目标：可以是普通向量（单线程/中旋延迟），
        // 也可以直接写进这一帧那块 GPU 映射内存（并行发射时，省掉事后 23MB 的整段拷贝）。
        struct OutBuf {
            std::vector<InstanceData>* v = nullptr;   // 向量模式
            InstanceData* p = nullptr;                // 直写模式：下一个写入位置
            InstanceData* e = nullptr;                // 直写模式：预留区末尾（防御越界）
            size_t n = 0;                             // 直写模式已写条数
            void push_back(const InstanceData& d) {
                if (v) { v->push_back(d); return; }
                // 直写目标是 64 字节对齐的显卡映射内存：逐字段赋值会变成 16 条 4B store，
                // 改成一次整块拷贝（编译器会出 2~4 条宽 store），少掉四分之三的 store 指令。
                if (p < e) { std::memcpy(p, &d, sizeof(InstanceData)); ++p; ++n; }
            }
            size_t size() const { return v ? v->size() : n; }
        };

        // 每次调用都读一遍函数内 static 会触发 guard 变量检查（几十万砖/帧就是上百万次），
        // 这些开关一帧只读一次就够了，提到发射函数外面。
        const bool hide_midspin = EngineConfig::get().raw("HYPERORBIT_MIDSPIN_OFF") != nullptr;
        // 预取距离（单位=块）：砖数组里逆序遍历，硬件预取器不吃这一套，全靠手动。
        const int pf_dist = [] {
            const char* e = EngineConfig::get().raw("HYPERORBIT_PF");
            return e ? std::atoi(e) : 8;
        }();
c.n_tiles = chart.tiles.size();
        // ChangeTrack 的 trackTexture：谱面里只要有一段换了砖面贴图，就走"逐砖记贴图 run"
        // 这条路（这类谱都很小）：退到单线程发射 + 每段一次 draw，绝不去动砖海那条
        // 并行直写 / 常驻缓存管线 —— 那边一个字节都不能变。
        tex_mode = !chart.track_textures.empty() && !EngineConfig::get().raw("HYPERORBIT_NOTEX");
        if (tex_mode) tex_runs_.clear();
        // 换谱后的第一帧就把紧凑剔除数组建好（0.5s，属于加载期）。
        // 放到"缩远那一刻"再建，会正好在玩到一半时卡一下。
        if (tc_compact_ptr_ != static_cast<const void*>(chart.tiles.data()) || tc_compact_n_ != n_tiles) {
            ensure_compact_tiles(chart);
        }

        // ---------- 原版砖块出现/消失动画（AnimateTrack）----------
        // 对应 ffxFloorAppearPlus / ffxFloorDisappearPlus：每块砖按"自己距事件多少拍"
        // 起算，出现动画在 entryTime - beatsAhead*事件拍长 开始跑一场 min(半拍, 0.5s)，
        // 消失动画在 nextfloor.entryTime + beatsBehind*事件拍长 开始。缓动也照抄：
        // 透明度补间走 DOTween 默认 Linear，缩放默认 OutQuad，位移/旋转显式 OutSine。
        const bool anim_on = !chart.anim_segs.empty() && track_anim_on_ &&
            EngineConfig::get().raw("HYPERORBIT_NOANIM") == nullptr;   // 调试/性能对照：关掉动画（环境变量优先）
        // 预剔除的放宽量：动画里会产生位移的只有 Assemble/Scatter(4~8 格)、Drop/Rise(8 格)、
        // Extend/Retract(位移=到相邻砖的距离，无上限)。只要谱面里有 Extend/Retract 就整体关掉预剔除；
        // 否则按 8 格放宽，再叠上 MoveTrack 的位移（和块级 blk_pad 同一套算法）。
        static const bool pc_forced_off = EngineConfig::get().raw("HYPERORBIT_NOPRECULL") != nullptr;
        // 发射成本分级探针：0=全量，1=跑到精确剔除就返回，2=跑到预剔除就返回。
        // 只用于定位 "取数 / 剔除 / 配色与填充" 三段的占比，不影响默认行为。
        static const int emit_probe = [] {
            if (const char* e = EngineConfig::get().raw("HYPERORBIT_EMITPROBE")) return std::atoi(e);
            return EngineConfig::get().raw("HYPERORBIT_EMITCULLONLY") ? 1 : 0;
        }();
        double pc_anim_pad = 0.0;
        bool pc_anim_ok = true;
        bool has_disp_reorder = false;
        for (const auto& s : chart.anim_segs) {
            const uint8_t ta = s.type_appear, td = s.type_disp;
            if (ta == 3 || td == 3) { pc_anim_ok = false; break; }
            if (ta == 1 || ta == 2 || ta == 7 || ta == 8 || td == 1 || td == 2) pc_anim_pad = 8.0;
        }
        for (const auto& s : chart.anim_segs) {
            if (s.type_disp == 1 || s.type_disp == 2 || s.type_disp == 3) { has_disp_reorder = true; break; }
        }
        double pc_move_pad = vfx_.has_settled_tile_moves ? vfx_.settled_move_max_pad : 0.0;
        if (pc_anim_ok && tile_vfx_active) {
            for (const auto& mv : vfx_.active_moves) {
                pc_move_pad = std::max(pc_move_pad, std::hypot(static_cast<double>(mv.dx), static_cast<double>(mv.dy)) * std::max(1.0, static_cast<double>(std::abs(mv.t))));
            }
        }
        double pc_pad = pc_anim_pad + pc_move_pad;
        const bool pc_on = pc_anim_ok && !pc_forced_off;
        const double pc_hx = cull_hx + pc_pad;
        const double pc_hy = cull_hy + pc_pad;

        const int64_t anim_now_ns = static_cast<int64_t>(hud.time_sec * 1e9);
        // ---------- 原版砖块发光层（topGlow / bottomGlow）----------
        // scrFloor.InstantiateGlow：每块砖挂 topGlow（sortingOrder = 砖 +10，缩放 1.28）
        // 和 bottomGlow（砖 -12）两个 SpriteRenderer；踩中时 LightUp() → hasLit=true
        // 打开两层，颜色纯白，alpha = 0.8 * glowMultiplier（trackGlowIntensity/100），
        // 再被砖自身 alpha 夹一次（SetToRandomColor L1484-1520）。
        // 我们只在近景 LOD 画（远景 ppu<4 时视口里几十万块砖，多两层实例会直接翻倍，
        // 而远景本来就分不清发光），所以 far LOD 的像素和以前逐字节一致。
        static const bool glow_env_off = EngineConfig::get().raw("HYPERORBIT_NOGLOW") != nullptr;
        float glow_gain = static_cast<float>(chart.settings.track_glow_intensity / 100.0);
        if (!(glow_gain > 0.0f)) glow_gain = 0.0f;
        const bool glow_on = !glow_env_off && glow_gain > 0.0f &&
                             builtin_sprites_[BS_GLOW].res != nullptr;
        // 调参用：HYPERORBIT_GLOW_SIZE / HYPERORBIT_GLOW_ALPHA（一帧读一次）
        // SRC: scrFloor.cs L478 `topGlow.transform.ScaleXY(dontChangeMySprite ? 0.32f : 1.28f)`
        //      ⇒ 发光 sprite 是 1.28 砖宽，半边长 = 0.64 砖
        //      L1342 `topGlow.color = (1,1,1, opacity * glowMultiplier * 0.8f)` ⇒ alpha = 0.8*glowMult*opacity
        //      L654/L1226 topGlow 对**每一块砖**都是 active 的（不是只对踩过的砖）
        static const float glow_size_env = [] {
            const char* e = EngineConfig::get().raw("HYPERORBIT_GLOW_SIZE");
            // 6.261：默认值从 0.64 改成 1.6385（半边长，世界单位，砖间距=1）。
            //   证据：原版发光用的是 `light_white` 128×128、ppu=50 ⇒ 世界尺寸 128/50=2.56，
            //   再乘 scrFloor.cs L478 的 ScaleXY(1.28) ⇒ 3.277 ⇒ **半边长 1.6385**。
            //   我方旧值 0.64（=1.28 砖宽，拿 bottomglow_E2.png 按 ppu=150 折出来的）小了 2.56×,
            //   这正是 86.750 关 arcade 后 band 全黑（原版 41–84/255 灰场）的原因。
            return e ? static_cast<float>(std::atof(e)) : 1.0923f;
        }();
        static const float glow_alpha_env = [] {
            const char* e = EngineConfig::get().raw("HYPERORBIT_GLOW_ALPHA");
            return e ? static_cast<float>(std::atof(e)) : 1.0f;
        }();
        [[maybe_unused]] const int64_t glow_lit_max = static_cast<int64_t>(ap.cur_tile);
        auto anim_seg_of = [&](size_t idx) -> const AnimSeg* {
            if (chart.anim_segs.empty()) return nullptr;
            auto it = std::upper_bound(chart.anim_segs.begin(), chart.anim_segs.end(), idx,
                                       [](size_t v, const AnimSeg& s) {
                                           return v < static_cast<size_t>(s.first);
                                       });
            if (it == chart.anim_segs.begin()) return nullptr;
            --it;
            if (static_cast<int32_t>(idx) > it->last) return nullptr;
            return &*it;
        };
        auto ease_out_sine = [](double u) { return std::sin(u * (PI * 0.5)); };
        auto ease_out_quad = [](double u) { return 1.0 - (1.0 - u) * (1.0 - u); };
        // 原版 Assemble/Scatter 用 UnityEngine.Random 摇偏移，这里换成按砖下标的确定性哈希，
        // 保证同一块砖每帧摇出来的数一样（否则会抖成雪花）。
        auto anim_hash01 = [](uint32_t seed, uint32_t salt) {
            uint32_t h = (seed * 2654435761u) ^ (salt + 0x9E3779B9u);
            h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; h ^= h >> 16;
            return static_cast<double>(h) * (1.0 / 4294967296.0);
        };
        // 直接改 tx/ty/sc/a/drot；返回 false 表示这块砖这一帧不该画
        // own_w：6.554 —— 本砖已被 MoveTrack 接管时的剩余权重（1-u），<0 表示没有 MoveTrack 落过这块砖。
        //   原版 MoveTrack 起跑即对同一 transform 的 position 挂新 tween 并 Kill(complete:true)
        //   （ffxMoveFloorPlus.cs:98-148），先前 AnimateTrack 的位移被"补到终点后当作新 tween 起点"吃掉，
        //   所以这里把位移算到 u=1（完整量），再乘以 (1-u_move)：起跑瞬间权重 1、位移等于完整散开量，
        //   随 MoveTrack 推进线性归零 —— 砖最后落在 MoveTrack 的绝对目标上，不会永久带着散开偏移。
        auto apply_tile_anim = [&](size_t idx, double& x, double& y, float& sc, float& a,
                                   double& drot, double own_w, int* disp_ord_mode = nullptr) -> bool {
            const AnimSeg* s = anim_seg_of(idx);
            if (!s) return true;
            const Tile& t = chart.tiles[idx];
            // 发射是按砖号连续走的，同一段的连续砖几乎总是同段同 BPM。这三个量只依赖
            // (段, bpm)，每砖重算要多付一次 double 除法和几次 min/比较；缓存命中与未命中
            // 走的是同一套公式、只做精确相等校验，数值完全相同（像素不变）。
            static thread_local const AnimSeg* ca_seg = nullptr;
            static thread_local double ca_bpm = 0.0;
            static thread_local double ca_beat_i = 0.0, ca_beat_ev = 0.0, ca_dur_norm = 0.0;
            if (s != ca_seg || t.bpm != ca_bpm) {
                const double abs_bpm = std::abs(t.bpm);
                // 6.640：这里比的是真实时间（t.t_ns / anim_now_ns），拍长必须含 pitch。
                //   旧式 `60e9/abs_bpm` 少了 pitch ⇒ pitch != 100% 时 appear/disappear 的
                //   lead 与 dur_norm 按 1/pitch 缩放错，而砖时轴与 MoveTrack 时长都含 pitch。
                const double pitch_ev = ho::time::pitch_mul(chart.settings.song_pitch);
                ca_seg = s;
                ca_bpm = t.bpm;
                ca_beat_i = (abs_bpm > 1e-6) ? ho::time::beat_ns(abs_bpm, pitch_ev)
                                             : static_cast<double>(s->beat_ev_ns);
                ca_beat_ev = (s->beat_ev_ns > 0) ? static_cast<double>(s->beat_ev_ns)
                                                 : (ca_beat_i > 0.0 ? ca_beat_i : 1.0);
                ca_dur_norm = std::min(0.5 * ca_beat_i, 5e8);
            }
            [[maybe_unused]] const double beat_i = ca_beat_i;
            const double beat_ev = ca_beat_ev;
            const double dur_norm = ca_dur_norm;
            const double now = static_cast<double>(anim_now_ns);
            // 6.539 动画位移的量纲：原版 Assemble ±4/±8、Assemble_Far ±8、Drop/Rise ±8、Scatter ±4/±8
            //   全是直接加在 floor.transform.position 上的 **Unity 世界单位**
            //   （ffxFloorAppearPlus.cs:144-170、ffxFloorDisappearPlus.cs:57-68）。
            //   而这里的 x/y 是 HO 砖距单位：1 HO = tileSize = baseFloorDimensions.x*2（Long 默认 1.5）
            //   （scrFloor.cs:19 + scrController.cs:379，对映 render_world.inl:281 kUnitScale）。
            //   ⇒ 世界单位的位移必须 ÷tileSize 才能当 HO 用。
            // 6.702：原来这里写死 1.5，Short(1.0)/Custom 谱上散开/落下距离就差了 tileSize 倍。
            const double kWorldToHO = 1.0 / static_cast<double>(
                (chart.settings.tile_size > 1e-3f) ? chart.settings.tile_size : 1.5f);

            if (s->type_appear != 0) {
                const bool heavy = (s->type_appear == 7 || s->type_appear == 8); // Drop / Rise
                const double lead = (heavy ? 2.0 : 1.0) * static_cast<double>(s->beats_ahead) * beat_ev;
                const double startA = std::max(static_cast<double>(t.t_ns) - lead, 0.0);
                const double durA = heavy ? static_cast<double>(s->beats_ahead) * beat_ev : dur_norm;
                double u = (durA > 0.0) ? (now - startA) / durA : 1.0;
                u = std::clamp(u, 0.0, 1.0);
                if (u < 1.0) {
                    switch (s->type_appear) {
                    case 6:   // Fade：TweenOpacity(1f, duration) → DOTween 默认 Linear
                        a *= static_cast<float>(u);
                        break;
                    case 4:   // Grow：DOScale(Vector3.one, duration) → 默认 OutQuad
                        sc *= static_cast<float>(ease_out_quad(u));
                        break;
                    case 5: { // Grow_Spin：缩放 OutQuad + 旋转 OutSine 到 0
                        const double e = ease_out_sine(u);
                        sc *= static_cast<float>(ease_out_quad(u));
                        drot += -180.0 * (1.0 - e);
                        break;
                    }
                    case 3: { // Extend：起点=上一块位置、缩放 0，OutSine 长到本体
                        const double e = ease_out_sine(u);
                        const size_t p = (idx > 0) ? (idx - 1) : idx;
                        sc *= static_cast<float>(e);
                        x += (t.x - chart.tiles[p].x) * (e - 1.0);
                        y += (t.y - chart.tiles[p].y) * (e - 1.0);
                        break;
                    }
                    case 1:   // Assemble
                    case 2: { // Assemble_Far
                        const double e = ease_out_sine(u);
                        const double r = ((s->type_appear == 1) ? 4.0 : 8.0) * kWorldToHO;
                        const uint32_t k = static_cast<uint32_t>(idx);
                        x += (anim_hash01(k, 11u) * 2.0 - 1.0) * r * (1.0 - e);
                        y += (anim_hash01(k, 23u) * 2.0 - 1.0) * r * (1.0 - e);
                        drot += (anim_hash01(k, 37u) * 2.0 - 1.0) * 75.0 * (1.0 - e);
                        break;
                    }
                    case 7:   // Drop：从上方 8 世界单位（=5.33 格）落下
                    case 8: { // Rise：从下方 8 世界单位升起
                        const double dir = ((s->type_appear == 7) ? 8.0 : -8.0) * kWorldToHO;
                        sc *= static_cast<float>(ease_out_quad(std::min(u * 8.0, 1.0))); // duration/8
                        y += dir * (1.0 - u);                                            // DOMove Linear
                        break;
                    }
                    default: break;
                    }
                }
            }
            if (s->type_disp != 0) {
                const size_t nb = idx + 1;
                if (nb < chart.tiles.size()) {
                    const double startD = static_cast<double>(chart.tiles[nb].t_ns) +
                                          static_cast<double>(s->beats_behind) * beat_ev;
                    // 6.555：窗口在开播前（t<=0）就整段结束时，原版不留任何痕迹 —— N_intro 的
                    // AnimateTrack(Scatter, beatsBehind:-100) 因此整体不生效（真值 675 帧里 tile0..6
                    // rota≡0、位置全在基准格；仅 MoveTrack 把它们推走）。若照旧套 u=1 的终态，
                    // 没被 MoveTrack 接管的砖会永久停在 ±4 格的散开位相上（6.554 残留的两块游离砖）。
                    if (startD + dur_norm > 0.0) {
                    if (disp_ord_mode && now >= startD) {
                        if (s->type_disp == 1 || s->type_disp == 2) *disp_ord_mode = 1;
                        else if (s->type_disp == 3) *disp_ord_mode = 2;
                    }
                    double u_raw = (dur_norm > 0.0) ? (now - startD) / dur_norm : 1.0;
                    u_raw = std::clamp(u_raw, 0.0, 1.0);
                    const bool owned = (own_w >= 0.0);
                    const double w = owned ? std::clamp(own_w, 0.0, 1.0) : 1.0;
                    if (s->type_disp == 6) {
                        if (u_raw > 0.0) a *= static_cast<float>(1.0 - u_raw);
                    } else if (s->type_disp == 4) {
                        if (u_raw > 0.0) sc *= static_cast<float>(1.0 - ease_out_quad(u_raw));
                    } else if (s->type_disp == 5) {
                        if (u_raw > 0.0) {
                            sc *= static_cast<float>(1.0 - ease_out_quad(u_raw));
                            drot += -180.0 * ease_out_sine(u_raw);
                        }
                    } else {
                        const double u = owned ? 1.0 : u_raw; // Kill(complete:true)：位移先补到终点值
                        if (u > 0.0 && w > 0.0) {
                            switch (s->type_disp) {
                            case 3: { // Retract：收进下一块
                                const double eu = ease_out_sine(u);
                                sc *= static_cast<float>(1.0 - eu);
                                x += (chart.tiles[nb].x - t.x) * eu * w;
                                y += (chart.tiles[nb].y - t.y) * eu * w;
                                break;
                            }
                            case 1:   // Scatter
                            case 2: { // Scatter_Far
                                const double e = ease_out_sine(u) * w;
                                const double r = ((s->type_disp == 1) ? 4.0 : 8.0) * kWorldToHO;
                                const uint32_t k = static_cast<uint32_t>(idx);
                                x += (anim_hash01(k, 41u) * 2.0 - 1.0) * r * e;
                                y += (anim_hash01(k, 53u) * 2.0 - 1.0) * r * e;
                                drot += (anim_hash01(k, 67u) * 2.0 - 1.0) * 75.0 * e;
                                break;
                            }
                            default: break;
                            }
                        }
                    }
                    }
                }
            }
            return true;
        };

        // ---------- Fade 时间窗裁剪 ----------
        // 谱面把 trackAnimation/trackDisappearAnimation 设成 Fade 时，一块砖是否可见只取决于
        // "它的时间 vs 当前时间"，而且砖按时间升序存放 —— 可见集合是一条连续索引区间
        // （前半段已淡出、后半段还没淡入、中间才是真的看得见的那批）。
        // 实测 EX4096 一帧视口内 502,005 块候选砖只有 122,615 块 alpha>0，其余 379,390 块
        // 照样要走完取数+MoveTrack+动画三条路，占了发射用时的大头。
        // 这里先粗扫找边、再二分收边，判据直接用 apply_tile_anim 算出来的真实 alpha（不复制公式），
        // 最后 64 点抽样自检：区间外若还有可见砖，就整体放弃裁剪，行为回退到改动前。
        size_t vis_lo = 0, vis_hi = chart.tiles.size();
        static const bool vis_win_off = EngineConfig::get().raw("HYPERORBIT_NOVISWIN") != nullptr;
        bool vis_win_ok = false;
        bool only_fade = false;
        if (!vis_win_off && anim_on && !chart.tiles.empty()) {
            only_fade = true;
            for (const auto& s2 : chart.anim_segs) {
                if (!((s2.type_appear == 0 || s2.type_appear == 6) &&
                      (s2.type_disp == 0 || s2.type_disp == 6))) { only_fade = false; break; }
            }
            if (only_fade) {
                auto tile_visible = [&](size_t i) -> bool {
                    double x = chart.tiles[i].x, y = chart.tiles[i].y, dr = 0.0;
                    float s3 = chart.tiles[i].scale, a3 = chart.tiles[i].opacity;
                    float own_w = -1.0f;
                    if (tile_vfx_active && static_cast<int32_t>(i) >= vfx_.move_min_floor &&
                        static_cast<int32_t>(i) <= vfx_.move_max_floor) {
                        uint32_t dc = chart.tiles[i].track_color;
                        uint8_t ds = chart.tiles[i].track_style;
                        // 6.694：这里以前把 `dbg_now_ns` 传成 0 ⇒ 预剔除的"这砖现在可见吗"按 t=0 判定，
                        //   凡是靠出现/消失动画决定可见性的砖都被当成"动画还没开始"：真实谱里会漏剔
                        //   （多发）或错剔（少发）。同一函数的发射路径（:771）一直传的是 anim_now_ns。
                        apply_tile_vfx(vfx_, static_cast<int32_t>(i), x, y, s3, a3, dc, ds,
                                       nullptr, nullptr, nullptr, nullptr, anim_now_ns, &own_w);
                    }
                    apply_tile_anim(i, x, y, s3, a3, dr, static_cast<double>(own_w));
                    return s3 > 0.001f && a3 > 0.001f;
                };
                const size_t n_t = chart.tiles.size();
                size_t seed = std::min(static_cast<size_t>(ap.cur_tile), n_t - 1);
                if (!tile_visible(seed)) {
                    if (seed + 1 < n_t && tile_visible(seed + 1)) ++seed;
                    else if (seed > 0 && tile_visible(seed - 1)) --seed;
                    else seed = n_t;
                }
                if (seed < n_t) {
                    // 指数步进 + 二分收边（从当前砖出发，几十次探测取代全谱 4096 次 DRAM miss）
                    size_t lo = 0, hi_b = seed;
                    size_t step_l = 1;
                    while (seed > step_l) {
                        const size_t p = seed - step_l;
                        if (!tile_visible(p)) { lo = p + 1; break; }
                        hi_b = p;
                        step_l <<= 1;
                    }
                    if (lo == 0 && hi_b > 0 && tile_visible(0)) {
                        lo = 0; hi_b = 0;
                    }
                    while (lo < hi_b) {
                        const size_t m = lo + (hi_b - lo) / 2;
                        if (tile_visible(m)) hi_b = m; else lo = m + 1;
                    }
                    const size_t vis_first = lo;

                    size_t lo2 = seed, hi2 = n_t - 1;
                    size_t step_r = 1;
                    while (seed + step_r < n_t) {
                        const size_t p = seed + step_r;
                        if (!tile_visible(p)) { hi2 = p - 1; break; }
                        lo2 = p;
                        step_r <<= 1;
                    }
                    if (hi2 == n_t - 1 && lo2 < n_t - 1 && tile_visible(n_t - 1)) {
                        lo2 = n_t - 1; hi2 = n_t - 1;
                    }
                    while (lo2 < hi2) {
                        const size_t m = lo2 + (hi2 - lo2 + 1) / 2;
                        if (tile_visible(m)) lo2 = m; else hi2 = m - 1;
                    }
                    const size_t vis_last = lo2;
                    bool bad = vis_last < vis_first;
                    if (chart.anim_segs.size() != 1 || tile_vfx_active) {
                        for (int k = 0; k < 64 && !bad; ++k) {  // 多段或 MoveTrack 时保留 64 点自检
                            const size_t i = std::min(n_t - 1, (n_t / 64 + 1) * static_cast<size_t>(k));
                            if (!tile_visible(i)) continue;
                            if (i < vis_first || i > vis_last) bad = true;
                        }
                    }
                    if (!bad) { vis_win_ok = true; vis_lo = vis_first; vis_hi = vis_last + 1; }
                } else {
                    const size_t step = std::max<size_t>(1, n_t / 4096);
                    size_t coarse_first = n_t, coarse_last = n_t;
                    for (size_t i = 0; i < n_t; i += step) {
                        if (tile_visible(i)) { coarse_first = i; break; }
                    }
                    for (size_t i = (n_t > 1 ? ((n_t - 1) / step) * step : 0); ; i -= step) {
                        if (tile_visible(i)) { coarse_last = i; break; }
                        if (i == 0) break;
                    }
                    if (coarse_first < n_t) {
                        size_t lo = (coarse_first >= step) ? (coarse_first - step) : 0;
                        size_t hi_b = std::min(n_t - 1, coarse_first);
                        while (lo < hi_b) {                     // 首个可见
                            const size_t m = (lo + hi_b) / 2;
                            if (tile_visible(m)) hi_b = m; else lo = m + 1;
                        }
                        const size_t vis_first = lo;
                        size_t lo2 = coarse_last;
                        size_t hi2 = std::min(n_t - 1, coarse_last + step);
                        while (lo2 < hi2) {                     // 末个可见
                            const size_t m = (lo2 + hi2 + 1) / 2;
                            if (tile_visible(m)) lo2 = m; else hi2 = m - 1;
                        }
                        const size_t vis_last = lo2;
                        bool bad = vis_last < vis_first;
                        for (int k = 0; k < 64 && !bad; ++k) {  // 自检
                            const size_t i = std::min(n_t - 1, (n_t / 64 + 1) * static_cast<size_t>(k));
                            if (!tile_visible(i)) continue;
                            if (i < vis_first || i > vis_last) bad = true;
                        }
                        if (!bad) { vis_win_ok = true; vis_lo = vis_first; vis_hi = vis_last + 1; }
                    }
                }
                // 粗扫一块可见砖都没找到：可能是"整屏确实都淡出了"，也可能只是取样没扫到。
                // 这两种情况从判据上分不开，所以这里不裁 —— 宁可多画，不能整屏黑。
            }
        }

        // ---------- 原版 ChangeTrack：逐段换色 ----------
        // scnGame L608-624 把整组 trackColor* 状态换掉并一直延续下去（ffxChangeTrack.PrepFloor），
        // 每块砖用"自己那一段"的 color1/color2/type/pulse/pulseLength/animDuration 算颜色。
        // 公式和上面全局色波完全同源（scrFloor.ColorFloor / scrFloor.Update L1244-1256），
        // 只是参数从 settings 换成段里的值。没有 ChangeTrack 的谱 color_segs 是空的，
        // 这里全部走不进去，画面逐字节不变。
        const bool seg_mode = !chart.color_segs.empty();
        // 6.646：签名补了饱和度 s。原版 Rainbow 走 Color.HSVToRGB(hue, S, V)，S/V 来自
        //   floorRenderer.color（= ColorFloor 设进去的 color1，见 scrFloor.cs:1260-1261），
        //   所以灰阶 color1 的 Rainbow 应当是"灰到白"而不是满饱和彩虹。
        auto hsv_to_rgb = [](double h, double s, double v, float out[3]) {
            const double hh = (h - std::floor(h)) * 6.0;
            const int i = static_cast<int>(hh) % 6;
            const double f = hh - std::floor(hh);
            const double p = v * (1.0 - s);
            const double q = v * (1.0 - s * f);
            const double t = v * (1.0 - s * (1.0 - f));
            switch (i) {
                case 0: out[0] = static_cast<float>(v); out[1] = static_cast<float>(t); out[2] = static_cast<float>(p); break;
                case 1: out[0] = static_cast<float>(q); out[1] = static_cast<float>(v); out[2] = static_cast<float>(p); break;
                case 2: out[0] = static_cast<float>(p); out[1] = static_cast<float>(v); out[2] = static_cast<float>(t); break;
                case 3: out[0] = static_cast<float>(p); out[1] = static_cast<float>(q); out[2] = static_cast<float>(v); break;
                case 4: out[0] = static_cast<float>(t); out[1] = static_cast<float>(p); out[2] = static_cast<float>(v); break;
                default: out[0] = static_cast<float>(v); out[1] = static_cast<float>(p); out[2] = static_cast<float>(q); break;
            }
        };
        auto seg_color = [&](const ColorSeg& g, size_t idx, float out[4]) {
            float c1[4]{}, c2[4]{};
            unpack_rgba(g.color1, c1);
            unpack_rgba(g.color2, c2);
            const uint8_t ty = g.type;
            if (ty == 1) {          // Stripes：原版按 (seqID - startOfColorChange) 的奇偶选色
                const int64_t d = static_cast<int64_t>(idx) - static_cast<int64_t>(g.start_of_change);
                const float* src = ((d & 1) != 0) ? c2 : c1;
                out[0] = src[0]; out[1] = src[1]; out[2] = src[2]; out[3] = src[3];
                return;
            }
            if (ty == 5) {          // Rainbow：原版 scrFloor.cs:1257-1262 —— hue = (t+off)/ad % 1，S/V 取 color1
                const double ad = (g.anim_dur > 1e-4f) ? g.anim_dur : 1.0;
                const double pl = (g.pulse_len >= 1.0f) ? g.pulse_len : 1.0;
                const double seq = std::fmod(static_cast<double>(idx), pl);
                double off = 0.0;
                if (g.pulse == 1)      off = (1.0 - seq / pl) * ad;
                else if (g.pulse == 2) off = (seq / pl) * ad;
                // 6.646：原来这里写的是 `idx/pl + time/ad`，既多加了 idx/pl，也漏了 pulse 相位，
                //   原版只有 `num/num2 % 1`，且 num = Time.time + specialTimeOffset。
                const double h = pos_fmod((wall_sec + off) / ad, 1.0);
                const float mx = std::max(c1[0], std::max(c1[1], c1[2]));
                const float mn = std::min(c1[0], std::min(c1[1], c1[2]));
                const double sat = (mx > 1e-6f) ? static_cast<double>((mx - mn) / mx) : 0.0;
                float rgb[3]{};
                hsv_to_rgb(h, sat, static_cast<double>(mx), rgb);
                out[0] = rgb[0]; out[1] = rgb[1]; out[2] = rgb[2]; out[3] = c1[3];
                return;
            }
            if (ty == 2 || ty == 3 || ty == 4) {   // Glow / Blink / Switch
                const double ad = (g.anim_dur > 1e-4f) ? g.anim_dur : 1.0;
                const double pl = (g.pulse_len >= 1.0f) ? g.pulse_len : 1.0;
                const double seq = std::fmod(static_cast<double>(idx), pl);
                double off = 0.0;
                if (g.pulse == 1)      off = (1.0 - seq / pl) * ad;
                else if (g.pulse == 2) off = (seq / pl) * ad;
                const double num = wall_sec + off;
                double k;
                if (ty == 2)      k = (1.0 - std::cos(2.0 * PI * (num / ad))) * 0.5;
                else if (ty == 3) k = pos_fmod(num, ad) / ad;
                else              k = (pos_fmod(num, ad) < ad * 0.5) ? 0.0 : 1.0;
                auto q = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
                const float fk = static_cast<float>(k);
                out[0] = kByteToUnit.v[q(c1[0] + (c2[0] - c1[0]) * fk)];
                out[1] = kByteToUnit.v[q(c1[1] + (c2[1] - c1[1]) * fk)];
                out[2] = kByteToUnit.v[q(c1[2] + (c2[2] - c1[2]) * fk)];
                out[3] = c1[3];
                return;
            }
            if (ty == 6) {   // Volume（scrFloor.cs:1273-1286：vTrackerFloat.output 插值）
                // 6.646：这里原来写的是 `ty == 5`，和上面的 Rainbow 撞号，Volume 永远不可达、
                //   一路落到 Solid 拿纯 color1。枚举见 TrackColorType.cs：Single0/Stripes1/Glow2/
                //   Blink3/Switch4/Rainbow5/Volume6。
                const float fv = std::clamp(vfx_.volume_tracker, 0.0f, 1.0f);
                auto q = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
                out[0] = kByteToUnit.v[q(c1[0] + (c2[0] - c1[0]) * fv)];
                out[1] = kByteToUnit.v[q(c1[1] + (c2[1] - c1[1]) * fv)];
                out[2] = kByteToUnit.v[q(c1[2] + (c2[2] - c1[2]) * fv)];
                out[3] = c1[3];
                return;
            }
            out[0] = c1[0]; out[1] = c1[1]; out[2] = c1[2]; out[3] = c1[3];   // Solid
        };

        // 6.698：谱面级 trackColorType 不是 Single 时，原版**每块砖都走一遍 scrFloor.ColorFloor**：
        //   scnGame.cs:318 取 `startOfColorChange = floors[0].seqID`（= 0），:624-643 把 settings 的
        //   color1/color2/type/animDur/pulse/pulseLength 灌进每块砖自己的 ffxChangeTrack，
        //   ffxChangeTrack.PrepFloor（:41-47）再调 ColorFloor。所以谱面级 Stripes/Rainbow/Volume
        //   和事件里的同号类型是**同一套算法、同一个相位基**，这里直接复用 seg_color，
        //   不再对这 3 种类型退化成"取砖底色"。旧代码只覆盖了 Glow/Blink/Switch（color_wave），
        //   谱面级 Stripes 全是单色、Rainbow/Volume 完全没动。
        ColorSeg g_set_seg{};
        g_set_seg.first = 0;
        g_set_seg.start_of_change = 0;                     // floors[0].seqID = 0
        g_set_seg.color1 = chart.settings.track_color;
        g_set_seg.color2 = chart.settings.sec_track_color;
        g_set_seg.anim_dur = static_cast<float>(chart.settings.track_anim_dur);
        g_set_seg.pulse_len = static_cast<float>(chart.settings.track_pulse_len);
        g_set_seg.type = chart.settings.track_color_type;
        g_set_seg.pulse = chart.settings.track_pulse_type;
        g_set_seg.style = static_cast<uint8_t>(chart.settings.track_style);
        g_set_seg.tex_index = chart.settings.track_tex_index;
        g_set_seg.tex_scale = chart.settings.track_tex_scale;
        g_set_seg.glow = static_cast<float>(chart.settings.track_glow_intensity);
        // 逐帧变：Glow/Blink/Switch/Rainbow/Volume；Stripes 不随时间变，但**随砖号奇偶**变
        //   （scrFloor.cs:1271 一类同族公式里 `(seqID - startOfColorChange)` 的奇偶）⇒ 常驻砖缓存
        //   只烘焙 `t.track_color`（= color1，见 buffers.inl:330-335），装不下交替色。6.706：Stripes
        //   也纳入 color_anim，把带 Stripes 的砖挡在静态缓存外（远景 LOD 的平涂只对真静态砖成立）。
        const bool color_anim = (ct_mode == 1 || ct_mode == 2 || ct_mode == 3 || ct_mode == 4 ||
                                 ct_mode == 5 || ct_mode == 6);

        // 提到 emit_tile_core 外部：避免几十万砖/帧重复触发函数内 static guard 检查。
        static int tdbg_lo = -2, tdbg_hi = -2;
        if (tdbg_lo == -2) {
            tdbg_lo = -1; tdbg_hi = -1;
            if (const char* e = EngineConfig::get().raw("HYPERORBIT_TDBG")) {
                int lo = 0, hi = 0;
                if (std::sscanf(e, "%d,%d", &lo, &hi) == 2) { tdbg_lo = lo; tdbg_hi = hi; }
                else { tdbg_lo = 15200; tdbg_hi = 15270; }
            }
        }
        static int dt_lo = -2, dt_hi = -2;
        if (dt_lo == -2) {
            dt_lo = -1; dt_hi = -1;
            if (const char* e = EngineConfig::get().raw("HYPERORBIT_DUMPTILE")) {
                int lo = 0, hi = 0;
                if (std::sscanf(e, "%d,%d", &lo, &hi) == 2) { dt_lo = lo; dt_hi = hi; }
            }
        }
        static const bool litdbg = EngineConfig::get().raw("HYPERORBIT_LITDBG") != nullptr;
        static const float tile_lift = [] {
            const char* e = EngineConfig::get().raw("HYPERORBIT_TILELIFT");
            return e ? static_cast<float>(std::atof(e)) : 0.0f;
        }();
        static const bool cdbg = EngineConfig::get().raw("HYPERORBIT_CDBG") != nullptr;
        static const float glow_std_size = [] {
            const char* e = EngineConfig::get().raw("HYPERORBIT_GLOW_SIZE_STD");
            return e ? static_cast<float>(std::atof(e)) : 1.0923f;
        }();
        static const bool mid_dbg = EngineConfig::get().raw("HYPERORBIT_MIDDBG") != nullptr;
        static const bool kNoTileDraw = EngineConfig::get().raw("HYPERORBIT_NOTILEDRAW") != nullptr;

        // force_gen：只用来"生成某砖的静态实例数据"（上传进常驻缓存），此时跳过
        // 视口剔除/预算/进度高亮——这三样都随相机或时间变，不该写进静态数据里。
        auto emit_tile_core = [&](OutBuf& out, size_t idx, bool force_gen = false, int64_t boost_idx = -1,
                                  bool lut_color = false, int* out_ord = nullptr) {
            // 6.306：这里原来有一道 `if (idx + 1 >= n_tiles) return;`，是 6.305 之前为了藏掉
            //   末尾那块**假的终点砖**（画出来会顶在中旋尖头后面）。6.305 已经把那块删了，
            //   现在 n_tiles-1 就是**真的最后一格角度砖**（= 原版终点门所在那格），
            //   还留着这道判断的话最后一格永远不发射 —— 用户看到的"连终点砖影子都没有"。
            //   几何只用到 t 自己的 x/y/angle_deg，不需要 idx+1，直接放行。
            if (n_tiles == 0) return;
            if (prof && !force_gen && !g_par_worker) g_prof.counters[0]++;
            if (pf_dist > 0 && idx >= static_cast<size_t>(pf_dist)) {
                __builtin_prefetch(&chart.tiles[idx - static_cast<size_t>(pf_dist)], 0, 1);
            }
            const Tile& t = chart.tiles[idx];
            if (!force_gen && !chart.freeroam_regions.empty() && chart.freeroam_region_for(idx) >= 0) return;
            // 中旋砖按原版 scrFloor.SetSpriteFromChar 处理：砖面直接换成 arrMidspin 那张图
            // （就是 midspinWhite.png 这个尖头砖形），不是先画普通砖再叠一层标记。
            // HYPERORBIT_MIDSPIN_OFF=1 可以不画。
            if (t.is_midspin && hide_midspin) return;
            // 预剔除：动画 / MoveTrack 会把砖挪位置，所以真正的剔除必须放在它们之后；
            // 但视口里 80% 的候选砖其实挪多远都进不来，没必要为它们先算一遍动画和配色。
            // 这里用原始坐标 + 一个"动画/MoveTrack 最大位移"放宽量先挡一道，
            // 放宽量算不准时（Extend 这类位移无上限的动画在场）就整体关掉预剔除。
            if (tdbg_lo >= 0 && static_cast<int>(idx) >= tdbg_lo && static_cast<int>(idx) < tdbg_hi) {
                std::fprintf(stderr,
                             "[TileDbg] idx=%zu pos=(%.2f,%.2f) sc=%.4f op=%.4f cam=(%.2f,%.2f) cull=(%.1f,%.1f) pc_on=%d\n",
                             idx, t.x, t.y, static_cast<double>(t.scale), static_cast<double>(t.opacity),
                             cam_x, cam_y, cull_hx, cull_hy, pc_on ? 1 : 0);
            }
            auto dump_inst = [&](const char* kind, const InstanceData& v) {
                if (dt_lo < 0 || static_cast<int>(idx) < dt_lo || static_cast<int>(idx) > dt_hi) return;
                std::fprintf(stderr,
                             "[DumpTile] %s idx=%zu x=%.3f y=%.3f rot=%.1f hw=%.4f hh=%.4f shp=%.0f "
                             "col=%.3f,%.3f,%.3f bd=%.3f,%.3f,%.3f a=%.2f\n",
                             kind, idx, static_cast<double>(v.x), static_cast<double>(v.y),
                             static_cast<double>(v.rot_rad) * (180.0 / PI),
                             static_cast<double>(v.half_w), static_cast<double>(v.half_h),
                             static_cast<double>(v.shape_type),
                             static_cast<double>(v.r), static_cast<double>(v.g), static_cast<double>(v.b),
                             static_cast<double>(v.br), static_cast<double>(v.bg), static_cast<double>(v.bb),
                             static_cast<double>(v.a));
            };
            if (!force_gen && pc_on && t.hold_tiles <= 0.5f &&
                (std::abs(t.x - cam_x) > pc_hx || std::abs(t.y - cam_y) > pc_hy)) return;
            if (emit_probe >= 2) return;   // 探针：只测"取数 + 预剔除"
            double tx = t.x, ty = t.y;
            float sc = t.scale;
            float sc_y = t.scale;
            float a = t.opacity;
            uint32_t tile_col_u32 = t.track_color;
            uint32_t tile_seg = t.color_seg;
            uint8_t tile_style = t.track_style;
            const ColorSeg* cseg = (seg_mode && tile_seg)
                ? &chart.color_segs[static_cast<size_t>(tile_seg - 1)] : nullptr;
            if (cseg) tile_style = cseg->style;
            float tile_glow_gain = glow_gain;
            if (tile_seg > 0 && static_cast<size_t>(tile_seg) <= chart.color_segs.size()) {
                const float g = chart.color_segs[static_cast<size_t>(tile_seg) - 1].glow / 100.0f;
                tile_glow_gain = (g > 0.0f) ? g : 0.0f;
            }
            bool vfx_recolored = false;
            float move_drot = 0.0f;
            float move_own_w = -1.0f;   // 6.554：MoveTrack 接管权重（1-u），<0 = 本砖没有 MoveTrack
            // 6.699：本砖此刻生效的 RecolorTrack trackTexture（0 = 没有事件带贴图，用段/谱面默认）
            // 6.715：scale 初值 0.0f = 本事件未改 scale，独立于 tex_index 门控
            int32_t tile_tex_idx = 0;
            float tile_tex_scale = 0.0f;
            if (tile_vfx_active) {
                if (cseg && static_cast<int32_t>(idx) >= vfx_.recolor_min_floor &&
                    static_cast<int32_t>(idx) <= vfx_.recolor_max_floor) {
                    float sc0[4];
                    seg_color(*cseg, idx, sc0);
                    auto q8 = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
                    tile_col_u32 = (q8(sc0[0]) << 24) | (q8(sc0[1]) << 16) | (q8(sc0[2]) << 8) | q8(sc0[3]);
                }
                const uint32_t prev_seg = tile_seg;
                apply_tile_vfx(vfx_, static_cast<int32_t>(idx), tx, ty, sc, a, tile_col_u32, tile_style, &tile_glow_gain, &vfx_recolored, &move_drot, &tile_seg, anim_now_ns, &move_own_w, &sc_y, &tile_tex_idx, &tile_tex_scale);
                if (tile_seg != prev_seg) {
                    cseg = (tile_seg > 0 && static_cast<size_t>(tile_seg) <= chart.color_segs.size())
                        ? &chart.color_segs[static_cast<size_t>(tile_seg - 1)] : nullptr;
                    if (cseg && !vfx_recolored) {
                        const float g = cseg->glow / 100.0f;
                        tile_glow_gain = (g > 0.0f) ? g : 0.0f;
                    }
                }
            }
            if (tdbg_lo >= 0 && static_cast<int>(idx) >= tdbg_lo && static_cast<int>(idx) < tdbg_hi)
                std::fprintf(stderr, "[TStyle] idx=%zu style=%d hold=%.0f mid=%d\n",
                             idx, static_cast<int>(tile_style), static_cast<double>(t.hold_tiles),
                             t.is_midspin ? 1 : 0);

            double anim_drot = 0.0;
            int disp_ord_mode = 0;
            if (anim_on && !force_gen) {
                const float sc_before = sc;
                apply_tile_anim(idx, tx, ty, sc, a, anim_drot, static_cast<double>(move_own_w), &disp_ord_mode);
                if (std::abs(sc_before) > 1e-6f) sc_y *= (sc / sc_before);
                else sc_y = sc;
            }
            // 6.726：消失动画 sortingOrder 覆写（scrFloor.cs:1749-1769：Scatter→97, Retract→order-15）
            int eff_ord = draw_order::floor_order(static_cast<int>(idx), static_cast<int>(n_tiles));
            if (disp_ord_mode == 1)      eff_ord = 97;
            else if (disp_ord_mode == 2) eff_ord -= 15;
            if (out_ord) *out_ord = eff_ord;

            if (std::abs(sc) <= 0.001f || std::abs(sc_y) <= 0.001f || a <= 0.001f) return;
            // Hold 砖本体常常在视口外（它自己的锚点在起点），但它的长条会伸进画面，
            // 所以带 Hold 的砖不能按本体位置剔除，交给下面的分段剔除。
            const bool tile_culled = !force_gen &&
                (std::abs(tx - cam_x) > cull_hx || std::abs(ty - cam_y) > cull_hy);
            if (tile_culled && t.hold_tiles <= 0.5f) return;
            // 性能定位用：只走到这里就返回，用来把"候选砖的前半段开销（取数/预剔除/
            // MoveTrack/动画/精确剔除）"和"后半段开销（配色/角度/实例填充）"分开计时。
            if (emit_probe >= 1) return;
            // 预算检查放在 cull 之后：只有“本来该画出来”的砖被挡下才算真超预算
            if (!force_gen && out.size() >= tile_budget) { budget_blocked = true; return; }
            // 本砖第一个实例的槽位（贴图 run 记录用）
            const size_t slot0 = tex_mode ? out.size() : 0;

            // 原版 TrackColorType：Glow/Blink/Switch 不是“一块砖一个固定色”，而是
            // 每块砖按 seqID 带一个时间偏移、整条轨道形成一个流动的色波
            // （scrFloor.ColorFloor L1851-1862 算 specialTimeOffset，scrFloor.Update
            //  L1244-1256 用 cos 波在 color1/color2 之间插值）。
            // 挪到裁剪之后再算：视口外那几十万块砖不用算颜色。
            float tile_col[4];
            if (vfx_recolored) {
                unpack_rgba(tile_col_u32, tile_col);
            } else if (cseg) {
                // ChangeTrack 段：用自己的 color1/color2/type/pulse 算
                seg_color(*cseg, idx, tile_col);
            } else if (lut_color) {
                // 色波走 GPU 查表：RGB 每帧由 gColLut 提供（按 seq 索引），实例里只留透明度。
                // half_h 取负是给 VS 的标记位（砖的 half_h 恒为正，不会撞车）。
                tile_col[0] = 0.0f;
                tile_col[1] = 0.0f;
                tile_col[2] = 0.0f;
                tile_col[3] = a;
            } else if (color_wave) {
                double k = 0.0;
                if (wave_lut) {
                    // pulseLength 是整数时 seq = idx % pulseLength，用整数取模就够，
                    // 别每块砖花几十个周期在 double 的 fmod 上（35 万砖/帧时是几毫秒）
                    k = wave_k[idx % wave_n];
                } else {
                    const double seq = std::fmod(static_cast<double>(idx), wave_pl);
                    double off = 0.0;
                    if (chart.settings.track_pulse_type == 1)      off = (1.0 - seq / wave_pl) * wave_anim; // Forward
                    else if (chart.settings.track_pulse_type == 2) off = (seq / wave_pl) * wave_anim;       // Backward
                    const double num = wall_sec + off;
                    if (ct_mode == 2) {                       // Glow: 余弦往返
                        k = (1.0 - std::cos(2.0 * PI * (num / wave_anim))) * 0.5;
                    } else if (ct_mode == 3) {                // Blink: 线性
                        k = pos_fmod(num, wave_anim) / wave_anim;
                    } else {                                  // Switch: 前半 color1 / 后半 color2
                        k = (pos_fmod(num, wave_anim) < wave_anim * 0.5) ? 0.0 : 1.0;
                    }
                }
                float c1[4]{};
                unpack_rgba(t.track_color, c1);
                const float* c2 = wave_c2;
                float lr = c1[0] + (c2[0] - c1[0]) * static_cast<float>(k);
                float lg = c1[1] + (c2[1] - c1[1]) * static_cast<float>(k);
                float lb = c1[2] + (c2[2] - c1[2]) * static_cast<float>(k);
                auto q = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
                // 量化成 8 位后直接查表，不再 pack 成 uint32 再 unpack 回来（一进一出十几条指令）
                tile_col[0] = kByteToUnit.v[q(lr)];
                tile_col[1] = kByteToUnit.v[q(lg)];
                tile_col[2] = kByteToUnit.v[q(lb)];
                tile_col[3] = kByteToUnit.v[q(c1[3])];
            } else if (ct_mode == 1 || ct_mode == 5 || ct_mode == 6) {
                // 6.698：谱面级 Stripes / Rainbow / Volume —— 与原版 scrFloor.ColorFloor 同一套语义
                //   （见上面 g_set_seg 的注释）。旧代码在这三种类型上直接落到底色。
                seg_color(g_set_seg, idx, tile_col);
            } else {
                unpack_rgba(tile_col_u32, tile_col);
            }

            auto exit_dir_c = [&](int k) -> double {
                if (k < 0) return 0.0;
                return static_cast<double>(chart.tiles[static_cast<size_t>(k)].angle_deg);
            };
            double out_deg = exit_dir_c(static_cast<int>(idx));
            double in_deg = out_deg + 180.0;
            if (idx > 0) in_deg = exit_dir_c(static_cast<int>(idx) - 1) + 180.0;
            if (t.is_midspin) {
                // 中旋砖的 angle_deg 已按 scrLevelMaker L519 存成反向出口角（指向前一块），
                // 绘制朝向（尖头）沿来路前进方向 = in_deg + 180。
                in_deg = static_cast<double>(t.angle_deg);
                out_deg = in_deg + 180.0;
            }

            const double total_drot = static_cast<double>(t.rot_deg) + anim_drot + static_cast<double>(move_drot);
            // 6.693：逐砖全链路诊断（HYPERORBIT_TILEPOS=lo,hi），打印**真正要发射**的值：世界坐标
            //   （tx·tileSize ≈ ×1.5，与真值 tiles.csv 的 worldx/worldy 同单位）、朝向、缩放、透明度。
            //   放在这里而不是 apply_tile_vfx 里面，因为出现/消失动画（apply_tile_anim）之后的位移
            //   才是画出来的值；而旧打印只在"无事件早退"那一支，真实谱里几乎每块砖都带事件 ⇒ 取不到数。
            if (tile_diag_pos_hit(static_cast<int32_t>(idx))) {
                const double tsz = (chart.settings.tile_size > 1e-3f)
                                       ? static_cast<double>(chart.settings.tile_size) : 1.5;
                std::fprintf(stderr, "[TileEmit] %zu %.4f %.4f rot=%.2f sc=%.4f sy=%.4f a=%.4f t=%.4f\n",
                             idx, tx * tsz, ty * tsz, out_deg + total_drot,
                             static_cast<double>(sc), static_cast<double>(sc_y), static_cast<double>(a),
                             static_cast<double>(anim_now_ns) * 1e-9);
            }
            // 16 个字段下面全都要写，别用 {} 先清零（每块砖白写 64 字节）
            InstanceData inst;
            inst.x = static_cast<float>(tx);
            inst.y = static_cast<float>(ty);
            inst.rot_rad = static_cast<float>((out_deg + total_drot) * (PI / 180.0));
            inst.in_rot_rad = static_cast<float>((in_deg + total_drot) * (PI / 180.0));
            // TileDimensions：砖的长/宽倍率（原版 lengthMult / widthMult，区间延续到下一个事件）
            float dim_len = 1.0f, dim_wid = 1.0f;
            if (!chart.dim_segs.empty()) {
                auto dit = std::upper_bound(chart.dim_segs.begin(), chart.dim_segs.end(),
                                            static_cast<int32_t>(idx),
                                            [](int32_t v, const DimSeg& d) { return v < d.first; });
                if (dit != chart.dim_segs.begin()) {
                    const DimSeg& d = *(dit - 1);
                    dim_len = d.len;
                    dim_wid = d.wid;
                }
            }
            const bool use_lut = lut_color && !vfx_recolored;
            inst.half_w = 0.95f * sc * dim_len;
            // lut_color 时 half_h 取负：给顶点着色器留一个"RGB 从色波表取"的标记位
            inst.half_h = use_lut ? (-0.95f * sc_y * dim_wid) : (0.95f * sc_y * dim_wid);
            int style_code = static_cast<int>(tile_style);
            // 6.507：Multitap 剩 2 下时 Neon 换边缘贴图（双亮线），占编码位 +64。
            //   SRC scrFloor.cs:1637 / :1932-1938 —— 条件是 `tapsNeeded - tapsSoFar == 2`。
            //   我方还没有输入模拟，tapsSoFar 恒 0（= 该砖一下未敲），所以条件退化为 taps == 2；
            //   敲到一半的状态等输入系统接上再补（真值里的 tapsSoFar 由 scrPlanet.cs:867 维护）。
            int mt2_bit = 0;
            if (style_code == 1 && !chart.taps.empty()) {
                auto tp = std::lower_bound(chart.taps.begin(), chart.taps.end(),
                                           static_cast<int32_t>(idx),
                                           [](const TapEv& e, int32_t v) { return e.floor < v; });
                if (tp != chart.taps.end() && tp->floor == static_cast<int32_t>(idx)) {
                    const bool passed_mt = (idx < ap.cur_tile) && (t.t_ns <= anim_now_ns);
                    const int taps_so_far = (hud.flow_play && idx == hud.flow_multitap_tile)
                        ? hud.flow_taps_on_floor : 0;
                    const int taps_left = passed_mt ? 0 : std::max(0, static_cast<int>(tp->taps) - taps_so_far);
                    if (taps_left == 2) mt2_bit = 64;
                }
            }
            // 6.284：未踩过的砖打 +32 标记（max(1000) 留给投影副本），
            //   着色器据此不加 topGlow 那层白罩。SRC: scrFloor.cs:647。
            // 6.291：`idx < cur_tile` 漏掉两种"已踩却不亮"的砖：
            //   ① 中旋砖（末尾 999）—— 收尾分支把 cur_tile 钉在 PLAY-1，自己永远 < 自己；
            //   ② 时间已经越过某砖 t_ns 但 cur_tile 还没推进（跳砖/收尾帧）。
            //   原版 hasLit 是 LightUp() 在"行星经过该砖"那一刻置位（scrFloor.cs:1201、
            //   scrPlanet.cs:1182），本质是**时间判据**，所以这里按 t_ns <= now 补上。
            // 6.293：开局那一下也要亮 —— SRC: scnGame.cs:1675 每次（重）开局对
            //   `floor.seqID <= seqID` 的砖一律 `topGlow.SetActive(true)`，即**行星当前站着的那块砖**
            //   在开打前就已经发光（不是等第一次命中）。这里的"站着"= cur_tile 的前一块。
            // 6.301：判据改成"行星**此刻站着**的那块砖就要亮"，不是"踩下一块时才亮"。
            //   实测（HYPERORBIT_LITDBG，0deg）：now=2.55 时 cur_tile=1、行星正压在砖 1 上，
            //   而旧判据 `idx < cur_tile` 只点亮 {0} ⇒ 用户看到的"点砖延迟一块砖"。
            //   SRC: scrFloor.LightUp() 由 scrPlanet.cs:1182 在**落砖那一瞬**调用，
            //   scnGame.cs:1675 开局又对 seqID ≤ 当前砖全部 topGlow.SetActive(true)，
            //   即"站着的那块砖＝已点亮"，不存在晚一块。
            // SRC: scnGame.cs:1669-1676 (seqID=0 时仅点亮起始砖 floor[0]) + scrPlanet.cs:1182 (落砖时刻调用 LightUp)
            const bool tile_has_lit = (idx == 0) || (t.t_ns <= anim_now_ns);
            if (litdbg && idx < 12) {
                std::fprintf(stderr, "[Lit] now=%.4f idx=%zu cur=%lld t_ns=%.4f lit=%d\n",
                             static_cast<double>(anim_now_ns) / 1e9, static_cast<size_t>(idx),
                             static_cast<long long>(ap.cur_tile), static_cast<double>(t.t_ns) / 1e9,
                             tile_has_lit ? 1 : 0);
            }
            inst.shape_type = -static_cast<float>(style_code + (tile_has_lit ? 0 : 32) + mt2_bit);
            inst.corner_r = sc;
            // 6.483: 逐砖 _UV2Offset（原版 scrFloor.cs:673-680 = UnityEngine.Random.value×4，每砖独立）。
            //   有 `<chart>.uvoff`（探针 uvoffdump 产物）就按 seqID 精确复现原版相位；没有就用位置哈希，
            //   保证相邻砖纹理/噪点相位不同（原版如此，旧实现全砖零相位 ⇒ 十块砖一个花纹）。
            if (chart.uv2off.size() >= (idx + 1u) * 2u) {
                inst.uo_x = chart.uv2off[idx * 2u];
                inst.uo_y = chart.uv2off[idx * 2u + 1u];
            } else if (force_gen) {
                uint32_t h1 = static_cast<uint32_t>(idx) * 2654435761u ^ 0x9E3779B9u;
                h1 ^= h1 >> 16; h1 *= 0x7FEB352Du; h1 ^= h1 >> 15;
                uint32_t h2 = h1 * 0x846CA68Bu ^ 0x517CC1B7u;
                h2 ^= h2 >> 16;
                inst.uo_x = static_cast<float>(h1 & 0xFFFFu) * (1.0f / 65536.0f);
                inst.uo_y = static_cast<float>(h2 & 0xFFFFu) * (1.0f / 65536.0f);
            } else {
                const double bx = static_cast<double>(tx), by = static_cast<double>(ty);
                double v1 = std::sin(bx * 12.9898 + by * 78.233) * 43758.5453;
                double v2 = std::sin(bx * 39.3468 + by * 11.135) * 24634.6345;
                inst.uo_x = static_cast<float>(v1 - std::floor(v1));
                inst.uo_y = static_cast<float>(v2 - std::floor(v2));
            }
            // 6.295：删掉"当前砖 ×1.25"的提亮。原版砖面颜色与 hasLit/是否当前砖无关
            //   （scrFloor.LightUp 只开 topGlow，不动 floorRenderer.color）；
            //   实测原版站着的砖面 145/122/80 反而**低于**未踩砖 156/131/86。
            //   boost_idx 只留给调试覆盖。
            float boost = (boost_idx >= 0 && static_cast<int64_t>(idx) == boost_idx) ? 1.25f : 1.0f;
            inst.r = std::min(1.0f, tile_col[0] * boost);
            inst.g = std::min(1.0f, tile_col[1] * boost);
            inst.b = std::min(1.0f, tile_col[2] * boost);
            if (tile_lift > 0.0f) {
                inst.r += (1.0f - inst.r) * tile_lift;
                inst.g += (1.0f - inst.g) * tile_lift;
                inst.b += (1.0f - inst.b) * tile_lift;
            }
            if (hud.flow_play && idx == hud.flow_multitap_tile && hud.flow_multitap_flash_sec > -1e8) {
                const double fdur = 0.5 * ho::time::beat_s(chart.settings.bpm, ho::time::pitch_mul(chart.settings.song_pitch));
                const double dt_f = hud.time_sec - hud.flow_multitap_flash_sec;
                if (fdur > 1e-6 && dt_f >= 0.0 && dt_f < fdur) {
                    const float fk = std::clamp(1.4f * static_cast<float>(1.0 - dt_f / fdur), 0.0f, 1.0f);
                    inst.r += (1.0f - inst.r) * fk;
                    inst.g += (1.0f - inst.g) * fk;
                    inst.b += (1.0f - inst.b) * fk;
                }
            }
            inst.a = a;
            if (force_gen) {
                if (lut_color_ok && lut_len_ > 0) {
                    const uint32_t seq = static_cast<uint32_t>(idx % lut_len_);
                    std::memcpy(&inst.uo_x, &seq, sizeof(seq));
                }
                const int st_vs = style_code & 15;
                const float bx_vs = (chart.settings.base_floor_w > 1e-4f) ? chart.settings.base_floor_w : 0.75f;
                const float by_vs = (chart.settings.base_floor_h > 1e-4f) ? chart.settings.base_floor_h : 0.4125f;
                const float ts_vs = 2.0f * bx_vs;
                const float lenk = (st_vs == 1 || st_vs == 2 || st_vs == 3) ? ((bx_vs + 0.03f) / bx_vs) : 1.0f;
                const float widk = (st_vs == 1 || st_vs == 2 || st_vs == 3 || st_vs == 5) ? ((by_vs + 0.0375f) / by_vs) : 1.0f;
                const float dden = std::max(0.95f * sc, 1e-5f);
                const float L_vs = 0.5000f * sc * lenk * std::clamp(std::abs(inst.half_w) / dden, 0.0f, 20.0f);
                const float w_vs = (by_vs / ts_vs) * sc * widk * std::clamp(std::abs(inst.half_h) / dden, 0.0f, 20.0f);
                const float cr2 = std::cos(inst.rot_rad);
                const float sr2 = std::sin(inst.rot_rad);
                inst.br = L_vs * cr2;
                inst.bg = L_vs * sr2;
                inst.bb = -w_vs * sr2;
                inst.ba = w_vs * cr2;
            } else {
                inst.br = tile_col[0] * 0.42f; inst.bg = tile_col[1] * 0.42f; inst.bb = tile_col[2] * 0.42f; inst.ba = a;
            }
            if (cdbg && idx < 40) {
                std::fprintf(stderr, "[Col] idx=%zu col=%.2f,%.2f,%.2f track_col=%08X style=%d seg=%d sc=%.2f\n",
                             static_cast<size_t>(idx), static_cast<double>(tile_col[0]),
                             static_cast<double>(tile_col[1]), static_cast<double>(tile_col[2]),
                             t.track_color, static_cast<int>(t.track_style),
                             static_cast<int>(t.color_seg), static_cast<double>(sc));
            }

            // 发光层：只在近景 LOD、踩过的砖上画。6.302：改为**压在砖体之上**（原版口径见下），
            // 延后到全部砖发射完再统一入队，见 g_lit_glow_draws。
            // SRC: scrFloor.cs:1775 `topGlow.sortingOrder = floorRenderer.sortingOrder + 10`
            //      （outline +1 / icon +2 / bottomGlow -12）；砖序差 5（scrLevelMaker.cs:166
            //      `num = (100 + count - i) * 5`）⇒ 发光盘盖住自己这块和下一块砖，但在行星之下。
            // SRC: scrFloor.cs:1484 OnlyTopWhite `topGlow.color = white.WithAlpha(0.8f*glowMultiplier)`
            //      —— 只动 topGlow，**不改砖体贴图/颜色**，所以砖面是被白光"洗白"，不是换色。
            const bool lit_glow = glow_on && tile_has_lit && !tile_lod_simple && !force_gen && a > 0.004f;
            // 6.278：原版不同 trackStyle 用的是**不同的 topGlow 精灵**（prefab_topGlow 的贴图随样式换），
            //   6.261 那条 1.6385 的口径来自 light_white(128²、ppu50、×1.28)，那是 Neon 系的大光晕；
            //   Standard 的 prefab 精灵小得多。0deg（Standard、glow=100）实测原版全帧通道均值
            //   9.91/8.86/10.56 ⇒ 半边 ≈1.0（扫 0.85/1.00/1.15/1.30 得 1.00 最贴），
            //   SUPERMIX 86.60（Neon、glow=15）原版 11.15/37.36/11.33 ⇒ 仍用 1.6385。
            // 6.281：0deg 三帧重扫（0.55/0.65/0.7/0.85/1.0），0.62 处通道均值最贴原版
            //   （t=1.824 9.2/8.5/10.3 vs 原版 9.9/8.9/10.6），mean|Δ| 8.4（1.0 时 10.65）。
            // 6.302：发光盘改成压在砖面之上以后，0.62 这套口径（当年按"砖外光晕"扫的）不适用了：
            //   实测 0deg 2.433 原版砖面被白光洗成 (177,158,142)（未踩砖 (156,131,86)，
            //   即 R+21 / G+27 / B+56，约等于 0.2 的白罩），且从砖心到砖缘几乎不变平。
            //   扫 0.62/1.0/1.4/1.8 × alpha 0.3~1.0：0.62 太尖（砖心 +29、砖缘 +9），
            //   1.4 太平太淡（+10）。取 1.0 + 强度 0.45：砖心 +20/+30/+50、砖缘 +13/+25/+50，
            //   和原版 (+21/+27/+56) 基本同高同平。
            // 6.493：Standard 档回到真值 —— 探针 dumpfloor 实测（temp\lf_base，base7.adofai）：
            //   `SR topGlow light_white 128x128 ppu=50 col=1,1,1,0.800 worldScale=1.280 bounds=3.277`
            //   ⇒ 半边 = 3.277/2/1.5 = 1.0923（sprite 空间 1 单位 = 164 px ⇒ 179 px 半边 = 358 px 盘），
            //     alpha = 0.8 × glowMult(1.0) × 砖 alpha。
            //   6.281/6.302 的 `min(1.00)` + `×0.56` 是当年发光盘还画在砖下面时的补偿，撤销。
            const bool std_style = (tile_style == 0);
            const float glow_base = std_style ? std::min(glow_size_env, glow_std_size) : glow_size_env;
            const float glow_half_x = glow_base * std::abs(sc);
            const float glow_half_y = glow_base * std::abs(sc_y);
            const float glow_a = std::min(0.8f * tile_glow_gain * glow_alpha_env, 1.0f) * a;
            if (lit_glow) {
                // Standard 用小号的 light_white（实测半边 1.0），其它样式沿用方形柔光 + 1.6385（6.261 口径）
                const int gslot = std_style && builtin_sprites_[BS_GLOW_LW].res
                                      ? static_cast<int>(builtin_sprites_[BS_GLOW_LW].srv_slot)
                                      : static_cast<int>(builtin_sprites_[BS_GLOW].srv_slot);
                BuiltinSpriteDraw bg{gslot,
                                     static_cast<float>(tx), static_cast<float>(ty),
                                     glow_half_x, glow_half_y,
                                     static_cast<float>((out_deg + total_drot) * (PI / 180.0)),
                                     1.0f, 1.0f, 1.0f, glow_a, 0};
                // 6.302：不在这里入队（否则发光盘排在砖体之前=被砖盖住），统一延后。
                // 6.473：连所属砖下标一起带出去 —— 绘制时按 sortingOrder = 砖 + 10 插进砖流。
                {
                    std::lock_guard<std::mutex> lk(g_lit_glow_mu);
                    g_lit_glow_draws.emplace_back(eff_ord, bg);
                }
            }

            // （6.475 已在 floor.hlsl 将 is_shadow 固定返回 float4(0,0,0,0)，直接跳过死阴影实例发射）

            // 中旋砖：原版把整张砖贴图换成 arrMidspin（尖头砖），砖的质感、边框、轨道色都不变。
            // 我们是程序化砖，等价做法是让砖体本身走尖头形状分支（style 码高位置位），砖色纹理
            // 全部沿用，和邻砖同色。它和普通砖一样按自己的索引排队，不再延后绘制。
            if (t.is_midspin) {
                // 6.285：中旋位是第 4 位（+16），"未踩"是第 5 位（+32），两位可以并存
                inst.shape_type = -static_cast<float>(style_code + 16 + (tile_has_lit ? 0 : 32));
                if (mid_dbg) {
                    std::fprintf(stderr, "[MidDbg] idx=%zu pos=(%.2f,%.2f) out=%.0f in=%.0f\n",
                                 idx, tx, ty, out_deg, in_deg);
                }
            }
            if (!kNoTileDraw) { out.push_back(inst); dump_inst("tile", inst); }

            // 事件图标：紧跟在自己这块砖之后入队 → 后画的砖块(更靠近当前进度)会真的压住
            // 前面的图标，和原版的遮挡关系一致；同一块砖上的图标永远在自己的砖面之上。
            // SetFloorIcon / Checkpoint：单砖自定义图标（原版 scrFloor.usedCustomFloorIcon，
            // 从事件砖起持续到下一个图标事件）
            uint8_t custom_icon = FI_NONE;
            float custom_ang = 0.0f;
            int custom_flip = 0, custom_gray = 0;
            // 6.735：区分「本砖有 SetFloorIcon 事件」与「图标值正好是 FI_NONE」——
            //   原版 icon: "None" 是显式清空（scnGame.cs:940-948），不能让砖自身的 Twirl/SetSpeed 图标继续画。
            bool has_custom_icon = false;
            if (!chart.floor_icons.empty()) {
                // 原版 SetFloorIcon 只作用于事件所在的那一块砖（scnGame: list2 是"本砖上的事件"）
                auto it = std::lower_bound(chart.floor_icons.begin(), chart.floor_icons.end(),
                                           static_cast<int32_t>(idx),
                                           [](const FloorIconEv& e, int32_t v) { return e.floor < v; });
                if (it != chart.floor_icons.end() && it->floor == static_cast<int32_t>(idx)) {
                    has_custom_icon = true;
                    custom_icon = it->icon;
                    custom_ang = it->angle_deg;
                    custom_flip = it->flipped;
                    custom_gray = it->gray;
                }
            }
            if (icons_on && (has_custom_icon ? (custom_icon != FI_NONE)
                                             : ((t.icon_flags != ICON_NONE || t.hold_length >= 0 || (t.hold_flags & 6) != 0) && t.hide_icon == 0)) &&
                out.size() + 6144 < inst_cap_) {
                // Swirl（Twirl 事件）图标：原版 scrFloor.UpdateIconSprite L993-1032
                //   num  = GetAngleMoved(entryangle, exitangle, !isCCW)   // mod((exit-entry)*(isCCW?-1:+1), 2π)
                //   直线砖（|num|≈0 且非中旋）时 num = 2π
                //   红/蓝 = num < π ? red : blue                            // L1000
                //   镜像 = SetIconFlipped(isCCW)                            // L1004
                //   角   = entryangle + (num/2)*(!isCCW ? 1 : -1)（mesh 路径取 -num4）// L1030-1031
                // 落到我们这套世界坐标上实测就是 s·num/2：EX4096 0~17s 的 wing 里
                // entry=0/exit=165 的块实测 82.5° 不镜像，entry=180/exit=15 的块实测
                // 277.5° 且镜像 —— 正好是 s·num/2 配上 isCCW 镜像。
                int swirl_flip = 0;
                int swirl_bs = BS_TWIRL;
                double swirl_rot_deg = 0.0;
                {
                    const uint8_t ccw = (std::upper_bound(twirl_idx_.begin(), twirl_idx_.end(),
                                                          static_cast<uint32_t>(idx)) -
                                         twirl_idx_.begin()) & 1u;
                    const double entry_deg = (idx > 0) ? exit_dir_c(static_cast<int>(idx) - 1) : out_deg;
                    const double delta = out_deg - entry_deg;
                    const double s = ccw ? -1.0 : 1.0;
                    double num = std::fmod(delta * s, 360.0);
                    if (num < 0.0) num += 360.0;
                    if (std::fabs(delta) < 1e-4 && !t.is_midspin) num = 360.0;
                    swirl_rot_deg = s * num * 0.5;
                    swirl_flip = ccw ? 1 : 0;
                    swirl_bs = (num < 180.0) ? BS_TWIRL : BS_SWIRL_BLUE;
                }

                auto pick_speed_sprite = [&](bool is_up, bool is_dbl, bool is_gray, double tile_bpm, double song_sec) -> int {
                    if (is_gray) {
                        if (is_up) return is_dbl ? BS_SPEED_UP_DBL_GRAY : BS_SPEED_UP_GRAY;
                        return is_dbl ? BS_SPEED_DOWN_DBL_GRAY : BS_SPEED_DOWN_GRAY;
                    }
                    // 6.640：速度图标两帧交替的相位也是**真实时间**拍的（和 hud.time_sec 比），
                    //   旧式 60/max(1e-3,|bpm|) 既丢 pitch 又是第五套守卫 ⇒ pitch!=100% 时闪烁频率跟砖轴对不上。
                    const double beat_sec = ho::time::beat_s(tile_bpm,
                                                             ho::time::pitch_mul(chart.settings.song_pitch));
                    const double period = beat_sec * 2.0;
                    const bool f1 = (song_sec - period * std::floor(song_sec / period)) < beat_sec;
                    if (is_up) {
                        if (is_dbl) return f1 ? BS_SPEED_UP_DBL_1 : BS_SPEED_UP_DBL_0;
                        return f1 ? BS_SPEED_UP_1 : BS_SPEED_UP;
                    }
                    if (is_dbl) return f1 ? BS_SPEED_DOWN_DBL_1 : BS_SPEED_DOWN_DBL_0;
                    return f1 ? BS_SPEED_DOWN_1 : BS_SPEED_DOWN;
                };
                const bool passed = (ap.cur_tile >= idx);
                const bool spd_dbl = (t.icon_flags & ICON_SPEED_DOUBLE) != 0;

                struct IconEntry { float id; int bs; float r, g, b; float rot; int flip; };
                IconEntry ilist[4]{};
                int icnt = 0;
                if (has_custom_icon) {
                    int cbs = BS_TWIRL;
                    float cr = 1.0f, cg = 1.0f, cb = 1.0f;
                    switch (custom_icon) {
                    case FI_CHECKPOINT:        cbs = BS_CHECKPOINT; cr = 0.55f; cg = 1.00f; cb = 0.90f; break;
                    case FI_TWIRL:             cbs = BS_TWIRL; break;
                    case FI_SWIRL:             cbs = BS_SWIRL_BLUE; break;
                    case FI_SPEED_UP:          cbs = pick_speed_sprite(true,  false, custom_gray != 0 || passed, t.bpm, wall_sec); break;
                    case FI_DOUBLE_SPEED_UP:   cbs = pick_speed_sprite(true,  true,  custom_gray != 0 || passed, t.bpm, wall_sec); break;
                    case FI_SPEED_DOWN:        cbs = pick_speed_sprite(false, false, custom_gray != 0 || passed, t.bpm, wall_sec); break;
                    case FI_DOUBLE_SPEED_DOWN: cbs = pick_speed_sprite(false, true,  custom_gray != 0 || passed, t.bpm, wall_sec); break;
                    case FI_TWO_PLANETS:       cbs = BS_TWO_PLANETS; cr = 0.65f; cg = 0.85f; cb = 1.00f; break;
                    case FI_THREE_PLANETS:     cbs = BS_THREE_PLANETS; cr = 0.35f; cg = 1.00f; cb = 0.55f; break;
                    case FI_CAMERA:            cbs = BS_CAMERA; cr = 1.00f; cg = 0.92f; cb = 0.45f; break;
                    case FI_PAUSE:             cbs = BS_PAUSE; cr = 1.00f; cg = 0.85f; cb = 0.25f; break;
                    case FI_HOLD:              cbs = BS_HOLD; break;
                    case FI_MULTITAP:          cbs = BS_MULTITAP; break;
                    case FI_PORTAL:            cbs = BS_PORTAL_CAP; cr = 0.96f; cg = 0.96f; cb = 0.96f; break;
                    // 6.735：CustomFloorIcon 的四个 Hold 图标
                    case FI_HOLD_ARROW_SHORT:   cbs = BS_HOLD_ARROW_SHORT; break;
                    case FI_HOLD_ARROW_LONG:    cbs = BS_HOLD_ARROW_LONG; break;
                    case FI_HOLD_RELEASE_SHORT: cbs = BS_HOLD_RELEASE_SHORT; break;
                    case FI_HOLD_RELEASE_LONG:  cbs = BS_HOLD_RELEASE_LONG; break;
                    default:                   cbs = BS_TWIRL; cr = 0.80f; cg = 0.80f; cb = 0.80f; break;
                    }
                    if (custom_gray && custom_icon != FI_SPEED_UP && custom_icon != FI_DOUBLE_SPEED_UP &&
                        custom_icon != FI_SPEED_DOWN && custom_icon != FI_DOUBLE_SPEED_DOWN) {
                        cr = cg = cb = 0.55f;
                    }
                    ilist[icnt++] = {0.5f, cbs, cr, cg, cb, custom_ang, custom_flip};
                } else {
                if ((t.icon_flags & ICON_SPEED_UP) && icnt < 4)      ilist[icnt++] = {2.0f, pick_speed_sprite(true,  spd_dbl, passed, t.bpm, wall_sec), 1.00f, 1.00f, 1.00f, 0.0f, 0};
                if ((t.icon_flags & ICON_SPEED_DOWN) && icnt < 4)    ilist[icnt++] = {3.0f, pick_speed_sprite(false, spd_dbl, passed, t.bpm, wall_sec), 1.00f, 1.00f, 1.00f, 0.0f, 0};
                if ((t.icon_flags & ICON_TWIRL) && icnt < 4)         ilist[icnt++] = {1.0f, swirl_bs, 1.00f, 1.00f, 1.00f, static_cast<float>(swirl_rot_deg), swirl_flip};
                if ((t.icon_flags & ICON_THREE_PLANETS) && icnt < 4) ilist[icnt++] = {4.0f, BS_THREE_PLANETS, 0.35f, 1.00f, 0.55f, 0.0f, 0};
                if ((t.icon_flags & ICON_TWO_PLANETS) && icnt < 4)   ilist[icnt++] = {5.0f, BS_TWO_PLANETS, 0.65f, 0.85f, 1.00f, 0.0f, 0};
                // MoveCamera is an editor-only tile icon in ADOFAI (hidden during gameplay)
                if ((t.icon_flags & ICON_PAUSE) && icnt < 4)         ilist[icnt++] = {7.0f, BS_PAUSE, 1.00f, 0.85f, 0.25f, 0.0f, 0};
                if (t.hold_length >= 0 && icnt < 2) {
                    ilist[icnt++] = {8.0f, (t.hold_length == 0 ? BS_HOLD_ARROW_SHORT : BS_HOLD_ARROW_LONG), 1.0f, 1.0f, 1.0f, 0.0f, 0};
                } else if (icnt == 0 && (t.hold_flags & 6) != 0) {
                    ilist[icnt++] = {9.0f, ((t.hold_flags & 2) ? BS_HOLD_RELEASE_SHORT : BS_HOLD_RELEASE_LONG), 1.0f, 1.0f, 1.0f, 0.0f, 0};
                }
                }
                if (icnt > 0) {
                    const float isc = std::max(0.1f, std::abs(sc));
                    const float isc_y = std::max(0.0f, std::abs(sc_y));
                    const double irad2 = (static_cast<double>(t.angle_deg) + total_drot) * (PI / 180.0);
                    const double iux = std::cos(irad2), iuy = std::sin(irad2);
                    static const bool icon_follow_tile = EngineConfig::get().raw("HYPERORBIT_ICONROT") == nullptr ||
                                                         std::atoi(EngineConfig::get().raw("HYPERORBIT_ICONROT")) != 0;
                    const float icon_rot = icon_follow_tile ? static_cast<float>(irad2)
                                                            : static_cast<float>(cam.rot_deg * (PI / 180.0));
                    // 原版 scrFloor.SetIconOutlineSprite 第一句就是 `if (!outline) sprite = null;`
                    // —— 描边层由实例上的 outline 开关决定。EX4096 的实机截图里图标内部像素
                    // 就是贴图原色（红 (182.9,29.8,39.0) vs 贴图 (189.2,27.4,34.9)，且图标区域
                    // 最暗的 2% 像素是 (138,45,49)，压根没有近黑像素），说明那次是真机 outline=off。
                    // 所以默认不画描边，只有 HYPERORBIT_ICONOUTLINE=1 时才叠 svrOutlineSwirl。
                    // 6.498：改为读关卡设置 miscSettings.floorIconOutlines（LevelData.cs:327 → scnGame.cs:319/645
                    //   `floor4.outline = tempOutline` → scrFloor.cs:1050 `outlineSprite.enabled = outline`）。
                    //   以前是 HYPERORBIT_ICONOUTLINE 环境变量，设置面板等于不生效。
                    //   现有谱面默认写 false（charts\filters\all_filters.adofai:1），与我方既有观感一致。
                    static const bool icon_outline_env = EngineConfig::get().raw("HYPERORBIT_ICONOUTLINE") != nullptr;
                    const bool icon_outline = icon_outline_env || t.icon_outline != 0;
                    // 同一块砖多个事件：并排且互不叠压，整体超宽就等比缩小
                    float R = 0.40f * isc;
                    float istep = 2.0f * R * 1.06f;
                    float multi_k = 1.0f;
                    if (icnt > 1) {
                        const float span = 1.60f * isc;
                        const float want = istep * static_cast<float>(icnt - 1) + 2.0f * R;
                        if (want > span) { multi_k = span / want; R *= multi_k; istep *= multi_k; }
                    }
                    auto icon_sprite_ppu = [](int bs) -> float {
                        switch (bs) {
                        case BS_TWIRL:
                        case BS_SWIRL_BLUE:
                        case BS_SWIRL_OUTLINE:            return 340.0f;
                        case BS_SPEED_UP:
                        case BS_SPEED_UP_OUTLINE:
                        case BS_SPEED_UP_1:
                        case BS_SPEED_UP_1_OUTLINE:
                        case BS_SPEED_UP_GRAY:
                        case BS_SPEED_UP_DBL_0:
                        case BS_SPEED_UP_DBL_0_OUTLINE:
                        case BS_SPEED_UP_DBL_1:
                        case BS_SPEED_UP_DBL_1_OUTLINE:
                        case BS_SPEED_UP_DBL_GRAY:
                        case BS_SPEED_DOWN:
                        case BS_SPEED_DOWN_OUTLINE:
                        case BS_SPEED_DOWN_1:
                        case BS_SPEED_DOWN_1_OUTLINE:
                        case BS_SPEED_DOWN_GRAY:
                        case BS_SPEED_DOWN_DBL_0:
                        case BS_SPEED_DOWN_DBL_0_OUTLINE:
                        case BS_SPEED_DOWN_DBL_1:
                        case BS_SPEED_DOWN_DBL_1_OUTLINE:
                        case BS_SPEED_DOWN_DBL_GRAY:  return 256.0f;
                        case BS_PORTAL_CAP:               return 290.0f;
                        case BS_HOLD_ARROW_SHORT:
                        case BS_HOLD_ARROW_LONG:
                        case BS_HOLD_RELEASE_SHORT:
                        case BS_HOLD_RELEASE_LONG:
                        case BS_HOLD_ARROW_SHORT_OUTLINE:
                        case BS_HOLD_ARROW_LONG_OUTLINE:
                        case BS_HOLD_RELEASE_OUTLINE:
                        case BS_TWO_PLANETS:
                        case BS_THREE_PLANETS:
                        case BS_TWO_PLANETS_OUTLINE:
                        case BS_THREE_PLANETS_OUTLINE:    return 170.0f;
                        case BS_CHECKPOINT:
                        case BS_CHECKPOINT_OUTLINE:       return 100.0f;
                        default:                          return 0.0f;
                        }
                    };
                    for (int k = 0; k < icnt && out.size() + 6144 < inst_cap_; ++k) {
                        const double off = (icnt == 1) ? 0.0 : ((k - 0.5 * (icnt - 1)) * istep);
                        const float ix = static_cast<float>(tx + iux * off);
                        const float iy = static_cast<float>(ty + iuy * off);
                        const GpuTexture& gt = builtin_sprites_[ilist[k].bs];
                        if (gt.res && (!path_order_ok || icon_draws_.size() < 4096)) {
                            const float icon_aspect = (gt.orig_h > 0) ? (static_cast<float>(gt.orig_w) / static_cast<float>(gt.orig_h)) : 1.0f;
                            const float ppu = icon_sprite_ppu(ilist[k].bs);
                            float hw = 0.0f, hh = 0.0f;
                            if (ppu > 0.0f && gt.orig_w > 0 && gt.orig_h > 0) {
                                // SRC: scrFloor.cs:1069/1178 _IconScale = scale * (tex.width / ppu)
                                // 1 砖 = 1.5 Unity 世界单位 ⇒ 半宽 = tex_w * isc / (3 * ppu)
                                hw = static_cast<float>(gt.orig_w) * isc / (3.0f * ppu) * multi_k;
                                hh = static_cast<float>(gt.orig_h) * isc_y / (3.0f * ppu) * multi_k;
                            } else {
                                hh = 0.5f * R;
                                hw = hh * icon_aspect;
                                if (hw > 0.5f * R) { const float s2 = (0.5f * R) / hw; hw *= s2; hh *= s2; }
                                if (isc > 1e-5f) hh *= (isc_y / isc);
                            }
                            // 原版 SetIconFlipped(isCCW)：镜像在图标自己的局部 X 轴上做（再整体旋转），
                            // 等价于把半宽取负 —— sprite 通道的 local.x 直接取反就是水平镜像。
                            const bool is_swirl = (ilist[k].bs == BS_TWIRL || ilist[k].bs == BS_SWIRL_BLUE);
                            const bool is_cp = (ilist[k].bs == BS_CHECKPOINT);
                            const bool is_hold_rel = (ilist[k].bs == BS_HOLD_RELEASE_SHORT || ilist[k].bs == BS_HOLD_RELEASE_LONG);
                            const float k_rot = is_swirl ? static_cast<float>(ilist[k].rot * (PI / 180.0)) : (is_hold_rel ? 0.0f : icon_rot);
                            const float k_hw = (is_swirl && ilist[k].flip) ? -hw : hw;
                            // 原版 FloorIcon.Checkpoint：sprIconCheckpoint(Diamond) + sprOutlineCheckpoint(=outline_diamond)
                            // 已经踩过（GCS.checkpointNum >= seqID）用 lit 版，否则用未点亮版
                            float cr2 = ilist[k].r, cg2 = ilist[k].g, cb2 = ilist[k].b;
                            if (is_cp) {
                                // 原版 sprIconCheckpoint 本身就是纯白菱形贴图；
                                // lit 版（sprIconCheckpointLit）本机素材库里不存在，同样按白色画
                                cr2 = 1.00f; cg2 = 1.00f; cb2 = 1.00f;
                            }
                            auto push_icon_sprite = [&](const BuiltinSpriteDraw& sdd) {
                                // HYPERORBIT_ICONTOP=1：退回“图标永远在最上层”，不做砖块遮挡
                                if (path_order_ok && !icon_on_top) icon_draws_.emplace_back(out.size(), sdd);
                                else world_sprites_.push_back(sdd);
                            };
                            if (is_cp) {
                                // 存档点：白色菱形 + 暗色菱形描边（按各自原图尺寸与 PPU 换算）
                                const GpuTexture& go = builtin_sprites_[BS_CHECKPOINT_OUTLINE];
                                if (go.res && go.orig_w > 0 && go.orig_h > 0) {
                                    const float ol_ppu = icon_sprite_ppu(BS_CHECKPOINT_OUTLINE);
                                    const float ohw = static_cast<float>(go.orig_w) * isc / (3.0f * ol_ppu) * multi_k;
                                    const float ohh = static_cast<float>(go.orig_h) * isc_y / (3.0f * ol_ppu) * multi_k;
                                    BuiltinSpriteDraw od{static_cast<int>(go.srv_slot), ix, iy,
                                                         ohw, ohh, k_rot,
                                                         0.10f, 0.09f, 0.09f, a, 0};
                                    push_icon_sprite(od);
                                }
                            }
                            if (icon_outline && !is_cp) {
                                int ol_id = -1;
                                switch (ilist[k].bs) {
                                case BS_TWIRL:
                                case BS_SWIRL_BLUE:         ol_id = BS_SWIRL_OUTLINE; break;
                                case BS_SPEED_UP:           ol_id = BS_SPEED_UP_OUTLINE; break;
                                case BS_SPEED_UP_1:         ol_id = BS_SPEED_UP_1_OUTLINE; break;
                                case BS_SPEED_UP_DBL_0:     ol_id = BS_SPEED_UP_DBL_0_OUTLINE; break;
                                case BS_SPEED_UP_DBL_1:     ol_id = BS_SPEED_UP_DBL_1_OUTLINE; break;
                                case BS_SPEED_DOWN:         ol_id = BS_SPEED_DOWN_OUTLINE; break;
                                case BS_SPEED_DOWN_1:       ol_id = BS_SPEED_DOWN_1_OUTLINE; break;
                                case BS_SPEED_DOWN_DBL_0:   ol_id = BS_SPEED_DOWN_DBL_0_OUTLINE; break;
                                case BS_SPEED_DOWN_DBL_1:   ol_id = BS_SPEED_DOWN_DBL_1_OUTLINE; break;
                                case BS_HOLD_ARROW_SHORT:   ol_id = BS_HOLD_ARROW_SHORT_OUTLINE; break;
                                case BS_HOLD_ARROW_LONG:    ol_id = BS_HOLD_ARROW_LONG_OUTLINE; break;
                                case BS_HOLD_RELEASE_SHORT:
                                case BS_HOLD_RELEASE_LONG:  ol_id = BS_HOLD_RELEASE_OUTLINE; break;
                                case BS_TWO_PLANETS:        ol_id = BS_TWO_PLANETS_OUTLINE; break;
                                case BS_THREE_PLANETS:      ol_id = BS_THREE_PLANETS_OUTLINE; break;
                                default: break;
                                }
                                if (ol_id >= 0) {
                                    const GpuTexture& go = builtin_sprites_[ol_id];
                                    const float ol_ppu = icon_sprite_ppu(ol_id);
                                    if (go.res && ol_ppu > 0.0f && go.orig_w > 0 && go.orig_h > 0) {
                                        float ohw = static_cast<float>(go.orig_w) * isc / (3.0f * ol_ppu) * multi_k;
                                        const float ohh = static_cast<float>(go.orig_h) * isc_y / (3.0f * ol_ppu) * multi_k;
                                        if (is_swirl && ilist[k].flip) ohw = -ohw;
                                        BuiltinSpriteDraw od{static_cast<int>(go.srv_slot), ix, iy,
                                                             ohw, ohh, k_rot,
                                                             a, a, a, a, 0};
                                        push_icon_sprite(od);
                                    }
                                }
                            }
                            BuiltinSpriteDraw sd{static_cast<int>(gt.srv_slot), ix, iy, k_hw, hh, k_rot, cr2, cg2, cb2, a, 0};
                            push_icon_sprite(sd);
                        } else {
                            InstanceData ic{};
                            ic.x = ix; ic.y = iy;
                            ic.rot_rad = (ilist[k].bs == BS_TWIRL || ilist[k].bs == BS_SWIRL_BLUE)
                                             ? static_cast<float>(ilist[k].rot * (PI / 180.0)) : icon_rot;
                            ic.half_w = R; ic.half_h = R;
                            ic.shape_type = 3.0f;
                            ic.corner_r = ilist[k].id;
                            ic.r = (ilist[k].id == 2.0f) ? 1.00f : (ilist[k].id == 3.0f ? 0.28f : ilist[k].r);
                            ic.g = (ilist[k].id == 2.0f) ? 0.52f : (ilist[k].id == 3.0f ? 0.82f : ilist[k].g);
                            ic.b = (ilist[k].id == 2.0f) ? 0.14f : (ilist[k].id == 3.0f ? 1.00f : ilist[k].b);
                            ic.a = a;
                            out.push_back(ic);
                        }
                    }
                }
            }

            // 贴图 run：这块砖写在 [slot0, out.size()) 这段槽位上（含投影/本体/图标），
            // 相邻同贴图的砖直接并进上一条，最后每段只需要一次 draw + 一次贴图绑定。
            if (tex_mode) {
                const size_t slot1 = out.size();
                if (slot1 > slot0) {
                    // 6.699：RecolorTrack 带下来的 trackTexture 优先于段色/谱面默认贴图
                    // 6.715：tex_index 与 tex_scale 各自独立回落（ffxRecolorFloorPlus.cs:90-100）
                    const int32_t tid = (tile_tex_idx > 0) ? tile_tex_idx
                        : (cseg ? cseg->tex_index : (tex_mode ? chart.settings.track_tex_index : 0));
                    const float ts = (tile_tex_scale > 0.0f) ? tile_tex_scale
                        : (cseg ? cseg->tex_scale : (tex_mode ? chart.settings.track_tex_scale : 1.0f));
                    if (!tex_runs_.empty() && tex_runs_.back().e == slot0 &&
                        tex_runs_.back().tex == tid && tex_runs_.back().scale == ts) {
                        tex_runs_.back().e = static_cast<uint32_t>(slot1);
                    } else {
                        tex_runs_.push_back({static_cast<uint32_t>(slot0),
                                             static_cast<uint32_t>(slot1), tid, ts});
                    }
                }
            }
        };
        // 单线程路径：直接写进主实例数组
        //   顺手按 draw_order.h 记下每条实例的原版 sortingOrder（与 instances_ 下标对齐，
        //   前缀实例用"比谁都小"的占位），供绘制时把飘层 sprite 按 order 插进砖流。
        int prev_tile_ord = std::numeric_limits<int>::min();
        bool any_order_out_of_order = false;
        std::vector<int> icon_eff_ords;
        auto emit_tile = [&](size_t idx) {
            if (tile_diag_pos_hit(static_cast<int32_t>(idx))) {
                const Tile& tb = chart.tiles[idx];
                std::fprintf(stderr,
                             "[TileBase] %zu x=%.3f y=%.3f sc=%.3f a=%.3f mid=%d t_ns=%lld "
                             "cam=(%.2f,%.2f) cull=(%.1f,%.1f)\n",
                             idx, static_cast<double>(tb.x), static_cast<double>(tb.y),
                             static_cast<double>(tb.scale), static_cast<double>(tb.opacity),
                             tb.is_midspin ? 1 : 0, static_cast<long long>(tb.t_ns),
                             cam_x, cam_y, cull_hx, cull_hy);
            }
            OutBuf ob;
            ob.v = &instances_;
            const size_t b0 = instances_.size();
            const size_t ic0 = icon_draws_.size();
            int ord = draw_order::floor_order(static_cast<int>(idx), static_cast<int>(n_tiles));
            emit_tile_core(ob, idx, false, -1, false, &ord);
            if (inst_order_.size() < b0) {
                inst_order_.resize(b0, draw_order::prefix_order());
            }
            const size_t emitted = instances_.size() - b0;
            inst_order_.insert(inst_order_.end(), emitted, ord);
            if (emitted > 0) {
                if (ord < prev_tile_ord) any_order_out_of_order = true;
                prev_tile_ord = ord;
            }
            if (has_disp_reorder && icon_draws_.size() > ic0) {
                icon_eff_ords.insert(icon_eff_ords.end(), icon_draws_.size() - ic0, ord);
            }
        };

        // 常驻缓存路径的发射：实例数据早在显存里了，这里只决定"哪些砖、按什么顺序画"，
        // 每条输出 4 字节的槽位号（槽位号就是砖下标）。cull 条件必须和 emit_tile_core
        // 里字面一致，否则画出来的砖集合和旧路径会有差别。
        struct SlotBuf {
            uint32_t* p = nullptr;
            uint32_t* e = nullptr;
            size_t n = 0;
            void push_back(uint32_t v) { if (p < e) { *p++ = v; ++n; } }
            size_t size() const { return n; }
        };
        bool compact_ok = false;   // 紧凑剔除数组是否可用（进缓存路径时构建）
        auto emit_slot_core = [&](SlotBuf& out, size_t idx) {
            if (idx >= n_tiles) return;   // 6.306：同上，最后一格是真砖，必须发射
            if (compact_ok) {
                const uint8_t f = tc_flags_[idx];
                if ((f & 1u) && hide_midspin) return;
                if ((f & 2u) == 0) return;
                if (tc_cx_[idx] - cam_x > cull_hx || cam_x - tc_cx_[idx] > cull_hx) return;
                if (tc_cy_[idx] - cam_y > cull_hy || cam_y - tc_cy_[idx] > cull_hy) return;
            } else {
                if (pf_dist > 0 && idx >= static_cast<size_t>(pf_dist)) {
                    __builtin_prefetch(&chart.tiles[idx - static_cast<size_t>(pf_dist)], 0, 1);
                }
                const Tile& t = chart.tiles[idx];
                if (t.is_midspin && hide_midspin) return;
                if (t.scale <= 0.001f || t.opacity <= 0.001f) return;
                if (std::abs(t.x - cam_x) > cull_hx || std::abs(t.y - cam_y) > cull_hy) return;
            }
            if (out.size() >= tile_budget) { budget_blocked = true; return; }
            out.push_back(static_cast<uint32_t>(idx));
        };

        // 空间包围盒裁剪 + "从当前砖所在块向两侧扩展"的绘制顺序。
        // 顺序很关键：这种立体螺旋谱的谱尾会折回到视口里，如果从谱尾倒序画，
        // 实例预算会全花在远端那一段上，镜头正下方反而是空的（屏幕上半条带、下半空）。
        const size_t BS = BLK_SZ;
        const size_t SUB = BLK_SUB;
        const bool use_blocks = blocks_ok;
        // MoveTrack 会把砖平移出它原本所在的块，块级包围盒要按最大位移放宽，
        // 不然被移进视口的那一段会被块级剔除直接丢掉（逐砖剔除用的是移动后的位置，仍然准）
        double blk_pad = !pc_anim_ok ? 1e6 : (pc_anim_pad + (vfx_.has_settled_tile_moves ? vfx_.settled_move_max_pad : 0.0));
        if (tile_vfx_active) {
            for (const auto& mv : vfx_.active_moves) {
                blk_pad = std::max(blk_pad, pc_anim_pad + std::hypot(static_cast<double>(mv.dx), static_cast<double>(mv.dy)) * std::max(1.0, static_cast<double>(std::abs(mv.t))));
            }
        }
        const double bmax_x = cam_x + cull_hx + blk_pad;
        const double bmin_x = cam_x - cull_hx - blk_pad;
        const double bmax_y = cam_y + cull_hy + blk_pad;
        const double bmin_y = cam_y - cull_hy - blk_pad;
c.dbg_est = 0;
        if (use_blocks) {
            const size_t nblk2 = chart.tile_blocks2.size();
            // 候选块 = 所有与视口相交的块（不再按“离当前砖索引的距离”提前 break）。
            // 螺旋谱在同一个视口里会叠很多圈，如果只收索引上靠近当前砖的块，
            // 屏幕上就只剩当前所在的那一条带子，上下两侧全是黑的。
            using Cand = TileCand;
            auto& cands = tc_cands_;
            cands.clear();
            if (cands.capacity() < 1024) cands.reserve(1024);
            // 饱和分支专用：按 d2 的精确升序做两趟 16 位计数排序（O(n)，等价 std::sort）。
            // d2 是非负 float，其 IEEE 位模式对非负数就是数值序，所以直接拿位模式当 key。
            auto radix_sort_by_d2 = [](std::vector<Cand>& v) {
                const size_t n = v.size();
                if (n < 2) return;
                std::vector<uint32_t> key(n);
                for (size_t i = 0; i < n; ++i) {
                    uint32_t b = 0;
                    std::memcpy(&b, &v[i].d2, sizeof(b));
                    key[i] = b;
                }
                std::vector<Cand> tmp(n);
                std::vector<uint32_t> tkey(n);
                std::vector<uint32_t> cnt(65537);
                for (int pass = 0; pass < 2; ++pass) {
                    const int shift = pass * 16;
                    std::fill(cnt.begin(), cnt.end(), 0u);
                    for (size_t i = 0; i < n; ++i) ++cnt[((key[i] >> shift) & 0xFFFFu) + 1];
                    for (size_t i = 1; i <= 65536; ++i) cnt[i] += cnt[i - 1];
                    for (size_t i = 0; i < n; ++i) {
                        const uint32_t d = cnt[(key[i] >> shift) & 0xFFFFu]++;
                        tmp[d] = v[i];
                        tkey[d] = key[i];
                    }
                    v.swap(tmp);
                    key.swap(tkey);
                }
            };
            // 视口内的 4096 砖大块 / 视口外扩一圈的"预取环"大块。
            // 预取环是为了把显存上传摊平：只补视口内的块，相机动得快时某一帧会突然
            // 冒出几十上百个新块（一帧几百 MB 的 PCIe 拷贝 + CPU 写映射内存），
            // 那一帧能卡 20ms 以上，声音都会断。提前按环带补，每帧的量就基本恒定。
            std::vector<uint32_t>& view_b2 = tc_view_b2_;
            std::vector<uint32_t>& pref_b2 = tc_pref_b2_;
            view_b2.clear();
            pref_b2.clear();
            if (view_b2.capacity() < 1024) view_b2.reserve(1024);
            if (pref_b2.capacity() < 2048) pref_b2.reserve(2048);
            // 候选块 = 所有与视口相交的块（不再按“离当前砖索引的距离”提前 break）。
            // 螺旋谱在同一个视口里会叠很多圈，如果只收索引上靠近当前砖的块，
            // 屏幕上就只剩当前所在的那一条带子，上下两侧全是黑的。
            // 先用 4096 砖大块粗筛，整块不在视口内就一次跳掉 16 个小组。
            // 视口内的小组规模 = 砖数/256，最多几千个，排序是微秒级；
            // 真正的性能坑是每帧重建 Twirl 奇偶表（已改缓存），不是这里。
            size_t est = 0;
            const double t_blk0 = prof ? prof_now_ms() : 0.0;
            // 预取环外扩比例（1.0 = 关闭预取）。实测这台机器上开环带反而更慢：
            // 环带每帧都要新生成 20+ 块（约 10 万砖）却大多用不上，p50 从 2.9ms 涨到 5.6ms。
            static const double tc_pref_k = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_TC_PREF");
                if (!s) return 1.0;
                const double v = std::atof(s);
                return v > 1.0 ? v : 1.0;
            }();
            const double pmax_x = cam_x + (cull_hx + blk_pad) * tc_pref_k;
            const double pmin_x = cam_x - (cull_hx + blk_pad) * tc_pref_k;
            const double pmax_y = cam_y + (cull_hy + blk_pad) * tc_pref_k;
            const double pmin_y = cam_y - (cull_hy + blk_pad) * tc_pref_k;
            const bool win_slice = vis_win_ok && vis_lo < vis_hi && tc_pref_k <= 1.0;
            const size_t blk2_span = BS * SUB;
            const size_t b2_lo = win_slice ? (vis_lo / blk2_span) : 0;
            const size_t b2_hi = win_slice ? std::min(nblk2, (vis_hi - 1) / blk2_span + 1) : nblk2;
            const size_t blk_lo = win_slice ? (vis_lo / BS) : 0;
            const size_t blk_hi = win_slice ? std::min(nblk, (vis_hi - 1) / BS + 1) : nblk;
            for (size_t b2 = b2_lo; b2 < b2_hi; ++b2) {
                const Chart::TileBlock& p2 = chart.tile_blocks2[b2];
                if (p2.maxx < bmin_x || p2.minx > bmax_x ||
                    p2.maxy < bmin_y || p2.miny > bmax_y) {
                    if (prof) { g_prof.counters[2]++; g_prof.counters[3]++; }
                    // 视口外的块不进候选，但如果落在预取环里就记下来（只影响上传，不影响出图）
                    if (tc_pref_k > 1.0 && !(p2.maxx < pmin_x || p2.minx > pmax_x ||
                                             p2.maxy < pmin_y || p2.miny > pmax_y)) {
                        pref_b2.push_back(static_cast<uint32_t>(b2));
                    }
                    continue;
                }
                view_b2.push_back(static_cast<uint32_t>(b2));
                const size_t sub_lo = std::max(b2 * SUB, blk_lo);
                const size_t sub_hi = std::min(std::min(nblk, b2 * SUB + SUB), blk_hi);
                for (size_t b = sub_lo; b < sub_hi; ++b) {
                    const Chart::TileBlock& bb = chart.tile_blocks[b];
                    if (bb.maxx < bmin_x || bb.minx > bmax_x ||
                        bb.maxy < bmin_y || bb.miny > bmax_y) {
                        if (prof) { g_prof.counters[2]++; g_prof.counters[3]++; }
                        continue;
                    }
                    if (prof) g_prof.counters[2]++;
                    const size_t hi0 = std::min(N, (b + 1) * BS);
                    const size_t lo0 = b * BS;
                    // Fade 时间窗：把候选区间裁到"当前时间下真的有 alpha"的那一段，
                    // 窗外的砖连取数都不用做（见 vis_lo/vis_hi 那段注释）。
                    const size_t lo = vis_win_ok ? std::max(lo0, vis_lo) : lo0;
                    const size_t hi = vis_win_ok ? std::min(hi0, vis_hi) : hi0;
                    if (hi <= lo) continue;
                    const float dx = static_cast<float>(0.5 * (bb.minx + bb.maxx) - cam_x);
                    const float dy = static_cast<float>(0.5 * (bb.miny + bb.maxy) - cam_y);
                    const bool inside = (bb.minx >= cam_x - cull_hx && bb.maxx <= cam_x + cull_hx &&
                                         bb.miny >= cam_y - cull_hy && bb.maxy <= cam_y + cull_hy);
                    cands.push_back({ lo, hi, dx * dx + dy * dy, inside });
                    est += hi - lo;
                }
            }
            dbg_est = est;
            t_scan = prof ? prof_now_ms() - t_blk0 : 0.0;
            // 视口里有多少块砖就扩到多大：不设人为上限，否则缩得远一点屏幕就缺轨。
            // 每块砖最多产生 2 个实例（砖体 + 投影），实例缓冲按这个上限算，
            // 免得 est 是砖数、预算却是实例数，一半的屏幕被预算挡下（用户看到的"下半张黑"）。
            const size_t inst_need = (tile_lod_simple ? est : est * 2) + 8192;
            if (inst_need > inst_cap_) {
                ensure_inst_capacity(inst_need);
                tile_budget = (inst_cap_ > 6144) ? (inst_cap_ - 6144) : inst_cap_;
            }
            const bool saturated = est > tile_budget && !tiles_off;
            if (EngineConfig::get().raw("HYPERORBIT_LODDBG") && frame_idx < 6)
                std::fprintf(stderr, "[LODdbg] tiles_off=%d est=%zu budget=%zu ppu=%.3f ov_clamped=%d ov_on=%d\n",
                             tiles_off ? 1 : 0, est, tile_budget, px_per_unit, ov_clamped_ ? 1 : 0, overview_on ? 1 : 0);
            // ---------- 远景 LOD（块级合并）----------
            // 拉远超过默认视角、逐砖又超预算时，原来整屏只画概览位图（EX4096 就是一块灰板，
            // 折线走向全丢）。改成按块合并：一个块（256 砖）画一根"代表砖"，
            // 颜色 = 块内砖均色、方向 = 相邻块中心的连线、长度 = 块 bbox，
            // 仍然走砖管线（同一套 VS/PS/光照/贴图），所以密集谱能看出原来的折线走向。
            // 块数还超预算时退一级到超块（4096 砖），保证全谱均匀覆盖而不是只铺镜头附近。
            // 只在 tiles_off（超出默认视角）时启用：1.0 视角永远走原逐砖路径，像素零变化。
            // 触发条件：超出默认视角（tiles_off）并且"逐砖不划算"——要么候选数顶到预算，
            // 要么砖已经小到亚像素（<0.35px/格，此时每块 256 砖占不到 7px²，
            // 逐砖只能糊成一片，块级合并看不出区别，却省掉几十万实例）。
            const bool lod_wanted = !EngineConfig::get().raw("HYPERORBIT_LOD_OFF") &&
                                    tiles_off && (est > tile_budget || px_per_unit < 0.35);
            if (lod_wanted) {
                ensure_block_avgs(chart);
                path_order_ok = false;
                double lod_area = 0.0;
                float lod_maxext = 0.0f;
                auto blk_c = [&](size_t b, float& x, float& y) {
                    const Chart::TileBlock& t = chart.tile_blocks[b];
                    x = 0.5f * static_cast<float>(t.minx + t.maxx);
                    y = 0.5f * static_cast<float>(t.miny + t.maxy);
                };
                auto emit_lod = [&](const Chart::TileBlock& bb, uint32_t col, float dx, float dy) {
                    if (budget_blocked) return;
                    if (instances_.size() >= tile_budget) { budget_blocked = true; return; }
                    // 一个块 = 一块"填满自己 bbox 的纯色板"：
                    //   quad 的 half_ext 就是对 block bbox（PS 不裁切，但光栅化只画 quad 内部），
                    //   sc 取到"砖体在两个轴上都盖住 quad"的程度，多出来的部分自然被 quad 边界切掉，
                    //   于是每块砖 = 精确的 bbox 矩形、颜色 = 块内砖均色 ⇒ 块与块严丝合缝拼成整谱。
                    // （PS: L = 0.505*sc、w = 0.2754*sc，所以要 max(hw/0.505, hh/0.2754)。）
                    const float hw = std::max(0.55f, 0.5f * static_cast<float>(bb.maxx - bb.minx) + 0.10f);
                    const float hh = std::max(0.55f, 0.5f * static_cast<float>(bb.maxy - bb.miny) + 0.10f);
                    const float ang = (std::fabs(dx) + std::fabs(dy) > 1e-6f) ? std::atan2(dy, dx) : 0.0f;
                    InstanceData in{};
                    in.x = 0.5f * static_cast<float>(bb.minx + bb.maxx);
                    in.y = 0.5f * static_cast<float>(bb.miny + bb.maxy);
                    // 两条臂反向（d1 = ang、d2 = ang+π）⇒ PS 走"直行砖"分支，砖体是 ±L × ±w 的矩形，
                    // 两个方向都盖满 quad，多出来的被 quad 边界切掉。
                    in.rot_rad = ang + 3.14159265f;
                    in.half_w = hw;
                    in.half_h = hh;
                    // Standard（style 0）+ 未踩位：砖面 = 轨道色 × 大理石贴图（与原版砖面同一套材质）。
                    // 块级合并把每块砖的"端面暗带 + 砖缝"平均没了，实测比逐砖略亮：
                    // 1920×1080 EX4096 t=53 带区 mean 142.7（LOD）vs 127.4（逐砖）≈ ×0.89，
                    // 这里乘回去，拉远后的整体明度与原画面一致。
                    in.shape_type = -32.0f;
                    in.corner_r = std::max(hw / 0.5050f, hh / 0.2754f);
                    in.in_rot_rad = ang;
                    const float kLodSeam = 0.89f;
                    in.r = (((col >> 16) & 255u) / 255.0f) * kLodSeam;
                    in.g = (((col >> 8) & 255u) / 255.0f) * kLodSeam;
                    in.b = ((col & 255u) / 255.0f) * kLodSeam;
                    in.a = 1.0f;
                    in.br = in.bg = in.bb = in.ba = 0.0f;
                    instances_.push_back(in);
                    ++dbg_tiles_;
                    lod_area += 4.0 * static_cast<double>(hw) * static_cast<double>(hh);
                    lod_maxext = std::max(lod_maxext, std::max(hw, hh));
                };
                const size_t nb_vis = cands.size();
                // 两档：0 = 块(256 砖) / 1 = 中块(16 块 = 4096 砖)。
                // 中块是从 cands 里按 `lo >> (TILE_BLOCK_SHIFT+4)` 合并出来的，和块档共用同一份视口剔除与
                // Fade 时间窗 —— 所以它只画"当前真的有 alpha"的区段。
                // （原来块数超预算时退到 chart.tile_blocks2 那一支：那份索引本身就是 4096 砖，
                //   粒度跟中块相同，却按视口的 4096 砖大块整块发射、不看 Fade 窗 ⇒ 会把整块里
                //   此刻已经不显示（alpha=0）的砖也按块均色满不透明地铺出来。这里直接去掉那一支。）
                size_t nb_mid = 0;
                {
                    size_t last = size_t(-1);
                    for (const auto& c : cands) {
                        const size_t m = (c.lo >> Chart::TILE_BLOCK_SHIFT) >> 4;
                        if (m != last) { ++nb_mid; last = m; }
                    }
                }
                int lvl = 0;
                // 什么时候用中块：① 块数顶到实例预算（否则会一路丢砖）；② 块 quad 数超过 20 万
                // （每实例 64B，20 万实例 ≈ 12.8MB/帧过 PCIe，60fps 就是 768MB/s，明显不划算；
                //   到这个量级块 quad 本身已经 1~2px，合并成 4~8px 的中块在观感上几乎无差）。
                // 没有触发就永远走块档 —— 块档 bbox 贴得最紧、形状最准（实测 Singularity 整谱：
                // 块档 51M 面积、中块档 322M 面积，中块会把密集圈糊成实心方块，所以不能默认合并）。
                const size_t kLodMidQuadHint = 200000;
                if ((nb_vis > tile_budget || nb_vis > kLodMidQuadHint) && nb_mid <= tile_budget) lvl = 1;
                if (const char* lv = EngineConfig::get().raw("HYPERORBIT_LOD_LVL")) {
                    const int f = std::atoi(lv);
                    if (f >= 0 && f <= 1) lvl = f;
                }
                size_t lod_drop = 0;
                if (lvl == 0) {
                    for (size_t i = nb_vis; i-- > 0;) {
                        const size_t b = cands[i].lo >> Chart::TILE_BLOCK_SHIFT;
                        if (b >= chart.tile_blocks.size() || !blk_cnt_[b]) continue;
                        float cx, cy, px, py, nx, ny;
                        blk_c(b, cx, cy);
                        if (b > 0) blk_c(b - 1, px, py); else { px = cx; py = cy; }
                        if (b + 1 < chart.tile_blocks.size()) blk_c(b + 1, nx, ny); else { nx = cx; ny = cy; }
                        emit_lod(chart.tile_blocks[b], blk_avg_[b], nx - px, ny - py);
                        if (budget_blocked) { lod_drop += i; break; }
                    }
                } else {   // lvl == 1：中块（16 块 = 4096 砖）
                    auto mid_c = [&](size_t m, float& x, float& y) {
                        const Chart::TileBlock& t = blk16_box_[m];
                        x = 0.5f * static_cast<float>(t.minx + t.maxx);
                        y = 0.5f * static_cast<float>(t.miny + t.maxy);
                    };
                    size_t last_mid = size_t(-1);
                    for (size_t i = nb_vis; i-- > 0;) {
                        const size_t m = (cands[i].lo >> Chart::TILE_BLOCK_SHIFT) >> 4;
                        if (m == last_mid) continue;
                        last_mid = m;
                        if (m >= blk16_box_.size() || !blk16_cnt_[m]) continue;
                        float cx, cy, px, py, nx, ny;
                        mid_c(m, cx, cy);
                        if (m > 0) mid_c(m - 1, px, py); else { px = cx; py = cy; }
                        if (m + 1 < blk16_box_.size()) mid_c(m + 1, nx, ny); else { nx = cx; ny = cy; }
                        emit_lod(blk16_box_[m], blk16_avg_[m], nx - px, ny - py);
                        if (budget_blocked) { lod_drop += i; break; }
                    }
                }
                if (prof && lod_drop) {
                    std::fprintf(stderr, "[LOD] 块级预算顶到上限，剩余 %zu 个%s块未画（inst=%zu）\n",
                                 lod_drop, lvl == 1 ? "中" : "", instances_.size());
                }
                if (EngineConfig::get().raw("HYPERORBIT_LODDBG")) {
                    std::fprintf(stderr, "[LOD] 本帧 quad=%zu 档=%s 可见块=%zu 中块=%zu 总面积=%.0f 最大半径=%.1f (屏幕面积=%.0f)\n",
                                 instances_.size() - tile_base, lvl == 0 ? "0-块" : "1-中块",
                                 nb_vis, nb_mid, lod_area, lod_maxext,
                                 static_cast<double>(width_ * height_));
                }
            } else if (tiles_off) {
                // 拉远了但砖不多（小谱 / 整谱一屏）：照常逐砖画，概览位图只当底盘。
                // 旧行为是这里直接不画砖、整屏交给概览层，稀疏谱那条线几乎看不见。
                path_order_ok = false;
                for (size_t k = N; k-- > 0;) {
                    emit_tile(k);
                    if (budget_blocked) break;
                }
            } else if (saturated) {
                // 块数超当前容量时按“块中心离镜头多远”由近及远铺。
                // 排序键 d2 是非负 float，IEEE 位模式对非负数与数值同序，所以两趟 16 位计数排序
                // 就是它的精确升序（等价 std::sort，但是 O(n)）——原来 std::sort 在这条分支上
                // 实测 48ms，是加载/相机突变那一帧的唯一大卡顿。
                path_order_ok = false;
                static const bool sort_std = EngineConfig::get().raw("HYPERORBIT_SORTSTD") != nullptr;
                if (sort_std) {
                    std::sort(cands.begin(), cands.end(),
                              [](const Cand& a, const Cand& b) { return a.d2 < b.d2; });
                } else {
                    radix_sort_by_d2(cands);
                }
                for (const auto& c : cands) {
                    for (size_t idx = c.lo; idx < c.hi; ++idx) {
                        emit_tile(idx);
                        if (budget_blocked) break;
                    }
                    if (budget_blocked) break;
                }
            } else {
                // 原版砖块层级是索引越小越靠上（FloorMeshOld.cs:52 sortingOrder = 1000 - index*2 + 1），
                // 所以从谱尾往谱头发射：谱头最后画 = 压在最上面。事件图标紧跟所属砖块入队，
                // 前后遮挡自然跟着反过来。
                // 候选块本来就是按 b2 升序、块内 b 升序 push 进去的，lo 天然单调递增；
                // 所以"按 lo 降序"不需要排序，整体 reverse 就等价（O(n) 而不是 O(n log n)）。
                // 只有将来某处往 cands 里乱序追加时，才回退到真正的 sort。
                static const bool sort_old = EngineConfig::get().raw("HYPERORBIT_SORTOLD") != nullptr;
                bool lo_ascending = true;
                for (size_t i = 1; i < cands.size(); ++i) {
                    if (cands[i].lo <= cands[i - 1].lo) { lo_ascending = false; break; }
                }
                if (lo_ascending && !sort_old) {
                    std::reverse(cands.begin(), cands.end());
                } else {
                    std::sort(cands.begin(), cands.end(),
                              [](const Cand& a, const Cand& b) { return a.lo > b.lo; });
                }
                t_sort = prof ? prof_now_ms() - t_blk0 - t_scan : 0.0;

                // ---------- 常驻砖实例缓存 ----------
                // 砖的实例数据只取决于谱面（世界坐标、尺寸、颜色、角度），和相机/缩放无关。
                // 远景砖海（ppu<4，无图标/无色波/无 vfx）时，35 万条 × 64B = 23MB 每帧过一遍
                // PCIe 完全是白费：改成"砖下标即槽位"，第一次进视口时上传一次，之后每帧只传
                // 槽位表（4 字节/条）。绘制顺序、每个实例的字节都和旧路径一致。
                {
                    static const bool tc_off = EngineConfig::get().raw("HYPERORBIT_TCACHE_OFF") != nullptr;
                    // 6.698：谱面级 Rainbow / Volume 逐帧变，静态砖缓存不能收（避开 `color_wave`
                    //   只管 2/3/4 的旧口径）；6.706：Stripes 随砖号奇偶变，缓存只烘焙 color1 收不下，
                    //   也一并排除（见上面 color_anim 的定义）。
                    if (EngineConfig::get().raw("HYPERORBIT_TCDBG")) {
                        std::fprintf(stderr,
                                     "[TCache] gate off=%d ready=%d lod=%d icons=%d wave=%d anim=%d vfx=%d animd=%d\n",
                                     tc_off ? 1 : 0, tile_cache_ready_ ? 1 : 0,
                                     tile_lod_simple ? 1 : 0, icons_on ? 1 : 0,
                                     color_wave ? 1 : 0, tile_vfx_active ? 1 : 0, anim_on ? 1 : 0,
                                     color_anim ? 1 : 0);
                    }
                    // 6.706：`tex_mode`（谱面带任何自定义砖面贴图）必须排除常驻缓存 ——
                    //   `CacheDrawRun`（renderer_shared.h:728）只有 base/count/direct_rev/opaque，
                    //   `tc_cx_/tc_cy_/tc_flags_`（buffers.inl:135-171）不存贴图 id/scale，缓存路径
                    //   `draw_cached_tiles`（render_world.inl:2165-2167）绑的是默认 `tile_tex_h` 且不抬
                    //   `pad`（对比直发路径 render_world.inl:2226-2231 / render_present.inl:94-99）。
                    //   漏这一条 ⇒ 带贴图的砖进了缓存就被画成默认砖面/平涂（并行发射 render_tiles.inl:2126
                    //   的 `par_ok` 早就显式排除了 tex_mode，缓存路径补齐同一口径）。
                    if (!tc_off && tile_cache_ready_ && tile_lod_simple && !icons_on && !tex_mode &&
                        (!color_anim || lut_color_ok) && !tile_vfx_active &&
                        (!anim_on || (only_fade && vis_win_ok)) && !seg_mode &&
                        chart.freeroam_regions.empty()) {
                        // 紧凑数组在换谱后的第一帧就建好了（见 n_tiles 定义处），这里只确认可用
                        compact_ok = (tc_compact_n_ == n_tiles && tc_cx_.size() == n_tiles);
                        const size_t BLK_BIG = BS * SUB;   // 4096 砖一个大块（= 256KB 实例数据）
                        const size_t n_big = (n_tiles + BLK_BIG - 1) / BLK_BIG;
                        if (blk_up_chart_ != n_tiles || blk_up_chart_ptr_ != &chart) {
                            blk_up_.assign(n_big, 0);
                            blk_up_chart_ = n_tiles;
                            blk_up_chart_ptr_ = &chart;
                        }
                        const bool tc_lut = lut_color_ok && lut_len_ > 0;
                        tc_async_start(chart, tc_lut, hide_midspin, tile_lift, tc_lut ? lut_len_ : 0);

                        // 0) 消费后台线程已经预生成好的大块（主线程只做 memcpy + CopyBufferRegion）
                        std::vector<TcReadyBlock> drained;
                        uint64_t cur_gen = 0;
                        {
                            std::lock_guard<std::mutex> lk(tc_async_mu_);
                            cur_gen = tc_async_gen_;
                            if (!tc_async_ready_.empty()) {
                                const size_t take = std::min<size_t>(tc_async_ready_.size(), 8u);
                                drained.reserve(take);
                                for (size_t i = 0; i < take; ++i) {
                                    drained.push_back(std::move(tc_async_ready_[i]));
                                }
                                tc_async_ready_.erase(tc_async_ready_.begin(),
                                                      tc_async_ready_.begin() + static_cast<ptrdiff_t>(take));
                            }
                        }

                        // 1) 上传队列：视口内的块最优先，其次预取环。
                        static const size_t tc_up_cap = [] {
                            const char* s = EngineConfig::get().raw("HYPERORBIT_TC_UPBLK");
                            if (!s) return static_cast<size_t>(256);
                            long long v = std::atoll(s);
                            if (v < 1) v = 1;
                            if (v > 4096) v = 4096;
                            return static_cast<size_t>(v);
                        }();
                        static const size_t tc_up_fill = [] {
                            const char* s = EngineConfig::get().raw("HYPERORBIT_TC_FILLBLK");
                            if (!s) return static_cast<size_t>(32);
                            long long v = std::atoll(s);
                            if (v < 1) v = 1;
                            if (v > 4096) v = 4096;
                            return static_cast<size_t>(v);
                        }();
                        auto tc_trans = [&](D3D12_RESOURCE_STATES a, D3D12_RESOURCE_STATES b) {
                            D3D12_RESOURCE_BARRIER tb{};
                            tb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                            tb.Transition.pResource = tile_cache_vram_;
                            tb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                            tb.Transition.StateBefore = a;
                            tb.Transition.StateAfter = b;
                            cmd_->ResourceBarrier(1, &tb);
                        };

                        const UINT64 stage_off = static_cast<UINT64>(frame_idx) *
                                                 (blk_stage_cap_ + 1) * 4096ull * sizeof(InstanceData);
                        uint8_t* stage_slice = blk_stage_mapped_ + stage_off;
                        size_t stage_used = 0;
                        bool need_srv_restore = false;

                        if (!drained.empty()) {
                            std::vector<std::vector<InstanceData>> recycle;
                            recycle.reserve(drained.size());
                            std::vector<uint32_t> free_slots;
                            free_slots.reserve(drained.size());
                            for (auto& rb : drained) {
                                const size_t b = rb.block;
                                if (rb.slot != UINT32_MAX && tc_async_stage_) {
                                    if (rb.gen == cur_gen && b < blk_up_.size() && blk_up_[b] != 1) {
                                        if (!need_srv_restore) {
                                            tc_trans(D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
                                                     D3D12_RESOURCE_STATE_COPY_DEST);
                                            need_srv_restore = true;
                                        }
                                        const size_t lo = b * BLK_BIG;
                                        const size_t hi = std::min(n_tiles, lo + BLK_BIG);
                                        const size_t bytes = (hi - lo) * sizeof(InstanceData);
                                        cmd_->CopyBufferRegion(tile_cache_vram_, lo * sizeof(InstanceData),
                                                               tc_async_stage_,
                                                               static_cast<UINT64>(rb.slot) * 4096ull * sizeof(InstanceData),
                                                               bytes);
                                        blk_up_[b] = 1;
                                        tc_async_slot_state_[rb.slot] = 3;
                                        ++tc_async_used_slots_;
                                    } else {
                                        free_slots.push_back(rb.slot);
                                    }
                                    continue;
                                }
                                if (rb.gen == cur_gen && b < blk_up_.size() && blk_up_[b] != 1 &&
                                    stage_used < blk_stage_cap_ && rb.data.size() >= BLK_BIG) {
                                    if (!need_srv_restore) {
                                        tc_trans(D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
                                                 D3D12_RESOURCE_STATE_COPY_DEST);
                                        need_srv_restore = true;
                                    }
                                    const size_t lo = b * BLK_BIG;
                                    const size_t hi = std::min(n_tiles, lo + BLK_BIG);
                                    const size_t bytes = (hi - lo) * sizeof(InstanceData);
                                    std::memcpy(stage_slice + stage_used * BLK_BIG * sizeof(InstanceData),
                                                rb.data.data(), bytes);
                                    cmd_->CopyBufferRegion(tile_cache_vram_, lo * sizeof(InstanceData),
                                                           blk_stage_,
                                                           stage_off + static_cast<UINT64>(stage_used) * BLK_BIG * sizeof(InstanceData),
                                                           bytes);
                                    blk_up_[b] = 1;
                                    ++stage_used;
                                } else if (rb.gen == cur_gen && b < blk_up_.size() && blk_up_[b] != 1) {
                                    blk_up_[b] = 0;
                                }
                                recycle.push_back(std::move(rb.data));
                            }
                            if (!recycle.empty() || !free_slots.empty()) {
                                std::lock_guard<std::mutex> lk(tc_async_mu_);
                                for (auto& v : recycle) tc_async_pool_.push_back(std::move(v));
                                for (uint32_t s : free_slots) tc_async_slot_state_[s] = 0;
                            }
                        }

                        cache_pending.clear();
                        size_t view_need = 0;
                        for (uint32_t b : view_b2) {
                            if (b < blk_up_.size() && blk_up_[b] != 1) ++view_need;
                        }
                        const size_t quota = (view_need <= tc_up_cap) ? tc_up_cap : tc_up_fill;
                        size_t view_queued = 0;
                        for (uint32_t b : view_b2) {
                            if (b >= blk_up_.size() || blk_up_[b] == 1) continue;
                            if (cache_pending.size() >= quota) continue;
                            blk_up_[b] = 2;
                            cache_pending.push_back(b);
                            ++view_queued;
                        }
                        for (uint32_t b : pref_b2) {
                            if (cache_pending.size() >= tc_up_cap) break;
                            if (b >= blk_up_.size() || blk_up_[b] == 1 || blk_up_[b] == 2) continue;
                            blk_up_[b] = 2;
                            cache_pending.push_back(b);
                        }
                        // 2) 一帧最多补 blk_stage_cap_ - stage_used 块：超了就整帧退回旧路径（宁可慢，不许缺砖）
                        const size_t stage_rem = (blk_stage_cap_ > stage_used) ? (blk_stage_cap_ - stage_used) : 0;
                        bool ok = (view_queued == view_need) && cache_pending.size() <= stage_rem;
                        if (EngineConfig::get().raw("HYPERORBIT_TCDBG")) {
                            std::fprintf(stderr, "[TCache] async=%zu pending=%zu rem=%zu view=%zu/%zu ok=%d\n",
                                         stage_used, cache_pending.size(), stage_rem, view_queued,
                                         view_need, ok ? 1 : 0);
                        }
                        {
                            const unsigned nb = static_cast<unsigned>(
                                std::min<size_t>(cache_pending.size(), stage_rem));
                            for (size_t i = nb; i < cache_pending.size(); ++i) {
                                blk_up_[cache_pending[i]] = 0;
                            }
                            cache_pending.resize(nb);
                        }
                        if (!cache_pending.empty()) {
                            if (!need_srv_restore) {
                                tc_trans(D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
                                         D3D12_RESOURCE_STATE_COPY_DEST);
                                need_srv_restore = true;
                            }
                            const unsigned nb = static_cast<unsigned>(cache_pending.size());
                            const unsigned w = std::min<unsigned>(nb, 6u);
                            run_parallel(w, [&](unsigned t) {
                                g_par_worker = true;
                                for (unsigned i = t; i < nb; i += w) {
                                    const size_t b = cache_pending[i];
                                    const size_t lo = b * BLK_BIG;
                                    const size_t hi = std::min(n_tiles, lo + BLK_BIG);
                                    InstanceData* dst = reinterpret_cast<InstanceData*>(
                                        stage_slice + (stage_used + static_cast<size_t>(i)) * BLK_BIG * sizeof(InstanceData));
                                    std::memset(dst, 0, (hi - lo) * sizeof(InstanceData));
                                    for (size_t idx = lo; idx < hi; ++idx) {
                                        OutBuf gb;
                                        gb.p = dst + (idx - lo);
                                        gb.e = gb.p + 1;
                                        emit_tile_core(gb, idx, true, -1, tc_lut);
                                    }
                                }
                            });
                            for (unsigned i = 0; i < nb; ++i) {
                                const size_t b = cache_pending[i];
                                const size_t lo = b * BLK_BIG;
                                const size_t hi = std::min(n_tiles, lo + BLK_BIG);
                                cmd_->CopyBufferRegion(tile_cache_vram_, lo * sizeof(InstanceData),
                                                       blk_stage_,
                                                       stage_off + (stage_used + static_cast<UINT64>(i)) * BLK_BIG * sizeof(InstanceData),
                                                       (hi - lo) * sizeof(InstanceData));
                                blk_up_[b] = 1;
                            }
                            static const bool tc_verify = EngineConfig::get().raw("HYPERORBIT_TC_VERIFY") != nullptr;
                            if (tc_verify && !tc_verify_done_) {
                                const size_t b0 = cache_pending[0];
                                const size_t lo0 = b0 * BLK_BIG;
                                const size_t hi0 = std::min(n_tiles, lo0 + BLK_BIG);
                                tc_verify_block_ = b0;
                                tc_verify_bytes_.assign(
                                    stage_slice + stage_used * BLK_BIG * sizeof(InstanceData),
                                    stage_slice + stage_used * BLK_BIG * sizeof(InstanceData) + (hi0 - lo0) * sizeof(InstanceData));
                            }
                        }
                        if (need_srv_restore) {
                            tc_trans(D3D12_RESOURCE_STATE_COPY_DEST,
                                     D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
                        }

                        // 3) 前瞻异步预生成：沿轨道前进方向提前 64 个大块入队后台生成
                        {
                            size_t front_b2 = 0;
                            if (!view_b2.empty()) {
                                for (uint32_t b : view_b2) front_b2 = std::max(front_b2, static_cast<size_t>(b));
                            } else if (vis_win_ok && vis_hi > 0) {
                                front_b2 = (vis_hi - 1) / BLK_BIG;
                            }
                            const size_t q_lo = front_b2 + 1;
                            const size_t q_hi = std::min(n_big, q_lo + 64);
                            bool pushed = false;
                            if (q_lo < q_hi) {
                                std::lock_guard<std::mutex> lk(tc_async_mu_);
                                for (size_t b = q_lo; b < q_hi; ++b) {
                                    if (blk_up_[b] == 0) {
                                        blk_up_[b] = 3;
                                        tc_async_queue_.push_back(static_cast<uint32_t>(b));
                                        pushed = true;
                                    }
                                }
                            }
                            if (pushed) tc_async_cv_.notify_one();
                        }

                        // 4) 槽位表：整块在视口内且全不透明时直接按区间倒序绘制，零槽位写入；仅边界/混杂块走槽位表
                        if (ok) {
                            const double t_slot0 = prof ? prof_now_ms() : 0.0;
                            c.cache_runs.clear();
                            c.cache_runs.reserve(256);
                            size_t slots_written = 0;
                            cache_total = 0;
                            for (const auto& cd : cands) {
                                if (cd.hi <= cd.lo) continue;
                                const size_t blk_id = cd.lo / BS;
                                const bool blk_whole_ok = compact_ok &&
                                    blk_id == ((cd.hi - 1) / BS) && blk_id < tc_blk_flags_.size() &&
                                    ((tc_blk_flags_[blk_id] & 1u) != 0) &&
                                    (!hide_midspin || (tc_blk_flags_[blk_id] & 2u) == 0);
                                if (blk_whole_ok) {
                                    size_t cnt = cd.hi - cd.lo;
                                    if (cache_total + cnt > tile_budget) {
                                        cnt = (tile_budget > cache_total) ? (tile_budget - cache_total) : 0;
                                        budget_blocked = true;
                                    }
                                    if (cnt > 0) {
                                        const uint32_t top = static_cast<uint32_t>(cd.hi - 1);
                                        const bool blk_solid = (tc_blk_flags_[blk_id] & 4u) != 0;
                                        if (!c.cache_runs.empty() && c.cache_runs.back().direct_rev &&
                                            c.cache_runs.back().opaque == blk_solid &&
                                            (c.cache_runs.back().base - c.cache_runs.back().count) == top) {
                                            c.cache_runs.back().count += static_cast<uint32_t>(cnt);
                                        } else {
                                            c.cache_runs.push_back({ top, static_cast<uint32_t>(cnt), true, blk_solid });
                                        }
                                        cache_total += cnt;
                                    }
                                } else {
                                    const size_t max_add = cd.hi - cd.lo;
                                    if (slots_written + max_add > tile_slots_cap_) {
                                        if (!ensure_tile_slots_capacity(slots_written + max_add)) {
                                            budget_blocked = true;
                                            break;
                                        }
                                    }
                                    uint32_t* slots_base = tile_slots_mapped_ +
                                                           static_cast<size_t>(frame_idx) * tile_slots_cap_;
                                    SlotBuf sb;
                                    sb.p = slots_base + slots_written;
                                    sb.e = sb.p + max_add;
                                    for (size_t k = cd.hi; k-- > cd.lo;) {
                                        if (cache_total + sb.n >= tile_budget) {
                                            budget_blocked = true;
                                            break;
                                        }
                                        emit_slot_core(sb, k);
                                    }
                                    if (sb.n > 0) {
                                        const uint32_t base = static_cast<uint32_t>(slots_written);
                                        if (!c.cache_runs.empty() && !c.cache_runs.back().direct_rev &&
                                            (c.cache_runs.back().base + c.cache_runs.back().count) == base) {
                                            c.cache_runs.back().count += static_cast<uint32_t>(sb.n);
                                        } else {
                                            c.cache_runs.push_back({ base, static_cast<uint32_t>(sb.n), false, false });
                                        }
                                        slots_written += sb.n;
                                        cache_total += sb.n;
                                    }
                                }
                                if (budget_blocked) break;
                            }
                            if (prof) {
                                dbg_slot_ms_ = prof_now_ms() - t_slot0;
                                dbg_par_emit_ = dbg_slot_ms_;
                                dbg_par_merge_ = 0.0;
                            }
                            cache_slot_phys[0] = 0;
                            cache_slot_cnt[0] = cache_total;
                            cache_slot_end = slots_written;
                            cache_parts = 1;
                            if (EngineConfig::get().raw("HYPERORBIT_TCDBG")) {
                                std::fprintf(stderr,
                                             "[TCache] runs=%zu slots=%zu total=%zu\n",
                                             c.cache_runs.size(), slots_written, cache_total);
                            }
                            cache_used = true;
                            tile_extra = 0;
                            tile_parts_used = 0;
                            tile_phys_end = tile_base;
                            tile_span = 0;
                            tile_direct = false;
                            dbg_par_ = 1;
                        }
                    }
                }

                if (!cache_used) {
                    // 视口里几十万块砖时，逐砖发射是唯一的热点（其余分段都是微秒级）。
                    // 这种时候砖只有一两个像素，既没有事件图标（icons_on 要求 ppu>=9）也没有
                    // 砖体 vfx，每块砖就是一条互不相关的实例 —— 可以按候选块切成若干段，
                    // 各线程分别写进自己的数组，最后按原顺序拼起来。
                    // 输出顺序、每个字节都和单线程一致，只是不再一条线程算 36 万次。
                    const bool par_ok = !tex_mode && !icons_on && !budget_blocked && !has_disp_reorder &&
                                    cands.size() > 64 && est > 20000 &&
                                    (tile_lod_simple ? est : est * 2 + 1024) <= tile_budget;
                unsigned nt = 1;
                if (par_ok) {
                    static const unsigned par_env = [] {
                        const char* e = EngineConfig::get().raw("HYPERORBIT_PAR");
                        return e ? static_cast<unsigned>(std::atoi(e)) : 0u;
                    }();
                    // 这台机器（i5-9400F，6 核 6 线程）：去掉"写内存"之后发射只剩读，
                    // 实测 6 条最快（4.07ms），4 条要 4.82ms，7 条以上超订直接崩到 25ms。
                    // 所以默认吃满物理核，上限 6。
                    const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
                    nt = par_env ? par_env : std::clamp<unsigned>(hw, 2u, 6u);
                    if (nt > static_cast<unsigned>(cands.size() / 16)) {
                        nt = std::max(1u, static_cast<unsigned>(cands.size() / 16));
                    }
                }
                if (nt > 1) {
                    dbg_par_ = static_cast<int>(nt);
                    // 按砖数把候选块均分成 nt 段（保持段内连续，段间顺序不变）
                    std::vector<size_t> bnd(nt + 1, 0);
                    {
                        size_t total = 0;
                        for (const auto& c : cands) total += c.hi - c.lo;
                        size_t acc = 0, seg = 0;
                        bnd[0] = 0;
                        for (size_t i = 0; i < cands.size() && seg < nt; ++i) {
                            acc += cands[i].hi - cands[i].lo;
                            if (acc >= total * (seg + 1) / nt) bnd[++seg] = i + 1;
                        }
                        while (seg < nt) bnd[++seg] = cands.size();
                    }
                    std::vector<size_t> need(nt, 0);
                    size_t reserve = 0;
                    const size_t per_tile = tile_lod_simple ? 1 : 2;
                    for (unsigned t = 0; t < nt; ++t) {
                        size_t n = 0;
                        for (size_t i = bnd[t]; i < bnd[t + 1]; ++i) n += cands[i].hi - cands[i].lo;
                        need[t] = n * per_tile;
                        reserve += need[t];
                    }
                    // 直接把实例写进这一帧的 GPU 映射内存，省掉"先写内存再整段拷到 WC 内存"
                    // （那一步 23MB，实测 2.0~2.3ms，而且 PCIe 带宽是死的、多线程也压不下去）。
                    // 每段按最坏情况预留槽位（剔除只会变少不会变多），段间因此可能有空洞，
                    // 绘制时按段分别下发 SetGraphicsRootShaderResourceView + DrawInstanced。
                    const size_t tail_now = instances_.size() - tile_base;
                    const bool direct = (EngineConfig::get().raw("HYPERORBIT_EMITBUF") == nullptr) &&
                                        inst_mapped_ != nullptr && nt <= NT_MAX &&
                                        tile_base + reserve + tail_now + 6144 <= inst_cap_;
                    const double t_par0 = prof ? prof_now_ms() : 0.0;
                    if (direct) {
                        InstanceData* fdst = reinterpret_cast<InstanceData*>(
                            inst_mapped_ + static_cast<size_t>(frame_idx) * inst_cap_ * sizeof(InstanceData));
                        // 物理位置按“最坏情况”紧凑排下去（段间可能留空洞）；
                        // 逻辑起点 tile_cum 要等发射完拿到各段实际条数再算。
                        size_t acc = tile_base;
                        for (unsigned t = 0; t < nt; ++t) {
                            tile_phys[t] = acc;
                            acc += need[t];
                        }
                        run_parallel(nt, [&](unsigned t) {
                            g_par_worker = true;
                            OutBuf ob;
                            ob.p = fdst + tile_phys[t];
                            ob.e = ob.p + need[t];
                            for (size_t i = bnd[t]; i < bnd[t + 1]; ++i) {
                                for (size_t k = cands[i].hi; k-- > cands[i].lo;) {
                                    emit_tile_core(ob, k);
                                }
                            }
                            tile_cnt[t] = ob.n;
                        });
                        tile_phys_end = acc;
                        tile_direct = true;
                        tile_cum[0] = 0;
                        for (unsigned t = 0; t < nt; ++t) tile_cum[t + 1] = tile_cum[t] + tile_cnt[t];
                        tile_extra = tile_cum[nt];
                    } else {
                        if (par_buf_.size() < nt) par_buf_.resize(nt);
                        std::vector<std::vector<InstanceData>>& parts = par_buf_;
                        for (unsigned t = 0; t < nt; ++t) {
                            parts[t].clear();          // 容量跨帧保留
                            if (parts[t].capacity() < need[t]) parts[t].reserve(need[t]);
                        }
                        run_parallel(nt, [&](unsigned t) {
                            g_par_worker = true;
                            auto& dst = parts[t];
                            OutBuf ob;
                            ob.v = &dst;
                            for (size_t i = bnd[t]; i < bnd[t + 1]; ++i) {
                                for (size_t k = cands[i].hi; k-- > cands[i].lo;) {
                                    emit_tile_core(ob, k);
                                }
                            }
                        });
                        tile_cum[0] = 0;
                        for (unsigned t = 0; t < nt; ++t) {
                            tile_cnt[t] = parts[t].size();
                            tile_phys[t] = tile_base + tile_cum[t];
                            tile_cum[t + 1] = tile_cum[t] + tile_cnt[t];
                        }
                        tile_phys_end = tile_base + tile_cum[nt];
                        tile_direct = false;
                        tile_extra = tile_cum[nt];
                    }
                    const double t_par1 = prof ? prof_now_ms() : 0.0;
                    tile_parts_used = nt;
                    if (prof) { dbg_par_emit_ = t_par1 - t_par0; dbg_par_merge_ = 0.0; }
                } else {
                    for (const auto& c : cands) {
                        for (size_t k = c.hi; k-- > c.lo;) {
                            emit_tile(k);
                            if (budget_blocked) break;
                        }
                        if (budget_blocked) break;
                    }
                }
                }   // if (!cache_used)
            }
        } else {
            for (size_t k = end; k-- > start && !budget_blocked && !tiles_off;) {
                emit_tile(k);
            }
        }
        // 6.726：消失动画触发 sortingOrder 重排时，按 eff_ord 稳定排序本帧砖流并将图标转入 layer_sprites_
        if (any_order_out_of_order && path_order_ok && !cache_used && tile_extra == 0 &&
            inst_order_.size() == instances_.size() && instances_.size() > tile_base) {
            const size_t cnt = instances_.size() - tile_base;
            std::vector<size_t> perm(cnt);
            for (size_t k = 0; k < cnt; ++k) perm[k] = k;
            std::stable_sort(perm.begin(), perm.end(), [&](size_t a, size_t b) {
                return inst_order_[tile_base + a] < inst_order_[tile_base + b];
            });
            std::vector<InstanceData> tmp_inst(cnt);
            std::vector<int> tmp_ord(cnt);
            for (size_t k = 0; k < cnt; ++k) {
                tmp_inst[k] = instances_[tile_base + perm[k]];
                tmp_ord[k] = inst_order_[tile_base + perm[k]];
            }
            std::copy(tmp_inst.begin(), tmp_inst.end(), instances_.begin() + static_cast<ptrdiff_t>(tile_base));
            std::copy(tmp_ord.begin(), tmp_ord.end(), inst_order_.begin() + static_cast<ptrdiff_t>(tile_base));
            if (tex_mode && !tex_runs_.empty()) {
                struct SlotTex { int32_t tex; float scale; };
                std::vector<SlotTex> per_slot(cnt, {0, 1.0f});
                for (const auto& r : tex_runs_) {
                    const size_t rb = std::max<size_t>(r.b, tile_base) - tile_base;
                    const size_t re = std::min<size_t>(r.e, tile_base + cnt) - tile_base;
                    for (size_t s = rb; s < re; ++s) per_slot[s] = {r.tex, r.scale};
                }
                tex_runs_.clear();
                for (size_t k = 0; k < cnt; ++k) {
                    const auto stex = per_slot[perm[k]];
                    const uint32_t s0 = static_cast<uint32_t>(tile_base + k);
                    if (!tex_runs_.empty() && tex_runs_.back().e == s0 &&
                        tex_runs_.back().tex == stex.tex && tex_runs_.back().scale == stex.scale) {
                        tex_runs_.back().e = s0 + 1;
                    } else {
                        tex_runs_.push_back({s0, s0 + 1, stex.tex, stex.scale});
                    }
                }
            }
            if (!icon_draws_.empty() && icon_eff_ords.size() == icon_draws_.size()) {
                for (size_t m = 0; m < icon_draws_.size(); ++m) {
                    layer_sprites_.push_back({icon_eff_ords[m] + draw_order::kIcon, icon_draws_[m].second});
                }
                icon_draws_.clear();
            }
        }
        // 6.726：末砖 AnimateTrack 旋转增量供终点传送门继承
        c.portal_anim_drot = 0.0f;
        if (anim_on && !chart.tiles.empty()) {
            const size_t p_idx = chart.tiles.size() - 1;
            const Tile& pt = chart.tiles[p_idx];
            double px_d = pt.x, py_d = pt.y, pdrot = 0.0;
            float psc = pt.scale, pop = pt.opacity;
            apply_tile_anim(p_idx, px_d, py_d, psc, pop, pdrot, -1.0);
            c.portal_anim_drot = static_cast<float>(pdrot);
        }

        // 6.758：FreeRoam 2D 网格砖发射（scrLevelMaker.MakeFreeroamGrid / scrController.UpdateFreeroam）
        if (!chart.freeroam_regions.empty() && !tiles_off && !budget_blocked) {
            const double pitch_fr = ho::time::pitch_mul(chart.settings.song_pitch);
            const double crot0 = ho::time::beat_s(chart.settings.bpm, pitch_fr);
            const float bx_fr = (chart.settings.base_floor_w > 1e-4f) ? chart.settings.base_floor_w : 0.75f;
            const float by_fr = (chart.settings.base_floor_h > 1e-4f) ? chart.settings.base_floor_h : 0.4125f;
            const float sq = by_fr + 0.4f * (bx_fr - by_fr);
            for (size_t ridx = 0; ridx < chart.freeroam_regions.size() && !budget_blocked; ++ridx) {
                const auto& reg = chart.freeroam_regions[ridx];
                if (reg.floor < 0 || static_cast<size_t>(reg.floor) >= n_tiles) continue;
                const Tile& pt = chart.tiles[static_cast<size_t>(reg.floor)];
                float base_col[4]{};
                unpack_rgba(pt.track_color, base_col);
                const bool play_in_reg = hud.flow_play && hud.flow_freeroam_active &&
                                         hud.flow_freeroam_region == static_cast<int>(ridx);
                const int occ_gx = play_in_reg ? hud.flow_freeroam_gx : reg.start_gx;
                const int occ_gy = play_in_reg ? hud.flow_freeroam_gy : reg.start_gy;
                const bool swirl_flip = play_in_reg ? hud.flow_freeroam_swirl_flipped : false;
                const uint8_t parent_ccw = static_cast<uint8_t>((std::upper_bound(twirl_idx_.begin(), twirl_idx_.end(),
                                                                                  static_cast<uint32_t>(reg.floor)) -
                                                                 twirl_idx_.begin()) & 1u);
                const uint8_t eff_ccw = parent_ccw ^ (swirl_flip ? 1u : 0u);
                const bool is_exiting = (anim_now_ns >= reg.exit_start_ns);
                const double since_exit_start = static_cast<double>(anim_now_ns - reg.exit_start_ns) * 1e-9;
                const double since_exit_end = static_cast<double>(anim_now_ns - reg.exit_end_ns) * 1e-9;

                for (const auto& cell : reg.cells) {
                    if (cell.removed) continue;
                    const bool is_occ = (cell.gx == occ_gx && cell.gy == occ_gy);
                    double cx = static_cast<double>(cell.x);
                    double cy = static_cast<double>(cell.y);
                    float alpha = pt.opacity;
                    if (is_exiting) {
                        if (is_occ) {
                            if (play_in_reg && hud.flow_freeroam_exiting) {
                                cx = hud.flow_freeroam_x;
                                cy = hud.flow_freeroam_y;
                            } else if (reg.exit_move_dur_ns > 0) {
                                const double u_m = std::clamp(
                                    static_cast<double>(anim_now_ns - reg.exit_start_ns) /
                                    static_cast<double>(reg.exit_move_dur_ns), 0.0, 1.0);
                                const double k_m = static_cast<double>(eval_ease(reg.out_ease, u_m));
                                cx = cx + (reg.end_x - cx) * k_m;
                                cy = cy + (reg.end_y - cy) * k_m;
                            } else {
                                cx = reg.end_x;
                                cy = reg.end_y;
                            }
                            if (since_exit_end > 0.0 && crot0 > 1e-6) {
                                alpha *= static_cast<float>(std::clamp(1.0 - since_exit_end / crot0, 0.0, 1.0));
                            }
                        } else if (crot0 > 1e-6) {
                            alpha *= static_cast<float>(std::clamp(1.0 - since_exit_start / crot0, 0.0, 1.0));
                        }
                    }
                    if (alpha <= 0.001f) continue;
                    if (std::abs(cx - cam_x) > cull_hx || std::abs(cy - cam_y) > cull_hy) continue;
                    if (instances_.size() >= tile_budget) { budget_blocked = true; break; }

                    InstanceData inst{};
                    inst.x = static_cast<float>(cx);
                    inst.y = static_cast<float>(cy);
                    inst.rot_rad = 0.0f;
                    inst.in_rot_rad = static_cast<float>(PI);
                    inst.half_w = 0.95f * pt.scale * (sq / bx_fr) * reg.step;
                    inst.half_h = 0.95f * pt.scale * (sq / by_fr) * reg.step;
                    const bool lit = (anim_now_ns >= reg.enter_ns) && is_occ;
                    inst.shape_type = -static_cast<float>(static_cast<int>(pt.track_style) + (lit ? 0 : 32));
                    inst.corner_r = pt.scale * reg.step;
                    inst.r = base_col[0];
                    inst.g = base_col[1];
                    inst.b = base_col[2];
                    if (cell.is_warning) {
                        inst.r = inst.r * 0.55f + 1.0f * 0.45f;
                        inst.g = inst.g * 0.55f + 0.55f * 0.45f;
                        inst.b = inst.b * 0.55f + 0.15f * 0.45f;
                    }
                    inst.a = alpha;
                    inst.br = inst.r * 0.42f;
                    inst.bg = inst.g * 0.42f;
                    inst.bb = inst.b * 0.42f;
                    inst.ba = alpha;
                    instances_.push_back(inst);

                    if (cell.is_swirl && icons_on) {
                        const int sbs = BS_SWIRL_BLUE;
                        const GpuTexture& gt = builtin_sprites_[sbs];
                        if (gt.res && gt.orig_w > 0 && gt.orig_h > 0) {
                            const float ihw = static_cast<float>(gt.orig_w) * pt.scale * reg.step / (3.0f * 340.0f);
                            const float ihh = static_cast<float>(gt.orig_h) * pt.scale * reg.step / (3.0f * 340.0f);
                            const BuiltinSpriteDraw sd{static_cast<int>(gt.srv_slot),
                                                       static_cast<float>(cx), static_cast<float>(cy),
                                                       eff_ccw ? -ihw : ihw, ihh, 0.0f,
                                                       1.0f, 1.0f, 1.0f, alpha, 0};
                            if (path_order_ok && !icon_on_top) icon_draws_.emplace_back(instances_.size(), sd);
                            else world_sprites_.push_back(sd);
                        }
                    }
                }
            }
        }
}

// build_decos —— 旧 render.inl 2434-3209,3212-3469
