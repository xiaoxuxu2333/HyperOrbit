# -*- coding: utf-8 -*-
"""合成滤镜绘制顺序（原版 OnRenderImage 链序真值）。

为什么需要它
------------
原版滤镜不是"按谱面事件顺序"上屏，也不是"按滤镜类型编号"排；它是**相机 GameObject 上
组件的物理顺序**（Unity 对 OnRenderImage 按组件顺序串行调用，每支只吃上游 RT）。
两段结构（2026-12-20 两次 OrbitProbe 实测，见文末"取证"）：

  1) 预制体固定段：
     Foreground = 主相机 `Camera`，51 个组件，顺序固定（不随谱面变）；
     Background = `BGMovingCam`，12 个组件，顺序固定。
     VideoBloom(32) / ScreenTile(34) / ScreenScroll(35) 都嵌在这一段中间。
  2) 高级滤镜动态段：
     `ffxSetFilterAdvancedPlus.Decode → Setup()` 在**谱面加载时**对目标相机
     `AddComponent`，Unity 追加到组件表末尾 ⇒ 顺序 = 谱面 actions 的**文件顺序**
     （同类只加一次，首现定位）。BGMovingCam 同理，从 13 号位开始追加。

本工具做的事
------------
  * 读 **src\\filter_order.h**（引擎侧的顺序管理器）拿到两张预制体表、legacy 映射、
    回采型名单——顺序只存那一份，这里不另抄；
  * 解析 .adofai，算每个 floor 的时刻（bpm / planetSpeed / countdown）；
  * 按上面两段模型算出任意时刻两条相机链的**有序 pass 表**；
  * 给整条谱面的"链序变化时间线"；
  * 画链序示意图（PNG）；
  * 与 OrbitProbe 现场 dump 的 `## cameraComponents` 对拍（--diff）。

用法
----
  python tools\\filter_order.py --chart charts\\filters\\smx\\smx_combo.adofai --t 13.5
  python tools\\filter_order.py --chart ... --floor 10          # 按砖号，最准
  python tools\\filter_order.py --chart ... --timeline
  python tools\\filter_order.py --chart ... --floor 10 --png temp\\order.png
  python tools\\filter_order.py --chart ... --diff temp\\fo_smx\\o_13_50_at13_508_filters.txt
  python tools\\filter_order.py --chart ... --list-events

事件时刻 = 砖 entryTime + angleOffset/180 × 砖时长（ffxPlusBase.SetStartTime 真值）；
砖时长按 scrMisc.GetTimeBetweenAngles：60/bpm/speed，speed = bpm/settings.bpm，
countdown 取 (countdownTicks-1) 拍（scrLevelMaker.CalculateFloorEntryTimes）。
这是**谱面时间轴**，与探针 song_t 差一个 offset/加载量；要精确对齐用 --floor。

取证（写死表之前必须能复现）
----------------------------
  grayscale 谱（无任何高级事件）→ 主相机只有 51 个组件，证明高级组件不是预制体自带：
    run_probe.ps1 -OutDir fo_gray -Chart charts\\filters\\one\\grayscale.adofai -Start 0 -Shots 1.5
  smx_combo（8 支同时开）→ 52..55 = WSH / Chromatical2 / Blur_Movie / Dream2，
    与 make_smx_combo.py 的 actions 文件顺序一致，证明"追加序 = 事件文件序"：
    run_probe.ps1 -OutDir fo_smx -Chart charts\\filters\\smx\\smx_combo.adofai -Start 0 -Shots 13.5
"""
import argparse
import io
import json
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# ---------------------------------------------------------------- 真值表

# ---- 真值表不在这里另存一份：直接读引擎侧管理器 src\filter_order.h ----
HEADER_PATH = os.path.join(ROOT, 'src', 'filter_order.h')


