// systems/input/win32_window.cpp — 窗口过程（6.666 从 main.cpp 搬出）
//
//   只做消息 → AppState 的动作映射：尺寸/退出/按键入队/自由视角拖拽/F4 台面开关。
//   keydown 里那两个「不是玩法」的判断（自动重复位 0x40000000、暂停时吞输入）照原版
//   Input.GetKeyDown 语义，改之前先看 flow.h 的已知口径 2。
#include "systems/flow/app_state.h"

#include "systems/audio/audio.h"
#include "systems/camera/camera.h"
#include "systems/flow/flow.h"
#include "systems/input/keymap.h"
#include "systems/input/keyviewer.h"
#include "systems/render/renderer.h"
#include "systems/track/chart.h"


LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* app = reinterpret_cast<AppState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    // 6.677 测量模式：鼠标/键盘整段吞掉（只留 Esc 退出）。滚轮会走 adjust_user_zoom、
    //   方向键也会改缩放，按键还会切 vsync / 限帧 —— 任何一条都让这一趟帧时不可比。
    if (app && app->input_locked &&
        ((msg >= WM_MOUSEFIRST && msg <= WM_MOUSELAST) ||
         (msg >= WM_KEYFIRST && msg <= WM_KEYLAST))) {
        if (msg == WM_KEYDOWN && wp == VK_ESCAPE) {
            app->quit = true;
            PostQuitMessage(0);
        }
        return 0;
    }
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
                    if (!app->async_input_active) {
                        app->pending_keys.push_back({static_cast<int>(wp), static_cast<uint32_t>(GetMessageTime()), 0});
                    }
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
            case VK_F11:
                if (app->renderer) {
                    app->renderer->toggle_fullscreen();
                    app->reset_fps_stats = true;
                }
                break;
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
                if (!app->async_input_active && wp != VK_ESCAPE && ho::input::is_main_key(wp, false)) {
                    app->pending_release_keys.push_back({static_cast<int>(wp), static_cast<uint32_t>(GetMessageTime()), 0});
                }
            } else if (wp == VK_SPACE && app->renderer) {
                app->renderer->input_event(1, ho::input::bit(ho::input::kAny) |
                                               ho::input::bit(ho::input::kConfirm));
            }
        }
        return 0;
    case WM_LBUTTONDOWN:
        if (app && app->cam) {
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
        if (app && app->lmb_down && app->cam) {
            const int mx = static_cast<int>(static_cast<short>(LOWORD(lp)));
            const int my = static_cast<int>(static_cast<short>(HIWORD(lp)));
            const int dx = mx - app->last_mx;
            const int dy = my - app->last_my;
            if (dx != 0 || dy != 0) {
                if (!app->cam->free_cam()) app->cam->set_free_cam(true);
                app->drag_dx += static_cast<double>(dx);
                app->drag_dy += static_cast<double>(dy);
                app->last_mx = mx;
                app->last_my = my;
            }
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
        if (app && app->cam) {
            app->cam->set_free_cam(false);
            app->cam->reset_user_zoom();
        }
        return 0;
    case WM_CLOSE:
    case WM_DESTROY:
        if (app) app->quit = true;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
