// CameraFilterPack_Drawing_Curve_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Drawing_Curve_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_CameraFilterPack_Drawing_Curve_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    T_r0.xyz = float3(v0.x, v0.y, v0.x) * float3(cb0[4].x, cb0[4].y, cb0[4].x) + float3(cb0[4].z, cb0[4].w, cb0[4].z);
    T_r1.xyz = float3(T_r0.y, T_r0.y, T_r0.z) * float3(0.7071, -10.0, 10.0);
    T_r0.w = T_r0.z * -0.7071 + (-T_r1.x);
    T_r1.xyz = sin(float3(T_r1.y, T_r1.z, T_r1.y));
    T_r0.w = T_r0.w * 10.0;
    T_r0.w = sin(T_r0.w);
    T_r1.w = dot(float2(T_r0.z, T_r0.y), float2(0.7071, -0.7071));
    T_r1.w = cb0[2].y * 0.000195 + T_r1.w;
    T_r0.w = (-T_r0.w) * 0.03 + T_r1.w;
    T_r2.xyz = cb0[2].yyy * float3(0.001953, 0.000391, 0.000781);
    T_r0.w = T_r0.w / T_r2.x;
    T_r1.w = T_r0.w >= (-T_r0.w) ? 1.0 : 0.0;
    T_r0.w = frac(abs(T_r0.w));
    T_r0.w = T_r1.w != 0 ? (-T_r0.w) : T_r0.w;
    T_r0.w = T_r2.x * T_r0.w;
    T_r1.w = cb0[2].y * 0.000391 + (-T_r0.w);
    T_r0.w = T_r0.w < T_r2.y ? 1.0 : 0.0;
    T_r1.w = T_r1.w / T_r2.y;
    T_r1.w = T_r1.w + -0.5;
    T_r1.w = T_r1.w * 0.333333;
    T_r1.w = abs(T_r1.w) + 0.833333;
    T_r1.w = min(T_r1.w, 1.0);
    T_r3.xyzw = t0.Sample(s0, float2(T_r0.z, T_r0.y));
    T_r2.y = dot(float3(T_r3.x, T_r3.z, T_r3.y), float3(0.3, 0.3, 0.4));
    T_r3.xyzw = T_r2.yyyy < float4(0.75, 0.63, 0.51, 0.39) ? 1.0 : 0.0;
    T_r2.yw = T_r2.yy < float2(0.27, 0.15) ? 1.0 : 0.0;
    T_r0.w = asfloat(asint(T_r0.w) & asint(T_r3.x));
    T_r0.w = T_r0.w != 0 ? 1.0 : T_r1.w;
    T_r4.xy = cb0[2].yy * float2(0.000391, 0.000781) + float2(T_r0.z, T_r0.y);
    T_r0.xyz = cb0[2].yyy * float3(0.000586, 0.000977, 0.001172) + T_r0.xyz;
    T_r0.xyz = (-T_r1.xyz) * float3(0.03, 0.03, 0.03) + T_r0.xyz;
    T_r1.xy = (-T_r1.xy) * float2(0.03, 0.03) + T_r4.xy;
    T_r1.xy = T_r1.xy / T_r2.xx;
    T_r0.xyz = T_r0.xyz / T_r2.xxx;
    T_r1.zw = T_r1.xy >= (-T_r1.xy) ? 1.0 : 0.0;
    T_r1.xy = frac(abs(T_r1.xy));
    T_r1.xy = T_r1.zw != 0 ? (-T_r1.xy) : T_r1.xy;
    T_r1.xy = T_r2.xx * T_r1.xy;
    T_r1.z = cb0[2].y * 0.000781 + (-T_r1.x);
    T_r1.z = T_r1.z / T_r2.z;
    T_r1.z = T_r1.z + -0.5;
    T_r1.z = T_r1.z * 1.666667;
    T_r1.z = abs(T_r1.z) + 0.166667;
    T_r1.z = min(T_r0.w, T_r1.z);
    T_r1.x = T_r1.x < T_r2.z ? 1.0 : 0.0;
    T_r1.x = asfloat(asint(T_r3.y) & asint(T_r1.x));
    T_r0.w = T_r1.x != 0 ? T_r0.w : T_r1.z;
    T_r1.xzw = T_r0.xyz >= (-T_r0.xyz) ? 1.0 : 0.0;
    T_r0.xyz = frac(abs(T_r0.xyz));
    T_r0.xyz = float3(T_r1.x, T_r1.z, T_r1.w) != 0 ? (-T_r0.xyz) : T_r0.xyz;
    T_r0.xyz = T_r2.xxx * T_r0.xyz;
    T_r1.x = cb0[2].y * 0.001172 + (-T_r0.x);
    T_r1.zw = cb0[2].yy * float2(0.001172, 0.001563);
    T_r1.x = T_r1.x / T_r1.z;
    T_r1.x = T_r1.x + -0.5;
    T_r1.x = T_r1.x + T_r1.x;
    T_r1.x = min(T_r0.w, abs(T_r1.x));
    T_r0.x = T_r0.x < T_r1.z ? 1.0 : 0.0;
    T_r0.x = asfloat(asint(T_r3.z) & asint(T_r0.x));
    T_r0.x = T_r0.x != 0 ? T_r0.w : T_r1.x;
    T_r0.w = cb0[2].y * 0.001563 + (-T_r1.y);
    T_r1.x = T_r1.y < T_r1.w ? 1.0 : 0.0;
    T_r0.w = T_r0.w / T_r1.w;
    T_r0.w = T_r0.w + -0.5;
    T_r0.w = T_r0.w * 2.5;
    T_r0.w = abs(T_r0.w) + -0.25;
    T_r0.w = min(T_r0.x, T_r0.w);
    T_r1.x = asfloat(asint(T_r3.w) & asint(T_r1.x));
    T_r0.x = T_r1.x != 0 ? T_r0.x : T_r0.w;
    T_r0.w = cb0[2].y * 0.001953 + (-T_r0.y);
    T_r0.w = T_r0.w / T_r2.x;
    T_r0.y = T_r0.y < T_r2.x ? 1.0 : 0.0;
    T_r0.y = asfloat(asint(T_r2.y) & asint(T_r0.y));
    T_r0.w = T_r0.w + -0.5;
    T_r0.w = T_r0.w * 3.333333;
    T_r0.w = abs(T_r0.w) + -0.666667;
    T_r0.w = min(T_r0.x, T_r0.w);
    T_r0.x = T_r0.y != 0 ? T_r0.x : T_r0.w;
    T_r0.y = cb0[2].y * 0.002344 + (-T_r0.z);
    T_r0.w = cb0[2].y * 0.002344;
    T_r0.y = T_r0.y / T_r0.w;
    T_r0.z = T_r0.z < T_r0.w ? 1.0 : 0.0;
    T_r0.z = asfloat(asint(T_r2.w) & asint(T_r0.z));
    T_r0.y = T_r0.y + -0.5;
    T_r0.y = T_r0.y * 5.0;
    T_r0.y = abs(T_r0.y) + -1.5;
    T_r0.y = min(T_r0.x, T_r0.y);
    T_o0.xyz = T_r0.zzz != 0 ? T_r0.xxx : T_r0.yyy;
    T_o0.w = 1.0;

    return T_o0;
}
