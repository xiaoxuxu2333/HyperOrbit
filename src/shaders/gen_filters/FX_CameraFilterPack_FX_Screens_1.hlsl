// CameraFilterPack_FX_Screens_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_FX_Screens_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[7]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[7]; };

float4 FX_CameraFilterPack_FX_Screens_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.xy = v0.xy * cb0[6].xy + cb0[6].zw;
    T_r0.zw = T_r0.xy * cb0[2].yy;
    T_r0.zw = round(T_r0.zw);
    T_r1.x = T_r0.x * cb0[2].y + (-T_r0.z);
    T_r0.zw = T_r0.zw / cb0[2].yy;
    T_r2.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.xyzw = t0.Sample(s0, T_r0.xy);
    T_r1.x = T_r1.x + -0.5;
    T_r3.x = (-cb0[2].w);
    T_r3.y = (-cb0[3].x);
    T_r1.xy = T_r1.xx * T_r1.xx + T_r3.xy;
    T_r1.x = dot(T_r1.xy, T_r1.xy);
    T_r1.x = T_r1.x * 12.0;
    T_r1.x = min(T_r1.x, 1.0);
    T_r1.x = (-T_r1.x) * T_r1.x + 1.0;
    T_r1.y = T_r2.y + T_r2.x;
    T_r1.y = T_r2.z + T_r1.y;
    T_r1.y = cb0[2].x * cb0[2].z + T_r1.y;
    T_r1.z = round(T_r1.y);
    T_r1.y = (-T_r1.z) + T_r1.y;
    T_r1.y = (-T_r1.y) + 1.0;
    T_r1.y = T_r1.y * 3.0 + -1.8;
    T_r1.y = max(T_r1.y, 0.1);
    T_r1.y = min(T_r1.y, 2.0);
    T_r1.x = T_r1.x * T_r1.y;
    T_r1.yz = float2(1.0, 1.1);
    T_r2.xyzw = float4(T_r1.x, T_r1.x, T_r1.x, T_r1.y) * cb0[4].xyzw;
    T_o0.xyzw = T_r2.xyzw * float4(T_r1.z, T_r1.z, T_r1.z, T_r1.x) + T_r0.xyzw;

    return T_o0;
}
