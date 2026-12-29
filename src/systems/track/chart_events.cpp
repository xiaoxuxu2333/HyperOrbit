// systems/track/chart_events.cpp — 原始事件 → 运行时结构（6.667 从 chart.cpp 搬出）
//
//   这一段是「读半边」之后的纯换算：相机/闪光/震屏/背景/泛光/滤镜/轨道/贴图/装饰/文字/声音…
//   每个事件类型一个小循环，最后把带 tag 的事件汇进 tagged_actions。全部只读 raws、只写 out。
//   顺序有意义：同类事件按时间稳定排序，tag 表按 tag 名排。
#include "systems/track/chart_internal.h"
#include "systems/track/chart_raw.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <unordered_set>
#include <utility>

#include "config.h"
#include "systems/time/time.h"

static void dump_bloom_events(const Chart& c);   // 定义在文件末尾（HYPERORBIT_DUMPBLOOM）

// 6.739：SetParticle 的"参数补间表"生成器。**同一份算法**同时喂两处：
//   1) 烘焙进 Decoration::p_twens（时间轴直接读，行为不变）；
//   2) Chart::particle_set_events 的逐事件副本（tag 手动重放用）。
//   SRC: ffxSetParticlePlus.cs:128-241 —— 每个出现过的参数各自一条 DOTween，起点=事件时刻当前值，
//   终点=to，时长=duration，缓动=eventEase。顺序必须稳定（p_twens 依赖 t0 升序 + 同刻按字段顺序）。
static void ho_particle_twens(const RawSetParticleEv& sp, double t0, double dur, std::vector<ParticleTween>& dst) {
    auto push = [&](uint8_t f, float to) { dst.push_back({t0, dur, f, sp.ease, to}); };
    if (sp.has_rate) push(PF_RATE, static_cast<float>(std::llround(sp.rate)));   // :286 GetInt
    if (sp.has_life) {
        push(PF_LIFE, static_cast<float>(sp.life));
        push(PF_LIFE_LO, static_cast<float>(sp.life_lo));
        push(PF_LIFE_HI, static_cast<float>(sp.life_hi));
    }
    if (sp.has_drag) {
        dst.push_back({t0, 0.0, PF_DRAG0, sp.ease, static_cast<float>(sp.drag0)});
        dst.push_back({t0, 0.0, PF_DRAG1, sp.ease, static_cast<float>(sp.drag1)});
    }
    if (sp.has_size) {   // :281 ToRandomCurve(0.01f) → 世界单位直径
        push(PF_SIZE_LO, static_cast<float>(sp.size_lo * 0.01));
        push(PF_SIZE_HI, static_cast<float>(sp.size_hi * 0.01));
    }
    if (sp.has_sol) {    // :160-165 非补间直接赋值 ⇒ dur=0 的瞬时切换
        dst.push_back({t0, 0.0, PF_SOL0, sp.ease, static_cast<float>(sp.sol0 / 100.0)});
        dst.push_back({t0, 0.0, PF_SOL1, sp.ease, static_cast<float>(sp.sol1 / 100.0)});
    }
    if (sp.has_vel) {
        push(PF_VX_MEAN, static_cast<float>(0.5 * (sp.vx0 + sp.vx1)));
        push(PF_VX_HALF, static_cast<float>(0.5 * std::fabs(sp.vx1 - sp.vx0)));
        push(PF_VY_MEAN, static_cast<float>(0.5 * (sp.vy0 + sp.vy1)));
        push(PF_VY_HALF, static_cast<float>(0.5 * std::fabs(sp.vy1 - sp.vy0)));
    }
    if (sp.has_radius) push(PF_SPREAD, static_cast<float>(sp.radius));
    if (sp.has_max) push(PF_MAX, static_cast<float>(sp.maxp));
    if (sp.has_sim) push(PF_SIM, static_cast<float>(sp.sim));   // :287 直接写，不除 100（原版就不一致）
    if (sp.has_arc) push(PF_ARC, static_cast<float>(sp.arc));
    if (sp.has_color) {
        auto ub = [](uint32_t c) { return static_cast<float>((c >> 16) & 0xFF); };
        auto ug = [](uint32_t c) { return static_cast<float>((c >> 8) & 0xFF); };
        auto ur = [](uint32_t c) { return static_cast<float>(c & 0xFF); };
        auto ua = [](uint32_t c) { return static_cast<float>((c >> 24) & 0xFF); };
        push(PF_C_R, ur(sp.color) / 255.0f);
        push(PF_C_G, ug(sp.color) / 255.0f);
        push(PF_C_B, ub(sp.color) / 255.0f);
        push(PF_C_A, ua(sp.color) / 255.0f);
    }
    if (sp.has_rotot) {
        push(PF_ROTOT_LO, static_cast<float>(sp.rotot_lo));
        push(PF_ROTOT_HI, static_cast<float>(sp.rotot_hi));
    }
}

// 6.744：原版 scnGame.cs:1060-1083 的收编判定 —— 起始砖的九槽（已按 schema 默认/兜底归一）与事件
//   eventTag 做**整串相等**比较，`!IsNoneConditionalTag(槽值)` 才参与。与旧 cond_owned 的两点差别：
//   ① 空串槽（谱面显式写 ""）不是 none 哨兵（noneTags 不含 ""），会匹配 eventTag=="" 的事件；
//   ② 槽缺键 == "NONE"，不是 ""（Decode 填 schema 默认，LevelEditorProperties.json）。
void chart_build_cond_owned(Chart& out, const std::vector<ho::parse::RawCondEv>& raw_conds) {
    out.cond_owned.clear();
    const size_t nt = out.tiles.size();
    for (const auto& rc : raw_conds) {
        const int32_t f = (rc.floor < 0) ? 0
                        : (static_cast<size_t>(rc.floor) >= nt ? static_cast<int32_t>(nt) - 1 : rc.floor);
        std::string sl[9];
        cond_resolve_slots(rc, sl);
        for (const std::string& s : sl) {
            if (!cond_none_tag(s)) out.cond_owned.emplace_back(f, s);   // 空串也收（原版语义）
        }
    }
    std::sort(out.cond_owned.begin(), out.cond_owned.end());
    out.cond_owned.erase(std::unique(out.cond_owned.begin(), out.cond_owned.end()), out.cond_owned.end());
}

