from sig import *; import sys,json
seed,multi=int(sys.argv[1]),float(sys.argv[2]); rng=np.random.default_rng(seed); out={}
B=[burst20(int(rng.integers(1,2**32)),rng,cfo=rng.uniform(-3e3,3e3)) for _ in range(12)]
S=[20,16,14,12,11,10,9,8,7,6,5,4,2,0,-2,-4,-5,-6,-7,-8,-9,-10,-12]
for snr in S:
    n=60; f=d=dd=s=sr=fr=0
    olvidar(); [(find_c5(w),find(w)) for w in (capture(rng,None,0,0) for _ in range(20))]
    for i in range(n):
        b,full=B[i%12]; w=capture(rng,b,1800,snr,multi=multi); r=find_c5(w); f+=find(w).found
        if r.found and r.full: q=dec(w,r.hint20); d+=q.status==0 and bytes(q.block)==full
        q=dec(w,1800); dd+=q.status==0 and bytes(q.block)==full; s+=sens(w).found>0
        # search: burst anywhere touching the capture (start uniform in -12865..16380)
        w=capture(rng,b,int(rng.integers(-12865,16380)),snr,multi=multi); r=find(w); fr+=r.found; sr+=sens(w).found>0
    out[snr]=[x/n for x in(f,d,dd,s,fr,sr)]
json.dump(out,open(f'sens_{seed}_{int(multi)}.json','w'))
