// dc_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\dc_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_dc_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    T_r0.xy = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.yzw = T_r0.xxy * float3(0.0, 8.88, 8.88) + float3(0.0, -0.5, -0.5);
    T_r0.x = T_r0.x + (-cb0[4].x);
    T_r0.x = saturate(T_r0.x * 10.0);
    T_r0.yzw = T_r0.yyz * float3(0.0, 8.39, 8.39) + float3(0.0, 0.5, 0.5);
    T_r0.y = 0.9 < T_r0.y ? 1.0 : 0.0;
    T_r0.zw = T_r0.zz < float2(0.0, 0.0) ? 1.0 : 0.0;
    T_r0.y = (T_r0.z != 0 && T_r0.y != 0) ? 1.0 : 0.0   /* 近似：位掩码→布尔 */;
    T_r0.y = (T_r0.w != 0 && T_r0.y != 0) ? 1.0 : 0.0   /* 近似：位掩码→布尔 */;
    T_r0.z = T_r0.x * -2.0 + 3.0;
    T_r0.x = T_r0.x * T_r0.x;
    T_r0.x = T_r0.x * T_r0.z;
    T_o0.xyz = T_r0.yyy != 0 ? T_r0.xxx : float3(1.0, 0.0, 0.0);
    T_o0.w = 1.0;

    return T_o0;
}
