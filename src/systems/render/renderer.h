// systems/render/renderer.h — 渲染器总接口（3 个 TU 共享的类声明与常量）。
#pragma once

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <cstdint>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>
#include <atomic>
#include "draw_order.h"
#include "filter_order.h"
#include <functional>
#include <thread>
#include <mutex>
#include <condition_variable>

#include "systems/camera/camera.h"
#include "systems/track/chart.h"
#include "systems/post/vfx.h"
#include "systems/planet/planet.h"
#include "systems/input/keyviewer.h"
#include "systems/input/keymap.h"

// 6.561：AutoPlayState / eval_autoplay 归行星系统，见 systems\planet\planet.h

// 6.677 逐趟 GPU 计时槽位：顺序 = 命令列表里的录制顺序，段时长 = 相邻两点相减。
//   [Prof] 原有的 wait/build/upload/record/submit 是 **CPU 侧**五段，框不住「滤镜链占 72%、
//   bloom 占 18%」这类结论（当前状态.md 的瓶颈表当初只能靠 NOFILTER/NOBLOOM 开关反推）。
//   这里在命令队列自己的时间轴上取点，每趟的真实 GPU 时长才有出处。
//
// 6.682：逐趟槽位不是"随便给 10 个"，而是**按链表的物理上限取**——一条链最多把
//   kPostSeqDefs 每支各放一趟（顺序链按 id 去重），所以 kGpuSeqMax 只要 ≥ 该表条目数就不可能截断；
//   render_post.inl 里有 static_assert 盯着两者的大小关系，加滤镜时它先炸，不会静默丢趟。
inline constexpr unsigned kGpuSeqMax = 104;

enum GpuSeg : unsigned {
    GS_START = 0,        // 帧开始（cmd->Reset 之后、任何绘制之前）
    GS_SCENE_END,        // 世界 / 砖块 / 装饰录完
    GS_POST_BEGIN,       // 后处理入口（need_post=false 时与 GS_POST_END 相邻）
    GS_BLOOM_BEGIN,      // 泛光亮部趟之前
    GS_BLOOM_END,        // 泛光乒乓链之后
    GS_POST_END,         // 后处理全部录完（含末段上屏）
    GS_HUD_END,          // HUD / 抓帧拷贝之后、cmd->Close 之前
    // 6.682 逐趟：顺序链第 i 趟开头的打点（i = 0..kGpuSeqMax-1）。
    //   "post 5.5 ms / 5 趟 = 每趟 1.1 ms"没有分辨率——每趟带的是不同滤镜（100 抽头模糊和一次灰度
    //   不是一个价）。有了这些点，report 直接给"第 i 趟 id=? 多少 ms"，优化前后能指名道姓。
    GS_SEQ0,
    GS_COUNT = GS_SEQ0 + kGpuSeqMax
};

struct HudStats {
    double fps = 0.0;
    double fps_avg = 0.0;
    double fps_1p_low = 0.0;
    double frame_ms = 0.0;
    double fps_limit = 0.0;   // 0 = 不限帧；>0 时显示在 FPS 行（来自 SetFrameRate 事件或 HYPERORBIT_MAXFPS）
    double cpu_pct = -1.0;    // <0 = N/A
    double gpu_pct = -1.0;    // <0 = N/A
    double vram_mb = -1.0;    // <0 = N/A
    double ram_mb = -1.0;     // <0 = N/A
    double ram_pct = -1.0;    // <0 = N/A
    size_t cur_tile = 0;
    size_t total_tiles = 0;
    double tbpm = 0.0;
    double cbpm = 0.0;
    double progress_pct = 0.0;
    double time_sec = 0.0;
    double wall_time_sec = -1.0;  // 6.729：真实 Unity Time.time 墙钟相位（<0 表示离线确定性模式，回落 time_sec）
    double eff_wall_sec() const { return (wall_time_sec >= 0.0) ? wall_time_sec : time_sec; }
    double total_sec = 0.0;
    bool cam_locked = false;
    bool cam_free = false;
    bool cam_fit = false;      // 整谱俯视（Z）开着：构图由 bbox 决定，不是谱面运镜
    bool vsync = false;
    bool hitsound = true;
    bool paused = false;
    bool show_hud = true;
    // 跳转计数器（AudioEngine::seek_epoch）。变了 = 这一帧是玩家跳出来的，不算判定；
    // 没变 = 哪怕一帧跨了 166 块（10fps × 100000BPM），也是真过去了，要照实判。
    uint64_t seek_epoch = 0;
    const AutoPlayKeyViewer* kv = nullptr;
    bool skip_scene_render = false;
    float volume_tracker = 1.0f;
    // 谱面 SetFrameRate 事件当前生效值（0 = 无事件）。>0 时渲染端要在「没走后处理」的帧上
    // 把场景原样存一份快照（frozen_rt_），冻结帧才能把上一帧画面拷回后备缓冲（T18）。
    double fps_event_cap = 0.0;
    bool fps_event_active = false;
    uint32_t fps_event_gen = 0;
    // ---- 6.660 流程系统快照（--play 才填；默认 false/0 ⇒ 自动播放路径逐字节不变）----
    bool flow_play = false;        // true = 玩家模式：弹字由按键命中驱动，不再越砖自动弹
    int flow_state = 0;            // ho::flow::State（0 None … 7 Won）
    int flow_combo = 0;
    int flow_max_combo = 0;
    int flow_deaths = 0;
    double flow_pct = 0.0;         // percentComplete 0..1
    double flow_acc = 0.0;         // percentAcc 0..1（可 >1 的 1e-4 修正，显示前夹到 1）
    double flow_xacc = 0.0;        // percentXAcc 0..1
    bool flow_all_pure = false;    // IsAllPurePerfect
    int flow_last_grade = 0;       // 0..4 顶部判定字（与 judge_grade_for 同一折叠）
    double flow_last_hit_sec = -1.0;
    std::uint64_t flow_margins[9] = {};
    double flow_fail_seconds = 0.0;
    double flow_fail_t_sec = 0.0;
    bool flow_fail_was_hold = false;
    bool flow_show_auto_status = false;
    bool flow_no_fail = false;
    int flow_taps_on_floor = 0;
    size_t flow_multitap_tile = 0;
    double flow_multitap_flash_sec = -1e9;
    bool flow_freeroam_active = false;
    bool flow_freeroam_exiting = false;
    int flow_freeroam_region = -1;
    int flow_freeroam_gx = 0;
    int flow_freeroam_gy = 0;
    double flow_freeroam_x = 0.0;
    double flow_freeroam_y = 0.0;
    bool flow_freeroam_swirl_flipped = false;
};

struct InstanceData {
    float x, y;
    float rot_rad;
    float half_w, half_h;
    float shape_type; // 0 = tile, 1 = planet, 2 = orbit ring, 3 = event icon, 4 = HUD panel, 5 = HUD glyph
    float corner_r;
    float in_rot_rad;
    float r, g, b, a;
    float br, bg, bb, ba;
    float uo_x, uo_y;   // 6.483: 逐砖 _UV2Offset（原版随机 uv 相位；无 sidecar 时用位置哈希）
};

class D3D12Renderer {
public:
    // render() 已按 Pass 拆成 8 段（src\renderer_parts\render.inl）；FrameCtx 承载跨段状态。
    struct FrameCtx;
    ~D3D12Renderer();

    bool init(HWND hwnd, int width, int height);
    void set_sync_tex(bool v) { sync_tex_ = v; }
    void shutdown();
    void resize(int width, int height);
    bool fullscreen() const { return fullscreen_; }
    bool toggle_fullscreen();
    bool set_fullscreen(bool enable);
    // SetInputEvent：键盘按下/抬起时派发当前生效的 input 事件 tag
    // state: 0 = Down（原版 InputEventState.Down），1 = Up
    // targets：本次真正 handled 的 InputEventTarget 位（systems/input/keymap.h 的 Target）；
    //   0 = 没有任何 target 命中 ⇒ 不派发。同帧多次调用按位 OR 合并（原版 lastHitFrame
    //   保证同帧同 target 只触发一次，scrPlayer.cs:679-682）。
    void input_event(int state, std::uint8_t targets = ho::input::kAllTargets) {
        if (targets == 0) return;
        pending_input_[state & 1] |= targets;
        pending_input_any_[state & 1] = true;
    }
    // 6.660：玩家模式下一次命中/记账（弹字与判定计数都从这条队列来，见 render_decos.inl）
    struct PlayerHit {
        std::size_t tile = 0;
        int margin = 0;      // 0..8
        double t_sec = 0.0;
    };
    void note_player_hit(std::size_t tile, int margin, double t_sec) {
        player_hits_.push_back({tile, margin, t_sec});
        // 6.737：同一条命中还要喂 SetConditionalEvents 的判定槽（下一帧 build_frame 里派发）
        cond_hits_.push_back({tile, margin, t_sec});
    }
    // F7：轨道动画（trackAnimation / trackDisappearAnimation：Fade / Grow / Assemble / Drop…）
    // 的实时开关。关掉后每块砖直接按"动画跑完的终态"绘制，只影响运行时，不改谱面数据。
    bool track_anim() const { return track_anim_on_; }
    bool toggle_track_anim() { track_anim_on_ = !track_anim_on_; return track_anim_on_; }
    void consume_cam_triggers(std::vector<CameraEvent>& out) {
        out.clear();
        if (!vfx_.pending_cam_triggers.empty())
            out.swap(vfx_.pending_cam_triggers);
    }
    // 6.739：tag 重放的 PlaySound —— 把"要播哪条源事件"按序交给音频层（main 每帧抽干）
    void collect_manual_sounds(std::vector<int32_t>& out) {
        while (vfx_.settled_sound_idx < vfx_.manual_sounds.size())
            out.push_back(vfx_.manual_sounds[vfx_.settled_sound_idx++].src);
    }
    bool dyn_fps_state(bool& enabled, double& fps, uint32_t& gen) const {
        if (!vfx_.has_dyn_fps) return false;
        enabled = vfx_.dyn_fps_en;
        fps = vfx_.dyn_fps_val;
        gen = vfx_.dyn_fps_gen;
        return true;
    }
    // 6.740：检查点序号推进（时间轴 Checkpoint 与 tag 重放共用）—— 抽干后由 main 交给 Flow
    int take_checkpoint_advance() {
        const int v = vfx_.checkpoint_advance;
        vfx_.checkpoint_advance = -1;
        return v;
    }
    void render(const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud,
                const CameraState* prev_cam = nullptr);
    bool render_and_capture(const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, const HudStats& hud,
                            std::vector<uint8_t>& out_rgba, const CameraState* prev_cam = nullptr);

