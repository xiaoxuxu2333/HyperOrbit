#include "vfx.h"
#include "config.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include <unordered_map>

namespace {

inline void unpack_col(uint32_t abgr, float out[4]) {
    out[0] = ((abgr >> 0) & 0xFF) / 255.0f;
    out[1] = ((abgr >> 8) & 0xFF) / 255.0f;
    out[2] = ((abgr >> 16) & 0xFF) / 255.0f;
    out[3] = ((abgr >> 24) & 0xFF) / 255.0f;
}

inline uint32_t pack_col(float r, float g, float b, float a) {
    auto cl = [](float v) -> uint32_t {
        int iv = static_cast<int>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
        return static_cast<uint32_t>(iv);
    };
    return (cl(a) << 24) | (cl(b) << 16) | (cl(g) << 8) | cl(r);
}

// 6.547：MoveTrack 的 DOTween 不是从 startTime 那一帧就开跑——原版在 startTime 之后的第一个
//   Update 才 ApplyEvent（平均晚 0.5 帧），DOTween 又从再下一帧起才第一次 tick（再晚 1 帧），
//   合计 ≈ +1.5 帧 = 0.025 s @60fps。反解证据（tiles.csv 的 scale 曲线，InCubic，dur=0.6316）：
//   1483~1487 五块砖同一帧的 u 比我们慢 0.021/0.030/0.021/0.033/0.029 s（mean 0.027）。
//   只作用于 MoveTrack；其它轨道效果（Recolor 等）是否同样延迟未验（台账 6.547 §5）。
inline constexpr int64_t kMoveStartLatencyNs = 25000000;

inline float eval_progress(int64_t t_ns, int64_t start_ns, int64_t dur_ns, EaseType ease) {
    if (t_ns <= start_ns) return 0.0f;
    if (dur_ns <= 0) return 1.0f;
    double raw = std::clamp(static_cast<double>(t_ns - start_ns) / static_cast<double>(dur_ns), 0.0, 1.0);
    return static_cast<float>(eval_ease(ease, raw));
}

inline bool move_hits_floor(int32_t floor, int32_t start_floor, int32_t end_floor, int32_t gap_length) {
    if (floor < start_floor || floor > end_floor) return false;
    if (gap_length > 0 && ((floor - start_floor) % (1 + gap_length)) != 0) return false;
    return true;
}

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

} // namespace

static void eval_filters_for_plane(const Chart& chart, int64_t t_ns, uint8_t target_plane, VfxState& out);