def load_tables(path=None):
    """从 filter_order.h 解析两张预制体表 + legacy 映射 + 回采型名单。

    顺序只在管理器里存一份：改表就改 src\\filter_order.h，工具自动跟着变。
    """
    import re
    path = path or HEADER_PATH
    if not os.path.exists(path):
        sys.exit('找不到顺序管理器：%s' % path)
    src = io.open(path, encoding='utf-8').read()

    def block(name):
        m = re.search(r'%s\[\]\s*=\s*\{(.*?)\n\};' % re.escape(name), src, re.S)
        if not m:
            sys.exit('filter_order.h 里找不到 %s[]，管理器结构被改过？' % name)
        return m.group(1)

    def entries(name):
        rows = re.findall(r'\{\s*"([^"]+)"\s*,\s*(\d+)\s*,', block(name))
        return sorted((int(s), c) for c, s in rows)

    fg = entries('kFg')
    bg = entries('kBg')
    legacy = re.findall(r'\{\s*"([^"]+)"\s*,\s*"([^"]+)"\s*\}', block('kLegacyMap'))
    split = re.findall(r'"([^"]+)"', block('kSplitClasses'))

    if len(fg) != 48 or len(bg) != 9:
        sys.exit('filter_order.h 表项数异常：kFg=%d kBg=%d（应为 48/9）' % (len(fg), len(bg)))
    if len(legacy) < 40:
        sys.exit('legacy 映射只有 %d 条，疑似被截断' % len(legacy))
    for tbl, nm in ((fg, 'kFg'), (bg, 'kBg')):
        slots = [s for s, _ in tbl]
        if slots != sorted(slots) or len(set(slots)) != len(slots):
            sys.exit('%s 的 slot 不单调或有重复' % nm)
    return fg, bg, legacy, split


BASE_FG, BASE_BG, _LEGACY_ROWS, SPLIT_CLASSES = load_tables()
LEGACY_FILTERS = [n for n, _ in _LEGACY_ROWS]   # 顺序 = Filter enum 顺序（header 按 enum 排）
LEGACY_MAP = dict(_LEGACY_ROWS)

# 不是图像效果 pass 的组件（占组件位但不跑 OnRenderImage）
NON_POST = {'FallingPetals', 'scrMatchCameraSize', 'Note', 'ScreenOverlay'}

# 参考分组（docs\后处理Blit链架构方案.md §2.1.1；'?' = 该文档未归类）
GROUP = {}
for _n in [
    'CameraFilterPackLegacy_Color_GrayScale', 'CameraFilterPackLegacy_Color_Sepia',
    'CameraFilterPackLegacy_Color_Invert', 'CameraFilterPackLegacy_Color_Contrast',
    'CameraFilterPackLegacy_TV_Posterize', 'CameraFilterPack_Colors_Brightness',
    'CameraFilterPack_Colors_BleachBypass', 'CameraFilterPack_Colors_RgbClamp',
    'CameraFilterPack_Colors_Adjust_FullColors', 'CameraFilterPack_Colors_NewPosterize',
    'CameraFilterPack_Color_YUV', 'CameraFilterPack_Colors_HSV',
    'CameraFilterPack_Colors_DarkColor', 'CameraFilterPack_TV_Old_Movie_2',
    'CameraFilterPack_Drawing_Comics', 'CameraFilterPack_FX_8bits_gb',
    'CameraFilterPack_FX_Glitch2', 'CameraFilterPack_Color_Switching',
    'CameraFilterPack_Colors_Threshold', 'CameraFilterPack_Glow_Glow',
    'CameraFilterPack_Glow_Glow_Color', 'CameraFilterPack_Color_Noise',
    'CameraFilterPack_Color_BrightContrastSaturation', 'CameraFilterPack_FX_ZebraColor',
    'CameraFilterPackLegacy_FX_Funk', 'CameraFilterPack_FX_Spot',
]:
    GROUP[_n] = 'A'
