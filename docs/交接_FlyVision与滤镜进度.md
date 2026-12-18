# 交接：Fly_Vision 与滤镜复刻进度（2026-12-18 收尾）

新对话开场请先读本文件，再读 `docs\工程记忆.md`（§1 文档地图）。台账 `docs\原版对齐台账.md` 禁整读，按 6.4xx grep。

## 一、Fly_Vision（6.447）：WIP，已到平台，暂挂

**当前代码状态（已提交）**：除数固定 1.0、权重用 `fly_dist`（=Distortion）、k=1、`vec=(1−G,R)`、`col=SceneColAt(float2(uv2.x, 1−uv2.y))`。
**实测指标**：编码格谱场差 **155.2 px**，`|d|` 我方 178.3 vs 原版 179.3（幅度已对齐）。

**已核实为真的事实（不要重复推翻）**
- asm 13 条逐行核对，与实现一致；L33 `mad` 用的是 L32 的采样（q 处），读法无误。
- **位移权重 = Distortion（`_Value2` → cb0[2].z）**；`Fade`（`_Value3`）确实是 public 也能写进材质，但**不改变位移**。
- **`Value4` 是 private 字段** ⇒ 谱面驱动不了，恒为 1.0 ⇒ **k=1 结构性成立**。
- `vec=(1−G,R)` 结构正确：贴图 G 沿 x、R 沿 y 都是线性斜坡（B 径向），这正是位移场严格可分离的原因。
- 除数**不是** `_Value2`：若用 0.25 会让贴图周期重复 8 次，而实测全屏只有一条斜坡 ⇒ 除数 ≥ 1。
- 符号翻转假设已否（(+1,+1)=171 最好，其余 322/353/448）。
- 已排除：288 组通道配对、3 种 off 结构、4 种 k 形态、D 全范围、q 的自由线性映射、t0 拿错贴图（512×512 只有 Fly_VisionFX 一张）。

**平台结论**：在「vec 来自该贴图 + `uv2=z(vec−uv)+uv`」这一族内，下界约 **150 px**，调参无效。
**卡点**：只剩 `cb0[4]`（`_MainTex_ST`）与 `CB0[2].y`（除数）两个**不被谱面驱动**的常量，只能 qrenderdoc 手看 `temp\flycap\rdc\cap_frame686.rdc`（`renderdoccmd` 无法导出常量缓冲）。

**可复用工具（temp\）**：`cmp_field.py`（我方 vs 原版逐点场差）、`calib.py`（预测器校准，对我方 63 px，可信）、`fit_div.py`/`scan_vec.py`/`scan_form.py`/`fit_st.py`/`sweep_d.py`（各类假设筛选）、`an_cell.py`（编码格解码）、`cv_fit.py`（多谱场拟合）。

## 二、勘误（务必照此）

- 台账里 **6.448 Colors_BleachBypass「待落码」那段作废** —— 该支早在 **6.399** 已完成并接线（`chart.h`/`chart.cpp`/`vfx.h`/`vfx.cpp` 共约 20 处）。
- 「Value4 无效」的旧结论作废（那次 prop 没写进材质）；正确结论是**它 private，永远用不到**。

## 三、下一步建议

1. 从缺口清单挑 **FX_ZebraColor**（PS 1828 B，参数 `_TimeX/_Distortion/_Value`，无外挂贴图）。
2. 动手前**先 `Select-String` 确认确实没实现**（上次因没查把已完成的 BleachBypass 重做了一轮）。
3. 流程：`python temp\mk_asm.py "<短名>"` → `fxc /dumpbin /Fc` 读全 → 按真值写公式 → 七处接线 → `.\build.ps1` → 刺激谱对拍目检。
4. 缺口约 80 支，清单在 `docs\工程记忆.md` 与台账 6.4xx 段落。

## 四、纪律（用户已定，勿违）

只取真值不试参；缺源码自己反编译、缺贴图自己导出；只抓刺激谱不抓真实谱；不改谱面只改代码；产物只放 `temp`；只启 OrbitProbe、其它 Mod 全禁；验收看刺激图目检，**不跑 verify4 / check**；必须 Release 产物；结论变了要勘误，不能把 WIP 记成完成。
