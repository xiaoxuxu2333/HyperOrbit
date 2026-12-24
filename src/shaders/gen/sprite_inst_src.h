// 自动生成，请勿手改。源 = src/shaders/sprite_inst.hlsl，生成器 = scripts/embed_shaders.py
// build.ps1 在编译前自动同步；改动 HLSL 只改 .hlsl，不要改本文件。
R"HLSL(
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
    float uv_off_y;
    uint tex_idx;
};

StructuredBuffer<SpriteInst> gInst : register(t1);
StructuredBuffer<float4> gTexTrim : register(t2);
Texture2D gTex[] : register(t0, space1);
SamplerState gSamp : register(s0);   // sprite 管线本来就是 wrap（装饰 tile 是真平铺）

struct SpriteVSOut {
    float4 pos : SV_POSITION;
    float2 uv  : TEXCOORD0;
    float4 col : COLOR0;
    nointerpolation uint tex_idx : TEXCOORD1;
    nointerpolation uint flags   : TEXCOORD2;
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
    if (all(abs(d.tile_uv - float2(1.0, 1.0)) < 1e-4) && d.pad == 0.0 && d.uv_off_y == 0.0 &&
        min(abs(d.half_v.x * view_scale.x), abs(d.half_v.y * view_scale.y)) > 0.04) {
        float4 tr = gTexTrim[d.tex_idx];
        c.x = lerp(2.0 * tr.x - 1.0, 2.0 * tr.z - 1.0, c.x * 0.5 + 0.5);
        c.y = lerp(1.0 - 2.0 * tr.w, 1.0 - 2.0 * tr.y, c.y * 0.5 + 0.5);
    }
    float2 local = c * d.half_v;
    float2 rot_local = float2(local.x * d.cos_v - local.y * d.sin_v,
                              local.x * d.sin_v + local.y * d.cos_v);
    float2 p = d.pos + rot_local;
    uint f = (uint)(d.rel_to + 0.5);
    float2 cam_space;
    if ((f & 1u) != 0u) {
        cam_space = p;
    } else {
        float2 w = p - cam_pos;
        cam_space = float2(w.x * cam_cos + w.y * cam_sin,
                           -w.x * cam_sin + w.y * cam_cos);
    }
    SpriteVSOut o;
    o.pos = float4(cam_space * view_scale, 0.0, 1.0);
    // V 轴：贴图 V=0 是图像顶行（stb 行序，上传不翻），c.y=+1（精灵顶）取 V=0 ⇒ 图像顶行贴精灵顶。
    // 已用 24 s 的「Now playing / 2024.02.04」字幕证伪「整层上下倒置」猜想：翻转后字幕从
    // 屏幕底部（与原版同位）跳到顶部并镜像，故此处保持 -0.5 系数（实测正解）。
    o.uv = (c * float2(0.5, -0.5) + 0.5) * d.tile_uv + float2(d.pad, d.uv_off_y);
    o.col = d.tint;
    o.tex_idx = d.tex_idx;
    o.flags = f;
    return o;
}

float4 SpritePS(SpriteVSOut i) : SV_TARGET {
#if USE_HW_MIP
    float4 c = gTex[NonUniformResourceIndex(i.tex_idx)].Sample(gSamp, i.uv);
#else
    float2 span = abs(ddx(i.uv)) + abs(ddy(i.uv));
    float4 c;
    if (max(span.x, span.y) > 0.25) {
        float2 o = span * 0.25;
        c = (gTex[NonUniformResourceIndex(i.tex_idx)].Sample(gSamp, i.uv + float2( o.x,  o.y))
           + gTex[NonUniformResourceIndex(i.tex_idx)].Sample(gSamp, i.uv + float2(-o.x,  o.y))
           + gTex[NonUniformResourceIndex(i.tex_idx)].Sample(gSamp, i.uv + float2( o.x, -o.y))
           + gTex[NonUniformResourceIndex(i.tex_idx)].Sample(gSamp, i.uv + float2(-o.x, -o.y))) * 0.25;
    } else {
        c = gTex[NonUniformResourceIndex(i.tex_idx)].Sample(gSamp, i.uv);
    }
#endif
    c *= i.col;
    if ((i.flags & 2u) != 0u) {
        c.rgb *= c.a;
        if ((i.flags & 4u) != 0u) c.a = 0.0;
    } else if (premul > 0.5) {
        c.rgb *= c.a;
    }
    return c;
}
)HLSL"
