// raw_blur_blurry_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_blur_blurry_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };
static const float4 icb[4] = {
    float4(1.0, 0.0, 0.0, 0.0),   // icb[0]
    float4(0.0, 1.0, 0.0, 0.0),   // icb[1]
    float4(0.0, 0.0, 1.0, 0.0),   // icb[2]
    float4(0.0, 0.0, 0.0, 1.0),   // icb[3]
};

float4 FX_raw_blur_blurry_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    T_r0.xy = float2(1.0, 1.0) / cb0[3].xy;
    T_r0.xy = T_r0.xy * cb0[4].xx;
    T_r1.xyz = float3(0.0, 0.0, 0.0);
    T_r0.z = 0.0;
    for (;;) {   // loop
        T_r0.w = (asint(T_r0.z) >= 3) ? 1.0 : 0.0;
        if (T_r0.w != 0) break;
        T_r2.xy = asfloat(asint(T_r0.zz) + int2(-1, 1));
        T_r0.w = (float)(asint(T_r2.x));
        T_r3.x = T_r0.x * T_r0.w;
        T_r4.x = dot(float3(1.0, 2.0, 1.0), icb[asint(T_r0.z) + 0].xyz);
        T_r4.y = dot(float3(2.0, 4.0, 2.0), icb[asint(T_r0.z) + 0].xyz);
        T_r4.z = dot(float3(1.0, 2.0, 1.0), icb[asint(T_r0.z) + 0].xyz);
        T_r2.xzw = T_r1.xyz;
        T_r0.w = 0.0;
        for (;;) {   // loop
            T_r1.w = (asint(T_r0.w) >= 3) ? 1.0 : 0.0;
            if (T_r1.w != 0) break;
            T_r3.zw = asfloat(asint(T_r0.ww) + int2(-1, 1));
            T_r1.w = (float)(asint(T_r3.z));
            T_r3.y = T_r0.y * T_r1.w;
            T_r3.yz = T_r3.xy + v0.xy;
            T_r1.w = dot(T_r4.xyz, icb[asint(T_r0.w) + 0].xyz);
            T_r5.xyzw = t0.Sample(s0, T_r3.yz);
            T_r2.xzw = T_r1.www * T_r5.xyz + float3(T_r2.x, T_r2.z, T_r2.w);
            T_r0.w = T_r3.w;
        }   // endloop
        T_r1.xyz = float3(T_r2.x, T_r2.z, T_r2.w);
        T_r0.z = T_r2.y;
    }   // endloop
    T_o0.xyz = T_r1.xyz * float3(0.0625, 0.0625, 0.0625);
    T_o0.w = 1.0;

    return T_o0;
}
