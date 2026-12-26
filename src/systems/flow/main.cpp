// systems/flow/main.cpp — 进程入口：窗口过程 + 主循环 + 播放器外壳（6.660 起 `--play` 走 flow 状态机）
//   分工：判定的「是什么」在 flow/ 与 judge/，这里只负责把时间、按键、音频播停接进去；
//   `HYPERORBIT_PLAY=1` / `--play` 才启用玩法层，旁观路径（默认）不被 flow 影响。
//   窗口过程（WM_KEYDOWN/WM_KEYUP）暂时留在这里，拆去 systems/input 仍欠账（见 systems/README.md §三.6）。
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>

#include <chrono>
#include <algorithm>
#include <cstdarg>
#include <cstdlib>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

#include "systems/audio/audio.h"
#include "assets.h"
#include "config.h"
#include "systems/camera/camera.h"
#include "systems/flow/flow.h"
#include "systems/track/chart.h"
#include "systems/input/keyviewer.h"
#include "systems/render/renderer.h"
#include "sysmon.h"

namespace {

double boot_now_ms() {
    using clock = std::chrono::steady_clock;
    static const clock::time_point t0 = clock::now();
    return std::chrono::duration<double, std::milli>(clock::now() - t0).count();
}

// 启动阶段日志：前缀 "[Boot] "，走 stderr 保证实时可见
void boot_log(const char* fmt, ...) {
    std::fprintf(stderr, "[Boot %7.0f ms] ", boot_now_ms());
    va_list ap;
    va_start(ap, fmt);
    std::vfprintf(stderr, fmt, ap);
    va_end(ap);
    std::fputc('\n', stderr);
    std::fflush(stderr);
}

std::string wide_to_utf8(const wchar_t* w) {
    if (!w || !*w) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
    std::string s(len > 0 ? len - 1 : 0, '\0');
    if (len > 1) WideCharToMultiByte(CP_UTF8, 0, w, -1, s.data(), len, nullptr, nullptr);
    return s;
}

std::string pick_adofai_dialog() {
    wchar_t buf[MAX_PATH * 2]{};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.lpstrFilter = L"ADOFAI Charts (*.adofai)\0*.adofai\0All Files (*.*)\0*.*\0";
    ofn.lpstrFile = buf;
    ofn.nMaxFile = sizeof(buf) / sizeof(wchar_t);
    ofn.lpstrTitle = L"HyperOrbit - Select .adofai Chart";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&ofn)) {
        return wide_to_utf8(buf);
    }
    return {};
}

struct AppState {
    D3D12Renderer* renderer = nullptr;
    AudioEngine* audio = nullptr;
    CameraController* cam = nullptr;
    AutoPlayKeyViewer* kv = nullptr;
    const Chart* chart = nullptr;
    bool vsync = false;
    // F4 循环的帧率上限（0 = 不限）。谱面 SetFrameRate 事件和 HYPERORBIT_MAXFPS 与它取最严的那个。
    double fps_cap_user = 0.0;
    bool show_hud = true;
    bool quit = false;
    bool reset_fps_stats = false;
    // 自由视角拖拽：左键按住后按鼠标位移平移，位移先攒在像素里，主循环按当前 ppu 换算成世界单位
    bool lmb_down = false;
    int last_mx = 0;
    int last_my = 0;
    double drag_dx = 0.0;
    double drag_dy = 0.0;
    // ---- 6.660 流程系统（--play）----
    ho::flow::Flow* flow = nullptr;   // 只在 --play 时非空
    bool play = false;                // true = 玩家模式（空格击打、倒计时自动起播、Fail/Won 页）
    std::vector<int> pending_keys;    // 待消费的按键虚拟码（顺序 = 按下顺序；同帧多键 ⇒ multipress）
    std::vector<int> pending_release_keys;   // 待消费的抬键（顺序 = 抬起顺序）
    bool pending_any_key = false;     // Fail2/Won 页的"任意键重开"
    bool want_restart = false;        // R 键
};

LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* app = reinterpret_cast<AppState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
    case WM_SIZE:
        if (app && app->renderer && wp != SIZE_MINIMIZED) {
            app->renderer->resize(LOWORD(lp), HIWORD(lp));
        }
        return 0;
    case WM_EXITSIZEMOVE:
        if (app) app->reset_fps_stats = true;
        return 0;
    case WM_KEYDOWN:
        if (app) {
            // 原版键盘输入走 Input.GetKeyDown，只在按下的那一帧为真 ⇒ 键盘自动重复一律滤掉
            // （lParam bit30 = 之前已按下），否则任何主键按住都会连击。
            if (lp & 0x40000000) return 0;
            // 6.660：玩家模式下任何键都算「任意有效输入」（scrController.cs:743-760 Fail2_Update /
            // :555-570 Won_Update），主循环据此重开；Esc 退出优先。
            if (app->play) {
                app->pending_any_key = true;
                // 6.662：任意键都是主键（RDInputType_Keyboard.cs:151-158 KeyboardFull 的
                // mainKeys = KeyCode 0..320，排除表见 systems/input/keymap.cpp）。这里是
                // Input.GetKeyDown 的等价物：只在按下那一帧入队，顺序即按键顺序。
                // P / R / Esc 是本播放器自留的开发键，不参与判定；暂停时一律不入队
                // （scrPlayer.cs:807-816 ValidInputWasTriggered 在 paused 时为 false）。
                const bool paused = app->audio && app->audio->is_paused();
                if (!paused && wp != VK_ESCAPE && wp != 'P' && wp != 'R' &&
                    ho::input::is_main_key(wp, false)) {
                    app->pending_keys.push_back(static_cast<int>(wp));
                    return 0;
                }
            }
            switch (wp) {
            case VK_ESCAPE: app->quit = true; PostQuitMessage(0); break;
            case VK_SPACE:
                            // 非玩家模式：空格起停播放（玩家模式下空格在上一段已按 Confirm 入队）
                            if (!app->play && app->audio) {
                                app->audio->toggle_pause();
                                if (app->renderer) {
                                    app->renderer->input_event(0, ho::input::bit(ho::input::kAny) |
                                                                   ho::input::bit(ho::input::kConfirm));
                                }
                            }
                            break;
            case 'P':       // 6.660：暂停菜单不在本轮范围，只留"冻结"（原版 PauseMenu 的 Resume 语义）
                            if (app->play && app->audio) {
                                app->audio->toggle_pause();
                                if (app->flow) app->flow->set_paused(app->audio->is_paused());
                            }
                            break;
            case 'R':       if (app->play) {
                                app->want_restart = true;
                            } else if (app->audio && app->cam && app->chart) {
                                app->audio->restart(); app->cam->reset(*app->chart); if (app->kv) app->kv->reset(); app->reset_fps_stats = true;
                            }
                            break;
            case VK_LEFT:   if (app->audio && !app->play) app->audio->seek_delta_sec(-5.0); break;
            case VK_RIGHT:  if (app->audio && !app->play) app->audio->seek_delta_sec(5.0); break;
            case VK_UP:     if (app->cam && !app->play) app->cam->adjust_user_zoom(1.15); break;
            case VK_DOWN:   if (app->cam && !app->play) app->cam->adjust_user_zoom(1.0 / 1.15); break;
            case 'V':       app->vsync = !app->vsync; break;
            case 'H':       if (app->audio) app->audio->toggle_hitsound(); break;
            case 'C':       if (app->cam) app->cam->toggle_locked_follow(); break;
            case 'Z':       // 整谱俯视：一键缩到全谱（再按回 1.0 并恢复跟随）
                            if (app->cam) {
                                app->cam->toggle_fit_all();
                                std::fprintf(stderr, "[Fit] %s\n", app->cam->fit_all() ? "ON" : "OFF");
                            }
                            break;
            case 'F':       if (app->cam) app->cam->toggle_free_cam(); break;
            case VK_F3:     app->show_hud = !app->show_hud; break;
            case VK_F7: {
                // 轨道动画（trackAnimation / trackDisappearAnimation：Fade / Grow / Assemble /
                // Drop / Extend…）的实时开关。关掉后砖块直接以"动画跑完的终态"出现，
                // 方便看清谱面结构、也方便对照"动画这段到底占多少帧时间"。
                // 状态只在 HUD 里显示（Anim | ON/OFF），不动窗口标题。
                const bool on = app->renderer ? app->renderer->toggle_track_anim() : true;
                std::fprintf(stderr, "[Anim] track animation -> %s\n", on ? "ON" : "OFF");
                break;
            }
            case VK_F4: {
                // 帧率上限循环：无上限 → 30 → 48 → 60 → 90 → 120 → 144 → 无上限
                static const double kCycle[] = {0.0, 30.0, 48.0, 60.0, 90.0, 120.0, 144.0};
                constexpr int kN = static_cast<int>(sizeof(kCycle) / sizeof(kCycle[0]));
                int idx = 0;
                for (int i = 0; i < kN; ++i) if (std::abs(kCycle[i] - app->fps_cap_user) < 0.001) { idx = i; break; }
                app->fps_cap_user = kCycle[(idx + 1) % kN];
                std::fprintf(stderr, "[FPS] user cap -> %s\n",
                             app->fps_cap_user > 0.0 ? std::to_string(static_cast<int>(app->fps_cap_user)).c_str() : "off");
                break;
            }
            }
        }
        return 0;
    case WM_KEYUP:
        // 6.661：play 模式下抬键要结 Hold / 派发 Up 输入事件，都按帧时钟在主线里走
        // 6.662：任意主键的抬起都派发 Up（scrPlayer.cs:435-438），顺序同样按抬起顺序
        if (app) {
            if (app->play) {
                if (wp != VK_ESCAPE && ho::input::is_main_key(wp, false)) {
                    app->pending_release_keys.push_back(static_cast<int>(wp));
                }
            } else if (wp == VK_SPACE && app->renderer) {
                app->renderer->input_event(1, ho::input::bit(ho::input::kAny) |
                                               ho::input::bit(ho::input::kConfirm));
            }
        }
        return 0;
    case WM_LBUTTONDOWN:
        if (app && app->cam && app->cam->free_cam()) {
            app->lmb_down = true;
            app->last_mx = static_cast<int>(static_cast<short>(LOWORD(lp)));
            app->last_my = static_cast<int>(static_cast<short>(HIWORD(lp)));
            SetCapture(hwnd);
        }
        return 0;
    case WM_LBUTTONUP:
        if (app && app->lmb_down) {
            app->lmb_down = false;
            if (GetCapture() == hwnd) ReleaseCapture();
        }
        return 0;
    case WM_MOUSEMOVE:
        if (app && app->lmb_down && app->cam && app->cam->free_cam()) {
            const int mx = static_cast<int>(static_cast<short>(LOWORD(lp)));
            const int my = static_cast<int>(static_cast<short>(HIWORD(lp)));
            app->drag_dx += static_cast<double>(mx - app->last_mx);
            app->drag_dy += static_cast<double>(my - app->last_my);
            app->last_mx = mx;
            app->last_my = my;
        }
        return 0;
    case WM_CAPTURECHANGED:
        if (app) app->lmb_down = false;   // 被别的窗口抢走焦点时别再拖着走
        return 0;
    case WM_MOUSEWHEEL:
        if (app && app->cam) {
            int delta = GET_WHEEL_DELTA_WPARAM(wp);
            double steps = static_cast<double>(delta) / static_cast<double>(WHEEL_DELTA);
            app->cam->adjust_user_zoom(std::pow(1.15, steps));
        }
        return 0;
    case WM_MBUTTONDOWN:
        if (app && app->cam) app->cam->reset_user_zoom();
        return 0;
    case WM_CLOSE:
    case WM_DESTROY:
        if (app) app->quit = true;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int run_bench(const std::string& path) {
    Chart chart;
    std::printf("[Bench] Parsing .adofai: %s\n", path.c_str());
    if (!load_or_build_chart(path, chart)) {
        std::fprintf(stderr, "Failed to parse chart: %s\n", path.c_str());
        return 1;
    }
    double parse_ms = chart.parse_ms;
    std::printf("  Parse: %.2f ms (%.3f s)\n", parse_ms, parse_ms / 1000.0);
    std::printf("  Tiles: %zu (%.2f MB), CameraEvents: %zu, Duration: %.2fs\n",
                chart.tiles.size(), (chart.tiles.size() * sizeof(Tile)) / (1024.0 * 1024.0),
                chart.camera_events.size(),
                chart.tiles.empty() ? 0.0 : chart.tiles.back().t_ns / 1e9);

    CameraController cam;
    cam.init(chart);
    constexpr int ITERS = 10000;
    auto t0 = std::chrono::high_resolution_clock::now();
    volatile double sink = 0.0;
    for (int i = 0; i < ITERS; ++i) {
        int64_t t_ns = (chart.total_duration_ns * i) / ITERS;
        AutoPlayState ap = eval_autoplay(chart, t_ns);
        cam.set_hold_offset(ap.hold_off_x, ap.hold_off_y);
        cam.update(chart, t_ns, 0.001, ap.pivot_x, ap.pivot_y, ap.bpm, static_cast<int>(ap.cur_tile));
        sink += ap.orbit_deg + cam.state().world_x;
    }
    auto t1 = std::chrono::high_resolution_clock::now();
    double sim_us = std::chrono::duration<double, std::micro>(t1 - t0).count() / ITERS;
    std::printf("  Avg AutoPlay + Camera frame eval: %.3f us/frame (%.0f kHz)\n",
                sim_us, 1000.0 / std::max(0.001, sim_us));
    return 0;
}

