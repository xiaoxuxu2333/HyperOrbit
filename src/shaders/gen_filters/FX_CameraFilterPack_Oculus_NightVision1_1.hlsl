// CameraFilterPack_Oculus_NightVision1_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Oculus_NightVision1_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[7]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[7]; };

float4 FX_CameraFilterPack_Oculus_NightVision1_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.xy = v0.xy * cb0[6].xy + cb0[6].zw;
    T_r0.w = T_r0.y * cb0[4].y;
    T_r1.x = round(T_r0.w);
    T_r0.z = T_r1.x / cb0[4].y;
    T_r1.xy = cb0[2].xx * float2(9.0, 7.0) + float2(T_r0.x, T_r0.z);
    T_r1.xyzw = t0.Sample(s0, T_r1.xy);
    T_r1.yz = T_r1.xx * float2(0.01, 0.0) + float2(T_r0.x, T_r0.z);
    T_r0.z = T_r1.x * 0.3 + 0.7;
    T_r0.xy = T_r0.xy + float2(-0.5, -0.5);
    T_r0.xy = abs(T_r0.xy) * cb0[4].xx;
    T_r1.xyzw = t0.Sample(s0, T_r1.yz);
    T_r1.x = dot(T_r1.xyz, float3(0.2, 0.5, 0.3));
    T_r1.y = (-T_r1.x) * T_r0.z + 1.0;
    T_r0.z = T_r0.z * T_r1.x;
    T_r1.x = T_r1.y * 2.0 + 0.5;
    T_r1.y = T_r0.w >= (-T_r0.w) ? 1.0 : 0.0;
    T_r0.w = frac(abs(T_r0.w));
    T_r0.w = T_r1.y != 0 ? (-T_r0.w) : T_r0.w;
    T_r0.w = T_r0.w * 2.0 + -1.0;
    T_r0.w = abs(T_r0.w) + 1.0;
    T_r0.w = log2(T_r0.w);
    T_r0.w = T_r0.w * T_r1.x;
    T_r0.w = exp2(T_r0.w);
    T_r0.z = saturate(T_r0.z * T_r0.w);
    T_r0.w = (-T_r0.z) * 2.0 + 1.0;
    T_r1.xyzw = T_r0.zzzz * float4(0.4, 1.0, 0.2, 2.0);
    T_r1.xyzw = T_r0.wwww * float4(0.0, 0.1, 0.0, 1.0) + T_r1.xyzw;
    T_r0.w = T_r0.z * 2.0 + -1.0;
    T_r0.z = T_r0.z < 0.5 ? 1.0 : 0.0;
    T_r2.x = (-T_r0.w) + 1.0;
    T_r3.xyzw = T_r0.wwww * float4(0.9, 1.0, 0.6, 1.0);
    T_r2.xyzw = T_r2.xxxx * float4(0.2, 0.5, 0.1, 1.0) + T_r3.xyzw;
    T_r1.xyzw = T_r0.zzzz != 0 ? T_r2.xyzw : T_r1.xyzw;
    T_r0.x = (-T_r0.x) * T_r0.x + 1.0;
    T_r0.x = (-T_r0.y) * T_r0.y + T_r0.x;
    T_o0.xyzw = T_r0.xxxx * T_r1.xyzw;

    return T_o0;
}
