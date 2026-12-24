// CameraFilterPack_Drawing_Manga3_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Drawing_Manga3_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_CameraFilterPack_Drawing_Manga3_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    T_r0.x = 2136.28125 / cb0[4].x;
    T_r0.x = T_r0.x * 1.666667;
    T_r0.yz = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r1.xy = T_r0.yz * float2(0.707106, 0.707106);
    T_r0.w = T_r0.y * 0.707106 + (-T_r1.y);
    T_r1.x = T_r1.y + T_r1.x;
    T_r1.x = T_r0.x * T_r1.x;
    T_r0.x = T_r0.x * T_r0.w;
    T_r0.x = cos(T_r0.x);
    T_r0.w = cos(T_r1.x);
    T_r0.w = T_r0.w * 0.25 + 0.5;
    T_r0.x = T_r0.x * 0.25 + T_r0.w;
    T_r1.xyzw = t0.Sample(s0, T_r0.yz);
    T_r0.xyz = (-T_r0.xxx) * float3(0.5, 0.5, 0.5) + T_r1.xyz;
    T_r0.w = cb0[4].x * 0.125 + -0.2;
    T_r0.w = saturate(T_r0.w * -3.333333);
    T_r1.z = T_r0.w * -2.0 + 3.0;
    T_r0.w = T_r0.w * T_r0.w;
    T_r1.xyz = T_r1.zzz * T_r0.www + float3(T_r1.x, T_r1.y, T_r1.y);
    T_r0.xyz = T_r0.xyz + float3(T_r1.x, T_r1.z, T_r1.z);
    T_r0.w = 0.3 < T_r1.x ? 1.0 : 0.0;
    T_o0.xyz = T_r0.www != 0 ? T_r1.xyz : T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
