// CameraFilterPack_Vision_Warp2_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Vision_Warp2_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_CameraFilterPack_Vision_Warp2_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r0.zw = T_r0.xy + float2(-0.5, -0.5);
    T_r0.z = dot(abs(T_r0.zw), abs(T_r0.zw));
    T_r0.z = sqrt(T_r0.z);
    T_r0.z = (-cb0[2].x) * 0.333333 + T_r0.z;
    T_r0.z = T_r0.z * 5.0;
    T_r0.z = sin(T_r0.z);
    T_r0.z = T_r0.z * T_r0.z;
    T_r0.w = T_r0.z * 99.999992;
    T_r0.z = 0.001 >= T_r0.z ? 1.0 : 0.0;
    T_r1.x = sin(T_r0.w);
    T_r0.w = T_r1.x / T_r0.w;
    T_r0.z = T_r0.z != 0 ? 1.0 : abs(T_r0.w);
    T_r1.xy = (-T_r0.xy) + float2(0.5, 0.5);
    T_r0.w = dot(T_r1.xy, T_r1.xy);
    T_r0.w = sqrt(T_r0.w);
    T_r0.w = T_r0.w + (-cb0[2].y);
    T_r1.x = cb0[2].y + -0.05;
    T_r1.x = T_r1.x + (-cb0[2].z);
    T_r1.x = T_r1.x + (-cb0[2].y);
    T_r1.x = 1.0 / T_r1.x;
    T_r0.w = saturate(T_r0.w * T_r1.x);
    T_r1.x = T_r0.w * -2.0 + 3.0;
    T_r0.w = T_r0.w * T_r0.w;
    T_r0.w = (-T_r1.x) * T_r0.w + 1.0;
    T_r0.z = T_r0.z * T_r0.w;
    T_r0.xy = (-T_r0.zz) * cb0[2].ww + T_r0.xy;
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_o0.xyz = T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