for _n in [
    'CameraFilterPackLegacy_Color_Chromatic_Aberration', 'CameraFilterPack_Distortion_Heat',
    'CameraFilterPack_Distortion_BigFace', 'CameraFilterPack_Distortion_Lens',
    'CameraFilterPack_TV_Videoflip', 'CameraFilterPack_Distortion_Flush',
    'CameraFilterPack_FX_Dot_Circle', 'CameraFilterPack_Fly_Vision',
    'CameraFilterPack_FX_Mirror', 'CameraFilterPackLegacy_Light_Water2',
    'CameraFilterPack_TV_80', 'CameraFilterPack_Atmosphere_Rain',
    'CameraFilterPack_TV_Chromatical2', 'CameraFilterPack_TV_Chromatical',
    'CameraFilterPack_Real_VHS', 'CameraFilterPack_Distortion_Dream2',
    'CameraFilterPack_Distortion_Flag', 'CameraFilterPack_TV_VHS',
    'CameraFilterPack_Distortion_Dream', 'CameraFilterPack_FX_Scan',
    'CameraFilterPack_FX_Grid', 'CameraFilterPack_TV_Rgb',
    'CameraFilterPack_Vision_Tunnel', 'CameraFilterPack_Distortion_Dissipation',
    'CameraFilterPack_TV_Distorted', 'CameraFilterPack_FX_Psycho',
    'CameraFilterPack_FX_EarthQuake', 'CameraFilterPack_EXTRA_Rotation',
]:
    GROUP[_n] = 'B'
for _n in [
    'CameraFilterPack_Blur_Movie', 'CameraFilterPackLegacy_Blur_Blurry',
    'CameraFilterPackLegacy_Blur_GaussianBlur', 'CameraFilterPackLegacy_Blur_Focus',
    'CameraFilterPack_Blur_Radial', 'CameraFilterPack_Blur_Radial_Fast',
    'CameraFilterPackLegacy_Sharpen_Sharpen', 'CameraFilterPackLegacy_Edge_Neon',
    'CameraFilterPack_Edge_Edge_filter', 'CameraFilterPackLegacy_Edge_BlackLine',
    'CameraFilterPack_Edge_Sigmoid', 'CameraFilterPack_Blur_BlurHole',
    'CameraFilterPack_Blur_Noise', 'CameraFilterPack_Blur_Dithering2x2',
    'CameraFilterPack_Drawing_Lines', 'CameraFilterPack_Drawing_Toon',
    'CameraFilterPack_Drawing_Laplacian', 'CameraFilterPack_Blur_Tilt_Shift_Hole',
]:
    GROUP[_n] = 'C'
for _n in [
    'VideoBloom', 'ScreenTile', 'ScreenScroll', 'CameraFilterPackLegacy_Noise_TV',
    'CameraFilterPack_AAA_SuperComputer', 'CameraFilterPack_TV_ARCADE',
    'CameraFilterPack_Noise_TV_2', 'CameraFilterPack_Noise_TV_3',
    'CameraFilterPack_Atmosphere_Snow_8bits', 'CameraFilterPackLegacy_Blizzard',
]:
    GROUP[_n] = 'D'


class Chain(object):
    """一台相机的组件链。slots 是 (slot, name) 有序表。"""

    def __init__(self, cam_name, base):
        self.cam = cam_name
        self.slots = list(base)
        self.known = {n for _, n in base}
        self.next_slot = (max(s for s, _ in base) + 1) if base else 1
        self.base_count = len(base)

    def ensure(self, name):
        """对应 AddComponent：不存在就追加到末尾。"""
        if name in self.known:
            return
        self.slots.append((self.next_slot, name))
        self.known.add(name)
        self.next_slot += 1

    def slot_of(self, name):
        for s, n in self.slots:
            if n == name:
                return s
        return None

    def order(self):
        return [n for _, n in self.slots]


# ---------------------------------------------------------------- 谱面时间

