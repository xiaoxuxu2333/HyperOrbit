// 自动生成，请勿手改。源 = src/shaders/hold.hlsl，生成器 = scripts/embed_shaders.py
// build.ps1 在编译前自动同步；改动 HLSL 只改 .hlsl，不要改本文件。
R"HLSL(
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
)HLSL"
