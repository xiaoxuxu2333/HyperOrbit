# 后处理多 pass Blit 链架构方案（缺陷 A / B 根因）

> 日期：2026-12-19 · 状态：**路径 2 分组分段 Blit 已选定，设计细化中，未改码** · 关联台账 6.453 / 待做 T23。
> 前提：只改渲染链路，**不改谱面**；CB 布局逐字节不变；80+ 支已验收滤镜需回归。

## 1. 现状事实（已核代码，非观感）

### 1.1 RT 与 pass 链（`render.inl` 6793–6964，`core.inl` 473–629）

| 靶 | 槽位 | 作用 | shader 槽 |
| --- | --- | --- | --- |
| `scene_rt_` | 场景前景 | 原始场景，gScene 取样源 | `gScene` t0 |
| `half_rt_` | FRAME_COUNT+1 | 1/2 降采样，movie 模糊取样靶 | `gBlur` t1 |
| `bloom_rt_` | FRAME_COUNT+2 | 352×198 亮部靶 | `gBloom` t3 |
| `bg_rt_` | FRAME_COUNT+3 | 背景色+装饰 | `gSceneBg` t4 |
| `post_rt_` | FRAME_COUNT+4 | 两段机制的首段输出（`gPost` 源） | `gPost` t5 |
| `mask_rt_` | FRAME_COUNT+5 | Arcade 衰减 mask | — |

- RTV heap `NumDescriptors = FRAME_COUNT+6`（`core.inl:401`），槽 +5 已满，**再加乒乓靶需扩容描述符**。
- 现有两段机制（`post_split`，默认仅 arcade_on 触发，`render.inl:6133`）：首段 PS 写 `post_rt_` → 末段 PS 从 `gPost` 取样。**这是"上游 RT 传递"的现成范例**，多 pass 链照此扩展。
- `copy_mode`（`render.inl:6532` / shader `post.hlsl:1032`）分段：1=half 降拷贝；2.0/2.5=bloom bright-pass；6=首段写 post；7/0=末段合成。

### 1.2 单 PS 内的回采缺陷（根因）

所有滤镜段在**同一个 PostPS** 内串行处理局部 `col`；但 `SceneColAt`（`post.hlsl:395-398`）**恒采 `gScene` 原始场景**，不采当前已处理的 `col`。于是任何"重采样/位移型"段一旦 `col = SceneColAt(...)`，就把上游已完成的灰度/模糊/前一支滤镜结果**整段冲回原始场景**。

- 缺陷 A：Dream2 段 `post.hlsl:2784` `col=SceneColAt(uv2)`，覆盖上游灰度/模糊。
- 缺陷 B：Chroma 段 `post.hlsl:2023-2026`，rr/bb 回 `SceneColAt` 原始 gScene；实验1 旁路写回即恢复 movie 糊（p99 169/96），证明上游糊值在 col 里存活，破坏源就是回采+写回。

### 1.3 回采型段清单（`col = SceneColAt(...)` 重采样 gScene，需上游邻域）

| 行号 | 滤镜（shader 注释标题） | 备注 |
| --- | --- | --- |
| 1042 | 6.438 Distortion_Heat | 位移重采样 |
| 1063 | 6.440 Distortion_BigFace | 位移重采样 |
| 1074 | 6.441 Distortion_Lens | 位移重采样 |
| 1096 | 6.443 TV_Videoflip | 翻转重采样 |
| 1110 | 6.444 Distortion_Flush | 位移重采样 |
| 1129 | 6.446 FX_Dot_Circle | 位移重采样 |
| 1146 | 6.447 Fly_Vision | 翻转重采样（归属待二次核对行号） |
| 1277 | 6.434 FX_Mirror | 镜像重采样 |
| 1802 | 待核对段名 | `col = lval * SceneColAt(...)` |
| 2784 | Distortion_Dream2 | 缺陷 A |
| 2801 | Dream2 第二段 | 径向重采样 |
| 2847 | 待核对段名 | 重采样 |
| 3092 | 待核对段名 | `SceneColAt(uv2)+色偏` |

> 颜色/叠加型段（灰度 2115、对比度 2069、sepia 2129、grain 2138、渐变 lerp、噪点 2593 等）直接吃上游 `col`，**不回采 gScene，不受此缺陷影响**。