HWND create_offscreen_wnd(int w, int h) {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.lpszClassName = L"HyperOrbitHeadless";
    RegisterClassExW(&wc);
    return CreateWindowExW(0, L"HyperOrbitHeadless", L"HyperOrbit", WS_OVERLAPPEDWINDOW,
                           0, 0, w, h, nullptr, nullptr, wc.hInstance, nullptr);
}

int run_snap(const std::string& chart_path, const std::string& times_csv, const std::string& out_dir) {
    Chart chart;
    if (!load_or_build_chart(chart_path, chart)) {
        std::fprintf(stderr, "Failed to load chart: %s\n", chart_path.c_str());
        return 1;
    }
    CreateDirectoryA(out_dir.c_str(), nullptr);

    // 6.304：音频调度表自检（不碰声卡）：倒计时/hi-hat/每一下击打音/音乐起点都按引擎同一口径算。
    if (EngineConfig::get().raw("HYPERORBIT_SCHEDDBG")) {
        const double cd = chart.countdown_ns / 1e9;
        const double off = chart.settings.offset_ms / 1000.0;
        std::fprintf(stderr, "[Sched] tiles=%zu playable=%zu countdown=%.3f offset=%.3f music0_wall=%.3f\n",
                     chart.tiles.size(), chart.playable(), cd, off, cd - off);
        const int ticks = std::max(1, chart.settings.countdown_ticks);
        for (int k = 0; k < ticks; ++k) {
            std::fprintf(stderr, "[Sched] hat  %2d  wall=%.3f  song=%.3f\n", k,
                         cd * k / ticks, cd * k / ticks - (cd - off));
        }
        for (size_t i = 0; i < chart.tiles.size() && i < 400; ++i) {
            if (chart.tiles[i].is_midspin) continue;
            const double tw = chart.tiles[i].t_ns / 1e9;
            std::fprintf(stderr, "[Sched] hit  %2zu  wall=%.3f  song=%.3f\n", i, tw, tw - (cd - off));
        }
        std::fprintf(stderr, "[Sched] first wall=%.3f / last(press) wall=%.3f\n",
                     chart.tiles.empty() ? 0.0 : chart.tiles.front().t_ns / 1e9,
                     chart.tiles.empty() ? 0.0 : chart.tiles.back().t_ns / 1e9);
    }

    // 原版录屏是 1920x1080；逐像素对比必须同分辨率，否则砖块尺寸/亮度全被缩放污染
    int W = 1280, H = 720;
    if (const char* ws = EngineConfig::get().raw("HYPERORBIT_W")) W = std::max(64, std::atoi(ws));
    if (const char* hs = EngineConfig::get().raw("HYPERORBIT_H")) H = std::max(64, std::atoi(hs));
    HWND hwnd = create_offscreen_wnd(W, H);
    D3D12Renderer renderer;
    if (!renderer.init(hwnd, W, H)) {
        std::fprintf(stderr, "D3D12 init failed\n");
        return 1;
    }
    renderer.set_sync_tex(true);

    CameraController cam;
    cam.init(chart);
    if (EngineConfig::get().raw("HYPERORBIT_CAMDBG")) {
        std::fprintf(stderr, "[CamEv] n=%zu\n", chart.camera_events.size());
        for (size_t i = 0; i < chart.camera_events.size(); ++i) {
            const CameraEvent& e = chart.camera_events[i];
            const double et = e.t_ns / 1e9;
            // 6.208：时间窗改成可配（HYPERORBIT_CAMEV_LO/HI），默认仍是 84 段
            static const double kLo = [] { const char* s = EngineConfig::get().raw("HYPERORBIT_CAMEV_LO"); return s ? std::atof(s) : 80.0; }();
            static const double kHi = [] { const char* s = EngineConfig::get().raw("HYPERORBIT_CAMEV_HI"); return s ? std::atof(s) : 87.0; }();
            if (et < kLo || et > kHi) continue;
            std::fprintf(stderr, "  #%zu floor=%d t=%.3f dur=%.3f rel=%d haspos=%u pos=(%.2f,%.2f) rot=%.1f zoom=%.1f\n",
                         i, e.floor, e.t_ns / 1e9, e.duration_ns / 1e9, static_cast<int>(e.relative_to),
                         e.has_pos, e.pos_x, e.pos_y, e.rot, e.zoom);
        }
    }
    if (const char* z = EngineConfig::get().raw("HYPERORBIT_ZOOM")) {
        const double zf = std::atof(z);
        if (zf > 0.0) cam.adjust_user_zoom(zf);
        std::fprintf(stderr, "[Snap] user_zoom -> %.6g\n", cam.user_zoom());
    }
    cam.set_aspect(static_cast<double>(W) / static_cast<double>(std::max(1, H)));
    if (EngineConfig::get().raw("HYPERORBIT_FIT")) {
        cam.toggle_fit_all();
        std::fprintf(stderr, "[Snap] fit_all -> %d\n", cam.fit_all() ? 1 : 0);
    }
    AutoPlayKeyViewer kv;
    kv.init(chart);

    std::vector<double> times;
    std::stringstream ss(times_csv);
    std::string tok;
    while (std::getline(ss, tok, ',')) {
        if (!tok.empty()) times.push_back(std::atof(tok.c_str()));
    }

    int64_t cur_ns = 0;
    const int64_t step_ns = 16666667LL; // 60 Hz
    std::vector<uint8_t> rgba;

    for (size_t si = 0; si < times.size(); ++si) {
        int64_t target_ns = static_cast<int64_t>(times[si] * 1e9);
        // 6.179：HallOfMirrors = 背景相机不擦色 ⇒ 累积画面必须从 HOM 开启时刻一直渲染下来，
        //   否则跟原版不是同一个状态（原版 86.5 的亮场是 85.97 开启后累积 0.5 s 的结果）。
        int lead_frames = 15;
        {
            int64_t hom_on_ns = -1;
            for (const auto& he : chart.hall_of_mirrors_events) {
                if (he.t_ns > target_ns) break;
                hom_on_ns = he.enabled ? he.t_ns : -1;
            }
            if (hom_on_ns >= 0 && hom_on_ns < target_ns) {
                const int64_t n = (target_ns - hom_on_ns) / step_ns + 1;
                lead_frames = static_cast<int>(std::min<int64_t>(400, std::max<int64_t>(15, n)));
            }
        }
        int64_t lead_start_ns = std::max<int64_t>(0, target_ns - static_cast<int64_t>(lead_frames) * step_ns);
        while (cur_ns < lead_start_ns) {
            cur_ns = std::min(lead_start_ns, cur_ns + step_ns);
            AutoPlayState ap = eval_autoplay(chart, cur_ns);
            cam.set_hold_offset(ap.hold_off_x, ap.hold_off_y);
            cam.update(chart, cur_ns, step_ns / 1e9, ap.pivot_x, ap.pivot_y, ap.bpm, static_cast<int>(ap.cur_tile));
            if (EngineConfig::get().raw("HYPERORBIT_ROTTRACE")) {
                const double rt = cur_ns / 1e9;
                if (rt >= 78.0 && rt <= 88.0)
                    std::fprintf(stderr, "[RT] t=%.3f rot=%.2f zoom=%.1f\n", rt,
                                 cam.state().rot_deg, 500.0 * cam.state().zoom);
            }
        }
        // Step sequential frames up to target_ns so HallOfMirrors & lazy textures build naturally
        for (int f = 0; f < lead_frames && cur_ns < target_ns; ++f) {
            cur_ns = std::min(target_ns, cur_ns + step_ns);
            AutoPlayState ap = eval_autoplay(chart, cur_ns);
            cam.set_hold_offset(ap.hold_off_x, ap.hold_off_y);
            cam.update(chart, cur_ns, step_ns / 1e9, ap.pivot_x, ap.pivot_y, ap.bpm, static_cast<int>(ap.cur_tile));
            // 调试钩子：逐帧导出相机旋转/缩放，用于和原版 rottrace.csv 对曲线
            if (EngineConfig::get().raw("HYPERORBIT_ROTTRACE")) {
                const double rt = cur_ns / 1e9;
                if (rt >= 78.0 && rt <= 88.0)
                    std::fprintf(stderr, "[RT] t=%.3f rot=%.2f zoom=%.1f\n", rt,
                                 cam.state().rot_deg, 500.0 * cam.state().zoom);
            }
            HudStats hud{};
            hud.time_sec = cur_ns / 1e9;
            hud.total_sec = chart.total_duration_ns / 1e9;
            hud.cur_tile = ap.cur_tile;
            hud.total_tiles = chart.playable();
            hud.show_hud = false;
            renderer.render(chart, cam.state(), cam.user_zoom(), ap, false, hud, &cam.prev_state());
        }
        AutoPlayState ap = eval_autoplay(chart, target_ns);
        // HORB0077 调试钩子：出图时刻的行星角（SetPlanetRotation 的缓动就要在这里体现，
        //   HYPERORBIT_PDBG=1 打开）。同谱有/无事件两份对比即可读出缓动位移量。
        if (EngineConfig::get().raw("HYPERORBIT_PDBG")) {
            std::fprintf(stderr, "[Pdbg] t=%.3f tile=%llu orbit_deg=%.4f pivot=(%.4f,%.4f)\n",
                         target_ns / 1e9, static_cast<unsigned long long>(ap.cur_tile), ap.orbit_deg, ap.pivot_x, ap.pivot_y);
        }
        // 调试钩子：出图时切到自由视角并施加平移/旋转，用于验证自由相机
        if (EngineConfig::get().raw("HYPERORBIT_FREECAM")) {
            cam.toggle_free_cam();
            if (const char* fp = EngineConfig::get().raw("HYPERORBIT_FREEPAN")) {
                double dx = 0.0, dy = 0.0;
                std::sscanf(fp, "%lf,%lf", &dx, &dy);
                cam.free_pan(dx, dy);
            }
            if (const char* fr = EngineConfig::get().raw("HYPERORBIT_FREEROT")) {
                cam.free_rotate(std::atof(fr));
            }
        }
        HudStats hud{};
        hud.time_sec = target_ns / 1e9;
        hud.total_sec = chart.total_duration_ns / 1e9;
        hud.cur_tile = ap.cur_tile;
        hud.total_tiles = chart.playable();
        hud.show_hud = EngineConfig::get().raw("HYPERORBIT_HUD") != nullptr;  // 调试：出图时强制显示 HUD
        hud.cam_fit = cam.fit_all();
        // 出图也反映 SetFrameRate 在这个时刻的生效值（只为 HUD 显示，不影响单帧渲染耗时）
        hud.fps_limit = chart.frame_rate_limit_ns(target_ns);
        if (hud.show_hud) {
            // 调试：出图也把 KeyViewer 挂上，用来复现 Total/KPS 数字的绘制问题
            kv.update(chart, ap.cur_tile, target_ns, 1.0 / 60.0, ap.bpm);
            hud.kv = &kv;
        }
        if (renderer.render_and_capture(chart, cam.state(), cam.user_zoom(), ap, hud, rgba, &cam.prev_state())) {
            std::printf("  snap %zu: t=%.2fs cam=(%.2f,%.2f,zoom=%.1f,rot=%.1f) tile=%zu decos=%zu mdecos=%zu imgs=%zu\n",
                        si, times[si], cam.state().world_x, cam.state().world_y, cam.state().zoom, cam.state().rot_deg, ap.cur_tile,
                        chart.decorations.size(), chart.move_deco_events.size(), chart.image_names.size());
            char out_path[512];
            std::snprintf(out_path, sizeof(out_path), "%s\\snap_%zu.ppm", out_dir.c_str(), si);
            FILE* f = std::fopen(out_path, "wb");
            if (f) {
                std::fprintf(f, "P6\n%d %d\n255\n", W, H);
                std::vector<uint8_t> rgb(static_cast<size_t>(W) * H * 3);
                for (size_t p = 0; p < static_cast<size_t>(W) * H; ++p) {
                    rgb[p * 3 + 0] = rgba[p * 4 + 0];
                    rgb[p * 3 + 1] = rgba[p * 4 + 1];
                    rgb[p * 3 + 2] = rgba[p * 4 + 2];
                }
                std::fwrite(rgb.data(), 1, rgb.size(), f);
                std::fclose(f);
                std::printf("Captured %s (t=%.2fs)\n", out_path, times[si]);
            }
        }
    }

    renderer.shutdown();
    DestroyWindow(hwnd);
    return 0;
}

