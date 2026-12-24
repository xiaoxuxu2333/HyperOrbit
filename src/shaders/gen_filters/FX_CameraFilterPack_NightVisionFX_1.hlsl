// CameraFilterPack_NightVisionFX_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_NightVisionFX_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[9]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[9]; };

float4 FX_CameraFilterPack_NightVisionFX_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.xy = cb0[2].xx * float2(8.0, 10.0);
    T_r0.x = round(T_r0.x);
    T_r1.xy = v0.xy * cb0[8].xy + cb0[8].zw;
    T_r0.zw = T_r1.xy + float2(-0.5, -0.5);
    T_r2.xy = T_r0.zw * T_r0.zw;
    T_r0.zw = T_r0.zw * float2(1.2, 1.2);
    T_r1.w = dot(T_r2.yy, T_r2.xx);
    T_r1.w = T_r1.w + 0.83;
    T_r0.zw = T_r0.zw * T_r1.ww + float2(0.5, 0.5);
    T_r0.zw = (-T_r1.xy) + T_r0.zw;
    T_r0.zw = cb0[4].yy * T_r0.zw + T_r1.xy;
    T_r2.xy = T_r0.xx * T_r0.zw;
    T_r0.x = dot(T_r2.xy, float2(12.9898, 78.233002));
    T_r0.x = sin(T_r0.x);
    T_r0.x = T_r0.x * 43758.546875;
    T_r0.x = frac(T_r0.x);
    T_r0.x = T_r0.x * cb0[4].z;
    T_r2.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.z = T_r0.w * cb0[5].x;
    T_r0.y = T_r0.z * 300.0 + T_r0.y;
    T_r0.y = sin(T_r0.y);
    T_r0.y = T_r0.y * 0.1 + -0.2;
    T_r0.y = cb0[5].z * T_r0.y + 1.0;
    T_r0.xzw = T_r0.xxx * float3(0.5, 0.5, 0.5) + T_r2.xyz;
    T_r2.xy = cb0[2].zz + float2(0.15, 0.25);
    T_r2.zw = (-T_r1.xy) + float2(0.5, 0.5);
    T_r1.w = dot(T_r2.zw, T_r2.zw);
    T_r1.w = sqrt(T_r1.w);
    T_r2.xy = (-T_r2.xy) + T_r1.ww;
    T_r2.xy = saturate(T_r2.xy * float2(2.857143, -4.0));
    T_r2.zw = T_r2.xy * float2(-2.0, -2.0) + float2(3.0, 3.0);
    T_r2.xy = T_r2.xy * T_r2.xy;
    T_r2.xy = T_r2.xy * T_r2.zw;
    T_r0.xzw = (-T_r2.xxx) * cb0[2].www + float3(T_r0.x, T_r0.z, T_r0.w);
    T_r0.xzw = T_r2.yyy * cb0[5].yyy + float3(T_r0.x, T_r0.z, T_r0.w);
    T_r0.xzw = float3(T_r0.x, T_r0.z, T_r0.w) + cb0[4].www;
    T_r1.w = cb0[4].x * 0.25 + 1.55;
    T_r2.y = T_r0.z * T_r1.w;
    T_r2.xz = float2(T_r0.x, T_r0.w) * float2(0.55, 0.55);
    T_r3.yz = T_r2.yz * T_r0.yy + cb0[6].xy;
    T_r3.x = T_r2.x * T_r0.y + cb0[5].w;
    T_r0.xyz = float3(T_r0.x, T_r0.z, T_r0.w) + (-T_r3.xyz);
    T_r0.xyz = cb0[2].yyy * T_r0.xyz + T_r3.xyz;
    T_r1.z = T_r1.x * 1.388889;
    T_r2.yz = (-float2(T_r1.z, T_r1.y));
    T_r2.x = (-T_r1.x) * 1.388889 + (-cb0[6].w);
    T_r1.xy = float2(T_r2.x, T_r2.z) + float2(0.694, 0.5);
    T_r0.w = dot(T_r1.xy, T_r1.xy);
    T_r0.w = sqrt(T_r0.w);
    T_r0.w = T_r0.w + (-cb0[6].z);
    T_r1.x = 1.0 / (-cb0[7].x);
    T_r0.w = saturate(T_r0.w * T_r1.x);
    T_r1.y = T_r0.w * -2.0 + 3.0;
    T_r0.w = T_r0.w * T_r0.w;
    T_r0.w = (-T_r1.y) * T_r0.w + 1.0;
    T_r3.x = cb0[6].w + 0.694;
    T_r3.y = 0.5;
    T_r1.yz = T_r2.yz + T_r3.xy;
    T_r1.y = dot(T_r1.yz, T_r1.yz);
    T_r1.y = sqrt(T_r1.y);
    T_r1.y = T_r1.y + (-cb0[6].z);
    T_r1.x = saturate(T_r1.x * T_r1.y);
    T_r1.y = T_r1.x * -2.0 + 3.0;
    T_r1.x = T_r1.x * T_r1.x;
    T_r1.x = (-T_r1.y) * T_r1.x + 1.0;
    T_r0.w = T_r0.w * T_r1.x;
    T_o0.xyz = T_r0.www * (-T_r0.xyz) + T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
