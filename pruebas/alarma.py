# De capturas falsas a falsas alarmas: el recorrido de la C5 sobre grabaciones reales de Wi-Fi y la regla de avisos de la S3.
# Cada grabacion dura ~1 s: se repite como si el auto se quedara parado al lado de ese router.
import numpy as np,glob,json,ctypes as C
rng=np.random.default_rng(9); SW=1.5; H=200
G={}
for f in glob.glob('hold_*.npy'):
    r=np.load(f)
    for n in set(r[:,0]): q=r[r[:,0]==n]; G[f.split('_')[1]+' P%d'%n]=q[np.argsort(q[:,1]),2]>0
def hits(h,ch):   # tiempos de los PRES en H horas; ch = canales de los 8 que ven este router
    n=int(H*3600/SW); o=rng.integers(0,len(h)-4,(n,ch)); y=np.any(h[o[...,None]+np.arange(4)],-1); s,c=np.nonzero(y); return s*SW+c*SW/8
def alarms(t,k,w,off=8.):   # misma regla que radar_core.c
    a=0;on=False;p=[]
    for x in t:
        if p and on and x-p[-1]>off: on=False;p=[]
        elif p and not on and x-p[-1]>off: pass
        p=(p+[x])[-k:]
        if not on and len(p)==k and p[-1]-p[0]<w: on=True;a+=1
    return a
RU=[(3,6),(4,6),(4,8),(5,8)]
tab={}
for ch in(1,2,4):
    for g,h in G.items(): 
        t=hits(h,ch); tab[g,ch]=[alarms(t,k,w)/H for k,w in RU]
    a=np.array([tab[g,ch] for g in G]); w=max(G,key=lambda g:tab[g,ch][0])
    print('canales afectados',ch,'| reglas',RU,'| promedio/h',a.mean(0).round(3),'| peor',w,np.round(tab[w,ch],2),'| grabaciones con 0:',int((a[:,0]==0).sum()),'de',len(G))
# verificacion contra el codigo C de la S3
K=C.CDLL('./libcore.so'); K.a_init(); t=hits(G['CH11 P3'],4)[:4000]; a=0;pv=0
for x in t:
    ms=int(x*1000)+1; K.a_tick(ms); K.a_line(b'PRES {"n":4,"hit":1,"rho":200}',ms); p=K.a_pres(); a+=p and not pv; pv=p
    K.a_beep()
    if False: pass
print('codigo C',a,'python',alarms(t,3,6))
# costo en distancia, en las 24 pasadas
v=110/3.6
for k,w in RU:
    d=[]
    for s in range(101,125):
        t=[e[0] for e in json.load(open(f'run_{s}.json'))['ev'] if e[1].startswith('PRES')]; q=next((t[i] for i in range(k-1,len(t)) if t[i]-t[i-k+1]<w),None); d.append(None if q is None else 1500-v*q)
    ok=[x for x in d if x is not None]; print((k,w),'avisan',len(ok),'de 24, min/mediana/max',*[round(x) for x in(min(ok),np.median(ok),max(ok))],'antes de 300 m:',sum(x>300 for x in ok))
