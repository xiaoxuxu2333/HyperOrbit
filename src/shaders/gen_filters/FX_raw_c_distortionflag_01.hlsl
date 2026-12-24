// raw_c_distortionflag_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_c_distortionflag_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_c_distortionflag_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xy = float2(v0.y, v0.x) * float2(cb0[4].y, cb0[4].x) + float2(cb0[4].w, cb0[4].z);
    T_r0.zw = T_r0.xy + cb0[2].xx;
    T_r1.xy = T_r0.ww * float2(10.0, 30.0);
    T_r2.xyzw = T_r0.zzzz * float4(4.0, 8.0, 40.0, 5.0);
    T_r2.xyzw = sin(T_r2.xyzw);
    T_r0.zw = sin(T_r1.xx);
    T_r0.z = T_r0.z * 0.01;
    T_r0.z = T_r2.w * 0.05 + T_r0.z;
    T_r0.z = T_r0.w * 0.004 + T_r0.z;
    T_r1.y = cb0[2].y * T_r0.z + T_r0.x;
    T_r0.xz = T_r2.xy * float2(0.0266, 0.003);
    T_r0.x = T_r0.z + T_r0.x;
    T_r0.x = T_r2.z * 0.0025 + T_r0.x;
    T_r1.x = cb0[2].y * T_r0.x + T_r0.y;
    T_r0.xy = T_r1.xy + float2(0.11, 0.11);
    T_r0.xy = T_r0.xy * float2(0.79, 0.79);
    T_o0.xyzw = t0.Sample(s0, T_r0.xy);

    return T_o0;
}
