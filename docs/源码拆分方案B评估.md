# 源码拆分方案 B 评估（多 TU + 增量编译）

> 日期：2026-12-15 · 状态：**只评估，未实施** · 前提：方案 A（纯文本拆分）已完成并 5/5 通过，见 `docs\工程记忆.md` §1.1 与第 48 条。
> **2026-12-27 补注：已作废** —— 拆分最终按「阶段 1 + 阶段 2」落地（台账 6.665–6.667，`chart.cpp` 5077 → 3481 行）；文中 `chart_cache.cpp` 与缓存 magic 那段的前提，随 2026-12-19 磁盘缓存移除一并消失。只作决策留档。 <!-- DEADTERM-OK -->

## 0. 先摆实测数据（全部本轮亲手测）

| 项目 | LTO（现 build.ps1） | 关 LTO（同参数，输出到 temp） |
| --- | --- | --- |
| 全量构建耗时 | **50.7 s** | **45.6 s** |
| exe 大小 | **3,062,272 B** | **2,979,840 B**（−2.7%） |
| 单 TU 编译：`renderer.cpp`（含全部 .inl） | 10.3 s | — |
| 单 TU 编译：`chart.cpp`（202 KB） | **17.7 s** | — |
| `--smoke` EX4096 39 s n=350（2 轮） | p50 6.302 / 6.108，p99 9.769 / 10.058 | p50 6.024 / 6.109，p99 9.733 / 10.103 |
| 画面（SUPERMIX t=88 `--snap`） | 零差基线 | **max_diff=25，diff_bytes=21,585** |

三条结论先记住：

1. **构建时间的大头是编译，不是 LTO 链接**。8 个 TU 全编里 `chart.cpp` 17.7 s + `renderer.cpp` 10.3 s 就占 28 s；LTO 只比非 LTO 多 5 s。
2. **"关 LTO 热路径掉 3–8%" 在本项目不成立**。热路径（`render()` 9.3k 行）本来就整段在同一个 TU 里，LTO 拿不到额外跨 TU 内联；实测非 LTO 的 p50 与 LTO 同档甚至略快。
3. **关 LTO 会破零像素差**：同一份源码、同一份谱面，非 LTO 产物在 t=88 帧有 21,585 字节差（max 25/255）。原因是内联边界变了→FMA 收缩点变了→浮点舍入变了。**任何换编译模型的动作都必须重跑像素闸门，不能假零差。**

## 1. 新 TU 划分建议

目标不是"更多文件"，而是"改一行只重编一个小 TU"。按编译成本排序动手：

### 1.1 `chart.cpp`（第一优先，17.7 s）

按职责切 3 个 TU，共享 `chart.h`（对外接口不变）：

- `chart_parse.cpp`：`.adofai` 的 JSON 解析、砖/装饰/相机事件建表、`playable()` 等纯解析。
- `chart_cache.cpp`：`.horb` 缓存读写（**magic 仍是 HORB0076，绝不能动**；只搬函数，不改字节布局）。 <!-- DEADTERM-OK -->
- `chart_events.cpp`：事件求值辅助、`Twirl`/轨道等派生表。

风险：解析与缓存之间有隐式顺序依赖（先解析再写缓存、缓存命中的字段校验）。切分时只搬**已经独立的顶层函数**，任何"解析过程中顺带写缓存"的耦合先记录、不动。

### 1.2 `renderer`（第二优先，10.3 s）

`render.inl` 占代码量 6,316/9,916，编译时间几乎全在它。建议 4 个 TU：

- `render_device.cpp` ← `core.inl`（init/PSO/根签名/场景 RT）＋ `header.inl` 里的 shader 编译入口。
- `render_res.cpp` ← `textures.inl` + `decos.inl` + `tiles.inl` + `buffers.inl`（资源与缓存）。
- `render_body.cpp` ← `render.inl` + `hud.inl`（热路径，动它就重编这一段）。
- `render_diag.cpp` ← `diagnostics.inl`（读回/Bloom 读回/shutdown）。

**这一步的收益上限就是 ~10 s**，因为 `render()` 不能拆（拆函数体等于重写，另立项）。真正要减少"改一行全量重编"的痛点，`render_body.cpp` 单独编已经够了。

### 1.3 构建脚本

`build.ps1` 必须改成"每 TU 一个 .o + 时间戳/内容哈希判断是否重编 + 单次链接"，否则拆了 TU 也照样全编，收益为零。可用 `-MMD` 生成依赖文件，`.inl`/`.hlsl` 也要进依赖表（否则改了 `.inl` 不重编，比不拆更危险）。

## 2. 需要外迁的 static 清单

现在这些符号都在 `renderer` 的"一 TU 世界"里；拆 TU 后必须显式外提，否则断链或重复定义：

