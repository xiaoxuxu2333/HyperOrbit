// CameraFilterPack_Oculus_NightVision2_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Oculus_NightVision2_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[8]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[8]; };

float4 FX_CameraFilterPack_Oculus_NightVision2_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.xy = v0.xy * cb0[7].xy + cb0[7].zw;
    T_r0.zw = T_r0.xy * float2(0.1, 1.0);
    T_r0.z = dot(T_r0.zw, float2(12.9898, 78.233002));
    T_r0.z = sin(T_r0.z);
    T_r0.z = T_r0.z * 43758.546875 + cb0[2].x;
    T_r0.z = frac(T_r0.z);
    T_r0.z = T_r0.z * 0.5 + 0.5;
    T_r0.z = (-T_r0.z) * 0.5 + 1.0;
    T_r1.x = cb0[3].w;
    T_r1.yz = cb0[4].xy;
    T_r2.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.w = dot(T_r2.xyz, T_r1.xyz);
    T_r1.z = T_r0.w + cb0[5].x;
    T_r0.w = dot(T_r2.xyz, cb0[2].yzw);
    T_r1.x = T_r0.w + cb0[4].z;
    T_r0.w = dot(T_r2.xyz, cb0[3].xyz);
    T_r1.y = T_r0.w + cb0[4].w;
    T_r1.xyz = T_r1.xyz * T_r0.zzz + (-T_r2.xyz);
    T_r1.xyz = cb0[5].yyy * T_r1.xyz + T_r2.xyz;
    T_r2.xyzw = cb0[2].xxxx * float4(0.25, 0.23, 10.0, 110.0);
    T_r0.zw = sin(T_r2.yy);
    T_r0.z = T_r0.z + cb0[2].x;
    T_r0.w = T_r0.w * 0.01 + 0.79;
    T_r0.z = sin(T_r0.z);
    T_r1.w = T_r0.y * 2.0 + T_r2.x;
    T_r2.x = T_r0.y * 300.0 + T_r2.z;
    T_r2.x = sin(T_r2.x);
    T_r2.x = T_r2.x * 0.1 + 0.9;
    T_r0.z = T_r0.z + T_r1.w;
    T_r1.w = round(T_r0.z);
    T_r0.z = T_r0.z + (-T_r1.w);
    T_r2.yz = T_r0.zz >= float2(0.4, 0.6) ? 1.0 : 0.0;
    T_r0.z = T_r0.z + -0.4;
    T_r1.w = asfloat(asint(T_r2.y) & asint(1.0));
    T_r2.y = T_r2.z != 0 ? -1.0 : -0.0;
    T_r1.w = T_r1.w + T_r2.y;
    T_r0.z = T_r0.z * T_r1.w;
    T_r0.z = (-T_r0.z) * 5.0 + 1.0;
    T_r0.z = T_r1.w * T_r0.z;
    T_r1.w = cos(cb0[2].x);
    T_r3.y = T_r1.w * cb0[2].x;
    T_r3.x = cb0[2].x;
    T_r2.yz = T_r0.xy * float2(0.5, 1.0) + float2(1.0, 3.0);
    T_r2.yz = T_r3.xy * float2(8.0, 16.0) + T_r2.yz;
    T_r3.xyzw = t0.Sample(s0, T_r2.yz);
    T_r1.w = T_r3.x * T_r3.x;
    T_r1.xyz = T_r0.zzz * T_r1.www + T_r1.xyz;
    T_r0.z = T_r0.y * 30.0 + cb0[2].x;
    T_r1.w = round(T_r0.z);
    T_r0.z = T_r0.z + (-T_r1.w);
    T_r0.z = T_r0.z + 12.0;
    T_r0.z = T_r0.z * 0.076923;
    T_r1.xyz = T_r0.zzz * T_r1.xyz;
    T_r0.z = T_r0.x * T_r0.y;
    T_r0.xy = (-T_r0.xy) + float2(1.5, 1.5);
    T_r0.z = T_r0.z * 6.0;
    T_r0.x = T_r0.x * T_r0.z;
    T_r0.x = dot(T_r0.xx, T_r0.yy);
    T_r0.x = T_r0.x + 0.5;
    T_r0.xyz = T_r0.xxx * T_r1.xyz;
    T_r0.xyz = T_r2.xxx * T_r0.xyz;
    T_o0.xyz = T_r0.www * T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
