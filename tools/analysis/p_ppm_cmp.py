import numpy as np, sys
def rd(p):
    d = open(p, 'rb').read()
    h = d.split(b'\n', 3); w, hh = map(int, h[1].split())
    return np.frombuffer(h[3], np.uint8).reshape(hh, w, 3).astype(np.int16)
base = rd(sys.argv[1]); cur = rd(sys.argv[2])
diff = np.abs(base.astype(np.int32) - cur.astype(np.int32))
print('shape', base.shape, cur.shape)
print('MAE %.4f  max %d  pixels>0: %d (%.4f%%)' % (diff.mean(), diff.max(),
      int((diff.max(axis=2) > 0).sum()), 100.0 * (diff.max(axis=2) > 0).mean()))
