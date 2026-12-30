// systems/flow/main.cpp — 进程入口：参数解析 + 主循环（6.660 起 `--play` 走 flow 状态机）
//   分工：判定的「是什么」在 flow/ 与 judge/，这里只负责把时间、按键、音频播停接进去；
//   `HYPERORBIT_PLAY=1` / `--play` 才启用玩法层，旁观路径（默认）不被 flow 影响。
//   6.666 起本文件只剩 main() 与启动日志：窗口过程在 systems\input\win32_window.cpp，
//   离线快照/录屏在 flow\app_render.cpp、压测在 flow\app_bench.cpp，共享状态在 flow\app_state.h。
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>

#include <algorithm>
#include <cstdarg>
#include <cstdlib>
#include <filesystem>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#include "systems/flow/app_state.h"
#include "systems/audio/audio.h"
#include "assets.h"
#include "config.h"
#include "systems/camera/camera.h"
#include "systems/flow/flow.h"
#include "systems/input/async_input.h"
#include "systems/time/time.h"
#include "systems/track/chart.h"
#include "systems/input/keyviewer.h"
#include "systems/render/renderer.h"
#include "sysmon.h"

namespace {

int64_t boot_t0_ns() {
    static const int64_t t0 = ho::time::now_ns();
    return t0;
}

double boot_now_ms() {
    const int64_t t0 = boot_t0_ns();
    const int64_t now = ho::time::now_ns();
    return static_cast<double>(now - t0) * 1e-6;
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

} // namespace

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
    int cli_switches = 0;      // 6.684：命令行上出现的 "--xxx" 开关个数（决定要不要自动静默）

