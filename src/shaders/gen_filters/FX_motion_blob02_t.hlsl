// motion_blob02_t —— tools\asm2hlsl.py 从 temp\evidence\shaders\motion_blob02_t.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：SV_POSITION(xyzw) = v0, TEXCOORD0(xy) = v1
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[19]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[19]; };

float4 FX_motion_blob02_t(float4 v1)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    T_r0.xyzw = t0.Sample(s0, v1.xy);
    T_r1.y = abs(T_r0.y);
    T_r1.xzw = float3(T_r0.x, T_r0.x, T_r0.y) * float3(1.0, -1.0, -1.0);
    T_o0.xyzw = saturate(T_r1.xyzw * cb0[18].zzzz);

    return T_o0;
}
