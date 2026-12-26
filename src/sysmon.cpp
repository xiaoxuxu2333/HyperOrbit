// sysmon.cpp — Windows 性能计数器采样（CPU/GPU 占用），只给 HUD 诊断用。
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <psapi.h>

#include "sysmon.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <vector>

namespace {

uint64_t ft_to_u64(const FILETIME& ft) {
    return (static_cast<uint64_t>(ft.dwHighDateTime) << 32) |
           static_cast<uint64_t>(ft.dwLowDateTime);
}

int32_t to_tenths(double v) {
    if (!std::isfinite(v) || v < 0.0) return -1;
    return static_cast<int32_t>(std::lround(v * 10.0));
}

void sample_ram(double& out_ram_mb, double& out_ram_pct) {
    MEMORYSTATUSEX ms{};
    ms.dwLength = sizeof(ms);
    if (GlobalMemoryStatusEx(&ms)) {
        out_ram_pct = std::clamp(static_cast<double>(ms.dwMemoryLoad), 0.0, 100.0);
    }
    PROCESS_MEMORY_COUNTERS pmc{};
    pmc.cb = sizeof(pmc);
    if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc))) {
        out_ram_mb = static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
    }
}

} // namespace

SysMonitor::~SysMonitor() {
    stop();
}

void SysMonitor::start() {
    if (th_.joinable()) return;
    stop_.store(false, std::memory_order_release);
    th_ = std::thread(&SysMonitor::worker, this);
}

void SysMonitor::stop() {
    stop_.store(true, std::memory_order_release);
    cv_.notify_all();
    if (th_.joinable()) {
        th_.join();
    }
}

SysSnapshot SysMonitor::snapshot() const {
    SysSnapshot s{};
    s.seq = seq_.load(std::memory_order_acquire);
    const int32_t c = cpu_tenths_.load(std::memory_order_relaxed);
    const int32_t g = gpu_tenths_.load(std::memory_order_relaxed);
    const int32_t rm = ram_mb_tenths_.load(std::memory_order_relaxed);
    const int32_t rp = ram_pct_tenths_.load(std::memory_order_relaxed);
    s.cpu_pct = (c >= 0) ? (c * 0.1) : -1.0;
    s.gpu_pct = (g >= 0) ? (g * 0.1) : -1.0;
    s.ram_mb = (rm >= 0) ? (rm * 0.1) : -1.0;
    s.ram_pct = (rp >= 0) ? (rp * 0.1) : -1.0;
    return s;
}

void SysMonitor::worker() {
    FILETIME ft_idle{}, ft_kernel{}, ft_user{};
    uint64_t prev_idle = 0, prev_kernel = 0, prev_user = 0;
    bool has_prev_cpu = false;
    if (GetSystemTimes(&ft_idle, &ft_kernel, &ft_user)) {
        prev_idle = ft_to_u64(ft_idle);
        prev_kernel = ft_to_u64(ft_kernel);
        prev_user = ft_to_u64(ft_user);
        has_prev_cpu = true;
    }

    PDH_HQUERY query = nullptr;
    PDH_HCOUNTER gpu_counter = nullptr;
    if (PdhOpenQueryW(nullptr, 0, &query) == ERROR_SUCCESS) {
        if (PdhAddEnglishCounterW(query, L"\\GPU Engine(*engtype_3D*)\\Utilization Percentage", 0, &gpu_counter) == ERROR_SUCCESS) {
            PdhCollectQueryData(query);
        } else {
            PdhCloseQuery(query);
            query = nullptr;
            gpu_counter = nullptr;
        }
    } else {
        query = nullptr;
    }

    // Populate RAM immediately so initial frames have valid memory readings.
    {
        double ram_mb = -1.0, ram_pct = -1.0;
        sample_ram(ram_mb, ram_pct);
        ram_mb_tenths_.store(to_tenths(ram_mb), std::memory_order_relaxed);
        ram_pct_tenths_.store(to_tenths(ram_pct), std::memory_order_relaxed);
        seq_.fetch_add(1, std::memory_order_release);
    }

    {
        std::unique_lock<std::mutex> lk(cv_mtx_);
        cv_.wait_for(lk, std::chrono::milliseconds(200), [&] {
            return stop_.load(std::memory_order_relaxed);
        });
    }

    std::vector<uint8_t> pdh_buf;

    while (!stop_.load(std::memory_order_relaxed)) {
        double cpu_pct = -1.0;
        if (GetSystemTimes(&ft_idle, &ft_kernel, &ft_user)) {
            const uint64_t idle = ft_to_u64(ft_idle);
            const uint64_t kernel = ft_to_u64(ft_kernel);
            const uint64_t user = ft_to_u64(ft_user);
            if (has_prev_cpu) {
                const uint64_t d_idle = idle - prev_idle;
                const uint64_t d_kernel = kernel - prev_kernel;
                const uint64_t d_user = user - prev_user;
                const uint64_t d_total = d_kernel + d_user;
                if (d_total > 0) {
                    const uint64_t d_busy = (d_total > d_idle) ? (d_total - d_idle) : 0;
                    cpu_pct = std::clamp(100.0 * static_cast<double>(d_busy) / static_cast<double>(d_total), 0.0, 100.0);
                }
            }
            prev_idle = idle;
            prev_kernel = kernel;
            prev_user = user;
            has_prev_cpu = true;
        }

        double ram_mb = -1.0, ram_pct = -1.0;
        sample_ram(ram_mb, ram_pct);

        double gpu_pct = -1.0;
        if (query && gpu_counter) {
            if (PdhCollectQueryData(query) == ERROR_SUCCESS) {
                DWORD buf_sz = 0;
                DWORD item_cnt = 0;
                PDH_STATUS st = PdhGetFormattedCounterArrayW(gpu_counter, PDH_FMT_DOUBLE, &buf_sz, &item_cnt, nullptr);
                if (st == PDH_MORE_DATA && buf_sz > 0) {
                    if (pdh_buf.size() < buf_sz) {
                        pdh_buf.resize(buf_sz);
                    }
                    auto* items = reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W*>(pdh_buf.data());
                    st = PdhGetFormattedCounterArrayW(gpu_counter, PDH_FMT_DOUBLE, &buf_sz, &item_cnt, items);
                    if (st == ERROR_SUCCESS) {
                        double sum = 0.0;
                        bool any = false;
                        for (DWORD i = 0; i < item_cnt; ++i) {
                            const DWORD cst = items[i].FmtValue.CStatus;
                            if (cst == PDH_CSTATUS_VALID_DATA || cst == PDH_CSTATUS_NEW_DATA) {
                                const double v = items[i].FmtValue.doubleValue;
                                if (std::isfinite(v) && v >= 0.0) {
                                    sum += v;
                                    any = true;
                                }
                            }
                        }
                        if (any) {
                            gpu_pct = std::clamp(sum, 0.0, 100.0);
                        }
                    }
                }
            }
        }

        cpu_tenths_.store(to_tenths(cpu_pct), std::memory_order_relaxed);
        gpu_tenths_.store(to_tenths(gpu_pct), std::memory_order_relaxed);
        ram_mb_tenths_.store(to_tenths(ram_mb), std::memory_order_relaxed);
        ram_pct_tenths_.store(to_tenths(ram_pct), std::memory_order_relaxed);
        seq_.fetch_add(1, std::memory_order_release);

        std::unique_lock<std::mutex> lk(cv_mtx_);
        cv_.wait_for(lk, std::chrono::milliseconds(500), [&] {
            return stop_.load(std::memory_order_relaxed);
        });
    }

    if (query) {
        PdhCloseQuery(query);
    }
}
