// CameraFilterPack_TV_50_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_TV_50_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_CameraFilterPack_TV_50_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.x = cb0[2].x * 0.33 + 0.3;
    T_r0.yz = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r1.xy = T_r0.yz + float2(-0.5, -0.5);
    T_r1.xy = T_r1.xy * float2(2.2, 2.2);
    T_r0.w = abs(T_r1.y) * 0.2;
    T_r0.w = T_r0.w * T_r0.w + 1.0;
    T_r2.x = T_r0.w * T_r1.x;
    T_r0.w = abs(T_r2.x) * 0.25;
    T_r0.w = T_r0.w * T_r0.w + 1.0;
    T_r2.y = T_r0.w * T_r1.y;
    T_r1.xy = T_r2.xy * float2(0.5, 0.5) + float2(0.5, 0.5);
    T_r1.xy = saturate(T_r1.xy * float2(0.92, 0.92) + float2(0.04, 0.04));
    T_r0.x = T_r1.y * 31.0 + T_r0.x;
    T_r0.x = sin(T_r0.x);
    T_r2.xyz = float3(T_r1.y, T_r1.y, T_r1.x) * float3(21.0, 29.0, 250.0);
    T_r1.zw = cb0[2].xx * float2(0.3, 0.7) + T_r2.xy;
    T_r2.x = round(T_r2.z);
    T_r1.zw = sin(T_r1.zz);
    T_r0.w = T_r1.w * T_r1.z;
    T_r0.x = T_r0.x * T_r0.w;
    T_r0.w = T_r0.x * 0.0017 + T_r1.x;
    T_r0.x = T_r0.x * 0.0017 + 0.025;
    T_r3.x = T_r0.x * 0.75 + T_r1.x;
    T_r3.y = T_r0.w + 0.001;
    T_r3.z = T_r1.y + 0.001;
    T_r0.xw = (-T_r0.yz) + T_r3.yz;
    T_r1.zw = float2(T_r3.x, T_r3.z) + float2(0.001, -0.015);
    T_r3.xyzw = t0.Sample(s0, T_r1.zw);
    T_r0.xy = cb0[2].zz * float2(T_r0.x, T_r0.w) + T_r0.yz;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r4.xyz = T_r0.xyz + float3(0.05, 0.05, 0.05);
    T_r3.xyz = T_r3.xyz * float3(0.08, 0.05, 0.08) + T_r4.xyz;
    T_r4.xyz = T_r3.xyz * T_r3.xyz;
    T_r4.xyz = T_r4.xyz * float3(0.4, 0.4, 0.4);
    T_r3.xyz = saturate(T_r3.xyz * float3(0.6, 0.6, 0.6) + T_r4.xyz);
    T_r0.w = T_r1.x * T_r1.y;
    T_r0.w = T_r0.w * 16.0;
    T_r1.xz = (-T_r1.xy) + float2(1.0, 1.0);
    T_r0.w = T_r0.w * T_r1.x;
    T_r0.w = T_r1.z * T_r0.w;
    T_r0.w = log2(T_r0.w);
    T_r0.w = T_r0.w * 0.3;
    T_r0.w = exp2(T_r0.w);
    T_r1.xzw = T_r0.www * T_r3.xyz;
    T_r1.xzw = float3(T_r1.x, T_r1.z, T_r1.w) * float3(3.66, 2.94, 2.66);
    T_r0.w = T_r1.y * cb0[3].y;
    T_r2.z = cb0[2].x * 3.5;
    T_r0.w = T_r0.w * 1.5 + T_r2.z;
    T_r0.w = sin(T_r0.w);
    T_r0.w = T_r0.w * 0.35 + 0.35;
    T_r0.w = log2(T_r0.w);
    T_r0.w = T_r0.w * 1.7;
    T_r0.w = exp2(T_r0.w);
    T_r0.w = T_r0.w * 0.7 + 0.4;
    T_r1.xzw = T_r0.www * float3(T_r1.x, T_r1.z, T_r1.w);
    T_r0.w = dot(float3(T_r1.x, T_r1.z, T_r1.w), float3(0.222, 0.707, 0.071));
    T_r1.x = T_r1.y * 250.0;
    T_r2.y = round(T_r1.x);
    T_r1.xz = T_r2.xy * cb0[2].xx;
    T_r1.xz = float2(T_r1.x, T_r1.z) * float2(0.001, 0.001);
    T_r1.x = dot(float2(T_r1.x, T_r1.z), float2(12.9898, 78.233002));
    T_r1.x = sin(T_r1.x);
    T_r1.x = T_r1.x * 43758.546875;
    T_r1.x = frac(T_r1.x);
    T_r1.x = T_r1.x + 0.25;
    T_r1.zw = cb0[2].xx * float2(2.6, 110.0);
    T_r1.y = T_r1.y * 6.0 + T_r1.z;
    T_r1.yz = sin(T_r1.yy);
    T_r1.z = T_r1.z * 0.01 + 1.0;
    T_r1.y = T_r1.y + 1.95;
    T_r1.y = round(T_r1.y);
    T_r1.xy = min(T_r1.xy, float2(1.0, 1.1));
    T_r1.x = T_r1.x * T_r1.y + T_r1.z;
    T_r1.xyz = T_r0.www * T_r1.xxx + (-T_r0.xyz);
    T_o0.xyz = cb0[2].zzz * T_r1.xyz + T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
