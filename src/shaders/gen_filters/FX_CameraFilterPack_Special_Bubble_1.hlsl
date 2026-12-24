// CameraFilterPack_Special_Bubble_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Special_Bubble_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_CameraFilterPack_Special_Bubble_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.xyzw = cb0[2].xxxx * float4(9.0, 3.0, 5.7, 1.9);
    T_r1.xy = cos(float2(T_r0.y, T_r0.w));
    T_r0.xyzw = sin(T_r0.xyzw);
    T_r1.zw = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r2.xy = T_r1.zw * float2(2.0, 2.0) + float2(-1.0, -1.0);
    T_r2.xy = T_r2.xy * float2(2.0, 2.0) + (-cb0[2].yz);
    T_r1.xy = T_r1.xy * float2(0.8, 0.8) + T_r2.yy;
    T_r1.xy = T_r1.xy * T_r1.xy;
    T_r0.xz = float2(T_r0.x, T_r0.z) * float2(0.15, 0.2) + T_r2.xx;
    T_r0.xz = float2(T_r0.x, T_r0.z) * float2(T_r0.x, T_r0.z) + T_r1.xy;
    T_r0.xz = sqrt(float2(T_r0.x, T_r0.z));
    T_r0.xz = float2(1.0, 1.0) / float2(T_r0.x, T_r0.z);
    T_r0.xy = float2(T_r0.y, T_r0.w) * float2(T_r0.x, T_r0.z);
    T_r0.x = T_r0.y + T_r0.x;
    T_r3.xyzw = cb0[2].xxxx * float4(1.8, 0.6, 3.9, 1.3);
    T_r0.yz = cos(T_r3.yy);
    T_r3.xyzw = sin(T_r3.xyzw);
    T_r0.yz = T_r0.yz * float2(0.4, 0.6) + T_r2.yy;
    T_r0.yz = T_r0.yz * T_r0.yz;
    T_r1.xy = float2(T_r3.x, T_r3.z) * float2(0.17, 0.14) + T_r2.xx;
    T_r0.yz = T_r1.xy * T_r1.xy + T_r0.yz;
    T_r0.yz = sqrt(T_r0.yz);
    T_r0.yz = float2(1.0, 1.0) / T_r0.yz;
    T_r0.x = T_r0.y * T_r3.y + T_r0.x;
    T_r0.x = T_r0.z * T_r3.w + T_r0.x;
    T_r0.yz = cb0[2].xx * float2(5.4, 1.8);
    T_r0.w = cos(T_r0.z);
    T_r0.yz = sin(T_r0.yy);
    T_r0.w = T_r0.w * 0.5 + T_r2.y;
    T_r0.y = T_r0.y * 0.14 + T_r2.x;
    T_r0.w = T_r0.w * T_r0.w;
    T_r0.y = T_r0.y * T_r0.y + T_r0.w;
    T_r0.y = sqrt(T_r0.y);
    T_r0.y = 1.0 / T_r0.y;
    T_r0.x = T_r0.y * T_r0.z + T_r0.x;
    T_r0.x = T_r0.x * cb0[2].w;
    T_r0.x = T_r0.x * 0.03125;
    T_r0.xy = T_r1.zw * float2(0.8, 0.8) + (-T_r0.xx);
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_o0.xyz = T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
