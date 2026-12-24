// raw_planetmars_ps —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_planetmars_ps.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_planetmars_ps(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.w = dot(T_r0.xyz, float3(0.2126, 0.7152, 0.0722));
    T_r1.x = (-T_r0.w) * 0.115897 + 1.0;
    T_r1.y = T_r0.w * T_r0.w;
    T_r1.x = T_r1.y * 2.583297 + T_r1.x;
    T_r2.xyz = T_r0.www * float3(0.616473, 3.369681, 0.169123) + float3(0.860118, 1.0, 0.317399);
    T_r0.w = T_r0.w * cb0[2].y;
    T_r1.zw = T_r0.ww * float2(2.4, 1.6);
    T_r1.zw = T_r1.zw * T_r1.zw;
    T_r1.zw = T_r1.zw * T_r1.zw;
    T_r2.xyz = T_r1.yyy * float3(2.058259, 11.330322, 0.672771) + T_r2.xyz;
    T_r0.w = T_r2.z / T_r1.x;
    T_r1.x = T_r2.x / T_r2.y;
    T_r1.y = T_r1.x + T_r1.x;
    T_r1.x = T_r1.x * 3.0;
    T_r1.y = (-T_r0.w) * 8.0 + T_r1.y;
    T_r0.w = T_r0.w + T_r0.w;
    T_r1.y = T_r1.y + 4.0;
    T_r1.x = T_r1.x / T_r1.y;
    T_r0.w = T_r0.w / T_r1.y;
    T_r1.y = (-T_r1.x) + 1.0;
    T_r1.y = (-T_r0.w) + T_r1.y;
    T_r0.w = 1.0 / T_r0.w;
    T_r1.y = T_r1.y * T_r0.w;
    T_r0.w = T_r1.x * T_r0.w;
    T_r0.w = T_r1.z * T_r0.w;
    T_r2.x = T_r0.w / cb0[2].y;
    T_r0.w = T_r1.w * T_r1.y;
    T_r2.y = T_r1.w / cb0[2].y;
    T_r2.z = T_r0.w * cb0[2].y;
    T_r1.xyz = (-T_r0.xyz) + T_r2.xyz;
    T_o0.xyz = cb0[2].zzz * T_r1.xyz + T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
