// raw_fxs_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_fxs_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_fxs_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r1.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.z = T_r0.x + -0.4;
    T_r0.w = cb0[2].z * cb0[2].x;
    T_r2.x = sin(T_r0.w);
    T_r2.x = T_r2.x * 0.666667;
    T_r2.y = T_r2.x >= (-T_r2.x) ? 1.0 : 0.0;
    T_r2.x = frac(abs(T_r2.x));
    T_r2.x = T_r2.y != 0 ? T_r2.x : (-T_r2.x);
    T_r0.z = T_r0.z + (-T_r2.x);
    T_r2.x = T_r0.z * 4.0 + (-cb0[2].y);
    T_r2.x = T_r1.x < T_r2.x ? 1.0 : 0.0;
    if (T_r2.x != 0) {   // if_nz
        T_o0.xyzw = T_r1.xyzw;
    } else {
        T_r0.z = T_r0.z * 4.0 + cb0[2].y;
        T_r0.z = T_r1.x < T_r0.z ? 1.0 : 0.0;
        if (T_r0.z != 0) {   // if_nz
            T_r0.z = T_r0.w * 9.0;
            T_r0.z = sin(T_r0.z);
            T_r2.x = T_r0.z + T_r0.x;
            T_r2.y = cb0[2].x * 5.0 + T_r0.y;
            T_r0.xyzw = t0.Sample(s0, T_r2.xy);
            T_o0.xyzw = T_r0.xyzw + float4(1.0, -1.0, -1.0, 0.0);
        } else {
            T_o0.xyzw = T_r1.xyzw;
        }   // endif
    }   // endif

    return T_o0;
}