def floor_times(data, bpm_settle=True):
    """{floor: entryTime 秒}，按 scrLevelMaker.CalculateFloorEntryTimes 的骨架：

        entryTime[1] = crotchetAtStart * (countdownTicks-1) + tileTime(1)
        entryTime[N+1] = entryTime[N] + tileTime(N)
        tileTime = (Δangle/π) * (60/bpm) / speed      # scrMisc.GetTimeBetweenAngles
        speed    = bpm / settings.bpm                 # scnGame.cs:1255

    简化：每砖按 180° 计（忽略 midSpin / hold / multiplanet），已足够排序与时序定位；
    精确到帧请用 --floor 或直接对拍探针 dump。
    """
    st = data.get('settings', {}) or {}
    base_bpm = float(st.get('bpm', 100) or 100)
    crotchet0 = 60.0 / base_bpm
    ticks = float(st.get('countdownTicks', 4) or 4)

    actions = data.get('actions', []) or []
    bpm_at = {}
    for a in actions:
        if a.get('eventType') != 'SetSpeed':
            continue
        f = int(a.get('floor', 0))
        v = a.get('beatsPerMinute', a.get('bpm'))
        if v is not None:
            bpm_at[f] = ('bpm', float(v))
        elif a.get('bpmMultiplier') is not None:
            bpm_at[f] = ('mul', float(a['bpmMultiplier']))

    tiles = data.get('angleData') or data.get('pathData') or []
    last_floor = max([int(a.get('floor', 0)) for a in actions] + [len(tiles) + 1, 2])

    cur_bpm = base_bpm
    if 1 in bpm_at:
        kind, v = bpm_at[1]
        cur_bpm = v if kind == 'bpm' else cur_bpm * v
    speed = cur_bpm / base_bpm if bpm_settle else 1.0
    times = {1: crotchet0 * max(ticks - 1.0, 0.0) + (60.0 / cur_bpm) / max(speed, 1e-6)}

    for f in range(1, last_floor + 2):
        if f in bpm_at:
            kind, v = bpm_at[f]
            cur_bpm = v if kind == 'bpm' else cur_bpm * v
        speed = cur_bpm / base_bpm if bpm_settle else 1.0
        times[f + 1] = times[f] + (60.0 / cur_bpm) / max(speed, 1e-6)
    return times


# ---------------------------------------------------------------- 事件 → 组件

def legacy_component(val):
    if isinstance(val, str):
        if val in LEGACY_MAP:
            return LEGACY_MAP[val], val
        # 有些谱写的是组件类名
        for k, v in LEGACY_MAP.items():
            if v == val:
                return v, k
        return None, val
    if isinstance(val, int) and 0 <= val < len(LEGACY_FILTERS):
        name = LEGACY_FILTERS[val]
        return LEGACY_MAP[name], name
    return None, str(val)


def plane_of(a):
    p = a.get('plane', 'Foreground')
    if isinstance(p, str):
        return 'bg' if p.lower().startswith('back') else 'fg'
    return 'bg' if int(p) == 1 else 'fg'


def target_is_camera(a):
    t = a.get('targetType', 'Camera')
    if isinstance(t, str):
        return t.lower().startswith('cam')
    return int(t) == 0


