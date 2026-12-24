// raw_distortion_dissipation_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_distortion_dissipation_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_distortion_dissipation_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r0.z = cb0[2].y * 0.333333;
    T_r0.z = frac(T_r0.z);
    T_r0.z = T_r0.z * 6.0 + (-T_r0.x);
    T_r0.z = T_r0.y + T_r0.z;
    T_r0.z = T_r0.z + -1.0;
    T_r0.z = max(T_r0.z, 0.0);
    T_r0.z = T_r0.z * T_r0.z;
    T_r1.xyz = float3(0.0, 0.0, 0.0);
    T_r2.xy = T_r0.xy;
    T_r0.w = asfloat(1);
    for (;;) {   // loop
        T_r1.w = (asint(T_r0.w) >= 10) ? 1.0 : 0.0;
        if (T_r1.w != 0) break;
        T_r3.xy = T_r2.xy + float2(0.5, 0.5);
        T_r3.zw = float2(0.0, 0.0);
        T_r1.w = 0.0;
        for (;;) {   // loop
            T_r2.w = (asint(T_r1.w) >= 6) ? 1.0 : 0.0;
            if (T_r2.w != 0) break;
            T_r2.w = (float)(asint(T_r1.w));
            T_r2.w = exp2(T_r2.w);
            T_r4.xy = T_r2.ww * T_r3.xy;
            T_r4.xy = T_r4.xy * float2(0.001, 0.001);
            T_r4.xyzw = t0.Sample(s0, T_r4.xy);
            T_r4.xy = T_r4.xy + float2(-0.5, -0.5);
            T_r4.xy = T_r4.xy / T_r2.ww;
            T_r3.zw = T_r3.zw + T_r4.xy;
            T_r1.w = asfloat(asint(T_r1.w) + 1);
        }   // endloop
        T_r3.xy = T_r0.zz * T_r3.zw;
        T_r3.xy = T_r3.xy * float2(0.01, 0.01);
        T_r1.w = (float)(asint(T_r0.w));
        T_r3.xy = T_r3.xy / T_r1.ww;
        T_r2.xz = T_r2.xy + T_r3.xy;
        T_r2.y = (-T_r0.z) * 0.003 + T_r2.z;
        T_r4.xyzw = t0.Sample(s0, T_r2.xy);
        T_r1.xyz = T_r1.xyz + T_r4.xyz;
        T_r0.w = asfloat(asint(T_r0.w) + 1);
    }   // endloop
    T_o0.xyz = T_r1.xyz * float3(0.1, 0.1, 0.1);
    T_o0.w = 1.0;

    return T_o0;
}
