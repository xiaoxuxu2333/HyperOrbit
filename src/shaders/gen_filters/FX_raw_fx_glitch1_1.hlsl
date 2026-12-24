// raw_fx_glitch1_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_fx_glitch1_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[3]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[3]; };

float4 FX_raw_fx_glitch1_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.x = cb0[2].x * 4.0;
    T_r0.x = round(T_r0.x);
    T_r0.x = T_r0.x * 37.5;
    T_r0.y = v0.y * 16.0;
    T_r0.y = round(T_r0.y);
    T_r0.x = T_r0.y * 0.0625 + T_r0.x;
    T_r0.x = dot(T_r0.xx, float2(12.9898, 78.233002));
    T_r0.x = sin(T_r0.x);
    T_r0.x = T_r0.x * 43758.546875;
    T_r0.x = frac(T_r0.x);
    T_r0.x = T_r0.x * 16.0;
    T_r0.y = T_r0.x * cb0[2].x;
    T_r0.y = round(T_r0.y);
    T_r0.x = T_r0.y / T_r0.x;
    T_r0.x = T_r0.x * 5.0 + v0.y;
    T_r0.xy = T_r0.xx * float2(11.0, 7.0);
    T_r0.xy = round(T_r0.xy);
    T_r0.xy = T_r0.xy * float2(0.090909, 0.142857);
    T_r0.y = dot(T_r0.yy, float2(12.9898, 78.233002));
    T_r0.x = dot(T_r0.xx, float2(12.9898, 78.233002));
    T_r0.xy = sin(T_r0.xy);
    T_r0.xy = T_r0.xy * float2(43758.546875, 43758.546875);
    T_r0.xy = frac(T_r0.xy);
    T_r0.y = T_r0.y * 0.5;
    T_r0.x = T_r0.x * 0.5 + T_r0.y;
    T_r0.x = T_r0.x * 2.0 + -1.0;
    T_r0.y = 0.0 < T_r0.x ? 1.0 : 0.0;
    T_r0.z = T_r0.x < 0.0 ? 1.0 : 0.0;
    T_r0.x = abs(T_r0.x) + -0.6;
    T_r0.x = T_r0.x * 2.5;
    T_r0.x = max(T_r0.x, 0.0);
    T_r0.y = asfloat((-asint(T_r0.y)) + asint(T_r0.z));
    T_r0.y = (float)(asint(T_r0.y));
    T_r0.z = saturate((-T_r0.y) * T_r0.x + 0.5);
    T_r0.w = T_r0.x * T_r0.y;
    T_r0.x = saturate(T_r0.y * T_r0.x + -0.5);
    T_r0.y = abs(T_r0.w) * 3.0;
    T_r1.xy = T_r0.ww * float2(0.1, 0.125);
    T_r0.y = (-T_r0.y) * T_r0.z + 1.0;
    T_r1.z = 0.0;
    T_r0.zw = saturate(float2(T_r1.x, T_r1.z) + v0.xy);
    T_r2.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.z = dot(T_r2.xyz, float3(-0.14713, -0.28886, 0.436));
    T_r3.x = T_r0.z / T_r0.y;
    T_r0.y = dot(T_r2.xyz, float3(0.615, -0.51499, -0.10001));
    T_r3.y = T_r1.y * T_r0.x + T_r0.y;
    T_r0.x = dot(float2(-0.39465, -0.5806), T_r3.xy);
    T_r0.y = dot(T_r2.xyz, float3(0.299, 0.587, 0.114));
    T_o0.w = T_r2.w;
    T_o0.y = T_r0.x + T_r0.y;
    T_o0.xz = float2(T_r3.y, T_r3.x) * float2(1.13983, 2.03211) + T_r0.yy;

    return T_o0;
}