### 1.4 原版语义（IL/反汇编真值）

**C# 管线（反编译真值，`CameraFilterPack_3D_Distortion.cs:58-101` 模板）**：每支滤镜是独立 MonoBehaviour，`OnRenderImage(sourceTexture, destTexture)` 内 `Graphics.Blit(sourceTexture, destTexture, material)`。Unity 按相机组件 `GetComponents<MonoBehaviour>()` 顺序串联：前一支 Blit 的 destTexture 即后一支的 sourceTexture。**每支只吃上游 RT，shader `_MainTex`(t0)=sourceTexture=上游输出**；原版不存在"回采原始场景"这一取样源。

**shader asm 级取证（`temp\evidence\shaders\`，ps_4_0，均只 `dcl_resource_texture2d t0` 单张输入，无第二张 gScene 贴图）**：

| 滤镜 | asm | 采样真值 |
| --- | --- | --- |
| Dream2 (112) | `dream2_1.asm` | sin/cos 波纹扰动 uv(r0.xy)，`sample o0, r0.xy, t0` **整幅替换**=位移采样上游 t0 |
| Chromatical2 (136) | `chromatical2_p1.asm` | 三次采 t0：r1(右)/r2(左)/r0(中心)；`mov r1.z=r2.z`(B=左)、`mov r1.y=r0.y`(**G=中心上游**)、R=r1.x；`o0=cb0[2].z·(r1-r0)+r0` fade 混合回中心 |
| Aberration (91, legacy) | `aberration_legacy_p1.asm` | 三采 t0（偏移/中心） |
| GrayScale (80) | `gray_1.asm` | `sample r0, v0, t0` 采上游后转灰度 |
| Blur_Movie (118) | `blur_movie_ps.asm` | `sample_l` 核采 t0（half 靶） |

> Chroma2 asm 明确 `mov r1.y, r0.y`：**G 通道保留上游中心，不被锐化**；我方实测 G 也变锐（§2.5 矛盾项）属实现偏差，#13 取样源改造时一并核。
> 段序真值（orderdump，主相机链）：GrayScale(80)→Aberration(91)→**Dream2(112)→Movie(118)→Chroma2(136)**→WSH(142)；ER 在 BGMovingCam 链。

## 2. 三条可选路径

### 路径 1：全量逐支 Blit 链（对齐原版语义）

- 按事件序为每支滤镜起一个独立 PS 调用，输入=上游 RT，输出=乒乓 RT；shader 内回采函数改采**输入贴图**（上游 col），不再恒指 gScene。
- 优点：语义最贴合原版，叠加/链尾顺序严格对齐。
- 成本：RT 乒乓 ×2、每帧 pass 数=滤镜数；80+ 段的取样源要逐一从 gScene 改为上游；回归面最大。
- 风险：pass 调度/屏障/分辨率靶（half/bloom）与现有两段机制耦合，浮点舍入可能动零像素差基线。

### 路径 2：分组分段 Blit（**已选定**）

> 2026-12-19 用户拍板选路径 2。核心：把单 PS 内串行段按类型拆成多个 pass 组，**组间 RT 传递**，B/C 组从上游靶取样而非原始 gScene；组内同型段仍单 PS 串行。

#### 2.1 分组判据（按 post.hlsl 真值，不拍脑袋）

| 组 | 判据 | 取样来源 | pass 形态 |
| --- | --- | --- | --- |
| **A 颜色/色调型** | 逐像素变换 `col`，不调 `SceneColAt` 邻域（灰度/sepia/invert/contrast/posterize/brightness/sepia/色调映射/渐变/Glow/Arcade/Flash/vignette） | 吃当前 `col` | 留单 PS 串行，组内不落靶 |
| **B 位移/几何重采样型** | uv 变换后整帧回采上游（Heat/BigFace/Lens/Videoflip/Flush/DotCircle/Fly/Mirror/Chroma2/Aberration/Glitch/VHS/Dream2/Tunnel/Grid/Scan/TV 位移族/ER/EQ/Dissipation…） | **上游工作靶**邻域 | 每支（或同型相邻支）一次 Blit |
| **C 邻域核型** | 多点核：模糊/锐化/边缘检测（Movie/Blurry/Gauss/Focus/Radial/Sharpen/Neon/LED/LightWater/Edge 四支/Lines/Toon/Laplacian/BlurNoise/Dithering…） | **上游工作靶**邻域 | 每支一次 Blit；Movie 仍走 half 低分辨率靶 |
| **D 叠加/装饰/末段** | 贴图叠加、bg 层、bloom、noise 叠加、Arcade、Flash、黑边、VHS 贴图 | gSceneBg/gBloom/贴图/col | 末段合成，链尾 |

> 逐段归类表（行号 + 开关 + 组）见任务 #11，完成前不写死到代码。初分依据 §1.3 回采清单 + 103 处 `SceneColAt` 调用点。

#### 2.1.1 已确证取样点归类索引（post.hlsl 真值，2026-12-19 盘点）

**B 位移/几何重采样型**（uv 变换后回采他点/邻域，取样源须换上游靶）

| 行 | 开关 | 段名 | 备注 |
| --- | --- | --- | --- |
| 409-412 | aberration | Legacy Chromatic Aberration | 整屏平移 R/B |
| 1040/1042 | heat_on | Distortion_Heat 6.438 | 扰动重采样 |
| 1063 | bf_on | Distortion_BigFace 6.440 | |
| 1074 | lens_on | Distortion_Lens 6.441 | |
| 1096 | tvflip_on | TV_Videoflip 6.443 | 翻转 |
| 1110 | flush_on | Distortion_Flush 6.444 | |
| 1129 | dotc_on | FX_Dot_Circle 6.446 | |
| 1146 | fly_on | Fly_Vision 6.447 | 翻转 |
| 1277 | mirror_on | FX_Mirror 6.434 | 镜像 |
| 1749-1802 | lw_on | LightWater 6.393 | 扰动重采样 |
| 1861-1862 | e80_on | TV_80 (EightiesTV) 6.397 | 双邻域采样 |
| 1974-1975 | rain_on | Atmosphere_Rain 6.364 | 雨扰动混合 srcD/src0 |
| 2023-2024 | chroma_on | TV_Chromatical2 6.453 | **缺陷 B** |
| 2260/2267 | vh_on | Real_VHS 6.372 | |
| 2715-2716 | tar_on | Colors_Threshold 色差 | 水平错位 R/B |
| 2741-2742 | ctv_on | TV_Chromatical（旧） | 三分量错位 |
| 2775-2784 | dd2_on | Distortion_Dream2 6.412 | **缺陷 A** |
| 2791-2801 | dfg_on | Distortion_Flag | 旗帜位移 |
| 2813-2824 | tvh_on | TV_VHS | 位移 + 白叠带（遗留 #3）|
| 2842-2847 | dd_on | Distortion_Dream | |
| 2940-2942 | tvd_on | TV_Dot | 位移色差 |
| 3084-3092 | fxscan_on | FX_Scan 6.426 | 位移重采样 |
| 3107-3108 | fxgrid_on | FX_Grid 6.425 | 行列采样 |
| 3284 | tvrgb_on | TV_Rgb 6.416 | 格点采样 |
| 3308 | tun_on | Vision_Tunnel 6.452 | 极坐标双采样 |

**C 邻域核型**（多点核：模糊/锐化/边缘检测，取样源须换上游靶）

| 行 | 开关 | 段名 | 备注 |
| --- | --- | --- | --- |
| 1573/1592 | mb_on/blur_mode | Blur_Movie | 走 half_rt_ 低分辨率 |
| 1614 | blurry | Blur_Blurry | 6.354 |
| 1624 | gauss | Blur_GaussianBlur | 6.354 |
| 1640 | focus | Blur_Focus | 6.354 |
| 1654 | radial | Blur_Radial | |
| 1666-1669 | sharpen_on | Sharpen | 4 抽头 |
| 1683-1690 | neon_on | Edge_Neon | 9 邻域 |
| 1722/1732 | led_on | TV_LED | 格点采样 |
| 1987-1993 | bh_on | BlurHole | 5×5，走 `SceneColAber` |
| 2650/2653 | bnoise_on | Blur_Noise | |
| 2678/2681 | cdith_on | Blur_Dithering2x2 | |
| 2977-3010 | edge_fade | Edge 四支 | 2×2/3×3 邻域 |
| 3029 | dlines_on | Drawing_Lines | 邻域 |
| 3146-3151 | toon_on | Drawing_Toon | 5 抽头边缘 |
| 3230-3238 | lap_fade | Drawing_Laplacian | 16 邻域 |

**A 颜色/映射型**（采自身 uv 或纯 col 变换，不位移邻域；留单 PS 串行）

- 不调取样：Grayscale / Sepia / Invert / Contrast / Posterize / Brightness / BleachBypass / RgbClamp / FullColors / RGBmul / ColorRGB / NewPosterize / YUV / HSV / DarkColor / Gradient 族 / Glow / ZebraColor / ColorNoise。
- 采自身 uv 做映射（取样点=自身，无邻域位移）：Funk 1828、om2 2159、Comics 3123、8bits 3189、TV_Old 3260、Glitch2 2861（自身亮度增益）、tvq 2764（纯乘噪声）。

**D 叠加/末段**（贴图叠加、bg、bloom、Arcade、Flash、黑边、VHS/Blizzard/Rain 贴图、Static Noise 叠加、Noise_TV 2581 已采 col 链）。

**待核段已归类（2026-12-19 逐段读 post.hlsl 函数体，按是否调邻域取样判定）**：

| 行 | 段 | 归属 | 取样真值 |
| --- | --- | --- | --- |
| 1305 | Dissipation | **B** 位移扰动重采样 | gScene 邻域（扭曲向量 + acc 10 抽头） |
| 1342 | SuperComputer | **D** 外圈光效叠加 | `ssrc=col`，哈希/掩码叠加，不回采 |
| 1462 | Edge_Edge | **C** 4 抽头邻域加性描边 | gScene 上下左右邻域 |
| 1480 | Color_Switching | **A** 通道置换（单点） | gScene 单点→应采 col（无邻域位移） |
| 1509 | FullColors | **A** 矩阵变换 | `col` |
| 1518 | RgbClamp | **A** 单点通道钳制 | gScene 单点→应采 col |
| 1531 | ElectricGradient | **A** 渐变映射 | `col` |
| 2469/2483/2497 | GradTherma/Neon/g2 族 | **A** 渐变映射 | `col`（dot 亮度 → lerp） |
| 2638 | Static | **D** 雪花贴图叠加 | lerp(col, gStaticNoise, fade) |
| 2648 | Brightness | **A** | `col` |
| 2661 | BleachBypass | **A** | `col` |
| 2892 | Glitch2 | **A** 单点增益调制 | `SceneColAt(uv)` 单点 + 中心 gScene；应采 col |
| 3081 | NewPosterize(np) | **A** 量化 | `col` |
| 3092 | rgbmul | **A** 乘性 | `col` |
| 3100 | cargb(ColorRGB) | **A** 加性 | `col` |
| 3106 | thr(Threshold) | **A** 亮度阈值二值化 | `col`（注意与 2715 `tar_on` 色差错位 B 组是两支） |

> 仍属 B/C 需上游靶邻域的新增：Dissipation(B)、Edge_Edge(C)；A 组内 Color_Switching/RgbClamp/Glitch2 单点回采 gScene 的取样源偏差，在 #13 推广时一并改为采 col。

#### 2.2 目标 pass 拓扑（草案）

```
scene_rt_ (gScene t0)
  └─[A 组] 颜色/色调串行 ──▶ work_rt_A（上游靶 W1）
       └─[B 前位移] Aberration/Dream2/ER…（锐场景上错位）──▶ W2
            └─[C 组] 邻域核逐支 Blit（W2→W1 乒乓）；Movie 取样 half_rt_
                 └─[B 后位移] Chromatical2…（采上游 Movie 糊画面错位）──▶ W2
                      └─[D 组] 叠加/bloom/Arcade/Flash/末段合成 ──▶ backbuffer
