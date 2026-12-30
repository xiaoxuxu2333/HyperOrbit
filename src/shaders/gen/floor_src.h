// 自动生成，请勿手改。源 = src/shaders/floor.hlsl，生成器 = scripts/embed_shaders.py
// build.ps1 在编译前自动同步；改动 HLSL 只改 .hlsl，不要改本文件。
R"HLSL(
// 6.483: 逐砖 _UV2Offset（原版每块砖独立随机 uv 相位）开关。0 = 全砖共用零相位（旧行为）
#define UV2OFF_ON 1
#define TILELOD_ON 0
#define TILEUV_K 1.0    // 6.485: 砖面贴图 uv 标度（真值待判：1.0 = /_TileScale，0.36 = /(_TileScale/_PerlinScale)）
#define PERLUV_ON 0
#define PERL_DIV 0.24   // 6.489: perlin uv = uvT + p/PERL_DIV（真值 ps L76-77 = uv1/_PerlinScale=0.36；0.24 = 旧写法 p*1.5/0.36）
#define TILESAMP_POINT 0  // 6.488: 1 = 砖面/外围用 point-clamp 采样（判「我方略糊」是否来自 bilinear+mip0）     // 6.485: 1 = perlin uv 直接用 uvT（原版 ps L76-77 无附加项）   // 6.484: 0 = 砖面贴图取 mip0（6.482 结论）；1 = 用解析 LOD（待重判）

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
    // 6.504：float4 必须 16 字节对齐（cbuffer 打包），C++ 侧在 40..47 垫了空洞
    float2 pad_hi;
    // SRC: scrFloor.cs:1656 `material.SetColor("_ShadowColor", value4)`：条带 PS 用 rgb 上色、a 乘进剖面
    float4 shadow_rgba;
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
    float2 uvoff;   // 6.483: 逐砖 _UV2Offset（原版 scrFloor.cs:673-680）
};
StructuredBuffer<InstanceData> gInstances : register(t0);
Texture2D gTileTex : register(t1);
Texture2D gPerlinTex : register(t2);
// 原版 tex_floorTileNone：非 Standard 风格（Neon/NeonLight/Basic/Minimal）的 _TileTex
// SRC: scrFloor.cs:1613 —— `style == Standard ? tex_floorTileDefault : tex_floorTileNone`
Texture2D gTileNone : register(t5);
// 6.506 Gems 轨道风格的整砖 sprite 贴图（gc.tex_gem → gem_floorMesh.png 511×512）
Texture2D gGemTex : register(t6);
// HUD 预烘焙字体图集（Lucida Console 13pt）
Texture2D gHudFont : register(t7);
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
    float gBaseDimX;  // 6.721: 基础砖半长 (Long=0.75, Short=0.50, Custom)
    float gBaseDimY;  // 6.721: 基础砖半厚 (Long=0.4125, Short=0.413, Custom)
};
// 砖面贴图的世界空间重复尺度（默认 0.1 == 原版 _TileScale = 10；ChangeTrack 的
// trackTexture 会把它换成 1/trackTextureScale）与宽高比修正，逐 draw 常量下发。
SamplerState gTileSamp : register(s0);
SamplerState gHudFontSamp : register(s1);
SamplerState gTileSampPoint : register(s3);

// 6.479 A/B 开关：砖 SDF 中心的半像素相位（0 = 关闭）。用完必须决定去留。

struct PSIn {
    float4 sv_pos : SV_POSITION;
    float2 local : TEXCOORD0;
    float2 half_ext : TEXCOORD1;
    float shape : TEXCOORD2;
    float corner_r : TEXCOORD3;
    float2 rots : TEXCOORD4;
    nointerpolation uint4 glyph_bits : TEXCOORD5;
    float2 gpos : TEXCOORD6;
    nointerpolation float2 uvoff : TEXCOORD7;   // 6.483: _UV2Offset（逐砖随机、逐像素必须恒定）
    nointerpolation float2 cs1 : TEXCOORD8;
    nointerpolation float2 cs2 : TEXCOORD9;
    float4 col : COLOR0;
    float4 bcol : COLOR1;
};

