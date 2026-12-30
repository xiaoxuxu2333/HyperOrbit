// systems/track/chart.cpp — 谱面解析的「读」与「摆」（6.665–6.667 拆分后职责收窄）
//
//   读：JSON → Chart.settings / tiles / color_segs / image_names / raw_* 原始事件（见 events\raw_events.h）
//   摆：建砖循环（时间轴 × 轨道 × 行星角三状态交错，仍只在这里）+ 每砖 t_ns/dt_ns + 分块索引 bbox
//   转：原始事件 → 运行时事件表**不在本文件**，见 chart_events.cpp（ChartRawEvents 引用视图接线）
//   工具：chart_util.cpp（日志/文件/渐变/枚举解析），滤镜名映射：chart_filter_map.cpp。
//   对外只经 chart.h 暴露：Chart 结构 + load_chart / load_or_build_chart / 缓存读写。
#include "systems/track/chart.h"
#include "systems/track/chart_internal.h"
#include "systems/track/chart_raw.h"
#include "events/parse_temps.h"
#include "events/deco_temps.h"
#include "systems/time/time.h"
#include "localization.h"

#include "config.h"
#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <sys/stat.h>
#include <unordered_map>

#ifndef _WIN32
#define _stat64 stat
#endif

namespace {
struct FastScanner {
    FILE* fp = nullptr;
    std::vector<char> buf;
    size_t pos = 0;
    size_t len = 0;
    bool eof = false;
    // 进度日志用：file_size > 0 时每读满一块（默认 8MB）打一行百分比
    uint64_t file_size = 0;
    uint64_t bytes_read = 0;
    double t_first_ms = 0.0;

    explicit FastScanner(FILE* f, size_t buf_sz = 8 * 1024 * 1024) : fp(f), buf(buf_sz) {}
    FastScanner(const char* data, size_t n) : fp(nullptr), pos(0), len(n), eof(data == nullptr) {
        if (data && n > 0) buf.assign(data, data + n);
    }
    void reset(const char* data, size_t n) {
        fp = nullptr;
        pos = 0;
        len = n;
        eof = (data == nullptr || n == 0);
        if (data && n > 0) buf.assign(data, data + n);
    }
    bool capture_object(std::string& dst) {
        dst.clear();
        skip_ws();
        if (peek() != '{') return false;
        int depth = 0;
        bool in_str = false;
        while (true) {
            int c = next();
            if (c < 0) return false;
            dst.push_back(static_cast<char>(c));
            if (in_str) {
                if (c == '\\') {
                    int e = next();
                    if (e < 0) return false;
                    dst.push_back(static_cast<char>(e));
                } else if (c == '"') {
                    in_str = false;
                }
            } else {
                if (c == '"') in_str = true;
                else if (c == '{') ++depth;
                else if (c == '}') {
                    if (--depth == 0) return true;
                }
            }
        }
    }

    inline bool refill() {
        if (!fp) {
            eof = true;
            return false;
        }
        pos = 0;
        len = std::fread(buf.data(), 1, buf.size(), fp);
        if (len == 0) {
            eof = true;
            return false;
        }
        if (file_size > 0) {
            const double now = load_now_ms();
            if (bytes_read == 0) t_first_ms = now;
            bytes_read += len;
            const double pct = 100.0 * static_cast<double>(bytes_read) / static_cast<double>(file_size);
            const double dt_ms = std::max(1e-3, now - t_first_ms);
            const double mb_s = (static_cast<double>(bytes_read) / 1048576.0) / (dt_ms / 1000.0);
            const double left_mb = static_cast<double>(file_size - std::min(bytes_read, file_size)) / 1048576.0;
            load_log("解析 JSON %6.2f%%  (%llu / %llu MB, %5.1f MB/s, 预计还需 %4.1f s)",
                     pct, static_cast<unsigned long long>(bytes_read / 1048576ull),
                     static_cast<unsigned long long>(file_size / 1048576ull), mb_s,
                     mb_s > 0.01 ? left_mb / mb_s : 0.0);
        }
        return true;
    }

    inline int peek() {
        if (pos >= len) {
            if (!refill()) return -1;
        }
        return static_cast<unsigned char>(buf[pos]);
    }

    inline int next() {
        if (pos >= len) {
            if (!refill()) return -1;
        }
        return static_cast<unsigned char>(buf[pos++]);
    }

    inline void skip_ws() {
        while (true) {
            int c = peek();
            if (c < 0) return;
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == ',') {
                pos++;
            } else {
                return;
            }
        }
    }

    inline void skip_ws_only() {
        while (true) {
            int c = peek();
            if (c < 0) return;
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                pos++;
            } else {
                return;
            }
        }
    }

    inline bool read_string(std::string& out) {
        out.clear();
        if (peek() != '"') return false;
        pos++;
        while (true) {
            int c = next();
            if (c < 0) return false;
            if (c == '"') return true;
            if (c == '\\') {
                int e = next();
                if (e < 0) return false;
                if (e == 'n') out.push_back('\n');
                else if (e == 'r') out.push_back('\r');
                else if (e == 't') out.push_back('\t');
                else out.push_back(static_cast<char>(e));
            } else {
                out.push_back(static_cast<char>(c));
            }
        }
    }

    inline double read_number() {
        skip_ws_only();
        char tmp[64];
        size_t n = 0;
        while (n < sizeof(tmp) - 1) {
            int c = peek();
            if ((c >= '0' && c <= '9') || c == '-' || c == '+' || c == '.' || c == 'e' || c == 'E') {
                tmp[n++] = static_cast<char>(c);
                pos++;
            } else {
                break;
            }
        }
        tmp[n] = '\0';
        if (n == 0) {
            if (peek() == 'n') skip_value();
            return 0.0;
        }
        return std::strtod(tmp, nullptr);
    }

    inline int64_t read_int() {
        skip_ws_only();
        int64_t sign = 1;
        int c = peek();
        if (c == '-') { sign = -1; pos++; }
        else if (c == '+') { pos++; }
        int64_t v = 0;
        while (true) {
            c = peek();
            if (c >= '0' && c <= '9') {
                v = v * 10 + (c - '0');
                pos++;
            } else {
                break;
            }
        }
        return sign * v;
    }

    inline bool read_bool() {
        skip_ws_only();
        int c = peek();
        if (c == '"') {
            std::string s;
            read_string(s);
            return (s == "Enabled" || s == "enabled" || s == "true" || s == "True");
        }
        bool val = (c == 't' || c == 'T');
        while (true) {
            c = peek();
            if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) pos++;
            else break;
        }
        return val;
    }

    inline bool read_tile_ref(int32_t& out_off, uint8_t& out_rel) {
        skip_ws_only();
        if (peek() != '[') { skip_value(); return false; }
        next();
        skip_ws();
        out_off = static_cast<int32_t>(read_int());
        skip_ws();
        out_rel = 0;
        if (peek() == '"') {
            std::string r;
            read_string(r);
            if (r == "Start") out_rel = 1;
            else if (r == "End") out_rel = 2;
        }
        while (peek() >= 0 && next() != ']');
        return true;
    }

    // 2026-12-12（6.159）：旧实现漏吃 null 之后的逗号 ⇒ "[null,700]" 里 skip_value 停在 ','
    //   于是 y 走到 read_number() 读 ',' 得 0，且把真正的 700 吞进 while(...!=']') 丢掉：
    //   结果 scale 变成 (默认,0)，整层装饰被判 scale≈0 直接丢弃（86.5 s 的背景云/文字/光斑全没了）。
    //   谱面 1253 条 MoveDecorations 里大量是这种半 null 写法（[null,x] / [x,null]），必须按元素吃逗号。
    inline void read_nullable_vec2(double& x, double& y, uint8_t& has_x, uint8_t& has_y) {
        skip_ws_only();
        if (peek() != '[') {
            // Unity/Json.NET 的 Vector2 也接受标量写法（两轴同值）；数字标量按原值展开，
            // 其它类型（null/字符串/对象）仍丢弃。
            const int c0 = peek();
            if (c0 == '-' || c0 == '+' || (c0 >= '0' && c0 <= '9')) {
                const double v = read_number();
                x = v; y = v; has_x = 1; has_y = 1;
            } else {
                skip_value();
            }
            return;
        }
        next();
        skip_ws();
        if (peek() == 'n') { skip_value(); has_x = 0; }
        else { x = read_number(); has_x = 1; }
        skip_ws();
        if (peek() == ',') { next(); skip_ws(); }
        if (peek() == 'n') { skip_value(); has_y = 0; }
        else if (peek() == ']') { has_y = 0; }
        else { y = read_number(); has_y = 1; }
        while (peek() >= 0 && next() != ']');
    }

    // Skips any JSON value (string, number, bool, null, array, object)
    inline void skip_value() {
        skip_ws_only();
        int c = peek();
        if (c < 0) return;
        if (c == '"') {
            std::string dummy;
            read_string(dummy);
        } else if (c == '{' || c == '[') {
            char open = static_cast<char>(c);
            char close = (open == '{') ? '}' : ']';
            pos++;
            int depth = 1;
            while (depth > 0) {
                int ch = next();
                if (ch < 0) break;
                if (ch == '"') {
                    while (true) {
                        int sc = next();
                        if (sc < 0 || sc == '"') break;
                        if (sc == '\\') next();
                    }
                } else if (ch == open) {
                    depth++;
                } else if (ch == close) {
                    depth--;
                }
            }
        } else {
            while (true) {
                int ch = peek();
                if (ch < 0 || ch == ',' || ch == '}' || ch == ']' || ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') break;
                pos++;
            }
        }
    }
};



// AnimateTrack 的枚举字段既可能写成字符串（"Fade"）也可能写成数字（6），两种都吃
inline uint8_t read_anim_type(FastScanner& sc, std::string& tmp) {
    if (sc.peek() == '"') {
        sc.read_string(tmp);
        return parse_anim_type(tmp);
    }
    return static_cast<uint8_t>(sc.read_int());
}







































































} // namespace

void build_tile_blocks(Chart& c) {
    const size_t BS = size_t(1) << Chart::TILE_BLOCK_SHIFT;
    const size_t n = c.tiles.size();
    c.tile_blocks.clear();
    if (n == 0) return;
    const size_t nb = (n + BS - 1) / BS;
    c.tile_blocks.resize(nb);
    for (size_t b = 0; b < nb; ++b) {
        const size_t lo = b * BS;
        const size_t hi = (std::min)(n, lo + BS);
        float mnx = 3.0e38f, mny = 3.0e38f, mxx = -3.0e38f, mxy = -3.0e38f;
        for (size_t i = lo; i < hi; ++i) {
            const float x = static_cast<float>(c.tiles[i].x);
            const float y = static_cast<float>(c.tiles[i].y);
            if (x < mnx) mnx = x;
            if (x > mxx) mxx = x;
            if (y < mny) mny = y;
            if (y > mxy) mxy = y;
            if (c.tiles[i].hold_tiles > 0.0f) {
                const double rad = static_cast<double>(c.tiles[i].angle_deg) * (PI / 180.0);
                const float ex = x + c.tiles[i].hold_tiles * static_cast<float>(std::cos(rad));
                const float ey = y + c.tiles[i].hold_tiles * static_cast<float>(std::sin(rad));
                if (ex < mnx) mnx = ex;
                if (ex > mxx) mxx = ex;
                if (ey < mny) mny = ey;
                if (ey > mxy) mxy = ey;
            }
        }
        c.tile_blocks[b] = {mnx, mny, mxx, mxy};
    }

    // 二级包围盒（每 4096 砖一组），供渲染时两层级空间裁剪
    const size_t BS2_BLOCKS = size_t(1) << (Chart::TILE_BLOCK2_SHIFT - Chart::TILE_BLOCK_SHIFT);
    const size_t nb2 = (nb + BS2_BLOCKS - 1) / BS2_BLOCKS;
    c.tile_blocks2.resize(nb2);
    for (size_t b2 = 0; b2 < nb2; ++b2) {
        const size_t lo = b2 * BS2_BLOCKS;
        const size_t hi = (std::min)(nb, lo + BS2_BLOCKS);
        float mnx = 3.0e38f, mny = 3.0e38f, mxx = -3.0e38f, mxy = -3.0e38f;
        for (size_t b = lo; b < hi; ++b) {
            const Chart::TileBlock& t = c.tile_blocks[b];
            if (t.minx < mnx) mnx = t.minx;
            if (t.miny < mny) mny = t.miny;
            if (t.maxx > mxx) mxx = t.maxx;
            if (t.maxy > mxy) mxy = t.maxy;
        }
        c.tile_blocks2[b2] = {mnx, mny, mxx, mxy};
    }

    // 全谱包围盒 + 砖密度（砖数 / 平方世界单位），用于按可视面积自适应砖索引窗口
    float gmnx = 3.0e38f, gmny = 3.0e38f, gmxx = -3.0e38f, gmxy = -3.0e38f;
    for (const auto& b : c.tile_blocks) {
        if (b.minx < gmnx) gmnx = b.minx;
        if (b.miny < gmny) gmny = b.miny;
        if (b.maxx > gmxx) gmxx = b.maxx;
        if (b.maxy > gmxy) gmxy = b.maxy;
    }
    for (const auto& reg : c.freeroam_regions) {
        for (const auto& cell : reg.cells) {
            if (cell.removed) continue;
            if (cell.x < gmnx) gmnx = cell.x;
            if (cell.y < gmny) gmny = cell.y;
            if (cell.x > gmxx) gmxx = cell.x;
            if (cell.y > gmxy) gmxy = cell.y;
        }
    }
    c.bbox_minx = gmnx;
    c.bbox_miny = gmny;
    c.bbox_maxx = gmxx;
    c.bbox_maxy = gmxy;
    const double area = static_cast<double>(gmxx - gmnx) * static_cast<double>(gmxy - gmny);
    c.tile_density = (area > 1e-6) ? (static_cast<double>(n) / area) : 1.0;
}




// 只读 dump：HYPERORBIT_TIMEDUMP=<路径> 导出全砖到达时刻，用于与原版 floors[].entryTime 逐砖对表
static void dump_tile_times(const Chart& c) {
    const char* p = EngineConfig::get().raw("HYPERORBIT_TIMEDUMP");
    if (!p || !*p) return;
    FILE* f = std::fopen(p, "wb");
    if (!f) { std::fprintf(stderr, "[TD] 无法写 %s\n", p); return; }
    std::fprintf(f, "#i\tt_sec\tbpm\n");
    for (size_t i = 0; i < c.tiles.size(); ++i)
        std::fprintf(f, "%zu\t%.6f\t%.4f\n", i, static_cast<double>(c.tiles[i].t_ns) * 1e-9,
                     static_cast<double>(c.tiles[i].bpm));
    std::fclose(f);
    std::fprintf(stderr, "[TD] 已导出 %zu 砖 -> %s\n", c.tiles.size(), p);
}

// 6.483：把原版每块砖的 _UV2Offset 贴回来（探针 uvoffdump=1 的 `*_uvoff.txt`）。
//   约定：谱面同目录下的 `<chart>.uvoff`；格式 `F <i> seq=<s> off=x,y,z,w has=1`。
//   着色器取 .z/.w 当二维偏移（floormesh_ps L47 `movc r0.xy, ..., cb0[2].zwzz`）。
static void load_uv2off_sidecar(const std::string& chart_path, Chart& out) {
    const std::string p = chart_path + ".uvoff";
    std::FILE* f = std::fopen(p.c_str(), "rb");
    if (!f) return;
    out.uv2off.assign(out.tiles.size() * 2u, 0.0f);
    char line[512];
    int n = 0;
    while (std::fgets(line, sizeof line, f)) {
        int i = -1; float x = 0, y = 0, z = 0, w = 0;
        if (std::sscanf(line, "F %d seq=%*d off=%f,%f,%f,%f", &i, &x, &y, &z, &w) == 5
            || std::sscanf(line, "F %d off=%f,%f,%f,%f", &i, &x, &y, &z, &w) == 5) {
            if (i >= 0 && static_cast<size_t>(i) < out.tiles.size()) {
                const char* comp = std::getenv("HYPERORBIT_UVCOMP");
                const std::string c = comp ? comp : "zw";
                float a = z, b = w;
                if (c == "xy") { a = x; b = y; }
                else if (c == "zwf") { a = z; b = -w; }
                else if (c == "xyf") { a = x; b = -y; }
                else if (c == "xz") { a = x; b = z; }
                out.uv2off[static_cast<size_t>(i) * 2u] = a;
                out.uv2off[static_cast<size_t>(i) * 2u + 1u] = b;
                ++n;
            }
        }
    }
    std::fclose(f);
    load_log("uv2off sidecar: %d 砖相位取自 %s", n, p.c_str());
}

