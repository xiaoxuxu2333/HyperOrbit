// raw_glitch1_p1_t —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_glitch1_p1_t.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_glitch1_p1_t(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.xy = cb0[2].xx * float2(4.0, 8.0);
    T_r0.xy = round(T_r0.xy);
    T_r0.xy = T_r0.xy * float2(37.5, 0.125);
    T_r0.zw = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r1.x = T_r0.w * 16.0;
    T_r1.x = round(T_r1.x);
    T_r0.x = T_r1.x * 0.0625 + T_r0.x;
    T_r0.y = dot(T_r0.yy, float2(12.9898, 78.233002));
    T_r0.y = sin(T_r0.y);
    T_r0.y = T_r0.y * 43758.546875;
    T_r0.y = frac(T_r0.y);
    T_r0.y = 0.99 < T_r0.y ? 1.0 : 0.0;
    T_r0.x = dot(T_r0.xx, float2(12.9898, 78.233002));
    T_r0.x = sin(T_r0.x);
    T_r0.x = T_r0.x * 43758.546875;
    T_r0.x = frac(T_r0.x);
    T_r0.x = T_r0.x * 16.0;
    T_r1.x = T_r0.x * cb0[2].x;
    T_r1.x = round(T_r1.x);
    T_r0.x = T_r1.x / T_r0.x;
    T_r0.x = T_r0.x * 5.0 + T_r0.w;
    T_r1.xy = T_r0.xx * float2(11.0, 7.0);
    T_r1.xy = round(T_r1.xy);
    T_r1.xy = T_r1.xy * float2(0.090909, 0.142857);
    T_r0.x = dot(T_r1.yy, float2(12.9898, 78.233002));
    T_r1.x = dot(T_r1.xx, float2(12.9898, 78.233002));
    T_r1.x = sin(T_r1.x);
    T_r1.x = T_r1.x * 43758.546875;
    T_r1.x = frac(T_r1.x);
    T_r0.x = sin(T_r0.x);
    T_r0.x = T_r0.x * 43758.546875;
    T_r0.x = frac(T_r0.x);
    T_r0.x = T_r0.x * 0.5;
    T_r0.x = T_r1.x * 0.5 + T_r0.x;
    T_r0.x = T_r0.x * 2.0 + -1.0;
    T_r1.x = 0.0 < T_r0.x ? 1.0 : 0.0;
    T_r1.y = T_r0.x < 0.0 ? 1.0 : 0.0;
    T_r0.x = abs(T_r0.x) + -0.6;
    T_r0.x = T_r0.x * 2.5;
    T_r0.x = max(T_r0.x, 0.0);
    T_r1.x = asfloat((-asint(T_r1.x)) + asint(T_r1.y));
    T_r1.x = (float)(asint(T_r1.x));
    T_r0.x = T_r0.x * T_r1.x;
    T_r1.x = saturate((-cb0[2].y) * T_r0.x + 0.5);
    T_r1.y = T_r0.x * cb0[2].y;
    T_r0.x = saturate(cb0[2].y * T_r0.x + -0.5);
    T_r1.z = abs(T_r1.y) * 3.0;
    T_r2.xy = T_r1.yy * float2(0.1, 0.125);
    T_r1.x = (-T_r1.z) * T_r1.x + 1.0;
    T_r2.z = 0.0;
    T_r3.xy = saturate(T_r0.zw + float2(T_r2.x, T_r2.z));
    T_r0.z = (-T_r3.y) + 1.0;
    T_r3.z = T_r0.y != 0 ? T_r0.z : T_r3.y;
    T_r3.xyzw = t0.Sample(s0, float2(T_r3.x, T_r3.z));
    T_r0.y = dot(T_r3.xyz, float3(-0.14713, -0.28886, 0.436));
    T_r1.x = T_r0.y / T_r1.x;
    T_r0.y = dot(T_r3.xyz, float3(0.615, -0.51499, -0.10001));
    T_r1.y = T_r2.y * T_r0.x + T_r0.y;
    T_r0.x = dot(float2(-0.39465, -0.5806), T_r1.xy);
    T_r0.y = dot(T_r3.xyz, float3(0.299, 0.587, 0.114));
    T_o0.w = T_r3.w;
    T_o0.y = T_r0.x + T_r0.y;
    T_o0.xz = float2(T_r1.y, T_r1.x) * float2(1.13983, 2.03211) + T_r0.yy;

    return T_o0;
}
