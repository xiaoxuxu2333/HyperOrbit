// raw_videobloom_06 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_videobloom_06.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：SV_POSITION(xyzw) = v0, TEXCOORD0(xy) = v1
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t2/s2, t1/s1, t0/s0
Texture2D t0 : register(t0);
Texture2D t1 : register(t1);
Texture2D t2 : register(t2);
SamplerState s0 : register(s0);
SamplerState s1 : register(s1);
SamplerState s2 : register(s2);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_videobloom_06(float4 v1)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xyzw = t2.Sample(s2, v1.xy);
    T_r0.xyzw = T_r0.xyzw * cb0[4].xyzw;
    T_r0.xyzw = T_r0.xyzw * cb0[3].yyyy;
    T_r1.xyzw = t1.Sample(s1, v1.xy);
    T_r1.xyzw = T_r1.xyzw * cb0[4].xyzw;
    T_r0.xyzw = T_r1.xyzw * cb0[3].xxxx + T_r0.xyzw;
    T_r1.xyzw = t0.Sample(s0, v1.xy);
    T_r2.xyzw = T_r0.xyzw + T_r1.xyzw;
    T_r0.xyzw = (-T_r1.xyzw) * T_r0.xyzw + T_r2.xyzw;
    T_o0.xyzw = max(T_r0.xyzw, T_r1.xyzw);

    return T_o0;
}
