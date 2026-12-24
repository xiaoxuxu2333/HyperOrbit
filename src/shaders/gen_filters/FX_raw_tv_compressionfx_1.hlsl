// raw_tv_compressionfx_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_tv_compressionfx_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[3]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[3]; };

float4 FX_raw_tv_compressionfx_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    T_r0.xyzw = float4(v0.x, v0.y, v0.x, v0.y) * float4(24.0, 19.0, 38.0, 14.0);
    T_r0.xyzw = round(T_r0.xyzw);
    T_r0.xyzw = T_r0.xyzw * float4(4.0, 4.0, 4.0, 4.0);
    T_r1.x = cb0[2].x * 12.0;
    T_r1.x = round(T_r1.x);
    T_r0.xyzw = T_r0.xyzw * T_r1.xxxx;
    T_r1.xy = T_r1.xx * float2(2.0, 1.0);
    T_r1.x = dot(T_r1.xy, float2(127.099998, 311.700012));
    T_r1.x = sin(T_r1.x);
    T_r1.x = T_r1.x * 43758.546875;
    T_r1.x = frac(T_r1.x);
    T_r0.x = dot(T_r0.xy, float2(127.099998, 311.700012));
    T_r0.y = dot(T_r0.zw, float2(127.099998, 311.700012));
    T_r0.xy = sin(T_r0.xy);
    T_r0.xy = T_r0.xy * float2(43758.546875, 43758.546875);
    T_r0.xy = frac(T_r0.xy);
    T_r0.z = T_r0.x * T_r0.x;
    T_r0.x = T_r0.z * T_r0.x;
    T_r0.x = T_r0.x * cb0[2].y;
    T_r0.z = T_r0.y * T_r0.y;
    T_r0.y = T_r0.z * T_r0.y;
    T_r0.x = T_r0.y * T_r0.x;
    T_r0.x = T_r0.x * 0.02;
    T_r0.x = T_r1.x * T_r0.x;
    T_r0.y = 0.0;
    T_r0.xy = T_r0.xy + v0.xy;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_o0.xyz = T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
