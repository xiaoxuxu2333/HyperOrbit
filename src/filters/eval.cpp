// 6.559：滤镜求值的驱动 —— 从 vfx.cpp 的 eval_filters_from_list 整段搬出（原 2086-4403）。
//   84 个滤镜的块体已经切到 src\filters\<FilterType>.cpp，这里只剩：
//     ① 初始化（filter_val 归中位、blur/radial 缺省、各 _TimeX 累加器清零）
//     ② 事件循环骨架（外圈 disableOthers / filter_rank / fdbg，内圈「轮到谁就调谁」）
//     ③ 收尾（Waves / LightWater 的关断结算、gen 槽的时间口径、hue / tvnoise…）
//   收尾那段是**跨滤镜**的公共逻辑，所以留在这里，没有拆成一个滤镜一份。
#include "filters/filter_temps.h"
#include "filters/gen_meta.h"

#include "config.h"
#include "events/ev_common.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

namespace ho::filters {

using ho::events::eval_progress;

void eval_all(const std::vector<FilterEvent>& events, int64_t t_ns, int target_plane, VfxState& out,
              bool legacy_tween) {

    // SetFilter / SetFilterAdvanced
    for (size_t i = 0; i < static_cast<size_t>(FilterType::Count); ++i) {
        // 6.276：Fisheye 的"关掉"值不是 0 —— 着色器以 _Distortion=0.5 为中性点（t=_Distortion-0.5，
        //   t=0 → 恒等），而 intensity=0 落地 Distortion=0 → t=-0.5 仍有枕形畸变。
        //   原版实测（charts\filters\all_filters.adofoi）：I=0 meanabs=68.50、I=50 与基准逐字节相同。
        //   ⇒ 关闭态必须回到 0.5，否则"关滤镜"会变成"上滤镜"。
        // Waves 同理——wave_1.asm 里 W=WaveIntensity 直接进 sin/cos 相位，
        //   W=0 仍产生 0.005*cos(-10*(0.10tx+v)) 的位移（原版 I=0 段 meanabs=4.93），所以用 -1 表示关闭。
        // 6.523：LightWater 同理，但真值来源是**组件开关**而不是强度——Light_Water2.OnRenderImage
        //   （temp\evidence\lightwater_il.txt）没有任何强度哨兵，只有 `SCShader != null` 就无条件 Blit；
        //   ffxSetFilterPlus.SetFilter 是 `monoBehaviour.enabled = fEnable; if (!fEnable) return;`
        //   ⇒ 原版 LightWater 的开关态完全由 **enabled** 决定、关态**不写** Intensity（残留旧值）。
        //   组件默认 disabled（172 s 运行时 dump：LightWater=1.110 但 en=False）⇒ 从未被事件碰过时
        //   必须视为关闭。用 -1 表示关闭（与 Waves 同款）。
        float nv = 0.0f;
        if (i == static_cast<size_t>(FilterType::Fisheye)) nv = 0.5f;
        else if (i == static_cast<size_t>(FilterType::Waves)) nv = -1.0f;
        else if (i == static_cast<size_t>(FilterType::LightWater)) nv = -1.0f;
        out.filter_val[i] = nv;
    }
    out.blur_movie = 0.0f;
    out.blur_radius = 0.0f;
    out.blur_factor = 200.0f;
    out.blur_fast = 1.0f;
    out.tvnoise_on = false;
    out.tvnoise_fade = 1.0f;
    out.tvnoise_add = 0.0f;
    out.tvnoise_dist = 0.0f;
    out.tvnoise_time = 0.0f;
    out.radial_blur = 0.0f;
    out.radial_mov_x = 0.5f;
    out.radial_mov_y = 0.5f;
    out.radial16_blur = 0.0f;
    out.radial16_mov_x = 0.5f;
    out.radial16_mov_y = 0.5f;
    out.gtherma_on = false;
    out.gtherma_switch = 1.0f;
    out.gtherma_fade = 0.0f;
    out.gneon_on = false;
    out.gneon_switch = 1.0f;
    out.gneon_fade = 0.0f;
    out.petals_on = false;
    out.petals_t0 = 0.0f;
    out.petals_start_time = 6.0f;
    int64_t tv_t0_ns = 0;
    bool tv_seen = false;
    int64_t hue_t0_ns = 0;
    bool hue_seen = false;
    // 6.356：Compression 的 _TimeX 是"边开边累加"（原版 OnRenderImage: TimeX += deltaTime），
    //   与 hue/arcade 那种"从最近一次开启算起"不同 —— _filters.txt 三点实测 2.5076 / 5.5042 / 8.4934
    //   正好是 1 + 各段启用时长之和（1.5 / 4.5 / 7.5）。这里按区间累加还原。
    int64_t comp_acc_ns = 0;
    int64_t comp_on_t = -1;
    // 6.443：TV_Videoflip 的 _TimeX 同 Compression 口径（1 + Σ启用时长，>100 归零）
    int64_t tflip_acc_ns = 0;
    int64_t tflip_on_t = -1;
    // 6.444：Distortion_Flush 的 _TimeX 同口径
    int64_t flush_acc_ns = 0;
    // 6.449：FX_ZebraColor 的 _TimeX 同口径（1 + Σ启用时长，>100 归零）
    int64_t zebra_on_t = -1;
    int64_t zebra_acc_ns = 0;
    // 6.450/6.451：Circle/HV 的 PS 不读 _TimeX，无需区间累加（Tunnel 复用再补）
    int64_t flush_on_t = -1;
    // 6.386：Waves 的 _TimeX —— _filters.txt 实测 t=13 ⇒ 5.006、t=17 ⇒ 8.003，
    //   等于「首个 Waves 启用时刻（谱里 t=8 = floor 5）起算的启用时长」，**不含 +1**。
    //   这里按区间累加还原（与 Compression 同机制，只是不带 1.0 基线）。
    int64_t waves_acc_ns = 0;
    int64_t waves_on_t = -1;
    // 6.393：LightWater 的 _TimeX（原版 OnRenderImage：`TimeX += deltaTime; if (TimeX > 100) TimeX = 0`，
    //   .ctor 初值 1.0 ⇒ 与 Compression 同口径但要 +1 基线）
    int64_t lw_acc_ns = 0;
    int64_t lw_on_t = -1;
    int64_t bn_acc_ns = 0;   // 6.404：Blur_Noise 的 _TimeX 累加
    int64_t bn_on_t = -1;
    int64_t gb_on_t = -1;    // 6.420：FX_8bits_gb 首次被添加时刻（_TimeX = 1 + 自此刻起的时长）
    int64_t fxscan_on_t = -1; // 6.426：FX_Scan 首次被添加时刻（同一套 _TimeX 模型）
int64_t tvo_on_t = -1;  // 6.416：TV_Old 首次被添加的时刻（T = 1 + 自此刻起的连续时长，禁用不清零）
    int64_t tar_acc_ns = 0;  // 6.405：TV_Artefact 的 _TimeX 累加
    int64_t tar_on_t = -1;
    [[maybe_unused]] int64_t ctv_acc_ns = 0;  // 6.406：TV_Chromatical 的 _TimeX 累加（初值 0，×2）
    int64_t ctv_on_t = -1;
    int64_t dd_on_t = -1;
    int64_t gen_acc_ns[VfxState::kGenFilterCap]{};
    int64_t gen_on_t[VfxState::kGenFilterCap];
    for (size_t g = 0; g < VfxState::kGenFilterCap; ++g) {
        gen_on_t[g] = -1;
        out.gen[g] = VfxState::GenFilterSlot{};
        if (g < std::size(kGenMeta)) {
            for (int k = 0; k < 16; ++k) out.gen[g].p[k] = kGenMeta[g].def_p[k];
            out.gen[g].col[0] = kGenMeta[g].def_col[0];
            out.gen[g].col[1] = kGenMeta[g].def_col[1];
            out.gen[g].tex_id = kGenMeta[g].tex_id;
        }
    }
    int64_t tvh_on_t = -1;
    int64_t dfg_on_t = -1;
    int64_t dd2_on_t = -1;
    // 6.534：Dream2 / TV_VHS 的 _TimeX 改成「1 + Σ启用时长」（与 Compression/TV_Artefact 同口径）。
    //   真值 il_6534_d2_tvh.txt：两个组件的 OnRenderImage 都是
    //     `TimeX += deltaTime; if (TimeX > 100) TimeX = 0; SetFloat("_TimeX", TimeX)`，
    //   即 **只在启用期间累加**、禁用时冻结、重新启用接着走。旧实现用 `1 + (t − on_t)`：
    //     · Dream2 禁用时不清 on_t ⇒ 重新启用后把禁用那段也算进去（超前）
    //     · TV_VHS 禁用时 on_t 清 −1 ⇒ 重新启用从 1 重来（丢掉已累计）
    //   两者都与 IL 不符，改成 acc（禁用时把本段折进 acc）。
    int64_t dd2_acc_ns = 0;
    int64_t tvh_acc_ns = 0;
    int64_t tvq_on_t = -1;        // 6.413：TV_Noise 的段起        // 6.412：Dream2 的段起        // 6.411：Distortion_Flag 的段起        // 6.410：TV_VHS 的段起（_TimeX = 1 + 本段秒）        // 6.409：Distortion_Dream 的段起（_TimeX = 1 + 本段秒；实测跨段累加更差）
    int64_t gl2_on_t = -1;       // 6.408：FX_Glitch2 的段起
    int64_t tvd_on_t = -1;       // 6.407：TV_Distorted 的段起（TimeX 每段从 1 起）
    // 6.358：TV_LED 的 _TimeX 与 Compression 同语义（1 + Σ启用时长），另需 _Size = RoundToInt(5fI)
    int64_t led_acc_ns = 0;
    int64_t led_on_t = -1;
    int64_t bliz_acc_ns = 0;   // 6.362：Blizzard 的 _TimeX 区间累加
    int64_t bliz_on_t = -1;
    int64_t rain_acc_ns = 0;   // 6.364：Rain 的 _TimeX 区间累加（同口径）
    int64_t rain_on_t = -1;
    int64_t funk_acc_ns = 0;   // 6.395：Funk 的 _TimeX 区间累加（1 + Σ启用时长）
    int64_t funk_on_t = -1;
    int64_t e80_acc_ns = 0;    // 6.395：EightiesTV(TV_80) 同口径
    int64_t e80_on_t = -1;
    int64_t f50_acc_ns = 0;    // 6.576：FiftiesTV(TV_50) 同口径
    int64_t f50_on_t = -1;
    int64_t arc_acc_ns = 0;    // 6.578：Arcade(TV_ARCADE) 同口径（原版 OnRenderImage 每帧 += deltaTime）
    int64_t arc_on_t = -1;
    int64_t glitch_acc_ns = 0; // 6.749：Legacy FX_Glitch1 的 _TimeX 同口径（1 + Σ启用时长，>100 归零）
    int64_t glitch_on_t = -1;
    uint8_t filter_from_adv[static_cast<size_t>(FilterType::Count)]{};
    // 6.535：advanced / legacy 缺省语义分路（本轮核心）
    //   真值 `temp\evidence\adofai_src\ffxSetFilterAdvancedPlus.cs`：
    //     · L167 `bool flag = initializedFilters[targetObject].Contains(filterName)` —— 「这个 (目标, 滤镜)
    //       以前跑过 StartEffect 没有」，不是"本帧第一次"；L326 在每次 StartEffect 末尾 Add（enabled=false 也 Add）。
    //     · L197 `bool flag8 = !filterProperties.TryGetValue(field.Name, out value3)` —— 本次事件有没有给这个键。
    //     · L205（float）/L235（int）：`num3 = (!flag8) ? value/unit : (flag ? num2 : 0f)`，
    //       `num2` = 组件字段**当前值** ⇒ **首启缺 prop 写 0、已初始化缺 prop 保持当前值**。
    //       Color 的对应式是 L265 `(flag ? color : Color.white)`、Vector2 是 L299 `Vector2.zero`。
    //     · L163-166 `if (disableOthers) ResetFilters(targetObject, resetAll:false)`：把**别的**用过的组件
    //       `enabled=false` 且字段回滚到 `filterOriginalValues`（= 首次 StartEffect 时的值 = `.ctor` 缺省）；
    //       `resetAll:false` **不清 initializedFilters** ⇒ 回滚后再启用且缺 prop 时取到的是 `.ctor` 值。
    //     · legacy `ffxSetFilterPlus.SetFilter(f, en, intensity)` 才是"缺 prop 就走 `.ctor` 缺省"。
    //   ⇒ 我方：`adv_sem` 为真时按三态取值（given / 0 / current），否则维持既有 `.ctor` 口径。
    //   环境变量 `HYPERORBIT_ADV_LEGACY_DEFAULTS=1` 强制走旧口径（对照用）。
    constexpr size_t kFidCap = static_cast<size_t>(FilterType::Count);
    bool adv_started[kFidCap]{};
    bool adv_reset[kFidCap]{};   // 被 disableOthers 回滚到 .ctor 过的标记
    bool leg_enabled[kFidCap]{};
    const bool kAdvLegacyDefaults = EngineConfig::get().raw("HYPERORBIT_ADV_LEGACY_DEFAULTS") != nullptr;
    for (const auto& fe : events) {
        if (fe.t_ns > t_ns) break;
        if (target_plane >= 0 && fe.plane != target_plane) continue;
        float u = eval_progress(t_ns, fe.t_ns, fe.duration_ns, fe.ease);
        const size_t fid_i = static_cast<size_t>(fe.filter_id);
        if (!fe.advanced && fid_i < kFidCap) {
            if (!leg_enabled[fid_i] && fe.enabled && fe.duration_ns > 0 && !legacy_tween) {
                out.filter_val[fid_i] = (fid_i == static_cast<size_t>(FilterType::Fisheye)) ? 0.5f : 0.0f;
            }
            leg_enabled[fid_i] = (fe.enabled != 0);
        }
        const bool adv_sem = (fe.advanced != 0) && !kAdvLegacyDefaults;
        const bool adv_started_before = (fid_i < kFidCap) ? adv_started[fid_i] : false;
        const bool adv_reset_before = (fid_i < kFidCap) ? adv_reset[fid_i] : false;
        // 三态取值：given（本次给了）/ 0（advanced 首启没给）/ current 或 .ctor（已初始化过没给）
        FilterTemps F{fe, u, out, adv_sem, adv_started_before, adv_reset_before,
                    bliz_acc_ns, bliz_on_t, bn_acc_ns, bn_on_t, comp_acc_ns, comp_on_t, ctv_on_t, dd2_acc_ns, dd2_on_t, dd_on_t, dfg_on_t, e80_acc_ns, e80_on_t, f50_acc_ns, f50_on_t, filter_from_adv, flush_acc_ns, flush_on_t, funk_acc_ns, funk_on_t, fxscan_on_t, gb_on_t, gl2_on_t, led_acc_ns, led_on_t, rain_acc_ns, rain_on_t, tar_acc_ns, tar_on_t, tflip_acc_ns, tflip_on_t, tv_seen, tv_t0_ns, tvd_on_t, tvh_acc_ns, tvh_on_t, tvo_on_t, tvq_on_t, zebra_acc_ns, zebra_on_t, arc_acc_ns, arc_on_t,
                    glitch_acc_ns, glitch_on_t};
        // 三态取值的转发（原 [&] lambda 本体已搬进 FilterTemps::ap，这里只留名字）
        auto ap = [&F](bool provided, float given, float ctor_def, float current) -> float {
            return F.ap(provided, given, ctor_def, current);
        };
        if (fe.advanced && fid_i < kFidCap) { adv_started[fid_i] = true; adv_reset[fid_i] = false; }
        if (EngineConfig::get().fdbg) {
            std::fprintf(stderr, "[Fev] t=%.3f id=%u int=%g en=%d disoth=%d dur=%.2f u=%.3f\n",
                         static_cast<double>(fe.t_ns) / 1e9, static_cast<unsigned>(fe.filter_id),
                         static_cast<double>(fe.intensity), static_cast<int>(fe.enabled),
                         static_cast<int>(fe.disable_others),
                         static_cast<double>(fe.duration_ns) / 1e9, static_cast<double>(u));
        }
        if (fe.filter_id > 0 && fe.filter_id < static_cast<uint8_t>(FilterType::Count) &&
            out.filter_rank[fe.filter_id] == 0) {
            out.filter_rank[fe.filter_id] = static_cast<uint16_t>(++out.filter_rank_next);
        }
        // 6.6xx：动态段（加载期 AddComponent）只认 advanced；legacy SetFilter 不装组件，不能占序。
        if (fe.advanced && fe.filter_id > 0 && fe.filter_id < static_cast<uint8_t>(FilterType::Count) &&
            out.filter_rank_adv[fe.filter_id] == 0) {
            out.filter_rank_adv[fe.filter_id] = static_cast<uint16_t>(++out.filter_rank_adv_next);
        }
        // 6.658：背景层组件链自己一份首现序（两条链互不插序，见 vfx.h 注释）。
        if (fe.advanced && fe.plane == 0 && fe.filter_id > 0 &&
            fe.filter_id < static_cast<uint8_t>(FilterType::Count) &&
            out.filter_rank_adv_bg[fe.filter_id] == 0) {
            out.filter_rank_adv_bg[fe.filter_id] = static_cast<uint16_t>(++out.filter_rank_adv_bg_next);
        }
        if (fe.disable_others && (target_plane >= 0 || fe.plane == 1)) {
            for (size_t i = 0; i < static_cast<size_t>(FilterType::Count); ++i) {
                // 6.276：重置方向必须朝"恒等值"而不是 0（Fisheye 的恒等值是 0.5，见上面 init 注释）。
                // Waves 的"关"是 -1（wave_1.asm 里 W=0 仍产生 0.005*sin 位移，见 init 注释），
                //   重置到 0 会让 Waves 在从未启用过的时段被当成"已启用、强度 0"整屏抖动 ±0.014 UV。
                // 6.523：LightWater 的"关"也是 -1（组件 disabled 即关闭，见 init 注释）。
                float n = (i == static_cast<size_t>(FilterType::Fisheye)) ? 0.5f
                        : (i == static_cast<size_t>(FilterType::Waves)) ? -1.0f
                        : (i == static_cast<size_t>(FilterType::LightWater)) ? -1.0f
                        : 0.0f;
                // 6.520：WideScreenHorizontal 不受 disableOthers 波及。
                //   真值：13.62 s（≈floor 43）原版 CameraFilterPack_TV_WideScreenHorizontal 仍 en=True、
                //   _Value=0.5345（来自 floor 3 的 True 事件），而谱面 floor 3/87 有多条
                //   disableOthers=true（含 advanced 的 AAA_SuperComputer false）。旧代码把这支一起
                //   归零 ⇒ 上下黑边（约 23% 高）整段丢失，画面因此比原版亮一大截。
                if (i != fe.filter_id && filter_from_adv[i] == fe.advanced)
                    out.filter_val[i] = n + (out.filter_val[i] - n) * (1.0f - u);
                // 6.535：被 disableOthers 波及到的滤镜，字段按原版回滚到 `.ctor` 缺省
                //   （ffxSetFilterAdvancedPlus.cs:163-166 → ResetFilters(resetAll:false) → ResetFilterValues）
                if (adv_sem && i != fe.filter_id && adv_started[i]) adv_reset[i] = true;
            }
            // SRC: ffxSetFilterAdvancedPlus.cs:163-166 vs ffxSetFilterPlus.cs:70-84 ——
            //   legacy 与 advanced 各自只 Reset 自己模块用过的组件。
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::NoiseTV3)) {
                out.tvnoise_on = false;
                out.tvnoise_add *= (1.0f - u);
                out.tvnoise_dist *= (1.0f - u);
                out.tvnoise_fade += (1.0f - out.tvnoise_fade) * u;   // 回到「无效果」
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Aberration)) out.chroma_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::PlanetMars)) {
                out.mars_on = false;
                out.mars_fade = 0.0f;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::BrightContrastSat)) {
                out.bcs_on = false;
            }
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Petals) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::PetalsInstant)) {
                out.petals_on = false;
            }
            if (fe.filter_id != static_cast<uint8_t>(FilterType::Arcade)) {
                if (fe.advanced) out.arcade_on_adv = false;
                else out.arcade_on_leg = false;
                out.arcade_on = out.arcade_on_leg || out.arcade_on_adv;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Blur)) out.blur_movie = 0.0f;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::RadialBlur)) out.radial_blur = 0.0f;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::RadialBlur16)) out.radial16_blur = 0.0f;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::GradTherma)) {
                out.gtherma_on = false;
                out.gtherma_fade = 0.0f;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::GradNeon)) {
                out.gneon_on = false;
                out.gneon_fade = 0.0f;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::BlurHole)) out.bh_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::OldMovie2)) {
                out.om2_on = false;
                out.om2_fade = 0.0f;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::GlowColor)) {
                out.glow_color_on = false;
                out.glow_color_int = 0.0f;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Glow)) {
                out.glow_on = false;
                out.glow_int = 0.0f;
            }
            // 6.520：**废止** 6.82 的"H 被 disableOthers 永久闩锁"（原 vfx.h ws_h_block）。
            //   13.62 s 运行时真值：谱面里 3 号砖有 SetFilterAdvanced(AAA_SuperComputer, false,
            //   disableOthers=true)，按旧闩锁我方 H 立刻关死；但原版同刻
            //   CameraFilterPack_TV_WideScreenHorizontal 仍是 en=True（_Value=0.5345），
            //   且画面上下带确实全黑（TM/BM patch = 0,3,5 / 1,3,4）。
            //   ⇒ disableOthers 不会关掉 WideScreenHorizontal，H 只跟随自己的 enabled 事件。
            out.ws_h_block = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::WideScreenV)) out.ws_v_on = false;
            // 6.356：Sharpen / Compression 只注册在 legacy 的 filterToComp（scrVfxPlus.cs:122-149），
            //   所以只有 legacy 的 disableOthers 会关掉它们。
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Sharpen)) out.sharpen_on = false;
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Compression)) out.comp_on = false;
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Neon)) out.neon_on = false;
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::LED)) out.led_on = false;
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Blizzard)) out.bliz_on = false;
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Static)) out.static_on = false;
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::LightWater)) out.lw_on = false;
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Funk)) out.funk_on = false;
            if (!fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::EightiesTV)) out.e80_on = false;
            if (filter_from_adv[static_cast<size_t>(FilterType::Rain)] == fe.advanced &&
                fe.filter_id != static_cast<uint8_t>(FilterType::Rain)) out.rain_on = false;
            if (filter_from_adv[static_cast<size_t>(FilterType::VHS)] == fe.advanced &&
                fe.filter_id != static_cast<uint8_t>(FilterType::VHS)) {
                out.vhs_on = false;
                out.vhs_vintage = false;
            }
            if (filter_from_adv[static_cast<size_t>(FilterType::Glitch)] == fe.advanced &&
                fe.filter_id != static_cast<uint8_t>(FilterType::Glitch)) {
                // 6.749：disableOthers 把组件 enabled 置 false ⇒ OnRenderImage 停止累加，须在此关掉区间。
                if (out.glitch_on && glitch_on_t >= 0) {
                    glitch_acc_ns += std::max<int64_t>(0, fe.t_ns - glitch_on_t);
                    glitch_on_t = -1;
                }
                out.glitch_on = false;
            }
            // 6.383 + 补全：advanced 模块注册的所有滤镜，disableOthers=true 时一并清零
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::EdgeEdge)) out.edge_edge_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorSwitching)) out.cs_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorsRgbClamp)) out.rgbc_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ExtraRotation)) out.er_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::Dissipation)) out.diss_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FullColors)) out.fc_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ElectricGradient)) out.eg_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::VisionTunnel)) out.tun_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::EarthQuake)) out.eq_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::SuperComputer)) out.sc_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorsBrightness)) out.cbright_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::BleachBypass)) out.cbleach_on = false;
            if (fe.advanced &&
                fe.filter_id != static_cast<uint8_t>(FilterType::EdgeBlackLine) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::EdgeGolden) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::EdgeSobel) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::EdgeSigmoid)) {
                out.edge_on = false;
                out.edge_fade = 0.0f;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::TVOld)) out.tvold_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::TVRgb)) out.tvrgb_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DrawingLaplacian)) {
                out.lap_on = false;
                out.lap_fade = 0.0f;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FX8bitsGb)) out.gb_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DrawingToon)) out.toon_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DrawingComics)) out.comics_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DrawingLines)) out.dlines_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FXGrid)) out.fxgrid_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FXScan)) out.fxscan_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorsThreshold)) out.thr_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorsAdjustColorRGB)) out.cargb_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorRGBMul)) out.rgbmul_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FXMirrorFlag)) out.mirror_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorsDarkColor)) out.dc_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorYUV)) out.yuv_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorsHSV)) out.hsv_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DistortionHeat)) out.heat_on = false;
            if (fe.advanced) {
                for (size_t g = 0; g < VfxState::kGenFilterCap; ++g) {
                    const uint8_t gid = static_cast<uint8_t>(static_cast<size_t>(FilterType::GenFirst) + g);
                    if (fe.filter_id != gid) {
                        out.gen[g].on = false;
                        if (gen_on_t[g] >= 0) { gen_acc_ns[g] += fe.t_ns - gen_on_t[g]; gen_on_t[g] = -1; }
                    }
                }
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FilmColorPerfection)) out.fcp_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DistortionBigFace)) out.bf_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DistortionLens)) out.lens_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FXSpot)) out.spot_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::TVVideoflip)) out.tvflip_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DistortionFlush)) out.flush_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FXDotCircle)) out.dotc_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FlyVision)) out.fly_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FXZebraColor)) out.zebra_on = false;
            if (fe.advanced &&
                fe.filter_id != static_cast<uint8_t>(FilterType::WideScreenCircle) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::WideScreenHV)) {
                out.vig_on = false;
            }
            if (fe.advanced) out.vigh_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorsNewPosterize)) out.np_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::ColorNoise)) out.cnoise_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::BlurDither2x2)) out.cdith_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::BlurNoise)) out.bnoise_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::TVArtefact)) out.tar_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::TVChromatical)) out.ctv_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::TVDistorted)) out.tvd_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::TVNoise)) out.tvq_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DistortionDream2)) {
                // 6.534：关掉时把本段折进 acc（原版 TimeX 只在启用期间累加）
                if (out.dd2_on && dd2_on_t >= 0) {
                    dd2_acc_ns += std::max<int64_t>(0, fe.t_ns - dd2_on_t);
                    dd2_on_t = -1;
                }
                out.dd2_on = false;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DistortionFlag)) out.dfg_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::TVVhs)) {
                if (out.tvh_on && tvh_on_t >= 0) {
                    tvh_acc_ns += std::max<int64_t>(0, fe.t_ns - tvh_on_t);
                    tvh_on_t = -1;
                }
                out.tvh_on = false;
            }
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::DistortionDream)) out.dd_on = false;
            if (fe.advanced && fe.filter_id != static_cast<uint8_t>(FilterType::FXGlitch2)) out.gl2_on = false;
            if (fe.advanced &&
                fe.filter_id != static_cast<uint8_t>(FilterType::GradAnsi) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::GradDesert) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::GradFire) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::GradHue) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::GradStripe) &&
                fe.filter_id != static_cast<uint8_t>(FilterType::GradTech)) {
                out.g2_on = false;
                out.g2_fade = 0.0f;
            }
        }
        if (fe.filter_id > 0 && fe.filter_id < static_cast<uint8_t>(FilterType::Count)) {
            filter_from_adv[fe.filter_id] = fe.advanced;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::OldMovie2)) {
            ho::filters::apply_OldMovie2(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::BlurHole)) {
            ho::filters::apply_BlurHole(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::RadialBlur)) {
            ho::filters::apply_RadialBlur(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::RadialBlur16)) {
            ho::filters::apply_RadialBlur16(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::GradTherma)) {
            ho::filters::apply_GradTherma(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::GradNeon)) {
            ho::filters::apply_GradNeon(F);
            continue;
        }
        // 6.414：Gradients 族其余 6 支（Ansi / Desert / Fire / Hue / Stripe / Tech）
        {
            int gk = 0;
            switch (static_cast<FilterType>(fe.filter_id)) {
                case FilterType::GradAnsi:   gk = 1; break;
                case FilterType::GradDesert: gk = 2; break;
                case FilterType::GradFire:   gk = 3; break;
                case FilterType::GradHue:    gk = 4; break;
                case FilterType::GradStripe: gk = 5; break;
                case FilterType::GradTech:   gk = 6; break;
                default: break;
            }
            if (gk != 0) {
                    if (fe.enabled) {
                    // 真值（RenderDoc CB）：Ansi pass cb0[2] = (x, Switch, Fade, x)，
                    //   props 100 ⇒ Switch=1.0 / Fade=1.0 ⇒ 组件值 = props/100（组件单位是 0..1）。
                    //   实测 Fade=1.0 时 out = g（纯 -1/0/1），正是原版 8 色二值画面；Fade=0.5 是渐变中途。
                    float tsw = ap(fe.cp_aber >= 0.0f, fe.cp_aber / 100.0f, 1.0f, out.g2_switch);
                    float tfd = ap(fe.cp_fade >= 0.0f, fe.cp_fade / 100.0f, 0.0f, out.g2_fade);
                    if (!out.g2_on) { out.g2_switch = tsw; out.g2_fade = tfd; }
                    else {
                        out.g2_switch += (tsw - out.g2_switch) * u;
                        out.g2_fade += (tfd - out.g2_fade) * u;
                    }
                    out.g2_kind = gk;
                    out.g2_on = true;
                } else {
                    out.g2_fade += (0.0f - out.g2_fade) * u;
                    if (u >= 1.0f || out.g2_fade < 1e-4f) { out.g2_on = false; out.g2_fade = 0.0f; }
                }
                continue;
            }
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::BrightContrastSat)) {
            ho::filters::apply_BrightContrastSat(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsBrightness)) {
            ho::filters::apply_ColorsBrightness(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::BleachBypass)) {
            ho::filters::apply_BleachBypass(F);
            continue;
        }
        // 6.415：Edge 四支（ebl / egold / esob / esig _01.asm，均 ps_4_0 单 pass，都不读 _TimeX）
        //   BlackLine：5×5 核（中心 24、其余 -1，偏移步长 0.01 屏），sum 三通道和 < 2.4 → 输出黑
        //   Golden：四角 ±1.5 px 亮度（dot(c,(1/3,1/3,1/3))）差 → sqrt(max|d|)*(4.5,1.8,-1.5)+(0.1,0.18,0.3)
        //   Sobel：3×3、单点值取 length(c)（不是亮度），out.rgb = sqrt(gx²+gy²)
        //   Sigmoid：3×3（中心 8、其余 -1）三通道总和 → t=sum/(10-_Gain)-0.18 → 2*(1-1/(1+exp(-12.984256t)))
        //   _Gain 只有 Sigmoid 的 OnRenderImage 里 SetFloat（IL temp\il_Edge_Sigmoid.txt:1152D），.ctor 3.0
        if (fe.filter_id == static_cast<uint8_t>(FilterType::EdgeBlackLine) ||
            fe.filter_id == static_cast<uint8_t>(FilterType::EdgeGolden) ||
            fe.filter_id == static_cast<uint8_t>(FilterType::EdgeSobel) ||
            fe.filter_id == static_cast<uint8_t>(FilterType::EdgeSigmoid)) {
            ho::filters::apply_EdgeBlackLine(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::BlurNoise)) {
            ho::filters::apply_BlurNoise(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FXGlitch2)) {
            ho::filters::apply_FXGlitch2(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVNoise)) {
            ho::filters::apply_TVNoise(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionDream2)) {
            ho::filters::apply_DistortionDream2(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionFlag)) {
            ho::filters::apply_DistortionFlag(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVVhs)) {
            ho::filters::apply_TVVhs(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionDream)) {
            ho::filters::apply_DistortionDream(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVDistorted)) {
            ho::filters::apply_TVDistorted(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVChromatical)) {
            ho::filters::apply_TVChromatical(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVArtefact)) {
            ho::filters::apply_TVArtefact(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::BlurDither2x2)) {
            ho::filters::apply_BlurDither2x2(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorNoise)) {
            ho::filters::apply_ColorNoise(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::PlanetMars)) {
            ho::filters::apply_PlanetMars(F);
            continue;
        }
        // Blur_Movie：原版 CameraFilterPack_Blur_Movie 的字段是 Radius(float,%) / Factor(float,%)
        // / FastFilter(int)；这里只记录状态，具体 shader 数学在 renderer 的 post pass 里复刻
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Blur)) {
            ho::filters::apply_Blur(F);
        }
        if (fe.cp_glow) {
            // CameraFilterPack_Glow_Glow_Color / Glow_Glow（HORB0038，IL 见 il_all.txt:15887）
            // 参数原样存（amount 像素，其余 %），渲染端再换算；强度不补间（原版 SetFilter 直接把字段写进组件）
            bool color_variant = (fe.filter_id == static_cast<uint8_t>(FilterType::GlowColor));
            if (color_variant) {
                out.glow_color_on = fe.enabled != 0;
                out.glow_color_amount = fe.cp_amount;
                out.glow_color_thr = fe.cp_thr;
                out.glow_color_prec = fe.cp_prec;
                out.glow_color_int = fe.cp_glowint;
                out.glow_color_rgb[0] = static_cast<float>((fe.cp_rgb >> 16) & 0xFF) / 255.0f;
                out.glow_color_rgb[1] = static_cast<float>((fe.cp_rgb >> 8) & 0xFF) / 255.0f;
                out.glow_color_rgb[2] = static_cast<float>(fe.cp_rgb & 0xFF) / 255.0f;
            } else {
                out.glow_on = fe.enabled != 0;
                out.glow_amount = fe.cp_amount;
                out.glow_thr = fe.cp_thr;
                out.glow_prec = fe.cp_prec;
                out.glow_int = fe.cp_glowint;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Arcade)) {
            ho::filters::apply_Arcade(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenV) ||
            (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenH) && fe.cp_radius >= 0.0f)) {
            ho::filters::apply_WideScreenV(F);
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Aberration) && fe.cp_chroma) {
            ho::filters::apply_Aberration(F);
            continue;
        }
            // 6.752：按原版精确公式 m + Fade*(n-m) + Add*n，无 filterProperties 时首启 Fade=0、Add=0，
        //   自然输出原画面恒等（与 2026-12-17 无 props 谱实测逐字节同一吻合），无需关 pass 补丁。
        if (fe.filter_id == static_cast<uint8_t>(FilterType::NoiseTV3) && fe.cp_tvnoise) {
            ho::filters::apply_NoiseTV3(F);
            continue;
        }
        // WideScreen（CameraFilterPack/TV_WideScreenHV，反汇编 temp\evidence\shaders\hv_1.asm）
        //   证据一：scrVfxPlus.cs:116-156 的 filterToComp 里**没有** WideScreenHV 的注册，
        //           ffxSetFilterPlus.SetFilter 在 `if (!filterToComp.ContainsKey(f)) return;` 处直接返回，
        //           谱面里的 intensity 根本写不进组件 ⇒ Size 永远是预制体默认值，只有 enabled 生效。
        //   证据二：录屏实测 84.0 / 218.0 上下黑边恒为 120/1080 = 1/9，与同一时刻的强度无关。
        //   ⇒ 开关必须瞬时（不补间），尺寸与强度无关。
        //   6.82/6.83 补充：V 恒不生效；H 受 disableOthers 闩锁（见 vfx.h）。
        if (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenH)) {
            ho::filters::apply_WideScreenH(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenV)) {
            ho::filters::apply_WideScreenV_2(F);
            continue;
        }
        // 6.356：Sharpen_Sharpen（EXACT：temp\evidence\shaders\sharpen_sharpen_1.asm）
        //   组件字段实测（_filters.txt，Sharpen 段 I=0/50/100）：Value 恒 4.000、Value2 = fIntensity。
        //   shader: off = _Value2/_ScreenResolution.x；5 点（中心+上下左右）；out 再钳回 5 点 min/max。
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Sharpen)) {
            ho::filters::apply_Sharpen(F);
            continue;
        }
        // 6.356：TV_CompressionFX（EXACT：temp\evidence\shaders\tv_compressionfx_1.asm）
        //   _Parasite = 3*fIntensity（实测 1.500/3.000）；_TimeX = 1 + Σ(启用时长)（见 comp_acc_ns）
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FlyVision)) {
            ho::filters::apply_FlyVision(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FXZebraColor)) {
            ho::filters::apply_FXZebraColor(F);
            continue;
        }
        // 6.450/6.451：TV_WideScreenCircle / TV_WideScreenHV（vig_circle_1 / vig_hv_1.asm）
        //   Size .ctor .55、Smooth .ctor .01；PS 不读 _TimeX；StretchX/Y=1 且 ps 不读
        if (fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenCircle) || fe.filter_id == static_cast<uint8_t>(FilterType::WideScreenHV)) {
            ho::filters::apply_WideScreenCircle(F);
            continue;
        }
        if (fe.filter_id >= static_cast<uint8_t>(FilterType::GenFirst)) {
            const size_t g = static_cast<size_t>(fe.filter_id) - static_cast<size_t>(FilterType::GenFirst);
            if (g < VfxState::kGenFilterCap) {
                if (fe.enabled) {
                    if (gen_on_t[g] < 0) gen_on_t[g] = fe.t_ns;
                    out.gen[g].on = true;
                    for (int k = 0; k < 16; ++k) {
                        const bool ghas = (fe.gp_mask & (1u << k)) != 0;
                        // 6.535 advanced 语义：首启未给 ⇒ 0（IL L205 `flag ? num2 : 0f`）；
                        //   已启动过 ⇒ 保持当前值；被 disableOthers 复位过 ⇒ 回 ctor 缺省。
                        if (ghas) out.gen[g].p[k] = fe.gp[k];
                        else if (adv_sem) {
                            if (!adv_started_before) out.gen[g].p[k] = 0.0f;
                            else if (adv_reset_before) out.gen[g].p[k] = kGenMeta[g].def_p[k];
                        }
                    }
                    if (!fe.advanced) {
                        const float fI = fe.intensity / 100.0f;
                        if (fe.filter_id == static_cast<uint8_t>(FilterType::DrawingPaper)) {
                            // 6.755: 6.754 误信了 F3 格式化字段（0.0008 被四舍五入成 0.001）；源码初值与 [MAT] 六位小数材质 uniform _Value1=0.000800 真值为 0.0008f
                            out.gen[g].p[0] = 0.0008f;
                            out.gen[g].col[0] = 0xFF000000u;
                            out.gen[g].col[1] = 0xFFFFFFFFu;
                            out.gen[g].p[1] = 1.1f;
                            out.gen[g].p[2] = 1.0f;
                            out.gen[g].p[3] = 1.0f;
                            out.gen[g].p[4] = 0.5f;
                            out.gen[g].p[5] = 0.0f;
                            out.gen[g].p[6] = std::clamp(fI, 0.0f, 1.0f);
                            out.gen[g].p[7] = 1.0f;
                        } else if (fe.filter_id == static_cast<uint8_t>(FilterType::AAAWaterDrop)) {
                            // 6.754: CameraFilterPackLegacy_AAA_WaterDrop SizeX=1, SizeY=0.5, Speed=1（实测）
                            const float t = std::clamp(fI, 0.0f, 1.0f);
                            out.gen[g].p[0] = 64.0f + (8.0f - 64.0f) * t;
                            out.gen[g].p[1] = 1.0f;
                            out.gen[g].p[2] = 0.5f;
                            out.gen[g].p[3] = 1.0f;
                            out.gen[g].p[7] = 1.0f;
                        } else if (fe.filter_id == static_cast<uint8_t>(FilterType::AtmosphereSnow8bits)) {
                            // 6.753: CameraFilterPackLegacy_Atmosphere_Snow_8bits Size=64, DirectionX=0, Fade=1
                            out.gen[g].p[0] = 0.9f + 0.1f * fI;
                            out.gen[g].p[1] = 64.0f;
                            out.gen[g].p[2] = 0.0f;
                            out.gen[g].p[3] = 1.0f;
                            out.gen[g].p[7] = 1.0f;
                        }
                    } else if (fe.filter_id == static_cast<uint8_t>(FilterType::DrawingPaper) ||
                               fe.filter_id == static_cast<uint8_t>(FilterType::AAAWaterDrop) ||
                               fe.filter_id == static_cast<uint8_t>(FilterType::AtmosphereSnow8bits)) {
                        out.gen[g].p[7] = 0.0f;   // 6.753：高级事件清 Legacy 模式标志 gp7
                    }
                    for (int k = 0; k < 2; ++k) {
                        const bool gch = (fe.gcol_mask & (1u << k)) != 0;
                        // Color 版 IL L265：`flag ? color : Color.white` ⇒ 首启未给是**白**不是 0
                        if (gch) out.gen[g].col[k] = fe.gcol[k];
                        else if (adv_sem) {
                            if (!adv_started_before) out.gen[g].col[k] = 0xFFFFFFFFu;
                            else if (adv_reset_before) out.gen[g].col[k] = kGenMeta[g].def_col[k];
                        }
                    }
                    out.filter_val[fe.filter_id] = 1.0f;
                } else {
                    if (gen_on_t[g] >= 0) { gen_acc_ns[g] += fe.t_ns - gen_on_t[g]; gen_on_t[g] = -1; }
                    out.gen[g].on = false;
                    out.filter_val[fe.filter_id] = 0.0f;
                }
            }
            continue;
        }
        // 6.452：Vision_Tunnel（vig_tunnel_1.asm）：极坐标隧道扭曲 + 角度条纹重复双采样混合
        if (fe.filter_id == static_cast<uint8_t>(FilterType::VisionTunnel)) {
            ho::filters::apply_VisionTunnel(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FXDotCircle)) {
            ho::filters::apply_FXDotCircle(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionFlush)) {
            ho::filters::apply_DistortionFlush(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVVideoflip)) {
            ho::filters::apply_TVVideoflip(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Compression)) {
            ho::filters::apply_Compression(F);
            continue;
        }
        // 6.357：Edge_Neon（EXACT：temp\evidence\shaders\edge_neon_1.asm）
        //   只有开关；_EdgeWeight 恒 7.500（0/50/100 三点实测相同）
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Neon)) {
            ho::filters::apply_Neon(F);
            continue;
        }
        // 6.358：TV_LED（EXACT：temp\evidence\shaders\tv_led_1.asm）
        //   _Size = RoundToInt(5·fI)（原版网格周期实测 0/2/5 px）；_Distortion 恒 1.000 不写入；
        //   _TimeX = 1 + Σ(启用时长)（与 Compression 同语义，见 led_acc_ns）
        if (fe.filter_id == static_cast<uint8_t>(FilterType::LED)) {
            ho::filters::apply_LED(F);
            continue;
        }
        // 6.362：CameraFilterPackLegacy_Blizzard（Top-20「完全缺失」）。证据：台账 6.360/6.361 +
        //   temp\evidence\blizzard_il.txt + temp\evidence\shaders\blizzard_1.asm
        //   IL：SetFloat(_Value←_Speed, _Value2←_Size, _Value3←_Fade)，三者 .ctor 默认 1.0000，
        //       且 SetFilter 不写这些字段 ⇒ 强度旋钮无效、恒满强度（不是 fIntensity 衰减）。
        //   asm：5 次 sample t1（= _MainTex2 雪花贴图）累加，o.xyz = src + 0.25*_Fade*acc，alpha=1。
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Blizzard)) {
            ho::filters::apply_Blizzard(F);
            continue;
        }
        // 6.364：CameraFilterPackLegacy_Atmosphere_Rain（Top-20 最后一支「完全缺失」）。
        //   证据：台账 6.364（黑盒 setfield 实验 + IL + asm 全文）。只有 Intensity 随强度（K = 0.5·fI），
        //   其余 7 个字段是 .ctor 默认值且 SetFilter 不写 ⇒ 恒定量，落码直接写死（不做强度插值）。
        //   K=0 ⇒ 原版输出精确等于 src（已实测逐字节相等），所以 I=0 段等价于无滤镜。
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Rain)) {
            ho::filters::apply_Rain(F);
            continue;
        }
        // 6.370：CameraFilterPackLegacy_Noise_TV（Static）。
        //   真值 temp\evidence\shaders\noise_tv_leg_1.asm + temp\op_static2 的 mats 段：
        //     material 属性只有 _MainTex/_TimeX/_ScreenResolution，两个 sampler
        //     （t0 = 雪花贴图 256×256、t1 = Bliz 传进来的 _MainTex）；
        //     uv2 = v0 + _TimeX*(10, 0.5)；o = _Value*(t0(uv2) - t1(v0)) + t1(v0)
        //   _Value = fI：原版 I=0 段与 src **逐字节相同**、I=100 段整屏纯雪花（两种极端都实测过）。
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Static)) {
            ho::filters::apply_Static(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Glitch)) {
            ho::filters::apply_Glitch(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::VHS)) {
            ho::filters::apply_VHS(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVOld)) {
            ho::filters::apply_TVOld(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVRgb)) {
            ho::filters::apply_TVRgb(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DrawingLaplacian)) {
            ho::filters::apply_DrawingLaplacian(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DrawingLines)) {
            ho::filters::apply_DrawingLines(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsNewPosterize)) {
            ho::filters::apply_ColorsNewPosterize(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionHeat)) {
            ho::filters::apply_DistortionHeat(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FilmColorPerfection)) {
            ho::filters::apply_FilmColorPerfection(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionBigFace)) {
            ho::filters::apply_DistortionBigFace(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DistortionLens)) {
            ho::filters::apply_DistortionLens(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FXSpot)) {
            ho::filters::apply_FXSpot(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorYUV)) {
            ho::filters::apply_ColorYUV(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsHSV)) {
            ho::filters::apply_ColorsHSV(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FXMirrorFlag)) {
            ho::filters::apply_FXMirrorFlag(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsDarkColor)) {
            ho::filters::apply_ColorsDarkColor(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorRGBMul)) {
            ho::filters::apply_ColorRGBMul(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsAdjustColorRGB)) {
            ho::filters::apply_ColorsAdjustColorRGB(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsThreshold)) {
            ho::filters::apply_ColorsThreshold(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FXScan)) {
            ho::filters::apply_FXScan(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FXGrid)) {
            ho::filters::apply_FXGrid(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DrawingComics)) {
            ho::filters::apply_DrawingComics(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::DrawingToon)) {
            ho::filters::apply_DrawingToon(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FX8bitsGb)) {
            ho::filters::apply_FX8bitsGb(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::EarthQuake)) {
            ho::filters::apply_EarthQuake(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::SuperComputer)) {
            ho::filters::apply_SuperComputer(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::EdgeEdge)) {
            ho::filters::apply_EdgeEdge(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorSwitching)) {
            ho::filters::apply_ColorSwitching(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ColorsRgbClamp)) {
            ho::filters::apply_ColorsRgbClamp(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ExtraRotation)) {
            ho::filters::apply_ExtraRotation(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Dissipation)) {
            ho::filters::apply_Dissipation(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FullColors)) {
            ho::filters::apply_FullColors(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::ElectricGradient)) {
            ho::filters::apply_ElectricGradient(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Funk)) {
            ho::filters::apply_Funk(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::EightiesTV)) {
            ho::filters::apply_EightiesTV(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FiftiesTV)) {
            ho::filters::apply_FiftiesTV(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::HexagonBlack)) {
            ho::filters::apply_HexagonBlack(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::Petals) ||
            fe.filter_id == static_cast<uint8_t>(FilterType::PetalsInstant)) {
            if (fe.enabled) {
                out.petals_on = true;
                out.petals_t0 = static_cast<float>(fe.t_ns) * 1e-9f;
                out.petals_start_time = (fe.filter_id == static_cast<uint8_t>(FilterType::PetalsInstant)) ? 28.0f : 6.0f;
            } else {
                out.petals_on = false;
            }
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::OilPaint)) {
            ho::filters::apply_OilPaint(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::FXSuperDot)) {
            ho::filters::apply_FXSuperDot(F);
            continue;
        }
        if (fe.filter_id == static_cast<uint8_t>(FilterType::TVVideo3D)) {
            ho::filters::apply_FXTVVideo3D(F);
            continue;
        }
        if (fe.filter_id > 0 && fe.filter_id < static_cast<uint8_t>(FilterType::Count)) {
            // 6.276：默认目标值是"关闭值"，Fisheye 关闭值是中性 0.5（不是 0），见上面 init 注释。
            float target = (fe.filter_id == static_cast<uint8_t>(FilterType::Fisheye)) ? 0.5f : 0.0f;
            if (fe.filter_id == static_cast<uint8_t>(FilterType::Waves)) target = -1.0f;   // 关闭值见 init 注释
            if (fe.filter_id == static_cast<uint8_t>(FilterType::LightWater)) target = -1.0f;   // 6.523：同 Waves
            if (fe.enabled) {
                if (fe.filter_id == static_cast<uint8_t>(FilterType::Fisheye)) {
                    // EXACT：ffxSetFilterPlus.cs case Filter.Fisheye / SetFilterAdvanced CameraFilterPack_Distortion_FishEye
                    if (fe.advanced) {
                        target = ap(fe.has_fade != 0, fe.cp_fade / 100.0f, 0.35f, out.filter_val[fe.filter_id]);
                    } else {
                        target = fe.intensity / 100.0f;
                    }
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::Aberration)) {
                    if (fe.advanced) {
                        target = ap(fe.has_fade != 0, fe.cp_fade / 100.0f, 0.02f, out.filter_val[fe.filter_id]);
                    } else {
                        // EXACT：ffxSetFilterPlus.cs:152
                        //   CameraFilterPackLegacy_Color_Chromatic_Aberration.Offset = fIntensity*0.04 - 0.02
                        // 其中 fIntensity = 谱面 intensity/100（0..1）。Offset 直接就是 UV 平移量，
                        // 不再乘任何系数，也不取绝对值（负值会反向平移，谱面里 intensity<50 就是负的）。
                        target = (fe.intensity / 100.0f) * 0.04f - 0.02f;
                    }
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::Waves)) {
                    // EXACT：ffxSetFilterPlus.cs  case Filter.Waves:
                    //   CameraFilterPackLegacy_Distortion_Wave_Horizontal.WaveIntensity = 10f * fIntensity
                    //   fIntensity = intensity / 100（此处不能用 0..1，谱面 intensity 可达 2121211）
                    // wave_1.asm：W 只进 sin/cos 相位，振幅恒 0.009 / 0.005 UV：
                    //   uv.x += 0.005*sin((W-10)*(0.10*tx+v)) + 0.009*cos(W*(0.07*tx+v))
                    // 所以 2121211 → W=212121 → 每屏上万周期，混叠成细噪（82 s 满屏噪的真身）
                    // Waves 的写入是瞬时的（原版直接 SetFloat，没有补间）；组件 en=0 时
                    //   立即不再渲染 ⇒ 关态直接落到 -1（跳过），不做指数逼近，
                    //   否则残留的正值会让 W≈0 的 cos(0)=1 变成整屏 17 px 平移（SUPERMIX t=3 实测）。
                    out.filter_val[fe.filter_id] = fe.enabled ? fe.intensity * 0.1f : -1.0f;
                    // 6.386：_TimeX 从首次启用时刻开始累计启用时长（台账 6.386 真值 5.006/8.003）
                    if (waves_on_t < 0) waves_on_t = fe.t_ns;
                    continue;
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::LightWater)) {
                    // EXACT：ffxSetFilterPlus.cs case Filter.LightWater:
                    //   CameraFilterPack_Light_Water2.Intensity = 2.4f * fIntensity
                    // 组件 IL（temp\evidence\lightwater_il.txt:192-215）SetFloat 只写
                    //   _TimeX / _Value=Speed / _Value2=Speed_X / _Value3=Speed_Y / _Value4=Intensity，
                    //   Speed 三兄弟保持 .ctor 默认（0.2 / 0.2 / 0.3），强度只进 _Value4。
                    // 与 Waves 同理：SetFloat 瞬时生效，关态直接落 -1（跳过），不做指数逼近。
                    out.filter_val[fe.filter_id] = fe.enabled ? 2.4f * (fe.intensity / 100.0f) : -1.0f;
                    if (lw_on_t < 0) lw_on_t = fe.t_ns;
                    continue;
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::HueRotate)) {
                    // EXACT：hue_1.asm  r0.x = _TimeX * _Speed
                    //   _Speed 来自 filterProperties 的 filter_Speed（% 原始值，运行时 /100）
                    //   filter_val 在这里承载 Speed（不是"强度"），角度由 renderer 用 hue_time 乘出来
                    // 2026-12-17 实测：无 filterProperties 时原版等于恒等（刺激图六色块 0 差，角度=0），
                    //   旧缺省 0.1（"Speed=10"）没有任何真值依据，会给出 ~14° 色偏。缺省改 0。
                    target = ap(fe.cp_zoomspeed >= 0.0f, fe.cp_zoomspeed / 100.0f, 0.0f,
                                hue_seen ? out.filter_val[fe.filter_id] : 0.0f);
                    hue_t0_ns = fe.t_ns;
                    hue_seen = true;
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::Grayscale)) {
                    // EXACT：ffxSetFilterPlus.cs `case Filter.Grayscale:` →
                    //   CameraFilterPackLegacy_Color_GrayScale.Intensity = fIntensity（**不钳位**）
                    //   SUPERMIX 13.5 s 真值 Intensity=-0.550、en=True；旧代码落到通用分支
                    //   clamp(intensity/100, 0, 3) ⇒ 负值被抹成 0，该支从未生效。
                    target = std::clamp(fe.intensity / 100.0f, -2.0f, 2.0f);
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::Posterize)) {
                    // SRC: ffxSetFilterPlus.SetFilter → Posterize = intensity/100 * 20（TV_Posterize 当 _Distortion）
                    target = fe.advanced
                        ? ap(fe.has_fade != 0, fe.cp_fade / 100.0f, 64.0f, out.filter_val[fe.filter_id])
                        : (fe.intensity * 0.2f);
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::BlurGaussian)) {
                    target = fe.advanced
                        ? ap(fe.has_fade != 0, fe.cp_fade / 100.0f, 10.0f, out.filter_val[fe.filter_id])
                        : std::clamp(fe.intensity / 100.0f, 0.0f, 3.0f);
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::BlurFocus)) {
                    target = fe.advanced
                        ? ap(fe.has_fade != 0, fe.cp_fade / 100.0f, 5.0f, out.filter_val[fe.filter_id])
                        : (fe.intensity / 100.0f);
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::Sepia)) {
                    // EXACT：ffxSetFilterPlus.cs case Filter.Sepia:
                    //   CameraFilterPackLegacy_Color_Sepia.Intensity = fIntensity（不钳位）
                    //   着色器（temp\rdc\ps\sepia_398.asm）：out = c + k*(c-lum) + k*(0.437,0.171,0.078)
                    target = std::clamp(fe.intensity / 100.0f, -1.0f, 1.0f);
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::Invert)) {
                    // SRC: ffxSetFilterPlus.cs `case Filter.Invert:` 落在空 fallthrough 组
                    //   （EightiesTV/FiftiesTV/Arcade/Glitch/Neon/Handheld/NightVision/Funk 同一组），
                    //   不给组件写任何字段 ⇒ 启用即全量反色，与 intensity 无关。
                    //   实测：I=50 时原版输出仍是 255-c（我方旧实现 lerp 出 127 灰）。
                    target = fe.enabled ? 1.0f : 0.0f;
                } else if (fe.filter_id == static_cast<uint8_t>(FilterType::MotionBlur)) {
                    // EXACT：ffxSetFilterPlus.cs:141-145
                    //   CameraMotionBlur.velocityScale = 0.375f * fIntensity
                    //   fIntensity = 谱面 intensity / 100 ⇒ 500 时 = 1.875（_filters.txt 实测）
                    target = 0.375f * (fe.intensity / 100.0f);
                } else {
                    target = std::clamp(fe.intensity / 100.0f, 0.0f, 3.0f);
                }
            }
            // 6.386：Waves 关闭 ⇒ 把该段启用时长结算进 waves_acc_ns（enabled 分支在上面已 continue）
            if (fe.filter_id == static_cast<uint8_t>(FilterType::Waves) && !fe.enabled && waves_on_t >= 0) {
                waves_acc_ns += std::max<int64_t>(0, fe.t_ns - waves_on_t);
                waves_on_t = -1;
            }
            // 6.393：LightWater 关闭 ⇒ 结算该段启用时长
            // 6.404：Blur_Noise 关闭 ⇒ 结算该段启用时长
            if (fe.filter_id == static_cast<uint8_t>(FilterType::LightWater) && !fe.enabled && lw_on_t >= 0) {
                lw_acc_ns += std::max<int64_t>(0, fe.t_ns - lw_on_t);
                lw_on_t = -1;
            }
            // 6.416：TV_Old 的时间与 TV_Rgb 的参数在事件循环里直接结算（见上方 TVOld/TVRgb 分支）
            out.filter_val[fe.filter_id] += (target - out.filter_val[fe.filter_id]) * u;
            filter_from_adv[fe.filter_id] = fe.advanced;
        }
    }
    // 诊断开关：临时整体关掉本批 7 支（6.376-6.382），用于定位残差来源。
    {
        const char* ab = EngineConfig::get().raw("HYPERORBIT_ABLATE_NEW7");
        if (ab && *ab) {
            if (ab[0] == '1') {
                out.edge_edge_on = false; out.cs_on = false; out.rgbc_on = false; out.er_on = false;
                out.diss_on = false; out.fc_on = false; out.eg_on = false;
            }
        }
    }
    // fdbg=1 时打印本帧落地的关键滤镜值（Fisheye 0.5 = 恒等、Waves -1 = 关）
    if (EngineConfig::get().fdbg) {
        std::fprintf(stderr, "[filterdbg] t=%.3f waves=%.6f fisheye=%.6f blur=%.6f wsH=%.2f\n",
                     static_cast<double>(t_ns) / 1e9,
                     out.filter_val[static_cast<size_t>(FilterType::Waves)],
                     out.filter_val[static_cast<size_t>(FilterType::Fisheye)],
                     out.filter_val[static_cast<size_t>(FilterType::Blur)],
                     out.filter_val[static_cast<size_t>(FilterType::WideScreenH)]);
    }
    // 6.386：Waves 的 _TimeX = Σ启用时长（不含 +1；>100 归零同原版 OnRenderImage）
    if (out.filter_val[static_cast<size_t>(FilterType::Waves)] >= 0.0f) {
        double acc = static_cast<double>(waves_acc_ns) / 1e9;
        if (waves_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - waves_on_t)) / 1e9;
        double wt = acc;
        if (wt > 100.0) wt = std::fmod(wt, 100.0);
        out.waves_time = static_cast<float>(wt);
    }
    // 6.393：LightWater 的 _TimeX = 1.0 + Σ启用时长（IL：TimeX > 100 时归 **0**，不是 fmod）
    {
        const float lwv = out.filter_val[static_cast<size_t>(FilterType::LightWater)];
        out.lw_on = lwv >= 0.0f;
        if (out.lw_on) {
            out.lw_inten = std::max(0.0f, lwv);
            double acc = static_cast<double>(lw_acc_ns) / 1e9;
            if (lw_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - lw_on_t)) / 1e9;
            double wt = 1.0 + acc;
            if (wt > 100.0) wt = 0.0;
            out.lwater_time = static_cast<float>(wt);
            // 调试探针：原版 _TimeX 是「组件寿命 = 物理运行时长」，probe 跳段下 ≈3.2 s，与谱时刻无关
            //   （6.387.4）。本探针只用于标定相位，不参与正式行为。
            if (const char* lwo = EngineConfig::get().raw("HYPERORBIT_LWTIME"))
                out.lwater_time = static_cast<float>(std::atof(lwo));
        } else {
            out.lw_inten = 0.0f;
        }
    }
    // 6.426：FX_Scan 的 _TimeX（同一套累加模型：启用起算 + 初值 1.0，>100 归 0）
    if (fxscan_on_t >= 0) {
        double st = static_cast<double>(std::max<int64_t>(0, t_ns - fxscan_on_t)) / 1e9;
        if (st > 100.0) st = 0.0;
        out.fxscan_time = static_cast<float>(st);
    }
    // 6.420：FX_8bits_gb 的 _TimeX（TimeX += deltaTime，初值 1.0，>100 归 0）
    if (gb_on_t >= 0) {
        double wt = 1.0 + static_cast<double>(std::max<int64_t>(0, t_ns - gb_on_t)) / 1e9;
        if (wt > 100.0) wt = 0.0;
        out.gb_time = static_cast<float>(wt);
    }
    // 6.416：TV_Old 的 T 每帧按「首次启用时刻」连续结算（禁用不清零）；TV_Rgb 无时间项
    {
        if (tvo_on_t >= 0) {
            double wt = 1.0 + static_cast<double>(std::max<int64_t>(0, t_ns - tvo_on_t)) / 1e9;
            if (wt > 100.0) wt = 0.0;
            out.tvold_time = static_cast<float>(wt);
        }
    }
    // 6.404：Blur_Noise 的 _TimeX = 1.0 + Σ启用时长（>100 归 0）
    if (out.bnoise_on) {
        double acc = static_cast<double>(bn_acc_ns) / 1e9;
        if (bn_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - bn_on_t)) / 1e9;
        double wt = 1.0 + acc;
        if (wt > 100.0) wt = 0.0;
        out.bnoise_time = static_cast<float>(wt);
    }
    // 6.406：TV_Chromatical 的 _TimeX = 2*Σ启用秒（IL 里 TimeX += dt*2，初值 0，>100 归 0）
    if (out.ctv_on) {
        double acc = 0.0;   // 每段从 0 起算（组件实例重建）
        if (ctv_on_t >= 0) acc = static_cast<double>(std::max<int64_t>(0, t_ns - ctv_on_t)) / 1e9;
        double wt = 2.0 * acc;
        if (wt > 100.0) wt = 0.0;
        out.ctv_time = static_cast<float>(wt);
    }
    // 取证口：强制 _TimeX 以定位原版相位（HYPERORBIT_CTV_TX=8.0）
    if (out.ctv_on) {
        static const char* kCtvTx = std::getenv("HYPERORBIT_CTV_TX");
        if (kCtvTx) out.ctv_time = static_cast<float>(std::atof(kCtvTx));
    }
    // 6.408：FX_Glitch2 的 amt = cb0[2].y = filter_Glitch/100（CB 实值 0/0.5/1.0），
    //   事件段内恒定，不做时间累加；gl2_amt 已在事件解析段写入，此处不重算。
    // 6.407：TV_Distorted 的 _TimeX = 1 + 本段秒（每段重建，>100 归 0）
    if (out.tvd_on) {
        double acc = 0.0;
        if (tvd_on_t >= 0) acc = static_cast<double>(std::max<int64_t>(0, t_ns - tvd_on_t)) / 1e9;
        double wt = 1.0 + acc;
        if (wt > 100.0) wt = 0.0;
        out.tvd_time = static_cast<float>(wt);
    }
    // 6.413：TV_Noise 的 _TimeX = 1 + 本段秒
    if (out.tvq_on) {
        double acc = 0.0;
        if (tvq_on_t >= 0) acc = static_cast<double>(std::max<int64_t>(0, t_ns - tvq_on_t)) / 1e9;
        double wt = 1.0 + acc;
        if (wt > 100.0) wt = 0.0;
        out.tvq_time = static_cast<float>(wt);
        static const char* kTvqT = std::getenv("HYPERORBIT_TVQ_T");
        if (kTvqT) out.tvq_time = static_cast<float>(std::atof(kTvqT));
    }
    // 6.412：Dream2 的 _TimeX = 1 + Σ启用时长（6.534 改 acc 口径，见 on_t 声明处注释）
    if (out.dd2_on) {
        double acc = static_cast<double>(dd2_acc_ns) / 1e9;
        if (dd2_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - dd2_on_t)) / 1e9;
        double wt = 1.0 + acc;
        if (wt > 100.0) wt = 0.0;
        out.dd2_time = static_cast<float>(wt);
    }
    // 6.411：Distortion_Flag 的 _TimeX = 1 + 本段秒
    if (out.dfg_on) {
        double acc = 0.0;
        if (dfg_on_t >= 0) acc = static_cast<double>(std::max<int64_t>(0, t_ns - dfg_on_t)) / 1e9;
        double wt = 1.0 + acc;
        if (wt > 100.0) wt = 0.0;
        out.dfg_time = static_cast<float>(wt);
    }
    // 6.410：TV_VHS 的 _TimeX = 1 + Σ启用时长（.ctor 初值 1，>100 归 0；6.534 改 acc 口径）
    if (out.tvh_on) {
        double acc = static_cast<double>(tvh_acc_ns) / 1e9;
        if (tvh_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - tvh_on_t)) / 1e9;
        double wt = 1.0 + acc;
        if (wt > 100.0) wt = 0.0;
        out.tvh_time = static_cast<float>(wt);
    }
    // 6.409：Distortion_Dream 的 _TimeX = 1 + 本段秒（.ctor 初值 1，每帧 += dt，>100 归 0）
    if (out.dd_on) {
        double acc = 0.0;
        if (dd_on_t >= 0) acc = static_cast<double>(std::max<int64_t>(0, t_ns - dd_on_t)) / 1e9;
        double wt = 1.0 + acc;
        if (wt > 100.0) wt = 0.0;
        out.dd_time = static_cast<float>(wt);
        static const char* kDdTx = std::getenv("HYPERORBIT_DD_TX");
        if (kDdTx) out.dd_time = static_cast<float>(std::atof(kDdTx));
    }
    // 6.405：TV_Artefact 的 _TimeX 同语义（1.0 + Σ启用时长，>100 归 0）
    if (out.tar_on) {
        double acc = static_cast<double>(tar_acc_ns) / 1e9;
        if (tar_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - tar_on_t)) / 1e9;
        double wt = 1.0 + acc;
        if (wt > 100.0) wt = 0.0;
        out.tar_time = static_cast<float>(wt);
    }
    if (out.tvnoise_on) {
        // 6.752：原版 TimeX 初值 1，在 OnRenderImage 连续累加（不随参数事件重置），>100 归零；与 static_time 同口径
        double tv = 1.0 + static_cast<double>(std::max<int64_t>(0, t_ns)) / 1e9;
        if (tv > 100.0) tv = std::fmod(tv, 100.0);
        out.tvnoise_time = static_cast<float>(tv);
    }
    if (out.filter_val[static_cast<size_t>(FilterType::HueRotate)] > 0.0001f && hue_seen) {
        // 原版 OnRenderImage: TimeX += deltaTime; if (TimeX > 100) TimeX = 0；TimeX 初值 1
        double ht = 1.0 + static_cast<double>(t_ns - hue_t0_ns) / 1e9;
        if (ht > 100.0) ht = std::fmod(ht, 100.0);
        out.hue_time = static_cast<float>(ht);
    }
    if (out.om2_on) {
        double ot = 1.0 + static_cast<double>(std::max<int64_t>(0, t_ns - out.om2_t0_ns)) / 1e9;
        if (ot > 100.0) ot = std::fmod(ot, 100.0);
        out.om2_time = static_cast<float>(ot);
    }
    // 6.356：Compression 的 _TimeX = 1 + Σ(启用时长)（区间累加；仍在开启中的那段按 t_ns 结算）
    {
        double acc = static_cast<double>(comp_acc_ns) / 1e9;
        if (comp_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - comp_on_t)) / 1e9;
        double ct = 1.0 + acc;
        if (ct > 100.0) ct = 0.0;   // 原版 OnRenderImage: if (TimeX > 100) TimeX = 0
        out.comp_time = static_cast<float>(ct);
    }
    // 6.444：Distortion_Flush 的 _TimeX（同口径）
    {
        double acc = static_cast<double>(flush_acc_ns) / 1e9;
        if (flush_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - flush_on_t)) / 1e9;
        double tt = 1.0 + acc;
        if (tt > 100.0) tt = 0.0;
        out.flush_time = static_cast<float>(tt);
    }
    for (size_t g = 0; g < VfxState::kGenFilterCap; ++g) {
        if (!out.gen[g].on || g >= std::size(kGenMeta)) continue;
        double acc = static_cast<double>(gen_acc_ns[g]) / 1e9;
        if (gen_on_t[g] >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - gen_on_t[g])) / 1e9;
        double tt = 0.0;
        switch (kGenMeta[g].time_mode) {
            case GenTimeMode::None: tt = 0.0; break;
            case GenTimeMode::LifeFrom1Wrap100: tt = 1.0 + acc; if (tt > 100.0) tt = 0.0; break;
            case GenTimeMode::LifeFrom0Wrap100: tt = acc; if (tt > 100.0) tt = 0.0; break;
            case GenTimeMode::LifeFrom1: tt = 1.0 + acc; break;
            case GenTimeMode::LifeFrom0: tt = acc; break;
            case GenTimeMode::ScaledP0Wrap100: tt = 1.0 + acc * static_cast<double>(out.gen[g].p[0]); if (tt > 100.0) tt = 0.0; break;
            case GenTimeMode::ScaledP3Wrap100: tt = 1.0 + acc * static_cast<double>(out.gen[g].p[3]); if (tt > 100.0) tt = 0.0; break;
        }
        // 6.755：动态纹理类滤镜对拍相位注入调试口（未设环境变量时严格加 0.0，不改变任何默认行为）
        static const double kGenTimeOff = []() -> double {
            const char* e = std::getenv("HYPERORBIT_GEN_TIME_OFFSET");
            return (e && *e) ? std::atof(e) : 0.0;
        }();
        out.gen[g].time_x = static_cast<float>(tt + kGenTimeOff);
        static const bool kDbgGen = std::getenv("HYPERORBIT_DEBUG_GEN") != nullptr;
        if (kDbgGen) {
            std::fprintf(stderr, "[GEN_DBG] g=%zu t_s=%.6f on=%d gen_time=%.6f gp=%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f col0=%08X col1=%08X\n",
                         g, static_cast<double>(t_ns) / 1e9, static_cast<int>(out.gen[g].on),
                         static_cast<double>(tt + kGenTimeOff),
                         static_cast<double>(out.gen[g].p[0]), static_cast<double>(out.gen[g].p[1]),
                         static_cast<double>(out.gen[g].p[2]), static_cast<double>(out.gen[g].p[3]),
                         static_cast<double>(out.gen[g].p[4]), static_cast<double>(out.gen[g].p[5]),
                         static_cast<double>(out.gen[g].p[6]), static_cast<double>(out.gen[g].p[7]),
                         out.gen[g].col[0], out.gen[g].col[1]);
        }
    }
    // 6.443：TV_Videoflip 的 _TimeX（同口径）
    {
        double acc = static_cast<double>(tflip_acc_ns) / 1e9;
        if (tflip_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - tflip_on_t)) / 1e9;
        double tt = 1.0 + acc;
        if (tt > 100.0) tt = 0.0;
        out.tvflip_time = static_cast<float>(tt);
    }
    // 6.449：FX_ZebraColor 的 _TimeX（同口径）
    {
        double acc = static_cast<double>(zebra_acc_ns) / 1e9;
        if (zebra_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - zebra_on_t)) / 1e9;
        double tt = 1.0 + acc;
        if (tt > 100.0) tt = 0.0;
        out.zebra_time = static_cast<float>(tt);
    }
    // 6.358：LED 的 _TimeX 同 Compression 口径（1 + Σ启用时长，>100 归零）
    {
        double acc = static_cast<double>(led_acc_ns) / 1e9;
        if (led_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - led_on_t)) / 1e9;
        double lt = 1.0 + acc;
        if (lt > 100.0) lt = 0.0;
        out.led_time = static_cast<float>(lt);
        if (const char* lto = EngineConfig::get().raw("HYPERORBIT_LEDTIME")) {
            out.led_time = (lto[0] == '+' || lto[0] == '-')
                ? static_cast<float>(lt + std::atof(lto))
                : static_cast<float>(std::atof(lto));
        }
    }
    // 6.395：Funk / TV_80 的 _TimeX —— 与 Compression/LED 同口径（1 + Σ启用时长；>100 归零）
    {
        double acc = static_cast<double>(funk_acc_ns) / 1e9;
        if (funk_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - funk_on_t)) / 1e9;
        double ft = 1.0 + acc;
        if (ft > 100.0) ft = 0.0;
        out.funk_time = static_cast<float>(ft);
        out.funk_on = out.filter_val[static_cast<size_t>(FilterType::Funk)] > 0.5f;
        // 调试探针：标定相位用（与 HYPERORBIT_LWTIME 同性质，不参与正式行为）
        if (const char* fto = EngineConfig::get().raw("HYPERORBIT_FUNKTIME")) {
            out.funk_time = (fto[0] == '+' || fto[0] == '-')
                ? static_cast<float>(ft + std::atof(fto))
                : static_cast<float>(std::atof(fto));
        }
    }
    {
        double acc = static_cast<double>(e80_acc_ns) / 1e9;
        if (e80_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - e80_on_t)) / 1e9;
        double et = 1.0 + acc;
        if (et > 100.0) et = 0.0;
        out.e80_time = static_cast<float>(et);
        out.e80_on = out.filter_val[static_cast<size_t>(FilterType::EightiesTV)] > 0.5f;
        if (const char* eto = EngineConfig::get().raw("HYPERORBIT_E80TIME")) {
            out.e80_time = (eto[0] == '+' || eto[0] == '-')
                ? static_cast<float>(et + std::atof(eto))
                : static_cast<float>(std::atof(eto));
        }
    }
    // 6.576：FiftiesTV(TV_50) 的 _TimeX —— 与 Funk/TV_80 同一口径（1 + Σ启用时长，>100 归零）
    {
        double acc = static_cast<double>(f50_acc_ns) / 1e9;
        if (f50_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - f50_on_t)) / 1e9;
        double ft = 1.0 + acc;
        if (ft > 100.0) ft = 0.0;
        out.f50_time = static_cast<float>(ft);
        out.f50_fade = 1.0f;   // SetFilter 不写 _Fade ⇒ 恒 .ctor 缺省
        out.f50_on = out.filter_val[static_cast<size_t>(FilterType::FiftiesTV)] > 0.5f;
        if (const char* fto = EngineConfig::get().raw("HYPERORBIT_F50TIME")) {
            out.f50_time = (fto[0] == '+' || fto[0] == '-')
                ? static_cast<float>(ft + std::atof(fto))
                : static_cast<float>(std::atof(fto));
        }
    }
    // 6.749：Legacy FX_Glitch1 的 _TimeX —— 原版组件 OnRenderImage 每帧 += deltaTime、>100 归零，
    //   .ctor 给 1.0 ⇒ 1 + Σ启用时长（关闭冻结、重开续涨；disableOthers 关断在事件循环里结清）。
    {
        double acc = static_cast<double>(glitch_acc_ns) / 1e9;
        if (glitch_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - glitch_on_t)) / 1e9;
        double gt = 1.0 + acc;
        if (gt > 100.0) gt = 0.0;
        out.glitch_time = static_cast<float>(gt);
    }
    // 6.578：Arcade(TV_ARCADE) 的 _TimeX —— 与 Funk/TV_80/TV_50 同一口径（1 + Σ启用时长，>100 归零）。
    //   真值：legacy 组件 OnRenderImage 每帧 `TimeX += deltaTime`、`>100` 归零（il_arcade.txt L41-57），
    //   .ctor 给 1.0。**不是**「距最近一次开启的时长」——关闭期间要冻结、重开接着涨。
    {
        double acc = static_cast<double>(arc_acc_ns) / 1e9;
        if (arc_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - arc_on_t)) / 1e9;
        double at2 = 1.0 + acc;
        if (at2 > 100.0) at2 = 0.0;
        out.arcade_time = static_cast<float>(at2);
        if (const char* ato = EngineConfig::get().raw("HYPERORBIT_ARCTIME")) {
            if (ato[0] == '+' || ato[0] == '-')
                out.arcade_time = static_cast<float>(at2 + std::atof(ato));
            else
                out.arcade_time = static_cast<float>(std::atof(ato));
        }
    }
    // 6.362：Blizzard 的 _TimeX 与 Compression/LED 同口径（1 + Σ启用时长；>100 归零）
    {
        double acc = static_cast<double>(bliz_acc_ns) / 1e9;
        if (bliz_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - bliz_on_t)) / 1e9;
        double bt = 1.0 + acc;
        if (bt > 100.0) bt = 0.0;
        out.bliz_time = static_cast<float>(bt);
    }
    // 6.364 / 6.367：Rain 的 _TimeX —— 原版在 Update 里每帧 TimeX += deltaTime（>100 归零），
    //   进 shader 的是 cb0[2].x；asm 37-40 行把它与 Speed(0.275) 相乘当纵向相位 ts。
    //   本字段仍按"滤镜开启区间累加"口径算（与 Blizzard 一致），并由此派生 rain_a = _TimeX·Speed。
    {
        double acc = static_cast<double>(rain_acc_ns) / 1e9;
        if (rain_on_t >= 0) acc += static_cast<double>(std::max<int64_t>(0, t_ns - rain_on_t)) / 1e9;
        double rt = 1.0 + acc;
        if (rt > 100.0) rt = 0.0;
        out.rain_time = static_cast<float>(rt);
        out.rain_a = out.rain_time * 0.275f;   // ts = cb0[2].x·cb0[3].x
        static const char* kRainA = std::getenv("HYPERORBIT_RAIN_A");
        if (kRainA) out.rain_a = static_cast<float>(std::atof(kRainA));
    }
    // 6.370：Static(Noise_TV) 的 _TimeX —— 原版组件在 OnRenderImage 里 `TimeX += deltaTime; if (>100) TimeX = 0`，
    //   从组件被创建（谱加载）起一直走，不看段落开关。实测两次运行同一 song_t=125.5 分别是 4.691 与 2.702
    //   ⇒ 起点含加载/启动延时，**逐运行不同**，图案相位本来就不可对拍（判据走统计量）。
    //   我方用「谱时间 + 1」还原这条轴（同一帧内与原版只差一个加载延时）。
    {
        double st = 1.0 + static_cast<double>(std::max<int64_t>(0, t_ns)) / 1e9;
        if (st > 100.0) st = 0.0;   // 原版 if (TimeX > 100) TimeX = 0
        out.static_time = static_cast<float>(st);
        static const char* kStaticT = std::getenv("HYPERORBIT_STATIC_T");
        if (kStaticT) out.static_time = static_cast<float>(std::atof(kStaticT));
    }
    if (const char* lt_env = std::getenv("HYPERORBIT_LOCK_TIMEX"); lt_env && *lt_env) {
        double t0 = 0.0, tx0 = 0.0, rate = 1.0;
        if (std::sscanf(lt_env, "%lf:%lf:%lf", &t0, &tx0, &rate) >= 2) {
            double locked = tx0 + (static_cast<double>(t_ns) / 1e9 - t0) * rate;
            if (locked > 100.0) locked = std::fmod(locked, 100.0);
            if (locked < 0.0) locked = 0.0;
            const float lf = static_cast<float>(locked);
            out.waves_time = lf; out.lwater_time = lf; out.fxscan_time = lf; out.gb_time = lf;
            out.tvold_time = lf; out.bnoise_time = lf; out.ctv_time = lf; out.tvd_time = lf;
            out.tvq_time = lf; out.dd2_time = lf; out.dfg_time = lf; out.tvh_time = lf;
            out.dd_time = lf; out.tar_time = lf; out.tvnoise_time = lf; out.hue_time = lf;
            out.om2_time = lf; out.comp_time = lf; out.flush_time = lf; out.tvflip_time = lf;
            out.zebra_time = lf; out.led_time = lf; out.funk_time = lf; out.e80_time = lf;
            out.f50_time = lf; out.glitch_time = lf; out.arcade_time = lf; out.bliz_time = lf;
            out.rain_time = lf; out.static_time = lf; out.rain_a = lf * 0.275f;
            for (size_t g = 0; g < std::size(out.gen); ++g) {
                if (out.gen[g].on) out.gen[g].time_x = lf;
            }
        }
    }
}

}  // namespace ho::filters
