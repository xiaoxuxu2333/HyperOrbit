#include "systems/input/keyviewer.h"

#include <algorithm>
#include <cmath>

namespace {

// 34 Left-hand keys (inner -> outer: home -> top -> bottom -> number -> mod)
constexpr const char* kLeftPool[34] = {
    "F", "D", "S", "A", "G",
    "R", "E", "W", "Q", "T",
    "V", "C", "X", "Z", "B",
    "4", "3", "2", "1", "5",
    "`", "Sp", "LS", "LC", "6",
    "N1", "N2", "N3", "N4", "N5",
    "N0", "<", "v", "N6"
};

// 34 Right-hand keys (inner -> outer: home -> top -> bottom -> number -> mod -> arrows -> numpad)
constexpr const char* kRightPool[34] = {
    "J", "K", "L", ";", "H",
    "U", "I", "O", "P", "Y",
    "M", ",", ".", "/", "N",
    "7", "8", "9", "0", "-",
    "'", "[", "]", "\\", "=",
    "RS", "RC", "En", "Bs", ">",
    "^", "N7", "N8", "N9"
};

} // namespace

AutoPlayKeyViewer::AutoPlayKeyViewer() {
    labels_.fill("");
    // Default 8-key layout: A S D F J K L ;
    const char* def8[8] = {"A", "S", "D", "F", "J", "K", "L", ";"};
    for (int i = 0; i < 8; ++i) labels_[i] = def8[i];
    left_hand_ = {3, 2, 1, 0};
    right_hand_ = {4, 5, 6, 7};
    reset();
}

void AutoPlayKeyViewer::init(const Chart& chart) {
    max_bpm_ = std::abs(chart.settings.bpm);
    for (const auto& t : chart.tiles) {
        double b = std::abs(t.bpm);
        if (b > max_bpm_) max_bpm_ = b;
    }

    if (max_bpm_ < 300.0) active_keys_ = 2;
    else if (max_bpm_ < 600.0) active_keys_ = 4;
    else if (max_bpm_ < 1200.0) active_keys_ = 6;
    else if (max_bpm_ < 2500.0) active_keys_ = 8;
    else if (max_bpm_ < 6000.0) active_keys_ = 12;
    else if (max_bpm_ < 15000.0) active_keys_ = 16;
    else if (max_bpm_ < 40000.0) active_keys_ = 24;
    else if (max_bpm_ < 150000.0) active_keys_ = 36;
    else if (max_bpm_ < 500000.0) active_keys_ = 48;
    else active_keys_ = 68;

    labels_.fill("");
    left_hand_.clear();
    right_hand_.clear();
    int half = active_keys_ / 2;

    // Left half arranged outer->inner on left side; right half inner->outer on right side
    for (int i = 0; i < half; ++i) {
        labels_[i] = kLeftPool[half - 1 - i];
        left_hand_.push_back(half - 1 - i);
    }
    for (int i = 0; i < half; ++i) {
        labels_[half + i] = kRightPool[i];
        right_hand_.push_back(half + i);
    }

    reset();
}

void AutoPlayKeyViewer::reset() {
    counts_.fill(0);
    pressed_.fill(false);
    release_sec_.fill(-1.0);
    ready_sec_.fill(-1.0);
    bars_.clear();
    kps_window_.clear();
    error_ticks_.clear();
    total_hits_ = 0;
    last_tile_idx_ = 0;
    next_right_hand_ = false;
    kps_ = 0.0;
    last_hit_sec_ = -10.0;
    last_err_ms_ = 0.0;
    avg_abs_err_ms_ = 0.0;
    scroll_px_ = 0.0;
    scroll_speed_ = 180.0;
}

const char* AutoPlayKeyViewer::key_label(int idx) const {
    if (idx < 0 || idx >= active_keys_) return "";
    return labels_[idx];
}