    const char* adapter_name() const { return adapter_name_; }
    int width() const { return width_; }
    int height() const { return height_; }
    bool query_vram_mb(double& usage_mb, double& budget_mb) const;
    // 6.693：上一帧发射的砖实例数（--snap 汇总行用；不改任何渲染行为）
    size_t last_emit_tiles() const { return last_emit_tiles_; }

private:
    // ---- render() 的 8 个 Pass（实现见 renderer_parts\render.inl，顺序即调用顺序）----
    void build_frame(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud);
    void build_tiles(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud);
    void build_decos(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud);
    void build_hud_insts(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud);
    void build_upload(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud);
    void record_world(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud);
    void record_post(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud);
    void record_hud_present(FrameCtx& c, const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud);

    std::uint8_t pending_input_[2] = {0, 0};   // 待派发的 target 位（每帧消费）
    bool pending_input_any_[2] = {false, false};
    std::vector<PlayerHit> player_hits_;   // 6.660 玩家模式命中队列（build_decos 每帧抽干）
    std::vector<PlayerHit> cond_hits_;     // 6.737 条件事件判定槽队列（build_frame 每帧抽干）
    int prev_flow_state_ = 0;              // 6.737 上一帧 flow 状态（判 Fail / Checkpoint 跳变）
    bool track_anim_on_ = true;       // F7 切换：轨道动画实时开关（默认开）
    static constexpr UINT FRAME_COUNT = 3;
    // 实例容量：起步 262144，视口里砖更多时按需翻倍扩容（不设上限）
    static constexpr size_t MAX_INSTANCES = 262144;
    size_t inst_cap_ = MAX_INSTANCES;
    bool wcb_bench_done_ = false;
    size_t last_tile_need_ = 0;   // 上一帧实测需要多少实例（判断预算够不够，别被 est 骗）
    // 6.693：上一帧 build_tiles 真正发射的砖实例数。--snap 汇总行原来把这个位置打印的是
    //   `ap.cur_tile`（"拍到第几块砖"），标签却叫 tile= ⇒ 真实谱上看到 tile=0 会被误判成"零砖发射"。
    size_t last_emit_tiles_ = 0;
    bool ensure_inst_capacity(size_t need);
    bool ensure_tile_slots_capacity(size_t need);

    enum BuiltinSprite {
        BS_TWIRL = 0,     // 原版 sprIconSwirlRed（num < π）
        BS_SWIRL_BLUE,    // 原版 sprIconSwirlBlue（num ≥ π）
        BS_SWIRL_OUTLINE, // 原版 sprOutlineSwirl：白色剪影，垫在图标下面染黑当描边
        BS_SPEED_UP,
        BS_SPEED_DOWN,
        BS_THREE_PLANETS,
        BS_TWO_PLANETS,
        BS_CAMERA,
        BS_PAUSE,
        BS_PLANET,
        BS_PLANET_BODY,   // 原版 orb_fill：实心圆
        BS_PLANET_RING,   // 原版 white-ring：虚线轨道圈
        BS_TILE_TEX,      // 原版 tex_floorTileDefault（_TileTex：白色大理石裂纹贴图）
        BS_PERLIN,        // 原版 perlin.png：砖面大尺度明暗（_PerlinTex）
        BS_MIDSPIN,       // 原版 midspinWhite：中旋砖上的白色五边形标记
        BS_GLOW,          // 原版 topGlow/bottomGlow 用的方形柔光（bottomglow_E2.png，纯白软边）
        BS_GLOW_LW,       // 原版 light_white.png（128²、ppu50）：Neon 系 topGlow 的大光晕，Standard 也用它但缩小
        BS_CHECKPOINT,    // 原版 Checkpoint.png（存档点图标）
        BS_MULTITAP,      // 原版 Multitap.png
        BS_HOLD,          // 原版 Hold.png
        BS_TILE_UNLIT,    // 原版 tile_unlit.png（SetFloorIcon 的 Unlit 变体用不到，先占位）
        BS_CHECKPOINT_OUTLINE,  // 原版 outline_diamond.png：存档点菱形图标的描边剪影
        BS_TILE_CEMENT,   // 原版 tex_floorTileNone（非 Standard 风格的 _TileTex，实测均值 0.48 的水泥面）
        // 原版行星：PlanetRenderer.EnableDefaultFireAndIceColor → sprite = gc.tex_planetRed / tex_planetBlue，
        // planet-red/blue.png 是 1024×93 的 11 帧动画条，取第 0 帧 93×93 作静态本体（帧间差异极小，P2 再补动画）
        BS_PLANET_RED,
        BS_PLANET_BLUE,
        BS_PLANET_GLOW,   // 原版 PlanetRenderer.glow（glow.png：白心红晕，按行星色着色）
        BS_BG_SQUARE,     // 默认背景贴图 tutorial_tile.png（48×48 二值 alpha，平铺）
        BS_BG_TRIANGLE,   // 默认背景三角形网格 opt_tutorial_grayscale_f（tutorial_triangle.png）
        // 原版终点门（scrLevelMaker.cs:412/552 → isportal + Portal.EndOfLevel → SpawnPortalParticles）：
        //   animatedPortalPrefab = cap（灰白实心圆盘）+ glowSprite（紫光环）
        BS_PORTAL_CAP,    // 原版 tiles_portal_cap_slight_glow.png（177×176，不透明白盘，运行时 tint ×0.70）
        BS_PORTAL_GLOW,   // 原版 tiles_portal_circle_lit.png（84×84，白心 + 紫环）
        BS_HOLD_TEX,             // 原版 holdTex.png（50×200，HoldShader 丝带贴图）
        BS_HOLD_ARROW_SHORT,     // 原版 tile_hold_arrowshort.png
        BS_HOLD_ARROW_LONG,      // 原版 tile_hold_arrowlong.png
        BS_HOLD_RELEASE_SHORT,   // 原版 tile_hold_release_short.png
        BS_HOLD_RELEASE_LONG,    // 原版 tile_hold_release_long.png
        // AddObject-Planet 本体（原版 tex_planetWhite/Red/Blue/Gold：1024×93 横排 11 帧 × 93²，
        //   PlanetSprite.cs:84 `_Frame = unscaledTime*12 % 11`）。这里取第 0 帧单帧静态贴图。
        BS_OBJ_PLANET_W,  // planet-white 帧0：PlanetDecorationColorType.Custom 的本体
        BS_OBJ_PLANET_R,  // planet-red 帧0：DefaultRed
        BS_OBJ_PLANET_B,  // planet-blue 帧0：DefaultBlue
        BS_OBJ_PLANET_G,  // planet-gold 帧0：Gold
        // 6.506 Gems 轨道风格（TrackStyle.Gems）：原版 _isSprite=1，砖体是 1×1 游戏单位的整砖
        //   sprite，贴图 = gc.tex_gem（gem_floorMesh.png 511×512）。SRC: scrFloor.cs:1608-1613/1669-1670
        BS_GEM_TEX,
        BS_SPEED_UP_OUTLINE,
        BS_SPEED_DOWN_OUTLINE,
        BS_HOLD_ARROW_SHORT_OUTLINE,
        BS_HOLD_ARROW_LONG_OUTLINE,
        BS_HOLD_RELEASE_OUTLINE,
        BS_TWO_PLANETS_OUTLINE,
        BS_THREE_PLANETS_OUTLINE,
        BS_SPEED_UP_1,
        BS_SPEED_UP_1_OUTLINE,
        BS_SPEED_UP_GRAY,
        BS_SPEED_UP_DBL_0,
        BS_SPEED_UP_DBL_0_OUTLINE,
        BS_SPEED_UP_DBL_1,
        BS_SPEED_UP_DBL_1_OUTLINE,
        BS_SPEED_UP_DBL_GRAY,
        BS_SPEED_DOWN_1,
        BS_SPEED_DOWN_1_OUTLINE,
        BS_SPEED_DOWN_GRAY,
        BS_SPEED_DOWN_DBL_0,
        BS_SPEED_DOWN_DBL_0_OUTLINE,
        BS_SPEED_DOWN_DBL_1,
        BS_SPEED_DOWN_DBL_1_OUTLINE,
        BS_SPEED_DOWN_DBL_GRAY,
        BS_PORTAL_PARTICLE,
        // 6.639：原版行星 Core/Sparks 粒子用的 Default-Particle 贴图（64² 白色径向软点，
        //   从 resources.assets 的 Material「Default-Particle」取出；着色器是
        //   Legacy Shaders/Particles/Alpha Blended Premultiply）
        BS_PLANET_PARTICLE,
        BS_PETAL_1,
        BS_PETAL_2,
        BS_PETAL_3,
        BS_COUNT
    };

