// raw_esob_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_esob_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_esob_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    T_r0.xy = float2(1.0, 1.0) / cb0[3].xy;
    T_r0.z = (-T_r0.x);
    T_r1.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r2.xyzw = float4(T_r0.z, T_r0.y, T_r0.x, T_r0.y) + float4(T_r1.x, T_r1.y, T_r1.x, T_r1.y);
    T_r3.xyzw = t0.Sample(s0, T_r2.xy);
    T_r2.xyzw = t0.Sample(s0, T_r2.zw);
    T_r0.z = dot(T_r2.xyz, T_r2.xyz);
    T_r1.z = dot(T_r3.xyz, T_r3.xyz);
    T_r1.z = sqrt(T_r1.z);
    T_r0.w = 0.0;
    T_r2.xyzw = float4(T_r0.w, T_r0.y, T_r0.x, T_r0.w) + float4(T_r1.x, T_r1.y, T_r1.x, T_r1.y);
    T_r3.xyzw = float4(T_r0.w, T_r0.y, T_r0.x, T_r0.y) * float4(1.0, -1.0, 1.0, -1.0) + float4(T_r1.x, T_r1.y, T_r1.x, T_r1.y);
    T_r4.xyz = (-float3(T_r0.x, T_r0.y, T_r0.x));
    T_r5.xyzw = t0.Sample(s0, T_r2.xy);
    T_r2.xyzw = t0.Sample(s0, T_r2.zw);
    T_r0.x = dot(T_r2.xyz, T_r2.xyz);
    T_r0.y = dot(T_r5.xyz, T_r5.xyz);
    T_r0.xyz = sqrt(T_r0.xyz);
    T_r0.y = (-T_r0.y) * 2.0 + (-T_r1.z);
    T_r0.y = (-T_r0.z) + T_r0.y;
    T_r4.w = 0.0;
    T_r2.xyzw = float4(T_r1.x, T_r1.y, T_r1.x, T_r1.y) + float4(T_r4.z, T_r4.w, T_r4.x, T_r4.y);
    T_r4.xyzw = t0.Sample(s0, T_r2.zw);
    T_r2.xyzw = t0.Sample(s0, T_r2.xy);
    T_r0.w = dot(T_r2.xyz, T_r2.xyz);
    T_r0.w = sqrt(T_r0.w);
    T_r0.w = T_r0.w * 2.0 + T_r1.z;
    T_r1.x = dot(T_r4.xyz, T_r4.xyz);
    T_r1.x = sqrt(T_r1.x);
    T_r0.yw = float2(T_r0.y, T_r0.w) + T_r1.xx;
    T_r0.z = (-T_r0.z) + T_r0.w;
    T_r0.x = (-T_r0.x) * 2.0 + T_r0.z;
    T_r1.xyzw = t0.Sample(s0, T_r3.xy);
    T_r2.xyzw = t0.Sample(s0, T_r3.zw);
    T_r0.z = dot(T_r2.xyz, T_r2.xyz);
    T_r0.w = dot(T_r1.xyz, T_r1.xyz);
    T_r0.zw = sqrt(T_r0.zw);
    T_r0.y = T_r0.w * 2.0 + T_r0.y;
    T_r0.y = T_r0.z + T_r0.y;
    T_r0.x = (-T_r0.z) + T_r0.x;
    T_r0.y = T_r0.y * T_r0.y;
    T_r0.x = T_r0.x * T_r0.x + T_r0.y;
    T_o0.xyz = sqrt(T_r0.xxx);
    T_o0.w = 1.0;

    return T_o0;
}
