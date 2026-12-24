// raw_edge_neon_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_edge_neon_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_edge_neon_1(float4 v0)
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
    T_r0.x = cb0[4].x * 100.0;
    T_r0.x = 1.0 / T_r0.x;
    T_r1.xy = (-T_r0.xx) + v0.xy;
    T_r1.xyzw = t0.Sample(s0, T_r1.xy);
    T_r0.yz = (-T_r0.xx);
    T_r2.xyzw = float4(T_r0.y, T_r0.x, T_r0.x, T_r0.x) + float4(v0.x, v0.y, v0.x, v0.y);
    T_r3.xyzw = t0.Sample(s0, T_r2.xy);
    T_r2.xyzw = t0.Sample(s0, T_r2.zw);
    T_r4.xyzw = (-T_r1.xyzw) + T_r3.xyzw;
    T_r0.w = 0.0;
    T_r5.xyzw = float4(T_r0.z, T_r0.w, T_r0.w, T_r0.x) + float4(v0.x, v0.y, v0.x, v0.y);
    T_r6.xyzw = float4(T_r0.x, T_r0.w, T_r0.x, T_r0.z) + float4(v0.x, v0.y, v0.x, v0.y);
    T_r0.xy = float2(T_r0.w, T_r0.x) * float2(1.0, -1.0) + v0.xy;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r7.xyzw = t0.Sample(s0, T_r5.zw);
    T_r5.xyzw = t0.Sample(s0, T_r5.xy);
    T_r3.xyzw = T_r5.xyzw * float4(2.0, 2.0, 2.0, 2.0) + T_r3.xyzw;
    T_r1.xyzw = T_r1.xyzw + T_r3.xyzw;
    T_r1.xyzw = (-T_r2.xyzw) + T_r1.xyzw;
    T_r3.xyzw = T_r7.xyzw * float4(2.0, 2.0, 2.0, 2.0) + T_r4.xyzw;
    T_r0.xyzw = (-T_r0.xyzw) * float4(2.0, 2.0, 2.0, 2.0) + T_r3.xyzw;
    T_r0.xyzw = T_r2.xyzw + T_r0.xyzw;
    T_r2.xyzw = t0.Sample(s0, T_r6.zw);
    T_r3.xyzw = t0.Sample(s0, T_r6.xy);
    T_r1.xyzw = (-T_r3.xyzw) * float4(2.0, 2.0, 2.0, 2.0) + T_r1.xyzw;
    T_r1.xyzw = (-T_r2.xyzw) + T_r1.xyzw;
    T_r0.xyzw = T_r0.xyzw + (-T_r2.xyzw);
    T_r0.xyzw = T_r0.xyzw * T_r0.xyzw;
    T_r0.xyzw = T_r1.xyzw * T_r1.xyzw + T_r0.xyzw;
    T_o0.xyzw = sqrt(T_r0.xyzw);

    return T_o0;
}
