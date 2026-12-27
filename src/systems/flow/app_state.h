// systems/flow/app_state.h — 播放器外壳的共享状态与跨 TU 声明（6.666 从 main.cpp 拆出）
//
//   谁包含它：main.cpp（主循环）、input/win32_window.cpp（窗口过程）、flow/app_render.cpp（离线快照/录屏）、
//   flow/app_bench.cpp（压测）。AppState 里全是裸指针 + POD，生命周期仍由 main() 独占。
#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cstdint>
#include <string>
#include <vector>

namespace ho::flow { class Flow; }
class D3D12Renderer;
class AudioEngine;
class CameraController;
class AutoPlayKeyViewer;
struct Chart;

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
    bool async_input_active = false;  // true = RawInput 独立线程已接管按键入队
    struct PendingKey {
        int vk = 0;
        uint32_t tick_ms = 0;   // GetMessageTime() 毫秒时间戳（6.728）
        int64_t wall_ns = 0;    // RawInput 独立线程 QPC 纳秒时间戳（6.729；>0 优先）
    };
    std::vector<PendingKey> pending_keys;            // 待消费的按键虚拟码（顺序 = 按下顺序；同帧多键 ⇒ multipress）
    std::vector<PendingKey> pending_release_keys;    // 待消费的抬键（顺序 = 抬起顺序）
    bool pending_any_key = false;     // Fail2/Won 页的"任意键重开"
    bool want_restart = false;        // R 键
    // 6.677 测量模式（--smoke）锁输入：滚轮/方向键会改 user_zoom 与限帧，一帧之后帧时就不
    //   可比了（2026-12-27 现场：手滑滚一下滚轮，p50 从 6.32 跳到 9+）。锁住后窗口过程
    //   只放行尺寸/关闭/Esc 退出，鼠标键盘一律不参与。
    bool input_locked = false;
};


// ---- 跨 TU 声明（定义分散在三个文件里，main.cpp 只做调用方）----
LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
std::string wide_to_utf8(const wchar_t* w);
std::string pick_adofai_dialog();
int run_bench(const std::string& path);
int run_snap(const std::string& chart_path, const std::string& times_csv, const std::string& out_dir);
int run_render(const std::string& chart_path, const std::string& out_mp4, double max_sec);
