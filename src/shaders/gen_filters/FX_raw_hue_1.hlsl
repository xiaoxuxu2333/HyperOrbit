// raw_hue_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_hue_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_raw_hue_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.x = cb0[2].x * cb0[4].x;
    T_r0.x = sin(T_r0.x);
    T_r1.x = cos(T_r0.x);
    T_r2.xyzw = T_r1.xxxx * float4(0.701, -0.587, -0.114, -0.299) + float4(0.299, 0.587, 0.114, 0.299);
    T_r2.xyzw = T_r0.xxxx * float4(0.168, 0.33, -0.497, -0.328) + T_r2.xyzw;
    T_r3.xyzw = T_r1.xxxx * float4(0.413, -0.114, -0.3, -0.588) + float4(0.587, 0.114, 0.299, 0.587);
    T_r3.xyzw = T_r0.xxxx * float4(0.035, 0.292, 1.25, -1.05) + T_r3.xyzw;
    T_r0.yz = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r4.xyzw = t0.Sample(s0, T_r0.yz);
    T_r0.y = T_r3.x * T_r4.y;
    T_r0.y = T_r4.x * T_r2.w + T_r0.y;
    T_o0.x = dot(T_r4.xyz, T_r2.xyz);
    T_o0.y = T_r4.z * T_r3.y + T_r0.y;
    T_r0.y = dot(T_r4.xy, T_r3.zw);
    T_r0.z = T_r1.x * 0.886 + 0.114;
    T_r0.x = T_r0.x * -0.203 + T_r0.z;
    T_o0.z = T_r4.z * T_r0.x + T_r0.y;
    T_o0.w = T_r4.w;

    return T_o0;
}
