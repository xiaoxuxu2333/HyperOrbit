// raw_gfire_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_gfire_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_gfire_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.w = dot(T_r0.xyz, float3(0.2126, 0.7152, 0.0722));
    T_r1.x = T_r0.w * -2.0 + 1.0;
    T_r0.w = cb0[2].y * T_r1.x + T_r0.w;
    T_r1.x = T_r0.w + -0.35;
    T_r0.w = T_r0.w * 1.02;
    T_r0.w = min(T_r0.w, 1.0);
    T_r0.w = log2(T_r0.w);
    T_r1.yzw = T_r0.www * float3(1.7, 25.0, 100.0);
    T_r1.yzw = exp2(T_r1.yzw);
    T_r0.w = abs(T_r1.x) + 1.0;
    T_r0.w = max(T_r0.w, 0.0);
    T_r1.x = T_r0.w * T_r0.w;
    T_r1.x = T_r1.x * T_r1.x;
    T_r0.w = T_r0.w * T_r1.x;
    T_r0.w = T_r0.w * 0.06;
    T_r1.xyz = max(T_r0.www, T_r1.yzw);
    T_r1.xyz = (-T_r0.xyz) + T_r1.xyz;
    T_o0.xyz = cb0[2].zzz * T_r1.xyz + T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
