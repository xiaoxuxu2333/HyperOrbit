// CameraFilterPack_OldFilm_Cutting2_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_OldFilm_Cutting2_1.asm 自动导出（ps_4_0）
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

float4 FX_CameraFilterPack_OldFilm_Cutting2_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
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
    T_r0.xy = v0.xy * cb0[6].xy + cb0[6].zw;
    T_r0.zw = T_r1.xy * float2(-0.008, 0.004) + T_r0.xy;
    T_r2.xyzw = t0.Sample(s0, T_r0.zw);
    T_r1.xzw = T_r2.xyz * float3(-2.0, -2.0, -2.0) + float3(1.0, 1.0, 1.0);
    T_r1.xzw = cb0[3].xxx * float3(T_r1.x, T_r1.z, T_r1.w) + T_r2.xyz;
    T_r0.zw = (-T_r0.xy) + float2(1.0, 1.0);
    T_r2.x = T_r0.x * T_r0.z;
    T_r2.x = T_r0.y * T_r2.x;
    T_r2.x = T_r0.w * T_r2.x;
    T_r2.x = T_r2.x * 16.0;
    T_r2.x = log2(T_r2.x);
    T_r2.x = T_r2.x * 0.4;
    T_r2.x = exp2(T_r2.x);
    T_r2.x = T_r2.x + cb0[2].w;
    T_r1.xzw = float3(T_r1.x, T_r1.z, T_r1.w) * T_r2.xxx;
    T_r1.x = dot(float3(0.2126, 0.7152, 0.0722), float3(T_r1.x, T_r1.z, T_r1.w));
    T_r1.z = cb0[5].y < 0.0 ? 1.0 : 0.0;
    T_r0.xy = T_r1.zz != 0 ? T_r0.xy : T_r0.zw;
    T_r2.y = T_r1.y * 0.01 + T_r0.y;
    T_r2.x = cb0[2].x * cb0[2].y + T_r0.x;
    T_r0.xyzw = t1.Sample(s1, T_r2.xy);
    T_r0.xyz = T_r0.xyz * float3(2.0, 2.0, 2.0) + T_r1.xxx;
    T_o0.xyz = T_r0.xyz + (-cb0[2].zzz);
    T_o0.w = 1.0;

    return T_o0;
}
