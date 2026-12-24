// raw_c_tvvhs_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_c_tvvhs_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_raw_c_tvvhs_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.w = 0.0;
    T_r1.y = cb0[2].x + 2.0;
    T_r2.xy = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r1.x = T_r2.y;
    T_r1.x = dot(T_r1.xy, float2(11.9898, 75.133003));
    T_r1.x = sin(T_r1.x);
    T_r1.x = T_r1.x * 43528.148438;
    T_r0.z = frac(T_r1.x);
    T_r2.w = cb0[2].x + 1.0;
    T_r1.x = dot(float2(T_r2.y, T_r2.w), float2(11.9898, 75.133003));
    T_r1.x = sin(T_r1.x);
    T_r1.x = T_r1.x * 43528.148438;
    T_r0.y = frac(T_r1.x);
    T_r2.z = cb0[2].x;
    T_r1.x = dot(T_r2.yz, float2(11.9898, 75.133003));
    T_r1.y = dot(float2(T_r2.z, T_r2.y), float2(11.9898, 75.133003));
    T_r1.xy = sin(T_r1.xy);
    T_r1.xy = T_r1.xy * float2(43528.148438, 43528.148438);
    T_r1.y = frac(T_r1.y);
    T_r1.y = T_r1.y + -0.5;
    T_r1.y = T_r1.y / cb0[2].y;
    T_r3.x = T_r1.y + T_r2.x;
    T_r1.y = (-T_r2.y) + 1.0;
    T_r1.y = cb0[2].x * cb0[2].w + T_r1.y;
    T_r0.x = frac(T_r1.x);
    T_r0.xyzw = T_r0.xyzw + float4(-0.5, -0.5, -0.5, -0.5);
    T_r1.x = round(T_r1.y);
    T_r1.x = (-T_r1.x) + T_r1.y;
    T_r1.y = dot(cb0[2].xx, float2(11.9898, 75.133003));
    T_r1.y = sin(T_r1.y);
    T_r1.y = T_r1.y * 43528.148438;
    T_r1.y = frac(T_r1.y);
    T_r1.y = T_r1.y + -0.5;
    T_r1.y = T_r1.y / cb0[2].z;
    T_r1.x = T_r1.y + T_r1.x;
    T_r3.y = (-T_r1.x) + 1.0;
    T_r1.x = T_r1.x * 80.0;
    T_r1.x = round(T_r1.x);
    T_r2.xyzw = t0.Sample(s0, T_r3.xy);
    T_r1.zw = (-T_r3.yy) * float2(30.0, 5.0) + float2(11.5, 1.5);
    T_r3.x = T_r3.x * 50.0;
    T_r1.y = round(T_r3.x);
    T_r0.xyzw = T_r0.xyzw * float4(0.1, 0.1, 0.1, 0.1) + T_r2.xyzw;
    T_r2.xyzw = T_r0.xyzw + cb0[3].xxxx;
    T_r3.x = cb0[2].x;
    T_r3.y = 0.0;
    T_r1.xy = T_r1.xy + T_r3.xy;
    T_r1.x = dot(T_r1.xy, float2(11.9898, 75.133003));
    T_r1.x = sin(T_r1.x);
    T_r1.x = T_r1.x * 43528.148438;
    T_r1.x = frac(T_r1.x);
    T_r1.y = T_r1.z < T_r1.x ? 1.0 : 0.0;
    T_r1.x = T_r1.x < T_r1.w ? 1.0 : 0.0;
    T_r1.x = asfloat(asint(T_r1.x) | asint(T_r1.y));
    T_o0.xyzw = T_r1.xxxx != 0 ? T_r0.xyzw : T_r2.xyzw;

    return T_o0;
}
