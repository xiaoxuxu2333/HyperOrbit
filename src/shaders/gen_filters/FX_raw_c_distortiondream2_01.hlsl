// raw_c_distortiondream2_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_c_distortiondream2_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_c_distortiondream2_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r0.zw = T_r0.xy * cb0[2].yy;
    T_r0.zw = cb0[2].zz * cb0[2].xx + T_r0.zw;
    T_r0.w = cos(T_r0.w);
    T_r0.z = sin(T_r0.z);
    T_r0.z = T_r0.z * 0.5 + 1.0;
    T_r0.w = T_r0.w * 0.5 + 1.0;
    T_r1.x = sin(T_r0.w);
    T_r1.x = T_r0.z + T_r1.x;
    T_r0.z = cos(T_r0.z);
    T_r1.y = T_r0.z + T_r0.w;
    T_r0.xy = T_r1.xy * float2(0.02, 0.02) + T_r0.xy;
    T_r0.xy = T_r0.xy * float2(0.9, 0.9);
    T_o0.xyzw = t0.Sample(s0, T_r0.xy);

    return T_o0;
}
