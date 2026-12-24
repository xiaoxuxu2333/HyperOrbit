// raw_aaa_bloodonscreen_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_aaa_bloodonscreen_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[8], float4 cb1[1]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s1, t1/s0
Texture2D t0 : register(t0);
Texture2D t1 : register(t1);
SamplerState s0 : register(s0);
SamplerState s1 : register(s1);
cbuffer CB0 : register(b0) { float4 cb0[8]; };
cbuffer CB1 : register(b1) { float4 cb1[1]; };

float4 FX_raw_aaa_bloodonscreen_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    T_r0.x = cb0[6].y < 0.0 ? 1.0 : 0.0;
    T_r1.xy = v0.xy * cb0[7].xy + cb0[7].zw;
    T_r0.y = (-T_r1.y) + 1.0;
    T_r0.y = T_r0.x != 0 ? T_r0.y : T_r1.y;
    T_r0.zw = T_r0.yy * float2(0.2, 0.1) + float2(0.52, 0.52);
    T_r0.zw = (-T_r0.yy) * float2(0.5, 0.12) + T_r0.zw;
    T_r2.xy = T_r0.yy * float2(0.5, 0.12);
    T_r0.zw = cb0[2].zz * T_r0.zw + T_r2.xy;
    T_r2.xy = T_r1.xx * float2(16.0, 4.0);
    T_r2.xy = sin(T_r2.xy);
    T_r2.xy = T_r2.xy * cb0[2].zz;
    T_r3.yz = T_r2.xy * float2(0.03125, 0.007812) + T_r0.zw;
    T_r0.z = cb0[3].z * cb1[0].x;
    T_r0.zw = T_r0.zz * float2(8.0, 9.6);
    T_r0.zw = sin(T_r0.zz);
    T_r3.x = (-T_r0.z) * 0.125 + T_r1.x;
    T_r4.xy = T_r0.zw * float2(0.125, 0.25) + T_r1.xx;
    T_r5.xyzw = t0.Sample(s1, T_r3.xy);
    T_r4.z = T_r3.z;
    T_r0.z = cb0[2].z * 16.0;
    T_r0.w = T_r5.x / T_r0.z;
    T_r2.xz = T_r0.ww + float2(T_r4.x, T_r4.z);
    T_r3.xyzw = t0.Sample(s1, float2(T_r2.x, T_r2.z));
    T_r2.xz = T_r3.xy + T_r5.xy;
    T_r0.z = T_r2.x / T_r0.z;
    T_r0.w = T_r0.y * 0.02 + 0.62;
    T_r0.w = (-T_r0.y) * 0.08 + T_r0.w;
    T_r1.w = T_r0.y * 0.08;
    T_r0.y = (-T_r0.y) + 1.0;
    T_r1.z = T_r0.x != 0 ? T_r0.y : T_r1.y;
    T_r0.x = cb0[2].z * T_r0.w + T_r1.w;
    T_r4.w = T_r2.y * 0.007812 + T_r0.x;
    T_r0.xy = T_r0.zz + float2(T_r4.y, T_r4.w);
    T_r0.xyzw = t0.Sample(s1, T_r0.xy);
    T_r0.xy = T_r0.xy + float2(T_r2.x, T_r2.z);
    T_r0.z = saturate(T_r0.x * 0.05);
    T_r1.xy = T_r0.zz * cb0[3].yy + float2(T_r1.x, T_r1.z);
    T_r0.z = T_r0.z * cb0[3].y;
    T_r1.xyzw = t1.Sample(s0, T_r1.xy);
    T_r0.x = T_r0.x * cb0[3].y;
    T_r2.xyz = cb0[2].www * cb0[4].xyz;
    T_r1.xyz = T_r0.xxx * T_r2.xyz + T_r1.xyz;
    T_r0.x = cb0[2].z * cb0[3].x;
    T_r0.x = (-T_r0.y) * T_r0.x + T_r0.z;
    T_r0.x = T_r0.x * cb0[3].y;
    T_r0.y = cb0[3].x * T_r0.x + (-T_r0.x);
    T_r0.xyz = cb0[4].xyz * T_r0.yyy + T_r0.xxx;
    T_o0.xyz = T_r0.xyz + T_r1.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
