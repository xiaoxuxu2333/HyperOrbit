// 自动生成，请勿手改。源 = src/shaders/floor.hlsl，生成器 = scripts/embed_shaders.py
// build.ps1 在编译前自动同步；改动 HLSL 只改 .hlsl，不要改本文件。
R"HLSL(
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
)HLSL"
