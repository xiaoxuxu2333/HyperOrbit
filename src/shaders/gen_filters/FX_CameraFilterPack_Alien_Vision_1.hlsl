// CameraFilterPack_Alien_Vision_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Alien_Vision_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_CameraFilterPack_Alien_Vision_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.x = cb0[2].z * cb0[2].x;
    T_r0.xy = T_r0.xx * float2(6.0, 16.0);
    T_r0.xy = sin(T_r0.xy);
    T_r0.x = T_r0.x + 1.0;
    T_r0.y = T_r0.y * 0.5 + 1.0;
    T_r0.x = T_r0.x * 0.5;
    T_r0.x = T_r0.y * T_r0.x;
    T_r0.y = T_r0.x * T_r0.x;
    T_r0.x = T_r0.y * T_r0.x;
    T_r1.zw = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r0.yz = T_r1.zw + float2(-0.5, -0.5);
    T_r0.y = dot(T_r0.yz, T_r0.yz);
    T_r0.y = sqrt(T_r0.y);
    T_r0.x = T_r0.y * T_r0.x;
    T_r0.y = (-T_r0.y) * 0.5 + 1.0;
    T_r1.y = T_r0.x * 0.05 + T_r1.z;
    T_r1.x = (-T_r0.x) * 0.05 + T_r1.z;
    T_r2.xyzw = t0.Sample(s0, float2(T_r1.x, T_r1.w));
    T_r3.xyzw = t0.Sample(s0, float2(T_r1.y, T_r1.w));
    T_r2.x = T_r3.x;
    T_r0.x = T_r1.w * 800.0;
    T_r1.xyzw = t0.Sample(s0, T_r1.zw);
    T_r2.y = T_r1.y;
    T_r0.x = sin(T_r0.x);
    T_r0.xzw = (-T_r0.xxx) * float3(0.04, 0.04, 0.04) + T_r2.xyz;
    T_r0.xz = T_r0.yy * float2(T_r0.x, T_r0.z);
    T_r0.x = T_r0.z + T_r0.x;
    T_r0.x = T_r0.w * T_r0.y + T_r0.x;
    T_r0.y = T_r0.x * 0.333333;
    T_r0.x = T_r0.x * 0.333333 + (-cb0[2].y);
    T_r0.z = T_r0.y >= cb0[2].y ? 1.0 : 0.0;
    T_r0.xy = T_r0.xy / cb0[2].yy;
    T_r0.w = cb0[2].x + cb0[2].x;
    T_r0.w = cos(T_r0.w);
    T_r1.w = T_r0.w * 0.241546 + 1.0;
    T_r0.w = cb0[2].x * 4.0;
    T_r0.w = sin(T_r0.w);
    T_r2.y = T_r0.w * 0.241546 + 0.5;
    T_r2.xz = float2(0.1, 0.0);
    T_r1.xz = float2(0.0, 0.1);
    T_r3.xyz = (-float3(T_r1.z, T_r1.w, T_r1.z)) + T_r2.xyz;
    T_r3.xyz = T_r0.xxx * T_r3.xyz + float3(T_r1.z, T_r1.w, T_r1.z);
    T_r0.x = sin(cb0[2].x);
    T_r1.y = T_r0.x * 0.241546 + 0.5;
    T_r2.xyz = (-float3(T_r1.x, T_r1.y, T_r1.x)) + T_r2.xyz;
    T_r0.xyw = T_r0.yyy * T_r2.xyz + float3(T_r1.x, T_r1.y, T_r1.x);
    T_o0.xyz = T_r0.zzz != 0 ? T_r3.xyz : float3(T_r0.x, T_r0.y, T_r0.w);
    T_o0.w = 1.0;

    return T_o0;
}
