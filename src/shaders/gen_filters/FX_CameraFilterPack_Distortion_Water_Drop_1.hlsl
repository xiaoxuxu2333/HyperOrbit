// CameraFilterPack_Distortion_Water_Drop_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Distortion_Water_Drop_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_CameraFilterPack_Distortion_Water_Drop_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    T_r0.x = asfloat(asint(cb0[4].w) + 3);
    T_r0.x = (float)(asint(T_r0.x));
    T_r0.y = cb0[4].x * 0.5 + 0.5;
    T_r1.x = (-T_r0.y);
    T_r0.y = (-cb0[4].y) * 0.5 + 0.5;
    T_r1.y = (-T_r0.y);
    T_r0.yz = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r1.xy = T_r1.xy + T_r0.yz;
    T_r0.w = dot(T_r1.xy, T_r1.xy);
    T_r1.z = sqrt(T_r0.w);
    T_r0.w = rsqrt(T_r0.w);
    T_r1.xy = T_r0.ww * T_r1.xy;
    T_r0.x = T_r0.x * T_r1.z;
    T_r0.w = T_r1.z * 5.0 + 1.0;
    T_r1.z = cb0[2].x * -5.0;
    T_r0.x = T_r0.x * 8.0 + T_r1.z;
    T_r0.x = sin(T_r0.x);
    T_r0.x = T_r0.x + 1.0;
    T_r0.x = T_r0.x * 0.5 + -0.3;
    T_r1.z = T_r0.x * T_r0.x;
    T_r0.x = T_r0.x * T_r1.z;
    T_r0.x = T_r0.x * cb0[4].z;
    T_r0.x = T_r0.x * 0.333333;
    T_r1.xy = T_r0.xx * (-T_r1.xy);
    T_r0.xw = T_r1.xy / T_r0.ww;
    T_r0.xy = float2(T_r0.x, T_r0.w) + T_r0.yz;
    T_o0.xyzw = t0.Sample(s0, T_r0.xy);

    return T_o0;
}