PSIn VSMain(uint vid : SV_VertexID, uint iid : SV_InstanceID) {
    // 槽位号一律从 b1.gSlotBase 起算，不用 StartInstanceLocation：
    // 这台机器的驱动在"没有顶点缓冲、纯 SV_VertexID 出 quad"的管线上会忽略它。
    // 高位 0x80000000u 表示"直接按倒序读取常驻实例表"（无需槽位缓冲寻址）。
    uint direct_rev = gPulseLen & 0x80000000u;
    uint pulse_len  = gPulseLen & 0x7FFFFFFFu;
    uint slot = (direct_rev != 0u) ? (gSlotBase - iid) : gSlots[iid + gSlotBase];
    InstanceData inst = gInstances[slot];
    // 砖海常驻缓存：half_ext.y 的负号是“颜色走色波查找表”的标记（砖的 half_ext.y 恒为正）。
    // 只有几何静态、颜色随时间变（Glow/Blink 色波）时才这样标。
    if (inst.shape <= 0.0 && inst.half_ext.y < 0.0 && pulse_len > 0u) {
        inst.half_ext.y = -inst.half_ext.y;
        uint seq = slot % pulse_len;
        inst.col = float4(gColLut[seq].rgb, inst.col.a);
    }
    float2 corners[4] = {
        float2(-1.0, -1.0),
        float2( 1.0, -1.0),
        float2(-1.0,  1.0),
        float2( 1.0,  1.0)
    };
    float2 uv = corners[vid];
    float bx_vs = (gBaseDimX > 1e-4) ? gBaseDimX : 0.75;
    float by_vs = (gBaseDimY > 1e-4) ? gBaseDimY : 0.4125;
    float ts_vs = 2.0 * bx_vs;
    if (inst.shape < 0.5 && gFrame.px_per_unit < 4.0) {
        int code_vs = (int)round(-inst.shape);
        int st_vs = code_vs & 15;
        float lenk = (st_vs == 1 || st_vs == 2 || st_vs == 3) ? ((bx_vs + 0.03) / bx_vs) : 1.0;
        float widk = (st_vs == 1 || st_vs == 2 || st_vs == 3 || st_vs == 5) ? ((by_vs + 0.0375) / by_vs) : 1.0;
        float sc_vs = inst.corner_r;
        float dden = max(0.95 * sc_vs, 1e-5);
        float L_vs = 0.5000 * sc_vs * lenk * clamp(abs(inst.half_ext.x) / dden, 0.0, 20.0);
        float w_vs = (by_vs / ts_vs) * sc_vs * widk * clamp(abs(inst.half_ext.y) / dden, 0.0, 20.0);
        float cr2 = cos(inst.rot);
        float sr2 = sin(inst.rot);
        float2 loc = uv * float2(L_vs, w_vs);
        float2 rot_p = float2(loc.x * cr2 - loc.y * sr2, loc.x * sr2 + loc.y * cr2);
        float2 world = inst.pos + rot_p - gFrame.cam_pos;
        float2 cam_space = float2(world.x * gFrame.cos_r + world.y * gFrame.sin_r,
                                  -world.x * gFrame.sin_r + world.y * gFrame.cos_r);
        PSIn o = (PSIn)0;
        o.sv_pos = float4(cam_space * gFrame.view_scale, 0.0, 1.0);
        o.shape = inst.shape;
        o.col = inst.col;
        return o;
    }
    bool is_straight_tile = false;
    if (inst.shape < -0.5) {
        int code_vs = (int)round(-inst.shape);
        int st_vs = code_vs % 16;
        if (st_vs != 4 && abs(inst.in_rot - inst.rot) < 0.001) {
            is_straight_tile = true;
        }
    }
    float2 local;
    float pad_s = (0.135 / ts_vs) * inst.corner_r;
    if (is_straight_tile) {
        float y_k = max(0.50, (by_vs / ts_vs) * 1.35 / 0.95);
        local = uv * float2(abs(inst.half_ext.x) * 0.70 + pad_s,
                            abs(inst.half_ext.y) * y_k + pad_s);
    } else if (inst.shape >= 1.25 && inst.shape < 1.95) {
        // 6.734: 解析圆弧 (1.5) 与胶囊段 (1.75) 拖尾，CPU 已计算含光晕/AA 的紧凑包围盒
        local = uv * inst.half_ext;
        if (inst.shape < 1.75) local.x += inst.in_rot;
    } else {
        float y_scale = max(1.0, (by_vs / ts_vs) / 0.275);
        local = (inst.shape < 0.5)
            ? (uv * max(abs(inst.half_ext.x), abs(inst.half_ext.y) * y_scale))
            : (uv * inst.half_ext);
        if (inst.shape < 3.5) local += uv * pad_s;
    }

    PSIn o;
    float cr2 = cos(inst.rot);
    float sr2 = sin(inst.rot);
    if (inst.shape >= 3.5) {
        // Screen-space HUD (pixels from top-left)
        float2 rloc = local;
        if (abs(inst.rot) > 1e-5) {
            rloc = float2(local.x * cr2 - local.y * sr2, local.x * sr2 + local.y * cr2);
        }
        float2 pix = inst.pos + rloc;
        o.sv_pos = float4(pix.x * 2.0 * gFrame.inv_w - 1.0, 1.0 - pix.y * 2.0 * gFrame.inv_h, 0.0, 1.0);
        o.local = uv;
        o.gpos = pix;
    } else {
        float2 rotated = local;
        if (inst.shape >= 0.5 || is_straight_tile) {
            rotated = float2(local.x * cr2 - local.y * sr2, local.x * sr2 + local.y * cr2);
        }
        float2 world = inst.pos + rotated - gFrame.cam_pos;
        float2 cam_space = float2(world.x * gFrame.cos_r + world.y * gFrame.sin_r,
                                  -world.x * gFrame.sin_r + world.y * gFrame.cos_r);
        o.sv_pos = float4(cam_space * gFrame.view_scale, 0.0, 1.0);
        o.local = is_straight_tile ? rotated : local;
        o.gpos = inst.pos + rotated;   // 世界坐标：砖面贴图按世界空间铺（原版 _TileScale）
    }
    o.cs1 = float2(cos(inst.in_rot), sin(inst.in_rot));
    o.cs2 = float2(cr2, sr2);
    o.half_ext = inst.half_ext;
    o.shape = inst.shape;
    o.corner_r = inst.corner_r;
    o.rots = float2(inst.in_rot, inst.rot);
    o.glyph_bits = uint4(asuint(inst.bcol.x), asuint(inst.bcol.y), asuint(inst.bcol.z), asuint(inst.bcol.w));
    // 6.483: _UV2Offset 必须在 VS 里按「实例」算一次（PS 里用 gpos 会被逐像素插值 ⇒ 逐像素噪声）
    o.uvoff = UV2OFF_ON ? inst.uvoff : float2(0.0, 0.0);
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

// SRC: FloorMesh.cs:614-632 —— 两条「臂偏移线」的交点（斜接点）
float2 line_isect(float2 a, float2 u, float2 b, float2 v) {
    float cr = u.x * v.y - u.y * v.x;
    if (abs(cr) < 1e-6) return a;
    float t = ((b.x - a.x) * v.y - (b.y - a.y) * v.x) / cr;
    return a + u * t;
}

// 6.471：原版 tex_floorEdgeDefault = rs13（2×128，两列完全相同，assets\textures\rs13.png 逐行实测）
//   Unity 的 v=1 对应 PNG 首行，行值：row 0..6 = 86、7=112、8=144.5、9=177.5、10=209.5、11=243、
//   row 12..127 = 255。采样点 v 传进来（0=砖心、1=外轮廓），按 128 行做线性插值。
//   乘 _ShadowTune=1.23 之后前 90% 全被 clamp 到 1，只有外轮廓最后 ~5 px 才真的变暗。
float ramp_rs13(float v) {
    float ypx = (1.0 - saturate(v)) * 128.0 - 0.5;     // 行坐标（0 = PNG 首行）
    if (ypx >= 12.5) return 1.0;
    if (ypx <= 6.5) return 86.0 / 255.0;
    const float rv[7] = { 86.0 / 255.0, 112.0 / 255.0, 144.5 / 255.0, 177.5 / 255.0,
                          209.5 / 255.0, 243.0 / 255.0, 1.0 };
    float t = ypx - 6.5;                               // 0..6
    int i0 = (int)min(floor(t), 5.0);
    return lerp(rv[i0], rv[i0 + 1], t - (float)i0);
}

float sd_seg(float2 p, float2 a, float2 b) {
    float2 pa = p - a, ba = b - a;
    float h = clamp(dot(pa, ba) / max(dot(ba, ba), 1e-12), 0.0, 1.0);
    return length(pa - ba * h);
}

float4 PSMain(PSIn i) : SV_TARGET {
    float aa = max(0.015, 1.3 / max(gFrame.px_per_unit, 1.0));
    // 6.290：砖体自己的边缘只允许 ~1 px 抗锯齿。上面那个 aa 是为了大色块（装饰/图标）不闪，
    //   在 163 px/格 下被夹到 0.015 世界单位 = 2.4 px，砖的上缘于是拉出 5–6 px 软坡；
    //   原版实测（temp\edge_prof.py，x=1300 竖直剖面）上缘是 **1 行硬跳变**
    //   （y494=0 → y495=67），随后 3 行暗环（67/71/74）再进砖面 122。砖体单独用 taa。
    // 6.470：原版砖的轮廓是**硬像素边**（temp\edge_raw.py x=1000 y=716..719 = 0,0,0,142,
    //   中间没有任何过渡），我方旧值 0.8 px 的 smoothstep 拉出 2 px 软坡（0,19,113,142）。
    //   收到 0.18 px 后轮廓带 MAE 36.0 → 32.0（全帧 3.128 → 3.150，是拿 1.1 万轮廓像素
    //   换的，轮廓优先）。圆角弧仍靠多边形采样保证，不靠 AA。
    float taa = max(0.0010, 0.18 / max(gFrame.px_per_unit, 1.0));
    if (i.shape < 0.5) {
        if (gFrame.px_per_unit < 4.0) {
            return i.col;
        }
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
        // 6.507：Multitap 剩 2 下 ⇒ Neon 的边缘贴图换成 tex_floorEdgeNeon2（双亮线）。
        //   SRC: scrFloor.cs:1637 `value5 = ((tapsNeeded - tapsSoFar == 2) ? gc.tex_floorEdgeNeon2 : gc.tex_floorEdgeNeon)`
        //        + :1936 UpdateMultitapTexture（每敲一下重挑一次贴图）。
        bool neon2 = (code & 64) != 0;
        if (neon2) code -= 64;
        int style = code;
        float sc = i.corner_r;
        // 6.233：Mod 直读 mesh 顶点定案（temp\o865_art9\tileart.txt）——
        //   body 顶点 x±0.780 / y±0.450 ⇒ 砖体真尺寸 **1.560 × 0.900 世界单位**；
        //   bounds 的 1.120 = 0.900 + 上下各 0.110 的 shadow 裙边（uv.y=2.0 那圈）。
        //   ⇒ 我方单位（1 砖 = 1.5 世界）半长 0.780/1.5 = **0.52**、半厚 0.450/1.5 = **0.30**。
        //   旧值 0.495/0.28 只差 5%，不是主因；主因是 uv.y 口径（见下面 abs(i.local.y) 那段注释）。
        // 6.466：改回**真值** —— 探针 meshdump 实测 FloorMesh width=0.4125 / length=0.75（1 砖 = 1.5 世界单位）
        //   ⇒ 半长 = 0.5000·sc、半厚 = 0.2750·sc（旧值 0.505/0.2754 是照观感把砖拉长 1% 去盖砖缝，已废弃）
        // 6.501 逐风格砖体尺寸（真值）：SRC scrFloor.cs:15-21 `NonStandardExtraLength = 0.03` /
        //   `NonStandardExtraWidth = 0.0375` + SetTrackStyle 的四个分支：
        //     初值 num = (x + 0.03) * lengthMult、width = (y + 0.0375) * widthMult（x=0.75, y=0.4125, mult=2）
        //     ⇒ 加宽值 = 长 1.56 / 宽 0.9；收回值 = 长 1.50 / 宽 0.825。
        //     Basic(3)/Neon(1)/NeonLight(2)：长宽都保持加宽值 ⇒ 长 ×1.04、宽 ×0.9/0.825 = ×1.0909；
        //     Minimal(5)：只把长度收回 x*lengthMult，**宽度仍 0.9** ⇒ 只加宽；
        //     Standard(0)/Gems(4)（default 分支）：长宽都收回 ⇒ 原值。
        //   原版像素验证（zoom 30、540 px/砖）：Basic/Minimal 带高 324 = 0.9×360 ✓、Neon/NeonLight 364（+白影）。
        float bx = (gBaseDimX > 1e-4) ? gBaseDimX : 0.75;
        float by = (gBaseDimY > 1e-4) ? gBaseDimY : 0.4125;
        float ts = 2.0 * bx;
        float lenk = 1.0, widk = 1.0;
        if (style == 1 || style == 2 || style == 3) { lenk = (bx + 0.03) / bx; widk = (by + 0.0375) / by; }
        else if (style == 5) { widk = (by + 0.0375) / by; }
        float hh0 = is_shadow ? (abs(i.half_ext.y) / 1.22) : abs(i.half_ext.y);
        float hw0 = is_shadow ? max(0.0, abs(i.half_ext.x) - 0.22 * hh0) : abs(i.half_ext.x);
        float dim_denom = max(0.95 * sc, 1e-5);
        float dim_len = clamp(hw0 / dim_denom, 0.0, 20.0);
        float dim_wid = clamp(hh0 / dim_denom, 0.0, 20.0);
        float L = 0.5000 * sc * lenk * dim_len;
        float w = ((style == 4) ? (0.303 / ts) : (by / ts)) * sc * widk * dim_wid;
        float2 p = i.local;
        float2 d1 = i.cs1;
        float2 d1_orig = d1;
        float2 d2 = i.cs2;

        // ===== 6.506 Gems(4) 整砖 sprite：直接按原版 FloorMesh 的 sprite 分支画，不做砖形/棱面近似 =====
        // SRC: scrFloor.cs:1608-1613/1669-1670 —— style==Gems ⇒ _TileTex = gc.tex_gem、floorMesh._isSprite = 1；
        //   FloorMesh.cs:450-491 的 sprite 分支是**单位四边形**（顶点 ±0.5、uv ±0.5、无 inset 环、无阴影多边形），
        //   长度/宽度不参与建面 ⇒ 原版 Gems 砖体是 **1×1 游戏单位**、以砖心为中心的四边形（不受 1.5×0.825 砖形约束）。
        //   实测（fxo4 原版帧 x=960）：竖向 360..718 = 359 px ≈ 1 游戏单位（360 px/单位），横向中心 x=961 ⇒ 对称居中 ✓，
        //   且带高 359 ⇒ 完全没有 0.11 的阴影裙边（sprite 分支不建 cw/ccwShadowPolygon）。
        // 半边长换算到我方 shader 单位：x 1 单位 = ts 世界 ⇒ 0.5/ts。
        if (style == 4) {
            // 原版 sprite 分支在建面时就 return（FloorMesh.cs:450-491），**没有 cw/ccwShadowPolygon**，
            // 所以这块砖的「投影副本」（code+1000）必须整块不画，否则会把 gem 再叠一遍（实测下半被压暗 20 级）。
            if (is_shadow) return float4(0.0, 0.0, 0.0, 0.0);
            float gh = 0.5 / ts;
            float2 gq = float2(gh, gh) * float2(hw0, hh0) / 0.95;
            float gd = sd_box(p, gq, 0.0);
            if (gd > taa) return float4(0.0, 0.0, 0.0, 0.0);
            float ga = 1.0 - smoothstep(-taa, taa, gd);
            // uv：sprite 的 uv 就是 ±0.5（FloorMesh.cs:467-473），即整张贴图铺满四边形
            float2 guv = float2(p.x / max(2.0 * gq.x, 1e-5) + 0.5, 0.5 - p.y / max(2.0 * gq.y, 1e-5));
            float4 g = gGemTex.SampleLevel(gTileSamp, guv, 0.0);
            // 原版 PS 的 sprite 路径同样是 `rgb = _TileTex.rgb * _Color(tint)`，alpha 取贴图 alpha × 砖 alpha
            return float4(g.rgb * i.col.rgb, g.a * i.col.a * ga);
        }

        // 原版 SetTrackStyle（scrFloor.cs L1613-1670）：标准风格把 gc.tex_floorTileDefault
        // 当成砖面贴图，_TileScale = 10（沿砖长重复 10 次），再乘轨道色。原版砖面几乎
        // 是平的（编辑器官图实测面内起伏只有 ±3%），所以这里不再做“均值归一化 + 2 倍
        // 对比度”那种加强，越加强越像石纹、越不像原版的水泥面。
        bool std_face = (style == 0 || style == 4);
        float2 sum = d1 + d2;
        float sum_len = length(sum);
        float d;
        // 6.475：原版 FloorMesh 自带外侧阴影条带（FloorMesh.cs:493/502-508/534-535/553-574）：
        //   砖外 0.11 宽、uv.y 1(内)→2(外)、顶点色 white；PS `v2.y>1` 分支 a=(2-uv.y)^1.3·_ShadowColor.a。
        //   实测（temp\shadow_gray 原版灰底帧，col 1200）：带宽 7.3 px = 0.11 游戏单位，
        //   剖面 128→78/87/95/103/111/117/123→128，与 (1-d/S)^1.3·0.45 吻合。
        bool strip_ok = false;
        float along = 0.0;
        bool use_cap = false;   // true = 折角分支，条带端头用「端面平面距离」裁；false = 走 |along| <= L
        float cap_d = 0.0;
        float cap_lo = -1e9;    // 6.575：D 形掉头砖的两端（阴影条带不许越过去）
        float cap_hi = 1e9;
        float dm = 0.0;         // 折角的斜接偏移场（半空间求交），直砖不用      // 到最近「端面平面」的距离（折角砖用；直砖走 |along| <= L）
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
            along = ao; strip_ok = true;
            float bo = abs(dot(p, float2(-d2.y, d2.x)));
            float mw = 0.543 * L;                       // 半长（6.285 实测标定：总长 96 px ≈ 0.68 格）
            float d_in = sd_box(float2(ao, bo), float2(mw, w), 0.0);
            float tip0 = mw - w;                        // 斜边 45°：尖的水平投影等于半厚
            float aw = (ao > tip0) ? (w * (mw - ao) / (mw - tip0)) : w;
            d = max(d_in, bo - aw);
        } else if (sum_len > 0.001) {
            // 6.48x：折角砖按原版真实拓扑重建（SRC: FloorMesh.cs:590-1010）
            //   原版**不是**两条臂的并集，而是一个斜接带多边形（GeneratePolygon:960-1000 的顺序）：
            //     [startMore] + ccw角点 + [endLess, endMore] + cw角点 + [startLess]
            //   · 凹侧（ccw）取 ccwIntersection 斜接点 ⇒ 内侧缺口被填成尖角（并集会留空）
            //   · 凸侧（cw）在 shortAngle<120° 时换成 CreateCircleArc 的圆弧（半径 num6·width、
            //     圆心 Lerp(cwIntersection, 砖心, num6)），否则也取斜接点
            //   · 先按 :591 交换：保证 Mod360(angle1-angle0) < π（约等于 shortAngle）
            float cs = d1.x * d2.y - d1.y * d2.x;
            float dt = dot(d1, d2);
            float ang = atan2(cs, dt);                    // (-π, π]
            if (ang < 0.0) ang += 6.2831853;
            if (ang >= 3.14159265) {                      // SRC: :591-596 交换 angle0/angle1
                float2 td = d1; d1 = d2; d2 = td;
                ang = 6.2831853 - ang;
            }
            if (ang < 0.0001) {
                // 6.575：shortAngle == 0（entry == exit）是**掉头砖**，原版走 FloorMesh.cs:604-612
                //   的 zeroAngle 分支：origin 沿出口方向回移 length*0.3333/4、length *= 2/3，
                //   多边形 = 矩形 + 出口端半圆（半径 = 半宽）⇒ 一端圆头、一端平头的 D 形。
                //   探针 meshdump F2（width=0.4125 length=0.75 世界单位）实测：
                //     矩形 y ∈ [-0.4375, +0.0625]、半圆圆心 (0, +0.0625) 半径 0.4125，
                //     即 平端 = -0.58333L、圆头中心 = +0.08333L、圆头半径 = w、总长 0.9125 世界 = 0.608 格。
                //   旧写法把 F0/F4 的 piAngle 数据（±0.7500 矩形）错当成 zeroAngle 的实测值，
                //   于是掉头砖被画成满格方砖，2/3 长度和圆头一起丢了。
                //   朝向：d2 = 出口方向（指向下一块砖）。原版那块砖的圆头在**进入端**
                //   （F2 局部 +y 与出口方向反号），所以圆头取 −d2 侧、平端取 +d2 侧。
                float a2 = dot(p, d2);
                float b2 = abs(dot(p, float2(-d2.y, d2.x)));
                const float z_hi =  0.5833333 * L;     // 平端（出口侧）
                const float z_a1 = -0.0833333 * L;     // 圆头圆心（进入侧）
                const float z_c  = 0.5 * (z_hi + z_a1);
                const float z_h  = 0.5 * (z_hi - z_a1);
                float dzr = sd_box(float2(a2 - z_c, b2), float2(z_h, w), 0.0);
                float dzc = length(float2(a2 - z_a1, b2)) - w;
                d = min(dzr, dzc);
                along = a2; strip_ok = true; cap_hi = z_hi;
            } else {
            // 6.725：移除 (0°, 5°) 直砖捷径，落入多边形+圆弧分支；并按 FloorMesh.cs:635 处理锐角 isPathOverlapping
            float p1x = -d1.y, p1y = d1.x;                // perp(d1) = dir(angle0+90°)
            float p2x = -d2.y, p2y = d2.x;
            float2 v1 = d1 * L, v2 = d2 * L;
            float2 startMore = v1 + float2(p1x, p1y) * w;
            float2 startLess = v1 - float2(p1x, p1y) * w;
            float2 endMore   = v2 + float2(p2x, p2y) * w;
            float2 endLess   = v2 - float2(p2x, p2y) * w;
            float2 ccwInt = line_isect(startMore, d1, endLess, d2);   // SRC: :631
            float2 cwInt  = line_isect(startLess, d1, endMore, d2);   // SRC: :632
            bool is_overlap = dot(startMore, startMore) < dot(ccwInt, ccwInt); // SRC: :635
            float n6 = 0.0;                                           // SRC: :633-665
            const float A5 = 0.08726646, A30 = 0.5235988, A45 = 0.7853982;
            const float A90 = 1.5707963, A120 = 2.0943951;
            if (ang < A5) {
                n6 = 1.0;
            } else if (ang < A30) {
                n6 = lerp(1.0, 0.83, pow(saturate((ang - A5) / 0.4363323), 0.5));
            } else if (ang < A45) {
                n6 = lerp(0.83, 0.77, saturate((ang - A30) / 0.2617994));
            } else if (ang < A90) {
                n6 = lerp(0.77, 0.15, pow(saturate((ang - A45) / 0.7853982), 0.7));
            } else if (ang < A120) {
                n6 = lerp(0.15, 0.0, pow(saturate((ang - A90) / 0.5235988), 0.5));
            }
            if (n6 < 0.001) n6 = 0.0;                                 // SRC: :658-665
            float2 cwCenter = cwInt * (1.0 - n6);                     // SRC: :667
            float rr = n6 * w;                                        // SRC: :669
            float2 P[20];
            int np = 0;
            if (is_overlap) {
                // SRC: FloorMesh.cs:710-720, 992-999 —— 锐角内侧重叠时用 ov0/ov1/ov2 裁切
                float2 p1v = float2(p1x, p1y);
                float2 p2v = float2(p2x, p2y);
                float2 ov0 = line_isect(startLess, p1v, endLess, d2);
                float2 ov1 = line_isect(startLess, p1v, endLess, p2v);
                float2 ov2 = line_isect(endLess, p2v, startMore, d1);
                P[np++] = startMore;
                P[np++] = ov2;
                P[np++] = endMore;
                if (ang < 2.0942953 && rr > 1e-6) {
                    float aA = atan2(d2.y, d2.x) + 1.5707963;
                    float aB = atan2(d1.y, d1.x) - 1.5707963;
                    if (aA > aB) aA -= 6.2831853;
                    const int kN = 12;
                    [unroll] for (int q = 0; q < kN; ++q) {
                        float aa = aA + (aB - aA) * ((float)q / (kN - 1.0));
                        P[np++] = cwCenter + rr * float2(cos(aa), sin(aa));
                    }
                } else {
                    P[np++] = cwInt;
                }
                P[np++] = startLess;
                P[np++] = ov0;
                P[np++] = endLess;
                P[np++] = ov1;
            } else {
                P[np++] = startMore;
                P[np++] = ccwInt;
                P[np++] = endLess;
                P[np++] = endMore;
                if (ang < 2.0942953 && rr > 1e-6) {
                    float aA = atan2(d2.y, d2.x) + 1.5707963;
                    float aB = atan2(d1.y, d1.x) - 1.5707963;
                    if (aA > aB) aA -= 6.2831853;
                    const int kN = 12;
                    [unroll] for (int q = 0; q < kN; ++q) {
                        float aa = aA + (aB - aA) * ((float)q / (kN - 1.0));
                        P[np++] = cwCenter + rr * float2(cos(aa), sin(aa));
                    }
                } else {
                    P[np++] = cwInt;
                }
                P[np++] = startLess;
            }
            float dseg = 1e9;
            dm = -1e9;                // 斜接偏移场：max_e dot(p - A_e, n_out_e) = 沿顶点法线外扩的距离
            float2 cen = float2(0.0, 0.0);
            [unroll] for (int q = 0; q < 20; ++q) { if (q < np) cen += P[q]; }
            cen /= max(1.0, (float)np);
            int inw = 0;
            int kbest = 0;
            [unroll] for (int k = 0; k < 20; ++k) {
                if (k >= np) break;
                float2 A = P[k];
                float2 B = P[(k == np - 1) ? 0 : (k + 1)];
                float dk = sd_seg(p, A, B);
                if (dk < dseg) { dseg = dk; kbest = k; }
                float2 e = B - A;
                float el = max(1e-6, length(e));
                float2 no = float2(e.y, -e.x) / el;                 // 候选法线
                if (dot(no, cen - A) > 0.0) no = -no;               // 指向外侧（远离质心）
                dm = max(dm, dot(p - A, no));
                if ((A.y > p.y) != (B.y > p.y)) {
                    float xi = (B.x - A.x) * (p.y - A.y) / (B.y - A.y) + A.x;
                    if (p.x < xi) inw = 1 - inw;
                }
            }
            d = (inw != 0) ? -dseg : dseg;
            cap_d = min(abs(dot(p - v1, d1)), abs(dot(p - v2, d2)));
            strip_ok = true; use_cap = true;
            }   // end ang >= 0.0001
        } else {
            float a = dot(p, d2);
            float b = abs(dot(p, float2(-d2.y, d2.x)));
            d = sd_box(float2(a, b), float2(L, w), 0.0);
            along = a; strip_ok = true;
        }

        // 6.475：砖外阴影条带。S = 0.11 游戏单位 = 0.0733*sc；只贴两条长边（|along| <= L），两头没有。
        if (d > 0.0) {
            // 6.475 单位换算修正：0.11 游戏单位在原版灰底帧上是 **7.3 px**（ppu 66.7），
            //   而 0.0733*sc 实测出 11 px（=0.165*sc）—— 我方 shader 的 world 单位与原版是 1.5:1，
            //   要 7.3 px 得 0.0733/1.5 = 0.0489*sc。
            // 6.478：对灰底剖面做最小二乘拟合（7 个像素中心，rms 0.0019）：
            //   A = 0.4264（= 材质 _ShadowColor.a 0.45 减我方渲染的 +0.024 常数底），p = 1.300（与 PS 的 pow(...,1.3) 一致），
            //   S = 7.70 px（不是先前按"非零行数"估的 7.3）。112.5 px/单位 ⇒ S = 7.70 / 112.5 = 0.0684*sc。
            // 6.504：S 回到 mesh 真值 —— FloorMesh.cs `shadowWidth = 0.11`（游戏单位）
            //   ⇒ 0.11/1.5 = 0.0733 我方单位。旧值 0.0684*sc 是当年按「可见截止行」估的，
            //   把 pow(...,1.3) 的衰减尾巴也算进宽度里了；剖面本身由 pow + _ShadowColor.a 决定。
            float S = (0.11 / ts) * sc;
            float sa = 0.0;
            bool end_ok = use_cap ? (cap_d >= d)
                                  : (along >= cap_lo && along <= cap_hi && abs(along) <= L);
            float dd = use_cap ? dm : d;     // 折角走斜接偏移场（SRC: :908-915 顶点法线外扩），直砖走欧氏距离
            // 6.722：谱面未显式设 trackShadowColor 时按本砖各自 style 取原版默认 _ShadowColor（scrFloor.cs:1623-1656）
            float4 sh_col = gFrame.shadow_rgba;
            if (sh_col.r < 0.0) {
                if (style == 1 || style == 2)      sh_col = float4(1.0, 1.0, 1.0, 89.0 / 255.0);
                else if (style == 3 || style == 5) sh_col = float4(0.0, 0.0, 0.0, 0.0);
                else                               sh_col = float4(0.0, 0.0, 0.0, 115.0 / 255.0);
            }
            if (!is_shadow && strip_ok && dd > 0.0 && dd < S && end_ok)
                sa = pow(1.0 - dd / S, 1.3) * sh_col.a * i.col.a;
            float3 shrgb = sh_col.rgb * i.col.rgb;
            return float4(shrgb, sa);
        }

        float fill_a = 1.0 - smoothstep(-taa, taa, d);
        // 原版每块砖底下另有一张 soft shadow（FloorMesh.cs shadowWidth = 0.11，
        // shadow.png 峰值 alpha 122/255 ≈ 0.478，与 _ShadowColor black@0.45 对得上）。
        // 这里把同一块砖的剪影外扩 0.11 格做软衰减，并且先于砖体绘制：
        // 砖体盖住内部，只在接缝和砖外留一圈阴影。原版接缝实测：缝中心比两侧砖面
        // 暗约 27%，缝宽约砖厚的 20%，所以峰值用 0.16（相邻两块叠起来 ≈0.29）。
        if (is_shadow) {
            return float4(0.0, 0.0, 0.0, 0.0);
        }

        float3 texk = float3(1.0, 1.0, 1.0);
        float2 uvT = float2(0.0, 0.0);
        // 6.701：原版 SetTrackStyle（scrFloor.cs:1608-1620）给**每种**风格都定了一张 _TileTex：
        //   Gems → gc.tex_gem（t6，sprite 路径已单独处理）；
        //   Standard → gc.tex_floorTileDefault（t1 的默认绑定）；
        //   其余（Neon/NeonLight/Basic/Minimal）→ gc.tex_floorTileNone（t5，2×2 纯白）；
        //   任何风格下 `customTexture != null` 都优先，走 t1（本帧该 run 的描述符已被换成它，
        //   CPU 侧把 gFrame.pad 抬到 3 当"本 run 是自定义贴图"的标记）。
        //   旧代码只让 std_face 采样 t1，非 Standard 的 t5 声明了却在全 shader 里没有采样点（死接线）。
        const bool tex_custom = (gFrame.pad > 2.5);
        if (gFrame.pad > 0.5) {
            float gTexInv = asfloat(_lut_pad.x);
            if (gTexInv <= 0.0) gTexInv = 0.1;
            float gTexRatio = asfloat(_lut_pad.y);
            float per10 = 2.0 * max(L, 1e-5) / (ts * max(gTexInv, 1e-5));
            float2 uvoff = i.uvoff;
            float2 uv = uvoff + TILEUV_K * float2(dot(p, d1_orig), dot(p, float2(-d1_orig.y, d1_orig.x))) / per10;
            uvT = uv;
            if (gTexRatio > 0.0 && abs(gTexRatio - 1.0) > 1e-6) uv.x *= gTexRatio;
            const float ppu = gFrame.view_scale * 0.5 / max(gFrame.inv_h, 1e-9);
            const float duv = max(TILEUV_K, 1e-4) / max(per10 * ppu, 1e-9);
            float lod = log2(max(duv, 1e-8) * 2048.0);
            float lv = TILELOD_ON ? max(0.0, lod) : 0.0;
            // Standard/Gems 与"带自定义贴图"的 run 采 t1；其余非 Standard 采 t5（tex_floorTileNone）
            if (std_face || tex_custom) {
                texk = TILESAMP_POINT ? gTileTex.SampleLevel(gTileSampPoint, uv, lv).rgb
                                      : gTileTex.SampleLevel(gTileSamp, uv, lv).rgb;
            } else {
                texk = TILESAMP_POINT ? gTileNone.SampleLevel(gTileSampPoint, uv, lv).rgb
                                      : gTileNone.SampleLevel(gTileSamp, uv, lv).rgb;
            }
        }
        float sh_a = 0.0;
        float3 sh_rgb = float3(0.0, 0.0, 0.0);
        if (style != 1 && style != 2) {
            sh_a = tile_unlit ? STD_SHADOW_UNLIT : STD_SHADOW_A;
        }
        float3 base_rgb = i.col.rgb * lerp(texk, sh_rgb, sh_a);
        if (std_face && !tile_unlit) base_rgb = lerp(base_rgb, float3(1.0, 1.0, 1.0), STD_SHEEN);

        float3 body = base_rgb;
        // 6.479 试过 wRim=0.110*sc（把压暗带收到 <1 px）：砖面第 1 行 229→243.5（原版 246.5），
        //   但边缘那一行 143→78.5（原版 148.4）—— 压暗带与条带在本实现里是两个分支，
        //   收窄压暗带就把边缘行的"压暗 + 半覆盖"混合拆掉了。净效果灰底 MAE 0.283→0.365，**已回退**。
        //   正解是让压暗带与条带共用一条连续场（原版是一张 mesh 一次 draw），留待重构。
        // 6.480：压暗带径向尺度单独给（wRim）。两张刺激谱（白砖 255 / 深砖 63 都放在 bg=128 上）实测：
        //   原版边缘内部那两行的压暗是**乘法**的（255→151 = 0.59，63→38 = 0.60，两谱一致），
        //   但压暗只占最外 ~1.5 px；用 w=0.275*sc(31 px) 会伸到 2.25 px，多吃掉砖面第 1 行。
        // 6.480 结论（两张谱同测）：原版边缘压暗**不是** rs13 那条 1.4 px 宽软斜坡，而是
        //   「最外 ~2 px 平顶 0.59 + 硬台阶回 1.0」——白砖 255→151/148、深砖 63→38/37，
        //   两谱同乘 0.59~0.60，且再往里一行就完全干净（247.8，与本实现逐行相同）。
        //   rs13 的 2×128 表结构上做不出「平顶 2 px + 硬边」（平顶/斜坡比 0.52 固定），
        //   所以这里保留 rs13 的平顶值，只在 2.2 px 处硬切成 1.0（软斜坡尾巴切掉）。
        // 6.480（两张刺激谱同测，白砖 255 / 深砖 63，均放 bg=128 上）：
        //   原版边缘压暗 = 「最外 ~2 px 平顶 0.59 + 硬台阶回 1.0」，白砖 255→151/148、深砖 63→38/37，
        //   两谱同乘 0.59~0.60 ⇒ 是**乘算的黑色叠加**，且再往里一行就完全干净（247.8，我方逐行相同）。
        //   rs13 2×128 表做不出「平顶 2 px + 硬边」（平顶/斜坡比固定 0.52），所以保留平顶值，
        //   只把 2.2 px 之外的软斜坡尾巴切掉。注意 vEdge=1 是**轮廓侧（最暗行 86/255）**、0 是砖心。
        float dist_in_raw = max(-d, 0.0);
        // 6.481 A/B（已回退）：wRim 0.275→0.335*sc、alpha AA 3.2→1.6 px 两次改动对本帧**零像素差**，
        //   说明端面接缝那 4 列的亮度不由压暗带斜坡宽度、也不由 alpha AA 宽度决定。
        // 6.481 A/B（全部零像素差，已回退）：wRim 0.275→0.335、alpha AA 3.2→1.6 px、SORTOLD、
        //   以及把 2.2 px 内一律钉成 rs13 最暗行（平顶）——**四项都对本帧零像素差**。
        //   ⇒ 端面接缝那 4 列（我方 154/157/147/163，原版 145 平顶）不经过这条 rim 分支，
        //   由另一处绘制产生；长边那一行则确实走 rim（6.480 已验证）。
        float vEdge = (std_face && dist_in_raw > 0.0195 * sc)
                    ? 0.0
                    : (1.0 - saturate(dist_in_raw / max(w, 1e-4)));   // SRC: FloorMesh.cs:539-547 —— 1 - inset/width
        float perP = 0.0;
        if (std_face && dist_in_raw <= 0.0195 * sc) {
            // SRC: floormesh_ps L77 —— perlin uv = uvt + uv2/_PerlinScale，uv2 = p·1.5（游戏单位）
            // 6.482：原版是 `tex2D(_PerlinTex, ...)`（硬件 LOD）。perlin uv 每像素推进 4.167/ppu，
            //   512² 贴图在 ppu=108 时 = 19.7 texel/px ⇒ 硬件 LOD≈4.3（≈32²），所以原版那条
            //   压暗带里的噪点是**粗颗粒而平滑**的。我方固定 mip0 ⇒ 逐像素抖动（接缝 143/156 交替）。
            const float per_ppu = gFrame.view_scale * 0.5 / max(gFrame.inv_h, 1e-9);
            const float per_lod = max(0.0, log2((ts / 0.36) * 512.0 / max(per_ppu, 1e-6)));
            perP = gPerlinTex.SampleLevel(gTileSamp, PERLUV_ON ? uvT : uvT + p / PERL_DIV, per_lod).r * 1.12;
        }
        float baseMul = min(ramp_rs13(vEdge) * 1.23 + perP * perP * perP, 1.0);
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
                if (neon2) {
                    // 6.507 SRC neon_edge2（`assets\textures\neon_edge2.png`，2×128 RGBA 逐行实测）：
                    //   与 neon_edge 前 10 行相同，但**在 y28 处又冲回 255**，形成第二条亮线：
                    //     y 0..3  = 241,241,246,250     y 4..9  = 255        饱和
                    //     y10..17 = 233→66（-23.86/行）  y18..27 = 66→43      第一条线 + 衰减
                    //     **y28..31 = 243,243,247,250**  y32..37 = 255        第二条亮线
                    //     y38..45 = 233→66               y46..55 = 66→43
                    //     y56..73 = 40→9                 y74..127 = 0         内半纯黑
                    //   y27→y28 是硬跳（43→243，无过渡），照真值直接切。
                    if (ypx <= 9.0) {
                        ramp = 1.0;
                    } else if (ypx < 28.0) {
                        if (ypx <= 17.0) ramp = saturate((233.0 - (ypx - 10.0) * 23.857) / 255.0);
                        else ramp = lerp(66.0 / 255.0, 43.0 / 255.0, (ypx - 17.0) / 10.0);
                    } else if (ypx <= 32.0) {
                        ramp = lerp(243.0 / 255.0, 1.0, (ypx - 28.0) / 4.0);
                    } else if (ypx <= 37.0) {
                        ramp = 1.0;
                    } else if (ypx < 74.0) {
                        if (ypx <= 45.0) ramp = saturate((233.0 - (ypx - 38.0) * 23.857) / 255.0);
                        else if (ypx <= 55.0) ramp = lerp(66.0 / 255.0, 43.0 / 255.0, (ypx - 45.0) / 10.0);
                        else ramp = lerp(40.0 / 255.0, 9.0 / 255.0, (ypx - 55.0) / 19.0);
                    } else {
                        ramp = 0.0;
                    }
                } else if (ypx <= 9.0) ramp = 1.0;
                else if (ypx >= 63.0) ramp = 0.0;
                else if (ypx <= 17.0) ramp = saturate((233.0 - (ypx - 10.0) * 23.857) / 255.0);
                else if (ypx <= 25.0) ramp = lerp(0.2588, 0.1882, (ypx - 17.0) / 8.0);
                else if (ypx <= 32.0) ramp = lerp(0.1882, 0.1216, (ypx - 25.0) / 7.0);
                else if (ypx <= 40.0) ramp = lerp(0.1216, 0.0588, (ypx - 32.0) / 8.0);
                else if (ypx <= 50.0) ramp = lerp(0.0588, 0.0196, (ypx - 40.0) / 10.0);
                else ramp = lerp(0.0196, 0.0039, (ypx - 50.0) / 12.0);
            } else if (style == 2) {
                // 6.503 SRC neonLight_edge（`assets\textures\neonLight_edge.png`，2×128 RGBA 逐行实测）：
                //   y0..9 = 255 饱和；y10..16 陡降 252/243/235/220/197/174/162；
                //   y17..56 缓降 161→129；**y57..127 = 128 恒定**（占 55% 的行）。
                //   旧实现 `0.5 + 0.5*uv_y` 是整条线性 ⇒ 亮度从 89 涨到 177 要走满整个半厚
                //   （162 px），原版只要 ~62 px（57 行 × 1.27 px/行）。实测：原版面内 89、缝边峰 177、
                //   过渡 62 px；我方改前过渡 ~176 px，砖面被画成"大亮框"。
                //   锚点按原贴图行值取（每段线性，误差 <1 灰度级）。
                const float ypx2 = (1.0 - uv_y) * 127.0;
                if (ypx2 <= 9.0) {
                    ramp = 1.0;
                } else if (ypx2 >= 57.0) {
                    ramp = 128.0 / 255.0;
                } else {
                    const float ky[15] = {  9.0, 10.0, 11.0, 12.0, 13.0, 14.0, 15.0, 16.0,
                                           20.0, 25.0, 30.0, 36.0, 45.0, 50.0, 57.0 };
                    const float kv[15] = { 1.0, 252.0 / 255.0, 243.0 / 255.0, 235.0 / 255.0,
                                           220.0 / 255.0, 197.0 / 255.0, 174.0 / 255.0, 162.0 / 255.0,
                                           157.0 / 255.0, 151.0 / 255.0, 146.0 / 255.0, 138.0 / 255.0,
                                           132.0 / 255.0, 130.0 / 255.0, 128.0 / 255.0 };
                    ramp = kv[14];
                    for (int k = 0; k < 14; ++k) {
                        if (ypx2 <= ky[k + 1]) {
                            ramp = lerp(kv[k], kv[k + 1], (ypx2 - ky[k]) / (ky[k + 1] - ky[k]));
                            break;
                        }
                    }
                }
            } else if (style == 3) {
                // 6.502 SRC basic_edge（`assets\textures\basic_edge.png`，2×128 RGB 逐行实测）：
                //   y0..17 = (0,0,0) **纯黑 18 行**，y18..127 = 255 纯白。旧实现取的是整条贴图的均值
                //   219.1/255（= (18*0 + 110*255)/128）⇒ 平色无框。真值的黑边宽 = 18/128 × 半厚
                //   0.45 Unity = 0.0633 Unity = 22.8 px（360 px/Unity），两块砖在缝处重叠
                //   0.06 Unity（1.56 - 1.5）⇒ 黑区并集 = 0.0633*2 - 0.06 = **0.0666 Unity = 24.0 px**，
                //   与原版实测（y=540 行 x=138..161 = 24 px，(0,0,0)）完全吻合。
                //   原版 PS `color = tileBlend * min(rim*_ShadowTune + perlin^3, 1)`，Basic 的 perlin
                //   是 tex_perlinNone(blacksquare)=0 ⇒ 黑边里颜色恒 0，硬边（双线性只糊 1 行 ≈1.2 px）。
                //   采样按纹素中心（bpx = 行号+0.5）：y0..17 全黑 ⇒ 黑/白分界在 bpx=17.5，
                //   即 17.5/128 × 0.45 = 0.0615 Unity，并集 2×0.0615-0.06 = 0.063 Unity ≈ 22.7 px；
                //   加上斜坡 1 行(1.2 px)的过渡被 lum<70 判据一并算进去 ⇒ 实测 24 px 与原版一致。
                const float bpx = (1.0 - uv_y) * 127.0;
                ramp = saturate(bpx - 17.5);                                  // 前 18 行纯黑，其后全白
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
            // Standard (0)：贴图 × base（base 里已含外轮廓 rs13 斜坡 + perlin³ 噪点，见上面 6.471）。
            //   旧的 0.018*sc / 0.57 暗环是「按实测剖面凑出来的等效物」，现在由真值公式取代。
            c = float4(body * baseMul, i.col.a * fill_a);
        }
        return c;
    } else if (i.shape < 1.25) {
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
    } else if (i.shape < 1.75) {
        // 6.734: 解析圆弧拖尾 SDF（局部系原点=圆心，+X=弧中点，|half_sw| <= PI/2）
        float half_sw = i.corner_r;
        float H = abs(half_sw);
        float sgn = (half_sw >= 0.0) ? 1.0 : -1.0;
        float life0 = i.bcol.x;
        float life1 = i.bcol.y;
        float r0 = i.bcol.z;
        float r1 = i.bcol.w;
        float cap0 = i.uvoff.x;
        float cap1 = i.uvoff.y;

        float2 p = i.local;
        float r = length(p);
        float r_pad = 0.13 * (0.20 + 0.80 * max(life0, life1)) * 1.9 + aa;
        if (r < min(r0, r1) - r_pad || r > max(r0, r1) + r_pad) discard;

        float ang = (r > 1e-6) ? atan2(p.y, p.x) : 0.0;
        bool near_pos = (ang >= 0.0);
        bool is_end1 = (sgn > 0.0) ? near_pos : !near_pos;
        float cap_on = is_end1 ? cap1 : cap0;
        float h_eps = (cap_on < 0.5) ? 1e-5 : 0.0;

        float dist = 1e9;
        float s = 0.0;
        if (abs(ang) <= H + h_eps) {
            s = (H > 1e-6) ? saturate(0.5 + (sgn * ang) / (2.0 * H)) : 0.5;
            float r_arc = lerp(r0, r1, s);
            float slope = (r1 - r0) / max(r_arc * max(2.0 * H, 1e-4), 1e-4);
            dist = abs(r - r_arc) * rsqrt(1.0 + slope * slope);
        } else {
            if (cap_on < 0.5) discard;
            s = is_end1 ? 1.0 : 0.0;
            float re = is_end1 ? r1 : r0;
            float end_ang = near_pos ? H : -H;
            dist = length(p - float2(cos(end_ang), sin(end_ang)) * re);
        }

        float life = lerp(life0, life1, s);
        if (life <= 0.004) discard;
        float r_core = 0.13 * (0.20 + 0.80 * life);
        float r_max = r_core * 1.9;
        if (dist >= r_max + aa) discard;
        float d = dist - r_core;
        float core = 1.0 - smoothstep(-aa, aa, d);
        float edge_fade = 1.0 - smoothstep(r_core, r_max, dist);
        float glow = exp(-max(d, 0.0) * 8.5) * 0.48 * edge_fade * edge_fade;
        float4 c = i.col;
        c.rgb = lerp(c.rgb, float3(1.0, 1.0, 1.0), core * 0.25);
        c.a *= (life * life) * saturate(core + glow);
        return c;
    } else if (i.shape < 1.95) {
        // 6.734: 解析胶囊段拖尾 SDF（局部系原点=线段中点，+X=线段方向）
        float hl = i.corner_r;
        float life0 = i.bcol.x;
        float life1 = i.bcol.y;
        float cap0 = i.uvoff.x;
        float cap1 = i.uvoff.y;
        float2 p = i.local;
        float r_pad = 0.13 * (0.20 + 0.80 * max(life0, life1)) * 1.9 + aa;
        if (abs(p.y) >= r_pad) discard;
        if (p.x < -hl - 1.5e-4 && cap0 < 0.5) discard;
        if (p.x > hl + 1.5e-4 && cap1 < 0.5) discard;
        float cx = clamp(p.x, -hl, hl);
        float s = (hl > 1e-6) ? saturate((cx + hl) / (2.0 * hl)) : 0.5;
        float dist = length(float2(p.x - cx, p.y));

        float life = lerp(life0, life1, s);
        if (life <= 0.004) discard;
        float r_core = 0.13 * (0.20 + 0.80 * life);
        float r_max = r_core * 1.9;
        if (dist >= r_max + aa) discard;
        float d = dist - r_core;
        float core = 1.0 - smoothstep(-aa, aa, d);
        float edge_fade = 1.0 - smoothstep(r_core, r_max, dist);
        float glow = exp(-max(d, 0.0) * 8.5) * 0.48 * edge_fade * edge_fade;
        float4 c = i.col;
        c.rgb = lerp(c.rgb, float3(1.0, 1.0, 1.0), core * 0.25);
        c.a *= (life * life) * saturate(core + glow);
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
    } else if (i.shape < 6.5) {
        // 16x8 bitmap half-glyph (2 rows per uint32 in glyph_bits.xyzw)
        float2 uv = i.local * 0.5 + 0.5;
        int col = clamp(int(floor(uv.x * 16.0)), 0, 15);
        int row = clamp(int(floor(uv.y * 8.0)), 0, 7);
        uint word = (row < 2) ? i.glyph_bits.x : ((row < 4) ? i.glyph_bits.y : ((row < 6) ? i.glyph_bits.z : i.glyph_bits.w));
        uint row_bits = ((row & 1) == 0) ? (word & 0xFFFFu) : (word >> 16);
        uint bit = (row_bits >> col) & 1u;
        if (bit == 0u) discard;
        return i.col;
    } else if (i.shape < 7.5) {
        // HUD font atlas glyph (Lucida Console 13pt)
        float2 uv = lerp(i.bcol.xy, i.bcol.zw, i.local * 0.5 + 0.5);
        float a = gHudFont.SampleLevel(gHudFontSamp, uv, 0.0).a;
        if (a <= 0.004) discard;
        return float4(i.col.rgb, i.col.a * a);
    } else {
        // Timing Scale SDF semicircle arc (pixel space; corner_r = radius, col.r = half_thick, col.g = zoom_mode)
        float2 p = i.local * i.half_ext;
        float d = max(abs(length(p) - i.corner_r) - i.col.r, p.y);
        float alpha = 1.0 - smoothstep(-0.75, 0.75, d);
        if (alpha <= 0.004) discard;
        float u = clamp(atan2(max(-p.y, 0.0), -p.x) / 3.14159265, 0.0, 1.0);
        float3 rgb;
        if (i.col.g < 0.5) {
            const float3 cols[7] = {
                float3(0.92, 0.22, 0.22), float3(0.95, 0.55, 0.18), float3(0.96, 0.86, 0.22),
                float3(0.28, 0.90, 0.36),
                float3(0.96, 0.86, 0.22), float3(0.95, 0.55, 0.18), float3(0.92, 0.22, 0.22)
            };
            int seg = clamp(int(floor(u * 7.0)), 0, 6);
            rgb = cols[seg];
        } else if (i.col.g < 1.5) {
            rgb = (u < 1.0 / 7.0 || u > 6.0 / 7.0) ? float3(0.50, 0.92, 0.42) : float3(0.28, 0.90, 0.36);
        } else {
            rgb = lerp(float3(0.18, 0.72, 0.30), float3(0.30, 0.96, 0.42), 1.0 - abs(u * 2.0 - 1.0));
        }
        return float4(rgb, i.col.a * alpha);
    }
}

