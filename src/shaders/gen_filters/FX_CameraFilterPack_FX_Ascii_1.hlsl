// CameraFilterPack_FX_Ascii_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_FX_Ascii_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[5]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[5]; };

float4 FX_CameraFilterPack_FX_Ascii_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.xy = v0.xy * cb0[4].xy + cb0[4].zw;
    T_r0.xy = T_r0.xy * cb0[3].xy;
    T_r0.z = cb0[2].z * 8.0;
    T_r1.xy = T_r0.xy / T_r0.zz;
    T_r0.xy = T_r0.xy * float2(0.125, 0.125);
    T_r1.xy = round(T_r1.xy);
    T_r0.zw = T_r0.zz * T_r1.xy;
    T_r0.zw = T_r0.zw / cb0[3].xy;
    T_r1.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.z = T_r1.z + T_r1.x;
    T_r0.z = T_r0.z / cb0[2].y;
    T_r2.xyzw = float4(0.2, 0.3, 0.4, 0.5) < T_r0.zzzz ? 1.0 : 0.0;
    T_r3.xyz = float3(0.6, 0.7, 0.8) < T_r0.zzz ? 1.0 : 0.0;
    T_r0.z = T_r2.x != 0 ? 65600.0 : 65536.0;
    T_r0.z = T_r2.y != 0 ? 332772.0 : T_r0.z;
    T_r0.z = T_r2.z != 0 ? 15255086.0 : T_r0.z;
    T_r0.z = T_r2.w != 0 ? 23385164.0 : T_r0.z;
    T_r0.z = T_r3.x != 0 ? 15252014.0 : T_r0.z;
    T_r0.z = T_r3.y != 0 ? 13199452.0 : T_r0.z;
    T_r0.z = T_r3.z != 0 ? 11512810.0 : T_r0.z;
    T_r2.xy = T_r0.xy >= (-T_r0.xy) ? 1.0 : 0.0;
    T_r0.xy = frac(abs(T_r0.xy));
    T_r0.xy = T_r2.xy != 0 ? T_r0.xy : (-T_r0.xy);
    T_r0.xy = T_r0.xy * float2(2.0, 2.0) + float2(-1.0, -1.0);
    T_r0.xy = T_r0.xy * float2(4.0, -4.0) + float2(2.5, 2.5);
    T_r0.xy = round(T_r0.xy);
    T_r0.w = T_r0.y * 5.0 + T_r0.x;
    T_r0.w = exp2(T_r0.w);
    T_r0.z = T_r0.z / T_r0.w;
    T_r0.z = T_r0.z * 0.5;
    T_r0.w = T_r0.z >= (-T_r0.z) ? 1.0 : 0.0;
    T_r0.z = frac(T_r0.z);
    T_r0.z = T_r0.w != 0 ? T_r0.z : (-T_r0.z);
    T_r0.z = T_r0.z + T_r0.z;
    T_r0.z = asfloat((int)(T_r0.z));
    T_r0.z = (asint(T_r0.z) == 1) ? 1.0 : 0.0;
    T_r2.xy = max(T_r0.xy, float2(0.0, 0.0));
    T_r2.xy = min(T_r2.xy, float2(4.0, 4.0));
    T_r0.xy = T_r0.xy == T_r2.xy ? 1.0 : 0.0;
    T_r0.x = asfloat(asint(T_r0.y) & asint(T_r0.x));
    T_r0.x = asfloat(asint(T_r0.z) & asint(T_r0.x));
    T_r0.x = asfloat(asint(T_r0.x) & asint(1.0));
    T_r0.xyz = T_r1.xyz * T_r0.xxx + (-T_r1.xyz);
    T_o0.xyz = cb0[2].zzz * T_r0.xyz + T_r1.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
