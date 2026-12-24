// raw_fly_vision_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_fly_vision_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s1, t1/s0
Texture2D t0 : register(t0);
Texture2D t1 : register(t1);
SamplerState s0 : register(s0);
SamplerState s1 : register(s1);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_fly_vision_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r0.zw = T_r0.xy + float2(-0.5, -0.5);
    T_r0.zw = T_r0.zw / cb0[2].yy;
    T_r1.xyzw = t0.Sample(s1, T_r0.zw);
    T_r0.zw = float2(T_r1.y, T_r1.x) * float2(-1.0, 1.0) + float2(1.0, 0.0);
    T_r1.xyzw = t0.Sample(s1, T_r0.xy);
    T_r1.x = (-T_r1.z) + 1.0;
    T_r1.x = cb0[2].w * T_r1.x + T_r1.z;
    T_r0.zw = T_r0.zw * T_r1.xx + (-T_r0.xy);
    T_r0.xy = cb0[2].zz * T_r0.zw + T_r0.xy;
    T_o0.xyzw = t1.Sample(s0, T_r0.xy);

    return T_o0;
}
