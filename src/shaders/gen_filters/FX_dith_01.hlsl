// dith_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\dith_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[7]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[7]; };

float4 FX_dith_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    T_r0.xy = v0.xy * cb0[6].xy + cb0[6].zw;
    T_r0.z = asfloat((int)(cb0[4].x));
    T_r0.w = trunc(cb0[4].x);
    T_r1.xy = cb0[5].xy / cb0[3].xy;
    T_r1.zw = (-T_r1.xx) * float2(0.0, 0.0) + T_r0.xx;
    T_r1.xy = T_r1.xy * float2(0.5, 0.5) + T_r0.xy;
    T_r1.xy = (-T_r1.zw) + T_r1.xy;
    T_r2.x = T_r0.w + -1.0;
    T_r1.xy = T_r1.xy / T_r2.xx;
    T_r0.xy = T_r0.xy * cb0[3].xy;
    T_r0.xy = T_r0.xy * float2(0.5, 0.5);
    T_r2.xy = T_r0.xy >= (-T_r0.xy) ? 1.0 : 0.0;
    T_r0.xy = frac(abs(T_r0.xy));
    T_r0.xy = T_r2.xy != 0 ? (-T_r0.xy) : T_r0.xy;
    T_r0.xy = T_r0.xy + T_r0.xy;
    T_r0.xy = round(T_r0.xy);
    T_r0.x = T_r0.y + T_r0.x;
    T_r0.xy = T_r0.xx + float2(-0.0, -1.0);
    T_r0.xy = float2(0.5, 0.5) >= abs(T_r0.xy) ? 1.0 : 0.0;
    T_r0.xy = (T_r0.xy != 0 && float2(0.75, 0.25) != 0) ? 1.0 : 0.0   /* 近似：位掩码→布尔 */;
    T_r0.x = T_r0.y + T_r0.x;
    T_r0.xy = T_r0.xx * T_r1.xy + T_r1.zw;
    T_r2.xyzw = t0.SampleLevel(s0, T_r0.xy, 0.0);
    T_r3.xyzw = T_r2.xyzw;
    T_r1.zw = T_r0.xx;
    T_r4.x = 1.0;
    for (;;) {   // loop
        T_r4.y = (asint(T_r4.x) >= asint(T_r0.z)) ? 1.0 : 0.0;
        if (T_r4.y != 0) break;
        T_r1.zw = T_r1.xx + T_r1.zz;
        T_r5.xyzw = t0.SampleLevel(s0, T_r1.zw, 0.0);
        T_r3.xyzw = T_r3.xyzw + T_r5.xyzw;
        T_r4.x = asfloat(asint(T_r4.x) + 1);
    }   // endloop
    T_o0.xyzw = T_r3.xyzw / T_r0.wwww;

    return T_o0;
}
