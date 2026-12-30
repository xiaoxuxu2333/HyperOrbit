// systems/flow/flow.h — 流程系统：八态状态机 + 判定接线 + 失败条 + 结算数据
// ---------------------------------------------------------------------------
// 真值：
//   States.cs:1-11                                  八态 None/Start/Countdown/Checkpoint/
//                                                   PlayerControl/Fail/Fail2/Won
//   scrController.cs:472-477                        Countdown_Update → PlayerControl（beatNumber
//                                                   ≥ adjustedCountdownTicks，即 songposition ≥ 倒计时长）
//   scrController.cs:512-551                        PlayerControl_Enter/Update（进入即解除灰阶/恢复 tween）
//   scrController.cs:598-654                        FailAction → States.Fail；停歌、StopAllSounds、
//                                                   scrVfxPlus 暂停；deaths++ 在 Fail2Action
//   scrController.cs:656-679                        Fail2Action：Fail 才可进；CalculateTotalAccuracy、
//                                                   txtPercent（完成度）
//   scrController.cs:743-760                        Fail2_Update：任意有效输入 → 重开
//   scrController.cs:555-570                        Won_Enter/Won_Update：任意输入且 winTime 后 1 s → 离开
//   scrController.cs:2078                           OnLandOnPortal 末砖 → ChangeState(Won)
//   scrController.cs:484-504                        Checkpoint_Enter/Update（从检查点起播，音量淡入）
//   scrPlanet.cs:634-824                            SwitchChosen：目标 = currfloor.nextfloor；
//                                                   IsCounted(HitMarginLimit.None)=perfect+半完美+VeryEarly/Late，
//                                                   TooEarly/TooLate 不进 hitMargins（:647 才算 scrFloor2）
//   scrPlanet.cs:774                                skipDamage = (hitMargin == TooLate) ⇒ 晚按不掉血
//   scrPlanet.cs:777-792                            midspinInfiniteMargin ⇒ 落在中旋砖后免费过一次砖、记 Midspin
//   scrPlanet.cs:827-860                            multipress 通道：GetMultipressPenalty(geometry) 命中才吃 0.35，
//                                                   轻/重两档（applyMultipressDamage = flag6）；
//                                                   keyLimiterOverCounter ⇒ OverPress（不判定、不推进）
//   scrPlayer.cs:466-488                            CheckPostHoldFail：过砖角 > max(π, 2·minAngleMargin) → Die
//   scrPlayer.cs:143-157                            _minAngleMargin / _holdMargin
//   scrPlayer.cs:405-535                            HitAutoFloors：keyTimes 入队、每键一次 Hit
//   scrPlayer.cs:558-641                            UpdateHoldBehavior：release 结 hold / 早松 CancelHold
//   scrPlayer.cs:643-697                            HitInputEvent：Down 只认第一个命中的 target（handleAll:false）
//   scrPlayer.cs:929-990                            CountValidKeysPressed：key limiter（0.5 s 窗口，按**键**去重）
//   scrPlanet.cs:1268-1270                          MoveToNextFloor：multipressPenalty = GetMultipressPenalty(floor)、
//                                                   multipressAndHasPressedFirstPress = keyTimes 还有剩
//   scrPlayer.cs:289-326                            OnDamage：multipress 累计（consecMultipressCounter > 8 → Die(overload)）、
//                                                   PurePerfectOnly 直死
//   scrFailBar.cs:1-88                              overload 0.5/次、每拍衰减 0.4；> 1 才死；
//                                                   multipress 0.35/次、每拍衰减 0.2、6 拍清零
//   scrPlayer.cs:333-399                            Die：MarkDeath、OnPlayerDied → FailAction
//   PlanetarySystem.cs:264-298                      CrumbleAndExplode：行星 0.5 s 缩小后回调 Fail2Action
//   scrMarginTracker.cs:1-233                       percentAcc / percentXAcc / percentComplete /
//                                                   IsAllPurePerfect
//   HitMarginHelper.cs                              权重表、Perfect/SemiPerfect 集合
//
// 只放逻辑，不碰 GPU / 窗口 / 音频：tests\sys_gate.cpp 直接单测，main.cpp 负责把
// 时间、按键、音频播停接进来，渲染端只读本结构画 HUD。
//
// 已知口径（与原文的差别，别当 bug）：
//   1) 判定用时间窗（scrMisc.GetAdjustedTimeBoundaries），不重算角度；两边等价：
//      原版 rawMsDiff = (songposition − nextfloor.entryTime)·1000/pitch，窗也除 pitch。
//   2) 多行星（coop / 独立玩家）不实装：只有行星一（scrPlanet Red）。键模型见
//      systems/input/keymap.h（6.662 起任意键都是主键，8 target 全派发，Space 只属 Confirm）。
//   3) multipress 的几何判据（GetMultipressPenalty）用 Tile.angle_deg 近似 scrFloor 的
//      entry/exit 角差（含 extraBeats 的长砖会有偏差），只在 spamming 时影响到血条。
//   4) 判定时钟 6.662 起走 DSP songposition（audio 侧 IAudioClock::GetPosition 反推引擎帧 +
//      墙钟外推），与原版同源；设备不可用时 audio 回退旧的听感推算，两条路径离线对拍同帧。
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "systems/input/keymap.h"
#include "systems/judge/judge.h"
#include "systems/track/chart.h"

