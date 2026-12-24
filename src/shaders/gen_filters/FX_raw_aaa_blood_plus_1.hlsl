// raw_aaa_blood_plus_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_aaa_blood_plus_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[9]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s1, t1/s0
Texture2D t0 : register(t0);
Texture2D t1 : register(t1);
SamplerState s0 : register(s0);
SamplerState s1 : register(s1);
cbuffer CB0 : register(b0) { float4 cb0[9]; };

float4 FX_raw_aaa_blood_plus_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.x = cb0[2].w + cb0[3].x;
    T_r0.x = T_r0.x + cb0[3].y;
    T_r0.x = T_r0.x + cb0[3].z;
    T_r0.x = T_r0.x * 0.001 + 2.0;
    T_r0.yz = v0.xy * cb0[8].xy + cb0[8].zw;
    T_r1.xy = T_r0.yz + float2(-0.5, -0.5);
    T_r1.xy = T_r1.xy * float2(0.8, 0.8) + float2(0.5, 0.5);
    T_r0.xw = T_r1.xy / T_r0.xx;
    T_r1.xy = float2(T_r0.x, T_r0.w) + float2(0.5, 0.5);
    T_r1.xyzw = t0.Sample(s1, T_r1.xy);
    T_r2.xyzw = t0.Sample(s1, float2(T_r0.x, T_r0.w));
    T_r3.xyzw = float4(T_r0.x, T_r0.w, T_r0.x, T_r0.w) + float4(0.5, 0.0, 0.0, 0.5);
    T_r4.xyzw = t0.Sample(s1, T_r3.xy);
    T_r3.xyzw = t0.Sample(s1, T_r3.zw);
    T_r0.x = T_r4.x * cb0[3].x;
    T_r0.x = T_r2.x * cb0[2].w + T_r0.x;
    T_r0.x = T_r3.x * cb0[3].y + T_r0.x;
    T_r0.x = T_r1.x * cb0[3].z + T_r0.x;
    T_r0.x = T_r2.y * cb0[3].w + T_r0.x;
    T_r0.x = T_r4.y * cb0[4].x + T_r0.x;
    T_r0.x = T_r3.y * cb0[4].y + T_r0.x;
    T_r0.x = T_r1.y * cb0[4].z + T_r0.x;
    T_r0.x = T_r2.z * cb0[4].w + T_r0.x;
    T_r0.x = T_r4.z * cb0[5].x + T_r0.x;
    T_r0.x = T_r3.z * cb0[5].y + T_r0.x;
    T_r0.x = T_r1.z * cb0[5].z + T_r0.x;
    T_r1.x = T_r0.x * cb0[2].z;
    T_r0.xy = T_r1.xx * float2(0.0625, 0.0625) + T_r0.yz;
    T_r0.xyzw = t1.Sample(s0, T_r0.xy);
    T_r1.yz = T_r0.yz;
    T_r0.yzw = T_r1.xxx * float3(0.003906, 0.003906, 0.003906) + T_r1.xyz;
    T_o0.x = T_r0.x + T_r0.y;
    T_o0.yz = T_r0.zw;
    T_o0.w = 1.0;

    return T_o0;
}
