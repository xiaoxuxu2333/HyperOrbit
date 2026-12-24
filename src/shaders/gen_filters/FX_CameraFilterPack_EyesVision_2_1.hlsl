// CameraFilterPack_EyesVision_2_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_EyesVision_2_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[7]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s1, t1/s0
Texture2D t0 : register(t0);
Texture2D t1 : register(t1);
SamplerState s0 : register(s0);
SamplerState s1 : register(s1);
cbuffer CB0 : register(b0) { float4 cb0[7]; };

float4 FX_CameraFilterPack_EyesVision_2_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.x = cb0[2].x * cb0[3].x;
    T_r0.x = trunc(T_r0.x);
    T_r0.y = T_r0.x * 2.0 + 23.0;
    T_r0.x = T_r0.x + T_r0.x;
    T_r0.y = dot(T_r0.yy, float2(12.9898, 78.233002));
    T_r0.y = sin(T_r0.y);
    T_r0.y = T_r0.y * 43758.546875;
    T_r1.y = frac(T_r0.y);
    T_r0.y = dot(T_r0.xx, float2(12.9898, 78.233002));
    T_r0.y = sin(T_r0.y);
    T_r0.y = T_r0.y * 43758.546875;
    T_r1.x = frac(T_r0.y);
    T_r0.yz = v0.xy * cb0[6].xy + cb0[6].zw;
    T_r1.xy = T_r1.xy * float2(-0.024, 0.016) + T_r0.yz;
    T_r1.xy = T_r1.xy * float2(0.8, 0.8) + float2(0.075, 0.05);
    T_r0.w = cb0[5].y < 0.0 ? 1.0 : 0.0;
    T_r1.zw = (-T_r0.yz) + float2(1.0, 1.0);
    T_r1.zw = T_r0.ww != 0 ? T_r1.zw : T_r0.yz;
    T_r1.zw = T_r1.zw * cb0[2].zz;
    T_r1.zw = cb0[2].ww * cb0[2].xx + T_r1.zw;
    T_r0.w = cos(T_r1.w);
    T_r1.z = sin(T_r1.z);
    T_r1.z = T_r1.z * 0.5 + 1.0;
    T_r0.w = T_r0.w * 0.5 + 1.0;
    T_r1.w = sin(T_r0.w);
    T_r2.x = T_r1.w + T_r1.z;
    T_r1.z = cos(T_r1.z);
    T_r2.y = T_r0.w + T_r1.z;
    T_r1.xy = T_r2.xy * float2(0.02, 0.02) + T_r1.xy;
    T_r2.xyzw = t0.Sample(s1, T_r1.xy);
    T_r1.xy = (-T_r1.xy) * float2(1.2, 1.2) + float2(0.6, 0.6);
    T_r0.w = dot(T_r1.xy, T_r1.xy);
    T_r0.w = sqrt(T_r0.w);
    T_r0.w = T_r0.w + -0.4;
    T_r0.yz = T_r2.xy * float2(0.0625, 0.0625) + T_r0.yz;
    T_r1.x = (-T_r0.z) + 0.5;
    T_r3.xyzw = t1.Sample(s0, T_r0.yz);
    T_r0.y = dot(T_r1.xx, T_r1.xx);
    T_r0.y = sqrt(T_r0.y);
    T_r0.z = cb0[2].x * 0.5;
    T_r0.z = sin(T_r0.z);
    T_r0.z = T_r0.z * T_r0.z;
    T_r0.x = (-T_r0.z) * T_r0.x + T_r0.x;
    T_r0.x = (-T_r0.x) + T_r0.y;
    T_r0.xw = saturate(float2(T_r0.x, T_r0.w) * float2(-1.666667, 5.0));
    T_r0.y = T_r0.x * -2.0 + 3.0;
    T_r0.xz = float2(T_r0.x, T_r0.w) * float2(T_r0.x, T_r0.w);
    T_r0.x = (-T_r0.y) * T_r0.x + 1.0;
    T_r0.y = T_r0.w * -2.0 + 3.0;
    T_r0.x = T_r0.y * T_r0.z + T_r0.x;
    T_r0.y = T_r0.x * cb0[3].y;
    T_r0.yzw = T_r0.yyy * (-T_r3.xyz) + T_r3.xyz;
    T_r0.xyz = (-T_r0.xxx) + T_r0.yzw;
    T_o0.xyz = T_r0.xyz + T_r2.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
