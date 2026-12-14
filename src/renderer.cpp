#include "renderer.h"
#include "config.h"
#include "hud_font.h"

#include <d3dcompiler.h>
#include <wincodec.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <thread>

// 砖块并行发射的 worker 标记（并行时跳过共享的性能计数器，避免缓存行争用）
static thread_local bool g_par_worker = false;

namespace {

constexpr double PI = 3.14159265358979323846;

// ---- optional per-stage frame profiling: HYPERORBIT_PROF=1 ----
inline double prof_now_ms() {
    return std::chrono::duration<double, std::milli>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

struct FrameProf {
    bool on = false;
    bool inited = false;
    double wait_ms = 0, build_ms = 0, upload_ms = 0, record_ms = 0, submit_ms = 0;
    double seg_tiles = 0, seg_bodies = 0, seg_hud = 0, seg_deco = 0;
    double seg_vfx = 0, seg_tileloop = 0, seg_icons = 0;
    double seg_reset = 0, seg_pre = 0;
    double seg_barrier = 0, seg_clears = 0;
    double seg_c2 = 0, seg_c3 = 0;
    double vfx_max = 0, build_max = 0, frame_max = 0;
    double seg_exec = 0, seg_present = 0;
    // hud 段内细分 / record 段调用数（用于定位 3.4ms / 3.2ms 花在哪）
    double h_pop = 0, h_text = 0, h_jpop = 0, h_title = 0, h_part = 0;
    double seg_scan = 0, seg_sort = 0, seg_pemit = 0;
    double pop_a = 0, pop_b = 0, pop_c = 0, pop_pack = 0;
    double last_t = 0;
    int slow[5] = {0, 0, 0, 0, 0};
    double worst_frame_ms = 0, worst_frame_t = 0, worst_frame_drawn = 0, worst_frame_alive = 0;
    double deco_tex_ms = 0, deco_tex_max = 0;
    double text_tex_ms = 0, text_tex_max = 0;
    double mask_rt_ms = 0, mask_rt_max = 0;
    long long deco_tex_cnt = 0, text_tex_cnt = 0, mask_rt_cnt = 0, grab_copy_cnt = 0;
    long long c_inst_draw = 0, c_spr_draw = 0, c_pso_set = 0;
    long long counters[12] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
    int vfx_slow = 0, build_slow = 0;
    int frames = 0;

    void init() {
        if (inited) return;
        inited = true;
        const char* e = EngineConfig::get().raw("HYPERORBIT_PROF");
        on = (e != nullptr && e[0] == '1');
    }

    void report() {
        if (!on || frames <= 0) return;
        const double n = static_cast<double>(frames);
        std::fprintf(stderr,
                     "[Prof] %d frames | wait %.3f  build %.3f  upload %.3f  record %.3f  submit %.3f  (ms/frame)  t=%.2f\n",
                     frames, wait_ms / n, build_ms / n, upload_ms / n, record_ms / n, submit_ms / n, last_t);
        std::fprintf(stderr,
                     "[Prof]   build split | tiles %.3f  bodies %.3f  hud %.3f  deco %.3f\n",
                     seg_tiles / n, seg_bodies / n, seg_hud / n, seg_deco / n);
        std::fprintf(stderr,
                     "[Prof]   tiles split | reset %.3f  barrier %.3f  clear_inst %.3f  clear_spr %.3f  ensure_sprites %.3f  math %.3f  vfx %.3f  tile_loop %.3f  icons %.3f  other %.3f\n",
                     seg_reset / n, seg_barrier / n, seg_clears / n, seg_c2 / n, seg_c3 / n, seg_pre / n, seg_vfx / n, seg_tileloop / n, seg_icons / n,
                     (seg_tiles - seg_reset - seg_pre - seg_vfx - seg_tileloop - seg_icons) / n);
        std::fprintf(stderr,
                     "[Prof]   spikes  | vfx max %.3f (>0.15ms x%d)  build max %.3f (>1ms x%d)  frame max %.3f\n",
                     vfx_max, vfx_slow, build_max, build_slow, frame_max);
        std::fprintf(stderr,
                     "[Prof]   slow      | <7ms %d  7-10 %d  10-16 %d  16-33 %d  >=33 %d   worst %.2f @t=%.2f drawn=%.0f alive=%.0f\n",
                     slow[0], slow[1], slow[2], slow[3], slow[4], worst_frame_ms, worst_frame_t,
                     worst_frame_drawn, worst_frame_alive);
        std::fprintf(stderr,
                     "[Prof]   hotspots  | decoTex %.3f (max %.2f x%lld)  textTex %.3f (max %.2f x%lld)  maskRt %.3f (max %.2f x%lld)  grabCopy %lld/f\n",
                     deco_tex_ms / n, deco_tex_max, deco_tex_cnt,
                     text_tex_ms / n, text_tex_max, text_tex_cnt,
                     mask_rt_ms / n, mask_rt_max, mask_rt_cnt,
                     grab_copy_cnt / std::max<long long>(1, frames));
        std::fprintf(stderr,
                     "[Prof]   submit split | exec %.3f  present %.3f\n", seg_exec / n, seg_present / n);
        std::fprintf(stderr,
                     "[Prof]   tiles | scanned %.0f/frame  drawn %.0f/frame  blocks %.0f (skip %.0f)\n",
                     counters[0] / n, counters[1] / n, counters[2] / n, counters[3] / n);
        std::fprintf(stderr,
                     "[Prof]   inst  | hud avg %.0f  max %lld\n", counters[4] / n, counters[5]);
        std::fprintf(stderr,
                     "[Prof]   judge | popup drawn avg %.0f  max %lld  alive avg %.0f  max %lld\n",
                     counters[6] / n, counters[7], counters[8] / n, counters[9]);
        std::fprintf(stderr,
                     "[Prof]   hud split | popup %.3f  text %.3f  popupTex %.3f  title %.3f  part %.3f\n",
                     h_pop / n, h_text / n, h_jpop / n, h_title / n, h_part / n);
        std::fprintf(stderr,
                     "[Prof]   record    | instDraw %.0f/f  sprDraw %.0f/f  psoSet %.0f/f\n",
                     static_cast<double>(c_inst_draw) / n, static_cast<double>(c_spr_draw) / n,
                     static_cast<double>(c_pso_set) / n);
        std::fprintf(stderr,
                     "[Prof]   emit      | scan %.3f  sort %.3f  parallelEmit %.3f\n",
                     seg_scan / n, seg_sort / n, seg_pemit / n);
        std::fprintf(stderr,
                     "[Prof]   popup     | calcA %.3f  texB %.3f  placeC %.3f  pack %.3f\n",
                     pop_a / n, pop_b / n, pop_c / n, pop_pack / n);
        wait_ms = build_ms = upload_ms = record_ms = submit_ms = 0.0;
        seg_tiles = seg_bodies = seg_hud = seg_deco = 0.0;
        seg_vfx = seg_tileloop = seg_icons = 0.0;
        seg_reset = seg_pre = seg_barrier = seg_clears = seg_c2 = seg_c3 = 0.0;
        vfx_max = build_max = frame_max = 0.0;
        slow[0] = slow[1] = slow[2] = slow[3] = slow[4] = 0;
        worst_frame_ms = worst_frame_t = worst_frame_drawn = worst_frame_alive = 0.0;
        deco_tex_ms = deco_tex_max = text_tex_ms = text_tex_max = mask_rt_ms = mask_rt_max = 0.0;
        deco_tex_cnt = text_tex_cnt = mask_rt_cnt = grab_copy_cnt = 0;
        seg_exec = seg_present = 0.0;
        h_pop = h_text = h_jpop = h_title = h_part = 0.0;
        seg_scan = seg_sort = seg_pemit = 0.0;
        pop_a = pop_b = pop_c = pop_pack = 0.0;
        c_inst_draw = c_spr_draw = c_pso_set = 0;
        counters[0] = counters[1] = counters[2] = counters[3] = counters[4] = counters[5] = 0;
        counters[6] = counters[7] = counters[8] = counters[9] = 0;
        vfx_slow = build_slow = 0;
        frames = 0;
    }
} g_prof;

struct FrameConstants {
    float cam_x;
    float cam_y;
    float cos_r;
    float sin_r;
    float scale_x;
    float scale_y;
    float px_per_unit;
    float inv_w;
    float inv_h;
    float pad;
};

const char* SHADER_SRC = R"HLSL(
// 砖面 Standard 风格参数（运行时由环境变量替换，见 make_floor_shader_src()）
#define STD_SHADOW_A 0.0
#define STD_SHADOW_UNLIT 0.0
#define STD_SHEEN 0.0
struct FrameCB {
    float2 cam_pos;
    float cos_r;
    float sin_r;
    float2 view_scale;
    float px_per_unit;
    float inv_w;
    float inv_h;
    float pad;
};
ConstantBuffer<FrameCB> gFrame : register(b0);

struct InstanceData {
    float2 pos;
    float rot;
    float2 half_ext;
    float shape;
    float corner_r;
    float in_rot;
    float4 col;
    float4 bcol;
};
StructuredBuffer<InstanceData> gInstances : register(t0);
Texture2D gTileTex : register(t1);
Texture2D gPerlinTex : register(t2);
// 原版 tex_floorTileNone：非 Standard 风格（Neon/NeonLight/Basic/Minimal）的 _TileTex
// SRC: scrFloor.cs:1613 —— `style == Standard ? tex_floorTileDefault : tex_floorTileNone`
Texture2D gTileNone : register(t5);
// 实例间接层：每个实例号 → gInstances 里的槽位。
// 这样一份常驻显存的砖实例可以被任意顺序的绘制序列复用（远景砖海时每帧
// 只需重传这张 4 字节/条的表，而不是 64 字节/条的实例本体）。
StructuredBuffer<uint> gSlots : register(t3);
// 轨道色波（Glow/Blink/Switch）的颜色表：色波只取决于 seq = 砖下标 % pulseLength，
// 所以每帧只要算 pulseLength 个颜色（EX4096 是 50 个），砖体本身可以常驻显存。
// 前提是全谱所有砖用同一个 trackColor（ColorTrack 事件会破坏这一点，届时自动退回旧路径）。
StructuredBuffer<float4> gColLut : register(t4);
cbuffer LutCB : register(b1) {
    uint gPulseLen;
    uint gSlotBase;   // 槽位表起点（本段第一条槽位在本帧切片里的下标）
    uint2 _lut_pad;   // .x = 砖面贴图 UV 缩放倒数（0.1 = 原版 _TileScale 10），.y = 贴图宽高比
};
// 砖面贴图的世界空间重复尺度（默认 0.1 == 原版 _TileScale = 10；ChangeTrack 的
// trackTexture 会把它换成 1/trackTextureScale）与宽高比修正，逐 draw 常量下发。
SamplerState gTileSamp : register(s0);

struct PSIn {
    float4 sv_pos : SV_POSITION;
    float2 local : TEXCOORD0;
    float2 half_ext : TEXCOORD1;
    float shape : TEXCOORD2;
    float corner_r : TEXCOORD3;
    float2 rots : TEXCOORD4;
    nointerpolation uint4 glyph_bits : TEXCOORD5;
    float2 gpos : TEXCOORD6;
    float4 col : COLOR0;
    float4 bcol : COLOR1;
};

PSIn VSMain(uint vid : SV_VertexID, uint iid : SV_InstanceID) {
    // 槽位号一律从 b1.gSlotBase 起算，不用 StartInstanceLocation：
    // 这台机器的驱动在"没有顶点缓冲、纯 SV_VertexID 出 quad"的管线上会忽略它。
    uint slot = gSlots[iid + gSlotBase];
    InstanceData inst = gInstances[slot];
    // 砖海常驻缓存：half_ext.y 的负号是“颜色走色波查找表”的标记（砖的 half_ext.y 恒为正）。
    // 只有几何静态、颜色随时间变（Glow/Blink 色波）时才这样标。
    if (inst.shape <= 0.0 && inst.half_ext.y < 0.0 && gPulseLen > 0u) {
        inst.half_ext.y = -inst.half_ext.y;
        uint seq = slot % gPulseLen;
        inst.col = float4(gColLut[seq].rgb, inst.col.a);
    }
    float2 corners[4] = {
        float2(-1.0, -1.0),
        float2( 1.0, -1.0),
        float2(-1.0,  1.0),
        float2( 1.0,  1.0)
    };
    float2 uv = corners[vid];
    float2 local = uv * inst.half_ext;

    PSIn o;
    if (inst.shape >= 3.5) {
        // Screen-space HUD (pixels from top-left)
        float2 pix = inst.pos + local;
        o.sv_pos = float4(pix.x * 2.0 * gFrame.inv_w - 1.0, 1.0 - pix.y * 2.0 * gFrame.inv_h, 0.0, 1.0);
        o.local = uv;
        o.gpos = pix;
    } else {
        float2 rotated = local;
        if (inst.shape >= 0.5) {
            float cr = cos(inst.rot);
            float sr = sin(inst.rot);
            rotated = float2(local.x * cr - local.y * sr, local.x * sr + local.y * cr);
        }
        float2 world = inst.pos + rotated - gFrame.cam_pos;
        float2 cam_space = float2(world.x * gFrame.cos_r + world.y * gFrame.sin_r,
                                  -world.x * gFrame.sin_r + world.y * gFrame.cos_r);
        o.sv_pos = float4(cam_space * gFrame.view_scale, 0.0, 1.0);
        o.local = local;
        o.gpos = inst.pos + rotated;   // 世界坐标：砖面贴图按世界空间铺（原版 _TileScale）
    }
    o.half_ext = inst.half_ext;
    o.shape = inst.shape;
    o.corner_r = inst.corner_r;
    o.rots = float2(inst.in_rot, inst.rot);
    o.glyph_bits = uint4(asuint(inst.bcol.x), asuint(inst.bcol.y), asuint(inst.bcol.z), asuint(inst.bcol.w));
    o.col = inst.col;
    o.bcol = inst.bcol;
    return o;
}

float sd_box(float2 p, float2 b, float r) {
    float2 q = abs(p) - b + r;
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}

float sd_arm(float2 p, float2 d, float L, float w) {
    float a = dot(p, d);
    float b = abs(dot(p, float2(-d.y, d.x)));
    return sd_box(float2(a - 0.5 * L, b), float2(0.5 * L, w), 0.0);
}

float4 PSMain(PSIn i) : SV_TARGET {
    float aa = max(0.015, 1.3 / max(gFrame.px_per_unit, 1.0));
    // 6.290：砖体自己的边缘只允许 ~1 px 抗锯齿。上面那个 aa 是为了大色块（装饰/图标）不闪，
    //   在 163 px/格 下被夹到 0.015 世界单位 = 2.4 px，砖的上缘于是拉出 5–6 px 软坡；
    //   原版实测（temp\edge_prof.py，x=1300 竖直剖面）上缘是 **1 行硬跳变**
    //   （y494=0 → y495=67），随后 3 行暗环（67/71/74）再进砖面 122。砖体单独用 taa。
    float taa = max(0.0045, 0.8 / max(gFrame.px_per_unit, 1.0));
    if (i.shape < 0.5) {
        int code = int(round(-i.shape));
        // 编码位（6.285）：style 低 4 位 | +16 中旋尖头砖 | +32 未踩过 | +1000 投影副本。
        // 6.284 用 +10 打"未踩"标记，正好落进 16..999 的中旋区间，把中旋砖解码成
        // style 6 的普通砖（末端那块 999 因此变成平头长砖）——改成独立位 32。
        bool is_shadow = (code >= 1000);      // 1000+ = 同一块砖的投影副本
        if (is_shadow) code -= 1000;
        // SRC: scrFloor.cs:647 topGlow 只在 hasLit 时 active ⇒ 未踩砖没有那层白罩；
        //   实测原版未踩砖 (154,130,86)，踩过砖 (179,47,29)+白罩。
        bool tile_unlit = (code & 32) != 0;
        if (tile_unlit) code -= 32;
        bool mid_cap = (code & 16) != 0;
        if (mid_cap) code -= 16;
        int style = code;
        float sc = i.corner_r;
        // 6.233：Mod 直读 mesh 顶点定案（temp\o865_art9\tileart.txt）——
        //   body 顶点 x±0.780 / y±0.450 ⇒ 砖体真尺寸 **1.560 × 0.900 世界单位**；
        //   bounds 的 1.120 = 0.900 + 上下各 0.110 的 shadow 裙边（uv.y=2.0 那圈）。
        //   ⇒ 我方单位（1 砖 = 1.5 世界）半长 0.780/1.5 = **0.52**、半厚 0.450/1.5 = **0.30**。
        //   旧值 0.495/0.28 只差 5%，不是主因；主因是 uv.y 口径（见下面 abs(i.local.y) 那段注释）。
        float L = 0.5050 * sc;   // 6.287：0.52→0.505，砖端面与格缝对齐（原 0.52 让每块砖伸进邻砖 0.02 格，砖缝被摊成 6 px 宽）
        float w = (style == 4) ? (0.2020 * sc) : (0.2754 * sc);   // 6.286：0.30→0.2754，实测砖带 98→90 px
        float2 p = i.local;
        float2 d1 = float2(cos(i.rots.x), sin(i.rots.x));
        float2 d2 = float2(cos(i.rots.y), sin(i.rots.y));

        // 原版 SetTrackStyle（scrFloor.cs L1613-1670）：标准风格把 gc.tex_floorTileDefault
        // 当成砖面贴图，_TileScale = 10（沿砖长重复 10 次），再乘轨道色。原版砖面几乎
        // 是平的（编辑器官图实测面内起伏只有 ±3%），所以这里不再做“均值归一化 + 2 倍
        // 对比度”那种加强，越加强越像石纹、越不像原版的水泥面。
        float3 texk = float3(1.0, 1.0, 1.0);
        // SRC: scrFloor.cs:1613 —— 只有 Standard（和 Gems 的 tex_gem）用 tex_floorTileDefault，
        // 其余风格一律 tex_floorTileNone。tex_floorTileNone 已从 RDConstants 的序列化字段链
        // 实证取出（temp\rdc5.py：PPtr 顺序 = RDConstants.cs:292-315 的声明顺序）：
        //   tex_perlinDefault=perlin、tex_perlinNone=blacksquare、**tex_floorTileNone=square**、
        //   tex_floorShadowDefault=shadow、tex_floorShadowGlow=shadowGlow、tex_floorShadowNone=shadowNone、
        //   tex_floorEdgeDefault=rs13(2×128)、tex_floorTileDefault=tile_texture_2020_cracks_tiled_2048、
        //   tex_floorEdgeBasic/Basic、Neon=neon_edge、Neon2=neon_edge2、NeonLight=neonLight_edge、
        //   Minimal=minimal_edge、tex_gem=gem_floorMesh(511×512)、tex_clear=clearColor(1×1 全透明)。
        // `square` 是 **2×2 纯白 (255,255,255,255)** → 非 Standard 的砖面贴图恒等于 1.0，
        // 砖面颜色 100% 来自顶点色 _Color 与 _ShadowColor 混合，没有水泥纹理。
        // （旧实现误当成 Floor Cement，导致砖面平白多了一层灰水泥。）
        bool std_face = (style == 0 || style == 4);
        if (gFrame.pad > 0.5) {
            // 砖面贴图的重复尺度与宽高比由 b1 下发（默认 0 = 用原版默认的 _TileScale 10）
            float gTexInv = asfloat(_lut_pad.x);
            if (gTexInv <= 0.0) gTexInv = 0.1;
            float gTexRatio = asfloat(_lut_pad.y);
            // 6.289：真机取证（fxc 反汇编 temp\ov\sh\floormesh_ps.asm L76-79）
            //   `sample t1, (globalOffset + rotate(uv2)) / _TileScale`
            //   uv2 = FloorMesh.cs:549 `new Vector2(vector.x, vector.y)` 即**网格局部世界坐标**，
            //   再除以 _TileScale（scrFloor.cs:1614 的 10）⇒ 砖面贴图周期 = 10 个世界单位
            //   ≈ 10 块砖。原版纹理 2048² 摊在 10 块砖(1630 px)上 ≈ 1.26 texel/px，几乎 1:1，
            //   所以它的大理石裂纹又大又清楚。我方旧实现的 `frac(gpos*0.1)` 周期只有 ~6.7 块砖
            //   （1 世界单位≠1 格），把纹理放大了 1.5 倍 → 变糊；改成按"10 格"精确换算。
            float per10 = 2.0 * max(L, 1e-5) / max(gTexInv, 1e-5);   // 10 格 = 2L/0.1
            float2 uv = float2(dot(p, d1), dot(p, float2(-d1.y, d1.x))) / per10;
            // 自定义砖面贴图（ChangeTrack 的 trackTexture）非正方形时按宽高比修正横向重复
            // （原版 _TextureRatio = tex.width / tex.height）。默认贴图为 0 → 不修正。
            if (gTexRatio > 0.0 && abs(gTexRatio - 1.0) > 1e-6) uv.x *= gTexRatio;
            // 6.289：原版 Unity 贴图走 mipmap 三线性，但硬件 LOD 取两轴里较粗的那一档
            // （砖面上沿长方向 1.26 texel/px、沿宽方向 2.8 texel/px），实测比原版糊
            // （高频 Laplacian 6.9 vs 原版 12.9）。这里显式算 LOD 并偏置 -1 档，
            // 等效于原版带 mip bias 的采样，把沿长方向的细节留住。
            float lod = log2(max(1e-8, max(length(ddx(uv)), length(ddy(uv)))) * 2048.0);
            float lv = max(0.0, lod - 1.0);
            float3 tex = std_face ? gTileTex.SampleLevel(gTileSamp, uv, lv).rgb
                                  : gTileNone.SampleLevel(gTileSamp, uv, lv).rgb;
            texk = tex;
        }
        // SRC: floormesh_map.py + floormesh_ps.asm 第 38-53, 83-90 行：
        //   cb0[7] = _ShadowColor 仅用于 v2.y > 1.0 的外扩阴影裙边（is_shadow 分支）；
        //   cb0[9] = _CommentColor（正常游玩 a=0），旧台账误将 cb0[9] 当作 _ShadowColor，
        //   导致砖面主路径误混 black@0.45 / white@0.35。正常砖面应直接为 i.col.rgb * texk。
        float sh_a = 0.0;
        float3 sh_rgb = float3(0.0, 0.0, 0.0);
        if (style != 1 && style != 2) {
            sh_a = tile_unlit ? STD_SHADOW_UNLIT : STD_SHADOW_A;
        }
        float3 base_rgb = i.col.rgb * lerp(texk, sh_rgb, sh_a);
        // Standard 砖面"白罩"：原版 topGlow（white，alpha 0.8×glowMult）整块盖在砖面上，
        // 实测 0deg 砖面 median(178,152,133) 的 B 通道高于 trackColor 的 B，纯乘算做不到，
        // 必须有加白项。STD_SHEEN 就是这一项（对 Neon 系不生效）。
        // 6.284：白罩来自 topGlow ⇒ 只对"已踩过"的砖生效；未踩砖（tile_unlit）不加。
        if (std_face && !tile_unlit) base_rgb = lerp(base_rgb, float3(1.0, 1.0, 1.0), STD_SHEEN);
        // SRC: scrFloor.cs:1615 —— _PerlinTex = Standard ? tex_perlinDefault : tex_perlinNone，
        // 非 Standard 风格没有 perlin，所以只在 Standard/Gems 上叠大尺度明暗。
        if (gFrame.pad > 1.5 && std_face) {
            float per = gPerlinTex.Sample(gTileSamp, i.gpos * 0.18).r;
            base_rgb *= (1.0 + (per - 0.5) * 0.20);
        }

        float2 sum = d1 + d2;
        float sum_len = length(sum);
        float d;
        if (mid_cap) {
            // 中旋砖 = 整块砖面换成原版的 arrMidspin 尖头砖（不是叠加标记）。
            // 砖色/石纹/描边/受击发光全部沿用普通砖那一套，所以与邻砖同色同质感，
            // 只有轮廓不同：长度约 0.68 格、末端 45° 收尖、后沿平直。
            // 中旋砖入口角=出口角（0° 直行），两条“臂”重合，所以直接用一根直砖当底形，
            // 尖端朝出口（d2 = 出口方向）。
            // 原版 arrMidspin 实测（编辑器 0deg 谱，砖格 75px 下）：
            //   总长 51px = 0.68 格，厚 42px = 0.56 格（与普通砖同厚），
            //   其中矩形段 30px、尖端水平投影 21px = 半厚 → 斜边正好 45°；
            //   且整块在格内偏前 6px（≈0.08 格），前后空隙 18/6。
            // 换算到 L（=0.495sc，半格）后：半长 mw = 0.687L，尖端起点 = mw - w。
            const float off = 0.126 * L;                // 朝出口偏移（6.285 按 1920 实测标定：96/122）
            // 中旋砖的 d2 已经在外层设成“行进方向”（见 emit_tile 的 is_midspin 分支），
            // 尖头就朝 d2：编辑器 0deg.adofai 末端那块砖平边贴前一块、尖头朝前。
            float ao = dot(p, d2) - off;
            float bo = abs(dot(p, float2(-d2.y, d2.x)));
            float mw = 0.543 * L;                       // 半长（6.285 实测标定：总长 96 px ≈ 0.68 格）
            float d_in = sd_box(float2(ao, bo), float2(mw, w), 0.0);
            float tip0 = mw - w;                        // 斜边 45°：尖的水平投影等于半厚
            float aw = (ao > tip0) ? (w * (mw - ao) / (mw - tip0)) : w;
            d = max(d_in, bo - aw);
        } else if (sum_len > 0.001) {
            d = min(sd_arm(p, d1, L, w), sd_arm(p, d2, L, w));
            if (abs(dot(d1, d2)) < 0.02) {
                // 90-degree corner: crisp mitered square elbow
                float2 bis = sum / sum_len;
                float2 n1 = float2(-d1.y, d1.x);
                if (dot(n1, bis) > 0.0) n1 = -n1;
                float2 n2 = float2(-d2.y, d2.x);
                if (dot(n2, bis) > 0.0) n2 = -n2;
                float d_joint = max(
                    max(dot(p, n1) - w, dot(p, n2) - w),
                    max(dot(p, -bis) - w * 1.55, max(dot(p, d1) - L, dot(p, d2) - L))
                );
                d_joint = max(d_joint, max(-dot(p, n1) - w, -dot(p, n2) - w));
                d = min(d, d_joint);
            } else {
                // Non-90-degree corner: smooth circular rounded elbow
                d = min(d, length(p) - w);
            }
        } else {
            float a = dot(p, d2);
            float b = abs(dot(p, float2(-d2.y, d2.x)));
            d = sd_box(float2(a, b), float2(L, w), 0.0);
        }

        float fill_a = 1.0 - smoothstep(-taa, taa, d);
        // 原版每块砖底下另有一张 soft shadow（FloorMesh.cs shadowWidth = 0.11，
        // shadow.png 峰值 alpha 122/255 ≈ 0.478，与 _ShadowColor black@0.45 对得上）。
        // 这里把同一块砖的剪影外扩 0.11 格做软衰减，并且先于砖体绘制：
        // 砖体盖住内部，只在接缝和砖外留一圈阴影。原版接缝实测：缝中心比两侧砖面
        // 暗约 27%，缝宽约砖厚的 20%，所以峰值用 0.16（相邻两块叠起来 ≈0.29）。
        if (is_shadow) {
            // SRC: scrFloor.cs:1597-1663 —— _ShadowColor 只是**同一张 FloorMesh 上那块外扩裙边**
            //   （FloorMesh.cs:43 shadowWidth=0.11、uv.y=2/1 的 shadow 环，PS 走 `1<v2.y` 分支）
            //   的平色染色，不是「另画一块更大的砖」。
            //   6.54 修正：旧实现把 sa 写成了「剪影内部整片 0.13」，于是每块砖背后都垫了一张
            //   1.12 倍的白色矩形；宽核 bloom 一上就变成一排红色方块（就是 84.3 的「幽灵砖链」）。
            //   现在只在轮廓**外侧** 0.11 内出裙边（d>0），内部完全不出。
            if (style == 3 || style == 5) return float4(0.0, 0.0, 0.0, 0.0);
            float ext = max(0.060 * sc, aa * 2.0);   // 6.287：裙边只负责外轮廓（原版 -16%），砖缝交给端面暗带
            float st = saturate(d / ext);
            if (d <= 0.0) return float4(0.0, 0.0, 0.0, 0.0);
            float peak = (style == 1 || style == 2) ? 0.13 : 0.16;   // 6.287：还原 0.16（外轮廓 -16%）
            float sa = peak * (1.0 - st) * (1.0 - st);
            float3 sh_rgb = (style == 1 || style == 2) ? float3(1.0, 1.0, 1.0) : float3(0.0, 0.0, 0.0);
            return float4(sh_rgb, sa * i.col.a);
        }

        // 原版标准砖用的是 tex_floorEdgeDefault 边缘贴图，沿砖厚方向本身是上亮下暗
        // （原版截图实测同一块砖顶边比底边亮约 8%）。这里按砖法线做同样线性渐变，
        // 只做 8%（0.96~1.04）：原版砖面是靠 _TileTex 的大理石纹撑起来的，不是靠
        // 砖内的明暗斜坡——斜坡再大就成了“每块砖自带渐变”，和原版不是一回事。
        float2 nrm = float2(-d1.y, d1.x);
        float ny = clamp(dot(p, nrm) / max(w, 1e-4), -1.0, 1.0);
        float3 body = base_rgb * (0.96 + 0.08 * (ny * 0.5 + 0.5));
        // 入口端细暗带：原版砖贴图距入口约 10% 砖长有一道约 3% 宽的暗带
        // （材质参数 _Inset / _InsetA / _InsetB = 0 / 0.34 / 0.94，编辑器原图 4 倍可直接量到）。
        float de = L - dot(p, d1);
        float band = 1.0 - smoothstep(0.009 * sc, 0.026 * sc, abs(de - 0.10 * sc));
        body *= (1.0 - 0.09 * band);
        // 6.287 砖缝：原版两块砖的端面重合处是一条 2 px、比砖面暗 ~42% 的硬暗线
        //   （实测 x=1200 处 70/83 vs 砖面 122；亮度剖面见 temp\seam_prof.py）。
        //   端面在 dot(p,d1)=±L，每块砖在自己的两端各压 22% ⇒ 相邻两块叠起来 ≈ -39%。
        //   外轮廓那圈 -16% 由投影裙边负责，两者分工，不再用同一条 ring 硬凑。
        float de_end = L - abs(dot(p, d1));
        float endband = 1.0 - smoothstep(0.0, 0.018 * sc, de_end);
        body *= (1.0 - 0.45 * endband);
        float4 c;
        if (style == 1 || style == 2 || style == 3 || style == 5) {
            // SRC: floormesh_ps 主路径 —— 非 Standard 风格的边缘贴图是**整面乘算**的：
            //   `rim = sample(_MainTex, uv) * _Tint`，`color = tileBlend * min(rim*_ShadowTune + perlin^3, 1)`
            // 而 FloorMesh.cs:539-552 里 uv.y 是按「离外轮廓的缩进量 / width」递减的
            // （外轮廓 uv.y = 1，往里逐环减小），所以这张竖直渐变贴图 = 面内到边界的距离函数：
            // 越靠边越亮、越往砖心越暗。这正是原版 Neon 那种「亮描边 + 黑砖心」的成因，
            // 不是「实心轨道色 + 一圈亮边」。
            //   贴图实测（assets\textures）：neon_edge 2×128 均值 36.8、0→255 线性；
            //   neonLight_edge 128→255；basic_edge 均值 219.1（近纯白）；minimal_edge 全 255。
            // 实测：贴图是 2×128，竖直方向就是从 0 线性到 255 的**整条斜坡**，
            // 采样坐标 v2.y = 「离外轮廓的距离 / width」（FloorMesh.cs:539 `list5 =
            // {0, insetDistance0, insetDistance1, insetDistance2, 0}`，外轮廓 =1、往里递减），
            // 所以理论上斜坡应铺满整个半厚。**但直接换成 dist_in/w 后整条轨道几乎全黑**
            // （均值 21.81→21.11、p99 98→84），说明我们网格里 w 与 uv.y 的口径和原版不等价
            // （原版 uv.y 是“缩环编号/width”，我们的 d 是到砖轮廓的距离，且砖是 L≈1 的长条，
            //  绝大多数点最近边是长边，t_in 只在 22px 厚度上变化）。
            // 先保留 0.24 亮带的经验值，等把 FloorMesh.cs 的 5 环 uv 表按环算出来再接。
        // **6.234**：上面这条「uv.y 只跟 |local.y| 有关」在放大图上被否掉了 —— `crop_ramp8656.jpg`
        //   原版每块砖是一圈**闭合圆角矩形亮线**（两端也亮、四个角圆弧），不是「只有上下两条线」。
        //   原因：FloorMesh 还有一圈 `cornerRadius` 环 + `_AbsoluteInset=1`，实际 uv.y 走的是
        //   「沿法线到轮廓的缩进 / width」，所以仍要按「到最近轮廓的距离」算；真正把线画粗的是
        //   下面 neon_edge 的剖面（旧代码把 10..63 行当 233→0 直线，放大 3 倍）。
        float dist_in = max(-d, 0.0);
        float ramp;
            // SRC: FloorMesh.cs:539-551 —— uv.y = 1 - inset/width，外轮廓 1、砖心 0；
            //   width 就是从轮廓到砖心的距离（≈ half_ext.y，即半厚）。
            //   贴图实测（assets\textures，Unity 的 v=1 对应 PNG 首行）：
            //   neon_edge 2×128 —— y0..9 = 255 饱和、y10..62 线性 233→0、y63..127 = 0。
            //   即「饱和 7.8% + 衰减到 49% 处归零」，不是从头到尾的线性斜坡；
            //   旧实现按 0.24*sc 的线性 ramp 会画成 3~4px 的宽亮带，原版只有 1px 级细线。
            // **6.53 修正：这里原来是反的。**
            // FloorMesh.cs:539-551 的 uv.y = 1 - inset/width —— 外轮廓处 inset=0 ⇒ uv.y=1，
            // 砖心处 inset=width ⇒ uv.y=0。我们的 dist_in 就是 inset（到最近轮廓的距离），
            // 旧写法 `dist_in/half` 让**外轮廓=0、砖心=1**，正好把 neon_edge 那条
            // 「外圈饱和 255 → 往里衰减到 0」的斜坡倒过来：砖心全亮、边缘全黑，
            // 于是 Neon 砖被画成实心亮块（84 s 看起来像"白砖"，原版是"亮描边 + 黑砖心"）。
            // **6.60 修正：分母口径。**
            // FloorMesh.cs:539 的 width 是「外轮廓到砖心的缩进距离」= 砖半厚；
            // 本 PS 里砖半厚就是 w = 0.28*sc（L265），而 i.half_ext.y = 0.95*sc*dim_wid 是
            // quad 的长轴半长（6.58 探针：两者差 3.4 倍）。旧分母取 half_ext.y ⇒
            // dist_in/half 最大只到 0.28/0.95 = 0.295，ypx 最大 37.5，
            // 砖心 ramp 仍 = (233-27.5*4.4808)/255 = 0.43（≈110/255），
            // 于是 Neon 砖「整面偏亮、没有暗心」，84.0 内部实测 130–255 与这一条吻合。
            const float uv_y = 1.0 - saturate(dist_in / max(w, 1e-4));   // 1 = 外轮廓, 0 = 砖心
            if (style == 1) {
                // SRC 6.233 逐行真值（temp\o865_art9\tex_MainTex.png = neon_edge 2x128 实采样）：
                //   RGB 是白色乘数，alpha 全 255；行号 y（Unity v=1 → PNG row0）：
                //     y  0..9  = 241,241,246,250,255,255,255,255,255,255  → 饱和
                //     y 10..17 = 233→66 陡降（-23.86/行）
                //     y 18..62 = 66→1 缓慢衰减（18:66 25:48 32:31 40:15 50:5 62:1）
                //     y 63..127= 0（内半纯黑）
                //   旧实现把 10..63 当成 233→0 的直线，于是 y=20 处给 0.74（真值 0.235）——
                //   亮带被放大约 3 倍，这就是「我方亮带 4–10px、原版 1–2px」的直接原因。
                const float ypx = (1.0 - uv_y) * 127.0;
                if (ypx <= 9.0) ramp = 1.0;
                else if (ypx >= 63.0) ramp = 0.0;
                else if (ypx <= 17.0) ramp = saturate((233.0 - (ypx - 10.0) * 23.857) / 255.0);
                else if (ypx <= 25.0) ramp = lerp(0.2588, 0.1882, (ypx - 17.0) / 8.0);
                else if (ypx <= 32.0) ramp = lerp(0.1882, 0.1216, (ypx - 25.0) / 7.0);
                else if (ypx <= 40.0) ramp = lerp(0.1216, 0.0588, (ypx - 32.0) / 8.0);
                else if (ypx <= 50.0) ramp = lerp(0.0588, 0.0196, (ypx - 40.0) / 10.0);
                else ramp = lerp(0.0196, 0.0039, (ypx - 50.0) / 12.0);
            } else if (style == 2) {
                // neonLight_edge：外轮廓 255 → 砖心 128 的线性斜坡
                ramp = 0.5 + 0.5 * uv_y;
            } else if (style == 3) {
                ramp = 219.1 / 255.0;                                        // basic_edge: 近纯白平色
            } else {
                ramp = 1.0;                                                  // minimal_edge: 全 255
            }
            c = float4(base_rgb * ramp, i.col.a * fill_a);
        } else if (style == 4) {
            // Gems (=4，与 ADOFAI TrackStyle 顺序一致)：砖体贴 tex_gem，这里用棱面高光近似
            float border_w = 0.055 * sc;
            float border_t = smoothstep(-border_w - aa, -border_w + aa, d) * fill_a;
            float bevel_t = smoothstep(-0.12 * sc - aa, -0.12 * sc + aa, d) * (1.0 - border_t);
            float3 body = lerp(base_rgb, lerp(base_rgb, float3(1.0, 1.0, 1.0), 0.30), bevel_t);
            c = float4(lerp(body, base_rgb * 0.40, border_t), i.col.a * fill_a);
        } else {
            // Standard (0)：贴图填充 + 外圈暗环。
            // 6.290 按实测标定（temp\edge_prof.py，原版 x=1300 竖直剖面）：
            //   上缘 1 行硬跳变 → 67，随后 y495..497 = 67/71/74 的 **~3 px 暗环**（-45%），
            //   y498 起进砖面 115..124。旧实现是 0.035*sc(≈5.7 px) 的 -20% 软边，
            //   再叠上 2.4 px 的 aa 斜坡 ⇒ 8 px 糊坡、且没有那圈暗环。
            //   现在：暗环宽 0.018*sc(≈3 px)、压到 0.57，边缘只用 taa 抗锯齿。
            float border_w = 0.018 * sc;
            float border_t = smoothstep(-border_w - taa, -border_w + taa, d) * fill_a;
            c = float4(lerp(body, body * 0.57, border_t), i.col.a * fill_a);
        }
        return c;
    } else if (i.shape < 1.5) {
        float r_core = i.corner_r;
        float r_max = min(i.half_ext.x, i.half_ext.y);
        float dist = length(i.local);
        float d = dist - r_core;
        float core = 1.0 - smoothstep(-aa, aa, d);
        float edge_fade = 1.0 - smoothstep(r_core, r_max, dist);
        float glow = exp(-max(d, 0.0) * 8.5) * 0.48 * edge_fade * edge_fade;
        float4 c = i.col;
        c.rgb = lerp(c.rgb, float3(1.0, 1.0, 1.0), core * 0.25);
        c.a *= saturate(core + glow);
        return c;
    } else if (i.shape < 2.5) {
        float r_ring = i.corner_r;
        float d = abs(length(i.local) - r_ring) - 0.018;
        float ring_a = 1.0 - smoothstep(-aa, aa, d);
        float4 c = i.col;
        c.a *= ring_a;
        return c;
    } else if (i.shape < 3.5) {
        // Procedural SDF on-tile event icons (u in [-1, 1])
        float2 u = i.local / max(i.half_ext, 0.0001);
        float icon_id = i.corner_r;
        float d = 1.0;

        if (icon_id < 1.5) {
            // 1: Twirl (circular arc + twin arrow heads)
            float r = length(u);
            float ring = abs(r - 0.54) - 0.13;
            float gap = abs(u.y) - 0.16;
            float arc = max(ring, -gap);
            float2 a1 = u - float2(0.54, 0.16);
            float tri1 = max(abs(a1.x) * 0.85 + a1.y * 0.7 - 0.22, -a1.y - 0.06);
            float2 a2 = -(u - float2(-0.54, -0.16));
            float tri2 = max(abs(a2.x) * 0.85 + a2.y * 0.7 - 0.22, -a2.y - 0.06);
            d = min(arc, min(tri1, tri2));
        } else if (icon_id < 2.5) {
            // 2: Speed Up >>
            float2 p1 = u - float2(-0.24, 0.0);
            float c1 = max(abs(p1.x - 0.22 + abs(p1.y) * 0.85) - 0.11, abs(p1.y) - 0.55);
            float2 p2 = u - float2(0.24, 0.0);
            float c2 = max(abs(p2.x - 0.22 + abs(p2.y) * 0.85) - 0.11, abs(p2.y) - 0.55);
            d = min(c1, c2);
        } else if (icon_id < 3.5) {
            // 3: Speed Down <<
            float2 p1 = u - float2(-0.24, 0.0);
            float c1 = max(abs(-p1.x - 0.22 + abs(p1.y) * 0.85) - 0.11, abs(p1.y) - 0.55);
            float2 p2 = u - float2(0.24, 0.0);
            float c2 = max(abs(-p2.x - 0.22 + abs(p2.y) * 0.85) - 0.11, abs(p2.y) - 0.55);
            d = min(c1, c2);
        } else if (icon_id < 4.5) {
            // 4: ThreePlanets (3 dots)
            float d1 = length(u - float2(0.0, 0.45)) - 0.21;
            float d2 = length(u - float2(-0.42, -0.28)) - 0.21;
            float d3 = length(u - float2(0.42, -0.28)) - 0.21;
            d = min(d1, min(d2, d3));
        } else if (icon_id < 5.5) {
            // 5: TwoPlanets (2 dots)
            float d1 = length(u - float2(-0.36, 0.0)) - 0.23;
            float d2 = length(u - float2(0.36, 0.0)) - 0.23;
            d = min(d1, d2);
        } else if (icon_id < 6.5) {
            // 6: MoveCamera (camera body + lens cutout)
            float body = sd_box(u + float2(0.0, 0.06), float2(0.64, 0.42), 0.10);
            float top_bump = sd_box(u - float2(0.0, 0.42), float2(0.26, 0.14), 0.05);
            float lens = length(u + float2(0.0, 0.06)) - 0.23;
            d = max(min(body, top_bump), -lens);
        } else {
            // 7: Pause ||
            float2 pu = float2(abs(u.x) - 0.28, u.y);
            d = sd_box(pu, float2(0.14, 0.56), 0.04);
        }

        float iaa = max(0.06, aa * 4.5);
        float alpha = 1.0 - smoothstep(-iaa, iaa, d);
        float4 c = i.col;
        c.a *= alpha;
        return c;
    } else if (i.shape < 4.5) {
        // HUD rounded translucent card (pixel space)
        float2 p = i.local * i.half_ext;
        float d = sd_box(p, i.half_ext - 1.0, i.corner_r);
        float fill_a = 1.0 - smoothstep(-0.75, 0.75, d);
        float border_t = smoothstep(-1.75, -0.25, d) * fill_a;
        float4 c = lerp(i.col, i.bcol, border_t);
        c.a *= fill_a;
        return c;
    } else if (i.shape < 5.5) {
        // HUD 5x7 bitmap glyph
        float2 uv = i.local * 0.5 + 0.5;
        int col = clamp(int(floor(uv.x * 5.0)), 0, 4);
        int row = clamp(int(floor(uv.y * 7.0)), 0, 6);
        uint bits0 = i.glyph_bits.x;
        uint bits1 = i.glyph_bits.y;
        uint bit = (row < 4) ? ((bits0 >> (row * 5 + col)) & 1u) : ((bits1 >> ((row - 4) * 5 + col)) & 1u);
        if (bit == 0u) discard;
        return i.col;
    } else {
        // 16x8 bitmap half-glyph (2 rows per uint32 in glyph_bits.xyzw)
        float2 uv = i.local * 0.5 + 0.5;
        int col = clamp(int(floor(uv.x * 16.0)), 0, 15);
        int row = clamp(int(floor(uv.y * 8.0)), 0, 7);
        uint word = (row < 2) ? i.glyph_bits.x : ((row < 4) ? i.glyph_bits.y : ((row < 6) ? i.glyph_bits.z : i.glyph_bits.w));
        uint row_bits = ((row & 1) == 0) ? (word & 0xFFFFu) : (word >> 16);
        uint bit = (row_bits >> col) & 1u;
        if (bit == 0u) discard;
        return i.col;
    }
}
)HLSL";

// 0..255 → 0..1 的查表。和 `v/255.0f` 逐位相同（编译器按 IEEE 正确舍入算常量），
// 但省掉每块砖 8 次浮点除法（几十万块砖时这是实打实的几十个周期/砖）。
struct ByteToUnit { float v[256]; };
constexpr ByteToUnit make_byte_to_unit() {
    ByteToUnit b{};
    for (int i = 0; i < 256; ++i) b.v[i] = static_cast<float>(i) / 255.0f;
    return b;
}
constexpr ByteToUnit kByteToUnit = make_byte_to_unit();

inline void unpack_rgba(uint32_t abgr, float out[4]) {
    out[0] = kByteToUnit.v[(abgr >> 0) & 0xFF];
    out[1] = kByteToUnit.v[(abgr >> 8) & 0xFF];
    out[2] = kByteToUnit.v[(abgr >> 16) & 0xFF];
    out[3] = kByteToUnit.v[(abgr >> 24) & 0xFF];
}

constexpr uint16_t kGlyphWan[16] = {
    0x00C0, 0x0180, 0xFFFE, 0xC006, 0x6003, 0x1FF8, 0x0000, 0x0000,
    0x7FFE, 0x0660, 0x0660, 0x0660, 0x6630, 0x6630, 0x6618, 0x7C0E
};
constexpr uint16_t kGlyphMei[16] = {
    0x0C30, 0x0660, 0x7FFE, 0x0180, 0x0180, 0x3FFC, 0x0180, 0x0180,
    0xFFFF, 0x0180, 0x0180, 0x7FFE, 0x03C0, 0x0660, 0x1C38, 0xF00F
};

struct PostConstants {
    float time_sec;
    float inv_w;
    float inv_h;
    float bloom_int;
    float bloom_r, bloom_g, bloom_b;
    float tile_x, tile_y;
    float grayscale;
    float sepia;
    float invert;
    float contrast;
    float posterize;
    float aberration;
    float blur;
    float vhs;
    float glitch;
    float fisheye;
    float waves;
    float pixelate;
    float grain;
    float ws_flags;   // 6.179：WideScreen H(+1) / V(+2) 打包，腾一个 DWORD 给 flash_pack
    float vignette;
    float hue_rotate;
    float bloom_thresh;
    float scroll_x;
    float scroll_y;
    // CameraFilterPack_Blur_Movie（按反编译 shader 复刻）：UV 步长 / 亮度增益 / 开关
    float blur_tex_x;
    float blur_tex_y;
    float blur_step;
    float blur_gain;
    float bcs_pack;    // BrightContrastSaturation: bit30=on, [0..9]=B*100, [10..19]=S*100, [20..29]=C*100; blur_movie packed in ws_flags bits3..4
    float copy_mode;   // 1 = 只做降采样拷贝（Blur_Movie 的 1/FastFilter pass）
    float mars_pack;   // TV_PlanetMars（fade*1000 << 16 | dist*1000）；use_half 改打包到 ws_flags+4
    // CameraFilterPack_TV_Chromatical2（色差）：_Value / Fade / ZoomFade / ZoomSpeed
    float chroma_on;
    float chroma_a;
    float chroma_fade;
    float chroma_zoom;
    float chroma_speed;
    // CameraFilterPack_Noise_TV_3（电视雪花）：开关 / Fade / Fade_Additive / Fade_Distortion
    float tvn_on;
    float tvn_fade;
    float tvn_add;
    float tvn_dist;
    float tvn_time;   // 组件自己的累计时间（原版 _TimeX），不是全局 t
    // VideoBloom 亮部靶（352×198 级）：靶 texel 尺寸 + 是否可用（0 = 该帧没跑 bright-pass）
    float bloom_tex_x;
    float bloom_tex_y;
    float bloom_on;
    float show_bloom;  // 调试：1 = 直接把亮部靶放大输出（查靶内容用）
    // CameraFilterPack_Glow_Glow_Color / Glow_Glow（HORB0038）：UV 偏移 = Amount*FastFilter/屏宽
    float glow_on;
    float glow_off;
    float glow_thr;
    float glow_prec;
    float glow_int;
    float glow_r;
    float glow_g;
    float glow_b;
    // CameraFilterPack_TV_ARCADE（arcade_1.asm）：开关 / _Distortion / _TimeX
    float arcade_on;
    float arcade_d;
    float arcade_time;
    // TV_WideScreen：Size 与 Smooth 打包成两个 float（每个轴一个）——
    // 根签名总上限 64 DWORD（63 个常量 + 1 个描述符表），不能再开新槽。
    //   ws_h = (size_h + 1) + 1000*smooth_h   （size 的 -1 哨兵用 +1 保住）
    float ws_h;
    float ws_v;
    // 6.179：HallOfMirrors 下整屏 Flash 平面不参与 camRT 累积，改在最终合成之后叠加。
    //   打包进 1 个 DWORD（根签名只剩这 1 个空位）：
    //     bit0..7 = alpha，bit8..15 = R，bit16..23 = G，bit24..31 = B（都是 0..255）
    float flash_pack;
    // CameraFilterPack_Blur_BlurHole（CameraFilterPack_BlurHole_1.asm）
    float bh_on;
    float bh_size;
    float bh_radius;
    float bh_spot;
    float bh_cx;
    float bh_cy;
    float bh_alpha;
    float bh_alpha_in;
    // CameraFilterPack_TV_Old_Movie_2（CameraFilterPack_TV_Old_Movie_2_1.asm）
    float om2_on;
    float om2_time;
    float om2_fps;
    float om2_contrast;
    float om2_burn;
    float om2_scenecut;
    float om2_fade;
    // CameraFilterPack_Blur_Radial（blur_radial_1.asm，16-tap）
    float rad16_int;
    float rad16_mx;
    float rad16_my;
    // CameraFilterPack_Gradients_Therma / NeonGradient（therma_1.asm / neon_1.asm）
    float gtherma_on;
    float gtherma_switch;
    float gtherma_fade;
    float gneon_on;
    float gneon_switch;
    float gneon_fade;
    float display_dim;
};

const char* POST_SHADER_SRC = R"HLSL(
cbuffer PostCB : register(b0) {
    float time_sec;
    float inv_w;
    float inv_h;
    float bloom_int;
    float bloom_r;
    float bloom_g;
    float bloom_b;
    float tile_x;
    float tile_y;
    float grayscale;
    float sepia;
    float invert;
    float contrast;
    float posterize;
    float aberration;
    float blur;
    float vhs;
    float glitch;
    float fisheye;
    float waves;
    float pixelate;
    float grain;
    float ws_flags;   // 6.179：WideScreen H(+1) / V(+2) 打包，腾一个 DWORD 给 flash_pack
    float vignette;
    float hue_rotate;
    float bloom_thresh;
    float scroll_x;
    float scroll_y;
    float blur_tex_x;
    float blur_tex_y;
    float blur_step;
    float blur_gain;
    float bcs_pack;    // BrightContrastSaturation: bit30=on, [0..9]=B*100, [10..19]=S*100, [20..29]=C*100; blur_movie packed in ws_flags bits3..4
    float copy_mode;
    float mars_pack;
    float chroma_on;
    float chroma_a;
    float chroma_fade;
    float chroma_zoom;
    float chroma_speed;
    float tvn_on;
    float tvn_fade;
    float tvn_add;
    float tvn_dist;
    float tvn_time;
    float bloom_tex_x;
    float bloom_tex_y;
    float bloom_on;
    float show_bloom;
    float glow_on;
    float glow_off;
    float glow_thr;
    float glow_prec;
    float glow_int;
    float glow_r;
    float glow_g;
    float glow_b;
    float arcade_on;
    float arcade_d;
    float arcade_time;
    float ws_h;
    float ws_v;
    float flash_pack;   // 6.179：HOM 下整屏 Flash 改在最终合成后叠加（打包 RGBA8）
    float bh_on;
    float bh_size;
    float bh_radius;
    float bh_spot;
    float bh_cx;
    float bh_cy;
    float bh_alpha;
    float bh_alpha_in;
    // CameraFilterPack_TV_Old_Movie_2（CameraFilterPack_TV_Old_Movie_2_1.asm）
    float om2_on;
    float om2_time;
    float om2_fps;
    float om2_contrast;
    float om2_burn;
    float om2_scenecut;
    float om2_fade;
    // CameraFilterPack_Blur_Radial（blur_radial_1.asm，16-tap）
    float rad16_int;
    float rad16_mx;
    float rad16_my;
    // CameraFilterPack_Gradients_Therma / NeonGradient（therma_1.asm / neon_1.asm）
    float gtherma_on;
    float gtherma_switch;
    float gtherma_fade;
    float gneon_on;
    float gneon_switch;
    float gneon_fade;
    float display_dim;
};

Texture2D gScene : register(t0);
Texture2D gBlur  : register(t1);
Texture2D gNoise : register(t2);
Texture2D gBloom : register(t3);
// 6.89：背景装饰层。scene_rt_ 只含前景（清晰透明底），bg_rt_ 是背景色 + bg 装饰，
// 最终画面 = fg 盖在 bg 上（straight-alpha over，关联性成立，与旧的"先铺背景色再画"等价）。
Texture2D gSceneBg : register(t4);
// 6.176：两段后处理的中间靶（合成+滤镜+Arcade+Glow 之后）。第二段与亮部靶都从这张图取样。
Texture2D gPost : register(t5);
SamplerState gSamp : register(s0);
SamplerState gNoiseSamp : register(s1);

// 6.89b：**滤镜必须看"合成后的画面"，不能直接采样 scene**。
// 原版每个滤镜都是一次 Blit，输入是上一步的输出 —— 背景层早就在里面了。
// 拆层后 scene_rt_ 只剩透明前景，任何直接 gScene.Sample() 的滤镜都会读到"没背景的暗图"：
// 174 s 的 Blur_Movie（Factor=20000，权重 w=1+gain*c³ 逐通道）就是这么把灰画面染成纯绿
// （实测 R=B=50 / G=138）的。这里统一走 SceneCol()。
float3 SceneColAt(float2 p) {
    float2 cp = clamp(p, 0.0, 1.0);
    float4 s = gScene.SampleLevel(gSamp, cp, 0.0);
    return s.rgb + gSceneBg.SampleLevel(gSamp, cp, 0.0).rgb * (1.0 - s.a);
}

// Legacy Aberration 需在 Blur 之前作用于采样源，防止 Blur 后再覆写未模糊的 R/B 导致色度分裂（粉红砖/绿边）
float3 SceneColAber(float2 p) {
    float3 c = SceneColAt(p);
    if (abs(aberration) > 1e-6 && !(chroma_on > 0.5 && chroma_a >= 0.0)) {
        c.r = SceneColAt(p + float2(aberration, 0.0)).r;
        c.b = SceneColAt(p + float2(0.0, aberration)).b;
    }
    return c;
}

struct PostVSOut {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

PostVSOut PostVS(uint vid : SV_VertexID) {
    PostVSOut o;
    float2 uv = float2((vid << 1) & 2, vid & 2);
    o.pos = float4(uv.x * 2.0 - 1.0, 1.0 - uv.y * 2.0, 0.0, 1.0);
    o.uv = uv;
    return o;
}

float hash21(float2 p) {
    p = frac(p * float2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return frac(p.x * p.y);
}

// EXACT：CameraFilterPackLegacy_Film_Grain_p1.asm（ps_4_0，temp\ov\sh\）
//   add  r0.xy = v0.xy + 4
//   mul  r0.x  = r0.x*r0.y ; mul r0.x *= cb0[2].x        (_TimeX)
//   mul  r0.xyz= r0.x * (10, 0.769231, 0.081301)          (10, 10/13, 10/123)
//   round_ni r0.yz                                            (round，不是 floor)
//   mad  r0.x = r0.x - 13*r0.y ; r0.y = r0.x0 - 123*r0.z
//   add  +1 ; mul 乘积 ; mul *100 ; round_ni ; mad -0.01     ⇒ mod 0.01 → [0,0.01)
//   add  -0.005                                              ⇒ n ∈ [-0.005, 0.005)
//   mad  o = n * cb0[2].y + src                              (_Intensity)
// 组件侧 ffxSetFilterPlus.cs:137-139 `case Filter.Grain: Value = 32f*fIntensity`
//   ⇒ 幅度 = 0.005 * 32 * fIntensity = 0.16 * fIntensity（我们的 grain 就是 fIntensity）
// ⚠ 结论：Film_Grain 是**零均值 ±0.005*Value**（grain=1.11 时 ±0.178），不是正偏置——
//   之前把 asm 里的 "0.995" 当成上界是误读，末尾 `add -0.005` 已经把区间压回 ±0.005。
float filmGrain(float2 uv) {
    // 逐指令复刻 temp\ov\sh\CameraFilterPackLegacy_Film_Grain_p1.asm（ps_4_0）：
    //   t   = (uv.x+4)*(uv.y+4) * cb0[2].x            ; cb0[2].x = _TimeX（0..100 循环）
    //   f1  = floor(t*0.769231)  f2 = floor(t*0.081301)
    //   a   = t*10 - f1*13   + 1
    //   b   = t*10 - f2*123  + 1
    //   x   = a*b
    //   h   = x - floor(x*100)*0.01 - 0.005           ; 末尾 `add r0.x, r0.x, l(-0.005000)`
    //   o   = src + h * cb0[2].y                      ; cb0[2].y = _Value = 32*fIntensity
    // ⚠ 指令是 `round_ni`（就近取整），不是 floor：h ∈ [-0.005, 0.005)。
    // ⚠ 6.69 实测：把这条哈希链**逐指令照搬**到 HLSL（round 版）后画面反而塌掉
    //   （83.0 整帧均值 14.06 → 3.10，暗区 std 4.12、p99 4）——float32 下
    //   x = a*b ≈ 10²~10⁴，再乘 100 后超出 24-bit 尾数精度，`x - round(x*100)*0.01`
    //   恒等于 -0.005，全屏退化成常数偏置。所以这条链不能当"白噪声源"用，
    //   只能复刻**幅度口径**（±0.005*_Value = ±0.16*fIntensity），图案用 hash21。
    float tx = fmod(time_sec, 100.0);
    return (hash21(uv * 512.0 + frac(tx * 37.0)) * 2.0 - 1.0) * (0.16 * grain);
}
// SRC: temp\adofai_src\VideoBloom.cs（ffxBloomPlus 只改 Threshold / MasterAmount / Tint，
//      其余字段保持类默认：MediumAmount=1、LargeAmount=0、KernelSize=50、MediumKernelScale=1、
//      BlendMode=Add）。OnRenderImage 的算法逐步为：
//        num = 198/sourceHeight          → 中间靶 = (num*W, num*H)，1080p 即 352×198
//        radius = KernelSize*MediumKernelScale*num = 50*1*0.1833 = 9.17（以中间靶像素为单位）
//        BloomBlit：迭代次数 = (int)videoBlurGetMaxScaleFor(radius)，radius<10 时
//          scale=0.1*radius*1.468417=1.346 → 1 次整迭代 + 分数部分 0.346 的最后一击；
//          每次迭代采样偏移 = (±num4*1.3333, num4*1/3, num4*1/3, -num4*1.3333)，num4 *= 1.4142135
//        combine(Add)：dst = src + MediumBloom * (0.5*MasterAmount*MediumAmount)
// 结论：原版 bloom 是 **线性** 亮部提取 + 广域平均 + 1.625 倍相加（Master=3.25 时），
// 不是超线性平方。旧实现平方后暗部（0.05~0.15 的点阵/雾）几乎不出光，5s 段整屏比原版暗 10×。
// 核的真实形状（6.54）：vbloom_0 是**顶点**着色器，它按 Param0 直接算 4 个对角 UV：
//   o1.zw = uv + texel.xy*( x0, y0)   x0 = num4*1.3333 = 12.222, y0 = num4/3 = 3.0556
//   o2.zw = uv + texel.xy*( x1, y1)   x1 = num4/3      = 3.0556, y1 = -num4*1.3333 = -12.222
// 即「4 个点组成的旋转方环」，在中间靶上是半径 = sqrt(12.222²+3.056²) = 12.6 texel，
// 换成全分辨率 = 12.6 * 5.45 = 68.7 px（vbloom_1 的 PS：center*0.182 + 4 taps*0.2045，
// 权重和 = 1）。pass1 再做 lerp(blur, blur(半径*1.414), 0.346)。
// 旧实现用 8px/20px 两环 —— 半径比真实值小 6~8 倍，于是亮描边被 bloom 顶到 255 饱和、
// 40px 宽的砖心却一点光吃不到（84.3 我们砖心 5~50，原版 136）。这是「砖心黑、边爆白」的成因。
// ⚠ 执行顺序：原版 bloom 是相机上独立的 VideoBloom 组件，位于滤镜链**之后**。
//   证据：84.0 s 谱面 `4115 Grayscale intensity:100`，`gray_1.asm` 为
//   `o = _Intensity*(lum - c) + c`，_Intensity=1 ⇒ 画面直接变全灰；
//   但原版同刻是"灰阶底 + 红色泛光"（`Bloom(777, ff0000ff)`），说明红色是在去色**之后**叠上去的。
//   旧实现把 bloom 放在 Grayscale 之前，红色被去色吃掉 → 我们 84.0 只剩灰。
// 亮部提取一次（VideoBloom pass2 的 bright-pass 等价物）。
// 关键：原版的 bloom 源不是"干净场景"，而是**滤镜链之后的画面**（VideoBloom 是相机上的
// 第 N 个 image effect，OnRenderImage 收到的是前面 Grayscale/Grain/Vignette 的输出）。
// 所以颗粒噪点会先进 bright-pass 再被模糊：离屏靶只有 352x198，一个靶像素 ≈ 5.45x5.45
// 全分辨率像素的平均 ⇒ 靶上的 max(g+n-th,0) 是**整流**过的，E[max(g+n-th,0)] > max(g-th,0)。
// 这就是原版 84.0「灰阶底 + 大片红噪雾」的来源。
// 6.62：这里不再逐 tap 现算，改由独立的 bright-pass 写 352×198 靶（见 PostPS 的
//   copy_mode>1.5 分支）。理由：原版的盒平均是**硬件降采样**做的，一个靶像素真的是
//   5.45×5.45 全屏像素的平均 ⇒ 整流 (max(·-th,0)) 发生在平均**之后**；逐 tap 现算
//   + 单点噪声永远得不到那种"整屏连续红雾"，只能得到椒盐。

// CameraFilterPack_Glow_Glow_Color / Glow_Glow（HORB0038）
// SRC: il_all.txt:15887（组件 IL）+ ggc_1/ggc_2/ggc_3/ggc_4.asm
//   OnRenderImage（FastFilter>1 分支）：RT 尺寸 = 屏幕/FastFilter（1080p 下 480×270）
//     Blit(src→A, 水平 3-tap) → Blit(A→B, 垂直 3-tap) → Blit(B→A, 水平) →
//     _Amount *= 2 → Blit(A→B, 垂直) → Blit(B→A, 水平)
//     => 横向/纵向各 3-tap 各两轮，偏移 off = _Amount / (屏宽/FastFilter) 的 UV
//   ggc_4（mask）：w = sat((dp3(rgb,0.33) - _Value1) / _Value3)；mask = w²(3-2w)
//   ggc_2（合成）：o = src + mask*_Value2*_GlowColor
// ⚠ 84 s 的 `Glow_Glow_Color` Amount=2000、FastFilter=4 ⇒ off = 2000/480 = 4.17 UV，
//   **远大于 1 ⇒ 每个 tap 都被 clamp 到屏幕边缘**，两轮之后 ≈ 80/81 的边界色 + 1/81 的中心色，
//   所以整屏是同一个颜色（这就是"均匀红雾、没有纯黑像素"的来源）。
float3 GlowOne(float2 uvp, float offv, float thr, float prec, float inten, float3 rgb) {
    if (inten <= 0.0 || offv < 0.001) return float3(0.0, 0.0, 0.0);
    float2 o = float2(offv, offv);
    float3 b = 0.25 * (SceneColAt(clamp(uvp + float2(0.0, -o.y), 0.0, 1.0))
                     + SceneColAt(clamp(uvp + float2(0.0,  o.y), 0.0, 1.0))
                     + SceneColAt(clamp(uvp + float2(-o.x, 0.0), 0.0, 1.0))
                     + SceneColAt(clamp(uvp + float2( o.x, 0.0), 0.0, 1.0)));
    float3 center = SceneColAt(uvp);
    float3 g = b * (80.0 / 81.0) + center * (1.0 / 81.0);
    float lum = dot(g, float3(0.330, 0.330, 0.330));
    float w = saturate((lum - thr) / max(prec, 1e-4));
    float m = w * w * (3.0 - 2.0 * w);
    return m * inten * rgb;
}

float3 GlowAdd(float2 uvp) {
    if (glow_on < 0.5) return float3(0.0, 0.0, 0.0);
    return GlowOne(uvp, glow_off, glow_thr, glow_prec, glow_int, float3(glow_r, glow_g, glow_b));
}

// 6.174：bloom 核半径（**靶 texel**，352×198 那张靶）。1.0 = 严格照 VideoBloom.cs 的 ±1.3333/±0.3333 五点。
#define BLOOM_RAD_TEXEL 1.0

// 6.188：ARCADE 在原版跑在**线性空间**（Unity Linear 色彩空间：整条 CameraFilterPack 链
//   处理的都是 linear 值，最后由屏幕做 linear→sRGB 编码）。我方整条链是 sRGB 值，
//   同一串算术直接作用在 sRGB 上会「暗一档」：
//   86.5 实测 我方 arcade 开 G25.6 / 关 G37.8（原版 39.3）⇒ 进 arcade 前解码、出来再编码。
float3 SrgbToLin3(float3 c) {
    float3 lo = c / 12.92;
    float3 hi = pow(max((c + 0.055) / 1.055, float3(0.0, 0.0, 0.0)), 2.4);
    return lerp(lo, hi, step(float3(0.04045, 0.04045, 0.04045), c));
}
float3 LinToSrgb3(float3 c) {
    float3 lo = c * 12.92;
    float3 hi = 1.055 * pow(max(c, float3(0.0, 0.0, 0.0)), 1.0 / 2.4) - 0.055;
    return saturate(lerp(lo, hi, step(float3(0.0031308, 0.0031308, 0.0031308), c)));
}

// 6.254：arcade 边缘遮罩 —— 原版是**硬边矩形**（内部 1.0），不是 pow(prod,0.3) 软边。
//   证据（86.7 段，开/关 bloom 两帧逐像素）：x=120 处 bloom 增量恒 0、x=240 处即满值；
//   y=150 一行内部 x∈[240,1680] 完全平坦（11..13），1680 处 11→4 硬跳。
//   三点反解 prod^p：x=120 需 p=0.86、x=240 需 p=0.55 ⇒ 同一帧给不出同一个 p ⇒ 不是幂函数。
//   几何实测：x∈[240,1680]、y∈[26,1054]（1440×1028）⇒ uv 0.125/0.875 / 0.024/0.976，羽化 1.5px。
// 6.259：**改回 asm 原文的软边**。`temp\ov\sh\arcade_1.asm` 第 61-68 行逐指令：
//     r0.z = auv.x*auv.y ; *16 ; *(1-auv.x) ; *(1-auv.y) ; log ; *0.3 ; exp
//   ⇒ m = pow(auv.x*auv.y*16*(1-auv.x)*(1-auv.y), 0.3)。是**宽暗角**，不是硬边矩形：
//   auv=(0.25,0.14) 时 prod=0.36 ⇒ m=0.73；中心 =1。6.254 的"硬边矩形"结论来自
//   86.746/86.810 那对**错相帧**（差 0.064 s，arcade 的 sin/cos 相位已变），已作废。
//   同刻 A/B（86.750）也支持软边：原版 band 横向 28→44 有连续起伏，我方硬边版是常数 21。
float ArcMaskRect(float2 auv, float2 inv_wh) {
    float prod = auv.x * auv.y * 16.0 * (1.0 - auv.x) * (1.0 - auv.y);
    return pow(max(prod, 1e-6), 0.3);
}

float3 AddBloom(float3 c, float2 uvp, float2 texel) {
    if (bloom_int <= 0.02) return c;
    if (bloom_on < 0.5) return c;    // 该帧没跑 bright-pass（例如 NOBLOOM）
    // SRC: VideoBloom.cs:108-173（BloomBlit）
    //   ⚠ 偏移量**不是** KernelSize：C# 里 num4 在 BloomBlit 内部从 1.0 起算（第 114 行），
    //   每次迭代 *=1.4142（第 142 行），所以 5 tap 的偏移恒为 ±1.3333 / ±0.3333 **靶 texel**。
    //   KernelSize(50) 只经 videoBlurGetMaxScaleFor(9.1667)=1.346 决定"迭代几次/末次分数"，
    //   不参与偏移尺度。（旧实现把 rad=9.1667 乘进偏移，采样半径大了 9 倍。）
    //   num4=1.346 ⇒ int=1、分数 0.346 ⇒ 中等 bloom = 0.654*K1 + 0.346*(K1 ⊛ K2)，K2 半径 = 1.4142*K1
    const float kOff = 1.3333334;
    const float kOff2 = 1.0 / 3.0;
    const float2 A1 = float2(kOff * bloom_tex_x, kOff2 * bloom_tex_y);
    const float2 B1 = float2(kOff2 * bloom_tex_x, -kOff * bloom_tex_y);
    const float2 A2 = A1 * 1.4142135;
    const float2 B2 = B1 * 1.4142135;

    #define S(p) gBloom.SampleLevel(gSamp, (p), 0.0).rgb
    #define K1(p) (S(p) * 0.182 \
        + S((p) + A1) * 0.2045 \
        + S((p) + B1) * 0.2045 \
        + S((p) - A1) * 0.2045 \
        + S((p) - B1) * 0.2045)

    // 0.654 + 0.346*0.182 = 0.71697（旧写法漏了 K1⊛K2 的中心项，总和只有 0.937）
    float3 med;
    if (BLOOM_RAD_TEXEL > 1.5) {
        // 6.174：**宽核**模式。IR 证据（VideoBloom.cs:108-173）给出的偏移是 ±1.3333 靶 texel，
        //   但那是 num4 的**起点**：BloomBlit 每迭代 num4*=1.4142，迭代次数由
        //   videoBlurGetMaxScaleFor(KernelSize*MediumKernelScale*num) 决定；num=198/source.height。
        //   只要 source.height 不是 1080（Unity 相机 RT 常是降采样/缩放后的），
        //   KernelSize*num 就会远大于 10，走 0.8*sqrt(r) 分支 ⇒ 迭代 5–8 次 ⇒ 等效半径几十靶 texel。
        //   实测支持宽核：原版 86.5 的绿色光场在**关 bloom** 时列剖面是 3..23..3（自有微光），
        //   开 bloom 后变成 3..93..3，半高宽约 ±0.2 屏宽（≈70 靶 texel）—— 5 tap±1.3 texel 做不出这种扩散。
        //   这里用 3 环 13 tap 的近似高斯，R 由 BLOOM_RAD_TEXEL 给（靶 texel 单位）。
        const float R = BLOOM_RAD_TEXEL;
        const float2 ax = float2(R * bloom_tex_x, 0.0);
        const float2 ay = float2(0.0, R * bloom_tex_y);
        const float2 dg = float2(0.7071 * R * bloom_tex_x, 0.7071 * R * bloom_tex_y);
        #define SW(p) gBloom.SampleLevel(gSamp, (p), 0.0).rgb
        med  = SW(uvp) * 0.24;
        med += (SW(uvp + ax) + SW(uvp - ax) + SW(uvp + ay) + SW(uvp - ay)) * 0.07;
        med += (SW(uvp + dg) + SW(uvp - dg) + SW(uvp + float2(dg.x, -dg.y)) + SW(uvp - float2(dg.x, -dg.y))) * 0.07;
        med += (SW(uvp + ax * 2.0) + SW(uvp - ax * 2.0) + SW(uvp + ay * 2.0) + SW(uvp - ay * 2.0)) * 0.05;
        #undef SW
    } else {
    med = K1(uvp) * 0.71697;
    med += K1(uvp + A2) * (0.346 * 0.2045);
    med += K1(uvp + B2) * (0.346 * 0.2045);
    med += K1(uvp - A2) * (0.346 * 0.2045);
    med += K1(uvp - B2) * (0.346 * 0.2045);
    }
    #undef K1
    #undef S

    // 0.5*MasterAmount*MediumAmount（MediumAmount 恒为 1），再乘 tint
    // 调试：SHOWBLOOM=0.3 只输出 bloom 的**增量本身**（0.3 落在所有早退分支之外，能跑到这里）
    if (show_bloom > 0.25 && show_bloom < 0.35) return med * float3(bloom_r, bloom_g, bloom_b) * (0.5 * bloom_int);
    // 调试哨兵 0.29：只输出模糊后的 med**本身**（不乘 tint/int），与 SHOWBLOOM=4 的靶原值直接对照
    if (show_bloom > 0.21 && show_bloom < 0.23) return float4(med, 1.0);
    return c + med * float3(bloom_r, bloom_g, bloom_b) * (0.5 * bloom_int);
}

// CameraFilterPack/TV_ARCADE（EXACT：temp\ov\sh\arcade_1.asm）
//   几何（arcade_1.asm 前 8 行，逐指令）：
//     w     = (uv-0.5)*2.2
//     wx    = w.x * (1 + (0.2*|w.y|)^2)
//     wy    = w.y * (1 + (0.25*|wx|)^2)
//     q     = (wx,wy)*0.5 + 0.5
//     q     = q*0.92 + 0.04               （4% 内缩）
//     uv'   = saturate(uv + _Distortion*(q - uv))    ← mad_sat，所以 D 按 [0,1] 钳位
//   ⇒ 中心不动、四角外推约 3%，是**桶形/针垫**级别的形变，不是大位移。
float2 ArcadeWarp(float2 uv, float d) {
    float2 w = (uv - 0.5) * 2.2;
    float wx = w.x * (1.0 + (0.2 * abs(w.y)) * (0.2 * abs(w.y)));
    float wy = w.y * (1.0 + (0.25 * abs(wx)) * (0.25 * abs(wx)));
    float2 q = float2(wx, wy) * 0.5 + 0.5;
    q = q * 0.92 + 0.04;
    return saturate(uv + d * (q - uv));
}

float4 PostPS(PostVSOut i) : SV_TARGET {
    // 调试哨兵：**必须落在没有分支的数值区间**（本谱里 < 0.5 的量级没有任何 show_bloom 分支）。
    //   0.11 直接输出背景层 t4 ／ 0.22 输出场景 alpha
    //   （曾用负数 -1/-2/-3…，结果全被下面 "show_bloom < -1.5 输出 alpha" 截胡，白测了三轮）
    if (show_bloom < 0.5) {
        if (show_bloom > 0.21 && show_bloom < 0.23) {
            float a = gScene.Sample(gSamp, i.uv).a; return float4(a, a, a, 1.0);
        }
        if (show_bloom > 0.10 && show_bloom < 0.12) return float4(gSceneBg.Sample(gSamp, i.uv).rgb, 1.0);
    }
    // ⚠ 顺序敏感：bright-pass 用的是 copy_mode = 2.0，必须排在 0.5 分支**之前**，
    //   否则会被下面那条单点降采样拷贝吞掉（6.62 首版就是这么空跑了一轮）。
    // VideoBloom 的 bright-pass + 硬件降采样等价物（写 352×198 靶，post 的 t3）。
    if (copy_mode > 1.5 && copy_mode < 2.8) {
        // SRC: VideoBloom.cs:203-218 —— 源先 Blit 到 2*num2×2*num3（1080p 下 704×396），
        //   再 Blit 到 num2×num3（352×198）。这两级都是 `Graphics.Blit`（bilinear），
        //   在 >2 倍缩小时**不是面积平均**，而是每个目标像素只采到 4 个（2×2）源样本，
        //   大量源像素根本没被读到 —— 白砖线一旦落在采样点上就整值通过。
        // 6.62a：先用 5×5=25 点做"理想面积平均"，结果比原版暗 2.7 倍（84.3 均值 27.3 vs 46.5）。
        //   现在改成与原版同构的 **2×2 子采样**（偏移 ±0.25 靶 texel ⇒ 源上 ±1.36 全屏像素，
        //   间距 2.73 像素，正是 1920→704 的采样间隔）。
        float2 o = float2(bloom_tex_x, bloom_tex_y) * 0.25;
        float2 s0 = i.uv + float2(-o.x, -o.y);
        float2 s1 = i.uv + float2( o.x, -o.y);
        float2 s2 = i.uv + float2(-o.x,  o.y);
        float2 s3 = i.uv + float2( o.x,  o.y);
        // SRC 顺序：Film_Grain 是滤镜链里的一环，VideoBloom 收到的是**已经带噪**的画面，
        // 再经两级 Blit 硬件降采样 ⇒ 颗粒噪声是在**每个源像素**上加、然后被平均掉的（噪声 /2）。
        // 旧实现把一次性噪声加在"靶像素"上（相当于不平均），噪幅大一倍、门限通过率偏低，
        // 84 s 的靶因此只有 0.0184（原版需 0.0756）。
        float3 acc;
        if (copy_mode > 2.2) {
            // 6.176 两段模式：源 = 第一段（滤镜/Arcade/Glow 全做完）落下的 post_rt_，
            //   这里只做与原版同构的 2×2 子采样降采样。
            float2 q0 = i.uv + float2(-o.x, -o.y);
            float2 q1 = i.uv + float2( o.x, -o.y);
            float2 q2 = i.uv + float2(-o.x,  o.y);
            float2 q3 = i.uv + float2( o.x,  o.y);
            acc = 0.25 * (gPost.Sample(gSamp, q0).rgb + gPost.Sample(gSamp, q1).rgb
                        + gPost.Sample(gSamp, q2).rgb + gPost.Sample(gSamp, q3).rgb);
        } else {
        acc = 0.25 * ((gScene.Sample(gSamp, s0).rgb + filmGrain(s0))
                           + (gScene.Sample(gSamp, s1).rgb + filmGrain(s1))
                           + (gScene.Sample(gSamp, s2).rgb + filmGrain(s2))
                           + (gScene.Sample(gSamp, s3).rgb + filmGrain(s3)));
        }
        if (copy_mode < 2.2) {
        acc = lerp(acc, dot(acc, float3(0.300, 0.590, 0.110)).xxx, saturate(grayscale));
        // Glow 在 bloom 之前，所以它也在 bloom 的源里（原版：VideoBloom 收到的是滤镜链输出）
        acc += GlowAdd(i.uv);
        // 6.173：原版 VideoBloom 是滤镜链**之后**的组件（同一台相机的 OnRenderImage 按组件顺序执行），
        //   所以它的输入是"滤镜已经作用过"的画面。86.5 把这点钉死了：
        //     原版 nobloom=1 → 12.3，bloom 开 → 24.5（≈ ×2 = 1+1.11）；
        //     同一帧 nofilter=1 + nobloom=1 → 2.3，而我方场景 = 2.4。
        //   即原版 bloom 吃的是被 Arcade「+0.05 白底 ×m×sc×2.66」抬到 0.048 的画面，
        //   0.048 全部越过 thr=0.01 ⇒ 整帧进靶 ⇒ med≈整帧 ⇒ 加回 +1.11 倍 = 翻倍。
        //   我方旧实现在 raw scene（≈0.016）上先门限，绝大多数像素被砍成 0，于是只加了 +0.3。
        //   ⇒ 门限之前必须把 Arcade 的颜色段做进来（与 renderer.cpp:1349 同式）。
        if (arcade_on > 0.5) {
            float3 ac = (acc + 0.05) + acc * float3(0.08, 0.05, 0.08);
            ac = saturate(ac * 0.6 + 0.4 * ac * ac);
            // 6.173b：**不乘**边缘遮罩 m 与扫描线 sc（那两步只作用在最终合成上），只留增益段。
            //   实证：86.5 nofilter=1 时 bloom 只加 +1.4 G，nofilter=0 时加 +25.4 G
            //   ⇒ bloom 的源确实是滤镜之后的画面；而 25.4/(1.11*0.639*0.0526)=2.7 ≈ arcade 的 2.66 增益
            //   ⇒ 源里含有增益、不含 mask/sc（mask/sc 在 renderer.cpp:1349 的最终合成里再乘一次）。
            ac *= float3(2.66, 2.94, 2.66);
            acc = lerp(acc, ac, saturate(arcade_d));
        }
        }  // end：copy_mode<2.2 的旧口径（从 raw scene 现算滤镜）
        if (show_bloom > 2.5) {
            // BPTEST：看盒平均后的源到底是什么（3.0=2×2 子采样 / 3.5=单点 / 3.9=4×4 面积）
            if (show_bloom > 3.8) {
                float3 a16 = 0;
                [unroll] for (int yy = 0; yy < 4; ++yy)
                    [unroll] for (int xx = 0; xx < 4; ++xx) {
                        float2 off = (float2(xx, yy) / 4.0 - 0.375) * float2(bloom_tex_x, bloom_tex_y) * 2.0;
                        a16 += gScene.Sample(gSamp, i.uv + off).rgb;
                    }
                return float4(a16 / 16.0, 1.0);
            }
            if (show_bloom > 3.2) return float4(gScene.Sample(gSamp, i.uv).rgb, 1.0);
            return float4(acc, 1.0);
        }
        float2 tg = float2(1.0 / max(bloom_tex_x, 1e-6), 1.0 / max(bloom_tex_y, 1e-6));
        // EXACT：temp\ov\sh\vbloom_4.asm —— 亮部门是**二值门限**，不是减法
        //   lum = dp3(rgb, (0.300,0.590,0.110)) ; lt lum, _Value0(Threshold)
        //   out = rgb（整个颜色值原样通过） 或 0；没有 max(v-th,0) 这种"扣亮度"的写法。
        //   旧实现用减法，等于把整幅画面压暗 th，84 s 的靶能量因此少了 ~2.3 倍。
        //   噪声已在上面按**源像素**加过（4 点平均），这里不再另外叠一个靶级噪声。
        // 6.250：**不再解码到线性**。原版工程是 Gamma 色彩空间（6.250-A 实测），
        //   `vbloom_4.asm` 的 `dp3 rgb,(0.30,0.59,0.11)` 直接吃靶里的 gamma 值，
        //   Threshold=0.010 也是 gamma 值。6.192 那条"线性 HDR 靶"的推断作废：
        //   它把背景 (0.044) 压成线性 0.0034 < 0.01 ⇒ 整屏底噪被门限砍光 ⇒ bloom 增量恒 0
        //   （`SHOWBLOOM` 隔离输出在 y=150 全 0 就是这个原因）。
        float3 v = acc;
        float lum = dot(saturate(v), float3(0.300, 0.590, 0.110));
        return float4(lum < max(0.0, bloom_thresh) ? 0.0 : v, 1.0);
    }

    // 降采样 pass：把 scene 缩到 1/FastFilter 分辨率，供 Blur_Movie 用（copy_mode = 1.0）
    if (copy_mode > 0.5 && copy_mode < 1.5) {
        return float4(gScene.Sample(gSamp, i.uv).rgb, 1.0);
    }

    // 调试分支（顺序敏感：大的阈值必须先判）
    //  show_bloom = 6 ⇒ 两张靶在画面中心的常数值（判断 t3 到底绑到了谁）
    if (show_bloom > 5.5 && copy_mode > 6.5) {
        return float4(gBloom.Sample(gSamp, float2(0.5, 0.5)).rgb, 1.0);
    }
    if (show_bloom > 4.5 && copy_mode > 6.5) {
        return float4(gScene.Sample(gSamp, float2(0.5, 0.5)).rgb, 1.0);
    }
    //  show_bloom = 4 ⇒ 靶原值 ×1（读真实均值；×4 会把 >0.25 的像素钳掉）
    if (show_bloom > 3.5 && copy_mode > 6.5) {
        return float4(gBloom.Sample(gSamp, i.uv).rgb, 1.0);
    }
    //  show_bloom = 2 ⇒ 直接输出 gScene（bright-pass 的输入）
    if (show_bloom > 1.5 && copy_mode > 6.5) {
        return float4(gScene.Sample(gSamp, i.uv).rgb, 1.0);
    }
    //  show_bloom = 1 ⇒ 靶 ×4，肉眼看能量分布
    if (show_bloom > 0.5 && copy_mode > 6.5) {
        return float4(gBloom.Sample(gSamp, i.uv).rgb * 4.0, 1.0);
    }

    // ---- VideoBloom 低分辨率链（原版 VideoBloom.cs:196-231，靶 = 352×198）----
    float2 uv = i.uv;

    // ScreenScroll：整屏 UV 滚动（原版 shader 用 clamp 采样，滚出画面的部分拉边，不回卷）
    if (abs(scroll_x) > 1e-6 || abs(scroll_y) > 1e-6)
        uv = saturate(uv + float2(scroll_x, scroll_y));

    // ScreenTile (exact ADOFAI/ScreenTile screentile_ps.dxbc: frac(uv_unity * tile))
    if (abs(tile_x - 1.0) > 0.002 || abs(tile_y - 1.0) > 0.002) {
        float2 t = float2(abs(tile_x) < 0.05 ? (tile_x < 0.0 ? -0.05 : 0.05) : tile_x,
                          abs(tile_y) < 0.05 ? (tile_y < 0.0 ? -0.05 : 0.05) : tile_y);
        float2 u_unity = float2(uv.x, 1.0 - uv.y);
        float2 r = frac(u_unity * t);
        uv = float2(r.x, 1.0 - r.y);
    }

    // CameraFilterPack_TV_ARCADE 的坐标形变（EXACT：arcade_1.asm，见上面 ArcadeWarp 注释）
    if (arcade_on > 0.5) uv = ArcadeWarp(uv, arcade_d);

    // Fisheye（EXACT：CameraFilterPackLegacy/Distortion_FishEye ps_4_0，dnbc 见
    //   temp\ov\sh\CameraFilterPackLegacy_Distortion_FishEye_p1.asm）
    //   d = uv-0.5, r = |d|, a = |_Distortion-0.5| * 22.214468
    //   k>0.5: uv' = 0.5 + normalize(d) * 0.5 * tan(r*a)/tan(a)
    //   k<0.5: uv' = 0.5 + normalize(d) * 0.5 * atan(r*a)/atan(a)   （反汇编用 atan 级数近似）
    //   _Distortion = SetFilter 的 fIntensity（Distortion_FishEye.Distortion = fIntensity）
    // Fisheye —— EXACT: temp\ov\sh\CameraFilterPackLegacy_Distortion_FishEye_p1.asm（ps_4_0）
    //   r0.xy = uv-0.5 ; r0.z = dot(r,r) ; r0.w = sqrt = r
    //   t = cb0[2].y - 0.5            (_Distortion，见 ffxSetFilterPlus.cs:147-149 Distortion = fIntensity)
    //   t > 0 :  K1 = 4.442894 , K2 = 2.221447 = K1/2
    //            dir = rsq(r²)*r0.xy ; A = tan(r*K1*t) ; B = tan(K2*t)
    //            uv' = 0.5 + dir*0.5*(A/B)
    //   t < 0 :  K1 = -44.42894 (= -4.442894*10)，K1b = -22.214468 (= K1/2)，
    //            同一套 atan 多项式近似（|z|>1 用 1.570796 - atan(1/z)）
    //            uv' = 0.5 + dir*0.5*(atan(r*K1*t)/atan(K1b*t))
    //   ⚠ 系数是 4.442894（旧代码错写成 22.214468，强 5 倍），且分母是 tan(t*K1/2) 不是 tan(t*K1)。
    //     用错系数时 tan 在 r∈[0,0.707] 内会跨极点 → 画面被折成同心圆弧（84.0 s 那圈巨大弧线）。
    if (fisheye > 0.001) {
        float2 d = uv - 0.5;
        float r = sqrt(dot(d, d));
        float t = fisheye - 0.5;
        float2 dir = d / max(r, 1e-6);
        if (abs(t) > 1e-6 && r >= 1e-6) {
            float ratio = 1.0;
            if (t > 0.0) {
                float k1 = 4.442894 * t;
                float num = tan(r * k1);
                float den = tan(k1 * 0.5);
                ratio = num / ((abs(den) < 1e-5) ? ((den < 0) ? -1e-5 : 1e-5) : den);
            } else {
                float k1 = -44.42894 * t;
                float k1b = -22.214468 * t;
                float num = atan(r * k1);
                float den = atan(k1b);
                ratio = num / ((abs(den) < 1e-5) ? ((den < 0) ? -1e-5 : 1e-5) : den);
            }
            uv = 0.5 + dir * 0.5 * ratio;
        }
    }

    // Waves —— EXACT: CameraFilterPackLegacy/Distortion_Wave_Horizontal (wave_1.asm, ps_4_0)
    //   _TimeX 初值 1，每帧 += dt，>100 归 0   → tx = fmod(1+t, 100)
    //   dx = 0.005*sin((W-10)*(0.10*tx + v)) + 0.009*cos(W*(0.07*tx + v))
    //   W = WaveIntensity = 10*intensity/100，只影响相位频率，振幅恒 ±0.014 UV
    if (waves > 0.01) {
        float tx = frac((time_sec + 1.0) / 100.0) * 100.0;
        uv.x += 0.009 * cos(waves * (0.07 * tx + uv.y))
              + 0.005 * sin((waves - 10.0) * (0.10 * tx + uv.y));
    }

    // Glitch scan bands
    float glitch_shift = 0.0;
    if (glitch > 0.01) {
        float band = floor(uv.y * 26.0);
        float h = hash21(float2(band, floor(time_sec * 24.0)));
        if (h > 0.68) {
            glitch_shift = (h - 0.84) * 0.14 * glitch;
            uv.x = frac(uv.x + glitch_shift);
        }
    }

    // Pixelate
    if (pixelate > 0.01) {
        float blocks = lerp(240.0, 28.0, saturate(pixelate));
        uv = floor(uv * blocks) / blocks;
    }

    float4 sc4 = gScene.Sample(gSamp, uv);
    // 前景盖在背景层上（bg 是背景色 + bg 装饰）。未启用分层时 scene 是全不透明的，
    // 1-a = 0，这里等于原样返回 gScene，行为不变。
    float3 col = (copy_mode > 6.5) ? gPost.SampleLevel(gSamp, i.uv, 0.0).rgb
                                   : ((abs(aberration) > 1e-6 && !(chroma_on > 0.5 && chroma_a >= 0.0))
                                      ? SceneColAber(uv)
                                      : (sc4.rgb + gSceneBg.Sample(gSamp, uv).rgb * (1.0 - sc4.a)));
    // 调试哨兵 0.33：合成后立刻输出
    if (show_bloom > 0.32 && show_bloom < 0.34 && copy_mode < 6.5) return float4(saturate(col), 1.0);

    // 6.176 两段后处理：第一段（copy_mode 6）跑完 Blur→滤镜→Arcade→Glow 就落 post_rt_，
    //   第二段（copy_mode 7）从 gPost 起，只补 bloom→黑边→TV 噪声。
    //   这样 bloom 的源是「已衰减前的完整滤镜画面」，与 VideoBloom 在滤镜链末端的语义一致。
    if (copy_mode > 6.5) {
        // 6.251：结构改按「分段实测反解」定稿。
        //   原版同段两帧 A/B（86.746 bloom 开 / 86.810 bloom 关，同一 arcade 相位）：
        //     y=150 内部 开 (7,21,7) G/R=3.0 ｜ 关 (11,13,11) G/R=1.18（≈2.94/2.66 的 arcade 本体）
        //     x=120 边框 开 (4,4,4) ｜ 关 (4,4,4)  ⇒ bloom 只存在于遮罩内、且被 m 硬切
        //   ⇒ 目标 = c0×gain×m（**不含 sc**），加回时不再乘 m，只把 base 补上 sc。
        //   反解校验：我方 ARCSCALE=1 时 base R=6.8（原版 7 ✓）、T=7.3/255（因含 sc≈0.4），
        //     去掉 sc 后 T=18.3/255 ⇒ bloom=0.71×0.072=13.0/255 ⇒ G/R=(6.8+13)/6.8=2.9 ≈ 原版 3.0 ✓
        if (arcade_on > 0.5 && arcade_d > 0.5) {
            float2 duv2 = (uv - 0.5) * 2.2;
            float wx2 = duv2.x * (1.0 + duv2.y * 0.2 * (duv2.y * 0.2));
            float wy2 = duv2.y * (1.0 + wx2 * 0.25 * (wx2 * 0.25));
            float2 wuv2 = float2(wx2, wy2) * 0.5 + 0.5;
            wuv2 = wuv2 * 0.92 + 0.04;
            float2 auv2 = saturate(uv + (wuv2 - uv) * saturate(arcade_d));
            float sc2 = cos(arcade_time * 3.5) * 0.35 + 0.35;
            sc2 = pow(max(sc2, 1e-4), 1.7) * 0.7 + 0.4;
            sc2 *= 1.0 + 0.01 * sin(arcade_time * 110.0);
            col *= sc2;   // base 补扫描线；bloom 不跟 sc（否则绿雾会带横条）
        }
        col = AddBloom(col, uv, float2(inv_w, inv_h));
    }
    if (copy_mode < 6.5) {

    // Blur（原版 CameraFilterPack_Blur_Movie / GaussianBlur / Blur_Radial 的合并近似）
    // 原版 Blur_Movie 的 filter_Radius 可以到 200000，等于把整屏糊成一团；这里按强度分两圈取样。
    float blur_mode = floor(fmod(ws_flags, 32.0) / 8.0);
    if (blur_mode > 1.5 && abs(blur) > 0.0001) {
        // SRC: CameraFilterPack/Blur_Radial_Fast (radial_fast_0_1.dxbc)
        float2 rcen = float2(blur_tex_x, 1.0 - blur_tex_y);
        float2 rd = uv - rcen;
        float3 rsum = col;
        [unroll] for (int ri = 1; ri <= 7; ++ri) {
            float2 ruv = saturate(rcen + rd * (1.0 + float(ri) * 0.15 * blur));
            rsum += SceneColAt(ruv);
        }
        col = rsum * 0.125;
    } else if (blur_mode > 0.5 && blur > 0.01) {
        // SRC: CameraFilterPack/Blur_Movie 的 ps_4_0（temp\ov\sh\blur_movie_ps.dxbc）+ IL OnRenderImage
        // ---- CameraFilterPack_Blur_Movie：按反编译的 ps_4_0 逐指令复刻 ----
        // 原 shader：11x11 双环（i+j, i-j）取样，权重 w_c = 1 + gain*c_c^3（逐通道），
        // 输出 = sum(c*w)/sum(w)。参数来自类字段：_Radius=Radius/FastFilter、_Factor=Factor，
        // 且整个 pass 在 1/FastFilter 分辨率上做（见 IL 的 RenderTexture.GetTemporary）。
        float3 acc = float3(0.0, 0.0, 0.0);
        float3 wsumc = float3(0.0, 0.0, 0.0);
        float gain = blur_gain;
        [loop] for (int i = -5; i <= 5; ++i) {
            [loop] for (int j = -5; j <= 5; ++j) {
                float2 off = float2(float(i + j) * blur_tex_x, float(i - j) * blur_tex_y) * blur_step;
                // 必须显式 clamp：Radius 极大时 off 会跨出好几屏，一旦采样器 wrap 就把整帧
                // 复制成一格格的网格（intro t=3 曾因此出现满屏 8×8 日期）。原版 Blit 用 Clamp。
                float2 suv = clamp(uv + off, float2(0.0, 0.0), float2(1.0, 1.0));
                float3 c = (fmod(ws_flags, 8.0) > 3.5) ? gBlur.SampleLevel(gSamp, suv, 0.0).rgb
                                                         : SceneColAt(suv);
                float3 c2 = c * c;
                float3 w = c2 * c * gain + 1.0;
                acc += c * w;
                wsumc += w;
            }
        }
        col = acc / max(wsumc, float3(1e-4, 1e-4, 1e-4));
    } else if (blur > 0.01) {
        // SRC: CameraFilterPackLegacy_Blur_GaussianBlur_1.asm / Blur_Blurry_1.asm（线性像素步长，非二次方爆炸）
        float r1 = blur * 4.0;          // 近圈
        float r2 = blur * 10.0;         // 远圈
        float2 br1 = float2(inv_w, inv_h) * r1;
        float2 br2 = float2(inv_w, inv_h) * r2;
        float3 acc = col * 2.0;
        float wsum = 2.0;
        // 近圈 8 点
        acc += SceneColAber(uv + float2( br1.x, 0));
        acc += SceneColAber(uv + float2(-br1.x, 0));
        acc += SceneColAber(uv + float2(0,  br1.y));
        acc += SceneColAber(uv + float2(0, -br1.y));
        acc += SceneColAber(uv + float2( br1.x,  br1.y) * 0.7);
        acc += SceneColAber(uv + float2(-br1.x,  br1.y) * 0.7);
        acc += SceneColAber(uv + float2( br1.x, -br1.y) * 0.7);
        acc += SceneColAber(uv + float2(-br1.x, -br1.y) * 0.7);
        wsum += 8.0;
        // 远圈 1（只在大模糊时生效，权重随强度上升）
        float farw = saturate((blur - 0.30) / 0.30);
        if (farw > 0.001) {
            float3 f = 0.0;
            f += SceneColAber(uv + float2( br2.x, 0));
            f += SceneColAber(uv + float2(-br2.x, 0));
            f += SceneColAber(uv + float2(0,  br2.y));
            f += SceneColAber(uv + float2(0, -br2.y));
            f += SceneColAber(uv + float2( br2.x,  br2.y) * 0.7);
            f += SceneColAber(uv + float2(-br2.x,  br2.y) * 0.7);
            f += SceneColAber(uv + float2( br2.x, -br2.y) * 0.7);
            f += SceneColAber(uv + float2(-br2.x, -br2.y) * 0.7);
            acc += (f * 0.125) * farw * 8.0;
            wsum += farw * 8.0;
        }
        col = acc / wsum;
    }

    // SRC: CameraFilterPack/Blur_Radial (blur_radial_1.asm, 16-tap, i*0.075*Intensity, *0.0625)
    if (abs(rad16_int) > 0.0001) {
        float2 rcen = float2(rad16_mx, 1.0 - rad16_my);
        float2 rd = uv - rcen;
        float3 rsum = col;
        [unroll] for (int ri = 1; ri <= 15; ++ri) {
            float2 ruv = saturate(rcen + rd * (1.0 + float(ri) * 0.075 * rad16_int));
            rsum += SceneColAt(ruv);
        }
        col = rsum * 0.0625;
    }

    // CameraFilterPack_Blur_BlurHole (EXACT: CameraFilterPack_BlurHole_1.asm:31-84)
    if (bh_on > 0.5) {
        float2 bstep = float2(inv_w, inv_h) * bh_size;
        float3 bacc = 0.0;
        [unroll] for (int bi = -2; bi <= 2; ++bi) {
            [unroll] for (int bj = -2; bj <= 2; ++bj) {
                float2 buv = clamp(uv + float2(float(bi), float(bj)) * bstep, 0.0, 1.0);
                bacc += SceneColAber(buv) * 0.04;
            }
        }
        float2 bdiff = float2(bh_cx, 1.0 - bh_cy) - uv;
        float bdist = length(bdiff);
        float bt = saturate((bdist - bh_radius) / max(bh_spot * 0.15, 1e-6));
        float bhole = 1.0 - bt * bt * (3.0 - 2.0 * bt);
        float3 binner = lerp(col, bacc, bh_alpha_in);
        col = lerp(binner, bacc, (1.0 - bhole) * bh_alpha);
    }

    // ---- 色差（两条互斥路径，都有反编译证据）----
    // A) CameraFilterPack_TV_Chromatical2（SetFilterAdvanced，本谱正式段用的就是它）
    //    chromatical2_p1.dxbc 关键指令：
    //      r0.yz = uv*ST                  // q
    //      zoom  = 1 + ZoomFade*(sin(0.1*_TimeX*ZoomSpeed)*0.1 - 0.1)
    //      q     = uv + Fade*(uv-0.5)*(zoom-1)
    //      d     = |q.x-0.5| * _Value     // _Value = filter_Aberration/100
    //      x1 = q.x + 0.019*d ; x2 = q.x - 0.019*d
    //      o.x = c.x + Fade*(tex(x1,q.y).x - c.x)
    //      o.z = c.z + Fade*(tex(x2,q.y).z - c.z)
    //    注意 0.019 这个系数是 shader 里的字面量，不是分辨率相关；Aberration=0.05 时
    //    偏移上限只有 ~0.0005 UV（1920 宽约 1px），再被 Fade 放大色差量 —— 这才是原版
    //    那种“细彩边”，而不是整块被染色。
    if (chroma_on > 0.5 && chroma_a >= 0.0) {
        float zoomf = 1.0 + chroma_zoom * (sin(0.1 * time_sec * chroma_speed) * 0.1 - 0.1);
        float2 q = uv + chroma_fade * (uv - 0.5) * (zoomf - 1.0);
        float d = abs(q.x - 0.5) * chroma_a;
        float off = 0.019 * d;
        float3 c0 = col;
        float rr = SceneColAt(clamp(float2(q.x + off, q.y), 0.0, 1.0)).r;
        float bb = SceneColAt(clamp(float2(q.x - off, q.y), 0.0, 1.0)).b;
        col.r = c0.r + chroma_fade * (rr - c0.r);
        col.b = c0.b + chroma_fade * (bb - c0.b);
    }
    // B) CameraFilterPackLegacy/Color_Chromatic_Aberration（SetFilter("Aberration")）
    //    aberration_legacy_p1.dxbc：常量平移（已在 Blur 之前通过 SceneColAber 采样，避免 Blur 后覆写未模糊的 R/B）
    // Glitch 的 RGB 分离是另一支滤镜（原版 TV_Glitch），暂无逐指令取证，沿用旧的径向近似
    float gs = abs(glitch_shift) * 0.45;
    if (gs > 0.0005) {
        float2 dir = (uv - 0.5) * gs;
        col.r = SceneColAt(uv + dir).r;
        col.b = SceneColAt(uv - dir).b;
    }

    // （bloom 已移到滤镜链末尾，见 AddBloom 上方的顺序说明）

    // 调试哨兵 0.31：blur/色差/glitch 之后、对比度之前
    if (show_bloom > 0.305 && show_bloom < 0.315) return float4(saturate(col), 1.0);
    // Contrast（EXACT：Color_Contrast ps_4_0：(col-0.5)*_Contrast + 0.5，
    //   _Contrast = fIntensity + 1，见 ffxSetFilterPlus.cs 的 Filter.Contrast 分支）
    if (contrast > 0.001) {
        col = saturate((col - 0.5) * (1.0 + contrast) + 0.5);
    }
    // CameraFilterPack_Color_BrightContrastSaturation (EXACT: bcs_1.asm:27-36)
    {
        uint bp = asuint(bcs_pack);
        if ((bp >> 30) != 0u) {
            float br = float(bp & 0x3FFu) * 0.01;
            float sa = float((bp >> 10) & 0x3FFu) * 0.01;
            float co = float((bp >> 20) & 0x3FFu) * 0.01;
            float3 bcol = col * br;
            float lum = dot(bcol, float3(0.2125, 0.7154, 0.0721));
            bcol = lum + sa * (bcol - lum);
            col = saturate((bcol - 0.5) * co + 0.5);
        }
    }

    // Hue Rotate (EXACT: hue_1.asm lines 28-43)
    //   r0.x = _TimeX * _Speed → sincos → YIQ luminance-preserving hue rotation matrix
    if (hue_rotate > 0.0001) {
        float s, c;
        sincos(hue_rotate, s, c);
        float4 r2 = c * float4(0.701, -0.587, -0.114, -0.299) + float4(0.299, 0.587, 0.114, 0.299)
                  + s * float4(0.168,  0.330, -0.497, -0.328);
        float4 r3 = c * float4(0.413, -0.114, -0.300, -0.588) + float4(0.587, 0.114, 0.299, 0.587)
                  + s * float4(0.035,  0.292,  1.250, -1.050);
        float3 hr;
        hr.x = dot(col, r2.xyz);
        hr.y = col.x * r2.w + col.y * r3.x + col.z * r3.y;
        hr.z = dot(col.xy, r3.zw) + col.z * (0.114 + c * 0.886 + s * (-0.203));
        col = saturate(hr);
    }

    // Grayscale（EXACT：gray_1.asm → lum = dot(c, (0.222,0.707,0.071))；o = c + _Intensity*(lum-c)）
    // ⚠ 顺序（6.146 定案）：**在 bloom 之前**，即原版是「先灰度、后把红色泛光以加色叠到屏幕上」。
    //   证据：85.05 原版 PNG（encode=1，即正确 sRGB 口径）整帧 **115.6/56.9/58.5**：
    //   灰度后底色被压成中性 lum≈57，再加上谱面指定的红色 Bloom(+58) ⇒ (115,57,57) 精确吻合。
    //   （6.145 里"原版 84 是中性灰所以灰度在 bloom 之后"是拿 0.11 s 后的另一帧下的结论，
    //     84 s 有真频闪，bloom 强度在 0↔777 之间跳，那一帧正好处于 bloom 关断相，见台账 6.146。）
    if (grayscale > 0.0001) {
        float lum = dot(col, float3(0.222, 0.707, 0.071));
        col = saturate(col + (lum.xxx - col) * saturate(grayscale));
    }

    // Sepia
    // SRC: ffxSetFilterPlus.cs Filter.Sepia → Color_Sepia.Intensity = fIntensity（**不钳位**），
    //      着色器里就是 o = lerp(c, sepia(c), _Intensity)。
    //   ⇒ Intensity 可以为负：负值是“朝 sepia 的反方向外推”，等价于轻微提高饱和度。
    //   本谱 floor 9067 的 Sepia 事件 intensity = -6（t≈174 s 生效），旧代码 `if (sepia > 0.01)`
    //   直接把它丢掉，整段少一层 6% 的饱和度外推。
    if (sepia > 0.001 || sepia < -0.001) {
        float3 sp = float3(
            dot(col, float3(0.393, 0.769, 0.189)),
            dot(col, float3(0.349, 0.686, 0.168)),
            dot(col, float3(0.272, 0.534, 0.131))
        );
        col = saturate(lerp(col, sp, clamp(sepia, -1.0, 1.0)));
    }

    // Film Grain（EXACT：Film_Grain ps_4_0，见 filmGrain() 的逐指令注释）
    // 关键：原版 Grain 是滤镜链里的一次独立 Blit，**落盘到 8bit 相机靶时就钳在 [0,1]**，
    // 负半轴在这里被截掉 ⇒ 整幅被抬出一层正偏置底（实测原版 83.0 暗区 p50=19，我们 3.3）。
    // 我们的链路是单 pass 最后才钳，负值会一路抵消 bloom，必须在 Grain 处就钳。
    // 顺序：Grain 在 Posterize 之前（打散光滑渐变再量化，消除 80/90s 同心色阶环）。
    if (grain > 0.001) {
        col = saturate(col + filmGrain(uv));
    }

    // Posterize（EXACT：TV_Posterize ps_4_0 → div r1.x, 256, _Distortion;
    //   mul col*r1.x; round_ni; div r1.x。round_ni 是 round()，不是 floor）
    if (posterize > 0.01) {
        float lv = 256.0 / max(posterize, 1.0);
        col = round(col * lv) / lv;
    }

    // CameraFilterPack_TV_Old_Movie_2 (EXACT: CameraFilterPack_TV_Old_Movie_2_1.asm:30-227)
    if (om2_on > 0.5 && om2_fade > 0.0001) {
        float t = trunc(om2_time * om2_fps);
        float2 jit = float2(
            frac(sin(dot(float2(t, 1.0), float2(12.9898, 78.233))) * 43758.546875),
            frac(sin(dot(float2(t + 23.0, 1.0), float2(12.9898, 78.233))) * 43758.546875)
        );
        float3 jcol = SceneColAt(clamp(uv + jit * 0.002, 0.0, 1.0));
        float lum = dot(jcol, float3(0.2126, 0.7152, 0.0722));
        float C = om2_contrast;
        float B = om2_burn;
        float3 sep = float3(
            lum * (B + 0.7) * (B + 0.7) * C * C,
            lum * (0.5 * B + 0.7) * (0.125 * B + 0.7) * C * C,
            lum * 0.49 * C * C
        );
        float rnd = frac(sin(dot(float2(t + 8.0, 1.0), float2(12.9898, 78.233))) * 43758.546875);
        float v = 16.0 * uv.x * uv.y * (1.0 - uv.x) * (1.0 - uv.y);
        float vig = pow(max(v, 1e-6), 0.4) * (v * ((rnd + 0.5) * 0.3 + 0.7) + rnd * 0.4 + 1.0);
        int n_lines = int(rnd * 8.0);
        float sc_a = 0.5 - om2_scenecut;
        for (int li = 0; li < 2; ++li) {
            if (n_lines > li) {
                float s_off = (li == 0) ? 7.0 : 24.0;
                float s = frac(sin(dot(float2(t + s_off, 1.0), float2(12.9898, 78.233))) * 43758.546875);
                float x = uv.x * s + (uv.y * s) * 0.01 + s - 0.5;
                float l = pow(max(abs(x), 1e-6), 0.125);
                if (s <= 0.2) l = 2.0 - l;
                vig *= lerp(sc_a, 1.0, l);
            }
        }
        int n_blot = int(max(frac(sin(dot(float2(t + 18.0, 1.0), float2(12.9898, 78.233))) * 43758.546875) * 8.0 - 2.0, 0.0));
        for (int bi = 0; bi < 2; ++bi) {
            if (n_blot > bi) {
                float s1 = (bi == 0) ? frac(sin(dot(float2(t + 6.0, 1.0), float2(12.9898, 78.233))) * 43758.546875)
                                     : frac(sin(dot(float2(t + 25.0, 1.0), float2(12.9898, 78.233))) * 43758.546875);
                float s2 = (bi == 0) ? s1
                                     : frac(sin(dot(float2(t + 26.0, 1.0), float2(12.9898, 78.233))) * 43758.546875);
                float r  = (bi == 0) ? rnd * 0.01
                                     : frac(sin(dot(float2(t + 27.0, 1.0), float2(12.9898, 78.233))) * 43758.546875) * 0.01;
                float2 dd = float2(s1, s2) - uv;
                float dx_safe = (abs(dd.x) < 1e-6) ? 1e-6 : dd.x;
                float th = atan(dd.y / dx_safe);
                float rr = r * r * (1.0 + 0.1 * sin(6.2831 * s1 * th));
                float d2 = dot(dd, dd);
                float b = (d2 < rr) ? 0.2 : pow(max(d2 - rr, 1e-6), 0.0625);
                float k = (1.0 - rnd * 0.5) * 0.2 - om2_scenecut + 0.3;
                vig *= lerp(k, 1.0, b);
            }
        }
        col = lerp(col, sep * vig, om2_fade);
    }

    // Invert（§38：6.168 / 6.307 的 0.70 为 OrbitProbe 漏隐藏 UMM blocking UI 黑罩所致，恢复纯 1.0 - col）
    if (invert > 0.01) {
        col = lerp(col, 1.0 - col, saturate(invert));
    }

    // VHS scanlines
    if (vhs > 0.01) {
        float scan = sin(uv.y * 540.0 + time_sec * 12.0) * 0.12 * saturate(vhs);
        col = saturate(col - scan);
    }

    // Vignette
    if (vignette > 0.01) {
        float d = length(i.uv - 0.5) * 1.414;
        float v = smoothstep(0.35, 1.05, d) * saturate(vignette);
        col *= (1.0 - v * 0.85);
    }

    // WideScreen 黑边**不在这里**画：原版黑边里没有任何 bloom 红光，说明它是最后裁的，
    // 见 AddBloom 之后的 widescreen 段。

    // 6.246：Glow 在**ARCADE 之前**。
    //   证据：Mod orderdump 打出 Camera 上 101 个组件的顺序 =
    //   … Chromatical2(61) → WideScreenH(64) → Glow_Glow_Color(66) → Glow_Glow(67) → … → TV_ARCADE(80)
    //   即原版先 Glow 再 ARCADE，我方此前是 ARCADE→Glow（顺序反了）。
    //   调试哨兵 0.36：所有颜色滤镜之后、glow/arcade 之前
    if (show_bloom > 0.35 && show_bloom < 0.37) return float4(saturate(col), 1.0);
    col += GlowAdd(uv);

    // CameraFilterPack_TV_ARCADE 的色彩段（EXACT：arcade_1.asm 后半，逐指令）
    //   第二路采样 = uv + (0.001, -0.014)，权重 (0.08,0.05,0.08)；再加 0.05 的白底偏置。
    //   随后 c = saturate(0.6c + 0.4c²) → 乘边缘遮罩 pow(x*y*16*(1-x)*(1-y), 0.3)
    //   → 乘扫描线/闪烁 pow(sin(3.5t + y*屏高*1.5)*0.35+0.35, 1.7)*0.7+0.4 * (1+0.01cos(110t))
    //   → 乘 (2.66, 2.94, 2.66)（中心处接近 2.7 倍亮度）
    //   最后 out = lerp(源, CRT, _Distortion)。
    // 采样源：CRT 一行吃的是**当前已合成的画面**（col，含 Glow/Bloom 的加色）。
    //   原版 84 s 整屏亮红雾就是这个加色层；若改从 gScene 取源，D=1 时会把 bloom 全丢掉
    //   （实测均值 26.2，原版 45.0）。第二路只差 0.001/0.014 的 uv，用同点近似。
    // 6.176/6.178：两段模式的第一段在这里收尾（bloom 与 m·sc 都留给第二段）
    if (arcade_on > 0.5 && copy_mode < 5.5) {
        // 6.243：arcade 全程在 **sRGB(显示)空间** 里算，不进线性空间。
        //   证据：原版关 ARCADE 后 86.63 行 y=540 边缘是 0，开了才 5.6；
        //   而 +0.05 若当线性值再编码回 sRGB 会被抬成 ~0.20（×4.9），
        //   我方 `arcblk`（NOIMG+NOBG+NOBLOOM 纯黑场景）实测 x=120 → 30.6，
        //   原版同处 5.6 —— 差 5.5×，正好是 0.05 在两种空间里的换算差。
        float3 c = (col + 0.05) + col * float3(0.08, 0.05, 0.08);
        c = saturate(c * 0.6 + 0.4 * c * c);
        // 6.199：m/sc 必须用**桶形变形 + 重映射后**的坐标（arcade_1.asm 见台账 6.197/6.199）：
        //   duv=(uv-0.5)*2.2 → 两次桶形 → wuv*0.5+0.5 → wuv*0.92+0.04 → 按 Fade 与原 uv 插值
        float2 duv = (uv - 0.5) * 2.2;
        float wx = duv.x * (1.0 + duv.y * 0.2 * (duv.y * 0.2));
        float wy = duv.y * (1.0 + wx * 0.25 * (wx * 0.25));
        float2 wuv = float2(wx, wy) * 0.5 + 0.5;
        wuv = wuv * 0.92 + 0.04;
        float2 auv = saturate(uv + (wuv - uv) * saturate(arcade_d));
        
        float m = ArcMaskRect(auv, float2(inv_w, inv_h));
        float sc = cos(arcade_time * 3.5) * 0.35 + 0.35;
        sc = pow(max(sc, 1e-4), 1.7) * 0.7 + 0.4;
        sc *= 1.0 + 0.01 * sin(arcade_time * 110.0);   // 6.263：asm 是 sincos 的 sin 分量，原来写成 cos 错了
        c *= m * sc * float3(2.66, 2.94, 2.66);
        col = lerp(col, c, saturate(arcade_d));
    }

    // Glow 已在 ARCADE 之前加过（见上方 6.246）
    }  // end：6.176 第一段（滤镜→Glow→Arcade）到此为止，bloom/黑边留给第二段
    // 6.176：两段模式的第一段在这里收尾 —— 只做 Arcade 的「CRT 非线性 + 增益」，
    //   边缘遮罩 m 与扫描线 sc 留给第二段（bloom 之后乘），bloom 本身也留给第二段。
    if (copy_mode > 5.5 && copy_mode < 6.5) {
        if (arcade_on > 0.5) {
            // 6.243：同上，sRGB 空间（不再 SrgbToLin3/LinToSrgb3）
            float3 c = (col + 0.05) + col * float3(0.08, 0.05, 0.08);
            c = saturate(c * 0.6 + 0.4 * c * c);
            // 6.188：m·sc 从第二段搬到这里 —— 原版 `out = lerp(src, CRT·m·sc·gain, D)` 里
            //   掩码乘的是**线性空间**的 CRT 分支；先编码到 sRGB 再乘 0.55 会多暗一档。
            // 6.199：同上，m/sc 用桶形变形 + 重映射后的坐标
            float2 duv = (uv - 0.5) * 2.2;
            float wx = duv.x * (1.0 + duv.y * 0.2 * (duv.y * 0.2));
            float wy = duv.y * (1.0 + wx * 0.25 * (wx * 0.25));
            float2 wuv = float2(wx, wy) * 0.5 + 0.5;
            wuv = wuv * 0.92 + 0.04;
            float2 auv = saturate(uv + (wuv - uv) * saturate(arcade_d));
            
            float m = ArcMaskRect(auv, float2(inv_w, inv_h));
            float sc = cos(arcade_time * 3.5) * 0.35 + 0.35;
            sc = pow(max(sc, 1e-4), 1.7) * 0.7 + 0.4;
            sc *= 1.0 + 0.01 * sin(arcade_time * 110.0);   // 6.263：asm 是 sincos 的 sin 分量，原来写成 cos 错了
            // 6.251：m·sc 的归属反转 —— 原版 VideoBloom 的 **源** 是「c0×gain、不含 m·sc」，
            //   加回时再整体乘 m·sc。证据（86.746/86.810 同一段，两帧开关 bloom 对比）：
            //     关 bloom：y=150 内部 (11,13,11) → G/R=1.18（正是 2.94/2.66=1.105 的 arcade 本体）
            //     开 bloom：y=150 内部 (7,21,7) → G/R=3.0 ⇒ bloom 贡献 +1.8·R
            //   若源里含 m·sc（我方旧法，G=1.105R×0.625）加回 1.11 倍最多 0.785R，差 2.3×；
            //   若源是 c0×gain（1.105R/0.625=1.77R）再乘 m·sc 加回 = 1.26R，叠加 gate 实测≈1.8R ✓。
            //   x=120 处开/关 bloom 都是 (4,4,4) ⇒ bloom 被 m 硬切 ⇒ 加回必须在 m·sc **之前**。
            if (arcade_d > 0.5) {
                c *= m * float3(2.66, 2.94, 2.66);   // 6.251：只留 m 与增益，sc 挪到第二段单独乘
            } else {
                c *= m * sc * float3(2.66, 2.94, 2.66);
            }
            col = lerp(col, c, saturate(arcade_d));
        }
        return float4(saturate(col), 1.0);
    }

    // Bloom（VideoBloom 组件在滤镜链之后，见 AddBloom 注释）
    // 6.178：两段模式的第一段（copy_mode 6）在这里就返回，bloom 由第二段在 Arcade 之前加
    if (copy_mode < 6.5) col = AddBloom(col, uv, float2(inv_w, inv_h));

    // CameraFilterPack_TV_PlanetMars（EXACT：planetmars_ps.asm + il_all.txt:23518-23630）
    {
        uint mp = asuint(mars_pack);
        float mars_fade = float(mp >> 16) * 0.001;
        if (mars_fade > 0.0005 && (copy_mode > 6.5 || copy_mode < 0.5)) {
            float d = max(float(mp & 0xFFFFu) * 0.001, 1e-4);
            float lum = dot(col, float3(0.2126, 0.7152, 0.0722));
            float l2 = lum * lum;
            float r1x = 1.0 - lum * 0.115897 + l2 * 2.583297;
            float3 r2 = float3(0.860118, 1.0, 0.317399)
                      + lum * float3(0.616473, 3.369681, 0.169123)
                      + l2  * float3(2.058259, 11.330322, 0.672771);
            float2 r1zw = (lum * d) * float2(2.4, 1.6);
            r1zw = r1zw * r1zw;
            r1zw = r1zw * r1zw;
            float w = r2.z / r1x;
            float x = r2.x / r2.y;
            float denom = (x + x) - w * 8.0 + 4.0;
            float nx = (x * 3.0) / denom;
            float nw = (w + w) / denom;
            float ny = 1.0 - nx - nw;
            float inv_nw = 1.0 / nw;
            float3 mars;
            mars.x = (r1zw.x * (nx * inv_nw)) / d;
            mars.y = r1zw.y / d;
            mars.z = (r1zw.y * (ny * inv_nw)) * d;
            col = saturate(lerp(col, mars, mars_fade));
        }
    }

    // CameraFilterPack_Gradients_Therma (EXACT: therma_1.asm)
    if (gtherma_on > 0.5 && gtherma_fade > 0.0005 && (copy_mode > 6.5 || copy_mode < 0.5)) {
        float luma = dot(col, float3(0.2126, 0.7152, 0.0722));
        luma = gtherma_switch * (1.0 - 2.0 * luma) + luma;
        float rx = saturate(luma * 2.857143);
        float r = rx * rx * (3.0 - 2.0 * rx) + luma * 0.5;
        float gy = saturate((luma - 0.5) * 2.0);
        float g = gy * gy * (3.0 - 2.0 * gy);
        float b = max(1.0 - luma * 1.7, luma * 7.0 - 6.0);
        float sc = (luma > 0.0 ? pow(luma, 1.5) : 0.0) * 0.8 + 0.2;
        float3 grad = saturate(float3(r, g, b) * sc);
        col = lerp(col, grad, gtherma_fade);
    }

    // CameraFilterPack_Gradients_NeonGradient (EXACT: neon_1.asm)
    if (gneon_on > 0.5 && gneon_fade > 0.0005 && (copy_mode > 6.5 || copy_mode < 0.5)) {
        float luma = dot(col, float3(0.2126, 0.7152, 0.0722));
        luma = gneon_switch * (1.0 - 2.0 * luma) + luma;
        float r = saturate(luma * 1.3 + 0.1);
        float gt = abs(0.43 - luma) * 1.7;
        float g = saturate(gt * gt);
        float b = saturate(luma * -1.7 + 1.7);
        col = lerp(col, float3(r, g, b), gneon_fade);
    }


    // WideScreen 黑边（EXACT：CameraFilterPack/TV_WideScreenHorizontal/Vertical，temp\ws_h.asm、temp\wsv.asm）
    //   PS 反汇编逐条：
    //     d  = |0.5 - uv.y|                              （水平版；垂直版用 uv.x）
    //     t  = saturate((cb0[2].y - d) / cb0[2].z)       （注意是「除以」cb0[2].z）
    //     s  = t*t*(3-2t)                                （smoothstep）
    //     out = c * s                                    （边缘 d>X 时 s=0 ⇒ 纯黑）
    //   ⇒ cb0[2].y = 压暗阈值 X，cb0[2].z = 过渡宽度 Y（= filter_Smooth）。
    //   Size → X 的定标用两点实测（台账 6.80/6.81）：
    //     Size=61（floor 9067 事件）→ 原版 75 px；Size 缺省 → 120 px(=1/9)
    //     bar_uv = 0.1778 * (1 - Size/100)，即 X = 0.5 - bar_uv，缺省 Size 等效 37.5
    //   位置在 bloom 之后：原版黑边是纯黑，同一帧画面里却有红噪雾 ⇒ 黑边最后裁。
    // 6.82 实测修正：Smooth<=0 时谱面的 Size 不生效，黑边取组件缺省 120 px（等效 Size 37.5）
    //   （206.4–206.8 / 198–199 / 209.3 / 211 / 213 s 原版恒 120 px，判据=每行 98 分位 > 12）
    if (fmod(ws_flags, 2.0) > 0.5) {
        float sm_h = floor(ws_h / 1000.0);
        float size_h = ws_h - sm_h * 1000.0 - 1.0;
        float Xh = (size_h > 0.0) ? (size_h * 0.01) : 0.55;
        float Yh = (sm_h > 0.0) ? (sm_h * 0.01) : 0.0004;
        float dh = 1.41421356 * abs(i.uv.y - 0.5);
        float t = saturate((Xh - dh) / max(Yh, 1e-4));
        col *= t * t * (3.0 - 2.0 * t);
    }
    if (fmod(ws_flags, 4.0) > 1.5) {
        float sm_v = floor(ws_v / 1000.0);
        float size_v = ws_v - sm_v * 1000.0 - 1.0;
        float Xv = (size_v > 0.0) ? (size_v * 0.01) : 0.55;
        float Yv = (sm_v > 0.0) ? (sm_v * 0.01) : 0.0004;
        float dv = 1.41421356 * abs(i.uv.x - 0.5);
        float tv = saturate((Xv - dv) / max(Yv, 1e-4));
        col *= tv * tv * (3.0 - 2.0 * tv);
    }

    // 调试哨兵 0.44：bloom/glow/黑边之后、TV 噪声之前
    if (show_bloom > 0.43 && show_bloom < 0.45) return float4(saturate(col), 1.0);

    // CameraFilterPack_Noise_TV_3（EXACT：temp\ov\sh\noise_tv3_p1.asm + il_all.txt L18755）
    //   PS 反汇编（noise_tv3_p1.asm，与 noise_tv2_p1.dxbc **字节完全相同**）：
    //     uv2   = uv + _TimeX * (10, 0.5)
    //     main  = tex(_MainTex, uv2)
    //     uv3   = uv2 + main.r * _Value3 * 0.03125
    //     noise = tex(Texture2, uv3)
    //     out   = noise + _Value * (noise - main) + _Value2 * main
    //           = lerp(noise, main, 1 + _Value) + _Value2 * noise
    //   IL（il_all.txt，Noise_TV_3.OnRenderImage）：_Value=Fade、_Value2=Fade_Additive、
    //   _Value3=Fade_Distortion，三者都是百分比直接 SetFloat（/100 后使用）。
    //   ⇒ **Fade=0 是「没有效果」**（lerp 权重 1），Fade=-100 才是满屏雪花；
    //     旧实现把权重写成 Fade/100，于是谱面里大量 Fade=0 的短事件被画成纯雪花。
    //   Pass state 是 srcBlend=One / destBlend=Zero（直接覆盖），输出即最终画面。
    //   Unity 的 uv 原点在左下，我们的 uv 原点在左上，所以时间滚动和 x 偏移之外的 y 方向取负。
    if (tvn_on > 0.5) {
        // uv 溢出要循环（电视卷动），不能用 CLAMP：原版画面在 _TimeX 推进时仍然完整、只被撕裂
        float2 uv2 = float2(i.uv.x + tvn_time * 10.0, i.uv.y - tvn_time * 0.5);
        // 6.210：**必须取合成后的画面**（前景 over 背景层），不能只采样 gScene。
        // 原版 Noise_TV_3 是最后一段 Blit，输入是已经合成好的整屏；分层（HOM 背景累积）后
        // 只取 gScene 会把背景层整块丢掉 —— 实测 86.563 连"背景清成纯蓝"都不影响输出，
        // 说明这一句就是背景层消失的真正原因（不是黑罩、不是黑罩混合方式）。
        // 6.255：noise 的 main 必须取**链上当前结果**。原版 Noise_TV_3 与 VideoBloom 同为相机组件，
        //   `_MainTex` 就是上一步的输出（含 bloom 加回）；旧实现固定取 `SceneColAt(uv2)`，
        //   等于把刚加回的 bloom 整块丢掉 —— 86.708 实测：AddBloom 内部算出的增量是 16/255，
        //   最终画面只多出 4.8/255（0.29×，正好等于 noise 的 (w+additive) 混合权重）。
        float4 mcol = float4(((copy_mode > 6.5) ? col.rgb : SceneColAt(uv2)), 1.0);
        float2 uvn = float2(uv2.x + mcol.r * tvn_dist * 0.03125, uv2.y);
        float4 nz = gNoise.Sample(gNoiseSamp, uvn);
        // shader 原文就是 lerp(noise, main, _Value)：_Value(=Fade)=100 → 原画面，
        // _Value2(=Fade_Additive) 再把主画面加回来。**不要改成 (1+Fade)**：
        // 谱面 floor 2 有一条 `Fade=100, Additive=0` 的开启事件（我们 t=52.125），
        // 原版 52.1 那一帧是亮的（均值 133.4），只有 w=Fade=1 → 恒等才能对上；
        // 用 (1+Fade) 会变成 2*main-noise，实测整帧压到 2.1（纯黑），明显错误。
        // Fade 可负：floor 6718 的 Noise_TV_2 用 -100 → w=-1 → lerp(noise,main,-1)=2*noise-main（高反差雪花）
        float w = clamp(tvn_fade, -1.0, 1.0);
        if (show_bloom > 0.15 && show_bloom < 0.17) return float4(nz.rgb, 1.0);      // 0.16 只看 noise
        if (show_bloom > 0.18 && show_bloom < 0.20) return float4(mcol.rgb, 1.0);    // 0.19 只看 main
        col = float4(lerp(nz.rgb, mcol.rgb, w) + tvn_add * mcol.rgb, 1.0);
    }

    // 6.179：HallOfMirrors 下整屏 Flash 平面**不能**画进 camRT——它会把累积画面按 (1-a) 擦掉，
    //   实测我方等效 keep≈0.43（正好等于 Flash alpha），原版 keep≈0.96。原版里 Flash 是在累积之后叠加的。
    //   所以这里在最终合成（copy_mode 7 = 两段模式、0 = 单段模式）之后补这一层。
    if (copy_mode > 6.5 || copy_mode < 0.5) {
        uint fp = asuint(flash_pack);
        float fa = float(fp & 255u) / 255.0;
        if (fa > 0.0001) {
            float3 fc = float3(float((fp >> 8) & 255u), float((fp >> 16) & 255u), float((fp >> 24) & 255u)) / 255.0;
            col.rgb = lerp(col.rgb, fc, fa);
        }
        // 6.307 全局 0.70 显示压暗（camRT -> Quad 合成上屏）：只作用在最终上屏 pass
        col.rgb *= display_dim;
    }

    return float4(saturate(col), 1.0);
}
)HLSL";

struct HoldConstants {
    float cam_x, cam_y;
    float cam_cos, cam_sin;
    float scale_x, scale_y;
    float completion;
    float angle_length;
    float fill_r, fill_g, fill_b, fill_a;
    float time_sec;
    float pad0, pad1, pad2;
};

const char* HOLD_SHADER_SRC = R"HLSL(
cbuffer HoldCB : register(b0) {
    float2 cam_pos;
    float cam_cos;
    float cam_sin;
    float2 view_scale;
    float completion;
    float angle_length;
    float4 fill_col;
    float time_sec;
    float3 pad0;
};

Texture2D gTex : register(t0);
SamplerState gSamp : register(s0);

struct HoldVSIn {
    float2 pos   : POSITION;
    float2 uv    : TEXCOORD0;
    float  alpha : COLOR0;
};

struct HoldVSOut {
    float4 pos   : SV_POSITION;
    float2 uv    : TEXCOORD0;
    float  alpha : COLOR0;
};

HoldVSOut HoldVS(HoldVSIn i) {
    float2 w = i.pos - cam_pos;
    float2 cam_space = float2(w.x * cam_cos + w.y * cam_sin,
                              -w.x * cam_sin + w.y * cam_cos);
    HoldVSOut o;
    o.pos = float4(cam_space * view_scale, 0.0, 1.0);
    o.uv = i.uv;
    o.alpha = i.alpha;
    return o;
}

float4 HoldPS(HoldVSOut i) : SV_TARGET {
    float2 uv_s = float2(i.uv.x, i.uv.y - time_sec * 0.4);
    float4 tex = gTex.Sample(gSamp, uv_s);
    float a = tex.a * i.alpha;
    float4 unfilled = float4(tex.rgb * a, a);
    float luma = dot(unfilled.rgb, float3(0.299, 0.587, 0.114));
    float4 filled = float4(luma * fill_col.rgb, a * fill_col.a * i.alpha);
    float prog = i.uv.y / max(angle_length, 1e-5);
    float thresh = completion * 0.15915494;
    return (prog <= thresh) ? filled : unfilled;
}
)HLSL";

struct SpriteConstants {
    float cam_x, cam_y;
    float cam_cos, cam_sin;
    float scale_x, scale_y;
    float sp_x, sp_y;
    float half_w, half_h;
    float sp_cos, sp_sin;
    float tile_x, tile_y;
    float rel_to, premul;
    float r, g, b, a;
};

const char* SPRITE_SHADER_SRC = R"HLSL(
cbuffer SpriteCB : register(b0) {
    float2 cam_pos;
    float cam_cos;
    float cam_sin;
    float2 view_scale;
    float2 sprite_pos;
    float2 sprite_half;
    float sprite_cos;
    float sprite_sin;
    float2 tile_uv;
    float rel_to;
    float premul;
    float4 tint;
};

Texture2D gTex : register(t0);
Texture2D gGrab : register(t1);
Texture2D<float> gMask : register(t2);
SamplerState gSamp : register(s0);   // sprite 管线本来就是 wrap（装饰 tile 是真平铺）
SamplerState gSampPoint : register(s1);   // 点采样 + wrap（tutorial_tile 48×48 二值贴图）

struct SpriteVSOut {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
};

float4 SampleSprite(float2 uv) {
#if USE_HW_MIP
    return gTex.Sample(gSamp, uv);
#else
    float2 span = abs(ddx(uv)) + abs(ddy(uv));
    if (max(span.x, span.y) > 0.25) {
        float2 o = span * 0.25;
        return (gTex.Sample(gSamp, uv + float2( o.x,  o.y))
              + gTex.Sample(gSamp, uv + float2(-o.x,  o.y))
              + gTex.Sample(gSamp, uv + float2( o.x, -o.y))
              + gTex.Sample(gSamp, uv + float2(-o.x, -o.y))) * 0.25;
    }
    return gTex.Sample(gSamp, uv);
#endif
}

SpriteVSOut SpriteVS(uint vid : SV_VertexID) {
    float2 corners[4] = {
        float2(-1.0, -1.0),
        float2( 1.0, -1.0),
        float2(-1.0,  1.0),
        float2( 1.0,  1.0)
    };
    float2 c = corners[vid];
    float2 local = c * sprite_half;
    float2 rot_local = float2(local.x * sprite_cos - local.y * sprite_sin,
                              local.x * sprite_sin + local.y * sprite_cos);
    float2 p = sprite_pos + rot_local;
    float2 cam_space;
    if (rel_to > 0.5) {
        cam_space = p;
    } else {
        float2 w = p - cam_pos;
        cam_space = float2(w.x * cam_cos + w.y * cam_sin,
                           -w.x * cam_sin + w.y * cam_cos);
    }
    SpriteVSOut o;
    o.pos = float4(cam_space * view_scale, 0.0, 1.0);
    o.uv = (c * float2(0.5, -0.5) + 0.5) * tile_uv;
    return o;
}

float4 SpritePS(SpriteVSOut i) : SV_TARGET {
    // 原版 Unity 贴图默认开 mipmap，缩小到每 texel 不足 1 px 时走三线性（等于盒式平均）。
    // 我们只有 1 级 mip，缩小时点采样会出摩尔纹：`deco_dot` 是 64² 黑点、`tile=1000`，
    // 在 ~1900 px 宽的 quad 上每次重复只有 1.9 px，采样点与点阵的 beat 就摊成了整屏
    // ~10 px 的假点阵（原版没有）。这里按像素 footprint 取 4 点做盒式平均来等效 mip。
    float4 c = SampleSprite(i.uv);
    c *= tint;
    if (premul > 0.5) c.rgb *= c.a;
    return c;
}

float4 SpritePSPoint(SpriteVSOut i) : SV_TARGET {
    float4 c = gTex.Sample(gSampPoint, i.uv);
    c *= tint;
    if (premul > 0.5) c.rgb *= c.a;
    return c;
}

float4 SpriteMaskWritePS(SpriteVSOut i) : SV_TARGET {
    float a = SampleSprite(i.uv).a;
    if (a < 0.2) discard;
    return float4(1.0, 0.0, 0.0, 1.0);
}

float4 SpriteBlendPS(SpriteVSOut i) : SV_TARGET {
    int2 pxy = int2(i.pos.xy);
    int packed = int(premul + 0.5);
    int bmode = packed & 15;
    int mmode = packed >> 4;
    if (mmode == 2) {
        if (gMask.Load(int3(pxy, 0)).r < 0.5) discard;
    } else if (mmode == 3) {
        if (gMask.Load(int3(pxy, 0)).r >= 0.5) discard;
    }
    float4 s = SampleSprite(i.uv) * tint;
    if (bmode == 0) return s;
    float3 b = gGrab.Load(int3(pxy, 0)).rgb;
    float3 out_rgb = s.rgb;
    if (bmode == 6) {
        // SoftLight (Hidden/BlendModes/VisualDeco/Grab DXBC [12])
        float3 scr = 1.0 - (1.0 - b) * (1.0 - s.rgb);
        out_rgb = b * (1.0 - b) * s.rgb + scr * b;
    } else if (bmode == 5) {
        // Overlay (Hidden/BlendModes/VisualDeco/Grab DXBC [11])
        float3 lo = 2.0 * s.rgb * b;
        float3 hi = 1.0 - 2.0 * (1.0 - b) * (1.0 - s.rgb);
        out_rgb = (b > 0.5) ? hi : lo;
    } else if (bmode == 4) {
        // Difference (Hidden/BlendModes/VisualDeco/Grab DXBC [18])
        out_rgb = abs(b - s.rgb);
    } else if (bmode == 3) {
        out_rgb = b * s.rgb;
    } else if (bmode == 2) {
        out_rgb = 1.0 - (1.0 - b) * (1.0 - s.rgb);
    } else if (bmode == 1) {
        out_rgb = b + s.rgb;
    }
    return float4(out_rgb, s.a);
}
)HLSL";

// ---------------- 精灵实例化（批量）----------------
// 每组常量只含“整组相同”的量：相机、premul；逐精灵的量（含 tileUV/rel_to）走实例缓冲。
// PS 逐字复制 SPRITE_SHADER_SRC 的 4-tap 盒式平均，保证缩小采样逐像素一致。
struct SpriteInstCB {
    float cam_x, cam_y;
    float cam_cos, cam_sin;
    float scale_x, scale_y;
    float premul;
};

const char* SPRITE_INST_SHADER_SRC = R"HLSL(
cbuffer SpriteInstCB : register(b0) {
    float2 cam_pos;
    float cam_cos;
    float cam_sin;
    float2 view_scale;
    float premul;
};

struct SpriteInst {
    float2 pos;
    float2 half_v;
    float cos_v;
    float sin_v;
    float4 tint;
    float2 tile_uv;
    float rel_to;
    float pad;
};

StructuredBuffer<SpriteInst> gInst : register(t1);
Texture2D gTex : register(t0);
SamplerState gSamp : register(s0);   // sprite 管线本来就是 wrap（装饰 tile 是真平铺）

struct SpriteVSOut {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
    float4 col : COLOR0;
};

SpriteVSOut SpriteVS(uint vid : SV_VertexID, uint iid : SV_InstanceID) {
    SpriteInst d = gInst[iid];
    float2 corners[4] = {
        float2(-1.0, -1.0),
        float2( 1.0, -1.0),
        float2(-1.0,  1.0),
        float2( 1.0,  1.0)
    };
    float2 c = corners[vid];
    float2 local = c * d.half_v;
    float2 rot_local = float2(local.x * d.cos_v - local.y * d.sin_v,
                              local.x * d.sin_v + local.y * d.cos_v);
    float2 p = d.pos + rot_local;
    float2 cam_space;
    if (d.rel_to > 0.5) {
        cam_space = p;
    } else {
        float2 w = p - cam_pos;
        cam_space = float2(w.x * cam_cos + w.y * cam_sin,
                           -w.x * cam_sin + w.y * cam_cos);
    }
    SpriteVSOut o;
    o.pos = float4(cam_space * view_scale, 0.0, 1.0);
    o.uv = (c * float2(0.5, -0.5) + 0.5) * d.tile_uv;
    o.col = d.tint;
    return o;
}

float4 SpritePS(SpriteVSOut i) : SV_TARGET {
#if USE_HW_MIP
    float4 c = gTex.Sample(gSamp, i.uv);
#else
    float2 span = abs(ddx(i.uv)) + abs(ddy(i.uv));
    float4 c;
    if (max(span.x, span.y) > 0.25) {
        float2 o = span * 0.25;
        c = (gTex.Sample(gSamp, i.uv + float2( o.x,  o.y))
           + gTex.Sample(gSamp, i.uv + float2(-o.x,  o.y))
           + gTex.Sample(gSamp, i.uv + float2( o.x, -o.y))
           + gTex.Sample(gSamp, i.uv + float2(-o.x, -o.y))) * 0.25;
    } else {
        c = gTex.Sample(gSamp, i.uv);
    }
#endif
    c *= i.col;
    if (premul > 0.5) c.rgb *= c.a;
    return c;
}
)HLSL";

} // namespace

static bool is_deco_mip_on() {
    static const bool on = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_DECOMIP");
        return !s || *s != '0';
    }();
    return on;
}

static size_t build_rgba_mips(const uint8_t* base_rgba, UINT gpu_w, UINT gpu_h,
                              std::vector<std::vector<uint8_t>>& out_mips) {
    out_mips.clear();
    if (!base_rgba || gpu_w == 0 || gpu_h == 0) return 0;
    UINT mip_count = 1;
    UINT s = std::max(gpu_w, gpu_h);
    while (s > 1) { s >>= 1; ++mip_count; }
    out_mips.reserve(mip_count - 1);
    size_t total_mip_bytes = 0;
    UINT mw = gpu_w, mh = gpu_h;
    const uint8_t* cf = base_rgba;
    while (mw > 1 || mh > 1) {
        const UINT nw = std::max<UINT>(1, mw / 2), nh = std::max<UINT>(1, mh / 2);
        std::vector<uint8_t> nxt(static_cast<size_t>(nw) * nh * 4);
        for (UINT y = 0; y < nh; ++y) {
            const UINT y0 = std::min(mh - 1, y * 2), y1 = std::min(mh - 1, y * 2 + 1);
            for (UINT x = 0; x < nw; ++x) {
                const UINT x0 = std::min(mw - 1, x * 2), x1 = std::min(mw - 1, x * 2 + 1);
                for (int c = 0; c < 4; ++c) {
                    const uint32_t v = static_cast<uint32_t>(cf[(static_cast<size_t>(y0) * mw + x0) * 4 + c])
                        + cf[(static_cast<size_t>(y0) * mw + x1) * 4 + c]
                        + cf[(static_cast<size_t>(y1) * mw + x0) * 4 + c]
                        + cf[(static_cast<size_t>(y1) * mw + x1) * 4 + c];
                    nxt[(static_cast<size_t>(y) * nw + x) * 4 + c] = static_cast<uint8_t>((v + 2) >> 2);
                }
            }
        }
        total_mip_bytes += nxt.size();
        out_mips.push_back(std::move(nxt));
        cf = out_mips.back().data();
        mw = nw; mh = nh;
    }
    return total_mip_bytes;
}

// -----------------------------------------------------------------------------
// 常驻工作线程池
// 之前每帧 create/join N 条 std::thread：Windows 上单条创建 10~30µs，六条就是 0.1~0.2ms 的
// 纯系统调用，还会带进几毫秒的调度毛刺（p95/p99）。这里改成常驻线程 + 自旋等待，
// 一次派遣只有几微秒。空闲时先自旋约 3ms 再 Sleep(1)，不吃 CPU。
// seen 必须由创建线程传进来：如果 worker 自己在启动时才读 pool_gen_，而此时主线程已经
// 发过任务（gen 已经 +1），它会把这一代当成"已经处理过"，主线程就永远等不到它。
void D3D12Renderer::pool_worker(unsigned idx, uint32_t seen) {
    // 提帧（零像素）：worker 只在帧内干活，抬高自身优先级能明显减少"被后台进程抢走
    // 几毫秒"造成的长尾帧。默认 ABOVE_NORMAL；HYPERORBIT_PRIO=0 关、=2 用 HIGHEST。
    static const int pool_prio = [] {
        const char* e = EngineConfig::get().raw("HYPERORBIT_PRIO");
        return e ? std::atoi(e) : 1;   // 与主进程同档
    }();
    if (pool_prio > 0) {
        SetThreadPriority(GetCurrentThread(),
                          pool_prio >= 2 ? THREAD_PRIORITY_HIGHEST : THREAD_PRIORITY_ABOVE_NORMAL);
    }
    for (;;) {
        uint32_t spins = 0;
        while (pool_gen_.load(std::memory_order_acquire) == seen) {
            if (pool_quit_.load(std::memory_order_relaxed)) return;
            // 先短自旋（约 0.2ms）扛住连续帧，之后就阻塞等：空闲时线程池不吃 CPU。
            // 原来无条件自旋 ~5ms 再 Sleep(1)，等于 5 个常驻线程一直打满 6 个核里的 5 个，
            // 音频线程（还有系统里的别的进程）被挤到调度队列后面，会偶发爆音；
            // 主线程等 worker 时也会被拖出几十毫秒的毛刺（实测 emit 0.7ms 偶尔变 26ms）。
            if (++spins < 20000) { YieldProcessor(); continue; }
            std::unique_lock<std::mutex> lk(pool_mu_);
            pool_cv_.wait_for(lk, std::chrono::milliseconds(200), [&] {
                return pool_gen_.load(std::memory_order_relaxed) != seen ||
                       pool_quit_.load(std::memory_order_relaxed);
            });
            spins = 0;
        }
        seen = pool_gen_.load(std::memory_order_acquire);
        if (pool_quit_.load(std::memory_order_relaxed)) return;
        if (idx > pool_active_.load(std::memory_order_relaxed)) continue;
        pool_job_(idx);
        pool_done_.fetch_add(1, std::memory_order_release);
    }
}

void D3D12Renderer::pool_stop() {
    if (pool_th_.empty()) return;
    pool_quit_.store(true, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lk(pool_mu_);
        pool_gen_.fetch_add(1, std::memory_order_release);
    }
    pool_cv_.notify_all();
    for (auto& t : pool_th_) if (t.joinable()) t.join();
    pool_th_.clear();
    pool_quit_.store(false, std::memory_order_relaxed);
    pool_active_.store(0, std::memory_order_relaxed);
}

// 只增不减：一帧里会先用 w 个 worker 生成新块、再用 5 个 worker 发槽位，
// 原来的实现每次数量变化都 pool_stop()+重建全部线程，等于每帧 8 条线程的 create/join，
// 这就是"帧率不稳"的主因之一（join 时还会等自旋中的 worker 退出）。
void D3D12Renderer::pool_ensure(unsigned nworkers) {
    if (pool_th_.size() >= nworkers) return;
    const uint32_t g0 = pool_gen_.load(std::memory_order_relaxed);
    const size_t old = pool_th_.size();
    pool_th_.reserve(nworkers);
    for (size_t i = old; i < nworkers; ++i) {
        pool_th_.emplace_back([this, i, g0] { pool_worker(static_cast<unsigned>(i + 1), g0); });
    }
}

void D3D12Renderer::run_parallel(unsigned n, const std::function<void(unsigned)>& fn) {
    if (n <= 1) { fn(0); return; }
    pool_ensure(n - 1);
    pool_active_.store(n - 1, std::memory_order_relaxed);
    pool_job_ = fn;
    pool_done_.store(0, std::memory_order_relaxed);
    {
        std::lock_guard<std::mutex> lk(pool_mu_);
        pool_gen_.fetch_add(1, std::memory_order_release);
    }
    pool_cv_.notify_all();
    fn(0);                                  // 主线程自己也干一段
    // 兜底看门狗：正常几毫秒就等到，这里只是万一线程池出问题时别把主循环焊死。
    long long spins = 0;
    while (pool_done_.load(std::memory_order_acquire) < n - 1) {
        if ((++spins & 0xFFFF) == 0 && spins > 200000000LL) {
            std::fprintf(stderr, "[Pool] wait timeout (%u/%u)\n", pool_done_.load(), n - 1);
            break;
        }
        YieldProcessor();
    }
}

static double wrap360(double a) { a = std::fmod(a, 360.0); return a < 0.0 ? a + 360.0 : a; }

// 残差：从 start 扫 signed_sweep 之后离 target 还差多少（mod 360 最小夹角）
static double sweep_residual(double start_deg, double target_deg, double signed_sweep) {
    const double d = std::abs(wrap360(start_deg + signed_sweep - target_deg));
    return std::min(d, 360.0 - d);
}

// 6.298：整张谱**只允许一个旋向**（原版 scrFloor.isCCW / isCW 由手性定，
//   SetupFloorAngles 里 `isCCW = !flag2`，无 Twirl 时全谱同一个值；planet 的
//   angle 一律 `+= ... * (isCW ? 1 : -1)`），不存在"每块砖按几何就近拐"这种事。
//   我 6.297 用"就近选一侧"修 45deg，代价是直行砖被选了 +1、弯砖被选了 -1，
//   同一条谱里旋向在每块砖之间来回翻 —— 用户看到的就是"全是顺时针/方向反了"。
//   现在：旋向由手性给（chir 为 +1=CW / -1=CCW，取反即为我方 y-up 世界里的数学角方向；不再乘 bpm 符号以免双重取反抵消），
//   端点只做**保护性校验**：若手性那一侧在数学上到不了出口（极少数畸形步长），才回退。
static double pick_dir(double start_deg, double target_deg, double sweep_deg, double pref) {
    if (sweep_deg <= 1e-9) return pref;
    const double e_pref = sweep_residual(start_deg, target_deg, pref * sweep_deg);
    const double e_other = sweep_residual(start_deg, target_deg, -pref * sweep_deg);
    return (e_other + 0.75 < e_pref) ? -pref : pref;
}

AutoPlayState eval_autoplay(const Chart& chart, int64_t t_ns) {
    AutoPlayState ap{};
    if (chart.tiles.empty()) return ap;

    const auto& tiles = chart.tiles;
    // 末尾补的"终点砖"不是可玩地板：判定/停靠都只能到 playable()-1
    const size_t PLAY = chart.playable();

    if (t_ns <= chart.countdown_ns) {
        ap.cur_tile = 0;
        ap.pivot_x = tiles[0].x;
        ap.pivot_y = tiles[0].y;
        ap.bpm = tiles[0].bpm;
        ap.planets = tiles[0].planets;
        double rem_s = static_cast<double>(chart.countdown_ns - t_ns) / 1e9;
        double total_s = static_cast<double>(chart.countdown_ns) / 1e9;
        double deg_per_s = (std::abs(tiles[0].bpm) / 60.0) * 180.0;
        // 6.298：旋向与进行中分支同一套（chir 为 +1=CW / -1=CCW，取反即 y-up 世界数学角方向；不乘 bpm 符号以免抵消）
        const double dir = (tiles[0].chir >= 0) ? -1.0 : 1.0;
        // 6.283：倒计时用**已过时间**推进（total-rem），不是剩余时间。
        //   原来写成 `+ dir*rem_s*deg_per_s`：rem 随时间递减 ⇒ 视觉上倒着转（开局蓝球顺时针），
        //   到 0 拍结束时又和进行中分支的 `start_deg + dir*elapsed` 接上，看上去就像凭空插了个 Twirl。
        //   SRC: scrPlanet.cs:383 的 angle 是随 songposition 单调累加的，到第一下命中时
        //   angle = countdown_ticks*π（0deg 谱 3 拍 ⇒ 540°≡180° = tiles[1].start_deg），与进行中分支连续。
        ap.orbit_deg = tiles[0].angle_deg + dir * (total_s - rem_s) * deg_per_s;
        ap.orbit_cx = ap.pivot_x;
        ap.orbit_cy = ap.pivot_y;
        return ap;
    }

    auto it = std::upper_bound(tiles.begin(), tiles.end(), t_ns,
        [](int64_t val, const Tile& t) { return val < t.t_ns; });

    size_t next_idx = static_cast<size_t>(it - tiles.begin());
    if (next_idx >= PLAY) {
        const Tile& last = tiles[PLAY - 1];
        ap.cur_tile = PLAY - 1;
        ap.pivot_x = last.x;
        ap.pivot_y = last.y;
        ap.orbit_cx = last.x;
        ap.orbit_cy = last.y;
        ap.bpm = last.bpm;
        ap.planets = last.planets;
        ap.pivot_parity = last.pivot_parity;

        const double after_s = (t_ns > last.t_ns)
            ? static_cast<double>(t_ns - last.t_ns) / 1e9 : 0.0;
        const double deg_per_s = (std::abs(last.bpm) / 60.0) * 180.0;
        const double dir = (last.chir >= 0) ? -1.0 : 1.0;
        const Tile& before_last = (PLAY >= 2) ? tiles[PLAY - 2] : last;
        const double dx = before_last.x - last.x;
        const double dy = before_last.y - last.y;
        const double start_post_deg = (std::hypot(dx, dy) > 1e-6)
            ? std::atan2(dy, dx) * (180.0 / PI)
            : static_cast<double>(last.angle_deg) + 180.0;
        ap.orbit_deg = start_post_deg + dir * after_s * deg_per_s;
        return ap;
    }

    const size_t land_idx = next_idx;
    const size_t prev_idx = (land_idx > 0) ? (land_idx - 1) : 0;
    const size_t prev_prev_idx = (prev_idx > 0) ? (prev_idx - 1) : 0;

    const Tile& prev = tiles[prev_idx];
    const Tile& nxt = tiles[land_idx];
    ap.cur_tile = prev_idx; // 已落脚砖下标（t_ns <= 当前时刻的最大砖，与倒计时=0/收尾=PLAY-1连续）
    ap.pivot_x = prev.x;
    ap.pivot_y = prev.y;
    ap.orbit_cx = prev.x;
    ap.orbit_cy = prev.y;
    ap.bpm = prev.bpm;
    ap.planets = prev.planets;
    ap.pivot_parity = prev.pivot_parity;

    const double dir_chir = (prev.chir >= 0) ? -1.0 : 1.0;
    double start_deg = nxt.start_deg;
    double end_deg = (prev.hold_length >= 0) ? static_cast<double>(prev.angle_deg) : static_cast<double>(nxt.angle_deg);

    if (prev.hold_length < 0) {
        const double dx_next = nxt.x - prev.x;
        const double dy_next = nxt.y - prev.y;
        const double d2_next = dx_next * dx_next + dy_next * dy_next;
        if (d2_next >= 0.04 && d2_next <= 6.25) {
            end_deg = std::atan2(dy_next, dx_next) * (180.0 / PI);
        }
    }
    if (prev_idx > 0) {
        const Tile& prev_prev = tiles[prev_prev_idx];
        const double dx_prev = prev_prev.x - prev.x;
        const double dy_prev = prev_prev.y - prev.y;
        const double d2_prev = dx_prev * dx_prev + dy_prev * dy_prev;
        if (d2_prev >= 0.04 && d2_prev <= 6.25) {
            start_deg = std::atan2(dy_prev, dx_prev) * (180.0 / PI);
        }
    }

    double total_sweep = (dir_chir < 0.0) ? wrap360(start_deg - end_deg) : wrap360(end_deg - start_deg);
    if (total_sweep < 1e-3) total_sweep = 360.0;
    if (prev.hold_length > 0) total_sweep += static_cast<double>(prev.hold_length) * 360.0;

    const double u = (nxt.dt_ns > 0)
        ? std::clamp(static_cast<double>(t_ns - prev.t_ns) / static_cast<double>(nxt.dt_ns), 0.0, 1.0)
        : 1.0;
    ap.orbit_deg = start_deg + dir_chir * total_sweep * u;

    if (prev.hold_length >= 0) {
        const double exit_rad = static_cast<double>(prev.angle_deg) * (PI / 180.0);
        const double target_x = nxt.x - std::cos(exit_rad);
        const double target_y = nxt.y - std::sin(exit_rad);
        ap.hold_off_x = u * (target_x - prev.x);
        ap.hold_off_y = u * (target_y - prev.y);
        const double bob = (prev.hold_tiles > 0.0f)
            ? (0.1 * std::sin((static_cast<double>(prev.angle_deg) - ap.orbit_deg) * (PI / 180.0)))
            : 0.0;
        ap.pivot_x = prev.x + ap.hold_off_x + bob;
        ap.pivot_y = prev.y + ap.hold_off_y + bob;
        ap.orbit_cx = ap.pivot_x;
        ap.orbit_cy = ap.pivot_y;
    }
    return ap;
}

D3D12Renderer::~D3D12Renderer() {
    pool_stop();
    shutdown();
}

bool D3D12Renderer::init(HWND hwnd, int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    // 提帧（零像素）：把本进程/主线程抬一档优先级，减少被后台进程抢占造成的长尾帧
    // （压力谱上平均 5.2 ms，但 30% 的帧会冒到 7–44 ms，全是正常负载下的调度抖动）。
    // 默认 ABOVE_NORMAL（不抢音频、又能压住长尾）；HYPERORBIT_PRIO=0 关，=2 HIGHEST。
    {
        const char* pe = EngineConfig::get().raw("HYPERORBIT_PRIO");
        const int p = pe ? std::atoi(pe) : 1;   // 默认 ABOVE_NORMAL：保住长尾，又不抢音频
        if (p > 0) {
            SetPriorityClass(GetCurrentProcess(),
                             p >= 2 ? HIGH_PRIORITY_CLASS : ABOVE_NORMAL_PRIORITY_CLASS);
            SetThreadPriority(GetCurrentThread(),
                              p >= 2 ? THREAD_PRIORITY_HIGHEST : THREAD_PRIORITY_ABOVE_NORMAL);
        }
    }

    IDXGIFactory4* factory4 = nullptr;
    if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory4), reinterpret_cast<void**>(&factory4)))) {
        return false;
    }

    IDXGIFactory5* factory5 = nullptr;
    if (SUCCEEDED(factory4->QueryInterface(__uuidof(IDXGIFactory5), reinterpret_cast<void**>(&factory5)))) {
        BOOL tearing = FALSE;
        if (SUCCEEDED(factory5->CheckFeatureSupport(DXGI_FEATURE_PRESENT_ALLOW_TEARING, &tearing, sizeof(tearing)))) {
            allow_tearing_ = (tearing == TRUE);
        }
        factory5->Release();
    }

    IDXGIAdapter1* adapter = nullptr;
    IDXGIFactory6* factory6 = nullptr;
    if (SUCCEEDED(factory4->QueryInterface(__uuidof(IDXGIFactory6), reinterpret_cast<void**>(&factory6)))) {
        for (UINT i = 0; factory6->EnumAdapterByGpuPreference(i, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
                __uuidof(IDXGIAdapter1), reinterpret_cast<void**>(&adapter)) != DXGI_ERROR_NOT_FOUND; ++i) {
            DXGI_ADAPTER_DESC1 desc{};
            adapter->GetDesc1(&desc);
            if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) { adapter->Release(); adapter = nullptr; continue; }
            if (SUCCEEDED(D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), reinterpret_cast<void**>(&device_)))) {
                WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, adapter_name_, sizeof(adapter_name_), nullptr, nullptr);
                break;
            }
            adapter->Release();
            adapter = nullptr;
        }
        factory6->Release();
    }
    if (!device_) {
        for (UINT i = 0; factory4->EnumAdapters1(i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i) {
            DXGI_ADAPTER_DESC1 desc{};
            adapter->GetDesc1(&desc);
            if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) { adapter->Release(); adapter = nullptr; continue; }
            if (SUCCEEDED(D3D12CreateDevice(adapter, D3D_FEATURE_LEVEL_11_0, __uuidof(ID3D12Device), reinterpret_cast<void**>(&device_)))) {
                WideCharToMultiByte(CP_UTF8, 0, desc.Description, -1, adapter_name_, sizeof(adapter_name_), nullptr, nullptr);
                break;
            }
            adapter->Release();
            adapter = nullptr;
        }
    }
    if (adapter) adapter->Release();

    if (!device_) {
        std::fprintf(stderr, "[Init] no D3D12 device (adapters enum failed)\n");
        factory4->Release();
        return false;
    }

    D3D12_COMMAND_QUEUE_DESC qd{};
    qd.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
    if (FAILED(device_->CreateCommandQueue(&qd, __uuidof(ID3D12CommandQueue), reinterpret_cast<void**>(&queue_)))) {
        std::fprintf(stderr, "[Init] CreateCommandQueue failed\n");
        factory4->Release();
        return false;
    }

    DXGI_SWAP_CHAIN_DESC1 scd{};
    scd.Width = width_;
    scd.Height = height_;
    scd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    scd.SampleDesc.Count = 1;
    scd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    scd.BufferCount = FRAME_COUNT;
    scd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    scd.Flags = allow_tearing_ ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;

    IDXGISwapChain1* sc1 = nullptr;
    HRESULT hr = factory4->CreateSwapChainForHwnd(queue_, hwnd, &scd, nullptr, nullptr, &sc1);
    factory4->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
    factory4->Release();
    if (FAILED(hr)) { std::fprintf(stderr, "[Init] CreateSwapChainForHwnd failed hr=0x%08lX\n", static_cast<unsigned long>(hr)); return false; }

    sc1->QueryInterface(__uuidof(IDXGISwapChain3), reinterpret_cast<void**>(&swapchain_));
    sc1->Release();

    D3D12_DESCRIPTOR_HEAP_DESC rtv_hd{};
    rtv_hd.NumDescriptors = FRAME_COUNT + 6;   // +3 bg_rt_ / +4 post_rt_ / +5 mask_rt_
    rtv_hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
    if (FAILED(device_->CreateDescriptorHeap(&rtv_hd, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void**>(&rtv_heap_)))) {
        return false;
    }
    rtv_inc_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

    D3D12_DESCRIPTOR_HEAP_DESC srv_hd{};
    srv_hd.NumDescriptors = MASK_SRV_SLOT + 1;
    srv_hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    srv_hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    if (FAILED(device_->CreateDescriptorHeap(&srv_hd, __uuidof(ID3D12DescriptorHeap), reinterpret_cast<void**>(&srv_heap_)))) {
        return false;
    }
    srv_inc_ = device_->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

    create_rtvs();
    {
        const char* e = EngineConfig::get().raw("HYPERORBIT_SCENEHDR");
        if (e != nullptr && e[0] == '1') scene_format_ = DXGI_FORMAT_R16G16B16A16_FLOAT;
    }
    if (!create_scene_rt()) return false;

    for (UINT i = 0; i < FRAME_COUNT; ++i) {
        if (FAILED(device_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, __uuidof(ID3D12CommandAllocator), reinterpret_cast<void**>(&allocators_[i])))) {
            return false;
        }
    }
    if (FAILED(device_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocators_[0], nullptr,
                                         __uuidof(ID3D12GraphicsCommandList), reinterpret_cast<void**>(&cmd_)))) {
        return false;
    }
    cmd_->Close();

    if (FAILED(device_->CreateFence(0, D3D12_FENCE_FLAG_NONE, __uuidof(ID3D12Fence), reinterpret_cast<void**>(&fence_)))) {
        return false;
    }
    fence_event_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);

    {
        // 分步创建：失败时打印是哪一级（排障用；成功路径不加任何输出）
        if (!create_pipeline()) { std::fprintf(stderr, "[Init] create_pipeline failed\n"); return false; }
        if (!create_post_pipeline()) {
            std::fprintf(stderr, "[Init] create_post_pipeline failed (PostConstants=%zu B)\n",
                         sizeof(PostConstants));
            return false;
        }
        if (!create_sprite_pipeline()) { std::fprintf(stderr, "[Init] create_sprite_pipeline failed\n"); return false; }
        if (!create_hold_pipeline()) { std::fprintf(stderr, "[Init] create_hold_pipeline failed\n"); return false; }
        if (!create_instance_upload_buffer()) { std::fprintf(stderr, "[Init] instance upload buffer failed\n"); return false; }
        if (!create_popup_upload_buffer()) { std::fprintf(stderr, "[Init] popup upload buffer failed\n"); return false; }
    }
    {
        const char* e = EngineConfig::get().raw("HYPERORBIT_SPRBATCH");
        sprite_batch_off_ = (e != nullptr && e[0] == '0');
    }
    // 精灵实例化管线失败不致命：draw_sprite_batch 会自动回落到逐条路径
    if (!sprite_batch_off_) create_sprite_inst_pipeline();

    instances_.reserve(inst_cap_);
    return true;
}

void D3D12Renderer::create_rtvs() {
    D3D12_CPU_DESCRIPTOR_HANDLE h = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    for (UINT i = 0; i < FRAME_COUNT; ++i) {
        swapchain_->GetBuffer(i, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&backbuffers_[i]));
        device_->CreateRenderTargetView(backbuffers_[i], nullptr, h);
        h.ptr += rtv_inc_;
    }
}

bool D3D12Renderer::create_scene_rt() {
    if (scene_rt_) { scene_rt_->Release(); scene_rt_ = nullptr; }
    if (feedback_rt_) { feedback_rt_->Release(); feedback_rt_ = nullptr; }
    if (half_rt_) { half_rt_->Release(); half_rt_ = nullptr; }
    if (bloom_rt_) { bloom_rt_->Release(); bloom_rt_ = nullptr; }
    if (post_rt_) { post_rt_->Release(); post_rt_ = nullptr; }
    if (grab_rt_) { grab_rt_->Release(); grab_rt_ = nullptr; }
    if (mask_rt_) { mask_rt_->Release(); mask_rt_ = nullptr; }
    post_in_srv_ = false;
    half_in_srv_ = false;
    scene_rt_cleared_ = false;
    feedback_valid_ = false;

    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;

    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    rd.Width = static_cast<UINT64>(std::max(1, width_));
    rd.Height = static_cast<UINT>(std::max(1, height_));
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.Format = scene_format_;
    rd.SampleDesc.Count = 1;
    rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
            D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&scene_rt_)))) {
        return false;
    }

    D3D12_RESOURCE_DESC fd = rd;
    fd.Flags = D3D12_RESOURCE_FLAG_NONE;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &fd,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&feedback_rt_)))) {
        return false;
    }

    D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += static_cast<SIZE_T>(FRAME_COUNT) * rtv_inc_;
    device_->CreateRenderTargetView(scene_rt_, nullptr, rtv);

    // 1/FastFilter 分辨率的中间靶（Blur_Movie 的 pass 真的在低分辨率上跑，见 IL）
    D3D12_RESOURCE_DESC hrd = rd;
    hrd.Width = static_cast<UINT64>(std::max(1, width_ / 2));
    hrd.Height = static_cast<UINT>(std::max(1, height_ / 2));
    hrd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;   // post PSO 的 RTV 是 UNORM，这个靶必须同格式
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &hrd,
            D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&half_rt_)))) {
        return false;
    }
    D3D12_CPU_DESCRIPTOR_HANDLE hrtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    hrtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 1) * rtv_inc_;
    device_->CreateRenderTargetView(half_rt_, nullptr, hrtv);

    D3D12_SHADER_RESOURCE_VIEW_DESC srvd{};
    srvd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvd.Texture2D.MipLevels = 1;
    D3D12_SHADER_RESOURCE_VIEW_DESC srvd_scene = srvd;
    srvd_scene.Format = scene_format_;
    D3D12_CPU_DESCRIPTOR_HANDLE srv_h = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    device_->CreateShaderResourceView(scene_rt_, &srvd_scene, srv_h);
    srv_h.ptr += srv_inc_;
    device_->CreateShaderResourceView(feedback_rt_, &srvd_scene, srv_h);

    // Blur_Movie 的低分辨率靶，放在 SRV 堆最后一个槽（post 的 t1）
    D3D12_CPU_DESCRIPTOR_HANDLE hsrv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    hsrv.ptr += static_cast<SIZE_T>(HALF_SRV_SLOT) * srv_inc_;
    device_->CreateShaderResourceView(half_rt_, &srvd, hsrv);

    // VideoBloom 亮部靶：高固定 198（VideoBloom.cs `num = 198/height`），宽按同比例。
    // 原版这里是两次硬件降采样（w→w/大量 像素平均），我们用一个 bright-pass 里 3×3 盒平均近似。
    bloom_th_ = static_cast<UINT>(std::max<int64_t>(1, static_cast<int64_t>(height_) * 198 / 1080));
    bloom_tw_ = static_cast<UINT>(std::max<int64_t>(1, static_cast<int64_t>(width_) * 198 / 1080));
    D3D12_RESOURCE_DESC brd = rd;
    brd.Width = bloom_tw_;
    brd.Height = bloom_th_;
    brd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;   // bright-pass 由 post PSO 写，同格式要求
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &brd,
            D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&bloom_rt_)))) {
        return false;
    }
    D3D12_CPU_DESCRIPTOR_HANDLE brtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    brtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 2) * rtv_inc_;
    device_->CreateRenderTargetView(bloom_rt_, nullptr, brtv);
    D3D12_CPU_DESCRIPTOR_HANDLE bsrv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    bsrv.ptr += static_cast<SIZE_T>(BLOOM_SRV_SLOT) * srv_inc_;
    device_->CreateShaderResourceView(bloom_rt_, &srvd, bsrv);

    // 背景装饰层（全分辨率，格式同 scene），post 的 t4
    if (bg_rt_) { bg_rt_->Release(); bg_rt_ = nullptr; }
    bg_in_srv_ = false;
    bg_valid_ = false;   // 6.210：新靶没有可信的累积内容
    D3D12_RESOURCE_DESC grd = rd;
    grd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &grd,
            D3D12_RESOURCE_STATE_RENDER_TARGET, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&bg_rt_)))) {
        return false;
    }
    D3D12_CPU_DESCRIPTOR_HANDLE grtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    grtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 3) * rtv_inc_;
    device_->CreateRenderTargetView(bg_rt_, nullptr, grtv);
    D3D12_CPU_DESCRIPTOR_HANDLE gsrv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    gsrv.ptr += static_cast<SIZE_T>(BG_SRV_SLOT) * srv_inc_;
    device_->CreateShaderResourceView(bg_rt_, &srvd_scene, gsrv);

    // 6.176：两段后处理的中间靶（全屏，与 post PSO 的 RTV 同格式）
    D3D12_RESOURCE_DESC prd = rd;
    prd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    prd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &prd,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&post_rt_)))) {
        return false;
    }
    post_in_srv_ = true;
    D3D12_CPU_DESCRIPTOR_HANDLE prtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    prtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 4) * rtv_inc_;
    device_->CreateRenderTargetView(post_rt_, nullptr, prtv);
    D3D12_CPU_DESCRIPTOR_HANDLE psrv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    psrv.ptr += static_cast<SIZE_T>(POST_SRV_SLOT) * srv_inc_;
    device_->CreateShaderResourceView(post_rt_, &srvd, psrv);

    D3D12_RESOURCE_DESC grab_d = rd;
    grab_d.Flags = D3D12_RESOURCE_FLAG_NONE;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &grab_d,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&grab_rt_)))) {
        return false;
    }
    D3D12_CPU_DESCRIPTOR_HANDLE gbsrv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    gbsrv.ptr += static_cast<SIZE_T>(GRAB_SRV_SLOT) * srv_inc_;
    device_->CreateShaderResourceView(grab_rt_, &srvd_scene, gbsrv);

    D3D12_RESOURCE_DESC mrd = rd;
    mrd.Format = DXGI_FORMAT_R8_UNORM;
    mrd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &mrd,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&mask_rt_)))) {
        return false;
    }
    D3D12_CPU_DESCRIPTOR_HANDLE mrtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    mrtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 5) * rtv_inc_;
    device_->CreateRenderTargetView(mask_rt_, nullptr, mrtv);
    D3D12_SHADER_RESOURCE_VIEW_DESC msrvd = srvd;
    msrvd.Format = DXGI_FORMAT_R8_UNORM;
    D3D12_CPU_DESCRIPTOR_HANDLE msrv = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    msrv.ptr += static_cast<SIZE_T>(MASK_SRV_SLOT) * srv_inc_;
    device_->CreateShaderResourceView(mask_rt_, &msrvd, msrv);
    return true;
}

bool D3D12Renderer::create_pipeline() {
    D3D12_ROOT_PARAMETER params[7]{};
    // Param 0: 8 x 32-bit Root Constants at b0
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[0].Constants.ShaderRegister = 0;
    params[0].Constants.RegisterSpace = 0;
    params[0].Constants.Num32BitValues = sizeof(FrameConstants) / 4;
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    // Param 1: Root SRV at t0 (StructuredBuffer<InstanceData>)
    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    params[1].Descriptor.ShaderRegister = 0;
    params[1].Descriptor.RegisterSpace = 0;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

    // Param 2: 砖块纹理 tile_unlit（t1），只有像素阶段用到
    D3D12_DESCRIPTOR_RANGE tile_range{};
    tile_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    tile_range.NumDescriptors = 2;   // t1 = 砖面贴图，t2 = perlin 大尺度明暗
    tile_range.BaseShaderRegister = 1;
    tile_range.RegisterSpace = 0;
    tile_range.OffsetInDescriptorsFromTableStart = 0;
    params[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[2].DescriptorTable.NumDescriptorRanges = 1;
    params[2].DescriptorTable.pDescriptorRanges = &tile_range;
    params[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    // Param 3: Root SRV at t3 —— 实例槽位表（StructuredBuffer<uint>，只有顶点阶段用）
    params[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    params[3].Descriptor.ShaderRegister = 3;
    params[3].Descriptor.RegisterSpace = 0;
    params[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

    // Param 4: Root SRV at t4 —— 轨道色波的颜色表（StructuredBuffer<float4>）
    params[4].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    params[4].Descriptor.ShaderRegister = 4;
    params[4].Descriptor.RegisterSpace = 0;
    params[4].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

    // Param 5: b1 根常量 —— x = 色波周期（pulseLength）
    params[5].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[5].Constants.ShaderRegister = 1;
    params[5].Constants.RegisterSpace = 0;
    params[5].Constants.Num32BitValues = 4;
    // b1 原来只有 VS 用（色波查表的 pulseLen/slotBase）；ChangeTrack 的 trackTexture
    // 需要 PS 也能读到砖面贴图的重复尺度与宽高比，所以可见性放到 ALL。
    params[5].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    // Param 6: t5 —— 非 Standard 风格的砖面贴图 tex_floorTileNone（=原版 square，2×2 纯白）
    // SRC: scrFloor.cs:1613 `texture2D = style == Standard ? tex_floorTileDefault : tex_floorTileNone`
    // t3/t4 已被根 SRV（实例槽位表 / 色波色表）占用，所以单独开 t5 + 独立描述符表。
    D3D12_DESCRIPTOR_RANGE tilenone_range{};
    tilenone_range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    tilenone_range.NumDescriptors = 1;
    tilenone_range.BaseShaderRegister = 5;
    tilenone_range.RegisterSpace = 0;
    tilenone_range.OffsetInDescriptorsFromTableStart = 0;
    params[6].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[6].DescriptorTable.NumDescriptorRanges = 1;
    params[6].DescriptorTable.pDescriptorRanges = &tilenone_range;
    params[6].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_STATIC_SAMPLER_DESC tile_samp{};
    tile_samp.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    tile_samp.AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    tile_samp.AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    tile_samp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    tile_samp.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    tile_samp.MaxLOD = D3D12_FLOAT32_MAX;
    tile_samp.ShaderRegister = 0;
    tile_samp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_ROOT_SIGNATURE_DESC rsd{};
    rsd.NumParameters = 7;
    rsd.pParameters = params;
    rsd.NumStaticSamplers = 1;
    rsd.pStaticSamplers = &tile_samp;
    rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    ID3DBlob* sig_blob = nullptr;
    ID3DBlob* err_blob = nullptr;
    if (FAILED(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "RS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    HRESULT hr = device_->CreateRootSignature(0, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                              __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&root_sig_));
    sig_blob->Release();
    if (FAILED(hr)) return false;

    ID3DBlob* vs_blob = nullptr;
    ID3DBlob* ps_blob = nullptr;
    // 砖面 Standard 参数：把 SHADER_SRC 里的 #define STD_SHADOW_A / STD_SHEEN 替换成环境变量值
    // （HYPERORBIT_STD_SHADOW / HYPERORBIT_STD_SHEEN），未设置则用默认 0.45 / 0.0。
    std::string floor_src = SHADER_SRC;
    {
        auto subst = [&](const char* key, const char* env, const char* dflt) {
            const char* ev = EngineConfig::get().raw(env);
            char buf[64];
            std::snprintf(buf, sizeof buf, "#define %s %s", key, ev ? ev : dflt);
            char from[64];
            std::snprintf(from, sizeof from, "#define %s %s", key, dflt);
            size_t p = floor_src.find(from);
            if (p != std::string::npos) floor_src.replace(p, std::strlen(from), buf);
        };
        subst("STD_SHADOW_A", "HYPERORBIT_STD_SHADOW", "0.0");
        subst("STD_SHEEN", "HYPERORBIT_STD_SHEEN", "0.0");
    }
    if (FAILED(D3DCompile(floor_src.c_str(), floor_src.size(), nullptr, nullptr, nullptr, "VSMain", "vs_5_1", 0, 0, &vs_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "VS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    if (FAILED(D3DCompile(floor_src.c_str(), floor_src.size(), nullptr, nullptr, nullptr, "PSMain", "ps_5_1", 0, 0, &ps_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "PS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        vs_blob->Release();
        return false;
    }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_desc{};
    pso_desc.pRootSignature = root_sig_;
    pso_desc.VS = {vs_blob->GetBufferPointer(), vs_blob->GetBufferSize()};
    pso_desc.PS = {ps_blob->GetBufferPointer(), ps_blob->GetBufferSize()};
    pso_desc.BlendState.AlphaToCoverageEnable = FALSE;
    pso_desc.BlendState.IndependentBlendEnable = FALSE;
    pso_desc.BlendState.RenderTarget[0].BlendEnable = TRUE;
    pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
    pso_desc.BlendState.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
    pso_desc.BlendState.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
    pso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pso_desc.SampleMask = UINT_MAX;
    pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso_desc.RasterizerState.DepthClipEnable = TRUE;
    pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso_desc.NumRenderTargets = 1;
    pso_desc.RTVFormats[0] = scene_format_;   // 场景靶：原版 ARGBHalf
    pso_desc.SampleDesc.Count = 1;

    hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&pso_));
    vs_blob->Release();
    ps_blob->Release();
    if (FAILED(hr)) std::fprintf(stderr, "[Init] tile PSO failed hr=0x%08lX\n", static_cast<unsigned long>(hr));
    return SUCCEEDED(hr);
}

bool D3D12Renderer::create_post_pipeline() {
    // 四个 SRV：t0 = scene，t1 = Blur_Movie 低分辨率靶，t2 = Noise_TV_3 的噪点贴图，
    // t3 = VideoBloom 亮部靶（352×198）
    D3D12_DESCRIPTOR_RANGE ranges[6]{};
    ranges[0].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[0].NumDescriptors = 1;
    ranges[0].BaseShaderRegister = 0;      // t0 = scene
    ranges[0].RegisterSpace = 0;
    ranges[0].OffsetInDescriptorsFromTableStart = 0;
    ranges[1].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[1].NumDescriptors = 1;
    ranges[1].BaseShaderRegister = 1;      // t1 = Blur_Movie 低分辨率靶
    ranges[1].RegisterSpace = 0;
    ranges[1].OffsetInDescriptorsFromTableStart = HALF_SRV_SLOT;
    ranges[2].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[2].NumDescriptors = 1;
    ranges[2].BaseShaderRegister = 2;      // t2 = Noise_TV_3 噪点贴图
    ranges[2].RegisterSpace = 0;
    ranges[2].OffsetInDescriptorsFromTableStart = NOISE_SRV_SLOT;
    ranges[3].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[3].NumDescriptors = 1;
    ranges[3].BaseShaderRegister = 3;      // t3 = VideoBloom 亮部靶
    ranges[3].RegisterSpace = 0;
    ranges[3].OffsetInDescriptorsFromTableStart = BLOOM_SRV_SLOT;
    ranges[4].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[4].NumDescriptors = 1;
    ranges[4].BaseShaderRegister = 4;      // t4 = 背景装饰层（6.89）
    ranges[4].RegisterSpace = 0;
    ranges[4].OffsetInDescriptorsFromTableStart = BG_SRV_SLOT;
    ranges[5].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    ranges[5].NumDescriptors = 1;
    ranges[5].BaseShaderRegister = 5;      // t5 = 两段后处理的中间靶（6.176）
    ranges[5].RegisterSpace = 0;
    ranges[5].OffsetInDescriptorsFromTableStart = POST_SRV_SLOT;

    D3D12_ROOT_PARAMETER params[2]{};
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    params[0].Descriptor.ShaderRegister = 0;
    params[0].Descriptor.RegisterSpace = 0;
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable.NumDescriptorRanges = 6;
    params[1].DescriptorTable.pDescriptorRanges = ranges;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_STATIC_SAMPLER_DESC samp[2]{};
    samp[0].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    samp[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp[0].ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    samp[0].MaxLOD = D3D12_FLOAT32_MAX;
    samp[0].ShaderRegister = 0;
    samp[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
    // 噪点贴图要平铺（原版 Texture2D wrapMode = Repeat）
    samp[1] = samp[0];
    samp[1].AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp[1].AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp[1].AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp[1].ShaderRegister = 1;

    D3D12_ROOT_SIGNATURE_DESC rsd{};
    rsd.NumParameters = 2;
    rsd.pParameters = params;
    rsd.NumStaticSamplers = 2;
    rsd.pStaticSamplers = samp;
    rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    ID3DBlob* sig_blob = nullptr;
    ID3DBlob* err_blob = nullptr;
    if (FAILED(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "PostRS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    HRESULT hr = device_->CreateRootSignature(0, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                              __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&post_root_sig_));
    sig_blob->Release();
    if (FAILED(hr)) return false;

    ID3DBlob* vs_blob = nullptr;
    ID3DBlob* ps_blob = nullptr;
    if (FAILED(D3DCompile(POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), nullptr, nullptr, nullptr, "PostVS", "vs_5_1", 0, 0, &vs_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "PostVS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    if (FAILED(D3DCompile(POST_SHADER_SRC, std::strlen(POST_SHADER_SRC), nullptr, nullptr, nullptr, "PostPS", "ps_5_1", 0, 0, &ps_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "PostPS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        vs_blob->Release();
        return false;
    }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_desc{};
    pso_desc.pRootSignature = post_root_sig_;
    pso_desc.VS = {vs_blob->GetBufferPointer(), vs_blob->GetBufferSize()};
    pso_desc.PS = {ps_blob->GetBufferPointer(), ps_blob->GetBufferSize()};
    pso_desc.BlendState.RenderTarget[0].BlendEnable = FALSE;
    pso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pso_desc.SampleMask = UINT_MAX;
    pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso_desc.NumRenderTargets = 1;
    pso_desc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
    pso_desc.SampleDesc.Count = 1;

    hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&post_pso_));
    vs_blob->Release();
    ps_blob->Release();
    if (FAILED(hr)) return false;

    static_assert(sizeof(PostConstants) <= 512, "PostConstants exceeds 512-byte CBV slot");
    if (!post_cb_upload_) {
        D3D12_HEAP_PROPERTIES hp{};
        hp.Type = D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC rd{};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        rd.Width = static_cast<UINT64>(FRAME_COUNT) * 8 * 512;
        rd.Height = 1;
        rd.DepthOrArraySize = 1;
        rd.MipLevels = 1;
        rd.SampleDesc.Count = 1;
        rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                __uuidof(ID3D12Resource), reinterpret_cast<void**>(&post_cb_upload_)))) {
            return false;
        }
        D3D12_RANGE rr{0, 0};
        if (FAILED(post_cb_upload_->Map(0, &rr, reinterpret_cast<void**>(&post_cb_mapped_)))) {
            return false;
        }
    }
    return true;
}

bool D3D12Renderer::create_sprite_pipeline() {
    D3D12_DESCRIPTOR_RANGE range{};
    range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    range.NumDescriptors = 1;
    range.BaseShaderRegister = 0;

    D3D12_ROOT_PARAMETER params[2]{};
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[0].Constants.ShaderRegister = 0;
    params[0].Constants.Num32BitValues = sizeof(SpriteConstants) / 4;
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable.NumDescriptorRanges = 1;
    params[1].DescriptorTable.pDescriptorRanges = &range;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_STATIC_SAMPLER_DESC samp[2]{};
    const bool use_mip = is_deco_mip_on();
    samp[0].Filter = use_mip ? D3D12_FILTER_ANISOTROPIC : D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    samp[0].MaxAnisotropy = use_mip ? 4 : 1;
    samp[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp[0].ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    samp[0].MaxLOD = D3D12_FLOAT32_MAX;
    samp[0].ShaderRegister = 0;
    samp[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    samp[1] = samp[0];
    samp[1].Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
    samp[1].MaxAnisotropy = 1;
    samp[1].ShaderRegister = 1;

    const D3D_SHADER_MACRO spr_macros[] = {
        { "USE_HW_MIP", use_mip ? "1" : "0" },
        { nullptr, nullptr }
    };

    D3D12_ROOT_SIGNATURE_DESC rsd{};
    rsd.NumParameters = 2;
    rsd.pParameters = params;
    rsd.NumStaticSamplers = 2;
    rsd.pStaticSamplers = samp;
    rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    ID3DBlob* sig_blob = nullptr;
    ID3DBlob* err_blob = nullptr;
    if (FAILED(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "SpriteRS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    HRESULT hr = device_->CreateRootSignature(0, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                              __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&sprite_root_sig_));
    sig_blob->Release();
    if (FAILED(hr)) return false;

    ID3DBlob* vs_blob = nullptr;
    ID3DBlob* ps_blob = nullptr;
    if (FAILED(D3DCompile(SPRITE_SHADER_SRC, std::strlen(SPRITE_SHADER_SRC), nullptr, spr_macros, nullptr, "SpriteVS", "vs_5_1", 0, 0, &vs_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "SpriteVS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    if (FAILED(D3DCompile(SPRITE_SHADER_SRC, std::strlen(SPRITE_SHADER_SRC), nullptr, spr_macros, nullptr, "SpritePS", "ps_5_1", 0, 0, &ps_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "SpritePS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        vs_blob->Release();
        return false;
    }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_desc{};
    pso_desc.pRootSignature = sprite_root_sig_;
    pso_desc.VS = {vs_blob->GetBufferPointer(), vs_blob->GetBufferSize()};
    pso_desc.PS = {ps_blob->GetBufferPointer(), ps_blob->GetBufferSize()};
    pso_desc.BlendState.RenderTarget[0].BlendEnable = TRUE;
    pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
    pso_desc.BlendState.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
    pso_desc.BlendState.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
    pso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pso_desc.SampleMask = UINT_MAX;
    pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso_desc.NumRenderTargets = 1;
    pso_desc.RTVFormats[0] = scene_format_;   // 场景靶
    pso_desc.SampleDesc.Count = 1;

    hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_pso_alpha_));
    if (SUCCEEDED(hr)) {
        ID3DBlob* pps_blob = nullptr;
        if (SUCCEEDED(D3DCompile(SPRITE_SHADER_SRC, std::strlen(SPRITE_SHADER_SRC), nullptr, nullptr, nullptr, "SpritePSPoint", "ps_5_1", 0, 0, &pps_blob, &err_blob))) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_pt = pso_desc;
            pso_pt.PS = {pps_blob->GetBufferPointer(), pps_blob->GetBufferSize()};
            device_->CreateGraphicsPipelineState(&pso_pt, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_pso_alpha_point_));
            pps_blob->Release();
        } else if (err_blob) {
            err_blob->Release();
            err_blob = nullptr;
        }
    }
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_ONE;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_pso_add_));
    }
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_COLOR;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_pso_screen_));
    }
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_DEST_COLOR;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_pso_mul_));
    }
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_INV_DEST_COLOR;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_COLOR;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_pso_diff_));
    }

    // 可编程混合管线（Difference / Overlay / SoftLight：t0=贴图, t1=当前渲染靶读回拷贝）
    if (SUCCEEDED(hr)) {
        D3D12_DESCRIPTOR_RANGE b_range0{};
        b_range0.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        b_range0.NumDescriptors = 1;
        b_range0.BaseShaderRegister = 0;

        D3D12_DESCRIPTOR_RANGE b_range1{};
        b_range1.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        b_range1.NumDescriptors = 1;
        b_range1.BaseShaderRegister = 1;

        D3D12_DESCRIPTOR_RANGE b_range2{};
        b_range2.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        b_range2.NumDescriptors = 1;
        b_range2.BaseShaderRegister = 2;

        D3D12_ROOT_PARAMETER b_params[4]{};
        b_params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        b_params[0].Constants.ShaderRegister = 0;
        b_params[0].Constants.Num32BitValues = sizeof(SpriteConstants) / 4;
        b_params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

        b_params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        b_params[1].DescriptorTable.NumDescriptorRanges = 1;
        b_params[1].DescriptorTable.pDescriptorRanges = &b_range0;
        b_params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        b_params[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        b_params[2].DescriptorTable.NumDescriptorRanges = 1;
        b_params[2].DescriptorTable.pDescriptorRanges = &b_range1;
        b_params[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        b_params[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        b_params[3].DescriptorTable.NumDescriptorRanges = 1;
        b_params[3].DescriptorTable.pDescriptorRanges = &b_range2;
        b_params[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

        D3D12_ROOT_SIGNATURE_DESC brsd{};
        brsd.NumParameters = 4;
        brsd.pParameters = b_params;
        brsd.NumStaticSamplers = 1;
        brsd.pStaticSamplers = &samp[0];
        brsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

        ID3DBlob* bsig_blob = nullptr;
        ID3DBlob* berr_blob = nullptr;
        if (FAILED(D3D12SerializeRootSignature(&brsd, D3D_ROOT_SIGNATURE_VERSION_1, &bsig_blob, &berr_blob))) {
            if (berr_blob) { std::fprintf(stderr, "SpriteBlendRS error: %s\n", static_cast<const char*>(berr_blob->GetBufferPointer())); berr_blob->Release(); }
            hr = E_FAIL;
        } else {
            hr = device_->CreateRootSignature(0, bsig_blob->GetBufferPointer(), bsig_blob->GetBufferSize(),
                                              __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&sprite_blend_root_sig_));
            bsig_blob->Release();
        }
        ID3DBlob* bps_blob = nullptr;
        if (SUCCEEDED(hr)) {
            if (FAILED(D3DCompile(SPRITE_SHADER_SRC, std::strlen(SPRITE_SHADER_SRC), nullptr, spr_macros, nullptr, "SpriteBlendPS", "ps_5_1", 0, 0, &bps_blob, &berr_blob))) {
                if (berr_blob) { std::fprintf(stderr, "SpriteBlendPS error: %s\n", static_cast<const char*>(berr_blob->GetBufferPointer())); berr_blob->Release(); }
                hr = E_FAIL;
            }
        }
        if (SUCCEEDED(hr) && bps_blob) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC bpso_desc{};
            bpso_desc.pRootSignature = sprite_blend_root_sig_;
            bpso_desc.VS = {vs_blob->GetBufferPointer(), vs_blob->GetBufferSize()};
            bpso_desc.PS = {bps_blob->GetBufferPointer(), bps_blob->GetBufferSize()};
            bpso_desc.BlendState.RenderTarget[0].BlendEnable = TRUE;
            bpso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
            bpso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
            bpso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
            bpso_desc.BlendState.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
            bpso_desc.BlendState.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
            bpso_desc.BlendState.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
            bpso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
            bpso_desc.SampleMask = UINT_MAX;
            bpso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
            bpso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
            bpso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
            bpso_desc.NumRenderTargets = 1;
            bpso_desc.RTVFormats[0] = scene_format_;
            bpso_desc.SampleDesc.Count = 1;
            hr = device_->CreateGraphicsPipelineState(&bpso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_pso_blend_));
        }
        if (bps_blob) bps_blob->Release();

        ID3DBlob* mps_blob = nullptr;
        if (SUCCEEDED(hr)) {
            if (FAILED(D3DCompile(SPRITE_SHADER_SRC, std::strlen(SPRITE_SHADER_SRC), nullptr, spr_macros, nullptr, "SpriteMaskWritePS", "ps_5_1", 0, 0, &mps_blob, &berr_blob))) {
                if (berr_blob) { std::fprintf(stderr, "SpriteMaskWritePS error: %s\n", static_cast<const char*>(berr_blob->GetBufferPointer())); berr_blob->Release(); }
                hr = E_FAIL;
            }
        }
        if (SUCCEEDED(hr) && mps_blob) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC mpso_desc = pso_desc;
            mpso_desc.PS = {mps_blob->GetBufferPointer(), mps_blob->GetBufferSize()};
            mpso_desc.BlendState.RenderTarget[0].BlendEnable = FALSE;
            mpso_desc.RTVFormats[0] = DXGI_FORMAT_R8_UNORM;
            hr = device_->CreateGraphicsPipelineState(&mpso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_pso_mask_write_));
        }
        if (mps_blob) mps_blob->Release();
    }

    vs_blob->Release();
    ps_blob->Release();
    return SUCCEEDED(hr);
}

bool D3D12Renderer::create_hold_pipeline() {
    D3D12_DESCRIPTOR_RANGE range{};
    range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    range.NumDescriptors = 1;
    range.BaseShaderRegister = 0;

    D3D12_ROOT_PARAMETER params[2]{};
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[0].Constants.ShaderRegister = 0;
    params[0].Constants.Num32BitValues = sizeof(HoldConstants) / 4;
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable.NumDescriptorRanges = 1;
    params[1].DescriptorTable.pDescriptorRanges = &range;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_STATIC_SAMPLER_DESC samp{};
    samp.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    samp.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp.AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    samp.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    samp.MaxLOD = D3D12_FLOAT32_MAX;
    samp.ShaderRegister = 0;
    samp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_ROOT_SIGNATURE_DESC rsd{};
    rsd.NumParameters = 2;
    rsd.pParameters = params;
    rsd.NumStaticSamplers = 1;
    rsd.pStaticSamplers = &samp;
    rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;

    ID3DBlob* sig_blob = nullptr;
    ID3DBlob* err_blob = nullptr;
    if (FAILED(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "HoldRS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    HRESULT hr = device_->CreateRootSignature(0, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                              __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&hold_root_sig_));
    sig_blob->Release();
    if (FAILED(hr)) return false;

    ID3DBlob* vs_blob = nullptr;
    ID3DBlob* ps_blob = nullptr;
    if (FAILED(D3DCompile(HOLD_SHADER_SRC, std::strlen(HOLD_SHADER_SRC), nullptr, nullptr, nullptr, "HoldVS", "vs_5_1", 0, 0, &vs_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "HoldVS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    if (FAILED(D3DCompile(HOLD_SHADER_SRC, std::strlen(HOLD_SHADER_SRC), nullptr, nullptr, nullptr, "HoldPS", "ps_5_1", 0, 0, &ps_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "HoldPS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        vs_blob->Release();
        return false;
    }

    D3D12_INPUT_ELEMENT_DESC il[3]{};
    il[0] = {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0};
    il[1] = {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0};
    il[2] = {"COLOR", 0, DXGI_FORMAT_R32_FLOAT, 0, 16, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0};

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_desc{};
    pso_desc.pRootSignature = hold_root_sig_;
    pso_desc.VS = {vs_blob->GetBufferPointer(), vs_blob->GetBufferSize()};
    pso_desc.PS = {ps_blob->GetBufferPointer(), ps_blob->GetBufferSize()};
    pso_desc.InputLayout = {il, 3};
    pso_desc.BlendState.RenderTarget[0].BlendEnable = TRUE;
    pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
    pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
    pso_desc.BlendState.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
    pso_desc.BlendState.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
    pso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pso_desc.SampleMask = UINT_MAX;
    pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso_desc.NumRenderTargets = 1;
    pso_desc.RTVFormats[0] = scene_format_;
    pso_desc.SampleDesc.Count = 1;

    hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&hold_pso_));
    vs_blob->Release();
    ps_blob->Release();
    return SUCCEEDED(hr);
}

bool D3D12Renderer::ensure_hold_vb_capacity(size_t need_bytes) {
    if (need_bytes <= hold_vb_cap_ && hold_vb_upload_) return true;
    wait_for_gpu();
    if (hold_vb_upload_) {
        hold_vb_upload_->Unmap(0, nullptr);
        hold_vb_upload_->Release();
        hold_vb_upload_ = nullptr;
        hold_vb_mapped_ = nullptr;
    }
    size_t cap = std::max<size_t>(need_bytes, 256u * 1024u);
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = cap * FRAME_COUNT;
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
                                                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                __uuidof(ID3D12Resource), reinterpret_cast<void**>(&hold_vb_upload_)))) {
        hold_vb_cap_ = 0;
        return false;
    }
    D3D12_RANGE rr{0, 0};
    if (FAILED(hold_vb_upload_->Map(0, &rr, reinterpret_cast<void**>(&hold_vb_mapped_)))) {
        hold_vb_upload_->Release();
        hold_vb_upload_ = nullptr;
        hold_vb_cap_ = 0;
        return false;
    }
    hold_vb_cap_ = cap;
    return true;
}

// 精灵实例化管线：与 create_sprite_pipeline 同一套数学/混合/采样，只把逐精灵的量
// 挪到实例缓冲（t1）。调用方按“连续相同 (slot, blend)”切 run，一次 DrawInstanced 画完。
bool D3D12Renderer::create_sprite_inst_pipeline() {
    if (sprite_batch_off_) return true;
    D3D12_DESCRIPTOR_RANGE range{};
    range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
    range.NumDescriptors = 1;
    range.BaseShaderRegister = 0;

    D3D12_ROOT_PARAMETER params[3]{};
    params[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    params[0].Constants.ShaderRegister = 0;
    params[0].Constants.Num32BitValues = sizeof(SpriteInstCB) / 4;
    params[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    params[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
    params[1].DescriptorTable.NumDescriptorRanges = 1;
    params[1].DescriptorTable.pDescriptorRanges = &range;
    params[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    params[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    params[2].Descriptor.ShaderRegister = 1;
    params[2].Descriptor.RegisterSpace = 0;
    params[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

    D3D12_STATIC_SAMPLER_DESC samp{};
    const bool use_mip = is_deco_mip_on();
    samp.Filter = use_mip ? D3D12_FILTER_ANISOTROPIC : D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    samp.MaxAnisotropy = use_mip ? 4 : 1;
    samp.AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp.AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
    samp.ComparisonFunc = D3D12_COMPARISON_FUNC_NEVER;
    samp.MaxLOD = D3D12_FLOAT32_MAX;
    samp.ShaderRegister = 0;
    samp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    const D3D_SHADER_MACRO spr_macros[] = {
        { "USE_HW_MIP", use_mip ? "1" : "0" },
        { nullptr, nullptr }
    };

    D3D12_ROOT_SIGNATURE_DESC rsd{};
    rsd.NumParameters = 3;
    rsd.pParameters = params;
    rsd.NumStaticSamplers = 1;
    rsd.pStaticSamplers = &samp;
    rsd.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    ID3DBlob* sig_blob = nullptr;
    ID3DBlob* err_blob = nullptr;
    if (FAILED(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sig_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "SpriteInstRS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    HRESULT hr = device_->CreateRootSignature(0, sig_blob->GetBufferPointer(), sig_blob->GetBufferSize(),
                                              __uuidof(ID3D12RootSignature), reinterpret_cast<void**>(&sprite_i_root_sig_));
    sig_blob->Release();
    if (FAILED(hr)) return false;

    ID3DBlob* vs_blob = nullptr;
    ID3DBlob* ps_blob = nullptr;
    if (FAILED(D3DCompile(SPRITE_INST_SHADER_SRC, std::strlen(SPRITE_INST_SHADER_SRC), nullptr, spr_macros, nullptr, "SpriteVS", "vs_5_1", 0, 0, &vs_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "SpriteInstVS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        return false;
    }
    if (FAILED(D3DCompile(SPRITE_INST_SHADER_SRC, std::strlen(SPRITE_INST_SHADER_SRC), nullptr, spr_macros, nullptr, "SpritePS", "ps_5_1", 0, 0, &ps_blob, &err_blob))) {
        if (err_blob) { std::fprintf(stderr, "SpriteInstPS error: %s\n", static_cast<const char*>(err_blob->GetBufferPointer())); err_blob->Release(); }
        vs_blob->Release();
        return false;
    }

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_desc{};
    pso_desc.pRootSignature = sprite_i_root_sig_;
    pso_desc.VS = {vs_blob->GetBufferPointer(), vs_blob->GetBufferSize()};
    pso_desc.PS = {ps_blob->GetBufferPointer(), ps_blob->GetBufferSize()};
    pso_desc.BlendState.RenderTarget[0].BlendEnable = TRUE;
    pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
    pso_desc.BlendState.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
    pso_desc.BlendState.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
    pso_desc.BlendState.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
    pso_desc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pso_desc.SampleMask = UINT_MAX;
    pso_desc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pso_desc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pso_desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pso_desc.NumRenderTargets = 1;
    pso_desc.RTVFormats[0] = scene_format_;   // 场景靶
    pso_desc.SampleDesc.Count = 1;

    hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_i_pso_alpha_));
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_ONE;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_i_pso_add_));
    }
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_COLOR;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_i_pso_screen_));
    }
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_DEST_COLOR;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_i_pso_mul_));
    }
    if (SUCCEEDED(hr)) {
        pso_desc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_INV_DEST_COLOR;
        pso_desc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_INV_SRC_COLOR;
        pso_desc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
        hr = device_->CreateGraphicsPipelineState(&pso_desc, __uuidof(ID3D12PipelineState), reinterpret_cast<void**>(&sprite_i_pso_diff_));
    }
    vs_blob->Release();
    ps_blob->Release();
    sprite_i_ready_ = SUCCEEDED(hr);
    return sprite_i_ready_;
}

bool D3D12Renderer::ensure_sprite_inst_capacity(size_t need) {
    if (need <= sprite_i_cap_) return true;
    size_t cap = (need + 8191u) & ~static_cast<size_t>(8191u);
    if (sprite_i_upload_) {
        wait_for_gpu();
        sprite_i_upload_->Unmap(0, nullptr);
        sprite_i_upload_->Release();
        sprite_i_upload_ = nullptr;
        sprite_i_mapped_ = nullptr;
    }
    sprite_i_cap_ = cap;
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = static_cast<UINT64>(FRAME_COUNT) * cap * sizeof(SpriteInst);
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&sprite_i_upload_)))) {
        sprite_i_cap_ = 0;
        return false;
    }
    D3D12_RANGE read_range{0, 0};
    if (FAILED(sprite_i_upload_->Map(0, &read_range, reinterpret_cast<void**>(&sprite_i_mapped_)))) {
        sprite_i_cap_ = 0;
        return false;
    }
    return true;
}

static UINT get_deco_tex_cap() {
    static const UINT tex_cap = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_TEXCAP");
        long v = (s && *s) ? std::atol(s) : 4096;
        if (v < 64) v = 64;
        return static_cast<UINT>(v);
    }();
    return tex_cap;
}

static bool decode_png_wic(IWICImagingFactory* fac, const std::wstring& wpath, UINT tex_cap,
                           UINT& orig_w, UINT& orig_h, UINT& gpu_w, UINT& gpu_h,
                           std::vector<uint8_t>& out_pixels) {
    if (!fac) return false;
    IWICBitmapDecoder* dec = nullptr;
    if (FAILED(fac->CreateDecoderFromFilename(wpath.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &dec))) {
        return false;
    }
    IWICBitmapFrameDecode* frame = nullptr;
    if (FAILED(dec->GetFrame(0, &frame))) { dec->Release(); return false; }

    orig_w = 0; orig_h = 0;
    frame->GetSize(&orig_w, &orig_h);
    if (orig_w == 0 || orig_h == 0) { frame->Release(); dec->Release(); return false; }

    IWICBitmapSource* src = frame;
    src->AddRef();
    gpu_w = orig_w;
    gpu_h = orig_h;
    if (gpu_w > tex_cap || gpu_h > tex_cap) {
        double scale = static_cast<double>(tex_cap) / static_cast<double>(std::max(gpu_w, gpu_h));
        gpu_w = std::max<UINT>(1, static_cast<UINT>(gpu_w * scale));
        gpu_h = std::max<UINT>(1, static_cast<UINT>(gpu_h * scale));
        IWICBitmapScaler* scaler = nullptr;
        if (SUCCEEDED(fac->CreateBitmapScaler(&scaler)) &&
            SUCCEEDED(scaler->Initialize(src, gpu_w, gpu_h, WICBitmapInterpolationModeFant))) {
            src->Release();
            src = scaler;
        } else if (scaler) {
            scaler->Release();
        }
    }

    IWICFormatConverter* conv = nullptr;
    if (FAILED(fac->CreateFormatConverter(&conv)) ||
        FAILED(conv->Initialize(src, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0.0, WICBitmapPaletteTypeCustom))) {
        if (conv) conv->Release();
        src->Release(); frame->Release(); dec->Release();
        return false;
    }

    out_pixels.resize(static_cast<size_t>(gpu_w) * gpu_h * 4);
    if (FAILED(conv->CopyPixels(nullptr, gpu_w * 4, static_cast<UINT>(out_pixels.size()), out_pixels.data()))) {
        conv->Release(); src->Release(); frame->Release(); dec->Release();
        out_pixels.clear();
        return false;
    }
    conv->Release(); src->Release(); frame->Release(); dec->Release();
    return true;
}

bool D3D12Renderer::load_png_to_gpu(const std::wstring& wpath, UINT srv_slot, UINT frame_idx, GpuTexture& gt,
                                    bool gen_mips) {
    if (!wic_factory_) {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        IWICImagingFactory* fac = nullptr;
        if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac)))) {
            return false;
        }
        wic_factory_ = fac;
    }
    auto* fac = static_cast<IWICImagingFactory*>(wic_factory_);

    UINT orig_w = 0, orig_h = 0, gpu_w = 0, gpu_h = 0;
    std::vector<uint8_t> pixels;
    if (!decode_png_wic(fac, wpath, get_deco_tex_cap(), orig_w, orig_h, gpu_w, gpu_h, pixels)) {
        return false;
    }

    // 调试：HYPERORBIT_TEXDBG=1 打印每张贴图（含缩放后）的 alpha 统计，
    // 用来抓「调色板 PNG 的 tRNS 透明度没被 WIC 带进来」这类事故（以 light_flare_2.png 为例）。
    if (EngineConfig::get().raw("HYPERORBIT_TEXDBG")) {
        uint64_t asum = 0;
        size_t zero = 0;
        for (size_t i = 3; i < pixels.size(); i += 4) {
            const uint8_t a = pixels[i];
            asum += a;
            if (a < 8) ++zero;
        }
        const size_t np = static_cast<size_t>(gpu_w) * gpu_h;
        std::wstring base = wpath;
        const size_t sl = base.find_last_of(L"\\/");
        if (sl != std::wstring::npos) base = base.substr(sl + 1);
        std::fprintf(stderr, "[Tex] %ls %ux%u alpha mean=%.1f zero=%.3f\n",
                     base.c_str(), gpu_w, gpu_h,
                     np ? static_cast<double>(asum) / static_cast<double>(np) : 0.0,
                     np ? static_cast<double>(zero) / static_cast<double>(np) : 0.0);
    }

    // 台账 6.289：砖面贴图（2048² 裂纹）在 163 px 的砖上要缩到 1/125，需要 mip 链。
    // 原版 Unity Texture2D 默认开 mipmap + 三线性，所以它的大理石纹是"大块柔和"；
    // 我们只有 1 级 mip 时只能靠 PS 里 4 点盒式近似，缩到 1/125 等于没滤，出细密噪点。
    std::vector<std::vector<uint8_t>> mips;   // mips[k] = 第 k+1 级
    const bool do_mips = gen_mips && (std::max(gpu_w, gpu_h) >= 32);
    if (do_mips) {
        build_rgba_mips(pixels.data(), gpu_w, gpu_h, mips);
    }
    const UINT mip_count = static_cast<UINT>(1 + mips.size());

    D3D12_RESOURCE_DESC td{};
    td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    td.Width = gpu_w;
    td.Height = gpu_h;
    td.DepthOrArraySize = 1;
    td.MipLevels = static_cast<UINT16>(mip_count);
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;

    D3D12_HEAP_PROPERTIES hp_def{};
    hp_def.Type = D3D12_HEAP_TYPE_DEFAULT;
    if (FAILED(device_->CreateCommittedResource(&hp_def, D3D12_HEAP_FLAG_NONE, &td,
            D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&gt.res)))) {
        return false;
    }

    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp{};
    UINT num_rows = 0;
    UINT64 row_bytes = 0, total_bytes = 0;
    std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> frames;
    if (mip_count == 1) {
        device_->GetCopyableFootprints(&td, 0, 1, 0, &fp, &num_rows, &row_bytes, &total_bytes);
        frames.clear(); frames.push_back(fp);
    } else {
        std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> fps(mip_count);
        std::vector<UINT> nrows(mip_count);
        std::vector<UINT64> rbytes(mip_count);
        device_->GetCopyableFootprints(&td, 0, mip_count, 0, fps.data(), nrows.data(), rbytes.data(), &total_bytes);
        frames = fps;
        fp = fps[0];
    }

    D3D12_HEAP_PROPERTIES hp_up{};
    hp_up.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC ud{};
    ud.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    ud.Width = total_bytes;
    ud.Height = 1;
    ud.DepthOrArraySize = 1;
    ud.MipLevels = 1;
    ud.SampleDesc.Count = 1;
    ud.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    ID3D12Resource* up_buf = nullptr;
    if (FAILED(device_->CreateCommittedResource(&hp_up, D3D12_HEAP_FLAG_NONE, &ud,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&up_buf)))) {
        gt.res->Release(); gt.res = nullptr;
        return false;
    }

    uint8_t* mapped = nullptr;
    D3D12_RANGE rr{0, 0};
    if (SUCCEEDED(up_buf->Map(0, &rr, reinterpret_cast<void**>(&mapped)))) {
        for (UINT m = 0; m < mip_count; ++m) {
            const uint8_t* srcpix = (m == 0) ? pixels.data() : mips[m - 1].data();
            const UINT mw = frames[m].Footprint.Width, mh = frames[m].Footprint.Height;
            for (UINT y = 0; y < mh; ++y) {
                std::memcpy(mapped + frames[m].Offset + static_cast<size_t>(y) * frames[m].Footprint.RowPitch,
                            srcpix + static_cast<size_t>(y) * mw * 4, static_cast<size_t>(mw) * 4);
            }
        }
        up_buf->Unmap(0, nullptr);
    }

    for (UINT m = 0; m < mip_count; ++m) {
        D3D12_TEXTURE_COPY_LOCATION dst_loc{};
        dst_loc.pResource = gt.res;
        dst_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst_loc.SubresourceIndex = m;

        D3D12_TEXTURE_COPY_LOCATION src_loc{};
        src_loc.pResource = up_buf;
        src_loc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src_loc.PlacedFootprint = frames[m];
        cmd_->CopyTextureRegion(&dst_loc, 0, 0, 0, &src_loc, nullptr);
    }

    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = gt.res;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
    b.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    cmd_->ResourceBarrier(1, &b);

    upload_trash_[frame_idx].push_back(up_buf);

    gt.orig_w = orig_w;
    gt.orig_h = orig_h;
    gt.srv_slot = srv_slot;

    D3D12_CPU_DESCRIPTOR_HANDLE cpu_h = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    cpu_h.ptr += static_cast<SIZE_T>(gt.srv_slot) * srv_inc_;
    D3D12_SHADER_RESOURCE_VIEW_DESC srvd{};
    srvd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvd.Texture2D.MipLevels = static_cast<UINT>(mip_count);
    device_->CreateShaderResourceView(gt.res, &srvd, cpu_h);
    return true;
}

bool D3D12Renderer::upload_rgba_texture(const uint8_t* rgba, UINT w, UINT h, UINT srv_slot,
                                        UINT frame_idx, GpuTexture& gt,
                                        const std::vector<std::vector<uint8_t>>* mips) {
    const UINT mip_count = (mips && !mips->empty()) ? static_cast<UINT>(1 + mips->size()) : 1u;
    D3D12_RESOURCE_DESC td{};
    td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    td.Width = w;
    td.Height = h;
    td.DepthOrArraySize = 1;
    td.MipLevels = static_cast<UINT16>(mip_count);
    td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    td.SampleDesc.Count = 1;

    D3D12_HEAP_PROPERTIES hp_def{};
    hp_def.Type = D3D12_HEAP_TYPE_DEFAULT;
    if (FAILED(device_->CreateCommittedResource(&hp_def, D3D12_HEAP_FLAG_NONE, &td,
            D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&gt.res)))) {
        return false;
    }

    std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> fps(mip_count);
    std::vector<UINT> nrows(mip_count);
    std::vector<UINT64> rbytes(mip_count);
    UINT64 total_bytes = 0;
    device_->GetCopyableFootprints(&td, 0, mip_count, 0, fps.data(), nrows.data(), rbytes.data(), &total_bytes);

    D3D12_HEAP_PROPERTIES hp_up{};
    hp_up.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC ud{};
    ud.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    ud.Width = total_bytes;
    ud.Height = 1;
    ud.DepthOrArraySize = 1;
    ud.MipLevels = 1;
    ud.SampleDesc.Count = 1;
    ud.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    ID3D12Resource* up_buf = nullptr;
    if (FAILED(device_->CreateCommittedResource(&hp_up, D3D12_HEAP_FLAG_NONE, &ud,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&up_buf)))) {
        gt.res->Release(); gt.res = nullptr;
        return false;
    }

    uint8_t* mapped = nullptr;
    D3D12_RANGE rr{0, 0};
    if (SUCCEEDED(up_buf->Map(0, &rr, reinterpret_cast<void**>(&mapped)))) {
        for (UINT m = 0; m < mip_count; ++m) {
            const uint8_t* srcpix = (m == 0) ? rgba : (*mips)[m - 1].data();
            const UINT mw = fps[m].Footprint.Width, mh = fps[m].Footprint.Height;
            const size_t src_pitch = static_cast<size_t>(mw) * 4;
            for (UINT y = 0; y < mh; ++y) {
                uint8_t* dst = mapped + fps[m].Offset + static_cast<size_t>(y) * fps[m].Footprint.RowPitch;
                std::memcpy(dst, srcpix + static_cast<size_t>(y) * src_pitch, src_pitch);
            }
        }
        up_buf->Unmap(0, nullptr);
    }

    for (UINT m = 0; m < mip_count; ++m) {
        D3D12_TEXTURE_COPY_LOCATION dst_loc{};
        dst_loc.pResource = gt.res;
        dst_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst_loc.SubresourceIndex = m;
        D3D12_TEXTURE_COPY_LOCATION src_loc{};
        src_loc.pResource = up_buf;
        src_loc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src_loc.PlacedFootprint = fps[m];
        cmd_->CopyTextureRegion(&dst_loc, 0, 0, 0, &src_loc, nullptr);
    }

    D3D12_RESOURCE_BARRIER b{};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = gt.res;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
    b.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    cmd_->ResourceBarrier(1, &b);

    upload_trash_[frame_idx].push_back(up_buf);

    gt.orig_w = w;
    gt.orig_h = h;
    gt.srv_slot = srv_slot;

    D3D12_CPU_DESCRIPTOR_HANDLE cpu_h = srv_heap_->GetCPUDescriptorHandleForHeapStart();
    cpu_h.ptr += static_cast<SIZE_T>(srv_slot) * srv_inc_;
    D3D12_SHADER_RESOURCE_VIEW_DESC srvd{};
    srvd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    srvd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    srvd.Texture2D.MipLevels = mip_count;
    device_->CreateShaderResourceView(gt.res, &srvd, cpu_h);
    return true;
}

static std::wstring r_utf8_to_wide(const std::string& s) {
    if (s.empty()) return {};
    const int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (len <= 0) return {};
    std::wstring w(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), w.data(), len);
    return w;
}

// 用 GDI 把一行 UTF-16 文字光栅化成白色 + alpha 的 RGBA8 位图（真字体，带 CJK 字体链接）。// 按 (文字, 像素高) 缓存，缓存满后不再新建（避免无上限吃显存）。
int D3D12Renderer::ensure_text_texture(const std::string& utf8, int px, UINT frame_idx,
                                      UINT* out_w, UINT* out_h) {
    if (utf8.empty() || px < 5) return -1;
    px = std::clamp(px, 5, 320);
    // 命中率统计：EX4096 上本函数每帧被调上万次，原来每次线性扫 192 项比 wstring，
    // 实测 hud 段 popupTex 一项就吃 2.8ms。改成哈希索引，key 用 utf8 避免每次
    // 调 MultiByteToWideChar 分配 wstring。命中集合与返回的纹理完全一致（零像素）。
    // 热路径：每帧上万次，key 用 thread_local 缓冲复用，避免 std::string 分配与 to_string。
    uint64_t key = 14695981039346656037ULL;
    key ^= static_cast<uint64_t>(static_cast<uint32_t>(px));
    key *= 1099511628211ULL;
    key ^= static_cast<uint64_t>(utf8.size());
    key *= 1099511628211ULL;
    for (unsigned char ch : utf8) {
        key ^= ch;
        key *= 1099511628211ULL;
    }
    {
        auto hit = text_tex_idx_.find(key);
        if (hit != text_tex_idx_.end()) {
            const TextTex& it = text_textures_[static_cast<size_t>(hit->second)];
            if (out_w) *out_w = it.w;
            if (out_h) *out_h = it.h;
            return static_cast<int>(it.tex.srv_slot);
        }
    }
    if (text_textures_.size() >= MAX_TEXT_TEXTURES) return -1;
    const double t_tt0 = g_prof.on ? prof_now_ms() : 0.0;
    const std::wstring wtext = r_utf8_to_wide(utf8);
    if (wtext.empty()) return -1;

    if (!text_gdi_dc_) {
        HDC screen = GetDC(nullptr);
        text_gdi_dc_ = CreateCompatibleDC(screen);
        ReleaseDC(nullptr, screen);
        if (!text_gdi_dc_) return -1;
        SetBkMode(text_gdi_dc_, TRANSPARENT);
        SetTextColor(text_gdi_dc_, RGB(255, 255, 255));
        SetTextAlign(text_gdi_dc_, TA_LEFT | TA_TOP);
    }
    HDC dc = text_gdi_dc_;

    // 字体：优先微软雅黑（覆盖中英），失败回落 Arial（GDI 仍会做字体链接）
    HFONT font = nullptr;
    auto fit = text_gdi_fonts_.find(px);
    if (fit != text_gdi_fonts_.end()) {
        font = fit->second;
    } else {
        font = CreateFontW(-px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                           DEFAULT_PITCH | FF_DONTCARE, L"Microsoft YaHei UI");
        if (!font) font = CreateFontW(-px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                                      OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
                                      DEFAULT_PITCH | FF_DONTCARE, L"Arial");
        if (!font) return -1;
        text_gdi_fonts_[px] = font;
    }
    HGDIOBJ old_font = SelectObject(dc, font);

    SIZE sz{};
    GetTextExtentPoint32W(dc, wtext.c_str(), static_cast<int>(wtext.size()), &sz);
    const int tw = std::max(1, static_cast<int>(sz.cx) + 4);
    const int th = std::max(1, static_cast<int>(sz.cy) + 4);

    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = tw;
    bi.bmiHeader.biHeight = -th;          // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!bmp || !bits) {
        SelectObject(dc, old_font);
        return -1;
    }
    HGDIOBJ old_bmp = SelectObject(dc, bmp);
    std::memset(bits, 0, static_cast<size_t>(tw) * th * 4);
    TextOutW(dc, 2, 2, wtext.c_str(), static_cast<int>(wtext.size()));
    GdiFlush();

    // BGRA → RGBA，并把亮度折进 alpha（PS 用 SrcAlpha 混合，白字直接用 alpha 即可）
    text_rgba_scratch_.resize(static_cast<size_t>(tw) * th * 4);
    uint8_t* rgba = text_rgba_scratch_.data();
    const uint8_t* src = static_cast<const uint8_t*>(bits);
    for (int y = 0; y < th; ++y) {
        for (int x = 0; x < tw; ++x) {
            const size_t o = (static_cast<size_t>(y) * tw + x) * 4;
            const uint8_t b = src[o + 0], g = src[o + 1], r = src[o + 2];
            // 注意：GDI 往 32bpp DIB 里画字不会填 alpha 通道（恒为 0），
            // 所以用亮度当覆盖率（背景是纯黑，白字 + 抗锯齿灰度）
            const uint8_t lum = static_cast<uint8_t>((r * 77 + g * 151 + b * 28) >> 8);
            rgba[o + 0] = 255; rgba[o + 1] = 255; rgba[o + 2] = 255;
            rgba[o + 3] = lum;
        }
    }

    SelectObject(dc, old_bmp);
    DeleteObject(bmp);
    SelectObject(dc, old_font);

    TextTex tt;
    tt.text = wtext;
    tt.px = px;
    tt.w = static_cast<UINT>(tw);
    tt.h = static_cast<UINT>(th);
    const UINT slot = TEXT_SRV_SLOT + static_cast<UINT>(text_textures_.size());
    if (!upload_rgba_texture(rgba, tt.w, tt.h, slot, frame_idx, tt.tex)) return -1;
    text_textures_.push_back(std::move(tt));
    text_tex_idx_[key] = text_textures_.size() - 1;
    if (g_prof.on) {
        const double dt = prof_now_ms() - t_tt0;
        g_prof.text_tex_ms += dt;
        g_prof.text_tex_cnt++;
        if (dt > g_prof.text_tex_max) g_prof.text_tex_max = dt;
    }
    if (out_w) *out_w = text_textures_.back().w;
    if (out_h) *out_h = text_textures_.back().h;
    return static_cast<int>(slot);
}

void D3D12Renderer::ensure_builtin_sprites(UINT frame_idx) {
    if (builtin_sprites_loaded_) return;
    builtin_sprites_loaded_ = true;

    wchar_t exe_buf[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exe_buf, MAX_PATH);
    std::wstring exe_dir = exe_buf;
    size_t sl = exe_dir.find_last_of(L"\\/");
    if (sl != std::wstring::npos) exe_dir = exe_dir.substr(0, sl);

    std::wstring cands[3] = {
        exe_dir + L"\\..\\assets\\sprites",
        exe_dir + L"\\assets\\sprites",
        L"D:\\HyperOrbit\\assets\\sprites"
    };
    std::wstring sprite_dir;
    for (const auto& c : cands) {
        DWORD attr = GetFileAttributesW(c.c_str());
        if (attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY)) {
            sprite_dir = c;
            break;
        }
    }
    if (sprite_dir.empty()) return;

    const wchar_t* files[BS_COUNT] = {
        L"swirl_red.png",
        L"swirl_blue.png",
        L"swirl_outline.png",
        L"tile_rabbit_light_new0.png",
        L"tile_snail_light_new0.png",
        L"tile_multiplanet_three_more.png",
        L"tile_multiplanet_two.png",
        L"MoveCamera.png",
        L"Pause.png",
        L"planet_0.png",
        L"planet_disc.png",   // 自己生成的完美圆形行星（orb_fill.png 其实是圆角方块）
        L"white-ring.png",
        L"..\\textures\\tile_texture_2020_cracks_tiled_2048.png",   // BS_TILE_TEX = 原版 tex_floorTileDefault（_TileTex 白色大理石）
        L"..\\textures\\perlin.png",   // BS_PERLIN = 原版 perlin.png（砖面大尺度明暗）
        L"midspinWhite.png",
        L"..\\sprites\\bottomglow_E2.png",   // BS_GLOW = 原版砖块 topGlow/bottomGlow 的白色方形柔光
        L"..\\textures\\light_white.png",    // BS_GLOW_LW = light_white（128²、ppu50 ⇒ 2.56 砖）
        L"Checkpoint.png",
        L"Multitap.png",
        L"Hold.png",
        L"tile_unlit.png",
        L"outline_diamond.png",
        L"..\\textures\\square_white_2px.png",   // BS_TILE_CEMENT = 原版 tex_floorTileNone（2×2 纯白，非 Standard 的 _TileTex）
        L"planet_red_shaded.png",   // BS_PLANET_RED  ：第 0 帧 ×0.70（按原版实测拟合的着色）
        L"planet_blue_shaded.png",  // BS_PLANET_BLUE ：第 0 帧 ×0.70
        L"..\\textures\\glow.png", // BS_PLANET_GLOW：原版行星 glow（白心红晕）
        L"..\\textures\\tutorial_tile.png",          // BS_BG_SQUARE：原版 tutorial_tile（48×48 二值 alpha）
        L"..\\textures\\tutorial_triangle.png",      // BS_BG_TRIANGLE：原版 opt_tutorial_grayscale_f 三角形网格
        L"tiles_portal_cap_slight_glow.png",   // BS_PORTAL_CAP ：终点门圆盘
        L"tiles_portal_circle_new_outer.png",  // BS_PORTAL_GLOW：终点门光环（原版 portalGlow 用的就是这张）
        L"..\\textures\\holdTex.png",          // BS_HOLD_TEX：HoldShader 摆线丝带贴图
        L"tile_hold_arrowshort.png",           // BS_HOLD_ARROW_SHORT
        L"tile_hold_arrowlong.png",            // BS_HOLD_ARROW_LONG
        L"tile_hold_release_short.png",        // BS_HOLD_RELEASE_SHORT
        L"tile_hold_release_long.png"          // BS_HOLD_RELEASE_LONG
    };
    int loaded = 0;
    for (int i = 0; i < BS_COUNT; ++i) {
        builtin_sprites_[i].tried = true;
        // 只有砖面贴图（2048² 裂纹）需要 mip 链：原版 Unity 贴图默认 mipmap + 三线性。
        const bool want_mips = (i == static_cast<int>(BS_TILE_TEX));
        if (load_png_to_gpu(sprite_dir + L"\\" + files[i], 2u + static_cast<UINT>(i), frame_idx,
                            builtin_sprites_[i], want_mips)) {
            ++loaded;
        }
    }
    std::printf("[Assets] Loaded %d/%d original ADOFAI sprites\n", loaded, static_cast<int>(BS_COUNT));

    // CameraFilterPack_Noise_TV_3 的噪点贴图：原版 Resources.Load("CameraFilterPack_TV_Noise3")，
    // 256×256 RGBA，直接从 resources.assets 解出来的原图（temp\ov\sh\CameraFilterPack_TV_Noise3.png）
    {
        std::wstring cands2[3] = {
            exe_dir + L"\\..\\assets\\textures\\cfp_tv_noise3.png",
            exe_dir + L"\\assets\\textures\\cfp_tv_noise3.png",
            L"D:\\HyperOrbit_Doubao\\assets\\textures\\cfp_tv_noise3.png"
        };
        for (const auto& c : cands2) {
            if (load_png_to_gpu(c, NOISE_SRV_SLOT, frame_idx, noise_tex_)) {
                std::printf("[Assets] Noise_TV_3 texture loaded (%ux%u)\n", noise_tex_.orig_w, noise_tex_.orig_h);
                break;
            }
        }
    }
}

void D3D12Renderer::stop_deco_preloader() {
    {
        std::lock_guard<std::mutex> lk(deco_pre_.mu);
        deco_pre_.stop = true;
    }
    deco_pre_.cv_work.notify_all();
    deco_pre_.cv_sync.notify_all();
    for (auto& th : deco_pre_.workers) {
        if (th.joinable()) th.join();
    }
    deco_pre_.workers.clear();
    deco_pre_.items.clear();
    deco_pre_.high_q.clear();
    deco_pre_.low_q.clear();
    deco_pre_.ready_order.clear();
    deco_pre_.ready_head = 0;
    deco_pre_.ready_bytes = 0;
    deco_pre_.ready_count = 0;
}

void D3D12Renderer::deco_pre_worker() {
    const HRESULT hr_com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IWICImagingFactory* fac = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac)))) {
        if (SUCCEEDED(hr_com)) CoUninitialize();
        return;
    }
    const UINT tex_cap = get_deco_tex_cap();

    for (;;) {
        int32_t id = -1;
        std::string full_utf8;
        {
            std::unique_lock<std::mutex> lk(deco_pre_.mu);
            deco_pre_.cv_work.wait(lk, [&] {
                if (deco_pre_.stop) return true;
                if (!deco_pre_.high_q.empty()) return deco_pre_.ready_bytes < 512ULL * 1024 * 1024;
                if (!deco_pre_.low_q.empty()) return deco_pre_.ready_count < 24 && deco_pre_.ready_bytes < 160ULL * 1024 * 1024;
                return false;
            });
            if (deco_pre_.stop) break;
            while (!deco_pre_.high_q.empty()) {
                int32_t cand = deco_pre_.high_q.front();
                deco_pre_.high_q.pop_front();
                if (cand >= 0 && static_cast<size_t>(cand) < deco_pre_.items.size() &&
                    deco_pre_.items[cand].state == DecoDecodeState::Queued) {
                    id = cand;
                    break;
                }
            }
            if (id < 0) {
                while (!deco_pre_.low_q.empty()) {
                    int32_t cand = deco_pre_.low_q.front();
                    deco_pre_.low_q.pop_front();
                    if (cand >= 0 && static_cast<size_t>(cand) < deco_pre_.items.size() &&
                        deco_pre_.items[cand].state == DecoDecodeState::Queued) {
                        id = cand;
                        break;
                    }
                }
            }
            if (id < 0) continue;
            deco_pre_.items[id].state = DecoDecodeState::Decoding;
            full_utf8 = deco_pre_.chart_dir + "\\" + deco_pre_.image_names[id];
        }

        UINT orig_w = 0, orig_h = 0, gpu_w = 0, gpu_h = 0;
        std::vector<uint8_t> pixels;
        std::vector<std::vector<uint8_t>> mips;
        size_t total_bytes = 0;
        bool ok = false;
        int wlen = MultiByteToWideChar(CP_UTF8, 0, full_utf8.c_str(), -1, nullptr, 0);
        if (wlen > 0) {
            std::wstring wpath(static_cast<size_t>(wlen - 1), L'\0');
            MultiByteToWideChar(CP_UTF8, 0, full_utf8.c_str(), -1, wpath.data(), wlen);
            ok = decode_png_wic(fac, wpath, tex_cap, orig_w, orig_h, gpu_w, gpu_h, pixels);
            if (ok) {
                total_bytes = pixels.size();
                if (is_deco_mip_on() && std::max(gpu_w, gpu_h) >= 32) {
                    total_bytes += build_rgba_mips(pixels.data(), gpu_w, gpu_h, mips);
                }
            }
        }

        {
            std::lock_guard<std::mutex> lk(deco_pre_.mu);
            if (!deco_pre_.stop && ok) {
                DecodedImage& item = deco_pre_.items[id];
                item.orig_w = orig_w;
                item.orig_h = orig_h;
                item.gpu_w = gpu_w;
                item.gpu_h = gpu_h;
                item.rgba = std::move(pixels);
                item.mips = std::move(mips);
                item.total_bytes = total_bytes;
                item.state = DecoDecodeState::Ready;
                deco_pre_.ready_bytes += total_bytes;
                deco_pre_.ready_count += 1;
                deco_pre_.ready_order.push_back(id);
            } else if (!deco_pre_.stop) {
                deco_pre_.items[id].state = DecoDecodeState::Failed;
            }
        }
        deco_pre_.cv_sync.notify_all();
    }

    fac->Release();
    if (SUCCEEDED(hr_com)) CoUninitialize();
}

void D3D12Renderer::start_deco_preloader(const Chart& chart) {
    stop_deco_preloader();
    const size_t n = chart.image_names.size();
    if (n == 0) return;

    deco_pre_.stop = false;
    deco_pre_.chart_dir = chart.settings.chart_dir;
    deco_pre_.image_names = chart.image_names;
    deco_pre_.items.assign(n, DecodedImage{});

    std::vector<int32_t> first_floor(n, INT32_MAX);
    for (const auto& d : chart.decorations) {
        if (d.image_id >= 0 && static_cast<size_t>(d.image_id) < n) {
            first_floor[d.image_id] = std::min(first_floor[d.image_id], d.floor);
        }
    }
    std::vector<int32_t> order(n);
    for (size_t i = 0; i < n; ++i) order[i] = static_cast<int32_t>(i);
    std::stable_sort(order.begin(), order.end(), [&](int32_t a, int32_t b) {
        return first_floor[a] < first_floor[b];
    });

    for (int32_t id : order) {
        deco_pre_.items[id].state = DecoDecodeState::Queued;
        deco_pre_.low_q.push_back(id);
    }

    const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
    const unsigned nw = std::clamp<unsigned>(hw / 2, 2u, 4u);
    deco_pre_.workers.reserve(nw);
    for (unsigned i = 0; i < nw; ++i) {
        deco_pre_.workers.emplace_back([this] { deco_pre_worker(); });
    }
}

void D3D12Renderer::reset_chart_textures(const Chart& chart) {
    stop_deco_preloader();
    wait_for_gpu();
    for (auto& gt : deco_textures_) {
        if (gt.res) { gt.res->Release(); gt.res = nullptr; }
    }
    for (auto& gt : track_textures_) {
        if (gt.res) { gt.res->Release(); gt.res = nullptr; }
    }
    deco_textures_.assign(chart.image_names.size(), GpuTexture{});
    track_textures_.assign(chart.track_textures.size(), GpuTexture{});
    tex_chart_ = &chart;
    next_srv_slot_ = 2 + BS_COUNT;
    start_deco_preloader(chart);
}

bool D3D12Renderer::upload_decoded_deco(int32_t image_id, UINT frame_idx, UINT orig_w, UINT orig_h,
                                        UINT gpu_w, UINT gpu_h, const uint8_t* rgba,
                                        const std::vector<std::vector<uint8_t>>* mips, GpuTexture& gt) {
    (void)image_id;
    if (next_srv_slot_ >= 2 + BS_COUNT + MAX_DECO_TEXTURES) return false;
    const double t0 = g_prof.on ? prof_now_ms() : 0.0;
    const double tu0 = prof_now_ms();
    if (!upload_rgba_texture(rgba, gpu_w, gpu_h, next_srv_slot_, frame_idx, gt, mips)) {
        return false;
    }
    gt.orig_w = orig_w;
    gt.orig_h = orig_h;
    gt.tried = true;
    next_srv_slot_++;
    const double dt_up = prof_now_ms() - tu0;
    frame_deco_up_ms_ += dt_up;
    if (g_prof.on) {
        const double dt = prof_now_ms() - t0;
        g_prof.deco_tex_ms += dt;
        g_prof.deco_tex_cnt++;
        if (dt > g_prof.deco_tex_max) g_prof.deco_tex_max = dt;
    }
    return true;
}

void D3D12Renderer::pump_deco_uploads(const Chart& chart, UINT frame_idx, double budget_ms) {
    if (tex_chart_ != &chart) reset_chart_textures(chart);
    static const bool sync_tex_env = EngineConfig::get().raw("HYPERORBIT_SYNCTEX") != nullptr;
    if (sync_tex_ || capture_dst_ != nullptr || sync_tex_env || budget_ms <= 0.0) return;

    while (frame_deco_up_ms_ < budget_ms && next_srv_slot_ < 2 + BS_COUNT + MAX_DECO_TEXTURES - 32) {
        int32_t id = -1;
        UINT orig_w = 0, orig_h = 0, gpu_w = 0, gpu_h = 0;
        std::vector<uint8_t> rgba;
        std::vector<std::vector<uint8_t>> mips;
        {
            std::lock_guard<std::mutex> lk(deco_pre_.mu);
            while (deco_pre_.ready_head < deco_pre_.ready_order.size()) {
                int32_t cand = deco_pre_.ready_order[deco_pre_.ready_head++];
                if (cand >= 0 && static_cast<size_t>(cand) < deco_pre_.items.size() &&
                    deco_pre_.items[cand].state == DecoDecodeState::Ready &&
                    !deco_textures_[cand].res) {
                    DecodedImage& item = deco_pre_.items[cand];
                    id = cand;
                    orig_w = item.orig_w;
                    orig_h = item.orig_h;
                    gpu_w = item.gpu_w;
                    gpu_h = item.gpu_h;
                    rgba = std::move(item.rgba);
                    mips = std::move(item.mips);
                    deco_pre_.ready_bytes -= item.total_bytes;
                    item.total_bytes = 0;
                    deco_pre_.ready_count -= 1;
                    item.state = DecoDecodeState::Uploaded;
                    break;
                }
            }
        }
        if (id < 0) break;
        deco_pre_.cv_work.notify_all();
        upload_decoded_deco(id, frame_idx, orig_w, orig_h, gpu_w, gpu_h, rgba.data(),
                            mips.empty() ? nullptr : &mips, deco_textures_[id]);
    }
}

int D3D12Renderer::ensure_deco_texture(const Chart& chart, int32_t image_id, UINT frame_idx, int& budget) {
    if (image_id < 0 || static_cast<size_t>(image_id) >= chart.image_names.size()) return -1;
    if (tex_chart_ != &chart) reset_chart_textures(chart);

    GpuTexture& gt = deco_textures_[image_id];
    if (gt.res) return image_id;
    if (gt.tried) return -1;
    if (budget <= 0 || next_srv_slot_ >= 2 + BS_COUNT + MAX_DECO_TEXTURES) return -1;

    static const bool sync_tex_env = EngineConfig::get().raw("HYPERORBIT_SYNCTEX") != nullptr;
    const bool sync_mode = sync_tex_ || (capture_dst_ != nullptr) || sync_tex_env;

    std::unique_lock<std::mutex> lk(deco_pre_.mu);
    if (static_cast<size_t>(image_id) < deco_pre_.items.size()) {
        DecodedImage& item = deco_pre_.items[image_id];
        if (sync_mode && item.state == DecoDecodeState::Decoding) {
            deco_pre_.cv_sync.wait(lk, [&] {
                return deco_pre_.stop || item.state != DecoDecodeState::Decoding;
            });
        }
        if (item.state == DecoDecodeState::Ready) {
            if (!sync_mode && frame_deco_up_ms_ >= 4.0) return -1;
            UINT orig_w = item.orig_w, orig_h = item.orig_h, gpu_w = item.gpu_w, gpu_h = item.gpu_h;
            std::vector<uint8_t> rgba = std::move(item.rgba);
            std::vector<std::vector<uint8_t>> mips = std::move(item.mips);
            deco_pre_.ready_bytes -= item.total_bytes;
            item.total_bytes = 0;
            deco_pre_.ready_count -= 1;
            item.state = DecoDecodeState::Uploaded;
            lk.unlock();
            deco_pre_.cv_work.notify_all();
            budget--;
            return upload_decoded_deco(image_id, frame_idx, orig_w, orig_h, gpu_w, gpu_h, rgba.data(),
                                       mips.empty() ? nullptr : &mips, gt) ? image_id : -1;
        }
        if (item.state == DecoDecodeState::Failed) {
            gt.tried = true;
            return -1;
        }
        if (!sync_mode) {
            if ((item.state == DecoDecodeState::Idle || item.state == DecoDecodeState::Queued) && !item.prioritized) {
                item.prioritized = true;
                if (item.state == DecoDecodeState::Idle) item.state = DecoDecodeState::Queued;
                deco_pre_.high_q.push_back(image_id);
                deco_pre_.cv_work.notify_one();
            }
            return -1;
        }
        // sync_mode and Idle/Queued: decode synchronously on main thread
        item.state = DecoDecodeState::Decoding;
    }
    lk.unlock();

    gt.tried = true;
    budget--;
    const double t_dt0 = g_prof.on ? prof_now_ms() : 0.0;

    std::string full_utf8 = chart.settings.chart_dir + "\\" + chart.image_names[image_id];
    int wlen = MultiByteToWideChar(CP_UTF8, 0, full_utf8.c_str(), -1, nullptr, 0);
    if (wlen <= 0) return -1;
    std::wstring wpath(static_cast<size_t>(wlen - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, full_utf8.c_str(), -1, wpath.data(), wlen);

    const bool ok_load = load_png_to_gpu(wpath, next_srv_slot_, frame_idx, gt, is_deco_mip_on());
    {
        std::lock_guard<std::mutex> lk2(deco_pre_.mu);
        if (static_cast<size_t>(image_id) < deco_pre_.items.size()) {
            deco_pre_.items[image_id].state = ok_load ? DecoDecodeState::Uploaded : DecoDecodeState::Failed;
        }
    }
    deco_pre_.cv_sync.notify_all();
    if (g_prof.on) {
        const double dt = prof_now_ms() - t_dt0;
        g_prof.deco_tex_ms += dt;
        g_prof.deco_tex_cnt++;
        if (dt > g_prof.deco_tex_max) g_prof.deco_tex_max = dt;
    }
    if (!ok_load) {
        return -1;
    }
    next_srv_slot_++;
    return image_id;
}

// ChangeTrack 的 trackTexture：与 ensure_deco_texture 同一套槽位分配（都在 2+BS_COUNT
// 之后的动态区），路径相对谱面目录，首帧按需上传，之后常驻。
int D3D12Renderer::ensure_track_texture(const Chart& chart, int32_t tex_id, UINT frame_idx, int& budget) {
    if (tex_id <= 0 || static_cast<size_t>(tex_id) > chart.track_textures.size()) return -1;
    if (tex_chart_ != &chart) reset_chart_textures(chart);
    if (track_textures_.size() < chart.track_textures.size())
        track_textures_.resize(chart.track_textures.size());
    GpuTexture& gt = track_textures_[static_cast<size_t>(tex_id) - 1];
    if (gt.tried) return gt.res ? tex_id : -1;
    if (budget <= 0 || next_srv_slot_ >= 2 + BS_COUNT + MAX_DECO_TEXTURES) return -1;

    gt.tried = true;
    budget--;

    std::string full_utf8 = chart.settings.chart_dir + "\\" + chart.track_textures[static_cast<size_t>(tex_id) - 1];
    int wlen = MultiByteToWideChar(CP_UTF8, 0, full_utf8.c_str(), -1, nullptr, 0);
    if (wlen <= 0) return -1;
    std::wstring wpath(static_cast<size_t>(wlen - 1), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, full_utf8.c_str(), -1, wpath.data(), wlen);
    if (!load_png_to_gpu(wpath, next_srv_slot_, frame_idx, gt)) return -1;
    next_srv_slot_++;
    std::printf("[TrackTex] loaded %s (%ux%u)\n", chart.track_textures[static_cast<size_t>(tex_id) - 1].c_str(),
                gt.orig_w, gt.orig_h);
    return tex_id;
}

void D3D12Renderer::release_overview() {    bool any = false;
    for (UINT i = 0; i < OVERVIEW_LEVELS; ++i) if (overview_tex_[i]) any = true;
    if (any) {
        wait_for_gpu();
        for (UINT i = 0; i < OVERVIEW_LEVELS; ++i) {
            if (overview_tex_[i]) { overview_tex_[i]->Release(); overview_tex_[i] = nullptr; }
        }
    }
    overview_ready_ = false;
    overview_tried_ = false;
    overview_chart_ = nullptr;
}

// 把整张谱面的砖一次性烘焙成世界空间贴图：极端缩出时一条 draw 就能显示全谱，
// 不再受 16000 砖窗口和 65536 实例上限的约束。
void D3D12Renderer::ensure_overview(const Chart& chart) {
    overview_tried_ = true;
    overview_chart_ = &chart;
    if (!device_ || chart.tiles.empty() || chart.tile_blocks.empty()) return;

    double mnx = chart.bbox_minx, mny = chart.bbox_miny;
    double mxx = chart.bbox_maxx, mxy = chart.bbox_maxy;
    if (!(mxx > mnx) || !(mxy > mny)) return;

    const double cx = (mnx + mxx) * 0.5;
    const double cy = (mny + mxy) * 0.5;
    const double ext_x = (mxx - mnx) * 1.02;
    const double ext_y = (mxy - mny) * 1.02;
    if (!(ext_x > 0.0) || !(ext_y > 0.0)) return;

    // 按谱面真实宽高比分配纹理：正方形 4096² 对"宽 16721 × 高 1472"这种细长条谱面
    // 等于纵向只有几百个 texel，缩远看就是一块灰板。这里保持像素近似正方，
    // 用像素总量上限控制显存。
    const double area = ext_x * ext_y;
    double s = std::sqrt(static_cast<double>(OVERVIEW_MAX_PIXELS) / area);
    UINT resx = static_cast<UINT>(std::clamp<double>(ext_x * s, 64.0, static_cast<double>(OVERVIEW_MAX_DIM)));
    UINT resy = static_cast<UINT>(std::clamp<double>(ext_y * s, 64.0, static_cast<double>(OVERVIEW_MAX_DIM)));
    if (resx < 1) resx = 1;
    if (resy < 1) resy = 1;
    const UINT RESX = resx, RESY = resy;
    const double invx = static_cast<double>(RESX) / ext_x;
    const double invy = static_cast<double>(RESY) / ext_y;

    const size_t texels = static_cast<size_t>(RESX) * RESY;
    // acc: r,g,b 累加和 + 命中计数（16 位够用，饱和处理）。不能直接饱和到 255，
    // 否则密集谱面整片糊成纯白，看不出砖块颜色与疏密。
    std::vector<uint16_t> acc(texels * 4, 0);

    const size_t N = chart.tiles.size();
    const size_t sample_budget = texels * 3;
    size_t stride = (N > sample_budget) ? (N / sample_budget) : 1;
    if (stride < 1) stride = 1;

    const auto add16 = [](uint16_t v, uint32_t a) -> uint16_t {
        const uint32_t s = static_cast<uint32_t>(v) + a;
        return static_cast<uint16_t>(s > 65535u ? 65535u : s);
    };

    for (size_t i = 0; i < N; i += stride) {
        const Tile& t = chart.tiles[i];
        if (t.is_midspin) continue;
        if (t.scale <= 0.001f || t.opacity <= 0.02f) continue;
        float c[4];
        unpack_rgba(t.track_color, c);
        const double fx = (t.x - cx) * invx + RESX * 0.5;
        const double fy = (cy - t.y) * invy + RESY * 0.5;
        if (!(fx >= 0.0 && fy >= 0.0 && fx < static_cast<double>(RESX) && fy < static_cast<double>(RESY))) continue;
        uint16_t* d = &acc[(static_cast<size_t>(fy) * RESX + static_cast<size_t>(fx)) * 4];
        d[0] = add16(d[0], static_cast<uint32_t>(c[0] * 255.0f));
        d[1] = add16(d[1], static_cast<uint32_t>(c[1] * 255.0f));
        d[2] = add16(d[2], static_cast<uint32_t>(c[2] * 255.0f));
        d[3] = add16(d[3], 1u);
    }

    std::vector<uint32_t> px(texels, 0u);
    const double inv_stride = 1.0 / static_cast<double>(stride);
    const double dense_ref = 2.5;   // 每 texel 平均约 2.5 块砖即视为不透明（原来是 5，
                                    //   1 砖/texel 的稀疏段只剩 0.2 alpha，拉远后看不见）
    for (size_t p = 0; p < texels; ++p) {
        const uint16_t* d = &acc[p * 4];
        if (d[3] == 0) continue;
        const double invn = 1.0 / static_cast<double>(d[3]);
        const uint32_t r = static_cast<uint32_t>(std::min(255.0, d[0] * invn));
        const uint32_t g = static_cast<uint32_t>(std::min(255.0, d[1] * invn));
        const uint32_t b = static_cast<uint32_t>(std::min(255.0, d[2] * invn));
        const double dens = static_cast<double>(d[3]) * inv_stride;
        const uint32_t a = static_cast<uint32_t>(255.0 * std::min(1.0, dens / dense_ref));
        px[p] = r | (g << 8) | (b << 16) | (a << 24);
    }
    std::vector<uint16_t>().swap(acc);

    // 概览金字塔：0 档保留原始烘焙（最细），1/2 档逐级 2× 降采样（alpha 加权 2×2 盒式平均）。
    // 渲染时按“一个 texel 落在几个屏幕像素上”选档：离得越远选越粗，既不摩尔纹也不会糊成一团。
    UINT lvl_w[OVERVIEW_LEVELS] = {RESX, 0, 0};
    UINT lvl_h[OVERVIEW_LEVELS] = {RESY, 0, 0};
    std::vector<uint32_t> lvl_px[OVERVIEW_LEVELS];
    for (UINT l = 1; l < OVERVIEW_LEVELS; ++l) {
        const UINT pw = lvl_w[l - 1], ph = lvl_h[l - 1];
        const UINT w = pw > 1u ? pw / 2u : 1u, h = ph > 1u ? ph / 2u : 1u;
        const std::vector<uint32_t>& src = (l == 1u) ? px : lvl_px[l - 1];
        lvl_px[l].assign(static_cast<size_t>(w) * h, 0u);
        for (UINT y = 0; y < h; ++y) {
            for (UINT x = 0; x < w; ++x) {
                double sr = 0.0, sg = 0.0, sb = 0.0, sa = 0.0, amax = 0.0;
                for (UINT dy = 0; dy < 2u; ++dy) {
                    const UINT sy = std::min(ph - 1u, y * 2u + dy);
                    for (UINT dx = 0; dx < 2u; ++dx) {
                        const UINT sx = std::min(pw - 1u, x * 2u + dx);
                        const uint32_t v = src[static_cast<size_t>(sy) * pw + sx];
                        const double a = static_cast<double>((v >> 24) & 0xFFu) / 255.0;
                        sr += static_cast<double>(v & 0xFFu) * a;
                        sg += static_cast<double>((v >> 8) & 0xFFu) * a;
                        sb += static_cast<double>((v >> 16) & 0xFFu) * a;
                        sa += a;
                        if (a > amax) amax = a;
                    }
                }
                uint32_t o = 0u;
                if (sa > 1e-6) {
                    const uint32_t r = static_cast<uint32_t>(std::min(255.0, sr / sa));
                    const uint32_t g = static_cast<uint32_t>(std::min(255.0, sg / sa));
                    const uint32_t b = static_cast<uint32_t>(std::min(255.0, sb / sa));
                    // 2026-12-14：alpha 取 2×2 的 max 而不是平均。稀疏谱面一条砖线在烘焙里
                    // 只有 ~0.2 的 alpha，按面积平均每降一级再砍一半（0.2 → 0.1 → 0.05），
                    // 整谱一屏时那条线就彻底看不见了（EX4096 这种密集谱反而糊成一块灰板）。
                    // 取 max 相当于 alpha 膨胀，线在任意档位都保持可见，密集区不变。
                    const uint32_t a = static_cast<uint32_t>(std::min(255.0, amax * 255.0));
                    o = r | (g << 8) | (b << 16) | (a << 24);
                }
                lvl_px[l][static_cast<size_t>(y) * w + x] = o;
            }
        }
        lvl_w[l] = w;
        lvl_h[l] = h;
    }

    if (EngineConfig::get().raw("HYPERORBIT_DUMPOV")) {
        if (FILE* f = std::fopen("D:\\snap_ov\\bake.ppm", "wb")) {
            std::fprintf(f, "P6\n%u %u\n255\n", RESX, RESY);
            std::vector<uint8_t> rgb(static_cast<size_t>(RESX) * RESY * 3);
            for (size_t p = 0; p < static_cast<size_t>(RESX) * RESY; ++p) {
                const uint32_t v = px[p];
                // 预乘到黑底，便于观察密度
                const float a = ((v >> 24) & 0xFFu) / 255.0f;
                rgb[p * 3 + 0] = static_cast<uint8_t>(std::min(255.0f, ((v & 0xFFu) / 255.0f) * a * 255.0f));
                rgb[p * 3 + 1] = static_cast<uint8_t>(std::min(255.0f, (((v >> 8) & 0xFFu) / 255.0f) * a * 255.0f));
                rgb[p * 3 + 2] = static_cast<uint8_t>(std::min(255.0f, (((v >> 16) & 0xFFu) / 255.0f) * a * 255.0f));
            }
            std::fwrite(rgb.data(), 1, rgb.size(), f);
            std::fclose(f);
            std::fprintf(stderr, "[Overview] 已导出烘焙贴图 D:\\snap_ov\\bake.ppm\n");
        }
    }

    wait_for_gpu();
    const UINT fi = 0;
    allocators_[fi]->Reset();
    cmd_->Reset(allocators_[fi], pso_);

    std::vector<ID3D12Resource*> ups;
    for (UINT l = 0; l < OVERVIEW_LEVELS; ++l) {
        const UINT w = lvl_w[l], h = lvl_h[l];
        if (w == 0u || h == 0u) continue;
        const std::vector<uint32_t>& spx = (l == 0u) ? px : lvl_px[l];

        D3D12_RESOURCE_DESC td{};
        td.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        td.Width = w;
        td.Height = h;
        td.DepthOrArraySize = 1;
        td.MipLevels = 1;
        td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        td.SampleDesc.Count = 1;
        td.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;

        D3D12_HEAP_PROPERTIES def_hp{};
        def_hp.Type = D3D12_HEAP_TYPE_DEFAULT;
        if (overview_tex_[l]) { overview_tex_[l]->Release(); overview_tex_[l] = nullptr; }
        if (FAILED(device_->CreateCommittedResource(&def_hp, D3D12_HEAP_FLAG_NONE, &td,
                D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource),
                reinterpret_cast<void**>(&overview_tex_[l])))) {
            overview_tex_[l] = nullptr;
            continue;
        }

        const UINT src_pitch = w * 4u;
        const UINT row_pitch = (src_pitch + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u) & ~(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u);
        const UINT64 upload_size = static_cast<UINT64>(row_pitch) * h;

        D3D12_RESOURCE_DESC bd{};
        bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        bd.Width = upload_size;
        bd.Height = 1;
        bd.DepthOrArraySize = 1;
        bd.MipLevels = 1;
        bd.Format = DXGI_FORMAT_UNKNOWN;
        bd.SampleDesc.Count = 1;
        bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

        D3D12_HEAP_PROPERTIES up_hp{};
        up_hp.Type = D3D12_HEAP_TYPE_UPLOAD;
        ID3D12Resource* up_buf = nullptr;
        if (FAILED(device_->CreateCommittedResource(&up_hp, D3D12_HEAP_FLAG_NONE, &bd,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, __uuidof(ID3D12Resource),
                reinterpret_cast<void**>(&up_buf)))) {
            continue;
        }
        void* mapped = nullptr;
        if (FAILED(up_buf->Map(0, nullptr, &mapped))) { up_buf->Release(); continue; }
        for (UINT y = 0; y < h; ++y) {
            std::memcpy(static_cast<uint8_t*>(mapped) + static_cast<size_t>(y) * row_pitch,
                        reinterpret_cast<const uint8_t*>(spx.data()) + static_cast<size_t>(y) * src_pitch, src_pitch);
        }
        up_buf->Unmap(0, nullptr);

        D3D12_TEXTURE_COPY_LOCATION dst{};
        dst.pResource = overview_tex_[l];
        dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        dst.SubresourceIndex = 0;
        D3D12_TEXTURE_COPY_LOCATION src{};
        src.pResource = up_buf;
        src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src.PlacedFootprint.Offset = 0;
        src.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        src.PlacedFootprint.Footprint.Width = w;
        src.PlacedFootprint.Footprint.Height = h;
        src.PlacedFootprint.Footprint.Depth = 1;
        src.PlacedFootprint.Footprint.RowPitch = row_pitch;
        cmd_->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);

        D3D12_RESOURCE_BARRIER tb{};
        tb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        tb.Transition.pResource = overview_tex_[l];
        tb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        tb.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
        tb.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmd_->ResourceBarrier(1, &tb);

        D3D12_SHADER_RESOURCE_VIEW_DESC sd{};
        sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        sd.Texture2D.MipLevels = 1;
        D3D12_CPU_DESCRIPTOR_HANDLE hd = srv_heap_->GetCPUDescriptorHandleForHeapStart();
        hd.ptr += static_cast<SIZE_T>(OVERVIEW_SRV_SLOT + l) * srv_inc_;
        device_->CreateShaderResourceView(overview_tex_[l], &sd, hd);

        ups.push_back(up_buf);   // 命令列还没执行，上传缓冲要等 GPU 跑完才能放
    }
    cmd_->Close();
    ID3D12CommandList* lists[] = { cmd_ };
    queue_->ExecuteCommandLists(1, lists);
    wait_for_gpu();
    for (ID3D12Resource* u : ups) if (u) u->Release();
    std::vector<uint32_t>().swap(px);

    ov_cx_ = cx;
    ov_cy_ = cy;
    ov_half_w_ = ext_x * 0.5;
    ov_half_h_ = ext_y * 0.5;
    ov_resx_ = RESX;
    ov_resy_ = RESY;
    ov_l0_world_per_texel_ = ext_x / static_cast<double>(RESX);
    overview_ready_ = true;
    std::fprintf(stderr, "[Overview] 烘焙 %.0f x %.0f 世界单位 -> %ux%u + %ux%u + %ux%u (stride %zu)\n",
                 ext_x, ext_y, lvl_w[0], lvl_h[0], lvl_w[1], lvl_h[1],
                 OVERVIEW_LEVELS > 2 ? lvl_w[2] : 0u, OVERVIEW_LEVELS > 2 ? lvl_h[2] : 0u, stride);
}

// 远景 LOD：把"块"（2^8 砖）与"超块"（2^12 砖）的砖数/均色预先算好，供拉远时合并绘制。
// 只在需要时算一次（EX4096 是 6700 万砖，单趟约 0.3~0.6s，日志里报出来）。
void D3D12Renderer::ensure_block_avgs(const Chart& chart) {
    if (blk_avg_chart_ == &chart && blk_avg_n_ == chart.tiles.size()) return;
    const size_t N = chart.tiles.size();
    const size_t nb = (N + (size_t(1) << Chart::TILE_BLOCK_SHIFT) - 1) >> Chart::TILE_BLOCK_SHIFT;
    const size_t nb2 = (nb + (size_t(1) << Chart::TILE_BLOCK2_SHIFT) - 1) >> Chart::TILE_BLOCK2_SHIFT;
    std::vector<uint64_t> sr(nb, 0), sg(nb, 0), sb(nb, 0);
    blk_cnt_.assign(nb, 0);
    const double t0 = prof_now_ms();
    for (size_t i = 0; i < N; ++i) {
        const Tile& t = chart.tiles[i];
        if (t.is_midspin) continue;
        if (t.scale <= 0.001f || t.opacity <= 0.02f) continue;
        const size_t b = i >> Chart::TILE_BLOCK_SHIFT;
        const uint32_t c = t.track_color;   // 0xAABBGGRR（R 在低字节，与 unpack_rgba 同序）
        sr[b] += c & 255u;
        sg[b] += (c >> 8) & 255u;
        sb[b] += (c >> 16) & 255u;
        ++blk_cnt_[b];
    }
    blk_avg_.assign(nb, 0u);
    for (size_t b = 0; b < nb; ++b) {
        const uint32_t n = blk_cnt_[b];
        if (!n) continue;
        blk_avg_[b] = ((sr[b] / n) << 16) | (((sg[b] / n) & 255u) << 8) | ((sb[b] / n) & 255u);
    }
    // 中块：16 个块（= 4096 砖）合一个 quad —— 块数超预算时不再一步跳到超块（4096 块 = 104.9 万砖，
    // 大谱全谱只有几十个，退到那一级等于把整谱压成几个色块）。这里同样只累加已完成的那一趟。
    const size_t per16 = 16;
    const size_t nb16 = (nb + per16 - 1) / per16;
    blk16_cnt_.assign(nb16, 0);
    blk16_avg_.assign(nb16, 0u);
    blk16_box_.assign(nb16, Chart::TileBlock{0.0f, 0.0f, 0.0f, 0.0f});
    for (size_t m = 0; m < nb16; ++m) {
        uint64_t cr = 0, cg = 0, cb = 0, cn = 0;
        const size_t e = std::min(nb, (m + 1) * per16);
        float mnx = 1e30f, mny = 1e30f, mxx = -1e30f, mxy = -1e30f;
        for (size_t b = m * per16; b < e; ++b) {
            const uint64_t n = blk_cnt_[b];
            if (!n) continue;
            cr += sr[b]; cg += sg[b]; cb += sb[b]; cn += n;
            if (b >= chart.tile_blocks.size()) continue;
            const Chart::TileBlock& bb = chart.tile_blocks[b];
            mnx = std::min(mnx, bb.minx); mny = std::min(mny, bb.miny);
            mxx = std::max(mxx, bb.maxx); mxy = std::max(mxy, bb.maxy);
        }
        if (!cn) continue;
        blk16_cnt_[m] = static_cast<uint32_t>(cn);
        blk16_avg_[m] = static_cast<uint32_t>(((cr / cn) << 16) | (((cg / cn) & 255u) << 8) | ((cb / cn) & 255u));
        blk16_box_[m] = Chart::TileBlock{mnx, mny, mxx, mxy};
    }
    // 超块：16 个块的累加量直接相加（同一趟已完成，无需再扫砖）
    blk2_cnt_.assign(nb2, 0);
    blk2_avg_.assign(nb2, 0u);
    const size_t per2 = size_t(1) << Chart::TILE_BLOCK2_SHIFT;
    for (size_t b2 = 0; b2 < nb2; ++b2) {
        uint64_t cr = 0, cg = 0, cb = 0, cn = 0;
        const size_t e = std::min(nb, (b2 + 1) * per2);
        for (size_t b = b2 * per2; b < e; ++b) {
            const uint64_t n = blk_cnt_[b];
            if (!n) continue;
            cr += sr[b]; cg += sg[b]; cb += sb[b]; cn += n;
        }
        if (!cn) continue;
        blk2_cnt_[b2] = static_cast<uint32_t>(cn);
        blk2_avg_[b2] = static_cast<uint32_t>(((cr / cn) << 16) | (((cg / cn) & 255u) << 8) | ((cb / cn) & 255u));
    }
    blk_avg_chart_ = &chart;
    blk_avg_n_ = N;
    if (EngineConfig::get().raw("HYPERORBIT_LODDBG")) {
        uint64_t ar = 0, ag = 0, ab = 0; size_t m = 0;
        for (size_t b = 0; b < nb; b += 97) {
            if (!blk_cnt_[b]) continue;
            ar += (blk_avg_[b] >> 16) & 255u; ag += (blk_avg_[b] >> 8) & 255u; ab += blk_avg_[b] & 255u; ++m;
        }
        std::fprintf(stderr, "[LOD] 块均色抽样 %zu 块 R=%.1f G=%.1f B=%.1f；样本砖色 %06x %06x\n",
                     m, m ? double(ar) / m : 0.0, m ? double(ag) / m : 0.0, m ? double(ab) / m : 0.0,
                     N > 1000 ? chart.tiles[1000].track_color : 0u,
                     N > 200000000 ? 0u : (N > 50000000 ? chart.tiles[50000000].track_color : 0u));
    }
    if (EngineConfig::get().raw("HYPERORBIT_PROF") || EngineConfig::get().raw("HYPERORBIT_DBG")) {
        std::fprintf(stderr, "[LOD] 块均色缓存 n=%zu 块=%zu 超块=%zu 耗时 %.1f ms\n",
                     N, nb, nb2, prof_now_ms() - t0);
    }
}

bool D3D12Renderer::create_popup_upload_buffer() {
    if (const char* s = EngineConfig::get().raw("HYPERORBIT_POPUPS")) {
        long v = std::strtol(s, nullptr, 10);
        if (v > 0) popup_cap_ = static_cast<size_t>(v);
    }
    if (popup_cap_ < 1024) popup_cap_ = 1024;
    if (popup_cap_ > POPUP_MAX_HARD) popup_cap_ = POPUP_MAX_HARD;
    const UINT64 total_bytes = static_cast<UINT64>(FRAME_COUNT) * popup_cap_ * sizeof(InstanceData);
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;

    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = total_bytes;
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.Format = DXGI_FORMAT_UNKNOWN;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&popup_upload_)))) {
        return false;
    }

    D3D12_RANGE read_range{0, 0};
    return SUCCEEDED(popup_upload_->Map(0, &read_range, reinterpret_cast<void**>(&popup_mapped_)));
}

bool D3D12Renderer::create_instance_upload_buffer() {
    const UINT64 total_bytes = static_cast<UINT64>(FRAME_COUNT) * inst_cap_ * sizeof(InstanceData);
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;

    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = total_bytes;
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&inst_upload_)))) {
        return false;
    }

    D3D12_RANGE read_range{0, 0};
    return SUCCEEDED(inst_upload_->Map(0, &read_range, reinterpret_cast<void**>(&inst_mapped_)));
}

// 恒等槽位表：iid → iid。所有走旧上传堆（inst_upload_）的绘制都用它，
// 保证 "实例号 = 槽位号"，和加间接层之前完全等价。
bool D3D12Renderer::ensure_identity_slots(size_t cap) {
    if (ident_slots_ && ident_slots_cap_ >= cap) return true;
    if (ident_slots_) {
        ident_slots_->Unmap(0, nullptr);
        ident_slots_->Release();
        ident_slots_ = nullptr;
        ident_slots_mapped_ = nullptr;
    }
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = static_cast<UINT64>(cap) * sizeof(uint32_t);
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&ident_slots_)))) {
        return false;
    }
    D3D12_RANGE rr{0, 0};
    if (FAILED(ident_slots_->Map(0, &rr, reinterpret_cast<void**>(&ident_slots_mapped_)))) return false;
    for (size_t i = 0; i < cap; ++i) ident_slots_mapped_[i] = static_cast<uint32_t>(i);
    ident_slots_cap_ = cap;
    return true;
}

// 色波颜色表：每帧只有 pulseLength 个颜色（EX4096 = 50），CPU 算好直接映射进上传堆。
bool D3D12Renderer::ensure_color_lut(size_t entries) {
    const size_t need = entries * 2;   // [0,P) 主色 + [P,2P) 暗部色
    if (col_lut_up_ && col_lut_cap_ >= need) return true;
    if (col_lut_up_) {
        col_lut_up_->Unmap(0, nullptr);
        col_lut_up_->Release();
        col_lut_up_ = nullptr;
        col_lut_mapped_ = nullptr;
        col_lut_cap_ = 0;
    }
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = static_cast<UINT64>(FRAME_COUNT) * need * 4 * sizeof(float);
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&col_lut_up_)))) {
        return false;
    }
    D3D12_RANGE rr{0, 0};
    if (FAILED(col_lut_up_->Map(0, &rr, reinterpret_cast<void**>(&col_lut_mapped_)))) return false;
    col_lut_cap_ = need;
    return true;
}

// 紧凑剔除数组：槽位表那一步只判断"这块砖画不画"，不需要 Tile 的其它字段。
// Tile 是 72 字节，逐砖读等于一行 cache line 就为一块砖；紧凑数组是 16B(x,y) + 1B 标志，
// 视口里 36 万砖时内存流量从 26MB 掉到 6MB，而且是纯顺序流读。
// x/y 保持 double 原值，判定 (`|x-cam_x| > cull_hx`) 与旧路径逐位一致。
bool D3D12Renderer::ensure_compact_tiles(const Chart& chart) {
    const size_t n = chart.tiles.size();
    if (tc_compact_ptr_ == static_cast<const void*>(chart.tiles.data()) && tc_compact_n_ == n &&
        tc_cx_.size() == n) {
        return true;
    }
    tc_compact_ptr_ = nullptr;
    tc_compact_n_ = 0;
    tc_cx_.clear(); tc_cy_.clear(); tc_flags_.clear();
    if (n == 0) return false;
    const double t0 = prof_now_ms();
    try {
        tc_cx_.resize(n);
        tc_cy_.resize(n);
        tc_flags_.resize(n);
    } catch (...) {
        tc_cx_.clear(); tc_cy_.clear(); tc_flags_.clear();
        std::fprintf(stderr, "[TileCache] 紧凑剔除数组内存不足，退回逐砖读 Tile\n");
        return false;
    }
    const Tile* src = chart.tiles.data();
    double* cx = tc_cx_.data();
    double* cy = tc_cy_.data();
    uint8_t* fl = tc_flags_.data();
    run_parallel(6, [&](unsigned t) {
        g_par_worker = true;
        const size_t chunk = (n + 5) / 6;
        size_t lo = static_cast<size_t>(t) * chunk;
        size_t hi = std::min(n, lo + chunk);
        for (size_t i = lo; i < hi; ++i) {
            const Tile& s = src[i];
            cx[i] = s.x;
            cy[i] = s.y;
            uint8_t f = 0;
            if (s.is_midspin) f |= 1u;
            if (s.scale > 0.001f && s.opacity > 0.001f) f |= 2u;
            fl[i] = f;
        }
    });
    tc_compact_ptr_ = static_cast<const void*>(chart.tiles.data());
    tc_compact_n_ = n;
    if (!g_par_worker || true) {
        std::fprintf(stderr, "[TileCache] 紧凑剔除数组就绪：%zu 块，%.0f MB（%.1f ms）\n", n,
                     static_cast<double>(n * (2 * sizeof(double) + 1)) / (1024.0 * 1024.0),
                     prof_now_ms() - t0);
    }
    return true;
}

// 常驻砖实例缓存：4.29GB（6700 万砖 × 64B）直接落在显存里，砖下标就是槽位。
// 分配失败（显存不够 / 别的程序占着）就老老实实退回"每帧推一遍"的老路径。
bool D3D12Renderer::ensure_tile_cache(size_t n_tiles) {
    if (tile_cache_ready_ && tile_cache_n_ >= n_tiles) return true;
    release_tile_cache();
    if (n_tiles == 0) return false;

    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = static_cast<UINT64>(n_tiles) * sizeof(InstanceData);
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    const double mb = static_cast<double>(rd.Width) / (1024.0 * 1024.0);
    HRESULT hr = device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
        D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE, nullptr,
        __uuidof(ID3D12Resource), reinterpret_cast<void**>(&tile_cache_vram_));
    if (FAILED(hr)) {
        std::fprintf(stderr, "[TileCache] 显存分配失败（%.0f MB, hr=0x%08lX），退回每帧上传\n",
                     mb, static_cast<unsigned long>(hr));
        return false;
    }
    tile_cache_n_ = n_tiles;

    // 每帧槽位表：FRAME_COUNT 份切片，宽度按实例硬上限的一半起步够用，用时再扩
    {
        D3D12_HEAP_PROPERTIES hu{};
        hu.Type = D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC sd = rd;
        sd.Width = static_cast<UINT64>(FRAME_COUNT) * MAX_INSTANCES_HARD * sizeof(uint32_t);
        if (FAILED(device_->CreateCommittedResource(&hu, D3D12_HEAP_FLAG_NONE, &sd,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                __uuidof(ID3D12Resource), reinterpret_cast<void**>(&tile_slots_up_)))) {
            release_tile_cache();
            return false;
        }
        D3D12_RANGE rr{0, 0};
        if (FAILED(tile_slots_up_->Map(0, &rr, reinterpret_cast<void**>(&tile_slots_mapped_)))) {
            release_tile_cache();
            return false;
        }
        tile_slots_cap_ = MAX_INSTANCES_HARD;
    }

    // 新砖块暂存（每帧一份切片，一次最多 256 个 4096 砖的大块）
    // 必须按 FRAME_COUNT 切片：单块暂存区被 CPU 下一帧覆盖时，上一帧的 CopyBufferRegion
    // 可能还没被 GPU 执行，拷过去的就是被覆盖后的字节（实测偶发几行砖错色）。
    // 视口越大、砖越密，一屏要首次上传的块就越多（EX4096 极限视角 572 块），
    // 一帧补不完就分几帧补，补齐之前继续走旧路径（宁可慢几帧，不许画错）。
    {
        // 每帧上传量已被 HYPERORBIT_TC_UPBLK（默认 24 块）限死，暂存区跟着降到 96 块/帧，
        // 3 帧共 ~72MB（原来是 640 块/帧、481MB）。小一点的内存占用对帧率抖动也更友好。
        blk_stage_cap_ = 288;
        D3D12_HEAP_PROPERTIES hu{};
        hu.Type = D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC sd = rd;
        // 每片多留一整块，给"进度高亮"那两条 64 字节的重写当暂存
        sd.Width = static_cast<UINT64>(FRAME_COUNT) * (blk_stage_cap_ + 1) * 4096u * sizeof(InstanceData);
        if (FAILED(device_->CreateCommittedResource(&hu, D3D12_HEAP_FLAG_NONE, &sd,
                D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                __uuidof(ID3D12Resource), reinterpret_cast<void**>(&blk_stage_)))) {
            release_tile_cache();
            return false;
        }
        D3D12_RANGE rr{0, 0};
        if (FAILED(blk_stage_->Map(0, &rr, reinterpret_cast<void**>(&blk_stage_mapped_)))) {
            release_tile_cache();
            return false;
        }
    }

    // 索引缓冲：一条四顶点三角带，恒为 {0,1,2,3}，实例差别全在槽位表里
    if (!ensure_quad_ib()) {
        release_tile_cache();
        return false;
    }

    tile_cache_ready_ = true;
    std::fprintf(stderr, "[TileCache] 常驻砖实例缓存就绪：%zu 块，%.0f MB 显存\n", n_tiles, mb);
    return true;
}

// 四顶点三角带的索引缓冲（{0,1,2,3}）：所有走主管线的实例绘制都改成索引绘制，
// 实例本体由槽位表间接寻址，这样同一批实例可以被任意顺序的绘制序列复用。
bool D3D12Renderer::ensure_quad_ib() {
    if (quad_ib_) return true;
    D3D12_HEAP_PROPERTIES hu{};
    hu.Type = D3D12_HEAP_TYPE_UPLOAD;
    D3D12_RESOURCE_DESC sd{};
    sd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    sd.Width = 4 * sizeof(uint16_t);
    sd.Height = 1;
    sd.DepthOrArraySize = 1;
    sd.MipLevels = 1;
    sd.SampleDesc.Count = 1;
    sd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    if (FAILED(device_->CreateCommittedResource(&hu, D3D12_HEAP_FLAG_NONE, &sd,
            D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
            __uuidof(ID3D12Resource), reinterpret_cast<void**>(&quad_ib_)))) {
        return false;
    }
    void* p = nullptr;
    D3D12_RANGE rr{0, 0};
    if (FAILED(quad_ib_->Map(0, &rr, &p)) || !p) {
        quad_ib_->Release();
        quad_ib_ = nullptr;
        return false;
    }
    static const uint16_t idx4[4] = {0, 1, 2, 3};
    std::memcpy(p, idx4, sizeof(idx4));
    return true;
}

void D3D12Renderer::release_tile_cache() {
    tile_cache_ready_ = false;
    tile_cache_n_ = 0;
    if (tile_cache_vram_) { tile_cache_vram_->Release(); tile_cache_vram_ = nullptr; }
    if (tile_slots_up_) {
        tile_slots_up_->Unmap(0, nullptr);
        tile_slots_up_->Release();
        tile_slots_up_ = nullptr;
        tile_slots_mapped_ = nullptr;
    }
    tile_slots_cap_ = 0;
    if (blk_stage_) {
        blk_stage_->Unmap(0, nullptr);
        blk_stage_->Release();
        blk_stage_ = nullptr;
        blk_stage_mapped_ = nullptr;
    }
    blk_stage_cap_ = 0;
    // quad_ib_ 是通用管线资源（不属于砖缓存），由 shutdown 负责释放
    blk_up_.clear();
    blk_up_chart_ = 0;
    boost_slot_prev_ = -1;
}

// 视口里的砖比当前容量多时，按需翻倍扩容实例缓冲（只增不减，最多到硬上限）
bool D3D12Renderer::ensure_inst_capacity(size_t need) {    if (need <= inst_cap_) return true;
    // 一次扩到“够用”为止（按 4096 对齐），不再翻倍到两倍多，省内存也少一次重建
    size_t cap = (need + 4095u) & ~static_cast<size_t>(4095u);
    if (cap > MAX_INSTANCES_HARD) cap = MAX_INSTANCES_HARD;
    if (cap <= inst_cap_) return false;
    wait_for_gpu();
    if (inst_upload_) {
        inst_upload_->Unmap(0, nullptr);
        inst_upload_->Release();
        inst_upload_ = nullptr;
        inst_mapped_ = nullptr;
    }
    inst_cap_ = cap;
    if (!create_instance_upload_buffer()) {
        inst_cap_ = 0;
        return false;
    }
    instances_.reserve(inst_cap_ + 4096);
    // 恒等槽位表要跟着实例容量一起长（容量不够会被 GPU 读越界）
    if (!ident_slots_ || ident_slots_cap_ < inst_cap_) ensure_identity_slots(inst_cap_);
    std::fprintf(stderr, "[Instances] 实例缓冲扩容到 %zu（%.0f MB/帧）\n",
                 inst_cap_, static_cast<double>(inst_cap_ * sizeof(InstanceData)) / (1024.0 * 1024.0));
    return true;
}

bool D3D12Renderer::ensure_popup_capacity(size_t need) {
    if (need <= popup_cap_) return true;
    size_t cap = (need + 4095u) & ~static_cast<size_t>(4095u);
    if (cap > POPUP_MAX_HARD) cap = POPUP_MAX_HARD;
    if (cap <= popup_cap_) return false;
    wait_for_gpu();
    if (popup_upload_) {
        popup_upload_->Unmap(0, nullptr);
        popup_upload_->Release();
        popup_upload_ = nullptr;
        popup_mapped_ = nullptr;
    }
    popup_cap_ = cap;
    if (!create_popup_upload_buffer()) {
        popup_cap_ = 0;
        return false;
    }
    popup_instances_.reserve(popup_cap_ + 4096);
    std::fprintf(stderr, "[Popups] 弹字实例缓冲扩容到 %zu（%.0f MB/帧）\n",
                 popup_cap_, static_cast<double>(popup_cap_ * sizeof(InstanceData)) / (1024.0 * 1024.0));
    return true;
}

void D3D12Renderer::wait_for_gpu() {
    if (!queue_ || !fence_ || !fence_event_) return;
    const uint64_t fv = next_fence_++;
    queue_->Signal(fence_, fv);
    if (fence_->GetCompletedValue() < fv) {
        fence_->SetEventOnCompletion(fv, fence_event_);
        WaitForSingleObject(fence_event_, INFINITE);
    }
}

void D3D12Renderer::resize(int width, int height) {
    if (!swapchain_ || width <= 0 || height <= 0) return;
    wait_for_gpu();
    for (UINT i = 0; i < FRAME_COUNT; ++i) {
        if (backbuffers_[i]) { backbuffers_[i]->Release(); backbuffers_[i] = nullptr; }
        fence_values_[i] = 0;
    }
    if (scene_rt_) { scene_rt_->Release(); scene_rt_ = nullptr; }
    if (grab_rt_) { grab_rt_->Release(); grab_rt_ = nullptr; }
    if (mask_rt_) { mask_rt_->Release(); mask_rt_ = nullptr; }
    if (feedback_rt_) { feedback_rt_->Release(); feedback_rt_ = nullptr; feedback_valid_ = false; }
    if (readback_buf_) { readback_buf_->Release(); readback_buf_ = nullptr; readback_size_ = 0; }
    width_ = width;
    height_ = height;
    UINT flags = allow_tearing_ ? DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING : 0;
    swapchain_->ResizeBuffers(FRAME_COUNT, width_, height_, DXGI_FORMAT_R8G8B8A8_UNORM, flags);
    create_rtvs();
    create_scene_rt();
}

// ---------------------------------------------------------------------------
// 自动播放 = 「宏」（macro）语义
//   真宏的做法：每一帧把「本帧该按的键」按下去，按下时刻只能落在渲染帧的时刻上，
//   于是相对砖的精确时刻总有一个 [0, dt] 的迟到误差，帧率越低误差越大，判定自然掉档。
//   旧实现是 eval_autoplay(chart, t_ns) 按精确时间求状态，判定与帧无关 ⇒ 永远完美，和宏不符。
//   这里把「按下时刻」钉在帧时刻 hud.time_sec 上，误差 = 帧时刻 − 砖时刻（只会晚），再按窗口分档。
//
// 窗口（毫秒，T14 原版实测）：XPerfect ±17 / Perfect ±25 / Great ±30 / Good ±65，超出 = MISS，
// 可用 HYPERORBIT_JW="17,25,30,65" 覆盖。
// ---------------------------------------------------------------------------
struct JudgeWindows {
    double xp = 17.0, p = 25.0, g = 30.0, gd = 65.0;
};
static const JudgeWindows& judge_windows() {
    static const JudgeWindows w = [] {
        JudgeWindows r;
        const char* s = EngineConfig::get().raw("HYPERORBIT_JW");
        if (s && *s) {
            double v[4];
            if (std::sscanf(s, "%lf,%lf,%lf,%lf", &v[0], &v[1], &v[2], &v[3]) == 4 &&
                v[0] > 0.0 && v[1] >= v[0] && v[2] >= v[1] && v[3] >= v[2]) {
                r.xp = v[0]; r.p = v[1]; r.g = v[2]; r.gd = v[3];
            }
        }
        return r;
    }();
    return w;
}

// 返回 0..4；误差只会「晚」（按下只能发生在砖时刻之后的第一个渲染帧）
static uint8_t judge_grade_for(const Tile& tile, double frame_sec, double* dt_ms_out = nullptr) {
    const JudgeWindows& w = judge_windows();
    double dt_ms = (frame_sec - static_cast<double>(tile.t_ns) * 1e-9) * 1000.0;
    if (dt_ms < 0.0) dt_ms = 0.0;   // 提前按不算提前，钳到 0（档位仍是最高的那档）
    if (dt_ms_out) *dt_ms_out = dt_ms;
    if (dt_ms <= w.xp) return 0;
    if (dt_ms <= w.p) return 1;
    if (dt_ms <= w.g) return 2;
    if (dt_ms <= w.gd) return 3;
    return 4;
}

// 顶部 Timing Scale 下面那 9 个数字用的下标（原版 9 个 HitMargin：TooEarly … Perfect … TooLate）。
//   0 TooEarly / 1 VeryEarly / 2 Early / 3 SlightlyEarly / 4 Perfect /
//   5 SlightlyLate / 6 Late / 7 VeryLate / 8 TooLate
// 分界就是我们的判定窗口（xp/p/g/gd 毫秒），只是把「早/晚」拆开：
// 宏语义下按下时刻只能晚于砖时刻，所以早侧永远是 0 计数——这是语义本身，不是没算。
static int margin_index(double dt_ms) {
    const JudgeWindows& w = judge_windows();
    const bool late = (dt_ms >= 0.0);
    const double a = std::abs(dt_ms);
    int zone = 4;                                  // 0..4，4 = 超出 gd
    if (a <= w.xp) zone = 0;
    else if (a <= w.p) zone = 1;
    else if (a <= w.g) zone = 2;
    else if (a <= w.gd) zone = 3;
    if (zone == 0) return 4;
    return late ? (4 + zone) : (4 - zone);
}

void D3D12Renderer::render(const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, bool vsync, const HudStats& hud) {
    if (!swapchain_ || !cmd_) return;

    g_prof.init();
    const bool prof = g_prof.on;
    const double t_begin = prof ? prof_now_ms() : 0.0;
    frame_deco_up_ms_ = 0.0;

    // WC 写带宽线性度探针（诊断用，HYPERORBIT_WCBENCH=1）：向映射内存写 2/4/8/12/16 MB，
    // 分别测"纯常量填充"和"从普通内存 memcpy"。用来判断 parallelEmit 是不是撞在
    // 写 WC 的带宽地板上 —— 若是，耗时对字节数应近似线性；不线性则瓶颈在别处。
    if (EngineConfig::get().raw("HYPERORBIT_WCBENCH") && !wcb_bench_done_ && inst_mapped_ != nullptr) {
        wcb_bench_done_ = true;
        const size_t total_bytes =
            static_cast<size_t>(FRAME_COUNT) * inst_cap_ * sizeof(InstanceData);
        std::fprintf(stderr, "[WCB] mapped %.1f MB, %u threads\n",
                     total_bytes / 1048576.0, 6u);
        std::vector<float> srcbuf;
        for (size_t mb = 2; mb <= 16; mb += (mb < 8 ? 2 : 4)) {
            const size_t bytes = mb << 20;
            if (bytes > total_bytes) break;
            double best_a = 1e9, best_b = 1e9;
            for (int rep = 0; rep < 7; ++rep) {
                const double t0 = prof_now_ms();
                run_parallel(6, [&](unsigned t) {
                    float* p = reinterpret_cast<float*>(inst_mapped_) + (bytes / 4) * t / 6;
                    float* e = reinterpret_cast<float*>(inst_mapped_) + (bytes / 4) * (t + 1) / 6;
                    for (; p + 4 <= e; p += 4) {
                        p[0] = 1.0f; p[1] = 2.0f; p[2] = 3.0f; p[3] = 4.0f;
                    }
                });
                best_a = std::min(best_a, prof_now_ms() - t0);
            }
            srcbuf.assign(bytes / 4, 1.0f);
            for (int rep = 0; rep < 7; ++rep) {
                const double t0 = prof_now_ms();
                run_parallel(6, [&](unsigned t) {
                    const size_t a = bytes * t / 6, b = bytes * (t + 1) / 6;
                    std::memcpy(inst_mapped_ + a,
                                reinterpret_cast<const char*>(srcbuf.data()) + a, b - a);
                });
                best_b = std::min(best_b, prof_now_ms() - t0);
            }
            std::fprintf(stderr,
                         "[WCB] %2zuMB  fill %.3f ms (%.2f GB/s)  memcpy %.3f ms (%.2f GB/s)\n",
                         mb, best_a, bytes / best_a / 1e6, best_b, bytes / best_b / 1e6);
        }
    }

    UINT frame_idx = swapchain_->GetCurrentBackBufferIndex();
    if (fence_values_[frame_idx] != 0 && fence_->GetCompletedValue() < fence_values_[frame_idx]) {
        fence_->SetEventOnCompletion(fence_values_[frame_idx], fence_event_);
        WaitForSingleObject(fence_event_, INFINITE);
    }
    const double t_fence = prof ? prof_now_ms() : 0.0;

    // 全谱概览层：只在缩得很远（砖不足约 1.2px）时作为"底图"出现，
    // 逐砖绘制仍然保留（按缩放下调预算），所以永远不会出现"砖块突然消失"。
    if (overview_chart_ != nullptr && overview_chart_ != &chart) release_overview();
    {
        const double ov_eff_zoom = compute_eff_zoom(cam.zoom, user_zoom);
        const double ov_uhh = ortho_c_base() * (ov_eff_zoom / 100.0);
        const double ov_ppu = height_ / (2.0 * std::max(1e-9, ov_uhh));
        const double ov_extent = std::max(static_cast<double>(chart.bbox_maxx - chart.bbox_minx),
                                          static_cast<double>(chart.bbox_maxy - chart.bbox_miny));
        const double ov_size_px = ov_extent * ov_ppu;
        // 两件事都成立才铺概览底图：
        //   1) 视口里需要的砖数超过实例预算（否则逐砖就能画全，用不着底图）；
        //   2) 砖确实已经小于约 1.2px（再大时底图只会糊住真实砖块）。
        // 整谱已经缩到不足 0.9 屏时，即便砖数不多也铺（否则极缩出只剩一个小方块）。
        const bool chart_fits = ov_size_px <= 0.9 * static_cast<double>(std::max(width_, height_));
        double ov_need = 0.0;
        if (chart.tile_density > 0.0) {
            const double vis_w = static_cast<double>(width_) / ov_ppu;
            const double vis_h = static_cast<double>(height_) / ov_ppu;
            ov_need = vis_w * vis_h * chart.tile_density * 1.1;
        }
        // 手动拉远到超出"默认视角"时，概览层只是**亚像素时的底盘**：
        // 砖还看得见（≥1.2 px/格）时一律不铺 —— 概览图是按 bbox 烘焙的低分辨率位图，
        // 放大到 4 px/texel 以上就是一团带 bloom 的模糊色块（实测 Singularity 0.1× 整屏糊成橙色发光团）。
        // 远景逐砖/块级 LOD 现在都照画，不需要它来"顶缸"。
        const double ov_base_hh = ortho_c_base() * (compute_eff_zoom(cam.zoom, 1.0) / 100.0);
        const bool ov_clamped = ov_uhh > ov_base_hh * 1.001;
        const bool ov_over_budget = ov_need > static_cast<double>(inst_cap_ - 6144);
        const bool ov_subpixel = ov_ppu <= 1.2;   // 砖已经小于约 1.2 px
        // chart_fits：整谱本来就在一屏内，概览是"垫底装饰"，保持旧行为（零像素差基线依赖它）。
        // 手动拉远 / 砖超预算：只有到亚像素才铺概览，否则逐砖或块级 LOD 自己画得清楚。
        overview_wanted_ = (!chart.tiles.empty() &&
                            (chart_fits || (ov_subpixel && (ov_over_budget || ov_clamped))));
        ov_clamped_ = ov_clamped;
        ov_full_alpha_ = chart_fits || (ov_clamped && ov_ppu <= 0.35);
        {
            static int ov_last = -1;
            const int st = overview_wanted_ ? 1 : 0;
            if (st != ov_last) {
                std::fprintf(stderr, "[Overview] ppu=%.4f zoom=%.1f user_zoom=%.3f background=%d\n",
                             ov_ppu, cam.zoom, user_zoom, st);
                ov_last = st;
            }
        }
        if (overview_wanted_ && !overview_ready_ && !overview_tried_) ensure_overview(chart);
    }
    const bool overview_on = overview_ready_ && overview_wanted_;
    if (EngineConfig::get().raw("HYPERORBIT_DBG")) std::fprintf(stderr, "[Dbg] ov block done on=%d\n", overview_on ? 1 : 0);

    double t_seg_tiles = 0.0, t_seg_bodies = 0.0, t_seg_hud = 0.0;
    double t_reset = 0.0, t_prevfx = 0.0;
    for (ID3D12Resource* r : upload_trash_[frame_idx]) {
        if (r) r->Release();
    }
    upload_trash_[frame_idx].clear();

    allocators_[frame_idx]->Reset();
    cmd_->Reset(allocators_[frame_idx], pso_);
    // 拓扑也是持久状态：一帧两万多个精灵，逐个重设同一个 TRIANGLESTRIP 纯属浪费。
    // 只在真的换拓扑时下发（砖/精灵用 STRIP，两处圆头用 LIST），渲染结果逐位不变。
    D3D12_PRIMITIVE_TOPOLOGY cur_topo = D3D_PRIMITIVE_TOPOLOGY_UNDEFINED;
    auto set_topo = [&](D3D12_PRIMITIVE_TOPOLOGY t) { if (t != cur_topo) { cmd_->IASetPrimitiveTopology(t); cur_topo = t; } };
    // D3D12 的 PSO / 根签名是持久状态：同一段录制里重复设置同一 PSO 是纯 CPU 浪费。
    // EX4096 一帧两万多个精灵，这里只跳过“与当前状态相同”的重复设置（渲染结果逐像素不变）。
    ID3D12PipelineState* cur_pso = pso_;   // cmd_->Reset 已经带上了 pso_
    ID3D12RootSignature* cur_root = nullptr;
    auto set_pso = [&](ID3D12PipelineState* p) { if (p != cur_pso) { cmd_->SetPipelineState(p); cur_pso = p; } };
    auto set_root = [&](ID3D12RootSignature* r) { if (r != cur_root) { cmd_->SetGraphicsRootSignature(r); cur_root = r; } };
    t_reset = prof ? prof_now_ms() : 0.0;

    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    barrier.Transition.pResource = backbuffers_[frame_idx];
    barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_PRESENT;
    barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    cmd_->ResourceBarrier(1, &barrier);
    const double t_bar = prof ? prof_now_ms() : 0.0;

    D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    rtv.ptr += static_cast<SIZE_T>(frame_idx) * rtv_inc_;

    // Build instances
    instances_.clear();
    popup_instances_.clear();
    const double t_c1 = prof ? prof_now_ms() : 0.0;
    world_sprites_.clear();
    icon_draws_.clear();
    overlay_sprites_.clear();
    hold_verts_.clear();
    hold_draws_.clear();
    // 6.302：砖体发光（topGlow）延后到"所有砖都发射完之后"再入队。
    //   原版 topGlow.sortingOrder = 砖 + 10（scrFloor.cs:1775），砖与砖之间差 5（scrLevelMaker.cs:166
    //   `(100 + count - i) * 5`），所以发光盘压在**自己这块砖和后面那块砖之上**、
    //   而在行星/拖尾之下。以前我们是"垫在砖体之下"，砖面完全不变白，只有砖外一圈光晕。
    static std::vector<BuiltinSpriteDraw> g_lit_glow_draws;
    static std::mutex g_lit_glow_mu;
    g_lit_glow_draws.clear();
    // 默认背景（TutorialBackground）在 Pass 1 开头按 BGStaticCam(layer11) -> BGMovingCam(layer10)
    // 顺序直接绘制（见 Pass 1），不再塞进 icon_draws_。
    size_t trail_begin = 0;   // 拖尾实例起点（绘制时夹在事件图标与行星本体之间）
    // 砖块段：并行发射时砖块实例不进 instances_（省掉每帧 23MB 的串行拼接），
    // 只把各线程的段留在 par_buf_ 里，上传时按段直接拼进 GPU 上传缓冲。
    // tile_base = 砖块在实例流里的起点；tile_extra = 砖块实例总数（段数据占的槽位）。
    size_t tile_base = 0;
    size_t tile_extra = 0;
    size_t tile_parts_used = 0;   // par_buf_ 前多少段是本帧有效的砖块实例
    // 砖块段在 GPU 上传缓冲里的物理布局（并行发射时每段一条，段间可能有空洞）
    constexpr unsigned NT_MAX = 8;
    size_t tile_cnt[NT_MAX] = {};
    size_t tile_cum[NT_MAX + 1] = {};
    size_t tile_phys[NT_MAX] = {};
    size_t tile_phys_end = 0;
    bool tile_direct = false;
    // 砖块段在缓冲里实际占的槽位（直写时按最坏情况预留，可能比画出来的多）。
    // 后面追加图标/拖尾/行星时的容量判断必须按这个"物理占用"算，否则会写穿预留区。
    size_t tile_span = 0;
    // 常驻缓存路径（砖实例在主显存里、每帧只传槽位表）用的段布局
    size_t cache_slot_phys[NT_MAX] = {};
    size_t cache_slot_cnt[NT_MAX] = {};
    size_t cache_slot_end = 0;
    size_t cache_total = 0;
    // 砖块实例段的结束槽位（trackTexture 的 run 用它划界；没有自定义贴图时用不到）
    size_t tex_tiles_end = 0;
    bool tex_mode = false;
    unsigned cache_parts = 0;
    bool cache_used = false;
    std::vector<uint32_t> cache_pending;
    double t_scan = 0.0;          // 候选块收集耗时（PROF）
    double t_sort = 0.0;          // 候选块排序耗时（PROF）
    const double t_c2 = prof ? prof_now_ms() : 0.0;
    const double t_clears = prof ? prof_now_ms() : 0.0;
    (void)t_c1; (void)t_c2; (void)t_clears;

    double eff_zoom = compute_eff_zoom(cam.zoom, user_zoom);
    // SRC: scrCamera.cs:421 `orthographicSize = size * userSizeMultiplier * zoomSize`，
    // 其中 size 基值 5（scrCamera.cs:102 tosize=5f），ffxCameraPlus.cs:281 `targetZoom = zoom/100`。
    // 即原版半高 = 5 × (zoom/100)；此前这里的 5/1.5 是用来迁就 720p 对比的凑数，已用环境变量做 A/B。
    // 原版世界单位 vs 我方世界单位（6.232 实证）：
    //   原版 floor 4351→4352 世界步长 **1.5000**（tilewin.csv + ADOBase.controller.tileSize=1.500），
    //   我方 chart.tiles 同步长 **1.0000**；把 4351-4395 逐砖对拍：步长比精确 1.5000、
    //   逐步夹角差 0.00°、最优统一尺度拟合 s=1.5000 —— 即「我方 1 单位 = 1 砖 = 原版 2/3 单位」。
    //   所以投影要按 1/1.5 折算，否则整场（砖尺寸+砖间距+相机位移量）一起小 1.5 倍。
    //   注：ov_uhh 里的 (5.0/1.5) 早就是这个折算，只是主管线当年漏了。
    // 2026-12-12 6.232：原版 ortho 基值 5（6.156 直读实证），但原版 1 砖 = 1.5 世界单位，
    //   我方 1 砖 = 1 单位，故除 1.5。口径搬进 camera.h 的 ortho_c_base()，相机取景（整谱俯视）
    //   必须用同一个值，否则 fit 算出来的 user_zoom 与投影对不上。
    const double kOrthoC = ortho_c_base();
    double units_half_h = kOrthoC * (eff_zoom / 100.0);
    double aspect = static_cast<double>(width_) / static_cast<double>(std::max(1, height_));
    double units_half_w = units_half_h * aspect;
    double px_per_unit = height_ / (2.0 * units_half_h);
    double cull_r = std::hypot(units_half_w, units_half_h) + 2.5;
    if (const char* e = EngineConfig::get().raw("HYPERORBIT_TILEDUMP")) {
        static bool done = false;
        if (!done) {
            done = true;
            int a = 4300, b = 4380;
            std::sscanf(e, "%d,%d", &a, &b);
            for (int i = a; i <= b && i < static_cast<int>(chart.tiles.size()); ++i) {
                const Tile& T = chart.tiles[static_cast<size_t>(i)];
                std::fprintf(stderr, "[TileDump] %d %.6f %.6f\n", i, T.x, T.y);
            }
        }
    }
    if (EngineConfig::get().raw("HYPERORBIT_PPUDBG")) {
        double d01 = (chart.tiles.size() > 1) ? std::hypot(chart.tiles[1].x - chart.tiles[0].x, chart.tiles[1].y - chart.tiles[0].y) : 0.0;
        std::fprintf(stderr, "[Ppu] zoom=%.2f user=%.3f eff=%.2f kOrthoC=%.3f uhh=%.4f uhw=%.4f ppu=%.3f h=%d w=%d tile0=(%.4f,%.4f) tile1=(%.4f,%.4f) d01=%.4f\n",
                     cam.zoom, user_zoom, eff_zoom, kOrthoC, units_half_h, units_half_w, px_per_unit, height_, width_,
                     chart.tiles.empty() ? 0.0 : chart.tiles[0].x, chart.tiles.empty() ? 0.0 : chart.tiles[0].y,
                     chart.tiles.size() < 2 ? 0.0 : chart.tiles[1].x, chart.tiles.size() < 2 ? 0.0 : chart.tiles[1].y, d01);
    }

    // 实例间接层：主管线改成索引绘制 + 槽位表寻址，先保证这两个资源就绪。
    ensure_quad_ib();
    if (!ident_slots_ || ident_slots_cap_ < inst_cap_) ensure_identity_slots(inst_cap_);
    // 远景砖海（ppu<4）：尝试把整谱砖实例搬进显存，之后每帧只传槽位表。
    // 显存不够会自动退回"每帧推一遍"的老路，画面上完全等价。
    if (px_per_unit < 4.0 && EngineConfig::get().raw("HYPERORBIT_TCACHE_OFF") == nullptr) {
        const size_t nt_all = chart.tiles.size();
        if (nt_all > 0 && static_cast<double>(nt_all) * sizeof(InstanceData) <= 7.0 * 1024.0 * 1024.0 * 1024.0) {
            ensure_tile_cache(nt_all);
        }
    }
    // 逐砖绘制范围 = 默认视角（zoom=100%）的窗口矩形，用和 units_half_* 完全同一套
    // 口径（kOrthoC + eff_zoom，eff_zoom 里已经含 userSizeMultiplier 的分母）。
    // 之前这里各写各的：先硬编码 5.0/1.5，又只乘 cam.zoom 忘了除 user_zoom，
    // 结果剔除框恒比可视区小一圈（0.8×0.833），屏幕最外一圈砖被整圈剔掉——
    // EX4096 里就是砖带两端笔直的竖切边、画面上下各缺一条。现在：拉近时按当前视口裁，
    // 拉远到超过默认视角才按默认视角裁。
    const double base_half_h = kOrthoC * (std::max(100.0, eff_zoom) / 100.0);
    const double base_half_w = base_half_h * aspect;
    const double cull_hx = std::min(units_half_w, base_half_w) + 3.0;
    const double cull_hy = std::min(units_half_h, base_half_h) + 3.0;

    const size_t N = chart.tiles.size();
    // 原版 isCCW（= scnGame.cs L1116 `bool flag14 = false;` + L1143 Twirl 时 `flag14 = !flag14`，
    // L1272 `floor.isCCW = flag14`）：一个从头开始的奇偶位，每个 Twirl 事件翻一次。
    // 这里只存 Twirl 所在的下标（一个谱面也就几千个），查奇偶用二分：
    // EX4096 有 6709 万块砖，以前每帧都 assign(N)+扫一遍 N，光这一项就是 260~300 ms/帧。
    // 谱面换了才重建（按 数据指针 + 砖数 + 全谱包围盒 认谱，重开同一张谱不用重建）
    const uint64_t twirl_sig = static_cast<uint64_t>(reinterpret_cast<uintptr_t>(chart.tiles.data())) * 1000003ull
                             ^ (static_cast<uint64_t>(N) * 31ull)
                             ^ static_cast<uint64_t>(static_cast<int64_t>(chart.bbox_minx * 4096.0f))
                             ^ (static_cast<uint64_t>(static_cast<int64_t>(chart.bbox_maxy * 4096.0f)) << 17)
                             ^ (static_cast<uint64_t>(chart.decorations.size()) << 40);
    if (twirl_sig_ != twirl_sig || twirl_n_ != N) {
        twirl_idx_.clear();
        for (size_t i = 0; i < N; ++i) {
            if (chart.tiles[i].icon_flags & ICON_TWIRL) twirl_idx_.push_back(static_cast<uint32_t>(i));
        }
        twirl_chart_ = &chart;
        twirl_n_ = N;
        twirl_sig_ = twirl_sig;
    }
    size_t start = 0, end = 0;
    // 需要多少块砖才能铺满当前视口：视口面积 x 全谱砖密度。
    // 以前固定 16000 的索引窗口在密集谱面上只能铺半屏（截图里紫色方块在 x≈810 处被切断）。
    const double vis_area = 4.0 * units_half_w * units_half_h;
    const double need_f = vis_area * std::max(1.0, chart.tile_density) * 1.25;
    const size_t inst_budget = (inst_cap_ > 6144) ? (inst_cap_ - 6144) : inst_cap_;
    size_t window = static_cast<size_t>(std::min(need_f, static_cast<double>(inst_budget)));
    if (N > 0) {
        if (window < 2000) window = (std::min)(N, static_cast<size_t>(2000));
        window = (std::min)(window, N);
        const size_t behind = static_cast<size_t>(static_cast<double>(window) * 0.35);
        const size_t ahead  = window - behind;
        start = (ap.cur_tile > behind) ? (ap.cur_tile - behind) : 0;
        end = std::min(N, ap.cur_tile + ahead);
    }

    // 空间块索引是否可用（只跟谱面缓存有关）。可用时全谱都按块铺，
    // 不管有没有 MoveTrack/RecolorTrack 在跑：以前 VFX 一激活就退回“当前进度附近的线性窗口”，
    // 结果螺旋谱里那些空间上在视口内、索引上很远的圈整段消失（截图里缺一大块砖）。
    const size_t BLK_SZ = size_t(1) << Chart::TILE_BLOCK_SHIFT;
    const size_t BLK_SUB = size_t(1) << (Chart::TILE_BLOCK2_SHIFT - Chart::TILE_BLOCK_SHIFT);
    const size_t nblk = (N + BLK_SZ - 1) / BLK_SZ;
    const bool blocks_ok = N > 0 && chart.tile_blocks.size() == nblk &&
                           chart.tile_blocks2.size() == (nblk + BLK_SUB - 1) / BLK_SUB;

    double cam_x = cam.world_x + vfx_.shake_dx;
    double cam_y = cam.world_y + vfx_.shake_dy;
    t_prevfx = prof ? prof_now_ms() : 0.0;
    if (!builtin_sprites_loaded_) ensure_builtin_sprites(frame_idx);
    // 按块铺的时候视口里可能是谱面任意一段，VFX 事件就不能只收“进度窗口”里的，否则那些圈不会跟着动
    dispatch_cond_events(chart, static_cast<int64_t>(hud.time_sec * 1e9), vfx_);
    // SetInputEvent：按原版语义派发——inputEventFfx[state][target] 存"当前生效"的那条，
    // 键按下/抬起时依次处理 Any → Action1 → Confirm（本播放器只有空格一个键），
    // 每条事件里的 targetEventTag 可以是空格分隔的多个 tag。
    for (int st = 0; st < 2; ++st) {
        if (pending_input_[st] <= 0) continue;
        pending_input_[st] = 0;
        if (chart.input_events.empty()) continue;
        const int64_t now_ns = static_cast<int64_t>(hud.time_sec * 1e9);
        static const int kTargets[3] = {0, 1, 3};   // Any, Action1, Confirm
        std::string fired;
        for (int ti = 0; ti < 3; ++ti) {
            const InputEv* latest = nullptr;
            for (const auto& ie : chart.input_events) {
                if (ie.t_ns > now_ns) break;
                if (ie.state == st && ie.target == kTargets[ti]) latest = &ie;
            }
            if (!latest || latest->tag.empty()) continue;
            size_t p = 0;
            while (p <= latest->tag.size()) {
                size_t sp = latest->tag.find(' ', p);
                if (sp == std::string::npos) sp = latest->tag.size();
                if (sp > p) {
                    const std::string one = latest->tag.substr(p, sp - p);
                    if (fired.find(one) == std::string::npos) {   // 同帧多 target 命中同一 tag 只触发一次
                        trigger_tag(chart, one, now_ns, vfx_);
                        fired += one;
                        fired += '\x1f';
                    }
                }
                if (sp == latest->tag.size()) break;
                p = sp + 1;
            }
        }
    }
    const double orb_rad = ap.orbit_deg * (PI / 180.0);
    const double orb_x = ap.pivot_x + static_cast<double>(vfx_.orbit_radius) * std::cos(orb_rad);
    const double orb_y = ap.pivot_y + static_cast<double>(vfx_.orbit_radius) * std::sin(orb_rad);
    const double rx_p = (ap.pivot_parity == 0) ? ap.pivot_x : orb_x;
    const double ry_p = (ap.pivot_parity == 0) ? ap.pivot_y : orb_y;
    const double bx_p = (ap.pivot_parity == 0) ? orb_x : ap.pivot_x;
    const double by_p = (ap.pivot_parity == 0) ? orb_y : ap.pivot_y;
    eval_vfx(chart, static_cast<int64_t>(hud.time_sec * 1e9),
             blocks_ok ? size_t(0) : start, blocks_ok ? N : end, cam_x, cam_y,
             units_half_w, units_half_h, vfx_, rx_p, ry_p, bx_p, by_p);
    // 调试隔离开关（只影响显式开启的环境变量，默认路径不变）：
    //   HYPERORBIT_NOHOM=1     关掉 HallOfMirrors 反馈
    //   HYPERORBIT_NOBLOOM=1   关掉 Bloom
    //   HYPERORBIT_NOFILTER=1  关掉所有滤镜 + ScreenTile
    // 用来逐层定位画面差异（与原版录屏对比时很有用）
    if (EngineConfig::get().raw("HYPERORBIT_DECODBG")) {
        float maxsz = 0.0f, suma = 0.0f;
        for (const auto& p : vfx_.particles) { maxsz = std::max(maxsz, p.size); suma += p.a; }
        std::fprintf(stderr, "[Vfx] particles=%zu maxsize=%.2f suma=%.1f texts=%zu moves=%zu recolors=%zu segs=%zu\n",
                     vfx_.particles.size(), maxsz, suma, vfx_.text_items.size(),
                     vfx_.active_moves.size(), vfx_.active_recolors.size(), chart.color_segs.size());
        std::fprintf(stderr, "[Bg] t=%.3f color=%.3f,%.3f,%.3f,%.3f flash=%.3f,%.3f,%.3f,%.3f fgflash=%.3f,%.3f,%.3f,%.3f bloom=%.1f thr=%.2f tint=%.2f,%.2f,%.2f\n",
                     hud.time_sec,
                     vfx_.bg_color[0], vfx_.bg_color[1], vfx_.bg_color[2], vfx_.bg_color[3],
                     vfx_.bg_flash[0], vfx_.bg_flash[1], vfx_.bg_flash[2], vfx_.bg_flash[3],
                     vfx_.fg_flash[0], vfx_.fg_flash[1], vfx_.fg_flash[2], vfx_.fg_flash[3],
                     vfx_.bloom_intensity, vfx_.bloom_threshold,
                     vfx_.bloom_color[0], vfx_.bloom_color[1], vfx_.bloom_color[2]);
        std::fprintf(stderr, "[Post] gray=%.2f sepia=%.2f grain=%.2f fisheye=%.2f wave=%.2f blur=%.2f contrast=%.2f post=%.2f vhs=%.2f vign=%.2f wsh=%.2f wsv_on=%d wsv_size=%.2f aber=%.2f tile=%.3f,%.3f scroll=%.3f,%.3f px=%.2f hue=%.2f\n",
                     vfx_.filter_val[static_cast<size_t>(FilterType::Grayscale)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::Sepia)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::Grain)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::Fisheye)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::Waves)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::Blur)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::Contrast)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::Posterize)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::VHS)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::Vignette)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::WideScreenH)],
                     vfx_.ws_v_on ? 1 : 0, static_cast<double>(vfx_.ws_v_size),
                     vfx_.filter_val[static_cast<size_t>(FilterType::Aberration)],
                     vfx_.screen_tile_x, vfx_.screen_tile_y, vfx_.scroll_x, vfx_.scroll_y,
                     vfx_.filter_val[static_cast<size_t>(FilterType::Pixelate)],
                     vfx_.filter_val[static_cast<size_t>(FilterType::HueRotate)]);
        std::fprintf(stderr, "[Arcade] on=%d d=%.3f t0=%.3f t=%.3f | brt=%d tw=%u th=%u int=%.2f thr=%.3f\n",
                     vfx_.arcade_on ? 1 : 0, static_cast<double>(vfx_.arcade_d),
                     static_cast<double>(vfx_.arcade_t0_ns) / 1e9,
                     static_cast<double>(vfx_.arcade_time),
                     (bloom_rt_ != nullptr && !EngineConfig::get().raw("HYPERORBIT_NOBLOOMRT")) ? 1 : 0,
                     bloom_tw_, bloom_th_,
                     static_cast<double>(vfx_.bloom_intensity), static_cast<double>(vfx_.bloom_threshold));
        std::fprintf(stderr, "[Glow] color_on=%d amt=%.0f thr=%.0f prec=%.0f int=%.0f | plain_on=%d amt=%.0f thr=%.0f int=%.0f\n",
                     vfx_.glow_color_on ? 1 : 0, vfx_.glow_color_amount, vfx_.glow_color_thr,
                     vfx_.glow_color_prec, vfx_.glow_color_int,
                     vfx_.glow_on ? 1 : 0, vfx_.glow_amount, vfx_.glow_thr, vfx_.glow_int);
        for (const auto& ti : vfx_.text_items) {
            std::fprintf(stderr, "[Txt] '%s' a=%.2f size=%.1f depth=%d pos=%.1f,%.1f\n",
                         ti.text.c_str(), ti.a, ti.size_px, ti.depth, ti.x, ti.y);
        }
    }
    if (EngineConfig::get().raw("HYPERORBIT_NOPART")) vfx_.particles.clear();
    if (EngineConfig::get().raw("HYPERORBIT_NOTEXT")) vfx_.text_items.clear();
    if (EngineConfig::get().raw("HYPERORBIT_NOIMG")) { vfx_.bg_decos.clear(); vfx_.fg_decos.clear(); }
    if (EngineConfig::get().raw("HYPERORBIT_NODECO")) {
        vfx_.bg_decos.clear();
        vfx_.fg_decos.clear();
        vfx_.text_items.clear();
        vfx_.particles.clear();
    }
    // 调试：HYPERORBIT_LAYERDBG=1 报告各层的条目数与最大尺寸（定位"整层白"来自谁）
    if (EngineConfig::get().raw("HYPERORBIT_LAYERDBG")) {
        float mxp = 0.f, sxp = 0.f;
        for (const auto& p : vfx_.particles) { mxp = std::max(mxp, p.size); sxp += p.a; }
        std::fprintf(stderr, "[Layer] deco=%zu/%zu text=%zu part=%zu maxPartSize=%.2f sumPartA=%.1f\n",
                     vfx_.bg_decos.size(), vfx_.fg_decos.size(), vfx_.text_items.size(),
                     vfx_.particles.size(), static_cast<double>(mxp), static_cast<double>(sxp));
        int n = 0;
        for (const auto& t : vfx_.text_items) {
            if (n++ >= 6) break;
            std::fprintf(stderr, "[LayerT] '%s' size=%.1f a=%.2f pos=%.1f,%.1f\n",
                         t.text.c_str(), static_cast<double>(t.size_px), static_cast<double>(t.a),
                         static_cast<double>(t.x), static_cast<double>(t.y));
        }
        n = 0;
        for (const auto& p : vfx_.particles) {
            if (n++ >= 6) break;
            const char* pn = (p.image_id >= 0 && static_cast<size_t>(p.image_id) < chart.image_names.size())
                                 ? chart.image_names[static_cast<size_t>(p.image_id)].c_str() : "?";
            std::fprintf(stderr, "[LayerP] '%s' size=%.2f a=%.2f pos=%.1f,%.1f rgb=%.2f,%.2f,%.2f\n",
                         pn, static_cast<double>(p.size), static_cast<double>(p.a),
                         static_cast<double>(p.x), static_cast<double>(p.y),
                         static_cast<double>(p.r), static_cast<double>(p.g), static_cast<double>(p.b));
        }
    }
    if (EngineConfig::get().raw("HYPERORBIT_NOHOM")) vfx_.hall_of_mirrors = false;
    if (EngineConfig::get().raw("HYPERORBIT_NOBLOOM")) vfx_.bloom_intensity = 0.0f;
    if (EngineConfig::get().raw("HYPERORBIT_NOFISH")) vfx_.filter_val[static_cast<size_t>(FilterType::Fisheye)] = 0.0f;
    if (EngineConfig::get().raw("HYPERORBIT_NOTILE")) {   // 只关 ScreenTile，其它滤镜保留（定位用）
        vfx_.screen_tile_x = 1.0f;
        vfx_.screen_tile_y = 1.0f;
    }
    if (EngineConfig::get().raw("HYPERORBIT_NOFILTER")) {
        for (size_t fi = 0; fi < static_cast<size_t>(FilterType::Count); ++fi) vfx_.filter_val[fi] = 0.0f;
        vfx_.mars_on = false;
        vfx_.mars_fade = 0.0f;
        vfx_.bcs_on = false;
        vfx_.bh_on = false;
        vfx_.om2_on = false;
        vfx_.om2_fade = 0.0f;
        vfx_.screen_tile_x = 1.0f;
        vfx_.screen_tile_y = 1.0f;
        vfx_.scroll_x = 0.0f;
        vfx_.scroll_y = 0.0f;
    }
    const double t_vfx = prof ? prof_now_ms() : 0.0;
    if (EngineConfig::get().raw("HYPERORBIT_DBG")) std::fprintf(stderr, "[Dbg] math+vfx done\n");
    cam_x = cam.world_x + vfx_.shake_dx + vfx_.cam_dx;
    cam_y = cam.world_y + vfx_.shake_dy + vfx_.cam_dy;

    D3D12_CPU_DESCRIPTOR_HANDLE scene_rtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
    scene_rtv.ptr += static_cast<SIZE_T>(FRAME_COUNT) * rtv_inc_;

    // 后处理链（全屏 PBR/滤镜/泛光/屏幕砖/镜像）只在真正需要时启用。
    // 否则直接渲染到后备缓冲，省掉一次全屏写 + 一次全屏读（1080p 约 2x2MP 带宽）。
    // §38：原版 scrCamera/Quad 自身无 0.70 压暗（6.307 实测为 UMM blocking UI 0.30 黑罩伪影），默认恢复 1.0f
    static const float kDisplayDim = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_DISPLAY_DIM");
        return (s && *s) ? std::strtof(s, nullptr) : 1.0f;
    }();
    bool need_post = (kDisplayDim < 0.999f) ||
                     vfx_.hall_of_mirrors ||
                     vfx_.bcs_on ||
                     vfx_.bh_on ||
                     vfx_.om2_on ||
                     vfx_.mars_on ||
                     vfx_.bloom_intensity > 0.0001f ||
                     std::fabs(vfx_.radial_blur) > 0.0001f ||
                     std::fabs(vfx_.radial16_blur) > 0.0001f ||
                     vfx_.gtherma_on || vfx_.gneon_on ||
                     vfx_.screen_tile_x != 1.0f || vfx_.screen_tile_y != 1.0f ||
                     vfx_.scroll_x != 0.0f || vfx_.scroll_y != 0.0f;
    if (!need_post) {
        for (size_t fi = 0; fi < static_cast<size_t>(FilterType::Count); ++fi) {
            if (vfx_.filter_val[fi] != 0.0f) { need_post = true; break; }
        }
    }
    (void)need_post;

    const D3D12_CPU_DESCRIPTOR_HANDLE main_rtv = need_post ? scene_rtv : rtv;
    // 6.89（实验开关）：把背景装饰拆到自己一层，scene 只留前景。
    // 目的：VideoBloom 的亮部提取只吃前景（docs\原版对齐台账.md 6.88）。
    static const bool kBgSepNoClouds = EngineConfig::get().raw("HYPERORBIT_BGSEP") != nullptr;
    // 6.210：HOM 必须是「背景层自己的累积」，所以 HOM 开着时强制分层（不再要 BGSEP 环境变量）。
    // 依据：scrController.EnableHallOfMirrors 全文 = `Bgcamstatic.clearFlags = homEnabled ? Depth : Color`，
    // 即背景相机不清颜色、背景层逐帧累积；Background Flash 住在 layer 10（背景相机 mask 含 bit10，
    // 主相机 mask 652183 不含），所以黑罩是在背景层内按 (1-a) 擦除，不是擦整帧。
    // 见 docs\原版对齐台账.md 6.209。
    const bool hom_accum = need_post && vfx_.hall_of_mirrors && (bg_rt_ != nullptr) &&
                           !EngineConfig::get().raw("HYPERORBIT_HOMNOBG");
    const bool bgsep = need_post && (kBgSepNoClouds || hom_accum) && (bg_rt_ != nullptr);
    if (EngineConfig::get().raw("HYPERORBIT_BGSEP_DBG")) {
        std::fprintf(stderr, "[BgSepIn] t=%.3f need_post=%d hom=%d hom_accum=%d bgsep=%d bg_rt=%d\n",
                     static_cast<double>(hud.time_sec), need_post ? 1 : 0,
                     vfx_.hall_of_mirrors ? 1 : 0, hom_accum ? 1 : 0, bgsep ? 1 : 0,
                     (bg_rt_ != nullptr) ? 1 : 0);
    }
    D3D12_CPU_DESCRIPTOR_HANDLE bg_rtv{};
    if (bgsep && bg_in_srv_) {
        D3D12_RESOURCE_BARRIER rb{};
        rb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        rb.Transition.pResource = bg_rt_;
        rb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        rb.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        rb.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        cmd_->ResourceBarrier(1, &rb);
        bg_in_srv_ = false;
    }
    if (bg_rt_ != nullptr) {
        bg_rtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
        bg_rtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 3) * rtv_inc_;
        // 未启用分层时也要清成透明黑：post 里 `col = fg + bg*(1-fg.a)` 恒会采样 t4，
        // 留着未初始化的显存会把默认路径染坏（本轮实测：190 s 从 115 掉到 56）。
        const float clear_none[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        static const bool kBlueBg = EngineConfig::get().raw("HYPERORBIT_BGSEP_BLUE") != nullptr;
        const float clear_blue[4] = {0.0f, 0.0f, 1.0f, 1.0f};
        // 6.210：HOM 期间不清背景层颜色 —— 这就是原版「无限走廊」的物理来源（clearFlags=Depth）。
        if (kBlueBg) {
            // 调试哨兵优先：蓝底能一眼看出背景层到底有没有进最终画面
            cmd_->ClearRenderTargetView(bg_rtv, clear_blue, 0, nullptr);
        } else if (hom_accum && bg_valid_) {
            // 累积中：保留上一帧背景内容
        } else {
            cmd_->ClearRenderTargetView(bg_rtv, bgsep ? vfx_.bg_color : clear_none, 0, nullptr);
        }
        bg_valid_ = true;
    }
    // 6.210：HOM 只让**背景层**累积。前景层（砖 + 白闪）每帧照常清屏 —— 原版主相机
    // 的 clearFlags 始终是 Color，累积只发生在 Bgcamstatic 那一层（见台账 6.209）。
    if (!(need_post && vfx_.hall_of_mirrors && feedback_valid_ && !hom_accum)) {
        if (bgsep) {
            const float clear_fg[4] = {0.0f, 0.0f, 0.0f, 0.0f};
            cmd_->ClearRenderTargetView(main_rtv, clear_fg, 0, nullptr);
        } else {
            cmd_->ClearRenderTargetView(main_rtv, vfx_.bg_color, 0, nullptr);
        }
    }
    cmd_->OMSetRenderTargets(1, &main_rtv, FALSE, nullptr);

    D3D12_VIEWPORT vp{0.0f, 0.0f, static_cast<float>(width_), static_cast<float>(height_), 0.0f, 1.0f};
    D3D12_RECT scissor{0, 0, width_, height_};
    cmd_->RSSetViewports(1, &vp);
    cmd_->RSSetScissorRects(1, &scissor);

    if (!vfx_.hall_of_mirrors) {
        feedback_valid_ = false;
    }

    // 全谱概览层：整谱烘焙贴图按世界坐标铺满，盖住全谱（画在背景闪白之前）
    if (overview_on) {
        const double orot = cam.rot_deg * (PI / 180.0);
        SpriteConstants sc{};
        sc.cam_x = static_cast<float>(cam_x);
        sc.cam_y = static_cast<float>(cam_y);
        sc.cam_cos = static_cast<float>(std::cos(orot));
        sc.cam_sin = static_cast<float>(std::sin(orot));
        sc.scale_x = static_cast<float>(1.0 / std::max(1e-9, units_half_w));
        sc.scale_y = static_cast<float>(1.0 / std::max(1e-9, units_half_h));
        sc.sp_x = static_cast<float>(ov_cx_);
        sc.sp_y = static_cast<float>(ov_cy_);
        sc.half_w = static_cast<float>(ov_half_w_);
        sc.half_h = static_cast<float>(ov_half_h_);
        sc.sp_cos = 1.0f;
        sc.sp_sin = 0.0f;
        sc.tile_x = 1.0f;
        sc.tile_y = 1.0f;
        sc.rel_to = 0.0f;
        sc.premul = 0.0f;
        sc.r = 1.0f; sc.g = 1.0f; sc.b = 1.0f;
        sc.a = ov_full_alpha_ ? 1.0f : 0.55f;
        // 选档：0 档一个 texel 落在几个屏幕像素上，少于 1 就换更粗一档，避免缩远时摩尔纹
        ov_level_ = 0;
        {
            double texel_px = ov_l0_world_per_texel_ * px_per_unit;
            while (ov_level_ + 1u < OVERVIEW_LEVELS && texel_px < 1.0) {
                texel_px *= 2.0;
                ++ov_level_;
            }
            while (ov_level_ > 0u && overview_tex_[ov_level_] == nullptr) --ov_level_;
        }
        D3D12_GPU_DESCRIPTOR_HANDLE ovh = srv_heap_->GetGPUDescriptorHandleForHeapStart();
        ovh.ptr += static_cast<SIZE_T>(OVERVIEW_SRV_SLOT + ov_level_) * srv_inc_;
        const bool dbg = EngineConfig::get().raw("HYPERORBIT_DBG") != nullptr;
        if (dbg) {
            std::fprintf(stderr, "[Dbg] ov level=%u texel_px=%.2f\n", ov_level_,
                         ov_l0_world_per_texel_ * px_per_unit);
        }
        {
            ID3D12DescriptorHeap* heaps[] = { srv_heap_ };
            cmd_->SetDescriptorHeaps(1, heaps);
        }
        set_pso(sprite_pso_alpha_);
        set_root(sprite_root_sig_);
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
        cmd_->SetGraphicsRootDescriptorTable(1, ovh);
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        cmd_->DrawInstanced(4, 1, 0, 0);
        if (dbg) std::fprintf(stderr, "[Dbg] ov draw done\n");
    }

    auto emit_fullscreen_flash = [&](const float fc[4]) {
        if (fc[3] <= 0.002f || instances_.size() >= inst_cap_) return;
        InstanceData fl{};
        fl.x = width_ * 0.5f;
        fl.y = height_ * 0.5f;
        fl.half_w = width_ * 0.5f + 2.0f;
        fl.half_h = height_ * 0.5f + 2.0f;
        fl.shape_type = 4.0f;
        fl.corner_r = 0.0f;
        fl.r = fc[0]; fl.g = fc[1]; fl.b = fc[2]; fl.a = fc[3];
        fl.br = fc[0]; fl.bg = fc[1]; fl.bb = fc[2]; fl.ba = fc[3];
        instances_.push_back(fl);
    };

    // 6.179：背景黑罩是否搬到 post（默认留在场景里，见台账 6.179f 的 A/B）
    static const bool kHomFlashPost = EngineConfig::get().raw("HYPERORBIT_HOMFLASH_POST") != nullptr;
    // 6.179g：黑罩「拆分」——场景里只压 m 份（决定累积被擦掉多少），剩下的 (1-m) 在合成后补，
    //   两者相乘后最终观感与满份一致： (1-a*m)*(1-ap) = 1-a  ⇒  ap = 1-(1-a)/(1-a*m)。
    //   用来把 6.179f 的夹逼（25.6 全压 / 135.3 不压）调到原版的 39.3。
    float hom_flash_split = 1.0f;
    if (const char* e = EngineConfig::get().raw("HYPERORBIT_HOMFLASH_SPLIT")) hom_flash_split = static_cast<float>(std::atof(e));
    hom_flash_split = std::min(1.0f, std::max(0.0f, hom_flash_split));
    const bool homFlashSplit = vfx_.hall_of_mirrors && hom_flash_split < 0.999f;
    const bool homFlashPost = vfx_.hall_of_mirrors && !hom_accum && (kHomFlashPost || homFlashSplit);
    float hom_flash_pack = 0.0f;
    float bg_flash_emit[4] = {vfx_.bg_flash[0], vfx_.bg_flash[1], vfx_.bg_flash[2], vfx_.bg_flash[3]};
    if (homFlashPost) {
        // 只搬背景层（黑罩）：它会按 (1-a) 把累积画面擦掉。
        // 前景白闪**留在场景里**——原版 86.2 的那片亮场正是它被累积留下的种子。
        const float a_full = vfx_.bg_flash[3];
        const float a_scene = kHomFlashPost ? 0.0f : a_full * hom_flash_split;
        float a_post = 0.0f;
        if (kHomFlashPost) a_post = a_full;
        else if (a_scene < 0.999f) a_post = 1.0f - (1.0f - a_full) / std::max(1e-4f, 1.0f - a_scene);
        bg_flash_emit[3] = a_scene;
        if (a_post > 0.0005f) {
            float C[3];
            for (int c = 0; c < 3; ++c) C[c] = std::min(1.0f, std::max(0.0f, vfx_.bg_flash[c]));
            const unsigned a8 = static_cast<unsigned>(std::min(1.0f, a_post) * 255.0f + 0.5f) & 0xFFu;
            const unsigned r8 = static_cast<unsigned>(C[0] * 255.0f + 0.5f) & 0xFFu;
            const unsigned g8 = static_cast<unsigned>(C[1] * 255.0f + 0.5f) & 0xFFu;
            const unsigned b8 = static_cast<unsigned>(C[2] * 255.0f + 0.5f) & 0xFFu;
            const unsigned packed = a8 | (r8 << 8) | (g8 << 16) | (b8 << 24);
            float f;
            std::memcpy(&f, &packed, sizeof(f));
            hom_flash_pack = f;
        }
    }
    // 6.210 诊断：手工覆盖背景黑罩 alpha（默认不动），用来单独验证「黑罩在背景层内擦除」是否真起作用。
    if (const char* e = EngineConfig::get().raw("HYPERORBIT_BGVEIL")) {
        vfx_.bg_flash[3] = std::min(1.0f, std::max(0.0f, static_cast<float>(std::atof(e))));
    }
    const float kZeroFlash[4] = {0.0f, 0.0f, 0.0f, 0.0f};

    emit_fullscreen_flash(homFlashPost ? bg_flash_emit : vfx_.bg_flash);
    if (!homFlashPost && vfx_.extra_flash[3] > 0.002f) emit_fullscreen_flash(vfx_.extra_flash);
    const size_t bg_flash_end = instances_.size();

    // 手动拉远（视口超出默认视角）时干脆不逐砖画了：外面本来就是概览层的活，
    // 整屏都交给概览层，省掉几十万次实例构建与几十万个 quad。
    const bool tiles_off = ov_clamped_ && overview_on;
    if (tiles_off) { dbg_tiles_ = 0; dbg_full_ = false; }
    if (N > 0) {
        size_t tile_budget = inst_cap_ - 6144;
        // 不再按缩放压缩预算：缩得很远时砖只有零点几像素，一旦压到 4000 块，
        // 屏幕上看过去就"根本没有砖"了（用户反馈的核心问题）。宁可多烧几毫秒。
        const size_t inst_before = instances_.size();
        tile_base = inst_before;
        const bool tile_vfx_active = !(vfx_.active_moves.empty() && vfx_.active_recolors.empty());
    if (EngineConfig::get().raw("HYPERORBIT_DECODBG") && frame_idx < 2) {
        std::fprintf(stderr, "[Rc] n=%zu\n", vfx_.active_recolors.size());
        int k = 0;
        for (const auto& rc : vfx_.active_recolors) {
            if (k++ > 12) break;
            std::fprintf(stderr, "[Rc] floor=%zu..%zu style=%d hascol=%d col=%08x t=%.2f\n",
                         rc.start_floor, rc.end_floor, static_cast<int>(rc.style),
                         static_cast<int>(rc.has_color), rc.color, rc.t);
        }
    }
        const bool icons_on = (px_per_unit >= 9.0);
        // 砖很小的时候（ppu<4，一块砖就一两个像素）不画投影：0.03 单位的偏移、12% 的放大
        // 在这个尺度上完全是亚像素，画了看不见，却让每块砖多占一个实例
        // —— 视口里几十万块砖时，正是这一层把实例预算吃光、导致屏幕剩下半张黑。
        const bool tile_lod_simple = (px_per_unit < 4.0);
        static const bool icon_on_top = EngineConfig::get().raw("HYPERORBIT_ICONTOP") != nullptr;
        // 砖块是否按谱面顺序发射（决定事件图标能不能有真正的“前后遮挡”关系）
        bool path_order_ok = true;
        // 预算真的顶到、并且还有“看得见的砖”没放下时置位（只看被 cull 掉的砖不算数，
        // 否则正好铺满的情况会被误判成“超预算”，图标的谱面顺序遮挡就白白丢了）
        bool budget_blocked = false;
        // 中旋砖的实例先攒在这里，等所有普通砖发完再追加：旧几何下中旋砖和相邻砖
        // 落在同一个格位上，如果按谱面顺序发就会被后面同位置的砖整块盖掉。
        std::vector<InstanceData> mid_defer;

        // Glow/Blink/Switch 的色波只取决于 seq = idx % pulseLen 和当前时间，与砖本身无关。
        // 每帧预先把 seq→k 算成一张小表（EX4096 pulseLen=50，就 50 次 cos），逐砖只做一次 lerp，
        // 省掉每块砖一次 cos + fmod（67 万砖/帧时这是实打实的开销）。
        const uint8_t ct_mode = chart.settings.track_color_type;
        const bool color_wave = (ct_mode == 2 || ct_mode == 3 || ct_mode == 4);
        double wave_anim = chart.settings.track_anim_dur;
        if (!(wave_anim > 1e-4)) wave_anim = 1.0;
        double wave_pl = chart.settings.track_pulse_len;
        if (!(wave_pl >= 1.0)) wave_pl = 1.0;
        std::vector<double> wave_k;
        bool wave_lut = false;
        size_t wave_n = 1;
        if (color_wave && wave_pl <= 4096.0 && wave_pl == std::floor(wave_pl)) {
            const size_t nseq = static_cast<size_t>(wave_pl);
            wave_n = nseq;
            wave_k.resize(nseq);
            for (size_t s = 0; s < nseq; ++s) {
                double off = 0.0;
                if (chart.settings.track_pulse_type == 1)      off = (1.0 - static_cast<double>(s) / wave_pl) * wave_anim;
                else if (chart.settings.track_pulse_type == 2) off = (static_cast<double>(s) / wave_pl) * wave_anim;
                const double num = hud.time_sec + off;
                if (ct_mode == 2)      wave_k[s] = (1.0 - std::cos(2.0 * PI * (num / wave_anim))) * 0.5;
                else if (ct_mode == 3) wave_k[s] = std::fmod(num, wave_anim) / wave_anim;
                else                   wave_k[s] = (std::fmod(num, wave_anim) < wave_anim * 0.5) ? 0.0 : 1.0;
            }
            wave_lut = true;
        }
        float wave_c2[4]{};
        unpack_rgba(chart.settings.sec_track_color, wave_c2);

        // 色波能不能用“颜色表”替砖块存色：必须满足
        //   ① pulseLength 是整数（seq = idx % P 是离散的，才能只算 P 个颜色）
        //   ② 全谱所有砖的 trackColor 一致（有 ColorTrack 事件时每块砖底色都不同）
        // 满足时，砖实例里只留几何+透明度，RGB 每帧由这张 P 条的表给出 —— 画面上逐字节等价，
        // 因为表里的值就是用原来那段 CPU 公式算出来的同一批 float。
        bool lut_color_ok = false;
        // 有 ChangeTrack 段时每块砖的颜色都可能不同，色波查找表那套前提不成立。
        const bool seg_mode_early = !chart.color_segs.empty();
        static const bool lut_off = EngineConfig::get().raw("HYPERORBIT_LUT_OFF") != nullptr;
        static const bool tc_nolut = EngineConfig::get().raw("HYPERORBIT_TC_NOLUT") != nullptr;   // 诊断：缓存保留、颜色用静态色
        // 诊断开关：缓存路径用“烘焙好的静态实例色”而不是查找表（几何/槽位不变）
        static const bool tc_bake = EngineConfig::get().raw("HYPERORBIT_TC_BAKE") != nullptr;
        if (color_wave && wave_lut && !lut_off && !tc_nolut) {
            const void* tbase = chart.tiles.data();
            if (tile_color_uniform_ptr_ != tbase || tile_color_uniform_chart_ != chart.tiles.size()) {
                bool uni = true;
                uint32_t first = chart.tiles.empty() ? 0u : chart.tiles[0].track_color;
                for (size_t i = 1; i < chart.tiles.size(); ++i) {
                    if (chart.tiles[i].track_color != first) { uni = false; break; }
                }
                tile_color_uniform_ = uni;
                tile_uniform_color_ = first;
                tile_color_uniform_ptr_ = tbase;
                tile_color_uniform_chart_ = chart.tiles.size();
            }
            lut_color_ok = !seg_mode_early && tile_color_uniform_ && wave_n > 0 && wave_n <= 4096;
            if (lut_color_ok) lut_color_ok = ensure_color_lut(wave_n);
        }
        lut_len_ = (lut_color_ok && !tc_bake) ? wave_n : 0;
        if (lut_color_ok) {
            // 每帧只算 P 个颜色（EX4096 = 50 个），公式与逐砖那段完全一致。
            float c1[4]{};
            unpack_rgba(tile_uniform_color_, c1);
            float* dst = col_lut_mapped_ + static_cast<size_t>(frame_idx) * col_lut_cap_ * 4;
            auto q = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
            for (size_t s = 0; s < wave_n; ++s) {
                const float k = static_cast<float>(wave_k[s]);
                const float lr = c1[0] + (wave_c2[0] - c1[0]) * k;
                const float lg = c1[1] + (wave_c2[1] - c1[1]) * k;
                const float lb = c1[2] + (wave_c2[2] - c1[2]) * k;
                dst[s * 4 + 0] = kByteToUnit.v[q(lr)];
                dst[s * 4 + 1] = kByteToUnit.v[q(lg)];
                dst[s * 4 + 2] = kByteToUnit.v[q(lb)];
                dst[s * 4 + 3] = 1.0f;
            }
        }

        // 砖块实例的输出目标：可以是普通向量（单线程/中旋延迟），
        // 也可以直接写进这一帧那块 GPU 映射内存（并行发射时，省掉事后 23MB 的整段拷贝）。
        struct OutBuf {
            std::vector<InstanceData>* v = nullptr;   // 向量模式
            InstanceData* p = nullptr;                // 直写模式：下一个写入位置
            InstanceData* e = nullptr;                // 直写模式：预留区末尾（防御越界）
            size_t n = 0;                             // 直写模式已写条数
            void push_back(const InstanceData& d) {
                if (v) { v->push_back(d); return; }
                // 直写目标是 64 字节对齐的显卡映射内存：逐字段赋值会变成 16 条 4B store，
                // 改成一次整块拷贝（编译器会出 2~4 条宽 store），少掉四分之三的 store 指令。
                if (p < e) { std::memcpy(p, &d, sizeof(InstanceData)); ++p; ++n; }
            }
            size_t size() const { return v ? v->size() : n; }
        };

        // 每次调用都读一遍函数内 static 会触发 guard 变量检查（几十万砖/帧就是上百万次），
        // 这些开关一帧只读一次就够了，提到发射函数外面。
        const bool hide_midspin = EngineConfig::get().raw("HYPERORBIT_MIDSPIN_OFF") != nullptr;
        // 预取距离（单位=块）：砖数组里逆序遍历，硬件预取器不吃这一套，全靠手动。
        const int pf_dist = [] {
            const char* e = EngineConfig::get().raw("HYPERORBIT_PF");
            return e ? std::atoi(e) : 8;
        }();
        const size_t n_tiles = chart.tiles.size();
        // ChangeTrack 的 trackTexture：谱面里只要有一段换了砖面贴图，就走"逐砖记贴图 run"
        // 这条路（这类谱都很小）：退到单线程发射 + 每段一次 draw，绝不去动砖海那条
        // 并行直写 / 常驻缓存管线 —— 那边一个字节都不能变。
        tex_mode = !chart.track_textures.empty() && !EngineConfig::get().raw("HYPERORBIT_NOTEX");
        if (tex_mode) tex_runs_.clear();
        // 换谱后的第一帧就把紧凑剔除数组建好（0.5s，属于加载期）。
        // 放到"缩远那一刻"再建，会正好在玩到一半时卡一下。
        if (tc_compact_ptr_ != static_cast<const void*>(chart.tiles.data()) || tc_compact_n_ != n_tiles) {
            ensure_compact_tiles(chart);
        }

        // ---------- 原版砖块出现/消失动画（AnimateTrack）----------
        // 对应 ffxFloorAppearPlus / ffxFloorDisappearPlus：每块砖按"自己距事件多少拍"
        // 起算，出现动画在 entryTime - beatsAhead*事件拍长 开始跑一场 min(半拍, 0.5s)，
        // 消失动画在 nextfloor.entryTime + beatsBehind*事件拍长 开始。缓动也照抄：
        // 透明度补间走 DOTween 默认 Linear，缩放默认 OutQuad，位移/旋转显式 OutSine。
        const bool anim_on = !chart.anim_segs.empty() && track_anim_on_ &&
            EngineConfig::get().raw("HYPERORBIT_NOANIM") == nullptr;   // 调试/性能对照：关掉动画（环境变量优先）
        // 预剔除的放宽量：动画里会产生位移的只有 Assemble/Scatter(4~8 格)、Drop/Rise(8 格)、
        // Extend/Retract(位移=到相邻砖的距离，无上限)。只要谱面里有 Extend/Retract 就整体关掉预剔除；
        // 否则按 8 格放宽，再叠上 MoveTrack 的位移（和块级 blk_pad 同一套算法）。
        static const bool pc_forced_off = EngineConfig::get().raw("HYPERORBIT_NOPRECULL") != nullptr;
        // 发射成本分级探针：0=全量，1=跑到精确剔除就返回，2=跑到预剔除就返回。
        // 只用于定位 "取数 / 剔除 / 配色与填充" 三段的占比，不影响默认行为。
        static const int emit_probe = [] {
            if (const char* e = EngineConfig::get().raw("HYPERORBIT_EMITPROBE")) return std::atoi(e);
            return EngineConfig::get().raw("HYPERORBIT_EMITCULLONLY") ? 1 : 0;
        }();
        double pc_anim_pad = 0.0;
        bool pc_anim_ok = true;
        for (const auto& s : chart.anim_segs) {
            const uint8_t ta = s.type_appear, td = s.type_disp;
            if (ta == 3 || td == 3) { pc_anim_ok = false; break; }
            if (ta == 1 || ta == 2 || ta == 7 || ta == 8 || td == 1 || td == 2) pc_anim_pad = 8.0;
        }
        double pc_pad = pc_anim_pad;
        if (pc_anim_ok && tile_vfx_active) {
            for (const auto& mv : vfx_.active_moves) {
                pc_pad = std::max(pc_pad, std::hypot(static_cast<double>(mv.dx), static_cast<double>(mv.dy)));
            }
        }
        const bool pc_on = pc_anim_ok && !pc_forced_off;
        const double pc_hx = cull_hx + pc_pad;
        const double pc_hy = cull_hy + pc_pad;

        const int64_t anim_now_ns = static_cast<int64_t>(hud.time_sec * 1e9);
        // ---------- 原版砖块发光层（topGlow / bottomGlow）----------
        // scrFloor.InstantiateGlow：每块砖挂 topGlow（sortingOrder = 砖 +10，缩放 1.28）
        // 和 bottomGlow（砖 -12）两个 SpriteRenderer；踩中时 LightUp() → hasLit=true
        // 打开两层，颜色纯白，alpha = 0.8 * glowMultiplier（trackGlowIntensity/100），
        // 再被砖自身 alpha 夹一次（SetToRandomColor L1484-1520）。
        // 我们只在近景 LOD 画（远景 ppu<4 时视口里几十万块砖，多两层实例会直接翻倍，
        // 而远景本来就分不清发光），所以 far LOD 的像素和以前逐字节一致。
        static const bool glow_env_off = EngineConfig::get().raw("HYPERORBIT_NOGLOW") != nullptr;
        float glow_gain = static_cast<float>(chart.settings.track_glow_intensity / 100.0);
        if (!(glow_gain > 0.0f)) glow_gain = 0.0f;
        const bool glow_on = !glow_env_off && glow_gain > 0.0f &&
                             builtin_sprites_[BS_GLOW].res != nullptr;
        // 调参用：HYPERORBIT_GLOW_SIZE / HYPERORBIT_GLOW_ALPHA（一帧读一次）
        // SRC: scrFloor.cs L478 `topGlow.transform.ScaleXY(dontChangeMySprite ? 0.32f : 1.28f)`
        //      ⇒ 发光 sprite 是 1.28 砖宽，半边长 = 0.64 砖
        //      L1342 `topGlow.color = (1,1,1, opacity * glowMultiplier * 0.8f)` ⇒ alpha = 0.8*glowMult*opacity
        //      L654/L1226 topGlow 对**每一块砖**都是 active 的（不是只对踩过的砖）
        static const float glow_size_env = [] {
            const char* e = EngineConfig::get().raw("HYPERORBIT_GLOW_SIZE");
            // 6.261：默认值从 0.64 改成 1.6385（半边长，世界单位，砖间距=1）。
            //   证据：原版发光用的是 `light_white` 128×128、ppu=50 ⇒ 世界尺寸 128/50=2.56，
            //   再乘 scrFloor.cs L478 的 ScaleXY(1.28) ⇒ 3.277 ⇒ **半边长 1.6385**。
            //   我方旧值 0.64（=1.28 砖宽，拿 bottomglow_E2.png 按 ppu=150 折出来的）小了 2.56×,
            //   这正是 86.750 关 arcade 后 band 全黑（原版 41–84/255 灰场）的原因。
            return e ? static_cast<float>(std::atof(e)) : 1.0923f;
        }();
        static const float glow_alpha_env = [] {
            const char* e = EngineConfig::get().raw("HYPERORBIT_GLOW_ALPHA");
            return e ? static_cast<float>(std::atof(e)) : 1.0f;
        }();
        const int64_t glow_lit_max = static_cast<int64_t>(ap.cur_tile);
        auto anim_seg_of = [&](size_t idx) -> const AnimSeg* {
            if (chart.anim_segs.empty()) return nullptr;
            auto it = std::upper_bound(chart.anim_segs.begin(), chart.anim_segs.end(), idx,
                                       [](size_t v, const AnimSeg& s) {
                                           return v < static_cast<size_t>(s.first);
                                       });
            if (it == chart.anim_segs.begin()) return nullptr;
            --it;
            if (static_cast<int32_t>(idx) > it->last) return nullptr;
            return &*it;
        };
        auto ease_out_sine = [](double u) { return std::sin(u * (PI * 0.5)); };
        auto ease_out_quad = [](double u) { return 1.0 - (1.0 - u) * (1.0 - u); };
        // 原版 Assemble/Scatter 用 UnityEngine.Random 摇偏移，这里换成按砖下标的确定性哈希，
        // 保证同一块砖每帧摇出来的数一样（否则会抖成雪花）。
        auto anim_hash01 = [](uint32_t seed, uint32_t salt) {
            uint32_t h = (seed * 2654435761u) ^ (salt + 0x9E3779B9u);
            h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; h ^= h >> 16;
            return static_cast<double>(h) * (1.0 / 4294967296.0);
        };
        // 直接改 tx/ty/sc/a/drot；返回 false 表示这块砖这一帧不该画
        auto apply_tile_anim = [&](size_t idx, double& x, double& y, float& sc, float& a,
                                   double& drot) -> bool {
            const AnimSeg* s = anim_seg_of(idx);
            if (!s) return true;
            const Tile& t = chart.tiles[idx];
            // 发射是按砖号连续走的，同一段的连续砖几乎总是同段同 BPM。这三个量只依赖
            // (段, bpm)，每砖重算要多付一次 double 除法和几次 min/比较；缓存命中与未命中
            // 走的是同一套公式、只做精确相等校验，数值完全相同（像素不变）。
            static thread_local const AnimSeg* ca_seg = nullptr;
            static thread_local double ca_bpm = 0.0;
            static thread_local double ca_beat_i = 0.0, ca_beat_ev = 0.0, ca_dur_norm = 0.0;
            if (s != ca_seg || t.bpm != ca_bpm) {
                const double abs_bpm = std::abs(t.bpm);
                ca_seg = s;
                ca_bpm = t.bpm;
                ca_beat_i = (abs_bpm > 1e-6) ? (60e9 / abs_bpm)
                                             : static_cast<double>(s->beat_ev_ns);
                ca_beat_ev = (s->beat_ev_ns > 0) ? static_cast<double>(s->beat_ev_ns)
                                                 : (ca_beat_i > 0.0 ? ca_beat_i : 1.0);
                ca_dur_norm = std::min(0.5 * ca_beat_i, 5e8);
            }
            const double beat_i = ca_beat_i;
            const double beat_ev = ca_beat_ev;
            const double dur_norm = ca_dur_norm;
            const double now = static_cast<double>(anim_now_ns);

            if (s->type_appear != 0) {
                const bool heavy = (s->type_appear == 7 || s->type_appear == 8); // Drop / Rise
                const double lead = (heavy ? 2.0 : 1.0) * static_cast<double>(s->beats_ahead) * beat_ev;
                const double startA = std::max(static_cast<double>(t.t_ns) - lead, 0.0);
                const double durA = heavy ? static_cast<double>(s->beats_ahead) * beat_ev : dur_norm;
                double u = (durA > 0.0) ? (now - startA) / durA : 1.0;
                u = std::clamp(u, 0.0, 1.0);
                if (u < 1.0) {
                    switch (s->type_appear) {
                    case 6:   // Fade：TweenOpacity(1f, duration) → DOTween 默认 Linear
                        a *= static_cast<float>(u);
                        break;
                    case 4:   // Grow：DOScale(Vector3.one, duration) → 默认 OutQuad
                        sc *= static_cast<float>(ease_out_quad(u));
                        break;
                    case 5: { // Grow_Spin：缩放 OutQuad + 旋转 OutSine 到 0
                        const double e = ease_out_sine(u);
                        sc *= static_cast<float>(ease_out_quad(u));
                        drot += -180.0 * (1.0 - e);
                        break;
                    }
                    case 3: { // Extend：起点=上一块位置、缩放 0，OutSine 长到本体
                        const double e = ease_out_sine(u);
                        const size_t p = (idx > 0) ? (idx - 1) : idx;
                        sc *= static_cast<float>(e);
                        x = chart.tiles[p].x + (t.x - chart.tiles[p].x) * e;
                        y = chart.tiles[p].y + (t.y - chart.tiles[p].y) * e;
                        break;
                    }
                    case 1:   // Assemble
                    case 2: { // Assemble_Far
                        const double e = ease_out_sine(u);
                        const double r = (s->type_appear == 1) ? 4.0 : 8.0;
                        const uint32_t k = static_cast<uint32_t>(idx);
                        x = t.x + (anim_hash01(k, 11u) * 2.0 - 1.0) * r * (1.0 - e);
                        y = t.y + (anim_hash01(k, 23u) * 2.0 - 1.0) * r * (1.0 - e);
                        drot += (anim_hash01(k, 37u) * 2.0 - 1.0) * 75.0 * (1.0 - e);
                        break;
                    }
                    case 7:   // Drop：从上方 8 格落下
                    case 8: { // Rise：从下方 8 格升起
                        const double dir = (s->type_appear == 7) ? 8.0 : -8.0;
                        sc *= static_cast<float>(ease_out_quad(std::min(u * 8.0, 1.0))); // duration/8
                        y = t.y + dir * (1.0 - u);                                       // DOMove Linear
                        break;
                    }
                    default: break;
                    }
                }
            }
            if (s->type_disp != 0) {
                const size_t nb = idx + 1;
                if (nb < chart.tiles.size()) {
                    const double startD = static_cast<double>(chart.tiles[nb].t_ns) +
                                          static_cast<double>(s->beats_behind) * beat_ev;
                    double u = (dur_norm > 0.0) ? (now - startD) / dur_norm : 1.0;
                    u = std::clamp(u, 0.0, 1.0);
                    if (u > 0.0) {
                        switch (s->type_disp) {
                        case 6:   // Fade
                            a *= static_cast<float>(1.0 - u);
                            break;
                        case 4:   // Shrink
                            sc *= static_cast<float>(1.0 - ease_out_quad(u));
                            break;
                        case 5: { // Shrink_Spin
                            sc *= static_cast<float>(1.0 - ease_out_quad(u));
                            drot += -180.0 * ease_out_sine(u);
                            break;
                        }
                        case 3: { // Retract：收进下一块
                            const double e = ease_out_sine(u);
                            sc *= static_cast<float>(1.0 - e);
                            x = t.x + (chart.tiles[nb].x - t.x) * e;
                            y = t.y + (chart.tiles[nb].y - t.y) * e;
                            break;
                        }
                        case 1:   // Scatter
                        case 2: { // Scatter_Far
                            const double e = ease_out_sine(u);
                            const double r = (s->type_disp == 1) ? 4.0 : 8.0;
                            const uint32_t k = static_cast<uint32_t>(idx);
                            x = t.x + (anim_hash01(k, 41u) * 2.0 - 1.0) * r * e;
                            y = t.y + (anim_hash01(k, 53u) * 2.0 - 1.0) * r * e;
                            drot += (anim_hash01(k, 67u) * 2.0 - 1.0) * 75.0 * e;
                            break;
                        }
                        default: break;
                        }
                    }
                }
            }
            return true;
        };

        // ---------- Fade 时间窗裁剪 ----------
        // 谱面把 trackAnimation/trackDisappearAnimation 设成 Fade 时，一块砖是否可见只取决于
        // "它的时间 vs 当前时间"，而且砖按时间升序存放 —— 可见集合是一条连续索引区间
        // （前半段已淡出、后半段还没淡入、中间才是真的看得见的那批）。
        // 实测 EX4096 一帧视口内 502,005 块候选砖只有 122,615 块 alpha>0，其余 379,390 块
        // 照样要走完取数+MoveTrack+动画三条路，占了发射用时的大头。
        // 这里先粗扫找边、再二分收边，判据直接用 apply_tile_anim 算出来的真实 alpha（不复制公式），
        // 最后 64 点抽样自检：区间外若还有可见砖，就整体放弃裁剪，行为回退到改动前。
        size_t vis_lo = 0, vis_hi = chart.tiles.size();
        static const bool vis_win_off = EngineConfig::get().raw("HYPERORBIT_NOVISWIN") != nullptr;
        bool vis_win_ok = false;
        if (!vis_win_off && anim_on && !chart.tiles.empty()) {
            bool only_fade = true;
            for (const auto& s2 : chart.anim_segs) {
                if (!((s2.type_appear == 0 || s2.type_appear == 6) &&
                      (s2.type_disp == 0 || s2.type_disp == 6))) { only_fade = false; break; }
            }
            if (only_fade) {
                auto tile_visible = [&](size_t i) -> bool {
                    double x = chart.tiles[i].x, y = chart.tiles[i].y, dr = 0.0;
                    float s3 = chart.tiles[i].scale, a3 = chart.tiles[i].opacity;
                    apply_tile_anim(i, x, y, s3, a3, dr);
                    return s3 > 0.001f && a3 > 0.001f;
                };
                const size_t n_t = chart.tiles.size();
                const size_t step = std::max<size_t>(1, n_t / 4096);
                size_t coarse_first = n_t, coarse_last = n_t;
                for (size_t i = 0; i < n_t; i += step) {
                    if (tile_visible(i)) { coarse_first = i; break; }
                }
                for (size_t i = (n_t > 1 ? ((n_t - 1) / step) * step : 0); ; i -= step) {
                    if (tile_visible(i)) { coarse_last = i; break; }
                    if (i == 0) break;
                }
                if (coarse_first < n_t) {
                    size_t lo = (coarse_first >= step) ? (coarse_first - step) : 0;
                    size_t hi_b = std::min(n_t - 1, coarse_first);
                    while (lo < hi_b) {                     // 首个可见
                        const size_t m = (lo + hi_b) / 2;
                        if (tile_visible(m)) hi_b = m; else lo = m + 1;
                    }
                    const size_t vis_first = lo;
                    size_t lo2 = coarse_last;
                    size_t hi2 = std::min(n_t - 1, coarse_last + step);
                    while (lo2 < hi2) {                     // 末个可见
                        const size_t m = (lo2 + hi2 + 1) / 2;
                        if (tile_visible(m)) lo2 = m; else hi2 = m - 1;
                    }
                    const size_t vis_last = lo2;
                    bool bad = vis_last < vis_first;
                    for (int k = 0; k < 64 && !bad; ++k) {  // 自检
                        const size_t i = std::min(n_t - 1, (n_t / 64 + 1) * static_cast<size_t>(k));
                        if (!tile_visible(i)) continue;
                        if (i < vis_first || i > vis_last) bad = true;
                    }
                    if (!bad) { vis_win_ok = true; vis_lo = vis_first; vis_hi = vis_last + 1; }
                }
                // 粗扫一块可见砖都没找到：可能是"整屏确实都淡出了"，也可能只是取样没扫到。
                // 这两种情况从判据上分不开，所以这里不裁 —— 宁可多画，不能整屏黑。
            }
        }

        // ---------- 原版 ChangeTrack：逐段换色 ----------
        // scnGame L608-624 把整组 trackColor* 状态换掉并一直延续下去（ffxChangeTrack.PrepFloor），
        // 每块砖用"自己那一段"的 color1/color2/type/pulse/pulseLength/animDuration 算颜色。
        // 公式和上面全局色波完全同源（scrFloor.ColorFloor / scrFloor.Update L1244-1256），
        // 只是参数从 settings 换成段里的值。没有 ChangeTrack 的谱 color_segs 是空的，
        // 这里全部走不进去，画面逐字节不变。
        const bool seg_mode = !chart.color_segs.empty();
        auto hsv_to_rgb = [](double h, double v, float out[3]) {
            const double hh = (h - std::floor(h)) * 6.0;
            const int i = static_cast<int>(hh) % 6;
            const double f = hh - std::floor(hh);
            switch (i) {
                case 0: out[0] = static_cast<float>(v); out[1] = static_cast<float>(v * f); out[2] = 0.0f; break;
                case 1: out[0] = static_cast<float>(v * (1.0 - f)); out[1] = static_cast<float>(v); out[2] = 0.0f; break;
                case 2: out[0] = 0.0f; out[1] = static_cast<float>(v); out[2] = static_cast<float>(v * f); break;
                case 3: out[0] = 0.0f; out[1] = static_cast<float>(v * (1.0 - f)); out[2] = static_cast<float>(v); break;
                case 4: out[0] = static_cast<float>(v * f); out[1] = 0.0f; out[2] = static_cast<float>(v); break;
                default: out[0] = static_cast<float>(v); out[1] = 0.0f; out[2] = static_cast<float>(v * (1.0 - f)); break;
            }
        };
        auto seg_color = [&](const ColorSeg& g, size_t idx, float out[4]) {
            float c1[4]{}, c2[4]{};
            unpack_rgba(g.color1, c1);
            unpack_rgba(g.color2, c2);
            const uint8_t ty = g.type;
            if (ty == 1) {          // Stripes：原版按 (seqID - startOfColorChange) 的奇偶选色
                const int64_t d = static_cast<int64_t>(idx) - static_cast<int64_t>(g.start_of_change);
                const float* src = ((d & 1) != 0) ? c2 : c1;
                out[0] = src[0]; out[1] = src[1]; out[2] = src[2]; out[3] = src[3];
                return;
            }
            if (ty == 5) {          // Rainbow：原版 SetColor(white) 后由 HSL 循环着色
                const double ad = (g.anim_dur > 1e-4f) ? g.anim_dur : 1.0;
                const double pl = (g.pulse_len >= 1.0f) ? g.pulse_len : 1.0;
                const double h = static_cast<double>(idx) / pl + hud.time_sec / ad;
                float rgb[3]{};
                hsv_to_rgb(h, 1.0, rgb);
                out[0] = rgb[0]; out[1] = rgb[1]; out[2] = rgb[2]; out[3] = c1[3];
                return;
            }
            if (ty == 2 || ty == 3 || ty == 4) {   // Glow / Blink / Switch
                const double ad = (g.anim_dur > 1e-4f) ? g.anim_dur : 1.0;
                const double pl = (g.pulse_len >= 1.0f) ? g.pulse_len : 1.0;
                const double seq = std::fmod(static_cast<double>(idx), pl);
                double off = 0.0;
                if (g.pulse == 1)      off = (1.0 - seq / pl) * ad;
                else if (g.pulse == 2) off = (seq / pl) * ad;
                const double num = hud.time_sec + off;
                double k;
                if (ty == 2)      k = (1.0 - std::cos(2.0 * PI * (num / ad))) * 0.5;
                else if (ty == 3) k = std::fmod(num, ad) / ad;
                else              k = (std::fmod(num, ad) < ad * 0.5) ? 0.0 : 1.0;
                auto q = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
                const float fk = static_cast<float>(k);
                out[0] = kByteToUnit.v[q(c1[0] + (c2[0] - c1[0]) * fk)];
                out[1] = kByteToUnit.v[q(c1[1] + (c2[1] - c1[1]) * fk)];
                out[2] = kByteToUnit.v[q(c1[2] + (c2[2] - c1[2]) * fk)];
                out[3] = c1[3];
                return;
            }
            out[0] = c1[0]; out[1] = c1[1]; out[2] = c1[2]; out[3] = c1[3];   // Solid / Volume
        };

        // force_gen：只用来"生成某砖的静态实例数据"（上传进常驻缓存），此时跳过
        // 视口剔除/预算/进度高亮——这三样都随相机或时间变，不该写进静态数据里。
        auto emit_tile_core = [&](OutBuf& out, size_t idx, bool force_gen = false, int64_t boost_idx = -1,
                                  bool lut_color = false) {
            // 6.306：这里原来有一道 `if (idx + 1 >= n_tiles) return;`，是 6.305 之前为了藏掉
            //   末尾那块**假的终点砖**（画出来会顶在中旋尖头后面）。6.305 已经把那块删了，
            //   现在 n_tiles-1 就是**真的最后一格角度砖**（= 原版终点门所在那格），
            //   还留着这道判断的话最后一格永远不发射 —— 用户看到的"连终点砖影子都没有"。
            //   几何只用到 t 自己的 x/y/angle_deg，不需要 idx+1，直接放行。
            if (n_tiles == 0) return;
            if (prof && !force_gen && !g_par_worker) g_prof.counters[0]++;
            if (pf_dist > 0 && idx >= static_cast<size_t>(pf_dist)) {
                __builtin_prefetch(&chart.tiles[idx - static_cast<size_t>(pf_dist)], 0, 1);
            }
            const Tile& t = chart.tiles[idx];
            // 中旋砖按原版 scrFloor.SetSpriteFromChar 处理：砖面直接换成 arrMidspin 那张图
            // （就是 midspinWhite.png 这个尖头砖形），不是先画普通砖再叠一层标记。
            // HYPERORBIT_MIDSPIN_OFF=1 可以不画。
            if (t.is_midspin && hide_midspin) return;
            // 预剔除：动画 / MoveTrack 会把砖挪位置，所以真正的剔除必须放在它们之后；
            // 但视口里 80% 的候选砖其实挪多远都进不来，没必要为它们先算一遍动画和配色。
            // 这里用原始坐标 + 一个"动画/MoveTrack 最大位移"放宽量先挡一道，
            // 放宽量算不准时（Extend 这类位移无上限的动画在场）就整体关掉预剔除。
            // TDBG 范围：HYPERORBIT_TDBG="lo,hi" 指定砖下标区间；旧的 "1" 保留为 15200..15270
            static int tdbg_lo = -2, tdbg_hi = -2;
            if (tdbg_lo == -2) {
                tdbg_lo = -1; tdbg_hi = -1;
                const char* e = EngineConfig::get().raw("HYPERORBIT_TDBG");
                if (e) {
                    int lo = 0, hi = 0;
                    if (std::sscanf(e, "%d,%d", &lo, &hi) == 2) { tdbg_lo = lo; tdbg_hi = hi; }
                    else { tdbg_lo = 15200; tdbg_hi = 15270; }
                }
            }
            if (tdbg_lo >= 0 && static_cast<int>(idx) >= tdbg_lo && static_cast<int>(idx) < tdbg_hi) {
                std::fprintf(stderr,
                             "[TileDbg] idx=%zu pos=(%.2f,%.2f) sc=%.4f op=%.4f cam=(%.2f,%.2f) cull=(%.1f,%.1f) pc_on=%d\n",
                             idx, t.x, t.y, static_cast<double>(t.scale), static_cast<double>(t.opacity),
                             cam_x, cam_y, cull_hx, cull_hy, pc_on ? 1 : 0);
            }
            // HYPERORBIT_DUMPTILE="lo,hi"：只读导出一段砖实际发射的实例（含投影/hold 副本），
            // 用来查"同 idx 重复发射 / rot=0 的异常副本 / 用了 border 色的矩形"。
            static int dt_lo = -2, dt_hi = -2;
            if (dt_lo == -2) {
                dt_lo = -1; dt_hi = -1;
                const char* e = EngineConfig::get().raw("HYPERORBIT_DUMPTILE");
                if (e) {
                    int lo = 0, hi = 0;
                    if (std::sscanf(e, "%d,%d", &lo, &hi) == 2) { dt_lo = lo; dt_hi = hi; }
                }
            }
            auto dump_inst = [&](const char* kind, const InstanceData& v) {
                if (dt_lo < 0 || static_cast<int>(idx) < dt_lo || static_cast<int>(idx) > dt_hi) return;
                std::fprintf(stderr,
                             "[DumpTile] %s idx=%zu x=%.3f y=%.3f rot=%.1f hw=%.4f hh=%.4f shp=%.0f "
                             "col=%.3f,%.3f,%.3f bd=%.3f,%.3f,%.3f a=%.2f\n",
                             kind, idx, static_cast<double>(v.x), static_cast<double>(v.y),
                             static_cast<double>(v.rot_rad) * (180.0 / PI),
                             static_cast<double>(v.half_w), static_cast<double>(v.half_h),
                             static_cast<double>(v.shape_type),
                             static_cast<double>(v.r), static_cast<double>(v.g), static_cast<double>(v.b),
                             static_cast<double>(v.br), static_cast<double>(v.bg), static_cast<double>(v.bb),
                             static_cast<double>(v.a));
            };
            if (!force_gen && pc_on && t.hold_tiles <= 0.5f &&
                (std::abs(t.x - cam_x) > pc_hx || std::abs(t.y - cam_y) > pc_hy)) return;
            if (emit_probe >= 2) return;   // 探针：只测"取数 + 预剔除"
            double tx = t.x, ty = t.y;
            float sc = t.scale;
            float a = t.opacity;
            uint32_t tile_col_u32 = t.track_color;
            uint8_t tile_style = t.track_style;
            const ColorSeg* cseg = (seg_mode && t.color_seg)
                ? &chart.color_segs[static_cast<size_t>(t.color_seg - 1)] : nullptr;
            if (cseg) tile_style = cseg->style;
            float tile_glow_gain = glow_gain;
            if (t.color_seg > 0 && static_cast<size_t>(t.color_seg) <= chart.color_segs.size()) {
                const float g = chart.color_segs[static_cast<size_t>(t.color_seg) - 1].glow / 100.0f;
                tile_glow_gain = (g > 0.0f) ? g : 0.0f;
            }
            bool vfx_recolored = false;
            if (tile_vfx_active) {
                if (cseg && static_cast<int32_t>(idx) >= vfx_.recolor_min_floor &&
                    static_cast<int32_t>(idx) <= vfx_.recolor_max_floor) {
                    float sc0[4];
                    seg_color(*cseg, idx, sc0);
                    auto q8 = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
                    tile_col_u32 = (q8(sc0[0]) << 24) | (q8(sc0[1]) << 16) | (q8(sc0[2]) << 8) | q8(sc0[3]);
                }
                apply_tile_vfx(vfx_, static_cast<int32_t>(idx), tx, ty, sc, a, tile_col_u32, tile_style, &tile_glow_gain, &vfx_recolored);
            }
            if (tdbg_lo >= 0 && static_cast<int>(idx) >= tdbg_lo && static_cast<int>(idx) < tdbg_hi)
                std::fprintf(stderr, "[TStyle] idx=%zu style=%d hold=%.0f mid=%d\n",
                             idx, static_cast<int>(tile_style), static_cast<double>(t.hold_tiles),
                             t.is_midspin ? 1 : 0);

            double anim_drot = 0.0;
            if (anim_on && !force_gen) apply_tile_anim(idx, tx, ty, sc, a, anim_drot);

            if (sc <= 0.001f || a <= 0.001f) return;
            // Hold 砖本体常常在视口外（它自己的锚点在起点），但它的长条会伸进画面，
            // 所以带 Hold 的砖不能按本体位置剔除，交给下面的分段剔除。
            const bool tile_culled = !force_gen &&
                (std::abs(tx - cam_x) > cull_hx || std::abs(ty - cam_y) > cull_hy);
            if (tile_culled && t.hold_tiles <= 0.5f) return;
            // 性能定位用：只走到这里就返回，用来把"候选砖的前半段开销（取数/预剔除/
            // MoveTrack/动画/精确剔除）"和"后半段开销（配色/角度/实例填充）"分开计时。
            if (emit_probe >= 1) return;
            // 预算检查放在 cull 之后：只有“本来该画出来”的砖被挡下才算真超预算
            if (!force_gen && out.size() >= tile_budget) { budget_blocked = true; return; }
            // 本砖第一个实例的槽位（贴图 run 记录用）
            const size_t slot0 = tex_mode ? out.size() : 0;

            // 原版 TrackColorType：Glow/Blink/Switch 不是“一块砖一个固定色”，而是
            // 每块砖按 seqID 带一个时间偏移、整条轨道形成一个流动的色波
            // （scrFloor.ColorFloor L1851-1862 算 specialTimeOffset，scrFloor.Update
            //  L1244-1256 用 cos 波在 color1/color2 之间插值）。
            // 挪到裁剪之后再算：视口外那几十万块砖不用算颜色。
            float tile_col[4];
            if (vfx_recolored) {
                unpack_rgba(tile_col_u32, tile_col);
            } else if (cseg) {
                // ChangeTrack 段：用自己的 color1/color2/type/pulse 算
                seg_color(*cseg, idx, tile_col);
            } else if (lut_color) {
                // 色波走 GPU 查表：RGB 每帧由 gColLut 提供（按 seq 索引），实例里只留透明度。
                // half_h 取负是给 VS 的标记位（砖的 half_h 恒为正，不会撞车）。
                tile_col[0] = 0.0f;
                tile_col[1] = 0.0f;
                tile_col[2] = 0.0f;
                tile_col[3] = a;
            } else if (color_wave) {
                double k = 0.0;
                if (wave_lut) {
                    // pulseLength 是整数时 seq = idx % pulseLength，用整数取模就够，
                    // 别每块砖花几十个周期在 double 的 fmod 上（35 万砖/帧时是几毫秒）
                    k = wave_k[idx % wave_n];
                } else {
                    const double seq = std::fmod(static_cast<double>(idx), wave_pl);
                    double off = 0.0;
                    if (chart.settings.track_pulse_type == 1)      off = (1.0 - seq / wave_pl) * wave_anim; // Forward
                    else if (chart.settings.track_pulse_type == 2) off = (seq / wave_pl) * wave_anim;       // Backward
                    const double num = hud.time_sec + off;
                    if (ct_mode == 2) {                       // Glow: 余弦往返
                        k = (1.0 - std::cos(2.0 * PI * (num / wave_anim))) * 0.5;
                    } else if (ct_mode == 3) {                // Blink: 线性
                        k = std::fmod(num, wave_anim) / wave_anim;
                    } else {                                  // Switch: 前半 color1 / 后半 color2
                        k = (std::fmod(num, wave_anim) < wave_anim * 0.5) ? 0.0 : 1.0;
                    }
                }
                float c1[4]{};
                unpack_rgba(t.track_color, c1);
                const float* c2 = wave_c2;
                float lr = c1[0] + (c2[0] - c1[0]) * static_cast<float>(k);
                float lg = c1[1] + (c2[1] - c1[1]) * static_cast<float>(k);
                float lb = c1[2] + (c2[2] - c1[2]) * static_cast<float>(k);
                auto q = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f); };
                // 量化成 8 位后直接查表，不再 pack 成 uint32 再 unpack 回来（一进一出十几条指令）
                tile_col[0] = kByteToUnit.v[q(lr)];
                tile_col[1] = kByteToUnit.v[q(lg)];
                tile_col[2] = kByteToUnit.v[q(lb)];
                tile_col[3] = kByteToUnit.v[q(c1[3])];
            } else {
                unpack_rgba(tile_col_u32, tile_col);
            }

            auto exit_dir_c = [&](int k) -> double {
                if (k < 0) return 0.0;
                return static_cast<double>(chart.tiles[static_cast<size_t>(k)].angle_deg);
            };
            double out_deg = exit_dir_c(static_cast<int>(idx));
            double in_deg = out_deg + 180.0;
            if (idx > 0) in_deg = exit_dir_c(static_cast<int>(idx) - 1) + 180.0;
            if (t.is_midspin) {
                // 中旋砖的 angle_deg 已按 scrLevelMaker L519 存成反向出口角（指向前一块），
                // 绘制朝向（尖头）沿来路前进方向 = in_deg + 180。
                in_deg = static_cast<double>(t.angle_deg);
                out_deg = in_deg + 180.0;
            }

            // 16 个字段下面全都要写，别用 {} 先清零（每块砖白写 64 字节）
            InstanceData inst;
            inst.x = static_cast<float>(tx);
            inst.y = static_cast<float>(ty);
            inst.rot_rad = static_cast<float>((out_deg + anim_drot) * (PI / 180.0));
            inst.in_rot_rad = static_cast<float>(in_deg * (PI / 180.0));
            // TileDimensions：砖的长/宽倍率（原版 lengthMult / widthMult，区间延续到下一个事件）
            float dim_len = 1.0f, dim_wid = 1.0f;
            if (!chart.dim_segs.empty()) {
                auto dit = std::upper_bound(chart.dim_segs.begin(), chart.dim_segs.end(),
                                            static_cast<int32_t>(idx),
                                            [](int32_t v, const DimSeg& d) { return v < d.first; });
                if (dit != chart.dim_segs.begin()) {
                    const DimSeg& d = *(dit - 1);
                    dim_len = d.len;
                    dim_wid = d.wid;
                }
            }
            const bool use_lut = lut_color && !vfx_recolored;
            inst.half_w = 0.95f * sc * dim_len;
            // lut_color 时 half_h 取负：给顶点着色器留一个"RGB 从色波表取"的标记位
            inst.half_h = use_lut ? (-0.95f * sc * dim_wid) : (0.95f * sc * dim_wid);
            int style_code = static_cast<int>(tile_style);
            // 6.284：未踩过的砖打 +32 标记（max(1000) 留给投影副本），
            //   着色器据此不加 topGlow 那层白罩。SRC: scrFloor.cs:647。
            // 6.291：`idx < cur_tile` 漏掉两种"已踩却不亮"的砖：
            //   ① 中旋砖（末尾 999）—— 收尾分支把 cur_tile 钉在 PLAY-1，自己永远 < 自己；
            //   ② 时间已经越过某砖 t_ns 但 cur_tile 还没推进（跳砖/收尾帧）。
            //   原版 hasLit 是 LightUp() 在"行星经过该砖"那一刻置位（scrFloor.cs:1201、
            //   scrPlanet.cs:1182），本质是**时间判据**，所以这里按 t_ns <= now 补上。
            // 6.293：开局那一下也要亮 —— SRC: scnGame.cs:1675 每次（重）开局对
            //   `floor.seqID <= seqID` 的砖一律 `topGlow.SetActive(true)`，即**行星当前站着的那块砖**
            //   在开打前就已经发光（不是等第一次命中）。这里的"站着"= cur_tile 的前一块。
            // 6.301：判据改成"行星**此刻站着**的那块砖就要亮"，不是"踩下一块时才亮"。
            //   实测（HYPERORBIT_LITDBG，0deg）：now=2.55 时 cur_tile=1、行星正压在砖 1 上，
            //   而旧判据 `idx < cur_tile` 只点亮 {0} ⇒ 用户看到的"点砖延迟一块砖"。
            //   SRC: scrFloor.LightUp() 由 scrPlanet.cs:1182 在**落砖那一瞬**调用，
            //   scnGame.cs:1675 开局又对 seqID ≤ 当前砖全部 topGlow.SetActive(true)，
            //   即"站着的那块砖＝已点亮"，不存在晚一块。
            // SRC: scnGame.cs:1669-1676 (seqID=0 时仅点亮起始砖 floor[0]) + scrPlanet.cs:1182 (落砖时刻调用 LightUp)
            const bool tile_has_lit = (idx == 0) || (t.t_ns <= anim_now_ns);
            static const bool litdbg = EngineConfig::get().raw("HYPERORBIT_LITDBG") != nullptr;
            if (litdbg && idx < 12) {
                std::fprintf(stderr, "[Lit] now=%.4f idx=%zu cur=%lld t_ns=%.4f lit=%d\n",
                             static_cast<double>(anim_now_ns) / 1e9, static_cast<size_t>(idx),
                             static_cast<long long>(ap.cur_tile), static_cast<double>(t.t_ns) / 1e9,
                             tile_has_lit ? 1 : 0);
            }
            inst.shape_type = -static_cast<float>(style_code + (tile_has_lit ? 0 : 32));
            inst.corner_r = sc;
            // 6.295：删掉"当前砖 ×1.25"的提亮。原版砖面颜色与 hasLit/是否当前砖无关
            //   （scrFloor.LightUp 只开 topGlow，不动 floorRenderer.color）；
            //   实测原版站着的砖面 145/122/80 反而**低于**未踩砖 156/131/86。
            //   boost_idx 只留给调试覆盖。
            float boost = (boost_idx >= 0 && static_cast<int64_t>(idx) == boost_idx) ? 1.25f : 1.0f;
            inst.r = std::min(1.0f, tile_col[0] * boost);
            inst.g = std::min(1.0f, tile_col[1] * boost);
            inst.b = std::min(1.0f, tile_col[2] * boost);
            {   // 砖面"提白"：原版砖面 = 大理石(亮) × trackColor 再被白光/环境提亮，
                // 实测原版 0deg 砖面 median(178,152,133) 明显比 trackColor 去饱和；
                // 这里按 lift 向白色线性靠拢复现该去饱和（仅砖面，不含发光层）。
                static const float tile_lift = [] {
                    const char* e = EngineConfig::get().raw("HYPERORBIT_TILELIFT");
                    return e ? static_cast<float>(std::atof(e)) : 0.0f;
                }();
                if (tile_lift > 0.0f) {
                    inst.r += (1.0f - inst.r) * tile_lift;
                    inst.g += (1.0f - inst.g) * tile_lift;
                    inst.b += (1.0f - inst.b) * tile_lift;
                }
            }
            inst.a = a;
            inst.br = tile_col[0] * 0.42f; inst.bg = tile_col[1] * 0.42f; inst.bb = tile_col[2] * 0.42f; inst.ba = a;
            static const bool cdbg = EngineConfig::get().raw("HYPERORBIT_CDBG") != nullptr;
            if (cdbg && idx < 40) {
                std::fprintf(stderr, "[Col] idx=%zu col=%.2f,%.2f,%.2f track_col=%08X style=%d seg=%d sc=%.2f\n",
                             static_cast<size_t>(idx), static_cast<double>(tile_col[0]),
                             static_cast<double>(tile_col[1]), static_cast<double>(tile_col[2]),
                             t.track_color, static_cast<int>(t.track_style),
                             static_cast<int>(t.color_seg), static_cast<double>(sc));
            }

            // 发光层：只在近景 LOD、踩过的砖上画。6.302：改为**压在砖体之上**（原版口径见下），
            // 延后到全部砖发射完再统一入队，见 g_lit_glow_draws。
            // SRC: scrFloor.cs:1775 `topGlow.sortingOrder = floorRenderer.sortingOrder + 10`
            //      （outline +1 / icon +2 / bottomGlow -12）；砖序差 5（scrLevelMaker.cs:166
            //      `num = (100 + count - i) * 5`）⇒ 发光盘盖住自己这块和下一块砖，但在行星之下。
            // SRC: scrFloor.cs:1484 OnlyTopWhite `topGlow.color = white.WithAlpha(0.8f*glowMultiplier)`
            //      —— 只动 topGlow，**不改砖体贴图/颜色**，所以砖面是被白光"洗白"，不是换色。
            const bool lit_glow = glow_on && tile_has_lit && !tile_lod_simple && !force_gen && a > 0.004f;
            // 6.278：原版不同 trackStyle 用的是**不同的 topGlow 精灵**（prefab_topGlow 的贴图随样式换），
            //   6.261 那条 1.6385 的口径来自 light_white(128²、ppu50、×1.28)，那是 Neon 系的大光晕；
            //   Standard 的 prefab 精灵小得多。0deg（Standard、glow=100）实测原版全帧通道均值
            //   9.91/8.86/10.56 ⇒ 半边 ≈1.0（扫 0.85/1.00/1.15/1.30 得 1.00 最贴），
            //   SUPERMIX 86.60（Neon、glow=15）原版 11.15/37.36/11.33 ⇒ 仍用 1.6385。
            // 6.281：0deg 三帧重扫（0.55/0.65/0.7/0.85/1.0），0.62 处通道均值最贴原版
            //   （t=1.824 9.2/8.5/10.3 vs 原版 9.9/8.9/10.6），mean|Δ| 8.4（1.0 时 10.65）。
            // 6.302：发光盘改成压在砖面之上以后，0.62 这套口径（当年按"砖外光晕"扫的）不适用了：
            //   实测 0deg 2.433 原版砖面被白光洗成 (177,158,142)（未踩砖 (156,131,86)，
            //   即 R+21 / G+27 / B+56，约等于 0.2 的白罩），且从砖心到砖缘几乎不变平。
            //   扫 0.62/1.0/1.4/1.8 × alpha 0.3~1.0：0.62 太尖（砖心 +29、砖缘 +9），
            //   1.4 太平太淡（+10）。取 1.0 + 强度 0.45：砖心 +20/+30/+50、砖缘 +13/+25/+50，
            //   和原版 (+21/+27/+56) 基本同高同平。
            static const float glow_std_size = [] {
                const char* e = EngineConfig::get().raw("HYPERORBIT_GLOW_SIZE_STD");
                return e ? static_cast<float>(std::atof(e)) : 1.00f;
            }();
            const bool std_style = (tile_style == 0);
            const float glow_half = (std_style ? std::min(glow_size_env, glow_std_size) : glow_size_env) * sc;
            // 6.302：Standard 的 light_white 贴图比原版 topGlow 更"实"，同样 0.8 的白罩
            //   会把砖面洗过头（实测 1.0/0.8 砖心 +29/+36/+59，原版只有 +21/+27/+56），
            //   所以这一档乘 0.56（等效 alpha 0.45）。Neon 等大光晕样式不动。
            const float glow_a = std::min(0.8f * tile_glow_gain * glow_alpha_env, 1.0f) *
                                 (std_style ? 0.56f : 1.0f) * a;
            if (lit_glow) {
                // Standard 用小号的 light_white（实测半边 1.0），其它样式沿用方形柔光 + 1.6385（6.261 口径）
                const int gslot = std_style && builtin_sprites_[BS_GLOW_LW].res
                                      ? static_cast<int>(builtin_sprites_[BS_GLOW_LW].srv_slot)
                                      : static_cast<int>(builtin_sprites_[BS_GLOW].srv_slot);
                BuiltinSpriteDraw bg{gslot,
                                     static_cast<float>(tx), static_cast<float>(ty),
                                     glow_half, glow_half,
                                     static_cast<float>(out_deg * (PI / 180.0)),
                                     1.0f, 1.0f, 1.0f, glow_a, 0};
                // 6.302：不在这里入队（否则发光盘排在砖体之前=被砖盖住），统一延后。
                {
                    std::lock_guard<std::mutex> lk(g_lit_glow_mu);
                    g_lit_glow_draws.push_back(bg);
                }
            }

            // 投影：原版每块砖都先画一张 soft shadow 再画砖体，并沿砖法线往“下”偏一点
            // （原版截图里砖的底边和接缝明显更暗、顶边更亮）。成本是一块砖多一个实例，
            // 所以仍然受 tile_budget 约束。
            if (!tile_lod_simple && out.size() + 2 < tile_budget) {
                const double nrad = in_deg * (PI / 180.0);
                const float nrm_x = static_cast<float>(-std::sin(nrad));
                const float nrm_y = static_cast<float>(std::cos(nrad));
                InstanceData sh = inst;
                sh.shape_type = -static_cast<float>(1000 + style_code + (t.is_midspin ? 16 : 0));
                // SRC: FloorMesh.cs:43 shadowWidth = 0.11，且 CreateInsetFromPolygon 是**按多边形
                //   法线外扩一个绝对距离**，不是把整块放大 1.12 倍。旧写法 `1.12f*sc` 把半长半厚
                //   都换成了 1.12*sc 的**正方形**：一块长 1.9、厚 0.19 的砖背后垫了 2.24×2.24 的
                //   大方块，bloom 一上就是 84.0 s 那两条沿砖链的红色阶梯条带。
                //   正确：外扩量 = 0.11 * 砖厚 = 0.22 * 半厚，长、厚两个方向都加同一个绝对量。
                const float hw0 = std::abs(inst.half_w);
                const float hh0 = std::abs(inst.half_h);
                const float grow = 0.22f * hh0;
                sh.half_w = hw0 + grow;
                sh.half_h = (inst.half_h < 0.0f) ? -(hh0 + grow) : (hh0 + grow);
                sh.x -= nrm_x * 0.03f * sc;
                sh.y -= nrm_y * 0.03f * sc;
                out.push_back(sh); dump_inst("shadow", sh);
            }

            // 中旋砖：原版把整张砖贴图换成 arrMidspin（尖头砖），砖的质感、边框、轨道色都不变。
            // 我们是程序化砖，等价做法是让砖体本身走尖头形状分支（style 码高位置位），砖色纹理
            // 全部沿用，和邻砖同色。它和普通砖一样按自己的索引排队，不再延后绘制。
            static const bool mid_dbg = EngineConfig::get().raw("HYPERORBIT_MIDDBG") != nullptr;
            if (t.is_midspin) {
                // 6.285：中旋位是第 4 位（+16），"未踩"是第 5 位（+32），两位可以并存
                inst.shape_type = -static_cast<float>(style_code + 16 + (tile_has_lit ? 0 : 32));
                if (mid_dbg) {
                    std::fprintf(stderr, "[MidDbg] idx=%zu pos=(%.2f,%.2f) out=%.0f in=%.0f\n",
                                 idx, tx, ty, out_deg, in_deg);
                }
            }
            // 调试：HYPERORBIT_NOTILEDRAW=1 不画砖（定位"整层白/整层黑"是不是砖本身造成的）
            static const bool kNoTileDraw = EngineConfig::get().raw("HYPERORBIT_NOTILEDRAW") != nullptr;
            if (!kNoTileDraw) { out.push_back(inst); dump_inst("tile", inst); }

            // 事件图标：紧跟在自己这块砖之后入队 → 后画的砖块(更靠近当前进度)会真的压住
            // 前面的图标，和原版的遮挡关系一致；同一块砖上的图标永远在自己的砖面之上。
            // SetFloorIcon / Checkpoint：单砖自定义图标（原版 scrFloor.usedCustomFloorIcon，
            // 从事件砖起持续到下一个图标事件）
            uint8_t custom_icon = FI_NONE;
            float custom_ang = 0.0f;
            int custom_flip = 0, custom_gray = 0;
            if (!chart.floor_icons.empty()) {
                // 原版 SetFloorIcon 只作用于事件所在的那一块砖（scnGame: list2 是"本砖上的事件"）
                auto it = std::lower_bound(chart.floor_icons.begin(), chart.floor_icons.end(),
                                           static_cast<int32_t>(idx),
                                           [](const FloorIconEv& e, int32_t v) { return e.floor < v; });
                if (it != chart.floor_icons.end() && it->floor == static_cast<int32_t>(idx) && it->icon != FI_NONE) {
                    custom_icon = it->icon;
                    custom_ang = it->angle_deg;
                    custom_flip = it->flipped;
                    custom_gray = it->gray;
                }
            }
            if (icons_on && (custom_icon != FI_NONE || ((t.icon_flags != ICON_NONE || t.hold_length >= 0 || (t.hold_flags & 6) != 0) && t.hide_icon == 0)) &&
                out.size() + 6144 < inst_cap_) {
                // Swirl（Twirl 事件）图标：原版 scrFloor.UpdateIconSprite L993-1032
                //   num  = GetAngleMoved(entryangle, exitangle, !isCCW)   // mod((exit-entry)*(isCCW?-1:+1), 2π)
                //   直线砖（|num|≈0 且非中旋）时 num = 2π
                //   红/蓝 = num < π ? red : blue                            // L1000
                //   镜像 = SetIconFlipped(isCCW)                            // L1004
                //   角   = entryangle + (num/2)*(!isCCW ? 1 : -1)（mesh 路径取 -num4）// L1030-1031
                // 落到我们这套世界坐标上实测就是 s·num/2：EX4096 0~17s 的 wing 里
                // entry=0/exit=165 的块实测 82.5° 不镜像，entry=180/exit=15 的块实测
                // 277.5° 且镜像 —— 正好是 s·num/2 配上 isCCW 镜像。
                int swirl_flip = 0;
                int swirl_bs = BS_TWIRL;
                double swirl_rot_deg = 0.0;
                {
                    const uint8_t ccw = (std::upper_bound(twirl_idx_.begin(), twirl_idx_.end(),
                                                          static_cast<uint32_t>(idx)) -
                                         twirl_idx_.begin()) & 1u;
                    const double entry_deg = (idx > 0) ? exit_dir_c(static_cast<int>(idx) - 1) : out_deg;
                    const double delta = out_deg - entry_deg;
                    const double s = ccw ? -1.0 : 1.0;
                    double num = std::fmod(delta * s, 360.0);
                    if (num < 0.0) num += 360.0;
                    if (std::fabs(delta) < 1e-4 && !t.is_midspin) num = 360.0;
                    swirl_rot_deg = s * num * 0.5;
                    swirl_flip = ccw ? 1 : 0;
                    swirl_bs = (num < 180.0) ? BS_TWIRL : BS_SWIRL_BLUE;
                }

                struct IconEntry { float id; int bs; float r, g, b; float rot; int flip; };
                IconEntry ilist[4]{};
                int icnt = 0;
                if (custom_icon != FI_NONE) {
                    int cbs = BS_TWIRL;
                    float cr = 1.0f, cg = 1.0f, cb = 1.0f;
                    switch (custom_icon) {
                    case FI_CHECKPOINT:    cbs = BS_CHECKPOINT; cr = 0.55f; cg = 1.00f; cb = 0.90f; break;
                    case FI_TWIRL:         cbs = BS_TWIRL; break;
                    case FI_SWIRL:         cbs = BS_SWIRL_BLUE; break;
                    case FI_SPEED_UP:      cbs = BS_SPEED_UP; cr = 1.00f; cg = 0.52f; cb = 0.14f; break;
                    case FI_SPEED_DOWN:    cbs = BS_SPEED_DOWN; cr = 0.28f; cg = 0.82f; cb = 1.00f; break;
                    case FI_TWO_PLANETS:   cbs = BS_TWO_PLANETS; cr = 0.65f; cg = 0.85f; cb = 1.00f; break;
                    case FI_THREE_PLANETS: cbs = BS_THREE_PLANETS; cr = 0.35f; cg = 1.00f; cb = 0.55f; break;
                    case FI_CAMERA:        cbs = BS_CAMERA; cr = 1.00f; cg = 0.92f; cb = 0.45f; break;
                    case FI_PAUSE:         cbs = BS_PAUSE; cr = 1.00f; cg = 0.85f; cb = 0.25f; break;
                    case FI_HOLD:          cbs = BS_HOLD; break;
                    case FI_MULTITAP:      cbs = BS_MULTITAP; break;
                    default:               cbs = BS_TWIRL; cr = 0.80f; cg = 0.80f; cb = 0.80f; break;
                    }
                    if (custom_gray) { cr = cg = cb = 0.55f; }
                    ilist[icnt++] = {0.5f, cbs, cr, cg, cb, custom_ang, custom_flip};
                } else {
                if ((t.icon_flags & ICON_SPEED_UP) && icnt < 4)      ilist[icnt++] = {2.0f, BS_SPEED_UP, 1.00f, 0.52f, 0.14f, 0.0f, 0};
                if ((t.icon_flags & ICON_SPEED_DOWN) && icnt < 4)    ilist[icnt++] = {3.0f, BS_SPEED_DOWN, 0.28f, 0.82f, 1.00f, 0.0f, 0};
                if ((t.icon_flags & ICON_TWIRL) && icnt < 4)         ilist[icnt++] = {1.0f, swirl_bs, 1.00f, 1.00f, 1.00f, static_cast<float>(swirl_rot_deg), swirl_flip};
                if ((t.icon_flags & ICON_THREE_PLANETS) && icnt < 4) ilist[icnt++] = {4.0f, BS_THREE_PLANETS, 0.35f, 1.00f, 0.55f, 0.0f, 0};
                if ((t.icon_flags & ICON_TWO_PLANETS) && icnt < 4)   ilist[icnt++] = {5.0f, BS_TWO_PLANETS, 0.65f, 0.85f, 1.00f, 0.0f, 0};
                // MoveCamera is an editor-only tile icon in ADOFAI (hidden during gameplay)
                if ((t.icon_flags & ICON_PAUSE) && icnt < 4)         ilist[icnt++] = {7.0f, BS_PAUSE, 1.00f, 0.85f, 0.25f, 0.0f, 0};
                if (t.hold_length >= 0 && icnt < 2) {
                    ilist[icnt++] = {8.0f, (t.hold_length == 0 ? BS_HOLD_ARROW_SHORT : BS_HOLD_ARROW_LONG), 1.0f, 1.0f, 1.0f, 0.0f, 0};
                } else if (icnt == 0 && (t.hold_flags & 6) != 0) {
                    ilist[icnt++] = {9.0f, ((t.hold_flags & 2) ? BS_HOLD_RELEASE_SHORT : BS_HOLD_RELEASE_LONG), 1.0f, 1.0f, 1.0f, 0.0f, 0};
                }
                }
                if (icnt > 0) {
                    const float isc = std::max(0.1f, sc);
                    const double irad2 = t.angle_deg * (PI / 180.0);
                    const double iux = std::cos(irad2), iuy = std::sin(irad2);
                    static const bool icon_follow_tile = EngineConfig::get().raw("HYPERORBIT_ICONROT") == nullptr ||
                                                         std::atoi(EngineConfig::get().raw("HYPERORBIT_ICONROT")) != 0;
                    const float icon_rot = icon_follow_tile ? static_cast<float>(irad2)
                                                            : static_cast<float>(cam.rot_deg * (PI / 180.0));
                    // 原版 scrFloor.SetIconOutlineSprite 第一句就是 `if (!outline) sprite = null;`
                    // —— 描边层由实例上的 outline 开关决定。EX4096 的实机截图里图标内部像素
                    // 就是贴图原色（红 (182.9,29.8,39.0) vs 贴图 (189.2,27.4,34.9)，且图标区域
                    // 最暗的 2% 像素是 (138,45,49)，压根没有近黑像素），说明那次是真机 outline=off。
                    // 所以默认不画描边，只有 HYPERORBIT_ICONOUTLINE=1 时才叠 svrOutlineSwirl。
                    static const bool icon_outline = EngineConfig::get().raw("HYPERORBIT_ICONOUTLINE") != nullptr;
                    // 同一块砖多个事件：并排且互不叠压，整体超宽就等比缩小
                    float R = 0.40f * isc;                // 图标的视觉半径（直径 0.8 砖，和之前一致）
                    float istep = 2.0f * R * 1.06f;
                    if (icnt > 1) {
                        const float span = 1.60f * isc;
                        const float want = istep * static_cast<float>(icnt - 1) + 2.0f * R;
                        if (want > span) { const float k = span / want; R *= k; istep *= k; }
                    }
                    for (int k = 0; k < icnt && out.size() + 6144 < inst_cap_; ++k) {
                        const double off = (icnt == 1) ? 0.0 : ((k - 0.5 * (icnt - 1)) * istep);
                        const float ix = static_cast<float>(tx + iux * off);
                        const float iy = static_cast<float>(ty + iuy * off);
                        const GpuTexture& gt = builtin_sprites_[ilist[k].bs];
                        if (gt.res && (!path_order_ok || icon_draws_.size() < 4096)) {
                            const float aspect = (gt.orig_h > 0) ? (static_cast<float>(gt.orig_w) / static_cast<float>(gt.orig_h)) : 1.0f;
                            // sprite 通道的半边长只有 SDF 的一半，同样的视觉半径要传 R*0.5
                            float hh = 0.5f * R;
                            float hw = hh * aspect;
                            if (hw > 0.5f * R) { const float s2 = (0.5f * R) / hw; hw *= s2; hh *= s2; }
                            // 原版 SetIconFlipped(isCCW)：镜像在图标自己的局部 X 轴上做（再整体旋转），
                            // 等价于把半宽取负 —— sprite 通道的 local.x 直接取反就是水平镜像。
                            const bool is_swirl = (ilist[k].bs == BS_TWIRL || ilist[k].bs == BS_SWIRL_BLUE);
                            const bool is_cp = (ilist[k].bs == BS_CHECKPOINT);
                            const bool is_hold_rel = (ilist[k].bs == BS_HOLD_RELEASE_SHORT || ilist[k].bs == BS_HOLD_RELEASE_LONG);
                            const float k_rot = is_swirl ? static_cast<float>(ilist[k].rot * (PI / 180.0)) : (is_hold_rel ? 0.0f : icon_rot);
                            const float k_hw = (is_swirl && ilist[k].flip) ? -hw : hw;
                            // 原版 FloorIcon.Checkpoint：sprIconCheckpoint(Diamond) + sprOutlineCheckpoint(=outline_diamond)
                            // 已经踩过（GCS.checkpointNum >= seqID）用 lit 版，否则用未点亮版
                            float cr2 = ilist[k].r, cg2 = ilist[k].g, cb2 = ilist[k].b;
                            if (is_cp) {
                                // 原版 sprIconCheckpoint 本身就是纯白菱形贴图；
                                // lit 版（sprIconCheckpointLit）本机素材库里不存在，同样按白色画
                                cr2 = 1.00f; cg2 = 1.00f; cb2 = 1.00f;
                            }
                            auto push_icon_sprite = [&](const BuiltinSpriteDraw& sdd) {
                                // HYPERORBIT_ICONTOP=1：退回“图标永远在最上层”，不做砖块遮挡
                                if (path_order_ok && !icon_on_top) icon_draws_.emplace_back(out.size(), sdd);
                                else world_sprites_.push_back(sdd);
                            };
                            if (is_cp) {
                                // 存档点：白色菱形 + 暗色菱形描边（原版 iconSpriteScale 会被描边贴图宽度覆盖，略大一圈）
                                const GpuTexture& go = builtin_sprites_[BS_CHECKPOINT_OUTLINE];
                                if (go.res && gt.orig_h > 0) {
                                    const float osc = 1.18f;
                                    BuiltinSpriteDraw od{static_cast<int>(go.srv_slot), ix, iy,
                                                         k_hw * osc, hh * osc, k_rot,
                                                         0.10f, 0.09f, 0.09f, a, 0};
                                    push_icon_sprite(od);
                                }
                            }
                            if (is_swirl && icon_outline) {
                                // 原版 scrFloor.SetIconOutlineSprite(gc.sprOutlineSwirl)：图标下面垫一层
                                // 白色剪影（swirl_outline.png），染成黑色就是原版那圈描边。
                                // 原版 iconSpriteScale = texture.width / ppu 会被描边这张（222px）覆盖，
                                // 所以描边那张的四边形比图标略大：222/212 = 1.047。
                                const GpuTexture& go = builtin_sprites_[BS_SWIRL_OUTLINE];
                                if (go.res) {
                                    const float osc = 1.047f;
                                    BuiltinSpriteDraw od{static_cast<int>(go.srv_slot), ix, iy,
                                                         k_hw * osc, hh * osc, k_rot,
                                                         0.06f, 0.04f, 0.05f, a, 0};
                                    push_icon_sprite(od);
                                }
                            }
                            BuiltinSpriteDraw sd{static_cast<int>(gt.srv_slot), ix, iy, k_hw, hh, k_rot, cr2, cg2, cb2, a, 0};
                            push_icon_sprite(sd);
                        } else {
                            InstanceData ic{};
                            ic.x = ix; ic.y = iy;
                            ic.rot_rad = (ilist[k].bs == BS_TWIRL || ilist[k].bs == BS_SWIRL_BLUE)
                                             ? static_cast<float>(ilist[k].rot * (PI / 180.0)) : icon_rot;
                            ic.half_w = R; ic.half_h = R;
                            ic.shape_type = 3.0f;
                            ic.corner_r = ilist[k].id;
                            ic.r = ilist[k].r; ic.g = ilist[k].g; ic.b = ilist[k].b; ic.a = a;
                            out.push_back(ic);
                        }
                    }
                }
            }

            // 贴图 run：这块砖写在 [slot0, out.size()) 这段槽位上（含投影/本体/图标），
            // 相邻同贴图的砖直接并进上一条，最后每段只需要一次 draw + 一次贴图绑定。
            if (tex_mode) {
                const size_t slot1 = out.size();
                if (slot1 > slot0) {
                    const int32_t tid = cseg ? cseg->tex_index
                                             : (tex_mode ? chart.settings.track_tex_index : 0);
                    const float ts = cseg ? cseg->tex_scale
                                          : (tex_mode ? chart.settings.track_tex_scale : 1.0f);
                    if (!tex_runs_.empty() && tex_runs_.back().e == slot0 &&
                        tex_runs_.back().tex == tid && tex_runs_.back().scale == ts) {
                        tex_runs_.back().e = static_cast<uint32_t>(slot1);
                    } else {
                        tex_runs_.push_back({static_cast<uint32_t>(slot0),
                                             static_cast<uint32_t>(slot1), tid, ts});
                    }
                }
            }
        };
        // 单线程路径：直接写进主实例数组
        auto emit_tile = [&](size_t idx) {
            OutBuf ob;
            ob.v = &instances_;
            emit_tile_core(ob, idx);
        };

        // 常驻缓存路径的发射：实例数据早在显存里了，这里只决定"哪些砖、按什么顺序画"，
        // 每条输出 4 字节的槽位号（槽位号就是砖下标）。cull 条件必须和 emit_tile_core
        // 里字面一致，否则画出来的砖集合和旧路径会有差别。
        struct SlotBuf {
            uint32_t* p = nullptr;
            uint32_t* e = nullptr;
            size_t n = 0;
            void push_back(uint32_t v) { if (p < e) { *p++ = v; ++n; } }
            size_t size() const { return n; }
        };
        bool compact_ok = false;   // 紧凑剔除数组是否可用（进缓存路径时构建）
        auto emit_slot_core = [&](SlotBuf& out, size_t idx) {
            if (idx >= n_tiles) return;   // 6.306：同上，最后一格是真砖，必须发射
            if (compact_ok) {
                const uint8_t f = tc_flags_[idx];
                if ((f & 1u) && hide_midspin) return;
                if ((f & 2u) == 0) return;
                if (tc_cx_[idx] - cam_x > cull_hx || cam_x - tc_cx_[idx] > cull_hx) return;
                if (tc_cy_[idx] - cam_y > cull_hy || cam_y - tc_cy_[idx] > cull_hy) return;
            } else {
                if (pf_dist > 0 && idx >= static_cast<size_t>(pf_dist)) {
                    __builtin_prefetch(&chart.tiles[idx - static_cast<size_t>(pf_dist)], 0, 1);
                }
                const Tile& t = chart.tiles[idx];
                if (t.is_midspin && hide_midspin) return;
                if (t.scale <= 0.001f || t.opacity <= 0.001f) return;
                if (std::abs(t.x - cam_x) > cull_hx || std::abs(t.y - cam_y) > cull_hy) return;
            }
            if (out.size() >= tile_budget) { budget_blocked = true; return; }
            out.push_back(static_cast<uint32_t>(idx));
        };

        // 空间包围盒裁剪 + "从当前砖所在块向两侧扩展"的绘制顺序。
        // 顺序很关键：这种立体螺旋谱的谱尾会折回到视口里，如果从谱尾倒序画，
        // 实例预算会全花在远端那一段上，镜头正下方反而是空的（屏幕上半条带、下半空）。
        const size_t BS = BLK_SZ;
        const size_t SUB = BLK_SUB;
        const bool use_blocks = blocks_ok;
        // MoveTrack 会把砖平移出它原本所在的块，块级包围盒要按最大位移放宽，
        // 不然被移进视口的那一段会被块级剔除直接丢掉（逐砖剔除用的是移动后的位置，仍然准）
        double blk_pad = 0.0;
        if (tile_vfx_active) {
            for (const auto& mv : vfx_.active_moves) {
                blk_pad = std::max(blk_pad, std::hypot(static_cast<double>(mv.dx), static_cast<double>(mv.dy)));
            }
        }
        const double bmax_x = cam_x + cull_hx + blk_pad;
        const double bmin_x = cam_x - cull_hx - blk_pad;
        const double bmax_y = cam_y + cull_hy + blk_pad;
        const double bmin_y = cam_y - cull_hy - blk_pad;
        size_t dbg_est = 0;
        if (use_blocks) {
            const size_t nblk2 = chart.tile_blocks2.size();
            // 候选块 = 所有与视口相交的块（不再按“离当前砖索引的距离”提前 break）。
            // 螺旋谱在同一个视口里会叠很多圈，如果只收索引上靠近当前砖的块，
            // 屏幕上就只剩当前所在的那一条带子，上下两侧全是黑的。
            struct Cand { size_t lo, hi; float d2; };
            std::vector<Cand> cands;
            cands.reserve(1024);
            // 饱和分支专用：按 d2 的精确升序做两趟 16 位计数排序（O(n)，等价 std::sort）。
            // d2 是非负 float，其 IEEE 位模式对非负数就是数值序，所以直接拿位模式当 key。
            auto radix_sort_by_d2 = [](std::vector<Cand>& v) {
                const size_t n = v.size();
                if (n < 2) return;
                std::vector<uint32_t> key(n);
                for (size_t i = 0; i < n; ++i) {
                    uint32_t b = 0;
                    std::memcpy(&b, &v[i].d2, sizeof(b));
                    key[i] = b;
                }
                std::vector<Cand> tmp(n);
                std::vector<uint32_t> tkey(n);
                std::vector<uint32_t> cnt(65537);
                for (int pass = 0; pass < 2; ++pass) {
                    const int shift = pass * 16;
                    std::fill(cnt.begin(), cnt.end(), 0u);
                    for (size_t i = 0; i < n; ++i) ++cnt[((key[i] >> shift) & 0xFFFFu) + 1];
                    for (size_t i = 1; i <= 65536; ++i) cnt[i] += cnt[i - 1];
                    for (size_t i = 0; i < n; ++i) {
                        const uint32_t d = cnt[(key[i] >> shift) & 0xFFFFu]++;
                        tmp[d] = v[i];
                        tkey[d] = key[i];
                    }
                    v.swap(tmp);
                    key.swap(tkey);
                }
            };
            // 视口内的 4096 砖大块 / 视口外扩一圈的"预取环"大块。
            // 预取环是为了把显存上传摊平：只补视口内的块，相机动得快时某一帧会突然
            // 冒出几十上百个新块（一帧几百 MB 的 PCIe 拷贝 + CPU 写映射内存），
            // 那一帧能卡 20ms 以上，声音都会断。提前按环带补，每帧的量就基本恒定。
            std::vector<uint32_t> view_b2, pref_b2;
            view_b2.reserve(1024);
            pref_b2.reserve(2048);
            // 候选块 = 所有与视口相交的块（不再按“离当前砖索引的距离”提前 break）。
            // 螺旋谱在同一个视口里会叠很多圈，如果只收索引上靠近当前砖的块，
            // 屏幕上就只剩当前所在的那一条带子，上下两侧全是黑的。
            // 先用 4096 砖大块粗筛，整块不在视口内就一次跳掉 16 个小组。
            // 视口内的小组规模 = 砖数/256，最多几千个，排序是微秒级；
            // 真正的性能坑是每帧重建 Twirl 奇偶表（已改缓存），不是这里。
            size_t est = 0;
            const double t_blk0 = prof ? prof_now_ms() : 0.0;
            // 预取环外扩比例（1.0 = 关闭预取）。实测这台机器上开环带反而更慢：
            // 环带每帧都要新生成 20+ 块（约 10 万砖）却大多用不上，p50 从 2.9ms 涨到 5.6ms。
            static const double tc_pref_k = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_TC_PREF");
                if (!s) return 1.0;
                const double v = std::atof(s);
                return v > 1.0 ? v : 1.0;
            }();
            const double pmax_x = cam_x + (cull_hx + blk_pad) * tc_pref_k;
            const double pmin_x = cam_x - (cull_hx + blk_pad) * tc_pref_k;
            const double pmax_y = cam_y + (cull_hy + blk_pad) * tc_pref_k;
            const double pmin_y = cam_y - (cull_hy + blk_pad) * tc_pref_k;
            for (size_t b2 = 0; b2 < nblk2; ++b2) {
                const Chart::TileBlock& p2 = chart.tile_blocks2[b2];
                if (p2.maxx < bmin_x || p2.minx > bmax_x ||
                    p2.maxy < bmin_y || p2.miny > bmax_y) {
                    if (prof) { g_prof.counters[2]++; g_prof.counters[3]++; }
                    // 视口外的块不进候选，但如果落在预取环里就记下来（只影响上传，不影响出图）
                    if (tc_pref_k > 1.0 && !(p2.maxx < pmin_x || p2.minx > pmax_x ||
                                             p2.maxy < pmin_y || p2.miny > pmax_y)) {
                        pref_b2.push_back(static_cast<uint32_t>(b2));
                    }
                    continue;
                }
                view_b2.push_back(static_cast<uint32_t>(b2));
                const size_t sub_lo = b2 * SUB;
                const size_t sub_hi = std::min(nblk, sub_lo + SUB);
                for (size_t b = sub_lo; b < sub_hi; ++b) {
                    const Chart::TileBlock& bb = chart.tile_blocks[b];
                    if (bb.maxx < bmin_x || bb.minx > bmax_x ||
                        bb.maxy < bmin_y || bb.miny > bmax_y) {
                        if (prof) { g_prof.counters[2]++; g_prof.counters[3]++; }
                        continue;
                    }
                    if (prof) g_prof.counters[2]++;
                    const size_t hi0 = std::min(N, (b + 1) * BS);
                    const size_t lo0 = b * BS;
                    // Fade 时间窗：把候选区间裁到"当前时间下真的有 alpha"的那一段，
                    // 窗外的砖连取数都不用做（见 vis_lo/vis_hi 那段注释）。
                    const size_t lo = vis_win_ok ? std::max(lo0, vis_lo) : lo0;
                    const size_t hi = vis_win_ok ? std::min(hi0, vis_hi) : hi0;
                    if (hi <= lo) continue;
                    const float dx = static_cast<float>(0.5 * (bb.minx + bb.maxx) - cam_x);
                    const float dy = static_cast<float>(0.5 * (bb.miny + bb.maxy) - cam_y);
                    cands.push_back({ lo, hi, dx * dx + dy * dy });
                    est += hi - lo;
                }
            }
            dbg_est = est;
            t_scan = prof ? prof_now_ms() - t_blk0 : 0.0;
            // 视口里有多少块砖就扩到多大：不设人为上限，否则缩得远一点屏幕就缺轨。
            // 每块砖最多产生 2 个实例（砖体 + 投影），实例缓冲按这个上限算，
            // 免得 est 是砖数、预算却是实例数，一半的屏幕被预算挡下（用户看到的"下半张黑"）。
            const size_t inst_need = (tile_lod_simple ? est : est * 2) + 8192;
            if (inst_need > inst_cap_) {
                ensure_inst_capacity(std::min(inst_need, MAX_INSTANCES_HARD));
                tile_budget = (inst_cap_ > 6144) ? (inst_cap_ - 6144) : inst_cap_;
            }
            const bool saturated = est > tile_budget && !tiles_off;
            if (EngineConfig::get().raw("HYPERORBIT_LODDBG") && frame_idx < 6)
                std::fprintf(stderr, "[LODdbg] tiles_off=%d est=%zu budget=%zu ppu=%.3f ov_clamped=%d ov_on=%d\n",
                             tiles_off ? 1 : 0, est, tile_budget, px_per_unit, ov_clamped_ ? 1 : 0, overview_on ? 1 : 0);
            // ---------- 远景 LOD（块级合并）----------
            // 拉远超过默认视角、逐砖又超预算时，原来整屏只画概览位图（EX4096 就是一块灰板，
            // 折线走向全丢）。改成按块合并：一个块（256 砖）画一根"代表砖"，
            // 颜色 = 块内砖均色、方向 = 相邻块中心的连线、长度 = 块 bbox，
            // 仍然走砖管线（同一套 VS/PS/光照/贴图），所以密集谱能看出原来的折线走向。
            // 块数还超预算时退一级到超块（4096 砖），保证全谱均匀覆盖而不是只铺镜头附近。
            // 只在 tiles_off（超出默认视角）时启用：1.0 视角永远走原逐砖路径，像素零变化。
            // 触发条件：超出默认视角（tiles_off）并且"逐砖不划算"——要么候选数顶到预算，
            // 要么砖已经小到亚像素（<0.35px/格，此时每块 256 砖占不到 7px²，
            // 逐砖只能糊成一片，块级合并看不出区别，却省掉几十万实例）。
            const bool lod_wanted = !EngineConfig::get().raw("HYPERORBIT_LOD_OFF") &&
                                    tiles_off && (est > tile_budget || px_per_unit < 0.35);
            if (lod_wanted) {
                ensure_block_avgs(chart);
                path_order_ok = false;
                double lod_area = 0.0;
                float lod_maxext = 0.0f;
                auto blk_c = [&](size_t b, float& x, float& y) {
                    const Chart::TileBlock& t = chart.tile_blocks[b];
                    x = 0.5f * static_cast<float>(t.minx + t.maxx);
                    y = 0.5f * static_cast<float>(t.miny + t.maxy);
                };
                auto emit_lod = [&](const Chart::TileBlock& bb, uint32_t col, float dx, float dy) {
                    if (budget_blocked) return;
                    if (instances_.size() >= tile_budget) { budget_blocked = true; return; }
                    // 一个块 = 一块"填满自己 bbox 的纯色板"：
                    //   quad 的 half_ext 就是对 block bbox（PS 不裁切，但光栅化只画 quad 内部），
                    //   sc 取到"砖体在两个轴上都盖住 quad"的程度，多出来的部分自然被 quad 边界切掉，
                    //   于是每块砖 = 精确的 bbox 矩形、颜色 = 块内砖均色 ⇒ 块与块严丝合缝拼成整谱。
                    // （PS: L = 0.505*sc、w = 0.2754*sc，所以要 max(hw/0.505, hh/0.2754)。）
                    const float hw = std::max(0.55f, 0.5f * static_cast<float>(bb.maxx - bb.minx) + 0.10f);
                    const float hh = std::max(0.55f, 0.5f * static_cast<float>(bb.maxy - bb.miny) + 0.10f);
                    const float ang = (std::fabs(dx) + std::fabs(dy) > 1e-6f) ? std::atan2(dy, dx) : 0.0f;
                    InstanceData in{};
                    in.x = 0.5f * static_cast<float>(bb.minx + bb.maxx);
                    in.y = 0.5f * static_cast<float>(bb.miny + bb.maxy);
                    // 两条臂反向（d1 = ang、d2 = ang+π）⇒ PS 走"直行砖"分支，砖体是 ±L × ±w 的矩形，
                    // 两个方向都盖满 quad，多出来的被 quad 边界切掉。
                    in.rot_rad = ang + 3.14159265f;
                    in.half_w = hw;
                    in.half_h = hh;
                    // Standard（style 0）+ 未踩位：砖面 = 轨道色 × 大理石贴图（与原版砖面同一套材质）。
                    // 块级合并把每块砖的"端面暗带 + 砖缝"平均没了，实测比逐砖略亮：
                    // 1920×1080 EX4096 t=53 带区 mean 142.7（LOD）vs 127.4（逐砖）≈ ×0.89，
                    // 这里乘回去，拉远后的整体明度与原画面一致。
                    in.shape_type = -32.0f;
                    in.corner_r = std::max(hw / 0.5050f, hh / 0.2754f);
                    in.in_rot_rad = ang;
                    const float kLodSeam = 0.89f;
                    in.r = (((col >> 16) & 255u) / 255.0f) * kLodSeam;
                    in.g = (((col >> 8) & 255u) / 255.0f) * kLodSeam;
                    in.b = ((col & 255u) / 255.0f) * kLodSeam;
                    in.a = 1.0f;
                    in.br = in.bg = in.bb = in.ba = 0.0f;
                    instances_.push_back(in);
                    ++dbg_tiles_;
                    lod_area += 4.0 * static_cast<double>(hw) * static_cast<double>(hh);
                    lod_maxext = std::max(lod_maxext, std::max(hw, hh));
                };
                const size_t nb_vis = cands.size();
                // 两档：0 = 块(256 砖) / 1 = 中块(16 块 = 4096 砖)。
                // 中块是从 cands 里按 `lo >> (TILE_BLOCK_SHIFT+4)` 合并出来的，和块档共用同一份视口剔除与
                // Fade 时间窗 —— 所以它只画"当前真的有 alpha"的区段。
                // （原来块数超预算时退到 chart.tile_blocks2 那一支：那份索引本身就是 4096 砖，
                //   粒度跟中块相同，却按视口的 4096 砖大块整块发射、不看 Fade 窗 ⇒ 会把整块里
                //   此刻已经不显示（alpha=0）的砖也按块均色满不透明地铺出来。这里直接去掉那一支。）
                size_t nb_mid = 0;
                {
                    size_t last = size_t(-1);
                    for (const auto& c : cands) {
                        const size_t m = (c.lo >> Chart::TILE_BLOCK_SHIFT) >> 4;
                        if (m != last) { ++nb_mid; last = m; }
                    }
                }
                int lvl = 0;
                // 什么时候用中块：① 块数顶到实例预算（否则会一路丢砖）；② 块 quad 数超过 20 万
                // （每实例 64B，20 万实例 ≈ 12.8MB/帧过 PCIe，60fps 就是 768MB/s，明显不划算；
                //   到这个量级块 quad 本身已经 1~2px，合并成 4~8px 的中块在观感上几乎无差）。
                // 没有触发就永远走块档 —— 块档 bbox 贴得最紧、形状最准（实测 Singularity 整谱：
                // 块档 51M 面积、中块档 322M 面积，中块会把密集圈糊成实心方块，所以不能默认合并）。
                const size_t kLodMidQuadHint = 200000;
                if ((nb_vis > tile_budget || nb_vis > kLodMidQuadHint) && nb_mid <= tile_budget) lvl = 1;
                if (const char* lv = EngineConfig::get().raw("HYPERORBIT_LOD_LVL")) {
                    const int f = std::atoi(lv);
                    if (f >= 0 && f <= 1) lvl = f;
                }
                size_t lod_drop = 0;
                if (lvl == 0) {
                    for (size_t i = nb_vis; i-- > 0;) {
                        const size_t b = cands[i].lo >> Chart::TILE_BLOCK_SHIFT;
                        if (b >= chart.tile_blocks.size() || !blk_cnt_[b]) continue;
                        float cx, cy, px, py, nx, ny;
                        blk_c(b, cx, cy);
                        if (b > 0) blk_c(b - 1, px, py); else { px = cx; py = cy; }
                        if (b + 1 < chart.tile_blocks.size()) blk_c(b + 1, nx, ny); else { nx = cx; ny = cy; }
                        emit_lod(chart.tile_blocks[b], blk_avg_[b], nx - px, ny - py);
                        if (budget_blocked) { lod_drop += i; break; }
                    }
                } else {   // lvl == 1：中块（16 块 = 4096 砖）
                    auto mid_c = [&](size_t m, float& x, float& y) {
                        const Chart::TileBlock& t = blk16_box_[m];
                        x = 0.5f * static_cast<float>(t.minx + t.maxx);
                        y = 0.5f * static_cast<float>(t.miny + t.maxy);
                    };
                    size_t last_mid = size_t(-1);
                    for (size_t i = nb_vis; i-- > 0;) {
                        const size_t m = (cands[i].lo >> Chart::TILE_BLOCK_SHIFT) >> 4;
                        if (m == last_mid) continue;
                        last_mid = m;
                        if (m >= blk16_box_.size() || !blk16_cnt_[m]) continue;
                        float cx, cy, px, py, nx, ny;
                        mid_c(m, cx, cy);
                        if (m > 0) mid_c(m - 1, px, py); else { px = cx; py = cy; }
                        if (m + 1 < blk16_box_.size()) mid_c(m + 1, nx, ny); else { nx = cx; ny = cy; }
                        emit_lod(blk16_box_[m], blk16_avg_[m], nx - px, ny - py);
                        if (budget_blocked) { lod_drop += i; break; }
                    }
                }
                if (prof && lod_drop) {
                    std::fprintf(stderr, "[LOD] 块级预算顶到上限，剩余 %zu 个%s块未画（inst=%zu）\n",
                                 lod_drop, lvl == 1 ? "中" : "", instances_.size());
                }
                if (EngineConfig::get().raw("HYPERORBIT_LODDBG")) {
                    std::fprintf(stderr, "[LOD] 本帧 quad=%zu 档=%s 可见块=%zu 中块=%zu 总面积=%.0f 最大半径=%.1f (屏幕面积=%.0f)\n",
                                 instances_.size() - tile_base, lvl == 0 ? "0-块" : "1-中块",
                                 nb_vis, nb_mid, lod_area, lod_maxext,
                                 static_cast<double>(width_ * height_));
                }
            } else if (tiles_off) {
                // 拉远了但砖不多（小谱 / 整谱一屏）：照常逐砖画，概览位图只当底盘。
                // 旧行为是这里直接不画砖、整屏交给概览层，稀疏谱那条线几乎看不见。
                path_order_ok = false;
                for (size_t k = N; k-- > 0;) {
                    emit_tile(k);
                    if (budget_blocked) break;
                }
            } else if (saturated) {
                // 上限硬顶时（超过 MAX_INSTANCES_HARD）按“块中心离镜头多远”由近及远铺。
                // 排序键 d2 是非负 float，IEEE 位模式对非负数与数值同序，所以两趟 16 位计数排序
                // 就是它的精确升序（等价 std::sort，但是 O(n)）——原来 std::sort 在这条分支上
                // 实测 48ms，是加载/相机突变那一帧的唯一大卡顿。
                path_order_ok = false;
                static const bool sort_std = EngineConfig::get().raw("HYPERORBIT_SORTSTD") != nullptr;
                if (sort_std) {
                    std::sort(cands.begin(), cands.end(),
                              [](const Cand& a, const Cand& b) { return a.d2 < b.d2; });
                } else {
                    radix_sort_by_d2(cands);
                }
                for (const auto& c : cands) {
                    for (size_t idx = c.lo; idx < c.hi; ++idx) {
                        emit_tile(idx);
                        if (budget_blocked) break;
                    }
                    if (budget_blocked) break;
                }
            } else {
                // 原版砖块层级是索引越小越靠上（FloorMeshOld.cs:52 sortingOrder = 1000 - index*2 + 1），
                // 所以从谱尾往谱头发射：谱头最后画 = 压在最上面。事件图标紧跟所属砖块入队，
                // 前后遮挡自然跟着反过来。
                // 候选块本来就是按 b2 升序、块内 b 升序 push 进去的，lo 天然单调递增；
                // 所以"按 lo 降序"不需要排序，整体 reverse 就等价（O(n) 而不是 O(n log n)）。
                // 只有将来某处往 cands 里乱序追加时，才回退到真正的 sort。
                static const bool sort_old = EngineConfig::get().raw("HYPERORBIT_SORTOLD") != nullptr;
                bool lo_ascending = true;
                for (size_t i = 1; i < cands.size(); ++i) {
                    if (cands[i].lo <= cands[i - 1].lo) { lo_ascending = false; break; }
                }
                if (lo_ascending && !sort_old) {
                    std::reverse(cands.begin(), cands.end());
                } else {
                    std::sort(cands.begin(), cands.end(),
                              [](const Cand& a, const Cand& b) { return a.lo > b.lo; });
                }
                t_sort = prof ? prof_now_ms() - t_blk0 - t_scan : 0.0;

                // ---------- 常驻砖实例缓存 ----------
                // 砖的实例数据只取决于谱面（世界坐标、尺寸、颜色、角度），和相机/缩放无关。
                // 远景砖海（ppu<4，无图标/无色波/无 vfx）时，35 万条 × 64B = 23MB 每帧过一遍
                // PCIe 完全是白费：改成"砖下标即槽位"，第一次进视口时上传一次，之后每帧只传
                // 槽位表（4 字节/条）。绘制顺序、每个实例的字节都和旧路径一致。
                {
                    static const bool tc_off = EngineConfig::get().raw("HYPERORBIT_TCACHE_OFF") != nullptr;
                    if (EngineConfig::get().raw("HYPERORBIT_TCDBG")) {
                        std::fprintf(stderr,
                                     "[TCache] gate off=%d ready=%d lod=%d icons=%d wave=%d vfx=%d anim=%d\n",
                                     tc_off ? 1 : 0, tile_cache_ready_ ? 1 : 0,
                                     tile_lod_simple ? 1 : 0, icons_on ? 1 : 0,
                                     color_wave ? 1 : 0, tile_vfx_active ? 1 : 0, anim_on ? 1 : 0);
                    }
                    if (!tc_off && tile_cache_ready_ && tile_lod_simple && !icons_on &&
                        (!color_wave || lut_color_ok) && !tile_vfx_active && !anim_on && !seg_mode) {
                        // 紧凑数组在换谱后的第一帧就建好了（见 n_tiles 定义处），这里只确认可用
                        compact_ok = (tc_compact_n_ == n_tiles && tc_cx_.size() == n_tiles);
                        const size_t BLK_BIG = BS * SUB;   // 4096 砖一个大块（= 256KB 实例数据）
                        const size_t n_big = (n_tiles + BLK_BIG - 1) / BLK_BIG;
                        if (blk_up_chart_ != n_tiles) {
                            blk_up_.assign(n_big, 0);
                            blk_up_chart_ = n_tiles;
                        }
                        // 1) 上传队列：视口内的块最优先，其次预取环。
                        //    两种情况分开处理，避免"边补块边退回旧路径"把一帧的活干两份：
                        //    · 视口缺的块本帧一次补得完（<= tc_up_cap）：全补掉，本帧直接用缓存画；
                        //    · 补不完（刚跳进一个新区域，要补几百块）：本帧只补一小批（tc_up_fill），
                        //      整帧退回旧路径照常出图。这样新区域是"smooth 地填"，不是三帧 25ms 的尖峰。
                        static const size_t tc_up_cap = [] {
                            const char* s = EngineConfig::get().raw("HYPERORBIT_TC_UPBLK");
                            if (!s) return static_cast<size_t>(256);
                            long long v = std::atoll(s);
                            if (v < 1) v = 1;
                            if (v > 4096) v = 4096;
                            return static_cast<size_t>(v);
                        }();
                        static const size_t tc_up_fill = [] {
                            const char* s = EngineConfig::get().raw("HYPERORBIT_TC_FILLBLK");
                            if (!s) return static_cast<size_t>(32);
                            long long v = std::atoll(s);
                            if (v < 1) v = 1;
                            if (v > 4096) v = 4096;
                            return static_cast<size_t>(v);
                        }();
                        cache_pending.clear();
                        size_t view_need = 0;
                        for (uint32_t b : view_b2) {
                            if (b < blk_up_.size() && blk_up_[b] != 1) ++view_need;
                        }
                        const size_t quota = (view_need <= tc_up_cap) ? tc_up_cap : tc_up_fill;
                        size_t view_queued = 0;
                        for (uint32_t b : view_b2) {
                            if (b >= blk_up_.size() || blk_up_[b] == 1) continue;
                            if (cache_pending.size() >= quota) continue;
                            blk_up_[b] = 2;
                            cache_pending.push_back(b);
                            ++view_queued;
                        }
                        for (uint32_t b : pref_b2) {
                            if (cache_pending.size() >= tc_up_cap) break;
                            if (b >= blk_up_.size() || blk_up_[b] != 0) continue;
                            blk_up_[b] = 2;
                            cache_pending.push_back(b);
                        }
                        // 2) 一帧最多补 blk_stage_cap_ 块：超了就整帧退回旧路径（宁可慢，不许缺砖）
                        auto tc_trans = [&](D3D12_RESOURCE_STATES a, D3D12_RESOURCE_STATES b) {
                            D3D12_RESOURCE_BARRIER tb{};
                            tb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                            tb.Transition.pResource = tile_cache_vram_;
                            tb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                            tb.Transition.StateBefore = a;
                            tb.Transition.StateAfter = b;
                            cmd_->ResourceBarrier(1, &tb);
                        };
                        // 显存里的实例平时是 VS 的 SRV，本帧要往里写就得先转成 COPY_DEST
                        tc_trans(D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
                                 D3D12_RESOURCE_STATE_COPY_DEST);
                        // 本帧要补的块只要能全部塞进暂存区，本帧就能直接用缓存绘制：
                        // CopyBufferRegion 记在绘制之前，同一条命令列表里先拷后画，数据是有效的。
                        // （之前要求"本帧没有新块"才敢用，结果相机一动就永远命中不了。）
                        // 视口内的块只要本帧全都排进了上传队列（拷贝记在绘制之前，同一条
                        // 命令列表里先拷后画，数据一定有效），本帧就能直接用缓存绘制。
                        // 视口块装不进本帧限额（急速甩镜头）才退回旧路径，宁可慢一帧也不缺砖。
                        bool ok = (view_queued == view_need) && cache_pending.size() <= blk_stage_cap_;
                        if (EngineConfig::get().raw("HYPERORBIT_TCDBG")) {
                            std::fprintf(stderr, "[TCache] pending=%zu cap=%zu view=%zu/%zu ok=%d\n",
                                         cache_pending.size(), blk_stage_cap_, view_queued,
                                         view_need, ok ? 1 : 0);
                        }
                        // 装不下就只补前 blk_stage_cap_ 块（本帧仍走旧路径，下一帧接着补）；
                        // 装得下就一次补完，本帧直接用缓存画。
                        {
                            const unsigned nb = static_cast<unsigned>(
                                std::min<size_t>(cache_pending.size(), blk_stage_cap_));
                            for (size_t i = nb; i < cache_pending.size(); ++i) {
                                blk_up_[cache_pending[i]] = 0;
                            }
                            cache_pending.resize(nb);
                        }
                        // 暂存区按帧切片：这一帧写自己那片，GPU 还在拷上一帧那片也不会被覆盖
                        const UINT64 stage_off = static_cast<UINT64>(frame_idx) *
                                                 (blk_stage_cap_ + 1) * 4096ull * sizeof(InstanceData);
                        uint8_t* stage_slice = blk_stage_mapped_ + stage_off;
                        if (!cache_pending.empty()) {
                            const unsigned nb = static_cast<unsigned>(cache_pending.size());
                            const unsigned w = std::min<unsigned>(nb, 6u);                            run_parallel(w, [&](unsigned t) {
                                g_par_worker = true;
                                for (unsigned i = t; i < nb; i += w) {
                                    const size_t b = cache_pending[i];
                                    const size_t lo = b * BLK_BIG;
                                    const size_t hi = std::min(n_tiles, lo + BLK_BIG);
                                    InstanceData* dst = reinterpret_cast<InstanceData*>(
                                        stage_slice + static_cast<size_t>(i) * BLK_BIG * sizeof(InstanceData));
                                    std::memset(dst, 0, (hi - lo) * sizeof(InstanceData));
                                    // 槽位 = 砖下标，所以每条必须写到自己的固定位置：
                                    // emit 会跳过中旋隐藏/透明砖，顺序写会让后面所有砖整体错位。
                                    // （远景路径 tile_lod_simple 恒真，一块砖最多产出一条实例。）
                                    for (size_t idx = lo; idx < hi; ++idx) {
                                        OutBuf gb;
                                        gb.p = dst + (idx - lo);
                                        gb.e = gb.p + 1;
                                        emit_tile_core(gb, idx, true, -1, lut_color_ok && lut_len_ > 0);
                                    }
                                }
                            });
                            for (unsigned i = 0; i < nb; ++i) {
                                const size_t b = cache_pending[i];
                                const size_t lo = b * BLK_BIG;
                                const size_t hi = std::min(n_tiles, lo + BLK_BIG);
                                cmd_->CopyBufferRegion(tile_cache_vram_, lo * sizeof(InstanceData),
                                                       blk_stage_,
                                                       stage_off + static_cast<UINT64>(i) * BLK_BIG * sizeof(InstanceData),
                                                       (hi - lo) * sizeof(InstanceData));
                                blk_up_[b] = 1;
                            }
                            // 诊断：留一份"应该出现在显存里"的字节，帧末回读对比
                            static const bool tc_verify = EngineConfig::get().raw("HYPERORBIT_TC_VERIFY") != nullptr;
                            if (tc_verify && !tc_verify_done_) {
                                const size_t b0 = cache_pending[0];
                                const size_t lo0 = b0 * BLK_BIG;
                                const size_t hi0 = std::min(n_tiles, lo0 + BLK_BIG);
                                tc_verify_block_ = b0;
                                tc_verify_bytes_.assign(stage_slice,
                                    stage_slice + (hi0 - lo0) * sizeof(InstanceData));
                            }
                        }
                        // 3) 进度高亮（1.25 倍）只有当前这一块砖有，写进静态槽会留到永远：
                        //    每帧单独重写这一条，离开时把上一条恢复成 1.0。
                        const size_t boost_base = static_cast<size_t>(blk_stage_cap_) * BLK_BIG;
                        auto rewrite_one = [&](size_t idx, int64_t boost_idx, size_t stage_slot) {
                            if (idx >= n_tiles) return;
                            const size_t b = idx / BLK_BIG;
                            if (b >= blk_up_.size() || blk_up_[b] != 1) return;
                            InstanceData* dst = reinterpret_cast<InstanceData*>(
                                stage_slice + stage_slot * sizeof(InstanceData));
                            OutBuf gb;
                            gb.p = dst;
                            gb.e = dst + 1;
                            emit_tile_core(gb, idx, true, boost_idx, lut_color_ok && lut_len_ > 0 && boost_idx < 0);
                            if (gb.n == 1) {
                                cmd_->CopyBufferRegion(tile_cache_vram_, idx * sizeof(InstanceData),
                                                       blk_stage_,
                                                       stage_off + static_cast<UINT64>(stage_slot) * sizeof(InstanceData),
                                                       sizeof(InstanceData));
                            }
                        };
                        const int64_t cur_t = (ap.cur_tile < n_tiles)
                                                  ? static_cast<int64_t>(ap.cur_tile) : -1;
                        if (boost_slot_prev_ >= 0 && boost_slot_prev_ != cur_t) {
                            rewrite_one(static_cast<size_t>(boost_slot_prev_), -1, boost_base);
                        }
                        if (cur_t >= 0) rewrite_one(static_cast<size_t>(cur_t), cur_t, boost_base + 1);
                        boost_slot_prev_ = cur_t;
                        tc_trans(D3D12_RESOURCE_STATE_COPY_DEST,
                                 D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);

                        // 4) 槽位表：砖块段的发射只剩"剔除 + 记下标"
                        if (ok) {
                            unsigned nt2 = 1;
                            if (cands.size() > 64 && est > 20000) {
                                const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
                                nt2 = std::clamp<unsigned>(hw, 2u, 6u);
                                if (nt2 > static_cast<unsigned>(cands.size() / 16)) {
                                    nt2 = std::max(1u, static_cast<unsigned>(cands.size() / 16));
                                }
                                if (nt2 > NT_MAX) nt2 = NT_MAX;
                            }
                            std::vector<size_t> bnd(nt2 + 1, 0);
                            {
                                size_t total = 0;
                                for (const auto& c : cands) total += c.hi - c.lo;
                                size_t acc = 0, seg = 0;
                                for (size_t i = 0; i < cands.size() && seg < nt2; ++i) {
                                    acc += cands[i].hi - cands[i].lo;
                                    if (acc >= total * (seg + 1) / nt2) bnd[++seg] = i + 1;
                                }
                                while (seg < nt2) bnd[++seg] = cands.size();
                            }
                            std::vector<size_t> need2(nt2, 0);
                            size_t reserve2 = 0;
                            for (unsigned t = 0; t < nt2; ++t) {
                                size_t n = 0;
                                for (size_t i = bnd[t]; i < bnd[t + 1]; ++i) n += cands[i].hi - cands[i].lo;
                                need2[t] = n;
                                reserve2 += n;
                            }
                            if (reserve2 <= tile_slots_cap_) {
                                uint32_t* slots_base = tile_slots_mapped_ +
                                                       static_cast<size_t>(frame_idx) * tile_slots_cap_;
                                size_t acc = 0;
                                for (unsigned t = 0; t < nt2; ++t) {
                                    cache_slot_phys[t] = acc;
                                    acc += need2[t];
                                }
                                const double t_slot0 = prof ? prof_now_ms() : 0.0;
                                run_parallel(nt2, [&](unsigned t) {
                                    g_par_worker = true;
                                    SlotBuf sb;
                                    sb.p = slots_base + cache_slot_phys[t];
                                    sb.e = sb.p + need2[t];
                                    for (size_t i = bnd[t]; i < bnd[t + 1]; ++i) {
                                        for (size_t k = cands[i].hi; k-- > cands[i].lo;) {
                                            emit_slot_core(sb, k);
                                        }
                                    }
                                    cache_slot_cnt[t] = sb.n;
                                });
                                if (prof) {
                                    dbg_slot_ms_ = prof_now_ms() - t_slot0;
                                    dbg_par_emit_ = dbg_slot_ms_;
                                    dbg_par_merge_ = 0.0;
                                }
                                cache_slot_end = acc;
                                cache_parts = nt2;
                                cache_total = 0;
                                for (unsigned t = 0; t < nt2; ++t) cache_total += cache_slot_cnt[t];
                                if (EngineConfig::get().raw("HYPERORBIT_TCDBG")) {
                                    for (unsigned t = 0; t < nt2; ++t) {
                                        const uint32_t* s = slots_base + cache_slot_phys[t];
                                        std::fprintf(stderr,
                                                     "[TCache] part%u phys=%zu cnt=%zu slot0=%u slotN=%u\n",
                                                     t, cache_slot_phys[t], cache_slot_cnt[t],
                                                     cache_slot_cnt[t] ? s[0] : 0u,
                                                     cache_slot_cnt[t] ? s[cache_slot_cnt[t] - 1] : 0u);
                                    }
                                }
                                cache_used = true;
                                tile_extra = 0;
                                tile_parts_used = 0;
                                tile_phys_end = tile_base;
                                tile_span = 0;
                                tile_direct = false;
                                dbg_par_ = static_cast<int>(nt2);
                            }
                        }
                    }
                }

                if (!cache_used) {
                    // 视口里几十万块砖时，逐砖发射是唯一的热点（其余分段都是微秒级）。
                    // 这种时候砖只有一两个像素，既没有事件图标（icons_on 要求 ppu>=9）也没有
                    // 砖体 vfx，每块砖就是一条互不相关的实例 —— 可以按候选块切成若干段，
                    // 各线程分别写进自己的数组，最后按原顺序拼起来。
                    // 输出顺序、每个字节都和单线程一致，只是不再一条线程算 36 万次。
                    const bool par_ok = !tex_mode && !icons_on && !budget_blocked &&
                                    cands.size() > 64 && est > 20000 &&
                                    (tile_lod_simple ? est : est * 2 + 1024) <= tile_budget;
                unsigned nt = 1;
                if (par_ok) {
                    static const unsigned par_env = [] {
                        const char* e = EngineConfig::get().raw("HYPERORBIT_PAR");
                        return e ? static_cast<unsigned>(std::atoi(e)) : 0u;
                    }();
                    // 这台机器（i5-9400F，6 核 6 线程）：去掉"写内存"之后发射只剩读，
                    // 实测 6 条最快（4.07ms），4 条要 4.82ms，7 条以上超订直接崩到 25ms。
                    // 所以默认吃满物理核，上限 6。
                    const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
                    nt = par_env ? par_env : std::clamp<unsigned>(hw, 2u, 6u);
                    if (nt > static_cast<unsigned>(cands.size() / 16)) {
                        nt = std::max(1u, static_cast<unsigned>(cands.size() / 16));
                    }
                }
                if (nt > 1) {
                    dbg_par_ = static_cast<int>(nt);
                    // 按砖数把候选块均分成 nt 段（保持段内连续，段间顺序不变）
                    std::vector<size_t> bnd(nt + 1, 0);
                    {
                        size_t total = 0;
                        for (const auto& c : cands) total += c.hi - c.lo;
                        size_t acc = 0, seg = 0;
                        bnd[0] = 0;
                        for (size_t i = 0; i < cands.size() && seg < nt; ++i) {
                            acc += cands[i].hi - cands[i].lo;
                            if (acc >= total * (seg + 1) / nt) bnd[++seg] = i + 1;
                        }
                        while (seg < nt) bnd[++seg] = cands.size();
                    }
                    std::vector<size_t> need(nt, 0);
                    size_t reserve = 0;
                    for (unsigned t = 0; t < nt; ++t) {
                        size_t n = 0;
                        for (size_t i = bnd[t]; i < bnd[t + 1]; ++i) n += cands[i].hi - cands[i].lo;
                        need[t] = n;
                        reserve += n;
                    }
                    // 直接把实例写进这一帧的 GPU 映射内存，省掉"先写内存再整段拷到 WC 内存"
                    // （那一步 23MB，实测 2.0~2.3ms，而且 PCIe 带宽是死的、多线程也压不下去）。
                    // 每段按最坏情况预留槽位（剔除只会变少不会变多），段间因此可能有空洞，
                    // 绘制时按段分别下发 SetGraphicsRootShaderResourceView + DrawInstanced。
                    const size_t tail_now = instances_.size() - tile_base;
                    const bool direct = (EngineConfig::get().raw("HYPERORBIT_EMITBUF") == nullptr) &&
                                        inst_mapped_ != nullptr && nt <= NT_MAX &&
                                        tile_base + reserve + tail_now + 6144 <= inst_cap_;
                    const double t_par0 = prof ? prof_now_ms() : 0.0;
                    if (direct) {
                        InstanceData* fdst = reinterpret_cast<InstanceData*>(
                            inst_mapped_ + static_cast<size_t>(frame_idx) * inst_cap_ * sizeof(InstanceData));
                        // 物理位置按“最坏情况”紧凑排下去（段间可能留空洞）；
                        // 逻辑起点 tile_cum 要等发射完拿到各段实际条数再算。
                        size_t acc = tile_base;
                        for (unsigned t = 0; t < nt; ++t) {
                            tile_phys[t] = acc;
                            acc += need[t];
                        }
                        run_parallel(nt, [&](unsigned t) {
                            g_par_worker = true;
                            OutBuf ob;
                            ob.p = fdst + tile_phys[t];
                            ob.e = ob.p + need[t];
                            for (size_t i = bnd[t]; i < bnd[t + 1]; ++i) {
                                for (size_t k = cands[i].hi; k-- > cands[i].lo;) {
                                    emit_tile_core(ob, k);
                                }
                            }
                            tile_cnt[t] = ob.n;
                        });
                        tile_phys_end = acc;
                        tile_direct = true;
                        tile_cum[0] = 0;
                        for (unsigned t = 0; t < nt; ++t) tile_cum[t + 1] = tile_cum[t] + tile_cnt[t];
                        tile_extra = tile_cum[nt];
                    } else {
                        if (par_buf_.size() < nt) par_buf_.resize(nt);
                        std::vector<std::vector<InstanceData>>& parts = par_buf_;
                        for (unsigned t = 0; t < nt; ++t) {
                            parts[t].clear();          // 容量跨帧保留
                            if (parts[t].capacity() < need[t]) parts[t].reserve(need[t]);
                        }
                        run_parallel(nt, [&](unsigned t) {
                            g_par_worker = true;
                            auto& dst = parts[t];
                            OutBuf ob;
                            ob.v = &dst;
                            for (size_t i = bnd[t]; i < bnd[t + 1]; ++i) {
                                for (size_t k = cands[i].hi; k-- > cands[i].lo;) {
                                    emit_tile_core(ob, k);
                                }
                            }
                        });
                        tile_cum[0] = 0;
                        for (unsigned t = 0; t < nt; ++t) {
                            tile_cnt[t] = parts[t].size();
                            tile_phys[t] = tile_base + tile_cum[t];
                            tile_cum[t + 1] = tile_cum[t] + tile_cnt[t];
                        }
                        tile_phys_end = tile_base + tile_cum[nt];
                        tile_direct = false;
                        tile_extra = tile_cum[nt];
                    }
                    const double t_par1 = prof ? prof_now_ms() : 0.0;
                    tile_parts_used = nt;
                    if (prof) { dbg_par_emit_ = t_par1 - t_par0; dbg_par_merge_ = 0.0; }
                } else {
                    for (const auto& c : cands) {
                        for (size_t k = c.hi; k-- > c.lo;) {
                            emit_tile(k);
                            if (budget_blocked) break;
                        }
                        if (budget_blocked) break;
                    }
                }
                }   // if (!cache_used)
            }
        } else {
            for (size_t k = end; k-- > start && !budget_blocked && !tiles_off;) {
                emit_tile(k);
            }
        }

        // 砖块实例到此为止（后面接拖尾/行星等，仍用默认砖面贴图）
        tex_tiles_end = instances_.size();

        // 中旋砖最后追加：保证它在同位置的邻砖之上完整可见
        if (!mid_defer.empty()) {
            instances_.insert(instances_.end(), mid_defer.begin(), mid_defer.end());
        }

        // HORB0075：Hold 摆线丝带顶点生成（ADOFAI/HoldShader + scrHoldRenderer.cs）
        if (!tiles_off && builtin_sprites_[BS_HOLD_TEX].res && n_tiles >= 2) {
            const int64_t now_ns = static_cast<int64_t>(hud.time_sec * 1e9);
            const size_t h_lo = (n_tiles <= 2048) ? 0 : start;
            const size_t h_hi = (n_tiles <= 2048) ? (n_tiles - 1) : std::min(end, n_tiles - 1);
            auto wrap360_d = [](double d) {
                double r = std::fmod(d, 360.0);
                return (r < 0.0) ? (r + 360.0) : r;
            };
            auto live_tile_state = [&](size_t ti, double& ox, double& oy, float& osc, float& oop) {
                const Tile& tt = chart.tiles[ti];
                ox = tt.x; oy = tt.y; osc = tt.scale; oop = tt.opacity;
                uint32_t tc = tt.track_color;
                uint8_t ts = tt.track_style;
                float tg = 1.0f; bool vr = false;
                apply_tile_vfx(vfx_, static_cast<int32_t>(ti), ox, oy, osc, oop, tc, ts, &tg, &vr);
            };
            for (size_t idx = h_lo; idx < h_hi; ++idx) {
                const Tile& st = chart.tiles[idx];
                if (st.hold_length < 0 || st.is_midspin) continue;
                const Tile& hd = chart.tiles[idx > 0 ? idx - 1 : 0];
                const Tile& tl = chart.tiles[idx + 1];

                double hx = 0, hy = 0, sx = 0, sy = 0, tx = 0, ty = 0;
                float hsc = 1.0f, ssc = 1.0f, tsc = 1.0f;
                float hop = 1.0f, sop = 1.0f, top = 1.0f;
                live_tile_state(idx > 0 ? idx - 1 : 0, hx, hy, hsc, hop);
                live_tile_state(idx, sx, sy, ssc, sop);
                live_tile_state(idx + 1, tx, ty, tsc, top);
                if ((hop <= 0.001f || hsc <= 0.001f) && (top <= 0.001f || tsc <= 0.001f)) continue;

                const double min_x = std::min({hx, sx, tx}) - 2.0;
                const double max_x = std::max({hx, sx, tx}) + 2.0;
                const double min_y = std::min({hy, sy, ty}) - 2.0;
                const double max_y = std::max({hy, sy, ty}) + 2.0;
                if (max_x < cam_x - cull_hx || min_x > cam_x + cull_hx ||
                    max_y < cam_y - cull_hy || min_y > cam_y + cull_hy) continue;

                const double exit_deg = static_cast<double>(st.angle_deg);
                const double exit_rad = exit_deg * (PI / 180.0);
                const double entry_deg = (idx > 0) ? wrap360_d(static_cast<double>(hd.angle_deg) + 180.0) : 180.0;
                const double entry_rad = entry_deg * (PI / 180.0);
                const double dir_chir = (st.chir >= 0) ? -1.0 : 1.0;
                double ang_moved = (dir_chir < 0.0) ? wrap360_d(entry_deg - exit_deg) : wrap360_d(exit_deg - entry_deg);
                if (ang_moved < 1e-3) ang_moved = 360.0;
                const double total_deg = ang_moved + static_cast<double>(st.hold_length) * 360.0;
                const double angle_len = total_deg * (PI / 180.0);

                const int num_segs = std::clamp(static_cast<int>(std::floor(100.0 * total_deg / 360.0)), 4, 2400);
                const double end_cx = tx - std::cos(exit_rad);
                const double end_cy = ty - std::sin(exit_rad);

                const uint32_t voff = static_cast<uint32_t>(hold_verts_.size());
                const float kHalfHoldWidth = 0.5f * (0.4f / 1.5f); // HoldShader _HoldWidth=0.4 (1.5 world/tile)
                for (int s = 0; s <= num_segs; ++s) {
                    const double frac = static_cast<double>(s) / static_cast<double>(num_segs);
                    const double ang = entry_rad + dir_chir * angle_len * frac;
                    const double ca = std::cos(ang), sa = std::sin(ang);
                    const double cx = sx + (end_cx - sx) * frac;
                    const double cy = sy + (end_cy - sy) * frac;
                    const float hw = kHalfHoldWidth * (hsc + (tsc - hsc) * static_cast<float>(frac));
                    const float al = hop + (top - hop) * static_cast<float>(frac);
                    const float v_uv = static_cast<float>(s) / 100.0f;
                    hold_verts_.push_back({static_cast<float>(cx + (1.0 - hw) * ca), static_cast<float>(cy + (1.0 - hw) * sa), 0.0f, v_uv, al});
                    hold_verts_.push_back({static_cast<float>(cx + (1.0 + hw) * ca), static_cast<float>(cy + (1.0 + hw) * sa), 1.0f, v_uv, al});
                }

                float comp = 0.0f;
                if (now_ns >= tl.t_ns) comp = 1.0f;
                else if (now_ns > st.t_ns && tl.t_ns > st.t_ns) {
                    comp = static_cast<float>(static_cast<double>(now_ns - st.t_ns) / static_cast<double>(tl.t_ns - st.t_ns));
                }
                const bool orb_red = (st.pivot_parity == 1);
                const float fr = orb_red ? 1.0f : 0.0f;
                const float fg = 0.0f;
                const float fb = orb_red ? 0.0f : 1.0f;
                hold_draws_.push_back({voff, static_cast<uint32_t>((num_segs + 1) * 2), comp, static_cast<float>(angle_len), fr, fg, fb, 1.0f});

                // landingAnimation（showHoldTiming）：尾砖收缩白环（scrHoldRenderer.cs:350-380）
                if ((st.hold_flags & 1) != 0 && builtin_sprites_[BS_PLANET_RING].res && comp > 0.0f && comp < 1.0f) {
                    const float early_frac = static_cast<float>(std::min(1.0, (2.0 * PI) / std::max(angle_len, 1e-5)));
                    const float p = std::clamp(comp / early_frac - (1.0f / early_frac - 1.0f), 0.0f, 1.0f);
                    const float rad_tiles = (1.8f + (0.3f - 1.8f) * (p * p)) / 1.5f;
                    const float alp = 1.0f - (1.0f - p) * (1.0f - p);
                    const GpuTexture& rg = builtin_sprites_[BS_PLANET_RING];
                    world_sprites_.push_back({static_cast<int>(rg.srv_slot), static_cast<float>(tx), static_cast<float>(ty),
                                              rad_tiles, rad_tiles, 0.0f, 1.0f, 1.0f, 1.0f, alp, 0});
                }
            }
        }

        // 6.306：原版**终点门**（用户："我连终点砖影子都没看见呢"）。
        //   SRC: scrLevelMaker.cs:412 `scrFloor5.isportal = j == text.Length-1 && gameworld`
        //        scrLevelMaker.cs:552 另一分支同样 `isportal = true`
        //        scrFloor.cs:1523 SpawnPortalParticles() → Instantiate(gc.animatedPortalPrefab)
        //   一切数值都取**运行时 prefab 真值**（temp\beat10s_portal\portal.txt，由 Mod
        //   dumpportal=1 直接把末砖组件打出来，不靠截图量）：
        //     tileSize = 1.5000（世界单位/砖）
        //     portalGlow : sprite=tiles_portal_circle_new_outer 256² ppu=290
        //                  color=(0.584,0.211,0.877,1.0)  order=506  bounds=0.8828×0.8828
        //     portalParticles: order=507（粒子，暂不画）
        //     cap        : sprite=tiles_portal_cap_slight_glow 256² ppu=290
        //                  color=(0.960,0.960,0.960,1.0) order=508  bounds=0.8828×0.8828
        //     topGlow    : order=515（= 砖 505 + 10）⇒ 门在砖之上、点亮光晕之下
        //   半边长按 bound 算 0.8828/1.5/2 = 0.29427 砖 —— 这对 portalGlow 成立（它的
        //   texRect = 255.92/256，画面正好铺满 quad）。但 cap 是**紧致裁切**的贴图：
        //   spriteRect 256²（bound 0.8828 世界）而 m_RD.textureRect = 176.85×175.85，
        //   ppu 290 ⇒ 实际画面只有 176.85/290/1.5 = 0.40655 砖（=65 px 一档，与原版
        //   13.90 帧实测 cap 盘直径 65 px 吻合）。我们 assets 里那张 PNG 是已裁好的
        //   177×176，若按 0.29427 铺 quad 会把画面撑大 256/176.85 = 1.45 倍，白盘
        //   盖满紫环 → 所以 cap 半边长取 176.85/290/1.5/2 = 0.20327。
        //   （数值全部由 UnityPy 读 sprite 的 m_Rect / textureRect / ppu 得出，非截图试参）
        //   绘制顺序：这里 push 进 world_sprites_，而点亮光晕是 6852 行才追加到 world_sprites_
        //   末尾的 ⇒ 门排在光晕之前，正好对应 order 506/508 < 515。
        if (!EngineConfig::get().raw("HYPERORBIT_NOPORTAL") && !chart.tiles.empty() &&
            builtin_sprites_[BS_PORTAL_CAP].res) {
            const float ex = static_cast<float>(chart.tiles.back().x);
            const float ey = static_cast<float>(chart.tiles.back().y);
            if (builtin_sprites_[BS_PORTAL_GLOW].res) {
                const GpuTexture& rg = builtin_sprites_[BS_PORTAL_GLOW];
                world_sprites_.push_back({static_cast<int>(rg.srv_slot), ex, ey, 0.29427f, 0.29427f,
                                          0.0f, 0.584f, 0.211f, 0.877f, 1.0f, 0});
            }
            const GpuTexture& cg = builtin_sprites_[BS_PORTAL_CAP];
            world_sprites_.push_back({static_cast<int>(cg.srv_slot), ex, ey, 0.20327f, 0.20327f,
                                      0.0f, 0.960f, 0.960f, 0.960f, 1.0f, 0});
        }
        // 单线程原地发射（tile_extra == 0）时砖块实例就躺在 instances_ 里，
        // 槽位映射必须是恒等（tile_phys_end == tile_base）。以前这里没归位，
        // tile_phys_end 还留着初始 0，于是尾巴整体往前偏一格：
        //   draw_inst_slots(tile_phys_end + (e - tt), s1 - e) = (e - 1, s1 - e)
        // 中间项会被相邻区间重复画一次（看不出来），但**每帧最后一条实例永远画不出来**。
        // HUD 里最后压的那条实例正是 Total 数字的"本体"，于是最后一位只剩黑色阴影。
        if (tile_extra == 0 && tile_phys_end < tile_base) tile_phys_end = tile_base;
        tile_span = tile_phys_end - tile_base;

        const size_t tiles_out = cache_used
                                     ? cache_total
                                     : static_cast<size_t>(instances_.size() - inst_before) + tile_extra;
        dbg_tiles_ = tiles_out;
        // 记下“真正需要多少实例”，下一帧用它判断预算够不够（真被挡下过就记成超预算）
        last_tile_need_ = dbg_tiles_ + (budget_blocked ? 8192 : 0);
        dbg_full_ = budget_blocked;
        dbg_ov_ = overview_on;        // On-tile event icons (prefer original ADOFAI sprites, fallback to SDF)
        if (EngineConfig::get().raw("HYPERORBIT_DBG2")) {
            std::fprintf(stderr,
                         "[Tiles] ppu=%.2f half_w=%.1f half_h=%.1f cull_r=%.1f budget=%zu est=%zu drawn=%lld scanned=%lld blocks_hit=%lld blocks_skip=%lld ov=%d ovwant=%d blk=%d (%zu/%zu %zu) cache=%d/%zu\n",
                         px_per_unit, units_half_w, units_half_h, cull_r, tile_budget, dbg_est,
                         static_cast<long long>(tiles_out),
                         g_prof.counters[0], g_prof.counters[2], g_prof.counters[3],
                         overview_on ? 1 : 0, overview_wanted_ ? 1 : 0,
                         blocks_ok ? 1 : 0, chart.tile_blocks.size(), chart.tile_blocks2.size(), nblk,
                         cache_used ? 1 : 0, cache_total);
        }
        if (prof) {
            g_prof.counters[1] += static_cast<long long>(tiles_out);
        }
        const double t_tileloop = prof ? prof_now_ms() : 0.0;
        // Orbit ring
        t_seg_tiles = prof ? prof_now_ms() : 0.0;
        if (prof && EngineConfig::get().raw("HYPERORBIT_DBG2")) {
            std::fprintf(stderr,
                         "[Tiles]  seg total=%.2f reset=%.2f pre=%.2f vfx=%.2f loop=%.2f icons=%.2f par=%d emit=%.2f merge=%.2f scan=%.2f sort=%.2f\n",
                         t_seg_tiles - t_fence, t_reset - t_fence, t_prevfx - t_clears,
                         t_vfx - t_prevfx, t_tileloop - t_vfx, t_seg_tiles - t_tileloop, dbg_par_,
                         dbg_par_emit_, dbg_par_merge_, t_scan, t_sort);
        }
        if (prof) {
            g_prof.last_t = hud.time_sec;
            g_prof.seg_reset += t_reset - t_fence;
            g_prof.seg_barrier += t_bar - t_reset;
            g_prof.seg_clears += t_c1 - t_bar;
            g_prof.seg_c2 += t_c2 - t_c1;
            g_prof.seg_c3 += t_clears - t_c2;
            g_prof.seg_pre += t_prevfx - t_clears;
            g_prof.seg_vfx += t_vfx - t_prevfx;
            g_prof.seg_scan += t_scan;
            g_prof.seg_sort += t_sort;
            g_prof.seg_pemit += dbg_par_emit_;
            {
                const double dv = t_vfx - t_prevfx;
                if (dv > g_prof.vfx_max) g_prof.vfx_max = dv;
                if (dv > 0.15) g_prof.vfx_slow++;
            }
            g_prof.seg_tileloop += t_tileloop - t_vfx;
            g_prof.seg_icons += t_seg_tiles - t_tileloop;
        }
        const bool planet_old = EngineConfig::get().raw("HYPERORBIT_PLANETOLD") != nullptr;
        // HYPERORBIT_NOPLANET=1：整颗行星与拖尾都不画（对拍时排除行星，只看砖/装饰层）
        const bool no_planet = EngineConfig::get().raw("HYPERORBIT_NOPLANET") != nullptr;
        const float orb_r = vfx_.orbit_radius;

        // 原版 scrRing（temp\adofai_src\scrRing.cs）：每颗行星自己带一圈 LineRenderer 细虚线环
        // （white-ring.png，24 段、gap 0.4），颜色 = 该行星颜色，alpha = 1 × 0.4。
        // 它不是画在双星枢轴上的实心圆 —— 旧的枢轴环整段删掉，改到 add_planet 里逐行星画。

        // 原版行星 = tex_planetRed/Blue 本体贴图 + glow.png 光晕 + 上面那圈同色虚线环
        // 尺寸按 deg0_rc 逐像素实测（1080p、1 砖 = 162 px）：本体直径 0.506 砖（82 px）、虚线环半径 0.772 砖（125 px）
        auto add_planet = [&](double px, double py, float pscale, float r, float g, float b, int tex_bs,
                              int ring_idx = -1) {
            if (no_planet) return;
            const float body_r = 0.3867f * pscale;
            if (planet_old) {
                if (builtin_sprites_[BS_PLANET].res) {
                    const GpuTexture& pg = builtin_sprites_[BS_PLANET];
                    float fpx = static_cast<float>(px);
                    float fpy = static_cast<float>(py);
                    if (vfx_.bloom_intensity > 0.05f) {
                        float ba = std::clamp(vfx_.bloom_intensity * 0.22f, 0.0f, 0.55f);
                        overlay_sprites_.push_back({
                            static_cast<int>(pg.srv_slot), fpx, fpy, 0.78f * pscale, 0.78f * pscale, 0.0f,
                            std::min(1.0f, r * 0.6f + vfx_.bloom_color[0] * 0.4f),
                            std::min(1.0f, g * 0.6f + vfx_.bloom_color[1] * 0.4f),
                            std::min(1.0f, b * 0.6f + vfx_.bloom_color[2] * 0.4f), ba, 1
                        });
                    }
                    overlay_sprites_.push_back({static_cast<int>(pg.srv_slot), fpx, fpy, 0.44f * pscale, 0.44f * pscale, 0.0f, r, g, b, 1.0f, 1});
                    overlay_sprites_.push_back({static_cast<int>(pg.srv_slot), fpx, fpy, 0.24f * pscale, 0.24f * pscale, 0.0f,
                                              std::min(1.0f, r * 0.45f + 0.55f),
                                              std::min(1.0f, g * 0.45f + 0.55f),
                                              std::min(1.0f, b * 0.45f + 0.55f), 0.65f, 1});
                    return;
                }
            } else if (builtin_sprites_[BS_PLANET_BODY].res && tex_bs < 0) {
                const GpuTexture& bg = builtin_sprites_[BS_PLANET_BODY];
                // 原版预制体：SpriteRenderer size = 0.7733 砖（直径），world sprite 路径要再乘 0.5
                float hs = 0.5f * body_r;
                overlay_sprites_.push_back({
                    static_cast<int>(bg.srv_slot),
                    static_cast<float>(px), static_cast<float>(py),
                    hs, hs, 0.0f, r, g, b, 1.0f, 0
                });
                return;
            }
            // 虚线轨道环（scrRing）：6.292 按源码重写。
            //   SRC: scrRing.cs UpdateScale —— `localScale = scalePercent * targetScale / planet.scale`，
            //        targetScale = scrController.tileSize（Switch(chosen) 里乘 currfloor.radiusScale），
            //        即**环的半径就是一块砖的尺寸 = 场上两颗球的间距**（不是固定 0.679 砖）。
            //   SRC: scrRing.cs Switch —— chosen ? 1 : 0，DOTween 线性 0.1 s；未 chosen 会缩到 0（消失）。
            //   ⇒ 站在砖上的那颗行星展开虚线圈，另一颗用 0.1 s 缩掉。
            if (builtin_sprites_[BS_PLANET_RING].res && ring_idx >= 0) {
                const float pct = (ring_idx < 3) ? ring_scale_[ring_idx] : 0.0f;
                if (pct > 0.01f) {
                    const GpuTexture& rg = builtin_sprites_[BS_PLANET_RING];
                    // 贴图里头 dash 环半径 217 / 半幅 223，故 ×(223/217) 后屏幕半径 = orbit_radius（实测原版 162 px、砖距 163 px）。
                    const float rh = static_cast<float>(vfx_.orbit_radius) * pct * (223.0f / 217.0f);
                    world_sprites_.push_back({
                        static_cast<int>(rg.srv_slot),
                        static_cast<float>(px), static_cast<float>(py),
                        rh, rh, static_cast<float>(-ring_rot_deg_ * (PI / 180.0)), r, g, b, 0.34f, 0
                    });
                }
            }
            // glow.png 光晕（原版 PlanetRenderer.glow，按行星色着色）。
            // 必须走 world_sprites_：overlay 批次会按贴图槽排序，光晕一旦排到本体之上就会把球洗白。
            if (builtin_sprites_[BS_PLANET_GLOW].res) {
                const GpuTexture& gg = builtin_sprites_[BS_PLANET_GLOW];
                const float gh = 0.50f * pscale;
                world_sprites_.push_back({
                    static_cast<int>(gg.srv_slot),
                    static_cast<float>(px), static_cast<float>(py),
                    gh, gh, 0.0f, r, g, b, 0.45f, 1
                });
            }
            // 本体：原版贴图，sprite.color = white（EnableDefaultFireAndIceColor 里写死）
            if (tex_bs >= 0 && builtin_sprites_[tex_bs].res) {
                const GpuTexture& pg = builtin_sprites_[tex_bs];
                const float hs = 0.253f * pscale;
                // planet_red_shaded / planet_blue_shaded 贴图自身已预乘 0.70，恒定反补 1/0.70 恢复满亮度
                const float p_unshade = (tex_bs == BS_PLANET_RED || tex_bs == BS_PLANET_BLUE)
                                            ? (1.0f / 0.70f) : 1.0f;
                overlay_sprites_.push_back({
                    static_cast<int>(pg.srv_slot),
                    static_cast<float>(px), static_cast<float>(py),
                    hs, hs, 0.0f, p_unshade, p_unshade, p_unshade, 1.0f, 0
                });
                return;
            }
            InstanceData p{};
            p.x = static_cast<float>(px);
            p.y = static_cast<float>(py);
            p.half_w = body_r;
            p.half_h = body_r;
            p.shape_type = 1.0f;
            p.corner_r = body_r;
            p.r = r; p.g = g; p.b = b; p.a = 1.0f;
            instances_.push_back(p);
        };

        bool swap = (ap.pivot_parity == 1);
        // 6.292：scrRing 状态推进（源码口径见 renderer.h 的 ring_scale_ 注释）
        //   scalePercent 0.1 s 线性补间、整圈 30°/s 自转；chosen = 站砖那颗。
        {
            const double dt_ring = (last_ring_time_ < 0.0)
                                       ? 0.0
                                       : std::clamp(hud.time_sec - last_ring_time_, -0.5, 0.25);
            last_ring_time_ = hud.time_sec;
            const bool cw = (ap.bpm >= 0.0);
            if (dt_ring > 0.0 && !hud.paused) ring_rot_deg_ += (cw ? 1.0 : -1.0) * dt_ring * 30.0;
            const float tgt[3] = {swap ? 0.0f : 1.0f, swap ? 1.0f : 0.0f, 0.0f};
            if (dt_ring < 0.0) {                       // 拖进度条/seek：直接归位，不做补间穿越
                ring_scale_[0] = tgt[0];
                ring_scale_[1] = tgt[1];
                ring_scale_[2] = 0.0f;
            } else if (dt_ring > 0.0 && !hud.paused) {
                const float step = static_cast<float>(dt_ring / 0.1);   // DOTween 0.1 s 线性
                for (int k = 0; k < 3; ++k) {
                    float& v = ring_scale_[k];
                    v = (v < tgt[k]) ? std::min(tgt[k], v + step) : std::max(tgt[k], v - step);
                }
            }
        }
        const double orbit_deg_draw = ap.orbit_deg + static_cast<double>(vfx_.planet_rot_deg);
        double rad = orbit_deg_draw * (PI / 180.0);
        double ox_orb = ap.orbit_cx + std::cos(rad) * vfx_.orbit_radius;
        double oy_orb = ap.orbit_cy + std::sin(rad) * vfx_.orbit_radius;

        const double fire_x = swap ? ox_orb : ap.pivot_x;
        const double fire_y = swap ? oy_orb : ap.pivot_y;
        const double ice_x  = swap ? ap.pivot_x : ox_orb;
        const double ice_y  = swap ? ap.pivot_y : oy_orb;
        double rad3 = (orbit_deg_draw + (ap.bpm >= 0.0 ? 120.0 : -120.0)) * (PI / 180.0);
        double grn_x = ap.orbit_cx + std::cos(rad3) * vfx_.orbit_radius;
        double grn_y = ap.orbit_cy + std::sin(rad3) * vfx_.orbit_radius;
        if (EngineConfig::get().raw("HYPERORBIT_PLANETDBG")) {
            std::fprintf(stderr, "[Planet] t=%.4f tile=%zu par=%d piv=(%.4f,%.4f) deg=%.2f fire=(%.4f,%.4f)\n",
                         hud.time_sec, ap.cur_tile, ap.pivot_parity, ap.pivot_x, ap.pivot_y,
                         ap.orbit_deg, fire_x, fire_y);
        }

        // Update planet motion trails
        if (hud.time_sec < last_trail_time_) {
            for (int p = 0; p < 3; ++p) trails_[p].clear();
            last_trail_tile_ = ap.cur_tile;
            feedback_valid_ = false;
        }
        last_trail_time_ = hud.time_sec;

        constexpr double trail_life = 1.0;
        if (!hud.paused) {
            auto push_trail = [&](int p, double px, double py, double t_sec) {
                auto& tr = trails_[p];
                if (!tr.empty()) {
                    double dx = px - tr.back().x;
                    double dy = py - tr.back().y;
                    double dist = std::hypot(dx, dy);
                    if (dist > 3.5) {
                        // PositionTrack jump: push new point without clearing history or bridging across the gap
                        tr.push_back({static_cast<float>(px), static_cast<float>(py), t_sec});
                    } else if (dist >= 0.025) {
                        if (dist > 0.14) {
                            int steps = std::min(3, static_cast<int>(dist / 0.10));
                            double t0 = tr.back().time_sec;
                            float x0 = tr.back().x, y0 = tr.back().y;
                            for (int s = 1; s <= steps; ++s) {
                                double f = static_cast<double>(s) / static_cast<double>(steps + 1);
                                tr.push_back({
                                    static_cast<float>(x0 + dx * f),
                                    static_cast<float>(y0 + dy * f),
                                    t0 + (t_sec - t0) * f
                                });
                            }
                        }
                        tr.push_back({static_cast<float>(px), static_cast<float>(py), t_sec});
                    }
                } else {
                    tr.push_back({static_cast<float>(px), static_cast<float>(py), t_sec});
                }
            };

            if (ap.cur_tile > last_trail_tile_ + 1 && ap.cur_tile < N) {
                size_t span = ap.cur_tile - last_trail_tile_ - 1;
                size_t samples = std::min<size_t>(span, 64);
                for (size_t s = 1; s <= samples; ++s) {
                    size_t k = last_trail_tile_ + (span * s) / (samples + 1);
                    if (k >= N) break;
                    const Tile& tk = chart.tiles[k];
                    if (tk.is_midspin) continue;
                    double kt = static_cast<double>(tk.t_ns) / 1e9;
                    int piv = tk.pivot_parity & 1;
                    int orb = piv ^ 1;
                    push_trail(piv, tk.x, tk.y, kt);
                    double krad = tk.angle_deg * (PI / 180.0);
                    push_trail(orb, tk.x + std::cos(krad), tk.y + std::sin(krad), kt);
                }
            }

            push_trail(0, fire_x, fire_y, hud.time_sec);
            push_trail(1, ice_x, ice_y, hud.time_sec);
            if (ap.planets == 3) {
                push_trail(2, grn_x, grn_y, hud.time_sec);
            } else {
                trails_[2].clear();
            }

            for (int p = 0; p < 3; ++p) {
                auto& tr = trails_[p];
                while (!tr.empty() && (hud.time_sec - tr.front().time_sec) > trail_life) {
                    tr.pop_front();
                }
            }
            last_trail_tile_ = ap.cur_tile;
        }

        const float trail_cols[3][3] = {
            {1.00f, 0.18f, 0.05f},
            {0.11f, 0.19f, 1.00f},
            {0.10f, 0.90f, 0.15f},
        };
        // 6.302：砖体发光盘在这里统一入队 —— 此刻 instances_ 里砖块已经全部发完，
        //   位置取 instances_.size() 就落在"最后一块砖之后、第一条拖尾之前"，
        //   即原版的 topGlow（砖 +10）层级：压砖、不压行星。
        //   砖缓存路径（远景砖海）下砖是 draw_cached_tiles 现画的，改走 world_sprites_
        //   （它在砖块那一段之后、拖尾之前批量下发），顺序同样是"砖 → 发光 → 拖尾/行星"。
        if (!g_lit_glow_draws.empty()) {
            if (path_order_ok && !cache_used) {
                for (const auto& g : g_lit_glow_draws) icon_draws_.emplace_back(instances_.size(), g);
            } else {
                world_sprites_.insert(world_sprites_.end(), g_lit_glow_draws.begin(), g_lit_glow_draws.end());
            }
            g_lit_glow_draws.clear();
        }

        // 踩上末砖（isportal / levelnumber=EndOfLevel）的那一帧，行星就被"收进洞"：
        //   scrPlanet.cs:1151  `if (floor.isportal) controller.OnLandOnPortal(movingToNext, ...)`
        //   scrController.cs:1913 OnLandOnPortal → 玩家从 planetarySystem 里被摘掉
        //   （item.planetarySystem.chosenPlanet = ...SwitchChosen(null)），行星渲染直接消失。
        // 取证（temp\beat10s_end 25 帧，蓝/红像素计数）：12.93 红球还有 3255 px，
        // 13.00（正好是末砖 entryTime）起红蓝全 0 px，一直到 14.20 都是 0。
        // 判据用 ap.cur_tile == 最后一块（=踩上末砖的那一帧），不要用 hud.time_sec
        //   ——那一路是"歌曲时间"，和 tiles[].t_ns（wall 时间）不是同一基准，
        //   实测用它 13.90 判不出来（9.9 s vs 13.0 s），行星照样画在门上。
        // 行星消失后拖尾也一起收（原版画面里 13.00 起连拖尾像素都是 0）。
        // 6.309（用户要求）：走到传送门**不消失行星/拖尾**。
        // 源码依据：scrController.cs:1913 OnLandOnPortal 里只做 scrFlash.Flash(white,0.4) 与 ChangeState(Won)，
        //   没有对 scrPlanet 做 SetActive(false)/隐藏；全工程搜不到 "行星隐藏" 的调用点。
        // 旧行为（6.306 起默认、按 beat10s 原版帧 13.0 之后无蓝像素推的）保留成开关 HYPERORBIT_PORTALEXIT=1。
        const bool entered_portal = EngineConfig::get().raw("HYPERORBIT_PORTALEXIT") && n_tiles > 0 &&
                                    ap.cur_tile + 1 >= n_tiles;
        trail_begin = instances_.size();
        for (int p = 0; p < (no_planet || entered_portal ? 0 : 3); ++p) {
            for (const auto& pt : trails_[p]) {
                if (instances_.size() + tile_span + 4096 >= inst_cap_) break;
                if (std::abs(pt.x - cam.world_x) > cull_r || std::abs(pt.y - cam.world_y) > cull_r) continue;
                double age = std::max(0.0, hud.time_sec - pt.time_sec);
                double life = std::clamp(1.0 - age / trail_life, 0.0, 1.0);
                if (life <= 0.02) continue;
                float r_core = 0.13f * (0.20f + 0.80f * static_cast<float>(life));
                InstanceData td{};
                td.x = pt.x;
                td.y = pt.y;
                td.half_w = r_core * 1.9f;
                td.half_h = r_core * 1.9f;
                td.shape_type = 1.0f;
                td.corner_r = r_core;
                td.r = trail_cols[p][0];
                td.g = trail_cols[p][1];
                td.b = trail_cols[p][2];
                td.a = 0.50f * static_cast<float>(life * life);
                instances_.push_back(td);
            }
        }

        if (!entered_portal) {
            add_planet(fire_x, fire_y, vfx_.planet_scale[0], 1.00f, 0.00f, 0.00f, BS_PLANET_RED, 0);
            add_planet(ice_x, ice_y, vfx_.planet_scale[1], 0.00f, 0.00f, 1.00f, BS_PLANET_BLUE, 1);
            if (ap.planets == 3) {
                add_planet(grn_x, grn_y, vfx_.planet_scale[2], 0.10f, 0.90f, 0.15f, -1, 2);
            }
        }

        // On-tile floating "完美!" judgment popups（无内置限流：越过几块砖就弹几个）
        // 调试开关：HYPERORBIT_NOPOPUP=1 全关判定弹字（截图看砖形时用）
        // show_hud=0（--render RNOHUD=1、--snap 未开 SNAPHUD、F3 隐藏）时也不画：
        // 弹字属于判定 HUD，原版无 HUD 录屏里没有它；留着会污染对比视频的像素统计。
        // 实测：84.0 一帧我们堆了 30+ 个「完美！/太慢！/失误……」，原版同帧 0 个。
        static const bool popup_cull0 = EngineConfig::get().raw("HYPERORBIT_POPUP_CULL0") != nullptr;
        static const bool popup_old = EngineConfig::get().raw("HYPERORBIT_POPUP_OLD") != nullptr;
        static const bool pgdbg = EngineConfig::get().raw("HYPERORBIT_PGDBG") != nullptr;
        // 跳转判定：只看 seek_epoch 变没变（方向键 ±5s / R 重播会让它自增）。
        // 不再用"一帧跨 >64 块"猜：10fps × 100000BPM 一帧就是 166 块，那种猜法会把正常播放全丢掉（T19）。
        const bool seek_frame = (hud.seek_epoch != last_seek_epoch_);
        last_seek_epoch_ = hud.seek_epoch;
        const bool no_popup = (EngineConfig::get().raw("HYPERORBIT_NOPOPUP") != nullptr) || !hud.show_hud;
        if (no_popup || hud.time_sec < last_judge_time_ - 0.05 || ap.cur_tile < last_judge_tile_) {
            popup_clear();
            last_judge_tile_ = ap.cur_tile;
            last_judge_time_ = hud.time_sec;
        }
        if (!no_popup && !hud.paused && ap.cur_tile > last_judge_tile_ && ap.cur_tile < N) {
            size_t lo = last_judge_tile_ + 1;
            size_t hi = ap.cur_tile;
            if (hi >= lo) {
                if (hi >= N) hi = N - 1;
                // 只防御"跳转/拖进度条"造成的病态跨度（一次跨几百万砖），正常播放不受影响
                constexpr size_t kMaxSpawnPerFrame = 262144;
                if (hi - lo + 1 > kMaxSpawnPerFrame) lo = hi + 1 - kMaxSpawnPerFrame;
                // 一帧跨几十万块只可能是跳转（这里只防御 seek_epoch 没覆盖到的病态跨度），
                // 正常播放哪怕 10fps × 100000BPM（一帧 166 块）也照实计入。
                const bool count_this_frame = !seek_frame && (hi - lo + 1) <= 20000;
                int gh[5] = {0, 0, 0, 0, 0};
                double dt_ms = 0.0;
                for (size_t k = lo; k <= hi; ++k) {
                    const Tile& jt = chart.tiles[k];
                    if (k > 0 && chart.tiles[k - 1].is_midspin) continue; // 中旋后 0 时长自动补击不弹判定字
                    // Hide.hideJudgment：这块砖不弹判定字
                    if (!chart.hide_judge_floors.empty() &&
                        std::binary_search(chart.hide_judge_floors.begin(), chart.hide_judge_floors.end(),
                                           static_cast<int32_t>(k))) continue;
                    popup_x_.push_back(static_cast<float>(jt.x));
                    popup_y_.push_back(static_cast<float>(jt.y));
                    popup_t_.push_back(hud.time_sec);
                    const uint8_t gr = judge_grade_for(jt, hud.time_sec, &dt_ms);
                    popup_g_.push_back(gr);
                    if (count_this_frame) {
                        judge_count_[gr]++;
                        // 顶部 Timing Scale 那 9 个计数（TooEarly…Perfect…TooLate）跟判定同源
                        // 原版这里就是 9 个 margin 的直方图；我们之前两边写死 "0"，所以永远"周围 0 计数"。
                        margin_count_[margin_index(dt_ms)]++;
                    }
                    if (pgdbg) gh[gr]++;
                    if (popup_old) {   // 只为 A/B 参照维护一份 deque，默认不开
                        judge_popups_.push_back({static_cast<float>(jt.x), static_cast<float>(jt.y), hud.time_sec});
                    }
                }
                if (pgdbg) {
                    const double d0 = (hud.time_sec - static_cast<double>(chart.tiles[lo].t_ns) * 1e-9) * 1000.0;
                    const double dN = (hud.time_sec - static_cast<double>(chart.tiles[hi].t_ns) * 1e-9) * 1000.0;
                    std::fprintf(stderr, "[PG] t=%.3f n=%zu xp=%d p=%d gr=%d gd=%d m=%d dtlo=%.1f dthi=%.1f\n",
                                 hud.time_sec, hi - lo + 1, gh[0], gh[1], gh[2], gh[3], gh[4], d0, dN);
                }
            }
            last_judge_tile_ = ap.cur_tile;
            last_judge_time_ = hud.time_sec;
            if (hi >= lo) last_grade_ = popup_g_.empty() ? 0 : popup_g_.back();
        }
        constexpr double kJudgeLife = 0.55;
        while (popup_x_.size() > popup_head_ && (hud.time_sec - popup_t_[popup_head_]) > kJudgeLife) {
            ++popup_head_;
        }
        while (popup_old && !judge_popups_.empty() && (hud.time_sec - judge_popups_.front().time_sec) > kJudgeLife) {
            judge_popups_.pop_front();
        }
        // 过期的都堆在数组头部，攒到一半就整体前移一次（每帧 8000 条，纯 push 会让数组一直涨）。
        // 只挪数据、不改数值，弹字的先后顺序不受影响。
        if (popup_head_ >= 65536 && popup_head_ * 2 >= popup_x_.size()) {
            const size_t keep = popup_x_.size() - popup_head_;
            if (keep > 0) {
                std::memmove(popup_x_.data(), popup_x_.data() + popup_head_, keep * sizeof(float));
                std::memmove(popup_y_.data(), popup_y_.data() + popup_head_, keep * sizeof(float));
                std::memmove(popup_t_.data(), popup_t_.data() + popup_head_, keep * sizeof(double));
                std::memmove(popup_g_.data(), popup_g_.data() + popup_head_, keep * sizeof(uint8_t));
            }
            popup_x_.resize(keep);
            popup_y_.resize(keep);
            popup_t_.resize(keep);
            popup_g_.resize(keep);
            popup_head_ = 0;
        }

        t_seg_bodies = prof ? prof_now_ms() : 0.0;
        auto draw_cjk16 = [&](float cx, float cy, float sz, const uint16_t rows[16],
                              float r, float g, float b, float a) {
            auto emit_half = [&](float hx, float hy, int row_off, float cr, float cg, float cb, float ca) {
                if (popup_instances_.size() >= popup_cap_) return;
                uint32_t w0 = static_cast<uint32_t>(rows[row_off + 0]) | (static_cast<uint32_t>(rows[row_off + 1]) << 16);
                uint32_t w1 = static_cast<uint32_t>(rows[row_off + 2]) | (static_cast<uint32_t>(rows[row_off + 3]) << 16);
                uint32_t w2 = static_cast<uint32_t>(rows[row_off + 4]) | (static_cast<uint32_t>(rows[row_off + 5]) << 16);
                uint32_t w3 = static_cast<uint32_t>(rows[row_off + 6]) | (static_cast<uint32_t>(rows[row_off + 7]) << 16);
                InstanceData inst{};
                inst.x = hx;
                inst.y = hy;
                inst.half_w = sz * 0.5f;
                inst.half_h = sz * 0.25f;
                inst.shape_type = 6.0f;
                inst.r = cr; inst.g = cg; inst.b = cb; inst.a = ca;
                std::memcpy(&inst.br, &w0, sizeof(uint32_t));
                std::memcpy(&inst.bg, &w1, sizeof(uint32_t));
                std::memcpy(&inst.bb, &w2, sizeof(uint32_t));
                std::memcpy(&inst.ba, &w3, sizeof(uint32_t));
                popup_instances_.push_back(inst);
            };
            emit_half(cx + 1.5f, cy - sz * 0.25f + 1.5f, 0, 0.0f, 0.0f, 0.0f, 0.85f * a);
            emit_half(cx + 1.5f, cy + sz * 0.25f + 1.5f, 8, 0.0f, 0.0f, 0.0f, 0.85f * a);
            emit_half(cx, cy - sz * 0.25f, 0, r, g, b, a);
            emit_half(cx, cy + sz * 0.25f, 8, r, g, b, a);
        };

        auto draw_excl = [&](float cx, float cy, float cw, float ch, float r, float g, float b, float a) {
            if (popup_instances_.size() + 2 > popup_cap_) return;
            uint32_t b0 = 0, b1 = 0;
            hud_font::pack_glyph('!', b0, b1);
            InstanceData sh{};
            sh.x = cx + 1.5f; sh.y = cy + 1.5f;
            sh.half_w = cw * 0.5f; sh.half_h = ch * 0.5f;
            sh.shape_type = 5.0f;
            sh.r = 0.0f; sh.g = 0.0f; sh.b = 0.0f; sh.a = 0.85f * a;
            std::memcpy(&sh.br, &b0, sizeof(uint32_t));
            std::memcpy(&sh.bg, &b1, sizeof(uint32_t));
            popup_instances_.push_back(sh);

            InstanceData gi{};
            gi.x = cx; gi.y = cy;
            gi.half_w = cw * 0.5f; gi.half_h = ch * 0.5f;
            gi.shape_type = 5.0f;
            gi.r = r; gi.g = g; gi.b = b; gi.a = a;
            std::memcpy(&gi.br, &b0, sizeof(uint32_t));
            std::memcpy(&gi.bg, &b1, sizeof(uint32_t));
            popup_instances_.push_back(gi);
        };

        double cam_rot_rad = cam.rot_deg * (PI / 180.0);
        double cam_cos = std::cos(cam_rot_rad);
        double cam_sin = std::sin(cam_rot_rad);
        // 画一个弹字；返回 true 表示本帧实例缓冲装不下了，要停。
        // do_cull：老实现把可视判定放在发射循环里做，新实现已经在扫描阶段做完了。
        auto popup_body = [&](double jpx, double jpy, double jt, bool do_cull, int grade = 0) -> bool {
            if (popup_instances_.size() + 10 > popup_cap_) return true;
            // 弹字不再走 popup 实例缓冲：这里的点阵只有「完美」两个字（kGlyphWan/kGlyphMei），
            // 别的档只能退回 ASCII 的 PERFECT/GREAT，于是同一屏出现"完美！"和"PERFECT"两套说法。
            // 现在统一改到 2.9 段的真字体纹理（任意汉字），见下面的 kPopupText。
            (void)jpx; (void)jpy; (void)jt; (void)do_cull; (void)grade;
            return false;
            double age = std::max(0.0, hud.time_sec - jt);
            double u = std::clamp(age / kJudgeLife, 0.0, 1.0);
            float alpha = (u > 0.55) ? static_cast<float>(1.0 - (u - 0.55) / 0.45) : 1.0f;
            if (alpha <= 0.02f) return false;

            double wx = jpx - cam_x;
            double wy = jpy - cam_y;
            double ndc_x = (wx * cam_cos + wy * cam_sin) / units_half_w;
            double ndc_y = (-wx * cam_sin + wy * cam_cos) / units_half_h;
            if (do_cull && (std::abs(ndc_x) > 1.15 || std::abs(ndc_y) > 1.15)) return false;

            float pop_scale = (u < 0.14) ? (0.75f + 0.35f * static_cast<float>(u / 0.14))
                                         : ((u < 0.28) ? (1.10f - 0.10f * static_cast<float>((u - 0.14) / 0.14)) : 1.0f);
            float lift = -std::max(18.0f, static_cast<float>(px_per_unit * 0.55))
                         - 26.0f * (1.0f - static_cast<float>((1.0 - u) * (1.0 - u)));
            float sx = static_cast<float>((ndc_x + 1.0) * 0.5 * width_);
            float sy = static_cast<float>((1.0 - ndc_y) * 0.5 * height_) + lift;

            float sz = std::clamp(static_cast<float>(px_per_unit * 0.28), 14.0f, 22.0f) * pop_scale;
            float excl_w = sz * 0.42f;
            float excl_h = sz * 0.88f;
            float gap = sz * 0.12f;
            float total_w = sz * 2.0f + excl_w + gap * 2.0f;
            float x0 = sx - total_w * 0.5f;

            draw_cjk16(x0 + sz * 0.5f, sy, sz, kGlyphWan, 0.36f, 1.0f, 0.45f, alpha);
            draw_cjk16(x0 + sz * 1.5f + gap, sy, sz, kGlyphMei, 0.36f, 1.0f, 0.45f, alpha);
            draw_excl(x0 + sz * 2.0f + gap * 2.0f + excl_w * 0.5f, sy, excl_w, excl_h, 0.36f, 1.0f, 0.45f, alpha);
            return false;
        };

        // 弹字走独立实例缓冲，不跟砖块/ HUD 抢名额。
        // 老写法每帧把 30 万条存活弹字扫两遍（先数可见数定容量、再画），每条都要算一次
        // age/alpha 再做两次双精度除法，实测 5.1ms/帧，是可见窗口里最大的一笔。
        // 现在拆成两步：
        //   ① 只按位置挑出可见的。x/y/t 是三个连续数组（不再逐条穿 std::deque 的块），
        //      而且这一步不算 alpha；
        //   ② 倒序发射，顺序与老代码的 rbegin 一致。
        // 位置的浮点算式原样保留（同样是 cx / units_half_w 与 1.15 比），不引入任何近值改写。
        // 屏外判定从"每砖两次 double 除法"改成"乘界限比较"（压力谱上这里是 33 万条/帧，
        // 两次 double 除法就占了一大半）。差异只可能出现在 |A/w| 与 1.15 相差 1 ulp 的极端
        // 边界上，而那条弹字中心在 1.15 倍视口之外（屏外 15% ≈ 96 px），远大于弹字半径
        // （≤20 px）⇒ 它本来就一个像素都画不到，可见画面完全不变。
        const double popup_lim_w = 1.15 * units_half_w;
        const double popup_lim_h = 1.15 * units_half_h;
        const double t_hA = prof ? prof_now_ms() : 0.0;
        if (popup_old) {
            size_t vis = 0;
            for (const auto& jp : judge_popups_) {
                const double age = std::max(0.0, hud.time_sec - jp.time_sec);
                const double u = std::clamp(age / kJudgeLife, 0.0, 1.0);
                if ((u > 0.55) ? (1.0 - (u - 0.55) / 0.45) <= 0.02 : false) continue;
                const double wx = jp.x - cam_x;
                const double wy = jp.y - cam_y;
                if (std::abs(wx * cam_cos + wy * cam_sin) > popup_lim_w) continue;
                if (std::abs(-wx * cam_sin + wy * cam_cos) > popup_lim_h) continue;
                ++vis;
            }
            const size_t need = vis * 10u + 64u;
            if (need > popup_cap_) {
                ensure_popup_capacity(need < POPUP_MAX_HARD ? need : POPUP_MAX_HARD);
            }
        } else {
            popup_hits_.clear();
            const size_t pn = popup_x_.size();
            const float* px = popup_x_.data();
            const float* py = popup_y_.data();
            const size_t n0 = popup_head_;
            const size_t cnt = (pn > n0) ? (pn - n0) : 0;
            // 存活量在压力谱上是几十万条：单线程扫一遍要 0.5ms+。这里按区间切成几段并行扫，
            // 每段顺序不变、最后按段序拼接 ⇒ popup_hits_ 的内容与顺序跟串行完全一致。
            if (cnt >= 65536) {
                unsigned nt_s = std::clamp<unsigned>(
                    std::max(1u, std::thread::hardware_concurrency()), 2u, 6u);
                if (popup_scan_buf_.size() < nt_s) popup_scan_buf_.resize(nt_s);
                run_parallel(nt_s, [&](unsigned t) {
                    const size_t a = n0 + cnt * t / nt_s, b = n0 + cnt * (t + 1) / nt_s;
                    auto& v = popup_scan_buf_[t];
                    v.clear();
                    for (size_t i = a; i < b; ++i) {
                        const double wx = static_cast<double>(px[i]) - cam_x;
                        const double wy = static_cast<double>(py[i]) - cam_y;
                        if (std::abs(wx * cam_cos + wy * cam_sin) > popup_lim_w) continue;
                        if (std::abs(-wx * cam_sin + wy * cam_cos) > popup_lim_h) continue;
                        v.push_back(static_cast<uint32_t>(i));
                    }
                });
                size_t tot = 0;
                for (unsigned t = 0; t < nt_s; ++t) tot += popup_scan_buf_[t].size();
                popup_hits_.reserve(tot);
                for (unsigned t = 0; t < nt_s; ++t) {
                    popup_hits_.insert(popup_hits_.end(), popup_scan_buf_[t].begin(),
                                       popup_scan_buf_[t].end());
                }
            } else {
                for (size_t i = n0; i < pn; ++i) {
                    const double wx = static_cast<double>(px[i]) - cam_x;
                    const double wy = static_cast<double>(py[i]) - cam_y;
                    if (std::abs(wx * cam_cos + wy * cam_sin) > popup_lim_w) continue;
                    if (std::abs(-wx * cam_sin + wy * cam_cos) > popup_lim_h) continue;
                    popup_hits_.push_back(static_cast<uint32_t>(i));
                }
            }
        }
        // 按当前容量画；画不下（首次进入某片区域、可见弹字暴涨，极少见）就扩容后整帧重画一遍，
        // 两次结果逐字节相同（同一批弹字、同一 alpha、同一位置）。
        for (int attempt = 0;; ++attempt) {
            if (attempt > 0) popup_instances_.clear();
            bool overflow = false;
            if (popup_old) {
                for (auto it = judge_popups_.rbegin(); it != judge_popups_.rend(); ++it) {
                    if (popup_cull0) break;   // 探针：只测扫描成本
                    if (popup_body(it->x, it->y, it->time_sec, true)) {
                        overflow = true;      // 只剩显存保险兜底
                        break;
                    }
                }
            } else {
                for (size_t hi = popup_hits_.size(); hi-- > 0;) {
                    if (popup_cull0) break;   // 探针：只测扫描成本
                    const size_t i = popup_hits_[hi];
                    if (popup_body(static_cast<double>(popup_x_[i]),
                                   static_cast<double>(popup_y_[i]), popup_t_[i], false,
                                   static_cast<int>(popup_g_[i]))) {
                        overflow = true;
                        break;
                    }
                }
            }
            if (!overflow) break;
            const size_t want = std::min<size_t>(
                POPUP_MAX_HARD, std::max<size_t>(popup_cap_ * 2, popup_instances_.size() + 4096));
            if (want <= popup_cap_) break;    // 已经到硬上限，维持"画到装不下为止"
            ensure_popup_capacity(want);
        }
        if (prof) {
            const long long drawn = static_cast<long long>(popup_instances_.size() / 4);
            const long long alive = static_cast<long long>(popup_alive());
            g_prof.counters[6] += drawn;
            if (drawn > g_prof.counters[7]) g_prof.counters[7] = drawn;
            g_prof.counters[8] += alive;
            if (alive > g_prof.counters[9]) g_prof.counters[9] = alive;
        }
        if (prof) g_prof.h_pop += prof_now_ms() - t_hA;
    }

    // ---- 2.9：文字装饰（AddText / SetText / Multitap）：真字体纹理（GDI 光栅化，带 CJK）----
    {
        const double t_hB = prof ? prof_now_ms() : 0.0;
        // 屏幕像素坐标 → 世界坐标（反向套用工旋转）
        // EX4096 上这个 lambda 每帧被调用两万多次，里面的 cos/sin 只依赖相机角度、
        // 在整个帧内是常量，提到外面算一次（结果逐位相同）。
        const double text_rot = cam.rot_deg * (PI / 180.0);
        const double text_cos = std::cos(text_rot);
        const double text_sin = std::sin(text_rot);
        auto px_to_world = [&](float cx, float cy, double& wx, double& wy) {
            const double ndc_x = (static_cast<double>(cx) / width_) * 2.0 - 1.0;
            const double ndc_y = 1.0 - (static_cast<double>(cy) / height_) * 2.0;
            const double lx = ndc_x * units_half_w;
            const double ly = ndc_y * units_half_h;
            wx = cam_x + lx * text_cos - ly * text_sin;
            wy = cam_y + lx * text_sin + ly * text_cos;
        };
        auto emit_text = [&](double wx, double wy, float size_px, const std::string& s,
                             float rot_deg, uint8_t align, float r, float g, float b, float a) {
            if (s.empty() || a <= 0.01f || size_px < 4.0f) return;
            const int rpx = std::clamp(static_cast<int>(std::lround(size_px * 1.3f)), 6, 300);
            UINT tw = 0, th = 0;
            const int slot = ensure_text_texture(s, rpx, frame_idx, &tw, &th);
            if (slot < 0 || th == 0) return;
            const double world_h = static_cast<double>(size_px) / std::max(1.0, px_per_unit);
            const double world_w = world_h * static_cast<double>(tw) / static_cast<double>(th);
            const double off = (align == 1) ? -world_w * 0.5 : (align == 2 ? -world_w : 0.0);
            const double rr = rot_deg * (PI / 180.0);
            const double ox = std::cos(rr) * off, oy = std::sin(rr) * off;
            world_sprites_.push_back({slot, static_cast<float>(wx + ox), static_cast<float>(wy + oy),
                                      static_cast<float>(world_w * 0.5), static_cast<float>(world_h * 0.5),
                                      static_cast<float>(rr), r, g, b, a, 0});
        };
        for (const auto& ti : vfx_.text_items) {
            emit_text(ti.x, ti.y, std::max(6.0f, ti.size_px * static_cast<float>(px_per_unit) / 108.0f),
                      ti.text, ti.rot_deg, ti.align, ti.r, ti.g, ti.b, ti.a);
        }
        for (const auto& tp : chart.taps) {
            if (tp.floor < 0 || static_cast<size_t>(tp.floor) >= N) continue;
            long long d = static_cast<long long>(tp.floor) - static_cast<long long>(ap.cur_tile);
            if (d < -24 || d > 24) continue;
            const Tile& tk = chart.tiles[static_cast<size_t>(tp.floor)];
            std::string s = "x" + std::to_string(static_cast<int>(tp.taps));
            emit_text(tk.x, tk.y, std::max(10.0f, 26.0f * static_cast<float>(px_per_unit) / 108.0f),
                      s, static_cast<float>(cam.rot_deg), 1, 1.0f, 1.0f, 1.0f, 0.9f);
        }
        if (prof) g_prof.h_text += prof_now_ms() - t_hB;
        // 判定弹字：原版 scrHitTextManager/scrHitTextMesh 用 TMP 画 RDString("HitMargin."+margin)，
        // 中文版文案抄自 resources.assets 的语言表：完美！/稍慢！/太慢！/太慢！！/失误……。
        // 旧实现是 1bit 点阵且只有「完美」两个字，掉档只能退回 ASCII 的 PERFECT/GREAT，
        // 一屏上"完美"和"PERFECT"两套说法打架；这里统一改走真字体纹理。
        {
            const double t_hC = prof ? prof_now_ms() : 0.0;
            static const char* kPopupText[5] = {"完美！", "稍慢！", "太慢！", "太慢！！", "失误……"};
            // 颜色：档 0 取原版 colourPerfect —— 从录屏 ov36.png 的文字像素采样到 (247,236,182)，
            // 是偏黄的奶白，不是绿；掉档沿用同一套暖色阶梯（绿→黄→橙→红只留给 Timing Scale 色带）。
            static const float kPopupCol[5][3] = {{0.97f, 0.92f, 0.71f},
                                                  {1.00f, 0.84f, 0.45f},
                                                  {1.00f, 0.66f, 0.30f},
                                                  {1.00f, 0.44f, 0.26f},
                                                  {0.95f, 0.34f, 0.34f}};
            const double prot = cam.rot_deg * (PI / 180.0);
            const double pcam_cos = std::cos(prot);
            const double pcam_sin = std::sin(prot);
            int pg_onscr = 0, pg_draw = 0;
            const size_t nh = popup_hits_.size();
            popup_pre_.resize(nh);
            const double t_x0 = prof ? prof_now_ms() : 0.0;
            unsigned nt = 1;
            if (nh >= 2048) {
                static const unsigned par_env3 = [] {
                    const char* e = EngineConfig::get().raw("HYPERORBIT_PAR");
                    return e ? static_cast<unsigned>(std::atoi(e)) : 0u;
                }();
                const unsigned hw = std::max(1u, std::thread::hardware_concurrency());
                nt = par_env3 ? par_env3 : std::clamp<unsigned>(hw, 2u, 6u);
            }
            // 阶段 A（并行）：只算 alpha / 缩放 / 字号，完全不碰纹理缓存。
            auto do_popup_calc = [&](unsigned wi, unsigned wn) {
                const size_t k0 = nh * wi / wn, k1 = nh * (wi + 1) / wn;
                // 弹字的屏幕像素尺寸**不跟随用户缩放**：ppu 正比于 user_zoom
                // （eff_zoom = max(1,cam.zoom)/user_zoom ⇒ units_half_h ∝ eff_zoom ⇒ ppu ∝ user_zoom），
                // 所以除掉 user_zoom 就回到"用户缩放 1.0 时这张谱自己的 ppu"，即原版相机在自然取景下的像素密度。
                // 于是滚轮/↑↓/Z 只改变可见世界范围，弹字始终是同一档像素大小（14~22px 的老口径不变）；
                // user_zoom == 1.0 时结果与改前逐位相同（零像素差基线靠这个）。
                const float ppu_pop_natural = static_cast<float>(px_per_unit / (user_zoom > 1e-6 ? user_zoom : 1e-6));
                const float sz_base = std::clamp(ppu_pop_natural * 0.28f, 14.0f, 22.0f);
                for (size_t k = k0; k < k1; ++k) {
                    const size_t i = popup_hits_[nh - 1 - k];
                    PopupPre& pr = popup_pre_[k];
                    pr.slot = -1;
                    pr.rpx = -1;
                    const uint8_t g = (popup_g_[i] <= 4) ? popup_g_[i] : 0;
                    const double age = std::max(0.0, hud.time_sec - popup_t_[i]);
                    const double u = std::clamp(age / 0.55, 0.0, 1.0);
                    const float alpha = (u > 0.55) ? static_cast<float>(1.0 - (u - 0.55) / 0.45) : 1.0f;
                    pr.alpha = alpha;
                    pr.g = g;
                    if (alpha <= 0.02f) continue;
                    const float pop_scale = (u < 0.14) ? (0.75f + 0.35f * static_cast<float>(u / 0.14))
                                                       : ((u < 0.28) ? (1.10f - 0.10f * static_cast<float>((u - 0.14) / 0.14)) : 1.0f);
                    const float sz = sz_base * pop_scale;
                    pr.sz_show = sz * 1.25f;
                    // lround 在 -O3 下是 libcall；sz*0.65 恒为正，正数下 (int)(v+0.5f) 与
                    // std::lround(v) 结果完全相同（像素不变），这里换成内联写法省掉调用。
                    const int rpx = static_cast<int>(sz * 0.65f + 0.5f) * 2;
                    pr.rpx = (rpx < 6) ? 6 : ((rpx > 300) ? 300 : rpx);
                }
            };
            if (nt > 1) run_parallel(nt, [&](unsigned t) { do_popup_calc(t, nt); });
            else do_popup_calc(0, 1);
            const double t_x1 = prof ? prof_now_ms() : 0.0;
            // 阶段 B（串行）：按 k 递增（= 旧实现的纹理请求顺序）解析槽位。
            // 同一帧里 (档位, 字号) 只有 5×~20 种组合，用组合表避免两万次哈希查找；
            // “首次遇到才真正创建”，所以纹理创建顺序、槽位分配都与旧实现一致（像素不变）。
            int slot_tab[5][301];
            UINT tw_tab[5][301], th_tab[5][301];
            std::memset(slot_tab, 0xFF, sizeof(slot_tab));
            for (size_t k = 0; k < nh; ++k) {
                PopupPre& pr = popup_pre_[k];
                if (pr.rpx < 0) continue;
                const uint8_t g = static_cast<uint8_t>(pr.g);
                const int rpx = pr.rpx;
                UINT tw = 0, th = 0;
                int slot = slot_tab[g][rpx];
                if (slot < 0) {
                    slot = ensure_text_texture(kPopupText[g], rpx, frame_idx, &tw, &th);
                    slot_tab[g][rpx] = slot;
                    tw_tab[g][rpx] = tw;
                    th_tab[g][rpx] = th;
                } else {
                    tw = tw_tab[g][rpx];
                    th = th_tab[g][rpx];
                }
                if (slot < 0 || th == 0) { pr.rpx = -1; continue; }
                pr.slot = slot;
                pr.tw = tw;
                pr.th = th;
                ++pg_onscr;
                ++pg_draw;
            }
            const double t_x2 = prof ? prof_now_ms() : 0.0;
            if (prof) { g_prof.pop_a += t_x1 - t_x0; g_prof.pop_b += t_x2 - t_x1; }
            // 阶段 2（并行）：只做屏幕→世界坐标与写 sprite。每条写自己的下标，
            // 最后按原顺序压缩掉无效项，绘制顺序不变。
            if (pg_draw > 0) {
                const size_t base = world_sprites_.size();
                world_sprites_.resize(base + nh);
                BuiltinSpriteDraw* outp = world_sprites_.data() + base;
                auto do_popup_chunk = [&](unsigned wi, unsigned wn) {
                    const size_t k0 = nh * wi / wn, k1 = nh * (wi + 1) / wn;
                    // 与字号同口径：抬升量也按"用户缩放回到 1.0 的 ppu"算，免得拉远/拉近时弹字跳得忽高忽低。
                    const float px_pop_natural = static_cast<float>(px_per_unit / (user_zoom > 1e-6 ? user_zoom : 1e-6));
                    for (size_t k = k0; k < k1; ++k) {
                        BuiltinSpriteDraw& d = outp[k];
                        const PopupPre& pr = popup_pre_[k];
                        if (pr.slot < 0) { d.slot = INT_MIN; continue; }
                        const size_t i = popup_hits_[nh - 1 - k];
                        const double age = std::max(0.0, hud.time_sec - popup_t_[i]);
                        const double u = std::clamp(age / 0.55, 0.0, 1.0);
                        const double wx = static_cast<double>(popup_x_[i]) - cam_x;
                        const double wy = static_cast<double>(popup_y_[i]) - cam_y;
                        const double ndc_x = (wx * pcam_cos + wy * pcam_sin) / units_half_w;
                        const double ndc_y = (-wx * pcam_sin + wy * pcam_cos) / units_half_h;
                        const float pop_scale = (u < 0.14) ? (0.75f + 0.35f * static_cast<float>(u / 0.14))
                                                           : ((u < 0.28) ? (1.10f - 0.10f * static_cast<float>((u - 0.14) / 0.14)) : 1.0f);
                        const float lift = -std::max(18.0f, static_cast<float>(px_pop_natural * 0.55))
                                           - 26.0f * (1.0f - static_cast<float>((1.0 - u) * (1.0 - u)));
                        const float sx = static_cast<float>((ndc_x + 1.0) * 0.5 * width_);
                        const float sy = static_cast<float>((1.0 - ndc_y) * 0.5 * height_) + lift;
                        // 折回世界尺寸必须用**真实投影 ppu**（屏幕 px = world_h * ppu，恒等于 sz_show）。
                        // 旧写法这里是 max(1.0, px_per_unit)：一旦拉远到 ppu < 1（1080p 下 user_zoom ≲ 0.014），
                        // 分母被抬到 1.0，屏幕尺寸就变成 sz_show * ppu 跟着缩水 —— 这就是"拉远时弹字还是会变小"。
                        const double world_h = static_cast<double>(pr.sz_show) / std::max(1e-9, px_per_unit);
                        const double world_w = world_h * static_cast<double>(pr.tw) / static_cast<double>(pr.th);
                        double tx = 0.0, ty = 0.0;
                        px_to_world(sx, sy, tx, ty);
                        d.slot = pr.slot;
                        d.x = static_cast<float>(tx);
                        d.y = static_cast<float>(ty);
                        d.half_w = static_cast<float>(world_w * 0.5);
                        d.half_h = static_cast<float>(world_h * 0.5);
                        d.rot_rad = static_cast<float>(prot);
                        d.r = kPopupCol[pr.g][0]; d.g = kPopupCol[pr.g][1]; d.b = kPopupCol[pr.g][2];
                        d.a = pr.alpha;
                        d.blend_mode = 0;
                    }
                };
                if (nt > 1) run_parallel(nt, [&](unsigned t) { do_popup_chunk(t, nt); });
                else do_popup_chunk(0, 1);
                const double t_x3 = prof ? prof_now_ms() : 0.0;
                size_t w = 0;
                for (size_t k = 0; k < nh; ++k) {
                    if (outp[k].slot == INT_MIN) continue;
                    if (w != k) outp[w] = outp[k];
                    ++w;
                }
                world_sprites_.resize(base + w);
                if (prof) { g_prof.pop_c += t_x3 - t_x2; g_prof.pop_pack += prof_now_ms() - t_x3; }
            }
            if (EngineConfig::get().raw("HYPERORBIT_PGDBG")) {
                // sz = 弹字的屏幕像素字号。它按"用户缩放回到 1.0 的 ppu"算，所以拉远/拉近都不变；
                // 改之前这里是 px_per_unit*0.28，跟着滚轮一起变（14~22px 之间来回）。
                const float sz_dbg = std::clamp(static_cast<float>(px_per_unit / (user_zoom > 1e-6 ? user_zoom : 1e-6)) * 0.28f, 14.0f, 22.0f);
                // show = 弹字（未播动画时）真正占的屏幕像素高度 = sz_show/ppu*ppu，必须恒等于 sz*1.25。
                const double show_dbg = (static_cast<double>(sz_dbg) * 1.25 / std::max(1e-9, px_per_unit)) * px_per_unit;
                std::fprintf(stderr, "[GRD] t=%.3f hits=%zu onscr=%d draw=%d px=%zu sz=%.2f show=%.2f ppu=%.3f user=%.4f\n",
                             hud.time_sec, popup_hits_.size(), pg_onscr, pg_draw, popup_x_.size(), sz_dbg, show_dbg,
                             px_per_unit, user_zoom);
            }
            if (prof) g_prof.h_jpop += prof_now_ms() - t_hC;
        }

        // SetDefaultText / SetText：标题文字（屏幕顶部居中，原版 levelTitleText）
        {
            const double t_hD = prof ? prof_now_ms() : 0.0;
            const int64_t now_ns = static_cast<int64_t>(hud.time_sec * 1e9);
            for (const auto& he : chart.hud_text_events) {
                if (he.t_ns > now_ns) break;
                if (he.dur_ns > 0 && now_ns > he.t_ns + he.dur_ns) continue;
                if (!he.has_title || he.title.empty()) continue;
                float a = 1.0f;
                if (he.dur_ns > 0) {
                    double u = static_cast<double>(now_ns - he.t_ns) / static_cast<double>(he.dur_ns);
                    if (u > 0.85) a = static_cast<float>(std::max(0.0, (1.0 - u) / 0.15));
                }
                float cr = 1.0f, cg = 1.0f, cb = 1.0f;
                if (he.has_color) {
                    cr = ((he.title_color >> 0) & 0xFF) / 255.0f;
                    cg = ((he.title_color >> 8) & 0xFF) / 255.0f;
                    cb = ((he.title_color >> 16) & 0xFF) / 255.0f;
                }
                double twx = 0.0, twy = 0.0;
                px_to_world(static_cast<float>(width_) * 0.5f, static_cast<float>(height_) * 0.12f, twx, twy);
                emit_text(twx, twy, std::max(12.0f, 44.0f * static_cast<float>(px_per_unit) / 108.0f),
                          he.title, static_cast<float>(cam.rot_deg), 1, cr, cg, cb, a);
            }
            if (prof) g_prof.h_title += prof_now_ms() - t_hD;
        }
    }

    // ---- 2.9：粒子装饰 ----
    const double t_hE = prof ? prof_now_ms() : 0.0;
    if (!vfx_.particles.empty()) {
        for (const auto& p : vfx_.particles) {
            if (p.image_id >= 0) continue;   // 有贴图的已经在上面按 sprite 画过了
            if (instances_.size() + 1 >= inst_cap_) break;
            InstanceData pi{};
            pi.x = p.x;
            pi.y = p.y;
            pi.half_w = p.size;
            pi.half_h = p.size;
            pi.shape_type = 1.0f;
            pi.corner_r = p.size;
            pi.r = p.r; pi.g = p.g; pi.b = p.b; pi.a = p.a;
            instances_.push_back(pi);
        }
    }

    t_seg_hud = prof ? prof_now_ms() : 0.0;
    if (prof) g_prof.h_part += t_seg_hud - t_hE;
    const size_t world_end = instances_.size();
    // 6.210 诊断：原版 86.558 三平面真值是 FG 白闪 (1,1,1,0.32)，但我方谱面解析在 86.2–86.7
    // 找不到任何 Foreground Flash 事件（见待做清单）。这里用 HYPERORBIT_FGFLASH=<a> 手工注入一层
    // 白色 FG 闪，用来验证「背景层累积 + 黑罩 + FG 白闪」这套模型能否落回原版的 99.3。
    if (const char* e = EngineConfig::get().raw("HYPERORBIT_FGFLASH")) {
        const float a = static_cast<float>(std::atof(e));
        if (a > 0.0f) {
            const float inj[4] = { 1.0f, 1.0f, 1.0f, std::min(1.0f, a) };
            emit_fullscreen_flash(inj);
        }
    }
    emit_fullscreen_flash(vfx_.fg_flash);
    if (vfx_.extra_flash[3] > 0.002f) emit_fullscreen_flash(vfx_.extra_flash);
    const size_t fg_flash_end = instances_.size();

    // Screen-space Showcase HUD & 12-Key KeyViewer
    const size_t hud_inst_begin = instances_.size();

    if (hud.show_hud) {
        auto draw_rect = [&](float x, float y, float w, float h, float cr,
                             float r, float g, float b, float a,
                             float br, float bg, float bb, float ba) {
            if (instances_.size() + tile_span >= inst_cap_ || w <= 0.0f || h <= 0.0f) return;
            InstanceData rc{};
            rc.x = x + w * 0.5f;
            rc.y = y + h * 0.5f;
            rc.half_w = w * 0.5f;
            rc.half_h = h * 0.5f;
            rc.shape_type = 4.0f;
            rc.corner_r = cr;
            rc.r = r; rc.g = g; rc.b = b; rc.a = a;
            rc.br = br; rc.bg = bg; rc.bb = bb; rc.ba = ba;
            instances_.push_back(rc);
        };

        auto draw_text = [&](float x, float y, const char* s, float cw, float ch, float sx,
                             float r, float g, float b, float a, bool centered = false) {
            if (!s || !*s) return;
            size_t len = std::strlen(s);
            // 小字号（HUD 数字这一档）全部落到整数像素：
            //   * 字宽、字距、起点都取整 → 每个字的左右边界都在像素线上，不会被插值糊掉；
            //   * 字距也取整 → 一串数字里每个间隙都恰好一样宽。
            // 以前 cw=6 / sx=6.7 这种小数步进，累积到中间那一对字时会四舍五入到同一列，
            // 于是"偶数位数时中间两位粘在一起"。
            const bool snap_px = (cw < 12.0f);
            float qcw = snap_px ? std::max(2.0f, std::floor(cw + 0.5f)) : cw;
            float pitch = snap_px ? std::max(qcw + 1.0f, std::floor(sx + 0.5f)) : sx;
            float total_w = (len > 0) ? ((len - 1) * pitch + qcw) : 0.0f;
            float start_x = centered ? std::floor(x - total_w * 0.5f + 0.5f)
                                     : (snap_px ? std::floor(x + 0.5f) : x);
            float cy = y + ch * 0.5f;
            float sh_off = std::clamp(qcw * 0.2f, 0.5f, 1.6f);
            if (snap_px) sh_off = std::floor(sh_off + 0.5f);
            for (size_t ci = 0; ci < len && instances_.size() + tile_span + 2 < inst_cap_; ++ci) {
                if (s[ci] == ' ') continue;
                uint32_t b0 = 0, b1 = 0;
                hud_font::pack_glyph(s[ci], b0, b1);
                float gx = start_x + static_cast<float>(ci) * pitch + qcw * 0.5f;

                InstanceData sh{};
                sh.x = gx + sh_off;
                sh.y = cy + sh_off;
                sh.half_w = qcw * 0.5f;
                sh.half_h = ch * 0.5f;
                sh.shape_type = 5.0f;
                sh.r = 0.0f; sh.g = 0.0f; sh.b = 0.0f; sh.a = 0.85f * a;
                std::memcpy(&sh.br, &b0, sizeof(uint32_t));
                std::memcpy(&sh.bg, &b1, sizeof(uint32_t));
                instances_.push_back(sh);

                InstanceData g_inst{};
                g_inst.x = gx;
                g_inst.y = cy;
                g_inst.half_w = qcw * 0.5f;
                g_inst.half_h = ch * 0.5f;
                g_inst.shape_type = 5.0f;
                g_inst.r = r; g_inst.g = g; g_inst.b = b; g_inst.a = a;
                std::memcpy(&g_inst.br, &b0, sizeof(uint32_t));
                std::memcpy(&g_inst.bg, &b1, sizeof(uint32_t));
                instances_.push_back(g_inst);
            }
        };

        auto fmt_time = [](double sec, char* out, size_t n) {
            int s = std::max(0, static_cast<int>(sec));
            std::snprintf(out, n, "%d:%02d", s / 60, s % 60);
        };

        const float W = static_cast<float>(width_);
        const float H = static_cast<float>(height_);

        // 1) Top-Left Telemetry (no background)
        {
            char l1[64], l2[80], l3[64], l4[64], l5[96];
            char t_cur[16], t_tot[16];
            fmt_time(hud.time_sec, t_cur, sizeof(t_cur));
            fmt_time(hud.total_sec, t_tot, sizeof(t_tot));

            // 千分位：67,096,669 比 67096669 好读
            auto fmt_u64 = [](char* out, size_t n, unsigned long long v) {
                char tmp[32];
                const int len = std::snprintf(tmp, sizeof(tmp), "%llu", v);
                int j = 0;
                for (int i = 0; i < len && static_cast<size_t>(j + 1) < n; ++i) {
                    if (i > 0 && ((len - i) % 3) == 0 && static_cast<size_t>(j + 1) < n) out[j++] = ',';
                    out[j++] = tmp[i];
                }
                out[j] = '\0';
            };
            // 踩过的砖块数 / 谱面砖块总数（cur_tile 是 0 基下标，踩到第 0 块就算 1 块）
            const size_t stepped = (hud.total_tiles > 0 && hud.time_sec > 0.0)
                ? std::min<size_t>(hud.cur_tile + 1, hud.total_tiles) : 0;
            char s_step[40], s_tot[40];
            fmt_u64(s_step, sizeof(s_step), static_cast<unsigned long long>(stepped));
            fmt_u64(s_tot, sizeof(s_tot), static_cast<unsigned long long>(hud.total_tiles));

            std::snprintf(l1, sizeof(l1), "Progress | %.2f%%", hud.progress_pct);
            std::snprintf(l2, sizeof(l2), "Tiles | %s / %s", s_step, s_tot);
            // XAccuracy 用原版 HitMarginHelper.cs 的权重（PlayerHitMarginWeights）：
            // XPerfect/Perfect = 1.0、Early/LatePerfect(我们记为 GREAT) = 0.75、VeryEarly/Late(GOOD) = 0.4、Miss = 0。
            // 60fps 下全是"完美" ⇒ 100.00%，帧率掉下来才会跟着降。
            static const double kAccW[5] = {1.0, 1.0, 0.75, 0.4, 0.0};
            uint64_t jc_total = 0;
            double jc_wsum = 0.0;
            for (int gi = 0; gi < 5; ++gi) {
                jc_total += judge_count_[gi];
                jc_wsum += kAccW[gi] * static_cast<double>(judge_count_[gi]);
            }
            const double acc = (jc_total > 0) ? (100.0 * jc_wsum / static_cast<double>(jc_total)) : 100.0;
            if (EngineConfig::get().raw("HYPERORBIT_JDGB")) {   // 调试：判定统计逐 30 帧打印一次
                static int dbg_n = 0;
                if ((++dbg_n % 30) == 0) {
                    std::fprintf(stderr, "[Judge] t=%.2f acc=%.2f XP=%llu P=%llu Gr=%llu Gd=%llu M=%llu | m9=%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu,%llu\n",
                                 hud.time_sec, acc,
                                 static_cast<unsigned long long>(judge_count_[0]),
                                 static_cast<unsigned long long>(judge_count_[1]),
                                 static_cast<unsigned long long>(judge_count_[2]),
                                 static_cast<unsigned long long>(judge_count_[3]),
                                 static_cast<unsigned long long>(judge_count_[4]),
                                 static_cast<unsigned long long>(margin_count_[0]),
                                 static_cast<unsigned long long>(margin_count_[1]),
                                 static_cast<unsigned long long>(margin_count_[2]),
                                 static_cast<unsigned long long>(margin_count_[3]),
                                 static_cast<unsigned long long>(margin_count_[4]),
                                 static_cast<unsigned long long>(margin_count_[5]),
                                 static_cast<unsigned long long>(margin_count_[6]),
                                 static_cast<unsigned long long>(margin_count_[7]),
                                 static_cast<unsigned long long>(margin_count_[8]));
                }
            }
            std::snprintf(l3, sizeof(l3), "XAccuracy | %.2f%%", acc);
            char l3b[112];
            std::snprintf(l3b, sizeof(l3b), "Judge | XP %llu / P %llu / Gr %llu / Gd %llu / M %llu",
                          static_cast<unsigned long long>(judge_count_[0]),
                          static_cast<unsigned long long>(judge_count_[1]),
                          static_cast<unsigned long long>(judge_count_[2]),
                          static_cast<unsigned long long>(judge_count_[3]),
                          static_cast<unsigned long long>(judge_count_[4]));
            std::snprintf(l4, sizeof(l4), "Time | %s~%s", t_cur, t_tot);

            auto pack_cached_text = [](std::vector<InstanceData>& dst, float x, float y, const char* s,
                                       float cw, float ch, float sx, float r, float g, float b, float a) {
                dst.clear();
                if (!s || !*s) return;
                const size_t len = std::strlen(s);
                const bool snap_px = (cw < 12.0f);
                const float qcw = snap_px ? std::max(2.0f, std::floor(cw + 0.5f)) : cw;
                const float pitch = snap_px ? std::max(qcw + 1.0f, std::floor(sx + 0.5f)) : sx;
                const float start_x = snap_px ? std::floor(x + 0.5f) : x;
                const float cy = y + ch * 0.5f;
                float sh_off = std::clamp(qcw * 0.2f, 0.5f, 1.6f);
                if (snap_px) sh_off = std::floor(sh_off + 0.5f);
                dst.reserve(len * 2);
                for (size_t ci = 0; ci < len; ++ci) {
                    if (s[ci] == ' ') continue;
                    uint32_t b0 = 0, b1 = 0;
                    hud_font::pack_glyph(s[ci], b0, b1);
                    const float gx = start_x + static_cast<float>(ci) * pitch + qcw * 0.5f;

                    InstanceData sh{};
                    sh.x = gx + sh_off;
                    sh.y = cy + sh_off;
                    sh.half_w = qcw * 0.5f;
                    sh.half_h = ch * 0.5f;
                    sh.shape_type = 5.0f;
                    sh.r = 0.0f; sh.g = 0.0f; sh.b = 0.0f; sh.a = 0.85f * a;
                    std::memcpy(&sh.br, &b0, sizeof(uint32_t));
                    std::memcpy(&sh.bg, &b1, sizeof(uint32_t));
                    dst.push_back(sh);

                    InstanceData g_inst{};
                    g_inst.x = gx;
                    g_inst.y = cy;
                    g_inst.half_w = qcw * 0.5f;
                    g_inst.half_h = ch * 0.5f;
                    g_inst.shape_type = 5.0f;
                    g_inst.r = r; g_inst.g = g; g_inst.b = b; g_inst.a = a;
                    std::memcpy(&g_inst.br, &b0, sizeof(uint32_t));
                    std::memcpy(&g_inst.bg, &b1, sizeof(uint32_t));
                    dst.push_back(g_inst);
                }
            };

            const double fps_val = (std::isfinite(hud.fps) && hud.fps >= 0.0) ? hud.fps : 0.0;
            const double avg_val = (std::isfinite(hud.fps_avg) && hud.fps_avg >= 0.0) ? hud.fps_avg : 0.0;
            const double low_val = (std::isfinite(hud.fps_1p_low) && hud.fps_1p_low >= 0.0) ? hud.fps_1p_low : 0.0;
            const double ms_val = (std::isfinite(hud.frame_ms) && hud.frame_ms >= 0.0) ? hud.frame_ms : 0.0;
            const double cap_val = (std::isfinite(hud.fps_limit) && hud.fps_limit > 0.0) ? hud.fps_limit : 0.0;

            const int fps_key[6] = {
                static_cast<int>(std::lround(fps_val)),
                static_cast<int>(std::lround(avg_val)),
                static_cast<int>(std::lround(low_val)),
                static_cast<int>(std::lround(ms_val * 100.0)),
                static_cast<int>(std::lround(cap_val)),
                static_cast<int>(width_)
            };
            bool fps_dirty = false;
            for (int ki = 0; ki < 6; ++ki) {
                if (fps_key[ki] != hud_fps_key_[ki]) {
                    fps_dirty = true;
                    hud_fps_key_[ki] = fps_key[ki];
                }
            }
            if (fps_dirty) {
                if (fps_key[1] > 0 && fps_key[2] > 0) {
                    if (fps_key[4] > 0) {
                        std::snprintf(l5, sizeof(l5), "FPS | %d  Avg %d  1%%L %d (%.2f ms)  cap %d",
                                      fps_key[0], fps_key[1], fps_key[2], fps_key[3] * 0.01, fps_key[4]);
                    } else {
                        std::snprintf(l5, sizeof(l5), "FPS | %d  Avg %d  1%%L %d (%.2f ms)",
                                      fps_key[0], fps_key[1], fps_key[2], fps_key[3] * 0.01);
                    }
                } else {
                    if (fps_key[4] > 0) {
                        std::snprintf(l5, sizeof(l5), "FPS | %d (%.2f ms)  cap %d",
                                      fps_key[0], fps_key[3] * 0.01, fps_key[4]);
                    } else {
                        std::snprintf(l5, sizeof(l5), "FPS | %d (%.2f ms)",
                                      fps_key[0], fps_key[3] * 0.01);
                    }
                }
                const float fcw = (W >= 1280.0f) ? 9.0f : 8.0f;
                const float fch = (W >= 1280.0f) ? 13.0f : 11.0f;
                const float fsx = (W >= 1280.0f) ? 11.0f : 9.5f;
                pack_cached_text(hud_fps_insts_, 18.0f, 118.0f, l5, fcw, fch, fsx, 0.45f, 1.00f, 0.58f, 0.95f);
            }

            const double cpu_val = (std::isfinite(hud.cpu_pct) && hud.cpu_pct >= 0.0) ? std::clamp(hud.cpu_pct, 0.0, 100.0) : -1.0;
            const double gpu_val = (std::isfinite(hud.gpu_pct) && hud.gpu_pct >= 0.0) ? std::clamp(hud.gpu_pct, 0.0, 100.0) : -1.0;
            const double ram_mb_val = (std::isfinite(hud.ram_mb) && hud.ram_mb >= 0.0) ? hud.ram_mb : -1.0;
            const double ram_pct_val = (std::isfinite(hud.ram_pct) && hud.ram_pct >= 0.0) ? std::clamp(hud.ram_pct, 0.0, 100.0) : -1.0;

            const int sys_key[5] = {
                (cpu_val >= 0.0) ? static_cast<int>(std::lround(cpu_val)) : -1,
                (gpu_val >= 0.0) ? static_cast<int>(std::lround(gpu_val)) : -1,
                (ram_mb_val >= 0.0) ? static_cast<int>(std::lround(ram_mb_val)) : -1,
                (ram_pct_val >= 0.0) ? static_cast<int>(std::lround(ram_pct_val)) : -1,
                static_cast<int>(width_)
            };
            bool sys_dirty = false;
            for (int ki = 0; ki < 5; ++ki) {
                if (sys_key[ki] != hud_sys_key_[ki]) {
                    sys_dirty = true;
                    hud_sys_key_[ki] = sys_key[ki];
                }
            }
            if (sys_dirty) {
                char cpu_s[16], gpu_s[16], ram_s[32], l5_sys[96];
                if (sys_key[0] >= 0) std::snprintf(cpu_s, sizeof(cpu_s), "%d%%", sys_key[0]);
                else std::snprintf(cpu_s, sizeof(cpu_s), "N/A");
                if (sys_key[1] >= 0) std::snprintf(gpu_s, sizeof(gpu_s), "%d%%", sys_key[1]);
                else std::snprintf(gpu_s, sizeof(gpu_s), "N/A");
                if (sys_key[2] >= 0 && sys_key[3] >= 0) {
                    std::snprintf(ram_s, sizeof(ram_s), "%dMB (%d%%)", sys_key[2], sys_key[3]);
                } else if (sys_key[2] >= 0) {
                    std::snprintf(ram_s, sizeof(ram_s), "%dMB", sys_key[2]);
                } else if (sys_key[3] >= 0) {
                    std::snprintf(ram_s, sizeof(ram_s), "%d%%", sys_key[3]);
                } else {
                    std::snprintf(ram_s, sizeof(ram_s), "N/A");
                }
                std::snprintf(l5_sys, sizeof(l5_sys), "SYS | CPU %s  GPU %s  RAM %s", cpu_s, gpu_s, ram_s);
                const float scw = (W >= 1280.0f) ? 8.0f : 7.0f;
                const float sch = (W >= 1280.0f) ? 11.0f : 10.0f;
                const float ssx = (W >= 1280.0f) ? 9.5f : 8.5f;
                pack_cached_text(hud_sys_insts_, 18.0f, 136.0f, l5_sys, scw, sch, ssx, 0.52f, 0.92f, 0.88f, 0.92f);
            }

            char l5b[96];
            std::snprintf(l5b, sizeof(l5b), "Cam:%s(F) VSync:%s(V) Hits:%s(H) HUD:F3",
                          hud.cam_fit ? "Fit(Z)" : (hud.cam_free ? "Free" : (hud.cam_locked ? "Lock" : "Smooth")),
                          hud.vsync ? "ON" : "OFF",
                          hud.hitsound ? "ON" : "OFF");
            char l5c[96];
            std::snprintf(l5c, sizeof(l5c), "Cap | %s%s",
                          hud.fps_limit > 0.0 ? "ON" : "OFF",
                          hud.fps_limit > 0.0 ? "  (F4 cycle)" : "  (F4 cycle, unlimited)");
            char l6[64];
            // 这一行是渲染器自己的统计：本帧实际画了多少块砖（撞到硬上限时才显示分母）
            if (dbg_full_) {
                std::snprintf(l6, sizeof(l6), "Drawn | %zu/%zu FULL%s", dbg_tiles_,
                              static_cast<size_t>(inst_cap_ - 6144), dbg_ov_ ? " OV" : "");
            } else {
                std::snprintf(l6, sizeof(l6), "Drawn | %zu%s", dbg_tiles_, dbg_ov_ ? " OV" : "");
            }

            draw_text(18.0f, 16.0f, l1, 10.0f, 14.0f, 12.0f, 0.96f, 0.97f, 1.00f, 1.0f);
            draw_text(18.0f, 38.0f, l2, 10.0f, 14.0f, 12.0f, 0.72f, 0.92f, 1.00f, 1.0f);
            draw_text(18.0f, 60.0f, l3, 10.0f, 14.0f, 12.0f, 1.00f, 0.84f, 0.30f, 1.0f);
            draw_text(18.0f, 78.0f, l3b, 8.0f, 11.0f, 9.5f, 0.80f, 0.86f, 0.95f, 0.90f);
            draw_text(18.0f, 96.0f, l4, 10.0f, 14.0f, 12.0f, 0.94f, 0.96f, 1.00f, 1.0f);
            for (const auto& inst : hud_fps_insts_) {
                if (instances_.size() + tile_span >= inst_cap_) break;
                instances_.push_back(inst);
            }
            for (const auto& inst : hud_sys_insts_) {
                if (instances_.size() + tile_span >= inst_cap_) break;
                instances_.push_back(inst);
            }
            draw_text(18.0f, 154.0f, l5c, 8.0f, 11.0f, 9.5f, 0.55f, 0.80f, 1.00f, 0.88f);
            draw_text(18.0f, 172.0f, l5b, 8.0f, 11.0f, 9.5f, 0.65f, 0.70f, 0.78f, 0.85f);
            draw_text(18.0f, 188.0f, l6, 8.0f, 11.0f, 9.5f, 0.65f, 0.78f, 0.95f, 0.85f);
            // 用户缩放读数（滚轮 / ↑↓ / HYPERORBIT_ZOOM 的生效值）。1e-4 ~ 1e4 全段都要读得出，
            // 所以按量级换格式；整谱俯视（Z）开着时标 FIT。
            {
                char l_zoom[64];
                const char* fit_tag = hud.cam_fit ? "  FIT(Z)" : "";
                if (user_zoom >= 1.0) {
                    std::snprintf(l_zoom, sizeof(l_zoom), "Zoom | %.2fx%s", user_zoom, fit_tag);
                } else if (user_zoom >= 0.01) {
                    std::snprintf(l_zoom, sizeof(l_zoom), "Zoom | %.3fx%s", user_zoom, fit_tag);
                } else {
                    std::snprintf(l_zoom, sizeof(l_zoom), "Zoom | %.5fx%s", user_zoom, fit_tag);
                }
                draw_text(18.0f, 224.0f, l_zoom, 8.0f, 11.0f, 9.5f, 0.65f, 0.78f, 0.95f, 0.85f);
            }
            // 轨道动画（F7）状态单独占一行：它改变的是画面本身，不该混在上面的灰字里。
            // 关掉时用琥珀色，一眼能看出"现在看到的不是动画本来的样子"。
            {
                char l7[40];
                std::snprintf(l7, sizeof(l7), "Anim | %s  (F7)", track_anim_on_ ? "ON" : "OFF");
                if (track_anim_on_) {
                    draw_text(18.0f, 206.0f, l7, 8.0f, 11.0f, 9.5f, 0.65f, 0.70f, 0.78f, 0.85f);
                } else {
                    draw_text(18.0f, 206.0f, l7, 8.0f, 11.0f, 9.5f, 1.00f, 0.78f, 0.30f, 0.95f);
                }
            }
        }

        // 2) Top-Right Telemetry (right-aligned, no background)
        {
            char r1[64], r2[64], r3[64];
            double kps_val = hud.kv ? hud.kv->kps() : 0.0;
            std::snprintf(r1, sizeof(r1), "TBPM | %.0f", hud.tbpm);
            std::snprintf(r2, sizeof(r2), "CBPM | %.2f", hud.cbpm);
            std::snprintf(r3, sizeof(r3), "KPS | %.2f", kps_val);

            auto draw_right = [&](float y, const char* s) {
                size_t len = std::strlen(s);
                float tw = (len > 0) ? ((len - 1) * 12.0f + 10.0f) : 0.0f;
                draw_text(W - 18.0f - tw, y, s, 10.0f, 14.0f, 12.0f, 0.96f, 0.97f, 1.00f, 1.0f);
            };
            draw_right(16.0f, r1);
            draw_right(38.0f, r2);
            draw_right(60.0f, r3);
        }

        // 3) Top-Center Progress Bar + "Perfect" + Purple Combo Counter
        {
            float bar_w = std::min(460.0f, W * 0.36f);
            float bar_x = W * 0.5f - bar_w * 0.5f;
            draw_rect(bar_x, 14.0f, bar_w, 5.0f, 2.5f,
                      0.25f, 0.26f, 0.30f, 0.55f,
                      0.25f, 0.26f, 0.30f, 0.55f);
            float fill_w = std::max(6.0f, bar_w * static_cast<float>(std::clamp(hud.progress_pct / 100.0, 0.0, 1.0)));
            draw_rect(bar_x, 14.0f, fill_w, 5.0f, 2.5f,
                      0.96f, 0.97f, 1.00f, 0.95f,
                      0.96f, 0.97f, 1.00f, 0.95f);

            // 原版这里是"这一下的判定结果"。60fps 下永远是档 0 ⇒ 逐字节仍是 "Perfect"。
            // 非档 0 用原版自己的短码（language 表 HitMarginShort.*：LP/L/TL/M），
            // 不再写 PERFECT/GREAT/GOOD/MISS —— 那套英文词和弹字的中文「完美！」语义重叠，
            // 看起来像"两个不同的完美"。
            static const char* kTopGradeText[5] = {"Perfect", "LP", "L", "TL", "M"};
            static const float kTopGradeCol[5][3] = {{1.00f, 1.00f, 1.00f},
                                                     {0.85f, 1.00f, 0.88f},
                                                     {1.00f, 0.95f, 0.55f},
                                                     {1.00f, 0.78f, 0.45f},
                                                     {1.00f, 0.48f, 0.48f}};
            const uint8_t lgr = (last_grade_ <= 4) ? last_grade_ : 0;
            draw_text(W * 0.5f, 34.0f, kTopGradeText[lgr], 14.0f, 20.0f, 17.0f,
                      kTopGradeCol[lgr][0], kTopGradeCol[lgr][1], kTopGradeCol[lgr][2], 0.98f, true);

            uint64_t combo = hud.kv ? hud.kv->total_hits() : hud.cur_tile;
            char combo_str[32];
            std::snprintf(combo_str, sizeof(combo_str), "%llu", static_cast<unsigned long long>(combo));
            double since_hit = hud.kv ? std::max(0.0, hud.time_sec - hud.kv->last_hit_sec()) : 1.0;
            float pop = (since_hit < 0.06) ? (1.0f + 0.14f * static_cast<float>(1.0 - since_hit / 0.06)) : 1.0f;
            draw_text(W * 0.5f, 64.0f, combo_str, 20.0f * pop, 28.0f * pop, 24.0f * pop,
                      0.78f, 0.62f, 1.00f, 1.0f, true);
        }

        // 4) Timing Scale & Precision Hit Error Bar (moves below Combo when KeyViewer > 16 keys)
        {
            float cx = W * 0.5f;
            int kv_nkeys = hud.kv ? hud.kv->active_keys() : 8;
            float bar_y = (kv_nkeys > 16) ? 128.0f : (H - 54.0f);
            const float total_bw = 260.0f;
            const float seg_h = 6.0f;
            const float bx0 = cx - total_bw * 0.5f;

            double max_abs_err = 0.0;
            if (hud.kv) {
                for (const auto& et : hud.kv->error_ticks()) {
                    max_abs_err = std::max(max_abs_err, std::abs(et.err_ms));
                }
            }

            // 有非中心区的命中 ⇒ 不能再显示"放大到 ±15ms 的绿色窄带"，要用原版那 7 段色带。
            // 60fps 下两侧恒 0 ⇒ 仍然走 precision 分支，逐字节不变。
            const uint64_t any_side = margin_count_[0] | margin_count_[1] | margin_count_[2] | margin_count_[3] |
                                      margin_count_[5] | margin_count_[6] | margin_count_[7] | margin_count_[8];
            const bool precision_mode = (max_abs_err <= 15.0) && (any_side == 0);

            if (precision_mode) {
                double scale_ms = 15.0;
                if (max_abs_err <= 0.85) scale_ms = 1.0;
                else if (max_abs_err <= 2.2) scale_ms = 2.5;
                else if (max_abs_err <= 4.5) scale_ms = 5.0;

                char top_lbl[64];
                if (hud.kv && !hud.kv->error_ticks().empty()) {
                    std::snprintf(top_lbl, sizeof(top_lbl), "Err: %+.2f ms  |  Avg: %.2f ms",
                                  hud.kv->last_err_ms(), hud.kv->avg_abs_err_ms());
                } else {
                    std::snprintf(top_lbl, sizeof(top_lbl), "Err: +0.00 ms  |  Avg: 0.00 ms");
                }
                draw_text(cx, bar_y - 24.0f, top_lbl, 8.0f, 11.0f, 9.5f, 0.88f, 0.96f, 0.90f, 0.96f, true);

                // Full-width green bar (red/orange/yellow hidden)
                draw_rect(bx0, bar_y, total_bw, seg_h, 2.5f,
                          0.18f, 0.88f, 0.34f, 0.90f,
                          0.28f, 0.96f, 0.45f, 0.95f);

                // Center 0ms line
                draw_rect(cx - 1.0f, bar_y - 4.0f, 2.0f, 14.0f, 1.0f,
                          1.0f, 1.0f, 1.0f, 0.85f,
                          1.0f, 1.0f, 1.0f, 0.85f);

                // Recent error ticks along the zoomed green bar (4s phosphor-like trail)
                if (hud.kv) {
                    const auto& ticks = hud.kv->error_ticks();
                    for (size_t ti = 0; ti < ticks.size(); ++ti) {
                        double age = std::max(0.0, hud.time_sec - ticks[ti].time_sec);
                        double life = std::clamp(1.0 - age / 4.0, 0.0, 1.0);
                        float alpha = static_cast<float>(std::pow(life, 1.35));
                        if (alpha <= 0.03f) continue;
                        bool is_latest = (ti + 1 == ticks.size());
                        float norm = static_cast<float>(std::clamp(ticks[ti].err_ms / scale_ms, -1.0, 1.0));
                        float tx = cx + norm * (total_bw * 0.5f - 2.0f);
                        float th = is_latest ? 18.0f : (9.0f + 7.0f * static_cast<float>(life));
                        float ty = bar_y + seg_h * 0.5f - th * 0.5f;
                        float r = 0.65f + 0.35f * static_cast<float>(life);
                        float b = 0.72f + 0.28f * static_cast<float>(life);
                        draw_rect(tx - 1.5f, ty, 3.0f, th, 1.0f,
                                  r, 1.0f, b, alpha,
                                  1.0f, 1.0f, 1.0f, alpha);
                    }
                }

                // Scale labels at left & right edges (clear of bar ends)
                char l_lbl[16], r_lbl[16];
                std::snprintf(l_lbl, sizeof(l_lbl), "-%.1fms", scale_ms);
                std::snprintf(r_lbl, sizeof(r_lbl), "+%.1fms", scale_ms);
                draw_text(bx0 - 28.0f, bar_y - 2.0f, l_lbl, 6.5f, 9.0f, 7.2f, 0.65f, 0.85f, 0.70f, 0.85f, true);
                draw_text(bx0 + total_bw + 28.0f, bar_y - 2.0f, r_lbl, 6.5f, 9.0f, 7.2f, 0.65f, 0.85f, 0.70f, 0.85f, true);
            } else {
                // Full 7-zone mode when errors > 15ms
                // 百分比 = 时间准确率（和左侧 XAccuracy 同一套 HitMarginHelper 权重），不是写死的 100%。
                double m_total = 0.0, m_wsum = 0.0;
                {
                    static const double kMW[5] = {1.0, 1.0, 0.75, 0.4, 0.0};   // d=0..4：完美/近完美/Good/Very/Miss
                    for (int i = 0; i < 9; ++i) {
                        const int d = (i > 4) ? (i - 4) : (4 - i);
                        m_total += static_cast<double>(margin_count_[i]);
                        m_wsum += kMW[d] * static_cast<double>(margin_count_[i]);
                    }
                }
                const double t_acc = (m_total > 0.0) ? (100.0 * m_wsum / m_total) : 100.0;
                char ts_lbl[64];
                std::snprintf(ts_lbl, sizeof(ts_lbl), "Timing Scale - %.0f%%", t_acc);
                draw_text(cx, bar_y - 24.0f, ts_lbl, 8.0f, 11.0f, 9.5f, 0.85f, 0.88f, 0.92f, 0.92f, true);
                const float seg_w = total_bw / 7.0f;
                const float seg_cols[7][3] = {
                    {0.92f, 0.22f, 0.22f}, {0.95f, 0.55f, 0.18f}, {0.96f, 0.86f, 0.22f},
                    {0.28f, 0.90f, 0.36f},
                    {0.96f, 0.86f, 0.22f}, {0.95f, 0.55f, 0.18f}, {0.92f, 0.22f, 0.22f},
                };
                for (int s = 0; s < 7; ++s) {
                    draw_rect(bx0 + s * seg_w, bar_y, seg_w, seg_h, 0.0f,
                              seg_cols[s][0], seg_cols[s][1], seg_cols[s][2], 0.92f,
                              seg_cols[s][0], seg_cols[s][1], seg_cols[s][2], 0.92f);
                }
                draw_rect(cx - 1.5f, bar_y - 4.0f, 3.0f, 14.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.90f, 1.0f, 1.0f, 1.0f, 0.90f);
                if (hud.kv) {
                    for (const auto& et : hud.kv->error_ticks()) {
                        double age = std::max(0.0, hud.time_sec - et.time_sec);
                        float alpha = std::clamp(1.0f - static_cast<float>(age / 1.5), 0.15f, 1.0f);
                        float tx = cx + static_cast<float>(std::clamp(et.err_ms / 100.0, -1.0, 1.0)) * (total_bw * 0.5f - 2.0f);
                        draw_rect(tx - 1.5f, bar_y - 4.0f, 3.0f, 14.0f, 1.0f, 1.0f, 1.0f, 1.0f, alpha, 1.0f, 1.0f, 1.0f, alpha);
                    }
                }
            }

            // 9 个 margin 计数（原版 Timing Scale 下面那排数字）。
            // 之前中心用连击数、两侧直接写死 "0"，所以永远"全完美、周围 0"。
            // 现在 9 个都来自同一个 dt 直方图，按"离中心越远越差"排成一行（左早右晚）。
            // 排版按各自宽度依次摆放，数字变长（3→5 位）不会互相压住。
            {
                const float cw = 8.0f, pitch = 9.5f, gap = 6.0f;
                char sbuf[9][24];
                float sw[9];
                float total_w = gap * 8.0f;
                for (int i = 0; i < 9; ++i) {
                    std::snprintf(sbuf[i], sizeof(sbuf[i]), "%llu",
                                  static_cast<unsigned long long>(margin_count_[i]));
                    const float len = static_cast<float>(std::strlen(sbuf[i]));
                    sw[i] = (len > 0.0f) ? ((len - 1.0f) * pitch + cw) : 0.0f;
                    total_w += sw[i];
                }
                float x = cx - total_w * 0.5f;
                for (int i = 0; i < 9; ++i) {
                    const int d = (i > 4) ? (i - 4) : (4 - i);
                    static const float zone_col[5][3] = {
                        {0.28f, 0.96f, 0.45f},   // 0 完美：绿
                        {0.45f, 0.92f, 0.42f},
                        {0.96f, 0.86f, 0.22f},
                        {0.95f, 0.55f, 0.18f},
                        {0.92f, 0.22f, 0.22f}};
                    draw_text(x + sw[i] * 0.5f, bar_y + 18.0f, sbuf[i], cw, 12.0f, pitch,
                              zone_col[d][0], zone_col[d][1], zone_col[d][2], 0.95f, true);
                    x += sw[i] + gap;
                }
            }
        }

        // 5) Bottom Dynamic KeyViewer (2..68 vanilla ADOFAI keys by max BPM, non-overlapping lanes)
        if (hud.kv) {
            const int nkeys = std::max(2, hud.kv->active_keys());
            const float gap = (nkeys > 24) ? 1.5f : 3.0f;
            const float max_row_w = std::max(180.0f, W - 28.0f);
            const float pref_kw = (nkeys <= 8) ? 40.0f : 34.0f;
            const float kw = std::min(pref_kw, (max_row_w - static_cast<float>(nkeys - 1) * gap) / static_cast<float>(nkeys));
            const float kh = (kw < 26.0f) ? 34.0f : 38.0f;
            const float step = kw + gap;
            const float keys_w = static_cast<float>(nkeys) * kw + static_cast<float>(nkeys - 1) * gap;
            const float total_kv_w = std::max(180.0f, keys_w);
            const float ox = (nkeys > 16) ? (W - keys_w) * 0.5f : 18.0f;
            const float row2_y = H - 14.0f - kh;
            const float row1_y = row2_y - 4.0f - kh;

            // Waterfall bars rising upward from row1_y using BPM-driven scroll_px
            constexpr float wf_height = 180.0f;
            const double cur_scroll = hud.kv->scroll_px();
            const float wf_bot = row1_y - 4.0f;
            const float wf_top_limit = wf_bot - wf_height;

            for (const auto& bar : hud.kv->waterfall_bars()) {
                if (bar.key_idx < 0 || bar.key_idx >= nkeys) continue;
                double end_px = bar.active ? cur_scroll : bar.end_px;
                float y_top = wf_bot - static_cast<float>(cur_scroll - bar.start_px);
                float y_bot = wf_bot - static_cast<float>(cur_scroll - end_px);
                y_top = std::max(y_top, wf_top_limit);
                y_bot = std::min(y_bot, wf_bot);
                float bh = y_bot - y_top;
                if (bh < 2.0f) continue;

                float dist_frac = std::clamp((wf_bot - y_bot) / wf_height, 0.0f, 1.0f);
                float alpha = std::clamp(1.0f - dist_frac * 0.78f, 0.14f, 0.92f);
                float pad_b = (kw < 24.0f) ? 1.0f : 2.0f;
                float bx = ox + static_cast<float>(bar.key_idx) * step + pad_b;
                draw_rect(bx, y_top, std::max(3.0f, kw - pad_b * 2.0f), bh, 2.0f,
                          0.66f, 0.30f, 0.98f, alpha,
                          0.82f, 0.55f, 1.00f, alpha * 0.8f);
            }

            auto fmt_compact_cnt = [](uint64_t cnt, bool compact, char* out, size_t n) {
                if (!compact || cnt < 1000ULL) {
                    std::snprintf(out, n, "%llu", static_cast<unsigned long long>(cnt));
                } else if (cnt < 1000000ULL) {
                    std::snprintf(out, n, "%lluk", static_cast<unsigned long long>(cnt / 1000ULL));
                } else {
                    std::snprintf(out, n, "%.1fM", cnt / 1000000.0);
                }
            };

            auto draw_key_cell = [&](float x, float y, float w, float h, const char* lbl, uint64_t cnt, bool pressed, bool accent = false) {
                float fr = pressed ? 0.68f : 0.06f;
                float fg = pressed ? 0.32f : 0.05f;
                float fb = pressed ? 0.98f : 0.12f;
                float fa = pressed ? 0.92f : 0.78f;
                float br = accent ? 0.85f : 0.65f;
                float bg = accent ? 0.60f : 0.35f;
                float bb = 1.00f;
                draw_rect(x, y, w, h, (w < 24.0f) ? 2.5f : 4.0f, fr, fg, fb, fa, br, bg, bb, 0.95f);

                float lbl_cw = std::clamp(w * 0.24f, 5.5f, 9.0f);
                float lbl_ch = std::clamp(h * 0.34f, 8.0f, 13.0f);
                float lbl_sx = lbl_cw + std::max(1.0f, lbl_cw * 0.22f);
                draw_text(x + w * 0.5f, y + 4.5f, lbl, lbl_cw, lbl_ch, lbl_sx,
                          1.0f, 1.0f, 1.0f, 1.0f, true);

                char cbuf[24];
                auto text_w = [](const char* t, float c, float s) {
                    const size_t n = std::strlen(t);
                    return n ? (static_cast<float>(n - 1) * s + c) : 0.0f;
                };
                const float avail = std::max(8.0f, w - 6.0f);
                // 计数用 5x7 点阵，所以按整数倍放大：字格正好是整数像素，
                // 数字的笔画边缘不会被插值糊成一片（以前 6x9 是 1.2x1.29 的非整数格）。
                // 先试 2 倍（10x14，宽格用），放不下退 1 倍（5x7），最后才按宽度等比压。
                float cnt_cw = 5.0f, cnt_ch = 7.0f, cnt_sx = 7.0f;
                bool picked = false;
                for (float sc = 2.0f; sc >= 1.0f && !picked; sc -= 1.0f) {
                    const float c = 5.0f * sc, s2 = c + 2.0f * sc;
                    // 2 倍只用在高一点的格子（Row2 的 KPS/Total），窄键位仍用 1 倍
                    if (sc > 1.0f && (h < 32.0f || w < 26.0f)) continue;
                    fmt_compact_cnt(cnt, w < 28.0f, cbuf, sizeof(cbuf));
                    if (text_w(cbuf, c, s2) > avail && cnt >= 1000ULL) {
                        fmt_compact_cnt(cnt, true, cbuf, sizeof(cbuf));
                    }
                    if (text_w(cbuf, c, s2) <= avail) {
                        cnt_cw = c; cnt_sx = s2; cnt_ch = 7.0f * sc; picked = true;
                    }
                }
                if (!picked) {
                    fmt_compact_cnt(cnt, true, cbuf, sizeof(cbuf));
                    cnt_cw = 5.0f; cnt_sx = 7.0f; cnt_ch = 7.0f;
                    const float tw = text_w(cbuf, cnt_cw, cnt_sx);
                    if (tw > avail) {
                        const float k = avail / tw;
                        cnt_cw = std::max(2.6f, cnt_cw * k);
                        cnt_sx = std::max(cnt_cw + 0.8f, cnt_sx * k);
                    }
                }
                // 缩到最小字宽还放不下（68 键这种 17px 窄格）就干脆不画计数：
                // 画出去只会压到右边的键位，看上去是一长串糊连在一起。
                if (text_w(cbuf, cnt_cw, cnt_sx) <= avail) {
                    draw_text(x + w * 0.5f, y + h - cnt_ch - 3.0f, cbuf, cnt_cw, cnt_ch, cnt_sx,
                              pressed ? 1.0f : 0.82f, pressed ? 1.0f : 0.85f, 0.96f, 0.95f, true);
                }
            };

            // Row 1: all active keys in one row (each has its own exclusive waterfall lane)
            for (int k = 0; k < nkeys; ++k) {
                draw_key_cell(ox + k * step, row1_y, kw, kh,
                              hud.kv->key_label(k), hud.kv->key_count(k), hud.kv->key_pressed(k));
            }

            // Row 2: [KPS] + [Total] cleanly aligned beneath (capped width when wide)
            float row2_w = std::min(total_kv_w, 340.0f);
            float row2_x = (nkeys > 16) ? (W - row2_w) * 0.5f : ox;
            float half_w = (row2_w - 4.0f) * 0.5f;
            draw_key_cell(row2_x, row2_y, half_w, kh, "KPS", static_cast<uint64_t>(std::llround(hud.kv->kps())), false, true);
            draw_key_cell(row2_x + half_w + 4.0f, row2_y, half_w, kh, "Total", hud.kv->total_hits(), false, true);
            if (EngineConfig::get().raw("HYPERORBIT_KVDBG"))
                std::fprintf(stderr, "[KV] inst=%zu tile_span=%zu cap=%zu nkeys=%d total=%llu base=%zu extra=%zu phys_end=%zu direct=%d\n",
                             instances_.size(), tile_span, inst_cap_, nkeys,
                             static_cast<unsigned long long>(hud.kv->total_hits()),
                             tile_base, tile_extra, tile_phys_end, tile_direct ? 1 : 0);
        }
    }

    const double t_build = prof ? prof_now_ms() : 0.0;
    if (prof) {
        const long long hud_used = static_cast<long long>(instances_.size() - hud_inst_begin);
        g_prof.counters[4] += hud_used;
        if (hud_used > g_prof.counters[5]) g_prof.counters[5] = hud_used;
    }
    if (EngineConfig::get().raw("HYPERORBIT_DBG")) std::fprintf(stderr, "[Dbg] build done inst=%zu\n", instances_.size());
    const size_t slice_bytes = inst_cap_ * sizeof(InstanceData);
    const size_t popup_slice_bytes = popup_cap_ * sizeof(InstanceData);
    const size_t offset_bytes = static_cast<size_t>(frame_idx) * slice_bytes;
    const size_t popup_offset_bytes = static_cast<size_t>(frame_idx) * popup_slice_bytes;
    // 前缀 → 砖块各段 → 后缀，三段式直写上传缓冲（并行那帧砖块实例不在 instances_ 里，
    // 但写进 GPU 缓冲后的字节布局与"拼接好的一条数组"完全一致）
    const size_t inst_total = instances_.size() + tile_extra;
    if (tile_extra > 0 && tile_parts_used > 0) {
        InstanceData* dst = reinterpret_cast<InstanceData*>(inst_mapped_ + offset_bytes);
        const size_t tail = instances_.size() - tile_base;
        if (tile_direct) {
            // 砖块实例在发射时就已经写进这一帧的映射内存了，这里只剩流里的前后两小段
            // （事件图标、拖尾、行星、前景，一般几千条），一两百微秒的事。
            if (tile_base > 0) {
                std::memcpy(dst, instances_.data(), tile_base * sizeof(InstanceData));
            }
            if (tail > 0) {
                std::memcpy(dst + tile_phys_end, instances_.data() + tile_base,
                            tail * sizeof(InstanceData));
            }
        } else {
            // 兜底路径（预留区放不下时退回按段缓存）：几段并行拷进 WC 内存
            const unsigned npart = tile_parts_used;
            run_parallel(npart, [&](unsigned t) {
                const auto& p = par_buf_[t];
                if (!p.empty()) {
                    std::memcpy(dst + tile_phys[t], p.data(), p.size() * sizeof(InstanceData));
                }
                if (t == 0) {
                    if (tile_base > 0) {
                        std::memcpy(dst, instances_.data(), tile_base * sizeof(InstanceData));
                    }
                    if (tail > 0) {
                        std::memcpy(dst + tile_phys_end, instances_.data() + tile_base,
                                    tail * sizeof(InstanceData));
                    }
                }
            });
        }
    } else if (!instances_.empty()) {
        const size_t bytes = instances_.size() * sizeof(InstanceData);
        if (bytes >= (4u << 20)) {
            // 图标/事件在场时走单线程发射，但 20 多 MB 的整块上传仍然可以切四条线程。
            const unsigned k = 4;
            const size_t per = (instances_.size() + k - 1) / k;
            InstanceData* d = reinterpret_cast<InstanceData*>(inst_mapped_ + offset_bytes);
            const InstanceData* s = instances_.data();
            run_parallel(k, [&](unsigned t) {
                const size_t lo = per * t;
                const size_t hi = std::min(instances_.size(), lo + per);
                if (lo < hi) std::memcpy(d + lo, s + lo, (hi - lo) * sizeof(InstanceData));
            });
        } else {
            std::memcpy(inst_mapped_ + offset_bytes, instances_.data(), bytes);
        }
    }
    if (!popup_instances_.empty()) {
        std::memcpy(popup_mapped_ + popup_offset_bytes, popup_instances_.data(),
                    popup_instances_.size() * sizeof(InstanceData));
    }
    const double t_upload = prof ? prof_now_ms() : 0.0;


    // HYPERORBIT_ROTSIGN=-1：把相机滚转的屏幕方向反过来。只为取证探针而存在（默认不改行为）：
    //   6.77 的 84 段拟合给出「原版滚转 ≈ 我们的镜像」，要么是求值路径差，要么是屏幕方向定义反了，
    //   这条开关用来一次性判定到底是哪一种。
    static const double k_rot_sign = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_ROTSIGN");
        return (s && std::atof(s) < 0.0) ? -1.0 : 1.0;
    }();
    double rot_rad = k_rot_sign * cam.rot_deg * (PI / 180.0);
    FrameConstants fc{};
    fc.cam_x = static_cast<float>(cam_x);
    fc.cam_y = static_cast<float>(cam_y);
    fc.cos_r = static_cast<float>(std::cos(rot_rad));
    fc.sin_r = static_cast<float>(std::sin(rot_rad));
    fc.scale_x = static_cast<float>(1.0 / units_half_w);
    fc.scale_y = static_cast<float>(1.0 / units_half_h);
    fc.px_per_unit = static_cast<float>(height_ / (2.0 * units_half_h));
    fc.inv_w = 1.0f / static_cast<float>(std::max(1, width_));
    fc.inv_h = 1.0f / static_cast<float>(std::max(1, height_));
    // pad 编码：0=都不启用，1=只有砖面贴图，2=砖面贴图 + perlin 大尺度明暗
    // 装饰层独立投影（台账 6.110）：原版装饰挂在 BGStaticCam/BGMovingCam/OverlayCam（ortho 5.000，
    // 1080p 下 108 px/unit），**不吃游玩 zoom**。旧实现让装饰与砖共用 units_half_w/h，
    // 装饰随主相机正交投影缩放（scrVisualDecoration.cs:336-339 & scrDecoration.cs:178）。
    // HYPERORBIT_DECOFIX=1 可切回旧的固定 zoom=100 投影做 A/B。
    FrameConstants dfc = fc;
    {
        static const bool deco_fixed = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_DECOFIX");
            return s && std::string(s) == "1";
        }();
        if (deco_fixed) {
            static const double bg_ppu = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_BGPPU");
                double v = (s && *s) ? std::atof(s) : 162.0;
                if (v < 1.0) v = 162.0;
                return v;
            }();
            const double px_per_unit_bg = bg_ppu * (static_cast<double>(height_) / 1080.0);
            const double kBgHalfH = (static_cast<double>(height_) * 0.5) / px_per_unit_bg;
            dfc.scale_y = static_cast<float>(1.0 / kBgHalfH);
            dfc.scale_x = static_cast<float>(1.0 / (kBgHalfH * aspect));
            dfc.px_per_unit = static_cast<float>(px_per_unit_bg);
        }
    }
    fc.pad = 0.0f;
    if (builtin_sprites_[BS_TILE_TEX].res && !EngineConfig::get().raw("HYPERORBIT_TILETEX_OFF")) {
        fc.pad = 1.0f;
        if (builtin_sprites_[BS_PERLIN].res && !EngineConfig::get().raw("HYPERORBIT_PERLIN_OFF")) fc.pad = 2.0f;
    }
    D3D12_GPU_DESCRIPTOR_HANDLE tile_tex_h = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    tile_tex_h.ptr += static_cast<SIZE_T>(2u + static_cast<UINT>(BS_TILE_TEX)) * srv_inc_;
    // 非 Standard 风格的砖面贴图（tex_floorTileNone → square，2×2 纯白），走独立的 t5 槽
    D3D12_GPU_DESCRIPTOR_HANDLE tilenone_h = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    tilenone_h.ptr += static_cast<SIZE_T>(2u + static_cast<UINT>(BS_TILE_CEMENT)) * srv_inc_;
    // ChangeTrack 的 trackTexture：本帧按需把用到的自定义砖面贴图传上显存（最多 32MB 级别）
    if (tex_mode) {
        int tex_budget = static_cast<int>(chart.track_textures.size());
        for (size_t i = 0; i < chart.track_textures.size(); ++i) {
            ensure_track_texture(chart, static_cast<int32_t>(i) + 1, frame_idx, tex_budget);
        }
    }

    // Pass 1: World -> offscreen scene_rt_
    ID3D12DescriptorHeap* heaps[] = { srv_heap_ };
    cmd_->SetDescriptorHeaps(1, heaps);

    // 原版默认背景（TutorialBackground1, level4 GO 250）：
    //   1) BGStaticCam (depth=-1.63, orthoSize=5.0 固定不随 zoom 缩放, layer=11): opt_background_tile
    //   2) BGMovingCam (depth=-1.11, scrMatchCameraSize 随 zoom 缩放, layer=10): opt_tutorial_grayscale_a..i
    //   之后才绘 bg_flash (layer=10 Default) -> 装饰/砖块 (主 Camera depth=-1.0) -> PostPS (×0.70)。
    if (vfx_.default_bg_visible && !hom_accum) {
        constexpr float kPi = 3.14159265358979323846f;
        constexpr float kDegToRad = kPi / 180.0f;
        constexpr float kUnitScale = 1.5f;   // 1 HO 单位 = 1.5 Unity 世界单位

        if (chart.settings.bg_default_tile && builtin_sprites_[BS_BG_SQUARE].res) {
            float tc[4]{};
            unpack_rgba(chart.settings.bg_default_tile_color, tc);
            const double static_half_h = 5.0 / static_cast<double>(kUnitScale);
            const double static_half_w = static_half_h * aspect;
            constexpr float kTileSizeX = 13.126585f;
            constexpr float kTileSizeY = 12.5f;
            constexpr float kTileScale = 1.8714f;
            constexpr float kTileTexUnits = 0.48f;   // 48 px / PPU 100
            constexpr float kTileRotRad = 29.1561f * kDegToRad;

            SpriteConstants sc{};
            sc.cam_x = 0.0f;
            sc.cam_y = 0.0f;
            sc.cam_cos = fc.cos_r;
            sc.cam_sin = fc.sin_r;
            sc.scale_x = static_cast<float>(1.0 / static_half_w);
            sc.scale_y = static_cast<float>(1.0 / static_half_h);
            const float tile_v_phase = (kTileSizeY / kTileTexUnits) - std::floor(kTileSizeY / kTileTexUnits);
            const float shift_v = -tile_v_phase * (kTileTexUnits * kTileScale / kUnitScale);
            sc.sp_x = -shift_v * std::sin(kTileRotRad);
            sc.sp_y =  shift_v * std::cos(kTileRotRad);
            sc.half_w = (kTileSizeX * kTileScale * 0.5f) / kUnitScale;
            sc.half_h = (kTileSizeY * kTileScale * 0.5f) / kUnitScale;
            sc.sp_cos = std::cos(kTileRotRad);
            sc.sp_sin = std::sin(kTileRotRad);
            sc.tile_x = kTileSizeX / kTileTexUnits;
            sc.tile_y = kTileSizeY / kTileTexUnits;
            sc.rel_to = 0.0f;
            sc.premul = 0.0f;
            sc.r = tc[0]; sc.g = tc[1]; sc.b = tc[2]; sc.a = 1.0f;

            set_pso(sprite_pso_alpha_point_ ? sprite_pso_alpha_point_ : sprite_pso_alpha_);
            set_root(sprite_root_sig_);
            cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
            D3D12_GPU_DESCRIPTOR_HANDLE gh = srv_heap_->GetGPUDescriptorHandleForHeapStart();
            gh.ptr += static_cast<SIZE_T>(builtin_sprites_[BS_BG_SQUARE].srv_slot) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(1, gh);
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            cmd_->DrawInstanced(4, 1, 0, 0);
        }

        if (chart.settings.bg_default_shape_type != 2 && builtin_sprites_[BS_TILE_CEMENT].res) {
            struct DefaultShapeSpec {
                float x, y, rot_deg, sx, sy;
                float r, g, b, a;
            };
            static const DefaultShapeSpec kShapes[8] = {
                {  7.4315f, -4.2120f,  0.0000f,  3.8004f, 1.2447f, 0.2870f, 0.1635f, 0.2725f, 0.5590f }, // a
                {  9.2560f, -3.6660f,  0.0000f,  3.0019f, 1.0000f, 0.0131f, 0.3710f, 0.2779f, 0.3600f }, // b
                {  6.5710f,  1.1530f,  7.4898f,  3.3076f, 3.3449f, 0.0359f, 0.0493f, 0.0560f, 0.5970f }, // c
                { 10.2100f,  2.5800f,  0.0000f,  1.8328f, 1.8233f, 0.1887f, 0.1369f, 0.0000f, 0.6970f }, // d
                {  8.7290f,  3.0070f,  0.0000f,  1.5438f, 1.5342f, 0.2057f, 0.1263f, 0.2310f, 0.4090f }, // e
                {  5.9700f,  2.1000f, -6.7256f, 12.2800f, 0.0800f, 0.1290f, 0.2036f, 0.2240f, 0.4840f }, // g
                {  7.4500f, -2.7290f,  4.1305f, 21.9698f, 0.0685f, 0.1984f, 0.1947f, 0.3220f, 0.7590f }, // h
                {  6.7428f,  2.4750f,  8.2761f, 11.8401f, 0.0813f, 0.3010f, 0.2037f, 0.2771f, 0.6160f }, // i
            };
            const bool single_col = (chart.settings.bg_default_shape_type == 1);
            float sh_col[4]{};
            unpack_rgba(chart.settings.bg_default_shape_color, sh_col);

            const float par_cam_x = fc.cam_x * 0.5f;
            const float par_cam_y = fc.cam_y * 0.5f;

            set_pso(sprite_pso_alpha_);
            set_root(sprite_root_sig_);
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);

            D3D12_GPU_DESCRIPTOR_HANDLE white_gh = srv_heap_->GetGPUDescriptorHandleForHeapStart();
            white_gh.ptr += static_cast<SIZE_T>(builtin_sprites_[BS_TILE_CEMENT].srv_slot) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(1, white_gh);

            for (const auto& s : kShapes) {
                SpriteConstants sc{};
                sc.cam_x = fc.cam_x;
                sc.cam_y = fc.cam_y;
                sc.cam_cos = fc.cos_r;
                sc.cam_sin = fc.sin_r;
                sc.scale_x = fc.scale_x;
                sc.scale_y = fc.scale_y;
                sc.sp_x = par_cam_x + s.x / kUnitScale;
                sc.sp_y = par_cam_y + s.y / kUnitScale;
                sc.half_w = (s.sx * 0.5f) / kUnitScale;
                sc.half_h = (s.sy * 0.5f) / kUnitScale;
                const float r_rad = s.rot_deg * kDegToRad;
                sc.sp_cos = std::cos(r_rad);
                sc.sp_sin = std::sin(r_rad);
                sc.tile_x = 1.0f;
                sc.tile_y = 1.0f;
                sc.rel_to = 0.0f;
                sc.premul = 0.0f;
                sc.r = single_col ? sh_col[0] : s.r;
                sc.g = single_col ? sh_col[1] : s.g;
                sc.b = single_col ? sh_col[2] : s.b;
                sc.a = s.a;
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
                cmd_->DrawInstanced(4, 1, 0, 0);
            }

            if (builtin_sprites_[BS_BG_TRIANGLE].res) {
                D3D12_GPU_DESCRIPTOR_HANDLE tri_gh = srv_heap_->GetGPUDescriptorHandleForHeapStart();
                tri_gh.ptr += static_cast<SIZE_T>(builtin_sprites_[BS_BG_TRIANGLE].srv_slot) * srv_inc_;
                cmd_->SetGraphicsRootDescriptorTable(1, tri_gh);

                SpriteConstants sc{};
                sc.cam_x = fc.cam_x;
                sc.cam_y = fc.cam_y;
                sc.cam_cos = fc.cos_r;
                sc.cam_sin = fc.sin_r;
                sc.scale_x = fc.scale_x;
                sc.scale_y = fc.scale_y;
                sc.sp_x = par_cam_x + (-3.4030f - 0.654385f) / kUnitScale;
                sc.sp_y = par_cam_y + (-3.6120f - 0.646865f) / kUnitScale;
                sc.half_w = 1.487295f / kUnitScale;
                sc.half_h = 1.575965f / kUnitScale;
                sc.sp_cos = 1.0f;
                sc.sp_sin = 0.0f;
                sc.tile_x = 1.0f;
                sc.tile_y = 1.0f;
                sc.rel_to = 0.0f;
                sc.premul = 0.0f;
                sc.r = single_col ? sh_col[0] : 0.2940f;
                sc.g = single_col ? sh_col[1] : 0.224824f;
                sc.b = single_col ? sh_col[2] : 0.0f;
                sc.a = 0.3910f;
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
                cmd_->DrawInstanced(4, 1, 0, 0);
            }
        }
    }

    if (bg_flash_end > 0 && !hom_accum) {
        set_pso(pso_);
        set_root(root_sig_);
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(FrameConstants) / 4, &fc, 0);
        cmd_->SetGraphicsRootShaderResourceView(1, inst_upload_->GetGPUVirtualAddress() + offset_bytes);
        cmd_->SetGraphicsRootShaderResourceView(3, ident_slots_->GetGPUVirtualAddress());
        cmd_->SetGraphicsRootDescriptorTable(2, tile_tex_h);
        cmd_->SetGraphicsRootDescriptorTable(6, tilenone_h);
        {
            UINT c[4] = { 0u, 0u, 0u, 0u };
            cmd_->SetGraphicsRoot32BitConstants(5, 4, c, 0);
            cmd_->SetGraphicsRootShaderResourceView(4, ident_slots_->GetGPUVirtualAddress());
        }
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        cmd_->DrawInstanced(4, static_cast<UINT>(bg_flash_end), 0, 0);
    }

    // 2026-12-12（6.165）：贴图预算 12 太小 —— 90.0 s 原版同刻在同一像素上就能命中 54 个
    //   SpriteRenderer（bg1 / flare 31033 / huge-square Difference / rekam_* 雾层 …），
    //   我方只有 12 个贴图名额，超出的装饰直接 continue 不画 ⇒ 遮不住 310 倍拉长的 flare，
    //   整屏被那条白粉带刷成 191（原版 82）。按本谱 1006 条装饰的贴图去重数量放宽到 96。
    static const int kDecoTexBudget = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_DECOTEX");
        return (s && *s) ? std::atoi(s) : 96;
    }();
    static const double kPreupMs = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_PREUP_MS");
        return (s && *s) ? std::atof(s) : 2.0;
    }();
    pump_deco_uploads(chart, frame_idx, kPreupMs);
    int tex_budget = kDecoTexBudget;
    const double base_zoom = (chart.settings.cam_zoom > 1.0) ? chart.settings.cam_zoom : 100.0;

    int bg_iters_est = 1;
    if (hom_accum) {
        if (const char* e = EngineConfig::get().raw("HYPERORBIT_HOMBGIT")) {
            bg_iters_est = std::clamp(std::atoi(e), 1, 64);
        }
    }
    size_t sprite_i_used = 0;
    if (sprite_i_ready_) {
        const size_t est_sprite_insts =
            vfx_.bg_decos.size() * static_cast<size_t>(bg_iters_est) +
            vfx_.particles.size() + world_sprites_.size() +
            overlay_sprites_.size() + vfx_.fg_decos.size() + icon_draws_.size();
        ensure_sprite_inst_capacity(est_sprite_insts);
    }
    const D3D12_GPU_DESCRIPTOR_HANDLE spr_hbase = srv_heap_->GetGPUDescriptorHandleForHeapStart();
    auto get_sprite_inst_pso = [&](uint8_t bm) -> ID3D12PipelineState* {
        if (bm == 1) return sprite_i_pso_add_;
        if (bm == 2 && sprite_i_pso_screen_) return sprite_i_pso_screen_;
        if (bm == 3 && sprite_i_pso_mul_) return sprite_i_pso_mul_;
        if (bm == 4 && sprite_i_pso_diff_) return sprite_i_pso_diff_;
        return sprite_i_pso_alpha_;
    };
    bool mask_built = false;
    int32_t mask_built_depth = 0;
    bool any_depth_mask = false;
    for (const auto& m : vfx_.mask_decos) {
        if (m.use_mask_depth) { any_depth_mask = true; break; }
    }
    auto ensure_mask_for_depth = [&](int32_t target_depth, D3D12_CPU_DESCRIPTOR_HANDLE restore_rtv) {
        if (!mask_rt_ || !sprite_pso_mask_write_) return;
        if (mask_built && (!any_depth_mask || mask_built_depth == target_depth)) return;
        const double t_mk0 = g_prof.on ? prof_now_ms() : 0.0;
        mask_built = true;
        mask_built_depth = target_depth;

        D3D12_RESOURCE_BARRIER bm_in{};
        bm_in.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        bm_in.Transition.pResource = mask_rt_;
        bm_in.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        bm_in.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        bm_in.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        cmd_->ResourceBarrier(1, &bm_in);

        D3D12_CPU_DESCRIPTOR_HANDLE mrtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
        mrtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 5) * rtv_inc_;
        cmd_->OMSetRenderTargets(1, &mrtv, FALSE, nullptr);
        const float kZeroMask[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        cmd_->ClearRenderTargetView(mrtv, kZeroMask, 0, nullptr);

        static const float kMaskPpu = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_DECO_PPU");
            return (s && *s) ? static_cast<float>(std::atof(s)) : 150.0f;
        }();
        for (const auto& m : vfx_.mask_decos) {
            if (m.use_mask_depth && (target_depth < m.mask_front_depth || target_depth > m.mask_back_depth)) continue;
            int mtid = ensure_deco_texture(chart, m.image_id, frame_idx, tex_budget);
            if (mtid < 0) continue;
            const GpuTexture& mgt = deco_textures_[mtid];
            float mhw = (static_cast<float>(mgt.orig_w) / kMaskPpu) * 0.5f * m.scale_x;
            float mhh = (static_cast<float>(mgt.orig_h) / kMaskPpu) * 0.5f * m.scale_y;
            if (m.lock_scale != 0) {
                float lock_mul = static_cast<float>(eff_zoom / base_zoom);
                mhw *= lock_mul;
                mhh *= lock_mul;
            }
            double mrot = static_cast<double>(m.rot_deg);
            if (m.rel_to != 1 && m.lock_rot != 0) mrot += cam.rot_deg;
            double mdrad = mrot * (PI / 180.0);
            SpriteConstants msc{};
            msc.cam_x = dfc.cam_x;
            msc.cam_y = dfc.cam_y;
            msc.cam_cos = dfc.cos_r;
            msc.cam_sin = dfc.sin_r;
            msc.scale_x = dfc.scale_x;
            msc.scale_y = dfc.scale_y;
            msc.sp_x = static_cast<float>(m.x);
            msc.sp_y = static_cast<float>(m.y);
            msc.half_w = mhw;
            msc.half_h = mhh;
            msc.sp_cos = static_cast<float>(std::cos(mdrad));
            msc.sp_sin = static_cast<float>(std::sin(mdrad));
            msc.tile_x = m.tile_x;
            msc.tile_y = m.tile_y;
            msc.rel_to = (m.rel_to == 1) ? 1.0f : 0.0f;
            msc.premul = 0.0f;
            msc.r = 1.0f; msc.g = 1.0f; msc.b = 1.0f; msc.a = 1.0f;
            set_pso(sprite_pso_mask_write_);
            set_root(sprite_root_sig_);
            cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &msc, 0);
            D3D12_GPU_DESCRIPTOR_HANDLE mgh = srv_heap_->GetGPUDescriptorHandleForHeapStart();
            mgh.ptr += static_cast<SIZE_T>(mgt.srv_slot) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(1, mgh);
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            cmd_->DrawInstanced(4, 1, 0, 0);
        }

        D3D12_RESOURCE_BARRIER bm_out = bm_in;
        bm_out.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        bm_out.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmd_->ResourceBarrier(1, &bm_out);
        cmd_->OMSetRenderTargets(1, &restore_rtv, FALSE, nullptr);
        if (g_prof.on) {
            const double dt = prof_now_ms() - t_mk0;
            g_prof.mask_rt_ms += dt;
            g_prof.mask_rt_cnt++;
            if (dt > g_prof.mask_rt_max) g_prof.mask_rt_max = dt;
        }
    };
    // 6.180d：装饰「人口统计」。原版 86.5 屏心命中 1054 个 SpriteRenderer（全集 21255），
    // 单个贴图族消融全为零效果 ⇒ 差值只能是「几百上千个低 α 加色精灵累积」。
    // 这里统计我方每帧 bg/fg 两条装饰批次：绘制数、α 总和、屏幕覆盖面积总和（px²，未裁剪）。
    static const bool kDecoStat = EngineConfig::get().raw("HYPERORBIT_DECOSTAT") != nullptr;
    auto draw_decos = [&](const std::vector<DecoRenderItem>& list, const char* stat_tag) {
        if (list.empty()) return;
        double stat_sum_a = 0.0, stat_sum_px = 0.0, stat_sum_a_px = 0.0;
        int stat_drawn = 0, stat_skipped = 0;
        if (EngineConfig::get().raw("HYPERORBIT_DECOLIST")) {
            static int calls = 0;
            ++calls;
            std::fprintf(stderr, "[DecoList] call=%d n=%zu frame=%d\n", calls, list.size(), frame_idx);
        }
        static const char* kSkipImg = EngineConfig::get().raw("HYPERORBIT_SKIPIMG");   // 逗号分隔的图名子串，调试用
        // 6.223：反向开关——只画名字含该子串的装饰（定位"某张卡到底是谁画的"）
        static const char* kOnlyImg = EngineConfig::get().raw("HYPERORBIT_ONLYIMG");
        // 6.221：按层 + dep 区间二分（bg 层 1295 条单精灵消融无效，只能整段剪）
        //   HYPERORBIT_BGDEPLO / HYPERORBIT_BGDEPHI 只对 lay=bg 生效，闭区间。
        static const bool kBgDepBisect = [] {
            return EngineConfig::get().raw("HYPERORBIT_BGDEPLO") || EngineConfig::get().raw("HYPERORBIT_BGDEPHI");
        }();
        static const double kBgDepLo = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_BGDEPLO");
            return (s && *s) ? std::atof(s) : -1e9;
        }();
        static const double kBgDepHi = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_BGDEPHI");
            return (s && *s) ? std::atof(s) : 1e9;
        }();
        const bool is_bg_pass = (std::strcmp(stat_tag, "bg") == 0);
        const bool can_batch = sprite_i_ready_ && (sprite_i_used < sprite_i_cap_);
        UINT batch_slot = 0;
        uint8_t batch_blend = 0;
        size_t batch_start = 0;
        size_t batch_count = 0;
        bool inst_cb_bound = false;
        float bound_premul = -1.0f;
        static const bool kGrabOpt = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_GRABOPT");
            return !s || *s != '0';
        }();
        struct ProgDrawItem {
            SpriteConstants sc;
            UINT srv_slot;
            int x0, y0, x1, y1;
            int32_t depth;
            bool need_mask;
            bool need_grab;
        };
        std::vector<ProgDrawItem> prog_batch;
        bool prog_has_mask = false;
        bool prog_has_grab = false;
        int32_t prog_mask_depth = 0;

        auto calc_screen_rect = [&](float sp_x_f, float sp_y_f, float hw_f, float hh_f,
                                    float c_v, float s_v, bool rel_cam,
                                    int& x0, int& y0, int& x1, int& y1) -> bool {
            if (hw_f == 0.0f || hh_f == 0.0f) return false;
            const float cx[4] = {-1.0f, 1.0f, -1.0f, 1.0f};
            const float cy[4] = {-1.0f, -1.0f, 1.0f, 1.0f};
            float min_x = 1e30f, max_x = -1e30f, min_y = 1e30f, max_y = -1e30f;
            const float fw = static_cast<float>(width_);
            const float fh = static_cast<float>(height_);
            for (int k = 0; k < 4; ++k) {
                const float lx = cx[k] * hw_f;
                const float ly = cy[k] * hh_f;
                const float rx = lx * c_v - ly * s_v;
                const float ry = lx * s_v + ly * c_v;
                const float px_w = sp_x_f + rx;
                const float py_w = sp_y_f + ry;
                float csx, csy;
                if (rel_cam) {
                    csx = px_w;
                    csy = py_w;
                } else {
                    const float wx = px_w - dfc.cam_x;
                    const float wy = py_w - dfc.cam_y;
                    csx = wx * dfc.cos_r + wy * dfc.sin_r;
                    csy = -wx * dfc.sin_r + wy * dfc.cos_r;
                }
                const float ndc_x = csx * dfc.scale_x;
                const float ndc_y = csy * dfc.scale_y;
                const float sx = (ndc_x * 0.5f + 0.5f) * fw;
                const float sy = (-ndc_y * 0.5f + 0.5f) * fh;
                if (sx < min_x) min_x = sx;
                if (sx > max_x) max_x = sx;
                if (sy < min_y) min_y = sy;
                if (sy > max_y) max_y = sy;
            }
            const int W = static_cast<int>(width_);
            const int H = static_cast<int>(height_);
            x0 = std::clamp(static_cast<int>(std::floor(min_x)) - 2, 0, W);
            x1 = std::clamp(static_cast<int>(std::ceil(max_x)) + 2, 0, W);
            y0 = std::clamp(static_cast<int>(std::floor(min_y)) - 2, 0, H);
            y1 = std::clamp(static_cast<int>(std::ceil(max_y)) + 2, 0, H);
            return (x0 < x1) && (y0 < y1);
        };

        auto flush_prog_batch = [&]() {
            if (prog_batch.empty()) return;
            D3D12_CPU_DESCRIPTOR_HANDLE cur_rtv = (bgsep && is_bg_pass) ? bg_rtv : main_rtv;
            if (prog_has_mask) {
                ensure_mask_for_depth(prog_mask_depth, cur_rtv);
            }
            if (prog_has_grab) {
                ID3D12Resource* cur_rt_res = (bgsep && is_bg_pass) ? bg_rt_
                                           : (need_post ? scene_rt_ : backbuffers_[frame_idx]);
                D3D12_RESOURCE_BARRIER b_in[2]{};
                b_in[0].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                b_in[0].Transition.pResource = cur_rt_res;
                b_in[0].Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
                b_in[0].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
                b_in[0].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                b_in[1].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                b_in[1].Transition.pResource = grab_rt_;
                b_in[1].Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
                b_in[1].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
                b_in[1].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                cmd_->ResourceBarrier(2, b_in);

                D3D12_TEXTURE_COPY_LOCATION dst_loc{};
                dst_loc.pResource = grab_rt_;
                dst_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
                dst_loc.SubresourceIndex = 0;
                D3D12_TEXTURE_COPY_LOCATION src_loc{};
                src_loc.pResource = cur_rt_res;
                src_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
                src_loc.SubresourceIndex = 0;
                for (const auto& item : prog_batch) {
                    if (!item.need_grab) continue;
                    D3D12_BOX box{};
                    box.left = static_cast<UINT>(item.x0);
                    box.top = static_cast<UINT>(item.y0);
                    box.front = 0;
                    box.right = static_cast<UINT>(item.x1);
                    box.bottom = static_cast<UINT>(item.y1);
                    box.back = 1;
                    cmd_->CopyTextureRegion(&dst_loc, static_cast<UINT>(item.x0), static_cast<UINT>(item.y0), 0, &src_loc, &box);
                }
                if (g_prof.on) g_prof.grab_copy_cnt++;

                D3D12_RESOURCE_BARRIER b_out[2]{};
                b_out[0] = b_in[0];
                b_out[0].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
                b_out[0].Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
                b_out[1] = b_in[1];
                b_out[1].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
                b_out[1].Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
                cmd_->ResourceBarrier(2, b_out);
            }

            set_pso(sprite_pso_blend_);
            set_root(sprite_blend_root_sig_);
            D3D12_GPU_DESCRIPTOR_HANDLE gbh = spr_hbase;
            gbh.ptr += static_cast<SIZE_T>(GRAB_SRV_SLOT) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(2, gbh);
            D3D12_GPU_DESCRIPTOR_HANDLE mkh = spr_hbase;
            mkh.ptr += static_cast<SIZE_T>(MASK_SRV_SLOT) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(3, mkh);
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            for (const auto& item : prog_batch) {
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &item.sc, 0);
                D3D12_GPU_DESCRIPTOR_HANDLE gh = spr_hbase;
                gh.ptr += static_cast<SIZE_T>(item.srv_slot) * srv_inc_;
                cmd_->SetGraphicsRootDescriptorTable(1, gh);
                cmd_->DrawInstanced(4, 1, 0, 0);
                if (prof) { ++g_prof.c_spr_draw; ++g_prof.c_pso_set; }
            }
            prog_batch.clear();
            prog_has_mask = false;
            prog_has_grab = false;
        };
        auto flush_deco_batch = [&]() {
            if (batch_count == 0) return;
            set_pso(get_sprite_inst_pso(batch_blend));
            set_root(sprite_i_root_sig_);
            const float want_premul = (batch_blend != 0) ? 1.0f : 0.0f;
            if (!inst_cb_bound || bound_premul != want_premul) {
                SpriteInstCB cb{};
                cb.cam_x = dfc.cam_x;
                cb.cam_y = dfc.cam_y;
                cb.cam_cos = dfc.cos_r;
                cb.cam_sin = dfc.sin_r;
                cb.scale_x = dfc.scale_x;
                cb.scale_y = dfc.scale_y;
                cb.premul = want_premul;
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteInstCB) / 4, &cb, 0);
                inst_cb_bound = true;
                bound_premul = want_premul;
            }
            D3D12_GPU_DESCRIPTOR_HANDLE gh = spr_hbase;
            gh.ptr += static_cast<SIZE_T>(batch_slot) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(1, gh);
            cmd_->SetGraphicsRootShaderResourceView(
                2, sprite_i_upload_->GetGPUVirtualAddress()
                       + static_cast<UINT64>(frame_idx) * sprite_i_cap_ * sizeof(SpriteInst)
                       + static_cast<UINT64>(batch_start) * sizeof(SpriteInst));
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            cmd_->DrawInstanced(4, static_cast<UINT>(batch_count), 0, 0);
            if (prof) ++g_prof.c_inst_draw;
            batch_count = 0;
        };

        for (const auto& d : list) {
            if (kBgDepBisect && is_bg_pass &&
                (static_cast<double>(d.depth) < kBgDepLo || static_cast<double>(d.depth) > kBgDepHi)) continue;
            if (kOnlyImg && *kOnlyImg) {
                if (static_cast<size_t>(d.image_id) >= chart.image_names.size()) continue;
                if (chart.image_names[static_cast<size_t>(d.image_id)].find(kOnlyImg) == std::string::npos) continue;
            }
            if (kSkipImg && *kSkipImg && static_cast<size_t>(d.image_id) < chart.image_names.size()) {
                const std::string& nm = chart.image_names[static_cast<size_t>(d.image_id)];
                std::string keys(kSkipImg);
                size_t p = 0;
                bool hit = false;
                while (p <= keys.size()) {
                    size_t q = keys.find(',', p);
                    std::string one = keys.substr(p, (q == std::string::npos ? keys.size() : q) - p);
                    if (!one.empty() && nm.find(one) != std::string::npos) { hit = true; break; }
                    if (q == std::string::npos) break;
                    p = q + 1;
                }
                if (hit) continue;
            }
            int tid = ensure_deco_texture(chart, d.image_id, frame_idx, tex_budget);
            if (tid < 0) { ++stat_skipped; continue; }
            // 调试：HYPERORBIT_DECODRAW=1 打印真正进入绘制的每个装饰（bg/fg 两条都会经过这里）
            static const bool kDrawLog = EngineConfig::get().raw("HYPERORBIT_DECODRAW") != nullptr;
            if (kDrawLog) {
                const char* nm = (d.image_id >= 0 && static_cast<size_t>(d.image_id) < chart.image_names.size())
                                     ? chart.image_names[static_cast<size_t>(d.image_id)].c_str() : "?";
                std::fprintf(stderr, "[Draw] '%s' x=%.1f y=%.1f sc=%.2fx%.2f a=%.2f blend=%d depth=%.0f rot=%.1f\n",
                             nm, static_cast<double>(d.x), static_cast<double>(d.y),
                             static_cast<double>(d.scale_x), static_cast<double>(d.scale_y),
                             static_cast<double>(d.a), static_cast<int>(d.blend_mode),
                             static_cast<double>(d.depth), static_cast<double>(d.rot_deg));
            }
            const GpuTexture& gt = deco_textures_[tid];
            float zoom_mul = static_cast<float>(eff_zoom / 100.0);
            // SRC: TextureManager.cs:63 `CustomSprite(..., float pixelsPerUnit = 100f)`，
            // scrVisualDecoration.cs:265 世界尺寸 = 纹理像素 / pixelsPerUnit × scale。
            // 之前这里用 150 是又一次迁就 720p 对比的凑数，装饰整体被缩小 1/1.5。
            // 2026-12-10 改为源码值 100：t=33 的巨型黑盘 sc[190,185] 在世界坐标半宽 = 1000/100*0.5*1.9
            // = 9.5 单位；实测原版 v35.89 该盘半径 455px、我们 46.2px/单位 → 应为 9.85 单位，
            // ppu=100 给出 439px（差 3.6%，落在缩放补间误差内）；ppu=150 只有 293px，肉眼可见偏小。
            // 装饰尺寸 = 贴图px / kDecoPpu * scale * 0.5（半宽高）。
            // 源码口径装饰尺寸是「世界单位」，而原版 tileSize=1.5（相邻砖世界距 1.5 单位，Mod 实测），
            // 我方 1 砖 = 1 单位 ⇒ 原版单位 = 2/3 砖 ⇒ 装饰要按 100*(1.5) = 150 ppu 折算。
            // 实测（172 s flare 增量场）：ppu100 dMean+41.9 / ppu120 +36.5 / **ppu150 +23.9**（原版 +21.9），
            // 竖向 10 带 ppu150 = 56 55 48 36 20 14 6 3 1 1（原版 51 51 43 31 20 13 7 3 1 -1）。
            static const float kDecoPpu = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_DECO_PPU");
                // 台账 6.113：配套 162 px/单位(原版 1.5 砖/单位)，ppu 用 100*1.5=150，
                // 这样「贴图像素 → 世界尺寸」与「世界尺寸 → 屏幕像素」两步都按原版口径，尺寸不变、位置还原。
                return (s && *s) ? static_cast<float>(std::atof(s)) : 150.0f;
            }();
            // 6.262：装饰 scale 是**百分比**，且 **0 表示"原始尺寸"（×1）**，不是 0 倍。
            //   证据（同刻 DECOLIST，86.750）：
            //     `rekam_cloud` ow=2112 oh=1188 sc=6000.000,0.000 ⇒ 旧写法 hw=42240/hh=0（退化成零高，整条丢掉）；
            //     `rekam_cloud` sc=0.000,0.000 ⇒ 旧写法 hw=0（同样丢掉）；
            //     `rekam_sine`  ow=1998 oh=300 sc=3000.000,0.000 tile=100x1 ⇒ 同样是零高。
            //   谱面里 `[0,0]` 出现 235 次、`[0,200]` 50 次、`[100,100]` 37 次、`[6000,0]` 一类大量存在，
            //   全部是"百分比 + 0=原始"的口径 ⇒ factor = (v>0 ? v/100 : 1)。
            // 6.266：**回退到原始"scale 直接当倍数"**。6.261/6.265 两次改口径都被证伪（详见台账 6.266）：
            //   底图均值"对上"是假象 —— 把 406 条原版不画的单/双轴 0 装饰全画了出来，
            //   其中 `rekam5_trns1`（纯黑、depth -32760）直接糊住砖链（中心 16.4 vs 原版 84）。
            //   真正的装饰尺寸口径（百分比？ppu？单轴 0 语义？）要另做一次受控取证，
            //   在那之前保持原状：0 轴 ⇒ 零面积 ⇒ 不画，视觉上与 `HYPERORBIT_DECOZ1=0` 等价。
            float eff_sx = d.scale_x;
            float eff_sy = d.scale_y;
            // 6.267 受控实验开关：HYPERORBIT_DECOZ_EQ=1 时按「百分比 + 单轴0等比 + 双轴0不画」解释，
            //   配合 HYPERORBIT_ONLYIMG=<贴图> 单画一条装饰，直接量它自己的像素尺寸/亮度，不掺别的层。
            static const bool kZEq = [] {
                const char* s = EngineConfig::get().raw("HYPERORBIT_DECOZ_EQ");
                return s && *s == '1';
            }();
            if (kZEq) {
                eff_sx = d.scale_x * 0.01f;
                eff_sy = d.scale_y * 0.01f;
                if (eff_sx == 0.0f && eff_sy == 0.0f) continue;
                if (eff_sx == 0.0f) eff_sx = eff_sy;
                else if (eff_sy == 0.0f) eff_sy = eff_sx;
            }
            float hw = (static_cast<float>(gt.orig_w) / kDecoPpu) * 0.5f * eff_sx;
            float hh = (static_cast<float>(gt.orig_h) / kDecoPpu) * 0.5f * eff_sy;
            double sp_x = d.x;
            double sp_y = d.y;
            if (EngineConfig::get().raw("HYPERORBIT_DECOLIST") || (EngineConfig::get().raw("HYPERORBIT_DECODBG") && frame_idx < 2)) {
                const char* nm = (static_cast<size_t>(d.image_id) < chart.image_names.size())
                                     ? chart.image_names[static_cast<size_t>(d.image_id)].c_str() : "?";
                std::fprintf(stderr, "[Draw] f=%d lay=%s i=%d tag=['%.*s'] '%s' tid=%d ow=%u oh=%u sc=%.3f,%.3f hw=%.2f hh=%.2f at=%.1f,%.1f rel=%d lock=%d a=%.2f tuv=%.2f,%.2f piv=%.2f,%.2f bl=%d rgb=%.3f/%.3f/%.3f dep=%d\n",
                             frame_idx, stat_tag, d.seq, static_cast<int>(d.tag.size()), d.tag.data(), nm, tid, gt.orig_w, gt.orig_h, d.scale_x, d.scale_y, hw, hh, sp_x, sp_y,
                             static_cast<int>(d.rel_to), static_cast<int>(d.lock_scale), d.a,
                             static_cast<double>(d.tile_x), static_cast<double>(d.tile_y),
                             static_cast<double>(d.pivot_x), static_cast<double>(d.pivot_y),
                             static_cast<int>(d.blend_mode), static_cast<double>(d.r), static_cast<double>(d.g), static_cast<double>(d.b), d.depth);
            }
            if (d.lock_scale != 0) {
                float lock_mul = static_cast<float>(eff_zoom / base_zoom);
                hw *= lock_mul;
                hh *= lock_mul;
            }
            if (kDecoStat) {
                ++stat_drawn;
                stat_sum_a += static_cast<double>(d.a);
                const double px = static_cast<double>(hw * 2.0 * dfc.scale_x * 960.0) *
                                  static_cast<double>(hh * 2.0 * dfc.scale_y * 540.0);
                stat_sum_px += px;
                stat_sum_a_px += px * static_cast<double>(d.a);
            }
            double rot_deg = static_cast<double>(d.rot_deg);
            if (d.rel_to != 1 && d.lock_rot != 0) {
                rot_deg += cam.rot_deg;
            }
            // 调试：HYPERORBIT_DECOSCREEN=1 打印该装饰在屏幕上的实际像素半宽/半高（含 rot 后的轴投影），
            // 用来核对「谱面 scale×贴图尺寸」到底落到多少像素，排除口径推理误差。
            if (EngineConfig::get().raw("HYPERORBIT_DECOSCREEN")) {
                const char* nm2 = (static_cast<size_t>(d.image_id) < chart.image_names.size())
                                      ? chart.image_names[static_cast<size_t>(d.image_id)].c_str() : "?";
                const double rc = std::cos(rot_deg * PI / 180.0), rs = std::sin(rot_deg * PI / 180.0);
                const double px_x = (std::abs(rc) * hw + std::abs(rs) * hh) * dfc.scale_x * 960.0;
                const double px_y = (std::abs(rs) * hw + std::abs(rc) * hh) * dfc.scale_y * 540.0;
                std::fprintf(stderr, "[Scr] '%s' rot=%.1f half=(%.2f,%.2f)u -> screen half=(%.0f,%.0f)px full=(%.0f,%.0f)px a=%.2f\n",
                             nm2, rot_deg, static_cast<double>(hw), static_cast<double>(hh),
                             px_x, px_y, px_x * 2.0, px_y * 2.0, static_cast<double>(d.a));
            }
            double drad = rot_deg * (PI / 180.0);
            const float sp_cos = static_cast<float>(std::cos(drad));
            const float sp_sin = static_cast<float>(std::sin(drad));

            const bool need_mask = (d.masking_type == 2 || d.masking_type == 3);
            const bool use_prog = (d.blend_mode >= 4 || need_mask) && sprite_pso_blend_ && grab_rt_ && mask_rt_ &&
                                  (need_post || scene_format_ == DXGI_FORMAT_R8G8B8A8_UNORM);
            if (use_prog) {
                flush_deco_batch();
                inst_cb_bound = false;
                SpriteConstants sc{};
                sc.cam_x = dfc.cam_x;
                sc.cam_y = dfc.cam_y;
                sc.cam_cos = dfc.cos_r;
                sc.cam_sin = dfc.sin_r;
                sc.scale_x = dfc.scale_x;
                sc.scale_y = dfc.scale_y;
                sc.sp_x = static_cast<float>(sp_x);
                sc.sp_y = static_cast<float>(sp_y);
                sc.half_w = hw;
                sc.half_h = hh;
                sc.sp_cos = sp_cos;
                sc.sp_sin = sp_sin;
                sc.tile_x = d.tile_x;
                sc.tile_y = d.tile_y;
                sc.rel_to = (d.rel_to == 1) ? 1.0f : 0.0f;
                sc.premul = static_cast<float>(d.blend_mode + (need_mask ? (static_cast<int>(d.masking_type) * 16) : 0));
                sc.r = d.r; sc.g = d.g; sc.b = d.b; sc.a = d.a;

                if (kGrabOpt) {
                    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
                    if (!calc_screen_rect(sc.sp_x, sc.sp_y, hw, hh, sp_cos, sp_sin, d.rel_to == 1, x0, y0, x1, y1)) {
                        continue;
                    }
                    const bool need_grab = (d.blend_mode >= 1);
                    if (need_mask && any_depth_mask && prog_has_mask && d.depth != prog_mask_depth) {
                        flush_prog_batch();
                    }
                    if (need_grab && !prog_batch.empty()) {
                        bool overlap = false;
                        for (const auto& prev : prog_batch) {
                            if (!(x1 <= prev.x0 || x0 >= prev.x1 || y1 <= prev.y0 || y0 >= prev.y1)) {
                                overlap = true;
                                break;
                            }
                        }
                        if (overlap) flush_prog_batch();
                    }
                    if (need_mask) {
                        prog_has_mask = true;
                        prog_mask_depth = d.depth;
                    }
                    if (need_grab) prog_has_grab = true;
                    prog_batch.push_back(ProgDrawItem{sc, gt.srv_slot, x0, y0, x1, y1, d.depth, need_mask, need_grab});
                } else {
                    D3D12_CPU_DESCRIPTOR_HANDLE cur_rtv = (bgsep && is_bg_pass) ? bg_rtv : main_rtv;
                    if (need_mask) {
                        ensure_mask_for_depth(d.depth, cur_rtv);
                    }
                    if (d.blend_mode >= 1) {
                        ID3D12Resource* cur_rt_res = (bgsep && is_bg_pass) ? bg_rt_
                                                   : (need_post ? scene_rt_ : backbuffers_[frame_idx]);
                        D3D12_RESOURCE_BARRIER b_in[2]{};
                        b_in[0].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                        b_in[0].Transition.pResource = cur_rt_res;
                        b_in[0].Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
                        b_in[0].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
                        b_in[0].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                        b_in[1].Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                        b_in[1].Transition.pResource = grab_rt_;
                        b_in[1].Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
                        b_in[1].Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
                        b_in[1].Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                        cmd_->ResourceBarrier(2, b_in);
                        cmd_->CopyResource(grab_rt_, cur_rt_res);
                        if (g_prof.on) g_prof.grab_copy_cnt++;
                        D3D12_RESOURCE_BARRIER b_out[2]{};
                        b_out[0] = b_in[0];
                        b_out[0].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
                        b_out[0].Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
                        b_out[1] = b_in[1];
                        b_out[1].Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
                        b_out[1].Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
                        cmd_->ResourceBarrier(2, b_out);
                    }
                    set_pso(sprite_pso_blend_);
                    set_root(sprite_blend_root_sig_);
                    cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
                    D3D12_GPU_DESCRIPTOR_HANDLE gh = spr_hbase;
                    gh.ptr += static_cast<SIZE_T>(gt.srv_slot) * srv_inc_;
                    cmd_->SetGraphicsRootDescriptorTable(1, gh);
                    D3D12_GPU_DESCRIPTOR_HANDLE gbh = spr_hbase;
                    gbh.ptr += static_cast<SIZE_T>(GRAB_SRV_SLOT) * srv_inc_;
                    cmd_->SetGraphicsRootDescriptorTable(2, gbh);
                    D3D12_GPU_DESCRIPTOR_HANDLE mkh = spr_hbase;
                    mkh.ptr += static_cast<SIZE_T>(MASK_SRV_SLOT) * srv_inc_;
                    cmd_->SetGraphicsRootDescriptorTable(3, mkh);
                    set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
                    cmd_->DrawInstanced(4, 1, 0, 0);
                    if (prof) { ++g_prof.c_spr_draw; ++g_prof.c_pso_set; }
                }
            } else if (can_batch && sprite_i_used < sprite_i_cap_) {
                flush_prog_batch();
                if (batch_count > 0 && (gt.srv_slot != batch_slot || d.blend_mode != batch_blend)) {
                    flush_deco_batch();
                }
                if (batch_count == 0) {
                    batch_slot = gt.srv_slot;
                    batch_blend = d.blend_mode;
                    batch_start = sprite_i_used;
                }
                SpriteInst& it = sprite_i_mapped_[static_cast<size_t>(frame_idx) * sprite_i_cap_ + sprite_i_used];
                it.x = static_cast<float>(sp_x);
                it.y = static_cast<float>(sp_y);
                it.half_w = hw;
                it.half_h = hh;
                it.cos_v = sp_cos;
                it.sin_v = sp_sin;
                it.r = d.r; it.g = d.g; it.b = d.b; it.a = d.a;
                it.tile_x = d.tile_x;
                it.tile_y = d.tile_y;
                it.rel_to = (d.rel_to == 1) ? 1.0f : 0.0f;
                it.pad = 0.0f;
                ++sprite_i_used;
                ++batch_count;
            } else {
                flush_prog_batch();
                flush_deco_batch();
                inst_cb_bound = false;
                SpriteConstants sc{};
                sc.cam_x = dfc.cam_x;
                sc.cam_y = dfc.cam_y;
                sc.cam_cos = dfc.cos_r;
                sc.cam_sin = dfc.sin_r;
                sc.scale_x = dfc.scale_x;
                sc.scale_y = dfc.scale_y;
                sc.sp_x = static_cast<float>(sp_x);
                sc.sp_y = static_cast<float>(sp_y);
                sc.half_w = hw;
                sc.half_h = hh;
                sc.sp_cos = sp_cos;
                sc.sp_sin = sp_sin;
                sc.tile_x = d.tile_x;
                sc.tile_y = d.tile_y;
                sc.rel_to = (d.rel_to == 1) ? 1.0f : 0.0f;
                sc.premul = (d.blend_mode != 0) ? 1.0f : 0.0f;
                sc.r = d.r; sc.g = d.g; sc.b = d.b; sc.a = d.a;

                ID3D12PipelineState* blend_pso = sprite_pso_alpha_;
                if (d.blend_mode == 1) blend_pso = sprite_pso_add_;
                else if (d.blend_mode == 2) blend_pso = sprite_pso_screen_;
                else if (d.blend_mode == 3) blend_pso = sprite_pso_mul_;
                else if (d.blend_mode == 4) blend_pso = sprite_pso_diff_;
                set_pso(blend_pso);
                set_root(sprite_root_sig_);
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
                D3D12_GPU_DESCRIPTOR_HANDLE gh = spr_hbase;
                gh.ptr += static_cast<SIZE_T>(gt.srv_slot) * srv_inc_;
                cmd_->SetGraphicsRootDescriptorTable(1, gh);
                set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
                cmd_->DrawInstanced(4, 1, 0, 0);
                if (prof) { ++g_prof.c_spr_draw; ++g_prof.c_pso_set; }
            }
        }
        flush_deco_batch();
        flush_prog_batch();
        if (kDecoStat) {
            std::fprintf(stderr, "[DecoStat] %s t=%.3f n=%d skip=%d sumA=%.2f sumPx=%.0f sumAPx=%.0f frame=%d\n",
                         stat_tag, static_cast<double>(hud.time_sec), stat_drawn, stat_skipped,
                         stat_sum_a, stat_sum_px, stat_sum_a_px, frame_idx);
        }
    };

    if (bgsep) {
        cmd_->OMSetRenderTargets(1, &bg_rtv, FALSE, nullptr);
        if (EngineConfig::get().raw("HYPERORBIT_BGSEP_DBG")) {
            std::fprintf(stderr, "[BgSep] bg_rtv.ptr=0x%llx n=%zu first=(%.2f,%.2f,%.2f,%.2f) pos=%.1f,%.1f sc=%.2f,%.2f depth=%d\n",
                         static_cast<unsigned long long>(bg_rtv.ptr), vfx_.bg_decos.size(),
                         vfx_.bg_decos.empty() ? 0.0 : static_cast<double>(vfx_.bg_decos[0].r),
                         vfx_.bg_decos.empty() ? 0.0 : static_cast<double>(vfx_.bg_decos[0].g),
                         vfx_.bg_decos.empty() ? 0.0 : static_cast<double>(vfx_.bg_decos[0].b),
                         vfx_.bg_decos.empty() ? 0.0 : static_cast<double>(vfx_.bg_decos[0].a),
                         vfx_.bg_decos.empty() ? 0.0 : vfx_.bg_decos[0].x,
                         vfx_.bg_decos.empty() ? 0.0 : vfx_.bg_decos[0].y,
                         vfx_.bg_decos.empty() ? 0.0 : static_cast<double>(vfx_.bg_decos[0].scale_x),
                         vfx_.bg_decos.empty() ? 0.0 : static_cast<double>(vfx_.bg_decos[0].scale_y),
                         vfx_.bg_decos.empty() ? 0 : vfx_.bg_decos[0].depth);
        }
    }
    {
        // 6.210：HOM 背景累积。原版背景相机 `clearFlags=Depth` ⇒ 每帧只把新的背景装饰叠上去，
        // 永不擦除；Background Flash 黑罩住在 layer 10（=背景相机层），所以它在背景层内按 (1-a)
        // 逐帧擦掉累积，而不是擦整帧。见 docs\原版对齐台账.md 6.209。
        // HYPERORBIT_HOMBGIT=N 在**一帧内**多迭代 N 次，用来验证「累积收敛成固定点、与帧数无关」。
        int bg_iters = 1;
        if (hom_accum) {
            if (const char* e = EngineConfig::get().raw("HYPERORBIT_HOMBGIT")) {
                bg_iters = std::atoi(e);
                if (bg_iters < 1) bg_iters = 1;
                if (bg_iters > 64) bg_iters = 64;
            }
        }
        static const bool kNoBgDraw = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_NOBG");   // 6.220：整层背景不画，用于量净贡献
            return s && *s == '1';
        }();
        for (int it = 0; it < bg_iters; ++it) {
            if (hom_accum && bg_flash_end > 0) {
                if (EngineConfig::get().raw("HYPERORBIT_BGSEP_DBG")) {
                    std::fprintf(stderr, "[BgVeil] it=%d/%d n=%zu t=%.3f\n", it, bg_iters,
                                 bg_flash_end, static_cast<double>(hud.time_sec));
                }
                set_pso(pso_);
                set_root(root_sig_);
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(FrameConstants) / 4, &fc, 0);
                cmd_->SetGraphicsRootShaderResourceView(1, inst_upload_->GetGPUVirtualAddress() + offset_bytes);
                cmd_->SetGraphicsRootShaderResourceView(3, ident_slots_->GetGPUVirtualAddress());
                cmd_->SetGraphicsRootDescriptorTable(2, tile_tex_h);
                cmd_->SetGraphicsRootDescriptorTable(6, tilenone_h);
                {
                    UINT c[4] = { 0u, 0u, 0u, 0u };
                    cmd_->SetGraphicsRoot32BitConstants(5, 4, c, 0);
                    cmd_->SetGraphicsRootShaderResourceView(4, ident_slots_->GetGPUVirtualAddress());
                }
                set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
                cmd_->DrawInstanced(4, static_cast<UINT>(bg_flash_end), 0, 0);
            }
            if (!kNoBgDraw) draw_decos(vfx_.bg_decos, "bg");
        }
    }
    if (bgsep) cmd_->OMSetRenderTargets(1, &main_rtv, FALSE, nullptr);

    // 粒子（AddParticle 的贴图粒子）：按自己的贴图走 sprite 通道，才能得到原版那种雾/尘/闪电的软边，
    // 而不是一大片纯色圆 quad（旧实现就是那样把整屏刷白的）。
    {
        int part_tex_budget = 8;
        UINT p_batch_slot = 0;
        size_t p_batch_start = 0;
        size_t p_batch_count = 0;
        bool p_cb_bound = false;
        auto flush_part_batch = [&]() {
            if (p_batch_count == 0) return;
            set_pso(sprite_i_pso_alpha_);
            set_root(sprite_i_root_sig_);
            if (!p_cb_bound) {
                SpriteInstCB cb{};
                cb.cam_x = fc.cam_x; cb.cam_y = fc.cam_y;
                cb.cam_cos = fc.cos_r; cb.cam_sin = fc.sin_r;
                cb.scale_x = fc.scale_x; cb.scale_y = fc.scale_y;
                cb.premul = 0.0f;
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteInstCB) / 4, &cb, 0);
                p_cb_bound = true;
            }
            D3D12_GPU_DESCRIPTOR_HANDLE gh = spr_hbase;
            gh.ptr += static_cast<SIZE_T>(p_batch_slot) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(1, gh);
            cmd_->SetGraphicsRootShaderResourceView(
                2, sprite_i_upload_->GetGPUVirtualAddress()
                       + static_cast<UINT64>(frame_idx) * sprite_i_cap_ * sizeof(SpriteInst)
                       + static_cast<UINT64>(p_batch_start) * sizeof(SpriteInst));
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            cmd_->DrawInstanced(4, static_cast<UINT>(p_batch_count), 0, 0);
            if (prof) ++g_prof.c_inst_draw;
            p_batch_count = 0;
        };
        for (const auto& p : vfx_.particles) {
            if (p.image_id < 0) continue;                       // 无贴图的留给下面的白点路径
            int tid = ensure_deco_texture(chart, p.image_id, frame_idx, part_tex_budget);
            if (tid < 0) continue;
            const GpuTexture& gt = deco_textures_[tid];
            if (sprite_i_ready_ && sprite_i_used < sprite_i_cap_) {
                if (p_batch_count > 0 && gt.srv_slot != p_batch_slot) flush_part_batch();
                if (p_batch_count == 0) {
                    p_batch_slot = gt.srv_slot;
                    p_batch_start = sprite_i_used;
                }
                SpriteInst& it = sprite_i_mapped_[static_cast<size_t>(frame_idx) * sprite_i_cap_ + sprite_i_used];
                it.x = p.x; it.y = p.y;
                it.half_w = p.size; it.half_h = p.size;
                it.cos_v = 1.0f; it.sin_v = 0.0f;
                it.r = p.r; it.g = p.g; it.b = p.b; it.a = p.a;
                it.tile_x = 1.0f; it.tile_y = 1.0f; it.rel_to = 0.0f; it.pad = 0.0f;
                ++sprite_i_used;
                ++p_batch_count;
            } else {
                flush_part_batch();
                SpriteConstants sc{};
                sc.cam_x = fc.cam_x;
                sc.cam_y = fc.cam_y;
                sc.cam_cos = fc.cos_r;
                sc.cam_sin = fc.sin_r;
                sc.scale_x = fc.scale_x;
                sc.scale_y = fc.scale_y;
                sc.sp_x = p.x;
                sc.sp_y = p.y;
                sc.half_w = p.size;
                sc.half_h = p.size;
                sc.sp_cos = 1.0f;
                sc.sp_sin = 0.0f;
                sc.tile_x = 1.0f;
                sc.tile_y = 1.0f;
                sc.rel_to = 0.0f;
                sc.premul = 0.0f;
                sc.r = p.r; sc.g = p.g; sc.b = p.b; sc.a = p.a;
                set_pso(sprite_pso_alpha_);
                set_root(sprite_root_sig_);
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
                D3D12_GPU_DESCRIPTOR_HANDLE gh = spr_hbase;
                gh.ptr += static_cast<SIZE_T>(gt.srv_slot) * srv_inc_;
                cmd_->SetGraphicsRootDescriptorTable(1, gh);
                set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
                cmd_->DrawInstanced(4, 1, 0, 0);
                if (prof) { ++g_prof.c_spr_draw; ++g_prof.c_pso_set; }
            }
        }
        flush_part_batch();
    }

    // 绘制顺序：砖块 → 事件图标 → 行星拖尾 → 行星本体 → 前景
    // （拖尾必须压事件图标之上，否则图标会把拖尾盖掉；行星本体再压在拖尾之上）
    // instances_ 下标 → GPU 缓冲槽位：并行发射那帧砖块段不在 instances_ 里，
    // 它在 GPU 缓冲里占 [tile_base, tile_phys_end) 这一整段。
    // 起点用“大于”换算（下标正好等于 tile_base 表示砖块段开头，不加），
    // 终点用“大于等于”（下标等于 tile_base 表示砖块段末尾，要加上整段长度），
    // 这样跨过砖块段的区间长度自然就是“砖块段之前的部分 + 整段砖”。
    auto inst_slot_a = [&](size_t i) { return (tile_extra > 0 && i > tile_base) ? i + tile_extra : i; };
    auto inst_slot_b = [&](size_t i) { return (tile_extra > 0 && i >= tile_base) ? i + tile_extra : i; };
    // 绑 b1（色波周期）+ t4（色波颜色表）。非砖实例把 pulseLen 绑 0，VS 里的查表分支直接不成立。
    auto bind_color_lut = [&](bool with_lut, UINT slot_base = 0, float tex_inv = 0.0f,
                              float tex_ratio = 0.0f) {
        UINT len = 0;
        D3D12_GPU_VIRTUAL_ADDRESS va = 0;
        if (with_lut && col_lut_up_ && col_lut_cap_ > 0) {
            len = static_cast<UINT>(lut_len_);
            va = col_lut_up_->GetGPUVirtualAddress() +
                 static_cast<UINT64>(frame_idx) * col_lut_cap_ * 4 * sizeof(float);
        }
        if (va == 0) va = ident_slots_->GetGPUVirtualAddress();   // 占位（不会被采样）
        UINT c[4] = { len, slot_base, 0u, 0u };
        std::memcpy(&c[2], &tex_inv, sizeof(float));
        std::memcpy(&c[3], &tex_ratio, sizeof(float));
        cmd_->SetGraphicsRoot32BitConstants(5, 4, c, 0);
        cmd_->SetGraphicsRootShaderResourceView(4, va);
    };
    auto draw_inst_slots = [&](size_t slot, size_t count) {
        if (count == 0) return;
        set_pso(pso_);
        set_root(root_sig_);
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(FrameConstants) / 4, &fc, 0);
        cmd_->SetGraphicsRootShaderResourceView(1, inst_upload_->GetGPUVirtualAddress() + offset_bytes + slot * sizeof(InstanceData));
        // 恒等槽位表：槽位号就是"相对这条缓冲起点"的下标（0,1,2,...），偏移全在基址上
        cmd_->SetGraphicsRootShaderResourceView(3, ident_slots_->GetGPUVirtualAddress());
        cmd_->SetGraphicsRootDescriptorTable(2, tile_tex_h);
        cmd_->SetGraphicsRootDescriptorTable(6, tilenone_h);
        bind_color_lut(false, 0);
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        cmd_->DrawInstanced(4, static_cast<UINT>(count), 0, 0);
        if (prof) ++g_prof.c_inst_draw;
    };
    // 常驻缓存里的砖：实例本体在显存，槽位表是本帧现填的。按段下发（段内槽位连续）。
    auto draw_cached_tiles = [&]() {
        if (!cache_used || cache_total == 0 || !tile_cache_vram_) return;
        set_pso(pso_);
        set_root(root_sig_);
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(FrameConstants) / 4, &fc, 0);
        cmd_->SetGraphicsRootShaderResourceView(1, tile_cache_vram_->GetGPUVirtualAddress());
        cmd_->SetGraphicsRootDescriptorTable(2, tile_tex_h);
        cmd_->SetGraphicsRootDescriptorTable(6, tilenone_h);
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        const UINT64 slots_base_off =
            static_cast<UINT64>(frame_idx) * tile_slots_cap_ * sizeof(uint32_t);
        cmd_->SetGraphicsRootShaderResourceView(3, tile_slots_up_->GetGPUVirtualAddress() + slots_base_off);
        bind_color_lut(true);
        static const char* tc_part_env = EngineConfig::get().raw("HYPERORBIT_TC_PART");
        const int tc_only = tc_part_env ? std::atoi(tc_part_env) : -1;
        static const char* tc_cap_env = EngineConfig::get().raw("HYPERORBIT_TC_CAP");
        const long tc_cap = tc_cap_env ? std::atol(tc_cap_env) : -1;
        for (unsigned t = 0; t < cache_parts; ++t) {
            if (cache_slot_cnt[t] == 0) continue;
            if (tc_only >= 0 && static_cast<int>(t) != tc_only) continue;
            size_t cnt = cache_slot_cnt[t];
            if (tc_cap >= 0 && static_cast<size_t>(tc_cap) < cnt) cnt = static_cast<size_t>(tc_cap);
            static const char* tc_sadd_env = EngineConfig::get().raw("HYPERORBIT_TC_START_ADD");
            const long tc_sadd = tc_sadd_env ? std::atol(tc_sadd_env) : 0;
            // 段起点走 b1.gSlotBase（不靠 StartInstanceLocation，见 VSMain 注释）
            bind_color_lut(true, static_cast<UINT>(cache_slot_phys[t] + static_cast<size_t>(tc_sadd)));
            cmd_->DrawInstanced(4, static_cast<UINT>(cnt), 0, 0);
        }
    };
    // ChangeTrack 的 trackTexture：取某段砖面贴图的描述符（0 = 原版默认砖面）
    auto tile_tex_handle = [&](int32_t tid) -> D3D12_GPU_DESCRIPTOR_HANDLE {
        if (tid > 0 && static_cast<size_t>(tid) <= track_textures_.size()) {
            const GpuTexture& gt = track_textures_[static_cast<size_t>(tid) - 1];
            if (gt.res) {
                D3D12_GPU_DESCRIPTOR_HANDLE h = srv_heap_->GetGPUDescriptorHandleForHeapStart();
                h.ptr += static_cast<SIZE_T>(gt.srv_slot) * srv_inc_;
                return h;
            }
        }
        return tile_tex_h;
    };
    auto draw_inst_slots_tex = [&](size_t slot, size_t count, int32_t tid, float tscale) {
        if (count == 0) return;
        if (tid <= 0) { draw_inst_slots(slot, count); return; }
        set_pso(pso_);
        set_root(root_sig_);
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(FrameConstants) / 4, &fc, 0);
        cmd_->SetGraphicsRootShaderResourceView(1, inst_upload_->GetGPUVirtualAddress() + offset_bytes + slot * sizeof(InstanceData));
        cmd_->SetGraphicsRootShaderResourceView(3, ident_slots_->GetGPUVirtualAddress());
        cmd_->SetGraphicsRootDescriptorTable(2, tile_tex_handle(tid));
        // 原版 scrFloor.SetTrackStyle：自定义贴图时 _TileScale = customTextureScale
        // （默认贴图才是 10），_TextureRatio = w / h 用来修正非正方形贴图的横向重复。
        const GpuTexture& gt = track_textures_[static_cast<size_t>(tid) - 1];
        const float inv = 1.0f / std::max(tscale, 0.02f);
        const float ratio = (gt.orig_h > 0) ? (static_cast<float>(gt.orig_w) / static_cast<float>(gt.orig_h)) : 1.0f;
        bind_color_lut(false, 0, inv, ratio);
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        cmd_->DrawInstanced(4, static_cast<UINT>(count), 0, 0);
        if (prof) ++g_prof.c_inst_draw;
    };
    // 槽位区间 → 若干次 Draw：槽位空间里 [0, tile_base) 是前缀，按原样一次画完；
    // [tile_base, tile_base+tile_extra) 是砖块段，直写模式下被切成若干小段、段间留了
    // 空洞（按最坏情况预留），必须逐段下发；之后是尾巴（拖尾/行星/前景），
    // 整体从 tile_phys_end 开始。
    auto draw_slot_range = [&](size_t s0, size_t s1) {
        if (s1 <= s0) return;
        // 自定义砖面贴图的谱：砖段按 tex_runs_ 分段下发（每段一次贴图绑定），
        // 砖段前后的前缀/尾巴仍是默认砖面。这条路上 tile_extra 恒为 0（走单线程发射）。
        if (tex_mode) {
            if (s0 < tile_base) {
                const size_t e = std::min(s1, tile_base);
                draw_inst_slots(s0, e - s0);
            }
            const size_t a = std::max(s0, tile_base);
            const size_t b = std::min(s1, tex_tiles_end);
            if (b > a) {
                for (const auto& r : tex_runs_) {
                    if (r.e <= a) continue;
                    if (r.b >= b) break;
                    const size_t rb = std::max<size_t>(r.b, a);
                    const size_t re = std::min<size_t>(r.e, b);
                    if (re > rb) draw_inst_slots_tex(rb, re - rb, r.tex, r.scale);
                }
            }
            if (s1 > tex_tiles_end) {
                const size_t st = std::max(s0, tex_tiles_end);
                draw_inst_slots(st, s1 - st);
            }
            return;
        }
        const size_t tb = tile_base;
        const size_t tt = tile_base + tile_extra;
        if (s0 < tb) {
            const size_t e = std::min(s1, tb);
            draw_inst_slots(s0, e - s0);
        }
        const size_t lo = std::max(s0, tb);
        const size_t hi = std::min(s1, tt);
        if (hi > lo) {
            for (unsigned t = 0; t < tile_parts_used; ++t) {
                const size_t c0 = tile_cum[t];
                const size_t c1 = c0 + tile_cnt[t];
                const size_t l = std::max(lo - tb, c0);
                const size_t h = std::min(hi - tb, c1);
                if (h > l) draw_inst_slots(tile_phys[t] + (l - c0), h - l);
            }
        }
        if (s1 > tt) {
            const size_t e = std::max(s0, tt);
            draw_inst_slots(tile_phys_end + (e - tt), s1 - e);
        }
    };
    auto draw_inst_range = [&](size_t a, size_t b) {
        if (b <= a) return;
        draw_slot_range(inst_slot_a(a), inst_slot_b(b));
    };
    auto draw_sprite_one = [&](const BuiltinSpriteDraw& ws) {
        SpriteConstants sc{};
        sc.cam_x = fc.cam_x;
        sc.cam_y = fc.cam_y;
        sc.cam_cos = fc.cos_r;
        sc.cam_sin = fc.sin_r;
        sc.scale_x = fc.scale_x;
        sc.scale_y = fc.scale_y;
        sc.sp_x = ws.x;
        sc.sp_y = ws.y;
        sc.half_w = ws.half_w;
        sc.half_h = ws.half_h;
        sc.sp_cos = std::cos(ws.rot_rad);
        sc.sp_sin = std::sin(ws.rot_rad);
        sc.tile_x = 1.0f;
        sc.tile_y = 1.0f;
        sc.rel_to = 0.0f;
        sc.premul = (ws.blend_mode != 0) ? 1.0f : 0.0f;
        sc.r = ws.r; sc.g = ws.g; sc.b = ws.b; sc.a = ws.a;

        set_pso(ws.blend_mode == 1 ? sprite_pso_add_ : sprite_pso_alpha_);
        set_root(sprite_root_sig_);
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteConstants) / 4, &sc, 0);
        D3D12_GPU_DESCRIPTOR_HANDLE gh = srv_heap_->GetGPUDescriptorHandleForHeapStart();
        gh.ptr += static_cast<SIZE_T>(ws.slot) * srv_inc_;
        cmd_->SetGraphicsRootDescriptorTable(1, gh);
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        cmd_->DrawInstanced(4, 1, 0, 0);
        if (prof) { ++g_prof.c_spr_draw; ++g_prof.c_pso_set; }
    };
    auto draw_sprite_list = [&](const std::vector<BuiltinSpriteDraw>& list) {
        for (const auto& ws : list) draw_sprite_one(ws);
    };
    // 批量：把整表按原顺序写进实例缓冲，再按“连续相同 (slot, blend=0/1)”切 run 下发。
    // 混合模式 2/3/4（screen/mul/diff）数量极少，仍走单条路径，顺序不变。
    // 同一帧里 world / overlay 会各调一次 batch：命令列表整帧最后提交时才读缓冲，
    // 若两次都用段首地址，后一次会把前一次的数据覆盖掉，所以按游标往后追加。
    auto draw_sprite_batch = [&](const std::vector<BuiltinSpriteDraw>& list) {
        if (!sprite_i_ready_ || list.empty()) { draw_sprite_list(list); return; }
        if (sprite_i_used + list.size() > sprite_i_cap_) {
            // 仅当预估不足时才回退单条绘制（不销毁已录制命令引用的缓冲）
            draw_sprite_list(list);
            return;
        }
        SpriteInst* dst_base = sprite_i_mapped_ + static_cast<size_t>(frame_idx) * sprite_i_cap_
                               + sprite_i_used;
        float last_rot = 1e30f, last_cos = 1.0f, last_sin = 0.0f;
        size_t n = 0;
        for (const auto& ws : list) {
            SpriteInst& it = dst_base[n];
            it.x = ws.x; it.y = ws.y;
            it.half_w = ws.half_w; it.half_h = ws.half_h;
            // 同屏精灵的旋转大多是同一个值（弹字全部跟相机同角），缓存一下省两万次三角函数
            if (ws.rot_rad != last_rot) {
                last_rot = ws.rot_rad;
                last_cos = std::cos(ws.rot_rad);
                last_sin = std::sin(ws.rot_rad);
            }
            it.cos_v = last_cos; it.sin_v = last_sin;
            it.r = ws.r; it.g = ws.g; it.b = ws.b; it.a = ws.a;
            it.tile_x = 1.0f; it.tile_y = 1.0f; it.rel_to = 0.0f; it.pad = 0.0f;
            ++n;
        }
        const D3D12_GPU_DESCRIPTOR_HANDLE hbase = spr_hbase;
        size_t s = 0;
        while (s < list.size()) {
            const BuiltinSpriteDraw& h0 = list[s];
            size_t e = s + 1;
            while (e < list.size() && list[e].slot == h0.slot && list[e].blend_mode == h0.blend_mode) {
                ++e;
            }
            SpriteInstCB cb{};
            cb.cam_x = fc.cam_x; cb.cam_y = fc.cam_y;
            cb.cam_cos = fc.cos_r; cb.cam_sin = fc.sin_r;
            cb.scale_x = fc.scale_x; cb.scale_y = fc.scale_y;
            cb.premul = (h0.blend_mode != 0) ? 1.0f : 0.0f;
            set_pso(get_sprite_inst_pso(h0.blend_mode));
            set_root(sprite_i_root_sig_);
            cmd_->SetGraphicsRoot32BitConstants(0, sizeof(SpriteInstCB) / 4, &cb, 0);
            D3D12_GPU_DESCRIPTOR_HANDLE gh = hbase;
            gh.ptr += static_cast<SIZE_T>(h0.slot) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(1, gh);
            cmd_->SetGraphicsRootShaderResourceView(
                2, sprite_i_upload_->GetGPUVirtualAddress()
                       + static_cast<UINT64>(frame_idx) * sprite_i_cap_ * sizeof(SpriteInst)
                       + static_cast<UINT64>(sprite_i_used + s) * sizeof(SpriteInst));
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            cmd_->DrawInstanced(4, static_cast<UINT>(e - s), 0, 0);
            if (prof) ++g_prof.c_inst_draw;
            s = e;
        }
        sprite_i_used += n;
    };

    const size_t trail_mid = std::min(trail_begin, world_end);
    // 绘制顺序：砖块（事件图标按所属砖块的位置穿插进来）→ 轨道虚线 → 拖尾 → 行星本体 → 前景
    // 这样图标会像原版一样被更靠前（更靠近当前进度）的砖块遮住
    {
        size_t cursor = bg_flash_end;
        for (const auto& ic : icon_draws_) {
            size_t pos = std::min(std::max(ic.first, cursor), trail_mid);
            draw_inst_range(cursor, pos);
            draw_sprite_one(ic.second);
            cursor = pos;
        }
        if (cache_used) {
            // 缓存路径下 instances_ 里没有砖段：[bg_flash_end, tile_base) 是前缀，
            // 砖块画在它之后，再画尾巴 [tile_base, ...)。
            const size_t p = std::max(cursor, std::min(tile_base, trail_mid));
            draw_inst_range(cursor, p);
            draw_cached_tiles();
            draw_inst_range(p, trail_mid);
        } else {
            draw_inst_range(cursor, trail_mid);
        }
    }
    if (!hold_draws_.empty() && hold_pso_ && hold_root_sig_ && builtin_sprites_[BS_HOLD_TEX].res) {
        const size_t vb_bytes = hold_verts_.size() * sizeof(HoldVertex);
        if (ensure_hold_vb_capacity(vb_bytes)) {
            const size_t slice_off = static_cast<size_t>(frame_idx) * hold_vb_cap_;
            std::memcpy(hold_vb_mapped_ + slice_off, hold_verts_.data(), vb_bytes);
            D3D12_VERTEX_BUFFER_VIEW vbv{};
            vbv.BufferLocation = hold_vb_upload_->GetGPUVirtualAddress() + slice_off;
            vbv.SizeInBytes = static_cast<UINT>(vb_bytes);
            vbv.StrideInBytes = sizeof(HoldVertex);
            set_pso(hold_pso_);
            set_root(hold_root_sig_);
            cmd_->IASetVertexBuffers(0, 1, &vbv);
            set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
            D3D12_GPU_DESCRIPTOR_HANDLE hh = srv_heap_->GetGPUDescriptorHandleForHeapStart();
            hh.ptr += static_cast<SIZE_T>(builtin_sprites_[BS_HOLD_TEX].srv_slot) * srv_inc_;
            cmd_->SetGraphicsRootDescriptorTable(1, hh);
            for (const auto& hd : hold_draws_) {
                HoldConstants hc{};
                hc.cam_x = fc.cam_x;
                hc.cam_y = fc.cam_y;
                hc.cam_cos = fc.cos_r;
                hc.cam_sin = fc.sin_r;
                hc.scale_x = fc.scale_x;
                hc.scale_y = fc.scale_y;
                hc.completion = hd.completion;
                hc.angle_length = hd.angle_len;
                hc.fill_r = hd.r;
                hc.fill_g = hd.g;
                hc.fill_b = hd.b;
                hc.fill_a = hd.a;
                hc.time_sec = static_cast<float>(hud.time_sec);
                cmd_->SetGraphicsRoot32BitConstants(0, sizeof(HoldConstants) / 4, &hc, 0);
                cmd_->DrawInstanced(hd.vert_count, 1, hd.vb_offset_verts, 0);
            }
        }
    }
    draw_sprite_batch(world_sprites_);
    draw_inst_range(trail_mid, world_end);
    draw_sprite_batch(overlay_sprites_);

    // 6.167：原版 FG Flash 的 sortingLayer 是 "FgFlash"，在 "Default" 之下——
    //   88.5 s 整屏灰罩（Default/50 的 tiled 云层）盖住了黑色 Flash，Invert 之后才得到 179 而不是纯白。
    //   所以 FG Flash 必须画在 FG 装饰之前。
    draw_inst_range(world_end, fg_flash_end);

    draw_decos(vfx_.fg_decos, "fg");

    // Pass 2: Post-process scene_rt_ -> backbuffer (只在需要后处理时执行)
    if (need_post) {
    // 6.176 两段后处理：仅在 Arcade 开启时分两段（使 VideoBloom 吃到 Arcade 抬亮后的输出）；
    // 非 Arcade 时若分两段，Contrast 等滤镜会把暗部压黑后再喂给 bloom_rt_，导致 Bloom 塌陷。
    // 可用 HYPERORBIT_POSTSPLIT=0/1 显式覆盖。
    const char* ps_env = EngineConfig::get().raw("HYPERORBIT_POSTSPLIT");
    const bool post_split = (post_rt_ != nullptr) &&
        (ps_env ? (std::atoi(ps_env) != 0) : vfx_.arcade_on);
    const bool use_half = (vfx_.blur_movie > 0.5f) && (vfx_.blur_radius > 0.0f) &&
                          (vfx_.blur_fast >= 1.5f) && (half_rt_ != nullptr) &&
                          !EngineConfig::get().raw("HYPERORBIT_NOHALF") &&
                          !(EngineConfig::get().raw("HYPERORBIT_BLURMODEL") && std::atoi(EngineConfig::get().raw("HYPERORBIT_BLURMODEL")) == 1);
    if (EngineConfig::get().raw("HYPERORBIT_FDBG")) {
        std::fprintf(stderr, "[Pass] t=%.3f post_split=%d bloom_rt=%d post_rt=%d half=%d bw=%u bh=%u bl=%.3f thr=%.3f arcade=%d chroma=%d ca=%.3f cfade=%.3f\n",
                     hud.time_sec, post_split ? 1 : 0, bloom_rt_ ? 1 : 0, post_rt_ ? 1 : 0, use_half ? 1 : 0,
                     bloom_tw_, bloom_th_, static_cast<double>(vfx_.bloom_intensity),
                     static_cast<double>(vfx_.bloom_threshold), vfx_.arcade_on ? 1 : 0,
                     vfx_.chroma_on ? 1 : 0, static_cast<double>(vfx_.chroma_a), static_cast<double>(vfx_.chroma_fade));
    }

    auto build_pc = [&](float copy_mode_in) -> PostConstants {
    PostConstants pc{};
    pc.time_sec = static_cast<float>(hud.time_sec);
    pc.inv_w = fc.inv_w;
    pc.inv_h = fc.inv_h;
    // 6.62 调试：bloom 强度增益反解开关（默认 1.0，只用于确定原版等效 w）
    static const float kBloomGain = [] {
        const char* s = EngineConfig::get().raw("HYPERORBIT_BLOOMGAIN");
        return s ? std::strtof(s, nullptr) : 1.0f;
    }();
    pc.bloom_int = vfx_.bloom_intensity * kBloomGain;
    pc.bloom_r = vfx_.bloom_color[0];
    pc.bloom_g = vfx_.bloom_color[1];
    pc.bloom_b = vfx_.bloom_color[2];
    pc.tile_x = vfx_.screen_tile_x;
    pc.tile_y = vfx_.screen_tile_y;
    pc.grayscale    = vfx_.filter_val[static_cast<size_t>(FilterType::Grayscale)];
    pc.sepia        = vfx_.filter_val[static_cast<size_t>(FilterType::Sepia)];
    pc.invert       = vfx_.filter_val[static_cast<size_t>(FilterType::Invert)];
    pc.contrast     = vfx_.filter_val[static_cast<size_t>(FilterType::Contrast)];
    pc.posterize    = vfx_.filter_val[static_cast<size_t>(FilterType::Posterize)];
    pc.aberration   = vfx_.filter_val[static_cast<size_t>(FilterType::Aberration)];
    pc.blur         = vfx_.filter_val[static_cast<size_t>(FilterType::Blur)];
    pc.vhs          = vfx_.filter_val[static_cast<size_t>(FilterType::VHS)];
    pc.glitch       = vfx_.filter_val[static_cast<size_t>(FilterType::Glitch)];
    pc.fisheye      = vfx_.filter_val[static_cast<size_t>(FilterType::Fisheye)];
    pc.waves        = vfx_.filter_val[static_cast<size_t>(FilterType::Waves)];
    pc.pixelate     = vfx_.filter_val[static_cast<size_t>(FilterType::Pixelate)];
    pc.grain        = vfx_.filter_val[static_cast<size_t>(FilterType::Grain)];
    pc.ws_flags     = vfx_.filter_val[static_cast<size_t>(FilterType::WideScreenH)] + (vfx_.ws_v_on ? 2.0f : 0.0f) + (use_half ? 4.0f : 0.0f);
    {
        uint32_t mf = vfx_.mars_on ? static_cast<uint32_t>(std::clamp(vfx_.mars_fade, 0.0f, 10.0f) * 1000.0f + 0.5f) : 0u;
        uint32_t md = static_cast<uint32_t>(std::clamp(vfx_.mars_dist, 0.001f, 10.0f) * 1000.0f + 0.5f);
        uint32_t mp = ((mf & 0xFFFFu) << 16) | (md & 0xFFFFu);
        std::memcpy(&pc.mars_pack, &mp, sizeof(float));
    }
    pc.vignette     = vfx_.filter_val[static_cast<size_t>(FilterType::Vignette)];
    // HueRotate 的 _TimeX*_Speed 是弧度角，由 CPU 侧乘好（hue_time 从启用时刻累加）
    pc.hue_rotate   = vfx_.filter_val[static_cast<size_t>(FilterType::HueRotate)] * vfx_.hue_time;
    // 调试：HYPERORBIT_HUET=<弧度> 直接覆盖角度，用来反解原版某一帧的相位
    if (const char* ht = EngineConfig::get().raw("HYPERORBIT_HUET")) pc.hue_rotate = static_cast<float>(std::atof(ht));
    pc.bloom_thresh = vfx_.bloom_threshold;
    pc.bloom_tex_x = bloom_tw_ ? (1.0f / static_cast<float>(bloom_tw_)) : 0.0f;
    pc.bloom_tex_y = bloom_th_ ? (1.0f / static_cast<float>(bloom_th_)) : 0.0f;
    pc.bloom_on = (vfx_.bloom_intensity > 0.02f) && (bloom_rt_ != nullptr) &&
                  (bloom_tw_ > 1 && bloom_th_ > 1) && !EngineConfig::get().raw("HYPERORBIT_NOBLOOMRT") ? 1.0f : 0.0f;
    {
        // Glow（HORB0038）：_Amount 是像素，除以「降采样宽 = 屏宽/FastFilter」得到 UV 偏移
        // （ggc_1/ggc_3：`div r1.y, cb0[2].y, cb1[6].x`）。FastFilter 谱面固定 4/7，取 4。
        bool use_color = vfx_.glow_color_on;
        bool use_plain = vfx_.glow_on;
        float sw = static_cast<float>(width_);
        float ff = 4.0f;
        pc.glow_on = (use_color || use_plain) ? 1.0f : 0.0f;
        if (EngineConfig::get().raw("HYPERORBIT_NOGLOW")) pc.glow_on = 0.0f;
        // 6.245：原版 Glow_Glow 与 Glow_Glow_Color 是两个独立组件，各跑一遍自己的 blit 链后**相加**。
        //   我方 CB 只剩 63 DWORD 预算，开不了第二组常量，所以先用「等半径近似」：
        //   强度取两者之和（radius 用 color 那组，实测两者的 Amount 在 clamp 后都 >>1 UV，等价于边界色）。
        // 6.245：试过「Glow_Glow + Glow_Glow_Color 强度相加」，同一帧 86.708 逐字节无变化
        //   （mask 在该帧几乎为 0，见台账 6.245），先回退到只用 color 那组，等 mask 口径定案再合。
        float sum_int = (use_color ? vfx_.glow_color_int : 0.0f)
                      + (use_plain ? std::max(0.0f, vfx_.glow_int) : 0.0f);
        pc.glow_off = (sw > 1.0f)
            ? ((use_color ? vfx_.glow_color_amount : vfx_.glow_amount) * ff / sw)
            : 0.0f;
        pc.glow_thr = (use_color ? vfx_.glow_color_thr : vfx_.glow_thr) / 100.0f;
        pc.glow_prec = (use_color ? vfx_.glow_color_prec : vfx_.glow_prec) / 100.0f;
        pc.glow_int = sum_int / 100.0f;
        pc.glow_r = use_color ? vfx_.glow_color_rgb[0] : 1.0f;
        pc.glow_g = use_color ? vfx_.glow_color_rgb[1] : 1.0f;
        pc.glow_b = use_color ? vfx_.glow_color_rgb[2] : 1.0f;
    }
    {
        pc.arcade_on = vfx_.arcade_on ? 1.0f : 0.0f;
        // 6.205：实验用缩放（默认 1.0）。实测原版场亮 ≈ 我方的 0.64（中心）/0.35~0.50（边缘），
    //   先用 HYPERORBIT_ARCSCALE 把整体幅度对齐，再解 cb0[4] 的映射做边缘项。
    {
        static const float kArcScale = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_ARCSCALE");
            // 6.251：默认 1.0。0.56 是 6.243 之前「arcade 跑在线性空间」时代用来压亮度的补偿；
            //   6.250 定案 gamma 空间后，全额 d 才与原版同亮（86.708 y=150 实测 R=6.8 vs 原版 7）。
            return s ? std::strtof(s, nullptr) : 1.0f;
        }();
        pc.arcade_d = vfx_.arcade_d * kArcScale;
    }
        // 组件的 _TimeX 从最近一次开启起累加（原版是组件自己的 age）。
        // hud.time_sec 是绝对 ns/1e9 的同一时间轴，所以直接用 arcade_t0_ns 换算。
        double at = hud.time_sec - static_cast<double>(vfx_.arcade_t0_ns) / 1e9;
        pc.arcade_time = static_cast<float>(at < 0.0 ? 0.0 : at);
        {
            float sh = (vfx_.ws_h_size >= 0.0f) ? (vfx_.ws_h_size + 1.0f) : 0.0f;
            float sv = (vfx_.ws_v_size >= 0.0f) ? (vfx_.ws_v_size + 1.0f) : 0.0f;
            float smh = (vfx_.ws_h_smooth > 0.0f) ? vfx_.ws_h_smooth : 0.0f;
            float smv = (vfx_.ws_v_smooth > 0.0f) ? vfx_.ws_v_smooth : 0.0f;
            pc.ws_h = sh + 1000.0f * smh;
            pc.ws_v = sv + 1000.0f * smv;
            if (EngineConfig::get().raw("HYPERORBIT_FDBG")) {
                std::fprintf(stderr, "[Ws] t=%.3f enH=%.2f size=%.2f smooth=%.2f block=%d pack=%.2f\n",
                             hud.time_sec,
                             static_cast<double>(vfx_.filter_val[static_cast<size_t>(FilterType::WideScreenH)]),
                             static_cast<double>(vfx_.ws_h_size), static_cast<double>(vfx_.ws_h_smooth),
                             vfx_.ws_h_block ? 1 : 0, static_cast<double>(pc.ws_h));
            }
        }
    }
    {
        // 数值语义：1=靶×4（旧口径）、2=gScene 直出、4=靶×1、5=scene 中心、6=bloom 中心
        const char* e = EngineConfig::get().raw("HYPERORBIT_SHOWBLOOM");
        pc.show_bloom = e ? std::strtof(e, nullptr) : 0.0f;
    }
    if (EngineConfig::get().raw("HYPERORBIT_FSUM")) {   // 调试：打印本帧全部滤镜值（非 0 才打）        std::fprintf(stderr, "[Fsum] t=%.3f", hud.time_sec);
        for (size_t i = 1; i < static_cast<size_t>(FilterType::Count); ++i)
            if (vfx_.filter_val[i] > 0.0001f || vfx_.filter_val[i] < -0.0001f) std::fprintf(stderr, " %zu=%.3f", i, static_cast<double>(vfx_.filter_val[i]));
        std::fprintf(stderr, " hue_time=%.3f hue=%.3f sepia=%.3f bl=% .3f th=%.3f\n",
                     static_cast<double>(vfx_.hue_time), static_cast<double>(pc.hue_rotate),
                     static_cast<double>(vfx_.filter_val[2]),
                     static_cast<double>(pc.bloom_int), static_cast<double>(pc.bloom_thresh));
    }
    pc.scroll_x = vfx_.scroll_x;
    pc.scroll_y = vfx_.scroll_y;
    {
        uint32_t bp = 0u;
        if (vfx_.bcs_on) {
            uint32_t bb = static_cast<uint32_t>(std::clamp(vfx_.bcs_bright, 0.0f, 10.23f) * 100.0f + 0.5f);
            uint32_t bs = static_cast<uint32_t>(std::clamp(vfx_.bcs_sat, 0.0f, 10.23f) * 100.0f + 0.5f);
            uint32_t bc = static_cast<uint32_t>(std::clamp(vfx_.bcs_cont, 0.0f, 10.23f) * 100.0f + 0.5f);
            bp = (1u << 30) | ((bc & 0x3FFu) << 20) | ((bs & 0x3FFu) << 10) | (bb & 0x3FFu);
        }
        std::memcpy(&pc.bcs_pack, &bp, sizeof(float));
    }
    float blur_mode = vfx_.blur_movie;
    pc.chroma_on = vfx_.chroma_on ? 1.0f : 0.0f;
    if (EngineConfig::get().raw("HYPERORBIT_NOCHROMA")) pc.chroma_on = 0.0f;   // 调试：跳过 Chromatical2
    // 6.235：shader 里的 `_Value` 是 **filter_Aberration / 100**（chromatical2_p1 的 CB 映射，
    //   见 1315 行注释）；vfx_ 里存的是谱面原值（86.56 原版 DumpFx `Aberration=2.000`）。
    //   不除 100 的话 off = 0.019*2.0*|q.x-0.5| ≈ 36px，整条砖链被染成黄蓝双影（实测过），
    //   原版只有 ~0.4px 的细彩边。
    pc.chroma_a = vfx_.chroma_a * 0.01f;
    // 6.236 调试口：HYPERORBIT_CHROMASCALE 覆盖 0.01 这个「/100」折算，用同刻 |R-B| 分位数标定。
    if (const char* cs = EngineConfig::get().raw("HYPERORBIT_CHROMASCALE")) pc.chroma_a = vfx_.chroma_a * static_cast<float>(std::atof(cs));
    pc.chroma_fade = vfx_.chroma_fade;
    pc.chroma_zoom = vfx_.chroma_zoom;
    pc.chroma_speed = vfx_.chroma_speed;
    // 6.255 探针：HYPERORBIT_NOTV=1 强制关掉 Noise_TV_3（它会把 col 整块重写成 lerp(noise,main,w)+add*main）
    pc.tvn_on = (vfx_.tvnoise_on && getenv("HYPERORBIT_NOTV") == nullptr) ? 1.0f : 0.0f;
    pc.tvn_fade = vfx_.tvnoise_fade;
    pc.tvn_add = vfx_.tvnoise_add;
    pc.tvn_dist = vfx_.tvnoise_dist;
    pc.tvn_time = vfx_.tvnoise_time;
    // 调试：HYPERORBIT_NOMASK=1 时第二段不乘 Arcade 的 m·sc（用来量「未衰减的 bloom 源」）
    if (copy_mode_in > 6.5) {
        const char* nm = EngineConfig::get().raw("HYPERORBIT_NOMASK");
        if (nm != nullptr && std::atoi(nm) != 0) pc.arcade_on = 0.0f;
    }
    pc.copy_mode = copy_mode_in;
    // 调试：HYPERORBIT_NOARCADE=1 直接关掉 Arcade 全部段（量「去掉白底增益后的真实场景」）
    if (const char* na = EngineConfig::get().raw("HYPERORBIT_NOARCADE")) { if (std::atoi(na) != 0) pc.arcade_on = 0.0f; }
    pc.blur_tex_x = 0.0f; pc.blur_tex_y = 0.0f; pc.blur_step = 0.0f; pc.blur_gain = 0.0f;
    if (vfx_.blur_movie > 0.5f && vfx_.blur_radius > 0.0f && !EngineConfig::get().raw("HYPERORBIT_NOBLUR")) {
        // SRC: CameraFilterPack_Blur_Movie.OnRenderImage（il_all.txt 反汇编，IL_0059-IL_00A1）：
        //   material.SetFloat("_Radius", Radius / (float)FastFilter);
        //   material.SetFloat("_Factor", Factor);
        //   material.SetVector("_ScreenResolution", (Screen.width/ff, Screen.height/ff));
        // SRC: ps_4_0（temp\ov\sh\blur_movie_ps.dxbc）：
        //   cb3 = _ScreenResolution = (W/ff, H/ff)        （ps 里 cb3.y 同时当“分辨率高度”用）
        //   cb4.x = _Radius = Radius/ff ,  cb4.y = _Factor = Factor
        //   texel = 1/cb3.xy            = (ff/W, ff/H)
        //   step  = 2 * cb4.x / cb3.y   = 2 * (Radius/ff) / (H/ff) = 2*Radius/H
        //   gain  = 64 * cb4.y / cb3.y  = 64 * Factor / (H/ff)     = 64*Factor*ff/H
        //   偏移  = ((i+j), (i-j)) * texel * step，i,j ∈ [-5,5]；权重 w=1+gain*c^3（逐通道），输出 Σ(c·w)/Σw
        // 注意：vfx 里 blur_radius / blur_factor 存的是 chart 原值 /100（见 vfx.cpp）。
        const float W = 1.0f / std::max(fc.inv_w, 1e-6f);
        const float H = 1.0f / std::max(fc.inv_h, 1e-6f);
        const float ff = std::max(vfx_.blur_fast, 1.0f);
        // 单位：chart 里 filter_Radius 是“百分之一”为单位（200000 = 2000.00），
        // 组件字段 Radius 的 .ctor 默认是 150、Factor 默认 200；chart 的 20000 → 200 正好等于 Factor 默认值，
        // 说明这两个字段都要 /100 后再进 shader（vfx 里已 /100，这里不能再乘回 100）。
        // 之前乘回 100 让 gain=2370，权重变成“只取最亮的那一个样点”，
        // intro t=3 才会出现满屏 12 份日期复制的伪影；原版同帧是平滑泥团（权重接近均匀）。
        static const bool blur_raw = EngineConfig::get().raw("HYPERORBIT_BLURRAW") != nullptr;
        const float radius = blur_raw ? vfx_.blur_radius * 100.0f : vfx_.blur_radius;
        const float factor = blur_raw ? vfx_.blur_factor * 100.0f : vfx_.blur_factor;
        static const int blur_model = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_BLURMODEL");
            return (s && *s) ? std::atoi(s) : 0;
        }();
        if (blur_model == 1) {
            // 备选解读：cb3 = 采样贴图分辨率(W,H)，cb4 = _ScreenResolution(W/ff,H/ff)
            pc.blur_tex_x = 1.0f / W;
            pc.blur_tex_y = 1.0f / H;
            pc.blur_step = 2.0f * (W / ff) / H;
            pc.blur_gain = 64.0f / ff;
        } else {
            pc.blur_tex_x = ff / W;
            pc.blur_tex_y = ff / H;
            // SRC: ps 里 r0.w = cb4.x / cb3.x（除以**宽**，不是高）：
            //   step = 2*(Radius/ff)/(W/ff) = 2*Radius/W
            //   off.x = (i+j) * (ff/W) * step = 2*Radius*ff/W^2
            //   off.y = (i-j) * (ff/H) * step = 2*Radius*ff/(W*H)
            // 两者换算成像素都是 2*Radius*ff/W，各向同性；之前用 /H 会让 x 方向步长偏大 W/H 倍，
            // 采样点在屏幕上排成竖条纹/网格（intro t=3 日期周围那圈斜纹就是它）。
            pc.blur_step = 2.0f * radius / W;
            pc.blur_gain = 64.0f * factor * ff / H;
        }
        if (const char* bs = EngineConfig::get().raw("HYPERORBIT_BLURSTEP")) pc.blur_step = static_cast<float>(std::atof(bs));
    } else if (std::fabs(vfx_.radial_blur) > 0.0001f && !EngineConfig::get().raw("HYPERORBIT_NOBLUR")) {
        blur_mode = 2.0f;
        pc.blur       = vfx_.radial_blur;
        pc.blur_tex_x = vfx_.radial_mov_x;
        pc.blur_tex_y = vfx_.radial_mov_y;
    }
    pc.ws_flags += 8.0f * blur_mode;
    pc.bh_on = vfx_.bh_on ? 1.0f : 0.0f;
    pc.bh_size = vfx_.bh_size;
    pc.bh_radius = vfx_.bh_radius;
    pc.bh_spot = vfx_.bh_spot;
    pc.bh_cx = vfx_.bh_cx;
    pc.bh_cy = vfx_.bh_cy;
    pc.bh_alpha = vfx_.bh_alpha;
    pc.bh_alpha_in = vfx_.bh_alpha_in;
    pc.om2_on = vfx_.om2_on ? 1.0f : 0.0f;
    pc.om2_time = vfx_.om2_time;
    pc.om2_fps = vfx_.om2_fps;
    pc.om2_contrast = vfx_.om2_contrast;
    pc.om2_burn = vfx_.om2_burn;
    pc.om2_scenecut = vfx_.om2_scenecut;
    pc.om2_fade = vfx_.om2_fade;
    pc.rad16_int = !EngineConfig::get().raw("HYPERORBIT_NOBLUR") ? vfx_.radial16_blur : 0.0f;
    pc.rad16_mx = vfx_.radial16_mov_x;
    pc.rad16_my = vfx_.radial16_mov_y;
    pc.gtherma_on = vfx_.gtherma_on ? 1.0f : 0.0f;
    pc.gtherma_switch = vfx_.gtherma_switch;
    pc.gtherma_fade = vfx_.gtherma_fade;
    pc.gneon_on = vfx_.gneon_on ? 1.0f : 0.0f;
    pc.gneon_switch = vfx_.gneon_switch;
    pc.gneon_fade = vfx_.gneon_fade;
    pc.display_dim = kDisplayDim;

    if (EngineConfig::get().raw("HYPERORBIT_DECOLIST") || (EngineConfig::get().raw("HYPERORBIT_DECODBG") && frame_idx < 2)) {
        std::fprintf(stderr, "[Filt] movie=%.0f radius=%.1f factor=%.1f fast=%.1f step=%.1f gain=%.0f tex=%.5f,%.5f half=%.0f\n",
                     static_cast<double>(blur_mode), static_cast<double>(vfx_.blur_radius),
                     static_cast<double>(vfx_.blur_factor), static_cast<double>(vfx_.blur_fast),
                     static_cast<double>(pc.blur_step), static_cast<double>(pc.blur_gain),
                     static_cast<double>(pc.blur_tex_x), static_cast<double>(pc.blur_tex_y),
                     use_half ? 1.0 : 0.0);
        std::fprintf(stderr, "[Filt2]");
        for (size_t fi = 0; fi < static_cast<size_t>(FilterType::Count); ++fi) {
            if (vfx_.filter_val[fi] != 0.0f) std::fprintf(stderr, " %zu=%.3f", fi, vfx_.filter_val[fi]);
        }
        std::fprintf(stderr, " | tile=%.2f,%.2f scroll=%.3f,%.3f bloom=%.2f/%.2f\n",
                     vfx_.screen_tile_x, vfx_.screen_tile_y, vfx_.scroll_x, vfx_.scroll_y,
                     vfx_.bloom_intensity, vfx_.bloom_threshold);
    }
        return pc;
    };
    uint32_t post_cb_slot = 0;
    auto bind_post_cb = [&](const PostConstants& p) {
        if (!post_cb_upload_ || !post_cb_mapped_ || post_cb_slot >= 8) return;
        const size_t off = (static_cast<size_t>(frame_idx) * 8u + post_cb_slot) * 512u;
        ++post_cb_slot;
        std::memcpy(post_cb_mapped_ + off, &p, sizeof(PostConstants));
        cmd_->SetGraphicsRootConstantBufferView(0, post_cb_upload_->GetGPUVirtualAddress() + off);
    };
    D3D12_RESOURCE_BARRIER rt_to_srv{};
    rt_to_srv.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    rt_to_srv.Transition.pResource = scene_rt_;
    rt_to_srv.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    rt_to_srv.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
    rt_to_srv.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    cmd_->ResourceBarrier(1, &rt_to_srv);
    if (bgsep) {
        D3D12_RESOURCE_BARRIER gb{};
        gb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        gb.Transition.pResource = bg_rt_;
        gb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        gb.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        gb.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmd_->ResourceBarrier(1, &gb);
        bg_in_srv_ = true;
    }

    // 原版 Blur_Movie 的 pass 跑在 1/FastFilter 分辨率上（IL：GetTemporary(w/ff, h/ff) → 糊 → 放大）。
    // 先把 scene 降采样到 half_rt_，blur 分支从它取样，这样高频细节是真的被丢掉了。
    if (use_half) {
        D3D12_CPU_DESCRIPTOR_HANDLE hrtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
        hrtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 1) * rtv_inc_;
        cmd_->OMSetRenderTargets(1, &hrtv, FALSE, nullptr);
        D3D12_VIEWPORT hvp{0.0f, 0.0f, static_cast<float>(std::max(1, width_ / 2)),
                           static_cast<float>(std::max(1, height_ / 2)), 0.0f, 1.0f};
        D3D12_RECT hsc{0, 0, std::max(1, width_ / 2), std::max(1, height_ / 2)};
        cmd_->RSSetViewports(1, &hvp);
        cmd_->RSSetScissorRects(1, &hsc);
        set_pso(post_pso_);
        set_root(post_root_sig_);
        cmd_->SetDescriptorHeaps(1, heaps);
        PostConstants pcd{};
        pcd.inv_w = fc.inv_w; pcd.inv_h = fc.inv_h;
        pcd.copy_mode = 1.0f;
        bind_post_cb(pcd);
        cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        cmd_->DrawInstanced(3, 1, 0, 0);

        D3D12_RESOURCE_BARRIER hb{};
        hb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        hb.Transition.pResource = half_rt_;
        hb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        hb.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        hb.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmd_->ResourceBarrier(1, &hb);
        half_in_srv_ = true;
    }

    // 6.62：VideoBloom 的 bright-pass 写 352×198 靶（t3）。这是 84 s 段"整屏红雾"的必要前提：
    //   bright-pass 必须在**降采样后的靶**上做，整流 (max(·-th,0)) 才会发生在盒平均之后。
    // 6.176 第一段：合成 + 滤镜 + Arcade + Glow → post_rt_（bloom 的源）
    if (post_split) {
        if (post_in_srv_) {
            D3D12_RESOURCE_BARRIER pb{};
            pb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            pb.Transition.pResource = post_rt_;
            pb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            pb.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            pb.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
            cmd_->ResourceBarrier(1, &pb);
            post_in_srv_ = false;
        }
        D3D12_CPU_DESCRIPTOR_HANDLE prtv_h = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
        prtv_h.ptr += static_cast<SIZE_T>(FRAME_COUNT + 4) * rtv_inc_;
        cmd_->OMSetRenderTargets(1, &prtv_h, FALSE, nullptr);
        cmd_->RSSetViewports(1, &vp);
        cmd_->RSSetScissorRects(1, &scissor);
        set_pso(post_pso_);
        set_root(post_root_sig_);
        cmd_->SetDescriptorHeaps(1, heaps);
        PostConstants pa = build_pc(6.0f);
        bind_post_cb(pa);
        cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        cmd_->DrawInstanced(3, 1, 0, 0);
        D3D12_RESOURCE_BARRIER pa2{};
        pa2.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        pa2.Transition.pResource = post_rt_;
        pa2.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        pa2.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        pa2.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmd_->ResourceBarrier(1, &pa2);
        post_in_srv_ = true;
    }

    const bool use_bloom_rt = (vfx_.bloom_intensity > 0.02f) && (bloom_rt_ != nullptr) &&
                              (bloom_tw_ > 1 && bloom_th_ > 1) &&
                              !EngineConfig::get().raw("HYPERORBIT_NOBLOOMRT");
    if (EngineConfig::get().raw("HYPERORBIT_BLDBG")) {
        std::fprintf(stderr, "[BL] t=%.3f use=%d int=%.3f thr=%.4f rt=%d %ux%u split=%d in_srv=%d\n",
                     hud.time_sec, use_bloom_rt ? 1 : 0,
                     static_cast<double>(vfx_.bloom_intensity),
                     static_cast<double>(vfx_.bloom_threshold),
                     bloom_rt_ ? 1 : 0, bloom_tw_, bloom_th_,
                     post_split ? 1 : 0, bloom_in_srv_ ? 1 : 0);
    }
    if (use_bloom_rt) {
        if (bloom_in_srv_) {
            D3D12_RESOURCE_BARRIER back{};
            back.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            back.Transition.pResource = bloom_rt_;
            back.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            back.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
            back.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
            cmd_->ResourceBarrier(1, &back);
        }
        D3D12_CPU_DESCRIPTOR_HANDLE brtv = rtv_heap_->GetCPUDescriptorHandleForHeapStart();
        brtv.ptr += static_cast<SIZE_T>(FRAME_COUNT + 2) * rtv_inc_;
        cmd_->OMSetRenderTargets(1, &brtv, FALSE, nullptr);
        D3D12_VIEWPORT bvp{0.0f, 0.0f, static_cast<float>(bloom_tw_),
                           static_cast<float>(bloom_th_), 0.0f, 1.0f};
        D3D12_RECT bsc{0, 0, static_cast<LONG>(bloom_tw_), static_cast<LONG>(bloom_th_)};
        cmd_->RSSetViewports(1, &bvp);
        cmd_->RSSetScissorRects(1, &bsc);
        set_pso(post_pso_);
        set_root(post_root_sig_);
        cmd_->SetDescriptorHeaps(1, heaps);
        PostConstants pcb{};
        pcb.time_sec = static_cast<float>(hud.time_sec);
        pcb.inv_w = fc.inv_w;   // 全屏 texel：5×5 盒采样的步长
        pcb.inv_h = fc.inv_h;
        pcb.copy_mode = post_split ? 2.5f : 2.0f;
        pcb.grayscale = vfx_.filter_val[static_cast<size_t>(FilterType::Grayscale)];
        pcb.grain = vfx_.filter_val[static_cast<size_t>(FilterType::Grain)];
        pcb.bloom_thresh = vfx_.bloom_threshold;
        // 6.173：bright-pass 的门限必须作用在**滤镜之后**的画面上（原版 VideoBloom 是滤镜链之后的组件）。
        //   86.5 实证：原版 bloom 吃的是被 Arcade 抬到 ~0.048 的整帧 ⇒ 全部越过 thr=0.01 ⇒ +1.11 倍 = 翻倍；
        //   我方旧实现拿 raw scene（≈0.016）先门限，绝大多数像素被砍 0 ⇒ 只加 +0.3。
        pcb.arcade_on = (post_split ? 0.0f : (vfx_.arcade_on ? 1.0f : 0.0f));   // 两段模式下 Arcade 已在第一段做完
        pcb.arcade_d = vfx_.arcade_d;
        pcb.arcade_time = static_cast<float>(vfx_.arcade_time);
        pcb.bloom_tex_x = 1.0f / static_cast<float>(bloom_tw_);
        pcb.bloom_tex_y = 1.0f / static_cast<float>(bloom_th_);
        {
            const char* e = EngineConfig::get().raw("HYPERORBIT_BPTEST");
            if (e != nullptr) {
                int m = std::atoi(e);
                pcb.show_bloom = (m <= 1) ? 3.0f : (m == 2 ? 3.5f : 3.9f);
            }
        }
        bind_post_cb(pcb);
        cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        cmd_->DrawInstanced(3, 1, 0, 0);

        D3D12_RESOURCE_BARRIER bb{};
        bb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        bb.Transition.pResource = bloom_rt_;
        bb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        bb.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        bb.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmd_->ResourceBarrier(1, &bb);
        bloom_in_srv_ = true;
    }

    cmd_->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    cmd_->RSSetViewports(1, &vp);
    cmd_->RSSetScissorRects(1, &scissor);
    set_pso(post_pso_);
    set_root(post_root_sig_);
    cmd_->SetDescriptorHeaps(1, heaps);


    PostConstants pc = build_pc(post_split ? 7.0f : 0.0f);
    pc.flash_pack = hom_flash_pack;   // 6.179：HOM 的整屏 Flash 在最终合成后叠加
    bind_post_cb(pc);
    cmd_->SetGraphicsRootDescriptorTable(1, srv_heap_->GetGPUDescriptorHandleForHeapStart());
    set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    cmd_->DrawInstanced(3, 1, 0, 0);

    D3D12_RESOURCE_BARRIER srv_to_rt{};
    srv_to_rt.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    srv_to_rt.Transition.pResource = scene_rt_;
    srv_to_rt.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    srv_to_rt.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
    srv_to_rt.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
    cmd_->ResourceBarrier(1, &srv_to_rt);

    if (half_in_srv_) {
        D3D12_RESOURCE_BARRIER hb2{};
        hb2.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        hb2.Transition.pResource = half_rt_;
        hb2.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        hb2.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        hb2.Transition.StateAfter = D3D12_RESOURCE_STATE_RENDER_TARGET;
        cmd_->ResourceBarrier(1, &hb2);
        half_in_srv_ = false;
    }

    } // need_post

    if (vfx_.hall_of_mirrors) {
        feedback_valid_ = true;
    }

    // Pass 3: Crisp HUD & KeyViewer -> backbuffer (unfiltered)
    // 弹字用独立实例缓冲单独一次 draw（屏幕空间，不受砖块预算限制）
    if (!popup_instances_.empty()) {
        set_pso(pso_);
        set_root(root_sig_);
        cmd_->SetGraphicsRoot32BitConstants(0, sizeof(FrameConstants) / 4, &fc, 0);
        cmd_->SetGraphicsRootShaderResourceView(1, popup_upload_->GetGPUVirtualAddress() + popup_offset_bytes);
        cmd_->SetGraphicsRootShaderResourceView(3, ident_slots_->GetGPUVirtualAddress());
        cmd_->SetGraphicsRootDescriptorTable(2, tile_tex_h);
        cmd_->SetGraphicsRootDescriptorTable(6, tilenone_h);
        bind_color_lut(false);
        set_topo(D3D_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
        cmd_->DrawInstanced(4, static_cast<UINT>(popup_instances_.size()), 0, 0);
    }

    if (inst_total > fg_flash_end) {
        // inst_total 已经是"含砖块段"的逻辑末尾，不能再走 inst_slot_b 换算
        draw_slot_range(inst_slot_a(fg_flash_end), inst_total);
    }

    if (capture_dst_ && ensure_readback_buf()) {
        barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
        cmd_->ResourceBarrier(1, &barrier);

        D3D12_TEXTURE_COPY_LOCATION src_loc{};
        src_loc.pResource = backbuffers_[frame_idx];
        src_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        src_loc.SubresourceIndex = 0;

        D3D12_TEXTURE_COPY_LOCATION dst_loc{};
        dst_loc.pResource = readback_buf_;
        dst_loc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        dst_loc.PlacedFootprint.Offset = 0;
        dst_loc.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        dst_loc.PlacedFootprint.Footprint.Width = static_cast<UINT>(width_);
        dst_loc.PlacedFootprint.Footprint.Height = static_cast<UINT>(height_);
        dst_loc.PlacedFootprint.Footprint.Depth = 1;
        dst_loc.PlacedFootprint.Footprint.RowPitch = readback_row_pitch_;

        cmd_->CopyTextureRegion(&dst_loc, 0, 0, 0, &src_loc, nullptr);

        barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
        barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
        cmd_->ResourceBarrier(1, &barrier);
    } else {
        barrier.Transition.StateBefore = D3D12_RESOURCE_STATE_RENDER_TARGET;
        barrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PRESENT;
        cmd_->ResourceBarrier(1, &barrier);
    }

    // 6.254 调试：把 bloom_rt_（352×198 亮部靶）回读落盘，用来一次性确认
    //   「AddBloom 采到的到底是哪张纹理、值是多少」——哨兵法在 6.253 已证明自相矛盾。
    if (EngineConfig::get().raw("HYPERORBIT_DUMPBLOOM") && bloom_rt_ != nullptr && ensure_bloom_readback()) {
        D3D12_RESOURCE_BARRIER bb{};
        bb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        bb.Transition.pResource = bloom_rt_;
        bb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
        bb.Transition.StateBefore = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        bb.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
        cmd_->ResourceBarrier(1, &bb);
        D3D12_TEXTURE_COPY_LOCATION s_loc{};
        s_loc.pResource = bloom_rt_;
        s_loc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        s_loc.SubresourceIndex = 0;
        D3D12_TEXTURE_COPY_LOCATION d_loc{};
        d_loc.pResource = bloom_readback_;
        d_loc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        d_loc.PlacedFootprint.Offset = 0;
        d_loc.PlacedFootprint.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        d_loc.PlacedFootprint.Footprint.Width = bloom_tw_;
        d_loc.PlacedFootprint.Footprint.Height = bloom_th_;
        d_loc.PlacedFootprint.Footprint.Depth = 1;
        d_loc.PlacedFootprint.Footprint.RowPitch = bloom_rb_pitch_;
        cmd_->CopyTextureRegion(&d_loc, 0, 0, 0, &s_loc, nullptr);
        bb.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
        bb.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        cmd_->ResourceBarrier(1, &bb);
    }

    cmd_->Close();
    const double t_record = prof ? prof_now_ms() : 0.0;
    ID3D12CommandList* lists[] = {cmd_};
    queue_->ExecuteCommandLists(1, lists);
    const double t_exec = prof ? prof_now_ms() : 0.0;

    if (capture_dst_ && readback_buf_) {
        wait_for_gpu();
        uint8_t* mapped = nullptr;
        D3D12_RANGE rr{0, static_cast<SIZE_T>(readback_size_)};
        if (SUCCEEDED(readback_buf_->Map(0, &rr, reinterpret_cast<void**>(&mapped)))) {
            capture_dst_->resize(static_cast<size_t>(width_) * height_ * 4);
            const size_t row_bytes = static_cast<size_t>(width_) * 4;
            for (int y = 0; y < height_; ++y) {
                std::memcpy(capture_dst_->data() + static_cast<size_t>(y) * row_bytes,
                            mapped + static_cast<size_t>(y) * readback_row_pitch_, row_bytes);
            }
            D3D12_RANGE wr{0, 0};
            readback_buf_->Unmap(0, &wr);
        }
    }

    if (EngineConfig::get().raw("HYPERORBIT_DUMPBLOOM") && bloom_readback_) {
        wait_for_gpu();
        uint8_t* bmapped = nullptr;
        D3D12_RANGE brr{0, static_cast<SIZE_T>(bloom_rb_pitch_) * bloom_rb_h_};
        if (SUCCEEDED(bloom_readback_->Map(0, &brr, reinterpret_cast<void**>(&bmapped)))) {
            if (FILE* bf = std::fopen("temp\\bloom_rt.ppm", "wb")) {
                std::fprintf(bf, "P6\n%u %u\n255\n", bloom_rb_w_, bloom_rb_h_);
                std::vector<uint8_t> row(static_cast<size_t>(bloom_rb_w_) * 3);
                for (UINT y = 0; y < bloom_rb_h_; ++y) {
                    const uint8_t* s = bmapped + static_cast<size_t>(y) * bloom_rb_pitch_;
                    for (UINT x = 0; x < bloom_rb_w_; ++x) {
                        row[x * 3 + 0] = s[x * 4 + 0];
                        row[x * 3 + 1] = s[x * 4 + 1];
                        row[x * 3 + 2] = s[x * 4 + 2];
                    }
                    std::fwrite(row.data(), 1, row.size(), bf);
                }
                std::fclose(bf);
                std::fprintf(stderr, "[DumpBloom] %ux%u int=%.3f tint=%.3f/%.3f/%.3f thr=%.4f gain=%.2f \\n",
                             bloom_rb_w_, bloom_rb_h_, vfx_.bloom_intensity, vfx_.bloom_color[0], vfx_.bloom_color[1],
                             vfx_.bloom_color[2], vfx_.bloom_threshold);
            }
            D3D12_RANGE bwr{0, 0};
            bloom_readback_->Unmap(0, &bwr);
        }
    }

    UINT sync_interval = vsync ? 1 : 0;
    UINT present_flags = (!vsync && allow_tearing_) ? DXGI_PRESENT_ALLOW_TEARING : 0;
    swapchain_->Present(sync_interval, present_flags);

    const uint64_t fv = next_fence_++;
    queue_->Signal(fence_, fv);
    fence_values_[frame_idx] = fv;

    // 诊断（HYPERORBIT_TC_VERIFY=1）：把刚上传的大块从显存回读，与 CPU 写的字节对比。
    // 只跑一次：确认 "槽位→实例数据" 这条链路上，显存里到底是不是我们写进去的东西。
    {
        static const bool tc_verify = EngineConfig::get().raw("HYPERORBIT_TC_VERIFY") != nullptr;
        if (tc_verify && !tc_verify_done_ && tc_verify_block_ != static_cast<size_t>(-1)) {
            tc_verify_done_ = true;
            const size_t vbytes = tc_verify_bytes_.size();
            ID3D12Resource* rb = nullptr;
            D3D12_HEAP_PROPERTIES hp{};
            hp.Type = D3D12_HEAP_TYPE_READBACK;
            D3D12_RESOURCE_DESC rd{};
            rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
            rd.Width = vbytes;
            rd.Height = 1;
            rd.DepthOrArraySize = 1;
            rd.MipLevels = 1;
            rd.SampleDesc.Count = 1;
            rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
            if (SUCCEEDED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
                    D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource),
                    reinterpret_cast<void**>(&rb)))) {
                ID3D12CommandAllocator* va = nullptr;
                ID3D12GraphicsCommandList* vl = nullptr;
                if (SUCCEEDED(device_->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,
                        __uuidof(ID3D12CommandAllocator), reinterpret_cast<void**>(&va))) &&
                    SUCCEEDED(device_->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, va,
                        nullptr, __uuidof(ID3D12GraphicsCommandList), reinterpret_cast<void**>(&vl)))) {
                    D3D12_RESOURCE_BARRIER tb{};
                    tb.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
                    tb.Transition.pResource = tile_cache_vram_;
                    tb.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
                    tb.Transition.StateBefore = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
                    tb.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_SOURCE;
                    vl->ResourceBarrier(1, &tb);
                    vl->CopyBufferRegion(rb, 0, tile_cache_vram_,
                                         tc_verify_block_ * 4096ull * sizeof(InstanceData), vbytes);
                    tb.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_SOURCE;
                    tb.Transition.StateAfter = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
                    vl->ResourceBarrier(1, &tb);
                    vl->Close();
                    ID3D12CommandList* cl[] = {vl};
                    queue_->ExecuteCommandLists(1, cl);
                    wait_for_gpu();
                    void* m = nullptr;
                    D3D12_RANGE rr{0, static_cast<SIZE_T>(vbytes)};
                    if (SUCCEEDED(rb->Map(0, &rr, &m)) && m) {
                        const uint8_t* got = static_cast<const uint8_t*>(m);
                        const uint8_t* want = tc_verify_bytes_.data();
                        size_t diff_inst = 0;
                        size_t first = static_cast<size_t>(-1);
                        const size_t n_inst = vbytes / sizeof(InstanceData);
                        for (size_t i = 0; i < n_inst; ++i) {
                            if (std::memcmp(got + i * sizeof(InstanceData),
                                            want + i * sizeof(InstanceData), sizeof(InstanceData)) != 0) {
                                ++diff_inst;
                                if (first == static_cast<size_t>(-1)) first = i;
                            }
                        }
                        std::fprintf(stderr, "[TCVerify] blk=%zu inst=%zu diff=%zu\n",
                                     tc_verify_block_, n_inst, diff_inst);
                        if (first != static_cast<size_t>(-1)) {
                            const InstanceData* a = reinterpret_cast<const InstanceData*>(got + first * sizeof(InstanceData));
                            const InstanceData* b = reinterpret_cast<const InstanceData*>(want + first * sizeof(InstanceData));
                            std::fprintf(stderr, "[TCVerify] first=%zu want(%.3f,%.3f rot=%.1f hw=%.3f hh=%.3f sh=%.1f)\n"
                                                 "                     got (%.3f,%.3f rot=%.1f hw=%.3f hh=%.3f sh=%.1f)\n",
                                         first, b->x, b->y, b->rot_rad, b->half_w, b->half_h, b->shape_type,
                                         a->x, a->y, a->rot_rad, a->half_w, a->half_h, a->shape_type);
                        }
                        D3D12_RANGE wr{0, 0};
                        rb->Unmap(0, &wr);
                    }
                }
                if (vl) vl->Release();
                if (va) va->Release();
            }
            if (rb) rb->Release();
        }
    }

    if (prof) {
        const double t_end = prof_now_ms();
        // 慢帧单帧明细：只在超过阈值时打一行，输出量小、本身不干扰时序
        static const bool flog = EngineConfig::get().raw("HYPERORBIT_FLOG") != nullptr;
        static const double flog_th = [] {
            const char* s = EngineConfig::get().raw("HYPERORBIT_FLOG_MS");
            return s ? std::atof(s) : 6.0;
        }();
        if (flog && (t_end - t_begin) > flog_th) {
            std::fprintf(stderr,
                         "[FS] total=%.2f wait=%.2f build=%.2f tiles=%.2f bodies=%.2f hud=%.2f deco=%.2f "
                         "emit=%.2f scan=%.2f sort=%.2f upload=%.2f submit=%.2f pend=%zu drawn=%lld\n",
                         t_end - t_begin, t_fence - t_begin, t_build - t_fence, t_seg_tiles - t_fence,
                         t_seg_bodies - t_seg_tiles, t_seg_hud - t_seg_bodies, t_build - t_seg_hud,
                         dbg_slot_ms_, t_scan, t_sort, t_upload - t_build,
                         t_end - t_record, cache_pending.size(),
                         static_cast<long long>(g_prof.counters[1]));
        }
        g_prof.wait_ms += t_fence - t_begin;
        g_prof.build_ms += t_build - t_fence;
        g_prof.upload_ms += t_upload - t_build;
        g_prof.record_ms += t_record - t_upload;
        g_prof.submit_ms += t_end - t_record;
        if (prof) {
            g_prof.seg_exec += t_exec - t_record;
            g_prof.seg_present += t_end - t_exec;
        }
        g_prof.seg_tiles += t_seg_tiles - t_fence;
        g_prof.seg_bodies += t_seg_bodies - t_seg_tiles;
        g_prof.seg_hud += t_seg_hud - t_seg_bodies;
        g_prof.seg_deco += t_build - t_seg_hud;
        {
            const double db = t_build - t_fence;
            if (db > g_prof.build_max) g_prof.build_max = db;
            if (db > 1.0) g_prof.build_slow++;
            const double df = t_end - t_begin;
            if (df > g_prof.frame_max) g_prof.frame_max = df;
            // 慢帧画像：平均帧时再低，只要偶尔冒 10 ms+ 的帧，手感就是"卡"。
            // 这里把整帧耗时按桶计数，并记住最慢那帧当时的谱面时间 / 砖数 / 弹字存活数，
            // 方便判断尖刺到底是"负载真涨了"还是"分配/同步抖了一下"。
            if (prof) {
                if (df < 7.0) ++g_prof.slow[0];
                else if (df < 10.0) ++g_prof.slow[1];
                else if (df < 16.0) ++g_prof.slow[2];
                else if (df < 33.0) ++g_prof.slow[3];
                else ++g_prof.slow[4];
                if (df > g_prof.worst_frame_ms) {
                    g_prof.worst_frame_ms = df;
                    g_prof.worst_frame_t = hud.time_sec;
                    g_prof.worst_frame_drawn = static_cast<double>(dbg_tiles_);
                    g_prof.worst_frame_alive = static_cast<double>(popup_alive());
                }
            }
        }
        g_prof.frames++;
        if (g_prof.frames >= 120) g_prof.report();
    }
}

bool D3D12Renderer::ensure_readback_buf() {
    UINT row_pitch = ((static_cast<UINT>(width_) * 4u) + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u) & ~(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u);
    UINT64 needed = static_cast<UINT64>(row_pitch) * static_cast<UINT64>(height_);
    if (readback_buf_ && readback_size_ >= needed && readback_row_pitch_ == row_pitch) return true;
    if (readback_buf_) { readback_buf_->Release(); readback_buf_ = nullptr; }

    readback_row_pitch_ = row_pitch;
    readback_size_ = needed;

    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = needed;
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;

    return SUCCEEDED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
        D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&readback_buf_)));
}

bool D3D12Renderer::ensure_bloom_readback() {
    if (!bloom_rt_ || bloom_tw_ == 0 || bloom_th_ == 0) return false;
    const UINT rp = ((bloom_tw_ * 4u) + D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u) & ~(D3D12_TEXTURE_DATA_PITCH_ALIGNMENT - 1u);
    if (bloom_readback_ && bloom_rb_pitch_ == rp && bloom_rb_w_ == bloom_tw_ && bloom_rb_h_ == bloom_th_) return true;
    if (bloom_readback_) { bloom_readback_->Release(); bloom_readback_ = nullptr; }
    bloom_rb_pitch_ = rp;
    bloom_rb_w_ = bloom_tw_;
    bloom_rb_h_ = bloom_th_;
    D3D12_HEAP_PROPERTIES hp{};
    hp.Type = D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC rd{};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    rd.Width = static_cast<UINT64>(rp) * bloom_th_;
    rd.Height = 1;
    rd.DepthOrArraySize = 1;
    rd.MipLevels = 1;
    rd.SampleDesc.Count = 1;
    rd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    return SUCCEEDED(device_->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd,
        D3D12_RESOURCE_STATE_COPY_DEST, nullptr, __uuidof(ID3D12Resource), reinterpret_cast<void**>(&bloom_readback_)));
}

bool D3D12Renderer::render_and_capture(const Chart& chart, const CameraState& cam, double user_zoom, const AutoPlayState& ap, const HudStats& hud, std::vector<uint8_t>& out_rgba) {
    capture_dst_ = &out_rgba;
    render(chart, cam, user_zoom, ap, false, hud);
    capture_dst_ = nullptr;
    if (out_rgba.empty()) {
        std::fprintf(stderr, "[Capture] empty: readback=%p device_reason=0x%08lX\n",
                     static_cast<void*>(readback_buf_),
                     device_ ? static_cast<unsigned long>(device_->GetDeviceRemovedReason()) : 0ul);
    }
    return !out_rgba.empty();
}

void D3D12Renderer::shutdown() {
    stop_deco_preloader();
    hud_fps_insts_.clear();
    hud_sys_insts_.clear();
    for (int& k : hud_fps_key_) k = -1;
    for (int i = 0; i < 4; ++i) hud_sys_key_[i] = -2;
    hud_sys_key_[4] = -1;
    wait_for_gpu();
    release_tile_cache();
    if (quad_ib_) { quad_ib_->Release(); quad_ib_ = nullptr; }
    if (ident_slots_) {
        ident_slots_->Unmap(0, nullptr);
        ident_slots_->Release();
        ident_slots_ = nullptr;
        ident_slots_mapped_ = nullptr;
    }
    ident_slots_cap_ = 0;
    for (UINT i = 0; i < OVERVIEW_LEVELS; ++i) {
        if (overview_tex_[i]) { overview_tex_[i]->Release(); overview_tex_[i] = nullptr; }
    }
    overview_ready_ = false;
    overview_tried_ = false;
    overview_chart_ = nullptr;
    if (popup_upload_) {
        popup_upload_->Unmap(0, nullptr);
        popup_upload_->Release();
        popup_upload_ = nullptr;
        popup_mapped_ = nullptr;
    }
    if (inst_upload_) {
        inst_upload_->Unmap(0, nullptr);
        inst_upload_->Release();
        inst_upload_ = nullptr;
        inst_mapped_ = nullptr;
    }
    if (pso_) { pso_->Release(); pso_ = nullptr; }
    if (root_sig_) { root_sig_->Release(); root_sig_ = nullptr; }
    if (post_pso_) { post_pso_->Release(); post_pso_ = nullptr; }
    if (post_cb_upload_) {
        post_cb_upload_->Unmap(0, nullptr);
        post_cb_upload_->Release();
        post_cb_upload_ = nullptr;
        post_cb_mapped_ = nullptr;
    }
    if (post_root_sig_) { post_root_sig_->Release(); post_root_sig_ = nullptr; }
    if (sprite_pso_alpha_) { sprite_pso_alpha_->Release(); sprite_pso_alpha_ = nullptr; }
    if (sprite_pso_alpha_point_) { sprite_pso_alpha_point_->Release(); sprite_pso_alpha_point_ = nullptr; }
    if (sprite_pso_add_) { sprite_pso_add_->Release(); sprite_pso_add_ = nullptr; }
    if (sprite_pso_screen_) { sprite_pso_screen_->Release(); sprite_pso_screen_ = nullptr; }
    if (sprite_pso_mul_) { sprite_pso_mul_->Release(); sprite_pso_mul_ = nullptr; }
    if (sprite_pso_diff_) { sprite_pso_diff_->Release(); sprite_pso_diff_ = nullptr; }
    if (sprite_pso_blend_) { sprite_pso_blend_->Release(); sprite_pso_blend_ = nullptr; }
    if (sprite_pso_mask_write_) { sprite_pso_mask_write_->Release(); sprite_pso_mask_write_ = nullptr; }
    if (sprite_blend_root_sig_) { sprite_blend_root_sig_->Release(); sprite_blend_root_sig_ = nullptr; }
    if (sprite_root_sig_) { sprite_root_sig_->Release(); sprite_root_sig_ = nullptr; }
    if (sprite_i_pso_alpha_) { sprite_i_pso_alpha_->Release(); sprite_i_pso_alpha_ = nullptr; }
    if (sprite_i_pso_add_) { sprite_i_pso_add_->Release(); sprite_i_pso_add_ = nullptr; }
    if (sprite_i_pso_screen_) { sprite_i_pso_screen_->Release(); sprite_i_pso_screen_ = nullptr; }
    if (sprite_i_pso_mul_) { sprite_i_pso_mul_->Release(); sprite_i_pso_mul_ = nullptr; }
    if (sprite_i_pso_diff_) { sprite_i_pso_diff_->Release(); sprite_i_pso_diff_ = nullptr; }
    if (sprite_i_root_sig_) { sprite_i_root_sig_->Release(); sprite_i_root_sig_ = nullptr; }
    if (sprite_i_upload_) {
        sprite_i_upload_->Unmap(0, nullptr);
        sprite_i_upload_->Release();
        sprite_i_upload_ = nullptr;
        sprite_i_mapped_ = nullptr;
    }
    sprite_i_cap_ = 0;
    if (hold_pso_) { hold_pso_->Release(); hold_pso_ = nullptr; }
    if (hold_root_sig_) { hold_root_sig_->Release(); hold_root_sig_ = nullptr; }
    if (hold_vb_upload_) {
        hold_vb_upload_->Unmap(0, nullptr);
        hold_vb_upload_->Release();
        hold_vb_upload_ = nullptr;
        hold_vb_mapped_ = nullptr;
    }
    hold_vb_cap_ = 0;
    for (int i = 0; i < BS_COUNT; ++i) {
        if (builtin_sprites_[i].res) { builtin_sprites_[i].res->Release(); builtin_sprites_[i].res = nullptr; }
    }
    builtin_sprites_loaded_ = false;
    for (auto& gt : deco_textures_) {
        if (gt.res) { gt.res->Release(); gt.res = nullptr; }
    }
    deco_textures_.clear();
    for (UINT i = 0; i < FRAME_COUNT; ++i) {
        for (ID3D12Resource* r : upload_trash_[i]) {
            if (r) r->Release();
        }
        upload_trash_[i].clear();
    }
    if (wic_factory_) {
        static_cast<IWICImagingFactory*>(wic_factory_)->Release();
        wic_factory_ = nullptr;
    }
    for (auto& kv : text_gdi_fonts_) {
        if (kv.second) DeleteObject(kv.second);
    }
    text_gdi_fonts_.clear();
    if (text_gdi_dc_) {
        DeleteDC(text_gdi_dc_);
        text_gdi_dc_ = nullptr;
    }
    if (scene_rt_) { scene_rt_->Release(); scene_rt_ = nullptr; }
    if (grab_rt_) { grab_rt_->Release(); grab_rt_ = nullptr; }
    if (mask_rt_) { mask_rt_->Release(); mask_rt_ = nullptr; }
    if (feedback_rt_) { feedback_rt_->Release(); feedback_rt_ = nullptr; feedback_valid_ = false; }
    if (readback_buf_) { readback_buf_->Release(); readback_buf_ = nullptr; readback_size_ = 0; }
    if (srv_heap_) { srv_heap_->Release(); srv_heap_ = nullptr; }
    if (cmd_) { cmd_->Release(); cmd_ = nullptr; }
    for (UINT i = 0; i < FRAME_COUNT; ++i) {
        if (allocators_[i]) { allocators_[i]->Release(); allocators_[i] = nullptr; }
        if (backbuffers_[i]) { backbuffers_[i]->Release(); backbuffers_[i] = nullptr; }
    }
    if (rtv_heap_) { rtv_heap_->Release(); rtv_heap_ = nullptr; }
    if (fence_) { fence_->Release(); fence_ = nullptr; }
    if (fence_event_) { CloseHandle(fence_event_); fence_event_ = nullptr; }
    if (swapchain_) { swapchain_->Release(); swapchain_ = nullptr; }
    if (queue_) { queue_->Release(); queue_ = nullptr; }
    if (device_) { device_->Release(); device_ = nullptr; }
}