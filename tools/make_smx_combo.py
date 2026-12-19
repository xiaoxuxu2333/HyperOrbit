# -*- coding: utf-8 -*-
"""8 支滤镜合成单探针谱：按 SUPERMIX 0~1.200s 真值同时叠加。

模板 = charts\\filters\\one\\camerafilterpack_colors_threshold.adofai（17 砖、bpm60、
countdownTicks4、stimulus.png）。启用段同时挂 8 条，关闭段全部 enabled=false。
ao=2870 及之后的滤镜（Grain/Posterize/Contrast/Sepia/WideScreenCircle/NoiseTV3…）在窗口外，不纳入。
"""
import io, json, os, copy
import shutil

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEMPLATE = os.path.join(ROOT, 'charts', 'filters', 'one',
                        'camerafilterpack_colors_threshold.adofai')
OUTDIR = os.path.join(ROOT, 'charts', 'filters', 'smx')
SLUG = 'smx_combo'

# 真值顺序照 floor1 原始谱：WideScreenH -> Grayscale -> Aberration -> Chromatical2
#   -> ExtraRotation -> BlurMovie_a -> BlurMovie_b -> Dream2
FILTERS = [
    {'kind': 'adv', 'filter': 'CameraFilterPack_TV_WideScreenHorizontal',
     'props': '"filter_Size": 53.45, "filter_Smooth": 0', 'plane': 'Foreground',
     'duration': 0, 'ease': 'Linear'},
    {'kind': 'legacy', 'filter': 'Grayscale', 'intensity': 100},
    {'kind': 'legacy', 'filter': 'Aberration', 'intensity': 48},
    {'kind': 'adv', 'filter': 'CameraFilterPack_TV_Chromatical2',
     'props': '"filter_Aberration": 5, "filter_Fade": 400, "filter_ZoomFade": 0, "filter_ZoomSpeed": 0',
     'plane': 'Foreground', 'duration': 0, 'ease': 'Linear'},
    {'kind': 'adv', 'filter': 'CameraFilterPack_EXTRA_Rotation',
     'props': '"filter_Rotation": 0, "filter_PositionX": 65, "filter_PositionY": 53',
     'plane': 'Background', 'duration': 0, 'ease': 'Linear'},
    {'kind': 'adv', 'filter': 'CameraFilterPack_Blur_Movie',
     'props': '"filter_Radius": 200000, "filter_Factor": 20000, "filter_FastFilter": 2',
     'plane': 'Foreground', 'duration': 0, 'ease': 'Linear'},
    {'kind': 'adv', 'filter': 'CameraFilterPack_Blur_Movie',
     'props': '"filter_Radius": 20000, "filter_Factor": 20000, "filter_FastFilter": 2',
     'plane': 'Foreground', 'duration': 8, 'ease': 'OutCirc'},
    {'kind': 'adv', 'filter': 'CameraFilterPack_Distortion_Dream2',
     'props': '"filter_Distortion": 0, "filter_Speed": 100',
     'plane': 'Foreground', 'duration': 0, 'ease': 'Linear'},
]

SEG = {5: True, 8: False, 9: True, 12: False, 13: True, 16: False}


def build_action(f, floor, enabled):
    if f['kind'] == 'legacy':
        return {
            'floor': floor, 'eventType': 'SetFilter', 'filter': f['filter'],
            'enabled': enabled, 'intensity': f['intensity'] if enabled else 0,
            'duration': 0, 'ease': 'Linear', 'disableOthers': False,
            'angleOffset': 0, 'eventTag': '',
        }
    return {
        'floor': floor, 'eventType': 'SetFilterAdvanced', 'filter': f['filter'],
        'enabled': enabled, 'disableOthers': False,
        'duration': f['duration'], 'ease': f['ease'],
        'targetType': 'Camera', 'plane': f['plane'], 'targetTag': '',
        'filterProperties': f['props'], 'angleOffset': 0, 'eventTag': '',
    }


def main():
    os.makedirs(OUTDIR, exist_ok=True)
    shutil.copyfile(os.path.join(ROOT, 'charts', 'filters', 'one', 'stimulus.png'),
                    os.path.join(OUTDIR, 'stimulus.png'))
    with io.open(TEMPLATE, encoding='utf-8-sig') as f:
        template = json.load(f)
    data = copy.deepcopy(template)
    actions = []
    for floor, en in SEG.items():
        for f in FILTERS:
            actions.append(build_action(f, floor, en))
    data['actions'] = actions
    path = os.path.join(OUTDIR, SLUG + '.adofai')
    with io.open(path, 'w', encoding='utf-8', newline='') as f:
        json.dump(data, f, ensure_ascii=False, separators=(',', ':'))
    print('[gen] %s  actions=%d  (%d 滤镜 x %d 段)' %
          (SLUG, len(actions), len(FILTERS), len(SEG)))


if __name__ == '__main__':
    main()
