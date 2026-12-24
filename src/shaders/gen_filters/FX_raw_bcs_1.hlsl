// raw_bcs_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_bcs_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_raw_bcs_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    T_r0.xy = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r1.xyz = T_r0.xyz * cb0[4].xxx;
    T_r0.w = dot(T_r1.xyz, float3(0.2125, 0.7154, 0.0721));
    T_r0.xyz = T_r0.xyz * cb0[4].xxx + (-T_r0.www);
    T_r0.xyz = cb0[4].yyy * T_r0.xyz + T_r0.www;
    T_r0.xyz = T_r0.xyz + float3(-0.5, -0.5, -0.5);
    T_o0.xyz = cb0[4].zzz * T_r0.xyz + float3(0.5, 0.5, 0.5);
    T_o0.w = 1.0;

    return T_o0;
}