// 询问 ffmpeg 是否带某个视频编码器（自带最小构建只有 mpeg4，本机 full_build 有 libx264）。
std::wstring utf8_to_wide(const std::string& s) {
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return std::wstring();
    std::wstring w(static_cast<size_t>(n), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), w.data(), n);
    return w;
}

bool ffmpeg_has_encoder(const std::wstring& exe, const char* enc) {
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE rd = nullptr, wr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 0)) return false;
    SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdOutput = wr;
    si.hStdError = wr;
    std::wstring cmd = L"\"" + exe + L"\" -hide_banner -encoders";
    std::vector<wchar_t> buf(cmd.begin(), cmd.end());
    buf.push_back(0);

    PROCESS_INFORMATION pi{};
    bool ok = CreateProcessW(nullptr, buf.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW,
                             nullptr, nullptr, &si, &pi) != 0;
    CloseHandle(wr);
    std::string out;
    if (ok) {
        char tmp[4096];
        DWORD got = 0;
        while (ReadFile(rd, tmp, sizeof(tmp), &got, nullptr) && got > 0) out.append(tmp, got);
        WaitForSingleObject(pi.hProcess, 5000);
        CloseHandle(pi.hThread);
        CloseHandle(pi.hProcess);
    }
    CloseHandle(rd);
    return out.find(std::string(" ") + enc + " ") != std::string::npos ||
           out.find(enc) != std::string::npos;
}