class Model(object):
    def __init__(self, data):
        self.data = data
        self.times = floor_times(data)
        self.chains = {'fg': Chain('Camera', BASE_FG), 'bg': Chain('BGMovingCam', BASE_BG)}
        self.events = []          # 归一化事件
        self.warnings = []
        self._build()

    def _build(self):
        actions = self.data.get('actions', []) or []
        for idx, a in enumerate(actions):
            et = a.get('eventType', '')
            floor = int(a.get('floor', 0))
            tile = self.times.get(floor + 1, self.times.get(floor, 0.0)) - self.times.get(floor, 0.0)
            deg = float(a.get('angleOffset', 0) or 0)
            # ffxPlusBase.SetStartTime：entryTime + angleOffset/180 * 砖时长
            t = self.times.get(floor, 0.0) + (deg / 180.0) * tile
            ev = {'i': idx, 'floor': floor, 't': t, 'raw': a, 'kind': et}

            if et == 'SetFilter':
                comp, label = legacy_component(a.get('filter'))
                if comp is None:
                    self.warnings.append('floor %d: 未知 SetFilter %r' % (floor, a.get('filter')))
                    continue
                ev.update(cam='fg', comp=comp, label=label, enabled=bool(a.get('enabled', False)),
                          intensity=a.get('intensity'), disable_others=bool(a.get('disableOthers', False)),
                          duration=float(a.get('duration', 0) or 0), dyn=False, group='legacy')

            elif et == 'SetFilterAdvanced':
                if not target_is_camera(a):
                    ev.update(cam=None, comp=None, label=str(a.get('filter')), enabled=False,
                              disable_others=False, duration=0, dyn=False,
                              group='decoration-target(不进相机链)')
                else:
                    comp = str(a.get('filter', ''))
                    ev.update(cam=plane_of(a), comp=comp, label=comp, enabled=bool(a.get('enabled', False)),
                              intensity=a.get('filterProperties'), disable_others=bool(a.get('disableOthers', False)),
                              duration=float(a.get('duration', 0) or 0), dyn=True, group='advanced')

            elif et == 'Bloom':
                ev.update(cam='fg', comp='VideoBloom', label='Bloom', enabled=bool(a.get('enabled', False)),
                          intensity=a.get('intensity'), disable_others=False,
                          duration=float(a.get('duration', 0) or 0), dyn=False, group='bloom')

            elif et == 'ScreenTile':
                tile = a.get('tile') or [1, 1]
                on = not (float(tile[0]) == 1.0 and float(tile[1]) == 1.0)
                ev.update(cam='fg', comp='ScreenTile', label='ScreenTile', enabled=on,
                          intensity='tile=%s' % (tile,), disable_others=False,
                          duration=float(a.get('duration', 0) or 0), dyn=False, group='screentile')

            elif et == 'ScreenScroll':
                sc = a.get('scroll') or [0, 0]
                on = not (float(sc[0]) == 0.0 and float(sc[1]) == 0.0)
                ev.update(cam='fg', comp='ScreenScroll', label='ScreenScroll', enabled=on,
                          intensity='scroll=%s' % (sc,), disable_others=False,
                          duration=0.0, dyn=False, group='screenscroll')
            else:
                continue

            if ev.get('cam') and ev.get('comp') and ev.get('dyn'):
                # 加载期 Decode→Setup 就 AddComponent，追加序 = actions 文件序
                self.chains[ev['cam']].ensure(ev['comp'])
            self.events.append(ev)

    # ---- 状态推进
    def state_at(self, t):
        """返回 {cam: {comp: info}}，只含启用中的。阈值 t 为闭区间左端（>= 起始时刻）。"""
        state = {'fg': {}, 'bg': {}}
        for ev in self.events:
            if ev['t'] > t:
                continue
            if not ev.get('cam'):
                continue
            cam, comp = ev['cam'], ev['comp']
            if ev['enabled']:
                if ev['disable_others']:
                    self._disable_others(state[cam], cam, ev)
                info = state[cam].get(comp, {'since': ev['t'], 'n': 0})
                info['since'] = ev['t']
                info['n'] += 1
                info['intensity'] = ev.get('intensity')
                info['kind'] = ev['kind']
                state[cam][comp] = info
            else:
                state[cam].pop(comp, None)
        return state

    @staticmethod
    def _disable_others(bucket, cam, ev):
        # SetFilter.disableOthers 只清 filterToComp（legacy）；Advanced 只清 usedFilters（advanced）
        if ev['kind'] == 'SetFilter':
            for c in list(bucket):
                if c in LEGACY_MAP.values():
                    bucket.pop(c, None)
        elif ev['kind'] == 'SetFilterAdvanced':
            for c in list(bucket):
                if c.startswith('CameraFilterPack_') and not c.startswith('CameraFilterPackLegacy_'):
                    bucket.pop(c, None)

    def ordered(self, t):
        st = self.state_at(t)
        out = {'fg': [], 'bg': []}
        for cam in ('fg', 'bg'):
            for slot, name in self.chains[cam].slots:
                if name in st[cam]:
                    out[cam].append({'slot': slot, 'comp': name, 'info': st[cam][name]})
        return out


# ---------------------------------------------------------------- dump 解析 / 对拍

def parse_dump(path):
    cams, cur = {}, None
    with io.open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            line = line.rstrip('\n')
            if line.startswith('CAM '):
                cur = line.split()[1]
                cams[cur] = []
                continue
            if line.startswith('## '):
                cur = None
                continue
            if cur and line.startswith('  ') and ' en=' in line:
                body = line.strip()
                name = body.split(' en=')[0]
                en = body.split(' en=')[1].split()[0]
                cams[cur].append((name, en == 'True'))
    t = None
    with io.open(path, encoding='utf-8', errors='replace') as f:
        for line in f:
            if line.startswith('# song_t='):
                try:
                    t = float(line.split('=')[1])
                except ValueError:
                    pass
                break
    return cams, t


