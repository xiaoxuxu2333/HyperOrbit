import sys, numpy as np
from PIL import Image

a = np.asarray(Image.open(sys.argv[1]).convert('RGB')).astype(np.int32)
b = np.asarray(Image.open(sys.argv[2]).convert('RGB')).astype(np.int32)
d = np.abs(a - b).sum(axis=2)
n = int((d > 0).sum())
print('size', a.shape, 'diff pixels', n, 'of', d.size, ' max', int(d.max()))
if n:
    ys, xs = np.nonzero(d)
    print('bbox y', ys.min(), ys.max(), ' x', xs.min(), xs.max())
    # 每行差异像素计数（列成区间）
    rows = np.unique(ys)
    print('rows with diff:', len(rows))
    # 打印前 20 个差异像素的坐标与值
    for i in range(min(10, len(ys))):
        y, x = ys[i], xs[i]
        print(y, x, a[y, x].tolist(), b[y, x].tolist())
