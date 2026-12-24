// motion_blob08_t —— tools\asm2hlsl.py 从 temp\evidence\shaders\motion_blob08_t.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：SV_POSITION(xyzw) = v0, TEXCOORD0(xy) = v1
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[22], float4 cb1[8]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s3, t1/s0, t2/s2, t3/s4, t4/s1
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
static const float4 icb[12] = {
    float4(-0.326212, -0.40581, 0.0, 0.0),   // icb[0]
    float4(-0.840144, -0.07358, 0.0, 0.0),   // icb[1]
    float4(-0.695914, 0.457137, 0.0, 0.0),   // icb[2]
    float4(-0.203345, 0.620716, 0.0, 0.0),   // icb[3]
    float4(0.96234, -0.194983, 0.0, 0.0),   // icb[4]
    float4(0.473434, -0.480026, 0.0, 0.0),   // icb[5]
    float4(0.519456, 0.767022, 0.0, 0.0),   // icb[6]
    float4(0.185461, -0.893124, 0.0, 0.0),   // icb[7]
    float4(0.507431, 0.064425, 0.0, 0.0),   // icb[8]
    float4(0.89642, 0.412458, 0.0, 0.0),   // icb[9]
    float4(-0.32194, -0.932615, 0.0, 0.0),   // icb[10]
    float4(-0.791559, -0.59771, 0.0, 0.0),   // icb[11]
};

