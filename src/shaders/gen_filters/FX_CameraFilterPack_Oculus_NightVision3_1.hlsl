// CameraFilterPack_Oculus_NightVision3_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Oculus_NightVision3_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_CameraFilterPack_Oculus_NightVision3_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.xyzw = cb0[2].xxxx * float4(80.0, 0.25, 0.23, 10.0);
    T_r0.z = sin(T_r0.z);
    T_r0.z = T_r0.z + cb0[2].x;
    T_r0.z = sin(T_r0.z);
    T_r1.yz = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r0.y = T_r1.z * 2.0 + T_r0.y;
    T_r0.y = T_r0.z + T_r0.y;
    T_r0.z = round(T_r0.y);
    T_r0.y = (-T_r0.z) + T_r0.y;
    T_r2.xy = T_r0.yy >= float2(0.4, 0.6) ? 1.0 : 0.0;
    T_r0.y = T_r0.y + -0.4;
    T_r0.z = asfloat(asint(T_r2.x) & asint(1.0));
    T_r1.w = T_r2.y != 0 ? -1.0 : -0.0;
    T_r0.z = T_r0.z + T_r1.w;
    T_r0.y = T_r0.z * T_r0.y;
    T_r0.y = (-T_r0.y) * 5.0 + 1.0;
    T_r0.y = T_r0.z * T_r0.y;
    T_r0.x = cos(T_r0.x);
    T_r0.z = T_r1.z * 300.0 + T_r0.w;
    T_r0.z = sin(T_r0.z);
    T_r0.z = T_r0.z * 0.1 + 0.9;
    T_r0.x = T_r0.x + 1.0;
    T_r0.w = cb0[2].x + cb0[2].x;
    T_r0.w = cos(T_r0.w);
    T_r0.w = T_r0.w * 2.0 + cb0[2].x;
    T_r0.w = sin(T_r0.w);
    T_r0.w = T_r0.w >= 0.9 ? 1.0 : 0.0;
    T_r0.w = asfloat(asint(T_r0.w) & asint(1.0));
    T_r2.xy = T_r1.zz * float2(20.0, 30.0) + cb0[2].xx;
    T_r1.w = sin(T_r2.x);
    T_r1.w = T_r1.w * 0.004;
    T_r0.w = T_r0.w * T_r1.w;
    T_r1.x = T_r0.w * T_r0.x + T_r1.y;
    T_r3.xyzw = t0.Sample(s0, float2(T_r1.x, T_r1.z));
    T_r0.x = cos(cb0[2].x);
    T_r4.y = T_r0.x * cb0[2].x;
    T_r4.x = cb0[2].x;
    T_r0.xw = T_r1.yz * float2(0.5, 1.0) + float2(1.0, 3.0);
    T_r0.xw = T_r4.xy * float2(8.0, 16.0) + float2(T_r0.x, T_r0.w);
    T_r4.xyzw = t0.Sample(s0, float2(T_r0.x, T_r0.w));
    T_r0.x = T_r4.x * T_r4.x;
    T_r0.x = T_r0.y * T_r0.x + T_r3.x;
    T_r0.y = round(T_r2.y);
    T_r0.y = (-T_r0.y) + T_r2.y;
    T_r0.y = T_r0.y + 12.0;
    T_r0.x = T_r0.x * T_r0.y;
    T_r0.y = T_r1.y * T_r1.z;
    T_r1.xy = (-T_r1.yz) + float2(1.5, 1.5);
    T_r0.xy = T_r0.xy * float2(0.076923, 6.0);
    T_r0.y = T_r1.x * T_r0.y;
    T_r0.y = T_r1.y * T_r0.y;
    T_r0.y = T_r0.y * cb0[4].x + 0.5;
    T_r1.x = T_r0.y * T_r0.x;
    T_r1.y = cb0[4].x * 0.25 + 1.55;
    T_r0.xyw = float3(T_r1.x, T_r1.y, T_r1.x) * cb0[4].xxx;
    T_r1.z = 0.55;
    T_r0.xyw = float3(T_r0.x, T_r0.y, T_r0.w) * float3(T_r1.z, T_r1.x, T_r1.z);
    T_r0.xyz = T_r0.zzz * float3(T_r0.x, T_r0.y, T_r0.w);
    T_r0.w = cb0[2].x * 110.0;
    T_r0.w = sin(T_r0.w);
    T_r0.w = T_r0.w * 0.01 + 0.79;
    T_o0.xyz = T_r0.www * T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