int run_render(const std::string& chart_path, const std::string& out_mp4, double max_sec) {
    Chart chart;
    if (!load_or_build_chart(chart_path, chart)) {
        std::fprintf(stderr, "Failed to load chart: %s\n", chart_path.c_str());
        return 1;
    }

    // 出片分辨率可调：原版录屏是 1080p，逐像素对比必须同尺寸，否则我们这边等于先被压到 720p 再放大
    int W = 1280, H = 720;
    constexpr int FPS = 60;
    if (const char* ws = EngineConfig::get().raw("HYPERORBIT_W")) W = std::max(64, std::atoi(ws));
    if (const char* hs = EngineConfig::get().raw("HYPERORBIT_H")) H = std::max(64, std::atoi(hs));
    HWND hwnd = create_offscreen_wnd(W, H);
    D3D12Renderer renderer;
    if (!renderer.init(hwnd, W, H)) return 1;
    renderer.set_sync_tex(true);

    CameraController cam;
    cam.init(chart);
    cam.set_aspect(static_cast<double>(W) / static_cast<double>(std::max(1, H)));
    if (const char* z = EngineConfig::get().raw("HYPERORBIT_ZOOM")) {
        const double zf = std::atof(z);
        if (zf > 0.0) cam.adjust_user_zoom(zf);
        std::fprintf(stderr, "[Render] user_zoom -> %.6g\n", cam.user_zoom());
    }
    if (EngineConfig::get().raw("HYPERORBIT_FIT")) cam.toggle_fit_all();
    AutoPlayKeyViewer kv;
    kv.init(chart);

    const double full = chart.total_duration_ns / 1e9;
    double start_sec = 0.0;
    if (const char* rs = EngineConfig::get().raw("HYPERORBIT_RSTART")) start_sec = std::atof(rs);
    // fastTakeoff（自动播放，= 原版 `RDC.auto && seqID == 0`）：原版把 dspTimeSong 往回挪一个倒计时
    //   （scrConductor.cs:700-703）⇒ 整段从砖 0 起，片子不录倒计时那几拍。
    const bool auto_shift = EngineConfig::get().auto_play &&
                            EngineConfig::get().raw("HYPERORBIT_RSTART") == nullptr &&
                            chart.countdown_ns > 0;
    if (auto_shift) start_sec = static_cast<double>(chart.countdown_ns) / 1e9;
    if (start_sec < 0.0) start_sec = 0.0;
    // 第三参数是"截止秒"；快起飞把起点整体后移了，同样的截止秒会砍短一半片子，故同步后移
    double end_sec = (max_sec > 0.0) ? std::min(max_sec + (auto_shift ? start_sec : 0.0), full) : full;
    if (end_sec <= start_sec) end_sec = full;
    double warm_sec = 1.0;
    if (const char* rw = EngineConfig::get().raw("HYPERORBIT_RWARM")) warm_sec = std::atof(rw);
    const bool render_hud = EngineConfig::get().raw("HYPERORBIT_RNOHUD") == nullptr;

    const std::string tmp_wav = out_mp4 + ".tmp_mix.wav";
    const std::wstring tmp_wav_w = utf8_to_wide(tmp_wav);
    const std::wstring out_mp4_w = utf8_to_wide(out_mp4);
    AudioEngine offline_audio;
    const bool has_audio = offline_audio.render_mix_wav(chart, tmp_wav, start_sec, end_sec);

    const std::wstring ffmpeg_exe = assets::find_tool(L"ffmpeg.exe");
    const wchar_t* venc = ffmpeg_has_encoder(ffmpeg_exe, "libx264")
                              ? L"-c:v libx264 -preset fast -crf 20 -pix_fmt yuv420p"
                              : L"-c:v mpeg4 -q:v 2 -pix_fmt yuv420p";

    wchar_t cmd_buf[4096];
    if (has_audio) {
        std::swprintf(cmd_buf, std::size(cmd_buf),
            L"\"%ls\" -y -f rawvideo -pix_fmt rgba -s %dx%d -r %d -i pipe:0 -i \"%ls\" "
            L"%ls -c:a aac -b:a 192k -shortest \"%ls\"",
            ffmpeg_exe.c_str(), W, H, FPS, tmp_wav_w.c_str(), venc, out_mp4_w.c_str());
    } else {
        std::swprintf(cmd_buf, std::size(cmd_buf),
            L"\"%ls\" -y -f rawvideo -pix_fmt rgba -s %dx%d -r %d -i pipe:0 %ls \"%ls\"",
            ffmpeg_exe.c_str(), W, H, FPS, venc, out_mp4_w.c_str());
    }

    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    HANDLE pipe_r = nullptr, pipe_w = nullptr;
    CreatePipe(&pipe_r, &pipe_w, &sa, 4 * 1024 * 1024);
    SetHandleInformation(pipe_w, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = pipe_r;
    si.hStdOutput = GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = GetStdHandle(STD_ERROR_HANDLE);

    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, cmd_buf, nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
        CloseHandle(pipe_r); CloseHandle(pipe_w);
        if (has_audio) DeleteFileW(tmp_wav_w.c_str());
        renderer.shutdown();
        DestroyWindow(hwnd);
        return 1;
    }
    CloseHandle(pipe_r);

    const int warm_frames = static_cast<int>(warm_sec * FPS);
    const int64_t start_ns = static_cast<int64_t>(start_sec * 1e9);
    int total_frames = static_cast<int>((end_sec - start_sec) * FPS);
    std::fprintf(stderr, "[Render] %.2fs..%.2fs warm=%.1fs hud=%d frames=%d\n", start_sec, end_sec, warm_sec, render_hud ? 1 : 0, total_frames);
    std::vector<uint8_t> rgba;
    for (int w = 0; w < warm_frames; ++w) {
        int64_t tw = start_ns - static_cast<int64_t>((warm_frames - w) * 1000000000LL) / FPS;
        if (tw < 0) continue;
        AutoPlayState apw = eval_autoplay(chart, tw);
        cam.set_hold_offset(apw.hold_off_x, apw.hold_off_y);
        cam.update(chart, tw, 1.0 / FPS, apw.pivot_x, apw.pivot_y, apw.bpm, static_cast<int>(apw.cur_tile));
        HudStats hudw{};
        hudw.time_sec = tw / 1e9;
        hudw.total_sec = full;
        hudw.cur_tile = apw.cur_tile;
        hudw.total_tiles = chart.playable();
        hudw.show_hud = false;
        hudw.volume_tracker = offline_audio.sample_volume_tracker(hudw.time_sec);
        renderer.render(chart, cam.state(), cam.user_zoom(), apw, false, hudw, &cam.prev_state());
    }
    for (int f = 0; f < total_frames; ++f) {
        int64_t t_ns = start_ns + (static_cast<int64_t>(f) * 1000000000LL) / FPS;
        AutoPlayState ap = eval_autoplay(chart, t_ns);
        cam.set_hold_offset(ap.hold_off_x, ap.hold_off_y);
        cam.update(chart, t_ns, 1.0 / FPS, ap.pivot_x, ap.pivot_y, ap.bpm, static_cast<int>(ap.cur_tile));
        kv.update(chart, ap.cur_tile, t_ns, 1.0 / FPS, ap.bpm);
        HudStats hud{};
        hud.fps = FPS;
        hud.frame_ms = 1000.0 / FPS;
        hud.time_sec = t_ns / 1e9;
        hud.total_sec = chart.total_duration_ns / 1e9;
        hud.cur_tile = ap.cur_tile;
        hud.total_tiles = chart.playable();
        hud.show_hud = render_hud;
        hud.kv = &kv;
        hud.volume_tracker = offline_audio.sample_volume_tracker(hud.time_sec);
        if (renderer.render_and_capture(chart, cam.state(), cam.user_zoom(), ap, hud, rgba, &cam.prev_state())) {
            DWORD written = 0;
            WriteFile(pipe_w, rgba.data(), static_cast<DWORD>(rgba.size()), &written, nullptr);
        }
    }

    CloseHandle(pipe_w);
    WaitForSingleObject(pi.hProcess, INFINITE);
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    if (has_audio) DeleteFileW(tmp_wav_w.c_str());
    renderer.shutdown();
    DestroyWindow(hwnd);
    std::printf("Rendered %d frames to %s\n", total_frames, out_mp4.c_str());
    return 0;
}

} // namespace

