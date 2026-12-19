# -*- coding: utf-8 -*-
"""按 SUPERMIX 0~1.200s 谱面真值参数生成单滤镜刺激谱。

模板 = charts\\filters\\one\\camerafilterpack_colors_threshold.adofai（17 砖、bpm60、
countdownTicks4、stimulus.png 装饰、6 条 SetFilterAdvanced 交替 en）。
本脚本只替换事件的 filter / 参数 / plane / 强度，angleData 与装饰原样保留。

真值来源：charts\\메인\\(SUPERMIX) Camellia - Hello (BPM) SUPERMIX.adofai，
floor0/floor1、ao=0、t<=1.200s 的启用事件（见 temp\\smx_probe.py 清单）。
"""
import io, json, os, shutil, copy

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEMPLATE = os.path.join(ROOT, 'charts', 'filters', 'one',
                        'camerafilterpack_colors_threshold.adofai')
OUTDIR = os.path.join(ROOT, 'charts', 'filters', 'smx')

# slug -> 事件模板（legacy 用 SetFilter + intensity；advanced 用 props + plane）
PROBES = [
    {
        'slug': 'smx_widescreenh',
        'eventType': 'SetFilterAdvanced',
        'filter': 'CameraFilterPack_TV_WideScreenHorizontal',
        'props': '"filter_Size": 53.45, "filter_Smooth": 0',
        'plane': 'Foreground', 'duration': 0, 'ease': 'Linear',
        'intensity': None,
    },
    {
        'slug': 'smx_grayscale',
        'eventType': 'SetFilter',
        'filter': 'Grayscale',
        'props': '', 'plane': 'Foreground', 'duration': 0, 'ease': 'Linear',
        'intensity': 100,
    },
    {
        'slug': 'smx_aberration',
        'eventType': 'SetFilter',
        'filter': 'Aberration',
        'props': '', 'plane': 'Foreground', 'duration': 0, 'ease': 'Linear',
        'intensity': 48,
    },
    {
        'slug': 'smx_chromatical2',
        'eventType': 'SetFilterAdvanced',
        'filter': 'CameraFilterPack_TV_Chromatical2',
        'props': '"filter_Aberration": 5, "filter_Fade": 400, "filter_ZoomFade": 0, "filter_ZoomSpeed": 0',
        'plane': 'Foreground', 'duration': 0, 'ease': 'Linear',
        'intensity': None,
    },
    {
        'slug': 'smx_extra_rotation',
        'eventType': 'SetFilterAdvanced',
        'filter': 'CameraFilterPack_EXTRA_Rotation',
        'props': '"filter_Rotation": 0, "filter_PositionX": 65, "filter_PositionY": 53',
        'plane': 'Background', 'duration': 0, 'ease': 'Linear',
        'intensity': None,
    },
    {
        'slug': 'smx_blur_movie_a',
        'eventType': 'SetFilterAdvanced',
        'filter': 'CameraFilterPack_Blur_Movie',
        'props': '"filter_Radius": 200000, "filter_Factor": 20000, "filter_FastFilter": 2',
        'plane': 'Foreground', 'duration': 0, 'ease': 'Linear',
        'intensity': None,
    },
    {
        'slug': 'smx_blur_movie_b',
        'eventType': 'SetFilterAdvanced',
        'filter': 'CameraFilterPack_Blur_Movie',
        'props': '"filter_Radius": 20000, "filter_Factor": 20000, "filter_FastFilter": 2',
        'plane': 'Foreground', 'duration': 8, 'ease': 'OutCirc',
        'intensity': None,
    },
    {
        'slug': 'smx_dream2',
        'eventType': 'SetFilterAdvanced',
        'filter': 'CameraFilterPack_Distortion_Dream2',
        'props': '"filter_Distortion": 0, "filter_Speed": 100',
        'plane': 'Foreground', 'duration': 0, 'ease': 'Linear',
        'intensity': None,
    },
]

# 模板启用/关闭段（floor: enabled）
SEG = {5: True, 8: False, 9: True, 12: False, 13: True, 16: False}


def build_action(probe, floor, enabled):
    if probe['eventType'] == 'SetFilter':
        a = {
            'floor': floor,
            'eventType': 'SetFilter',
            'filter': probe['filter'],
            'enabled': enabled,
            'intensity': probe['intensity'] if enabled else 0,
            'duration': probe['duration'],
            'ease': probe['ease'],
            'disableOthers': False,
            'angleOffset': 0,
            'eventTag': '',
        }
        return a
    a = {
        'floor': floor,
        'eventType': 'SetFilterAdvanced',
        'filter': probe['filter'],
        'enabled': enabled,
        'disableOthers': False,
        'duration': probe['duration'],
        'ease': probe['ease'],
        'targetType': 'Camera',
        'plane': probe['plane'],
        'targetTag': '',
        'filterProperties': probe['props'],
        'angleOffset': 0,
        'eventTag': '',
    }
    return a


def main():
    os.makedirs(OUTDIR, exist_ok=True)
    shutil.copyfile(os.path.join(ROOT, 'charts', 'filters', 'one', 'stimulus.png'),
                    os.path.join(OUTDIR, 'stimulus.png'))
    with io.open(TEMPLATE, encoding='utf-8-sig') as f:
        template = json.load(f)

    for probe in PROBES:
        data = copy.deepcopy(template)
        data['actions'] = [build_action(probe, fl, en) for fl, en in SEG.items()]
        path = os.path.join(OUTDIR, probe['slug'] + '.adofai')
        with io.open(path, 'w', encoding='utf-8', newline='') as f:
            json.dump(data, f, ensure_ascii=False, separators=(',', ':'))
        print('[gen] %-24s %-46s %s' % (probe['slug'], probe['filter'],
                                        'legacy int=%s' % probe['intensity']
                                        if probe['eventType'] == 'SetFilter'
                                        else probe['props']))
    print('[gen] %d 支 -> %s' % (len(PROBES), OUTDIR))


if __name__ == '__main__':
    main()