    // 全谱概览层：极端缩出时用整谱烘焙的世界空间贴图，代替逐砖绘制
    static constexpr UINT OVERVIEW_MAX_PIXELS = 12u * 1024u * 1024u;  // 纹理像素总量上限
    static constexpr UINT OVERVIEW_MAX_DIM = 8192;
    // 固定系统 SRV 槽位集中放在堆前段 [0 .. DYNAMIC_SRV_BASE - 1]，其后全部为动态无上限槽位（装饰贴图 + 文字纹理）
    static constexpr UINT OVERVIEW_SRV_SLOT = 2 + BS_COUNT;   // 连续占 OVERVIEW_LEVELS 个槽位
    static constexpr UINT OVERVIEW_LEVELS = 3;   // 概览层档位：0=最细（原始烘焙），逐级 2× 降采样
    // Blur_Movie 的低分辨率靶（post 的 t1）
    static constexpr UINT HALF_SRV_SLOT = OVERVIEW_SRV_SLOT + OVERVIEW_LEVELS;
    // CameraFilterPack_Noise_TV_3 用的噪点贴图（原版 Resources/CameraFilterPack_TV_Noise3，256×256）
    static constexpr UINT NOISE_SRV_SLOT = HALF_SRV_SLOT + 1;
    // VideoBloom 的 352×198 降采样亮部靶（post 的 t3）
    static constexpr UINT BLOOM_SRV_SLOT = NOISE_SRV_SLOT + 1;
    // 6.89：背景装饰（depth>=0）单渲一层，post 的 t4
    static constexpr UINT BG_SRV_SLOT = BLOOM_SRV_SLOT + 1;
    // 6.176：两段后处理的中间靶，post 的 t5
    static constexpr UINT POST_SRV_SLOT = BG_SRV_SLOT + 1;
    // 可编程混合模式（Overlay / SoftLight / Difference）的当前靶读回拷贝（SpriteBlendPS 的 t1）
    static constexpr UINT GRAB_SRV_SLOT = POST_SRV_SLOT + 1;
    // SpriteMask 裁剪靶（R8_UNORM，SpriteBlendPS 的 t2）
    static constexpr UINT MASK_SRV_SLOT = GRAB_SRV_SLOT + 1;
    // 6.362：CameraFilterPackLegacy_Blizzard 的雪花贴图（post 的 t6）
    static constexpr UINT SNOW_SRV_SLOT = MASK_SRV_SLOT + 1;
    // 6.364：CameraFilterPackLegacy_Atmosphere_Rain 的雨贴图（post 的 t7）
    static constexpr UINT RAIN_SRV_SLOT = SNOW_SRV_SLOT + 1;
    // 6.370：CameraFilterPackLegacy_Noise_TV（Static）的雪花贴图（post 的 t8）
    static constexpr UINT STATIC_NOISE_SRV_SLOT = RAIN_SRV_SLOT + 1;
    // 6.372：CameraFilterPackLegacy_Real_VHS 的两张胶片贴图（post 的 t9 / t10）
    static constexpr UINT VHS1_SRV_SLOT = STATIC_NOISE_SRV_SLOT + 1;
    static constexpr UINT VHS2_SRV_SLOT = VHS1_SRV_SLOT + 1;
    static constexpr UINT FLY_SRV_SLOT = VHS2_SRV_SLOT + 1;   // 6.447：Fly_Vision 的偏移图（t11）
    // 路径2 上游工作靶乒乓对（t12/t13）
    static constexpr UINT WORK1_SRV_SLOT = FLY_SRV_SLOT + 1;
    static constexpr UINT WORK2_SRV_SLOT = WORK1_SRV_SLOT + 1;
    static constexpr UINT BG_VIDEO_SRV_SLOT = WORK2_SRV_SLOT + 1;
    static constexpr UINT GEN_TEX_SRV_BASE = BG_VIDEO_SRV_SLOT + 1;
    static constexpr UINT GEN_TEX_COUNT = 13;
    // 6.532：VideoBloom 三级合流 + 模糊乒乓链（t27..t30）
    static constexpr UINT BLOOM_MED_SRV_SLOT = GEN_TEX_SRV_BASE + GEN_TEX_COUNT;   // t27 = B
    static constexpr UINT BLOOM_LRG_SRV_SLOT = BLOOM_MED_SRV_SLOT + 1;             // t28 = D
    static constexpr UINT BLOOM_PING_SRV_SLOT = BLOOM_LRG_SRV_SLOT + 1;            // t29 = P/Q 乒乓 A
    static constexpr UINT BLOOM_PONG_SRV_SLOT = BLOOM_PING_SRV_SLOT + 1;           // t30 = P/Q 乒乓 B
    static constexpr UINT BLOOM_CHAIN_SRV_EXTRA = 4;
    static constexpr UINT HUD_FONT_SRV_SLOT = BLOOM_PONG_SRV_SLOT + 1;             // t7 (via floor root_sig_ param 8) = HUD Lucida Console 图集
    // 6.686：Blur_Movie 的"降采样源"（post 的 t31）—— 先 op16 把链上源写到这张半靶，
    //   再让 movie 支读它做 100 tap（tap 在源图上相邻，采样带宽才真的降到 1/4）。
    static constexpr UINT HALF2_SRV_SLOT = HUD_FONT_SRV_SLOT + 1;                  // t31
    static constexpr UINT MB_VEL_SRV_SLOT = HALF2_SRV_SLOT + 1;                    // t32 = CameraMotionBlur 242x137 膨胀速度图 (R32G32_FLOAT)
    static constexpr UINT NOISE2_SRV_SLOT = MB_VEL_SRV_SLOT + 1;                    // 6.752：Noise_TV_2 噪点贴图（post 的 t33）
    static constexpr UINT DYNAMIC_SRV_BASE = NOISE2_SRV_SLOT + 1;                  // 装饰贴图与文字纹理动态区起点
    static constexpr UINT SRV_HEAP_INIT_SIZE = DYNAMIC_SRV_BASE + 2048;            // 初始 SRV 堆大小，不足时翻倍扩容（无上限）
    // 判定弹字独立实例缓冲（不跟砖块抢）：起步 262144 个实例，弹字更多时按需扩容（无上限）
    static constexpr size_t POPUP_MAX = 262144;

    bool create_pipeline();
    bool create_post_pipeline();
    bool create_sprite_pipeline();
    bool create_instance_upload_buffer();
    bool create_popup_upload_buffer();
    bool ensure_popup_capacity(size_t need);
    bool create_scene_rt();
    bool ensure_readback_buf();
    void create_rtvs();
    void wait_for_gpu();
    // 6.680：查进程显存占用/预算（IDXGIAdapter3::QueryVideoMemoryInfo，LOCAL 段）。
    //   帧时门禁看不见贴图/RT 膨胀，资源侧必须有这一路读数。
    void sample_device_mem(struct FrameProf& prof);
    struct GpuTexture {
        ID3D12Resource* res = nullptr;
        UINT orig_w = 0;
        UINT orig_h = 0;
        UINT srv_slot = 0;
        bool tried = false;
        uint64_t last_used_frame = 0;
    };
    // gen_mips=true 时按 2×2 盒式生成完整 mip 链（原版 Unity 贴图默认开 mipmap；
    // 砖面 2048² 贴在 163 px 的砖上缩到 1/125，没有 mip 就必然走样成噪点）。
    bool load_png_to_gpu(const std::wstring& wpath, UINT srv_slot, UINT frame_idx, GpuTexture& out,
                         bool gen_mips = false);
    bool load_dds_rgba_mips_to_gpu(const std::wstring& wpath, UINT srv_slot, UINT frame_idx, GpuTexture& out);
    void ensure_builtin_sprites(UINT frame_idx);
    int ensure_deco_texture(const Chart& chart, int32_t image_id, UINT frame_idx, int& budget);
    // ChangeTrack 的 trackTexture：按 chart.track_textures 下标取 GPU 纹理（0-based）
    int ensure_track_texture(const Chart& chart, int32_t tex_id, UINT frame_idx, int& budget);
    void ensure_overview(const Chart& chart);
    // 远景 LOD 用的块均色缓存（块 = 2^8 块砖，超块 = 2^12 块砖）
    void ensure_block_avgs(const Chart& chart);
    void release_overview();

