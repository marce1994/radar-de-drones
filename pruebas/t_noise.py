from sig import *
import sys
rng=np.random.default_rng(int(sys.argv[1])); N=1500; a=[];b=[];f=0;fs=0; cat={}
def wifi(rng,n=16380,snr=20):  # generic 802.11-like OFDM 64-FFT bursts + BLE-like GFSK tone hop + CW
    x=np.zeros(n+4000,complex); k=0
    while k<n:
        k+=int(rng.exponential(1500)); m=int(rng.uniform(20,150)); s=[]
        for _ in range(m):
            X=np.zeros(64,complex); X[np.r_[1:27,38:64]]=np.exp(1j*np.pi/2*rng.integers(0,4,52)); t=np.fft.ifft(X)*64/np.sqrt(52); s.append(np.r_[t[-16:],t])
        s=np.concatenate(s)[:max(0,n-k)]; x[k:k+len(s)]+=s; k+=len(s)
    return x[:n]*10**(snr/20)
def cw(rng,n=16380,snr=15): return 10**(snr/20)*np.exp(2j*np.pi*rng.uniform(-.4,.4)*np.arange(n))
def ble(rng,n=16380,snr=20):
    b=np.repeat(rng.integers(0,2,n//20+1)*2-1,20)[:n]; b=np.convolve(b,np.ones(12)/12,'same'); m=(np.arange(n)>rng.integers(0,n//2)); return 10**(snr/20)*m*np.exp(2j*np.pi*(np.cumsum(b)*.25/20+rng.uniform(-.35,.35)*np.arange(n)))
def dsss(rng,n=16380,snr=20):
    bk=np.array([1,-1,1,1,-1,1,1,1,-1,-1,-1]); c=np.concatenate([bk*s for s in rng.integers(0,2,n//18)*2-1]); i=(np.arange(n)*11/20).astype(int)%len(c); return 10**(snr/20)*c[i]
for nm,g in dict(ruido=None,wifi=wifi,cw=cw,ble=ble,dsss=dsss).items():
    n=N if g is None else N//4; ra=[];rb=[];c=0;st=0
    for _ in range(n):
        w=capture(rng,None,0,0,extra=g(rng) if g else None); s=sens_ex(w); ra.append(s.rho[0]); rb.append(s.rho[1]); c+=sens(w).found>0; st+=find(w).found
    print(nm,n,'falsas sens',c,'stock',st,'p99/max rho15',np.percentile(ra,99).round(),max(ra),'rho30',np.percentile(rb,99).round(),max(rb))