```
- 组间单向传递即可落笔；B/C 组多支串联需 **乒乓两张**（读 W1 写 W2，交换）。
- **B 组不都排在 C 前**：orderdump 真值本片序为 Aberration(91)/Dream2(112) → Movie(118) → Chromatical2(136)。Chroma2 属 C 之后的 B 后位移段，取样源=上游 Movie 糊 RT；不可笼统"B 全在 C 前"。
- 原版链序证据（台账 2484 + orderdump 2.4.1）：**滤镜先、Bloom 后**；组内支序按相机 OnRenderImage 挂载序（GetComponents 顺序）。

##### 2.2.1 探针切片落地拓扑（#14，仅 post_split 路径；mode0 单段一字不改）

现状两段：mode6 首段写 gPost、mode7 末段采 gPost。`copy_mode` 扩值（CB 不加字段，复用现有 float）区分段：

| pass | copy_mode | 读靶 | 写靶 | 段内容（探针谱 8 支） |
| --- | --- | --- | --- | --- |
| P1 A | 6.0（变体） | gScene t0 / gSceneBg t4 | W1 t12 | GrayScale(80)、Aberration(91)、ER(57 Bg 链)、纯 A 颜色段 |
| P2 B前 | 8.0 | W1 t12 | W2 t13 | Dream2(112) 位移整幅替换（采 gWork1，不回采 gScene） |
| P3 C | 9.0 | W2 t13 | gPost t5 | Movie(118) 核；half 靶改从 W2 降采样 |
| P4 末 | 7.0（现状） | gPost t5 | backbuffer | Chroma2(136) B后、WSH(142)、Arcade/Bloom/D 叠加 |

- **段序对齐 orderdump**：Dream2 在 Movie 前（P2→P3），Chroma2 在 Movie 后（P4）；现状末段块把 DD2 排到 Movie 后，是 +5 级残留主因。
- **耦合点 1（half 靶来源）**：现状 mode1 在滤镜链前从 gScene 降采样到 half_rt_，Movie 核糊的是原始场景低频；P3 要糊 W2，需在 P2 后加一个从 W2 降采样到 half 的 pass（mode1.5 变体），否则 Movie 仍糊锐场景。
- **耦合点 2（ER 背景链）**：er_on 走 gSceneBg 偏移（post.hlsl:389 ScenePos），跨段取样需保留在 P1；探针谱 ER 为 Bg 链，不在 P2/P3/P4 重采。
- **切片分步**：a) P1→P2 先通 Dream2 前置（采上游 W1），P3 Movie 暂沿用 half；b) P3 Movie 取样改上游 W2、half 靶从 W2 降采样；c) 其余 B/C 段（Dissipation/Edge_Edge 等）纳入分组。
- **风险**：pass 边界变化可能改 FMA 收缩点致像素漂移（见 §3）；探针先验 dots/grid/spread，主谱 65s/105s 强制两段对照零回归后再推广。

##### 2.2.2 段身份编码（copy_mode 数值表，CB 不加字段）

CB 无空闲位（float 流填满），段身份全部由 `copy_mode` 数值区分；旧两段 6.0/7.0 与单段 0.0、half 1.0、bloom 2.0/2.5 行为一字不改。

| 身份 | copy_mode | InFilterPass | 起点取样 | 说明 |
| --- | --- | --- | --- | --- |
| 单段 | 0.0 | true | gScene 链 | 现状 mode0，不动 |
| half 降采样 | 1.0 | false | — | 现状 mode1 |
| bloom bright-pass | 2.0 / 2.5 | false | — | 现状 mode2 |
| 旧首段 | 6.0 | true | gScene 链 | main arcade 两段，不动 |
| **P1 新 A 段** | **6.2** | true（>5.5&&<6.5） | gScene 链 | 灰度/Aberration/ER/渐变族；写 W1；跳过 Movie/Dream2/Chroma2/末段 D |
| 旧末段 | 7.0 | false | gPost | main arcade 两段，不动 |
| **P4 新末段** | **7.2** | false | gPost | Chroma2/WSH/Arcade/Bloom/D；写 backbuffer |
| **P2 新 B前** | **8.0** | false | gWork1 | 仅 Dream2 位移；写 W2 |
| **P3 新 C 段** | **9.0** | false | gWork2 | 仅 Movie 核；写 gPost |

**判据收紧清单（现有 `>6.5` / `<6.5` 区间会误纳 8.0/9.0，须逐一收窄，改后核对旧值不变）**：
- `post.hlsl:1057` col 起点 gPost 分支：`>6.5` → `>6.5 && <7.5`（只含 7.0/7.2；8.0/9.0 已由 >7.5/>8.5 上游靶分流）。
- `post.hlsl:1564` 末段块（Chroma2/DD2 末段）：`>6.5` → `>6.5 && <7.5`，排除 P2/P3。
- `post.hlsl:2635` TVN mcol 取样：`>6.5` → `>6.5 && <7.5`。
- `post.hlsl:2444` AddBloom `<6.5`：P1(6.2) 会误加 bloom，bloom 归 P4；改为仅 P4 身份加（`<0.5 || ==7.0 || ==7.2`）。
- `post.hlsl:2406` Arcade 首段分支 `>5.5&&<6.5`：P1=6.2 落入，Arcade 归 P4，需把 P1 排除。
- `post.hlsl:890-905` show_bloom 调试口 `>6.5`：仅调试渲染，生产不触发，可后处理。
- Dream2 首段块 `2830 <0.5`、Chroma2 首段块 `2071 <0.5`：保持现状；P2/P4 各立新身份门控。

**复用现有 `InFilterPass(cm)`（post.hlsl:663）**：`cm<0.5 || (cm>5.5&&cm<6.5)` 已自动把 P1=6.2 纳入滤镜族、把 P2/P3/P4 排除，渐变/Mars/Static 等段无需逐段加门控。

#### 2.3 RT / 描述符改动（任务 #12）

- 现状：RTV 堆 `NumDescriptors=FRAME_COUNT+6`（+1 half / +2 bloom / +3 bg / +4 post / +5 mask，已满）；SRV 堆尾 `FLY_SRV_SLOT`(t11)。
- 新增：全屏上游工作靶 **乒乓对 W1/W2**，`DXGI_FORMAT_R8G8B8A8_UNORM`（格式同 post_rt_，匹配 post PSO RTV）；RTV 堆扩到 `FRAME_COUNT+8`，SRV 堆在 t11 之后加 t12/t13 两槽。
- `create_scene_rt` 建靶 + RTV/SRV + 初始 `PIXEL_SHADER_RESOURCE`；`render.inl` 加屏障与 `w1_in_srv_/w2_in_srv_` 标志。
- **CB 布局逐字节不变**：不加 `PostConstants` 字段；`copy_mode` 扩值区分 A/B/C/D pass 与乒乓方向。

#### 2.4 shader 取样源改造（任务 #13）

- `SceneColAt`（post.hlsl:393）加一个可切取样源：gScene t0 / 上游工作靶（t12 或 t13），由 `copy_mode` 或新增的局部开关选。
- B/C 组段在各自 pass 从上游靶邻域取样；A 组不调取样函数；D 组维持 gSceneBg/gBloom/贴图。
- 改后 `python scripts\embed_shaders.py --check` 须 5/5 + post_ps_dxbc 一致；必要时删 renderer.o 强制重编。

##### 2.4.1 探针实测结论（2026-12-19，`smx_combo` 8 支，POSTSPLIT=1，1920×1080，t=13.5）

- 隔离基准（split 两段 vs 单段）：`bluronly`=[Movie_a,Movie_b] split 强糊✅（grid p99=169/med167，dots=96/66）；`blurlegacy`=[灰度,Aberration,Movie] split 同样强糊✅。**两段机制本身不破坏 Movie 糊**，half 靶与首段 CB 正常（Filt: mode=1 radius=950.7 fast=2.0 gain=24 half=1）。
- `smx_combo_split`（Chroma2+Dream2 挪末段、`PostColAt` 采 gPost）：灰度保住（三通道 med spread=0），但点阵仍锐（dots p99=255/med0）。
- 去 Chroma2（`HYPERORBIT_NOCHROMA=1`，DD2 仍在末段）：grid 回 169/167 强糊✅，dots 101/71（参照 96/66，略锐）。**末段 Chroma2 是当前探针残留锐化主因**。
- 残留锐化机制（shader 真值）：末段 Chroma2（`post.hlsl:1548-1558`）`col.r/b = c0.r/b + chroma_fade·(邻域-c0)`，`chroma_fade=4.0`（外推 >1），off 由 `chroma_a=0.050` 派生；黑点阵中心采到邻域白点被 4 倍外推拉白 ⇒ 高频复活。上游 gPost 糊度本就略欠（dots 101 vs 96），外推把残留高频放大。
- **段序真值（orderdump 取证，2026-12-19，`temp\orbit_order\o_1_00_at1_076_filters.txt` `## cameraComponents`）**：`GetComponents<MonoBehaviour>()` 顺序即 OnRenderImage 顺序。本片 8 支分两条链：
  - **主 Camera（Foreground 链）**：GrayScale(80) → Chromatic_Aberration(91) → **Distortion_Dream2(112) → Blur_Movie(118) → TV_Chromatical2(136)** → WideScreenHorizontal(142)。
  - **BGMovingCam（Background 链）**：EXTRA_Rotation(37) → SuperComputer(39) → Blur_Movie(41) → WSH(43)… 本片 ER 走 bg 链（plane=Background），Movie 是 Foreground 走主相机链。
  - **关键修正（推翻此前推断）**：**Movie(118) 在 Chromatical2(136) 之前**——探针把 Chroma2 放 Movie 之后（末段尾）与原版序**一致**，Chroma2 锐化**不是段序问题**。根因仍是取样源：原版 Chroma2 `tex2D` 采上游 t0（Movie 输出的糊画面），我方 `SceneColAt` 回采 gScene 原始锐场景 ⇒ 复活高频（缺陷 B 原始定位正确）。
  - **唯一段序偏差**：Dream2(112) 原版在 Movie(118) **之前**，探针把 Dream2 塞末段尾（Movie 后）次序反了；残留 +5 级（101 vs 96）与此相关。正确拓扑：Dream2 等 B 位移段排在 Movie 等 C 邻域核之前。
