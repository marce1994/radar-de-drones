import json,glob,re,os,numpy as np
os.makedirs('g',exist_ok=True)
ST='<style>text{font:17px system-ui,-apple-system,Segoe UI,Roboto,Helvetica,Arial,sans-serif;fill:#eef7f1}.t{font-size:24px;font-weight:700}.m{fill:#a9bdb1;font-size:15px}.b{font-weight:700}.e{text-anchor:end}.c{text-anchor:middle}</style>'
def doc(h,al,t,s,b): return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 980 {h}" role="img" aria-label="{al}">{ST}<rect width="980" height="{h}" rx="16" fill="#0b2419"/><text x="40" y="48" class="t">{t}</text><text x="40" y="74" class="m">{s}</text>{b}</svg>'
X=lambda d,a=-12,b=20: 80+(d-a)/(b-a)*860
Y=lambda p: 400-290*p
def ejes(ticks,a=-12,b=20):
    o=''
    for p in(0,.5,1): o+=f'<path d="M80 {Y(p)}H940" stroke="#24473a"/><text x="68" y="{Y(p)+5}" class="m e">{p*100:.0f} %</text>'
    for d in ticks: o+=f'<text x="{X(d,a,b):.0f}" y="426" class="m c">{str(d).replace("-","−")}</text>'
    return o+'<text x="510" y="454" class="m c">Señal respecto del ruido (dB)</text>'
def linea(x,y,c,a=-12,b=20): return f'<path d="M'+'L'.join(f'{X(u,a,b):.1f} {Y(v):.1f}' for u,v in zip(x,y))+f'" stroke="{c}" stroke-width="4" fill="none" stroke-linejoin="round"/>'
D=[json.load(open(f)) for f in sorted(glob.glob('sens_?_3.json'))]; x=sorted(map(float,D[0])); m=lambda i:np.array([np.mean([d[str(int(v))][i] for d in D]) for v in x])
def med(y): j=next(j for j in range(1,len(x)) if y[j-1]<.5<=y[j]); return x[j-1]+(.5-y[j-1])*(x[j]-x[j-1])/(y[j]-y[j-1])
pr,no,le=m(3),m(0),m(1); a,b,c=med(pr),med(no),med(le); print('semillas',len(D),'rafagas por punto',60*len(D),'50%%: presencia %.1f nota %.1f lee %.1f | ventaja %.1f / %.1f'%(a,b,c,b-a,c-a))
s=ejes(range(-10,21,5))+linea(x,le,'#8d9a93')+linea(x,no,'#7fb2ff')+linea(x,pr,'#3ecf83')
s+=f'<path d="M{X(a)} 255H{X(b)}" stroke="#ffb020" stroke-width="2" stroke-dasharray="6 5"/><circle cx="{X(a)}" cy="255" r="6" fill="#ffb020"/><circle cx="{X(b)}" cy="255" r="6" fill="#ffb020"/><text x="{(X(a)+X(b))/2}" y="280" class="b c">{b-a:.0f} dB de ventaja</text><text x="330" y="172" class="b">Modo presencia:</text><text x="330" y="194">nota la señal</text><text x="632" y="150" class="b e">Original:</text><text x="632" y="172" class="e">nota la señal</text><text x="778" y="290" class="b">Original: lee el ID</text>'
open('g/sensibilidad.svg','w').write(doc(476,f'El modo presencia nota señales {b-a:.0f} dB más débiles que el firmware original','Qué tan débil puede ser la señal',f'Ráfagas según señal/ruido, con rebotes simulados. {60*len(D)} por punto',s))
s=ejes(range(-10,21,5))
for k,col,lx,ly in(('Air_3S','#ffb020',800,128),('Air_2S','#3ecf83',470,150),('Mini_5_Pro','#7fb2ff',760,232)):
    v={}
    for l in open(f'tv{k}.txt'):
        w=re.match(r'(-?\d+) \{(.*?)\}',l)
        if w: v[int(w[1])]={c:float(p) for c,p in re.findall(r'(\d+): ([\d.]+)',w[2])}
    ch=max(v[20],key=v[20].get); q=sorted(v); s+=linea(q,[v[z][ch] for z in q],col)+f'<text x="{lx}" y="{ly}" class="b">{k.replace("_"," ")}</text>'
open('g/video.svg','w').write(doc(476,'Porcentaje de capturas en que se detecta el video de tres DJI reales','Video de drones reales','Capturas de 0,8 ms en que lo nota, en el canal donde mejor se ve. Grabaciones públicas con ruido agregado',s))
d=[]
import re
for i in range(101,125):
    d.append(int(re.search(r'(-?\d+) m  pres',open(f'p_{i}.txt').read())[1]))
XX=lambda v: 60+(700-v)/700*860; cnt={}; s='<path d="M60 230H920" stroke="#5b7a6c" stroke-width="2"/>'
for v in range(0,701,100): s+=f'<path d="M{XX(v):.0f} 224V236" stroke="#5b7a6c" stroke-width="2"/><text x="{XX(v):.0f}" y="260" class="m c">{v if v else "drone"}</text>'
s+=f'<path d="M{XX(300):.0f} 104V230" stroke="#ffb020" stroke-width="2" stroke-dasharray="6 5"/><text x="{XX(300)+10:.0f}" y="116" class="m">objetivo: antes de 300 m</text>'
for v in sorted(d):
    k=round(XX(v)/16); cnt[k]=cnt.get(k,0)+1; s+=f'<circle cx="{k*16}" cy="{230-14*cnt[k]}" r="6" fill="#3ecf83"/>'
s+='<text x="490" y="286" class="m c">Metros hasta el drone cuando avisó (el auto viene desde la izquierda)</text>'
open('g/pasadas.svg','w').write(doc(306,'Distancia del aviso en 24 pasadas simuladas','24 pasadas de punta a punta, 24 avisos',f'110 km/h, drone de baja potencia, antena en el tablero. Mediana {np.median(d):.0f} m',s)); print('pasadas',min(d),np.median(d),max(d))
G={}
for f in glob.glob('hold_*.npy'):
    r=np.load(f)
    for n in set(r[:,0]): G[f.split('_')[1],int(n)]=int((r[r[:,0]==n][:,2]>0).sum())
o=sorted(G,key=lambda k:-G[k]); s='<path d="M60 262H920" stroke="#5b7a6c" stroke-width="2"/>'
for i,k in enumerate(o):
    h=G[k]*11; s+=(f'<rect x="{62+i*26.8:.0f}" y="{262-h}" width="20" height="{h}" rx="3" fill="{"#ffb020" if i==0 else "#3ecf83"}"/><text x="{72+i*26.8:.0f}" y="{254-h}" class="m c">{G[k]}</text>' if G[k] else f'<circle cx="{72+i*26.8:.0f}" cy="256" r="2.5" fill="#5b7a6c"/>')
s+=f'<text x="112" y="122" class="b">Un solo router, la mitad del problema</text><text x="490" y="290" class="m c">32 grabaciones, de la que más falsas dio a la que menos. Punto: ninguna</text>'
open('g/falsas.svg','w').write(doc(312,'Falsas detecciones por grabación de Wi-Fi',f'{sum(G.values())} falsas en 38.688 capturas de Wi-Fi real','Antes de la regla de los tres avisos. Cada grabación dura un segundo',s)); print(sum(G.values()),sum(v==0 for v in G.values()))
