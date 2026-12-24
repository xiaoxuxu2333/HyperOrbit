// raw_blur_focus_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_blur_focus_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_blur_focus_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.x = cb0[4].w * 5.0;
    T_r0.yz = cb0[4].xy * float2(0.5, 0.5) + float2(0.5, 0.5);
    T_r0.yz = (-T_r0.yz) + v0.xy;
    T_r0.w = dot(T_r0.yz, T_r0.yz);
    T_r0.yz = T_r0.ww * T_r0.yz;
    T_r1.xyz = float3(0.0, 0.0, 0.0);
    T_r0.w = 0.0;
    for (;;) {   // loop
        T_r1.w = T_r0.w >= cb0[4].w ? 1.0 : 0.0;
        if (T_r1.w != 0) break;
        T_r1.w = T_r0.w / cb0[4].z;
        T_r2.xy = T_r0.yz * T_r1.ww + v0.xy;
        T_r2.xyzw = t0.SampleLevel(s0, T_r2.xy, 0.0);
        T_r1.xyz = T_r1.xyz + T_r2.xyz;
        T_r0.w = T_r0.w + 0.2;
    }   // endloop
    T_o0.xyz = T_r1.xyz / T_r0.xxx;
    T_o0.w = 1.0;

    return T_o0;
}
