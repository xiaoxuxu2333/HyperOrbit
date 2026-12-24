// raw_c_tvvintage_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_c_tvvintage_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[4]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[4]; };

float4 FX_raw_c_tvvintage_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.xy = v0.xy * cb0[3].xy + cb0[3].zw;
    T_r0.xy = T_r0.xy + float2(-0.5, -0.5);
    T_r1.xyz = cb0[2].xxx * float3(0.1, 10.0, 110.0);
    T_r0.zw = sin(T_r1.xx);
    T_r0.zw = T_r0.zw * float2(0.1, 0.01) + float2(0.9, 0.99);
    T_r2.zw = T_r0.xy * T_r0.zz + float2(0.5, 0.5);
    T_r2.y = cb0[2].y * 0.003 + T_r2.z;
    T_r3.xyzw = t0.Sample(s0, float2(T_r2.y, T_r2.w));
    T_r2.x = (-cb0[2].y) * 0.003 + T_r2.z;
    T_r4.xyzw = t0.Sample(s0, float2(T_r2.x, T_r2.w));
    T_r3.z = T_r4.z;
    T_r4.xyzw = t0.Sample(s0, T_r2.zw);
    T_r3.y = T_r4.y;
    T_r0.xyz = T_r3.xyz * float3(0.5, 0.5, 0.5);
    T_r1.xzw = T_r3.xyz * T_r0.xyz;
    T_r0.xyz = saturate(float3(T_r1.x, T_r1.z, T_r1.w) * float3(1.2, 1.2, 1.2) + T_r0.xyz);
    T_r1.x = T_r2.z * T_r2.w;
    T_r1.x = T_r1.x * 8.0;
    T_r1.zw = (-T_r2.zw) + float2(1.0, 1.0);
    T_r1.y = T_r2.w * 1000.0 + T_r1.y;
    T_r1.y = sin(T_r1.y);
    T_r1.y = T_r1.y * 0.1 + 0.9;
    T_r1.x = T_r1.z * T_r1.x;
    T_r1.x = T_r1.x * T_r1.w + 0.5;
    T_r0.xyz = T_r0.xyz * T_r1.xxx;
    T_r0.xyz = T_r0.xyz * float3(0.95, 1.05, 0.95);
    T_r0.xyz = T_r1.yyy * T_r0.xyz;
    T_o0.xyz = T_r0.www * T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
