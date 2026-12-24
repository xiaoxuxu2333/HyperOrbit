// CameraFilterPack_Vision_Plasma_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Vision_Plasma_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_CameraFilterPack_Vision_Plasma_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.y = 0.5;
    T_r1.xyzw = cb0[2].xxxx * float4(0.33, 0.924, 0.66, 0.561);
    T_r0.zw = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r1.y = T_r0.z * 8.792 + T_r1.y;
    T_r1.y = sin(T_r1.y);
    T_r0.x = T_r1.y * 0.5 + 0.5;
    T_r0.xy = (-T_r0.xy) + T_r0.zw;
    T_r0.x = dot(T_r0.xy, T_r0.xy);
    T_r0.x = sqrt(T_r0.x);
    T_r0.x = T_r0.x * 5.6;
    T_r0.x = cos(T_r0.x);
    T_r0.x = T_r0.x + 1.0;
    T_r2.x = T_r0.x * 0.5;
    T_r0.x = cos(T_r1.z);
    T_r0.x = T_r0.x * 1.6;
    T_r0.y = sin(T_r1.w);
    T_r0.xy = (-T_r0.xy) + T_r0.zw;
    T_r0.x = dot(T_r0.xy, T_r0.xy);
    T_r0.x = sqrt(T_r0.x);
    T_r0.x = T_r0.x * 1.3;
    T_r2.z = cos(T_r0.x);
    T_r0.x = dot(T_r0.zw, T_r0.zw);
    T_r0.x = T_r0.x * 4.62 + T_r1.x;
    T_r2.y = cos(T_r0.x);
    T_r0.x = dot(T_r2.xyz, float3(1.0, 1.0, 1.0));
    T_r0.x = T_r0.x / cb0[2].w;
    T_r1.xyz = cb0[2].xxx * float3(1.1385, 1.0395, 0.4158);
    T_r1.xyz = T_r0.xxx * float3(6.28, 6.28, 6.28) + T_r1.xyz;
    T_r1.xyz = sin(T_r1.xyz);
    T_r1.xyz = T_r1.xyz + float3(1.0, 1.0, 1.0);
    T_r2.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.xy = (-T_r0.zw) + float2(0.5, 0.5);
    T_r0.x = dot(T_r0.xy, T_r0.xy);
    T_r0.x = sqrt(T_r0.x);
    T_r0.x = T_r0.x + (-cb0[2].y);
    T_r0.yzw = T_r1.xyz * float3(0.5, 0.5, 0.4) + (-T_r2.xyz);
    T_r1.x = cb0[2].y + -0.05;
    T_r1.x = T_r1.x + (-cb0[2].z);
    T_r1.x = T_r1.x + (-cb0[2].y);
    T_r1.x = 1.0 / T_r1.x;
    T_r0.x = saturate(T_r0.x * T_r1.x);
    T_r1.x = T_r0.x * -2.0 + 3.0;
    T_r0.x = T_r0.x * T_r0.x;
    T_r0.x = (-T_r1.x) * T_r0.x + 1.0;
    T_o0.xyz = T_r0.xxx * T_r0.yzw + T_r2.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