// 找到“播放到第 target 块砖”对应的 chart 时间（纳秒）。用于从中段起测。
static int64_t find_time_for_tile(const Chart& chart, size_t target) {
    if (chart.tiles.empty()) return 0;
    const size_t LAST = chart.tiles.size() - 1;   // 6.305：可玩砖 1..LAST
    if (target > LAST) target = LAST;
    double lo = 0.0, hi = 1.0;
    for (int guard = 0; guard < 80; ++guard) {
        AutoPlayState a = eval_autoplay(chart, static_cast<int64_t>(hi));
        if (static_cast<size_t>(a.cur_tile) >= target) break;
        hi *= 2.0;
        if (hi > 4e18) break;
    }
    for (int it = 0; it < 64; ++it) {
        const double mid = (lo + hi) * 0.5;
        AutoPlayState a = eval_autoplay(chart, static_cast<int64_t>(mid));
        if (static_cast<size_t>(a.cur_tile) < target) lo = mid; else hi = mid;
    }
    return static_cast<int64_t>(hi);
}

// 限帧用的计时精度：Windows 默认定时器分辨率 15.6ms，sleep_for 会整段过量睡眠
// （48fps 的目标 20.8ms 会睡成 ~22ms → 实测只有 45fps）。调到 1ms。
extern "C" __declspec(dllimport) unsigned int __stdcall timeBeginPeriod(unsigned int);
extern "C" __declspec(dllimport) unsigned int __stdcall timeEndPeriod(unsigned int);