struct PSInFar {
    float4 sv_pos : SV_POSITION;
    nointerpolation float4 col : COLOR0;
};

PSInFar VSMainFar(uint vid : SV_VertexID, uint iid : SV_InstanceID) {
    uint direct_rev = gPulseLen & 0x80000000u;
    uint pulse_len  = gPulseLen & 0x7FFFFFFFu;
    uint slot = (direct_rev != 0u) ? (gSlotBase - iid) : gSlots[iid + gSlotBase];
    InstanceData inst = gInstances[slot];
    if (inst.half_ext.y < 0.0 && pulse_len > 0u) {
        inst.half_ext.y = -inst.half_ext.y;
        uint seq = (direct_rev != 0u) ? asuint(inst.uvoff.x) : (slot % pulse_len);
        inst.col = float4(gColLut[seq].rgb, inst.col.a);
    }
    float2 corners[4] = {
        float2(-1.0, -1.0),
        float2( 1.0, -1.0),
        float2(-1.0,  1.0),
        float2( 1.0,  1.0)
    };
    float2 uv = corners[vid];
    float2 rot_p;
    float bx_far = (gBaseDimX > 1e-4) ? gBaseDimX : 0.75;
    float by_far = (gBaseDimY > 1e-4) ? gBaseDimY : 0.4125;
    float ts_far = 2.0 * bx_far;
    if (direct_rev != 0u) {
        rot_p = inst.bcol.xy * uv.x + inst.bcol.zw * uv.y;
    } else {
        int code_vs = (int)round(-inst.shape);
        int st_vs = code_vs & 15;
        float lenk = (st_vs == 1 || st_vs == 2 || st_vs == 3) ? ((bx_far + 0.03) / bx_far) : 1.0;
        float widk = (st_vs == 1 || st_vs == 2 || st_vs == 3 || st_vs == 5) ? ((by_far + 0.0375) / by_far) : 1.0;
        float sc_vs = inst.corner_r;
        float dden = max(0.95 * sc_vs, 1e-5);
        float L_vs = 0.5000 * sc_vs * lenk * clamp(abs(inst.half_ext.x) / dden, 0.0, 20.0);
        float w_vs = (by_far / ts_far) * sc_vs * widk * clamp(abs(inst.half_ext.y) / dden, 0.0, 20.0);
        float cr2 = cos(inst.rot);
        float sr2 = sin(inst.rot);
        float2 loc = uv * float2(L_vs, w_vs);
        rot_p = float2(loc.x * cr2 - loc.y * sr2, loc.x * sr2 + loc.y * cr2);
    }
    float2 world = inst.pos + rot_p - gFrame.cam_pos;
    float2 cam_space = float2(world.x * gFrame.cos_r + world.y * gFrame.sin_r,
                              -world.x * gFrame.sin_r + world.y * gFrame.cos_r);
    PSInFar o;
    o.sv_pos = float4(cam_space * gFrame.view_scale, 0.0, 1.0);
    o.col = inst.col;
    return o;
}

float4 PSMainFar(PSInFar i) : SV_TARGET {
    return i.col;
}
)HLSL"
