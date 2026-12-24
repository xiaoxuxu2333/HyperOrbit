// raw_gdes_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_gdes_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_gdes_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xz = float2(-0.7, -0.0);
    T_r1.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r1.xyzw = t0.Sample(s0, T_r1.xy);
    T_r0.w = dot(T_r1.xyz, float3(0.2126, 0.7152, 0.0722));
    T_r1.w = T_r0.w * -2.0 + 1.0;
    T_r0.w = cb0[2].y * T_r1.w + T_r0.w;
    T_r1.w = (-T_r0.w) * 20.0 + 0.8;
    T_r0.y = max(T_r1.w, 0.0);
    T_r0.xyz = T_r0.xyz + float3(0.85, 0.45, 0.5);
    T_r1.w = T_r0.w * 2.5;
    T_r1.w = T_r1.w * T_r1.w;
    T_r0.xyz = T_r1.www * T_r0.xyz + float3(0.7, 0.3, 0.0);
    T_r1.w = T_r0.w + -0.4;
    T_r0.w = 0.4 < T_r0.w ? 1.0 : 0.0;
    T_r2.x = T_r1.w * 2.0;
    T_r2.x = saturate(T_r2.x);
    T_r2.y = T_r2.x * -2.0 + 3.0;
    T_r2.x = T_r2.x * T_r2.x;
    T_r2.x = T_r2.x * T_r2.y;
    T_r2.xy = T_r2.xx * float2(-1.0, -0.2) + float2(1.0, 1.0);
    T_r2.z = saturate((-T_r1.w) * 1.666667 + 1.0);
    T_r1.w = abs(T_r1.w) + 1.0;
    T_r1.w = saturate(T_r1.w * 1.5);
    T_r2.z = sqrt(T_r2.z);
    T_r2.xy = T_r2.zz * T_r2.xy;
    T_r2.z = 1.0;
    T_r2.xyz = sqrt(T_r2.xyz);
    T_r0.xyz = T_r0.www != 0 ? T_r0.xyz : T_r2.xyz;
    T_r0.xyz = min(T_r0.xyz, float3(1.0, 1.0, 1.0));
    T_r0.xyz = T_r0.xyz * T_r1.www + (-T_r1.xyz);
    T_o0.xyz = cb0[2].zzz * T_r0.xyz + T_r1.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
