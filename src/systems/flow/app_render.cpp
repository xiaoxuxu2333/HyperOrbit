// systems/flow/app_render.cpp — 离线快照与录屏（6.666 从 main.cpp 搬出）
//
//   run_snap：按 times.csv 逐帧出 PPM（P6，8 位）；run_render：离屏渲染 + ffmpeg 编码 MP4；
//   create_offscreen_wnd：不建可见窗口的渲染目标宿主。三者都只吃 Chart + Renderer，不碰主循环。
#include "systems/flow/app_state.h"

#include <commdlg.h>

#include <filesystem>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

#include "assets.h"
#include "systems/audio/audio.h"
#include "systems/camera/camera.h"
#include "systems/render/renderer.h"
#include "systems/track/chart.h"
#include "sysmon.h"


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

// 建输出目录（多级）：离线产物（--snap / --render）默认都落 temp\，调用方也可能传 a\b\c，CreateDirectoryA 建不了父级。
static void ensure_dir(const std::string& dir) {
    if (dir.empty()) return;
    std::error_code ec;
    std::filesystem::create_directories(std::filesystem::path(dir), ec);   // 已存在不算错
}

int run_snap(const std::string& chart_path, const std::string& times_csv, const std::string& out_dir) {
    Chart chart;
    if (!load_or_build_chart(chart_path, chart)) {
        std::fprintf(stderr, "Failed to load chart: %s\n", chart_path.c_str());
        return 1;
    }
    ensure_dir(out_dir);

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
    // 6.677：冻结帧像素基线要知道哈希属于哪块卡/哪个尺寸（跨机器、跨驱动会变），这里打一行标识
    std::fprintf(stderr, "[Snap] GPU=%s %dx%d\n", renderer.adapter_name(), W, H);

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
    FpsGate fps_gate;
    bool first_snap_frame = true;
    std::vector<CameraEvent> cam_trigs;

    for (size_t si = 0; si < times.size(); ++si) {
        int64_t target_ns = static_cast<int64_t>(times[si] * 1e9);
        // 6.179：HallOfMirrors = 背景相机不擦色 ⇒ 累积画面必须从 HOM 开启时刻一直渲染下来，
        //   否则跟原版不是同一个状态（原版 86.5 的亮场是 85.97 开启后累积 0.5 s 的结果）。
        // 6.732：SetFrameRate 同理，需要从最近一条 SetFrameRate 起点累积至少 1 帧快照。
        int lead_frames = 15;
        {
            int64_t anchor_ns = -1;
            int64_t hom_on_ns = -1;
            for (const auto& he : chart.hall_of_mirrors_events) {
                if (he.t_ns > target_ns) break;
                hom_on_ns = he.enabled ? he.t_ns : -1;
            }
            if (hom_on_ns >= 0 && hom_on_ns < target_ns) anchor_ns = hom_on_ns;
            const Chart::FpsState fps_tgt = chart.frame_rate_state_ns(target_ns);
            if (fps_tgt.enabled && fps_tgt.event_idx >= 0 &&
                fps_tgt.event_idx < static_cast<int32_t>(chart.fps_events.size())) {
                const int64_t fps_on_ns = chart.fps_events[static_cast<size_t>(fps_tgt.event_idx)].t_ns;
                if (fps_on_ns >= 0 && fps_on_ns < target_ns)
                    anchor_ns = (anchor_ns < 0) ? fps_on_ns : std::min(anchor_ns, fps_on_ns);
            }
            if (anchor_ns >= 0 && anchor_ns < target_ns) {
                const int64_t n = (target_ns - anchor_ns) / step_ns + 1;
                lead_frames = static_cast<int>(std::min<int64_t>(400, std::max<int64_t>(15, n)));
            }
        }
        int64_t lead_start_ns = std::max<int64_t>(0, target_ns - static_cast<int64_t>(lead_frames) * step_ns);
        while (cur_ns < lead_start_ns) {
            cur_ns = std::min(lead_start_ns, cur_ns + step_ns);
            AutoPlayState ap = eval_autoplay(chart, cur_ns);
            cam.set_hold_offset(ap.hold_off_x, ap.hold_off_y);
            cam.update(chart, cur_ns, step_ns / 1e9, ap.orbit_cx, ap.orbit_cy, ap.bpm, static_cast<int>(ap.cur_tile));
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
            cam.update(chart, cur_ns, step_ns / 1e9, ap.orbit_cx, ap.orbit_cy, ap.bpm, static_cast<int>(ap.cur_tile));
            // 调试钩子：逐帧导出相机旋转/缩放，用于和原版 rottrace.csv 对曲线
            if (EngineConfig::get().raw("HYPERORBIT_ROTTRACE")) {
                const double rt = cur_ns / 1e9;
                if (rt >= 78.0 && rt <= 88.0)
                    std::fprintf(stderr, "[RT] t=%.3f rot=%.2f zoom=%.1f\n", rt,
                                 cam.state().rot_deg, 500.0 * cam.state().zoom);
            }
            Chart::FpsState fps_st = chart.frame_rate_state_ns(cur_ns);
            bool dyn_en = false;
            double dyn_val = 0.0;
            uint32_t dyn_gen = 0;
            if (renderer.dyn_fps_state(dyn_en, dyn_val, dyn_gen)) {
                fps_st.enabled = dyn_en;
                fps_st.fps = dyn_val;
            }
            const FpsGate::Out fg = fps_gate.step(fps_st.enabled, fps_st.fps, fps_st.event_idx, dyn_gen,
                                                  0, cur_ns / 1e9, first_snap_frame);
            first_snap_frame = false;
            HudStats hud{};
            hud.time_sec = cur_ns / 1e9;
            hud.total_sec = chart.total_duration_ns / 1e9;
            hud.cur_tile = ap.cur_tile;
            hud.total_tiles = chart.playable();
            hud.show_hud = false;
            hud.skip_scene_render = fg.skip_scene;
            hud.fps_event_cap = fg.active ? fg.fps : 0.0;
            hud.fps_event_active = fg.active;
            hud.fps_event_gen = fg.gen;
            renderer.render(chart, cam.state(), cam.user_zoom(), ap, false, hud, &cam.prev_state());
            renderer.consume_cam_triggers(cam_trigs);
            for (const auto& cev : cam_trigs)
                cam.trigger_event(chart, cev, cur_ns, ap.orbit_cx, ap.orbit_cy);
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
        // 出图也反映 SetFrameRate 在这个时刻的生效值（只为 HUD 显示与冻结帧，不影响单帧渲染耗时）
        Chart::FpsState fps_st = chart.frame_rate_state_ns(target_ns);
        bool dyn_en = false;
        double dyn_val = 0.0;
        uint32_t dyn_gen = 0;
        if (renderer.dyn_fps_state(dyn_en, dyn_val, dyn_gen)) {
            fps_st.enabled = dyn_en;
            fps_st.fps = dyn_val;
        }
        const FpsGate::Out fg = fps_gate.step(fps_st.enabled, fps_st.fps, fps_st.event_idx, dyn_gen,
                                              0, target_ns / 1e9, first_snap_frame);
        first_snap_frame = false;
        hud.fps_limit = (fg.active && fg.fps > 0.0) ? fg.fps : 0.0;
        hud.skip_scene_render = fg.skip_scene;
        hud.fps_event_cap = fg.active ? fg.fps : 0.0;
        hud.fps_event_active = fg.active;
        hud.fps_event_gen = fg.gen;
        if (hud.show_hud) {
            // 调试：出图也把 KeyViewer 挂上，用来复现 Total/KPS 数字的绘制问题
            kv.update(chart, ap.cur_tile, target_ns, 1.0 / 60.0, ap.bpm);
            hud.kv = &kv;
        }
        const bool snap_ok = renderer.render_and_capture(chart, cam.state(), cam.user_zoom(), ap, hud, rgba, &cam.prev_state());
        renderer.consume_cam_triggers(cam_trigs);
        for (const auto& cev : cam_trigs)
            cam.trigger_event(chart, cev, target_ns, ap.orbit_cx, ap.orbit_cy);
        if (snap_ok) {
            std::printf("  snap %zu: t=%.2fs cam=(%.2f,%.2f,zoom=%.1f,rot=%.1f) cur_tile=%zu emit_tiles=%zu decos=%zu mdecos=%zu imgs=%zu\n",
                        si, times[si], cam.state().world_x, cam.state().world_y, cam.state().zoom, cam.state().rot_deg, ap.cur_tile,
                        renderer.last_emit_tiles(),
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
// 本文件私有（chart_util.cpp 里另有一份同签名的，做成 static 免得撞符号）
static std::wstring utf8_to_wide(const std::string& s) {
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
    // 成片目录同样补建（默认 temp\out.mp4 是两级路径；ffmpeg 不会替你建目录）
    ensure_dir(std::filesystem::path(out_mp4).parent_path().string());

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

    AudioEngine offline_audio;
    offline_audio.prepare_schedule(chart, EngineConfig::get().auto_play);

    const double full = chart.total_duration_ns / 1e9;
    double start_sec = 0.0;
    const bool has_rstart = EngineConfig::get().raw("HYPERORBIT_RSTART") != nullptr;
    // fastTakeoff（自动播放，= 原版 `RDC.auto && seqID == 0`）：原版把 dspTimeSong 往回挪一个倒计时
    //   （scrConductor.cs:700-703）⇒ 整段从砖 0 起，片子不录倒计时那几拍。
    const bool auto_shift = EngineConfig::get().auto_play &&
                            !has_rstart &&
                            chart.countdown_ns > 0;
    if (has_rstart) {
        start_sec = std::atof(EngineConfig::get().raw("HYPERORBIT_RSTART"));
    } else if (auto_shift) {
        start_sec = static_cast<double>(chart.countdown_ns) / 1e9;
    } else {
        start_sec = static_cast<double>(offline_audio.compute_start_frame(0)) / 48000.0;
    }
    // 第三参数是"截止秒"；快起飞把起点整体后移了，同样的截止秒会砍短一半片子，故同步后移
    double end_sec = (max_sec > 0.0) ? std::min(max_sec + (auto_shift ? start_sec : 0.0), full) : full;
    if (end_sec <= start_sec) end_sec = full;
    double warm_sec = 1.0;
    if (const char* rw = EngineConfig::get().raw("HYPERORBIT_RWARM")) warm_sec = std::atof(rw);
    const bool render_hud = EngineConfig::get().raw("HYPERORBIT_RNOHUD") == nullptr;

    const std::string tmp_wav = out_mp4 + ".tmp_mix.wav";
    const std::wstring tmp_wav_w = utf8_to_wide(tmp_wav);
    const std::wstring out_mp4_w = utf8_to_wide(out_mp4);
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
    FpsGate fps_gate;
    bool first_render_frame = true;
    std::vector<CameraEvent> cam_trigs;
    for (int w = 0; w < warm_frames; ++w) {
        int64_t tw = start_ns - static_cast<int64_t>((warm_frames - w) * 1000000000LL) / FPS;
        if (tw < std::min<int64_t>(0LL, start_ns)) continue;
        AutoPlayState apw = eval_autoplay(chart, tw);
        cam.set_hold_offset(apw.hold_off_x, apw.hold_off_y);
        cam.update(chart, tw, 1.0 / FPS, apw.orbit_cx, apw.orbit_cy, apw.bpm, static_cast<int>(apw.cur_tile));
        Chart::FpsState fps_st = chart.frame_rate_state_ns(tw);
        bool dyn_en = false;
        double dyn_val = 0.0;
        uint32_t dyn_gen = 0;
        if (renderer.dyn_fps_state(dyn_en, dyn_val, dyn_gen)) {
            fps_st.enabled = dyn_en;
            fps_st.fps = dyn_val;
        }
        const FpsGate::Out fg = fps_gate.step(fps_st.enabled, fps_st.fps, fps_st.event_idx, dyn_gen,
                                              0, tw / 1e9, first_render_frame);
        first_render_frame = false;
        HudStats hudw{};
        hudw.time_sec = tw / 1e9;
        hudw.total_sec = full;
        hudw.cur_tile = apw.cur_tile;
        hudw.total_tiles = chart.playable();
        hudw.show_hud = false;
        hudw.skip_scene_render = fg.skip_scene;
        hudw.fps_event_cap = fg.active ? fg.fps : 0.0;
        hudw.fps_event_active = fg.active;
        hudw.fps_event_gen = fg.gen;
        hudw.volume_tracker = offline_audio.sample_volume_tracker(hudw.time_sec);
        renderer.render(chart, cam.state(), cam.user_zoom(), apw, false, hudw, &cam.prev_state());
        renderer.consume_cam_triggers(cam_trigs);
        for (const auto& cev : cam_trigs)
            cam.trigger_event(chart, cev, tw, apw.orbit_cx, apw.orbit_cy);
    }
    for (int f = 0; f < total_frames; ++f) {
        int64_t t_ns = start_ns + (static_cast<int64_t>(f) * 1000000000LL) / FPS;
        AutoPlayState ap = eval_autoplay(chart, t_ns);
        cam.set_hold_offset(ap.hold_off_x, ap.hold_off_y);
        cam.update(chart, t_ns, 1.0 / FPS, ap.orbit_cx, ap.orbit_cy, ap.bpm, static_cast<int>(ap.cur_tile));
        kv.update(chart, ap.cur_tile, t_ns, 1.0 / FPS, ap.bpm);
        Chart::FpsState fps_st = chart.frame_rate_state_ns(t_ns);
        bool dyn_en = false;
        double dyn_val = 0.0;
        uint32_t dyn_gen = 0;
        if (renderer.dyn_fps_state(dyn_en, dyn_val, dyn_gen)) {
            fps_st.enabled = dyn_en;
            fps_st.fps = dyn_val;
        }
        const FpsGate::Out fg = fps_gate.step(fps_st.enabled, fps_st.fps, fps_st.event_idx, dyn_gen,
                                              0, t_ns / 1e9, first_render_frame);
        first_render_frame = false;
        HudStats hud{};
        hud.fps = FPS;
        hud.frame_ms = 1000.0 / FPS;
        hud.time_sec = t_ns / 1e9;
        hud.total_sec = chart.total_duration_ns / 1e9;
        hud.cur_tile = ap.cur_tile;
        hud.total_tiles = chart.playable();
        hud.show_hud = render_hud;
        hud.kv = &kv;
        hud.skip_scene_render = fg.skip_scene;
        hud.fps_event_cap = fg.active ? fg.fps : 0.0;
        hud.fps_event_active = fg.active;
        hud.fps_event_gen = fg.gen;
        hud.volume_tracker = offline_audio.sample_volume_tracker(hud.time_sec);
        const bool ok = renderer.render_and_capture(chart, cam.state(), cam.user_zoom(), ap, hud, rgba, &cam.prev_state());
        renderer.consume_cam_triggers(cam_trigs);
        for (const auto& cev : cam_trigs)
            cam.trigger_event(chart, cev, t_ns, ap.orbit_cx, ap.orbit_cy);
        if (ok) {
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
