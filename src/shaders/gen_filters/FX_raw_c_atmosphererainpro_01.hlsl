// raw_c_atmosphererainpro_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_c_atmosphererainpro_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[8]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s1, t1/s0
Texture2D t0 : register(t0);
Texture2D t1 : register(t1);
SamplerState s0 : register(s0);
SamplerState s1 : register(s1);
cbuffer CB0 : register(b0) { float4 cb0[8]; };

float4 FX_raw_c_atmosphererainpro_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    float4 T_r6;
    T_r0.x = cb0[6].y < 0.0 ? 1.0 : 0.0;
    T_r1.xy = v0.xy * cb0[7].xy + cb0[7].zw;
    T_r0.y = (-T_r1.y) + 1.0;
    T_r1.z = T_r0.x != 0 ? T_r0.y : T_r1.y;
    T_r0.xy = float2(T_r1.x, T_r1.z) * cb0[3].yy;
    T_r0.x = cb0[2].w * T_r0.y + T_r0.x;
    T_r2.x = T_r0.x * 3.0 + 0.1;
    T_r3.x = T_r2.x * 0.65 + 0.1;
    T_r0.x = cb0[2].x * cb0[3].x;
    T_r4.xyzw = T_r0.xxxx * float4(0.8, 0.01, 1.2, 0.2);
    T_r2.y = T_r0.y * 3.0 + T_r4.x;
    T_r3.y = T_r2.y * 0.65 + T_r0.x;
    T_r2.xyzw = t0.Sample(s1, T_r2.xy);
    T_r5.xyzw = t0.Sample(s1, T_r3.xy);
    T_r6.x = T_r3.x * 0.65 + 0.1;
    T_r6.y = T_r3.y * 0.65 + T_r4.z;
    T_r0.y = cb0[2].z * 0.25;
    T_r0.z = T_r0.y * T_r5.x;
    T_r0.z = T_r0.z * 0.5;
    T_r0.w = T_r0.y * T_r2.x;
    T_r0.z = T_r0.w * 0.3 + T_r0.z;
    T_r2.xyzw = t0.Sample(s1, T_r6.xy);
    T_r3.x = T_r6.x * 0.5 + 0.1;
    T_r3.y = T_r6.y * 0.5 + T_r4.z;
    T_r0.w = T_r0.y * T_r2.x;
    T_r0.z = T_r0.w * 0.7 + T_r0.z;
    T_r2.xyzw = t0.Sample(s1, T_r3.xy);
    T_r5.x = T_r3.x * 0.4 + 0.1;
    T_r5.y = T_r3.y * 0.4 + T_r4.z;
    T_r3.xyzw = t0.Sample(s1, T_r5.xy);
    T_r0.w = T_r0.y * T_r3.x;
    T_r1.w = T_r0.y * T_r2.x;
    T_r0.z = T_r1.w * 0.9 + T_r0.z;
    T_r0.z = T_r0.w * 0.9 + T_r0.z;
    T_r2.xy = T_r0.zz * cb0[3].zz + T_r1.xy;
    T_r2.xyzw = t1.Sample(s0, T_r2.xy);
    T_r2.xyzw = T_r0.zzzz + T_r2.xyzw;
    T_r3.xyzw = t1.Sample(s0, T_r1.xy);
    T_r2.xyzw = T_r2.xyzw + (-T_r3.xyzw);
    T_r2.xyzw = cb0[2].yyyy * T_r2.xyzw + T_r3.xyzw;
    T_r4.x = T_r1.x * 0.001 + T_r4.w;
    T_r4.xyzw = t0.Sample(s1, T_r4.xy);
    T_r0.y = T_r0.y * T_r4.y;
    T_r0.y = dot(T_r0.yy, cb0[3].ww);
    T_r2.xyzw = T_r0.yyyy + T_r2.xyzw;
    T_r0.y = T_r0.x * 32.0;
    T_r0.y = round(T_r0.y);
    T_r0.z = T_r0.y * 0.0625;
    T_r0.y = T_r0.y * 0.055556 + T_r1.z;
    T_r4.y = T_r0.x * 0.15 + T_r0.y;
    T_r0.x = T_r0.x * cb0[2].w;
    T_r0.y = T_r1.x * 2.0 + T_r0.z;
    T_r4.x = (-T_r0.x) * 0.55 + T_r0.y;
    T_r0.xyzw = t0.Sample(s1, T_r4.xy);
    T_r0.xy = T_r1.xy * cb0[5].xy + float2(-3.0, 3.0);
    T_r1.xyzw = float4(T_r1.x, T_r1.y, T_r1.x, T_r1.y) * float4(cb0[5].x, cb0[5].y, cb0[5].x, cb0[5].y) + float4(3.0, 3.0, 3.0, -3.0);
    T_r1.xyzw = T_r1.xyzw / float4(cb0[5].x, cb0[5].y, cb0[5].x, cb0[5].y);
    T_r0.xy = T_r0.xy / cb0[5].xy;
    T_r4.xyzw = t1.Sample(s0, T_r0.xy);
    T_r5.xyzw = t1.Sample(s0, T_r1.xy);
    T_r1.xyzw = t1.Sample(s0, T_r1.zw);
    T_r1.xyzw = (-T_r1.xyzw) + T_r5.xyzw;
    T_r4.xyzw = (-T_r4.xyzw) + T_r5.xyzw;
    T_r1.xyzw = abs(T_r1.xyzw) + abs(T_r4.xyzw);
    T_r1.xyzw = T_r1.xyzw * float4(0.5, 0.5, 0.5, 0.5);
    T_r0.x = dot(T_r1.xyzw, T_r1.xyzw);
    T_r0.x = sqrt(T_r0.x);
    T_r0.x = T_r0.z * T_r0.x;
    T_r0.xyzw = cb0[4].xxxx * T_r0.xxxx + T_r2.xyzw;
    T_r0.xyzw = (-T_r3.xyzw) + T_r0.xyzw;
    T_o0.xyzw = cb0[2].yyyy * T_r0.xyzw + T_r3.xyzw;

    return T_o0;
}