namespace ho::flow {

// States.cs:1-11 的枚举顺序，一个不多一个不少
enum class State : int {
    kNone = 0,
    kStart,
    kCountdown,
    kCheckpoint,
    kPlayerControl,
    kFail,
    kFail2,
    kWon,
};

const char* state_name(State s);

// 原版 GCS / SongSettings 里影响判定的几项（scrUIController.cs:141 默认 Normal、速通 1）
struct Settings {
    double pitch = 1.0;       // conductor.song.pitch（chart.settings.song_pitch）
    int difficulty = static_cast<int>(ho::judge::kNormal);
    double speed_trial = 1.0;
    bool autoplay = false;    // RDC.auto：恒 XPerfect（scrPlanet.cs:889-892）
    bool no_fail = false;     // controller.noFail
    // Persistence.holdBehavior：Normal → requireHolding / strictHolds 都为 true（scrController.cs:1066）
    bool require_holding = true;
    bool strict_holds = true;
    bool multitap_hit_once = false;
    int hit_margin_limit = 0; // 0=None, 1=NoMiss, 2=PurePerfectOnly (scrPlayer.cs:316,342)
};

// scrMarginTracker 的计数与派生量（hitMargins 直方图 + 死亡/漏砖）
//   counts[] 只收 IsCounted(HitMarginLimit.None) 的九档；Midspin/Multipress/Fail*/FailedFloor
//   原版另有枚举槽位，这里单列，口径与 scrMarginTracker.AddHit 一致。
struct Stats {
    std::uint64_t counts[9]{};    // 0 TooEarly … 4 XPerfect … 8 TooLate
    std::uint64_t midspin = 0;    // HitMargin.Midspin（中旋免费过砖）
    std::uint64_t multipress = 0; // HitMargin.Multipress
    std::uint64_t fail_miss = 0;  // FailMiss（漏砖 / 标记失败那次 Hit）
    std::uint64_t fail_overload = 0;  // FailOverload（失败条打满）
    std::uint64_t overpress = 0;  // OverPress 提示次数（原版不进 hitMargins，只放提示）
    std::uint64_t total = 0;      // hitMargins.Count（含 Midspin/Multipress/Fail*/FailedFloor）
    std::uint64_t player_hits = 0;  // playerHitMarginCount：九档里 IsPlayerHitMargin 的那些
    std::uint64_t failed_floors = 0;  // FailedFloor（死亡时未打的砖）
    std::uint64_t deaths = 0;     // MarkDeath 次数
    int combo = 0;
    int max_combo = 0;

    void clear();
    void add(int margin);            // AddHit(九档)
    void add_midspin();              // AddHit(Midspin)
    void add_multipress();           // AddHit(Multipress)
    void add_fail(bool overload);    // AddHit(FailMiss / FailOverload)
    void add_overpress();            // 只计数，不进 hitMargins
    void add_failed_floors(std::uint64_t n);   // RegisterDeadTiles → AddHits(FailedFloor, n)
    void note_hit();                 // 计入命中的那一下：连击 +1
    void note_miss();                // 未计入 / 漏砖：连击清零

    std::uint64_t fail_hits() const { return fail_miss + fail_overload; }   // GetDeaths()
    std::uint64_t perfect_hits() const;      // PerfectHitMargins
    std::uint64_t semiperfect_hits() const;  // SemiPerfectHitMargins（Early/LatePerfect）
    double percent_acc() const;              // scrMarginTracker.cs:189-197
    double percent_xacc(int checkpoints_used = 0) const;   // :209-217
    bool all_pure_perfect(bool started_from_checkpoint) const;  // :221-232
};

class Flow {
public:
    struct Press {
        bool handled = false;   // 落在 PlayerControl 且是有效按键
        bool ignored = false;   // SetInputEvent(ignoreInput) 吞掉这次击打（scrPlayer.cs:690-693）
        bool multipress = false;// 走了 multipress 通道（轻档只记 consec，重档才吃 0.35）
        bool overpress = false; // key limiter 溢出：只放 OverPress，不判定不推进
        int margin = -1;        // 0..8；-1 = 未判
        bool counted = false;   // 计入命中（IsCounted(None)）
        bool advanced = false;  // 推进到下一砖
        bool died = false;      // 这次按键把失败条打满
        bool won = false;       // 推进后到达末砖
        std::uint8_t targets = 0;  // 这次按键真的「handled」的 target 位（scrPlayer.cs:647-696），给渲染端派发
        std::size_t tile = 0;
        double dt_ms = 0.0;
    };