- **拆分定量（split，t=13.5，grid/dots p99/med）**：
  - 全支（Chroma2+DD2 末段）：dots 255/0，锐。
  - 去 Chroma2（NOCHROMA，DD2 在）：grid 169/167，dots 101/71。
  - 去 Chroma2+DD2（NOCHROMA+NODD2）：grid 169/167，**dots 96/66 = 强糊参照**，灰度中性灰。
  - 结论：gPost 基线（灰度+Aberration+Movie+ER+WSH）糊度在 split 下完全正确；DD2 末段位移残留约 +5 级；Chroma2 是主锐化源（回采 gScene 锐场景，fade=4 外推把残留高频拉到黑点阵上）。
- 灰度（缺陷 A）在当前探针未被冲回：灰度段 2146 在 Movie 之后、采自身 col；Dream2 末段 `PostColAt(uv2)` 整幅替换，残留 +5 级已由 NODD2 复测分离。

#### 2.5 待补真值（动码前/并行）

- ~~原版相机组件 OnRenderImage 全局次序~~ **已补（2026-12-19 orderdump）**：`temp\orbit_order\o_1_00_at1_076_filters.txt` cameraComponents。主相机链本片序 GrayScale(80)→Aberration(91)→Dream2(112)→Movie(118)→Chroma2(136)→WSH(142)；ER 在 BGMovingCam 链。其余 80+ 支的 B/C 归属仍按 2.1.1 表，推广前逐段核对。
- §1.3 中 1802 / 2847 / 3092 三段滤镜名与开关归属二次核对。
- 上游靶分辨率：全屏 vs half；C 组 Movie 已复用 half_rt_，其余 C 组邻域核是否需降采样待核。
- 待解矛盾（OPEN_ITEM，2026-12-19 细化）：末段 Chroma2 块（`post.hlsl:1548-1558`）代码只写 `col.r/col.b`，`col.g` 理论保留 c0.g；但只开 Chroma2（`HYPERORBIT_NODD2=1`）帧实测 dots **R/G/B 三通道全 255/0**（grid 255/121），G 也被弄锐。已排除：末段主体 1047-1543 回采段本片均未激活（Filt2：Fisheye 0.5 边界不 >0.5、Waves -1 关、Aberration -0.001 关、ER 只动 bg 采样）；去 Chroma/DD2 帧同跑这些段仍糊（dots96/66），证明主体段不覆盖前景。疑 Chroma2 块内 `c0=col` 别名 / 寄存器写回波及 G 通道，需反汇编冻结 dxbc 核 Chroma2 块 G 通道指令，或显式 `col.g=c0.g` 做对照实验。对照帧：`temp\smx_probe\combo_split_nodd2\view.png`（点阵全锐）、`combo_split_nocd\view.png`（糊）。

