// raw_glitch2_p1_t —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_glitch2_p1_t.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_glitch2_p1_t(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.xyzw = t0.Sample(s0, float2(0.5, 0.5));
    T_r0.y = T_r0.x < 1.0 ? 1.0 : 0.0;
    T_r0.zw = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r1.xyzw = float4(T_r0.z, T_r0.w, T_r0.z, T_r0.w) + float4(100.050003, -0.5, -0.5, -0.5);
    T_r2.xyzw = t0.Sample(s0, T_r0.zw);
    T_r3.xyzw = float4(T_r1.z, T_r1.w, T_r1.z, T_r1.w) * float4(500000.0, 500000.0, 4.5e-05, 4.5e-05);
    T_r0.yz = T_r0.yy != 0 ? T_r3.zw : T_r1.zw;
    T_r4.xyzw = T_r0.xxxx < float4(0.2, 0.4, 0.6, 0.8) ? 1.0 : 0.0;
    T_r0.yz = T_r4.ww != 0 ? T_r3.xy : T_r0.yz;
    T_r3.xyzw = T_r1.xyzw * float4(5e-05, 5e-05, 0.00045, 0.00045);
    T_r0.yz = T_r4.zz != 0 ? T_r3.zw : T_r0.yz;
    T_r0.yz = T_r4.yy != 0 ? T_r3.xy : T_r0.yz;
    T_r1.xy = T_r4.xx != 0 ? T_r1.zw : T_r0.yz;
    T_r1.zw = float2(0.25, 0.35);
    T_r3.xyzw = t0.Sample(s0, float2(T_r1.x, T_r1.z));
    T_r4.xyzw = t0.Sample(s0, float2(T_r1.x, T_r1.w));
    T_r0.y = sin(T_r4.x);
    T_r0.z = log2(T_r3.x);
    T_r0.z = T_r0.z * 6.931472;
    T_r0.z = sin(T_r0.z);
    T_r0.z = T_r0.z * 200.0;
    T_r1.yz = T_r0.zz * T_r1.xy;
    T_r0.z = cos(T_r0.x);
    T_r3.xyz = T_r0.xxx * float3(179.0, 2.25, 0.8468);
    T_r0.x = T_r1.z * 40005.0 + T_r0.z;
    T_r0.x = sin(T_r0.x);
    T_r0.x = T_r0.y * T_r0.x + T_r1.y;
    T_r0.y = T_r0.y < 0.5 ? 1.0 : 0.0;
    T_r1.x = T_r0.y != 0 ? T_r0.x : T_r1.y;
    T_r0.x = sin(T_r3.x);
    T_r0.yw = cos(T_r3.yy);
    T_r1.xy = T_r0.xx * float2(T_r1.x, T_r1.z);
    T_r1.zw = frac(T_r1.xy);
    T_r1.xy = round(T_r1.xy);
    T_r0.x = T_r1.y * 59.0 + T_r1.x;
    T_r1.xy = T_r1.zw * T_r1.zw;
    T_r1.zw = (-T_r1.zw) * float2(2.0, 2.0) + float2(3.0, 3.0);
    T_r1.xy = T_r1.zw * T_r1.xy;
    T_r3.xyz = T_r0.xxx + float3(1.0, 59.0, 60.0);
    T_r0.x = sin(T_r0.x);
    T_r0.xyw = float3(T_r0.x, T_r0.y, T_r0.w) * float3(43812.175781, 0.4, 0.8);
    T_r0.x = frac(T_r0.x);
    T_r3.xyz = sin(T_r3.xyz);
    T_r3.xyz = T_r3.xyz * float3(43812.175781, 43812.175781, 43812.175781);
    T_r3.xyz = frac(T_r3.xyz);
    T_r1.z = (-T_r3.y) + T_r3.z;
    T_r1.z = T_r1.x * T_r1.z + T_r3.y;
    T_r1.w = (-T_r0.x) + T_r3.x;
    T_r0.x = T_r1.x * T_r1.w + T_r0.x;
    T_r1.x = (-T_r0.x) + T_r1.z;
    T_r0.x = T_r1.y * T_r1.x + T_r0.x;
    T_r0.yw = T_r0.xx * float2(6.2384, 6.2384) + float2(T_r0.y, T_r0.w);
    T_r0.x = T_r0.z * T_r0.x;
    T_r0.x = T_r0.x * 6.238;
    T_r0.x = sin(T_r0.x);
    T_r0.x = T_r0.x * 43812.175781;
    T_r1.x = frac(T_r0.x);
    T_r0.xy = sin(float2(T_r0.y, T_r0.w));
    T_r0.xy = T_r0.xy * float2(43812.175781, 43812.175781);
    T_r1.yz = frac(T_r0.xy);
    T_r0.xyz = T_r1.xyz * T_r2.xyz + (-T_r2.xyz);
    T_o0.xyz = cb0[2].yyy * T_r0.xyz + T_r2.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
