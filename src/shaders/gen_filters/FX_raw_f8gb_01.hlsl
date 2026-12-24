// raw_f8gb_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_f8gb_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[4]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[4]; };

float4 FX_raw_f8gb_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    T_r0.x = round(cb0[2].x);
    T_r0.x = sin(T_r0.x);
    T_r0.x = frac(T_r0.x);
    T_r1.xyzw = float4(v0.x, v0.y, v0.x, v0.y) * float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y) + float4(cb0[3].z, cb0[3].w, cb0[3].z, cb0[3].w);
    T_r0.xy = T_r1.zw * float2(0.5, 0.5) + T_r0.xx;
    T_r0.z = dot(T_r0.xy, float2(17.0, 0.1));
    T_r0.x = T_r0.y * 13.0 + T_r0.x;
    T_r0.xy = sin(float2(T_r0.x, T_r0.z));
    T_r0.x = abs(T_r0.x) + 0.1;
    T_r0.y = T_r0.y * 10000.0;
    T_r0.x = T_r0.x * T_r0.y;
    T_r0.x = frac(T_r0.x);
    T_r2.z = 1000.0;
    T_r0.yz = T_r1.xy * float2(1.0, 1.0);
    T_r0.w = T_r1.w + T_r1.z;
    T_r1.xyzw = t0.Sample(s0, T_r0.yz);
    T_r1.xyz = T_r1.xyz + cb0[2].www;
    T_r3.xyz = T_r1.xyz * T_r1.xyz;
    T_r4.xyz = T_r1.xyz * T_r3.xyz + float3(-2.7e-05, -0.004096, -0.035937);
    T_r0.y = dot(T_r4.xyz, T_r4.xyz);
    T_r2.y = min(T_r0.y, 1000.0);
    T_r0.y = T_r0.y < 1000.0 ? 1.0 : 0.0;
    T_r4.xyz = asfloat(asint(T_r0.yyy) & asint(float3(0.029999999329447746, 0.1599999964237213, 0.33000001311302185)));
    T_r5.xyz = T_r1.xyz * T_r3.xyz + float3(-0.002197, -0.079507, -0.050653);
    T_r2.x = dot(T_r5.xyz, T_r5.xyz);
    T_r0.y = T_r2.x < T_r2.y ? 1.0 : 0.0;
    T_r2.yz = T_r0.yy != 0 ? T_r2.yz : T_r2.xy;
    T_r5.xyz = T_r1.xyz * T_r3.xyz + float3(-0.103823, -0.328509, -0.074088);
    T_r1.xyz = T_r1.xyz * T_r3.xyz + float3(-0.314432, -0.493039, -0.019683);
    T_r1.x = dot(T_r1.xyz, T_r1.xyz);
    T_r2.x = dot(T_r5.xyz, T_r5.xyz);
    T_r0.z = T_r2.x < T_r2.y ? 1.0 : 0.0;
    T_r1.yz = T_r0.zz != 0 ? T_r2.yz : T_r2.xy;
    T_r1.w = T_r1.x < T_r1.y ? 1.0 : 0.0;
    T_r1.xy = T_r1.ww != 0 ? T_r1.yz : T_r1.xy;
    T_r1.x = T_r1.y + T_r1.x;
    T_r1.x = T_r1.y / T_r1.x;
    T_r0.x = T_r0.x * 0.75 + T_r1.x;
    T_r1.x = T_r0.w * 0.5;
    T_r1.x = round(T_r1.x);
    T_r0.w = (-T_r1.x) * 2.0 + T_r0.w;
    T_r0.x = T_r0.x < T_r0.w ? 1.0 : 0.0;
    T_r1.xyz = asfloat(asint(T_r4.xyz) & asint(T_r0.yyy));
    T_r2.xyz = T_r0.yyy != 0 ? T_r4.xyz : float3(0.13, 0.43, 0.37);
    T_r1.xyz = T_r0.zzz != 0 ? T_r1.xyz : T_r2.xyz;
    T_r0.yzw = T_r0.zzz != 0 ? T_r2.xyz : float3(0.47, 0.69, 0.42);
    T_r1.xyz = T_r1.www != 0 ? T_r1.xyz : T_r0.yzw;
    T_r0.yzw = T_r1.www != 0 ? T_r0.yzw : float3(0.68, 0.79, 0.27);
    T_r0.xyz = T_r0.xxx != 0 ? T_r0.yzw : T_r1.xyz;
    T_r0.w = T_r0.x == 0.0 ? 1.0 : 0.0;
    T_o0.xyz = T_r0.www != 0 ? T_r0.xyz : float3(0.03, 0.16, 0.33);
    T_o0.w = 1.0;

    return T_o0;
}
