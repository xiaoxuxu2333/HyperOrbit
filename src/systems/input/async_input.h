// systems/input/async_input.h — Win32 RawInput 异步按键线程 + 高精度 QPC 时间戳（6.729）
#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>
#include <vector>

#include "systems/input/keymap.h"

namespace ho::input {

struct AsyncKeyEvent {
    int vk = 0;
    bool is_up = false;
    int64_t wall_ns = 0;   // RawInput 线程第一时间采样的 ho::time::now_ns()
};

// 纯算术 RawInput 键盘过滤器（零 Win32 句柄依赖，供 sys_gate 直接单测）
struct RawKeyFilter {
    bool held[256]{};

    void reset() {
        for (bool& h : held) h = false;
    }

    static bool normalize_raw_vk(uint16_t raw_vk, uint16_t make_code, uint16_t flags, int& out_vk) {
        if (raw_vk == 0xFF || (flags & 0x04 /* RI_KEY_E1 */) != 0) return false;
        int vk = static_cast<int>(raw_vk);
        if (vk == VK_SHIFT) {
            vk = (make_code == 0x36) ? VK_RSHIFT : VK_LSHIFT;
        } else if (vk == VK_CONTROL) {
            vk = ((flags & 0x02 /* RI_KEY_E0 */) != 0) ? VK_RCONTROL : VK_LCONTROL;
        } else if (vk == VK_MENU) {
            vk = ((flags & 0x02 /* RI_KEY_E0 */) != 0) ? VK_RMENU : VK_LMENU;
        }
        if (vk <= 0 || vk >= 256) return false;
        out_vk = vk;
        return true;
    }

    bool accept(uint16_t raw_vk, uint16_t make_code, uint16_t flags, bool& out_is_up, int& out_vk) {
        int vk = 0;
        if (!normalize_raw_vk(raw_vk, make_code, flags, vk)) return false;
        const bool is_up = (flags & 0x01 /* RI_KEY_BREAK */) != 0;
        if (!is_up) {
            if (held[vk]) return false;   // 过滤键盘自动重复
            held[vk] = true;
            if (vk == VK_ESCAPE || vk == 'P' || vk == 'R') return false;
        } else {
            held[vk] = false;
            if (vk == VK_ESCAPE) return false;
        }
        if (!is_main_key(vk, false)) return false;
        out_is_up = is_up;
        out_vk = vk;
        return true;
    }
};

// 独立 RawInput 消息线程：前台窗口有效且启用时在 WM_INPUT 瞬间打上 QPC 纳秒戳入队。
class AsyncInput {
public:
    AsyncInput() = default;
    ~AsyncInput() { stop(); }

    AsyncInput(const AsyncInput&) = delete;
    AsyncInput& operator=(const AsyncInput&) = delete;

    bool start(HWND target_hwnd);
    void stop();
    bool active() const { return active_.load(std::memory_order_acquire); }

    void set_enabled(bool en);
    void clear();
    void drain(std::vector<AsyncKeyEvent>& out);

private:
    static LRESULT CALLBACK raw_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp);
    void thread_main(HWND target_hwnd);

    HWND target_hwnd_ = nullptr;
    HWND msg_hwnd_ = nullptr;
    std::thread thread_;
    std::atomic<bool> active_{false};
    std::atomic<bool> enabled_{false};
    std::atomic<uint64_t> clear_epoch_{0};

    std::mutex init_mu_;
    std::condition_variable init_cv_;
    bool init_done_ = false;
    bool init_ok_ = false;

    std::mutex queue_mu_;
    std::vector<AsyncKeyEvent> queue_;

    // 仅 RawInput 线程独占读写
    RawKeyFilter filter_;
    uint64_t seen_clear_epoch_ = 0;
};

}   // namespace ho::input