    // 全谱概览层状态
    ID3D12Resource* overview_tex_[OVERVIEW_LEVELS] = {};
    UINT ov_level_ = 0;            // 本帧选用的概览档位
    double ov_l0_world_per_texel_ = 1.0;   // 0 档一个 texel 覆盖的世界长度
    bool overview_tried_ = false;
    bool overview_ready_ = false;
    bool overview_wanted_ = false;
    bool ov_full_alpha_ = true;
    bool ov_clamped_ = false;   // 当前视口超出默认视角（逐砖只画默认视角那块，外面交给概览层）
    const Chart* overview_chart_ = nullptr;
    double ov_cx_ = 0.0, ov_cy_ = 0.0;
    double ov_half_w_ = 0.0, ov_half_h_ = 0.0;
    UINT ov_resx_ = 0, ov_resy_ = 0;

    ID3D12Device* device_ = nullptr;
    IDXGIAdapter3* adapter3_ = nullptr;   // 6.680 显存读数用（QueryVideoMemoryInfo）
    ID3D12CommandQueue* queue_ = nullptr;
    IDXGISwapChain3* swapchain_ = nullptr;
    ID3D12DescriptorHeap* rtv_heap_ = nullptr;
    ID3D12DescriptorHeap* srv_heap_ = nullptr;
    UINT rtv_inc_ = 0;
    UINT srv_inc_ = 0;
    ID3D12Resource* backbuffers_[FRAME_COUNT]{};
    // 场景靶格式：原版相机 target 是 ARGBHalf。实测（台账 6.64）我们的场景从不超过 1.0，
    // 换 HDR 对 84.0/84.3/78/80.9/82 的数值几乎无变化（23.28→23.65 等），故默认仍 8-bit；
    // HYPERORBIT_SCENEHDR=1 可切到 R16G16B16A16_FLOAT 做实验。
    DXGI_FORMAT scene_format_ = DXGI_FORMAT_R8G8B8A8_UNORM;
    ID3D12Resource* scene_rt_ = nullptr;
    ID3D12Resource* feedback_rt_ = nullptr;
    // 原版 CameraFilterPack_Blur_Movie 在 1/FastFilter 分辨率上做 pass（IL: RenderTexture.GetTemporary(w/ff,h/ff)）
    ID3D12Resource* half_rt_ = nullptr;
    bool half_in_srv_ = false;
    // 6.686：Blur_Movie 的半分辨率"源"靶（半靶的降采样副本），RTV 槽 FRAME_COUNT+12
    ID3D12Resource* half2_rt_ = nullptr;
    bool half2_in_srv_ = false;
    ID3D12Resource* mb_vel_rt_ = nullptr;   // 242x137 R32G32_FLOAT (RTV slot FRAME_COUNT+13, SRV MB_VEL_SRV_SLOT / t32)
    bool mb_vel_in_srv_ = false;
    // VideoBloom 的亮部靶（≈352×198），两 pass：bright-pass 写它、合成 pass 读它
    ID3D12Resource* bloom_rt_ = nullptr;
    UINT bloom_tw_ = 0, bloom_th_ = 0;
    bool bloom_in_srv_ = false;
    // 6.532：VideoBloom 多级合流 + 模糊乒乓链（全部 R16G16B16A16_FLOAT）
    //   bloom_med_rt_ = B（MediumBloom，w×h）、bloom_lrg_rt_ = D（LargeBloom，w×h，
    //   LargeAmount=0 时 dormant）、bloom_ping_rt_/bloom_pong_rt_ = P/Q。
    //   6.539：P/Q 按半分辨率建（W/2 × H/2）——泛光本身低通模糊，半分辨率双线性合流
    //   视觉不可察，采样量降到 1/4；合流在 AddBloom 用 SampleLevel 双线性，靶尺寸与 UV 无关。
    ID3D12Resource* bloom_med_rt_ = nullptr;
    ID3D12Resource* bloom_lrg_rt_ = nullptr;
    ID3D12Resource* bloom_ping_rt_ = nullptr;
    ID3D12Resource* bloom_pong_rt_ = nullptr;
    UINT bloom_pw_ = 0, bloom_ph_ = 0;   // P/Q 乒乓靶尺寸（半分辨率）
    // 四张 6.532 靶在 bloom 段内一起用，状态共享一个标志（段首转 RT，段尾转回 SRV）
    bool bloom_mid_in_srv_ = false;
    // 6.532：bloom 链 PSO（RTV 格式 R16G16B16A16_FLOAT；post_pso_ 是 UNORM，不能通用）
    ID3D12PipelineState* post_pso_half_ = nullptr;
    ID3D12PipelineState* post_bloom_blur_pso_ = nullptr;
    ID3D12PipelineState* post_bloom_bright_pso_ = nullptr;
    ID3D12PipelineState* post_bloom_combine_pso_ = nullptr;
    ID3D12PipelineState* post_mb_pso_ = nullptr;
    ID3D12PipelineState* post_single_pso_ = nullptr;
    // 6.687：Blur_Movie 专属 PSO（入口 PostMoviePS）
    ID3D12PipelineState* post_movie_pso_ = nullptr;
    ID3D12PipelineState* post_mb_vel_pso_ = nullptr;
    ID3D12PipelineState* post_blur_blurry_pso_ = nullptr;
    ID3D12PipelineState* post_blur_gauss_pso_ = nullptr;
    ID3D12PipelineState* post_blur_focus_pso_ = nullptr;
    ID3D12PipelineState* post_vhs_pso_ = nullptr;
    ID3D12PipelineState* post_fast_tail_pso_ = nullptr;
    // 6.89：背景装饰层（含背景色清屏）。bg_rt_ 是最终画面的底，scene_rt_ 只放前景，
    // 这样 bloom 的 bright-pass 取 scene_rt_ 时不带云层，post 里再按 alpha 合成回 bg。
    ID3D12Resource* bg_rt_ = nullptr;
    bool bg_in_srv_ = false;
    // 6.210：HOM 背景累积。原版 `Bgcamstatic.clearFlags = Depth`（只清深度不清颜色），
    // 背景层逐帧叠上去、永不擦除，Background Flash 黑罩再按 (1-a) 在背景层内擦掉一部分。
    // 我方按同一模型：HOM 开时 bg_rt_ 不 clear Color，上一帧内容留在里面继续叠。
    bool bg_valid_ = false;
    // 6.176：两段后处理的中间靶（R8G8B8A8_UNORM，全屏）。第一段写它，第二段读它 + bloom。
    ID3D12Resource* post_rt_ = nullptr;
    // 路径2 上游工作靶乒乓对（全屏 R8G8B8A8_UNORM）。B/C 组 Blit 链：读 W1 写 W2，交换。
    ID3D12Resource* w1_rt_ = nullptr;
    ID3D12Resource* w2_rt_ = nullptr;
    bool w1_in_srv_ = false;
    bool w2_in_srv_ = false;
    ID3D12Resource* grab_rt_ = nullptr;
    ID3D12Resource* mask_rt_ = nullptr;
    bool post_in_srv_ = false;
    bool feedback_valid_ = false;
    // CameraMotionBlur 的上一帧相机（由 render() 传入，build_pc 读取）
    const CameraState* prev_cam_ = nullptr;
    // CameraMotionBlur velocity 必须用**实际渲染视图**（含 ShakeScreen/MoveCamera 的 cam_dx/dy），
    // 不能只用谱面相机状态；上一帧值在 render 末尾落盘。
    double mb_prev_x_ = 0.0, mb_prev_y_ = 0.0, mb_prev_rot_ = 0.0, mb_prev_size_ = 0.0;
    bool mb_prev_valid_ = false;
    uint32_t mb_prev_fps_gen_ = 0;
    double mb_prev_t_sec_ = -1e18;
    double mb_prev_shake_dx_ = 0.0, mb_prev_shake_dy_ = 0.0;
    double mb_prev_cam_dx_ = 0.0, mb_prev_cam_dy_ = 0.0;

    ID3D12CommandAllocator* allocators_[FRAME_COUNT]{};
    ID3D12GraphicsCommandList* cmd_ = nullptr;

