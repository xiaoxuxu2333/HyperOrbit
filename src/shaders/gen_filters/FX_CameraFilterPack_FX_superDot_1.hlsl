// CameraFilterPack_FX_superDot_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_FX_superDot_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_CameraFilterPack_FX_superDot_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r0.zw = T_r0.xy * cb0[3].xy;
    T_r0.zw = T_r0.zw * float2(0.125, 0.125);
    T_r0.zw = round(T_r0.zw);
    T_r0.zw = T_r0.zw * float2(8.0, 8.0);
    T_r0.xy = T_r0.xy * cb0[3].xy + (-T_r0.zw);
    T_r0.zw = T_r0.zw / cb0[3].xy;
    T_r1.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.zw = T_r0.xy * float2(0.125, 0.125);
    T_r0.xy = T_r0.xy * T_r0.zw;
    T_r2.xy = T_r0.zw * T_r0.xy;
    T_r0.zw = T_r0.zw * T_r0.zw;
    T_r2.xy = T_r2.xy * float2(0.0625, 0.0625);
    T_r2.zw = T_r0.xy * float2(0.03125, 0.03125);
    T_r0.zw = T_r0.zw * T_r2.zw + (-T_r2.xy);
    T_r0.xy = T_r0.xy * float2(0.03125, 0.03125) + T_r0.zw;
    T_r0.xy = T_r0.xy * float2(32.0, 32.0) + float2(0.5, 0.5);
    T_r1.xyzw = T_r0.xxxx * T_r1.xyzw;
    T_o0.xyzw = T_r0.yyyy * T_r1.xyzw;

    return T_o0;
}
