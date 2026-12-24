// raw_egold_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_egold_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_egold_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xyzw = float4(v0.x, v0.y, v0.x, v0.y) * float4(cb0[4].x, cb0[4].y, cb0[4].x, cb0[4].y) + float4(cb0[4].z, cb0[4].w, cb0[4].z, cb0[4].w);
    T_r1.xyzw = float4(1.0, 1.0, 1.0, 1.0) / float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y);
    T_r2.xyzw = float4(T_r1.z, T_r1.w, T_r1.z, T_r1.w) * float4(-1.5, -1.5, 1.5, -1.5) + float4(T_r0.z, T_r0.w, T_r0.z, T_r0.w);
    T_r0.xyzw = T_r1.xyzw * float4(-1.5, 1.5, 1.5, 1.5) + T_r0.xyzw;
    T_r1.xyzw = t0.Sample(s0, T_r2.xy);
    T_r2.xyzw = t0.Sample(s0, T_r2.zw);
    T_r1.w = dot(T_r2.xyz, float3(0.333333, 0.333333, 0.333333));
    T_r1.x = dot(T_r1.xyz, float3(0.333333, 0.333333, 0.333333));
    T_r2.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.x = dot(T_r0.xyz, float3(0.333333, 0.333333, 0.333333));
    T_r0.y = dot(T_r2.xyz, float3(0.333333, 0.333333, 0.333333));
    T_r0.xy = (-T_r0.xy) + float2(T_r1.w, T_r1.x);
    T_r0.x = max(abs(T_r0.x), abs(T_r0.y));
    T_r0.x = rsqrt(T_r0.x);
    T_r0.x = 1.0 / T_r0.x;
    T_o0.xyz = T_r0.xxx * float3(4.5, 1.8, -1.5) + float3(0.1, 0.18, 0.3);
    T_o0.w = 1.0;

    return T_o0;
}
