# Uso: e2e.py <semilla> [sin]   (semilla 0: solo prepara la cache; sin: control sin drone)
# End to end: IQ captures -> the C code of the C5 -> its text lines -> the C code of the S3 -> screen.
from sig import *; from recs import *; import json; from PIL import Image
K=C.CDLL('./libcore.so'); K.a_draw.restype=C.POINTER(C.c_uint16)
rng=np.random.default_rng(int(sys.argv[1])); H=firwin(401,8e6,fs=92.16e6); caps=[]
for f in ([] if __import__('os').path.exists('cc.pkl') else files('Air 2S')):
    x,fs,fc=load(f); caps.append((f,x,fs,fc))
def chan(c):
    o=[]
    for f,x,fs,fc in caps:
        y=resample_poly(fftconvolve(x*np.exp(-2j*np.pi*((c*1e6-fc)/fs)*np.arange(len(x))).astype(np.complex64),H,'same'),125,576); o+=[y[a:a+16380] for a in range(0,len(y)-16380,16380)]
    return o,np.mean([np.percentile(np.convolve(abs(z)**2,np.ones(640)/640,'valid'),90) for z in o])
import pickle,os
if os.path.exists('cc.pkl'): cc=pickle.load(open('cc.pkl','rb'))
else: cc={c:chan(c) for c in(2414,2429,2444,2459)}; pickle.dump(cc,open('cc.pkl','wb'))
if sys.argv[1]=='0': sys.exit()
P0=max(v[1] for v in cc.values()); ALL=[2414,2429,2444,2459,5756,5776,5796,5816]; CYC=[2414,2429,2444,5756,5776,5796,5816]
v=110/3.6; x0=1500; T=(x0+600)/v
def snr(t,m): d=np.sqrt((x0-v*t)**2+25**2+60**2); return 20-6-(20*np.log10(m)-27.55+22*np.log10(d))-(-174+72+18+(3 if m<3000 else 0))
if len(sys.argv)>2: snr=lambda t,m:-99  # control: el mismo viaje sin drone
T_='sin' if len(sys.argv)>2 else 'run'; K.a_init(); ev=[]; ID=0x5ec7a190
b20,full=burst20(ID,rng); fr=full[:full[0]+3].hex(); assert crc16(full[:91])==0
for t in np.arange(.2,T,1.5/8):
    c=ALL[len(ev)%8]; hit=rho=0; scs=0
    for _ in range(4):
        z=cc[c][0][rng.integers(len(cc[c][0]))]/np.sqrt(P0) if c<3000 else None
        s=sens(capture(rng,z,0,snr(t,c)-3))
        if s.found: hit+=1; rho=max(rho,s.rho[s.found-1]); scs=15*s.found
    ev.append((t,'PRES {"ch_mhz":%d.5,"n":4,"hit":%d,"rho":%d,"scs_khz":%d}'%(c,hit,rho,scs) if hit else None))
trk=None; ndec=0; t=.37; k=3
while t<T:
    m=CYC[k%7]; sn=snr(t,m); srch=ALL[int(t/(4.6/.6))%8]; lk=trk is not None and t-trk<18
    if lk or (srch==m and rng.random()<.1):
        st=1800 if lk else int(rng.integers(0,3500)); w=capture(rng,b20,st,sn); r=find_c5(w); h=None
        if r.found and r.full: h=r.hint20
        else:
            s=sens(w)
            if s.found==1: h=s.sym1-1438
        if h is not None:
            d=dec(w,h)
            if d.status==0: trk=t; ndec+=1; ev+=[(t,fr),(t,'DET {"t_us":%d,"ch_mhz":%d.5,"timed":%d,"status":0,"id4":"%08x","snr_db":%.1f}'%(t*1e6,m,lk,ID,d.snr))]
    t+=.64; k+=1
ev=sorted([e for e in ev if e[1]],key=lambda e:e[0]); print('eventos',len(ev),'decodificadas',ndec)
i=0; F=[]; log=[]; st=None
for n,t in enumerate(np.arange(0,T,.5)):
    ms=int(t*1000)+1
    if int(t)%10==0: K.a_line(b'STAT {"t_s":1}',ms)
    while i<len(ev) and ev[i][0]<=t:
        K.a_line(ev[i][1].encode(),int(ev[i][0]*1000)+1); i+=1
    K.a_tick(ms); s=('id' if K.a_n() else 'pres' if K.a_pres() else '-')
    if s!=st: print('%5.1f s  %6.0f m  %s'%(t,x0-v*t,s)); st=s
    a=np.ctypeslib.as_array(K.a_draw(ms),(240,240)); F.append(np.dstack([(a>>11)*255//31,(a>>5&63)*255//63,(a&31)*255//31]).astype(np.uint8)); log.append([round(x0-v*t),s])
R_=int(np.ceil(len(F)/12)); S=Image.new('RGB',(12*240,R_*240))
[S.paste(Image.fromarray(f),(q%12*240,q//12*240)) for q,f in enumerate(F)]
S.quantize(48,dither=0).save(f'{T_}_{sys.argv[1]}.png',optimize=True)
json.dump(dict(log=log,ev=[(round(e[0],2),e[1][:110]) for e in ev]),open(f'{T_}_{sys.argv[1]}.json','w')); print(len(F))
