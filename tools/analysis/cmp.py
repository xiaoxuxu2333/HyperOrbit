import sys
def load(p):
    b=open(p,'rb').read()
    # parse header
    parts=[];i=0
    while len(parts)<4:
        j=b.index(b'\n',i); parts.append(b[i:j]); i=j+1
    return b[i:], parts
a,pa=load(r'D:\HyperOrbit\temp\base1080\ex53\snap_0.ppm')
b,pb=load(r'D:\HyperOrbit\temp\zd\ex53\snap_0.ppm')
print(pa,pb,len(a),len(b))
n=len(a); diff=[i for i in range(0,min(n,len(b))) if a[i]!=b[i]]
print('diff bytes',len(diff))
if diff:
    W=1920
    px=[d//3 for d in diff]
    xs=[p%W for p in px]; ys=[p//W for p in px]
    print('bbox x',min(xs),max(xs),'y',min(ys),max(ys))
    print('max abs',max(abs(a[i]-b[i]) for i in diff))
