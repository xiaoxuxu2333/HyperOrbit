// CameraFilterPack_FX_Hexagon_Black_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_FX_Hexagon_Black_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_CameraFilterPack_FX_Hexagon_Black_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    T_r0.xy = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r0.zw = T_r0.xy * cb0[3].xy;
    T_r1.x = cb0[3].x * cb0[4].x;
    T_r1.yzw = T_r1.xxx * float3(0.010825, 0.009375, 0.010825);
    T_r2.xyz = float3(T_r0.w, T_r0.z, T_r0.w) / float3(T_r1.z, T_r1.y, T_r1.z);
    T_r0.zw = T_r2.yz >= (-T_r2.yz) ? 1.0 : 0.0;
    T_r3.xy = frac(abs(T_r2.yz));
    T_r2.xyz = round(T_r2.xyz);
    T_r0.zw = T_r0.zw != 0 ? T_r3.xy : (-T_r3.xy);
    T_r0.zw = float2(T_r1.w, T_r1.z) * T_r0.zw;
    T_r1.yz = T_r1.xx * float2(0.003125, 0.005413);
    T_r1.w = T_r1.y / T_r1.z;
    T_r3.x = T_r0.z * T_r1.w;
    T_r1.y = T_r0.z * T_r1.w + (-T_r1.y);
    T_r1.y = T_r0.w < T_r1.y ? 1.0 : 0.0;
    T_r3.yz = T_r1.xx * float2(0.003125, 0.00625) + (-T_r3.xx);
    T_r1.w = T_r0.w < T_r3.x ? 1.0 : 0.0;
    T_r3.xy = T_r0.ww < T_r3.yz ? 1.0 : 0.0;
    T_r0.z = T_r1.z < T_r0.z ? 1.0 : 0.0;
    T_r4.xyzw = float4(T_r2.y, T_r2.z, T_r2.y, T_r2.z) + float4(-1.0, -1.0, -1.0, 0.0);
    T_r5.z = T_r3.y != 0 ? T_r4.y : T_r2.z;
    T_r5.xy = T_r2.yz + float2(0.0, -1.0);
    T_r3.yz = T_r1.ww != 0 ? T_r5.xy : T_r4.zw;
    T_r0.zw = T_r0.zz != 0 ? float2(T_r5.x, T_r5.z) : T_r3.yz;
    T_r2.w = T_r1.y != 0 ? T_r4.y : T_r2.z;
    T_r1.yw = T_r3.xx != 0 ? T_r4.xy : float2(T_r2.y, T_r2.w);
    T_r2.x = T_r2.x * 0.5;
    T_r2.y = T_r2.x >= (-T_r2.x) ? 1.0 : 0.0;
    T_r2.x = frac(abs(T_r2.x));
    T_r2.x = T_r2.y != 0 ? T_r2.x : (-T_r2.x);
    T_r2.x = 0.0 < T_r2.x ? 1.0 : 0.0;
    T_r0.zw = T_r2.xx != 0 ? float2(T_r1.y, T_r1.w) : T_r0.zw;
    T_r1.y = T_r0.w * 0.5;
    T_r1.w = T_r1.y >= (-T_r1.y) ? 1.0 : 0.0;
    T_r1.y = frac(abs(T_r1.y));
    T_r1.y = T_r1.w != 0 ? T_r1.y : (-T_r1.y);
    T_r1.y = dot(T_r1.yy, T_r1.zz);
    T_r0.z = dot(T_r0.zz, T_r1.zz);
    T_r2.x = (-T_r1.y) + T_r0.z;
    T_r0.z = T_r1.x * 0.009375;
    T_r2.y = T_r0.z * T_r0.w;
    T_r0.zw = T_r1.xx * float2(0.010825, 0.00625) + T_r2.xy;
    T_r0.xy = (-T_r0.xy) * cb0[3].xy + T_r0.zw;
    T_r0.zw = T_r0.zw / cb0[3].xy;
    T_r2.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.y = dot(abs(T_r0.xy), float2(0.5, 0.866025));
    T_r0.x = max(abs(T_r0.x), T_r0.y);
    T_r0.y = T_r1.x * 0.00625 + -1.0;
    T_r0.z = T_r1.x * 0.00625 + (-T_r0.y);
    T_r0.x = T_r0.x * 1.154701 + (-T_r0.y);
    T_r0.y = 1.0 / T_r0.z;
    T_r0.x = saturate(T_r0.y * T_r0.x);
    T_r0.y = T_r0.x * -2.0 + 3.0;
    T_r0.x = T_r0.x * T_r0.x;
    T_r0.x = (-T_r0.y) * T_r0.x + 1.0;
    T_o0.xyz = T_r0.xxx * T_r2.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