def is_filter(name):
    if name.startswith('CameraFilterPack'):
        return True
    return name in ('VideoBloom', 'ScreenTile', 'ScreenScroll', 'PolarScreen')


def parse_floor(dump_path):
    """从同目录 *_cam.txt 里取 PLANET ... floor=N（原版当前砖，最可靠的定位）。"""
    cam_path = dump_path.replace('_filters.txt', '_cam.txt')
    if not os.path.exists(cam_path):
        return None
    with io.open(cam_path, encoding='utf-8', errors='replace') as f:
        for line in f:
            if line.startswith('PLANET') and 'floor=' in line:
                try:
                    return int(line.split('floor=')[1].split()[0])
                except (IndexError, ValueError):
                    return None
    return None


def cmd_diff(model, dump_path):
    """只判**链序**：实测启用的那些组件，是否按我们算出的组件序排列。

    启用集合的差异单独打印（时间轴/angleOffset/时长的近似会造成集合差），不计 FAIL。
    """
    cams, t = parse_dump(dump_path)
    floor = parse_floor(dump_path)
    if t is None:
        t = model.times.get(floor or 1, 0.0)
    print('dump: %s  song_t=%s  floor=%s' %
          (os.path.basename(dump_path), '%.3f' % t if t is not None else '?', floor))
    pred = model.ordered(t)
    ok = True
    for cam, dump_name in (('fg', 'Camera'), ('bg', 'BGMovingCam')):
        actual = [(n, en) for n, en in cams.get(dump_name, []) if is_filter(n)]
        act_on = [n for n, en in actual if en]
        chain = model.chains[cam].order()
        print('\n[%s / %s]' % ('Foreground' if cam == 'fg' else 'Background', dump_name))
        print('  实测启用: %s' % (' | '.join(act_on) if act_on else '(无)'))
        print('  模型链序: %s' % ' -> '.join('%d:%s' % (s, short(n))
                                            for s, n in model.chains[cam].slots if n in set(act_on)))
        missing = [n for n in act_on if n not in chain]
        if missing:
            ok = False
            print('  ✗ 链里找不到: %s' % ', '.join(missing))
            continue
        idx = [chain.index(n) for n in act_on]
        if idx != sorted(idx):
            ok = False
            print('  ✗ 相对顺序与组件序矛盾（组件序里更靠后的反而先跑）')
        else:
            print('  ✓ 实测启用的 %d 支，相对顺序与组件序一致' % len(act_on))
        pred_on = [p['comp'] for p in pred[cam]]
        only_pred = [n for n in pred_on if n not in act_on]
        only_act = [n for n in act_on if n not in pred_on]
        if only_pred or only_act:
            print('  · 启用集合差（不计入结论；t=%.3f 的时序近似所致）' % t)
            if only_act:
                print('      实测有/预测无: %s' % ', '.join(short(n) for n in only_act))
            if only_pred:
                print('      预测有/实测无: %s' % ', '.join(short(n) for n in only_pred))
    print('\n链序结论: %s' % ('PASS' if ok else 'FAIL'))
    return 0 if ok else 1


# ---------------------------------------------------------------- 输出

def fmt_intensity(v):
    if v is None:
        return ''
    if isinstance(v, str):
        v = v.strip()
        return ('%s' % v) if v else ''
    return str(v)


def floor_at(model, t):
    best = None
    for f, ft in model.times.items():
        if ft <= t + 1e-6:
            best = f if best is None or f > best else best
    return best


