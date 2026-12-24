// motion_blob05_t —— tools\asm2hlsl.py 从 temp\evidence\shaders\motion_blob05_t.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：SV_POSITION(xyzw) = v0, TEXCOORD0(xy) = v1
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[22], float4 cb1[8]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s3, t1/s0, t2/s2, t3/s1, t4/s4
Texture2D t0 : register(t0);
Texture2D t1 : register(t1);
Texture2D t2 : register(t2);
Texture2D t3 : register(t3);
Texture2D t4 : register(t4);
SamplerState s0 : register(s0);
SamplerState s1 : register(s1);
SamplerState s2 : register(s2);
SamplerState s3 : register(s3);
SamplerState s4 : register(s4);
cbuffer CB0 : register(b0) { float4 cb0[22]; };
cbuffer CB1 : register(b1) { float4 cb1[8]; };

float4 FX_motion_blob05_t(float4 v1)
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
    float4 T_r8;
    T_r0.x = cb0[3].y < 0.0 ? 1.0 : 0.0;
    T_r0.y = (-v1.y) + 1.0;
    T_r1.y = T_r0.x != 0 ? T_r0.y : v1.y;
    T_r1.x = v1.x;
    T_r2.xyzw = t0.SampleLevel(s3, T_r1.xy, 0.0);
    T_r3.xyzw = t1.SampleLevel(s0, v1.xy, 0.0);
    T_r1.xyzw = t2.SampleLevel(s2, T_r1.xy, 0.0);
    T_r4.xyzw = t3.SampleLevel(s1, v1.xy, 0.0);
    T_r0.y = cb1[7].x * T_r4.x + cb1[7].y;
    T_r0.y = 1.0 / T_r0.y;
    T_r0.zw = v1.xy * float2(11.0, 11.0);
    T_r4.xyzw = t4.SampleLevel(s4, T_r0.zw, 0.0);
    T_r0.z = T_r4.x * 2.0 + -1.0;
    T_r3.xyzw = T_r3.xyzw * float4(0.75, 0.75, 0.75, 0.75);
    T_r0.w = cb0[18].x + 10.0;
    T_r1.x = dot(T_r1.xy, T_r1.xy);
    T_r1.x = sqrt(T_r1.x);
    T_r1.y = T_r1.x * 0.1;
    T_r1.y = 1.0 / T_r1.y;
    T_r4.xyzw = T_r3.xyzw;
    T_r1.zw = float2(0.75, 0.0);
    for (;;) {   // loop
        T_r2.z = (asint(T_r1.w) >= 11) ? 1.0 : 0.0;
        if (T_r2.z != 0) break;
        T_r2.z = (asint(T_r1.w) == 5) ? 1.0 : 0.0;
        if (T_r2.z != 0) {   // if_nz
            T_r1.w = asfloat(6);
            continue;
        }   // endif
        T_r2.z = (float)(asint(T_r1.w));
        T_r2.z = T_r0.z * cb0[18].x + T_r2.z;
        T_r2.z = T_r2.z / T_r0.w;
        T_r2.z = T_r2.z * 2.0 + -1.0;
        T_r5.xy = T_r2.zz * T_r2.xy;
        T_r6.xy = T_r2.xy * T_r2.zz + v1.xy;
        T_r2.z = (-T_r6.y) + 1.0;
        T_r6.z = T_r0.x != 0 ? T_r2.z : T_r6.y;
        T_r7.xyzw = t2.SampleLevel(s2, float2(T_r6.x, T_r6.z), 0.0);
        T_r8.xyzw = t3.SampleLevel(s1, T_r6.xy, 0.0);
        T_r2.z = cb1[7].x * T_r8.x + cb1[7].y;
        T_r2.z = 1.0 / T_r2.z;
        T_r2.w = (-T_r0.y) + T_r2.z;
        T_r2.w = T_r2.w / cb0[21].x;
        T_r2.z = T_r0.y + (-T_r2.z);
        T_r2.z = T_r2.z / cb0[21].x;
        T_r2.zw = saturate((-T_r2.zw) + float2(1.0, 1.0));
        T_r5.zw = (-T_r6.xy) + v1.xy;
        T_r5.z = dot(T_r5.zw, T_r5.zw);
        T_r5.z = sqrt(T_r5.z);
        T_r5.w = T_r5.z / T_r1.x;
        T_r5.w = (-T_r5.w) + 1.0;
        T_r5.w = max(T_r5.w, 0.0);
        T_r5.x = dot(T_r5.xy, T_r5.xy);
        T_r5.y = dot(T_r7.xy, T_r7.xy);
        T_r5.xy = sqrt(T_r5.xy);
        T_r6.z = T_r5.x / T_r5.y;
        T_r6.z = (-T_r6.z) + 1.0;
        T_r6.z = max(T_r6.z, 0.0);
        T_r2.w = T_r2.w * T_r6.z;
        T_r2.z = T_r2.z * T_r5.w + T_r2.w;
        T_r2.w = T_r5.y * 0.1;
        T_r5.x = (-T_r5.y) * 0.95 + T_r5.x;
        T_r2.w = 1.0 / T_r2.w;
        T_r2.w = saturate(T_r2.w * T_r5.x);
        T_r5.x = T_r2.w * -2.0 + 3.0;
        T_r2.w = T_r2.w * T_r2.w;
        T_r2.w = (-T_r5.x) * T_r2.w + 1.0;
        T_r5.x = (-T_r1.x) * 0.95 + T_r5.z;
        T_r5.x = saturate(T_r1.y * T_r5.x);
        T_r5.y = T_r5.x * -2.0 + 3.0;
        T_r5.x = T_r5.x * T_r5.x;
        T_r5.x = (-T_r5.y) * T_r5.x + 1.0;
        T_r2.w = dot(T_r2.ww, T_r5.xx);
        T_r2.z = T_r2.w + T_r2.z;
        T_r5.xyzw = t1.SampleLevel(s0, T_r6.xy, 0.0);
        T_r4.xyzw = T_r5.xyzw * T_r2.zzzz + T_r4.xyzw;
        T_r1.z = T_r1.z + T_r2.z;
        T_r1.w = asfloat(asint(T_r1.w) + 1);
    }   // endloop
    T_o0.xyzw = T_r4.xyzw / T_r1.zzzz;

    return T_o0;
}
