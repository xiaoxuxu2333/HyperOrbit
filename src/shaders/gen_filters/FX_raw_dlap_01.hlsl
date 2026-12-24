// raw_dlap_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_dlap_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_dlap_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    float4 T_r6;
    float4 T_r7;
    float4 T_r8;
    T_r0.y = 0.0;
    T_r1.xy = float2(2.0, 2.0) / cb0[3].xy;
    T_r0.xz = (-T_r1.xy);
    T_r2.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r2.zw = T_r0.xy + T_r2.xy;
    T_r3.xyzw = t0.Sample(s0, T_r2.zw);
    T_r4.xy = float2(1.0, 1.0) / cb0[3].xy;
    T_r0.w = T_r4.y;
    T_r5.xyzw = float4(T_r0.x, T_r0.w, T_r0.y, T_r0.w) + float4(T_r2.x, T_r2.y, T_r2.x, T_r2.y);
    T_r6.xyzw = t0.Sample(s0, T_r5.xy);
    T_r5.xyzw = t0.Sample(s0, T_r5.zw);
    T_r3.xyzw = (-T_r3.xyzw) + (-T_r6.xyzw);
    T_r1.z = (-T_r1.x);
    T_r2.zw = float2(T_r1.z, T_r1.y) + T_r2.xy;
    T_r6.xyzw = t0.Sample(s0, T_r2.zw);
    T_r3.xyzw = T_r3.xyzw + (-T_r6.xyzw);
    T_r0.xy = (-T_r4.xy);
    T_r6.xyzw = float4(T_r0.x, T_r0.z, T_r0.x, T_r0.y) + float4(T_r2.x, T_r2.y, T_r2.x, T_r2.y);
    T_r7.xyzw = t0.Sample(s0, T_r6.xy);
    T_r6.xyzw = t0.Sample(s0, T_r6.zw);
    T_r3.xyzw = T_r3.xyzw + (-T_r7.xyzw);
    T_r3.xyzw = (-T_r6.xyzw) + T_r3.xyzw;
    T_r0.w = 0.0;
    T_r6.xyzw = float4(T_r0.x, T_r0.w, T_r0.w, T_r0.z) + float4(T_r2.x, T_r2.y, T_r2.x, T_r2.y);
    T_r0.xy = float2(T_r0.w, T_r0.y) + T_r2.xy;
    T_r7.xyzw = t0.Sample(s0, T_r0.xy);
    T_r4.z = T_r0.z;
    T_r0.xy = T_r2.xy + float2(T_r4.x, T_r4.z);
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r8.xyzw = t0.Sample(s0, T_r6.xy);
    T_r6.xyzw = t0.Sample(s0, T_r6.zw);
    T_r3.xyzw = T_r3.xyzw + (-T_r8.xyzw);
    T_r3.xyzw = (-T_r6.xyzw) + T_r3.xyzw;
    T_r3.xyzw = (-T_r7.xyzw) + T_r3.xyzw;
    T_r6.xyzw = t0.Sample(s0, T_r2.xy);
    T_r3.xyzw = T_r6.xyzw * float4(16.0, 16.0, 16.0, 16.0) + T_r3.xyzw;
    T_r3.xyzw = (-T_r5.xyzw) + T_r3.xyzw;
    T_r1.w = 0.0;
    T_r5.xyzw = float4(T_r1.w, T_r1.y, T_r1.x, T_r1.w) + float4(T_r2.x, T_r2.y, T_r2.x, T_r2.y);
    T_r6.xyzw = t0.Sample(s0, T_r5.xy);
    T_r5.xyzw = t0.Sample(s0, T_r5.zw);
    T_r3.xyzw = T_r3.xyzw + (-T_r6.xyzw);
    T_r0.xyzw = (-T_r0.xyzw) + T_r3.xyzw;
    T_r4.w = (-T_r4.y);
    T_r1.zw = T_r2.xy + float2(T_r4.x, T_r4.w);
    T_r3.xyzw = t0.Sample(s0, T_r1.zw);
    T_r0.xyzw = T_r0.xyzw + (-T_r3.xyzw);
    T_r3.z = (-T_r4.y);
    T_r4.y = 0.0;
    T_r1.zw = T_r2.xy + T_r4.xy;
    T_r4.xyzw = t0.Sample(s0, T_r1.zw);
    T_r0.xyzw = T_r0.xyzw + (-T_r4.xyzw);
    T_r1.yz = T_r1.xy * float2(1.0, -1.0) + T_r2.xy;
    T_r3.x = T_r1.x * 1.0;
    T_r1.xw = T_r2.xy + float2(T_r3.x, T_r3.z);
    T_r2.xyzw = t0.Sample(s0, float2(T_r1.x, T_r1.w));
    T_r1.xyzw = t0.Sample(s0, T_r1.yz);
    T_r0.xyzw = T_r0.xyzw + (-T_r1.xyzw);
    T_r0.xyzw = (-T_r2.xyzw) + T_r0.xyzw;
    T_r0.xyzw = (-T_r5.xyzw) + T_r0.xyzw;
    T_r1.x = T_r0.y + T_r0.x;
    T_r1.x = T_r0.z + T_r1.x;
    T_r1.x = T_r1.x < 2.4 ? 1.0 : 0.0;
    T_o0.xyzw = T_r1.xxxx != 0 ? T_r0.xyzw : float4(0.0, 0.0, 0.0, 0.0);

    return T_o0;
}
