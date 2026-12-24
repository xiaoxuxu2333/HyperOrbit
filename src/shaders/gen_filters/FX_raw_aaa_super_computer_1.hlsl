// raw_aaa_super_computer_1 —— tools\asm2hlsl.py 从 temp\evidence\shaders\raw_aaa_super_computer_1.asm 自动导出（ps_4_0）
// **未经人工核对**：接入 post.hlsl 前必须逐行对照 asm 与真值截图。
// 输入：TEXCOORD0(xy) = v0, SV_POSITION(xyzw) = v1, COLOR0(xyzw) = v2
// 输出：SV_Target(xyzw) = o0
// 常量缓冲：float4 cb0[10]（按 dcl_constantbuffer 原编号 + 原 register 绑定，未命名参数）
// 纹理/采样器：t0/s0
Texture2D t0 : register(t0);
SamplerState s0 : register(s0);
cbuffer CB0 : register(b0) { float4 cb0[10]; };

float4 FX_raw_aaa_super_computer_1(float4 v0)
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
    T_r0.xy = v0.xy * cb0[9].xy + cb0[9].zw;
    T_r1.xyzw = t0.Sample(s0, T_r0.xy);
    T_r0.xy = T_r0.xy + float2(-0.5, -0.5);
    T_r0.zw = T_r0.xy + T_r0.xy;
    T_r2.xy = cb0[2].xx * float2(1.3, 3048.656006);
    T_r1.w = round(T_r2.x);
    T_r2.x = frac(T_r2.y);
    T_r2.y = sin(T_r1.w);
    T_r2.y = T_r2.y * 43758.546875;
    T_r2.y = frac(T_r2.y);
    T_r1.w = T_r1.w + 1.0;
    T_r1.w = sin(T_r1.w);
    T_r1.w = T_r1.w * 43758.546875;
    T_r1.w = frac(T_r1.w);
    T_r1.w = (-T_r2.y) + T_r1.w;
    T_r1.w = T_r2.x * T_r1.w + T_r2.y;
    T_r1.w = T_r1.w * 0.8 + 0.4;
    T_r2.xyzw = float4(0.0, 0.6, 1.0, 0.0);
    for (;;) {   // loop
        T_r3.x = (asint(T_r2.w) >= 3) ? 1.0 : 0.0;
        if (T_r3.x != 0) break;
        T_r3.xy = T_r0.zw * T_r2.zz;
        T_r3.zw = T_r0.zw * T_r2.zz + float2(5.0, 5.0);
        T_r3.zw = round(T_r3.zw);
        T_r4.xy = frac(T_r3.xy);
        T_r4.zw = float2(8.0, 8.0);
        T_r5.x = asfloat(-1);
        for (;;) {   // loop
            T_r5.y = (1 < asint(T_r5.x)) ? 1.0 : 0.0;
            if (T_r5.y != 0) break;
            T_r6.y = (float)(asint(T_r5.x));
            T_r5.yz = T_r4.zw;
            T_r5.w = asfloat(-1);
            for (;;) {   // loop
                T_r6.z = (1 < asint(T_r5.w)) ? 1.0 : 0.0;
                if (T_r6.z != 0) break;
                T_r6.x = (float)(asint(T_r5.w));
                T_r6.zw = (-T_r4.xy) + T_r6.xy;
                T_r7.xy = T_r3.zw + T_r6.xy;
                T_r6.x = dot(T_r7.xy, float2(591.320007, 154.076996));
                T_r6.x = T_r6.x + cb0[2].x;
                T_r6.x = sin(T_r6.x);
                T_r7.x = dot(T_r7.xy, float2(391.320007, 49.077));
                T_r7.x = T_r7.x + cb0[2].x;
                T_r7.x = cos(T_r7.x);
                T_r8.x = frac(T_r6.x);
                T_r8.y = frac(T_r7.x);
                T_r6.xz = T_r8.xy * cb0[4].zz + T_r6.zw;
                T_r7.x = max(abs(T_r6.z), abs(T_r6.x));
                T_r6.xz = T_r7.xx < T_r5.yz ? 1.0 : 0.0;
                T_r7.z = T_r6.z != 0 ? T_r7.x : T_r5.z;
                T_r7.y = T_r5.y;
                T_r5.yz = T_r6.xx != 0 ? T_r7.xy : T_r7.yz;
                T_r5.w = asfloat(asint(T_r5.w) + 1);
            }   // endloop
            T_r4.zw = T_r5.yz;
            T_r5.x = asfloat(asint(T_r5.x) + 1);
        }   // endloop
        T_r3.z = (-T_r4.z) * cb0[4].y + T_r4.w;
        T_r3.w = (0 < asint(T_r2.w)) ? 1.0 : 0.0;
        if (T_r3.w != 0) {   // if_nz
            T_r3.xy = T_r3.xy * float2(0.5, 0.5) + cb0[2].xx;
            T_r4.xy = T_r3.xy + float2(50.0, 50.0);
            T_r4.xy = round(T_r4.xy);
            T_r3.xy = frac(T_r3.xy);
            T_r5.xw = float2(8.0, 8.0);
            T_r3.w = asfloat(-1);
            for (;;) {   // loop
                T_r6.x = (1 < asint(T_r3.w)) ? 1.0 : 0.0;
                if (T_r6.x != 0) break;
                T_r6.y = (float)(asint(T_r3.w));
                T_r6.zw = float2(T_r5.x, T_r5.w);
                T_r7.x = asfloat(-1);
                for (;;) {   // loop
                    T_r7.y = (1 < asint(T_r7.x)) ? 1.0 : 0.0;
                    if (T_r7.y != 0) break;
                    T_r6.x = (float)(asint(T_r7.x));
                    T_r7.yz = (-T_r3.xy) + T_r6.xy;
                    T_r8.xy = T_r4.xy + T_r6.xy;
                    T_r6.x = dot(T_r8.xy, float2(591.320007, 154.076996));
                    T_r6.x = T_r6.x + cb0[2].x;
                    T_r6.x = sin(T_r6.x);
                    T_r7.w = dot(T_r8.xy, float2(391.320007, 49.077));
                    T_r7.w = T_r7.w + cb0[2].x;
                    T_r7.w = cos(T_r7.w);
                    T_r8.x = frac(T_r6.x);
                    T_r8.y = frac(T_r7.w);
                    T_r7.yz = T_r8.xy * cb0[4].zz + T_r7.yz;
                    T_r8.x = max(abs(T_r7.z), abs(T_r7.y));
                    T_r7.yz = T_r8.xx < T_r6.zw ? 1.0 : 0.0;
                    T_r8.z = T_r7.z != 0 ? T_r8.x : T_r6.w;
                    T_r8.y = T_r6.z;
                    T_r6.zw = T_r7.yy != 0 ? T_r8.xy : T_r8.yz;
                    T_r7.x = asfloat(asint(T_r7.x) + 1);
                }   // endloop
                T_r5.xw = T_r6.zw;
                T_r3.w = asfloat(asint(T_r3.w) + 1);
            }   // endloop
            T_r3.x = (-T_r5.x) * cb0[4].y + T_r5.w;
            T_r3.y = saturate(T_r3.z * 10.0);
            T_r3.w = T_r3.y * -2.0 + 3.0;
            T_r3.y = T_r3.y * T_r3.y;
            T_r3.y = (-T_r3.w) * T_r3.y + 1.0;
            T_r3.x = saturate(T_r3.x * 12.5);
            T_r3.w = T_r3.x * -2.0 + 3.0;
            T_r3.x = T_r3.x * T_r3.x;
            T_r3.x = (-T_r3.w) * T_r3.x + 1.5;
            T_r3.x = T_r3.x * T_r3.y;
            T_r3.x = T_r3.x * T_r3.x;
            T_r2.x = T_r2.y * T_r3.x + T_r2.x;
        }   // endif
        T_r3.x = saturate(T_r3.z * 3.333333);
        T_r3.y = T_r3.x * -2.0 + 3.0;
        T_r3.x = T_r3.x * T_r3.x;
        T_r3.x = (-T_r3.y) * T_r3.x + 1.0;
        T_r3.x = T_r3.x * 5.5 + 0.1;
        T_r3.y = round(T_r3.x);
        T_r3.x = T_r3.x * 2345.120117;
        T_r3.z = sin(T_r3.y);
        T_r3.z = T_r3.z * 43758.546875;
        T_r3.y = T_r3.y + 1.0;
        T_r3.y = sin(T_r3.y);
        T_r3.y = T_r3.y * 43758.546875;
        T_r3.xyz = frac(T_r3.xyz);
        T_r3.y = (-T_r3.z) + T_r3.y;
        T_r3.x = T_r3.x * T_r3.y + T_r3.z;
        T_r3.y = T_r2.y * T_r3.x;
        T_r3.y = T_r3.y * T_r1.w + T_r2.x;
        T_r3.x = T_r2.y * T_r3.x + T_r2.x;
        T_r2.x = T_r2.w != 0 ? T_r3.x : T_r3.y;
        T_r2.yz = T_r2.yz * float2(0.7, 3.0);
        T_r2.w = asfloat(asint(T_r2.w) + 1);
    }   // endloop
    T_r0.z = dot(T_r0.zw, T_r0.zw);
    T_r0.z = sqrt(T_r0.z);
    T_r0.z = T_r0.z * -0.865617;
    T_r0.z = exp2(T_r0.z);
    T_r0.z = T_r2.x * T_r0.z;
    T_r0.z = T_r0.z * 1.2;
    T_r0.z = log2(T_r0.z);
    T_r0.z = T_r0.z * 2.5;
    T_r0.z = exp2(T_r0.z);
    T_r0.z = T_r0.z * cb0[4].x;
    T_r0.w = cb0[7].x * 0.15;
    T_r0.xy = (-T_r0.xy) * float2(2.0, 2.0) + cb0[6].yz;
    T_r0.x = dot(T_r0.xy, T_r0.xy);
    T_r0.x = sqrt(T_r0.x);
    T_r0.x = T_r0.x + (-cb0[6].w);
    T_r0.y = 1.0 / T_r0.w;
    T_r0.x = saturate(T_r0.y * T_r0.x);
    T_r0.y = T_r0.x * -2.0 + 3.0;
    T_r0.x = T_r0.x * T_r0.x;
    T_r0.x = (-T_r0.y) * T_r0.x + 1.0;
    T_r0.yzw = T_r0.zzz * cb0[5].xyz + T_r1.xyz;
    T_r2.xyz = (-T_r0.yzw) + T_r1.xyz;
    T_r0.xyz = T_r0.xxx * T_r2.xyz + T_r0.yzw;
    T_r0.w = (-cb0[6].x) + 1.0;
    T_r1.xyz = (-T_r0.xyz) + T_r1.xyz;
    T_o0.xyz = T_r0.www * T_r1.xyz + T_r0.xyz;
    T_o0.w = 1.0;

    return T_o0;
}