    void attach(const Chart* chart);
    void set_settings(const Settings& s) { set_ = s; }
    const Settings& settings() const { return set_; }

    // 进关 / 重开：清统计、回 Start，再按倒计时决定 Countdown 还是 PlayerControl
    void reset();
    void begin();
    void set_checkpoint(int seq);   // GCS.checkpointNum；0 = 从头

    // 每帧推进：t_sec = 播放时钟（与 tiles[].t_ns 同基），dt_sec = 游戏时间增量（暂停时传 0，
    // 失败条按它衰减），wall_dt_sec = 墙钟增量（Fail→Fail2 / Won 计时用，暂停也要走；-1 = 同 dt_sec）
    void tick(double t_sec, double dt_sec, double wall_dt_sec = -1.0);
    // 一次有效按键。keys_left = 本帧在这之后还有几次按键（>0 才会让 landing 记下
    //   multipressAndHasPressedFirstPress，见 scrPlanet.cs:1269）；key = Win32 虚拟键码
    //   （主键 = 任意键，Action1/Action2/Confirm/方向键的归属见 systems/input/keymap.h）。
    Press press(double t_sec, int keys_left = 0, int key = 0x20);
    // 本帧按下的主键总数（HitAutoFloors 里 CountValidKeysPressed 的结果）。
    //   真值 scrPlayer.cs:532-535：num == 1 ⇒ consecMultipressCounter = 0，且这步在
    //   消费 keyTimes（WhileKeyTimesConsumed）之前 ⇒ 每帧按键数先报给 Flow，再逐下 press()。
    void note_press_count(int n);
    // 主键抬起：结 Hold（scrPlayer.cs:558-641）。返回的那一下也是 Hit（原版会派发 Down 输入事件）。
    Press release(double t_sec, int key = 0x20);

    State state() const { return state_; }
    bool paused() const { return paused_; }
    void set_paused(bool p) { paused_ = p; }
    void fail_by_hitbox();
    // 6.737：KillPlayer（ffxKillPlayer.cs:11 —— autoplay / noFail / 已 Fail 三种情况都不杀）
    void fail_by_kill();
    bool autoplay() const { return set_.autoplay; }
    void set_autoplay(bool on) { set_.autoplay = on; }
    bool holding() const { return hold_active_; }
    int taps_on_floor() const { return taps_on_floor_; }
    double multitap_flash_sec() const { return multitap_flash_sec_; }
    std::size_t multitap_flash_tile() const { return multitap_flash_tile_; }
    bool show_auto_status() const;
    bool no_fail() const { return set_.no_fail; }
    bool curr_tile_safe() const;
    // 6.758: FreeRoam 运行态只读查询
    bool freeroam_active() const { return fr_active_; }
    bool freeroam_exiting() const { return fr_exiting_; }
    int freeroam_region() const { return fr_region_idx_; }
    int freeroam_gx() const { return fr_gx_; }
    int freeroam_gy() const { return fr_gy_; }
    int freeroam_step_count() const { return fr_step_count_; }
    double freeroam_x() const { return fr_x_; }
    double freeroam_y() const { return fr_y_; }
    double freeroam_orbit_deg(double t_sec) const;
    bool freeroam_cw() const { return fr_cw_; }
    bool freeroam_swirl_flipped() const { return fr_swirl_flipped_; }

