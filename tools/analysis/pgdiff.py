import sys
def load(p):
    d=open(p,'rb').read(); toks=[]; i=0
    while len(toks)<4:
        while d[i:i+1].isspace(): i+=1
        if d[i:i+1]==b'#':
            while d[i:i+1] not in (b'\n',b''): i+=1
            continue
        j=i
        while not d[j:j+1].isspace(): j+=1
        toks.append(d[i:j]); i=j
    i+=1
    w=int(toks[1]); h=int(toks[2]); return w,h,d[i:] if int(toks[3])<256 else d[i:]
a=load(sys.argv[1]); b=load(sys.argv[2])
w,h=a[0],a[1]; pa,pb=a[2],b[2]
n=w*h; diff=0; mx=0
for k in range(0,n*3,3):
    d=abs(pa[k+1]-pb[k+1])
    if d: diff+=1; mx=max(mx,d)
print('pixels', n, 'diff_g', diff, 'max_delta', mx, 'pct', round(100*diff/n,2))
