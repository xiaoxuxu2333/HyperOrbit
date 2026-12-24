// CameraFilterPack_Drawing_Paper3_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Drawing_Paper3_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[8]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t1/s1, t0/s0
Texture2D t0 : register(t0);
Texture2D t1 : register(t1);
SamplerState s0 : register(s0);
SamplerState s1 : register(s1);
cbuffer CB0 : register(b0) { float4 cb0[8]; };

float4 FX_CameraFilterPack_Drawing_Paper3_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    float4 T_r6;
    float4 T_r7;
    T_r0.x = cb0[4].x * cb0[5].x;
    T_r0.x = T_r0.x * 10.0;
    T_r0.x = sin(T_r0.x);
    T_r1.x = cos(T_r0.x);
    T_r0.y = T_r1.x * 0.02;
    T_r0.x = T_r0.x * 0.02;
    T_r0.xy = round(T_r0.xy);
    T_r0.z = cb0[6].y < 0.0 ? 1.0 : 0.0;
    T_r1.xy = v0.xy * cb0[7].xy + cb0[7].zw;
    T_r0.w = (-T_r1.y) + 1.0;
    T_r1.z = T_r0.z != 0 ? T_r1.y : T_r0.w;
    T_r2.xyzw = t1.Sample(s1, float2(T_r1.x, T_r1.z));
    T_r3.xyzw = float4(T_r2.z, T_r2.x, T_r2.x, T_r2.x) * float4(0.02, 0.834, 0.5952, 0.375);
    T_r4.x = T_r0.y * 0.083333 + T_r3.x;
    T_r4.y = T_r0.x * 0.083333 + T_r3.x;
    T_r0.y = cb0[4].y;
    T_r0.xz = float2(0.0, 0.0);
    T_r5.xyzw = float4(T_r0.y, T_r0.x, T_r0.x, T_r0.y) + float4(T_r1.x, T_r1.y, T_r1.x, T_r1.y);
    T_r5.xyzw = float4(T_r4.x, T_r4.y, T_r4.x, T_r4.y) * float4(0.007812, 0.007812, 0.007812, 0.007812) + T_r5.xyzw;
    T_r6.xyzw = t0.Sample(s0, T_r5.xy);
    T_r5.xyzw = t0.Sample(s0, T_r5.zw);
    T_r7.xyzw = t0.Sample(s0, T_r1.xy);
    T_r6.xyz = (-T_r6.xyz) + T_r7.xyz;
    T_r6.xyz = abs(T_r6.xyz) + float3(1.0, 1.0, 1.0);
    T_r6.xyz = max(T_r6.xyz, float3(0.0, 0.0, 0.0));
    T_r0.x = T_r6.y * T_r6.x;
    T_r0.x = T_r6.z * T_r0.x;
    T_r0.x = log2(T_r0.x);
    T_r0.y = cb0[4].z * 25.0;
    T_r0.x = T_r0.x * T_r0.y;
    T_r0.x = exp2(T_r0.x);
    T_r0.x = dot(T_r0.xxxx, float4(1.0, 1.0, 1.0, 1.0));
    T_r0.w = (-cb0[4].y);
    T_r6.xyzw = float4(T_r0.w, T_r0.z, T_r0.z, T_r0.w) + float4(T_r1.x, T_r1.y, T_r1.x, T_r1.y);
    T_r0.zw = T_r1.xy + T_r4.xy;
    T_r1.xyzw = float4(T_r4.x, T_r4.y, T_r4.x, T_r4.y) * float4(0.007812, 0.007812, 0.007812, 0.007812) + T_r6.xyzw;
    T_r4.xyzw = t1.Sample(s1, T_r0.zw);
    T_r6.xyzw = t0.Sample(s0, T_r1.xy);
    T_r1.xyzw = t0.Sample(s0, T_r1.zw);
    T_r1.xyz = T_r7.xyz + (-T_r1.xyz);
    T_r1.xyz = abs(T_r1.xyz) + float3(1.0, 1.0, 1.0);
    T_r1.xyz = max(T_r1.xyz, float3(0.0, 0.0, 0.0));
    T_r4.xyw = T_r7.xyz + (-T_r6.xyz);
    T_r4.xyw = abs(float3(T_r4.x, T_r4.y, T_r4.w)) + float3(1.0, 1.0, 1.0);
    T_r4.xyw = max(float3(T_r4.x, T_r4.y, T_r4.w), float3(0.0, 0.0, 0.0));
    T_r0.z = T_r4.y * T_r4.x;
    T_r0.z = T_r4.w * T_r0.z;
    T_r0.z = log2(T_r0.z);
    T_r0.z = T_r0.z * T_r0.y;
    T_r0.z = exp2(T_r0.z);
    T_r0.z = dot(T_r0.zzzz, float4(1.0, 1.0, 1.0, 1.0));
    T_r0.x = T_r0.z * T_r0.x;
    T_r4.xyw = (-T_r5.xyz) + T_r7.xyz;
    T_r4.xyw = abs(float3(T_r4.x, T_r4.y, T_r4.w)) + float3(1.0, 1.0, 1.0);
    T_r4.xyw = max(float3(T_r4.x, T_r4.y, T_r4.w), float3(0.0, 0.0, 0.0));
    T_r0.z = T_r4.y * T_r4.x;
    T_r0.z = T_r4.w * T_r0.z;
    T_r0.z = log2(T_r0.z);
    T_r0.z = T_r0.z * T_r0.y;
    T_r0.z = exp2(T_r0.z);
    T_r0.z = dot(T_r0.zzzz, float4(1.0, 1.0, 1.0, 1.0));
    T_r0.x = T_r0.z * T_r0.x;
    T_r0.z = T_r1.y * T_r1.x;
    T_r0.z = T_r1.z * T_r0.z;
    T_r0.z = log2(T_r0.z);
    T_r0.y = T_r0.z * T_r0.y;
    T_r0.y = exp2(T_r0.y);
    T_r0.y = dot(T_r0.yyyy, float4(1.0, 1.0, 1.0, 1.0));
    T_r0.x = T_r0.y * T_r0.x;
    T_r0.x = min(T_r0.x, 1.0);
    T_r0.x = (-T_r0.x) + 1.0;
    T_r0.x = T_r4.z * T_r0.x;
    T_r0.x = T_r0.x * cb0[4].w;
    T_r0.x = T_r0.x * 1.5;
    T_r0.y = (-T_r2.y) + 1.0;
    T_r1.xyz = (-T_r2.xxx) * float3(0.834, 0.5952, 0.375) + cb0[3].xyz;
    T_r1.xyz = cb0[5].zzz * T_r1.xyz + T_r3.yzw;
    T_r0.z = (-cb0[5].y) + 1.0;
    T_r0.y = T_r0.z * (-T_r0.y) + T_r0.y;
    T_r0.x = T_r0.y * (-T_r0.x) + T_r0.x;
    T_r0.x = T_r0.x * cb0[4].w;
    T_r2.xyz = (-T_r1.xyz) + cb0[2].xyz;
    T_r0.xzw = T_r0.xxx * T_r2.xyz + T_r1.xyz;
    T_r0.xyz = (-T_r0.yyy) * float3(0.1, 0.1, 0.1) + float3(T_r0.x, T_r0.z, T_r0.w);
    T_r0.xyz = (-T_r7.xyz) + T_r0.xyz;
    T_o0.xyz = cb0[5].www * T_r0.xyz + T_r7.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
