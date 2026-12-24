// raw_floorsprite_ps —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_floorsprite_ps.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：SV_POSITION(xyzw) = v0, COLOR0(xyzw) = v1, TEXCOORD0(xy) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_floorsprite_ps(float4 v1, float4 v2)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    T_r0.xyzw = t0.Sample(s0, v2.xy);
    T_r1.xyz = (-T_r0.xyz) * v1.xyz + float3(1.0, 1.0, 1.0);
    T_r0.xyzw = T_r0.xyzw * v1.xyzw;
    T_r0.xyz = cb0[4].yyy * T_r1.xyz + T_r0.xyz;
    T_r0.w = T_r0.w * cb0[4].z;
    T_r1.xyz = (-T_r0.xyz) + cb0[3].xyz;
    T_r0.xyz = cb0[3].www * T_r1.xyz + T_r0.xyz;
    T_o0.xyz = T_r0.www * T_r0.xyz;
    T_o0.w = T_r0.w;

    return T_o0;
}
