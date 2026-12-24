// raw_extra_rotation_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_extra_rotation_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[3]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[3]; };

float4 FX_raw_extra_rotation_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.x = cb0[2].y * 0.017444;
    T_r0.x = sin(T_r0.x);
    T_r1.x = cos(T_r0.x);
    T_r2.z = T_r0.x;
    T_r0.yz = v0.xy + (-cb0[2].zw);
    T_r2.y = T_r1.x;
    T_r2.x = (-T_r0.x);
    T_r1.y = dot(T_r0.yz, T_r2.xy);
    T_r1.x = dot(T_r0.yz, T_r2.yz);
    T_r0.xy = T_r1.xy + float2(0.5, 0.5);
    T_o0.xyzw = t0.Sample(s0, T_r0.xy);

    return T_o0;
}
