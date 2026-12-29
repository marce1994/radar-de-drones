# img/ruta.svg a partir de road_110.txt y road_410.txt. Uso: graf_ruta.py <carpeta con resultados> <salida.svg>
import re,sys
V={}
for a in '14':
    for l in open(f'{sys.argv[1]}/road_{a}10.txt'):
        m=re.match(r'a\S+ v\S+ r\S+ (.+?)\s+(20|33) (tablero|techo)\s.*>300 (\d+)%',l); V.setdefault((m[1],m[2],m[3]),[]).append(int(m[4]))
ST='<style>text{font:17px system-ui,-apple-system,Segoe UI,Roboto,Helvetica,Arial,sans-serif;fill:#eef7f1}.t{font-size:24px;font-weight:700}.m{fill:#a9bdb1;font-size:15px}.b{font-weight:700}.e{text-anchor:end}</style>'
N=[('original','Firmware original','#8d9a93'),('presencia','Modo presencia','#3ecf83'),('presencia, sin video','Presencia, drone sin video','#7fb2ff')]
y=108; o=''
for p in('20','33'):
    for l in('tablero','techo'):
        o+=f'<text x="40" y="{y}" class="b">Antena en el {l}, drone de {p} dBm</text>'; y+=14
        for k,n,c in N:
            a,b=sorted(V[k,p,l]); X=lambda v:290+5.6*v
            o+=f'<text x="278" y="{y+16}" class="m e">{n}</text><rect x="290" y="{y+3}" width="560" height="16" rx="4" fill="#143627"/><rect x="290" y="{y+3}" width="{max(3,5.6*b):.0f}" height="16" rx="4" fill="{c}" opacity=".4"/><rect x="290" y="{y+3}" width="{max(3,5.6*a):.0f}" height="16" rx="4" fill="{c}"/><text x="862" y="{y+17}" class="b">{a if a==b else f"{a}–{b}"} %</text>'; y+=25
        y+=30
h=y-18
open(sys.argv[2],'w').write(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 980 {h}" role="img" aria-label="Porcentaje de viajes simulados con aviso a más de 300 metros">{ST}<rect width="980" height="{h}" rx="16" fill="#0b2419"/><text x="40" y="48" class="t">¿Avisa a más de 300 metros?</text><text x="40" y="74" class="m">600 viajes simulados por caso, a 110 km/h y con 10 dB de ruido extra. Claro: rango del modelo</text>{o}</svg>'); print(V)