### 路径 3：最小切片（推荐先做，验证后再推广）

- 不改全量链，只给**回采型段**引入"上游色靶"：复用现有 `post_split` 两段机制，先把当前 `col` 拷到一张中间靶，二次 PS 从该靶（而非 gScene）取样回采。
- 探针切片：先只修 **Dream2（2784）+ Chromatical2（2023-2026）** 两支，用 `smx_combo_blur_chroma` / Dream2 探针验证灰度与 movie 糊不再被冲掉，再逐支推广到 §1.3 清单。
- 优点：改动面最小、可逐支回归；不动颜色型段序。
- 前置核查：单 PS 内不能自读刚写的 RT（光栅化屏障），"上游色靶"至少需两段 pass；现有 post_split 两段可复用。

## 3. 工程约束与风险

- **CB 布局逐字节不变**：`PostConstants` 加字段会动像素/崩 shader（`源码拆分方案B评估.md` §2）。多 pass 复用同一 CB，`copy_mode` 扩值区分段即可。
- **RTV 描述符扩容**：加乒乓靶需把 `NumDescriptors` 从 `FRAME_COUNT+6` 上调，同步新增 RT 的 create/RTV/SRV/屏障状态。
- **回归面**：80+ 支已验收滤镜；任何 pass 调度/取样源改动都需刺激图目检 + 零像素差基线核对（`tools\verify4.ps1`/`check.ps1` 已停用，目检为准，见工程记忆 §59）。
- **浮点舍入**：pass 边界变化可能改 FMA 收缩点 → 像素漂移；换模型后必须重跑基线，不可假零差。

