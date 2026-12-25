# -*- coding: utf-8 -*-
"""单滤镜刺激谱生成器（2026-12-18 重建版）。

背景：原 make_filter_charts.py 在 14:59 被一次错误的原地改写截断成 120 B，且该文件
未入 git（无历史可回滚）。本版改成「拿已生成的谱当模板」的方式：结构、砖数、装饰、
事件时间点都不再靠代码合成，避免再次丢结构。

  模板 = charts\\filters\\one\\CameraFilterPack_Colors_Threshold.adofai
        （17 砖、bpm 60、countdownTicks 4、AddDecoration stimulus.png 92.59%、
          6 条 SetFilterAdvanced：floor 5/8/9/12/13/16 交替 en=true/false，
          因此 t=17.5 s 时滤镜处于启用状态、_TimeX≈8.5）

用法：
  python tools\\make_filter_charts.py --filters "CameraFilterPack_A,CameraFilterPack_B" --out charts\\filters
  python tools\\make_filter_charts.py --filters all --out charts\\filters      # 全部 207 支
  props 空串会让原版直接忽略整条事件（2026-12-18 真值），所以表里没有的给无害占位。
"""
import argparse, io, json, os, re

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEMPLATE_NAME = 'CameraFilterPack_Colors_Threshold.adofai'
DROPDOWN = os.path.join(ROOT, 'temp', 'evidence', 'advanced_dropdown.txt')

# 每个滤镜的 filterProperties 内容（不带外层引号）
PROPS = {
    'CameraFilterPack_Colors_Threshold': '"filter_Threshold": 30, "filter__Threshold": 30',
    'CameraFilterPack_Colors_NewPosterize': '"filter_Gamma": 200, "filter_Colors": 1100, "filter_Green_Mod": 150',
    'CameraFilterPack_Colors_Adjust_ColorRGB': '"filter_Red": 10, "filter_Green": -5, "filter_Blue": 20, "filter_Brightness": 5',
    'CameraFilterPack_FlipScreen': '"filter_flipX": true, "filter_flipY": false',
    'CameraFilterPack_Color_RGB': '"filter_ColorRGB": "4080ff"',
    'CameraFilterPack_Colors_DarkColor': '"filter_Alpha": 300, "filter_Colors": 400, "filter_Green_Mod": 500, "filter_Value4": 600',
    'CameraFilterPack_FX_Mirror': '"filter__TimeX": 0',
    'CameraFilterPack_Color_YUV': '"filter__Y": 50, "filter__U": 20, "filter__V": -20',
    'CameraFilterPack_Colors_HSV': '"filter__HueShift": 9000, "filter__Saturation": 150, "filter__ValueBrightness": 120',
    'CameraFilterPack_Distortion_Heat': '"filter_Distortion": 3500',
    'CameraFilterPack_Film_ColorPerfection': '"filter_Gamma": 55',
    'CameraFilterPack_Distortion_BigFace': '"filter__Size": 500, "filter_Distortion": 250',
    'CameraFilterPack_Distortion_Lens': '"filter_CenterX": 0, "filter_CenterY": 0, "filter_Distortion": 300',
    'CameraFilterPack_FX_Spot': '"filter_Radius": 20',
    'CameraFilterPack_TV_Videoflip': '"filter__TimeX": 0',
    'CameraFilterPack_Distortion_Twist': '"filter_CenterX": 0, "filter_CenterY": 0, "filter_Distortion": 300, "filter_Size": 500',
    'CameraFilterPack_Distortion_Flush': '"filter_Value": 500',
    'CameraFilterPack_FX_Dot_Circle': '"filter_Value": 5000',
    'CameraFilterPack_Fly_Vision': '"filter_Zoom": 25, "filter_Distortion": 25, "filter_Fade": 40',
    'CameraFilterPack_Blur_Movie': '"filter_Radius": 150, "filter_Factor": 200, "filter_FastFilter": 2',
    'CameraFilterPack_TV_Chromatical2': '"filter_Aberration": 100, "filter_Fade": 100, "filter_ZoomFade": 0, "filter_ZoomSpeed": 0',
    'CameraFilterPack_FX_ZebraColor': '"filter_Value": 300',
    'CameraFilterPack_TV_WideScreenCircle': '"filter_Size": 55, "filter_Smooth": 1',
    'CameraFilterPack_TV_WideScreenHV': '"filter_Size": 55, "filter_Smooth": 1',
    'CameraFilterPack_Vision_Tunnel': '"filter_Value": 65, "filter_Value2": 40, "filter_Intensity": 100',
    # 6.376–6.382 待复验批（SetFilterAdvanced 挂载；参数键名与 chart.cpp grab 对齐）
    'CameraFilterPack_Edge_Edge_filter': '"filter_TimeX": 100',
    'CameraFilterPack_Color_Switching': '"filter_Color": 1',
    'CameraFilterPack_Colors_RgbClamp': '"filter_Red_Start": 25, "filter_Red_End": 100, "filter_Green_Start": 0, "filter_Green_End": 85, "filter_Blue_Start": 25, "filter_Blue_End": 100, "filter_RGB_Start": 0, "filter_RGB_End": 100',
    'CameraFilterPack_EXTRA_Rotation': '"filter_Rotation": 15, "filter_PositionX": 50, "filter_PositionY": 50',
    'CameraFilterPack_Distortion_Dissipation': '"filter_Dissipation": 2',
    'CameraFilterPack_Gradients_ElectricGradient': '"filter_Switch": 5, "filter_Fade": 30',
    'CameraFilterPack_Colors_BleachBypass': '"filter_Value": 100',
    'CameraFilterPack_Colors_Brightness': '"filter__Brightness": 150',
    'CameraFilterPack_FX_Scan': '"filter_Size": 2.5, "filter__Size": 2.5, "filter_Speed": 100, "filter__Speed": 100',
    'CameraFilterPack_FX_Grid': '"filter_Distortion": 100, "filter__Distortion": 100',
    'CameraFilterPack_Drawing_Comics': '"filter_DotSize": 50, "filter__DotSize": 50',
    'CameraFilterPack_Drawing_Lines': '"filter_Number": 100, "filter__Number": 100, "filter_Random": 50, "filter__Random": 50',
    'CameraFilterPack_Drawing_Toon': '"filter_Threshold": 100, "filter__Threshold": 100, "filter_DotSize": 100, "filter__DotSize": 100',
}

