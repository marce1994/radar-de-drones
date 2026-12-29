# real OcuSync video (92.16 MS/s, fc 2445) as the C5 would capture it, with added noise
from sig import *; from recs import *; import json,sys
k=sys.argv[1]; rng=np.random.default_rng(5); out={}
H=firwin(401,8e6,fs=92.16e6)
CH=[2414,2429,2444,2459]
caps={c:[] for c in CH}; ref=[]
for f in files(k):
    x,fs,fc=load(f); t=np.arange(len(x))
    for c in CH:
        y=fftconvolve(x*np.exp(-2j*np.pi*((c*1e6-fc)/fs)*t).astype(np.complex64),H,'same'); y=resample_poly(y,125,576)
        for a in range(0,len(y)-16380,16380): caps[c].append(y[a:a+16380])
P0={c:np.mean([np.percentile(np.convolve(abs(z)**2,np.ones(640)/640,'valid'),90) for z in caps[c]]) for c in CH}
best=max(P0,key=P0.get); print(k,'potencia rel por canal dB',{c:round(10*np.log10(P0[c]/P0[best]),1) for c in CH},'capturas',len(caps[best]))
for snr in (20,10,5,2,0,-2,-4,-6,-8,-10,-12):
    n=m=st=kd=0; hit={}
    for c in CH:
        d=0
        for z in caps[c][:75]:
            w=capture(rng,z/np.sqrt(P0[best]),0,snr); s=sens(w); d+=s.found>0; kd+=(s.found==1)-(s.found==2)
            if c==best: st+=find(w).found
        hit[c]=round(d/len(caps[c][:75]),2)
    out[snr]=dict(best=hit[best],mean=float(np.mean(list(hit.values()))),stock=st/len(caps[best][:75])); print(snr,hit,'stock',round(out[snr]['stock'],2),'15k-30k',kd)
json.dump(out,open('vid_%s.json'%k.replace(' ','_'),'w'))
