// systems/flow/app_bench.cpp — `--bench` 压测（6.666 从 main.cpp 搬出）
//
//   跑固定片段的帧时统计并打印 p50/p95，判据不进 dev_check（噪声大），只供人看。
#include "systems/flow/app_state.h"

#include <chrono>
#include <cstdio>

#include "systems/render/renderer.h"
#include "systems/track/chart.h"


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
