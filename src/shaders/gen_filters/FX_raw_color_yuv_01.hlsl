// raw_color_yuv_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_color_yuv_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[4]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[4]; };

float4 FX_raw_color_yuv_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    T_r0.xy = v0.xy * cb0[3].xy + cb0[3].zw;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r1.x = T_r0.y * 0.289;
    T_r1.x = T_r0.x * -0.147 + (-T_r1.x);
    T_r1.x = T_r0.z * 0.436 + T_r1.x;
    T_r1.y = dot(T_r0.xyz, float3(0.299, 0.587, 0.114));
    T_r1.xy = T_r1.xy + float2(cb0[2].y, cb0[2].x);
    T_r1.z = (-T_r1.x) * 0.395 + T_r1.y;
    T_o0.z = T_r1.x * 2.032 + T_r1.y;
    T_r0.y = T_r0.y * 0.515;
    T_r0.x = T_r0.x * 0.615 + (-T_r0.y);
    T_r0.x = (-T_r0.z) * 0.1 + T_r0.x;
    T_o0.w = T_r0.w;
    T_r0.x = T_r0.x + cb0[2].z;
    T_o0.y = (-T_r0.x) * 0.581 + T_r1.z;
    T_o0.x = T_r0.x * 1.14 + T_r1.y;

    return T_o0;
}