    ID3D12RootSignature* root_sig_ = nullptr;    ID3D12PipelineState* pso_ = nullptr;
    ID3D12PipelineState* pso_far_ = nullptr;
    ID3D12PipelineState* pso_far_opaque_ = nullptr;
    ID3D12RootSignature* post_root_sig_ = nullptr;
    ID3D12PipelineState* post_pso_ = nullptr;
    ID3D12Resource* post_cb_upload_ = nullptr;
    uint8_t* post_cb_mapped_ = nullptr;
    size_t post_cb_cap_ = 0;
    bool ensure_post_cb_capacity(size_t need_slots);
    ID3D12RootSignature* sprite_root_sig_ = nullptr;
    ID3D12PipelineState* sprite_pso_alpha_ = nullptr;
    ID3D12PipelineState* sprite_pso_alpha_point_ = nullptr;
    ID3D12PipelineState* sprite_pso_add_ = nullptr;
    ID3D12PipelineState* sprite_pso_screen_ = nullptr;
    ID3D12PipelineState* sprite_pso_mul_ = nullptr;
    ID3D12PipelineState* sprite_pso_diff_ = nullptr;
    ID3D12RootSignature* sprite_blend_root_sig_ = nullptr;
    ID3D12PipelineState* sprite_pso_blend_ = nullptr;
    ID3D12PipelineState* sprite_pso_mask_write_ = nullptr;
    // ---- Hold 摆线丝带管线（ADOFAI/HoldShader）----
    struct HoldVertex {
        float x, y, u, v, alpha;
    };
    struct HoldDrawCmd {
        uint32_t vb_offset_verts;
        uint32_t vert_count;
        float completion;
        float angle_len;
        float r, g, b, a;
    };
    ID3D12RootSignature* hold_root_sig_ = nullptr;
    ID3D12PipelineState* hold_pso_ = nullptr;
    ID3D12Resource* hold_vb_upload_ = nullptr;
    uint8_t* hold_vb_mapped_ = nullptr;
    size_t hold_vb_cap_ = 0;
    std::vector<HoldVertex> hold_verts_;
    std::vector<HoldDrawCmd> hold_draws_;
    bool create_hold_pipeline();
    bool ensure_hold_vb_capacity(size_t need_bytes);
    // ---- 精灵实例化（批量绘制连续同槽位/同混合模式的精灵）----
    // EX4096 上 world_sprites_ 一帧两万多条（弹字），逐条 SetPipelineState + Draw 是 record
    // 段的主要成本。这里把“连续相同 (slot, blend)”的精灵合成一次 DrawInstanced，
    // 实例按原顺序写入，混合顺序不变 ⇒ 逐像素相同。HYPERORBIT_SPRBATCH=0 可回退旧路径。
    // 布局与 HLSL StructuredBuffer 的打包规则一致（按标量对齐，float4 tint 紧跟在 sin_v 后，共 40 字节）
    struct SpriteInst {
        float x, y, half_w, half_h, cos_v, sin_v;
        float r, g, b, a;
        float tile_x, tile_y, rel_to, pad;
        float uv_off_y;
        uint32_t tex_idx;
    };
    ID3D12RootSignature* sprite_i_root_sig_ = nullptr;
    ID3D12PipelineState* sprite_i_pso_alpha_ = nullptr;
    ID3D12PipelineState* sprite_i_pso_premul_ = nullptr;
    ID3D12PipelineState* sprite_i_pso_add_ = nullptr;
    ID3D12PipelineState* sprite_i_pso_screen_ = nullptr;
    ID3D12PipelineState* sprite_i_pso_mul_ = nullptr;
    ID3D12PipelineState* sprite_i_pso_diff_ = nullptr;
    ID3D12Resource* sprite_i_upload_ = nullptr;
    SpriteInst* sprite_i_mapped_ = nullptr;
    size_t sprite_i_cap_ = 0;
    ID3D12RootSignature* popup_root_sig_ = nullptr;
    ID3D12PipelineState* popup_pso_ = nullptr;
    ID3D12Resource* popup_pos_upload_ = nullptr;
    float* popup_pos_mapped_ = nullptr;
    size_t popup_pos_cap_ = 0;
    bool ensure_popup_pos_capacity(size_t need);
    ID3D12Resource* popup_xy_ring_ = nullptr;
    float* popup_xy_ring_mapped_ = nullptr;
    size_t popup_xy_ring_cap_ = 0;
    bool ensure_popup_xy_ring_capacity(size_t need_alive);
    ID3D12Resource* tex_trim_buf_ = nullptr;
    float* tex_trim_mapped_ = nullptr;
    UINT tex_trim_cap_ = 0;
    void set_tex_trim(UINT srv_slot, float u0, float v0, float u1, float v1);
    bool sprite_i_ready_ = false;
    bool sprite_batch_off_ = false;
    bool create_sprite_inst_pipeline();
    bool ensure_sprite_inst_capacity(size_t need);
    ID3D12Resource* inst_upload_ = nullptr;
    uint8_t* inst_mapped_ = nullptr;
    // ---- 常驻砖实例缓存（只用于远景砖海：no icons / no color wave / no vfx / 无投影）----
    // 砖的实例数据与世界坐标、缩放无关，是纯粹的谱面静态量，没必要每帧推 23MB 过 PCIe。
    // 每块砖固定槽位 = 砖下标，第一次进视口时上传一次；每帧只传"槽位表"（4B/条）。
    bool ensure_tile_cache(size_t n_tiles);
    void release_tile_cache();
    bool ensure_quad_ib();
    bool ensure_identity_slots(size_t cap);
    ID3D12Resource* tile_cache_vram_ = nullptr;   // DEFAULT 堆：n_tiles 条 InstanceData
    size_t tile_cache_n_ = 0;
    bool tile_cache_ready_ = false;
    ID3D12Resource* tile_slots_up_ = nullptr;     // UPLOAD：每帧槽位表（FRAME_COUNT 切片）
    uint32_t* tile_slots_mapped_ = nullptr;
    size_t tile_slots_cap_ = 0;
    ID3D12Resource* ident_slots_ = nullptr;       // UPLOAD：恒等槽位表（0,1,2,...）
    uint32_t* ident_slots_mapped_ = nullptr;
    size_t ident_slots_cap_ = 0;
    ID3D12Resource* quad_ib_ = nullptr;           // 4 个 uint16 {0,1,2,3}
    ID3D12Resource* blk_stage_ = nullptr;         // UPLOAD：新砖块实例数据暂存
    uint8_t* blk_stage_mapped_ = nullptr;
    size_t blk_stage_cap_ = 0;
    std::vector<uint8_t> blk_up_;                 // 每 4096 砖 1 字节：0=未生成, 1=已上传, 2=同步排队, 3=异步排队
    size_t blk_up_chart_ = 0;                     // blk_up_ 对应的谱面砖数（换谱时重置）
    const Chart* blk_up_chart_ptr_ = nullptr;     // blk_up_ 对应的 Chart 指针（同砖数换谱时重置）
    // 后台异步预生成 4096 砖静态缓存块，消除镜头推进时新块同步生成脉冲
    struct TcReadyBlock {
        uint32_t block = 0;
        uint64_t gen = 0;
        uint32_t slot = UINT32_MAX;
        std::vector<InstanceData> data;
    };
    static constexpr size_t TC_ASYNC_SLOTS = 64;
    void tc_async_start(const Chart& chart, bool lut_color, bool hide_midspin, float tile_lift, size_t pulse_len);
    void tc_async_reset(bool stop_thread);
    void tc_async_worker();
    static void generate_tile_cache_block(const Chart& chart, size_t block_idx, bool lut_color,
                                          bool hide_midspin, float tile_lift, size_t pulse_len, InstanceData* dst);
    std::thread tc_async_thread_;
    std::mutex tc_async_mu_;
    std::condition_variable tc_async_cv_;
    std::condition_variable tc_async_done_cv_;
    bool tc_async_stop_ = false;
    bool tc_async_busy_ = false;
    uint64_t tc_async_gen_ = 0;
    const Chart* tc_async_chart_ = nullptr;
    bool tc_async_lut_ = false;
    bool tc_async_hide_midspin_ = false;
    float tc_async_tile_lift_ = 0.0f;
    size_t tc_async_pulse_len_ = 0;
    ID3D12Resource* tc_async_stage_ = nullptr;
    InstanceData* tc_async_stage_mapped_ = nullptr;
    uint64_t tc_async_slot_fence_[TC_ASYNC_SLOTS]{};
    uint8_t tc_async_slot_state_[TC_ASYNC_SLOTS]{};
    size_t tc_async_used_slots_ = 0;
    std::deque<uint32_t> tc_async_queue_;
    std::vector<TcReadyBlock> tc_async_ready_;
    std::vector<std::vector<InstanceData>> tc_async_pool_;
    std::vector<uint32_t> tc_view_b2_, tc_pref_b2_;
    struct TileCand { size_t lo, hi; float d2; bool inside; };
    std::vector<TileCand> tc_cands_;
    // 紧凑剔除数组（槽位表那一步只做剔除，用不着 72 字节的完整 Tile）：
    // x/y 保持 double 原值（逐位一致，剔除判定不会因精度改变），标志位压成 1 字节。
    bool ensure_compact_tiles(const Chart& chart);
    std::vector<double> tc_cx_, tc_cy_;
    std::vector<uint8_t> tc_flags_;
    std::vector<uint8_t> tc_blk_flags_;           // 每 256 砖块 1 字节：bit0=全可见, bit1=含中旋砖
    const void* tc_compact_ptr_ = nullptr;        // 这份紧凑数组对应的 tiles 数组
    size_t tc_compact_n_ = 0;
    // 诊断：把刚上传的某个大块从显存回读，和 CPU 暂存区逐字节对比
    std::vector<uint8_t> tc_verify_bytes_;
    size_t tc_verify_block_ = static_cast<size_t>(-1);
    bool tc_verify_done_ = false;
    int64_t boost_slot_prev_ = -1;                // 上一帧做过 1.25 高亮的砖（复位用）
    // 色波颜色表（Glow/Blink/Switch）：色波只取决于 seq = 砖下标 % pulseLength，
    // 而 pulseLength 很小（EX4096 = 50），所以整张颜色表每帧只有 P 个 float4。
    // 砖实例因此可以常驻显存、逐字节静态，颜色在顶点阶段查表补上。
    bool ensure_color_lut(size_t entries);        // entries = pulseLength
    ID3D12Resource* col_lut_up_ = nullptr;        // UPLOAD：FRAME_COUNT 切片
    float* col_lut_mapped_ = nullptr;
    size_t col_lut_cap_ = 0;                      // 每切片可容纳的 float4 条数
    bool tile_color_uniform_ = false;             // 全谱所有砖的 track_color 是否一致
    size_t tile_color_uniform_chart_ = 0;         // 该判断对应的谱面砖数（换谱重算）
    const void* tile_color_uniform_ptr_ = nullptr; // 该判断对应的 tiles 数组（换谱重算）
    uint32_t tile_uniform_color_ = 0;             // 一致时那个颜色（ABGR）
    size_t lut_len_ = 0;                          // 本帧色波表条数（0 = 不用表）
    bool scene_rt_cleared_ = false;
    bool scene_rt_valid_ = false;
    // SetFrameRate 冻结帧（T18）的逐字节快照靶：格式固定 R8G8B8A8_UNORM = 后备缓冲格式，
    // 只走 CopyResource（不采样，零像素偏差）。无后处理时场景直画后备缓冲，冻结帧没有
    // scene_rt_ 可复用，只能靠这张快照把上一帧画面拷回去（否则就是清屏色 = 闪黑屏）。
    ID3D12Resource* frozen_rt_ = nullptr;
    bool frozen_valid_ = false;
    bool frozen_in_src_ = false;   // frozen_rt_ 当前是否在 COPY_SOURCE 态
    double last_event_cap_ = 0.0;  // 上一帧的 SetFrameRate 事件值：变了就作废两种快照
    bool last_event_active_ = false;
    uint32_t last_event_gen_ = 0;
    VfxPostScalars cached_scene_vfx_{};
    UINT cur_frame_idx_ = 0;
    void retire_upload(ID3D12Resource*& res);
    ID3D12Resource* readback_buf_ = nullptr;
    UINT64 readback_size_ = 0;
    UINT readback_row_pitch_ = 0;
    // 6.254 调试：bloom_rt_ 的 CPU 回读（HYPERORBIT_DUMPBLOOM=1 时落 temp\bloom_rt.ppm）
    ID3D12Resource* bloom_readback_ = nullptr;
    UINT bloom_rb_pitch_ = 0;
    UINT bloom_rb_w_ = 0;
    UINT bloom_rb_h_ = 0;
    bool ensure_bloom_readback();
    std::vector<uint8_t>* capture_dst_ = nullptr;

