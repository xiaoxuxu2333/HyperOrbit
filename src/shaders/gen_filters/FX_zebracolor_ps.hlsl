// zebracolor_ps —— tools\asm2hlsl.py 从 temp\evidence\shaders\zebracolor_ps.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_zebracolor_ps(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.xy = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r1.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.xy = T_r0.xy * cb0[3].xy;
    T_r0.z = max(abs(T_r1.y), abs(T_r1.x));
    T_r0.z = 1.0 / T_r0.z;
    T_r0.w = min(abs(T_r1.y), abs(T_r1.x));
    T_r0.z = T_r0.z * T_r0.w;
    T_r0.w = T_r0.z * T_r0.z;
    T_r1.w = T_r0.w * 0.020835 + -0.085133;
    T_r1.w = T_r0.w * T_r1.w + 0.180141;
    T_r1.w = T_r0.w * T_r1.w + -0.330299;
    T_r0.w = T_r0.w * T_r1.w + 0.999866;
    T_r1.w = T_r0.w * T_r0.z;
    T_r1.w = T_r1.w * -2.0 + 1.570796;
    T_r2.x = abs(T_r1.y) < abs(T_r1.x) ? 1.0 : 0.0;
    T_r1.w = (T_r1.w != 0 && T_r2.x != 0) ? 1.0 : 0.0   /* 近似：位掩码→布尔 */;
    T_r0.z = T_r0.z * T_r0.w + T_r1.w;
    T_r0.w = T_r1.y < (-T_r1.y) ? 1.0 : 0.0;
    T_r0.w = (T_r0.w != 0 && -3.1415927410125732 != 0) ? 1.0 : 0.0   /* 近似：位掩码→布尔 */;
    T_r0.z = T_r0.w + T_r0.z;
    T_r0.w = min(T_r1.y, T_r1.x);
    T_r0.w = T_r0.w < (-T_r0.w) ? 1.0 : 0.0;
    T_r1.w = max(T_r1.y, T_r1.x);
    T_r1.w = T_r1.w >= (-T_r1.w) ? 1.0 : 0.0;
    T_r0.w = (T_r0.w != 0 && T_r1.w != 0) ? 1.0 : 0.0   /* 近似：位掩码→布尔 */;
    T_r0.z = T_r0.w != 0 ? T_r0.z : (-T_r0.z);
    T_r0.z = T_r0.z * cb0[4].x;
    T_r0.z = T_r0.z * 0.63662;
    T_r0.z = round(T_r0.z);
    T_r0.z = T_r0.z * 3.141593;
    T_r0.z = T_r0.z / cb0[4].x;
    T_r0.z = T_r0.z + 1.570796;
    T_r2.x = sin(T_r0.z);
    T_r3.x = cos(T_r0.z);
    T_r3.y = T_r2.x;
    T_r0.x = dot(T_r3.xy, T_r0.xy);
    T_r0.y = T_r1.y + T_r1.x;
    T_r0.y = T_r1.z + T_r0.y;
    T_r0.y = T_r0.y * cb0[4].x;
    T_r0.y = T_r0.y * 0.333333;
    T_r0.y = round(T_r0.y);
    T_r0.y = T_r0.y / cb0[4].x;
    T_r0.x = T_r0.x * T_r0.y;
    T_r0.x = T_r0.x * 3.141593;
    T_r0.x = cos(T_r0.x);
    T_r0.x = (-T_r0.x) * 0.5 + 0.5;
    T_r0.y = dot(T_r1.xyz, T_r1.xyz);
    T_r0.y = sqrt(T_r0.y);
    T_r0.yzw = T_r1.xxy / T_r0.yyy;
    T_o0.xyz = T_r0.yzw * T_r0.xxx;
    T_o0.w = 1.0;

    return T_o0;
}