    std::size_t next_tile() const { return next_tile_; }   // 下一块要打的砖（= currfloor+1）
    int consec_multipress() const { return consec_mp_; }   // scrPlayer.consecMultipressCounter
    std::size_t current_seq() const { return next_tile_ > 0 ? next_tile_ - 1 : 0; }
    int checkpoint() const { return checkpoint_; }
    int resolved_checkpoint() const { return cp_floor_; }
    float checkpoint_volume_scale() const { return cp_vol_scale_; }
    double checkpoint_entry_sec() const;
    double percent_complete() const;
    double fail_seconds() const { return fail_timer_; }   // 进 Fail 之后过了多久（0.5 s 后 Fail2）
    double fail_t_sec() const { return fail_t_sec_; }
    bool fail_was_hold() const { return fail_was_hold_; }
    std::size_t fail_tile() const { return fail_tile_; }
    double won_seconds() const { return won_timer_; }
    double last_hit_sec() const { return last_hit_sec_; }
    const Stats& stats() const { return stats_; }
    const char* fail_reason() const { return fail_reason_; }
    bool started_from_checkpoint() const { return checkpoint_ > 0; }

private:
    void change(State s);
    void damage(double amount);          // scrFailBar.Damage(float)
    void damage_multipress();            // scrFailBar.Damage(multipress: true)
    bool bar_failed() const;             // scrFailBar.cs:71-84
    void fail(const char* reason, bool overload);
    void win();
    Press hit_now(double t_sec, std::uint8_t key_targets);   // 判定主体（scrPlanet.cs:634-824）
    ho::judge::Windows windows_for(std::size_t tile) const;
    double bpm_at(std::size_t tile) const;        // 判这块砖时的 |bpm|
    double min_counted_ms(std::size_t tile) const;  // _minAngleMargin 换算成毫秒
    // 命中后的推进：中旋砖免费过（scrPlanet.cs:777-798），返回是否已到末砖
    bool land_after_hit(std::size_t k, double t_sec);
    // Hold：进砖即记一次命中，之后靠 release 结束
    void begin_hold(std::size_t k);
    double hold_margin_for(std::size_t k) const;   // scrPlayer.cs:157
    // scrPlayer.cs:637-697：按 target 顺序处理本次 Down/Up，返回 handled 的 target 位。
    //   handle_all=false（Down）命中第一个「该键有效且有事件」的 target 即停；ignore 由它决定。
    std::uint8_t input_event_targets(double t_sec, bool down, std::uint8_t key_targets, bool* ignore) const;
    bool multipress_geometry(std::size_t k) const; // scrPlanet.cs:1312-1372
    double angle_moved_deg(std::size_t i) const;   // scrMisc.cs:434-438 GetAngleMoved（度）
    void check_post_hold_fail(double t_sec);       // scrPlayer.cs:466-488
    void enter_freeroam_if_needed(std::size_t floor, double t_sec);

    double countdown_control_sec() const;
    const Chart* chart_ = nullptr;
    Settings set_{};
    State state_ = State::kNone;
    Stats stats_{};
    std::size_t next_tile_ = 0;
    int checkpoint_ = 0;
    int cp_floor_ = 0;
    double cp_start_sec_ = 0.0;
    bool cp_entered_ = false;
    float cp_vol_scale_ = 1.0f;
    double song_sec_ = 0.0;
    double countdown_sec_ = 0.0;
    double bpm0_ = 100.0;
    int countdown_ticks_ = 4;
    double overload_ = 0.0;          // scrFailBar.overloadCounter
    double mp_counter_ = 0.0;        // scrFailBar.multipressCounter
    double mp_reset_ = 0.0;          // scrFailBar.multipressCooldownResetCounter
    int consec_mp_ = 0;              // scrPlayer.consecMultipressCounter
    double fail_timer_ = 0.0;
    double fail_t_sec_ = 0.0;
    bool fail_was_hold_ = false;
    std::size_t fail_tile_ = 0;
    double won_timer_ = 0.0;
    double last_hit_sec_ = -1.0;
    bool paused_ = false;
    // Hold 状态（scrPlayer.UpdateHoldBehavior）
    bool hold_active_ = false;
    std::size_t hold_tile_ = 0;
    double hold_entry_sec_ = 0.0;
    double hold_dur_sec_ = 0.0;
    double lock_left_ = 0.0;         // LockInput：0.4 s / pitch
    int taps_on_floor_ = 0;
    double multitap_flash_sec_ = -1e9;
    std::size_t multitap_flash_tile_ = 0;
    // key limiter 的 0.5 s 窗口（scrPlayer.cs:929-990）：按**键**去重，不是按键次数
    std::vector<std::pair<int, double>> down_keys_;   // (vk, 按下时刻)
    int over_counter_ = 0;           // scrPlayer.keyLimiterOverCounter（被限速的键数，等下一次 Hit 消费）
    // multipress 两档（scrPlanet.cs:1268-1270 / :827-853）
    bool mp_has_first_ = false;      // controller.multipressAndHasPressedFirstPress
    bool mp_penalty_ = false;        // controller.multipressPenalty（landing 那块砖的几何）
    std::size_t mp_floor_ = 0;       // 上面那个 geometry 的砖号
    double avg_frame_sec_ = 1.0 / 60.0;   // controller.averageFrameTime（tick 的滑动平均）
    const char* fail_reason_ = "";
    // 6.758: FreeRoam 运行态
    bool fr_active_ = false;
    bool fr_exiting_ = false;
    int fr_region_idx_ = -1;
    int fr_gx_ = 0;
    int fr_gy_ = 0;
    bool fr_cw_ = true;
    bool fr_swirl_flipped_ = false;
    int fr_step_count_ = 0;
    double fr_x_ = 0.0;
    double fr_y_ = 0.0;
    double fr_exit_from_x_ = 0.0;
    double fr_exit_from_y_ = 0.0;
    double fr_anchor_t_ = 0.0;
    double fr_anchor_deg_ = 0.0;
};

}   // namespace ho::flow