void eval_vfx(const Chart& chart, int64_t t_ns, size_t vis_start, size_t vis_end,
              double cam_x, double cam_y, double half_w, double half_h, VfxState& out,
              double red_x, double red_y, double blue_x, double blue_y,
              const std::vector<std::pair<uint32_t, uint32_t>>* img_dims) {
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
    if (!chart.bg_color_events.empty()) {
        for (const auto& ev : chart.bg_color_events) {
            if (ev.t_ns > t_ns) break;
            unpack_col(ev.color, out.bg_color);
            if (ev.flags & 1u) {
                if (ev.image_id >= 0) {
                    out.bg_img_id = ev.image_id;
                    unpack_col(ev.image_color, out.bg_img_color);
                    out.bg_img_lock_rot = ev.bg_lock_rot;
                    out.bg_img_mode = ev.bg_display_mode;
                    out.bg_img_scaling = ev.bg_scaling;
                    out.bg_img_loop = ev.bg_loop;
                } else {
                    out.bg_img_id = -1;
                }
            }
        }
        has_bg_img = out.bg_img_id >= 0;
    }
    const bool has_bg_vid = !chart.settings.bg_video.empty();
    const bool any_default_part = chart.settings.bg_default_tile || (chart.settings.bg_default_shape_type != 2);
    out.default_bg_visible = !has_bg_img && !has_bg_vid && chart.settings.bg_show_default_if_no_image && any_default_part;

    // Flash (Foreground and Background planes)
    out.bg_flash[0] = out.bg_flash[1] = out.bg_flash[2] = out.bg_flash[3] = 0.0f;
    out.fg_flash[0] = out.fg_flash[1] = out.fg_flash[2] = out.fg_flash[3] = 0.0f;
    for (const auto& fl : chart.flash_events) {
        if (fl.t_ns > t_ns) break;
        float u = eval_progress(t_ns, fl.t_ns, fl.duration_ns, fl.ease);
        float sc[4], ec[4];
        unpack_col(fl.start_color, sc);
        unpack_col(fl.end_color, ec);
        float sa = fl.start_opacity;
        float ea = fl.end_opacity;
        float r = sc[0] + (ec[0] - sc[0]) * u;
        float g = sc[1] + (ec[1] - sc[1]) * u;
        float b = sc[2] + (ec[2] - sc[2]) * u;
        float a = std::clamp(sa + (ea - sa) * u, 0.0f, 1.0f);
        float* dst = (fl.plane == 0) ? out.bg_flash : out.fg_flash;
        dst[0] = r; dst[1] = g; dst[2] = b; dst[3] = a;
        if (EngineConfig::get().decodbg) {
            std::fprintf(stderr, "[Flash] t=%.3f dur=%.3f plane=%d sc=%08X ec=%08X op=%.2f->%.2f u=%.3f a=%.3f\n",
                         static_cast<double>(fl.t_ns) / 1e9, static_cast<double>(fl.duration_ns) / 1e9,
                         static_cast<int>(fl.plane), fl.start_color, fl.end_color,
                         static_cast<double>(fl.start_opacity), static_cast<double>(fl.end_opacity),
                         static_cast<double>(u), static_cast<double>(a));
        }
    }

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
    out.shake_dx = 0.0;
    out.shake_dy = 0.0;
    if (t_ns < out.prev_eval_t_ns || out.cached_chart != &chart) out.settled_shake_idx = 0;
    while (out.settled_shake_idx < chart.shake_events.size()) {
        const auto& sh = chart.shake_events[out.settled_shake_idx];
        if (sh.t_ns > t_ns || sh.t_ns + std::max<int64_t>(0, sh.duration_ns) >= t_ns) break;
        ++out.settled_shake_idx;
    }
    double sec = static_cast<double>(t_ns) / 1e9;
    for (size_t si = out.settled_shake_idx; si < chart.shake_events.size(); ++si) {
        const auto& sh = chart.shake_events[si];
        if (sh.t_ns > t_ns) break;
        if (sh.duration_ns <= 0 || t_ns > sh.t_ns + sh.duration_ns) continue;
        double u = std::clamp(static_cast<double>(t_ns - sh.t_ns) / static_cast<double>(sh.duration_ns), 0.0, 1.0);
        double env = sh.fade_out ? (1.0 - eval_ease(sh.ease, u)) : 1.0;
        double amp = (sh.strength / 100.0) * 0.45 * env;
        double freq = 45.0 + std::clamp(static_cast<double>(sh.intensity), 0.0, 200.0) * 0.6;
        out.shake_dx += std::sin(sec * freq * 6.2831853 + 0.7) * amp;
        out.shake_dy += std::cos(sec * freq * 5.7182818 + 1.9) * amp;
    }

    // Bloom
    out.bloom_intensity = 0.0f;
    out.bloom_threshold = 0.5f;
    out.bloom_color[0] = out.bloom_color[1] = out.bloom_color[2] = 1.0f;
    for (const auto& bl : chart.bloom_events) {
        if (bl.t_ns > t_ns) break;
        if (!bl.enabled) {
            out.bloom_intensity = 0.0f;
            continue;
        }
        float u = eval_progress(t_ns, bl.t_ns, bl.duration_ns, bl.ease);
        // ffxBloomPlus.cs:58-59 —— threshold = GetFloat("threshold")/100、intensity = GetFloat("intensity")/100，
        // 两者都**不截断**，直接写进 VideoBloom.Threshold / MasterAmount（DOTween 原值）。
        // 谱面里 Bloom(777) 就是 7.77；旧代码把 intensity 硬钳在 4.0，导致 84 s 的红泛光只有原版一半。
        float target_i = std::max(0.0f, bl.intensity / 100.0f);
        float target_t = std::max(0.0f, bl.threshold / 100.0f);
        float bc[4];
        unpack_col(bl.color, bc);
        out.bloom_intensity = out.bloom_intensity + (target_i - out.bloom_intensity) * u;
        out.bloom_threshold = out.bloom_threshold + (target_t - out.bloom_threshold) * u;
        out.bloom_color[0] = out.bloom_color[0] + (bc[0] - out.bloom_color[0]) * u;
        out.bloom_color[1] = out.bloom_color[1] + (bc[1] - out.bloom_color[1]) * u;
        out.bloom_color[2] = out.bloom_color[2] + (bc[2] - out.bloom_color[2]) * u;
    }

    // ScalePlanets
    out.planet_scale[0] = out.planet_scale[1] = out.planet_scale[2] = 1.0f;
    for (const auto& sp : chart.scale_planet_events) {
        if (sp.t_ns > t_ns) break;
        float u = eval_progress(t_ns, sp.t_ns, sp.duration_ns, sp.ease);
        float target = std::clamp(sp.scale, 0.05f, 8.0f);
        if (sp.target == 0 || sp.target == 1) out.planet_scale[0] += (target - out.planet_scale[0]) * u;
        if (sp.target == 0 || sp.target == 2) out.planet_scale[1] += (target - out.planet_scale[1]) * u;
        if (sp.target == 0 || sp.target == 3) out.planet_scale[2] += (target - out.planet_scale[2]) * u;
    }

    // ScaleRadius
    out.orbit_radius = 1.0f;
    if (!chart.scale_radius_events.empty()) {
        auto it = std::upper_bound(chart.scale_radius_events.begin(), chart.scale_radius_events.end(), t_ns,
                                   [](int64_t t, const auto& e) { return t < e.t_ns; });
        if (it != chart.scale_radius_events.begin()) out.orbit_radius = std::clamp((it - 1)->scale, 0.05f, 10.0f);
    }

    eval_filters_for_plane(chart, t_ns, 1, out);

    // ScreenTile
    out.screen_tile_x = 1.0f;
    out.screen_tile_y = 1.0f;
    for (const auto& st : chart.screen_tile_events) {
        if (st.t_ns > t_ns) break;
        float u = eval_progress(t_ns, st.t_ns, st.duration_ns, st.ease);
        out.screen_tile_x += (st.tile_x - out.screen_tile_x) * u;
        out.screen_tile_y += (st.tile_y - out.screen_tile_y) * u;
    }

    // HallOfMirrors
    out.hall_of_mirrors = false;
    for (const auto& hm : chart.hall_of_mirrors_events) {
        if (hm.t_ns > t_ns) break;
        out.hall_of_mirrors = (hm.enabled != 0);
    }

    // ---- 2.9：ScreenScroll（屏幕空间 UV 偏移 = 速度的时间积分） ----
    out.scroll_x = 0.0f;
    out.scroll_y = 0.0f;
    {
        for (size_t i = 0; i < chart.scroll_events.size(); ++i) {
            const auto& se = chart.scroll_events[i];
            if (se.t_ns > t_ns) break;
            if (se.x == 0.0f && se.y == 0.0f) {
                out.scroll_x = 0.0f;
                out.scroll_y = 0.0f;
                continue;
            }
            int64_t seg_end = (i + 1 < chart.scroll_events.size()) ? chart.scroll_events[i + 1].t_ns : t_ns;
            seg_end = std::min(seg_end, t_ns);
            double dt = static_cast<double>(seg_end - se.t_ns) / 1e9;
            if (dt > 0.0) {
                out.scroll_x += se.x * static_cast<float>(dt);
                out.scroll_y += se.y * static_cast<float>(dt);
            }
        }
    }

    // ---- HORB0077：SetPlanetRotation 不再走这里 ----
    // 旧实现把事件当成"行星朝向角覆盖/累加"（读 rotation / relativeToPrev），但原版该事件
    // 只有 ease / easeParts / easePartBehavior，语义是"行星沿砖行进的位移比例缓动"
    // （scrPlanet.cs:460 scrMisc.EasedAngle），已改由 Tile::planet_ease* 在 eval_autoplay 里消费。
    out.planet_rot_deg = 0.0f;

    // ---- 2.9：Checkpoint 闪白（原版 scrCheckpoint 0.3 白闪，0.4s 衰减） ----
    out.extra_flash[0] = out.extra_flash[1] = out.extra_flash[2] = out.extra_flash[3] = 0.0f;
    for (const auto& cp : chart.checkpoints) {
        if (cp.t_ns > t_ns) break;
        double dt = static_cast<double>(t_ns - cp.t_ns) / 1e9;
        if (dt < 0.4) {
            float a = static_cast<float>(0.3 * (1.0 - dt / 0.4));
            out.extra_flash[0] = 1.0f; out.extra_flash[1] = 1.0f;
            out.extra_flash[2] = 1.0f; out.extra_flash[3] = a;
        }
    }
    // 通关终点门白闪（SRC: scrController.cs:1927 OnLandOnPortal -> scrFlash.Flash(Color.white.WithAlpha(0.4f)), 0.4s 线性衰减）
    if (!EngineConfig::get().noflash && chart.total_duration_ns > 0 && t_ns >= chart.total_duration_ns) {
        double dt = static_cast<double>(t_ns - chart.total_duration_ns) / 1e9;
        if (dt >= 0.0 && dt < 0.4) {
            float a = static_cast<float>(0.4 * (1.0 - dt / 0.4));
            if (a > out.extra_flash[3]) {
                out.extra_flash[0] = 1.0f;
                out.extra_flash[1] = 1.0f;
                out.extra_flash[2] = 1.0f;
                out.extra_flash[3] = a;
            }
        }
    }

    // MoveTrack / RecolorTrack：先清空，静态事件和一次性 tag 事件都往里加
    out.active_moves.clear();
    out.active_recolors.clear();
    int32_t vs = static_cast<int32_t>(vis_start);
    int32_t ve = static_cast<int32_t>(vis_end);

    // ---- 2.9：tag 触发的一次性效果（SetConditionalEvents / SetInputEvent） ----
    out.cam_dx = 0.0f;
    out.cam_dy = 0.0f;
    if (!out.one_shots.empty()) {
        out.one_shots.erase(std::remove_if(out.one_shots.begin(), out.one_shots.end(),
                                           [&](const VfxState::OneShot& o) {
                                               if (o.kind == TFX_SHAKE) return t_ns > o.t1;
                                               if (o.kind == TFX_FLASH && o.f[1] <= 0.001f) return o.t1 + 5000000000LL < t_ns;
                                               return false;
                                           }),
                            out.one_shots.end());
    }
    for (const auto& o : out.one_shots) {
        if (t_ns < o.t0) continue;
        float u = eval_progress(t_ns, o.t0, o.t1 - o.t0, o.ease);
        float prog = (o.t1 <= o.t0) ? 1.0f : u;
        switch (o.kind) {
        case TFX_FLASH: {
            float sc[4], ec[4];
            unpack_col(o.color, sc);
            ec[0] = static_cast<float>(((o.a >> 0) & 0xFF)) / 255.0f;
            ec[1] = static_cast<float>(((o.a >> 8) & 0xFF)) / 255.0f;
            ec[2] = static_cast<float>(((o.a >> 16) & 0xFF)) / 255.0f;
            ec[3] = static_cast<float>(((static_cast<uint32_t>(o.a) >> 24) & 0xFF)) / 255.0f;
            float r = sc[0] + (ec[0] - sc[0]) * prog;
            float g = sc[1] + (ec[1] - sc[1]) * prog;
            float b = sc[2] + (ec[2] - sc[2]) * prog;
            float a = std::clamp(o.f[0] + (o.f[1] - o.f[0]) * prog, 0.0f, 1.0f);
            float* dst = (o.i[0] == 0) ? out.bg_flash : out.fg_flash;
            dst[0] = r; dst[1] = g; dst[2] = b; dst[3] = a;
            break;
        }
        case TFX_SHAKE:
            if (o.t1 > o.t0 && t_ns <= o.t1) {
                double raw_u = std::clamp(static_cast<double>(t_ns - o.t0) / static_cast<double>(o.t1 - o.t0), 0.0, 1.0);
                double env = o.i[0] ? (1.0 - eval_ease(o.ease, raw_u)) : 1.0;
                double amp = (o.f[0] / 100.0) * 0.45 * env;
                double freq = 45.0 + std::clamp(static_cast<double>(o.f[1]), 0.0, 200.0) * 0.6;
                out.shake_dx += std::sin(sec * freq * 6.2831853 + 0.7) * amp;
                out.shake_dy += std::cos(sec * freq * 5.7182818 + 1.9) * amp;
            }
            break;
        case TFX_BLOOM: {
            if (!o.i[0]) {
                out.bloom_intensity = 0.0f;
                break;
            }
            float target_i = std::max(0.0f, o.f[1] / 100.0f);
            float target_t = std::max(0.0f, o.f[0] / 100.0f);
            float bc[4];
            unpack_col(o.color, bc);
            out.bloom_intensity += (target_i - out.bloom_intensity) * prog;
            out.bloom_threshold += (target_t - out.bloom_threshold) * prog;
            out.bloom_color[0] += (bc[0] - out.bloom_color[0]) * prog;
            out.bloom_color[1] += (bc[1] - out.bloom_color[1]) * prog;
            out.bloom_color[2] += (bc[2] - out.bloom_color[2]) * prog;
            break;
        }
        case TFX_FILTER:
            if (o.i[2]) {
                for (size_t fi = 1; fi < static_cast<size_t>(FilterType::Count); ++fi) {
                    if (fi != o.i[0]) out.filter_val[fi] = 0.0f;
                }
            }
            if (o.i[0] > 0 && o.i[0] < static_cast<uint8_t>(FilterType::Count)) {
                float target = o.i[1] ? std::clamp(o.f[0] / 100.0f, 0.0f, 3.0f) : 0.0f;
                out.filter_val[o.i[0]] += (target - out.filter_val[o.i[0]]) * prog;
            }
            break;
        case TFX_BGCOLOR:
            unpack_col(o.color, out.bg_color);
            out.default_bg_visible = !(o.i[0] != 0) && chart.settings.bg_show_default_if_no_image &&
                                     (chart.settings.bg_default_tile || (chart.settings.bg_default_shape_type != 2));
            break;
        case TFX_SCREENTILE:
            out.screen_tile_x += (o.f[0] - out.screen_tile_x) * prog;
            out.screen_tile_y += (o.f[1] - out.screen_tile_y) * prog;
            break;
        case TFX_SCROLL:
            if (o.f[0] == 0.0f && o.f[1] == 0.0f) {
                out.scroll_x = 0.0f;
                out.scroll_y = 0.0f;
            } else {
                const double dt_s = std::max(0.0, static_cast<double>(t_ns - o.t0) / 1e9);
                out.scroll_x += o.f[0] * static_cast<float>(dt_s);
                out.scroll_y += o.f[1] * static_cast<float>(dt_s);
            }
            break;
        case TFX_HALL:
            out.hall_of_mirrors = (o.i[0] != 0);
            break;
        case TFX_CAMERA:
            if (o.i[0]) { out.cam_dx += (o.f[0] - out.cam_dx) * prog; out.cam_dy += (o.f[1] - out.cam_dy) * prog; }
            break;
        case TFX_SCALE_PLANETS: {
            float target = std::clamp(o.f[0], 0.05f, 8.0f);
            if (o.i[0] == 0 || o.i[0] == 1) out.planet_scale[0] += (target - out.planet_scale[0]) * prog;
            if (o.i[0] == 0 || o.i[0] == 2) out.planet_scale[1] += (target - out.planet_scale[1]) * prog;
            if (o.i[0] == 0 || o.i[0] == 3) out.planet_scale[2] += (target - out.planet_scale[2]) * prog;
            break;
        }
        case TFX_MOVETRACK:
            if (o.b >= vs && o.a < ve) {
                out.active_moves.push_back({o.a, o.b, o.f[0], o.f[1], o.f[2], o.f[3], o.f[4],
                                            o.i[0], o.i[1], o.i[2], o.i[3], o.i[4], prog, o.gap_length});
            }
            break;
        case TFX_RECOLOR:
            if (o.b >= vs && o.a < ve) {
                out.active_recolors.push_back({o.a, o.b, o.color, o.i[2], o.i[0], o.i[1], prog, 100.0f, 0, 0, o.gap_length});
            }
            break;
        default: break;
        }
    }

    // MoveTrack (incremental settled cache + in-flight active_moves)
    bool has_one_shot_mt = false;
    for (const auto& mv : out.active_moves) {
        (void)mv;
        has_one_shot_mt = true;
        break;
    }
    if (out.cached_chart != &chart || t_ns < out.prev_eval_t_ns) {
        out.settled_tile_moves.assign(chart.tiles.size(), VfxState::SettledTileMove{});
        out.settled_move_track_idx = 0;
        out.settled_move_max_pad = 0.0;
        out.settled_move_min_floor = INT32_MAX;
        out.settled_move_max_floor = INT32_MIN;
        out.has_settled_tile_moves = false;
    }
    if (!has_one_shot_mt && !out.settled_tile_moves.empty()) {
        const int32_t n_fl = static_cast<int32_t>(out.settled_tile_moves.size());
        while (out.settled_move_track_idx < chart.move_track_events.size()) {
            const auto& mv = chart.move_track_events[out.settled_move_track_idx];
            if (mv.t_ns > t_ns || mv.t_ns + std::max<int64_t>(0, mv.duration_ns) > t_ns) break;
            const int32_t f0 = (std::max<int32_t>)(0, mv.start_floor);
            const int32_t f1 = (std::min<int32_t>)(n_fl - 1, mv.end_floor);
            if (f0 <= f1) {
                out.has_settled_tile_moves = true;
                out.settled_move_min_floor = (std::min)(out.settled_move_min_floor, mv.start_floor);
                out.settled_move_max_floor = (std::max)(out.settled_move_max_floor, mv.end_floor);
                out.settled_move_max_pad = std::max(out.settled_move_max_pad,
                    std::hypot(static_cast<double>(mv.dx), static_cast<double>(mv.dy)));
                if (mv.gap_length > 0) {
                    for (int32_t f = f0; f <= f1; ++f) {
                        if (!move_hits_floor(f, mv.start_floor, mv.end_floor, mv.gap_length)) continue;
                        auto& s = out.settled_tile_moves[static_cast<size_t>(f)];
                        s.has_move = 1;
                        if (mv.has_dx) s.dx = static_cast<double>(mv.dx);
                        if (mv.has_dy) s.dy = static_cast<double>(mv.dy);
                        if (mv.has_rot) s.drot_deg = static_cast<double>(mv.rot_deg);
                        if (mv.has_scale) { s.scale = mv.scale; s.has_scale = 1; }
                        if (mv.has_opacity) { s.opacity = mv.opacity; s.has_opacity = 1; }
                    }
                } else {
                    for (int32_t f = f0; f <= f1; ++f) {
                        auto& s = out.settled_tile_moves[static_cast<size_t>(f)];
                        s.has_move = 1;
                        if (mv.has_dx) s.dx = static_cast<double>(mv.dx);
                        if (mv.has_dy) s.dy = static_cast<double>(mv.dy);
                        if (mv.has_rot) s.drot_deg = static_cast<double>(mv.rot_deg);
                        if (mv.has_scale) { s.scale = mv.scale; s.has_scale = 1; }
                        if (mv.has_opacity) { s.opacity = mv.opacity; s.has_opacity = 1; }
                    }
                }
            }
            ++out.settled_move_track_idx;
        }
    }
    const size_t mt_start = has_one_shot_mt ? 0 : out.settled_move_track_idx;
    for (size_t mi = mt_start; mi < chart.move_track_events.size(); ++mi) {
        const auto& mv = chart.move_track_events[mi];
        if (mv.t_ns > t_ns) break;
        if (mv.end_floor < vs || mv.start_floor >= ve) continue;
        float u = eval_progress(t_ns - kMoveStartLatencyNs, mv.t_ns, mv.duration_ns, mv.ease);
        // HYPERORBIT_MTDBG：逐条打印本帧参与求值的 MoveTrack（起算时刻/时长/影响砖/位移/缓动/进度）。
        // 排查"砖位对不上"时用来确认某块砖到底是哪条事件在动它、起算时刻取的是哪块砖。
        if (const char* mtdbg = std::getenv("HYPERORBIT_MTDBG")) {
            std::fprintf(stderr, "[MTdbg] t=%.3f ev=%zu t_ns=%.3f dur=%.3f fl=[%d,%d] d=(%.3f,%.3f) ease=%d u=%.4f\n",
                t_ns / 1e9, mi, mv.t_ns / 1e9, mv.duration_ns / 1e9,
                mv.start_floor, mv.end_floor, static_cast<double>(mv.dx), static_cast<double>(mv.dy),
                static_cast<int>(mv.ease), static_cast<double>(u));
            (void)mtdbg;
        }
        out.active_moves.push_back({
            mv.start_floor, mv.end_floor, mv.dx, mv.dy, mv.rot_deg, mv.scale, mv.opacity,
            mv.has_dx, mv.has_dy, mv.has_rot, mv.has_scale, mv.has_opacity, u, mv.gap_length
        });
    }

    // RecolorTrack (only events overlapping visible floor window)
    for (const auto& rc : chart.recolor_track_events) {
        if (rc.t_ns > t_ns) break;
        if (rc.end_floor < vs || rc.start_floor >= ve) continue;
        float u = eval_progress(t_ns, rc.t_ns, rc.duration_ns, rc.ease);
        out.active_recolors.push_back({
            rc.start_floor, rc.end_floor, rc.color, rc.style, rc.has_color, rc.has_style, u, rc.glow, rc.has_glow, rc.color_seg, rc.gap_length
        });
    }

    out.move_min_floor = has_one_shot_mt ? INT32_MAX : out.settled_move_min_floor;
    out.move_max_floor = has_one_shot_mt ? INT32_MIN : out.settled_move_max_floor;
    for (const auto& mv : out.active_moves) {
        out.move_min_floor = (std::min)(out.move_min_floor, mv.start_floor);
        out.move_max_floor = (std::max)(out.move_max_floor, mv.end_floor);
    }
    out.recolor_min_floor = INT32_MAX; out.recolor_max_floor = INT32_MIN;
    for (const auto& rc : out.active_recolors) {
        out.recolor_min_floor = (std::min)(out.recolor_min_floor, rc.start_floor);
        out.recolor_max_floor = (std::max)(out.recolor_max_floor, rc.end_floor);
    }

    // Decorations + MoveDecorations
    out.bg_decos.clear();
    out.fg_decos.clear();
    out.mask_decos.clear();
    out.text_items.clear();
    out.particles.clear();
    out.obj_floors.clear();
    out.obj_planets.clear();
    // SetDefaultText 改的是 HUD 关卡名，与装饰层无关：即使 0 装饰也要每帧求值
    out.hud_title = VfxState::HudTitle{};
    // SRC: LevelData.cs:337-338 —— SetDefaultText 未触发前，标题色取 miscSettings 的默认文本色
    out.hud_title.color = chart.settings.hud_text_color;
    out.hud_title.shadow = chart.settings.hud_text_shadow;
    if (chart.decorations.empty() && chart.hud_text_events.empty()) return;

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
        out.move_targets.assign(chart.move_deco_events.size(), {});
        out.set_text_targets.assign(chart.set_text_events.size(), {});
        std::unordered_map<std::string_view, std::vector<uint32_t>> tag_index;
        for (uint32_t di = 0; di < chart.decorations.size(); ++di) {
            std::string_view ts = chart.decorations[di].tag;
            if (ts == "NO TAG") continue;
            size_t i = 0;
            while (i < ts.size()) {
                while (i < ts.size() && (ts[i] == ' ' || ts[i] == '\t')) ++i;
                size_t j = i;
                while (j < ts.size() && ts[j] != ' ' && ts[j] != '\t') ++j;
                if (j > i) tag_index[ts.substr(i, j - i)].push_back(di);
                i = j;
            }
        }
        for (size_t mi = 0; mi < chart.move_deco_events.size(); ++mi) {
            std::string_view ms = chart.move_deco_events[mi].tag;
            size_t i = 0;
            while (i < ms.size()) {
                while (i < ms.size() && (ms[i] == ' ' || ms[i] == '\t')) ++i;
                size_t j = i;
                while (j < ms.size() && ms[j] != ' ' && ms[j] != '\t') ++j;
                if (j > i) {
                    auto it = tag_index.find(ms.substr(i, j - i));
                    if (it != tag_index.end()) {
                        for (uint32_t di : it->second) out.move_targets[mi].push_back(di);
                    }
                }
                i = j;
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
            size_t i = 0;
            while (i < ms.size()) {
                while (i < ms.size() && (ms[i] == ' ' || ms[i] == '\t')) ++i;
                size_t j = i;
                while (j < ms.size() && ms[j] != ' ' && ms[j] != '\t') ++j;
                if (j > i) {
                    auto it = tag_index.find(ms.substr(i, j - i));
                    if (it != tag_index.end()) {
                        for (uint32_t di : it->second) out.set_text_targets[si].push_back(orig_to_sorted[di]);
                    }
                }
                i = j;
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
            size_t i = 0;
            while (i < ms.size()) {
                while (i < ms.size() && (ms[i] == ' ' || ms[i] == '\t')) ++i;
                size_t j = i;
                while (j < ms.size() && ms[j] != ' ' && ms[j] != '\t') ++j;
                if (j > i) {
                    auto it = tag_index.find(ms.substr(i, j - i));
                    if (it != tag_index.end()) {
                        for (uint32_t di : it->second) out.set_obj_targets[oi].push_back(di);
                    }
                }
                i = j;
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
            dst.pos_x = src.pos_x; dst.pos_y = src.pos_y;
            dst.pivot_x = src.pivot_x; dst.pivot_y = src.pivot_y;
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
            dst.p_stop = src.p_stop;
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

    auto apply_move_deco = [&](size_t mi, float u, std::vector<VfxState::DecoWork>& work_vec, bool track_dirty) {
        const auto& md = chart.move_deco_events[mi];
        for (uint32_t di : out.move_targets[mi]) {
            if (track_dirty && !out.dirty_deco_mark[di]) {
                out.dirty_deco_mark[di] = 1;
                out.dirty_decos.push_back(di);
            }
            VfxState::DecoWork& d = work_vec[di];
            const Decoration& orig = chart.decorations[d.orig_idx];
            if (md.mask & (1u << 0)) d.visible = md.visible;
            const bool rel_used = (md.mask & (1u << 20)) != 0;
            const bool rel_last = rel_used && md.rel_to == 6;
            if (rel_used && md.rel_to <= 4) d.rel_to = md.rel_to;
            const float pos_mul = (d.rel_to == 1) ? chart.settings.tile_size : 1.0f;
            if (md.mask & (1u << 1)) { const float x0 = d.pos_x; const float bx = rel_last ? x0 : orig.pos_x; d.pos_x = x0 + (bx + md.pos_x * pos_mul - x0) * u; }
            if (md.mask & (1u << 2)) { const float y0 = d.pos_y; const float by = rel_last ? y0 : orig.pos_y; d.pos_y = y0 + (by + md.pos_y * pos_mul - y0) * u; }
            if (md.mask & (1u << 3)) { const float r0 = d.rot_deg; d.rot_deg = r0 + (orig.rot_deg + md.rot_deg - r0) * u; }
            if (md.mask & (1u << 4)) { const float sx0 = d.scale_x; d.scale_x = sx0 + (md.scale_x - sx0) * u; }
            if (md.mask & (1u << 5)) { const float sy0 = d.scale_y; d.scale_y = sy0 + (md.scale_y - sy0) * u; }
            if (md.mask & (1u << 6)) {
                float c0[4], c1[4];
                unpack_col(d.color, c0);
                unpack_col(md.color, c1);
                d.color = pack_col(
                    c0[0] + (c1[0] - c0[0]) * u,
                    c0[1] + (c1[1] - c0[1]) * u,
                    c0[2] + (c1[2] - c0[2]) * u,
                    c0[3] + (c1[3] - c0[3]) * u
                );
            }
            if (md.mask & (1u << 7)) { const float o0 = d.opacity; d.opacity = o0 + (md.opacity - o0) * u; }
            if (md.mask & (1u << 8)) d.depth = md.depth;
            if (md.mask & (1u << 9)) { const double p0 = d.parallax_x; d.parallax_x = static_cast<float>(p0 + (md.parallax_x - p0) * u); }
            if (md.mask & (1u << 10)) { const double p0 = d.parallax_y; d.parallax_y = static_cast<float>(p0 + (md.parallax_y - p0) * u); }
            if (md.mask & (1u << 11)) { const double p0 = d.parallax_ox; d.parallax_ox = static_cast<float>(p0 + (md.parallax_ox - p0) * u); }
            if (md.mask & (1u << 12)) { const double p0 = d.parallax_oy; d.parallax_oy = static_cast<float>(p0 + (md.parallax_oy - p0) * u); }
            if ((md.mask & (1u << 13)) && md.image_id >= 0) d.image_id = md.image_id;
            if (md.mask & (1u << 14)) d.masking_type = md.masking_type;
            if (md.mask & (1u << 15)) d.use_mask_depth = md.use_mask_depth;
            if (md.mask & (1u << 16)) d.mask_front_depth = md.mask_front_depth;
            if (md.mask & (1u << 17)) d.mask_back_depth = md.mask_back_depth;
            if (md.mask & (1u << 18)) { const float q0 = d.pivot_x; d.pivot_x = q0 + (md.pivot_x - q0) * u; }
            if (md.mask & (1u << 19)) { const float q0 = d.pivot_y; d.pivot_y = q0 + (md.pivot_y - q0) * u; }
            if (md.mask & (1u << 21)) d.mask_target_tag = md.mask_target_tag;
        }
    };

    while (out.settled_move_idx < chart.move_deco_events.size()) {
        const auto& md = chart.move_deco_events[out.settled_move_idx];
        if (md.t_ns > t_ns || md.t_ns + std::max<int64_t>(0, md.duration_ns) > t_ns) break;
        if (md.mask & (1u << 8)) out.settled_depth_dirty = true;
        apply_move_deco(out.settled_move_idx, 1.0f, out.settled_work_decos, false);
        for (uint32_t di : out.move_targets[out.settled_move_idx]) {
            out.work_decos[di] = out.settled_work_decos[di];
        }
        ++out.settled_move_idx;
    }
    while (out.settled_text_idx < chart.set_text_events.size()) {
        const auto& st = chart.set_text_events[out.settled_text_idx];
        if (st.t_ns > t_ns) break;
        for (uint32_t di : out.set_text_targets[out.settled_text_idx]) {
            if (di < out.settled_work_decos.size() && out.settled_work_decos[di].kind == 1) {
                out.settled_work_decos[di].text_ptr = &st.text;
                out.work_decos[di].text_ptr = &st.text;
            }
        }
        ++out.settled_text_idx;
    }
    bool frame_depth_dirty = out.settled_depth_dirty;
    for (size_t mi = out.settled_move_idx; mi < chart.move_deco_events.size(); ++mi) {
        const auto& md = chart.move_deco_events[mi];
        if (md.t_ns > t_ns) break;
        if (md.mask & (1u << 8)) frame_depth_dirty = true;
        float u = eval_progress(t_ns, md.t_ns, md.duration_ns, md.ease);
        apply_move_deco(mi, u, out.work_decos, true);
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
        while (out.settled_obj_idx < chart.set_object_events.size()) {
            const SetObjectEv& e = chart.set_object_events[out.settled_obj_idx];
            if (e.t_ns > t_ns || e.t_ns + std::max<int64_t>(0, e.dur_ns) > t_ns) break;
            apply_set_obj(out.settled_obj_idx, 1.0f, out.settled_obj_states);
            ++out.settled_obj_idx;
        }
        out.obj_states = out.settled_obj_states;
        for (size_t oi = out.settled_obj_idx; oi < chart.set_object_events.size(); ++oi) {
            const SetObjectEv& e = chart.set_object_events[oi];
            if (e.t_ns > t_ns) break;
            const float u = eval_progress(t_ns, e.t_ns, e.dur_ns, e.ease);
            apply_set_obj(oi, u, out.obj_states);
        }
    }

    // SetDefaultText（SRC: ffxSetDefaultText.cs:105-154）：改的是常驻关卡名。
    //   duration == 0 → 瞬设；否则 DOTween 从"当前值"补到目标（各字段独立，后到者覆盖前一条）。
    //   文本 levelTitleText 永远是瞬设（:137 直接赋值，没有补间）。
    for (size_t hi = 0; hi < chart.hud_text_events.size(); ++hi) {
        const HudTextEv& e = chart.hud_text_events[hi];
        if (e.t_ns > t_ns) break;
        const float u = eval_progress(t_ns, e.t_ns, e.dur_ns, e.ease);
        auto lp = [u](float a, float b) { return a + (b - a) * u; };
        if (e.has_title) out.hud_title.text = e.title;
        if (e.has_color) {
            uint32_t o = 0;
            for (int s = 0; s < 4; ++s) {
                const int sh = s * 8;
                const float ca = static_cast<float>((out.hud_title.color >> sh) & 0xFFu);
                const float cb2 = static_cast<float>((e.title_color >> sh) & 0xFFu);
                o |= static_cast<uint32_t>(std::lround(std::clamp(ca + (cb2 - ca) * u, 0.0f, 255.0f))) << sh;
            }
            out.hud_title.color = o;
        }
        if (e.has_shadow) {
            uint32_t o = 0;
            for (int s = 0; s < 4; ++s) {
                const int sh = s * 8;
                const float ca = static_cast<float>((out.hud_title.shadow >> sh) & 0xFFu);
                const float cb2 = static_cast<float>((e.shadow_color >> sh) & 0xFFu);
                o |= static_cast<uint32_t>(std::lround(std::clamp(ca + (cb2 - ca) * u, 0.0f, 255.0f))) << sh;
            }
            out.hud_title.shadow = o;
        }
        if (e.has_pos) {
            out.hud_title.off_x = lp(out.hud_title.off_x, e.pos_x);
            out.hud_title.off_y = lp(out.hud_title.off_y, e.pos_y);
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
    int32_t deco_seq = 0;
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
    static const float kDecoPpu = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_DECO_PPU");
        return (s && *s) ? static_cast<float>(std::atof(s)) : 150.0f;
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
            }
            double rx = 0.0, ry = 0.0;
            if (d.rel_to == 1) {
                // relativeTo: Camera —— 屏幕归一化定位（scrDecoration.cs:392-400、scrParallax.cs:84-89）
                //   screenRelativePos = (pos + pivotOffset)/20 + 0.5，再 ScreenToWorldPoint
                const double sx = (d.pos_x + d.pivot_x) / 20.0 + 0.5;
                const double sy = (d.pos_y + d.pivot_y) / 20.0 + 0.5;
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
            if (!d.visible || d.opacity <= 0.1f || d.p_rate <= 0.0f || d.p_life <= 0.0f) continue;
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
            }
            double rx = 0.0, ry = 0.0;
            if (d.rel_to == 1) {
                // relativeTo: Camera —— 屏幕归一化定位（scrDecoration.cs:392-400、scrParallax.cs:84-89）
                //   screenRelativePos = (pos + pivotOffset)/20 + 0.5，再 ScreenToWorldPoint
                const double sx = (d.pos_x + d.pivot_x) / 20.0 + 0.5;
                const double sy = (d.pos_y + d.pivot_y) / 20.0 + 0.5;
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
            const double t0 = static_cast<double>(d.p_start);
            if (now_sec < t0) continue;   // 还没被 SetParticle 点火的发射器不发粒子
            // ---- HORB0078：SetParticle 的参数补间 + 三态开关 + EmitParticle 爆发 ----
            // SRC: ffxSetParticlePlus.cs:128-241 —— 每个参数各自一条 DOTween，起点=事件时刻的当前值。
            //   求值方式：从 AddParticle 的初值出发，按时间顺序把 ≤ t 的段落走一遍（上一段末值即下一段起点）。
            auto tw_at = [&](uint8_t field, double base, double t) -> double {
                double v = base;
                for (const auto& tw : dc.p_twens) {
                    if (tw.field != field) continue;
                    if (t <= tw.t0) break;
                    const double dur = (tw.dur > 1e-6) ? tw.dur : 1e-6;
                    if (t >= tw.t0 + dur) v = tw.to;
                    else v = v + (tw.to - v) * static_cast<double>(eval_ease(tw.ease, std::clamp((t - tw.t0) / dur, 0.0, 1.0)));
                }
                return v;
            };
            // targetMode 三态时间线（Start 播放 / Stop 停发 / Clear 停发并清屏）
            bool on = d.p_auto != 0;
            double since = (d.p_auto != 0) ? 0.0 : 1.0e18;
            double off_at = 1.0e18;
            double clear_at = -1.0e18;
            for (const auto& m : dc.p_modes) {
                if (m.t > now_sec) break;
                if (m.mode == 0) {
                    if (!on) { on = true; since = m.t; off_at = 1.0e18; }
                } else if (m.mode == 1) {
                    if (on) { on = false; off_at = m.t; }
                } else {
                    on = false; off_at = m.t; clear_at = m.t;
                }
            }
            if (now_sec < t0) continue;
            // World space 发射器：需要按 birth 时刻重放该装饰的位置与旋转
            // 6.415 诊断：列出此刻真正在发射的粒子发射器（本轮 68s 粒子贡献 +43 mean 的来源定位）
            static const bool kPartDbg = EngineConfig::get().raw("HYPERORBIT_PARTDBG") != nullptr;
            if (kPartDbg) {
                std::fprintf(stderr, "[Part] '%.*s' fl=%d vis=%d op=%.1f t0=%.2f on=%d since=%.2f rate=%.1f life=%.3f sz=%.1f sol=%.2f spread=%.1f a=%.3f max=%.0f sim=%.2f\n",
                             static_cast<int>(d.tag.size()), d.tag.data(), static_cast<int>(d.floor), static_cast<int>(d.visible), d.opacity,
                             t0, on ? 1 : 0, since, tw_at(PF_RATE, d.p_rate, now_sec), tw_at(PF_LIFE, d.p_life, now_sec),
                             tw_at(PF_SIZE_LO, dc.p_size_lo, now_sec), tw_at(PF_SOL1, dc.p_sol1, now_sec), tw_at(PF_SPREAD, d.p_spread, now_sec),
                             col[3], tw_at(PF_MAX, dc.p_max, now_sec), tw_at(PF_SIM, dc.p_sim, now_sec));
                std::fprintf(stderr, "[PartCol] '%.*s' rgb=%.2f/%.2f/%.2f\n",
                             static_cast<int>(d.tag.size()), d.tag.data(),
                             static_cast<double>(col[0]), static_cast<double>(col[1]), static_cast<double>(col[2]));
            }
            const float sz_big = std::max(d.p_size, d.p_size_end);
            bool has_size_tw = false;
            bool has_life_or_sim_tw = false;
            for (const auto& tw : dc.p_twens) {
                if (tw.field == PF_SIZE_LO || tw.field == PF_SIZE_HI) has_size_tw = true;
                if (tw.field == PF_LIFE || tw.field == PF_SIM) has_life_or_sim_tw = true;
            }
            if (sz_big <= 0.002f && !has_size_tw) continue;   // 直径 <0.2% 砖距 = 亚像素，原版也看不见
            const int kill_limit = 3000;
            const int max_p = std::max(1, static_cast<int>(tw_at(PF_MAX, dc.p_max, now_sec)));
            int emitted_this = 0;
            struct BirthEval {
                bool valid = false;
                double age = 0.0;
                double life = 0.0;
                float u = 0.0f;
                double spread = 0.0;
                double arc_rad = 0.0;
                double eff_t = 0.0;
                double vxm = 0.0, vxh = 0.0, vym = 0.0, vyh = 0.0;
                double emit_rx = 0.0, emit_ry = 0.0;
                double cs = 1.0, sn = 0.0;
                double rlo = 0.0, rhi = 0.0;
                double size_lo = 0.0, size_hi = 0.0;
                double curve = 1.0;
                float r_base = 1.0f, g_base = 1.0f, b_base = 1.0f, a_base = 1.0f;
                double grav_dy = 0.0;
            };
            const double ts = std::max(0.1, static_cast<double>(chart.settings.tile_size));
            const double r_spd = 5.0 / ts;
            const float op_norm = std::clamp(d.opacity / 100.0f, 0.0f, 1.0f);
            static const char* kSkipImg = EngineConfig::get().raw("HYPERORBIT_SKIPIMG");
            const bool has_skip_img = (kSkipImg && *kSkipImg && static_cast<size_t>(d.image_id) < chart.image_names.size() &&
                                       chart.image_names[static_cast<size_t>(d.image_id)].find(kSkipImg) != std::string::npos);

            auto eval_birth = [&](double birth) -> BirthEval {
                BirthEval be{};
                const double sim = std::max(0.0, tw_at(PF_SIM, dc.p_sim, birth)) * static_cast<double>(chart.settings.song_pitch);
                const double life = tw_at(PF_LIFE, d.p_life, birth);
                if (life <= 1e-6) return be;
                const double age_real = now_sec - birth;
                if (age_real < 0.0) return be;
                const double age = age_real * sim;
                if (age > life) return be;
                be.valid = true;
                be.age = age;
                be.life = life;
                const float u = static_cast<float>(age / life);
                be.u = u;
                be.spread = tw_at(PF_SPREAD, d.p_spread, birth);
                if (d.p_shape != 1) {
                    be.arc_rad = std::clamp(tw_at(PF_ARC, dc.p_arc, birth), 0.0, 360.0) * (3.14159265358979323846 / 180.0);
                }
                const double d_avg = std::max(0.0, static_cast<double>(dc.p_drag0) + 0.5 * static_cast<double>(dc.p_drag1 - dc.p_drag0) * static_cast<double>(u));
                be.eff_t = (d_avg > 1e-5) ? ((1.0 - std::exp(-d_avg * age)) / d_avg) : age;
                be.vxm = tw_at(PF_VX_MEAN, d.p_vx, birth);
                be.vxh = tw_at(PF_VX_HALF, d.p_vx2, birth);
                be.vym = tw_at(PF_VY_MEAN, d.p_vy, birth);
                be.vyh = tw_at(PF_VY_HALF, d.p_vy2, birth);
                be.emit_rx = rx;
                be.emit_ry = ry;
                double emit_rot_deg = static_cast<double>(d.rot_deg) + fm.drot_deg;
                if (dc.p_sim_space == 1) {
                    const int64_t b_ns = static_cast<int64_t>(birth * 1e9);
                    VfxState::DecoWork bw = out.base_work_decos[si];
                    for (uint32_t mi : out.deco_move_events[si]) {
                        const auto& md = chart.move_deco_events[mi];
                        if (md.t_ns > b_ns) break;
                        const float mu = eval_progress(b_ns, md.t_ns, md.duration_ns, md.ease);
                        const bool r_used = (md.mask & (1u << 20)) != 0;
                        const bool r_last = r_used && md.rel_to == 6;
                        if (r_used && md.rel_to <= 4) bw.rel_to = md.rel_to;
                        const float pmul = (bw.rel_to == 1) ? chart.settings.tile_size : 1.0f;
                        if (md.mask & (1u << 1)) { const float x0 = bw.pos_x; const float bx = r_last ? x0 : dc.pos_x; bw.pos_x = x0 + (bx + md.pos_x * pmul - x0) * mu; }
                        if (md.mask & (1u << 2)) { const float y0 = bw.pos_y; const float by = r_last ? y0 : dc.pos_y; bw.pos_y = y0 + (by + md.pos_y * pmul - y0) * mu; }
                        if (md.mask & (1u << 3)) { const float r0 = bw.rot_deg; bw.rot_deg = r0 + (dc.rot_deg + md.rot_deg - r0) * mu; }
                        if (md.mask & (1u << 9)) { const double p0 = bw.parallax_x; bw.parallax_x = static_cast<float>(p0 + (md.parallax_x - p0) * mu); }
                        if (md.mask & (1u << 10)) { const double p0 = bw.parallax_y; bw.parallax_y = static_cast<float>(p0 + (md.parallax_y - p0) * mu); }
                        if (md.mask & (1u << 11)) { const double p0 = bw.parallax_ox; bw.parallax_ox = static_cast<float>(p0 + (md.parallax_ox - p0) * mu); }
                        if (md.mask & (1u << 12)) { const double p0 = bw.parallax_oy; bw.parallax_oy = static_cast<float>(p0 + (md.parallax_oy - p0) * mu); }
                        if (md.mask & (1u << 18)) { const float q0 = bw.pivot_x; bw.pivot_x = q0 + (md.pivot_x - q0) * mu; }
                        if (md.mask & (1u << 19)) { const float q0 = bw.pivot_y; bw.pivot_y = q0 + (md.pivot_y - q0) * mu; }
                    }
                    const double bpxf = bw.parallax_x / 100.0;
                    const double bpyf = bw.parallax_y / 100.0;
                    if (bw.rel_to == 1) {
                        const double bsx = (bw.pos_x + bw.pivot_x) / 20.0 + 0.5;
                        const double bsy = (bw.pos_y + bw.pivot_y) / 20.0 + 0.5;
                        be.emit_rx = cam_x + (bsx - 0.5) * 2.0 * half_w + bw.parallax_ox;
                        be.emit_ry = cam_y + (bsy - 0.5) * 2.0 * half_h + bw.parallax_oy;
                    } else {
                        be.emit_rx = cam_x * bpxf + (ax + bw.pos_x) * (1.0 - bpxf) + bw.parallax_ox;
                        be.emit_ry = cam_y * bpyf + (ay + bw.pos_y) * (1.0 - bpyf) + bw.parallax_oy;
                    }
                    emit_rot_deg = static_cast<double>(bw.rot_deg) + fm.drot_deg;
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
                be.r_base = static_cast<float>(tw_at(PF_C_R, col[0], birth));
                be.g_base = static_cast<float>(tw_at(PF_C_G, col[1], birth));
                be.b_base = static_cast<float>(tw_at(PF_C_B, col[2], birth));
                if (!dc.p_col_over.empty()) {
                    float cr_o = dc.p_col_over.back().r, cg_o = dc.p_col_over.back().g, cb_o = dc.p_col_over.back().b;
                    if (u <= dc.p_col_over.front().t) {
                        cr_o = dc.p_col_over.front().r; cg_o = dc.p_col_over.front().g; cb_o = dc.p_col_over.front().b;
                    } else {
                        for (size_t i = 1; i < dc.p_col_over.size(); ++i) {
                            const auto& k0 = dc.p_col_over[i - 1];
                            const auto& k1 = dc.p_col_over[i];
                            if (u <= k1.t) {
                                const float span = std::max(1e-6f, k1.t - k0.t);
                                const float f = (u - k0.t) / span;
                                cr_o = k0.r + (k1.r - k0.r) * f;
                                cg_o = k0.g + (k1.g - k0.g) * f;
                                cb_o = k0.b + (k1.b - k0.b) * f;
                                break;
                            }
                        }
                    }
                    be.r_base *= cr_o; be.g_base *= cg_o; be.b_base *= cb_o;
                }
                float a_over = 1.0f;
                if (!dc.p_alpha.empty()) {
                    a_over = dc.p_alpha.back().a;
                    if (u <= dc.p_alpha.front().t) a_over = dc.p_alpha.front().a;
                    else {
                        for (size_t i = 1; i < dc.p_alpha.size(); ++i) {
                            const auto& k0 = dc.p_alpha[i - 1];
                            const auto& k1 = dc.p_alpha[i];
                            if (u <= k1.t) {
                                const float span = std::max(1e-6f, k1.t - k0.t);
                                a_over = k0.a + (k1.a - k0.a) * ((u - k0.t) / span);
                                break;
                            }
                        }
                    }
                }
                be.a_base = static_cast<float>(tw_at(PF_C_A, col[3], birth)) * op_norm * a_over;
                be.grav_dy = 0.5 * d.p_gravity * age * age;
                return be;
            };

            int seq = 0;
            auto spawn_from = [&](const BirthEval& be, uint32_t seed) {
                if (emitted_this >= max_p) return;
                if (static_cast<int>(out.particles.size()) > kill_limit) return;
                if (be.a_base <= 0.001f || has_skip_img) return;
                uint32_t h = seed * 2654435761u ^ (static_cast<uint32_t>(seq) * 2246822519u);
                auto rnd = [&](int k) {
                    uint32_t v = h + static_cast<uint32_t>(k) * 374761393u;
                    v = (v ^ (v >> 13)) * 1274126177u;
                    return static_cast<double>((v ^ (v >> 16)) & 0xFFFF) / 65535.0;
                };
                double sx = 0.0, sy = 0.0;
                double radial_vx = 0.0, radial_vy = 0.0;
                if (d.p_shape == 1) {
                    const double hx = std::fabs(static_cast<double>(d.scale_x)) / 100.0 * 0.5;
                    const double hy = std::fabs(static_cast<double>(d.scale_y)) / 100.0 * 0.5;
                    sx = (rnd(1) * 2.0 - 1.0) * hx;
                    sy = (rnd(2) * 2.0 - 1.0) * hy;
                } else {
                    double ang = 0.0;
                    if (d.p_arc_mode == 1) {
                        ang = 0.0;
                    } else if (d.p_arc_mode == 2) {
                        ang = (std::fmod(static_cast<double>(seq) * 0.61803398875, 1.0) - 0.5) * be.arc_rad;
                    } else if (d.p_arc_mode == 3) {
                        double ph = std::fmod(static_cast<double>(seq) * 0.25, 2.0);
                        if (ph > 1.0) ph = 2.0 - ph;
                        ang = (ph - 0.5) * be.arc_rad;
                    } else {
                        ang = (rnd(1) - 0.5) * be.arc_rad;
                    }
                    const double rad = std::sqrt(rnd(5)) * be.spread;
                    const double cang = std::cos(ang), sang = std::sin(ang);
                    sx = cang * rad;
                    sy = sang * rad;
                    radial_vx = cang * r_spd;
                    radial_vy = sang * r_spd;
                }
                const double vx = be.vxm + (rnd(3) * 2.0 - 1.0) * be.vxh + radial_vx;
                const double vy = be.vym + (rnd(4) * 2.0 - 1.0) * be.vyh + radial_vy;
                const double lx = sx + vx * be.eff_t + ((d.rel_to == 0) ? static_cast<double>(d.pivot_x) : 0.0);
                const double ly = sy + vy * be.eff_t + ((d.rel_to == 0) ? static_cast<double>(d.pivot_y) : 0.0);
                const double size0 = be.size_lo + (be.size_hi - be.size_lo) * rnd(7);
                const double size_world = size0 * be.curve;
                if (size_world <= 0.0) return;
                float half_tiles = static_cast<float>((size_world / ts) * 0.5);
                if (half_tiles > 24.0f) half_tiles = 24.0f;
                if (half_tiles < 0.001f) return;
                ParticleItem pi{};
                pi.x = static_cast<float>(be.emit_rx + be.cs * lx - be.sn * ly);
                pi.y = static_cast<float>(be.emit_ry + be.sn * lx + be.cs * ly + be.grav_dy);
                const double srot = static_cast<double>(dc.p_srot_lo) + static_cast<double>(dc.p_srot_hi - dc.p_srot_lo) * rnd(8);
                const double rotot = be.rlo + (be.rhi - be.rlo) * rnd(9);
                pi.rot = static_cast<float>(srot + rotot * be.age);
                pi.size = half_tiles;
                pi.r = be.r_base;
                pi.g = be.g_base;
                pi.b = be.b_base;
                pi.a = be.a_base;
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
            // ---- 连续发射（rate），只在「开」的时间窗内出生；Stop 后已出生的粒子继续存活到 life 结束 ----
            const double max_life = std::max(0.01, static_cast<double>(std::max(dc.p_life_lo, dc.p_life_hi)));
            const double const_sim = std::max(0.0, static_cast<double>(dc.p_sim)) * static_cast<double>(chart.settings.song_pitch);
            const double const_max_age_real = (!has_life_or_sim_tw && const_sim > 1e-9)
                                                  ? (static_cast<double>(d.p_life) / const_sim)
                                                  : 1.0e18;
            if (on || (off_at < 1.0e17 && (now_sec - off_at) <= max_life && clear_at < off_at)) {
                const double win_a = std::max(since, clear_at);
                double win_b = std::min(now_sec, off_at);
                if (!dc.p_loop) win_b = std::min(win_b, since + static_cast<double>(dc.p_play_dur));
                if (win_b >= win_a) {
                    double birth = win_b;
                    int guard = 0;
                    while (birth >= win_a && guard < 4000) {
                        if (static_cast<int>(out.particles.size()) > kill_limit || emitted_this >= max_p) break;
                        if ((now_sec - birth) > const_max_age_real) break;
                        const double rate = tw_at(PF_RATE, d.p_rate, birth);
                        if (rate <= 1e-6) break;
                        seq = guard;
                        const BirthEval be = eval_birth(birth);
                        if (be.valid) spawn_from(be, static_cast<uint32_t>(d.floor) * 7u + 1u);
                        birth -= 1.0 / rate;
                        ++guard;
                    }
                }
            }
            // ---- EmitParticle 爆发（SRC: ffxEmitParticlePlus.cs:19 particleSystem.Emit(count)）----
            seq = 100000;
            for (const auto& b : dc.p_bursts) {
                if (b.t > now_sec) break;
                if (b.t <= clear_at) { seq += b.count; continue; }
                const BirthEval be = eval_birth(b.t);
                if (!be.valid) { seq += b.count; continue; }
                const size_t before = out.particles.size();
                for (int32_t k = 0; k < b.count; ++k) {
                    if (emitted_this >= max_p || static_cast<int>(out.particles.size()) > kill_limit) {
                        seq += (b.count - k);
                        break;
                    }
                    spawn_from(be, 0x9E37u + static_cast<uint32_t>(k));
                    ++seq;
                }
                if (kPartDbg) {
                    std::fprintf(stderr, "[BurstRun] tag='%.*s' t=%.3f now=%.3f want=%d added=%zu\n",
                                 static_cast<int>(d.tag.size()), d.tag.data(), b.t, now_sec,
                                 static_cast<int>(b.count), out.particles.size() - before);
                }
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
                pd.depth = obj_depth;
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
                out.obj_planets.push_back(pd);
                continue;
            }
            if (o.type != 0) continue;   // 0=Floor；PlayerBubble 后续接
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
            const double now = now_sec;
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
                const float k = static_cast<float>(std::fmod(now, anim) / anim);
                cr = c1[0] + (c2[0] - c1[0]) * k;
                cg = c1[1] + (c2[1] - c1[1]) * k;
                cb = c1[2] + (c2[2] - c1[2]) * k;
                break;
            }
            case 3: {   // Switch：前半/后半
                const bool second = std::fmod(now, anim) >= anim * 0.5;
                cr = second ? c2[0] : c1[0];
                cg = second ? c2[1] : c1[1];
                cb = second ? c2[2] : c1[2];
                break;
            }
            case 4: {   // Rainbow：色相循环，S/V 取 trackColor
                float hh = 0.0f, ss = 0.0f, vv = 0.0f;
                rgb_to_hsv(c1, hh, ss, vv);
                float rgb[3] = {cr, cg, cb};
                hsv_to_rgb(static_cast<float>(std::fmod(now / anim, 1.0)), ss, vv, rgb);
                cr = rgb[0]; cg = rgb[1]; cb = rgb[2];
                break;
            }
            default: break;   // Single（0）/ Volume（5，vTracker 未实现，取 trackColor）
            }
            fd.r = cr;
            fd.g = cg;
            fd.b = cb;
            fd.a = std::clamp(obj_st.opacity / 100.0f, 0.0f, 1.0f);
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
        }
        double rx = 0.0, ry = 0.0;
        if (d.rel_to == 1) {
            // relativeTo: Camera —— 屏幕归一化定位（scrDecoration.cs:392-400、scrParallax.cs:84-89）
            const double sx = (d.pos_x + d.pivot_x) / 20.0 + 0.5;
            const double sy = (d.pos_y + d.pivot_y) / 20.0 + 0.5;
            rx = (sx - 0.5) * 2.0 * half_w + d.parallax_ox;
            ry = (sy - 0.5) * 2.0 * half_h + d.parallax_oy;
        } else {
            const double pxf = d.parallax_x / 100.0;
            const double pyf = d.parallax_y / 100.0;
            rx = cam_x * pxf + (ax + d.pos_x) * (1.0 - pxf) + d.parallax_ox;
            ry = cam_y * pyf + (ay + d.pos_y) * (1.0 - pyf) + d.parallax_oy;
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
            rx = cam_x * npx + base_x * (1.0 - npx) + d.parallax_ox;
            ry = cam_y * npy + base_y * (1.0 - npy) + d.parallax_oy;
        }
        const float eff_rot_deg = d.rot_deg + static_cast<float>(fm.drot_deg);
        const float eff_scale_x = d.scale_x * fm.scale;
        const float eff_scale_y = d.scale_y * fm.scale;
        if (can_early_cull && d.masking_type == 0 && d.rel_to != 1 && d.lock_scale == 0 &&
            static_cast<size_t>(d.image_id) < img_dims->size()) {
            const auto [ow, oh] = (*img_dims)[static_cast<size_t>(d.image_id)];
            if (ow > 0 && oh > 0) {
                const double sx_abs = std::abs(static_cast<double>(eff_scale_x) * 0.01);
                const double sy_abs = std::abs(static_cast<double>(eff_scale_y) * 0.01);
                const double hw = (static_cast<double>(ow) / static_cast<double>(kDecoPpu)) * 0.5 * sx_abs;
                const double hh = (static_cast<double>(oh) / static_cast<double>(kDecoPpu)) * 0.5 * sy_abs;
                const double piv_pad = (d.pivot_x != 0.0f || d.pivot_y != 0.0f)
                    ? (std::abs(static_cast<double>(d.pivot_x)) * (1.0 + sx_abs) + std::abs(static_cast<double>(d.pivot_y)) * (1.0 + sy_abs))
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
        if (kPivotMode != 0.0 && d.rel_to == 0 && (d.pivot_x != 0.0f || d.pivot_y != 0.0f)) {
            const double pr = static_cast<double>(eff_rot_deg) * 0.017453292519943295;
            const double cs = std::cos(pr), sn = std::sin(pr);
            const bool useScale = (std::abs(kPivotMode) >= 2.0);
            const double sx = useScale ? static_cast<double>(eff_scale_x) / 100.0 : 1.0;
            const double sy = useScale ? static_cast<double>(eff_scale_y) / 100.0 : 1.0;
            const double ox = static_cast<double>(d.pivot_x) * sx;
            const double oy = static_cast<double>(d.pivot_y) * sy;
            const double sgn = (kPivotMode < 0.0) ? -1.0 : 1.0;
            item.x += static_cast<float>(sgn * (cs * ox - sn * oy));
            item.y += static_cast<float>(sgn * (sn * ox + cs * oy));
        }
        item.pivot_x = d.pivot_x;
        item.pivot_y = d.pivot_y;
        item.rot_deg = eff_rot_deg;
        item.scale_x = eff_scale_x / 100.0f;
        item.scale_y = eff_scale_y / 100.0f;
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
            bool to_bg = (is_bg_layer != kLayerFlip);
            if (static_cast<double>(d.depth) >= kDepthFg) to_bg = false;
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
        return a.depth > b.depth;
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

TileMoveEval eval_tile_move_at(const Chart& chart, int32_t floor, int64_t t_ns,
                               float init_scale, float init_opacity) {
    TileMoveEval res{0.0, 0.0, 0.0, init_scale, init_opacity};
    // SRC: ffxMoveFloorPlus.cs:98-129 —— 目标 = `target.startPos + offset`（**绝对量**，基准永远是路径原位），
    //   每 key 一个 DOTween；后开始的事件先 `Kill(complete: true)` 掉前一个 ⇒ 任一时刻只有"最晚开始"那条在动，
    //   而它的起点是上一条的**目标值**（Kill 先把数值补到终点），不是上一条当时的动画值 ⇒ 位移不累积。
    double tgt_dx = 0.0, tgt_dy = 0.0, tgt_rot = 0.0;
    float tgt_scale = init_scale, tgt_op = init_opacity;
    for (const auto& mv : chart.move_track_events) {
        if (mv.t_ns > t_ns) break;
        if (!move_hits_floor(floor, mv.start_floor, mv.end_floor, mv.gap_length)) continue;
        const float t = eval_progress(t_ns - kMoveStartLatencyNs, mv.t_ns, mv.duration_ns, mv.ease);
        if (mv.has_dx) { res.dx = tgt_dx + (static_cast<double>(mv.dx) - tgt_dx) * t; tgt_dx = mv.dx; }
        if (mv.has_dy) { res.dy = tgt_dy + (static_cast<double>(mv.dy) - tgt_dy) * t; tgt_dy = mv.dy; }
        if (mv.has_rot) { res.drot_deg = tgt_rot + (static_cast<double>(mv.rot_deg) - tgt_rot) * t; tgt_rot = mv.rot_deg; }
        if (mv.has_scale) { res.scale = tgt_scale + (mv.scale - tgt_scale) * t; tgt_scale = mv.scale; }
        if (mv.has_opacity) { res.opacity = tgt_op + (mv.opacity - tgt_op) * t; tgt_op = mv.opacity; }
    }
    return res;
}

TileMoveEval eval_tile_move_vfx(const VfxState& vfx, int32_t floor,
                                float init_scale, float init_opacity) {
    TileMoveEval res{0.0, 0.0, 0.0, init_scale, init_opacity};
    if (floor < vfx.move_min_floor || floor > vfx.move_max_floor) return res;
    // settled = 已收尾那批事件的**目标值**（等价于 DOTween Kill(complete:true) 后的落点）
    double tgt_dx = 0.0, tgt_dy = 0.0, tgt_rot = 0.0;
    float tgt_scale = init_scale, tgt_op = init_opacity;
    if (vfx.has_settled_tile_moves && floor >= 0 && static_cast<size_t>(floor) < vfx.settled_tile_moves.size()) {
        const auto& s = vfx.settled_tile_moves[static_cast<size_t>(floor)];
        tgt_dx = s.dx; tgt_dy = s.dy; tgt_rot = s.drot_deg;
        if (s.has_scale) tgt_scale = s.scale;
        if (s.has_opacity) tgt_op = s.opacity;
    }
    res.dx = tgt_dx; res.dy = tgt_dy; res.drot_deg = tgt_rot;
    res.scale = tgt_scale; res.opacity = tgt_op;
    for (const auto& mv : vfx.active_moves) {
        if (!move_hits_floor(floor, mv.start_floor, mv.end_floor, mv.gap_length)) continue;
        if (mv.has_dx) { res.dx = tgt_dx + (static_cast<double>(mv.dx) - tgt_dx) * mv.t; tgt_dx = mv.dx; }
        if (mv.has_dy) { res.dy = tgt_dy + (static_cast<double>(mv.dy) - tgt_dy) * mv.t; tgt_dy = mv.dy; }
        if (mv.has_rot) { res.drot_deg = tgt_rot + (static_cast<double>(mv.rot_deg) - tgt_rot) * mv.t; tgt_rot = mv.rot_deg; }
        if (mv.has_scale) { res.scale = tgt_scale + (mv.scale - tgt_scale) * mv.t; tgt_scale = mv.scale; }
        if (mv.has_opacity) { res.opacity = tgt_op + (mv.opacity - tgt_op) * mv.t; tgt_op = mv.opacity; }
    }
    return res;
}

void apply_tile_vfx(const VfxState& vfx, int32_t floor, double& x, double& y,
                    float& scale, float& opacity, uint32_t& color, uint8_t& style,
                    float* glow_gain_io, bool* recolored_out, float* rot_deg_io,
                    uint16_t* color_seg_io, int64_t dbg_now_ns, float* move_own_w_out) {
    const bool check_mv = (floor >= vfx.move_min_floor && floor <= vfx.move_max_floor);
    const bool check_rc = (floor >= vfx.recolor_min_floor && floor <= vfx.recolor_max_floor);
    if (!check_mv && !check_rc) return;

    if (check_mv) {
        // SRC: ffxMoveFloorPlus.cs:98-148 —— 目标 = startPos + targetPosV3（绝对量），每 key 一个 DOTween；
        //   后来者 `Kill(complete:true)` 掉前一个，新 tween 的起点是上一条的**目标值**（Kill 先补到终点），
        //   不是当时的动画值 ⇒ 同砖多条事件不累加，任一时刻只有最晚开始那条在动。
        double tgt_dx = 0.0, tgt_dy = 0.0, tgt_rot = 0.0;
        float tgt_scale = scale, tgt_op = opacity;
        if (vfx.has_settled_tile_moves && floor >= 0 && static_cast<size_t>(floor) < vfx.settled_tile_moves.size()) {
            const auto& s = vfx.settled_tile_moves[static_cast<size_t>(floor)];
            tgt_dx = s.dx;
            tgt_dy = s.dy;
            tgt_rot = s.drot_deg;
            if (s.has_scale) tgt_scale = s.scale;
            if (s.has_opacity) tgt_op = s.opacity;
        }
        scale = tgt_scale;
        opacity = tgt_op;
        double dx = tgt_dx, dy = tgt_dy, drot = tgt_rot;
        float own_w = -1.0f;   // 6.554：最晚一条落在本砖上的 MoveTrack ⇒ 1-u
        for (const auto& mv : vfx.active_moves) {
            if (!move_hits_floor(floor, mv.start_floor, mv.end_floor, mv.gap_length)) continue;
            if (mv.has_dx) { dx = tgt_dx + (static_cast<double>(mv.dx) - tgt_dx) * mv.t; tgt_dx = mv.dx; }
            if (mv.has_dy) { dy = tgt_dy + (static_cast<double>(mv.dy) - tgt_dy) * mv.t; tgt_dy = mv.dy; }
            if (mv.has_rot) { drot = tgt_rot + (static_cast<double>(mv.rot_deg) - tgt_rot) * mv.t; tgt_rot = mv.rot_deg; }
            if (mv.has_scale) { scale = tgt_scale + (mv.scale - tgt_scale) * mv.t; tgt_scale = mv.scale; }
            if (mv.has_opacity) { opacity = tgt_op + (mv.opacity - tgt_op) * mv.t; tgt_op = mv.opacity; }
            own_w = 1.0f - mv.t;
        }
        if (own_w < 0.0f) {
            // 没有在飞的 MoveTrack：若这块砖的移动已结算（跑完且位置就是绝对目标），动画位移同样不该再叠上去
            const bool settled_here = vfx.has_settled_tile_moves && floor >= 0 &&
                static_cast<size_t>(floor) < vfx.settled_tile_moves.size() &&
                vfx.settled_tile_moves[static_cast<size_t>(floor)].has_move;
            own_w = settled_here ? 0.0f : -1.0f;
        }
        if (move_own_w_out) *move_own_w_out = own_w;
        x += dx;
        y += dy;
        if (rot_deg_io) *rot_deg_io += static_cast<float>(drot);
    }

    if (check_rc) for (const auto& rc : vfx.active_recolors) {
        if (!move_hits_floor(floor, rc.start_floor, rc.end_floor, rc.gap_length)) continue;
        if (rc.color_seg != 0 && color_seg_io) {
            *color_seg_io = rc.color_seg;
            if (recolored_out) *recolored_out = false;
        } else if (rc.has_color) {
            if (color_seg_io) *color_seg_io = 0;
            float c0[4], c1[4];
            unpack_col(color, c0);
            unpack_col(rc.color, c1);
            color = pack_col(
                c0[0] + (c1[0] - c0[0]) * rc.t,
                c0[1] + (c1[1] - c0[1]) * rc.t,
                c0[2] + (c1[2] - c0[2]) * rc.t,
                c0[3] + (c1[3] - c0[3]) * rc.t
            );
            if (recolored_out) *recolored_out = true;
        }
        if (rc.has_style) {
            style = rc.style;
        }
        if (rc.has_glow && glow_gain_io) {
            float tg = (std::max)(0.0f, rc.glow / 100.0f);
            *glow_gain_io = *glow_gain_io + (tg - *glow_gain_io) * rc.t;
        }
    }

    // HYPERORBIT_TILEPOS=lo,hi：打印本帧每块砖**最终施加后**的位置（砖单位）/旋转/缩放，
    //   用于拿 temp\N_core_data\data_full\tiles.csv（真值 world÷1.5）逐砖对拍 MoveTrack。
    {
        struct TpRange { int lo = 0, hi = -1; };
        static const TpRange tp = [] {
            TpRange r{};
            if (const char* s = std::getenv("HYPERORBIT_TILEPOS")) std::sscanf(s, "%d,%d", &r.lo, &r.hi);
            return r;
        }();
        if (tp.hi >= 0 && check_mv && floor >= tp.lo && floor <= tp.hi) {
            std::fprintf(stderr, "[TilePos] %d %.4f %.4f rot=%.2f sc=%.3f a=%.3f t=%.4f\n",
                         floor, x, y, rot_deg_io ? static_cast<double>(*rot_deg_io) : 0.0,
                         static_cast<double>(scale), static_cast<double>(opacity),
                         static_cast<double>(dbg_now_ns) * 1e-9);
        }
    }
}

void trigger_tag(const Chart& chart, const std::string& tag, int64_t t_ns, VfxState& st) {
    if (tag.empty() || chart.tagged_actions.empty()) return;
    auto lo = std::lower_bound(chart.tagged_actions.begin(), chart.tagged_actions.end(), tag,
                               [](const TaggedAction& a, const std::string& v) { return a.tag < v; });
    for (auto it = lo; it != chart.tagged_actions.end() && it->tag == tag; ++it) {
        VfxState::OneShot o{};
        o.kind = it->kind;
        o.t0 = t_ns;
        o.t1 = (it->dur_ns > 0) ? (t_ns + it->dur_ns) : t_ns;
        for (int i = 0; i < 6; ++i) { o.f[i] = it->f[i]; o.i[i] = it->i[i]; }
        o.color = it->color;
        o.a = it->a; o.b = it->b;
        o.gap_length = it->gap_length;
        o.ease = it->ease;
        if (st.one_shots.size() < 256) st.one_shots.push_back(o);
    }
}

void dispatch_cond_events(const Chart& chart, int64_t t_ns, VfxState& st) {
    if (chart.cond_events.empty()) return;
    if (t_ns < st.cond_base_ns) {
        reset_runtime_fx(st);
    }
    while (st.cond_cursor < chart.cond_events.size() && chart.cond_events[st.cond_cursor].t_ns <= t_ns) {
        const auto& ce = chart.cond_events[st.cond_cursor];
        if (!ce.perfect.empty()) {
            size_t p = 0;
            while (p <= ce.perfect.size()) {
                size_t sp = ce.perfect.find(' ', p);
                if (sp == std::string::npos) sp = ce.perfect.size();
                if (sp > p) {
                    trigger_tag(chart, ce.perfect.substr(p, sp - p), ce.t_ns, st);
                }
                if (sp == ce.perfect.size()) break;
                p = sp + 1;
            }
        }
        ++st.cond_cursor;
    }
    st.cond_base_ns = t_ns;
}

void reset_runtime_fx(VfxState& st) {
    st.one_shots.clear();
    st.cond_cursor = 0;
    st.cond_base_ns = 0;
}

enum class GenTimeMode : uint8_t {
    None = 0,
    LifeFrom1Wrap100,   // TimeX = 1.0 + sum(dt); if (TimeX > 100) TimeX = 0;
    LifeFrom0Wrap100,   // TimeX = sum(dt); if (TimeX > 100) TimeX = 0;
    LifeFrom1,          // TimeX = 1.0 + sum(dt);
    LifeFrom0,          // TimeX = sum(dt);
    ScaledP0Wrap100,    // TimeX = 1.0 + sum(dt * p[0]); if (TimeX > 100) TimeX = 0;
};

struct GenFilterMeta {
    float def_p[8] = {};
    uint32_t def_col[2] = {0xFFFFFFFFu, 0xFFFFFFFFu};
    GenTimeMode time_mode = GenTimeMode::None;
    uint16_t tex_id = 0;
};

static constexpr GenFilterMeta kGenMeta[] = {
    {}, // GenFirst (placeholder)
    // SRC: CameraFilterPack_Distortion_Aspiration (.ctor: Value=0.8, PosX=0.5, PosY=0.5, Value4=1)
    {{0.8f, 0.5f, 0.5f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Distortion_BlackHole (.ctor: PositionX=0, PositionY=0, Size=0.05, Distortion=30)
    {{0.0f, 0.0f, 0.05f, 30.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Distortion_Water_Drop (.ctor: CenterX=0, CenterY=0, WaveIntensity=1, NumberOfWaves=5)
    {{0.0f, 0.0f, 1.0f, 5.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Vision_Aura (.ctor: Twist=1, PosX=0.5, PosY=0.5, Speed=1, Color=(0.16,0.57,0.19,1))
    //   6.533：IL `ldc.r4 @0x1B94A=0.16 / @0x1B94F=0.57 / @0x1B954=0.19` + `newobj Color @0x1B95E` ⇒ 0x299130FF
    {{1.0f, 0.5f, 0.5f, 1.0f}, {0x299130FFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Vision_AuraDistortion (.ctor: Twist=1, PosX=0.5, PosY=0.5, Speed=1, Color=(0.16,0.57,0.19,1))
    //   6.533：`newobj Color @0x1BB36`（同色）⇒ 0x299130FF
    {{1.0f, 0.5f, 0.5f, 1.0f}, {0x299130FFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Vision_Crystal (.ctor: Value=1, X=1, Y=1, Value4=1)
    {{1.0f, 1.0f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Vision_Drost (.ctor: Intensity=0.4, Speed=1, Value3=1, Value4=1)
    {{0.4f, 1.0f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Vision_Plasma (.ctor: Value=0.6, Value2=0.2, Intensity=15, Value4=1)
    {{0.6f, 0.2f, 15.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Vision_Warp (.ctor: Value=0.6, Value2=0.6, Value3=1, Value4=1)
    {{0.6f, 0.6f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Vision_Warp2 (.ctor: Value=0.5, Value2=0.2, Intensity=1, Value4=1)
    {{0.5f, 0.2f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_AAA_SuperHexagon (.ctor: HexaSize=2.5, _BorderSize=1, _AlphaHexa=1, _SpotSize=2.5, Radius=0.25,
    //   _BorderColor=(0.75,0.75,1,1), _HexaColor=(0,0.5,1,1))
    //   6.533：`newobj Color @0x41A6` ⇒ 0xBFBFFFFF、`newobj Color @0x41C5` ⇒ 0x0080FFFF（原兜底白）
    {{2.5f, 1.0f, 1.0f, 2.5f, 0.25f, 0.0f, 0.0f, 0.0f}, {0xBFBFFFFFu, 0x0080FFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Special_Bubble (.ctor: X=0.5, Y=0.5, Rate=1, Value4=1)
    {{0.5f, 0.5f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Retro_Loading (.ctor: Speed=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Atmosphere_Snow_8bits (.ctor: Threshold=1, Size=64, DirectionX=0, Fade=1)
    {{1.0f, 64.0f, 0.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Oculus_NightVision1 (.ctor: Distortion=1, Vignette=1.3, Linecount=90)
    {{1.0f, 1.3f, 90.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Oculus_NightVision2 (.ctor: FadeFX=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Oculus_NightVision3 (.ctor: Greenness=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Oculus_NightVision5 (.ctor: FadeFX=1, _Size=0.37, _Smooth=0.15, _Dist=0.285)
    {{1.0f, 0.37f, 0.15f, 0.285f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Oculus_ThermaVision (.ctor: Therma_Variation=0.5, Contrast=3, Burn=0, SceneCut=1)
    {{0.5f, 3.0f, 0.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_NightVision_4 (.ctor: FadeFX=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_NightVisionFX (.ctor: OnOff=0, Greenness=1, Vignette=1, Vignette_Alpha=1, Distortion=1, Noise=1, Intensity=-1, Line=1)
    {{0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, -1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Alien_Vision (.ctor: Therma_Variation=0.5, Speed=0.5, Burn=0, SceneCut=1)
    {{0.5f, 0.5f, 0.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_TV_50 (.ctor: Fade=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_TV_Tiles (.ctor: Size=1, Intensity=4, StretchX=0.6, StretchY=0.4, Fade=0.6)
    {{1.0f, 4.0f, 0.6f, 0.4f, 0.6f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_TV_Vcr (.ctor: Distortion=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_TV_Video3D (.ctor: TimeX=1)
    {{}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_FX_Ascii (.ctor: Value=1, Fade=1)
    {{1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_FX_DarkMatter (.ctor: Speed=0.8, Intensity=1, PosX=0.5, PosY=0.5, Zoom=0.33, DarkIntensity=2)
    {{0.8f, 1.0f, 0.5f, 0.5f, 0.33f, 2.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_FX_DigitalMatrix (.ctor: Size=1, ColorR=-1, ColorG=1, ColorB=-1, Speed=1)
    {{1.0f, -1.0f, 1.0f, -1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_FX_DigitalMatrixDistortion (.ctor: Size=1.4, Distortion=2.3, Speed=0.5)
    {{1.4f, 2.3f, 0.5f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_FX_Drunk (.ctor: Value=6, Speed=1, Distortion=0, DistortionWave=0, Wavy=1, Fade=1, ColoredChange=0, ColoredSaturate=1)
    {{6.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_FX_Drunk2 (.ctor: Value=1, Value2=1, Value3=1, Value4=1)
    {{1.0f, 1.0f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_FX_Hexagon (.ctor: TimeX=1)
    {{}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_FX_Hexagon_Black (.ctor: Value=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_FX_Hypno (.ctor: Speed=1, Red=0, Green=1, Blue=1)
    {{1.0f, 0.0f, 1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_FX_InverChromiLum (.ctor: TimeX=1)
    {{}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_FX_Plasma (.ctor: Value=6)
    {{6.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_FX_Screens (.ctor: Tiles=8, Speed=0.25, PosX=0, PosY=0, color=(0,1,1,1))
    //   6.533：`newobj Color @0x13B3B` ⇒ 0x00FFFFFF（原兜底白）
    {{8.0f, 0.25f, 0.0f, 0.0f}, {0x00FFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_FX_superDot (.ctor: TimeX=1)
    {{}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_FX_8bits (.ctor: ResolutionX=160, ResolutionY=240, Brightness=0)
    {{160.0f, 240.0f, 0.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_CellShading (.ctor: EdgeSize=0.1, ColorLevel=4)
    {{0.1f, 4.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_CellShading2 (.ctor: EdgeSize=0.1, ColorLevel=4, Blur=1)
    {{0.1f, 4.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_Crosshatch (.ctor: Width=2)
    {{2.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_Curve (.ctor: Size=1)
    {{1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_EnhancedComics (.ctor: DotSize=0.15, _ColorR=0.9, _ColorG=0.4, _ColorB=0.4, _Blood=0.5, _SmoothStart=0.02, _SmoothEnd=0.1, ColorRGB=red)
    {{0.15f, 0.9f, 0.4f, 0.4f, 0.5f, 0.02f, 0.1f}, {0xFFFF0000u, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_Manga (.ctor: DotSize=4.72)
    {{4.72f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_Manga_Color (.ctor: DotSize=1.6)
    {{1.6f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_Manga_Flash (.ctor: Size=1, Speed=5, PosX=0.5, PosY=0.5, Intensity=1)
    {{1.0f, 5.0f, 0.5f, 0.5f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Drawing_Manga_Flash_Color (.ctor: Size=1, Speed=5, PosX=0.5, PosY=0.5, Intensity=1,
    //   Color=(0,0.7,1,1))
    //   6.533：`newobj Color @0x10488` ⇒ 0x00B2FFFF（原兜底白）
    {{1.0f, 5.0f, 0.5f, 0.5f, 1.0f}, {0x00B2FFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Drawing_Manga_FlashWhite (.ctor: Size=1, Speed=5, PosX=0.5, PosY=0.5, Intensity=1)
    {{1.0f, 5.0f, 0.5f, 0.5f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Drawing_Manga2 (.ctor: DotSize=4.72)
    {{4.72f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_Manga3 (.ctor: DotSize=4.72)
    {{4.72f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_Manga4 (.ctor: DotSize=4.72)
    {{4.72f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_Manga5 (.ctor: DotSize=4.72)
    {{4.72f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Drawing_NewCellShading (.ctor: Threshold=0.2)
    {{0.2f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_AAA_WaterDrop (.ctor: TimeX=1, Distortion=8, SizeX=1, SizeY=0.5, Speed=1)
    {{8.0f, 1.0f, 0.5f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
    // SRC: CameraFilterPack_Drawing_BluePrint (.ctor: Pencil_Size=0.0008, Pencil_Correction=0.76, Intensity=1, Speed_Animation=1, Corner_Lose=0.5, Fade_Paper_to_BackColor=0.2, Fade_With_Original=1, Pencil_Color=white, Back_Color=(0.175,0.402,0.687,1))
    {{0.0008f, 0.76f, 1.0f, 1.0f, 0.5f, 0.2f, 1.0f}, {0xFFFFFFFFu, 0xFF2D67AFu}, GenTimeMode::LifeFrom1Wrap100, 1},
    // SRC: CameraFilterPack_Drawing_Paper (.ctor: Pencil_Size=0.0008, Pencil_Correction=0.76, Intensity=1, Speed_Animation=1, Corner_Lose=0.5, Fade_Paper_to_BackColor=0, Fade_With_Original=1, Pencil_Color=(0.156,0.3,0.738,1), Back_Color=white)
    {{0.0008f, 0.76f, 1.0f, 1.0f, 0.5f, 0.0f, 1.0f}, {0xFF284DBCu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 2},
    // SRC: CameraFilterPack_Drawing_Paper2 (.ctor: Pencil_Size=0.0008, Pencil_Correction=0.76, Intensity=1, Speed_Animation=1, Corner_Lose=0.85, Fade_Paper_to_BackColor=0, Fade_With_Original=1, Pencil_Color=(0,0.371,0.78,1), Back_Color=white)
    {{0.0008f, 0.76f, 1.0f, 1.0f, 0.85f, 0.0f, 1.0f}, {0xFF005FC7u, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 3},
    // SRC: CameraFilterPack_Drawing_Paper3 (.ctor: Pencil_Size=0.00125, Pencil_Correction=0.35, Intensity=1, Speed_Animation=1, Corner_Lose=1, Fade_Paper_to_BackColor=0, Fade_With_Original=1, Pencil_Color=(0,0,0,0), Back_Color=white)
    {{0.00125f, 0.35f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f}, {0x00000000u, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 4},
    // SRC: CameraFilterPack_EyesVision_1 (.ctor: _EyeWave=15, _EyeSpeed=1, _EyeMove=2, _EyeBlink=1)
    {{15.0f, 1.0f, 2.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 5},
    // SRC: CameraFilterPack_EyesVision_2 (.ctor: _EyeWave=15, _EyeSpeed=1, _EyeMove=2, _EyeBlink=1)
    {{15.0f, 1.0f, 2.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 6},
    // SRC: CameraFilterPack_OldFilm_Cutting1 (.ctor: Luminosity=1.5, Vignette=1, Negative=0, Speed=1)
    {{1.5f, 1.0f, 0.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 7},
    // SRC: CameraFilterPack_OldFilm_Cutting2 (.ctor: Luminosity=1, Vignette=1, Negative=0, Speed=5)
    {{1.0f, 1.0f, 0.0f, 5.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 8},
    // SRC: CameraFilterPack_TV_BrokenGlass (.ctor: LightReflect=0.002, Broken_Small=0, Broken_Medium=0, Broken_High=0, Broken_Big=1)
    {{0.002f, 0.0f, 0.0f, 0.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 9},
    // SRC: CameraFilterPack_TV_BrokenGlass2 (.ctor: Bullet_4=1, others=0)
    {{0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 10},
    // SRC: CameraFilterPack_TV_Horror (.ctor: Fade=1, Distortion=1)
    {{1.0f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 11},
    // 6.531：g8 缺失项 4 支（真值 .ctor 见 impl_spec_twist_flip_water.md §1.4/§2.3/§3.4/§4.4）
    // SRC: CameraFilterPack_Distortion_Twist (.ctor: TimeX=1, CenterX=0.5, CenterY=0.5, Distortion=1, Size=1)
    //   PS 不读 _TimeX ⇒ GenTimeMode::None
    {{1.0f, 0.5f, 0.5f, 1.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_Distortion_Twist_Square (.ctor: CenterX=0.5, CenterY=0.5, Distortion=0.5, Size=0.25)
    {{0.5f, 0.5f, 0.5f, 0.25f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack_FlipScreen (.ctor: FlipX=0, FlipY=0)；UpdateState: flipX||flipY 才 enable
    {{0.0f, 0.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::None, 0},
    // SRC: CameraFilterPack Light_Water 旧版 (.ctor: TimeX=1, Alpha=0.07, Distance=10, Size=4)
    //   时间口径：TimeX += dt·Speed(0.4)，>100 归 0（本实现按 LifeFrom1Wrap100，未乘 Speed ⇒ 遗留）
    {{0.07f, 10.0f, 4.0f}, {0xFFFFFFFFu, 0xFFFFFFFFu}, GenTimeMode::LifeFrom1Wrap100, 0},
};

static void eval_filters_from_list(const std::vector<FilterEvent>& events, int64_t t_ns, int target_plane, VfxState& out) {
    // SetFilter / SetFilterAdvanced
    for (size_t i = 0; i < static_cast<size_t>(FilterType::Count); ++i) {
        // 6.276：Fisheye 的"关掉"值不是 0 —— 着色器以 _Distortion=0.5 为中性点（t=_Distortion-0.5，
        //   t=0 → 恒等），而 intensity=0 落地 Distortion=0 → t=-0.5 仍有枕形畸变。
        //   原版实测（charts\filters\all_filters.adofoi）：I=0 meanabs=68.50、I=50 与基准逐字节相同。
        //   ⇒ 关闭态必须回到 0.5，否则"关滤镜"会变成"上滤镜"。
        // Waves 同理——wave_1.asm 里 W=WaveIntensity 直接进 sin/cos 相位，
        //   W=0 仍产生 0.005*cos(-10*(0.10tx+v)) 的位移（原版 I=0 段 meanabs=4.93），所以用 -1 表示关闭。
        // 6.523：LightWater 同理，但真值来源是**组件开关**而不是强度——Light_Water2.OnRenderImage
        //   （temp\evidence\lightwater_il.txt）没有任何强度哨兵，只有 `SCShader != null` 就无条件 Blit；
        //   ffxSetFilterPlus.SetFilter 是 `monoBehaviour.enabled = fEnable; if (!fEnable) return;`
        //   ⇒ 原版 LightWater 的开关态完全由 **enabled** 决定、关态**不写** Intensity（残留旧值）。
        //   组件默认 disabled（172 s 运行时 dump：LightWater=1.110 但 en=False）⇒ 从未被事件碰过时
        //   必须视为关闭。用 -1 表示关闭（与 Waves 同款）。
        float nv = 0.0f;
        if (i == static_cast<size_t>(FilterType::Fisheye)) nv = 0.5f;
        else if (i == static_cast<size_t>(FilterType::Waves)) nv = -1.0f;
        else if (i == static_cast<size_t>(FilterType::LightWater)) nv = -1.0f;
        out.filter_val[i] = nv;
    }
    out.blur_movie = 0.0f;
    out.blur_radius = 0.0f;
    out.blur_factor = 200.0f;
    out.blur_fast = 1.0f;
    out.tvnoise_on = false;
    out.tvnoise_fade = 1.0f;
    out.tvnoise_add = 0.0f;
    out.tvnoise_dist = 0.0f;
    out.tvnoise_time = 0.0f;
    out.radial_blur = 0.0f;
    out.radial_mov_x = 0.5f;
    out.radial_mov_y = 0.5f;
    out.radial16_blur = 0.0f;
    out.radial16_mov_x = 0.5f;
    out.radial16_mov_y = 0.5f;
    out.gtherma_on = false;
    out.gtherma_switch = 1.0f;
    out.gtherma_fade = 0.0f;
    out.gneon_on = false;
    out.gneon_switch = 1.0f;
    out.gneon_fade = 0.0f;
    int64_t tv_t0_ns = 0;
    bool tv_seen = false;
    int64_t hue_t0_ns = 0;
    bool hue_seen = false;
    // 6.356：Compression 的 _TimeX 是"边开边累加"（原版 OnRenderImage: TimeX += deltaTime），
    //   与 hue/arcade 那种"从最近一次开启算起"不同 —— _filters.txt 三点实测 2.5076 / 5.5042 / 8.4934
    //   正好是 1 + 各段启用时长之和（1.5 / 4.5 / 7.5）。这里按区间累加还原。
    int64_t comp_acc_ns = 0;
    int64_t comp_on_t = -1;
    // 6.443：TV_Videoflip 的 _TimeX 同 Compression 口径（1 + Σ启用时长，>100 归零）
    int64_t tflip_acc_ns = 0;
    int64_t tflip_on_t = -1;
    // 6.444：Distortion_Flush 的 _TimeX 同口径
    int64_t flush_acc_ns = 0;
    // 6.449：FX_ZebraColor 的 _TimeX 同口径（1 + Σ启用时长，>100 归零）
    int64_t zebra_on_t = -1;
    int64_t zebra_acc_ns = 0;
    // 6.450/6.451：Circle/HV 的 PS 不读 _TimeX，无需区间累加（Tunnel 复用再补）
    int64_t flush_on_t = -1;
    // 6.386：Waves 的 _TimeX —— _filters.txt 实测 t=13 ⇒ 5.006、t=17 ⇒ 8.003，
    //   等于「首个 Waves 启用时刻（谱里 t=8 = floor 5）起算的启用时长」，**不含 +1**。
    //   这里按区间累加还原（与 Compression 同机制，只是不带 1.0 基线）。
    int64_t waves_acc_ns = 0;
    int64_t waves_on_t = -1;
    // 6.393：LightWater 的 _TimeX（原版 OnRenderImage：`TimeX += deltaTime; if (TimeX > 100) TimeX = 0`，
    //   .ctor 初值 1.0 ⇒ 与 Compression 同口径但要 +1 基线）
    int64_t lw_acc_ns = 0;
    int64_t lw_on_t = -1;
    int64_t bn_acc_ns = 0;   // 6.404：Blur_Noise 的 _TimeX 累加
    int64_t bn_on_t = -1;
    int64_t gb_on_t = -1;    // 6.420：FX_8bits_gb 首次被添加时刻（_TimeX = 1 + 自此刻起的时长）
    int64_t fxscan_on_t = -1; // 6.426：FX_Scan 首次被添加时刻（同一套 _TimeX 模型）
int64_t tvo_on_t = -1;  // 6.416：TV_Old 首次被添加的时刻（T = 1 + 自此刻起的连续时长，禁用不清零）
    int64_t tar_acc_ns = 0;  // 6.405：TV_Artefact 的 _TimeX 累加
    int64_t tar_on_t = -1;
    [[maybe_unused]] int64_t ctv_acc_ns = 0;  // 6.406：TV_Chromatical 的 _TimeX 累加（初值 0，×2）
    int64_t ctv_on_t = -1;
    int64_t dd_on_t = -1;
    int64_t gen_acc_ns[VfxState::kGenFilterCap]{};
    int64_t gen_on_t[VfxState::kGenFilterCap];
    for (size_t g = 0; g < VfxState::kGenFilterCap; ++g) {
        gen_on_t[g] = -1;
        out.gen[g] = VfxState::GenFilterSlot{};
        if (g < std::size(kGenMeta)) {
            for (int k = 0; k < 8; ++k) out.gen[g].p[k] = kGenMeta[g].def_p[k];
            out.gen[g].col[0] = kGenMeta[g].def_col[0];
            out.gen[g].col[1] = kGenMeta[g].def_col[1];
            out.gen[g].tex_id = kGenMeta[g].tex_id;
        }
    }
    int64_t tvh_on_t = -1;
    int64_t dfg_on_t = -1;
    int64_t dd2_on_t = -1;
    // 6.534：Dream2 / TV_VHS 的 _TimeX 改成「1 + Σ启用时长」（与 Compression/TV_Artefact 同口径）。
    //   真值 il_6534_d2_tvh.txt：两个组件的 OnRenderImage 都是
    //     `TimeX += deltaTime; if (TimeX > 100) TimeX = 0; SetFloat("_TimeX", TimeX)`，
    //   即 **只在启用期间累加**、禁用时冻结、重新启用接着走。旧实现用 `1 + (t − on_t)`：
    //     · Dream2 禁用时不清 on_t ⇒ 重新启用后把禁用那段也算进去（超前）
    //     · TV_VHS 禁用时 on_t 清 −1 ⇒ 重新启用从 1 重来（丢掉已累计）
    //   两者都与 IL 不符，改成 acc（禁用时把本段折进 acc）。
    int64_t dd2_acc_ns = 0;
    int64_t tvh_acc_ns = 0;
    int64_t tvq_on_t = -1;        // 6.413：TV_Noise 的段起        // 6.412：Dream2 的段起        // 6.411：Distortion_Flag 的段起        // 6.410：TV_VHS 的段起（_TimeX = 1 + 本段秒）        // 6.409：Distortion_Dream 的段起（_TimeX = 1 + 本段秒；实测跨段累加更差）
    int64_t gl2_on_t = -1;       // 6.408：FX_Glitch2 的段起
    int64_t tvd_on_t = -1;       // 6.407：TV_Distorted 的段起（TimeX 每段从 1 起）
    // 6.358：TV_LED 的 _TimeX 与 Compression 同语义（1 + Σ启用时长），另需 _Size = RoundToInt(5fI)
    int64_t led_acc_ns = 0;
    int64_t led_on_t = -1;
    int64_t bliz_acc_ns = 0;   // 6.362：Blizzard 的 _TimeX 区间累加
    int64_t bliz_on_t = -1;
    int64_t rain_acc_ns = 0;   // 6.364：Rain 的 _TimeX 区间累加（同口径）
    int64_t rain_on_t = -1;
    int64_t funk_acc_ns = 0;   // 6.395：Funk 的 _TimeX 区间累加（1 + Σ启用时长）
    int64_t funk_on_t = -1;
    int64_t e80_acc_ns = 0;    // 6.395：EightiesTV(TV_80) 同口径
    int64_t e80_on_t = -1;
    uint8_t filter_from_adv[static_cast<size_t>(FilterType::Count)]{};
    // 6.535：advanced / legacy 缺省语义分路（本轮核心）
    //   真值 `temp\evidence\adofai_src\ffxSetFilterAdvancedPlus.cs`：
    //     · L167 `bool flag = initializedFilters[targetObject].Contains(filterName)` —— 「这个 (目标, 滤镜)
    //       以前跑过 StartEffect 没有」，不是"本帧第一次"；L326 在每次 StartEffect 末尾 Add（enabled=false 也 Add）。
    //     · L197 `bool flag8 = !filterProperties.TryGetValue(field.Name, out value3)` —— 本次事件有没有给这个键。
    //     · L205（float）/L235（int）：`num3 = (!flag8) ? value/unit : (flag ? num2 : 0f)`，
    //       `num2` = 组件字段**当前值** ⇒ **首启缺 prop 写 0、已初始化缺 prop 保持当前值**。
    //       Color 的对应式是 L265 `(flag ? color : Color.white)`、Vector2 是 L299 `Vector2.zero`。
    //     · L163-166 `if (disableOthers) ResetFilters(targetObject, resetAll:false)`：把**别的**用过的组件
    //       `enabled=false` 且字段回滚到 `filterOriginalValues`（= 首次 StartEffect 时的值 = `.ctor` 缺省）；
    //       `resetAll:false` **不清 initializedFilters** ⇒ 回滚后再启用且缺 prop 时取到的是 `.ctor` 值。
    //     · legacy `ffxSetFilterPlus.SetFilter(f, en, intensity)` 才是"缺 prop 就走 `.ctor` 缺省"。
    //   ⇒ 我方：`adv_sem` 为真时按三态取值（given / 0 / current），否则维持既有 `.ctor` 口径。
    //   环境变量 `HYPERORBIT_ADV_LEGACY_DEFAULTS=1` 强制走旧口径（对照用）。
    constexpr size_t kFidCap = static_cast<size_t>(FilterType::Count);
    bool adv_started[kFidCap]{};
    bool adv_reset[kFidCap]{};   // 被 disableOthers 回滚到 .ctor 过的标记
    const bool kAdvLegacyDefaults = EngineConfig::get().raw("HYPERORBIT_ADV_LEGACY_DEFAULTS") != nullptr;
    for (const auto& fe : events) {
        if (fe.t_ns > t_ns) break;
        if (target_plane >= 0 && fe.plane != target_plane) continue;
        float u = eval_progress(t_ns, fe.t_ns, fe.duration_ns, fe.ease);
        const size_t fid_i = static_cast<size_t>(fe.filter_id);
        const bool adv_sem = (fe.advanced != 0) && !kAdvLegacyDefaults;
        const bool adv_started_before = (fid_i < kFidCap) ? adv_started[fid_i] : false;
        const bool adv_reset_before = (fid_i < kFidCap) ? adv_reset[fid_i] : false;
        // 三态取值：given（本次给了）/ 0（advanced 首启没给）/ current 或 .ctor（已初始化过没给）
        auto ap = [&](bool provided, float given, float ctor_def, float current) -> float {
            if (!adv_sem) return provided ? given : ctor_def;
            if (provided) return given;
            if (!adv_started_before) return 0.0f;
            return adv_reset_before ? ctor_def : current;
        };
        if (fe.advanced && fid_i < kFidCap) { adv_started[fid_i] = true; adv_reset[fid_i] = false; }
        if (EngineConfig::get().fdbg) {
            std::fprintf(stderr, "[Fev] t=%.3f id=%u int=%g en=%d disoth=%d dur=%.2f u=%.3f\n",
                         static_cast<double>(fe.t_ns) / 1e9, static_cast<unsigned>(fe.filter_id),
                         static_cast<double>(fe.intensity), static_cast<int>(fe.enabled),
                         static_cast<int>(fe.disable_others),
                         static_cast<double>(fe.duration_ns) / 1e9, static_cast<double>(u));
        }
        if (fe.filter_id > 0 && fe.filter_id < static_cast<uint8_t>(FilterType::Count) &&
            out.filter_rank[fe.filter_id] == 0) {
            out.filter_rank[fe.filter_id] = static_cast<uint16_t>(++out.filter_rank_next);
        }
        if (fe.disable_others && (target_plane >= 0 || fe.plane == 1)) {
            for (size_t i = 0; i < static_cast<size_t>(FilterType::Count); ++i) {
                // 6.276：重置方向必须朝"恒等值"而不是 0（Fisheye 的恒等值是 0.5，见上面 init 注释）。
                // Waves 的"关"是 -1（wave_1.asm 里 W=0 仍产生 0.005*sin 位移，见 init 注释），
                //   重置到 0 会让 Waves 在从未启用过的时段被当成"已启用、强度 0"整屏抖动 ±0.014 UV。
                // 6.523：LightWater 的"关"也是 -1（组件 disabled 即关闭，见 init 注释）。
                float n = (i == static_cast<size_t>(FilterType::Fisheye)) ? 0.5f
                        : (i == static_cast<size_t>(FilterType::Waves)) ? -1.0f
                        : (i == static_cast<size_t>(FilterType::LightWater)) ? -1.0f
                        : 0.0f;
                // 6.520：WideScreenHorizontal 不受 disableOthers 波及。
                //   真值：13.62 s（≈floor 43）原版 CameraFilterPack_TV_WideScreenHorizontal 仍 en=True、
                //   _Value=0.5345（来自 floor 3 的 True 事件），而谱面 floor 3/87 有多条
                //   disableOthers=true（含 advanced 的 AAA_SuperComputer false）。旧代码把这支一起
                //   归零 ⇒ 上下黑边（约 23% 高）整段丢失，画面因此比原版亮一大截。
                if (i != fe.filter_id && filter_from_adv[i] == fe.advanced)
                    out.filter_val[i] = n + (out.filter_val[i] - n) * (1.0f - u);
                // 6.535：被 disableOthers 波及到的滤镜，字段按原版回滚到 `.ctor` 缺省
                //   （ffxSetFilterAdvancedPlus.cs:163-166 → ResetFilters(resetAll:false) → ResetFilterValues）
                if (adv_sem && i != fe.filter_id && adv_started[i]) adv_reset[i] = true;
            }
            // SRC: ffxSetFilterAdvancedPlus.cs:163-166 vs ffxSetFilterPlus.cs:70-84 ——
            //   legacy 与 advanced 各自只 Reset 自己模块用过的组件。
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::NoiseTV3)) {
                out.tvnoise_on = false;
                out.tvnoise_add *= (1.0f - u);
                out.tvnoise_dist *= (1.0f - u);
                out.tvnoise_fade += (1.0f - out.tvnoise_fade) * u;   // 回到「无效果」
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Aberration)) out.chroma_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::PlanetMars)) {
                out.mars_on = false;
                out.mars_fade = 0.0f;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::BrightContrastSat)) {
                out.bcs_on = false;
            }
            if (fe.filter_id != static_cast<uint8_t>(FilterType::Arcade)) {
                if (fe.advanced) out.arcade_on_adv = false;
                else out.arcade_on_leg = false;
                out.arcade_on = out.arcade_on_leg || out.arcade_on_adv;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Blur)) out.blur_movie = 0.0f;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::RadialBlur)) out.radial_blur = 0.0f;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::RadialBlur16)) out.radial16_blur = 0.0f;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::GradTherma)) {
                out.gtherma_on = false;
                out.gtherma_fade = 0.0f;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::GradNeon)) {
                out.gneon_on = false;
                out.gneon_fade = 0.0f;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::BlurHole)) out.bh_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::OldMovie2)) {
                out.om2_on = false;
                out.om2_fade = 0.0f;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::GlowColor)) {
                out.glow_color_on = false;
                out.glow_color_int = 0.0f;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Glow)) {
                out.glow_on = false;
                out.glow_int = 0.0f;
            }
            // 6.520：**废止** 6.82 的"H 被 disableOthers 永久闩锁"（原 vfx.h ws_h_block）。
            //   13.62 s 运行时真值：谱面里 3 号砖有 SetFilterAdvanced(AAA_SuperComputer, false,
            //   disableOthers=true)，按旧闩锁我方 H 立刻关死；但原版同刻
            //   CameraFilterPack_TV_WideScreenHorizontal 仍是 en=True（_Value=0.5345），
            //   且画面上下带确实全黑（TM/BM patch = 0,3,5 / 1,3,4）。
            //   ⇒ disableOthers 不会关掉 WideScreenHorizontal，H 只跟随自己的 enabled 事件。
            out.ws_h_block = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::WideScreenV)) out.ws_v_on = false;
            // 6.356：Sharpen / Compression 只注册在 legacy 的 filterToComp（scrVfxPlus.cs:122-149），
            //   所以只有 legacy 的 disableOthers 会关掉它们。
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Sharpen)) out.sharpen_on = false;
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Compression)) out.comp_on = false;
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Neon)) out.neon_on = false;
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::LED)) out.led_on = false;
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Blizzard)) out.bliz_on = false;
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Static)) out.static_on = false;
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::LightWater)) out.lw_on = false;
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Funk)) out.funk_on = false;
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::EightiesTV)) out.e80_on = false;
            if (filter_from_adv[static_cast<size_t>(FilterType::Rain)] == fe.advanced &&
                fe.filter_id != static_cast<uint8_t>(FilterType::Rain)) out.rain_on = false;
            if (filter_from_adv[static_cast<size_t>(FilterType::VHS)] == fe.advanced &&
                fe.filter_id != static_cast<uint8_t>(FilterType::VHS)) {
                out.vhs_on = false;
                out.vhs_vintage = false;
            }
            if (filter_from_adv[static_cast<size_t>(FilterType::Glitch)] == fe.advanced &&
                fe.filter_id != static_cast<uint8_t>(FilterType::Glitch)) out.glitch_on = false;
            // 6.383 + 补全：advanced 模块注册的所有滤镜，disableOthers=true 时一并清零
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::EdgeEdge)) out.edge_edge_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorSwitching)) out.cs_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorsRgbClamp)) out.rgbc_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ExtraRotation)) out.er_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Dissipation)) out.diss_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FullColors)) out.fc_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ElectricGradient)) out.eg_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::VisionTunnel)) out.tun_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::EarthQuake)) out.eq_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::SuperComputer)) out.sc_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorsBrightness)) out.cbright_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::BleachBypass)) out.cbleach_on = false;
            if (fe.advanced &&
                fe.filter_id != static_cast<uint8_t>(FilterType::EdgeBlackLine) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::EdgeGolden) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::EdgeSobel) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::EdgeSigmoid)) {
                out.edge_on = false;
                out.edge_fade = 0.0f;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::TVOld)) out.tvold_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::TVRgb)) out.tvrgb_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DrawingLaplacian)) {
                out.lap_on = false;
                out.lap_fade = 0.0f;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FX8bitsGb)) out.gb_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DrawingToon)) out.toon_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DrawingComics)) out.comics_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DrawingLines)) out.dlines_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FXGrid)) out.fxgrid_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FXScan)) out.fxscan_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorsThreshold)) out.thr_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorsAdjustColorRGB)) out.cargb_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorRGBMul)) out.rgbmul_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FXMirrorFlag)) out.mirror_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorsDarkColor)) out.dc_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorYUV)) out.yuv_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorsHSV)) out.hsv_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DistortionHeat)) out.heat_on = false;
            if (fe.advanced) {
                for (size_t g = 0; g < VfxState::kGenFilterCap; ++g) {
                    const uint8_t gid = static_cast<uint8_t>(static_cast<size_t>(FilterType::GenFirst) + g);
                    if (fe.filter_id != gid) {
                        out.gen[g].on = false;
                        if (gen_on_t[g] >= 0) { gen_acc_ns[g] += fe.t_ns - gen_on_t[g]; gen_on_t[g] = -1; }
                    }
                }
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FilmColorPerfection)) out.fcp_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DistortionBigFace)) out.bf_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DistortionLens)) out.lens_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FXSpot)) out.spot_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::TVVideoflip)) out.tvflip_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DistortionFlush)) out.flush_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FXDotCircle)) out.dotc_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FlyVision)) out.fly_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FXZebraColor)) out.zebra_on = false;
            if (fe.advanced &&
                fe.filter_id != static_cast<uint8_t>(FilterType::WideScreenCircle) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::WideScreenHV)) {
                out.vig_on = false;
            }
            if (fe.advanced) out.vigh_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorsNewPosterize)) out.np_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorNoise)) out.cnoise_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::BlurDither2x2)) out.cdith_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::BlurNoise)) out.bnoise_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::TVArtefact)) out.tar_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::TVChromatical)) out.ctv_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::TVDistorted)) out.tvd_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::TVNoise)) out.tvq_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DistortionDream2)) {
                // 6.534：关掉时把本段折进 acc（原版 TimeX 只在启用期间累加）
                if (out.dd2_on && dd2_on_t >= 0) {
                    dd2_acc_ns += std::max<int64_t>(0, fe.t_ns - dd2_on_t);
                    dd2_on_t = -1;
                }
                out.dd2_on = false;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DistortionFlag)) out.dfg_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::TVVhs)) {
                if (out.tvh_on && tvh_on_t >= 0) {
                    tvh_acc_ns += std::max<int64_t>(0, fe.t_ns - tvh_on_t);
                    tvh_on_t = -1;
                }
                out.tvh_on = false;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DistortionDream)) out.dd_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FXGlitch2)) out.gl2_on = false;
            if (fe.advanced &&
                fe.filter_id != static_cast<uint8_t>(FilterType::GradAnsi) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::GradDesert) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::GradFire) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::GradHue) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::GradStripe) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::GradTech)) {
                out.g2_on = false;
                out.g2_fade = 0.0f;
            }
        }
        if (fe.filter_id > 0 && fe.filter_id < static_cast<uint8_t>(FilterType::Count)) {
            filter_from_adv[fe.filter_id] = fe.advanced;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::OldMovie2)) {
            if (fe.enabled) {
                float tfps = ap(fe.cp_radius >= 0.0f, fe.cp_radius / 100.0f, 15.0f, out.om2_fps);
                float tcon = ap(fe.cp_factor >= 0.0f, fe.cp_factor / 100.0f, 1.0f, out.om2_contrast);
                float tbrn = ap(fe.cp_aber >= 0.0f, fe.cp_aber / 100.0f, 0.0f, out.om2_burn);
                float tsc  = ap(fe.cp_zoomfade >= 0.0f, fe.cp_zoomfade / 100.0f, 1.0f, out.om2_scenecut);
                // 2026-12-17：原版无 props 的 OldMovie2 帧与无滤镜基线逐字节相同（mean 111.1）⇒ 缺省 fade = 0
                // 6.534 IL 定案（temp\audit\evidence_6534_blurhole_oldmovie.md §2）：`.ctor` @0x1A30C 确实
                //   `ldc.r4 1.0` 给 `Fade`，但 OnRenderImage 每帧 `SetFloat("_Fade", Fade)`（@0x1A26F/1A275/1A27A）
                //   推的值来自 advanced 装配层：ffxSetFilterAdvancedPlus.StartEffect L205
                //   `num3 = flag ? num2 : 0f` ⇒ **事件没传 Fade 且首挂时写 0**，ctor 的 1.0 到不了材质。
                //   shader 侧 om2_fade=0 时整块跳过 / lerp(col, sep·vig, 0)=col 直通 ⇒ 兜底 0.0 正确，勿改成 1.0。
                float tfd  = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 0.0f, out.om2_fade);
                if (!out.om2_on) {
                    out.om2_fps = tfps; out.om2_contrast = tcon; out.om2_burn = tbrn;
                    out.om2_scenecut = tsc; out.om2_fade = tfd;
                    out.om2_t0_ns = fe.t_ns;
                } else {
                    out.om2_fps += (tfps - out.om2_fps) * u;
                    out.om2_contrast += (tcon - out.om2_contrast) * u;
                    out.om2_burn += (tbrn - out.om2_burn) * u;
                    out.om2_scenecut += (tsc - out.om2_scenecut) * u;
                    out.om2_fade += (tfd - out.om2_fade) * u;
                }
                out.om2_on = true;
            } else {
                out.om2_fade += (0.0f - out.om2_fade) * u;
                if (u >= 1.0f || out.om2_fade < 1e-4f) {
                    out.om2_on = false;
                    out.om2_fade = 0.0f;
                }
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::BlurHole)) {
            // 6.535 ⑤ 判据（temp\audit\evidence_6535_bh_center_branch.md §⑤，IL 硬证）：走单趟还是四趟
            //   **只看事件 filter 名解析到哪个组件类**，与属性组合无关：
            //     · `CameraFilterPack_Blur_BlurHole`  → Shader.Find("BlurHole")           = 资产 @2803（单 pass）
            //     · `CameraFilterPack_Blur_Tilt_Shift_Hole` → "BlurTiltShift_Hole" = @2659/@2760（四趟，
            //       且组件内 FastFilter>1 才真跑四趟乒乓；FastFilter<=1 直通单 Blit）
            //   ⇒ chart.cpp 已经把类信息编成 `cp_hole`（filter 名含 Tilt_Shift_Hole 才置 1），
            //     这里显式落成状态：hole 支写 `bh_alpha_in = −1` ⇒ shader `bh_four_pass = (bh_alpha_in < −0.5)`。
            //   两套槽位表（EXACT）写在 src\shaders\post.hlsl 的 BlurHole 段注释里（2803 单趟 / 2659 四趟）。
            if (fe.enabled) {
                float tsz = ap(fe.cp_radius >= 0.0f, fe.cp_radius / 100.0f, 10.0f, out.bh_size);
                float trad = ap(fe.cp_factor >= 0.0f, fe.cp_factor / 100.0f, 0.25f, out.bh_radius);
                float tspot = ap(fe.cp_aber >= 0.0f, fe.cp_aber / 100.0f, 1.0f, out.bh_spot);
                // 6.535：Center 走 ap()（ctor 缺省 0.5；advanced 首启未给 ⇒ 0，已启动 ⇒ 保持当前）
                float tcx = ap(fe.cp_movx >= 0.0f, fe.cp_movx, 0.5f, out.bh_cx);
                float tcy = ap(fe.cp_movy >= 0.0f, fe.cp_movy, 0.5f, out.bh_cy);
                // 2026-12-17：原版无 props 的 BlurHole 帧与无滤镜基线逐字节相同（mean 111.1）⇒ 缺省 alpha = 0
                // 6.534 IL 定案（temp\audit\evidence_6534_blurhole_oldmovie.md §1）：字段 `_AlphaBlur` 的
                //   `.ctor` @0x98B3 是 `ldc.r4 1.0`，但 OnRenderImage 每帧 `SetFloat("_Alpha", _AlphaBlur)`
                //   （@0x97E5/97EB/97F0，**字段名 ≠ uniform 名**）推的是 advanced 装配层算出的值：
                //   ffxSetFilterAdvancedPlus.StartEffect L205 `num3 = flag ? num2 : 0f` ⇒ 事件未传
                //   `_AlphaBlur` 且首挂时写 0，ctor 的 1.0 永远到不了材质。shader `_Alpha=0` 时
                //   `lerp(binner, bacc, 0) = col` 直通 ⇒ 兜底 0.0 正确，勿改成 1.0。
                float tab = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 0.0f, out.bh_alpha);
                // 6.533：hole 支由显式标志判定（原为 cp_zoomfade = −100 哨兵，会被 clamp 抹平）
                float tabi = fe.cp_hole ? -1.0f
                                        : ap(fe.has_zoomfade && fe.cp_zoomfade >= 0.0f,
                                             fe.cp_zoomfade / 100.0f, 0.0f, out.bh_alpha_in);
                if (!out.bh_on) {
                    out.bh_size = tsz; out.bh_radius = trad; out.bh_spot = tspot;
                    out.bh_cx = tcx; out.bh_cy = tcy; out.bh_alpha = tab; out.bh_alpha_in = tabi;
                } else {
                    out.bh_size += (tsz - out.bh_size) * u;
                    out.bh_radius += (trad - out.bh_radius) * u;
                    out.bh_spot += (tspot - out.bh_spot) * u;
                    out.bh_cx += (tcx - out.bh_cx) * u;
                    out.bh_cy += (tcy - out.bh_cy) * u;
                    out.bh_alpha += (tab - out.bh_alpha) * u;
                    out.bh_alpha_in += (tabi - out.bh_alpha_in) * u;
                }
                out.bh_on = true;
            } else {
                out.bh_alpha += (0.0f - out.bh_alpha) * u;
                out.bh_alpha_in += (0.0f - out.bh_alpha_in) * u;
                if (u >= 1.0f || (out.bh_alpha < 1e-4f && out.bh_alpha_in < 1e-4f)) {
                    out.bh_on = false;
                    out.bh_alpha = 0.0f;
                    out.bh_alpha_in = 0.0f;
                }
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::RadialBlur)) {
            float target = fe.enabled ? (fe.intensity / 100.0f) : 0.0f;
            out.radial_blur += (target - out.radial_blur) * u;
            out.radial_mov_x = ap(fe.cp_movx >= 0.0f, fe.cp_movx, 0.5f, out.radial_mov_x);
            out.radial_mov_y = ap(fe.cp_movy >= 0.0f, fe.cp_movy, 0.5f, out.radial_mov_y);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::RadialBlur16)) {
            float target = fe.enabled ? (fe.intensity / 100.0f) : 0.0f;
            out.radial16_blur += (target - out.radial16_blur) * u;
            out.radial16_mov_x = ap(fe.cp_movx >= 0.0f, fe.cp_movx, 0.5f, out.radial16_mov_x);
            out.radial16_mov_y = ap(fe.cp_movy >= 0.0f, fe.cp_movy, 0.5f, out.radial16_mov_y);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::GradTherma)) {
            if (fe.enabled) {
                float tsw = ap(fe.cp_aber >= 0.0f, fe.cp_aber / 100.0f, 1.0f, out.gtherma_switch);
                // 2026-12-17：原版无 props 的 GradTherma 帧与无滤镜基线逐字节相同（mean 111.1），缺省 fade 必须是 0
                float tfd = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 0.0f, out.gtherma_fade);
                if (!out.gtherma_on) { out.gtherma_switch = tsw; out.gtherma_fade = tfd; }
                else {
                    out.gtherma_switch += (tsw - out.gtherma_switch) * u;
                    out.gtherma_fade += (tfd - out.gtherma_fade) * u;
                }
                out.gtherma_on = true;
                if (EngineConfig::get().fdbg) {
                    std::fprintf(stderr, "[Gth] t=%.3f en=1 adv=%d rawfade=%.1f tfd=%.2f fade=%.2f\n",
                                 static_cast<double>(fe.t_ns) / 1e9, fe.advanced ? 1 : 0,
                                 static_cast<double>(fe.cp_fade), static_cast<double>(tfd),
                                 static_cast<double>(out.gtherma_fade));
                }
            } else {
                out.gtherma_fade += (0.0f - out.gtherma_fade) * u;
                if (u >= 1.0f || out.gtherma_fade < 1e-4f) { out.gtherma_on = false; out.gtherma_fade = 0.0f; }
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::GradNeon)) {
            if (fe.enabled) {
                float tsw = ap(fe.cp_aber >= 0.0f, fe.cp_aber / 100.0f, 1.0f, out.gneon_switch);
                // 同上：原版无 props 的 GradNeon 同样零效果
                float tfd = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 0.0f, out.gneon_fade);
                if (!out.gneon_on) { out.gneon_switch = tsw; out.gneon_fade = tfd; }
                else {
                    out.gneon_switch += (tsw - out.gneon_switch) * u;
                    out.gneon_fade += (tfd - out.gneon_fade) * u;
                }
                out.gneon_on = true;
            } else {
                out.gneon_fade += (0.0f - out.gneon_fade) * u;
                if (u >= 1.0f || out.gneon_fade < 1e-4f) { out.gneon_on = false; out.gneon_fade = 0.0f; }
            }
            continue;
        }
        // 6.414：Gradients 族其余 6 支（Ansi / Desert / Fire / Hue / Stripe / Tech）
        {
            int gk = 0;
            switch (static_cast<FilterType>(fe.filter_id)) {
                case FilterType::GradAnsi:   gk = 1; break;
                case FilterType::GradDesert: gk = 2; break;
                case FilterType::GradFire:   gk = 3; break;
                case FilterType::GradHue:    gk = 4; break;
                case FilterType::GradStripe: gk = 5; break;
                case FilterType::GradTech:   gk = 6; break;
                default: break;
            }
            if (gk != 0) {
                    if (fe.enabled) {
                    // 真值（RenderDoc CB）：Ansi pass cb0[2] = (x, Switch, Fade, x)，
                    //   props 100 ⇒ Switch=1.0 / Fade=1.0 ⇒ 组件值 = props/100（组件单位是 0..1）。
                    //   实测 Fade=1.0 时 out = g（纯 -1/0/1），正是原版 8 色二值画面；Fade=0.5 是渐变中途。
                    float tsw = ap(fe.cp_aber >= 0.0f, fe.cp_aber / 100.0f, 1.0f, out.g2_switch);
                    float tfd = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 0.0f, out.g2_fade);
                    if (!out.g2_on) { out.g2_switch = tsw; out.g2_fade = tfd; }
                    else {
                        out.g2_switch += (tsw - out.g2_switch) * u;
                        out.g2_fade += (tfd - out.g2_fade) * u;
                    }
                    out.g2_kind = gk;
                    out.g2_on = true;
                } else {
                    out.g2_fade += (0.0f - out.g2_fade) * u;
                    if (u >= 1.0f || out.g2_fade < 1e-4f) { out.g2_on = false; out.g2_fade = 0.0f; }
                }
                continue;
            }
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::BrightContrastSat)) {
            if (fe.enabled) {
                // 2026-12-17：原版无 props 的 BrightContrastSaturation 帧是整屏 0.5 灰（所有探测点均为 127）⇒
                //   bcs_1.asm 的 out=(c*B - 0.5)*C + 0.5 在 C=0 时恒定 0.5，故组件缺省 B=S=C=0。
                float tb = ap(fe.cp_aber >= 0.0f, fe.cp_aber / 100.0f, 0.0f, out.bcs_bright);
                float ts = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 0.0f, out.bcs_sat);
                float tc = ap(fe.cp_zoomfade >= 0.0f, fe.cp_zoomfade / 100.0f, 0.0f, out.bcs_cont);
                if (!out.bcs_on) {
                    out.bcs_bright = tb;
                    out.bcs_sat = ts;
                    out.bcs_cont = tc;
                } else {
                    out.bcs_bright += (tb - out.bcs_bright) * u;
                    out.bcs_sat += (ts - out.bcs_sat) * u;
                    out.bcs_cont += (tc - out.bcs_cont) * u;
                }
                out.bcs_on = true;
                if (EngineConfig::get().fdbg) {
                    std::fprintf(stderr, "[Bcs] t=%.3f raw=(%.1f,%.1f,%.1f) B=%.2f S=%.2f C=%.2f\n",
                                 static_cast<double>(fe.t_ns) / 1e9, static_cast<double>(fe.cp_aber),
                                 static_cast<double>(fe.cp_fade), static_cast<double>(fe.cp_zoomfade),
                                 static_cast<double>(tb), static_cast<double>(ts), static_cast<double>(tc));
                }
            } else {
                out.bcs_bright += (1.0f - out.bcs_bright) * u;
                out.bcs_sat += (1.0f - out.bcs_sat) * u;
                out.bcs_cont += (1.0f - out.bcs_cont) * u;
                if (u >= 1.0f) out.bcs_on = false;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsBrightness)) {
            if (fe.enabled) {
                // bright_1.asm（ps_4_0，单参数）：
                //   r0.x = cb0[2].x - 1
                //   r0.yz = v0.xy * cb0[3].xy + cb0[3].zw      (_MainTex_ST，默认 1,1,0,0)
                //   r1 = tex2D(s0, r0.yz)
                //   r0.xyz = (B-1) + r1.xyz ; r1.xyz = r1.xyz * B
                //   o0 = (B < 1) ? r1 : r0
                // ⇒ B<1：src*B（变暗）；B>=1：src+(B-1)（加性提亮）。B = _Val = _Brightness。
                // IL（il_all.txt:5065）：OnRenderImage 里 SetFloat("_Val", _Brightness)，
                //   .ctor 缺省 _Brightness = 1.5 ⇒ 无 props 时是 +0.5，不是恒等。
                // 谱面 filter__Brightness 是百分比（ffxSetFilterAdvancedPlus.cs:195 统一 /100）。
                float tb = (fe.cp_bright > -9000.0f) ? (fe.cp_bright / 100.0f) : 1.5f;
                if (!out.cbright_on) out.cbright_val = tb;
                else out.cbright_val += (tb - out.cbright_val) * u;
                out.cbright_on = true;
                if (EngineConfig::get().fdbg) {
                    std::fprintf(stderr, "[Cbright] t=%.3f raw=%.1f B=%.3f\n",
                                 static_cast<double>(fe.t_ns) / 1e9, static_cast<double>(fe.cp_bright),
                                 static_cast<double>(tb));
                }
            } else {
                // 关掉 = 组件销毁 ⇒ 画面回到恒等（B=1），不是回 .ctor 缺省的 1.5
                out.cbright_val += (1.0f - out.cbright_val) * u;
                if (u >= 1.0f) { out.cbright_on = false; out.cbright_val = 1.5f; }
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::BleachBypass)) {
            if (fe.enabled) {
                // bleach_ps.asm（ps_4_0，单参数）：整个公式在 shader 里，CPU 只负责传 V
                //   c = tex(uv) ; L = dot((0.25,0.65,0.10), c.rgb) ; k = sat((L-0.45)*10)
                //   screen = 1 - 2*(1-L)*(1-c) ; blend = 2cL + k*(screen - 2cL)
                //   V = cb0[2].y ; out.rgb = c*(1-V*c.a) + (c.a*V)*blend ; out.a = c.a
                // IL（il_all.txt:4962）：OnRenderImage 里 SetFloat("_TimeX", TimeX)、SetFloat("_Value", Value)、
                //   SetVector("_ScreenResolution")。shader 只读 cb0[2].y 与 cb0[4]（_MainTex_ST），
                //   ⇒ cb0[2].y = _Value，_TimeX 没有被读（时间项在本滤镜里无效）。
                // .ctor：TimeX = 1、Value = 1 ⇒ 无 props 时是 100% 漂白。
                // 谱面键名是 filter_Value（单下划线，字段名 Value），百分比 /100。
                float tv = (fe.cp_bleach > -9000.0f) ? (fe.cp_bleach / 100.0f) : 1.0f;
                if (!out.cbleach_on) out.cbleach_val = tv;
                else out.cbleach_val += (tv - out.cbleach_val) * u;
                out.cbleach_on = true;
                if (EngineConfig::get().fdbg) {
                    std::fprintf(stderr, "[Cbleach] t=%.3f raw=%.1f V=%.3f\n",
                                 static_cast<double>(fe.t_ns) / 1e9, static_cast<double>(fe.cp_bleach),
                                 static_cast<double>(tv));
                }
            } else {
                // 关掉 = 组件销毁 ⇒ 输出回到恒等（V=0 时 out = c）
                out.cbleach_val += (0.0f - out.cbleach_val) * u;
                if (u >= 1.0f) { out.cbleach_on = false; out.cbleach_val = 1.0f; }
            }
            continue;
        }
        // 6.415：Edge 四支（ebl / egold / esob / esig _01.asm，均 ps_4_0 单 pass，都不读 _TimeX）
        //   BlackLine：5×5 核（中心 24、其余 -1，偏移步长 0.01 屏），sum 三通道和 < 2.4 → 输出黑
        //   Golden：四角 ±1.5 px 亮度（dot(c,(1/3,1/3,1/3))）差 → sqrt(max|d|)*(4.5,1.8,-1.5)+(0.1,0.18,0.3)
        //   Sobel：3×3、单点值取 length(c)（不是亮度），out.rgb = sqrt(gx²+gy²)
        //   Sigmoid：3×3（中心 8、其余 -1）三通道总和 → t=sum/(10-_Gain)-0.18 → 2*(1-1/(1+exp(-12.984256t)))
        //   _Gain 只有 Sigmoid 的 OnRenderImage 里 SetFloat（IL temp\il_Edge_Sigmoid.txt:1152D），.ctor 3.0
        if (fe.filter_id == static_cast<uint8_t>(FilterType::EdgeBlackLine) ||
            fe.filter_id == static_cast<uint8_t>(FilterType::EdgeGolden) ||
            fe.filter_id == static_cast<uint8_t>(FilterType::EdgeSobel) ||
            fe.filter_id == static_cast<uint8_t>(FilterType::EdgeSigmoid)) {
            if (fe.enabled) {
                int kind = 1;
                if (fe.filter_id == static_cast<uint8_t>(FilterType::EdgeGolden)) kind = 2;
                else if (fe.filter_id == static_cast<uint8_t>(FilterType::EdgeSobel)) kind = 3;
                else if (fe.filter_id == static_cast<uint8_t>(FilterType::EdgeSigmoid)) kind = 4;
                float tg = (fe.cp_edge_gain > -9000.0f) ? (fe.cp_edge_gain / 100.0f) : 3.0f;
                out.edge_kind = kind;
                if (!out.edge_on) out.edge_gain = tg;
                else out.edge_gain += (tg - out.edge_gain) * u;
                out.edge_fade += (1.0f - out.edge_fade) * u;
                out.edge_on = true;
                if (EngineConfig::get().fdbg) {
                    std::fprintf(stderr, "[Edge] t=%.3f kind=%d gain=%.3f (raw=%.1f)\n",
                                 static_cast<double>(fe.t_ns) / 1e9, kind,
                                 static_cast<double>(tg), static_cast<double>(fe.cp_edge_gain));
                }
            } else {
                // 关掉 = 组件销毁 ⇒ 立即不渲染（无 to-identity 过渡量，用 fade 收尾）
                out.edge_fade += (0.0f - out.edge_fade) * u;
                if (u >= 1.0f) { out.edge_on = false; out.edge_fade = 0.0f; out.edge_kind = 0; out.edge_gain = 3.0f; }
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::BlurNoise)) {
            // bnoise_01.asm（ps_4_0，单 pass）：
            //   f    = frac(_TimeX)                                  ; cb0[2].x
            //   n    = frac(sin(dot(uv + f, (12.9898,78.233)))*43758.546875) - 0.5   ∈ [-0.5,0.5)
            //   step = _Distance.xy / _ScreenResolution.xy ;  base = uv - step/2 ;  inc = step/(Level-1)
            //   p    = base + n*inc   （同一标量 n 加到 x、y 两个分量上）
            //   累加 Level 次（每次 += inc），out = sum/Level
            // 组件 IL：_TimeX / _Level / _Distance / _ScreenResolution；.ctor TimeX=1、Level=4、Distance=(30,0)
            if (fe.enabled) {
                float lv = (fe.cp_smooth > 0.0f) ? fe.cp_smooth : 4.0f;
                float lx = ap(fe.cp_radius >= 0.0f, fe.cp_radius, 30.0f, out.bnoise_lx);
                float ly = ap(fe.cp_factor >= 0.0f, fe.cp_factor, 0.0f, out.bnoise_ly);
                if (!out.bnoise_on) { out.bnoise_lx = lx; out.bnoise_ly = ly; out.bnoise_level = lv; }
                else {
                    out.bnoise_lx += (lx - out.bnoise_lx) * u;
                    out.bnoise_ly += (ly - out.bnoise_ly) * u;
                    out.bnoise_level += (lv - out.bnoise_level) * u;
                }
                out.bnoise_on = true;
                if (bn_on_t < 0) bn_on_t = fe.t_ns;
            } else {
                // 6.404：关闭 ⇒ 组件销毁，_TimeX 停在 EventTime（不是当前帧时刻）
                if (bn_on_t >= 0) {
                    bn_acc_ns += std::max<int64_t>(0, fe.t_ns - bn_on_t);
                    bn_on_t = -1;
                }
                if (u >= 1.0f) out.bnoise_on = false;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FXGlitch2)) {
            // gl2_01.asm（ps_4_0）：只读 cb0[2].y 与 cb0[4]=ScreenResolution。
            //   RenderDoc CB 实值终判：g0=0 / g50=0.5 / g100=1.0，cb0[2].y = filter_Glitch/100（谱面强度），
            //   不是 _TimeX、不做时间累加；shader 内未读 _TimeX。缺省 props 按 .ctor 1.0。
            if (EngineConfig::get().fdbg)
                std::fprintf(stderr, "[Gl2] t=%.3f en=%d fade=%g int=%g\n",
                             static_cast<double>(fe.t_ns) / 1e9, static_cast<int>(fe.enabled),
                             static_cast<double>(fe.cp_fade), static_cast<double>(fe.intensity));
            if (fe.enabled) {
                if (gl2_on_t < 0) gl2_on_t = fe.t_ns;
                out.gl2_on = true;
                out.gl2_amt = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 1.0f, out.gl2_amt);
            } else {
                gl2_on_t = -1;
                if (u >= 1.0f) out.gl2_on = false;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVNoise)) {
            // tvq_01.asm：cb0[2] = (_TimeX, _Fade)
            if (fe.enabled) {
                float ff = ap(fe.has_fade, fe.cp_fade / 100.0f, 0.01f, out.tvq_fade);
                if (!out.tvq_on) out.tvq_fade = ff;
                else out.tvq_fade += (ff - out.tvq_fade) * u;
                out.tvq_on = true;
                if (tvq_on_t < 0) tvq_on_t = fe.t_ns;
            } else {
                out.tvq_on = false;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionDream2)) {
            // dd2_01.asm：cb0[2] = (_TimeX, _Speed, _Distortion)
            if (EngineConfig::get().fdbg)
                std::fprintf(stderr, "[D2B] t=%.3f en=%d hasf=%d hasz=%d cf=%g cz=%g\n",
                             static_cast<double>(fe.t_ns) / 1e9, static_cast<int>(fe.enabled),
                             static_cast<int>(fe.has_fade), static_cast<int>(fe.has_zoomfade),
                             static_cast<double>(fe.cp_fade), static_cast<double>(fe.cp_zoomfade));
            if (fe.enabled) {
                // 谱面 % 口径：组件 ctor D=6←谱600、Speed=5←谱500，两属性运行时均 /100（IL 直传 shader）。
                // 6.533：缺省判定改读 has_fade / has_zoomfade（原 `cp_zoomfade < −0.5f` 被 clamp 抹平后恒 false）
                float dd = ap(fe.has_fade, fe.cp_fade / 100.0f, 1.0f, out.dd2_dist);
                float sp = ap(fe.has_zoomfade, fe.cp_zoomfade / 100.0f, 5.0f, out.dd2_speed);
                if (!out.dd2_on) { out.dd2_dist = dd; out.dd2_speed = sp; }
                else {
                    out.dd2_dist += (dd - out.dd2_dist) * u;
                    out.dd2_speed += (sp - out.dd2_speed) * u;
                }
                out.dd2_on = true;
                if (dd2_on_t < 0) dd2_on_t = fe.t_ns;
            } else {
                // 6.534：原版 en=false 只是组件不再渲染 ⇒ TimeX 冻结；把本段折进 acc，重新启用时接着走
                if (dd2_on_t >= 0) {
                    dd2_acc_ns += std::max<int64_t>(0, fe.t_ns - dd2_on_t);
                    dd2_on_t = -1;
                }
                out.dd2_on = false;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionFlag)) {
            // df_01.asm：cb0[2] = (_TimeX, _Distortion)
            if (fe.enabled) {
                float dd = ap(fe.has_fade, fe.cp_fade / 100.0f, 1.0f, out.dfg_dist);
                if (!out.dfg_on) out.dfg_dist = dd;
                else out.dfg_dist += (dd - out.dfg_dist) * u;
                out.dfg_on = true;
                if (dfg_on_t < 0) dfg_on_t = fe.t_ns;
            } else {
                dfg_on_t = -1;
                out.dfg_on = false;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVVhs)) {
            // tvh_01.asm：cb0[2] = (_TimeX, _Value, _Value2, _Value3)，cb0[3].x = _Value4
            if (EngineConfig::get().fdbg)
                std::fprintf(stderr, "[THB] t=%.3f en=%d hf=%d ha=%d hz=%d hs=%d cf=%g ca=%g cz=%g cs=%g\n",
                             static_cast<double>(fe.t_ns) / 1e9, static_cast<int>(fe.enabled),
                             static_cast<int>(fe.has_fade), static_cast<int>(fe.has_aber),
                             static_cast<int>(fe.has_zoomfade), static_cast<int>(fe.has_zoomspeed),
                             static_cast<double>(fe.cp_fade),
                             static_cast<double>(fe.cp_aber), static_cast<double>(fe.cp_zoomfade),
                             static_cast<double>(fe.cp_zoomspeed));
            if (fe.enabled) {
                // 6.533：四处缺省判定统一改读 has_* 掩码（原 < −0.5f 在 clamp 后恒 false ⇒ 缺省永不生效）
                float cr = ap(fe.has_fade, fe.cp_fade / 100.0f, 64.0f, out.tvh_cryp);
                float pa = ap(fe.has_aber, fe.cp_aber / 100.0f, 32.0f, out.tvh_para);
                float ca = ap(fe.has_zoomfade, fe.cp_zoomfade / 100.0f, 0.0f, out.tvh_cali);
                float wh = ap(fe.has_zoomspeed, fe.cp_zoomspeed / 100.0f, 1.0f, out.tvh_white);
                if (!out.tvh_on) { out.tvh_cryp = cr; out.tvh_para = pa; out.tvh_cali = ca; out.tvh_white = wh; }
                else {
                    out.tvh_cryp += (cr - out.tvh_cryp) * u;
                    out.tvh_para += (pa - out.tvh_para) * u;
                    out.tvh_cali += (ca - out.tvh_cali) * u;
                    out.tvh_white += (wh - out.tvh_white) * u;
                }
                out.tvh_on = true;
                if (tvh_on_t < 0) tvh_on_t = fe.t_ns;
            } else {
                // 6.534：同上，TimeX 冻结而不是归 1 重来
                if (tvh_on_t >= 0) {
                    tvh_acc_ns += std::max<int64_t>(0, fe.t_ns - tvh_on_t);
                    tvh_on_t = -1;
                }
                out.tvh_on = false;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionDream)) {
            // cd_01.asm（ps_4_0）：cb0[2] = (_TimeX, _Distortion)
            //   t = _TimeX*0.75 ; uv1 = ((cos t, sin t) + uv) * D * 0.15 ; a = tex(uv1)
            //   out = tex((a.r*D*0.05 + uv.x, uv.y))
            if (fe.enabled) {
                float dd = ap(fe.has_fade, fe.cp_fade / 100.0f, 1.0f, out.dd_dist);   // 6.533：缺省 1.0 = 组件 .ctor
                if (const char* ed = std::getenv("HYPERORBIT_DD_D")) dd = static_cast<float>(std::atof(ed));
                if (!out.dd_on) out.dd_dist = dd;
                else out.dd_dist += (dd - out.dd_dist) * u;
                out.dd_on = true;
                if (dd_on_t < 0) dd_on_t = fe.t_ns;
            } else {
                dd_on_t = -1;
                out.dd_on = false;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVDistorted)) {
            // tvd_01.asm（ps_4_0）：cb0[2] = (_TimeX, _Distortion, _RGB)
            //   a1 = dot((T, 25y), (12.9898,78.233)) ; h1 = frac(cos(a1)*43758.55)
            //   c1 = cos(80*y*T/35) ; c2 = cos(25*y*T/35)      ; sincos dst2=null ⇒ 两个都是 cos
            //   a2 = dot((15T, 80y), (12.9898,78.233)) ; hz = frac(cos(a2)*43758.55)
            //   d  = D*(0.004*h1*c2 + 0.003*hz*c1)
            //   R = tex(x+d-RGB).r ; G = tex(x+d).g ; B = tex(x+d+RGB).b ; 再减 0.04*cos(800y)
            if (fe.enabled) {
                float ds = (fe.cp_fade < -9000.0f) ? 1.0f : (fe.cp_fade / 100.0f);
                // filter_RGB 单位也是 %（谱面 0.2 ⇔ 组件 .ctor 的 0.002）；按原值用会整屏错位 384 px
                float rg = (fe.cp_tvfade < -9000.0f) ? 0.002f : (fe.cp_tvfade * 0.01f);
                if (!out.tvd_on) { out.tvd_dist = ds; out.tvd_rgb = rg; }
                else {
                    out.tvd_dist += (ds - out.tvd_dist) * u;
                    out.tvd_rgb  += (rg - out.tvd_rgb) * u;
                }
                out.tvd_on = true;
                if (tvd_on_t < 0) tvd_on_t = fe.t_ns;
            } else {
                // 组件销毁 ⇒ 下一段 TimeX 从 .ctor 的 1 重新开始
                tvd_on_t = -1;
                if (u >= 1.0f) out.tvd_on = false;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVChromatical)) {
            // chroma_01.asm（ps_4_0，单 pass）：cb0[2] = (_TimeX, Fade, Intensity, Speed)
            //   r0 = Speed*TimeX
            //   r  = (sin(12*r0)*0.5 + 1) * ((1 + cos(6*r0))*0.5)   ; D3D 的 sincos 第一输出是 cos
            //   amp= 0.05 * r^3
            //   d = length(uv-0.5) ; off = amp * (d*Fade) * Intensity
            //   sL = tex(uv.x-off) —— asm 里采了但结果没进最终表达式（死采样）
            //   sR = tex(uv.x+off) ; m = tex(uv)
            //   bx = sR.r - 0.04*cos(uv.y*800) ; q = 1 - d*0.5
            //   pre = (bx*q - m.r, bx*q - m.g, (m.g-0.04c)*q - m.b)     ; asm 的 r0.xzw / r0.xzwx
            //   out = Fade*pre + m
            if (fe.enabled) {
                float fd = (fe.cp_fade < -9000.0f) ? 1.0f : (fe.cp_fade / 100.0f);
                float it = (fe.cp_tvfade < -9000.0f) ? 1.0f : (fe.cp_tvfade / 100.0f);
                float sp = (fe.cp_tvadd < -9000.0f) ? 1.0f : (fe.cp_tvadd / 100.0f);
                if (!out.ctv_on) { out.ctv_fade = fd; out.ctv_inten = it; out.ctv_speed = sp; }
                else {
                    out.ctv_fade += (fd - out.ctv_fade) * u;
                    out.ctv_inten += (it - out.ctv_inten) * u;
                    out.ctv_speed += (sp - out.ctv_speed) * u;
                }
                out.ctv_on = true;
                if (ctv_on_t < 0) ctv_on_t = fe.t_ns;
            } else {
                // 关闭 ⇒ 组件销毁。IL 里 TimeX 是**组件实例字段**，ffxSetFilterAdvanced 每段重建组件，
                //   所以下一段从 0 重新计时，**不跨段累计**（6.406 实测：17.5 档按跨段累加 tx=15 时
                //   错位量明显大于原版，按本段累加 tx=8 才对上）。
                ctv_on_t = -1;
                if (u >= 1.0f) out.ctv_on = false;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVArtefact)) {
            // arto_01.asm（ps_4_0，单 pass）：
            //   T  = round_ni(_TimeX*12)                       ; cb0[2].x
            //   n0 = frac(sin(T*(127.1*7.2341+311.7))*43758.55)  ; 同一次 sincos 的 cos 给 n1
            //   g  = round_ni((u,v,u,v)*(24,9,8,4)) * T
            //   h2 = frac(sin(dot(g.xy,K))*43758.55) ; h3 = frac(sin(dot(g.zw,K))*43758.55) ; K=(127.1,311.7)
            //   D  = Parasite*h2^8*h3^3 - 2*n0^17             ; cb0[2].z = Parasite
            //   hA = frac(sin(T*T*(127.1*7.2341+311.7))*43758.55)    ; 横向通道错位量，乘 D
            //   hB = frac(sin(T*127.1*31+311.7*T)*43758.55)
            //   src = tex(uv) ; cp = tex(uv + (hB*D, 0)) ; cm = tex(uv - (n1*D, 0))
            //   r3  = (src.r, cp.g, cm.b)
            //   col = 0.08*((hA, 1-hA*Colorisation, 0.5*hA+0.5)*Noise - 2) + r3     ; cb0[2].y=Colorisation, cb0[2].w=Noise
            //   out = lerp(src, col, Fade)                                          ; cb0[3].x = Fade
            if (fe.enabled) {
                float fd = (fe.cp_fade < -9000.0f) ? 1.0f : (fe.cp_fade / 100.0f);
                float co = (fe.cp_tvfade < -9000.0f) ? 1.0f : (fe.cp_tvfade / 100.0f);
                float pa = (fe.cp_tvadd < -9000.0f) ? 1.0f : (fe.cp_tvadd / 100.0f);
                float no = (fe.cp_tvdist < -9000.0f) ? 1.0f : (fe.cp_tvdist / 100.0f);
                if (!out.tar_on) {
                    out.tar_fade = fd; out.tar_color = co; out.tar_para = pa; out.tar_noise = no;
                } else {
                    out.tar_fade += (fd - out.tar_fade) * u;
                    out.tar_color += (co - out.tar_color) * u;
                    out.tar_para += (pa - out.tar_para) * u;
                    out.tar_noise += (no - out.tar_noise) * u;
                }
                out.tar_on = true;
                if (tar_on_t < 0) tar_on_t = fe.t_ns;
            } else {
                // 关闭 ⇒ 组件销毁，_TimeX 停在事件时刻（同 6.404）
                if (tar_on_t >= 0) {
                    tar_acc_ns += std::max<int64_t>(0, fe.t_ns - tar_on_t);
                    tar_on_t = -1;
                }
                if (u >= 1.0f) out.tar_on = false;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::BlurDither2x2)) {
            // dith_01.asm（ps_4_0，单 pass）：
            //   step  = _Distance.xy / _ScreenResolution.xy            (归一化像素位移)
            //   base  = uv - step*0.5 ;  inc = step / (Level-1)
            //   dith  = 0.75 (像素 i,j 皆为偶) 否则 0
            //   p     = base + dith*inc ; 累加 Level 次 tex(p)、每次 p += inc
            //   out   = sum / Level
            // 组件 IL：SetFloat("_Level",(float)Level)、SetVector("_Distance", Distance)；.ctor Level=4、Distance=(30,0)
            // 谱面键名 filter_Level / filter_Distance（后者是 [x, y] 数组）。
            if (fe.enabled) {
                float lv = (fe.cp_smooth > 0.0f) ? fe.cp_smooth : 4.0f;
                float lx = ap(fe.cp_radius >= 0.0f, fe.cp_radius, 30.0f, out.cdith_lx);
                float ly = ap(fe.cp_factor >= 0.0f, fe.cp_factor, 0.0f, out.cdith_ly);
                if (!out.cdith_on) { out.cdith_lx = lx; out.cdith_ly = ly; out.cdith_level = lv; }
                else {
                    out.cdith_lx += (lx - out.cdith_lx) * u;
                    out.cdith_ly += (ly - out.cdith_ly) * u;
                    out.cdith_level += (lv - out.cdith_level) * u;
                }
                out.cdith_on = true;
            } else {
                if (u >= 1.0f) out.cdith_on = false;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorNoise)) {
            // colornoise_01.asm（ps_4_0，单 pass）：
            //   uv2 = v0*ST.xy + ST.zw（ST 缺省 = (1,1,0,0) ⇒ uv2 = uv）
            //   n   = frac(sin(dot(uv2,(12.989800,78.233002)))*43758.546875)
            //   out = lerp(src, n, _Noise)                （四通道，n 为标量 ⇒ 灰度噪点）
            // 组件 IL：每帧 SetFloat("_TimeX", TimeX) / SetFloat("_Noise", Noise) / SetVector("_ScreenResolution");
            //   ps 只读 cb0[2].y（=_Noise）与 cb0[4]（=_MainTex_ST），**不读 _TimeX**
            //   ⇒ 噪点图案与 uv 绑定、不随时间变化。
            // .ctor：TimeX = 1、Noise = 0.235。
            // 谱面键名 filter_Noise（%，可负 —— 负值让 lerp 反向外推）。
            float tv = fe.intensity / 100.0f;
            if (fe.enabled) {
                if (!out.cnoise_on) out.cnoise_val = tv;
                else out.cnoise_val += (tv - out.cnoise_val) * u;
                out.cnoise_on = true;
            } else {
                out.cnoise_val += (0.0f - out.cnoise_val) * u;
                if (u >= 1.0f) { out.cnoise_on = false; out.cnoise_val = 0.0f; }
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::PlanetMars)) {
            if (fe.enabled) {
                // 2026-12-17：原版「无 props」的 PlanetMars 帧（rdc ev399）CB cb0[2].y/z 读到 (dist,fade)=(0,0)，
                //   而该帧画面是 (0,0,b) —— 因为 shader 里 r1zw=(2.4*lum*d)^4=0 后 /d 得 0/0=NaN，
                //   NaN 写 UNORM 归 0，只有 z 通道 (r1zw.y*ny/nw*d)=0 保留 col.b。故缺省必须是 0，不是 1。
                float tf = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 0.0f, out.mars_fade);
                float td = ap(fe.cp_tvdist >= 0.0f, fe.cp_tvdist / 100.0f, 0.0f, out.mars_dist);
                if (!out.mars_on) out.mars_dist = td;
                else out.mars_dist += (td - out.mars_dist) * u;
                out.mars_fade += (tf - out.mars_fade) * u;
                out.mars_on = true;
                if (EngineConfig::get().fdbg) {
                    std::fprintf(stderr, "[Fmars] t=%.3f en=1 rawfade=%.1f rawdist=%.1f tf=%.2f td=%.2f fade=%.2f\n",
                                 static_cast<double>(fe.t_ns) / 1e9, static_cast<double>(fe.cp_fade),
                                 static_cast<double>(fe.cp_tvdist), static_cast<double>(tf),
                                 static_cast<double>(td), static_cast<double>(out.mars_fade));
                }
            } else {
                out.mars_fade += (0.0f - out.mars_fade) * u;
                if (u >= 1.0f || out.mars_fade < 1e-4f) {
                    out.mars_on = false;
                    out.mars_fade = 0.0f;
                }
            }
            continue;
        }
        // Blur_Movie：原版 CameraFilterPack_Blur_Movie 的字段是 Radius(float,%) / Factor(float,%)
        // / FastFilter(int)；这里只记录状态，具体 shader 数学在 renderer 的 post pass 里复刻
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Blur)) {
            if (EngineConfig::get().fdbg) {
                std::fprintf(stderr, "[FxBlur] t=%.3f en=%d movie=%d r=%.1f f=%.1f fast=%d u=%.3f\n",
                             static_cast<double>(fe.t_ns) / 1e9, static_cast<int>(fe.enabled),
                             static_cast<int>(fe.cp_movie), static_cast<double>(fe.cp_radius),
                             static_cast<double>(fe.cp_factor), static_cast<int>(fe.cp_fast),
                             static_cast<double>(u));
            }
            if (!fe.cp_movie) {
                out.blur_movie = 0.0f;   // 更近的一条是别的模糊滤镜，回到近似路径
            } else {
                out.blur_movie = 1.0f;
                if (fe.enabled) {
                    float r = (fe.cp_radius >= 0.0f) ? fe.cp_radius / 100.0f : out.blur_radius;
                    float fc = ap(fe.cp_factor >= 0.0f, fe.cp_factor / 100.0f, 200.0f, out.blur_factor);
                    out.blur_radius += (r - out.blur_radius) * u;
                    out.blur_factor += (fc - out.blur_factor) * u;
                    out.blur_fast = static_cast<float>(fe.cp_fast > 0 ? fe.cp_fast : 1);
                }
                // Blur_Movie(adv) 与 legacy Blur_Blurry 复用 FilterType::Blur 槽；
                // filter_val[Blur] 是 Blurry 的强度槽，不能被 Movie 事件写入，否则 shader
                // Blurry 段在 P3 误触发并回采 gScene 覆盖上游灰度/模糊。清零并跳出通用兜底。
                out.filter_val[static_cast<size_t>(FilterType::Blur)] = 0.0f;
                continue;
            }
        }
        if (fe.cp_glow) {
            // CameraFilterPack_Glow_Glow_Color / Glow_Glow（HORB0038，IL 见 il_all.txt:15887）
            // 参数原样存（amount 像素，其余 %），渲染端再换算；强度不补间（原版 SetFilter 直接把字段写进组件）
            bool color_variant = (fe.filter_id == static_cast<uint8_t>(FilterType::GlowColor));
            if (color_variant) {
                out.glow_color_on = fe.enabled != 0;
                out.glow_color_amount = fe.cp_amount;
                out.glow_color_thr = fe.cp_thr;
                out.glow_color_prec = fe.cp_prec;
                out.glow_color_int = fe.cp_glowint;
                out.glow_color_rgb[0] = static_cast<float>((fe.cp_rgb >> 16) & 0xFF) / 255.0f;
                out.glow_color_rgb[1] = static_cast<float>((fe.cp_rgb >> 8) & 0xFF) / 255.0f;
                out.glow_color_rgb[2] = static_cast<float>(fe.cp_rgb & 0xFF) / 255.0f;
            } else {
                out.glow_on = fe.enabled != 0;
                out.glow_amount = fe.cp_amount;
                out.glow_thr = fe.cp_thr;
                out.glow_prec = fe.cp_prec;
                out.glow_int = fe.cp_glowint;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Arcade)) {
            // CameraFilterPack_TV_ARCADE（EXACT：temp\evidence\shaders\arcade_1.asm）
            // 参数只有 _Distortion（= filter_Fade 或 SetFilter 的 intensity，都是 %），/100 后 clamp。
            // shader 里 mad_sat 与最终 lerp 都按 [0,1] 处理，所以 100 与 1.0 等价。
            // 6.171：legacy（SetFilter "Arcade" → CameraFilterPackLegacy_TV_ARCADE）与 advanced
            //   （SetFilterAdvanced CameraFilterPack_TV_ARCADE）是**两个独立组件**，必须分开记开关：
            //   谱面 floor 4316 两条都开，之后 4325-4384 有一串 legacy `SetFilter Fisheye
            //   disableOthers=true`（ffxSetFilterPlus.cs:70-84 只遍历 legacy 自己的 filterToComp），
            //   只关 legacy Arcade，advanced 那支仍在 ⇒ 原版 86.5 DumpFx 里
            //   `CameraFilterPack_TV_ARCADE enabled=True`。之前共用一个 flag，legacy reset 把
            //   advanced 也关掉，导致 86.5 整段 arcade 吸收（+0.05 白底 × m × sc × 2.66）丢失。
            if (fe.advanced) out.arcade_on_adv = (fe.enabled != 0);
            else out.arcade_on_leg = (fe.enabled != 0);
            out.arcade_on = out.arcade_on_leg || out.arcade_on_adv;
            float d = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, fe.intensity / 100.0f, out.arcade_d);
            if (d > 1.0f) d = 1.0f;
            if (d < 0.0f) d = 0.0f;
            out.arcade_d += (d - out.arcade_d) * u;
            if (fe.enabled) out.arcade_t0_ns = fe.t_ns;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenV) ||
            (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenH) && fe.cp_radius >= 0.0f)) {
            // TV_WideScreen 的 Size/Smooth：两者都是 SetFilterAdvanced 反射写入的组件公共字段
            // （ffxSetFilterAdvancedPlus.cs:446-451 去掉 filter_ 前缀 → Size / Smooth）。
            // shader 口径见 temp\ws_h.asm：X = 0.5 - 0.1778*(1 - Size/100)、Y = f(Smooth)。
            const bool is_v = (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenV));
            // 6.155：V 落地（6.83 的"原版左右黑边恒 0"是在 174 s 之类 Size≈80 的点上测的，
            //   Size 大时本来就不该有黑边，见下面的线性拟合，不需要"永不落地"）。
            if (is_v) {
                out.ws_v_on = (fe.enabled != 0);
                float& vs = out.ws_v_size;
                float& vsm = out.ws_v_smooth;
                // 6.535：缺省改由 ap() 决定（advanced 首启未给 ⇒ 0 / 已启动 ⇒ 保持当前；legacy ⇒ ctor 0）
                const float tvs = ap(fe.cp_radius >= 0.0f, fe.cp_radius, 0.0f, vs);
                const float tvsm = ap(fe.cp_smooth >= 0.0f, fe.cp_smooth, 0.0f, vsm);
                if (vs < 0.0f) vs = tvs;
                else vs += (tvs - vs) * u;
                if (vsm < 0.0f) vsm = tvsm;
                else vsm += (tvsm - vsm) * u;
                continue;
            }
            // 6.82：只有 duration>0 的 H 事件能解闩（data: 9606 dur0 没点回来 / 10798 dur16 点回来了）
            if (fe.duration_ns > 0 && fe.enabled) out.ws_h_block = false;
            float& s = out.ws_h_size;
            float& sm = out.ws_h_smooth;
            const float ths = ap(fe.cp_radius >= 0.0f, fe.cp_radius, 0.0f, s);
            const float thsm = ap(fe.cp_smooth >= 0.0f, fe.cp_smooth, 0.0f, sm);
            if (s < 0.0f) s = ths;
            else s += (ths - s) * u;
            if (sm < 0.0f) sm = thsm;
            else sm += (thsm - sm) * u;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Aberration) && fe.cp_chroma) {
            // CameraFilterPack_TV_Chromatical2（EXACT，shader 反汇编见 chromatical2_p1.dxbc）
            // 字段：_Value=Aberration、Fade、ZoomFade、ZoomSpeed；浮点单位 %，运行时 /100
            out.chroma_on = fe.enabled != 0;
            float a = fe.cp_aber / 100.0f;
            float fa = fe.cp_fade / 100.0f;
            float zf = fe.cp_zoomfade / 100.0f;
            float zs = fe.cp_zoomspeed / 100.0f;
            out.chroma_a += (a - out.chroma_a) * u;
            out.chroma_fade += (fa - out.chroma_fade) * u;
            out.chroma_zoom += (zf - out.chroma_zoom) * u;
            out.chroma_speed += (zs - out.chroma_speed) * u;
            continue;
        }
            // 2026-12-17 实测（单滤镜谱 charts\filters\one\camerafilterpack_noise_tv_3.adofai，
        //   t=13.5）：原版帧与"无滤镜基线"逐字节同一（mean 111.1，刺激图完整），而我方按
        //   Fade=1 走 lerp 时 mcol=SceneColAt(uv2) 的 uv2 带 _TimeX*10 位移，clamp 后整屏变灰。
        //   ⇒ 原版在**没有 filterProperties**（Fade/Fade_Additive/Fade_Distortion 三项全缺）时
        //   等价于恒等：既不出噪声，主画面也不位移。三项全缺就直接不执行该 pass。
        if (fe.filter_id == static_cast<uint8_t>(FilterType::NoiseTV3) && fe.cp_tvnoise) {
            if (fe.cp_tvfade < -9000.0f && fe.cp_tvadd < -9000.0f && fe.cp_tvdist < -9000.0f) {
                out.tvnoise_on = false;
                out.tvnoise_fade += (1.0f - out.tvnoise_fade) * u;
                continue;
            }
            // EXACT：noise_tv3_p1.asm
            //   out = lerp(noise, main, _Value) + _Value2*main
            // 谱面字段是百分比（Fade/Fade_Additive/Fade_Distortion），运行时 /100。
            // Fade=100 → fade=1 → lerp 结果为原画面，正好对应"关闭"那一条的取值。
            out.tvnoise_on = fe.enabled != 0;
            if (fe.enabled) { tv_t0_ns = fe.t_ns; tv_seen = true; }
            float f = (fe.cp_tvfade > -9000.0f) ? fe.cp_tvfade / 100.0f : 1.0f;   // -100 是合法值（满雪花）
            float a = (fe.cp_tvadd > -9000.0f) ? fe.cp_tvadd / 100.0f : 0.0f;
            float d = (fe.cp_tvdist > -9000.0f) ? fe.cp_tvdist / 100.0f : 0.0f;
            out.tvnoise_fade += (f - out.tvnoise_fade) * u;
            out.tvnoise_add += (a - out.tvnoise_add) * u;
            out.tvnoise_dist += (d - out.tvnoise_dist) * u;
            if (EngineConfig::get().fdbg) {
                std::fprintf(stderr, "[Ftv] t=%.3f en=%d fade=%.2f add=%.2f dist=%.2f (raw %.1f %.1f %.1f)\n",
                             static_cast<double>(fe.t_ns) / 1e9, static_cast<int>(fe.enabled),
                             static_cast<double>(f), static_cast<double>(a), static_cast<double>(d),
                             static_cast<double>(fe.cp_tvfade), static_cast<double>(fe.cp_tvadd),
                             static_cast<double>(fe.cp_tvdist));
            }
            continue;
        }
        // WideScreen（CameraFilterPack/TV_WideScreenHV，反汇编 temp\evidence\shaders\hv_1.asm）
        //   证据一：scrVfxPlus.cs:116-156 的 filterToComp 里**没有** WideScreenHV 的注册，
        //           ffxSetFilterPlus.SetFilter 在 `if (!filterToComp.ContainsKey(f)) return;` 处直接返回，
        //           谱面里的 intensity 根本写不进组件 ⇒ Size 永远是预制体默认值，只有 enabled 生效。
        //   证据二：录屏实测 84.0 / 218.0 上下黑边恒为 120/1080 = 1/9，与同一时刻的强度无关。
        //   ⇒ 开关必须瞬时（不补间），尺寸与强度无关。
        //   6.82/6.83 补充：V 恒不生效；H 受 disableOthers 闩锁（见 vfx.h）。
        if (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenH)) {
            out.filter_val[fe.filter_id] = (fe.enabled && !out.ws_h_block) ? 1.0f : 0.0f;
            if (EngineConfig::get().fdbg) {
                static int last_wsh = -1;
                const int cur = static_cast<int>(out.filter_val[fe.filter_id]);
                if (cur != last_wsh) {
                    last_wsh = cur;
                    std::fprintf(stderr, "[WSH] t=%.3f en=%d -> %d\n",
                                 static_cast<double>(fe.t_ns) / 1e9, fe.enabled ? 1 : 0, cur);
                }
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenV)) {
            out.filter_val[fe.filter_id] = 0.0f;
            continue;
        }
        // 6.356：Sharpen_Sharpen（EXACT：temp\evidence\shaders\sharpen_sharpen_1.asm）
        //   组件字段实测（_filters.txt，Sharpen 段 I=0/50/100）：Value 恒 4.000、Value2 = fIntensity。
        //   shader: off = _Value2/_ScreenResolution.x；5 点（中心+上下左右）；out 再钳回 5 点 min/max。
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Sharpen)) {
            out.sharpen_on = (fe.enabled != 0);
            // Value2 由 SetFilter 写入 fIntensity（intensity/100，不钳位；I=0 时是合法 0 → 偏移 0 = 恒等）
            out.sharpen_off = fe.intensity / 100.0f;
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        // 6.356：TV_CompressionFX（EXACT：temp\evidence\shaders\tv_compressionfx_1.asm）
        //   _Parasite = 3*fIntensity（实测 1.500/3.000）；_TimeX = 1 + Σ(启用时长)（见 comp_acc_ns）
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FlyVision)) {
            // 6.447：Fly_Vision（fly_vision_01.asm，13 条指令）
            if (fe.enabled) {
                out.fly_on = true;
                out.fly_dist = fe.cp_fly_dist;
                out.fly_fade = fe.cp_fly_fade;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.fly_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FXZebraColor)) {
            // 6.449：FX_ZebraColor（zebracolor_01.asm，11 条指令）
            //   条纹相位 (v + _TimeX)/_Value；_Value 缺省 3（IL .ctor）；_TimeX 走累加口径
            if (fe.enabled) {
                if (zebra_on_t < 0) zebra_on_t = fe.t_ns;
                out.zebra_on = true;
                out.zebra_value = fe.cp_zebra_value;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                if (zebra_on_t >= 0) { zebra_acc_ns += fe.t_ns - zebra_on_t; zebra_on_t = -1; }
                out.zebra_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        // 6.450/6.451：TV_WideScreenCircle / TV_WideScreenHV（vig_circle_1 / vig_hv_1.asm）
        //   Size .ctor .55、Smooth .ctor .01；PS 不读 _TimeX；StretchX/Y=1 且 ps 不读
        if (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenCircle) || fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenHV)) {
            // 6.520：两支是原版的两个独立组件，必须各自留状态（同帧可同时开，实测 Circle 0.52 / Horizontal 0.5345）
            const bool is_hv = (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenHV));
            if (fe.enabled) {
                const float sz = ap(fe.cp_vig_size >= 0.0f, fe.cp_vig_size,
                                    0.55f, is_hv ? out.vigh_size : out.vig_size);   // ctor Size=.55
                const float sm = ap(fe.cp_smooth >= 0.0f, fe.cp_smooth / 100.0f,
                                    0.01f, is_hv ? out.vigh_smooth : out.vig_smooth);   // ctor Smooth=.01
                if (is_hv) {
                    out.vigh_on = true;
                    out.vigh_size = sz;
                    out.vigh_smooth = sm;
                } else {
                    out.vig_on = true;
                    out.vig_kind = 0.0f;
                    out.vig_size = sz;
                    out.vig_smooth = sm;
                }
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                if (is_hv) out.vigh_on = false;
                else out.vig_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id >= static_cast<uint8_t>(FilterType::GenFirst)) {
            const size_t g = static_cast<size_t>(fe.filter_id) - static_cast<size_t>(FilterType::GenFirst);
            if (g < VfxState::kGenFilterCap) {
                if (fe.enabled) {
                    if (gen_on_t[g] < 0) gen_on_t[g] = fe.t_ns;
                    out.gen[g].on = true;
                    for (int k = 0; k < 8; ++k) {
                        const bool ghas = (fe.gp_mask & (1u << k)) != 0;
                        // 6.535 advanced 语义：首启未给 ⇒ 0（IL L205 `flag ? num2 : 0f`）；
                        //   已启动过 ⇒ 保持当前值；被 disableOthers 复位过 ⇒ 回 ctor 缺省。
                        if (ghas) out.gen[g].p[k] = fe.gp[k];
                        else if (adv_sem) {
                            if (!adv_started_before) out.gen[g].p[k] = 0.0f;
                            else if (adv_reset_before) out.gen[g].p[k] = kGenMeta[g].def_p[k];
                        }
                    }
                    for (int k = 0; k < 2; ++k) {
                        const bool gch = (fe.gcol_mask & (1u << k)) != 0;
                        // Color 版 IL L265：`flag ? color : Color.white` ⇒ 首启未给是**白**不是 0
                        if (gch) out.gen[g].col[k] = fe.gcol[k];
                        else if (adv_sem) {
                            if (!adv_started_before) out.gen[g].col[k] = 0xFFFFFFFFu;
                            else if (adv_reset_before) out.gen[g].col[k] = kGenMeta[g].def_col[k];
                        }
                    }
                    out.filter_val[fe.filter_id] = 1.0f;
                } else {
                    if (gen_on_t[g] >= 0) { gen_acc_ns[g] += fe.t_ns - gen_on_t[g]; gen_on_t[g] = -1; }
                    out.gen[g].on = false;
                    out.filter_val[fe.filter_id] = 0.0f;
                }
            }
            continue;
        }
        // 6.452：Vision_Tunnel（vig_tunnel_1.asm）：极坐标隧道扭曲 + 角度条纹重复双采样混合
        if (fe.filter_id == static_cast<uint8_t>(FilterType::VisionTunnel)) {
            if (fe.enabled) {
                out.tun_on = true;
                out.tun_val = fe.cp_tun_val;
                out.tun_val2 = fe.cp_tun_val2;
                out.tun_int = fe.cp_tun_int;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.tun_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FXDotCircle)) {
            // 6.446：FX_Dot_Circle（fx_dot_circle_01.asm，20 条指令）
            //   n = round_z(Value) ; g = floor(t/n)（实测是 floor，不是 asm 的 round_ni）
            if (fe.enabled) {
                out.dotc_on = true;
                out.dotc_n = fe.cp_dotc_n;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.dotc_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionFlush)) {
            // 6.444：Distortion_Flush（distortion_flush_01.asm，21 条指令）
            //   phase = (frac_signed(0.1*_TimeX)*10 + Value) * 3 * sqrt(sqrt(2)*(0.5-d))
            if (fe.enabled) {
                if (flush_on_t < 0) flush_on_t = fe.t_ns;
                out.flush_on = true;
                out.flush_value = fe.cp_flush_value;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                if (flush_on_t >= 0) { flush_acc_ns += fe.t_ns - flush_on_t; flush_on_t = -1; }
                out.flush_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVVideoflip)) {
            // 6.443：TV_Videoflip（tv_videoflip_01.asm，7 条指令）
            //   y2 = v + _TimeX ; uv' = (u, y2 - round(y2)) ；无谱面参数
            if (fe.enabled) {
                if (tflip_on_t < 0) tflip_on_t = fe.t_ns;
                out.tvflip_on = true;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                if (tflip_on_t >= 0) { tflip_acc_ns += fe.t_ns - tflip_on_t; tflip_on_t = -1; }
                out.tvflip_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Compression)) {
            if (fe.enabled) {
                if (comp_on_t < 0) comp_on_t = fe.t_ns;
                out.comp_on = true;
                out.filter_val[fe.filter_id] = fe.intensity * 0.03f;   // 3*fIntensity
            } else {
                if (comp_on_t >= 0) { comp_acc_ns += fe.t_ns - comp_on_t; comp_on_t = -1; }
                out.comp_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        // 6.357：Edge_Neon（EXACT：temp\evidence\shaders\edge_neon_1.asm）
        //   只有开关；_EdgeWeight 恒 7.500（0/50/100 三点实测相同）
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Neon)) {
            out.neon_on = (fe.enabled != 0);
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        // 6.358：TV_LED（EXACT：temp\evidence\shaders\tv_led_1.asm）
        //   _Size = RoundToInt(5·fI)（原版网格周期实测 0/2/5 px）；_Distortion 恒 1.000 不写入；
        //   _TimeX = 1 + Σ(启用时长)（与 Compression 同语义，见 led_acc_ns）
        if (fe.filter_id == static_cast<uint8_t>(FilterType::LED)) {
            if (fe.enabled) {
                if (led_on_t < 0) led_on_t = fe.t_ns;
                // Mathf.RoundToInt(5·fI)，fI = intensity/100；Unity 的 RoundToInt 是 round-half-to-even
                // （I=50 ⇒ 2.5 → 2，与原版网格周期实测 2 px 一致），所以用 nearbyint 而不是 floor(x+0.5)
                float sz = std::nearbyint(0.05f * fe.intensity);
                out.led_on = true;
                out.led_size = sz;
                out.filter_val[fe.filter_id] = sz;
            } else {
                if (led_on_t >= 0) { led_acc_ns += fe.t_ns - led_on_t; led_on_t = -1; }
                out.led_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        // 6.362：CameraFilterPackLegacy_Blizzard（Top-20「完全缺失」）。证据：台账 6.360/6.361 +
        //   temp\evidence\blizzard_il.txt + temp\evidence\shaders\blizzard_1.asm
        //   IL：SetFloat(_Value←_Speed, _Value2←_Size, _Value3←_Fade)，三者 .ctor 默认 1.0000，
        //       且 SetFilter 不写这些字段 ⇒ 强度旋钮无效、恒满强度（不是 fIntensity 衰减）。
        //   asm：5 次 sample t1（= _MainTex2 雪花贴图）累加，o.xyz = src + 0.25*_Fade*acc，alpha=1。
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Blizzard)) {
            if (fe.enabled) {
                if (bliz_on_t < 0) bliz_on_t = fe.t_ns;
                out.bliz_on = true;
                out.bliz_scale = 1.0f;                 // _Size = 1.0000
                out.filter_val[fe.filter_id] = 1.0f;   // _Fade = 1.0000（恒满强度）
            } else {
                if (bliz_on_t >= 0) { bliz_acc_ns += fe.t_ns - bliz_on_t; bliz_on_t = -1; }
                out.bliz_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        // 6.364：CameraFilterPackLegacy_Atmosphere_Rain（Top-20 最后一支「完全缺失」）。
        //   证据：台账 6.364（黑盒 setfield 实验 + IL + asm 全文）。只有 Intensity 随强度（K = 0.5·fI），
        //   其余 7 个字段是 .ctor 默认值且 SetFilter 不写 ⇒ 恒定量，落码直接写死（不做强度插值）。
        //   K=0 ⇒ 原版输出精确等于 src（已实测逐字节相等），所以 I=0 段等价于无滤镜。
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Rain)) {
            if (fe.enabled) {
                if (rain_on_t < 0) rain_on_t = fe.t_ns;
                out.rain_on = true;
                if (fe.advanced) {
                    // CameraFilterPack_Atmosphere_Rain_Pro（atmosphere_rain_pro_1.dxbc）：
                    //   Intensity 乘子为 0.25（Legacy 为 0.50），且支持 Fade / DirectionX / Size / Speed
                    out.rain_fade = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 1.0f, out.rain_fade);
                    out.rain_intensity = 0.25f * (fe.intensity / 100.0f);
                    out.rain_dirx = ap(fe.cp_smooth >= 0.0f, fe.cp_smooth / 100.0f, 0.12f, out.rain_dirx);
                    out.rain_size = ap(fe.cp_radius >= 0.0f, fe.cp_radius / 100.0f, 1.5f, out.rain_size);
                    out.rain_dist = 0.05f;
                    out.rain_sflash = 0.0f;
                } else {
                    out.rain_intensity = 0.5f * (fe.intensity / 100.0f);   // _Value2 = 0.5·fI
                    out.rain_fade = 1.0f;
                    out.rain_dirx = 0.12f;
                    out.rain_size = 1.5f;
                    out.rain_dist = 0.05f;
                    out.rain_sflash = 1.0f;
                }
                // rain_a（= _TimeX·Speed）在下方时间块算完 _TimeX 后赋值，见 6.367
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                if (rain_on_t >= 0) { rain_acc_ns += fe.t_ns - rain_on_t; rain_on_t = -1; }
                out.rain_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        // 6.370：CameraFilterPackLegacy_Noise_TV（Static）。
        //   真值 temp\evidence\shaders\noise_tv_leg_1.asm + temp\op_static2 的 mats 段：
        //     material 属性只有 _MainTex/_TimeX/_ScreenResolution，两个 sampler
        //     （t0 = 雪花贴图 256×256、t1 = Bliz 传进来的 _MainTex）；
        //     uv2 = v0 + _TimeX*(10, 0.5)；o = _Value*(t0(uv2) - t1(v0)) + t1(v0)
        //   _Value = fI：原版 I=0 段与 src **逐字节相同**、I=100 段整屏纯雪花（两种极端都实测过）。
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Static)) {
            if (fe.enabled) {
                out.static_on = true;
                out.filter_val[fe.filter_id] = fe.intensity / 100.0f;   // _Value = fI
            } else {
                out.static_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Glitch)) {
            // 6.373：FX_Glitch1（真值 temp\evidence\shaders\glitch1_p1_d.asm）。
            //   cb0[2].x = _Value 恒 6.000（只进块种子）；cb0[2].y = FI 只缩放位移与色差强度。
            //   原版三段实测块位移幅度 32 px(I=0) / 71,75 px(I=50) / 124 px(I=100)，
            //   I=0 : I=100 = 32 : 124 = 0.258 ⇒ intensity=0 走组件默认强度 0.25（不是关），
            //   50/100 走 0.5/1.0。故单独记 on 位，数值仍落 filter_val。
            if (fe.enabled) {
                out.glitch_on = true;
                float fi = fe.intensity / 100.0f;
                out.filter_val[fe.filter_id] = (fi > 0.001f) ? fi : 0.25f;
            } else {
                out.glitch_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::VHS)) {
            // 6.372：Real_VHS。原版 intensity=0 仍有效果（live DXBC 的 amt 只乘最后一项叠加），
            //   故单独记 on 位；数值仍走 filter_val = fI（0..1），renderer 侧换算 amt = 0.212·fI。
            if (fe.enabled) {
                out.vhs_on = true;
                out.vhs_vintage = (fe.cp_vintage != 0);   // 6.533：原 cp_zoomfade = −100 哨兵，改读显式标志
                out.filter_val[fe.filter_id] = fe.intensity / 100.0f;
                // 6.533：vintage 支曾因哨兵被 clamp 而恒 false（死支），加一条 env 门控打印便于自检
                if (const char* vd = EngineConfig::get().raw("HYPERORBIT_VHSDBG"))
                    std::fprintf(stderr, "[VHS] dbg=%s on=1 vintage=%d fI=%.3f id=%u advanced=%u\n",
                                 vd, out.vhs_vintage ? 1 : 0,
                                 static_cast<double>(out.filter_val[fe.filter_id]),
                                 static_cast<unsigned>(fe.filter_id), static_cast<unsigned>(fe.advanced));
            } else {
                out.vhs_on = false;
                out.vhs_vintage = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVOld)) {
            // 6.416：CameraFilterPack/TV_Old。T = _TimeX = 1 + 自「首次被添加」起的连续时长。
            //   实测（temp\otv_old3 逐 T 扫）：05s 开、08s 关、09s 再开，17.5s 帧最匹配
            //   T=13.5 = 1 + (17.5-5)，即禁用期间照样计时（不是 1+3+8.5=12.5）。
            //   组件默认 Distortion 不进计算，intensity 也不进 ⇒ 只维护开位与时间。
            if (fe.enabled) {
                out.tvold_on = true;
                if (tvo_on_t < 0) tvo_on_t = fe.t_ns;   // 只记首次，禁用不清零
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.tvold_on = false;                   // 视觉关闭，但计时继续
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVRgb)) {
            // 6.416：CameraFilterPack/TV_Rgb。唯一参数 Distortion（props 百分比 /100，缺省 1.0）。
            if (fe.enabled) {
                out.tvrgb_on = true;
                out.tvrgb_dist = (fe.cp_tvrgb_dist > -9000.0f) ? (fe.cp_tvrgb_dist / 100.0f) : 1.0f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.tvrgb_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DrawingLaplacian)) {
            // 6.417：Drawing_Laplacian（dlap_01.asm）—— 无参数、无 _TimeX，只维护开关
            if (fe.enabled) {
                out.lap_on = true;
                out.lap_fade += (1.0f - out.lap_fade) * u;
            } else {
                out.lap_fade += (0.0f - out.lap_fade) * u;
                if (u >= 1.0f) { out.lap_on = false; out.lap_fade = 0.0f; }
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DrawingLines)) {
            // 6.423：CameraFilterPack_Drawing_Lines（dl_01.asm）
            //   IL：_TimeX / _Value=Number / _Value2=Random / _Value3=PositionY / _Value4
            //   shader 只用 _Value（S）与 _Value2（P）；.ctor Number=1.0、Random=0.5
            if (fe.enabled) {
                out.dlines_on = true;
                out.dlines_s = (fe.cp_lines_s > -9000.0f) ? fe.cp_lines_s : 1.0f;
                out.dlines_p = (fe.cp_lines_p > -9000.0f) ? fe.cp_lines_p : 0.5f;
                if (out.dlines_s > 1.5f) out.dlines_s /= 100.0f;   // 百分比量纲
                if (out.dlines_p > 1.5f) out.dlines_p /= 100.0f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.dlines_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsNewPosterize)) {
            // 6.430：CameraFilterPack_Colors_NewPosterize
            if (fe.enabled) {
                out.np_on = true;
                out.np_gamma = (fe.cp_np_gamma > -9000.0f) ? fe.cp_np_gamma : 1.0f;
                if (out.np_gamma > 1.5f) out.np_gamma /= 100.0f;
                out.np_colors = (fe.cp_np_colors > -9000.0f) ? fe.cp_np_colors : 11.0f;
                if (out.np_colors > 1.5f) out.np_colors /= 100.0f;
                out.np_green = (fe.cp_np_green > -9000.0f) ? fe.cp_np_green : 1.0f;
                if (out.np_green > 1.5f) out.np_green /= 100.0f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.np_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionHeat)) {
            // 6.438：Distortion_Heat —— uv += tex(uv).rg / _Distortion
            if (fe.enabled) { out.heat_on = true; out.heat_dis = fe.cp_heat_dis; out.filter_val[fe.filter_id] = 1.0f; }
            else { out.heat_on = false; out.filter_val[fe.filter_id] = 0.0f; }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FilmColorPerfection)) {
            // 6.439：Film_ColorPerfection
            if (fe.enabled) { out.fcp_on = true; out.fcp_gamma = fe.cp_cp_gamma; out.filter_val[fe.filter_id] = 1.0f; }
            else { out.fcp_on = false; out.filter_val[fe.filter_id] = 0.0f; }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionBigFace)) {
            // 6.440：Distortion_BigFace
            if (fe.enabled) { out.bf_on = true; out.bf_size = fe.cp_bf_size; out.bf_dis = fe.cp_bf_dis; out.filter_val[fe.filter_id] = 1.0f; }
            else { out.bf_on = false; out.filter_val[fe.filter_id] = 0.0f; }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionLens)) {
            // 6.441：Distortion_Lens
            if (fe.enabled) { out.lens_on = true; out.lens_cx = fe.cp_lens_cx; out.lens_cy = fe.cp_lens_cy;
                              out.lens_dis = fe.cp_lens_dis; out.filter_val[fe.filter_id] = 1.0f; }
            else { out.lens_on = false; out.filter_val[fe.filter_id] = 0.0f; }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FXSpot)) {
            // 6.442：FX_Spot
            if (fe.enabled) { out.spot_on = true; out.spot_r = fe.cp_spot_r; out.filter_val[fe.filter_id] = 1.0f; }
            else { out.spot_on = false; out.filter_val[fe.filter_id] = 0.0f; }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorYUV)) {
            // 6.436：CameraFilterPack_Color_YUV —— RGB→YUV 后加偏移再转回 RGB
            if (fe.enabled) {
                out.yuv_on = true;
                out.yuv_y = fe.cp_yuv_y;
                out.yuv_u = fe.cp_yuv_u;
                out.yuv_v = fe.cp_yuv_v;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.yuv_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsHSV)) {
            // 6.437：CameraFilterPack_Colors_HSV —— **原版恒等，永不生效**
            //   IL：该类的 Start() 只有 `ret`，从不执行 Shader.Find ⇒ SCShader 恒为 null
            //   ⇒ OnRenderImage 走 `Graphics.Blit(src, dest)` 分支，材质一次都不用。
            //   真值：props 写入成功（f: _HueShift=90 _Saturation=1.5 _ValueBrightness=1.2），
            //   但 temp\hsv 帧与 noref 逐像素完全一致（|d| = 0.000）⇒ 确认是原版自身的空实现。
            //   这里保留解析但永不开启（shader 里的 HSV 段因此不会被触发）。
            (void)fe;
            out.hsv_on = false;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FXMirrorFlag)) {
            // 6.434：CameraFilterPack_FX_Mirror —— 无参数，组件 enabled 恒真
            out.mirror_on = fe.enabled;
            out.filter_val[fe.filter_id] = fe.enabled ? 1.0f : 0.0f;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsDarkColor)) {
            // 6.435：CameraFilterPack_Colors_DarkColor —— out = lerp(src, src·(r+g+b), Alpha)
            //   _Value2 = 组件字段 Colors（.ctor 缺省 11）；cb0[2].y（darkcolor asm 第 32 行）
            if (fe.enabled) {
                out.dc_on = true;
                out.dc_col = fe.cp_dc_col;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.dc_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorRGBMul)) {
            // 6.433：CameraFilterPack_Color_RGB —— 材质 _ColorRGB 与整帧逐通道相乘
            //   真值（temp\crgb）：props "4080ff" ⇒ 输出 RGB 均值比 = 0.250/0.501/1.000
            if (fe.enabled) {
                uint32_t c = (fe.cp_rgbcol != 0u) ? fe.cp_rgbcol : 0xFFFFFFu;
                out.rgbmul_on = true;
                out.rgbmul_r = static_cast<float>((c >> 16) & 0xFF) / 255.0f;
                out.rgbmul_g = static_cast<float>((c >> 8) & 0xFF) / 255.0f;
                out.rgbmul_b = static_cast<float>(c & 0xFF) / 255.0f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.rgbmul_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsAdjustColorRGB)) {
            // 6.431：CameraFilterPack_Colors_Adjust_ColorRGB
            //   真值（temp\colrgb）：谱 10/-5/20/5 ⇒ 组件字段 0.10/-0.05/0.20/0.05
            //   ⇒ 材质 _Value.._Value4 原样。所以谱值只需 /100 一次（signed）。
            if (fe.enabled) {
                out.cargb_on = true;
                out.cargb_r  = (fe.cp_car_r  > -9000.0f) ? fe.cp_car_r  / 100.0f : 0.0f;
                out.cargb_g  = (fe.cp_car_g  > -9000.0f) ? fe.cp_car_g  / 100.0f : 0.0f;
                out.cargb_b  = (fe.cp_car_b  > -9000.0f) ? fe.cp_car_b  / 100.0f : 0.0f;
                out.cargb_br = (fe.cp_car_br > -9000.0f) ? fe.cp_car_br / 100.0f : 0.0f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.cargb_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsThreshold)) {
            // 6.427：CameraFilterPack_Colors_Threshold（q_Colors_Threshold_01.asm）
            if (fe.enabled) {
                out.thr_on = true;
                out.thr_val = (fe.cp_cthr > -9000.0f) ? fe.cp_cthr : 0.3f;
                if (out.thr_val > 1.5f) out.thr_val /= 100.0f;   // 百分比量纲
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.thr_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FXScan)) {
            // 6.426：CameraFilterPack_FX_Scan（fxs_01.asm）
            //   IL：_Value=Size(.025) / _Value2=Speed(1) / _Value3 / _Value4；shader 读 cb0[2].x/.y/.z
            if (fe.enabled) {
                out.fxscan_on = true;
                if (fxscan_on_t < 0) fxscan_on_t = fe.t_ns;
                out.fxscan_size = (fe.cp_scan_size > -9000.0f) ? fe.cp_scan_size : 0.025f;
                if (out.fxscan_size > 1.5f) out.fxscan_size /= 100.0f;   // 百分比量纲
                out.fxscan_speed = (fe.cp_scan_speed > -9000.0f) ? fe.cp_scan_speed : 1.0f;
                if (out.fxscan_speed > 1.5f) out.fxscan_speed /= 100.0f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.fxscan_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FXGrid)) {
            // 6.425：CameraFilterPack_FX_Grid（fxg_01.asm）
            //   IL：_TimeX / _Distortion；shader 只读 cb0[2].y（_Distortion），.ctor 1.0
            if (fe.enabled) {
                out.fxgrid_on = true;
                out.fxgrid_s = (fe.cp_fxgrid_s > -9000.0f) ? fe.cp_fxgrid_s : 1.0f;
                if (out.fxgrid_s > 1.5f) out.fxgrid_s /= 100.0f;   // 百分比量纲
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.fxgrid_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DrawingComics)) {
            // 6.422：CameraFilterPack_Drawing_Comics（dc_01.asm）
            //   IL：只 SetFloat _TimeX / _DotSize；.ctor DotSize=0.5，shader 只读 cb0[4].x
            if (fe.enabled) {
                out.comics_on = true;
                out.comics_dot = (fe.cp_comics_dot > -9000.0f) ? fe.cp_comics_dot : 0.5f;
                if (out.comics_dot > 1.5f) out.comics_dot /= 100.0f;   // 百分比量纲
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.comics_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DrawingToon)) {
            // 6.421：CameraFilterPack_Drawing_Toon（dtoon_01.asm + temp\il_toon.txt）
            //   IL：_TimeX（shader 不用）、_Distortion = Threshold、_DotSize = DotSize，都进 material
            //   缺省各 1.0（.ctor 真值）
            if (fe.enabled) {
                out.toon_on = true;
                out.toon_thr = (fe.cp_toon_thr > -9000.0f) ? fe.cp_toon_thr : 1.0f;
                if (out.toon_thr > 1.5f) out.toon_thr /= 100.0f;   // 参数是百分比单位
                out.toon_dot = (fe.cp_toon_dot > -9000.0f) ? fe.cp_toon_dot : 1.0f;
                if (out.toon_dot > 1.5f) out.toon_dot /= 100.0f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.toon_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FX8bitsGb)) {
            // 6.420：CameraFilterPackLegacy_FX_8bits_gb（f8gb_01.asm + temp\il_8bits.txt）
            //   shader 只读 cb0[2].x = _TimeX（抖动哈希种子）、cb0[2].w = _Distortion（= Brightness，
            //   加在采样色上；IL 214D-2160：Brightness==0 → 0.001）、cb0[3] = _MainTex_ST。
            //   IL：GetTemporary(160,144) → Blit(src→tmp) → tmp.filterMode=Point → Blit(tmp→dst)
            if (fe.enabled) {
                out.gb_on = true;
                if (gb_on_t < 0) gb_on_t = fe.t_ns;
                float bv = (fe.cp_gb_bright > -9000.0f) ? fe.cp_gb_bright : 0.0f;
                if (bv == 0.0f) bv = 0.001f;   // IL：Brightness==0 → 0.001
                out.gb_bright = bv;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.gb_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::EarthQuake)) {
            // 6.374：CameraFilterPack/FX_EarthQuake。真值 temp\evidence\shaders\eq_p1.asm（46 行）+ eq_il.txt：
            //   shader 引用的只有 cb0[2]=(_TimeX,_Value=Speed,_Value2=X,_Value3=Y) 与 cb0[4]=_MainTex_ST，
            //   _TimeX 是组件寿命（OnRenderImage 里 += deltaTime，>100 归零），Speed/X/Y 由组件字段给。
            //   intensity 字段根本不进计算。反射层未初始化未传字段置 0（非 ctor Speed=15/X=Y=0.008）。
            if (fe.enabled) {
                out.eq_on = true;
                // 真值口径：shader 只读 cb0[2] = (_TimeX, Speed, X, Y)，intensity 完全不进计算。
                //   反射层未传字段置 0（非 ctor Speed=15/X=Y=0.008）；0 ⇒ s1=0、offset=0 恒等。
                out.eq_speed = fe.eq_speed;
                out.eq_x = fe.eq_x;
                out.eq_y = fe.eq_y;
                out.filter_val[fe.filter_id] = 1.0f;   // 兼作 need_post 的"有滤镜"判据（中性=0）
            } else {
                out.eq_on = false;
                out.eq_speed = out.eq_x = out.eq_y = 0.0f;
                // 6.520：关掉时必须把 filter_val 归 0。否则留着的 1.0 会让顺序链判据
                //   `|val-中性|>1e-6` 恒真 ⇒ 每帧凭空多一趟 EarthQuake
                //   （13.62 s 原版 en=False，我方链里却排着 52(1.000)）。
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::SuperComputer)) {
            // 6.375：AAA_SuperComputer 独立开关（此前并进 Glitch，会把 Glitch 误关）。
            //   像素效果见 post.hlsl 的 6.375 段；参数全是组件 .ctor 真值，写死。
            if (fe.enabled) {
                out.sc_on = true;
                out.sc_alpha = fe.sc_alpha;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.sc_on = false;
                out.sc_alpha = 0.0f;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::EdgeEdge)) {
            // 6.376：CameraFilterPack/Edge_Edge_filter。真值 edge_p1.asm（47 行）+ edge_il.txt：
            //   o.rgb = c.rgb + len·(_RedAmplifier,_GreenAmplifier,_BlueAmplifier)，len = sqrt(dp4(|∇|*0.5))；
            //   反射层未传字段置 0（非 ctor Green=2.0）。amp 已是 0..1（chart.cpp /100）。
            if (fe.enabled) {
                out.edge_edge_on = true;
                out.edge_amp_r = fe.edge_amp_r;
                out.edge_amp_g = fe.edge_amp_g;
                out.edge_amp_b = fe.edge_amp_b;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.edge_edge_on = false;
                out.edge_amp_r = out.edge_amp_g = out.edge_amp_b = 0.0f;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorSwitching)) {
            // 6.376：CameraFilterPack/Color_Switching。真值 cs_p1.asm（ps 全式）：
            //   uv 直接采样，然后按 cb0[2].y（=组件 int 字段 Color，经 `_Distortion` 传入）做 6 路
            //   `sample t0.<swizzle>`：0→rgb、1→(r,b,g)、2→(g,b,r)、3→(g,r,b)、4→(b,g,r)、5→(b,r,g)，
            //   其余值 rgb=(1,1,1)（白）。alpha 恒 1。intensity 不进计算（组件没有强度字段）。
            if (fe.enabled) {
                out.cs_on = true;
                out.cs_mode = static_cast<int>(std::lround(fe.cs_mode));
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.cs_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsRgbClamp)) {
            // 6.378：CameraFilterPack/Colors_RgbClamp。真值 rgbclamp_p1.asm（ps 全式）：
            //   逐通道 max/min 到 [Start, End]（R/G/B 各自），再整体 max 到 RGB_Start、min 到 RGB_End；
            //   alpha 直通。intensity 不进计算（组件无强度字段），全部自由度都在 filterProperties。
            //   .ctor 只赋 4 个 End=1.0（Red/Green/Blue/RGB），Start 是字段默认 0.0 ⇒ 缺省恒等。
            //   谱面值是百分比（0..100），这里统一 /100。
            if (fe.enabled) {
                out.rgbc_on = true;
                out.rgbc_r0 = fe.clamp_r0 * 0.01f;
                out.rgbc_r1 = fe.clamp_r1 * 0.01f;
                out.rgbc_g0 = fe.clamp_g0 * 0.01f;
                out.rgbc_g1 = fe.clamp_g1 * 0.01f;
                out.rgbc_b0 = fe.clamp_b0 * 0.01f;
                out.rgbc_b1 = fe.clamp_b1 * 0.01f;
                out.rgbc_s0 = fe.clamp_s0 * 0.01f;
                out.rgbc_s1 = fe.clamp_s1 * 0.01f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.rgbc_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ExtraRotation)) {
            // 6.379：CameraFilterPack/EXTRA_Rotation。真值 er1.asm（ps_4_0 10 条指令）+ extrarot_il.txt：
            //   ps 只读 cb0[2].y/z/w = (_Value, _Value2, _Value3) = (-Rotation, PositionX, PositionY)；
            //   Value4 不进 ps（IL 里设了但汇编写死 0.5 加数）。intensity 不进计算（组件无强度字段）。
            //   Pos 是 0..100 百分比 ⇒ /100；Rotation 是角度（度），原样取负。
            if (fe.enabled) {
                out.er_on = true;
                out.er_deg = -fe.er_deg;
                out.er_px = fe.er_px * 0.01f;
                out.er_py = fe.er_py * 0.01f;
                out.er_plane = fe.plane;   // 1=Foreground 整幅 / 0=Background 只背景
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.er_on = false;
                out.er_deg = 0.0f;
                out.er_px = 0.5f;
                out.er_py = 0.5f;
                out.er_plane = 1;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Dissipation)) {
            // 6.380：CameraFilterPack_Distortion_Dissipation。真值 dissipation_ps.asm：
            //   inten = max(uv.y + 6·frac(_Value/3) - uv.x - 1, 0)²，唯一自由度就是 _Value=Dissipation；
            //   _TimeX（cb0[2].x）ps 不读 ⇒ 静态。intensity 不进计算（组件无强度字段）。
            //   反射层真值（ffxSetFilterAdvancedPlus.cs:205 / RDEditorUtils.FilterFieldToUnit）：
            //   Dissipation 是 float 且字段名不含 rotation ⇒ 单位 %，谱面值 /100 后进组件
            //   （探针 CB 实测：谱 2 ⇒ _Value=0.0200）。
            if (fe.enabled) {
                out.diss_on = true;
                out.diss_val = fe.diss_val * 0.01f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.diss_on = false;
                out.diss_val = 1.0f;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FullColors)) {
            // 6.381：CameraFilterPack_Colors_Adjust_FullColors。真值 colors_adjust_fullcolors_ps.asm：
            //   o.r = dot(c, Red_*)   + Red_Constant
            //   o.g = dot(c, Green_*) + Green_Constant
            //   o.b = dot(c, Blue_*)  + Blue_Constant     （组件 IL 每个 SetFloat 都 /100）
            //   .ctor 只给 Red_R/Green_G/Blue_B=100 ⇒ 缺省恒等；intensity 不进计算。
            if (fe.enabled) {
                out.fc_on = true;
                out.fc_rr = fe.fc_rr * 0.01f; out.fc_rg = fe.fc_rg * 0.01f; out.fc_rb = fe.fc_rb * 0.01f;
                out.fc_gr = fe.fc_gr * 0.01f; out.fc_gg = fe.fc_gg * 0.01f; out.fc_gb = fe.fc_gb * 0.01f;
                out.fc_br = fe.fc_br * 0.01f; out.fc_bg = fe.fc_bg * 0.01f; out.fc_bb = fe.fc_bb * 0.01f;
                out.fc_cr = fe.fc_cr * 0.01f; out.fc_cg = fe.fc_cg * 0.01f; out.fc_cb = fe.fc_cb * 0.01f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.fc_on = false;
                out.fc_rr = 1.0f; out.fc_rg = 0.0f; out.fc_rb = 0.0f;
                out.fc_gr = 0.0f; out.fc_gg = 1.0f; out.fc_gb = 0.0f;
                out.fc_br = 0.0f; out.fc_bg = 0.0f; out.fc_bb = 1.0f;
                out.fc_cr = 0.0f; out.fc_cg = 0.0f; out.fc_cb = 0.0f;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ElectricGradient)) {
            // 6.382：CameraFilterPack_Gradients_ElectricGradient。真值 gradients_electricgradient_ps.asm：
            //   v = lum + Switch·(1-2lum)（lum = dot(c,(0.2126,0.7152,0.0722))）
            //   tgt = (saturate(8v-6.3), saturate(s²), saturate(1.7v³))，s = x²(3-2x)，x=saturate((v-0.6)·3.3333)
            //   out = c + Fade·(tgt - c)（Fade>1 允许超范围，照抄）
            //   反射层真值：Switch/Fade 是 float 且不含 rotation ⇒ 单位 %，谱面值 /100 后进组件
            //   （探针 CB 实测：Switch 5 ⇒ _Value=0.0500，Fade 30 ⇒ _Value2=0.3000）。
            //   .ctor 各 1.0；intensity 不进计算。
            if (fe.enabled) {
                out.eg_on = true;
                out.eg_switch = fe.eg_switch * 0.01f;
                out.eg_fade = fe.eg_fade * 0.01f;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                out.eg_on = false;
                out.eg_switch = 1.0f;
                out.eg_fade = 1.0f;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Funk)) {
            if (fe.enabled) {
                if (funk_on_t < 0) funk_on_t = fe.t_ns;
                out.funk_on = true;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                if (funk_on_t >= 0) { funk_acc_ns += std::max<int64_t>(0, fe.t_ns - funk_on_t); funk_on_t = -1; }
                out.funk_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::EightiesTV)) {
            if (fe.enabled) {
                if (e80_on_t < 0) e80_on_t = fe.t_ns;
                out.e80_on = true;
                out.filter_val[fe.filter_id] = 1.0f;
            } else {
                if (e80_on_t >= 0) { e80_acc_ns += std::max<int64_t>(0, fe.t_ns - e80_on_t); e80_on_t = -1; }
                out.e80_on = false;
                out.filter_val[fe.filter_id] = 0.0f;
            }
            filter_from_adv[fe.filter_id] = fe.advanced;
            continue;
        }
        if (fe.filter_id > 0 && fe.filter_id < static_cast<uint8_t>(FilterType::Count)) {
            // 6.276：默认目标值是"关闭值"，Fisheye 关闭值是中性 0.5（不是 0），见上面 init 注释。
            float target = (fe.filter_id == static_cast<uint8_t>(FilterType::Fisheye)) ? 0.5f : 0.0f;
            if (fe.filter_id == static_cast<uint8_t>(FilterType::Waves)) target = -1.0f;   // 关闭值见 init 注释
            if (fe.filter_id == static_cast<uint8_t>(FilterType::LightWater)) target = -1.0f;   // 6.523：同 Waves
            if (fe.enabled) {
                if (fe.filter_id == static_cast<uint8_t>(FilterType::Fisheye)) {
                    // EXACT：ffxSetFilterPlus.cs case Filter.Fisheye:
                    //   CameraFilterPackLegacy_Distortion_FishEye.Distortion = fIntensity（= intensity/100）
                    //   shader 里 t = _Distortion - 0.5，t=0 恒等、t=-0.5 枕形、t=+0.5 桶形
                    //   ⇒ intensity=0 是合法畸变，不能被当成"关"（原版 I=0 帧 meanabs=68.50 实证）
                    target = fe.intensity / 100.0f;
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::Aberration)) {
                    // EXACT：ffxSetFilterPlus.cs:152
                    //   CameraFilterPackLegacy_Color_Chromatic_Aberration.Offset = fIntensity*0.04 - 0.02
                    // 其中 fIntensity = 谱面 intensity/100（0..1）。Offset 直接就是 UV 平移量，
                    // 不再乘任何系数，也不取绝对值（负值会反向平移，谱面里 intensity<50 就是负的）。
                    target = (fe.intensity / 100.0f) * 0.04f - 0.02f;
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::Waves)) {
                    // EXACT：ffxSetFilterPlus.cs  case Filter.Waves:
                    //   CameraFilterPackLegacy_Distortion_Wave_Horizontal.WaveIntensity = 10f * fIntensity
                    //   fIntensity = intensity / 100（此处不能用 0..1，谱面 intensity 可达 2121211）
                    // wave_1.asm：W 只进 sin/cos 相位，振幅恒 0.009 / 0.005 UV：
                    //   uv.x += 0.005*sin((W-10)*(0.10*tx+v)) + 0.009*cos(W*(0.07*tx+v))
                    // 所以 2121211 → W=212121 → 每屏上万周期，混叠成细噪（82 s 满屏噪的真身）
                    // Waves 的写入是瞬时的（原版直接 SetFloat，没有补间）；组件 en=0 时
                    //   立即不再渲染 ⇒ 关态直接落到 -1（跳过），不做指数逼近，
                    //   否则残留的正值会让 W≈0 的 cos(0)=1 变成整屏 17 px 平移（SUPERMIX t=3 实测）。
                    out.filter_val[fe.filter_id] = fe.enabled ? fe.intensity * 0.1f : -1.0f;
                    // 6.386：_TimeX 从首次启用时刻开始累计启用时长（台账 6.386 真值 5.006/8.003）
                    if (waves_on_t < 0) waves_on_t = fe.t_ns;
                    continue;
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::LightWater)) {
                    // EXACT：ffxSetFilterPlus.cs case Filter.LightWater:
                    //   CameraFilterPack_Light_Water2.Intensity = 2.4f * fIntensity
                    // 组件 IL（temp\evidence\lightwater_il.txt:192-215）SetFloat 只写
                    //   _TimeX / _Value=Speed / _Value2=Speed_X / _Value3=Speed_Y / _Value4=Intensity，
                    //   Speed 三兄弟保持 .ctor 默认（0.2 / 0.2 / 0.3），强度只进 _Value4。
                    // 与 Waves 同理：SetFloat 瞬时生效，关态直接落 -1（跳过），不做指数逼近。
                    out.filter_val[fe.filter_id] = fe.enabled ? 2.4f * (fe.intensity / 100.0f) : -1.0f;
                    if (lw_on_t < 0) lw_on_t = fe.t_ns;
                    continue;
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::HueRotate)) {
                    // EXACT：hue_1.asm  r0.x = _TimeX * _Speed
                    //   _Speed 来自 filterProperties 的 filter_Speed（% 原始值，运行时 /100）
                    //   filter_val 在这里承载 Speed（不是"强度"），角度由 renderer 用 hue_time 乘出来
                    // 2026-12-17 实测：无 filterProperties 时原版等于恒等（刺激图六色块 0 差，角度=0），
                    //   旧缺省 0.1（"Speed=10"）没有任何真值依据，会给出 ~14° 色偏。缺省改 0。
                    target = ap(fe.cp_zoomspeed >= 0.0f, fe.cp_zoomspeed / 100.0f, 0.0f,
                                hue_seen ? out.filter_val[fe.filter_id] : 0.0f);
                    hue_t0_ns = fe.t_ns;
                    hue_seen = true;
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::Grayscale)) {
                    // EXACT：ffxSetFilterPlus.cs `case Filter.Grayscale:` →
                    //   CameraFilterPackLegacy_Color_GrayScale.Intensity = fIntensity（**不钳位**）
                    //   SUPERMIX 13.5 s 真值 Intensity=-0.550、en=True；旧代码落到通用分支
                    //   clamp(intensity/100, 0, 3) ⇒ 负值被抹成 0，该支从未生效。
                    target = std::clamp(fe.intensity / 100.0f, -2.0f, 2.0f);
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::Posterize)) {
                    // SRC: ffxSetFilterPlus.SetFilter → Posterize = intensity/100 * 20（TV_Posterize 当 _Distortion）
                    target = fe.intensity * 0.2f;
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::Sepia)) {
                    // EXACT：ffxSetFilterPlus.cs case Filter.Sepia:
                    //   CameraFilterPackLegacy_Color_Sepia.Intensity = fIntensity（不钳位）
                    //   着色器（temp\rdc\ps\sepia_398.asm）：out = c + k*(c-lum) + k*(0.437,0.171,0.078)
                    target = std::clamp(fe.intensity / 100.0f, -1.0f, 1.0f);
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::Invert)) {
                    // SRC: ffxSetFilterPlus.cs `case Filter.Invert:` 落在空 fallthrough 组
                    //   （EightiesTV/FiftiesTV/Arcade/Glitch/Neon/Handheld/NightVision/Funk 同一组），
                    //   不给组件写任何字段 ⇒ 启用即全量反色，与 intensity 无关。
                    //   实测：I=50 时原版输出仍是 255-c（我方旧实现 lerp 出 127 灰）。
                    target = fe.enabled ? 1.0f : 0.0f;
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::MotionBlur)) {
                    // EXACT：ffxSetFilterPlus.cs:141-145
                    //   CameraMotionBlur.velocityScale = 0.375f * fIntensity
                    //   fIntensity = 谱面 intensity / 100 ⇒ 500 时 = 1.875（_filters.txt 实测）
                    target = 0.375f * (fe.intensity / 100.0f);
                } else {
                    target = std::clamp(fe.intensity / 100.0f, 0.0f, 3.0f);
                }
            }
            // 6.386：Waves 关闭 ⇒ 把该段启用时长结算进 waves_acc_ns（enabled 分支在上面已 continue）
            if (fe.filter_id == static_cast<uint8_t>(FilterType::Waves) && !fe.enabled && waves_on_t >= 0) {
                waves_acc_ns += std::max<int64_t>(0, fe.t_ns - waves_on_t);
                waves_on_t = -1;
            }
            // 6.393：LightWater 关闭 ⇒ 结算该段启用时长
            // 6.404：Blur_Noise 关闭 ⇒ 结算该段启用时长
            if (fe.filter_id == static_cast<uint8_t>(FilterType::LightWater) && !fe.enabled && lw_on_t >= 0) {
                lw_acc_ns += std::max<int64_t>(0, fe.t_ns - lw_on_t);
                lw_on_t = -1;
            }
            // 6.416：TV_Old 的时间与 TV_Rgb 的参数在事件循环里直接结算（见上方 TVOld/TVRgb 分支）
            out.filter_val[fe.filter_id] += (target - out.filter_val[fe.filter_id]) * u;
            filter_from_adv[fe.filter_id] = fe.advanced;
        }
    }
    // 诊断开关：临时整体关掉本批 7 支（6.376-6.382），用于定位残差来源。
    {
        const char* ab = EngineConfig::get().raw("HYPERORBIT_ABLATE_NEW7");
        if (ab && *ab) {
            if (ab[0] == '1') {
                out.edge_edge_on = false; out.cs_on = false; out.rgbc_on = false; out.er_on = false;
                out.diss_on = false; out.fc_on = false; out.eg_on = false;
            }
        }
    }
    // fdbg=1 时打印本帧落地的关键滤镜值（Fisheye 0.5 = 恒等、Waves -1 = 关）
    if (EngineConfig::get().fdbg) {
        std::fprintf(stderr, "[filterdbg] t=%.3f waves=%.6f fisheye=%.6f blur=%.6f wsH=%.2f\n",
                     static_cast<double>(t_ns) / 1e9,
                     out.filter_val[static_cast<size_t>(FilterType::Waves)],
                     out.filter_val[static_cast<size_t>(FilterType::Fisheye)],
                     out.filter_val[static_cast<size_t>(FilterType::Blur)],
                     out.filter_val[static_cast<size_t>(FilterType::WideScreenH)]);
    }
    // 6.386：Waves 的 _TimeX = Σ启用时长（不含 +1；>100 归零同原版 OnRenderImage）
    if (out.filter_val[static_cast<size_t>(FilterType::Waves)] >= 0.0f) {
        double acc = static_cast<double>(waves_acc_ns) / 1e9;
        if (waves_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - waves_on_t)) / 1e9;
        double wt = acc;
        if (wt > 100.0) wt = std::fmod(wt, 100.0);
        out.waves_time = static_cast<float>(wt);
    }
    // 6.393：LightWater 的 _TimeX = 1.0 + Σ启用时长（IL：TimeX > 100 时归 **0**，不是 fmod）
    {
        const float lwv = out.filter_val[static_cast<size_t>(FilterType::LightWater)];
        out.lw_on = lwv >= 0.0f;
        if (out.lw_on) {
            out.lw_inten = std::max(0.0f, lwv);
            double acc = static_cast<double>(lw_acc_ns) / 1e9;
            if (lw_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - lw_on_t)) / 1e9;
            double wt = 1.0 + acc;
            if (wt > 100.0) wt = 0.0;
            out.lwater_time = static_cast<float>(wt);
            // 调试探针：原版 _TimeX 是「组件寿命 = 物理运行时长」，probe 跳段下 ≈3.2 s，与谱时刻无关
            //   （6.387.4）。本探针只用于标定相位，不参与正式行为。
            if (const char* lwo = EngineConfig::get().raw("HYPERORBIT_LWTIME"))
                out.lwater_time = static_cast<float>(std::atof(lwo));
        } else {
            out.lw_inten = 0.0f;
        }
    }
    // 6.426：FX_Scan 的 _TimeX（同一套累加模型：启用起算 + 初值 1.0，>100 归 0）
    if (fxscan_on_t >= 0) {
        double st = static_cast<double>(std::max<int64_t>(0, t_ns - fxscan_on_t)) / 1e9;
        if (st > 100.0) st = 0.0;
        out.fxscan_time = static_cast<float>(st);
    }
    // 6.420：FX_8bits_gb 的 _TimeX（TimeX += deltaTime，初值 1.0，>100 归 0）
    if (gb_on_t >= 0) {
        double wt = 1.0 + static_cast<double>(std::max<int64_t>(0, t_ns - gb_on_t)) / 1e9;
        if (wt > 100.0) wt = 0.0;
        out.gb_time = static_cast<float>(wt);
    }
    // 6.416：TV_Old 的 T 每帧按「首次启用时刻」连续结算（禁用不清零）；TV_Rgb 无时间项
    {
        if (tvo_on_t >= 0) {
            double wt = 1.0 + static_cast<double>(std::max<int64_t>(0, t_ns - tvo_on_t)) / 1e9;
            if (wt > 100.0) wt = 0.0;
            out.tvold_time = static_cast<float>(wt);
        }
    }
    // 6.404：Blur_Noise 的 _TimeX = 1.0 + Σ启用时长（>100 归 0）
    if (out.bnoise_on) {
        double acc = static_cast<double>(bn_acc_ns) / 1e9;
        if (bn_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - bn_on_t)) / 1e9;
        double wt = 1.0 + acc;
        if (wt > 100.0) wt = 0.0;
        out.bnoise_time = static_cast<float>(wt);
    }
    // 6.406：TV_Chromatical 的 _TimeX = 2*Σ启用秒（IL 里 TimeX += dt*2，初值 0，>100 归 0）
    if (out.ctv_on) {
        double acc = 0.0;   // 每段从 0 起算（组件实例重建）
        if (ctv_on_t >= 0) acc = static_cast<double>(std::max<int64_t>(0, t_ns - ctv_on_t)) / 1e9;
        double wt = 2.0 * acc;
        if (wt > 100.0) wt = 0.0;
        out.ctv_time = static_cast<float>(wt);
    }
    // 取证口：强制 _TimeX 以定位原版相位（HYPERORBIT_CTV_TX=8.0）
    if (out.ctv_on) {
        static const char* kCtvTx = std::getenv("HYPERORBIT_CTV_TX");
        if (kCtvTx) out.ctv_time = static_cast<float>(std::atof(kCtvTx));
    }
    // 6.408：FX_Glitch2 的 amt = cb0[2].y = filter_Glitch/100（CB 实值 0/0.5/1.0），
    //   事件段内恒定，不做时间累加；gl2_amt 已在事件解析段写入，此处不重算。
    // 6.407：TV_Distorted 的 _TimeX = 1 + 本段秒（每段重建，>100 归 0）
    if (out.tvd_on) {
        double acc = 0.0;
        if (tvd_on_t >= 0) acc = static_cast<double>(std::max<int64_t>(0, t_ns - tvd_on_t)) / 1e9;
        double wt = 1.0 + acc;
        if (wt > 100.0) wt = 0.0;
        out.tvd_time = static_cast<float>(wt);
    }
    // 6.413：TV_Noise 的 _TimeX = 1 + 本段秒
    if (out.tvq_on) {
        double acc = 0.0;
        if (tvq_on_t >= 0) acc = static_cast<double>(std::max<int64_t>(0, t_ns - tvq_on_t)) / 1e9;
        double wt = 1.0 + acc;
        if (wt > 100.0) wt = 0.0;
        out.tvq_time = static_cast<float>(wt);
        static const char* kTvqT = std::getenv("HYPERORBIT_TVQ_T");
        if (kTvqT) out.tvq_time = static_cast<float>(std::atof(kTvqT));
    }
    // 6.412：Dream2 的 _TimeX = 1 + Σ启用时长（6.534 改 acc 口径，见 on_t 声明处注释）
    if (out.dd2_on) {
        double acc = static_cast<double>(dd2_acc_ns) / 1e9;
        if (dd2_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - dd2_on_t)) / 1e9;
        double wt = 1.0 + acc;
        if (wt > 100.0) wt = 0.0;
        out.dd2_time = static_cast<float>(wt);
    }
    // 6.411：Distortion_Flag 的 _TimeX = 1 + 本段秒
    if (out.dfg_on) {
        double acc = 0.0;
        if (dfg_on_t >= 0) acc = static_cast<double>(std::max<int64_t>(0, t_ns - dfg_on_t)) / 1e9;
        double wt = 1.0 + acc;
        if (wt > 100.0) wt = 0.0;
        out.dfg_time = static_cast<float>(wt);
    }
    // 6.410：TV_VHS 的 _TimeX = 1 + Σ启用时长（.ctor 初值 1，>100 归 0；6.534 改 acc 口径）
    if (out.tvh_on) {
        double acc = static_cast<double>(tvh_acc_ns) / 1e9;
        if (tvh_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - tvh_on_t)) / 1e9;
        double wt = 1.0 + acc;
        if (wt > 100.0) wt = 0.0;
        out.tvh_time = static_cast<float>(wt);
    }
    // 6.409：Distortion_Dream 的 _TimeX = 1 + 本段秒（.ctor 初值 1，每帧 += dt，>100 归 0）
    if (out.dd_on) {
        double acc = 0.0;
        if (dd_on_t >= 0) acc = static_cast<double>(std::max<int64_t>(0, t_ns - dd_on_t)) / 1e9;
        double wt = 1.0 + acc;
        if (wt > 100.0) wt = 0.0;
        out.dd_time = static_cast<float>(wt);
        static const char* kDdTx = std::getenv("HYPERORBIT_DD_TX");
        if (kDdTx) out.dd_time = static_cast<float>(std::atof(kDdTx));
    }
    // 6.405：TV_Artefact 的 _TimeX 同语义（1.0 + Σ启用时长，>100 归 0）
    if (out.tar_on) {
        double acc = static_cast<double>(tar_acc_ns) / 1e9;
        if (tar_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - tar_on_t)) / 1e9;
        double wt = 1.0 + acc;
        if (wt > 100.0) wt = 0.0;
        out.tar_time = static_cast<float>(wt);
    }
    if (out.tvnoise_on && tv_seen) {
        double tv = static_cast<double>(t_ns - tv_t0_ns) / 1e9;        // 原版 OnRenderImage: TimeX += deltaTime; if (TimeX > 100) TimeX = 0
        if (tv < 0.0) tv = 0.0;
        if (tv > 100.0) tv = std::fmod(tv, 100.0);
        out.tvnoise_time = static_cast<float>(tv);
    }
    if (out.filter_val[static_cast<size_t>(FilterType::HueRotate)] > 0.0001f && hue_seen) {
        // 原版 OnRenderImage: TimeX += deltaTime; if (TimeX > 100) TimeX = 0；TimeX 初值 1
        double ht = 1.0 + static_cast<double>(t_ns - hue_t0_ns) / 1e9;
        if (ht > 100.0) ht = std::fmod(ht, 100.0);
        out.hue_time = static_cast<float>(ht);
    }
    if (out.om2_on) {
        double ot = 1.0 + static_cast<double>(std::max<int64_t>(0, t_ns - out.om2_t0_ns)) / 1e9;
        if (ot > 100.0) ot = std::fmod(ot, 100.0);
        out.om2_time = static_cast<float>(ot);
    }
    // 6.356：Compression 的 _TimeX = 1 + Σ(启用时长)（区间累加；仍在开启中的那段按 t_ns 结算）
    {
        double acc = static_cast<double>(comp_acc_ns) / 1e9;
        if (comp_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - comp_on_t)) / 1e9;
        double ct = 1.0 + acc;
        if (ct > 100.0) ct = 0.0;   // 原版 OnRenderImage: if (TimeX > 100) TimeX = 0
        out.comp_time = static_cast<float>(ct);
    }
    // 6.444：Distortion_Flush 的 _TimeX（同口径）
    {
        double acc = static_cast<double>(flush_acc_ns) / 1e9;
        if (flush_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - flush_on_t)) / 1e9;
        double tt = 1.0 + acc;
        if (tt > 100.0) tt = 0.0;
        out.flush_time = static_cast<float>(tt);
    }
    for (size_t g = 0; g < VfxState::kGenFilterCap; ++g) {
        if (!out.gen[g].on || g >= std::size(kGenMeta)) continue;
        double acc = static_cast<double>(gen_acc_ns[g]) / 1e9;
        if (gen_on_t[g] >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - gen_on_t[g])) / 1e9;
        double tt = 0.0;
        switch (kGenMeta[g].time_mode) {
            case GenTimeMode::None: tt = 0.0; break;
            case GenTimeMode::LifeFrom1Wrap100: tt = 1.0 + acc; if (tt > 100.0) tt = 0.0; break;
            case GenTimeMode::LifeFrom0Wrap100: tt = acc; if (tt > 100.0) tt = 0.0; break;
            case GenTimeMode::LifeFrom1: tt = 1.0 + acc; break;
            case GenTimeMode::LifeFrom0: tt = acc; break;
            case GenTimeMode::ScaledP0Wrap100: tt = 1.0 + acc * static_cast<double>(out.gen[g].p[0]); if (tt > 100.0) tt = 0.0; break;
        }
        out.gen[g].time_x = static_cast<float>(tt);
    }
    // 6.443：TV_Videoflip 的 _TimeX（同口径）
    {
        double acc = static_cast<double>(tflip_acc_ns) / 1e9;
        if (tflip_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - tflip_on_t)) / 1e9;
        double tt = 1.0 + acc;
        if (tt > 100.0) tt = 0.0;
        out.tvflip_time = static_cast<float>(tt);
    }
    // 6.449：FX_ZebraColor 的 _TimeX（同口径）
    {
        double acc = static_cast<double>(zebra_acc_ns) / 1e9;
        if (zebra_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - zebra_on_t)) / 1e9;
        double tt = 1.0 + acc;
        if (tt > 100.0) tt = 0.0;
        out.zebra_time = static_cast<float>(tt);
    }
    // 6.358：LED 的 _TimeX 同 Compression 口径（1 + Σ启用时长，>100 归零）
    {
        double acc = static_cast<double>(led_acc_ns) / 1e9;
        if (led_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - led_on_t)) / 1e9;
        double lt = 1.0 + acc;
        if (lt > 100.0) lt = 0.0;
        out.led_time = static_cast<float>(lt);
    }
    // 6.395：Funk / TV_80 的 _TimeX —— 与 Compression/LED 同口径（1 + Σ启用时长；>100 归零）
    {
        double acc = static_cast<double>(funk_acc_ns) / 1e9;
        if (funk_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - funk_on_t)) / 1e9;
        double ft = 1.0 + acc;
        if (ft > 100.0) ft = 0.0;
        out.funk_time = static_cast<float>(ft);
        out.funk_on = out.filter_val[static_cast<size_t>(FilterType::Funk)] > 0.5f;
        // 调试探针：标定相位用（与 HYPERORBIT_LWTIME 同性质，不参与正式行为）
        if (const char* fto = EngineConfig::get().raw("HYPERORBIT_FUNKTIME"))
            out.funk_time = static_cast<float>(std::atof(fto));
    }
    {
        double acc = static_cast<double>(e80_acc_ns) / 1e9;
        if (e80_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - e80_on_t)) / 1e9;
        double et = 1.0 + acc;
        if (et > 100.0) et = 0.0;
        out.e80_time = static_cast<float>(et);
        out.e80_on = out.filter_val[static_cast<size_t>(FilterType::EightiesTV)] > 0.5f;
        if (const char* eto = EngineConfig::get().raw("HYPERORBIT_E80TIME"))
            out.e80_time = static_cast<float>(std::atof(eto));
    }
    // 6.362：Blizzard 的 _TimeX 与 Compression/LED 同口径（1 + Σ启用时长；>100 归零）
    {
        double acc = static_cast<double>(bliz_acc_ns) / 1e9;
        if (bliz_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - bliz_on_t)) / 1e9;
        double bt = 1.0 + acc;
        if (bt > 100.0) bt = 0.0;
        out.bliz_time = static_cast<float>(bt);
    }
    // 6.364 / 6.367：Rain 的 _TimeX —— 原版在 Update 里每帧 TimeX += deltaTime（>100 归零），
    //   进 shader 的是 cb0[2].x；asm 37-40 行把它与 Speed(0.275) 相乘当纵向相位 ts。
    //   本字段仍按"滤镜开启区间累加"口径算（与 Blizzard 一致），并由此派生 rain_a = _TimeX·Speed。
    {
        double acc = static_cast<double>(rain_acc_ns) / 1e9;
        if (rain_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - rain_on_t)) / 1e9;
        double rt = 1.0 + acc;
        if (rt > 100.0) rt = 0.0;
        out.rain_time = static_cast<float>(rt);
        out.rain_a = out.rain_time * 0.275f;   // ts = cb0[2].x·cb0[3].x
        static const char* kRainA = std::getenv("HYPERORBIT_RAIN_A");
        if (kRainA) out.rain_a = static_cast<float>(std::atof(kRainA));
    }
    // 6.370：Static(Noise_TV) 的 _TimeX —— 原版组件在 OnRenderImage 里 `TimeX += deltaTime; if (>100) TimeX = 0`，
    //   从组件被创建（谱加载）起一直走，不看段落开关。实测两次运行同一 song_t=125.5 分别是 4.691 与 2.702
    //   ⇒ 起点含加载/启动延时，**逐运行不同**，图案相位本来就不可对拍（判据走统计量）。
    //   我方用「谱时间 + 1」还原这条轴（同一帧内与原版只差一个加载延时）。
    {
        double st = 1.0 + static_cast<double>(std::max<int64_t>(0, t_ns)) / 1e9;
        if (st > 100.0) st = 0.0;   // 原版 if (TimeX > 100) TimeX = 0
        out.static_time = static_cast<float>(st);
        static const char* kStaticT = std::getenv("HYPERORBIT_STATIC_T");
        if (kStaticT) out.static_time = static_cast<float>(std::atof(kStaticT));
    }

}

static void eval_filters_for_plane(const Chart& chart, int64_t t_ns, uint8_t target_plane, VfxState& out) {
    eval_filters_from_list(chart.filter_events, t_ns, static_cast<int>(target_plane), out);
}

void eval_bg_filters(const Chart& chart, int64_t t_ns, VfxState& out) {
    out = VfxState{};
    eval_filters_for_plane(chart, t_ns, 0, out);
}

static bool deco_tag_matches(std::string_view deco_tags, std::string_view ev_tags) {
    if (deco_tags.empty() || ev_tags.empty()) return false;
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
    if (chart.deco_filter_events.empty()) return;
    bool any_due = false;
    for (const auto& dfe : chart.deco_filter_events) {
        if (dfe.ev.t_ns <= t_ns) { any_due = true; break; }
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
            int32_t res = -2;
            if (!matched.empty()) {
                VfxState st{};
                eval_filters_from_list(matched, t_ns, -1, st);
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
