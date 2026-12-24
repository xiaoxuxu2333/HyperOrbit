// raw_glowplain_03 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_glowplain_03.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[3], float4 cb1[7]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[3]; };
cbuffer CB1 : register(b1) { float4 cb1[7]; };

float4 FX_raw_glowplain_03(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xyzw = t0.Sample(s0, v0.xy);
    T_r1.x = cb0[2].y / cb1[6].y;
    T_r1.y = 0.0;
    T_r1.zw = (-T_r1.xy) + v0.xy;
    T_r1.xy = T_r1.xy + v0.xy;
    T_r2.xyzw = t0.Sample(s0, T_r1.xy);
    T_r1.xyzw = t0.Sample(s0, T_r1.zw);
    T_r0.xyz = T_r0.xyz + T_r1.xyz;
    T_r0.xyz = T_r2.xyz + T_r0.xyz;
    T_o0.xyz = T_r0.xyz * float3(0.333333, 0.333333, 0.333333);
    T_o0.w = 1.0;

    return T_o0;
}
