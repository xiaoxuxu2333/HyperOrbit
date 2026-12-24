// raw_bnoise_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_bnoise_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[7]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[7]; };

float4 FX_raw_bnoise_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    T_r0.xy = v0.xy * cb0[6].xy + cb0[6].zw;
    T_r0.z = frac(cb0[2].x);
    T_r0.zw = T_r0.zz + T_r0.xy;
    T_r0.z = dot(T_r0.zw, float2(12.9898, 78.233002));
    T_r0.z = sin(T_r0.z);
    T_r0.z = T_r0.z * 43758.546875;
    T_r0.z = frac(T_r0.z);
    T_r0.z = T_r0.z + -0.5;
    T_r0.w = asfloat((int)(cb0[4].x));
    T_r1.x = trunc(cb0[4].x);
    T_r1.yz = cb0[5].xy / cb0[3].xy;
    T_r2.xy = (-T_r1.yz) * float2(0.5, 0.5) + T_r0.xy;
    T_r0.xy = T_r1.yz * float2(0.5, 0.5) + T_r0.xy;
    T_r0.xy = (-T_r2.xy) + T_r0.xy;
    T_r1.y = T_r1.x + -1.0;
    T_r0.xy = T_r0.xy / T_r1.yy;
    T_r1.yz = T_r0.zz * T_r0.xy + T_r2.xy;
    T_r2.xyzw = t0.SampleLevel(s0, T_r1.yz, 0.0);
    T_r3.xyzw = T_r2.xyzw;
    T_r4.xy = T_r1.yz;
    T_r0.z = asfloat(1);
    for (;;) {   // loop
        T_r1.w = (asint(T_r0.z) >= asint(T_r0.w)) ? 1.0 : 0.0;
        if (T_r1.w != 0) break;
        T_r4.xy = T_r0.xy + T_r4.xy;
        T_r5.xyzw = t0.SampleLevel(s0, T_r4.xy, 0.0);
        T_r3.xyzw = T_r3.xyzw + T_r5.xyzw;
        T_r0.z = asfloat(asint(T_r0.z) + 1);
    }   // endloop
    T_o0.xyzw = T_r3.xyzw / T_r1.xxxx;

    return T_o0;
}
