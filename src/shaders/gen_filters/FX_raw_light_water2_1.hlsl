// raw_light_water2_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_light_water2_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_raw_light_water2_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.xy = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r0.z = cb0[2].x * 1.3;
    T_r1.xy = T_r0.zz * cb0[2].zw;
    T_r0.w = 0.0;
    T_r1.z = 0.0;
    for (;;) {   // loop
        T_r1.w = (asint(T_r1.z) >= 8) ? 1.0 : 0.0;
        if (T_r1.w != 0) break;
        T_r1.w = (float)(asint(T_r1.z));
        T_r1.w = T_r1.w * 0.897598;
        T_r2.x = sin(T_r1.w);
        T_r3.x = cos(T_r1.w);
        T_r1.w = T_r0.z * T_r3.x;
        T_r1.w = T_r1.w * cb0[2].y + T_r1.x;
        T_r1.w = T_r0.x + T_r1.w;
        T_r2.y = T_r0.z * T_r2.x;
        T_r2.y = T_r2.y * cb0[2].y + (-T_r1.y);
        T_r2.y = T_r0.y + (-T_r2.y);
        T_r2.x = T_r2.x * T_r2.y;
        T_r1.w = T_r1.w * T_r3.x + (-T_r2.x);
        T_r1.w = T_r1.w * 6.0;
        T_r1.w = cos(T_r1.w);
        T_r0.w = T_r1.w * cb0[3].x + T_r0.w;
        T_r1.z = asfloat(asint(T_r1.z) + 1);
    }   // endloop
    T_r0.w = cos(T_r0.w);
    T_r1.zw = T_r0.xy + float2(8.53, 8.53);
    T_r2.xy = float2(0.0, 0.0);
    for (;;) {   // loop
        T_r2.z = (asint(T_r2.y) >= 8) ? 1.0 : 0.0;
        if (T_r2.z != 0) break;
        T_r2.z = (float)(asint(T_r2.y));
        T_r2.z = T_r2.z * 0.897598;
        T_r3.x = sin(T_r2.z);
        T_r4.x = cos(T_r2.z);
        T_r2.z = T_r0.z * T_r4.x;
        T_r2.z = T_r2.z * cb0[2].y + T_r1.x;
        T_r2.z = T_r1.z + T_r2.z;
        T_r2.w = T_r0.z * T_r3.x;
        T_r2.w = T_r2.w * cb0[2].y + (-T_r1.y);
        T_r2.w = T_r0.y + (-T_r2.w);
        T_r2.w = T_r3.x * T_r2.w;
        T_r2.z = T_r2.z * T_r4.x + (-T_r2.w);
        T_r2.z = T_r2.z * 6.0;
        T_r2.z = cos(T_r2.z);
        T_r2.x = T_r2.z * cb0[3].x + T_r2.x;
        T_r2.y = asfloat(asint(T_r2.y) + 1);
    }   // endloop
    T_r1.z = cos(T_r2.x);
    T_r1.z = T_r0.w + (-T_r1.z);
    T_r2.xy = float2(0.0, 0.0);
    for (;;) {   // loop
        T_r2.z = (asint(T_r2.y) >= 8) ? 1.0 : 0.0;
        if (T_r2.z != 0) break;
        T_r2.z = (float)(asint(T_r2.y));
        T_r2.z = T_r2.z * 0.897598;
        T_r3.x = sin(T_r2.z);
        T_r4.x = cos(T_r2.z);
        T_r2.z = T_r0.z * T_r4.x;
        T_r2.z = T_r2.z * cb0[2].y + T_r1.x;
        T_r2.z = T_r0.x + T_r2.z;
        T_r2.w = T_r0.z * T_r3.x;
        T_r2.w = T_r2.w * cb0[2].y + (-T_r1.y);
        T_r2.w = T_r1.w + (-T_r2.w);
        T_r2.w = T_r3.x * T_r2.w;
        T_r2.z = T_r2.z * T_r4.x + (-T_r2.w);
        T_r2.z = T_r2.z * 6.0;
        T_r2.z = cos(T_r2.z);
        T_r2.x = T_r2.z * cb0[3].x + T_r2.x;
        T_r2.y = asfloat(asint(T_r2.y) + 1);
    }   // endloop
    T_r0.z = cos(T_r2.x);
    T_r0.z = (-T_r0.z) + T_r0.w;
    T_r0.w = T_r1.z * 0.008333;
    T_r1.x = T_r1.z * 0.016667 + T_r0.x;
    T_r0.x = T_r0.z * 0.008333;
    T_r1.y = T_r0.z * 0.016667 + T_r0.y;
    T_r0.x = T_r0.x * T_r0.w;
    T_r0.x = T_r0.x * 700.0 + 1.0;
    T_r0.y = T_r1.z * 0.008333 + -0.012;
    T_r0.z = T_r0.z * 0.008333 + -0.012;
    T_r0.w = 0.0 < T_r0.y ? 1.0 : 0.0;
    T_r1.z = 0.0 < T_r0.z ? 1.0 : 0.0;
    T_r0.w = asfloat(asint(T_r0.w) & asint(T_r1.z));
    T_r0.y = T_r0.z * T_r0.y;
    T_r0.y = T_r0.y * 200000.0;
    T_r0.z = log2(T_r0.x);
    T_r0.y = T_r0.z * T_r0.y;
    T_r0.y = exp2(T_r0.y);
    T_r0.x = T_r0.w != 0 ? T_r0.y : T_r0.x;
    T_r1.xyzw = t0.Sample(s0, T_r1.xy);
    T_o0.xyzw = T_r0.xxxx * T_r1.xyzw;

    return T_o0;
}
