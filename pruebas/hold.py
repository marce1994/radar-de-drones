# held-out Wi-Fi: only recordings not used to choose the threshold
from sig import *; import zipfile,struct,zlib,json
name,part,parts=sys.argv[1],int(sys.argv[2]),int(sys.argv[3]); used={'CH6':['P1','P10','P11','P12','P13','P14','P15','P2'],'CH1':['P1','P10'],'CH11':['P1','P10','P11']}.get(name,[])
def members(fn):
    f=open(fn,'rb').read(); p=0
    while f[p:p+4]==b'PK\3\4':
        me=struct.unpack('<H',f[p+8:p+10])[0]; cs,us,nl,xl=struct.unpack('<IIHH',f[p+18:p+30]); n=f[p+30:p+30+nl].decode(); q=p+30+nl+xl; p=q+cs
        if n.endswith('data') and q+cs<=len(f): yield n.split('/')[-1].split('_')[0],(q,cs,f)
out=[]
for i,(n,(q,cs,f)) in enumerate(m for m in members(f'wifi/{name}_Normal_P2.zip') if m[0] not in used):
    if i%parts!=part: continue
    a=np.frombuffer(zlib.decompress(f[q:q+cs],-15)[:59999996//4*4],'<i2').astype(np.float32); x=a[0::2]+1j*a[1::2]
    fl=np.percentile(np.convolve(abs(x[:300000])**2,np.ones(64)/64,'valid'),10)
    for o in range(0,len(x)-12400,12400):
        y=resample_poly(x[o:o+12400],4,3)[:16380]/np.sqrt(fl)*6.
        a_=np.clip(np.round(y.real),-512,511).astype(int); b_=np.clip(np.round(-y.imag),-512,511).astype(int)
        w=((a_&1023)|((b_&1023)<<10)).astype(np.uint32); s=sens_ex(w); out.append((int(n[1:]),o//12400,sens(w).found,*s.rho,*s.ref,s.nb,*s.side))
r=np.array(out); np.save(f'hold_{name}_{part}.npy',r); print(name,part,sorted(set(r[:,0].tolist())),len(r),(r[:,2]>0).sum())