bool load_or_build_chart(const std::string& adofai_path, Chart& out, double speed_trial_override) {
    const int64_t t_start_ns = ho::time::now_ns();
    const double speed_trial_eff = (speed_trial_override > 0.0) ? speed_trial_override : EngineConfig::get().speed_trial;
    out.settings.speed_trial = static_cast<float>(speed_trial_eff);
    bool speed_trial_applied = false;
    uint64_t src_size = 0, src_mtime = 0;
    if (!get_file_info(adofai_path, src_size, src_mtime)) {
        load_log("找不到谱面文件: %s", adofai_path.c_str());
        return false;
    }
    load_log("谱面: %s  (%.1f MB, mtime %llu)",
             adofai_path.c_str(), static_cast<double>(src_size) / 1048576.0,
             static_cast<unsigned long long>(src_mtime));

    // Extract directory
    size_t slash = adofai_path.find_last_of("/\\");
    out.settings.chart_dir = (slash != std::string::npos) ? adofai_path.substr(0, slash) : ".";

#ifdef _WIN32
    FILE* fp = open_utf8(adofai_path, L"rb");
#else
    FILE* fp = open_utf8(adofai_path, "rb");
#endif
    if (!fp) return false;

    FastScanner sc(fp);
    sc.file_size = src_size;   // 打开解析进度日志（每读满 8MB 打一行）
    // Skip UTF-8 BOM if present
    if (sc.peek() == 0xEF) {
        sc.next(); sc.next(); sc.next();
    }

    std::vector<double> raw_angles;
    raw_angles.reserve(1024);

    std::vector<int32_t> twirl_floors;
    std::vector<SetSpeedEv> setspeeds;
    std::vector<MultiPlanetEv> multiplanets;
    std::vector<PauseEv> pauses;
    std::vector<FreeRoamEv> freeroams;
    std::vector<FreeRoamTwirlEv> freeroam_twirls;
    std::vector<FreeRoamRemoveEv> freeroam_removes;
    std::vector<FreeRoamWarningEv> freeroam_warnings;
std::vector<HoldEv> holds;
    std::vector<PosTrackEv> postracks;
    std::vector<ColorTrackEv> colortracks;
    std::vector<HideEv> hides;
    std::vector<RawCamEv> raw_cams;
    std::vector<RawFlashEv> raw_flashes;
    std::vector<RawShakeEv> raw_shakes;
    std::vector<RawBgEv> raw_bgs;
    std::vector<RawSetParticleEv> raw_setparticles;
    std::vector<RawEmitParticleEv> raw_emitparticles;
    std::vector<RawBloomEv> raw_blooms;
    std::vector<RawFpsEv> raw_fps;   // HORB0033：SetFrameRate
    std::vector<RawScalePlanetEv> raw_scale_planets;
    std::vector<RawScaleRadiusEv> raw_scale_radii;
    std::vector<RawMoveTrackEv> raw_moves;
    std::vector<RawRecolorTrackEv> raw_recolors;
    std::vector<RawFilterEv> raw_filters;
    std::vector<RawScreenTileEv> raw_screen_tiles;
    std::vector<RawHallEv> raw_halls;
    std::vector<RawMoveDecoEv> raw_move_decos;
    std::vector<RawRepeatEv> raw_repeats;
    std::vector<RawAnimEv> raw_anims;
    std::vector<RawColorEv> raw_colors;
    // 2.9 新事件
    std::vector<RawScrollEv> raw_scrolls;
    std::vector<RawPlanetEaseEv> raw_planet_eases;
    std::vector<RawScaleMarginEv> raw_scale_margins;
    std::vector<RawCondEv> raw_conds;
    std::vector<RawInputEv> raw_inputs;
    std::vector<RawSoundEv> raw_sounds;
    std::vector<RawHoldSoundEv> raw_holdsounds;
    std::vector<RawDimEv> raw_dims;
    std::vector<RawTapEv> raw_taps;
    std::vector<RawIconEv> raw_icons;
    std::vector<RawHudTextEv> raw_hudtexts;

    std::vector<RawSetTextEv> raw_set_texts;

    std::vector<RawSetObjEv> raw_set_objects;

    std::vector<RawChk> raw_checks;
    std::vector<RawAutoPlayEv> raw_autoplays;
    std::vector<uint8_t> deco_from_actions;
    std::unordered_map<std::string, int32_t> img_map;

    std::string key, val_str;
    out.settings.disable_v15_features = 0;   // LevelData.disableV15Features 缺省 false（version<15 时末尾改 true）
    sc.skip_ws();
    if (sc.next() != '{') {
        std::fclose(fp);
        return false;
    }

    // 6.757：装饰对象解析器（供顶层 decorations 与 actions 中的 AddDecoration/AddText/AddParticle/AddObject 共用）
    auto parse_deco_obj = [&](FastScanner& dsc, bool from_actions) {
        Decoration d{};
        std::string et, img_fn, dkey, dval, components_str;
        bool deco_active = true;
        bool is_mask_deco = false;
        bool has_parallax = false, has_depth = false;
        bool has_hitbox = false, has_fail_hitbox = false, fail_hitbox_val = false;
        double sol0 = 100.0, sol1 = 100.0;
        float par_alpha = -1.0f;

        auto scalar_or_first = [&]() -> double {
            if (dsc.peek() == '[') {
                dsc.next();
                dsc.skip_ws();
                double a = 0.0;
                if (dsc.peek() == '[') {
                    dsc.next();
                    dsc.skip_ws();
                    a = dsc.read_number();
                } else if (dsc.peek() >= 0 && dsc.peek() != ']') {
                    a = dsc.read_number();
                }
                int guard = 0;
                while (dsc.peek() >= 0 && guard < 4096) { if (dsc.next() == ']') break; ++guard; }
                return a;
            }
            return dsc.read_number();
        };
        auto scalar_pair = [&](double& lo, double& hi) {
            lo = 0.0; hi = 0.0;
            if (dsc.peek() == '[') {
                dsc.next();
                dsc.skip_ws();
                if (dsc.peek() == '[') {
                    dsc.next(); dsc.skip_ws(); lo = dsc.read_number(); dsc.skip_ws_only();
                    while (dsc.peek() >= 0 && dsc.peek() != ']' && dsc.peek() != ',') dsc.next();
                    if (dsc.peek() == ',') { dsc.next(); dsc.skip_ws(); hi = dsc.read_number(); }
                } else if (dsc.peek() >= 0 && dsc.peek() != ']') {
                    lo = dsc.read_number(); hi = lo;
                    dsc.skip_ws_only();
                    while (dsc.peek() >= 0 && dsc.peek() != ']' && dsc.peek() != ',') dsc.next();
                    if (dsc.peek() == ',') {
                        dsc.next(); dsc.skip_ws();
                        if (dsc.peek() >= 0 && dsc.peek() != ']') hi = dsc.read_number();
                    }
                }
                int g = 0;
                while (dsc.peek() >= 0 && g < 4096) { if (dsc.next() == ']') break; ++g; }
                return;
            }
            lo = hi = dsc.read_number();
        };
        auto scalar_avg = [&]() -> double {
            double lo = 0.0, hi = 0.0;
            scalar_pair(lo, hi);
            return 0.5 * (lo + hi);
        };
        auto dec_read_vrange = [&](double& ax, double& ay, double& bx, double& by) -> bool {
            dsc.skip_ws_only();
            if (dsc.peek() != '[') { dsc.skip_value(); return false; }
            dsc.next(); dsc.skip_ws();
            auto pair = [&](double& a, double& b) -> bool {
                if (dsc.peek() != '[') return false;
                dsc.next(); dsc.skip_ws();
                bool got = false;
                if (dsc.peek() >= 0 && dsc.peek() != ']') { a = dsc.read_number(); got = true; }
                dsc.skip_ws_only();
                while (dsc.peek() >= 0 && dsc.peek() != ']' && dsc.peek() != ',') dsc.next();
                if (dsc.peek() == ',') { dsc.next(); dsc.skip_ws(); if (dsc.peek() >= 0 && dsc.peek() != ']') { b = dsc.read_number(); got = true; } }
                int g = 0;
                while (dsc.peek() >= 0 && g < 4096) { if (dsc.next() == ']') break; ++g; }
                return got;
            };
            bool g1 = pair(ax, ay);
            dsc.skip_ws();
            while (dsc.peek() >= 0 && dsc.peek() != '[' && dsc.peek() != ']') dsc.next();
            bool g2 = (dsc.peek() == '[') ? pair(bx, by) : false;
            int g = 0;
            while (dsc.peek() >= 0 && g < 4096) { if (dsc.next() == ']') break; ++g; }
            return g1 && g2;
        };
        auto dec_read_col_over_keys = [&](std::vector<ParticleAlphaKey>& adst, std::vector<ParticleColorKey>& cdst) {
            dsc.skip_ws_only();
            if (dsc.peek() != '{') { dsc.skip_value(); return; }
            dsc.next();
            while (true) {
                dsc.skip_ws();
                int c = dsc.peek();
                if (c < 0) break;
                if (c == '}') { dsc.next(); break; }
                if (c == ',') { dsc.next(); continue; }
                std::string k2;
                if (!dsc.read_string(k2)) break;
                dsc.skip_ws();
                if (dsc.peek() == ':') dsc.next();
                dsc.skip_ws();
                if (k2 == "alphaKeys" && dsc.peek() == '[') {
                    dsc.next();
                    while (true) {
                        dsc.skip_ws();
                        int c2 = dsc.peek();
                        if (c2 < 0) break;
                        if (c2 == ']') { dsc.next(); break; }
                        if (c2 == ',') { dsc.next(); continue; }
                        if (c2 != '{') { dsc.skip_value(); continue; }
                        dsc.next();
                        double kt = 0.0, ka = 1.0;
                        while (true) {
                            dsc.skip_ws();
                            int c3 = dsc.peek();
                            if (c3 < 0) break;
                            if (c3 == '}') { dsc.next(); break; }
                            if (c3 == ',') { dsc.next(); continue; }
                            std::string k3;
                            if (!dsc.read_string(k3)) break;
                            dsc.skip_ws();
                            if (dsc.peek() == ':') dsc.next();
                            dsc.skip_ws();
                            if (k3 == "time") kt = dsc.read_number();
                            else if (k3 == "alpha") ka = dsc.read_number();
                            else dsc.skip_value();
                        }
                        if (adst.size() < 8) adst.push_back({static_cast<float>(kt), static_cast<float>(ka)});
                    }
                } else if (k2 == "colorKeys" && dsc.peek() == '[') {
                    dsc.next();
                    while (true) {
                        dsc.skip_ws();
                        int c2 = dsc.peek();
                        if (c2 < 0) break;
                        if (c2 == ']') { dsc.next(); break; }
                        if (c2 == ',') { dsc.next(); continue; }
                        if (c2 != '{') { dsc.skip_value(); continue; }
                        dsc.next();
                        double kt = 0.0; std::string kc;
                        while (true) {
                            dsc.skip_ws();
                            int c3 = dsc.peek();
                            if (c3 < 0) break;
                            if (c3 == '}') { dsc.next(); break; }
                            if (c3 == ',') { dsc.next(); continue; }
                            std::string k3;
                            if (!dsc.read_string(k3)) break;
                            dsc.skip_ws();
                            if (dsc.peek() == ':') dsc.next();
                            dsc.skip_ws();
                            if (k3 == "time") kt = dsc.read_number();
                            else if (k3 == "color") { if (dsc.peek() == '"') dsc.read_string(kc); else dsc.skip_value(); }
                            else dsc.skip_value();
                        }
                        if (cdst.size() < 8 && !kc.empty()) {
                            uint32_t c8 = parse_hex_color(kc.data(), kc.size(), 0xFFFFFFFFu);
                            cdst.push_back({static_cast<float>(kt),
                                            static_cast<float>(c8 & 0xFF) / 255.0f,
                                            static_cast<float>((c8 >> 8) & 0xFF) / 255.0f,
                                            static_cast<float>((c8 >> 16) & 0xFF) / 255.0f});
                        }
                    }
                } else dsc.skip_value();
            }
            if (adst.size() > 1) std::stable_sort(adst.begin(), adst.end(), [](const ParticleAlphaKey& a, const ParticleAlphaKey& b) { return a.t < b.t; });
            if (cdst.size() > 1) std::stable_sort(cdst.begin(), cdst.end(), [](const ParticleColorKey& a, const ParticleColorKey& b) { return a.t < b.t; });
        };

        ho::events::DecoTemps D{
            out, img_map, d, img_fn, is_mask_deco, sol0, sol1, par_alpha
        };
        while (true) {
            dsc.skip_ws();
            int kch = dsc.peek();
            if (kch < 0 || kch == '}') { dsc.next(); break; }
            if (kch != '"') { dsc.next(); continue; }
            dsc.read_string(dkey);
            dsc.skip_ws_only();
            if (dsc.peek() == ':') dsc.next();
            dsc.skip_ws_only();

            if (dkey == "floor") d.floor = static_cast<int32_t>(dsc.read_int());
            else if (dkey == "eventType") { dsc.read_string(et); et = ho::parse::canon_event_type(et); }
            else if (dkey == "decorationImage") { if (dsc.peek() == '"') dsc.read_string(img_fn); else dsc.skip_value(); }
            else if (dkey == "tag") { if (dsc.peek() == '"') dsc.read_string(d.tag); else dsc.skip_value(); }
            else if (dkey == "active" || dkey == "enabled") deco_active = dsc.read_bool() ? true : false;
            else if (dkey == "visible") d.visible = dsc.read_bool() ? 1 : 0;
            else if (dkey == "maskingType") {
                if (dsc.peek() == '"') {
                    dsc.read_string(dval);
                    if (dval == "Mask") d.masking_type = 1;
                    else if (dval == "VisibleInsideMask") d.masking_type = 2;
                    else if (dval == "VisibleOutsideMask") d.masking_type = 3;
                    else d.masking_type = 0;
                } else dsc.skip_value();
            }
            else if (dkey == "useMaskingDepth") d.use_mask_depth = dsc.read_bool() ? 1 : 0;
            else if (dkey == "maskingFrontDepth") d.mask_front_depth = static_cast<int32_t>(dsc.read_int());
            else if (dkey == "maskingBackDepth") d.mask_back_depth = static_cast<int32_t>(dsc.read_int());
            else if (dkey == "maskingTarget") { if (dsc.peek() == '"') dsc.read_string(d.mask_target_tag); else dsc.skip_value(); }
            else if (dkey == "scaleMultiplier") d.scale_mul = static_cast<float>(dsc.read_number());
            else if (dkey == "autoPlay") d.p_auto = dsc.read_bool() ? 1 : 0;
            else if (dkey == "relativeTo") {
                if (dsc.peek() == '"') {
                    dsc.read_string(dval);
                    if (dval == "Camera") d.rel_to = 1;
                    else if (dval == "Global") d.rel_to = 2;
                    else if (dval == "RedPlanet") d.rel_to = 3;
                    else if (dval == "BluePlanet") d.rel_to = 4;
                    else if (dval == "GreenPlanet") d.rel_to = 7;
                    else if (dval == "CameraAspect") d.rel_to = 5;
                    else d.rel_to = 0;
                } else dsc.skip_value();
            }
            else if (dkey == "imageSmoothing") d.image_smoothing = dsc.read_bool() ? 1 : 0;
            else if (dkey == "blendMode") {
                if (dsc.peek() == '"') {
                    dsc.read_string(dval);
                    if (dval == "LinearDodge" || dval == "Additive") d.blend_mode = 1;
                    else if (dval == "Screen") d.blend_mode = 2;
                    else if (dval == "Multiply") d.blend_mode = 3;
                    else if (dval == "Difference") d.blend_mode = 4;
                    else if (dval == "Overlay") d.blend_mode = 5;
                    else if (dval == "SoftLight") d.blend_mode = 6;
                    else d.blend_mode = 0;
                } else dsc.skip_value();
            }
            else if (dkey == "lockRotation") d.lock_rot = dsc.read_bool() ? 1 : 0;
            else if (dkey == "lockScale") d.lock_scale = dsc.read_bool() ? 1 : 0;
            else if (dkey == "stickToFloor") d.stick_to_floor = dsc.read_bool() ? 1 : 0;
            else if (dkey == "position") { double x=0,y=0; uint8_t hx=0,hy=0; dsc.read_nullable_vec2(x,y,hx,hy); if(hx) d.pos_x=static_cast<float>(x); if(hy) d.pos_y=static_cast<float>(y); }
            else if (dkey == "pivotOffset") { double x=0,y=0; uint8_t hx=0,hy=0; dsc.read_nullable_vec2(x,y,hx,hy); if(hx) d.pivot_x=static_cast<float>(x); if(hy) d.pivot_y=static_cast<float>(y); }
            else if (dkey == "cropPivotOffset") { double x=0,y=0; uint8_t hx=0,hy=0; dsc.read_nullable_vec2(x,y,hx,hy); if(hx) d.crop_pivot_x=static_cast<float>(x); if(hy) d.crop_pivot_y=static_cast<float>(y); }
            else if (dkey == "originalSize") { double x=0,y=0; uint8_t hx=0,hy=0; dsc.read_nullable_vec2(x,y,hx,hy); if(hx) d.orig_w=static_cast<float>(x); if(hy) d.orig_h=static_cast<float>(y); }
            else if (dkey == "scale") { double x=100,y=100; uint8_t hx=0,hy=0; dsc.read_nullable_vec2(x,y,hx,hy); if(hx) d.scale_x=static_cast<float>(x); if(hy) d.scale_y=static_cast<float>(y); }
            else if (dkey == "tile") { double x=1,y=1; uint8_t hx=0,hy=0; dsc.read_nullable_vec2(x,y,hx,hy); if(hx) d.tile_x=static_cast<float>(x); if(hy) d.tile_y=static_cast<float>(y); }
            else if (dkey == "parallax") { has_parallax = true; double x=0,y=0; uint8_t hx=0,hy=0; dsc.read_nullable_vec2(x,y,hx,hy); if(hx) d.parallax_x=static_cast<float>(x); if(hy) d.parallax_y=static_cast<float>(y); }
            else if (dkey == "parallaxOffset") { double x=0,y=0; uint8_t hx=0,hy=0; dsc.read_nullable_vec2(x,y,hx,hy); if(hx) d.parallax_ox=static_cast<float>(x); if(hy) d.parallax_oy=static_cast<float>(y); }
            else if (dkey == "rotation") d.rot_deg = static_cast<float>(dsc.read_number());
            else if (dkey == "opacity") d.opacity = static_cast<float>(dsc.read_number());
            else if (dkey == "hitbox") {
                has_hitbox = true;
                if (dsc.peek() == '"') {
                    dsc.read_string(dval);
                    d.hitbox_type = (dval == "Kill") ? 1 : (dval == "Event") ? 2 : 0;
                } else dsc.skip_value();
            }
            else if (dkey == "failHitbox") {
                has_fail_hitbox = true;
                if (dsc.peek() == '"') { dsc.read_string(dval); fail_hitbox_val = (dval == "Enabled"); }
                else fail_hitbox_val = dsc.read_bool();
            }
            else if (dkey == "components") { if (dsc.peek() == '"') dsc.read_string(components_str); else dsc.skip_value(); }
            else if (dkey == "failHitboxType") {
                if (dsc.peek() == '"') {
                    dsc.read_string(dval);
                    d.hitbox_shape = (dval == "Circle") ? 1 : (dval == "Capsule") ? 2 : 0;
                } else dsc.skip_value();
            }
            else if (dkey == "failHitboxScale") {
                double x = 100.0, y = 100.0; uint8_t hx = 0, hy = 0;
                dsc.read_nullable_vec2(x, y, hx, hy);
                if (hx) d.hitbox_sx = static_cast<float>(x / 100.0);
                if (hy) d.hitbox_sy = static_cast<float>(y / 100.0);
            }
            else if (dkey == "failHitboxOffset") {
                double x = 0.0, y = 0.0; uint8_t hx = 0, hy = 0;
                dsc.read_nullable_vec2(x, y, hx, hy);
                if (hx) d.hitbox_ox = static_cast<float>(x);
                if (hy) d.hitbox_oy = static_cast<float>(y);
            }
            else if (dkey == "failHitboxRotation") d.hitbox_rot_deg = static_cast<float>(dsc.read_number());
            else if (dkey == "hitboxDetectTarget") {
                if (dsc.peek() == '"') {
                    dsc.read_string(dval);
                    d.hitbox_detect = (dval == "Decoration") ? 1 : 0;
                } else dsc.skip_value();
            }
            else if (dkey == "hitboxTargetPlanet") {
                if (dsc.peek() == '"') {
                    dsc.read_string(dval);
                    d.hitbox_target_planet = (dval == "Center") ? 1 : (dval == "Orbiting") ? 2 : 0;
                } else dsc.skip_value();
            }
            else if (dkey == "hitboxTriggerType") {
                if (dsc.peek() == '"') {
                    dsc.read_string(dval);
                    d.hitbox_trigger = (dval == "PerTouch") ? 1 : (dval == "Repeat") ? 2 : 0;
                } else dsc.skip_value();
            }
            else if (dkey == "hitboxRepeatInterval") {
                d.hitbox_repeat_s = static_cast<float>(std::max(0.0, dsc.read_number() / 1000.0));
            }
            else if (dkey == "hitboxEventTag") {
                if (dsc.peek() == '"') {
                    dsc.read_string(dval);
                    size_t p0 = 0;
                    while (p0 < dval.size()) {
                        while (p0 < dval.size() && dval[p0] == ' ') ++p0;
                        size_t p1 = p0;
                        while (p1 < dval.size() && dval[p1] != ' ') ++p1;
                        if (p1 > p0) d.hitbox_event_tags.push_back(dval.substr(p0, p1 - p0));
                        p0 = p1;
                    }
                } else dsc.skip_value();
            }
            else if (dkey == "hitboxDecoTag") {
                if (dsc.peek() == '"') {
                    dsc.read_string(dval);
                    size_t p0 = 0;
                    while (p0 < dval.size()) {
                        while (p0 < dval.size() && dval[p0] == ' ') ++p0;
                        size_t p1 = p0;
                        while (p1 < dval.size() && dval[p1] != ' ') ++p1;
                        if (p1 > p0) d.hitbox_deco_tags.push_back(dval.substr(p0, p1 - p0));
                        p0 = p1;
                    }
                } else dsc.skip_value();
            }
            else if (dkey == "decText") { dsc.read_string(d.text); }
            else if (dkey == "fontSize") {
                const double bogus = dsc.read_number();
                if (EngineConfig::get().decodbg) std::fprintf(stderr, "[Deco] ignore fontSize=%.2f (not in src; prefab startingSize 40)\n", bogus);
            }
            else if (dkey == "font") {
                dsc.read_string(dval);
                d.font_id = static_cast<uint8_t>(
                    dval == "Arial" ? 1 :
                    dval == "ComicSansMS" ? 2 :
                    dval == "CourierNew" ? 3 :
                    dval == "Georgia" ? 4 :
                    dval == "Impact" ? 5 :
                    dval == "TimesNewRoman" ? 6 : 0);
            }
            else if (dkey == "alignment") {
                dsc.read_string(dval);
                d.text_align = static_cast<uint8_t>(dval == "Center" ? 1 : dval == "Right" ? 2 : 0);
            }
            else if (dkey == "objectType") {
                dsc.read_string(dval);
                d.obj.type = static_cast<uint8_t>(
                    dval == "Floor" ? 0 : dval == "Planet" ? 1 : dval == "PlayerBubble" ? 2 : 3);
            }
            else if (dkey == "planetColorType") { dsc.read_string(dval);
                d.obj.planet_color_type = static_cast<uint8_t>(
                    dval == "DefaultRed" ? 0 : dval == "DefaultBlue" ? 1 : dval == "Gold" ? 2 :
                    dval == "Overseer" ? 3 : dval == "Custom" ? 4 : 0); }
            else if (dkey == "planetColor") { dsc.read_string(dval);
                d.obj.planet_color = parse_hex_color(dval.data(), dval.size(), d.obj.planet_color); }
            else if (dkey == "planetTailColor") { dsc.read_string(dval);
                d.obj.planet_tail_color = parse_hex_color(dval.data(), dval.size(), d.obj.planet_tail_color); }
            else if (dkey == "trackType") { dsc.read_string(dval);
                d.obj.track_type = static_cast<uint8_t>(dval == "Midspin" ? 1 : 0); }
            else if (dkey == "trackAngle") d.obj.track_angle = static_cast<float>(dsc.read_number());
            else if (dkey == "trackColor") { dsc.read_string(dval);
                d.obj.track_color = parse_hex_color(dval.data(), dval.size(), d.obj.track_color); }
            else if (dkey == "secondaryTrackColor") { dsc.read_string(dval);
                d.obj.track2_color = parse_hex_color(dval.data(), dval.size(), d.obj.track2_color); }
            else if (dkey == "trackColorType") { dsc.read_string(dval);
                d.obj.track_color_type = static_cast<uint8_t>(
                    dval == "Single" ? 0 : dval == "Glow" ? 1 : dval == "Blink" ? 2 :
                    dval == "Switch" ? 3 : dval == "Rainbow" ? 4 : dval == "Volume" ? 5 : 0); }
            else if (dkey == "trackColorAnimDuration") d.obj.track_color_anim = static_cast<float>(
                dsc.read_number() / ho::time::pitch_mul(out.settings.song_pitch));
            else if (dkey == "trackOpacity") d.obj.track_opacity = static_cast<float>(dsc.read_number());
            else if (dkey == "trackStyle") { dsc.read_string(dval);
                d.obj.track_style = static_cast<uint8_t>(
                    dval == "Standard" ? 0 : dval == "Neon" ? 1 : dval == "NeonLight" ? 2 :
                    dval == "Basic" ? 3 : dval == "Gems" ? 4 : dval == "Minimal" ? 5 : 0); }
            else if (dkey == "trackGlowEnabled") d.obj.track_glow_en = static_cast<uint8_t>(dsc.read_bool());
            else if (dkey == "trackGlowColor") { dsc.read_string(dval);
                d.obj.track_glow_color = parse_hex_color(dval.data(), dval.size(), d.obj.track_glow_color); }
            else if (dkey == "trackIcon") { dsc.read_string(dval); d.obj.track_icon = parse_floor_icon(dval); }
            else if (dkey == "trackIconAngle") d.obj.track_icon_angle = static_cast<float>(dsc.read_number());
            else if (dkey == "trackIconFlipped") d.obj.track_icon_flipped = static_cast<uint8_t>(dsc.read_bool());
            else if (dkey == "trackRedSwirl") d.obj.track_red_swirl = static_cast<uint8_t>(dsc.read_bool());
            else if (dkey == "trackGraySetSpeedIcon") d.obj.track_gray_set_speed = static_cast<uint8_t>(dsc.read_bool());
            else if (dkey == "trackSetSpeedIconBpm") d.obj.track_ss_bpm = static_cast<float>(dsc.read_number());
            else if (dkey == "trackIconOutlines") d.obj.track_icon_outline = static_cast<uint8_t>(dsc.read_bool());
            else if (dkey == "bubbleAppearStartOffset") d.obj.bubble_appear_start = static_cast<int16_t>(dsc.read_number());
            else if (dkey == "bubbleAppearEndOffset") d.obj.bubble_appear_end = static_cast<int16_t>(dsc.read_number());
            else if (dkey == "bubbleDisappearOffset") d.obj.bubble_disappear = static_cast<int16_t>(dsc.read_number());
            else if (dkey == "bubbleSpawnOffset") d.obj.bubble_spawn = static_cast<int16_t>(dsc.read_number());
            else if (dkey == "syncFloorDepth") {
                d.sync_floor_depth = static_cast<uint8_t>(dsc.read_bool());
                d.obj.sync_floor_depth = d.sync_floor_depth;
            }
            else if (dkey == "emissionRate") d.p_rate = static_cast<float>(scalar_avg());
            else if (dkey == "particleLifetime") {
                double lo = 1.0, hi = 1.0;
                scalar_pair(lo, hi);
                d.p_life_lo = static_cast<float>(lo); d.p_life_hi = static_cast<float>(hi);
                d.p_life = static_cast<float>(0.5 * (lo + hi));
            }
            else if (dkey == "particleSize") {
                double lo = 10.0, hi = 10.0;
                scalar_pair(lo, hi);
                d.p_size_lo = static_cast<float>(lo); d.p_size_hi = static_cast<float>(hi);
                d.p_size = static_cast<float>(0.5 * (lo + hi));
            }
            else if (dkey == "velocity") {
                double ax = 0.0, ay = 0.0, bx = 0.0, by = 0.0;
                if (dec_read_vrange(ax, ay, bx, by)) {
                    d.p_vx = static_cast<float>(0.5 * (ax + bx));
                    d.p_vx2 = static_cast<float>(0.5 * std::fabs(bx - ax));
                    d.p_vy = static_cast<float>(0.5 * (ay + by));
                    d.p_vy2 = static_cast<float>(0.5 * std::fabs(by - ay));
                }
            }
            else if (dkey == "shapeRadius") d.p_spread = static_cast<float>(scalar_or_first());
            else if (dkey == "gravity") d.p_gravity = static_cast<float>(scalar_or_first());
            else if (dkey == "maxParticles") d.p_max = static_cast<float>(dsc.read_int());
            else if (dkey == "randomSeed") d.p_seed = static_cast<uint32_t>(std::max<int64_t>(0, dsc.read_int()));
            else if (dkey == "simulationSpeed") d.p_sim = static_cast<float>(dsc.read_number() / 100.0);
            else if (dkey == "arc") d.p_arc = static_cast<float>(dsc.read_number());
            else if (dkey == "playDuration") d.p_play_dur = static_cast<float>(dsc.read_number());
            else if (dkey == "loop") d.p_loop = dsc.read_bool() ? 1 : 0;
            else if (dkey == "shapeType") {
                if (dsc.peek() == '"') { dsc.read_string(dval); d.p_shape = (dval == "Rectangle") ? 1 : 0; }
                else dsc.skip_value();
            }
            else if (dkey == "arcMode") {
                if (dsc.peek() == '"') {
                    dsc.read_string(dval);
                    d.p_arc_mode = (dval == "BurstSpread") ? 1 : (dval == "Loop") ? 2 : (dval == "PingPong") ? 3 : 0;
                } else dsc.skip_value();
            }
            else if (dkey == "startRotation") {
                double lo = 0.0, hi = 0.0;
                scalar_pair(lo, hi);
                d.p_srot_lo = static_cast<float>(lo * (PI / 180.0));
                d.p_srot_hi = static_cast<float>(hi * (PI / 180.0));
            }
            else if (dkey == "rotationOverTime") {
                double lo = 0.0, hi = 0.0;
                scalar_pair(lo, hi);
                d.p_rotot_lo = static_cast<float>(lo);
                d.p_rotot_hi = static_cast<float>(hi);
            }
            else if (dkey == "velocityLimitOverLifetime") {
                double lo = 0.0, hi = 0.0;
                scalar_pair(lo, hi);
                d.p_drag0 = static_cast<float>(lo / 100.0);
                d.p_drag1 = static_cast<float>(hi / 100.0);
            }
            else if (dkey == "simulationSpace") {
                if (dsc.peek() == '"') { dsc.read_string(dval); d.p_sim_space = (dval == "World") ? 1 : 0; }
                else dsc.skip_value();
            }
            else if (dkey == "randomTextureTiling") {
                double x = 1.0, y = 1.0; uint8_t hx = 0, hy = 0;
                dsc.read_nullable_vec2(x, y, hx, hy);
                d.p_tile_x = static_cast<int16_t>(std::max(1, static_cast<int>(std::lround(x))));
                d.p_tile_y = static_cast<int16_t>(std::max(1, static_cast<int>(std::lround(y))));
            }
            else if (dkey == "sizeOverLifetime") {
                double a = 100.0, b = 100.0;
                if (dsc.peek() == '[') {
                    dsc.next(); dsc.skip_ws();
                    if (dsc.peek() >= 0 && dsc.peek() != ']') a = dsc.read_number();
                    dsc.skip_ws_only();
                    while (dsc.peek() >= 0 && dsc.peek() != ']' && dsc.peek() != ',') dsc.next();
                    if (dsc.peek() == ',') { dsc.next(); dsc.skip_ws(); b = dsc.read_number(); }
                    int guard = 0;
                    while (dsc.peek() >= 0 && guard < 4096) { if (dsc.next() == ']') break; ++guard; }
                } else dsc.skip_value();
                sol0 = a; sol1 = b;
            }
            else if (dkey == "colorOverLifetime") dec_read_col_over_keys(d.p_alpha, d.p_col_over);
            else if (dkey == "depth") { has_depth = true; d.depth = static_cast<int32_t>(dsc.read_int()); }
            else if (dkey == "color") {
                if (dsc.peek() == '"') {
                    dsc.read_string(dval);
                    d.color = parse_hex_color(dval.data(), dval.size(), d.color);
                } else if (dsc.peek() == '{') {
                    auto read_key_arrays = [&]() {
                        std::vector<GradAlphaKey> akeys;
                        std::vector<GradColorKey> ckeys;
                        while (true) {
                            dsc.skip_ws();
                            int ch = dsc.peek();
                            if (ch < 0) break;
                            if (ch == '}') { dsc.next(); break; }
                            if (ch == ',') { dsc.next(); continue; }
                            std::string k2;
                            if (!dsc.read_string(k2)) break;
                            dsc.skip_ws();
                            if (dsc.peek() == ':') dsc.next();
                            dsc.skip_ws();
                            if ((k2 == "alphaKeys" || k2 == "colorKeys") && dsc.peek() == '[') {
                                dsc.next();
                                while (true) {
                                    dsc.skip_ws();
                                    int c2 = dsc.peek();
                                    if (c2 < 0) break;
                                    if (c2 == ']') { dsc.next(); break; }
                                    if (c2 == ',') { dsc.next(); continue; }
                                    if (c2 != '{') { dsc.skip_value(); continue; }
                                    dsc.next();
                                    double kt = 0.0;
                                    double av = -1.0; std::string cv;
                                    while (true) {
                                        dsc.skip_ws();
                                        int c3 = dsc.peek();
                                        if (c3 < 0) break;
                                        if (c3 == '}') { dsc.next(); break; }
                                        if (c3 == ',') { dsc.next(); continue; }
                                        std::string k3;
                                        if (!dsc.read_string(k3)) break;
                                        dsc.skip_ws();
                                        if (dsc.peek() == ':') dsc.next();
                                        dsc.skip_ws();
                                        if (k3 == "time") kt = dsc.read_number();
                                        else if (k3 == "alpha") av = dsc.read_number();
                                        else if (k3 == "color") { if (dsc.peek() == '"') dsc.read_string(cv); else dsc.skip_value(); }
                                        else dsc.skip_value();
                                    }
                                    if (av >= 0.0) akeys.push_back({kt, av});
                                    if (!cv.empty()) {
                                        uint32_t c8 = parse_hex_color(cv.data(), cv.size(), 0xFFFFFFFFu);
                                        ckeys.push_back({kt, static_cast<double>(c8 & 0xFF), static_cast<double>((c8 >> 8) & 0xFF), static_cast<double>((c8 >> 16) & 0xFF)});
                                    }
                                }
                            } else if (k2 == "color1" && dsc.peek() == '"') {
                                std::string v; dsc.read_string(v);
                                d.color = parse_hex_color(v.data(), v.size(), d.color);
                            } else dsc.skip_value();
                        }
                        integrate_color_keys(ckeys, d.color);
                        if (!akeys.empty()) par_alpha = static_cast<float>(integrate_alpha_keys(akeys));
                    };
                    dsc.next();
                    while (true) {
                        dsc.skip_ws();
                        int ch = dsc.peek();
                        if (ch < 0) break;
                        if (ch == '}') { dsc.next(); break; }
                        if (ch == ',') { dsc.next(); continue; }
                        std::string k2;
                        if (!dsc.read_string(k2)) break;
                        dsc.skip_ws();
                        if (dsc.peek() == ':') dsc.next();
                        dsc.skip_ws();
                        if (k2 == "color1" && dsc.peek() == '"') {
                            std::string v; dsc.read_string(v);
                            d.color = parse_hex_color(v.data(), v.size(), d.color);
                        } else if (k2 == "gradient1" && dsc.peek() == '{') {
                            dsc.next(); read_key_arrays();
                        } else if ((k2 == "alphaKeys" || k2 == "colorKeys") && dsc.peek() == '[') {
                            read_key_arrays();
                        } else dsc.skip_value();
                    }
                } else {
                    dsc.skip_value();
                }
            }
            else dsc.skip_value();
        }
        if (!deco_active) return;   // 6.735：active:false 的装饰原版不创建（scnGame.cs:1411）
        if ((et.empty() || et == "AddDecoration") && img_fn.empty() && !d.text.empty()) {
            img_fn = std::move(d.text);
            d.text.clear();
        }
        if (!has_hitbox && has_fail_hitbox && fail_hitbox_val) d.hitbox_type = 1;
        if ((et.empty() || et == "AddDecoration" || et == "AddText") && !has_parallax && has_depth) {
            const float pv = static_cast<float>((d.depth == 1 || d.depth == -1) ? 0 : d.depth);
            d.parallax_x = pv;
            d.parallax_y = pv;
        }
        if (out.settings.version <= 12 && !components_str.empty()) {
            std::string wrapped = "{" + components_str + "}";
            FastScanner csc(wrapped.data(), wrapped.size());
            csc.skip_ws();
            if (csc.peek() == '{') {
                csc.next();
                while (true) {
                    csc.skip_ws();
                    int ch = csc.peek();
                    if (ch < 0 || ch == '}') { if (ch == '}') csc.next(); break; }
                    if (ch != '"') { csc.next(); continue; }
                    std::string ck;
                    if (!csc.read_string(ck)) break;
                    csc.skip_ws_only();
                    if (csc.peek() == ':') csc.next();
                    csc.skip_ws_only();
                    if (ck == "scrLockToCamera" && csc.peek() == '{') {
                        csc.next();
                        while (true) {
                            csc.skip_ws();
                            int c2 = csc.peek();
                            if (c2 < 0 || c2 == '}') { if (c2 == '}') csc.next(); break; }
                            if (c2 != '"') { csc.next(); continue; }
                            std::string sk;
                            if (!csc.read_string(sk)) break;
                            csc.skip_ws_only();
                            if (csc.peek() == ':') csc.next();
                            csc.skip_ws_only();
                            if (sk == "lockRot") {
                                bool v = csc.read_bool();
                                if (std::abs(d.scale_x - d.scale_y) < 0.001f) d.lock_rot = v ? 1 : 0;
                            } else if (sk == "lockScale") {
                                bool v = csc.read_bool();
                                d.lock_scale = v ? 1 : 0;
                                if (v) d.scale_mul = static_cast<float>(out.settings.cam_zoom / 240.0);
                            } else if (sk == "lockPos") {
                                bool v = csc.read_bool();
                                if (v) { d.parallax_x = 100.0f; d.parallax_y = 100.0f; }
                            } else csc.skip_value();
                        }
                    } else csc.skip_value();
                }
            }
        }
        if (et.empty() || et == "AddDecoration") {
            if (d.hitbox_type != 0 && d.hitbox_detect == 0) out.has_planet_hitboxes = true;
            if (d.hitbox_type != 0 && d.hitbox_detect == 1) out.has_deco_hitboxes = true;
            deco_from_actions.push_back(from_actions ? 1 : 0);
            ho::events::store_add_decoration(D);
        } else if (et == "AddText") {
            deco_from_actions.push_back(from_actions ? 1 : 0);
            ho::events::store_add_text(D);
        } else if (et == "AddParticle") {
            deco_from_actions.push_back(from_actions ? 1 : 0);
            ho::events::store_add_particle(D);
        } else if (et == "AddObject") {
            deco_from_actions.push_back(from_actions ? 1 : 0);
            ho::events::store_add_object(D);
        }
    };

    while (true) {
        sc.skip_ws();
        int c = sc.peek();
        if (c < 0 || c == '}') break;
        if (c != '"') { sc.next(); continue; }
        sc.read_string(key);
        sc.skip_ws_only();
        if (sc.peek() == ':') sc.next();
        sc.skip_ws_only();

        if (key == "angleData") {
            if (sc.next() == '[') {
                while (true) {
                    sc.skip_ws();
                    int ch = sc.peek();
                    if (ch < 0 || ch == ']') { sc.next(); break; }
                    double a = sc.read_number();
                    raw_angles.push_back(a == 999.0 ? 999.0 : std::fmod(std::fmod(a, 360.0) + 360.0, 360.0));
                }
            }
        } else if (key == "pathData") {
            sc.read_string(val_str);
            if (raw_angles.empty()) {
                raw_angles.reserve(val_str.size());
                double prev_ang = 0.0;
                for (char ch : val_str) {
                    double ang = 0.0;
                    if (!try_path_char_to_angle(ch, ang)) {
                        ang = prev_ang + path_char_rel_delta(ch);
                    }
                    raw_angles.push_back(ang);
                    prev_ang = ang;
                }
            }
        } else if (key == "settings") {
            bool has_set_scaling_ratio = false;
            double set_unscaled_size = 100.0;
            uint8_t set_bg_mode = 0;
            if (sc.next() == '{') {
                while (true) {
                    sc.skip_ws();
                    int ch = sc.peek();
                    if (ch < 0 || ch == '}') { sc.next(); break; }
                    if (ch != '"') { sc.next(); continue; }
                    sc.read_string(key);
                    sc.skip_ws_only();
                    if (sc.peek() == ':') sc.next();
                    sc.skip_ws_only();

                    if (key == "songFilename") sc.read_string(out.settings.song_filename);
                    // settings.song / settings.artist：原版 LevelData.song / artist（关卡名与作者）。
                    // 原样存 UTF-8，HUD 第一行显示谱名（清洗在渲染端，见 6.675）。
                    else if (key == "song") { if (sc.peek() == '"') sc.read_string(out.settings.song_title); else sc.skip_value(); }
                    else if (key == "artist") { if (sc.peek() == '"') sc.read_string(out.settings.artist); else sc.skip_value(); }
                    else if (key == "volume") out.settings.song_volume = static_cast<float>(std::clamp(sc.read_number(), 0.0, 200.0) * 0.01);
                    else if (key == "pitch") out.settings.song_pitch = static_cast<float>(std::max(1e-4, sc.read_number()) * 0.01);
                    else if (key == "hitsoundVolume") out.settings.hitsound_volume = static_cast<float>(std::clamp(sc.read_number(), 0.0, 200.0) * 0.01);
                    // SRC: scrConductor.cs:409 `hitSound = levelData.hitsound`（关卡默认击打音）
                    else if (key == "hitsound") {
                        if (sc.peek() == '"') { sc.read_string(val_str); out.settings.default_hitsound = static_cast<int16_t>(hit_sound_index(val_str)); }
                        else { out.settings.default_hitsound = static_cast<int16_t>(sc.read_int()); }
                    }
                    else if (key == "separateCountdownTime") out.settings.separate_countdown_time = sc.read_bool();
                    else if (key == "bpm") out.settings.bpm = sc.read_number();
                    else if (key == "offset") out.settings.offset_ms = sc.read_number();
                    else if (key == "countdownTicks") out.settings.countdown_ticks = static_cast<int>(sc.read_int());
                    else if (key == "version") out.settings.version = static_cast<int>(sc.read_int());
                    else if (key == "relativeTo") { sc.read_string(val_str); out.settings.cam_relative_to = parse_rel_to(val_str); }
                    else if (key == "legacyCamRelativeTo") { out.settings.legacy_cam_relative_to = sc.read_bool(); }
                    else if (key == "legacyFlash") { out.settings.legacy_flash = sc.read_bool(); }
                    else if (key == "legacyTween") { out.settings.legacy_tween = sc.read_bool(); }
                    // HORB0077：MiscSettings 的行星位移缓动初值（LevelData.cs:331-335 → scnGame.cs:304-306）
                    else if (key == "planetEase") { sc.read_string(val_str); out.settings.planet_ease = parse_ease(val_str); }
                    else if (key == "planetEaseParts") out.settings.planet_ease_parts = static_cast<int32_t>(std::llround(sc.read_number()));
                    else if (key == "planetEasePartBehavior") { sc.read_string(val_str); out.settings.planet_ease_behavior = (val_str == "Repeat") ? 1 : 0; }
                    // SRC: LevelData.cs:337-338 miscSettings 的两项（SetDefaultText 未触发前的标题色基准）
                    else if (key == "defaultTextColor") { sc.read_string(val_str); out.settings.hud_text_color = parse_hex_color(val_str.data(), val_str.size(), out.settings.hud_text_color); }
                    else if (key == "defaultTextShadowColor") { sc.read_string(val_str); out.settings.hud_text_shadow = parse_hex_color(val_str.data(), val_str.size(), out.settings.hud_text_shadow); }
                    // S4-8：miscSettings["congratsText"/"perfectText"]（scnGame.cs:1564-1565 原样透传）
                    else if (key == "congratsText") { if (sc.peek() == '"') sc.read_string(out.settings.congrats_text); else sc.skip_value(); }
                    else if (key == "perfectText") { if (sc.peek() == '"') sc.read_string(out.settings.perfect_text); else sc.skip_value(); }
                    // SRC: LevelData.cs:327 `floorIconOutlines => miscSettings.GetBool("floorIconOutlines")`
                    //   → scnGame.cs:319/645 `floor4.outline = tempOutline` → scrFloor.cs:1050
                    //   `outlineSprite.enabled = outline`（图标描边层）。实测谱面默认写 false。
                    else if (key == "floorIconOutlines") out.settings.floor_icon_outlines = sc.read_bool() ? 1 : 0;
                    else if (key == "disableV15Features") out.settings.disable_v15_features = sc.read_bool() ? 1 : 0;
                    else if (key == "stickToFloors") out.settings.stick_to_floors = sc.read_bool() ? 1 : 0;
                    else if (key == "position") {
                        if (sc.next() == '[') {
                            sc.skip_ws(); out.settings.cam_pos_x = sc.read_number();
                            sc.skip_ws(); out.settings.cam_pos_y = sc.read_number();
                            while (sc.peek() >= 0 && sc.next() != ']');
                        }
                    }
                    else if (key == "rotation") out.settings.cam_rot = sc.read_number();
                    else if (key == "zoom") out.settings.cam_zoom = sc.read_number();
                    else if (key == "pulseOnFloor") out.settings.cam_pulse_on_floor = sc.read_bool();
                    // 原版 trackSettings 里"砖块动画提前量"用的就是 beatsAhead/beatsBehind 这两个键
                    // （EditorConstants.key_trackBeatsAhead = "beatsAhead"），和相机那套同名不同义
                    else if (key == "beatsAhead") { out.settings.beats_ahead = sc.read_number(); out.settings.track_beats_ahead = out.settings.beats_ahead; }
                    else if (key == "beatsBehind") { out.settings.beats_behind = sc.read_number(); out.settings.track_beats_behind = out.settings.beats_behind; }
                    else if (key == "backgroundColor") { sc.read_string(val_str); out.settings.bg_color = parse_hex_color(val_str.data(), val_str.size(), out.settings.bg_color); }
                    else if (key == "trackColor") { sc.read_string(val_str); out.settings.track_color = parse_hex_color(val_str.data(), val_str.size(), out.settings.track_color); }
                    else if (key == "secondaryTrackColor") { sc.read_string(val_str); out.settings.sec_track_color = parse_hex_color(val_str.data(), val_str.size(), out.settings.sec_track_color); }
                    else if (key == "trackStyle") { sc.read_string(val_str); out.settings.track_style = parse_track_style(val_str); }
                    // SRC: scrController.cs:379 `tileSize => baseFloorDimensions.x * 2f`；scrFloor.cs:19/21
                    //   LongDimensions.x=0.75（默认 Long）⇒ tileSize=1.5；ShortDimensions.x=0.5 ⇒ 1.0；
                    //   Custom 用 customFloorDimensions.x*2。粒子的 startSize/shape.radius/velocity 都乘 tileSize。
                    else if (key == "tileShape") {
                        sc.read_string(val_str);
                        if (val_str == "Short") {
                            out.settings.tile_shape = 0;
                            out.settings.base_floor_w = 0.50f;
                            out.settings.base_floor_h = 0.413f;
                            out.settings.tile_size = 1.0f;
                        } else if (val_str == "Custom") {
                            out.settings.tile_shape = 2;
                            out.settings.base_floor_w = std::max(0.01f, out.settings.custom_floor_w);
                            out.settings.base_floor_h = std::max(0.01f, out.settings.custom_floor_h);
                            out.settings.tile_size = out.settings.base_floor_w * 2.0f;
                        } else {
                            out.settings.tile_shape = 1;
                            out.settings.base_floor_w = 0.75f;
                            out.settings.base_floor_h = 0.4125f;
                            out.settings.tile_size = 1.5f;
                        }
                    }
                    else if (key == "customFloorDimensions") {
                        double cw = 0.75, chh = 0.4125;
                        if (sc.peek() == '[') {
                            sc.next(); sc.skip_ws();
                            cw = sc.read_number(); sc.skip_ws();
                            if (sc.peek() == ',') sc.next();
                            sc.skip_ws(); chh = sc.read_number(); sc.skip_ws();
                            if (sc.peek() == ']') sc.next();
                        }
                        out.settings.custom_floor_w = static_cast<float>(cw);
                        out.settings.custom_floor_h = static_cast<float>(chh);
                        if (out.settings.tile_shape == 2) {
                            out.settings.base_floor_w = std::max(0.01f, out.settings.custom_floor_w);
                            out.settings.base_floor_h = std::max(0.01f, out.settings.custom_floor_h);
                            out.settings.tile_size = out.settings.base_floor_w * 2.0f;
                        }
                    }
                    else if (key == "trackColorType") { sc.read_string(val_str); out.settings.track_color_type = parse_track_color_type(val_str); }
                    else if (key == "trackColorPulse") { sc.read_string(val_str); out.settings.track_pulse_type = (val_str == "Forward") ? 1 : (val_str == "Backward" ? 2 : 0); }
                    else if (key == "trackPulseLength") out.settings.track_pulse_len = sc.read_number();
                    else if (key == "trackColorAnimDuration") out.settings.track_anim_dur = sc.read_number();
                    else if (key == "trackGlowIntensity") out.settings.track_glow_intensity = sc.read_number();
                    // SRC: LevelData.cs:222 `trackShadowColor => trackSettings.GetNullableColor("trackShadowColor")`
                    //   —— 可空：只有谱面显式写了才覆盖 SetTrackStyle 的风格默认色（scrFloor.cs:1652-1654）。
                    else if (key == "trackShadowColor") {
                        sc.read_string(val_str);
                        // 6.504：`"trackShadowColor": null` 是 ADOFAI 自己序列化出来的"未设置"，
                        //   LevelData.cs:222 走 GetNullableColor ⇒ null 必须当成没有覆盖，
                        //   不能落进 parse_hex_color 的默认值（否则变成不透明黑 a=1.0，
                        //   把 SetTrackStyle 的风格默认色 0.45/0.35 全顶掉）。
                        if (val_str.empty() || val_str == "null") {
                            out.settings.has_track_shadow_color = 0;
                        } else {
                            out.settings.track_shadow_color = parse_hex_color(val_str.data(), val_str.size(), 0xFF000000u);
                            out.settings.has_track_shadow_color = 1;
                        }
                    }
                    else if (key == "trackAnimation") out.settings.track_animation = read_anim_type(sc, val_str);
                    else if (key == "trackDisappearAnimation") out.settings.track_disappear_animation = read_anim_type(sc, val_str);
                    else if (key == "trackBeatsAhead") out.settings.track_beats_ahead = sc.read_number();
                    else if (key == "trackBeatsBehind") out.settings.track_beats_behind = sc.read_number();
                    // 原版全局砖面贴图（LevelData.trackTexture）：空串 = 默认，相对谱面目录
                    else if (key == "trackTexture") {
                        sc.read_string(val_str);
                        if (!val_str.empty()) {
                            auto it = std::find(out.track_textures.begin(), out.track_textures.end(), val_str);
                            if (it == out.track_textures.end()) {
                                out.track_textures.push_back(val_str);
                                out.settings.track_tex_index = static_cast<int32_t>(out.track_textures.size());
                            } else {
                                out.settings.track_tex_index =
                                    static_cast<int32_t>(it - out.track_textures.begin()) + 1;
                            }
                        }
                    }
                    else if (key == "trackTextureScale") {
                        out.settings.track_tex_scale = static_cast<float>(sc.read_number());
                        if (out.settings.track_tex_scale <= 0.0f) out.settings.track_tex_scale = 1.0f;
                    }
                    // 原版默认背景（LevelData.bgShowDefaultBGIfNoImage / bgShowDefaultBGTile /
                    //   bgDefaultBGTileColor / bgDefaultBGShapeType / bgDefaultBGShapeColor / bgImage）
                    else if (key == "bgImage") {
                        sc.read_string(val_str);
                        out.settings.bg_has_image = !val_str.empty();
                        // 6.315：把图名也记下来（原版 scnGame.cs:1905-1912 用它 SetCustomBG）
                        out.settings.bg_image_id = intern_image(out.image_names, img_map, val_str);
                    }
                    else if (key == "bgVideo") sc.read_string(out.settings.bg_video);
                    else if (key == "loopVideo") out.settings.loop_video = sc.read_bool();
                    else if (key == "vidOffset") out.settings.vid_offset_ms = sc.read_number();
                    // SRC: LevelData.cs:277-290 —— 背景图的着色/采样/铺法四项（scnGame.cs:1912 实参）
                    else if (key == "bgImageColor") { sc.read_string(val_str); out.settings.bg_image_color = parse_hex_color(val_str.data(), val_str.size(), out.settings.bg_image_color); }
                    else if (key == "bgDisplayMode") {
                        sc.read_string(val_str);
                        if (val_str == "Unscaled") out.settings.bg_display_mode_set = 1;
                        else if (val_str == "Tiled") out.settings.bg_display_mode_set = 2;
                        else out.settings.bg_display_mode_set = 0;   // FitToScreen
                        set_bg_mode = out.settings.bg_display_mode_set;
                    }
                    else if (key == "loopBG") out.settings.bg_loop_set = sc.read_bool() ? 1 : 0;
                    else if (key == "lockRot") out.settings.bg_lock_rot_set = sc.read_bool() ? 1 : 0;
                    else if (key == "imageSmoothing") out.settings.bg_image_smoothing = sc.read_bool() ? 1 : 0;
                    else if (key == "scalingRatio") { out.settings.bg_scaling_set = static_cast<float>(sc.read_number() / 100.0); has_set_scaling_ratio = true; }
                    else if (key == "unscaledSize") set_unscaled_size = sc.read_number();
                    else if (key == "parallax") {
                        double px = 100.0, py = 100.0; uint8_t hx = 0, hy = 0;
                        sc.read_nullable_vec2(px, py, hx, hy);
                        if (hx) out.settings.bg_parallax_x = static_cast<float>(px);
                        if (hy) out.settings.bg_parallax_y = static_cast<float>(py);
                    }
                    else if (key == "showDefaultBGIfNoImage") out.settings.bg_show_default_if_no_image = sc.read_bool();
                    else if (key == "showDefaultBGTile") out.settings.bg_default_tile = sc.read_bool();
                    else if (key == "defaultBGTileColor") { sc.read_string(val_str); out.settings.bg_default_tile_color = parse_hex_color(val_str.data(), val_str.size(), out.settings.bg_default_tile_color); }
                    else if (key == "defaultBGShapeType") {
                        sc.read_string(val_str);
                        if (val_str == "SingleColor") out.settings.bg_default_shape_type = 1;
                        else if (val_str == "Disabled") out.settings.bg_default_shape_type = 2;
                        else out.settings.bg_default_shape_type = 0;
                    }
                    else if (key == "defaultBGShapeColor") { sc.read_string(val_str); out.settings.bg_default_shape_color = parse_hex_color(val_str.data(), val_str.size(), out.settings.bg_default_shape_color); }
                    else sc.skip_value();
                }
            }
            // SRC: ADOFAI/LevelData.cs:822-840 —— version < 4/11/14 无条件覆盖 legacy* 为 true
            if (out.settings.version < 11) {
                out.settings.legacy_cam_relative_to = true;
            }
            if (out.settings.version < 4) out.settings.legacy_flash = true;
            if (out.settings.version < 14) out.settings.legacy_tween = true;
            if (!has_set_scaling_ratio && set_bg_mode == 1) {
                out.settings.bg_scaling_set = static_cast<float>(set_unscaled_size / 100.0);
            }
            if (out.settings.version < 15) out.settings.disable_v15_features = 1;
            // 6.728：速通倍率同步乘进 song_pitch（对齐 scrConductor.cs:412-421）
            if (!speed_trial_applied && std::abs(speed_trial_eff - 1.0) > 1e-9) {
                out.settings.song_pitch = static_cast<float>(ho::time::pitch_mul(out.settings.song_pitch) * speed_trial_eff);
            }
            speed_trial_applied = true;
            // 6.695：原版 scrFloor.ColorFloor 的入参是 `trackColorAnimDuration / song.pitch`
            //   （ffxRecolorFloorPlus.cs:119 / ffxChangeTrack.cs:43），色波相位基是墙钟 `Time.time`
            //   （scrFloor.cs:1245）。我方 hud.time_sec = 音频帧/采样率，也是墙钟（音频只按 pitch
            //   重采样、不按 speed），所以只要在**设置块解析完之后**除一次 pitch，Glow/Blink/
            //   Switch/Rainbow/Volume 的周期就与原版恒等。放在这里而不是解析键时直除：JSON 键序
            //   不保证 pitch 一定出现在 trackColorAnimDuration 之前。
            out.settings.track_anim_dur /= ho::time::pitch_mul(out.settings.song_pitch);
        } else if (key == "actions") {
            if (sc.next() == '[') {
                std::string act_buf;
                FastScanner asc(static_cast<const char*>(nullptr), 0);
                FastScanner dsc(static_cast<const char*>(nullptr), 0);
                while (true) {
                    sc.skip_ws();
                    int ch = sc.peek();
                    if (ch < 0 || ch == ']') { sc.next(); break; }
                    if (ch != '{') { sc.next(); continue; }
                    if (!sc.capture_object(act_buf)) break;
                    asc.reset(act_buf.data(), act_buf.size());
                    asc.next(); // '{'
                    FastScanner& sc = asc;

                    int32_t floor = 0;
                    std::string et;
                    uint8_t ev_active = 1;   // SRC: ADOFAI\LevelEvent.cs:35+292 / scnGame.cs:1015 —— active:false 的事件原版直接跳过
                    uint8_t is_mult = 0, has_speed_type = 0, has_mult = 0, has_bpm_val = 0;
                    double bpm_val = 100.0, mult_val = 1.0, dur_val = 0.0, ao_val = 0.0;
                    double dm_val = 100.0;
                    uint8_t pl_val = 2;
                    double px = 0.0, py = 0.0, prot = 0.0, pscale = 100.0, popac = 100.0;
                    uint8_t pjust = 0, pedit = 0;
                    // 6.648：Pause 的 countdownTicks / angleCorrectionDir（scnGame.cs:1149-1159）。
                    //   scrFloor.cs:301 angleCorrectionType 初值 -1（Backward），countdownTicks 初值 0（scrFloor.cs:554）。
                    int32_t pcd_ticks = 0;
                    int8_t pcorr = -1;
                    // 6.697：FreeRoam 的 hitsoundOnBeats / hitsoundOffBeats（scnGame.cs:1172-1173）
                    int8_t fr_snd_on = -1, fr_snd_off = -1;
                    uint8_t phas_x = 0, phas_y = 0, phas_scale = 0, phas_opac = 0, phas_rot = 0;
                    uint8_t pstick = 0, phas_stick = 0;
                    int32_t pt_rel_off = 0;
                    uint8_t pt_rel_mode = 0, pt_has_rel = 0;
                    uint8_t dis_pos = 0, dis_rot = 0, dis_scale = 0, dis_opac = 0, dis_stick = 0;
                    uint8_t dis_col = 0, dis_col2 = 0, dis_ctype = 0, dis_cpulse = 0;
                    uint8_t dis_plen = 0, dis_adur = 0, dis_style = 0, dis_outline = 0, dis_glow = 0;
                    int32_t mgap_len = -1;  // gapLength 解析暂存：-1=键缺席（MoveTrack/RecolorTrack 按 0=无缝；RepeatEvents 按 schema 默认 1，6.745）；>=0=显式值
                    uint8_t c_has_col = 0, c_has_style = 0, c_has_outline = 0, c_outline = 0;
                    uint32_t c_col = out.settings.track_color;
                    TrackStyle c_style = out.settings.track_style;
                    uint8_t h_has_icon = 0, h_icon = 0, h_judge = 0;
                    CamRelativeTo cam_rel = CamRelativeTo::Unset;
                    uint8_t cam_min_vfx = 0;
                    EaseType cam_ease = EaseType::Unset;
                    uint8_t has_pos = 0, has_rot = 0, has_zoom = 0;
                    // SRC: ffxCameraPlus.cs:285 `movementTypeUsed = !evnt.disabled["relativeTo"]`，
                    //   以及 positionUsed/rotationUsed/zoomUsed 同款取反。原版"写了但禁用"照样不生效。
                    // 语料里暂时 0 张谱用 disabled 表，纯口径对齐（6.655）。
                    uint8_t cam_dis_rel = 0, cam_dis_pos = 0, cam_dis_rot = 0, cam_dis_zoom = 0;
                    double cam_x = 0.0, cam_y = 0.0, cam_rot = 0.0, cam_zoom = 100.0;
                    int32_t st_off = 0, en_off = 0;
                    uint8_t st_rel = 0, en_rel = 0;
                    uint32_t fl_scol = 0xFFFFFFFF, fl_ecol = 0xFFFFFFFF, ev_col = 0xFFFFFFFF;
                    [[maybe_unused]] uint8_t bg_has_img = 0;
                    // 6.315：CustomBackground 的图像参数（默认值取 LevelEvent 字段缺省）
                    std::string bg_img_name;
                    uint32_t bg_img_col = 0xFFFFFFFF;
                    uint8_t bg_mode = 0, bg_lock = 0, bg_loop = 0, bg_smooth = 1;
                    float bg_scaling = 1.0f;
                    bool bg_has_scaling = false;
                    double bg_unscaled_size = 100.0;
                    double fl_sop = 100.0, fl_eop = 0.0;
                    uint8_t fl_plane = 1, sh_fade = 1, bl_en = 1, sp_target = 0;
                    uint8_t ap_safety = 0, ap_show_status = 1;
                    // SetFrameRate（ffxSetFrameRatePlus.cs）：enabled + frameRate
                    uint8_t fps_en = 0;
                    double fps_val = 0.0;
                    uint8_t has_dur = false, has_fps_en = false, has_fps_val = false;
                    double fr_sz_x = 4.0, fr_sz_y = 4.0;
                    uint8_t fr_has_sz_x = 0, fr_has_sz_y = 0;
                    double fr_out_time = 4.0;
                    EaseType fr_out_ease = EaseType::InOutSine;
                    uint8_t fr_out_cam = 1;
                    uint8_t has_pcd_ticks = 0;
                    double sh_str = 100.0, ev_int = 100.0, bl_thresh = 50.0;
                    // 谱面 JSON 里根本没有 "intensity" 字段时，原版 event.intensity = 0（C# 字段默认值），
                    // ffxSetFilterPlus.StartEffect 在 duration==0 时直接 `SetFilter(filter, en, intensity)`，
                    // duration>0 时 tween 到 0。我们的 ev_int 默认 100 会凭空给滤镜一个满强度。
                    bool has_ev_int = false;
                    FilterType f_type = FilterType::None;
                    uint8_t f_dis_others = 0;
                    uint8_t f_tilt_shift_hole = 0;
                    uint8_t f_vintage = 0;
                    uint8_t f_target_type = 0;
                    std::string f_deco_tag;
                    std::string fp_raw;
                    // SetFilterAdvanced 的实际强度都塞在 filterProperties 字符串里
                    double fp_radius = -1.0, fp_intensity = -1.0;
                    double fp_factor = -1.0;
                    double fp_wave_int = -9999.0;
                    double fp_pix = -9999.0;
                    double fp_glitch_adv = -9999.0;
                    // HORB0040：filter_Smooth（TV_WideScreen 的过渡宽度，%）。缺省 -1 = 该字段没出现。
                    double fp_smooth = -1.0;
                    // 6.376：Color_Switching 的 filter_Color（int 模式的原始值）
                    double fp_color = -1e9;
                    double fp_r0 = -1e9, fp_r1 = -1e9, fp_g0 = -1e9, fp_g1 = -1e9;
                    double fp_b0 = -1e9, fp_b1 = -1e9, fp_s0 = -1e9, fp_s1 = -1e9;
                    // 6.379：EXTRA_Rotation 三参（局部副本，缺省同 .ctor）
                    double fp_rot = -1e9, fp_posx = -1e9, fp_posy = -1e9;
                    // 6.376：EdgeEdge 三通道 Amplifier（float % ⇒ /100），未传置 0
                    double fp_amp_r = -1e9, fp_amp_g = -1e9, fp_amp_b = -1e9;
                    // 6.375：SuperComputer _AlphaHexa（float % ⇒ /100），未传置 0
                    double fp_sc_alpha = -1e9;
                    // 6.374：EarthQuake Speed/X/Y（float % ⇒ /100），未传置 0
                    double fp_eq_speed = -1e9, fp_eq_x = -1e9, fp_eq_y = -1e9;
                    // 6.380-6.382 局部副本
                    double fp_diss = -1e9;
                    // 6.431：Colors_Adjust_ColorRGB 四参
                    double fp_car_r = -1e9, fp_car_g = -1e9, fp_car_b = -1e9, fp_car_br = -1e9;
                    double fp_rr = -1e9, fp_rg = -1e9, fp_rb = -1e9;
                    double fp_gr = -1e9, fp_gg = -1e9, fp_gb = -1e9;
                    double fp_br = -1e9, fp_bg = -1e9, fp_bb = -1e9;
                    double fp_cr = -1e9, fp_cg = -1e9, fp_cb = -1e9;
                    double fp_sw = -1e9, fp_fd = -1e9;
                    uint32_t fp_rgbcol = 0xFFFFFFu;   // 6.433：Color_RGB 的 filter_ColorRGB
                    double fp_dc_col = -1e9;          // 6.435：Colors_DarkColor 的 filter_Colors
                    double fp_yuv_y = -1e9, fp_yuv_u = -1e9, fp_yuv_v = -1e9;   // 6.436
                    double fp_hsv_h = -1e9, fp_hsv_s = -1e9, fp_hsv_v = -1e9;   // 6.437
                    double fp_heat_dis = -1e9, fp_bf_size = -1e9, fp_bf_dis = -1e9, fp_cp_gamma = -1e9;   // 6.438-6.440
                    double fp_lens_cx = -1e9, fp_lens_cy = -1e9, fp_lens_dis = -1e9, fp_spot_r = -1e9;   // 6.441-6.442
    double fp_flush_value = -1e9;   // 6.444
    double fp_dotc_n = -1e9;   // 6.446
    double fp_fly_dist = -1e9, fp_fly_fade = -1e9, fp_fly_zoom = -1e9;   // 6.447
    double fp_zebra_value = -1e9;   // 6.449：FX_ZebraColor 的 filter_Value
    double fp_vig_size = -1e9;   // 6.450/6.451：Circle/HV 的 filter_Size（%）
    double fp_tun_val = -1e9, fp_tun_val2 = -1e9, fp_tun_int = -1e9;   // 6.452：Vision_Tunnel 三参
                    // 6.533：显式标志（取代 cp_zoomfade = −100 的合成哨兵，见 chart.h FilterEvent 注释）
                    uint8_t cp_hole = 0;
                    uint8_t cp_vintage = 0;
                    int32_t fp_fast = 1;
                    uint8_t f_movie = 0;
                    // TV_Chromatical2 的四个字段（原始百分比，-1 = 该字段没出现）
                    double cp_aber = -1.0, cp_fade = -1.0, cp_zoomfade = -1.0, cp_zoomspeed = -1.0;
                    // Noise_TV_3 的三个字段（原始百分比，-1 = 没出现）
                    double tv_fade = -9999.0, tv_add = -9999.0, tv_dist = -9999.0;
                    // CameraFilterPack_Color_Noise 的 Noise 字段（原始百分比，-9999 = 没出现）
                    double cp_noise = -9999.0;
                    // CameraFilterPack_Colors_Brightness 的 filter__Brightness（原始百分比，-1e9 = 没出现）
                    double cp_bright = -1e9;
                    // CameraFilterPack_Colors_BleachBypass 的 filter_Value（原始百分比，-1e9 = 没出现）
                    double cp_bleach = -1e9;
                    // 6.415：Edge_Sigmoid 的 filter_Gain（原始百分比，-1e9 = 没出现）
                    double cp_edge_gain = -1e9;
                    double cp_tvrgb_dist = -1e9;
                    double cp_gb_bright = -1e9;   // 6.420：FX_8bits_gb 的 filter_Brightness
                    double cp_toon_thr = -1e9;
                    double cp_toon_dot = -1e9;
                    double cp_comics_dot = -1e9;
                    double cp_lines_s = -1e9;
                    double cp_lines_p = -1e9;
    double cp_fxgrid_s = -1e9;
    double cp_scan_size = -1e9;
    double cp_scan_speed = -1e9;
    double cp_cthr = -1e9;
    double cp_np_gamma = -1e9;
    double cp_np_colors = -1e9;
    double cp_np_green = -1e9;
                    // 6.405：TV_Artefact 的 Colorisation / Parasite / Noise（原始百分比，-9999 = 没出现）
                    double av_c = -9999.0, av_p = -9999.0, av_n = -9999.0;
                    // CameraFilterPack_Glow_Glow_Color / Glow_Glow（原始值，-9999 = 没出现）
                    double gp_amount = -9999.0, gp_thr = -9999.0, gp_prec = -9999.0, gp_int = -9999.0;
                    uint32_t gp_rgb = 0xFFFFFFu;
                    uint8_t f_tvnoise = 0;
                    // 6.535：Center 的「没出现」改用 -1 哨兵（原 0.5 直接当缺省，丢掉了"这次事件有没有这个键"
                    //   的信息，无法实现 advanced 首启写 0 / 已启动保持当前 的原版语义）。缺省值由 vfx.cpp 的 ap() 决定。
                    double cp_movx = -1.0, cp_movy = -1.0;
                    double st_x = 1.0, st_y = 1.0;
                    std::string ev_tag, deco_tag, deco_img, ev_target_mode;
                    // 6.416：SetParticle 是否带粒子参数。ffxSetParticlePlus.cs:276-304 把
                    //   maxParticles / emissionRate / particleSize 从**事件**写进粒子系统，谱面省略这些键
                    //   ⇒ GetInt/GetFloat 取默认 0 ⇒ emissionRate=0、maxParticles=0，发射器等于静默
                    //   （useXxx = !evnt.disabled["x"]，键缺失不算 disabled）。SUPERMIX 的 32 条 SetParticle
                    //   全部只有 floor/tag/targetMode/duration/ease，所以原版这些粒子从头到尾不发射。
                    [[maybe_unused]] uint8_t sp_has_params = 0;
                    double d_sx = 100.0, d_sy = 100.0;
                    uint8_t d_has_sx = 0, d_has_sy = 0, d_vis = 1;
                    double par_x = 0.0, par_y = 0.0, par_ox = 0.0, par_oy = 0.0;
                    int32_t d_depth = 0;
                    uint32_t md_mask = 0;
    double mpiv_x = 0.0, mpiv_y = 0.0;
    double mcrop_x = 0.0, mcrop_y = 0.0;
    double morig_w = 0.0, morig_h = 0.0;
    uint8_t mrel = 3;
                    uint8_t md_mask_type = 0, md_use_mdepth = 0;
                    int32_t md_mfront = -1, md_mback = -1;
                    std::string md_mask_target;
                    uint8_t md_smoothing = 1;
                    // 6.723：executeOnCurrentFloor schema 缺键默认 false（LevelEditorProperties.json:2346）
                    uint8_t rep_is_floor = 0, rep_exec = 0;
                    int32_t rep_cnt = 1, rep_fcount = 1;   // 6.745：schema 默认 repetitions/floorCount=1
                    double rep_interval = 1.0;
                    // AnimateTrack（原版 ffxChangeTrack + ffxFloorAppear/DisappearPlus）
                    uint8_t an_has_ap = 0, an_ap = 0, an_has_dp = 0, an_dp = 0;
                    double an_ba = 3.0, an_bb = 4.0;
                    uint8_t dis_ap = 0, dis_dp = 0;
                    // ChangeTrack（原版 scnGame L608：整段换轨道颜色状态）
                    uint8_t cs_has_c2 = 0, cs_has_type = 0, cs_has_pulse = 0, cs_has_dur = 0, cs_has_plen = 0;
                    uint32_t cs_c2 = 0xFFFFFFFF;
                    uint8_t cs_type = 0, cs_pulse = 0;
                    double cs_dur = 0.0, cs_plen = 0.0;
                    uint8_t cs_has_tex = 0, cs_has_txs = 0, dis_tex = 0, dis_txs = 0;
                    std::string cs_tex;
                    double cs_txs = 1.0;
                    double cs_glow = 100.0; uint8_t cs_has_glow = 0;
                    // 2.9 新事件（HORB0023）
                    double sc_x = 0.0, sc_y = 0.0;
                    uint8_t sc_has_x = 0, sc_has_y = 0;
                    // HORB0077：SetPlanetRotation 的缓动三元组（原版 LevelEditorProperties 字段名）
                    int32_t pr_parts = 1; uint8_t pr_behavior = 0;   // behavior: 0 = Mirror, 1 = Repeat
                    std::string cond_p, cond_e, cond_l, cond_ve, cond_vl, cond_te, cond_tl, cond_miss, cond_loss, cond_oncp, cond_hit, cond_barely;
                    uint16_t cond_mask = 0;   // 6.744：12 个键的存在位（缺键 → 原版填 schema 默认 "NONE"）
                    std::string in_tag; uint8_t in_target = 0, in_state = 0; bool in_ignore = false;
                    std::string snd_hitsound, hold_start, hold_loop, hold_end, hold_mid;
                    std::string hold_mid_type, hold_mid_rel;
                    // 缺键默认值：**不是 0**。`LevelEvent.Decode` 在读完 JSON 后会把每个缺失的属性补成
                    //   `LevelEventInfo.value_default` 并存进 data（`ADOFAI/LevelEvent.cs:299-321`），
                    //   所以 `ffxSetHitsound.cs:23`、`ffxPlaySound.cs:100-103`、`ffxSetHoldsound.cs:31-32`
                    //   里的 `GetInt/GetFloat` 永远拿得到值（`LevelEventInfo` 的 schema 不在反编译子集里）。
                    //   这里沿用编辑器新建事件的缺省（`scnEditor.cs:6528` hitsoundVolume=100；pitch/delay 同 UI 缺省）。
                    double snd_vol = 100.0, snd_pitch = 100.0, snd_off = 0.0, snd_dur = 0.0, hold_vol = 100.0;
                    // SetHitsound 的 gameSound（GameSound 枚举：0 = Hitsound, 1 = Midspin）
                    uint8_t snd_game_sound = 0;
                    double hold_mid_delay = 0.5;
                    uint8_t hold_landing_anim = 0;
                    double dim_len = 100.0, dim_wid = 100.0;
                    int32_t tap_cnt = 0, chk_off = 0;
                    uint8_t fi_icon = FI_NONE, fi_flip = 0, fi_gray = 0;
                    double fi_angle = 0.0;
                    std::string hud_title, dec_text_val; uint32_t hud_col = 0xFFFFFFFF;
                    uint8_t hud_has_title = 0, hud_has_col = 0;
                    // SetDefaultText：defaultTextShadowColor / levelTitlePosition
                    uint32_t hud_shadow = 0x00000000u; uint8_t hud_has_shadow = 0;
                    double hud_px = 0.0, hud_py = 0.0; uint8_t hud_has_pos = 0;
                    std::string hud_congrats, hud_perfect;
                    uint8_t hud_has_congrats = 0, hud_has_perfect = 0;
                    // SRC: ffxSetObjectPlus.cs:238-283 —— SetObject 的 18 个字段（has_* = 键存在即生效）
                    uint32_t so_pcol = 0x00000000u, so_pcol2 = 0x00000000u;
                    uint8_t so_has_pcol = 0, so_has_pcol2 = 0;
                    double so_angle = 0.0; uint8_t so_has_angle = 0;
                    [[maybe_unused]] uint8_t so_coltype = 0, so_has_coltype = 0;
                    uint32_t so_col = 0x00000000u, so_col2 = 0x00000000u;
                    uint8_t so_has_col = 0, so_has_col2 = 0;
                    // 注意：SetObject 的 trackColorType / trackStyle 是**对象侧枚举**
                    //   （ffxSetObjectPlus.cs:26 `public FloorDecorationColorType trackColorType`、
                    //    :46 `public TrackStyle trackStyle`），先存原文再按 AddObject 的同一套编号换算
                    std::string so_coltype_str, so_style_str;
                    uint8_t so_has_coltype_str = 0, so_has_style_str = 0;
                    double so_anim = 1.0; uint8_t so_has_anim = 0;
                    double so_opac = 1.0; uint8_t so_has_opac = 0;
                    uint8_t so_icon = 0, so_has_icon = 0;
                    double so_icon_angle = 0.0; uint8_t so_has_icon_angle = 0;
                    uint8_t so_icon_flip = 0, so_has_icon_flip = 0;
                    uint8_t so_red_swirl = 0, so_has_red_swirl = 0;
                    uint8_t so_gray_ss = 0, so_has_gray_ss = 0;
                    uint8_t so_glow_en = 0, so_has_glow_en = 0;
                    uint32_t so_glow_col = 0x00000000u; uint8_t so_has_glow_col = 0;
                    uint8_t so_outline = 0, so_has_outline = 0;
                    uint8_t so_sync_depth = 0, so_has_sync_depth = 0;
                    double dim_has_len = 0.0, dim_has_wid = 0.0;
                    // HORB0078：SetParticle 参数（原版 ffxSetParticlePlus.Decode）与 EmitParticle.count
                    uint8_t spc_col = 0, spc_life = 0, spc_size = 0, spc_sol = 0, spc_vel = 0;
                    uint8_t spc_rad = 0, spc_rate = 0, spc_max = 0, spc_sim = 0, spc_arc = 0;
                    uint8_t spc_shape = 0, spc_lrot = 0, spc_lscale = 0, spc_rotot = 0;
                    uint8_t spc_arcmode = 0, spc_arcmode_v = 0, spc_drag = 0, spc_col_over = 0;
                    [[maybe_unused]] uint32_t spc_color = 0xFFFFFFFFu;
                    double spc_life_v = 1.0, spc_life_lo = 1.0, spc_life_hi = 1.0, spc_size_v = 10.0, spc_sol0 = 100.0, spc_sol1 = 100.0;
                    double spc_drag0 = 0.0, spc_drag1 = 0.0;
                    std::vector<ParticleAlphaKey> spc_alpha_keys;
                    std::vector<ParticleColorKey> spc_col_keys;
                    double spc_size_lo = 10.0, spc_size_hi = 10.0;
                    double spc_vx0 = 0.0, spc_vx1 = 0.0, spc_vy0 = 0.0, spc_vy1 = 0.0;
                    double spc_rad_v = 1.0, spc_rate_v = 10.0, spc_max_v = 1000.0, spc_sim_v = 100.0, spc_arc_v = 360.0;
                    int32_t spc_shape_v = 0, spc_lrot_v = 0, spc_lscale_v = 0;
                    double spc_rotot_v = 0.0, spc_rotot_lo = 0.0, spc_rotot_hi = 0.0;
                    int32_t emit_count_v = 0;
                    // FloatPair（[min,max]）读取：原版 PropertyType.FloatPair。缺省/异常保持原值。
                    auto read_fpair = [&](double& a, double& b) -> bool {
                        sc.skip_ws_only();
                        if (sc.peek() != '[') { sc.skip_value(); return false; }
                        sc.next(); sc.skip_ws();
                        bool got = false;
                        if (sc.peek() >= 0 && sc.peek() != ']') { a = sc.read_number(); b = a; got = true; }
                        sc.skip_ws_only();
                        while (sc.peek() >= 0 && sc.peek() != ']' && sc.peek() != ',') sc.next();
                        if (sc.peek() == ',') { sc.next(); sc.skip_ws(); if (sc.peek() >= 0 && sc.peek() != ']') { b = sc.read_number(); got = true; } }
                        int g = 0;
                        while (sc.peek() >= 0 && g < 4096) { if (sc.next() == ']') break; ++g; }
                        if (!got) b = a;
                        return got;
                    };
                    // velocity：Vector2Range = [[x0,y0],[x1,y1]]（SRC: scrParticleDecoration.cs:176-178）
                    auto read_vrange = [&]() -> bool {
                        sc.skip_ws_only();
                        if (sc.peek() != '[') { sc.skip_value(); return false; }
                        sc.next(); sc.skip_ws();
                        double a0 = 0, a1 = 0, b0 = 0, b1 = 0;
                        bool got = read_fpair(a0, a1);      // Item1 = (x, y)
                        sc.skip_ws();
                        while (sc.peek() >= 0 && sc.peek() != '[' && sc.peek() != ']') sc.next();
                        bool got2 = false;
                        if (sc.peek() == '[') got2 = read_fpair(b0, b1);
                        int g = 0;
                        while (sc.peek() >= 0 && g < 4096) { if (sc.next() == ']') break; ++g; }
                        if (!got || !got2) return false;
                        spc_vx0 = std::min(a0, b0); spc_vx1 = std::max(a0, b0);
                        spc_vy0 = std::min(a1, b1); spc_vy1 = std::max(a1, b1);
                        return true;
                    };
                    // MinMaxGradient：取 color1 与 gradient1 里 colorKeys/alphaKeys 的平均值
                    // （SRC: ffxSetParticlePlus.cs:274 `evnt.GetMinMaxGradient("color")`）
                    float spc_alpha = 1.0f;
                    auto read_gradient = [&](uint32_t& col_out, float& alpha_out) -> bool {
                        sc.skip_ws_only();
                        if (sc.peek() != '{') { sc.skip_value(); return false; }
                        sc.next();
                        std::vector<GradAlphaKey> akeys;
                        std::vector<GradColorKey> ckeys;
                        std::function<void()> read_key_arrays;
                        read_key_arrays = [&]() {
                            // 已在 '[' 之前
                            if (sc.peek() != '[') { sc.skip_value(); return; }
                            sc.next();
                            while (true) {
                                sc.skip_ws();
                                int c2 = sc.peek();
                                if (c2 < 0) break;
                                if (c2 == ']') { sc.next(); break; }
                                if (c2 == ',') { sc.next(); continue; }
                                if (c2 != '{') { sc.skip_value(); continue; }
                                sc.next();
                                double kt = 0.0;
                                double av = -1.0; std::string cv;
                                while (true) {
                                    sc.skip_ws();
                                    int c3 = sc.peek();
                                    if (c3 < 0) break;
                                    if (c3 == '}') { sc.next(); break; }
                                    if (c3 == ',') { sc.next(); continue; }
                                    std::string k3;
                                    if (!sc.read_string(k3)) break;
                                    sc.skip_ws();
                                    if (sc.peek() == ':') sc.next();
                                    sc.skip_ws();
                                    if (k3 == "time") kt = sc.read_number();
                                    else if (k3 == "alpha") av = sc.read_number();
                                    else if (k3 == "color") { if (sc.peek() == '"') sc.read_string(cv); else sc.skip_value(); }
                                    else sc.skip_value();
                                }
                                if (av >= 0.0) akeys.push_back({kt, av});
                                if (!cv.empty()) {
                                    uint32_t c8 = parse_hex_color(cv.data(), cv.size(), 0xFFFFFFFFu);
                                    ckeys.push_back({kt, static_cast<double>(c8 & 0xFF), static_cast<double>((c8 >> 8) & 0xFF), static_cast<double>((c8 >> 16) & 0xFF)});
                                }
                            }
                        };
                        while (true) {
                            sc.skip_ws();
                            int ch = sc.peek();
                            if (ch < 0) break;
                            if (ch == '}') { sc.next(); break; }
                            if (ch == ',') { sc.next(); continue; }
                            std::string k2;
                            if (!sc.read_string(k2)) break;
                            sc.skip_ws();
                            if (sc.peek() == ':') sc.next();
                            sc.skip_ws();
                            if (k2 == "color1" && sc.peek() == '"') { std::string v; sc.read_string(v); col_out = parse_hex_color(v.data(), v.size(), col_out); }
                            else if (k2 == "gradient1" && sc.peek() == '{') {
                                sc.next();
                                while (true) {
                                    sc.skip_ws();
                                    int c3 = sc.peek();
                                    if (c3 < 0) break;
                                    if (c3 == '}') { sc.next(); break; }
                                    if (c3 == ',') { sc.next(); continue; }
                                    std::string k3;
                                    if (!sc.read_string(k3)) break;
                                    sc.skip_ws();
                                    if (sc.peek() == ':') sc.next();
                                    sc.skip_ws();
                                    if (k3 == "alphaKeys" || k3 == "colorKeys") read_key_arrays();
                                    else sc.skip_value();
                                }
                            }
                            else if ((k2 == "alphaKeys" || k2 == "colorKeys") && sc.peek() == '[') read_key_arrays();
                            else sc.skip_value();
                        }
                        integrate_color_keys(ckeys, col_out);
                        if (!akeys.empty()) alpha_out = static_cast<float>(integrate_alpha_keys(akeys));
                        return true;
                    };

                    ho::events::ParseTemps T{
                        out, img_map, twirl_floors, setspeeds, multiplanets, pauses, freeroams,
                        freeroam_twirls, freeroam_removes, freeroam_warnings,
                        holds, postracks, colortracks, hides, raw_cams, raw_flashes,
                        raw_shakes, raw_bgs, raw_setparticles, raw_emitparticles, raw_blooms, raw_fps,
                        raw_scale_planets, raw_scale_radii, raw_moves, raw_recolors, raw_filters, raw_screen_tiles,
                        raw_halls, raw_move_decos, raw_repeats, raw_anims, raw_colors, raw_scrolls,
                        raw_planet_eases, raw_scale_margins, raw_conds, raw_inputs, raw_sounds, raw_holdsounds,
                        raw_dims, raw_taps, raw_icons, raw_hudtexts, raw_set_texts, raw_set_objects,
                        raw_checks, raw_autoplays, floor, et, ev_active, is_mult, has_speed_type,
                        has_mult, has_bpm_val, bpm_val, mult_val, dur_val, ao_val,
                        dm_val, pl_val, px, py, prot, pscale,
                        popac, pjust, pedit, pcd_ticks, pcorr, fr_snd_on, fr_snd_off, phas_x, phas_y, phas_scale,
                        phas_opac, phas_rot, pstick, phas_stick, mgap_len, c_has_col,
                        c_has_style, c_has_outline, c_outline, c_col, c_style, h_has_icon,
                        h_icon, h_judge, cam_rel, cam_min_vfx, cam_ease, has_pos, has_rot,
                        has_zoom, cam_x, cam_y, cam_rot, cam_zoom, st_off,
                        en_off, st_rel, en_rel, fl_scol, fl_ecol, ev_col,
                        bg_img_name, bg_img_col, bg_mode, bg_lock, bg_loop, bg_scaling, bg_smooth,
                        fl_sop, fl_eop, fl_plane, sh_fade, ap_safety, ap_show_status, bl_en, sp_target,
                        fps_en, fps_val, sh_str, ev_int, bl_thresh, has_ev_int,
                        f_type, f_dis_others, f_tilt_shift_hole, f_vintage, f_target_type, f_deco_tag,
                        fp_raw, fp_radius, fp_intensity, fp_factor, fp_wave_int, fp_pix,
                        fp_glitch_adv, fp_smooth, fp_color, fp_r0, fp_r1, fp_g0,
                        fp_g1, fp_b0, fp_b1, fp_s0, fp_s1, fp_rot,
                        fp_posx, fp_posy, fp_amp_r, fp_amp_g, fp_amp_b, fp_sc_alpha,
                        fp_eq_speed, fp_eq_x, fp_eq_y, fp_diss, fp_car_r, fp_car_g,
                        fp_car_b, fp_car_br, fp_rr, fp_rg, fp_rb, fp_gr,
                        fp_gg, fp_gb, fp_br, fp_bg, fp_bb, fp_cr,
                        fp_cg, fp_cb, fp_sw, fp_fd, fp_rgbcol, fp_dc_col,
                        fp_yuv_y, fp_yuv_u, fp_yuv_v, fp_hsv_h, fp_hsv_s, fp_hsv_v,
                        fp_heat_dis, fp_bf_size, fp_bf_dis, fp_cp_gamma, fp_lens_cx, fp_lens_cy,
                        fp_lens_dis, fp_spot_r, fp_flush_value, fp_dotc_n, fp_fly_dist, fp_fly_fade, fp_fly_zoom,
                        fp_zebra_value, fp_vig_size, fp_tun_val, fp_tun_val2, fp_tun_int, cp_hole,
                        cp_vintage, fp_fast, f_movie, cp_aber, cp_fade, cp_zoomfade,
                        cp_zoomspeed, tv_fade, tv_add, tv_dist, cp_noise, cp_bright,
                        cp_bleach, cp_edge_gain, cp_tvrgb_dist, cp_gb_bright, cp_toon_thr, cp_toon_dot,
                        cp_comics_dot, cp_lines_s, cp_lines_p, cp_fxgrid_s, cp_scan_size, cp_scan_speed,
                        cp_cthr, cp_np_gamma, cp_np_colors, cp_np_green, av_c, av_p,
                        av_n, gp_amount, gp_thr, gp_prec, gp_int, gp_rgb,
                        f_tvnoise, cp_movx, cp_movy, st_x, st_y, ev_tag,
                        deco_tag, deco_img, ev_target_mode, d_sx, d_sy, d_has_sx,
                        d_has_sy, d_vis, par_x, par_y, par_ox, par_oy,
                        d_depth, md_mask, mpiv_x, mpiv_y, mcrop_x, mcrop_y, morig_w, morig_h, mrel, md_mask_type,
                        md_use_mdepth, md_mfront, md_mback, md_mask_target, md_smoothing, rep_is_floor, rep_exec,
                        rep_cnt, rep_fcount, rep_interval, an_has_ap, an_ap, an_has_dp,
                        an_dp, an_ba, an_bb, dis_ap, dis_dp, cs_has_c2,
                        cs_has_type, cs_has_pulse, cs_has_dur, cs_has_plen, cs_c2, cs_type,
                        cs_pulse, cs_dur, cs_plen, cs_has_tex, cs_has_txs, dis_tex,
                        dis_txs, cs_tex, cs_txs, cs_glow, cs_has_glow, sc_x,
                        sc_y, sc_has_x, sc_has_y, pr_parts, pr_behavior, cond_p,
                        cond_e, cond_l, cond_ve, cond_vl, cond_te, cond_tl,
                        cond_miss, cond_loss, cond_oncp, cond_hit, cond_barely, cond_mask, in_tag,
                        in_target, in_state, in_ignore, snd_hitsound, hold_start, hold_loop, hold_end,
                        hold_mid, hold_mid_type, hold_mid_rel, snd_vol, snd_pitch, snd_off,
                        snd_dur, hold_vol, hold_mid_delay, hold_landing_anim, dim_len, dim_wid,
                        tap_cnt, chk_off, fi_icon, fi_flip, fi_gray, fi_angle,
                        hud_title, dec_text_val, hud_col, hud_has_title, hud_has_col, hud_shadow,
                        hud_has_shadow, hud_px, hud_py, hud_has_pos, hud_congrats, hud_perfect,
                        hud_has_congrats, hud_has_perfect,
                        so_pcol, so_pcol2, so_has_pcol, so_has_pcol2, so_angle, so_has_angle,
                        so_col, so_col2, so_has_col, so_has_col2, so_coltype_str, so_style_str,
                        so_has_coltype_str, so_has_style_str, so_anim, so_has_anim, so_opac, so_has_opac,
                        so_icon, so_has_icon, so_icon_angle, so_has_icon_angle, so_icon_flip, so_has_icon_flip,
                        so_red_swirl, so_has_red_swirl, so_gray_ss, so_has_gray_ss, so_glow_en, so_has_glow_en,
                        so_glow_col, so_has_glow_col, so_outline, so_has_outline, so_sync_depth, so_has_sync_depth,
                        dim_has_len, dim_has_wid, spc_col, spc_life, spc_size, spc_sol,
                        spc_vel, spc_rad, spc_rate, spc_max, spc_sim, spc_arc,
                        spc_shape, spc_lrot, spc_lscale, spc_rotot,
                        spc_arcmode, spc_arcmode_v, spc_drag, spc_drag0, spc_drag1,
                        spc_life_lo, spc_life_hi, spc_col_over, spc_alpha_keys, spc_col_keys, spc_life_v, spc_size_v,
                        spc_sol0, spc_sol1, spc_size_lo, spc_size_hi, spc_vx0, spc_vx1,
                        spc_vy0, spc_vy1, spc_rad_v, spc_rate_v, spc_max_v, spc_sim_v,
                        spc_arc_v, spc_shape_v, spc_lrot_v, spc_lscale_v, spc_rotot_v, spc_rotot_lo,
                        spc_rotot_hi, emit_count_v, spc_alpha, snd_game_sound, pt_rel_off, pt_rel_mode, pt_has_rel,
                        fr_sz_x, fr_sz_y, fr_has_sz_x, fr_has_sz_y, fr_out_time, fr_out_ease, fr_out_cam, has_pcd_ticks
                    };
                    while (true) {
                        sc.skip_ws();
                        int kch = sc.peek();
                        if (kch < 0 || kch == '}') { sc.next(); break; }
                        if (kch != '"') { sc.next(); continue; }
                        sc.read_string(key);
                        sc.skip_ws_only();
                        if (sc.peek() == ':') sc.next();
                        sc.skip_ws_only();

                        if (key == "floor") floor = static_cast<int32_t>(sc.read_int());
                        else if (key == "eventType") { sc.read_string(et); et = ho::parse::canon_event_type(et); }
                        else if (key == "eventTag") sc.read_string(ev_tag);
                        else if (key == "active") ev_active = sc.read_bool() ? 1 : 0;
                        else if (key == "tag") sc.read_string(deco_tag);
                        else if (key == "targetMode") sc.read_string(ev_target_mode);
                        // ---- HORB0078：SetParticle 的参数（原版 ffxSetParticlePlus.Decode:271-319）----
                        //   注意 disabled 语义：谱面没写这个键 ⇒ 原版 useXxx=false ⇒ 参数不动。
                        //   所以这里只记「出现过」的键，事件分支按 has_* 决定要不要生成补间。
                        else if (key == "count") { emit_count_v = static_cast<int32_t>(sc.read_int()); }
                        else if (key == "emissionRate") {
                            // SRC: ffxSetParticlePlus.cs:286 `emissionRate = evnt.GetInt("emissionRate")` —— Int 标量
                            //   （LevelEditorProperties：SetParticle.emissionRate = Int 10；AddParticle 才是 FloatPair）。
                            // 6.735：旧代码走 read_fpair（要求 '[' 开头），数字被 skip_value 吞掉 ⇒ emissionRate 100% 静默丢弃。
                            spc_rate = 1;
                            if (sc.peek() == '[') {
                                double a = 10.0, b = 10.0;
                                if (read_fpair(a, b)) spc_rate_v = 0.5 * (a + b);
                            } else {
                                spc_rate_v = sc.read_number();
                            }
                        }
                        else if (key == "maxParticles") { spc_max = 1; spc_max_v = static_cast<double>(sc.read_int()); }
                        else if (key == "particleSize") {
                            double a = 10.0, b = 10.0;
                            if (read_fpair(a, b)) { spc_size = 1; spc_size_v = 0.5 * (a + b); spc_size_lo = a; spc_size_hi = b; }
                        }
                        else if (key == "particleLifetime") {
                            double a = 1.0, b = 1.0;
                            if (read_fpair(a, b)) { spc_life = 1; spc_life_lo = a; spc_life_hi = b; spc_life_v = 0.5 * (a + b); }
                        }
                        else if (key == "arcMode") {
                            if (sc.peek() == '"') {
                                sc.read_string(val_str);
                                spc_arcmode = 1;
                                spc_arcmode_v = (val_str == "BurstSpread") ? 1 : (val_str == "Loop") ? 2 : (val_str == "PingPong") ? 3 : 0;
                            } else sc.skip_value();
                        }
                        else if (key == "velocityLimitOverLifetime") {
                            double a = 0.0, b = 0.0;
                            if (read_fpair(a, b)) { spc_drag = 1; spc_drag0 = a / 100.0; spc_drag1 = b / 100.0; }
                        }
                        else if (key == "colorOverLifetime") {
                            if (sc.peek() == '{') {
                                sc.next();
                                spc_col_over = 1;
                                spc_alpha_keys.clear();
                                spc_col_keys.clear();
                                while (true) {
                                    sc.skip_ws();
                                    int c = sc.peek();
                                    if (c < 0) break;
                                    if (c == '}') { sc.next(); break; }
                                    if (c == ',') { sc.next(); continue; }
                                    std::string k2;
                                    if (!sc.read_string(k2)) break;
                                    sc.skip_ws();
                                    if (sc.peek() == ':') sc.next();
                                    sc.skip_ws();
                                    if (k2 == "alphaKeys" && sc.peek() == '[') {
                                        sc.next();
                                        while (true) {
                                            sc.skip_ws();
                                            int c2 = sc.peek();
                                            if (c2 < 0) break;
                                            if (c2 == ']') { sc.next(); break; }
                                            if (c2 == ',') { sc.next(); continue; }
                                            if (c2 != '{') { sc.skip_value(); continue; }
                                            sc.next();
                                            double kt = 0.0, ka = 1.0;
                                            while (true) {
                                                sc.skip_ws();
                                                int c3 = sc.peek();
                                                if (c3 < 0) break;
                                                if (c3 == '}') { sc.next(); break; }
                                                if (c3 == ',') { sc.next(); continue; }
                                                std::string k3;
                                                if (!sc.read_string(k3)) break;
                                                sc.skip_ws();
                                                if (sc.peek() == ':') sc.next();
                                                sc.skip_ws();
                                                if (k3 == "time") kt = sc.read_number();
                                                else if (k3 == "alpha") ka = sc.read_number();
                                                else sc.skip_value();
                                            }
                                            spc_alpha_keys.push_back({static_cast<float>(kt), static_cast<float>(ka)});
                                        }
                                    } else if (k2 == "colorKeys" && sc.peek() == '[') {
                                        sc.next();
                                        while (true) {
                                            sc.skip_ws();
                                            int c2 = sc.peek();
                                            if (c2 < 0) break;
                                            if (c2 == ']') { sc.next(); break; }
                                            if (c2 == ',') { sc.next(); continue; }
                                            if (c2 != '{') { sc.skip_value(); continue; }
                                            sc.next();
                                            double kt = 0.0; std::string kc;
                                            while (true) {
                                                sc.skip_ws();
                                                int c3 = sc.peek();
                                                if (c3 < 0) break;
                                                if (c3 == '}') { sc.next(); break; }
                                                if (c3 == ',') { sc.next(); continue; }
                                                std::string k3;
                                                if (!sc.read_string(k3)) break;
                                                sc.skip_ws();
                                                if (sc.peek() == ':') sc.next();
                                                sc.skip_ws();
                                                if (k3 == "time") kt = sc.read_number();
                                                else if (k3 == "color") { if (sc.peek() == '"') sc.read_string(kc); else sc.skip_value(); }
                                                else sc.skip_value();
                                            }
                                            if (!kc.empty()) {
                                                uint32_t c8 = parse_hex_color(kc.data(), kc.size(), 0xFFFFFFFFu);
                                                spc_col_keys.push_back({static_cast<float>(kt),
                                                                        static_cast<float>(c8 & 0xFF) / 255.0f,
                                                                        static_cast<float>((c8 >> 8) & 0xFF) / 255.0f,
                                                                        static_cast<float>((c8 >> 16) & 0xFF) / 255.0f});
                                            }
                                        }
                                    } else sc.skip_value();
                                }
                                if (spc_alpha_keys.size() > 1) std::stable_sort(spc_alpha_keys.begin(), spc_alpha_keys.end(), [](const ParticleAlphaKey& a, const ParticleAlphaKey& b) { return a.t < b.t; });
                                if (spc_col_keys.size() > 1) std::stable_sort(spc_col_keys.begin(), spc_col_keys.end(), [](const ParticleColorKey& a, const ParticleColorKey& b) { return a.t < b.t; });
                            } else sc.skip_value();
                        }
                        else if (key == "sizeOverLifetime") {
                            double a = 100.0, b = 100.0;
                            if (read_fpair(a, b)) { spc_sol = 1; spc_sol0 = a; spc_sol1 = b; }
                        }
                        else if (key == "velocity") { if (read_vrange()) spc_vel = 1; }
                        else if (key == "shapeRadius") { spc_rad = 1; spc_rad_v = sc.read_number(); }
                        else if (key == "simulationSpeed") { spc_sim = 1; spc_sim_v = sc.read_number(); }
                        else if (key == "arc") { spc_arc = 1; spc_arc_v = sc.read_number(); }
                        else if (key == "shapeType") {
                            if (sc.peek() == '"') { sc.read_string(val_str); spc_shape = 1; spc_shape_v = (val_str == "Rectangle") ? 1 : 0; }
                            else sc.skip_value();
                        }
                        else if (key == "rotationOverTime") {
                            double a = 0.0, b = 0.0;
                            if (read_fpair(a, b)) { spc_rotot = 1; spc_rotot_v = 0.5 * (a + b); spc_rotot_lo = a; spc_rotot_hi = b; }
                        }
                        else if (key == "lockRotation") { spc_lrot = 1; spc_lrot_v = sc.read_bool() ? 1 : 0; }
                        else if (key == "lockScale") { spc_lscale = 1; spc_lscale_v = sc.read_bool() ? 1 : 0; }
                        else if (key == "visible") { d_vis = sc.read_bool() ? 1 : 0; md_mask |= (1u << 0); }
                        else if (key == "pivotOffset") {
                            double vx = 0.0, vy = 0.0; uint8_t hx = 0, hy = 0;
                            sc.read_nullable_vec2(vx, vy, hx, hy);
                            mpiv_x = vx; mpiv_y = vy;
                            if (hx) md_mask |= (1u << 18);
                            if (hy) md_mask |= (1u << 19);
                        }
                        else if (key == "cropPivotOffset") {
                            double vx = 0.0, vy = 0.0; uint8_t hx = 0, hy = 0;
                            sc.read_nullable_vec2(vx, vy, hx, hy);
                            if (hx) { mcrop_x = vx; md_mask |= (1u << 22); }
                            if (hy) { mcrop_y = vy; md_mask |= (1u << 23); }
                        }
                        else if (key == "originalSize") {
                            double vx = 0.0, vy = 0.0; uint8_t hx = 0, hy = 0;
                            sc.read_nullable_vec2(vx, vy, hx, hy);
                            if (hx || hy) {
                                morig_w = vx;
                                morig_h = vy;
                                md_mask |= (1u << 24);
                            }
                        }
                        // 原版 scrDecoration.cs / ffxMoveDecorationsPlus.cs：显式写空串也是“设图”事件，
                        // SetSprite(null) 清掉当前 sprite；是否发生由 bit13 表达，image_id=-1 表示清空。
                        else if (key == "decorationImage") { sc.read_string(deco_img); md_mask |= (1u << 13); }
                        else if (key == "depth") { d_depth = static_cast<int32_t>(sc.read_int()); md_mask |= (1u << 8); }
                        else if (key == "maskingType") {
                            if (sc.peek() == '"') {
                                sc.read_string(val_str);
                                if (val_str == "Mask") md_mask_type = 1;
                                else if (val_str == "VisibleInsideMask") md_mask_type = 2;
                                else if (val_str == "VisibleOutsideMask") md_mask_type = 3;
                                else md_mask_type = 0;
                                md_mask |= (1u << 14);
                            } else sc.skip_value();
                        }
                        else if (key == "useMaskingDepth") { md_use_mdepth = sc.read_bool() ? 1 : 0; md_mask |= (1u << 15); }
                        else if (key == "maskingFrontDepth") { md_mfront = static_cast<int32_t>(sc.read_int()); md_mask |= (1u << 16); }
                        else if (key == "maskingBackDepth") { md_mback = static_cast<int32_t>(sc.read_int()); md_mask |= (1u << 17); }
                        else if (key == "maskingTarget") {
                            sc.read_string(md_mask_target);
                            if (md_mask_target.empty() || md_mask_target == "null") md_mask_target = "NO TAG";
                            md_mask |= (1u << 21);
                        }
                        else if (key == "imageSmoothing") {
                            const uint8_t sm = sc.read_bool() ? 1 : 0;
                            bg_smooth = sm;
                            md_smoothing = sm;
                            md_mask |= (1u << 25);
                        }
                        else if (key == "repeatType") { sc.read_string(val_str); rep_is_floor = (val_str == "Floor") ? 1 : 0; }
                        else if (key == "repetitions") rep_cnt = static_cast<int32_t>(sc.read_int());
                        else if (key == "floorCount") rep_fcount = static_cast<int32_t>(sc.read_int());
                        else if (key == "interval") rep_interval = sc.read_number();
                        else if (key == "executeOnCurrentFloor") rep_exec = sc.read_bool() ? 1 : 0;
                        else if (key == "parallax") {
                            uint8_t hx = 0, hy = 0;
                            sc.read_nullable_vec2(par_x, par_y, hx, hy);
                            if (hx) md_mask |= (1u << 9);
                            if (hy) md_mask |= (1u << 10);
                        }
                        else if (key == "parallaxOffset") {
                            uint8_t hx = 0, hy = 0;
                            sc.read_nullable_vec2(par_ox, par_oy, hx, hy);
                            if (hx) md_mask |= (1u << 11);
                            if (hy) md_mask |= (1u << 12);
                        }
                        else if (key == "speedType") { sc.read_string(val_str); is_mult = (val_str == "Multiplier") ? 1 : 0; has_speed_type = 1; }
                        else if (key == "beatsPerMinute") {
                            if (sc.peek() == 'n') sc.skip_value();
                            else { bpm_val = sc.read_number(); has_bpm_val = 1; }
                        }
                        else if (key == "bpmMultiplier") {
                            if (sc.peek() == 'n') sc.skip_value();
                            else { mult_val = sc.read_number(); has_mult = 1; }
                        }
                        else if (key == "safetyTiles") ap_safety = sc.read_bool() ? 1 : 0;
                        else if (key == "showStatusText") ap_show_status = sc.read_bool() ? 1 : 0;
                        else if (key == "planets") { sc.read_string(val_str); pl_val = (val_str == "ThreePlanets") ? 3 : 2; }
                        else if (key == "duration") { dur_val = sc.read_number(); has_dur = true; }
                        // 6.648：Pause 的另两个字段（scnGame.cs:1149-1159）。angleCorrectionDir 原版是
                        //   TryGet<float>，但谱面里"Backward/Forward/None"与 -1/0/1 两种写法都有，都收。
                        else if (key == "countdownTicks") { pcd_ticks = static_cast<int32_t>(sc.read_number()); has_pcd_ticks = 1; }
                        else if (key == "size") { sc.read_nullable_vec2(fr_sz_x, fr_sz_y, fr_has_sz_x, fr_has_sz_y); }
                        else if (key == "outTime") { fr_out_time = sc.read_number(); }
                        else if (key == "outEase") { sc.read_string(val_str); fr_out_ease = parse_ease(val_str); }
                        else if (key == "outCam") { fr_out_cam = sc.read_bool() ? 1 : 0; }
                        else if (key == "shape") { sc.read_string(val_str); }
                        else if (key == "angleCorrectionDir") {
                            if (sc.peek() == '"') {
                                sc.read_string(val_str);
                                pcorr = (val_str == "Forward") ? 1 : (val_str == "Backward" ? -1 : 0);
                            } else {
                                pcorr = static_cast<int8_t>(sc.read_number());
                            }
                        }
                        else if (key == "distanceMultiplier") dm_val = sc.read_number();
                        // 6.697：FreeRoam 的命中音（scnGame.cs:1172-1173 TryGetAndSet<HitSound>）。原版
                        //   自由漫游格子里"在拍上/拍到"的格子发什么音；谱面里写的是枚举名。
                        else if (key == "hitsoundOnBeats" || key == "hitsoundOffBeats") {
                            int8_t id = -1;
                            if (sc.peek() == '"') {
                                sc.read_string(val_str);
                                id = static_cast<int8_t>(hit_sound_index(val_str));
                            } else {
                                sc.skip_value();
                            }
                            if (key == "hitsoundOnBeats") fr_snd_on = id;
                            else fr_snd_off = id;
                        }
                        else if (key == "angleOffset") ao_val = sc.read_number();
                        else if (key == "positionOffset" || key == "position") {
                            sc.read_nullable_vec2(px, py, phas_x, phas_y);
                            cam_x = px; cam_y = py;
                            has_pos = (phas_x ? 1 : 0) | (phas_y ? 2 : 0) | ((key == "position") ? 4 : 0);
                            if (phas_x) md_mask |= (1u << 1);
                            if (phas_y) md_mask |= (1u << 2);
                        }
                        else if (key == "rotation" || key == "rotationOffset") {
                            if (sc.peek() == 'n') sc.skip_value();
                            else { prot = cam_rot = sc.read_number(); has_rot = 1; phas_rot = 1; md_mask |= (1u << 3); }
                        }
                        else if (key == "scale") {
                            if (sc.peek() == '[') {
                                sc.read_nullable_vec2(d_sx, d_sy, d_has_sx, d_has_sy);
                                if (d_has_sx) md_mask |= (1u << 4);
                                if (d_has_sy) md_mask |= (1u << 5);
                            } else if (sc.peek() == 'n') {
                                sc.skip_value();
                            } else {
                                pscale = sc.read_number(); phas_scale = 1;
                                d_sx = d_sy = pscale; d_has_sx = d_has_sy = 1;
                                md_mask |= (1u << 4) | (1u << 5);
                            }
                        }
                        else if (key == "opacity") {
                            if (sc.peek() == 'n') sc.skip_value();
                            else { popac = sc.read_number(); phas_opac = 1; md_mask |= (1u << 7); }
                        }
                        else if (key == "justThisTile") pjust = sc.read_bool() ? 1 : 0;
                        else if (key == "editorOnly") pedit = sc.read_bool() ? 1 : 0;
                        else if (key == "stickToFloors") { pstick = sc.read_bool() ? 1 : 0; phas_stick = 1; }
                        else if (key == "gapLength") { mgap_len = std::max(0, static_cast<int32_t>(std::llround(sc.read_number()))); }
                        else if (key == "trackColor") { sc.read_string(val_str); c_col = parse_hex_color(val_str.data(), val_str.size(), c_col); c_has_col = 1;
                                                         so_col = c_col; so_has_col = 1; }
                        else if (key == "trackStyle") { sc.read_string(val_str); c_style = parse_track_style(val_str); c_has_style = 1;
                                                        so_style_str = val_str; so_has_style_str = 1; }
                        else if (key == "floorIconOutlines") { c_outline = sc.read_bool() ? 1 : 0; c_has_outline = 1; }
                        else if (key == "hideTileIcon") { h_icon = sc.read_bool() ? 1 : 0; h_has_icon = 1; }
                        else if (key == "hideJudgment") { h_judge = sc.read_bool() ? 1 : 0; }
                        else if (key == "relativeToPrev") { /* HORB0077：SetPlanetRotation 无此字段，保留吞值为兼容旧谱 */ (void)sc.read_bool(); }
                        else if (key == "easeParts") pr_parts = static_cast<int32_t>(std::llround(sc.read_number()));
                        else if (key == "easePartBehavior") { sc.read_string(val_str); pr_behavior = (val_str == "Repeat") ? 1 : 0; }
                        else if (key == "startTile") sc.read_tile_ref(st_off, st_rel);
                        else if (key == "endTile") sc.read_tile_ref(en_off, en_rel);
                        else if (key == "startColor") { sc.read_string(val_str); fl_scol = parse_hex_color(val_str.data(), val_str.size(), fl_scol); }
                        else if (key == "endColor") { sc.read_string(val_str); fl_ecol = parse_hex_color(val_str.data(), val_str.size(), fl_ecol); }
                        else if (key == "color") {
                            if (sc.peek() == '{') {
                                // SetParticle 的 color 是 Unity MinMaxGradient 对象（不是字符串）
                                uint32_t gc = ev_col;
                                if (read_gradient(gc, spc_alpha)) { ev_col = gc; spc_col = 1; }
                            } else {
                                sc.read_string(val_str); ev_col = parse_hex_color(val_str.data(), val_str.size(), ev_col); md_mask |= (1u << 6);
                            }
                        }
                        else if (key == "bgImage") {
                            sc.read_string(val_str); bg_has_img = val_str.empty() ? 0 : 1;
                            bg_img_name = val_str;
                        }
                        else if (key == "imageColor") {
                            sc.read_string(val_str);
                            bg_img_col = parse_hex_color(val_str.data(), val_str.size(), bg_img_col);
                        }
                        else if (key == "bgDisplayMode") {
                            sc.read_string(val_str);
                            bg_mode = (val_str == "Unscaled") ? 1 : (val_str == "Tiled") ? 2 : 0;
                        }
                        else if (key == "lockRot") bg_lock = sc.read_bool() ? 1 : 0;
                        else if (key == "loopBG") bg_loop = sc.read_bool() ? 1 : 0;
                        else if (key == "scalingRatio") { bg_scaling = static_cast<float>(sc.read_number() / 100.0); bg_has_scaling = true; }
                        else if (key == "unscaledSize") bg_unscaled_size = sc.read_number();
                        else if (key == "startOpacity") fl_sop = sc.read_number();
                        else if (key == "endOpacity") fl_eop = sc.read_number();
                        else if (key == "plane") { sc.read_string(val_str); fl_plane = (val_str == "Background") ? 0 : 1; }
                        else if (key == "targetType") { sc.read_string(val_str); f_target_type = (val_str == "Decoration") ? 1 : 0; }
                        // 6.735：SetFilterAdvanced 的目标装饰 tag 键名在 LevelEditorProperties 里是 `targetTag`
                        //   （ffxSetFilterAdvancedPlus.cs:435 `GetString("targetTag")`；实测 charts\ 里 4411 处 targetTag、0 处 decorationTag），
                        //   旧代码只认 decorationTag ⇒ targetType=Decoration 的高级滤镜全部落到空 tag。
                        else if (key == "targetTag" || key == "decorationTag") sc.read_string(f_deco_tag);
                        else if (key == "strength") sh_str = sc.read_number();
                        else if (key == "intensity") { ev_int = sc.read_number(); has_ev_int = true; }
                        else if (key == "fadeOut") sh_fade = sc.read_bool() ? 1 : 0;
                        else if (key == "enabled") {
                            if (out.settings.version == 7) {
                                ev_active = sc.read_bool() ? 1 : 0;
                            } else {
                                bl_en = sc.read_bool() ? 1 : 0;
                                fps_en = bl_en;   // 同一字段，SetFrameRate 也用它
                                has_fps_en = true;
                            }
                        }
                        else if (key == "disableOthers") f_dis_others = sc.read_bool() ? 1 : 0;
                        else if (key == "filter") {
                            sc.read_string(val_str);
                            f_type = parse_filter_type(val_str);
                            f_tilt_shift_hole = (val_str.find("Tilt_Shift_Hole") != std::string::npos ||
                                                 val_str.find("TiltShiftHole") != std::string::npos) ? 1 :
                                                (val_str.find("Blur_Tilt_Shift_V") != std::string::npos ||
                                                 val_str.find("BlurTiltShift_V") != std::string::npos) ? 3 :
                                                (val_str.find("Blur_Tilt_Shift") != std::string::npos ||
                                                 val_str.find("BlurTiltShift") != std::string::npos) ? 2 : 0;
                            f_vintage = (val_str.find("Vintage") != std::string::npos) ? 1 : 0;
                            f_movie = (val_str.find("Blur_Movie") != std::string::npos) ? 1 : 0;
                            // 6.752：区分 Noise_TV_2（2，贴图 TV_Noise2）与 Noise_TV_3（3，贴图 TV_Noise3）
                            f_tvnoise = (val_str.find("Noise_TV_2") != std::string::npos ||
                                         val_str.find("Noise_TV2") != std::string::npos) ? 2
                                      : ((val_str.find("Noise_TV_3") != std::string::npos ||
                                          val_str.find("Noise_TV3") != std::string::npos) ? 3
                                      : ((val_str.find("Noise_TV") != std::string::npos ||
                                          val_str.find("TV_Noise") != std::string::npos) ? 1 : 0));
                        }
                        else if (key == "filterProperties") {
                            sc.read_string(val_str);
                            fp_raw = val_str;
                            // 形如 "\"filter_Radius\": 200000, \"filter_Factor\": 20000"
                            auto grab = [&](const char* name) -> double {
                                size_t p = val_str.find(name);
                                if (p == std::string::npos) return -1e9;
                                p += std::strlen(name);
                                while (p < val_str.size() && (val_str[p] == ' ' || val_str[p] == '"' || val_str[p] == ':')) ++p;
                                return std::atof(val_str.c_str() + p);
                            };
                            auto grab_signed = [&](const char* name) -> double {
                                size_t p = val_str.find(name);
                                if (p == std::string::npos) return -1e9;
                                p += std::strlen(name);
                                while (p < val_str.size() && (val_str[p] == ' ' || val_str[p] == '"' || val_str[p] == ':')) ++p;
                                return std::atof(val_str.c_str() + p);
                            };
                            // 6.399：精确键匹配 —— filter_Value 是 filter_Value1 / filter_Value2 的前缀，
                            //   grab() 的 find 会误抓到 "filter_Value1" 的数字。这里要求键名整体相等。
                            auto grab_exact = [&](const char* name) -> double {
                                std::string pat = std::string("\"") + name + "\"";
                                size_t p = val_str.find(pat);
                                if (p == std::string::npos) {
                                    size_t q = val_str.find(name);
                                    while (q != std::string::npos) {
                                        size_t r = q + std::strlen(name);
                                        if (r >= val_str.size() || (!std::isdigit(static_cast<unsigned char>(val_str[r])) && val_str[r] != '_')) {
                                            while (r < val_str.size() && (val_str[r] == ' ' || val_str[r] == ':' || val_str[r] == '"')) ++r;
                                            return std::atof(val_str.c_str() + r);
                                        }
                                        q = val_str.find(name, q + 1);
                                    }
                                    return -1e9;
                                }
                                p += pat.size();
                                while (p < val_str.size() && (val_str[p] == ' ' || val_str[p] == ':')) ++p;
                                return std::atof(val_str.c_str() + p);
                            };
                            fp_radius = grab("filter_Radius");
                            if (fp_radius < 0.0) fp_radius = grab("filter_Size");
                            fp_smooth = grab("filter_Smooth");
                            fp_intensity = grab_signed("filter_Intensity");
                            if (fp_intensity < -1e8) fp_intensity = grab_signed("filter_Fuzz");
                            // CameraFilterPack_Blur_Movie 的另外两个字段：Factor(float,%) 与 FastFilter(int)
                            fp_factor = grab("filter_Factor");
                            double fp_fast_d = grab("filter_FastFilter");
                            if (fp_fast_d >= 1.0) fp_fast = static_cast<int32_t>(fp_fast_d);
                            // CameraFilterPack_TV_Chromatical2：字段是 Aberration/Fade/ZoomFade/ZoomSpeed
                            // （见 il_all.txt 22504-22638 的 OnRenderImage：_Value=Aberration、Fade、
                            //  ZoomFade、ZoomSpeed，浮点字段在 ffxSetFilterAdvancedPlus 里统一 /100）
                            cp_aber = grab("filter_Aberration");
                            cp_fade = grab("filter_Fade");
                            cp_zoomfade = grab("filter_ZoomFade");
                            cp_zoomspeed = grab("filter_ZoomSpeed");
                            // 6.376：Color_Switching 只有一个 int 字段 filter_Color（0..5 的 swizzle 模式）
                            fp_color = grab_signed("filter_Color");
                            // 6.378：Colors_RgbClamp 的 8 个上下限（全名互不为前缀，grab_signed 精确即可）
                            fp_r0 = grab_signed("filter_Red_Start");
                            fp_r1 = grab_signed("filter_Red_End");
                            fp_g0 = grab_signed("filter_Green_Start");
                            fp_g1 = grab_signed("filter_Green_End");
                            fp_b0 = grab_signed("filter_Blue_Start");
                            fp_b1 = grab_signed("filter_Blue_End");
                            fp_s0 = grab_signed("filter_RGB_Start");
                            fp_s1 = grab_signed("filter_RGB_End");
                            // 6.379：EXTRA_Rotation（Rot 以度为单位直接进 shader，不 /100；Pos 是 0..100 百分比）
                            fp_rot = grab_signed("filter_Rotation");
                            fp_posx = grab_signed("filter_PositionX");
                            fp_posy = grab_signed("filter_PositionY");
                            // 6.376：EdgeEdge 三通道 Amplifier（组件字段 Red/Green/BlueAmplifier，float %）
                            if (f_type == FilterType::EdgeEdge) {
                                fp_amp_r = grab_signed("filter_RedAmplifier");
                                fp_amp_g = grab_signed("filter_GreenAmplifier");
                                fp_amp_b = grab_signed("filter_BlueAmplifier");
                            }
                            // 6.375：SuperComputer _AlphaHexa（组件字段，float %）
                            if (f_type == FilterType::SuperComputer) {
                                fp_sc_alpha = grab_signed("filter_AlphaHexa");
                            }
                            // 6.374：EarthQuake Speed/X/Y（组件字段 Speed/X/Y，float %；exact 防 filter_X 前缀误抓）
                            if (f_type == FilterType::EarthQuake) {
                                fp_eq_speed = grab_exact("filter_Speed");
                                fp_eq_x = grab_exact("filter_X");
                                fp_eq_y = grab_exact("filter_Y");
                            }
                            // 6.380：Distortion_Dissipation
                            fp_diss = grab_signed("filter_Dissipation");
                            // 6.431：Colors_Adjust_ColorRGB（四个字段名互不为前缀）
                            fp_car_r = grab_signed("filter_Red");
                            fp_car_g = grab_signed("filter_Green");
                            fp_car_b = grab_signed("filter_Blue");
                            fp_car_br = grab_signed("filter_Brightness");
                            // 6.435：真值证明 lerp 因子是 cb0[2].y = _Value = 组件 Alpha（Colors/Green_Mod/Value4 在类里是 private，谱面写不进去）
                            if (f_type == FilterType::ColorsDarkColor) fp_dc_col = grab_signed("filter_Alpha");
                            if (f_type == FilterType::ColorYUV) {
                                fp_yuv_y = grab_signed("filter__Y");
                                fp_yuv_u = grab_signed("filter__U");
                                fp_yuv_v = grab_signed("filter__V");
                            }
                            if (f_type == FilterType::DistortionHeat) fp_heat_dis = grab_signed("filter_Distortion");
                            if (f_type == FilterType::DistortionBigFace) {
                                fp_bf_size = grab_signed("filter__Size");
                                fp_bf_dis = grab_signed("filter_Distortion");
                            }
                            if (f_type == FilterType::FilmColorPerfection) fp_cp_gamma = grab_signed("filter_Gamma");
                            if (f_type == FilterType::DistortionLens) {
                                fp_lens_cx = grab_signed("filter_CenterX");
                                fp_lens_cy = grab_signed("filter_CenterY");
                                fp_lens_dis = grab_signed("filter_Distortion");
                            }
                            if (f_type == FilterType::FXSpot) fp_spot_r = grab_signed("filter_Radius");
                            if (f_type == FilterType::DistortionFlush) fp_flush_value = grab_signed("filter_Value");
                            if (f_type == FilterType::FXDotCircle) fp_dotc_n = grab_signed("filter_Value");
                            if (f_type == FilterType::FlyVision) {
                                fp_fly_dist = grab_signed("filter_Distortion");
                                fp_fly_fade = grab_signed("filter_Fade");
                                fp_fly_zoom = grab_signed("filter_Zoom");
                            }
                            // 6.449：FX_ZebraColor —— _Value 是 public 字段（.ctor 3）；IL 未写 _Distortion
                            if (f_type == FilterType::FXZebraColor) fp_zebra_value = grab_signed("filter_Value");
                            // 6.450/6.451：TV_WideScreenCircle/HV —— filter_Size（.ctor 55）/ filter_Smooth（.ctor 1）
                            if (f_type == FilterType::WideScreenCircle || f_type == FilterType::WideScreenHV) {
                                fp_vig_size = grab_signed("filter_Size");
                                fp_smooth = grab_signed("filter_Smooth");
                            }
                            // 6.452：Vision_Tunnel —— _Value(.ctor .60) / _Value2(.40) / _Value3=Intensity(1)
                            if (f_type == FilterType::VisionTunnel) {
                                fp_tun_val = grab_signed("filter_Value");
                                fp_tun_val2 = grab_signed("filter_Value2");
                                fp_tun_int = grab_signed("filter_Intensity");
                            }
                            if (f_type == FilterType::ColorsHSV) {
                                fp_hsv_h = grab_signed("filter__HueShift");
                                fp_hsv_s = grab_signed("filter__Saturation");
                                fp_hsv_v = grab_signed("filter__ValueBrightness");
                            }
                            // 6.433：Color_RGB 的 filter_ColorRGB 是 "RRGGBB" 十六进制串
                            if (f_type == FilterType::ColorRGBMul) {
                                size_t pc = val_str.find("filter_ColorRGB");
                                if (pc != std::string::npos) {
                                    size_t q = val_str.find('"', val_str.find(':', pc));
                                    if (q != std::string::npos) {
                                        size_t q2 = val_str.find('"', q + 1);
                                        if (q2 != std::string::npos && q2 > q + 1) {
                                            std::string hexs = val_str.substr(q + 1, q2 - q - 1);
                                            if (hexs.size() >= 6)
                                                fp_rgbcol = static_cast<uint32_t>(std::strtoul(hexs.substr(0, 6).c_str(), nullptr, 16));
                                        }
                                    }
                                }
                            }
                            // 6.381：Colors_Adjust_FullColors（12 个字段，名字互不为前缀）
                            fp_rr = grab_signed("filter_Red_R");
                            fp_rg = grab_signed("filter_Red_G");
                            fp_rb = grab_signed("filter_Red_B");
                            fp_gr = grab_signed("filter_Green_R");
                            fp_gg = grab_signed("filter_Green_G");
                            fp_gb = grab_signed("filter_Green_B");
                            fp_br = grab_signed("filter_Blue_R");
                            fp_bg = grab_signed("filter_Blue_G");
                            fp_bb = grab_signed("filter_Blue_B");
                            fp_cr = grab_signed("filter_Red_Constant");
                            fp_cg = grab_signed("filter_Green_Constant");
                            fp_cb = grab_signed("filter_Blue_Constant");
                            // 6.382：Gradients_ElectricGradient（Switch/Fade 不 /100）
                            fp_sw = grab_signed("filter_Switch");
                            fp_fd = grab_signed("filter_Fade");
                            // 6.398：CameraFilterPack_Colors_Brightness 的谱面键是 **filter__Brightness**
                            //   （双下划线：组件字段名 `_Brightness`，前缀 filter_ + 字段名）。
                            //   单下划线版本一起兼容。
                            {
                                double b = grab("filter__Brightness");
                                if (b < 0.0) b = grab("filter_Brightness");
                                if (b >= 0.0) cp_bright = b;
                            }
                            // 6.399：Colors_BleachBypass 只有一个 filter_Value
                            {
                                double bv = grab_exact("filter_Value");
                                if (bv > -1e8) cp_bleach = bv;
                            }
                            // 6.415：Edge_Sigmoid 只有一个 filter_Gain
                            {
                                double gv = grab_exact("filter_Gain");
                                if (gv > -1e8) cp_edge_gain = gv;
                            }
                            // 6.416：TV_Rgb 只有一个 filter_Distortion（cell = 6*Distortion 像素）
                            {
                                double dv = grab_exact("filter_Distortion");
                                if (dv > -1e8) cp_tvrgb_dist = dv;
                            }
                            // 6.420：FX_8bits_gb 只有一个 filter_Brightness（IL：0 → 0.001）
                            {
                                double bv2 = grab_exact("filter_Brightness");
                                if (bv2 > -1e8) cp_gb_bright = bv2;
                            }
                            // 6.421：Drawing_Toon 的 filter_Threshold / filter_DotSize
                            {
                                double tv1 = grab_exact("filter_Threshold");
                                if (tv1 > -1e8) cp_toon_thr = tv1;
                                double tv2 = grab_exact("filter_DotSize");
                                if (tv2 > -1e8) cp_toon_dot = tv2;
                            }
                            // 6.422：Drawing_Comics 的 filter_DotSize
                            {
                                double cv1 = grab_exact("filter_DotSize");
                                if (cv1 > -1e8) cp_comics_dot = cv1;
                            }
                            // 6.426：FX_Scan 的 filter_Size / filter_Speed
                            {
                                double sv1 = grab_exact("filter_Size");
                                if (sv1 > -1e8) cp_scan_size = sv1;
                                double sv2 = grab_exact("filter_Speed");
                                if (sv2 > -1e8) cp_scan_speed = sv2;
                            }
                            // 6.427：Colors_Threshold 的 filter_Threshold
                            {
                                double tv1 = grab_exact("filter_Threshold");
                                if (tv1 > -1e8) cp_cthr = tv1;
                            }
                            // 6.430：Colors_NewPosterize 的 filter_Gamma / filter_Colors / filter_Green_Mod
                            //   6.533：IL 里 Colors 是 **Float=11**（不是 int）⇒ 按浮点读、不取整（keymap_audit §3.2）
                            {
                                double nv1 = grab_exact("filter_Gamma");
                                if (nv1 > -1e8) cp_np_gamma = nv1;
                                double nv2 = grab_exact("filter_Colors");
                                if (nv2 > -1e8) cp_np_colors = nv2;
                                double nv3 = grab_exact("filter_Green_Mod");
                                if (nv3 > -1e8) cp_np_green = nv3;
                            }
                            // 6.425：FX_Grid 的 filter_Distortion
                            {
                                double gv1 = grab_exact("filter_Distortion");
                                if (gv1 > -1e8) cp_fxgrid_s = gv1;
                            }
                            // 6.423：Drawing_Lines 的 filter_Number / filter_Random
                            //   6.533：IL 里 Number 是 **Float=1**（不是 int）⇒ 按浮点读（keymap_audit §3.2）
                            {
                                double lv1 = grab_exact("filter_Number");
                                if (lv1 > -1e8) cp_lines_s = lv1;
                                double lv2 = grab_exact("filter_Random");
                                if (lv2 > -1e8) cp_lines_p = lv2;
                            }
                            {
                                double mx = grab("filter_MovX");
                                double my = grab("filter_MovY");
                                if (mx >= 0.0) cp_movx = mx / 100.0;
                                if (my >= 0.0) cp_movy = my / 100.0;
                            }
                            // CameraFilterPack_Colors_HUE_Rotate：唯一参数是 Speed（% 原始值），
                            // shader 里角度 = _TimeX * _Speed（hue_1.asm）。复用到 cp_zoomspeed 承载。
                            if (f_type == FilterType::HueRotate && cp_zoomspeed < 0.0)
                                cp_zoomspeed = grab("filter_Speed");
                            // Noise_TV_3：filter_Fade 是 filter_Fade_Additive / _Fade_Distortion 的前缀，
                            // 这里要求名字后面不能紧跟 '_'，否则会抓成 Additive 那一项
                            auto grab2 = [&](const char* name) -> double {
                                const size_t nl = std::strlen(name);
                                size_t p = val_str.find(name);
                                while (p != std::string::npos) {
                                    const size_t q = p + nl;
                                    if (q >= val_str.size() || val_str[q] != '_') break;
                                    p = val_str.find(name, q);
                                }
                                // 2026-12-17：未找到返回 -9999（哨兵），不能用 -1 —— Fade 合法值含 -100，
                                //   而 vfx 侧用 (> -9000) 判「props 里有这一项」。返回 -1 会让「无 props」的
                                //   Noise_TV_3 被当成 Fade=-1% ⇒ 整屏雪花（单滤镜谱实测 MAE 99）。
                                if (p == std::string::npos) return -9999.0;
                                size_t q = p + nl;
                                while (q < val_str.size() && (val_str[q] == ' ' || val_str[q] == '"' || val_str[q] == ':')) ++q;
                                return std::atof(val_str.c_str() + q);
                            };
                            tv_fade = grab2("filter_Fade");
                            tv_add = grab2("filter_Fade_Additive");
                            tv_dist = grab2("filter_Fade_Distortion");
                            // 6.411：Distortion_Flag 的 filter_Distortion（%）
                            if (f_type == FilterType::DistortionFlag) {
                                double d0 = grab2("filter_Distortion");
                                if (d0 > -9000.0) cp_fade = d0;
                            }
                            // 6.410：TV_VHS 的四个 % 字段（Cryptage/Parasite/Calibrage/WhiteParasite）
                            if (f_type == FilterType::TVVhs) {
                                double v1 = grab2("filter_Cryptage");
                                double v2 = grab2("filter_Parasite");
                                double v3 = grab2("filter_Calibrage");
                                double v4 = grab2("filter_WhiteParasite");
                                if (v1 > -1e8) cp_fade = v1;       // Cryptage
                                if (v2 > -1e8) cp_aber = v2;       // Parasite
                                if (v3 > -1e8) cp_zoomfade = v3;   // Calibrage
                                if (v4 > -1e8) cp_zoomspeed = v4;  // WhiteParasite
                            }
                            // 6.413：TV_Noise 的 filter_Fade（%）
                            if (f_type == FilterType::TVNoise) {
                                double f1 = grab2("filter_Fade");
                                if (f1 > -9000.0) cp_fade = f1;
                            }
                            if (f_type == FilterType::HexagonBlack) {
                                double v = grab2("filter_Value");
                                if (v > -9000.0) cp_fade = v;
                            }
                            if (f_type == FilterType::Fisheye) {
                                double d = grab2("filter_Distortion");
                                if (d > -9000.0) cp_fade = d;
                            }
                            if (f_type == FilterType::Neon) {
                                double w = grab2("filter_EdgeWeight");
                                if (w > -9000.0) cp_fade = w;
                            }
                            if (f_type == FilterType::LED) {
                                double sz = grab2("filter_Size");
                                if (sz > -9000.0) cp_fade = sz;
                                double fd = grab2("filter_Fade");
                                if (fd > -9000.0) cp_zoomfade = fd;
                            }
                            if (f_type == FilterType::BlurFocus) {
                                double sz = grab2("filter__Size");
                                if (sz > -9000.0) cp_fade = sz;
                            }
                            if (f_type == FilterType::BlurGaussian) {
                                double sz = grab2("filter_Size");
                                if (sz > -9000.0) cp_fade = sz;
                            }
                            if (f_type == FilterType::Aberration) {
                                double off = grab2("filter_Offset");
                                if (off > -9000.0) cp_fade = off;
                            }
                            if (f_type == FilterType::Posterize) {
                                double p = grab2("filter_Posterize");
                                if (p > -9000.0) cp_fade = p;
                            }
                            // 6.412：Distortion_Dream2 的 filter_Distortion / filter_Speed（%，运行时 /100；组件 ctor D=6←600、Speed=5←500）
                            if (f_type == FilterType::DistortionDream2) {
                                double d2 = grab2("filter_Distortion");
                                if (d2 > -9000.0) cp_fade = d2;
                                double s2 = grab2("filter_Speed");
                                if (s2 > -9000.0) cp_zoomfade = s2;
                            }
                            // 6.409：Distortion_Dream 的 filter_Distortion（%，组件 .ctor 默认 1.0）
                            if (f_type == FilterType::DistortionDream) {
                                double d = grab2("filter_Distortion");
                                if (d > -1e8) cp_fade = d;
                            }
                            if (f_type == FilterType::Rain) {
                                double ri = grab2("filter_Intensity");
                                if (ri > -9000.0) fp_factor = ri;
                            }
                            if (f_type == FilterType::PlanetMars) {
                                if (f_type != FilterType::LED) {
                                double fv = grab2("filter_Fade");
                                if (fv > -9000.0) cp_fade = fv;
                            }
                                tv_dist = grab2("filter_Distortion");
                            }
                            if (f_type == FilterType::BrightContrastSat) {
                                double b = grab("filter_Brightness");
                                double s = grab("filter_Saturation");
                                double c = grab("filter_Contrast");
                                // 2026-12-17：原版无 props 的 BCS 帧整屏 0.5 灰 ⇒ bcs_1.asm 的 C 缺省为 0；
                                //   传 -9999 哨兵让 vfx 走 B=S=C=0 的缺省（之前 200/150/150 是猜的）
                                cp_aber = (b >= 0.0) ? b : -9999.0;
                                cp_fade = (s >= 0.0) ? s : -9999.0;
                                cp_zoomfade = (c >= 0.0) ? c : -9999.0;
                            }
                            if (f_type == FilterType::Waves) {
                                fp_wave_int = grab2("filter_WaveIntensity");
                            }
                            if (f_type == FilterType::Pixelate) {
                                // 6.533：IL 里 `_Pixelisation` 是 **Float=8**（不是 int）⇒ 按浮点读（keymap_audit §3.2）
                                fp_pix = grab2("filter__Pixelisation");
                            }
                            if (f_type == FilterType::Glitch) {
                                // 6.533：FX_Glitch1 的 IL 字段是 `Glitch`（无前导下划线）⇒ 事件键 `filter_Glitch`。
                                //   旧代码主读 `filter__Glitch`（双下划线）永远命中失败，只剩 `filter_Distortion` 兜底。
                                //   真值：ctor_il_dump.txt TYPE `CameraFilterPack_FX_Glitch1`：`Glitch Float = 1`。
                                //   保留旧键作历史谱兼容回退（原版字段不会产生这些键）。
                                double g3 = grab2("filter_Glitch");
                                if (g3 < -9000.0) g3 = grab2("filter__Glitch");
                                if (g3 < -9000.0) g3 = grab2("filter_Distortion");
                                if (g3 > -9000.0) fp_glitch_adv = g3;
                            }
                            if (f_type == FilterType::VHS && f_vintage) {
                                double vd = grab2("filter_Distortion");
                                if (vd > -9000.0) ev_int = vd;
                                // 6.533：原来是 cp_zoomfade = −100 当哨兵，现在只置标志位
                                cp_vintage = 1;
                            }
                            if (f_type == FilterType::BlurHole && f_tilt_shift_hole == 1) {
                                double amt = grab2("filter_Amount");
                                double ff = grab2("filter_FastFilter");
                                double sm = grab2("filter_Smooth");
                                double sz = grab2("filter_Size");
                                double px_v = grab2("filter_PositionX");
                                double py_v = grab2("filter_PositionY");
                                if (amt < -9000.0) amt = 300.0;
                                if (ff < -9000.0) ff = 8.0;
                                if (sm < -9000.0) sm = 50.0;
                                if (sz < -9000.0) sz = 20.0;
                                if (px_v < -9000.0) px_v = 50.0;
                                if (py_v < -9000.0) py_v = 50.0;
                                fp_radius = amt * std::max(1.0, std::floor(ff + 0.5));
                                fp_fast = static_cast<int32_t>(std::max(1.0, std::floor(ff + 0.5)));
                                fp_factor = sz;
                                cp_aber = sm;
                                cp_movx = px_v / 100.0;
                                cp_movy = py_v / 100.0;
                                cp_fade = 100.0;
                                cp_hole = 1;   // 6.533：原 cp_zoomfade = −100 哨兵，改为显式标志
                            } else if (f_type == FilterType::BlurHole && (f_tilt_shift_hole == 2 || f_tilt_shift_hole == 3)) {
                                double amt = grab2("filter_Amount");
                                double ff = grab2("filter_FastFilter");
                                double sm = grab2("filter_Smooth");
                                double sz = grab2("filter_Size");
                                double pos_v = grab2("filter_Position");
                                if (amt < -9000.0) amt = 300.0;
                                if (ff < -9000.0) ff = 8.0;
                                if (sm < -9000.0) sm = 50.0;
                                if (sz < -9000.0) sz = 50.0;
                                if (pos_v < -9000.0) pos_v = 50.0;
                                fp_radius = amt * std::max(1.0, std::floor(ff + 0.5));
                                fp_fast = static_cast<int32_t>(std::max(1.0, std::floor(ff + 0.5)));
                                fp_factor = sz;
                                cp_aber = sm;
                                cp_movx = pos_v / 100.0;
                                cp_movy = pos_v / 100.0;
                                cp_fade = 100.0;
                                cp_hole = f_tilt_shift_hole;
                            } else if (f_type == FilterType::BlurHole) {
                                auto grab_exact = [&](const char* name) -> double {
                                    const size_t nl = std::strlen(name);
                                    size_t p = val_str.find(name);
                                    while (p != std::string::npos) {
                                        const size_t q = p + nl;
                                        if (q >= val_str.size() || (val_str[q] != '_' && !std::isalnum(static_cast<unsigned char>(val_str[q])))) break;
                                        p = val_str.find(name, q);
                                    }
                                    if (p == std::string::npos) return -1.0;
                                    size_t q = p + nl;
                                    while (q < val_str.size() && (val_str[q] == ' ' || val_str[q] == '"' || val_str[q] == ':')) ++q;
                                    return std::atof(val_str.c_str() + q);
                                };
                                double sz = grab_exact("filter_Size");
                                double rad = grab_exact("filter__Radius");
                                double spot = grab_exact("filter__SpotSize");
                                double cx = grab_exact("filter__CenterX");
                                double cy = grab_exact("filter__CenterY");
                                double ab = grab_exact("filter__AlphaBlur");
                                double abi = grab_exact("filter__AlphaBlurInside");
                                fp_radius = (sz >= 0.0) ? sz : 1000.0;
                                fp_factor = (rad >= 0.0) ? rad : 25.0;
                                cp_aber = (spot >= 0.0) ? spot : 100.0;
                                cp_movx = (cx >= 0.0) ? (cx / 100.0) : -1.0;   // 6.535：缺省交给 vfx ap()
                                cp_movy = (cy >= 0.0) ? (cy / 100.0) : -1.0;
                                cp_fade = (ab < -9000.0) ? -9999.0 : ab;   // 无 props 零效果
                                cp_zoomfade = (abi >= 0.0) ? abi : 0.0;
                            }
                            if (f_type == FilterType::OldMovie2) {
                                double fps = grab("filter_FramePerSecond");
                                double con = grab("filter_Contrast");
                                double brn = grab("filter_Burn");
                                double sc  = grab("filter_SceneCut");
                                double fd  = grab2("filter_Fade");
                                fp_radius = (fps >= 0.0) ? fps : 1500.0;
                                fp_factor = (con >= 0.0) ? con : 100.0;
                                cp_aber   = (brn >= 0.0) ? brn : 0.0;
                                cp_zoomfade = (sc >= 0.0) ? sc : 100.0;
                                cp_fade   = (fd < -9000.0) ? -9999.0 : fd;   // 无 props 时原版零效果（43871 B 帧 == 无滤镜基线）
                            }
                            if (f_type == FilterType::GradTherma || f_type == FilterType::GradNeon
                                || f_type == FilterType::GradAnsi || f_type == FilterType::GradDesert
                                || f_type == FilterType::GradFire || f_type == FilterType::GradHue
                                || f_type == FilterType::GradStripe || f_type == FilterType::GradTech) {
                                double sw = grab("filter_Switch");
                                double fd = grab2("filter_Fade");
                                cp_aber = (sw >= 0.0) ? sw : 100.0;
                                cp_fade = (fd < -9000.0) ? -9999.0 : fd;   // 同上
                            }
                            cp_noise = grab("filter_Noise");
                            // 6.403：Blur_Dithering2x2 —— Level（int）与 Distance（Vector2 数组）。
                            //   组件 IL：SetFloat("_Level", (float)Level)、SetVector("_Distance", (Vector4)Distance)；
                            //   .ctor：Level = 4、Distance = (30, 0)。
                            // 6.405：TV_Artefact —— filter_Fade/Colorisation/Parasite/Noise（均为 %）
                            //   组件 IL：SetFloat("_Colorisation"/"_Parasite"/"_Noise"/"Fade")，.ctor 四个参数缺省 1.0。
                            // 6.406：TV_Chromatical —— filter_Fade / filter_Intensity / filter_Speed（%）
                            //   IL：OnRenderImage 里 TimeX += dt*2、>100 归 0，再 SetFloat("_TimeX"/"Fade"/
                            //   "Intensity"/"Speed")。三个属性不在 m_PropInfo 里但实测生效（Fade=0 帧 ==
                            //   43871 B 无滤镜基线）。槽位复用：cp_fade=Fade、tv_fade=Intensity、tv_add=Speed。
                            // 6.407：TV_Distorted —— filter_Distortion（%）/ filter_RGB（直接值，.ctor 0.002）
                            // 6.408：FX_Glitch2 —— filter_Glitch（%，.ctor 1）
                            if (f_type == FilterType::FXGlitch2) {
                                double cg = grab("filter_Glitch");
                                if (cg > -1e8) cp_fade = cg;
                            }
                            if (f_type == FilterType::TVDistorted) {
                                double cd = grab("filter_Distortion");
                                double cr = grab("filter_RGB");
                                if (cd > -1e8) cp_fade = cd;
                                if (cr > -1e8) tv_fade = cr;
                            }
                            if (f_type == FilterType::TVChromatical) {
                                double cf = grab("filter_Fade");
                                double ci = grab("filter_Intensity");
                                double cs = grab("filter_Speed");
                                if (cf > -1e8) cp_fade = cf;
                                if (ci > -1e8) tv_fade = ci;
                                if (cs > -1e8) tv_add  = cs;
                            }
                            if (f_type == FilterType::TVArtefact) {
                                double fdv = grab("filter_Fade");
                                if (fdv > -1e8) cp_fade = fdv;
                                av_c = grab("filter_Colorisation");
                                av_p = grab("filter_Parasite");
                                av_n = grab("filter_Noise");
                            }
                            if (f_type == FilterType::BlurDither2x2 || f_type == FilterType::BlurNoise) {
                                double lv = grab("filter_Level");
                                if (lv >= 0.0) fp_smooth = lv;              // 复用：Level（→ FilterEvent.cp_smooth）
                                double dx = -1e9, dy = -1e9;
                                {
                                    size_t pp = val_str.find("filter_Distance");
                                    if (pp != std::string::npos) {
                                        size_t lb = val_str.find('[', pp);
                                        size_t rb = val_str.find(']', pp);
                                        if (lb != std::string::npos && rb != std::string::npos && rb > lb) {
                                            std::string inner = val_str.substr(lb + 1, rb - lb - 1);
                                            char* endp = nullptr;
                                            const char* c0 = inner.c_str();
                                            double v0 = std::strtod(c0, &endp);
                                            if (endp && endp != c0) {
                                                dx = v0;
                                                if (*endp != '\0') {
                                                    double v1 = std::strtod(endp + 1, &endp);
                                                    dy = v1;
                                                }
                                            }
                                        }
                                    }
                                }
                                if (dx > -1e8) fp_radius = dx;              // 复用：Distance.x（→ cp_radius，像素）
                                if (dy > -1e8) fp_factor = dy;              // 复用：Distance.y（→ cp_factor，像素）
                            }
                            if (f_type == FilterType::Rain) {
                                double rf = grab_signed("filter_Fade");
                                if (rf > -1e8) cp_fade = rf;
                                double ri = grab_signed("filter_Intensity");
                                if (ri > -1e8) { ev_int = ri; has_ev_int = true; }
                                double rd = grab_signed("filter_DirectionX");
                                if (rd > -1e8) fp_smooth = rd;
                                double rs = grab_signed("filter_Size");
                                if (rs > -1e8) fp_radius = rs;
                                double rsp = grab_signed("filter_Speed");
                                if (rsp > -1e8) fp_factor = rsp;
                            }
                            // Glow 家族（HORB0038）：Amount 是像素量（不 /100），其余是 %
                            if (f_type == FilterType::Glow || f_type == FilterType::GlowColor) {
                                gp_amount = grab("filter_Amount");
                                gp_thr    = grab("filter_Threshold");
                                gp_prec   = grab("filter_Precision");
                                gp_int    = grab("filter_Intensity");
                                size_t pc = val_str.find("filter_GlowColor");
                                if (pc != std::string::npos) {
                                    size_t q = val_str.find('"', val_str.find(':', pc));
                                    if (q != std::string::npos) {
                                        size_t q2 = val_str.find('"', q + 1);
                                        if (q2 != std::string::npos && q2 > q + 1) {
                                            std::string hexs = val_str.substr(q + 1, q2 - q - 1);
                                            if (hexs.size() >= 6)
                                                gp_rgb = static_cast<uint32_t>(std::strtoul(hexs.substr(0, 6).c_str(), nullptr, 16));
                                        }
                                    }
                                }
                            }
                        }
                        else if (key == "tile") {
                            uint8_t hx = 0, hy = 0;
                            double tx = 1.0, ty = 1.0;
                            sc.read_nullable_vec2(tx, ty, hx, hy);
                            if (hx) st_x = tx;
                            if (hy) st_y = ty;
                        }
                        else if (key == "threshold") bl_thresh = sc.read_number();
                        else if (key == "trackAnimation") { an_ap = read_anim_type(sc, val_str); an_has_ap = 1; }
                        else if (key == "trackDisappearAnimation") { an_dp = read_anim_type(sc, val_str); an_has_dp = 1; }
                        else if (key == "beatsAhead") an_ba = sc.read_number();
                        else if (key == "beatsBehind") an_bb = sc.read_number();
                        else if (key == "secondaryTrackColor") { sc.read_string(val_str); cs_c2 = parse_hex_color(val_str.data(), val_str.size(), cs_c2); cs_has_c2 = 1;
                                                                  so_col2 = cs_c2; so_has_col2 = 1; }
                        else if (key == "trackColorType") { sc.read_string(val_str); cs_type = parse_track_color_type(val_str); cs_has_type = 1;
                                                            so_coltype_str = val_str; so_has_coltype_str = 1; }
                        else if (key == "trackColorPulse") { sc.read_string(val_str); cs_pulse = (val_str == "Forward") ? 1 : (val_str == "Backward" ? 2 : 0); cs_has_pulse = 1; }
                        else if (key == "trackPulseLength") { cs_plen = sc.read_number(); cs_has_plen = 1; }
                        else if (key == "trackColorAnimDuration") { cs_dur = sc.read_number() / ho::time::pitch_mul(out.settings.song_pitch); cs_has_dur = 1;
                                                                    so_anim = cs_dur; so_has_anim = 1; }
                        // 原版 scnGame L420-440：trackTexture 是相对谱面目录的贴图路径，
                        // 空串 = 恢复默认砖面；trackTextureScale 只在有自定义贴图时生效。
                        else if (key == "trackTexture") { sc.read_string(cs_tex); cs_has_tex = 1; }
                        else if (key == "trackTextureScale") { cs_txs = sc.read_number(); cs_has_txs = 1; }
                        else if (key == "trackGlowIntensity") { cs_glow = sc.read_number(); cs_has_glow = 1; }
                        else if (key == "disabled") {
                            // 原版事件的 disabled 表：字段虽然写在 JSON 里，但标记为禁用就不该生效
                            if (sc.next() == '{') {
                                while (true) {
                                    sc.skip_ws();
                                    const int dch = sc.peek();
                                    if (dch < 0 || dch == '}') { sc.next(); break; }
                                    if (dch != '"') { sc.next(); continue; }
                                    sc.read_string(val_str);
                                    sc.skip_ws_only();
                                    if (sc.peek() == ':') sc.next();
                                    sc.skip_ws_only();
                                    if (sc.read_bool()) {
                                        if (val_str == "trackAnimation") dis_ap = 1;
                                        else if (val_str == "trackDisappearAnimation") dis_dp = 1;
                                        else if (val_str == "trackTexture") dis_tex = 1;
                                        else if (val_str == "trackTextureScale") dis_txs = 1;
                                        else if (val_str == "trackGlowIntensity") dis_glow = 1;
                                        else if (val_str == "relativeTo") cam_dis_rel = 1;
                                        else if (val_str == "position") cam_dis_pos = 1;
                                        else if (val_str == "rotation") cam_dis_rot = 1;
                                        else if (val_str == "zoom") cam_dis_zoom = 1;
                                        else if (val_str == "positionOffset") dis_pos = 1;
                                        else if (val_str == "rotationOffset") dis_rot = 1;
                                        else if (val_str == "scale") dis_scale = 1;
                                        else if (val_str == "opacity") dis_opac = 1;
                                        else if (val_str == "stickToFloors") dis_stick = 1;
                                        else if (val_str == "trackColor") dis_col = 1;
                                        else if (val_str == "secondaryTrackColor") dis_col2 = 1;
                                        else if (val_str == "trackColorType") dis_ctype = 1;
                                        else if (val_str == "trackColorPulse") dis_cpulse = 1;
                                        else if (val_str == "trackPulseLength") dis_plen = 1;
                                        else if (val_str == "trackColorAnimDuration") dis_adur = 1;
                                        else if (val_str == "trackStyle") dis_style = 1;
                                        else if (val_str == "floorIconOutlines") dis_outline = 1;
                                    }
                                }
                            } else {
                                sc.skip_value();
                            }
                        }
                        else if (key == "targetPlanet") {
                            sc.read_string(val_str);
                            if (val_str == "FirePlanet") sp_target = 1;
                            else if (val_str == "IcePlanet") sp_target = 2;
                            else if (val_str == "GreenPlanet") sp_target = 3;
                            else sp_target = 0;   // "All" / "Both" (LevelEvent.cs:514-517)
                        }
                        else if (key == "relativeTo") {
                            if (sc.peek() == '"') {
                                sc.read_string(val_str);
                                cam_rel = parse_rel_to(val_str);
                                mrel = (val_str == "Tile") ? 0 : (val_str == "Camera") ? 1
                                     : (val_str == "Global") ? 2 : (val_str == "RedPlanet") ? 3
                                     : (val_str == "BluePlanet") ? 4 : (val_str == "GreenPlanet") ? 7
                                     : (val_str == "LastPosition") ? 6 : 5;
                                md_mask |= (1u << 20);
                            } else if (sc.peek() == '[') {
                                // 6.720：PositionTrack.relativeTo = [offset, "ThisTile"|"Start"|"End"]
                                sc.read_tile_ref(pt_rel_off, pt_rel_mode);
                                pt_has_rel = 1;
                            } else {
                                sc.skip_value();
                            }
                        }
                        else if (key == "zoom") {
                            if (sc.peek() == 'n') sc.skip_value();
                            else { cam_zoom = sc.read_number(); has_zoom = 1; }
                        }
                        else if (key == "ease") { sc.read_string(val_str); cam_ease = parse_ease(val_str); }
                        else if (key == "minVfxOnly") cam_min_vfx = sc.read_bool() ? 1 : 0;
                        // ---- 2.9 新事件字段 ----
                        else if (key == "scroll") {
                            sc.read_nullable_vec2(sc_x, sc_y, sc_has_x, sc_has_y);
                        }
                        else if (key == "taps") { tap_cnt = static_cast<int32_t>(sc.read_int()); }
                        else if (key == "tileOffset") { chk_off = static_cast<int32_t>(sc.read_int()); }
                        else if (key == "hitsound") {
                            if (sc.peek() == '"') sc.read_string(snd_hitsound);
                            else { snd_hitsound = std::to_string(sc.read_int()); }
                        }
                        else if (key == "hitsoundVolume") { snd_vol = sc.read_number(); }
                        // SRC: ffxSetHitsound.cs:22 `gameSound = (GameSound)evnt["gameSound"]`（Hitsound / Midspin）
                        else if (key == "gameSound") { if (sc.peek() == '"') { sc.read_string(val_str); snd_game_sound = (val_str == "Midspin") ? 1 : 0; } else sc.skip_value(); }
                        else if (key == "holdStartSound") sc.read_string(hold_start);
                        else if (key == "holdLoopSound") sc.read_string(hold_loop);
                        else if (key == "holdEndSound") sc.read_string(hold_end);
                        else if (key == "holdMidSound") sc.read_string(hold_mid);
                        else if (key == "holdMidSoundType") sc.read_string(hold_mid_type);
                        else if (key == "holdMidSoundDelay") hold_mid_delay = sc.read_number();
                        else if (key == "holdMidSoundTimingRelativeTo") sc.read_string(hold_mid_rel);
                        else if (key == "holdSoundVolume") hold_vol = sc.read_number();
                        else if (key == "landingAnimation") hold_landing_anim = sc.read_bool() ? 1 : 0;
                        else if (key == "perfectTag") { sc.read_string(cond_p); cond_mask |= (1u << 0); }
                        else if (key == "earlyPerfectTag") { sc.read_string(cond_e); cond_mask |= (1u << 1); }
                        else if (key == "latePerfectTag") { sc.read_string(cond_l); cond_mask |= (1u << 2); }
                        else if (key == "veryEarlyTag") { sc.read_string(cond_ve); cond_mask |= (1u << 3); }
                        else if (key == "veryLateTag") { sc.read_string(cond_vl); cond_mask |= (1u << 4); }
                        else if (key == "tooEarlyTag") { sc.read_string(cond_te); cond_mask |= (1u << 5); }
                        else if (key == "tooLateTag") { sc.read_string(cond_tl); cond_mask |= (1u << 6); }
                        else if (key == "missTag") { sc.read_string(cond_miss); cond_mask |= (1u << 7); }
                        else if (key == "lossTag") { sc.read_string(cond_loss); cond_mask |= (1u << 8); }
                        else if (key == "onCheckpointTag") { sc.read_string(cond_oncp); cond_mask |= (1u << 9); }
                        else if (key == "hitTag") { sc.read_string(cond_hit); cond_mask |= (1u << 10); }
                        else if (key == "barelyTag") { sc.read_string(cond_barely); cond_mask |= (1u << 11); }
                        else if (key == "targetEventTag") sc.read_string(in_tag);
                        else if (key == "ignoreInput") { in_ignore = sc.read_bool(); }
                        else if (key == "target") {
                            // 原版 InputEventTarget：Any/Action1/Action2/Confirm/Up/Down/Left/Right
                            sc.read_string(val_str);
                            in_target = static_cast<uint8_t>(val_str == "Action1" ? 1 :
                                                             val_str == "Action2" ? 2 :
                                                             val_str == "Confirm" ? 3 :
                                                             val_str == "Up" ? 4 :
                                                             val_str == "Down" ? 5 :
                                                             val_str == "Left" ? 6 :
                                                             val_str == "Right" ? 7 : 0);
                        }
                        else if (key == "state") {
                            // 原版 InputEventState：Down=0, Up=1
                            sc.read_string(val_str);
                            in_state = static_cast<uint8_t>(val_str == "Up" ? 1 : 0);
                        }
                        else if (key == "icon") { sc.read_string(val_str); fi_icon = parse_floor_icon(val_str); }
                        else if (key == "iconFlipped") fi_flip = sc.read_bool() ? 1 : 0;
                        else if (key == "iconGray") fi_gray = sc.read_bool() ? 1 : 0;
                        else if (key == "iconAngle") fi_angle = sc.read_number();
                        else if (key == "length") { dim_len = sc.read_number(); dim_has_len = 1.0; }
                        else if (key == "width") { dim_wid = sc.read_number(); dim_has_wid = 1.0; }
                        else if (key == "pitch") snd_pitch = sc.read_number();
                        else if (key == "playDuration") snd_dur = sc.read_number();
                        else if (key == "offset") snd_off = sc.read_number();
                        // SRC ffxSetDefaultText.cs:166 / ffxSetTextPlus.cs —— 文本字段走
                        //   GetStringLocalized（只替换第一个 [[key]]，见 ADOFAI\LevelEvent.cs:140+）
                        else if (key == "levelTitleText") { sc.read_string(hud_title); hud_title = ho::get_string_localized(hud_title); hud_has_title = 1; }
                        else if (key == "decText") { sc.read_string(dec_text_val); dec_text_val = ho::get_string_localized(dec_text_val); }
                        else if (key == "defaultTextColor") { sc.read_string(val_str); hud_col = parse_hex_color(val_str.data(), val_str.size(), hud_col); hud_has_col = 1; }
                        // SRC: ffxSetDefaultText.cs:162-171 —— 阴影色 / 标题位置（画布像素偏移）/ 结算文案
                        else if (key == "defaultTextShadowColor") { sc.read_string(val_str); hud_shadow = parse_hex_color(val_str.data(), val_str.size(), hud_shadow); hud_has_shadow = 1; }
                        else if (key == "levelTitlePosition") {
                            double hx_ = 0.0, hy_ = 0.0; uint8_t ghx = 0, ghy = 0;
                            sc.read_nullable_vec2(hx_, hy_, ghx, ghy);
                            if (ghx) { hud_px = hx_; hud_has_pos = 1; }
                            if (ghy) hud_py = hy_;
                        }
                        // SRC ffxSetDefaultText.cs:168-171 —— 走 GetStringLocalized；used = 键存在
                        else if (key == "congratsText") { sc.read_string(hud_congrats); hud_congrats = ho::get_string_localized(hud_congrats); hud_has_congrats = 1; }
                        else if (key == "perfectText") { sc.read_string(hud_perfect); hud_perfect = ho::get_string_localized(hud_perfect); hud_has_perfect = 1; }
                        // ---- SetObject（SRC: ffxSetObjectPlus.cs:249-282）----
                        else if (key == "planetColor") { sc.read_string(val_str); so_pcol = parse_hex_color(val_str.data(), val_str.size(), so_pcol); so_has_pcol = 1; }
                        else if (key == "planetTailColor") { sc.read_string(val_str); so_pcol2 = parse_hex_color(val_str.data(), val_str.size(), so_pcol2); so_has_pcol2 = 1; }
                        else if (key == "trackAngle") { so_angle = sc.read_number(); so_has_angle = 1; }
                        else if (key == "trackOpacity") { so_opac = sc.read_number() / 100.0; so_has_opac = 1; }
                        else if (key == "trackIcon") { sc.read_string(val_str); so_icon = parse_floor_icon(val_str); so_has_icon = 1; }
                        else if (key == "trackIconAngle") { so_icon_angle = sc.read_number(); so_has_icon_angle = 1; }
                        else if (key == "trackIconFlipped") { so_icon_flip = sc.read_bool() ? 1 : 0; so_has_icon_flip = 1; }
                        else if (key == "trackRedSwirl") { so_red_swirl = sc.read_bool() ? 1 : 0; so_has_red_swirl = 1; }
                        else if (key == "trackGraySetSpeedIcon") { so_gray_ss = sc.read_bool() ? 1 : 0; so_has_gray_ss = 1; }
                        else if (key == "trackGlowEnabled") { so_glow_en = sc.read_bool() ? 1 : 0; so_has_glow_en = 1; }
                        else if (key == "trackGlowColor") { sc.read_string(val_str); so_glow_col = parse_hex_color(val_str.data(), val_str.size(), so_glow_col); so_has_glow_col = 1; }
                        else if (key == "trackIconOutlines") { so_outline = sc.read_bool() ? 1 : 0; so_has_outline = 1; }
                        else if (key == "syncFloorDepth") { so_sync_depth = sc.read_bool() ? 1 : 0; so_has_sync_depth = 1; }
                        else if (key == "method" || key == "component" || key == "properties") sc.read_string(val_str);
                        else if (key == "frameRate") { fps_val = sc.read_number(); has_fps_val = true; }
                        else sc.skip_value();
                    }

                    if (!ev_active) continue;
                    // 6.726：轨道事件完整 disabled 表统一在键循环后生效（不依赖 JSON 键顺序）
                    if (et == "MoveTrack" || et == "PositionTrack" || et == "RecolorTrack" ||
                        et == "ColorTrack" || et == "ChangeTrack") {
                        if (dis_pos)     { phas_x = 0; phas_y = 0; }
                        if (dis_rot)     { phas_rot = 0; }
                        if (dis_scale)   { phas_scale = 0; d_has_sx = 0; d_has_sy = 0; }
                        if (dis_opac)    { phas_opac = 0; }
                        if (dis_stick)   { phas_stick = 0; }
                        if (dis_col)     { c_has_col = 0; }
                        if (dis_col2)    { cs_has_c2 = 0; }
                        if (dis_ctype)   { cs_has_type = 0; }
                        if (dis_cpulse)  { cs_has_pulse = 0; }
                        if (dis_plen)    { cs_has_plen = 0; }
                        if (dis_adur)    { cs_has_dur = 0; }
                        if (dis_style)   { c_has_style = 0; }
                        if (dis_outline) { c_has_outline = 0; }
                        if (dis_glow)    { cs_has_glow = 0; }
                    }
                    if (et == "Twirl") {
                        ho::events::store_twirl(T);
                    } else if (et == "SetSpeed") {
                        ho::events::store_set_speed(T);
                    } else if (et == "MultiPlanet") {
                        ho::events::store_multi_planet(T);
                    } else if (et == "Pause") {
                        ho::events::store_pause(T);
                    } else if (et == "Hold") {
                        ho::events::store_hold(T);
                    } else if (et == "PositionTrack") {
                        ho::events::store_position_track(T);
                    } else if (et == "ColorTrack") {
                        ho::events::store_color_track(T);
                    } else if (et == "Hide") {
                        ho::events::store_hide(T);
                    } else if (et == "MoveCamera") {
                        // disabled 表（6.655）：禁用即"没写"，原版按 false 处理；LevelEditorProperties 默认 duration=1.0
                        if (!has_dur) dur_val = 1.0;
                        if (cam_dis_rel) cam_rel = CamRelativeTo::Unset;
                        if (cam_dis_pos) has_pos = 0;
                        if (cam_dis_rot) has_rot = 0;
                        if (cam_dis_zoom) has_zoom = 0;
                        ho::events::store_move_camera(T);
                    } else if (et == "Flash") {
                        ho::events::store_flash(T);
                    } else if (et == "ShakeScreen") {
                        if (!has_dur) dur_val = 1.0;
                        ho::events::store_shake_screen(T);
                    } else if (et == "CustomBackground") {
                        if (!bg_has_scaling && bg_mode == 1) {
                            bg_scaling = static_cast<float>(bg_unscaled_size / 100.0);
                        }
                        ho::events::store_custom_background(T);
                    } else if (et == "Bloom") {
                        ho::events::store_bloom(T);
                    } else if (et == "SetFrameRate") {
                        if (!has_fps_en) fps_en = 1;
                        if (!has_fps_val) fps_val = 5.0;
                        ho::events::store_set_frame_rate(T);
                    } else if (et == "ScalePlanets") {
                        ho::events::store_scale_planets(T);
                    } else if (et == "ScaleRadius") {
                        ho::events::store_scale_radius(T);
                    } else if (et == "SetParticle") {
                        ho::events::store_set_particle(T);
                    } else if (et == "EmitParticle") {
                        ho::events::store_emit_particle(T);
                    } else if (et == "MoveTrack") {
                        ho::events::store_move_track(T);
                    } else if (et == "RecolorTrack") {
                        ho::events::store_recolor_track(T);
                    } else if (et == "SetFilter") {
                        ho::events::store_set_filter(T);
                    } else if (et == "SetFilterAdvanced") {
                        // 6.648：原来是 `SetFilter || SetFilterAdvanced` 一支 + 末尾永不可达的重复分支；
                        //   改成两条各自可达的支，SetFilterAdvanced.cpp 的转发函数不再吃灰（行为不变：
                        //   store_set_filter_advanced 只是转调 store_set_filter，advanced 由 store 里按 et 置位）。
                        ho::events::store_set_filter_advanced(T);
                    } else if (et == "ScreenTile") {
                        ho::events::store_screen_tile(T);
                    } else if (et == "HallOfMirrors") {
                        ho::events::store_hall_of_mirrors(T);
                    } else if (et == "MoveDecorations") {
                        ho::events::store_move_decorations(T);
                    } else if (et == "RepeatEvents") {
                        ho::events::store_repeat_events(T);
                    } else if (et == "AnimateTrack") {
                        ho::events::store_animate_track(T);
                    } else if (et == "ChangeTrack") {
                        ho::events::store_change_track(T);
                    } else if (et == "ScreenScroll") {
                        ho::events::store_screen_scroll(T);
                    } else if (et == "SetPlanetRotation") {
                        ho::events::store_set_planet_rotation(T);
                    } else if (et == "ScaleMargin") {
                        ho::events::store_scale_margin(T);
                    } else if (et == "SetConditionalEvents") {
                        ho::events::store_set_conditional_events(T);
                    } else if (et == "SetInputEvent") {
                        ho::events::store_set_input_event(T);
                    } else if (et == "SetHitsound") {
                        ho::events::store_set_hitsound(T);
                    } else if (et == "SetHoldSound") {
                        // 原版枚举名就是 SetHoldSound（ADOFAI/LevelEventType.cs:39），这里不再额外兼容
                        //   "SetHoldsound" 那种手写拼法 —— 读谱时的 canon_event_type 已把大小写归一化。
                        ho::events::store_set_hold_sound(T);
                    } else if (et == "PlaySound") {
                        ho::events::store_play_sound(T);
                    } else if (et == "SetFloorIcon") {
                        ho::events::store_set_floor_icon(T);
                    } else if (et == "Checkpoint") {
                        ho::events::store_checkpoint(T);
                    } else if (et == "Multitap") {
                        ho::events::store_multitap(T);
                    } else if (et == "TileDimensions") {
                        ho::events::store_tile_dimensions(T);
                    } else if (et == "SetDefaultText") {
                        ho::events::store_set_default_text(T);
                    } else if (et == "SetText") {
                        ho::events::store_set_text(T);
                    } else if (et == "SetObject") {
                        ho::events::store_set_object(T);
                    } else if (et == "KillPlayer") {
                        // 6.737：只存 floor/angleOffset/eventTag —— 原版独立 KillPlayer 不杀玩家，
                        //   必须被 SetConditionalEvents 判定槽引用（ffxKillPlayer.cs:15-28），见 KillPlayer.cpp
                        ho::events::store_kill_player(T);
                    } else if (et == "FreeRoam") {
                        if (!has_dur) dur_val = 16.0;
                        if (!has_pcd_ticks) pcd_ticks = 4;
                        ho::events::store_freeroam(T);
                    } else if (et == "FreeRoamTwirl") {
                        ho::events::store_freeroam_twirl(T);
                    } else if (et == "FreeRoamRemove") {
                        ho::events::store_freeroam_remove(T);
                    } else if (et == "FreeRoamWarning") {
                        ho::events::store_freeroam_warning(T);
                    } else if (et == "Bookmark") {
                        ho::events::store_bookmark(T);
                    } else if (et == "EditorComment") {
                        ho::events::store_editor_comment(T);
                    } else if (et == "AutoPlayTiles") {
                        ho::events::store_autoplay_tiles(T);
                    } else if (et == "AddDecoration" || et == "AddText" || et == "AddParticle" || et == "AddObject") {
                        dsc.reset(act_buf.data(), act_buf.size());
                        dsc.next();
                        parse_deco_obj(dsc, true);
                    } else if (et == "CallMethod" || et == "AddComponent") {
                        // 6.648：原版这两个是 Unity 反射入口（ffxCallMethod.cs / ffxAddComponent.cs：
                        //   MethodInfo.Invoke / AddComponent(type)），本引擎没有可对应的宿主对象。
                        //   以前是在属性读取器里把 method/component/properties 吞掉、静默丢弃；
                        //   现在显式报一行，谱面里真出现时能被看见，而不是"悄悄没效果"。
                        std::fprintf(stderr, "[Events] %s at floor %d: Unity reflection, unsupported -> ignored\n",
                                     et.c_str(), floor);
                    }
                }
            }
        } else if (key == "decorations") {
            if (sc.next() == '[') {
                while (true) {
                    sc.skip_ws();
                    int ch = sc.peek();
                    if (ch < 0 || ch == ']') { sc.next(); break; }
                    if (ch != '{') { sc.next(); continue; }
                    sc.next();
                    parse_deco_obj(sc, false);
                }
            }
        } else {
            sc.skip_value();
        }
    }

    std::fclose(fp);

    // HUD 谱名：`settings.song` 是原版关卡名（渲染端清洗后显示）；探针谱大多数留空，
    // 这里同时记一份文件名兜底（去目录、去扩展名）。两者都用原始 UTF-8 存，
    // 非 ASCII 的折叠/取舍交给渲染端（hud_font 图集只有 ASCII 字形）。
    {
        const size_t slash = adofai_path.find_last_of("/\\");
        std::string base = (slash != std::string::npos) ? adofai_path.substr(slash + 1) : adofai_path;
        const size_t dot = base.find_last_of('.');
        if (dot != std::string::npos && dot > 0) base.resize(dot);
        out.file_stem = std::move(base);
    }

    if (raw_angles.empty()) return false;
    // 6.305：不再在末尾补"终点砖"。原版 scrLevelMaker.InstantiateFloatFloors L488-547 建的是
    //   floor0（起始砖/pad，entryTime=0，倒计时期间站的那块）+ 每个 angleData 一块，共 N+1 块；
    //   最后一块（floors[N]）就是谱面最后一块角度砖、踩上去就过关 —— 原版**没有终点砖**。
    //   实测（Mod dumptimes，beat10s 10 个角度砖）：floors=11，entryTime = 0,4,5,6,…,13，
    //   即 floor1 正好落在音乐起点（countdown=4），floor10=13 结束。
    //   我方旧实现补的那块在**末尾**且要多走一拍（14.0），等于谱面结束后还多一块砖/一拍。
    const size_t N = raw_angles.size();

    // LevelData.cs:606：actions 中的越界 floor（< 0 || > N）按原版丢弃（decorations 数组中的 floor=-1 保留）
    {
        const int32_t max_fl = static_cast<int32_t>(N);
        auto drop_oor = [&](auto& vec) {
            vec.erase(std::remove_if(vec.begin(), vec.end(),
                                     [max_fl](const auto& e) { return e.floor < 0 || e.floor > max_fl; }),
                      vec.end());
        };
        twirl_floors.erase(std::remove_if(twirl_floors.begin(), twirl_floors.end(),
                                          [max_fl](int32_t f) { return f < 0 || f > max_fl; }),
                           twirl_floors.end());
        drop_oor(setspeeds); drop_oor(multiplanets); drop_oor(pauses); drop_oor(freeroams);
        drop_oor(freeroam_twirls); drop_oor(freeroam_removes); drop_oor(freeroam_warnings);
        drop_oor(holds); drop_oor(postracks); drop_oor(colortracks); drop_oor(hides);
        drop_oor(raw_cams); drop_oor(raw_flashes); drop_oor(raw_shakes); drop_oor(raw_bgs);
        drop_oor(raw_setparticles); drop_oor(raw_emitparticles); drop_oor(raw_blooms); drop_oor(raw_fps);
        drop_oor(raw_scale_planets); drop_oor(raw_scale_radii); drop_oor(raw_moves); drop_oor(raw_recolors);
        drop_oor(raw_filters); drop_oor(raw_screen_tiles); drop_oor(raw_halls); drop_oor(raw_move_decos);
        drop_oor(raw_repeats); drop_oor(raw_anims); drop_oor(raw_colors); drop_oor(raw_scrolls);
        drop_oor(raw_planet_eases); drop_oor(raw_scale_margins); drop_oor(raw_conds); drop_oor(raw_inputs);
        drop_oor(raw_sounds); drop_oor(raw_holdsounds); drop_oor(raw_dims); drop_oor(raw_taps);
        drop_oor(raw_icons); drop_oor(raw_hudtexts); drop_oor(raw_set_texts); drop_oor(raw_set_objects);
        drop_oor(raw_checks); drop_oor(raw_autoplays);
        out.kill_events.erase(std::remove_if(out.kill_events.begin(), out.kill_events.end(),
                                             [max_fl](const KillEv& k) { return k.floor < 0 || k.floor > max_fl; }),
                              out.kill_events.end());
        if (deco_from_actions.size() == out.decorations.size()) {
            size_t w = 0;
            out.has_planet_hitboxes = false;
            out.has_deco_hitboxes = false;
            for (size_t i = 0; i < out.decorations.size(); ++i) {
                const auto& d = out.decorations[i];
                if (deco_from_actions[i] && (d.floor < 0 || d.floor > max_fl)) continue;
                if (d.kind == 0 && d.hitbox_type != 0) {
                    if (d.hitbox_detect == 0) out.has_planet_hitboxes = true;
                    else if (d.hitbox_detect == 1) out.has_deco_hitboxes = true;
                }
                if (w != i) out.decorations[w] = std::move(out.decorations[i]);
                ++w;
            }
            out.decorations.resize(w);
        }
    }

    // LevelData.cs:618-808：version 9..16 的 Pause / FreeRoam 时长迁移
    if (out.settings.version >= 9 && out.settings.version <= 16 && (!pauses.empty() || !freeroams.empty())) {
        constexpr double kTwoPi = 6.2831854820251465;
        constexpr double kPi = 3.14159265358979323846;
        auto angle_moved_2p = [&](double from_rad, double to_rad, bool cw) -> double {
            double num = (to_rad - from_rad) * (cw ? 1.0 : -1.0);
            num = std::fmod(num, kTwoPi);
            if (num < 0.0) num += kTwoPi;
            return num;
        };
        auto inv_ang_per_beat = [](int np) -> double {
            return 3.1415926 * static_cast<double>(np - 2) / static_cast<double>(std::max(1, np));
        };
        struct MinFloor {
            double entry = 0.0, exit = 0.0;
            bool ccw = false, midspin = false, turnaround = false;
            int np = 2, hold_len = -1;
        };
        std::vector<uint8_t> mig_tw(N, 0);
        for (int32_t fl : twirl_floors) {
            const int32_t idx = fl - 1;
            if (idx >= 0 && static_cast<size_t>(idx) < N) mig_tw[static_cast<size_t>(idx)] ^= 1u;
        }
        std::unordered_map<int32_t, int> mig_mp;
        for (const auto& mp : multiplanets) mig_mp[mp.floor - 1] = mp.planets;
        std::unordered_map<int32_t, int> mig_hold;
        for (const auto& h : holds) mig_hold[h.floor - 1] = (static_cast<int32_t>(N) > h.floor - 1) ? h.duration : -1;

        std::vector<MinFloor> mfs;
        mfs.reserve(N + 1);
        mfs.push_back({4.71238899230957, 0.0, false, false, false, 2, -1});
        bool m_ccw = false;
        int m_np = 2, m_hl = -1;
        for (size_t i = 0; i < N; ++i) {
            const double ang = raw_angles[i];
            const double ex = (ang != 999.0) ? ((0.0 - ang + 90.0) * (kPi / 180.0)) : mfs.back().entry;
            mfs.back().exit = ex;
            if (mig_tw[i]) m_ccw = !m_ccw;
            auto it_mp = mig_mp.find(static_cast<int32_t>(i));
            if (it_mp != mig_mp.end()) m_np = it_mp->second;
            auto it_hl = mig_hold.find(static_cast<int32_t>(i));
            if (it_hl != mig_hold.end()) m_hl = it_hl->second;
            if (ang == 999.0) mfs.back().midspin = true;
            mfs.push_back({std::fmod(ex + 3.1415927410125732, kTwoPi), 0.0, m_ccw, false, false, m_np, m_hl});
        }
        for (size_t j = 0; j < mfs.size(); ++j) {
            auto& cur = mfs[j];
            const auto& prev = mfs[(j > 0) ? (j - 1) : 0];
            double num6 = inv_ang_per_beat(cur.np) * (cur.ccw ? -1.0 : 1.0);
            if (cur.midspin) num6 = 0.0;
            if (prev.midspin && cur.np > 2) num6 -= (kTwoPi + inv_ang_per_beat(cur.np)) * (cur.ccw ? -1.0 : 1.0);
            const double num7 = angle_moved_2p(cur.entry + num6, cur.exit + (cur.midspin ? num6 : 0.0), !cur.ccw);
            const double num8 = std::abs(num7);
            if (num8 <= 1e-6 || num8 >= kTwoPi - 1e-6) cur.turnaround = !cur.midspin;
            else cur.turnaround = false;
        }
        for (auto& pe : pauses) {
            if (pe.floor < 0 || static_cast<size_t>(pe.floor) >= mfs.size()) continue;
            const auto& mf = mfs[static_cast<size_t>(pe.floor)];
            if (out.settings.version == 9) {
                if (mf.turnaround) pe.duration_beats += 1.0;
            } else {
                const bool flag2 = std::abs(angle_moved_2p(mf.entry, mf.exit, !mf.ccw) - kTwoPi) < 0.0001;
                if (mf.turnaround ^ flag2) {
                    const double adj = mf.turnaround ? -1.0 : 1.0;
                    pe.duration_beats = std::max(0.0, pe.duration_beats + adj);
                }
            }
        }
        std::vector<PauseEv> extra_pauses;
        for (auto& fr : freeroams) {
            const double frac = std::fmod(fr.duration_beats, 1.0);
            if (std::abs(frac) > 1e-6) {
                bool found = false;
                for (auto& pe : pauses) {
                    if (pe.floor == fr.floor) { pe.duration_beats += frac; found = true; break; }
                }
                if (!found) {
                    PauseEv np_ev{fr.floor, frac, fr.countdown_ticks, fr.angle_correction, fr.snd_on, fr.snd_off};
                    extra_pauses.push_back(np_ev);
                }
            }
            fr.duration_beats = std::max(0.0, std::round(fr.duration_beats - frac));
        }
        pauses.insert(pauses.end(), extra_pauses.begin(), extra_pauses.end());
    }

    // Compact Twirl parity (floor 0..N)
    std::vector<uint8_t> twirl_parity(N + 1, 0);
    for (int32_t fl : twirl_floors) {
        if (fl >= 0 && static_cast<size_t>(fl) <= N) twirl_parity[fl] ^= 1;
    }
    twirl_floors.clear();
    twirl_floors.shrink_to_fit();

    if (!std::is_sorted(setspeeds.begin(), setspeeds.end(), cmp_floor)) std::stable_sort(setspeeds.begin(), setspeeds.end(), cmp_floor);
    if (!std::is_sorted(multiplanets.begin(), multiplanets.end(), cmp_floor)) std::stable_sort(multiplanets.begin(), multiplanets.end(), cmp_floor);
    if (!std::is_sorted(pauses.begin(), pauses.end(), cmp_floor)) std::stable_sort(pauses.begin(), pauses.end(), cmp_floor);
    if (!std::is_sorted(freeroams.begin(), freeroams.end(), cmp_floor)) std::stable_sort(freeroams.begin(), freeroams.end(), cmp_floor);
    if (!std::is_sorted(postracks.begin(), postracks.end(), cmp_floor)) std::stable_sort(postracks.begin(), postracks.end(), cmp_floor);
    if (!std::is_sorted(colortracks.begin(), colortracks.end(), cmp_floor)) std::stable_sort(colortracks.begin(), colortracks.end(), cmp_floor);
    if (!std::is_sorted(raw_colors.begin(), raw_colors.end(), cmp_floor)) std::stable_sort(raw_colors.begin(), raw_colors.end(), cmp_floor);
    if (!std::is_sorted(hides.begin(), hides.end(), cmp_floor)) std::stable_sort(hides.begin(), hides.end(), cmp_floor);
    if (!std::is_sorted(raw_cams.begin(), raw_cams.end(), cmp_floor)) std::stable_sort(raw_cams.begin(), raw_cams.end(), cmp_floor);

    if (!speed_trial_applied && std::abs(speed_trial_eff - 1.0) > 1e-9) {
        out.settings.song_pitch = static_cast<float>(ho::time::pitch_mul(out.settings.song_pitch) * speed_trial_eff);
    }
    const double pitch_mul = ho::time::pitch_mul(out.settings.song_pitch);   // 6.640：唯一下限
    // 6.561：倒计时长度归时间系统（systems\time\time.cpp），算式与原来逐位一致
    out.countdown_ns = ho::time::countdown_ns(static_cast<double>(out.settings.bpm), pitch_mul,
                                              static_cast<double>(out.settings.countdown_ticks));

    // 严格按 scrLevelMaker.cs:505-557 & 625-650 建 N+1 块地板（floor[0]..floor[N]）：
    //   - floor[0] 在原点、t=0、entry_deg=180
    //   - 对每个 i=0..N-1：angleData[i]==999 时 floor[i].is_midspin=1 且 exit_deg=entry_deg（反向）
    //   - floor[i+1] 沿 floor[i].exit_deg 前进 1 格；i==N 为终点门，exit_deg=entry_deg+180
    out.tiles.resize(N + 1);
    double bpm = out.settings.bpm;
    int sign = 1;
    uint8_t planets = 2;
    double base_x = 0.0, base_y = 0.0;
    double vec_x = 0.0, vec_y = 0.0;
    double cur_scale = 1.0, cur_opacity = 1.0, cur_rot = 0.0;
    uint32_t cur_color = out.settings.track_color;
    TrackStyle cur_style = out.settings.track_style;
    uint8_t cur_icon_outline = out.settings.floor_icon_outlines;
    uint32_t cc_c1 = out.settings.track_color;
    uint32_t cc_c2 = out.settings.sec_track_color;
    uint8_t cc_type = out.settings.track_color_type;
    uint8_t cc_pulse = out.settings.track_pulse_type;
    float cc_dur = static_cast<float>(out.settings.track_anim_dur);
    float cc_plen = static_cast<float>(out.settings.track_pulse_len);
    TrackStyle cc_style = out.settings.track_style;
    int32_t cc_tex = out.settings.track_tex_index;
    float cc_tscale = out.settings.track_tex_scale;
    float cc_glow = static_cast<float>(out.settings.track_glow_intensity);
    int32_t cc_start_of_change = 0;   // 6.724：仅 has_type 为真时更新
    uint32_t cur_seg = 0;
    uint8_t cur_hide_icon = 0;
    int64_t cur_t_ns = 0;
    uint8_t plist[3] = {0, 1, 2};
    int plen = 2;
    int pidx = 0;
    uint8_t avail_planet = 2;

    double prev_exit_deg = 0.0;
    double prev_start_deg = 180.0;
    bool prev_is_mid = false;
    double prev_bpm = bpm;
    int prev_sign = sign;
    int32_t prev_hold_length = -1;
    double prev_hold_dist = 0.0;
    double prev_pause_beats = 0.0;

    auto wrap360_pos = [](double d) {
        double r = std::fmod(d, 360.0);
        return (r < 0.0) ? (r + 360.0) : r;
    };

    // 6.720：仅当存在前向 PositionTrack.relativeTo（ref_fl > pt.floor）时才惰性预计算纯 startPos
    std::vector<double> base_pos_x, base_pos_y;
    {
        bool need_fwd_base = false;
        for (const auto& pt : postracks) {
            if (!pt.has_rel) continue;
            int32_t rf = pt.floor;
            if (pt.rel_mode == 0)      rf = pt.floor + pt.rel_off;
            else if (pt.rel_mode == 1) rf = pt.rel_off;
            else                       rf = static_cast<int32_t>(N) + pt.rel_off;
            rf = std::clamp<int32_t>(rf, 0, static_cast<int32_t>(N));
            if (rf > pt.floor) { need_fwd_base = true; break; }
        }
        if (need_fwd_base) {
            base_pos_x.resize(N + 1, 0.0);
            base_pos_y.resize(N + 1, 0.0);
            double bx = 0.0, by = 0.0;
            double b_entry = 180.0;
            double b_prev_exit = 0.0;
            for (size_t j = 0; j <= N; ++j) {
                if (j >= 1) {
                    const double rad = b_prev_exit * (PI / 180.0);
                    bx += std::cos(rad);
                    by += std::sin(rad);
                    b_entry = wrap360_pos(b_prev_exit + 180.0);
                }
                base_pos_x[j] = bx;
                base_pos_y[j] = by;
                const bool b_mid = (j < N) && (raw_angles[j] == 999.0);
                b_prev_exit = (j < N) ? (b_mid ? b_entry : raw_angles[j])
                                      : wrap360_pos(b_entry + 180.0);
            }
        }
    }

    std::stable_sort(holds.begin(), holds.end(), [](const HoldEv& a, const HoldEv& b) { return a.floor < b.floor; });
    // HORB0077：SetPlanetRotation / ScaleMargin 逐砖状态（初值取 MiscSettings，原版 scnGame.cs:304-306）
    std::stable_sort(raw_planet_eases.begin(), raw_planet_eases.end(),
                     [](const RawPlanetEaseEv& a, const RawPlanetEaseEv& b) { return a.floor < b.floor; });
    std::stable_sort(raw_scale_margins.begin(), raw_scale_margins.end(),
                     [](const RawScaleMarginEv& a, const RawScaleMarginEv& b) { return a.floor < b.floor; });
    std::stable_sort(raw_scale_radii.begin(), raw_scale_radii.end(), cmp_floor);
    size_t pe_i = 0, sm_i = 0, sr_i = 0;
    EaseType cur_planet_ease = out.settings.planet_ease;
    int32_t cur_planet_ease_parts = out.settings.planet_ease_parts;
    uint8_t cur_planet_ease_behavior = out.settings.planet_ease_behavior;
    double cur_margin_scale = 1.0;
    uint8_t cur_stick = out.settings.stick_to_floors;
    float cur_radius_scale = 1.0f;
    // 6.573：ScaleRadius 的累积回退偏移（对照 scnGame.cs:639 的 zero）
    double scale_off_x = 0.0, scale_off_y = 0.0;
    size_t sp_i = 0, mp_i = 0, pa_i = 0, fr_i = 0, pt_i = 0, ct_i = 0, hd_i = 0, rc_i = 0, hl_i = 0;
    for (size_t i = 0; i <= N; ++i) {
        int32_t fl = static_cast<int32_t>(i);
        double entry_deg = 180.0;
        int64_t dt_ns = 0;

        if (i >= 1) {
            const double rad = prev_exit_deg * (PI / 180.0);
            // 6.573 / 6.720：基础砖距恒为 1 格（startPos），Hold 位移并入累积偏移 vector
            base_x += std::cos(rad);
            base_y += std::sin(rad);
            vec_x += prev_hold_dist * std::cos(rad);
            vec_y += prev_hold_dist * std::sin(rad);
            entry_deg = wrap360_pos(prev_exit_deg + 180.0);

            if (i == 1) {
                // SRC: scrLevelMaker.cs:617-621 —— floor[1].entryTime = (countdownTicks - 1)*beat0 + sweep_time(floor[0])
                //   原版不计 floor[0] 的 holdLength / extraBeats，且 entryangle == exitangle 时 mod(0, 2π) == 0。
                double deg0 = prev_is_mid ? 0.0 : ((prev_sign == 1)
                    ? wrap360_pos(prev_start_deg - prev_exit_deg)
                    : wrap360_pos(prev_exit_deg - prev_start_deg));
                const int64_t cd_pre_ns = ho::time::countdown_ns(
                    static_cast<double>(out.settings.bpm), pitch_mul,
                    static_cast<double>(out.settings.countdown_ticks) - 1.0);
                const int64_t f0_step_ns = (deg0 > 1e-6)
                    ? ho::time::sweep_step_ns(deg0, prev_bpm, pitch_mul, -1, 0.0)
                    : 0;
                dt_ns = std::max<int64_t>(0, cd_pre_ns + f0_step_ns);
                cur_t_ns = dt_ns;
            } else if (prev_is_mid) {
                // 6.716：scrLevelMaker.cs:628-638 —— midSpin 只让角度扫角时间为 0，extraBeats 仍正常累加
                dt_ns = (prev_pause_beats > 0.0)
                    ? ho::time::sweep_step_ns(0.0, prev_bpm, pitch_mul, -1, prev_pause_beats)
                    : 0;
                cur_t_ns += dt_ns;
            } else {
                double deg = (prev_sign == 1)
                    ? wrap360_pos(prev_start_deg - prev_exit_deg)
                    : wrap360_pos(prev_exit_deg - prev_start_deg);
                if (deg <= 1e-4) deg = 360.0;
                // 6.561：扫过时长归时间系统（systems\time\time.cpp），算式与原来逐位一致
                dt_ns = ho::time::sweep_step_ns(deg, prev_bpm, pitch_mul, prev_hold_length, prev_pause_beats);
                cur_t_ns += dt_ns;
            }
        }

        uint8_t icons = ICON_NONE;
        if (twirl_parity[i]) {
            sign = -sign;
            icons |= ICON_TWIRL;
        }

        const bool this_is_mid = (i < N) && (raw_angles[i] == 999.0);
        while (sp_i < setspeeds.size() && setspeeds[sp_i].floor < fl) sp_i++;
        const size_t sp_begin = sp_i;
        while (sp_i < setspeeds.size() && setspeeds[sp_i].floor == fl) sp_i++;
        const size_t sp_end = sp_i;
        while (mp_i < multiplanets.size() && multiplanets[mp_i].floor < fl) mp_i++;
        while (mp_i < multiplanets.size() && multiplanets[mp_i].floor == fl) {
            planets = multiplanets[mp_i].planets;
            icons |= (planets == 3) ? ICON_THREE_PLANETS : ICON_TWO_PLANETS;
            mp_i++;
        }
        // scnGame.cs:1199-1202：MultiPlanet 紧跟中旋砖后时回写 prevfloor.numPlanets
        if (this_is_mid) {
            for (size_t mk = mp_i; mk < multiplanets.size() && multiplanets[mk].floor <= fl + 1; ++mk) {
                if (multiplanets[mk].floor == fl + 1) planets = multiplanets[mk].planets;
            }
        }

        uint8_t mp_dead = 3;
        uint8_t mp_added = 0;
        if (i >= 1) {
            // scrPlanet.cs:987-990：先在旧队列中选定 movingToNext，再按新 numPlanets 增删球
            const uint8_t next_id = (this_is_mid && planets > 2)
                ? plist[(pidx - 1 + plen) % plen]
                : plist[(pidx + 1) % plen];
            if (planets == 3 && plen == 2) {
                for (int k = 2; k > pidx; --k) plist[k] = plist[k - 1];
                plist[pidx] = avail_planet;
                plen = 3;
                mp_added = 1;
                out.mp_change_floors.push_back(fl);
            } else if (planets == 2 && plen == 3) {
                const int rem = (pidx - 1 + plen) % plen;
                mp_dead = plist[rem];
                avail_planet = mp_dead;
                for (int k = rem; k < plen - 1; ++k) plist[k] = plist[k + 1];
                plen = 2;
                out.mp_change_floors.push_back(fl);
            }
            for (int k = 0; k < plen; ++k) {
                if (plist[k] == next_id) { pidx = k; break; }
            }
        } else if (planets == 3 && plen == 2) {
            for (int k = 2; k > pidx; --k) plist[k] = plist[k - 1];
            plist[pidx] = avail_planet;
            plen = 3;
            ++pidx;
            mp_added = 1;
            out.mp_change_floors.push_back(fl);
        }
        double pause_beats = 0.0;
        int32_t pause_ticks = 0;
        int8_t pause_corr = -1;
        int8_t fr_snd_on = -1, fr_snd_off = -1;
        // SRC: scnGame.cs:1149-1161 —— `if (nextfloor != null && !midSpin)` 才写 extraBeats /
        //   countdownTicks / angleCorrectionType；否则这条 Pause 在播放侧完全无效（只有图标还亮）。
        const bool pause_effective = (i < N) && !this_is_mid;
        while (pa_i < pauses.size() && pauses[pa_i].floor < fl) pa_i++;
        while (pa_i < pauses.size() && pauses[pa_i].floor == fl) {
            const auto& pz = pauses[pa_i];
            if (pause_effective) {
                if (pz.duration_beats > 0.0) pause_beats += pz.duration_beats;
                pause_ticks = (pz.countdown_ticks > 0) ? pz.countdown_ticks : 0;
                pause_corr = pz.angle_correction;
            }
            icons |= ICON_PAUSE;
            pa_i++;
        }
        // HORB0077：SetPlanetRotation（状态延续）与 ScaleMargin（原版 scnGame.cs:632/635-637）
        while (pe_i < raw_planet_eases.size() && raw_planet_eases[pe_i].floor == fl) {
            cur_planet_ease = raw_planet_eases[pe_i].ease;
            cur_planet_ease_parts = raw_planet_eases[pe_i].parts;
            cur_planet_ease_behavior = raw_planet_eases[pe_i].behavior;
            pe_i++;
        }
        while (sm_i < raw_scale_margins.size() && raw_scale_margins[sm_i].floor == fl) {
            cur_margin_scale = static_cast<double>(raw_scale_margins[sm_i].scale_pct) / 100.0;
            sm_i++;
        }
        while (sr_i < raw_scale_radii.size() && raw_scale_radii[sr_i].floor == fl) {
            cur_radius_scale = std::max(1e-4f, static_cast<float>(raw_scale_radii[sr_i].scale / 100.0));
            sr_i++;
        }

        double vec2_x = vec_x, vec2_y = vec_y;
        double tile_scale = cur_scale, tile_opacity = cur_opacity, tile_rot = cur_rot;
        uint8_t tile_stick = cur_stick;
        while (pt_i < postracks.size() && postracks[pt_i].floor < fl) pt_i++;
        while (pt_i < postracks.size() && postracks[pt_i].floor == fl) {
            const auto& pt = postracks[pt_i];
            if (pt.has_stick) tile_stick = pt.stick;
            if (pt.has_pos) { vec2_x += pt.dx; vec2_y += pt.dy; }
            if (pt.has_rel) {
                int32_t ref_fl = fl;
                if (pt.rel_mode == 0)      ref_fl = fl + pt.rel_off;
                else if (pt.rel_mode == 1) ref_fl = pt.rel_off;
                else                       ref_fl = static_cast<int32_t>(N) + pt.rel_off;
                ref_fl = std::clamp<int32_t>(ref_fl, 0, static_cast<int32_t>(N));
                if (ref_fl != fl) {
                    const double rx = (ref_fl < fl) ? out.tiles[static_cast<size_t>(ref_fl)].x
                                                    : base_pos_x[static_cast<size_t>(ref_fl)];
                    const double ry = (ref_fl < fl) ? out.tiles[static_cast<size_t>(ref_fl)].y
                                                    : base_pos_y[static_cast<size_t>(ref_fl)];
                    vec2_x += rx - (base_x + vec_x);
                    vec2_y += ry - (base_y + vec_y);
                }
            }
            if (pt.just_this_tile) {
                if (pt.has_scale) tile_scale = pt.scale / 100.0;
                if (pt.has_opacity) tile_opacity = pt.opacity / 100.0;
                if (pt.has_rot) tile_rot = pt.rot;
            } else {
                vec_x = vec2_x;
                vec_y = vec2_y;
                if (pt.has_scale) tile_scale = cur_scale = pt.scale / 100.0;
                if (pt.has_opacity) tile_opacity = cur_opacity = pt.opacity / 100.0;
                if (pt.has_rot) tile_rot = cur_rot = pt.rot;
                if (pt.has_stick) cur_stick = pt.stick;
            }
            pt_i++;
        }
        uint32_t tile_color = cur_color;
        TrackStyle tile_style = cur_style;
        uint8_t tile_icon_outline = cur_icon_outline;
        while (ct_i < colortracks.size() && colortracks[ct_i].floor < fl) ct_i++;
        while (ct_i < colortracks.size() && colortracks[ct_i].floor == fl) {
            const auto& ct = colortracks[ct_i];
            if (ct.has_color) {
                tile_color = ct.color;
                if (!ct.just_this_tile) cur_color = ct.color;
            }
            if (ct.has_style) {
                tile_style = ct.style;
                if (!ct.just_this_tile) cur_style = ct.style;
            }
            if (ct.has_outline) {
                tile_icon_outline = ct.outline;
                if (!ct.just_this_tile) cur_icon_outline = ct.outline;
            }
            ct_i++;
        }
        uint32_t tile_seg = cur_seg;
        while (rc_i < raw_colors.size() && raw_colors[rc_i].floor < fl) rc_i++;
        while (rc_i < raw_colors.size() && raw_colors[rc_i].floor == fl) {
            const auto& rc = raw_colors[rc_i];
            auto resolve_tex_id = [&](int32_t prev_id) -> int32_t {
                if (!rc.has_tex) return prev_id;
                int32_t id = 0;
                if (!rc.tex.empty()) {
                    auto it = std::find(out.track_textures.begin(), out.track_textures.end(), rc.tex);
                    if (it == out.track_textures.end()) {
                        out.track_textures.push_back(rc.tex);
                        id = static_cast<int32_t>(out.track_textures.size());
                    } else {
                        id = static_cast<int32_t>(it - out.track_textures.begin()) + 1;
                    }
                }
                return id;
            };
            if (!rc.just_this_tile) {
                bool changed = false;
                if (rc.has_color1 && rc.color1 != cc_c1) { cc_c1 = rc.color1; changed = true; }
                if (rc.has_color2 && rc.color2 != cc_c2) { cc_c2 = rc.color2; changed = true; }
                if (rc.has_type) { cc_type = rc.type; cc_start_of_change = fl; changed = true; }
                if (rc.has_pulse) { cc_pulse = rc.pulse; changed = true; }
                if (rc.has_style) { cc_style = static_cast<TrackStyle>(rc.style); changed = true; }
                // 6.718：原 6.700 usingInitialTrackStyles 仅 !customLevel 故事关生效，已移除死字段
                if (rc.has_anim_dur) { cc_dur = rc.anim_dur; changed = true; }
                if (rc.has_pulse_len) { cc_plen = rc.pulse_len; changed = true; }
                const int32_t id = resolve_tex_id(cc_tex);
                if (rc.has_tex && id != cc_tex) { cc_tex = id; changed = true; }
                if (rc.has_tex_scale && rc.tex_scale > 0.0f) { cc_tscale = rc.tex_scale; changed = true; }
                if (rc.has_glow) { cc_glow = rc.glow; changed = true; }
                if (changed) {
                    ColorSeg seg{};
                    seg.first = fl;
                    seg.start_of_change = cc_start_of_change;
                    seg.color1 = cc_c1;
                    seg.color2 = cc_c2;
                    seg.type = cc_type;
                    seg.pulse = cc_pulse;
                    seg.style = static_cast<uint8_t>(cc_style);
                    seg.anim_dur = cc_dur;
                    seg.pulse_len = cc_plen;
                    seg.tex_index = cc_tex;
                    seg.tex_scale = cc_tscale;
                    seg.glow = cc_glow;
                    out.color_segs.push_back(seg);
                    cur_seg = static_cast<uint32_t>(out.color_segs.size());
                    tile_seg = cur_seg;
                }
            } else {
                uint32_t tc_c1 = cc_c1, tc_c2 = cc_c2;
                uint8_t tc_type = cc_type, tc_pulse = cc_pulse;
                TrackStyle tc_style = cc_style;
                float tc_dur = cc_dur, tc_plen = cc_plen, tc_tscale = cc_tscale, tc_glow = cc_glow;
                int32_t tc_tex = cc_tex;
                bool changed = false;
                if (rc.has_color1 && rc.color1 != tc_c1) { tc_c1 = rc.color1; changed = true; }
                if (rc.has_color2 && rc.color2 != tc_c2) { tc_c2 = rc.color2; changed = true; }
                if (rc.has_type) { tc_type = rc.type; changed = true; }
                if (rc.has_pulse) { tc_pulse = rc.pulse; changed = true; }
                if (rc.has_style) { tc_style = static_cast<TrackStyle>(rc.style); changed = true; }
                if (rc.has_anim_dur) { tc_dur = rc.anim_dur; changed = true; }
                if (rc.has_pulse_len) { tc_plen = rc.pulse_len; changed = true; }
                const int32_t id = resolve_tex_id(tc_tex);
                if (rc.has_tex && id != tc_tex) { tc_tex = id; changed = true; }
                if (rc.has_tex_scale && rc.tex_scale > 0.0f) { tc_tscale = rc.tex_scale; changed = true; }
                if (rc.has_glow) { tc_glow = rc.glow; changed = true; }
                if (changed) {
                    ColorSeg seg{};
                    seg.first = fl;
                    seg.start_of_change = rc.has_type ? fl : cc_start_of_change;
                    seg.color1 = tc_c1;
                    seg.color2 = tc_c2;
                    seg.type = tc_type;
                    seg.pulse = tc_pulse;
                    seg.style = static_cast<uint8_t>(tc_style);
                    seg.anim_dur = tc_dur;
                    seg.pulse_len = tc_plen;
                    seg.tex_index = tc_tex;
                    seg.tex_scale = tc_tscale;
                    seg.glow = tc_glow;
                    out.color_segs.push_back(seg);
                    tile_seg = static_cast<uint32_t>(out.color_segs.size());
                }
            }
            rc_i++;
        }
        while (hd_i < hides.size() && hides[hd_i].floor < fl) hd_i++;
        while (hd_i < hides.size() && hides[hd_i].floor == fl) {
            const auto& hd = hides[hd_i];
            if (hd.has_hide_icon) cur_hide_icon = hd.hide_icon;
            hd_i++;
        }

        // 6.573：ScaleRadius 的几何照 scnGame.cs:639 的 `zero` 累积偏移：
        //   zero += (sin e, cos e) * (-(s - 1))，e 是本砖 entry 方向。
        //   原版是 (sin,cos) 配 90-a 角度口径，我方是 (cos,sin) 配 a 口径，最终矢量相同。
        //   s=1 时增量为 0；s>1 本砖沿来向回退 (s-1) 格，并且这个回退一直传到后面所有砖。
        if (cur_radius_scale != 1.0f) {
            const double e_rad = entry_deg * (PI / 180.0);
            const double back = -(static_cast<double>(cur_radius_scale) - 1.0);
            scale_off_x += std::cos(e_rad) * back;
            scale_off_y += std::sin(e_rad) * back;
        }

        const bool is_mid = this_is_mid;  // 6.648：与 Pause/FreeRoam 门控共用同一个判断
        const double exit_deg = (i < N)
            ? (is_mid ? entry_deg : raw_angles[i])
            : wrap360_pos(entry_deg + 180.0);
        const double cur_start_deg = (planets == 3 && !prev_is_mid)
            ? wrap360_pos(entry_deg + (sign == 1 ? -60.0 : 60.0))
            : entry_deg;

        // SRC: scnGame.cs:1161-1166 —— FreeRoam 额外拍数 = max(ang_beats, duration - ang_beats)
        while (fr_i < freeroams.size() && freeroams[fr_i].floor < fl) fr_i++;
        while (fr_i < freeroams.size() && freeroams[fr_i].floor == fl) {
            const double d = freeroams[fr_i].duration_beats;
            // 6.697：原版门控只判 `nextfloor != null && duration >= 2`（scnGame.cs:1162），**不判 midspin**；
            //   extraBeats = max(angleLength/π, duration − angleLength/π)（:1164-1166）。而 midspin 砖的
            //   angleLength = 0（dt=0，scrLevelMaker.cs:628-631）⇒ midspin 上 ang_beats 取 0，
            //   不是旧代码把退化角兜成 360° 得到的 2。
            if (i < N && d >= 2.0) {
                double deg_fr = (sign == 1)
                    ? wrap360_pos(cur_start_deg - exit_deg)
                    : wrap360_pos(exit_deg - cur_start_deg);
                if (!is_mid && deg_fr <= 1e-4) deg_fr = 360.0;
                const double ang_beats = is_mid ? 0.0 : deg_fr / 180.0;
                pause_beats += std::max(ang_beats, d - ang_beats);
                // 6.697：countdownTicks / angleCorrectionDir / 命中音 —— 原版就写在砖的同名字段上
                //   （scnGame.cs:1166-1173），与 Pause 共用，这里落到同一对 pause_ticks/pause_corr。
                // 6.716：scnGame.cs:1166-1171 无条件覆写非负 countdownTicks
                pause_ticks = std::max<int32_t>(0, freeroams[fr_i].countdown_ticks);
                pause_corr = freeroams[fr_i].angle_correction;
                fr_snd_on = freeroams[fr_i].snd_on;
                fr_snd_off = freeroams[fr_i].snd_off;
            }
            fr_i++;
        }

        const double old_bpm = bpm;
        double tile_bpm = bpm;
        if (sp_begin < sp_end) {
            bool has_nonzero_ao = false;
            for (size_t k = sp_begin; k < sp_end; ++k) {
                if (std::abs(setspeeds[k].angle_offset) > 1e-6) { has_nonzero_ao = true; break; }
            }
            if (!has_nonzero_ao) {
                for (size_t k = sp_begin; k < sp_end; ++k) {
                    if (setspeeds[k].is_mult) bpm *= setspeeds[k].val;
                    else if (setspeeds[k].val > 1e-6) bpm = setspeeds[k].val;
                    bpm = std::max(1e-6, bpm);
                }
                tile_bpm = bpm;
            } else {
                // SRC: scnGame.cs:1211-1267 —— 同砖带 angleOffset 的分段变速求等效 BPM
                //   6.728：原版用的是 floor7.entryangle（而非带 3 球 ±60° 偏移的 cur_start_deg）。
                double deg_this = (sign == 1)
                    ? wrap360_pos(entry_deg - exit_deg)
                    : wrap360_pos(exit_deg - entry_deg);
                if (deg_this <= 1e-4) deg_this = 360.0;
                std::vector<double> aos;
                aos.reserve(sp_end - sp_begin);
                for (size_t k = sp_begin; k < sp_end; ++k) aos.push_back(setspeeds[k].angle_offset);
                std::sort(aos.begin(), aos.end());
                aos.erase(std::unique(aos.begin(), aos.end(), [](double a, double b) { return std::abs(a - b) <= 1e-6; }), aos.end());

                // 这里的秒数是**乐谱秒**（pitch=1 口径）：最后折回等效 bpm，再由 sweep_step_ns 乘 pitch，
                // 所以只借 beat_s(bpm, 1.0) 这一式，不把 pitch 带进来。
                double total_s = (aos[0] / 180.0) * ho::time::beat_s(bpm, 1.0);
                double run_bpm = bpm;
                bool has_mid_ao = false;
                for (size_t idx = 0; idx < aos.size(); ++idx) {
                    const double ao = aos[idx];
                    const double next_ao = (idx + 1 < aos.size()) ? aos[idx + 1] : deg_this;
                    double seg_bpm = run_bpm;
                    bool last_is_bpm = false;
                    double last_bpm_val = seg_bpm;
                    for (size_t k = sp_begin; k < sp_end; ++k) {
                        if (std::abs(setspeeds[k].angle_offset - ao) <= 1e-6) {
                            last_is_bpm = (setspeeds[k].is_mult == 0);
                            if (last_is_bpm) last_bpm_val = setspeeds[k].val;
                        }
                    }
                    if (last_is_bpm && last_bpm_val > 1e-6) {
                        seg_bpm = last_bpm_val;
                    } else {
                        for (size_t k = sp_begin; k < sp_end; ++k) {
                            if (std::abs(setspeeds[k].angle_offset - ao) <= 1e-6) {
                                if (setspeeds[k].is_mult == 0) {
                                    if (setspeeds[k].val > 1e-6) seg_bpm = setspeeds[k].val;
                                } else {
                                    seg_bpm *= setspeeds[k].val;
                                }
                            }
                        }
                    }
                    seg_bpm = std::max(1e-6, seg_bpm);
                    total_s += ((next_ao - ao) / 180.0) * ho::time::beat_s(seg_bpm, 1.0);
                    if (ao > 0.0 && ao <= deg_this) has_mid_ao = true;
                    run_bpm = seg_bpm;
                }
                bpm = run_bpm;
                tile_bpm = (has_mid_ao && total_s > 1e-9)
                    ? std::max(1e-6, (60.0 / total_s) * (deg_this / 180.0))
                    : bpm;
            }
            if (old_bpm > 1e-6) {
                const double rel = (tile_bpm - old_bpm) / old_bpm;
                const double abs_rel = std::fabs(rel);
                if (abs_rel > 0.05) {
                    if (rel > 0.0) {
                        icons |= ICON_SPEED_UP;
                        if (abs_rel >= 1.05) icons |= ICON_SPEED_DOUBLE;
                    } else {
                        icons |= ICON_SPEED_DOWN;
                        if (1.0 - abs_rel <= 0.45) icons |= ICON_SPEED_DOUBLE;
                    }
                }
            }
        }

        Tile& t = out.tiles[i];
        t.x = base_x + vec2_x + scale_off_x;
        t.y = base_y + vec2_y + scale_off_y;
        t.bpm = sign * tile_bpm;
        t.t_ns = cur_t_ns;
        t.dt_ns = dt_ns;
        t.angle_deg = static_cast<float>(exit_deg);
        t.start_deg = static_cast<float>((i == 0) ? entry_deg : prev_start_deg);
        t.scale = static_cast<float>(tile_scale);
        t.opacity = static_cast<float>(tile_opacity);
        t.hold_tiles = 0.0f;
        t.hold_flags = 0;
        t.hold_length = -1;
        if (prev_hold_length >= 0) {
            t.hold_flags |= (prev_hold_length == 0) ? 2 : 4;
        }
        int32_t cur_hold_length = -1;
        double cur_hold_dist = 0.0;
        while (hl_i < holds.size() && holds[hl_i].floor < fl) hl_i++;
        if (hl_i < holds.size() && holds[hl_i].floor == fl && i < N && !is_mid && holds[hl_i].duration >= 0) {
            const auto& he = holds[hl_i];
            const double deg_moved = (sign == 1)
                ? wrap360_pos(entry_deg - exit_deg)
                : wrap360_pos(exit_deg - entry_deg);
            const bool is_degen = (deg_moved < 1e-3 || deg_moved > 360.0 - 1e-3);
            cur_hold_length = he.duration;
            cur_hold_dist = is_degen ? 0.0 : (static_cast<double>(he.duration * 2 + 1) * he.dist_mult);
            t.hold_length = static_cast<int16_t>(he.duration);
            t.hold_tiles = static_cast<float>(cur_hold_dist);
            if (he.landing_anim) t.hold_flags |= 1;
        }
        t.rot_deg = static_cast<float>(tile_rot);
        t.planets = planets;
        t.is_midspin = is_mid ? 1 : 0;
        t.icon_flags = icons;
        t.pivot_parity = plist[pidx];
        {
            const uint8_t p1_id = plist[(pidx + 1) % plen];
            const uint8_t p2_id = (plen == 3) ? plist[(pidx + 2) % 3] : 3u;
            t.planet_order = static_cast<uint8_t>(
                (p1_id & 0x3u) |
                ((p2_id & 0x3u) << 2) |
                ((mp_dead & 0x3u) << 4) |
                (mp_added ? 0x40u : 0u) |
                (prev_is_mid ? 0x80u : 0u));
        }
        t.track_color = tile_color;
        t.track_style = static_cast<uint8_t>(tile_style);
        t.hide_icon = cur_hide_icon;
        t.color_seg = tile_seg;
        t.chir = static_cast<int8_t>(sign);
        t.planet_ease = static_cast<uint8_t>(cur_planet_ease);
        t.planet_ease_parts = cur_planet_ease_parts;
        t.planet_ease_behavior = cur_planet_ease_behavior;
        t.icon_outline = tile_icon_outline;
        t.margin_scale = static_cast<float>(cur_margin_scale);
        t.stick_to_floor = tile_stick;
        t.radius_scale = cur_radius_scale;
        t.extra_beats = static_cast<float>(pause_beats);
        // 6.648：Pause 的 countdownTicks / angleCorrectionDir 逐砖落库（原版 floor.countdownTicks /
        //   floor.angleCorrectionType）。countdownTicks 由音频侧排"暂停末尾倒数击打"，
        //   angleCorrection 只是原版 cosmetic tween 的方向，本引擎连续模型里不做补正（见台账 6.648）。
        t.pause_ticks = pause_ticks;
        t.pause_corr = pause_corr;
        t.fr_snd_on = fr_snd_on;
        t.fr_snd_off = fr_snd_off;

        prev_exit_deg = exit_deg;
        prev_start_deg = cur_start_deg;
        prev_is_mid = is_mid;
        prev_bpm = tile_bpm;
        prev_sign = sign;
        prev_hold_length = cur_hold_length;
        prev_hold_dist = cur_hold_dist;
        prev_pause_beats = pause_beats;
    }

    out.total_duration_ns = cur_t_ns;

    // 6.758：构建 FreeRoam 2D 网格（scrLevelMaker.MakeFreeroamGrid / scnGame.cs:1161-1198 / scrController.UpdateFreeroam）
    if (!freeroams.empty()) {
        out.tile_freeroam_region.assign(out.tiles.size(), -1);
        for (const auto& fr : freeroams) {
            if (fr.floor < 0 || static_cast<size_t>(fr.floor) >= N || fr.duration_beats < 2.0) continue;
            const size_t fl = static_cast<size_t>(fr.floor);
            const Tile& tile = out.tiles[fl];
            const Tile& nxt = out.tiles[fl + 1];
            Chart::FreeRoamRegion reg{};
            reg.floor = fr.floor;
            reg.width = std::max<int32_t>(1, fr.width);
            reg.height = std::max<int32_t>(1, fr.height);
            reg.off_x = fr.off_x;
            reg.off_y = fr.off_y;
            reg.step = std::max(1e-4f, tile.radius_scale);
            reg.duration_beats = fr.duration_beats;
            reg.out_time = std::clamp(fr.out_time, 0.0, std::max(0.0, fr.duration_beats - 1.0));
            reg.out_ease = (fr.out_ease == EaseType::Unset) ? EaseType::InOutSine : fr.out_ease;
            reg.out_cam = fr.out_cam;

            const double origin_x = tile.x + static_cast<double>(reg.off_x) * static_cast<double>(reg.step);
            const double origin_y = tile.y + static_cast<double>(reg.off_y) * static_cast<double>(reg.step);
            reg.cells.resize(static_cast<size_t>(reg.width) * static_cast<size_t>(reg.height));
            for (int32_t gy = 0; gy < reg.height; ++gy) {
                for (int32_t gx = 0; gx < reg.width; ++gx) {
                    auto& cell = reg.cells[static_cast<size_t>(gy) * static_cast<size_t>(reg.width) + static_cast<size_t>(gx)];
                    cell.gx = gx;
                    cell.gy = gy;
                    cell.x = static_cast<float>(origin_x + static_cast<double>(gx) * static_cast<double>(reg.step));
                    cell.y = static_cast<float>(origin_y + static_cast<double>(gy) * static_cast<double>(reg.step));
                }
            }
            for (const auto& tw : freeroam_twirls) {
                if (tw.floor != fr.floor) continue;
                if (tw.x >= 0 && tw.x < reg.width && tw.y >= 0 && tw.y < reg.height) {
                    reg.cells[static_cast<size_t>(tw.y) * static_cast<size_t>(reg.width) + static_cast<size_t>(tw.x)].is_swirl = 1;
                }
            }
            for (const auto& rm : freeroam_removes) {
                if (rm.floor != fr.floor) continue;
                for (int32_t dy = 0; dy < rm.sy; ++dy) {
                    for (int32_t dx = 0; dx < rm.sx; ++dx) {
                        const int32_t cx = rm.x + dx;
                        const int32_t cy = rm.y + dy;
                        if (cx >= 0 && cx < reg.width && cy >= 0 && cy < reg.height) {
                            reg.cells[static_cast<size_t>(cy) * static_cast<size_t>(reg.width) + static_cast<size_t>(cx)].removed = 1;
                        }
                    }
                }
            }
            for (const auto& wn : freeroam_warnings) {
                if (wn.floor != fr.floor) continue;
                if (wn.x >= 0 && wn.x < reg.width && wn.y >= 0 && wn.y < reg.height) {
                    reg.cells[static_cast<size_t>(wn.y) * static_cast<size_t>(reg.width) + static_cast<size_t>(wn.x)].is_warning = 1;
                }
            }

            const int32_t sgx = -reg.off_x;
            const int32_t sgy = -reg.off_y;
            if (sgx >= 0 && sgx < reg.width && sgy >= 0 && sgy < reg.height) {
                const auto& scell = reg.cells[static_cast<size_t>(sgy) * static_cast<size_t>(reg.width) + static_cast<size_t>(sgx)];
                if (!scell.removed) {
                    reg.start_gx = sgx;
                    reg.start_gy = sgy;
                }
            }

            const double beat_s_fl = ho::time::beat_s(tile.bpm, pitch_mul);
            reg.enter_ns = tile.t_ns;
            reg.exit_end_ns = nxt.t_ns;
            const int64_t early_ns = static_cast<int64_t>(std::llround(beat_s_fl * reg.out_time * 1e9));
            reg.exit_start_ns = std::max<int64_t>(reg.enter_ns, reg.exit_end_ns - early_ns);
            reg.exit_move_dur_ns = static_cast<int64_t>(std::llround(beat_s_fl * reg.out_time * 0.5 * 1e9));
            const double exit_rad = static_cast<double>(tile.angle_deg) * (PI / 180.0);
            reg.end_x = nxt.x - static_cast<double>(nxt.radius_scale) * std::cos(exit_rad);
            reg.end_y = nxt.y - static_cast<double>(nxt.radius_scale) * std::sin(exit_rad);

            out.tile_freeroam_region[fl] = static_cast<int32_t>(out.freeroam_regions.size());
            out.freeroam_regions.push_back(std::move(reg));
        }
    }

    if (EngineConfig::get().tdbg) {
        for (size_t i = 0; i < out.tiles.size(); ++i)
            std::fprintf(stderr, "[Tdbg] %zu t=%.3f dt=%.3f x=%.3f y=%.3f pe=%u pparts=%d pbeh=%u ms=%.3f\n", i,
                         out.tiles[i].t_ns / 1e9, out.tiles[i].dt_ns / 1e9, out.tiles[i].x, out.tiles[i].y,
                         static_cast<unsigned>(out.tiles[i].planet_ease),
                         static_cast<int>(out.tiles[i].planet_ease_parts),
                         static_cast<unsigned>(out.tiles[i].planet_ease_behavior),
                         static_cast<double>(out.tiles[i].margin_scale));
        std::fprintf(stderr, "[Tdbg] countdown=%.3f total=%.3f n=%zu\n",
                     out.countdown_ns / 1e9, out.total_duration_ns / 1e9, out.tiles.size());
    }

    // 6.310 试过按原版"补第 11 块独立门地板"，**已回退**：
    //   实测原版 Mod dumptimes = floors 11、entryTime 0,4,5,…,13 —— 那是"起始砖(pad) + 10 个角度砖"，
    //   第 11 块是**门**但位置是 x=15.0（世界），时间 13.0；我方缺的是**开头那块 pad**（起始砖 0%），
    //   不是结尾少一块。硬在结尾 append 一块的实测后果：门不再绘制（rails 到 10.0 之外），
    //   总时长被推到 14.0（比原版多一拍），所以撤掉。补齐顺序应为：先做起始砖 → 再把门放到 x=15.0。

    // ---------- 砖块出现/消失动画区间 ----------
    // 照原版 scnGame L321-326 / L466-483 / L666-670 的状态机：
    //   状态从事件砖一直延续到下一个 AnimateTrack 之前；beatsAhead/behind 在事件处
    //   乘 (本砖速度/事件速度) 换成 tile 数、再乘本砖拍长，化简 == beats * 事件拍长。
    //   flag_ap 复刻原版 flag2：事件里没写 trackAnimation 时用"上一次事件的速度"换算。
    if (!out.tiles.empty() && (!raw_anims.empty() || out.settings.track_animation ||
                               out.settings.track_disappear_animation)) {
        const size_t N2 = out.tiles.size();
        std::stable_sort(raw_anims.begin(), raw_anims.end(),
                         [](const RawAnimEv& a, const RawAnimEv& b) { return a.floor < b.floor; });
        uint8_t cur_ap = out.settings.track_animation;
        uint8_t cur_dp = out.settings.track_disappear_animation;
        float cur_ba = static_cast<float>(out.settings.track_beats_ahead);
        float cur_bb = static_cast<float>(out.settings.track_beats_behind);
        bool flag_ap = true;
        double bpm_lvl = std::abs(out.settings.bpm);
        if (bpm_lvl < 1e-6) bpm_lvl = 100.0;
        double bpm6 = bpm_lvl, bpm5 = bpm_lvl;   // 事件速度 / 上一次事件速度
        int32_t seg_first = -1;
        uint8_t s_ap = 0, s_dp = 0;
        float s_ba = 0.0f, s_bb = 0.0f;
        int64_t s_beat_ev = 0;
        auto push_seg = [&](int32_t last) {
            if (seg_first < 0 || last < seg_first || (!s_ap && !s_dp)) return;
            AnimSeg g{};
            g.first = seg_first;
            g.last = last;
            g.beat_ev_ns = s_beat_ev;
            g.beats_ahead = s_ba;
            g.beats_behind = s_bb;
            g.type_appear = s_ap;
            g.type_disp = s_dp;
            out.anim_segs.push_back(g);
        };
        size_t ei = 0;
        for (size_t i = 0; i < N2; ++i) {
            bool changed = false;
            while (ei < raw_anims.size()) {
                int32_t fl = raw_anims[ei].floor;
                if (fl < 0) fl = 0;
                if (static_cast<size_t>(fl) != i) break;
                const RawAnimEv& ev = raw_anims[ei];
                if (ev.has_ap) { cur_ap = ev.ap; cur_ba = ev.ba; }
                if (ev.has_dp) { cur_dp = ev.dp; cur_bb = ev.bb; }
                flag_ap = (ev.has_ap != 0);
                double ev_bpm = std::abs(out.tiles[i].bpm);
                if (ev_bpm < 1e-6) ev_bpm = bpm_lvl;
                bpm5 = bpm6;
                bpm6 = ev_bpm;
                changed = true;
                ++ei;
            }
            if (i == 0 || changed) {
                push_seg(static_cast<int32_t>(i) - 1);
                seg_first = static_cast<int32_t>(i);
                s_ap = cur_ap; s_dp = cur_dp; s_ba = cur_ba; s_bb = cur_bb;
                const double ref = flag_ap ? bpm6 : bpm5;
                // 6.640：动画段的拍长也是**真实时间**（要跟 t_ns/now 比），必须含 pitch ——
                //   旧式 `60e9/ref` 少了 pitch，pitch != 100% 时 appear/disappear 的 lead 与 dur
                //   会按 1/pitch 缩放错，而砖时轴与 MoveTrack 时长都含 pitch。
                s_beat_ev = (ref > 1e-6) ? static_cast<int64_t>(ho::time::beat_ns(ref, pitch_mul)) : 0;
            }
        }
        push_seg(static_cast<int32_t>(N2) - 1);
    }

    // 6.744：收编判定按**事件起始砖**（scnGame.cs:1022 `floor2 = @event.floor`，:1060/:1073 都用它；
    //   展开循环里 num35 已经换成目标砖，判定仍对起始砖）。先把 origin_floor 记成 clamp 后的原始 floor，
    //   再按原版九槽建好 cond_owned —— 这样 expand_vec 能查到"这条事件会不会被原版在 num=0 处 break"。
    {
        const size_t nt = out.tiles.size();
        auto clamp_fl = [&](int32_t f) -> int32_t {
            if (f < 0) return 0;
            if (static_cast<size_t>(f) >= nt) return static_cast<int32_t>(nt) - 1;
            return f;
        };
        auto stamp_origin = [&](auto& vec) {
            for (auto& ev : vec) ev.origin_floor = clamp_fl(ev.floor);
        };
        stamp_origin(raw_cams); stamp_origin(raw_flashes); stamp_origin(raw_shakes);
        stamp_origin(raw_blooms); stamp_origin(raw_moves); stamp_origin(raw_recolors);
        stamp_origin(raw_filters); stamp_origin(raw_move_decos); stamp_origin(raw_bgs);
        stamp_origin(raw_screen_tiles); stamp_origin(raw_halls); stamp_origin(raw_sounds);
        stamp_origin(raw_scrolls); stamp_origin(raw_fps); stamp_origin(raw_emitparticles);
        stamp_origin(raw_set_texts); stamp_origin(raw_set_objects); stamp_origin(raw_hudtexts);
        stamp_origin(raw_setparticles); stamp_origin(raw_inputs);
        stamp_origin(raw_scale_planets); stamp_origin(raw_scale_radii); stamp_origin(raw_checks);
        chart_build_cond_owned(out, raw_conds);
    }

    // Expand RepeatEvents (both Beat and Floor modes)
    // 6.745：按原版字典语义展开（scnGame.cs:970-1085）——
    //   ① 字典 key = (RepeatEvents.floor, RepeatEvents.tag 按单个空格切出的每个 token)，同砖同 token 后写覆盖先写；
    //      `tag` 缺键 schema 默认 ""，C# `"".Split(" ")` 是一个空 token `""` ⇒ 空 tag 的 RepeatEvents
    //      会重复**同砖所有 eventTag 也为空**的事件（23 类带 eventTag schema 里未打 tag 的那些）；
    //   ② 取参数时按事件 eventTag 的 token 顺序（同样 Split(" ")，空串 → 一个空 token）找**第一个**存在于字典的
    //      token，命中即 break ⇒ 一条事件最多被一组参数展开一次。旧实现逐条 rep 各展开一遍，多条 rep 同时命中
    //      同一事件时会多生成副本；同砖同 token 两条 rep 旧实现也会都展开（原版只有后者生效）；
    //   ③ 没有 eventTag schema 的事件（Checkpoint / ScaleRadius / SetHitsound …，TryGet 失败）不参与 ——
    //      由"只对带 event_tag 的表调用 expand_vec"保证；ScaleRadius 仍因 soloTypes 不展开（6.743）。
    if (!raw_repeats.empty()) {
        struct RepParams {
            int32_t repetitions; double interval; bool exec_cur; int32_t gap_length; bool is_floor; int32_t floor;
        };
        std::unordered_map<int32_t, std::unordered_map<std::string, RepParams>> rep_dict;
        auto split_sp = [](const std::string& s) {
            std::vector<std::string> toks;
            size_t p = 0;
            while (true) {
                const size_t sp = s.find(' ', p);
                if (sp == std::string::npos) { toks.push_back(s.substr(p)); break; }
                toks.push_back(s.substr(p, sp - p));
                p = sp + 1;
            }
            return toks;
        };
        for (const auto& rep : raw_repeats) {
            for (const auto& tok : split_sp(rep.tag)) {
                rep_dict[rep.floor][tok] = RepParams{rep.is_floor ? rep.floor_count : rep.repetitions,
                                                     rep.interval, rep.exec_cur != 0,
                                                     rep.gap_length, rep.is_floor != 0, rep.floor};
            }
        }
        // 6.723：仅当存在 Floor 模式且 executeOnCurrentFloor==false 时惰性计算 entryBeat
        std::vector<double> entry_beats;
        bool need_eb = false;
        for (const auto& rep : raw_repeats) {
            if (rep.is_floor && !rep.exec_cur) { need_eb = true; break; }
        }
        if (need_eb) {
            entry_beats.resize(N + 1, 0.0);
            entry_beats[0] = -1.0;
            double acc_b = 0.0;
            for (size_t j = 1; j <= N; ++j) {
                entry_beats[j] = acc_b;
                if (j < N) {
                    const double bj = ho::time::beat_ns(std::abs(out.tiles[j].bpm), pitch_mul);
                    if (bj > 1e-6) acc_b += static_cast<double>(out.tiles[j + 1].dt_ns) / bj;
                }
            }
        }
        auto expand_vec = [&](auto& vec) {
            const size_t orig_sz = vec.size();
            for (size_t i = 0; i < orig_sz; ++i) {
                // SetHitsound 与 PlaySound 共用 raw_sounds；SetHitsound 原版无 eventTag schema，空 tag RepeatEvents 不得误展开
                if constexpr (requires { vec[i].is_play_sound; }) {
                    if (!vec[i].is_play_sound) continue;
                }
                // 6.745：先拷出标量 —— push_back 会让 vec[i] 的引用失效（Floor 分支循环里还要用源砖号）
                const int32_t ev_floor = vec[i].floor;
                const int32_t ev_origin = vec[i].origin_floor;
                const std::string ev_tag = vec[i].event_tag;
                const auto fit = rep_dict.find(ev_floor);
                if (fit == rep_dict.end()) continue;
                const RepParams* ent = nullptr;
                for (const auto& tok : split_sp(ev_tag)) {
                    const auto hit = fit->second.find(tok);
                    if (hit != fit->second.end()) { ent = &hit->second; break; }
                }
                if (!ent) continue;
                // 6.744：被条件槽收编（起始砖 + 整串 tag）⇒ 原版在 num=0 那次 ApplyEvent 后直接 break
                //   （scnGame.cs:1079-1083），后续副本根本不创建。只留原来那条（后续 runtime 打 manual_only）。
                if (out.cond_owns(ev_origin, ev_tag)) continue;
                if (ent->is_floor) {
                    const int32_t cnt = std::clamp(ent->repetitions, 0, static_cast<int32_t>(N));   // RepParams.repetitions 对 Floor 模式存的是 floorCount
                    const int32_t step = ent->gap_length;
                    const int32_t src_fl = std::clamp<int32_t>(ev_floor, 0, static_cast<int32_t>(N));
                    for (int32_t r = 1; r <= cnt; ++r) {
                        const int32_t dst_fl = ev_floor + r * step;
                        if (dst_fl > static_cast<int32_t>(N)) break;
                        if (dst_fl < 0) break;
                        auto copy = vec[i];
                        if (ent->exec_cur) {
                            copy.floor = dst_fl;
                        } else {
                            copy.angle_offset += (entry_beats[static_cast<size_t>(dst_fl)] -
                                                  entry_beats[static_cast<size_t>(src_fl)]) * 180.0;
                        }
                        vec.push_back(std::move(copy));
                    }
                } else {
                    // SRC: scnGame.cs:1048-1054 Beat 模式：`num33 * (float)num * 180f`（num = 1..repetitions）
                    // 6.723：取消 4096 硬上限，禁止人为截断
                    const int32_t cnt = std::max<int32_t>(0, ent->repetitions);
                    for (int32_t r = 1; r <= cnt; ++r) {
                        auto copy = vec[i];
                        copy.angle_offset += static_cast<double>(r) * ent->interval * 180.0;
                        vec.push_back(std::move(copy));
                    }
                }
            }
        };
        expand_vec(raw_cams);
        expand_vec(raw_flashes);
        expand_vec(raw_shakes);
        expand_vec(raw_blooms);
        expand_vec(raw_moves);
        expand_vec(raw_recolors);
        expand_vec(raw_filters);
        expand_vec(raw_move_decos);
        expand_vec(raw_bgs);
        expand_vec(raw_screen_tiles);
        expand_vec(raw_halls);
        expand_vec(raw_sounds);
        expand_vec(raw_scrolls);
        expand_vec(raw_fps);
        expand_vec(raw_emitparticles);   // 6.735：EmitParticle 带 eventTag，原版 RepeatEvents 同样展开
        // 6.736：补齐其余带 eventTag 的事件类型（原版 scnGame.cs:1023-1062 对带 eventTag 的事件统一展开）。
        // 6.743：覆盖面改为 21/22 —— ScaleRadius 是被排除的那一个：它属原版 soloTypes
        //   （EditorConstants.cs:247），scnGame.cs:1056 在展开内层循环里对 soloTypes 直接 break，
        //   即只执行 num=0 那一份、不随 RepeatEvents 复制。原先 expand_vec(raw_scale_radii) 会多展开。
        expand_vec(raw_set_texts);
        expand_vec(raw_set_objects);
        expand_vec(raw_hudtexts);
        expand_vec(raw_setparticles);
        expand_vec(raw_inputs);
        expand_vec(raw_scale_planets);
        if (!std::is_sorted(raw_cams.begin(), raw_cams.end(), cmp_floor)) std::stable_sort(raw_cams.begin(), raw_cams.end(), cmp_floor);
    }

    // 6.743：本层不再做条件收编门控（6.736 的 gate_vec 已整体删除）。
    //   SRC: scnGame.cs:1060-1083 —— 收编判定是**整串**相等（`GetString("eventTag") == 槽值`），
    //   不看空格分隔多值；noneTags 共 6 个（RDUtils.cs:25），空槽才回落 hitTag/barelyTag/missTag。
    //   gate_vec 走的是 has_tag_token（逐 token 匹配）+ none 只认 2 值 + 漏 perfect 槽，
    //   与 chart_events.cpp 的 cond_owns 双套并存且口径不同 ⇒ 唯一口径留给 cond_owns。


    {
        ChartRawEvents raws{
hides, raw_cams, raw_flashes, raw_shakes, raw_bgs, raw_setparticles, raw_emitparticles, raw_blooms, raw_fps, raw_scale_planets, raw_scale_radii, raw_moves, raw_recolors, raw_filters, raw_screen_tiles, raw_halls, raw_move_decos, raw_repeats, raw_scrolls, raw_conds, raw_inputs, raw_sounds, raw_holdsounds, raw_dims, raw_taps, raw_icons, raw_hudtexts, raw_set_texts, raw_set_objects, raw_checks, raw_autoplays
};
        chart_build_runtime_events(out, raws, pitch_mul);
    }

    out.parse_ms = static_cast<double>(ho::time::now_ns() - t_start_ns) * 1e-6;
    load_log("JSON 解析 + 摆砖完成: %llu 砖, %.2f s 时长, 用时 %.0f ms",
             static_cast<unsigned long long>(out.tiles.size()),
             static_cast<double>(out.total_duration_ns) / 1e9, out.parse_ms);

    {
        const int64_t t_blk_ns = ho::time::now_ns();
        build_tile_blocks(out);
        load_log("砖块分块索引: %zu 块, 用时 %.0f ms", out.tile_blocks.size(),
                 static_cast<double>(ho::time::now_ns() - t_blk_ns) * 1e-6);
    }
    load_uv2off_sidecar(adofai_path, out);   // 6.483
    dump_tile_times(out);
    return true;
}
