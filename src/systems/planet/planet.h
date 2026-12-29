#pragma once
// systems/planet/planet.h — 行星系统（6.561 从 renderer.h / renderer_parts\core.inl 外提）
//
// 原版 scrPlanet.cs：行星角 = 上一块砖的交出角 + 旋向 x 扫过角度 x 缓动后的时间比；
// 圆心是当前砖心（蓝球位置），红球绕它转。AutoPlayState 是逐帧求值产物，
// 渲染（render_world / render_tiles）、相机、判定都只读它，没有人反写。
#include <cmath>
#include <cstdint>
#include <vector>

#include "systems/track/chart.h"

// 角度归一到 [0, 360)。渲染侧到处要用，唯一实现在这里（原 renderer_shared.h:25）。
inline double wrap360(double a) {
    a = std::fmod(a, 360.0);
    return a < 0.0 ? a + 360.0 : a;
}

struct AutoPlayState {
    size_t cur_tile = 0;
    double pivot_x = 0.0;
    double pivot_y = 0.0;
    // 行星绕转的圆心 = 当前砖心（蓝球所在位置），红球绕它转。
    double orbit_cx = 0.0;
    double orbit_cy = 0.0;
    double orbit_deg = 0.0;
    double hold_off_x = 0.0;
    double hold_off_y = 0.0;
    double bpm = 100.0;
    uint8_t planets = 2;
    uint8_t pivot_parity = 0;
    float orbit_radius = 1.0f;
    // 第三颗行星（原版 scrPlanet.cs:529-550；endingTween 常态为 0，只有末砖补到 1）：
    //   n3 = 2 + planet3_t（2↔3 过渡按时间比例线性）、R12 = R/(2 sin(π/n3))、
    //   a4 = orbit_deg − 90(n3−2)/n3、a13 = a4 − 360(2/n3 + 0.5)、p3 = orbit_c + R12(vec a4 + vec a13)。
    //   收敛态 n3=3 化简成 R@(orbit_deg−60°) ⇒ 三球是**边长一砖的正三角形**，被选球在砖心；
    //   既不是对径 180°，也不是 120° 均分（6.638 更正 6.637 的 120° 均分写法）。
    float p3_x = 0.0f;
    float p3_y = 0.0f;
    float planet3_t = 0.0f;
    bool p3_visible = false;
    // 在场球 ID 与最终坐标（唯一真源，渲染/VFX 直接读取）
    uint8_t p0_id = 0;          // 当前被选球（站砖）
    uint8_t p1_id = 1;          // 当前公转球（movingToNext）
    uint8_t p2_id = 3;          // 第三球（3=无）
    uint8_t active_mask = 0x3;  // 在场球掩码（bit 0=Red, 1=Blue, 2=Green）
    int8_t chir = 1;            // +1=CW, -1=CCW
    double p1_x = 0.0;          // 公转球最终世界坐标（含 swirlTween 镜像插值）
    double p1_y = 0.0;
    float ring_target_radius = 1.0f; // (nextfloor ?? currfloor).radiusScale（scrRing 锁半径用）
    bool planets_dead = false;       // 手玩 kFail2 爆炸后隐藏本体/环
    float explode_age = -1.0f;       // >=0 表示手玩死亡爆炸已过秒数
    float explode_size = 1.0f;
};

struct PlayPlanetInput {
    size_t cur_tile = 0;         // Flow::current_seq()
    int flow_state = 0;          // ho::flow::State
    double fail_seconds = 0.0;   // Flow::fail_seconds()
    bool fail_was_hold = false;  // 死前是否处于 Hold
    int64_t fail_t_ns = 0;       // 进入 kFail 瞬间的歌曲时间
    bool allow_overrun = true;   // kPlayerControl 下未按键时允许 u > 1.0 继续转
    bool freeroam_active = false;
    bool freeroam_exiting = false;
    int freeroam_region = -1;
    double freeroam_x = 0.0;
    double freeroam_y = 0.0;
    double freeroam_orbit_deg = 0.0;
    bool freeroam_cw = true;
    int freeroam_step_count = 0;
};

// Evaluated per frame in O(log N)
AutoPlayState eval_autoplay(const Chart& chart, int64_t t_ns);
AutoPlayState eval_planet_play(const Chart& chart, int64_t t_ns, const PlayPlanetInput& in);

struct TrailPrimitive {
    enum class Kind : uint8_t { Arc = 0, Segment = 1 };
    Kind kind = Kind::Arc;
    uint8_t planet_id = 0;   // 0=Fire(Red), 1=Ice(Blue), 2=Green
    float life0 = 0.0f;      // 起点生命值 [0, 1]（较旧）
    float life1 = 0.0f;      // 终点生命值 [0, 1]（较新）
    bool cap0 = true;        // true=圆头端帽，false=无缝平切接口
    bool cap1 = true;
    // Kind::Arc 参数（保证 |sweep_rad| <= PI）
    float cx = 0.0f, cy = 0.0f;
    float r0 = 1.0f, r1 = 1.0f;
    float ang0_rad = 0.0f;
    float sweep_rad = 0.0f;
    // Kind::Segment 参数（非圆曲线微段：Hold 摆线 / stick_to_floor 移动 / swirlTween / endingTween / Crumble 飞出）
    float x0 = 0.0f, y0 = 0.0f;
    float x1 = 0.0f, y1 = 0.0f;
};

struct TrailBuildInput {
    double t_now_sec = 0.0;
    double trail_life_sec = 1.0;
    double t_origin_sec = 0.0;
    bool play_mode = false;
    size_t play_cur_tile = 0;
    int flow_state = 0;            // 5=kFail, 6=kFail2
    double fail_t_sec = 0.0;
    double fail_seconds = 0.0;
    bool fail_was_hold = false;
    double last_hit_sec = -1.0;    // 手玩早按时记录当前砖实际起算时刻
};

// 6.734：按谱面时间轴解析构建 [t_now - trail_life, t_now] 拖尾图元（与帧率无关）
void build_planet_trails(const Chart& chart, const TrailBuildInput& in,
                         std::vector<TrailPrimitive>& out);
