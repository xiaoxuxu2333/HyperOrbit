// vig_tunnel_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\vig_tunnel_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_vig_tunnel_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r0.zw = T_r0.yy * float2(0.0, 0.0) + float2(0.0, 0.0);
    T_r1.x = max(abs(T_r0.w), abs(T_r0.z));
    T_r1.x = 1.0 / T_r1.x;
    T_r1.y = min(abs(T_r0.w), abs(T_r0.z));
    T_r1.x = T_r1.x * T_r1.y;
    T_r1.y = T_r1.x * T_r1.x;
    T_r1.z = T_r1.y * 0.020835 + -0.085133;
    T_r1.z = T_r1.y * T_r1.z + 0.180141;
    T_r1.z = T_r1.y * T_r1.z + -0.330299;
    T_r1.y = T_r1.y * T_r1.z + 0.999866;
    T_r1.z = T_r1.y * T_r1.x;
    T_r1.z = T_r1.z * -2.0 + 1.570796;
    T_r1.w = abs(T_r0.w) < abs(T_r0.z) ? 1.0 : 0.0;
    T_r1.z = (T_r1.w != 0 && T_r1.z != 0) ? 1.0 : 0.0   /* 近似：位掩码→布尔 */;
    T_r1.x = T_r1.x * T_r1.y + T_r1.z;
    T_r1.y = T_r0.w < (-T_r0.w) ? 1.0 : 0.0;
    T_r1.y = (T_r1.y != 0 && -3.1415927410125732 != 0) ? 1.0 : 0.0   /* 近似：位掩码→布尔 */;
    T_r1.x = T_r1.y + T_r1.x;
    T_r1.y = min(T_r0.w, T_r0.z);
    T_r1.y = T_r1.y < (-T_r1.y) ? 1.0 : 0.0;
    T_r1.z = max(T_r0.w, T_r0.z);
    T_r0.z = dot(T_r0.zw, T_r0.zw);
    T_r0.z = sqrt(T_r0.z);
    T_r0.w = T_r1.z >= (-T_r1.z) ? 1.0 : 0.0;
    T_r0.w = (T_r0.w != 0 && T_r1.y != 0) ? 1.0 : 0.0   /* 近似：位掩码→布尔 */;
    T_r0.w = T_r0.w != 0 ? T_r1.x : (-T_r1.x);
    T_r0.w = T_r0.w * 0.318309;
    T_r1.x = T_r0.w / cb0[2].w;
    T_r1.x = round(T_r1.x);
    T_r1.y = (-cb0[2].w) * T_r1.x + T_r0.w;
    T_r0.w = 0.1 / T_r0.z;
    T_r0.z = T_r0.z + T_r0.z;
    T_r0.z = min(T_r0.z, 1.0);
    T_r1.x = (-T_r0.w) + 0.8;
    T_r1.xyzw = t0.Sample(s0, T_r1.xy);
    T_r0.w = T_r0.z * -2.0 + 3.0;
    T_r0.z = T_r0.z * T_r0.z;
    T_r0.z = T_r0.z * T_r0.w;
    T_r2.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.xy = (-T_r0.xy) + float2(0.5, 0.5);
    T_r0.x = dot(T_r0.xy, T_r0.xy);
    T_r0.x = sqrt(T_r0.x);
    T_r0.x = T_r0.x + (-cb0[2].y);
    T_r0.yzw = T_r1.xxy * T_r0.zzz + (-T_r2.xxy);
    T_r1.x = cb0[2].y + -0.05;
    T_r1.x = T_r1.x + (-cb0[2].z);
    T_r1.x = T_r1.x + (-cb0[2].y);
    T_r1.x = 1.0 / T_r1.x;
    T_r0.x = saturate(T_r0.x * T_r1.x);
    T_r1.x = T_r0.x * -2.0 + 3.0;
    T_r0.x = T_r0.x * T_r0.x;
    T_r0.x = (-T_r1.x) * T_r0.x + 1.0;
    T_o0.xyz = T_r0.xxx * T_r0.yzw + T_r2.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
