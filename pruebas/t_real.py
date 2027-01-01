from sig import *
rng=np.random.default_rng(3)
def words(z,peak=300):
    z=z/np.percentile(abs(z),99.5)*peak; i=np.clip(np.round(z.real),-512,511).astype(int); q=np.clip(np.round(-z.imag),-512,511).astype(int); return ((i&1023)|((q&1023)<<10)).astype(np.uint32)
for name in('mini2_sm','mavic_air_2'):
    x=np.fromfile('ext/c_rub/samples/'+name,np.complex64); n=np.arange(len(x)); p=np.convolve(abs(x)**2,np.ones(1000)/1000,'same'); on=p>np.percentile(p,10)*4
    e=np.flatnonzero(np.diff(np.r_[0,on.astype(int),0])); st,en=e[0::2],e[1::2]; k=0;ok=0;fo=0;se=0
    for a,b in zip(st,en):
        d=(b-a)/50
        if not 560<d<700: continue
        k+=1; seg=x[a:b]; f=np.fft.fftfreq(1<<16,1/50e6); S=abs(np.fft.fft(seg,1<<16))**2; S=np.convolve(S,np.ones(200)/200,'same'); band=f[S>S.max()/8]; fc=(np.percentile(band,2)+np.percentile(band,98))/2
        res=[]
        for df in np.arange(-60e3,61e3,30e3):
            a0=max(0,a-4500); z=x[a0:a0+41500]; z=np.r_[z,np.zeros(max(0,41500-len(z)))]; z=z*np.exp(-2j*np.pi*(fc+df-0.5e6)/50e6*np.arange(len(z))); y=resample_poly(z,2,5)[:16380]; y=np.r_[y,np.zeros(16380-len(y))]
            if np.count_nonzero(y)<16380: y=y+1e-4*(rng.normal(size=16380)+1j*rng.normal(size=16380))
            w=words(y); L.c5d_set_noise(0); find_c5(w); r=find_c5(w); s=sens_ex(w)
            for h in ((r.hint20,) if r.found else ())+(int((a-a0)*.4),int((a-a0)*.4)-1438):
                q=dec(w,h)
                if q.status==0: res.append((bytes(q.block),round(q.snr,1)));break
            f0,s0=r.found,sens(w).found
            if res: break
        ok+=bool(res); fo+=f0; se+=s0
        print(name,round(d),'us','fc %.2f'%(fc/1e6),'found',f0,'sens',s0,s.rho,s.ref,'dec',bool(res), (res[0][0][:2].hex(),res[0][1]) if res else q.status)
    print('=>',name,'rafagas',k,'rafagas que ve',fo,'sens',se,'decodificadas',ok)