int main() {
    SetProcessDPIAware();
    timeBeginPeriod(1);
    assets::init();   // 释放嵌入的 assets.pak（没有嵌入包时是空操作）
    // 源码里的日志是 UTF-8：把控制台代码页切到 UTF-8，否则中文在 GBK 控制台里就是乱码。
    // 退出时还原，免得把用户自己的 cmd 会话留在 65001 上。
    struct ConsoleCpGuard {
        UINT out_cp = GetConsoleOutputCP();
        UINT in_cp = GetConsoleCP();
        ConsoleCpGuard() {
            SetConsoleOutputCP(CP_UTF8);
            SetConsoleCP(CP_UTF8);
        }
        ~ConsoleCpGuard() {
            if (out_cp) SetConsoleOutputCP(out_cp);
            if (in_cp) SetConsoleCP(in_cp);
        }
    } cp_guard;
    (void)cp_guard;
    if (EngineConfig::get().raw("HYPERORBIT_DBG")) std::fprintf(stderr, "[Dbg] console cp out=%u in=%u\n", GetConsoleOutputCP(), GetConsoleCP());
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    bool bench_mode = false;
    bool smoke_mode = false;
    bool snap_mode = false;
    bool render_mode = false;
    bool play_mode = false;    // 6.660：玩家模式（流程系统八态 + 判定接线）
    double start_sec = -1.0;   // smoke 起始时间（秒），-1 表示自动（中段）
    bool want_start = false;
    std::string chart_path, arg2, arg3;

    for (int i = 1; i < argc; ++i) {
        std::string a = wide_to_utf8(argv[i]);
        if (a == "--bench") bench_mode = true;
        else if (a == "--smoke") smoke_mode = true;
        else if (a == "--snap") snap_mode = true;
        else if (a == "--render") render_mode = true;
        else if (a == "--play") play_mode = true;
        else if (a == "--start") want_start = true;
        else if (want_start) { start_sec = std::atof(a.c_str()); want_start = false; }
        else if (chart_path.empty()) chart_path = a;
        else if (arg2.empty()) arg2 = a;
        else if (arg3.empty()) arg3 = a;
    }
    if (const char* es = EngineConfig::get().raw("HYPERORBIT_START_SEC")) start_sec = std::atof(es);
    if (EngineConfig::get().raw("HYPERORBIT_PLAY")) play_mode = true;
    LocalFree(argv);

    if (chart_path.empty() && !bench_mode && !smoke_mode && !snap_mode && !render_mode) {
        chart_path = pick_adofai_dialog();
    }
    if (chart_path.empty()) {
        std::printf("Usage: HyperOrbit.exe [--bench|--smoke|--snap <times> <dir>|--render <out.mp4> [sec]] <chart.adofai>\n");
        return 0;
    }

    if (bench_mode) {
        return run_bench(chart_path);
    }
    if (snap_mode) {
        return run_snap(chart_path, arg2.empty() ? "15,38,65,105,140,185" : arg2, arg3.empty() ? "." : arg3);
    }
    if (render_mode) {
        return run_render(chart_path, arg2.empty() ? "out.mp4" : arg2, arg3.empty() ? 0.0 : std::atof(arg3.c_str()));
    }

    boot_log("开始加载谱面…");
    Chart chart;
    if (!load_or_build_chart(chart_path, chart)) {
        MessageBoxA(nullptr, ("Failed to load chart:\n" + chart_path).c_str(), "HyperOrbit Error", MB_ICONERROR);
        return 1;
    }
    boot_log("谱面就绪: %zu 砖（可玩 %zu）, 时长 %.2f s, 相机事件 %zu, 装饰 %zu",
             chart.tiles.size(), chart.playable(),
             static_cast<double>(chart.total_duration_ns) / 1e9,
             chart.camera_events.size(), chart.decorations.size());

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hIcon = LoadIconW(wc.hInstance, MAKEINTRESOURCEW(101));
    wc.hIconSm = wc.hIcon;
    wc.hCursor = LoadCursorA(nullptr, IDC_ARROW);
    wc.lpszClassName = L"HyperOrbitWnd";
    RegisterClassExW(&wc);

    int win_w = 1600, win_h = 900;
    if (const char* ws = EngineConfig::get().raw("HYPERORBIT_W")) win_w = std::max(64, std::atoi(ws));
    if (const char* hs = EngineConfig::get().raw("HYPERORBIT_H")) win_h = std::max(64, std::atoi(hs));
    RECT rc{0, 0, win_w, win_h};
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW, FALSE);
    HWND hwnd = CreateWindowExW(
        0, L"HyperOrbitWnd", L"HyperOrbit [D3D12]",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        nullptr, nullptr, wc.hInstance, nullptr);

    D3D12Renderer renderer;
    if (!renderer.init(hwnd, win_w, win_h)) {
        MessageBoxA(hwnd, "Direct3D 12 initialization failed.", "HyperOrbit Error", MB_ICONERROR);
        return 1;
    }
    boot_log("D3D12 就绪: %s, %dx%d", renderer.adapter_name(), renderer.width(), renderer.height());

    CameraController cam;
    cam.init(chart);

    if (const char* z = EngineConfig::get().raw("HYPERORBIT_ZOOM")) {
        const double zf = std::atof(z);
        if (zf > 0.0) cam.adjust_user_zoom(zf);
        std::fprintf(stderr, "[Smoke] user_zoom -> %.6g\n", cam.user_zoom());
    }
    if (EngineConfig::get().raw("HYPERORBIT_FIT")) {
        cam.toggle_fit_all();
        std::fprintf(stderr, "[Smoke] fit_all -> %d\n", cam.fit_all() ? 1 : 0);
    }

    boot_log("初始化音频（解码音轨 / 生成击打音）…");
    AudioEngine audio;
    audio.init(chart);
    boot_log("音频就绪");
    AutoPlayKeyViewer kv;
    kv.init(chart);
    boot_log("按键显示就绪");

    // 6.660：流程系统（--play）。判定窗/失败条/结算全在 ho::flow，这里只把谱面与设置接进去。
    ho::flow::Flow flow;
    if (play_mode) {
        ho::flow::Settings fs;
        fs.pitch = static_cast<double>(chart.settings.song_pitch) > 0.0
                       ? static_cast<double>(chart.settings.song_pitch) : 1.0;
        fs.difficulty = ho::judge::difficulty_from_name(EngineConfig::get().raw("HYPERORBIT_DIFFICULTY"));
        if (const char* st = EngineConfig::get().raw("HYPERORBIT_SPEEDTRIAL")) {
            const double v = std::atof(st);
            if (v > 0.0) fs.speed_trial = v;
        }
        fs.no_fail = EngineConfig::get().raw("HYPERORBIT_NOFAIL") != nullptr;
        flow.attach(&chart);
        flow.set_settings(fs);
        flow.begin();
        boot_log("流程系统：八态 + 判定接线就绪（%zu 砖, 倒计时 %.2f s）",
                 chart.playable(), chart.countdown_ns / 1e9);
    }

    AppState app{&renderer, &audio, &cam, &kv, &chart, false, 0.0, true, false};   // 注意字段顺序：vsync, fps_cap_user, show_hud, quit
    app.flow = play_mode ? &flow : nullptr;
    app.play = play_mode;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&app));
    ShowWindow(hwnd, SW_SHOW);

    // 起播：玩家模式按原版自动开始（Countdown → PlayerControl，scrController.cs:472-477）；
    // 旁观模式仍停在 t=0 等空格。
    // 先把时钟归零再置暂停，保证画面正好停在起点（不是"加载完已经跑掉一截"）。
    if (!smoke_mode) {
        audio.restart();
        if (play_mode) {
            audio.play();
            boot_log("玩家模式（--play）：空格 击打 / P 暂停 / R 重开 / Esc 退出");
        } else {
            audio.pause();
            boot_log("就绪：按 空格 开始播放（再按暂停，R 重开，方向键 +/-5s）");
        }
    } else {
        boot_log("smoke 模式，用固定时间基准");
    }

    auto last_frame = std::chrono::high_resolution_clock::now();
    auto fps_timer = last_frame;
    int frames = 0;
    int total_smoke_frames = 0;
    double cur_fps = 0.0;
    double cur_ms = 0.0;
    double cur_fps_avg = 0.0;
    double cur_fps_1p_low = 0.0;
    constexpr size_t kFpsRingCap = 1024;
    double dt_ring[kFpsRingCap]{};
    double dt_scratch[kFpsRingCap]{};
    size_t dt_head = 0;
    size_t dt_count = 0;

    SysMonitor sysmon;
    sysmon.start();
    SysSnapshot cur_sys = sysmon.snapshot();

    // smoke 模式的起始时间：默认从谱面正中间那块砖开始
    int64_t smoke_start_ns = 0;
    if (smoke_mode) {
        if (start_sec >= 0.0) {
            smoke_start_ns = static_cast<int64_t>(start_sec * 1e9);
        } else if (!chart.tiles.empty()) {
            smoke_start_ns = find_time_for_tile(chart, chart.tiles.size() / 2);
        }
        std::fprintf(stderr, "[Smoke] start at tile %zu (t=%.3f s)\n",
                     chart.tiles.empty() ? 0 : chart.tiles.size() / 2, smoke_start_ns / 1e9);
    }
    std::vector<double> smoke_ms;
    std::vector<double> smoke_t_sec;
    // 帧数/预热帧：环境变量可调，默认沿用老的 120/10
    auto smoke_env_int = [](const char* key, int def) {
        const char* s = EngineConfig::get().raw(key);
        if (!s) return def;
        const int v = std::atoi(s);
        return v > 0 ? v : def;
    };
    const int smoke_frames = smoke_env_int("HYPERORBIT_SMOKE_FRAMES", 120);
    const int smoke_skip = smoke_env_int("HYPERORBIT_SMOKE_SKIP", 10);
    auto smoke_timer = last_frame;

    MSG msg{};
    while (!app.quit) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) app.quit = true;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (app.quit) break;

        // 6.640：帧 dt 统一走单调钟（与 time::now_ns() 同一个底层）；high_resolution_clock
        //   在 libstdc++ 下是 system_clock，会被校时拉动，libc++ 下才等于 steady_clock。
        auto now = std::chrono::steady_clock::now();
        double dt_sec = std::chrono::duration<double>(now - last_frame).count();
        last_frame = now;

        if (app.reset_fps_stats) {
            dt_head = 0;
            dt_count = 0;
            cur_fps_avg = 0.0;
            cur_fps_1p_low = 0.0;
            app.reset_fps_stats = false;
        }
        const double dt_ms = dt_sec * 1000.0;
        if (total_smoke_frames > 0 && std::isfinite(dt_ms) && dt_ms > 0.0 && dt_ms <= 500.0) {
            dt_ring[dt_head] = dt_ms;
            dt_head = (dt_head + 1) % kFpsRingCap;
            if (dt_count < kFpsRingCap) ++dt_count;
        }
        if (cur_sys.seq == 0) {
            cur_sys = sysmon.snapshot();
        }

        int64_t t_ns = smoke_mode
            ? (smoke_start_ns + static_cast<int64_t>(total_smoke_frames) * 16666667LL)
            : audio.get_time_ns();

        // 6.660：流程系统状态推进（只在 --play）。时间轴仍由音频时钟给，暂停时墙钟不推进失败条。
        if (app.play && app.flow) {
            const double play_t = static_cast<double>(t_ns) * 1e-9;
            // 游戏时间增量给失败条衰减（暂停时 0），墙钟增量单独给 Fail→Fail2 / Won 计时
            app.flow->tick(play_t, audio.is_paused() ? 0.0 : dt_sec, dt_sec);
            // 状态切换日志（HYPERORBIT_FLOWDBG=1，自测用；默认静默）
            static const bool flowdbg = EngineConfig::get().raw("HYPERORBIT_FLOWDBG") != nullptr;
            static int last_flow_state = -1;
            if (flowdbg && static_cast<int>(app.flow->state()) != last_flow_state) {
                last_flow_state = static_cast<int>(app.flow->state());
                std::fprintf(stderr, "[Flow] state -> %s @t=%.3f tile=%zu\n",
                             ho::flow::state_name(app.flow->state()), play_t, app.flow->next_tile());
            }
            // FailAction：停歌（scrController.cs:616 conductor.song.Stop）；这里用暂停冻结时钟
            if (app.flow->state() == ho::flow::State::kFail && !audio.is_paused()) audio.pause();
            // Fail2 任意键重开 / Won 等 1 s 后任意键重开（scrController.cs:743-760、:555-570）
            const bool won_ready = (app.flow->state() == ho::flow::State::kWon) && app.flow->won_seconds() >= 1.0;
            const bool can_retry = (app.flow->state() == ho::flow::State::kFail2) || won_ready;
            if (app.want_restart || (can_retry && app.pending_any_key)) {
                audio.restart();
                audio.play();
                app.flow->reset();
                app.flow->begin();
                cam.reset(chart);
                kv.reset();
                app.pending_keys.clear();   // 重开后丢掉重开前的残余击打
                app.pending_release_keys.clear();
                app.reset_fps_stats = true;
                std::fprintf(stderr, "[Flow] restart -> %s\n", ho::flow::state_name(app.flow->state()));
            }
            app.want_restart = false;
            app.pending_any_key = false;

            auto do_press = [&](double at_sec, int keys_left, int key) {
                const auto pr = app.flow->press(at_sec, keys_left, key);
                // scrPlayer.cs:647-690：Down 输入事件由 Hit() 内部按 target 位派发
                // （ignoreInput 的那次也派发，只是判动作废）
                if (pr.targets) renderer.input_event(0, pr.targets);
                if (!pr.handled) return;
                if (pr.margin >= 0) renderer.note_player_hit(pr.tile, pr.margin, at_sec);
                if (pr.died)
                    std::fprintf(stderr, "[Flow] fail @tile %zu dt=%.1fms (%s)\n", pr.tile, pr.dt_ms,
                                 app.flow->fail_reason());
                if (pr.won)
                    std::fprintf(stderr, "[Flow] won: acc=%.2f%% xacc=%.2f%% combo=%d\n",
                                 100.0 * app.flow->stats().percent_acc(),
                                 100.0 * app.flow->stats().percent_xacc(0),
                                 app.flow->stats().max_combo);
            };
            // 同帧多键：按按下顺序逐下判，keys_left = 这一次之后同帧还剩几下（multipress 只用得到"有没有剩"）
            {
                // scrPlayer.cs:532-535：本帧只有一个主键 ⇒ consecMultipressCounter 清零
                if (!audio.is_paused())
                    app.flow->note_press_count(static_cast<int>(app.pending_keys.size()));
                int keys_left = static_cast<int>(app.pending_keys.size());
                for (const int vk : app.pending_keys) {
                    --keys_left;
                    do_press(play_t, keys_left, vk);
                }
                app.pending_keys.clear();
            }
            // 抬键：结 Hold（scrPlayer.cs:558-641），并派发 Up 输入事件（:435 handleAll:true）
            if (!app.pending_release_keys.empty()) {
                if (!audio.is_paused()) {
                    std::uint8_t up_mask = 0;
                    for (const int vk : app.pending_release_keys) {
                        const auto up = app.flow->release(play_t, vk);
                        up_mask |= up.targets;
                        if (up.handled) {
                            if (up.margin >= 0) renderer.note_player_hit(up.tile, up.margin, play_t);
                            if (up.died)
                                std::fprintf(stderr, "[Flow] fail(hold) @tile %zu (%s)\n", up.tile,
                                             app.flow->fail_reason());
                        }
                    }
                    if (up_mask) renderer.input_event(1, up_mask);
                }
                app.pending_release_keys.clear();
            }
            // 自测机器人（HYPERORBIT_PLAY_BOT=1 压点 / 2 早按 300ms）：没有键盘也能验证八态与结算
            static const int play_bot = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_PLAY_BOT");
                return s ? std::atoi(s) : 0;
            }();
            if (play_bot != 0 && app.flow->state() == ho::flow::State::kPlayerControl) {
                const std::size_t k = app.flow->next_tile();
                if (k < chart.playable()) {
                    const double tk = static_cast<double>(chart.tiles[k].t_ns) * 1e-9;
                    const double trig = (play_bot == 2) ? (tk - 0.30) : tk;
                    if (play_t >= trig) do_press((play_bot == 2) ? trig : play_t, 0, VK_SPACE);
                }
            }
        }

        // 起播诊断：HYPERORBIT_BOOTLOG=1 打印前 30 帧 + 之后每秒的播放时间，确认没有"卡在 t=0"
        // HYPERORBIT_AUTOSTART=<帧号>：到那一帧自动 toggle_pause（和按空格同一条路径），仅供自测
        static const int autostart_frame = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_AUTOSTART");
            return s ? std::atoi(s) : 0;
        }();
        if (!smoke_mode && autostart_frame > 0 && total_smoke_frames == autostart_frame) {
            audio.toggle_pause();
            std::fprintf(stderr, "[Play] AUTOSTART at f=%d -> paused=%d\n", autostart_frame, audio.is_paused() ? 1 : 0);
        }
        static const bool bootlog = EngineConfig::get().raw("HYPERORBIT_BOOTLOG") != nullptr;
        // HYPERORBIT_AUTOPRESS=<帧号>：到那一帧模拟按一次空格（走 SetInputEvent 派发），仅供自测
        static const int autopress_frame = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_AUTOPRESS");
            return s ? std::atoi(s) : 0;
        }();
        if (autopress_frame > 0 && total_smoke_frames == autopress_frame) {
            // HYPERORBIT_AUTOPRESS_UP=1 时改为派发 Up 事件（自测 SetInputEvent state=Up）
            static const bool autopress_up = EngineConfig::get().raw("HYPERORBIT_AUTOPRESS_UP") != nullptr;
            renderer.input_event(autopress_up ? 1 : 0);
            std::fprintf(stderr, "[Play] AUTOPRESS(%s) at f=%d\n", autopress_up ? "Up" : "Down", autopress_frame);
        }
        static long long prev_fill_calls = 0;
        static double wall_since_log = 0.0;
        if (bootlog && !smoke_mode && (total_smoke_frames < 30 || total_smoke_frames % 60 == 0)) {
            std::fprintf(stderr, "[Play] f=%d t=%.3f paused=%d | play_f=%lld audible_f=%lld fills=%lld buf_f=%lld calls_per_s=%.1f\n",
                         total_smoke_frames, static_cast<double>(t_ns) / 1e9, audio.is_paused() ? 1 : 0,
                         static_cast<long long>(audio.diag_play_frame()),
                         static_cast<long long>(audio.diag_audible_frame()),
                         static_cast<long long>(audio.diag_fill_calls()),
                         static_cast<long long>(audio.diag_buffer_frames()),
                         static_cast<double>(audio.diag_fill_calls() - prev_fill_calls) / std::max(1e-6, wall_since_log));
            prev_fill_calls = audio.diag_fill_calls();
            wall_since_log = 0.0;
        }
        wall_since_log += dt_sec;

        AutoPlayState ap = eval_autoplay(chart, t_ns);
        cam.set_aspect(static_cast<double>(renderer.width()) / static_cast<double>(std::max(1, renderer.height())));
        if (cam.free_cam() && !cam.fit_all()) {
            // 自由视角：左键按住拖动平移，Q/E 旋转，Shift 加速旋转，滚轮缩放
            auto held = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
            const double eff_zoom = compute_eff_zoom(cam.state().zoom, cam.user_zoom());
            const double uhh = ortho_c_base() * (eff_zoom / 100.0);
            const int ch = std::max(1, static_cast<int>(renderer.height()));
            const double ppu = static_cast<double>(ch) / (2.0 * std::max(1e-9, uhh));
            if (app.drag_dx != 0.0 || app.drag_dy != 0.0) {
                // 鼠标往右拖 -> 画面往右跟手 -> 相机往左走，所以右向取负；屏幕 y 向下，上向取正
                cam.free_pan(-app.drag_dx / std::max(1e-9, ppu), app.drag_dy / std::max(1e-9, ppu));
                app.drag_dx = 0.0;
                app.drag_dy = 0.0;
            }
            const bool fast = held(VK_SHIFT);
            double rot = 0.0;
            if (held('Q')) rot -= 1.0;
            if (held('E')) rot += 1.0;
            if (rot != 0.0) cam.free_rotate(rot * (fast ? 180.0 : 80.0) * dt_sec);
        } else {
            cam.set_hold_offset(ap.hold_off_x, ap.hold_off_y);
            cam.update(chart, t_ns, audio.is_paused() ? 0.0 : dt_sec, ap.pivot_x, ap.pivot_y, ap.bpm, static_cast<int>(ap.cur_tile));
        }
        kv.update(chart, ap.cur_tile, t_ns, audio.is_paused() ? 0.0 : dt_sec, ap.bpm);

        size_t total_t = chart.tiles.empty() ? 0 : chart.tiles.size() - 1;   // 最后一块角度砖的索引（6.305）
        double cbpm = std::abs(ap.bpm);
        if (ap.cur_tile + 1 < chart.playable()) {
            int64_t next_dt = chart.tiles[ap.cur_tile + 1].dt_ns;
            if (next_dt > 0) cbpm = 60.0 / (next_dt / 1e9);
        }

        // 帧率上限：0 = 不限（默认）。
        //   HYPERORBIT_MAXFPS=<n> 手动上限；谱面 SetFrameRate 事件按时间叠上来，两者取更严的那个。
        //   SRC: ffxSetFrameRatePlus.cs + scrCamera.cs:587-616 —— 原版只把**相机 RT 的刷新**锁到
        //   frameRate（UI/HUD 仍按真实帧率走），我们这版是整帧一起限（HUD 的 FPS 也会跟着掉）。
        static const double maxfps_env = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_MAXFPS");
            const double v = s ? std::atof(s) : 0.0;
            return (v > 0.0) ? v : 0.0;
        }();
        const double fps_ev = chart.frame_rate_limit_ns(t_ns);
        double fps_cap_loop = 0.0;
        for (const double c : {app.fps_cap_user, maxfps_env}) {
            if (c > 0.0 && (fps_cap_loop <= 0.0 || c < fps_cap_loop)) fps_cap_loop = c;
        }
        double fps_limit = fps_cap_loop;
        if (fps_ev > 0.0 && (fps_limit <= 0.0 || fps_ev < fps_limit)) fps_limit = fps_ev;

        // T18: 谱面 SetFrameRate 仅限制场景 RT 刷新频率，HUD 与主循环保持全速（scrCamera.cs:587-625）
        static auto last_scene_tp = now;
        static double last_fps_ev = -1.0;
        static uint64_t last_seek_ep = static_cast<uint64_t>(-1);
        const uint64_t cur_seek_ep = audio.seek_epoch();
        bool skip_scene_rt = false;
        if (fps_ev > 0.0 && last_fps_ev == fps_ev && last_seek_ep == cur_seek_ep && total_smoke_frames > 0) {
            const double scene_el = std::chrono::duration<double>(now - last_scene_tp).count();
            if (scene_el < (1.0 / fps_ev)) {
                skip_scene_rt = true;
            }
        }
        if (!skip_scene_rt) {
            last_scene_tp = now;
            last_fps_ev = fps_ev;
            last_seek_ep = cur_seek_ep;
        }
        if (EngineConfig::get().raw("HYPERORBIT_FPSDBG")) {
            static double dbg_last_t = -1.0;
            const double tt = static_cast<double>(t_ns) / 1e9;
            if (tt - dbg_last_t >= 1.0 || tt < dbg_last_t) {
                dbg_last_t = tt;
                std::fprintf(stderr, "[FPS] t=%.2f ev=%.0f env=%.0f user=%.0f limit=%.0f fps=%.1f\n",
                             tt, fps_ev, maxfps_env, app.fps_cap_user, fps_limit, cur_fps);
            }
        }

        HudStats hud{};
        hud.fps = cur_fps;
        hud.fps_avg = cur_fps_avg;
        hud.fps_1p_low = cur_fps_1p_low;
        hud.frame_ms = cur_ms;
        hud.fps_limit = fps_limit;
        hud.cpu_pct = cur_sys.cpu_pct;
        hud.gpu_pct = cur_sys.gpu_pct;
        hud.ram_mb = cur_sys.ram_mb;
        hud.ram_pct = cur_sys.ram_pct;
        hud.cur_tile = ap.cur_tile;
        hud.total_tiles = chart.playable();   // 显示砖数（补的终点砖不算）
        hud.tbpm = std::abs(ap.bpm);
        hud.cbpm = cbpm;
        hud.progress_pct = total_t > 0 ? (100.0 * static_cast<double>(ap.cur_tile) / static_cast<double>(total_t)) : 0.0;
        hud.time_sec = t_ns / 1e9;
        hud.total_sec = chart.tiles.empty() ? 0.0 : chart.tiles[chart.tiles.size() - 1].t_ns / 1e9;
        hud.cam_locked = cam.locked_follow();
        hud.cam_free = cam.free_cam();
        hud.cam_fit = cam.fit_all();
        hud.vsync = app.vsync;
        hud.hitsound = audio.hitsound_enabled();
        hud.paused = audio.is_paused();
        hud.show_hud = app.show_hud;
        hud.seek_epoch = audio.seek_epoch();   // 方向键/R 重播会让它变，渲染端据此不把跳转算判定
        hud.kv = &kv;
        hud.skip_scene_render = skip_scene_rt;
        hud.fps_event_cap = fps_ev;   // 渲染端据此为「没走后处理」的帧存冻结快照
        hud.volume_tracker = audio.sample_volume_tracker(hud.time_sec);

        // 6.660：玩家模式把 HUD 的进度/连击/判定直方图换成流程系统那一份（planet 仍跟时间轴走）
        if (app.play && app.flow) {
            const auto& fst = app.flow->stats();
            hud.flow_play = true;
            hud.flow_state = static_cast<int>(app.flow->state());
            hud.flow_combo = fst.combo;
            hud.flow_max_combo = fst.max_combo;
            hud.flow_deaths = static_cast<int>(fst.deaths);
            hud.flow_pct = app.flow->percent_complete();
            hud.flow_acc = fst.percent_acc();
            hud.flow_xacc = fst.percent_xacc(app.flow->started_from_checkpoint() ? 1 : 0);
            hud.flow_all_pure = fst.all_pure_perfect(app.flow->started_from_checkpoint());
            hud.flow_last_hit_sec = app.flow->last_hit_sec();
            for (int i = 0; i < 9; ++i) hud.flow_margins[i] = fst.counts[i];
            // 进度条与砖号跟玩家实际打到的砖，不跟自动播放的时间轴；
            // 百分比用 flow 的 percent_complete（原版 currentSeqID 口径），和失败页同一个数
            hud.cur_tile = app.flow->current_seq();
            hud.progress_pct = 100.0 * app.flow->percent_complete();
            // 原版的按键显示是"玩家自己按的键"，自动播放的假指法会在玩家模式里骗人：直接不画
            hud.kv = nullptr;
        }

        renderer.render(chart, cam.state(), cam.user_zoom(), ap, app.vsync, hud, &cam.prev_state());

        // 验证用：跑满 N 帧后把这一帧截成 PPM（用于"缓存路径 vs 旧路径"逐字节对比，
        // --snap 只出一帧，永远命中不了常驻砖缓存，验不到缓存绘制路径）
        if (smoke_mode) {
            static const int snapafter = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_SNAPAFTER");
                return s ? std::atoi(s) : 0;
            }();
            if (snapafter > 0 && total_smoke_frames + 1 == snapafter) {
                std::vector<uint8_t> rgba;
                HudStats hud2 = hud;          // HUD 里有 FPS/帧时，两次跑的字节必然不同
                hud2.show_hud = hud.show_hud && (EngineConfig::get().raw("HYPERORBIT_SNAPHUD") != nullptr);
                const bool okc = renderer.render_and_capture(chart, cam.state(), cam.user_zoom(), ap, hud2, rgba, &cam.prev_state());
                const char* d = EngineConfig::get().raw("HYPERORBIT_SNAPDIR");
                if (okc && d) {
                    char p[512];
                    std::snprintf(p, sizeof(p), "%s\\snap_0.ppm", d);
                    if (FILE* f = std::fopen(p, "wb")) {
                        const int W = renderer.width(), H = renderer.height();
                        std::fprintf(f, "P6\n%d %d\n255\n", W, H);
                        std::vector<uint8_t> rgb(static_cast<size_t>(W) * H * 3);
                        for (size_t i = 0; i < static_cast<size_t>(W) * H; ++i) {
                            rgb[i * 3 + 0] = rgba[i * 4 + 0];
                            rgb[i * 3 + 1] = rgba[i * 4 + 1];
                            rgb[i * 3 + 2] = rgba[i * 4 + 2];
                        }
                        std::fwrite(rgb.data(), 1, rgb.size(), f);
                        std::fclose(f);
                        std::printf("Captured %s after %d frames\n", p, snapafter);
                    }
                }
            }
        }

        frames++;
        total_smoke_frames++;
        if (smoke_mode) {
            smoke_ms.push_back(dt_sec * 1000.0);
            smoke_t_sec.push_back(t_ns / 1e9);
        }

        // 逐帧时间线导出（配合 HYPERORBIT_TCDBG 的 [TCache] 行逐帧对齐分析抖动来源）
        static const bool flog = EngineConfig::get().raw("HYPERORBIT_FLOG") != nullptr;
        if (flog) std::fprintf(stderr, "[FT] %d %.3f\n", total_smoke_frames, dt_sec * 1000.0);

        if (smoke_mode && total_smoke_frames >= smoke_frames) {
            double total_s = std::chrono::duration<double>(now - smoke_timer).count();
            // 帧数/预热帧可调：默认 120/10 是老口径（110 个样本，p99 就是第 2 差的一帧，
            // 一次冷启动的首次上传就能把尾部分位数顶到 20ms+，看着像"帧率不稳"）。
            const size_t skip_n = std::min<size_t>(smoke_skip, smoke_ms.size());
            std::vector<double> st(smoke_ms.begin() + skip_n, smoke_ms.end());
            double sum_ms = 0.0;
            int ge16 = 0, ge33 = 0;
            double worst_ms = 0.0, worst_t = 0.0;
            for (size_t si = skip_n; si < smoke_ms.size(); ++si) {
                const double ms = smoke_ms[si];
                sum_ms += ms;
                if (ms >= 16.0) ++ge16;
                if (ms >= 33.0) ++ge33;
                if (ms > worst_ms) {
                    worst_ms = ms;
                    worst_t = (si < smoke_t_sec.size()) ? smoke_t_sec[si] : 0.0;
                }
            }
            const double mean_ms = st.empty() ? 0.0 : sum_ms / static_cast<double>(st.size());
            std::sort(st.begin(), st.end());
            auto pct = [&](double p) { return st.empty() ? 0.0 : st[std::min(st.size() - 1, static_cast<size_t>(p * st.size()))]; };
            std::printf("[Smoke] GPU=%s | %d frames in %.3f s (%.1f FPS)\n",
                        renderer.adapter_name(), total_smoke_frames, total_s, total_smoke_frames / std::max(1e-6, total_s));
            std::printf("[Smoke] steady (skip %d warmup, n=%zu) | mean %.3f  p50 %.3f  p90 %.3f  p95 %.3f  p99 %.3f  p99.9 %.3f  max %.3f (@t=%.2f) | >=16ms=%d  >=33ms=%d -> p50 %.1f FPS\n",
                        smoke_skip, st.size(), mean_ms, pct(0.50), pct(0.90), pct(0.95), pct(0.99), pct(0.999),
                        worst_ms, worst_t, ge16, ge33, 1000.0 / std::max(1e-6, pct(0.50)));
            break;
        }

        // 限帧：补足到 1/fps_limit 再进下一帧（vsync 已经卡住就不用再睡）。
        // sleep_for 的粒度即便是 1ms 也会多睡 1–2ms，所以最后一小段自旋等，宁可烧 <2ms CPU
        // 也要把 48/60 这种整数帧率钉准（否则 48 会跑成 45，判定窗口的量化就会被额外污染）。
        if (!smoke_mode && fps_cap_loop > 0.0) {
            const auto target_tp = now + std::chrono::duration_cast<std::chrono::high_resolution_clock::duration>(
                                             std::chrono::duration<double>(1.0 / fps_cap_loop));
            for (;;) {
                const auto t_now = std::chrono::high_resolution_clock::now();
                if (t_now >= target_tp) break;
                const double rem = std::chrono::duration<double>(target_tp - t_now).count();
                if (rem > 0.002) {
                    std::this_thread::sleep_for(std::chrono::duration<double>(rem - 0.0015));
                } else {
                    std::this_thread::yield();
                }
            }
        }

        double fps_elapsed = std::chrono::duration<double>(now - fps_timer).count();
        if (fps_elapsed >= 0.25) {
            cur_fps = frames / fps_elapsed;
            cur_ms = 1000.0 / std::max(1.0, cur_fps);
            if (dt_count > 0) {
                double sum_ms = 0.0;
                for (size_t i = 0; i < dt_count; ++i) {
                    sum_ms += dt_ring[i];
                    dt_scratch[i] = dt_ring[i];
                }
                cur_fps_avg = (sum_ms > 1e-6) ? (1000.0 * static_cast<double>(dt_count) / sum_ms) : cur_fps;
                const size_t slow_n = std::max<size_t>(1, (dt_count + 99) / 100);
                const size_t nth = dt_count - slow_n;
                std::nth_element(dt_scratch, dt_scratch + nth, dt_scratch + dt_count);
                double slow_sum = 0.0;
                for (size_t i = nth; i < dt_count; ++i) {
                    slow_sum += dt_scratch[i];
                }
                const double slow_mean_ms = slow_sum / static_cast<double>(slow_n);
                cur_fps_1p_low = (slow_mean_ms > 1e-6) ? std::min(cur_fps_avg, 1000.0 / slow_mean_ms) : cur_fps_avg;
            }
            cur_sys = sysmon.snapshot();
            frames = 0;
            fps_timer = now;
        }
    }

    sysmon.stop();
    if (!smoke_mode || true) audio.shutdown();
    renderer.shutdown();
    return 0;
}
