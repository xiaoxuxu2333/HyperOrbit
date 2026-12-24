// raw_arto2_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_arto2_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_raw_arto2_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.x = cb0[2].x * 12.0;
    T_r0.x = round(T_r0.x);
    T_r1.xyzw = T_r0.xxxx * float4(7.2341, 1.0, 5.0, 1.0);
    T_r0.y = dot(T_r1.xy, float2(127.099998, 311.700012));
    T_r0.z = dot(T_r1.zw, float2(127.099998, 311.700012));
    T_r0.yz = sin(T_r0.yy);
    T_r0.yz = T_r0.yz * float2(43758.546875, 43758.546875);
    T_r0.yz = frac(T_r0.yz);
    T_r0.y = log2(T_r0.y);
    T_r0.y = T_r0.y * 17.0;
    T_r0.y = exp2(T_r0.y);
    T_r0.y = T_r0.y + T_r0.y;
    T_r1.xy = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r2.xyzw = float4(T_r1.x, T_r1.y, T_r1.x, T_r1.y) * float4(24.0, 9.0, 8.0, 4.0);
    T_r2.xyzw = round(T_r2.xyzw);
    T_r2.xyzw = T_r0.xxxx * T_r2.xyzw;
    T_r0.w = dot(T_r2.xy, float2(127.099998, 311.700012));
    T_r1.z = dot(T_r2.zw, float2(127.099998, 311.700012));
    T_r1.z = sin(T_r1.z);
    T_r1.z = T_r1.z * 43758.546875;
    T_r1.z = frac(T_r1.z);
    T_r0.w = sin(T_r0.w);
    T_r0.w = T_r0.w * 43758.546875;
    T_r0.w = frac(T_r0.w);
    T_r0.w = T_r0.w * T_r0.w;
    T_r0.w = T_r0.w * T_r0.w;
    T_r0.w = T_r0.w * T_r0.w;
    T_r0.w = T_r0.w * cb0[2].z;
    T_r1.w = T_r1.z * T_r1.z;
    T_r1.z = T_r1.w * T_r1.z;
    T_r0.y = T_r0.w * T_r1.z + (-T_r0.y);
    T_r1.zw = T_r0.xx * float2(31.0, 1.0);
    T_r0.xw = T_r0.xx * T_r1.xy;
    T_r0.x = dot(float2(T_r0.x, T_r0.w), float2(127.099998, 311.700012));
    T_r0.x = sin(T_r0.x);
    T_r0.xy = T_r0.xy * float2(43758.546875, 0.05);
    T_r2.x = frac(T_r0.x);
    T_r0.x = dot(T_r1.zw, float2(127.099998, 311.700012));
    T_r0.x = sin(T_r0.x);
    T_r0.x = T_r0.x * 43758.546875;
    T_r0.x = frac(T_r0.x);
    T_r3.xz = float2(T_r0.z, T_r0.x) * T_r0.yy;
    T_r3.yw = float2(0.0, 0.0);
    T_r0.xy = T_r1.xy + (-T_r3.zw);
    T_r0.zw = T_r1.xy + T_r3.xy;
    T_r1.xyzw = t0.Sample(s0, T_r1.xy);
    T_r3.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r3.z = T_r0.z;
    T_r2.y = (-T_r2.x) * cb0[2].y + 1.0;
    T_r2.z = T_r2.x * 0.5 + 0.5;
    T_r0.xyz = T_r2.xyz * cb0[2].www + float3(-2.0, -2.0, -2.0);
    T_r3.x = T_r1.x;
    T_r0.xyz = T_r0.xyz * float3(0.08, 0.08, 0.08) + T_r3.xyz;
    T_r0.w = 0.2;
    T_r0.xyzw = (-T_r1.xyzw) + T_r0.xyzw;
    T_o0.xyzw = cb0[3].xxxx * T_r0.xyzw + T_r1.xyzw;

    return T_o0;
}
