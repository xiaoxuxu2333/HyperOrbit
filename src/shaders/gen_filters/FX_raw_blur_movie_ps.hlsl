// raw_blur_movie_ps —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_blur_movie_ps.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_raw_blur_movie_ps(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    float4 T_r6;
    float4 T_r7;
    T_r0.xy = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r0.zw = float2(cb0[4].y, cb0[4].x) / float2(cb0[3].y, cb0[3].x);
    T_r0.z = T_r0.z * 64.0;
    T_r0.w = T_r0.w + T_r0.w;
    T_r1.xy = float2(1.0, 1.0) / cb0[3].xy;
    T_r2.xyzw = float4(0.0, 0.0, 0.0, 0.0);
    T_r3.xyzw = float4(0.0, 0.0, 0.0, 0.0);
    T_r1.z = -5.0;
    for (;;) {   // loop
        T_r1.w = T_r1.z >= 5.0 ? 1.0 : 0.0;
        if (T_r1.w != 0) break;
        T_r4.xyzw = T_r2.xyzw;
        T_r5.xyzw = T_r3.xyzw;
        T_r1.w = -5.0;
        for (;;) {   // loop
            T_r6.x = T_r1.w >= 5.0 ? 1.0 : 0.0;
            if (T_r6.x != 0) break;
            T_r6.x = T_r1.z + T_r1.w;
            T_r6.y = (-T_r1.w) + T_r1.z;
            T_r6.xy = T_r1.xy * T_r6.xy;
            T_r6.xy = T_r6.xy * T_r0.ww + T_r0.xy;
            T_r6.xyzw = t0.SampleLevel(s0, T_r6.xy, 0.0);
            T_r7.xyzw = T_r6.xyzw * T_r6.xyzw;
            T_r7.xyzw = T_r6.xyzw * T_r7.xyzw;
            T_r7.xyzw = T_r7.xyzw * T_r0.zzzz + float4(1.0, 1.0, 1.0, 1.0);
            T_r4.xyzw = T_r6.xyzw * T_r7.xyzw + T_r4.xyzw;
            T_r5.xyzw = T_r5.xyzw + T_r7.xyzw;
            T_r1.w = T_r1.w + 1.0;
        }   // endloop
        T_r2.xyzw = T_r4.xyzw;
        T_r3.xyzw = T_r5.xyzw;
        T_r1.z = T_r1.z + 1.0;
    }   // endloop
    T_o0.xyzw = T_r2.xyzw / T_r3.xyzw;

    return T_o0;
}
