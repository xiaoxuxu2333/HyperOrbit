// ChangeTrack 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_change_track(ParseTemps& T) {
    auto& raw_anims = T.raw_anims;
    auto& raw_colors = T.raw_colors;
    auto& floor = T.floor;
    auto& c_has_col = T.c_has_col;
    auto& c_has_style = T.c_has_style;
    auto& c_col = T.c_col;
    auto& c_style = T.c_style;
    auto& an_has_ap = T.an_has_ap;
    auto& an_ap = T.an_ap;
    auto& an_has_dp = T.an_has_dp;
    auto& an_dp = T.an_dp;
    auto& an_ba = T.an_ba;
    auto& an_bb = T.an_bb;
    auto& dis_ap = T.dis_ap;
    auto& dis_dp = T.dis_dp;
    auto& cs_has_c2 = T.cs_has_c2;
    auto& cs_has_type = T.cs_has_type;
    auto& cs_has_pulse = T.cs_has_pulse;
    auto& cs_has_dur = T.cs_has_dur;
    auto& cs_has_plen = T.cs_has_plen;
    auto& cs_c2 = T.cs_c2;
    auto& cs_type = T.cs_type;
    auto& cs_pulse = T.cs_pulse;
    auto& cs_dur = T.cs_dur;
    auto& cs_plen = T.cs_plen;
    auto& cs_has_tex = T.cs_has_tex;
    auto& cs_has_txs = T.cs_has_txs;
    auto& dis_tex = T.dis_tex;
    auto& dis_txs = T.dis_txs;
    auto& cs_tex = T.cs_tex;
    auto& cs_txs = T.cs_txs;
    auto& cs_glow = T.cs_glow;
    auto& cs_has_glow = T.cs_has_glow;
                        RawColorEv ce;
                        ce.floor = floor;
                        ce.color1 = c_col;         ce.has_color1 = c_has_col;
                        ce.color2 = cs_c2;         ce.has_color2 = cs_has_c2;
                        ce.type = cs_type;         ce.has_type = cs_has_type;
                        ce.pulse = cs_pulse;       ce.has_pulse = cs_has_pulse;
                        ce.style = static_cast<uint8_t>(c_style); ce.has_style = c_has_style;
                        ce.anim_dur = static_cast<float>(cs_dur);   ce.has_anim_dur = cs_has_dur;
                        ce.pulse_len = static_cast<float>(cs_plen); ce.has_pulse_len = cs_has_plen;
                        ce.tex = cs_tex;                            ce.has_tex = dis_tex ? 0 : cs_has_tex;
                        ce.tex_scale = static_cast<float>(cs_txs);  ce.has_tex_scale = dis_txs ? 0 : cs_has_txs;
                        ce.glow = static_cast<float>(cs_glow);       ce.has_glow = cs_has_glow;
                        raw_colors.push_back(ce);
                        // 原版 ChangeTrack 也顺手改 trackAnimation / beatsAhead（L617-622）
                        if (an_has_ap || an_has_dp) {
                            raw_anims.push_back({floor,
                                                 dis_ap ? static_cast<uint8_t>(0) : an_has_ap,
                                                 dis_ap ? static_cast<uint8_t>(0) : an_ap,
                                                 dis_dp ? static_cast<uint8_t>(0) : an_has_dp,
                                                 dis_dp ? static_cast<uint8_t>(0) : an_dp,
                                                 static_cast<float>(an_ba), static_cast<float>(an_bb)});
                        }
                    
}

}  // namespace ho::events