def print_at(model, t):
    print('# %s' % os.path.basename(model.chart_path))
    print('t=%.3f s   floor≈%s（谱面 entryTime 轴；与探针 song_t 差一个 offset/加载量，精确对齐请用 --floor）'
          % (t, floor_at(model, t)))
    res = model.ordered(t)
    for cam, title in (('fg', 'Foreground / Camera'), ('bg', 'Background / BGMovingCam')):
        chain = model.chains[cam]
        print('\n[%s]  预制体段 %d 个，动态追加 %d 个' %
              (title, chain.base_count, len(chain.slots) - chain.base_count))
        if not res[cam]:
            print('  (该时刻无启用的滤镜 pass)')
            continue
        print('  %-5s %-52s %-6s %-8s %-9s %s' % ('slot', 'component', 'group', 'kind', 'since', 'params'))
        for p in res[cam]:
            comp, info = p['comp'], p['info']
            g = '?' if comp in NON_POST else GROUP.get(comp, '?')
            kind = 'legacy' if comp.startswith('CameraFilterPackLegacy_') or comp in ('CameraMotionBlur', 'PolarScreen') else 'adv'
            if comp in ('VideoBloom', 'ScreenTile', 'ScreenScroll'):
                kind = 'sys'
            print('  %-5d %-52s %-6s %-8s %-9.3f %s%s' %
                  (p['slot'], comp, g, kind, info['since'], fmt_intensity(info.get('intensity')),
                   '  [split]' if comp in SPLIT_CLASSES else ''))
        order = ' -> '.join('%d:%s' % (p['slot'], short(p['comp'])) for p in res[cam])
        print('  链序: %s' % order)


def short(name):
    for pre in ('CameraFilterPackLegacy_', 'CameraFilterPack_'):
        if name.startswith(pre):
            return name[len(pre):]
    return name


def print_timeline(model):
    times = sorted({e['t'] for e in model.events})
    if not times:
        print('谱面没有滤镜类事件')
        return
    end = max(model.times.values()) if model.times else times[-1]
    bounds = times + [end]
    print('# %s  链序时间线' % os.path.basename(model.chart_path))
    prev = None
    for i in range(len(bounds) - 1):
        t0, t1 = bounds[i], bounds[i + 1]
        if t1 <= t0:
            continue
        res = model.ordered(t0)
        sig = json.dumps([[p['slot'] for p in res[c]] for c in ('fg', 'bg')])
        if sig == prev:
            continue
        prev = sig
        print('\n%.3f - %.3f s' % (t0, t1))
        for cam, title in (('fg', 'FG'), ('bg', 'BG')):
            if res[cam]:
                print('  %s: %s' % (title, ' | '.join('%d %s' % (p['slot'], short(p['comp'])) for p in res[cam])))
            else:
                print('  %s: (无)' % title)


def draw_png(model, t, out):
    from PIL import Image, ImageDraw
    res = model.ordered(t)
    rows_fg, rows_bg = res['fg'], res['bg']
    W = 1500
    pad = 24
    row_h = 46
    head_h = 78
    n = max(1, len(rows_fg) + len(rows_bg)) + 2
    H = head_h + n * row_h + pad * 2
    img = Image.new('RGB', (W, H), (18, 18, 22))
    d = ImageDraw.Draw(img)
    d.text((pad, 18), 'Composite filter draw order  t=%.3fs  %s' %
           (t, os.path.basename(model.chart_path)), fill=(235, 235, 240))
    colors = {'A': (64, 140, 255), 'B': (255, 150, 60), 'C': (90, 200, 120),
              'D': (230, 90, 150), '?': (150, 150, 160)}

    def block(y, cam_title, rows):
        d.text((pad, y + 6), cam_title, fill=(180, 180, 190))
        y += 26
        if not rows:
            d.text((pad + 90, y + 8), '(none)', fill=(120, 120, 130))
            return y + row_h
        for p in rows:
            comp = p['comp']
            g = '?' if comp in NON_POST else GROUP.get(comp, '?')
            x0, x1 = pad + 8, W - pad
            d.rectangle([x0, y, x1, y + row_h - 8], outline=colors.get(g, (150, 150, 160)), width=2)
            d.rectangle([x0, y, x0 + 10, y + row_h - 8], fill=colors.get(g, (150, 150, 160)))
            d.text((x0 + 20, y + 12), '%3d' % p['slot'], fill=(200, 200, 210))
            d.text((x0 + 62, y + 12), comp, fill=(240, 240, 245))
            d.text((x1 - 210, y + 12), 'group %s' % g, fill=colors.get(g, (150, 150, 160)))
            d.text((x1 - 330, y + 12), '%.2fs' % p['info']['since'], fill=(160, 160, 170))
            y += row_h
        return y

    y = block(head_h, 'FOREGROUND  (Camera)', rows_fg)
    y = block(y + 10, 'BACKGROUND  (BGMovingCam)', rows_bg)
    img.save(out)
    print('[png] %s' % out)


