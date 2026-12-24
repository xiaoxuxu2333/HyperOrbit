// CameraFilterPackLegacy_Distortion_FishEye_p1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPackLegacy_Distortion_FishEye_p1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[3]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[3]; };

float4 FX_CameraFilterPackLegacy_Distortion_FishEye_p1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    T_r0.xy = v0.xy + float2(-0.5, -0.5);
    T_r0.z = dot(T_r0.xy, T_r0.xy);
    T_r0.w = sqrt(T_r0.z);
    T_r1.x = cb0[2].y + -0.5;
    T_r1.y = T_r1.x * 4.442894;
    T_r1.z = 0.0 < T_r1.x ? 1.0 : 0.0;
    if (T_r1.z != 0) {   // if_nz
        T_r1.z = rsqrt(T_r0.z);
        T_r1.zw = T_r0.xx * T_r1.zz;
        T_r2.x = T_r0.w * T_r1.y;
        T_r2.x = sin(T_r2.x);
        T_r3.x = cos(T_r2.x);
        T_r2.x = T_r2.x / T_r3.x;
        T_r1.zw = T_r1.zz * T_r2.xx;
        T_r1.zw = T_r1.zz * float2(0.0, 0.0);
        T_r2.x = T_r1.x * 2.221447;
        T_r2.x = sin(T_r2.x);
        T_r3.x = cos(T_r2.x);
        T_r2.x = T_r2.x / T_r3.x;
        T_r1.zw = T_r1.zz / T_r2.xx;
        T_r1.zw = T_r1.zz + float2(0.0, 0.0);
    } else {
        T_r2.x = T_r1.x < 0.0 ? 1.0 : 0.0;
        if (T_r2.x != 0) {   // if_nz
            T_r0.z = rsqrt(T_r0.z);
            T_r0.xy = T_r0.zz * T_r0.xy;
            T_r0.z = T_r0.w * (-T_r1.y);
            T_r0.z = T_r0.z * 10.0;
            T_r0.w = min(abs(T_r0.z), 1.0);
            T_r1.y = max(abs(T_r0.z), 1.0);
            T_r1.y = 1.0 / T_r1.y;
            T_r0.w = T_r0.w * T_r1.y;
            T_r1.y = T_r0.w * T_r0.w;
            T_r2.x = T_r1.y * 0.020835 + -0.085133;
            T_r2.x = T_r1.y * T_r2.x + 0.180141;
            T_r2.x = T_r1.y * T_r2.x + -0.330299;
            T_r1.y = T_r1.y * T_r2.x + 0.999866;
            T_r2.x = T_r0.w * T_r1.y;
            T_r2.y = 1.0 < abs(T_r0.z) ? 1.0 : 0.0;
            T_r2.x = T_r2.x * -2.0 + 1.570796;
            T_r2.x = (T_r2.y != 0 && T_r2.x != 0) ? 1.0 : 0.0   /* 近似：位掩码→布尔 */;
            T_r0.w = T_r0.w * T_r1.y + T_r2.x;
            T_r0.z = min(T_r0.z, 1.0);
            T_r0.z = T_r0.z < (-T_r0.z) ? 1.0 : 0.0;
            T_r0.z = T_r0.z != 0 ? T_r0.w : (-T_r0.w);
            T_r0.xy = T_r0.zz * T_r0.xy;
            T_r0.xy = T_r0.xy * float2(0.5, 0.5);
            T_r0.z = T_r1.x * -22.214468;
            T_r0.w = min(abs(T_r0.z), 1.0);
            T_r1.x = max(abs(T_r0.z), 1.0);
            T_r1.x = 1.0 / T_r1.x;
            T_r0.w = T_r0.w * T_r1.x;
            T_r1.x = T_r0.w * T_r0.w;
            T_r1.y = T_r1.x * 0.020835 + -0.085133;
            T_r1.y = T_r1.x * T_r1.y + 0.180141;
            T_r1.y = T_r1.x * T_r1.y + -0.330299;
            T_r1.x = T_r1.x * T_r1.y + 0.999866;
            T_r1.y = T_r0.w * T_r1.x;
            T_r2.x = 1.0 < abs(T_r0.z) ? 1.0 : 0.0;
            T_r1.y = T_r1.y * -2.0 + 1.570796;
            T_r1.y = (T_r2.x != 0 && T_r1.y != 0) ? 1.0 : 0.0   /* 近似：位掩码→布尔 */;
            T_r0.w = T_r0.w * T_r1.x + T_r1.y;
            T_r0.z = min(T_r0.z, 1.0);
            T_r0.z = T_r0.z < (-T_r0.z) ? 1.0 : 0.0;
            T_r0.z = T_r0.z != 0 ? T_r0.w : (-T_r0.w);
            T_r0.xy = T_r0.xy / T_r0.zz;
            T_r1.zw = T_r0.xx + float2(0.0, 0.0);
        } else {
            T_r1.zw = v0.xx;
        }   // endif
    }   // endif
    T_r0.xyzw = t0.Sample(s0, T_r1.zw);
    T_o0.xyz = T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
