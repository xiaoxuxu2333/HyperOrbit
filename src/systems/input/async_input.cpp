// systems/input/async_input.cpp — Win32 RawInput 异步按键线程实现（6.729）
#include "systems/input/async_input.h"

#include "systems/time/time.h"

#include <utility>

namespace ho::input {

LRESULT CALLBACK AsyncInput::raw_wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* self = reinterpret_cast<AsyncInput*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_INPUT && self) {
        const int64_t t_ns = ho::time::now_ns();
        const uint64_t ep = self->clear_epoch_.load(std::memory_order_acquire);
        if (ep != self->seen_clear_epoch_) {
            self->filter_.reset();
            self->seen_clear_epoch_ = ep;
        }
        if (!self->enabled_.load(std::memory_order_acquire)) {
            self->filter_.reset();
            return 0;
        }
        if (self->target_hwnd_ != nullptr && GetForegroundWindow() != self->target_hwnd_) {
            self->filter_.reset();
            return 0;
        }
        RAWINPUT ri{};
        UINT sz = sizeof(ri);
        if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_INPUT, &ri, &sz, sizeof(RAWINPUTHEADER)) ==
                static_cast<UINT>(-1) ||
            ri.header.dwType != RIM_TYPEKEYBOARD) {
            return 0;
        }
        bool is_up = false;
        int vk = 0;
        if (self->filter_.accept(ri.data.keyboard.VKey, ri.data.keyboard.MakeCode, ri.data.keyboard.Flags, is_up, vk)) {
            std::lock_guard<std::mutex> lk(self->queue_mu_);
            self->queue_.push_back({vk, is_up, t_ns});
        }
        return 0;
    }
    if (msg == WM_DESTROY) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void AsyncInput::thread_main(HWND target_hwnd) {
    target_hwnd_ = target_hwnd;
    HINSTANCE hinst = GetModuleHandleW(nullptr);
    static constexpr wchar_t kClsName[] = L"HyperOrbitRawInputWnd";
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = raw_wnd_proc;
    wc.hInstance = hinst;
    wc.lpszClassName = kClsName;
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(0, kClsName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, hinst, nullptr);
    bool ok = false;
    if (hwnd != nullptr) {
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
        RAWINPUTDEVICE rid{};
        rid.usUsagePage = 0x01;
        rid.usUsage = 0x06;
        rid.dwFlags = RIDEV_INPUTSINK;
        rid.hwndTarget = hwnd;
        if (RegisterRawInputDevices(&rid, 1, sizeof(rid))) {
            msg_hwnd_ = hwnd;
            ok = true;
        } else {
            DestroyWindow(hwnd);
            hwnd = nullptr;
        }
    }

    {
        std::lock_guard<std::mutex> lk(init_mu_);
        init_ok_ = ok;
        init_done_ = true;
        active_.store(ok, std::memory_order_release);
    }
    init_cv_.notify_all();

    if (!ok) return;

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    RAWINPUTDEVICE rid{};
    rid.usUsagePage = 0x01;
    rid.usUsage = 0x06;
    rid.dwFlags = RIDEV_REMOVE;
    rid.hwndTarget = nullptr;
    RegisterRawInputDevices(&rid, 1, sizeof(rid));

    if (msg_hwnd_ != nullptr) {
        DestroyWindow(msg_hwnd_);
        msg_hwnd_ = nullptr;
    }
    active_.store(false, std::memory_order_release);
}

bool AsyncInput::start(HWND target_hwnd) {
    stop();
    {
        std::lock_guard<std::mutex> lk(init_mu_);
        init_done_ = false;
        init_ok_ = false;
    }
    clear();
    thread_ = std::thread(&AsyncInput::thread_main, this, target_hwnd);
    std::unique_lock<std::mutex> lk(init_mu_);
    init_cv_.wait(lk, [&] { return init_done_; });
    if (!init_ok_ && thread_.joinable()) {
        thread_.join();
    }
    return init_ok_;
}

void AsyncInput::stop() {
    enabled_.store(false, std::memory_order_release);
    if (msg_hwnd_ != nullptr) {
        PostMessageW(msg_hwnd_, WM_CLOSE, 0, 0);
    }
    if (thread_.joinable()) {
        thread_.join();
    }
    active_.store(false, std::memory_order_release);
    clear();
}

void AsyncInput::set_enabled(bool en) {
    const bool prev = enabled_.exchange(en, std::memory_order_acq_rel);
    if (prev && !en) {
        clear();
    }
}

void AsyncInput::clear() {
    clear_epoch_.fetch_add(1, std::memory_order_release);
    std::lock_guard<std::mutex> lk(queue_mu_);
    queue_.clear();
}

void AsyncInput::drain(std::vector<AsyncKeyEvent>& out) {
    std::lock_guard<std::mutex> lk(queue_mu_);
    if (queue_.empty()) return;
    if (out.empty()) {
        out.swap(queue_);
    } else {
        out.insert(out.end(), queue_.begin(), queue_.end());
        queue_.clear();
    }
}

}   // namespace ho::input
