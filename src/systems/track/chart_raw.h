// systems/track/chart_raw.h — 原始事件集合的一次性视图（6.667）
//
//   为什么要有它：load_or_build_chart 前半段把事件读进 34 个 raw_* 向量，后半段（chart_events.cpp）
//   再逐个转成运行时结构。拆文件时如果逐个传参就是 34 个形参，所以收成一个「全是引用」的结构体 ——
//   与 src\filters\filter_temps.h 的引用接线是同一手法，不新增任何状态、不改变谁拥有这些向量。
#pragma once

#include <vector>

#include "events/raw_events.h"

using namespace ho::parse;   // raw_events.h 里一部分 Raw* 定义在 ho::parse，一部分在全局

struct ChartRawEvents {
    std::vector<HideEv>& hides;
    std::vector<RawCamEv>& raw_cams;
    std::vector<RawFlashEv>& raw_flashes;
    std::vector<RawShakeEv>& raw_shakes;
    std::vector<RawBgEv>& raw_bgs;
    std::vector<RawSetParticleEv>& raw_setparticles;
    std::vector<RawEmitParticleEv>& raw_emitparticles;
    std::vector<RawBloomEv>& raw_blooms;
    std::vector<RawFpsEv>& raw_fps;
    std::vector<RawScalePlanetEv>& raw_scale_planets;
    std::vector<RawScaleRadiusEv>& raw_scale_radii;
    std::vector<RawMoveTrackEv>& raw_moves;
    std::vector<RawRecolorTrackEv>& raw_recolors;
    std::vector<RawFilterEv>& raw_filters;
    std::vector<RawScreenTileEv>& raw_screen_tiles;
    std::vector<RawHallEv>& raw_halls;
    std::vector<RawMoveDecoEv>& raw_move_decos;
    std::vector<RawRepeatEv>& raw_repeats;
    std::vector<RawScrollEv>& raw_scrolls;
    std::vector<RawCondEv>& raw_conds;
    std::vector<RawInputEv>& raw_inputs;
    std::vector<RawSoundEv>& raw_sounds;
    std::vector<RawHoldSoundEv>& raw_holdsounds;
    std::vector<RawDimEv>& raw_dims;
    std::vector<RawTapEv>& raw_taps;
    std::vector<RawIconEv>& raw_icons;
    std::vector<RawHudTextEv>& raw_hudtexts;
    std::vector<RawSetTextEv>& raw_set_texts;
    std::vector<RawSetObjEv>& raw_set_objects;
    std::vector<RawChk>& raw_checks;
    std::vector<RawAutoPlayEv>& raw_autoplays;
};
