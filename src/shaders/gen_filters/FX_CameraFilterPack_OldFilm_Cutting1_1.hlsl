// CameraFilterPack_OldFilm_Cutting1_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_OldFilm_Cutting1_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[7]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0, t1/s1
Texture2D t0 : register(t0);
Texture2D t1 : register(t1);
SamplerState s0 : register(s0);
SamplerState s1 : register(s1);
cbuffer CB0 : register(b0) { float4 cb0[7]; };

float4 FX_CameraFilterPack_OldFilm_Cutting1_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.x = cb0[2].x * 15.0;
    T_r0.x = trunc(T_r0.x);
    T_r0.y = dot(T_r0.xx, float2(12.9898, 78.233002));
    T_r0.x = T_r0.x + 23.0;
    T_r0.x = dot(T_r0.xx, float2(12.9898, 78.233002));
    T_r0.x = sin(T_r0.x);
    T_r0.x = T_r0.x * 43758.546875;
    T_r1.y = frac(T_r0.x);
    T_r0.x = sin(T_r0.y);
    T_r0.x = T_r0.x * 43758.546875;
    T_r1.x = frac(T_r0.x);
    T_r0.xy = float2(v0.y, v0.x) * float2(cb0[6].y, cb0[6].x) + float2(cb0[6].w, cb0[6].z);
    T_r0.zw = T_r1.xy * float2(-0.008, 0.004) + float2(T_r0.y, T_r0.x);
    T_r2.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.z = T_r0.y * 16.0;
    T_r1.xz = (-T_r0.xy) + float2(1.0, 1.0);
    T_r0.z = T_r0.z * T_r1.z;
    T_r0.z = T_r0.x * T_r0.z;
    T_r0.z = T_r1.x * T_r0.z;
    T_r0.z = log2(T_r0.z);
    T_r0.z = T_r0.z * 0.4;
    T_r0.z = exp2(T_r0.z);
    T_r0.z = T_r0.z + cb0[2].w;
    T_r3.xyz = T_r2.xyz / T_r0.zzz;
    T_r3.xyz = (-T_r2.xyz) * T_r0.zzz + T_r3.xyz;
    T_r2.xyz = T_r0.zzz * T_r2.xyz;
    T_r2.xyz = cb0[3].xxx * T_r3.xyz + T_r2.xyz;
    T_r0.z = dot(float3(0.2126, 0.7152, 0.0722), T_r2.xyz);
    T_r0.z = T_r0.z * cb0[2].z;
    T_r0.w = cb0[5].y < 0.0 ? 1.0 : 0.0;
    T_r0.x = T_r0.w != 0 ? T_r0.x : T_r1.x;
    T_r2.x = cb0[2].x * cb0[2].y + T_r0.y;
    T_r2.y = T_r1.y * 0.01 + T_r0.x;
    T_r1.xyzw = t1.Sample(s1, T_r2.xy);
    T_r0.xyw = T_r1.xyz * float3(4.0, 4.0, 4.0);
    T_o0.xyz = T_r0.zzz / float3(T_r0.x, T_r0.y, T_r0.w);
    T_o0.w = 1.0;

    return T_o0;
}