    struct BuiltinSpriteDraw {
        int slot;
        float x, y, half_w, half_h, rot_rad, r, g, b, a;
        uint8_t blend_mode;
        float tile_u = 1.0f;
        float uv_off_x = 0.0f;
    };
    GpuTexture builtin_sprites_[BS_COUNT]{};
    GpuTexture noise_tex_;   // Noise_TV_3 的噪点贴图（NOISE_SRV_SLOT）
    GpuTexture noise2_tex_;  // 6.752：Noise_TV_2 的噪点贴图（NOISE2_SRV_SLOT，post 的 t33）
    GpuTexture snow_tex_;    // 6.362：Blizzard 的雪花贴图（SNOW_SRV_SLOT，post 的 t6）
    GpuTexture rain_tex_;    // 6.364：Rain 的雨贴图（RAIN_SRV_SLOT，post 的 t7）
    GpuTexture static_noise_tex_;   // 6.370：Static(Noise_TV) 的雪花贴图（STATIC_NOISE_SRV_SLOT，post 的 t8）
    GpuTexture vhs1_tex_;    // 6.372：Real_VHS 的胶片格贴图 1（VHS1_SRV_SLOT，post 的 t9）
    GpuTexture vhs2_tex_;    // 6.372：Real_VHS 的胶片格贴图 2（VHS2_SRV_SLOT，post 的 t10）
    GpuTexture fly_tex_;     // 6.447：Fly_Vision 的 CameraFilterPack_Fly_VisionFX（FLY_SRV_SLOT，post 的 t11）
    GpuTexture gen_tex_[GEN_TEX_COUNT]{}; // 批量 Group B 滤镜贴图（GEN_TEX_SRV_BASE..+11，post 的 t14[0..11]）
    bool builtin_sprites_loaded_ = false;
    std::vector<BuiltinSpriteDraw> world_sprites_;    std::vector<BuiltinSpriteDraw> overlay_sprites_;   // 行星本体：画在拖尾之上
    // 6.639：行星粒子（Core/Sparks）。原版 Core/Sparks 的 sortingOrder 与本体同为 0，
    //   按 renderer 注册顺序画在本体之上 ⇒ 用一份"最后画"的列表，避开 overlay 的贴图槽排序。
    std::vector<BuiltinSpriteDraw> planet_fx_sprites_;
    struct DepthSpriteDraw {
        BuiltinSpriteDraw d;
        int32_t depth = 0;
        int32_t seq = 0;
        uint8_t rel_to = 0;
    };
    std::vector<DepthSpriteDraw> bg_text_draws_;
    std::vector<DepthSpriteDraw> fg_text_draws_;
    // ---- 绘制顺序管理器（draw_order.h）----
    // 砖实例流按原版 sortingOrder 单调递增发射；需要"插进砖流"的 sprite 不再 push 进
    // world_sprites_（那样永远压在所有砖之上），而是带 order 进 layer_sprites_，绘制时
    // 按 order 二分找插入点，与实例流交替下发。
    struct KeyedSprite { int order; BuiltinSpriteDraw d; };
    std::vector<KeyedSprite> layer_sprites_;
    // 与 instances_ 下标对齐：每条砖实例的原版 sortingOrder（仅顺序发射路径维护）
    std::vector<int> inst_order_;
    // 本帧砖实例流是否带 sortingOrder；false 时飘层退回 world_sprites_（旧行为）
    bool order_stream_ok_ = false;
    // 远景 LOD（块级合并）：每个块/中块/超块的砖均色与砖数，按谱面缓存一次（见 ensure_block_avgs）
    //   块 = 256 砖、中块 = 16 块 = 4096 砖、超块 = 4096 块 = 1,048,576 砖
    std::vector<uint32_t> blk_avg_, blk2_avg_, blk16_avg_;
    std::vector<uint32_t> blk_cnt_, blk2_cnt_, blk16_cnt_;
    std::vector<Chart::TileBlock> blk16_box_;   // 中块包围盒（16 个 block bbox 求并）
    const Chart* blk_avg_chart_ = nullptr;
    size_t blk_avg_n_ = 0;
    // 弹字构建的中间结果（复用容量）：阶段 1 串行解析纹理，阶段 2 并行算几何。
    struct PopupPre { int slot; UINT tw, th; float sz_show, alpha; int g; int rpx; };
    std::vector<PopupPre> popup_pre_;
    // 事件图标：按“所属砖块在实例流里的位置”穿插绘制，pos 之后的砖块会盖住它
    std::vector<std::pair<size_t, BuiltinSpriteDraw>> icon_draws_;
    // 每块砖的 isCCW（原版 scnGame L1116/L1143：flag14 初始 false，每个 Twirl 事件翻转一次，
    // 然后 floor.isCCW = flag14）。图标镜像、红/蓝选择、图标角都靠它。
    // 原版 isCCW：Twirl 事件的运行奇偶位。只存 Twirl 砖的下标（稀疏），查奇偶用二分，
    // 避免在 6709 万块的谱面上每帧建一张全量表。
    std::vector<uint32_t> twirl_idx_;
    std::vector<uint32_t> hold_tile_idx_;
    const Chart* twirl_chart_ = nullptr;
    size_t twirl_n_ = 0;
    uint64_t twirl_sig_ = 0;
    std::vector<GpuTexture> deco_textures_;
    std::vector<std::pair<uint32_t, uint32_t>> deco_img_dims_;
    std::vector<GpuTexture> track_textures_;
    enum class DecoDecodeState : uint8_t { Idle = 0, Queued, Decoding, Ready, Failed, Uploaded };
    struct DecodedImage {
        UINT orig_w = 0;
        UINT orig_h = 0;
        UINT gpu_w = 0;
        UINT gpu_h = 0;
        std::vector<uint8_t> rgba;
        std::vector<std::vector<uint8_t>> mips;
        size_t total_bytes = 0;
        DecoDecodeState state = DecoDecodeState::Idle;
        bool prioritized = false;
        float trim[4] = {0.0f, 0.0f, 1.0f, 1.0f};
        bool has_trim = false;
        ID3D12Resource* gpu_res = nullptr;
        ID3D12Resource* up_buf = nullptr;
        std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> fps;
        UINT mip_count = 0;
    };
    struct DecoPreloader {
        std::vector<DecodedImage> items;
        std::deque<int32_t> high_q;
        std::deque<int32_t> low_q;
        std::vector<int32_t> ready_order;
        size_t ready_head = 0;
        size_t ready_bytes = 0;
        size_t ready_count = 0;
        std::string chart_dir;
        std::vector<std::string> image_names;
        std::vector<std::thread> workers;
        std::mutex mu;
        std::condition_variable cv_work;
        std::condition_variable cv_sync;
        bool stop = false;
    } deco_pre_;
    double frame_deco_up_ms_ = 0.0;
    bool sync_tex_ = false;
    void reset_chart_textures(const Chart& chart);
    void start_deco_preloader(const Chart& chart);
    void stop_deco_preloader();
    void deco_pre_worker();
    void pump_deco_uploads(const Chart& chart, UINT frame_idx, double budget_ms);
    bool upload_decoded_deco(int32_t image_id, UINT frame_idx, UINT orig_w, UINT orig_h,
                             UINT gpu_w, UINT gpu_h, const uint8_t* rgba,
                             const std::vector<std::vector<uint8_t>>* mips, GpuTexture& gt,
                             std::vector<D3D12_RESOURCE_BARRIER>* batch_barriers = nullptr,
                             const float* pre_trim = nullptr);
    bool upload_prepared_deco(int32_t image_id, UINT frame_idx, UINT orig_w, UINT orig_h,
                              UINT gpu_w, UINT gpu_h, ID3D12Resource* gpu_res, ID3D12Resource* up_buf,
                              const std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT>& fps, UINT mip_count,
                              GpuTexture& gt, std::vector<D3D12_RESOURCE_BARRIER>* batch_barriers = nullptr,
                              const float* pre_trim = nullptr);
    std::vector<D3D12_RESOURCE_BARRIER> deco_upload_barriers_;
    // 真字形文字纹理缓存（GDI 光栅化 UTF-16 → RGBA8）
    struct TextTex {
        std::wstring text;
        int px = 0;
        uint8_t font_id = 0;
        uint8_t align = 0;
        GpuTexture tex;
        UINT w = 0, h = 0;
        bool has_color = false;
        uint64_t last_used_frame = 0;
        uint64_t cache_key = 0;
    };
    std::vector<TextTex> text_textures_;
    std::unordered_map<uint64_t, int> text_tex_idx_;
    // 6.750：动态字号会让 key 持续变化；过期项保留空壳以复用 SRV 槽位，不能无限新增。
    std::vector<int> text_tex_free_;
    HDC text_gdi_dc_ = nullptr;
    std::unordered_map<uint64_t, HFONT> text_gdi_fonts_;
    std::unordered_map<uint64_t, uint64_t> text_gdi_font_last_;
    void collect_unused_text_resources();
    std::vector<uint8_t> text_rgba_scratch_;
    HBITMAP text_dib_ = nullptr;
    void* text_dib_bits_ = nullptr;
    int text_dib_w_ = 0;
    int text_dib_h_ = 0;
    void ensure_hud_font(UINT frame_idx);
    GpuTexture hud_font_tex_{};
    bool hud_font_loaded_ = false;
    bool hud_font_ready_ = false;
    float hud_font_cell_w_ = 10.0f;
    float hud_font_cell_h_ = 17.0f;
    static constexpr int kHudFontTiers = 5;
    struct HudFontTier {
        float cell_w = 10.0f;
        float cell_h = 17.0f;
        float uv[95][4]{};
    };
    HudFontTier hud_font_tiers_[kHudFontTiers]{};
    static constexpr UINT64 TEX_UP_RING_SIZE = 64ull * 1024ull * 1024ull;
    ID3D12Resource* tex_up_ring_ = nullptr;
    uint8_t* tex_up_mapped_ = nullptr;
    UINT64 tex_up_head_ = 0;
    UINT64 tex_up_tail_ = 0;
    UINT64 tex_up_frame_end_[FRAME_COUNT] = {};
    bool alloc_tex_ring(UINT64 size_bytes, UINT64& out_offset);
    static void compute_alpha_trim(const uint8_t* rgba, UINT w, UINT h, float out[4]) {
        if (!rgba || w < 64u || h < 64u) {
            out[0] = 0.0f; out[1] = 0.0f; out[2] = 1.0f; out[3] = 1.0f;
            return;
        }
        UINT min_x = w, min_y = h, max_x = 0, max_y = 0;
        bool any_vis = false;
        for (UINT y = 0; y < h; ++y) {
            const uint8_t* row = rgba + static_cast<size_t>(y) * w * 4;
            for (UINT x = 0; x < w; ++x) {
                if (row[x * 4 + 3] > 0) {
                    any_vis = true;
                    if (x < min_x) min_x = x;
                    if (x > max_x) max_x = x;
                    if (y < min_y) min_y = y;
                    if (y > max_y) max_y = y;
                }
            }
        }
        if (!any_vis) {
            out[0] = 0.0f; out[1] = 0.0f; out[2] = 0.0f; out[3] = 0.0f;
            return;
        }
        const UINT pad_px = std::max(16u, std::min(std::min(w, h) / 8u, 64u));
        const UINT px0 = (min_x > pad_px) ? (min_x - pad_px) : 0u;
        const UINT py0 = (min_y > pad_px) ? (min_y - pad_px) : 0u;
        const UINT px1 = std::min(w - 1u, max_x + pad_px);
        const UINT py1 = std::min(h - 1u, max_y + pad_px);
        const uint64_t trim_area = static_cast<uint64_t>(px1 - px0 + 1u) * (py1 - py0 + 1u);
        const uint64_t full_area = static_cast<uint64_t>(w) * h;
        if (trim_area * 4ull < full_area * 3ull) {
            const float fw = static_cast<float>(w);
            const float fh = static_cast<float>(h);
            out[0] = static_cast<float>(px0) / fw;
            out[1] = static_cast<float>(py0) / fh;
            out[2] = static_cast<float>(px1 + 1u) / fw;
            out[3] = static_cast<float>(py1 + 1u) / fh;
        } else {
            out[0] = 0.0f; out[1] = 0.0f; out[2] = 1.0f; out[3] = 1.0f;
        }
    }
    bool upload_rgba_texture(const uint8_t* rgba, UINT w, UINT h, UINT srv_slot, UINT frame_idx,
                             GpuTexture& gt, const std::vector<std::vector<uint8_t>>* mips = nullptr,
                             std::vector<D3D12_RESOURCE_BARRIER>* batch_barriers = nullptr,
                             DXGI_FORMAT fmt = DXGI_FORMAT_R8G8B8A8_UNORM,
                             const float* pre_trim = nullptr);
    int ensure_text_texture(const std::string& utf8, int px, UINT frame_idx, UINT* out_w, UINT* out_h,
                            uint8_t font_id = 0, uint8_t align = 0,
                            uint32_t base_rgb = 0xFFFFFFu, bool* out_has_color = nullptr);
    std::vector<ID3D12Resource*> retired_tex_res_[FRAME_COUNT];
    std::vector<ID3D12DescriptorHeap*> retired_srv_heaps_[FRAME_COUNT];
    ID3D12DescriptorHeap* srv_cpu_heap_ = nullptr;
    UINT srv_heap_cap_ = 0;
    uint64_t tex_frame_counter_ = 0;
    bool ensure_srv_capacity(UINT need_slots, UINT frame_idx);
    bool ensure_tex_trim_capacity(UINT need_cap);
    void create_srv_at(UINT slot, ID3D12Resource* res, const D3D12_SHADER_RESOURCE_VIEW_DESC* desc);
    UINT alloc_deco_srv_slot(UINT frame_idx, int32_t owner_id);
    void flush_retired_textures(UINT frame_idx);
    // 本帧的砖面贴图 run（只在谱面真的用了 trackTexture 时非空）：
    // {实例槽位起点, 终点, tex_index}，槽位按发射顺序连续，相邻同贴图的 run 合并。
    struct TileTexRun { uint32_t b; uint32_t e; int32_t tex; float scale; };
    std::vector<TileTexRun> tex_runs_;
    const Chart* tex_chart_ = nullptr;
    UINT next_srv_slot_ = DYNAMIC_SRV_BASE;
    struct BgVideoState {
        const Chart* chart = nullptr;
        std::string filename;
        std::wstring full_path;
        bool tried_open = false;
        bool valid = false;
        bool visible = false;
        bool has_frame = false;
        UINT orig_w = 0, orig_h = 0;
        UINT dec_w = 0, dec_h = 0;
        double fps = 30.0;
        double duration_s = 0.0;
        // Persistent ffmpeg stdout pipe for streaming + fast seek
        HANDLE proc_handle = nullptr;
        HANDLE pipe_read = nullptr;
        double stream_start_s = 0.0;
        int64_t cur_frame_idx = -1;
        bool eof = false;
        std::vector<uint8_t> rgba_buf;
        GpuTexture tex;
        ID3D12Resource* up_buf[FRAME_COUNT]{};
        uint8_t* up_mapped[FRAME_COUNT]{};
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};
    } bg_vid_;
    void close_bg_video_pipe();
    void release_bg_video();
    void update_bg_video(const Chart& chart, double t_now, UINT frame_idx);
    std::vector<ID3D12Resource*> upload_trash_[FRAME_COUNT];
    void* wic_factory_ = nullptr;

    ID3D12Fence* fence_ = nullptr;
    HANDLE fence_event_ = nullptr;
    uint64_t fence_values_[FRAME_COUNT]{};
    uint64_t next_fence_ = 1;

    // ---- 6.677 逐趟 GPU 计时（D3D12 timestamp query，只在 HYPERORBIT_PROF=1 时建）----
    //   一张 query 环 + 一块 READBACK 缓冲，每帧一片；分辨率/显存占用与场景无关。
    //   槽数按需翻倍扩容（不设硬顶），回读延迟 FRAME_COUNT 帧——正好等于该帧 fence 已完成的时刻。
    ID3D12QueryHeap* ts_heap_ = nullptr;
    ID3D12Resource* ts_readback_ = nullptr;
    UINT64 ts_freq_ = 0;              // 队列时间戳频率（GetTimestampFrequency）
    UINT ts_cap_ = 0;                 // 每帧可用槽数（环总容量 = ts_cap_ * FRAME_COUNT）
    bool ts_ready_ = false;           // 本帧是否在打点（prof 开 + 堆建好了）
    bool ts_slice_live_[FRAME_COUNT]{};   // 该片已 Resolve，等下一圈回读
    bool ts_marked_[GS_COUNT]{};      // 本帧各槽已写入（同一槽位只认第一次）
    unsigned char ts_seq_len_[FRAME_COUNT]{};   // 该片顺序链实际打了几趟点（回读时按它切段）
    bool ensure_ts_heap(UINT need);
    void ts_begin_frame(UINT frame_idx);
    void gpu_mark(UINT slot);
    void ts_resolve(UINT frame_idx);
    void ts_harvest(UINT frame_idx);

    int width_ = 1600;
    int height_ = 900;
    bool allow_tearing_ = false;
    HANDLE swapchain_waitable_ = nullptr;
    HWND hwnd_ = nullptr;
    bool fullscreen_ = false;
    bool fullscreen_dxgi_ = false;
    bool in_fs_transition_ = false;
    LONG windowed_style_ = 0;
    LONG windowed_exstyle_ = 0;
    RECT windowed_rect_{};
    WINDOWPLACEMENT windowed_placement_{};
    bool has_windowed_state_ = false;
    char adapter_name_[128] = "D3D12 GPU";
    std::vector<InstanceData> instances_;
    std::vector<InstanceData> popup_instances_;
    size_t popup_cap_ = POPUP_MAX;   // 当前弹字实例容量（按需扩容）
    size_t dbg_tiles_ = 0;      // 本帧实际画出的砖数
    bool dbg_full_ = false;     // 本帧砖预算是否被吃满（吃满=远处砖被丢弃）
    int dbg_par_ = 0;           // 本帧砖块发射用了几个线程（1 = 单线程）
    double dbg_par_emit_ = 0.0, dbg_par_merge_ = 0.0;   // 并行发射 / 合流耗时
    double dbg_slot_ms_ = 0.0;                          // 缓存路径：槽位表发射耗时
    // 并行发射用的每线程实例缓冲：跨帧保留容量，避免每帧重新 mmap 二十多 MB 造成缺页
    std::vector<std::vector<InstanceData>> par_buf_;

    // ---- 常驻工作线程池 ----
    // 每帧 create/join 六条 std::thread 在 Windows 上是 60~200µs 的系统调用 + 调度抖动
    // （p95/p99 那几毫秒的毛刺主要来自这里），改成常驻线程 + 自旋等待，派遣只有几微秒。
    std::vector<std::thread> pool_th_;
    std::atomic<uint32_t> pool_gen_{0};
    std::atomic<uint32_t> pool_done_{0};
    std::atomic<uint32_t> pool_active_{0};   // 本次派活参与计算的 worker 数（线程池只增不减）
    std::atomic<bool> pool_quit_{false};
    std::mutex pool_mu_;
    std::condition_variable pool_cv_;
    void (*pool_fn_)(void*, unsigned) = nullptr;
    void* pool_ctx_ = nullptr;
    void pool_worker(unsigned idx, uint32_t seen);
    void pool_ensure(unsigned nworkers);
    void run_parallel_raw(unsigned n, void (*fn)(void*, unsigned), void* ctx);
    template <typename F>
    void run_parallel(unsigned n, F&& fn) {
        if (n <= 1) { fn(0); return; }
        using FnT = std::decay_t<F>;
        FnT* p = const_cast<FnT*>(&fn);
        run_parallel_raw(n, [](void* ctx, unsigned t) { (*static_cast<FnT*>(ctx))(t); }, p);
    }
    void pool_stop();
    bool dbg_ov_ = false;       // 本帧是否启用了概览底图
    ID3D12Resource* popup_upload_ = nullptr;
    uint8_t* popup_mapped_ = nullptr;

    std::vector<TrailPrimitive> trail_prims_;
    double last_trail_time_ = -1.0;

    // 6.292：行星虚线圈（原版 scrRing）
    //   SRC: scrRing.cs Update/UpdateScale/Switch —— 环半径 = tileSize（= 两球距离），
    //   `scalePercent` 在 chosen→1 / 未chosen→0 之间用 DOTween 线性 0.1 s 过渡；
    //   整圈每帧自转 `eulerAngles.z = -(isCW?1:-1) * timeSinceLevelLoad * 30`。
    //   每颗行星各一份（Fire/Ice/Green），互不共享。
    float ring_scale_[3] = {1.0f, 0.0f, 0.0f};
    float ring_radius_[3] = {1.0f, 1.0f, 1.0f};
    int last_ring_piv_ = -1;
    double ring_rot_deg_ = 0.0;
    double last_ring_time_ = -1.0;
    double core_last_chosen_end_[3] = {-1e9, -1e9, -1e9};
    int core_prev_piv_ = -1;

    // 判定弹字（"完美!"）的存储：三个平行数组 + 头部游标，逻辑区间是 [popup_head_, size)。
    // 原来是 std::deque<JudgePopup>，30 万条存活时每帧扫描要在块之间追指针；
    // 换成连续数组后扫描只读连续内存，布局变了、数值不变。
    // 老实现保留在 HYPERORBIT_POPUP_OLD=1 下，只为了在同一个二进制里做逐字节 A/B。
    struct JudgePopup {
        float x = 0.0f;
        float y = 0.0f;
        double time_sec = 0.0;
    };
    std::deque<JudgePopup> judge_popups_;
    std::vector<float> popup_xy_cpu_;
    // 判定档位（宏行为）：0=完美(≤XPerfect) 1=PERFECT 2=GREAT 3=GOOD 4=MISS。
    // 按下时刻 = 渲染帧时刻，误差 = 帧时刻 - 砖时刻（只会「晚」），帧率越低误差越大、档位自然往下掉。
    std::vector<uint8_t> popup_g_ring_;
    uint64_t popup_head_ = 0;
    uint64_t popup_tail_ = 0;
    uint64_t last_seek_epoch_ = 0;   // 上一帧看到的 seek_epoch；不同 = 这一帧是跳转
    uint8_t last_grade_ = 0;         // 最近一次判定的档位（顶部中间的判定文字用它，原版那里写的是判定结果）
    std::vector<uint64_t> popup_hits_;   // 本帧可见弹字的下标（升序），发射时倒着走
    std::vector<std::vector<uint32_t>> popup_scan_buf_;   // 并行扫描的分段缓冲（跨帧保留容量）
    struct PopupChunk {
        float minx = 1e30f, maxx = -1e30f, miny = 1e30f, maxy = -1e30f;
    };
    std::vector<PopupChunk> popup_chunks_ring_;
    struct PopupBatch {
        uint64_t begin, end;
        double t;
        uint8_t single_g;
    };
    std::deque<PopupBatch> popup_batches_;
    size_t popup_alive() const { return static_cast<size_t>(popup_tail_ - popup_head_); }
    void popup_clear() {
        judge_popups_.clear();
        popup_batches_.clear();
        popup_head_ = 0;
        popup_tail_ = 0;
        // 回退/重播时档位统计一起清零（HUD 的 XAccuracy 与四档计数跟弹字同源）
        for (auto& c : judge_count_) c = 0;
        for (auto& c : margin_count_) c = 0;
        last_grade_ = 0;
    }    size_t last_judge_tile_ = 0;
    double last_judge_time_ = -1.0;
    // 判定档位累计（0=完美 1=PERFECT 2=GREAT 3=GOOD 4=MISS），供 HUD 的 XAccuracy 与档位计数用。
    // 与 popup_g_ 同源累加：同一块砖只在一帧里被判定一次（越过时才 spawn），跳转/重播时清零。
    uint64_t judge_count_[5] = {0, 0, 0, 0, 0};
    // Timing Scale 下面的 9 个 margin 计数（0=TooEarly … 4=Perfect … 8=TooLate），与 judge_count_ 同源、同时清零。
    uint64_t margin_count_[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0};
    int hud_fps_key_[6] = {-1, -1, -1, -1, -1, -1};
    std::vector<InstanceData> hud_fps_insts_;
    int hud_sys_key_[6] = {-2, -2, -2, -2, -2, -1};
    std::vector<InstanceData> hud_sys_insts_;
    uint64_t hud_static_key_[3] = {0, 0, 0};
    std::vector<InstanceData> hud_static_insts_;
    uint64_t hud_xacc_key_[2] = {0, 0};
    std::vector<InstanceData> hud_xacc_insts_;
    double ts_range_ms_ = 100.0;
    double ts_prev_wall_ = -1.0;
    VfxState vfx_;
    VfxState bg_vfx_;
    std::vector<VfxState> deco_filter_states_;
    // 6.737：死亡原因 0 = 无 / 1 = 装饰碰撞体（HitboxDetectTarget.Planet Kill）/ 2 = KillPlayer 事件
    uint8_t kill_cause_ = 0;
public:
    // 兼容旧调用：只看"这一帧有没有要死"
    bool consume_hitbox_kill() { return consume_kill() != 0; }
    uint8_t consume_kill() {
        const uint8_t k = kill_cause_;
        kill_cause_ = 0;
        return k;
    }
};
