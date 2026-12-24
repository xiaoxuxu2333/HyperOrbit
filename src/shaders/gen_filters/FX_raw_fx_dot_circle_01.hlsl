// raw_fx_dot_circle_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_fx_dot_circle_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_raw_fx_dot_circle_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xy = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r0.zw = T_r0.xy * cb0[3].xy;
    T_r1.x = trunc(cb0[4].x);
    T_r0.zw = T_r0.zw / T_r1.xx;
    T_r0.zw = round(T_r0.zw);
    T_r1.yz = T_r1.xx * float2(0.5, 0.375);
    T_r1.yw = T_r0.zw * T_r1.xx + T_r1.yy;
    T_r0.zw = T_r1.xx * T_r0.zw;
    T_r0.zw = T_r0.zw / cb0[3].xy;
    T_r2.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.xy = (-T_r0.xy) * cb0[3].xy + float2(T_r1.y, T_r1.w);
    T_r0.x = dot(T_r0.xy, T_r0.xy);
    T_r0.x = sqrt(T_r0.x);
    T_r0.x = T_r1.z < T_r0.x ? 1.0 : 0.0;
    T_o0.xyzw = T_r0.xxxx != 0 ? float4(0.0, 0.0, 0.0, 0.0) : T_r2.xyzw;

    return T_o0;
}
