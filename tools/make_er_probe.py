# -*- coding: utf-8 -*-
"""EXTRA_Rotation 非零帧复验探针。

在 stimulus.png 上叠加方位参照标记（四边色条 + 几何中心十字 + 旋转中心黄圆），
生成两支单滤镜探针：
  smx_er_rot  plane=Foreground  整幅绕 (0.65,0.53) 转 15°
  smx_er_bg   plane=Background  只转背景层（默认管线空靶，作对照）
参数取 SUPERMIX 真值 PositionX=65/PositionY=53；Rotation 原谱为 0，这里给 15° 让旋转可见。
"""
import io, json, os, copy
from PIL import Image, ImageDraw

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
TEMPLATE = os.path.join(ROOT, 'charts', 'filters', 'one',
                        'camerafilterpack_colors_threshold.adofai')
OUTDIR = os.path.join(ROOT, 'charts', 'filters', 'smx')
W, H = 1920, 1080

ROT = 15
POSX, POSY = 65, 53

PROBES = [
    {'slug': 'smx_er_rot', 'plane': 'Foreground'},
    {'slug': 'smx_er_bg',  'plane': 'Background'},
]
SEG = {5: True, 8: False, 9: True, 12: False, 13: True, 16: False}


def make_reference():
    src = Image.open(os.path.join(ROOT, 'charts', 'filters', 'one', 'stimulus.png')).convert('RGB')
    img = src.copy()
    d = ImageDraw.Draw(img)
    bw = 36  # 四边方位条宽
    # 上=红 / 右=绿 / 下=蓝 / 左=黄
    d.rectangle([0, 0, W - 1, bw], fill=(255, 0, 0))
    d.rectangle([W - bw, 0, W - 1, H - 1], fill=(0, 220, 0))
    d.rectangle([0, H - bw, W - 1, H - 1], fill=(0, 80, 255))
    d.rectangle([0, 0, bw - 1, H - 1], fill=(255, 230, 0))
    # 几何中心 (0.5,0.5) 白色十字
    cx, cy = W // 2, H // 2
    d.line([cx - 60, cy, cx + 60, cy], fill=(255, 255, 255), width=6)
    d.line([cx, cy - 60, cx, cy + 60], fill=(255, 255, 255), width=6)
    # 旋转中心 (0.65,0.53) 黄圆 + 黑十字
    rx, ry = int(POSX / 100 * W), int(POSY / 100 * H)
    d.ellipse([rx - 26, ry - 26, rx + 26, ry + 26], outline=(255, 230, 0), width=7)
    d.line([rx - 34, ry, rx + 34, ry], fill=(0, 0, 0), width=5)
    d.line([rx, ry - 34, rx, ry + 34], fill=(0, 0, 0), width=5)
    out = os.path.join(OUTDIR, 'stim_er.png')
    img.save(out)
    print('[gen] reference ->', out)
    return out


def build_action(floor, enabled, plane):
    return {
        'floor': floor,
        'eventType': 'SetFilterAdvanced',
        'filter': 'CameraFilterPack_EXTRA_Rotation',
        'enabled': enabled,
        'disableOthers': False,
        'duration': 0,
        'ease': 'Linear',
        'targetType': 'Camera',
        'plane': plane,
        'targetTag': '',
        'filterProperties': '"filter_Rotation": %d, "filter_PositionX": %d, "filter_PositionY": %d' % (ROT, POSX, POSY),
        'angleOffset': 0,
        'eventTag': '',
    }


def main():
    os.makedirs(OUTDIR, exist_ok=True)
    make_reference()
    with io.open(TEMPLATE, encoding='utf-8-sig') as f:
        template = json.load(f)
    for probe in PROBES:
        data = copy.deepcopy(template)
        data['actions'] = [build_action(fl, en, probe['plane']) for fl, en in SEG.items()]
        for dec in data['decorations']:
            dec['decorationImage'] = 'stim_er.png'
        path = os.path.join(OUTDIR, probe['slug'] + '.adofai')
        with io.open(path, 'w', encoding='utf-8', newline='') as f:
            json.dump(data, f, ensure_ascii=False, separators=(',', ':'))
        print('[gen] %-14s plane=%s' % (probe['slug'], probe['plane']))


if __name__ == '__main__':
    main()
