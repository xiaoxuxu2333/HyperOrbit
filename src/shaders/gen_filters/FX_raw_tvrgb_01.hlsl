// raw_tvrgb_01 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_tvrgb_01.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_raw_tvrgb_01(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.xyz = float3(v0.y, v0.x, v0.x) * float3(cb0[4].y, cb0[4].x, cb0[4].x) + float3(cb0[4].w, cb0[4].z, cb0[4].z);
    T_r0.xyz = T_r0.xyz * float3(cb0[3].y, cb0[3].x, cb0[3].x);
    T_r0.w = cb0[2].y * 6.0;
    T_r0.xyz = T_r0.xyz / T_r0.www;
    T_r1.xyz = T_r0.xyz >= (-float3(T_r0.x, T_r0.z, T_r0.z)) ? 1.0 : 0.0;
    T_r2.xyz = frac(abs(float3(T_r0.x, T_r0.z, T_r0.z)));
    T_r0.xy = round(float2(T_r0.z, T_r0.x));
    T_r0.xy = T_r0.ww * T_r0.xy;
    T_r0.xy = T_r0.xy / cb0[3].xy;
    T_r3.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.xyz = T_r1.xyz != 0 ? T_r2.xyz : (-float3(T_r2.x, T_r2.z, T_r2.z));
    T_r0.xyz = T_r0.www * T_r0.xyz;
    T_r0.xyz = T_r0.xyz < float3(5.0, 2.0, 4.0) ? 1.0 : 0.0;
    T_r1.xz = float2(0.0, 0.0);
    T_r2.y = 0.0;
    T_r1.y = T_r3.y;
    T_r2.z = T_r3.z;
    T_r1.yz = T_r0.zz != 0 ? T_r1.yz : T_r2.yz;
    T_r3.yz = float2(0.0, 0.0);
    T_r0.yzw = T_r0.yyy != 0 ? T_r3.xyz : T_r1.xyz;
    T_o0.xyz = asfloat(asint(T_r0.yzw) & asint(T_r0.xxx));
    T_o0.w = 1.0;

    return T_o0;
}
