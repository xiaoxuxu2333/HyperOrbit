# -*- coding: utf-8 -*-
r"""读 OrbitProbe 的 .raw：Unity ReadPixels 行序自下而上，必须上下翻转（台账 6.496）。
用法: from read_probe_raw import raw; im = raw(r"D:\HyperOrbit\temp\xx\o_6_00_at6_011.raw")
"""
from PIL import Image, ImageOps

def raw(path, size=(1920, 1080)):
    im = Image.frombytes("RGB", size, open(path, "rb").read())
    return ImageOps.flip(im)          # 关键：不翻就是上下颠倒