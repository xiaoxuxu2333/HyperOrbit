// systems/post/vfx.cpp — 后处理链装配：按事件表算出每趟滤镜参数与 PostPS 常量。
#include "systems/post/vfx.h"
#include "config.h"

#include "filters/filter_temps.h"   // 6.559：滤镜求值体在 src\filters 下，一个滤镜一个 TU

#include "events/ev_common.h"
#include "events/events.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include <unordered_map>

namespace {

// 事件侧共用的小工具（kMoveStartLatencyNs / eval_progress / move_hits_floor / unpack_col / pack_col）
//   现在只有一份，在 src\events\ev_common.h；这里只把它们拉进本 TU。
using ho::events::eval_progress;
using ho::events::kMoveStartLatencyNs;
using ho::events::move_hits_floor;
using ho::events::pack_col;
using ho::events::unpack_col;

// SRC: UnityEngine.Color.HSVToRGB —— AddObject-Floor 的 Rainbow 轨道色要用它（scrFloor.cs:1261）
inline void hsv_to_rgb(float h, float s, float v, float out[3]) {
    h = h - std::floor(h);
    const float hh = h * 6.0f;
    const int i = static_cast<int>(hh) % 6;
    const float f = hh - std::floor(hh);
    const float p = v * (1.0f - s);
    const float q = v * (1.0f - s * f);
    const float t = v * (1.0f - s * (1.0f - f));
    switch (i) {
    case 0: out[0] = v; out[1] = t; out[2] = p; break;
    case 1: out[0] = q; out[1] = v; out[2] = p; break;
    case 2: out[0] = p; out[1] = v; out[2] = t; break;
    case 3: out[0] = p; out[1] = q; out[2] = v; break;
    case 4: out[0] = t; out[1] = p; out[2] = v; break;
    default: out[0] = v; out[1] = p; out[2] = q; break;
    }
}

inline void rgb_to_hsv(const float c[3], float& h, float& s, float& v) {
    const float mx = std::max(c[0], std::max(c[1], c[2]));
    const float mn = std::min(c[0], std::min(c[1], c[2]));
    const float d = mx - mn;
    v = mx;
    s = (mx > 1e-6f) ? (d / mx) : 0.0f;
    if (d <= 1e-6f) { h = 0.0f; return; }
    float r;
    if (mx == c[0]) r = (c[1] - c[2]) / d + ((c[1] < c[2]) ? 6.0f : 0.0f);
    else if (mx == c[1]) r = (c[2] - c[0]) / d + 2.0f;
    else r = (c[0] - c[1]) / d + 4.0f;
    h = r / 6.0f;
}

inline double pos_fmod(double x, double m) {
    const double r = std::fmod(x, m);
    return (r < 0.0) ? (r + m) : r;
}

} // namespace

static void eval_filters_for_plane(const Chart& chart, int64_t t_ns, uint8_t target_plane, VfxState& out,
                                   const std::vector<VfxState::ManualFilterRef>* manual = nullptr);
static bool deco_tag_matches(std::string_view deco_tags, std::string_view ev_tags);

