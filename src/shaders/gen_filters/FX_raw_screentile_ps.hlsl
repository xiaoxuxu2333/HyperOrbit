// raw_screentile_ps —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_screentile_ps.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[3]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[3]; };

float4 FX_raw_screentile_ps(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    T_r0.xy = v0.xy * cb0[2].xy;
    T_r0.zw = (-T_r0.xy) >= T_r0.xy ? 1.0 : 0.0;
    T_r0.zw = T_r0.zw != 0 ? float2(-1.0, -1.0) : float2(1.0, 1.0);
    T_r1.xy = T_r0.zw * (-T_r0.xy);
    T_r1.xy = frac(T_r1.xy);
    T_r0.zw = (-T_r0.zw) * T_r1.xy + float2(1.0, 1.0);
    T_r1.xy = T_r0.xy < float2(0.0, 0.0) ? 1.0 : 0.0;
    T_r0.xy = T_r1.xy != 0 ? T_r0.xy : T_r0.zw;
    T_r0.zw = T_r0.xy >= (-T_r0.xy) ? 1.0 : 0.0;
    T_r0.zw = T_r0.zw != 0 ? float2(-1.0, -1.0) : float2(1.0, 1.0);
    T_r0.xy = T_r0.zw * T_r0.xy;
    T_r0.xy = frac(T_r0.xy);
    T_r0.xy = T_r0.xy * T_r0.zw;
    T_o0.xyzw = t0.Sample(s0, T_r0.xy);

    return T_o0;
}
