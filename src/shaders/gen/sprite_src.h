// 自动生成，请勿手改。源 = src/shaders/sprite.hlsl，生成器 = scripts/embed_shaders.py
// build.ps1 在编译前自动同步；改动 HLSL 只改 .hlsl，不要改本文件。
R"HLSL(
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
    float2 uv_off;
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
    o.uv = (c * float2(0.5, -0.5) + 0.5) * tile_uv + uv_off;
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
    float a = SampleSprite(i.uv).a * tint.a;
    if (a <= 0.001) discard;
    return float4(a, 0.0, 0.0, 1.0);
}

float4 SpriteBlendPS(SpriteVSOut i) : SV_TARGET {
    int2 pxy = int2(i.pos.xy);
    int packed = int(premul + 0.5);
    int bmode = packed & 15;
    int grab_src = (packed >> 6) & 1;   // 实验：HYPERORBIT_BMGRAB=1 时 src 用 grab（= 当前屏幕）代替贴图
    int pt_samp = (packed >> 7) & 1;    // imageSmoothing == 0 时走点采样
    int mmode = packed & 48;
    float mask_a = 1.0;
    if (mmode == 32) {
        mask_a = gMask.Load(int3(pxy, 0)).r;
        if (mask_a <= 0.001) discard;
    } else if (mmode == 48) {
        mask_a = 1.0 - gMask.Load(int3(pxy, 0)).r;
        if (mask_a <= 0.001) discard;
    }
    float4 s = ((pt_samp != 0) ? gTex.Sample(gSampPoint, i.uv) : SampleSprite(i.uv)) * tint;
    s.a *= mask_a;
    if (bmode == 0) return s;
    float3 b = gGrab.Load(int3(pxy, 0)).rgb;
    if (grab_src != 0) s = float4(b, 1.0) * tint;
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
)HLSL"
