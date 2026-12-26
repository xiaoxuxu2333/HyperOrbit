// sysmon.h — 性能采样的对外接口（后台线程 + 最近一次快照）。
#pragma once

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>

struct SysSnapshot {
    double cpu_pct = -1.0;  // [0, 100], <0 = N/A
    double gpu_pct = -1.0;  // [0, 100], <0 = N/A
    double ram_mb = -1.0;   // process WorkingSet in MB, <0 = N/A
    double ram_pct = -1.0;  // system memory load %, <0 = N/A
    uint64_t seq = 0;
};

class SysMonitor {
public:
    SysMonitor() = default;
    ~SysMonitor();

    SysMonitor(const SysMonitor&) = delete;
    SysMonitor& operator=(const SysMonitor&) = delete;

    void start();
    void stop();

    SysSnapshot snapshot() const;

private:
    void worker();

    std::atomic<int32_t> cpu_tenths_{-1};
    std::atomic<int32_t> gpu_tenths_{-1};
    std::atomic<int32_t> ram_mb_tenths_{-1};
    std::atomic<int32_t> ram_pct_tenths_{-1};
    std::atomic<uint64_t> seq_{0};

    std::atomic<bool> stop_{false};
    std::mutex cv_mtx_;
    std::condition_variable cv_;
    std::thread th_;
};
