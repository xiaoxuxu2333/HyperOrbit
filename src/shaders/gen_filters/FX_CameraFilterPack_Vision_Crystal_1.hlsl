// CameraFilterPack_Vision_Crystal_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Vision_Crystal_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5], float4 cb1[1]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };
cbuffer CB1 : register(b1) { float4 cb1[1]; };

float4 FX_CameraFilterPack_Vision_Crystal_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.xyz = cb1[0].xxx * float3(20.0, 20.0, 20.0) + float3(0.07, 0.14, 0.21);
    T_r1.xyz = sin(T_r0.xyz);
    T_r0.xyz = T_r0.xyz + T_r0.xyz;
    T_r1.xyz = T_r1.xyz + cb0[2].yyy;
    T_r2.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r2.zw = T_r2.xy + cb0[2].zw;
    T_r3.xyzw = t0.Sample(s0, T_r2.xy);
    T_r2.xy = T_r2.zw + float2(-0.5, -0.5);
    T_r0.w = dot(T_r2.xy, T_r2.xy);
    T_r0.w = sqrt(T_r0.w);
    T_r2.xy = T_r2.xy / T_r0.ww;
    T_r1.zw = T_r1.zz * T_r2.xy;
    T_r4.xyzw = float4(T_r1.x, T_r1.x, T_r1.y, T_r1.y) * float4(T_r2.x, T_r2.y, T_r2.x, T_r2.y);
    T_r0.xyz = T_r0.www * float3(9.0, 9.0, 9.0) + (-T_r0.xyz);
    T_r0.xyz = sin(T_r0.xyz);
    T_r1.xy = T_r1.zw * abs(T_r0.zz) + T_r2.zw;
    T_r2.xyzw = T_r4.xyzw * abs(float4(T_r0.x, T_r0.x, T_r0.y, T_r0.y)) + float4(T_r2.z, T_r2.w, T_r2.z, T_r2.w);
    T_r0.xy = T_r1.xy >= (-T_r1.xy) ? 1.0 : 0.0;
    T_r1.xy = frac(abs(T_r1.xy));
    T_r0.xy = T_r0.xy != 0 ? (-T_r1.xy) : T_r1.xy;
    T_r0.xy = T_r0.xy + float2(-0.5, -0.5);
    T_r0.x = dot(abs(T_r0.xy), abs(T_r0.xy));
    T_r0.x = sqrt(T_r0.x);
    T_r0.z = 0.01 / T_r0.x;
    T_r1.xyzw = T_r2.xyzw >= (-T_r2.xyzw) ? 1.0 : 0.0;
    T_r2.xyzw = frac(abs(T_r2.xyzw));
    T_r1.xyzw = T_r1.xyzw != 0 ? (-T_r2.xyzw) : T_r2.xyzw;
    T_r1.xyzw = T_r1.xyzw + float4(-0.5, -0.5, -0.5, -0.5);
    T_r1.x = dot(abs(T_r1.xy), abs(T_r1.xy));
    T_r1.y = dot(abs(T_r1.zw), abs(T_r1.zw));
    T_r1.xy = sqrt(T_r1.xy);
    T_r0.xy = float2(0.01, 0.01) / T_r1.xy;
    T_r0.xyz = T_r3.xyz + T_r0.xyz;
    T_o0.xyz = T_r0.xyz / T_r0.www;
    T_o0.w = 1.0;

    return T_o0;
}
