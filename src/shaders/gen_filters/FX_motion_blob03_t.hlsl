// motion_blob03_t —— tools\asm2hlsl.py 从 temp\evidence\shaders\motion_blob03_t.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：SV_POSITION(xyzw) = v0, TEXCOORD0(xy) = v1
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[4]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[4]; };

float4 FX_motion_blob03_t(float4 v1)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.x = cb0[2].x * 0.5;
    T_r0.xy = (-cb0[3].xy) * T_r0.xx + v1.xy;
    T_r0.z = asfloat((int)(cb0[2].x));
    T_r1.xy = float2(0.0, 0.0);
    T_r0.w = 0.0;
    for (;;) {   // loop
        T_r1.z = (asint(T_r0.w) >= asint(T_r0.z)) ? 1.0 : 0.0;
        if (T_r1.z != 0) break;
        T_r2.x = (float)(asint(T_r0.w));
        T_r1.zw = T_r1.xy;
        T_r2.z = 0.0;
        for (;;) {   // loop
            T_r2.w = (asint(T_r2.z) >= asint(T_r0.z)) ? 1.0 : 0.0;
            if (T_r2.w != 0) break;
            T_r2.y = (float)(asint(T_r2.z));
            T_r2.yw = T_r2.xy * cb0[3].xy + T_r0.xy;
            T_r3.xyzw = t0.SampleLevel(s0, float2(T_r2.y, T_r2.w), 0.0);
            T_r2.y = dot(T_r1.zw, T_r1.zw);
            T_r2.w = dot(T_r3.xy, T_r3.xy);
            T_r2.y = T_r2.w < T_r2.y ? 1.0 : 0.0;
            T_r1.zw = T_r2.yy != 0 ? T_r1.zw : T_r3.xy;
            T_r2.z = asfloat(asint(T_r2.z) + 1);
        }   // endloop
        T_r1.xy = T_r1.zw;
        T_r0.w = asfloat(asint(T_r0.w) + 1);
    }   // endloop
    T_o0.xy = T_r1.xy;
    T_o0.zw = float2(0.0, 1.0);

    return T_o0;
}
