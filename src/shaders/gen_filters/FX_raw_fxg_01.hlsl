// raw_fxg_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_fxg_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[4]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[4]; };

float4 FX_raw_fxg_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.zw = v0.xy * cb0[3].xy + cb0[3].zw;
    T_r1.xy = T_r0.zw * float2(60.0, 35.299999);
    T_r1.zw = round(T_r1.xy);
    T_r1.xy = frac(float2(T_r1.y, T_r1.x));
    T_r1.xy = (-cb0[2].yy) * float2(0.15, 0.15) + T_r1.xy;
    T_r0.xy = T_r1.zw * float2(0.016667, 0.028329);
    T_r2.xyzw = t0.Sample(s0, float2(T_r0.z, T_r0.y));
    T_r0.xyzw = t0.Sample(s0, float2(T_r0.x, T_r0.w));
    T_r0.x = dot(T_r0.xyz, float3(0.33, 0.33, 0.33));
    T_r0.y = dot(T_r2.xyz, float3(0.33, 0.33, 0.33));
    T_r0.z = (-cb0[2].y) * 0.3 + 1.0;
    T_r0.w = (-T_r0.z) * T_r0.y + T_r1.x;
    T_r0.y = T_r0.x + T_r0.y;
    T_r0.x = (-T_r0.z) * T_r0.x + T_r1.y;
    T_r0.y = T_r0.y * 0.5;
    T_r0.z = cb0[2].y * 0.15;
    T_r0.xw = abs(float2(T_r0.x, T_r0.w)) < T_r0.zz ? 1.0 : 0.0;
    T_r0.x = asfloat(asint(T_r0.x) | asint(T_r0.w));
    T_r0.z = T_r0.x != 0 ? 1.0 : 0.0;
    T_r0.x = asfloat(asint(T_r0.x) & asint(1.0));
    T_r0.z = T_r0.y * T_r0.z;
    T_r0.z = T_r0.z * 0.3;
    T_o0.y = T_r0.x * T_r0.y + T_r0.z;
    T_o0.xzw = float3(0.0, 0.0, 1.0);

    return T_o0;
}