PLACEHOLDER = '"filter_TimeX": 100'


def slug(name):
    """谱文件名 = 组件全名（大小写与组件一致，`/` 换成 `__`）。

    6.602 起单滤镜谱统一用「完整滤镜组件名」命名，别再退回
    `camerafilterpack_fx_earthquake` 那种全小写写法 —— 那正是
    CameraFilterPack/TV_ARCADE 与 CameraFilterPackLegacy/TV_ARCADE 撞车的温床。
    """
    return name.replace('/', '__')


def all_names():
    names = []
    if os.path.exists(DROPDOWN):
        for line in io.open(DROPDOWN, encoding='utf-8'):
            line = line.strip().lstrip('\ufeff')
            if line:
                names.append(line)
    return names


def template_path(outdir):
    """优先用本次输出目录里的模板；没有就回退到 charts\\filters\\one。"""
    for cand in (os.path.join(outdir, TEMPLATE_NAME),
                 os.path.join(ROOT, 'charts', 'filters', 'one', TEMPLATE_NAME)):
        if os.path.exists(cand):
            return cand
    raise SystemExit('template not found: ' + TEMPLATE_NAME)


def make(name, props, outdir, suffix=''):
    if isinstance(props, dict):
        props = ', '.join(f'{json.dumps(k)}: {json.dumps(v)}' for k, v in props.items())
    with io.open(template_path(outdir), encoding='utf-8-sig') as f:
        data = json.load(f)
    hit = 0
    for a in data.get('actions', []):
        if a.get('eventType') == 'SetFilterAdvanced':
            a['filter'] = name
            a['filterProperties'] = props
            hit += 1
    os.makedirs(outdir, exist_ok=True)
    path = os.path.join(outdir, slug(name) + suffix + '.adofai')
    with io.open(path, 'w', encoding='utf-8', newline='') as f:
        json.dump(data, f, ensure_ascii=False, separators=(',', ':'))
    return path, hit


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--filters', default='')
    ap.add_argument('--out', default=os.path.join('charts', 'filters'))
    ap.add_argument('--split', action='store_true', help='兼容旧参数：每支一谱写进 <out>\\one')
    ap.add_argument('--suffix', default='', help='输出文件名后缀（如 __nz）')
    args = ap.parse_args()

    if args.filters.strip() == 'all':
        names = all_names()
    else:
        names = [n.strip() for n in args.filters.split(',') if n.strip()]
    if not names:
        print('no filter given')
        return

    outdir = os.path.join(ROOT, args.out, 'one') if args.split else os.path.join(ROOT, args.out)
    for n in names:
        p, hit = make(n, PROPS.get(n, PLACEHOLDER), outdir, args.suffix)
        print('[gen] %-52s %-46s events=%d' % (os.path.basename(p), n.split('#')[0], hit))
    print('[gen] %d 张 -> %s' % (len(names), outdir))


if __name__ == '__main__':
    main()
