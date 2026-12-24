// motion_blob06_t —— tools\asm2hlsl.py 从 temp\evidence\shaders\motion_blob06_t.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：SV_POSITION(xyzw) = v0, TEXCOORD0(xy) = v1
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[4]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s1, t1/s0
Texture2D t0 : register(t0);
Texture2D t1 : register(t1);
SamplerState s0 : register(s0);
SamplerState s1 : register(s1);
cbuffer CB0 : register(b0) { float4 cb0[4]; };

float4 FX_motion_blob06_t(float4 v1)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.x = cb0[3].y < 0.0 ? 1.0 : 0.0;
    T_r0.y = (-v1.y) + 1.0;
    T_r0.y = T_r0.x != 0 ? T_r0.y : v1.y;
    T_r0.x = v1.x;
    T_r0.xyzw = t0.Sample(s1, T_r0.xy);
    T_r1.xyzw = float4(0.0, 0.0, 0.0, 0.0);
    T_r0.z = 0.0;
    for (;;) {   // loop
        T_r0.w = (asint(T_r0.z) >= 11) ? 1.0 : 0.0;
        if (T_r0.w != 0) break;
        T_r0.w = (float)(asint(T_r0.z));
        T_r0.w = T_r0.w * 0.1 + -0.5;
        T_r2.xy = (-T_r0.xy) * T_r0.ww + v1.xy;
        T_r2.xyzw = t1.Sample(s0, T_r2.xy);
        T_r1.xyzw = T_r1.xyzw + T_r2.xyzw;
        T_r0.z = asfloat(asint(T_r0.z) + 1);
    }   // endloop
    T_o0.xyzw = T_r1.xyzw * float4(0.090909, 0.090909, 0.090909, 0.090909);

    return T_o0;
}
