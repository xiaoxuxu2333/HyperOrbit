// CameraFilterPack_Drawing_Manga5_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Drawing_Manga5_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_CameraFilterPack_Drawing_Manga5_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.xyzw = float4(v0.x, v0.y, v0.x, v0.y) * float4(cb0[5].x, cb0[5].y, cb0[5].x, cb0[5].y) + float4(cb0[5].z, cb0[5].w, cb0[5].z, cb0[5].w);
    T_r1.xyzw = T_r0.xyzw + float4(0.0, 0.003906, 0.003906, 0.003906);
    T_r2.xyzw = t0.Sample(s0, T_r1.xy);
    T_r1.xyzw = t0.Sample(s0, T_r1.zw);
    T_r0.x = dot(T_r1.xyzw, float4(0.3, 0.59, 0.11, 0.25));
    T_r0.y = dot(T_r2.xyzw, float4(0.3, 0.59, 0.11, 0.25));
    T_r1.xyzw = float4(T_r0.z, T_r0.w, T_r0.z, T_r0.w) + float4(-0.003906, 0.0, -0.003906, 0.003906);
    T_r2.xyzw = t0.Sample(s0, T_r1.zw);
    T_r1.xyzw = t0.Sample(s0, T_r1.xy);
    T_r1.x = dot(T_r1.xyzw, float4(0.3, 0.59, 0.11, 0.25));
    T_r1.y = dot(T_r2.xyzw, float4(0.3, 0.59, 0.11, 0.25));
    T_r0.y = T_r0.y * 2.0 + T_r1.y;
    T_r0.y = T_r0.x + T_r0.y;
    T_r2.xyzw = float4(T_r0.z, T_r0.w, T_r0.z, T_r0.w) + float4(-0.003906, -0.003906, 0.003906, -0.003906);
    T_r3.xyzw = t0.Sample(s0, T_r2.xy);
    T_r2.xyzw = t0.Sample(s0, T_r2.zw);
    T_r1.z = dot(T_r2.xyzw, float4(0.3, 0.59, 0.11, 0.25));
    T_r1.w = dot(T_r3.xyzw, float4(0.3, 0.59, 0.11, 0.25));
    T_r0.y = T_r0.y + (-T_r1.w);
    T_r0.y = (-T_r1.w) * 2.0 + T_r0.y;
    T_r0.x = T_r0.x + T_r1.z;
    T_r0.x = T_r1.x * 2.0 + T_r0.x;
    T_r0.xy = (-float2(T_r1.w, T_r1.z)) + T_r0.xy;
    T_r0.x = (-T_r1.x) * 2.0 + T_r0.x;
    T_r0.x = (-T_r1.y) + T_r0.x;
    T_r0.y = T_r0.y * T_r0.y;
    T_r0.x = T_r0.x * T_r0.x + T_r0.y;
    T_r0.x = 0.04 < T_r0.x ? 1.0 : 0.0;
    T_r0.x = asfloat(asint(T_r0.x) & asint(-1.0));
    T_r1.xy = T_r0.zw * float2(0.707106, 0.707106);
    T_r0.y = T_r0.z * 0.707106 + (-T_r1.y);
    T_r1.x = T_r1.y + T_r1.x;
    T_r2.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.z = 2136.28125 / cb0[4].x;
    T_r0.z = T_r0.z * 1.666667;
    T_r0.y = T_r0.z * T_r0.y;
    T_r0.z = T_r0.z * T_r1.x;
    T_r0.yz = cos(T_r0.zz);
    T_r0.z = T_r0.z * 0.35 + 0.5;
    T_r0.y = T_r0.y * 0.25 + T_r0.z;
    T_r0.x = dot(T_r0.xx, T_r0.yy);
    T_r0.yzw = T_r2.xyz * float3(2.0, 2.0, 2.0) + (-T_r0.yyy);
    T_r1.xy = cb0[4].xx * float2(0.0625, 0.125) + float2(-0.2, 0.1);
    T_r1.y = (-T_r1.x) + T_r1.y;
    T_r1.y = 1.0 / T_r1.y;
    T_r1.x = saturate(T_r1.y * (-T_r1.x));
    T_r1.y = T_r1.x * -2.0 + 3.0;
    T_r1.x = T_r1.x * T_r1.x;
    T_r1.xyz = T_r1.yyy * T_r1.xxx + T_r2.xyz;
    T_r0.yzw = T_r0.yzw + T_r1.xyz;
    T_r1.w = 0.4 < T_r1.x ? 1.0 : 0.0;
    T_r0.yzw = T_r1.www != 0 ? T_r0.yzw : T_r1.xyz;
    T_o0.xyz = T_r0.xxx + T_r0.yzw;
    T_o0.w = 1.0;

    return T_o0;
}
