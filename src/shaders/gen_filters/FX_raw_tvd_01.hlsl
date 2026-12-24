// raw_tvd_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_tvd_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[4]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[4]; };

float4 FX_raw_tvd_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.x = cb0[2].x;
    T_r1.zw = v0.xy * cb0[3].xy + cb0[3].zw;
    T_r2.xyz = T_r1.www * float3(80.0, 25.0, 800.0);
    T_r0.y = T_r2.y;
    T_r0.x = dot(T_r0.xy, float2(12.9898, 78.233002));
    T_r0.x = sin(T_r0.x);
    T_r0.x = T_r0.x * 43758.546875;
    T_r0.x = frac(T_r0.x);
    T_r0.yz = T_r2.xy * cb0[2].xx;
    T_r0.yz = T_r0.yz * float2(0.028571, 0.028571);
    T_r0.yz = sin(T_r0.yy);
    T_r0.x = T_r0.x * T_r0.z;
    T_r0.x = T_r0.x * cb0[2].y;
    T_r2.w = cb0[2].x * 15.0;
    T_r0.z = dot(float2(T_r2.w, T_r2.x), float2(12.9898, 78.233002));
    T_r0.w = sin(T_r2.z);
    T_r0.z = sin(T_r0.z);
    T_r0.xz = float2(T_r0.x, T_r0.z) * float2(0.004, 43758.546875);
    T_r0.z = frac(T_r0.z);
    T_r0.y = T_r0.z * T_r0.y;
    T_r0.y = T_r0.y * cb0[2].y;
    T_r0.x = T_r0.y * 0.003 + T_r0.x;
    T_r1.x = T_r0.x + T_r1.z;
    T_r0.x = T_r1.x + cb0[2].z;
    T_r0.y = T_r1.w;
    T_r2.xyzw = t0.Sample(s0, T_r0.xy);
    T_r1.y = T_r1.x + (-cb0[2].z);
    T_r3.xyzw = t0.Sample(s0, float2(T_r1.x, T_r1.w));
    T_r1.xyzw = t0.Sample(s0, float2(T_r1.y, T_r1.w));
    T_r2.x = T_r1.x;
    T_r2.y = T_r3.y;
    T_o0.xyz = (-T_r0.www) * float3(0.04, 0.04, 0.04) + T_r2.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