# ---------------------------------------------------------------- main

def load_order_override(model, dump_path):
    """用现场 dump 的相机前缀重排预制体段：只取到预制体最后一个组件为止。"""
    cams, _ = parse_dump(dump_path)
    for cam, dump_name, anchor in (('fg', 'Camera', 'FallingPetals'),
                                   ('bg', 'BGMovingCam', 'ScreenOverlay')):
        names = [n for n, _ in cams.get(dump_name, [])]
        if anchor in names:
            names = names[:names.index(anchor) + 1]
        if not names:
            print('[warn] dump 里找不到 %s，保留内置表' % dump_name)
            continue
        base = [(i + 1, n) for i, n in enumerate(names)]
        model.chains[cam] = Chain(dump_name, base)
    print('[order] 预制体段改由 %s 提供' % os.path.basename(dump_path))


def main():
    ap = argparse.ArgumentParser(description='合成滤镜绘制顺序（原版 OnRenderImage 链序）')
    ap.add_argument('--chart', required=True)
    ap.add_argument('--t', type=float, default=None, help='查询时刻（秒，谱面时间轴）')
    ap.add_argument('--floor', type=int, default=None, help='按砖号查询（用该砖起始时刻，最准）')
    ap.add_argument('--timeline', action='store_true', help='输出整条谱面的链序变化')
    ap.add_argument('--png', default='', help='画链序示意图')
    ap.add_argument('--json', default='', help='把该时刻的链序写成 JSON')
    ap.add_argument('--diff', default='', help='与 OrbitProbe *_filters.txt 对拍')
    ap.add_argument('--order', default='', help='用 dump 的相机组件表替换内置预制体表')
    ap.add_argument('--list-events', action='store_true', help='列出全部滤镜事件')
    args = ap.parse_args()

    path = args.chart if os.path.isabs(args.chart) else os.path.join(ROOT, args.chart)
    if not os.path.exists(path):
        sys.exit('谱面不存在：%s' % path)
    with io.open(path, encoding='utf-8-sig') as f:
        data = json.load(f)

    model = Model(data)
    model.chart_path = path

    if args.order:
        load_order_override(model, args.order)

    for w in model.warnings:
        print('[warn] %s' % w)

    if args.list_events:
        print('%-4s %-7s %-8s %-20s %-52s %s' % ('i', 'floor', 't', 'event', 'component', 'en'))
        for ev in model.events:
            print('%-4d %-7d %-8.3f %-20s %-52s %s' %
                  (ev['i'], ev['floor'], ev['t'], ev['kind'], str(ev.get('comp')), ev['enabled']))

    if args.timeline:
        print_timeline(model)

    if args.diff:
        return cmd_diff(model, args.diff)

    t = args.t
    if args.floor is not None:
        t = model.times.get(args.floor)
        if t is None:
            sys.exit('砖号 %d 超出谱面范围' % args.floor)
    if t is None:
        if args.png or args.json:
            sys.exit('--png/--json 需要 --t')
        return 0
    print_at(model, t)

    if args.json:
        res = model.ordered(t)
        with io.open(args.json, 'w', encoding='utf-8') as f:
            json.dump({'chart': os.path.basename(path), 't': t,
                       'fg': [{'slot': p['slot'], 'comp': p['comp'], 'group': GROUP.get(p['comp'], '?'),
                               'since': p['info']['since']} for p in res['fg']],
                       'bg': [{'slot': p['slot'], 'comp': p['comp'], 'group': GROUP.get(p['comp'], '?'),
                               'since': p['info']['since']} for p in res['bg']]},
                      f, ensure_ascii=False, indent=2)
        print('[json] %s' % args.json)

    if args.png:
        draw_png(model, t, args.png)
    return 0


if __name__ == '__main__':
    sys.exit(main())
