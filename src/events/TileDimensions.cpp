// TileDimensions 的「读谱落库」半：键读取在 chart.cpp 的事件属性读取器里，运行侧位置见 docs\原版对齐台账.md 6.557 的地图。
#include "parse_temps.h"

namespace ho::events {

void store_tile_dimensions(ParseTemps& T) {
    auto& raw_dims = T.raw_dims;
    auto& floor = T.floor;
    auto& dim_len = T.dim_len;
    auto& dim_wid = T.dim_wid;
    auto& dim_has_len = T.dim_has_len;
    auto& dim_has_wid = T.dim_has_wid;
                        raw_dims.push_back({floor, dim_has_len > 0.0 ? dim_len : 100.0,
                                            dim_has_wid > 0.0 ? dim_wid : 100.0});
                    
}

}  // namespace ho::events
