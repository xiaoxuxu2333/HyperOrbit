// raw_blur_gaussianblur_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_blur_gaussianblur_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_blur_gaussianblur_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.xy = v0.xy * cb0[3].xy;
    T_r0.xy = T_r0.xy / cb0[3].xy;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r1.xy = cb0[2].yy * cb0[4].xy;
    T_r1.zw = v0.xy * cb0[3].xy + (-T_r1.xy);
    T_r1.zw = T_r1.zw / cb0[3].xy;
    T_r2.xyzw = t0.Sample(s0, T_r1.zw);
    T_r1.zw = T_r1.xy + T_r1.xy;
    T_r1.xy = v0.xy * cb0[3].xy + T_r1.xy;
    T_r1.xy = T_r1.xy / cb0[3].xy;
    T_r3.xyzw = t0.Sample(s0, T_r1.xy);
    T_r1.xy = v0.xy * cb0[3].xy + (-T_r1.zw);
    T_r1.zw = v0.xy * cb0[3].xy + T_r1.zw;
    T_r1.xyzw = T_r1.xyzw / float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y);
    T_r4.xyzw = t0.Sample(s0, T_r1.zw);
    T_r1.xyzw = t0.Sample(s0, T_r1.xy);
    T_r1.xyz = T_r2.xyz + T_r1.xyz;
    T_r0.xyz = T_r0.xyz + T_r1.xyz;
    T_r0.xyz = T_r3.xyz + T_r0.xyz;
    T_r0.xyz = T_r4.xyz + T_r0.xyz;
    T_o0.xyz = T_r0.xyz * float3(0.2, 0.2, 0.2);
    T_o0.w = 1.0;

    return T_o0;
}