int AutoPlayKeyViewer::pick_next_key(double t_sec) {
    const auto& hand = next_right_hand_ ? right_hand_ : left_hand_;
    next_right_hand_ = !next_right_hand_;
    if (hand.empty()) return 0;

    // Prefer the innermost finger that is neither still pressed nor in finger-lift recovery
    for (int k : hand) {
        if (!pressed_[k] && t_sec >= ready_sec_[k]) {
            return k;
        }
    }

    // Fallback when all fingers on this hand are currently held down: pick the one held longest
    int best = hand[0];
    double earliest = release_sec_[best];
    for (size_t i = 1; i < hand.size(); ++i) {
        int k = hand[i];
        if (release_sec_[k] < earliest) {
            earliest = release_sec_[k];
            best = k;
        }
    }
    return best;
}

void AutoPlayKeyViewer::trigger_visual_press(int key_idx, double t_sec, double start_px, double hold_sec) {
    // Enforce strict pixel gap >= 4 px from previous bar on the same key column
    for (auto it = bars_.rbegin(); it != bars_.rend(); ++it) {
        if (it->key_idx == key_idx) {
            double max_end = start_px - 4.0;
            if (it->active || it->end_px > max_end) {
                it->active = false;
                it->end_px = max_end;
            }
            // If previous bar became tiny, remove it to keep visual spacing clean
            if (it->end_px - it->start_px < 2.0) {
                bars_.erase(std::next(it).base());
            }
            break;
        }
    }

    pressed_[key_idx] = true;
    release_sec_[key_idx] = t_sec + hold_sec;
    ready_sec_[key_idx] = t_sec + hold_sec + 0.024;

    WaterfallBar bar{};
    bar.key_idx = key_idx;
    bar.start_px = start_px;
    bar.end_px = start_px;
    bar.active = true;
    bars_.push_back(bar);
}

