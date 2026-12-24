// raw_colors_hsv_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_colors_hsv_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[4]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[4]; };

float4 FX_raw_colors_hsv_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_o0.w = 1.0;
    T_r0.x = cb0[2].x * 0.017453;
    T_r0.x = sin(T_r0.x);
    T_r1.x = cos(T_r0.x);
    T_r0.y = cb0[2].y * cb0[2].z;
    T_r0.z = T_r1.x * T_r0.y;
    T_r0.x = T_r0.x * T_r0.y;
    T_r1.xyzw = T_r0.zzzz * float4(0.413, 0.3, 0.588, 0.886);
    T_r2.xyzw = T_r0.zzzz * float4(0.701, 0.587, 0.114, 0.299);
    T_r0.yz = cb0[2].zz * float2(0.299, 0.587) + (-T_r1.yz);
    T_r1.xy = cb0[2].zz * float2(0.587, 0.114) + float2(T_r1.x, T_r1.w);
    T_r0.y = T_r0.x * 1.25 + T_r0.y;
    T_r0.z = (-T_r0.x) * 1.05 + T_r0.z;
    T_r1.zw = v0.xy * cb0[3].xy + cb0[3].zw;
    T_r3.xyzw = t0.Sample(s0, T_r1.zw);
    T_r0.z = T_r0.z * T_r3.y;
    T_r0.y = T_r0.y * T_r3.x + T_r0.z;
    T_r0.z = (-T_r0.x) * 0.203 + T_r1.y;
    T_r0.w = T_r0.x * 0.035 + T_r1.x;
    T_o0.z = T_r0.z * T_r3.z + T_r0.y;
    T_r0.y = cb0[2].z * 0.299 + T_r2.x;
    T_r1.xyz = cb0[2].zzz * float3(0.587, 0.114, 0.299) + (-T_r2.yzw);
    T_r0.y = T_r0.x * 0.168 + T_r0.y;
    T_r0.z = T_r0.x * 0.33 + T_r1.x;
    T_r0.z = T_r3.y * T_r0.z;
    T_r0.y = T_r0.y * T_r3.x + T_r0.z;
    T_r1.xz = (-T_r0.xx) * float2(0.497, 0.328) + T_r1.yz;
    T_r0.x = T_r0.x * 0.292 + T_r1.y;
    T_o0.x = T_r1.x * T_r3.z + T_r0.y;
    T_r0.y = T_r3.x * T_r1.z;
    T_r0.y = T_r0.w * T_r3.y + T_r0.y;
    T_o0.y = T_r0.x * T_r3.z + T_r0.y;

    return T_o0;
}