float4 FX_motion_blob08_t(float4 v1)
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
    float4 T_r9;
    T_r0.x = cb0[3].y < 0.0 ? 1.0 : 0.0;
    T_r0.y = (-v1.y) + 1.0;
    T_r1.y = T_r0.x != 0 ? v1.y : T_r0.y;
    T_r1.x = v1.x;
    T_r2.xyzw = t0.SampleLevel(s3, T_r1.xy, 0.0);
    T_r3.xyzw = t1.SampleLevel(s0, v1.xy, 0.0);
    T_r1.xyzw = t2.SampleLevel(s2, T_r1.xy, 0.0);
    T_r0.yz = v1.xy * float2(11.0, 11.0);
    T_r4.xyzw = t3.SampleLevel(s4, T_r0.yz, 0.0);
    T_r4.xyzw = float4(T_r4.x, T_r4.y, T_r4.x, T_r4.y) * float4(2.0, 2.0, 2.0, 2.0) + float4(-1.0, -1.0, -1.0, -1.0);
    T_r5.xyzw = t4.SampleLevel(s1, v1.xy, 0.0);
    T_r0.y = cb1[7].x * T_r5.x + cb1[7].y;
    T_r0.y = 1.0 / T_r0.y;
    T_r5.xyzw = float4(cb0[3].x, cb0[3].y, cb0[3].x, cb0[3].y) * float4(cb0[18].x, cb0[18].x, cb0[18].w, cb0[18].w);
    T_r2.xyzw = T_r4.xyzw * float4(T_r5.x, T_r5.y, T_r5.x, T_r5.y) + float4(T_r2.x, T_r2.y, T_r2.x, T_r2.y);
    T_r4.xyzw = float4(T_r5.z, T_r5.w, T_r5.z, T_r5.w) * float4(0.5, 0.5, 0.5, 0.5);
    T_r4.xyzw = max(abs(float4(T_r2.z, T_r2.w, T_r2.z, T_r2.w)), T_r4.xyzw);
    T_r5.xyzw = float4(0.0, 0.0, 0.0, 0.0) < float4(T_r2.z, T_r2.w, T_r2.z, T_r2.w) ? 1.0 : 0.0;
    T_r2.xyzw = T_r2.xyzw < float4(0.0, 0.0, 0.0, 0.0) ? 1.0 : 0.0;
    T_r2.xyzw = asfloat((-asint(T_r5.xyzw)) + asint(T_r2.xyzw));
    T_r2.xyzw = (float)(asint(T_r2.xyzw));
    T_r2.xyzw = T_r2.xyzw * T_r4.xyzw;
    T_r0.z = dot(T_r1.xy, T_r1.xy);
    T_r0.z = sqrt(T_r0.z);
    T_r0.w = T_r0.z * 0.1;
    T_r0.w = 1.0 / T_r0.w;
    T_r1.xyzw = T_r3.xyzw;
    T_r4.xy = float2(1.0, 0.0);
    for (;;) {   // loop
        T_r4.z = (asint(T_r4.y) >= 12) ? 1.0 : 0.0;
        if (T_r4.z != 0) break;
        T_r5.xyzw = T_r2.xyzw * float4(icb[asint(T_r4.y) + 0].x, icb[asint(T_r4.y) + 0].y, icb[asint(T_r4.y) + 0].x, icb[asint(T_r4.y) + 0].y);
        T_r6.xyzw = T_r5.xyzw * float4(1.0, 1.0, -1.0, -1.0);
        T_r5.xyzw = T_r5.xyzw * float4(1.0, 1.0, -1.0, -1.0) + float4(v1.x, v1.y, v1.x, v1.y);
        T_r4.zw = (-float2(T_r5.y, T_r5.w)) + float2(1.0, 1.0);
        T_r7.xy = T_r0.xx != 0 ? float2(T_r5.y, T_r5.w) : T_r4.zw;
        T_r7.zw = float2(T_r5.x, T_r5.z);
        T_r8.xyzw = t2.SampleLevel(s2, float2(T_r7.z, T_r7.x), 0.0);
        T_r9.xyzw = t4.SampleLevel(s1, T_r5.xy, 0.0);
        T_r4.z = cb1[7].x * T_r9.x + cb1[7].y;
        T_r4.z = 1.0 / T_r4.z;
        T_r4.w = (-T_r0.y) + T_r4.z;
        T_r4.w = T_r4.w / cb0[21].x;
        T_r4.z = T_r0.y + (-T_r4.z);
        T_r4.z = T_r4.z / cb0[21].x;
        T_r4.zw = saturate((-T_r4.zw) + float2(1.0, 1.0));
        T_r7.xz = (-T_r5.xy) + v1.xy;
        T_r7.x = dot(float2(T_r7.x, T_r7.z), float2(T_r7.x, T_r7.z));
        T_r7.x = sqrt(T_r7.x);
        T_r7.z = T_r7.x / T_r0.z;
        T_r7.z = (-T_r7.z) + 1.0;
        T_r7.z = max(T_r7.z, 0.0);
        T_r6.x = dot(T_r6.xy, T_r6.xy);
        T_r6.y = dot(T_r8.xy, T_r8.xy);
        T_r6.xy = sqrt(T_r6.xy);
        T_r8.x = T_r6.x / T_r6.y;
        T_r8.x = (-T_r8.x) + 1.0;
        T_r8.x = max(T_r8.x, 0.0);
        T_r4.w = T_r4.w * T_r8.x;
        T_r4.z = T_r4.z * T_r7.z + T_r4.w;
        T_r4.w = T_r6.y * 0.1;
        T_r6.x = (-T_r6.y) * 0.95 + T_r6.x;
        T_r4.w = 1.0 / T_r4.w;
        T_r4.w = saturate(T_r4.w * T_r6.x);
        T_r6.x = T_r4.w * -2.0 + 3.0;
        T_r4.w = T_r4.w * T_r4.w;
        T_r4.w = (-T_r6.x) * T_r4.w + 1.0;
        T_r6.x = (-T_r0.z) * 0.95 + T_r7.x;
        T_r6.x = saturate(T_r0.w * T_r6.x);
        T_r6.y = T_r6.x * -2.0 + 3.0;
        T_r6.x = T_r6.x * T_r6.x;
        T_r6.x = (-T_r6.y) * T_r6.x + 1.0;
        T_r4.w = dot(T_r4.ww, T_r6.xx);
        T_r4.z = T_r4.w + T_r4.z;
        T_r8.xyzw = t1.SampleLevel(s0, T_r5.xy, 0.0);
        T_r8.xyzw = T_r8.xyzw * T_r4.zzzz + T_r1.xyzw;
        T_r4.z = T_r4.z + T_r4.x;
        T_r7.xyzw = t2.SampleLevel(s2, float2(T_r7.w, T_r7.y), 0.0);
        T_r9.xyzw = t4.SampleLevel(s1, T_r5.zw, 0.0);
        T_r4.w = cb1[7].x * T_r9.x + cb1[7].y;
        T_r4.w = 1.0 / T_r4.w;
        T_r5.x = (-T_r0.y) + T_r4.w;
        T_r5.x = T_r5.x / cb0[21].x;
        T_r5.x = saturate((-T_r5.x) + 1.0);
        T_r4.w = T_r0.y + (-T_r4.w);
        T_r4.w = T_r4.w / cb0[21].x;
        T_r4.w = saturate((-T_r4.w) + 1.0);
        T_r6.xy = (-T_r5.zw) + v1.xy;
        T_r5.y = dot(T_r6.xy, T_r6.xy);
        T_r5.y = sqrt(T_r5.y);
        T_r6.x = T_r5.y / T_r0.z;
        T_r6.x = (-T_r6.x) + 1.0;
        T_r6.y = dot(T_r6.zw, T_r6.zw);
        T_r6.z = dot(T_r7.xy, T_r7.xy);
        T_r6.yz = sqrt(T_r6.yz);
        T_r6.w = T_r6.y / T_r6.z;
        T_r6.w = (-T_r6.w) + 1.0;
        T_r6.xw = max(float2(T_r6.x, T_r6.w), float2(0.0, 0.0));
        T_r5.x = T_r5.x * T_r6.w;
        T_r4.w = T_r4.w * T_r6.x + T_r5.x;
        T_r5.x = T_r6.z * 0.1;
        T_r6.x = (-T_r6.z) * 0.95 + T_r6.y;
        T_r5.x = 1.0 / T_r5.x;
        T_r5.x = saturate(T_r5.x * T_r6.x);
        T_r6.x = T_r5.x * -2.0 + 3.0;
        T_r5.x = T_r5.x * T_r5.x;
        T_r5.x = (-T_r6.x) * T_r5.x + 1.0;
        T_r5.y = (-T_r0.z) * 0.95 + T_r5.y;
        T_r5.y = saturate(T_r0.w * T_r5.y);
        T_r6.x = T_r5.y * -2.0 + 3.0;
        T_r5.y = T_r5.y * T_r5.y;
        T_r5.y = (-T_r6.x) * T_r5.y + 1.0;
        T_r5.x = dot(T_r5.xx, T_r5.yy);
        T_r4.w = T_r4.w + T_r5.x;
        T_r5.xyzw = t1.SampleLevel(s0, T_r5.zw, 0.0);
        T_r1.xyzw = T_r5.xyzw * T_r4.wwww + T_r8.xyzw;
        T_r4.x = T_r4.w + T_r4.z;
        T_r4.y = asfloat(asint(T_r4.y) + 1);
    }   // endloop
    T_o0.xyzw = T_r1.xyzw / T_r4.xxxx;

    return T_o0;
}
