import sys,ctypes as C,numpy as np
from scipy.signal import resample_poly,firwin,fftconvolve
sys.path.insert(0,'ext/a_droneid/tools'); import gen_dec_tables as T
GOLD=np.array(T.gold_sequence(7200)); RM=np.array(T.rate_matching_map()); BINS=np.array(T.data_carrier_bins())
ZC={3:np.array([complex(*z) for z in T.zadoff_chu_carriers(600)]),5:np.array([complex(*z) for z in T.zadoff_chu_carriers(147)])}
def crc24a(b):
    c=0
    for x in b:
        c^=x<<16
        for _ in range(8): c=(c<<1)^(0x864CFB if c&0x800000 else 0); c&=0xffffff
    return c
def crc16(b):  # la de las tramas de DJI: sobre la trama entera, con su CRC al final, da 0
    c=0x3692
    for x in b:
        c^=x
        for _ in range(8): c=c>>1^(0x8408 if c&1 else 0)
    return c
def rsc(u):
    s1=s2=s3=0; z=[]
    for x in u: fb=s2^s3; a=x^fb; z.append(a^s1^s3); s1,s2,s3=a,s1,s2
    tx=[];tz=[]
    for _ in range(3): fb=s2^s3; tx.append(fb); a=0; tz.append(s1^s3); s1,s2,s3=a,s1,s2
    return z,tx,tz
def turbo(bits):
    K=1408; pi=[(43*i+88*i*i)%K for i in range(K)]
    z,x,zt=rsc(bits); z2,x2,z2t=rsc([bits[p] for p in pi])
    d0=list(bits)+[x[0],zt[1],x2[0],z2t[1]]; d1=z+[zt[0],x[2],z2t[0],x2[2]]; d2=z2+[x[1],zt[2],x2[1],z2t[2]]
    return np.array(d0+d1+d2)
def burst15(id4,rng,typ=0x10):
    blk=bytearray(173); blk[0]=0x58; blk[1]=typ; blk[2:6]=b'INFP'; blk[6:10]=id4.to_bytes(4,'big'); blk[10:91]=rng.bytes(81); blk[169:173]=bytes.fromhex('ac18bbd3')
    blk[89:91]=crc16(blk[:89]).to_bytes(2,'little')
    blk=bytes(blk); full=blk+crc24a(blk).to_bytes(3,'big'); bits=np.unpackbits(np.frombuffer(full,np.uint8)).tolist()
    c=turbo(bits)[RM]^GOLD; q=((1-2*c[0::2])+1j*(1-2*c[1::2]))/np.sqrt(2); q=q.reshape(6,600)
    out=[];k=0
    for s in range(9):
        cp=80 if s in(0,8) else 72
        if s==0: out.append(np.zeros(1104,complex)); continue
        X=np.zeros(1024,complex); X[BINS]=ZC[s] if s in ZC else q[k]; k+=s not in ZC
        x=np.fft.ifft(X)*1024/np.sqrt(600); out.append(np.r_[x[-cp:],x])
    return np.concatenate(out),full
def burst20(id4,rng,cfo=0.):
    x,full=burst15(id4,rng); y=resample_poly(np.r_[x,np.zeros(96)],125,96); n=np.arange(len(y)); return y*np.exp(2j*np.pi*(0.5e6+cfo)/20e6*n),full
FIR=firwin(63,8e6,fs=20e6); FIR/=np.sqrt((FIR**2).sum())
def noise(rng,n): w=(rng.normal(size=n+62)+1j*rng.normal(size=n+62))/np.sqrt(2); return fftconvolve(w,FIR,'valid')
def capture(rng,sig,start,snr_db,nrms=6.,multi=0,extra=None):
    """sig unit power inside symbols; noise unit power in the 16 MHz filter; nrms LSB per component"""
    N=16380; x=np.zeros(N,complex)
    if sig is not None:
        s=sig
        if multi:  # rician + echoes up to ~0.4 us
            d=[0,1,2,4,8]; g=np.array([1,.45,.3,.2,.1]); h=np.zeros(9,complex)
            for a,b in zip(d,g): h[a]+=b*(rng.normal()+1j*rng.normal())/np.sqrt(2)
            h[0]=np.sqrt(multi/(multi+1))*np.exp(2j*np.pi*rng.random())+h[0]/np.sqrt(multi+1); h/=np.sqrt((abs(h)**2).sum()) ; s=np.convolve(s,h)
        a=max(0,start); b=min(N,start+len(s))
        if b>a: x[a:b]+=s[a-start:b-start]*10**(snr_db/20)
    x+=noise(rng,N)
    if extra is not None: x+=extra
    x=x*nrms*np.sqrt(2); i=np.clip(np.round(x.real),-512,511).astype(int); q=np.clip(np.round(-x.imag),-512,511).astype(int)
    return ((i&1023)|((q&1023)<<10)).astype(np.uint32)
L=C.CDLL('./libc5.so')
class Cfg(C.Structure): _fields_=[('thr',C.c_float)]+[(k,C.c_int) for k in('minb','maxb','rho','dec')]
class R(C.Structure): _fields_=[(k,C.c_int32) for k in('found','full','start20','end20','hint20','blocks','rho','rho_ref')]+[(k,C.c_uint32) for k in('noise','e_burst','est','clip','clip_burst')]
class D(C.Structure): _fields_=[('status',C.c_int),('block',C.c_uint8*176),('it',C.c_int),('n_burst',C.c_int32),('shift',C.c_int),('cfo',C.c_float),('snr',C.c_float),('zc',C.c_float),('conc',C.c_float),('ber',C.c_float),('gold',C.c_int),('qs',C.c_int),('cyc',C.c_uint32*8)]
class SR(C.Structure): _fields_=[('found',C.c_int32),('rho',C.c_int32*2),('ref',C.c_int32*2),('side',C.c_int32*2),('nb',C.c_int32),('sym1',C.c_int32)]
L.ddec_init(); cfg=Cfg(); L.c5d_default_config(C.byref(cfg)); _m=C.create_string_buffer(57*1024+64); MEM=C.c_void_p((C.addressof(_m)+15)//16*16)
def P(w): return w.ctypes.data_as(C.POINTER(C.c_uint32))
# find: el detector de ráfagas original. find_c5: el que corre en la placa. Cada uno con el ruido y la continua que aprendió él solo
_otro=(C.c_int32*3)()
def find(w): r=R(); L.c5d_swap(_otro); L.c5d_find(P(w),16380,C.byref(cfg),C.byref(r)); L.c5d_swap(_otro); return r
def olvidar(): L.c5d_set_noise(0); L.c5d_swap(_otro); L.c5d_set_noise(0)
def find_c5(w): r=R(); L.c5d_find_fast(P(w),16380,C.byref(cfg),C.byref(r),MEM); return r
def dec(w,hint20): d=D(); L.ddec_copy20(P(w),16380,int(hint20*4/5),MEM); L.ddec_decode(MEM,C.byref(d)); return d
_sc=(C.c_int32*12000)()
# sens: lo que corre en la placa. sens_ex: el exacto, que da los puntajes aunque no encuentre nada
def sens(w): r=SR(); L.sens_find_fast(P(w),_sc,C.byref(r),3); return r
def sens_ex(w): r=SR(); L.sens_find(P(w),_sc,C.byref(r)); return r
