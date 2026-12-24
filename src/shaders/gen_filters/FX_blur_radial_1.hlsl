// blur_radial_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\blur_radial_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_blur_radial_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r1.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.xy = T_r0.xy + (-cb0[2].zw);
    T_r2.xyzw = cb0[2].yyyy * float4(0.075, 0.15, 0.225, 0.3) + float4(1.0, 1.0, 1.0, 1.0);
    T_r3.xyzw = T_r0.xyxy * T_r2.xxyy + cb0[2].zwzw;
    T_r2.xyzw = T_r0.xyxy * T_r2.zzww + cb0[2].zwzw;
    T_r4.xyzw = t0.Sample(s0, T_r3.xy);
    T_r3.xyzw = t0.Sample(s0, T_r3.zw);
    T_r1.xyzw = T_r1.xyzw + T_r4.xyzw;
    T_r1.xyzw = T_r3.xyzw + T_r1.xyzw;
    T_r3.xyzw = t0.Sample(s0, T_r2.xy);
    T_r2.xyzw = t0.Sample(s0, T_r2.zw);
    T_r1.xyzw = T_r1.xyzw + T_r3.xyzw;
    T_r1.xyzw = T_r2.xyzw + T_r1.xyzw;
    T_r2.xyzw = cb0[2].yyyy * float4(0.375, 0.45, 0.525, 0.6) + float4(1.0, 1.0, 1.0, 1.0);
    T_r3.xyzw = T_r0.xyxy * T_r2.xxyy + cb0[2].zwzw;
    T_r2.xyzw = T_r0.xyxy * T_r2.zzww + cb0[2].zwzw;
    T_r4.xyzw = t0.Sample(s0, T_r3.xy);
    T_r3.xyzw = t0.Sample(s0, T_r3.zw);
    T_r1.xyzw = T_r1.xyzw + T_r4.xyzw;
    T_r1.xyzw = T_r3.xyzw + T_r1.xyzw;
    T_r3.xyzw = t0.Sample(s0, T_r2.xy);
    T_r2.xyzw = t0.Sample(s0, T_r2.zw);
    T_r1.xyzw = T_r1.xyzw + T_r3.xyzw;
    T_r1.xyzw = T_r2.xyzw + T_r1.xyzw;
    T_r2.xyzw = cb0[2].yyyy * float4(0.675, 0.75, 0.825, 0.9) + float4(1.0, 1.0, 1.0, 1.0);
    T_r3.xyzw = T_r0.xyxy * T_r2.xxyy + cb0[2].zwzw;
    T_r2.xyzw = T_r0.xyxy * T_r2.zzww + cb0[2].zwzw;
    T_r4.xyzw = t0.Sample(s0, T_r3.xy);
    T_r3.xyzw = t0.Sample(s0, T_r3.zw);
    T_r1.xyzw = T_r1.xyzw + T_r4.xyzw;
    T_r1.xyzw = T_r3.xyzw + T_r1.xyzw;
    T_r3.xyzw = t0.Sample(s0, T_r2.xy);
    T_r2.xyzw = t0.Sample(s0, T_r2.zw);
    T_r1.xyzw = T_r1.xyzw + T_r3.xyzw;
    T_r1.xyzw = T_r2.xyzw + T_r1.xyzw;
    T_r2.xyz = cb0[2].yyy * float3(0.975, 1.05, 1.125) + float3(1.0, 1.0, 1.0);
    T_r3.xyzw = T_r0.xyxy * T_r2.xxyy + cb0[2].zwzw;
    T_r0.xy = T_r0.xy * T_r2.zz + cb0[2].zw;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r2.xyzw = t0.Sample(s0, T_r3.xy);
    T_r3.xyzw = t0.Sample(s0, T_r3.zw);
    T_r1.xyzw = T_r1.xyzw + T_r2.xyzw;
    T_r1.xyzw = T_r3.xyzw + T_r1.xyzw;
    T_r0.xyzw = T_r0.xyzw + T_r1.xyzw;
    T_o0.xyzw = T_r0.xyzw * float4(0.0625, 0.0625, 0.0625, 0.0625);

    return T_o0;
}