void chart_build_runtime_events(Chart& out, const ChartRawEvents& raws, double pitch_mul) {
    auto& hides = raws.hides;
    auto& raw_cams = raws.raw_cams;
    auto& raw_flashes = raws.raw_flashes;
    auto& raw_shakes = raws.raw_shakes;
    auto& raw_bgs = raws.raw_bgs;
    auto& raw_setparticles = raws.raw_setparticles;
    auto& raw_emitparticles = raws.raw_emitparticles;
    auto& raw_blooms = raws.raw_blooms;
    auto& raw_fps = raws.raw_fps;
    auto& raw_scale_planets = raws.raw_scale_planets;
    auto& raw_scale_radii = raws.raw_scale_radii;
    auto& raw_moves = raws.raw_moves;
    auto& raw_recolors = raws.raw_recolors;
    auto& raw_filters = raws.raw_filters;
    auto& raw_screen_tiles = raws.raw_screen_tiles;
    auto& raw_halls = raws.raw_halls;
    auto& raw_move_decos = raws.raw_move_decos;
    auto& raw_repeats = raws.raw_repeats;
    auto& raw_scrolls = raws.raw_scrolls;
    auto& raw_conds = raws.raw_conds;
    auto& raw_inputs = raws.raw_inputs;
    auto& raw_sounds = raws.raw_sounds;
    auto& raw_holdsounds = raws.raw_holdsounds;
    auto& raw_dims = raws.raw_dims;
    auto& raw_taps = raws.raw_taps;
    auto& raw_icons = raws.raw_icons;
    auto& raw_hudtexts = raws.raw_hudtexts;
    auto& raw_set_texts = raws.raw_set_texts;
    auto& raw_set_objects = raws.raw_set_objects;
    auto& raw_checks = raws.raw_checks;
    auto& raw_autoplays = raws.raw_autoplays;

    // ---- RecolorTrack 的 startTile/endTile 区间覆盖 ----
    // SRC: ADOFAI v15 的 RecolorTrack 是所有砖色/砖风格的常规入口，语义是"区间内每块砖"：
    //   startTile/endTile = [offset, ThisTile|Start|End]，区间内砖用该事件的 color/style。
    //   上面的 tiles 循环只实现了 ChangeTrack 的「单点 + 从此往后」累积语义，
    //   所以此前 RecolorTrack 只被当作 tag 事件（tagged_actions）处理，静态砖色完全没吃到它
    //   —— SUPERMIX 的「tile 0..512 = Blink/Neon」就因此整段丢掉了 Neon 线框。
    // 这里按区间逐砖覆盖（事件顺序 = 后者覆盖前者），不改任何已有 ChangeTrack 路径。
    // 段参数：RecolorTrack 与 ChangeTrack 共用 trackColor* 那一组字段
    //   （ffxRecolorFloorPlus.cs:137-151），所以 Blink 双色 / 色波 / animDuration 也要一起写进 ColorSeg，
    //   否则砖面永远只画 color1（原版 scrFloor.Update:1244-1288 用的是整组）。
    // 分工：本段只做「静态烘焙」——type=0 且 duration≤0 时把颜色直接写进砖；duration>0 的线性
    //   过渡、Stripes 的双色交替与 type≥2 的五类波形都留给渲染端的运行时 u（6.642/6.643/6.645）。
    const size_t n_tiles = out.tiles.size();
    static const bool no_recolor_apply = EngineConfig::get().norc;   // 诊断：关掉 RecolorTrack 区间覆盖（含 ColorSeg）
    // 6.699 / 6.709：RecolorTrack 的 trackTexture —— 解析为 Chart::track_textures 1 基下标
    //   （0 = 本事件不改贴图 id；scale 0 = 不改 scale）。
    std::vector<int32_t> rc_tex_ids(raw_recolors.size(), 0);
    std::vector<float> rc_tex_scales(raw_recolors.size(), 0.0f);
    std::vector<uint8_t> rc_has_tex(raw_recolors.size(), 0);
    auto resolve_rc_tex = [&](const std::string& name) -> int32_t {
        if (name.empty()) return 0;
        auto it = std::find(out.track_textures.begin(), out.track_textures.end(), name);
        if (it == out.track_textures.end()) {
            out.track_textures.push_back(name);
            return static_cast<int32_t>(out.track_textures.size());
        }
        return static_cast<int32_t>(it - out.track_textures.begin()) + 1;
    };
    for (size_t rc_idx = 0; rc_idx < raw_recolors.size(); ++rc_idx) {
        const auto& rc = raw_recolors[rc_idx];
        const bool tex_op = rc.has_tex && !rc.tex.empty();
        const bool txs_op = rc.has_tex_scale && rc.tex_scale > 0.0f;
        if (!tex_op && !txs_op) continue;
        rc_has_tex[rc_idx] = 1;
        rc_tex_ids[rc_idx] = tex_op ? resolve_rc_tex(rc.tex) : 0;   // 0 = 本事件不改贴图 id
        rc_tex_scales[rc_idx] = txs_op ? rc.tex_scale : 0.0f;      // 0 = 本事件不改 scale
    }

    // SRC: scnGame.cs:1357-1375 —— 绑定了装饰 hitboxEventTag 的事件设 runManually=true，不进时间轴自动触发
    // 6.745：原版注册条件是 useHitbox = (hitbox != None)（scrDecoration.cs:174 / :812-830）—— Kill 与 Event
    //   两类都注册 hitboxEventTag（只要 hitbox 键存在且非 None）；hitboxEventTag 空串则回落成 "NO TAG"
    //   （scrDecoration.cs:817-821 `Split(' ', RemoveEmptyEntries)` 为空 → new[]{"NO TAG"}）。
    out.hitbox_owned_tags.clear();
    for (const auto& d : out.decorations) {
        if (d.hitbox_type != 0) {
            if (d.hitbox_event_tags.empty()) out.hitbox_owned_tags.push_back("NO TAG");
            for (const auto& ht : d.hitbox_event_tags) {
                if (!ht.empty()) out.hitbox_owned_tags.push_back(ht);
            }
        }
    }
    std::sort(out.hitbox_owned_tags.begin(), out.hitbox_owned_tags.end());
    out.hitbox_owned_tags.erase(std::unique(out.hitbox_owned_tags.begin(), out.hitbox_owned_tags.end()),
                                out.hitbox_owned_tags.end());

    // 6.745：SetInputEvent 的 targetEventTag 捕获表（按组件砖；ffxSetInputEventPlus.cs:26-39）。
    //   raw_inputs 已按 RepeatEvents 展开：exec_cur 副本的 .floor 是目标砖（组件就挂在目标砖上），其余副本保持
    //   起始砖 —— 与 ApplyEvent 的 `component = floors[num]`（num = customFloorID ?? evnt.floor）一一对应。
    out.input_captures.clear();
    {
        const size_t nt_cap = out.tiles.size();
        auto clamp_cap = [&](int32_t f) -> int32_t {
            if (f < 0) return 0;
            if (nt_cap == 0) return 0;
            if (static_cast<size_t>(f) >= nt_cap) return static_cast<int32_t>(nt_cap) - 1;
            return f;
        };
        for (const auto& ri : raw_inputs) {
            if (ri.tag.empty()) continue;
            out.input_captures.emplace_back(clamp_cap(ri.floor), ri.tag);
        }
        std::sort(out.input_captures.begin(), out.input_captures.end());
        out.input_captures.erase(std::unique(out.input_captures.begin(), out.input_captures.end()),
                                 out.input_captures.end());
    }
    // 6.745：StartEffectWithOffset 延迟（ffxPlusBase.cs:105-114）——
    //   delay = 60/bpm_base/pitch * floor.speed * (degreeOffset/180)
    //   degreeOffset 换算成我们的量：(t_ns - tiles[floor].t_ns) = (degreeOffset/180) * 60e9/(|tiles[floor].bpm|*pitch)
    //   floor.speed = |tiles[floor].bpm| / bpm_base ⇒ delay = (t_ns - tiles[floor].t_ns) * floor.speed²。
    auto clamp_fl_ev = [&](int32_t f) -> int32_t {
        const size_t nt_c = out.tiles.size();
        if (f < 0) return 0;
        if (nt_c == 0) return 0;
        if (static_cast<size_t>(f) >= nt_c) return static_cast<int32_t>(nt_c) - 1;
        return f;
    };
    auto delay_of = [&](int32_t fl, int64_t t_ns) -> int64_t {
        if (out.tiles.empty()) return 0;
        const int32_t f = clamp_fl_ev(fl);
        double ab = std::abs(out.tiles[static_cast<size_t>(f)].bpm);
        if (ab < 1e-6) ab = 100.0;
        double bl = std::abs(out.settings.bpm);
        if (bl < 1e-6) bl = 100.0;
        const double spd = ab / bl;
        const double d = static_cast<double>(t_ns - out.tiles[static_cast<size_t>(f)].t_ns) * spd * spd;
        return (d > 0.0) ? static_cast<int64_t>(d) : 0;
    };
    auto delay_of_raw = [&](int32_t raw_fl, double ao_deg) -> int64_t {
        if (out.tiles.empty()) return 0;
        const int32_t f = clamp_fl_ev(raw_fl);
        double ab = std::abs(out.tiles[static_cast<size_t>(f)].bpm);
        if (ab < 1e-6) ab = 100.0;
        double bl = std::abs(out.settings.bpm);
        if (bl < 1e-6) bl = 100.0;
        const double beat_ns = ho::time::beat_ns(ab, pitch_mul);
        const double spd = ab / bl;
        const double d = (ao_deg / 180.0) * beat_ns * spd * spd;
        return (d > 0.0) ? static_cast<int64_t>(d) : 0;
    };

    out.camera_events.reserve(raw_cams.size());
    for (const auto& rc : raw_cams) {
        size_t fl = (rc.floor < 0) ? 0 : (static_cast<size_t>(rc.floor) >= n_tiles ? n_tiles - 1 : static_cast<size_t>(rc.floor));
        out.tiles[fl].icon_flags |= ICON_CAMERA;
        double abs_bpm = std::abs(out.tiles[fl].bpm);
        if (abs_bpm < 1e-6) abs_bpm = 100.0;
        // 6.640：每拍纳秒归时间系统（原来是第 2 份自算式，与 floor_time_info 各写一遍）
        const double beat_ns = ho::time::beat_ns(abs_bpm, pitch_mul);
        int64_t ao_ns = static_cast<int64_t>((rc.angle_offset / 180.0) * beat_ns);
        if (out.event_manual(rc.floor, rc.origin_floor, rc.event_tag)) continue;   // 6.742 / 6.744：起始砖
        CameraEvent ce{};
        ce.floor = static_cast<int32_t>(fl);
        ce.t_ns = out.tiles[fl].t_ns + ao_ns;
        ce.duration_ns = static_cast<int64_t>(rc.duration_beats * beat_ns);
        ce.relative_to = rc.rel;
        ce.ease = rc.ease;
        ce.has_pos = rc.has_pos;
        ce.has_rot = rc.has_rot;
        ce.has_zoom = rc.has_zoom;
        ce.pos_x = rc.pos_x;
        ce.pos_y = rc.pos_y;
        ce.rot = rc.rot;
        ce.zoom = rc.zoom;
        out.camera_events.push_back(ce);
    }

    // **必须按绝对起始时间排序**（同刻保持文件顺序）。
    // 原版 ffxPlusBase 是「每个事件在自己的 StartTime 上启动一条 DOTween」，与列表顺序无关；
    // 而我们是顺序游标（`while (evs[idx].t_ns <= t) ...`），列表一旦乱序就会把「时间更早但排在后面」
    // 的事件压到光标追上时才处理 —— 本谱 floor 4325/4352 的 MoveCamera 在 JSON 里就是 8 条乱序
    // （t = 86.2261/86.4631/86.7002/86.9372 的 dur0 与 dur16 交错排列），乱序导致 86.56 的 zoom
    // 被「迟到 0.24 s 的 dur0 zoom=311」反复踩回 311（实测 86.55/86.70/86.90 全是 311、原版 366）。
    std::stable_sort(out.camera_events.begin(), out.camera_events.end(),
                     [](const CameraEvent& a, const CameraEvent& b) { return a.t_ns < b.t_ns; });

    // HYPERORBIT_CAMDBG=86.0,87.4 —— 打印该时间窗内的相机事件真值（排位/时长/字段），
    // 用于钉「同一 floor 上 duration=0 + duration=N 的同 tag 对」到底有没有都进表。
    if (const char* e = EngineConfig::get().raw("HYPERORBIT_CAMDBG")) {
        double lo = 85.9, hi = 87.5;
        if (std::sscanf(e, "%lf,%lf", &lo, &hi) != 2) { lo = 85.9; hi = 87.5; }
        for (size_t i = 0; i < out.camera_events.size(); ++i) {
            const CameraEvent& c = out.camera_events[i];
            double t = c.t_ns / 1e9;
            bool in_win = (t >= lo && t <= hi);
            bool in_fl = (c.floor >= 4290 && c.floor <= 4420);
            if (!in_win && !in_fl) continue;            std::fprintf(stderr, "[CamEv] i=%zu t=%.4f fl=%d dur=%.4f pos=%d rot=%d(%.2f) zoom=%d(%.1f) rel=%d ease=%d\n",
                         i, t, c.floor, c.duration_ns / 1e9, static_cast<int>(c.has_pos),
                         c.has_rot ? 1 : 0, c.rot, c.has_zoom ? 1 : 0, c.zoom,
                         static_cast<int>(c.relative_to), static_cast<int>(c.ease));
        }
    }

    auto floor_time_info = [&](int32_t raw_fl, double ao_deg, double dur_beats, int64_t& t_ns_out, int64_t& dur_ns_out, int32_t& clamped_fl) {
        size_t fl = (raw_fl < 0) ? 0 : (static_cast<size_t>(raw_fl) >= n_tiles ? n_tiles - 1 : static_cast<size_t>(raw_fl));
        clamped_fl = static_cast<int32_t>(fl);
        double abs_bpm = std::abs(out.tiles[fl].bpm);
        if (abs_bpm < 1e-6) abs_bpm = 100.0;
        // 6.640：每拍纳秒归时间系统（唯一实现 ho::time::beat_ns；截断语义保留在调用点）
        const double beat_ns = ho::time::beat_ns(abs_bpm, pitch_mul);
        // SRC: ffxPlusBase.cs:119 `startTime = component.entryTime + (degreeOffset / 180f) * (60f / (bpm * component.speed))`
        //   已按反编译源码确认：原版即是单砖 bpm*speed 口径（无跨砖累加），与下面 ao_ns 完全一致。
        int64_t ao_ns = static_cast<int64_t>((ao_deg / 180.0) * beat_ns);
        t_ns_out = out.tiles[fl].t_ns + ao_ns;
        dur_ns_out = std::max<int64_t>(0, static_cast<int64_t>(dur_beats * beat_ns));
    };

    auto resolve_tile_ref = [&](int32_t base_fl, int32_t off, uint8_t rel) -> int32_t {
        int32_t r = off;
        if (rel == 0) r = base_fl + off;
        else if (rel == 1) r = off;
        else r = static_cast<int32_t>(n_tiles - 1) + off;
        return std::clamp(r, 0, static_cast<int32_t>(n_tiles - 1));
    };

    auto cmp_t = [](const auto& a, const auto& b) { return a.t_ns < b.t_ns; };
    auto dur_from_beats = [&](int32_t raw_fl, double beats) -> int64_t {
        int64_t t = 0, d = 0; int32_t fl = 0;
        floor_time_info(raw_fl, 0.0, beats, t, d, fl);
        return d;
    };

    // 6.742：条件事件解析前移到各表解析之前（粒子烘焙要用 cond_owned）；
    //   原版 scnGame.cs:993-1012 也是在建效果之前就把 dictionary2 建好。
    out.cond_events.reserve(raw_conds.size());
    for (const auto& rc : raw_conds) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rc.floor, rc.angle_offset, 0.0, t_ns, dur_ns, fl);
        ConditionalEv ce{};
        ce.t_ns = t_ns; ce.floor = fl;
        // 6.744：九槽统一走 cond_resolve_slots（raw_events.h）—— 缺键→schema 默认 "NONE"、中间六槽
        //   `NullIfEmptyConditionalTag() ?? 兜底(read-only 场景 hitTag/barelyTag/missTag)`；
        //   与 cond_owned 用同一份规则，避免"派发"与"收编"两套口径。
        std::string sl[9];
        cond_resolve_slots(rc, sl);
        ce.perfect = sl[0]; ce.early = sl[1]; ce.late = sl[2];
        ce.very_early = sl[3]; ce.very_late = sl[4];
        ce.too_early = sl[5]; ce.too_late = sl[6];
        ce.loss = sl[7]; ce.oncp = sl[8];
        out.cond_events.push_back(std::move(ce));
    }
    if (!std::is_sorted(out.cond_events.begin(), out.cond_events.end(), cmp_t)) std::stable_sort(out.cond_events.begin(), out.cond_events.end(), cmp_t);
    // 6.737：floor → 条件事件下标表（同一 floor 多条时后者生效，与原版"dictionary2[floor] 只留一条"同义）
    out.cond_floor_index.clear();
    out.cond_floor_index.reserve(out.cond_events.size());
    for (int32_t i = 0; i < static_cast<int32_t>(out.cond_events.size()); ++i) {
        out.cond_floor_index.emplace_back(out.cond_events[static_cast<size_t>(i)].floor, i);
    }
    std::stable_sort(out.cond_floor_index.begin(), out.cond_floor_index.end(),
                     [](const std::pair<int32_t, int32_t>& a, const std::pair<int32_t, int32_t>& b) {
                         return a.first < b.first;
                     });
    {
        size_t w = 0;
        for (size_t r = 0; r < out.cond_floor_index.size(); ++r) {
            if (w > 0 && out.cond_floor_index[w - 1].first == out.cond_floor_index[r].first) out.cond_floor_index[w - 1] = out.cond_floor_index[r];
            else out.cond_floor_index[w++] = out.cond_floor_index[r];
        }
        out.cond_floor_index.resize(w);

    // 6.742：被 SetConditionalEvents 某个槽收编的 (floor, tag) —— 这些效果原版不进时间轴
    //   （scnGame.cs:1790-1819：conditionalInfo 置位 → triggered=true 且不进 scrVfxPlus.effects），
    //   只由判定槽播放。提前建好，下面的解析循环逐个打 manual_only。
    // 6.742（6.744 起重构）：cond_owned 已由 chart.cpp 在 RepeatEvents 展开前用
    //   chart_build_cond_owned 建好（展开要查"是否已被收编"），这里不再重建。

    out.flash_events.reserve(raw_flashes.size());
    for (const auto& rf : raw_flashes) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rf.floor, rf.angle_offset, rf.duration_beats, t_ns, dur_ns, fl);
        out.flash_events.push_back({t_ns, dur_ns, rf.start_color, rf.end_color, static_cast<float>(rf.start_opacity / 100.0), static_cast<float>(rf.end_opacity / 100.0), rf.plane, rf.ease, {0, 0}, out.event_manual(rf.floor, rf.origin_floor, rf.event_tag)});
    }
    if (!std::is_sorted(out.flash_events.begin(), out.flash_events.end(), cmp_t)) std::stable_sort(out.flash_events.begin(), out.flash_events.end(), cmp_t);

    out.shake_events.reserve(raw_shakes.size());
    for (const auto& rs : raw_shakes) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rs.floor, rs.angle_offset, rs.duration_beats, t_ns, dur_ns, fl);
        out.shake_events.push_back({t_ns, dur_ns, static_cast<float>(rs.strength), static_cast<float>(rs.intensity), rs.fade_out, rs.ease, {0, 0}, out.event_manual(rs.floor, rs.origin_floor, rs.event_tag)});
    }
    if (!std::is_sorted(out.shake_events.begin(), out.shake_events.end(), cmp_t)) std::stable_sort(out.shake_events.begin(), out.shake_events.end(), cmp_t);

    out.bg_color_events.reserve(raw_bgs.size());
    for (const auto& rb : raw_bgs) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rb.floor, rb.angle_offset, 0.0, t_ns, dur_ns, fl);
        out.bg_color_events.push_back({t_ns, rb.color, rb.has_image ? 1u : 0u,
                                       rb.image_id, rb.image_color, rb.display_mode, rb.lock_rot,
                                       rb.loop_bg, rb.scaling, rb.orig_w, rb.orig_h,
                                       rb.image_smoothing, rb.parallax_x, rb.parallax_y,
                                       out.event_manual(rb.floor, rb.origin_floor, rb.event_tag),
                                       rb.event_tag, fl, rb.origin_floor});
    }
    if (!std::is_sorted(out.bg_color_events.begin(), out.bg_color_events.end(), cmp_t)) std::stable_sort(out.bg_color_events.begin(), out.bg_color_events.end(), cmp_t);

    // 粒子发射器的开火时刻：autoPlay=true → 0 秒；否则取最早匹配的 SetParticle(Start)；
    // 一个都没匹配上就当作永不发射（原版里这种发射器就是静默的）。
    {
        auto tag_hit = [](const std::string& deco_tags, const std::string& ev_tags) {
            size_t i = 0;
            while (i < ev_tags.size()) {
                while (i < ev_tags.size() && ev_tags[i] == ' ') ++i;
                size_t j = i;
                while (j < ev_tags.size() && ev_tags[j] != ' ') ++j;
                if (j > i) {
                    std::string one = deco_tags;   // 两边都是空格分隔的多 tag 串，任意一个重合即命中
                    std::string target = ev_tags.substr(i, j - i);
                    size_t k = 0;
                    while (k < one.size()) {
                        while (k < one.size() && one[k] == ' ') ++k;
                        size_t l = k;
                        while (l < one.size() && one[l] != ' ') ++l;
                        if (l > k && one.compare(k, l - k, target) == 0) return true;
                        k = l;
                    }
                }
                i = j;
            }
            return false;
        };
        // SRC: scrDecoration.cs:924 —— croppedPivotOffset = raw / 100（标准 PPU=100 世界单位），
        //   本引擎 1 单位 = 1 砖间距，再除以 tile_size 归一化。
        const float inv_crop = 1.0f / (100.0f * std::max(0.1f, out.settings.tile_size));
        for (auto& d : out.decorations) {
            d.crop_pivot_x *= inv_crop;
            d.crop_pivot_y *= inv_crop;
        }
        // 6.739：SetParticle / EmitParticle 的逐事件副本（tag 手动重放的前提）。
        //   与下面的烘焙共用 ho_particle_twens，两处算法只有一份；这一轮不改任何渲染路径。
        out.particle_set_events.clear();
        out.particle_emit_events.clear();
        for (const auto& sp : raw_setparticles) {
            if (!sp.active || sp.tag.empty()) continue;
            int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
            floor_time_info(sp.floor, sp.angle_offset, sp.duration_beats, t_ns, dur_ns, fl);
            ParticleSetEv ev{};
            ev.tag = sp.tag;
            ev.event_tag = sp.event_tag;
            ev.t_ns = t_ns;
            ev.dur_ns = dur_ns;
            ev.has_mode = sp.has_mode;
            ev.mode = sp.mode;
            ev.floor = fl;            // 6.742
            ev.origin_floor = sp.origin_floor;
            ev.has_shape = sp.has_shape; ev.shape = sp.shape;
            ev.has_arcmode = sp.has_arcmode; ev.arc_mode = sp.arc_mode;
            ev.has_lockrot = sp.has_lockrot; ev.lock_rot = sp.lock_rot;
            ev.has_lockscale = sp.has_lockscale; ev.lock_scale = sp.lock_scale;
            ev.has_col_over = sp.has_col_over;
            ev.alpha_keys = sp.alpha_keys;
            ev.color_keys = sp.color_keys;
            ho_particle_twens(sp, static_cast<double>(t_ns) / 1e9, static_cast<double>(dur_ns) / 1e9, ev.twens);
            out.particle_set_events.push_back(std::move(ev));
        }
        for (const auto& ep : raw_emitparticles) {
            if (ep.tag.empty() || ep.count <= 0) continue;
            int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
            floor_time_info(ep.floor, ep.angle_offset, 0.0, t_ns, dur_ns, fl);
            ParticleEmitEv ev{};
            ev.tag = ep.tag;
            ev.event_tag = ep.event_tag;
            ev.t_ns = t_ns;
            ev.count = ep.count;
            ev.floor = fl;            // 6.742
            ev.origin_floor = ep.origin_floor;
            out.particle_emit_events.push_back(std::move(ev));
        }
        for (auto& d : out.decorations) {
            if (d.kind != 2) continue;
            // ---- 单位换算（vfx.cpp 粒子位置 rx,ry 为砖距单位，1 砖 = 1.0；p_spread/velocity 直接以砖距为单位）----
            // SRC: scrParticleDecoration.cs:168,177-178 乘 tileSize 仅因 Unity 世界坐标为 1 砖 = tileSize 单位。
            // 实测语料里 1520 条 AddParticle 都显式写了 autoPlay；缺键时按 schema default（autoPlay=true，
            // 见 LevelEditorProperties.json）走 chart.h 的 p_auto=1。targetMode 三态时间线统一走 p_modes。
            float first_start = -1.0f;
            d.p_modes.clear();
            d.p_twens.clear();
            d.p_bursts.clear();
            d.p_shape_evs.clear();
            d.p_arcmode_evs.clear();
            d.p_colover_evs.clear();
            for (const auto& sp : raw_setparticles) {
                if (!sp.active) continue;   // scnGame.cs:1015 active:false 的事件原版不执行
                if (sp.tag.empty()) continue;
                if (!tag_hit(d.tag, sp.tag)) continue;
                int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
                floor_time_info(sp.floor, sp.angle_offset, sp.duration_beats, t_ns, dur_ns, fl);
                if (out.event_manual(sp.floor, sp.origin_floor, sp.event_tag)) continue;   // 6.742：被条件槽收编 → 不进烘焙（原版不进 effects）
                const double t0 = static_cast<double>(t_ns) / 1e9;
                const double sec = static_cast<double>(t_ns) / 1e9;
                if (sp.has_mode) {
                    if (sp.mode == 0) {
                        if (first_start < 0.0f || sec < first_start) first_start = static_cast<float>(sec);
                    }
                    // SRC: ffxSetParticlePlus.cs:113-127 —— 三态时间线（同一 tag 可以反复 Start/Stop）
                    d.p_modes.push_back({t0, sp.mode});
                }
                // SRC: :128-241 —— 每个出现过的参数各自一条 DOTween（起点=事件时刻当前值，终点=to）
                //   6.739：算法抽到 ho_particle_twens，与 Chart::particle_set_events 共用一份
                ho_particle_twens(sp, t0, static_cast<double>(dur_ns) / 1e9, d.p_twens);
                if (sp.has_shape) { d.p_shape = sp.shape; d.p_shape_evs.push_back({t0, sp.shape}); }
                if (sp.has_arcmode) { d.p_arc_mode = sp.arc_mode; d.p_arcmode_evs.push_back({t0, sp.arc_mode}); }
                if (sp.has_col_over) d.p_colover_evs.push_back({t0, sp.alpha_keys, sp.color_keys});
                if (sp.has_lockrot) d.lock_rot = sp.lock_rot;
                if (sp.has_lockscale) d.lock_scale = sp.lock_scale;
            }
            std::stable_sort(d.p_shape_evs.begin(), d.p_shape_evs.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
            std::stable_sort(d.p_arcmode_evs.begin(), d.p_arcmode_evs.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
            std::stable_sort(d.p_colover_evs.begin(), d.p_colover_evs.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
            // SRC: ffxEmitParticlePlus.cs:19 —— 到点就喷 count 颗
            for (const auto& ep : raw_emitparticles) {
                if (ep.tag.empty() || ep.count <= 0) continue;
                if (!tag_hit(d.tag, ep.tag)) continue;
                int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
                floor_time_info(ep.floor, ep.angle_offset, 0.0, t_ns, dur_ns, fl);
                if (out.event_manual(ep.floor, ep.origin_floor, ep.event_tag)) continue;   // 6.742：同上（EmitParticle）
                d.p_bursts.push_back({static_cast<double>(t_ns) / 1e9, ep.count});
                if (EngineConfig::get().raw("HYPERORBIT_PARTDBG")) {
                    std::fprintf(stderr, "[Burst] tag='%.*s' t=%.3f count=%d\n", static_cast<int>(d.tag.size()), d.tag.data(),
                                 static_cast<double>(t_ns) / 1e9, static_cast<int>(ep.count));
                }
            }
            std::stable_sort(d.p_modes.begin(), d.p_modes.end(), [](const ParticleMode& a, const ParticleMode& b) { return a.t < b.t; });
            std::stable_sort(d.p_twens.begin(), d.p_twens.end(), [](const ParticleTween& a, const ParticleTween& b) { return a.t0 < b.t0; });
            std::stable_sort(d.p_bursts.begin(), d.p_bursts.end(), [](const ParticleBurst& a, const ParticleBurst& b) { return a.t < b.t; });
            if (d.p_auto) {
                d.p_start = 0.0f;
            } else {
                d.p_start = (first_start >= 0.0f) ? first_start : 1.0e9f;
            }
        }
    }

    out.bloom_events.reserve(raw_blooms.size());
    for (const auto& rb : raw_blooms) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rb.floor, rb.angle_offset, rb.duration_beats, t_ns, dur_ns, fl);
        // SRC: ffxBloomPlus.cs:58-59 —— `threshold = GetFloat("threshold") / 100f;`
        //                              `intensity = GetFloat("intensity") / 100f;`
        // 6.230：/100 **只在一处做**。求值端 `vfx.cpp:120-121` 已经做了 `bl.intensity/100`，
        //        这里再除一次会得到 222/10000 = 0.0222（< AddBloom 的 0.02 早退门限）⇒ bloom 整段静默。
        //        实测：双除后 86.563 与 NOBLOOM=1 完全逐像素相同（mean 25.4/25.4）⇒ bloom 贡献 0。
        //        故这里保持**百分比原值**透传。
        out.bloom_events.push_back({t_ns, dur_ns, static_cast<float>(rb.threshold), static_cast<float>(rb.intensity), rb.color, rb.enabled, rb.ease, {0, 0}, out.event_manual(rb.floor, rb.origin_floor, rb.event_tag)});
    }
    if (!std::is_sorted(out.bloom_events.begin(), out.bloom_events.end(), cmp_t)) std::stable_sort(out.bloom_events.begin(), out.bloom_events.end(), cmp_t);
    dump_bloom_events(out);

    // HORB0033：SetFrameRate → 按时间排序（原版事件没有 duration，取 angleOffset 作为生效点）
    out.fps_events.reserve(raw_fps.size());
    for (const auto& rf : raw_fps) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rf.floor, rf.angle_offset, 0.0, t_ns, dur_ns, fl);
        // 6.742：被条件槽收编 -> 不进时间轴
        if (out.event_manual(rf.floor, rf.origin_floor, rf.event_tag)) continue;
        out.fps_events.push_back({t_ns, rf.enabled, {0, 0, 0}, rf.fps});
    }
    std::stable_sort(out.fps_events.begin(), out.fps_events.end(),
                     [](const FpsEv& a, const FpsEv& b) { return a.t_ns < b.t_ns; });

    out.scale_planet_events.reserve(raw_scale_planets.size());
    for (const auto& rp : raw_scale_planets) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rp.floor, rp.angle_offset, rp.duration_beats, t_ns, dur_ns, fl);
        uint8_t amask = 0x7u;
        if (!out.tiles.empty()) {
            auto it_t = std::upper_bound(out.tiles.begin(), out.tiles.end(), t_ns,
                [](int64_t val, const Tile& t) { return val < t.t_ns; });
            const size_t idx = (it_t == out.tiles.begin()) ? 0 : static_cast<size_t>((it_t - out.tiles.begin()) - 1);
            const Tile& tf = out.tiles[idx];
            amask = static_cast<uint8_t>((1u << tf.pivot_parity) | (1u << tf.planet_next()));
            if (tf.planets == 3 && tf.planet_third() < 3) amask |= static_cast<uint8_t>(1u << tf.planet_third());
        }
        out.scale_planet_events.push_back({t_ns, dur_ns, static_cast<float>(rp.scale / 100.0), rp.target, rp.ease, amask, 0, out.event_manual(rp.floor, rp.origin_floor, rp.event_tag)});
    }
    if (!std::is_sorted(out.scale_planet_events.begin(), out.scale_planet_events.end(), cmp_t)) std::stable_sort(out.scale_planet_events.begin(), out.scale_planet_events.end(), cmp_t);

    out.scale_radius_events.reserve(raw_scale_radii.size());
    for (const auto& rr : raw_scale_radii) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rr.floor, rr.angle_offset, 0.0, t_ns, dur_ns, fl);
        out.scale_radius_events.push_back({t_ns, static_cast<float>(rr.scale / 100.0), 0,
                                           out.event_manual(rr.floor, rr.origin_floor, rr.event_tag)});
    }
    if (!std::is_sorted(out.scale_radius_events.begin(), out.scale_radius_events.end(), cmp_t)) std::stable_sort(out.scale_radius_events.begin(), out.scale_radius_events.end(), cmp_t);

    out.move_track_events.reserve(raw_moves.size());
    for (const auto& rm : raw_moves) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rm.floor, rm.angle_offset, rm.duration_beats, t_ns, dur_ns, fl);
        // 6.742：被条件槽收编 -> 不进时间轴
        if (out.event_manual(rm.floor, rm.origin_floor, rm.event_tag)) continue;
        int32_t s_fl = resolve_tile_ref(fl, rm.start_off, rm.start_rel);
        int32_t e_fl = resolve_tile_ref(fl, rm.end_off, rm.end_rel);
        if (s_fl > e_fl) std::swap(s_fl, e_fl);
        // 起算时刻 = **事件砖**（组件挂的那块砖）的 entryTime。
        // 真值：ffxPlusBase.cs:116-121 `startTime = component.entryTime + degreeOffset/180*crotchet`，
        //   component 是组件所挂的 floor；plusfx.csv 全量 dump 印证 att=35 → [34,34] st=12.9474（= entry(35)）。
        // 6.541 曾对 `(-1,'ThisTile')` 形状改成 entry(被移动砖)，方向反了（2758 条实例偏早一块砖），6.547 撤回。
        out.move_track_events.push_back({t_ns, dur_ns, s_fl, e_fl,
            static_cast<float>(rm.dx), static_cast<float>(rm.dy), static_cast<float>(rm.rot_deg),
            static_cast<float>(rm.scale / 100.0), static_cast<float>(rm.opacity / 100.0),
            rm.has_dx, rm.has_dy, rm.has_rot, rm.has_scale, rm.has_opacity, rm.ease,
            rm.has_scale_y, 0, rm.gap_length, static_cast<float>(rm.scale_y / 100.0)});
    }
    if (!std::is_sorted(out.move_track_events.begin(), out.move_track_events.end(), cmp_t)) std::stable_sort(out.move_track_events.begin(), out.move_track_events.end(), cmp_t);
    // HYPERORBIT_MTLIST=lo,hi：把解析后的 MoveTrack 逐条打出来（砖号区间过滤），
    //   用来查"某块砖到底被哪些事件动、这些事件是不是谱面里真有的"。
    if (const char* ml = std::getenv("HYPERORBIT_MTLIST")) {
        int lo = 0, hi = -1;
        std::sscanf(ml, "%d,%d", &lo, &hi);
        for (const auto& rep : raw_repeats) {
            std::fprintf(stderr, "[MTlist] REP floor=%d isFloor=%d cnt=%d fcount=%d interval=%.3f exec=%d tag=%s\n",
                         rep.floor, static_cast<int>(rep.is_floor), rep.repetitions, rep.floor_count,
                         rep.interval, static_cast<int>(rep.exec_cur), rep.tag.c_str());
        }
        for (const auto& mv : out.move_track_events) {
            if (mv.end_floor < lo || (hi >= 0 && mv.start_floor > hi)) continue;
            std::fprintf(stderr, "[MTlist] fl=[%d,%d] t=%.3f dur=%.3f d=(%.3f,%.3f) rot=%.2f sc=%.3f a=%.3f ease=%d gap=%d\n",
                         mv.start_floor, mv.end_floor, static_cast<double>(mv.t_ns) / 1e9,
                         static_cast<double>(mv.duration_ns) / 1e9,
                         static_cast<double>(mv.dx), static_cast<double>(mv.dy),
                         static_cast<double>(mv.rot_deg), static_cast<double>(mv.scale),
                         static_cast<double>(mv.opacity), static_cast<int>(mv.ease), mv.gap_length);
        }
    }

    // ---- 6.717：RecolorTrack 统一按执行时序 (t_ns, 原序) 推进逐砖 rc_state ----
    struct TileColorState {
        uint32_t c1 = 0xFFFFFFFFu;
        uint32_t c2 = 0xFFFFFFFFu;
        uint8_t type = 0;
        uint8_t style = 0;
        int32_t start = 0;   // specialColorTypeStart（Stripes 奇偶基准，初值 0，6.702）
        uint8_t pulse = 0;
        float anim_dur = 2.0f;
        float pulse_len = 10.0f;
        float glow = 100.0f;
    };
    std::vector<TileColorState> rc_state(n_tiles);
    for (size_t i = 0; i < n_tiles; ++i) {
        TileColorState& st = rc_state[i];
        st.c1 = out.tiles[i].track_color;
        st.c2 = out.settings.sec_track_color;
        st.type = out.settings.track_color_type;
        st.style = out.tiles[i].track_style;
        st.start = 0;
        st.pulse = out.settings.track_pulse_type;
        st.anim_dur = static_cast<float>(out.settings.track_anim_dur);
        st.pulse_len = static_cast<float>(out.settings.track_pulse_len);
        st.glow = static_cast<float>(out.settings.track_glow_intensity);
        const uint32_t segi = out.tiles[i].color_seg;
        if (segi > 0 && segi <= out.color_segs.size()) {
            const ColorSeg& g = out.color_segs[segi - 1];
            st.c1 = g.color1;
            st.c2 = g.color2;
            st.type = g.type;
            st.style = g.style;
            st.start = g.start_of_change;
            st.pulse = g.pulse;
            st.anim_dur = g.anim_dur;
            st.pulse_len = g.pulse_len;
            st.glow = g.glow;
        }
    }

    struct RcPrepared {
        size_t idx = 0;
        int64_t t_ns = 0;
        int64_t dur_ns = 0;
        int32_t s_fl = 0;
        int32_t e_fl = 0;
    };
    std::vector<RcPrepared> rc_order;
    rc_order.reserve(raw_recolors.size());
    for (size_t rc_idx = 0; rc_idx < raw_recolors.size(); ++rc_idx) {
        const auto& rc = raw_recolors[rc_idx];
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rc.floor, rc.angle_offset, rc.duration_beats, t_ns, dur_ns, fl);
        // 6.742：被条件槽收编 -> 不补间、也不烘焙静态砖色
        if (out.event_manual(rc.floor, rc.origin_floor, rc.event_tag)) continue;   // 6.745
        int32_t s_fl = resolve_tile_ref(fl, rc.start_off, rc.start_rel);
        int32_t e_fl = resolve_tile_ref(fl, rc.end_off, rc.end_rel);
        if (s_fl > e_fl) std::swap(s_fl, e_fl);
        rc_order.push_back({rc_idx, t_ns, dur_ns, s_fl, e_fl});
    }
    std::stable_sort(rc_order.begin(), rc_order.end(),
                     [](const RcPrepared& a, const RcPrepared& b) { return a.t_ns < b.t_ns; });

    out.recolor_track_events.reserve(raw_recolors.size());
    const int32_t lim_tiles = static_cast<int32_t>(n_tiles) - 1;
    for (const auto& rcp : rc_order) {
        const size_t rc_idx = rcp.idx;
        const auto& rc = raw_recolors[rc_idx];
        const int64_t t_ns = rcp.t_ns;
        const int64_t dur_ns = rcp.dur_ns;
        const int32_t s_fl = rcp.s_fl;
        const int32_t e_fl = rcp.e_fl;
        if (n_tiles == 0) continue;

        const bool has_any_op = rc.has_color || rc.has_style || rc.has_color2 || rc.has_type ||
                                rc.has_pulse || rc.has_anim_dur || rc.has_pulse_len ||
                                rc.has_glow || rc_has_tex[rc_idx];
        const int32_t step = 1 + std::max(0, rc.gap_length);

        // 6.717：静态烘焙（floor==0, angleOffset<=0, duration<=0 且 type_eff==0）
        if (!no_recolor_apply && rc.floor == 0 && rc.angle_offset <= 0.0 && rc.duration_beats <= 0.0 &&
            (rc.has_color || rc.has_style)) {
            for (int32_t k = s_fl; k <= e_fl && k <= lim_tiles; k += step) {
                const uint8_t ty_k = rc.has_type ? rc.type : rc_state[static_cast<size_t>(k)].type;
                if (ty_k != 0) continue;
                auto& tk = out.tiles[static_cast<size_t>(k)];
                if (rc.has_color) tk.track_color = rc.color;
                if (rc.has_style) tk.track_style = rc.style;
            }
        }

        // 检查是否可走整段快速路径（仅当 has_color && has_type 且所有缺失字段在目标区间均质时）
        bool can_whole = (rc.has_color && rc.has_type);
        if (can_whole && s_fl <= lim_tiles) {
            const TileColorState& st0 = rc_state[static_cast<size_t>(std::clamp(s_fl, 0, lim_tiles))];
            if (rc.type == 1 && !rc.has_color2) {
                for (int32_t k = s_fl + step; k <= e_fl && k <= lim_tiles; k += step) {
                    if (rc_state[static_cast<size_t>(k)].c2 != st0.c2) { can_whole = false; break; }
                }
            } else if (rc.type >= 2 && (!rc.has_color2 || !rc.has_pulse || !rc.has_anim_dur ||
                                        !rc.has_pulse_len || !rc.has_style || !rc.has_glow)) {
                for (int32_t k = s_fl + step; k <= e_fl && k <= lim_tiles; k += step) {
                    const TileColorState& sk = rc_state[static_cast<size_t>(k)];
                    if ((!rc.has_color2 && sk.c2 != st0.c2) ||
                        (!rc.has_pulse && sk.pulse != st0.pulse) ||
                        (!rc.has_anim_dur && sk.anim_dur != st0.anim_dur) ||
                        (!rc.has_pulse_len && sk.pulse_len != st0.pulse_len) ||
                        (!rc.has_style && sk.style != st0.style) ||
                        (!rc.has_glow && sk.glow != st0.glow)) {
                        can_whole = false;
                        break;
                    }
                }
            }
        }

        if (!has_any_op) continue;

        if (!can_whole) {
            for (int32_t k = s_fl; k <= e_fl && k <= lim_tiles; k += step) {
                TileColorState& st = rc_state[static_cast<size_t>(k)];
                const uint32_t col1 = rc.has_color ? rc.color : st.c1;
                const uint32_t col2 = rc.has_color2 ? rc.color2 : st.c2;
                const uint8_t ty = rc.has_type ? rc.type : st.type;
                const uint8_t sty = rc.has_style ? rc.style : st.style;
                const uint8_t pls = rc.has_pulse ? rc.pulse : st.pulse;
                float ad = rc.has_anim_dur ? rc.anim_dur : st.anim_dur;
                float pln = rc.has_pulse_len ? rc.pulse_len : st.pulse_len;
                const float glw = rc.has_glow ? rc.glow : st.glow;

                if (ty >= 2) {
                    const float ad_eff = (ad > 1e-4f) ? ad : 2.0f;
                    const float pln_eff = (pln >= 1.0f) ? pln : 10.0f;
                    out.recolor_track_events.push_back({t_ns, dur_ns, k, k, col1, sty, 1,
                                                        rc.has_style, rc.ease, glw, rc.has_glow,
                                                        {0, 0, 0}, 0u, 0, col2, 1u, ty, pls,
                                                        {0, 0, 0}, ad_eff, pln_eff,
                                                        rc_tex_ids[rc_idx], rc_tex_scales[rc_idx], rc_has_tex[rc_idx]});
                    st.c1 = col1;
                    st.c2 = col2;
                    st.type = ty;
                    st.style = sty;
                    st.pulse = pls;
                    st.anim_dur = ad;
                    st.pulse_len = pln;
                    st.glow = glw;
                    if (rc.has_type) st.start = s_fl;
                    continue;
                }

                uint32_t col_tgt = col1;
                if (ty == 1) {
                    const int32_t st_base = rc.has_type ? s_fl : st.start;
                    const bool c1_side = (((st_base - k) % 2) == 0);
                    col_tgt = c1_side ? col1 : col2;
                }
                const bool need_color = rc.has_color || rc.has_color2 || rc.has_type;
                out.recolor_track_events.push_back({t_ns, dur_ns, k, k,
                                                    need_color ? col_tgt : 0xFFFFFFFFu,
                                                    sty, static_cast<uint8_t>(need_color ? 1 : 0),
                                                    rc.has_style, rc.ease, glw, rc.has_glow,
                                                    {0, 0, 0}, 0u, 0, 0xFFFFFFFFu, 0u, 0u, 0u,
                                                    {0, 0, 0}, 0.0f, 0.0f,
                                                    rc_tex_ids[rc_idx], rc_tex_scales[rc_idx], rc_has_tex[rc_idx]});
                st.c1 = col1;
                st.c2 = col2;
                st.type = ty;
                st.style = sty;
                st.pulse = pls;
                st.anim_dur = ad;
                st.pulse_len = pln;
                st.glow = glw;
                if (rc.has_type) st.start = s_fl;
            }
        } else {
            const TileColorState& st0 = rc_state[static_cast<size_t>(std::clamp(s_fl, 0, lim_tiles))];
            const uint32_t c2v = rc.has_color2 ? rc.color2 : st0.c2;
            const uint8_t pls = rc.has_pulse ? rc.pulse : st0.pulse;
            float ad = rc.has_anim_dur ? rc.anim_dur : st0.anim_dur;
            if (!(ad > 1e-4f)) ad = 2.0f;
            float pln = rc.has_pulse_len ? rc.pulse_len : st0.pulse_len;
            if (!(pln >= 1.0f)) pln = 10.0f;
            const uint8_t sty = rc.has_style ? rc.style : st0.style;
            const float glw = rc.has_glow ? rc.glow : st0.glow;

            uint32_t seg_idx = 0;
            if (!no_recolor_apply && rc.type >= 2) {
                ColorSeg g{};
                g.first = s_fl;
                g.start_of_change = s_fl;
                g.color1 = rc.color;
                g.color2 = c2v;
                g.anim_dur = ad;
                g.pulse_len = pln;
                g.type = rc.type;
                g.pulse = pls;
                g.style = sty;
                g.tex_index = 0;
                g.tex_scale = 1.0f;
                g.glow = glw;
                out.color_segs.push_back(g);
                seg_idx = static_cast<uint32_t>(out.color_segs.size());
            }

            RecolorTrackEvent ev{};
            ev.t_ns = t_ns;
            ev.duration_ns = dur_ns;
            ev.start_floor = s_fl;
            ev.end_floor = e_fl;
            ev.color = rc.color;
            ev.style = rc.style;
            ev.has_color = rc.has_color;
            ev.has_style = rc.has_style;
            ev.ease = rc.ease;
            ev.glow = rc.glow;
            ev.has_glow = rc.has_glow;
            ev.color_seg = seg_idx;
            ev.gap_length = rc.gap_length;
            ev.color2 = c2v;
            ev.has_color2 = (rc.has_color2 || rc.type >= 1) ? 1 : 0;
            ev.type = rc.type;
            ev.pulse = pls;
            ev.anim_dur = ad;
            ev.pulse_len = pln;
            ev.tex_index = rc_tex_ids[rc_idx];
            ev.tex_scale = rc_tex_scales[rc_idx];
            ev.has_tex = rc_has_tex[rc_idx];
            out.recolor_track_events.push_back(ev);

            for (int32_t k = s_fl; k <= e_fl && k <= lim_tiles; k += step) {
                TileColorState& st = rc_state[static_cast<size_t>(k)];
                st.c1 = rc.color;
                if (rc.has_color2) st.c2 = rc.color2;
                st.type = rc.type;
                st.start = s_fl;
                if (rc.has_style) st.style = rc.style;
                if (rc.has_pulse) st.pulse = rc.pulse;
                if (rc.has_anim_dur) st.anim_dur = rc.anim_dur;
                if (rc.has_pulse_len) st.pulse_len = rc.pulse_len;
                if (rc.has_glow) st.glow = rc.glow;
            }
        }
    }
    if (!std::is_sorted(out.recolor_track_events.begin(), out.recolor_track_events.end(), cmp_t)) std::stable_sort(out.recolor_track_events.begin(), out.recolor_track_events.end(), cmp_t);

    out.filter_events.reserve(raw_filters.size());
    for (const auto& rf : raw_filters) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rf.floor, rf.angle_offset, rf.duration_beats, t_ns, dur_ns, fl);
        if (EngineConfig::get().fdbg)
            std::fprintf(stderr, "[rf] floor=%d t=%.3f id=%u en=%d fade=%g int=%g\n",
                         rf.floor, static_cast<double>(t_ns) / 1e9,
                         static_cast<unsigned>(rf.filter), static_cast<int>(rf.enabled),
                         static_cast<double>(rf.cp_fade), static_cast<double>(rf.intensity));
        // 6.157：V 的 250 ms 压缩已撤销。原版 crotchet 口径已核明：本段每拍 ≈0.0296 s
        //   （Mod floors.txt 的 bpm 列 10.12 × 基准 200 = 2024 BPM），我们的 beat_ns 0.03 与之对齐；
        //   用 64 拍 = 1.9 s 的 OutExpo 反算 90.0 的 Size = 77-27*(1-2^-1.19) = 61.8，
        //   与原版 DumpFx 实测 0.622 吻合（差 0.4%）⇒ 缓动本来就是对的，之前的"瞬时到位"是
        //   拿被 disableOthers 关掉/别的运行时刻的帧当基准造成的误判。
        FilterEvent fe{t_ns, dur_ns, static_cast<float>(rf.intensity), static_cast<uint8_t>(rf.filter), rf.enabled, rf.disable_others, rf.ease,
                                     static_cast<float>(rf.cp_radius), static_cast<float>(rf.cp_factor), rf.cp_fast, rf.cp_movie,
                                     static_cast<float>(rf.cp_aber), static_cast<float>(rf.cp_fade),
                                     static_cast<float>(rf.cp_zoomfade), static_cast<float>(rf.cp_zoomspeed),
                                     rf.cp_chroma,
                                     static_cast<float>(rf.cp_tvfade), static_cast<float>(rf.cp_tvadd),
                                     static_cast<float>(rf.cp_tvdist), rf.cp_tvnoise,
                                     static_cast<float>(rf.cp_glow_amount), static_cast<float>(rf.cp_glow_thr),
                                     static_cast<float>(rf.cp_glow_prec), static_cast<float>(rf.cp_glow_int),
                                     rf.cp_glow_rgb, rf.cp_glow, static_cast<float>(rf.cp_smooth),
                                     static_cast<float>(rf.cp_bright == -1e9 ? -9999.0 : rf.cp_bright),
                                     static_cast<float>(rf.cp_bleach == -1e9 ? -9999.0 : rf.cp_bleach),
                                     static_cast<float>(rf.cp_edge_gain == -1e9 ? -9999.0 : rf.cp_edge_gain),
                                     static_cast<float>(rf.cp_tvrgb_dist == -1e9 ? -9999.0 : rf.cp_tvrgb_dist),
                                     static_cast<float>(rf.cp_gb_bright == -1e9 ? -9999.0 : rf.cp_gb_bright),
                                     static_cast<float>(rf.cp_toon_thr == -1e9 ? -9999.0 : rf.cp_toon_thr),
                                     static_cast<float>(rf.cp_toon_dot == -1e9 ? -9999.0 : rf.cp_toon_dot),
                                     static_cast<float>(rf.cp_comics_dot == -1e9 ? -9999.0 : rf.cp_comics_dot),
                                     static_cast<float>(rf.cp_lines_s == -1e9 ? -9999.0 : rf.cp_lines_s),
                                     static_cast<float>(rf.cp_lines_p == -1e9 ? -9999.0 : rf.cp_lines_p),
                                     static_cast<float>(rf.cp_fxgrid_s == -1e9 ? -9999.0 : rf.cp_fxgrid_s),
                                     static_cast<float>(rf.cp_scan_size == -1e9 ? -9999.0 : rf.cp_scan_size),
                                     static_cast<float>(rf.cp_scan_speed == -1e9 ? -9999.0 : rf.cp_scan_speed),
                                     static_cast<float>(rf.cp_cthr == -1e9 ? -9999.0 : rf.cp_cthr),
                                     static_cast<float>(rf.cp_np_gamma == -1e9 ? -9999.0 : rf.cp_np_gamma),
                                     static_cast<float>(rf.cp_np_colors == -1e9 ? -9999.0 : rf.cp_np_colors),
                                     static_cast<float>(rf.cp_np_green == -1e9 ? -9999.0 : rf.cp_np_green),
                                      static_cast<float>(rf.fp_car_r), static_cast<float>(rf.fp_car_g),
                                      static_cast<float>(rf.fp_car_b), static_cast<float>(rf.fp_car_br),
                                      rf.fp_rgbcol,   // 6.433: Color_RGB
                                      static_cast<float>(rf.fp_dc_col == -1e9 ? 0.0 : rf.fp_dc_col / 100.0),   // 6.435：缺省 0 ⇒ 恒等（实测无 Alpha 时画面不改）
                                      static_cast<float>(rf.fp_yuv_y == -1e9 ? 0.0 : rf.fp_yuv_y / 100.0),
                                      static_cast<float>(rf.fp_yuv_u == -1e9 ? 0.0 : rf.fp_yuv_u / 100.0),
                                      static_cast<float>(rf.fp_yuv_v == -1e9 ? 0.0 : rf.fp_yuv_v / 100.0),
                                      static_cast<float>(rf.fp_hsv_h == -1e9 ? 180.0 : rf.fp_hsv_h / 100.0),
                                      static_cast<float>(rf.fp_hsv_s == -1e9 ? 1.0 : rf.fp_hsv_s / 100.0),
                                      static_cast<float>(rf.fp_hsv_v == -1e9 ? 1.0 : rf.fp_hsv_v / 100.0),
                                      // 6.438-6.440：public 字段缺席时 ADOFAI 会写 0（见 6.435 的 Alpha 现象），故缺省 0
                                      static_cast<float>(rf.fp_heat_dis == -1e9 ? 0.0 : rf.fp_heat_dis / 100.0),
                                      static_cast<float>(rf.fp_bf_size == -1e9 ? 0.0 : rf.fp_bf_size / 100.0),
                                      static_cast<float>(rf.fp_bf_dis == -1e9 ? 0.0 : rf.fp_bf_dis / 100.0),
                                      static_cast<float>(rf.fp_cp_gamma == -1e9 ? 0.0 : rf.fp_cp_gamma / 100.0),
                                      static_cast<float>(rf.fp_lens_cx == -1e9 ? 0.0 : rf.fp_lens_cx / 100.0),
                                      static_cast<float>(rf.fp_lens_cy == -1e9 ? 0.0 : rf.fp_lens_cy / 100.0),
                                      static_cast<float>(rf.fp_lens_dis == -1e9 ? 0.0 : rf.fp_lens_dis / 100.0),
                                      static_cast<float>(rf.fp_spot_r == -1e9 ? 0.0 : rf.fp_spot_r / 100.0),
                                      static_cast<float>(rf.fp_flush_value == -1e9 ? 0.0 : rf.fp_flush_value / 100.0),
                                      static_cast<float>(rf.fp_dotc_n == -1e9 ? 0.0 : rf.fp_dotc_n / 100.0),
                                      static_cast<float>(rf.fp_fly_dist == -1e9 ? 0.0 : rf.fp_fly_dist / 100.0),
                                      static_cast<float>(rf.fp_fly_fade == -1e9 ? 0.0 : rf.fp_fly_fade / 100.0),
                                      static_cast<float>(rf.fp_zebra_value == -1e9 ? 3.0 : rf.fp_zebra_value / 100.0),
                                     rf.advanced, rf.plane, 0,
                                     static_cast<float>(rf.cp_movx), static_cast<float>(rf.cp_movy),
                                     static_cast<float>(rf.fp_color > -1e8 ? rf.fp_color : 1.0),
                                     static_cast<float>(rf.fp_r0), static_cast<float>(rf.fp_r1),
                                     static_cast<float>(rf.fp_g0), static_cast<float>(rf.fp_g1),
                                     static_cast<float>(rf.fp_b0), static_cast<float>(rf.fp_b1),
                                     static_cast<float>(rf.fp_s0), static_cast<float>(rf.fp_s1),
                                     static_cast<float>(rf.fp_rot), static_cast<float>(rf.fp_posx), static_cast<float>(rf.fp_posy),
                                     static_cast<float>(rf.fp_amp_r == -1e9 ? 0.0 : rf.fp_amp_r / 100.0),
                                     static_cast<float>(rf.fp_amp_g == -1e9 ? 0.0 : rf.fp_amp_g / 100.0),
                                     static_cast<float>(rf.fp_amp_b == -1e9 ? 0.0 : rf.fp_amp_b / 100.0),
                                     static_cast<float>(rf.fp_sc_alpha == -1e9 ? 0.0 : rf.fp_sc_alpha / 100.0),
                                     static_cast<float>(rf.fp_eq_speed == -1e9 ? 0.0 : rf.fp_eq_speed / 100.0),
                                     static_cast<float>(rf.fp_eq_x == -1e9 ? 0.0 : rf.fp_eq_x / 100.0),
                                     static_cast<float>(rf.fp_eq_y == -1e9 ? 0.0 : rf.fp_eq_y / 100.0),
                                     static_cast<float>(rf.fp_diss),
                                     static_cast<float>(rf.fp_rr), static_cast<float>(rf.fp_rg), static_cast<float>(rf.fp_rb),
                                     static_cast<float>(rf.fp_gr), static_cast<float>(rf.fp_gg), static_cast<float>(rf.fp_gb),
                                     static_cast<float>(rf.fp_br), static_cast<float>(rf.fp_bg), static_cast<float>(rf.fp_bb),
                                     static_cast<float>(rf.fp_cr), static_cast<float>(rf.fp_cg), static_cast<float>(rf.fp_cb),
                                     static_cast<float>(rf.fp_sw), static_cast<float>(rf.fp_fd),
                                     0.0f,   // waves_time（预留未回填，占位对齐 FilterEvent 字段序）
                                     static_cast<float>(rf.fp_vig_size == -1e9 ? 0.55 : rf.fp_vig_size / 100.0),
                                     static_cast<float>(rf.fp_tun_val == -1e9 ? 0.60 : rf.fp_tun_val / 100.0),
                                     static_cast<float>(rf.fp_tun_val2 == -1e9 ? 0.40 : rf.fp_tun_val2 / 100.0),
                                     static_cast<float>(rf.fp_tun_int == -1e9 ? 1.00 : rf.fp_tun_int / 100.0)};
        for (int k = 0; k < 8; ++k) fe.gp[k] = rf.gp[k];
        fe.gcol[0] = rf.gcol[0]; fe.gcol[1] = rf.gcol[1];
        fe.gp_mask = rf.gp_mask; fe.gcol_mask = rf.gcol_mask;
        // 6.533：mask + 显式标志（vfx.cpp 一律读这里，不再看参数位的负哨兵）
        fe.has_fade = static_cast<uint8_t>((rf.pf_mask & 1u) ? 1 : 0);
        fe.has_zoomfade = static_cast<uint8_t>((rf.pf_mask & 2u) ? 1 : 0);
        fe.has_zoomspeed = static_cast<uint8_t>((rf.pf_mask & 4u) ? 1 : 0);
        fe.has_aber = static_cast<uint8_t>((rf.pf_mask & 8u) ? 1 : 0);
        fe.cp_hole = rf.cp_hole;
        fe.cp_vintage = rf.cp_vintage;
        fe.cp_fly_zoom = static_cast<float>(rf.fp_fly_zoom == -1e9 ? 0.0 : rf.fp_fly_zoom / 100.0);
        if (!rf.event_tag.empty() || out.cond_owns(rf.origin_floor, rf.event_tag)) {
            const int32_t mf_idx = static_cast<int32_t>(out.manual_filter_events.size());
            out.manual_filter_events.push_back({rf.target_type, rf.deco_tag, fe});
            TaggedAction ta{}; ta.tag = rf.event_tag; ta.floor = clamp_fl_ev(rf.floor);
            ta.origin_floor = rf.origin_floor; ta.event_t_ns = t_ns;
            ta.delay_ns = delay_of_raw(rf.floor, rf.angle_offset); ta.kind = TFX_FILTER; ta.ease = rf.ease;
            ta.dur_ns = dur_ns; ta.src = mf_idx;
            ta.f[0] = static_cast<float>(rf.intensity);
            ta.i[0] = static_cast<uint8_t>(rf.filter); ta.i[1] = rf.enabled; ta.i[2] = rf.disable_others;
            out.tagged_actions.push_back(std::move(ta));
        }
        // 6.742：被条件槽收编 -> 不进时间轴
        if (out.event_manual(rf.floor, rf.origin_floor, rf.event_tag)) continue;
        if (rf.target_type == 1) {
            out.deco_filter_events.push_back({rf.deco_tag, fe});
        } else {
            if (rf.plane == 0) out.has_bg_filters = true;
            out.filter_events.push_back(fe);
        }
    }
    if (!std::is_sorted(out.filter_events.begin(), out.filter_events.end(), cmp_t)) std::stable_sort(out.filter_events.begin(), out.filter_events.end(), cmp_t);
    std::stable_sort(out.deco_filter_events.begin(), out.deco_filter_events.end(),
                     [](const Chart::DecoFilterEvent& a, const Chart::DecoFilterEvent& b) { return a.ev.t_ns < b.ev.t_ns; });

    out.screen_tile_events.reserve(raw_screen_tiles.size());
    for (const auto& rs : raw_screen_tiles) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rs.floor, rs.angle_offset, rs.duration_beats, t_ns, dur_ns, fl);
        out.screen_tile_events.push_back({t_ns, dur_ns, static_cast<float>(rs.tile_x), static_cast<float>(rs.tile_y), rs.ease, {0, 0, 0}, out.event_manual(rs.floor, rs.origin_floor, rs.event_tag)});
    }
    if (!std::is_sorted(out.screen_tile_events.begin(), out.screen_tile_events.end(), cmp_t)) std::stable_sort(out.screen_tile_events.begin(), out.screen_tile_events.end(), cmp_t);

    out.hall_of_mirrors_events.reserve(raw_halls.size());
    for (const auto& rh : raw_halls) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rh.floor, rh.angle_offset, 0.0, t_ns, dur_ns, fl);
        out.hall_of_mirrors_events.push_back({t_ns, rh.enabled, {0, 0, 0, 0, 0, 0, 0}, out.event_manual(rh.floor, rh.origin_floor, rh.event_tag)});
    }
    if (!std::is_sorted(out.hall_of_mirrors_events.begin(), out.hall_of_mirrors_events.end(), cmp_t)) std::stable_sort(out.hall_of_mirrors_events.begin(), out.hall_of_mirrors_events.end(), cmp_t);

    out.move_deco_events.reserve(raw_move_decos.size());
    for (const auto& md : raw_move_decos) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(md.floor, md.angle_offset, md.duration_beats, t_ns, dur_ns, fl);
        const bool is_manual = out.event_manual(md.floor, md.origin_floor, md.event_tag);
        if (EngineConfig::get().decodbg && (md.mask & (1u << 13))) {
            const char* nm = (md.image_id >= 0 && static_cast<size_t>(md.image_id) < out.image_names.size())
                                 ? out.image_names[static_cast<size_t>(md.image_id)].c_str() : "(none)";
            std::fprintf(stderr, "[MvImg] floor=%d tag='%s' image_id=%d '%s'\n",
                         md.floor, md.tag.c_str(), md.image_id, nm);
        }
        out.move_deco_events.push_back({
            t_ns, dur_ns, md.tag, md.image_id,
            static_cast<float>(md.px), static_cast<float>(md.py), static_cast<float>(md.rot_deg),
            static_cast<float>(md.sx), static_cast<float>(md.sy), static_cast<float>(md.opacity),
            static_cast<float>(md.par_x), static_cast<float>(md.par_y),
            static_cast<float>(md.par_ox), static_cast<float>(md.par_oy),
            md.color, md.depth, md.visible, md.ease, md.mask,
            static_cast<float>(md.piv_x), static_cast<float>(md.piv_y),
            static_cast<float>(md.crop_piv_x / (100.0 * std::max(0.1f, out.settings.tile_size))),
            static_cast<float>(md.crop_piv_y / (100.0 * std::max(0.1f, out.settings.tile_size))),
            static_cast<float>(md.orig_w), static_cast<float>(md.orig_h),
            md.rel_to,
            md.masking_type, md.use_mask_depth, md.mask_front_depth, md.mask_back_depth, md.mask_target_tag,
            md.image_smoothing, md.event_tag, fl, md.origin_floor, is_manual
        });
    }
    if (!std::is_sorted(out.move_deco_events.begin(), out.move_deco_events.end(), cmp_t)) std::stable_sort(out.move_deco_events.begin(), out.move_deco_events.end(), cmp_t);

    // 调试：HYPERORBIT_MDDBG=1 打印前 12 秒的 MoveDecorations（tag/时间/可见性/透明度）
    if (EngineConfig::get().has("HYPERORBIT_MDDBG")) {
        std::fprintf(stderr, "[MD] floor1 t_ns=%.3f beat_ns=%.1f bpm=%.1f raw=%zu events=%zu\n",
                     static_cast<double>(out.tiles.empty() ? 0 : out.tiles[1].t_ns) * 1e-9,
                     (out.tiles.empty() ? 0.0 : 60.0 / std::abs(out.tiles[1].bpm)) * 1e9,
                     out.tiles.empty() ? 0.0 : std::abs(out.tiles[1].bpm),
                     raw_move_decos.size(), out.move_deco_events.size());
        int shown = 0;
        for (const auto& me : out.move_deco_events) {
            if (me.t_ns > static_cast<int64_t>(22e9)) break;
            if (shown++ >= 40) break;
            std::fprintf(stderr, "[MD] t=%.3f tag='%s' dur=%.3f vis=%d op=%.2f mask=0x%X\n",
                         static_cast<double>(me.t_ns) * 1e-9, me.tag.c_str(),
                         static_cast<double>(me.duration_ns) * 1e-9,
                         static_cast<int>(me.visible), static_cast<double>(me.opacity), me.mask);
        }
        for (const auto& md : raw_move_decos) {
            if (md.floor != 3) continue;
            int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
            floor_time_info(md.floor, md.angle_offset, md.duration_beats, t_ns, dur_ns, fl);
            std::fprintf(stderr, "[MD3] raw floor=3 tag='%s' t=%.3f vis=%d op=%.2f mask=0x%X img=%d\n",
                         md.tag.c_str(), static_cast<double>(t_ns) * 1e-9,
                         static_cast<int>(md.visible), static_cast<double>(md.opacity), md.mask, md.image_id);
        }
        for (int k = 0; k < 80 && k < static_cast<int>(out.tiles.size()); ++k) {
            std::fprintf(stderr, "[Tile] k=%d t=%.3f bpm=%.2f ang=%.1f dt=%.3f\n", k,
                         static_cast<double>(out.tiles[k].t_ns) * 1e-9,
                         out.tiles[k].bpm, out.tiles[k].angle_deg,
                         static_cast<double>(out.tiles[k].dt_ns) * 1e-9);
        }
    }
    // ---------- Hide.hideJudgment：状态延续，不是单砖 ----------
    // SRC: scnGame.cs:598-631 —— 沿事件序列维护 `hideJudgment`，每块砖写自己的 floor.hideJudgment：
    //   从该砖起持续生效，直到下一条 Hide 把它改回 false（与 hideTileIcon 同一口径）。
    {
        auto& hj = out.hide_judge_state;
        hj.assign(n_tiles, 0);
        if (!hides.empty()) {
            std::vector<std::pair<int32_t, uint8_t>> marks;
            marks.reserve(hides.size());
            for (const auto& hd : hides) {
                marks.emplace_back(std::clamp(hd.floor, 0, static_cast<int32_t>(n_tiles) - 1),
                                   static_cast<uint8_t>(hd.hide_judgment ? 1 : 0));
            }
            std::stable_sort(marks.begin(), marks.end(),
                             [](const std::pair<int32_t, uint8_t>& a, const std::pair<int32_t, uint8_t>& b) {
                                 return a.first < b.first;
                             });
            size_t mi = 0;
            uint8_t cur = 0;
            for (size_t k = 0; k < n_tiles; ++k) {
                while (mi < marks.size() && marks[mi].first <= static_cast<int32_t>(k)) {
                    cur = marks[mi].second;
                    ++mi;
                }
                hj[k] = cur;
            }
        }
    }

    // ---------- 2.9 新事件：原始记录 → 运行时结构（HORB0023） ----------
    out.scroll_events.reserve(raw_scrolls.size());
    for (const auto& rs : raw_scrolls) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rs.floor, rs.angle_offset, 0.0, t_ns, dur_ns, fl);
        out.scroll_events.push_back({t_ns,
                                     static_cast<float>((rs.sx / 100.0) * pitch_mul),
                                     static_cast<float>((rs.sy / 100.0) * pitch_mul), out.event_manual(rs.floor, rs.origin_floor, rs.event_tag)});
    }
    if (!std::is_sorted(out.scroll_events.begin(), out.scroll_events.end(), cmp_t)) std::stable_sort(out.scroll_events.begin(), out.scroll_events.end(), cmp_t);

    // HORB0077：SetPlanetRotation / ScaleMargin 不走独立事件表 —— 它们在砖循环里已落成
    // Tile::planet_ease / Tile::margin_scale（与原版 scrFloor 字段一一对应）。

    }

    auto want_tagged = [&](int32_t ofl, const std::string& tag) -> bool {
        return !tag.empty() || out.cond_owns(ofl, tag);
    };
    out.input_events.reserve(raw_inputs.size());
    for (const auto& ri : raw_inputs) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(ri.floor, ri.angle_offset, 0.0, t_ns, dur_ns, fl);
        out.input_events.push_back({t_ns, fl, ri.target, ri.state,
                                static_cast<uint8_t>(ri.ignore_input ? 1 : 0), 0, ri.tag, ri.event_tag,
                                out.event_manual(ri.floor, ri.origin_floor, ri.event_tag), ri.origin_floor});
    }
    if (!std::is_sorted(out.input_events.begin(), out.input_events.end(), cmp_t)) std::stable_sort(out.input_events.begin(), out.input_events.end(), cmp_t);

    out.hitsound_events.reserve(raw_sounds.size());
    out.play_sound_events.reserve(raw_sounds.size());
    for (const auto& rs : raw_sounds) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rs.floor, rs.angle_offset, rs.duration_beats, t_ns, dur_ns, fl);
        if (rs.is_hold) {
            HitsoundEv he{};
            he.t_ns = t_ns; he.floor = fl;
            he.hitsound = static_cast<int16_t>(hit_sound_index(rs.hitsound));
            he.volume = rs.volume;
            he.hold_len = static_cast<float>(rs.duration_beats);
            out.hitsound_events.push_back(he);
        } else {
            // SetHitsound 与 PlaySound 都写同一个列表；is_play_sound 区分一次性 PlaySound 与 SetHitsound
            HitsoundEv he{};
            he.t_ns = t_ns; he.floor = fl;
            he.hitsound = static_cast<int16_t>(hit_sound_index(rs.hitsound));
            he.game_sound = static_cast<int16_t>(rs.game_sound);
            he.volume = rs.volume;
            if (rs.is_play_sound) he.hold_len = -2.0f;   // -2 = 一次性 PlaySound
            out.hitsound_events.push_back(he);
            if (rs.is_play_sound) {
                PlaySoundEv pe{};
                pe.t_ns = t_ns;
                pe.key = rs.hitsound;
                pe.hitsound = static_cast<int16_t>(hit_sound_index(rs.hitsound));
                pe.volume = rs.volume;
                pe.pitch = rs.pitch;
                // SRC: ffxPlaySound.cs:63/83 —— `offset`(ms) 让排程提前、内置采样再跳过开头
                pe.offset_ns = static_cast<int64_t>(std::llround(rs.offset_ms * 1e6));
                pe.dur_ns = static_cast<int64_t>(rs.dur_ms * 1e6);
                pe.event_tag = rs.event_tag;
                pe.floor = fl;                                                  // 6.742
                pe.manual_only = out.event_manual(rs.floor, rs.origin_floor, rs.event_tag);               // 6.742：被条件槽收编则不自动播
                pe.origin_floor = rs.origin_floor;
                out.play_sound_events.push_back(std::move(pe));
            }
        }
    }
    if (!std::is_sorted(out.hitsound_events.begin(), out.hitsound_events.end(), cmp_t)) std::stable_sort(out.hitsound_events.begin(), out.hitsound_events.end(), cmp_t);
    if (!std::is_sorted(out.play_sound_events.begin(), out.play_sound_events.end(), cmp_t)) std::stable_sort(out.play_sound_events.begin(), out.play_sound_events.end(), cmp_t);
    // 6.739：PlaySound 的 tag 重放。src 必须是**已排序**表下标（音频层按 src 取音色/增益），
    //   所以从解析循环里挪到排序之后登记。
    for (int32_t i = 0; i < static_cast<int32_t>(out.play_sound_events.size()); ++i) {
        const auto& pe = out.play_sound_events[static_cast<size_t>(i)];
        if (!want_tagged(pe.origin_floor, pe.event_tag)) continue;
        TaggedAction ta{}; ta.tag = pe.event_tag; ta.floor = clamp_fl_ev(pe.floor); ta.origin_floor = pe.origin_floor; ta.event_t_ns = pe.t_ns; ta.delay_ns = delay_of(pe.floor, pe.t_ns); ta.kind = TFX_SOUND; ta.src = i;
        out.tagged_actions.push_back(std::move(ta));
    }

    // ---- 6.737：KillPlayer ----
    //   解析期只存了 floor / angleOffset / eventTag（KillPlayer.cpp），这里补时间轴时刻并登记 tag 动作。
    //   不给时间轴通道：ffxKillPlayer.cs:15-28 —— conditionalInfo 全 false（= 没被条件事件引用）时它什么都不做。
    for (size_t ki = 0; ki < out.kill_events.size(); ++ki) {
        KillEv& ke = out.kill_events[ki];
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(ke.floor, ke.angle_offset, 0.0, t_ns, dur_ns, fl);
        ke.t_ns = t_ns;
        ke.floor = fl;
        if (want_tagged(fl, ke.event_tag)) {
            TaggedAction ta{}; ta.tag = ke.event_tag; ta.floor = clamp_fl_ev(ke.floor); ta.origin_floor = fl; ta.event_t_ns = ke.t_ns; ta.delay_ns = delay_of(ke.floor, ke.t_ns); ta.kind = TFX_KILL;
            ta.src = static_cast<int32_t>(ki);
            out.tagged_actions.push_back(std::move(ta));
        }
    }

    out.holdsound_events.reserve(raw_holdsounds.size());
    for (const auto& rhs : raw_holdsounds) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rhs.floor, rhs.angle_offset, 0.0, t_ns, dur_ns, fl);
        HoldSoundEv ev{};
        ev.t_ns = t_ns;
        ev.floor = fl;
        ev.start_sound = rhs.start_sound;
        ev.loop_sound = rhs.loop_sound;
        ev.end_sound = rhs.end_sound;
        ev.mid_sound = rhs.mid_sound;
        ev.mid_type = rhs.mid_type;
        ev.mid_rel = rhs.mid_rel;
        ev.mid_delay_beats = rhs.mid_delay_beats;
        ev.volume = rhs.volume;
        out.holdsound_events.push_back(ev);
    }
    if (!std::is_sorted(out.holdsound_events.begin(), out.holdsound_events.end(), cmp_t)) {
        std::stable_sort(out.holdsound_events.begin(), out.holdsound_events.end(), cmp_t);
    }

    // Multitap / AutoPlayTiles / TileDimensions / 图标 / Checkpoint
    out.taps.reserve(raw_taps.size());
    for (const auto& rt : raw_taps) out.taps.push_back({rt.floor, static_cast<uint8_t>(std::clamp(rt.taps, 1, 99)), {0, 0, 0}});
    std::sort(out.taps.begin(), out.taps.end(), cmp_floor);
    if (!raw_taps.empty() && n_tiles > 0) {
        out.tile_taps.assign(n_tiles, 1);
        for (const auto& rt : raw_taps) {
            const int32_t f = clamp_fl_ev(rt.floor);
            out.tile_taps[static_cast<size_t>(f)] = std::max<int32_t>(1, rt.taps);
        }
    }
    if (!raw_autoplays.empty() && n_tiles > 0) {
        std::vector<RawAutoPlayEv> aps = raw_autoplays;
        std::stable_sort(aps.begin(), aps.end(), [](const RawAutoPlayEv& a, const RawAutoPlayEv& b) {
            return a.floor < b.floor;
        });
        out.tile_auto_flags.assign(n_tiles, 0u);
        uint8_t cur_auto = 0, cur_safe = 0, cur_status = 1;
        size_t ai = 0;
        for (size_t f = 0; f < n_tiles; ++f) {
            while (ai < aps.size() && aps[ai].floor <= static_cast<int32_t>(f)) {
                cur_auto = aps[ai].enabled ? 1u : 0u;
                cur_safe = aps[ai].safety_tiles ? 2u : 0u;
                cur_status = aps[ai].show_status ? 4u : 0u;
                ++ai;
            }
            out.tile_auto_flags[f] = static_cast<uint8_t>(cur_auto | cur_safe | cur_status);
            if (cur_safe) out.has_safety_tiles = true;
        }
    }

    if (!raw_dims.empty()) {
        if (!std::is_sorted(raw_dims.begin(), raw_dims.end(), cmp_floor)) std::stable_sort(raw_dims.begin(), raw_dims.end(), cmp_floor);
        for (size_t i = 0; i < raw_dims.size(); ++i) {
            DimSeg s{};
            s.first = raw_dims[i].floor;
            // 末段直接放到最后一块砖（原 `N = raw_angles.size()`，即 n_tiles - 1）
            s.last = (i + 1 < raw_dims.size()) ? (raw_dims[i + 1].floor - 1)
                                               : (static_cast<int32_t>(n_tiles) - 1);
            s.len = static_cast<float>(std::max(0.0, raw_dims[i].len / 100.0));
            s.wid = static_cast<float>(std::max(0.0, raw_dims[i].wid / 100.0));
            out.dim_segs.push_back(s);
        }
    }

    out.floor_icons.reserve(raw_icons.size());
    for (const auto& ri : raw_icons) {
        out.floor_icons.push_back({ri.floor, ri.icon, ri.flip, ri.gray, 0, ri.angle});
    }
    if (!std::is_sorted(out.floor_icons.begin(), out.floor_icons.end(), cmp_floor)) std::stable_sort(out.floor_icons.begin(), out.floor_icons.end(), cmp_floor);

    out.checkpoints.reserve(raw_checks.size());
    for (const auto& rch : raw_checks) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rch.floor, rch.ao, 0.0, t_ns, dur_ns, fl);
        out.checkpoints.push_back({t_ns, fl, rch.off, rch.event_tag,
                                   out.event_manual(rch.floor, rch.origin_floor, rch.event_tag), rch.origin_floor});
    }
    if (!std::is_sorted(out.checkpoints.begin(), out.checkpoints.end(), cmp_t)) std::stable_sort(out.checkpoints.begin(), out.checkpoints.end(), cmp_t);
    // 6.740：Checkpoint 的 tag 重放（src → 排序后 checkpoints 下标）
    for (int32_t i = 0; i < static_cast<int32_t>(out.checkpoints.size()); ++i) {
        const auto& cp = out.checkpoints[static_cast<size_t>(i)];
        if (!want_tagged(cp.origin_floor, cp.event_tag)) continue;
        TaggedAction ta{}; ta.tag = cp.event_tag; ta.floor = clamp_fl_ev(cp.floor); ta.origin_floor = cp.origin_floor; ta.event_t_ns = cp.t_ns; ta.delay_ns = delay_of(cp.floor, cp.t_ns); ta.kind = TFX_CHECKPOINT; ta.src = i;
        out.tagged_actions.push_back(std::move(ta));
    }

    out.hud_text_events.reserve(raw_hudtexts.size());
    for (const auto& rh : raw_hudtexts) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rh.floor, rh.angle_offset, rh.duration_beats, t_ns, dur_ns, fl);
        HudTextEv he{};
        he.t_ns = t_ns; he.dur_ns = dur_ns; he.ease = rh.ease;
        he.title = rh.title; he.title_color = rh.color;
        he.has_title = rh.has_title; he.has_color = rh.has_color; he.has_pos = rh.has_pos;
        he.pos_x = static_cast<float>(rh.px); he.pos_y = static_cast<float>(rh.py);
        he.shadow_color = rh.shadow; he.has_shadow = rh.has_shadow;
        he.congrats_text = rh.congrats_text; he.perfect_text = rh.perfect_text;
        he.has_congrats = rh.has_congrats; he.has_perfect = rh.has_perfect;
        he.event_tag = rh.event_tag;   // 6.738
        he.floor = fl;                 // 6.742
        he.manual_only = out.event_manual(rh.floor, rh.origin_floor, rh.event_tag);   // 6.744：收编看起始砖
        he.origin_floor = rh.origin_floor;
        out.hud_text_events.push_back(std::move(he));
    }
    if (!std::is_sorted(out.hud_text_events.begin(), out.hud_text_events.end(), cmp_t)) std::stable_sort(out.hud_text_events.begin(), out.hud_text_events.end(), cmp_t);

    out.set_text_events.reserve(raw_set_texts.size());
    for (const auto& rs : raw_set_texts) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rs.floor, rs.angle_offset, 0.0, t_ns, dur_ns, fl);
        out.set_text_events.push_back({t_ns, rs.tag, rs.text, rs.event_tag, fl, out.event_manual(rs.floor, rs.origin_floor, rs.event_tag), rs.origin_floor});   // 6.738/6.742/6.744：带 eventTag + 所在砖 + 起始砖收编
    }
    if (!std::is_sorted(out.set_text_events.begin(), out.set_text_events.end(), cmp_t)) std::stable_sort(out.set_text_events.begin(), out.set_text_events.end(), cmp_t);

    out.set_object_events.reserve(raw_set_objects.size());
    for (const auto& rs : raw_set_objects) {
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        // SRC: ffxSetObjectPlus.cs:241 `duration = evnt.GetFloat("duration") * crotchet`
        floor_time_info(rs.floor, rs.angle_offset, rs.duration_beats, t_ns, dur_ns, fl);
        SetObjectEv e = rs.ev;
        e.t_ns = t_ns; e.dur_ns = dur_ns;
        e.event_tag = rs.event_tag;   // 6.738
        e.floor = fl;                 // 6.742
        e.manual_only = out.event_manual(rs.floor, rs.origin_floor, rs.event_tag);   // 6.744：收编看起始砖
        e.origin_floor = rs.origin_floor;
        out.set_object_events.push_back(std::move(e));
    }
    if (!std::is_sorted(out.set_object_events.begin(), out.set_object_events.end(), cmp_t)) std::stable_sort(out.set_object_events.begin(), out.set_object_events.end(), cmp_t);

    // 带 eventTag 的视觉事件 → 可被 SetConditionalEvents / SetInputEvent 手动重放的动作
    // 6.738：SetText / SetDefaultText / SetObject 这三种"状态型"事件也支持 tag 重放。
    //   TaggedAction 塞不进整条事件（有字符串），所以 src 记"已排序事件表的下标"，
    //   手动触发时按 src 回查源事件、走各自的每帧覆盖通道（见 vfx.h VfxState::manual_*）。
    for (int32_t i = 0; i < static_cast<int32_t>(out.move_deco_events.size()); ++i) {
        const auto& e = out.move_deco_events[static_cast<size_t>(i)];
        if (!want_tagged(e.origin_floor, e.event_tag)) continue;
        TaggedAction ta{}; ta.tag = e.event_tag; ta.floor = clamp_fl_ev(e.floor); ta.origin_floor = e.origin_floor; ta.event_t_ns = e.t_ns; ta.delay_ns = delay_of(e.floor, e.t_ns); ta.kind = TFX_MOVE_DECO; ta.src = i;
        ta.dur_ns = e.duration_ns; ta.ease = e.ease;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (int32_t i = 0; i < static_cast<int32_t>(out.set_text_events.size()); ++i) {
        const auto& e = out.set_text_events[static_cast<size_t>(i)];
        if (!want_tagged(e.origin_floor, e.event_tag)) continue;
        TaggedAction ta{}; ta.tag = e.event_tag; ta.floor = clamp_fl_ev(e.floor); ta.origin_floor = e.origin_floor; ta.event_t_ns = e.t_ns; ta.delay_ns = delay_of(e.floor, e.t_ns); ta.kind = TFX_TEXT; ta.src = i;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (int32_t i = 0; i < static_cast<int32_t>(out.hud_text_events.size()); ++i) {
        const auto& e = out.hud_text_events[static_cast<size_t>(i)];
        if (!want_tagged(e.origin_floor, e.event_tag)) continue;
        TaggedAction ta{}; ta.tag = e.event_tag; ta.floor = clamp_fl_ev(e.floor); ta.origin_floor = e.origin_floor; ta.event_t_ns = e.t_ns; ta.delay_ns = delay_of(e.floor, e.t_ns); ta.kind = TFX_HUD; ta.src = i;
        ta.dur_ns = e.dur_ns; ta.ease = e.ease;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (int32_t i = 0; i < static_cast<int32_t>(out.set_object_events.size()); ++i) {
        const auto& e = out.set_object_events[static_cast<size_t>(i)];
        if (!want_tagged(e.origin_floor, e.event_tag)) continue;
        TaggedAction ta{}; ta.tag = e.event_tag; ta.floor = clamp_fl_ev(e.floor); ta.origin_floor = e.origin_floor; ta.event_t_ns = e.t_ns; ta.delay_ns = delay_of(e.floor, e.t_ns); ta.kind = TFX_OBJ; ta.src = i;
        ta.dur_ns = e.dur_ns; ta.ease = e.ease;
        out.tagged_actions.push_back(std::move(ta));
    }
    // 6.738：SetInputEvent 的 tag 重放 = 立刻把这条闸门装上（消费端见 render_frame.inl 的 latest 解析）
    for (int32_t i = 0; i < static_cast<int32_t>(out.input_events.size()); ++i) {
        const auto& e = out.input_events[static_cast<size_t>(i)];
        if (!want_tagged(e.origin_floor, e.event_tag)) continue;
        TaggedAction ta{}; ta.tag = e.event_tag; ta.floor = clamp_fl_ev(e.floor); ta.origin_floor = e.origin_floor; ta.event_t_ns = e.t_ns; ta.delay_ns = delay_of(e.floor, e.t_ns); ta.kind = TFX_INPUT; ta.src = i;
        out.tagged_actions.push_back(std::move(ta));
    }
    // 6.739：SetParticle / EmitParticle 的 tag 重放（消费端见 vfx 粒子求值块的 manual_ptwens / manual_pbursts）
    for (int32_t i = 0; i < static_cast<int32_t>(out.particle_set_events.size()); ++i) {
        const auto& e = out.particle_set_events[static_cast<size_t>(i)];
        if (!want_tagged(e.origin_floor, e.event_tag)) continue;
        TaggedAction ta{}; ta.tag = e.event_tag; ta.floor = clamp_fl_ev(e.floor); ta.origin_floor = e.origin_floor; ta.event_t_ns = e.t_ns; ta.delay_ns = delay_of(e.floor, e.t_ns); ta.kind = TFX_PTW; ta.src = i;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (int32_t i = 0; i < static_cast<int32_t>(out.particle_emit_events.size()); ++i) {
        const auto& e = out.particle_emit_events[static_cast<size_t>(i)];
        if (!want_tagged(e.origin_floor, e.event_tag)) continue;
        TaggedAction ta{}; ta.tag = e.event_tag; ta.floor = clamp_fl_ev(e.floor); ta.origin_floor = e.origin_floor; ta.event_t_ns = e.t_ns; ta.delay_ns = delay_of(e.floor, e.t_ns); ta.kind = TFX_PEMIT; ta.src = i;
        out.tagged_actions.push_back(std::move(ta));
    }
    auto raw_t_ns = [&](int32_t fl, double ao) -> int64_t {
        int64_t t_ns = 0, dur_ns = 0; int32_t cfl = 0;
        floor_time_info(fl, ao, 0.0, t_ns, dur_ns, cfl);
        return t_ns;
    };
    for (const auto& rf : raw_flashes) {
        if (!want_tagged(rf.origin_floor, rf.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rf.event_tag; ta.floor = clamp_fl_ev(rf.floor); ta.origin_floor = rf.origin_floor; ta.event_t_ns = raw_t_ns(rf.floor, rf.angle_offset); ta.delay_ns = delay_of_raw(rf.floor, rf.angle_offset); ta.kind = TFX_FLASH; ta.ease = rf.ease;
        ta.dur_ns = dur_from_beats(rf.floor, rf.duration_beats);
        ta.color = rf.start_color;
        ta.a = static_cast<int32_t>(rf.end_color);              // 终点色（原样塞进 int32）
        ta.f[0] = static_cast<float>(rf.start_opacity / 100.0);
        ta.f[1] = static_cast<float>(rf.end_opacity / 100.0);
        ta.i[0] = rf.plane;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rsh : raw_shakes) {
        if (!want_tagged(rsh.origin_floor, rsh.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rsh.event_tag; ta.floor = clamp_fl_ev(rsh.floor); ta.origin_floor = rsh.origin_floor; ta.event_t_ns = raw_t_ns(rsh.floor, rsh.angle_offset); ta.delay_ns = delay_of_raw(rsh.floor, rsh.angle_offset); ta.kind = TFX_SHAKE; ta.ease = rsh.ease;
        ta.dur_ns = dur_from_beats(rsh.floor, rsh.duration_beats);
        ta.f[0] = static_cast<float>(rsh.strength); ta.f[1] = static_cast<float>(rsh.intensity);
        ta.i[0] = rsh.fade_out;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rb : raw_blooms) {
        if (!want_tagged(rb.origin_floor, rb.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rb.event_tag; ta.floor = clamp_fl_ev(rb.floor); ta.origin_floor = rb.origin_floor; ta.event_t_ns = raw_t_ns(rb.floor, rb.angle_offset); ta.delay_ns = delay_of_raw(rb.floor, rb.angle_offset); ta.kind = TFX_BLOOM; ta.ease = rb.ease;
        ta.dur_ns = dur_from_beats(rb.floor, rb.duration_beats);
        ta.f[0] = static_cast<float>(rb.threshold); ta.f[1] = static_cast<float>(rb.intensity);
        ta.i[0] = rb.enabled; ta.color = rb.color;
        out.tagged_actions.push_back(std::move(ta));
    }
    // TFX_FILTER 已在上方 raw_filters 循环内携带完整 FilterEvent 填入 manual_filter_events 与 tagged_actions
    for (const auto& rm : raw_moves) {
        if (!want_tagged(rm.origin_floor, rm.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rm.event_tag; ta.floor = clamp_fl_ev(rm.floor); ta.origin_floor = rm.origin_floor; ta.event_t_ns = raw_t_ns(rm.floor, rm.angle_offset); ta.delay_ns = delay_of_raw(rm.floor, rm.angle_offset); ta.kind = TFX_MOVETRACK; ta.ease = rm.ease;
        ta.dur_ns = dur_from_beats(rm.floor, rm.duration_beats);
        ta.a = resolve_tile_ref(rm.floor, rm.start_off, rm.start_rel);
        ta.b = resolve_tile_ref(rm.floor, rm.end_off, rm.end_rel);
        ta.f[0] = static_cast<float>(rm.dx); ta.f[1] = static_cast<float>(rm.dy);
        ta.f[2] = static_cast<float>(rm.rot_deg); ta.f[3] = static_cast<float>(rm.scale / 100.0);
        ta.f[4] = static_cast<float>(rm.opacity / 100.0);
        ta.f[5] = static_cast<float>(rm.scale_y / 100.0);
        ta.i[0] = rm.has_dx; ta.i[1] = rm.has_dy; ta.i[2] = rm.has_rot;
        ta.i[3] = rm.has_scale; ta.i[4] = rm.has_opacity; ta.i[5] = rm.has_scale_y;
        ta.gap_length = rm.gap_length;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (size_t rci = 0; rci < raw_recolors.size(); ++rci) {
        const auto& rc = raw_recolors[rci];
        if (!want_tagged(rc.origin_floor, rc.event_tag)) continue;
        int64_t t_ns = 0, dur_ns = 0; int32_t fl = 0;
        floor_time_info(rc.floor, rc.angle_offset, rc.duration_beats, t_ns, dur_ns, fl);
        int32_t s_fl = resolve_tile_ref(fl, rc.start_off, rc.start_rel);
        int32_t e_fl = resolve_tile_ref(fl, rc.end_off, rc.end_rel);
        if (s_fl > e_fl) std::swap(s_fl, e_fl);
        const int32_t mr_idx = static_cast<int32_t>(out.manual_recolor_events.size());
        RecolorTrackEvent rce{
            t_ns, dur_ns, s_fl, e_fl, rc.color, rc.style, rc.has_color, rc.has_style, rc.ease,
            static_cast<float>(rc.glow), rc.has_glow, {0, 0, 0}, 0u, rc.gap_length,
            rc.color2, rc.has_color2, rc.type, rc.pulse, {0, 0, 0},
            rc.anim_dur > 1e-4f ? rc.anim_dur : 2.0f,
            rc.pulse_len >= 1.0f ? rc.pulse_len : 10.0f,
            rc_tex_ids[rci], rc_tex_scales[rci], rc_has_tex[rci]
        };
        out.manual_recolor_events.push_back(rce);
        TaggedAction ta{}; ta.tag = rc.event_tag; ta.floor = clamp_fl_ev(rc.floor); ta.origin_floor = rc.origin_floor; ta.event_t_ns = t_ns; ta.delay_ns = delay_of_raw(rc.floor, rc.angle_offset); ta.kind = TFX_RECOLOR; ta.ease = rc.ease;
        ta.dur_ns = dur_ns; ta.src = mr_idx;
        ta.a = s_fl; ta.b = e_fl; ta.color = rc.color;
        ta.i[0] = rc.has_color; ta.i[1] = rc.has_style; ta.i[2] = rc.style;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rc : raw_cams) {
        if (!want_tagged(rc.origin_floor, rc.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rc.event_tag; ta.floor = clamp_fl_ev(rc.floor); ta.origin_floor = rc.origin_floor; ta.event_t_ns = raw_t_ns(rc.floor, rc.angle_offset); ta.delay_ns = delay_of_raw(rc.floor, rc.angle_offset); ta.kind = TFX_CAMERA; ta.ease = rc.ease;
        ta.dur_ns = dur_from_beats(rc.floor, rc.duration_beats);
        ta.a = rc.floor;
        ta.b = static_cast<int32_t>(std::llround(rc.angle_offset * 1000.0));
        ta.f[0] = static_cast<float>(rc.pos_x); ta.f[1] = static_cast<float>(rc.pos_y);
        ta.f[2] = static_cast<float>(rc.rot); ta.f[3] = static_cast<float>(rc.zoom);
        ta.i[0] = rc.has_pos; ta.i[1] = rc.has_rot; ta.i[2] = rc.has_zoom; ta.i[3] = static_cast<uint8_t>(rc.rel);
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rf : raw_fps) {
        if (!want_tagged(rf.origin_floor, rf.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rf.event_tag; ta.floor = clamp_fl_ev(rf.floor); ta.origin_floor = rf.origin_floor; ta.event_t_ns = raw_t_ns(rf.floor, rf.angle_offset); ta.delay_ns = delay_of_raw(rf.floor, rf.angle_offset); ta.kind = TFX_FPS;
        ta.i[0] = rf.enabled; ta.f[0] = rf.fps;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (int32_t i = 0; i < static_cast<int32_t>(out.bg_color_events.size()); ++i) {
        const auto& rb = out.bg_color_events[static_cast<size_t>(i)];
        if (!want_tagged(rb.origin_floor, rb.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rb.event_tag; ta.floor = clamp_fl_ev(rb.floor); ta.origin_floor = rb.origin_floor; ta.event_t_ns = rb.t_ns; ta.delay_ns = delay_of(rb.floor, rb.t_ns); ta.kind = TFX_BGCOLOR; ta.src = i; ta.color = rb.color; ta.i[0] = (rb.image_id >= 0) ? 1 : 0;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rh : raw_halls) {
        if (!want_tagged(rh.origin_floor, rh.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rh.event_tag; ta.floor = clamp_fl_ev(rh.floor); ta.origin_floor = rh.origin_floor; ta.event_t_ns = raw_t_ns(rh.floor, rh.angle_offset); ta.delay_ns = delay_of_raw(rh.floor, rh.angle_offset); ta.kind = TFX_HALL; ta.i[0] = rh.enabled;
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rs : raw_scrolls) {
        if (!want_tagged(rs.origin_floor, rs.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rs.event_tag; ta.floor = clamp_fl_ev(rs.floor); ta.origin_floor = rs.origin_floor; ta.event_t_ns = raw_t_ns(rs.floor, rs.angle_offset); ta.delay_ns = delay_of_raw(rs.floor, rs.angle_offset); ta.kind = TFX_SCROLL;
        ta.f[0] = static_cast<float>((rs.sx / 100.0) * pitch_mul);
        ta.f[1] = static_cast<float>((rs.sy / 100.0) * pitch_mul);
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rst : raw_screen_tiles) {
        if (!want_tagged(rst.origin_floor, rst.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rst.event_tag; ta.floor = clamp_fl_ev(rst.floor); ta.origin_floor = rst.origin_floor; ta.event_t_ns = raw_t_ns(rst.floor, rst.angle_offset); ta.delay_ns = delay_of_raw(rst.floor, rst.angle_offset); ta.kind = TFX_SCREENTILE; ta.ease = rst.ease;
        ta.dur_ns = dur_from_beats(rst.floor, rst.duration_beats);
        ta.f[0] = static_cast<float>(rst.tile_x); ta.f[1] = static_cast<float>(rst.tile_y);
        out.tagged_actions.push_back(std::move(ta));
    }
    for (const auto& rsp : raw_scale_planets) {
        if (!want_tagged(rsp.origin_floor, rsp.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rsp.event_tag; ta.floor = clamp_fl_ev(rsp.floor); ta.origin_floor = rsp.origin_floor; ta.event_t_ns = raw_t_ns(rsp.floor, rsp.angle_offset); ta.delay_ns = delay_of_raw(rsp.floor, rsp.angle_offset); ta.kind = TFX_SCALE_PLANETS; ta.ease = rsp.ease;
        ta.dur_ns = dur_from_beats(rsp.floor, rsp.duration_beats);
        ta.f[0] = static_cast<float>(rsp.scale / 100.0); ta.i[0] = rsp.target;
        out.tagged_actions.push_back(std::move(ta));
    }
    // 6.736：ScaleRadius 支持手动触发（原版 ffxScaleRadiusPlus 同样继承 ffxPlusBase，可被 tag 重放）
    for (const auto& rr : raw_scale_radii) {
        if (!want_tagged(rr.origin_floor, rr.event_tag)) continue;
        TaggedAction ta{}; ta.tag = rr.event_tag; ta.floor = clamp_fl_ev(rr.floor); ta.origin_floor = rr.origin_floor; ta.event_t_ns = raw_t_ns(rr.floor, rr.angle_offset); ta.delay_ns = delay_of_raw(rr.floor, rr.angle_offset); ta.kind = TFX_SCALE_RADIUS;
        ta.f[0] = static_cast<float>(rr.scale / 100.0);
        out.tagged_actions.push_back(std::move(ta));
    }
    {
        std::stable_sort(out.tagged_actions.begin(), out.tagged_actions.end(),
                         [](const TaggedAction& a, const TaggedAction& b) { return a.tag < b.tag; });
    }
    // 6.744：收编判定(cond_owned)已在 chart.cpp 展开前用 chart_build_cond_owned 建好；
    //   三种状态型事件在各自构建循环里直接按 origin_floor 打 manual_only（见上）。
}


// HYPERORBIT_DUMPBLOOM=1：打印 75–95 s 窗口的 bloom 事件真值（从 chart.cpp 挪来）
static void dump_bloom_events(const Chart& c) {
    if (!EngineConfig::get().dumpbloom) return;
    std::fprintf(stderr, "[BloomEv] count=%zu\n", c.bloom_events.size());
    for (size_t i = 0; i < c.bloom_events.size(); ++i) {
        const auto& b = c.bloom_events[i];
        if (b.t_ns >= static_cast<int64_t>(75.0e9) && b.t_ns <= static_cast<int64_t>(95.0e9))
            std::fprintf(stderr, "[BloomEv] %zu t=%.3f dur=%.3f int=%.2f thr=%.2f col=%08x en=%d\n",
                         i, static_cast<double>(b.t_ns) / 1e9, static_cast<double>(b.duration_ns) / 1e9,
                         static_cast<double>(b.intensity), static_cast<double>(b.threshold), b.color, static_cast<int>(b.enabled));
    }

}
