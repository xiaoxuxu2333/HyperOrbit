// CameraFilterPack_Drawing_Manga_Flash_Color_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Drawing_Manga_Flash_Color_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[7]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[7]; };

float4 FX_CameraFilterPack_Drawing_Manga_Flash_Color_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    T_r0.y = (-cb0[2].w);
    T_r0.x = (-cb0[3].x);
    T_r0.zw = v0.xy * cb0[6].xy + cb0[6].zw;
    T_r0.xy = T_r0.xy + float2(T_r0.w, T_r0.z);
    T_r1.xyzw = t0.Sample(s0, T_r0.zw);
    T_r0.z = max(abs(T_r0.y), abs(T_r0.x));
    T_r0.z = 1.0 / T_r0.z;
    T_r0.w = min(abs(T_r0.y), abs(T_r0.x));
    T_r0.z = T_r0.z * T_r0.w;
    T_r0.w = T_r0.z * T_r0.z;
    T_r2.x = T_r0.w * 0.020835 + -0.085133;
    T_r2.x = T_r0.w * T_r2.x + 0.180141;
    T_r2.x = T_r0.w * T_r2.x + -0.330299;
    T_r0.w = T_r0.w * T_r2.x + 0.999866;
    T_r2.x = T_r0.w * T_r0.z;
    T_r2.x = T_r2.x * -2.0 + 1.570796;
    T_r2.y = abs(T_r0.y) < abs(T_r0.x) ? 1.0 : 0.0;
    T_r2.x = asfloat(asint(T_r2.y) & asint(T_r2.x));
    T_r0.z = T_r0.z * T_r0.w + T_r2.x;
    T_r0.w = T_r0.y < (-T_r0.y) ? 1.0 : 0.0;
    T_r0.w = asfloat(asint(T_r0.w) & asint(-3.1415927410125732));
    T_r0.z = T_r0.w + T_r0.z;
    T_r0.w = min(T_r0.y, T_r0.x);
    T_r0.w = T_r0.w < (-T_r0.w) ? 1.0 : 0.0;
    T_r2.x = max(T_r0.y, T_r0.x);
    T_r0.x = dot(T_r0.xy, T_r0.xy);
    T_r0.x = sqrt(T_r0.x);
    T_r0.y = T_r2.x >= (-T_r2.x) ? 1.0 : 0.0;
    T_r0.y = asfloat(asint(T_r0.y) & asint(T_r0.w));
    T_r0.y = T_r0.y != 0 ? (-T_r0.z) : T_r0.z;
    T_r0.y = cb0[2].y * 3.141593 + T_r0.y;
    T_r0.z = cb0[2].y * 6.283185;
    T_r0.y = T_r0.y / T_r0.z;
    T_r0.y = T_r0.y * 700.0;
    T_r0.z = cb0[2].z * cb0[2].x;
    T_r0.yz = round(T_r0.yz);
    T_r0.z = T_r0.z / cb0[2].z;
    T_r0.z = max(T_r0.z, 0.1);
    T_r0.y = T_r0.z * T_r0.y;
    T_r0.yz = float2(T_r0.y, T_r0.x) * float2(0.001429, 1.414214);
    T_r0.y = dot(T_r0.yy, float2(12.9898, 78.233002));
    T_r0.y = sin(T_r0.y);
    T_r0.y = T_r0.y * 43758.546875;
    T_r0.y = frac(T_r0.y);
    T_r0.y = T_r0.y * 0.7 + 0.3;
    T_r0.x = T_r0.x * 1.414214 + (-T_r0.y);
    T_r0.y = T_r0.y < T_r0.z ? 1.0 : 0.0;
    T_r0.x = abs(T_r0.x);
    T_r0.x = asfloat(asint(T_r0.x) & asint(T_r0.y));
    T_r0.x = T_r0.x * cb0[3].y;
    T_r2.xyzw = (-T_r1.xyzw) + cb0[4].xyzw;
    T_o0.xyzw = T_r0.xxxx * T_r2.xyzw + T_r1.xyzw;

    return T_o0;
}
