// raw_aaa_waterdrop_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_aaa_waterdrop_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s1, t1/s0
Texture2D t0 : register(t0);
Texture2D t1 : register(t1);
SamplerState s0 : register(s0);
SamplerState s1 : register(s1);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_raw_aaa_waterdrop_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.x = cb0[5].y < 0.0 ? 1.0 : 0.0;
    T_r0.y = (-cb0[2].z) + 1.0;
    T_r0.x = T_r0.x != 0 ? cb0[2].z : T_r0.y;
    T_r0.x = T_r0.x * cb0[2].x;
    T_r0.xyz = T_r0.xxx * float3(0.125, 0.225, 0.025);
    T_r0.w = v0.y * cb0[2].w;
    T_r1.zw = T_r0.ww * float2(1.4, 1.1) + T_r0.xy;
    T_r0.y = v0.y * cb0[2].w + T_r0.z;
    T_r0.zw = v0.xx * float2(1.3, 1.15);
    T_r1.xy = T_r0.zw * cb0[2].yy;
    T_r0.zw = float2(T_r1.y, T_r1.w) + float2(-0.1, 0.0);
    T_r1.xyzw = t0.Sample(s1, float2(T_r1.x, T_r1.z));
    T_r1.xy = T_r1.xy / cb0[3].xx;
    T_r2.xyzw = t0.Sample(s1, T_r0.zw);
    T_r0.zw = T_r2.xy / cb0[3].xx;
    T_r0.zw = (-T_r0.zw) + T_r1.xy;
    T_r0.x = v0.x * cb0[2].y + -0.2;
    T_r1.xyzw = t0.Sample(s1, T_r0.xy);
    T_r0.xy = T_r1.xy / cb0[3].xx;
    T_r0.xy = (-T_r0.xy) + T_r0.zw;
    T_r0.xy = (-T_r0.xy) * float2(0.333333, 0.333333) + v0.xy;
    T_r0.xyzw = t1.Sample(s0, T_r0.xy);
    T_o0.xyz = T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