    for (int i = 1; i < argc; ++i) {
        std::string a = wide_to_utf8(argv[i]);
        if (a.rfind("--", 0) == 0) ++cli_switches;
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
        // 默认输出目录是 temp\snap，不是 "."：以 "." 为默认会在「当前工作目录」落 snap_*.ppm，
        // 从仓库根跑一次就在根目录堆一堆 2.7 MB 的 PPM（台账 6.671）。temp\ 是本项目约定的临时区。
        return run_snap(chart_path, arg2.empty() ? "15,38,65,105,140,185" : arg2, arg3.empty() ? "temp\\snap" : arg3);
    }
    if (render_mode) {
        // 兜底同样是 temp\（不是 out.mp4 / CWD）：理由与 --snap 相同，见台账 6.671 / 6.672。
        return run_render(chart_path, arg2.empty() ? "temp\\out.mp4" : arg2, arg3.empty() ? 0.0 : std::atof(arg3.c_str()));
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
    const int cp_cfg = EngineConfig::get().checkpoint;
    if (cp_cfg > 0) audio.set_checkpoint(cp_cfg);
    audio.init(chart);
    boot_log("音频就绪");
    AutoPlayKeyViewer kv;
    kv.init(chart);
    boot_log("按键显示就绪");

    // 6.660：流程系统（--play）。判定窗/失败条/结算全在 ho::flow，这里只把谱面与设置接进去。
    ho::flow::Flow flow;
    if (play_mode) {
        ho::flow::Settings fs;
        fs.pitch = ho::time::pitch_mul(chart.settings.song_pitch);
        fs.difficulty = ho::judge::difficulty_from_name(EngineConfig::get().raw("HYPERORBIT_DIFFICULTY"));
        fs.speed_trial = (chart.settings.speed_trial > 0.0f)
                             ? static_cast<double>(chart.settings.speed_trial) : 1.0;
        fs.no_fail = EngineConfig::get().raw("HYPERORBIT_NOFAIL") != nullptr;
        flow.attach(&chart);
        flow.set_settings(fs);
        if (cp_cfg > 0) flow.set_checkpoint(cp_cfg);
        flow.begin();
        boot_log("流程系统：八态 + 判定接线就绪（%zu 砖, 倒计时 %.2f s）",
                 chart.playable(), chart.countdown_ns / 1e9);
    }

    // 逐字段赋值，不用聚合初始化：AppState 的字段会随玩法层增长，位置一旦对错就是静默 bug
    AppState app;
    app.renderer = &renderer;
    app.audio = &audio;
    app.cam = &cam;
    app.kv = &kv;
    app.chart = &chart;
    app.vsync = false;
    app.fps_cap_user = 0.0;
    app.show_hud = true;
    app.quit = false;
    app.flow = play_mode ? &flow : nullptr;
    app.play = play_mode;
    // 6.677：测量模式锁输入（滚轮/按键会改缩放与限帧，帧时立刻不可比）。要边跑边操作就
    //   显式给 HYPERORBIT_SMOKE_INPUT=1；那个口径下测出的帧时只能当参考。
    app.input_locked = smoke_mode && EngineConfig::get().raw("HYPERORBIT_SMOKE_INPUT") == nullptr;
    SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&app));
    // 6.677：HYPERORBIT_HIDDEN=1 静默跑（不映射窗口）——鼠标碰不到，桌面上也不留一块 1600×900。
    //   帧时口径与显示时一致才这么用（perf_check.ps1 默认带这个开关）。
    // 6.678：静默把控制台窗口一起藏起来，并静音输出（HYPERORBIT_MUTE=1 可单独要静音）。
    //   控制台只是 SW_HIDE 不是 FreeConsole —— stdout 重定向照常工作，perf_check 靠它解析 p50。
    // 6.684：命令行上只要出现任何 "--xxx" 开关，就当作"跑一次测量/离线任务"，自动静默（藏控制台 + 藏游戏窗口 + 静音）。
    //   理由：带开关跑的时候人不在看画面，反而容易被弹出的 1600×900 窗口吸走输入（滚轮一滚帧时就不成立了）。
    //   要看得见：HYPERORBIT_SHOW=1（任何值）。双击/直接 `exe chart.adofai` 不带开关，仍然正常出窗。
    const bool auto_silent = cli_switches > 0 && EngineConfig::get().raw("HYPERORBIT_SHOW") == nullptr;
    const bool hidden_run = auto_silent || EngineConfig::get().raw("HYPERORBIT_HIDDEN") != nullptr;
    const bool mute_run = hidden_run || EngineConfig::get().raw("HYPERORBIT_MUTE") != nullptr;
    if (mute_run) audio.set_muted(true);
    if (hidden_run) {
        if (HWND console = GetConsoleWindow()) ShowWindow(console, SW_HIDE);
    }
    if (hidden_run || mute_run) {
        boot_log("静默跑：窗口隐藏 %d / 静音 %d（%s；HYPERORBIT_SHOW=1 可强制显示）",
                 hidden_run ? 1 : 0, mute_run ? 1 : 0,
                 auto_silent ? "命令行带开关自动静默" : "环境变量指定");
    }
    ShowWindow(hwnd, hidden_run ? SW_HIDE : SW_SHOW);

    ho::input::AsyncInput async_input;
    std::vector<ho::input::AsyncKeyEvent> async_evs;
    if (play_mode && !smoke_mode && !hidden_run && EngineConfig::get().async_input) {
        if (async_input.start(hwnd)) {
            app.async_input_active = true;
            boot_log("异步输入线程就绪（Win32 RawInput + QPC）");
        }
    }

    // 起播：玩家模式按原版自动开始（Countdown → PlayerControl，scrController.cs:472-477）；
    // 旁观模式仍停在 t=0 等空格。
    // 先把时钟归零再置暂停，保证画面正好停在起点（不是"加载完已经跑掉一截"）。
    if (!smoke_mode) {
        audio.restart();
        audio.pause();
        if (play_mode) {
            boot_log("玩家模式（--play）：空格 击打 / P 暂停 / R 重开 / Esc 退出");
        } else {
            boot_log("就绪：按 空格 开始播放（再按暂停，R 重开，方向键 +/-5s）");
        }
    } else {
        boot_log("smoke 模式，用固定时间基准");
    }

    int64_t last_frame_ns = ho::time::now_ns();
    int64_t fps_timer_ns = last_frame_ns;
    int frames = 0;
    int total_smoke_frames = 0;
    bool boot_first_frame_logged = false;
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
    double cur_vram_mb = -1.0;
    double cur_vram_budget_mb = -1.0;
    renderer.query_vram_mb(cur_vram_mb, cur_vram_budget_mb);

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
    int64_t smoke_timer_ns = last_frame_ns;
    double wall_time_sec = 0.0;

    MSG msg{};
    while (!app.quit) {
        while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) app.quit = true;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (app.quit) break;

        // 6.728：帧 dt 统一走 ho::time::now_ns() 单调钟
        const int64_t now_ns = ho::time::now_ns();
        const int64_t frame_dt_ns = std::max<int64_t>(0LL, now_ns - last_frame_ns);
        const double dt_sec = static_cast<double>(frame_dt_ns) * 1e-9;
        last_frame_ns = now_ns;
        if (!smoke_mode && !audio.is_paused()) {
            wall_time_sec += dt_sec;
        }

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
            renderer.query_vram_mb(cur_vram_mb, cur_vram_budget_mb);
        }

        int64_t t_judge_ns = 0;
        int64_t t_ns = 0;
        if (smoke_mode) {
            t_judge_ns = t_ns = smoke_start_ns + static_cast<int64_t>(total_smoke_frames) * 16666667LL;
        } else {
            const int64_t t_audio_ns = audio.get_time_ns();
            const int64_t input_off_ns = static_cast<int64_t>(std::llround(EngineConfig::get().input_offset_ms * 1e6));
            const int64_t visual_off_ns = static_cast<int64_t>(std::llround(EngineConfig::get().visual_offset_ms * 1e6));
            // t_judge_ns 对齐 scrConductor.cs:875 songposition_minusi（原版判定与行星/VFX 共用此基准）；
            // t_ns 再扣 visual_off_ns（VISUAL_OFFSET=0 时视觉与 songposition_minusi 一致）
            t_judge_ns = t_audio_ns - input_off_ns;
            t_ns = t_judge_ns - visual_off_ns;
        }

        // 6.660：流程系统状态推进（只在 --play）。时间轴仍由音频时钟给，暂停时墙钟不推进失败条。
        if (app.play && app.flow) {
            const uint32_t frame_tick_ms = static_cast<uint32_t>(GetTickCount());
            const double play_t = static_cast<double>(t_judge_ns) * 1e-9;
            // 游戏时间增量给失败条衰减（暂停时 0），墙钟增量单独给 Fail→Fail2 / Won 计时
            app.flow->tick(play_t, audio.is_paused() ? 0.0 : dt_sec, dt_sec);
            audio.set_song_volume_scale(app.flow->checkpoint_volume_scale());
            if (app.async_input_active) {
                const auto st = app.flow->state();
                const bool en = !audio.is_paused() && !app.input_locked &&
                                (st == ho::flow::State::kCountdown ||
                                 st == ho::flow::State::kCheckpoint ||
                                 st == ho::flow::State::kPlayerControl);
                async_input.set_enabled(en);
                if (en) {
                    async_evs.clear();
                    async_input.drain(async_evs);
                    for (const auto& ev : async_evs) {
                        if (ev.is_up) {
                            app.pending_release_keys.push_back({ev.vk, 0u, ev.wall_ns});
                        } else {
                            app.pending_keys.push_back({ev.vk, 0u, ev.wall_ns});
                        }
                    }
                }
            }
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
            static int prev_death_sfx_state = -1;
            {
                const int cur_ds = static_cast<int>(app.flow->state());
                if (cur_ds != prev_death_sfx_state) {
                    if (app.flow->state() == ho::flow::State::kFail) audio.trigger_death_sfx(false);
                    else if (app.flow->state() == ho::flow::State::kFail2) audio.trigger_death_sfx(true);
                    prev_death_sfx_state = cur_ds;
                }
            }
            // Fail2 任意键重开 / Won 等 1 s 后任意键重开（scrController.cs:743-760、:555-570）
            const bool won_ready = (app.flow->state() == ho::flow::State::kWon) && app.flow->won_seconds() >= 1.0;
            const bool can_retry = (app.flow->state() == ho::flow::State::kFail2) || won_ready;
            if (app.want_restart || (can_retry && app.pending_any_key)) {
                prev_death_sfx_state = -1;
                const int deaths = static_cast<int>(app.flow->stats().deaths);
                audio.restart(deaths);
                audio.play();
                app.flow->reset();
                app.flow->begin();
                audio.set_song_volume_scale(app.flow->checkpoint_volume_scale());
                cam.reset(chart);
                kv.reset();
                async_input.clear();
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
                const int64_t max_age_ns = std::min<int64_t>(frame_dt_ns, 100000000LL);
                for (const auto& pk : app.pending_keys) {
                    --keys_left;
                    int64_t age_ns = 0;
                    if (pk.wall_ns > 0) {
                        age_ns = std::clamp<int64_t>(now_ns - pk.wall_ns, 0LL, 200000000LL);
                    } else {
                        const int32_t raw_age_ms = static_cast<int32_t>(frame_tick_ms - pk.tick_ms);
                        age_ns = std::clamp<int64_t>(static_cast<int64_t>(raw_age_ms) * 1000000LL, 0LL, max_age_ns);
                    }
                    const double key_t = static_cast<double>(t_judge_ns - age_ns) * 1e-9;
                    do_press(key_t, keys_left, pk.vk);
                }
                app.pending_keys.clear();
            }
            // 抬键：结 Hold（scrPlayer.cs:558-641），并派发 Up 输入事件（:435 handleAll:true）
            if (!app.pending_release_keys.empty()) {
                if (!audio.is_paused()) {
                    std::uint8_t up_mask = 0;
                    const int64_t max_age_ns = std::min<int64_t>(frame_dt_ns, 100000000LL);
                    for (const auto& pk : app.pending_release_keys) {
                        int64_t age_ns = 0;
                        if (pk.wall_ns > 0) {
                            age_ns = std::clamp<int64_t>(now_ns - pk.wall_ns, 0LL, 200000000LL);
                        } else {
                            const int32_t raw_age_ms = static_cast<int32_t>(frame_tick_ms - pk.tick_ms);
                            age_ns = std::clamp<int64_t>(static_cast<int64_t>(raw_age_ms) * 1000000LL, 0LL, max_age_ns);
                        }
                        const double key_t = static_cast<double>(t_judge_ns - age_ns) * 1e-9;
                        const auto up = app.flow->release(key_t, pk.vk);
                        up_mask |= up.targets;
                        if (up.handled) {
                            if (up.margin >= 0) renderer.note_player_hit(up.tile, up.margin, key_t);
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

        AutoPlayState ap{};
        if (app.play && app.flow && !app.flow->autoplay()) {
            PlayPlanetInput pin;
            pin.cur_tile = app.flow->current_seq();
            pin.flow_state = static_cast<int>(app.flow->state());
            pin.fail_seconds = app.flow->fail_seconds();
            pin.fail_was_hold = app.flow->fail_was_hold();
            pin.fail_t_ns = static_cast<int64_t>(app.flow->fail_t_sec() * 1e9);
            pin.allow_overrun = true;
            if (app.flow->freeroam_active()) {
                pin.freeroam_active = true;
                pin.freeroam_exiting = app.flow->freeroam_exiting();
                pin.freeroam_region = app.flow->freeroam_region();
                pin.freeroam_x = app.flow->freeroam_x();
                pin.freeroam_y = app.flow->freeroam_y();
                pin.freeroam_orbit_deg = app.flow->freeroam_orbit_deg(static_cast<double>(t_ns) * 1e-9);
                pin.freeroam_cw = app.flow->freeroam_cw();
                pin.freeroam_step_count = app.flow->freeroam_step_count();
            }
            ap = eval_planet_play(chart, t_ns, pin);
        } else {
            ap = eval_autoplay(chart, t_ns);
        }
        cam.set_aspect(static_cast<double>(renderer.width()) / static_cast<double>(std::max(1, renderer.height())));
        if (cam.free_cam() && !cam.fit_all()) {
            // 自由视角：左键按住拖动平移，Q/E 旋转，Shift 加速旋转，滚轮缩放
            auto held = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
            const double eff_zoom = compute_eff_zoom(cam.state().zoom, cam.user_zoom());
            const double uhh = ortho_c_for_chart(chart) * (eff_zoom / 100.0);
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
            const double sim_dt = (!smoke_mode && audio.is_paused()) ? 0.0 : dt_sec;
            const bool fail_frozen = app.play && app.flow &&
                (app.flow->state() == ho::flow::State::kFail || app.flow->state() == ho::flow::State::kFail2);
            if (!fail_frozen) cam.set_hold_offset(ap.hold_off_x, ap.hold_off_y);
            double cam_px = ap.orbit_cx;
            double cam_py = ap.orbit_cy;
            int cam_tile = static_cast<int>(ap.cur_tile);
            if (app.play && app.flow && !app.flow->autoplay() && app.flow->freeroam_active()) {
                const int ridx = app.flow->freeroam_region();
                if (ridx >= 0 && static_cast<size_t>(ridx) < chart.freeroam_regions.size()) {
                    const auto& reg = chart.freeroam_regions[static_cast<size_t>(ridx)];
                    if (app.flow->freeroam_exiting() && reg.out_cam &&
                        static_cast<size_t>(reg.floor + 1) < chart.tiles.size()) {
                        cam_px = chart.tiles[static_cast<size_t>(reg.floor + 1)].x;
                        cam_py = chart.tiles[static_cast<size_t>(reg.floor + 1)].y;
                        cam_tile = -2000;
                    } else {
                        cam_tile = -1000 - app.flow->freeroam_step_count();
                    }
                }
            }
            cam.update(chart, t_ns, sim_dt, cam_px, cam_py, ap.bpm, cam_tile);
        }
        const double sim_dt = (!smoke_mode && audio.is_paused()) ? 0.0 : dt_sec;
        kv.update(chart, ap.cur_tile, t_ns, sim_dt, ap.bpm);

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
        Chart::FpsState fps_st = chart.frame_rate_state_ns(t_ns);
        bool dyn_en = false;
        double dyn_val = 0.0;
        uint32_t dyn_gen = 0;
        if (renderer.dyn_fps_state(dyn_en, dyn_val, dyn_gen)) {
            fps_st.enabled = dyn_en;
            fps_st.fps = dyn_val;
        }
        static FpsGate fps_gate;
        const FpsGate::Out fg = fps_gate.step(
            fps_st.enabled, fps_st.fps, fps_st.event_idx, dyn_gen,
            audio.seek_epoch(), smoke_mode ? (static_cast<double>(t_ns) / 1e9) : wall_time_sec,
            total_smoke_frames == 0);
        const double fps_ev = (fg.active && fg.fps > 0.0) ? fg.fps : 0.0;
        double fps_cap_loop = 0.0;
        for (const double c : {app.fps_cap_user, maxfps_env}) {
            if (c > 0.0 && (fps_cap_loop <= 0.0 || c < fps_cap_loop)) fps_cap_loop = c;
        }
        double fps_limit = fps_cap_loop;
        if (fps_ev > 0.0 && (fps_limit <= 0.0 || fps_ev < fps_limit)) fps_limit = fps_ev;
        const bool skip_scene_rt = fg.skip_scene;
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
        hud.vram_mb = cur_vram_mb;
        hud.ram_mb = cur_sys.ram_mb;
        hud.ram_pct = cur_sys.ram_pct;
        hud.cur_tile = ap.cur_tile;
        hud.total_tiles = chart.playable();   // 显示砖数（补的终点砖不算）
        hud.tbpm = std::abs(ap.bpm);
        hud.cbpm = cbpm;
        hud.progress_pct = total_t > 0 ? (100.0 * static_cast<double>(ap.cur_tile) / static_cast<double>(total_t)) : 0.0;
        hud.time_sec = t_ns / 1e9;
        hud.wall_time_sec = smoke_mode ? -1.0 : wall_time_sec;
        hud.total_sec = chart.tiles.empty() ? 0.0 : chart.tiles[chart.tiles.size() - 1].t_ns / 1e9;
        hud.cam_locked = cam.locked_follow();
        hud.cam_free = cam.free_cam();
        hud.cam_fit = cam.fit_all();
        hud.vsync = app.vsync;
        hud.hitsound = audio.hitsound_enabled();
        hud.paused = (!smoke_mode) && audio.is_paused();
        hud.show_hud = app.show_hud;
        hud.seek_epoch = audio.seek_epoch();   // 方向键/R 重播会让它变，渲染端据此不把跳转算判定
        hud.kv = &kv;
        hud.skip_scene_render = skip_scene_rt;
        hud.fps_event_cap = fg.active ? fg.fps : 0.0;   // 渲染端据此存冻结快照
        hud.fps_event_active = fg.active;
        hud.fps_event_gen = fg.gen;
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
            hud.flow_fail_seconds = app.flow->fail_seconds();
            hud.flow_fail_t_sec = app.flow->fail_t_sec();
            hud.flow_fail_was_hold = app.flow->fail_was_hold();
            hud.flow_show_auto_status = app.flow->show_auto_status();
            hud.flow_no_fail = app.flow->no_fail();
            hud.flow_taps_on_floor = app.flow->taps_on_floor();
            hud.flow_multitap_tile = app.flow->multitap_flash_tile();
            hud.flow_multitap_flash_sec = app.flow->multitap_flash_sec();
            hud.flow_freeroam_active = app.flow->freeroam_active();
            hud.flow_freeroam_exiting = app.flow->freeroam_exiting();
            hud.flow_freeroam_region = app.flow->freeroam_region();
            hud.flow_freeroam_gx = app.flow->freeroam_gx();
            hud.flow_freeroam_gy = app.flow->freeroam_gy();
            hud.flow_freeroam_x = app.flow->freeroam_x();
            hud.flow_freeroam_y = app.flow->freeroam_y();
            hud.flow_freeroam_swirl_flipped = app.flow->freeroam_swirl_flipped();
            for (int i = 0; i < 9; ++i) hud.flow_margins[i] = fst.counts[i];
            // 进度条与砖号跟玩家实际打到的砖，不跟自动播放的时间轴；
            // 百分比用 flow 的 percent_complete（原版 currentSeqID 口径），和失败页同一个数
            hud.cur_tile = app.flow->current_seq();
            hud.progress_pct = 100.0 * app.flow->percent_complete();
            // 原版的按键显示是"玩家自己按的键"，自动播放的假指法会在玩家模式里骗人：直接不画
            hud.kv = nullptr;
        }

        renderer.render(chart, cam.state(), cam.user_zoom(), ap, app.vsync, hud, &cam.prev_state());
        {
            std::vector<CameraEvent> cam_trigs;
            renderer.consume_cam_triggers(cam_trigs);
            for (const auto& cev : cam_trigs)
                cam.trigger_event(chart, cev, t_ns, ap.orbit_cx, ap.orbit_cy);
        }
        // 6.739：tag 重放的 PlaySound —— 本帧刚被 trigger_tag 记下的都立即交给音频线程
        {
            std::vector<int32_t> snd_trigs;
            renderer.collect_manual_sounds(snd_trigs);
            for (int32_t si : snd_trigs)
                if (si >= 0) audio.trigger_play_sound(static_cast<size_t>(si));
        }
        // 6.740：检查点序号推进（时间轴 Checkpoint + tag 重放）。原版只在 num 更大时生效
        //   （ffxCheckpoint.cs:28-29），所以这里跟当前 checkpoint 比一次。
        if (app.flow) {
            const int cp_adv = renderer.take_checkpoint_advance();
            if (cp_adv > app.flow->checkpoint()) {
                app.flow->set_checkpoint(cp_adv);
                audio.set_checkpoint(cp_adv);
            }
        }
        if (app.play && app.flow && !app.flow->autoplay()) {
            // 6.737：1 = 装饰碰撞体 Kill，2 = KillPlayer 事件（tag 触发）；失败原因分开记，方便回放时对账
            const uint8_t kc = renderer.consume_kill();
            if (kc == 1) app.flow->fail_by_hitbox();
            else if (kc == 2) app.flow->fail_by_kill();
        }

        // 6.681：首帧时延（启动 → 第一帧真的画出来）。滤镜链/RT/PSO 的首次创建全在这一帧里，
        //   它是"按开游戏到看见画面"的用户体感，也是冷启动性能唯一的端到端读数。
        if (!boot_first_frame_logged) {
            boot_first_frame_logged = true;
            boot_log("首帧已呈现（启动→首帧时延；含滤镜链/RT/PSO 首次创建）");
            if (!smoke_mode && play_mode) {
                audio.restart();
                audio.play();
            }
        }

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
                    // 调用方给的目录自己建（可能多级）；产物一律进 temp\ 的约定见台账 6.673
                    std::error_code ec;
                    std::filesystem::create_directories(std::filesystem::path(d), ec);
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
            double total_s = static_cast<double>(now_ns - smoke_timer_ns) * 1e-9;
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
            // 6.681：抖动与"连击"。玩家感到卡的是"连着掉几帧"，ge16 只数总帧数，
            //   一帧 16.1 ms 和连着 5 帧 16.1 ms 在 ge16 里是 1 vs 5，却完全不是同一回事。
            int burst16 = 0, run16 = 0;
            for (size_t si = skip_n; si < smoke_ms.size(); ++si) {
                if (smoke_ms[si] >= 16.0) { ++run16; if (run16 > burst16) burst16 = run16; }
                else run16 = 0;
            }
            double var_ms = 0.0;
            if (!st.empty()) {
                for (double v : st) { const double d = v - mean_ms; var_ms += d * d; }
                var_ms /= static_cast<double>(st.size());
            }
            const double std_ms = std::sqrt(var_ms);
            std::sort(st.begin(), st.end());
            auto pct = [&](double p) { return st.empty() ? 0.0 : st[std::min(st.size() - 1, static_cast<size_t>(p * st.size()))]; };
            std::printf("[Smoke] GPU=%s | %d frames in %.3f s (%.1f FPS)\n",
                        renderer.adapter_name(), total_smoke_frames, total_s, total_smoke_frames / std::max(1e-6, total_s));
            std::printf("[Smoke] steady (skip %d warmup, n=%zu) | mean %.3f  p50 %.3f  p90 %.3f  p95 %.3f  p99 %.3f  p99.9 %.3f  max %.3f (@t=%.2f) | >=16ms=%d  >=33ms=%d | burst=%d std=%.3f -> p50 %.1f FPS\n",
                        smoke_skip, st.size(), mean_ms, pct(0.50), pct(0.90), pct(0.95), pct(0.99), pct(0.999),
                        worst_ms, worst_t, ge16, ge33, burst16, std_ms, 1000.0 / std::max(1e-6, pct(0.50)));
            break;
        }

        // 限帧：补足到 1/fps_limit 再进下一帧（vsync 已经卡住就不用再睡）。
        // sleep_for 的粒度即便是 1ms 也会多睡 1–2ms，所以最后一小段自旋等，宁可烧 <2ms CPU
        // 也要把 48/60 这种整数帧率钉准（否则 48 会跑成 45，判定窗口的量化就会被额外污染）。
        if (!smoke_mode && fps_cap_loop > 0.0) {
            const int64_t target_ns = now_ns + static_cast<int64_t>(std::llround(1e9 / fps_cap_loop));
            for (;;) {
                const int64_t t_now_ns = ho::time::now_ns();
                if (t_now_ns >= target_ns) break;
                const double rem = static_cast<double>(target_ns - t_now_ns) * 1e-9;
                if (rem > 0.002) {
                    std::this_thread::sleep_for(std::chrono::duration<double>(rem - 0.0015));
                } else {
                    std::this_thread::yield();
                }
            }
        }

        double fps_elapsed = static_cast<double>(now_ns - fps_timer_ns) * 1e-9;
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
            renderer.query_vram_mb(cur_vram_mb, cur_vram_budget_mb);
            frames = 0;
            fps_timer_ns = now_ns;
        }
    }

    async_input.stop();
    sysmon.stop();
    if (!smoke_mode || true) audio.shutdown();
    renderer.shutdown();
    return 0;
}
