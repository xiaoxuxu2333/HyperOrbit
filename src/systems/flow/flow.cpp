// systems/flow/flow.cpp — 流程系统实现（纯逻辑：不碰 GPU / 窗口 / 音频）
// 真值行号见 flow.h 文件头；本文件每个函数只做分位，不新增口径。
#include "systems/flow/flow.h"
#include "systems/time/time.h"
#include "easing.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <utility>

namespace ho::flow {

namespace {
constexpr double kPi = 3.14159265358979323846;
// scrPlayer.cs:929-990：keyLimiter 0.5 s 窗口；GCS.useUnlockKeyLimiter 时 16 次
int key_limit() {
    static const bool unlock = std::getenv("HYPERORBIT_UNLOCKKEYLIMITER") != nullptr;
    return unlock ? 16 : 1000;
}
}   // namespace

const char* state_name(State s) {
    switch (s) {
    case State::kNone: return "None";
    case State::kStart: return "Start";
    case State::kCountdown: return "Countdown";
    case State::kCheckpoint: return "Checkpoint";
    case State::kPlayerControl: return "PlayerControl";
    case State::kFail: return "Fail";
    case State::kFail2: return "Fail2";
    case State::kWon: return "Won";
    }
    return "?";
}

// ---------------------------------------------------------------- Stats

void Stats::clear() {
    for (auto& c : counts) c = 0;
    midspin = multipress = fail_miss = fail_overload = overpress = 0;
    total = player_hits = failed_floors = deaths = 0;
    combo = max_combo = 0;
}

// scrMarginTracker.cs:125-146 AddHitInternal
void Stats::add(int margin) {
    if (margin < 0 || margin > 8) return;
    counts[margin]++;
    total++;
    player_hits++;   // 九档全部 IsPlayerHitMargin（HitMarginHelper.cs:60-126）
}

void Stats::add_midspin() { midspin++; total++; }
void Stats::add_multipress() { multipress++; total++; }

void Stats::add_fail(bool overload) {
    if (overload) fail_overload++;
    else fail_miss++;
    total++;
}

// OverPress 只放提示，不进 hitMargins（scrPlanet.cs:854-860 只 MarkMiss + ShowHitText）
void Stats::add_overpress() { overpress++; }

// scrMarginTracker.cs:82-87 RegisterDeadTiles → AddHits(FailedFloor, n)
void Stats::add_failed_floors(std::uint64_t n) {
    failed_floors += n;
    total += n;
}

void Stats::note_hit() {
    combo++;
    if (combo > max_combo) max_combo = combo;
}

void Stats::note_miss() { combo = 0; }

// HitMarginHelper.cs:33-61 PerfectHitMargins（含 Auto/Midspin/Multipress）
std::uint64_t Stats::perfect_hits() const {
    return counts[3] + counts[4] + counts[5] + midspin + multipress;
}

// HitMarginHelper.cs:63-68 SemiPerfectHitMargins
std::uint64_t Stats::semiperfect_hits() const { return counts[2] + counts[6]; }

// scrMarginTracker.cs:189-197 CalculatePercentAcc
double Stats::percent_acc() const {
    const double num = static_cast<double>(perfect_hits() + semiperfect_hits());
    const double num2 = static_cast<double>(total + fail_hits());   // :192 hitMargins.Count + GetDeaths()
    const double num3 = (num == num2) ? 1.0 : (num2 > 0.0 ? num / num2 : 1.0);
    double num4 = static_cast<double>(perfect_hits()) * 0.0001;
    num4 -= static_cast<double>(failed_floors) * 0.0001;
    return num3 + num4;
}

// scrMarginTracker.cs:209-217 percentXAcc = Σ权重 / (playerHitMarginCount + failedFloors)
//   × 0.9875^checkpointsUsed（scnEditor 之外那条分支）
double Stats::percent_xacc(int checkpoints_used) const {
    double wsum = 0.0;
    for (int i = 0; i < 9; ++i) {
        wsum += ho::judge::margin_weight(i) * static_cast<double>(counts[i]);
    }
    const double denom = static_cast<double>(player_hits + failed_floors);
    if (denom <= 0.0) return 1.0;
    const double base = wsum / denom;
    return base * std::pow(0.9875, static_cast<double>(std::max(0, checkpoints_used)));
}

// scrMarginTracker.cs:221-232 IsAllPurePerfect
bool Stats::all_pure_perfect(bool started_from_checkpoint) const {
    if (started_from_checkpoint) return false;
    if (failed_floors > 0) return false;
    if (total == 0) return false;
    // IsPerfect：XPerfect / PerfectMinus / PerfectPlus（+ Auto/Midspin/Multipress）
    return perfect_hits() == total;
}

// ---------------------------------------------------------------- Flow

void Flow::attach(const Chart* chart) {
    chart_ = chart;
    reset();
    if (chart_) {
        countdown_sec_ = static_cast<double>(chart_->countdown_ns) * 1e-9;
        bpm0_ = std::fabs(chart_->settings.bpm) > 1e-6 ? std::fabs(chart_->settings.bpm) : 100.0;
        countdown_ticks_ = chart_->settings.countdown_ticks;
        set_.pitch = ho::time::pitch_mul(chart_->settings.song_pitch);
        set_.speed_trial = (chart_->settings.speed_trial > 0.0f)
                               ? static_cast<double>(chart_->settings.speed_trial) : 1.0;
    }
}

void Flow::reset() {
    stats_.clear();
    next_tile_ = (chart_ && chart_->playable() > 1) ? 1 : 0;
    overload_ = 0.0;
    mp_counter_ = 0.0;
    mp_reset_ = 0.0;
    consec_mp_ = 0;
    hold_active_ = false;
    hold_tile_ = 0;
    hold_entry_sec_ = 0.0;
    hold_dur_sec_ = 0.0;
    lock_left_ = 0.0;
    taps_on_floor_ = 0;
    multitap_flash_sec_ = -1e9;
    multitap_flash_tile_ = 0;
    down_keys_.clear();
    over_counter_ = 0;
    mp_has_first_ = false;
    mp_penalty_ = false;
    mp_floor_ = 0;
    avg_frame_sec_ = 1.0 / 60.0;
    fail_timer_ = won_timer_ = 0.0;
    fail_t_sec_ = 0.0;
    fail_was_hold_ = false;
    fail_tile_ = 0;
    last_hit_sec_ = -1.0;
    fail_reason_ = "";
    paused_ = false;
    cp_floor_ = 0;
    cp_start_sec_ = 0.0;
    cp_entered_ = false;
    cp_vol_scale_ = 1.0f;
    fr_active_ = false;
    fr_exiting_ = false;
    fr_region_idx_ = -1;
    fr_gx_ = 0;
    fr_gy_ = 0;
    fr_cw_ = true;
    fr_swirl_flipped_ = false;
    fr_step_count_ = 0;
    fr_x_ = 0.0;
    fr_y_ = 0.0;
    fr_exit_from_x_ = 0.0;
    fr_exit_from_y_ = 0.0;
    fr_anchor_t_ = 0.0;
    fr_anchor_deg_ = 0.0;
    state_ = State::kNone;
}

void Flow::set_checkpoint(int seq) {
    checkpoint_ = std::max(0, seq);
}

double Flow::checkpoint_entry_sec() const {
    if (!chart_ || cp_floor_ <= 0 || static_cast<std::size_t>(cp_floor_) >= chart_->tiles.size()) return 0.0;
    const Tile& t = chart_->tiles[static_cast<std::size_t>(cp_floor_)];
    double entry = static_cast<double>(t.t_ns) * 1e-9;
    if (t.extra_beats > 0.0f) {
        const double eff_pitch = ho::time::pitch_mul(static_cast<float>(set_.pitch));
        entry += static_cast<double>(t.extra_beats) * ho::time::beat_s(t.bpm, eff_pitch);
    }
    return entry;
}

double Flow::countdown_control_sec() const {
    if (countdown_ticks_ <= 0) return 0.0;
    const double b = ho::time::beat_s(bpm0_, ho::time::pitch_mul(static_cast<float>(set_.pitch)));
    return static_cast<double>(countdown_ticks_ - 1) * b;
}

// scrController.cs:1496-1610 OnMusicScheduled：checkpointNum≠0 走 Checkpoint，否则
// gameworld && !forceNoCountdown → Countdown，再否直接 PlayerControl。
void Flow::begin() {
    if (!chart_ || chart_->playable() == 0) {
        change(State::kNone);
        return;
    }
    const std::size_t n = chart_->playable();
    cp_floor_ = 0;
    if (checkpoint_ > 0 && n > 1) {
        cp_floor_ = std::min<int>(checkpoint_, static_cast<int>(n - 1));
        if (static_cast<std::size_t>(cp_floor_) + 1 < n &&
            chart_->tiles[static_cast<std::size_t>(cp_floor_)].is_midspin &&
            chart_->tiles[static_cast<std::size_t>(cp_floor_)].planets > 2) {
            ++cp_floor_;
        }
    }
    next_tile_ = (cp_floor_ > 0)
                     ? std::min<std::size_t>(static_cast<std::size_t>(cp_floor_) + 1, n)
                     : (n > 1 ? 1 : 0);
    hold_active_ = false;
    lock_left_ = 0.0;
    taps_on_floor_ = 0;
    multitap_flash_sec_ = -1e9;
    multitap_flash_tile_ = 0;
    down_keys_.clear();
    cp_entered_ = false;
    cp_start_sec_ = 0.0;
    cp_vol_scale_ = (cp_floor_ > 0) ? 0.0f : 1.0f;
    if (cp_floor_ > 0) {
        change(State::kCheckpoint);
    } else if (countdown_ticks_ > 0 && countdown_sec_ > 0.0) {
        change(State::kCountdown);
    } else {
        change(State::kPlayerControl);
        enter_freeroam_if_needed(current_seq(), 0.0);
    }
}

void Flow::enter_freeroam_if_needed(std::size_t floor, double t_sec) {
    fr_active_ = false;
    fr_exiting_ = false;
    fr_region_idx_ = -1;
    if (!chart_ || set_.autoplay || state_ != State::kPlayerControl) return;
    const int32_t ridx = chart_->freeroam_region_for(floor);
    if (ridx < 0 || static_cast<size_t>(ridx) >= chart_->freeroam_regions.size()) return;
    const auto& reg = chart_->freeroam_regions[static_cast<size_t>(ridx)];
    if (reg.start_gx < 0 || reg.start_gy < 0) {
        fail("invalid freeroam", false);
        return;
    }
    const auto& scell = reg.cells[static_cast<size_t>(reg.start_gy) * static_cast<size_t>(reg.width) +
                                  static_cast<size_t>(reg.start_gx)];
    const Tile& tile = chart_->tiles[floor];
    fr_active_ = true;
    fr_exiting_ = false;
    fr_region_idx_ = ridx;
    fr_gx_ = reg.start_gx;
    fr_gy_ = reg.start_gy;
    fr_cw_ = (tile.chir >= 0);
    fr_swirl_flipped_ = false;
    fr_step_count_ = 0;
    fr_x_ = static_cast<double>(scell.x);
    fr_y_ = static_cast<double>(scell.y);
    fr_exit_from_x_ = fr_x_;
    fr_exit_from_y_ = fr_y_;
    fr_anchor_t_ = t_sec;
    fr_anchor_deg_ = static_cast<double>(tile.start_deg);
    lock_left_ = std::max(lock_left_, 0.05);
}

double Flow::freeroam_orbit_deg(double t_sec) const {
    if (!chart_ || !fr_active_ || fr_region_idx_ < 0 ||
        static_cast<size_t>(fr_region_idx_) >= chart_->freeroam_regions.size()) {
        return 0.0;
    }
    const auto& reg = chart_->freeroam_regions[static_cast<size_t>(fr_region_idx_)];
    const Tile& tile = chart_->tiles[static_cast<size_t>(reg.floor)];
    const double eff_pitch = ho::time::pitch_mul(static_cast<float>(set_.pitch));
    const double deg_per_s = 180.0 / ho::time::beat_s(tile.bpm, eff_pitch);
    const double dir = fr_cw_ ? -1.0 : 1.0;
    double deg = std::fmod(fr_anchor_deg_ + dir * (t_sec - fr_anchor_t_) * deg_per_s, 360.0);
    return (deg < 0.0) ? (deg + 360.0) : deg;
}

void Flow::change(State s) {
    state_ = s;
    if (s != State::kCheckpoint) cp_vol_scale_ = 1.0f;
    if (s == State::kFail) fail_timer_ = 0.0;
    if (s == State::kWon) won_timer_ = 0.0;
}

// scrFailBar.cs:86-93 Damage(float)
void Flow::damage(double amount) { overload_ += amount; }

// scrFailBar.cs:57-69 Damage(multipress: true)
void Flow::damage_multipress() {
    mp_counter_ += 0.35;
    mp_reset_ = 0.0;
}

// scrFailBar.cs:71-84 DidFail
bool Flow::bar_failed() const { return overload_ > 1.0 || mp_counter_ > 1.0; }

bool Flow::curr_tile_safe() const {
    return set_.hit_margin_limit == 0 && chart_ && (chart_->tile_auto_flag(current_seq()) & 2u) != 0;
}

bool Flow::show_auto_status() const {
    return !set_.autoplay && chart_ && state_ == State::kPlayerControl &&
           (chart_->tile_auto_flag(next_tile_) & 5u) == 5u;
}

// scrFailBar.cs:69-88：overload > 1 才死（0.5/次 ⇒ 未衰减时第三次才到 1.5）
void Flow::fail(const char* reason, bool overload) {
    if (set_.no_fail || curr_tile_safe()) {
        // controller.noFail：不死，但这块砖按 Fail* 记一次并放行（scrPlayer.cs:359-379 Hit(null)）；
        // scrFailBar.Update:42-43 把两个计数夹到 0.5，避免每帧重复结算
        stats_.add_fail(overload);
        stats_.note_miss();
        hold_active_ = false;
        overload_ = std::min(overload_, 0.5);
        mp_counter_ = std::min(mp_counter_, 0.5);
        if (chart_ && next_tile_ < chart_->playable()) land_after_hit(next_tile_, song_sec_);
        return;
    }
    if (state_ != State::kPlayerControl && state_ != State::kFail) return;
    fail_reason_ = reason;
    stats_.add_fail(overload);                        // FailMiss / FailOverload 进 hitMargins
    stats_.deaths++;                                  // Fail2Action: deaths++（scrController.cs:681）
    stats_.combo = 0;
    // scrMarginTracker.RegisterDeadTiles：死亡时把没打的砖记成 FailedFloor
    const std::size_t n = chart_ ? chart_->playable() : 0;
    if (next_tile_ < n) stats_.add_failed_floors(n - next_tile_);
    if (state_ == State::kPlayerControl) {
        fail_t_sec_ = song_sec_;
        fail_was_hold_ = hold_active_;
        fail_tile_ = hold_active_ ? hold_tile_ : next_tile_;
    }
    hold_active_ = false;
    fr_active_ = false;
    fr_exiting_ = false;
    change(State::kFail);
}

void Flow::win() { change(State::kWon); }

void Flow::fail_by_hitbox() {
    if (state_ == State::kPlayerControl) fail("hitbox", false);
}

// 6.737：KillPlayer。ffxKillPlayer.cs:11 的守卫（RDC.auto / currentState >= Fail / ctrl.noFail）
//   在这里分别对应 set_.autoplay / state_ 判断 / fail() 里的 no_fail 分支。
void Flow::fail_by_kill() {
    if (state_ == State::kPlayerControl) fail("KillPlayer", false);
}

double Flow::bpm_at(std::size_t tile) const {
    // 「进这块砖时」生效的 bpm：前一块砖的 |bpm|（scrPlanet.cs:942 判 → :943 才换速，见 6.659）
    const std::size_t src = (tile > 0) ? tile - 1 : tile;
    return std::fabs(chart_->tiles[src].bpm);
}

ho::judge::Windows Flow::windows_for(std::size_t tile) const {
    ho::judge::Ctx c;
    c.bpm = bpm_at(tile);
    c.pitch = (set_.pitch > 0.0) ? set_.pitch : 1.0;
    const double ms = static_cast<double>(chart_->tiles[tile].margin_scale);
    c.margin_scale = (ms > 0.0) ? ms : 1.0;   // scrFloor.cs:320 初值 1.0
    c.difficulty = set_.difficulty;
    c.speed_trial = (set_.speed_trial > 0.0) ? set_.speed_trial : 1.0;
    c.mobile = false;                          // ADOBase.isMobile：PC 恒 false
    return ho::judge::windows(c);
}

double Flow::min_counted_ms(std::size_t tile) const {
    // scrPlayer.cs:143 _minAngleMargin 的毫秒当量：Counted 边界（含 marginScale）
    return windows_for(tile).gd;
}

// scrPlayer.cs:157 _holdMargin = 1 − minAngleMargin·marginScale/angleLength
//   ⇒ 时间域：1 − Counted 秒数 / 这块砖的时长
double Flow::hold_margin_for(std::size_t k) const {
    // 这块砖的走砖时长 = 到下一块砖的间隔（Hold 的拉长体现在下一块的 dt_ns，见 chart.cpp sweep_step_ns）
    const std::size_t n = chart_->playable();
    const double dur = (k + 1 < n)
        ? static_cast<double>(chart_->tiles[k + 1].dt_ns) * 1e-9
        : static_cast<double>(chart_->tiles[k].dt_ns) * 1e-9;
    if (dur <= 1e-9) return 0.0;
    const double counted = min_counted_ms(k) / 1000.0;
    return std::clamp(1.0 - counted / dur, 0.0, 1.0);
}

void Flow::begin_hold(std::size_t k) {
    const std::size_t n = chart_->playable();
    hold_tile_ = k;
    hold_entry_sec_ = static_cast<double>(chart_->tiles[k].t_ns) * 1e-9;
    hold_dur_sec_ = (k + 1 < n)
        ? static_cast<double>(chart_->tiles[k + 1].dt_ns) * 1e-9
        : static_cast<double>(chart_->tiles[k].dt_ns) * 1e-9;
    hold_active_ = true;
}

// scrPlayer.cs:637-697 HitInputEvent：target 顺序 Any→Action1→Action2→Confirm→Up→Down→Left→Right，
//   每个 target 取最近一条对应 state 的事件；Down 用 handleAll:false（第一个命中的 target 即停），
//   Up 用 handleAll:true（全放）。事件还要满足 lastHitFrame < 帧号 —— 同帧同 target 只派发一次，
//   由调用端把同帧多键的 mask 合并后一次性派发来等价实现。
std::uint8_t Flow::input_event_targets(double t_sec, bool down, std::uint8_t key_targets,
                                       bool* ignore) const {
    std::uint8_t fired = 0;
    if (ignore) *ignore = false;
    if (!chart_ || chart_->input_events.empty()) return fired;
    const std::int64_t now = static_cast<std::int64_t>(t_sec * 1e9 + 0.5);
    const int want_state = down ? 0 : 1;
    const InputEv* latest[ho::input::kTargetCount] = {};
    for (const auto& ev : chart_->input_events) {   // 已按 t 排序
        if (ev.t_ns > now) break;
        if (ev.state != want_state) continue;
        const int tg = static_cast<int>(ev.target);
        if (tg < 0 || tg >= ho::input::kTargetCount) continue;
        latest[tg] = &ev;                            // 后写覆盖 = 最近一条
    }
    const bool handle_all = !down;
    for (int tg = 0; tg < ho::input::kTargetCount; ++tg) {
        // Any 无条件处理（scrPlayer.cs:647）；其余 target 要这个键真的属于它
        const bool active = (tg == ho::input::kAny) || ((key_targets & ho::input::bit(tg)) != 0);
        if (!active || !latest[tg]) continue;
        fired |= ho::input::bit(tg);
        if (down && latest[tg]->ignore_input && ignore) *ignore = true;
        if (!handle_all) break;
    }
    return fired;
}

// scrMisc.cs:434-438：GetAngleMoved = mod(exit − entry, 2π)，恒落在 [0, 2π)（中旋砖按 0 算）。
//   基准 = 这块砖自己的 entry/exit（chart.cpp 的 start_deg / angle_deg，符号按 bpm 正负）。
//   直砖（同向）差值 0 ⇒ 0，不是整圈：原版 flag6 要求 angleMoved > 1.569，直砖永远不触发。
double Flow::angle_moved_deg(std::size_t i) const {
    if (!chart_ || i >= chart_->playable()) return 0.0;
    const auto& t = chart_->tiles[i];
    if (static_cast<double>(t.angle_deg) >= 900.0) return 0.0;   // 999 = midspin
    const double entry = static_cast<double>(t.start_deg);
    const double exit = static_cast<double>(t.angle_deg);
    double d = (t.bpm < 0.0f) ? (exit - entry) : (entry - exit);
    d = std::fmod(d, 360.0);
    if (d < 0.0) d += 360.0;
    if (d >= 360.0 - 1e-4) d = 0.0;
    return d;
}

// scrPlanet.cs:1312-1372 GetMultipressPenalty（角度取 GetAngleMoved 的当量）
bool Flow::multipress_geometry(std::size_t k) const {
    const std::size_t n = chart_->playable();
    // scrPlanet.cs:1318-1348：每一跳只往前跳**一格** midSpin（原版是 if，不是 while）
    auto skip_mid = [&](std::size_t i) {
        return (i < n && chart_->tiles[i].is_midspin) ? i + 1 : i;
    };
    const std::size_t i0 = skip_mid(k);
    if (i0 >= n) return false;
    const std::size_t i1 = skip_mid(i0 + 1);
    if (i1 >= n) return false;
    const std::size_t i2 = skip_mid(i1 + 1);
    if (i2 >= n) return false;
    const std::size_t i3 = skip_mid(i2 + 1);
    if (i3 >= n) return false;
    auto swept = [&](std::size_t i) { return angle_moved_deg(i) * kPi / 180.0; };
    const double a1 = swept(i0), a2 = swept(i1), a3 = swept(i2), a4 = swept(i3);
    constexpr double kNum1 = 0.5253441007807851;
    constexpr double kNum2 = 0.2635447150096297;
    if (a1 < kNum1 && a2 > kNum1) return false;
    if (a1 < kNum1 && a2 < kNum1 && a3 > kNum1) return false;
    if (a1 < kNum2 && a2 < kNum2 && a3 < kNum2 && a4 > kNum2) return false;
    return true;
}

double Flow::percent_complete() const {
    if (!chart_ || chart_->playable() == 0) return 0.0;
    // scrController.cs:444 percentComplete = (currentSeqID + 1) / listFloors.Count
    // currentSeqID 从 1 起（首块可玩砖），listFloors 含起点砖 ⇒ 分母 = playable + 1；
    // 换算到「已过砖数 current_seq()（0 起）」即 (current_seq() + 2) / (playable + 1)。
    return static_cast<double>(current_seq() + 2) /
           static_cast<double>(chart_->playable() + 1);
}

// scrPlayer.cs:466-488 CheckPostHoldFail：过砖角 > max(π, 2·minAngleMargin) ⇒ Die
void Flow::check_post_hold_fail(double t_sec) {
    const std::size_t n = chart_->playable();
    if (next_tile_ >= n) return;
    const double entry = static_cast<double>(chart_->tiles[next_tile_].t_ns) * 1e-9;
    const double late_ms = (t_sec - entry) * 1000.0;
    const double pitch = (set_.pitch > 0.0) ? set_.pitch : 1.0;
    const double counted = min_counted_ms(next_tile_);
    // 180° = 一拍（scrMisc.AngleToTime），再除 pitch；2·minAngleMargin 的毫秒当量 = 2·Counted
    double limit = std::max(ho::judge::angle_to_ms(180.0, bpm_at(next_tile_)) / pitch, 2.0 * counted);
    if (set_.no_fail || curr_tile_safe()) limit = counted * 1.01;   // noFail / safetyTiles：几乎立刻过砖补判
    if (late_ms > limit) fail("passed tile", false);
}

// scrController.cs:472-477 Countdown_Update / :489-505 Checkpoint_Update / :743-760 Fail2
// 剩余是行星/失败条的时间推进（PlanetarySystem.cs:264-298 的 0.5 s 缩小 → Fail2Action）。
void Flow::tick(double t_sec, double dt_sec, double wall_dt_sec) {
    if (!chart_) return;
    song_sec_ = t_sec;
    const double wall_dt = (wall_dt_sec >= 0.0) ? wall_dt_sec : dt_sec;
    const double eff_pitch = ho::time::pitch_mul(static_cast<float>(set_.pitch));
    if (dt_sec > 0.0) {
        const double beats = dt_sec / ho::time::beat_s(bpm0_, eff_pitch);
        // controller.averageFrameTime 的滑动平均（multipress 重档判据用，scrPlanet.cs:838）
        avg_frame_sec_ += (std::min(dt_sec, 0.25) - avg_frame_sec_) * 0.1;
        // scrFailBar.Update：每拍衰减 0.4 / 0.2，6 拍后 multipress 计数清零
        if (overload_ > 0.0) overload_ = std::max(0.0, overload_ - 0.4 * beats);
        if (mp_counter_ > 0.0) mp_counter_ = std::max(0.0, mp_counter_ - 0.2 * beats);
        mp_reset_ += beats;
        if (mp_reset_ > 6.0) { mp_counter_ = 0.0; mp_reset_ = 0.0; }
        // scrPlayer.UpdateLockInput：lockInput -= dt·pitch
        if (lock_left_ > 0.0) lock_left_ = std::max(0.0, lock_left_ - dt_sec * eff_pitch);
    }

    switch (state_) {
    case State::kCountdown:
        // scrController.cs:472-476 + scrConductor.cs:884-889：第 1 砖前 1 拍切入 PlayerControl
        if (t_sec >= countdown_control_sec()) {
            change(State::kPlayerControl);
            enter_freeroam_if_needed(current_seq(), t_sec);
        }
        break;
    case State::kCheckpoint: {
        const double entry = checkpoint_entry_sec();
        if (!cp_entered_) {
            cp_start_sec_ = t_sec;
            cp_entered_ = true;
        }
        const double span = entry - cp_start_sec_;
        cp_vol_scale_ = (span > 1e-6)
                            ? static_cast<float>(std::clamp((t_sec - cp_start_sec_) / span, 0.0, 1.0))
                            : 1.0f;
        if (t_sec >= entry) {
            cp_vol_scale_ = 1.0f;
            change(State::kPlayerControl);
            enter_freeroam_if_needed(current_seq(), t_sec);
        }
        break;
    }
    case State::kFail:
        fail_timer_ += wall_dt;
        if (fail_timer_ >= 0.5) change(State::kFail2);   // PlanetarySystem.cs:293-296
        break;
    case State::kFail2:
        fail_timer_ += wall_dt;
        break;
    case State::kWon:
        won_timer_ += wall_dt;
        break;
    case State::kPlayerControl: {
        if (!set_.autoplay) {
            // scrPlayer.cs:490-516 OttoHoldHit：自动砖（AutoPlayTiles）在手动模式下自动过砖/结 Hold
            const std::size_t n = chart_->playable();
            if (hold_active_ && (chart_->tile_auto_flag(hold_tile_) & 1u) != 0) {
                if (t_sec >= hold_entry_sec_ + hold_dur_sec_) {
                    hold_active_ = false;
                    stats_.add(4);
                    stats_.note_hit();
                    last_hit_sec_ = t_sec;
                    land_after_hit(next_tile_, t_sec);
                }
            }
            while (state_ == State::kPlayerControl && !hold_active_ && next_tile_ < n &&
                   (chart_->tile_auto_flag(next_tile_) & 1u) != 0 &&
                   t_sec >= static_cast<double>(chart_->tiles[next_tile_].t_ns) * 1e-9) {
                const std::size_t k = next_tile_;
                if (chart_->tiles[k].is_midspin) stats_.add_midspin();
                else stats_.add(4);
                stats_.note_hit();
                last_hit_sec_ = t_sec;
                land_after_hit(k, t_sec);
            }
            if (fr_active_ && fr_region_idx_ >= 0 &&
                static_cast<size_t>(fr_region_idx_) < chart_->freeroam_regions.size()) {
                const auto& reg = chart_->freeroam_regions[static_cast<size_t>(fr_region_idx_)];
                const double exit_start_s = static_cast<double>(reg.exit_start_ns) * 1e-9;
                const double exit_end_s = static_cast<double>(reg.exit_end_ns) * 1e-9;
                if (!fr_exiting_ && t_sec >= exit_start_s) {
                    fr_exiting_ = true;
                    fr_exit_from_x_ = fr_x_;
                    fr_exit_from_y_ = fr_y_;
                    const Tile& tile = chart_->tiles[static_cast<size_t>(reg.floor)];
                    fr_cw_ = (tile.chir >= 0);
                    const double lock_dur = ho::time::beat_s(tile.bpm, eff_pitch) * (reg.out_time - 0.8);
                    if (lock_dur >= 0.05) lock_left_ = std::max(lock_left_, lock_dur);
                }
                if (fr_exiting_) {
                    const double mdur = static_cast<double>(reg.exit_move_dur_ns) * 1e-9;
                    const double u = (mdur > 1e-6) ? std::clamp((t_sec - exit_start_s) / mdur, 0.0, 1.0) : 1.0;
                    const double k = static_cast<double>(eval_ease(reg.out_ease, u));
                    fr_x_ = fr_exit_from_x_ + (reg.end_x - fr_exit_from_x_) * k;
                    fr_y_ = fr_exit_from_y_ + (reg.end_y - fr_exit_from_y_) * k;
                }
                if (t_sec >= exit_end_s) {
                    check_post_hold_fail(t_sec);
                }
            } else if (state_ == State::kPlayerControl) {
                check_post_hold_fail(t_sec);      // 漏砖/按住不放 → Die
            }
            if (state_ == State::kPlayerControl && bar_failed()) fail("multipress", true);
            break;
        }
        // RDC.auto：恒 XPerfect（中旋砖记 Midspin）；这里只记账，不改画面
        const std::size_t n = chart_->playable();
        while (next_tile_ < n && t_sec >= static_cast<double>(chart_->tiles[next_tile_].t_ns) * 1e-9) {
            if (chart_->tiles[next_tile_].is_midspin) stats_.add_midspin();
            else stats_.add(4);
            stats_.note_hit();
            next_tile_++;
        }
        if (next_tile_ >= n && n > 0) win();
        break;
    }
    default:
        break;
    }
}

// ---------------------------------------------------------------- 击打

// 推进：落在 k 之后那块，中旋砖免费过并记 Midspin（scrPlanet.cs:777-798）。
// 返回 true = 已到末砖（Won）。
bool Flow::land_after_hit(std::size_t k, double t_sec) {
    taps_on_floor_ = 0;
    const std::size_t n = chart_->playable();
    std::size_t cur = k;
    while (cur < n && chart_->tiles[cur].is_midspin) {
        ++cur;
        if (cur >= n) break;
        // 原版 Hit() 在中旋砖上补一个 keyTime 再 Hit 一次 ⇒ Midspin 记在落地那块
        stats_.add_midspin();
        stats_.note_hit();
        last_hit_sec_ = t_sec;
    }
    if (cur + 1 >= n) {
        next_tile_ = n;
        win();
        return true;
    }
    next_tile_ = cur + 1;
    // scrPlayer.cs:536-546：落在 hold 砖上 ⇒ 记 0 完成度，等 release 结束
    if (!set_.autoplay && chart_->tiles[cur].hold_length >= 0 &&
        cur != static_cast<std::size_t>(checkpoint_)) {
        begin_hold(cur);
    }
    enter_freeroam_if_needed(cur, t_sec);
    return false;
}

namespace {
// 角差的毫秒当量 → margin；dt_ms 回填（scrPlanet.cs:634-644 的算术部分）
int judge_tile(const Chart& chart, const ho::judge::Windows& w, std::size_t k, double t_sec, double* dt_ms) {
    const double dt = (t_sec - static_cast<double>(chart.tiles[k].t_ns) * 1e-9) * 1000.0;
    if (dt_ms) *dt_ms = dt;
    return ho::judge::margin_of(dt, w);
}
}   // namespace

// 一次按键的判定主体（scrPlanet.cs:634-824）＋ scrPlayer.OnDamage 的失败条
Flow::Press Flow::hit_now(double t_sec, std::uint8_t key_targets) {
    Press r;
    const std::size_t n = chart_->playable();
    const std::size_t k = next_tile_;
    if (k == 0 || k >= n) return r;

    // scrPlayer.cs:746：Hit() 第一件事是 HitInputEvent(Down, handleAll:false)；
    //   ignoreInput ⇒ 整次击打作废（但事件已经派发了）
    bool ignore = false;
    r.targets = input_event_targets(t_sec, true, key_targets, &ignore);
    if (ignore) {
        r.handled = true;
        r.ignored = true;
        r.tile = k;
        return r;
    }

    r.handled = true;
    r.tile = k;
    double dt_ms = 0.0;
    const int m = judge_tile(*chart_, windows_for(k), k, t_sec, &dt_ms);
    r.margin = m;
    r.dt_ms = dt_ms;

    // IsCounted(GCS.hitMarginLimit): 0=None(1..7), 1=NoMiss(1..7, miss fails), 2=PurePerfectOnly(3..5, others fail)
    const bool counted = (m >= 1 && m <= 7);
    if (set_.hit_margin_limit == 2 && !(m >= 3 && m <= 5)) {
        stats_.note_miss();
        fail("pure perfect only", false);
        r.died = !set_.no_fail && !curr_tile_safe();
        r.advanced = set_.no_fail || curr_tile_safe();
        return r;
    }
    if (set_.hit_margin_limit == 1 && !counted) {
        stats_.note_miss();
        fail("no miss", false);
        r.died = !set_.no_fail && !curr_tile_safe();
        r.advanced = set_.no_fail || curr_tile_safe();
        return r;
    }
    if (counted) {
        ++taps_on_floor_;
        const int needed = chart_->tile_taps_needed(k);
        if (taps_on_floor_ < needed && !set_.multitap_hit_once) {
            multitap_flash_sec_ = t_sec;
            multitap_flash_tile_ = k;
            r.counted = true;
            r.advanced = false;
            return r;
        }
        taps_on_floor_ = 0;
        stats_.add(m);
        stats_.note_hit();
        last_hit_sec_ = t_sec;
        r.counted = true;
        r.advanced = true;
        r.won = land_after_hit(k, t_sec);
        return r;
    }

    // 未计入：原版只 OnDamage + Miss 提示（scrPlanet.cs:753-824），不动 hitMargins
    stats_.note_miss();
    if (m == 8) {
        // scrPlanet.cs:774 skipDamage = (hitMargin == TooLate) ⇒ 晚按只记 Miss，不掉血
        return r;
    }
    // TooEarly：failBar.Damage(0.5)；两次以内不死，第三次（>1）才 Die(overload)
    damage(0.5);
    if (bar_failed()) {
        fail("too early", true);
        r.died = !set_.no_fail;
        r.advanced = set_.no_fail;   // noFail：按 FailOverload 记一次并放行
    }
    return r;
}

// scrPlayer.cs:525-536（HitAutoFloors）：num = CountValidKeysPressed()，num == 1 ⇒
//   consecMultipressCounter = 0。原版这一步在 WhileKeyTimesConsumed 之前，所以是「这一帧
//   只按了一个主键」就把连击计数打断，而不是靠 hit 结果推断。
void Flow::note_press_count(int n) {
    if (state_ != State::kPlayerControl || paused_) return;
    if (n == 1) consec_mp_ = 0;
}

// 一次有效按键：前置门 → key limiter → Hold 门 → multipress 通道 → 判定
//   （真值顺序：scrPlanet.cs:827 multipress → :854 keyLimiterOver → :865 起判定）
Flow::Press Flow::press(double t_sec, int keys_left, int key) {
    Press r;
    if (!chart_ || state_ != State::kPlayerControl || set_.autoplay) return r;
    if (paused_) return r;                       // scrPlayer.ValidInputWasTriggered：paused ⇒ false
    if (lock_left_ > 0.0) return r;              // LockInput：responsive = false
    if (next_tile_ >= chart_->playable()) return r;

    const std::uint8_t key_targets = ho::input::targets_of(key);

    // scrPlayer.cs:954-993 key limiter：downKeysDuration 是「0.5 s 内按下的键」的字典（按键去重）；
    //   新键在字典已满（1000 / 解锁后 16）时**不进 keyTimes**，只 keyLimiterOverCounter++
    for (std::size_t i = down_keys_.size(); i-- > 0;) {
        if (t_sec - down_keys_[i].second >= 0.5) down_keys_.erase(down_keys_.begin() + static_cast<std::ptrdiff_t>(i));
    }
    bool already_down = false;
    for (const auto& kv : down_keys_) {
        if (kv.first == key) { already_down = true; break; }
    }
    if (!already_down) {
        if (static_cast<int>(down_keys_.size()) >= key_limit()) {
            over_counter_++;                     // 这一下不产生 keyTime（也就不会 Hit）
            return r;
        }
        down_keys_.emplace_back(key, t_sec);
    }

    if (hold_active_) {
        // scrPlayer.cs:705-710：hold 期间的 keyTime 被吞；strictHolds=false 时按键等同松开
        if (!set_.strict_holds) return release(t_sec, key);
        return r;
    }

    if (fr_active_ && !fr_exiting_ && fr_region_idx_ >= 0 &&
        static_cast<size_t>(fr_region_idx_) < chart_->freeroam_regions.size()) {
        bool ignore = false;
        r.targets = input_event_targets(t_sec, true, key_targets, &ignore);
        r.handled = true;
        r.tile = current_seq();
        if (ignore) {
            r.ignored = true;
            return r;
        }
        const auto& reg = chart_->freeroam_regions[static_cast<size_t>(fr_region_idx_)];
        const double cur_deg = freeroam_orbit_deg(t_sec);
        const int card = static_cast<int>(std::llround(cur_deg / 90.0)) & 3;
        static constexpr int kDx[4] = {1, 0, -1, 0};
        static constexpr int kDy[4] = {0, 1, 0, -1};
        const int nx = fr_gx_ + kDx[card];
        const int ny = fr_gy_ + kDy[card];
        if (nx >= 0 && nx < reg.width && ny >= 0 && ny < reg.height) {
            const auto& cell = reg.cells[static_cast<size_t>(ny) * static_cast<size_t>(reg.width) +
                                         static_cast<size_t>(nx)];
            if (!cell.removed) {
                fr_gx_ = nx;
                fr_gy_ = ny;
                fr_x_ = static_cast<double>(cell.x);
                fr_y_ = static_cast<double>(cell.y);
                ++fr_step_count_;
                fr_anchor_t_ = t_sec;
                fr_anchor_deg_ = std::fmod(static_cast<double>(card) * 90.0 + 180.0, 360.0);
                if (cell.is_swirl) {
                    fr_cw_ = !fr_cw_;
                    fr_swirl_flipped_ = !fr_swirl_flipped_;
                }
                stats_.note_hit();
                last_hit_sec_ = t_sec;
                r.counted = true;
                r.advanced = false;
                return r;
            }
        }
        // scrPlanet.cs:774: currfloor.freeroam => skipDamage (misses do not advance or deal damage)
        stats_.note_miss();
        r.counted = false;
        r.advanced = false;
        return r;
    }

    // scrPlanet.cs:827-853：这一击若是「同帧多键」的第二下（landing 时 keyTimes 还有剩 + 几何命中），
    //   走 multipress 通道：轻档只累计 consecMultipressCounter，重档（flag6）才真的吃 0.35 伤害
    bool mp_heavy = false;
    bool mp_entered = false;   // 走过 multipress 通道（轻/重都算，对应 flag5 = consec>5 || flag6）
    if (mp_has_first_ && mp_penalty_) {
        mp_entered = true;
        const double moved_deg = angle_moved_deg(mp_floor_);
        const double angle_moved = moved_deg * (kPi / 180.0);
        const double eff_pitch = ho::time::pitch_mul(static_cast<float>(set_.pitch));
        const double tile_sec = ho::judge::angle_to_ms(moved_deg, bpm_at(mp_floor_) * eff_pitch) / 1000.0;
        const bool heavy = angle_moved > 1.5690509853884578 &&
                           tile_sec > avg_frame_sec_ * 3.5 && tile_sec > 0.04;   // :836-841
        if (!heavy && tile_sec > 0.02) ++consec_mp_;   // scrPlayer.cs:294-297
        if (consec_mp_ > 8) {                          // :298-303
            consec_mp_ = 4;
            fail("multipress", true);
            r.died = !set_.no_fail;
        }
        if (heavy) {
            damage_multipress();                       // :843 → scrFailBar.Damage(multipress: true)
            mp_heavy = true;
            if (bar_failed()) {
                fail("multipress", true);
                r.died = !set_.no_fail;
            }
        }
        mp_has_first_ = false;                         // :848-852
        mp_penalty_ = false;
        if (r.died || state_ != State::kPlayerControl) {
            r.handled = true;
            r.multipress = true;
            r.tile = next_tile_;
            r.targets = input_event_targets(t_sec, true, key_targets, nullptr);
            return r;
        }
    }

    // scrPlanet.cs:854-860：被限速的键会在**下一次** Hit 上消费 —— 只放 OverPress，不判定不推进
    if (over_counter_ > 0) {
        over_counter_--;
        r.handled = true;
        r.overpress = true;
        r.multipress = mp_entered;
        r.tile = next_tile_;
        r.targets = input_event_targets(t_sec, true, key_targets, nullptr);
        stats_.add_overpress();
        stats_.note_miss();
        return r;
    }

    r = hit_now(t_sec, key_targets);
    if (mp_entered) r.multipress = true;   // hit_now 会整体覆盖 Press，这里补回 multipress 标记

    // scrPlanet.cs:1268-1270：landing 之后记下「这块砖的 multipress 几何」+「同帧还有没有剩键」
    if (r.counted && r.advanced) {
        mp_floor_ = r.tile;
        mp_penalty_ = multipress_geometry(r.tile);
        mp_has_first_ = keys_left > 0;
    } else if (!r.counted) {
        mp_has_first_ = false;
        mp_penalty_ = false;
    }
    return r;
}

// 主键抬起：结 Hold（scrPlayer.cs:558-641）。Up 输入事件每帧独立派发（:435-438，handleAll:true）。
Flow::Press Flow::release(double t_sec, int key) {
    Press r;
    if (!chart_ || state_ != State::kPlayerControl || set_.autoplay) return r;
    if (paused_) return r;
    // scrPlayer.cs:435-438：抬起就派发 Up（handleAll:true），跟有没有 Hold 无关
    r.targets = input_event_targets(t_sec, false, ho::input::targets_of(key), nullptr);
    if (!hold_active_ || lock_left_ > 0.0) return r;

    const std::size_t k = hold_tile_;
    const double completion = (hold_dur_sec_ > 1e-9) ? (t_sec - hold_entry_sec_) / hold_dur_sec_ : 1.0;
    const double hold_margin = hold_margin_for(k);
    hold_active_ = false;

    if (completion >= hold_margin) {
        // 结 hold 的那一下就是下一块砖的 Hit（scrPlayer.cs:631-641 → Hit()）；它自己不带按键
        r = hit_now(t_sec, 0);
        if (r.counted && r.advanced) {
            mp_floor_ = r.tile;
            mp_penalty_ = multipress_geometry(r.tile);
            mp_has_first_ = false;
        }
        return r;
    }

    r.handled = true;
    r.tile = k;
    if (set_.require_holding) {
        // scrPlayer.cs:631-633：早松 ⇒ Die()（requireHolding）
        r.died = !set_.no_fail;
        fail("hold released early", false);
        return r;
    }
    // scrPlayer.cs:583-587 CancelHold：行星退回上一块，LockInput(0.4)
    next_tile_ = k;
    lock_left_ = 0.4;
    return r;
}

}   // namespace ho::flow
