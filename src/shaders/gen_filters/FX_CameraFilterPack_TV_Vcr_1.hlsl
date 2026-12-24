// CameraFilterPack_TV_Vcr_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_TV_Vcr_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[4]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[4]; };

float4 FX_CameraFilterPack_TV_Vcr_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.xyzw = cb0[2].xxxx * float4(0.25, 4.0, 80.0, 3.0);
    T_r0.yzw = cos(float3(T_r0.y, T_r0.y, T_r0.z));
    T_r0.x = round(T_r0.x);
    T_r0.x = cb0[2].x * 0.25 + (-T_r0.x);
    T_r0.y = T_r0.y * 4.0 + cb0[2].x;
    T_r0.y = sin(T_r0.y);
    T_r0.y = T_r0.y >= 0.3 ? 1.0 : 0.0;
    T_r0.y = asfloat(asint(T_r0.y) & asint(1.0));
    T_r1.xy = v0.xy * cb0[3].xy + cb0[3].zw;
    T_r1.xy = T_r1.xy + float2(-0.5, -0.5);
    T_r1.zw = T_r1.xy * T_r1.xy;
    T_r1.xy = float2(T_r1.y, T_r1.x) * float2(1.2, 1.2);
    T_r1.z = dot(T_r1.ww, T_r1.zz);
    T_r1.z = T_r1.z + 0.833333;
    T_r2.xy = float2(T_r1.y, T_r1.x) * T_r1.zz + float2(0.5, 0.5);
    T_r1.xy = T_r1.zz * T_r1.xy;
    T_r1.xy = T_r1.xy * T_r1.xy;
    T_r1.z = T_r2.y * 10.0 + cb0[2].x;
    T_r1.z = sin(T_r1.z);
    T_r1.z = T_r1.z * 0.02;
    T_r0.y = T_r0.y * T_r1.z;
    T_r0.z = T_r0.z + 1.0;
    T_r0.w = T_r0.w * 2.0 + cb0[2].x;
    T_r0.w = sin(T_r0.w);
    T_r0.w = T_r0.w >= 0.9 ? 1.0 : 0.0;
    T_r0.w = asfloat(asint(T_r0.w) & asint(0.4000000059604645));
    T_r0.x = (-T_r0.x) + T_r2.y;
    T_r0.xy = float2(T_r0.x, T_r0.z) * T_r0.xy;
    T_r0.x = T_r0.x * 20.0 + 1.0;
    T_r0.x = 1.0 / T_r0.x;
    T_r0.x = T_r0.y * T_r0.x + T_r2.x;
    T_r3.xyzw = cb0[2].xxxx * float4(20.0, 200.0, 5.0, 0.5);
    T_r1.zw = sin(T_r3.xx);
    T_r0.z = T_r1.w * 0.1;
    T_r3.x = sin(cb0[2].x);
    T_r4.x = cos(cb0[2].x);
    T_r0.z = T_r0.z * T_r4.x;
    T_r0.z = T_r3.x * T_r1.z + T_r0.z;
    T_r3.y = T_r4.x * cb0[2].x;
    T_r0.z = T_r0.z + 0.5;
    T_r0.z = T_r0.w * T_r0.z + T_r2.y;
    T_r0.w = round(T_r0.z);
    T_r0.y = (-T_r0.w) + T_r0.z;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.w = cb0[2].x * 0.63;
    T_r0.w = sin(T_r0.w);
    T_r0.w = T_r0.w + cb0[2].x;
    T_r0.w = sin(T_r0.w);
    T_r1.z = T_r2.y * 4.0 + T_r3.w;
    T_r1.w = cos(T_r3.z);
    T_r1.w = T_r1.w * 5.0 + cb0[2].x;
    T_r1.w = sin(T_r1.w);
    T_r1.w = T_r1.w * 0.3 + 3.0;
    T_r1.xy = (-T_r1.xy) * T_r1.ww + float2(1.0, 1.0);
    T_r1.x = T_r1.y * T_r1.x;
    T_r0.w = T_r0.w + T_r1.z;
    T_r1.y = round(T_r0.w);
    T_r0.w = T_r0.w + (-T_r1.y);
    T_r1.y = T_r0.w + -0.5;
    T_r1.zw = T_r0.ww >= float2(0.5, 0.6) ? 1.0 : 0.0;
    T_r0.w = asfloat(asint(T_r1.z) & asint(1.0));
    T_r1.z = T_r1.w != 0 ? -1.0 : -0.0;
    T_r0.w = T_r0.w + T_r1.z;
    T_r1.y = T_r0.w * T_r1.y;
    T_r1.y = (-T_r1.y) * 9.999998 + 1.0;
    T_r0.w = T_r0.w * T_r1.y;
    T_r1.yz = T_r2.xy * float2(0.5, 1.0) + float2(1.0, 3.0);
    T_r3.x = cb0[2].x;
    T_r1.yz = T_r3.xy * float2(8.0, 16.0) + T_r1.yz;
    T_r2.zw = T_r3.xy * float2(8.0, 16.0);
    T_r2.xz = T_r2.xy * float2(2.0, 2.0) + T_r2.zw;
    T_r1.w = T_r2.y * 30.0 + cb0[2].x;
    T_r2.xyzw = t0.Sample(s0, float2(T_r2.x, T_r2.z));
    T_r2.x = T_r2.x * T_r2.x;
    T_r3.xyzw = t0.Sample(s0, T_r1.yz);
    T_r1.y = T_r3.x * T_r3.x;
    T_r0.xyz = T_r0.www * T_r1.yyy + T_r0.xyz;
    T_r0.xyz = T_r2.xxx * float3(0.5, 0.5, 0.5) + T_r0.xyz;
    T_r0.xyz = T_r1.xxx * T_r0.xyz;
    T_r0.w = round(T_r1.w);
    T_r0.w = (-T_r0.w) + T_r1.w;
    T_r0.w = T_r0.w + 12.0;
    T_r0.w = T_r0.w * 0.076923;
    T_o0.xyz = T_r0.www * T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