| 符号 | 现状 | 外迁方式 | 风险 |
| --- | --- | --- | --- |
| `thread_local g_par_worker` | 文件级，砖发射/并行 worker 共用 | 提为头里的 `inline thread_local` | 每 TU 一份实例会直接破坏"并行时跳过 prof 计数"的语义，必须 inline 单例 |
| `FrameProf` / `prof_now_ms` | 匿名 namespace | 提为头（`HYPERORBIT_PROF=1` 口径不变） | 结构布局不能变，否则 PROG 汇总行错位 |
| `FrameConstants` / `PostConstants` / `HoldConstants` / `SpriteConstants` / `SpriteInstCB` | 匿名 namespace | 提到共用头 | **CB 布局必须逐字节一致**，加一个字段就改像素/崩 shader |
| `kByteToUnit` / `kGlyphWan` / `kGlyphMei` | `constexpr` | 头里 `inline constexpr` | 用 `constexpr` 变量要防 ODR：必须 `inline` |
| `is_deco_mip_on` / `get_deco_tex_cap` | `static` 函数（内部 `static const` 缓存） | 提到 `texture_util`（单一 TU） | 每 TU 各一份 `static const` 会让开关在不同 TU 里结论不一致 |
| `build_rgba_mips` / `decode_png_wic` / `r_utf8_to_wide` | `static` | `texture_util` TU | 纯函数，风险低 |
| `wrap360` / `sweep_residual` / `pick_dir` / `eval_autoplay` | `static` / 全局自由函数 | `autoplay.cpp` 或头里 inline | `eval_autoplay` 被 render 每帧调，跨 TU 化会掉内联（须实测） |
| `JudgeWindows` / `judge_windows` / `judge_grade_for` / `margin_index` | `static` | 提到头 inline | 同上，热路径 |
| 5 个 `SHADER_SRC` 字符串 | `header.inl` | 单一 `shader_lib.cpp` | 分散到多 TU 会出现多份 `const char*` 与重复 `D3DCompile`，浪费且状态不一致 |

判断准则：**被两个以上 TU 引用的、带 `static` 缓存的、参与 CB 布局的，一律外提并保持单例**；只在单 TU 内用的，宁可留在原地不动。

## 3. 保留 `-flto` vs 关闭 `-flto`

### 保留 LTO

- 收益：跨 TU 内联仍在（对将来拆散的热路径有意义）；exe 3.06 MB。
- 成本：全量构建 50.7 s，比非 LTO 多 5 s，且**每次链接都重跑全量 LTO**——改一个小 TU 也要重链，增量收益被吃掉一部分。
- 风险：跨 TU 化后 LTO 的内联决策变化会**改浮点收缩点** → 像素漂移（本轮非 LTO 已实测出 21,585 字节差，LTO 跨 TU 同样有可能）。

### 关闭 LTO

- 收益：构建 45.6 s（−10%）、exe −2.7%、**热路径实测无回退**（p50 持平）；增量链接更快更可预测。
- 风险：一旦将来把 `render()` 周边又拆散到多 TU，跨 TU 内联消失，热路径可能真掉；exe 变小靠的是少做全局优化，不等于更快。
- 必须配套：关 LTO 后**重冻像素基线**（verify4 的 t53.0e / q1.0c4 会全 FAIL，这是预期现象，不是回归）。

### 建议路线

1. 先做 §1.1 `chart.cpp` 三拆 + `build.ps1` 增量（**不关 LTO**），预期全量 50 → ~40 s，改 `chart_parse.cpp` 只重编 ~6 s。
2. 再做 §1.2 renderer 四拆（**不关 LTO**），预期改 `render_body.cpp` 只重编 ~8 s。
3. 最后才评估关 LTO：拿第 1、2 步后的树做 A/B，用 §4 口径判定；若热路径无回退且接受重冻基线，再关。

## 4. "关 LTO 后热路径掉 3–8%" 的实测方案（同一 `--smoke` 口径）

固定口径（与验收一致，禁改）：

```
HYPERORBIT_W=1920  HYPERORBIT_H=1080  HYPERORBIT_PROF=1
HYPERORBIT_SMOKE_FRAMES=350  HYPERORBIT_SMOKE_SKIP=10
HyperOrbit.exe --smoke --start 39 <EX4096.adofai>
```

判据：

1. **交替 A/B，各 2 轮**（LTO→非 LTO→LTO→非 LTO），只比 `p50` / `p99`，不比 `mean`（本机 mean 抖动 6.1–6.5 ms）。
2. 取两轮中位数：`p50` 恶化 **>3% 且两轮同向** 判为回退；单轮异常不算。
3. **加两档物量**避免只看中段：`SUPERMIX --start 0`（n=1190，mean 口径）与 EX4096 整谱（`HYPERORBIT_FIT=1`）各 2 轮。
4. 同步跑像素闸门：`--snap` 3/33/88/198/268 s 逐像素对比。**任何构建模型变化都以"零差"为前提**，出现漂移先记录（max_diff / diff_bytes），再决定是否重冻基线，不允许"看上去一样"就放行。

本轮已按 1、2 条实测过一次（LTO vs 非 LTO，EX4096 39 s），结论是无回退；正式决策时在第 1、2 步拆完后重跑一遍即可。
