// raw_arcade_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_arcade_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_arcade_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r0.zw = T_r0.xy + float2(-0.5, -0.5);
    T_r0.zw = T_r0.zw * float2(2.2, 2.2);
    T_r1.x = abs(T_r0.w) * 0.2;
    T_r1.x = T_r1.x * T_r1.x + 1.0;
    T_r1.x = T_r0.z * T_r1.x;
    T_r0.z = abs(T_r1.x) * 0.25;
    T_r0.z = T_r0.z * T_r0.z + 1.0;
    T_r1.y = T_r0.z * T_r0.w;
    T_r0.zw = T_r1.xy * float2(0.5, 0.5) + float2(0.5, 0.5);
    T_r0.zw = T_r0.zw * float2(0.92, 0.92) + float2(0.04, 0.04);
    T_r0.zw = (-T_r0.xy) + T_r0.zw;
    T_r0.xy = saturate(cb0[2].yy * T_r0.zw + T_r0.xy);
    T_r0.zw = T_r0.yy * float2(21.0, 29.0);
    T_r0.zw = cb0[2].xx * float2(0.3, 0.7) + T_r0.zw;
    T_r0.zw = sin(T_r0.zz);
    T_r0.z = T_r0.w * T_r0.z;
    T_r0.w = cb0[2].x * 0.33 + 0.3;
    T_r0.w = T_r0.y * 31.0 + T_r0.w;
    T_r0.w = sin(T_r0.w);
    T_r0.z = T_r0.w * T_r0.z;
    T_r0.w = T_r0.z * 0.0017 + T_r0.x;
    T_r0.z = T_r0.z * 0.0017 + 0.025;
    T_r1.x = T_r0.z * 0.75 + T_r0.x;
    T_r1.y = T_r0.w + 0.001;
    T_r1.z = T_r0.y + 0.001;
    T_r2.xyzw = t0.Sample(s0, T_r1.yz);
    T_r0.zw = float2(T_r1.x, T_r1.z) + float2(0.001, -0.015);
    T_r1.xyzw = t0.Sample(s0, T_r0.zw);
    T_r2.xyz = T_r2.xyz + float3(0.05, 0.05, 0.05);
    T_r1.xyz = T_r1.xyz * float3(0.08, 0.05, 0.08) + T_r2.xyz;
    T_r2.xyz = T_r1.xyz * T_r1.xyz;
    T_r2.xyz = T_r2.xyz * float3(0.4, 0.4, 0.4);
    T_r1.xyz = saturate(T_r1.xyz * float3(0.6, 0.6, 0.6) + T_r2.xyz);
    T_r0.z = T_r0.x * T_r0.y;
    T_r0.z = T_r0.z * 16.0;
    T_r2.xy = (-T_r0.xy) + float2(1.0, 1.0);
    T_r0.z = T_r0.z * T_r2.x;
    T_r0.z = T_r2.y * T_r0.z;
    T_r0.z = log2(T_r0.z);
    T_r0.z = T_r0.z * 0.3;
    T_r0.z = exp2(T_r0.z);
    T_r1.xyz = T_r0.zzz * T_r1.xyz;
    T_r1.xyz = T_r1.xyz * float3(2.66, 2.94, 2.66);
    T_r0.z = T_r0.y * cb0[3].y;
    T_r2.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.xw = cb0[2].xx * float2(3.5, 110.0);
    T_r0.x = T_r0.z * 1.5 + T_r0.x;
    T_r0.xw = sin(T_r0.xx);
    T_r0.x = T_r0.x * 0.35 + 0.35;
    T_r0.x = log2(T_r0.x);
    T_r0.x = T_r0.x * 1.7;
    T_r0.x = exp2(T_r0.x);
    T_r0.x = T_r0.x * 0.7 + 0.4;
    T_r0.xyz = T_r0.xxx * T_r1.xyz;
    T_r0.w = T_r0.w * 0.01 + 1.0;
    T_r0.xyz = T_r0.xyz * T_r0.www + (-T_r2.xyz);
    T_o0.xyz = cb0[2].yyy * T_r0.xyz + T_r2.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
