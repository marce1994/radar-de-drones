# Monte Carlo of a car driving past a hovering drone. Curves come from running the real C code (t_sens / t_vid).
import json,glob,numpy as np,sys
def cur(m,i):
    D=[json.load(open(f)) for f in glob.glob(f'sens_?_{m}.json')]; x=np.array([float(k) for k in D[0]]); y=np.array([np.mean([d[k][i] for d in D]) for k in D[0]]); o=np.argsort(x); return x[o],y[o]
FD=cur(3,1); FS=cur(3,4); SS=cur(3,5); ST=cur(3,3); DEC=cur(3,2)
V=[json.load(open(f'vid_{k}.json')) for k in('Air_2S','Air_3S','Mini_5_Pro')]
VX=np.array([float(k) for k in V[0]])[::-1]; VY=[np.array([v[k]['best'] for k in v])[::-1] for v in V]
P=lambda c,s: np.interp(s,c[0],c[1],left=0)
CYC=[2414,2429,2444,5756,5776,5796,5816]; ALL=[2414,2429,2444,2459,5756,5776,5796,5816]
def trip(rng,mode,eirp,place,video,v=110/3.6,x0=4000,nf=8,boards=1,maxoff=60,acq=1.):
    lat=rng.uniform(5,maxoff); h=rng.uniform(40,120); dt=.02; T=np.arange(0,(x0+500)/v,dt); x=x0-v*T
    d=np.sqrt(x**2+lat**2+h**2); a=np.exp(-v*dt/30); e=rng.normal(size=len(T))*np.sqrt(1-a*a)*5; sh=np.empty(len(T)); s=rng.normal()*5
    for i in range(len(T)): s=a*s+e[i]; sh[i]=s
    loss={'tablero':-6,'techo':0}[place]
    def snr(i,mhz): return eirp+loss+sh[i]-(20*np.log10(mhz)-27.55+22*np.log10(d[i]))-(-174+72+nf+(3 if mhz<3000 else 0))
    occ=lambda mhz: .8 if mhz<3000 else .95
    ph=rng.uniform(0,.64); c0=rng.integers(7); trk=[None]*boards; t=ph;k=0; off=[rng.uniform(0,37) for _ in range(boards)]
    dwell=[4.6,5.3,6.1]; vch=ALL[rng.integers(8)]; vy=VY[rng.integers(3)]
    out=dict(id=None,pres=None)
    wall=T[-1]
    # DroneID bursts
    cost=.0083 if mode=='stock' else .0083+.0088-.0028
    share=1 if mode=='stock' else .6     # presence sweep takes 40 % of the search time
    while t<wall:
        i=int(t/dt); m=CYC[(c0+k)%7]; sn=snr(i,m)
        for b in range(boards):
            if trk[b] is not None and t-trk[b]<18:
                p=P(FD,sn) if mode=='stock' else P(ST,sn)*P(DEC,sn)
                if rng.random()<p*occ(m)*.9:
                    trk[b]=t
                    if out['id'] is None: out['id']=t
            else:
                ch=ALL[int((t+off[b])/(dwell[b]/share))%8]
                if ch==m:
                    p=(P(FS,sn) if mode=='stock' else P(SS,sn))*1.46e-3/cost*occ(m)*share*acq
                    if rng.random()<p: trk[b]=t
        t+=.64;k+=1
    if mode!='stock' and video:
        cy=(8*.018+8*4*(cost))/(1-share); t=rng.uniform(0,cy); hist=[]
        while t<wall:
            i=int(t/dt); sn=snr(i,vch)-3; p=np.interp(sn,VX,vy,left=0)*occ(vch); hist.append(rng.random()<1-(1-p)**4)
            if sum(hist[-4:])>=3: out['pres']=t; break
            t+=cy
    al=[q for q in(out['id'],out['pres']) if q is not None]; al=min(al) if al else None
    return None if al is None else x0-v*al
if __name__=='__main__':
    n=int(sys.argv[1]); acq=float(sys.argv[2]); kmh=float(sys.argv[3]); ruido=float(sys.argv[4]); R={}
    rng=np.random.default_rng(int(acq*10+kmh)+(int(sys.argv[5]) if len(sys.argv)>5 else 0))
    for nm,mode,vid,b in(('original','stock',True,1),('presencia','pres',True,1),('presencia, sin video','pres',False,1)):
        for eirp in(20,33):
            for pl in('tablero','techo'):
                r=[trip(rng,mode,eirp,pl,vid,boards=b,acq=acq,v=kmh/3.6,nf=8+ruido) for _ in range(n)]; x=np.array([-1e9 if q is None else q for q in r]); R[f'{nm}|{eirp}|{pl}']=x.tolist()
                print(f'a{acq} v{kmh} r{ruido} {nm:22s} {eirp} {pl:8s} antes {np.mean(x>0):.0%} >300 {np.mean(x>300):.0%} >1km {np.mean(x>1000):.0%} mediana {np.median(x):.0f}')
    json.dump(R,open(f'road_{int(acq)}_{int(kmh)}_{int(ruido)}.json','w'))
