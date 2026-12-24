// raw_colors_rgbclamp_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_colors_rgbclamp_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[7]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[7]; };

float4 FX_raw_colors_rgbclamp_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    T_r0.xy = v0.xy * cb0[6].xy + cb0[6].zw;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.z = max(T_r0.z, cb0[3].y);
    T_r0.xy = max(T_r0.xy, float2(cb0[2].y, cb0[2].w));
    T_o0.w = T_r0.w;
    T_r1.x = min(T_r0.x, cb0[2].z);
    T_r1.yz = min(T_r0.yz, float2(cb0[3].x, cb0[3].z));
    T_r0.xyz = max(T_r1.xyz, cb0[3].www);
    T_o0.xyz = min(T_r0.xyz, cb0[4].xxx);

    return T_o0;
}
