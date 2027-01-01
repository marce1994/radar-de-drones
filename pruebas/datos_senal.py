from sig import *; from recs import *; import json
rng=np.random.default_rng(1); O={}
def corr(z,lo=1200,hi=1460):  # parecido de la señal con ella misma, corrida "lag" muestras, sumado en fase con los simbolos
    r=[]
    for lag in range(lo,hi,2):
        a=z[:len(z)-lag]; b=z[lag:]; c=np.cumsum(np.r_[0,a*b.conj()]); e=np.cumsum(np.r_[0,(abs(a)**2+abs(b)**2)/2]); w=94; T=1427.08; best=0
        n=int((len(a)-w)/T);
        for f in range(0,1427,12):
            i=(f+np.arange(n)*T).astype(int); q=(c[i+w]-c[i])/(e[i+w]-e[i]); best=max(best,abs(np.convolve(q,np.ones(8)/8,'valid')).max())
        r.append(best)
    return np.round(r,3).tolist()
lag=[round(l/20,2) for l in range(1200,1460,2)]
def u(w): return (((w&1023).astype(int)+512)%1024-512)-1j*((((w>>10)&1023).astype(int)+512)%1024-512)
H=firwin(401,8e6,fs=92.16e6); best=None
for f in files('Air 2S')[:4]:
    x,fs,fc=load(f); y=resample_poly(fftconvolve(x*np.exp(-2j*np.pi*((2459e6-fc)/fs)*np.arange(len(x))).astype(np.complex64),H,'same'),125,576)
    for a in range(0,len(y)-16380,16380):
        z=y[a:a+16380]; w=capture(rng,z/np.sqrt(np.percentile(np.convolve(abs(z)**2,np.ones(640)/640,'valid'),90)),0,20); s=sens_ex(w)
        if s.found and (best is None or s.rho[0]>best[0]): best=(s.rho[0],z)
z=best[1]; z=z/np.sqrt(np.percentile(np.convolve(abs(z)**2,np.ones(640)/640,'valid'),90)); cur={}
for nm,sn in(('drone_fuerte_20dB',20),('drone_igual_al_ruido_0dB',0),('drone_mas_debil_que_el_ruido_-4dB',-4)): w=capture(rng,z,0,sn); s=sens_ex(w); cur[nm]=dict(curva=corr(u(w)),puntaje=s.rho[0]/1000,detecta=bool(s.found));
w=capture(rng,None,0,0); s=sens_ex(w); cur['solo_ruido']=dict(curva=corr(u(w)),puntaje=s.rho[0]/1000,detecta=bool(s.found))
O['parecido_segun_corrimiento']=dict(corrimiento_us=lag,umbral_15khz=.19,nota='Video real de un DJI Air 2S (OcuSync research) con ruido agregado. El pico cae en 66,7 us: ahi la copia coincide.',curvas=cur)
x=np.fromfile('ext/c_rub/samples/mini2_sm',np.complex64); p=np.convolve(abs(x)**2,np.ones(1000)/1000,'same'); on=p>np.percentile(p,10)*4; e=np.flatnonzero(np.diff(np.r_[0,on.astype(int),0]));
a,b=next((a,b) for a,b in zip(e[0::2],e[1::2]) if 560<(b-a)/50<700); g=x[max(0,a-15000):b+15000]; n=len(g)//250; env=np.sqrt((abs(g[:n*250])**2).reshape(n,250).mean(1)); O['rafaga_droneid_mini2']=dict(paso_us=5,duracion_us=round((b-a)/50),amplitud=np.round(env/env.max(),3).tolist(),nota='Rafaga real de DroneID de un Mini 2 (RUB-SysSec). Dura lo mismo que cada una de las 13.')
json.dump(O,open('senal_real.json','w'))
for k,v in cur.items(): i=int(np.argmax(v['curva'])); print(k,'pico',v['curva'][i],'en',lag[i],'us; puntaje C',v['puntaje'],v['detecta'],'mediana',np.median(v['curva']))
print(O['rafaga_droneid_mini2']['duracion_us'],n)