void AutoPlayKeyViewer::update(const Chart& chart, size_t cur_tile, int64_t t_ns, double dt_sec, double cur_bpm) {
    double t_sec = t_ns / 1e9;

    // BPM-driven scroll speed (px/sec)
    scroll_speed_ = std::clamp(std::sqrt(std::max(1.0, std::abs(cur_bpm))) * 18.0, 160.0, 1200.0);
    double clamped_dt = std::clamp(dt_sec, 0.0, 0.05);
    scroll_px_ += scroll_speed_ * clamped_dt;

    // Handle backwards seek / restart (only on genuine seek > 100ms backwards)
    if (cur_tile < last_tile_idx_) {
        if ((last_hit_sec_ - t_sec) > 0.1) {
            pressed_.fill(false);
            release_sec_.fill(-1.0);
            bars_.clear();
            kps_window_.clear();
            error_ticks_.clear();
            counts_.fill(0);
            total_hits_ = cur_tile;
            if (cur_tile > 0 && active_keys_ > 0) {
                uint64_t per = cur_tile / static_cast<uint64_t>(active_keys_);
                uint64_t rem = cur_tile % static_cast<uint64_t>(active_keys_);
                for (int k = 0; k < active_keys_; ++k) {
                    counts_[k] = per + (static_cast<uint64_t>(k) < rem ? 1ULL : 0ULL);
                }
            }
            last_tile_idx_ = cur_tile;
            kps_ = 0.0;
            last_hit_sec_ = -10.0;
            last_err_ms_ = 0.0;
            avg_abs_err_ms_ = 0.0;
        }
        return;
    }

    // Release expired keys and finalize their bar's end_px
    for (int k = 0; k < active_keys_; ++k) {
        if (pressed_[k] && t_sec >= release_sec_[k]) {
            pressed_[k] = false;
            for (auto it = bars_.rbegin(); it != bars_.rend(); ++it) {
                if (it->key_idx == k && it->active) {
                    it->active = false;
                    it->end_px = scroll_px_;
                    break;
                }
            }
        }
    }

    // Prune waterfall bars that scrolled past top (220 px)
    constexpr double kWaterfallMaxPx = 220.0;
    size_t write_idx = 0;
    for (size_t i = 0; i < bars_.size(); ++i) {
        if (bars_[i].active || (scroll_px_ - bars_[i].end_px) < kWaterfallMaxPx) {
            bars_[write_idx++] = bars_[i];
        }
    }
    bars_.resize(write_idx);

    if (cur_tile > last_tile_idx_) {
        uint64_t delta = static_cast<uint64_t>(cur_tile - last_tile_idx_);
        total_hits_ += delta;
        last_hit_sec_ = t_sec;

        double local_kps = (clamped_dt > 1e-5) ? (static_cast<double>(delta) / clamped_dt) : 10.0;
        if (cur_tile < chart.tiles.size() && chart.tiles[cur_tile].dt_ns > 0) {
            double tile_kps = 1e9 / static_cast<double>(chart.tiles[cur_tile].dt_ns);
            local_kps = std::max(local_kps, tile_kps);
        }

        double hold_sec = std::clamp(0.048 - local_kps * 0.00025, 0.028, 0.048);
        if (cur_tile < chart.tiles.size() && chart.tiles[cur_tile].hold_length >= 0 && cur_tile + 1 < chart.tiles.size()) {
            const double hdur = static_cast<double>(chart.tiles[cur_tile + 1].t_ns - chart.tiles[cur_tile].t_ns) / 1e9;
            if (hdur > hold_sec) hold_sec = hdur;
        }

        if (delta <= 16) {
            double frame_px = scroll_speed_ * clamped_dt;
            for (uint64_t step = 0; step < delta; ++step) {
                double frac = static_cast<double>(delta - 1 - step) / static_cast<double>(delta);
                double sub_t = t_sec - frac * clamped_dt;
                double sub_px = scroll_px_ - frac * frame_px;
                // Release any keys whose hold expired before sub_t
                for (int k = 0; k < active_keys_; ++k) {
                    if (pressed_[k] && sub_t >= release_sec_[k]) {
                        pressed_[k] = false;
                    }
                }
                int key = pick_next_key(sub_t);
                counts_[key]++;
                trigger_visual_press(key, sub_t, sub_px, hold_sec);
            }
        } else {
            uint64_t per = delta / static_cast<uint64_t>(active_keys_);
            uint64_t rem = delta % static_cast<uint64_t>(active_keys_);
            for (int k = 0; k < active_keys_; ++k) {
                counts_[k] += per;
            }
            for (uint64_t r = 0; r < rem; ++r) {
                counts_[pick_next_key(t_sec)]++;
            }
            int vis_hits = (active_keys_ >= 36) ? 6 : 3;
            for (int v = 0; v < vis_hits; ++v) {
                double off_s = (vis_hits - 1 - v) * 0.0025;
                double sub_t = t_sec - off_s;
                int key = pick_next_key(sub_t);
                trigger_visual_press(key, sub_t, scroll_px_ - off_s * scroll_speed_, hold_sec);
            }
        }

        kps_window_.push_back({t_sec, delta});

        if (cur_tile > 0 && cur_tile < chart.playable()) {
            double raw_ms = static_cast<double>(t_ns - chart.tiles[cur_tile].t_ns) / 1e6;
            double err_ms = std::clamp(raw_ms - 0.5 * clamped_dt * 1000.0, -100.0, 100.0);
            last_err_ms_ = err_ms;
            error_ticks_.push_back({err_ms, t_sec});
            while (error_ticks_.size() > 128) {
                error_ticks_.pop_front();
            }
        }

        last_tile_idx_ = cur_tile;
    }

    while (!error_ticks_.empty() && (t_sec - error_ticks_.front().time_sec) > 4.0) {
        error_ticks_.pop_front();
    }
    if (!error_ticks_.empty()) {
        double sum_abs = 0.0;
        for (const auto& et : error_ticks_) sum_abs += std::abs(et.err_ms);
        avg_abs_err_ms_ = sum_abs / static_cast<double>(error_ticks_.size());
    } else {
        avg_abs_err_ms_ = 0.0;
    }

    while (!kps_window_.empty() && (t_sec - kps_window_.front().first) > 1.0) {
        kps_window_.pop_front();
    }
    uint64_t win_hits = 0;
    for (const auto& entry : kps_window_) {
        win_hits += entry.second;
    }
    kps_ = static_cast<double>(win_hits);
}
