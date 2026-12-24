// raw_bleachbypass_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_bleachbypass_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_bleachbypass_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r1.x = dot(float3(0.25, 0.65, 0.1), T_r0.xyz);
    T_r1.y = (-T_r1.x) + 1.0;
    T_r1.y = T_r1.y + T_r1.y;
    T_r2.xyz = (-T_r0.xyz) + float3(1.0, 1.0, 1.0);
    T_r1.yzw = (-T_r1.yyy) * T_r2.xyz + float3(1.0, 1.0, 1.0);
    T_r2.xyz = T_r0.xyz * T_r1.xxx;
    T_r1.x = T_r1.x + -0.45;
    T_r1.x = saturate(T_r1.x * 10.0);
    T_r1.yzw = (-T_r2.xyz) * float3(2.0, 2.0, 2.0) + T_r1.yzw;
    T_r2.xyz = T_r2.xyz + T_r2.xyz;
    T_r1.xyz = T_r1.xxx * T_r1.yzw + T_r2.xyz;
    T_r1.w = (-cb0[2].y) * T_r0.w + 1.0;
    T_r0.xyz = T_r0.xyz * T_r1.www;
    T_r1.w = T_r0.w * cb0[2].y;
    T_o0.w = T_r0.w;
    T_o0.xyz = T_r1.www * T_r1.xyz + T_r0.xyz;

    return T_o0;
}