## 4. 建议下一步（路径 2 分阶段）

> 进度（2026-12-19）：**#11 归类骨架已落 2.1.1**（B 25 / C 16 / A、D 确证，20 段待核）；**#12 靶与描述符已落地**（W1/W2 全屏 R8G8B8A8 靶 + RTV FRAME_COUNT+6/+7 + SRV WORK1/2 槽，core.inl 890-895 range t12/t13 已绑，shader gWork1/gWork2 声明在位；**render.inl 屏障/RTV 绑定/调度尚未接**）。**#13 shader 预备**：col 起点按 copy_mode 选 gWork2/gWork1/gPost（post.hlsl:1041），新增 `ChainColAt` 上游靶取样；embed 5/5 + dxbc 一致，现状 mode0/旧两段行为不变。**#14 拓扑设计落 2.2.1**（P1 A→W1 / P2 Dream2→W2 / P3 Movie→gPost / P4 末段→backbuffer；copy_mode 编码 6.2/8.0/9.0/7.2，旧两段 6.0/7.0 保留）。

1. **任务 #11 逐段归类**：把 80+ 段按 2.1 判据落 A/B/C/D 归类表，标行号/开关；核对 §1.3 三段待查归属。【骨架完成，待核段在推广前补】
2. **任务 #12 靶与描述符**：加 W1/W2 乒乓靶、扩 RTV/SRV 堆、屏障与标志；不接滤镜先空跑通过。【资源/视图/堆扩容完成；range 与屏障留 #13】
3. **任务 #13 取样源**：`SceneColAt` 可切上游靶；先只接 Dream2 + Chroma2 两支探针。【探针阶段：gPost 复用现成 post_rt_ 作上游靶，灰度保住；隔离证明两段机制不破坏 Movie 糊；残留锐化定位到末段 Chroma2 的 fade=4 外推 + B/C 段序反了。**2026-12-19 触发放宽落地**：`render.inl` post_split 纳入 `chroma_on||dd2_on`（arcade 之外），含这两支的非 arcade 帧自动两段；探针 ws3_combo 无 env 自动 post_split=1，spread=0、grid 169/167、dots 101/71；主谱 65s/105s 强制两段对照零回归、bloom 未塌陷。待改：B 组位移按原版序排在 C 组 Movie 之前，而非末段尾；其余 B/C 段取样源与触发判定在 #14 推广。】
4. **任务 #14 逐支推广**：按归类表 B/C 组逐支 Blit，每支一支探针回归；全量改完重跑零像素差基线。
5. 路径 1 全量逐支 Blit 作为后续独立立项，不在本工程内动段序。

> 待核查项：§1.3 中 1802 / 2847 / 3092 三段滤镜名与开关；原版组件 OnRenderImage 全局次序（RenderDoc 抓帧补证）；上游靶分辨率（全屏 vs half）与 half_rt_ 是否复用。
