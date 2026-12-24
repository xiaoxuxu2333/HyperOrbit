// CameraFilterPack_FX_Plasma_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_FX_Plasma_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_CameraFilterPack_FX_Plasma_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r0.zw = T_r0.yy * float2(0.5, 0.25);
    T_r0.zw = sin(T_r0.zz);
    T_r1.xyzw = cb0[2].xxxx * float4(0.11, 0.15, 0.11, 0.15);
    T_r1.xyzw = sin(T_r1.xyzw);
    T_r1.xyzw = T_r1.xyzw * float4(20.0, 22.0, 20.0, 22.0) + float4(1000.0, 800.0, 1000.0, 800.0);
    T_r2.xy = T_r0.xx * float2(5.0, 3.0) + T_r1.ww;
    T_r2.xy = sin(T_r2.xy);
    T_r0.zw = T_r2.xy * float2(0.01, 0.01) + T_r0.zw;
    T_r0.zw = T_r0.zw * T_r1.zw;
    T_r0.zw = sin(T_r0.zz);
    T_r2.xy = T_r1.zz * float2(0.01, 0.02);
    T_r2.xy = cos(T_r2.xy);
    T_r3.xyzw = T_r1.zzzz * float4(0.005, 0.001, 0.001, 0.005) + float4(T_r0.x, T_r0.y, T_r0.x, T_r0.y);
    T_r4.xy = sin(float2(T_r3.x, T_r3.z));
    T_r4.zw = cos(T_r3.yy);
    T_r2.xy = T_r2.xy * float2(T_r4.x, T_r4.z);
    T_r3.xyzw = t0.Sample(s0, float2(T_r4.y, T_r4.w));
    T_r2.xy = T_r2.xy * float2(5.0, 5.0);
    T_r2.xyzw = t0.Sample(s0, T_r2.xy);
    T_r0.zw = T_r0.zw * T_r2.xx;
    T_r2.y = T_r1.w * 0.04;
    T_r2.y = sin((-T_r2.y));
    T_r2.y = T_r0.x + T_r2.y;
    T_r2.z = T_r1.z * T_r3.x;
    T_r2.z = T_r2.z * 0.09;
    T_r2.y = T_r2.y * T_r2.z;
    T_r4.xyzw = T_r1.xyzw * float4(0.1, 0.05, 0.035, 0.1);
    T_r1.x = sin(T_r4.w);
    T_r5.xyzw = sin((-float4(T_r4.y, T_r4.z, T_r4.x, T_r4.x)));
    T_r1.y = T_r3.x * T_r4.x;
    T_r4.xyzw = float4(T_r0.x, T_r0.y, T_r0.x, T_r0.y) + T_r5.xyzw;
    T_r1.w = T_r4.y * 5.0;
    T_r1.w = sin(T_r1.w);
    T_r2.y = T_r2.y * T_r1.w + T_r1.x;
    T_r2.y = sin(T_r2.y);
    T_r0.w = T_r0.w * abs(T_r2.y);
    T_r2.yz = T_r0.xy + float2(-0.5, 0.5);
    T_r5.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.x = T_r1.z * T_r2.y;
    T_r0.y = T_r1.z * T_r4.z;
    T_r1.z = sin(T_r2.z);
    T_r0.x = T_r0.x * T_r1.z;
    T_r0.x = sin(T_r0.x);
    T_r0.x = abs(T_r0.x) * T_r3.x;
    T_r0.x = T_r0.x * 0.5;
    T_r0.w = T_r0.w * 0.5 + T_r0.x;
    T_r1.z = sin(T_r4.w);
    T_r1.y = T_r1.y * T_r4.x;
    T_r1.x = T_r1.y * T_r1.w + T_r1.x;
    T_r1.x = sin(T_r1.x);
    T_r0.yz = T_r0.yz * float2(T_r1.z, T_r1.x);
    T_r0.x = T_r0.z * 0.5 + T_r0.x;
    T_r0.y = T_r0.y * 0.2;
    T_r0.y = sin(T_r0.y);
    T_r0.z = abs(T_r0.y) * T_r2.x;
    T_r0.y = T_r0.y * T_r2.x;
    T_r1.y = T_r0.y * 0.1 + T_r0.x;
    T_r1.z = T_r0.z * 0.1 + T_r0.w;
    T_r1.xw = float2(0.0, 1.0);
    T_o0.xyzw = T_r5.xyzw + T_r1.xyzw;

    return T_o0;
}