void eval_vfx(const Chart& chart, int64_t t_ns, size_t vis_start, size_t vis_end,
              double cam_x, double cam_y, double half_w, double half_h, VfxState& out,
              double red_x, double red_y, double blue_x, double blue_y,
              const std::vector<std::pair<uint32_t, uint32_t>>* img_dims,
              double cam_rot_deg, double wall_time_sec,
              double green_x, double green_y) {
    out.wall_time_sec = wall_time_sec;
    drain_delayed(chart, t_ns, out);   // 6.745：到点的 StartEffectWithOffset 延迟触发
    dispatch_oncp_events(chart, t_ns, out);
    unpack_col(chart.settings.bg_color, out.bg_color);
    bool has_bg_img = chart.settings.bg_has_image;
    // 6.315：settings.bgImage 的图像（scnGame.cs:1905-1912 开局 SetCustomBG）
    out.bg_img_id = chart.settings.bg_image_id;
    unpack_col(chart.settings.bg_image_color, out.bg_img_color);
    // 设置级四项（scnGame.cs:1912 的实参）——以前这里硬编码 1/0/1.0，等于设置面板不生效
    out.bg_img_lock_rot = chart.settings.bg_lock_rot_set;
    out.bg_img_mode = chart.settings.bg_display_mode_set;
    out.bg_img_scaling = chart.settings.bg_scaling_set;
    out.bg_img_loop = chart.settings.bg_loop_set;
    out.bg_img_smooth = chart.settings.bg_image_smoothing;
    // SRC: scnGame.cs:1914-1922 FitToScreen 时禁用 parallax（恒 100%）
    out.bg_img_par_x = (chart.settings.bg_display_mode_set == 0) ? 100.0f : chart.settings.bg_parallax_x;
    out.bg_img_par_y = (chart.settings.bg_display_mode_set == 0) ? 100.0f : chart.settings.bg_parallax_y;
    // SRC: scrFloor.cs:1623-1655 SetTrackStyle —— 先按风格定 _ShadowColor 默认：
    //   Standard/Gems 黑 0.45、Neon/NeonLight 白 0.35、Basic/Minimal 透明；谱面给了就整色覆盖。
    {
        uint32_t dflt = 0x73000000u;
        const int st = static_cast<int>(chart.settings.track_style);
        if (st == 1 || st == 2) dflt = 0x59FFFFFFu;
        // 6.504 修正：SetTrackStyle 里清阴影的是 **Basic(3) 和 Minimal(5)**，Gems(4) 走 default
        //   分支保持黑 0.45（旧代码把 4 也清了、把 5 漏成黑）。SRC: scrFloor.cs:1623-1655 四种分支。
        else if (st == 3 || st == 5) dflt = 0x00000000u;
        out.floor_shadow_color = chart.settings.has_track_shadow_color ? chart.settings.track_shadow_color : dflt;
        out.floor_icon_outline = chart.settings.floor_icon_outlines;
    }
    // 事件求值：一个事件一个 TU（src\events\*.cpp）。下面各调用点按**原求值顺序**排列，
    //   顺序本身有语义（后面的覆盖前面的），别随手动。
    ho::events::EvCtx evc{chart, t_ns, static_cast<int32_t>(vis_start), static_cast<int32_t>(vis_end), out};

    // SetBackground（BgColor 事件）
    (void)has_bg_img;
    ho::events::ev_bg_color(evc);
    has_bg_img = (out.bg_img_id >= 0);
    const bool has_bg_vid = !chart.settings.bg_video.empty();
    const bool any_default_part = chart.settings.bg_default_tile || (chart.settings.bg_default_shape_type != 2);
    out.default_bg_visible = !has_bg_img && !has_bg_vid && chart.settings.bg_show_default_if_no_image && any_default_part;

    // Flash (Foreground and Background planes)
    ho::events::ev_flash(evc);

    // 6.209 证据（重要，纠正一个错误推断）：
    //   `scrController.EnableHallOfMirrors()` 全部实现只有一句——
    //     `scrCamera.instance.Bgcamstatic.clearFlags = homEnabled ? CameraClearFlags.Depth : CameraClearFlags.Color;`
    //   即 HallOfMirrors **不是镜面 shader，而是「背景相机不清 Color」**：背景层逐帧叠上去、永不清屏。
    //   背景层由 `Bgcamstatic` 渲染，而 `ffxFlashPlus.UpdateFlashLayer()` 把 Background 平面放到 **layer=10**
    //   → layer 10 正是背景相机的层（主相机 culling=652183 不含 bit10，所以主画面看不到它，但背景层看得到）。
    //   ⇒ Background Flash 是「画进背景层」的黑罩：HOM 开时它会按 (1-a) 逐帧擦掉背景累积，
    //     这也是 90/86 段整屏亮度对不上的机制根源。
    //   默认保持旧行为（整屏擦除，效果近似），`HYPERORBIT_BGFLASH=0` 可关掉做对照：
    //     86.563 关掉后 full-G 由 42.2 变 202.0（原版 99.3）⇒ 光靠关/开都不对，
    //     正确做法是「只对背景层累积 + 只对背景层擦除」，属待做（见 docs\待做清单.md）。
    {
        static const bool kBgFlashOff = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_BGFLASH");
            return s != nullptr && std::atoi(s) == 0;
        }();
        if (kBgFlashOff) out.bg_flash[3] = 0.0f;
    }

    // 诊断开关：HYPERORBIT_NOFLASH=1 零掉两层闪白，用来判断"整帧恒定抬亮"是不是 Flash 残留
    if (EngineConfig::get().noflash) {
        out.bg_flash[3] = 0.0f;
        out.fg_flash[3] = 0.0f;
    }

    // ShakeScreen
    ho::events::ev_shake_screen(evc);

    // Bloom
    ho::events::ev_bloom(evc);

    // ScalePlanets
    ho::events::ev_scale_planets(evc);

    // ScaleRadius
    ho::events::ev_scale_radius(evc);

    eval_filters_for_plane(chart, t_ns, 1, out, &out.manual_filters);

    // ScreenTile
    ho::events::ev_screen_tile(evc);

    // HallOfMirrors
    ho::events::ev_hall_of_mirrors(evc);

    // ScreenScroll（屏幕空间 UV 偏移 = 速度的时间积分）
    ho::events::ev_screen_scroll(evc);

    // SetPlanetRotation：不产生朝向角残留（原因见 set_planet_rotation.cpp）
    ho::events::ev_set_planet_rotation(evc);

    // Checkpoint 闪白（原版 scrCheckpoint 0.3 白闪，0.4s 衰减）
    ho::events::ev_checkpoint(evc);
    // 通关终点门白闪（SRC: scrController.cs:1927 OnLandOnPortal -> scrFlash.Flash(Color.white.WithAlpha(0.4f)), 0.4s 线性衰减）
    if (!EngineConfig::get().noflash && chart.total_duration_ns > 0 && t_ns >= chart.total_duration_ns) {
        double dt = static_cast<double>(t_ns - chart.total_duration_ns) / 1e9;
        if (dt >= 0.0 && dt < 0.4) {
            const float inv = static_cast<float>(1.0 - dt / 0.4);
            const float a = 0.4f * inv;
            if (a > out.extra_flash[3]) {
                out.extra_flash[0] = inv;
                out.extra_flash[1] = inv;
                out.extra_flash[2] = inv;
                out.extra_flash[3] = a;
            }
        }
    }

    // MoveTrack / RecolorTrack：先清空，静态事件和一次性 tag 事件都往里加
    out.active_moves.clear();
    out.active_recolors.clear();

    // tag 触发的一次性效果（SetConditionalEvents / SetInputEvent）：
    //   过期剔除 + 按 kind 分发在 src\events\one_shots.cpp，各 kind 的求值体在各事件 TU。
    ho::events::ev_one_shots(evc);

    // 时间轴事件：MoveTrack / RecolorTrack 各自管自己的 active_* 列表与 move/recolor 砖窗口
    ho::events::ev_move_track(evc);
    ho::events::ev_recolor_track(evc);

    // Decorations + MoveDecorations
    out.bg_decos.clear();
    out.fg_decos.clear();
    out.mask_decos.clear();
    out.text_items.clear();
    out.particles.clear();
    out.obj_floors.clear();
    out.obj_planets.clear();
    out.obj_bubbles.clear();
    // SetDefaultText 改的是 HUD 关卡名，与装饰层无关：即使 0 装饰也要每帧求值
    out.hud_title = VfxState::HudTitle{};
    // SRC: LevelData.cs:337-338 —— SetDefaultText 未触发前，标题色取 miscSettings 的默认文本色
    out.hud_title.color = chart.settings.hud_text_color;
    out.hud_title.shadow = chart.settings.hud_text_shadow;
    out.custom_congrats_text = chart.settings.congrats_text;
    out.custom_perfect_text = chart.settings.perfect_text;
    if (chart.decorations.empty() && chart.hud_text_events.empty()) {
        if (out.cached_chart != &chart) {
            out.cached_chart = &chart;
            out.move_targets.clear();
            out.deco_move_events.clear();
            out.set_text_targets.clear();
            out.set_obj_targets.clear();
            out.tag_vis_groups.clear();
            out.deco_init_hidden.clear();
            out.sorted_deco_order.clear();
            out.base_work_decos.clear();
            out.settled_work_decos.clear();
            out.work_decos.clear();
            out.dirty_decos.clear();
            out.dirty_deco_mark.clear();
            out.base_obj_states.clear();
            out.settled_obj_states.clear();
            out.obj_states.clear();
            out.settled_depth_dirty = false;
            out.settled_move_idx = 0;
            out.settled_obj_idx = 0;
            out.settled_text_idx = 0;
        }
        out.prev_eval_t_ns = t_ns;
        return;
    }

    static const bool eqdepth_rev = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_DECO_EQDEPTH");
        if (!s || !*s) return true;
        if (s[0] == 'a' || s[0] == 'A' || s[0] == '0') return false;
        if (s[0] == 'b' || s[0] == 'B') return false;
        return true;
    }();
    static const bool eqdepth_bgrev = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_DECO_EQDEPTH");
        return s && *s && (s[0] == 'b' || s[0] == 'B');
    }();
    if (out.cached_chart != &chart) {
        out.cached_chart = &chart;
        // 遮罩双路径判定：
        //   v15+ 现代 SpriteAlphaMask 路径需要 tagged mask target（非空/非 "NO TAG"）与消费者
        //   tag token 精确匹配；旧谱面全部是空 maskingTarget 且 version 15/19 的 settings 写
        //   disableV15Features=false，但原版 scrController.disableV15Features 字段始终为 true
        //   （证据集里没有赋值），真实运行时走旧 SpriteMask 路径。这里只有在 settings 明确
        //   启用 v15 且谱面确实存在 tagged mask 时才切入现代路径，避免把旧遮罩谱全部清空。
        bool has_tagged_mask = false;
        for (const auto& dd : chart.decorations) {
            if (dd.masking_type == 1 && !dd.mask_target_tag.empty() && dd.mask_target_tag != "NO TAG") {
                has_tagged_mask = true;
                break;
            }
        }
        out.mask_modern = (!chart.settings.disable_v15_features && has_tagged_mask) ? 1 : 0;
        out.move_targets.assign(chart.move_deco_events.size(), {});
        out.set_text_targets.assign(chart.set_text_events.size(), {});
        std::unordered_map<std::string_view, std::vector<uint32_t>> tag_index;
        for (uint32_t di = 0; di < chart.decorations.size(); ++di) {
            std::string_view ts = chart.decorations[di].tag;
            // SRC: scrDecoration.cs:729-737 —— 空 tag 归一成 "NO TAG" 并照常注册；
            //   ffxMoveDecorationsPlus.cs:477-482 空事件 tag 同样回退成 ["NO TAG"]。
            //   "NO TAG" 是含空格的特殊单 token，不能被空格拆成 "NO" + "TAG"。
            if (ts == "NO TAG") {
                tag_index["NO TAG"].push_back(di);
                continue;
            }
            bool any_tok = false;
            size_t i = 0;
            while (i < ts.size()) {
                while (i < ts.size() && ts[i] == ' ') ++i;
                size_t j = i;
                while (j < ts.size() && ts[j] != ' ') ++j;
                if (j > i) { tag_index[ts.substr(i, j - i)].push_back(di); any_tok = true; }
                i = j;
            }
            if (!any_tok) tag_index["NO TAG"].push_back(di);
        }
        for (size_t mi = 0; mi < chart.move_deco_events.size(); ++mi) {
            std::string_view ms = chart.move_deco_events[mi].tag;
            if (ms == "NO TAG") {
                auto it = tag_index.find(std::string_view("NO TAG"));
                if (it != tag_index.end())
                    for (uint32_t di : it->second) out.move_targets[mi].push_back(di);
                continue;
            }
            bool any_tok = false;
            size_t i = 0;
            while (i < ms.size()) {
                while (i < ms.size() && ms[i] == ' ') ++i;
                size_t j = i;
                while (j < ms.size() && ms[j] != ' ') ++j;
                if (j > i) {
                    any_tok = true;
                    auto it = tag_index.find(ms.substr(i, j - i));
                    if (it != tag_index.end()) {
                        for (uint32_t di : it->second) out.move_targets[mi].push_back(di);
                    }
                }
                i = j;
            }
            if (!any_tok) {
                auto it = tag_index.find(std::string_view("NO TAG"));
                if (it != tag_index.end())
                    for (uint32_t di : it->second) out.move_targets[mi].push_back(di);
            }
        }
        // Pre-sort decorations once by (depth desc, eqdepth_rev / eqdepth_bgrev) and store
        // base_work_decos / settled_work_decos / work_decos sequentially in that order.
        const size_t n_deco_total = chart.decorations.size();
        out.sorted_deco_order.resize(n_deco_total);
        for (size_t i = 0; i < n_deco_total; ++i) out.sorted_deco_order[i] = static_cast<uint32_t>(i);
        std::sort(out.sorted_deco_order.begin(), out.sorted_deco_order.end(), [&](uint32_t a, uint32_t b) {
            const int32_t da = chart.decorations[a].depth;
            const int32_t db = chart.decorations[b].depth;
            if (da != db) return da > db;
            if (eqdepth_rev) return a > b;
            if (eqdepth_bgrev && da >= 0) return a > b;
            return a < b;
        });
        std::vector<uint32_t> orig_to_sorted(n_deco_total);
        for (size_t si = 0; si < n_deco_total; ++si) {
            orig_to_sorted[out.sorted_deco_order[si]] = static_cast<uint32_t>(si);
        }
        for (size_t mi = 0; mi < chart.move_deco_events.size(); ++mi) {
            for (uint32_t& di : out.move_targets[mi]) di = orig_to_sorted[di];
            if (out.move_targets[mi].size() > 1) {
                std::sort(out.move_targets[mi].begin(), out.move_targets[mi].end());
                out.move_targets[mi].erase(std::unique(out.move_targets[mi].begin(), out.move_targets[mi].end()), out.move_targets[mi].end());
            }
        }
        out.deco_move_events.assign(n_deco_total, {});
        for (size_t mi = 0; mi < chart.move_deco_events.size(); ++mi) {
            for (uint32_t di : out.move_targets[mi]) {
                out.deco_move_events[di].push_back(static_cast<uint32_t>(mi));
            }
        }
        // 按 tag 归并"被可见性事件开关"的装饰。只有 mask bit0（visible）命中的事件才
        //   纳入；纯位移/旋转/颜色事件不改变可见性，不需要进这个索引。
        {
            std::unordered_map<std::string, std::vector<uint32_t>> tag_vis;
            std::unordered_map<std::string, int64_t> tag_vis_t;
            for (size_t mi = 0; mi < chart.move_deco_events.size(); ++mi) {
                const auto& md = chart.move_deco_events[mi];
                if ((md.mask & (1u << 0)) == 0) continue;
                for (uint32_t di : out.move_targets[mi]) {
                    tag_vis[md.tag].push_back(di);
                    tag_vis_t[md.tag] = std::max(tag_vis_t[md.tag], md.t_ns);
                }
            }
            out.tag_vis_groups.clear();
            for (auto& kv : tag_vis) {
                auto& g = out.tag_vis_groups.emplace_back();
                g.tag = kv.first;
                g.deco_idx = std::move(kv.second);
                std::sort(g.deco_idx.begin(), g.deco_idx.end());
                g.deco_idx.erase(std::unique(g.deco_idx.begin(), g.deco_idx.end()), g.deco_idx.end());
                g.last_event_t_ns = tag_vis_t[kv.first];
            }
            // 未被可见性事件管理、初值即 false 的装饰：fast-path 直接跳过整段求值。
            out.deco_init_hidden.clear();
            {
                std::vector<uint8_t> managed(n_deco_total, 0);
                for (const auto& g : out.tag_vis_groups)
                    for (uint32_t di : g.deco_idx) managed[di] = 1;
                for (size_t si = 0; si < n_deco_total; ++si) {
                    if (!managed[si] && !chart.decorations[out.sorted_deco_order[si]].visible)
                        out.deco_init_hidden.push_back(static_cast<uint32_t>(si));
                }
            }
        }
        for (size_t si = 0; si < chart.set_text_events.size(); ++si) {
            std::string_view ms = chart.set_text_events[si].tag;
            bool any_tok = false;
            size_t i = 0;
            while (i < ms.size()) {
                while (i < ms.size() && (ms[i] == ' ' || ms[i] == '\t')) ++i;
                size_t j = i;
                while (j < ms.size() && ms[j] != ' ' && ms[j] != '\t') ++j;
                if (j > i) {
                    any_tok = true;
                    auto it = tag_index.find(ms.substr(i, j - i));
                    if (it != tag_index.end()) {
                        for (uint32_t di : it->second) out.set_text_targets[si].push_back(orig_to_sorted[di]);
                    }
                }
                i = j;
            }
            if (!any_tok) {
                auto it = tag_index.find(std::string_view("NO TAG"));
                if (it != tag_index.end())
                    for (uint32_t di : it->second) out.set_text_targets[si].push_back(orig_to_sorted[di]);
            }
            if (out.set_text_targets[si].size() > 1) {
                std::sort(out.set_text_targets[si].begin(), out.set_text_targets[si].end());
                out.set_text_targets[si].erase(std::unique(out.set_text_targets[si].begin(), out.set_text_targets[si].end()), out.set_text_targets[si].end());
            }
        }
        out.base_work_decos.resize(n_deco_total);
        // SRC: ffxSetObjectPlus.cs:104-236 —— 与 MoveDecorations 同一套 tag 命中表；
        //   原版目标限定 scrObjectDecoration（AddObject 生成），故这里也照走 tag（类型在套用时按 kind 判）。
        out.set_obj_targets.assign(chart.set_object_events.size(), {});
        for (size_t oi = 0; oi < chart.set_object_events.size(); ++oi) {
            std::string_view ms = chart.set_object_events[oi].tag;
            bool any_tok = false;
            size_t i = 0;
            while (i < ms.size()) {
                while (i < ms.size() && (ms[i] == ' ' || ms[i] == '\t')) ++i;
                size_t j = i;
                while (j < ms.size() && ms[j] != ' ' && ms[j] != '\t') ++j;
                if (j > i) {
                    any_tok = true;
                    auto it = tag_index.find(ms.substr(i, j - i));
                    if (it != tag_index.end()) {
                        for (uint32_t di : it->second) out.set_obj_targets[oi].push_back(di);
                    }
                }
                i = j;
            }
            if (!any_tok) {
                auto it = tag_index.find(std::string_view("NO TAG"));
                if (it != tag_index.end())
                    for (uint32_t di : it->second) out.set_obj_targets[oi].push_back(di);
            }
            if (out.set_obj_targets[oi].size() > 1) {
                std::sort(out.set_obj_targets[oi].begin(), out.set_obj_targets[oi].end());
                out.set_obj_targets[oi].erase(std::unique(out.set_obj_targets[oi].begin(), out.set_obj_targets[oi].end()),
                                              out.set_obj_targets[oi].end());
            }
        }
        // 对象装饰初值 = 谱面 AddObject 参数（渲染端逐帧从这里回落，再叠加 SetObject 事件）
        out.base_obj_states.assign(chart.decorations.size(), VfxState::ObjState{});
        for (size_t di = 0; di < chart.decorations.size(); ++di) {
            const ObjectFields& of = chart.decorations[di].obj;
            VfxState::ObjState& st = out.base_obj_states[di];
            // 主色槽按对象类型取：Planet 用 planetColor，Floor 用 trackColor（两套字段互不通用）
            st.color = (of.type == 1) ? of.planet_color : of.track_color;
            st.tail = of.planet_tail_color;
            st.color2 = of.track2_color;
            st.glow = of.track_glow_color;
            st.angle = of.track_angle;
            st.opacity = of.track_opacity;
            st.anim = of.track_color_anim;
            st.color_type = of.track_color_type;
            st.style = of.track_style;
            st.glow_on = of.track_glow_en;
            st.icon = of.track_icon;
            st.icon_flip = of.track_icon_flipped;
            st.icon_outline = of.track_icon_outline;
            st.red_swirl = of.track_red_swirl;
            st.gray_ss = of.track_gray_set_speed;
            st.icon_angle = of.track_icon_angle;
            st.sync_floor_depth = of.sync_floor_depth;
        }
        for (size_t si = 0; si < n_deco_total; ++si) {
            const uint32_t orig_di = out.sorted_deco_order[si];
            const Decoration& src = chart.decorations[orig_di];
            VfxState::DecoWork& dst = out.base_work_decos[si];
            dst.floor = src.floor;
            dst.image_id = src.image_id;
            dst.orig_idx = orig_di;
            dst.tag = src.tag;
            dst.rel_to = src.rel_to;
            dst.visible = src.visible;
            dst.blend_mode = src.blend_mode;
            dst.lock_rot = src.lock_rot;
            dst.lock_scale = src.lock_scale;
            dst.stick_to_floor = src.stick_to_floor;
            dst.masking_type = src.masking_type;
            dst.use_mask_depth = src.use_mask_depth;
            dst.mask_front_depth = src.mask_front_depth;
            dst.mask_back_depth = src.mask_back_depth;
            dst.mask_target_tag = src.mask_target_tag;
            dst.scale_mul = src.scale_mul;
            dst.sync_floor_depth = src.sync_floor_depth;
            dst.pos_x = src.pos_x; dst.pos_y = src.pos_y;
            dst.pivot_x = src.pivot_x; dst.pivot_y = src.pivot_y;
            dst.crop_pivot_x = src.crop_pivot_x; dst.crop_pivot_y = src.crop_pivot_y;
            dst.orig_w = src.orig_w; dst.orig_h = src.orig_h;
            dst.rot_deg = src.rot_deg;
            dst.scale_x = src.scale_x; dst.scale_y = src.scale_y;
            dst.tile_x = src.tile_x; dst.tile_y = src.tile_y;
            dst.opacity = src.opacity;
            dst.parallax_x = src.parallax_x; dst.parallax_y = src.parallax_y;
            dst.parallax_ox = src.parallax_ox; dst.parallax_oy = src.parallax_oy;
            dst.color = src.color;
            dst.depth = src.depth;
            dst.kind = src.kind;
            dst.text_align = src.text_align;
            dst.font_id = src.font_id;
            dst.image_smoothing = src.image_smoothing;
            dst.text_ptr = &src.text;
            dst.font_size = src.font_size;
            dst.p_rate = src.p_rate;
            dst.p_life = src.p_life;
            dst.p_size = src.p_size;
            dst.p_size_end = src.p_size_end;
            dst.p_vx = src.p_vx; dst.p_vy = src.p_vy;
            dst.p_vx2 = src.p_vx2; dst.p_vy2 = src.p_vy2;
            dst.p_gravity = src.p_gravity;
            dst.p_spread = src.p_spread;
            dst.p_shape = src.p_shape;
            dst.p_auto = src.p_auto;
            dst.p_arc_mode = src.p_arc_mode;
            dst.p_start = src.p_start;
        }
        out.settled_work_decos = out.base_work_decos;
        out.work_decos = out.settled_work_decos;
        out.dirty_decos.clear();
        out.dirty_deco_mark.assign(out.work_decos.size(), 0);
        out.settled_depth_dirty = false;
        out.settled_move_idx = 0;
        out.settled_obj_states = out.base_obj_states;
        out.settled_obj_idx = 0;
        out.settled_text_idx = 0;
        out.prev_eval_t_ns = INT64_MIN;
    }

    if (t_ns < out.prev_eval_t_ns) {
        out.settled_work_decos = out.base_work_decos;
        out.work_decos = out.settled_work_decos;
        out.dirty_decos.clear();
        out.dirty_deco_mark.assign(out.work_decos.size(), 0);
        out.settled_depth_dirty = false;
        out.settled_move_idx = 0;
        out.settled_obj_states = out.base_obj_states;
        out.settled_obj_idx = 0;
        out.settled_text_idx = 0;
    } else {
        for (uint32_t di : out.dirty_decos) {
            out.work_decos[di] = out.settled_work_decos[di];
            out.dirty_deco_mark[di] = 0;
        }
        out.dirty_decos.clear();
    }
    out.prev_eval_t_ns = t_ns;

    using LastPropMap = std::unordered_map<uint32_t, std::array<size_t, 13>>;
    auto apply_move_deco = [&](size_t mi, float u, std::vector<VfxState::DecoWork>& work_vec, bool track_dirty,
                               const LastPropMap* last_map, size_t order_idx) {
        const auto& md = chart.move_deco_events[mi];
        for (uint32_t di : out.move_targets[mi]) {
            if (track_dirty && !out.dirty_deco_mark[di]) {
                out.dirty_deco_mark[di] = 1;
                out.dirty_decos.push_back(di);
            }
            const std::array<size_t, 13>* last_arr = nullptr;
            if (last_map) {
                auto lit = last_map->find(di);
                if (lit != last_map->end()) last_arr = &lit->second;
            }
            auto prop_u = [&](size_t k) -> float {
                return (last_arr && order_idx < (*last_arr)[k]) ? 1.0f : u;
            };
            VfxState::DecoWork& d = work_vec[di];
            const Decoration& orig = chart.decorations[d.orig_idx];
            if (md.mask & (1u << 0)) d.visible = md.visible;
            const bool rel_used = (md.mask & (1u << 20)) != 0;
            const bool rel_last = rel_used && md.rel_to == 6;
            if (rel_used && md.rel_to != 6) d.rel_to = md.rel_to;
            const float pos_mul = (d.rel_to == 1 || d.rel_to == 5) ? chart.settings.tile_size : 1.0f;
            if (md.mask & (1u << 1)) { const float uk = prop_u(0); const float x0 = d.pos_x; const float bx = rel_last ? x0 : orig.pos_x; d.pos_x = x0 + (bx + md.pos_x * pos_mul - x0) * uk; }
            if (md.mask & (1u << 2)) { const float uk = prop_u(1); const float y0 = d.pos_y; const float by = rel_last ? y0 : orig.pos_y; d.pos_y = y0 + (by + md.pos_y * pos_mul - y0) * uk; }
            if (md.mask & (1u << 3)) { const float uk = prop_u(2); const float r0 = d.rot_deg; d.rot_deg = r0 + (orig.rot_deg + md.rot_deg - r0) * uk; }
            if (md.mask & (1u << 4)) { const float uk = prop_u(3); const float sx0 = d.scale_x; d.scale_x = sx0 + (md.scale_x - sx0) * uk; }
            if (md.mask & (1u << 5)) { const float uk = prop_u(4); const float sy0 = d.scale_y; d.scale_y = sy0 + (md.scale_y - sy0) * uk; }
            if (md.mask & (1u << 6)) {
                const float uk = prop_u(5);
                float c0[4], c1[4];
                unpack_col(d.color, c0);
                unpack_col(md.color, c1);
                d.color = pack_col(
                    c0[0] + (c1[0] - c0[0]) * uk,
                    c0[1] + (c1[1] - c0[1]) * uk,
                    c0[2] + (c1[2] - c0[2]) * uk,
                    c0[3] + (c1[3] - c0[3]) * uk
                );
            }
            if (md.mask & (1u << 7)) { const float uk = prop_u(6); const float o0 = d.opacity; d.opacity = o0 + (md.opacity - o0) * uk; }
            if (md.mask & (1u << 8)) d.depth = md.depth;
            if (md.mask & (1u << 9)) { const float uk = prop_u(7); const double p0 = d.parallax_x; d.parallax_x = static_cast<float>(p0 + (md.parallax_x - p0) * uk); }
            if (md.mask & (1u << 10)) { const float uk = prop_u(8); const double p0 = d.parallax_y; d.parallax_y = static_cast<float>(p0 + (md.parallax_y - p0) * uk); }
            if (md.mask & (1u << 11)) { const float uk = prop_u(9); const double p0 = d.parallax_ox; d.parallax_ox = static_cast<float>(p0 + (md.parallax_ox - p0) * uk); }
            if (md.mask & (1u << 12)) { const float uk = prop_u(10); const double p0 = d.parallax_oy; d.parallax_oy = static_cast<float>(p0 + (md.parallax_oy - p0) * uk); }
            // SRC ffxMoveDecorationsPlus.cs:384-396 —— 空字符串也走 SetSprite(null) 清图。
            // md.image_id = -1 表示清空；渲染/碰撞碰到 image_id < 0 会跳过。
            if (md.mask & (1u << 13)) d.image_id = md.image_id;
            if (md.mask & (1u << 14)) d.masking_type = md.masking_type;
            if (md.mask & (1u << 15)) d.use_mask_depth = md.use_mask_depth;
            if (md.mask & (1u << 16)) d.mask_front_depth = md.mask_front_depth;
            if (md.mask & (1u << 17)) d.mask_back_depth = md.mask_back_depth;
            // SRC ffxMoveDecorationsPlus.cs:458 targetPivot = tileSize * vector3（Camera 也乘）；
            //   本渲染器位置管线和 pos_mul 同口径（非 Camera 已是砖单位=1，Camera 需 ×tile_size）。
            if (md.mask & (1u << 18)) { const float uk = prop_u(11); const float q0 = d.pivot_x; d.pivot_x = q0 + (md.pivot_x * pos_mul - q0) * uk; }
            if (md.mask & (1u << 19)) { const float uk = prop_u(12); const float q0 = d.pivot_y; d.pivot_y = q0 + (md.pivot_y * pos_mul - q0) * uk; }
            if (md.mask & (1u << 21)) {
                d.mask_target_tag = (md.mask_target_tag.empty() || md.mask_target_tag == "null")
                                 ? std::string_view("NO TAG") : md.mask_target_tag;
            }
            if (md.mask & (1u << 22)) d.crop_pivot_x = md.crop_pivot_x;
            if (md.mask & (1u << 23)) d.crop_pivot_y = md.crop_pivot_y;
            if (md.mask & (1u << 24)) { d.orig_w = md.orig_w; d.orig_h = md.orig_h; }
            if (md.mask & (1u << 25)) d.image_smoothing = md.image_smoothing;
        }
    };

    bool frame_depth_dirty = out.settled_depth_dirty;
    if (out.manual_move_decos.empty()) {
        while (out.settled_move_idx < chart.move_deco_events.size()) {
            const auto& md = chart.move_deco_events[out.settled_move_idx];
            if (md.t_ns > t_ns || md.t_ns + std::max<int64_t>(0, md.duration_ns) > t_ns) break;
            if (!md.manual_only) {
                if (md.mask & (1u << 8)) out.settled_depth_dirty = true;
                apply_move_deco(out.settled_move_idx, 1.0f, out.settled_work_decos, false, nullptr, out.settled_move_idx);
                for (uint32_t di : out.move_targets[out.settled_move_idx]) {
                    out.work_decos[di] = out.settled_work_decos[di];
                }
            }
            ++out.settled_move_idx;
        }
        frame_depth_dirty = out.settled_depth_dirty;
        if (out.settled_move_idx < chart.move_deco_events.size() &&
            chart.move_deco_events[out.settled_move_idx].t_ns <= t_ns) {
            static constexpr uint32_t kPropBits[13] = {
                1u << 1, 1u << 2, 1u << 3, 1u << 4, 1u << 5, 1u << 6, 1u << 7,
                1u << 9, 1u << 10, 1u << 11, 1u << 12, 1u << 18, 1u << 19
            };
            LastPropMap last_map;
            for (size_t mi = out.settled_move_idx; mi < chart.move_deco_events.size(); ++mi) {
                const auto& md = chart.move_deco_events[mi];
                if (md.t_ns > t_ns) break;
                if (md.manual_only) continue;
                for (uint32_t di : out.move_targets[mi]) {
                    auto [it, ins] = last_map.try_emplace(di, std::array<size_t, 13>{});
                    if (ins) it->second.fill(0);
                    for (size_t k = 0; k < 13; ++k) {
                        if (md.mask & kPropBits[k]) it->second[k] = mi;
                    }
                }
            }
            for (size_t mi = out.settled_move_idx; mi < chart.move_deco_events.size(); ++mi) {
                const auto& md = chart.move_deco_events[mi];
                if (md.t_ns > t_ns) break;
                if (md.manual_only) continue;
                if (md.mask & (1u << 8)) frame_depth_dirty = true;
                float u = eval_progress(t_ns, md.t_ns, md.duration_ns, md.ease);
                apply_move_deco(mi, u, out.work_decos, true, &last_map, mi);
            }
        }
    } else {
        out.settled_work_decos = out.base_work_decos;
        out.work_decos = out.base_work_decos;
        out.dirty_decos.clear();
        out.dirty_deco_mark.assign(out.work_decos.size(), 0);
        out.settled_depth_dirty = false;
        out.settled_move_idx = 0;
        out.settled_text_idx = 0;
        frame_depth_dirty = false;
        struct MergedMD {
            int64_t t0_ns = 0;
            size_t mi = 0;
        };
        std::vector<MergedMD> merged;
        for (size_t mi = 0; mi < chart.move_deco_events.size(); ++mi) {
            const auto& md = chart.move_deco_events[mi];
            if (md.t_ns > t_ns) break;
            if (md.manual_only) continue;
            merged.push_back({md.t_ns, mi});
        }
        for (const auto& mm : out.manual_move_decos) {
            if (mm.src < 0 || static_cast<size_t>(mm.src) >= chart.move_deco_events.size() || mm.t0_ns > t_ns) continue;
            merged.push_back({mm.t0_ns, static_cast<size_t>(mm.src)});
        }
        std::stable_sort(merged.begin(), merged.end(),
                         [](const MergedMD& a, const MergedMD& b) { return a.t0_ns < b.t0_ns; });
        static constexpr uint32_t kPropBits[13] = {
            1u << 1, 1u << 2, 1u << 3, 1u << 4, 1u << 5, 1u << 6, 1u << 7,
            1u << 9, 1u << 10, 1u << 11, 1u << 12, 1u << 18, 1u << 19
        };
        LastPropMap last_map;
        for (size_t ord = 0; ord < merged.size(); ++ord) {
            const auto& md = chart.move_deco_events[merged[ord].mi];
            for (uint32_t di : out.move_targets[merged[ord].mi]) {
                auto [it, ins] = last_map.try_emplace(di, std::array<size_t, 13>{});
                if (ins) it->second.fill(0);
                for (size_t k = 0; k < 13; ++k) {
                    if (md.mask & kPropBits[k]) it->second[k] = ord;
                }
            }
        }
        for (size_t ord = 0; ord < merged.size(); ++ord) {
            const size_t mi = merged[ord].mi;
            const auto& md = chart.move_deco_events[mi];
            if (md.mask & (1u << 8)) frame_depth_dirty = true;
            float u = eval_progress(t_ns, merged[ord].t0_ns, md.duration_ns, md.ease);
            apply_move_deco(mi, u, out.work_decos, true, &last_map, ord);
        }
    }
    if (out.manual_text.empty()) {
        while (out.settled_text_idx < chart.set_text_events.size()) {
            const auto& st = chart.set_text_events[out.settled_text_idx];
            if (st.t_ns > t_ns) break;
            if (!st.manual_only) {
                for (uint32_t di : out.set_text_targets[out.settled_text_idx]) {
                    if (di < out.settled_work_decos.size() && out.settled_work_decos[di].kind == 1) {
                        out.settled_work_decos[di].text_ptr = &st.text;
                        out.work_decos[di].text_ptr = &st.text;
                    }
                }
            }
            ++out.settled_text_idx;
        }
    } else {
        struct MergedText {
            int64_t t0_ns = 0;
            uint32_t di = 0;
            const std::string* text = nullptr;
        };
        std::vector<MergedText> merged_t;
        for (size_t si = 0; si < chart.set_text_events.size(); ++si) {
            const auto& st = chart.set_text_events[si];
            if (st.t_ns > t_ns) break;
            if (st.manual_only) continue;
            for (uint32_t di : out.set_text_targets[si]) {
                merged_t.push_back({st.t_ns, di, &st.text});
            }
        }
        for (const auto& mt : out.manual_text) {
            if (mt.t0_ns <= t_ns && mt.text) merged_t.push_back({mt.t0_ns, mt.di, mt.text});
        }
        std::stable_sort(merged_t.begin(), merged_t.end(),
                         [](const MergedText& a, const MergedText& b) { return a.t0_ns < b.t0_ns; });
        for (const auto& mt : merged_t) {
            if (mt.di < out.work_decos.size() && out.work_decos[mt.di].kind == 1) {
                if (!out.dirty_deco_mark[mt.di]) {
                    out.dirty_deco_mark[mt.di] = 1;
                    out.dirty_decos.push_back(mt.di);
                }
                out.work_decos[mt.di].text_ptr = mt.text;
            }
        }
    }

    // ---- SetObject：对象装饰运行态（SRC: ffxSetObjectPlus.cs:104-236）----
    if (!chart.set_object_events.empty()) {
        auto lp_col = [](uint32_t a, uint32_t b, float u) -> uint32_t {
            uint32_t o = 0;
            for (int s = 0; s < 4; ++s) {
                const int sh = s * 8;
                const float ca = static_cast<float>((a >> sh) & 0xFFu);
                const float cb2 = static_cast<float>((b >> sh) & 0xFFu);
                const float v = ca + (cb2 - ca) * u;
                o |= static_cast<uint32_t>(std::lround(std::clamp(v, 0.0f, 255.0f))) << sh;
            }
            return o;
        };
        auto apply_set_obj = [&](size_t oi, float u, std::vector<VfxState::ObjState>& states) {
            const SetObjectEv& e = chart.set_object_events[oi];
            for (uint32_t di : out.set_obj_targets[oi]) {
                const Decoration& dc = chart.decorations[di];
                if (dc.kind != 3) continue;
                VfxState::ObjState& st = states[di];
                if (e.has_sync_floor_depth) st.sync_floor_depth = e.sync_floor_depth;
                if (dc.obj.type == 1) {
                    if (dc.obj.planet_color_type == 4) {
                        if (e.has_planet_color)      st.color = lp_col(st.color, e.planet_color, u);
                        if (e.has_planet_tail_color) st.tail = lp_col(st.tail, e.planet_tail_color, u);
                    }
                } else if (dc.obj.type == 0) {
                    if (e.has_track_angle) st.angle = st.angle + (e.track_angle - st.angle) * u;
                    if (e.has_track_color_type) st.color_type = e.track_color_type;
                    if (e.has_track_color_anim) st.anim = e.track_color_anim;
                    if (e.has_sec_track_color) st.color2 = e.sec_track_color;
                    if (e.has_track_color) {
                        if (st.color_type == 0)   // Single 走补间
                            st.color = lp_col(st.color, e.track_color, u);
                        else
                            st.color = e.track_color;
                    }
                    if (e.has_track_opacity) st.opacity = st.opacity + (e.track_opacity * 100.0f - st.opacity) * u;
                    if (e.has_track_style) st.style = e.track_style;
                    if (e.has_track_glow_enabled) st.glow_on = e.track_glow_enabled;
                    if (e.has_track_glow_color) st.glow = lp_col(st.glow, e.track_glow_color, u);
                    if (e.has_track_icon) st.icon = e.track_icon;
                    if (e.has_track_icon_angle) st.icon_angle = st.icon_angle + (e.track_icon_angle - st.icon_angle) * u;
                    if (e.has_track_icon_flipped) st.icon_flip = e.track_icon_flipped;
                    if (e.has_track_icon_outlines) st.icon_outline = e.track_icon_outlines;
                    if (e.has_track_red_swirl) st.red_swirl = e.track_red_swirl;
                    if (e.has_track_gray_ss) st.gray_ss = e.track_gray_ss;
                }
            }
        };
        if (out.manual_objs.empty()) {
            while (out.settled_obj_idx < chart.set_object_events.size()) {
                const SetObjectEv& e = chart.set_object_events[out.settled_obj_idx];
                if (e.t_ns > t_ns || e.t_ns + std::max<int64_t>(0, e.dur_ns) > t_ns) break;
                if (!e.manual_only) apply_set_obj(out.settled_obj_idx, 1.0f, out.settled_obj_states);   // 6.742
                ++out.settled_obj_idx;
            }
            out.obj_states = out.settled_obj_states;
            for (size_t oi = out.settled_obj_idx; oi < chart.set_object_events.size(); ++oi) {
                const SetObjectEv& e = chart.set_object_events[oi];
                if (e.t_ns > t_ns) break;
                if (e.manual_only) continue;   // 6.742：被条件槽收编，只由判定槽播
                const float u = eval_progress(t_ns, e.t_ns, e.dur_ns, e.ease);
                apply_set_obj(oi, u, out.obj_states);
            }
        } else {
            out.settled_obj_states = out.base_obj_states;
            out.settled_obj_idx = 0;
            out.obj_states = out.base_obj_states;
            struct MergedObj {
                int64_t t0_ns = 0;
                size_t oi = 0;
            };
            std::vector<MergedObj> merged;
            for (size_t oi = 0; oi < chart.set_object_events.size(); ++oi) {
                const SetObjectEv& e = chart.set_object_events[oi];
                if (e.t_ns > t_ns) break;
                if (e.manual_only) continue;
                merged.push_back({e.t_ns, oi});
            }
            for (const auto& mo : out.manual_objs) {
                if (mo.src < 0 || static_cast<size_t>(mo.src) >= chart.set_object_events.size() || mo.t0_ns > t_ns) continue;
                merged.push_back({mo.t0_ns, static_cast<size_t>(mo.src)});
            }
            std::stable_sort(merged.begin(), merged.end(),
                             [](const MergedObj& a, const MergedObj& b) { return a.t0_ns < b.t0_ns; });
            for (const auto& m : merged) {
                const SetObjectEv& e = chart.set_object_events[m.oi];
                apply_set_obj(m.oi, eval_progress(t_ns, m.t0_ns, e.dur_ns, e.ease), out.obj_states);
            }
        }
    }

    // SetDefaultText（SRC: ffxSetDefaultText.cs:105-154）：改的是常驻关卡名。
    //   duration == 0 → 瞬设；否则 DOTween 从"当前值"补到目标（各字段独立，后到者覆盖前一条）。
    //   文本 levelTitleText 永远是瞬设（:137 直接赋值，没有补间）。
    auto apply_hud_text = [&](const HudTextEv& e, float u) {
        auto lp = [u](float a, float b) { return a + (b - a) * u; };
        auto lp_col = [u](uint32_t a, uint32_t b) {
            uint32_t o = 0;
            for (int s = 0; s < 4; ++s) {
                const int sh = s * 8;
                const float ca = static_cast<float>((a >> sh) & 0xFFu);
                const float cb2 = static_cast<float>((b >> sh) & 0xFFu);
                o |= static_cast<uint32_t>(std::lround(std::clamp(ca + (cb2 - ca) * u, 0.0f, 255.0f))) << sh;
            }
            return o;
        };
        if (e.has_title) out.hud_title.text = e.title;
        if (e.has_color) out.hud_title.color = lp_col(out.hud_title.color, e.title_color);
        if (e.has_shadow) out.hud_title.shadow = lp_col(out.hud_title.shadow, e.shadow_color);
        if (e.has_pos) {
            out.hud_title.off_x = lp(out.hud_title.off_x, e.pos_x);
            out.hud_title.off_y = lp(out.hud_title.off_y, e.pos_y);
        }
        // S4-8：ffxSetDefaultText.cs:139-148 —— 原版 if/else 连写：congratsTextUsed 时改 customTxtCongrats；
        //   否则（仅 perfectTextUsed）改 customTxtPurePerfect；两键同时存在时只改 congrats（照抄原版 else 分支）。
        if (e.has_congrats) out.custom_congrats_text = e.congrats_text;
        else if (e.has_perfect) out.custom_perfect_text = e.perfect_text;
    };
    if (out.manual_hud.empty()) {
        for (size_t hi = 0; hi < chart.hud_text_events.size(); ++hi) {
            const HudTextEv& e = chart.hud_text_events[hi];
            if (e.t_ns > t_ns) break;
            if (e.manual_only) continue;   // 6.742：被条件槽收编，只由判定槽播
            apply_hud_text(e, eval_progress(t_ns, e.t_ns, e.dur_ns, e.ease));
        }
    } else {
        struct MergedHud {
            int64_t t0_ns = 0;
            size_t hi = 0;
        };
        std::vector<MergedHud> merged;
        for (size_t hi = 0; hi < chart.hud_text_events.size(); ++hi) {
            const HudTextEv& e = chart.hud_text_events[hi];
            if (e.t_ns > t_ns) break;
            if (e.manual_only) continue;
            merged.push_back({e.t_ns, hi});
        }
        for (const auto& mh : out.manual_hud) {
            if (mh.src < 0 || static_cast<size_t>(mh.src) >= chart.hud_text_events.size() || mh.t0_ns > t_ns) continue;
            merged.push_back({mh.t0_ns, static_cast<size_t>(mh.src)});
        }
        std::stable_sort(merged.begin(), merged.end(),
                         [](const MergedHud& a, const MergedHud& b) { return a.t0_ns < b.t0_ns; });
        for (const auto& m : merged) {
            const HudTextEv& e = chart.hud_text_events[m.hi];
            apply_hud_text(e, eval_progress(t_ns, m.t0_ns, e.dur_ns, e.ease));
        }
    }
    static const char* kHudDbg = EngineConfig::get().raw("HYPERORBIT_HUDDBG");
    if (kHudDbg) {
        if (*kHudDbg) {
            std::fprintf(stderr, "[HudTitle] now=%.3f ev=%zu text='%s' color=%08x shadow=%08x off=%.1f/%.1f\n",
                         static_cast<double>(t_ns) / 1e9, chart.hud_text_events.size(),
                         out.hud_title.text.c_str(), out.hud_title.color, out.hud_title.shadow,
                         static_cast<double>(out.hud_title.off_x), static_cast<double>(out.hud_title.off_y));
        }
    }

    const size_t n_tiles = chart.tiles.size();
    const double now_sec = static_cast<double>(t_ns) / 1e9;
    int stat_total = 0, stat_vis = 0, stat_op = 0, stat_scale = 0;
    double kbg_dbg = 1.0;
    // 2026-12-12（6.164）：HYPERORBIT_NODECO=1 整层关闭装饰，用来把「整屏过曝」拆成
    //   「装饰贡献 vs 砖/背景/后处理贡献」两半。90.0 s 我方 191 vs 原版 82，需要先定位这一刀。
    static const bool kNoDeco = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_NODECO");
        return s && s[0] == '1';
    }();
    static const char* kSkipImgDeco = EngineConfig::get().raw("HYPERORBIT_SKIPIMG");
    static const char* kSetObjDbg = EngineConfig::get().raw("HYPERORBIT_SETOBJDBG");
    const bool kDecoDrop = EngineConfig::get().decdrop;
    static const bool kTiledKeep = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_TILEDKEEP");
        return s && *s && s[0] != '0';
    }();
    static const double kTiledBig = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_TILEDBIG");
        return (s && *s) ? std::atof(s) : 0.0;
    }();
    static const std::string kZeroNameA = [] {
        const char* s2 = EngineConfig::get().raw("HYPERORBIT_DECOZERO_NAME");
        return std::string(s2 ? s2 : "");
    }();
    static const bool kDecoZ1 = [] {
        const char* s3 = EngineConfig::get().raw("HYPERORBIT_DECOZ1");
        return !(s3 && *s3 == '0');
    }();
    static const bool kHasDecoZ1 = EngineConfig::get().has("HYPERORBIT_DECOZ1");
    static const double kCloudPar = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_CLOUDPAR");
        return (s && *s) ? std::atof(s) : -1.0;
    }();
    static const bool kCloudAbs = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_CLOUDANCHOR");
        return s && std::string(s) == "abs";
    }();
    static const char* kDecoTag = EngineConfig::get().raw("HYPERORBIT_DECOTAG");
    static const char* kBMZero = EngineConfig::get().raw("HYPERORBIT_BMZERO");
    static const double kPivotMode = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_PIVOT");
        return (s && *s) ? std::atof(s) : 2.0;
    }();
    static const bool kZeroAsOne = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_DECOZERO");
        return (s && s[0] == '1');
    }();
    static const bool kScaleYSX = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_SCALEYSX");
        return (s && s[0] == '1');
    }();
    static const float kCloudScale = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_CLOUDSCALE");
        return (s && *s) ? static_cast<float>(std::atof(s)) : 1.0f;
    }();
    static const float kCloudAlpha = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_CLOUDALPHA");
        return (s && *s) ? static_cast<float>(std::atof(s)) : 1.0f;
    }();
    static const bool kLayerFlip = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_LAYERFLIP");
        return s && *s && s[0] == '1';
    }();
    static const double kBgEnv = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_BGSCALE");
        return (s && *s) ? std::atof(s) : -1.0;
    }();
    static const double kDepthFg = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_DEPTHFG");
        return (s && *s) ? std::atof(s) : 1.0e9;
    }();
    const float kDecoPpu = [&] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_DECO_PPU");
        if (s && *s) return static_cast<float>(std::atof(s));
        float ts = chart.settings.tile_size;
        if (!(ts > 1e-4f)) ts = 1.5f;
        return 100.0f * ts;   // 原版 pixelsPerUnit=100，1 世界单位=1 像素/100；本引擎再除以 tile_size
    }();
    static const bool kDecoList = EngineConfig::get().raw("HYPERORBIT_DECOLIST") != nullptr;
    static const bool kDecoDbg = EngineConfig::get().raw("HYPERORBIT_DECODBG") != nullptr;
    static const bool kDecoStat = EngineConfig::get().raw("HYPERORBIT_DECOSTAT") != nullptr;
    static const bool kDecoScreen = EngineConfig::get().raw("HYPERORBIT_DECOSCREEN") != nullptr;
    static const bool kZEq = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_DECOZ_EQ");
        return s && *s == '1';
    }();
    const bool can_early_cull = (img_dims != nullptr && !kDecoList && !kDecoDbg && !kDecoStat && !kDecoScreen &&
                                 !kZEq && !kZeroAsOne && !kScaleYSX && !kDecoDrop && kDecoTag == nullptr &&
                                 kCloudScale == 1.0f);
    const double cam_bound = half_w + half_h;
    const size_t n_decos = out.work_decos.size();
    // tag 可见性粗筛。谱面把装饰按 part 分组、用 MoveDecorations 开关可见性；未被任何
    //   可见性事件命中的装饰，其 visible 就是谱面初值（常为 false），直接跳过整段求值。
    //   只对"被可见性事件管理"的 tag 组做 fast-path；带调试 flag / 依赖可见性统计的路径保持全量。
    const bool vis_fast_path = (img_dims != nullptr && !kDecoList && !kDecoDbg && !kDecoStat &&
                                !kDecoScreen && !kDecoDrop && kDecoTag == nullptr);
    std::vector<uint8_t> init_hidden;
    if (vis_fast_path) {
        init_hidden.assign(n_decos, 0);
        for (uint32_t di : out.deco_init_hidden) init_hidden[di] = 1;
    }
    for (size_t si = 0; si < n_decos; ++si) {
        if (kNoDeco) break;
        if (vis_fast_path && init_hidden[si]) continue;
        const auto& d = out.work_decos[si];
        const size_t orig_di = static_cast<size_t>(d.orig_idx);
        const int32_t cur_seq = static_cast<int32_t>(orig_di);
        ++stat_total;
        if (d.visible) ++stat_vis;
        if (d.visible && d.opacity > 0.1f) ++stat_op;
        if (d.visible && d.opacity > 0.1f && std::abs(d.scale_x) > 0.05f && std::abs(d.scale_y) > 0.05f) ++stat_scale;
        // ---- 文字装饰（AddText / SetText）----
        if (d.kind == 1) {
            if (!d.visible || !d.text_ptr || d.text_ptr->empty() || d.opacity <= 0.1f) continue;
            if (std::fabs(d.scale_x) < 1e-3f || std::fabs(d.scale_y) < 1e-3f) continue;
            double ax = 0.0, ay = 0.0;
            TileMoveEval fm{};
            if (d.rel_to == 0 && n_tiles > 0) {
                size_t fl = static_cast<size_t>(std::clamp<int32_t>(d.floor, 0, static_cast<int32_t>(n_tiles - 1)));
                ax = chart.tiles[fl].x;
                ay = chart.tiles[fl].y;
                if (d.stick_to_floor) {
                    fm = eval_tile_move_vfx(out, static_cast<int32_t>(fl), chart.tiles[fl].scale, chart.tiles[fl].opacity);
                    ax += fm.dx;
                    ay += fm.dy;
                }
            } else if (d.rel_to == 3) {
                ax = red_x;
                ay = red_y;
            } else if (d.rel_to == 4) {
                ax = blue_x;
                ay = blue_y;
            } else if (d.rel_to == 7) {
                ax = green_x;
                ay = green_y;
            }
            double rx = 0.0, ry = 0.0;
            if (d.rel_to == 1 || d.rel_to == 5) {
                // relativeTo: Camera / CameraAspect（scrDecoration.cs:392-400、scrParallax.cs:84-89）
                const double aspect_inv = (d.rel_to == 5 && half_w > 1e-9) ? (half_h / half_w) : 1.0;
                const double sx = (d.pos_x + d.pivot_x + d.crop_pivot_x) * aspect_inv / 20.0 + 0.5;
                const double sy = (d.pos_y + d.pivot_y + d.crop_pivot_y) / 20.0 + 0.5;
                rx = cam_x + (sx - 0.5) * 2.0 * half_w + d.parallax_ox;
                ry = cam_y + (sy - 0.5) * 2.0 * half_h + d.parallax_oy;
            } else {
                const double pxf = d.parallax_x / 100.0;
                const double pyf = d.parallax_y / 100.0;
                rx = cam_x * pxf + (ax + d.pos_x) * (1.0 - pxf) + d.parallax_ox;
                ry = cam_y * pyf + (ay + d.pos_y) * (1.0 - pyf) + d.parallax_oy;
            }
            float col[4];
            unpack_col(d.color, col);
            TextItem ti{};
            ti.x = static_cast<float>(rx);
            ti.y = static_cast<float>(ry);
            ti.size_px = d.font_size;
            ti.rot_deg = d.rot_deg + static_cast<float>(fm.drot_deg);
            ti.scale_x = (d.scale_x / 100.0f) * fm.scale;
            ti.scale_y = (d.scale_y / 100.0f) * fm.scale;
            ti.r = col[0]; ti.g = col[1]; ti.b = col[2];
            ti.a = col[3] * std::clamp(d.opacity / 100.0f, 0.0f, 1.0f) * fm.opacity;
            ti.align = d.text_align;
            ti.font_id = d.font_id;
            ti.rel_to = d.rel_to;
            ti.lock_rot = d.lock_rot;
            ti.lock_scale = d.lock_scale;
            ti.depth = d.depth;
            ti.seq = cur_seq;
            ti.text = *d.text_ptr;
            out.text_items.push_back(std::move(ti));
            continue;
        }
        // ---- 粒子装饰（AddParticle）：按时间确定性地撒点，无状态 ----
        if (d.kind == 2) {
            if (!d.visible) continue;
            const Decoration& dc = chart.decorations[orig_di];
            double ax = 0.0, ay = 0.0;
            TileMoveEval fm{};
            if (d.rel_to == 0 && n_tiles > 0) {
                size_t fl = static_cast<size_t>(std::clamp<int32_t>(d.floor, 0, static_cast<int32_t>(n_tiles - 1)));
                ax = chart.tiles[fl].x;
                ay = chart.tiles[fl].y;
                if (d.stick_to_floor) {
                    fm = eval_tile_move_vfx(out, static_cast<int32_t>(fl), chart.tiles[fl].scale, chart.tiles[fl].opacity);
                    ax += fm.dx;
                    ay += fm.dy;
                }
            } else if (d.rel_to == 3) {
                ax = red_x;
                ay = red_y;
            } else if (d.rel_to == 4) {
                ax = blue_x;
                ay = blue_y;
            } else if (d.rel_to == 7) {
                ax = green_x;
                ay = green_y;
            }
            const double cam_rad = cam_rot_deg * 0.017453292519943295;
            const double cam_cs = std::cos(cam_rad), cam_sn = std::sin(cam_rad);
            double rx = 0.0, ry = 0.0;
            if (d.rel_to == 1 || d.rel_to == 5) {
                // relativeTo: Camera / CameraAspect（scrDecoration.cs:392-400、scrParallax.cs:84-89）
                const double aspect_inv = (d.rel_to == 5 && half_w > 1e-9) ? (half_h / half_w) : 1.0;
                const double sx = (d.pos_x + d.pivot_x + d.crop_pivot_x) * aspect_inv / 20.0 + 0.5;
                const double sy = (d.pos_y + d.pivot_y + d.crop_pivot_y) / 20.0 + 0.5;
                const double lx_c = (sx - 0.5) * 2.0 * half_w;
                const double ly_c = (sy - 0.5) * 2.0 * half_h;
                rx = cam_x + (cam_cs * lx_c - cam_sn * ly_c) + d.parallax_ox;
                ry = cam_y + (cam_sn * lx_c + cam_cs * ly_c) + d.parallax_oy;
            } else {
                const double pxf = d.parallax_x / 100.0;
                const double pyf = d.parallax_y / 100.0;
                rx = cam_x * pxf + (ax + d.pos_x) * (1.0 - pxf) + d.parallax_ox;
                ry = cam_y * pyf + (ay + d.pos_y) * (1.0 - pyf) + d.parallax_oy;
            }
            float col[4];
            unpack_col(d.color, col);
            // 6.739：tag 手动重放的补间 / 模式与本装饰的烘焙表合并成一份视图（烘焙数据不动）。
            const std::vector<ParticleTween>* tws = &dc.p_twens;
            const std::vector<ParticleMode>* pms = &dc.p_modes;
            const std::vector<Decoration::ParticleShapeEv>* sh_evs = &dc.p_shape_evs;
            const std::vector<Decoration::ParticleShapeEv>* am_evs = &dc.p_arcmode_evs;
            const std::vector<Decoration::ParticleShapeEv>* lr_evs = &dc.p_lockrot_evs;
            const std::vector<Decoration::ParticleShapeEv>* ls_evs = &dc.p_lockscale_evs;
            const std::vector<Decoration::ParticleColEv>* col_evs = &dc.p_col_evs;
            const std::vector<Decoration::ParticleColOverEv>* co_evs = &dc.p_colover_evs;
            std::vector<ParticleTween> tws_merge;
            std::vector<ParticleMode> pms_merge;
            std::vector<Decoration::ParticleShapeEv> sh_merge;
            std::vector<Decoration::ParticleShapeEv> am_merge;
            std::vector<Decoration::ParticleShapeEv> lr_merge;
            std::vector<Decoration::ParticleShapeEv> ls_merge;
            std::vector<Decoration::ParticleColEv> col_merge;
            std::vector<Decoration::ParticleColOverEv> co_merge;
            for (const auto& mr : out.manual_ptwens) {
                if (mr.di != orig_di) continue;
                tws_merge = dc.p_twens;
                tws_merge.insert(tws_merge.end(), mr.twens.begin(), mr.twens.end());
                std::stable_sort(tws_merge.begin(), tws_merge.end(),
                                 [](const ParticleTween& x, const ParticleTween& y) { return x.t0 < y.t0; });
                tws = &tws_merge;
                if (!mr.modes.empty()) {
                    pms_merge = dc.p_modes;
                    pms_merge.insert(pms_merge.end(), mr.modes.begin(), mr.modes.end());
                    std::stable_sort(pms_merge.begin(), pms_merge.end(),
                                     [](const ParticleMode& x, const ParticleMode& y) { return x.t < y.t; });
                    pms = &pms_merge;
                }
                if (!mr.shapes.empty()) {
                    sh_merge = dc.p_shape_evs;
                    sh_merge.insert(sh_merge.end(), mr.shapes.begin(), mr.shapes.end());
                    std::stable_sort(sh_merge.begin(), sh_merge.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
                    sh_evs = &sh_merge;
                }
                if (!mr.arcmodes.empty()) {
                    am_merge = dc.p_arcmode_evs;
                    am_merge.insert(am_merge.end(), mr.arcmodes.begin(), mr.arcmodes.end());
                    std::stable_sort(am_merge.begin(), am_merge.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
                    am_evs = &am_merge;
                }
                if (!mr.lockrots.empty()) {
                    lr_merge = dc.p_lockrot_evs;
                    lr_merge.insert(lr_merge.end(), mr.lockrots.begin(), mr.lockrots.end());
                    std::stable_sort(lr_merge.begin(), lr_merge.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
                    lr_evs = &lr_merge;
                }
                if (!mr.lockscales.empty()) {
                    ls_merge = dc.p_lockscale_evs;
                    ls_merge.insert(ls_merge.end(), mr.lockscales.begin(), mr.lockscales.end());
                    std::stable_sort(ls_merge.begin(), ls_merge.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
                    ls_evs = &ls_merge;
                }
                if (!mr.cols.empty()) {
                    col_merge = dc.p_col_evs;
                    col_merge.insert(col_merge.end(), mr.cols.begin(), mr.cols.end());
                    std::stable_sort(col_merge.begin(), col_merge.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
                    col_evs = &col_merge;
                }
                if (!mr.colovers.empty()) {
                    co_merge = dc.p_colover_evs;
                    co_merge.insert(co_merge.end(), mr.colovers.begin(), mr.colovers.end());
                    std::stable_sort(co_merge.begin(), co_merge.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
                    co_evs = &co_merge;
                }
                break;
            }
            auto tw_at = [&](uint8_t field, double base, double t) -> double {
                double v = base;
                for (const auto& tw : *tws) {
                    if (tw.field != field) continue;
                    if (t <= tw.t0) break;
                    const double dur = (tw.dur > 1e-6) ? tw.dur : 1e-6;
                    if (t >= tw.t0 + dur) v = tw.to;
                    else v = v + (tw.to - v) * static_cast<double>(eval_ease(tw.ease, std::clamp((t - tw.t0) / dur, 0.0, 1.0)));
                }
                return v;
            };
            // targetMode 三态多段区间（Start 播放 / Stop 停发 / Clear 停发并清屏）
            std::vector<std::pair<double, double>> emit_segs;
            bool on = (d.p_auto != 0);
            double seg_start = on ? 0.0 : 1.0e18;
            double clear_at = -1.0e18;
            for (const auto& m : *pms) {
                if (m.t > now_sec) break;
                if (m.mode == 0) {
                    if (!on) { on = true; seg_start = m.t; }
                } else if (m.mode == 1) {
                    if (on) { on = false; if (m.t >= seg_start) emit_segs.emplace_back(seg_start, m.t); }
                } else {
                    on = false;
                    clear_at = m.t;
                    emit_segs.clear();
                }
            }
            if (on && now_sec >= seg_start) emit_segs.emplace_back(seg_start, now_sec);
            for (auto& sg : emit_segs) sg.first = std::max(sg.first, clear_at);
            emit_segs.erase(std::remove_if(emit_segs.begin(), emit_segs.end(),
                                           [](const auto& sg) { return sg.second < sg.first; }),
                            emit_segs.end());

            bool has_size_tw = false;
            bool has_rate_or_sim_tw = false;
            for (const auto& tw : *tws) {
                if (tw.field == PF_SIZE_LO || tw.field == PF_SIZE_HI) has_size_tw = true;
                if (tw.field == PF_RATE || tw.field == PF_SIM) has_rate_or_sim_tw = true;
            }
            const float sz_big = std::max(d.p_size, d.p_size_end);
            if (sz_big <= 0.002f && !has_size_tw) continue;
            const int max_p = std::max(1, static_cast<int>(tw_at(PF_MAX, dc.p_max, now_sec)));
            const double ts = std::max(0.1, static_cast<double>(chart.settings.tile_size));
            const double r_spd = 5.0 / ts;
            const double cz = (chart.settings.cam_zoom > 1.0) ? (chart.settings.cam_zoom / 100.0) : 1.0;
            const double ortho_orig = half_h * ts;
            const double lock_scale_base = ortho_orig * 0.2 / cz;
            static const char* kSkipImg = EngineConfig::get().raw("HYPERORBIT_SKIPIMG");
            const bool has_skip_img = (kSkipImg && *kSkipImg && static_cast<size_t>(d.image_id) < chart.image_names.size() &&
                                       chart.image_names[static_cast<size_t>(d.image_id)].find(kSkipImg) != std::string::npos);
            if (has_skip_img) continue;

            auto sample_alpha_keys = [](const std::vector<ParticleAlphaKey>& keys, float u) -> float {
                if (keys.empty()) return 1.0f;
                if (u <= keys.front().t) return keys.front().a;
                for (size_t i = 1; i < keys.size(); ++i) {
                    if (u <= keys[i].t) {
                        const float span = std::max(1e-6f, keys[i].t - keys[i - 1].t);
                        return keys[i - 1].a + (keys[i].a - keys[i - 1].a) * ((u - keys[i - 1].t) / span);
                    }
                }
                return keys.back().a;
            };
            auto sample_color_keys = [](const std::vector<ParticleColorKey>& keys, float u, float& r, float& g, float& b) {
                if (keys.empty()) { r = g = b = 1.0f; return; }
                if (u <= keys.front().t) { r = keys.front().r; g = keys.front().g; b = keys.front().b; return; }
                for (size_t i = 1; i < keys.size(); ++i) {
                    if (u <= keys[i].t) {
                        const float span = std::max(1e-6f, keys[i].t - keys[i - 1].t);
                        const float f = (u - keys[i - 1].t) / span;
                        r = keys[i - 1].r + (keys[i].r - keys[i - 1].r) * f;
                        g = keys[i - 1].g + (keys[i].g - keys[i - 1].g) * f;
                        b = keys[i - 1].b + (keys[i].b - keys[i - 1].b) * f;
                        return;
                    }
                }
                r = keys.back().r; g = keys.back().g; b = keys.back().b;
            };
            auto eval_grad = [&](const ParticleGradient& grad, float u, float rnd_pick, float& r, float& g, float& b, float& a) {
                float c1[4], c2[4];
                unpack_col(grad.color1, c1);
                unpack_col(grad.color2, c2);
                if (grad.mode == 0) {
                    r = c1[0]; g = c1[1]; b = c1[2]; a = c1[3];
                } else if (grad.mode == 2) {
                    r = c1[0] + (c2[0] - c1[0]) * rnd_pick;
                    g = c1[1] + (c2[1] - c1[1]) * rnd_pick;
                    b = c1[2] + (c2[2] - c1[2]) * rnd_pick;
                    a = c1[3] + (c2[3] - c1[3]) * rnd_pick;
                } else if (grad.mode == 1 || grad.mode == 4) {
                    const float t_s = (grad.mode == 4) ? rnd_pick : u;
                    sample_color_keys(grad.c1, t_s, r, g, b);
                    a = sample_alpha_keys(grad.a1, t_s);
                } else {
                    float r1 = 1.0f, g1 = 1.0f, b1 = 1.0f, a1 = 1.0f;
                    float r2 = 1.0f, g2 = 1.0f, b2 = 1.0f, a2 = 1.0f;
                    sample_color_keys(grad.c1, u, r1, g1, b1); a1 = sample_alpha_keys(grad.a1, u);
                    sample_color_keys(grad.c2, u, r2, g2, b2); a2 = sample_alpha_keys(grad.a2, u);
                    r = r1 + (r2 - r1) * rnd_pick;
                    g = g1 + (g2 - g1) * rnd_pick;
                    b = b1 + (b2 - b1) * rnd_pick;
                    a = a1 + (a2 - a1) * rnd_pick;
                }
            };

            struct BirthEval {
                bool valid = false;
                uint8_t shape = 0;
                uint8_t arc_mode = 0;
                double age = 0.0;
                double life = 0.0;
                float u = 0.0f;
                double spread = 0.0;
                double arc_rad = 0.0;
                double d0_cur = 0.0, d1_cur = 0.0;
                double vxm = 0.0, vxh = 0.0, vym = 0.0, vyh = 0.0;
                double emit_rx = 0.0, emit_ry = 0.0;
                double emit_sx = 100.0, emit_sy = 100.0;
                double cam_scale_mul = 1.0;
                double cs = 1.0, sn = 0.0;
                double rlo = 0.0, rhi = 0.0;
                double size_lo = 0.0, size_hi = 0.0;
                double curve = 1.0;
                const ParticleGradient* start_grad = nullptr;
                const ParticleGradient* over_grad = nullptr;
                float emitter_u = 0.0f;
                double grav_dy = 0.0;
            };

            auto eval_birth = [&](double birth, double seg_a, double life_rnd) -> BirthEval {
                BirthEval be{};
                const double sim = std::max(0.0, tw_at(PF_SIM, dc.p_sim, birth)) * static_cast<double>(chart.settings.song_pitch);
                const double life_lo = tw_at(PF_LIFE_LO, dc.p_life_lo, birth);
                const double life_hi = tw_at(PF_LIFE_HI, dc.p_life_hi, birth);
                const double life = (life_hi > life_lo + 1e-6) ? (life_lo + (life_hi - life_lo) * life_rnd) : life_lo;
                if (life <= 1e-6) return be;
                const double age_real = now_sec - birth;
                if (age_real < 0.0) return be;
                const double age = age_real * sim;
                if (age > life) return be;
                be.valid = true;
                be.age = age;
                be.life = life;
                be.shape = d.p_shape;
                for (const auto& se : *sh_evs) { if (se.t > birth) break; be.shape = se.val; }
                be.arc_mode = d.p_arc_mode;
                for (const auto& ae : *am_evs) { if (ae.t > birth) break; be.arc_mode = ae.val; }
                const float u = static_cast<float>(age / life);
                be.u = u;
                be.spread = tw_at(PF_SPREAD, d.p_spread, birth);
                if (be.shape != 1) {
                    be.arc_rad = std::clamp(tw_at(PF_ARC, dc.p_arc, birth), 0.0, 360.0) * (3.14159265358979323846 / 180.0);
                }
                be.d0_cur = tw_at(PF_DRAG0, dc.p_drag0, birth);
                be.d1_cur = tw_at(PF_DRAG1, dc.p_drag1, birth);
                be.vxm = tw_at(PF_VX_MEAN, d.p_vx, birth);
                be.vxh = tw_at(PF_VX_HALF, d.p_vx2, birth);
                be.vym = tw_at(PF_VY_MEAN, d.p_vy, birth);
                be.vyh = tw_at(PF_VY_HALF, d.p_vy2, birth);
                be.emit_rx = rx;
                be.emit_ry = ry;
                be.emit_sx = static_cast<double>(d.scale_x);
                be.emit_sy = static_cast<double>(d.scale_y);
                const double t_lock = (dc.p_sim_space == 1) ? birth : now_sec;
                uint8_t cur_lr = dc.lock_rot;
                for (const auto& lr : *lr_evs) { if (lr.t > t_lock) break; cur_lr = lr.val; }
                uint8_t cur_ls = dc.lock_scale;
                for (const auto& ls : *ls_evs) { if (ls.t > t_lock) break; cur_ls = ls.val; }
                be.cam_scale_mul = (cur_ls != 0) ? (lock_scale_base * static_cast<double>(d.scale_mul)) : static_cast<double>(d.scale_mul);
                double emit_rot_deg = static_cast<double>(d.rot_deg) + fm.drot_deg + (cur_lr != 0 ? cam_rot_deg : 0.0);
                if (dc.p_sim_space == 1) {
                    const int64_t b_ns = static_cast<int64_t>(birth * 1e9);
                    VfxState::DecoWork bw = out.base_work_decos[si];
                    if (out.manual_move_decos.empty()) {
                        for (uint32_t mi : out.deco_move_events[si]) {
                            const auto& md = chart.move_deco_events[mi];
                            if (md.t_ns > b_ns) break;
                            if (md.manual_only) continue;
                            const float mu = eval_progress(b_ns, md.t_ns, md.duration_ns, md.ease);
                            const bool r_used = (md.mask & (1u << 20)) != 0;
                            const bool r_last = r_used && md.rel_to == 6;
                            if (r_used && md.rel_to != 6) bw.rel_to = md.rel_to;
                            const float pmul = (bw.rel_to == 1 || bw.rel_to == 5) ? chart.settings.tile_size : 1.0f;
                            if (md.mask & (1u << 1)) { const float x0 = bw.pos_x; const float bx = r_last ? x0 : dc.pos_x; bw.pos_x = x0 + (bx + md.pos_x * pmul - x0) * mu; }
                            if (md.mask & (1u << 2)) { const float y0 = bw.pos_y; const float by = r_last ? y0 : dc.pos_y; bw.pos_y = y0 + (by + md.pos_y * pmul - y0) * mu; }
                            if (md.mask & (1u << 3)) { const float r0 = bw.rot_deg; bw.rot_deg = r0 + (dc.rot_deg + md.rot_deg - r0) * mu; }
                            if (md.mask & (1u << 4)) { const float s0 = bw.scale_x; bw.scale_x = s0 + (md.scale_x - s0) * mu; }
                            if (md.mask & (1u << 5)) { const float s0 = bw.scale_y; bw.scale_y = s0 + (md.scale_y - s0) * mu; }
                            if (md.mask & (1u << 9)) { const double p0 = bw.parallax_x; bw.parallax_x = static_cast<float>(p0 + (md.parallax_x - p0) * mu); }
                            if (md.mask & (1u << 10)) { const double p0 = bw.parallax_y; bw.parallax_y = static_cast<float>(p0 + (md.parallax_y - p0) * mu); }
                            if (md.mask & (1u << 11)) { const double p0 = bw.parallax_ox; bw.parallax_ox = static_cast<float>(p0 + (md.parallax_ox - p0) * mu); }
                            if (md.mask & (1u << 12)) { const double p0 = bw.parallax_oy; bw.parallax_oy = static_cast<float>(p0 + (md.parallax_oy - p0) * mu); }
                            if (md.mask & (1u << 18)) { const float q0 = bw.pivot_x; bw.pivot_x = q0 + (md.pivot_x - q0) * mu; }
                            if (md.mask & (1u << 19)) { const float q0 = bw.pivot_y; bw.pivot_y = q0 + (md.pivot_y - q0) * mu; }
                            if (md.mask & (1u << 22)) bw.crop_pivot_x = md.crop_pivot_x;
                            if (md.mask & (1u << 23)) bw.crop_pivot_y = md.crop_pivot_y;
                        }
                    } else {
                        struct BWEv { int64_t t0_ns; uint32_t mi; };
                        std::vector<BWEv> bwevs;
                        for (uint32_t mi : out.deco_move_events[si]) {
                            const auto& md = chart.move_deco_events[mi];
                            if (md.t_ns <= b_ns && !md.manual_only) bwevs.push_back({md.t_ns, mi});
                        }
                        for (const auto& mm : out.manual_move_decos) {
                            if (mm.src < 0 || static_cast<size_t>(mm.src) >= chart.move_deco_events.size() || mm.t0_ns > b_ns) continue;
                            const auto& tg = out.move_targets[static_cast<size_t>(mm.src)];
                            if (std::binary_search(tg.begin(), tg.end(), static_cast<uint32_t>(orig_di))) {
                                bwevs.push_back({mm.t0_ns, static_cast<uint32_t>(mm.src)});
                            }
                        }
                        std::stable_sort(bwevs.begin(), bwevs.end(), [](const BWEv& a, const BWEv& b) { return a.t0_ns < b.t0_ns; });
                        for (const auto& be_ev : bwevs) {
                            const auto& md = chart.move_deco_events[be_ev.mi];
                            const float mu = eval_progress(b_ns, be_ev.t0_ns, md.duration_ns, md.ease);
                            const bool r_used = (md.mask & (1u << 20)) != 0;
                            const bool r_last = r_used && md.rel_to == 6;
                            if (r_used && md.rel_to != 6) bw.rel_to = md.rel_to;
                            const float pmul = (bw.rel_to == 1 || bw.rel_to == 5) ? chart.settings.tile_size : 1.0f;
                            if (md.mask & (1u << 1)) { const float x0 = bw.pos_x; const float bx = r_last ? x0 : dc.pos_x; bw.pos_x = x0 + (bx + md.pos_x * pmul - x0) * mu; }
                            if (md.mask & (1u << 2)) { const float y0 = bw.pos_y; const float by = r_last ? y0 : dc.pos_y; bw.pos_y = y0 + (by + md.pos_y * pmul - y0) * mu; }
                            if (md.mask & (1u << 3)) { const float r0 = bw.rot_deg; bw.rot_deg = r0 + (dc.rot_deg + md.rot_deg - r0) * mu; }
                            if (md.mask & (1u << 4)) { const float s0 = bw.scale_x; bw.scale_x = s0 + (md.scale_x - s0) * mu; }
                            if (md.mask & (1u << 5)) { const float s0 = bw.scale_y; bw.scale_y = s0 + (md.scale_y - s0) * mu; }
                            if (md.mask & (1u << 9)) { const double p0 = bw.parallax_x; bw.parallax_x = static_cast<float>(p0 + (md.parallax_x - p0) * mu); }
                            if (md.mask & (1u << 10)) { const double p0 = bw.parallax_y; bw.parallax_y = static_cast<float>(p0 + (md.parallax_y - p0) * mu); }
                            if (md.mask & (1u << 11)) { const double p0 = bw.parallax_ox; bw.parallax_ox = static_cast<float>(p0 + (md.parallax_ox - p0) * mu); }
                            if (md.mask & (1u << 12)) { const double p0 = bw.parallax_oy; bw.parallax_oy = static_cast<float>(p0 + (md.parallax_oy - p0) * mu); }
                            if (md.mask & (1u << 18)) { const float q0 = bw.pivot_x; bw.pivot_x = q0 + (md.pivot_x - q0) * mu; }
                            if (md.mask & (1u << 19)) { const float q0 = bw.pivot_y; bw.pivot_y = q0 + (md.pivot_y - q0) * mu; }
                            if (md.mask & (1u << 22)) bw.crop_pivot_x = md.crop_pivot_x;
                            if (md.mask & (1u << 23)) bw.crop_pivot_y = md.crop_pivot_y;
                        }
                    }
                    const double bpxf = bw.parallax_x / 100.0;
                    const double bpyf = bw.parallax_y / 100.0;
                    if (bw.rel_to == 1 || bw.rel_to == 5) {
                        const double aspect_inv = (bw.rel_to == 5 && half_w > 1e-9) ? (half_h / half_w) : 1.0;
                        const double bsx = (bw.pos_x + bw.pivot_x + bw.crop_pivot_x) * aspect_inv / 20.0 + 0.5;
                        const double bsy = (bw.pos_y + bw.pivot_y + bw.crop_pivot_y) / 20.0 + 0.5;
                        const double blx_c = (bsx - 0.5) * 2.0 * half_w;
                        const double bly_c = (bsy - 0.5) * 2.0 * half_h;
                        be.emit_rx = cam_x + (cam_cs * blx_c - cam_sn * bly_c) + bw.parallax_ox;
                        be.emit_ry = cam_y + (cam_sn * blx_c + cam_cs * bly_c) + bw.parallax_oy;
                    } else {
                        be.emit_rx = cam_x * bpxf + (ax + bw.pos_x) * (1.0 - bpxf) + bw.parallax_ox;
                        be.emit_ry = cam_y * bpyf + (ay + bw.pos_y) * (1.0 - bpyf) + bw.parallax_oy;
                    }
                    emit_rot_deg = static_cast<double>(bw.rot_deg) + fm.drot_deg + (cur_lr != 0 ? cam_rot_deg : 0.0);
                    be.emit_sx = static_cast<double>(bw.scale_x);
                    be.emit_sy = static_cast<double>(bw.scale_y);
                }
                const double pr = emit_rot_deg * 0.017453292519943295;
                be.cs = std::cos(pr);
                be.sn = std::sin(pr);
                be.rlo = tw_at(PF_ROTOT_LO, dc.p_rotot_lo, birth);
                be.rhi = tw_at(PF_ROTOT_HI, dc.p_rotot_hi, birth);
                be.size_lo = tw_at(PF_SIZE_LO, dc.p_size_lo, birth);
                be.size_hi = tw_at(PF_SIZE_HI, dc.p_size_hi, birth);
                const double sol0 = tw_at(PF_SOL0, dc.p_sol0, birth);
                const double sol1 = tw_at(PF_SOL1, dc.p_sol1, birth);
                be.curve = sol0 + (sol1 - sol0) * static_cast<double>(u);
                be.start_grad = dc.p_col_grad.enabled ? &dc.p_col_grad : nullptr;
                for (const auto& ce : *col_evs) {
                    if (ce.t > birth) break;
                    be.start_grad = &ce.grad;
                }
                be.over_grad = dc.p_col_over_grad.enabled ? &dc.p_col_over_grad : nullptr;
                for (const auto& ce : *co_evs) {
                    if (ce.t > birth) break;
                    be.over_grad = &ce.grad;
                }
                const double pd = std::max(0.01, static_cast<double>(dc.p_play_dur));
                be.emitter_u = static_cast<float>(std::fmod(std::max(0.0, (birth - seg_a) * sim) / pd, 1.0));
                be.grav_dy = 0.5 * d.p_gravity * age * age;
                return be;
            };

            int emitted_this = 0;
            auto spawn_from = [&](const BirthEval& be, uint32_t seed, int seq, int burst_k, int burst_n) {
                if (emitted_this >= max_p) return;
                uint32_t h = seed * 2654435761u ^ (static_cast<uint32_t>(seq) * 2246822519u);
                auto rnd = [&](int k) {
                    uint32_t v = h + static_cast<uint32_t>(k) * 374761393u;
                    v = (v ^ (v >> 13)) * 1274126177u;
                    return static_cast<double>((v ^ (v >> 16)) & 0xFFFF) / 65535.0;
                };
                float r_p = col[0], g_p = col[1], b_p = col[2], a_p = col[3];
                if (be.start_grad) {
                    eval_grad(*be.start_grad, be.emitter_u, static_cast<float>(rnd(13)), r_p, g_p, b_p, a_p);
                }
                if (be.over_grad && be.over_grad->enabled) {
                    float or_ = 1.0f, og = 1.0f, ob = 1.0f, oa = 1.0f;
                    eval_grad(*be.over_grad, be.u, static_cast<float>(rnd(14)), or_, og, ob, oa);
                    r_p *= or_; g_p *= og; b_p *= ob; a_p *= oa;
                }
                if (a_p <= 0.001f) return;

                const double scx = std::fabs(be.emit_sx) / 100.0 * be.cam_scale_mul;
                const double scy = std::fabs(be.emit_sy) / 100.0 * be.cam_scale_mul;
                double sx = 0.0, sy = 0.0;
                double radial_vx = 0.0, radial_vy = 0.0;
                if (be.shape == 1) {
                    const double hx = scx * 0.5 / ts;
                    const double hy = scy * 0.5 / ts;
                    sx = (rnd(1) * 2.0 - 1.0) * hx;
                    sy = (rnd(2) * 2.0 - 1.0) * hy;
                } else {
                    double ang = 0.0;
                    if (be.arc_mode == 1) {
                        if (burst_n > 0) {
                            ang = (static_cast<double>(burst_k) / static_cast<double>(burst_n) - 0.5) * be.arc_rad;
                        } else {
                            ang = 0.0;
                        }
                    } else if (be.arc_mode == 2) {
                        ang = (std::fmod(static_cast<double>(seq) * 0.61803398875, 1.0) - 0.5) * be.arc_rad;
                    } else if (be.arc_mode == 3) {
                        double ph = std::fmod(static_cast<double>(seq) * 0.25, 2.0);
                        if (ph > 1.0) ph = 2.0 - ph;
                        ang = (ph - 0.5) * be.arc_rad;
                    } else {
                        ang = (rnd(1) - 0.5) * be.arc_rad;
                    }
                    const double rad = std::sqrt(rnd(5)) * be.spread;
                    const double cang = std::cos(ang), sang = std::sin(ang);
                    sx = cang * rad * scx;
                    sy = sang * rad * scy;
                    radial_vx = cang * r_spd;
                    radial_vy = sang * r_spd;
                }
                const double size0 = (be.size_lo + (be.size_hi - be.size_lo) * rnd(7)) * be.cam_scale_mul;
                const double size_world = size0 * be.curve;
                if (size_world <= 0.0) return;
                float half_tiles = static_cast<float>((size_world / ts) * 0.5);
                const float max_half_screen = 0.5f * static_cast<float>(half_h);
                if (half_tiles > max_half_screen) half_tiles = max_half_screen;
                if (half_tiles < 0.001f) return;

                double vx = be.vxm + (rnd(3) * 2.0 - 1.0) * be.vxh + radial_vx;
                double vy = be.vym + (rnd(4) * 2.0 - 1.0) * be.vyh + radial_vy;
                double dx = 0.0, dy = 0.0;
                if (std::fabs(be.d0_cur) > 1e-6 || std::fabs(be.d1_cur) > 1e-6) {
                    constexpr int kDragSteps = 8;
                    const double step_t = be.age / static_cast<double>(kDragSteps);
                    for (int ds = 0; ds < kDragSteps; ++ds) {
                        const double u_mid = (static_cast<double>(ds) + 0.5) / static_cast<double>(kDragSteps);
                        const double drag_k = be.d0_cur + (be.d1_cur - be.d0_cur) * u_mid;
                        const double v_mag = std::hypot(vx, vy);
                        const double damp = drag_k * size_world * v_mag * step_t;
                        const double factor = std::clamp(1.0 - damp, 0.0, 4.0);
                        vx *= factor;
                        vy *= factor;
                        if (!std::isfinite(vx) || !std::isfinite(vy) || std::hypot(vx, vy) > 1000.0) {
                            vx = std::clamp(vx, -1000.0, 1000.0);
                            vy = std::clamp(vy, -1000.0, 1000.0);
                        }
                        dx += vx * step_t;
                        dy += vy * step_t;
                    }
                } else {
                    dx = vx * be.age;
                    dy = vy * be.age;
                }
                const double lx = sx + dx + ((d.rel_to == 0) ? static_cast<double>(d.pivot_x + d.crop_pivot_x) : 0.0);
                const double ly = sy + dy + ((d.rel_to == 0) ? static_cast<double>(d.pivot_y + d.crop_pivot_y) : 0.0);
                ParticleItem pi{};
                pi.x = static_cast<float>(be.emit_rx + be.cs * lx - be.sn * ly);
                pi.y = static_cast<float>(be.emit_ry + be.sn * lx + be.cs * ly + be.grav_dy);
                const double srot = static_cast<double>(dc.p_srot_lo) + static_cast<double>(dc.p_srot_hi - dc.p_srot_lo) * rnd(8);
                const double rotot = be.rlo + (be.rhi - be.rlo) * rnd(9);
                pi.rot = static_cast<float>(srot + rotot * be.age);
                pi.size = half_tiles;
                pi.r = r_p;
                pi.g = g_p;
                pi.b = b_p;
                pi.a = a_p;
                pi.image_id = d.image_id;
                pi.depth = d.depth;
                pi.seq = cur_seq;
                pi.masking_type = d.masking_type;
                pi.use_mask_depth = d.use_mask_depth;
                pi.mask_front_depth = d.mask_front_depth;
                pi.mask_back_depth = d.mask_back_depth;
                pi.blend_mode = d.blend_mode;
                pi.tag = d.tag;
                if (dc.p_tile_x > 1 || dc.p_tile_y > 1) {
                    const int tx = static_cast<int>(rnd(10) * dc.p_tile_x) % dc.p_tile_x;
                    const int ty = static_cast<int>(rnd(11) * dc.p_tile_y) % dc.p_tile_y;
                    pi.uv_sx = 1.0f / static_cast<float>(dc.p_tile_x);
                    pi.uv_sy = 1.0f / static_cast<float>(dc.p_tile_y);
                    pi.uv_ox = static_cast<float>(tx) * pi.uv_sx;
                    pi.uv_oy = static_cast<float>(ty) * pi.uv_sy;
                }
                ++emitted_this;
                out.particles.push_back(pi);
            };

            // ---- 合并连续发射与 EmitParticle 爆发，按 birth 升序生成并执行 maxParticles ----
            const uint32_t base_seed = (dc.p_seed != 0u) ? dc.p_seed : (static_cast<uint32_t>(d.floor) * 7u + 1u);
            auto seq_rnd = [&](uint32_t seed_base, int s, uint32_t salt) -> double {
                uint32_t v = (seed_base * 2654435761u ^ (static_cast<uint32_t>(s) * 2246822519u)) + salt * 374761393u;
                v = (v ^ (v >> 13)) * 1274126177u;
                return static_cast<double>((v ^ (v >> 16)) & 0xFFFF) / 65535.0;
            };
            struct CandBirth {
                double birth;
                double seg_a;
                uint32_t seed;
                int seq;
                int burst_k;
                int burst_n;
            };
            std::vector<CandBirth> cands;
            const double max_life = std::max(0.01, static_cast<double>(std::max(dc.p_life_lo, dc.p_life_hi)));
            for (size_t seg_idx = 0; seg_idx < emit_segs.size(); ++seg_idx) {
                const double seg_a = emit_segs[seg_idx].first;
                const double seg_b = emit_segs[seg_idx].second;
                const uint32_t seg_seed = base_seed ^ static_cast<uint32_t>(seg_idx * 1315423911u);
                if (!has_rate_or_sim_tw) {
                    const double sim = std::max(0.0, static_cast<double>(dc.p_sim)) * static_cast<double>(chart.settings.song_pitch);
                    const double rate_val = (dc.p_rate_hi > dc.p_rate_lo + 1e-6f)
                        ? (static_cast<double>(dc.p_rate_lo) + static_cast<double>(dc.p_rate_hi - dc.p_rate_lo) * seq_rnd(seg_seed, 0, 15u))
                        : static_cast<double>(d.p_rate);
                    const double eff_rate = std::max(0.0, rate_val) * sim;
                    if (eff_rate > 1e-6) {
                        double seg_end = seg_b;
                        if (!dc.p_loop) seg_end = std::min(seg_end, seg_a + static_cast<double>(dc.p_play_dur) / sim);
                        if (seg_end >= seg_a) {
                            const double max_real_age = (sim > 1e-9) ? (max_life / sim) : 1.0e18;
                            const int64_t k_start = static_cast<int64_t>(std::max(0.0, std::ceil((now_sec - max_real_age - seg_a) * eff_rate)));
                            const int64_t k_end = static_cast<int64_t>(std::floor((seg_end - seg_a) * eff_rate));
                            for (int64_t k = k_start; k <= k_end; ++k) {
                                const double b = seg_a + static_cast<double>(k) / eff_rate;
                                cands.push_back({b, seg_a, seg_seed, static_cast<int>(k & 0x7FFFFFFF), 0, 0});
                            }
                        }
                    }
                } else {
                    constexpr double kStep = 0.01;
                    double sim_t = 0.0, acc = 0.0;
                    int64_t k_next = 0;
                    for (double t_cur = seg_a; t_cur < seg_b; t_cur += kStep) {
                        const double t_next = std::min(seg_b, t_cur + kStep);
                        const double dt = t_next - t_cur;
                        const double t_mid = 0.5 * (t_cur + t_next);
                        const double sim = std::max(0.0, tw_at(PF_SIM, dc.p_sim, t_mid)) * static_cast<double>(chart.settings.song_pitch);
                        if (!dc.p_loop && sim_t >= static_cast<double>(dc.p_play_dur)) break;
                        const double rate = std::max(0.0, tw_at(PF_RATE, d.p_rate, t_mid));
                        const double d_acc = rate * sim * dt;
                        while (acc + d_acc >= static_cast<double>(k_next) + 1.0) {
                            const double frac = (static_cast<double>(k_next) + 1.0 - acc) / std::max(1e-12, d_acc);
                            const double b = t_cur + frac * dt;
                            cands.push_back({b, seg_a, seg_seed, static_cast<int>(k_next & 0x7FFFFFFF), 0, 0});
                            ++k_next;
                        }
                        sim_t += sim * dt;
                        acc += d_acc;
                    }
                }
            }
            const std::vector<ParticleBurst>* bst = &dc.p_bursts;
            std::vector<ParticleBurst> bst_merge;
            bool has_manual_burst = false;
            for (const auto& mr : out.manual_pbursts) if (mr.di == orig_di) { has_manual_burst = true; break; }
            if (has_manual_burst) {
                bst_merge = dc.p_bursts;
                for (const auto& mr : out.manual_pbursts) if (mr.di == orig_di) bst_merge.push_back({mr.t, mr.count});
                std::stable_sort(bst_merge.begin(), bst_merge.end(),
                                 [](const ParticleBurst& x, const ParticleBurst& y) { return x.t < y.t; });
                bst = &bst_merge;
            }
            int b_seq = 100000;
            for (const auto& b : *bst) {
                if (b.t > now_sec) break;
                if (b.t <= clear_at) { b_seq += b.count; continue; }
                for (int32_t k = 0; k < b.count; ++k) {
                    const uint32_t bseed = (dc.p_seed != 0u) ? (dc.p_seed ^ 0x9E37u) : (0x9E37u + static_cast<uint32_t>(k));
                    cands.push_back({b.t, b.t, bseed, b_seq++, k, b.count});
                }
            }
            std::stable_sort(cands.begin(), cands.end(), [](const CandBirth& a, const CandBirth& b) { return a.birth < b.birth; });
            for (const auto& cb : cands) {
                if (emitted_this >= max_p) break;
                const BirthEval be = eval_birth(cb.birth, cb.seg_a, seq_rnd(cb.seed, cb.seq, 12u));
                if (be.valid) spawn_from(be, cb.seed, cb.seq, cb.burst_k, cb.burst_n);
            }
            continue;
        }
        // ---- AddObject 对象装饰（kind==3）：先接 Floor 副本（台账 6.489/6.490）----
        // SRC scrDecoration.cs:619-645 参数解码；:857-883 SetType + SetFloor* 应用
        // SRC scrObjectDecoration.cs:264-289 砖面/顶光；scrFloor.cs:257-262 角度/中旋
        if (d.kind == 3) {
            const Decoration& dc = chart.decorations[orig_di];
            const ObjectFields& o = dc.obj;
            // SetObject 运行态（台账 6.494）：无 SetObject 时 obj_states 未建，回落到谱面初值
            VfxState::ObjState obj_st;
            {
                obj_st.color = (o.type == 1) ? o.planet_color : o.track_color;
                obj_st.tail = o.planet_tail_color;
                obj_st.color2 = o.track2_color; obj_st.glow = o.track_glow_color;
                obj_st.angle = o.track_angle; obj_st.opacity = o.track_opacity;
                obj_st.anim = o.track_color_anim; obj_st.color_type = o.track_color_type;
                obj_st.style = o.track_style; obj_st.glow_on = o.track_glow_en;
                obj_st.icon = o.track_icon; obj_st.icon_flip = o.track_icon_flipped;
                obj_st.icon_outline = o.track_icon_outline; obj_st.red_swirl = o.track_red_swirl;
                obj_st.gray_ss = o.track_gray_set_speed; obj_st.icon_angle = o.track_icon_angle;
                obj_st.sync_floor_depth = o.sync_floor_depth;
                if (!out.obj_states.empty()) obj_st = out.obj_states[orig_di];
            }
            if (!d.visible || d.opacity <= 0.1f || std::abs(d.scale_x) <= 0.05f) continue;
            const int32_t obj_depth = (obj_st.sync_floor_depth && n_tiles > 0)
                ? -std::clamp<int32_t>(d.floor, 0, static_cast<int32_t>(n_tiles - 1))
                : d.depth;
            if (o.type == 1) {   // ---- Planet 副本（6.492）----
                // SRC scrObjectDecoration.cs:100-111 GetVisible：alpha==0 时 Planet 仍算可见
                ObjPlanetDraw pd{};
                const float pscale = std::abs(d.scale_x) / 100.0f;
                pd.x = 0.0f;
                pd.y = 0.0f;
                pd.rot = static_cast<float>(d.rot_deg * (3.14159265358979323846 / 180.0));
                pd.depth = chart.settings.legacy_tween ? 0 : obj_depth;
                // 半宽真值（换算：1 内部单位 = tileSize 1.5 世界单位 = 165 px@1080p）
                //   本体 = 0.7733 世界单位（white-planet-pixel ppu 1.2931）× 预制体 lsc 0.9
                //   光晕 = 2.2 世界单位（bottomglow_E2 220²@ppu100）× lsc 1.0
                //   —— 但 Glow 挂在 Pivot 下、Pivot 挂在 Planet(lsc 0.9) 下，世界尺寸要乘 0.9
                pd.body_half = 0.7733f * 0.5f * 0.9f / 1.5f * pscale;   // = 0.2320
                pd.glow_half = 2.2f * 0.5f * 0.9f / 1.5f * pscale;      // = 0.6600
                float pc[4];
                unpack_col(obj_st.color, pc);
                // PlanetDecorationColorType { DefaultRed=0, DefaultBlue=1, Gold=2, Overseer=3, Custom=4 }
                switch (o.planet_color_type) {
                case 0:   // DefaultRed：EnableDefaultFireAndIceColor(isRed,0) → 本体 planet-red + color=white
                    pd.tex = 1;
                    pd.r = pd.g = pd.b = 1.0f;
                    pd.glow_r = 1.0f; pd.glow_g = 0.0f; pd.glow_b = 0.0f;   // Color.red
                    break;
                case 1:   // DefaultBlue
                    pd.tex = 2;
                    pd.r = pd.g = pd.b = 1.0f;
                    pd.glow_r = 0.0f; pd.glow_g = 0.0f; pd.glow_b = 1.0f;   // Color.blue
                    break;
                case 2:   // Gold：SwitchToGold → 本体 planetGold + GlowGold 预制体色 (1,0.902,0.004,0.502)
                    pd.tex = 3;
                    pd.r = pd.g = pd.b = 1.0f;
                    pd.glow_r = 1.0f; pd.glow_g = 0.902f; pd.glow_b = 0.004f;
                    pd.glow_a = 0.502f;
                    break;
                case 3:   // Overseer：SwitchToOverseer → sprite.color=(9/85,0.647,40/51)，GlowOv=(0,1,0.990,0.4)
                    pd.tex = 0;
                    pd.r = 9.0f / 85.0f; pd.g = 0.64705884f; pd.b = 40.0f / 51.0f;
                    pd.glow_r = 0.0f; pd.glow_g = 1.0f; pd.glow_b = 0.990f;
                    break;
                default:  // Custom：EnableCustomColor + SetPlanetColor(planetColor)
                    pd.tex = 0;
                    pd.r = pc[0]; pd.g = pc[1]; pd.b = pc[2];
                    pd.glow_r = pc[0]; pd.glow_g = pc[1]; pd.glow_b = pc[2];
                    break;
                }
                pd.a = (o.planet_color_type == 4) ? pc[3] : 1.0f;
                // SetCoreColor：glow alpha = 预制体初值 0.4 × color.a（Gold/Overseer 用自己预制体里的 alpha）
                if (o.planet_color_type == 2) {
                    /* Gold：0.502 已含初值，不再乘 */
                } else if (o.planet_color_type == 3) {
                    pd.glow_a = 0.400f;
                } else {
                    pd.glow_a = 0.4f * pd.a;
                }
                float tc[4];
                unpack_col(obj_st.tail, tc);
                pd.tail_r = tc[0]; pd.tail_g = tc[1]; pd.tail_b = tc[2];
                pd.tail_a = (o.planet_color_type == 4) ? tc[3] : 0.0f;
                pd.seq = cur_seq;
                out.obj_planets.push_back(pd);
                continue;
            }
            if (o.type == 2) {   // PlayerBubble（PlayerBubble.cs + scrDecoration.cs:884-898）
                static const bool coop_on = EngineConfig::get().raw("HYPERORBIT_COOP") != nullptr;
                if (!coop_on || n_tiles == 0) continue;
                const int32_t fc = static_cast<int32_t>(n_tiles);
                const int32_t fl = std::clamp(d.floor, 0, fc - 1);
                const int32_t app_s = std::max<int32_t>(0, o.bubble_appear_start);
                const int32_t dis_o = std::max<int32_t>(0, o.bubble_disappear);
                const int32_t app_fl = std::clamp(fl - app_s, 0, fc - 1);
                const int32_t dis_fl = std::clamp(fl + dis_o, 0, fc - 1);
                const double t_app = static_cast<double>(chart.tiles[static_cast<size_t>(app_fl)].t_ns) * 1e-9;
                const double t_dis = static_cast<double>(chart.tiles[static_cast<size_t>(dis_fl)].t_ns) * 1e-9;
                if (now_sec < t_app || now_sec >= t_dis + 0.5) continue;
                double bub_sc = 1.0;
                if (now_sec < t_dis) {
                    const double u = std::clamp((now_sec - t_app) / 0.5, 0.0, 1.0);
                    bub_sc = eval_ease(EaseType::OutBack, u);
                } else {
                    const double u = std::clamp((now_sec - t_dis) / 0.5, 0.0, 1.0);
                    bub_sc = 1.0 - eval_ease(EaseType::InBack, u);
                }
                if (bub_sc <= 1e-4) continue;
                const double wall_sec = (wall_time_sec >= 0.0) ? wall_time_sec : now_sec;
                const float dx = static_cast<float>(std::sin(wall_sec + 1.5) * (0.1 / 1.5));
                const float dy = static_cast<float>(std::sin(wall_sec * 0.6) * (0.1 / 1.5));
                ObjBubbleDraw bd{};
                bd.x = static_cast<float>(chart.tiles[static_cast<size_t>(fl)].x) + dx;
                bd.y = static_cast<float>(chart.tiles[static_cast<size_t>(fl)].y) + dy;
                bd.scale = static_cast<float>(bub_sc) * (std::abs(d.scale_x) / 100.0f);
                bd.alpha = std::clamp(d.opacity / 100.0f, 0.0f, 1.0f);
                bd.spin_deg = static_cast<float>(pos_fmod(wall_sec * 180.0, 360.0));
                bd.depth = obj_depth;
                bd.seq = cur_seq;
                out.obj_bubbles.push_back(bd);
                continue;
            }
            if (o.type != 0) continue;   // 0=Floor
            ObjFloorDraw fd{};
            // 6.490 真值：对象装饰没有 parallax 组件，SetPosition 直接 return ⇒ 副本留在 prefab 原点
            fd.x = 0.0f;
            fd.y = 0.0f;
            const float scale = std::abs(d.scale_x) / 100.0f;
            fd.half = 0.95f * scale;
            fd.glow_half = 1.0923f * scale;   // light_white 2.56 世界单位 × 1.28 /1.5 /2
            fd.midspin = o.track_type;
            fd.style = obj_st.style;
            fd.depth = obj_depth;
            fd.icon = obj_st.icon;
            fd.icon_flip = obj_st.icon_flip;
            fd.icon_outline = obj_st.icon_outline;
            fd.red_swirl = obj_st.red_swirl;
            fd.gray_ss = obj_st.gray_ss;
            fd.icon_angle = obj_st.icon_angle;
            const float rot = d.rot_deg;
            fd.in_deg = 180.0f + rot;                       // SetFloorAngle: _angle0 = -180
            // Midspin：SetFloorMidspin 固定 360°（scrFloor.cs:257-262），整块换成 arrMidspin 尖头砖；
            //   尖头朝"行进方向"，与普通中旋砖同一个外层口径（见 emit_tile 的 is_midspin 分支）⇒ 出口 = 入口+180。
            fd.out_deg = o.track_type ? (0.0f + rot)       // 180+180
                                      : (180.0f - obj_st.angle + rot);  // _angle1 = 180 - angle
            // 轨道色（scrFloor.cs:1807-1850 只设初值，:1244-1288 每帧按类型覆盖）
            //   ⚠ 原版相位基准是 Unity Time.time（场景启动秒），我方只有谱面时间 ⇒ Glow/Blink/
            //     Switch/Rainbow 的相位是"同周期、不同起点"，Single 类型不受影响。
            const double anim = (obj_st.anim > 1e-4f) ? static_cast<double>(obj_st.anim) : 1.0;
            const double now = (wall_time_sec >= 0.0) ? wall_time_sec : now_sec;
            constexpr double kPi = 3.14159265358979323846;
            float c1[4], c2[4];
            unpack_col(obj_st.color, c1);
            unpack_col(obj_st.color2, c2);
            float cr = c1[0], cg = c1[1], cb = c1[2];
            switch (obj_st.color_type) {
            case 1: {   // Glow：cos 往返
                const float k = static_cast<float>((1.0 - std::cos(2.0 * kPi * (now / anim))) * 0.5);
                cr = c1[0] + (c2[0] - c1[0]) * k;
                cg = c1[1] + (c2[1] - c1[1]) * k;
                cb = c1[2] + (c2[2] - c1[2]) * k;
                break;
            }
            case 2: {   // Blink：线性 0→1
                const float k = static_cast<float>(pos_fmod(now, anim) / anim);
                cr = c1[0] + (c2[0] - c1[0]) * k;
                cg = c1[1] + (c2[1] - c1[1]) * k;
                cb = c1[2] + (c2[2] - c1[2]) * k;
                break;
            }
            case 3: {   // Switch：前半/后半
                const bool second = pos_fmod(now, anim) >= anim * 0.5;
                cr = second ? c2[0] : c1[0];
                cg = second ? c2[1] : c1[1];
                cb = second ? c2[2] : c1[2];
                break;
            }
            case 4: {   // Rainbow：色相循环，S/V 取 trackColor
                float hh = 0.0f, ss = 0.0f, vv = 0.0f;
                rgb_to_hsv(c1, hh, ss, vv);
                float rgb[3] = {cr, cg, cb};
                hsv_to_rgb(static_cast<float>(pos_fmod(now / anim, 1.0)), ss, vv, rgb);
                cr = rgb[0]; cg = rgb[1]; cb = rgb[2];
                break;
            }
            case 5: {   // Volume（scrFloor.cs:1273-1286：vTrackerFloat.output 插值）
                const float v = std::clamp(out.volume_tracker, 0.0f, 1.0f);
                cr = c1[0] + (c2[0] - c1[0]) * v;
                cg = c1[1] + (c2[1] - c1[1]) * v;
                cb = c1[2] + (c2[2] - c1[2]) * v;
                break;
            }
            default: break;   // Single（0）
            }
            fd.r = cr;
            fd.g = cg;
            fd.b = cb;
            // SRC: scrFloor.cs:1335 + scrFloor.cs:1739-1745 + scrObjectDecoration.cs:270-273 ——
            //   FloorMeshRenderer 最终 alpha = trackColor.a（_Color） × trackOpacity（_Alpha）；
            //   6 位色 default alpha=255。初始 trackColor="ffffff00" 的 AddObject Floor 副本
            //   （如 Ciforance p4_flower 假砖，停在 prefab 原点）必须透明，不能只乘 trackOpacity。
            fd.a = std::clamp((obj_st.opacity / 100.0f) * c1[3], 0.0f, 1.0f);
            // 顶光（scrObjectDecoration.cs:285-289）：color = trackGlowColor.WithAlpha(a*0.8*opacity)
            float gc[4];
            unpack_col(obj_st.glow, gc);
            fd.glow_on = obj_st.glow_on;
            fd.glow_r = gc[0];
            fd.glow_g = gc[1];
            fd.glow_b = gc[2];
            fd.glow_a = gc[3] * 0.8f * fd.a;
            out.obj_floors.push_back(fd);
            if (kSetObjDbg) {
                if (*kSetObjDbg) {
                    std::fprintf(stderr,
                                 "[SetObj] now=%.3f di=%zu color=%08x c2=%08x type=%u anim=%.3f opac=%.1f style=%u glow=%08x(%d) a=%.3f rgb=%.3f/%.3f/%.3f ev=%zu\n",
                                 now_sec, orig_di, obj_st.color, obj_st.color2, static_cast<unsigned>(obj_st.color_type),
                                 static_cast<double>(obj_st.anim), static_cast<double>(obj_st.opacity),
                                 static_cast<unsigned>(obj_st.style), obj_st.glow, static_cast<int>(obj_st.glow_on),
                                 static_cast<double>(fd.a), static_cast<double>(fd.r), static_cast<double>(fd.g),
                                 static_cast<double>(fd.b), chart.set_object_events.size());
                }
            }
            continue;
        }
        if (kDecoDrop) {
            // 调试：列出被丢弃的装饰（visible / opacity / scale / image_id 全打出来），
            // 用来定位「整组装饰没上屏」是可见性没打开、还是 image_id 没解析。
            if (!d.visible || d.image_id < 0 || d.opacity <= 0.1f ||
                std::abs(d.scale_x) <= 0.05f || std::abs(d.scale_y) <= 0.05f) {
                const char* nm = (d.image_id >= 0 && static_cast<size_t>(d.image_id) < chart.image_names.size())
                                     ? chart.image_names[static_cast<size_t>(d.image_id)].c_str() : "?";
                std::fprintf(stderr, "[Drop] '%s' vis=%d op=%.1f sc=%.2f,%.2f id=%d tag='%.*s'\n",
                             nm, static_cast<int>(d.visible), static_cast<double>(d.opacity),
                             static_cast<double>(d.scale_x), static_cast<double>(d.scale_y),
                             static_cast<int>(d.image_id), static_cast<int>(d.tag.size()), d.tag.data());
            }
        }
        if (!d.visible || d.image_id < 0 || (d.masking_type != 1 && d.opacity <= 0.1f)) continue;
        // 单轴 0 = 零面积，等价于不画（6.160 实验已否决「0 轴当 1」，见 HYPERORBIT_DECOZERO）
        // 6.162 A/B：HYPERORBIT_DECOZERO_NAME=<子串> 时，只放行该贴图的单轴 0 层（并把它当 1）
        // 6.167：tile≠1 的装饰在原版走 mesh/UV 重复路径，尺寸不受单轴 0 影响（贴图铺满 + 重复 tile 次），
        //   而 tile==1 的普通装饰 0 轴仍是 0 面积。故只对 tiled 层放行 0 轴，其余保持旧规则。
        // 6.168：只对"超大尺度"的 tiled 层放行 0 轴。88.5 s 的整屏灰罩家族 scale 形如
        //   [4000,0] … [160000,0]（非零轴 ≥ 4000），而 84.5 s 被带坏的是 fog_tileable 之类小尺度 tile 层
        //   （实测 SKIPIMG=2rekam_fog_tileable_1 使 84.5 从 26.1 掉回 19.6）。
        // 6.170：默认改成**关**。IL 证据（temp\evidence\adofai_src\scrDecoration.cs:298 SetScale）：
        //   pivotTrans.localScale = scale * camScaleMultiplier * (stickToFloor ? parentFloor.scale : 1)
        //   camScaleMultiplier（同文件 :204）= cam.orthographicSize*0.2/(camZoom/100) * trueScaleMultiplier，
        //   两个分量都有限且非零 → scale 里那个字面 0 原封不动进 localScale，SpriteRenderer 变成一个
        //   **零面积四边形**（不画），tile 只写 material 的 RepeatX/RepeatY（scrVisualDecoration.cs:397-411），
        //   **不改 size**。Mod 探针也直接读到这些层的 gsc=<大值>x0.000（如 clouddd 1600x0、sine 20x0、
        //   txt5-* 4.364x0），与"不可见"一致。把 0 当 1 会把这些层画成横贯全屏的灰带/细线。
        const bool tiled_deco = kTiledKeep &&
                                (std::abs(d.tile_x - 1.0f) > 0.002f || std::abs(d.tile_y - 1.0f) > 0.002f) &&
                                std::max(std::abs(d.scale_x), std::abs(d.scale_y)) >= kTiledBig;
        bool zero_name_hit = false;
        if (!kZeroNameA.empty() && static_cast<size_t>(d.image_id) < chart.image_names.size() &&
            chart.image_names[static_cast<size_t>(d.image_id)].find(kZeroNameA) != std::string::npos)
            zero_name_hit = true;
        // 6.167：原版对「单轴 0」的装饰并不是丢掉，而是走 meshRenderer 路径、尺寸取贴图本身
        //   （scrVisualDecoration.cs:185 meshRenderer.transform.localScale = texture.w/h / 100），
        //   所以 0 轴等价于「1 个贴图宽/高」。A/B：HYPERORBIT_DECOZ1=0 关掉回到旧行为。
        const bool zero_axis_keep = kDecoZ1;
        if (!zero_name_hit && !tiled_deco && (std::abs(d.scale_x) <= 0.05f || std::abs(d.scale_y) <= 0.05f)) {
            if (!zero_axis_keep) continue;
        }
        // 调试：HYPERORBIT_SKIPIMG=<文件名片段> 跳过指定贴图的装饰，用来逐个排除泛白来源
        if (kSkipImgDeco != nullptr) {
            if (*kSkipImgDeco && static_cast<size_t>(d.image_id) < chart.image_names.size() &&
                chart.image_names[static_cast<size_t>(d.image_id)].find(kSkipImgDeco) != std::string::npos) continue;
        }

        double ax = 0.0, ay = 0.0;
        TileMoveEval fm{};
        if (d.rel_to == 0 && n_tiles > 0) {
            size_t fl = static_cast<size_t>(std::clamp<int32_t>(d.floor, 0, static_cast<int32_t>(n_tiles - 1)));
            ax = chart.tiles[fl].x;
            ay = chart.tiles[fl].y;
            if (d.stick_to_floor) {
                fm = eval_tile_move_vfx(out, static_cast<int32_t>(fl), chart.tiles[fl].scale, chart.tiles[fl].opacity);
                ax += fm.dx;
                ay += fm.dy;
            }
        } else if (d.rel_to == 3) {
            ax = red_x;
            ay = red_y;
        } else if (d.rel_to == 4) {
            ax = blue_x;
            ay = blue_y;
        } else if (d.rel_to == 7) {
            ax = green_x;
            ay = green_y;
        }
        const float eff_piv_x = d.pivot_x + d.crop_pivot_x;
        const float eff_piv_y = d.pivot_y + d.crop_pivot_y;
        double rx = 0.0, ry = 0.0;
        double p_lm = 1.0;
        if (d.lock_scale != 0) {
            const double ts = (chart.settings.tile_size > 1e-4f) ? static_cast<double>(chart.settings.tile_size) : 1.5;
            const double ortho_orig = half_h * ts;
            const double cz = (chart.settings.cam_zoom > 1.0) ? (chart.settings.cam_zoom / 100.0) : 1.0;
            p_lm = ortho_orig * 0.2 / cz;
        }
        // SRC scrParallax.cs:102: parallaxOffset * camScaleMultiplier / textureScaleMultiplier
        //   = parallaxOffset * (lockScale ? lockMul : 1) * scaleMultiplier（trueScale 里的
        //   textureScaleMultiplier 与分母抵消）；Camera 分支同样受这个因子影响。
        p_lm *= static_cast<double>(d.scale_mul);
        if (d.rel_to == 1 || d.rel_to == 5) {
            // relativeTo: Camera / CameraAspect（scrDecoration.cs:392-400、scrParallax.cs:84-89）
            const double aspect_inv = (d.rel_to == 5 && half_w > 1e-9) ? (half_h / half_w) : 1.0;
            const double sx = (d.pos_x + eff_piv_x) * aspect_inv / 20.0 + 0.5;
            const double sy = (d.pos_y + eff_piv_y) / 20.0 + 0.5;
            rx = (sx - 0.5) * 2.0 * half_w + d.parallax_ox * p_lm;
            ry = (sy - 0.5) * 2.0 * half_h + d.parallax_oy * p_lm;
        } else {
            const double pxf = d.parallax_x / 100.0;
            const double pyf = d.parallax_y / 100.0;
            rx = cam_x * pxf + (ax + d.pos_x) * (1.0 - pxf) + d.parallax_ox * p_lm;
            ry = cam_y * pyf + (ay + d.pos_y) * (1.0 - pyf) + d.parallax_oy * p_lm;
        }
        // 实验（T25d）：云层视差锚点语义 A/B。
        //   谱面真值：4_61 的 11 张云 position 分布在 ±600 tile、parallax 80/85/90、scale 1000–1400。
        //   我方 base = 该装饰所在 floor 的 tile 坐标 + position（"Tile" 相对），乘 (1-pxf) 后散在 ±120 tile≈±4300 px；
        //   原版 172 s 的暗云结构是屏幕中央一坨（约 ±8 tile）。⇒ 先把差异定位在「锚点/系数」这一维上：
        //   HYPERORBIT_CLOUDPAR=k 给云层单独乘视差系数；HYPERORBIT_CLOUDANCHOR=abs 把锚点改成绝对 tile 空间（base=position）。
        if ((kCloudPar >= 0.0 || kCloudAbs) && d.rel_to == 0 &&
            static_cast<size_t>(d.image_id) < chart.image_names.size() &&
            chart.image_names[static_cast<size_t>(d.image_id)].find("orj_onlycloud") != std::string::npos) {
            const double base_x = kCloudAbs ? d.pos_x : (ax + d.pos_x);
            const double base_y = kCloudAbs ? d.pos_y : (ay + d.pos_y);
            const double npx = (kCloudPar >= 0.0) ? kCloudPar : d.parallax_x / 100.0;
            const double npy = (kCloudPar >= 0.0) ? kCloudPar : d.parallax_y / 100.0;
            rx = cam_x * npx + base_x * (1.0 - npx) + d.parallax_ox * p_lm;
            ry = cam_y * npy + base_y * (1.0 - npy) + d.parallax_oy * p_lm;
        }
        const float eff_rot_deg = d.rot_deg + static_cast<float>(fm.drot_deg);
        const float eff_scale_x = d.scale_x * fm.scale;
        const float eff_scale_y = d.scale_y * fm.scale;
        if (can_early_cull && d.masking_type == 0 && d.rel_to != 1 && d.rel_to != 5 && d.lock_scale == 0 &&
            static_cast<size_t>(d.image_id) < img_dims->size()) {
            const auto [ow, oh] = (*img_dims)[static_cast<size_t>(d.image_id)];
            if (ow > 0 && oh > 0) {
                const double sx_abs = std::abs(static_cast<double>(eff_scale_x) * 0.01 * d.scale_mul);
                const double sy_abs = std::abs(static_cast<double>(eff_scale_y) * 0.01 * d.scale_mul);
                const double tw_px = (d.orig_w > 0.0f && d.orig_h > 0.0f) ? static_cast<double>(d.orig_w) : static_cast<double>(ow);
                const double th_px = (d.orig_w > 0.0f && d.orig_h > 0.0f) ? static_cast<double>(d.orig_h) : static_cast<double>(oh);
                const double hw = (tw_px / static_cast<double>(kDecoPpu)) * 0.5 * sx_abs;
                const double hh = (th_px / static_cast<double>(kDecoPpu)) * 0.5 * sy_abs;
                const double piv_pad = (eff_piv_x != 0.0f || eff_piv_y != 0.0f)
                    ? (std::abs(static_cast<double>(eff_piv_x)) * (1.0 + sx_abs) + std::abs(static_cast<double>(eff_piv_y)) * (1.0 + sy_abs))
                    : 0.0;
                const double rad = hw + hh + piv_pad + 0.5;
                if (std::abs(rx - cam_x) > cam_bound + rad || std::abs(ry - cam_y) > cam_bound + rad) continue;
            }
        }
        float col[4];
        unpack_col(d.color, col);
        if (kDecoTag != nullptr && !d.tag.empty() && d.tag.find(kDecoTag) != std::string_view::npos) {
            std::fprintf(stderr, "[Deco] tag='%s' img=%d vis=%d op=%.1f sc=%.1f,%.1f col=%.3f/%.3f/%.3f/%.3f depth=%d\n",
                         std::string(d.tag).c_str(), d.image_id, static_cast<int>(d.visible),
                         static_cast<double>(d.opacity), static_cast<double>(d.scale_x),
                         static_cast<double>(d.scale_y), static_cast<double>(col[0]),
                         static_cast<double>(col[1]), static_cast<double>(col[2]),
                         static_cast<double>(col[3]), d.depth);
        }
        DecoRenderItem item{};
        item.image_id = d.image_id;
        item.depth = d.depth;
        item.rel_to = d.rel_to;
        item.blend_mode = d.blend_mode;
        // 调试：HYPERORBIT_BMZERO=<子串,...> 贴图名命中则强制按 bl=0（普通 SRC_ALPHA/INV_SRC_ALPHA）绘制。
        // 用途：隔离「可编程混合族（Overlay/SoftLight/Difference/Grab）实现是否整体偏亮」，
        // 不改谱面、不改混合公式，只在绘制项上换一条路径。
        if (kBMZero != nullptr && kBMZero[0] != '\0' && item.blend_mode != 0 &&
            static_cast<size_t>(d.image_id) < chart.image_names.size()) {
            const std::string& znm = chart.image_names[static_cast<size_t>(d.image_id)];
            const std::string zkeys(kBMZero);
            size_t zp = 0;
            bool zhit = false;
            while (zp <= zkeys.size()) {
                size_t zq = zkeys.find(',', zp);
                std::string one = zkeys.substr(zp, (zq == std::string::npos ? zkeys.size() : zq) - zp);
                if (!one.empty() && znm.find(one) != std::string::npos) { zhit = true; break; }
                if (zq == std::string::npos) break;
                zp = zq + 1;
            }
            if (zhit) item.blend_mode = 0;
        }
        item.lock_rot = d.lock_rot;
        item.lock_scale = d.lock_scale;
        item.masking_type = d.masking_type;
        item.use_mask_depth = d.use_mask_depth;
        if (d.use_mask_depth && d.mask_back_depth < d.mask_front_depth) {
            item.mask_front_depth = d.mask_back_depth;
            item.mask_back_depth = d.mask_front_depth;
        } else {
            item.mask_front_depth = d.mask_front_depth;
            item.mask_back_depth = d.mask_back_depth;
        }
        item.x = rx;
        item.y = ry;
        // SRC: scrDecoration.cs:235-237 `childTransform.localPosition = (pivotOffset + croppedPivotOffset) / trueScaleMultiplier`，
        //      父级 `pivotTrans.localScale = scale * camScaleMultiplier`（:302）⇒ 子精灵世界中心 = 锚点 + pivotOffset（砖单位）。
        //      pivotOffset 在父级局部系里（`pivotTrans.rotation` :295-302），所以先随 rot 旋转再叠加。
        // 旧实现 rel_to==0 完全忽略 pivotOffset（SpriteConstants 里根本没这个字段），4_58 的 (3.4,0) 就丢了 ≈122 px。
        // HYPERORBIT_PIVOT: 0=关 1=只加 pivotOffset 2=按源码加 pivotOffset*scale（**默认，已按源码取证**）
        //   -1/-2 = 反号（仅用于确认符号）
        //   源码依据：:235 `localPosition = pivotOffset/trueScale` + :302 `localScale = scale*trueScale`
        //   ⇒ 父级局部系里的世界偏移 = pivotOffset * scale（分量相乘），再随 pivotTrans.rotation 旋转。
        //   实测（172 s flare）：默认 0 时质心 y=437，切 2 后 y=338，原版 340（差 2 px）；
        //   0–170 s 在 84/120/150 s 三处逐字节不变，故可安全设为默认。
        if (kPivotMode != 0.0 && d.rel_to == 0 && (eff_piv_x != 0.0f || eff_piv_y != 0.0f)) {
            const double pr = (static_cast<double>(eff_rot_deg) + (d.lock_rot != 0 ? cam_rot_deg : 0.0)) * 0.017453292519943295;
            const double cs = std::cos(pr), sn = std::sin(pr);
            const bool useScale = (std::abs(kPivotMode) >= 2.0);
            const double sx = useScale ? static_cast<double>(eff_scale_x) / 100.0 : 1.0;
            const double sy = useScale ? static_cast<double>(eff_scale_y) / 100.0 : 1.0;
            const double ox = static_cast<double>(eff_piv_x) * sx * p_lm;
            const double oy = static_cast<double>(eff_piv_y) * sy * p_lm;
            const double sgn = (kPivotMode < 0.0) ? -1.0 : 1.0;
            item.x += static_cast<float>(sgn * (cs * ox - sn * oy));
            item.y += static_cast<float>(sgn * (sn * ox + cs * oy));
        }
        item.pivot_x = eff_piv_x;
        item.pivot_y = eff_piv_y;
        item.orig_w = d.orig_w;
        item.orig_h = d.orig_h;
        item.rot_deg = eff_rot_deg;
        item.scale_x = eff_scale_x / 100.0f * d.scale_mul;
        item.scale_y = eff_scale_y / 100.0f * d.scale_mul;
        // 2026-12-12（6.160）：谱面大量装饰把某一个轴的 scale 写成 0（如 rekam_cloud [1600,0]、
        //   rekam_sine [100000,0]、2rekam_eyes2 [0,400]）。原版帧里这些层**肉眼可见且铺满屏**
        //   （86.5 s Mod probe：rekam_cloud/light_flare2/rekam_1/rekam_2/rekam_sine 全在），
        //   说明 0 轴不是「压成 0 高度」，而是「该轴不缩放」。旧实现把 0 轴当零尺寸直接丢弃，
        //   于是 86.5 s 的背景云/光斑/文字整层消失（我方 mean 2.8 vs 原版 12.2 无 bloom）。
        //   这里把 |scale|<0.0001 的轴改成 1.0（保留符号），HYPERORBIT_DECOZERO=0 可回退旧行为做 A/B。
        {
            bool zero_as_one = kZeroAsOne || tiled_deco;
            if (kHasDecoZ1 && !kZeroAsOne && tiled_deco) zero_as_one = true;
            if (!zero_as_one && !kZeroNameA.empty()) {
                const std::string& nm = chart.image_names[static_cast<size_t>(d.image_id)];
                if (nm.find(kZeroNameA) != std::string::npos) zero_as_one = true;
            }
            if (zero_as_one) {
                if (std::abs(item.scale_x) < 1e-4f) item.scale_x = (item.scale_x < 0.0f) ? -1.0f : 1.0f;
                if (std::abs(item.scale_y) < 1e-4f) item.scale_y = (item.scale_y < 0.0f) ? -1.0f : 1.0f;
            }
        }
        if (kScaleYSX && std::abs(item.scale_y) < 1e-4f && std::abs(item.scale_x) >= 1e-4f) {
            item.scale_y = item.scale_x;
        }
        if (kCloudScale != 1.0f && kCloudScale > 0.0f &&
            static_cast<size_t>(d.image_id) < chart.image_names.size()) {
            const std::string& nm = chart.image_names[static_cast<size_t>(d.image_id)];
            if (nm.find("orj_onlycloud") != std::string::npos) {
                item.scale_x *= kCloudScale;
                item.scale_y *= kCloudScale;
            }
        }
        item.tile_x = d.tile_x;
        item.tile_y = d.tile_y;
        // v15+ 现代 AlphaMask 路径：被遮罩的消费者走 meshRenderer，tile 强制 (1,1)
        // （scrVisualDecoration.cs:161-176: x = y = 1；旧 SpriteMask 路径保留 RepeatX/Y）。
        if (out.mask_modern && (d.masking_type == 2 || d.masking_type == 3)) {
            item.tile_x = 1.0f;
            item.tile_y = 1.0f;
        }
        item.r = col[0];
        item.g = col[1];
        item.b = col[2];
        item.a = col[3] * std::clamp(d.opacity / 100.0f, 0.0f, 1.0f) * fm.opacity;
        // 必须放在 item.a 赋值之后（谱面 opacity/color 在这里才落到 a 上），否则会被覆盖掉。
        if (kCloudAlpha != 1.0f && kCloudAlpha > 0.0f &&
            static_cast<size_t>(d.image_id) < chart.image_names.size()) {
            const std::string& nm = chart.image_names[static_cast<size_t>(d.image_id)];
            if (nm.find("orj_onlycloud") != std::string::npos) item.a *= kCloudAlpha;
        }
        item.seq = cur_seq;
        item.image_smoothing = d.image_smoothing;
        item.tag = d.tag;
        item.mask_target_tag = d.mask_target_tag;

        const bool is_bg_layer = (d.depth >= 0);
        const double kBgAuto = 1.0;
        const double kBgScale = (kBgEnv > 0.0) ? kBgEnv : kBgAuto;
        kbg_dbg = kBgScale;
        if (is_bg_layer && kBgScale > 0.0 && kBgScale != 1.0) {
            item.x = static_cast<float>(cam_x + (item.x - cam_x) / kBgScale);
            item.y = static_cast<float>(cam_y + (item.y - cam_y) / kBgScale);
            item.scale_x = static_cast<float>(item.scale_x / kBgScale);
            item.scale_y = static_cast<float>(item.scale_y / kBgScale);
        }
        if (d.masking_type == 1) {
            out.mask_decos.push_back(item);
        } else {
            // syncFloorDepth：原版 SetDepth 把 spriteRenderer 的 sortingLayer/Order 改成
            // parentFloor.floorRenderer 的值（Floor 层在 Bg 之上、Default 之下）。本渲染器
            // 没有独立 Floor 排序层，warp 到 fg 批次（砖块/行星之后、普通 fg 装饰同批按 depth 排）。
            bool to_bg = (is_bg_layer != kLayerFlip);
            if (static_cast<double>(d.depth) >= kDepthFg) to_bg = false;
            if (d.sync_floor_depth != 0) to_bg = false;
            if (to_bg) out.bg_decos.push_back(item);
            else out.fg_decos.push_back(item);
        }
    }

    if (EngineConfig::get().has("HYPERORBIT_DECOSTAT")) {
        std::fprintf(stderr, "[DStat] total=%d vis=%d op_ok=%d scale_ok=%d enq_bg=%zu enq_fg=%zu text=%zu part=%zu kbg=%.3f half_h=%.3f\n",
                     stat_total, stat_vis, stat_op, stat_scale, out.bg_decos.size(), out.fg_decos.size(),
                     out.text_items.size(), out.particles.size(), kbg_dbg, static_cast<double>(half_h));
    }
    // 同 depth（= 同 sortingLayer + 同 sortingOrder）内的先后。
    // 实测真值（BURN t=38.000 decos）：180.png(seq 0/3/7, Bg/order0) 盖住同位置 90.png(seq 120,
    // Bg/order0)，说明 Unity 在同 order 下是"先创建的在上层" ⇒ 该帧需要 seq 降序绘制。
    // 6.339 转正：Unity 在同 sortingLayer + sortingOrder 下“先创建的在上层”，
    // 因此同 depth 默认按 seq 降序绘制。要退回旧升序做 A/B，显式设
    // HYPERORBIT_DECO_EQDEPTH=asc/0；=bg 只反 Bg 层（本轮用于分离 quick 影响）。
    // 6.339：同 depth 顺序由顶部 eqdepth_rev / eqdepth_bgrev 决定。
    auto cmp_depth = [](const DecoRenderItem& a, const DecoRenderItem& b) {
        if (a.depth != b.depth) return a.depth > b.depth;
        if (eqdepth_rev) return a.seq > b.seq;
        if (eqdepth_bgrev && a.depth >= 0) return a.seq > b.seq;
        return a.seq < b.seq;
    };
    auto radix_sort_items = [&](auto& vec, auto& tmp, auto cmp_fn) {
        const size_t n = vec.size();
        if (n <= 1) return;
        if (n <= 32) {
            std::stable_sort(vec.begin(), vec.end(), cmp_fn);
            return;
        }
        out.sort_keys_tmp.resize(n * 2);
        uint64_t* k0 = out.sort_keys_tmp.data();
        uint64_t* k1 = k0 + n;
        tmp.resize(n);
        uint64_t min_k = UINT64_MAX, max_k = 0;
        for (size_t i = 0; i < n; ++i) {
            const int32_t d = vec[i].depth;
            const int32_t s = vec[i].seq;
            const uint32_t kd = ~static_cast<uint32_t>(static_cast<uint32_t>(d) ^ 0x80000000u);
            const bool rev = eqdepth_rev || (eqdepth_bgrev && d >= 0);
            const uint32_t ks = rev
                ? ~static_cast<uint32_t>(static_cast<uint32_t>(s) ^ 0x80000000u)
                : (static_cast<uint32_t>(s) ^ 0x80000000u);
            const uint64_t key = (static_cast<uint64_t>(kd) << 32) | ks;
            k0[i] = key;
            if (key < min_k) min_k = key;
            if (key > max_k) max_k = key;
        }
        const uint64_t diff_bits = min_k ^ max_k;
        bool in_tmp = false;
        for (int pass = 0; pass < 8; ++pass) {
            const int sh = pass * 8;
            if (((diff_bits >> sh) & 0xFFull) == 0ull) continue;
            uint32_t cnt[256] = {};
            const uint64_t* src_k = in_tmp ? k1 : k0;
            uint64_t* dst_k = in_tmp ? k0 : k1;
            auto* src_v = in_tmp ? tmp.data() : vec.data();
            auto* dst_v = in_tmp ? vec.data() : tmp.data();
            for (size_t i = 0; i < n; ++i) {
                ++cnt[(src_k[i] >> sh) & 0xFFu];
            }
            uint32_t off[256];
            uint32_t acc = 0;
            for (int b = 0; b < 256; ++b) {
                off[b] = acc;
                acc += cnt[b];
            }
            for (size_t i = 0; i < n; ++i) {
                const uint32_t b = static_cast<uint32_t>((src_k[i] >> sh) & 0xFFu);
                const uint32_t pos = off[b]++;
                dst_k[pos] = src_k[i];
                dst_v[pos] = src_v[i];
            }
            in_tmp = !in_tmp;
        }
        if (in_tmp) {
            std::memcpy(vec.data(), tmp.data(), n * sizeof(vec[0]));
        }
    };
    if (frame_depth_dirty) {
        radix_sort_items(out.bg_decos, out.sort_deco_tmp, cmp_depth);
        radix_sort_items(out.fg_decos, out.sort_deco_tmp, cmp_depth);
    }
    std::stable_sort(out.text_items.begin(), out.text_items.end(), [](const TextItem& a, const TextItem& b) {
        if (a.depth != b.depth) return a.depth > b.depth;
        if (eqdepth_rev) return a.seq > b.seq;
        if (eqdepth_bgrev && a.depth >= 0) return a.seq > b.seq;
        return a.seq < b.seq;
    });
    radix_sort_items(out.particles, out.sort_part_tmp, [](const ParticleItem& a, const ParticleItem& b) {
        if (a.depth != b.depth) return a.depth > b.depth;
        if (eqdepth_rev) return a.seq > b.seq;
        if (eqdepth_bgrev && a.depth >= 0) return a.seq > b.seq;
        return a.seq < b.seq;
    });
    std::stable_sort(out.obj_floors.begin(), out.obj_floors.end(), [](const ObjFloorDraw& a, const ObjFloorDraw& b) {
        return a.depth > b.depth;
    });
    std::stable_sort(out.obj_planets.begin(), out.obj_planets.end(), [](const ObjPlanetDraw& a, const ObjPlanetDraw& b) {
        if (a.depth != b.depth) return a.depth > b.depth;
        if (eqdepth_rev) return a.seq > b.seq;
        if (eqdepth_bgrev && a.depth >= 0) return a.seq > b.seq;
        return a.seq < b.seq;
    });
    std::stable_sort(out.obj_bubbles.begin(), out.obj_bubbles.end(), [](const ObjBubbleDraw& a, const ObjBubbleDraw& b) {
        if (a.depth != b.depth) return a.depth > b.depth;
        if (eqdepth_rev) return a.seq > b.seq;
        if (eqdepth_bgrev && a.depth >= 0) return a.seq > b.seq;
        return a.seq < b.seq;
    });

    // 调试：HYPERORBIT_DECODBG=1 打印本帧“大面积不透明”的装饰，用来排查整屏泛白是哪个装饰造成的
    if (EngineConfig::get().decodbg) {
        auto dump = [&](const std::vector<DecoRenderItem>& v, const char* tag) {
            int n = 0;
            for (const auto& it : v) {
                if (n++ > 120) break;
                const char* nm = (it.image_id >= 0 && static_cast<size_t>(it.image_id) < chart.image_names.size())
                                     ? chart.image_names[static_cast<size_t>(it.image_id)].c_str() : "?";
                std::fprintf(stderr, "[Deco] %s img=%d '%s' a=%.3f rgb=%.2f,%.2f,%.2f sc=%.1fx%.1f depth=%d blend=%d tile=%.1fx%.1f pos=%.1f,%.1f\n",
                             tag, it.image_id, nm, it.a, it.r, it.g, it.b, it.scale_x, it.scale_y, it.depth, static_cast<int>(it.blend_mode),
                             it.tile_x, it.tile_y, it.x, it.y);
            }
        };
        dump(out.fg_decos, "FG");
        dump(out.bg_decos, "BG");
    }

    // 调试：HYPERORBIT_DECOFULL=1 把**全部**入队装饰逐条打印（不过滤、不截断），
    // 用于与 Mod 的 decos.txt 做逐条对表（原版有 490 条 enabled=1，我方这次只画了 64 条）。
    if (EngineConfig::get().has("HYPERORBIT_DECOFULL")) {
        auto dump_all = [&](const std::vector<DecoRenderItem>& v, const char* tag) {
            for (const auto& it : v) {
                const char* nm = (it.image_id >= 0 && static_cast<size_t>(it.image_id) < chart.image_names.size())
                                     ? chart.image_names[static_cast<size_t>(it.image_id)].c_str() : "?";
                std::fprintf(stderr, "[DFull] %s seq=%d '%s' a=%.3f rgb=%.2f,%.2f,%.2f sc=%.3f,%.3f rot=%.1f dep=%d pos=%.1f,%.1f\n",
                             tag, it.seq, nm, it.a, it.r, it.g, it.b, it.scale_x, it.scale_y, it.rot_deg,
                             it.depth, it.x, it.y);
            }
        };
        dump_all(out.fg_decos, "DEF");
        dump_all(out.bg_decos, "BG");
    }
}

namespace {
// 一条 MoveTrack tween 的公共合成核（SRC: ffxMoveFloorPlus.cs:98-129）。
//   覆盖语义：同砖后起的那条 Kill(complete:true) 掉前一条，新 tween 的**起点是上一条的目标值**，
//   不是当时的动画值 ⇒ 位移/旋转/缩放都不累加。三处调用（eval_tile_move_at / eval_tile_move_vfx /
//   apply_tile_vfx）共用这一份算术 —— 以前同一段 lerp 抄了三遍，改一处漏两处就会"实现不一致"。
struct TileMoveAcc {
    double tdx = 0.0, tdy = 0.0, trot = 0.0;         // 上一条的目标值（下一条的合成起点）
    float  tsx = 1.0f, tsy = 1.0f, top = 1.0f;
    double  dx = 0.0,  dy = 0.0,  rot = 0.0;         // 当前值
    float   sx = 1.0f,  sy = 1.0f,  op = 1.0f;

    void base(double bdx, double bdy, double brot, float bsx, float bsy, float bop) {
        dx = tdx = bdx; dy = tdy = bdy; rot = trot = brot;
        sx = tsx = bsx; sy = tsy = bsy; op = top = bop;
    }
    void step(float u, uint8_t hdx, uint8_t hdy, uint8_t hrot, uint8_t hsx, uint8_t hsy, uint8_t hop,
              double vdx, double vdy, double vrot, float vsx, float vsy, float vop) {
        if (hdx) { dx = tdx + (vdx - tdx) * u; tdx = vdx; }
        if (hdy) { dy = tdy + (vdy - tdy) * u; tdy = vdy; }
        if (hrot) { rot = trot + (vrot - trot) * u; trot = vrot; }
        if (hsx) { sx = tsx + (vsx - tsx) * u; tsx = vsx; }
        if (hsy) { sy = tsy + (vsy - tsy) * u; tsy = vsy; }
        if (hop) { op = top + (vop - top) * u; top = vop; }
    }
};
}  // namespace

// 6.693：逐砖诊断区间（`HYPERORBIT_TILEPOS` / `HYPERORBIT_TILECOL`，含端点）。
//   环境变量只读一次 —— 原来每砖一次 `std::getenv`（environ 线性扫），真实谱 1917 砖 × 3 处
//   ≈ 0.4 ms，比它要诊断的东西还贵（6.688 的理由，这里只是把样式从函数内静态提到文件内静态，
//   好让发射点（render_tiles.inl）也能复用同一份区间）。
struct TileDiagRange { int lo = 0; int hi = -1; };
struct TileDiagState { TileDiagRange pos{}, col{}; };
static const TileDiagState& tile_diag_state() {
    static const TileDiagState d = [] {
        TileDiagState s{};
        if (const char* v = std::getenv("HYPERORBIT_TILEPOS")) std::sscanf(v, "%d,%d", &s.pos.lo, &s.pos.hi);
        if (const char* v = std::getenv("HYPERORBIT_TILECOL")) std::sscanf(v, "%d,%d", &s.col.lo, &s.col.hi);
        return s;
    }();
    return d;
}
bool tile_diag_pos_hit(int32_t floor) {
    const TileDiagRange& r = tile_diag_state().pos;
    return r.hi >= 0 && floor >= r.lo && floor <= r.hi;
}

TileMoveEval eval_tile_move_at(const Chart& chart, int32_t floor, int64_t t_ns,
                               float init_scale, float init_opacity) {
    TileMoveEval res{0.0, 0.0, 0.0, init_scale, init_opacity, init_scale};
    // SRC: ffxMoveFloorPlus.cs:98-129 —— 目标 = `target.startPos + offset`（**绝对量**，基准永远是路径原位），
    //   每 key 一个 DOTween；后开始的事件先 `Kill(complete: true)` 掉前一个 ⇒ 任一时刻只有"最晚开始"那条在动。
    TileMoveAcc acc;
    acc.base(0.0, 0.0, 0.0, init_scale, init_scale, init_opacity);
    for (const auto& mv : chart.move_track_events) {
        if (mv.t_ns > t_ns) break;
        if (!move_hits_floor(floor, mv.start_floor, mv.end_floor, mv.gap_length)) continue;
        const float t = eval_progress(t_ns - kMoveStartLatencyNs, mv.t_ns, mv.duration_ns, mv.ease);
        acc.step(t, mv.has_dx, mv.has_dy, mv.has_rot, mv.has_scale, mv.has_scale_y, mv.has_opacity,
                 static_cast<double>(mv.dx), static_cast<double>(mv.dy), static_cast<double>(mv.rot_deg),
                 mv.scale, mv.scale_y, mv.opacity);
    }
    res.dx = acc.dx; res.dy = acc.dy; res.drot_deg = acc.rot;
    res.scale = acc.sx; res.scale_y = acc.sy; res.opacity = acc.op;
    return res;
}

TileMoveEval eval_tile_move_vfx(const VfxState& vfx, int32_t floor,
                                float init_scale, float init_opacity) {
    TileMoveEval res{0.0, 0.0, 0.0, init_scale, init_opacity, init_scale};
    if (floor < vfx.move_min_floor || floor > vfx.move_max_floor) return res;
    // settled = 已收尾那批事件的**目标值**（等价于 DOTween Kill(complete:true) 后的落点）
    TileMoveAcc acc;
    acc.base(0.0, 0.0, 0.0, init_scale, init_scale, init_opacity);
    if (vfx.has_settled_tile_moves && floor >= 0 && static_cast<size_t>(floor) < vfx.settled_tile_moves.size()) {
        const auto& s = vfx.settled_tile_moves[static_cast<size_t>(floor)];
        acc.base(s.dx, s.dy, s.drot_deg,
                 s.has_scale ? s.scale : init_scale,
                 s.has_scale_y ? s.scale_y : init_scale,
                 s.has_opacity ? s.opacity : init_opacity);
    }
    for (const auto& mv : vfx.active_moves) {
        if (!move_hits_floor(floor, mv.start_floor, mv.end_floor, mv.gap_length)) continue;
        acc.step(mv.t, mv.has_dx, mv.has_dy, mv.has_rot, mv.has_scale, mv.has_scale_y, mv.has_opacity,
                 static_cast<double>(mv.dx), static_cast<double>(mv.dy), static_cast<double>(mv.rot_deg),
                 mv.scale, mv.scale_y, mv.opacity);
    }
    res.dx = acc.dx; res.dy = acc.dy; res.drot_deg = acc.rot;
    res.scale = acc.sx; res.scale_y = acc.sy; res.opacity = acc.op;
    return res;
}

void apply_tile_vfx(const VfxState& vfx, int32_t floor, double& x, double& y,
                    float& scale, float& opacity, uint32_t& color, uint8_t& style,
                    float* glow_gain_io, bool* recolored_out, float* rot_deg_io,
                    uint32_t* color_seg_io, int64_t dbg_now_ns, float* move_own_w_out,
                    float* scale_y_io, int32_t* tex_index_io, float* tex_scale_io) {
    const bool check_mv = (floor >= vfx.move_min_floor && floor <= vfx.move_max_floor);
    const bool check_rc = (floor >= vfx.recolor_min_floor && floor <= vfx.recolor_max_floor);
    if (!check_mv && !check_rc) {
        // 6.647 的早退打印（只有"无事件砖"才进得来）已移至 6.693：诊断打印改在发射点做，
        //   事件砖与干净砖都能取到数，否则真实谱上 `HYPERORBIT_TILEPOS` 几乎打不出行。
        return;
    }

    if (check_mv) {
        // SRC: ffxMoveFloorPlus.cs:98-148 —— 目标 = startPos + targetPosV3（绝对量），每 key 一个 DOTween；
        //   后来者 `Kill(complete:true)` 掉前一个，新 tween 的起点是上一条的**目标值**（Kill 先补到终点），
        //   不是当时的动画值 ⇒ 同砖多条事件不累加，任一时刻只有最晚开始那条在动。
        //   合成算术与 eval_tile_move_at / eval_tile_move_vfx 共用 TileMoveAcc（见本文件上方）。
        TileMoveAcc acc;
        acc.base(0.0, 0.0, 0.0, scale, scale_y_io ? *scale_y_io : scale, opacity);
        if (vfx.has_settled_tile_moves && floor >= 0 && static_cast<size_t>(floor) < vfx.settled_tile_moves.size()) {
            const auto& s = vfx.settled_tile_moves[static_cast<size_t>(floor)];
            acc.base(s.dx, s.dy, s.drot_deg,
                     s.has_scale ? s.scale : scale,
                     s.has_scale_y ? s.scale_y : (scale_y_io ? *scale_y_io : scale),
                     s.has_opacity ? s.opacity : opacity);
        }
        float own_w = -1.0f;   // 6.554：最晚一条落在本砖上的 MoveTrack ⇒ 1-u
        for (const auto& mv : vfx.active_moves) {
            if (!move_hits_floor(floor, mv.start_floor, mv.end_floor, mv.gap_length)) continue;
            acc.step(mv.t, mv.has_dx, mv.has_dy, mv.has_rot, mv.has_scale, mv.has_scale_y, mv.has_opacity,
                     static_cast<double>(mv.dx), static_cast<double>(mv.dy), static_cast<double>(mv.rot_deg),
                     mv.scale, mv.scale_y, mv.opacity);
            own_w = 1.0f - mv.t;
        }
        scale = acc.sx;
        if (scale_y_io) *scale_y_io = acc.sy;
        opacity = acc.op;
        if (own_w < 0.0f) {
            // 没有在飞的 MoveTrack：若这块砖的移动已结算（跑完且位置就是绝对目标），动画位移同样不该再叠上去
            const bool settled_here = vfx.has_settled_tile_moves && floor >= 0 &&
                static_cast<size_t>(floor) < vfx.settled_tile_moves.size() &&
                vfx.settled_tile_moves[static_cast<size_t>(floor)].has_move;
            own_w = settled_here ? 0.0f : -1.0f;
        }
        if (move_own_w_out) *move_own_w_out = own_w;
        x += acc.dx;
        y += acc.dy;
        if (rot_deg_io) *rot_deg_io += static_cast<float>(acc.rot);
    }

    if (check_rc) {
        // 6.727：原版 ffxRecolorFloorPlus.cs:105-111 在每条 RecolorTrack 起跑时对
        //   TweenType.Color / TweenType.Glow 无条件调用 Kill(complete:true)（探针实锤）：
        //   前序在飞补间立刻跳到其终值，新补间从该终值起跑。
        bool has_col_tween = false;
        uint32_t col_tgt = color;
        bool has_glow_tween = false;
        float glow_tgt = glow_gain_io ? *glow_gain_io : 0.0f;
        for (const auto& rc : vfx.active_recolors) {
        if (!move_hits_floor(floor, rc.start_floor, rc.end_floor, rc.gap_length)) continue;
        if (has_col_tween) {
            color = col_tgt;
            has_col_tween = false;
            if (color_seg_io) *color_seg_io = 0;
            if (recolored_out) *recolored_out = true;
        }
        if (has_glow_tween && glow_gain_io) {
            *glow_gain_io = glow_tgt;
            has_glow_tween = false;
        }
        // Stripes（TrackColorType=1）目标色逐砖不同：原版 `flag = (startOfColorChange - seqID) % 2 == 0`，
        //   flag ? color1 : color2，然后 TweenColor 各自从当前色补间（scrFloor.ColorFloor L1806-1824）。
        const bool rc_stripes = (rc.type == 1);
        const bool rc_use_color = rc.has_color || (rc_stripes && rc.has_color2);
        if (rc.color_seg != 0 && color_seg_io) {
            *color_seg_io = rc.color_seg;
            if (recolored_out) *recolored_out = false;
        } else if (rc.type >= 2) {
            // 6.645：Glow/Blink/Switch/Rainbow/Volume（SRC: scrFloor.cs:1826-1849 置色、
            //   L1244-1288 每帧驱动）。这一类**不用** rc.t：原版不进 TweenColor，
            //   ColorFloor 到位即 `floorRenderer.color = color1`（duration 被忽略），
            //   之后按 `Time.time + specialTimeOffset` 重算（offset 见 L1851-1862）。
            //   走向这里的都是逐砖展开事件（整段的走上面 color_seg 分支）。
            if (color_seg_io) *color_seg_io = 0;
            float c1[4], c2[4], cur[4];
            unpack_col(color, cur);
            unpack_col(rc.has_color ? rc.color : color, c1);
            unpack_col(rc.has_color2 ? rc.color2 : (rc.has_color ? rc.color : color), c2);
            const double ad = (rc.anim_dur > 1e-4f) ? static_cast<double>(rc.anim_dur) : 1.0;
            const double pl = (rc.pulse_len >= 1.0f) ? static_cast<double>(rc.pulse_len) : 1.0;
            const double seq = std::fmod(static_cast<double>(floor), pl);
            double off = 0.0;
            if (rc.pulse == 1)      off = (1.0 - seq / pl) * ad;   // Forward
            else if (rc.pulse == 2) off = (seq / pl) * ad;         // Backward
            const double base_sec = (vfx.wall_time_sec >= 0.0)
                                      ? vfx.wall_time_sec
                                      : static_cast<double>(dbg_now_ns) * 1e-9;
            const double num = base_sec + off;
            float o[4] = {c1[0], c1[1], c1[2], c1[3]};
            switch (rc.type) {
                case 2: {   // Glow：余弦往返
                    const double k = (1.0 - std::cos(2.0 * 3.14159265358979323846 * (num / ad))) * 0.5;
                    for (int i = 0; i < 3; ++i) o[i] = static_cast<float>(c1[i] + (c2[i] - c1[i]) * k);
                    break;
                }
                case 3: {   // Blink：线性锯齿
                    const double k = pos_fmod(num, ad) / ad;
                    for (int i = 0; i < 3; ++i) o[i] = static_cast<float>(c1[i] + (c2[i] - c1[i]) * k);
                    break;
                }
                case 4: {   // Switch：前半 color1 / 后半 color2
                    const bool second = pos_fmod(num, ad) >= ad * 0.5;
                    for (int i = 0; i < 3; ++i) o[i] = second ? c2[i] : c1[i];
                    break;
                }
                case 5: {   // Rainbow：只循环色相；S/V 取 color1，alpha 取当前色
                    float hh = 0.0f, ss = 0.0f, vv = 0.0f;
                    float base[3] = {c1[0], c1[1], c1[2]};
                    rgb_to_hsv(base, hh, ss, vv);
                    float rgb[3] = {o[0], o[1], o[2]};
                    hsv_to_rgb(static_cast<float>(pos_fmod(num / ad, 1.0)), ss, vv, rgb);
                    o[0] = rgb[0]; o[1] = rgb[1]; o[2] = rgb[2];
                    o[3] = cur[3];
                    break;
                }
                default: {  // 6 Volume：vTrackerFloat.output（scrFloor.cs:1273-1286）
                    const float v = std::clamp(vfx.volume_tracker, 0.0f, 1.0f);
                    for (int i = 0; i < 3; ++i) o[i] = c1[i] + (c2[i] - c1[i]) * v;
                    break;
                }
            }
            color = pack_col(o[0], o[1], o[2], o[3]);
            if (recolored_out) *recolored_out = true;
        } else if (rc_use_color) {
            if (color_seg_io) *color_seg_io = 0;
            uint32_t tgt = rc.color;
            if (rc_stripes) {
                const bool c1_side = (((rc.start_floor - floor) % 2) == 0);
                tgt = c1_side ? rc.color : (rc.has_color2 ? rc.color2 : rc.color);
            }
            float c0[4], c1[4];
            unpack_col(color, c0);
            unpack_col(tgt, c1);
            color = pack_col(
                c0[0] + (c1[0] - c0[0]) * rc.t,
                c0[1] + (c1[1] - c0[1]) * rc.t,
                c0[2] + (c1[2] - c0[2]) * rc.t,
                c0[3] + (c1[3] - c0[3]) * rc.t
            );
            col_tgt = tgt;
            has_col_tween = true;
            if (recolored_out) *recolored_out = true;
        }
        if (rc.has_style) {
            style = rc.style;
        }
        if (rc.has_glow && glow_gain_io) {
            float tg = (std::max)(0.0f, rc.glow / 100.0f);
            *glow_gain_io = *glow_gain_io + (tg - *glow_gain_io) * rc.t;
            glow_tgt = tg;
            has_glow_tween = true;
        }
        // 6.699：trackTexture —— 原版 `target.customTexture = texture`（不补间，事件时刻即生效，
        //   之后一直保留）。事件按开始时间顺序推入，后面覆盖前面，和颜色同一语义。
        // 6.709：原版 ffxRecolorFloorPlus.cs:96-100 对 id / scale **各自**判 used（`IsNullOrEmpty`
        //   时 id 不动、但 scale 照写）；本事件的 tex_index==0 表示「不改 id」、tex_scale==0 表示
        //   「不改 scale」（chart_events.cpp 的 resolve 循环按此填）。
        if (rc.has_tex) {
            if (tex_index_io && rc.tex_index > 0) *tex_index_io = rc.tex_index;
            if (tex_scale_io && rc.tex_scale > 0.0f) *tex_scale_io = rc.tex_scale;
        }
    }
    }

    // HYPERORBIT_TILECOL=lo,hi：打印本帧每块砖**施加后**的颜色（8 bit RGB），用于和真值
    //   tiles.csv 的 sr_r/sr_g/sr_b 逐帧对拍 RecolorTrack 的起跑相位（[TilePos] 只带位置/旋转/缩放）。
    if (tile_diag_state().col.hi >= 0 && check_rc && floor >= tile_diag_state().col.lo &&
        floor <= tile_diag_state().col.hi) {
        {
            float c[4];
            unpack_col(color, c);
            float ru = -1.0f; int rhc = -1, rhsty = -1, rseg = -1;
            for (const auto& rc : vfx.active_recolors) {
                if (!move_hits_floor(floor, rc.start_floor, rc.end_floor, rc.gap_length)) continue;
                ru = rc.t; rhc = rc.has_color; rhsty = rc.has_style; rseg = rc.color_seg;
            }
            std::fprintf(stderr, "[TileCol] %d %d %d %d t=%.4f u=%.4f hc=%d hsty=%d seg=%d\n", floor,
                         static_cast<int>(c[0] * 255.0f + 0.5f), static_cast<int>(c[1] * 255.0f + 0.5f),
                         static_cast<int>(c[2] * 255.0f + 0.5f),
                         static_cast<double>(dbg_now_ns) * 1e-9,
                         static_cast<double>(ru), rhc, rhsty, rseg);
        }
    }

    // HYPERORBIT_TILEPOS=lo,hi：打印本帧每块砖**最终施加后**的位置（砖单位）/旋转/缩放，
    //   用于拿真值 tiles.csv（world÷1.5）逐砖对拍。6.645 起不再要求本帧有 MoveTrack 活跃
    //   （原来 `check_mv` 这个附加条件让散开/聚集/Extend 这类动画通道整段没有输出，
    //   探针在本砖既无 MoveTrack 又无 RecolorTrack 时仍会早退，所以只放宽这一道）。
    {
        if (tile_diag_pos_hit(floor)) {
            std::fprintf(stderr, "[TilePos] %d %.4f %.4f rot=%.2f sc=%.3f a=%.3f t=%.4f\n",
                         floor, x, y, rot_deg_io ? static_cast<double>(*rot_deg_io) : 0.0,
                         static_cast<double>(scale), static_cast<double>(opacity),
                         static_cast<double>(dbg_now_ns) * 1e-9);
        }
    }
}

// 6.745：trigger_tag 的「单条动作即时执行」拆出。StartEffectWithOffset（ffxPlusBase.cs:105-114）：tag / 判定槽 /
//   hitbox 触发的效果不是立刻 StartEffect，而是按事件的 degreeOffset 延迟起跑；delay_ns==0 时与旧行为逐字节一致。
//   `continue` 包在 do{…}while(false) 里保持原分支语义。
static void fire_tagged_action(const Chart& chart, const TaggedAction& ta, int64_t t_ns, VfxState& st) {
    do {
        if (ta.kind == TFX_CAMERA) {
            CameraEvent ce{};
            ce.floor = ta.a;
            ce.t_ns = t_ns;
            ce.duration_ns = ta.dur_ns;
            ce.relative_to = static_cast<CamRelativeTo>(ta.i[3]);
            ce.ease = ta.ease;
            ce.has_pos = ta.i[0];
            ce.has_rot = ta.i[1];
            ce.has_zoom = ta.i[2];
            ce.pos_x = static_cast<double>(ta.f[0]);
            ce.pos_y = static_cast<double>(ta.f[1]);
            ce.rot = static_cast<double>(ta.f[2]);
            ce.zoom = static_cast<double>(ta.f[3]);
            st.pending_cam_triggers.push_back(ce);
            continue;
        }
        // 6.737：KillPlayer —— 只置一个待杀标志，真正的失败交给 Flow（autoplay / noFail / 已 Fail 都不杀，
        //   ffxKillPlayer.cs:11）。
        if (ta.kind == TFX_KILL) {
            st.kill_player = true;
            continue;
        }
        // 6.738：三种状态型事件的手动重放 —— 不压 one_shots，改压每帧重铺的 manual_* 通道。
        if (ta.kind == TFX_TEXT) {
            const size_t si = static_cast<size_t>(ta.src);
            if (si < st.set_text_targets.size() && si < chart.set_text_events.size()) {
                const std::string* txt = &chart.set_text_events[si].text;
                for (uint32_t di : st.set_text_targets[si]) {
                    st.manual_text.push_back({di, txt, t_ns});
                }
            }
            continue;
        }
        if (ta.kind == TFX_HUD) {
            st.manual_hud.push_back({ta.src, t_ns});
            continue;
        }
        if (ta.kind == TFX_OBJ) {
            st.manual_objs.push_back({ta.src, t_ns});
            continue;
        }
        if (ta.kind == TFX_MOVE_DECO) {
            st.manual_move_decos.push_back({ta.src, t_ns});
            continue;
        }
        if (ta.kind == TFX_INPUT) {
            st.manual_inputs.push_back({ta.src, t_ns});
            continue;
        }
        // 6.739：SetParticle / EmitParticle 的 tag 重放。原版按 tag 找到 decoration 再重放这一条
        //   （scnGame.cs 的 tag 分派），所以这里按 tag 匹配粒子装饰；补间整体平移到触发时刻。
        if (ta.kind == TFX_PTW) {
            const int32_t si = ta.src;
            if (si < 0 || static_cast<size_t>(si) >= chart.particle_set_events.size()) continue;
            const auto& ev = chart.particle_set_events[static_cast<size_t>(si)];
            const double t_trig = static_cast<double>(t_ns) / 1e9;
            const double shift = t_trig - static_cast<double>(ev.t_ns) / 1e9;
            for (uint32_t di = 0; di < chart.decorations.size(); ++di) {
                const Decoration& dec = chart.decorations[di];
                if (dec.kind != 2 || !deco_tag_matches(dec.tag, ev.tag)) continue;
                auto ex = std::find_if(st.manual_ptwens.begin(), st.manual_ptwens.end(),
                                       [di](const VfxState::ManualPtwRef& r) { return r.di == di; });
                const size_t ex_idx = (ex == st.manual_ptwens.end())
                                          ? st.manual_ptwens.size()
                                          : static_cast<size_t>(ex - st.manual_ptwens.begin());
                VfxState::ManualPtwRef slot{};
                if (ex_idx < st.manual_ptwens.size()) slot = std::move(st.manual_ptwens[ex_idx]);
                slot.di = di;
                slot.twens.reserve(slot.twens.size() + ev.twens.size());
                for (auto tw : ev.twens) {
                    tw.t0 += shift;
                    slot.twens.push_back(tw);
                }
                std::stable_sort(slot.twens.begin(), slot.twens.end(),
                                 [](const ParticleTween& x, const ParticleTween& y) { return x.t0 < y.t0; });
                if (ev.has_mode) slot.modes.push_back({t_trig, ev.mode});
                if (ev.has_shape) {
                    slot.shapes.push_back({t_trig, ev.shape});
                    std::stable_sort(slot.shapes.begin(), slot.shapes.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
                }
                if (ev.has_arcmode) {
                    slot.arcmodes.push_back({t_trig, ev.arc_mode});
                    std::stable_sort(slot.arcmodes.begin(), slot.arcmodes.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
                }
                if (ev.has_lockrot) {
                    slot.lockrots.push_back({t_trig, ev.lock_rot});
                    std::stable_sort(slot.lockrots.begin(), slot.lockrots.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
                }
                if (ev.has_lockscale) {
                    slot.lockscales.push_back({t_trig, ev.lock_scale});
                    std::stable_sort(slot.lockscales.begin(), slot.lockscales.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
                }
                if (ev.has_col) {
                    slot.cols.push_back({t_trig, ev.col_grad});
                    std::stable_sort(slot.cols.begin(), slot.cols.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
                }
                if (ev.has_col_over) {
                    slot.colovers.push_back({t_trig, ev.col_over_grad});
                    std::stable_sort(slot.colovers.begin(), slot.colovers.end(), [](const auto& a, const auto& b) { return a.t < b.t; });
                }
                if (ex_idx < st.manual_ptwens.size()) st.manual_ptwens[ex_idx] = std::move(slot);
                else st.manual_ptwens.push_back(std::move(slot));
            }
            continue;
        }
        if (ta.kind == TFX_PEMIT) {
            const int32_t si = ta.src;
            if (si < 0 || static_cast<size_t>(si) >= chart.particle_emit_events.size()) continue;
            const auto& ev = chart.particle_emit_events[static_cast<size_t>(si)];
            const double t_trig = static_cast<double>(t_ns) / 1e9;
            for (uint32_t di = 0; di < chart.decorations.size(); ++di) {
                const Decoration& dec = chart.decorations[di];
                if (dec.kind != 2 || !deco_tag_matches(dec.tag, ev.tag)) continue;
                st.manual_pbursts.push_back({di, t_trig, ev.count});
            }
            continue;
        }
        if (ta.kind == TFX_BGCOLOR) {
            st.manual_bgs.push_back({ta.src, t_ns});
            continue;
        }
        if (ta.kind == TFX_RECOLOR) {
            st.manual_recolors.push_back({ta.src, t_ns});
            continue;
        }
        if (ta.kind == TFX_FILTER) {
            st.manual_filters.push_back({ta.src, t_ns});
            continue;
        }
        // 6.740：Checkpoint —— 原版 StartEffect 有实质效果（复活 + checkpointNum 前进 + 白闪），
        //   所以 tag 重放要推进检查点序号；"只有更大才生效"的比较留给 main 与 ev_checkpoint。
        if (ta.kind == TFX_CHECKPOINT) {
            const int32_t si = ta.src;
            if (si < 0 || static_cast<size_t>(si) >= chart.checkpoints.size()) continue;
            const auto& cp = chart.checkpoints[static_cast<size_t>(si)];
            int32_t seq = cp.floor + cp.tile_offset;
            if (seq < 0) seq = 0;
            if (chart.tiles.size() >= 2 && seq > static_cast<int32_t>(chart.tiles.size()) - 2)
                seq = static_cast<int32_t>(chart.tiles.size()) - 2;
            if (seq > st.checkpoint_advance) st.checkpoint_advance = seq;
            st.manual_cp_flashes.push_back(t_ns);
            continue;
        }
        // 6.739：PlaySound —— 音频层在 main 里，这里只记录"要播哪条"，不压 one_shots
        if (ta.kind == TFX_SOUND) {
            if (ta.src >= 0) st.manual_sounds.push_back({ta.src, t_ns});
            continue;
        }
        if (ta.kind == TFX_FPS) {            st.has_dyn_fps = true;
            st.dyn_fps_en = (ta.i[0] != 0);
            st.dyn_fps_val = std::max(0.0, static_cast<double>(ta.f[0]));
            ++st.dyn_fps_gen;
            continue;
        }
        VfxState::OneShot o{};
        o.kind = ta.kind;
        o.t0 = t_ns;
        o.t1 = (ta.dur_ns > 0) ? (t_ns + ta.dur_ns) : t_ns;
        for (int i = 0; i < 6; ++i) { o.f[i] = ta.f[i]; o.i[i] = ta.i[i]; }
        o.color = ta.color;
        o.a = ta.a; o.b = ta.b;
        o.gap_length = ta.gap_length;
        o.ease = ta.ease;
        st.one_shots.push_back(o);
    } while (false);
}

void trigger_tag(const Chart& chart, const std::string& tag, int64_t t_ns, VfxState& st) {
    if (tag.empty() || chart.tagged_actions.empty()) return;
    auto lo = std::lower_bound(chart.tagged_actions.begin(), chart.tagged_actions.end(), tag,
                               [](const TaggedAction& a, const std::string& v) { return a.tag < v; });
    for (auto it = lo; it != chart.tagged_actions.end() && it->tag == tag; ++it) {
        if (it->delay_ns > 0) st.delayed.push_back({t_ns + it->delay_ns, *it});
        else fire_tagged_action(chart, *it, t_ns, st);
    }
}

// 6.737：事件里的 tag 串可能是空格分隔的多个 tag（原版 `output11.Split(" ")`），逐个派发。
void trigger_tags(const Chart& chart, const std::string& multi, int64_t t_ns, VfxState& st) {
    size_t p = 0;
    while (p <= multi.size()) {
        size_t sp = multi.find(' ', p);
        if (sp == std::string::npos) sp = multi.size();
        if (sp > p) trigger_tag(chart, multi.substr(p, sp - p), t_ns, st);
        if (sp == multi.size()) break;
        p = sp + 1;
    }
}

// 6.745：不走 StartEffectWithOffset 延迟的 tag 派发（lossTag 用；理由见 vfx.h 声明）。
void trigger_tags_now(const Chart& chart, const std::string& multi, int64_t t_ns, VfxState& st) {
    size_t p = 0;
    while (p <= multi.size()) {
        size_t sp = multi.find(' ', p);
        if (sp == std::string::npos) sp = multi.size();
        if (sp > p) {
            const std::string one = multi.substr(p, sp - p);
            auto lo = std::lower_bound(chart.tagged_actions.begin(), chart.tagged_actions.end(), one,
                                       [](const TaggedAction& a, const std::string& v) { return a.tag < v; });
            for (auto it = lo; it != chart.tagged_actions.end() && it->tag == one; ++it)
                fire_tagged_action(chart, *it, t_ns, st);
        }
        if (sp == multi.size()) break;
        p = sp + 1;
    }
}

// 6.745：SetInputEvent 按键派发 —— 原版 HitInputEvent（scrPlayer.cs:685-688）触发的是该闸门 PrepVfx 时捕获的
//   inputEvents 列表（ffxSetInputEventPlus.cs:26-39：**同砖** + eventTag 的 token 含 targetEventTag 整串），
//   不是全局同 tag 查表；targetEventTag 本身也不按空格拆（`Split(" ").Contains(tag)` 比整串）。
//   捕获的每条效果同样经 StartEffectWithOffset 延迟（scrPlayer.cs:687）。
void trigger_input_event(const Chart& chart, int32_t input_idx, int64_t t_ns, VfxState& st) {
    if (input_idx < 0 || static_cast<size_t>(input_idx) >= chart.input_events.size()) return;
    const InputEv& ie = chart.input_events[static_cast<size_t>(input_idx)];
    if (ie.tag.empty()) return;
    for (const auto& ta : chart.tagged_actions) {
        if (ta.floor != ie.floor) continue;
        bool hit = false;
        size_t p = 0;
        while (true) {
            const size_t sp = ta.tag.find(' ', p);
            const std::string tok = (sp == std::string::npos) ? ta.tag.substr(p) : ta.tag.substr(p, sp - p);
            if (tok == ie.tag) { hit = true; break; }
            if (sp == std::string::npos) break;
            p = sp + 1;
        }
        if (!hit) continue;
        if (ta.delay_ns > 0) st.delayed.push_back({t_ns + ta.delay_ns, ta});
        else fire_tagged_action(chart, ta, t_ns, st);
    }
}

void trigger_hitbox_tags(const Chart& chart, const std::vector<std::string>& hb_tags, int64_t t_ns, VfxState& st) {
    if (hb_tags.empty() || chart.tagged_actions.empty()) return;
    for (const auto& ta : chart.tagged_actions) {
        if (ta.tag.empty()) continue;
        bool hit = false;
        size_t p = 0;
        while (p < ta.tag.size()) {
            while (p < ta.tag.size() && ta.tag[p] == ' ') ++p;
            size_t sp = p;
            while (sp < ta.tag.size() && ta.tag[sp] != ' ') ++sp;
            if (sp > p) {
                const std::string_view tok(ta.tag.data() + p, sp - p);
                for (const auto& ht : hb_tags) {
                    if (tok == ht) { hit = true; break; }
                }
                if (hit) break;
            }
            p = sp;
        }
        if (!hit) continue;
        if (ta.delay_ns > 0) st.delayed.push_back({t_ns + ta.delay_ns, ta});
        else fire_tagged_action(chart, ta, t_ns, st);
    }
}

// 6.745：到点的延迟触发。
void drain_delayed(const Chart& chart, int64_t t_ns, VfxState& st) {
    if (st.delayed.empty()) return;
    bool any = false;
    for (const auto& d : st.delayed) if (d.t0_ns <= t_ns) { any = true; break; }
    if (!any) return;
    std::vector<VfxState::DelayedTrig> ready;
    ready.reserve(st.delayed.size());
    for (const auto& d : st.delayed) if (d.t0_ns <= t_ns) ready.push_back(d);
    st.delayed.erase(std::remove_if(st.delayed.begin(), st.delayed.end(),
                                    [t_ns](const VfxState::DelayedTrig& d) { return d.t0_ns <= t_ns; }),
                     st.delayed.end());
    std::stable_sort(ready.begin(), ready.end(),
                     [](const VfxState::DelayedTrig& a, const VfxState::DelayedTrig& b) { return a.t0_ns < b.t0_ns; });
    for (const auto& d : ready) fire_tagged_action(chart, d.action, d.t0_ns, st);
}

static bool is_none_cond_tag(const std::string& s) {
    static const char* const kNone[] = {"NONE", "无", "無", "AUCUN", "ŽÁDNÝ", "NICHTS"};
    for (const char* n : kNone) {
        if (s == n) return true;
    }
    return false;
}

// 自动播放通道：RDC.auto 时 hitMargin 恒 Auto（scrPlanet.cs:889-905 的 IsPerfect 分支），
//   所以到砖就发 perfect 槽。玩家模式这里只推进游标，发不发由 cond_slot_tag 按判定结果决定。
void dispatch_cond_events(const Chart& chart, int64_t t_ns, VfxState& st, bool autoplay) {
    if (chart.cond_events.empty()) return;
    if (t_ns < st.cond_base_ns) {
        reset_runtime_fx(st);
    }
    if (autoplay && !chart.tiles.empty()) {
        while (st.cond_auto_tile < chart.tiles.size() &&
               chart.tiles[st.cond_auto_tile].t_ns <= t_ns) {
            const size_t k = st.cond_auto_tile;
            const int32_t ci = chart.cond_index_at_floor(static_cast<int32_t>(k));
            if (ci >= 0) st.cond_floor_active = ci;
            if (k >= 1 && st.cond_floor_active >= 0 &&
                static_cast<size_t>(st.cond_floor_active) < chart.cond_events.size()) {
                const auto& ce = chart.cond_events[static_cast<size_t>(st.cond_floor_active)];
                if (!is_none_cond_tag(ce.perfect)) {
                    trigger_cond_tag(chart, ce.floor, ce.perfect, chart.tiles[k].t_ns, st, true);
                }
            }
            ++st.cond_auto_tile;
        }
    }
    while (st.cond_cursor < chart.cond_events.size() && chart.cond_events[st.cond_cursor].t_ns <= t_ns) {
        ++st.cond_cursor;
    }
    st.cond_base_ns = t_ns;
}

int32_t cond_active_floor(const Chart& chart, const VfxState& st) {
    if (st.cond_floor_active < 0 || static_cast<size_t>(st.cond_floor_active) >= chart.cond_events.size())
        return -1;
    return chart.cond_events[static_cast<size_t>(st.cond_floor_active)].floor;
}

void trigger_cond_tag(const Chart& chart, int32_t cond_floor, const std::string& exact_tag,
                      int64_t t_ns, VfxState& st, bool with_offset) {
    if (cond_floor < 0 || is_none_cond_tag(exact_tag) || chart.tagged_actions.empty()) return;
    auto lo = std::lower_bound(chart.tagged_actions.begin(), chart.tagged_actions.end(), exact_tag,
                               [](const TaggedAction& a, const std::string& v) { return a.tag < v; });
    for (auto it = lo; it != chart.tagged_actions.end() && it->tag == exact_tag; ++it) {
        if (it->origin_floor != cond_floor) continue;
        if (with_offset && it->delay_ns > 0) st.delayed.push_back({t_ns + it->delay_ns, *it});
        else fire_tagged_action(chart, *it, t_ns, st);
    }
}

void sync_cond_on_checkpoint(const Chart& chart, int32_t cp_floor, VfxState& st) {
    if (chart.cond_events.empty()) return;
    int32_t active_idx = -1;
    int32_t oncp_idx = -1;
    for (int32_t i = 0; i < static_cast<int32_t>(chart.cond_events.size()); ++i) {
        const auto& ce = chart.cond_events[static_cast<size_t>(i)];
        if (ce.floor <= cp_floor) {
            active_idx = i;
            if (!is_none_cond_tag(ce.oncp)) oncp_idx = i;
        }
    }
    if (active_idx >= 0) {
        st.cond_floor_active = active_idx;
        st.cond_loss_done = 0;
        st.cond_cp_done = 0;
    }
    if (oncp_idx >= 0) {
        const auto& ce = chart.cond_events[static_cast<size_t>(oncp_idx)];
        st.cond_oncp_floor = ce.floor;
        st.cond_oncp_tag = ce.oncp;
        st.cond_oncp_fired.assign(chart.tagged_actions.size(), 0);
    } else {
        st.cond_oncp_floor = -1;
        st.cond_oncp_tag.clear();
        st.cond_oncp_fired.clear();
    }
}

void dispatch_oncp_events(const Chart& chart, int64_t t_ns, VfxState& st) {
    if (st.cond_oncp_floor < 0 || chart.tagged_actions.empty()) return;
    if (st.cond_oncp_fired.size() != chart.tagged_actions.size()) {
        st.cond_oncp_fired.assign(chart.tagged_actions.size(), 0);
    }
    for (size_t i = 0; i < chart.tagged_actions.size(); ++i) {
        if (st.cond_oncp_fired[i]) continue;
        const auto& ta = chart.tagged_actions[i];
        if (ta.origin_floor != st.cond_oncp_floor || ta.tag != st.cond_oncp_tag) continue;
        if (ta.event_t_ns <= t_ns) {
            st.cond_oncp_fired[i] = 1;
            fire_tagged_action(chart, ta, ta.event_t_ns, st);
        }
    }
}

// scrPlanet.cs:904-906 —— 落砖时若该砖 hasConditionalChange 就把 conditionalFloor 换掉；
//   :1417-1426 的死亡/复活路径也是"往前找最近一条"，语义就是"粘住最后踩过的那条"。
// 6.741：条件事件六个判定槽里的"无"哨兵值。真源 RDUtils.cs:25 ——
//   noneTags = { "NONE", "无", "無", "AUCUN", "ŽÁDNÝ", "NICHTS" }（注意是**全大写 NONE**，不是 "None"）；
//   NullIfEmptyConditionalTag（RDUtils.cs:772-779）把它与空串一起归一成 null，随后
//   `?? hitTag / barelyTag / missTag` 回落（scnGame.cs:1000-1005）。
//   lossTag / onCheckpointTag 也**不**走"回落兜底"（:1006-1007 直接 GetString），
//   但 6.744 复查 :1073 的 `!text2.IsNoneConditionalTag() && ...` 是对全部九槽生效的：
//   这两槽写 "NONE"（或缺键→schema 默认 "NONE"）同样不收编、也不派发 ⇒ 下面同样过 none 过滤。

const std::string* cond_slot_tag(const Chart& chart, int32_t floor, int margin, VfxState& st) {
    static const std::string kEmpty;
    if (chart.cond_events.empty()) return nullptr;
    const int32_t idx = chart.cond_index_at_floor(floor);
    if (idx >= 0) {
        st.cond_floor_active = idx;
        st.cond_loss_done = 0;
        st.cond_cp_done = 0;
    }
    if (st.cond_floor_active < 0) return nullptr;
    const size_t ai = static_cast<size_t>(st.cond_floor_active);
    if (ai >= chart.cond_events.size()) return nullptr;
    const ConditionalEv& ce = chart.cond_events[ai];
    // margin → 槽：0 TooEarly / 1 VeryEarly / 2 EarlyPerfect / 3 PerfectMinus / 4 XPerfect /
    //   5 PerfectPlus / 6 LatePerfect / 7 VeryLate / 8 TooLate（ho::judge::margin_of 的编号）
    //   IsPerfect()（XPerfect / PerfectMinus / PerfectPlus）统一走 perfect 槽（scrPlanet.cs:911）。
    const std::string* tag = nullptr;
    switch (margin) {
    case 0: tag = &ce.too_early; break;
    case 1: tag = &ce.very_early; break;
    case 2: tag = &ce.early; break;
    case 3: case 4: case 5: tag = &ce.perfect; break;
    case 6: tag = &ce.late; break;
    case 7: tag = &ce.very_late; break;
    case 8: tag = &ce.too_late; break;
    default: return nullptr;
    }
    if (!tag || is_none_cond_tag(*tag)) return nullptr;
    return tag;
}

const std::string* cond_loss_tag(const Chart& chart, VfxState& st) {
    if (chart.cond_events.empty() || st.cond_floor_active < 0 || st.cond_loss_done) return nullptr;
    const size_t ai = static_cast<size_t>(st.cond_floor_active);
    if (ai >= chart.cond_events.size()) return nullptr;
    st.cond_loss_done = 1;
    const std::string& t = chart.cond_events[ai].loss;
    return is_none_cond_tag(t) ? nullptr : &t;   // 6.744：缺键默认 "NONE" 不算 tag
}

const std::string* cond_checkpoint_tag(const Chart& chart, VfxState& st) {
    if (chart.cond_events.empty() || st.cond_floor_active < 0 || st.cond_cp_done) return nullptr;
    const size_t ai = static_cast<size_t>(st.cond_floor_active);
    if (ai >= chart.cond_events.size()) return nullptr;
    st.cond_cp_done = 1;
    const std::string& t = chart.cond_events[ai].oncp;
    return is_none_cond_tag(t) ? nullptr : &t;   // 6.744：同 loss
}

void reset_runtime_fx(VfxState& st) {
    st.one_shots.clear();
    st.pending_cam_triggers.clear();
    st.delayed.clear();   // 6.745
    st.has_dyn_fps = false;
    st.dyn_fps_en = false;
    st.dyn_fps_val = 0.0;
    st.dyn_fps_gen = 0;
    st.shake_last_t0_ns = LLONG_MIN;
    st.cond_cursor = 0;
    st.cond_base_ns = 0;
    st.cond_floor_active = -1;
    st.cond_loss_done = 0;
    st.cond_cp_done = 0;
    st.cond_auto_tile = 0;
    st.cond_oncp_floor = -1;
    st.cond_oncp_tag.clear();
    st.cond_oncp_fired.clear();
    st.manual_text.clear();
    st.manual_hud.clear();
    st.manual_objs.clear();
    st.manual_move_decos.clear();
    st.manual_inputs.clear();
    st.manual_ptwens.clear();
    st.manual_pbursts.clear();
    st.manual_sounds.clear();
    st.settled_sound_idx = 0;
    st.manual_bgs.clear();
    st.manual_recolors.clear();
    st.manual_filters.clear();
    st.manual_cp_flashes.clear();
    st.settled_move_track_idx = 0;
    st.has_settled_tile_moves = false;
    st.settled_tile_moves.clear();
    st.settled_move_max_pad = 0.0;
    st.settled_move_min_floor = INT32_MAX;
    st.settled_move_max_floor = INT32_MIN;
    st.checkpoint_advance = -1;
    st.hitbox_states.clear();
    st.hitbox_frame = 0;
    st.hitbox_killed = false;
    st.kill_player = false;
}

bool eval_planet_hitboxes(const Chart& chart, int64_t t_ns, double wall_s, bool autoplay,
                          double cam_x, double cam_y, double half_w, double half_h,
                          const double px[3], const double py[3], uint8_t active_mask, uint8_t p0_id,
                          const std::vector<std::pair<uint32_t, uint32_t>>* img_dims, VfxState& st) {
    if (!chart.has_planet_hitboxes && !chart.has_deco_hitboxes) return false;
    const size_t n = st.work_decos.size();
    if (st.hitbox_states.size() != chart.decorations.size()) {
        st.hitbox_states.assign(chart.decorations.size(), VfxState::HitboxState{});
    }
    ++st.hitbox_frame;
    bool killed = false;
    const double rp = 0.2;
    const double deco_ppu = [&] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_DECO_PPU");
        if (s && *s) return std::atof(s);
        const double ts = (chart.settings.tile_size > 1e-4f) ? static_cast<double>(chart.settings.tile_size) : 1.5;
        return 100.0 * ts;
    }();
    struct DecoGeom {
        double rx = 0.0, ry = 0.0, cs = 1.0, sn = 0.0, sx = 1.0, sy = 1.0, bw = 1.0, bh = 1.0, hx = 0.5, hy = 0.5;
        double cx = 0.0, cy = 0.0;
    };
    auto compute_geom = [&](const VfxState::DecoWork& w, const Decoration& d_src, bool use_hitbox_params) -> DecoGeom {
        DecoGeom g{};
        double ax = 0.0, ay = 0.0;
        TileMoveEval fm{};
        if (w.rel_to == 0) {
            const size_t fl = (!chart.tiles.empty())
                ? static_cast<size_t>(std::clamp<int32_t>(w.floor, 0, static_cast<int32_t>(chart.tiles.size() - 1)))
                : 0;
            if (!chart.tiles.empty()) {
                ax = chart.tiles[fl].x;
                ay = chart.tiles[fl].y;
            }
            if (w.stick_to_floor) {
                fm = eval_tile_move_vfx(st, static_cast<int32_t>(fl), chart.tiles[fl].scale, chart.tiles[fl].opacity);
                ax += fm.dx;
                ay += fm.dy;
            }
        } else if (w.rel_to == 3) {
            ax = px[0]; ay = py[0];
        } else if (w.rel_to == 4) {
            ax = px[1]; ay = py[1];
        } else if (w.rel_to == 7) {
            ax = px[2]; ay = py[2];
        }
        const float eff_piv_x = w.pivot_x + w.crop_pivot_x;
        const float eff_piv_y = w.pivot_y + w.crop_pivot_y;
        if (w.rel_to == 1 || w.rel_to == 5) {
            const double aspect_inv = (w.rel_to == 5 && half_w > 1e-9) ? (half_h / half_w) : 1.0;
            const double sx_c = (w.pos_x + eff_piv_x) * aspect_inv / 20.0 + 0.5;
            const double sy_c = (w.pos_y + eff_piv_y) / 20.0 + 0.5;
            g.rx = cam_x + (sx_c - 0.5) * 2.0 * half_w + w.parallax_ox;
            g.ry = cam_y + (sy_c - 0.5) * 2.0 * half_h + w.parallax_oy;
        } else {
            const double pxf = w.parallax_x / 100.0;
            const double pyf = w.parallax_y / 100.0;
            double p_lm = 1.0;
            if (w.lock_scale != 0) {
                const double ortho_orig = half_h * 1.5;
                const double cz = (chart.settings.cam_zoom > 1.0) ? (chart.settings.cam_zoom / 100.0) : 1.0;
                p_lm = ortho_orig * 0.2 / cz;
            }
            g.rx = cam_x * pxf + (ax + w.pos_x) * (1.0 - pxf) + w.parallax_ox * p_lm;
            g.ry = cam_y * pyf + (ay + w.pos_y) * (1.0 - pyf) + w.parallax_oy * p_lm;
        }
        g.bw = 1.0; g.bh = 1.0;
        if (w.orig_w > 0.0f && w.orig_h > 0.0f) {
            g.bw = static_cast<double>(w.orig_w) / deco_ppu;
            g.bh = static_cast<double>(w.orig_h) / deco_ppu;
        } else if (w.image_id >= 0 && img_dims && static_cast<size_t>(w.image_id) < img_dims->size()) {
            const auto [ow, oh] = (*img_dims)[static_cast<size_t>(w.image_id)];
            if (ow > 0 && oh > 0) {
                g.bw = static_cast<double>(ow) / deco_ppu;
                g.bh = static_cast<double>(oh) / deco_ppu;
            }
        }
        g.sx = static_cast<double>(w.scale_x) * static_cast<double>(fm.scale) * 0.01 * static_cast<double>(w.scale_mul);
        g.sy = static_cast<double>(w.scale_y) * static_cast<double>(fm.scale) * 0.01 * static_cast<double>(w.scale_mul);
        const double hrot = use_hitbox_params ? static_cast<double>(d_src.hitbox_rot_deg) : 0.0;
        const double rot_rad = (static_cast<double>(w.rot_deg) + fm.drot_deg + hrot) * (3.14159265358979323846 / 180.0);
        g.cs = std::cos(rot_rad);
        g.sn = std::sin(rot_rad);
        const double hsx = use_hitbox_params ? static_cast<double>(d_src.hitbox_sx) : 1.0;
        const double hsy = use_hitbox_params ? static_cast<double>(d_src.hitbox_sy) : 1.0;
        const double hox = use_hitbox_params ? static_cast<double>(d_src.hitbox_ox) : 0.0;
        const double hoy = use_hitbox_params ? static_cast<double>(d_src.hitbox_oy) : 0.0;
        g.hx = 0.5 * g.bw * hsx * std::abs(g.sx);
        g.hy = 0.5 * g.bh * hsy * std::abs(g.sy);
        g.cx = g.rx + (hox * g.sx) * g.cs - (hoy * g.sy) * g.sn;
        g.cy = g.ry + (hox * g.sx) * g.sn + (hoy * g.sy) * g.cs;
        return g;
    };
    auto obb_overlap = [](const DecoGeom& a, const DecoGeom& b) -> bool {
        const double ax[2] = {a.cs, a.sn};
        const double ay[2] = {-a.sn, a.cs};
        const double bx[2] = {b.cs, b.sn};
        const double by[2] = {-b.sn, b.cs};
        const double dx = b.cx - a.cx;
        const double dy = b.cy - a.cy;
        auto sep = [&](double ux, double uy) -> bool {
            const double dist = std::abs(dx * ux + dy * uy);
            const double ra = a.hx * std::abs(ax[0] * ux + ax[1] * uy) + a.hy * std::abs(ay[0] * ux + ay[1] * uy);
            const double rb = b.hx * std::abs(bx[0] * ux + bx[1] * uy) + b.hy * std::abs(by[0] * ux + by[1] * uy);
            return dist > (ra + rb);
        };
        return !(sep(ax[0], ax[1]) || sep(ay[0], ay[1]) || sep(bx[0], bx[1]) || sep(by[0], by[1]));
    };
    auto point_to_obb_dist = [](double px0, double py0, const DecoGeom& b) -> double {
        const double dx = px0 - b.cx;
        const double dy = py0 - b.cy;
        const double lx = dx * b.cs + dy * b.sn;
        const double ly = -dx * b.sn + dy * b.cs;
        const double qx = std::abs(lx) - b.hx;
        const double qy = std::abs(ly) - b.hy;
        return std::hypot(std::max(qx, 0.0), std::max(qy, 0.0)) + std::min(std::max(qx, qy), 0.0);
    };
    auto deco_tag_hits_list = [](std::string_view deco_tags, const std::vector<std::string>& want) -> bool {
        if (want.empty()) return false;
        if (deco_tags.empty() || deco_tags == "NO TAG") {
            for (const auto& t : want) if (t == "NO TAG") return true;
            return false;
        }
        size_t a = 0;
        while (a < deco_tags.size()) {
            while (a < deco_tags.size() && deco_tags[a] == ' ') ++a;
            size_t b = a;
            while (b < deco_tags.size() && deco_tags[b] != ' ') ++b;
            if (b > a) {
                const std::string_view tok = deco_tags.substr(a, b - a);
                for (const auto& t : want) if (tok == t) return true;
            }
            a = b;
        }
        return false;
    };

    for (size_t si = 0; si < n; ++si) {
        const auto& w = st.work_decos[si];
        if (w.orig_idx >= chart.decorations.size()) continue;
        const Decoration& d_src = chart.decorations[w.orig_idx];
        if (d_src.hitbox_type == 0) continue;
        if (d_src.hitbox_type == 1 && autoplay) continue;
        auto& hs = st.hitbox_states[w.orig_idx];
        if (d_src.hitbox_trigger == 1) {
            if (st.hitbox_frame != hs.last_hit_frame + 1) hs.hit_once = 0;
        } else if (d_src.hitbox_trigger == 2) {
            if (hs.hit_once && (wall_s - hs.last_trigger_s) >= static_cast<double>(d_src.hitbox_repeat_s)) {
                hs.hit_once = 0;
            }
        }
        if (!w.visible || w.opacity <= 0.01f) continue;

        const DecoGeom g = compute_geom(w, d_src, true);
        bool overlap = false;
        if (d_src.hitbox_detect == 0) {
            for (uint8_t p = 0; p < 3; ++p) {
                if ((active_mask & (1u << p)) == 0) continue;
                if (d_src.hitbox_target_planet == 1 && p != p0_id) continue;
                if (d_src.hitbox_target_planet == 2 && p == p0_id) continue;
                const double dx = px[p] - g.rx;
                const double dy = py[p] - g.ry;
                const double lx = dx * g.cs + dy * g.sn - static_cast<double>(d_src.hitbox_ox) * g.sx;
                const double ly = -dx * g.sn + dy * g.cs - static_cast<double>(d_src.hitbox_oy) * g.sy;
                double dist = 1e9;
                if (d_src.hitbox_shape == 1) {
                    const double rad = 0.5 * g.bw * std::hypot(static_cast<double>(d_src.hitbox_sx),
                                                               static_cast<double>(d_src.hitbox_sy)) *
                                       std::max(std::abs(g.sx), std::abs(g.sy));
                    dist = std::hypot(lx, ly) - rad;
                } else if (d_src.hitbox_shape == 2) {
                    const double r_cap = std::min(g.hx, g.hy);
                    const double seg = std::max(0.0, std::max(g.hx, g.hy) - r_cap);
                    const double cx_p = (g.hx >= g.hy) ? std::clamp(lx, -seg, seg) : 0.0;
                    const double cy_p = (g.hy > g.hx) ? std::clamp(ly, -seg, seg) : 0.0;
                    dist = std::hypot(lx - cx_p, ly - cy_p) - r_cap;
                } else {
                    const double qx = std::abs(lx) - g.hx;
                    const double qy = std::abs(ly) - g.hy;
                    dist = std::hypot(std::max(qx, 0.0), std::max(qy, 0.0)) + std::min(std::max(qx, qy), 0.0);
                }
                if (dist <= rp) { overlap = true; break; }
            }
        } else {
            for (size_t sj = 0; sj < n; ++sj) {
                if (sj == si) continue;
                const auto& w2 = st.work_decos[sj];
                if (!w2.visible || w2.opacity <= 0.01f) continue;
                if (w2.orig_idx >= chart.decorations.size()) continue;
                const Decoration& d_dst = chart.decorations[w2.orig_idx];
                if (!deco_tag_hits_list(d_dst.tag, d_src.hitbox_deco_tags)) continue;
                const DecoGeom g2 = compute_geom(w2, d_dst, d_dst.hitbox_type != 0);
                if (d_src.hitbox_shape == 1) {
                    const double rad = 0.5 * g.bw * std::hypot(static_cast<double>(d_src.hitbox_sx),
                                                               static_cast<double>(d_src.hitbox_sy)) *
                                       std::max(std::abs(g.sx), std::abs(g.sy));
                    if (point_to_obb_dist(g.cx, g.cy, g2) <= rad) { overlap = true; break; }
                } else {
                    if (obb_overlap(g, g2)) { overlap = true; break; }
                }
            }
        }
        if (overlap) {
            hs.last_hit_frame = st.hitbox_frame;
            if (!hs.hit_once) {
                hs.hit_once = 1;
                hs.last_trigger_s = wall_s;
                if (d_src.hitbox_type == 1) {
                    if (!autoplay) { st.hitbox_killed = true; killed = true; }
                } else if (d_src.hitbox_type == 2) {
                    trigger_hitbox_tags(chart, d_src.hitbox_event_tags, t_ns, st);
                }
            }
        }
    }
    return killed;
}

static void eval_filters_from_list(const std::vector<FilterEvent>& events, int64_t t_ns,
                                   int target_plane, VfxState& out, bool legacy_tween) {
    // 6.559：84 个滤镜的求值体已按滤镜切到 src\filters\<FilterType>.cpp，
    //   骨架（初始化 / 事件循环 / 收尾）在 src\filters\eval.cpp。
    ho::filters::eval_all(events, t_ns, target_plane, out, legacy_tween);
}

static void eval_filters_for_plane(const Chart& chart, int64_t t_ns, uint8_t target_plane, VfxState& out,
                                   const std::vector<VfxState::ManualFilterRef>* manual) {
    if (!manual || manual->empty()) {
        eval_filters_from_list(chart.filter_events, t_ns, static_cast<int>(target_plane), out,
                               chart.settings.legacy_tween);
        return;
    }
    std::vector<FilterEvent> merged;
    merged.reserve(chart.filter_events.size() + manual->size());
    for (const auto& fe : chart.filter_events) {
        if (fe.t_ns > t_ns) break;
        if (fe.plane == target_plane) merged.push_back(fe);
    }
    for (const auto& mf : *manual) {
        if (mf.src < 0 || static_cast<size_t>(mf.src) >= chart.manual_filter_events.size()) continue;
        if (mf.t0_ns > t_ns) continue;
        const auto& mfe = chart.manual_filter_events[static_cast<size_t>(mf.src)];
        if (mfe.target_type != 0 || mfe.ev.plane != target_plane) continue;
        FilterEvent fe = mfe.ev;
        fe.t_ns = mf.t0_ns;
        merged.push_back(fe);
    }
    std::stable_sort(merged.begin(), merged.end(),
                     [](const FilterEvent& a, const FilterEvent& b) { return a.t_ns < b.t_ns; });
    eval_filters_from_list(merged, t_ns, static_cast<int>(target_plane), out, chart.settings.legacy_tween);
}

void eval_bg_filters(const Chart& chart, int64_t t_ns, VfxState& out,
                     const std::vector<VfxState::ManualFilterRef>* manual) {
    out = VfxState{};
    eval_filters_for_plane(chart, t_ns, 0, out, manual);
}

static bool deco_tag_matches(std::string_view deco_tags, std::string_view ev_tags) {
    if (deco_tags.empty() || ev_tags.empty()) return false;
    if (deco_tags == "NO TAG" || ev_tags == "NO TAG") return deco_tags == ev_tags;
    size_t i = 0;
    while (i < ev_tags.size()) {
        while (i < ev_tags.size() && ev_tags[i] == ' ') ++i;
        size_t j = i;
        while (j < ev_tags.size() && ev_tags[j] != ' ') ++j;
        if (j > i) {
            std::string_view tok = ev_tags.substr(i, j - i);
            size_t a = 0;
            while (a < deco_tags.size()) {
                while (a < deco_tags.size() && deco_tags[a] == ' ') ++a;
                size_t b = a;
                while (b < deco_tags.size() && deco_tags[b] != ' ') ++b;
                if (b > a && deco_tags.substr(a, b - a) == tok) return true;
                a = b;
            }
        }
        i = j;
    }
    return false;
}

void eval_deco_filters(const Chart& chart, int64_t t_ns, VfxState& vfx,
                       std::vector<VfxState>& out_states) {
    out_states.clear();
    if (chart.deco_filter_events.empty() && vfx.manual_filters.empty()) return;
    bool any_due = false;
    for (const auto& dfe : chart.deco_filter_events) {
        if (dfe.ev.t_ns <= t_ns) { any_due = true; break; }
    }
    if (!any_due) {
        for (const auto& mf : vfx.manual_filters) {
            if (mf.src >= 0 && static_cast<size_t>(mf.src) < chart.manual_filter_events.size() &&
                chart.manual_filter_events[static_cast<size_t>(mf.src)].target_type == 1 &&
                mf.t0_ns <= t_ns) {
                any_due = true;
                break;
            }
        }
    }
    if (!any_due) return;

    std::unordered_map<std::string_view, int32_t> tag_cache;
    std::vector<FilterEvent> matched;
    auto process_list = [&](std::vector<DecoRenderItem>& list) {
        for (DecoRenderItem& d : list) {
            d.deco_filter_idx = -1;
            if (d.tag.empty()) continue;
            auto it = tag_cache.find(d.tag);
            if (it != tag_cache.end()) {
                d.deco_filter_idx = (it->second >= 0) ? it->second : -1;
                continue;
            }
            matched.clear();
            for (const auto& dfe : chart.deco_filter_events) {
                if (dfe.ev.t_ns > t_ns) break;
                if (deco_tag_matches(d.tag, dfe.tag)) matched.push_back(dfe.ev);
            }
            if (!vfx.manual_filters.empty()) {
                const bool had_tl = !matched.empty();
                bool added_man = false;
                for (const auto& mf : vfx.manual_filters) {
                    if (mf.src < 0 || static_cast<size_t>(mf.src) >= chart.manual_filter_events.size()) continue;
                    if (mf.t0_ns > t_ns) continue;
                    const auto& mfe = chart.manual_filter_events[static_cast<size_t>(mf.src)];
                    if (mfe.target_type != 1) continue;
                    if (deco_tag_matches(d.tag, mfe.deco_tag)) {
                        FilterEvent fe = mfe.ev;
                        fe.t_ns = mf.t0_ns;
                        matched.push_back(fe);
                        added_man = true;
                    }
                }
                if (had_tl && added_man) {
                    std::stable_sort(matched.begin(), matched.end(),
                                     [](const FilterEvent& a, const FilterEvent& b) { return a.t_ns < b.t_ns; });
                }
            }
            int32_t res = -2;
            if (!matched.empty()) {
                VfxState st{};
                eval_filters_from_list(matched, t_ns, -1, st, chart.settings.legacy_tween);
                if (has_active_filters(st)) {
                    res = static_cast<int32_t>(out_states.size());
                    out_states.push_back(std::move(st));
                }
            }
            tag_cache.emplace(d.tag, res);
            d.deco_filter_idx = (res >= 0) ? res : -1;
        }
    };
    process_list(vfx.bg_decos);
    process_list(vfx.fg_decos);
}

bool has_active_filters(const VfxState& v) {
    if (v.chroma_on || v.arcade_on || v.ws_v_on || v.sharpen_on || v.comp_on ||
        v.neon_on || v.led_on || v.bliz_on || v.rain_on || v.static_on ||
        v.vhs_on || v.glitch_on || v.eq_on || v.sc_on || v.edge_edge_on ||
        v.cs_on || v.rgbc_on || v.er_on || v.diss_on || v.fc_on || v.eg_on ||
        v.lw_on || v.funk_on || v.e80_on || v.mars_on || v.bcs_on ||
        v.cbright_on || v.cbleach_on || v.edge_on || v.edge_fade > 0.0001f ||
        v.tvold_on || v.tvrgb_on || v.lap_on || v.lap_fade > 0.0001f ||
        v.gb_on || v.toon_on || v.comics_on || v.dlines_on || v.fxgrid_on ||
        v.fxscan_on || v.thr_on || v.cargb_on || v.rgbmul_on || v.mirror_on ||
        v.dc_on || v.yuv_on || v.hsv_on || v.heat_on || v.fcp_on || v.bf_on ||
        v.lens_on || v.spot_on || v.tvflip_on || v.flush_on || v.dotc_on ||
        v.fly_on || v.zebra_on || v.vig_on || v.vigh_on || v.tun_on ||
        v.np_on || v.cnoise_on || v.cdith_on || v.bnoise_on || v.tar_on ||
        v.ctv_on || v.tvd_on || v.tvq_on || v.dd2_on || v.dfg_on || v.tvh_on ||
        v.dd_on || v.gl2_on || v.tvnoise_on || v.glow_color_on || v.glow_on ||
        v.bh_on || v.om2_on || v.gtherma_on || v.gneon_on || v.g2_on) {
        return true;
    }
    if (std::fabs(v.radial_blur) > 0.0001f || std::fabs(v.radial16_blur) > 0.0001f) return true;
    if (v.blur_movie > 0.5f && v.blur_radius > 0.0f) return true;
    for (size_t fi = 0; fi < static_cast<size_t>(FilterType::Count); ++fi) {
        float neutral = 0.0f;
        if (fi == static_cast<size_t>(FilterType::Fisheye)) neutral = 0.5f;
        else if (fi == static_cast<size_t>(FilterType::Waves)) neutral = -1.0f;
        else if (fi == static_cast<size_t>(FilterType::LightWater)) neutral = -1.0f;
        if (v.filter_val[fi] != neutral) return true;
    }
    for (size_t g = 0; g < VfxState::kGenFilterCap; ++g) {
        if (v.gen[g].on) return true;
    }
    return false;
}
