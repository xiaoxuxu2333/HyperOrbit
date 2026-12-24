// raw_esig_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_esig_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_raw_esig_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    T_r0.xy = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r0.zw = float2(1.0, 1.0) / cb0[3].xy;
    T_r1.xyzw = float4(0.0, 0.0, 0.0, asfloat(-1));
    for (;;) {   // loop
        T_r2.x = (float)(asint(T_r1.w));
        T_r2.y = 1.0 < T_r2.x ? 1.0 : 0.0;
        if (T_r2.y != 0) break;
        T_r2.x = T_r2.x == 0.0 ? 1.0 : 0.0;
        T_r3.yw = (float)(asint(T_r1.ww));
        T_r2.yzw = T_r1.xyz;
        T_r4.x = asfloat(-1);
        for (;;) {   // loop
            T_r4.y = (float)(asint(T_r4.x));
            T_r4.z = 1.0 < T_r4.y ? 1.0 : 0.0;
            if (T_r4.z != 0) break;
            T_r4.y = T_r4.y == 0.0 ? 1.0 : 0.0;
            T_r4.y = asfloat(asint(T_r2.x) & asint(T_r4.y));
            if (T_r4.y != 0) {   // if_nz
                T_r3.x = (float)(asint(T_r4.x));
                T_r4.yz = T_r0.zw * T_r3.xy + T_r0.xy;
                T_r5.xyzw = t0.SampleLevel(s0, T_r4.yz, 0.0);
                T_r2.yzw = T_r5.xyz * float3(8.0, 8.0, 8.0) + T_r2.yzw;
            } else {
                T_r3.z = (float)(asint(T_r4.x));
                T_r3.xz = T_r0.zw * T_r3.zw + T_r0.xy;
                T_r5.xyzw = t0.SampleLevel(s0, float2(T_r3.x, T_r3.z), 0.0);
                T_r2.yzw = T_r2.yzw + (-T_r5.xyz);
            }   // endif
            T_r4.x = asfloat(asint(T_r4.x) + 1);
        }   // endloop
        T_r1.xyz = T_r2.yzw;
        T_r1.w = asfloat(asint(T_r1.w) + 1);
    }   // endloop
    T_r0.x = T_r1.y + T_r1.x;
    T_r0.x = T_r1.z + T_r0.x;
    T_r0.y = (-cb0[4].x) + 10.0;
    T_r0.x = T_r0.x / T_r0.y;
    T_r0.x = T_r0.x + -0.18;
    T_r0.x = T_r0.x * -12.984256;
    T_r0.x = exp2(T_r0.x);
    T_r0.x = T_r0.x + 1.0;
    T_r0.x = 1.0 / T_r0.x;
    T_r0.x = (-T_r0.x) + 1.0;
    T_o0.xyz = T_r0.xxx + T_r0.xxx;
    T_o0.w = 1.0;

    return T_o0;
}
