// CameraFilterPack_Drawing_NewCellShading_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\CameraFilterPack_Drawing_NewCellShading_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[6]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[6]; };

float4 FX_CameraFilterPack_Drawing_NewCellShading_1(float4 v0)
{
    float4 T_o0;
    float4 T_r0;
    float4 T_r1;
    float4 T_r2;
    float4 T_r3;
    float4 T_r4;
    float4 T_r5;
    float4 T_r6;
    float4 T_r7;
    T_r0.xy = v0.xy * cb0[5].xy + cb0[5].zw;
    T_r1.xy = T_r0.xy * cb0[3].xy;
    T_r2.xyzw = float4(T_r0.x, T_r0.y, T_r0.y, T_r0.x) * float4(cb0[3].x, cb0[3].y, cb0[3].y, cb0[3].x) + float4(-1.0, -1.0, 1.0, 1.0);
    T_r3.xyzw = float4(T_r2.x, T_r2.y, T_r2.x, T_r2.z) / float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y);
    T_r4.xyzw = t0.SampleLevel(s0, T_r3.xy, 0.0);
    T_r1.zw = T_r0.xx * cb0[3].xx + float2(-1.0, 1.0);
    T_r5.xyzw = float4(T_r1.z, T_r1.y, T_r1.w, T_r1.y) / float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y);
    T_r6.xyzw = t0.SampleLevel(s0, T_r5.xy, 0.0);
    T_r0.z = (-T_r6.x) * 2.0 + (-T_r4.x);
    T_r3.xyzw = t0.SampleLevel(s0, T_r3.zw, 0.0);
    T_r0.z = T_r0.z + (-T_r3.x);
    T_r2.xyzw = float4(T_r2.w, T_r2.y, T_r2.w, T_r2.z) / float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y);
    T_r6.xyzw = t0.SampleLevel(s0, T_r2.xy, 0.0);
    T_r0.z = T_r0.z + T_r6.x;
    T_r5.xyzw = t0.SampleLevel(s0, T_r5.zw, 0.0);
    T_r0.z = T_r5.x * 2.0 + T_r0.z;
    T_r2.xyzw = t0.SampleLevel(s0, T_r2.zw, 0.0);
    T_r5.x = T_r0.z + T_r2.x;
    T_r0.xyzw = float4(T_r0.x, T_r0.y, T_r0.x, T_r0.y) * float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y) + float4(0.0, -1.0, 0.0, 1.0);
    T_r0.xyzw = T_r0.xyzw / float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y);
    T_r7.xyzw = t0.SampleLevel(s0, T_r0.xy, 0.0);
    T_r0.x = T_r7.x * 2.0 + T_r4.x;
    T_r0.x = T_r6.x + T_r0.x;
    T_r0.x = (-T_r3.x) + T_r0.x;
    T_r3.xyzw = t0.SampleLevel(s0, T_r0.zw, 0.0);
    T_r0.x = (-T_r3.x) * 2.0 + T_r0.x;
    T_r5.y = (-T_r2.x) + T_r0.x;
    T_r0.x = dot(T_r5.xy, T_r5.xy);
    T_r0.x = sqrt(T_r0.x);
    T_r0.x = cb0[4].x < T_r0.x ? 1.0 : 0.0;
    if (T_r0.x != 0) {   // if_nz
        T_o0.xyzw = float4(0.0, 0.0, 0.0, 0.0);
    } else {
        T_r0.xy = T_r1.xy / cb0[3].xy;
        T_o0.xyzw = t0.SampleLevel(s0, T_r0.xy, 0.0);
    }   // endif

    return T_o0;
}
