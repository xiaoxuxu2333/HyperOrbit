// raw_atmosphere_rain_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_atmosphere_rain_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s1, t1/s0
Texture2D t0 : register(t0);
Texture2D t1 : register(t1);
SamplerState s0 : register(s0);
SamplerState s1 : register(s1);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_raw_atmosphere_rain_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.x = cb0[5].y < 0.0 ? 1.0 : 0.0;
    T_r0.y = (-v0.y) + 1.0;
    T_r0.z = T_r0.x != 0 ? T_r0.y : v0.y;
    T_r0.y = v0.x;
    T_r0.xy = T_r0.yz * cb0[3].yy;
    T_r0.x = cb0[2].w * T_r0.y + T_r0.x;
    T_r1.x = T_r0.x * 3.0 + 0.1;
    T_r2.x = T_r1.x * 0.65 + 0.1;
    T_r0.x = cb0[2].x * cb0[3].x;
    T_r3.xyz = T_r0.xxx * float3(0.8, 1.2, 0.4);
    T_r1.y = T_r0.y * 3.0 + T_r3.x;
    T_r2.y = T_r1.y * 0.65 + T_r0.x;
    T_r0.xyzw = t0.Sample(s1, T_r1.xy);
    T_r0.x = T_r0.x * cb0[2].z;
    T_r1.xyzw = t0.Sample(s1, T_r2.xy);
    T_r4.x = T_r2.x * 0.65 + 0.1;
    T_r4.y = T_r2.y * 0.65 + T_r3.y;
    T_r0.y = T_r1.x * cb0[2].z;
    T_r0.y = T_r0.y * 0.5;
    T_r0.x = T_r0.x * 0.3 + T_r0.y;
    T_r1.xyzw = t0.Sample(s1, T_r4.xy);
    T_r2.x = T_r4.x * 0.5 + 0.1;
    T_r2.y = T_r4.y * 0.5 + T_r3.y;
    T_r0.y = T_r1.x * cb0[2].z;
    T_r0.x = T_r0.y * 0.7 + T_r0.x;
    T_r1.xyzw = t0.Sample(s1, T_r2.xy);
    T_r4.x = T_r2.x * 0.4 + 0.1;
    T_r4.y = T_r2.y * 0.4 + T_r3.y;
    T_r2.x = v0.x * 0.001 + T_r3.z;
    T_r3.xyzw = t0.Sample(s1, T_r4.xy);
    T_r0.y = T_r3.x * cb0[2].z;
    T_r0.z = T_r1.x * cb0[2].z;
    T_r0.x = T_r0.z * 0.9 + T_r0.x;
    T_r0.x = T_r0.y * 0.9 + T_r0.x;
    T_r0.yz = T_r0.xx * cb0[3].zz + v0.xy;
    T_r1.xyzw = t1.Sample(s0, T_r0.yz);
    T_r0.xyzw = T_r0.xxxx + T_r1.xyzw;
    T_r1.xyzw = t1.Sample(s0, v0.xy);
    T_r0.xyzw = T_r0.xyzw + (-T_r1.xyzw);
    T_r0.xyzw = cb0[2].yyyy * T_r0.xyzw + T_r1.xyzw;
    T_r2.y = 0.0;
    T_r2.xyzw = t0.Sample(s1, T_r2.xy);
    T_r2.x = T_r2.y * cb0[2].z;
    T_r2.x = T_r2.x * cb0[3].w;
    T_r0.xyzw = T_r2.xxxx * float4(0.9, 0.9, 0.9, 0.9) + T_r0.xyzw;
    T_r0.xyzw = (-T_r1.xyzw) + T_r0.xyzw;
    T_o0.xyzw = cb0[2].yyyy * T_r0.xyzw + T_r1.xyzw;

    return T_o0;
}
